#include "henyali/sync/cloud_auth_broker.hpp"

#include <atomic>
#include <cctype>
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

int64_t broker_unix_now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string trim_ascii(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.erase(s.begin());
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    return s;
}

std::string parse_json_error_field(const std::string& body, const std::string& field, const std::string& fallback) {
    try {
        const auto j = nlohmann::json::parse(body, nullptr, true);
        if (j.contains(field) && j.at(field).is_string()) {
            return j.at(field).get<std::string>();
        }
    } catch (...) {
    }
    return fallback;
}

} // namespace

std::string CloudAuthBrokerClient::normalize_url(const std::string& url) {
    std::string s = trim_ascii(url);
    while (!s.empty() && s.back() == '/') {
        s.pop_back();
    }
    return s;
}

bool CloudAuthBrokerClient::is_valid_broker_url(const std::string& url) {
    const std::string clean = normalize_url(url);
    if (clean.empty()) return false;
    if (clean.rfind("https://", 0) == 0) {
        return clean.size() > 8;
    }
    // Permit plain HTTP strictly for local loopback testing/development
    if (clean.rfind("http://127.0.0.1", 0) == 0 || clean.rfind("http://localhost", 0) == 0) {
        return true;
    }
    return false;
}

CloudAuthBrokerClient::CloudAuthBrokerClient(std::string broker_url, IHttpClient& http)
    : broker_url_(normalize_url(broker_url)), http_(http) {}

std::string CloudAuthBrokerClient::build_desktop_start_url(const PkceChallenge& pkce,
                                                           int redirect_port,
                                                           const std::string& device_uuid,
                                                           const std::string& device_name,
                                                           const std::string& app_version) const {
    const std::string query = build_form_urlencoded({
        {"code_challenge", pkce.code_challenge},
        {"state", pkce.state},
        {"redirect_port", std::to_string(redirect_port)},
        {"device_uuid", device_uuid},
        {"device_name", device_name},
        {"app_version", app_version},
    });
    return broker_url_ + "/auth/desktop/start?" + query;
}

std::optional<CloudBrokerLoginOutcome> CloudAuthBrokerClient::exchange_desktop_code(
    const std::string& code,
    const std::string& code_verifier,
    const std::string& device_uuid,
    std::string* out_error) const {
    const std::string body = nlohmann::json{
        {"code", code},
        {"code_verifier", code_verifier},
        {"device_uuid", device_uuid},
    }.dump();

    HttpRequest req;
    req.method = "POST";
    req.url = broker_url_ + "/api/v1/auth/desktop/exchange";
    req.headers["Content-Type"] = "application/json";
    req.body.assign(body.begin(), body.end());

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        if (out_error != nullptr) {
            const std::string fallback =
                resp.error.empty() ? ("Broker exchange failed (HTTP " + std::to_string(resp.status_code) + ")")
                                   : resp.error;
            *out_error = parse_json_error_field(resp.body_string(), "message", fallback);
        }
        return std::nullopt;
    }

    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        CloudBrokerLoginOutcome outcome;
        outcome.session.broker_url = broker_url_;
        outcome.session.session_token = j.at("session_token").get<std::string>();
        outcome.session.device_id = j.value("device_id", "");
        outcome.session.expires_at_unix = j.value("expires_at_unix", broker_unix_now() + 90 * 86400);

        if (j.contains("user") && j.at("user").is_object()) {
            const auto& u = j.at("user");
            outcome.session.user.sub = u.value("sub", "");
            outcome.session.user.email = u.value("email", "");
            outcome.session.user.name = u.value("name", "");
            outcome.session.user.picture = u.value("picture", "");
            outcome.session.user.email_verified = true;
        }
        if (j.contains("drive_token") && j.at("drive_token").is_object()) {
            const auto& dt = j.at("drive_token");
            outcome.initial_drive_token.ok = true;
            outcome.initial_drive_token.access_token = dt.value("access_token", "");
            outcome.initial_drive_token.expires_at_unix =
                dt.value("expires_at_unix", broker_unix_now() + 3600);
        }
        return outcome;
    } catch (const std::exception& e) {
        if (out_error != nullptr) {
            *out_error = std::string("Invalid broker response: ") + e.what();
        }
        return std::nullopt;
    }
}

