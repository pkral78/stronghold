/*
 * sprite_blit.cpp: SpriteBlitter — RLE sprite compressor/blitter, isometric
 *                  perspective scaling, dithering & building animation frames.
 */
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "endian.hpp"
#include "world_map.hpp"
#include "data_tables.hpp"
#include "gfx.hpp"
#include "sprite_blitter.hpp"

namespace stronghold {

namespace {

using RowDecodeFn = i16 (*)(const u8 *rle_src, u8 *row_buf, i16 width);

constexpr i16   kFbWidth  = 320;
constexpr i16   kFbHeight = 200;
constexpr float kZBias    = 0.25f;

enum class RowTintMode : u8 {
    None,
    RemapLut,
    Dither
};

struct ClippedViewport {
    i16  x1;
    i16  y1;
    i16  x2;
    i16  y2;
    bool valid;
};

ClippedViewport clamp_viewport(const RectBuf &clip) noexcept
{
    const i16 x1 = (clip.x1 < 0) ? 0 : clip.x1;
    const i16 y1 = (clip.y1 < 0) ? 0 : clip.y1;
    const i16 x2 = (clip.x2 >= kFbWidth) ? static_cast<i16>(kFbWidth - 1) : clip.x2;
    const i16 y2 = (clip.y2 >= kFbHeight) ? static_cast<i16>(kFbHeight - 1) : clip.y2;
    return { x1, y1, x2, y2, (x1 <= x2 && y1 <= y2) };
}

u32 compute_shade_256(float sun_vis) noexcept
{
    if (sun_vis <= 0.0f) {
        return 195U;
    }
    if (sun_vis >= 1.0f) {
        return 256U;
    }
    const float factor = 0.76f + 0.24f * sun_vis;
    return static_cast<u32>(factor * 256.0f + 0.5f);
}

u32 modulate_rgb32(u32 rgb, u32 shade_256) noexcept
{
    if (shade_256 >= 256U) {
        return rgb & 0x00FFFFFFU;
    }
    const u32 r = (((rgb >> 16) & 0xFFU) * shade_256) >> 8;
    const u32 g = (((rgb >> 8)  & 0xFFU) * shade_256) >> 8;
    const u32 b = ((rgb         & 0xFFU) * shade_256) >> 8;
    return (r << 16) | (g << 8) | b;
}

u32 blend_alpha_rgb32(u32 src_rgb, u8 alpha, u32 dst_rgb) noexcept
{
    if (alpha == 255U) {
        return src_rgb & 0x00FFFFFFU;
    }
    const u32 a     = static_cast<u32>(alpha);
    const u32 inv_a = 255U - a;
    const u32 r = (((src_rgb >> 16) & 0xFFU) * a + ((dst_rgb >> 16) & 0xFFU) * inv_a + 128U) >> 8;
    const u32 g = (((src_rgb >> 8)  & 0xFFU) * a + ((dst_rgb >> 8)  & 0xFFU) * inv_a + 128U) >> 8;
    const u32 b = ((src_rgb         & 0xFFU) * a + (dst_rgb         & 0xFFU) * inv_a + 128U) >> 8;
    return (r << 16) | (g << 8) | b;
}

void write_zbuf_pixel(u32 *rgb_fb, float *zbuf, i16 zbuf_w, const RectBuf &clip,
                      i16 x, i16 y, u32 rgb, u8 alpha, float depth_z) noexcept
{
    if (alpha == 0U) {
        return;
    }
    const size_t fb_off = static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) +
                          static_cast<size_t>(x);
    if (zbuf != nullptr && zbuf_w > 0) {
        const size_t zi = static_cast<size_t>(y - clip.y1) * static_cast<size_t>(zbuf_w) +
                          static_cast<size_t>(x - clip.x1);
        if (depth_z > zbuf[zi] + kZBias) {
            return;
        }
        rgb_fb[fb_off] = (alpha == 255U)
            ? (rgb & 0x00FFFFFFU)
            : blend_alpha_rgb32(rgb, alpha, rgb_fb[fb_off]);
        if (alpha >= 128U) {
            zbuf[zi] = depth_z;
        }
        return;
    }
    rgb_fb[fb_off] = (alpha == 255U)
        ? (rgb & 0x00FFFFFFU)
        : blend_alpha_rgb32(rgb, alpha, rgb_fb[fb_off]);
}

void blit_rgba32_impl(const RgbaSprite &spr, i16 x, i16 y, const RectBuf &clip,
                      u32 *rgb_fb, float *zbuf, i16 zbuf_w, float depth_z,
                      float sun_vis, u8 scale_16, bool flip_x) noexcept
{
    if (rgb_fb == nullptr || spr.empty() || scale_16 == 0U) {
        return;
    }
    if (spr.pixels.size() < static_cast<size_t>(spr.width) * static_cast<size_t>(spr.height)) {
        return;
    }
    const ClippedViewport vp = clamp_viewport(clip);
    if (!vp.valid) {
        return;
    }
    if (scale_16 > 16U) {
        scale_16 = 16U;
    }

    i16 dst_x = x;
    i16 dst_y = y;
    if (spr.anchor_x != 0 || spr.anchor_y != 0) {
        const i16 eff_ax = flip_x
            ? static_cast<i16>(static_cast<i16>(spr.width) - 1 - spr.anchor_x)
            : spr.anchor_x;
        dst_x = static_cast<i16>(x - ((static_cast<i32>(scale_16) * static_cast<i32>(eff_ax)) >> 4));
        dst_y = static_cast<i16>(y - ((static_cast<i32>(scale_16) * static_cast<i32>(spr.anchor_y)) >> 4));
    }

    i16 skip;
    i16 dx;
    if (dst_x < vp.x1) {
        if (static_cast<i32>(vp.x1) - static_cast<i32>(dst_x) >= static_cast<i32>(spr.width)) {
            return;
        }
        skip = static_cast<i16>(vp.x1 - dst_x);
        dx   = vp.x1;
    } else {
        dx   = dst_x;
        skip = 0;
    }
    const i16 draw_w = static_cast<i16>(vp.x2 - dx + 1);
    if (draw_w <= 0) {
        return;
    }

    const u16 mask      = HudState::kScaleMasks[scale_16];
    const u32 shade_256 = compute_shade_256(sun_vis);
    i16 cur_y           = dst_y;
    u16 row_bit         = 1U;

    for (u16 row = 0U; row < spr.height && cur_y <= vp.y2; row++) {
        if ((mask & row_bit) != 0U) {
            if (cur_y >= vp.y1) {
                const size_t row_base = static_cast<size_t>(row) * static_cast<size_t>(spr.width);
                u16 col_mask = mask;
                i16 col_skip = skip;
                i16 dst_i    = 0;
                for (u16 src_i = 0U; src_i < spr.width && dst_i < draw_w; src_i++) {
                    if ((col_mask & 1U) != 0U) {
                        if (col_skip > 0) {
                            col_skip--;
                        } else {
                            const u16 sx   = flip_x ? static_cast<u16>(spr.width - 1U - src_i) : src_i;
                            const u32 argb = spr.pixels[row_base + static_cast<size_t>(sx)];
                            const u8 alpha = static_cast<u8>((argb >> 24) & 0xFFU);
                            if (alpha != 0U) {
                                const u32 shaded = modulate_rgb32(argb, shade_256);
                                write_zbuf_pixel(rgb_fb, zbuf, zbuf_w, clip,
                                                 static_cast<i16>(dx + dst_i), cur_y,
                                                 shaded, alpha, depth_z);
                            }
                            dst_i++;
                        }
                    }
                    col_mask = static_cast<u16>((col_mask >> 1) | ((col_mask & 1U) << 15));
                }
            }
            cur_y++;
        }
        row_bit = (row_bit == 0x8000U) ? 1U : static_cast<u16>(row_bit << 1);
    }
}

void blit_scaled_paletted_row_rgb32_zbuf(u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                         const RectBuf &clip, i16 y, i16 dx,
                                         const u8 *row_buf, i16 skip, i16 w, i16 draw_w,
                                         u16 scale_mask, const u32 *pal_lut32,
                                         float depth_z, u32 shade_256) noexcept
{
    i16 row_i = 0;
    i16 dst_i = 0;
    while (dst_i < draw_w && row_i < w) {
        if ((scale_mask & 1U) != 0U) {
            if (skip > 0) {
                skip--;
            } else {
                const u8 px = row_buf[row_i];
                if (px != 0U) {
                    const u32 shaded = modulate_rgb32(pal_lut32[px], shade_256);
                    write_zbuf_pixel(rgb_fb, zbuf, zbuf_w, clip,
                                     static_cast<i16>(dx + dst_i), y,
                                     shaded, 255U, depth_z);
                }
                dst_i++;
            }
        }
        row_i++;
        scale_mask = static_cast<u16>((scale_mask >> 1) | ((scale_mask & 1U) << 15));
    }
}

void blit_slanted_row_rgb32_zbuf(u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                 const RectBuf &clip, i16 y, i16 x, const u8 *row_buf,
                                 u16 skip, u16 src_w, u16 max_w, u16 mask,
                                 i16 dx, i16 dy_q, i16 dy_rem, i16 dy_sgn,
                                 const ClippedViewport &vp, const u32 *pal_lut32,
                                 float depth_z, u32 shade_256) noexcept
{
    i16 err   = static_cast<i16>(dx >> 1);
    u16 bit   = 1U;
    u16 seen  = 0U;
    u16 drawn = 0U;

    for (u16 src_i = 0U; src_i < src_w; src_i++) {
        if ((mask & bit) != 0U) {
            if (seen >= skip) {
                const u8 px = row_buf[src_i];
                if (px != 0U && x >= vp.x1 && x <= vp.x2 && y >= vp.y1 && y <= vp.y2) {
                    const u32 shaded = modulate_rgb32(pal_lut32[px], shade_256);
                    write_zbuf_pixel(rgb_fb, zbuf, zbuf_w, clip, x, y, shaded, 255U, depth_z);
                }
                x++;
                drawn++;
                if (drawn >= max_w) {
                    return;
                }
            }
            seen++;
            err = static_cast<i16>(err + dy_rem);
            y   = static_cast<i16>(y + dy_q);
            if (err >= dx) {
                y   = static_cast<i16>(y + dy_sgn);
                err = static_cast<i16>(err - dx);
            }
        }
        bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
    }
}

u8 outcode_rect(i16 x, i16 y, const ClippedViewport &vp) noexcept
{
    u8 code = 0U;
    if (x < vp.x1) code = static_cast<u8>(code + 1U);
    if (x > vp.x2) code = static_cast<u8>(code + 4U);
    if (y < vp.y1) code = static_cast<u8>(code + 2U);
    if (y > vp.y2) code = static_cast<u8>(code + 8U);
    return code;
}

void draw_clipped_line_rgb32_zbuf(i16 x1, i16 y1, i16 x2, i16 y2, u32 rgb,
                                  const RectBuf &clip, const ClippedViewport &vp,
                                  u32 *rgb_fb, float *zbuf, i16 zbuf_w, float depth_z) noexcept
{
    u8 code1 = outcode_rect(x1, y1, vp);
    u8 code2 = outcode_rect(x2, y2, vp);
    bool need_clip = (code1 != 0U || code2 != 0U);
    u8 reject      = static_cast<u8>(code1 & code2);

    while (reject == 0U && need_clip) {
        if (code1 == 0U) {
            std::swap(code1, code2);
            std::swap(x1, x2);
            std::swap(y1, y2);
        }
        if ((code1 & 1U) != 0U) {
            y1 = static_cast<i16>(y1 + static_cast<i16>(static_cast<i32>(y2 - y1) * static_cast<i32>(vp.x1 - x1) / static_cast<i32>(x2 - x1)));
            x1 = vp.x1;
        } else if ((code1 & 2U) != 0U) {
            x1 = static_cast<i16>(x1 + static_cast<i16>(static_cast<i32>(x2 - x1) * static_cast<i32>(vp.y1 - y1) / static_cast<i32>(y2 - y1)));
            y1 = vp.y1;
        } else if ((code1 & 4U) != 0U) {
            y1 = static_cast<i16>(y1 + static_cast<i16>(static_cast<i32>(y2 - y1) * static_cast<i32>(vp.x2 - x1) / static_cast<i32>(x2 - x1)));
            x1 = vp.x2;
        } else if ((code1 & 8U) != 0U) {
            x1 = static_cast<i16>(x1 + static_cast<i16>(static_cast<i32>(x2 - x1) * static_cast<i32>(vp.y2 - y1) / static_cast<i32>(y2 - y1)));
            y1 = vp.y2;
        }
        code1     = outcode_rect(x1, y1, vp);
        need_clip = (code1 != 0U || code2 != 0U);
        reject    = static_cast<u8>(code1 & code2);
    }

    if (need_clip) {
        return;
    }

    i32 dx = static_cast<i32>(x2) - static_cast<i32>(x1);
    if (dx == 0) {
        if (y2 < y1) {
            std::swap(y1, y2);
        }
        for (i16 y = y1; y <= y2; y++) {
            write_zbuf_pixel(rgb_fb, zbuf, zbuf_w, clip, x1, y, rgb, 255U, depth_z);
        }
        return;
    }
    if (dx < 0) {
        dx = -dx;
        std::swap(x1, x2);
        std::swap(y1, y2);
    }

    i32 dy = static_cast<i32>(y2) - static_cast<i32>(y1);
    if (dy == 0) {
        for (i16 x = x1; x <= x2; x++) {
            write_zbuf_pixel(rgb_fb, zbuf, zbuf_w, clip, x, y1, rgb, 255U, depth_z);
        }
        return;
    }
    const i32 y_step = (dy < 0) ? -1 : 1;
    if (dy < 0) {
        dy = -dy;
    }

    i32 x = x1;
    i32 y = y1;
    if (dy <= dx) {
        const i32 inc_no_step = dy * 2;
        i32 err               = inc_no_step - dx;
        const i32 inc_step    = err - dx;
        const i32 count       = dx + 1;
        for (i32 i = 0; i < count; i++) {
            write_zbuf_pixel(rgb_fb, zbuf, zbuf_w, clip, static_cast<i16>(x), static_cast<i16>(y), rgb, 255U, depth_z);
            x++;
            if (err >= 0) {
                y += y_step;
                err += inc_step;
            } else {
                err += inc_no_step;
            }
        }
    } else {
        const i32 inc_no_step = dx * 2;
        i32 err               = inc_no_step - dy;
        const i32 inc_step    = err - dy;
        const i32 count       = dy + 1;
        for (i32 i = 0; i < count; i++) {
            write_zbuf_pixel(rgb_fb, zbuf, zbuf_w, clip, static_cast<i16>(x), static_cast<i16>(y), rgb, 255U, depth_z);
            y += y_step;
            if (err >= 0) {
                x++;
                err += inc_step;
            } else {
                err += inc_no_step;
            }
        }
    }
}

void blit_slanted_row(u8 *vga, i16 y, i16 x, const u8 *row_buf,
                      u16 skip, u16 src_w, u16 max_w, u16 mask,
                      i16 dx, i16 dy_q, i16 dy_rem, i16 dy_sgn,
                      i16 cy1, i16 cy2)
{
    i16 err = static_cast<i16>(dx >> 1);
    u16 bit = 1U;
    u16 seen = 0U;
    u16 drawn = 0U;

    for (u16 src_i = 0U; src_i < src_w; src_i++) {
        if (mask & bit) {
            if (seen >= skip) {
                if (row_buf[src_i] != 0U && y >= cy1 && y <= cy2) {
                    vga[static_cast<i32>(y) * 320 + static_cast<i32>(x)] = row_buf[src_i];
                }
                x++;
                drawn++;
                if (drawn >= max_w) {
                    return;
                }
            }
            seen++;
            err = static_cast<i16>(err + dy_rem);
            y = static_cast<i16>(y + dy_q);
            if (err >= dx) {
                y = static_cast<i16>(y + dy_sgn);
                err = static_cast<i16>(err - dx);
            }
        }
        bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
    }
}

} // namespace

