#include "desktop_prefs.hpp"

#include "henyali/storage/atomic_file_store.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace henyali::desktop {

namespace {

constexpr const wchar_t* kRunKeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kRunValueName = L"Henyali";

std::string get_env_string(const char* name) {
    char* buf = nullptr;
    size_t len = 0;
    if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr) {
        std::string val(buf);
        std::free(buf);
        return val;
    }
    return {};
}

std::string to_lower_trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

void to_json(nlohmann::json& j, const DesktopPrefs& p) {
    j = nlohmann::json{
        {"cloud_auth_url", p.cloud_auth_url},
        {"native_notifications", p.native_notifications},
        {"close_to_tray", p.close_to_tray},
        {"first_tray_hide_notified", p.first_tray_hide_notified},
        {"launch_at_startup", p.launch_at_startup},
        {"global_hotkeys_enabled", p.global_hotkeys_enabled},
        {"hotkey_summon", p.hotkey_summon},
        {"hotkey_lock", p.hotkey_lock},
    };
}

void from_json(const nlohmann::json& j, DesktopPrefs& p) {
    if (j.contains("cloud_auth_url") && j.at("cloud_auth_url").is_string()) {
        p.cloud_auth_url = j.at("cloud_auth_url").get<std::string>();
    }
    p.native_notifications = j.value("native_notifications", p.native_notifications);
    p.close_to_tray = j.value("close_to_tray", p.close_to_tray);
    p.first_tray_hide_notified = j.value("first_tray_hide_notified", p.first_tray_hide_notified);
    p.launch_at_startup = j.value("launch_at_startup", p.launch_at_startup);
    p.global_hotkeys_enabled = j.value("global_hotkeys_enabled", p.global_hotkeys_enabled);
    if (j.contains("hotkey_summon") && j.at("hotkey_summon").is_string()) {
        p.hotkey_summon = j.at("hotkey_summon").get<std::string>();
    }
    if (j.contains("hotkey_lock") && j.at("hotkey_lock").is_string()) {
        p.hotkey_lock = j.at("hotkey_lock").get<std::string>();
    }
}

bool parse_hotkey_string(const std::string& combo, UINT& out_mods, UINT& out_vk) {
    UINT mods = 0;
    UINT vk = 0;

    std::stringstream ss(combo);
    std::string part;
    while (std::getline(ss, part, '+')) {
        const std::string tok = to_lower_trim(part);
        if (tok.empty()) continue;

        if (tok == "ctrl" || tok == "control") {
            mods |= MOD_CONTROL;
        } else if (tok == "alt" || tok == "menu") {
            mods |= MOD_ALT;
        } else if (tok == "shift") {
            mods |= MOD_SHIFT;
        } else if (tok == "win" || tok == "meta" || tok == "super") {
            mods |= MOD_WIN;
        } else if (vk != 0) {
            return false; // Multiple primary keys not supported
        } else if (tok.size() == 1 && tok[0] >= 'a' && tok[0] <= 'z') {
            vk = static_cast<UINT>(std::toupper(static_cast<unsigned char>(tok[0])));
        } else if (tok.size() == 1 && tok[0] >= '0' && tok[0] <= '9') {
            vk = static_cast<UINT>(tok[0]);
        } else if (tok == "space") {
            vk = VK_SPACE;
        } else if (tok.size() >= 2 && tok[0] == 'f') {
            try {
                const int fnum = std::stoi(tok.substr(1));
                if (fnum >= 1 && fnum <= 12) {
                    vk = static_cast<UINT>(VK_F1 + (fnum - 1));
                } else {
                    return false;
                }
            } catch (...) {
                return false;
            }
        } else {
            return false;
        }
    }

    if (mods == 0 || vk == 0) {
        return false;
    }
    out_mods = mods | MOD_NOREPEAT;
    out_vk = vk;
    return true;
}

DesktopPrefs load_desktop_prefs(const std::filesystem::path& path) {
    DesktopPrefs prefs;
    if (const auto bytes = storage::AtomicFileStore::read_file(path); bytes && !bytes->empty()) {
        try {
            const auto j = nlohmann::json::parse(
                std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()),
                nullptr,
                true);
            prefs = j.get<DesktopPrefs>();
        } catch (...) {
        }
    }

    // Environment override always takes precedence when explicitly set
    if (const std::string env_url = get_env_string("HENYALI_CLOUD_AUTH_URL"); !env_url.empty()) {
        prefs.cloud_auth_url = env_url;
    }
#ifdef HENYALI_DEFAULT_CLOUD_AUTH_URL
    if (prefs.cloud_auth_url.empty()) {
        prefs.cloud_auth_url = HENYALI_DEFAULT_CLOUD_AUTH_URL;
    }
#endif
    return prefs;
}

void save_desktop_prefs(const std::filesystem::path& path, const DesktopPrefs& prefs) {
    const std::string dumped = nlohmann::json(prefs).dump(2);
    storage::AtomicFileStore::write_file_atomic(
        path,
        {reinterpret_cast<const uint8_t*>(dumped.data()), dumped.size()},
        false);
}

bool apply_windows_startup_setting(bool enable, const std::wstring& exe_path) {
    HKEY key = nullptr;
    const LSTATUS st = RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_SET_VALUE, &key);
    if (st != ERROR_SUCCESS || key == nullptr) {
        return false;
    }
    bool ok = false;
    if (enable) {
        const std::wstring cmd = L"\"" + exe_path + L"\" --background";
        const DWORD byte_len = static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t));
        ok = RegSetValueExW(
                 key,
                 kRunValueName,
                 0,
                 REG_SZ,
                 reinterpret_cast<const BYTE*>(cmd.c_str()),
                 byte_len) == ERROR_SUCCESS;
    } else {
        const LSTATUS del = RegDeleteValueW(key, kRunValueName);
        ok = (del == ERROR_SUCCESS || del == ERROR_FILE_NOT_FOUND);
    }
    RegCloseKey(key);
    return ok;
}

bool query_windows_startup_setting() {
    DWORD type = 0;
    DWORD size = 0;
    const LSTATUS st = RegGetValueW(
        HKEY_CURRENT_USER, kRunKeyPath, kRunValueName, RRF_RT_REG_SZ, &type, nullptr, &size);
    return st == ERROR_SUCCESS && size > 0;
}

} // namespace henyali::desktop
