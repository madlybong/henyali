#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace henyali::crypto {

/// RAII container for sensitive cryptographic material (keys, passwords, plaintext).
/// - Move-only (prevents accidental secret copies).
/// - Attempts to lock backing pages in RAM (VirtualLock on Windows, mlock on Linux).
/// - Unconditionally wipes memory using OPENSSL_cleanse on destruction/reset/reallocation.
class SecureBytes {
public:
    SecureBytes() noexcept = default;
    explicit SecureBytes(size_t size);
    SecureBytes(const uint8_t* data, size_t size);
    explicit SecureBytes(std::span<const uint8_t> data);

    ~SecureBytes() noexcept;

    SecureBytes(const SecureBytes&) = delete;
    SecureBytes& operator=(const SecureBytes&) = delete;

    SecureBytes(SecureBytes&& other) noexcept;
    SecureBytes& operator=(SecureBytes&& other) noexcept;

    static SecureBytes from_string(std::string_view sv);
    static SecureBytes clone_from(std::span<const uint8_t> data);
    [[nodiscard]] SecureBytes clone() const;

    void resize(size_t new_size);
    void clear() noexcept;
    void assign(std::span<const uint8_t> data);

    [[nodiscard]] uint8_t* data() noexcept { return data_; }
    [[nodiscard]] const uint8_t* data() const noexcept { return data_; }
    [[nodiscard]] size_t size() const noexcept { return size_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

    [[nodiscard]] std::span<uint8_t> span() noexcept { return {data_, size_}; }
    [[nodiscard]] std::span<const uint8_t> span() const noexcept { return {data_, size_}; }
    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] bool constant_time_equals(std::span<const uint8_t> other) const noexcept;
    [[nodiscard]] bool constant_time_equals(const SecureBytes& other) const noexcept;

private:
    void allocate(size_t size);
    void deallocate() noexcept;

    uint8_t* data_ = nullptr;
    size_t size_ = 0;
    size_t locked_size_ = 0;
};

/// Constant-time byte slice comparison using CRYPTO_memcmp.
[[nodiscard]] bool constant_time_equal(std::span<const uint8_t> a,
                                       std::span<const uint8_t> b) noexcept;

/// Securely wipe an arbitrary mutable buffer using OPENSSL_cleanse.
void secure_wipe(void* ptr, size_t size) noexcept;

/// Securely wipe a std::string's mutable storage and clear it.
void secure_wipe_string(std::string& s) noexcept;

} // namespace henyali::crypto