u8 *SpriteBlitter::compress_rect(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len)
{
    const i16 w = static_cast<i16>(x2 - x1 + 1);
    const i16 h = static_cast<i16>(y2 - y1 + 1);
    const u16 max_rle = static_cast<u16>((w + (static_cast<u16>(w) >> 7) + 2) * h);
    u8 *base = static_cast<u8 *>(assets_.alloc(static_cast<u32>(max_rle) + hdr_len - 1U));
    u8 *hdr = base + hdr_len - 10;
    u8 *src_p = src + static_cast<i32>(y1) * 320 + static_cast<i32>(x1);
    u8 *dst_p = base + hdr_len - 1;

    i16 rows = h;
    while (rows != 0) {
        const i16 n = rle_encode_row(src_p, dst_p, w);
        dst_p += n;
        src_p += 320;
        rows--;
    }

    const u16 rle_len = static_cast<u16>(dst_p - (base + hdr_len - 1));
    if (rle_len > max_rle) {
        assets_.fatal_error(5);
    }
    wr_u16_le(hdr + 3, 0U);
    wr_u16_le(hdr + 1, rle_len);
    wr_i16_le(hdr + 5, w);
    wr_i16_le(hdr + 7, h);
    hdr[0] = 1U;
    base = static_cast<u8 *>(assets_.realloc(base, static_cast<u32>(rle_len) + hdr_len - 1U));
    return base;
}

