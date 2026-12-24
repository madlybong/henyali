#pragma once

#include "henyali/sync/http_client.hpp"
#include "henyali/sync/sync_backend.hpp"

#include <string>

namespace henyali::sync {

struct GoogleDriveConfig {
    std::string api_base_url = "https://www.googleapis.com";
    std::string vault_filename = "vault.v1.enc";
    std::string backup_filename = "vault.v1.prev.enc";
};

/// Google Drive API v3 client strictly scoped to hidden `appDataFolder` (`drive.appdata`).
/// Uses multipart uploads and HTTP `If-Match` optimistic locking for race-free multi-device sync.
class GoogleDriveAppDataClient final : public ISyncBackend {
public:
    GoogleDriveAppDataClient(IHttpClient& http, GoogleDriveConfig config = {});

    [[nodiscard]] std::optional<RemoteVaultMeta> get_remote_meta(
        const std::string& access_token,
        std::string* out_error = nullptr) override;

    [[nodiscard]] std::optional<RemoteVaultDownload> download_vault(
        const std::string& access_token,
        const std::string& file_id,
        std::string* out_error = nullptr) override;

    [[nodiscard]] RemoteUploadResult upload_new_vault(
        const std::string& access_token,
        std::span<const uint8_t> bytes) override;

    [[nodiscard]] RemoteUploadResult update_vault_conditional(
        const std::string& access_token,
        const std::string& file_id,
        std::span<const uint8_t> bytes,
        const std::string& if_match_etag) override;

    void rotate_backup_snapshot(const std::string& access_token,
                                std::span<const uint8_t> prev_bytes) override;

private:
    [[nodiscard]] std::optional<RemoteVaultMeta> find_file_in_appdata(
        const std::string& access_token,
        const std::string& filename,
        std::string* out_error = nullptr);

    [[nodiscard]] RemoteUploadResult upload_multipart_create(const std::string& access_token,
                                                             const std::string& filename,
                                                             std::span<const uint8_t> bytes);

    [[nodiscard]] RemoteUploadResult upload_multipart_patch(const std::string& access_token,
                                                            const std::string& file_id,
                                                            const std::string& filename,
                                                            std::span<const uint8_t> bytes,
                                                            const std::string& if_match_etag);

    IHttpClient& http_;
    GoogleDriveConfig config_;
};

} // namespace henyali::sync
