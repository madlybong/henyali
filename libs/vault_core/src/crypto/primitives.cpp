#include "henyali/crypto/primitives.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/kdf.h>
#include <openssl/params.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <openssl/thread.h>
#include <stdexcept>
#include <zlib.h>

namespace henyali::crypto {

namespace {

struct EvpKdfDeleter {
    void operator()(EVP_KDF* p) const noexcept { EVP_KDF_free(p); }
};
struct EvpKdfCtxDeleter {
    void operator()(EVP_KDF_CTX* p) const noexcept { EVP_KDF_CTX_free(p); }
};
struct EvpCipherCtxDeleter {
    void operator()(EVP_CIPHER_CTX* p) const noexcept { EVP_CIPHER_CTX_free(p); }
};

using EvpKdfPtr = std::unique_ptr<EVP_KDF, EvpKdfDeleter>;
using EvpKdfCtxPtr = std::unique_ptr<EVP_KDF_CTX, EvpKdfCtxDeleter>;
using EvpCipherCtxPtr = std::unique_ptr<EVP_CIPHER_CTX, EvpCipherCtxDeleter>;

constexpr std::string_view kBase64Alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr std::string_view kCrockfordAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

int base64_value(unsigned char c) noexcept {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return 26 + (c - 'a');
    }
    if (c >= '0' && c <= '9') {
        return 52 + (c - '0');
    }
    if (c == '+' || c == '-') {
        return 62;
    }
    if (c == '/' || c == '_') {
        return 63;
    }
    return -1;
}

int crockford_value(char ch) noexcept {
    const unsigned char u = static_cast<unsigned char>(std::toupper(static_cast<unsigned char>(ch)));
    if (u == 'O') {
        return 0;
    }
    if (u == 'I' || u == 'L') {
        return 1;
    }
    const auto pos = kCrockfordAlphabet.find(static_cast<char>(u));
    if (pos == std::string_view::npos) {
        return -1;
    }
    return static_cast<int>(pos);
}

std::string crockford_encode_raw(std::span<const uint8_t> bytes) {
    std::string out;
    out.reserve((bytes.size() * 8 + 4) / 5);
    uint32_t buffer = 0;
    int bits = 0;
    for (uint8_t b : bytes) {
        buffer = (buffer << 8) | b;
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            out.push_back(kCrockfordAlphabet[(buffer >> bits) & 0x1FU]);
        }
    }
    if (bits > 0) {
        out.push_back(kCrockfordAlphabet[(buffer << (5 - bits)) & 0x1FU]);
    }
    return out;
}

std::optional<std::vector<uint8_t>> crockford_decode_raw(std::string_view text) {
    std::vector<uint8_t> out;
    out.reserve((text.size() * 5) / 8);
    uint32_t buffer = 0;
    int bits = 0;
    for (char c : text) {
        const int v = crockford_value(c);
        if (v < 0) {
            return std::nullopt;
        }
        buffer = (buffer << 5) | static_cast<uint32_t>(v);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((buffer >> bits) & 0xFFU));
        }
    }
    return out;
}

} // namespace

std::vector<uint8_t> random_bytes(size_t count) {
    std::vector<uint8_t> out(count);
    if (count > 0) {
        if (count > static_cast<size_t>(INT_MAX)) {
            throw std::invalid_argument("random_bytes count exceeds INT_MAX");
        }
        if (RAND_bytes(out.data(), static_cast<int>(count)) != 1) {
            throw std::runtime_error("OpenSSL RAND_bytes failed");
        }
    }
    return out;
}

SecureBytes random_secure_bytes(size_t count) {
    SecureBytes out(count);
    if (count > 0) {
        if (count > static_cast<size_t>(INT_MAX)) {
            throw std::invalid_argument("random_secure_bytes count exceeds INT_MAX");
        }
        if (RAND_bytes(out.data(), static_cast<int>(count)) != 1) {
            throw std::runtime_error("OpenSSL RAND_bytes failed");
        }
    }
    return out;
}

