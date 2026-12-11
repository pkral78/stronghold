/*
 * gfx_geom.c: 2D geometry, clipped filled triangles, rectangles & Cohen-Sutherland lines.
 */
#include <stdio.h>
#include <stdlib.h>
#include "plat_input.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Swap two 16-bit integers */
void geom_swap_i16(i16 *a, i16 *b)
{
    i16 tmp = *a;
    *a = *b;
    *b = tmp;
}

/* Signum (-1, 0, +1) */
i16 geom_sign_i16(i16 val)
{
    if (val < 0) {
        return -1;
    }
    if (val == 0) {
        return 0;
    }
    return 1;
}

/* Filled triangle rasterizer with fast unclipped path & clipped span loop */
void geom_fill_triangle(
    i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3,
    u16 color, RectBuf *clip)
{
    i16 min_x = clip->x1;
    i16 min_y = clip->y1;
    i16 max_x = clip->x2;
    i16 max_y = clip->y2;
    i16 tmp;
    i16 cur_x_short, err_short, step_short, rem_short, sgn_short;
    i16 cur_x_long,  err_long = 0, step_long = 0, rem_long = 0, sgn_long = 0;
    i16 y;

    if (x1 >= min_x && x1 <= max_x && y1 >= min_y && y1 <= max_y &&
        x2 >= min_x && x2 <= max_x && y2 >= min_y && y2 <= max_y &&
        x3 >= min_x && x3 <= max_x && y3 >= min_y && y3 <= max_y) {
        gfx_fill_tri_fast(x1, y1, x2, y2, x3, y3, (u8)color, clip->fb);
        return;
    }

    /* Sort vertices ascending by Y: y1 <= y2 <= y3 */
    if (y2 < y1) {
        tmp = x1; x1 = x2; x2 = tmp;
        tmp = y1; y1 = y2; y2 = tmp;
    }
    if (y3 < y1) {
        tmp = x1; x1 = x3; x3 = tmp;
        tmp = y1; y1 = y3; y3 = tmp;
    }
    if (y3 < y2) {
        tmp = x2; x2 = x3; x3 = tmp;
        tmp = y2; y2 = y3; y3 = tmp;
    }

    /* Trivial reject against clip rect */
    if (y1 > max_y || y3 < min_y) {
        return;
    }
    if (x1 < min_x && x2 < min_x && x3 < min_x) {
        return;
    }
    if (x1 > max_x && x2 > max_x && x3 > max_x) {
        return;
    }

    if (y1 > 199) {
        printf("y1 %d yn %d y3 %d yx %d ", (int)y1, (int)min_y, (int)y3, (int)max_y);
        (void)plat_getkey();
    }

    /* Long edge (x1,y1) -> (x3,y3) */
    cur_x_long = x1;
    if (y1 != y3) {
        step_long = (i16)((x3 - x1) / (y3 - y1));
        rem_long  = (i16)abs((x3 - x1) % (y3 - y1));
        sgn_long  = geom_sign_i16((i16)(x3 - x1));
        err_long  = (i16)((y3 - y1) >> 1);
    }

    /* Upper half: (x1,y1) -> (x2,y2) */
    cur_x_short = x1;
    err_short   = (i16)((y2 - y1) >> 1);
    sgn_short   = geom_sign_i16((i16)(x2 - x1));
    if (y1 == y2) {
        step_short = 0;
        rem_short  = 0;
    } else {
        step_short = (i16)((x2 - x1) / (y2 - y1));
        rem_short  = (i16)abs((x2 - x1) % (y2 - y1));
    }

    for (y = y1; y < y2; y++) {
        if (y >= min_y && y <= max_y) {
            gfx_hline_clip(cur_x_short, cur_x_long, y, color, clip);
        }
        cur_x_short = (i16)(cur_x_short + step_short);
        err_short   = (i16)(err_short + rem_short);
        if (err_short >= y2 - y1) {
            cur_x_short = (i16)(cur_x_short + sgn_short);
            err_short   = (i16)(err_short - (y2 - y1));
        }
        cur_x_long = (i16)(cur_x_long + step_long);
        err_long   = (i16)(err_long + rem_long);
        if (err_long >= y3 - y1) {
            cur_x_long = (i16)(cur_x_long + sgn_long);
            err_long   = (i16)(err_long - (y3 - y1));
        }
    }

    /* Lower half: (x2,y2) -> (x3,y3) */
    cur_x_short = x2;
    err_short   = (i16)((y3 - y2) >> 1);
    sgn_short   = geom_sign_i16((i16)(x3 - x2));
    if (y2 == y3) {
        step_short = 0;
        rem_short  = 0;
    } else {
        step_short = (i16)((x3 - x2) / (y3 - y2));
        rem_short  = (i16)abs((x3 - x2) % (y3 - y2));
    }

    for (y = y2; y <= y3; y++) {
        if (y >= min_y && y <= max_y) {
            gfx_hline_clip(cur_x_short, cur_x_long, y, color, clip);
        }
        cur_x_short = (i16)(cur_x_short + step_short);
        err_short   = (i16)(err_short + rem_short);
        if (err_short >= y3 - y2) {
            cur_x_short = (i16)(cur_x_short + sgn_short);
            err_short   = (i16)(err_short - (y3 - y2));
        }
        cur_x_long = (i16)(cur_x_long + step_long);
        err_long   = (i16)(err_long + rem_long);
        if (err_long >= y3 - y1) {
            cur_x_long = (i16)(cur_x_long + sgn_long);
            err_long   = (i16)(err_long - (y3 - y1));
        }
    }
}

