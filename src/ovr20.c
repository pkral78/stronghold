/*
 * OVR_20: Asset packer, STRONG.DAT compiler & runtime graphics/audio bootstrap
 * Original STRONG.EXE overlay 20 (seg[49], 7,553 bytes, 23 functions).
 */
#include <dos.h>
#include <io.h>
#include <mem.h>
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Remap LBM pixel indices (0x50..0x7f <-> 0x80..0xcf) and palette */
void far ovr20_remap_lbm_palette(LbmImage far *lbm)
{
    word i;
    word src_idx;
    byte pal_copy[768];
    byte c;

    for (i = 0; i < 64000U; i++) {
        c = lbm->pixels[i];
        if (c >= 0x50 && c <= 0x7f) {
            c += 0x50;
        } else if (c >= 0x80 && c <= 0xcf) {
            c -= 0x30;
        }
        lbm->pixels[i] = c;
    }

    memmove(pal_copy, lbm->palette, 768);

    for (i = 0; i < 256; i++) {
        if (i >= 0x50 && i <= 0x9f) {
            src_idx = i + 0x30;
        } else if (i >= 0xa0 && i <= 0xcf) {
            src_idx = i - 0x50;
        } else {
            src_idx = i;
        }
        lbm->palette[i * 3]     = pal_copy[src_idx * 3];
        lbm->palette[i * 3 + 1] = pal_copy[src_idx * 3 + 1];
        lbm->palette[i * 3 + 2] = pal_copy[src_idx * 3 + 2];
    }
}

/* 0x010c: Debug dump of the STRONG.DAT LRU doubly-linked list (up & down) */
void far ovr20_dump_lru_lists(void)
{
    int count;
    DatEntry far *e;

    count = 0;
    e = g_lru_tail;
    while (e != NULL) {
        printf("uc%lx %d len %ld loc %ld \r",
               (dword)e, count, e->size, e->offset, e->data);
        count++;
        e = e->prev;
    }
    printf("N UP = %d \r", count);
    ovr01_wait_debug_key();

    count = 0;
    e = g_lru_head;
    while (e != NULL) {
        printf("dc%lx %d ln %ld lc %ld @%lx \r",
               (dword)e, count, e->size, e->offset, (dword)e->data);
        count++;
        e = e->next;
    }
    printf("N DOWN = %d \r", count);
    ovr01_wait_debug_key();
}

/* 0x01f8: Load an LBM sprite sheet and clear chroma keys 0x14 and 0xff to 0 */
LbmImage far * far ovr20_load_sprite_lbm(int res_id)
{
    LbmImage far *lbm;

    lbm = ovr03_load_lbm(res_id, 0, 0);
    ovr00_replace_color(lbm->pixels, 0x14, 0);
    ovr00_replace_color(lbm->pixels, 0xff, 0);
    return lbm;
}

/* 0x024e: Free an LbmImage and its pixel buffer */
void far ovr20_free_lbm(LbmImage far *lbm)
{
    ovr17_free(lbm->alloc);
    ovr17_free(lbm);
}

/* 0x0276: Copy a 3x3 block of building sprite pointers in seg[12] tables */
void far ovr20_copy_bldg_3x3(int src_row, int dst_row)
{
    int r, c;

    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) {
            g_bldg_sprites_a[dst_row + r][c] = g_bldg_sprites_a[src_row + r][c];
            g_bldg_sprites_b[dst_row + r][c] = g_bldg_sprites_b[src_row + r][c];
        }
    }
}

/* 0x032c: Copy a single 3-column row of building sprite pointers */
void far ovr20_copy_bldg_row(int src_row, int dst_row)
{
    int c;

    for (c = 0; c < 3; c++) {
        g_bldg_sprites_a[dst_row][c] = g_bldg_sprites_a[src_row][c];
        g_bldg_sprites_b[dst_row][c] = g_bldg_sprites_b[src_row][c];
    }
}

