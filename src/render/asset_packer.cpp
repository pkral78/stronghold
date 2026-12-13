/*
 * asset_packer.cpp: AssetPacker — STRONG.DAT asset packer, compiler & font/palette bootstrap.
 */
#include <cstdio>
#include <cstring>

#include "endian.hpp"
#include "gfx.hpp"
#include "font_renderer.hpp"
#include "asset_packer.hpp"

namespace stronghold {

/* Remap LBM pixel indices (0x50..0x7f <-> 0x80..0xcf) and palette */
void AssetPacker::remap_lbm_palette(LbmImage *lbm) noexcept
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
LbmImage *AssetPacker::load_sprite_lbm(i16 res_id)
{
    LbmImage *lbm = load_lbm(res_id, 0, 0);
    gfx_replace_color(lbm->pixels, 0x14U, 0U);
    gfx_replace_color(lbm->pixels, 0xFFU, 0U);
    return lbm;
}

/* Free an LbmImage and its pixel buffer */
void AssetPacker::free_lbm(LbmImage *lbm)
{
    assets_.free(lbm->alloc);
    assets_.free(lbm);
}

/* Copy a 3x3 block of building sprite pointers in assets_.bldg_sprites_{a,b} */
void AssetPacker::copy_bldg_3x3(i16 src_row, i16 dst_row)
{
    for (i16 r = 0; r < 3; r++) {
        for (i16 c = 0; c < 3; c++) {
            assets_.bldg_sprites_a[dst_row + r][c] = assets_.bldg_sprites_a[src_row + r][c];
            assets_.bldg_sprites_b[dst_row + r][c] = assets_.bldg_sprites_b[src_row + r][c];
        }
    }
}

/* Copy a single 3-column row of building sprite pointers */
void AssetPacker::copy_bldg_row(i16 src_row, i16 dst_row)
{
    for (i16 c = 0; c < 3; c++) {
        assets_.bldg_sprites_a[dst_row][c] = assets_.bldg_sprites_a[src_row][c];
        assets_.bldg_sprites_b[dst_row][c] = assets_.bldg_sprites_b[src_row][c];
    }
}

/* Mirror center column [row][1] into left [0] and right [2] columns */
void AssetPacker::mirror_bldg_row(i16 row)
{
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
}

/* Mirror center column into left/right for 3 consecutive rows */
void AssetPacker::mirror_bldg_3x3(i16 row)
{
    assets_.bldg_sprites_a[row][0]     = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2]     = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row + 1][0] = assets_.bldg_sprites_a[row + 1][1];
    assets_.bldg_sprites_a[row + 1][2] = assets_.bldg_sprites_a[row + 1][1];
    assets_.bldg_sprites_a[row + 2][0] = assets_.bldg_sprites_a[row + 2][1];
    assets_.bldg_sprites_a[row + 2][2] = assets_.bldg_sprites_a[row + 2][1];

    assets_.bldg_sprites_b[row][0]     = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2]     = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row + 1][0] = assets_.bldg_sprites_b[row + 1][1];
    assets_.bldg_sprites_b[row + 1][2] = assets_.bldg_sprites_b[row + 1][1];
    assets_.bldg_sprites_b[row + 2][0] = assets_.bldg_sprites_b[row + 2][1];
    assets_.bldg_sprites_b[row + 2][2] = assets_.bldg_sprites_b[row + 2][1];
}

/* Write large buffer to file descriptor */
void AssetPacker::write_large(int fd, void *buf, u32 len)
{
    const u8 *p = static_cast<const u8 *>(buf);

    while (len != 0U) {
        const u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)fs_.write(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Read large buffer from file descriptor */
void AssetPacker::read_large(int fd, void *buf, u32 len)
{
    u8 *p = static_cast<u8 *>(buf);

    while (len != 0U) {
        const u32 chunk = (len >= 0xC000UL) ? 0xC000UL : len;
        (void)fs_.read(fd, p, chunk);
        p += chunk;
        len -= chunk;
    }
}

/* Build an AnimTable linking animation specs to DatEntry frames */
AnimTable *AssetPacker::build_anim_table(const AnimSpec *specs, u16 count)
{
    AnimTable *tbl;

    if (assets_.anim_table_count < 0x4FU) {
        tbl = &assets_.anim_tables[assets_.anim_table_count];
        assets_.anim_table_count++;
    } else {
        assets_.fatal_error(0x36);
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
                tbl->frames[slot] = next_dat_entry();
            } else {
                (void)next_dat_entry();
            }
        }
    }
    return tbl;
}