SecureBytes argon2id_derive(std::string_view password,
                            std::span<const uint8_t> salt,
                            uint32_t memory_kib,
                            uint32_t iterations,
                            uint32_t parallelism,
                            size_t output_bytes) {
    if (iterations == 0 || parallelism == 0 || memory_kib < 8U * parallelism || output_bytes < 4) {
        throw std::invalid_argument("Invalid Argon2id parameters");
    }

    EvpKdfPtr kdf(EVP_KDF_fetch(nullptr, "ARGON2ID", nullptr));
    if (!kdf) {
        throw std::runtime_error("OpenSSL EVP_KDF ARGON2ID provider unavailable (requires OpenSSL 3.2+)");
    }

    EvpKdfCtxPtr kctx(EVP_KDF_CTX_new(kdf.get()));
    if (!kctx) {
        throw std::runtime_error("EVP_KDF_CTX_new failed for ARGON2ID");
    }

    // OpenSSL requires threads <= max_threads; keep threads = 1 when p == 1 to match single-threaded WASM.
    uint32_t threads = 1;
    if (parallelism > 1) {
        OSSL_set_max_threads(nullptr, parallelism);
        threads = parallelism;
    }

    // Non-const copies for OpenSSL OSSL_PARAM_construct_octet_string
    SecureBytes pw_buf = SecureBytes::from_string(password);
    std::vector<uint8_t> salt_buf(salt.begin(), salt.end());

    uint32_t memcost = memory_kib;
    uint32_t iter = iterations;
    uint32_t lanes = parallelism;
    int early_clean = 1;

    std::array<OSSL_PARAM, 7> params = {
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_PASSWORD, pw_buf.data(), pw_buf.size()),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, salt_buf.data(), salt_buf.size()),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_MEMCOST, &memcost),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ITER, &iter),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_LANES, &lanes),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_THREADS, &threads),
        OSSL_PARAM_construct_end(),
    };

    // Suppress unused variable if early_clean isn't passed (kept for clarity)
    (void)early_clean;

    SecureBytes derived(output_bytes);
    if (EVP_KDF_derive(kctx.get(), derived.data(), derived.size(), params.data()) != 1) {
        throw std::runtime_error("OpenSSL Argon2id EVP_KDF_derive failed");
    }
    return derived;
}

SecureBytes pbkdf2_sha256_derive(std::string_view password,
                                 std::span<const uint8_t> salt,
                                 uint32_t iterations,
                                 size_t output_bytes) {
    if (iterations == 0 || output_bytes == 0) {
        throw std::invalid_argument("Invalid PBKDF2-SHA256 parameters");
    }
    if (password.size() > static_cast<size_t>(INT_MAX) || salt.size() > static_cast<size_t>(INT_MAX) ||
        iterations > static_cast<uint32_t>(INT_MAX) || output_bytes > static_cast<size_t>(INT_MAX)) {
        throw std::invalid_argument("PBKDF2 parameter exceeds OpenSSL int limit");
    }
    SecureBytes derived(output_bytes);
    if (PKCS5_PBKDF2_HMAC(password.data(),
                          static_cast<int>(password.size()),
                          salt.data(),
                          static_cast<int>(salt.size()),
                          static_cast<int>(iterations),
                          EVP_sha256(),
                          static_cast<int>(output_bytes),
                          derived.data()) != 1) {
        throw std::runtime_error("PKCS5_PBKDF2_HMAC failed");
    }
    return derived;
}

SecureBytes hkdf_sha256_derive(std::span<const uint8_t> ikm,
                               std::span<const uint8_t> salt,
                               std::string_view info,
                               size_t output_bytes) {
    if (output_bytes == 0) {
        throw std::invalid_argument("HKDF output_bytes must be > 0");
    }
    EvpKdfPtr kdf(EVP_KDF_fetch(nullptr, "HKDF", nullptr));
    if (!kdf) {
        throw std::runtime_error("OpenSSL EVP_KDF HKDF unavailable");
    }
    EvpKdfCtxPtr kctx(EVP_KDF_CTX_new(kdf.get()));
    if (!kctx) {
        throw std::runtime_error("EVP_KDF_CTX_new failed for HKDF");
    }

    char digest_name[] = "SHA256";
    SecureBytes ikm_buf = SecureBytes::clone_from(ikm);
    std::vector<uint8_t> salt_buf(salt.begin(), salt.end());
    std::vector<uint8_t> info_buf(info.begin(), info.end());

    std::array<OSSL_PARAM, 5> params = {
        OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, digest_name, 0),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_KEY, ikm_buf.data(), ikm_buf.size()),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, salt_buf.data(), salt_buf.size()),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_INFO, info_buf.data(), info_buf.size()),
        OSSL_PARAM_construct_end(),
    };

    SecureBytes derived(output_bytes);
    if (EVP_KDF_derive(kctx.get(), derived.data(), derived.size(), params.data()) != 1) {
        throw std::runtime_error("OpenSSL HKDF EVP_KDF_derive failed");
    }
    return derived;
}

