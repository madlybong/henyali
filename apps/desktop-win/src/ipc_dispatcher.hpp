#pragma once

#include "clipboard_guard.hpp"
#include "desktop_prefs.hpp"
#include "hotkey_manager.hpp"
#include "tray_icon.hpp"

#include "henyali/crypto/vault_envelope.hpp"
#include "henyali/model/vault_document.hpp"
#include "henyali/storage/atomic_file_store.hpp"
#include "henyali/sync/cloud_auth_broker.hpp"
#include "henyali/sync/google_drive_appdata.hpp"
#include "henyali/sync/google_oauth.hpp"
#include "henyali/sync/http_client.hpp"
#include "henyali/sync/sync_coordinator.hpp"
#include "henyali/sync/token_store.hpp"

#include <atomic>
#include <filesystem>
#include <functional>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <thread>

namespace henyali::desktop {

struct DesktopHostCallbacks {
    std::function<void(bool dark)> set_theme;
    std::function<void(const std::string& title,
                       const std::string& body,
                       NotificationSeverity severity,
                       const std::string& action_tag)> notify_os;
    std::function<void(const TrayStatusInfo& info)> update_tray_status;
    std::function<HotkeyRegistrationStatus(const DesktopPrefs& prefs)> apply_desktop_prefs;
    std::function<void()> request_quit;
};

/// Handles typed JSON-RPC 2.0 requests from the Vue 3 WebView2 frontend.
/// All cryptography, local atomic disk writes, DPAPI tokens/OAuth credentials, Cloud Auth Broker
/// sessions, and Google Drive sync execute natively inside C++20 `henyali_core`.
/// Google sign-in runs on its own dedicated cancellable thread so the main RPC queue never stalls.
class IpcDispatcher {
public:
    IpcDispatcher(std::filesystem::path data_dir,
                  std::function<void(const std::string& json)> async_notify,
                  std::function<void(bool dark)> theme_callback = nullptr,
                  DesktopHostCallbacks host_callbacks = {});
    ~IpcDispatcher();

    IpcDispatcher(const IpcDispatcher&) = delete;
    IpcDispatcher& operator=(const IpcDispatcher&) = delete;

    /// Synchronous JSON-RPC handler returning serialized JSON response string.
    [[nodiscard]] std::string handle_message(const std::string& raw_json);

    /// Immediately locks vault and wipes DEK + decrypted document from memory (e.g., on WTS_SESSION_LOCK).
    void lock_vault(const std::string& os_notify_reason = {});

    /// Cancels any in-progress browser Google sign-in and joins its thread.
    void cancel_oauth_and_join();

    /// Returns current desktop preferences (thread-safe copy).
    [[nodiscard]] DesktopPrefs current_prefs() const;

    /// Marks the one-time minimize-to-tray notification as shown.
    void mark_first_tray_hide_notified();

    /// Toggles Windows startup (`HKCU\...\Run`) from tray menu.
    bool set_launch_at_startup(bool enable);

    /// Returns current unlocked/auth state for tray menu enabling/disabling.
    [[nodiscard]] bool is_unlocked() const;
    [[nodiscard]] bool is_authenticated() const;

    /// Pushes an async event (e.g. `ui.openQuickFind`, `sync.backgroundTick`, `app.prepareHideToTray`) to WebView2.
    void push_event(const std::string& method, const nlohmann::json& params = nlohmann::json::object());

    [[nodiscard]] static bool detect_windows_dark_mode() noexcept;

private:
    void load_oauth_config();
    void save_oauth_config_dpapi(const std::string& client_id, const std::string& client_secret);
    void save_broker_session_dpapi(const sync::CloudBrokerSession& session);
    [[nodiscard]] std::optional<sync::CloudBrokerSession> load_broker_session_dpapi() const;
    void clear_broker_session_dpapi();
    void load_sync_state();
    void save_sync_state();
    void load_or_create_device_id();
    void notify_async(const nlohmann::json& payload);
    void send_os_notification(const std::string& title,
                              const std::string& body,
                              NotificationSeverity severity,
                              const std::string& action_tag);
    void refresh_tray_status(const std::string& sync_state_override = {},
                             const std::string& label_override = {});
    [[nodiscard]] std::optional<std::string> ensure_access_token(std::string* out_error,
                                                                   std::string* out_error_code = nullptr);
    [[nodiscard]] nlohmann::json build_vault_telemetry_locked() const;
    [[nodiscard]] nlohmann::json dispatch(const std::string& method, const nlohmann::json& params);

    std::filesystem::path data_dir_;
    std::function<void(const std::string& json)> async_notify_;
    DesktopHostCallbacks host_callbacks_;

    mutable std::mutex mu_;
    std::string device_id_;
    DesktopPrefs prefs_;
    HotkeyRegistrationStatus hotkey_status_;
    storage::AtomicFileStore vault_store_;
    sync::TokenStore token_store_;
    sync::CurlHttpClient http_client_;
    sync::GoogleOAuthConfig oauth_config_;
    sync::GoogleDriveAppDataClient drive_client_;
    sync::SyncState sync_state_;
    std::string remote_sha256_;
    uint64_t remote_size_bytes_ = 0;
    std::string remote_updated_at_;
    bool has_prev_backup_ = false;
    std::string last_error_code_;
    std::string last_error_message_;
    std::string cached_drive_access_token_;
    int64_t cached_drive_token_exp_unix_ = 0;
    std::string last_sync_state_ = "not_connected";
    std::string last_sync_label_ = "Local only";
    ClipboardGuard clipboard_;

    // Dedicated cancellable OAuth thread (never blocks main RPC worker!)
    std::mutex oauth_mu_;
    std::thread oauth_thread_;
    std::atomic<bool> oauth_in_progress_{false};
    std::atomic<bool> oauth_cancel_{false};

    // Unlocked vault state (strictly wiped on lock!)
    bool unlocked_ = false;
    std::optional<crypto::VaultHeader> header_;
    crypto::SecureBytes dek_;
    std::optional<model::VaultDocument> base_doc_;
    std::optional<model::VaultDocument> current_doc_;
};

} // namespace henyali::desktop
