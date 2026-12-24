#include <catch2/catch_test_macros.hpp>

#include "henyali/merge/three_way_merge.hpp"
#include "henyali/model/vault_document.hpp"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

using namespace henyali::model;
using namespace henyali::merge;

TEST_CASE("Dotenv parse/export and search", "[model]") {
    const std::string env_text =
        "# Comment line\n"
        "export DB_HOST=localhost\n"
        "DB_PASS=\"p@ss word\\nwith line\"\n"
        "API_KEY='raw$value'\n";
    const auto fields = parse_dotenv(env_text);
    REQUIRE(fields.size() == 3);
    REQUIRE(fields[0].key == "DB_HOST");
    REQUIRE(fields[0].value == "localhost");
    REQUIRE(fields[1].key == "DB_PASS");
    REQUIRE(fields[1].value == "p@ss word\nwith line");
    REQUIRE(fields[2].key == "API_KEY");
    REQUIRE(fields[2].value == "raw$value");

    const std::string exported = export_dotenv(fields);
    const auto reparsed = parse_dotenv(exported);
    REQUIRE(reparsed.size() == 3);
    REQUIRE(reparsed[1].value == "p@ss word\nwith line");
    REQUIRE(reparsed[2].value == "raw$value");

    VaultDocument doc = create_empty_document("v1", "dev-a");
    VaultFolder f;
    f.id = "f-prod";
    f.name = "Production";
    doc.folders.push_back(f);

    VaultItem item;
    item.id = "i-1";
    item.title = "Postgres Primary";
    item.folder_id = "f-prod";
    item.tags = {"database", "critical"};
    item.kv_fields = fields;
    doc.items.push_back(item);

    REQUIRE(search_items(doc, "production").size() == 1);
    REQUIRE(search_items(doc, "critical").size() == 1);
    REQUIRE(search_items(doc, "db_host").size() == 1);
    REQUIRE(search_items(doc, "raw$value", false).empty());
    REQUIRE(search_items(doc, "raw$value", true).size() == 1);
}

TEST_CASE("Three-way merge handles disjoint edits, concurrent conflict copies, and folder cycles", "[merge]") {
    VaultDocument base = create_empty_document("vault-1", "dev-a");
    base.revision = 1;
    VaultFolder fa{.id = "fa", .parent_id = std::nullopt, .name = "A", .updated_at = "2026-01-01T00:00:00.000Z"};
    VaultFolder fb{.id = "fb", .parent_id = std::nullopt, .name = "B", .updated_at = "2026-01-01T00:00:00.000Z"};
    base.folders = {fa, fb};

    VaultItem i1;
    i1.id = "item-1";
    i1.type = "note";
    i1.title = "Shared Note";
    i1.note_content = "v1";
    i1.updated_at = "2026-01-01T00:00:00.000Z";
    i1.rev = 1;
    i1.device_id = "dev-a";
    base.items = {i1};

    VaultDocument local = base;
    VaultDocument remote = base;

    // Local edits item-1, adds item-local, moves folder A under B
    local.revision = 2;
    local.items[0].note_content = "local-edit";
    local.items[0].updated_at = "2026-01-02T10:00:00.000Z";
    local.items[0].rev = 2;
    local.items[0].device_id = "win-1";
    local.folders[0].parent_id = "fb";
    local.folders[0].updated_at = "2026-01-02T10:00:00.000Z";

    VaultItem local_only;
    local_only.id = "item-local";
    local_only.type = "note";
    local_only.title = "Local Only";
    local_only.note_content = "only on win";
    local.items.push_back(local_only);

    // Remote concurrently edits item-1, adds item-remote, moves folder B under A (CYCLE!)
    remote.revision = 2;
    remote.items[0].note_content = "remote-edit";
    remote.items[0].updated_at = "2026-01-02T11:00:00.000Z";
    remote.items[0].rev = 2;
    remote.items[0].device_id = "web-1";
    remote.folders[1].parent_id = "fa";
    remote.folders[1].updated_at = "2026-01-02T11:00:00.000Z";

    VaultItem remote_only;
    remote_only.id = "item-remote";
    remote_only.type = "note";
    remote_only.title = "Remote Only";
    remote_only.note_content = "only on web";
    remote.items.push_back(remote_only);

    const auto res = three_way_merge(base, local, remote);
    REQUIRE(res.changed_from_remote);
    REQUIRE(res.conflict_item_ids.size() == 1);
    REQUIRE(res.merged.items.size() == 4); // item-1, conflict copy, item-local, item-remote

    // Verify folder cycle was broken safely
    const auto& ma = res.merged.folders[0];
    const auto& mb = res.merged.folders[1];
    const bool still_cycle = (ma.parent_id == "fb" && mb.parent_id == "fa");
    REQUIRE_FALSE(still_cycle);

    // Verify primary item-1 has newer remote edit AND conflict copy preserves local edit
    bool found_primary = false;
    bool found_conflict = false;
    for (const auto& it : res.merged.items) {
        if (it.id == "item-1") {
            REQUIRE(it.note_content == "remote-edit");
            found_primary = true;
        } else if (it.id == res.conflict_item_ids[0]) {
            REQUIRE(it.note_content == "local-edit");
            REQUIRE(it.title == "Shared Note (Conflict Copy)");
            REQUIRE(std::find(it.tags.begin(), it.tags.end(), "sync-conflict") != it.tags.end());
            found_conflict = true;
        }
    }
    REQUIRE(found_primary);
    REQUIRE(found_conflict);
}

