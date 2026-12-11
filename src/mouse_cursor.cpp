/*
 * mouse_cursor.c: Software mouse cursor compositing, hit testing, save-under sync & input polling.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* 0x0000: Hide mouse cursor if overlapping target VGA rectangle */
void cursor_hide(RectBuf *rect)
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
void cursor_update_save_under(u16 cx, u16 cy, RectBuf *rect)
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
void cursor_flush(void)
{
    if (g_cursor_busy != 0) {
        plat_mouse_set_pos(g_mouse_x, g_mouse_y);
        g_cursor_busy = 0;
    }
}

/* 0x0256: Restore cursor on VGA, or composite cursor into offscreen rect */
void cursor_show(RectBuf *rect)
{
    i16 cx, cy;

    if (g_mouse_active == 0) {
        return;
    }

    if (rect->fb == g_screen_fb) {
        cursor_flush();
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
            cursor_update_save_under((u16)cx, (u16)cy, rect);
            mouse_draw_cursor(rect->fb, g_cursor_sprites[g_cursor_shape], cx, cy);
        }
    }
}

/* 0x034a: Initialize mouse driver */
void cursor_init(void)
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
u8 cursor_poll(i16 *out_x, i16 *out_y)
{
    u8 btn;

    audio_poll();
    if (g_mouse_active == 0) {
        plat_video_present();
        return 0;
    }

    btn = (u8)mouse_read_buttons();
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
void mouse_clear_buttons(void)
{
    i16 mx, my;

    g_wait_aborted    = 0;
    g_mouse_mbtn_flag = 0;
    (void)plat_mouse_poll(&mx, &my);
}

/* 0x0415: Read mouse buttons, update cursor synchronously, return left bit */
u16 mouse_read_buttons(void)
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
void cursor_reset_drawn(void)
{
    g_cursor_drawn = 0;
}

/* --- Cursor hit testing, save-under capture & software cursor ISR update --- */

u8 mouse_in_terrain_bounds(i16 x, i16 y)
{
    if (x >= 12 && x <= 200 &&
        g_terrain_y[x - 12] > (u16)(y + 7) &&
        g_terrain_y[x - 12] <= (u16)(y + 57)) {
        return 1;
    }
    return 0;
}

i16 mouse_hit_entity(i16 x, i16 y)
{
    i16 i;
    i16 x_min;
    i16 x_max;
    i16 y_min;
    i16 y_max;
    AnimSpec *spr;

    for (i = 0; i < (i16)g_entity_count; i++) {
        if (g_entities[i].anim_tbl == NULL ||
            g_entities[i].anim_tbl->specs[g_entities[i].frame_idx] == NULL) {
            continue;
        }
        spr = g_entities[i].anim_tbl->specs[g_entities[i].frame_idx];
        x_min = (i16)(g_entities[i].screen_x - spr->half_width - 12);
        x_max = (i16)(g_entities[i].screen_x + spr->half_width - 12);
        y_max = (i16)(g_entities[i].screen_y - 7);
        y_min = (i16)(g_entities[i].screen_y - spr->anchor_y - 7);
        if (x >= x_min && x <= x_max && y >= y_min && y <= y_max) {
            return i;
        }
    }
    return -1;
}

u8 mouse_select_cursor(void)
{
    i16 hit;

    if (!g_cursor_enabled) {
        return 0;
    }
    if (g_mouse_view_x >= 12 && g_mouse_view_x <= 222 &&
        g_mouse_view_y >= 7 && g_mouse_view_y <= 150) {
        if (g_map_overlay_mode) {
            return 3;
        }
        hit = mouse_hit_entity((i16)(g_mouse_view_x - 12), (i16)(g_mouse_view_y - 7));
        if (hit != -1) {
            return 2;
        }
        if (mouse_in_terrain_bounds((i16)(g_mouse_view_x - 12), (i16)(g_mouse_view_y - 7))) {
            return 1;
        }
        return 3;
    }
    if (g_mouse_view_x >= 239 && g_mouse_view_x <= 308 &&
        g_mouse_view_y >= 7 && g_mouse_view_y <= 54) {
        return 3;
    }
    return 0;
}

void mouse_save_under(u8 *fb, i16 x, i16 y)
{
    u16 w;
    u16 h;
    u16 row;
    u8 *vga;
    u32 src_off;
    u32 dst_off;

    if (fb == NULL || x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) {
        return;
    }
    vga = fb + (i32)y * SCREEN_W + (i32)x;
    src_off = 0;
    dst_off = 0;
    w = (u16)(SCREEN_W - x);
    h = (u16)(SCREEN_H - y);
    if (w > CURSOR_SIZE) {
        w = CURSOR_SIZE;
    }
    if (h > CURSOR_SIZE) {
        h = CURSOR_SIZE;
    }
    for (row = 0; row < h; row++) {
        memcpy(g_cursor_save_buf + dst_off, vga + src_off, w);
        src_off += SCREEN_W;
        dst_off += CURSOR_SIZE;
    }
}

void mouse_draw_cursor(u8 *fb, u8 *sprite, i16 x, i16 y)
{
    u16 w;
    u16 h;
    u16 row;
    u8 *vga;
    u32 dst_off;
    u32 src_off;

    if (fb == NULL || sprite == NULL || x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) {
        return;
    }
    vga = fb + (i32)y * SCREEN_W + (i32)x;
    dst_off = 0;
    src_off = 0;
    w = (u16)(SCREEN_W - x);
    h = (u16)(SCREEN_H - y);
    if (w > CURSOR_SIZE) {
        w = CURSOR_SIZE;
    }
    if (h > CURSOR_SIZE) {
        h = CURSOR_SIZE;
    }
    for (row = 0; row < h; row++) {
        gfx_blit_transparent_row(vga + dst_off, sprite + src_off, w);
        dst_off += SCREEN_W;
        src_off += CURSOR_SIZE;
    }
}

void mouse_isr_update(i16 raw_x, i16 raw_y, u8 buttons)
{
    u8 new_shape;
    i16 old_x;
    i16 old_y;
    i16 dx;
    i16 dy;

    if (buttons & 2U) {
        g_click_x = g_mouse_x;
        g_click_y = g_mouse_y;
        g_mouse_clicked = 1;
    } else if (g_cursor_busy == 0) {
        g_cursor_busy = 1;
        old_x = g_mouse_x;
        old_y = g_mouse_y;
        g_mouse_x = (i16)(raw_x >> 1);
        g_mouse_y = raw_y;
        if (g_mouse_x < 0) {
            g_mouse_x = 0;
        }
        if (g_mouse_x > 319) {
            g_mouse_x = 319;
        }
        if (g_mouse_y < 0) {
            g_mouse_y = 0;
        }
        if (g_mouse_y > 199) {
            g_mouse_y = 199;
        }
        new_shape = mouse_select_cursor();
        if (g_cursor_drawn && g_mouse_x == old_x && g_mouse_y == old_y &&
            new_shape == g_cursor_shape) {
            g_cursor_busy = 0;
        } else {
            g_cursor_dirty = 1;
            if (g_cursor_drawn) {
                dx = (i16)(old_x - g_cursor_hot_x[g_cursor_shape]);
                dy = (i16)(old_y - g_cursor_hot_y[g_cursor_shape]);
                if (dx < 0) {
                    dx = 0;
                }
                if (dy < 0) {
                    dy = 0;
                }
                mouse_draw_cursor(g_screen_fb, g_cursor_save_buf, dx, dy);
            }
            g_cursor_shape = new_shape;
            dx = (i16)(g_mouse_x - g_cursor_hot_x[g_cursor_shape]);
            dy = (i16)(g_mouse_y - g_cursor_hot_y[g_cursor_shape]);
            if (dx < 0) {
                dx = 0;
            }
            if (dy < 0) {
                dy = 0;
            }
            mouse_save_under(g_screen_fb, dx, dy);
            mouse_draw_cursor(g_screen_fb, g_cursor_sprites[g_cursor_shape], dx, dy);
            g_cursor_drawn = 1;
            g_cursor_busy = 0;
        }
    }
}

} // namespace stronghold