/* Write raw buffer into STRONG.DAT, free buffer, return DatEntry */
DatEntry *AssetPacker::pack_raw(void *buf, u32 size)
{
    DatEntry *entry = next_dat_entry();

    entry->size   = size;
    entry->flag   = 0U;
    entry->offset = assets_.dat_write_pos();
    entry->data   = nullptr;
    assets_.advance_dat_write_pos(size);

    write_large(assets_.dat_out_fd(), buf, size);
    assets_.free(buf);
    return entry;
}

/* Inspect resource type byte (0..5), pack into STRONG.DAT, free buffer */
DatEntry *AssetPacker::pack_typed(void *buf)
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
        assets_.fatal_error(0x18);
    }

    DatEntry *entry = next_dat_entry();

    entry->size   = size;
    entry->flag   = 0U;
    entry->offset = assets_.dat_write_pos();
    entry->data   = nullptr;
    assets_.advance_dat_write_pos(size);

    if (config_.debug_flag != 0U) {
        std::printf("type %d len %lu \r", static_cast<int>(*p), static_cast<unsigned long>(size));
    }

    write_large(assets_.dat_out_fd(), buf, size);
    assets_.free(buf);
    return entry;
}

/* Convert Creative Voice (.VOC) time constant byte to Hz sample rate */
u16 AssetPacker::voc_sample_rate(u8 sr_byte) noexcept
{
    return static_cast<u16>(1000000UL / static_cast<u32>(256U - static_cast<u32>(sr_byte)));
}

/* Load or pack all 138 (.VOC / .XMI) audio resources into AssetStore::snd_entries */
void AssetPacker::load_sounds(char pack_mode)
{
    u8 hdr[32];
    u32 max_len = 0U;

    for (i16 i = 0; i < 0x8A; i++) {
        if (!pack_mode) {
            assets_.snd_entries[i] = next_dat_entry();
        } else {
            const i16 file_id = AssetStore::kSndFileIds[static_cast<size_t>(i)];
            int fh;
            u32 len;
            u8 *buf;
            if (AssetStore::kSndIsVoc[static_cast<size_t>(i)] != 0U) {
                fh = assets_.open_file(file_id);
                if (assets_.read_file(static_cast<i16>(fh), hdr, 0x20UL) != 0U) {
                    assets_.fatal_error(0x20);
                }
                len = static_cast<u32>(hdr[27]) + (static_cast<u32>(hdr[28]) << 8) +
                      (static_cast<u32>(hdr[29]) << 16) - 2UL;
                buf = static_cast<u8 *>(assets_.alloc(len + 13UL));
                assets_.snd_entries[i] = buf;
                buf[0] = 3U;
                wr_u32_le(buf + 1, 0UL);
                wr_u16_le(buf + 5, static_cast<u16>(len));
                if (len >= max_len) {
                    max_len = len + 13UL;
                }
                if (assets_.read_file(static_cast<i16>(fh), buf + 13, len) != 0U) {
                    assets_.fatal_error(0x20);
                }
                wr_u16_le(buf + 11, voc_sample_rate(hdr[30]));
            } else {
                len = assets_.get_file_size(file_id);
                buf = static_cast<u8 *>(assets_.alloc(len + 13UL));
                assets_.snd_entries[i] = buf;
                buf[0] = 3U;
                wr_u32_le(buf + 1, 0UL);
                wr_u16_le(buf + 5, static_cast<u16>(len));
                fh = assets_.open_file(file_id);
                if (assets_.read_file(static_cast<i16>(fh), buf + 13, len) != 0U) {
                    assets_.fatal_error(0x20);
                }
                wr_u16_le(buf + 11, 0U);
            }
            assets_.close_file(static_cast<i16>(fh));
            assets_.snd_entries[i] = pack_typed(assets_.snd_entries[i]);
        }
    }
    (void)max_len;
}

/* Allocate and initialize the next DatEntry slot without writing data */
DatEntry *AssetPacker::alloc_dat_entry(u32 size)
{
    DatEntry *entry = next_dat_entry();

    entry->size   = size;
    entry->flag   = 0U;
    entry->offset = assets_.dat_write_pos();
    entry->data   = nullptr;
    assets_.advance_dat_write_pos(size);
    return entry;
}

/* Write a non-empty raw blob to STRONG.DAT and allocate its DatEntry */
DatEntry *AssetPacker::write_dat_blob(void *buf, u32 size)
{
    if (size == 0U) {
        assets_.fatal_error(0x58);
    }
    write_large(assets_.dat_out_fd(), buf, size);
    return alloc_dat_entry(size);
}

