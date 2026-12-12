#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "plat_fs_host.hpp"

#include <cerrno>
#include <climits>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace stronghold {

namespace {

constexpr size_t kHostPathMax = 4096U;

char ascii_tolower(unsigned char ch)
{
    if (ch >= 'A' && ch <= 'Z') {
        return (char)(ch + ('a' - 'A'));
    }
    return (char)ch;
}

int ascii_strcasecmp(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = ascii_tolower((unsigned char)*a);
        char cb = ascii_tolower((unsigned char)*b);
        if (ca != cb) {
            return (int)(unsigned char)ca - (int)(unsigned char)cb;
        }
        a++;
        b++;
    }
    return (int)(unsigned char)ascii_tolower((unsigned char)*a) -
           (int)(unsigned char)ascii_tolower((unsigned char)*b);
}

bool append_component(char *dst, size_t cap, size_t *len, const char *comp, size_t comp_len)
{
    bool need_sep = (*len > 0U && dst[*len - 1U] != '/');
    size_t add = (need_sep ? 1U : 0U) + comp_len;

    if (*len + add >= cap) {
        return false;
    }
    if (need_sep) {
        dst[(*len)++] = '/';
    }
    std::memcpy(dst + *len, comp, comp_len);
    *len += comp_len;
    dst[*len] = '\0';
    return true;
}

bool find_case_insensitive_entry(const char *dir_path, const char *comp,
                                 char *matched, size_t matched_cap)
{
    DIR *dir = opendir(dir_path);
    struct dirent *ent;
    char ci_match[256];
    bool has_ci = false;

    if (dir == nullptr) {
        return false;
    }

    ci_match[0] = '\0';
    while ((ent = readdir(dir)) != nullptr) {
        if (std::strcmp(ent->d_name, comp) == 0) {
            size_t n = std::strlen(ent->d_name);
            if (n >= matched_cap) {
                closedir(dir);
                return false;
            }
            std::memcpy(matched, ent->d_name, n + 1U);
            closedir(dir);
            return true;
        }
        if (!has_ci && ascii_strcasecmp(ent->d_name, comp) == 0) {
            size_t n = std::strlen(ent->d_name);
            if (n < sizeof(ci_match)) {
                std::memcpy(ci_match, ent->d_name, n + 1U);
                has_ci = true;
            }
        }
    }
    closedir(dir);

    if (has_ci) {
        size_t n = std::strlen(ci_match);
        if (n >= matched_cap) {
            return false;
        }
        std::memcpy(matched, ci_match, n + 1U);
        return true;
    }
    return false;
}

} // namespace

bool HostFileSystem::resolve_host_path(const char *in_path, char *out, size_t out_cap) const
{
    char norm[kHostPathMax];
    size_t in_len;
    size_t out_len = 0;
    const char *p;

    if (in_path == nullptr || in_path[0] == '\0') {
        return false;
    }
    in_len = std::strlen(in_path);
    if (in_len >= sizeof(norm)) {
        return false;
    }
    for (size_t i = 0; i <= in_len; i++) {
        norm[i] = (in_path[i] == '\\') ? '/' : in_path[i];
    }

    if (norm[0] == '/') {
        if (out_cap < 2U) {
            return false;
        }
        out[0] = '/';
        out[1] = '\0';
        out_len = 1U;
        p = norm + 1;
    } else if (!root_dir_.empty()) {
        size_t root_len = root_dir_.size();
        if (root_len >= out_cap) {
            return false;
        }
        std::memcpy(out, root_dir_.c_str(), root_len + 1U);
        out_len = root_len;
        p = norm;
    } else {
        if (out_cap < 2U) {
            return false;
        }
        out[0] = '.';
        out[1] = '\0';
        out_len = 1U;
        p = norm;
    }

    while (*p != '\0') {
        const char *q;
        size_t comp_len;
        char comp[256];
        char matched[256];

        while (*p == '/') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        q = p;
        while (*q != '\0' && *q != '/') {
            q++;
        }
        comp_len = (size_t)(q - p);
        if (comp_len >= sizeof(comp)) {
            return false;
        }
        if (comp_len == 1U && p[0] == '.') {
            p = q;
            continue;
        }
        std::memcpy(comp, p, comp_len);
        comp[comp_len] = '\0';

        if (std::strcmp(comp, "..") != 0 &&
            find_case_insensitive_entry(out, comp, matched, sizeof(matched))) {
            if (!append_component(out, out_cap, &out_len, matched, std::strlen(matched))) {
                return false;
            }
        } else {
            if (!append_component(out, out_cap, &out_len, comp, comp_len)) {
                return false;
            }
        }
        p = q;
    }

    return true;
}

