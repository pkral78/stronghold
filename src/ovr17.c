#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <alloc.h>
#include <io.h>
#include <fcntl.h>
#include <dos.h>
#include "globals.h"

int far ovr17_open_file(int file_id)
{
    g_file_handles[file_id] = ovr17_dos_open(g_file_names[file_id]);
    g_file_pos[file_id] = 0;
    return file_id;
}

void far ovr17_close_file(int file_id)
{
    if (g_file_handles[file_id] != -1) {
        _close(g_file_handles[file_id]);
    }
    g_file_handles[file_id] = -1;
}

dword far ovr17_read_file(int file_id, void far *buf, dword count)
{
    dword orig_count = count;
    dword rem;
    dword chunk;
    byte far *dst = (byte far *)buf;
    int fd;
    word seg, off, to_read, got;

    if (g_file_pos[file_id] >= g_file_sizes[file_id]) {
        return count;
    }
    if (g_file_pos[file_id] + count >= g_file_sizes[file_id]) {
        count = g_file_sizes[file_id] - g_file_pos[file_id];
    }
    rem = count;

    if (file_id == 0) {
        if (g_file_pos[0] < g_xms_bytes) {
            if (g_xms_bytes - g_file_pos[0] <= count) {
                chunk = g_xms_bytes - g_file_pos[0];
            } else {
                chunk = count;
            }
            dst = (byte far *)ovr00_norm_ptr(dst);
            xms_copy_from(dst, g_file_pos[0], chunk);
            g_file_pos[0] += chunk;
            rem = count - chunk;
            seg = FP_SEG(dst) + (word)(chunk >> 4);
            off = FP_OFF(dst) + (word)(chunk & 0x0F);
            dst = (byte far *)MK_FP(seg, off);
        }
        if (rem != 0) {
            dword total_mem = g_xms_bytes + g_ems_bytes;
            if (g_file_pos[0] < total_mem) {
                if (total_mem - g_file_pos[0] <= rem) {
                    chunk = total_mem - g_file_pos[0];
                } else {
                    chunk = rem;
                }
                dst = (byte far *)ovr00_norm_ptr(dst);
                ems_copy_from(dst, g_file_pos[0] - g_xms_bytes, chunk);
                g_file_pos[0] += chunk;
                rem -= chunk;
                seg = FP_SEG(dst) + (word)(chunk >> 4);
                off = FP_OFF(dst) + (word)(chunk & 0x0F);
                dst = (byte far *)MK_FP(seg, off);
            }
        }
        if (g_file_pos[0] >= g_xms_bytes + g_ems_bytes) {
            lseek(g_file_handles[0], g_file_pos[0], SEEK_SET);
        }
        if (rem == 0) {
            return orig_count - count;
        }
    }

    fd = g_file_handles[file_id];
    while (rem != 0) {
        to_read = (rem <= 0xC000UL) ? (word)rem : 0xC000U;
        got = _read(fd, dst, to_read);
        if (got != to_read) {
            printf("File read error %s \r", g_file_names[file_id]);
            ovr00_wait_key();
            break;
        }
        rem -= got;
        dst = (byte far *)ovr00_norm_ptr(dst + got);
        g_file_pos[file_id] += got;
    }
    return orig_count - count;
}

void far ovr17_init_files(void)
{
    int i;
    int fd;
    dword fsize;

    memset(g_file_handles, 0xFF, 0x220 * sizeof(int));
    memset(g_file_flags, 0, 0x220);

    for (i = 0; i < 0x220; i++) {
        fd = ovr17_dos_open(g_file_names[i]);
        if (fd < 0) {
            fsize = 0;
        } else {
            fsize = filelength(fd);
            _close(fd);
        }
        g_file_sizes[i] = fsize;
        g_file_pos[i] = 0;
    }

    g_xms_bytes = xms_init();
    g_ems_bytes = ems_init();

    if (g_xms_bytes != 0) {
        if (g_xms_bytes > g_file_sizes[0]) {
            xms_resize(g_file_sizes[0]);
            g_xms_bytes = g_file_sizes[0];
        }
        ovr17_preload_mem(g_file_names[0], 0, 0, g_xms_bytes);
    }

    if (g_ems_bytes == 0 || g_xms_bytes >= g_file_sizes[0]) {
        if (g_ems_bytes != 0) {
            ems_resize(0);
        }
        g_ems_bytes = 0;
    } else {
        if (g_xms_bytes + g_ems_bytes > g_file_sizes[0]) {
            g_ems_bytes = g_file_sizes[0] - g_xms_bytes;
            ems_resize(g_ems_bytes);
        }
        ovr17_preload_mem(g_file_names[0], g_xms_bytes, 1, g_ems_bytes);
    }
}

