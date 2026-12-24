#include "henyali/sync/google_oauth.hpp"

#include "henyali/crypto/primitives.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#ifdef _WIN32
#include <winsock2.h>
#endif
#include <httplib.h>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

namespace henyali::sync {

namespace {

int64_t unix_now_seconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace

bool GoogleTokenSet::is_expired(int64_t skew_seconds) const noexcept {
    if (access_token.empty()) {
        return true;
    }
    return unix_now_seconds() + skew_seconds >= expires_at_unix;
}

GoogleOAuthClient::GoogleOAuthClient(GoogleOAuthConfig config, IHttpClient& http)
    : config_(std::move(config)), http_(http) {}

PkceChallenge GoogleOAuthClient::generate_pkce() {
    PkceChallenge pkce;
    pkce.code_verifier = crypto::base64url_encode(crypto::random_bytes(32));
    const auto digest = crypto::sha256(
        {reinterpret_cast<const uint8_t*>(pkce.code_verifier.data()), pkce.code_verifier.size()});
    pkce.code_challenge = crypto::base64url_encode(digest);
    pkce.state = crypto::base64url_encode(crypto::random_bytes(24));
    pkce.nonce = crypto::base64url_encode(crypto::random_bytes(24));
    return pkce;
}

std::string GoogleOAuthClient::build_authorization_url(const std::string& redirect_uri,
                                                       const PkceChallenge& pkce,
                                                       bool force_consent) const {
    std::vector<std::pair<std::string, std::string>> params = {
        {"client_id", config_.client_id},
        {"redirect_uri", redirect_uri},
        {"response_type", "code"},
        {"scope", config_.scope},
        {"access_type", "offline"},
        {"code_challenge", pkce.code_challenge},
        {"code_challenge_method", "S256"},
        {"state", pkce.state},
        {"nonce", pkce.nonce},
    };
    if (force_consent) {
        params.emplace_back("prompt", "consent");
    }
    return config_.auth_endpoint + "?" + build_form_urlencoded(params);
}

std::optional<GoogleUserInfo> GoogleOAuthClient::parse_id_token_claims(const std::string& id_token) {
    const auto dot1 = id_token.find('.');
    if (dot1 == std::string::npos) {
        return std::nullopt;
    }
    const auto dot2 = id_token.find('.', dot1 + 1);
    if (dot2 == std::string::npos) {
        return std::nullopt;
    }
    try {
        const auto payload_b64 = id_token.substr(dot1 + 1, dot2 - dot1 - 1);
        const auto payload_bytes = crypto::base64url_decode(payload_b64);
        const std::string_view sv(reinterpret_cast<const char*>(payload_bytes.data()), payload_bytes.size());
        const auto j = nlohmann::json::parse(sv, nullptr, true);
        GoogleUserInfo info;
        info.sub = j.value("sub", "");
        info.email = j.value("email", "");
        info.email_verified = j.value("email_verified", false);
        info.name = j.value("name", "");
        info.picture = j.value("picture", "");
        if (info.sub.empty()) {
            return std::nullopt;
        }
        return info;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::optional<GoogleUserInfo> GoogleOAuthClient::fetch_userinfo(const std::string& access_token,
                                                                std::string* out_error) const {
    HttpRequest req;
    req.method = "GET";
    req.url = config_.userinfo_endpoint;
    req.headers["Authorization"] = "Bearer " + access_token;

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        if (out_error != nullptr) {
            *out_error = resp.error.empty()
                             ? ("userinfo failed HTTP " + std::to_string(resp.status_code))
                             : resp.error;
        }
        return std::nullopt;
    }
    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        GoogleUserInfo info;
        info.sub = j.value("sub", "");
        info.email = j.value("email", "");
        info.email_verified = j.value("email_verified", false);
        info.name = j.value("name", "");
        info.picture = j.value("picture", "");
        if (info.sub.empty()) {
            return std::nullopt;
        }
        return info;
    } catch (const std::exception& e) {
        if (out_error != nullptr) {
            *out_error = std::string("userinfo JSON error: ") + e.what();
        }
        return std::nullopt;
    }
}

std::optional<GoogleTokenSet> GoogleOAuthClient::exchange_code(const std::string& code,
                                                               const std::string& redirect_uri,
                                                               const std::string& code_verifier,
                                                               std::string* out_error) const {
    std::vector<std::pair<std::string, std::string>> params = {
        {"grant_type", "authorization_code"},
        {"code", code},
        {"client_id", config_.client_id},
        {"redirect_uri", redirect_uri},
        {"code_verifier", code_verifier},
    };
    if (!config_.client_secret.empty()) {
        params.emplace_back("client_secret", config_.client_secret);
    }
    const std::string form = build_form_urlencoded(params);

    HttpRequest req;
    req.method = "POST";
    req.url = config_.token_endpoint;
    req.headers["Content-Type"] = "application/x-www-form-urlencoded";
    req.body.assign(form.begin(), form.end());

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        if (out_error != nullptr) {
            *out_error = resp.error.empty()
                             ? ("token exchange failed HTTP " + std::to_string(resp.status_code) + ": " +
                                resp.body_string())
                             : resp.error;
        }
        return std::nullopt;
    }

    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        GoogleTokenSet tokens;
        tokens.access_token = j.at("access_token").get<std::string>();
        tokens.refresh_token = j.value("refresh_token", "");
        tokens.id_token = j.value("id_token", "");
        tokens.scope = j.value("scope", "");
        const int64_t expires_in = j.value("expires_in", int64_t{3600});
        tokens.expires_at_unix = unix_now_seconds() + expires_in;