u8 *SpriteBlitter::capture_rle(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2)
{
    return compress_rect(src, x1, y1, x2, y2, 10U);
}

u8 *SpriteBlitter::capture_anchored(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay)
{
    u8 *p = compress_rect(src, x1, y1, x2, y2, 15U);
    wr_i16_le(p + 1, ax);
    wr_i16_le(p + 3, ay);
    p[0] = 2U;
    return p;
}

void SpriteBlitter::blit_rle(void *sprite, u16 dst_off, u8 *dst_fb)
{
    u8 *s = static_cast<u8 *>(sprite);
    u32 off = dst_off;

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets_.fatal_error(0x1A);
    }
    const u8 *rle = s + 9;
    const i16 w = rd_i16_le(s + 5);
    i16 rows = rd_i16_le(s + 7);
    while (rows != 0) {
        const i16 n = rle_decode_row_transparent(rle, dst_fb + off, w);
        rle += n;
        off += 320U;
        rows--;
    }
}

void SpriteBlitter::blit_rle_dir(void *sprite, u16 dst_off, u8 *dst_fb, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u32 off = dst_off;

    if (flip == 0) {
        blit_rle(s, dst_off, dst_fb);
    } else if (s != nullptr) {
        const u8 *rle = s + 9;
        const i16 w = rd_i16_le(s + 5);
        for (i16 rows = rd_i16_le(s + 7); rows != 0; rows--) {
            const i16 n = rle_decode_row_flipped_transparent(rle, dst_fb + off, w);
            rle += n;
            off += 320U;
        }
    }
}

void SpriteBlitter::blit_clipped(void *sprite, i16 x, i16 y, RectBuf *clip, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets_.fatal_error(0x1A);
    }
    const i16 cx1 = clip->x1;
    const i16 cy1 = clip->y1;
    const i16 cx2 = clip->x2;
    const i16 cy2 = clip->y2;
    const i16 w = rd_i16_le(s + 5);
    const i16 h = rd_i16_le(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        blit_rle_dir(s, static_cast<u16>(static_cast<i32>(y) * 320 + static_cast<i32>(x)), clip->fb, flip);
        return;
    }

    const RowDecodeFn dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    if (x + w - 1 < cx1 || x > cx2) {
        return;
    }
    i16 src_skip;
    i16 dx;
    if (x < cx1) {
        src_skip = static_cast<i16>(cx1 - x);
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    const i16 right = (x + w - 1 > cx2) ? cx2 : static_cast<i16>(x + w - 1);
    const i16 draw_w = static_cast<i16>(right - dx + 1);
    const i16 dy = (y < cy1) ? cy1 : y;
    const i16 bottom = (y + h - 1 > cy2) ? cy2 : static_cast<i16>(y + h - 1);
    const i16 draw_rows = static_cast<i16>(bottom - y + 1);

    i32 dst_off = static_cast<i32>(dy) * 320 + static_cast<i32>(dx);
    u8 *dst_fb = clip->fb;
    const u8 *rle = s + 9;
    for (i16 row = 0; row < draw_rows && row + y <= cy2; row++) {
        const i16 n = dec_fn(rle, row_buf, w);
        rle += n;
        if (row + y >= cy1) {
            gfx_blit_transparent_row(dst_fb + dst_off, row_buf + src_skip, static_cast<u16>(draw_w));
            dst_off += 320;
        }
    }
}