void far ovr17_seek_file(int file_id, dword pos)
{
    if (file_id == 0) {
        if (pos >= g_xms_bytes + g_ems_bytes) {
            lseek(g_file_handles[0], pos, SEEK_SET);
        }
    } else {
        lseek(g_file_handles[file_id], pos, SEEK_SET);
    }
    g_file_pos[file_id] = pos;
}

dword far ovr17_tell_file(int file_id)
{
    return g_file_pos[file_id];
}

void far ovr17_free(void far *ptr)
{
    if (ptr != g_scratch_64k) {
        if (g_use_custom_heap == 0) {
            farfree(ptr);
        } else {
            ovr32_free(ptr);
        }
    }
}

void far * far ovr17_alloc(dword size)
{
    void far *p;

    if (size == 0xFA0FUL) {
        if (g_scratch_64k == 0) {
            g_scratch_64k = farmalloc(0xFA0FUL);
        }
        return g_scratch_64k;
    }
    ovr11_purge_sound(0);
    if (size == 0) {
        fatal_error(0x1C);
    }
    do {
        if (g_use_custom_heap == 0) {
            p = farmalloc(size);
        } else {
            p = ovr32_malloc(size);
        }
        if (p == 0 && !ovr17_evict_for_size(size)) {
            return 0;
        }
    } while (p == 0);
    return ovr00_norm_ptr(p);
}

void far * far ovr17_realloc(void far *ptr, dword new_size)
{
    void far *p;

    if (ptr == 0) {
        return ovr17_alloc(new_size);
    }
    ovr11_purge_sound(0);
    if (new_size == 0) {
        fatal_error(0x13);
    }
    do {
        if (g_use_custom_heap == 0) {
            p = farrealloc(ptr, new_size);
        } else {
            p = ovr32_realloc(ptr, new_size);
        }
        if (p == 0 && !ovr17_evict_for_size(new_size)) {
            return 0;
        }
    } while (p == 0);
    return p;
}

void far * far ovr17_alloc_cache(dword size)
{
    void far *p;

    ovr11_purge_sound(0);
    if (size == 0) {
        fatal_error(0x1C);
    }
    for (;;) {
        if (g_use_custom_heap == 0) {
            p = farmalloc(size);
        } else {
            p = ovr32_malloc_high(size);
        }
        if (p == 0 && !ovr17_evict_one()) {
            return 0;
        }
        if (p != 0) {
            return p;
        }
    }
}

char far * far ovr17_fmt_temp(char far *fmt, ...)
{
    char buf[200];
    va_list ap;
    int len;
    char far *slot;

    g_temp_str_idx = (byte)((g_temp_str_idx + 1) & 7);
    va_start(ap, fmt);
    len = vsprintf(buf, fmt, ap);
    va_end(ap);
    slot = (char far *)ovr17_realloc(g_temp_strs[g_temp_str_idx], (dword)(len + 1));
    strcpy(slot, buf);
    g_temp_strs[g_temp_str_idx] = slot;
    return g_temp_strs[g_temp_str_idx];
}

char far * far ovr17_vsprintf_ret(char far *dst, char far *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsprintf(dst, fmt, ap);
    va_end(ap);
    return dst;
}

void far ovr17_flush_msg(void)
{
    byte i;

    for (i = 0; i < 8; i++) {
        if (g_temp_strs[i] != 0) {
            ovr17_free(g_temp_strs[i]);
        }
        g_temp_strs[i] = 0;
    }
}

void far ovr17_reset_file_sizes(void)
{
    int i;

    memset(g_file_flags, 0, 0x220);
    for (i = 0; i < 0x220; i++) {
        g_file_sizes[i] = 0x7FFFFFFFUL;
    }
}