/* 0x03cd: Mirror center column [row][1] into left [0] and right [2] columns */
void far ovr20_mirror_bldg_row(int row)
{
    g_bldg_sprites_a[row][0] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_a[row][2] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_b[row][0] = g_bldg_sprites_b[row][1];
    g_bldg_sprites_b[row][2] = g_bldg_sprites_b[row][1];
}

/* 0x04a7: Mirror center column into left/right for 3 consecutive rows */
void far ovr20_mirror_bldg_3x3(int row)
{
    g_bldg_sprites_a[row][0]     = g_bldg_sprites_a[row][1];
    g_bldg_sprites_a[row][2]     = g_bldg_sprites_a[row][1];
    g_bldg_sprites_a[row + 1][0] = g_bldg_sprites_a[row + 1][1];
    g_bldg_sprites_a[row + 1][2] = g_bldg_sprites_a[row + 1][1];
    g_bldg_sprites_a[row + 2][0] = g_bldg_sprites_a[row + 2][1];
    g_bldg_sprites_a[row + 2][2] = g_bldg_sprites_a[row + 2][1];

    g_bldg_sprites_b[row][0]     = g_bldg_sprites_b[row][1];
    g_bldg_sprites_b[row][2]     = g_bldg_sprites_b[row][1];
    g_bldg_sprites_b[row + 1][0] = g_bldg_sprites_b[row + 1][1];
    g_bldg_sprites_b[row + 1][2] = g_bldg_sprites_b[row + 1][1];
    g_bldg_sprites_b[row + 2][0] = g_bldg_sprites_b[row + 2][1];
    g_bldg_sprites_b[row + 2][2] = g_bldg_sprites_b[row + 2][1];
}

/* 0x0721: Write >64KB buffer to DOS handle in 48KB (0xc000) chunks */
void far ovr20_write_large(int fd, void far *buf, dword len)
{
    word chunk;
    byte far *p = (byte far *)buf;

    do {
        if ((long)len >= 0xc000L) {
            chunk = 0xc000U;
        } else {
            chunk = (word)len;
        }
        p = (byte far *)ovr00_norm_ptr(p);
        _write(fd, p, chunk);
        p += chunk;
        len -= chunk;
    } while (len != 0);
}

/* 0x077a: Read >64KB buffer from DOS handle in 48KB (0xc000) chunks */
void far ovr20_read_large(int fd, void far *buf, dword len)
{
    word chunk;
    byte far *p = (byte far *)buf;

    do {
        if ((long)len >= 0xc000L) {
            chunk = 0xc000U;
        } else {
            chunk = (word)len;
        }
        p = (byte far *)ovr00_norm_ptr(p);
        _read(fd, p, chunk);
        p += chunk;
        len -= chunk;
    } while (len != 0);
}

/* 0x07d3: Build a 176-byte AnimTable linking animation specs to DatEntry frames */
AnimTable far * far ovr20_build_anim_table(AnimSpec far *specs, word count)
{
    AnimTable far *tbl;
    word i, f, slot;

    if (g_anim_table_count < 0x4f) {
        tbl = (AnimTable far *)ovr00_norm_ptr(
            (byte far *)g_anim_tables + g_anim_table_count * sizeof(AnimTable));
        g_anim_table_count++;
    } else {
        fatal_error(0x36);
    }

    setmem(tbl, sizeof(AnimTable), 0);

    for (i = 0; i < count; i++) {
        if (specs[i].num_frames == 0) {
            break;
        }
        slot = specs[i].slot;
        tbl->specs[slot] = &specs[i];
        for (f = 0; f < specs[i].num_frames; f++) {
            if (f == 0) {
                tbl->frames[slot] = ovr44_next_dat_entry();
            } else {
                ovr44_next_dat_entry();
            }
        }
    }
    return tbl;
}

