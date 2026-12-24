#pragma once

#include "henyali/sync/google_oauth.hpp"
#include "henyali/sync/http_client.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace henyali::sync {

struct CloudBrokerSession {
    std::string broker_url;
    std::string session_token;
    std::string device_id;
    int64_t expires_at_unix = 0;
    GoogleUserInfo user;
};

struct DriveAccessTokenResult {
    bool ok = false;
    std::string access_token;
    int64_t expires_at_unix = 0;
    std::string error_code;    // e.g. "DEVICE_REVOKED", "GOOGLE_REAUTH_REQUIRED", "NETWORK"
    std::string error_message;
};

struct SyncHeartbeatPayload {
    std::string drive_file_id;
    uint64_t revision = 0;
    std::string ciphertext_sha256; // 64-char lowercase hex SHA-256 of vault.v1.enc
    uint64_t byte_size = 0;
    bool has_prev_backup = false;
};

struct SyncHeartbeatResult {
    bool ok = false;
    bool rollback_warning = false;
    uint64_t expected_revision = 0;
    std::string error;
};

struct CloudBrokerLoginOutcome {
    CloudBrokerSession session;
    DriveAccessTokenResult initial_drive_token;
};

/// Client for Henyali's zero-knowledge Cloud Auth & Security Broker (Deno Deploy + Neon Postgres).
/// Keeps Google `client_secret` off desktop PCs, manages device-scoped sessions, mints short-lived
/// Google Drive `appDataFolder` access tokens on demand, and reports non-sensitive sync health heartbeats.
class CloudAuthBrokerClient {
public:
    CloudAuthBrokerClient(std::string broker_url, IHttpClient& http);

    [[nodiscard]] const std::string& broker_url() const noexcept { return broker_url_; }

    /// Normalizes a broker base URL (trims whitespace and trailing slashes).
    [[nodiscard]] static std::string normalize_url(const std::string& url);

    /// Validates that a broker URL uses https:// (or http://127.0.0.1 / http://localhost for local dev).
    [[nodiscard]] static bool is_valid_broker_url(const std::string& url);

    /// Builds `<broker_url>/auth/desktop/start?...` URL for browser sign-in.
    [[nodiscard]] std::string build_desktop_start_url(const PkceChallenge& pkce,
                                                        int redirect_port,
                                                        const std::string& device_uuid,
                                                        const std::string& device_name,
                                                        const std::string& app_version) const;

    /// Exchanges a 60-second single-use desktop authorization code + PKCE verifier for a device session.
    [[nodiscard]] std::optional<CloudBrokerLoginOutcome> exchange_desktop_code(
        const std::string& code,
        const std::string& code_verifier,
        const std::string& device_uuid,
        std::string* out_error = nullptr) const;

    /// Full desktop loopback PKCE broker login flow (cancellable via `cancel_flag`).
    [[nodiscard]] std::optional<CloudBrokerLoginOutcome> run_desktop_broker_login(
        const std::function<bool(const std::string& auth_url)>& open_browser,
        const std::string& device_uuid,
        const std::string& device_name,
        const std::string& app_version,
        int timeout_seconds = 180,
        std::string* out_error = nullptr,
        std::atomic<bool>* cancel_flag = nullptr) const;

    /// Mints a short-lived (1-hour) Google Drive access token on demand for a non-revoked device session.
    [[nodiscard]] DriveAccessTokenResult fetch_drive_access_token(const CloudBrokerSession& session) const;

    /// Sends non-sensitive vault sync health metadata (no plaintext, keys, or ciphertext bytes).
    [[nodiscard]] SyncHeartbeatResult post_sync_heartbeat(const CloudBrokerSession& session,
                                                          const SyncHeartbeatPayload& payload) const;

    /// Records Emergency Recovery Card acknowledgment timestamp on the account (never transmits key!).
    [[nodiscard]] bool confirm_recovery_kit(const CloudBrokerSession& session,
                                            std::string* out_error = nullptr) const;

    /// Revokes the current device session on the broker (best-effort).
    void logout(const CloudBrokerSession& session) const;

private:
    std::string broker_url_;
    IHttpClient& http_;
};

} // namespace henyali::sync