void SpriteBlitter::blit_opaque(void *sprite, i16 x, i16 y, RectBuf *clip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets_.fatal_error(0x1A);
    }
    const i16 cx1 = clip->x1;
    const i16 cy1 = clip->y1;
    const i16 cx2 = clip->x2;
    const i16 cy2 = clip->y2;
    const i16 w = rd_i16_le(s + 5);
    const i16 h = rd_i16_le(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        blit_rle_dir(s, static_cast<u16>(static_cast<i32>(y) * 320 + static_cast<i32>(x)), clip->fb, 0);
        return;
    }

    if (x + w - 1 < cx1 || x > cx2) {
        return;
    }
    i16 src_skip;
    i16 dx;
    if (x < cx1) {
        src_skip = static_cast<i16>(cx1 - x);
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    const i16 right = (x + w - 1 > cx2) ? cx2 : static_cast<i16>(x + w - 1);
    const i16 draw_w = static_cast<i16>(right - dx + 1);
    const i16 dy = (y < cy1) ? cy1 : y;
    const i16 bottom = (y + h - 1 > cy2) ? cy2 : static_cast<i16>(y + h - 1);
    const i16 draw_rows = static_cast<i16>(bottom - y + 1);

    i32 dst_off = static_cast<i32>(dy) * 320 + static_cast<i32>(dx);
    u8 *dst_fb = clip->fb;
    const u8 *rle = s + 9;
    for (i16 row = 0; row < draw_rows && row + y <= cy2; row++) {
        const i16 n = rle_decode_row(rle, row_buf, w);
        rle += n;
        if (row + y >= cy1) {
            std::memcpy(dst_fb + dst_off, row_buf + src_skip, static_cast<size_t>(draw_w));
            dst_off += 320;
        }
    }
}

void SpriteBlitter::blit_scaled(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr || scale == 0U) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets_.fatal_error(0x1A);
    }
    if (scale >= 16U) {
        blit_clipped(s, x, y, clip, flip);
        return;
    }
    const i16 cx1 = clip->x1;
    const i16 cy1 = clip->y1;
    const i16 cx2 = clip->x2;
    const i16 cy2 = clip->y2;
    i16 src_skip;
    i16 dx;
    if (x < cx1) {
        src_skip = static_cast<i16>(cx1 - x);
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    const i16 draw_w = static_cast<i16>(cx2 - dx + 1);
    if (draw_w <= 0) {
        return;
    }
    i16 cur_y = y;
    i32 dst_off = static_cast<i32>(cur_y) * 320 + static_cast<i32>(dx);
    u8 *dst_fb = clip->fb;
    u16 bit = 1U;
    const RowDecodeFn dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    const u8 *rle = s + 9;
    const u16 w = rd_u16_le(s + 5);
    const u16 h = rd_u16_le(s + 7);
    for (u16 row = 0U; row < h && cur_y <= cy2; row++) {
        const i16 n = dec_fn(rle, row_buf, static_cast<i16>(w));
        rle += n;
        if (HudState::kScaleMasks[scale] & bit) {
            if (cur_y >= cy1) {
                gfx_blit_scaled_row(dst_fb + dst_off, row_buf, src_skip, static_cast<i16>(w), draw_w, HudState::kScaleMasks[scale]);
            }
            dst_off += 320;
            cur_y++;
        }
        bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
    }
}

void SpriteBlitter::dissolve_row(u8 *row, i16 count, u8 color, u8 thresh)
{
    while (count != 0) {
        if (*row != 0U) {
            if (static_cast<u8>(visual_rng_.range(256U)) > thresh) {
                *row = 0U;
            } else {
                *row = color;
            }
        }
        row++;
        count--;
    }
}

void SpriteBlitter::remap_row(u8 *row, i16 count) const
{
    while (count != 0) {
        *row = hud_.remap_lut[*row];
        row++;
        count--;
    }
}

void SpriteBlitter::blit_tinted(void *sprite, i16 x, i16 y, RectBuf *clip,
                                u8 scale, char flip, u8 color, u8 thresh, u8 seed)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr || scale == 0U) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 2U) {
        assets_.fatal_error(0x1A);
    }
    const i16 cx1 = clip->x1;
    const i16 cy1 = clip->y1;
    const i16 cx2 = clip->x2;
    const i16 cy2 = clip->y2;
    const i16 ax = rd_i16_le(s + 1);
    const i16 ay = rd_i16_le(s + 3);
    const u16 w = rd_u16_le(s + 10);
    const u16 h = rd_u16_le(s + 12);

    if (flip == 0) {
        x = static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(ax)) >> 4));
    } else {
        x = static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(static_cast<i16>(w) - 1 - ax)) >> 4));
    }
    i16 cur_y = static_cast<i16>(y - ((static_cast<i32>(scale) * static_cast<i32>(ay)) >> 4));

    u16 src_skip;
    i16 dx;
    if (x < cx1) {
        src_skip = static_cast<u16>(cx1 - x);
        dx = cx1;
        if (src_skip >= w) {
            return;
        }
    } else {
        dx = x;
        src_skip = 0U;
    }
    const i16 draw_w = static_cast<i16>(cx2 - dx + 1);
    if (draw_w <= 0) {
        return;
    }
    i32 dst_off = static_cast<i32>(cur_y) * 320 + static_cast<i32>(dx);
    u8 *dst_fb = clip->fb;
    u16 bit = 1U;
    const RowDecodeFn dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    const u8 *rle = s + 14;

    if (color == 0xFFU) {
        for (u16 row = 0U; row < h && cur_y <= cy2; row++) {
            const i16 n = dec_fn(rle, row_buf, static_cast<i16>(w));
            rle += n;
            if (HudState::kScaleMasks[scale] & bit) {
                if (cur_y >= cy1) {
                    remap_row(row_buf + src_skip, static_cast<i16>(w - src_skip));
                    gfx_blit_scaled_row(dst_fb + dst_off, row_buf, static_cast<i16>(src_skip), static_cast<i16>(w), draw_w, HudState::kScaleMasks[scale]);
                }
                dst_off += 320;
                cur_y++;
            }
            bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
        }
    } else {
        for (u16 row = 0U; row < h && cur_y <= cy2; row++) {
            const i16 n = dec_fn(rle, row_buf, static_cast<i16>(w));
            rle += n;
            if (HudState::kScaleMasks[scale] & bit) {
                if (cur_y >= cy1) {
                    gfx_dither_row(row_buf + src_skip, static_cast<i16>(w - src_skip), static_cast<i16>(color), static_cast<i16>(thresh), hud_.noise_lut.data(), static_cast<i16>(seed));
                    gfx_blit_scaled_row(dst_fb + dst_off, row_buf, static_cast<i16>(src_skip), static_cast<i16>(w), draw_w, HudState::kScaleMasks[scale]);
                }
                dst_off += 320;
                cur_y++;
            }
            bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
        }
    }
}

