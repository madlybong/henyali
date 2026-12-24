#pragma once

#include "henyali/crypto/primitives.hpp"
#include "henyali/crypto/secure_buffer.hpp"

#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace henyali::crypto {

constexpr std::string_view kVaultMagic = "AVLT";
constexpr uint16_t kVaultFormatVersion = 1;
constexpr size_t kVaultPrefixBytes = 10; // 4B magic + 2B version + 4B header_len
constexpr uint32_t kMaxVaultHeaderBytes = 1024U * 1024U; // 1 MiB DoS cap
constexpr std::string_view kPayloadInfo = "avlt-payload-v1";
constexpr std::string_view kRecoverySlotInfo = "avlt-recovery-slot-v1";

struct Argon2idDefaults {
    static constexpr uint32_t kMemoryKib = 65536; // 64 MiB (RFC 9106 / OWASP strong)
    static constexpr uint32_t kIterations = 3;
    static constexpr uint32_t kParallelism = 1; // Matches single-threaded browser WASM
};

struct KeySlot {
    std::string slot_id;
    std::string type;  // "password", "recovery_key", or future hardware key types
    std::string label;
    std::string kdf;   // "argon2id", "pbkdf2-sha256", "hkdf-sha256"
    nlohmann::json kdf_params;
    std::string wrap_iv_b64;
    std::string wrapped_dek_b64;
};

struct VaultHeader {
    std::string vault_id;
    uint64_t revision = 1;
    std::string cipher = "aes-256-gcm";
    std::string compression = "gzip";
    std::string payload_salt_b64;
    std::string payload_iv_b64;
    std::vector<KeySlot> key_slots;
};

struct KdfConfig {
    std::string kdf = "argon2id";
    uint32_t memory_kib = Argon2idDefaults::kMemoryKib;
    uint32_t iterations = Argon2idDefaults::kIterations;
    uint32_t parallelism = Argon2idDefaults::kParallelism;
    uint32_t pbkdf2_iterations = 600000;
};

struct UnlockedVaultKey {
    VaultHeader header;
    SecureBytes dek; // 32-byte random Master Vault Data Encryption Key
};

struct NewVaultKeysResult {
    UnlockedVaultKey unlocked;
    std::string formatted_recovery_key;
};

struct UnlockResult {
    UnlockedVaultKey unlocked;
    SecureBytes plaintext_json;
};

struct ParsedEnvelopeView {
    VaultHeader header;
    std::vector<uint8_t> aad;                  // prefix (10 B) || header_json
    std::span<const uint8_t> ciphertext_tag;   // ciphertext || 16B GCM tag
};

void to_json(nlohmann::json& j, const KeySlot& s);
void from_json(const nlohmann::json& j, KeySlot& s);
void to_json(nlohmann::json& j, const VaultHeader& h);
void from_json(const nlohmann::json& j, VaultHeader& h);

/// Build AAD for wrapping/unwrapping a key slot's DEK.
[[nodiscard]] std::vector<uint8_t> build_slot_aad(std::string_view vault_id,
                                                  std::string_view slot_id,
                                                  std::string_view slot_type);

/// Create a brand-new vault DEK and populate Slot 0 (Master Password) + Slot 1 (Emergency Recovery Key).
[[nodiscard]] NewVaultKeysResult create_new_vault_keys(std::string_view master_password,
                                                       const KdfConfig& kdf_config = {});

/// Wrap an existing DEK into a new password slot.
[[nodiscard]] KeySlot wrap_password_slot(std::string_view vault_id,
                                         std::span<const uint8_t> dek,
                                         std::string_view password,
                                         std::string_view label = "Master Password",
                                         const KdfConfig& kdf_config = {});

/// Wrap an existing DEK into a new recovery key slot (returns slot + formatted recovery key).
[[nodiscard]] std::pair<KeySlot, std::string> wrap_recovery_slot(
    std::string_view vault_id,
    std::span<const uint8_t> dek,
    std::string_view label = "Emergency Recovery Key");

/// Parse and validate binary envelope prefix + header JSON without decrypting payload.
[[nodiscard]] ParsedEnvelopeView parse_envelope(std::span<const uint8_t> blob);
[[nodiscard]] VaultHeader parse_header(std::span<const uint8_t> blob);

/// Encrypt & compress plaintext UTF-8 JSON into binary vault.v1.enc format.
/// Always rotates payload_salt and payload_iv in a copy of header before sealing.
[[nodiscard]] std::vector<uint8_t> seal_envelope(VaultHeader& header,
                                                 std::span<const uint8_t> dek,
                                                 std::span<const uint8_t> plaintext_json);

/// Unlock envelope using a Master Password (tries all password slots).
/// Returns std::nullopt if no password slot decrypts cleanly or payload authentication fails.
[[nodiscard]] std::optional<UnlockResult> unlock_with_password(std::span<const uint8_t> blob,
                                                               std::string_view password);

/// Unlock envelope using a formatted Emergency Recovery Key (Crockford Base32 with checksum).
[[nodiscard]] std::optional<UnlockResult> unlock_with_recovery_key(std::span<const uint8_t> blob,
                                                                   std::string_view recovery_key);

/// Replace password slot(s) on an existing unlocked header without re-encrypting payload.
void rotate_password_slot(VaultHeader& header,
                          std::span<const uint8_t> dek,
                          std::string_view new_password,
                          const KdfConfig& kdf_config = {});

/// Replace recovery key slot(s) on an existing unlocked header; returns new formatted recovery key.
[[nodiscard]] std::string rotate_recovery_slot(VaultHeader& header, std::span<const uint8_t> dek);

} // namespace henyali::crypto
