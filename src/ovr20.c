/*
 * OVR_20: Asset packer, STRONG.DAT compiler & runtime graphics/audio bootstrap
 */
#include <stdio.h>
#include <string.h>
#include "plat_fs.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static u32 read_u32_le(const u8 *p)
{
    return (u32)p[0] |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

static void write_u16_le(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)(v >> 8);
}

static void write_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

/* Remap LBM pixel indices (0x50..0x7f <-> 0x80..0xcf) and palette */
void ovr20_remap_lbm_palette(LbmImage *lbm)
{
    u32 i;
    u32 src_idx;
    u8 pal_copy[768];
    u8 c;

    for (i = 0; i < 64000U; i++) {
        c = lbm->pixels[i];
        if (c >= 0x50U && c <= 0x7FU) {
            c = (u8)(c + 0x50U);
        } else if (c >= 0x80U && c <= 0xCFU) {
            c = (u8)(c - 0x30U);
        }
        lbm->pixels[i] = c;
    }

    memcpy(pal_copy, lbm->palette, 768);

    for (i = 0; i < 256U; i++) {
        if (i >= 0x50U && i <= 0x9FU) {
            src_idx = i + 0x30U;
        } else if (i >= 0xA0U && i <= 0xCFU) {
            src_idx = i - 0x50U;
        } else {
            src_idx = i;
        }
        lbm->palette[i * 3U]      = pal_copy[src_idx * 3U];
        lbm->palette[i * 3U + 1U] = pal_copy[src_idx * 3U + 1U];
        lbm->palette[i * 3U + 2U] = pal_copy[src_idx * 3U + 2U];
    }
}

/* Debug dump of STRONG.DAT resident image stats (LRU removed in flat port) */
void ovr20_dump_lru_lists(void)
{
    printf("DAT entries=%lu image=%lu B \r",
           (unsigned long)g_dat_entry_count,
           (unsigned long)g_dat_image_size);
    (void)ovr01_wait_debug_key();
}

/* Load an LBM sprite sheet and clear chroma keys 0x14 and 0xff to 0 */
LbmImage *ovr20_load_sprite_lbm(i16 res_id)
{
    LbmImage *lbm;

    lbm = ovr03_load_lbm(res_id, 0, 0);
    ovr00_replace_color(lbm->pixels, 0x14, 0);
    ovr00_replace_color(lbm->pixels, 0xFF, 0);
    return lbm;
}

/* Free an LbmImage and its pixel buffer */
void ovr20_free_lbm(LbmImage *lbm)
{
    ovr17_free(lbm->alloc);
    ovr17_free(lbm);
}

/* Copy a 3x3 block of building sprite pointers in seg[12] tables */
void ovr20_copy_bldg_3x3(i16 src_row, i16 dst_row)
{
    i16 r, c;

    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) {
            g_bldg_sprites_a[dst_row + r][c] = g_bldg_sprites_a[src_row + r][c];
            g_bldg_sprites_b[dst_row + r][c] = g_bldg_sprites_b[src_row + r][c];
        }
    }
}

/* Copy a single 3-column row of building sprite pointers */
void ovr20_copy_bldg_row(i16 src_row, i16 dst_row)
{
    i16 c;

    for (c = 0; c < 3; c++) {
        g_bldg_sprites_a[dst_row][c] = g_bldg_sprites_a[src_row][c];
        g_bldg_sprites_b[dst_row][c] = g_bldg_sprites_b[src_row][c];
    }
}

/* Mirror center column [row][1] into left [0] and right [2] columns */
void ovr20_mirror_bldg_row(i16 row)
{
    g_bldg_sprites_a[row][0] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_a[row][2] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_b[row][0] = g_bldg_sprites_b[row][1];
    g_bldg_sprites_b[row][2] = g_bldg_sprites_b[row][1];
}

/* Mirror center column into left/right for 3 consecutive rows */
void ovr20_mirror_bldg_3x3(i16 row)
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

