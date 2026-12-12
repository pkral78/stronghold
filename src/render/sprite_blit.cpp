/*
 * sprite_blit.cpp: Pure RLE sprite compressor/blitter, isometric perspective
 *                  scaling, dithering & building animation frame helpers.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "endian.hpp"
#include "sim.hpp"
#include "gfx.hpp"

namespace stronghold {

namespace {

using RowDecodeFn = i16 (*)(const u8 *rle_src, u8 *row_buf, i16 width);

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

u8 *sprite_compress_rect(AssetStore &assets, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len)
{
    const i16 w = static_cast<i16>(x2 - x1 + 1);
    const i16 h = static_cast<i16>(y2 - y1 + 1);
    const u16 max_rle = static_cast<u16>((w + (static_cast<u16>(w) >> 7) + 2) * h);
    u8 *base = static_cast<u8 *>(assets.alloc(static_cast<u32>(max_rle) + hdr_len - 1U));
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
        assets.fatal_error(5);
    }
    wr_u16_le(hdr + 3, 0U);
    wr_u16_le(hdr + 1, rle_len);
    wr_i16_le(hdr + 5, w);
    wr_i16_le(hdr + 7, h);
    hdr[0] = 1U;
    base = static_cast<u8 *>(assets.realloc(base, static_cast<u32>(rle_len) + hdr_len - 1U));
    return base;
}

u8 *sprite_capture_rle(AssetStore &assets, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2)
{
    return sprite_compress_rect(assets, src, x1, y1, x2, y2, 10U);
}

u8 *sprite_capture_anchored(AssetStore &assets, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay)
{
    u8 *p = sprite_compress_rect(assets, src, x1, y1, x2, y2, 15U);
    wr_i16_le(p + 1, ax);
    wr_i16_le(p + 3, ay);
    p[0] = 2U;
    return p;
}

void sprite_blit_rle(AssetStore &assets, void *sprite, u16 dst_off, u8 *dst_fb)
{
    u8 *s = static_cast<u8 *>(sprite);
    u32 off = dst_off;

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets.fatal_error(0x1A);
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

void sprite_blit_rle_dir(AssetStore &assets, void *sprite, u16 dst_off, u8 *dst_fb, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u32 off = dst_off;

    if (flip == 0) {
        sprite_blit_rle(assets, s, dst_off, dst_fb);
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

void sprite_blit_clipped(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets.fatal_error(0x1A);
    }
    const i16 cx1 = clip->x1;
    const i16 cy1 = clip->y1;
    const i16 cx2 = clip->x2;
    const i16 cy2 = clip->y2;
    const i16 w = rd_i16_le(s + 5);
    const i16 h = rd_i16_le(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        sprite_blit_rle_dir(assets, s, static_cast<u16>(static_cast<i32>(y) * 320 + static_cast<i32>(x)), clip->fb, flip);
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

void sprite_blit_opaque(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets.fatal_error(0x1A);
    }
    const i16 cx1 = clip->x1;
    const i16 cy1 = clip->y1;
    const i16 cx2 = clip->x2;
    const i16 cy2 = clip->y2;
    const i16 w = rd_i16_le(s + 5);
    const i16 h = rd_i16_le(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        sprite_blit_rle_dir(assets, s, static_cast<u16>(static_cast<i32>(y) * 320 + static_cast<i32>(x)), clip->fb, 0);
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

void sprite_blit_scaled(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr || scale == 0U) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets.fatal_error(0x1A);
    }
    if (scale >= 16U) {
        sprite_blit_clipped(assets, s, x, y, clip, flip);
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

void sprite_dissolve_row(Rng &visual_rng, u8 *row, i16 count, u8 color, u8 thresh)
{
    while (count != 0) {
        if (*row != 0U) {
            if (static_cast<u8>(visual_rng.range(256U)) > thresh) {
                *row = 0U;
            } else {
                *row = color;
            }
        }
        row++;
        count--;
    }
}

void sprite_remap_row(const HudState &hud, u8 *row, i16 count)
{
    while (count != 0) {
        *row = hud.remap_lut[*row];
        row++;
        count--;
    }
}

void sprite_blit_tinted(AssetStore &assets, const HudState &hud, void *sprite, i16 x, i16 y, RectBuf *clip,
                        u8 scale, char flip, u8 color, u8 thresh, u8 seed)
{
    u8 *s = static_cast<u8 *>(sprite);
    u8 row_buf[320];

    if (s == nullptr || scale == 0U) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 2U) {
        assets.fatal_error(0x1A);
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
                    sprite_remap_row(hud, row_buf + src_skip, static_cast<i16>(w - src_skip));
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
                    gfx_dither_row(row_buf + src_skip, static_cast<i16>(w - src_skip), static_cast<i16>(color), static_cast<i16>(thresh), hud.noise_lut.data(), static_cast<i16>(seed));
                    gfx_blit_scaled_row(dst_fb + dst_off, row_buf, static_cast<i16>(src_skip), static_cast<i16>(w), draw_w, HudState::kScaleMasks[scale]);
                }
                dst_off += 320;
                cur_y++;
            }
            bit = (bit == 0x8000U) ? 1U : static_cast<u16>(bit << 1);
        }
    }
}

void sprite_blit(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    u8 *s = static_cast<u8 *>(sprite);

    if (s == nullptr) {
        return;
    }
    if (s[0] == 0U) {
        s = static_cast<u8 *>(assets.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] == 1U) {
        if (scale == 16U) {
            sprite_blit_clipped(assets, s, x, y, clip, flip);
        } else {
            sprite_blit_scaled(assets, s, x, y, clip, scale, flip);
        }
    } else if (s[0] == 2U) {
        const i16 ax = rd_i16_le(s + 1);
        const i16 ay = rd_i16_le(s + 3);
        const i16 w = rd_i16_le(s + 10);
        if (flip == 0) {
            if (scale == 16U) {
                sprite_blit_clipped(assets, s + 5, static_cast<i16>(x - ax), static_cast<i16>(y - ay), clip, 0);
            } else {
                sprite_blit_scaled(assets, s + 5,
                                   static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(ax)) >> 4)),
                                   static_cast<i16>(y - ((static_cast<i32>(scale) * static_cast<i32>(ay)) >> 4)),
                                   clip, scale, 0);
            }
        } else {
            if (scale == 16U) {
                sprite_blit_clipped(assets, s + 5, static_cast<i16>(x + ax - (w - 1)), static_cast<i16>(y - ay), clip, flip);
            } else {
                sprite_blit_scaled(assets, s + 5,
                                   static_cast<i16>(x - ((static_cast<i32>(scale) * static_cast<i32>(w - 1 - ax)) >> 4)),
                                   static_cast<i16>(y - ((static_cast<i32>(scale) * static_cast<i32>(ay)) >> 4)),
                                   clip, scale, flip);
            }
        }
    } else {
        std::printf("error(27) \r");
    }
}

void sprite_blit_column(AssetStore &assets, void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip)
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
        sprite_blit_scaled(assets, sprite, x, y1, clip, static_cast<u8>(cur_s), 0);
        cur_s = static_cast<u16>(static_cast<i16>(cur_s) + q);
        err = static_cast<i16>(err + rem);
        if (err >= std::abs(steps)) {
            err = static_cast<i16>(err - std::abs(steps));
            cur_s = static_cast<u16>(static_cast<i16>(cur_s) + sgn);
        }
    }
}

void sprite_blit_slanted(AssetStore &assets, void *sprite, i16 x1, i16 y1, u8 s1,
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
        s = static_cast<u8 *>(assets.load(reinterpret_cast<DatEntry *>(s)));
    }
    if (s[0] != 1U) {
        assets.fatal_error(0x1A);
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

void sprite_init_noise(HudState &hud, Rng &visual_rng, const WorldState &world)
{
    visual_rng.seed(static_cast<u32>(static_cast<i32>(world.map_seed_x) + static_cast<i32>(world.map_seed_y) * 256));
    for (i16 i = 0; i < 256; i++) {
        hud.noise_lut[static_cast<size_t>(i)] = static_cast<u8>(visual_rng.range(256U));
    }
}

void sprite_blit_foliage_line(AssetStore &assets, const HudState &hud, void *spr1, void *spr2, i16 x1, i16 y1, u8 s1,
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
        if ((hud.noise_lut[noise_i++] & 7U) < ratio) {
            sprite_blit_scaled(assets, spr1, static_cast<i16>(x1 - 7), static_cast<i16>(y - 2), clip, static_cast<u8>(cur_s), 0);
        } else {
            sprite_blit_scaled(assets, spr2, static_cast<i16>(x1 - 7), static_cast<i16>(y - 2), clip, static_cast<u8>(cur_s), 0);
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

void sprite_anim_init(AssetStore &assets)
{
    assets.init_bldg_anim_frames();
}

void sprite_anim_draw(AssetStore &assets, HudState &hud, i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip)
{
    u8 frame = hud.slot_frame[static_cast<size_t>(slot + 2)];
    if (frame >= AssetStore::kBldgAnimFrameCounts[anim_type - 1U]) {
        frame = 0U;
    }
    sprite_blit(assets, assets.bldg_anim_frames[anim_type - 1U][frame], x, y, clip, 16, 0);
    frame++;
    hud.slot_frame[static_cast<size_t>(slot + 2)] = frame;
    hud.anim_dirty = 1U;
}

} // namespace stronghold