/* 0x08ee: Write raw buffer into STRONG.DAT, free buffer, return DatEntry */
DatEntry far * far ovr20_pack_raw(void far *buf, dword size)
{
    DatEntry far *entry;

    if (g_dat_count < 0xd93U) {
        entry = (DatEntry far *)ovr00_norm_ptr(
            (byte far *)g_dat_entries + (dword)(g_dat_count++) * (dword)sizeof(DatEntry));
    } else {
        fatal_error(0x24);
    }

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = g_dat_write_pos;
    entry->data   = NULL;
    g_dat_write_pos += size;
    entry->prev   = NULL;
    entry->next   = NULL;

    ovr20_write_large(g_dat_out_fd, buf, size);
    ovr17_free(buf);
    return entry;
}

/* 0x09ce: Inspect resource type byte (0..5), pack into STRONG.DAT, free buffer */
DatEntry far * far ovr20_pack_typed(void far *buf)
{
    byte far *p = (byte far *)buf;
    DatEntry far *entry;
    dword size = 0;

    switch (*p) {
        case 0:
            return (DatEntry far *)buf;
        case 1:
            size = *(dword far *)(p + 1) + 9UL;
            break;
        case 2:
            size = *(dword far *)(p + 6) + 14UL;
            break;
        case 3:
            size = (dword)(*(word far *)(p + 5)) + 13UL;
            break;
        case 4:
            size = *(dword far *)(p + 12) + 20UL;
            break;
        case 5:
            break;
        default:
            fatal_error(0x18);
            return (DatEntry far *)buf;
    }

    if (g_dat_count < 0xd93U) {
        entry = (DatEntry far *)ovr00_norm_ptr(
            (byte far *)g_dat_entries + (dword)(g_dat_count++) * (dword)sizeof(DatEntry));
    } else {
        fatal_error(0x24);
    }

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = g_dat_write_pos;
    entry->data   = NULL;
    g_dat_write_pos += size;
    entry->prev   = NULL;
    entry->next   = NULL;

    if (g_debug_flag != 0) {
        printf("type %d len %ld \r", (int)*p, size);
    }

    ovr20_write_large(g_dat_out_fd, buf, size);
    ovr17_free(buf);
    return entry;
}

/* 0x0b75: Convert Creative Voice (.VOC) time constant byte to Hz sample rate */
word far ovr20_voc_sample_rate(byte sr_byte)
{
    return (word)(1000000L / (long)(256 - sr_byte));
}

/* 0x0b9c: Load or pack all 138 (.VOC / .XMI) audio resources */
void far ovr20_load_sounds(char pack_mode)
{
    int i, fh;
    byte hdr[32];
    dword max_len;
    dword len;
    byte far *buf;

    g_snd_flag_1 = 1;
    g_snd_flag_2 = 1;
    max_len = 0;

    for (i = 0; i < 0x8a; i++) {
        if (strstr(g_file_names[g_snd_file_ids[i]], ".xmi") != NULL) {
            g_snd_is_voc[i] = 0;
        } else {
            g_snd_is_voc[i] = 1;
        }

        if (!pack_mode) {
            g_snd_entries[i] = ovr44_next_dat_entry();
        } else {
            if (g_snd_is_voc[i] != 0) {
                fh = ovr17_open_file(g_snd_file_ids[i]);
                if (ovr17_read_file(fh, hdr, 0x20UL) != 0) {
                    fatal_error(0x20);
                }
                len = (dword)hdr[27] + ((dword)hdr[28] << 8) + ((dword)hdr[29] << 16) - 2UL;
                buf = (byte far *)ovr17_alloc(len + 13UL);
                g_snd_entries[i] = buf;
                buf[0] = 3;
                *(dword far *)(buf + 1) = 0UL;
                *(word far *)(buf + 5)  = (word)len;
                if (len >= max_len) {
                    max_len = len + 13UL;
                }
                if (ovr17_read_file(fh, buf + 13, len) != 0) {
                    fatal_error(0x20);
                }
                *(word far *)(buf + 11) = ovr20_voc_sample_rate(hdr[30]);
            } else {
                len = ovr17_get_file_size(g_snd_file_ids[i]);
                buf = (byte far *)ovr17_alloc(len + 13UL);
                g_snd_entries[i] = buf;
                buf[0] = 3;
                *(dword far *)(buf + 1) = 0UL;
                *(word far *)(buf + 5)  = (word)len;
                fh = ovr17_open_file(g_snd_file_ids[i]);
                if (ovr17_read_file(fh, buf + 13, len) != 0) {
                    fatal_error(0x20);
                }
                *(word far *)(buf + 11) = 0;
            }
            ovr17_close_file(fh);
            g_snd_entries[i] = ovr20_pack_typed(g_snd_entries[i]);
        }
    }
}

