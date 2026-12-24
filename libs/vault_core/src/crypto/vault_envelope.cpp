#include "henyali/crypto/vault_envelope.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace henyali::crypto {

namespace {

void write_u16_be(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFU));
    out.push_back(static_cast<uint8_t>(v & 0xFFU));
}

void write_u32_be(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFFU));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFFU));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFU));
    out.push_back(static_cast<uint8_t>(v & 0xFFU));
}

uint16_t read_u16_be(const uint8_t* p) noexcept {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]));
}

uint32_t read_u32_be(const uint8_t* p) noexcept {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

SecureBytes decrypt_payload(const ParsedEnvelopeView& env, std::span<const uint8_t> dek) {
    const auto salt = base64_decode(env.header.payload_salt_b64);
    const auto iv = base64_decode(env.header.payload_iv_b64);
    if (salt.size() != kDefaultSaltBytes || iv.size() != kAesGcmIvBytes) {
        throw std::runtime_error("Invalid payload salt/iv dimensions");
    }
    const SecureBytes payload_key = hkdf_sha256_derive(dek, salt, kPayloadInfo, kAes256KeyBytes);
    auto compressed = aes256_gcm_decrypt(payload_key.span(), iv, env.aad, env.ciphertext_tag);
    if (!compressed) {
        throw std::runtime_error("Payload AES-256-GCM authentication failed");
    }
    if (env.header.compression == "gzip") {
        return gzip_decompress(compressed->span());
    }
    if (env.header.compression == "none") {
        return std::move(*compressed);
    }
    throw std::runtime_error("Unsupported compression: " + env.header.compression);
}

std::optional<SecureBytes> try_unwrap_dek(std::string_view vault_id,
                                          const KeySlot& slot,
                                          std::span<const uint8_t> kek) {
    const auto iv = base64_decode(slot.wrap_iv_b64);
    const auto wrapped = base64_decode(slot.wrapped_dek_b64);
    const auto aad = build_slot_aad(vault_id, slot.slot_id, slot.type);
    auto dek = aes256_gcm_decrypt(kek, iv, aad, wrapped);
    if (!dek || dek->size() != kAes256KeyBytes) {
        return std::nullopt;
    }
    return dek;
}

} // namespace

void to_json(nlohmann::json& j, const KeySlot& s) {
    j = nlohmann::json{
        {"slot_id", s.slot_id},
        {"type", s.type},
        {"label", s.label},
        {"kdf", s.kdf},
        {"kdf_params", s.kdf_params},
        {"wrap_iv_b64", s.wrap_iv_b64},
        {"wrapped_dek_b64", s.wrapped_dek_b64},
    };
}

void from_json(const nlohmann::json& j, KeySlot& s) {
    s.slot_id = j.at("slot_id").get<std::string>();
    s.type = j.at("type").get<std::string>();
    s.label = j.value("label", s.type);
    s.kdf = j.at("kdf").get<std::string>();
    s.kdf_params = j.at("kdf_params");
    s.wrap_iv_b64 = j.at("wrap_iv_b64").get<std::string>();
    s.wrapped_dek_b64 = j.at("wrapped_dek_b64").get<std::string>();
}

void to_json(nlohmann::json& j, const VaultHeader& h) {
    j = nlohmann::json{
        {"vault_id", h.vault_id},
        {"revision", h.revision},
        {"cipher", h.cipher},
        {"compression", h.compression},
        {"payload_salt_b64", h.payload_salt_b64},
        {"payload_iv_b64", h.payload_iv_b64},
        {"key_slots", h.key_slots},
    };
}

void from_json(const nlohmann::json& j, VaultHeader& h) {
    h.vault_id = j.at("vault_id").get<std::string>();
    h.revision = j.at("revision").get<uint64_t>();
    h.cipher = j.at("cipher").get<std::string>();
    h.compression = j.value("compression", "gzip");
    h.payload_salt_b64 = j.at("payload_salt_b64").get<std::string>();
    h.payload_iv_b64 = j.at("payload_iv_b64").get<std::string>();
    h.key_slots = j.at("key_slots").get<std::vector<KeySlot>>();
}

