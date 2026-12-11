#include "gfx.hpp"

#include <string.h>

namespace stronghold {

#define FB_W 320
#define FB_H 200

typedef struct {
    i32 x;
    i32 step_x;
    i32 sgn;
    i32 rem;
    i32 dy;
    i32 err;
} TriEdge;

static void swap_i16(i16 *a, i16 *b)
{
    i16 tmp = *a;
    *a = *b;
    *b = tmp;
}

static bool clamp_screen_rect(i16 *x1, i16 *y1, i16 *x2, i16 *y2)
{
    if (*x1 > *x2) {
        swap_i16(x1, x2);
    }
    if (*y1 > *y2) {
        swap_i16(y1, y2);
    }
    if (*x2 < 0 || *x1 >= FB_W || *y2 < 0 || *y1 >= FB_H) {
        return false;
    }
    if (*x1 < 0) {
        *x1 = 0;
    }
    if (*x2 >= FB_W) {
        *x2 = FB_W - 1;
    }
    if (*y1 < 0) {
        *y1 = 0;
    }
    if (*y2 >= FB_H) {
        *y2 = FB_H - 1;
    }
    return true;
}

static void put_pixel_clipped(u8 *dst_fb, i32 x, i32 y, u8 color)
{
    if (x >= 0 && x < FB_W && y >= 0 && y < FB_H) {
        dst_fb[y * FB_W + x] = color;
    }
}

static u8 slope_base_shade(u8 e1, u8 e2, u8 e3, u8 base_offset)
{
    /* Wrap (e3 + e1) to 8 bits before adding e2 so the shade band matches original arithmetic. */
    u8 sum_lo = (u8)(e3 + e1);
    u16 sum = (u16)sum_lo + (u16)e2;
    u8 band = (u8)(sum >> 7);

    if (band > 2U) {
        band = 2U;
    }
    return (u8)((u8)(band * 5U) + base_offset);
}

static void tri_edge_init(TriEdge *e, i16 x_start, i16 y_start, i16 x_end, i16 y_end)
{
    i32 dx = (i32)x_end - (i32)x_start;
    i32 dy = (i32)y_end - (i32)y_start;

    e->x = (i32)x_start;
    e->sgn = (dx < 0) ? -1 : 1;
    e->dy = dy;
    e->err = dy >> 1;
    if (dy == 0) {
        e->step_x = 0;
        e->rem = 0;
    } else {
        i32 rem = dx % dy;
        e->step_x = dx / dy;
        e->rem = (rem < 0) ? -rem : rem;
    }
}

static void tri_edge_step(TriEdge *e)
{
    e->x += e->step_x;
    if (e->err < e->rem) {
        e->x += e->sgn;
        e->err = e->err - e->rem + e->dy;
    } else {
        e->err = e->err - e->rem;
    }
}

static void tri_draw_span(u8 *dst_fb, i32 y, i32 x_a, i32 x_b, u8 color)
{
    i32 left = (x_a < x_b) ? x_a : x_b;
    i32 right = (x_a < x_b) ? x_b : x_a;

    if (y < 0 || y >= FB_H || right < 0 || left >= FB_W) {
        return;
    }
    if (left < 0) {
        left = 0;
    }
    if (right >= FB_W) {
        right = FB_W - 1;
    }
    memset(dst_fb + y * FB_W + left, color, (size_t)(right - left + 1));
}

void gfx_blit_rect(i16 x1, i16 y1, i16 x2, i16 y2, const u8 *src_fb, u8 *dst_fb)
{
    i32 row;
    i32 w;
    i32 off;

    if (src_fb == NULL || dst_fb == NULL || x2 < x1 || y2 < y1) {
        return;
    }
    if (!clamp_screen_rect(&x1, &y1, &x2, &y2)) {
        return;
    }
    w = (i32)x2 - (i32)x1 + 1;
    off = (i32)y1 * FB_W + (i32)x1;
    for (row = y1; row <= y2; row++) {
        memmove(dst_fb + off, src_fb + off, (size_t)w);
        off += FB_W;
    }
}

void gfx_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb)
{
    i32 row;
    i32 w;
    i32 off;

    if (dst_fb == NULL) {
        return;
    }
    if (!clamp_screen_rect(&x1, &y1, &x2, &y2)) {
        return;
    }
    w = (i32)x2 - (i32)x1 + 1;
    off = (i32)y1 * FB_W + (i32)x1;
    for (row = y1; row <= y2; row++) {
        memset(dst_fb + off, color, (size_t)w);
        off += FB_W;
    }
}

