#pragma once

#include <string>
#include <windows.h>
#include <shellapi.h>

namespace henyali::desktop {

constexpr UINT WM_HENYALI_TRAY = WM_APP + 10;
constexpr UINT ID_TRAY_SHOW = 2001;
constexpr UINT ID_TRAY_QUICK_FIND = 2002;
constexpr UINT ID_TRAY_SYNC = 2003;
constexpr UINT ID_TRAY_LOCK = 2004;
constexpr UINT ID_TRAY_STARTUP = 2005;
constexpr UINT ID_TRAY_EXIT = 2006;

enum class NotificationSeverity {
    Info,
    Warning,
    Error,
};

struct TrayStatusInfo {
    std::string sync_state = "not_connected";
    std::string label = "Local only";
    bool unlocked = false;
    bool authenticated = false;
    bool launch_at_startup = false;
    std::string hotkey_summon = "Ctrl+Alt+H";
};

class TrayIcon {
public:
    explicit TrayIcon(HWND hwnd);
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    void show();
    void recreate();
    void remove();
    void update_status(const TrayStatusInfo& info);
    void show_notification(const std::wstring& title,
                           const std::wstring& body,
                           NotificationSeverity severity,
                           std::string action_tag);
    [[nodiscard]] std::string consume_last_notification_action();
    void show_context_menu();

private:
    void apply_tooltip();

    HWND hwnd_;
    bool added_ = false;
    bool owns_icon_ = false;
    HICON icon_ = nullptr;
    NOTIFYICONDATAW nid_{};
    TrayStatusInfo status_;
    std::string last_notification_action_ = "focus_window";
};

} // namespace henyali::desktop