std::vector<uint8_t> build_slot_aad(std::string_view vault_id,
                                    std::string_view slot_id,
                                    std::string_view slot_type) {
    std::string s = "avlt-slot-v1:";
    s.append(vault_id);
    s.push_back(':');
    s.append(slot_id);
    s.push_back(':');
    s.append(slot_type);
    return std::vector<uint8_t>(s.begin(), s.end());
}

KeySlot wrap_password_slot(std::string_view vault_id,
                           std::span<const uint8_t> dek,
                           std::string_view password,
                           std::string_view label,
                           const KdfConfig& kdf_config) {
    if (dek.size() != kAes256KeyBytes) {
        throw std::invalid_argument("DEK must be 32 bytes");
    }
    KeySlot slot;
    slot.slot_id = generate_uuid_v4();
    slot.type = "password";
    slot.label = std::string(label);
    slot.kdf = kdf_config.kdf;

    const auto salt = random_bytes(kDefaultSaltBytes);
    const auto wrap_iv = random_bytes(kAesGcmIvBytes);
    SecureBytes kek;

    if (kdf_config.kdf == "argon2id") {
        kek = argon2id_derive(
            password, salt, kdf_config.memory_kib, kdf_config.iterations, kdf_config.parallelism, kAes256KeyBytes);
        slot.kdf_params = nlohmann::json{
            {"m_kib", kdf_config.memory_kib},
            {"t", kdf_config.iterations},
            {"p", kdf_config.parallelism},
            {"salt_b64", base64_encode(salt)},
        };
    } else if (kdf_config.kdf == "pbkdf2-sha256") {
        kek = pbkdf2_sha256_derive(password, salt, kdf_config.pbkdf2_iterations, kAes256KeyBytes);
        slot.kdf_params = nlohmann::json{
            {"iterations", kdf_config.pbkdf2_iterations},
            {"salt_b64", base64_encode(salt)},
        };
    } else {
        throw std::invalid_argument("Unsupported password KDF: " + kdf_config.kdf);
    }

    const auto aad = build_slot_aad(vault_id, slot.slot_id, slot.type);
    const auto wrapped = aes256_gcm_encrypt(kek.span(), wrap_iv, aad, dek);
    slot.wrap_iv_b64 = base64_encode(wrap_iv);
    slot.wrapped_dek_b64 = base64_encode(wrapped);
    return slot;
}

std::pair<KeySlot, std::string> wrap_recovery_slot(std::string_view vault_id,
                                                   std::span<const uint8_t> dek,
                                                   std::string_view label) {
    if (dek.size() != kAes256KeyBytes) {
        throw std::invalid_argument("DEK must be 32 bytes");
    }
    const SecureBytes rec_key = random_secure_bytes(kRecoveryKeyBytes);
    const std::string formatted = format_recovery_key(rec_key.span());

    KeySlot slot;
    slot.slot_id = generate_uuid_v4();
    slot.type = "recovery_key";
    slot.label = std::string(label);
    slot.kdf = "hkdf-sha256";

    const auto salt = random_bytes(kDefaultSaltBytes);
    const auto wrap_iv = random_bytes(kAesGcmIvBytes);
    const SecureBytes kek = hkdf_sha256_derive(rec_key.span(), salt, kRecoverySlotInfo, kAes256KeyBytes);

    slot.kdf_params = nlohmann::json{
        {"salt_b64", base64_encode(salt)},
        {"info", std::string(kRecoverySlotInfo)},
    };
    const auto aad = build_slot_aad(vault_id, slot.slot_id, slot.type);
    const auto wrapped = aes256_gcm_encrypt(kek.span(), wrap_iv, aad, dek);
    slot.wrap_iv_b64 = base64_encode(wrap_iv);
    slot.wrapped_dek_b64 = base64_encode(wrapped);
    return {slot, formatted};
}

NewVaultKeysResult create_new_vault_keys(std::string_view master_password, const KdfConfig& kdf_config) {
    VaultHeader header;
    header.vault_id = generate_uuid_v4();
    header.revision = 1;
    header.cipher = "aes-256-gcm";
    header.compression = "gzip";

    SecureBytes dek = random_secure_bytes(kAes256KeyBytes);
    header.key_slots.push_back(wrap_password_slot(header.vault_id, dek.span(), master_password, "Master Password", kdf_config));
    auto [rec_slot, rec_formatted] = wrap_recovery_slot(header.vault_id, dek.span());
    header.key_slots.push_back(std::move(rec_slot));

    return NewVaultKeysResult{
        .unlocked = UnlockedVaultKey{.header = std::move(header), .dek = std::move(dek)},
        .formatted_recovery_key = std::move(rec_formatted),
    };
}

