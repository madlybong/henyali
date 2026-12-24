#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace henyali::storage {

class IVaultStore {
public:
    virtual ~IVaultStore() = default;

    [[nodiscard]] virtual bool exists() const = 0;
    [[nodiscard]] virtual std::optional<std::vector<uint8_t>> read() const = 0;
    virtual void write_atomic(std::span<const uint8_t> data) = 0;
    virtual void remove() = 0;
};

/// Crash-safe encrypted file persistence:
/// 1. Writes to temp file in the same directory.
/// 2. Calls FlushFileBuffers (Windows) / fsync (Linux).
/// 3. Rotates previous valid file to <path>.bak.
/// 4. Atomically replaces target file via MoveFileExW / rename (+ directory fsync on Linux).
class AtomicFileStore final : public IVaultStore {
public:
    explicit AtomicFileStore(std::filesystem::path target_path, bool keep_backup = true);

    [[nodiscard]] bool exists() const override;
    [[nodiscard]] std::optional<std::vector<uint8_t>> read() const override;
    void write_atomic(std::span<const uint8_t> data) override;
    void remove() override;

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return target_path_; }
    [[nodiscard]] std::filesystem::path backup_path() const;
    [[nodiscard]] std::optional<std::vector<uint8_t>> read_backup() const;

    /// Helper for writing arbitrary small metadata/state files atomically with restrictive perms.
    static void write_file_atomic(const std::filesystem::path& path,
                                  std::span<const uint8_t> data,
                                  bool keep_backup = false);
    static std::optional<std::vector<uint8_t>> read_file(const std::filesystem::path& path);

private:
    std::filesystem::path target_path_;
    bool keep_backup_;
};

} // namespace henyali::storage
