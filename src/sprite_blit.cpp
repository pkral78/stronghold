/*
 * sprite_blit.c: RLE sprite compressor/blitter, isometric perspective scaling & animation helpers.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_input.hpp"
#include "strong.hpp"
#include "endian.hpp"

namespace stronghold {

typedef i16 (*RowDecodeFn)(const u8 *rle_src, u8 *row_buf, i16 width);

u8 *sprite_compress_rect(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len)
{
    u16 max_rle;
    u8 *base;
    u8 *hdr;
    u8 *src_p;
    u8 *dst_p;
    i16 w;
    i16 h;
    i16 rows;
    i16 n;
    u16 rle_len;

    w = (i16)(x2 - x1 + 1);
    h = (i16)(y2 - y1 + 1);
    max_rle = (u16)((w + ((u16)w >> 7) + 2) * h);
    base = (u8 *)app.assets.alloc((u32)max_rle + hdr_len - 1U);
    hdr = base + hdr_len - 10;
    src_p = src + (i32)y1 * 320 + (i32)x1;
    dst_p = base + hdr_len - 1;

    rows = h;
    while (rows != 0) {
        n = rle_encode_row(src_p, dst_p, w);
        dst_p += n;
        src_p += 320;
        rows--;
    }

    rle_len = (u16)(dst_p - (base + hdr_len - 1));
    if (rle_len > max_rle) {
        app.fatal_error(5);
    }
    wr_u16_le(hdr + 3, 0);
    wr_u16_le(hdr + 1, rle_len);
    wr_i16_le(hdr + 5, w);
    wr_i16_le(hdr + 7, h);
    hdr[0] = 1;
    base = (u8 *)app.assets.realloc(base, (u32)rle_len + hdr_len - 1U);
    return base;
}

u8 *sprite_capture_rle(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2)
{
    return sprite_compress_rect(app, src, x1, y1, x2, y2, 10);
}

u8 *sprite_capture_anchored(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay)
{
    u8 *p;

    p = sprite_compress_rect(app, src, x1, y1, x2, y2, 15);
    wr_i16_le(p + 1, ax);
    wr_i16_le(p + 3, ay);
    p[0] = 2;
    return p;
}

void sprite_blit_rle(GameApp &app, void *sprite, u16 dst_off, u8 *dst_fb)
{
    u8 *s = (u8 *)sprite;
    u8 *rle;
    i16 rows;
    i16 w;
    i16 n;
    u32 off = dst_off;

    if (s == NULL) {
        return;
    }
    if (s[0] == 0) {
        s = (u8 *)app.assets.load((DatEntry *)s);
    }
    if (s[0] != 1) {
        app.fatal_error(0x1A);
    }
    rle = s + 9;
    w = rd_i16_le(s + 5);
    rows = rd_i16_le(s + 7);
    while (rows != 0) {
        n = rle_decode_row_transparent(rle, dst_fb + off, w);
        rle += n;
        off += 320U;
        rows--;
    }
}

void sprite_blit_rle_dir(GameApp &app, void *sprite, u16 dst_off, u8 *dst_fb, char flip)
{
    u8 *s = (u8 *)sprite;
    u8 *rle;
    i16 rows;
    i16 w;
    i16 n;
    u32 off = dst_off;

    if (flip == 0) {
        sprite_blit_rle(app, s, dst_off, dst_fb);
    } else if (s != NULL) {
        rle = s + 9;
        w = rd_i16_le(s + 5);
        for (rows = rd_i16_le(s + 7); rows != 0; rows--) {
            n = rle_decode_row_flipped_transparent(rle, dst_fb + off, w);
            rle += n;
            off += 320U;
        }
    }
}

void sprite_blit_clipped(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, char flip)
{
    u8 *s = (u8 *)sprite;
    u8 row_buf[320];
    i16 cx1, cy1, cx2, cy2;
    i16 dx, dy, right, bottom;
    i16 src_skip, draw_w, draw_rows;
    i16 w, h;
    i32 dst_off;
    u8 *dst_fb;
    u8 *rle;
    RowDecodeFn dec_fn;
    i16 row, n;

    if (s == NULL) {
        return;
    }
    if (s[0] == 0) {
        s = (u8 *)app.assets.load((DatEntry *)s);
    }
    if (s[0] != 1) {
        app.fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    w = rd_i16_le(s + 5);
    h = rd_i16_le(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        sprite_blit_rle_dir(app, s, (u16)((i32)y * 320 + (i32)x), clip->fb, flip);
        return;
    }

    dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    if (x + w - 1 < cx1 || x > cx2) {
        return;
    }
    if (x < cx1) {
        src_skip = (i16)(cx1 - x);
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    right = (x + w - 1 > cx2) ? cx2 : (i16)(x + w - 1);
    draw_w = (i16)(right - dx + 1);
    dy = (y < cy1) ? cy1 : y;
    bottom = (y + h - 1 > cy2) ? cy2 : (i16)(y + h - 1);
    draw_rows = (i16)(bottom - y + 1);

    dst_off = (i32)dy * 320 + (i32)dx;
    dst_fb = clip->fb;
    rle = s + 9;
    for (row = 0; row < draw_rows && row + y <= cy2; row++) {
        n = dec_fn(rle, row_buf, w);
        rle += n;
        if (row + y >= cy1) {
            gfx_blit_transparent_row(dst_fb + dst_off, row_buf + src_skip, (u16)draw_w);
            dst_off += 320;
        }
    }
}

void sprite_blit_opaque(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip)
{
    u8 *s = (u8 *)sprite;
    u8 row_buf[320];
    i16 cx1, cy1, cx2, cy2;
    i16 dx, dy, right, bottom;
    i16 src_skip, draw_w, draw_rows;
    i16 w, h;
    i32 dst_off;
    u8 *dst_fb;
    u8 *rle;
    i16 row, n;

    if (s == NULL) {
        return;
    }
    if (s[0] == 0) {
        s = (u8 *)app.assets.load((DatEntry *)s);
    }
    if (s[0] != 1) {
        app.fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    w = rd_i16_le(s + 5);
    h = rd_i16_le(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        sprite_blit_rle_dir(app, s, (u16)((i32)y * 320 + (i32)x), clip->fb, 0);
        return;
    }

    if (x + w - 1 < cx1 || x > cx2) {
        return;
    }
    if (x < cx1) {
        src_skip = (i16)(cx1 - x);
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    right = (x + w - 1 > cx2) ? cx2 : (i16)(x + w - 1);
    draw_w = (i16)(right - dx + 1);
    dy = (y < cy1) ? cy1 : y;
    bottom = (y + h - 1 > cy2) ? cy2 : (i16)(y + h - 1);
    draw_rows = (i16)(bottom - y + 1);

    dst_off = (i32)dy * 320 + (i32)dx;
    dst_fb = clip->fb;
    rle = s + 9;
    for (row = 0; row < draw_rows && row + y <= cy2; row++) {
        n = rle_decode_row(rle, row_buf, w);
        rle += n;
        if (row + y >= cy1) {
            memcpy(dst_fb + dst_off, row_buf + src_skip, (size_t)draw_w);
            dst_off += 320;
        }
    }
}

void sprite_blit_scaled(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    u8 *s = (u8 *)sprite;
    u8 row_buf[320];
    i16 cx1, cx2, dx, src_skip, draw_w;
    i16 cy1, cy2, cur_y;
    u16 row, bit, h, w;
    i32 dst_off;
    u8 *dst_fb;
    u8 *rle;
    RowDecodeFn dec_fn;
    i16 n;

    if (s == NULL || scale == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (u8 *)app.assets.load((DatEntry *)s);
    }
    if (s[0] != 1) {
        app.fatal_error(0x1A);
    }
    if (scale >= 16) {
        sprite_blit_clipped(app, s, x, y, clip, flip);
        return;
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    if (x < cx1) {
        src_skip = (i16)(cx1 - x);
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    draw_w = (i16)(cx2 - dx + 1);
    if (draw_w <= 0) {
        return;
    }
    cur_y = y;
    dst_off = (i32)cur_y * 320 + (i32)dx;
    dst_fb = clip->fb;
    bit = 1;
    dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    rle = s + 9;
    w = rd_u16_le(s + 5);
    h = rd_u16_le(s + 7);
    for (row = 0; row < h && cur_y <= cy2; row++) {
        n = dec_fn(rle, row_buf, (i16)w);
        rle += n;
        if (HudState::kScaleMasks[scale] & bit) {
            if (cur_y >= cy1) {
                gfx_blit_scaled_row(dst_fb + dst_off, row_buf, src_skip, (i16)w, draw_w, HudState::kScaleMasks[scale]);
            }
            dst_off += 320;
            cur_y++;
        }
        bit = (bit == 0x8000U) ? 1U : (u16)(bit << 1);
    }
}

void sprite_dissolve_row(GameApp &app, u8 *row, i16 count, u8 color, u8 thresh)
{
    while (count != 0) {
        if (*row != 0) {
            if ((u8)app.hud.visual_rng.range(256U) > thresh) {
                *row = 0;
            } else {
                *row = color;
            }
        }
        row++;
        count--;
    }
}

void sprite_remap_row(GameApp &app, u8 *row, i16 count)
{
    while (count != 0) {
        *row = app.hud.remap_lut[*row];
        row++;
        count--;
    }
}

void sprite_blit_tinted(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip,
                       u8 scale, char flip, u8 color, u8 thresh, u8 seed)
{
    u8 *s = (u8 *)sprite;
    u8 row_buf[320];
    i16 cx1, cx2, dx, draw_w;
    i16 cy1, cy2, cur_y;
    u16 row, bit, src_skip, w, h;
    i32 dst_off;
    u8 *dst_fb;
    u8 *rle;
    RowDecodeFn dec_fn;
    i16 ax, ay, n;

    if (s == NULL || scale == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (u8 *)app.assets.load((DatEntry *)s);
    }
    if (s[0] != 2) {
        app.fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    ax = rd_i16_le(s + 1);
    ay = rd_i16_le(s + 3);
    w = rd_u16_le(s + 10);
    h = rd_u16_le(s + 12);

    if (flip == 0) {
        x = (i16)(x - (((i32)scale * (i32)ax) >> 4));
    } else {
        x = (i16)(x - (((i32)scale * (i32)((i16)w - 1 - ax)) >> 4));
    }
    cur_y = (i16)(y - (((i32)scale * (i32)ay) >> 4));

    if (x < cx1) {
        src_skip = (u16)(cx1 - x);
        dx = cx1;
        if (src_skip >= w) {
            return;
        }
    } else {
        dx = x;
        src_skip = 0;
    }
    draw_w = (i16)(cx2 - dx + 1);
    if (draw_w <= 0) {
        return;
    }
    dst_off = (i32)cur_y * 320 + (i32)dx;
    dst_fb = clip->fb;
    bit = 1;
    dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    rle = s + 14;

    if (color == 0xFF) {
        for (row = 0; row < h && cur_y <= cy2; row++) {
            n = dec_fn(rle, row_buf, (i16)w);
            rle += n;
            if (HudState::kScaleMasks[scale] & bit) {
                if (cur_y >= cy1) {
                    sprite_remap_row(app, row_buf + src_skip, (i16)(w - src_skip));
                    gfx_blit_scaled_row(dst_fb + dst_off, row_buf, (i16)src_skip, (i16)w, draw_w, HudState::kScaleMasks[scale]);
                }
                dst_off += 320;
                cur_y++;
            }
            bit = (bit == 0x8000U) ? 1U : (u16)(bit << 1);
        }
    } else {
        for (row = 0; row < h && cur_y <= cy2; row++) {
            n = dec_fn(rle, row_buf, (i16)w);
            rle += n;
            if (HudState::kScaleMasks[scale] & bit) {
                if (cur_y >= cy1) {
                    gfx_dither_row(row_buf + src_skip, (i16)(w - src_skip), (i16)color, (i16)thresh, app.hud.noise_lut.data(), (i16)seed);
                    gfx_blit_scaled_row(dst_fb + dst_off, row_buf, (i16)src_skip, (i16)w, draw_w, HudState::kScaleMasks[scale]);
                }
                dst_off += 320;
                cur_y++;
            }
            bit = (bit == 0x8000U) ? 1U : (u16)(bit << 1);
        }
    }
}

void sprite_blit(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    u8 *s = (u8 *)sprite;
    i16 ax, ay, w;

    if (s == NULL) {
        return;
    }
    if (s[0] == 0) {
        s = (u8 *)app.assets.load((DatEntry *)s);
    }
    if (s[0] == 1) {
        if (scale == 16) {
            sprite_blit_clipped(app, s, x, y, clip, flip);
        } else {
            sprite_blit_scaled(app, s, x, y, clip, scale, flip);
        }
    } else if (s[0] == 2) {
        ax = rd_i16_le(s + 1);
        ay = rd_i16_le(s + 3);
        w = rd_i16_le(s + 10);
        if (flip == 0) {
            if (scale == 16) {
                sprite_blit_clipped(app, s + 5, (i16)(x - ax), (i16)(y - ay), clip, 0);
            } else {
                sprite_blit_scaled(app, s + 5,
                                  (i16)(x - (((i32)scale * (i32)ax) >> 4)),
                                  (i16)(y - (((i32)scale * (i32)ay) >> 4)),
                                  clip, scale, 0);
            }
        } else {
            if (scale == 16) {
                sprite_blit_clipped(app, s + 5, (i16)(x + ax - (w - 1)), (i16)(y - ay), clip, flip);
            } else {
                sprite_blit_scaled(app, s + 5,
                                  (i16)(x - (((i32)scale * (i32)(w - 1 - ax)) >> 4)),
                                  (i16)(y - (((i32)scale * (i32)ay) >> 4)),
                                  clip, scale, flip);
            }
        }
    } else {
        printf("error(27) \r");
        (void)app.plat.input.getkey();
    }
}

void sprite_blit_column(GameApp &app, void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip)
{
    i16 tmp_i;
    u8 tmp_b;
    i16 steps, q, rem, sgn, err;
    u16 cur_s;

    if (y2 < y1) {
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    steps = (i16)((y2 - y1) >> 1);
    if (steps == 0) {
        q = 0;
        rem = 0;
    } else {
        q = (i16)(((i16)s2 - (i16)s1) / steps);
        rem = (i16)abs(((i16)s2 - (i16)s1) % steps);
    }
    sgn = geom_sign_i16((i16)((i16)s2 - (i16)s1));
    err = (i16)(abs(steps) >> 1);
    cur_s = s1;
    for (; y1 <= y2; y1 = (i16)(y1 + 2)) {
        sprite_blit_scaled(app, sprite, x, y1, clip, (u8)cur_s, 0);
        cur_s = (u16)((i16)cur_s + q);
        err = (i16)(err + rem);
        if (err >= abs(steps)) {
            err = (i16)(err - abs(steps));
            cur_s = (u16)((i16)cur_s + sgn);
        }
    }
}

static void blit_slanted_row(u8 *vga, i16 y, i16 x, u8 *row_buf,
                             u16 skip, u16 src_w, u16 max_w, u16 mask,
                             i16 dx, i16 dy_q, i16 dy_rem, i16 dy_sgn,
                             i16 cy1, i16 cy2)
{
    i16 err = (i16)(dx >> 1);
    u16 bit = 1;
    u16 src_i = 0;
    u16 seen = 0;
    u16 drawn = 0;

    for (; src_i < src_w; src_i++) {
        if (mask & bit) {
            if (seen >= skip) {
                if (row_buf[src_i] != 0 && y >= cy1 && y <= cy2) {
                    vga[(i32)y * 320 + (i32)x] = row_buf[src_i];
                }
                x++;
                drawn++;
                if (drawn >= max_w) {
                    return;
                }
            }
            seen++;
            err = (i16)(err + dy_rem);
            y = (i16)(y + dy_q);
            if (err >= dx) {
                y = (i16)(y + dy_sgn);
                err = (i16)(err - dx);
            }
        }
        bit = (bit == 0x8000U) ? 1U : (u16)(bit << 1);
    }
}

void sprite_blit_slanted(GameApp &app, void *sprite, i16 x1, i16 y1, u8 s1,
                        i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip)
{
    u8 *s = (u8 *)sprite;
    u8 row_buf[320];
    i16 tmp_i;
    u8 tmp_b;
    i16 cx1, cy1, cx2, cy2;
    i16 dx_start, src_skip, draw_w;
    i16 span_x, span_y, dy_q, dy_rem, dy_sgn;
    u16 row, bit, w, h;
    u8 *rle;
    RowDecodeFn dec_fn;
    u8 scale;
    i16 n;

    if (x2 < x1) {
        tmp_i = x1; x1 = x2; x2 = tmp_i;
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    if (s == NULL || s1 == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (u8 *)app.assets.load((DatEntry *)s);
    }
    if (s[0] != 1) {
        app.fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    if (x1 < cx1) {
        src_skip = (i16)(cx1 - x1);
        dx_start = cx1;
    } else {
        dx_start = x1;
        src_skip = 0;
    }
    draw_w = (i16)(((x2 > cx2) ? cx2 : x2) - dx_start + 1);
    if (draw_w <= 0) {
        return;
    }
    scale = (s1 > s2) ? s1 : s2;
    w = rd_u16_le(s + 5);
    h = rd_u16_le(s + 7);
    y1 = (i16)(y1 - (((i32)h * (i32)scale) >> 4));
    bit = 1;
    dec_fn = (flip == 0) ? rle_decode_row : rle_decode_row_flipped;
    rle = s + 9;
    span_x = (i16)(x2 - x1);
    span_y = (i16)((y2 - (((i32)h * (i32)scale) >> 4)) - y1);
    if (span_x == 0) {
        dy_q = 0;
        dy_rem = 0;
    } else {
        dy_q = (i16)(span_y / span_x);
        dy_rem = (i16)abs(span_y % span_x);
    }
    dy_sgn = geom_sign_i16(span_y);
    for (row = 0; row < h && y1 <= cy2; row++) {
        n = dec_fn(rle, row_buf, (i16)w);
        rle += n;
        if (HudState::kScaleMasks[scale] & bit) {
            blit_slanted_row(clip->fb, y1, dx_start, row_buf, (u16)src_skip, w, (u16)draw_w,
                             HudState::kScaleMasks[scale], span_x, dy_q, dy_rem, dy_sgn, cy1, cy2);
            y1++;
        }
        bit = (bit == 0x8000U) ? 1U : (u16)(bit << 1);
    }
}

void sprite_init_noise(GameApp &app)
{
    i16 i;

    app.hud.visual_rng.seed((u32)((i32)app.world.map_seed_x + (i32)app.world.map_seed_y * 256));
    for (i = 0; i < 256; i++) {
        app.hud.noise_lut[i] = (u8)app.hud.visual_rng.range(256U);
    }
}

void sprite_blit_foliage_line(GameApp &app, void *spr1, void *spr2, i16 x1, i16 y1, u8 s1,
                             i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio)
{
    i16 tmp_i;
    u8 tmp_b;
    i16 steps, sq, srem, ssgn, serr;
    i16 xq, xrem, xsgn, xerr;
    u16 cur_s, noise_i;
    i16 y;

    y1 = (i16)(y1 + (((i32)s1 * 56) >> 4));
    y2 = (i16)(y2 + (((i32)s2 * 56) >> 4));
    geom_draw_line(x1, y1, x2, y2, 0x35, clip);
    if (y2 < y1) {
        tmp_i = x1; x1 = x2; x2 = tmp_i;
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    steps = (i16)((y2 - y1) / 4);
    if (steps == 0) {
        sq = 0; srem = 0;
        xq = 0; xrem = 0;
    } else {
        sq = (i16)(((i16)s2 - (i16)s1) / steps);
        srem = (i16)abs(((i16)s2 - (i16)s1) % steps);
        xq = (i16)((x2 - x1) / steps);
        xrem = (i16)abs((x2 - x1) % steps);
    }
    ssgn = geom_sign_i16((i16)((i16)s2 - (i16)s1));
    xsgn = geom_sign_i16((i16)(x2 - x1));
    serr = (i16)(steps >> 1);
    xerr = serr;
    cur_s = s1;
    noise_i = (u16)((u16)x1 << 2);

    for (y = y1; y <= y2; y = (i16)(y + 4)) {
        noise_i &= 0xFFU;
        if ((app.hud.noise_lut[noise_i++] & 7U) < ratio) {
            sprite_blit_scaled(app, spr1, (i16)(x1 - 7), (i16)(y - 2), clip, (u8)cur_s, 0);
        } else {
            sprite_blit_scaled(app, spr2, (i16)(x1 - 7), (i16)(y - 2), clip, (u8)cur_s, 0);
        }
        cur_s = (u16)((i16)cur_s + sq);
        serr = (i16)(serr + srem);
        if (serr >= steps) {
            serr = (i16)(serr - steps);
            cur_s = (u16)((i16)cur_s + ssgn);
        }
        x1 = (i16)(x1 + xq);
        xerr = (i16)(xerr + xrem);
        if (xerr >= steps) {
            xerr = (i16)(xerr - steps);
            x1 = (i16)(x1 + xsgn);
        }
    }
}

/* --- Animation frame helpers --- */

void sprite_anim_init(GameApp &app)
{
    app.assets.init_bldg_anim_frames();
}

void sprite_anim_draw(GameApp &app, i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip)
{
    AssetStore &assets = app.assets;
    u8 frame;

    frame = app.hud.slot_frame[slot + 2];
    if (frame >= AssetStore::kBldgAnimFrameCounts[anim_type - 1]) {
        frame = 0;
    }
    sprite_blit(app, assets.bldg_anim_frames[anim_type - 1][frame], x, y, clip, 16, 0);
    frame++;
    app.hud.slot_frame[slot + 2] = frame;
    app.hud.anim_dirty = 1;
}

} // namespace stronghold
