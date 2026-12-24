#include <catch2/catch_test_macros.hpp>

#ifdef _WIN32
#include <winsock2.h>
#endif
#include <httplib.h>

#include "henyali/crypto/primitives.hpp"
#include "henyali/crypto/vault_envelope.hpp"
#include "henyali/model/vault_document.hpp"
#include "henyali/storage/atomic_file_store.hpp"
#include "henyali/sync/google_drive_appdata.hpp"
#include "henyali/sync/google_oauth.hpp"
#include "henyali/sync/http_client.hpp"
#include "henyali/sync/sync_coordinator.hpp"

#include <atomic>
#include <filesystem>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

using namespace henyali;

namespace {

std::vector<uint8_t> extract_multipart_media(const std::string& content_type, const std::string& body) {
    const auto bpos = content_type.find("boundary=");
    if (bpos == std::string::npos) return {};
    const std::string boundary = "--" + content_type.substr(bpos + 9);
    const auto first = body.find(boundary);
    if (first == std::string::npos) return {};
    const auto second = body.find(boundary, first + boundary.size());
    if (second == std::string::npos) return {};
    const auto media_hdr_end = body.find("\r\n\r\n", second);
    if (media_hdr_end == std::string::npos) return {};
    const auto end = body.find("\r\n" + boundary, media_hdr_end + 4);
    if (end == std::string::npos) return {};
    const auto start = media_hdr_end + 4;
    return std::vector<uint8_t>(body.begin() + static_cast<ptrdiff_t>(start),
                                body.begin() + static_cast<ptrdiff_t>(end));
}

struct MockDriveState {
    std::mutex mu;
    std::map<std::string, std::string> name_to_id;
    struct StoredFile {
        std::string id;
        std::string name;
        std::vector<uint8_t> bytes;
        int version = 0;
        std::string etag() const { return "\"etag-v" + std::to_string(version) + "\""; }
        std::string rev() const { return "rev-" + std::to_string(version); }
    };
    std::map<std::string, StoredFile> files;
    int next_id = 1;
    std::atomic<int> conflicts_returned{0};
    std::atomic<bool> inject_one_412{false};
};

} // namespace