void SpriteBlitter::blit(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] == 1U) {
        if (scale == 16U) {
            blit_clipped(s, x, y, clip, flip);
        } else {
            blit_scaled(s, x, y, clip, scale, flip);
        }
    } else if (s[0] == 2U) {
        const i16 ax = rd_i16_le(s + 1);
        const i16 ay = rd_i16_le(s + 3);
        const i16 w = rd_i16_le(s + 10);
        if (flip == 0) {
            if (scale == 16U) {
                blit_clipped(s + 5, static_cast<i16>(x - ax), static_cast<i16>(y - ay), clip, 0);
            } else {
                blit_scaled(s + 5,
                            static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(ax)) >> 4)),
                            static_cast<i16>(y - ((static_cast<i32>(scale) * static_cast<i32>(ay)) >> 4)),
                            clip, scale, 0);
            }
        } else {
            if (scale == 16U) {
                blit_clipped(s + 5, static_cast<i16>(x + ax - (w - 1)), static_cast<i16>(y - ay), clip, flip);
            } else {
                blit_scaled(s + 5,
                            static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(w - 1 - ax)) >> 4)),
                            static_cast<i16>(y - ((static_cast<i32>(scale) * static_cast<i32>(ay)) >> 4)),
                            clip, scale, flip);
            }
        }
    } else {
        std::printf("error(27) \r");
    }
}

