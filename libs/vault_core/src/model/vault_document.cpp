#include "henyali/model/vault_document.hpp"

#include "henyali/crypto/primitives.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <unordered_map>

namespace henyali::model {

namespace {

std::string to_lower(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

std::string trim(std::string_view sv) {
    size_t start = 0;
    while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start]))) {
        ++start;
    }
    size_t end = sv.size();
    while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1]))) {
        --end;
    }
    return std::string(sv.substr(start, end - start));
}

std::string build_folder_path(
    const std::optional<std::string>& folder_id,
    const std::unordered_map<std::string, const VaultFolder*>& folder_map) {
    if (!folder_id || folder_id->empty()) {
        return {};
    }
    std::vector<std::string> parts;
    std::string cur = *folder_id;
    size_t guard = 0;
    while (!cur.empty() && guard < 64) {
        ++guard;
        auto it = folder_map.find(cur);
        if (it == folder_map.end()) {
            break;
        }
        parts.push_back(it->second->name);
        if (!it->second->parent_id || it->second->parent_id->empty()) {
            break;
        }
        cur = *it->second->parent_id;
    }
    std::reverse(parts.begin(), parts.end());
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            out += " / ";
        }
        out += parts[i];
    }
    return out;
}

std::optional<std::string> read_nullable_string(const nlohmann::json& j, const char* key) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) {
        return std::nullopt;
    }
    return it->get<std::string>();
}

} // namespace

void to_json(nlohmann::json& j, const KvField& f) {
    j = nlohmann::json{
        {"id", f.id},
        {"key", f.key},
        {"value", f.value},
        {"sensitive", f.sensitive},
        {"note", f.note},
    };
}

void from_json(const nlohmann::json& j, KvField& f) {
    f.id = j.value("id", "");
    f.key = j.value("key", "");
    f.value = j.value("value", "");
    f.sensitive = j.value("sensitive", true);
    f.note = j.value("note", "");
}

void to_json(nlohmann::json& j, const ChecklistItem& c) {
    j = nlohmann::json{
        {"id", c.id},
        {"text", c.text},
        {"checked", c.checked},
    };
}

void from_json(const nlohmann::json& j, ChecklistItem& c) {
    c.id = j.value("id", "");
    c.text = j.value("text", "");
    c.checked = j.value("checked", false);
}

void to_json(nlohmann::json& j, const PageBlock& b) {
    j = nlohmann::json{
        {"id", b.id},
        {"kind", b.kind},
        {"level", b.level},
        {"text", b.text},
        {"label", b.label},
        {"value", b.value},
        {"masked", b.masked},
        {"field_kind", b.field_kind},
        {"note", b.note},
        {"language", b.language},
        {"checklist_items", b.checklist_items},
        {"kv_rows", b.kv_rows},
    };
}

void from_json(const nlohmann::json& j, PageBlock& b) {
    b.id = j.value("id", "");
    b.kind = j.value("kind", "text");
    b.level = j.value("level", 2);
    b.text = j.value("text", "");
    b.label = j.value("label", "");
    b.value = j.value("value", "");
    b.masked = j.value("masked", true);
    b.field_kind = j.value("field_kind", "secret");
    b.note = j.value("note", "");
    b.language = j.value("language", "plain");
    if (j.contains("checklist_items")) {
        b.checklist_items = j.at("checklist_items").get<std::vector<ChecklistItem>>();
    }
    if (j.contains("kv_rows")) {
        b.kv_rows = j.at("kv_rows").get<std::vector<KvField>>();
    }
}

void to_json(nlohmann::json& j, const ItemHistoryEntry& h) {
    j = nlohmann::json{
        {"rev", h.rev},
        {"updated_at", h.updated_at},
        {"device_id", h.device_id},
        {"title", h.title},
        {"icon", h.icon},
        {"summary", h.summary},
        {"kv_fields", h.kv_fields},
        {"note_content", h.note_content},
        {"note_format", h.note_format},
        {"note_language", h.note_language},
        {"blocks", h.blocks},
    };
}

void from_json(const nlohmann::json& j, ItemHistoryEntry& h) {
    h.rev = j.value("rev", uint64_t{1});
    h.updated_at = j.value("updated_at", "");
    h.device_id = j.value("device_id", "");
    h.title = j.value("title", "");
    h.icon = j.value("icon", "file");
    h.summary = j.value("summary", "");
    if (j.contains("kv_fields")) {
        h.kv_fields = j.at("kv_fields").get<std::vector<KvField>>();
    }
    h.note_content = j.value("note_content", "");
    h.note_format = j.value("note_format", "markdown");
    h.note_language = j.value("note_language", "markdown");
    if (j.contains("blocks")) {
        h.blocks = j.at("blocks").get<std::vector<PageBlock>>();
    }
}

