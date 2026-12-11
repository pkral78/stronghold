/*
 * asset_packer.c: Asset packer, STRONG.DAT compiler & runtime graphics/audio bootstrap.
 */
#include <stdio.h>
#include <string.h>
#include "plat_fs.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "endian.hpp"

namespace stronghold {

/* Remap LBM pixel indices (0x50..0x7f <-> 0x80..0xcf) and palette */
void packer_remap_lbm_palette(LbmImage *lbm)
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
void packer_dump_lru_lists(GameApp &app)
{
    AssetStore &assets = app.assets;
    printf("DAT entries=%lu image=%lu B \r",
           (unsigned long)assets.dat_entry_count(),
           (unsigned long)assets.dat_image_size());
    (void)input_wait_debug_key(app);
}

/* Load an LBM sprite sheet and clear chroma keys 0x14 and 0xff to 0 */
LbmImage *packer_load_sprite_lbm(GameApp &app, i16 res_id)
{
    LbmImage *lbm;

    lbm = lbm_load(app, res_id, 0, 0);
    gfx_replace_color(lbm->pixels, 0x14, 0);
    gfx_replace_color(lbm->pixels, 0xFF, 0);
    return lbm;
}

/* Free an LbmImage and its pixel buffer */
void packer_free_lbm(GameApp &app, LbmImage *lbm)
{
    app.assets.free(lbm->alloc);
    app.assets.free(lbm);
}

/* Copy a 3x3 block of building sprite pointers in assets.bldg_sprites_{a,b} */
void packer_copy_bldg_3x3(GameApp &app, i16 src_row, i16 dst_row)
{
    AssetStore &assets = app.assets;
    i16 r, c;

    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) {
            assets.bldg_sprites_a[dst_row + r][c] = assets.bldg_sprites_a[src_row + r][c];
            assets.bldg_sprites_b[dst_row + r][c] = assets.bldg_sprites_b[src_row + r][c];
        }
    }
}

/* Copy a single 3-column row of building sprite pointers */
void packer_copy_bldg_row(GameApp &app, i16 src_row, i16 dst_row)
{
    AssetStore &assets = app.assets;
    i16 c;

    for (c = 0; c < 3; c++) {
        assets.bldg_sprites_a[dst_row][c] = assets.bldg_sprites_a[src_row][c];
        assets.bldg_sprites_b[dst_row][c] = assets.bldg_sprites_b[src_row][c];
    }
}

/* Mirror center column [row][1] into left [0] and right [2] columns */
void packer_mirror_bldg_row(GameApp &app, i16 row)
{
    AssetStore &assets = app.assets;
    assets.bldg_sprites_a[row][0] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_a[row][2] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_b[row][0] = assets.bldg_sprites_b[row][1];
    assets.bldg_sprites_b[row][2] = assets.bldg_sprites_b[row][1];
}

/* Mirror center column into left/right for 3 consecutive rows */
void packer_mirror_bldg_3x3(GameApp &app, i16 row)
{
    AssetStore &assets = app.assets;
    assets.bldg_sprites_a[row][0]     = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_a[row][2]     = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_a[row + 1][0] = assets.bldg_sprites_a[row + 1][1];
    assets.bldg_sprites_a[row + 1][2] = assets.bldg_sprites_a[row + 1][1];
    assets.bldg_sprites_a[row + 2][0] = assets.bldg_sprites_a[row + 2][1];
    assets.bldg_sprites_a[row + 2][2] = assets.bldg_sprites_a[row + 2][1];

    assets.bldg_sprites_b[row][0]     = assets.bldg_sprites_b[row][1];
    assets.bldg_sprites_b[row][2]     = assets.bldg_sprites_b[row][1];
    assets.bldg_sprites_b[row + 1][0] = assets.bldg_sprites_b[row + 1][1];
    assets.bldg_sprites_b[row + 1][2] = assets.bldg_sprites_b[row + 1][1];
    assets.bldg_sprites_b[row + 2][0] = assets.bldg_sprites_b[row + 2][1];
    assets.bldg_sprites_b[row + 2][2] = assets.bldg_sprites_b[row + 2][1];
}

