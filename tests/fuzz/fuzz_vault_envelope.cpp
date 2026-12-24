#include "henyali/crypto/vault_envelope.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    try {
        std::span<const uint8_t> span(data, size);
        (void)henyali::crypto::parse_header(span);
        (void)henyali::crypto::unlock_with_password(span, "fuzz-password");
    } catch (const std::exception&) {
        // Expected on malformed untrusted inputs
    }
    return 0;
}
