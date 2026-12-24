#include "henyali/sync/google_drive_appdata.hpp"

#include "henyali/crypto/primitives.hpp"

#include <nlohmann/json.hpp>

namespace henyali::sync {

namespace {

std::vector<uint8_t> build_multipart_body(const std::string& boundary,
                                          const nlohmann::json& metadata,
                                          std::span<const uint8_t> media) {
    const std::string meta_str = metadata.dump();
    std::string preamble;
    preamble += "--" + boundary + "\r\n";
    preamble += "Content-Type: application/json; charset=UTF-8\r\n\r\n";
    preamble += meta_str + "\r\n";
    preamble += "--" + boundary + "\r\n";
    preamble += "Content-Type: application/octet-stream\r\n\r\n";
    const std::string epilogue = "\r\n--" + boundary + "--\r\n";

    std::vector<uint8_t> body;
    body.reserve(preamble.size() + media.size() + epilogue.size());
    body.insert(body.end(), preamble.begin(), preamble.end());
    body.insert(body.end(), media.begin(), media.end());
    body.insert(body.end(), epilogue.begin(), epilogue.end());
    return body;
}

RemoteVaultMeta parse_meta_json(const nlohmann::json& j, const std::string& header_etag) {
    RemoteVaultMeta meta;
    meta.exists = true;
    meta.file_id = j.value("id", "");
    meta.name = j.value("name", "");
    meta.etag = !header_etag.empty() ? header_etag : j.value("etag", "");
    meta.head_revision_id = j.value("headRevisionId", "");
    meta.md5_checksum = j.value("md5Checksum", "");
    meta.modified_time = j.value("modifiedTime", "");
    if (j.contains("size")) {
        if (j.at("size").is_string()) {
            meta.size = std::stoull(j.at("size").get<std::string>());
        } else if (j.at("size").is_number_unsigned()) {
            meta.size = j.at("size").get<uint64_t>();
        }
    }
    return meta;
}

} // namespace

GoogleDriveAppDataClient::GoogleDriveAppDataClient(IHttpClient& http, GoogleDriveConfig config)
    : http_(http), config_(std::move(config)) {}

std::optional<RemoteVaultMeta> GoogleDriveAppDataClient::find_file_in_appdata(
    const std::string& access_token,
    const std::string& filename,
    std::string* out_error) {
    const std::string query = "name='" + filename + "' and trashed=false";
    const std::string url = config_.api_base_url + "/drive/v3/files?spaces=appDataFolder&q=" +
                            url_encode(query) +
                            "&fields=" + url_encode("files(id,name,md5Checksum,headRevisionId,modifiedTime,size)");
    HttpRequest req;
    req.method = "GET";
    req.url = url;
    req.headers["Authorization"] = "Bearer " + access_token;

    const HttpResponse resp = http_.send(req);
    if (!resp.ok()) {
        if (out_error != nullptr) {
            *out_error = resp.error.empty()
                             ? ("Drive list failed HTTP " + std::to_string(resp.status_code))
                             : resp.error;
        }
        return std::nullopt;
    }

    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        if (!j.contains("files") || !j.at("files").is_array() || j.at("files").empty()) {
            RemoteVaultMeta empty;
            empty.exists = false;
            return empty;
        }
        auto meta = parse_meta_json(j.at("files").at(0), "");

        // Fetch file metadata resource directly to obtain strong HTTP ETag header for If-Match locking
        HttpRequest meta_req;
        meta_req.method = "GET";
        meta_req.url = config_.api_base_url + "/drive/v3/files/" + url_encode(meta.file_id) +
                       "?fields=" + url_encode("id,name,md5Checksum,headRevisionId,modifiedTime,size");
        meta_req.headers["Authorization"] = "Bearer " + access_token;
        const HttpResponse meta_resp = http_.send(meta_req);
        if (meta_resp.ok()) {
            const auto hdr_etag = meta_resp.header("etag");
            const auto mj = nlohmann::json::parse(meta_resp.body_string(), nullptr, true);
            meta = parse_meta_json(mj, hdr_etag);
            if (meta.etag.empty()) {
                meta.etag = meta.head_revision_id;
            }
        }
        return meta;
    } catch (const std::exception& e) {
        if (out_error != nullptr) {
            *out_error = std::string("Drive list JSON parse error: ") + e.what();
        }
        return std::nullopt;
    }
}

