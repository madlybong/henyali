#include "server_app.hpp"

#include "henyali/crypto/primitives.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

namespace henyali::server {

namespace {

constexpr const char* kSessionCookieName = "henyali_session";

std::string to_lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string guess_mime_type(const std::filesystem::path& path) {
    const std::string ext = to_lower(path.extension().string());
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".js" || ext == ".mjs") return "application/javascript; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".wasm") return "application/wasm";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".woff2") return "font/woff2";
    if (ext == ".woff") return "font/woff";
    return "application/octet-stream";
}

bool is_valid_envelope_magic(const std::string& body) {
    return body.size() >= 26 && body.compare(0, 4, "AVLT") == 0;
}

std::optional<crypto::SecureBytes> load_linux_token_key(const std::filesystem::path& data_dir) {
#ifdef _WIN32
    (void)data_dir;
    return std::nullopt; // Use native Windows DPAPI automatically
#else
    if (const char* cred_dir = std::getenv("CREDENTIALS_DIRECTORY")) {
        const auto cred_key = std::filesystem::path(cred_dir) / "token_key";
        if (auto bytes = storage::AtomicFileStore::read_file(cred_key); bytes && bytes->size() >= 32) {
            return crypto::SecureBytes(bytes->data(), 32);
        }
    }
    const auto key_path = data_dir / "token.key";
    if (auto bytes = storage::AtomicFileStore::read_file(key_path); bytes && bytes->size() == 32) {
        return crypto::SecureBytes(*bytes);
    }
    auto generated = crypto::random_secure_bytes(32);
    storage::AtomicFileStore::write_file_atomic(key_path, generated.span(), false);
    return generated;
#endif
}

} // namespace

ServerApp::ServerApp(ServerConfig config)
    : config_(std::move(config)),
      sessions_(config_.session_ttl_seconds),
      oauth_client_(sync::GoogleOAuthConfig{
                        .client_id = config_.google_client_id,
                        .client_secret = config_.google_client_secret,
                        .auth_endpoint = config_.google_auth_endpoint,
                        .token_endpoint = config_.google_token_endpoint,
                        .userinfo_endpoint = config_.google_userinfo_endpoint,
                    },
                    http_client_),
      drive_client_(http_client_,
                    sync::GoogleDriveConfig{
                        .api_base_url = config_.google_drive_base_url,
                    }),
      token_store_(config_.data_dir / "auth.tok", load_linux_token_key(config_.data_dir)),
      vault_cache_(config_.data_dir / "vault.v1.enc", true) {
    std::error_code ec;
    std::filesystem::create_directories(config_.data_dir, ec);
    pinned_owner_sub_ = config_.owner_google_sub_override;
    load_cached_meta();
    server_.set_payload_max_length(config_.max_vault_upload_bytes);
    server_.set_post_routing_handler([this](const httplib::Request& req, httplib::Response& res) {
        apply_security_headers(req, res);
    });
    register_routes();
}

void ServerApp::load_cached_meta() {
    const auto owner_bytes = storage::AtomicFileStore::read_file(config_.data_dir / "owner_sub.json");
    if (owner_bytes && pinned_owner_sub_.empty()) {
        try {
            const auto j = nlohmann::json::parse(
                std::string_view(reinterpret_cast<const char*>(owner_bytes->data()), owner_bytes->size()),
                nullptr,
                true);
            pinned_owner_sub_ = j.value("sub", "");
        } catch (...) {
        }
    }
    const auto meta_bytes = storage::AtomicFileStore::read_file(config_.data_dir / "sync_meta.json");
    if (meta_bytes) {
        try {
            const auto j = nlohmann::json::parse(
                std::string_view(reinterpret_cast<const char*>(meta_bytes->data()), meta_bytes->size()),
                nullptr,
                true);
            remote_file_id_ = j.value("remote_file_id", "");
            remote_etag_ = j.value("remote_etag", "");
            remote_head_revision_id_ = j.value("remote_head_revision_id", "");
            last_sync_at_ = j.value("last_sync_at", "");
        } catch (...) {
        }
    }
}

