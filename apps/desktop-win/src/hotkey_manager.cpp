#include "hotkey_manager.hpp"

namespace henyali::desktop {

HotkeyManager::HotkeyManager(HWND hwnd) : hwnd_(hwnd) {}

HotkeyManager::~HotkeyManager() {
    unregister_all();
}

void HotkeyManager::unregister_all() {
    if (summon_registered_) {
        UnregisterHotKey(hwnd_, ID_HOTKEY_SUMMON);
        summon_registered_ = false;
    }
    if (lock_registered_) {
        UnregisterHotKey(hwnd_, ID_HOTKEY_LOCK);
        lock_registered_ = false;
    }
    status_.summon_status = "disabled";
    status_.lock_status = "disabled";
}

HotkeyRegistrationStatus HotkeyManager::apply(const DesktopPrefs& prefs) {
    unregister_all();
    if (!prefs.global_hotkeys_enabled || hwnd_ == nullptr) {
        return status_;
    }

    UINT summon_mods = 0;
    UINT summon_vk = 0;
    if (!prefs.hotkey_summon.empty()) {
        if (!parse_hotkey_string(prefs.hotkey_summon, summon_mods, summon_vk)) {
            status_.summon_status = "invalid";
        } else if (RegisterHotKey(hwnd_, ID_HOTKEY_SUMMON, summon_mods, summon_vk) != FALSE) {
            summon_registered_ = true;
            status_.summon_status = "registered";
        } else {
            status_.summon_status = "conflict";
        }
    }

    UINT lock_mods = 0;
    UINT lock_vk = 0;
    if (!prefs.hotkey_lock.empty()) {
        if (!parse_hotkey_string(prefs.hotkey_lock, lock_mods, lock_vk)) {
            status_.lock_status = "invalid";
        } else if (RegisterHotKey(hwnd_, ID_HOTKEY_LOCK, lock_mods, lock_vk) != FALSE) {
            lock_registered_ = true;
            status_.lock_status = "registered";
        } else {
            status_.lock_status = "conflict";
        }
    }

    return status_;
}

} // namespace henyali::desktop
