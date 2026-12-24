#include <catch2/catch_test_macros.hpp>

#include "ipc_dispatcher.hpp"
#include "henyali/crypto/primitives.hpp"
#include "henyali/storage/atomic_file_store.hpp"

#include <filesystem>
#include <nlohmann/json.hpp>
#include <vector>

using namespace henyali;
using nlohmann::json;

namespace {

json rpc_call(desktop::IpcDispatcher& ipc,
              int id,
              const std::string& method,
              const json& params = json::object()) {
    const std::string req = json{
        {"jsonrpc", "2.0"},
        {"id", id},
        {"method", method},
        {"params", params},
    }.dump();
    return json::parse(ipc.handle_message(req));
}

} // namespace

TEST_CASE("Desktop IpcDispatcher full JSON-RPC lifecycle", "[desktop][ipc]") {
    const auto tmp_dir = std::filesystem::temp_directory_path() / ("henyali_ipc_" + crypto::generate_uuid_v4());
    std::filesystem::create_directories(tmp_dir);

    std::vector<std::string> async_events;
    desktop::IpcDispatcher ipc(tmp_dir, [&](const std::string& ev) { async_events.push_back(ev); });

    // 1. Initial app.info reports empty locked desktop vault
    {
        const auto res = rpc_call(ipc, 1, "app.info");
        REQUIRE(res.contains("result"));
        REQUIRE(res["result"]["mode"] == "desktop");
        REQUIRE(res["result"]["vault_exists"] == false);
        REQUIRE(res["result"]["unlocked"] == false);
    }

    // 2. Create vault with password + Emergency Recovery Key
    std::string recovery_key;
    json doc;
    {
        const auto res = rpc_call(ipc, 2, "vault.create", {{"password", "DesktopMaster#2026"}});
        REQUIRE(res.contains("result"));
        REQUIRE(res["result"]["key_slots"].size() == 2);
        recovery_key = res["result"]["recovery_key"].get<std::string>();
        REQUIRE_FALSE(recovery_key.empty());
        doc = res["result"]["document"];
        REQUIRE(std::filesystem::exists(tmp_dir / "vault.v1.enc"));
    }

    // 3. Save a folder + grouped KV item
    {
        doc["folders"].push_back({
            {"id", "f-infra"},
            {"parent_id", nullptr},
            {"name", "Infrastructure"},
            {"icon", "folder"},
            {"sort_order", 0},
            {"updated_at", "2026-12-24T00:00:00.000Z"},
            {"deleted_at", nullptr},
        });
        doc["items"].push_back({
            {"id", "i-prod-db"},
            {"type", "kv_set"},
            {"title", "Prod DB"},
            {"folder_id", "f-infra"},
            {"tags", json::array({"prod", "db"})},
            {"favorite", true},
            {"created_at", "2026-12-24T00:00:00.000Z"},
            {"updated_at", "2026-12-24T00:00:00.000Z"},
            {"rev", 1},
            {"device_id", "win"},
            {"deleted_at", nullptr},
            {"summary", "Primary cluster"},
            {"kv_fields", json::array({
                {{"id", "kv-1"}, {"key", "DB_PASS"}, {"value", "ultra-secret-ipc-val"}, {"sensitive", true}, {"note", ""}},
            })},
            {"note_content", ""},
            {"note_format", "markdown"},
            {"note_language", "markdown"},
            {"history", json::array()},
        });
        const auto res = rpc_call(ipc, 3, "vault.save", {{"document", doc}});
        REQUIRE(res.contains("result"));
        REQUIRE(res["result"]["document"]["revision"].get<uint64_t>() == 2);
        REQUIRE(res["result"]["document"]["items"].size() == 1);
    }

    // Verify encrypted vault on disk contains NO plaintext secret
    {
        const auto raw = storage::AtomicFileStore::read_file(tmp_dir / "vault.v1.enc");
        REQUIRE(raw.has_value());
        const std::string raw_s(raw->begin(), raw->end());
        REQUIRE(raw_s.find("ultra-secret-ipc-val") == std::string::npos);
        REQUIRE(raw_s.find("DesktopMaster#2026") == std::string::npos);
    }

    // 4. Lock emits async vault.locked event and blocks subsequent saves
    {
        const auto res = rpc_call(ipc, 4, "vault.lock");
        REQUIRE(res.contains("result"));
        REQUIRE(async_events.size() == 1);
        const auto ev = json::parse(async_events[0]);
        REQUIRE(ev["method"] == "vault.locked");

        const auto denied = rpc_call(ipc, 5, "vault.save", {{"document", doc}});
        REQUIRE(denied.contains("error"));
    }

    // 5. Wrong password fails; correct password & recovery key both succeed
    {
        const auto bad = rpc_call(ipc, 6, "vault.unlock", {{"secret", "WrongPW!"}, {"mode", "password"}});
        REQUIRE(bad.contains("error"));

        const auto ok_pw = rpc_call(ipc, 7, "vault.unlock", {{"secret", "DesktopMaster#2026"}, {"mode", "password"}});
        REQUIRE(ok_pw.contains("result"));
        REQUIRE(ok_pw["result"]["document"]["items"][0]["kv_fields"][0]["value"] == "ultra-secret-ipc-val");

        REQUIRE(rpc_call(ipc, 8, "vault.lock").contains("result"));

        const auto ok_rec = rpc_call(ipc, 9, "vault.unlock", {{"secret", recovery_key}, {"mode", "recovery_key"}});
        REQUIRE(ok_rec.contains("result"));
        REQUIRE(ok_rec["result"]["document"]["items"].size() == 1);
    }

    // 6. Password & Recovery Key rotation + Encrypted Export/Import
    {
        const auto rot_pw = rpc_call(ipc, 10, "vault.rotatePassword", {{"new_password", "RotatedPass#2027"}});
        REQUIRE(rot_pw.contains("result"));

        const auto rot_rec = rpc_call(ipc, 11, "vault.rotateRecoveryKey");
        REQUIRE(rot_rec.contains("result"));
        const std::string new_rec = rot_rec["result"]["recovery_key"].get<std::string>();

        const auto exp = rpc_call(ipc, 12, "vault.exportEncrypted");
        REQUIRE(exp.contains("result"));
        const std::string b64 = exp["result"]["blob_b64"].get<std::string>();

        const auto imp = rpc_call(ipc, 13, "vault.importEncrypted", {{"blob_b64", b64}});
        REQUIRE(imp.contains("result"));

        // Old password must fail; new password and new recovery key succeed
        REQUIRE(rpc_call(ipc, 14, "vault.unlock", {{"secret", "DesktopMaster#2026"}, {"mode", "password"}}).contains("error"));
        REQUIRE(rpc_call(ipc, 15, "vault.unlock", {{"secret", "RotatedPass#2027"}, {"mode", "password"}}).contains("result"));
        REQUIRE(rpc_call(ipc, 16, "vault.unlock", {{"secret", new_rec}, {"mode", "recovery_key"}}).contains("result"));
    }

    // 7. Unknown method cleanly returns JSON-RPC error
    {
        const auto unk = rpc_call(ipc, 17, "does.not.exist");
        REQUIRE(unk.contains("error"));
    }

    // 8. Unconfigured Google login returns needs_oauth_setup instead of crashing/throwing
    {
        const auto login = rpc_call(ipc, 18, "auth.googleLogin");
        REQUIRE(login.contains("result"));
        REQUIRE(login["result"]["started"] == false);
        REQUIRE(login["result"]["needs_oauth_setup"] == true);
    }

    // 9. auth.configureOAuth accepts Google "installed" JSON and persists encrypted via DPAPI
    {
        const std::string installed_json = json{
            {"installed", {
                {"client_id", "1234567890-abcdef.apps.googleusercontent.com"},
                {"client_secret", "GOCSPX-super-secret-oauth-value"},
            }},
        }.dump();
        const auto cfg = rpc_call(ipc, 19, "auth.configureOAuth", {{"raw_json", installed_json}});
        REQUIRE(cfg.contains("result"));
        REQUIRE(cfg["result"]["oauth_configured"] == true);
        REQUIRE(std::filesystem::exists(tmp_dir / "oauth_config.dpapi"));

        // Verify DPAPI file contains NO plaintext client_secret
        const auto raw_dpapi = storage::AtomicFileStore::read_file(tmp_dir / "oauth_config.dpapi");
        REQUIRE(raw_dpapi.has_value());
        const std::string raw_s(raw_dpapi->begin(), raw_dpapi->end());
        REQUIRE(raw_s.find("GOCSPX-super-secret-oauth-value") == std::string::npos);

        // Fresh IpcDispatcher instance loads oauth_config.dpapi cleanly
        desktop::IpcDispatcher ipc2(tmp_dir, [](const std::string&) {});
        const auto info2 = rpc_call(ipc2, 20, "app.info");
        REQUIRE(info2["result"]["oauth_configured"] == true);
        REQUIRE(info2["result"].contains("system_dark"));

        // Cancel endpoint responds immediately
        REQUIRE(rpc_call(ipc2, 21, "auth.cancelGoogleLogin")["result"]["ok"] == true);

        // External URL validator rejects unsafe schemes
        REQUIRE(rpc_call(ipc2, 22, "app.openExternal", {{"url", "file:///C:/Windows/win.ini"}}).contains("error"));
    }

    // 10. Notion-style PageBlock array round-trip & zero plaintext on disk
    {
        const auto unlocked = rpc_call(ipc, 23, "vault.unlock", {{"secret", "RotatedPass#2027"}, {"mode", "password"}});
        REQUIRE(unlocked.contains("result"));
        json block_doc = unlocked["result"]["document"];
        block_doc["items"].push_back({
            {"id", "page-blocks-1"},
            {"type", "note"},
            {"title", "Brand Launch Hub"},
            {"icon", "key"},
            {"folder_id", nullptr},
            {"tags", json::array({"design"})},
            {"favorite", false},
            {"created_at", "2026-12-24T00:00:00.000Z"},
            {"updated_at", "2026-12-24T00:00:00.000Z"},
            {"rev", 1},
            {"device_id", "win"},
            {"deleted_at", nullptr},
            {"summary", ""},
            {"kv_fields", json::array()},
            {"note_content", ""},
            {"note_format", "markdown"},
            {"note_language", "markdown"},
            {"blocks", json::array({
                {{"id", "b1"}, {"kind", "text"}, {"text", "Campaign brief"}},
                {{"id", "b2"}, {"kind", "secret"}, {"label", "Figma Password"}, {"value", "SUPER_BLOCK_SECRET_42"}, {"masked", true}, {"field_kind", "password"}},
                {{"id", "b3"}, {"kind", "checklist"}, {"checklist_items", json::array({
                    {{"id", "c1"}, {"text", "Approve assets"}, {"checked", true}},
                })}},
            })},
            {"history", json::array()},
        });
        REQUIRE(rpc_call(ipc, 24, "vault.save", {{"document", block_doc}}).contains("result"));
        REQUIRE(rpc_call(ipc, 25, "vault.lock").contains("result"));

        const auto raw = storage::AtomicFileStore::read_file(tmp_dir / "vault.v1.enc");
        REQUIRE(raw.has_value());
        const std::string raw_s(raw->begin(), raw->end());
        REQUIRE(raw_s.find("SUPER_BLOCK_SECRET_42") == std::string::npos);

        const auto reloaded = rpc_call(ipc, 26, "vault.unlock", {{"secret", "RotatedPass#2027"}, {"mode", "password"}});
        REQUIRE(reloaded.contains("result"));
        const auto& items = reloaded["result"]["document"]["items"];
        bool found_block = false;
        for (const auto& it : items) {
            if (it["id"] == "page-blocks-1") {
                REQUIRE(it["icon"] == "key");
                REQUIRE(it["blocks"].size() == 3);
                REQUIRE(it["blocks"][1]["value"] == "SUPER_BLOCK_SECRET_42");
                REQUIRE(it["blocks"][2]["checklist_items"][0]["checked"] == true);
                found_block = true;
            }
        }
        REQUIRE(found_block);
    }

    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
}
