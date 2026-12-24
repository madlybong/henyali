#pragma once

#include "desktop_prefs.hpp"

#include <string>
#include <windows.h>

namespace henyali::desktop {

constexpr int ID_HOTKEY_SUMMON = 1;
constexpr int ID_HOTKEY_LOCK = 2;

struct HotkeyRegistrationStatus {
    std::string summon_status = "disabled"; // "registered" | "conflict" | "invalid" | "disabled"
    std::string lock_status = "disabled";
};

class HotkeyManager {
public:
    explicit HotkeyManager(HWND hwnd);
    ~HotkeyManager();

    HotkeyManager(const HotkeyManager&) = delete;
    HotkeyManager& operator=(const HotkeyManager&) = delete;

    /// Re-applies global OS hotkeys from `prefs` and returns live registration/collision status.
    [[nodiscard]] HotkeyRegistrationStatus apply(const DesktopPrefs& prefs);
    void unregister_all();

    [[nodiscard]] const HotkeyRegistrationStatus& status() const noexcept { return status_; }

private:
    HWND hwnd_;
    bool summon_registered_ = false;
    bool lock_registered_ = false;
    HotkeyRegistrationStatus status_;
};

} // namespace henyali::desktop