        if (!tokens.id_token.empty()) {
            if (auto u = parse_id_token_claims(tokens.id_token)) {
                tokens.user = std::move(*u);
            }
        }
        if (tokens.user.sub.empty()) {
            if (auto u = fetch_userinfo(tokens.access_token)) {
                tokens.user = std::move(*u);
            }
        }
        return tokens;
    } catch (const std::exception& e) {
        if (out_error != nullptr) {
            *out_error = std::string("token parse error: ") + e.what();
        }
        return std::nullopt;
    }
}

std::optional<GoogleTokenSet> GoogleOAuthClient::refresh_token(const GoogleTokenSet& existing,
                                                               std::string* out_error) const {
    if (existing.refresh_token.empty()) {
        if (out_error != nullptr) {
            *out_error = "No refresh token available";
        }
        return std::nullopt;
    }
    std::vector<std::pair<std::string, std::string>> params = {
        {"grant_type", "refresh_token"},
        {"client_id", config_.client_id},
        {"refresh_token", existing.refresh_token},
    };
    if (!config_.client_secret.empty()) {
        params.emplace_back("client_secret", config_.client_secret);
    }
    const std::string form = build_form_urlencoded(params);

    HttpRequest req;
    req.method = "POST";
    req.url = config_.token_endpoint;
    req.headers["Content-Type"] = "application/x-www-form-urlencoded";
    req.body.assign(form.begin(), form.end());

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        if (out_error != nullptr) {
            *out_error = resp.error.empty()
                             ? ("token refresh failed HTTP " + std::to_string(resp.status_code))
                             : resp.error;
        }
        return std::nullopt;
    }
    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        GoogleTokenSet updated = existing;
        updated.access_token = j.at("access_token").get<std::string>();
        if (j.contains("refresh_token") && !j.at("refresh_token").get<std::string>().empty()) {
            updated.refresh_token = j.at("refresh_token").get<std::string>();
        }
        if (j.contains("id_token")) {
            updated.id_token = j.at("id_token").get<std::string>();
        }
        updated.expires_at_unix = unix_now_seconds() + j.value("expires_in", int64_t{3600});
        return updated;
    } catch (const std::exception& e) {
        if (out_error != nullptr) {
            *out_error = std::string("refresh parse error: ") + e.what();
        }
        return std::nullopt;
    }
}

void GoogleOAuthClient::revoke_token(const std::string& token) const {
    if (token.empty()) {
        return;
    }
    const std::string form = build_form_urlencoded({{"token", token}});
    HttpRequest req;
    req.method = "POST";
    req.url = config_.revoke_endpoint;
    req.headers["Content-Type"] = "application/x-www-form-urlencoded";
    req.body.assign(form.begin(), form.end());
    (void)http_.send(req);
}