std::vector<uint8_t> aes256_gcm_encrypt(std::span<const uint8_t> key,
                                        std::span<const uint8_t> iv,
                                        std::span<const uint8_t> aad,
                                        std::span<const uint8_t> plaintext) {
    if (key.size() != kAes256KeyBytes) {
        throw std::invalid_argument("AES-256-GCM key must be 32 bytes");
    }
    if (iv.size() != kAesGcmIvBytes) {
        throw std::invalid_argument("AES-256-GCM IV must be 12 bytes");
    }

    EvpCipherCtxPtr ctx(EVP_CIPHER_CTX_new());
    if (!ctx) {
        throw std::runtime_error("EVP_CIPHER_CTX_new failed");
    }
    if (EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) {
        throw std::runtime_error("EVP_EncryptInit_ex failed");
    }
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(iv.size()), nullptr) != 1) {
        throw std::runtime_error("EVP_CTRL_GCM_SET_IVLEN failed");
    }
    if (EVP_EncryptInit_ex(ctx.get(), nullptr, nullptr, key.data(), iv.data()) != 1) {
        throw std::runtime_error("EVP_EncryptInit_ex key/iv failed");
    }

    int len = 0;
    if (!aad.empty()) {
        if (EVP_EncryptUpdate(ctx.get(), nullptr, &len, aad.data(), static_cast<int>(aad.size())) != 1) {
            throw std::runtime_error("EVP_EncryptUpdate AAD failed");
        }
    }

    std::vector<uint8_t> out(plaintext.size() + kAesGcmTagBytes);
    if (!plaintext.empty()) {
        if (EVP_EncryptUpdate(ctx.get(), out.data(), &len, plaintext.data(), static_cast<int>(plaintext.size())) != 1) {
            throw std::runtime_error("EVP_EncryptUpdate plaintext failed");
        }
    }
    const size_t ciphertext_len = static_cast<size_t>(len);

    if (EVP_EncryptFinal_ex(ctx.get(), out.data() + ciphertext_len, &len) != 1) {
        throw std::runtime_error("EVP_EncryptFinal_ex failed");
    }
    const size_t total_ct_len = ciphertext_len + static_cast<size_t>(len);

    if (EVP_CIPHER_CTX_ctrl(ctx.get(),
                            EVP_CTRL_GCM_GET_TAG,
                            static_cast<int>(kAesGcmTagBytes),
                            out.data() + total_ct_len) != 1) {
        throw std::runtime_error("EVP_CTRL_GCM_GET_TAG failed");
    }

    out.resize(total_ct_len + kAesGcmTagBytes);
    return out;
}