void gfx_hline_clip(i16 x1, i16 x2, i16 y, u16 color, const RectBuf *clip)
{
    i32 off;

    if (clip == NULL || clip->fb == NULL) {
        return;
    }
    if (x1 > x2) {
        swap_i16(&x1, &x2);
    }
    if (x1 < clip->x1) {
        x1 = clip->x1;
    }
    if (x2 > clip->x2) {
        x2 = clip->x2;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (x2 >= FB_W) {
        x2 = FB_W - 1;
    }
    if (x1 > x2 || y < clip->y1 || y > clip->y2 || y < 0 || y >= FB_H) {
        return;
    }
    off = (i32)y * FB_W + (i32)x1;
    memset(clip->fb + off, (u8)color, (size_t)((i32)x2 - (i32)x1 + 1));
}

void gfx_hline(i16 x1, i16 x2, i16 y, u8 color, u8 *dst_fb)
{
    if (dst_fb == NULL || y < 0 || y >= FB_H) {
        return;
    }
    if (x1 > x2) {
        swap_i16(&x1, &x2);
    }
    if (x2 < 0 || x1 >= FB_W) {
        return;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (x2 >= FB_W) {
        x2 = FB_W - 1;
    }
    memset(dst_fb + (i32)y * FB_W + (i32)x1, color, (size_t)((i32)x2 - (i32)x1 + 1));
}

void gfx_draw_line_raw(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb)
{
    i32 dx;
    i32 dy;
    i32 y_step;
    i32 x;
    i32 y;
    i32 err;
    i32 inc_no_step;
    i32 inc_step;
    i32 count;
    i32 i;

    if (dst_fb == NULL) {
        return;
    }

    dx = (i32)x2 - (i32)x1;
    if (dx == 0) {
        if (y2 < y1) {
            swap_i16(&y1, &y2);
        }
        for (y = y1; y <= y2; y++) {
            put_pixel_clipped(dst_fb, x1, y, color);
        }
        return;
    }
    if (dx < 0) {
        dx = -dx;
        swap_i16(&x1, &x2);
        swap_i16(&y1, &y2);
    }

    dy = (i32)y2 - (i32)y1;
    if (dy == 0) {
        gfx_hline(x1, x2, y1, color, dst_fb);
        return;
    }
    y_step = 1;
    if (dy < 0) {
        dy = -dy;
        y_step = -1;
    }

    x = x1;
    y = y1;
    if (dy <= dx) {
        inc_no_step = dy * 2;
        err = inc_no_step - dx;
        inc_step = err - dx;
        count = dx + 1;
        for (i = 0; i < count; i++) {
            put_pixel_clipped(dst_fb, x, y, color);
            x++;
            if (err >= 0) {
                y += y_step;
                err += inc_step;
            } else {
                err += inc_no_step;
            }
        }
    } else {
        inc_no_step = dx * 2;
        err = inc_no_step - dy;
        inc_step = err - dy;
        count = dy + 1;
        for (i = 0; i < count; i++) {
            put_pixel_clipped(dst_fb, x, y, color);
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

void gfx_fill_tri_fast(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u8 color, u8 *dst_fb)
{
    TriEdge long_edge;
    TriEdge short_edge;
    i32 y;

    if (dst_fb == NULL) {
        return;
    }

    if (y1 > y2) {
        swap_i16(&x1, &x2);
        swap_i16(&y1, &y2);
    }
    if (y1 > y3) {
        swap_i16(&x1, &x3);
        swap_i16(&y1, &y3);
    }
    if (y2 > y3) {
        swap_i16(&x2, &x3);
        swap_i16(&y2, &y3);
    }

    tri_edge_init(&long_edge, x1, y1, x3, y3);
    tri_edge_init(&short_edge, x1, y1, x2, y2);

    for (y = y1; y < y2; y++) {
        tri_draw_span(dst_fb, y, short_edge.x, long_edge.x, color);
        tri_edge_step(&short_edge);
        tri_edge_step(&long_edge);
    }

    tri_edge_init(&short_edge, x2, y2, x3, y3);
    /* ASM L_098a reloads initial long_err = dy_long >> 1 on lower-half entry. */
    long_edge.err = long_edge.dy >> 1;

    for (y = y2; y <= y3; y++) {
        tri_draw_span(dst_fb, y, short_edge.x, long_edge.x, color);
        tri_edge_step(&short_edge);
        tri_edge_step(&long_edge);
    }
}

void gfx_planar_to_chunky(const u8 *src, u8 *dst, u16 count, u8 nplanes, u16 row_bytes)
{
    u8 bit_mask = 0x80U;
    const u8 *base = src;
    u16 i;

    if (src == NULL || dst == NULL || nplanes == 0U) {
        return;
    }

    for (i = 0; i < count; i++) {
        u8 px = 0U;
        const u8 *p = base;
        u8 plane;

        for (plane = 0; plane < nplanes; plane++) {
            if ((*p & bit_mask) != 0U) {
                px |= (u8)(1U << plane);
            }
            p += row_bytes;
        }
        dst[i] = px;

        if ((bit_mask & 1U) != 0U) {
            bit_mask = 0x80U;
            base++;
        } else {
            bit_mask >>= 1;
        }
    }
}

u16 gfx_bswap16(u16 val)
{
    return (u16)(((val & 0x00FFU) << 8) | ((val & 0xFF00U) >> 8));
}

u32 gfx_bswap32(u32 val)
{
    return ((val & 0x000000FFUL) << 24) |
           ((val & 0x0000FF00UL) << 8) |
           ((val & 0x00FF0000UL) >> 8) |
           ((val & 0xFF000000UL) >> 24);
}

u8 gfx_slope_shade_a(u8 e1, u8 e2, u8 e3)
{
    u8 base = slope_base_shade(e1, e2, e3, 0xF4U);
    u8 diff = (u8)(e2 - e1);
    /* Portable 8-bit arithmetic shift right by 2: sar (i8)diff, 2. */
    i8 slope = (i8)(((diff ^ 0x80U) >> 2) - 0x20);
    i8 adj = (i8)(slope + 2);

    if (adj < 0) {
        adj = 0;
    } else if (adj > 4) {
        adj = 4;
    }
    return (u8)(base - (u8)adj);
}

u8 gfx_slope_shade_b(u8 e1, u8 e2, u8 e3)
{
    return slope_base_shade(e1, e2, e3, 0xF2U);
}

void gfx_blit_transparent_row(u8 *dst, const u8 *src, u16 count)
{
    u16 i;

    if (dst == NULL || src == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        u8 px = src[i];
        if (px != 0U) {
            dst[i] = px;
        }
    }
}

} // namespace stronghold