void SpriteBlitter::blit_column(void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip)
{
    if (y2 < y1) {
        const i16 tmp_i = y1; y1 = y2; y2 = tmp_i;
        const u8 tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    const i16 steps = static_cast<i16>((y2 - y1) >> 1);
    i16 q, rem;
    if (steps == 0) {
        q = 0;
        rem = 0;
    } else {
        q = static_cast<i16>((static_cast<i16>(s2) - static_cast<i16>(s1)) / steps);
        rem = static_cast<i16>(std::abs((static_cast<i16>(s2) - static_cast<i16>(s1)) % steps));
    }
    const i16 sgn = geom_sign_i16(static_cast<i16>(static_cast<i16>(s2) - static_cast<i16>(s1)));
    i16 err = static_cast<i16>(std::abs(steps) >> 1);
    u16 cur_s = s1;
    for (; y1 <= y2; y1 = static_cast<i16>(y1 + 2)) {
        blit_scaled(sprite, x, y1, clip, static_cast<u8>(cur_s), 0);
        cur_s = static_cast<u16>(static_cast<i16>(cur_s) + q);
        err = static_cast<i16>(err + rem);
        if (err >= std::abs(steps)) {
            err = static_cast<i16>(err - std::abs(steps));
            cur_s = static_cast<u16>(static_cast<i16>(cur_s) + sgn);
        }
    }
}

void SpriteBlitter::blit_slanted(void *sprite, i16 x1, i16 y1, u8 s1,
                                 i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (x2 < x1) {
        i16 tmp_i = x1; x1 = x2; x2 = tmp_i;
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        const u8 tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    if (s == nullptr || s1 == 0U) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets_.fatal_error(0x1A);
    }
    const i16 cx1 = clip->x1;
    const i16 cy1 = clip->y1;
    const i16 cx2 = clip->x2;
    const i16 cy2 = clip->y2;
    i16 src_skip;
    i16 dx_start;
    if (x1 < cx1) {
        src_skip = static_cast<i16>(cx1 - x1);
        dx_start = cx1;
    } else {
        dx_start = x1;
        src_skip = 0;
    }
    const i16 draw_w = static_cast<i16>(((x2 > cx2) ? cx2 : x2) - dx_start + 1);
    if (draw_w <= 0) {
        return;
    }
    const u8 scale = (s1 > s2) ? s1 : s2;
    const u16 w = rd_u16_le(s + 5);
    const u16 h = rd_u16_le(s + 7);
    y1 = static_cast<i16>(y1 - ((static_cast<i32>(h) * static_cast<i32>(scale)) >> 4));
    u16 bit = 1U;
    const RowDecodeFn dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    const u8 *rle = s + 9;
    const i16 span_x = static_cast<i16>(x2 - x1);
    const i16 span_y = static_cast<i16>((y2 - ((static_cast<i32>(h) * static_cast<i32>(scale)) >> 4)) - y1);
    i16 dy_q, dy_rem;
    if (span_x == 0) {
        dy_q = 0;
        dy_rem = 0;
    } else {
        dy_q = static_cast<i16>(span_y / span_x);
        dy_rem = static_cast<i16>(std::abs(span_y % span_x));
    }
    const i16 dy_sgn = geom_sign_i16(span_y);
    for (u16 row = 0U; row < h && y1 <= cy2; row++) {
        const i16 n = dec_fn(rle, row_buf, static_cast<i16>(w));
        rle += n;
        if (HudState::kScaleMasks[scale] & bit) {
            blit_slanted_row(clip->fb, y1, dx_start, row_buf, static_cast<u16>(src_skip), w, static_cast<u16>(draw_w),
                             HudState::kScaleMasks[scale], span_x, dy_q, dy_rem, dy_sgn, cy1, cy2);
            y1++;
        }
        bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
    }
}

void SpriteBlitter::init_noise(const WorldState &world)
{
    visual_rng_.seed(static_cast<u32>(static_cast<i32>(world.map_seed_x) + static_cast<i32>(world.map_seed_y) * 256));
    for (i16 i = 0; i < 256; i++) {
        hud_.noise_lut[static_cast<size_t>(i)] = static_cast<u8>(visual_rng_.range(256U));
    }
}

void SpriteBlitter::blit_foliage_line(void *spr1, void *spr2, i16 x1, i16 y1, u8 s1,
                                      i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio)
{
    y1 = static_cast<i16>(y1 + ((static_cast<i32>(s1) * 56) >> 4));
    y2 = static_cast<i16>(y2 + ((static_cast<i32>(s2) * 56) >> 4));
    geom_draw_line(x1, y1, x2, y2, 0x35U, clip);
    if (y2 < y1) {
        i16 tmp_i = x1; x1 = x2; x2 = tmp_i;
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        const u8 tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    const i16 steps = static_cast<i16>((y2 - y1) / 4);
    i16 sq, srem, xq, xrem;
    if (steps == 0) {
        sq = 0; srem = 0;
        xq = 0; xrem = 0;
    } else {
        sq = static_cast<i16>((static_cast<i16>(s2) - static_cast<i16>(s1)) / steps);
        srem = static_cast<i16>(std::abs((static_cast<i16>(s2) - static_cast<i16>(s1)) % steps));
        xq = static_cast<i16>((x2 - x1) / steps);
        xrem = static_cast<i16>(std::abs((x2 - x1) % steps));
    }
    const i16 ssgn = geom_sign_i16(static_cast<i16>(static_cast<i16>(s2) - static_cast<i16>(s1)));
    const i16 xsgn = geom_sign_i16(static_cast<i16>(x2 - x1));
    i16 serr = static_cast<i16>(steps >> 1);
    i16 xerr = serr;
    u16 cur_s = s1;
    u16 noise_i = static_cast<u16>(static_cast<u16>(x1) << 2);

    for (i16 y = y1; y <= y2; y = static_cast<i16>(y + 4)) {
        noise_i &= 0xFFU;
        if ((hud_.noise_lut[noise_i++] & 7U) < ratio) {
            blit_scaled(spr1, static_cast<i16>(x1 - 7), static_cast<i16>(y - 2), clip, static_cast<u8>(cur_s), 0);
        } else {
            blit_scaled(spr2, static_cast<i16>(x1 - 7), static_cast<i16>(y - 2), clip, static_cast<u8>(cur_s), 0);
        }
        cur_s = static_cast<u16>(static_cast<i16>(cur_s) + sq);
        serr = static_cast<i16>(serr + srem);
        if (serr >= steps) {
            serr = static_cast<i16>(serr - steps);
            cur_s = static_cast<u16>(static_cast<i16>(cur_s) + ssgn);
        }
        x1 = static_cast<i16>(x1 + xq);
        xerr = static_cast<i16>(xerr + xrem);
        if (xerr >= steps) {
            xerr = static_cast<i16>(xerr - steps);
            x1 = static_cast<i16>(x1 + xsgn);
        }
    }
}

void SpriteBlitter::anim_init()
{
    assets_.init_bldg_anim_frames();
}

void SpriteBlitter::anim_draw(i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip)
{
    u8 frame = hud_.slot_frame[static_cast<size_t>(slot + 2)];
    if (frame >= AssetStore::kBldgAnimFrameCounts[anim_type - 1U]) {
        frame = 0U;
    }
    blit(assets_.bldg_anim_frames[anim_type - 1U][frame], x, y, clip, 16, 0);
    frame++;
    hud_.slot_frame[static_cast<size_t>(slot + 2)] = frame;
    hud_.anim_dirty = 1U;
}

void SpriteBlitter::blit_rgba32(const RgbaSprite &spr, i16 x, i16 y, const RectBuf &clip,
                                u32 *rgb_fb, u8 scale_16, bool flip_x) const
{
    blit_rgba32_impl(spr, x, y, clip, rgb_fb, nullptr, 0, 0.0f, 1.0f, scale_16, flip_x);
}

void SpriteBlitter::blit_rgba32_zbuf(const RgbaSprite &spr, i16 x, i16 y, const RectBuf &clip,
                                     u32 *rgb_fb, float *zbuf, i16 zbuf_w, float depth_z,
                                     float sun_vis, u8 scale_16, bool flip_x) const
{
    blit_rgba32_impl(spr, x, y, clip, rgb_fb, zbuf, zbuf_w, depth_z, sun_vis, scale_16, flip_x);
}

void SpriteBlitter::blit_type1_scaled_rgb32_zbuf(const u8 *type1_spr, i16 x, i16 y,
                                                 const RectBuf &clip, u8 scale, char flip,
                                                 u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                                 const u32 *pal_lut32, float depth_z,
                                                 float sun_vis, u8 tint_mode,
                                                 u8 color, u8 thresh, u8 seed) const
{
    if (type1_spr == nullptr || rgb_fb == nullptr || pal_lut32 == nullptr || scale == 0U) {
        return;
    }
    if (scale > 16U) {
        scale = 16U;
    }
    const ClippedViewport vp = clamp_viewport(clip);
    if (!vp.valid) {
        return;
    }

    const u16 w = rd_u16_le(type1_spr + 5);
    const u16 h = rd_u16_le(type1_spr + 7);
    if (w == 0U || h == 0U) {
        return;
    }

    i16 src_skip;
    i16 dx;
    if (x < vp.x1) {
        if (static_cast<i32>(vp.x1) - static_cast<i32>(x) >= static_cast<i32>(w)) {
            return;
        }
        src_skip = static_cast<i16>(vp.x1 - x);
        dx       = vp.x1;
    } else {
        dx       = x;
        src_skip = 0;
    }
    const i16 draw_w = static_cast<i16>(vp.x2 - dx + 1);
    if (draw_w <= 0) {
        return;
    }

    u8 stack_row[320];
    std::vector<u8> dyn_row;
    u8 *row_buf = stack_row;
    if (w > 320U) {
        dyn_row.resize(w);
        row_buf = dyn_row.data();
    }

    const RowDecodeFn dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    const u16 mask           = HudState::kScaleMasks[scale];
    const u32 shade_256      = compute_shade_256(sun_vis);
    const u8 *rle            = type1_spr + 9;
    i16 cur_y                = y;
    u16 bit                  = 1U;
    const auto mode          = static_cast<RowTintMode>(tint_mode);

    for (u16 row = 0U; row < h && cur_y <= vp.y2; row++) {
        const i16 n = dec_fn(rle, row_buf, static_cast<i16>(w));
        rle += n;
        if ((mask & bit) != 0U) {
            if (cur_y >= vp.y1) {
                if (mode == RowTintMode::RemapLut && hud_.remap_lut) {
                    remap_row(row_buf + src_skip, static_cast<i16>(static_cast<i16>(w) - src_skip));
                } else if (mode == RowTintMode::Dither) {
                    gfx_dither_row(row_buf + src_skip, static_cast<i16>(static_cast<i16>(w) - src_skip),
                                   static_cast<i16>(color), static_cast<i16>(thresh),
                                   hud_.noise_lut.data(), static_cast<i16>(seed));
                }
                blit_scaled_paletted_row_rgb32_zbuf(rgb_fb, zbuf, zbuf_w, clip, cur_y, dx,
                                                    row_buf, src_skip, static_cast<i16>(w), draw_w,
                                                    mask, pal_lut32, depth_z, shade_256);
            }
            cur_y++;
        }
        bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
    }
}

void SpriteBlitter::blit_rgb32_zbuf(void *sprite, i16 x, i16 y, const RectBuf &clip,
                                    u8 scale, char flip, u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                    const u32 *pal_lut32, float depth_z, float sun_vis)
{
    u8 *s = static_cast<u8 *>(sprite);
    if (s == nullptr || scale == 0U || rgb_fb == nullptr || pal_lut32 == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
        if (s == nullptr) {
            return;
        }
    }
    if (scale > 16U) {
        scale = 16U;
    }

    if (s[0] == 1U) {
        blit_type1_scaled_rgb32_zbuf(s, x, y, clip, scale, flip,
                                     rgb_fb, zbuf, zbuf_w, pal_lut32, depth_z, sun_vis,
                                     static_cast<u8>(RowTintMode::None), 0U, 0U, 0U);
    } else if (s[0] == 2U) {
        const i16 ax = rd_i16_le(s + 1);
        const i16 ay = rd_i16_le(s + 3);
        const i16 w  = rd_i16_le(s + 10);
        const i16 eff_ax = (flip == 0) ? ax : static_cast<i16>(w - 1 - ax);
        const i16 dst_x  = static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(eff_ax)) >> 4));
        const i16 dst_y  = static_cast<i16>(y - ((static_cast<i32>(scale) * static_cast<i32>(ay)) >> 4));
        blit_type1_scaled_rgb32_zbuf(s + 5, dst_x, dst_y, clip, scale, flip,
                                     rgb_fb, zbuf, zbuf_w, pal_lut32, depth_z, sun_vis,
                                     static_cast<u8>(RowTintMode::None), 0U, 0U, 0U);
    } else {
        std::printf("error(27) \r");
    }
}

