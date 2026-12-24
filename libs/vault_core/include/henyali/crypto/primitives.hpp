#pragma once

#include "henyali/crypto/secure_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace henyali::crypto {

constexpr size_t kAes256KeyBytes = 32;
constexpr size_t kAesGcmIvBytes = 12;
constexpr size_t kAesGcmTagBytes = 16;
constexpr size_t kDefaultSaltBytes = 32;
constexpr size_t kRecoveryKeyBytes = 32;
constexpr size_t kMaxGzipOutputBytes = 64ULL * 1024ULL * 1024ULL; // 64 MiB zip-bomb guard

/// CSPRNG bytes via OpenSSL RAND_bytes. Throws std::runtime_error on failure.
[[nodiscard]] std::vector<uint8_t> random_bytes(size_t count);
[[nodiscard]] SecureBytes random_secure_bytes(size_t count);

/// RFC 9106 Argon2id KDF via OpenSSL 3.2+ EVP_KDF-ARGON2ID.
/// memory_kib: memory cost in KiB (e.g., 65536 = 64 MiB).
/// iterations: time cost (passes, >= 1).
/// parallelism: lanes (>= 1).
[[nodiscard]] SecureBytes argon2id_derive(std::string_view password,
                                          std::span<const uint8_t> salt,
                                          uint32_t memory_kib,
                                          uint32_t iterations,
                                          uint32_t parallelism,
                                          size_t output_bytes = kAes256KeyBytes);

/// FIPS 140-3 compatible PBKDF2-HMAC-SHA256 KDF.
[[nodiscard]] SecureBytes pbkdf2_sha256_derive(std::string_view password,
                                               std::span<const uint8_t> salt,
                                               uint32_t iterations,
                                               size_t output_bytes = kAes256KeyBytes);

/// RFC 5869 HKDF-SHA-256 via OpenSSL EVP_KDF.
[[nodiscard]] SecureBytes hkdf_sha256_derive(std::span<const uint8_t> ikm,
                                             std::span<const uint8_t> salt,
                                             std::string_view info,
                                             size_t output_bytes = kAes256KeyBytes);

/// AES-256-GCM authenticated encryption.
/// Output format matches browser WebCrypto SubtleCrypto: ciphertext || tag (16 bytes).
[[nodiscard]] std::vector<uint8_t> aes256_gcm_encrypt(std::span<const uint8_t> key,
                                                      std::span<const uint8_t> iv,
                                                      std::span<const uint8_t> aad,
                                                      std::span<const uint8_t> plaintext);

/// AES-256-GCM authenticated decryption.
/// Input must be ciphertext || tag (16 bytes). Returns std::nullopt on auth failure.
[[nodiscard]] std::optional<SecureBytes> aes256_gcm_decrypt(std::span<const uint8_t> key,
                                                            std::span<const uint8_t> iv,
                                                            std::span<const uint8_t> aad,
                                                            std::span<const uint8_t> ciphertext_with_tag);

/// SHA-256 digest (32 bytes).
[[nodiscard]] std::vector<uint8_t> sha256(std::span<const uint8_t> data);

/// Standard gzip compression/decompression (windowBits = 15 + 16),
/// interoperable with browser CompressionStream('gzip') / DecompressionStream('gzip').
[[nodiscard]] std::vector<uint8_t> gzip_compress(std::span<const uint8_t> input);
[[nodiscard]] SecureBytes gzip_decompress(std::span<const uint8_t> input,
                                          size_t max_output_bytes = kMaxGzipOutputBytes);

/// Standard Base64 (RFC 4648) & URL-safe Base64 without padding (for PKCE/JWT).
[[nodiscard]] std::string base64_encode(std::span<const uint8_t> data);
[[nodiscard]] std::vector<uint8_t> base64_decode(std::string_view encoded);
[[nodiscard]] std::string base64url_encode(std::span<const uint8_t> data);
[[nodiscard]] std::vector<uint8_t> base64url_decode(std::string_view encoded);

/// Lowercase hex encoding/decoding for test vectors and identifiers.
[[nodiscard]] std::string hex_encode(std::span<const uint8_t> data);
[[nodiscard]] std::vector<uint8_t> hex_decode(std::string_view hex);

/// Generate UUIDv4 string (lowercase canonical format).
[[nodiscard]] std::string generate_uuid_v4();

/// Current UTC timestamp in RFC 3339 format (millisecond precision: 2026-12-24T03:00:00.000Z).
[[nodiscard]] std::string utc_now_iso8601();

/// Emergency Recovery Key formatting:
/// 32-byte key + 2-byte SHA-256 checksum prefix -> Crockford Base32 (56 chars) grouped as XXXX-XXXX-...
[[nodiscard]] std::string format_recovery_key(std::span<const uint8_t> key_bytes);
[[nodiscard]] std::optional<SecureBytes> parse_recovery_key(std::string_view formatted);

} // namespace henyali::crypto
