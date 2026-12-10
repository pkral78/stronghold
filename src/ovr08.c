/*
 * OVR_08: Software mouse cursor hide/show, save-under sync & input polling
 * Original STRONG.EXE overlay 8 (seg[37], 1,102 bytes, 9 functions).
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

/* 0x0000: Hide mouse cursor if overlapping target VGA rectangle */
void ovr08_hide_cursor(RectBuf *rect)
{
    i16 cx, cy;

    if (g_mouse_active == 0) {
        return;
    }
    if (rect->fb != g_screen_fb) {
        return;
    }

    g_cursor_busy = 1;
    if (rect->x1 <= g_mouse_x + g_cursor_w[g_cursor_shape] - g_cursor_hot_x[g_cursor_shape] &&
        rect->y1 <= g_mouse_y + g_cursor_h[g_cursor_shape] - g_cursor_hot_y[g_cursor_shape] &&
        g_mouse_x - g_cursor_hot_x[g_cursor_shape] <= rect->x2 &&
        g_mouse_y - g_cursor_hot_y[g_cursor_shape] <= rect->y2) {
        g_cursor_dirty = 0;
        if (g_cursor_drawn != 0) {
            cx = (i16)(g_mouse_x - g_cursor_hot_x[g_cursor_shape]);
            cy = (i16)(g_mouse_y - g_cursor_hot_y[g_cursor_shape]);
            if (cx < 0) cx = 0;
            if (cy < 0) cy = 0;
            mouse_draw_cursor(g_screen_fb, g_cursor_save_buf, cx, cy);
            g_cursor_drawn = 0;
        }
    }
}

/* 0x00fe: Patch overlapping region of an offscreen blit into mouse save-under */
void ovr08_update_save_under(u16 cx, u16 cy, RectBuf *rect)
{
    i16 x1, y1, x2, y2;
    u16 copy_w, copy_h, row;
    u32 src_off, dst_off;

    x1 = (rect->x1 < (i16)cx) ? (i16)cx : rect->x1;
    y1 = (rect->y1 < (i16)cy) ? (i16)cy : rect->y1;
    x2 = (rect->x2 > (i16)(cx + 16U)) ? (i16)(cx + 16U) : rect->x2;
    y2 = (rect->y2 > (i16)(cy + 16U)) ? (i16)(cy + 16U) : rect->y2;

    if (x1 <= x2 && y1 <= y2) {
        src_off = (u32)((i32)y1 * SCREEN_W + (i32)x1);
        dst_off = (u32)((i32)(y1 - (i16)cy) * CURSOR_SIZE + (i32)(x1 - (i16)cx));
        copy_w  = (u16)((x2 - x1) + 1);
        copy_h  = (u16)((y2 - y1) + 1);
        if (copy_w > CURSOR_SIZE) copy_w = CURSOR_SIZE;
        if (copy_h > CURSOR_SIZE) copy_h = CURSOR_SIZE;

        for (row = 0; row < copy_h; row++) {
            memcpy(g_cursor_save_buf + dst_off, rect->fb + src_off, copy_w);
            src_off += SCREEN_W;
            dst_off += CURSOR_SIZE;
        }
    }
}

/* 0x0225: Release cursor busy lock and resync hardware mouse position */
void ovr08_flush_cursor(void)
{
    if (g_cursor_busy != 0) {
        plat_mouse_set_pos(g_mouse_x, g_mouse_y);
        g_cursor_busy = 0;
    }
}

/* 0x0256: Restore cursor on VGA, or composite cursor into offscreen rect */
void ovr08_show_cursor(RectBuf *rect)
{
    i16 cx, cy;

    if (g_mouse_active == 0) {
        return;
    }

    if (rect->fb == g_screen_fb) {
        ovr08_flush_cursor();
        if (g_cursor_drawn == 0) {
            mouse_isr_update((i16)(g_mouse_x << 1), g_mouse_y, 0);
        }
        plat_video_present();
    } else {
        g_cursor_busy = 1;
        cx = (i16)(g_mouse_x - g_cursor_hot_x[g_cursor_shape]);
        cy = (i16)(g_mouse_y - g_cursor_hot_y[g_cursor_shape]);
        if (cx < 0) cx = 0;
        if (cy < 0) cy = 0;
        if (rect->x1 <= cx + 16 && rect->y1 <= cy + 16 &&
            cx <= rect->x2 && cy <= rect->y2 &&
            g_cursor_drawn != 0) {
            ovr08_update_save_under((u16)cx, (u16)cy, rect);
            mouse_draw_cursor(rect->fb, g_cursor_sprites[g_cursor_shape], cx, cy);
        }
    }
}

/* 0x034a: Initialize mouse driver */
void ovr08_init_mouse(void)
{
    printf("\r");
    if (g_mouse_active != 0) {
        if (!plat_mouse_init()) {
            fatal_error(0x84);
        }
        g_mouse_x = 0;
        g_mouse_y = 0;
    }
}

/* 0x0388: Poll audio + mouse button state and coordinates synchronously */
u8 ovr08_poll_mouse(i16 *out_x, i16 *out_y)
{
    u8 btn;

    ovr11_poll_sound();
    if (g_mouse_active == 0) {
        plat_video_present();
        return 0;
    }

    btn = (u8)ovr08_read_mouse_buttons();
    if (g_mouse_clicked == 0) {
        *out_x = g_mouse_x;
        *out_y = g_mouse_y;
    } else {
        *out_x = g_click_x;
        *out_y = g_click_y;
        btn |= 1;
        g_mouse_clicked = 0;
    }
    plat_video_present();
    return btn;
}

/* 0x0401: Clear latched right/middle button flags and poll driver */
void ovr08_clear_mouse_buttons(void)
{
    i16 mx, my;

    g_wait_aborted    = 0;
    g_mouse_mbtn_flag = 0;
    (void)plat_mouse_poll(&mx, &my);
}

/* 0x0415: Read mouse buttons, update cursor synchronously, return left bit */
u16 ovr08_read_mouse_buttons(void)
{
    i16 mx = 0, my = 0;
    u16 status = plat_mouse_poll(&mx, &my);

    if (g_mouse_active != 0) {
        mouse_isr_update((i16)(mx << 1), my, 0);
    }
    if (status & 2U) {
        g_wait_aborted = 1;
    }
    if (status & 4U) {
        g_mouse_mbtn_flag = 1;
    }
    return (u16)(status & 1U);
}

/* 0x043e: Mark cursor as not currently drawn on screen */
void ovr08_reset_cursor_drawn(void)
{
    g_cursor_drawn = 0;
}