/* 0x0eda: Allocate and initialize the next DatEntry slot without writing data */
DatEntry far * far ovr20_alloc_dat_entry(dword size)
{
    DatEntry far *entry;

    if (g_dat_count < 0xd93U) {
        entry = (DatEntry far *)ovr00_norm_ptr(
            (byte far *)g_dat_entries + (dword)(g_dat_count++) * (dword)sizeof(DatEntry));
    } else {
        fatal_error(0x24);
    }

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = g_dat_write_pos;
    entry->data   = NULL;
    g_dat_write_pos += size;
    entry->prev   = NULL;
    entry->next   = NULL;
    return entry;
}

/* 0x0f95: Write a non-empty raw blob to STRONG.DAT and allocate its DatEntry */
DatEntry far * far ovr20_write_dat_blob(void far *buf, dword size)
{
    if (size == 0) {
        fatal_error(0x58);
    }
    ovr20_write_large(g_dat_out_fd, buf, size);
    return ovr20_alloc_dat_entry(size);
}

/* 0x0fd0: Pack a disk file (optionally +15B paragraph padded) into STRONG.DAT */
DatEntry far * far ovr20_pack_file(char far *path, char pad_para)
{
    int fd;
    dword orig_len, rem;
    word chunk;
    void far *buf;
    DatEntry far *entry;

    fd = ovr17_dos_open(path);
    if (fd < 0) {
        fatal_error(0x23);
    }

    orig_len = (dword)filelength(fd);
    rem = orig_len;
    if (pad_para != 0) {
        rem += 15UL;
    }

    entry = ovr20_alloc_dat_entry(rem);

    if ((long)rem >= 0xc000L) {
        buf = ovr17_alloc(0xc000UL);
    } else {
        buf = ovr17_alloc(rem);
    }

    while (rem != 0) {
        if ((long)rem >= 0xc000L) {
            chunk = 0xc000U;
        } else {
            chunk = (word)rem;
        }
        memset(buf, 0, chunk);
        _read(fd, buf, chunk);
        ovr20_write_large(g_dat_out_fd, buf, (dword)chunk);
        rem -= chunk;
    }

    _close(fd);
    ovr17_free(buf);
    return entry;
}

/* 0x10ea: Free cached RAM payload of a DatEntry if loaded */
void far ovr20_unload_entry(DatEntry far *entry)
{
    if (entry->data != NULL) {
        ovr17_free(entry->data);
        entry->data = NULL;
    }
}

/* 0x112d: Clear a DatEntry's cached data pointer without freeing */
void far ovr20_detach_entry(DatEntry far *entry)
{
    entry->data = NULL;
}