void to_json(nlohmann::json& j, const VaultFolder& f) {
    j = nlohmann::json{
        {"id", f.id},
        {"parent_id", f.parent_id ? nlohmann::json(*f.parent_id) : nlohmann::json(nullptr)},
        {"name", f.name},
        {"icon", f.icon},
        {"sort_order", f.sort_order},
        {"updated_at", f.updated_at},
        {"deleted_at", f.deleted_at ? nlohmann::json(*f.deleted_at) : nlohmann::json(nullptr)},
    };
}

void from_json(const nlohmann::json& j, VaultFolder& f) {
    f.id = j.at("id").get<std::string>();
    f.parent_id = read_nullable_string(j, "parent_id");
    f.name = j.value("name", "");
    f.icon = j.value("icon", "folder");
    f.sort_order = j.value("sort_order", 0);
    f.updated_at = j.value("updated_at", "");
    f.deleted_at = read_nullable_string(j, "deleted_at");
}

void to_json(nlohmann::json& j, const VaultItem& item) {
    j = nlohmann::json{
        {"id", item.id},
        {"type", item.type},
        {"title", item.title},
        {"icon", item.icon},
        {"folder_id", item.folder_id ? nlohmann::json(*item.folder_id) : nlohmann::json(nullptr)},
        {"tags", item.tags},
        {"favorite", item.favorite},
        {"created_at", item.created_at},
        {"updated_at", item.updated_at},
        {"rev", item.rev},
        {"device_id", item.device_id},
        {"deleted_at", item.deleted_at ? nlohmann::json(*item.deleted_at) : nlohmann::json(nullptr)},
        {"summary", item.summary},
        {"kv_fields", item.kv_fields},
        {"note_content", item.note_content},
        {"note_format", item.note_format},
        {"note_language", item.note_language},
        {"blocks", item.blocks},
        {"history", item.history},
    };
}

void from_json(const nlohmann::json& j, VaultItem& item) {
    item.id = j.at("id").get<std::string>();
    item.type = j.value("type", "kv_set");
    item.title = j.value("title", "");
    item.icon = j.value("icon", "file");
    item.folder_id = read_nullable_string(j, "folder_id");
    if (j.contains("tags")) {
        item.tags = j.at("tags").get<std::vector<std::string>>();
    }
    item.favorite = j.value("favorite", false);
    item.created_at = j.value("created_at", "");
    item.updated_at = j.value("updated_at", "");
    item.rev = j.value("rev", uint64_t{1});
    item.device_id = j.value("device_id", "");
    item.deleted_at = read_nullable_string(j, "deleted_at");
    item.summary = j.value("summary", "");
    if (j.contains("kv_fields")) {
        item.kv_fields = j.at("kv_fields").get<std::vector<KvField>>();
    }
    item.note_content = j.value("note_content", "");
    item.note_format = j.value("note_format", "markdown");
    item.note_language = j.value("note_language", "markdown");
    if (j.contains("blocks")) {
        item.blocks = j.at("blocks").get<std::vector<PageBlock>>();
    }
    if (j.contains("history")) {
        item.history = j.at("history").get<std::vector<ItemHistoryEntry>>();
    }
}

void to_json(nlohmann::json& j, const VaultDocument& doc) {
    j = nlohmann::json{
        {"schema_version", doc.schema_version},
        {"vault_id", doc.vault_id},
        {"revision", doc.revision},
        {"updated_at", doc.updated_at},
        {"last_device_id", doc.last_device_id},
        {"folders", doc.folders},
        {"items", doc.items},
    };
}

void from_json(const nlohmann::json& j, VaultDocument& doc) {
    doc.schema_version = j.value("schema_version", kVaultSchemaVersion);
    doc.vault_id = j.at("vault_id").get<std::string>();
    doc.revision = j.value("revision", uint64_t{1});
    doc.updated_at = j.value("updated_at", "");
    doc.last_device_id = j.value("last_device_id", "");
    if (j.contains("folders")) {
        doc.folders = j.at("folders").get<std::vector<VaultFolder>>();
    }
    if (j.contains("items")) {
        doc.items = j.at("items").get<std::vector<VaultItem>>();
    }
}

