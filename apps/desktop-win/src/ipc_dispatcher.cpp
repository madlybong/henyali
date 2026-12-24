#include "ipc_dispatcher.hpp"

#include "henyali/crypto/primitives.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <windows.h>
#include <dpapi.h>
#include <shellapi.h>

namespace henyali::desktop {

namespace {

int64_t ipc_unix_now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string get_env_str(const char* name) {
    char* buf = nullptr;
    size_t len = 0;
    if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr) {
        std::string val(buf);
        std::free(buf);
        return val;
    }
    return {};
}

std::wstring utf8_to_wide_ipc(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string get_exe_path_utf8(std::wstring* out_wide = nullptr) {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (out_wide != nullptr) {
        *out_wide = buf;
    }
    const int n = WideCharToMultiByte(CP_UTF8, 0, buf, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string out(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, buf, -1, out.data(), n, nullptr, nullptr);
    return out;
}

std::string get_computer_name_utf8() {
    wchar_t buf[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD size = MAX_COMPUTERNAME_LENGTH + 1;
    if (GetComputerNameW(buf, &size) != FALSE && size > 0) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(size), nullptr, 0, nullptr, nullptr);
        if (n > 0) {
            std::string out(static_cast<size_t>(n), '\0');
            WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(size), out.data(), n, nullptr, nullptr);
            return out;
        }
    }
    return "Windows PC";
}

std::optional<std::pair<std::string, std::string>> parse_oauth_json(const std::string& raw_json) {
    try {
        const auto j = nlohmann::json::parse(raw_json, nullptr, true);
        if (j.contains("installed") && j.at("installed").is_object()) {
            const auto& inst = j.at("installed");
            return std::make_pair(inst.value("client_id", ""), inst.value("client_secret", ""));
        }
        if (j.contains("web") && j.at("web").is_object()) {
            const auto& web = j.at("web");
            return std::make_pair(web.value("client_id", ""), web.value("client_secret", ""));
        }
        return std::make_pair(j.value("client_id", ""), j.value("client_secret", ""));
    } catch (...) {
        return std::nullopt;
    }
}

std::string preview_client_id(const std::string& cid) {
    if (cid.size() <= 16) return cid;
    return cid.substr(0, 10) + "..." + cid.substr(cid.size() - 6);
}

bool is_safe_external_url(const std::string& url) {
    return url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0;
}

std::string compute_sha256_hex(std::span<const uint8_t> bytes) {
    return crypto::hex_encode(crypto::sha256(bytes));
}

bool dpapi_protect_write(const std::filesystem::path& path, const std::string& plaintext, const wchar_t* desc) {
    crypto::SecureBytes plain = crypto::SecureBytes::from_string(plaintext);
    DATA_BLOB in_blob{};
    in_blob.pbData = plain.data();
    in_blob.cbData = static_cast<DWORD>(plain.size());
    DATA_BLOB out_blob{};
    if (CryptProtectData(&in_blob, desc, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out_blob) == 0) {
        return false;
    }
    std::span<const uint8_t> protected_span(out_blob.pbData, out_blob.cbData);
    storage::AtomicFileStore::write_file_atomic(path, protected_span, false);
    LocalFree(out_blob.pbData);
    return true;
}

std::optional<std::string> dpapi_unprotect_read(const std::filesystem::path& path) {
    const auto raw = storage::AtomicFileStore::read_file(path);
    if (!raw || raw->empty()) return std::nullopt;
    DATA_BLOB in_blob{};
    in_blob.pbData = const_cast<BYTE*>(raw->data());
    in_blob.cbData = static_cast<DWORD>(raw->size());
    DATA_BLOB out_blob{};
    if (CryptUnprotectData(&in_blob, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out_blob) == 0) {
        return std::nullopt;
    }
    crypto::SecureBytes plain(out_blob.pbData, out_blob.cbData);
    crypto::secure_wipe(out_blob.pbData, out_blob.cbData);
    LocalFree(out_blob.pbData);
    return plain.to_string();
}

} // namespace

bool IpcDispatcher::detect_windows_dark_mode() noexcept {
    DWORD value = 0;
    DWORD size = sizeof(value);
    const LSTATUS st = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",
        RRF_RT_DWORD,
        nullptr,
        &value,
        &size);
    if (st != ERROR_SUCCESS) {
        return true;
    }
    return value == 0;
}

IpcDispatcher::IpcDispatcher(std::filesystem::path data_dir,
                             std::function<void(const std::string& json)> async_notify,
                             std::function<void(bool dark)> theme_callback,
                             DesktopHostCallbacks host_callbacks)
    : data_dir_(std::move(data_dir)),
      async_notify_(std::move(async_notify)),
      host_callbacks_(std::move(host_callbacks)),
      vault_store_(data_dir_ / "vault.v1.enc", true),
      token_store_(data_dir_ / "auth.dpapi"),
      drive_client_(http_client_) {
    if (!host_callbacks_.set_theme && theme_callback) {
        host_callbacks_.set_theme = std::move(theme_callback);
    }
    std::error_code ec;
    std::filesystem::create_directories(data_dir_, ec);
    prefs_ = load_desktop_prefs(data_dir_ / "desktop_prefs.json");
    prefs_.launch_at_startup = query_windows_startup_setting();
    load_oauth_config();
    load_or_create_device_id();
    load_sync_state();
}

IpcDispatcher::~IpcDispatcher() {
    cancel_oauth_and_join();
}

void IpcDispatcher::notify_async(const nlohmann::json& payload) {
    if (async_notify_) {
        async_notify_(payload.dump());
    }
}

void IpcDispatcher::push_event(const std::string& method, const nlohmann::json& params) {
    notify_async({
        {"jsonrpc", "2.0"},
        {"method", method},
        {"params", params},
    });
}