/* 0x1150: Runtime bootstrap of VGA palette, 3 bitmap fonts & 4 mouse cursors */
void far ovr20_init_gfx_assets(void)
{
    byte pal[768];
    void far *p;
    void far *raw_buf;
    word buf_seg;
    int i;

    p = ovr17_load_res(g_pal_entry);
    ovr20_unload_entry(ovr37_unpack_palette(p, pal));
    ovr00_set_palette(pal);
    ovr20_unload_entry(g_pal_entry);

    p = ovr17_load_res(g_pal_hdr_entry);
    memcpy(g_pal_hdr, p, 8);
    ovr20_unload_entry(g_pal_hdr_entry);

    raw_buf = ovr17_alloc(0xfa0fUL);
    buf_seg = FP_SEG(ovr03_align_seg(raw_buf));

    ovr00_fill_rect(0, 0, 319, 199, 0, buf_seg);
    ovr06_blit_rle(g_font_entry_1, 0, buf_seg);
    ovr20_unload_entry(g_font_entry_1);
    g_font = ovr02_font_parse((byte far *)MK_FP(buf_seg, 0));

    ovr00_fill_rect(0, 0, 319, 199, 0, buf_seg);
    ovr06_blit_rle(g_font_entry_2, 0, buf_seg);
    ovr20_unload_entry(g_font_entry_2);
    g_font_2 = ovr02_font_parse((byte far *)MK_FP(buf_seg, 0));

    ovr00_fill_rect(0, 0, 319, 199, 0, buf_seg);
    ovr06_blit_rle(g_font_entry_3, 0, buf_seg);
    ovr20_unload_entry(g_font_entry_3);
    g_font_3 = ovr02_font_parse((byte far *)MK_FP(buf_seg, 0));
    g_font_4 = g_font_3;

    for (i = 0; i < 4; i++) {
        ovr00_fill_rect(0, 0, 17, 17, 0, buf_seg);
        ovr06_blit_rle(g_cursor_entries[i], 0, buf_seg);
        ovr20_unload_entry(g_cursor_entries[i]);
        mouse_save_under(buf_seg, 0, 0);
        g_cursor_sprites[i] = (byte far *)ovr17_alloc(0x121UL);
        memcpy(g_cursor_sprites[i], g_cursor_save_buf, 0x121);
    }

    ovr17_free(raw_buf);
}

/* 0x13d3: Load or pack all 17 Sound/MIDI driver binaries into DatEntry tables */
void far ovr20_load_sound_drivers(char pack_mode)
{
    if (pack_mode != 0) {
        g_drv_midpak_ad        = ovr20_pack_file("midpak.ad", 0);
        g_drv_cmidpak          = ovr20_pack_file("cmidpak.com", 1);
        g_dig_drv_entries[0]   = ovr20_pack_file("ibmsnd.com", 1);
        g_dig_drv_entries[1]   = ovr20_pack_file("sblaster.com", 1);
        g_dig_drv_entries[2]   = NULL;
        g_dig_drv_entries[3]   = ovr20_pack_file("fibmbak.com", 1);
        g_dig_drv_entries[4]   = ovr20_pack_file("sbpro.com", 1);
        g_dig_drv_entries[5]   = g_dig_drv_entries[4];
        g_dig_drv_entries[6]   = ovr20_pack_file("paudio.com", 1);
        g_dig_drv_entries[7]   = g_dig_drv_entries[1];
        g_dig_drv_entries[8]   = ovr20_pack_file("adlib.com", 1);
        g_dig_drv_entries[9]   = ovr20_pack_file("adlibg.com", 1);
        g_dig_drv_entries[10]  = NULL;

        g_midi_drv_entries[0]  = NULL;
        g_midi_drv_entries[1]  = ovr20_pack_file("sbfm.adv", 1);
        g_midi_drv_entries[2]  = NULL;
        g_midi_drv_entries[3]  = NULL;
        g_midi_drv_entries[4]  = ovr20_pack_file("sbp2fm.adv", 1);
        g_midi_drv_entries[5]  = ovr20_pack_file("sbp1fm.adv", 1);
        g_midi_drv_entries[6]  = ovr20_pack_file("pasfm.adv", 1);
        g_midi_drv_entries[7]  = ovr20_pack_file("pasopl.adv", 1);
        g_midi_drv_entries[8]  = ovr20_pack_file("adlib.adv", 1);
        g_midi_drv_entries[9]  = ovr20_pack_file("adlibg.adv", 1);
        g_midi_drv_entries[10] = ovr20_pack_file("mt32mpu.adv", 1);
    } else {
        g_drv_midpak_ad        = ovr44_next_dat_entry();
        g_drv_cmidpak          = ovr44_next_dat_entry();
        g_dig_drv_entries[0]   = ovr44_next_dat_entry();
        g_dig_drv_entries[1]   = ovr44_next_dat_entry();
        g_dig_drv_entries[2]   = NULL;
        g_dig_drv_entries[3]   = ovr44_next_dat_entry();
        g_dig_drv_entries[4]   = ovr44_next_dat_entry();
        g_dig_drv_entries[5]   = g_dig_drv_entries[4];
        g_dig_drv_entries[6]   = ovr44_next_dat_entry();
        g_dig_drv_entries[7]   = g_dig_drv_entries[1];
        g_dig_drv_entries[8]   = ovr44_next_dat_entry();
        g_dig_drv_entries[9]   = ovr44_next_dat_entry();
        g_dig_drv_entries[10]  = NULL;

        g_midi_drv_entries[0]  = NULL;
        g_midi_drv_entries[1]  = ovr44_next_dat_entry();
        g_midi_drv_entries[2]  = NULL;
        g_midi_drv_entries[3]  = NULL;
        g_midi_drv_entries[4]  = ovr44_next_dat_entry();
        g_midi_drv_entries[5]  = ovr44_next_dat_entry();
        g_midi_drv_entries[6]  = ovr44_next_dat_entry();
        g_midi_drv_entries[7]  = ovr44_next_dat_entry();
        g_midi_drv_entries[8]  = ovr44_next_dat_entry();
        g_midi_drv_entries[9]  = ovr44_next_dat_entry();
        g_midi_drv_entries[10] = ovr44_next_dat_entry();
    }
}

