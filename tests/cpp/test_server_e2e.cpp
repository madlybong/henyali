#include <catch2/catch_test_macros.hpp>

#ifdef _WIN32
#include <winsock2.h>
#endif
#include <httplib.h>

#include "config.hpp"
#include "server_app.hpp"

#include "henyali/crypto/primitives.hpp"
#include "henyali/crypto/vault_envelope.hpp"
#include "henyali/sync/http_client.hpp"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <thread>

using namespace henyali;

namespace {

std::vector<uint8_t> extract_multipart_media_e2e(const std::string& content_type, const std::string& body) {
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

} // namespace

TEST_CASE("henyali-server E2E: single-user lock, CSP, CSRF, traversal guard, logout & round-trip", "[server][e2e]") {
    const auto tmp_dir = std::filesystem::temp_directory_path() / ("henyali_e2e_" + crypto::generate_uuid_v4());
    const auto fallback_web_dir = tmp_dir / "web";
    std::filesystem::create_directories(fallback_web_dir);
    {
        std::ofstream(fallback_web_dir / "index.html") << "<!doctype html><html><body>Henyali SPA</body></html>";
    }

    const std::filesystem::path real_dist(HENYALI_WEB_DIST_DIR);
    const bool using_real_dist = std::filesystem::exists(real_dist / "index.html");
    const std::filesystem::path web_dir = using_real_dist ? real_dist : fallback_web_dir;

    // Mock Google OAuth + Drive server
    std::string mock_user_email = "intruder@evil.com";
    std::string mock_user_sub = "sub-evil-999";
    std::vector<uint8_t> stored_blob;
    std::string stored_etag = "\"e1\"";
    std::string stored_id = "drv-1";
    bool has_file = false;

    httplib::Server mock;
    mock.Post("/token", [&](const httplib::Request&, httplib::Response& res) {
        const std::string payload = nlohmann::json{
            {"sub", mock_user_sub},
            {"email", mock_user_email},
            {"email_verified", true},
            {"name", "Test User"},
        }.dump();
        const std::string jwt =
            "eyJhbGciOiJub25lIn0." +
            crypto::base64url_encode({reinterpret_cast<const uint8_t*>(payload.data()), payload.size()}) +
            ".sig";
        res.set_content(nlohmann::json{
            {"access_token", "tok-1"},
            {"refresh_token", "ref-1"},
            {"id_token", jwt},
            {"expires_in", 3600},
        }.dump(), "application/json");
    });

    mock.Get("/drive/v3/files", [&](const httplib::Request&, httplib::Response& res) {
        nlohmann::json files = nlohmann::json::array();
        if (has_file) {
            files.push_back({{"id", stored_id}, {"name", "vault.v1.enc"}, {"headRevisionId", "r1"}, {"size", std::to_string(stored_blob.size())}});
        }
        res.set_content(nlohmann::json{{"files", files}}.dump(), "application/json");
    });

    mock.Get(R"(/drive/v3/files/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        res.set_header("ETag", stored_etag);
        if (req.get_param_value("alt") == "media") {
            res.set_content(reinterpret_cast<const char*>(stored_blob.data()),
                            stored_blob.size(),
                            "application/octet-stream");
            return;
        }
        res.set_content(nlohmann::json{{"id", stored_id}, {"name", "vault.v1.enc"}, {"headRevisionId", "r1"}}.dump(), "application/json");
    });

    mock.Post("/upload/drive/v3/files", [&](const httplib::Request& req, httplib::Response& res) {
        const auto media = extract_multipart_media_e2e(req.get_header_value("Content-Type"), req.body);
        REQUIRE_FALSE(media.empty());
        has_file = true;
        stored_blob = media;
        stored_etag = "\"e1\"";
        res.set_header("ETag", stored_etag);
        res.set_content(nlohmann::json{{"id", stored_id}, {"name", "vault.v1.enc"}, {"headRevisionId", "r1"}}.dump(), "application/json");
    });

