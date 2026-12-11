/*
 * OVR_08: Software mouse cursor hide/show, save-under sync & input polling
 * Original STRONG.EXE overlay 8 (seg[37], 1,102 bytes, 9 functions).
 */
#include <dos.h>
#include <mem.h>
#include <stdio.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Hide mouse cursor if overlapping target VGA rectangle */
void far ovr08_hide_cursor(RectSeg far *rect)
{
    int cx, cy;

    if (g_mouse_active == 0) {
        return;
    }
    if (rect->seg != VGA_SEG) {
        return;
    }

    g_cursor_busy = 1;
    if (rect->x1 <= g_mouse_x + g_cursor_w[g_cursor_shape] - g_cursor_hot_x[g_cursor_shape] &&
        rect->y1 <= g_mouse_y + g_cursor_h[g_cursor_shape] - g_cursor_hot_y[g_cursor_shape] &&
        g_mouse_x - g_cursor_hot_x[g_cursor_shape] <= rect->x2 &&
        g_mouse_y - g_cursor_hot_y[g_cursor_shape] <= rect->y2) {
        g_cursor_dirty = 0;
        if (g_cursor_drawn != 0) {
            cx = g_mouse_x - g_cursor_hot_x[g_cursor_shape];
            cy = g_mouse_y - g_cursor_hot_y[g_cursor_shape];
            if (cx < 0) cx = 0;
            if (cy < 0) cy = 0;
            mouse_draw_cursor(VGA_SEG, g_cursor_save_buf, cx, cy);
            g_cursor_drawn = 0;
        }
    }
}

/* 0x00fe: Patch overlapping region of an offscreen blit into mouse save-under */
void far ovr08_update_save_under(word cx, word cy, RectSeg far *rect)
{
    int  x1, y1, x2, y2;
    word copy_w, copy_h, row;
    word src_off, dst_off;

    x1 = (rect->x1 < (int)cx) ? (int)cx : rect->x1;
    y1 = (rect->y1 < (int)cy) ? (int)cy : rect->y1;
    x2 = (rect->x2 > (int)(cx + 16U)) ? (int)(cx + 16U) : rect->x2;
    y2 = (rect->y2 > (int)(cy + 16U)) ? (int)(cy + 16U) : rect->y2;

    if (x1 <= x2 && y1 <= y2) {
        src_off = (word)(y1 * 320 + x1);
        dst_off = (word)((y1 - (int)cy) * 17 + (x1 - (int)cx));
        copy_w  = (word)((x2 - x1) + 1);
        copy_h  = (word)((y2 - y1) + 1);
        if (copy_w > 17U) copy_w = 17U;
        if (copy_h > 17U) copy_h = 17U;

        for (row = 0; row < copy_h; row++) {
            memcpy(g_cursor_save_buf + dst_off, MK_FP(rect->seg, src_off), copy_w);
            src_off += 320;
            dst_off += 17;
        }
    }
}

/* 0x0225: Release cursor busy lock and resync hardware mouse position */
void far ovr08_flush_cursor(void)
{
    if (g_cursor_busy != 0) {
        ovr00_mouse_set_pos(g_mouse_x << 1, g_mouse_y);
        g_cursor_busy = 0;
    }
}

/* 0x0256: Restore cursor on VGA, or composite cursor into offscreen rect */
void far ovr08_show_cursor(RectSeg far *rect)
{
    int cx, cy;

    if (g_mouse_active == 0) {
        return;
    }

    if (rect->seg == VGA_SEG) {
        ovr08_flush_cursor();
        if (g_cursor_drawn == 0) {
            mouse_isr_update(g_mouse_x << 1, g_mouse_y, 0);
        }
    } else {
        g_cursor_busy = 1;
        cx = g_mouse_x - g_cursor_hot_x[g_cursor_shape];
        cy = g_mouse_y - g_cursor_hot_y[g_cursor_shape];
        if (cx < 0) cx = 0;
        if (cy < 0) cy = 0;
        if (rect->x1 <= cx + 16 && rect->y1 <= cy + 16 &&
            cx <= rect->x2 && cy <= rect->y2 &&
            g_cursor_drawn != 0) {
            ovr08_update_save_under((word)cx, (word)cy, rect);
            mouse_draw_cursor(rect->seg, g_cursor_sprites[g_cursor_shape], cx, cy);
        }
    }
}

/* 0x034a: Initialize mouse driver and ISR */
void far ovr08_init_mouse(void)
{
    printf("\r");
    if (g_mouse_active != 0) {
        if ((char)mouse_init() != 0) {
            fatal_error(0x84);
        }
        g_mouse_x = 0;
        g_mouse_y = 0;
    }
}

/* 0x0388: Poll audio + mouse button state and coordinates (with latched click) */
byte far ovr08_poll_mouse(int far *out_x, int far *out_y)
{
    byte btn;

    ovr11_poll_sound();
    if (g_mouse_active == 0) {
        return 0;
    }

    btn = (byte)ovr08_read_mouse_buttons();
    if (g_mouse_clicked == 0) {
        *out_x = g_mouse_x;
        *out_y = g_mouse_y;
    } else {
        *out_x = g_click_x;
        *out_y = g_click_y;
        btn |= 1;
        g_mouse_clicked = 0;
    }
    return btn;
}

/* 0x0401: Clear latched right/middle button flags and poll driver */
void far ovr08_clear_mouse_buttons(void)
{
    g_wait_aborted    = 0;
    g_mouse_mbtn_flag = 0;
    ovr00_mouse_status();
}

/* 0x0415: Read mouse buttons, latching right/middle flags and returning left bit */
word far ovr08_read_mouse_buttons(void)
{
    word status = ovr00_mouse_status();

    if (status & 2) {
        g_wait_aborted = 1;
    }
    if (status & 4) {
        g_mouse_mbtn_flag = 1;
    }
    return status & 1;
}

/* 0x043e: Mark cursor as not currently drawn on screen */
void far ovr08_reset_cursor_drawn(void)
{
    g_cursor_drawn = 0;
}
