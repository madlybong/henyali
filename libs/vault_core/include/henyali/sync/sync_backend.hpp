#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace henyali::sync {

struct RemoteVaultMeta {
    bool exists = false;
    std::string file_id;
    std::string name;
    std::string etag;
    std::string head_revision_id;
    std::string md5_checksum;
    std::string modified_time;
    uint64_t size = 0;
};

struct RemoteVaultDownload {
    RemoteVaultMeta meta;
    std::vector<uint8_t> bytes;
};

enum class UploadStatus {
    Ok,
    PreconditionFailed412,
    Unauthorized401,
    NotFound404,
    Error,
};

struct RemoteUploadResult {
    UploadStatus status = UploadStatus::Error;
    RemoteVaultMeta meta;
    std::string error;
};

/// Abstract cloud storage sync backend (future-proof for S3, OneDrive, WebDAV, self-hosted server).
class ISyncBackend {
public:
    virtual ~ISyncBackend() = default;

    [[nodiscard]] virtual std::optional<RemoteVaultMeta> get_remote_meta(
        const std::string& access_token,
        std::string* out_error = nullptr) = 0;

    [[nodiscard]] virtual std::optional<RemoteVaultDownload> download_vault(
        const std::string& access_token,
        const std::string& file_id,
        std::string* out_error = nullptr) = 0;

    [[nodiscard]] virtual RemoteUploadResult upload_new_vault(
        const std::string& access_token,
        std::span<const uint8_t> bytes) = 0;

    [[nodiscard]] virtual RemoteUploadResult update_vault_conditional(
        const std::string& access_token,
        const std::string& file_id,
        std::span<const uint8_t> bytes,
        const std::string& if_match_etag) = 0;

    virtual void rotate_backup_snapshot(const std::string& access_token,
                                        std::span<const uint8_t> prev_bytes) = 0;
};

} // namespace henyali::sync