/* Pack a disk file (optionally +15B padded) into STRONG.DAT */
DatEntry *AssetPacker::pack_file(const char *path, char pad_para)
{
    const int fd = fs_.open_read(path);
    if (fd < 0) {
        assets_.fatal_error(0x23);
    }

    const i32 sz = fs_.size(fd);
    u32 rem = (sz > 0) ? static_cast<u32>(sz) : 0UL;
    if (pad_para != 0) {
        rem += 15UL;
    }

    DatEntry *entry = alloc_dat_entry(rem);

    void *buf = (rem >= 0xC000UL) ? assets_.alloc(0xC000UL) : assets_.alloc(rem);

    while (rem != 0U) {
        const u32 chunk = (rem >= 0xC000UL) ? 0xC000UL : rem;
        std::memset(buf, 0, static_cast<size_t>(chunk));
        (void)fs_.read(fd, buf, chunk);
        write_large(assets_.dat_out_fd(), buf, chunk);
        rem -= chunk;
    }

    fs_.close(fd);
    assets_.free(buf);
    return entry;
}

/* Free cached RAM payload of a DatEntry if loaded */
void AssetPacker::unload_entry(DatEntry *entry)
{
    if (entry != nullptr && entry->data != nullptr) {
        assets_.free(entry->data);
        entry->data = nullptr;
    }
}

/* Clear a DatEntry's cached data pointer without freeing */
void AssetPacker::detach_entry(DatEntry *entry) noexcept
{
    if (entry != nullptr) {
        entry->data = nullptr;
    }
}

/* Runtime bootstrap of VGA palette, pal_hdr & 3 bitmap fonts (cursor blit stays in app_boot.cpp) */
void AssetPacker::init_gfx()
{
    u8 pal[768];

    void *p = assets_.load(assets_.pal_entry);
    unload_entry(palette_.unpack_season_palette(p, pal));
    video_.set_palette(pal);
    unload_entry(assets_.pal_entry);

    p = assets_.load(assets_.pal_hdr_entry);
    std::memcpy(hud_.pal_hdr.data(), p, 8U);
    unload_entry(assets_.pal_hdr_entry);

    u8 *fb_buf = static_cast<u8 *>(assets_.alloc(0xFA0FUL));

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    blitter_.blit_rle(assets_.font_entry_1, 0, fb_buf);
    unload_entry(assets_.font_entry_1);
    assets_.font = FontRenderer::parse(assets_, fb_buf);

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    blitter_.blit_rle(assets_.font_entry_2, 0, fb_buf);
    unload_entry(assets_.font_entry_2);
    assets_.font_2 = FontRenderer::parse(assets_, fb_buf);

    gfx_fill_rect(0, 0, 319, 199, 0, fb_buf);
    blitter_.blit_rle(assets_.font_entry_3, 0, fb_buf);
    unload_entry(assets_.font_entry_3);
    assets_.font_3 = FontRenderer::parse(assets_, fb_buf);
    assets_.font_4 = assets_.font_3;

    assets_.free(fb_buf);
}

