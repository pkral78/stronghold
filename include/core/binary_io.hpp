#pragma once

/*
 * Concept-constrained binary stream readers/writers supporting both IFileSystem
 * file descriptors and in-memory byte buffers for byte-exact SAVE.000 I/O.
 */

#include <concepts>
#include <cstddef>
#include <cstring>
#include <span>
#include <type_traits>

#include "types.hpp"
#include "i_file_system.hpp"

namespace stronghold {

class BinaryReader {
public:
    BinaryReader(IFileSystem &fs, int fd) noexcept
        : fs_(&fs)
        , fd_(fd)
        , is_mem_(false)
    {
    }

    BinaryReader(const u8 *buf, size_t len) noexcept
        : buf_(buf)
        , len_(len)
        , pos_(0U)
        , is_mem_(true)
    {
    }

    [[nodiscard]] bool valid() const noexcept
    {
        return is_mem_ ? (buf_ != nullptr) : (fs_ != nullptr && fd_ >= 0);
    }

    bool read_bytes(void *dst, size_t n) noexcept
    {
        if (n == 0U) {
            return true;
        }
        if (is_mem_) {
            if (buf_ == nullptr || pos_ > len_ || n > len_ - pos_) {
                return false;
            }
            std::memcpy(dst, buf_ + pos_, n);
            pos_ += n;
            return true;
        }
        if (fs_ == nullptr || fd_ < 0) {
            return false;
        }
        return fs_->read(fd_, dst, static_cast<u32>(n)) == static_cast<i32>(n);
    }

    template <typename T>
        requires (std::is_trivially_copyable_v<T> && !std::is_const_v<T>)
    bool read(T &out) noexcept
    {
        return read_bytes(&out, sizeof(T));
    }

    template <typename T, size_t Extent>
        requires (std::is_trivially_copyable_v<T> && !std::is_const_v<T>)
    bool read_span(std::span<T, Extent> dst) noexcept
    {
        return read_bytes(dst.data(), dst.size_bytes());
    }

    template <typename T>
        requires (std::integral<T> && !std::is_const_v<T>)
    bool read_u8_as(T &out) noexcept
    {
        u8 tmp = 0U;
        if (!read(tmp)) {
            return false;
        }
        out = static_cast<T>(tmp);
        return true;
    }

private:
    IFileSystem *fs_     = nullptr;
    int          fd_     = -1;
    const u8    *buf_    = nullptr;
    size_t       len_    = 0U;
    size_t       pos_    = 0U;
    bool         is_mem_ = false;
};

class BinaryWriter {
public:
    BinaryWriter(IFileSystem &fs, int fd) noexcept
        : fs_(&fs)
        , fd_(fd)
        , is_mem_(false)
    {
    }

    BinaryWriter(u8 *buf, size_t len) noexcept
        : buf_(buf)
        , len_(len)
        , written_(0U)
        , is_mem_(true)
    {
    }

    [[nodiscard]] bool valid() const noexcept
    {
        return is_mem_ ? (buf_ != nullptr) : (fs_ != nullptr && fd_ >= 0);
    }

    [[nodiscard]] size_t bytes_written() const noexcept
    {
        return written_;
    }

    bool write_bytes(const void *src, size_t n) noexcept
    {
        if (n == 0U) {
            return true;
        }
        if (is_mem_) {
            if (buf_ == nullptr || written_ > len_ || n > len_ - written_) {
                return false;
            }
            std::memcpy(buf_ + written_, src, n);
            written_ += n;
            return true;
        }
        if (fs_ == nullptr || fd_ < 0) {
            return false;
        }
        if (fs_->write(fd_, src, static_cast<u32>(n)) == static_cast<i32>(n)) {
            written_ += n;
            return true;
        }
        return false;
    }

    template <typename T>
        requires std::is_trivially_copyable_v<T>
    bool write(const T &val) noexcept
    {
        return write_bytes(&val, sizeof(T));
    }

    template <typename T, size_t Extent>
        requires std::is_trivially_copyable_v<std::remove_const_t<T>>
    bool write_span(std::span<T, Extent> src) noexcept
    {
        return write_bytes(src.data(), src.size_bytes());
    }

    template <std::integral T>
    bool write_as_u8(T val) noexcept
    {
        const u8 tmp = static_cast<u8>(val);
        return write(tmp);
    }

private:
    IFileSystem *fs_      = nullptr;
    int          fd_      = -1;
    u8          *buf_     = nullptr;
    size_t       len_     = 0U;
    size_t       written_ = 0U;
    bool         is_mem_  = false;
};

} // namespace stronghold