ParsedEnvelopeView parse_envelope(std::span<const uint8_t> blob) {
    if (blob.size() < kVaultPrefixBytes + kAesGcmTagBytes) {
        throw std::runtime_error("Vault envelope too short");
    }
    if (std::memcmp(blob.data(), kVaultMagic.data(), kVaultMagic.size()) != 0) {
        throw std::runtime_error("Invalid vault envelope magic bytes");
    }
    const uint16_t version = read_u16_be(blob.data() + 4);
    if (version != kVaultFormatVersion) {
        throw std::runtime_error("Unsupported vault envelope version: " + std::to_string(version));
    }
    const uint32_t header_len = read_u32_be(blob.data() + 6);
    if (header_len == 0 || header_len > kMaxVaultHeaderBytes) {
        throw std::runtime_error("Vault envelope header length out of bounds");
    }
    if (blob.size() < kVaultPrefixBytes + header_len + kAesGcmTagBytes) {
        throw std::runtime_error("Vault envelope truncated");
    }

    const uint8_t* header_ptr = blob.data() + kVaultPrefixBytes;
    const std::string_view header_str(reinterpret_cast<const char*>(header_ptr), header_len);
    const nlohmann::json header_json = nlohmann::json::parse(header_str, nullptr, true);
    VaultHeader header = header_json.get<VaultHeader>();

    if (header.cipher != "aes-256-gcm") {
        throw std::runtime_error("Unsupported vault cipher: " + header.cipher);
    }
    if (header.compression != "gzip" && header.compression != "none") {
        throw std::runtime_error("Unsupported vault compression: " + header.compression);
    }
    if (header.vault_id.empty() || header.key_slots.empty()) {
        throw std::runtime_error("Vault header missing vault_id or key_slots");
    }

    const size_t aad_len = kVaultPrefixBytes + header_len;
    ParsedEnvelopeView view;
    view.header = std::move(header);
    view.aad.assign(blob.begin(), blob.begin() + static_cast<ptrdiff_t>(aad_len));
    view.ciphertext_tag = blob.subspan(aad_len);
    return view;
}

VaultHeader parse_header(std::span<const uint8_t> blob) {
    return parse_envelope(blob).header;
}

std::vector<uint8_t> seal_envelope(VaultHeader& header,
                                   std::span<const uint8_t> dek,
                                   std::span<const uint8_t> plaintext_json) {
    if (dek.size() != kAes256KeyBytes) {
        throw std::invalid_argument("DEK must be 32 bytes");
    }
    if (header.cipher != "aes-256-gcm") {
        throw std::invalid_argument("Unsupported cipher");
    }

    // Always derive a fresh per-save payload subkey + IV to eliminate GCM nonce reuse risk.
    const auto payload_salt = random_bytes(kDefaultSaltBytes);
    const auto payload_iv = random_bytes(kAesGcmIvBytes);
    header.payload_salt_b64 = base64_encode(payload_salt);
    header.payload_iv_b64 = base64_encode(payload_iv);

    const std::string header_str = nlohmann::json(header).dump();
    if (header_str.size() > kMaxVaultHeaderBytes) {
        throw std::runtime_error("Serialized vault header exceeds maximum size");
    }

    std::vector<uint8_t> out;
    out.reserve(kVaultPrefixBytes + header_str.size() + plaintext_json.size() + kAesGcmTagBytes);
    out.insert(out.end(), kVaultMagic.begin(), kVaultMagic.end());
    write_u16_be(out, kVaultFormatVersion);
    write_u32_be(out, static_cast<uint32_t>(header_str.size()));
    out.insert(out.end(), header_str.begin(), header_str.end());

    const SecureBytes payload_key = hkdf_sha256_derive(dek, payload_salt, kPayloadInfo, kAes256KeyBytes);

    std::vector<uint8_t> ciphertext_tag;
    if (header.compression == "gzip") {
        auto compressed = gzip_compress(plaintext_json);
        ciphertext_tag = aes256_gcm_encrypt(payload_key.span(), payload_iv, out, compressed);
        secure_wipe(compressed.data(), compressed.size());
    } else if (header.compression == "none") {
        ciphertext_tag = aes256_gcm_encrypt(payload_key.span(), payload_iv, out, plaintext_json);
    } else {
        throw std::invalid_argument("Unsupported compression: " + header.compression);
    }

    out.insert(out.end(), ciphertext_tag.begin(), ciphertext_tag.end());
    return out;
}

