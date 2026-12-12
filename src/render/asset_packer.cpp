/*
 * asset_packer.cpp: Pure STRONG.DAT asset packer, compiler & font/palette bootstrap.
 */
#include <cstdio>
#include <cstring>

#include "endian.hpp"
#include "gfx.hpp"

namespace stronghold {

/* Remap LBM pixel indices (0x50..0x7f <-> 0x80..0xcf) and palette */
void packer_remap_lbm_palette(LbmImage *lbm)
{
    u8 pal_copy[768];

    for (u32 i = 0U; i < 64000U; i++) {
        u8 c = lbm->pixels[i];
        if (c >= 0x50U && c <= 0x7FU) {
            c = static_cast<u8>(c + 0x50U);
        } else if (c >= 0x80U && c <= 0xCFU) {
            c = static_cast<u8>(c - 0x30U);
        }
        lbm->pixels[i] = c;
    }

    std::memcpy(pal_copy, lbm->palette, 768U);

    for (u32 i = 0U; i < 256U; i++) {
        u32 src_idx;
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

/* Load an LBM sprite sheet and clear chroma keys 0x14 and 0xff to 0 */
LbmImage *packer_load_sprite_lbm(AssetStore &assets, i16 res_id, u8 debug_flag)
{
    LbmImage *lbm = lbm_load(assets, res_id, 0, 0, debug_flag);
    gfx_replace_color(lbm->pixels, 0x14U, 0U);
    gfx_replace_color(lbm->pixels, 0xFFU, 0U);
    return lbm;
}

/* Free an LbmImage and its pixel buffer */
void packer_free_lbm(AssetStore &assets, LbmImage *lbm)
{
    assets.free(lbm->alloc);
    assets.free(lbm);
}

/* Copy a 3x3 block of building sprite pointers in assets.bldg_sprites_{a,b} */
void packer_copy_bldg_3x3(AssetStore &assets, i16 src_row, i16 dst_row)
{
    for (i16 r = 0; r < 3; r++) {
        for (i16 c = 0; c < 3; c++) {
            assets.bldg_sprites_a[dst_row + r][c] = assets.bldg_sprites_a[src_row + r][c];
            assets.bldg_sprites_b[dst_row + r][c] = assets.bldg_sprites_b[src_row + r][c];
        }
    }
}

/* Copy a single 3-column row of building sprite pointers */
void packer_copy_bldg_row(AssetStore &assets, i16 src_row, i16 dst_row)
{
    for (i16 c = 0; c < 3; c++) {
        assets.bldg_sprites_a[dst_row][c] = assets.bldg_sprites_a[src_row][c];
        assets.bldg_sprites_b[dst_row][c] = assets.bldg_sprites_b[src_row][c];
    }
}

/* Mirror center column [row][1] into left [0] and right [2] columns */
void packer_mirror_bldg_row(AssetStore &assets, i16 row)
{
    assets.bldg_sprites_a[row][0] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_a[row][2] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_b[row][0] = assets.bldg_sprites_b[row][1];
    assets.bldg_sprites_b[row][2] = assets.bldg_sprites_b[row][1];
}

/* Mirror center column into left/right for 3 consecutive rows */
void packer_mirror_bldg_3x3(AssetStore &assets, i16 row)
{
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
void packer_write_large(AssetStore &assets, int fd, void *buf, u32 len)
{
    const u8 *p = static_cast<const u8 *>(buf);

    while (len != 0U) {
        const u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)assets.fs().write(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Read large buffer from file descriptor */
void packer_read_large(AssetStore &assets, int fd, void *buf, u32 len)
{
    u8 *p = static_cast<u8 *>(buf);

    while (len != 0U) {
        const u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)assets.fs().read(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Build an AnimTable linking animation specs to DatEntry frames */
AnimTable *packer_build_anim_table(AssetStore &assets, const AnimSpec *specs, u16 count)
{
    AnimTable *tbl;

    if (assets.anim_table_count < 0x4FU) {
        tbl = &assets.anim_tables[assets.anim_table_count];
        assets.anim_table_count++;
    } else {
        assets.fatal_error(0x36);
    }

    std::memset(tbl, 0, sizeof(AnimTable));

    for (u16 i = 0U; i < count; i++) {
        if (specs[i].num_frames == 0U) {
            break;
        }
        const u16 slot = specs[i].slot;
        tbl->specs[slot] = &specs[i];
        for (u16 f = 0U; f < static_cast<u16>(specs[i].num_frames); f++) {
            if (f == 0U) {
                tbl->frames[slot] = manifest_next_dat_entry(assets);
            } else {
                (void)manifest_next_dat_entry(assets);
            }
        }
    }
    return tbl;
}

/* Write raw buffer into STRONG.DAT, free buffer, return DatEntry */
DatEntry *packer_pack_raw(AssetStore &assets, void *buf, u32 size)
{
    DatEntry *entry = manifest_next_dat_entry(assets);

    entry->size   = size;
    entry->flag   = 0U;
    entry->offset = assets.dat_write_pos();
    entry->data   = nullptr;
    assets.advance_dat_write_pos(size);

    packer_write_large(assets, assets.dat_out_fd(), buf, size);
    assets.free(buf);
    return entry;
}

/* Inspect resource type byte (0..5), pack into STRONG.DAT, free buffer */
DatEntry *packer_pack_typed(AssetStore &assets, void *buf, u8 debug_flag)
{
    u8 *p = static_cast<u8 *>(buf);
    u32 size = 0U;

    switch (*p) {
    case 0:
        return reinterpret_cast<DatEntry *>(buf);
    case 1:
        size = rd_u32_le(p + 1) + 9UL;
        break;
    case 2:
        size = rd_u32_le(p + 6) + 14UL;
        break;
    case 3:
        size = static_cast<u32>(rd_u16_le(p + 5)) + 13UL;
        break;
    case 4:
        size = rd_u32_le(p + 12) + 20UL;
        break;
    case 5:
        break;
    default:
        assets.fatal_error(0x18);
    }

    DatEntry *entry = manifest_next_dat_entry(assets);

    entry->size   = size;
    entry->flag   = 0U;
    entry->offset = assets.dat_write_pos();
    entry->data   = nullptr;
    assets.advance_dat_write_pos(size);

    if (debug_flag != 0U) {
        std::printf("type %d len %lu \r", static_cast<int>(*p), static_cast<unsigned long>(size));
    }

    packer_write_large(assets, assets.dat_out_fd(), buf, size);
    assets.free(buf);
    return entry;
}

/* Convert Creative Voice (.VOC) time constant byte to Hz sample rate */
u16 packer_voc_sample_rate(u8 sr_byte)
{
    return static_cast<u16>(1000000UL / static_cast<u32>(256U - static_cast<u32>(sr_byte)));
}

/* Load or pack all 138 (.VOC / .XMI) audio resources into AssetStore::snd_entries */
void assets_load_sounds(AssetStore &assets, char pack_mode, u8 debug_flag)
{
    u8 hdr[32];
    u32 max_len = 0U;

    for (i16 i = 0; i < 0x8A; i++) {
        if (!pack_mode) {
            assets.snd_entries[i] = manifest_next_dat_entry(assets);
        } else {
            const i16 file_id = AssetStore::kSndFileIds[static_cast<size_t>(i)];
            int fh;
            u32 len;
            u8 *buf;
            if (AssetStore::kSndIsVoc[static_cast<size_t>(i)] != 0U) {
                fh = assets.open_file(file_id);
                if (assets.read_file(static_cast<i16>(fh), hdr, 0x20UL) != 0U) {
                    assets.fatal_error(0x20);
                }
                len = static_cast<u32>(hdr[27]) + (static_cast<u32>(hdr[28]) << 8) +
                      (static_cast<u32>(hdr[29]) << 16) - 2UL;
                buf = static_cast<u8 *>(assets.alloc(len + 13UL));
                assets.snd_entries[i] = buf;
                buf[0] = 3U;
                wr_u32_le(buf + 1, 0UL);
                wr_u16_le(buf + 5, static_cast<u16>(len));
                if (len >= max_len) {
                    max_len = len + 13UL;
                }
                if (assets.read_file(static_cast<i16>(fh), buf + 13, len) != 0U) {
                    assets.fatal_error(0x20);
                }
                wr_u16_le(buf + 11, packer_voc_sample_rate(hdr[30]));
            } else {
                len = assets.get_file_size(file_id);
                buf = static_cast<u8 *>(assets.alloc(len + 13UL));
                assets.snd_entries[i] = buf;
                buf[0] = 3U;
                wr_u32_le(buf + 1, 0UL);
                wr_u16_le(buf + 5, static_cast<u16>(len));
                fh = assets.open_file(file_id);
                if (assets.read_file(static_cast<i16>(fh), buf + 13, len) != 0U) {
                    assets.fatal_error(0x20);
                }
                wr_u16_le(buf + 11, 0U);
            }
            assets.close_file(static_cast<i16>(fh));
            assets.snd_entries[i] = packer_pack_typed(assets, assets.snd_entries[i], debug_flag);
        }
    }
    (void)max_len;
}

/* Allocate and initialize the next DatEntry slot without writing data */
DatEntry *packer_alloc_dat_entry(AssetStore &assets, u32 size)
{
    DatEntry *entry = manifest_next_dat_entry(assets);

    entry->size   = size;
    entry->flag   = 0U;
    entry->offset = assets.dat_write_pos();
    entry->data   = nullptr;
    assets.advance_dat_write_pos(size);
    return entry;
}

/* Write a non-empty raw blob to STRONG.DAT and allocate its DatEntry */
DatEntry *packer_write_dat_blob(AssetStore &assets, void *buf, u32 size)
{
    if (size == 0U) {
        assets.fatal_error(0x58);
    }
    packer_write_large(assets, assets.dat_out_fd(), buf, size);
    return packer_alloc_dat_entry(assets, size);
}

/* Pack a disk file (optionally +15B padded) into STRONG.DAT */
DatEntry *packer_pack_file(AssetStore &assets, const char *path, char pad_para)
{
    const int fd = assets.fs().open_read(path);
    if (fd < 0) {
        assets.fatal_error(0x23);
    }

    const i32 sz = assets.fs().size(fd);
    u32 rem = (sz > 0) ? static_cast<u32>(sz) : 0UL;
    if (pad_para != 0) {
        rem += 15UL;
    }

    DatEntry *entry = packer_alloc_dat_entry(assets, rem);

    void *buf = (rem >= 0xC000UL) ? assets.alloc(0xC000UL) : assets.alloc(rem);

    while (rem != 0U) {
        const u32 chunk = (rem >= 0xC000UL) ? 0xC000UL : rem;
        std::memset(buf, 0, static_cast<size_t>(chunk));
        (void)assets.fs().read(fd, buf, chunk);
        packer_write_large(assets, assets.dat_out_fd(), buf, chunk);
        rem -= chunk;
    }

    assets.fs().close(fd);
    assets.free(buf);
    return entry;
}

/* Free cached RAM payload of a DatEntry if loaded */
void assets_unload_entry(AssetStore &assets, DatEntry *entry)
{
    if (entry != nullptr && entry->data != nullptr) {
        assets.free(entry->data);
        entry->data = nullptr;
    }
}

/* Clear a DatEntry's cached data pointer without freeing */
void assets_detach_entry(DatEntry *entry)
{
    if (entry != nullptr) {
        entry->data = nullptr;
    }
}

/* Runtime bootstrap of VGA palette, pal_hdr & 3 bitmap fonts (cursor blit stays in app_boot.cpp) */
void assets_init_fonts_and_pal(AssetStore &assets, HudState &hud, IVideo &video,
                               const WorldState &world, const EngineConfig &config)
{
    u8 pal[768];

    void *p = assets.load(assets.pal_entry);
    assets_unload_entry(assets, season_unpack_palette(assets, world, config, p, pal));
    video.set_palette(pal);
    assets_unload_entry(assets, assets.pal_entry);

    p = assets.load(assets.pal_hdr_entry);
    std::memcpy(hud.pal_hdr.data(), p, 8U);
    assets_unload_entry(assets, assets.pal_hdr_entry);

    u8 *fb_buf = static_cast<u8 *>(assets.alloc(0xFA0FUL));

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    sprite_blit_rle(assets, assets.font_entry_1, 0, fb_buf);
    assets_unload_entry(assets, assets.font_entry_1);
    assets.font = font_parse(assets, fb_buf);

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    sprite_blit_rle(assets, assets.font_entry_2, 0, fb_buf);
    assets_unload_entry(assets, assets.font_entry_2);
    assets.font_2 = font_parse(assets, fb_buf);

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    sprite_blit_rle(assets, assets.font_entry_3, 0, fb_buf);
    assets_unload_entry(assets, assets.font_entry_3);
    assets.font_3 = font_parse(assets, fb_buf);
    assets.font_4 = assets.font_3;

    assets.free(fb_buf);
}

/* Load or pack all 17 Sound/MIDI driver binaries into DatEntry tables */
void assets_load_sound_drivers(AssetStore &assets, char pack_mode)
{
    if (pack_mode != 0) {
        assets.drv_midpak_ad        = packer_pack_file(assets, "midpak.ad", 0);
        assets.drv_cmidpak          = packer_pack_file(assets, "cmidpak.com", 1);
        assets.dig_drv_entries[0]   = packer_pack_file(assets, "ibmsnd.com", 1);
        assets.dig_drv_entries[1]   = packer_pack_file(assets, "sblaster.com", 1);
        assets.dig_drv_entries[2]   = nullptr;
        assets.dig_drv_entries[3]   = packer_pack_file(assets, "fibmbak.com", 1);
        assets.dig_drv_entries[4]   = packer_pack_file(assets, "sbpro.com", 1);
        assets.dig_drv_entries[5]   = assets.dig_drv_entries[4];
        assets.dig_drv_entries[6]   = packer_pack_file(assets, "paudio.com", 1);
        assets.dig_drv_entries[7]   = assets.dig_drv_entries[1];
        assets.dig_drv_entries[8]   = packer_pack_file(assets, "adlib.com", 1);
        assets.dig_drv_entries[9]   = packer_pack_file(assets, "adlibg.com", 1);
        assets.dig_drv_entries[10]  = nullptr;

        assets.midi_drv_entries[0]  = nullptr;
        assets.midi_drv_entries[1]  = packer_pack_file(assets, "sbfm.adv", 1);
        assets.midi_drv_entries[2]  = nullptr;
        assets.midi_drv_entries[3]  = nullptr;
        assets.midi_drv_entries[4]  = packer_pack_file(assets, "sbp2fm.adv", 1);
        assets.midi_drv_entries[5]  = packer_pack_file(assets, "sbp1fm.adv", 1);
        assets.midi_drv_entries[6]  = packer_pack_file(assets, "pasfm.adv", 1);
        assets.midi_drv_entries[7]  = packer_pack_file(assets, "pasopl.adv", 1);
        assets.midi_drv_entries[8]  = packer_pack_file(assets, "adlib.adv", 1);
        assets.midi_drv_entries[9]  = packer_pack_file(assets, "adlibg.adv", 1);
        assets.midi_drv_entries[10] = packer_pack_file(assets, "mt32mpu.adv", 1);
    } else {
        assets.drv_midpak_ad        = manifest_next_dat_entry(assets);
        assets.drv_cmidpak          = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[0]   = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[1]   = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[2]   = nullptr;
        assets.dig_drv_entries[3]   = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[4]   = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[5]   = assets.dig_drv_entries[4];
        assets.dig_drv_entries[6]   = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[7]   = assets.dig_drv_entries[1];
        assets.dig_drv_entries[8]   = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[9]   = manifest_next_dat_entry(assets);
        assets.dig_drv_entries[10]  = nullptr;

        assets.midi_drv_entries[0]  = nullptr;
        assets.midi_drv_entries[1]  = manifest_next_dat_entry(assets);
        assets.midi_drv_entries[2]  = nullptr;
        assets.midi_drv_entries[3]  = nullptr;
        assets.midi_drv_entries[4]  = manifest_next_dat_entry(assets);
        assets.midi_drv_entries[5]  = manifest_next_dat_entry(assets);
        assets.midi_drv_entries[6]  = manifest_next_dat_entry(assets);
        assets.midi_drv_entries[7]  = manifest_next_dat_entry(assets);
        assets.midi_drv_entries[8]  = manifest_next_dat_entry(assets);
        assets.midi_drv_entries[9]  = manifest_next_dat_entry(assets);
        assets.midi_drv_entries[10] = manifest_next_dat_entry(assets);
    }
}

/* Slice and pack a 3x3 grid of anchored building sprites from 1-2 LBMs */
void packer_pack_bldg_pair(AssetStore &assets, i16 lbm1_id, i16 lbm2_id, i16 base_row, u8 debug_flag)
{
    LbmImage *lbm = packer_load_sprite_lbm(assets, lbm1_id, debug_flag);
    assets.bldg_sprites_a[base_row][0]     = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels,   0, 130,  99, 194, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row][1]     = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row][2]     = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels,   0,  65,  99, 129, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100,  65, 199, 129, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200,  65, 299, 129, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels,   0,   0,  99,  64, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100,   0, 199,  64, 0x1A, -1), debug_flag);
    assets.bldg_sprites_a[base_row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200,   0, 299,  64, 0x1A, -1), debug_flag);
    packer_free_lbm(assets, lbm);

    if (lbm2_id != 0) {
        lbm = packer_load_sprite_lbm(assets, lbm2_id, debug_flag);
        assets.bldg_sprites_b[base_row][0]     = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels,   0, 130,  99, 194, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row][1]     = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row][2]     = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels,   0,  65,  99, 129, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100,  65, 199, 129, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200,  65, 299, 129, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels,   0,   0,  99,  64, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100,   0, 199,  64, 0x1A, -1), debug_flag);
        assets.bldg_sprites_b[base_row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200,   0, 299,  64, 0x1A, -1), debug_flag);
        packer_free_lbm(assets, lbm);
    }
}

} // namespace stronghold
