#pragma once

#include "henyali/model/vault_document.hpp"

#include <optional>
#include <string>
#include <vector>

namespace henyali::merge {

struct MergeResult {
    model::VaultDocument merged;
    std::vector<std::string> conflict_item_ids; // IDs of newly created conflict-copy items
    bool changed_from_remote = false;
};

/// Deterministic 3-way per-item & per-folder merge.
/// Rules (identical between C++ and TypeScript mirrors):
/// 1. Folders merged by ID; concurrent divergent edits choose newer updated_at (tie-break: lexicographical name/id);
///    after merging, any parent_id cycle or dangling parent_id is safely reparented to root (null).
/// 2. Items merged by ID:
///    - Present only in local or remote (not base): kept.
///    - Modified on only one side relative to base: winning change kept.
///    - Identical semantic content on both sides: deduplicated cleanly.
///    - Divergent concurrent edits (both changed since base, or both added with same ID & different content):
///      newer (updated_at, device_id) becomes primary; the losing version is preserved as a sibling item
///      with deterministic ID "<id>-conflict-<device_id>-<rev>", tagged "sync-conflict",
///      and titled "<Title> (Conflict Copy)". ZERO silent data loss.
/// 3. Output folders and items are sorted deterministically by ID.
[[nodiscard]] MergeResult three_way_merge(const std::optional<model::VaultDocument>& base,
                                          const model::VaultDocument& local,
                                          const model::VaultDocument& remote);

} // namespace henyali::merge
