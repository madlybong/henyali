#pragma once

#include "henyali/crypto/secure_buffer.hpp"
#include "henyali/crypto/vault_envelope.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace henyali::security {

/// Extension point for Phase 2 platform & hardware security key slots.
/// Implementations wrap/unwrap the same 256-bit vault DEK without requiring any vault migration:
/// - "win_hello_webauthn_prf": Win32 webauthn.h + WEBAUTHN_HMAC_SECRET_SALT (Windows Hello / FIDO2)
/// - "win_tpm2_ncrypt":        Windows CNG ncrypt.h Microsoft Platform Crypto Provider (TPM 2.0)
/// - "linux_fido2_prf":        libfido2 CTAP2 hmac-secret
/// - "linux_tpm2":             tss2-esys TPM 2.0 sealed key
/// - "pkcs11_hsm":             PKCS#11 smartcards / enterprise HSMs
class IKeySlotProvider {
public:
    virtual ~IKeySlotProvider() = default;

    [[nodiscard]] virtual std::string_view slot_type() const noexcept = 0;
    [[nodiscard]] virtual bool is_available() const noexcept = 0;

    [[nodiscard]] virtual crypto::KeySlot enroll(std::string_view vault_id,
                                                 std::span<const uint8_t> dek,
                                                 std::string_view label) = 0;

    [[nodiscard]] virtual std::optional<crypto::SecureBytes> unwrap(
        std::string_view vault_id,
        const crypto::KeySlot& slot) = 0;
};

} // namespace henyali::security