/* Write large buffer to file descriptor */
void packer_write_large(GameApp &app, int fd, void *buf, u32 len)
{
    const u8 *p = (const u8 *)buf;

    while (len != 0U) {
        u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)app.plat.fs.write(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Read large buffer from file descriptor */
void packer_read_large(GameApp &app, int fd, void *buf, u32 len)
{
    u8 *p = (u8 *)buf;

    while (len != 0U) {
        u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)app.plat.fs.read(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Build an AnimTable linking animation specs to DatEntry frames */
AnimTable *packer_build_anim_table(GameApp &app, const AnimSpec *specs, u16 count)
{
    AssetStore &assets = app.assets;
    AnimTable *tbl;
    u16 i, f, slot;

    if (assets.anim_table_count < 0x4FU) {
        tbl = &assets.anim_tables[assets.anim_table_count];
        assets.anim_table_count++;
    } else {
        app.fatal_error(0x36);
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
                tbl->frames[slot] = manifest_next_dat_entry(app);
            } else {
                (void)manifest_next_dat_entry(app);
            }
        }
    }
    return tbl;
}

/* Write raw buffer into STRONG.DAT, free buffer, return DatEntry */
DatEntry *packer_pack_raw(GameApp &app, void *buf, u32 size)
{
    AssetStore &assets = app.assets;
    DatEntry *entry;

    entry = manifest_next_dat_entry(app);

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = assets.dat_write_pos();
    entry->data   = NULL;
    assets.advance_dat_write_pos(size);

    packer_write_large(app, assets.dat_out_fd(), buf, size);
    app.assets.free(buf);
    return entry;
}

/* Inspect resource type byte (0..5), pack into STRONG.DAT, free buffer */
DatEntry *packer_pack_typed(GameApp &app, void *buf)
{
    AssetStore &assets = app.assets;
    u8 *p = (u8 *)buf;
    DatEntry *entry;
    u32 size = 0;

    switch (*p) {
    case 0:
        return (DatEntry *)buf;
    case 1:
        size = rd_u32_le(p + 1) + 9UL;
        break;
    case 2:
        size = rd_u32_le(p + 6) + 14UL;
        break;
    case 3:
        size = (u32)rd_u16_le(p + 5) + 13UL;
        break;
    case 4:
        size = rd_u32_le(p + 12) + 20UL;
        break;
    case 5:
        break;
    default:
        app.fatal_error(0x18);
        return (DatEntry *)buf;
    }

    entry = manifest_next_dat_entry(app);

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = assets.dat_write_pos();
    entry->data   = NULL;
    assets.advance_dat_write_pos(size);

    if (app.config.debug_flag != 0) {
        printf("type %d len %lu \r", (int)*p, (unsigned long)size);
    }

    packer_write_large(app, assets.dat_out_fd(), buf, size);
    app.assets.free(buf);
    return entry;
}

/* Convert Creative Voice (.VOC) time constant byte to Hz sample rate */
u16 packer_voc_sample_rate(u8 sr_byte)
{
    return (u16)(1000000UL / (u32)(256U - (u32)sr_byte));
}

/* Load or pack all 138 (.VOC / .XMI) audio resources */
void assets_load_sounds(GameApp &app, char pack_mode)
{
    AssetStore &assets = app.assets;
    AudioEngine &audio = app.audio;
    i16 i;
    int fh;
    u8 hdr[32];
    u32 max_len;
    u32 len;
    u8 *buf;

    audio.set_sfx_enabled(1U);
    audio.set_music_enabled(1U);
    max_len = 0;

    for (i = 0; i < 0x8A; i++) {
        if (!pack_mode) {
            assets.snd_entries[i] = manifest_next_dat_entry(app);
        } else {
            const i16 file_id = AudioEngine::kSndFileIds[static_cast<size_t>(i)];
            if (AudioEngine::kSndIsVoc[static_cast<size_t>(i)] != 0U) {
                fh = app.assets.open_file(file_id);
                if (app.assets.read_file((i16)fh, hdr, 0x20UL) != 0) {
                    app.fatal_error(0x20);
                }
                len = (u32)hdr[27] + ((u32)hdr[28] << 8) + ((u32)hdr[29] << 16) - 2UL;
                buf = (u8 *)app.assets.alloc(len + 13UL);
                assets.snd_entries[i] = buf;
                buf[0] = 3;
                wr_u32_le(buf + 1, 0UL);
                wr_u16_le(buf + 5, (u16)len);
                if (len >= max_len) {
                    max_len = len + 13UL;
                }
                if (app.assets.read_file((i16)fh, buf + 13, len) != 0) {
                    app.fatal_error(0x20);
                }
                wr_u16_le(buf + 11, packer_voc_sample_rate(hdr[30]));
            } else {
                len = app.assets.get_file_size(file_id);
                buf = (u8 *)app.assets.alloc(len + 13UL);
                assets.snd_entries[i] = buf;
                buf[0] = 3;
                wr_u32_le(buf + 1, 0UL);
                wr_u16_le(buf + 5, (u16)len);
                fh = app.assets.open_file(file_id);
                if (app.assets.read_file((i16)fh, buf + 13, len) != 0) {
                    app.fatal_error(0x20);
                }
                wr_u16_le(buf + 11, 0);
            }
            app.assets.close_file((i16)fh);
            assets.snd_entries[i] = packer_pack_typed(app, assets.snd_entries[i]);
        }
    }
    (void)max_len;
}

/* Allocate and initialize the next DatEntry slot without writing data */
DatEntry *packer_alloc_dat_entry(GameApp &app, u32 size)
{
    AssetStore &assets = app.assets;
    DatEntry *entry;

    entry = manifest_next_dat_entry(app);

    entry->size   = size;
    entry->flag   = 0;
    entry->offset = assets.dat_write_pos();
    entry->data   = NULL;
    assets.advance_dat_write_pos(size);
    return entry;
}

/* Write a non-empty raw blob to STRONG.DAT and allocate its DatEntry */
DatEntry *packer_write_dat_blob(GameApp &app, void *buf, u32 size)
{
    if (size == 0) {
        app.fatal_error(0x58);
    }
    packer_write_large(app, app.assets.dat_out_fd(), buf, size);
    return packer_alloc_dat_entry(app, size);
}

/* Pack a disk file (optionally +15B padded) into STRONG.DAT */
DatEntry *packer_pack_file(GameApp &app, const char *path, char pad_para)
{
    AssetStore &assets = app.assets;
    int fd;
    i32 sz;
    u32 rem;
    u32 chunk;
    void *buf;
    DatEntry *entry;

    fd = app.plat.fs.open_read(path);
    if (fd < 0) {
        app.fatal_error(0x23);
        return NULL;
    }

    sz = app.plat.fs.size(fd);
    rem = (sz > 0) ? (u32)sz : 0UL;
    if (pad_para != 0) {
        rem += 15UL;
    }

    entry = packer_alloc_dat_entry(app, rem);

    if (rem >= 0xC000UL) {
        buf = app.assets.alloc(0xC000UL);
    } else {
        buf = app.assets.alloc(rem);
    }

    while (rem != 0U) {
        chunk = (rem >= 0xC000UL) ? 0xC000UL : rem;
        memset(buf, 0, (size_t)chunk);
        (void)app.plat.fs.read(fd, buf, chunk);
        packer_write_large(app, assets.dat_out_fd(), buf, chunk);
        rem -= chunk;
    }

    app.plat.fs.close(fd);
    app.assets.free(buf);
    return entry;
}

/* Free cached RAM payload of a DatEntry if loaded */
void assets_unload_entry(GameApp &app, DatEntry *entry)
{
    if (entry != NULL && entry->data != NULL) {
        app.assets.free(entry->data);
        entry->data = NULL;
    }
}

/* Clear a DatEntry's cached data pointer without freeing */
void assets_detach_entry(DatEntry *entry)
{
    if (entry != NULL) {
        entry->data = NULL;
    }
}

/* Runtime bootstrap of VGA palette, 3 bitmap fonts & 4 mouse cursors */
void assets_init_gfx(GameApp &app)
{
    AssetStore &assets = app.assets;
    MouseCursor &cursor = app.cursor;
    u8 pal[768];
    void *p;
    u8 *fb_buf;
    i16 i;

    p = app.assets.load(assets.pal_entry);
    assets_unload_entry(app, season_unpack_palette(app, p, pal));
    app.plat.video.set_palette(pal);
    assets_unload_entry(app, assets.pal_entry);

    p = app.assets.load(assets.pal_hdr_entry);
    memcpy(app.hud.pal_hdr.data(), p, 8);
    assets_unload_entry(app, assets.pal_hdr_entry);

    fb_buf = (u8 *)app.assets.alloc(0xFA0FUL);

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    sprite_blit_rle(app, assets.font_entry_1, 0, fb_buf);
    assets_unload_entry(app, assets.font_entry_1);
    assets.font = font_parse(app, fb_buf);

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    sprite_blit_rle(app, assets.font_entry_2, 0, fb_buf);
    assets_unload_entry(app, assets.font_entry_2);
    assets.font_2 = font_parse(app, fb_buf);

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    sprite_blit_rle(app, assets.font_entry_3, 0, fb_buf);
    assets_unload_entry(app, assets.font_entry_3);
    assets.font_3 = font_parse(app, fb_buf);
    assets.font_4 = assets.font_3;

    for (i = 0; i < 4; i++) {
        gfx_fill_rect(0, 0, 17, 17, 0, fb_buf);
        sprite_blit_rle(app, assets.cursor_entries[i], 0, fb_buf);
        assets_unload_entry(app, assets.cursor_entries[i]);
        cursor.save_under(fb_buf, 0, 0);
        cursor.set_sprite_copy(static_cast<size_t>(i), cursor.save_buf.data());
    }

    app.assets.free(fb_buf);
}

/* Load or pack all 17 Sound/MIDI driver binaries into DatEntry tables */
void assets_load_sound_drivers(GameApp &app, char pack_mode)
{
    AssetStore &assets = app.assets;

    if (pack_mode != 0) {
        assets.drv_midpak_ad        = packer_pack_file(app, "midpak.ad", 0);
        assets.drv_cmidpak          = packer_pack_file(app, "cmidpak.com", 1);
        assets.dig_drv_entries[0]   = packer_pack_file(app, "ibmsnd.com", 1);
        assets.dig_drv_entries[1]   = packer_pack_file(app, "sblaster.com", 1);
        assets.dig_drv_entries[2]   = NULL;
        assets.dig_drv_entries[3]   = packer_pack_file(app, "fibmbak.com", 1);
        assets.dig_drv_entries[4]   = packer_pack_file(app, "sbpro.com", 1);
        assets.dig_drv_entries[5]   = assets.dig_drv_entries[4];
        assets.dig_drv_entries[6]   = packer_pack_file(app, "paudio.com", 1);
        assets.dig_drv_entries[7]   = assets.dig_drv_entries[1];
        assets.dig_drv_entries[8]   = packer_pack_file(app, "adlib.com", 1);
        assets.dig_drv_entries[9]   = packer_pack_file(app, "adlibg.com", 1);
        assets.dig_drv_entries[10]  = NULL;

        assets.midi_drv_entries[0]  = NULL;
        assets.midi_drv_entries[1]  = packer_pack_file(app, "sbfm.adv", 1);
        assets.midi_drv_entries[2]  = NULL;
        assets.midi_drv_entries[3]  = NULL;
        assets.midi_drv_entries[4]  = packer_pack_file(app, "sbp2fm.adv", 1);
        assets.midi_drv_entries[5]  = packer_pack_file(app, "sbp1fm.adv", 1);
        assets.midi_drv_entries[6]  = packer_pack_file(app, "pasfm.adv", 1);
        assets.midi_drv_entries[7]  = packer_pack_file(app, "pasopl.adv", 1);
        assets.midi_drv_entries[8]  = packer_pack_file(app, "adlib.adv", 1);
        assets.midi_drv_entries[9]  = packer_pack_file(app, "adlibg.adv", 1);
        assets.midi_drv_entries[10] = packer_pack_file(app, "mt32mpu.adv", 1);
    } else {
        assets.drv_midpak_ad        = manifest_next_dat_entry(app);
        assets.drv_cmidpak          = manifest_next_dat_entry(app);
        assets.dig_drv_entries[0]   = manifest_next_dat_entry(app);
        assets.dig_drv_entries[1]   = manifest_next_dat_entry(app);
        assets.dig_drv_entries[2]   = NULL;
        assets.dig_drv_entries[3]   = manifest_next_dat_entry(app);
        assets.dig_drv_entries[4]   = manifest_next_dat_entry(app);
        assets.dig_drv_entries[5]   = assets.dig_drv_entries[4];
        assets.dig_drv_entries[6]   = manifest_next_dat_entry(app);
        assets.dig_drv_entries[7]   = assets.dig_drv_entries[1];
        assets.dig_drv_entries[8]   = manifest_next_dat_entry(app);
        assets.dig_drv_entries[9]   = manifest_next_dat_entry(app);
        assets.dig_drv_entries[10]  = NULL;

        assets.midi_drv_entries[0]  = NULL;
        assets.midi_drv_entries[1]  = manifest_next_dat_entry(app);
        assets.midi_drv_entries[2]  = NULL;
        assets.midi_drv_entries[3]  = NULL;
        assets.midi_drv_entries[4]  = manifest_next_dat_entry(app);
        assets.midi_drv_entries[5]  = manifest_next_dat_entry(app);
        assets.midi_drv_entries[6]  = manifest_next_dat_entry(app);
        assets.midi_drv_entries[7]  = manifest_next_dat_entry(app);
        assets.midi_drv_entries[8]  = manifest_next_dat_entry(app);
        assets.midi_drv_entries[9]  = manifest_next_dat_entry(app);
        assets.midi_drv_entries[10] = manifest_next_dat_entry(app);
    }
}

/* Slice and pack a 3x3 grid of anchored building sprites from 1-2 LBMs */
void packer_pack_bldg_pair(GameApp &app, i16 lbm1_id, i16 lbm2_id, i16 base_row)
{
    AssetStore &assets = app.assets;
    LbmImage *lbm;

    lbm = packer_load_sprite_lbm(app, lbm1_id);
    assets.bldg_sprites_a[base_row][0]     = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels,   0, 130,  99, 194, 0x1A, -1));
    assets.bldg_sprites_a[base_row][1]     = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 100, 130, 199, 194, 0x1A, -1));
    assets.bldg_sprites_a[base_row][2]     = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 200, 130, 299, 194, 0x1A, -1));
    assets.bldg_sprites_a[base_row + 1][0] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels,   0,  65,  99, 129, 0x1A, -1));
    assets.bldg_sprites_a[base_row + 1][1] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 100,  65, 199, 129, 0x1A, -1));
    assets.bldg_sprites_a[base_row + 1][2] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 200,  65, 299, 129, 0x1A, -1));
    assets.bldg_sprites_a[base_row + 2][0] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels,   0,   0,  99,  64, 0x1A, -1));
    assets.bldg_sprites_a[base_row + 2][1] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 100,   0, 199,  64, 0x1A, -1));
    assets.bldg_sprites_a[base_row + 2][2] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 200,   0, 299,  64, 0x1A, -1));
    packer_free_lbm(app, lbm);

    if (lbm2_id != 0) {
        lbm = packer_load_sprite_lbm(app, lbm2_id);
        assets.bldg_sprites_b[base_row][0]     = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels,   0, 130,  99, 194, 0x1A, -1));
        assets.bldg_sprites_b[base_row][1]     = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 100, 130, 199, 194, 0x1A, -1));
        assets.bldg_sprites_b[base_row][2]     = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 200, 130, 299, 194, 0x1A, -1));
        assets.bldg_sprites_b[base_row + 1][0] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels,   0,  65,  99, 129, 0x1A, -1));
        assets.bldg_sprites_b[base_row + 1][1] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 100,  65, 199, 129, 0x1A, -1));
        assets.bldg_sprites_b[base_row + 1][2] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 200,  65, 299, 129, 0x1A, -1));
        assets.bldg_sprites_b[base_row + 2][0] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels,   0,   0,  99,  64, 0x1A, -1));
        assets.bldg_sprites_b[base_row + 2][1] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 100,   0, 199,  64, 0x1A, -1));
        assets.bldg_sprites_b[base_row + 2][2] = packer_pack_typed(app, sprite_capture_anchored(app, lbm->pixels, 200,   0, 299,  64, 0x1A, -1));
        packer_free_lbm(app, lbm);
    }
}

} // namespace stronghold