void HostFileSystem::set_root(const char *dir)
{
    if (dir == nullptr || dir[0] == '\0') {
        root_dir_.clear();
        return;
    }
    root_dir_.assign(dir);
    for (char &ch : root_dir_) {
        if (ch == '\\') {
            ch = '/';
        }
    }
    while (root_dir_.size() > 1U && root_dir_.back() == '/') {
        root_dir_.pop_back();
    }
}

int HostFileSystem::open_read(const char *path)
{
    char resolved[kHostPathMax];
    struct stat st;
    int fd;

    if (!resolve_host_path(path, resolved, sizeof(resolved))) {
        return -1;
    }
    fd = ::open(resolved, O_RDONLY);
    if (fd < 0) {
        return -1;
    }
    if (::fstat(fd, &st) != 0 || S_ISDIR(st.st_mode)) {
        ::close(fd);
        return -1;
    }
    return fd;
}

int HostFileSystem::open_write(const char *path)
{
    char resolved[kHostPathMax];

    if (!resolve_host_path(path, resolved, sizeof(resolved))) {
        return -1;
    }
    return ::open(resolved, O_RDWR | O_CREAT | O_TRUNC, 0666);
}

i32 HostFileSystem::read(int fd, void *buf, u32 len)
{
    u8 *dst = static_cast<u8 *>(buf);
    u32 total = 0;

    if (fd < 0 || buf == nullptr || len > (u32)INT32_MAX) {
        return -1;
    }
    while (total < len) {
        ssize_t n = ::read(fd, dst + total, (size_t)(len - total));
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

i32 HostFileSystem::write(int fd, const void *buf, u32 len)
{
    const u8 *src = static_cast<const u8 *>(buf);
    u32 total = 0;

    if (fd < 0 || buf == nullptr || len > (u32)INT32_MAX) {
        return -1;
    }
    while (total < len) {
        ssize_t n = ::write(fd, src + total, (size_t)(len - total));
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

i32 HostFileSystem::seek(int fd, i32 offset, int whence)
{
    if (fd < 0) {
        return -1;
    }
    off_t pos = ::lseek(fd, (off_t)offset, whence);
    if (pos < 0 || pos > (off_t)INT32_MAX) {
        return -1;
    }
    return (i32)pos;
}

i32 HostFileSystem::size(int fd)
{
    struct stat st;

    if (fd < 0) {
        return -1;
    }
    if (::fstat(fd, &st) != 0 || st.st_size < 0 || st.st_size > (off_t)INT32_MAX) {
        return -1;
    }
    return (i32)st.st_size;
}

void HostFileSystem::close(int fd)
{
    if (fd >= 0) {
        ::close(fd);
    }
}

bool HostFileSystem::remove(const char *path)
{
    char resolved[kHostPathMax];

    if (!resolve_host_path(path, resolved, sizeof(resolved))) {
        return false;
    }
    return ::unlink(resolved) == 0;
}

bool HostFileSystem::mkdir(const char *path)
{
    char resolved[kHostPathMax];

    if (!resolve_host_path(path, resolved, sizeof(resolved))) {
        return false;
    }
    return ::mkdir(resolved, 0777) == 0 || errno == EEXIST;
}

bool HostFileSystem::getcwd(char *buf, u32 size)
{
    if (buf == nullptr || size == 0U) {
        return false;
    }
    if (!root_dir_.empty()) {
        size_t len = root_dir_.size();
        if (len >= (size_t)size) {
            return false;
        }
        std::memcpy(buf, root_dir_.c_str(), len + 1U);
        return true;
    }
    return ::getcwd(buf, (size_t)size) != nullptr;
}

} // namespace stronghold