/* Clipped solid rectangle fill */
void geom_fill_rect(
    i16 x1, i16 y1, i16 x2, i16 y2, u16 color, RectBuf *clip)
{
    i16 tmp;

    if (x2 < x1) { tmp = x1; x1 = x2; x2 = tmp; }
    if (y2 < y1) { tmp = y1; y1 = y2; y2 = tmp; }

    if (x1 < clip->x1) x1 = clip->x1;
    if (y1 < clip->y1) y1 = clip->y1;
    if (x2 > clip->x2) x2 = clip->x2;
    if (y2 > clip->y2) y2 = clip->y2;

    if (x1 <= x2 && y1 <= y2) {
        gfx_fill_rect(x1, y1, x2, y2, (u8)color, clip->fb);
    }
}

/* Cohen-Sutherland clipped line drawer */
void geom_draw_line(
    i16 x1, i16 y1, i16 x2, i16 y2, u8 color, RectBuf *clip)
{
    i16 min_x = clip->x1;
    i16 min_y = clip->y1;
    i16 max_x = clip->x2;
    i16 max_y = clip->y2;
    u8  code1, code2, reject;
    i16 need_clip, tmp;

    code1 = 0;
    if (x1 < min_x) code1 = (u8)(code1 + 1U);
    if (x1 > max_x) code1 = (u8)(code1 + 4U);
    if (y1 < min_y) code1 = (u8)(code1 + 2U);
    if (y1 > max_y) code1 = (u8)(code1 + 8U);

    code2 = 0;
    if (x2 < min_x) code2 = (u8)(code2 + 1U);
    if (x2 > max_x) code2 = (u8)(code2 + 4U);
    if (y2 < min_y) code2 = (u8)(code2 + 2U);
    if (y2 > max_y) code2 = (u8)(code2 + 8U);

    need_clip = (code1 != 0 || code2 != 0);
    reject    = (u8)(code1 & code2);

    while (reject == 0 && need_clip) {
        if (code1 == 0) {
            u8 tc = code1; code1 = code2; code2 = tc;
            tmp = x1; x1 = x2; x2 = tmp;
            tmp = y1; y1 = y2; y2 = tmp;
        }

        if (code1 & 1U) {
            y1 = (i16)(y1 + (i16)((i32)(y2 - y1) * (i32)(min_x - x1) / (i32)(x2 - x1)));
            x1  = min_x;
        } else if (code1 & 2U) {
            x1 = (i16)(x1 + (i16)((i32)(x2 - x1) * (i32)(min_y - y1) / (i32)(y2 - y1)));
            y1  = min_y;
        } else if (code1 & 4U) {
            y1 = (i16)(y1 + (i16)((i32)(y2 - y1) * (i32)(max_x - x1) / (i32)(x2 - x1)));
            x1  = max_x;
        } else if (code1 & 8U) {
            x1 = (i16)(x1 + (i16)((i32)(x2 - x1) * (i32)(max_y - y1) / (i32)(y2 - y1)));
            y1  = max_y;
        }

        code1 = 0;
        if (x1 < min_x) code1 = (u8)(code1 + 1U);
        if (x1 > max_x) code1 = (u8)(code1 + 4U);
        if (y1 < min_y) code1 = (u8)(code1 + 2U);
        if (y1 > max_y) code1 = (u8)(code1 + 8U);

        need_clip = (code1 != 0 || code2 != 0);
        reject    = (u8)(code1 & code2);
    }

    if (!need_clip) {
        gfx_draw_line_raw(x1, y1, x2, y2, color, clip->fb);
    }
}

} // namespace stronghold
