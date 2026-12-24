#include "henyali/sync/token_store.hpp"

#include "henyali/crypto/primitives.hpp"
#include "henyali/storage/atomic_file_store.hpp"

#include <nlohmann/json.hpp>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#include <dpapi.h>
#endif

namespace henyali::sync {

namespace {

constexpr std::string_view kTokenFileMagic = "HTKN";
constexpr std::string_view kTokenInfo = "henyali-token-store-v1";

crypto::SecureBytes load_or_create_host_key(const std::filesystem::path& token_path) {
    const std::filesystem::path key_path(token_path.string() + ".key");
    if (auto existing = storage::AtomicFileStore::read_file(key_path);
        existing && existing->size() == crypto::kAes256KeyBytes) {
        return crypto::SecureBytes(*existing);
    }
    auto new_key = crypto::random_secure_bytes(crypto::kAes256KeyBytes);
    storage::AtomicFileStore::write_file_atomic(key_path, new_key.span(), false);
    return new_key;
}

} // namespace

TokenStore::TokenStore(std::filesystem::path file_path,
                       std::optional<crypto::SecureBytes> linux_key)
    : file_path_(std::move(file_path)), key_(std::move(linux_key)) {}

std::string TokenStore::serialize_tokens(const GoogleTokenSet& tokens) {
    const nlohmann::json j = {
        {"access_token", tokens.access_token},
        {"refresh_token", tokens.refresh_token},
        {"id_token", tokens.id_token},
        {"expires_at_unix", tokens.expires_at_unix},
        {"scope", tokens.scope},
        {"user", {
            {"sub", tokens.user.sub},
            {"email", tokens.user.email},
            {"email_verified", tokens.user.email_verified},
            {"name", tokens.user.name},
            {"picture", tokens.user.picture},
        }},
    };
    return j.dump();
}

std::optional<GoogleTokenSet> TokenStore::deserialize_tokens(const std::string& json_str) {
    try {
        const auto j = nlohmann::json::parse(json_str, nullptr, true);
        GoogleTokenSet t;
        t.access_token = j.value("access_token", "");
        t.refresh_token = j.value("refresh_token", "");
        t.id_token = j.value("id_token", "");
        t.expires_at_unix = j.value("expires_at_unix", int64_t{0});
        t.scope = j.value("scope", "");
        if (j.contains("user")) {
            const auto& u = j.at("user");
            t.user.sub = u.value("sub", "");
            t.user.email = u.value("email", "");
            t.user.email_verified = u.value("email_verified", false);
            t.user.name = u.value("name", "");
            t.user.picture = u.value("picture", "");
        }
        return t;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

void TokenStore::save(const GoogleTokenSet& tokens) const {
    crypto::SecureBytes plain = crypto::SecureBytes::from_string(serialize_tokens(tokens));

#ifdef _WIN32
    if (!key_.has_value()) {
        DATA_BLOB in_blob{};
        in_blob.pbData = plain.data();
        in_blob.cbData = static_cast<DWORD>(plain.size());
        DATA_BLOB out_blob{};
        if (CryptProtectData(&in_blob,
                             L"Henyali OAuth Token",
                             nullptr,
                             nullptr,
                             nullptr,
                             CRYPTPROTECT_UI_FORBIDDEN,
                             &out_blob) == 0) {
            throw std::runtime_error("DPAPI CryptProtectData failed");
        }
        std::span<const uint8_t> protected_span(out_blob.pbData, out_blob.cbData);
        storage::AtomicFileStore::write_file_atomic(file_path_, protected_span, false);
        LocalFree(out_blob.pbData);
        return;
    }
#endif

    // Cross-platform / explicit key AES-256-GCM envelope
    crypto::SecureBytes master = key_ ? key_->clone() : load_or_create_host_key(file_path_);
    const auto salt = crypto::random_bytes(crypto::kDefaultSaltBytes);
    const auto iv = crypto::random_bytes(crypto::kAesGcmIvBytes);
    const crypto::SecureBytes subkey = crypto::hkdf_sha256_derive(master.span(), salt, kTokenInfo);

    std::vector<uint8_t> out;
    out.reserve(kTokenFileMagic.size() + salt.size() + iv.size() + plain.size() + crypto::kAesGcmTagBytes);
    out.insert(out.end(), kTokenFileMagic.begin(), kTokenFileMagic.end());
    out.insert(out.end(), salt.begin(), salt.end());
    out.insert(out.end(), iv.begin(), iv.end());

    const auto ct = crypto::aes256_gcm_encrypt(subkey.span(), iv, out, plain.span());
    out.insert(out.end(), ct.begin(), ct.end());
    storage::AtomicFileStore::write_file_atomic(file_path_, out, false);
}

std::optional<GoogleTokenSet> TokenStore::load() const {
    const auto raw = storage::AtomicFileStore::read_file(file_path_);
    if (!raw || raw->empty()) {
        return std::nullopt;
    }

#ifdef _WIN32
    if (!key_.has_value()) {
        DATA_BLOB in_blob{};
        in_blob.pbData = const_cast<BYTE*>(raw->data());
        in_blob.cbData = static_cast<DWORD>(raw->size());
        DATA_BLOB out_blob{};
        if (CryptUnprotectData(&in_blob,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               CRYPTPROTECT_UI_FORBIDDEN,
                               &out_blob) == 0) {
            return std::nullopt;
        }
        crypto::SecureBytes plain(out_blob.pbData, out_blob.cbData);
        crypto::secure_wipe(out_blob.pbData, out_blob.cbData);
        LocalFree(out_blob.pbData);
        return deserialize_tokens(plain.to_string());
    }
#endif

    const size_t prefix = kTokenFileMagic.size() + crypto::kDefaultSaltBytes + crypto::kAesGcmIvBytes;
    if (raw->size() < prefix + crypto::kAesGcmTagBytes) {
        return std::nullopt;
    }
    if (std::string_view(reinterpret_cast<const char*>(raw->data()), kTokenFileMagic.size()) != kTokenFileMagic) {
        return std::nullopt;
    }
    crypto::SecureBytes master = key_ ? key_->clone() : load_or_create_host_key(file_path_);
    std::span<const uint8_t> raw_span(*raw);
    const auto salt = raw_span.subspan(kTokenFileMagic.size(), crypto::kDefaultSaltBytes);
    const auto iv = raw_span.subspan(kTokenFileMagic.size() + crypto::kDefaultSaltBytes, crypto::kAesGcmIvBytes);
    const auto aad = raw_span.subspan(0, prefix);
    const auto ct = raw_span.subspan(prefix);

    const crypto::SecureBytes subkey = crypto::hkdf_sha256_derive(master.span(), salt, kTokenInfo);
    const auto plain = crypto::aes256_gcm_decrypt(subkey.span(), iv, aad, ct);
    if (!plain) {
        return std::nullopt;
    }
    return deserialize_tokens(plain->to_string());
}

void TokenStore::clear() const {
    std::error_code ec;
    std::filesystem::remove(file_path_, ec);
    std::filesystem::remove(std::filesystem::path(file_path_.string() + ".key"), ec);
}

} // namespace henyali::sync
