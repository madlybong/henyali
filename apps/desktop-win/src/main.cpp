#include "desktop_prefs.hpp"
#include "hotkey_manager.hpp"
#include "ipc_dispatcher.hpp"
#include "resource.h"
#include "tray_icon.hpp"
#include "webview_host.hpp"

#include <cwchar>
#include <dwmapi.h>
#include <filesystem>
#include <memory>
#include <string>
#include <windows.h>
#include <wtsapi32.h>

namespace {

constexpr UINT WM_HENYALI_WAKE = WM_APP + 30;
constexpr UINT_PTR ID_TIMER_BG_SYNC = 4001;
constexpr UINT kBgSyncIntervalMs = 5 * 60 * 1000; // 5 minutes

struct PendingOsNotification {
    std::wstring title;
    std::wstring body;
    henyali::desktop::NotificationSeverity severity = henyali::desktop::NotificationSeverity::Info;
    std::string action_tag = "focus_window";
};

constexpr UINT WM_HENYALI_NOTIFY_OS = WM_APP + 31;
constexpr UINT WM_HENYALI_UPDATE_TRAY = WM_APP + 32;
constexpr UINT WM_HENYALI_REQUEST_QUIT = WM_APP + 33;

struct AppState {
    // Destroy tray/hotkeys -> webview (joins RPC worker thread) -> dispatcher in reverse order.
    std::unique_ptr<henyali::desktop::IpcDispatcher> dispatcher;
    std::unique_ptr<henyali::desktop::WebViewHost> webview;
    std::unique_ptr<henyali::desktop::TrayIcon> tray;
    std::unique_ptr<henyali::desktop::HotkeyManager> hotkeys;
    bool quitting = false;
};

AppState* g_state = nullptr;
UINT g_msg_taskbar_created = 0;

std::wstring utf8_to_wide_main(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

void apply_dwm_titlebar_theme(HWND hwnd, bool dark) noexcept {
    const BOOL use_dark = dark ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &use_dark, sizeof(use_dark)))) {
        (void)DwmSetWindowAttribute(hwnd, 19, &use_dark, sizeof(use_dark));
    }
}