/* Load or pack all 17 Sound/MIDI driver binaries into DatEntry tables */
void AssetPacker::load_sound_drivers(char pack_mode)
{
    if (pack_mode != 0) {
        assets_.drv_midpak_ad        = pack_file("midpak.ad", 0);
        assets_.drv_cmidpak          = pack_file("cmidpak.com", 1);
        assets_.dig_drv_entries[0]   = pack_file("ibmsnd.com", 1);
        assets_.dig_drv_entries[1]   = pack_file("sblaster.com", 1);
        assets_.dig_drv_entries[2]   = nullptr;
        assets_.dig_drv_entries[3]   = pack_file("fibmbak.com", 1);
        assets_.dig_drv_entries[4]   = pack_file("sbpro.com", 1);
        assets_.dig_drv_entries[5]   = assets_.dig_drv_entries[4];
        assets_.dig_drv_entries[6]   = pack_file("paudio.com", 1);
        assets_.dig_drv_entries[7]   = assets_.dig_drv_entries[1];
        assets_.dig_drv_entries[8]   = pack_file("adlib.com", 1);
        assets_.dig_drv_entries[9]   = pack_file("adlibg.com", 1);
        assets_.dig_drv_entries[10]  = nullptr;

        assets_.midi_drv_entries[0]  = nullptr;
        assets_.midi_drv_entries[1]  = pack_file("sbfm.adv", 1);
        assets_.midi_drv_entries[2]  = nullptr;
        assets_.midi_drv_entries[3]  = nullptr;
        assets_.midi_drv_entries[4]  = pack_file("sbp2fm.adv", 1);
        assets_.midi_drv_entries[5]  = pack_file("sbp1fm.adv", 1);
        assets_.midi_drv_entries[6]  = pack_file("pasfm.adv", 1);
        assets_.midi_drv_entries[7]  = pack_file("pasopl.adv", 1);
        assets_.midi_drv_entries[8]  = pack_file("adlib.adv", 1);
        assets_.midi_drv_entries[9]  = pack_file("adlibg.adv", 1);
        assets_.midi_drv_entries[10] = pack_file("mt32mpu.adv", 1);
    } else {
        assets_.drv_midpak_ad        = next_dat_entry();
        assets_.drv_cmidpak          = next_dat_entry();
        assets_.dig_drv_entries[0]   = next_dat_entry();
        assets_.dig_drv_entries[1]   = next_dat_entry();
        assets_.dig_drv_entries[2]   = nullptr;
        assets_.dig_drv_entries[3]   = next_dat_entry();
        assets_.dig_drv_entries[4]   = next_dat_entry();
        assets_.dig_drv_entries[5]   = assets_.dig_drv_entries[4];
        assets_.dig_drv_entries[6]   = next_dat_entry();
        assets_.dig_drv_entries[7]   = assets_.dig_drv_entries[1];
        assets_.dig_drv_entries[8]   = next_dat_entry();
        assets_.dig_drv_entries[9]   = next_dat_entry();
        assets_.dig_drv_entries[10]  = nullptr;

        assets_.midi_drv_entries[0]  = nullptr;
        assets_.midi_drv_entries[1]  = next_dat_entry();
        assets_.midi_drv_entries[2]  = nullptr;
        assets_.midi_drv_entries[3]  = nullptr;
        assets_.midi_drv_entries[4]  = next_dat_entry();
        assets_.midi_drv_entries[5]  = next_dat_entry();
        assets_.midi_drv_entries[6]  = next_dat_entry();
        assets_.midi_drv_entries[7]  = next_dat_entry();
        assets_.midi_drv_entries[8]  = next_dat_entry();
        assets_.midi_drv_entries[9]  = next_dat_entry();
        assets_.midi_drv_entries[10] = next_dat_entry();
    }
}

/* Slice and pack a 3x3 grid of anchored building sprites from 1-2 LBMs */
void AssetPacker::pack_bldg_pair(i16 lbm1_id, i16 lbm2_id, i16 base_row)
{
    LbmImage *lbm = load_sprite_lbm(lbm1_id);
    assets_.bldg_sprites_a[base_row][0]     = pack_typed(blitter_.capture_anchored(lbm->pixels,   0, 130,  99, 194, 0x1A, -1));
    assets_.bldg_sprites_a[base_row][1]     = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 0x1A, -1));
    assets_.bldg_sprites_a[base_row][2]     = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 0x1A, -1));
    assets_.bldg_sprites_a[base_row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels,   0,  65,  99, 129, 0x1A, -1));
    assets_.bldg_sprites_a[base_row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100,  65, 199, 129, 0x1A, -1));
    assets_.bldg_sprites_a[base_row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200,  65, 299, 129, 0x1A, -1));
    assets_.bldg_sprites_a[base_row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels,   0,   0,  99,  64, 0x1A, -1));
    assets_.bldg_sprites_a[base_row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100,   0, 199,  64, 0x1A, -1));
    assets_.bldg_sprites_a[base_row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200,   0, 299,  64, 0x1A, -1));
    free_lbm(lbm);

    if (lbm2_id != 0) {
        lbm = load_sprite_lbm(lbm2_id);
        assets_.bldg_sprites_b[base_row][0]     = pack_typed(blitter_.capture_anchored(lbm->pixels,   0, 130,  99, 194, 0x1A, -1));
        assets_.bldg_sprites_b[base_row][1]     = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 0x1A, -1));
        assets_.bldg_sprites_b[base_row][2]     = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 0x1A, -1));
        assets_.bldg_sprites_b[base_row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels,   0,  65,  99, 129, 0x1A, -1));
        assets_.bldg_sprites_b[base_row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100,  65, 199, 129, 0x1A, -1));
        assets_.bldg_sprites_b[base_row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200,  65, 299, 129, 0x1A, -1));
        assets_.bldg_sprites_b[base_row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels,   0,   0,  99,  64, 0x1A, -1));
        assets_.bldg_sprites_b[base_row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100,   0, 199,  64, 0x1A, -1));
        assets_.bldg_sprites_b[base_row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200,   0, 299,  64, 0x1A, -1));
        free_lbm(lbm);
    }
}

} // namespace stronghold