std::optional<SecureBytes> aes256_gcm_decrypt(std::span<const uint8_t> key,
                                              std::span<const uint8_t> iv,
                                              std::span<const uint8_t> aad,
                                              std::span<const uint8_t> ciphertext_with_tag) {
    if (key.size() != kAes256KeyBytes || iv.size() != kAesGcmIvBytes) {
        return std::nullopt;
    }
    if (ciphertext_with_tag.size() < kAesGcmTagBytes) {
        return std::nullopt;
    }

    const size_t ct_len = ciphertext_with_tag.size() - kAesGcmTagBytes;
    const uint8_t* ct_ptr = ciphertext_with_tag.data();
    std::array<uint8_t, kAesGcmTagBytes> tag{};
    std::memcpy(tag.data(), ct_ptr + ct_len, kAesGcmTagBytes);

    EvpCipherCtxPtr ctx(EVP_CIPHER_CTX_new());
    if (!ctx) {
        return std::nullopt;
    }
    if (EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) {
        return std::nullopt;
    }
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(iv.size()), nullptr) != 1) {
        return std::nullopt;
    }
    if (EVP_DecryptInit_ex(ctx.get(), nullptr, nullptr, key.data(), iv.data()) != 1) {
        return std::nullopt;
    }

    int len = 0;
    if (!aad.empty()) {
        if (EVP_DecryptUpdate(ctx.get(), nullptr, &len, aad.data(), static_cast<int>(aad.size())) != 1) {
            return std::nullopt;
        }
    }

    SecureBytes plaintext(ct_len);
    size_t out_len = 0;
    if (ct_len > 0) {
        if (EVP_DecryptUpdate(ctx.get(), plaintext.data(), &len, ct_ptr, static_cast<int>(ct_len)) != 1) {
            return std::nullopt;
        }
        out_len = static_cast<size_t>(len);
    }

    if (EVP_CIPHER_CTX_ctrl(ctx.get(),
                            EVP_CTRL_GCM_SET_TAG,
                            static_cast<int>(kAesGcmTagBytes),
                            tag.data()) != 1) {
        return std::nullopt;
    }

    if (EVP_DecryptFinal_ex(ctx.get(), plaintext.data() + out_len, &len) <= 0) {
        return std::nullopt;
    }
    plaintext.resize(out_len + static_cast<size_t>(len));
    return plaintext;
}

std::vector<uint8_t> sha256(std::span<const uint8_t> data) {
    std::vector<uint8_t> digest(SHA256_DIGEST_LENGTH);
    SHA256(data.data(), data.size(), digest.data());
    return digest;
}

std::vector<uint8_t> gzip_compress(std::span<const uint8_t> input) {
    z_stream zs{};
    if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        throw std::runtime_error("zlib deflateInit2 failed");
    }

    struct ZStreamGuard {
        z_stream* s;
        ~ZStreamGuard() { deflateEnd(s); }
    } guard{&zs};

    zs.next_in = const_cast<Bytef*>(input.data());
    zs.avail_in = static_cast<uInt>(input.size());

    std::vector<uint8_t> out;
    out.resize(deflateBound(&zs, static_cast<uLong>(input.size())));

    zs.next_out = out.data();
    zs.avail_out = static_cast<uInt>(out.size());

    const int ret = deflate(&zs, Z_FINISH);
    if (ret != Z_STREAM_END) {
        throw std::runtime_error("zlib deflate failed");
    }
    out.resize(zs.total_out);
    return out;
}

SecureBytes gzip_decompress(std::span<const uint8_t> input, size_t max_output_bytes) {
    if (input.empty()) {
        throw std::runtime_error("gzip_decompress received empty input");
    }

    z_stream zs{};
    if (inflateInit2(&zs, 15 + 16) != Z_OK) {
        throw std::runtime_error("zlib inflateInit2 failed");
    }

    struct ZStreamGuard {
        z_stream* s;
        ~ZStreamGuard() { inflateEnd(s); }
    } guard{&zs};

    zs.next_in = const_cast<Bytef*>(input.data());
    zs.avail_in = static_cast<uInt>(input.size());

    constexpr size_t kChunkSize = 32 * 1024;
    std::vector<uint8_t> chunk(kChunkSize);
    std::vector<uint8_t> accumulated;
    accumulated.reserve(std::min(input.size() * 3, max_output_bytes));

    int ret = Z_OK;
    do {
        zs.next_out = chunk.data();
        zs.avail_out = static_cast<uInt>(chunk.size());
        ret = inflate(&zs, 0);

        if (ret != Z_OK && ret != Z_STREAM_END) {
            secure_wipe(chunk.data(), chunk.size());
            secure_wipe(accumulated.data(), accumulated.size());
            throw std::runtime_error("zlib inflate failed: corrupted gzip payload");
        }

        const size_t produced = chunk.size() - zs.avail_out;
        if (accumulated.size() + produced > max_output_bytes) {
            secure_wipe(chunk.data(), chunk.size());
            secure_wipe(accumulated.data(), accumulated.size());
            throw std::runtime_error("gzip payload exceeded maximum decompressed size limit");
        }
        accumulated.insert(accumulated.end(), chunk.begin(), chunk.begin() + static_cast<ptrdiff_t>(produced));
    } while (ret != Z_STREAM_END);

    SecureBytes result(accumulated);
    secure_wipe(chunk.data(), chunk.size());
    secure_wipe(accumulated.data(), accumulated.size());
    return result;
}

