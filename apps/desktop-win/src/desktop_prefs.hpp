#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <windows.h>

namespace henyali::desktop {

struct DesktopPrefs {
    std::string cloud_auth_url;
    bool native_notifications = true;
    bool close_to_tray = true;
    bool first_tray_hide_notified = false;
    bool launch_at_startup = false;
    bool global_hotkeys_enabled = true;
    std::string hotkey_summon = "Ctrl+Alt+H";
    std::string hotkey_lock = "Ctrl+Shift+Alt+L";
};

void to_json(nlohmann::json& j, const DesktopPrefs& p);
void from_json(const nlohmann::json& j, DesktopPrefs& p);

/// Parses a human-readable hotkey combo like "Ctrl+Alt+H" or "Ctrl+Shift+Alt+L"
/// into Win32 `RegisterHotKey` modifiers and virtual-key code.
/// Requires at least one modifier key (Ctrl, Alt, Shift, Win) and one key.
[[nodiscard]] bool parse_hotkey_string(const std::string& combo, UINT& out_mods, UINT& out_vk);

/// Loads preferences from disk, applying environment/build-time defaults when unset.
[[nodiscard]] DesktopPrefs load_desktop_prefs(const std::filesystem::path& path);

/// Saves preferences atomically to disk.
void save_desktop_prefs(const std::filesystem::path& path, const DesktopPrefs& prefs);

/// Manages `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\Henyali` (no UAC/admin required).
[[nodiscard]] bool apply_windows_startup_setting(bool enable, const std::wstring& exe_path);
[[nodiscard]] bool query_windows_startup_setting();

} // namespace henyali::desktop