/* Write large buffer to file descriptor */
void ovr20_write_large(int fd, void *buf, u32 len)
{
    const u8 *p = (const u8 *)buf;

    while (len != 0U) {
        u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)plat_fs_write(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Read large buffer from file descriptor */
void ovr20_read_large(int fd, void *buf, u32 len)
{
    u8 *p = (u8 *)buf;

    while (len != 0U) {
        u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)plat_fs_read(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Build an AnimTable linking animation specs to DatEntry frames */
AnimTable *ovr20_build_anim_table(AnimSpec *specs, u16 count)
{
    AnimTable *tbl;
    u16 i, f, slot;

    if (g_anim_table_count < 0x4FU) {
        tbl = &g_anim_tables[g_anim_table_count];
        g_anim_table_count++;
    } else {
        fatal_error(0x36);
        return NULL;
    }

    memset(tbl, 0, sizeof(AnimTable));

    for (i = 0; i < count; i++) {
        if (specs[i].num_frames == 0) {
            break;
        }
        slot = specs[i].slot;
        tbl->specs[slot] = &specs[i];
        for (f = 0; f < (u16)specs[i].num_frames; f++) {
            if (f == 0) {
                tbl->frames[slot] = ovr44_next_dat_entry();
            } else {
                (void)ovr44_next_dat_entry();
            }
        }
    }
    return tbl;
}

/* Write raw buffer into STRONG.DAT, free buffer, return DatEntry */
DatEntry *ovr20_pack_raw(void *buf, u32 size)
{
    DatEntry *entry;

    entry = ovr44_next_dat_entry();

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = g_dat_write_pos;
    entry->data   = NULL;
    g_dat_write_pos += size;

    ovr20_write_large(g_dat_out_fd, buf, size);
    ovr17_free(buf);
    return entry;
}

/* Inspect resource type byte (0..5), pack into STRONG.DAT, free buffer */
DatEntry *ovr20_pack_typed(void *buf)
{
    u8 *p = (u8 *)buf;
    DatEntry *entry;
    u32 size = 0;

    switch (*p) {
    case 0:
        return (DatEntry *)buf;
    case 1:
        size = read_u32_le(p + 1) + 9UL;
        break;
    case 2:
        size = read_u32_le(p + 6) + 14UL;
        break;
    case 3:
        size = (u32)read_u16_le(p + 5) + 13UL;
        break;
    case 4:
        size = read_u32_le(p + 12) + 20UL;
        break;
    case 5:
        break;
    default:
        fatal_error(0x18);
        return (DatEntry *)buf;
    }

    entry = ovr44_next_dat_entry();

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = g_dat_write_pos;
    entry->data   = NULL;
    g_dat_write_pos += size;

    if (g_debug_flag != 0) {
        printf("type %d len %lu \r", (int)*p, (unsigned long)size);
    }

    ovr20_write_large(g_dat_out_fd, buf, size);
    ovr17_free(buf);
    return entry;
}

/* Convert Creative Voice (.VOC) time constant byte to Hz sample rate */
u16 ovr20_voc_sample_rate(u8 sr_byte)
{
    return (u16)(1000000UL / (u32)(256U - (u32)sr_byte));
}

/* Load or pack all 138 (.VOC / .XMI) audio resources */
void ovr20_load_sounds(char pack_mode)
{
    i16 i;
    int fh;
    u8 hdr[32];
    u32 max_len;
    u32 len;
    u8 *buf;

    g_snd_flag_1 = 1;
    g_snd_flag_2 = 1;
    max_len = 0;

    for (i = 0; i < 0x8A; i++) {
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
                if (ovr17_read_file((i16)fh, hdr, 0x20UL) != 0) {
                    fatal_error(0x20);
                }
                len = (u32)hdr[27] + ((u32)hdr[28] << 8) + ((u32)hdr[29] << 16) - 2UL;
                buf = (u8 *)ovr17_alloc(len + 13UL);
                g_snd_entries[i] = buf;
                buf[0] = 3;
                write_u32_le(buf + 1, 0UL);
                write_u16_le(buf + 5, (u16)len);
                if (len >= max_len) {
                    max_len = len + 13UL;
                }
                if (ovr17_read_file((i16)fh, buf + 13, len) != 0) {
                    fatal_error(0x20);
                }
                write_u16_le(buf + 11, ovr20_voc_sample_rate(hdr[30]));
            } else {
                len = ovr17_get_file_size(g_snd_file_ids[i]);
                buf = (u8 *)ovr17_alloc(len + 13UL);
                g_snd_entries[i] = buf;
                buf[0] = 3;
                write_u32_le(buf + 1, 0UL);
                write_u16_le(buf + 5, (u16)len);
                fh = ovr17_open_file(g_snd_file_ids[i]);
                if (ovr17_read_file((i16)fh, buf + 13, len) != 0) {
                    fatal_error(0x20);
                }
                write_u16_le(buf + 11, 0);
            }
            ovr17_close_file((i16)fh);
            g_snd_entries[i] = ovr20_pack_typed(g_snd_entries[i]);
        }
    }
    (void)max_len;
}

/* Allocate and initialize the next DatEntry slot without writing data */
DatEntry *ovr20_alloc_dat_entry(u32 size)
{
    DatEntry *entry;

    entry = ovr44_next_dat_entry();

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = g_dat_write_pos;
    entry->data   = NULL;
    g_dat_write_pos += size;
    return entry;
}

/* Write a non-empty raw blob to STRONG.DAT and allocate its DatEntry */
DatEntry *ovr20_write_dat_blob(void *buf, u32 size)
{
    if (size == 0) {
        fatal_error(0x58);
    }
    ovr20_write_large(g_dat_out_fd, buf, size);
    return ovr20_alloc_dat_entry(size);
}

/* Pack a disk file (optionally +15B padded) into STRONG.DAT */
DatEntry *ovr20_pack_file(char *path, char pad_para)
{
    int fd;
    i32 sz;
    u32 rem;
    u32 chunk;
    void *buf;
    DatEntry *entry;

    fd = plat_fs_open_read(path);
    if (fd < 0) {
        fatal_error(0x23);
        return NULL;
    }

    sz = plat_fs_size(fd);
    rem = (sz > 0) ? (u32)sz : 0UL;
    if (pad_para != 0) {
        rem += 15UL;
    }

    entry = ovr20_alloc_dat_entry(rem);

    if (rem >= 0xC000UL) {
        buf = ovr17_alloc(0xC000UL);
    } else {
        buf = ovr17_alloc(rem);
    }

    while (rem != 0U) {
        chunk = (rem >= 0xC000UL) ? 0xC000UL : rem;
        memset(buf, 0, (size_t)chunk);
        (void)plat_fs_read(fd, buf, chunk);
        ovr20_write_large(g_dat_out_fd, buf, chunk);
        rem -= chunk;
    }

    plat_fs_close(fd);
    ovr17_free(buf);
    return entry;
}

/* Free cached RAM payload of a DatEntry if loaded */
void ovr20_unload_entry(DatEntry *entry)
{
    if (entry != NULL && entry->data != NULL) {
        ovr17_free(entry->data);
        entry->data = NULL;
    }
}

/* Clear a DatEntry's cached data pointer without freeing */
void ovr20_detach_entry(DatEntry *entry)
{
    if (entry != NULL) {
        entry->data = NULL;
    }
}

/* Runtime bootstrap of VGA palette, 3 bitmap fonts & 4 mouse cursors */
void ovr20_init_gfx_assets(void)
{
    u8 pal[768];
    void *p;
    u8 *fb_buf;
    i16 i;

    p = ovr17_load_res(g_pal_entry);
    ovr20_unload_entry(ovr37_unpack_palette(p, pal));
    plat_video_set_palette(pal);
    ovr20_unload_entry(g_pal_entry);

    p = ovr17_load_res(g_pal_hdr_entry);
    memcpy(g_pal_hdr, p, 8);
    ovr20_unload_entry(g_pal_hdr_entry);

    fb_buf = (u8 *)ovr17_alloc(0xFA0FUL);

    ovr00_fill_rect(0, 0, 319, 199, 0, fb_buf);
    ovr06_blit_rle(g_font_entry_1, 0, fb_buf);
    ovr20_unload_entry(g_font_entry_1);
    g_font = ovr02_font_parse(fb_buf);

    ovr00_fill_rect(0, 0, 319, 199, 0, fb_buf);
    ovr06_blit_rle(g_font_entry_2, 0, fb_buf);
    ovr20_unload_entry(g_font_entry_2);
    g_font_2 = ovr02_font_parse(fb_buf);

    ovr00_fill_rect(0, 0, 319, 199, 0, fb_buf);
    ovr06_blit_rle(g_font_entry_3, 0, fb_buf);
    ovr20_unload_entry(g_font_entry_3);
    g_font_3 = ovr02_font_parse(fb_buf);
    g_font_4 = g_font_3;

    for (i = 0; i < 4; i++) {
        ovr00_fill_rect(0, 0, 17, 17, 0, fb_buf);
        ovr06_blit_rle(g_cursor_entries[i], 0, fb_buf);
        ovr20_unload_entry(g_cursor_entries[i]);
        mouse_save_under(fb_buf, 0, 0);
        g_cursor_sprites[i] = (u8 *)ovr17_alloc(0x121UL);
        memcpy(g_cursor_sprites[i], g_cursor_save_buf, 0x121);
    }

    ovr17_free(fb_buf);
}

/* Load or pack all 17 Sound/MIDI driver binaries into DatEntry tables */
void ovr20_load_sound_drivers(char pack_mode)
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

/* Slice and pack a 3x3 grid of anchored building sprites from 1-2 LBMs */
void ovr20_pack_bldg_pair(i16 lbm1_id, i16 lbm2_id, i16 base_row)
{
    LbmImage *lbm;

    lbm = ovr20_load_sprite_lbm(lbm1_id);
    g_bldg_sprites_a[base_row][0]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0, 130,  99, 194, 0x1A, -1));
    g_bldg_sprites_a[base_row][1]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 0x1A, -1));
    g_bldg_sprites_a[base_row][2]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 0x1A, -1));
    g_bldg_sprites_a[base_row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,  65,  99, 129, 0x1A, -1));
    g_bldg_sprites_a[base_row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,  65, 199, 129, 0x1A, -1));
    g_bldg_sprites_a[base_row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,  65, 299, 129, 0x1A, -1));
    g_bldg_sprites_a[base_row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,   0,  99,  64, 0x1A, -1));
    g_bldg_sprites_a[base_row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,   0, 199,  64, 0x1A, -1));
    g_bldg_sprites_a[base_row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,   0, 299,  64, 0x1A, -1));
    ovr20_free_lbm(lbm);

    if (lbm2_id != 0) {
        lbm = ovr20_load_sprite_lbm(lbm2_id);
        g_bldg_sprites_b[base_row][0]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0, 130,  99, 194, 0x1A, -1));
        g_bldg_sprites_b[base_row][1]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 0x1A, -1));
        g_bldg_sprites_b[base_row][2]     = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 0x1A, -1));
        g_bldg_sprites_b[base_row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,  65,  99, 129, 0x1A, -1));
        g_bldg_sprites_b[base_row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,  65, 199, 129, 0x1A, -1));
        g_bldg_sprites_b[base_row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,  65, 299, 129, 0x1A, -1));
        g_bldg_sprites_b[base_row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,   0,   0,  99,  64, 0x1A, -1));
        g_bldg_sprites_b[base_row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100,   0, 199,  64, 0x1A, -1));
        g_bldg_sprites_b[base_row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200,   0, 299,  64, 0x1A, -1));
        ovr20_free_lbm(lbm);
    }
}