/* 0x1820: Slice and pack a 3x3 grid of anchored building sprites from 1-2 LBMs */
void far ovr20_pack_bldg_pair(int lbm1_id, int lbm2_id, int base_row)
{
    LbmImage far *lbm;

    lbm = ovr20_load_sprite_lbm(lbm1_id);
    g_bldg_sprites_a[base_row][0]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0, 130,  99, 194, 0x1a, -1));
    g_bldg_sprites_a[base_row][1]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 0x1a, -1));
    g_bldg_sprites_a[base_row][2]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 0x1a, -1));
    g_bldg_sprites_a[base_row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,  65,  99, 129, 0x1a, -1));
    g_bldg_sprites_a[base_row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,  65, 199, 129, 0x1a, -1));
    g_bldg_sprites_a[base_row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,  65, 299, 129, 0x1a, -1));
    g_bldg_sprites_a[base_row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,   0,  99,  64, 0x1a, -1));
    g_bldg_sprites_a[base_row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,   0, 199,  64, 0x1a, -1));
    g_bldg_sprites_a[base_row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,   0, 299,  64, 0x1a, -1));
    ovr20_free_lbm(lbm);

    if (lbm2_id != 0) {
        lbm = ovr20_load_sprite_lbm(lbm2_id);
        g_bldg_sprites_b[base_row][0]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0, 130,  99, 194, 0x1a, -1));
        g_bldg_sprites_b[base_row][1]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 0x1a, -1));
        g_bldg_sprites_b[base_row][2]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 0x1a, -1));
        g_bldg_sprites_b[base_row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,  65,  99, 129, 0x1a, -1));
        g_bldg_sprites_b[base_row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,  65, 199, 129, 0x1a, -1));
        g_bldg_sprites_b[base_row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,  65, 299, 129, 0x1a, -1));
        g_bldg_sprites_b[base_row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,   0,  99,  64, 0x1a, -1));
        g_bldg_sprites_b[base_row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,   0, 199,  64, 0x1a, -1));
        g_bldg_sprites_b[base_row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,   0, 299,  64, 0x1a, -1));
        ovr20_free_lbm(lbm);
    }
}