VaultDocument create_empty_document(std::string_view vault_id, std::string_view device_id) {
    VaultDocument doc;
    doc.schema_version = kVaultSchemaVersion;
    doc.vault_id = std::string(vault_id);
    doc.revision = 1;
    doc.updated_at = crypto::utc_now_iso8601();
    doc.last_device_id = std::string(device_id);
    return doc;
}

bool item_content_equal(const VaultItem& a, const VaultItem& b) {
    return a.type == b.type &&
           a.title == b.title &&
           a.icon == b.icon &&
           a.folder_id == b.folder_id &&
           a.tags == b.tags &&
           a.favorite == b.favorite &&
           a.deleted_at == b.deleted_at &&
           a.summary == b.summary &&
           a.kv_fields == b.kv_fields &&
           a.note_content == b.note_content &&
           a.note_format == b.note_format &&
           a.note_language == b.note_language &&
           a.blocks == b.blocks;
}

bool folder_content_equal(const VaultFolder& a, const VaultFolder& b) {
    return a.parent_id == b.parent_id &&
           a.name == b.name &&
           a.icon == b.icon &&
           a.sort_order == b.sort_order &&
           a.deleted_at == b.deleted_at;
}

void push_item_history(VaultItem& item) {
    ItemHistoryEntry entry;
    entry.rev = item.rev;
    entry.updated_at = item.updated_at;
    entry.device_id = item.device_id;
    entry.title = item.title;
    entry.icon = item.icon;
    entry.summary = item.summary;
    entry.kv_fields = item.kv_fields;
    entry.note_content = item.note_content;
    entry.note_format = item.note_format;
    entry.note_language = item.note_language;
    entry.blocks = item.blocks;
    item.history.insert(item.history.begin(), std::move(entry));
    if (item.history.size() > kMaxItemHistoryEntries) {
        item.history.resize(kMaxItemHistoryEntries);
    }
}

std::vector<KvField> parse_dotenv(std::string_view text) {
    std::vector<KvField> fields;
    std::istringstream iss{std::string(text)};
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed.front() == '#') {
            continue;
        }
        if (trimmed.rfind("export ", 0) == 0) {
            trimmed = trim(trimmed.substr(7));
        }
        const auto eq = trimmed.find('=');
        if (eq == std::string::npos || eq == 0) {
            continue;
        }
        std::string key = trim(trimmed.substr(0, eq));
        std::string val = trim(trimmed.substr(eq + 1));
        if (val.size() >= 2 &&
            ((val.front() == '"' && val.back() == '"') ||
             (val.front() == '\'' && val.back() == '\''))) {
            const char quote = val.front();
            val = val.substr(1, val.size() - 2);
            if (quote == '"') {
                std::string unescaped;
                unescaped.reserve(val.size());
                for (size_t i = 0; i < val.size(); ++i) {
                    if (val[i] == '\\' && i + 1 < val.size()) {
                        const char nxt = val[i + 1];
                        if (nxt == 'n') {
                            unescaped.push_back('\n');
                            ++i;
                            continue;
                        }
                        if (nxt == 'r') {
                            unescaped.push_back('\r');
                            ++i;
                            continue;
                        }
                        if (nxt == 't') {
                            unescaped.push_back('\t');
                            ++i;
                            continue;
                        }
                        if (nxt == '"' || nxt == '\\') {
                            unescaped.push_back(nxt);
                            ++i;
                            continue;
                        }
                    }
                    unescaped.push_back(val[i]);
                }
                val = std::move(unescaped);
            }
        }
        KvField f;
        f.id = crypto::generate_uuid_v4();
        f.key = std::move(key);
        f.value = std::move(val);
        f.sensitive = true;
        fields.push_back(std::move(f));
    }
    return fields;
}

std::string export_dotenv(const std::vector<KvField>& fields) {
    std::string out;
    for (const auto& f : fields) {
        if (f.key.empty()) {
            continue;
        }
        const bool needs_quote = f.value.find_first_of(" \t\r\n#\"'=$\\") != std::string::npos;
        out += f.key;
        out.push_back('=');
        if (needs_quote) {
            out.push_back('"');
            for (char c : f.value) {
                if (c == '\\') {
                    out += "\\\\";
                } else if (c == '"') {
                    out += "\\\"";
                } else if (c == '\n') {
                    out += "\\n";
                } else if (c == '\r') {
                    out += "\\r";
                } else {
                    out.push_back(c);
                }
            }
            out.push_back('"');
        } else {
            out += f.value;
        }
        out.push_back('\n');
    }
    return out;
}