    mock.Patch(R"(/upload/drive/v3/files/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        const std::string if_match = req.get_header_value("If-Match");
        if (!if_match.empty() && if_match != stored_etag) {
            res.status = 412;
            return;
        }
        const auto media = extract_multipart_media_e2e(req.get_header_value("Content-Type"), req.body);
        REQUIRE_FALSE(media.empty());
        stored_blob = media;
        stored_etag = "\"e2\"";
        res.set_header("ETag", stored_etag);
        res.set_content(nlohmann::json{{"id", stored_id}, {"name", "vault.v1.enc"}, {"headRevisionId", "r2"}}.dump(), "application/json");
    });

    const int mock_port = mock.bind_to_any_port("127.0.0.1");
    std::thread mock_thread([&]() { mock.listen_after_bind(); });
    const std::string mock_url = "http://127.0.0.1:" + std::to_string(mock_port);

    // Start Henyali zero-knowledge server
    server::ServerConfig cfg;
    cfg.bind_host = "127.0.0.1";
    cfg.data_dir = tmp_dir / "data";
    cfg.web_root = web_dir;
    cfg.owner_google_email = "owner@example.com";
    cfg.google_client_id = "cid";
    cfg.google_client_secret = "csecret";
    cfg.google_auth_endpoint = mock_url + "/auth";
    cfg.google_token_endpoint = mock_url + "/token";
    cfg.google_drive_base_url = mock_url;

    server::ServerApp app(cfg);
    const int app_port = app.bind_ephemeral_for_test();
    cfg.public_base_url = "http://127.0.0.1:" + std::to_string(app_port);
    std::thread app_thread([&]() { app.run_after_bind(); });
    const std::string app_url = "http://127.0.0.1:" + std::to_string(app_port);

    sync::CurlHttpClient http;

    // 1. Static SPA serves index.html with strict CSP including 'wasm-unsafe-eval'
    {
        sync::HttpRequest req{.method = "GET", .url = app_url + "/"};
        const auto res = http.send(req);
        REQUIRE(res.status_code == 200);
        REQUIRE(res.header("content-type").find("text/html") != std::string::npos);
        REQUIRE(res.header("content-security-policy").find("'wasm-unsafe-eval'") != std::string::npos);
        REQUIRE(res.header("x-frame-options") == "DENY");
        REQUIRE(res.header("x-content-type-options") == "nosniff");
        if (using_real_dist) {
            REQUIRE(res.body_string().find("Henyali") != std::string::npos);
        }
    }

    // 2. Unauthenticated vault API returns 401
    {
        sync::HttpRequest req{.method = "GET", .url = app_url + "/api/v1/vault/meta"};
        const auto res = http.send(req);
        REQUIRE(res.status_code == 401);
    }

    auto extract_state = [](const std::string& location) {
        const auto pos = location.find("state=");
        REQUIRE(pos != std::string::npos);
        const auto end = location.find('&', pos);
        return location.substr(pos + 6, end == std::string::npos ? std::string::npos : end - (pos + 6));
    };

    // 3. Wrong Google account rejected with 403 Forbidden (strict single-user lock)
    {
        const auto start = http.send({.method = "GET", .url = app_url + "/auth/google/start"});
        REQUIRE(start.status_code == 302);
        const std::string st = extract_state(start.header("location"));
        const auto cb = http.send({.method = "GET", .url = app_url + "/auth/google/callback?code=c1&state=" + st});
        REQUIRE(cb.status_code == 403);
    }

    // 4. Owner Google account succeeds and sets HttpOnly cookie
    std::string session_cookie;
    {
        mock_user_email = "owner@example.com";
        mock_user_sub = "sub-owner-123";
        const auto start = http.send({.method = "GET", .url = app_url + "/auth/google/start"});
        REQUIRE(start.status_code == 302);
        const std::string st = extract_state(start.header("location"));
        const auto cb = http.send({.method = "GET", .url = app_url + "/auth/google/callback?code=c2&state=" + st});
        REQUIRE(cb.status_code == 302);
        const std::string set_cookie = cb.header("set-cookie");
        REQUIRE(set_cookie.find("HttpOnly") != std::string::npos);
        REQUIRE(set_cookie.find("SameSite=Lax") != std::string::npos);
        session_cookie = set_cookie.substr(0, set_cookie.find(';'));
    }

    // 5. Path traversal attempt cannot read owner_sub.json
    {
        const auto trav = http.send({.method = "GET", .url = app_url + "/../data/owner_sub.json"});
        REQUIRE(trav.body_string().find("sub-owner-123") == std::string::npos);
    }

    // 6. Upload encrypted vault blob -> succeeds (200) and stores opaque ciphertext ONLY
    crypto::KdfConfig fast{.kdf = "argon2id", .memory_kib = 1024, .iterations = 2, .parallelism = 1};
    auto keys = crypto::create_new_vault_keys("TopSecretPW!", fast);
    const std::string secret_plain = R"({"vault_id":"v","items":[{"title":"ULTRA_SECRET_TOKEN_XYZ"}]})";
    const auto enc_blob = crypto::seal_envelope(
        keys.unlocked.header,
        keys.unlocked.dek.span(),
        {reinterpret_cast<const uint8_t*>(secret_plain.data()), secret_plain.size()});

    {
        sync::HttpRequest req;
        req.method = "PUT";
        req.url = app_url + "/api/v1/vault/blob";
        req.headers["Cookie"] = session_cookie;
        req.headers["Content-Type"] = "application/octet-stream";
        req.body = enc_blob;
        const auto res = http.send(req);
        REQUIRE(res.status_code == 200);
        REQUIRE(res.header("etag") == "\"e1\"");
    }

    // 7. GET /api/v1/vault/blob returns exact uploaded bytes and decrypts cleanly
    {
        sync::HttpRequest req;
        req.method = "GET";
        req.url = app_url + "/api/v1/vault/blob";
        req.headers["Cookie"] = session_cookie;
        const auto res = http.send(req);
        REQUIRE(res.status_code == 200);
        REQUIRE(res.body == enc_blob);
        const auto unlocked = crypto::unlock_with_password(res.body, "TopSecretPW!");
        REQUIRE(unlocked.has_value());
        REQUIRE(unlocked->plaintext_json.to_string() == secret_plain);
    }

    // Verify ZERO plaintext or password leaked to server disk
    const auto disk_vault = storage::AtomicFileStore::read_file(cfg.data_dir / "vault.v1.enc");
    REQUIRE(disk_vault.has_value());
    const std::string disk_str(disk_vault->begin(), disk_vault->end());
    REQUIRE(disk_str.find("ULTRA_SECRET_TOKEN_XYZ") == std::string::npos);
    REQUIRE(disk_str.find("TopSecretPW!") == std::string::npos);

    // 8. CSRF Origin rejection returns 403
    {
        sync::HttpRequest req;
        req.method = "PUT";
        req.url = app_url + "/api/v1/vault/blob";
        req.headers["Cookie"] = session_cookie;
        req.headers["Origin"] = "https://evil.example";
        req.headers["Content-Type"] = "application/octet-stream";
        req.body = enc_blob;
        const auto res = http.send(req);
        REQUIRE(res.status_code == 403);
    }

    // 9. Stale If-Match upload returns 412 Precondition Failed
    {
        sync::HttpRequest req;
        req.method = "PUT";
        req.url = app_url + "/api/v1/vault/blob";
        req.headers["Cookie"] = session_cookie;
        req.headers["If-Match"] = "\"stale-etag\"";
        req.headers["Content-Type"] = "application/octet-stream";
        req.body = enc_blob;
        const auto res = http.send(req);
        REQUIRE(res.status_code == 412);
    }

    // 10. Logout invalidates session cookie -> subsequent /api/v1/vault/meta returns 401
    {
        sync::HttpRequest lo;
        lo.method = "POST";
        lo.url = app_url + "/auth/logout";
        lo.headers["Cookie"] = session_cookie;
        const auto lo_res = http.send(lo);
        REQUIRE(lo_res.status_code == 200);

        sync::HttpRequest meta_req;
        meta_req.method = "GET";
        meta_req.url = app_url + "/api/v1/vault/meta";
        meta_req.headers["Cookie"] = session_cookie;
        const auto meta_res = http.send(meta_req);
        REQUIRE(meta_res.status_code == 401);
    }

    app.stop();
    app_thread.join();
    mock.stop();
    mock_thread.join();
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
}
