#include "config.hpp"

#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string_view>

namespace henyali::server {

namespace {

std::string get_env(const char* name) {
#ifdef _WIN32
    char* buf = nullptr;
    size_t len = 0;
    if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr) {
        std::string val(buf);
        std::free(buf);
        return val;
    }
    return {};
#else
    const char* val = std::getenv(name);
    return val != nullptr ? std::string(val) : std::string{};
#endif
}

void load_systemd_oauth_credentials(ServerConfig& cfg) {
    const std::string cred_dir = get_env("CREDENTIALS_DIRECTORY");
    if (cred_dir.empty()) {
        return;
    }
    const std::filesystem::path oauth_file = std::filesystem::path(cred_dir) / "oauth_secrets";
    std::ifstream ifs(oauth_file);
    if (!ifs.is_open()) {
        return;
    }
    try {
        const auto j = nlohmann::json::parse(ifs, nullptr, true);
        if (cfg.google_client_id.empty()) {
            cfg.google_client_id = j.value("client_id", "");
        }
        if (cfg.google_client_secret.empty()) {
            cfg.google_client_secret = j.value("client_secret", "");
        }
    } catch (...) {
        // Ignore malformed credential file; startup validation will catch missing client_id.
    }
}

} // namespace

ServerConfig ServerConfig::from_env_and_args(int argc, char* argv[]) {
    ServerConfig cfg;

    if (const auto v = get_env("HENYALI_BIND_HOST"); !v.empty()) cfg.bind_host = v;
    if (const auto v = get_env("HENYALI_PORT"); !v.empty()) cfg.port = static_cast<uint16_t>(std::stoi(v));
    if (const auto v = get_env("HENYALI_PUBLIC_URL"); !v.empty()) cfg.public_base_url = v;
    if (const auto v = get_env("HENYALI_DATA_DIR"); !v.empty()) cfg.data_dir = v;
    if (const auto v = get_env("HENYALI_WEB_ROOT"); !v.empty()) cfg.web_root = v;
    if (const auto v = get_env("HENYALI_OWNER_GOOGLE_EMAIL"); !v.empty()) cfg.owner_google_email = v;
    if (const auto v = get_env("HENYALI_OWNER_GOOGLE_SUB"); !v.empty()) cfg.owner_google_sub_override = v;
    if (const auto v = get_env("HENYALI_GOOGLE_CLIENT_ID"); !v.empty()) cfg.google_client_id = v;
    if (const auto v = get_env("HENYALI_GOOGLE_CLIENT_SECRET"); !v.empty()) cfg.google_client_secret = v;
    if (const auto v = get_env("HENYALI_OAUTH_AUTH_URL"); !v.empty()) cfg.google_auth_endpoint = v;
    if (const auto v = get_env("HENYALI_OAUTH_TOKEN_URL"); !v.empty()) cfg.google_token_endpoint = v;
    if (const auto v = get_env("HENYALI_OAUTH_USERINFO_URL"); !v.empty()) cfg.google_userinfo_endpoint = v;
    if (const auto v = get_env("HENYALI_DRIVE_BASE_URL"); !v.empty()) cfg.google_drive_base_url = v;

    load_systemd_oauth_credentials(cfg);

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        auto next = [&]() -> std::string {
            return (i + 1 < argc) ? std::string(argv[++i]) : std::string{};
        };
        if (arg == "--host") cfg.bind_host = next();
        else if (arg == "--port") cfg.port = static_cast<uint16_t>(std::stoi(next()));
        else if (arg == "--public-url") cfg.public_base_url = next();
        else if (arg == "--data-dir") cfg.data_dir = next();
        else if (arg == "--web-root") cfg.web_root = next();
        else if (arg == "--owner-email") cfg.owner_google_email = next();
    }

    // Trim trailing slash on public_base_url
    while (!cfg.public_base_url.empty() && cfg.public_base_url.back() == '/') {
        cfg.public_base_url.pop_back();
    }
    cfg.secure_cookies = (cfg.public_base_url.rfind("https://", 0) == 0);
    return cfg;
}

} // namespace henyali::server