void IpcDispatcher::send_os_notification(const std::string& title,
                                         const std::string& body,
                                         NotificationSeverity severity,
                                         const std::string& action_tag) {
    bool enabled = true;
    {
        std::lock_guard<std::mutex> lock(mu_);
        enabled = prefs_.native_notifications;
    }
    if (enabled && host_callbacks_.notify_os) {
        host_callbacks_.notify_os(title, body, severity, action_tag);
    }
}

void IpcDispatcher::refresh_tray_status(const std::string& sync_state_override,
                                        const std::string& label_override) {
    if (!host_callbacks_.update_tray_status) return;
    TrayStatusInfo info;
    {
        std::lock_guard<std::mutex> lock(mu_);
        if (!sync_state_override.empty()) last_sync_state_ = sync_state_override;
        if (!label_override.empty()) last_sync_label_ = label_override;
        info.sync_state = last_sync_state_;
        info.label = last_sync_label_;
        info.unlocked = unlocked_;
        info.launch_at_startup = prefs_.launch_at_startup;
        info.hotkey_summon = prefs_.global_hotkeys_enabled ? prefs_.hotkey_summon : "";
    }
    info.authenticated = is_authenticated();
    host_callbacks_.update_tray_status(info);
}

DesktopPrefs IpcDispatcher::current_prefs() const {
    std::lock_guard<std::mutex> lock(mu_);
    return prefs_;
}

void IpcDispatcher::mark_first_tray_hide_notified() {
    std::lock_guard<std::mutex> lock(mu_);
    prefs_.first_tray_hide_notified = true;
    save_desktop_prefs(data_dir_ / "desktop_prefs.json", prefs_);
}

bool IpcDispatcher::set_launch_at_startup(bool enable) {
    std::wstring exe_wide;
    (void)get_exe_path_utf8(&exe_wide);
    const bool ok = apply_windows_startup_setting(enable, exe_wide);
    if (ok) {
        {
            std::lock_guard<std::mutex> lock(mu_);
            prefs_.launch_at_startup = enable;
            save_desktop_prefs(data_dir_ / "desktop_prefs.json", prefs_);
        }
        refresh_tray_status();
    }
    return ok;
}

bool IpcDispatcher::is_unlocked() const {
    std::lock_guard<std::mutex> lock(mu_);
    return unlocked_;
}

bool IpcDispatcher::is_authenticated() const {
    if (load_broker_session_dpapi().has_value()) return true;
    return token_store_.load().has_value();
}

void IpcDispatcher::cancel_oauth_and_join() {
    oauth_cancel_.store(true);
    std::thread to_join;
    {
        std::lock_guard<std::mutex> lock(oauth_mu_);
        if (oauth_thread_.joinable()) {
            to_join = std::move(oauth_thread_);
        }
    }
    if (to_join.joinable()) {
        to_join.join();
    }
    oauth_in_progress_.store(false);
}

void IpcDispatcher::save_oauth_config_dpapi(const std::string& client_id, const std::string& client_secret) {
    const std::string json = nlohmann::json{{"client_id", client_id}, {"client_secret", client_secret}}.dump();
    if (!dpapi_protect_write(data_dir_ / "oauth_config.dpapi", json, L"Henyali OAuth Config")) {
        throw std::runtime_error("Failed to encrypt Google OAuth configuration with Windows DPAPI");
    }
}

void IpcDispatcher::save_broker_session_dpapi(const sync::CloudBrokerSession& session) {
    const std::string json = nlohmann::json{
        {"broker_url", session.broker_url},
        {"session_token", session.session_token},
        {"device_id", session.device_id},
        {"expires_at_unix", session.expires_at_unix},
        {"user", {
            {"sub", session.user.sub},
            {"email", session.user.email},
            {"name", session.user.name},
            {"picture", session.user.picture},
        }},
    }.dump();
    if (!dpapi_protect_write(data_dir_ / "broker_session.dpapi", json, L"Henyali Cloud Auth Session")) {
        throw std::runtime_error("Failed to protect Cloud Auth session with Windows DPAPI");
    }
}

std::optional<sync::CloudBrokerSession> IpcDispatcher::load_broker_session_dpapi() const {
    const auto raw = dpapi_unprotect_read(data_dir_ / "broker_session.dpapi");
    if (!raw) return std::nullopt;
    try {
        const auto j = nlohmann::json::parse(*raw, nullptr, true);
        sync::CloudBrokerSession s;
        s.broker_url = j.value("broker_url", "");
        s.session_token = j.value("session_token", "");
        s.device_id = j.value("device_id", "");
        s.expires_at_unix = j.value("expires_at_unix", int64_t{0});
        if (j.contains("user") && j.at("user").is_object()) {
            const auto& u = j.at("user");
            s.user.sub = u.value("sub", "");
            s.user.email = u.value("email", "");
            s.user.name = u.value("name", "");
            s.user.picture = u.value("picture", "");
            s.user.email_verified = true;
        }
        if (s.session_token.empty() || s.broker_url.empty()) return std::nullopt;
        return s;
    } catch (...) {
        return std::nullopt;
    }
}

void IpcDispatcher::clear_broker_session_dpapi() {
    std::error_code ec;
    std::filesystem::remove(data_dir_ / "broker_session.dpapi", ec);
    std::lock_guard<std::mutex> lock(mu_);
    cached_drive_access_token_.clear();
    cached_drive_token_exp_unix_ = 0;
}

