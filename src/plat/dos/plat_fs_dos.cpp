#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif

#include "../plat_fs.hpp"

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

namespace stronghold {

int plat_fs_open_read(const char *path)
{
    if (path == NULL || path[0] == '\0') {
        return -1;
    }
    return open(path, O_RDONLY | O_BINARY);
}

int plat_fs_open_write(const char *path)
{
    if (path == NULL || path[0] == '\0') {
        return -1;
    }
    return open(path, O_RDWR | O_CREAT | O_TRUNC | O_BINARY, 0666);
}

i32 plat_fs_read(int fd, void *buf, u32 len)
{
    u8 *dst = (u8 *)buf;
    u32 total = 0;

    if (fd < 0 || buf == NULL || len > (u32)INT32_MAX) {
        return -1;
    }
    while (total < len) {
        ssize_t n = read(fd, dst + total, (size_t)(len - total));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            break;
        }
        total += (u32)n;
    }
    return (i32)total;
}

i32 plat_fs_write(int fd, const void *buf, u32 len)
{
    const u8 *src = (const u8 *)buf;
    u32 total = 0;

    if (fd < 0 || buf == NULL || len > (u32)INT32_MAX) {
        return -1;
    }
    while (total < len) {
        ssize_t n = write(fd, src + total, (size_t)(len - total));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        total += (u32)n;
    }
    return (i32)total;
}

i32 plat_fs_seek(int fd, i32 offset, int whence)
{
    off_t pos;

    if (fd < 0) {
        return -1;
    }
    pos = lseek(fd, (off_t)offset, whence);
    if (pos < 0 || pos > (off_t)INT32_MAX) {
        return -1;
    }
    return (i32)pos;
}

i32 plat_fs_size(int fd)
{
    off_t cur;
    off_t end;

    if (fd < 0) {
        return -1;
    }
    cur = lseek(fd, 0, SEEK_CUR);
    if (cur < 0) {
        return -1;
    }
    end = lseek(fd, 0, SEEK_END);
    if (lseek(fd, cur, SEEK_SET) < 0) {
        return -1;
    }
    if (end < 0 || end > (off_t)INT32_MAX) {
        return -1;
    }
    return (i32)end;
}

void plat_fs_close(int fd)
{
    if (fd >= 0) {
        close(fd);
    }
}

bool plat_fs_remove(const char *path)
{
    if (path == NULL || path[0] == '\0') {
        return false;
    }
    return unlink(path) == 0;
}

bool plat_fs_mkdir(const char *path)
{
    if (path == NULL || path[0] == '\0') {
        return false;
    }
    return mkdir(path, 0777) == 0 || errno == EEXIST;
}

bool plat_fs_getcwd(char *buf, u32 size)
{
    if (buf == NULL || size == 0U) {
        return false;
    }
    return getcwd(buf, (size_t)size) != NULL;
}

void plat_fs_set_root(const char *dir)
{
    (void)dir;
}

} // namespace stronghold
