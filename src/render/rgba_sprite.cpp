/*
 * rgba_sprite.cpp: Tier-2 32-bit straight-alpha RGBA sprite loader (TGA type 2 & 10)
 *                  and 8-bit paletted-to-RGBA32 converter with optional drop shadow.
 */
#include "rgba_sprite.hpp"

#include <utility>

namespace stronghold {

namespace {

constexpr u32 kMaxTgaBytes = 16U * 1024U * 1024U;
constexpr u16 kMaxTgaDim   = 4096U;

u16 rd_u16_le_tga(const u8 *p) noexcept
{
    return static_cast<u16>(static_cast<u16>(p[0]) | (static_cast<u16>(p[1]) << 8));
}

i16 rd_i16_le_tga(const u8 *p) noexcept
{
    return static_cast<i16>(rd_u16_le_tga(p));
}

u32 decode_bgra_pixel(const u8 *p) noexcept
{
    return (static_cast<u32>(p[3]) << 24) |
           (static_cast<u32>(p[2]) << 16) |
           (static_cast<u32>(p[1]) << 8) |
           static_cast<u32>(p[0]);
}

void store_tga_pixel(std::vector<u32> &dst, size_t linear_idx, u16 w, u16 h,
                     bool top_down, bool right_to_left, u32 argb) noexcept
{
    const u16 file_y = static_cast<u16>(linear_idx / static_cast<size_t>(w));
    const u16 file_x = static_cast<u16>(linear_idx % static_cast<size_t>(w));
    const u16 dst_y  = top_down ? file_y : static_cast<u16>(h - 1U - file_y);
    const u16 dst_x  = right_to_left ? static_cast<u16>(w - 1U - file_x) : file_x;
    dst[static_cast<size_t>(dst_y) * static_cast<size_t>(w) + static_cast<size_t>(dst_x)] = argb;
}

} // namespace

bool RgbaSprite::load_tga(IFileSystem &fs, const char *path, RgbaSprite &out)
{
    if (path == nullptr) {
        return false;
    }

    const int fd = fs.open_read(path);
    if (fd < 0) {
        return false;
    }

    const i32 fsize = fs.size(fd);
    if (fsize < 18 || static_cast<u32>(fsize) > kMaxTgaBytes) {
        fs.close(fd);
        return false;
    }

    std::vector<u8> raw(static_cast<size_t>(fsize));
    size_t total_read = 0U;
    while (total_read < raw.size()) {
        const i32 got = fs.read(fd, raw.data() + total_read,
                                static_cast<u32>(raw.size() - total_read));
        if (got <= 0) {
            break;
        }
        total_read += static_cast<size_t>(got);
    }
    fs.close(fd);

    if (total_read != raw.size()) {
        return false;
    }

    const u8 *hdr      = raw.data();
    const u8 id_len    = hdr[0];
    const u8 cmap_type = hdr[1];
    const u8 img_type  = hdr[2];
    const i16 x_origin = rd_i16_le_tga(hdr + 8);
    const i16 y_origin = rd_i16_le_tga(hdr + 10);
    const u16 w        = rd_u16_le_tga(hdr + 12);
    const u16 h        = rd_u16_le_tga(hdr + 14);
    const u8 bpp       = hdr[16];
    const u8 desc      = hdr[17];

    if (cmap_type != 0U || (img_type != 2U && img_type != 10U) || bpp != 32U ||
        w == 0U || h == 0U || w > kMaxTgaDim || h > kMaxTgaDim) {
        return false;
    }

    const size_t pixel_off = 18U + static_cast<size_t>(id_len);
    if (pixel_off > raw.size()) {
        return false;
    }

    const size_t total_px = static_cast<size_t>(w) * static_cast<size_t>(h);
    const u8 *src         = raw.data() + pixel_off;
    const size_t rem      = raw.size() - pixel_off;
    const bool top_down   = (desc & 0x20U) != 0U;
    const bool rtl        = (desc & 0x10U) != 0U;

    std::vector<u32> decoded(total_px, 0U);

    if (img_type == 2U) {
        if (rem < total_px * 4U) {
            return false;
        }
        for (size_t i = 0U; i < total_px; i++) {
            store_tga_pixel(decoded, i, w, h, top_down, rtl, decode_bgra_pixel(src + i * 4U));
        }
    } else {
        size_t px_i = 0U;
        size_t pos  = 0U;
        while (px_i < total_px) {
            if (pos >= rem) {
                return false;
            }
            const u8 pkt     = src[pos++];
            const size_t cnt = static_cast<size_t>(pkt & 0x7FU) + 1U;
            if (px_i + cnt > total_px) {
                return false;
            }
            if ((pkt & 0x80U) != 0U) {
                if (pos + 4U > rem) {
                    return false;
                }
                const u32 argb = decode_bgra_pixel(src + pos);
                pos += 4U;
                for (size_t k = 0U; k < cnt; k++) {
                    store_tga_pixel(decoded, px_i + k, w, h, top_down, rtl, argb);
                }
            } else {
                if (pos + cnt * 4U > rem) {
                    return false;
                }
                for (size_t k = 0U; k < cnt; k++) {
                    store_tga_pixel(decoded, px_i + k, w, h, top_down, rtl,
                                    decode_bgra_pixel(src + pos));
                    pos += 4U;
                }
            }
            px_i += cnt;
        }
    }

    out.width    = w;
    out.height   = h;
    out.anchor_x = x_origin;
    out.anchor_y = (top_down && y_origin == static_cast<i16>(h)) ? 0 : y_origin;
    out.pixels   = std::move(decoded);
    return true;
}

RgbaSprite RgbaSprite::from_paletted_rect(const u8 *src, u16 w, u16 h, const u32 *pal_lut32,
                                          bool add_drop_shadow, i16 anchor_x, i16 anchor_y)
{
    RgbaSprite spr;
    if (src == nullptr || pal_lut32 == nullptr || w == 0U || h == 0U) {
        return spr;
    }

    spr.width    = w;
    spr.height   = h;
    spr.anchor_x = anchor_x;
    spr.anchor_y = anchor_y;
    spr.pixels.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0U);

    for (u16 y = 0U; y < h; y++) {
        const size_t row_off = static_cast<size_t>(y) * static_cast<size_t>(w);
        for (u16 x = 0U; x < w; x++) {
            const u8 idx = src[row_off + static_cast<size_t>(x)];
            if (idx != 0U) {
                spr.pixels[row_off + static_cast<size_t>(x)] =
                    0xFF000000U | (pal_lut32[idx] & 0x00FFFFFFU);
            }
        }
    }

    if (add_drop_shadow && w > 1U && h > 1U) {
        constexpr u32 kShadowPixel = 110U << 24;
        for (u16 y = 0U; y < static_cast<u16>(h - 1U); y++) {
            const size_t row_off  = static_cast<size_t>(y) * static_cast<size_t>(w);
            const size_t next_off = row_off + static_cast<size_t>(w);
            for (u16 x = 0U; x < static_cast<u16>(w - 1U); x++) {
                if (src[row_off + static_cast<size_t>(x)] != 0U &&
                    src[next_off + static_cast<size_t>(x + 1U)] == 0U) {
                    spr.pixels[next_off + static_cast<size_t>(x + 1U)] = kShadowPixel;
                }
            }
        }
    }

    return spr;
}

} // namespace stronghold