std::optional<CloudBrokerLoginOutcome> CloudAuthBrokerClient::run_desktop_broker_login(
    const std::function<bool(const std::string& auth_url)>& open_browser,
    const std::string& device_uuid,
    const std::string& device_name,
    const std::string& app_version,
    int timeout_seconds,
    std::string* out_error,
    std::atomic<bool>* cancel_flag) const {
    if (!is_valid_broker_url(broker_url_)) {
        if (out_error != nullptr) {
            *out_error = "Cloud Auth Broker URL must use https:// (or localhost for development).";
        }
        return std::nullopt;
    }

    const PkceChallenge pkce = GoogleOAuthClient::generate_pkce();
    httplib::Server svr;
    const int port = svr.bind_to_any_port("127.0.0.1");
    if (port <= 0) {
        if (out_error != nullptr) {
            *out_error = "Failed to bind local 127.0.0.1 port for Google sign-in.";
        }
        return std::nullopt;
    }

    std::mutex mu;
    std::condition_variable cv;
    bool received = false;
    std::string auth_code;
    std::string flow_error;

    svr.Get("/callback", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mu);
        const auto state = req.get_param_value("state");
        if (state != pkce.state) {
            flow_error = "Sign-in state mismatch (possible CSRF).";
            res.status = 400;
            res.set_content(
                "<!doctype html><html><body style='font-family:system-ui;background:#111317;color:#eceef2;"
                "display:grid;place-items:center;height:100vh;margin:0'><div><h2>Sign-in Rejected</h2>"
                "<p>Invalid state parameter. You may close this tab.</p></div></body></html>",
                "text/html; charset=utf-8");
            received = true;
            cv.notify_one();
            return;
        }
        if (req.has_param("error")) {
            flow_error = "Google sign-in cancelled: " + req.get_param_value("error");
            res.status = 400;
            res.set_content(
                "<!doctype html><html><body style='font-family:system-ui;background:#111317;color:#eceef2;"
                "display:grid;place-items:center;height:100vh;margin:0'><div><h2>Sign-in Cancelled</h2>"
                "<p>You can close this tab and return to Henyali.</p></div></body></html>",
                "text/html; charset=utf-8");
            received = true;
            cv.notify_one();
            return;
        }
        auth_code = req.get_param_value("code");
        if (auth_code.empty()) {
            flow_error = "No authorization code returned from broker.";
            res.status = 400;
        } else {
            res.status = 200;
            res.set_content(
                "<!doctype html><html><body style='font-family:system-ui;background:#0a0a0c;color:#f5f5f7;"
                "display:grid;place-items:center;height:100vh;margin:0'><div style='text-align:center'>"
                "<h2 style='color:#f43f5e'>You're signed in to Henyali</h2>"
                "<p style='color:#a1a1a6'>You can close this browser tab and return to the desktop app.</p>"
                "</div></body></html>",
                "text/html; charset=utf-8");
        }
        received = true;
        cv.notify_one();
    });

    std::thread server_thread([&]() { svr.listen_after_bind(); });

    const std::string start_url =
        build_desktop_start_url(pkce, port, device_uuid, device_name, app_version);
    if (!open_browser(start_url)) {
        svr.stop();
        server_thread.join();
        if (out_error != nullptr) {
            *out_error = "Could not open your web browser for Google sign-in.";
        }
        return std::nullopt;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_seconds);
    bool cancelled = false;
    {
        std::unique_lock<std::mutex> lock(mu);
        while (!received) {
            if (cancel_flag != nullptr && cancel_flag->load()) {
                cancelled = true;
                break;
            }
            if (std::chrono::steady_clock::now() >= deadline) {
                break;
            }
            cv.wait_for(lock, std::chrono::milliseconds(150));
        }
    }

    svr.stop();
    server_thread.join();

    if (cancelled) {
        if (out_error != nullptr) *out_error = "Sign-in cancelled.";
        return std::nullopt;
    }
    if (!received) {
        if (out_error != nullptr) *out_error = "Sign-in timed out. Please try again.";
        return std::nullopt;
    }
    if (!flow_error.empty()) {
        if (out_error != nullptr) *out_error = flow_error;
        return std::nullopt;
    }

    return exchange_desktop_code(auth_code, pkce.code_verifier, device_uuid, out_error);
}