void SpriteBlitter::blit_tinted_rgb32_zbuf(void *sprite, i16 x, i16 y, const RectBuf &clip,
                                           u8 scale, char flip, u8 color, u8 thresh, u8 seed,
                                           u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                           const u32 *pal_lut32, float depth_z, float sun_vis)
{
    u8 *s = static_cast<u8 *>(sprite);
    if (s == nullptr || scale == 0U || rgb_fb == nullptr || pal_lut32 == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s == nullptr || s[0] != 2U) {
        assets_.fatal_error(0x1A);
    }
    if (scale > 16U) {
        scale = 16U;
    }

    const i16 ax = rd_i16_le(s + 1);
    const i16 ay = rd_i16_le(s + 3);
    const i16 w  = rd_i16_le(s + 10);
    const i16 eff_ax = (flip == 0) ? ax : static_cast<i16>(w - 1 - ax);
    const i16 dst_x  = static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(eff_ax)) >> 4));
    const i16 dst_y  = static_cast<i16>(y - ((static_cast<i32>(scale) * static_cast<i32>(ay)) >> 4));
    const u8 mode    = (color == 0xFFU)
        ? static_cast<u8>(RowTintMode::RemapLut)
        : static_cast<u8>(RowTintMode::Dither);

    blit_type1_scaled_rgb32_zbuf(s + 5, dst_x, dst_y, clip, scale, flip,
                                 rgb_fb, zbuf, zbuf_w, pal_lut32, depth_z, sun_vis,
                                 mode, color, thresh, seed);
}

void SpriteBlitter::blit_column_rgb32_zbuf(void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2,
                                           const RectBuf &clip, u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                           const u32 *pal_lut32, float depth_z, float sun_vis)
{
    u8 *s = static_cast<u8 *>(sprite);
    if (s == nullptr || rgb_fb == nullptr || pal_lut32 == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s == nullptr || s[0] != 1U) {
        assets_.fatal_error(0x1A);
    }

    if (y2 < y1) {
        std::swap(y1, y2);
        std::swap(s1, s2);
    }
    const i16 steps = static_cast<i16>((y2 - y1) >> 1);
    i16 q, rem;
    if (steps == 0) {
        q   = 0;
        rem = 0;
    } else {
        q   = static_cast<i16>((static_cast<i16>(s2) - static_cast<i16>(s1)) / steps);
        rem = static_cast<i16>(std::abs((static_cast<i16>(s2) - static_cast<i16>(s1)) % steps));
    }
    const i16 sgn = geom_sign_i16(static_cast<i16>(static_cast<i16>(s2) - static_cast<i16>(s1)));
    i16 err       = static_cast<i16>(std::abs(steps) >> 1);
    u16 cur_s     = s1;
    for (; y1 <= y2; y1 = static_cast<i16>(y1 + 2)) {
        blit_type1_scaled_rgb32_zbuf(s, x, y1, clip, static_cast<u8>(cur_s), 0,
                                     rgb_fb, zbuf, zbuf_w, pal_lut32, depth_z, sun_vis,
                                     static_cast<u8>(RowTintMode::None), 0U, 0U, 0U);
        cur_s = static_cast<u16>(static_cast<i16>(cur_s) + q);
        err   = static_cast<i16>(err + rem);
        if (err >= std::abs(steps)) {
            err   = static_cast<i16>(err - std::abs(steps));
            cur_s = static_cast<u16>(static_cast<i16>(cur_s) + sgn);
        }
    }
}

void SpriteBlitter::blit_slanted_rgb32_zbuf(void *sprite, i16 x1, i16 y1, u8 s1,
                                            i16 x2, i16 y2, u8 s2, const RectBuf &clip, char flip,
                                            u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                            const u32 *pal_lut32, float depth_z, float sun_vis)
{
    u8 *s = static_cast<u8 *>(sprite);
    if (x2 < x1) {
        std::swap(x1, x2);
        std::swap(y1, y2);
        std::swap(s1, s2);
    }
    if (s == nullptr || s1 == 0U || rgb_fb == nullptr || pal_lut32 == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s == nullptr || s[0] != 1U) {
        assets_.fatal_error(0x1A);
    }

    const ClippedViewport vp = clamp_viewport(clip);
    if (!vp.valid) {
        return;
    }

    i16 src_skip;
    i16 dx_start;
    if (x1 < vp.x1) {
        src_skip = static_cast<i16>(vp.x1 - x1);
        dx_start = vp.x1;
    } else {
        dx_start = x1;
        src_skip = 0;
    }
    const i16 draw_w = static_cast<i16>(((x2 > vp.x2) ? vp.x2 : x2) - dx_start + 1);
    if (draw_w <= 0) {
        return;
    }

    u8 scale = (s1 > s2) ? s1 : s2;
    if (scale > 16U) {
        scale = 16U;
    }
    const u16 w = rd_u16_le(s + 5);
    const u16 h = rd_u16_le(s + 7);
    if (w == 0U || h == 0U) {
        return;
    }

    u8 stack_row[320];
    std::vector<u8> dyn_row;
    u8 *row_buf = stack_row;
    if (w > 320U) {
        dyn_row.resize(w);
        row_buf = dyn_row.data();
    }

    y1 = static_cast<i16>(y1 - ((static_cast<i32>(h) * static_cast<i32>(scale)) >> 4));
    const i16 span_x = static_cast<i16>(x2 - x1);
    const i16 span_y = static_cast<i16>((y2 - ((static_cast<i32>(h) * static_cast<i32>(scale)) >> 4)) - y1);
    i16 dy_q, dy_rem;
    if (span_x == 0) {
        dy_q   = 0;
        dy_rem = 0;
    } else {
        dy_q   = static_cast<i16>(span_y / span_x);
        dy_rem = static_cast<i16>(std::abs(span_y % span_x));
    }
    const i16 dy_sgn         = geom_sign_i16(span_y);
    const RowDecodeFn dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    const u16 mask           = HudState::kScaleMasks[scale];
    const u32 shade_256      = compute_shade_256(sun_vis);
    const u8 *rle            = s + 9;
    u16 bit                  = 1U;

    for (u16 row = 0U; row < h; row++) {
        if ((span_y >= 0 && y1 > vp.y2) || (span_y < 0 && y1 + span_y > vp.y2)) {
            break;
        }
        const i16 n = dec_fn(rle, row_buf, static_cast<i16>(w));
        rle += n;
        if ((mask & bit) != 0U) {
            blit_slanted_row_rgb32_zbuf(rgb_fb, zbuf, zbuf_w, clip, y1, dx_start,
                                        row_buf, static_cast<u16>(src_skip), w, static_cast<u16>(draw_w),
                                        mask, span_x, dy_q, dy_rem, dy_sgn, vp, pal_lut32,
                                        depth_z, shade_256);
            y1++;
        }
        bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
    }
}