TEST_CASE("Shared merge golden vectors", "[merge][vectors]") {
    const std::filesystem::path vec_path = std::filesystem::path(HENYALI_VECTORS_DIR) / "merge_vectors.json";
    if (!std::filesystem::exists(vec_path)) {
        WARN("Merge vectors not yet generated; skipping: " << vec_path.string());
        return;
    }
    std::ifstream ifs(vec_path);
    const auto j = nlohmann::json::parse(ifs);
    for (const auto& c : j.at("cases")) {
        std::optional<VaultDocument> base;
        if (!c.at("base").is_null()) {
            base = c.at("base").get<VaultDocument>();
        }
        const auto local = c.at("local").get<VaultDocument>();
        const auto remote = c.at("remote").get<VaultDocument>();
        const auto res = three_way_merge(base, local, remote);

        REQUIRE(res.conflict_item_ids == c.at("expected_conflict_ids").get<std::vector<std::string>>());
        REQUIRE(res.merged.items.size() == c.at("expected_item_count").get<size_t>());
        REQUIRE(res.merged.folders.size() == c.at("expected_folder_count").get<size_t>());
    }
}

TEST_CASE("Three-way merge detects concurrent Notion block edits", "[merge][blocks]") {
    VaultDocument base = create_empty_document("v-blocks", "win");
    VaultItem page;
    page.id = "p-1";
    page.type = "note";
    page.title = "Team Credentials";
    page.icon = "key";
    page.updated_at = "2026-12-01T00:00:00.000Z";
    page.device_id = "win";
    page.blocks.push_back(PageBlock{.id = "b1", .kind = "secret", .label = "Portal", .value = "v1"});
    base.items.push_back(page);

    VaultDocument local = base;
    local.items[0].blocks[0].value = "win-updated";
    local.items[0].updated_at = "2026-12-02T10:00:00.000Z";
    local.items[0].device_id = "win";
    local.items[0].rev = 2;

    VaultDocument remote = base;
    remote.items[0].blocks[0].value = "web-updated";
    remote.items[0].updated_at = "2026-12-02T11:00:00.000Z";
    remote.items[0].device_id = "web";
    remote.items[0].rev = 2;

    const auto res = three_way_merge(base, local, remote);
    REQUIRE(res.conflict_item_ids.size() == 1);
    REQUIRE(res.merged.items.size() == 2);
}