DriveAccessTokenResult CloudAuthBrokerClient::fetch_drive_access_token(
    const CloudBrokerSession& session) const {
    DriveAccessTokenResult result;
    if (session.session_token.empty()) {
        result.error_code = "UNAUTHORIZED";
        result.error_message = "Not signed in to Henyali Cloud Auth.";
        return result;
    }

    HttpRequest req;
    req.method = "POST";
    req.url = broker_url_ + "/api/v1/auth/drive-token";
    req.headers["Authorization"] = "Bearer " + session.session_token;
    req.headers["Content-Type"] = "application/json";
    const std::string body = "{}";
    req.body.assign(body.begin(), body.end());

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        if (resp.status_code == 0) {
            result.error_code = "NETWORK";
            result.error_message = resp.error.empty() ? "Could not reach Henyali Cloud Auth." : resp.error;
            return result;
        }
        result.error_code =
            parse_json_error_field(resp.body_string(), "error", resp.status_code == 401 ? "UNAUTHORIZED" : "SERVER_ERROR");
        result.error_message = parse_json_error_field(
            resp.body_string(),
            "message",
            "Could not refresh Google Drive token (HTTP " + std::to_string(resp.status_code) + ").");
        return result;
    }

    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        result.ok = true;
        result.access_token = j.at("access_token").get<std::string>();
        result.expires_at_unix = j.value("expires_at_unix", broker_unix_now() + 3600);
        return result;
    } catch (const std::exception& e) {
        result.error_code = "INVALID_RESPONSE";
        result.error_message = std::string("Invalid drive-token JSON: ") + e.what();
        return result;
    }
}

SyncHeartbeatResult CloudAuthBrokerClient::post_sync_heartbeat(
    const CloudBrokerSession& session,
    const SyncHeartbeatPayload& payload) const {
    SyncHeartbeatResult out;
    if (session.session_token.empty()) {
        out.error = "No broker session";
        return out;
    }
    const std::string body = nlohmann::json{
        {"drive_file_id", payload.drive_file_id},
        {"revision", payload.revision},
        {"ciphertext_sha256", payload.ciphertext_sha256},
        {"byte_size", payload.byte_size},
        {"has_prev_backup", payload.has_prev_backup},
    }.dump();

    HttpRequest req;
    req.method = "POST";
    req.url = broker_url_ + "/api/v1/account/sync-heartbeat";
    req.headers["Authorization"] = "Bearer " + session.session_token;
    req.headers["Content-Type"] = "application/json";
    req.body.assign(body.begin(), body.end());

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        out.error = resp.error.empty()
                        ? parse_json_error_field(resp.body_string(), "message",
                                                 "Heartbeat failed HTTP " + std::to_string(resp.status_code))
                        : resp.error;
        return out;
    }
    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        out.ok = j.value("ok", true);
        out.rollback_warning = j.value("rollback_warning", false);
        out.expected_revision = j.value("expected_revision", uint64_t{0});
        return out;
    } catch (const std::exception& e) {
        out.error = e.what();
        return out;
    }
}

bool CloudAuthBrokerClient::confirm_recovery_kit(const CloudBrokerSession& session,
                                                 std::string* out_error) const {
    if (session.session_token.empty()) {
        if (out_error) *out_error = "No active broker session.";
        return false;
    }
    HttpRequest req;
    req.method = "POST";
    req.url = broker_url_ + "/api/v1/account/recovery-kit-confirm";
    req.headers["Authorization"] = "Bearer " + session.session_token;
    req.headers["Content-Type"] = "application/json";
    const std::string body = "{}";
    req.body.assign(body.begin(), body.end());

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        if (out_error) {
            *out_error = parse_json_error_field(
                resp.body_string(), "message", "Recovery kit confirmation failed.");
        }
        return false;
    }
    return true;
}

void CloudAuthBrokerClient::logout(const CloudBrokerSession& session) const {
    if (session.session_token.empty() || broker_url_.empty()) {
        return;
    }
    HttpRequest req;
    req.method = "POST";
    req.url = broker_url_ + "/api/v1/auth/logout";
    req.headers["Authorization"] = "Bearer " + session.session_token;
    req.headers["Content-Type"] = "application/json";
    const std::string body = "{}";
    req.body.assign(body.begin(), body.end());
    (void)http_.send(req);
}

} // namespace henyali::sync
