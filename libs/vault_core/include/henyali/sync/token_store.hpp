#pragma once

#include "henyali/crypto/secure_buffer.hpp"
#include "henyali/sync/google_oauth.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace henyali::sync {

/// Secure encrypted storage for Google OAuth refresh/access tokens.
/// - Windows: DPAPI (CryptProtectData / CryptUnprotectData, CRYPTPROTECT_UI_FORBIDDEN) -> auth.dpapi
/// - Linux:   AES-256-GCM encrypted file (chmod 0600) keyed via 32-byte key from systemd-creds
///            ($CREDENTIALS_DIRECTORY/token_key) or a 0600 host key file.
class TokenStore {
public:
    explicit TokenStore(std::filesystem::path file_path,
                        std::optional<crypto::SecureBytes> linux_key = std::nullopt);

    void save(const GoogleTokenSet& tokens) const;
    [[nodiscard]] std::optional<GoogleTokenSet> load() const;
    void clear() const;

    [[nodiscard]] static std::string serialize_tokens(const GoogleTokenSet& tokens);
    [[nodiscard]] static std::optional<GoogleTokenSet> deserialize_tokens(const std::string& json_str);

private:
    std::filesystem::path file_path_;
    std::optional<crypto::SecureBytes> key_;
};

} // namespace henyali::sync
