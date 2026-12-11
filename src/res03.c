#include <string.h>
#include "strong.h"
#include "globals.h"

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
    SpriteDesc spr;

    for (i = 0; i < (i16)g_entity_count; i++) {
        if (g_entities[i].anim_tbl == NULL ||
            g_entities[i].anim_tbl->specs[g_entities[i].frame_idx] == NULL) {
            continue;
        }
        memcpy(&spr, g_entities[i].anim_tbl->specs[g_entities[i].frame_idx], sizeof(spr));
        x_min = (i16)(g_entities[i].screen_x - spr.half_width - 12);
        x_max = (i16)(g_entities[i].screen_x + spr.half_width - 12);
        y_max = (i16)(g_entities[i].screen_y - 7);
        y_min = (i16)(g_entities[i].screen_y - spr.height - 7);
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
        blit_transparent_row(vga + dst_off, sprite + src_off, w);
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