dword far ovr17_get_file_size(int file_id)
{
    int fd;

    if (g_file_sizes[file_id] == 0x7FFFFFFFUL) {
        fd = ovr17_dos_open(g_file_names[file_id]);
        g_file_sizes[file_id] = filelength(fd);
        _close(fd);
    }
    return g_file_sizes[file_id];
}

word far ovr17_rand_range(int max_val)
{
    return (word)(((word)rng_next_byte() * (word)max_val) >> 8);
}

int far ovr17_dos_creat(char far *path)
{
    int fd;
    word err;

    do {
        criterr_init();
        fd = _creat(path, 0);
        err = criterr_restore();
        if (fd != -1) {
            return fd;
        }
    } while (err == 0x20 || err == 0x37);
    return -1;
}

int far ovr17_dos_open(char far *path)
{
    int fd;
    word err;

    do {
        criterr_init();
        fd = _open(path, 0x41);
        err = criterr_restore();
        if (fd != -1) {
            return fd;
        }
    } while (err == 0x20 || err == 0x37);
    return -1;
}

void far ovr17_preload_mem(char far *path, dword start_off, char use_ems, dword max_bytes)
{
    int fd;
    dword rem;
    dword dst_off;
    void far *buf;
    word to_read, got;

    fd = ovr17_dos_open(path);
    if (fd < 0) {
        return;
    }
    rem = filelength(fd);
    if (start_off != 0) {
        lseek(fd, start_off, SEEK_SET);
        rem -= start_off;
    }
    if (rem > max_bytes) {
        rem = max_bytes;
    }
    buf = (rem <= 0xC000UL) ? ovr17_alloc(rem) : ovr17_alloc(0xC000UL);
    dst_off = 0;
    while (rem != 0) {
        to_read = (rem <= 0xC000UL) ? (word)rem : 0xC000U;
        got = _read(fd, buf, to_read);
        if (got == 0 || got == 0xFFFFU) {
            break;
        }
        if (use_ems == 0) {
            xms_copy_to(dst_off, buf, got);
        } else {
            ems_copy_to(dst_off, buf, got);
        }
        dst_off += got;
        rem -= got;
    }
    _close(fd);
    ovr17_free(buf);
}

static void lru_promote(DatEntry far *e)
{
    DatEntry far *prev;
    DatEntry far *next;

    if (ovr00_norm_ptr(g_lru_head) != e) {
        next = e->next;
        prev = e->prev;
        if (prev != 0) {
            prev->next = next;
        }
        if (next == 0) {
            g_lru_tail = prev;
        } else {
            next->prev = prev;
        }
        e->next = g_lru_head;
        e->prev = 0;
        g_lru_head->prev = e;
        g_lru_head = e;
    }
}

void far * far ovr17_load_res(DatEntry far *entry)
{
    entry = (DatEntry far *)ovr00_norm_ptr(entry);
    if (entry->flag != 0) {
        return entry;
    }
    lru_promote(entry);
    if (entry->data == 0) {
        entry->data = ovr17_alloc_cache(entry->size);
        if (entry->data == 0) {
            fatal_error(0x47);
        }
        ovr17_seek_file(g_dat_fd, entry->offset);
        ovr17_read_file(g_dat_fd, entry->data, entry->size);
    }
    return entry->data;
}

void far * far ovr17_load_res_copy(DatEntry far *entry)
{
    void far *copy;
    byte cached;

    entry = (DatEntry far *)ovr00_norm_ptr(entry);
    if (entry->flag != 0) {
        return entry;
    }
    copy = ovr17_alloc_cache(entry->size);
    if (copy == 0) {
        return 0;
    }
    if (entry->data == 0) {
        ovr17_seek_file(g_dat_fd, entry->offset);
        ovr17_read_file(g_dat_fd, copy, entry->size);
        entry->data = ovr32_malloc_high(entry->size);
        if (entry->data == 0) {
            cached = 0;
        } else {
            memcpy(entry->data, copy, (word)entry->size);
            cached = 1;
        }
    } else {
        memcpy(copy, entry->data, (word)entry->size);
        cached = 1;
    }
    if (cached) {
        lru_promote(entry);
    }
    return copy;
}

