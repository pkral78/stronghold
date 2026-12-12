#pragma once

#include <cstddef>
#include <string>

#include "i_file_system.hpp"

namespace stronghold {

class HostFileSystem final : public IFileSystem {
public:
    int  open_read(const char *path) override;
    int  open_write(const char *path) override;
    i32  read(int fd, void *dst, u32 len) override;
    i32  write(int fd, const void *src, u32 len) override;
    i32  seek(int fd, i32 offset, int whence) override;
    i32  size(int fd) override;
    void close(int fd) override;
    bool remove(const char *path) override;
    bool mkdir(const char *path) override;
    bool getcwd(char *buf, u32 size) override;

    void set_root(const char *dir);

private:
    bool resolve_host_path(const char *in_path, char *out, size_t out_cap) const;

    std::string root_dir_;
};

} // namespace stronghold
