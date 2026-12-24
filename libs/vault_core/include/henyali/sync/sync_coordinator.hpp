#pragma once

#include "henyali/crypto/vault_envelope.hpp"
#include "henyali/merge/three_way_merge.hpp"
#include "henyali/model/vault_document.hpp"
#include "henyali/storage/atomic_file_store.hpp"
#include "henyali/sync/sync_backend.hpp"

#include <optional>
#include <string>
#include <vector>

namespace henyali::sync {

struct SyncState {
    std::string remote_file_id;
    std::string remote_etag;
    std::string remote_head_revision_id;
    uint64_t synced_revision = 0;
    std::string last_sync_at;
};

struct SyncOutcome {
    bool success = false;
    bool pushed = false;
    bool pulled = false;
    bool merged = false;
    std::vector<std::string> conflict_item_ids;
    model::VaultDocument document;
    crypto::VaultHeader header;
    SyncState state;
    std::string error;
};

/// Orchestrates atomic local persistence + Google Drive appDataFolder optimistic locking
/// + deterministic 3-way per-item merge on 412 Precondition Failed conflicts.
class SyncCoordinator {
public:
    SyncCoordinator(ISyncBackend& backend, storage::AtomicFileStore& store);

    /// Synchronize an unlocked vault with the remote backend.
    /// Automatically retries up to `max_retries` times on 412 Precondition Failed conflicts
    /// by downloading the remote vault, decrypting with `dek`, running 3-way merge, and re-sealing.
    [[nodiscard]] SyncOutcome sync_unlocked(const std::string& access_token,
                                            crypto::VaultHeader header,
                                            std::span<const uint8_t> dek,
                                            const std::optional<model::VaultDocument>& base_doc,
                                            const model::VaultDocument& local_doc,
                                            const SyncState& current_state,
                                            int max_retries = 3);

private:
    ISyncBackend& backend_;
    storage::AtomicFileStore& store_;
};

} // namespace henyali::sync
