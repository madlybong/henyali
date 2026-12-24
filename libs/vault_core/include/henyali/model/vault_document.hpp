#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace henyali::model {

constexpr uint32_t kVaultSchemaVersion = 1;
constexpr size_t kMaxItemHistoryEntries = 10;

struct KvField {
    std::string id;
    std::string key;
    std::string value;
    bool sensitive = true;
    std::string note;

    bool operator==(const KvField& other) const = default;
};

struct ChecklistItem {
    std::string id;
    std::string text;
    bool checked = false;

    bool operator==(const ChecklistItem& other) const = default;
};

struct PageBlock {
    std::string id;
    std::string kind = "text"; // "text" | "heading" | "checklist" | "secret" | "kv_table" | "code" | "divider"
    int level = 2;             // heading level (1-3)
    std::string text;          // text / heading / code content
    std::string label;         // secret / kv_table title
    std::string value;         // secret value
    bool masked = true;        // secret masking toggle
    std::string field_kind = "secret"; // "password" | "secret" | "url" | "email" | "username" | "text"
    std::string note;          // optional helper note for secret block
    std::string language = "plain"; // code block syntax hint
    std::vector<ChecklistItem> checklist_items;
    std::vector<KvField> kv_rows;

    bool operator==(const PageBlock& other) const = default;
};

struct ItemHistoryEntry {
    uint64_t rev = 1;
    std::string updated_at;
    std::string device_id;
    std::string title;
    std::string icon = "file";
    std::string summary;
    std::vector<KvField> kv_fields;
    std::string note_content;
    std::string note_format;
    std::string note_language;
    std::vector<PageBlock> blocks;

    bool operator==(const ItemHistoryEntry& other) const = default;
};

struct VaultFolder {
    std::string id;
    std::optional<std::string> parent_id; // nullopt => root folder
    std::string name;
    std::string icon = "folder";
    int sort_order = 0;
    std::string updated_at;
    std::optional<std::string> deleted_at; // tombstone (RFC 3339 UTC)

    bool operator==(const VaultFolder& other) const = default;
};

struct VaultItem {
    std::string id;
    std::string type = "kv_set"; // "kv_set" | "note" (freeform Notion-style pages use "note" + blocks[])
    std::string title;
    std::string icon = "file";
    std::optional<std::string> folder_id;
    std::vector<std::string> tags;
    bool favorite = false;
    std::string created_at;
    std::string updated_at;
    uint64_t rev = 1;
    std::string device_id;
    std::optional<std::string> deleted_at; // tombstone (RFC 3339 UTC)

    std::string summary;
    std::vector<KvField> kv_fields;
    std::string note_content;
    std::string note_format = "markdown"; // "markdown" | "plain" | "code"
    std::string note_language = "markdown";
    std::vector<PageBlock> blocks;
    std::vector<ItemHistoryEntry> history;

    bool operator==(const VaultItem& other) const = default;
};

struct VaultDocument {
    uint32_t schema_version = kVaultSchemaVersion;
    std::string vault_id;
    uint64_t revision = 1;
    std::string updated_at;
    std::string last_device_id;
    std::vector<VaultFolder> folders;
    std::vector<VaultItem> items;

    bool operator==(const VaultDocument& other) const = default;
};

void to_json(nlohmann::json& j, const KvField& f);
void from_json(const nlohmann::json& j, KvField& f);
void to_json(nlohmann::json& j, const ChecklistItem& c);
void from_json(const nlohmann::json& j, ChecklistItem& c);
void to_json(nlohmann::json& j, const PageBlock& b);
void from_json(const nlohmann::json& j, PageBlock& b);
void to_json(nlohmann::json& j, const ItemHistoryEntry& h);
void from_json(const nlohmann::json& j, ItemHistoryEntry& h);
void to_json(nlohmann::json& j, const VaultFolder& f);
void from_json(const nlohmann::json& j, VaultFolder& f);
void to_json(nlohmann::json& j, const VaultItem& item);
void from_json(const nlohmann::json& j, VaultItem& item);
void to_json(nlohmann::json& j, const VaultDocument& doc);
void from_json(const nlohmann::json& j, VaultDocument& doc);

/// Create an empty initialized VaultDocument.
[[nodiscard]] VaultDocument create_empty_document(std::string_view vault_id,
                                                  std::string_view device_id);

/// Compare two items' semantic content (excluding metadata timestamps/rev/device_id/history).
[[nodiscard]] bool item_content_equal(const VaultItem& a, const VaultItem& b);

/// Compare two folders' semantic content (excluding updated_at).
[[nodiscard]] bool folder_content_equal(const VaultFolder& a, const VaultFolder& b);

/// Append a snapshot of the item's current state to its history, capping at kMaxItemHistoryEntries.
void push_item_history(VaultItem& item);

/// Parse .env text into ordered KvField entries (supports quotes, comments, export prefix).
[[nodiscard]] std::vector<KvField> parse_dotenv(std::string_view text);

/// Export KvField entries as safe .env format.
[[nodiscard]] std::string export_dotenv(const std::vector<KvField>& fields);

/// Case-insensitive in-memory search across titles, folder paths, tags, summary, KV keys/values, note content, and blocks.
[[nodiscard]] std::vector<std::string> search_items(const VaultDocument& doc,
                                                    std::string_view query,
                                                    bool include_values = false,
                                                    bool include_deleted = false);

/// Garbage-collect soft-deleted tombstones older than `retention_days` days relative to `now_iso8601`.
void gc_tombstones(VaultDocument& doc, std::string_view now_iso8601, int retention_days = 30);

/// Serialize/deserialize canonical UTF-8 JSON bytes.
[[nodiscard]] std::string serialize_document(const VaultDocument& doc);
[[nodiscard]] VaultDocument deserialize_document(std::string_view json_utf8);

} // namespace henyali::model