std::string base64_encode(std::span<const uint8_t> data) {
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < data.size()) {
        const uint32_t n = (static_cast<uint32_t>(data[i]) << 16) |
                           (static_cast<uint32_t>(data[i + 1]) << 8) |
                           static_cast<uint32_t>(data[i + 2]);
        out.push_back(kBase64Alphabet[(n >> 18) & 0x3FU]);
        out.push_back(kBase64Alphabet[(n >> 12) & 0x3FU]);
        out.push_back(kBase64Alphabet[(n >> 6) & 0x3FU]);
        out.push_back(kBase64Alphabet[n & 0x3FU]);
        i += 3;
    }
    const size_t rem = data.size() - i;
    if (rem == 1) {
        const uint32_t n = static_cast<uint32_t>(data[i]) << 16;
        out.push_back(kBase64Alphabet[(n >> 18) & 0x3FU]);
        out.push_back(kBase64Alphabet[(n >> 12) & 0x3FU]);
        out.push_back('=');
        out.push_back('=');
    } else if (rem == 2) {
        const uint32_t n = (static_cast<uint32_t>(data[i]) << 16) |
                           (static_cast<uint32_t>(data[i + 1]) << 8);
        out.push_back(kBase64Alphabet[(n >> 18) & 0x3FU]);
        out.push_back(kBase64Alphabet[(n >> 12) & 0x3FU]);
        out.push_back(kBase64Alphabet[(n >> 6) & 0x3FU]);
        out.push_back('=');
    }
    return out;
}

std::vector<uint8_t> base64_decode(std::string_view encoded) {
    std::vector<uint8_t> out;
    out.reserve((encoded.size() / 4) * 3);
    uint32_t buf = 0;
    int bits = 0;
    for (char ch : encoded) {
        if (std::isspace(static_cast<unsigned char>(ch)) || ch == '=') {
            continue;
        }
        const int v = base64_value(static_cast<unsigned char>(ch));
        if (v < 0) {
            throw std::invalid_argument("Invalid base64 character");
        }
        buf = (buf << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((buf >> bits) & 0xFFU));
        }
    }
    return out;
}

std::string base64url_encode(std::span<const uint8_t> data) {
    std::string b64 = base64_encode(data);
    for (char& c : b64) {
        if (c == '+') {
            c = '-';
        } else if (c == '/') {
            c = '_';
        }
    }
    while (!b64.empty() && b64.back() == '=') {
        b64.pop_back();
    }
    return b64;
}

std::vector<uint8_t> base64url_decode(std::string_view encoded) {
    return base64_decode(encoded);
}

std::string hex_encode(std::span<const uint8_t> data) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(data.size() * 2);
    for (uint8_t b : data) {
        out.push_back(kHex[(b >> 4) & 0x0FU]);
        out.push_back(kHex[b & 0x0FU]);
    }
    return out;
}

std::vector<uint8_t> hex_decode(std::string_view hex) {
    if (hex.size() % 2 != 0) {
        throw std::invalid_argument("Hex string length must be even");
    }
    auto nibble = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') {
            return static_cast<uint8_t>(c - '0');
        }
        if (c >= 'a' && c <= 'f') {
            return static_cast<uint8_t>(10 + (c - 'a'));
        }
        if (c >= 'A' && c <= 'F') {
            return static_cast<uint8_t>(10 + (c - 'A'));
        }
        throw std::invalid_argument("Invalid hex character");
    };
    std::vector<uint8_t> out;
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        out.push_back(static_cast<uint8_t>((nibble(hex[i]) << 4) | nibble(hex[i + 1])));
    }
    return out;
}

std::string generate_uuid_v4() {
    auto b = random_bytes(16);
    b[6] = static_cast<uint8_t>((b[6] & 0x0FU) | 0x40U); // version 4
    b[8] = static_cast<uint8_t>((b[8] & 0x3FU) | 0x80U); // RFC 4122 variant
    char buf[37]{};
    std::snprintf(buf,
                  sizeof(buf),
                  "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                  b[0], b[1], b[2], b[3],
                  b[4], b[5],
                  b[6], b[7],
                  b[8], b[9],
                  b[10], b[11], b[12], b[13], b[14], b[15]);
    return std::string(buf);
}