std::optional<RemoteVaultMeta> GoogleDriveAppDataClient::get_remote_meta(
    const std::string& access_token,
    std::string* out_error) {
    return find_file_in_appdata(access_token, config_.vault_filename, out_error);
}

std::optional<RemoteVaultDownload> GoogleDriveAppDataClient::download_vault(
    const std::string& access_token,
    const std::string& file_id,
    std::string* out_error) {
    HttpRequest meta_req;
    meta_req.method = "GET";
    meta_req.url = config_.api_base_url + "/drive/v3/files/" + url_encode(file_id) +
                   "?fields=" + url_encode("id,name,md5Checksum,headRevisionId,modifiedTime,size");
    meta_req.headers["Authorization"] = "Bearer " + access_token;
    const HttpResponse meta_resp = http_.send(meta_req);
    if (!meta_resp.ok()) {
        if (out_error != nullptr) {
            *out_error = meta_resp.error.empty()
                             ? ("Drive meta failed HTTP " + std::to_string(meta_resp.status_code))
                             : meta_resp.error;
        }
        return std::nullopt;
    }

    HttpRequest media_req;
    media_req.method = "GET";
    media_req.url = config_.api_base_url + "/drive/v3/files/" + url_encode(file_id) + "?alt=media";
    media_req.headers["Authorization"] = "Bearer " + access_token;
    media_req.timeout_seconds = 60;
    const HttpResponse media_resp = http_.send(media_req);
    if (!media_resp.ok()) {
        if (out_error != nullptr) {
            *out_error = media_resp.error.empty()
                             ? ("Drive download failed HTTP " + std::to_string(media_resp.status_code))
                             : media_resp.error;
        }
        return std::nullopt;
    }

    try {
        const auto mj = nlohmann::json::parse(meta_resp.body_string(), nullptr, true);
        std::string etag = media_resp.header("etag");
        if (etag.empty()) {
            etag = meta_resp.header("etag");
        }
        RemoteVaultDownload dl;
        dl.meta = parse_meta_json(mj, etag);
        dl.bytes = media_resp.body;
        dl.meta.size = dl.bytes.size();
        return dl;
    } catch (const std::exception& e) {
        if (out_error != nullptr) {
            *out_error = std::string("Drive download parse error: ") + e.what();
        }
        return std::nullopt;
    }
}

RemoteUploadResult GoogleDriveAppDataClient::upload_multipart_create(const std::string& access_token,
                                                                     const std::string& filename,
                                                                     std::span<const uint8_t> bytes) {
    const std::string boundary = "henyali_" + crypto::hex_encode(crypto::random_bytes(8));
    const nlohmann::json metadata = {
        {"name", filename},
        {"parents", nlohmann::json::array({"appDataFolder"})},
        {"mimeType", "application/octet-stream"},
    };
    HttpRequest req;
    req.method = "POST";
    req.url = config_.api_base_url +
              "/upload/drive/v3/files?uploadType=multipart&fields=" +
              url_encode("id,name,md5Checksum,headRevisionId,modifiedTime,size");
    req.headers["Authorization"] = "Bearer " + access_token;
    req.headers["Content-Type"] = "multipart/related; boundary=" + boundary;
    req.body = build_multipart_body(boundary, metadata, bytes);
    req.timeout_seconds = 60;

    const HttpResponse resp = http_.send(req);
    RemoteUploadResult out;
    if (resp.status_code == 401) {
        out.status = UploadStatus::Unauthorized401;
        out.error = "Unauthorized (401)";
        return out;
    }
    if (!resp.ok()) {
        out.status = UploadStatus::Error;
        out.error = resp.error.empty()
                        ? ("Drive create failed HTTP " + std::to_string(resp.status_code) + ": " +
                           resp.body_string())
                        : resp.error;
        return out;
    }
    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        out.status = UploadStatus::Ok;
        out.meta = parse_meta_json(j, resp.header("etag"));
        if (out.meta.etag.empty()) {
            out.meta.etag = out.meta.head_revision_id;
        }
        return out;
    } catch (const std::exception& e) {
        out.status = UploadStatus::Error;
        out.error = e.what();
        return out;
    }
}

