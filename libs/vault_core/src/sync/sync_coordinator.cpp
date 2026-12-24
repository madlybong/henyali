#include "henyali/sync/sync_coordinator.hpp"

#include "henyali/crypto/primitives.hpp"

namespace henyali::sync {

namespace {

std::optional<std::pair<crypto::VaultHeader, model::VaultDocument>> decrypt_with_dek(
    std::span<const uint8_t> blob,
    std::span<const uint8_t> dek) {
    try {
        auto env = crypto::parse_envelope(blob);
        const auto salt = crypto::base64_decode(env.header.payload_salt_b64);
        const auto iv = crypto::base64_decode(env.header.payload_iv_b64);
        const auto payload_key = crypto::hkdf_sha256_derive(dek, salt, crypto::kPayloadInfo, crypto::kAes256KeyBytes);
        auto compressed = crypto::aes256_gcm_decrypt(payload_key.span(), iv, env.aad, env.ciphertext_tag);
        if (!compressed) {
            return std::nullopt;
        }
        crypto::SecureBytes plain = (env.header.compression == "gzip")
                                        ? crypto::gzip_decompress(compressed->span())
                                        : std::move(*compressed);
        auto doc = model::deserialize_document(plain.to_string());
        return std::make_pair(std::move(env.header), std::move(doc));
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

} // namespace

SyncCoordinator::SyncCoordinator(ISyncBackend& backend, storage::AtomicFileStore& store)
    : backend_(backend), store_(store) {}

SyncOutcome SyncCoordinator::sync_unlocked(const std::string& access_token,
                                           crypto::VaultHeader header,
                                           std::span<const uint8_t> dek,
                                           const std::optional<model::VaultDocument>& base_doc,
                                           const model::VaultDocument& local_doc,
                                           const SyncState& current_state,
                                           int max_retries) {
    SyncOutcome outcome;
    outcome.header = std::move(header);
    outcome.document = local_doc;
    outcome.state = current_state;

    std::string err;
    const auto remote_meta = backend_.get_remote_meta(access_token, &err);
    if (!remote_meta) {
        outcome.error = err.empty() ? "Failed to query remote vault metadata" : err;
        return outcome;
    }

    // First-time cloud upload (no vault exists in Drive appDataFolder yet)
    if (!remote_meta->exists) {
        outcome.header.revision = outcome.document.revision;
        const auto plain_str = model::serialize_document(outcome.document);
        const auto blob = crypto::seal_envelope(
            outcome.header,
            dek,
            {reinterpret_cast<const uint8_t*>(plain_str.data()), plain_str.size()});

        const auto up = backend_.upload_new_vault(access_token, blob);
        if (up.status != UploadStatus::Ok) {
            outcome.error = up.error;
            return outcome;
        }
        store_.write_atomic(blob);
        outcome.success = true;
        outcome.pushed = true;
        outcome.state.remote_file_id = up.meta.file_id;
        outcome.state.remote_etag = up.meta.etag;
        outcome.state.remote_head_revision_id = up.meta.head_revision_id;
        outcome.state.synced_revision = outcome.document.revision;
        outcome.state.last_sync_at = crypto::utc_now_iso8601();
        return outcome;
    }

    std::string active_file_id = remote_meta->file_id;
    std::string active_etag = remote_meta->etag;
    const bool remote_changed =
        outcome.state.remote_etag.empty() ||
        remote_meta->etag != outcome.state.remote_etag ||
        (!remote_meta->head_revision_id.empty() &&
         remote_meta->head_revision_id != outcome.state.remote_head_revision_id);
    const bool local_changed = outcome.document.revision > outcome.state.synced_revision;

    // Fast path: neither side changed
    if (!remote_changed && !local_changed) {
        outcome.success = true;
        outcome.state.remote_file_id = active_file_id;
        outcome.state.last_sync_at = crypto::utc_now_iso8601();
        return outcome;
    }

    std::vector<uint8_t> previous_remote_blob;

    for (int attempt = 0; attempt <= max_retries; ++attempt) {
        bool need_pull = remote_changed || attempt > 0;
        if (need_pull) {
            const auto dl = backend_.download_vault(access_token, active_file_id, &err);
            if (!dl) {
                outcome.error = err.empty() ? "Failed to download remote vault" : err;
                return outcome;
            }
            active_etag = dl->meta.etag;
            previous_remote_blob = dl->bytes;
            outcome.pulled = true;

            const auto decoded = decrypt_with_dek(dl->bytes, dek);
            if (!decoded) {
                outcome.error = "Remote vault could not be decrypted with current DEK (different vault or password/key mismatch)";
                return outcome;
            }
            const auto& [remote_header, remote_doc] = *decoded;

            // Merge base -> local vs remote
            const auto merge_res = merge::three_way_merge(base_doc, outcome.document, remote_doc);
            outcome.document = merge_res.merged;
            outcome.header = remote_header;
            outcome.merged = true;
            for (const auto& cid : merge_res.conflict_item_ids) {
                outcome.conflict_item_ids.push_back(cid);
            }

            if (!merge_res.changed_from_remote && !local_changed) {
                // Remote was strictly newer; persist locally without re-uploading
                store_.write_atomic(dl->bytes);
                outcome.success = true;
                outcome.state.remote_file_id = active_file_id;
                outcome.state.remote_etag = active_etag;
                outcome.state.remote_head_revision_id = dl->meta.head_revision_id;
                outcome.state.synced_revision = outcome.document.revision;
                outcome.state.last_sync_at = crypto::utc_now_iso8601();
                return outcome;
            }
        }

        // Seal and conditionally PATCH remote with If-Match
        outcome.header.revision = outcome.document.revision;
        const auto plain_str = model::serialize_document(outcome.document);
        const auto blob = crypto::seal_envelope(
            outcome.header,
            dek,
            {reinterpret_cast<const uint8_t*>(plain_str.data()), plain_str.size()});

        const auto up = backend_.update_vault_conditional(access_token, active_file_id, blob, active_etag);
        if (up.status == UploadStatus::Ok) {
            if (!previous_remote_blob.empty()) {
                backend_.rotate_backup_snapshot(access_token, previous_remote_blob);
            }
            store_.write_atomic(blob);
            outcome.success = true;
            outcome.pushed = true;
            outcome.state.remote_file_id = up.meta.file_id.empty() ? active_file_id : up.meta.file_id;
            outcome.state.remote_etag = up.meta.etag;
            outcome.state.remote_head_revision_id = up.meta.head_revision_id;
            outcome.state.synced_revision = outcome.document.revision;
            outcome.state.last_sync_at = crypto::utc_now_iso8601();
            return outcome;
        }
        if (up.status == UploadStatus::PreconditionFailed412) {
            // Concurrent update landed between GET and PATCH -> loop to re-download & 3-way merge
            continue;
        }
        outcome.error = up.error;
        return outcome;
    }

    outcome.error = "Sync failed after maximum optimistic-locking conflict retries";
    return outcome;
}

} // namespace henyali::sync
