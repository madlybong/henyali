#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace henyali::desktop {

/// Copies secrets to the Windows clipboard while excluding them from:
/// - Windows Clipboard History (Win+V): CanIncludeInClipboardHistory = 0
/// - Microsoft Cloud Clipboard Sync:    CanUploadToCloudClipboard = 0
/// - Clipboard monitor processing:      ExcludeClipboardContentFromMonitorProcessing
/// Automatically clears the clipboard after `clear_after_seconds` ONLY if the
/// clipboard still holds the exact SHA-256 hash of the copied secret.
class ClipboardGuard {
public:
    ClipboardGuard() = default;
    ~ClipboardGuard();

    ClipboardGuard(const ClipboardGuard&) = delete;
    ClipboardGuard& operator=(const ClipboardGuard&) = delete;

    bool copy_secret(const std::string& utf8_text, int clear_after_seconds = 30);
    void clear_if_unchanged();

private:
    void cancel_timer();

    std::mutex mu_;
    std::vector<uint8_t> last_secret_hash_;
    uint64_t generation_ = 0;
    std::thread timer_thread_;
    std::atomic<bool> shutting_down_{false};
};

} // namespace henyali::desktop
