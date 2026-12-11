#pragma once

#include "types.hpp"

namespace stronghold {

class IFileSystem {
public:
    virtual ~IFileSystem() = default;
    virtual int  open_read(const char *path) = 0;
    virtual int  open_write(const char *path) = 0;
    virtual i32  read(int fd, void *dst, u32 len) = 0;
    virtual i32  write(int fd, const void *src, u32 len) = 0;
    virtual i32  seek(int fd, i32 offset, int whence) = 0;
    virtual i32  size(int fd) = 0;
    virtual void close(int fd) = 0;
    virtual bool remove(const char *path) = 0;
    virtual bool mkdir(const char *path) = 0;
    virtual bool getcwd(char *buf, u32 size) = 0;
};

} // namespace stronghold