void IpcDispatcher::load_oauth_config() {
    oauth_config_.client_id = get_env_str("HENYALI_GOOGLE_CLIENT_ID");
    oauth_config_.client_secret = get_env_str("HENYALI_GOOGLE_CLIENT_SECRET");

    if (oauth_config_.client_id.empty()) {
        if (const auto raw = dpapi_unprotect_read(data_dir_ / "oauth_config.dpapi")) {
            if (const auto parsed = parse_oauth_json(*raw)) {
                oauth_config_.client_id = parsed->first;
                oauth_config_.client_secret = parsed->second;
            }
        }
    }

    if (oauth_config_.client_id.empty()) {
        if (const auto cfg_bytes = storage::AtomicFileStore::read_file(data_dir_ / "oauth_config.json")) {
            const std::string raw_str(reinterpret_cast<const char*>(cfg_bytes->data()), cfg_bytes->size());
            if (const auto parsed = parse_oauth_json(raw_str)) {
                oauth_config_.client_id = parsed->first;
                oauth_config_.client_secret = parsed->second;
            }
        }
    }

#ifdef HENYALI_DEFAULT_GOOGLE_CLIENT_ID
    if (oauth_config_.client_id.empty()) {
        oauth_config_.client_id = HENYALI_DEFAULT_GOOGLE_CLIENT_ID;
    }
#endif
#ifdef HENYALI_DEFAULT_GOOGLE_CLIENT_SECRET
    if (oauth_config_.client_secret.empty()) {
        oauth_config_.client_secret = HENYALI_DEFAULT_GOOGLE_CLIENT_SECRET;
    }
#endif
}

void IpcDispatcher::load_or_create_device_id() {
    const auto path = data_dir_ / "device_id.txt";
    if (auto bytes = storage::AtomicFileStore::read_file(path); bytes && !bytes->empty()) {
        device_id_.assign(reinterpret_cast<const char*>(bytes->data()), bytes->size());
        return;
    }
    device_id_ = "win-" + crypto::generate_uuid_v4().substr(0, 8);
    storage::AtomicFileStore::write_file_atomic(
        path,
        {reinterpret_cast<const uint8_t*>(device_id_.data()), device_id_.size()},
        false);
}

void IpcDispatcher::load_sync_state() {
    const auto bytes = storage::AtomicFileStore::read_file(data_dir_ / "sync_state.json");
    if (!bytes) return;
    try {
        const auto j = nlohmann::json::parse(
            std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()),
            nullptr,
            true);
        sync_state_.remote_file_id = j.value("remote_file_id", "");
        sync_state_.remote_etag = j.value("remote_etag", "");
        sync_state_.remote_head_revision_id = j.value("remote_head_revision_id", "");
        sync_state_.synced_revision = j.value("synced_revision", uint64_t{0});
        sync_state_.last_sync_at = j.value("last_sync_at", "");
        remote_sha256_ = j.value("remote_sha256", "");
        remote_size_bytes_ = j.value("remote_size_bytes", uint64_t{0});
        remote_updated_at_ = j.value("remote_updated_at", "");
        has_prev_backup_ = j.value("has_prev_backup", false);
        last_error_code_ = j.value("last_error_code", "");
        last_error_message_ = j.value("last_error_message", "");
    } catch (...) {
    }
}

void IpcDispatcher::save_sync_state() {
    const std::string s = nlohmann::json{
        {"remote_file_id", sync_state_.remote_file_id},
        {"remote_etag", sync_state_.remote_etag},
        {"remote_head_revision_id", sync_state_.remote_head_revision_id},
        {"synced_revision", sync_state_.synced_revision},
        {"last_sync_at", sync_state_.last_sync_at},
        {"remote_sha256", remote_sha256_},
        {"remote_size_bytes", remote_size_bytes_},
        {"remote_updated_at", remote_updated_at_},
        {"has_prev_backup", has_prev_backup_},
        {"last_error_code", last_error_code_},
        {"last_error_message", last_error_message_},
    }.dump();
    storage::AtomicFileStore::write_file_atomic(
        data_dir_ / "sync_state.json",
        {reinterpret_cast<const uint8_t*>(s.data()), s.size()},
        false);
}

std::optional<std::string> IpcDispatcher::ensure_access_token(std::string* out_error,
                                                              std::string* out_error_code) {
    // 1. Prefer Cloud Auth Broker session (keeps client_secret off user PCs & enables instant revocation)
    if (const auto broker_session = load_broker_session_dpapi()) {
        {
            std::lock_guard<std::mutex> lock(mu_);
            if (!cached_drive_access_token_.empty() && ipc_unix_now() + 60 < cached_drive_token_exp_unix_) {
                return cached_drive_access_token_;
            }
        }
        sync::CloudAuthBrokerClient broker(broker_session->broker_url, http_client_);
        const auto dt = broker.fetch_drive_access_token(*broker_session);
        if (dt.ok) {
            std::lock_guard<std::mutex> lock(mu_);
            cached_drive_access_token_ = dt.access_token;
            cached_drive_token_exp_unix_ = dt.expires_at_unix;
            last_error_code_.clear();
            last_error_message_.clear();
            return dt.access_token;
        }
        if (dt.error_code == "DEVICE_REVOKED" || dt.error_code == "GOOGLE_REAUTH_REQUIRED") {
            clear_broker_session_dpapi();
            {
                std::lock_guard<std::mutex> lock(mu_);
                last_error_code_ = dt.error_code;
                last_error_message_ = dt.error_message;
                save_sync_state();
            }
            send_os_notification(
                "Henyali Sign-In Needed",
                dt.error_code == "DEVICE_REVOKED"
                    ? "This PC was revoked from your Henyali account. Sign in again to resume backup."
                    : "Your Google Drive permission expired. Sign in again to resume backup.",
                NotificationSeverity::Warning,
                "open_auth");
            refresh_tray_status("error", "Sign-in needed");
        }
        if (out_error) *out_error = dt.error_message;
        if (out_error_code) *out_error_code = dt.error_code;
        return std::nullopt;
    }

    // 2. Legacy / Advanced BYO Google OAuth Desktop fallback
    auto tokens = token_store_.load();
    if (!tokens) {
        if (out_error) *out_error = "Google account not connected";
        if (out_error_code) *out_error_code = "NOT_CONNECTED";
        return std::nullopt;
    }
    if (!tokens->is_expired(60)) {
        return tokens->access_token;
    }
    sync::GoogleOAuthClient oauth(oauth_config_, http_client_);
    auto refreshed = oauth.refresh_token(*tokens, out_error);
    if (!refreshed) {
        if (out_error_code) *out_error_code = "AUTH_EXPIRED";
        return std::nullopt;
    }
    token_store_.save(*refreshed);
    return refreshed->access_token;
}