void far * far ovr17_get_frame(void far *entry_or_list, byte idx)
{
    byte far *p = (byte far *)entry_or_list;
    word i;

    if (p == 0) {
        fatal_error(0x0B);
    }
    if (p[0] == 0) {
        return ovr17_load_res((DatEntry far *)(p + (word)idx * sizeof(DatEntry)));
    }
    for (i = 0; i < idx; i++) {
        if (p == 0) {
            fatal_error(0x0B);
        }
        p = *(byte far * far *)(p + 1);
    }
    if (p == 0) {
        fatal_error(0x0B);
    }
    return p;
}

void far ovr17_recompute_min_seg(void)
{
    DatEntry far *e;

    g_lru_min_seg = 0xFFFFU;
    e = g_lru_tail;
    while (e != 0) {
        if (e->data != 0 && FP_SEG(e->data) < g_lru_min_seg) {
            g_lru_min_seg = FP_SEG(e->data);
        }
        e = e->prev;
    }
}

byte far ovr17_evict_one(void)
{
    DatEntry far *e;
    word freed_seg;

    if (ovr11_purge_sound(0)) {
        return 1;
    }
    e = g_lru_tail;
    while (e != 0) {
        if (e->data != 0) {
            freed_seg = FP_SEG(e->data);
            ovr17_free(e->data);
            e->data = 0;
            if (g_lru_min_seg == freed_seg) {
                ovr17_recompute_min_seg();
            }
            return 1;
        }
        e = e->prev;
    }
    if (ovr11_purge_sound(1)) {
        return 1;
    }
    if (g_allow_oom_null == 0) {
        fatal_error(0x15);
        return 1;
    }
    return 0;
}

void far ovr17_evict_all(void)
{
    DatEntry far *e;
    word freed_seg;

    ovr11_purge_sound(1);
    e = g_lru_tail;
    while (e != 0) {
        if (e->data != 0) {
            freed_seg = FP_SEG(e->data);
            ovr17_free(e->data);
            e->data = 0;
            if (g_lru_min_seg == freed_seg) {
                ovr17_recompute_min_seg();
            }
        }
        e = e->prev;
    }
}

byte far ovr17_evict_for_size(dword size)
{
    DatEntry far *e;
    DatEntry far *lowest = 0;
    dword need_paras;
    word cutoff_seg;
    word best_seg;
    word second_seg;
    byte freed_any;

    if (ovr11_purge_sound(0)) {
        return 1;
    }
    need_paras = ((size + 19UL) >> 4) + g_lru_min_seg;
    cutoff_seg = (need_paras > 0xFFFFUL) ? 0xFFFFU : (word)need_paras;

    if ((g_snd_buf_2 != 0 && (need_paras > 0xFFFFUL || FP_SEG(g_snd_buf_2) < cutoff_seg)) ||
        (g_snd_buf_1 != 0 && (need_paras > 0xFFFFUL || FP_SEG(g_snd_buf_1) < cutoff_seg))) {
        ovr11_purge_sound(1);
    }

    second_seg = 0xFFFFU;
    g_lru_min_seg = 0xFFFFU;
    freed_any = 0;
    best_seg = 0xFFFFU;
    e = g_lru_tail;
    while (e != 0) {
        if (e->data != 0) {
            if (FP_SEG(e->data) < cutoff_seg) {
                ovr17_free(e->data);
                e->data = 0;
                freed_any = 1;
            } else {
                if (FP_SEG(e->data) < best_seg) {
                    second_seg = best_seg;
                    best_seg = FP_SEG(e->data);
                    lowest = e;
                }
                if (FP_SEG(e->data) < g_lru_min_seg) {
                    g_lru_min_seg = FP_SEG(e->data);
                }
            }
        }
        e = e->prev;
    }

    if (!freed_any) {
        if (best_seg == 0xFFFFU) {
            if (ovr11_purge_sound(1)) {
                return 1;
            }
            if (g_allow_oom_null != 0) {
                return 0;
            }
            fatal_error(0x14);
        }
        ovr17_free(lowest->data);
        lowest->data = 0;
        g_lru_min_seg = second_seg;
    }
    return 1;
}
