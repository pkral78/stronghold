#pragma once

#include "types.hpp"

namespace stronghold {

int  plat_fs_open_read(const char *path);
int  plat_fs_open_write(const char *path);
i32  plat_fs_read(int fd, void *buf, u32 len);
i32  plat_fs_write(int fd, const void *buf, u32 len);
i32  plat_fs_seek(int fd, i32 offset, int whence);
i32  plat_fs_size(int fd);
void plat_fs_close(int fd);
bool plat_fs_remove(const char *path);
bool plat_fs_mkdir(const char *path);
bool plat_fs_getcwd(char *buf, u32 size);
void plat_fs_set_root(const char *dir);


} // namespace stronghold