void restore_and_focus(HWND hwnd) {
    if (!IsWindowVisible(hwnd)) {
        ShowWindow(hwnd, SW_SHOW);
    }
    if (IsIconic(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
    }
    SetForegroundWindow(hwnd);
}

std::filesystem::path get_app_data_dir() {
    wchar_t buf[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    if (n > 0) {
        return std::filesystem::path(buf) / L"Henyali";
    }
    return std::filesystem::current_path() / L"data";
}

std::filesystem::path get_assets_dir() {
    wchar_t exe_path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    return std::filesystem::path(exe_path).parent_path() / L"assets";
}

bool has_background_flag(LPWSTR cmd_line) {
    return cmd_line != nullptr && wcsstr(cmd_line, L"--background") != nullptr;
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (g_msg_taskbar_created != 0 && msg == g_msg_taskbar_created) {
        if (g_state != nullptr && g_state->tray) {
            g_state->tray->recreate();
        }
        return 0;
    }

    switch (msg) {
    case WM_SIZE:
        if (g_state != nullptr && g_state->webview) {
            g_state->webview->resize();
        }
        return 0;

    case WM_CLOSE:
        if (g_state != nullptr && !g_state->quitting && g_state->dispatcher) {
            const auto prefs = g_state->dispatcher->current_prefs();
            if (prefs.close_to_tray) {
                g_state->dispatcher->push_event("app.prepareHideToTray");
                ShowWindow(hwnd, SW_HIDE);
                if (!prefs.first_tray_hide_notified && prefs.native_notifications && g_state->tray) {
                    const std::wstring hint = prefs.global_hotkeys_enabled && !prefs.hotkey_summon.empty()
                                                  ? (L"Press " + utf8_to_wide_main(prefs.hotkey_summon) + L" anytime to reopen.")
                                                  : L"Click the shield icon in your system tray anytime to reopen.";
                    g_state->tray->show_notification(
                        L"Henyali is running in the tray",
                        hint,
                        henyali::desktop::NotificationSeverity::Info,
                        "focus_window");
                    g_state->dispatcher->mark_first_tray_hide_notified();
                }
                return 0;
            }
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_HENYALI_WAKE:
        restore_and_focus(hwnd);
        return 0;

    case henyali::desktop::WM_HENYALI_ASYNC_MSG: {
        auto* payload = reinterpret_cast<std::string*>(lparam);
        if (payload != nullptr) {
            if (g_state != nullptr && g_state->webview) {
                g_state->webview->post_json(*payload);
            }
            delete payload;
        }
        return 0;
    }

    case WM_HENYALI_NOTIFY_OS: {
        auto* note = reinterpret_cast<PendingOsNotification*>(lparam);
        if (note != nullptr) {
            if (g_state != nullptr && g_state->tray) {
                g_state->tray->show_notification(note->title, note->body, note->severity, note->action_tag);
            }
            delete note;
        }
        return 0;
    }

    case WM_HENYALI_UPDATE_TRAY: {
        auto* info = reinterpret_cast<henyali::desktop::TrayStatusInfo*>(lparam);
        if (info != nullptr) {
            if (g_state != nullptr && g_state->tray) {
                g_state->tray->update_status(*info);
            }
            delete info;
        }
        return 0;
    }

    case WM_HENYALI_REQUEST_QUIT:
        if (g_state != nullptr) {
            g_state->quitting = true;
        }
        DestroyWindow(hwnd);
        return 0;

    case henyali::desktop::WM_HENYALI_SET_THEME:
        apply_dwm_titlebar_theme(hwnd, wparam != 0);
        return 0;

    case WM_HOTKEY:
        if (g_state != nullptr && g_state->dispatcher) {
            if (wparam == henyali::desktop::ID_HOTKEY_SUMMON) {
                restore_and_focus(hwnd);
                g_state->dispatcher->push_event("ui.openQuickFind");
            } else if (wparam == henyali::desktop::ID_HOTKEY_LOCK) {
                g_state->dispatcher->lock_vault("Locked via global shortcut.");
            }
        }
        return 0;

    case WM_TIMER:
        if (wparam == ID_TIMER_BG_SYNC && g_state != nullptr && g_state->dispatcher) {
            if (g_state->dispatcher->is_unlocked() && g_state->dispatcher->is_authenticated()) {
                g_state->dispatcher->push_event("sync.backgroundTick");
            }
        }
        return 0;

    case WM_WTSSESSION_CHANGE:
        if (wparam == WTS_SESSION_LOCK && g_state != nullptr && g_state->dispatcher) {
            g_state->dispatcher->lock_vault("Automatically locked because Windows locked.");
        }
        return 0;

    case henyali::desktop::WM_HENYALI_TRAY:
        // Under NOTIFYICON_VERSION_4, the notification event lives in LOWORD(lparam).
        switch (LOWORD(lparam)) {
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
            restore_and_focus(hwnd);
            break;
        case WM_CONTEXTMENU:
        case WM_RBUTTONUP:
            if (g_state != nullptr && g_state->tray) {
                g_state->tray->show_context_menu();
            }
            break;
        case NIN_BALLOONUSERCLICK:
            restore_and_focus(hwnd);
            if (g_state != nullptr && g_state->tray && g_state->dispatcher) {
                const std::string action = g_state->tray->consume_last_notification_action();
                g_state->dispatcher->push_event("notification.clicked", {{"action", action}});
            }
            break;
        default:
            break;
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case henyali::desktop::ID_TRAY_SHOW:
            restore_and_focus(hwnd);
            break;
        case henyali::desktop::ID_TRAY_QUICK_FIND:
            restore_and_focus(hwnd);
            if (g_state != nullptr && g_state->dispatcher) {
                g_state->dispatcher->push_event("ui.openQuickFind");
            }
            break;
        case henyali::desktop::ID_TRAY_SYNC:
            if (g_state != nullptr && g_state->dispatcher) {
                g_state->dispatcher->push_event("sync.backgroundTick");
            }
            break;
        case henyali::desktop::ID_TRAY_LOCK:
            if (g_state != nullptr && g_state->dispatcher) {
                g_state->dispatcher->lock_vault();
            }
            break;
        case henyali::desktop::ID_TRAY_STARTUP:
            if (g_state != nullptr && g_state->dispatcher) {
                const bool currently = g_state->dispatcher->current_prefs().launch_at_startup;
                (void)g_state->dispatcher->set_launch_at_startup(!currently);
            }
            break;
        case henyali::desktop::ID_TRAY_EXIT:
            if (g_state != nullptr) {
                g_state->quitting = true;
            }
            DestroyWindow(hwnd);
            break;
        default:
            break;
        }
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, ID_TIMER_BG_SYNC);
        WTSUnRegisterSessionNotification(hwnd);
        if (g_state != nullptr) {
            if (g_state->hotkeys) {
                g_state->hotkeys->unregister_all();
            }
            if (g_state->tray) {
                g_state->tray->remove();
            }
            if (g_state->webview) {
                g_state->webview->stop_worker();
            }
            if (g_state->dispatcher) {
                g_state->dispatcher->cancel_oauth_and_join();
                g_state->dispatcher->lock_vault();
            }
        }
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

} // namespace

int APIENTRY wWinMain(HINSTANCE hinstance, HINSTANCE, LPWSTR cmd_line, int ncmd_show) {
    // Enforce single instance so re-opening Henyali wakes the running tray window instead of duplicating.
    HANDLE instance_mutex = CreateMutexW(nullptr, TRUE, L"Local\\HenyaliDesktopSingleInstance");
    if (instance_mutex != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindowW(L"HenyaliDesktopWindow", nullptr); existing != nullptr) {
            PostMessageW(existing, WM_HENYALI_WAKE, 0, 0);
        }
        CloseHandle(instance_mutex);
        return 0;
    }

    (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_msg_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");

    const bool initial_dark = henyali::desktop::IpcDispatcher::detect_windows_dark_mode();
    const bool start_in_background = has_background_flag(cmd_line);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hinstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    HICON large_icon = static_cast<HICON>(LoadImageW(
        hinstance,
        MAKEINTRESOURCEW(IDI_HENYALI_ICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),
        GetSystemMetrics(SM_CYICON),
        LR_DEFAULTCOLOR));
    HICON small_icon = static_cast<HICON>(LoadImageW(
        hinstance,
        MAKEINTRESOURCEW(IDI_HENYALI_ICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR));
    wc.hIcon = large_icon != nullptr ? large_icon : LoadIconW(nullptr, IDI_SHIELD);
    wc.hIconSm = small_icon != nullptr ? small_icon : wc.hIcon;
    wc.hbrBackground = CreateSolidBrush(initial_dark ? RGB(10, 10, 12) : RGB(251, 251, 253));
    wc.lpszClassName = L"HenyaliDesktopWindow";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0,
        L"HenyaliDesktopWindow",
        L"Henyali",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1320,
        840,
        nullptr,
        nullptr,
        hinstance,
        nullptr);
    if (hwnd == nullptr) {
        CoUninitialize();
        if (instance_mutex != nullptr) CloseHandle(instance_mutex);
        return 1;
    }

    apply_dwm_titlebar_theme(hwnd, initial_dark);
    WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION);

    AppState state;
    g_state = &state;
    state.hotkeys = std::make_unique<henyali::desktop::HotkeyManager>(hwnd);

    henyali::desktop::DesktopHostCallbacks callbacks;
    callbacks.set_theme = [hwnd](bool dark) {
        PostMessageW(hwnd, henyali::desktop::WM_HENYALI_SET_THEME, dark ? 1 : 0, 0);
    };
    callbacks.notify_os = [hwnd](const std::string& title,
                                 const std::string& body,
                                 henyali::desktop::NotificationSeverity severity,
                                 const std::string& action_tag) {
        auto* note = new PendingOsNotification{
            utf8_to_wide_main(title),
            utf8_to_wide_main(body),
            severity,
            action_tag,
        };
        if (PostMessageW(hwnd, WM_HENYALI_NOTIFY_OS, 0, reinterpret_cast<LPARAM>(note)) == 0) {
            delete note;
        }
    };
    callbacks.update_tray_status = [hwnd](const henyali::desktop::TrayStatusInfo& info) {
        auto* copy = new henyali::desktop::TrayStatusInfo(info);
        if (PostMessageW(hwnd, WM_HENYALI_UPDATE_TRAY, 0, reinterpret_cast<LPARAM>(copy)) == 0) {
            delete copy;
        }
    };
    callbacks.apply_desktop_prefs = [&state](const henyali::desktop::DesktopPrefs& prefs) {
        return state.hotkeys ? state.hotkeys->apply(prefs) : henyali::desktop::HotkeyRegistrationStatus{};
    };
    callbacks.request_quit = [hwnd]() {
        PostMessageW(hwnd, WM_HENYALI_REQUEST_QUIT, 0, 0);
    };

    state.dispatcher = std::make_unique<henyali::desktop::IpcDispatcher>(
        get_app_data_dir(),
        [hwnd](const std::string& json) {
            auto* copy = new std::string(json);
            if (PostMessageW(hwnd, henyali::desktop::WM_HENYALI_ASYNC_MSG, 0, reinterpret_cast<LPARAM>(copy)) == 0) {
                delete copy;
            }
        },
        nullptr,
        std::move(callbacks));
    state.webview = std::make_unique<henyali::desktop::WebViewHost>(
        hwnd, get_assets_dir(), *state.dispatcher, initial_dark);
    state.tray = std::make_unique<henyali::desktop::TrayIcon>(hwnd);
    state.tray->show();

    // Register configured global OS hotkeys immediately on startup
    (void)state.dispatcher->handle_message(
        R"({"jsonrpc":"2.0","id":0,"method":"desktop.updatePrefs","params":{}})");

    SetTimer(hwnd, ID_TIMER_BG_SYNC, kBgSyncIntervalMs, nullptr);

    if (!start_in_background) {
        ShowWindow(hwnd, ncmd_show);
        UpdateWindow(hwnd);
    }
    state.webview->initialize();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g_state = nullptr;
    CoUninitialize();
    if (instance_mutex != nullptr) {
        CloseHandle(instance_mutex);
    }
    return static_cast<int>(msg.wParam);
}
