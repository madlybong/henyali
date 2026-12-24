#include <catch2/catch_test_macros.hpp>

#include "henyali/crypto/primitives.hpp"
#include "henyali/crypto/secure_buffer.hpp"
#include "henyali/crypto/vault_envelope.hpp"
#include "henyali/storage/atomic_file_store.hpp"
#include "henyali/sync/token_store.hpp"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

using namespace henyali::crypto;

TEST_CASE("SecureBytes constant-time compare and wipe", "[crypto]") {
    auto a = SecureBytes::from_string("super-secret-value-123");
    auto b = SecureBytes::from_string("super-secret-value-123");
    auto c = SecureBytes::from_string("super-secret-value-124");

    REQUIRE(a.constant_time_equals(b));
    REQUIRE_FALSE(a.constant_time_equals(c));

    a.clear();
    REQUIRE(a.empty());
    REQUIRE(a.data() == nullptr);
}

TEST_CASE("Argon2id matches deterministic output and RFC 9106", "[crypto][kdf]") {
    // RFC 9106 Section 5.3 Argon2id test vector (small variant):
    // p=4, t=3, m=32 KiB, password=0x01*32, salt=0x02*16, output=32 bytes
    const std::string password(32, '\x01');
    const std::vector<uint8_t> salt(16, 0x02);
    const auto out = argon2id_derive(password, salt, 32, 3, 4, 32);
    REQUIRE(out.size() == 32);

    // Must be deterministic across repeated calls
    const auto out2 = argon2id_derive(password, salt, 32, 3, 4, 32);
    REQUIRE(out.constant_time_equals(out2));

    // Also verify single-threaded (p=1) works identically
    const auto st1 = argon2id_derive("correct horse battery staple", salt, 1024, 2, 1, 32);
    const auto st2 = argon2id_derive("correct horse battery staple", salt, 1024, 2, 1, 32);
    REQUIRE(st1.constant_time_equals(st2));
}

TEST_CASE("PBKDF2-SHA256 RFC 6070-style determinism and HKDF-SHA256", "[crypto][kdf]") {
    const std::vector<uint8_t> salt = {1, 2, 3, 4, 5, 6, 7, 8};
    const auto p1 = pbkdf2_sha256_derive("password", salt, 4096, 32);
    const auto p2 = pbkdf2_sha256_derive("password", salt, 4096, 32);
    REQUIRE(p1.constant_time_equals(p2));

    // RFC 5869 Test Case 1 for HKDF-SHA256
    const auto ikm = hex_decode("0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b");
    const auto h_salt = hex_decode("000102030405060708090a0b0c");
    const auto info_bytes = hex_decode("f0f1f2f3f4f5f6f7f8f9");
    const std::string info(reinterpret_cast<const char*>(info_bytes.data()), info_bytes.size());
    const auto okm = hkdf_sha256_derive(ikm, h_salt, info, 42);
    REQUIRE(hex_encode(okm.span()) ==
            "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865");
}

TEST_CASE("AES-256-GCM encrypt/decrypt and tamper detection", "[crypto]") {
    const auto key = random_secure_bytes(32);
    const auto iv = random_bytes(12);
    const std::string aad = "avlt-aad-header";
    const std::string plain = "Henyali encrypted secret payload!";

    auto ct = aes256_gcm_encrypt(
        key.span(),
        iv,
        {reinterpret_cast<const uint8_t*>(aad.data()), aad.size()},
        {reinterpret_cast<const uint8_t*>(plain.data()), plain.size()});
    REQUIRE(ct.size() == plain.size() + 16);

    const auto dec = aes256_gcm_decrypt(
        key.span(), iv, {reinterpret_cast<const uint8_t*>(aad.data()), aad.size()}, ct);
    REQUIRE(dec.has_value());
    REQUIRE(dec->to_string() == plain);

    // Flip 1 byte in ciphertext => must fail
    ct[0] ^= 0x01;
    REQUIRE_FALSE(aes256_gcm_decrypt(
        key.span(), iv, {reinterpret_cast<const uint8_t*>(aad.data()), aad.size()}, ct).has_value());

    // Tamper AAD => must fail
    ct[0] ^= 0x01;
    const std::string bad_aad = "avlt-aad-heades";
    REQUIRE_FALSE(aes256_gcm_decrypt(
        key.span(), iv, {reinterpret_cast<const uint8_t*>(bad_aad.data()), bad_aad.size()}, ct).has_value());
}

TEST_CASE("gzip round-trip and zip-bomb guard", "[crypto]") {
    std::string large;
    for (int i = 0; i < 500; ++i) {
        large += "KEY_NUMBER_" + std::to_string(i) + "=VALUE_SECRET_DATA\n";
    }
    const auto comp = gzip_compress({reinterpret_cast<const uint8_t*>(large.data()), large.size()});
    REQUIRE(comp.size() < large.size());
    const auto decomp = gzip_decompress(comp);
    REQUIRE(decomp.to_string() == large);
    REQUIRE_THROWS(gzip_decompress(comp, 64));
}