void ServerApp::save_cached_meta() {
    const nlohmann::json j = {
        {"remote_file_id", remote_file_id_},
        {"remote_etag", remote_etag_},
        {"remote_head_revision_id", remote_head_revision_id_},
        {"last_sync_at", last_sync_at_},
    };
    const std::string s = j.dump();
    storage::AtomicFileStore::write_file_atomic(
        config_.data_dir / "sync_meta.json",
        {reinterpret_cast<const uint8_t*>(s.data()), s.size()},
        false);
}

bool ServerApp::check_and_pin_owner(const sync::GoogleUserInfo& user) {
    if (user.sub.empty()) {
        return false;
    }
    if (!config_.owner_google_email.empty() &&
        to_lower(user.email) != to_lower(config_.owner_google_email)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(state_mu_);
    if (!pinned_owner_sub_.empty()) {
        return pinned_owner_sub_ == user.sub;
    }
    // Pin immutable Google `sub` on first authorized owner sign-in
    pinned_owner_sub_ = user.sub;
    const std::string json_str = nlohmann::json{{"sub", pinned_owner_sub_}}.dump();
    storage::AtomicFileStore::write_file_atomic(
        config_.data_dir / "owner_sub.json",
        {reinterpret_cast<const uint8_t*>(json_str.data()), json_str.size()},
        false);
    return true;
}

void ServerApp::apply_security_headers(const httplib::Request& req, httplib::Response& res) const {
    res.set_header("X-Content-Type-Options", "nosniff");
    res.set_header("X-Frame-Options", "DENY");
    res.set_header("Referrer-Policy", "no-referrer");
    res.set_header("Permissions-Policy", "camera=(), microphone=(), geolocation=()");
    // 'wasm-unsafe-eval' is required strictly for compiling Argon2id WASM without enabling JS eval().
    res.set_header(
        "Content-Security-Policy",
        "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; "
        "img-src 'self' data:; font-src 'self' data:; connect-src 'self'; "
        "object-src 'none'; frame-ancestors 'none'; base-uri 'none'");
    if (config_.secure_cookies) {
        res.set_header("Strict-Transport-Security", "max-age=63072000; includeSubDomains; preload");
    }
    if (req.path.rfind("/api/", 0) == 0 || req.path.rfind("/auth/", 0) == 0) {
        res.set_header("Cache-Control", "no-store");
    }
}

bool ServerApp::verify_csrf_origin(const httplib::Request& req) const {
    if (req.has_header("Origin")) {
        const std::string origin = req.get_header_value("Origin");
        if (!origin.empty() && origin != config_.public_base_url) {
            return false;
        }
    }
    if (req.has_header("Sec-Fetch-Site")) {
        const std::string sfs = req.get_header_value("Sec-Fetch-Site");
        if (sfs == "cross-site") {
            return false;
        }
    }
    return true;
}

std::string ServerApp::extract_cookie(const httplib::Request& req, const std::string& name) const {
    if (!req.has_header("Cookie")) {
        return {};
    }
    const std::string cookie_hdr = req.get_header_value("Cookie");
    const std::string needle = name + "=";
    size_t pos = 0;
    while (pos < cookie_hdr.size()) {
        while (pos < cookie_hdr.size() && (cookie_hdr[pos] == ' ' || cookie_hdr[pos] == ';')) {
            ++pos;
        }
        if (cookie_hdr.compare(pos, needle.size(), needle) == 0) {
            const size_t start = pos + needle.size();
            const size_t end = cookie_hdr.find(';', start);
            return cookie_hdr.substr(start, end == std::string::npos ? std::string::npos : end - start);
        }
        const size_t next = cookie_hdr.find(';', pos);
        if (next == std::string::npos) {
            break;
        }
        pos = next + 1;
    }
    return {};
}

std::optional<SessionRecord> ServerApp::require_session(const httplib::Request& req,
                                                        httplib::Response& res) {
    const std::string sid = extract_cookie(req, kSessionCookieName);
    auto session = sessions_.get_session(sid);
    if (!session) {
        res.status = 401;
        res.set_content(nlohmann::json{{"error", "authentication_required"}}.dump(),
                        "application/json; charset=utf-8");
        return std::nullopt;
    }
    return session;
}

std::optional<std::string> ServerApp::ensure_valid_access_token(std::string* out_error) {
    auto tokens = token_store_.load();
    if (!tokens) {
        if (out_error != nullptr) {
            *out_error = "Google Drive not linked";
        }
        return std::nullopt;
    }
    if (!tokens->is_expired(60)) {
        return tokens->access_token;
    }
    auto refreshed = oauth_client_.refresh_token(*tokens, out_error);
    if (!refreshed) {
        return std::nullopt;
    }
    token_store_.save(*refreshed);
    return refreshed->access_token;
}

void ServerApp::serve_static_file(const httplib::Request& req, httplib::Response& res) {
    std::error_code ec;
    const auto canonical_root = std::filesystem::weakly_canonical(config_.web_root, ec);
    if (ec || !std::filesystem::exists(canonical_root)) {
        res.status = 503;
        res.set_content("Henyali web frontend not built. Place compiled Vue 3 dist/ at web_root.", "text/plain");
        return;
    }

    std::string rel = req.path;
    if (rel.empty() || rel == "/") {
        rel = "/index.html";
    }
    // Strip leading slash
    while (!rel.empty() && (rel.front() == '/' || rel.front() == '\\')) {
        rel.erase(rel.begin());
    }
    auto candidate = std::filesystem::weakly_canonical(canonical_root / rel, ec);
    const std::string root_str = canonical_root.string();
    const std::string cand_str = candidate.string();

    // Path traversal guard
    if (ec || cand_str.compare(0, root_str.size(), root_str) != 0 ||
        !std::filesystem::exists(candidate, ec) || !std::filesystem::is_regular_file(candidate, ec)) {
        // SPA fallback to index.html for extension-less routes
        if (rel.find('.') == std::string::npos) {
            candidate = canonical_root / "index.html";
        } else {
            res.status = 404;
            res.set_content("Not Found", "text/plain");
            return;
        }
    }

    const auto bytes = storage::AtomicFileStore::read_file(candidate);
    if (!bytes) {
        res.status = 404;
        res.set_content("Not Found", "text/plain");
        return;
    }
    res.status = 200;
    res.set_content(reinterpret_cast<const char*>(bytes->data()),
                    bytes->size(),
                    guess_mime_type(candidate).c_str());
}

void ServerApp::register_routes() {
    server_.Get("/healthz", [](const httplib::Request&, httplib::Response& res) {
        res.status = 200;
        res.set_content(nlohmann::json{{"status", "ok"}, {"service", "henyali-server"}}.dump(),
                        "application/json; charset=utf-8");
    });

    server_.Get("/auth/google/start", [this](const httplib::Request&, httplib::Response& res) {
        if (config_.google_client_id.empty()) {
            res.status = 503;
            res.set_content(nlohmann::json{{"error", "google_oauth_not_configured"}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }
        const auto pkce = sync::GoogleOAuthClient::generate_pkce();
        const std::string redirect_uri = config_.public_base_url + "/auth/google/callback";
        (void)sessions_.create_pending_auth(pkce, redirect_uri);
        const std::string url = oauth_client_.build_authorization_url(redirect_uri, pkce, true);
        res.status = 302;
        res.set_header("Location", url);
    });

    server_.Get("/auth/google/callback", [this](const httplib::Request& req, httplib::Response& res) {
        if (req.has_param("error")) {
            res.status = 400;
            res.set_content(nlohmann::json{{"error", req.get_param_value("error")}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }
        const std::string state = req.get_param_value("state");
        const std::string code = req.get_param_value("code");
        const auto pending = sessions_.consume_pending_auth(state);
        if (!pending || code.empty()) {
            res.status = 400;
            res.set_content(nlohmann::json{{"error", "invalid_oauth_state"}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }

        std::string err;
        auto tokens = oauth_client_.exchange_code(code, pending->redirect_uri, pending->pkce.code_verifier, &err);
        if (!tokens) {
            spdlog::warn("OAuth token exchange failed: {}", err);
            res.status = 502;
            res.set_content(nlohmann::json{{"error", "oauth_exchange_failed"}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }

        // Strict single-user ownership check + immutable sub pinning
        if (!check_and_pin_owner(tokens->user)) {
            spdlog::warn("Rejected unauthorized Google login attempt (single-user lock active)");
            res.status = 403;
            res.set_content(
                nlohmann::json{
                    {"error", "forbidden_account"},
                    {"message", "This Henyali server is strictly locked to a single owner Google account."},
                }.dump(),
                "application/json; charset=utf-8");
            return;
        }

        token_store_.save(*tokens);
        const std::string sid = sessions_.create_session(tokens->user);
        std::string cookie = std::string(kSessionCookieName) + "=" + sid +
                             "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" +
                             std::to_string(config_.session_ttl_seconds);
        if (config_.secure_cookies) {
            cookie += "; Secure";
        }
        res.set_header("Set-Cookie", cookie);
        res.status = 302;
        res.set_header("Location", "/");
    });

    server_.Post("/auth/logout", [this](const httplib::Request& req, httplib::Response& res) {
        if (!verify_csrf_origin(req)) {
            res.status = 403;
            return;
        }
        const std::string sid = extract_cookie(req, kSessionCookieName);
        sessions_.destroy_session(sid);
        std::string cookie = std::string(kSessionCookieName) + "=; Path=/; HttpOnly; SameSite=Lax; Max-Age=0";
        if (config_.secure_cookies) {
            cookie += "; Secure";
        }
        res.set_header("Set-Cookie", cookie);
        res.status = 200;
        res.set_content(nlohmann::json{{"ok", true}}.dump(), "application/json; charset=utf-8");
    });

    server_.Get("/auth/me", [this](const httplib::Request& req, httplib::Response& res) {
        const std::string sid = extract_cookie(req, kSessionCookieName);
        const auto session = sessions_.get_session(sid);
        if (!session) {
            res.status = 200;
            res.set_content(
                nlohmann::json{
                    {"authenticated", false},
                    {"single_user", true},
                    {"oauth_configured", !config_.google_client_id.empty()},
                }.dump(),
                "application/json; charset=utf-8");
            return;
        }
        res.status = 200;
        res.set_content(
            nlohmann::json{
                {"authenticated", true},
                {"single_user", true},
                {"oauth_configured", !config_.google_client_id.empty()},
                {"user", {
                    {"sub", session->user.sub},
                    {"email", session->user.email},
                    {"name", session->user.name},
                    {"picture", session->user.picture},
                }},
            }.dump(),
            "application/json; charset=utf-8");
    });

    server_.Get("/api/v1/vault/meta", [this](const httplib::Request& req, httplib::Response& res) {
        if (!require_session(req, res)) {
            return;
        }
        std::string err;
        auto access = ensure_valid_access_token(&err);
        std::lock_guard<std::mutex> lock(state_mu_);
        bool remote_exists = !remote_file_id_.empty();
        uint64_t remote_size = 0;

        if (access) {
            if (auto rm = drive_client_.get_remote_meta(*access, &err)) {
                remote_exists = rm->exists;
                if (rm->exists) {
                    remote_file_id_ = rm->file_id;
                    remote_etag_ = rm->etag;
                    remote_head_revision_id_ = rm->head_revision_id;
                    remote_size = rm->size;
                    save_cached_meta();
                } else {
                    remote_file_id_.clear();
                    remote_etag_.clear();
                    remote_head_revision_id_.clear();
                    save_cached_meta();
                }
            }
        }

        const bool local_exists = vault_cache_.exists();
        uint64_t local_size = 0;
        if (local_exists) {
            std::error_code ec;
            local_size = std::filesystem::file_size(vault_cache_.path(), ec);
        }

        res.status = 200;
        res.set_content(
            nlohmann::json{
                {"exists", remote_exists || local_exists},
                {"local_exists", local_exists},
                {"remote_exists", remote_exists},
                {"size", remote_size > 0 ? remote_size : local_size},
                {"remote_file_id", remote_file_id_},
                {"etag", remote_etag_},
                {"head_revision_id", remote_head_revision_id_},
                {"last_sync_at", last_sync_at_},
            }.dump(),
            "application/json; charset=utf-8");
    });

    server_.Get("/api/v1/vault/blob", [this](const httplib::Request& req, httplib::Response& res) {
        if (!require_session(req, res)) {
            return;
        }
        std::string err;
        auto access = ensure_valid_access_token(&err);
        if (access) {
            const auto rm = drive_client_.get_remote_meta(*access, &err);
            if (rm && rm->exists) {
                if (auto dl = drive_client_.download_vault(*access, rm->file_id, &err)) {
                    vault_cache_.write_atomic(dl->bytes);
                    {
                        std::lock_guard<std::mutex> lock(state_mu_);
                        remote_file_id_ = dl->meta.file_id;
                        remote_etag_ = dl->meta.etag;
                        remote_head_revision_id_ = dl->meta.head_revision_id;
                        last_sync_at_ = crypto::utc_now_iso8601();
                        save_cached_meta();
                    }
                    if (!dl->meta.etag.empty()) {
                        res.set_header("ETag", dl->meta.etag);
                    }
                    res.status = 200;
                    res.set_content(reinterpret_cast<const char*>(dl->bytes.data()),
                                    dl->bytes.size(),
                                    "application/octet-stream");
                    return;
                }
            }
        }

        // Fallback to local encrypted cache
        if (const auto local = vault_cache_.read()) {
            std::lock_guard<std::mutex> lock(state_mu_);
            if (!remote_etag_.empty()) {
                res.set_header("ETag", remote_etag_);
            }
            res.status = 200;
            res.set_content(reinterpret_cast<const char*>(local->data()),
                            local->size(),
                            "application/octet-stream");
            return;
        }

        res.status = 404;
        res.set_content(nlohmann::json{{"error", "vault_not_found"}}.dump(),
                        "application/json; charset=utf-8");
    });

    server_.Put("/api/v1/vault/blob", [this](const httplib::Request& req, httplib::Response& res) {
        if (!verify_csrf_origin(req)) {
            res.status = 403;
            res.set_content(nlohmann::json{{"error", "csrf_origin_rejected"}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }
        if (!require_session(req, res)) {
            return;
        }
        if (!is_valid_envelope_magic(req.body)) {
            res.status = 400;
            res.set_content(nlohmann::json{{"error", "invalid_vault_envelope"}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }

        const std::string if_match = req.get_header_value("If-Match");
        std::string err;
        auto access = ensure_valid_access_token(&err);
        if (!access) {
            res.status = 502;
            res.set_content(nlohmann::json{{"error", "google_drive_unavailable"}, {"detail", err}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }

        std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(req.body.data()), req.body.size());

        std::string existing_file_id;
        {
            std::lock_guard<std::mutex> lock(state_mu_);
            existing_file_id = remote_file_id_;
        }
        if (existing_file_id.empty()) {
            if (auto rm = drive_client_.get_remote_meta(*access, &err); rm && rm->exists) {
                existing_file_id = rm->file_id;
            }
        }

        const auto prev_blob = vault_cache_.read();
        sync::RemoteUploadResult up;
        if (existing_file_id.empty()) {
            up = drive_client_.upload_new_vault(*access, bytes);
        } else {
            up = drive_client_.update_vault_conditional(*access, existing_file_id, bytes, if_match);
        }

        if (up.status == sync::UploadStatus::PreconditionFailed412) {
            res.status = 412;
            res.set_content(nlohmann::json{{"error", "precondition_failed"}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }
        if (up.status != sync::UploadStatus::Ok) {
            res.status = 502;
            res.set_content(nlohmann::json{{"error", "drive_upload_failed"}, {"detail", up.error}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }

        if (prev_blob && !prev_blob->empty()) {
            drive_client_.rotate_backup_snapshot(*access, *prev_blob);
        }
        vault_cache_.write_atomic(bytes);
        {
            std::lock_guard<std::mutex> lock(state_mu_);
            remote_file_id_ = up.meta.file_id.empty() ? existing_file_id : up.meta.file_id;
            remote_etag_ = up.meta.etag;
            remote_head_revision_id_ = up.meta.head_revision_id;
            last_sync_at_ = crypto::utc_now_iso8601();
            save_cached_meta();
        }
        if (!up.meta.etag.empty()) {
            res.set_header("ETag", up.meta.etag);
        }
        res.status = 200;
        res.set_content(
            nlohmann::json{
                {"ok", true},
                {"remote_file_id", up.meta.file_id},
                {"etag", up.meta.etag},
                {"head_revision_id", up.meta.head_revision_id},
                {"last_sync_at", last_sync_at_},
            }.dump(),
            "application/json; charset=utf-8");
    });

    server_.Post("/api/v1/vault/sync", [this](const httplib::Request& req, httplib::Response& res) {
        if (!verify_csrf_origin(req)) {
            res.status = 403;
            return;
        }
        if (!require_session(req, res)) {
            return;
        }
        std::string err;
        auto access = ensure_valid_access_token(&err);
        if (!access) {
            res.status = 502;
            res.set_content(nlohmann::json{{"error", err}}.dump(), "application/json; charset=utf-8");
            return;
        }
        auto rm = drive_client_.get_remote_meta(*access, &err);
        if (!rm) {
            res.status = 502;
            res.set_content(nlohmann::json{{"error", err}}.dump(), "application/json; charset=utf-8");
            return;
        }
        if (rm->exists) {
            std::lock_guard<std::mutex> lock(state_mu_);
            remote_file_id_ = rm->file_id;
            remote_etag_ = rm->etag;
            remote_head_revision_id_ = rm->head_revision_id;
            last_sync_at_ = crypto::utc_now_iso8601();
            save_cached_meta();
        }
        res.status = 200;
        res.set_content(
            nlohmann::json{
                {"exists", rm->exists},
                {"remote_file_id", rm->file_id},
                {"etag", rm->etag},
                {"head_revision_id", rm->head_revision_id},
                {"last_sync_at", last_sync_at_},
            }.dump(),
            "application/json; charset=utf-8");
    });

    // Catch-all for Vue 3 SPA static files & history fallback
    server_.Get(R"(.*)", [this](const httplib::Request& req, httplib::Response& res) {
        if (req.path.rfind("/api/", 0) == 0 || req.path.rfind("/auth/", 0) == 0) {
            res.status = 404;
            res.set_content(nlohmann::json{{"error", "not_found"}}.dump(),
                            "application/json; charset=utf-8");
            return;
        }
        serve_static_file(req, res);
    });
}

int ServerApp::bind_and_run() {
    spdlog::info("Henyali zero-knowledge server listening on {}:{}", config_.bind_host, config_.port);
    if (!server_.listen(config_.bind_host, config_.port)) {
        spdlog::error("Failed to bind {}:{}", config_.bind_host, config_.port);
        return 1;
    }
    return 0;
}

int ServerApp::bind_ephemeral_for_test() {
    return server_.bind_to_any_port(config_.bind_host);
}

void ServerApp::run_after_bind() {
    server_.listen_after_bind();
}

void ServerApp::stop() {
    server_.stop();
}

} // namespace henyali::server
