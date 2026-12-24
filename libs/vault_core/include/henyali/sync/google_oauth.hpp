#pragma once

#include "henyali/sync/http_client.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace henyali::sync {

constexpr const char* kGoogleDriveAppDataScope =
    "openid email profile https://www.googleapis.com/auth/drive.appdata";

struct GoogleOAuthConfig {
    std::string client_id;
    std::string client_secret; // Required by Google token endpoint even for Desktop PKCE clients
    std::string auth_endpoint = "https://accounts.google.com/o/oauth2/v2/auth";
    std::string token_endpoint = "https://oauth2.googleapis.com/token";
    std::string userinfo_endpoint = "https://openidconnect.googleapis.com/v1/userinfo";
    std::string revoke_endpoint = "https://oauth2.googleapis.com/revoke";
    std::string scope = kGoogleDriveAppDataScope;
};

struct GoogleUserInfo {
    std::string sub;
    std::string email;
    bool email_verified = false;
    std::string name;
    std::string picture;
};

struct GoogleTokenSet {
    std::string access_token;
    std::string refresh_token;
    std::string id_token;
    int64_t expires_at_unix = 0;
    std::string scope;
    GoogleUserInfo user;

    [[nodiscard]] bool is_expired(int64_t skew_seconds = 60) const noexcept;
};

struct PkceChallenge {
    std::string code_verifier;
    std::string code_challenge; // S256 base64url
    std::string state;
    std::string nonce;
};

class GoogleOAuthClient {
public:
    GoogleOAuthClient(GoogleOAuthConfig config, IHttpClient& http);

    [[nodiscard]] static PkceChallenge generate_pkce();

    [[nodiscard]] std::string build_authorization_url(const std::string& redirect_uri,
                                                      const PkceChallenge& pkce,
                                                      bool force_consent = true) const;

    [[nodiscard]] std::optional<GoogleTokenSet> exchange_code(const std::string& code,
                                                              const std::string& redirect_uri,
                                                              const std::string& code_verifier,
                                                              std::string* out_error = nullptr) const;

    [[nodiscard]] std::optional<GoogleTokenSet> refresh_token(const GoogleTokenSet& existing,
                                                              std::string* out_error = nullptr) const;

    [[nodiscard]] std::optional<GoogleUserInfo> fetch_userinfo(const std::string& access_token,
                                                               std::string* out_error = nullptr) const;

    void revoke_token(const std::string& token) const;

    /// Decode OIDC id_token JWT payload claims (sub/email/name/picture) without external JWT deps.
    /// Safe when received directly over verified TLS from Google's token endpoint (OIDC Core §3.1.3.7).
    [[nodiscard]] static std::optional<GoogleUserInfo> parse_id_token_claims(const std::string& id_token);

    /// Desktop Installed-App flow: binds ephemeral 127.0.0.1 loopback HTTP server, invokes open_browser(url),
    /// waits for Google callback, validates `state`, and exchanges code via PKCE.
    [[nodiscard]] std::optional<GoogleTokenSet> run_desktop_loopback_flow(
        const std::function<bool(const std::string& auth_url)>& open_browser,
        int timeout_seconds = 180,
        std::string* out_error = nullptr,
        std::atomic<bool>* cancel_flag = nullptr) const;

    [[nodiscard]] const GoogleOAuthConfig& config() const noexcept { return config_; }

private:
    GoogleOAuthConfig config_;
    IHttpClient& http_;
};

} // namespace henyali::sync