std::optional<GoogleTokenSet> GoogleOAuthClient::run_desktop_loopback_flow(
    const std::function<bool(const std::string& auth_url)>& open_browser,
    int timeout_seconds,
    std::string* out_error,
    std::atomic<bool>* cancel_flag) const {
    if (config_.client_id.empty()) {
        if (out_error != nullptr) {
            *out_error = "Google OAuth client_id is not configured";
        }
        return std::nullopt;
    }

    const PkceChallenge pkce = generate_pkce();
    httplib::Server svr;
    const int port = svr.bind_to_any_port("127.0.0.1");
    if (port <= 0) {
        if (out_error != nullptr) {
            *out_error = "Failed to bind 127.0.0.1 loopback port for Google OAuth";
        }
        return std::nullopt;
    }

    const std::string redirect_uri = "http://127.0.0.1:" + std::to_string(port) + "/oauth/callback";
    std::mutex mu;
    std::condition_variable cv;
    bool received = false;
    std::string auth_code;
    std::string oauth_error;

    svr.Get("/oauth/callback", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mu);
        const auto state = req.get_param_value("state");
        if (state != pkce.state) {
            oauth_error = "OAuth state mismatch (possible CSRF)";
            res.status = 400;
            res.set_content(
                "<!doctype html><html><body style='font-family:system-ui;background:#090d12;color:#e6edf5;"
                "display:grid;place-items:center;height:100vh;margin:0'><div><h2>Sign-in Rejected</h2>"
                "<p>Invalid OAuth state parameter. You may close this tab.</p></div></body></html>",
                "text/html; charset=utf-8");
        } else if (req.has_param("error")) {
            oauth_error = req.get_param_value("error");
            res.status = 400;
            res.set_content(
                "<!doctype html><html><body style='font-family:system-ui;background:#090d12;color:#e6edf5;"
                "display:grid;place-items:center;height:100vh;margin:0'><div><h2>Sign-in Cancelled</h2>"
                "<p>Google returned an authorization error. You may close this tab.</p></div></body></html>",
                "text/html; charset=utf-8");
        } else if (req.has_param("code")) {
            auth_code = req.get_param_value("code");
            res.status = 200;
            res.set_content(
                "<!doctype html><html><body style='font-family:system-ui,-apple-system,sans-serif;background:#faf9f7;color:#18181b;"
                "display:grid;place-items:center;height:100vh;margin:0'><div style='text-align:center;max-width:420px;padding:32px;"
                "background:#fff;border:1px solid #e6e2da;border-radius:16px;box-shadow:0 8px 30px rgba(0,0,0,0.06)'>"
                "<h2 style='color:#059669;margin:0 0 8px'>You're signed in to Henyali</h2>"
                "<p style='color:#52525b;margin:0;line-height:1.5'>Your Google account is now linked for encrypted backups. "
                "You can close this tab and return to the app.</p></div></body></html>",
                "text/html; charset=utf-8");
        } else {
            oauth_error = "Missing authorization code";
            res.status = 400;
            res.set_content("Missing code", "text/plain");
        }
        received = true;
        cv.notify_one();
    });

    std::thread server_thread([&]() { svr.listen_after_bind(); });
    const std::string auth_url = build_authorization_url(redirect_uri, pkce, true);
    const bool opened = open_browser(auth_url);
    if (!opened) {
        svr.stop();
        server_thread.join();
        if (out_error != nullptr) {
            *out_error = "Failed to open system default browser";
        }
        return std::nullopt;
    }

    bool cancelled = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_seconds);
    {
        std::unique_lock<std::mutex> lock(mu);
        while (!received && std::chrono::steady_clock::now() < deadline) {
            if (cancel_flag != nullptr && cancel_flag->load()) {
                cancelled = true;
                break;
            }
            cv.wait_for(lock, std::chrono::milliseconds(100));
        }
    }
    svr.stop();
    server_thread.join();

    if (cancelled) {
        if (out_error != nullptr) {
            *out_error = "Sign-in cancelled";
        }
        return std::nullopt;
    }
    if (!received) {
        if (out_error != nullptr) {
            *out_error = "Google sign-in timed out. Please try again.";
        }
        return std::nullopt;
    }
    if (!oauth_error.empty()) {
        if (out_error != nullptr) {
            *out_error = oauth_error;
        }
        return std::nullopt;
    }
    return exchange_code(auth_code, redirect_uri, pkce.code_verifier, out_error);
}

} // namespace henyali::sync
