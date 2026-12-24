#include "tray_icon.hpp"
#include "resource.h"

#include <algorithm>
#include <cwchar>

namespace henyali::desktop {

namespace {

std::wstring utf8_to_wide_tray(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

void copy_trunc_wide(wchar_t* dst, size_t dst_count, const std::wstring& src) {
    if (dst_count == 0) return;
    const size_t n = std::min(dst_count - 1, src.size());
    if (n > 0) {
        wmemcpy(dst, src.data(), n);
    }
    dst[n] = L'\0';
}

} // namespace

TrayIcon::TrayIcon(HWND hwnd) : hwnd_(hwnd) {
    nid_.cbSize = sizeof(NOTIFYICONDATAW);
    nid_.hWnd = hwnd_;
    nid_.uID = 1;
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = WM_HENYALI_TRAY;
    icon_ = static_cast<HICON>(LoadImageW(
        GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(IDI_HENYALI_ICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR));
    if (icon_ != nullptr) {
        owns_icon_ = true;
        nid_.hIcon = icon_;
    } else {
        nid_.hIcon = LoadIconW(nullptr, IDI_SHIELD);
    }
    copy_trunc_wide(nid_.szTip, ARRAYSIZE(nid_.szTip), L"Henyali: Zero-Knowledge Vault");
}

TrayIcon::~TrayIcon() {
    remove();
    if (owns_icon_ && icon_ != nullptr) {
        DestroyIcon(icon_);
        icon_ = nullptr;
        owns_icon_ = false;
    }
}

void TrayIcon::show() {
    if (!added_) {
        nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        added_ = Shell_NotifyIconW(NIM_ADD, &nid_) != FALSE;
        if (added_) {
            nid_.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &nid_);
        }
    }
}

void TrayIcon::recreate() {
    added_ = false;
    show();
    apply_tooltip();
}

void TrayIcon::remove() {
    if (added_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        added_ = false;
    }
}

void TrayIcon::apply_tooltip() {
    const std::wstring state_w = utf8_to_wide_tray(status_.label);
    const std::wstring lock_w = status_.unlocked ? L"Unlocked" : L"Locked";
    const std::wstring tip = L"Henyali — " + state_w + L" (" + lock_w + L")";
    copy_trunc_wide(nid_.szTip, ARRAYSIZE(nid_.szTip), tip);
    if (added_) {
        nid_.uFlags = NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &nid_);
    }
}

void TrayIcon::update_status(const TrayStatusInfo& info) {
    status_ = info;
    apply_tooltip();
}

void TrayIcon::show_notification(const std::wstring& title,
                                 const std::wstring& body,
                                 NotificationSeverity severity,
                                 std::string action_tag) {
    if (!added_) return;
    last_notification_action_ = std::move(action_tag);

    NOTIFYICONDATAW toast = nid_;
    toast.uFlags = NIF_INFO;
    copy_trunc_wide(toast.szInfoTitle, ARRAYSIZE(toast.szInfoTitle), title);
    copy_trunc_wide(toast.szInfo, ARRAYSIZE(toast.szInfo), body);
    switch (severity) {
    case NotificationSeverity::Error:
        toast.dwInfoFlags = NIIF_ERROR;
        break;
    case NotificationSeverity::Warning:
        toast.dwInfoFlags = NIIF_WARNING;
        break;
    case NotificationSeverity::Info:
    default:
        toast.dwInfoFlags = NIIF_INFO;
        break;
    }
    Shell_NotifyIconW(NIM_MODIFY, &toast);
}

std::string TrayIcon::consume_last_notification_action() {
    std::string out = std::move(last_notification_action_);
    last_notification_action_ = "focus_window";
    return out;
}

void TrayIcon::show_context_menu() {
    POINT pt{};
    GetCursorPos(&pt);
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) return;

    const std::wstring status_header = L"Drive: " + utf8_to_wide_tray(status_.label);
    AppendMenuW(menu, MF_STRING | MF_GRAYED | MF_DISABLED, 0, status_header.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(menu, MF_STRING, ID_TRAY_SHOW, L"Open Henyali");

    std::wstring qf_label = L"Quick Find";
    if (!status_.hotkey_summon.empty()) {
        qf_label += L"\t" + utf8_to_wide_tray(status_.hotkey_summon);
    }
    AppendMenuW(menu, MF_STRING, ID_TRAY_QUICK_FIND, qf_label.c_str());

    const UINT sync_flags =
        MF_STRING | ((status_.unlocked && status_.authenticated) ? 0 : (MF_GRAYED | MF_DISABLED));
    AppendMenuW(menu, sync_flags, ID_TRAY_SYNC, L"Sync with Google Drive Now");

    const UINT lock_flags = MF_STRING | (status_.unlocked ? 0 : (MF_GRAYED | MF_DISABLED));
    AppendMenuW(menu, lock_flags, ID_TRAY_LOCK, L"Lock Vault Now");

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    const UINT startup_flags = MF_STRING | (status_.launch_at_startup ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuW(menu, startup_flags, ID_TRAY_STARTUP, L"Start with Windows");

    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Quit Henyali");

    SetForegroundWindow(hwnd_);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

} // namespace henyali::desktop
