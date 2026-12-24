#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace henyali::server {

struct ServerConfig {
    std::string bind_host = "127.0.0.1";
    uint16_t port = 8440;
    std::string public_base_url = "http://127.0.0.1:8440";
    std::filesystem::path data_dir = "./data";
    std::filesystem::path web_root = "./web/dist";

    // Strict single-user ownership lock
    std::string owner_google_email;
    std::string owner_google_sub_override; // optional pre-pinned sub

    // Google OAuth2 / Drive endpoints (overridable for local mock E2E testing)
    std::string google_client_id;
    std::string google_client_secret;
    std::string google_auth_endpoint = "https://accounts.google.com/o/oauth2/v2/auth";
    std::string google_token_endpoint = "https://oauth2.googleapis.com/token";
    std::string google_userinfo_endpoint = "https://openidconnect.googleapis.com/v1/userinfo";
    std::string google_drive_base_url = "https://www.googleapis.com";

    bool secure_cookies = false; // auto-enabled when public_base_url starts with https://
    int session_ttl_seconds = 86400; // 24h
    size_t max_vault_upload_bytes = 64ULL * 1024ULL * 1024ULL; // 64 MiB

    static ServerConfig from_env_and_args(int argc, char* argv[]);
};

} // namespace henyali::server
