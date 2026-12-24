#include "clipboard_guard.hpp"

#include "henyali/crypto/primitives.hpp"
#include "henyali/crypto/secure_buffer.hpp"

#include <chrono>
#include <cstring>
#include <windows.h>

namespace henyali::desktop {

namespace {

std::wstring utf8_to_wide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), needed);
    return wide;
}

std::string wide_to_utf8(const std::wstring& wide) {
    if (wide.empty()) {
        return {};
    }
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string utf8(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), needed, nullptr, nullptr);
    return utf8;
}

void set_dword_format(UINT format_id, DWORD value) {
    if (format_id == 0) {
        return;
    }
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (hg == nullptr) {
        return;
    }
    void* ptr = GlobalLock(hg);
    if (ptr != nullptr) {
        std::memcpy(ptr, &value, sizeof(DWORD));
        GlobalUnlock(hg);
        if (SetClipboardData(format_id, hg) == nullptr) {
            GlobalFree(hg);
        }
    } else {
        GlobalFree(hg);
    }
}

void set_empty_exclusion_format(UINT format_id) {
    if (format_id == 0) {
        return;
    }
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (hg == nullptr) {
        return;
    }
    void* ptr = GlobalLock(hg);
    if (ptr != nullptr) {
        const DWORD one = 1;
        std::memcpy(ptr, &one, sizeof(DWORD));
        GlobalUnlock(hg);
        if (SetClipboardData(format_id, hg) == nullptr) {
            GlobalFree(hg);
        }
    } else {
        GlobalFree(hg);
    }
}

} // namespace

ClipboardGuard::~ClipboardGuard() {
    shutting_down_.store(true);
    cancel_timer();
}

void ClipboardGuard::cancel_timer() {
    if (timer_thread_.joinable()) {
        timer_thread_.detach();
    }
}

bool ClipboardGuard::copy_secret(const std::string& utf8_text, int clear_after_seconds) {
    const std::wstring wide = utf8_to_wide(utf8_text);
    const size_t bytes_needed = (wide.size() + 1) * sizeof(wchar_t);

    if (OpenClipboard(nullptr) == 0) {
        return false;
    }
    EmptyClipboard();

    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes_needed);
    if (hg == nullptr) {
        CloseClipboard();
        return false;
    }
    void* ptr = GlobalLock(hg);
    if (ptr == nullptr) {
        GlobalFree(hg);
        CloseClipboard();
        return false;
    }
    std::memcpy(ptr, wide.c_str(), bytes_needed);
    GlobalUnlock(hg);

    if (SetClipboardData(CF_UNICODETEXT, hg) == nullptr) {
        GlobalFree(hg);
        CloseClipboard();
        return false;
    }

    // Enterprise Clipboard Protection (Windows 10/11 documented formats)
    const UINT fmt_exclude = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    const UINT fmt_history = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    const UINT fmt_cloud = RegisterClipboardFormatW(L"CanUploadToCloudClipboard");
    set_empty_exclusion_format(fmt_exclude);
    set_dword_format(fmt_history, 0);
    set_dword_format(fmt_cloud, 0);

    CloseClipboard();

    const auto hash = crypto::sha256(
        {reinterpret_cast<const uint8_t*>(utf8_text.data()), utf8_text.size()});

    uint64_t my_gen = 0;
    {
        std::lock_guard<std::mutex> lock(mu_);
        last_secret_hash_ = hash;
        my_gen = ++generation_;
    }

    if (clear_after_seconds > 0) {
        cancel_timer();
        timer_thread_ = std::thread([this, my_gen, clear_after_seconds]() {
            const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(clear_after_seconds);
            while (!shutting_down_.load() && std::chrono::steady_clock::now() < end) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            if (shutting_down_.load()) {
                return;
            }
            {
                std::lock_guard<std::mutex> lock(mu_);
                if (generation_ != my_gen) {
                    return;
                }
            }
            clear_if_unchanged();
        });
    }
    return true;
}

void ClipboardGuard::clear_if_unchanged() {
    std::vector<uint8_t> expected_hash;
    {
        std::lock_guard<std::mutex> lock(mu_);
        expected_hash = last_secret_hash_;
    }
    if (expected_hash.empty()) {
        return;
    }
    if (OpenClipboard(nullptr) == 0) {
        return;
    }
    bool matches = false;
    HANDLE hdata = GetClipboardData(CF_UNICODETEXT);
    if (hdata != nullptr) {
        const auto* ptr = static_cast<const wchar_t*>(GlobalLock(hdata));
        if (ptr != nullptr) {
            std::string current = wide_to_utf8(std::wstring(ptr));
            GlobalUnlock(hdata);
            const auto cur_hash = crypto::sha256(
                {reinterpret_cast<const uint8_t*>(current.data()), current.size()});
            crypto::secure_wipe_string(current);
            matches = crypto::constant_time_equal(cur_hash, expected_hash);
        }
    }
    if (matches) {
        EmptyClipboard();
    }
    CloseClipboard();

    std::lock_guard<std::mutex> lock(mu_);
    last_secret_hash_.clear();
}

} // namespace henyali::desktop