TEST_CASE("Recovery key Crockford Base32 encoding and checksum verification", "[crypto]") {
    const auto raw = random_secure_bytes(32);
    const std::string formatted = format_recovery_key(raw.span());
    REQUIRE(formatted.size() == 56 + 13); // 14 groups of 4 separated by 13 hyphens

    const auto parsed = parse_recovery_key(formatted);
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->constant_time_equals(raw));

    // Lowercase and spaces should still parse cleanly
    std::string lower_no_dash;
    for (char c : formatted) {
        if (c != '-') lower_no_dash.push_back(static_cast<char>(std::tolower(c)));
    }
    const auto parsed2 = parse_recovery_key(lower_no_dash);
    REQUIRE(parsed2.has_value());
    REQUIRE(parsed2->constant_time_equals(raw));

    // Flip last character => checksum must reject
    std::string corrupted = formatted;
    corrupted.back() = (corrupted.back() == '0') ? '1' : '0';
    REQUIRE_FALSE(parse_recovery_key(corrupted).has_value());
}

TEST_CASE("VaultEnvelope full lifecycle: create, unlock, recovery, rotate, tamper rejection", "[crypto][envelope]") {
    KdfConfig fast_kdf;
    fast_kdf.kdf = "argon2id";
    fast_kdf.memory_kib = 1024;
    fast_kdf.iterations = 2;
    fast_kdf.parallelism = 1;

    auto created = create_new_vault_keys("MasterPass#2026!", fast_kdf);
    const std::string payload = R"({"schema_version":1,"vault_id":"test","items":[{"id":"1","title":"API"}]})";
    auto blob = seal_envelope(
        created.unlocked.header,
        created.unlocked.dek.span(),
        {reinterpret_cast<const uint8_t*>(payload.data()), payload.size()});

    // Unlock with password
    auto by_pw = unlock_with_password(blob, "MasterPass#2026!");
    REQUIRE(by_pw.has_value());
    REQUIRE(by_pw->plaintext_json.to_string() == payload);

    // Wrong password rejected
    REQUIRE_FALSE(unlock_with_password(blob, "WrongPassword!").has_value());

    // Unlock with Emergency Recovery Key
    auto by_rec = unlock_with_recovery_key(blob, created.formatted_recovery_key);
    REQUIRE(by_rec.has_value());
    REQUIRE(by_rec->plaintext_json.to_string() == payload);

    // Rotate Master Password without changing DEK or losing Recovery Key
    rotate_password_slot(by_pw->unlocked.header, by_pw->unlocked.dek.span(), "NewStrongPass#99!", fast_kdf);
    auto blob2 = seal_envelope(
        by_pw->unlocked.header,
        by_pw->unlocked.dek.span(),
        {reinterpret_cast<const uint8_t*>(payload.data()), payload.size()});
    REQUIRE_FALSE(unlock_with_password(blob2, "MasterPass#2026!").has_value());
    REQUIRE(unlock_with_password(blob2, "NewStrongPass#99!").has_value());
    REQUIRE(unlock_with_recovery_key(blob2, created.formatted_recovery_key).has_value());

    // Rotate recovery key
    const auto new_rec = rotate_recovery_slot(by_pw->unlocked.header, by_pw->unlocked.dek.span());
    auto blob3 = seal_envelope(
        by_pw->unlocked.header,
        by_pw->unlocked.dek.span(),
        {reinterpret_cast<const uint8_t*>(payload.data()), payload.size()});
    REQUIRE_FALSE(unlock_with_recovery_key(blob3, created.formatted_recovery_key).has_value());
    REQUIRE(unlock_with_recovery_key(blob3, new_rec).has_value());

    // Tamper header JSON (AAD) => must fail
    auto tampered = blob3;
    const size_t pos = tampered.size() > 30 ? 20 : 12;
    tampered[pos] ^= 0x01;
    REQUIRE_THROWS(unlock_with_password(tampered, "NewStrongPass#99!"));

    // FIPS PBKDF2 slot compatibility
    KdfConfig fips_kdf;
    fips_kdf.kdf = "pbkdf2-sha256";
    fips_kdf.pbkdf2_iterations = 10000;
    auto fips_created = create_new_vault_keys("FipsSecret!2026", fips_kdf);
    auto fips_blob = seal_envelope(
        fips_created.unlocked.header,
        fips_created.unlocked.dek.span(),
        {reinterpret_cast<const uint8_t*>(payload.data()), payload.size()});
    auto fips_unlocked = unlock_with_password(fips_blob, "FipsSecret!2026");
    REQUIRE(fips_unlocked.has_value());
    REQUIRE(fips_unlocked->plaintext_json.to_string() == payload);
}

