#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include "globals.h"

typedef int (far *RowDecodeFn)(byte far *rle_src, byte far *row_buf, int width);

byte far * far ovr06_compress_rect(byte far *src, int x1, int y1, int x2, int y2, word hdr_len)
{
    word max_rle;
    byte far *base;
    byte far *hdr;
    byte far *src_p;
    byte far *dst_p;
    int w;
    int h;
    int rows;
    int n;
    word rle_len;

    w = x2 - x1 + 1;
    h = y2 - y1 + 1;
    max_rle = (word)((w + ((word)w >> 7) + 2) * h);
    base = (byte far *)ovr17_alloc((dword)max_rle + hdr_len - 1);
    hdr = base + hdr_len - 10;
    src_p = src + x1 + y1 * 320;
    dst_p = base + hdr_len - 1;

    rows = h;
    while (rows != 0) {
        n = ovr00_fn_032d(src_p, dst_p, w);
        dst_p += n;
        src_p += 320;
        rows--;
    }

    rle_len = (word)(dst_p - (base + hdr_len - 1));
    if (rle_len > max_rle) {
        fatal_error(5);
    }
    *(word far *)(hdr + 3) = 0;
    *(word far *)(hdr + 1) = rle_len;
    *(int far *)(hdr + 5) = w;
    *(int far *)(hdr + 7) = h;
    hdr[0] = 1;
    ovr17_realloc(base, (dword)rle_len + hdr_len - 1);
    return base;
}

byte far * far ovr06_capture_rle(byte far *src, int x1, int y1, int x2, int y2)
{
    return ovr06_compress_rect(src, x1, y1, x2, y2, 10);
}

byte far * far ovr06_capture_anchored(byte far *src, int x1, int y1, int x2, int y2, int ax, int ay)
{
    byte far *p;

    p = ovr06_compress_rect(src, x1, y1, x2, y2, 15);
    *(int far *)(p + 1) = ax;
    *(int far *)(p + 3) = ay;
    p[0] = 2;
    return p;
}

void far ovr06_blit_rle(void far *sprite, word dst_off, word dst_seg)
{
    byte far *s = (byte far *)sprite;
    byte far *rle;
    int rows;
    int n;

    if (s == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (byte far *)ovr17_load_res((DatEntry far *)s);
    }
    if (s[0] != 1) {
        fatal_error(0x1A);
    }
    rle = s + 9;
    rows = *(int far *)(s + 7);
    while (rows != 0) {
        n = ovr00_fn_0241(rle, (byte far *)MK_FP(dst_seg, dst_off), *(int far *)(s + 5));
        rle += n;
        dst_off += 320;
        rows--;
    }
}

void far ovr06_blit_rle_dir(void far *sprite, word dst_off, word dst_seg, char flip)
{
    byte far *s = (byte far *)sprite;
    byte far *rle;
    int rows;
    int n;

    if (flip == 0) {
        ovr06_blit_rle(s, dst_off, dst_seg);
    } else if (s != 0) {
        rle = s + 9;
        for (rows = *(int far *)(s + 7); rows != 0; rows--) {
            n = ovr00_fn_03fc(rle, (byte far *)MK_FP(dst_seg, dst_off), *(int far *)(s + 5));
            rle += n;
            dst_off += 320;
        }
    }
}

