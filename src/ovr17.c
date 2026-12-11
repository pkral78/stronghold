/*
 * OVR_17: Flat-memory file I/O, in-RAM STRONG.DAT image, directory parser,
 *         allocator, temp string ring, and resource access.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "plat_fs.h"
#include "strong.h"
#include "globals.h"

#define FILE_TABLE_COUNT 544

static u32 read_u32_le(const u8 *p)
{
    return (u32)p[0] |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

static u32 range_avail_bytes(const void *ptr, const u8 *buf, u32 buf_size)
{
    uintptr_t p;
    uintptr_t base;

    if (ptr == NULL || buf == NULL || buf_size == 0U) {
        return 0U;
    }
    p = (uintptr_t)ptr;
    base = (uintptr_t)buf;
    if (p >= base && p < base + (uintptr_t)buf_size) {
        return buf_size - (u32)(p - base);
    }
    return 0U;
}

static u32 non_heap_avail_bytes(const void *ptr)
{
    u32 avail;

    avail = range_avail_bytes(ptr, g_scratch_fb, (u32)sizeof(g_scratch_fb));
    if (avail != 0U) {
        return avail;
    }
    avail = range_avail_bytes(ptr, g_screen_fb, (u32)sizeof(g_screen_fb));
    if (avail != 0U) {
        return avail;
    }
    return range_avail_bytes(ptr, g_dat_image, g_dat_image_size);
}

int ovr17_open_file(i16 file_id)
{
    if (file_id < 0 || file_id >= FILE_TABLE_COUNT) {
        return -1;
    }
    if (file_id == 0 && g_dat_image != NULL) {
        g_file_handles[0] = -1;
        g_file_sizes[0] = g_dat_image_size;
        g_file_pos[0] = 0U;
        return 0;
    }
    if (g_file_handles[file_id] >= 0) {
        plat_fs_close(g_file_handles[file_id]);
        g_file_handles[file_id] = -1;
    }
    g_file_handles[file_id] = plat_fs_open_read(g_file_names[file_id]);
    g_file_pos[file_id] = 0U;
    if (g_file_handles[file_id] >= 0 &&
        (g_file_sizes[file_id] == 0U || g_file_sizes[file_id] == 0x7FFFFFFFUL)) {
        i32 sz = plat_fs_size(g_file_handles[file_id]);
        g_file_sizes[file_id] = (sz > 0) ? (u32)sz : 0U;
    }
    return (int)file_id;
}

void ovr17_close_file(i16 file_id)
{
    if (file_id < 0 || file_id >= FILE_TABLE_COUNT) {
        return;
    }
    if (file_id == 0 && g_dat_image != NULL) {
        g_file_handles[0] = -1;
        return;
    }
    if (g_file_handles[file_id] >= 0) {
        plat_fs_close(g_file_handles[file_id]);
        g_file_handles[file_id] = -1;
    }
}

u32 ovr17_read_file(i16 file_id, void *buf, u32 count)
{
    u32 orig_count = count;
    u32 avail;
    u32 to_copy;
    u32 rem;
    u8 *dst;

    if (file_id < 0 || file_id >= FILE_TABLE_COUNT || buf == NULL) {
        return orig_count;
    }
    if (count == 0U) {
        return 0U;
    }

    if (file_id == 0 && g_dat_image != NULL) {
        if (g_file_pos[0] >= g_dat_image_size) {
            return orig_count;
        }
        avail = g_dat_image_size - g_file_pos[0];
        to_copy = (count <= avail) ? count : avail;
        memcpy(buf, g_dat_image + g_file_pos[0], (size_t)to_copy);
        g_file_pos[0] += to_copy;
        return orig_count - to_copy;
    }

    if (g_file_handles[file_id] < 0) {
        return orig_count;
    }
    if (g_file_pos[file_id] >= g_file_sizes[file_id]) {
        return orig_count;
    }
    avail = g_file_sizes[file_id] - g_file_pos[file_id];
    to_copy = (count <= avail) ? count : avail;
    dst = (u8 *)buf;
    rem = to_copy;
    while (rem > 0U) {
        i32 got = plat_fs_read(g_file_handles[file_id], dst, rem);
        if (got <= 0) {
            break;
        }
        dst += (u32)got;
        g_file_pos[file_id] += (u32)got;
        rem -= (u32)got;
    }
    return orig_count - (to_copy - rem);
}

void ovr17_init_files(void)
{
    int i;
    int fd;
    i32 fsize;
    u32 total;

    if (g_dat_image != NULL) {
        free(g_dat_image);
        g_dat_image = NULL;
    }
    g_dat_image_size = 0U;

    for (i = 0; i < FILE_TABLE_COUNT; i++) {
        g_file_handles[i] = -1;
        g_file_flags[i] = 0U;
        g_file_sizes[i] = 0U;
        g_file_pos[i] = 0U;
        g_file_aux[i] = 0U;
    }

    fd = plat_fs_open_read(g_file_names[0]);
    if (fd < 0) {
        fatal_error(0x47);
        return;
    }
    fsize = plat_fs_size(fd);
    if (fsize <= 0) {
        plat_fs_close(fd);
        fatal_error(0x47);
        return;
    }

    g_dat_image = (u8 *)malloc((size_t)fsize);
    if (g_dat_image == NULL) {
        plat_fs_close(fd);
        fatal_error(0x15);
        return;
    }

    total = 0U;
    while (total < (u32)fsize) {
        i32 got = plat_fs_read(fd, g_dat_image + total, (u32)fsize - total);
        if (got <= 0) {
            break;
        }
        total += (u32)got;
    }
    plat_fs_close(fd);

    if (total != (u32)fsize) {
        free(g_dat_image);
        g_dat_image = NULL;
        fatal_error(0x47);
        return;
    }

    g_dat_image_size = (u32)fsize;
    g_file_sizes[0] = g_dat_image_size;
    g_file_pos[0] = 0U;
}

u32 ovr17_load_dat_directory(void)
{
    u32 dir_off;
    u32 entry_count;
    u32 alloc_count;
    u32 i;

    if (g_dat_image == NULL || g_dat_image_size < 4U) {
        fatal_error(0x47);
        return 0U;
    }

    dir_off = read_u32_le(g_dat_image);
    if (dir_off < 4U || dir_off > g_dat_image_size) {
        fatal_error(0x47);
        return 0U;
    }

    entry_count = (g_dat_image_size - dir_off) / DAT_DISK_RECORD_SIZE;
    if (entry_count == 0U) {
        fatal_error(0x47);
        return 0U;
    }

    if (g_dat_entries != NULL) {
        free(g_dat_entries);
        g_dat_entries = NULL;
    }

    alloc_count = (entry_count > DAT_MAX_ENTRIES) ? entry_count : DAT_MAX_ENTRIES;
    g_dat_entries = (DatEntry *)calloc((size_t)alloc_count, sizeof(DatEntry));
    if (g_dat_entries == NULL) {
        fatal_error(0x15);
        return 0U;
    }

    for (i = 0U; i < entry_count; i++) {
        const u8 *rec = g_dat_image + dir_off + i * DAT_DISK_RECORD_SIZE;
        g_dat_entries[i].flag   = rec[0];
        g_dat_entries[i].offset = read_u32_le(rec + 1);
        g_dat_entries[i].size   = read_u32_le(rec + 5);
        g_dat_entries[i].data   = NULL;
    }

    g_dat_write_pos   = dir_off;
    g_dat_entry_count = entry_count;
    g_dat_cursor      = g_dat_entries;
    g_dat_count       = 0U;
    return entry_count;
}

void ovr17_shutdown(void)
{
    int i;

    for (i = 0; i < FILE_TABLE_COUNT; i++) {
        if (g_file_handles[i] >= 0) {
            plat_fs_close(g_file_handles[i]);
            g_file_handles[i] = -1;
        }
    }

    ovr17_flush_msg();

    if (g_dat_entries != NULL) {
        free(g_dat_entries);
        g_dat_entries = NULL;
    }
    g_dat_cursor      = NULL;
    g_dat_count       = 0U;
    g_dat_entry_count = 0U;

    if (g_dat_image != NULL) {
        free(g_dat_image);
        g_dat_image = NULL;
    }
    g_dat_image_size = 0U;
    g_dat_write_pos  = 0U;
    g_dat_fd         = -1;
    g_dat_out_fd     = -1;
}

void ovr17_seek_file(i16 file_id, u32 pos)
{
    if (file_id < 0 || file_id >= FILE_TABLE_COUNT) {
        return;
    }
    if (file_id == 0 && g_dat_image != NULL) {
        g_file_pos[0] = pos;
        return;
    }
    if (g_file_handles[file_id] >= 0) {
        plat_fs_seek(g_file_handles[file_id], (i32)pos, SEEK_SET);
    }
    g_file_pos[file_id] = pos;
}

u32 ovr17_tell_file(i16 file_id)
{
    if (file_id < 0 || file_id >= FILE_TABLE_COUNT) {
        return 0U;
    }
    return g_file_pos[file_id];
}

void ovr17_free(void *ptr)
{
    if (ptr == NULL || non_heap_avail_bytes(ptr) != 0U) {
        return;
    }
    free(ptr);
}

void *ovr17_alloc(u32 size)
{
    void *p;

    if (size == 0xFA0FUL) {
        return g_scratch_fb;
    }
    if (size == 0U) {
        fatal_error(0x1C);
        return NULL;
    }
    p = malloc((size_t)size);
    if (p == NULL && g_allow_oom_null == 0U) {
        fatal_error(0x14);
    }
    return p;
}

void *ovr17_realloc(void *ptr, u32 new_size)
{
    u32 avail;
    void *p;

    if (ptr == NULL) {
        return ovr17_alloc(new_size);
    }
    if (new_size == 0U) {
        fatal_error(0x13);
        return NULL;
    }
    if (ptr == (void *)g_scratch_fb && new_size == 0xFA0FUL) {
        return g_scratch_fb;
    }
    avail = non_heap_avail_bytes(ptr);
    if (avail != 0U) {
        u32 copy_len = (new_size < avail) ? new_size : avail;
        p = malloc((size_t)new_size);
        if (p == NULL) {
            if (g_allow_oom_null == 0U) {
                fatal_error(0x14);
            }
            return NULL;
        }
        memcpy(p, ptr, (size_t)copy_len);
        return p;
    }
    p = realloc(ptr, (size_t)new_size);
    if (p == NULL && g_allow_oom_null == 0U) {
        fatal_error(0x14);
    }
    return p;
}

void *ovr17_alloc_cache(u32 size)
{
    void *p;

    if (size == 0U) {
        fatal_error(0x1C);
        return NULL;
    }
    p = malloc((size_t)size);
    if (p == NULL && g_allow_oom_null == 0U) {
        fatal_error(0x15);
    }
    return p;
}

char *ovr17_fmt_temp(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    size_t len;
    char *slot;

    g_temp_str_idx = (u8)((g_temp_str_idx + 1U) & 7U);
    va_start(ap, fmt);
    (void)vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    len = strlen(buf);
    slot = (char *)ovr17_realloc(g_temp_strs[g_temp_str_idx], (u32)(len + 1U));
    if (slot == NULL) {
        return NULL;
    }
    memcpy(slot, buf, len + 1U);
    g_temp_strs[g_temp_str_idx] = slot;
    return slot;
}

char *ovr17_vsprintf_ret(char *dst, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    (void)vsnprintf(dst, 4096U, fmt, ap);
    va_end(ap);
    return dst;
}

void ovr17_flush_msg(void)
{
    u8 i;

    for (i = 0U; i < 8U; i++) {
        if (g_temp_strs[i] != NULL) {
            ovr17_free(g_temp_strs[i]);
            g_temp_strs[i] = NULL;
        }
    }
}

void ovr17_reset_file_sizes(void)
{
    int i;

    memset(g_file_flags, 0, sizeof(g_file_flags));
    for (i = 0; i < FILE_TABLE_COUNT; i++) {
        g_file_sizes[i] = 0x7FFFFFFFUL;
    }
    if (g_dat_image != NULL) {
        g_file_sizes[0] = g_dat_image_size;
    }
}

u32 ovr17_get_file_size(i16 file_id)
{
    int fd;
    i32 sz;

    if (file_id < 0 || file_id >= FILE_TABLE_COUNT) {
        return 0U;
    }
    if (file_id == 0 && g_dat_image != NULL) {
        g_file_sizes[0] = g_dat_image_size;
        return g_dat_image_size;
    }
    if (g_file_sizes[file_id] == 0x7FFFFFFFUL) {
        fd = plat_fs_open_read(g_file_names[file_id]);
        if (fd < 0) {
            g_file_sizes[file_id] = 0U;
        } else {
            sz = plat_fs_size(fd);
            g_file_sizes[file_id] = (sz > 0) ? (u32)sz : 0U;
            plat_fs_close(fd);
        }
    }
    return g_file_sizes[file_id];
}

u16 ovr17_rand_range(i16 max_val)
{
    return (u16)(((u16)rng_next_byte() * (u16)max_val) >> 8);
}

void *ovr17_load_res(DatEntry *entry)
{
    if (entry == NULL) {
        fatal_error(0x47);
        return NULL;
    }
    if (entry->flag != 0U) {
        return entry;
    }
    if (entry->data == NULL) {
        if (g_dat_image == NULL ||
            entry->offset > g_dat_image_size ||
            entry->size > g_dat_image_size - entry->offset) {
            fatal_error(0x47);
            return NULL;
        }
        entry->data = g_dat_image + entry->offset;
    }
    return entry->data;
}

void *ovr17_load_res_copy(DatEntry *entry)
{
    void *src;
    void *copy;

    if (entry == NULL) {
        fatal_error(0x47);
        return NULL;
    }
    if (entry->flag != 0U) {
        return entry;
    }
    src = ovr17_load_res(entry);
    if (src == NULL) {
        return NULL;
    }
    copy = ovr17_alloc_cache(entry->size);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, src, (size_t)entry->size);
    return copy;
}

void *ovr17_get_frame(void *entry_or_list, u8 idx)
{
    u8 *p = (u8 *)entry_or_list;
    u16 i;

    if (p == NULL) {
        fatal_error(0x0B);
        return NULL;
    }
    if (p[0] == 0U) {
        return ovr17_load_res(((DatEntry *)entry_or_list) + idx);
    }
    for (i = 0U; i < (u16)idx; i++) {
        u8 *next = NULL;
        memcpy(&next, p + 1, sizeof(next));
        p = next;
        if (p == NULL) {
            fatal_error(0x0B);
            return NULL;
        }
    }
    return p;
}

void ovr17_evict_all(void)
{
    /* No-op: STRONG.DAT stays resident in flat RAM with no LRU eviction. */
}