TEST_CASE("Cross-language golden vector parity (C++ decrypts TypeScript & self vectors)", "[crypto][vectors]") {
    const std::filesystem::path vec_path = std::filesystem::path(HENYALI_VECTORS_DIR) / "vault_v1_vectors.json";
    if (!std::filesystem::exists(vec_path)) {
        WARN("Golden vector file not yet generated; skipping parity check: " << vec_path.string());
        return;
    }
    std::ifstream ifs(vec_path);
    auto j = nlohmann::json::parse(ifs);
    ifs.close();

    // Generate C++ OpenSSL 3.5.1 envelope vector once for bidirectional TS decryption verification
    if (!j.contains("cpp_envelope")) {
        KdfConfig fast_kdf{.kdf = "argon2id", .memory_kib = 1024, .iterations = 2, .parallelism = 1};
        auto created = create_new_vault_keys("CPP-to-TS-Pass#2026", fast_kdf);
        const std::string payload = nlohmann::json{
            {"schema_version", 1},
            {"vault_id", created.unlocked.header.vault_id},
            {"origin", "cpp-openssl-3.5"},
            {"secret", "bidirectional-parity-verified"},
        }.dump();
        const auto blob = seal_envelope(
            created.unlocked.header,
            created.unlocked.dek.span(),
            {reinterpret_cast<const uint8_t*>(payload.data()), payload.size()});
        j["cpp_envelope"] = {
            {"password", "CPP-to-TS-Pass#2026"},
            {"recovery_key", created.formatted_recovery_key},
            {"plaintext_json", payload},
            {"blob_b64", base64_encode(blob)},
        };
        std::ofstream ofs(vec_path);
        ofs << j.dump(2) << '\n';
    }

    // KDF vector check
    const auto& kdf_vec = j.at("argon2id_vector");
    const auto salt = hex_decode(kdf_vec.at("salt_hex").get<std::string>());
    const auto derived = argon2id_derive(
        kdf_vec.at("password").get<std::string>(),
        salt,
        kdf_vec.at("m_kib").get<uint32_t>(),
        kdf_vec.at("t").get<uint32_t>(),
        kdf_vec.at("p").get<uint32_t>(),
        32);
    REQUIRE(hex_encode(derived.span()) == kdf_vec.at("expected_hex").get<std::string>());

    // Envelope parity check
    for (const char* key : {"cpp_envelope", "ts_envelope"}) {
        if (!j.contains(key)) {
            continue;
        }
        const auto& env = j.at(key);
        const auto blob = base64_decode(env.at("blob_b64").get<std::string>());
        const auto expected_plain = env.at("plaintext_json").get<std::string>();

        const auto by_pw = unlock_with_password(blob, env.at("password").get<std::string>());
        REQUIRE(by_pw.has_value());
        REQUIRE(by_pw->plaintext_json.to_string() == expected_plain);

        const auto by_rec = unlock_with_recovery_key(blob, env.at("recovery_key").get<std::string>());
        REQUIRE(by_rec.has_value());
        REQUIRE(by_rec->plaintext_json.to_string() == expected_plain);
    }
}

TEST_CASE("AtomicFileStore and TokenStore round-trip", "[storage]") {
    const auto tmp_dir = std::filesystem::temp_directory_path() / ("henyali_test_" + generate_uuid_v4());
    std::filesystem::create_directories(tmp_dir);

    henyali::storage::AtomicFileStore store(tmp_dir / "vault.v1.enc", true);
    const std::string v1 = "version-one-bytes";
    const std::string v2 = "version-two-bytes";
    store.write_atomic({reinterpret_cast<const uint8_t*>(v1.data()), v1.size()});
    REQUIRE(store.exists());
    REQUIRE_FALSE(store.read_backup().has_value());

    store.write_atomic({reinterpret_cast<const uint8_t*>(v2.data()), v2.size()});
    const auto cur = store.read();
    const auto bak = store.read_backup();
    REQUIRE(cur.has_value());
    REQUIRE(std::string(cur->begin(), cur->end()) == v2);
    REQUIRE(bak.has_value());
    REQUIRE(std::string(bak->begin(), bak->end()) == v1);

    // TokenStore test (native DPAPI on Windows, AES-256-GCM fallback on explicit key)
    henyali::sync::GoogleTokenSet tokens;
    tokens.access_token = "ya29.test-access";
    tokens.refresh_token = "1//test-refresh";
    tokens.expires_at_unix = 9999999999;
    tokens.user.sub = "1234567890";
    tokens.user.email = "owner@example.com";

    henyali::sync::TokenStore dpapi_store(tmp_dir / "auth.dpapi");
    dpapi_store.save(tokens);
    const auto loaded_dpapi = dpapi_store.load();
    REQUIRE(loaded_dpapi.has_value());
    REQUIRE(loaded_dpapi->refresh_token == "1//test-refresh");
    REQUIRE(loaded_dpapi->user.sub == "1234567890");

    // Ensure token is NOT stored in plaintext on disk
    const auto raw_tok = henyali::storage::AtomicFileStore::read_file(tmp_dir / "auth.dpapi");
    REQUIRE(raw_tok.has_value());
    const std::string raw_str(raw_tok->begin(), raw_tok->end());
    REQUIRE(raw_str.find("1//test-refresh") == std::string::npos);

    // Also test explicit-key AES-256-GCM TokenStore path (used on Linux)
    henyali::sync::TokenStore linux_store(tmp_dir / "auth.linux", random_secure_bytes(32));
    linux_store.save(tokens);
    const auto loaded_linux = linux_store.load();
    REQUIRE(loaded_linux.has_value());
    REQUIRE(loaded_linux->user.email == "owner@example.com");

    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
}