void SpriteBlitter::blit_foliage_line_rgb32_zbuf(void *spr1, void *spr2, i16 x1, i16 y1, u8 s1,
                                                 i16 x2, i16 y2, u8 s2, const RectBuf &clip,
                                                 u8 ratio, u32 *rgb_fb, float *zbuf, i16 zbuf_w,
                                                 const u32 *pal_lut32, float depth_z, float sun_vis)
{
    if (rgb_fb == nullptr || pal_lut32 == nullptr) {
        return;
    }
    const ClippedViewport vp = clamp_viewport(clip);
    if (!vp.valid) {
        return;
    }

    auto resolve_type1 = [this](void *ptr) -> const u8 * {
        u8 *p = static_cast<u8 *>(ptr);
        if (p == nullptr) {
            return nullptr;
        }
        if (p[0] == 0U) {
            p = static_cast<u8 *>(assets_.load(reinterpret_cast<DatEntry *>(p)));
        }
        if (p != nullptr && p[0] != 1U) {
            assets_.fatal_error(0x1A);
        }
        return p;
    };
    const u8 *s_a = resolve_type1(spr1);
    const u8 *s_b = resolve_type1(spr2);

    y1 = static_cast<i16>(y1 + ((static_cast<i32>(s1) * 56) >> 4));
    y2 = static_cast<i16>(y2 + ((static_cast<i32>(s2) * 56) >> 4));
    const u32 line_rgb = modulate_rgb32(pal_lut32[0x35U], compute_shade_256(sun_vis));
    draw_clipped_line_rgb32_zbuf(x1, y1, x2, y2, line_rgb, clip, vp, rgb_fb, zbuf, zbuf_w, depth_z);

    if (y2 < y1) {
        std::swap(x1, x2);
        std::swap(y1, y2);
        std::swap(s1, s2);
    }
    const i16 steps = static_cast<i16>((y2 - y1) / 4);
    i16 sq, srem, xq, xrem;
    if (steps == 0) {
        sq = 0; srem = 0;
        xq = 0; xrem = 0;
    } else {
        sq   = static_cast<i16>((static_cast<i16>(s2) - static_cast<i16>(s1)) / steps);
        srem = static_cast<i16>(std::abs((static_cast<i16>(s2) - static_cast<i16>(s1)) % steps));
        xq   = static_cast<i16>((x2 - x1) / steps);
        xrem = static_cast<i16>(std::abs((x2 - x1) % steps));
    }
    const i16 ssgn = geom_sign_i16(static_cast<i16>(static_cast<i16>(s2) - static_cast<i16>(s1)));
    const i16 xsgn = geom_sign_i16(static_cast<i16>(x2 - x1));
    i16 serr       = static_cast<i16>(steps >> 1);
    i16 xerr       = serr;
    u16 cur_s      = s1;
    u16 noise_i    = static_cast<u16>(static_cast<u16>(x1) << 2);

    for (i16 y = y1; y <= y2; y = static_cast<i16>(y + 4)) {
        noise_i &= 0xFFU;
        const u8 *chosen = ((hud_.noise_lut[noise_i++] & 7U) < ratio) ? s_a : s_b;
        blit_type1_scaled_rgb32_zbuf(chosen, static_cast<i16>(x1 - 7), static_cast<i16>(y - 2),
                                     clip, static_cast<u8>(cur_s), 0,
                                     rgb_fb, zbuf, zbuf_w, pal_lut32, depth_z, sun_vis,
                                     static_cast<u8>(RowTintMode::None), 0U, 0U, 0U);
        cur_s = static_cast<u16>(static_cast<i16>(cur_s) + sq);
        serr  = static_cast<i16>(serr + srem);
        if (serr >= steps) {
            serr  = static_cast<i16>(serr - steps);
            cur_s = static_cast<u16>(static_cast<i16>(cur_s) + ssgn);
        }
        x1   = static_cast<i16>(x1 + xq);
        xerr = static_cast<i16>(xerr + xrem);
        if (xerr >= steps) {
            xerr = static_cast<i16>(xerr - steps);
            x1   = static_cast<i16>(x1 + xsgn);
        }
    }
}

void SpriteBlitter::draw_contact_shadow_zbuf(u32 *rgb_fb, const float *zbuf, i16 zbuf_w,
                                             const RectBuf &clip, i16 cx, i16 cy, i16 rx, i16 ry,
                                             float depth_z, float sun_vis) noexcept
{
    if (rgb_fb == nullptr || rx <= 0 || ry <= 0) {
        return;
    }
    const ClippedViewport vp = clamp_viewport(clip);
    if (!vp.valid) {
        return;
    }

    const i32 raw_x1 = static_cast<i32>(cx) - static_cast<i32>(rx);
    const i32 raw_y1 = static_cast<i32>(cy) - static_cast<i32>(ry);
    const i32 raw_x2 = static_cast<i32>(cx) + static_cast<i32>(rx);
    const i32 raw_y2 = static_cast<i32>(cy) + static_cast<i32>(ry);
    const i16 x1     = static_cast<i16>((raw_x1 < vp.x1) ? vp.x1 : raw_x1);
    const i16 y1     = static_cast<i16>((raw_y1 < vp.y1) ? vp.y1 : raw_y1);
    const i16 x2     = static_cast<i16>((raw_x2 > vp.x2) ? vp.x2 : raw_x2);
    const i16 y2     = static_cast<i16>((raw_y2 > vp.y2) ? vp.y2 : raw_y2);
    if (x1 > x2 || y1 > y2) {
        return;
    }

    const float sun_c   = (sun_vis < 0.0f) ? 0.0f : ((sun_vis > 1.0f) ? 1.0f : sun_vis);
    const float sun_att = 0.30f + 0.70f * sun_c;
    const float inv_rx  = 1.0f / static_cast<float>(rx);
    const float inv_ry  = 1.0f / static_cast<float>(ry);
    const bool has_zbuf = (zbuf != nullptr && zbuf_w > 0);

    for (i16 py = y1; py <= y2; py++) {
        const float ny  = static_cast<float>(py - cy) * inv_ry;
        const float ny2 = ny * ny;
        if (ny2 >= 1.0f) {
            continue;
        }
        const size_t fb_row = static_cast<size_t>(py) * static_cast<size_t>(kFbWidth);
        const size_t z_row  = has_zbuf
            ? static_cast<size_t>(py - clip.y1) * static_cast<size_t>(zbuf_w)
            : 0U;
        for (i16 px = x1; px <= x2; px++) {
            const float nx = static_cast<float>(px - cx) * inv_rx;
            const float r2 = nx * nx + ny2;
            if (r2 >= 1.0f) {
                continue;
            }
            if (has_zbuf) {
                const size_t zi = z_row + static_cast<size_t>(px - clip.x1);
                if (depth_z > zbuf[zi] + kZBias) {
                    continue;
                }
            }
            const float falloff  = 1.0f - r2;
            const float strength = (0.34f * falloff * falloff) * sun_att;
            const u8 alpha       = static_cast<u8>(strength * 255.0f + 0.5f);
            if (alpha != 0U) {
                const size_t fb_off = fb_row + static_cast<size_t>(px);
                rgb_fb[fb_off] = blend_alpha_rgb32(0U, alpha, rgb_fb[fb_off]);
            }
        }
    }
}

} // namespace stronghold
