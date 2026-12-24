#include "henyali/merge/three_way_merge.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <unordered_map>

namespace henyali::merge {

namespace {

bool is_later_folder(const model::VaultFolder& a, const model::VaultFolder& b) {
    if (a.updated_at != b.updated_at) {
        return a.updated_at > b.updated_at;
    }
    if (a.name != b.name) {
        return a.name > b.name;
    }
    return a.id > b.id;
}

bool is_later_item(const model::VaultItem& a, const model::VaultItem& b) {
    if (a.updated_at != b.updated_at) {
        return a.updated_at > b.updated_at;
    }
    if (a.device_id != b.device_id) {
        return a.device_id > b.device_id;
    }
    return a.rev > b.rev;
}

void break_folder_cycles(std::map<std::string, model::VaultFolder>& folder_map) {
    for (auto& [id, folder] : folder_map) {
        if (!folder.parent_id || folder.parent_id->empty()) {
            continue;
        }
        // Dangling parent reference => reparent to root
        if (folder_map.find(*folder.parent_id) == folder_map.end()) {
            folder.parent_id = std::nullopt;
            continue;
        }
        // Walk ancestors to detect cycles
        std::set<std::string> visited;
        visited.insert(id);
        std::optional<std::string> cur = folder.parent_id;
        bool has_cycle = false;
        while (cur && !cur->empty()) {
            if (visited.count(*cur) > 0) {
                has_cycle = true;
                break;
            }
            visited.insert(*cur);
            auto it = folder_map.find(*cur);
            if (it == folder_map.end()) {
                break;
            }
            cur = it->second.parent_id;
        }
        if (has_cycle) {
            folder.parent_id = std::nullopt;
        }
    }
}

std::string make_conflict_copy_id(const model::VaultItem& loser) {
    return loser.id + "-conflict-" + (loser.device_id.empty() ? "peer" : loser.device_id) + "-" +
           std::to_string(loser.rev);
}

model::VaultItem build_conflict_copy(const model::VaultItem& loser,
                                     const std::string& conflict_id,
                                     const std::string& primary_updated_at) {
    model::VaultItem copy = loser;
    copy.id = conflict_id;
    copy.title = loser.title + " (Conflict Copy)";
    copy.deleted_at = std::nullopt; // always keep conflict copy visible for review
    copy.updated_at = std::max(loser.updated_at, primary_updated_at);
    if (std::find(copy.tags.begin(), copy.tags.end(), "sync-conflict") == copy.tags.end()) {
        copy.tags.push_back("sync-conflict");
    }
    return copy;
}

} // namespace

MergeResult three_way_merge(const std::optional<model::VaultDocument>& base,
                            const model::VaultDocument& local,
                            const model::VaultDocument& remote) {
    MergeResult result;
    result.merged.schema_version = std::max(local.schema_version, remote.schema_version);
    result.merged.vault_id = !remote.vault_id.empty() ? remote.vault_id : local.vault_id;
    result.merged.revision = std::max(local.revision, remote.revision) + 1;
    result.merged.updated_at = (local.updated_at >= remote.updated_at) ? local.updated_at : remote.updated_at;
    result.merged.last_device_id =
        (local.updated_at >= remote.updated_at) ? local.last_device_id : remote.last_device_id;

    // 1. Merge Folders
    std::map<std::string, model::VaultFolder> base_folders;
    std::map<std::string, model::VaultFolder> local_folders;
    std::map<std::string, model::VaultFolder> remote_folders;
    std::set<std::string> all_folder_ids;

    if (base) {
        for (const auto& f : base->folders) {
            base_folders[f.id] = f;
        }
    }
    for (const auto& f : local.folders) {
        local_folders[f.id] = f;
        all_folder_ids.insert(f.id);
    }
    for (const auto& f : remote.folders) {
        remote_folders[f.id] = f;
        all_folder_ids.insert(f.id);
    }

    std::map<std::string, model::VaultFolder> merged_folders;
    for (const auto& id : all_folder_ids) {
        const auto lit = local_folders.find(id);
        const auto rit = remote_folders.find(id);
        const auto bit = base_folders.find(id);
        const bool has_l = lit != local_folders.end();
        const bool has_r = rit != remote_folders.end();
        const bool has_b = bit != base_folders.end();

        if (has_l && !has_r) {
            merged_folders[id] = lit->second;
            result.changed_from_remote = true;
        } else if (!has_l && has_r) {
            merged_folders[id] = rit->second;
        } else if (has_l && has_r) {
            const bool l_changed = !has_b || !model::folder_content_equal(lit->second, bit->second);
            const bool r_changed = !has_b || !model::folder_content_equal(rit->second, bit->second);
            if (model::folder_content_equal(lit->second, rit->second)) {
                merged_folders[id] = is_later_folder(lit->second, rit->second) ? lit->second : rit->second;
            } else if (l_changed && !r_changed) {
                merged_folders[id] = lit->second;
                result.changed_from_remote = true;
            } else if (!l_changed && r_changed) {
                merged_folders[id] = rit->second;
            } else {
                const bool take_local = is_later_folder(lit->second, rit->second);
                merged_folders[id] = take_local ? lit->second : rit->second;
                if (take_local) {
                    result.changed_from_remote = true;
                }
            }
        }
    }

    break_folder_cycles(merged_folders);
    for (auto& [id, folder] : merged_folders) {
        auto rit = remote_folders.find(id);
        if (rit == remote_folders.end() || !model::folder_content_equal(folder, rit->second)) {
            result.changed_from_remote = true;
        }
        result.merged.folders.push_back(std::move(folder));
    }

    // 2. Merge Items
    std::map<std::string, model::VaultItem> base_items;
    std::map<std::string, model::VaultItem> local_items;
    std::map<std::string, model::VaultItem> remote_items;
    std::set<std::string> all_item_ids;

    if (base) {
        for (const auto& i : base->items) {
            base_items[i.id] = i;
        }
    }
    for (const auto& i : local.items) {
        local_items[i.id] = i;
        all_item_ids.insert(i.id);
    }
    for (const auto& i : remote.items) {
        remote_items[i.id] = i;
        all_item_ids.insert(i.id);
    }

    std::map<std::string, model::VaultItem> merged_items;
    for (const auto& id : all_item_ids) {
        const auto lit = local_items.find(id);
        const auto rit = remote_items.find(id);
        const auto bit = base_items.find(id);
        const bool has_l = lit != local_items.end();
        const bool has_r = rit != remote_items.end();
        const bool has_b = bit != base_items.end();

        if (has_l && !has_r) {
            merged_items[id] = lit->second;
            result.changed_from_remote = true;
            continue;
        }
        if (!has_l && has_r) {
            merged_items[id] = rit->second;
            continue;
        }

        // Both present
        const auto& l = lit->second;
        const auto& r = rit->second;
        if (model::item_content_equal(l, r)) {
            merged_items[id] = is_later_item(l, r) ? l : r;
            continue;
        }

        const bool l_changed = !has_b || !model::item_content_equal(l, bit->second);
        const bool r_changed = !has_b || !model::item_content_equal(r, bit->second);

        if (l_changed && !r_changed) {
            merged_items[id] = l;
            result.changed_from_remote = true;
        } else if (!l_changed && r_changed) {
            merged_items[id] = r;
        } else {
            // True concurrent divergent edit => keep newer as primary AND preserve loser as conflict copy!
            const bool local_wins = is_later_item(l, r);
            const auto& primary = local_wins ? l : r;
            const auto& loser = local_wins ? r : l;

            merged_items[id] = primary;
            std::string conflict_id = make_conflict_copy_id(loser);
            // Guarantee no collision if conflict copy ID already exists
            if (merged_items.count(conflict_id) > 0 || all_item_ids.count(conflict_id) > 0) {
                conflict_id += "-dup";
            }
            model::VaultItem copy = build_conflict_copy(loser, conflict_id, primary.updated_at);
            result.conflict_item_ids.push_back(conflict_id);
            merged_items[conflict_id] = std::move(copy);
            result.changed_from_remote = true;
        }
    }

    // Reparent items whose folder_id points to a missing folder
    for (auto& [id, item] : merged_items) {
        if (item.folder_id && !item.folder_id->empty() &&
            merged_folders.find(*item.folder_id) == merged_folders.end()) {
            item.folder_id = std::nullopt;
            result.changed_from_remote = true;
        }
        result.merged.items.push_back(std::move(item));
    }

    // Sort conflict_item_ids for determinism
    std::sort(result.conflict_item_ids.begin(), result.conflict_item_ids.end());

    // Keep revision equal to max if nothing changed from remote
    if (!result.changed_from_remote) {
        result.merged.revision = remote.revision;
    }

    return result;
}

} // namespace henyali::merge
