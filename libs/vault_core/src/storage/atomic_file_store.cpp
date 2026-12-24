#include "henyali/storage/atomic_file_store.hpp"

#include "henyali/crypto/primitives.hpp"

#include <fstream>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace henyali::storage {

namespace {

void write_and_sync(const std::filesystem::path& tmp_path, std::span<const uint8_t> data) {
#ifdef _WIN32
    HANDLE h = CreateFileW(tmp_path.c_str(),
                           GENERIC_WRITE,
                           0,
                           nullptr,
                           CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("CreateFileW failed for atomic write");
    }
    struct HandleGuard {
        HANDLE handle;
        ~HandleGuard() { CloseHandle(handle); }
    } guard{h};

    size_t written_total = 0;
    while (written_total < data.size()) {
        const DWORD chunk = static_cast<DWORD>(
            std::min<size_t>(data.size() - written_total, 64ULL * 1024ULL * 1024ULL));
        DWORD written = 0;
        if (WriteFile(h, data.data() + written_total, chunk, &written, nullptr) == 0 || written != chunk) {
            throw std::runtime_error("WriteFile failed for atomic write");
        }
        written_total += written;
    }
    if (FlushFileBuffers(h) == 0) {
        throw std::runtime_error("FlushFileBuffers failed for atomic write");
    }
#else
    const int fd = ::open(tmp_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        throw std::runtime_error("open failed for atomic write: " + tmp_path.string());
    }
    struct FdGuard {
        int f;
        ~FdGuard() { ::close(f); }
    } guard{fd};

    size_t written_total = 0;
    while (written_total < data.size()) {
        const ssize_t n = ::write(fd, data.data() + written_total, data.size() - written_total);
        if (n <= 0) {
            throw std::runtime_error("write failed for atomic write");
        }
        written_total += static_cast<size_t>(n);
    }
    if (::fsync(fd) != 0) {
        throw std::runtime_error("fsync failed for atomic write");
    }
#endif
}

void atomic_replace(const std::filesystem::path& tmp_path, const std::filesystem::path& target_path) {
#ifdef _WIN32
    if (MoveFileExW(tmp_path.c_str(),
                    target_path.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == 0) {
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);
        throw std::runtime_error("MoveFileExW failed for atomic replace");
    }
#else
    if (::rename(tmp_path.c_str(), target_path.c_str()) != 0) {
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);
        throw std::runtime_error("rename failed for atomic replace");
    }
    // fsync parent directory for crash durability
    const auto parent = target_path.parent_path();
    const int dir_fd = ::open(parent.empty() ? "." : parent.c_str(), O_RDONLY | O_DIRECTORY);
    if (dir_fd >= 0) {
        ::fsync(dir_fd);
        ::close(dir_fd);
    }
#endif
}

} // namespace

AtomicFileStore::AtomicFileStore(std::filesystem::path target_path, bool keep_backup)
    : target_path_(std::move(target_path)), keep_backup_(keep_backup) {}

bool AtomicFileStore::exists() const {
    std::error_code ec;
    return std::filesystem::exists(target_path_, ec) && std::filesystem::is_regular_file(target_path_, ec);
}

std::filesystem::path AtomicFileStore::backup_path() const {
    return std::filesystem::path(target_path_.string() + ".bak");
}

std::optional<std::vector<uint8_t>> AtomicFileStore::read_file(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || !std::filesystem::is_regular_file(path, ec)) {
        return std::nullopt;
    }
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec) {
        return std::nullopt;
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        return std::nullopt;
    }
    std::vector<uint8_t> buf(sz);
    if (sz > 0) {
        ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(sz));
        if (!ifs) {
            return std::nullopt;
        }
    }
    return buf;
}

std::optional<std::vector<uint8_t>> AtomicFileStore::read() const {
    return read_file(target_path_);
}

std::optional<std::vector<uint8_t>> AtomicFileStore::read_backup() const {
    return read_file(backup_path());
}

void AtomicFileStore::write_file_atomic(const std::filesystem::path& path,
                                        std::span<const uint8_t> data,
                                        bool keep_backup) {
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            throw std::runtime_error("Failed to create parent directory: " + parent.string());
        }
    }

    if (keep_backup && std::filesystem::exists(path)) {
        const auto bak = std::filesystem::path(path.string() + ".bak");
        std::error_code ec;
        std::filesystem::copy_file(path, bak, std::filesystem::copy_options::overwrite_existing, ec);
#ifndef _WIN32
        if (!ec) {
            ::chmod(bak.c_str(), 0600);
        }
#endif
    }

    const auto rand_suffix = crypto::hex_encode(crypto::random_bytes(6));
    const std::filesystem::path tmp_path(path.string() + ".tmp." + rand_suffix);
    try {
        write_and_sync(tmp_path, data);
        atomic_replace(tmp_path, path);
    } catch (...) {
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);
        throw;
    }
}

void AtomicFileStore::write_atomic(std::span<const uint8_t> data) {
    write_file_atomic(target_path_, data, keep_backup_);
}

void AtomicFileStore::remove() {
    std::error_code ec;
    std::filesystem::remove(target_path_, ec);
    std::filesystem::remove(backup_path(), ec);
}

} // namespace henyali::storage
