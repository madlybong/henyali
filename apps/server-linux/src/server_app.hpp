#pragma once

#include "config.hpp"
#include "session_manager.hpp"

#include "henyali/storage/atomic_file_store.hpp"
#include "henyali/sync/google_drive_appdata.hpp"
#include "henyali/sync/google_oauth.hpp"
#include "henyali/sync/http_client.hpp"
#include "henyali/sync/token_store.hpp"

#ifdef _WIN32
#include <winsock2.h>
#endif
#include <httplib.h>
#include <memory>
#include <mutex>
#include <string>

namespace henyali::server {

/// Zero-knowledge single-user HTTP server (`henyali-server`).
/// Handles:
/// - Single-user Google OAuth2 login (email allowlist + immutable `sub` pinning)
/// - Encrypted OAuth refresh token storage
/// - Opaque `vault.v1.enc` caching & Google Drive `appDataFolder` optimistic-locking relay
/// - Strict CSP/security headers + static Vue 3 SPA serving
/// NEVER sees or stores the user's Master Password, DEK, or plaintext secrets.
class ServerApp {
public:
    explicit ServerApp(ServerConfig config);

    [[nodiscard]] int bind_and_run();
    [[nodiscard]] int bind_ephemeral_for_test();
    void run_after_bind();
    void stop();

private:
    void register_routes();
    void apply_security_headers(const httplib::Request& req, httplib::Response& res) const;
    [[nodiscard]] bool verify_csrf_origin(const httplib::Request& req) const;
    [[nodiscard]] std::string extract_cookie(const httplib::Request& req, const std::string& name) const;
    [[nodiscard]] std::optional<SessionRecord> require_session(const httplib::Request& req,
                                                               httplib::Response& res);
    [[nodiscard]] std::optional<std::string> ensure_valid_access_token(std::string* out_error);
    [[nodiscard]] bool check_and_pin_owner(const sync::GoogleUserInfo& user);

    void load_cached_meta();
    void save_cached_meta();
    void serve_static_file(const httplib::Request& req, httplib::Response& res);

    ServerConfig config_;
    httplib::Server server_;
    SessionManager sessions_;
    sync::CurlHttpClient http_client_;
    sync::GoogleOAuthClient oauth_client_;
    sync::GoogleDriveAppDataClient drive_client_;
    sync::TokenStore token_store_;
    storage::AtomicFileStore vault_cache_;

    std::mutex state_mu_;
    std::string pinned_owner_sub_;
    std::string remote_file_id_;
    std::string remote_etag_;
    std::string remote_head_revision_id_;
    std::string last_sync_at_;
};

} // namespace henyali::server