TEST_CASE("Google OAuth token exchange + Drive appDataFolder 412 conflict -> 3-way merge -> backup rotation", "[sync]") {
    MockDriveState state;
    httplib::Server mock;

    mock.Post("/token", [](const httplib::Request& req, httplib::Response& res) {
        REQUIRE(req.body.find("client_secret=") != std::string::npos);
        const std::string payload = nlohmann::json{
            {"sub", "google-sub-owner-1"},
            {"email", "owner@example.com"},
            {"email_verified", true},
            {"name", "Vault Owner"},
        }.dump();
        const std::string jwt =
            "eyJhbGciOiJub25lIn0." +
            crypto::base64url_encode({reinterpret_cast<const uint8_t*>(payload.data()), payload.size()}) +
            ".sig";
        res.set_content(nlohmann::json{
            {"access_token", "mock-access-token"},
            {"refresh_token", "mock-refresh-token"},
            {"id_token", jwt},
            {"expires_in", 3600},
        }.dump(), "application/json");
    });

    mock.Get("/drive/v3/files", [&](const httplib::Request& req, httplib::Response& res) {
        REQUIRE(req.get_param_value("spaces") == "appDataFolder");
        const std::string q = req.get_param_value("q");
        std::lock_guard<std::mutex> lock(state.mu);
        nlohmann::json files = nlohmann::json::array();
        for (const auto& [name, id] : state.name_to_id) {
            if (q.find(name) != std::string::npos) {
                const auto& f = state.files.at(id);
                files.push_back({
                    {"id", f.id},
                    {"name", f.name},
                    {"headRevisionId", f.rev()},
                    {"size", std::to_string(f.bytes.size())},
                });
            }
        }
        res.set_content(nlohmann::json{{"files", files}}.dump(), "application/json");
    });

    mock.Get(R"(/drive/v3/files/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        const std::string id = req.matches[1];
        std::lock_guard<std::mutex> lock(state.mu);
        const auto it = state.files.find(id);
        if (it == state.files.end()) {
            res.status = 404;
            return;
        }
        res.set_header("ETag", it->second.etag());
        if (req.get_param_value("alt") == "media") {
            res.set_content(reinterpret_cast<const char*>(it->second.bytes.data()),
                            it->second.bytes.size(),
                            "application/octet-stream");
            return;
        }
        res.set_content(nlohmann::json{
            {"id", it->second.id},
            {"name", it->second.name},
            {"headRevisionId", it->second.rev()},
            {"size", std::to_string(it->second.bytes.size())},
        }.dump(), "application/json");
    });

    mock.Post("/upload/drive/v3/files", [&](const httplib::Request& req, httplib::Response& res) {
        const auto media = extract_multipart_media(req.get_header_value("Content-Type"), req.body);
        REQUIRE_FALSE(media.empty());
        const bool is_backup = req.body.find("vault.v1.prev.enc") != std::string::npos;
        const std::string fname = is_backup ? "vault.v1.prev.enc" : "vault.v1.enc";

        std::lock_guard<std::mutex> lock(state.mu);
        const std::string id = "file-" + std::to_string(state.next_id++);
        state.name_to_id[fname] = id;
        auto& f = state.files[id];
        f.id = id;
        f.name = fname;
        f.bytes = media;
        f.version = 1;
        res.set_header("ETag", f.etag());
        res.set_content(nlohmann::json{
            {"id", f.id},
            {"name", f.name},
            {"headRevisionId", f.rev()},
            {"size", std::to_string(f.bytes.size())},
        }.dump(), "application/json");
    });

    mock.Patch(R"(/upload/drive/v3/files/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        const std::string id = req.matches[1];
        const std::string if_match = req.get_header_value("If-Match");
        std::lock_guard<std::mutex> lock(state.mu);
        auto it = state.files.find(id);
        if (it == state.files.end()) {
            res.status = 404;
            return;
        }
        if (state.inject_one_412.exchange(false)) {
            state.conflicts_returned.fetch_add(1);
            res.status = 412;
            return;
        }
        if (!if_match.empty() && if_match != it->second.etag()) {
            state.conflicts_returned.fetch_add(1);
            res.status = 412;
            return;
        }
        it->second.bytes = extract_multipart_media(req.get_header_value("Content-Type"), req.body);
        it->second.version += 1;
        res.set_header("ETag", it->second.etag());
        res.set_content(nlohmann::json{
            {"id", it->second.id},
            {"name", it->second.name},
            {"headRevisionId", it->second.rev()},
            {"size", std::to_string(it->second.bytes.size())},
        }.dump(), "application/json");
    });

    const int port = mock.bind_to_any_port("127.0.0.1");
    std::thread srv([&]() { mock.listen_after_bind(); });
    const std::string base_url = "http://127.0.0.1:" + std::to_string(port);

    sync::CurlHttpClient http;
    sync::GoogleOAuthClient oauth(
        sync::GoogleOAuthConfig{
            .client_id = "test-client-id",
            .client_secret = "test-client-secret",
            .token_endpoint = base_url + "/token",
        },
        http);
    const auto tokens = oauth.exchange_code("code-123", "http://127.0.0.1/cb", "verifier-xyz");
    REQUIRE(tokens.has_value());
    REQUIRE(tokens->user.email == "owner@example.com");

    const auto tmp_dir = std::filesystem::temp_directory_path() / ("henyali_sync_" + crypto::generate_uuid_v4());
    std::filesystem::create_directories(tmp_dir);
    storage::AtomicFileStore store(tmp_dir / "vault.v1.enc", true);
    sync::GoogleDriveAppDataClient drive(http, sync::GoogleDriveConfig{.api_base_url = base_url});
    sync::SyncCoordinator coord(drive, store);

    crypto::KdfConfig fast{.kdf = "argon2id", .memory_kib = 1024, .iterations = 2, .parallelism = 1};
    auto created = crypto::create_new_vault_keys("SyncPass#2026", fast);
    auto base_doc = model::create_empty_document(created.unlocked.header.vault_id, "win-1");
    model::VaultItem shared;
    shared.id = "shared-1";
    shared.type = "note";
    shared.title = "Prod Runbook";
    shared.note_content = "v1";
    shared.updated_at = "2026-01-01T00:00:00.000Z";
    shared.device_id = "win-1";
    base_doc.items.push_back(shared);

    // 1. Initial upload to empty Drive appDataFolder
    const auto r1 = coord.sync_unlocked(
        tokens->access_token, created.unlocked.header, created.unlocked.dek.span(), std::nullopt, base_doc, {});
    REQUIRE(r1.success);
    REQUIRE(r1.pushed);
    REQUIRE(r1.state.remote_etag == "\"etag-v1\"");

    // 2. Device B (simulated Web App) concurrently modifies Drive vault
    auto device_b_doc = r1.document;
    device_b_doc.revision = 2;
    device_b_doc.items[0].note_content = "edited-by-web";
    device_b_doc.items[0].updated_at = "2026-01-02T12:00:00.000Z";
    device_b_doc.items[0].device_id = "web-1";
    device_b_doc.items[0].rev = 2;
    {
        auto b_hdr = r1.header;
        b_hdr.revision = device_b_doc.revision;
        const auto b_plain = model::serialize_document(device_b_doc);
        const auto b_blob = crypto::seal_envelope(
            b_hdr,
            created.unlocked.dek.span(),
            {reinterpret_cast<const uint8_t*>(b_plain.data()), b_plain.size()});
        std::lock_guard<std::mutex> lock(state.mu);
        auto& rf = state.files.at(r1.state.remote_file_id);
        rf.bytes = b_blob;
        rf.version = 2;
    }

    // 3. Device A (local) concurrently edits same item and syncs -> detects remote change + injects 412 retry!
    auto device_a_doc = r1.document;
    device_a_doc.revision = 2;
    device_a_doc.items[0].note_content = "edited-by-win";
    device_a_doc.items[0].updated_at = "2026-01-02T11:00:00.000Z";
    device_a_doc.items[0].device_id = "win-1";
    device_a_doc.items[0].rev = 2;
    state.inject_one_412.store(true);

    const auto r2 = coord.sync_unlocked(
        tokens->access_token, r1.header, created.unlocked.dek.span(), r1.document, device_a_doc, r1.state);
    REQUIRE(r2.success);
    REQUIRE(r2.pulled);
    REQUIRE(r2.merged);
    REQUIRE(r2.pushed);
    REQUIRE(state.conflicts_returned.load() >= 1);
    REQUIRE(r2.conflict_item_ids.size() == 1);
    REQUIRE(r2.document.items.size() == 2);

    // Confirm vault.v1.prev.enc backup snapshot was rotated in appDataFolder
    {
        std::lock_guard<std::mutex> lock(state.mu);
        REQUIRE(state.name_to_id.count("vault.v1.prev.enc") == 1);
    }

    mock.stop();
    srv.join();
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
}
