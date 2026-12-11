/*
 * OVR_07: 2D geometry, clipped filled triangles, rectangles & Cohen-Sutherland lines
 * Original STRONG.EXE overlay 7 (seg[36], 1,736 bytes, 5 functions).
 */
#include <stdio.h>
#include <stdlib.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Swap two 16-bit integers */
void far ovr07_swap(int far *a, int far *b)
{
    int tmp = *a;
    *a = *b;
    *b = tmp;
}

/* 0x0026: Signum (-1, 0, +1) */
int far ovr07_sign(int val)
{
    if (val < 0) {
        return -1;
    }
    if (val == 0) {
        return 0;
    }
    return 1;
}

/* 0x0044: Filled triangle rasterizer with fast unclipped path & clipped span loop */
void far ovr07_fill_triangle(
    int x1, int y1, int x2, int y2, int x3, int y3,
    word color, RectSeg far *clip)
{
    int min_x = clip->x1;
    int min_y = clip->y1;
    int max_x = clip->x2;
    int max_y = clip->y2;
    int tmp;
    int cur_x_short, err_short, step_short, rem_short, sgn_short;
    int cur_x_long,  err_long,  step_long,  rem_long,  sgn_long;
    int y;

    if (x1 >= min_x && x1 <= max_x && y1 >= min_y && y1 <= max_y &&
        x2 >= min_x && x2 <= max_x && y2 >= min_y && y2 <= max_y &&
        x3 >= min_x && x3 <= max_x && y3 >= min_y && y3 <= max_y) {
        ovr00_fill_tri_fast(x1, y1, x2, y2, x3, y3, color, clip->seg);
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
        printf("y1 %d yn %d y3 %d yx %d ", y1, min_y, y3, max_y);
        ovr00_wait_key();
    }

    /* Long edge (x1,y1) -> (x3,y3) */
    cur_x_long = x1;
    if (y1 != y3) {
        step_long = (x3 - x1) / (y3 - y1);
        rem_long  = abs((x3 - x1) % (y3 - y1));
        sgn_long  = ovr07_sign(x3 - x1);
        err_long  = (y3 - y1) >> 1;
    }

    /* Upper half: (x1,y1) -> (x2,y2) */
    cur_x_short = x1;
    err_short   = (y2 - y1) >> 1;
    sgn_short   = ovr07_sign(x2 - x1);
    if (y1 == y2) {
        step_short = 0;
        rem_short  = 0;
    } else {
        step_short = (x2 - x1) / (y2 - y1);
        rem_short  = abs((x2 - x1) % (y2 - y1));
    }

    for (y = y1; y < y2; y++) {
        if (y >= min_y && y <= max_y) {
            ovr00_hline_clip(cur_x_short, cur_x_long, y, color, clip);
        }
        cur_x_short += step_short;
        err_short   += rem_short;
        if (err_short >= y2 - y1) {
            cur_x_short += sgn_short;
            err_short   -= (y2 - y1);
        }
        cur_x_long += step_long;
        err_long   += rem_long;
        if (err_long >= y3 - y1) {
            cur_x_long += sgn_long;
            err_long   -= (y3 - y1);
        }
    }

    /* Lower half: (x2,y2) -> (x3,y3) */
    cur_x_short = x2;
    err_short   = (y3 - y2) >> 1;
    sgn_short   = ovr07_sign(x3 - x2);
    if (y2 == y3) {
        step_short = 0;
        rem_short  = 0;
    } else {
        step_short = (x3 - x2) / (y3 - y2);
        rem_short  = abs((x3 - x2) % (y3 - y2));
    }

    for (y = y2; y <= y3; y++) {
        if (y >= min_y && y <= max_y) {
            ovr00_hline_clip(cur_x_short, cur_x_long, y, color, clip);
        }
        cur_x_short += step_short;
        err_short   += rem_short;
        if (err_short >= y3 - y2) {
            cur_x_short += sgn_short;
            err_short   -= (y3 - y2);
        }
        cur_x_long += step_long;
        err_long   += rem_long;
        if (err_long >= y3 - y1) {
            cur_x_long += sgn_long;
            err_long   -= (y3 - y1);
        }
    }
}

/* 0x03c4: Clipped solid rectangle fill */
void far ovr07_fill_rect(
    int x1, int y1, int x2, int y2, word color, RectSeg far *clip)
{
    int tmp;

    if (x2 < x1) { tmp = x1; x1 = x2; x2 = tmp; }
    if (y2 < y1) { tmp = y1; y1 = y2; y2 = tmp; }

    if (x1 < clip->x1) x1 = clip->x1;
    if (y1 < clip->y1) y1 = clip->y1;
    if (x2 > clip->x2) x2 = clip->x2;
    if (y2 > clip->y2) y2 = clip->y2;

    if (x1 <= x2 && y1 <= y2) {
        ovr00_fill_rect(x1, y1, x2, y2, (int)color, clip->seg);
    }
}

/* 0x0466: Cohen-Sutherland clipped line drawer */
void far ovr07_draw_line(
    int x1, int y1, int x2, int y2, byte color, RectSeg far *clip)
{
    int  min_x = clip->x1;
    int  min_y = clip->y1;
    int  max_x = clip->x2;
    int  max_y = clip->y2;
    byte code1, code2, reject;
    int  need_clip, tmp;

    code1 = 0;
    if (x1 < min_x) code1 += 1;
    if (x1 > max_x) code1 += 4;
    if (y1 < min_y) code1 += 2;
    if (y1 > max_y) code1 += 8;

    code2 = 0;
    if (x2 < min_x) code2 += 1;
    if (x2 > max_x) code2 += 4;
    if (y2 < min_y) code2 += 2;
    if (y2 > max_y) code2 += 8;

    need_clip = (code1 != 0 || code2 != 0);
    reject    = code1 & code2;

    while (reject == 0 && need_clip) {
        if (code1 == 0) {
            byte tc = code1; code1 = code2; code2 = tc;
            tmp = x1; x1 = x2; x2 = tmp;
            tmp = y1; y1 = y2; y2 = tmp;
        }

        if (code1 & 1) {
            y1 += (int)((long)(y2 - y1) * (long)(min_x - x1) / (long)(x2 - x1));
            x1  = min_x;
        } else if (code1 & 2) {
            x1 += (int)((long)(x2 - x1) * (long)(min_y - y1) / (long)(y2 - y1));
            y1  = min_y;
        } else if (code1 & 4) {
            y1 += (int)((long)(y2 - y1) * (long)(max_x - x1) / (long)(x2 - x1));
            x1  = max_x;
        } else if (code1 & 8) {
            x1 += (int)((long)(x2 - x1) * (long)(max_y - y1) / (long)(y2 - y1));
            y1  = max_y;
        }

        code1 = 0;
        if (x1 < min_x) code1 += 1;
        if (x1 > max_x) code1 += 4;
        if (y1 < min_y) code1 += 2;
        if (y1 > max_y) code1 += 8;

        need_clip = (code1 != 0 || code2 != 0);
        reject    = code1 & code2;
    }

    if (!need_clip) {
        ovr00_draw_line_raw(x1, y1, x2, y2, color, clip->seg);
    }
}