nlohmann::json IpcDispatcher::build_vault_telemetry_locked() const {
    const bool local_exists = vault_store_.exists();
    uint64_t local_size = 0;
    std::string local_sha256;
    uint64_t local_rev = 0;
    std::string local_updated;

    if (local_exists) {
        if (const auto blob = vault_store_.read()) {
            local_size = static_cast<uint64_t>(blob->size());
            local_sha256 = compute_sha256_hex(*blob);
        }
    }
    if (current_doc_) {
        local_rev = current_doc_->revision;
        local_updated = current_doc_->updated_at;
    } else if (header_) {
        local_rev = header_->revision;
    }

    return {
        {"exists", local_exists},
        {"local_exists", local_exists},
        {"local_revision", local_rev},
        {"local_sha256", local_sha256},
        {"local_size_bytes", local_size},
        {"local_updated_at", local_updated},
        {"remote_exists", !sync_state_.remote_file_id.empty()},
        {"remote_file_id", sync_state_.remote_file_id},
        {"remote_revision", sync_state_.synced_revision},
        {"remote_sha256", remote_sha256_},
        {"remote_size_bytes", remote_size_bytes_},
        {"remote_updated_at", remote_updated_at_},
        {"has_prev_backup", has_prev_backup_},
        {"etag", sync_state_.remote_etag},
        {"head_revision_id", sync_state_.remote_head_revision_id},
        {"last_sync_at", sync_state_.last_sync_at},
        {"last_error_code", last_error_code_},
        {"last_error_message", last_error_message_},
        {"key_slots", header_ ? nlohmann::json(header_->key_slots) : nlohmann::json::array()},
    };
}

void IpcDispatcher::lock_vault(const std::string& os_notify_reason) {
    bool was_unlocked = false;
    {
        std::lock_guard<std::mutex> lock(mu_);
        was_unlocked = unlocked_;
        unlocked_ = false;
        dek_.clear();
        header_.reset();
        base_doc_.reset();
        current_doc_.reset();
    }
    clipboard_.clear_if_unchanged();
    refresh_tray_status();
    if (was_unlocked) {
        notify_async({
            {"jsonrpc", "2.0"},
            {"method", "vault.locked"},
            {"params", nlohmann::json::object()},
        });
        if (!os_notify_reason.empty()) {
            send_os_notification("Vault Locked", os_notify_reason, NotificationSeverity::Info, "focus_window");
        }
    }
}

std::string IpcDispatcher::handle_message(const std::string& raw_json) {
    nlohmann::json id = nullptr;
    try {
        const auto req = nlohmann::json::parse(raw_json, nullptr, true);
        id = req.value("id", nlohmann::json(nullptr));
        const std::string method = req.at("method").get<std::string>();
        const nlohmann::json params = req.value("params", nlohmann::json::object());
        const nlohmann::json result = dispatch(method, params);
        return nlohmann::json{
            {"jsonrpc", "2.0"},
            {"id", id},
            {"result", result},
        }.dump();
    } catch (const std::exception& e) {
        return nlohmann::json{
            {"jsonrpc", "2.0"},
            {"id", id},
            {"error", {{"code", -32000}, {"message", e.what()}}},
        }.dump();
    }
}

