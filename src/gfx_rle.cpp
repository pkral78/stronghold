#include "gfx.hpp"
#include "plat_video.hpp"

#include <cstring>

namespace stronghold {

#define FB_W 320
#define FB_H 200
#define MAP_W 148
#define MAP_H 60

static i16 rle_decode_row_impl(const u8 *rle, u8 *dst, i16 width, bool transparent, bool flip)
{
    const u8 *start = rle;
    i32 idx;
    i32 step;
    i32 rem;

    if (rle == NULL || dst == NULL || width <= 0) {
        return 0;
    }

    idx = flip ? ((i32)width - 1) : 0;
    step = flip ? -1 : 1;
    rem = (i32)width;

    while (rem > 0) {
        u8 cmd = *rle++;

        if (cmd == 0x80U) {
            continue;
        }
        if (cmd < 0x80U) {
            i32 cnt = (i32)cmd + 1;
            i32 i;

            for (i = 0; i < cnt; i++) {
                u8 px = *rle++;
                if ((!transparent || px != 0U) && idx >= 0 && idx < (i32)width) {
                    dst[idx] = px;
                }
                idx += step;
            }
            rem -= cnt;
        } else {
            i32 cnt = (i32)(cmd ^ 0xFFU) + 2;
            u8 px = *rle++;

            if (!transparent || px != 0U) {
                i32 i;

                for (i = 0; i < cnt; i++) {
                    if (idx >= 0 && idx < (i32)width) {
                        dst[idx] = px;
                    }
                    idx += step;
                }
            } else {
                idx += step * cnt;
            }
            rem -= cnt;
        }
    }

    return (i16)(rle - start);
}

static void draw_tile_marker_2x3(i16 x, u8 y, u8 c1, u8 c2, u8 *dst_fb, bool diag_slash)
{
    i32 off;

    if (dst_fb == NULL || x < 0 || x + 1 >= FB_W || (i32)y + 2 >= FB_H) {
        return;
    }
    off = (i32)y * FB_W + (i32)x;
    dst_fb[off] = c1;
    dst_fb[off + 1] = c1;
    off += FB_W;
    dst_fb[off] = diag_slash ? c1 : c2;
    dst_fb[off + 1] = diag_slash ? c2 : c1;
    off += FB_W;
    dst_fb[off] = c2;
    dst_fb[off + 1] = c2;
}

static void map_flags_rect_op(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask, bool is_or)
{
    i16 x;
    i16 y;

    if (flags == NULL || x2 < x1 || y2 < y1) {
        return;
    }
    if (x2 < 0 || x1 >= MAP_W || y2 < 0 || y1 >= MAP_H) {
        return;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 >= MAP_W) {
        x2 = MAP_W - 1;
    }
    if (y2 >= MAP_H) {
        y2 = MAP_H - 1;
    }

    for (y = y1; y <= y2; y++) {
        u16 *row = flags + (i32)y * MAP_W;
        if (is_or) {
            for (x = x1; x <= x2; x++) {
                row[x] |= mask;
            }
        } else {
            for (x = x1; x <= x2; x++) {
                row[x] &= mask;
            }
        }
    }
}

i16 rle_decode_row(const u8 *rle, u8 *row_buf, i16 width)
{
    return rle_decode_row_impl(rle, row_buf, width, false, false);
}

i16 rle_decode_row_transparent(const u8 *rle, u8 *dst, i16 width)
{
    return rle_decode_row_impl(rle, dst, width, true, false);
}

i16 rle_decode_row_flipped(const u8 *rle, u8 *row_buf, i16 width)
{
    return rle_decode_row_impl(rle, row_buf, width, false, true);
}

i16 rle_decode_row_flipped_transparent(const u8 *rle, u8 *dst, i16 width)
{
    return rle_decode_row_impl(rle, dst, width, true, true);
}

void gfx_replace_color(u8 *fb, u8 from_col, u8 to_col)
{
    u32 i;

    if (fb == NULL) {
        return;
    }
    for (i = 0; i < (u32)FB_W * (u32)FB_H; i++) {
        if (fb[i] == from_col) {
            fb[i] = to_col;
        }
    }
}

void gfx_blit_scaled_row(u8 *dst, const u8 *row, i16 skip, i16 w, i16 draw_w, u16 scale_mask)
{
    i16 row_i = 0;
    i16 dst_i = 0;

    if (dst == NULL || row == NULL || w <= 0 || draw_w <= 0) {
        return;
    }

    while (dst_i < draw_w && row_i < w) {
        if ((scale_mask & 1U) != 0U) {
            if (skip > 0) {
                skip--;
            } else {
                u8 px = row[row_i];
                if (px != 0U) {
                    dst[dst_i] = px;
                }
                dst_i++;
            }
        }
        row_i++;
        scale_mask = (u16)((scale_mask >> 1) | ((scale_mask & 1U) << 15));
    }
}

i16 rle_count_run(const u8 *src, u16 max1, u16 max2)
{
    u16 limit = (max1 < max2) ? max1 : max2;
    u16 len = 1U;
    u8 first;

    if (src == NULL || limit == 0U) {
        return 0;
    }
    first = src[0];
    while (len < limit && src[len] == first) {
        len++;
    }
    return (i16)len;
}

i16 rle_encode_row(const u8 *src, u8 *rle_dst, i16 width)
{
    const u8 *cur;
    const u8 *lit_start;
    const u8 *src_end;
    u8 *out;

    if (src == NULL || rle_dst == NULL || width <= 0) {
        return 0;
    }

    cur = src;
    lit_start = src;
    src_end = src + width;
    out = rle_dst;

    while (cur < src_end) {
        i32 rem = (i32)(src_end - cur);
        i32 cap = (rem > 0x80) ? 0x80 : rem;
        const u8 *scan_end = cur + cap;
        const u8 *p = cur + 1;
        u8 val = *cur;
        i32 run_len;

        while (p < scan_end && *p == val) {
            p++;
        }
        run_len = (i32)(p - cur);

        if (run_len >= 3) {
            if (lit_start != cur) {
                i32 lit_len = (i32)(cur - lit_start);
                *out++ = (u8)(lit_len - 1);
                memcpy(out, lit_start, (size_t)lit_len);
                out += lit_len;
            }
            *out++ = (u8)(1 - run_len);
            *out++ = val;
            cur += run_len;
            lit_start = cur;
        } else {
            i32 lit_len;

            cur++;
            lit_len = (i32)(cur - lit_start);
            if (lit_len >= 0x80 || cur >= src_end) {
                *out++ = (u8)(lit_len - 1);
                memcpy(out, lit_start, (size_t)lit_len);
                out += lit_len;
                lit_start = cur;
            }
        }
    }

    return (i16)(out - rle_dst);
}

void gfx_dither_row(u8 *row_buf, i16 width, i16 color, i16 thresh, const u8 *noise, i16 seed)
{
    u8 col = (u8)color;
    u8 thr = (u8)thresh;
    u16 idx = (u16)seed & 0xFFU;
    i16 i;

    if (row_buf == NULL || noise == NULL || width <= 0) {
        return;
    }

    if (col != 0U) {
        for (i = 0; i < width; i++) {
            if (row_buf[i] != 0U) {
                idx = (u16)((idx + 1U) & 0xFFU);
                row_buf[i] = (noise[idx] < thr) ? col : 0U;
            }
        }
    } else {
        for (i = 0; i < width; i++) {
            if (row_buf[i] != 0U) {
                u8 n = noise[idx];
                idx = (u16)((idx + 1U) & 0xFFU);
                if (n >= thr) {
                    row_buf[i] = 0U;
                }
            }
        }
    }
}

void gfx_draw_map_slash(i16 x, u8 y, u8 c1, u8 c2, u8 *dst_fb)
{
    draw_tile_marker_2x3(x, y, c1, c2, dst_fb, true);
}

void gfx_draw_map_backslash(i16 x, u8 y, u8 c1, u8 c2, u8 *dst_fb)
{
    draw_tile_marker_2x3(x, y, c1, c2, dst_fb, false);
}

void gfx_map_flags_or_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask)
{
    map_flags_rect_op(flags, x1, y1, x2, y2, mask, true);
}

void gfx_map_flags_and_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask)
{
    map_flags_rect_op(flags, x1, y1, x2, y2, mask, false);
}

void gfx_set_palette_range(IVideo &video, const u8 *pal, i16 start, i16 count)
{
    if (pal == nullptr || count <= 0) {
        return;
    }
    video.set_palette_range(pal, static_cast<u8>(start), static_cast<u16>(count));
}

} // namespace stronghold