std::string utc_now_iso8601() {
    const auto now = std::chrono::system_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm utc_tm{};
#ifdef _WIN32
    gmtime_s(&utc_tm, &t);
#else
    gmtime_r(&t, &utc_tm);
#endif
    char buf[32]{};
    std::snprintf(buf,
                  sizeof(buf),
                  "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
                  utc_tm.tm_year + 1900,
                  utc_tm.tm_mon + 1,
                  utc_tm.tm_mday,
                  utc_tm.tm_hour,
                  utc_tm.tm_min,
                  utc_tm.tm_sec,
                  static_cast<int>(ms.count()));
    return std::string(buf);
}

std::string format_recovery_key(std::span<const uint8_t> key_bytes) {
    if (key_bytes.size() != kRecoveryKeyBytes) {
        throw std::invalid_argument("Recovery key must be 32 bytes");
    }
    const auto digest = sha256(key_bytes);
    // 32 bytes key + 2 bytes checksum = 34 bytes -> 55 Crockford chars, pad with leading check?
    // Even cleaner: 32 bytes (256 bits) -> 52 Crockford chars + 20-bit checksum? No, use exact 35 bytes?
    // Plan spec: 32 bytes raw + 2 bytes checksum = 34 bytes -> 55 chars, let's encode 32 bytes (52 chars) +
    // 4-char checksum from sha256(key_bytes)[0..2] encoded? Wait: 4 Crockford chars = 20 bits!
    // Exact byte-clean scheme: 32 bytes -> 52 chars (with 4 trailing zero bits), then 4 chars of
    // first 20 bits of SHA-256(key_bytes) -> 56 chars (14 groups of 4)!
    std::array<uint8_t, 3> csum_bytes = {digest[0], digest[1], static_cast<uint8_t>(digest[2] & 0xF0U)};
    const std::string key_b32 = crockford_encode_raw(key_bytes);       // 52 chars
    const std::string csum_b32 = crockford_encode_raw(csum_bytes).substr(0, 4); // 4 chars (20 bits)
    const std::string combined = key_b32 + csum_b32;                   // 56 chars

    std::string grouped;
    grouped.reserve(combined.size() + 13);
    for (size_t i = 0; i < combined.size(); ++i) {
        if (i > 0 && i % 4 == 0) {
            grouped.push_back('-');
        }
        grouped.push_back(combined[i]);
    }
    return grouped;
}

std::optional<SecureBytes> parse_recovery_key(std::string_view formatted) {
    std::string clean;
    clean.reserve(56);
    for (char c : formatted) {
        if (c == '-' || std::isspace(static_cast<unsigned char>(c))) {
            continue;
        }
        clean.push_back(c);
    }
    if (clean.size() != 56) {
        return std::nullopt;
    }
    const std::string_view key_b32(clean.data(), 52);
    const std::string_view csum_b32(clean.data() + 52, 4);

    const auto decoded = crockford_decode_raw(key_b32);
    if (!decoded || decoded->size() != kRecoveryKeyBytes) {
        return std::nullopt;
    }
    const auto digest = sha256(*decoded);
    std::array<uint8_t, 3> expected_bytes = {digest[0], digest[1], static_cast<uint8_t>(digest[2] & 0xF0U)};
    const std::string expected_csum = crockford_encode_raw(expected_bytes).substr(0, 4);

    std::string norm_csum;
    norm_csum.reserve(4);
    for (char c : csum_b32) {
        const int v = crockford_value(c);
        if (v < 0) {
            return std::nullopt;
        }
        norm_csum.push_back(kCrockfordAlphabet[static_cast<size_t>(v)]);
    }

    if (!constant_time_equal(
            {reinterpret_cast<const uint8_t*>(norm_csum.data()), norm_csum.size()},
            {reinterpret_cast<const uint8_t*>(expected_csum.data()), expected_csum.size()})) {
        return std::nullopt;
    }
    return SecureBytes(*decoded);
}

} // namespace henyali::crypto
