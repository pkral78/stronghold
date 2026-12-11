#include <string.h>
#include <dos.h>
#include "globals.h"

byte far mouse_in_terrain_bounds(int x, int y)
{
    if (g_terrain_y[x - 12] > (word)(y + 7) &&
        g_terrain_y[x - 12] <= (word)(y + 57) &&
        x >= 9 && x <= 200) {
        return 1;
    }
    return 0;
}

int far mouse_hit_entity(int x, int y)
{
    register int i;
    int x_min;
    int x_max;
    int y_min;
    int y_max;
    SpriteDesc far *spr;
    SpriteDesc far * far *frames;

    for (i = 0; i < (int)g_entity_count; i++) {
        frames = g_entities[i].frames;
        spr = frames[g_entities[i].frame_idx];
        x_min = g_entities[i].screen_x - spr->half_width - 12;
        x_max = g_entities[i].screen_x + spr->half_width - 12;
        y_max = g_entities[i].screen_y - 7;
        y_min = g_entities[i].screen_y - spr->height - 7;
        if (x >= x_min && x <= x_max && y >= y_min && y <= y_max) {
            return i;
        }
    }
    return -1;
}

byte far mouse_select_cursor(void)
{
    int hit;

    if (!g_cursor_enabled) {
        return 0;
    }
    if (g_mouse_view_x >= 12 && g_mouse_view_x <= 222 &&
        g_mouse_view_y >= 7 && g_mouse_view_y <= 150) {
        if (g_map_overlay_mode) {
            return 3;
        }
        hit = mouse_hit_entity(g_mouse_view_x - 12, g_mouse_view_y - 7);
        if (hit != -1) {
            return 2;
        }
        if (mouse_in_terrain_bounds(g_mouse_view_x - 12, g_mouse_view_y - 7)) {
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

void far mouse_save_under(word vga_seg, int x, int y)
{
    word w;
    word h;
    word row;
    byte far *vga;
    register word src_off;
    register word dst_off;

    vga = (byte far *)MK_FP(vga_seg, x + y * 320);
    src_off = 0;
    dst_off = 0;
    w = 319 - x + 1;
    h = 199 - y + 1;
    if (w > 17) {
        w = 17;
    }
    if (h > 17) {
        h = 17;
    }
    for (row = 0; row < h; row++) {
        memcpy(g_cursor_save_buf + dst_off, vga + src_off, w);
        src_off += 320;
        dst_off += 17;
    }
}

void far mouse_draw_cursor(word vga_seg, byte far *sprite, int x, int y)
{
    word w;
    word h;
    word row;
    byte far *vga;
    register word dst_off;
    register word src_off;

    vga = (byte far *)MK_FP(vga_seg, x + y * 320);
    dst_off = 0;
    src_off = 0;
    w = 319 - x + 1;
    h = 199 - y + 1;
    if (w > 17) {
        w = 17;
    }
    if (h > 17) {
        h = 17;
    }
    for (row = 0; row < h; row++) {
        blit_transparent_row(vga + dst_off, sprite + src_off, w);
        dst_off += 320;
        src_off += 17;
    }
}

void far mouse_isr_update(int raw_x, int raw_y, byte buttons)
{
    byte new_shape;
    int old_x;
    int old_y;
    register int dx;
    register int dy;

    if (buttons & 2) {
        g_click_x = g_mouse_x;
        g_click_y = g_mouse_y;
        g_mouse_clicked = 1;
    } else if (g_cursor_busy == 0) {
        g_cursor_busy = 1;
        old_x = g_mouse_x;
        old_y = g_mouse_y;
        g_mouse_x = raw_x >> 1;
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
                dx = old_x - g_cursor_hot_x[g_cursor_shape];
                dy = old_y - g_cursor_hot_y[g_cursor_shape];
                if (dx < 0) {
                    dx = 0;
                }
                if (dy < 0) {
                    dy = 0;
                }
                mouse_draw_cursor(0xA000U, g_cursor_save_buf, dx, dy);
            }
            g_cursor_shape = new_shape;
            dx = g_mouse_x - g_cursor_hot_x[g_cursor_shape];
            dy = g_mouse_y - g_cursor_hot_y[g_cursor_shape];
            if (dx < 0) {
                dx = 0;
            }
            if (dy < 0) {
                dy = 0;
            }
            mouse_save_under(0xA000U, dx, dy);
            mouse_draw_cursor(0xA000U, g_cursor_sprites[g_cursor_shape], dx, dy);
            g_cursor_drawn = 1;
            g_cursor_busy = 0;
        }
    }
}