void far ovr06_blit_clipped(void far *sprite, int x, int y, RectSeg far *clip, char flip)
{
    byte far *s = (byte far *)sprite;
    byte row_buf[320];
    int cx1, cy1, cx2, cy2;
    int dx, dy, right, bottom;
    int src_skip, draw_w, draw_rows;
    int w, h;
    word dst_off, dst_seg;
    byte far *rle;
    RowDecodeFn dec_fn;
    int row, n;

    if (s == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (byte far *)ovr17_load_res((DatEntry far *)s);
    }
    if (s[0] != 1) {
        fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    w = *(int far *)(s + 5);
    h = *(int far *)(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        ovr06_blit_rle_dir(s, (word)(x + y * 320), clip->seg, flip);
        return;
    }

    dec_fn = (flip == 0) ? ovr00_fn_0203 : ovr00_fn_03b6;
    if (x + w - 1 < cx1 || x > cx2) {
        return;
    }
    if (x < cx1) {
        src_skip = cx1 - x;
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    right = (x + w - 1 > cx2) ? cx2 : (x + w - 1);
    draw_w = right - dx + 1;
    dy = (y < cy1) ? cy1 : y;
    bottom = (y + h - 1 > cy2) ? cy2 : (y + h - 1);
    draw_rows = bottom - y + 1;

    dst_off = (word)(dx + dy * 320);
    dst_seg = clip->seg;
    rle = s + 9;
    for (row = 0; row < draw_rows && row + y <= cy2; row++) {
        n = dec_fn(rle, row_buf, w);
        rle += n;
        if (row + y >= cy1) {
            blit_transparent_row((byte far *)MK_FP(dst_seg, dst_off), row_buf + src_skip, draw_w);
            dst_off += 320;
        }
    }
}

void far ovr06_blit_opaque(void far *sprite, int x, int y, RectSeg far *clip)
{
    byte far *s = (byte far *)sprite;
    byte row_buf[320];
    int cx1, cy1, cx2, cy2;
    int dx, dy, right, bottom;
    int src_skip, draw_w, draw_rows;
    int w, h;
    word dst_off, dst_seg;
    byte far *rle;
    int row, n;

    if (s == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (byte far *)ovr17_load_res((DatEntry far *)s);
    }
    if (s[0] != 1) {
        fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    w = *(int far *)(s + 5);
    h = *(int far *)(s + 7);

    if (x >= cx1 && y >= cy1 && x + w - 1 <= cx2 && y + h - 1 <= cy2) {
        ovr06_blit_rle_dir(s, (word)(x + y * 320), clip->seg, 0);
        return;
    }

    if (x + w - 1 < cx1 || x > cx2) {
        return;
    }
    if (x < cx1) {
        src_skip = cx1 - x;
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    right = (x + w - 1 > cx2) ? cx2 : (x + w - 1);
    draw_w = right - dx + 1;
    dy = (y < cy1) ? cy1 : y;
    bottom = (y + h - 1 > cy2) ? cy2 : (y + h - 1);
    draw_rows = bottom - y + 1;

    dst_off = (word)(dx + dy * 320);
    dst_seg = clip->seg;
    rle = s + 9;
    for (row = 0; row < draw_rows && row + y <= cy2; row++) {
        n = ovr00_fn_0203(rle, row_buf, w);
        rle += n;
        if (row + y >= cy1) {
            memcpy((byte far *)MK_FP(dst_seg, dst_off), row_buf + src_skip, draw_w);
            dst_off += 320;
        }
    }
}

void far ovr06_blit_scaled(void far *sprite, int x, int y, RectSeg far *clip, byte scale, char flip)
{
    byte far *s = (byte far *)sprite;
    byte row_buf[320];
    int cx1, cx2, dx, src_skip, draw_w;
    word cy1, cy2, cur_y, row, bit, h, w;
    word dst_off, dst_seg;
    byte far *rle;
    RowDecodeFn dec_fn;
    int n;

    if (s == 0 || scale == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (byte far *)ovr17_load_res((DatEntry far *)s);
    }
    if (s[0] != 1) {
        fatal_error(0x1A);
    }
    if (scale >= 16) {
        ovr06_blit_clipped(s, x, y, clip, flip);
        return;
    }
    cx1 = clip->x1;
    cy1 = (word)clip->y1;
    cx2 = clip->x2;
    cy2 = (word)clip->y2;
    if (x < cx1) {
        src_skip = cx1 - x;
        dx = cx1;
    } else {
        dx = x;
        src_skip = 0;
    }
    draw_w = cx2 - dx + 1;
    if (draw_w <= 0) {
        return;
    }
    cur_y = (word)y;
    dst_off = (word)(dx + cur_y * 320);
    dst_seg = clip->seg;
    bit = 1;
    dec_fn = (flip == 0) ? ovr00_fn_0203 : ovr00_fn_03b6;
    rle = s + 9;
    w = *(word far *)(s + 5);
    h = *(word far *)(s + 7);
    for (row = 0; row < h && cur_y <= cy2; row++) {
        n = dec_fn(rle, row_buf, w);
        rle += n;
        if (g_scale_masks[scale] & bit) {
            if (cur_y >= cy1) {
                ovr00_fn_02b5((byte far *)MK_FP(dst_seg, dst_off), row_buf, src_skip, w, draw_w, g_scale_masks[scale]);
            }
            dst_off += 320;
            cur_y++;
        }
        bit = (bit == 0x8000U) ? 1 : (bit << 1);
    }
}

void far ovr06_dissolve_row(byte far *row, int count, byte color, byte thresh)
{
    while (count != 0) {
        if (*row != 0) {
            if ((byte)ovr17_rand_range(256) > thresh) {
                *row = 0;
            } else {
                *row = color;
            }
        }
        row++;
        count--;
    }
}

void far ovr06_remap_row(byte far *row, int count)
{
    while (count != 0) {
        *row = g_remap_lut[*row];
        row++;
        count--;
    }
}

void far ovr06_blit_tinted(void far *sprite, int x, int y, RectSeg far *clip,
                           byte scale, char flip, byte color, byte thresh, byte seed)
{
    byte far *s = (byte far *)sprite;
    byte row_buf[320];
    int cx1, cx2, dx, draw_w;
    word cy1, cy2, cur_y, row, bit, src_skip, w, h;
    word dst_off, dst_seg;
    byte far *rle;
    RowDecodeFn dec_fn;
    int ax, ay, n;

    if (s == 0 || scale == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (byte far *)ovr17_load_res((DatEntry far *)s);
    }
    if (s[0] != 2) {
        fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = (word)clip->y1;
    cx2 = clip->x2;
    cy2 = (word)clip->y2;
    ax = *(int far *)(s + 1);
    ay = *(int far *)(s + 3);
    w = *(word far *)(s + 10);
    h = *(word far *)(s + 12);

    if (flip == 0) {
        x -= (int)((word)scale * ax) >> 4;
    } else {
        x -= (int)(((word)scale * ((int)w - 1 - ax)) >> 4);
    }
    cur_y = (word)(y - ((int)((word)scale * ay) >> 4));

    if (x < cx1) {
        src_skip = (word)(cx1 - x);
        dx = cx1;
        if (src_skip >= w) {
            return;
        }
    } else {
        dx = x;
        src_skip = 0;
    }
    draw_w = cx2 - dx + 1;
    if (draw_w <= 0) {
        return;
    }
    dst_off = (word)(dx + cur_y * 320);
    dst_seg = clip->seg;
    bit = 1;
    dec_fn = (flip == 0) ? ovr00_fn_0203 : ovr00_fn_03b6;
    rle = s + 14;

    if (color == 0xFF) {
        for (row = 0; row < h && cur_y <= cy2; row++) {
            n = dec_fn(rle, row_buf, w);
            rle += n;
            if (g_scale_masks[scale] & bit) {
                if (cur_y >= cy1) {
                    ovr06_remap_row(row_buf + src_skip, w - src_skip);
                    ovr00_fn_02b5((byte far *)MK_FP(dst_seg, dst_off), row_buf, src_skip, w, draw_w, g_scale_masks[scale]);
                }
                dst_off += 320;
                cur_y++;
            }
            bit = (bit == 0x8000U) ? 1 : (bit << 1);
        }
    } else {
        for (row = 0; row < h && cur_y <= cy2; row++) {
            n = dec_fn(rle, row_buf, w);
            rle += n;
            if (g_scale_masks[scale] & bit) {
                if (cur_y >= cy1) {
                    ovr00_fn_044e(row_buf + src_skip, w - src_skip, color, thresh, g_noise_lut, seed);
                    ovr00_fn_02b5((byte far *)MK_FP(dst_seg, dst_off), row_buf, src_skip, w, draw_w, g_scale_masks[scale]);
                }
                dst_off += 320;
                cur_y++;
            }
            bit = (bit == 0x8000U) ? 1 : (bit << 1);
        }
    }
}

void far ovr06_blit(void far *sprite, int x, int y, RectSeg far *clip, byte scale, char flip)
{
    byte far *s = (byte far *)sprite;
    int ax, ay, w;

    if (s == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (byte far *)ovr17_load_res((DatEntry far *)s);
    }
    if (s[0] == 1) {
        if (scale == 16) {
            ovr06_blit_clipped(s, x, y, clip, flip);
        } else {
            ovr06_blit_scaled(s, x, y, clip, scale, flip);
        }
    } else if (s[0] == 2) {
        ax = *(int far *)(s + 1);
        ay = *(int far *)(s + 3);
        w = *(int far *)(s + 10);
        if (flip == 0) {
            if (scale == 16) {
                ovr06_blit_clipped(s + 5, x - ax, y - ay, clip, 0);
            } else {
                ovr06_blit_scaled(s + 5,
                                  x - ((int)((word)scale * ax) >> 4),
                                  y - ((int)((word)scale * ay) >> 4),
                                  clip, scale, 0);
            }
        } else {
            if (scale == 16) {
                ovr06_blit_clipped(s + 5, x + ax - (w - 1), y - ay, clip, flip);
            } else {
                ovr06_blit_scaled(s + 5,
                                  x - (int)(((word)scale * (w - 1 - ax)) >> 4),
                                  y - ((int)((word)scale * ay) >> 4),
                                  clip, scale, flip);
            }
        }
    } else {
        printf("error(27) \r");
        ovr00_wait_key();
    }
}

void far ovr06_blit_column(void far *sprite, int x, int y1, byte s1, int y2, byte s2, RectSeg far *clip)
{
    int tmp_i;
    byte tmp_b;
    int steps, q, rem, sgn, err;
    word cur_s;

    if (y2 < y1) {
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    steps = (y2 - y1) >> 1;
    if (steps == 0) {
        q = 0;
        rem = 0;
    } else {
        q = ((int)s2 - (int)s1) / steps;
        rem = abs(((int)s2 - (int)s1) % steps);
    }
    sgn = ovr07_sign((int)s2 - (int)s1);
    err = abs(steps) >> 1;
    cur_s = s1;
    for (; y1 <= y2; y1 += 2) {
        ovr06_blit_scaled(sprite, x, y1, clip, (byte)cur_s, 0);
        cur_s += q;
        err += rem;
        if (err >= abs(steps)) {
            err -= abs(steps);
            cur_s += sgn;
        }
    }
}

static void blit_slanted_row(word vga_seg, int y, int x, byte far *row_buf,
                             word skip, word src_w, word max_w, word mask,
                             int dx, int dy_q, int dy_rem, int dy_sgn,
                             int cy1, int cy2)
{
    int err = dx >> 1;
    word bit = 1;
    word src_i = 0;
    word seen = 0;
    word drawn = 0;
    byte far *vga = (byte far *)MK_FP(vga_seg, 0);

    for (; src_i < src_w; src_i++) {
        if (mask & bit) {
            if (seen >= skip) {
                if (row_buf[src_i] != 0 && y >= cy1 && y <= cy2) {
                    vga[x + y * 320] = row_buf[src_i];
                }
                x++;
                drawn++;
                if (drawn >= max_w) {
                    return;
                }
            }
            seen++;
            err += dy_rem;
            y += dy_q;
            if (err >= dx) {
                y += dy_sgn;
                err -= dx;
            }
        }
        bit = (bit == 0x8000U) ? 1 : (bit << 1);
    }
}

void far ovr06_blit_slanted(void far *sprite, int x1, int y1, byte s1,
                            int x2, int y2, byte s2, RectSeg far *clip, char flip)
{
    byte far *s = (byte far *)sprite;
    byte row_buf[320];
    int tmp_i;
    byte tmp_b;
    int cx1, cy1, cx2, cy2;
    int dx_start, src_skip, draw_w;
    int span_x, span_y, dy_q, dy_rem, dy_sgn;
    word row, bit, w, h;
    byte far *rle;
    RowDecodeFn dec_fn;
    byte scale;
    int n;

    if (x2 < x1) {
        tmp_i = x1; x1 = x2; x2 = tmp_i;
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    if (s == 0 || s1 == 0) {
        return;
    }
    if (s[0] == 0) {
        s = (byte far *)ovr17_load_res((DatEntry far *)s);
    }
    if (s[0] != 1) {
        fatal_error(0x1A);
    }
    cx1 = clip->x1;
    cy1 = clip->y1;
    cx2 = clip->x2;
    cy2 = clip->y2;
    if (x1 < cx1) {
        src_skip = cx1 - x1;
        dx_start = cx1;
    } else {
        dx_start = x1;
        src_skip = 0;
    }
    draw_w = ((x2 > cx2) ? cx2 : x2) - dx_start + 1;
    if (draw_w <= 0) {
        return;
    }
    scale = (s1 > s2) ? s1 : s2;
    w = *(word far *)(s + 5);
    h = *(word far *)(s + 7);
    y1 -= (int)(h * scale) >> 4;
    bit = 1;
    dec_fn = (flip == 0) ? ovr00_fn_0203 : ovr00_fn_03b6;
    rle = s + 9;
    span_x = x2 - x1;
    span_y = (y2 - ((int)(h * scale) >> 4)) - y1;
    if (span_x == 0) {
        dy_q = 0;
        dy_rem = 0;
    } else {
        dy_q = span_y / span_x;
        dy_rem = abs(span_y % span_x);
    }
    dy_sgn = ovr07_sign(span_y);
    for (row = 0; row < h && y1 <= cy2; row++) {
        n = dec_fn(rle, row_buf, w);
        rle += n;
        if (g_scale_masks[scale] & bit) {
            blit_slanted_row(clip->seg, y1, dx_start, row_buf, src_skip, w, draw_w,
                             g_scale_masks[scale], span_x, dy_q, dy_rem, dy_sgn, cy1, cy2);
            y1++;
        }
        bit = (bit == 0x8000U) ? 1 : (bit << 1);
    }
}

void far ovr06_init_noise(void)
{
    int i;

    rng_seed((long)g_map_seed_x + (long)(g_map_seed_y * 256));
    for (i = 0; i < 256; i++) {
        g_noise_lut[i] = (byte)ovr17_rand_range(256);
    }
}

void far ovr06_blit_foliage_line(void far *spr1, void far *spr2, int x1, int y1, byte s1,
                                 int x2, int y2, byte s2, RectSeg far *clip, byte ratio)
{
    int tmp_i;
    byte tmp_b;
    int steps, sq, srem, ssgn, serr;
    int xq, xrem, xsgn, xerr;
    word cur_s, noise_i;
    int y;

    y1 += ((int)((word)s1 * 56) >> 4);
    y2 += ((int)((word)s2 * 56) >> 4);
    ovr07_draw_line(x1, y1, x2, y2, 0x35, clip);
    if (y2 < y1) {
        tmp_i = x1; x1 = x2; x2 = tmp_i;
        tmp_i = y1; y1 = y2; y2 = tmp_i;
        tmp_b = s1; s1 = s2; s2 = tmp_b;
    }
    steps = (y2 - y1) / 4;
    if (steps == 0) {
        sq = 0; srem = 0;
        xq = 0; xrem = 0;
    } else {
        sq = ((int)s2 - (int)s1) / steps;
        srem = abs(((int)s2 - (int)s1) % steps);
        xq = (x2 - x1) / steps;
        xrem = abs((x2 - x1) % steps);
    }
    ssgn = ovr07_sign((int)s2 - (int)s1);
    xsgn = ovr07_sign(x2 - x1);
    serr = steps >> 1;
    xerr = serr;
    cur_s = s1;
    noise_i = (word)(x1 << 2);

    for (y = y1; y <= y2; y += 4) {
        noise_i &= 0xFF;
        if ((g_noise_lut[noise_i++] & 7) < ratio) {
            ovr06_blit_scaled(spr1, x1 - 7, y - 2, clip, (byte)cur_s, 0);
        } else {
            ovr06_blit_scaled(spr2, x1 - 7, y - 2, clip, (byte)cur_s, 0);
        }
        cur_s += sq;
        serr += srem;
        if (serr >= steps) {
            serr -= steps;
            cur_s += ssgn;
        }
        x1 += xq;
        xerr += xrem;
        if (xerr >= steps) {
            xerr -= steps;
            x1 += xsgn;
        }
    }
}