std::optional<UnlockResult> unlock_with_password(std::span<const uint8_t> blob, std::string_view password) {
    ParsedEnvelopeView env = parse_envelope(blob);
    for (const auto& slot : env.header.key_slots) {
        if (slot.type != "password") {
            continue;
        }
        try {
            const auto salt = base64_decode(slot.kdf_params.at("salt_b64").get<std::string>());
            SecureBytes kek;
            if (slot.kdf == "argon2id") {
                const uint32_t m_kib = slot.kdf_params.at("m_kib").get<uint32_t>();
                const uint32_t t = slot.kdf_params.at("t").get<uint32_t>();
                const uint32_t p = slot.kdf_params.at("p").get<uint32_t>();
                kek = argon2id_derive(password, salt, m_kib, t, p, kAes256KeyBytes);
            } else if (slot.kdf == "pbkdf2-sha256") {
                const uint32_t iterations = slot.kdf_params.at("iterations").get<uint32_t>();
                kek = pbkdf2_sha256_derive(password, salt, iterations, kAes256KeyBytes);
            } else {
                continue;
            }
            auto dek = try_unwrap_dek(env.header.vault_id, slot, kek.span());
            if (!dek) {
                continue;
            }
            SecureBytes plaintext = decrypt_payload(env, dek->span());
            return UnlockResult{
                .unlocked = UnlockedVaultKey{.header = std::move(env.header), .dek = std::move(*dek)},
                .plaintext_json = std::move(plaintext),
            };
        } catch (const std::exception&) {
            continue;
        }
    }
    return std::nullopt;
}

std::optional<UnlockResult> unlock_with_recovery_key(std::span<const uint8_t> blob,
                                                     std::string_view recovery_key) {
    const auto rec_bytes = parse_recovery_key(recovery_key);
    if (!rec_bytes) {
        return std::nullopt;
    }
    ParsedEnvelopeView env = parse_envelope(blob);
    for (const auto& slot : env.header.key_slots) {
        if (slot.type != "recovery_key" || slot.kdf != "hkdf-sha256") {
            continue;
        }
        try {
            const auto salt = base64_decode(slot.kdf_params.at("salt_b64").get<std::string>());
            const std::string info = slot.kdf_params.value("info", std::string(kRecoverySlotInfo));
            const SecureBytes kek = hkdf_sha256_derive(rec_bytes->span(), salt, info, kAes256KeyBytes);
            auto dek = try_unwrap_dek(env.header.vault_id, slot, kek.span());
            if (!dek) {
                continue;
            }
            SecureBytes plaintext = decrypt_payload(env, dek->span());
            return UnlockResult{
                .unlocked = UnlockedVaultKey{.header = std::move(env.header), .dek = std::move(*dek)},
                .plaintext_json = std::move(plaintext),
            };
        } catch (const std::exception&) {
            continue;
        }
    }
    return std::nullopt;
}

void rotate_password_slot(VaultHeader& header,
                          std::span<const uint8_t> dek,
                          std::string_view new_password,
                          const KdfConfig& kdf_config) {
    auto new_slot = wrap_password_slot(header.vault_id, dek, new_password, "Master Password", kdf_config);
    header.key_slots.erase(
        std::remove_if(header.key_slots.begin(),
                       header.key_slots.end(),
                       [](const KeySlot& s) { return s.type == "password"; }),
        header.key_slots.end());
    header.key_slots.insert(header.key_slots.begin(), std::move(new_slot));
}

std::string rotate_recovery_slot(VaultHeader& header, std::span<const uint8_t> dek) {
    auto [new_slot, formatted] = wrap_recovery_slot(header.vault_id, dek);
    header.key_slots.erase(
        std::remove_if(header.key_slots.begin(),
                       header.key_slots.end(),
                       [](const KeySlot& s) { return s.type == "recovery_key"; }),
        header.key_slots.end());
    header.key_slots.push_back(std::move(new_slot));
    return formatted;
}

} // namespace henyali::crypto
