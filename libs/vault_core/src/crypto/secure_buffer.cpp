#include "henyali/crypto/secure_buffer.hpp"

#include <cstring>
#include <new>
#include <openssl/crypto.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif

namespace henyali::crypto {

namespace {

void lock_memory(void* ptr, size_t size, size_t& out_locked) noexcept {
    out_locked = 0;
    if (ptr == nullptr || size == 0) {
        return;
    }
#ifdef _WIN32
    if (VirtualLock(ptr, size) != 0) {
        out_locked = size;
    }
#else
    if (mlock(ptr, size) == 0) {
        out_locked = size;
    }
#endif
}

void unlock_memory(void* ptr, size_t locked_size) noexcept {
    if (ptr == nullptr || locked_size == 0) {
        return;
    }
#ifdef _WIN32
    VirtualUnlock(ptr, locked_size);
#else
    munlock(ptr, locked_size);
#endif
}

} // namespace

void secure_wipe(void* ptr, size_t size) noexcept {
    if (ptr != nullptr && size > 0) {
        OPENSSL_cleanse(ptr, size);
    }
}

void secure_wipe_string(std::string& s) noexcept {
    if (!s.empty()) {
        OPENSSL_cleanse(s.data(), s.size());
        s.clear();
    }
}

bool constant_time_equal(std::span<const uint8_t> a, std::span<const uint8_t> b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    if (a.empty()) {
        return true;
    }
    return CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0;
}

SecureBytes::SecureBytes(size_t size) {
    allocate(size);
}

SecureBytes::SecureBytes(const uint8_t* data, size_t size) {
    if (size > 0) {
        allocate(size);
        std::memcpy(data_, data, size);
    }
}

SecureBytes::SecureBytes(std::span<const uint8_t> data) : SecureBytes(data.data(), data.size()) {}

SecureBytes::~SecureBytes() noexcept {
    deallocate();
}

SecureBytes::SecureBytes(SecureBytes&& other) noexcept
    : data_(other.data_), size_(other.size_), locked_size_(other.locked_size_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.locked_size_ = 0;
}

SecureBytes& SecureBytes::operator=(SecureBytes&& other) noexcept {
    if (this != &other) {
        deallocate();
        data_ = other.data_;
        size_ = other.size_;
        locked_size_ = other.locked_size_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.locked_size_ = 0;
    }
    return *this;
}

SecureBytes SecureBytes::from_string(std::string_view sv) {
    SecureBytes out(sv.size());
    if (!sv.empty()) {
        std::memcpy(out.data_, sv.data(), sv.size());
    }
    return out;
}

SecureBytes SecureBytes::clone_from(std::span<const uint8_t> data) {
    return SecureBytes(data);
}

SecureBytes SecureBytes::clone() const {
    return SecureBytes(data_, size_);
}

void SecureBytes::allocate(size_t size) {
    if (size == 0) {
        data_ = nullptr;
        size_ = 0;
        locked_size_ = 0;
        return;
    }
    data_ = static_cast<uint8_t*>(OPENSSL_zalloc(size));
    if (data_ == nullptr) {
        throw std::bad_alloc();
    }
    size_ = size;
    lock_memory(data_, size_, locked_size_);
}

void SecureBytes::deallocate() noexcept {
    if (data_ != nullptr) {
        OPENSSL_cleanse(data_, size_);
        unlock_memory(data_, locked_size_);
        OPENSSL_free(data_);
        data_ = nullptr;
        size_ = 0;
        locked_size_ = 0;
    }
}

void SecureBytes::resize(size_t new_size) {
    if (new_size == size_) {
        return;
    }
    SecureBytes next(new_size);
    const size_t copy_len = (new_size < size_) ? new_size : size_;
    if (copy_len > 0) {
        std::memcpy(next.data_, data_, copy_len);
    }
    *this = std::move(next);
}

void SecureBytes::clear() noexcept {
    deallocate();
}

void SecureBytes::assign(std::span<const uint8_t> data) {
    SecureBytes next(data);
    *this = std::move(next);
}

std::string SecureBytes::to_string() const {
    if (size_ == 0) {
        return {};
    }
    return std::string(reinterpret_cast<const char*>(data_), size_);
}

bool SecureBytes::constant_time_equals(std::span<const uint8_t> other) const noexcept {
    return constant_time_equal(span(), other);
}

bool SecureBytes::constant_time_equals(const SecureBytes& other) const noexcept {
    return constant_time_equal(span(), other.span());
}

} // namespace henyali::crypto