nlohmann::json IpcDispatcher::dispatch(const std::string& method, const nlohmann::json& params) {
    if (method == "app.info") {
        std::lock_guard<std::mutex> lock(mu_);
        const bool broker_configured = !prefs_.cloud_auth_url.empty();
        return {
            {"mode", "desktop"},
            {"version", "0.2.0"},
            {"device_id", device_id_},
            {"vault_exists", vault_store_.exists()},
            {"unlocked", unlocked_},
            {"oauth_configured", broker_configured || !oauth_config_.client_id.empty()},
            {"auth_mode", broker_configured ? "broker" : (!oauth_config_.client_id.empty() ? "direct" : "unconfigured")},
            {"broker_url", prefs_.cloud_auth_url},
            {"system_dark", detect_windows_dark_mode()},
        };
    }

    if (method == "app.setTheme") {
        const bool dark = params.value("dark", true);
        if (host_callbacks_.set_theme) {
            host_callbacks_.set_theme(dark);
        }
        return {{"ok", true}, {"dark", dark}};
    }

    if (method == "app.openExternal") {
        const std::string url = params.at("url").get<std::string>();
        if (!is_safe_external_url(url)) {
            throw std::runtime_error("Only http:// and https:// links can be opened externally");
        }
        const auto wide_url = utf8_to_wide_ipc(url);
        const auto res = ShellExecuteW(nullptr, L"open", wide_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return {{"ok", reinterpret_cast<intptr_t>(res) > 32}};
    }

    if (method == "desktop.getPrefs") {
        std::lock_guard<std::mutex> lock(mu_);
        return {
            {"prefs", prefs_},
            {"hotkey_status", {
                {"summon", hotkey_status_.summon_status},
                {"lock", hotkey_status_.lock_status},
            }},
        };
    }

    if (method == "desktop.updatePrefs") {
        DesktopPrefs next;
        bool startup_changed = false;
        {
            std::lock_guard<std::mutex> lock(mu_);
            next = prefs_;
            if (params.contains("native_notifications")) {
                next.native_notifications = params.at("native_notifications").get<bool>();
            }
            if (params.contains("close_to_tray")) {
                next.close_to_tray = params.at("close_to_tray").get<bool>();
            }
            if (params.contains("launch_at_startup")) {
                const bool want = params.at("launch_at_startup").get<bool>();
                startup_changed = (want != next.launch_at_startup);
                next.launch_at_startup = want;
            }
            if (params.contains("global_hotkeys_enabled")) {
                next.global_hotkeys_enabled = params.at("global_hotkeys_enabled").get<bool>();
            }
            if (params.contains("hotkey_summon") && params.at("hotkey_summon").is_string()) {
                next.hotkey_summon = params.at("hotkey_summon").get<std::string>();
            }
            if (params.contains("hotkey_lock") && params.at("hotkey_lock").is_string()) {
                next.hotkey_lock = params.at("hotkey_lock").get<std::string>();
            }
            if (params.contains("cloud_auth_url") && params.at("cloud_auth_url").is_string()) {
                const std::string raw_url = sync::CloudAuthBrokerClient::normalize_url(
                    params.at("cloud_auth_url").get<std::string>());
                if (!raw_url.empty() && !sync::CloudAuthBrokerClient::is_valid_broker_url(raw_url)) {
                    throw std::runtime_error("Cloud Auth URL must start with https:// (or localhost for local dev).");
                }
                next.cloud_auth_url = raw_url;
            }
        }

        if (startup_changed) {
            std::wstring exe_wide;
            (void)get_exe_path_utf8(&exe_wide);
            if (!apply_windows_startup_setting(next.launch_at_startup, exe_wide)) {
                throw std::runtime_error("Could not update Windows startup setting.");
            }
        }

        HotkeyRegistrationStatus hk_status;
        if (host_callbacks_.apply_desktop_prefs) {
            hk_status = host_callbacks_.apply_desktop_prefs(next);
        }

        {
            std::lock_guard<std::mutex> lock(mu_);
            prefs_ = next;
            hotkey_status_ = hk_status;
            save_desktop_prefs(data_dir_ / "desktop_prefs.json", prefs_);
        }
        refresh_tray_status();

        return {
            {"ok", true},
            {"prefs", next},
            {"hotkey_status", {
                {"summon", hk_status.summon_status},
                {"lock", hk_status.lock_status},
            }},
        };
    }

    if (method == "desktop.notify") {
        const std::string title = params.value("title", "Henyali");
        const std::string body = params.value("body", "");
        const std::string sev_str = params.value("severity", "info");
        const std::string action = params.value("action", "focus_window");
        NotificationSeverity sev = NotificationSeverity::Info;
        if (sev_str == "warning") sev = NotificationSeverity::Warning;
        else if (sev_str == "error") sev = NotificationSeverity::Error;
        send_os_notification(title, body, sev, action);
        return {{"ok", true}};
    }

    if (method == "desktop.updateTrayStatus") {
        const std::string state = params.value("sync_state", "not_connected");
        const std::string label = params.value("label", "Local only");
        refresh_tray_status(state, label);
        return {{"ok", true}};
    }

    if (method == "desktop.quit") {
        if (host_callbacks_.request_quit) {
            host_callbacks_.request_quit();
        }
        return {{"ok", true}};
    }

    if (method == "auth.status") {
        const auto broker_session = load_broker_session_dpapi();
        const auto direct_tokens = token_store_.load();
        std::lock_guard<std::mutex> lock(mu_);
        const bool broker_configured = !prefs_.cloud_auth_url.empty();
        const bool direct_configured = !oauth_config_.client_id.empty();
        const bool configured = broker_configured || direct_configured;
        const std::string auth_mode = broker_session ? "broker"
                                      : (direct_tokens ? "direct"
                                      : (broker_configured ? "broker" : (direct_configured ? "direct" : "unconfigured")));

        if (broker_session) {
            return {
                {"authenticated", true},
                {"single_user", true},
                {"oauth_configured", true},
                {"auth_mode", "broker"},
                {"broker_url", broker_session->broker_url},
                {"device_id", broker_session->device_id},
                {"user", {
                    {"sub", broker_session->user.sub},
                    {"email", broker_session->user.email},
                    {"name", broker_session->user.name},
                    {"picture", broker_session->user.picture},
                }},
            };
        }

        if (direct_tokens) {
            return {
                {"authenticated", true},
                {"single_user", true},
                {"oauth_configured", configured},
                {"auth_mode", "direct"},
                {"broker_url", prefs_.cloud_auth_url},
                {"client_id_preview", direct_configured ? preview_client_id(oauth_config_.client_id) : ""},
                {"user", {
                    {"sub", direct_tokens->user.sub},
                    {"email", direct_tokens->user.email},
                    {"name", direct_tokens->user.name},
                    {"picture", direct_tokens->user.picture},
                }},
            };
        }

        return {
            {"authenticated", false},
            {"single_user", true},
            {"oauth_configured", configured},
            {"auth_mode", auth_mode},
            {"broker_url", prefs_.cloud_auth_url},
            {"client_id_preview", direct_configured ? preview_client_id(oauth_config_.client_id) : ""},
        };
    }

    if (method == "auth.configureCloudBroker") {
        const std::string url = sync::CloudAuthBrokerClient::normalize_url(params.value("broker_url", ""));
        if (!url.empty() && !sync::CloudAuthBrokerClient::is_valid_broker_url(url)) {
            throw std::runtime_error("Broker URL must start with https:// (or http://localhost for local dev).");
        }
        {
            std::lock_guard<std::mutex> lock(mu_);
            prefs_.cloud_auth_url = url;
            save_desktop_prefs(data_dir_ / "desktop_prefs.json", prefs_);
        }
        return {{"ok", true}, {"broker_url", url}, {"oauth_configured", !url.empty() || !oauth_config_.client_id.empty()}};
    }

    if (method == "auth.configureOAuth") {
        std::string cid;
        std::string csecret;
        if (params.contains("raw_json") && params.at("raw_json").is_string()) {
            const auto parsed = parse_oauth_json(params.at("raw_json").get<std::string>());
            if (!parsed) {
                throw std::runtime_error("Could not parse JSON file. Download the Desktop OAuth JSON from Google Cloud Console.");
            }
            cid = parsed->first;
            csecret = parsed->second;
        } else {
            cid = params.value("client_id", "");
            csecret = params.value("client_secret", "");
        }
        if (cid.empty()) {
            throw std::runtime_error("Google OAuth Client ID is required.");
        }
        save_oauth_config_dpapi(cid, csecret);
        {
            std::lock_guard<std::mutex> lock(mu_);
            oauth_config_.client_id = cid;
            oauth_config_.client_secret = csecret;
        }
        return {
            {"ok", true},
            {"oauth_configured", true},
            {"client_id_preview", preview_client_id(cid)},
        };
    }

    if (method == "auth.googleLogin") {
        std::string broker_url;
        std::string device_uuid;
        sync::GoogleOAuthConfig cfg_copy;
        {
            std::lock_guard<std::mutex> lock(mu_);
            broker_url = prefs_.cloud_auth_url;
            device_uuid = device_id_;
            cfg_copy = oauth_config_;
        }

        const bool use_broker = !broker_url.empty();
        if (!use_broker && cfg_copy.client_id.empty()) {
            return {{"started", false}, {"needs_oauth_setup", true}};
        }
        if (oauth_in_progress_.exchange(true)) {
            return {{"started", true}, {"already_running", true}};
        }

        {
            std::lock_guard<std::mutex> lock(oauth_mu_);
            if (oauth_thread_.joinable()) {
                oauth_thread_.join();
            }
            oauth_cancel_.store(false);
            oauth_thread_ = std::thread([this, use_broker, broker_url, device_uuid, cfg_copy]() {
                std::string err;
                auto open_browser = [](const std::string& auth_url) {
                    const auto wide_url = utf8_to_wide_ipc(auth_url);
                    const auto res = ShellExecuteW(
                        nullptr, L"open", wide_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    return reinterpret_cast<intptr_t>(res) > 32;
                };

                std::string drive_access_token;
                sync::GoogleUserInfo user;
                std::string returned_device_id;

                if (use_broker) {
                    sync::CloudAuthBrokerClient broker(broker_url, http_client_);
                    const auto outcome = broker.run_desktop_broker_login(
                        open_browser,
                        device_uuid,
                        get_computer_name_utf8(),
                        "0.2.0",
                        180,
                        &err,
                        &oauth_cancel_);
                    const bool was_cancelled = oauth_cancel_.load();
                    oauth_in_progress_.store(false);

                    if (was_cancelled) {
                        push_event("auth.googleLoginCancelled");
                        return;
                    }
                    if (!outcome) {
                        push_event("auth.googleLoginFailed", {{"message", err.empty() ? "Google sign-in did not complete." : err}});
                        return;
                    }
                    save_broker_session_dpapi(outcome->session);
                    user = outcome->session.user;
                    returned_device_id = outcome->session.device_id;
                    if (outcome->initial_drive_token.ok) {
                        drive_access_token = outcome->initial_drive_token.access_token;
                        std::lock_guard<std::mutex> lock(mu_);
                        cached_drive_access_token_ = drive_access_token;
                        cached_drive_token_exp_unix_ = outcome->initial_drive_token.expires_at_unix;
                    }
                } else {
                    sync::GoogleOAuthClient oauth(cfg_copy, http_client_);
                    const auto tokens = oauth.run_desktop_loopback_flow(open_browser, 180, &err, &oauth_cancel_);
                    const bool was_cancelled = oauth_cancel_.load();
                    oauth_in_progress_.store(false);

                    if (was_cancelled) {
                        push_event("auth.googleLoginCancelled");
                        return;
                    }
                    if (!tokens) {
                        push_event("auth.googleLoginFailed", {{"message", err.empty() ? "Google sign-in did not complete." : err}});
                        return;
                    }
                    token_store_.save(*tokens);
                    user = tokens->user;
                    drive_access_token = tokens->access_token;
                }

                bool remote_exists = false;
                if (!drive_access_token.empty()) {
                    if (auto rm = drive_client_.get_remote_meta(drive_access_token)) {
                        remote_exists = rm->exists;
                        if (rm->exists) {
                            std::lock_guard<std::mutex> lock(mu_);
                            sync_state_.remote_file_id = rm->file_id;
                            sync_state_.remote_etag = rm->etag;
                            sync_state_.remote_head_revision_id = rm->head_revision_id;
                            save_sync_state();
                        }
                    }
                }

                send_os_notification(
                    "Signed in to Henyali",
                    user.email.empty() ? "Google Drive backup is connected." : ("Connected as " + user.email),
                    NotificationSeverity::Info,
                    "focus_window");
                refresh_tray_status("pending_local", "Connected");

                push_event("auth.googleLoginCompleted", {
                    {"authenticated", true},
                    {"single_user", true},
                    {"oauth_configured", true},
                    {"auth_mode", use_broker ? "broker" : "direct"},
                    {"broker_url", broker_url},
                    {"device_id", returned_device_id},
                    {"remote_exists", remote_exists},
                    {"user", {
                        {"sub", user.sub},
                        {"email", user.email},
                        {"name", user.name},
                        {"picture", user.picture},
                    }},
                });
            });
        }
        return {{"started", true}};
    }

    if (method == "auth.cancelGoogleLogin") {
        oauth_cancel_.store(true);
        return {{"ok", true}};
    }

    if (method == "auth.logout") {
        cancel_oauth_and_join();
        if (const auto broker_session = load_broker_session_dpapi()) {
            sync::CloudAuthBrokerClient broker(broker_session->broker_url, http_client_);
            broker.logout(*broker_session);
            clear_broker_session_dpapi();
        }
        if (auto tokens = token_store_.load()) {
            sync::GoogleOAuthClient oauth(oauth_config_, http_client_);
            oauth.revoke_token(tokens->refresh_token.empty() ? tokens->access_token : tokens->refresh_token);
            token_store_.clear();
        }
        refresh_tray_status("not_connected", "Local only");
        return {{"ok", true}};
    }

    if (method == "account.confirmRecoveryKit") {
        const auto broker_session = load_broker_session_dpapi();
        if (!broker_session) {
            return {{"ok", false}, {"skipped", true}};
        }
        sync::CloudAuthBrokerClient broker(broker_session->broker_url, http_client_);
        std::string err;
        const bool ok = broker.confirm_recovery_kit(*broker_session, &err);
        return {{"ok", ok}, {"error", err}};
    }

    if (method == "vault.meta") {
        std::lock_guard<std::mutex> lock(mu_);
        return build_vault_telemetry_locked();
    }

    if (method == "vault.create") {
        const std::string password = params.at("password").get<std::string>();
        if (password.size() < 8) {
            throw std::runtime_error("Your Vault Passphrase must be at least 8 characters.");
        }
        auto created = crypto::create_new_vault_keys(password);
        auto doc = model::create_empty_document(created.unlocked.header.vault_id, device_id_);
        const std::string plain = model::serialize_document(doc);
        const auto blob = crypto::seal_envelope(
            created.unlocked.header,
            created.unlocked.dek.span(),
            {reinterpret_cast<const uint8_t*>(plain.data()), plain.size()});
        vault_store_.write_atomic(blob);

        std::lock_guard<std::mutex> lock(mu_);
        unlocked_ = true;
        header_ = std::move(created.unlocked.header);
        dek_ = std::move(created.unlocked.dek);
        base_doc_ = doc;
        current_doc_ = doc;
        return {
            {"document", doc},
            {"recovery_key", created.formatted_recovery_key},
            {"key_slots", header_->key_slots},
            {"meta", build_vault_telemetry_locked()},
        };
    }

    if (method == "vault.unlock") {
        const std::string secret = params.at("secret").get<std::string>();
        const std::string mode = params.value("mode", "password");
        const auto blob = vault_store_.read();
        if (!blob) {
            throw std::runtime_error("No vault found on this PC yet.");
        }
        auto res = (mode == "recovery_key")
                       ? crypto::unlock_with_recovery_key(*blob, secret)
                       : crypto::unlock_with_password(*blob, secret);
        if (!res) {
            throw std::runtime_error(mode == "recovery_key"
                                         ? "That Recovery Card key didn't match. Please double-check every group."
                                         : "Incorrect Vault Passphrase. Please try again.");
        }
        auto doc = model::deserialize_document(res->plaintext_json.to_string());
        nlohmann::json telemetry;
        {
            std::lock_guard<std::mutex> lock(mu_);
            unlocked_ = true;
            header_ = std::move(res->unlocked.header);
            dek_ = std::move(res->unlocked.dek);
            base_doc_ = doc;
            current_doc_ = doc;
            telemetry = build_vault_telemetry_locked();
        }
        refresh_tray_status();
        return {
            {"document", doc},
            {"key_slots", telemetry["key_slots"]},
            {"meta", telemetry},
        };
    }

    if (method == "vault.pullFromCloud") {
        std::string err;
        std::string err_code;
        auto access = ensure_access_token(&err, &err_code);
        if (!access) {
            throw std::runtime_error(err_code.empty() ? err : (err_code + ": " + err));
        }
        auto rm = drive_client_.get_remote_meta(*access, &err);
        if (!rm || !rm->exists) {
            return {{"exists", false}};
        }
        auto dl = drive_client_.download_vault(*access, rm->file_id, &err);
        if (!dl) throw std::runtime_error(err);
        vault_store_.write_atomic(dl->bytes);
        const std::string sha = compute_sha256_hex(dl->bytes);
        const std::string now_iso = crypto::utc_now_iso8601();
        {
            std::lock_guard<std::mutex> lock(mu_);
            sync_state_.remote_file_id = dl->meta.file_id;
            sync_state_.remote_etag = dl->meta.etag;
            sync_state_.remote_head_revision_id = dl->meta.head_revision_id;
            sync_state_.last_sync_at = now_iso;
            remote_sha256_ = sha;
            remote_size_bytes_ = static_cast<uint64_t>(dl->bytes.size());
            remote_updated_at_ = now_iso;
            last_error_code_.clear();
            last_error_message_.clear();
            save_sync_state();
        }
        return {{"exists", true}, {"size", dl->bytes.size()}};
    }

    if (method == "vault.save") {
        auto doc = params.at("document").get<model::VaultDocument>();
        std::lock_guard<std::mutex> lock(mu_);
        if (!unlocked_ || !header_) {
            throw std::runtime_error("Vault is locked");
        }
        doc.vault_id = header_->vault_id;
        doc.revision = current_doc_ ? (current_doc_->revision + 1) : (doc.revision + 1);
        doc.updated_at = crypto::utc_now_iso8601();
        doc.last_device_id = device_id_;
        header_->revision = doc.revision;

        const std::string plain = model::serialize_document(doc);
        const auto blob = crypto::seal_envelope(
            *header_,
            dek_.span(),
            {reinterpret_cast<const uint8_t*>(plain.data()), plain.size()});
        vault_store_.write_atomic(blob);
        current_doc_ = doc;
        return {
            {"document", doc},
            {"local_sha256", compute_sha256_hex(blob)},
            {"local_size_bytes", static_cast<uint64_t>(blob.size())},
            {"local_revision", doc.revision},
            {"local_updated_at", doc.updated_at},
        };
    }

    if (method == "vault.sync") {
        std::string err;
        std::string err_code;
        auto access = ensure_access_token(&err, &err_code);
        if (!access) {
            {
                std::lock_guard<std::mutex> lock(mu_);
                last_error_code_ = err_code;
                last_error_message_ = err;
                save_sync_state();
            }
            throw std::runtime_error(err_code.empty() ? err : (err_code + ": " + err));
        }

        crypto::VaultHeader hdr_copy;
        crypto::SecureBytes dek_copy;
        std::optional<model::VaultDocument> base_copy;
        model::VaultDocument local_copy;
        sync::SyncState st_copy;
        {
            std::lock_guard<std::mutex> lock(mu_);
            if (!unlocked_ || !header_ || !current_doc_) {
                throw std::runtime_error("Vault is locked");
            }
            hdr_copy = *header_;
            dek_copy = dek_.clone();
            base_copy = base_doc_;
            local_copy = *current_doc_;
            st_copy = sync_state_;
        }

        sync::SyncCoordinator coord(drive_client_, vault_store_);
        const auto outcome = coord.sync_unlocked(*access, hdr_copy, dek_copy.span(), base_copy, local_copy, st_copy);
        if (!outcome.success) {
            {
                std::lock_guard<std::mutex> lock(mu_);
                last_error_code_ = "NETWORK";
                last_error_message_ = outcome.error;
                save_sync_state();
            }
            throw std::runtime_error(outcome.error);
        }

        std::string final_sha;
        uint64_t final_size = 0;
        if (const auto blob = vault_store_.read()) {
            final_size = static_cast<uint64_t>(blob->size());
            final_sha = compute_sha256_hex(*blob);
        }

        bool rollback_warning = false;
        if (const auto broker_session = load_broker_session_dpapi()) {
            sync::CloudAuthBrokerClient broker(broker_session->broker_url, http_client_);
            const auto hb = broker.post_sync_heartbeat(*broker_session, {
                outcome.state.remote_file_id,
                outcome.document.revision,
                final_sha,
                final_size,
                outcome.pushed,
            });
            if (hb.ok && hb.rollback_warning) {
                rollback_warning = true;
                send_os_notification(
                    "Backup Rollback Check",
                    "Google Drive holds an older revision than your last verified backup. Please review.",
                    NotificationSeverity::Warning,
                    "open_sync_popover");
            }
        }

        nlohmann::json telemetry;
        {
            std::lock_guard<std::mutex> lock(mu_);
            header_ = outcome.header;
            base_doc_ = outcome.document;
            current_doc_ = outcome.document;
            sync_state_ = outcome.state;
            remote_sha256_ = final_sha;
            remote_size_bytes_ = final_size;
            remote_updated_at_ = outcome.state.last_sync_at;
            if (outcome.pushed) has_prev_backup_ = true;
            last_error_code_.clear();
            last_error_message_.clear();
            save_sync_state();
            telemetry = build_vault_telemetry_locked();
        }
        return {
            {"ok", true},
            {"pushed", outcome.pushed},
            {"pulled", outcome.pulled},
            {"merged", outcome.merged},
            {"rollback_warning", rollback_warning},
            {"conflict_item_ids", outcome.conflict_item_ids},
            {"last_sync_at", outcome.state.last_sync_at},
            {"document", outcome.document},
            {"meta", telemetry},
        };
    }

    if (method == "vault.rotatePassword") {
        const std::string new_password = params.at("new_password").get<std::string>();
        if (new_password.size() < 8) {
            throw std::runtime_error("New Vault Passphrase must be at least 8 characters.");
        }
        std::lock_guard<std::mutex> lock(mu_);
        if (!unlocked_ || !header_ || !current_doc_) {
            throw std::runtime_error("Vault is locked");
        }
        crypto::rotate_password_slot(*header_, dek_.span(), new_password);
        current_doc_->revision += 1;
        header_->revision = current_doc_->revision;
        const std::string plain = model::serialize_document(*current_doc_);
        const auto blob = crypto::seal_envelope(
            *header_,
            dek_.span(),
            {reinterpret_cast<const uint8_t*>(plain.data()), plain.size()});
        vault_store_.write_atomic(blob);
        return {{"ok", true}, {"key_slots", header_->key_slots}};
    }

    if (method == "vault.rotateRecoveryKey") {
        std::lock_guard<std::mutex> lock(mu_);
        if (!unlocked_ || !header_ || !current_doc_) {
            throw std::runtime_error("Vault is locked");
        }
        const std::string formatted = crypto::rotate_recovery_slot(*header_, dek_.span());
        current_doc_->revision += 1;
        header_->revision = current_doc_->revision;
        const std::string plain = model::serialize_document(*current_doc_);
        const auto blob = crypto::seal_envelope(
            *header_,
            dek_.span(),
            {reinterpret_cast<const uint8_t*>(plain.data()), plain.size()});
        vault_store_.write_atomic(blob);
        return {{"ok", true}, {"recovery_key", formatted}, {"key_slots", header_->key_slots}};
    }

    if (method == "vault.exportEncrypted") {
        const auto blob = vault_store_.read();
        if (!blob) throw std::runtime_error("No vault file available");
        return {{"blob_b64", crypto::base64_encode(*blob)}, {"filename", "henyali-vault.v1.enc"}};
    }

    if (method == "vault.importEncrypted") {
        const std::string b64 = params.at("blob_b64").get<std::string>();
        const auto bytes = crypto::base64_decode(b64);
        (void)crypto::parse_header(bytes);
        vault_store_.write_atomic(bytes);
        lock_vault();
        return {{"ok", true}};
    }

    if (method == "vault.lock") {
        lock_vault();
        return {{"ok", true}};
    }

    if (method == "clipboard.copySecret") {
        const std::string text = params.at("text").get<std::string>();
        const int timeout_sec = params.value("clear_after_seconds", 30);
        const bool ok = clipboard_.copy_secret(text, timeout_sec);
        return {{"ok", ok}, {"clear_after_seconds", timeout_sec}};
    }

    throw std::runtime_error("Unknown IPC method: " + method);
}

} // namespace henyali::desktop
