#include <catch2/catch_test_macros.hpp>

#include "desktop_prefs.hpp"
#include "henyali/sync/cloud_auth_broker.hpp"
#include "henyali/sync/http_client.hpp"

#include <nlohmann/json.hpp>

namespace {

class MockBrokerHttp final : public henyali::sync::IHttpClient {
public:
    int next_status = 200;
    std::string next_body = "{}";
    std::string last_url;
    std::string last_auth;
    std::string last_body;

    henyali::sync::HttpResponse send(const henyali::sync::HttpRequest& req) override {
        last_url = req.url;
        if (auto it = req.headers.find("Authorization"); it != req.headers.end()) {
            last_auth = it->second;
        } else {
            last_auth.clear();
        }
        last_body.assign(req.body.begin(), req.body.end());

        henyali::sync::HttpResponse resp;
        resp.status_code = next_status;
        resp.body.assign(next_body.begin(), next_body.end());
        return resp;
    }
};

} // namespace

TEST_CASE("CloudAuthBrokerClient validates URLs and normalizes trailing slashes", "[broker]") {
    REQUIRE(henyali::sync::CloudAuthBrokerClient::normalize_url("  https://henyali.deno.dev///  ") ==
            "https://henyali.deno.dev");
    REQUIRE(henyali::sync::CloudAuthBrokerClient::is_valid_broker_url("https://henyali.deno.dev"));
    REQUIRE(henyali::sync::CloudAuthBrokerClient::is_valid_broker_url("http://127.0.0.1:8787"));
    REQUIRE(henyali::sync::CloudAuthBrokerClient::is_valid_broker_url("http://localhost:8787"));
    REQUIRE_FALSE(henyali::sync::CloudAuthBrokerClient::is_valid_broker_url("http://insecure.example.com"));
    REQUIRE_FALSE(henyali::sync::CloudAuthBrokerClient::is_valid_broker_url(""));
}

TEST_CASE("CloudAuthBrokerClient exchanges code, refreshes Drive token, and reports DEVICE_REVOKED", "[broker]") {
    MockBrokerHttp http;
    henyali::sync::CloudAuthBrokerClient client("https://henyali.deno.dev/", http);

    http.next_status = 200;
    http.next_body = nlohmann::json{
        {"session_token", "sess-token-xyz"},
        {"device_id", "dev-001"},
        {"expires_at_unix", 1900000000},
        {"user", {{"sub", "g-1"}, {"email", "user@example.com"}, {"name", "User"}}},
        {"drive_token", {{"access_token", "ya29.mock"}, {"expires_at_unix", 1900003600}}},
    }.dump();

    std::string err;
    const auto outcome = client.exchange_desktop_code("one-time-code", "verifier-abc", "win-123", &err);
    REQUIRE(outcome.has_value());
    REQUIRE(http.last_url == "https://henyali.deno.dev/api/v1/auth/desktop/exchange");
    REQUIRE(outcome->session.session_token == "sess-token-xyz");
    REQUIRE(outcome->session.user.email == "user@example.com");
    REQUIRE(outcome->initial_drive_token.ok);
    REQUIRE(outcome->initial_drive_token.access_token == "ya29.mock");

    // Device revoked case
    http.next_status = 401;
    http.next_body = R"({"error":"DEVICE_REVOKED","message":"This device was revoked."})";
    const auto dt = client.fetch_drive_access_token(outcome->session);
    REQUIRE_FALSE(dt.ok);
    REQUIRE(dt.error_code == "DEVICE_REVOKED");
    REQUIRE(http.last_auth == "Bearer sess-token-xyz");

    // Sync heartbeat rollback detection
    http.next_status = 200;
    http.next_body = R"({"ok":true,"rollback_warning":true,"expected_revision":9})";
    const auto hb = client.post_sync_heartbeat(outcome->session, {
        "drive-file-1",
        3,
        std::string(64, 'a'),
        4096,
        true,
    });
    REQUIRE(hb.ok);
    REQUIRE(hb.rollback_warning);
    REQUIRE(hb.expected_revision == 9);
}

TEST_CASE("DesktopPrefs hotkey parsing supports valid combos and rejects invalid input", "[desktop]") {
    UINT mods = 0;
    UINT vk = 0;
    REQUIRE(henyali::desktop::parse_hotkey_string("Ctrl+Alt+H", mods, vk));
    REQUIRE((mods & MOD_CONTROL) != 0);
    REQUIRE((mods & MOD_ALT) != 0);
    REQUIRE((mods & MOD_NOREPEAT) != 0);
    REQUIRE(vk == 'H');

    REQUIRE(henyali::desktop::parse_hotkey_string("Ctrl+Shift+Alt+L", mods, vk));
    REQUIRE((mods & MOD_SHIFT) != 0);
    REQUIRE(vk == 'L');

    REQUIRE(henyali::desktop::parse_hotkey_string("Alt+F9", mods, vk));
    REQUIRE(vk == VK_F9);

    REQUIRE_FALSE(henyali::desktop::parse_hotkey_string("H", mods, vk));          // No modifier
    REQUIRE_FALSE(henyali::desktop::parse_hotkey_string("Ctrl+Alt", mods, vk));   // No key
    REQUIRE_FALSE(henyali::desktop::parse_hotkey_string("Ctrl+H+K", mods, vk));   // Two keys
    REQUIRE_FALSE(henyali::desktop::parse_hotkey_string("Ctrl+F15", mods, vk));   // Out of range
}