std::vector<std::string> search_items(const VaultDocument& doc,
                                      std::string_view query,
                                      bool include_values,
                                      bool include_deleted) {
    const std::string q = to_lower(trim(query));
    std::unordered_map<std::string, const VaultFolder*> folder_map;
    folder_map.reserve(doc.folders.size());
    for (const auto& f : doc.folders) {
        folder_map[f.id] = &f;
    }

    std::vector<std::string> matches;
    for (const auto& item : doc.items) {
        if (!include_deleted && item.deleted_at.has_value()) {
            continue;
        }
        if (q.empty()) {
            matches.push_back(item.id);
            continue;
        }
        bool hit = to_lower(item.title).find(q) != std::string::npos ||
                   to_lower(item.summary).find(q) != std::string::npos ||
                   to_lower(build_folder_path(item.folder_id, folder_map)).find(q) != std::string::npos ||
                   to_lower(item.note_content).find(q) != std::string::npos;
        if (!hit) {
            for (const auto& tag : item.tags) {
                if (to_lower(tag).find(q) != std::string::npos) {
                    hit = true;
                    break;
                }
            }
        }
        if (!hit) {
            for (const auto& kv : item.kv_fields) {
                if (to_lower(kv.key).find(q) != std::string::npos ||
                    to_lower(kv.note).find(q) != std::string::npos ||
                    (include_values && to_lower(kv.value).find(q) != std::string::npos)) {
                    hit = true;
                    break;
                }
            }
        }
        if (!hit) {
            for (const auto& b : item.blocks) {
                if (to_lower(b.text).find(q) != std::string::npos ||
                    to_lower(b.label).find(q) != std::string::npos ||
                    to_lower(b.note).find(q) != std::string::npos ||
                    (include_values && to_lower(b.value).find(q) != std::string::npos)) {
                    hit = true;
                    break;
                }
                for (const auto& ci : b.checklist_items) {
                    if (to_lower(ci.text).find(q) != std::string::npos) {
                        hit = true;
                        break;
                    }
                }
                if (hit) break;
                for (const auto& row : b.kv_rows) {
                    if (to_lower(row.key).find(q) != std::string::npos ||
                        to_lower(row.note).find(q) != std::string::npos ||
                        (include_values && to_lower(row.value).find(q) != std::string::npos)) {
                        hit = true;
                        break;
                    }
                }
                if (hit) break;
            }
        }
        if (hit) {
            matches.push_back(item.id);
        }
    }
    return matches;
}

void gc_tombstones(VaultDocument& doc, std::string_view now_iso8601, int retention_days) {
    if (now_iso8601.size() < 10 || retention_days < 0) {
        return;
    }
    // Lexicographical YYYY-MM-DD comparison helper via days-since-epoch
    auto parse_date_days = [](std::string_view iso) -> std::optional<int64_t> {
        if (iso.size() < 10) {
            return std::nullopt;
        }
        try {
            const int y = std::stoi(std::string(iso.substr(0, 4)));
            const int m = std::stoi(std::string(iso.substr(5, 2)));
            const int d = std::stoi(std::string(iso.substr(8, 2)));
            // Howard Hinnant civil-from-days inverse
            const int y2 = y - (m <= 2 ? 1 : 0);
            const int era = (y2 >= 0 ? y2 : y2 - 399) / 400;
            const unsigned yoe = static_cast<unsigned>(y2 - era * 400);
            const unsigned doy = (153U * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2U) / 5U +
                                 static_cast<unsigned>(d) - 1U;
            const unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
            return static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(doe) - 719468;
        } catch (...) {
            return std::nullopt;
        }
    };

    const auto now_days = parse_date_days(now_iso8601);
    if (!now_days) {
        return;
    }
    const auto is_expired = [&](const std::optional<std::string>& del) {
        if (!del) {
            return false;
        }
        const auto d = parse_date_days(*del);
        return d.has_value() && (*now_days - *d) > retention_days;
    };

    doc.items.erase(
        std::remove_if(doc.items.begin(), doc.items.end(), [&](const VaultItem& i) {
            return is_expired(i.deleted_at);
        }),
        doc.items.end());
    doc.folders.erase(
        std::remove_if(doc.folders.begin(), doc.folders.end(), [&](const VaultFolder& f) {
            return is_expired(f.deleted_at);
        }),
        doc.folders.end());
}

std::string serialize_document(const VaultDocument& doc) {
    return nlohmann::json(doc).dump();
}

VaultDocument deserialize_document(std::string_view json_utf8) {
    return nlohmann::json::parse(json_utf8, nullptr, true).get<VaultDocument>();
}

} // namespace henyali::model