RemoteUploadResult GoogleDriveAppDataClient::upload_multipart_patch(const std::string& access_token,
                                                                    const std::string& file_id,
                                                                    const std::string& filename,
                                                                    std::span<const uint8_t> bytes,
                                                                    const std::string& if_match_etag) {
    const std::string boundary = "henyali_" + crypto::hex_encode(crypto::random_bytes(8));
    const nlohmann::json metadata = {
        {"name", filename},
        {"mimeType", "application/octet-stream"},
    };
    HttpRequest req;
    req.method = "PATCH";
    req.url = config_.api_base_url +
              "/upload/drive/v3/files/" + url_encode(file_id) +
              "?uploadType=multipart&fields=" +
              url_encode("id,name,md5Checksum,headRevisionId,modifiedTime,size");
    req.headers["Authorization"] = "Bearer " + access_token;
    req.headers["Content-Type"] = "multipart/related; boundary=" + boundary;
    if (!if_match_etag.empty()) {
        req.headers["If-Match"] = if_match_etag;
    }
    req.body = build_multipart_body(boundary, metadata, bytes);
    req.timeout_seconds = 60;

    const HttpResponse resp = http_.send(req);
    RemoteUploadResult out;
    if (resp.status_code == 412) {
        out.status = UploadStatus::PreconditionFailed412;
        out.error = "Conflict: remote vault changed (412 Precondition Failed)";
        return out;
    }
    if (resp.status_code == 401) {
        out.status = UploadStatus::Unauthorized401;
        out.error = "Unauthorized (401)";
        return out;
    }
    if (resp.status_code == 404) {
        out.status = UploadStatus::NotFound404;
        out.error = "Remote vault file not found (404)";
        return out;
    }
    if (!resp.ok()) {
        out.status = UploadStatus::Error;
        out.error = resp.error.empty()
                        ? ("Drive update failed HTTP " + std::to_string(resp.status_code) + ": " +
                           resp.body_string())
                        : resp.error;
        return out;
    }
    try {
        const auto j = nlohmann::json::parse(resp.body_string(), nullptr, true);
        out.status = UploadStatus::Ok;
        out.meta = parse_meta_json(j, resp.header("etag"));
        if (out.meta.etag.empty()) {
            out.meta.etag = out.meta.head_revision_id;
        }
        return out;
    } catch (const std::exception& e) {
        out.status = UploadStatus::Error;
        out.error = e.what();
        return out;
    }
}

RemoteUploadResult GoogleDriveAppDataClient::upload_new_vault(const std::string& access_token,
                                                              std::span<const uint8_t> bytes) {
    return upload_multipart_create(access_token, config_.vault_filename, bytes);
}

RemoteUploadResult GoogleDriveAppDataClient::update_vault_conditional(const std::string& access_token,
                                                                      const std::string& file_id,
                                                                      std::span<const uint8_t> bytes,
                                                                      const std::string& if_match_etag) {
    return upload_multipart_patch(access_token, file_id, config_.vault_filename, bytes, if_match_etag);
}

void GoogleDriveAppDataClient::rotate_backup_snapshot(const std::string& access_token,
                                                      std::span<const uint8_t> prev_bytes) {
    if (prev_bytes.empty()) {
        return;
    }
    const auto existing = find_file_in_appdata(access_token, config_.backup_filename);
    if (!existing || !existing->exists) {
        (void)upload_multipart_create(access_token, config_.backup_filename, prev_bytes);
    } else {
        (void)upload_multipart_patch(access_token, existing->file_id, config_.backup_filename, prev_bytes, "");
    }
}

} // namespace henyali::sync
