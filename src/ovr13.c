/*
 * OVR_13: 2D overview/minimap renderer, palette cycling & map click handlers
 * Original segment: 3cb9:0000..1d33 (7,476 bytes, 20 functions)
 */
#include <dos.h>
#include "strong.h"
#include "globals.h"

#define MAP_W        148
#define MAP_H         60
#define UNIT_STRIDE   55

#define REG_PTR(i)   ((byte far *)g_temp_allocs[(i)])
#define UNIT_PTR(i)  ((byte far *)g_units + (word)(i) * UNIT_STRIDE)

/* -------------------------------------------------------------------------
 * ovr13_step_sun_anim @ 3cb9:0000 (thunk 05)
 * Advances the 6-frame sun/clock animation on the bottom bar.
 * ------------------------------------------------------------------------- */
void far ovr13_step_sun_anim(void)
{
    if (g_in_menu == 0) {
        g_sun_anim_tick = *g_bios_ticks;
        if (g_sun_anim_frame > 5) {
            g_sun_anim_frame = 0;
        }
        ovr06_blit_rle(g_ui_sprites_901b[g_sun_anim_frame], 0xDB93U, VGA_SEG);
        g_sun_anim_frame++;
    }
}

/* -------------------------------------------------------------------------
 * ovr13_tick_fx @ 3cb9:005b (thunk 09)
 * Cycles alert palette entries (0xEF, 0xEE, 0xEB) and animates the sun icon.
 * ------------------------------------------------------------------------- */
void far ovr13_tick_fx(void)
{
    byte pal_ef[2][3] = { { 0x3F, 0x00, 0x00 }, { 0x3F, 0x3F, 0x3F } };
    byte pal_ee[2][3] = { { 0x20, 0x20, 0x20 }, { 0x3F, 0x3F, 0x3F } };
    byte pal_eb[2][3] = { { 0x3F, 0x28, 0x00 }, { 0x3F, 0x30, 0x00 } };
    RectSeg sun_rect  = { 0x00D3, 0x00AF, 0x00DF, 0x00B2, VGA_SEG };

    if (ovr14_elapsed_ticks(g_pal_cycle_tick) >= 9UL) {
        g_pal_cycle_tick = *g_bios_ticks;
        g_pal_cycle_toggle = (byte)(!g_pal_cycle_toggle);
        ovr00_fn_01bf(pal_ef[g_pal_cycle_toggle], 0xEF, 1);
        ovr00_fn_01bf(pal_ee[g_pal_cycle_toggle], 0xEE, 1);
        ovr00_fn_01bf(pal_eb[g_pal_cycle_toggle], 0xEB, 1);
    }

    if (g_fx_suppress_845 == 0 && g_paused == 0 && g_bar_state_9016 == 1 &&
        ovr14_elapsed_ticks(g_sun_anim_tick) >= 4UL) {
        ovr08_hide_cursor(&sun_rect);
        ovr13_step_sun_anim();
        ovr08_show_cursor(&sun_rect);
    }
}

/* -------------------------------------------------------------------------
 * ovr13_get_pixel @ 3cb9:0186 (thunk 10)
 * ------------------------------------------------------------------------- */
byte far ovr13_get_pixel(int x, int y, RectSeg far *rect)
{
    return *((byte far *)MK_FP(rect->seg, (word)(y * 320 + x)));
}

/* -------------------------------------------------------------------------
 * ovr13_get_2d_elev @ 3cb9:01a4 (thunk 11)
 * ------------------------------------------------------------------------- */
int far ovr13_get_2d_elev(int dx, int dy)
{
    int mx = g_view_2d_x + dx;
    int my = g_view_2d_y + dy;

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return (int)g_map_elev[my * MAP_W + mx];
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr13_get_2d_flags @ 3cb9:01fb (thunk 12)
 * ------------------------------------------------------------------------- */
word far ovr13_get_2d_flags(int dx, int dy)
{
    int mx = g_view_2d_x + dx;
    int my = g_view_2d_y + dy;

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return g_map_flags[my * MAP_W + mx];
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr13_draw_minimap_units_filt @ 3cb9:0255 (thunk 13)
 * Note: original binary omitted initializing unit_type before the visibility
 * check (copy-paste quirk from ovr13_draw_minimap_units); initialized here
 * to avoid undefined stack reads.
 * ------------------------------------------------------------------------- */
void far ovr13_draw_minimap_units_filt(void)
{
    word i;
    int ux, uy;
    int sx, sy;
    int unit_type;
    byte col;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = *(int far *)(u + 0x00);
        uy = *(int far *)(u + 0x02) + 1;
        unit_type = (int)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             g_debug_flag != 0 ||
             (g_map_flags[(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ovr13_unit_matches_filter((int)i) != 0 &&
            ux >= g_mini_2d_x && ux <= g_mini_2d_x + 34 &&
            uy >= g_mini_2d_y && uy <= g_mini_2d_y + 15) {
            sy = (uy - g_mini_2d_y) * 3 + 7;
            sx = (ux - g_mini_2d_x) * 2 + 0xEF;
            col = ovr13_get_pixel(sx, sy, &g_mini_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((*(word far *)(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_mini_rect);
            ovr00_hline_clip(sx + 1, sx + 1, sy, 0xEC, &g_mini_rect);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr13_draw_minimap_units @ 3cb9:0472 (thunk 14)
 * ------------------------------------------------------------------------- */
void far ovr13_draw_minimap_units(void)
{
    word i;
    int ux, uy;
    int sx, sy;
    int unit_type;
    byte col;
    byte far *u;

    if (g_unit_filter_mode != -1) {
        ovr13_draw_minimap_units_filt();
        return;
    }

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = *(int far *)(u + 0x00);
        uy = *(int far *)(u + 0x02) + 1;
        unit_type = (int)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             (g_map_flags[(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= g_mini_2d_x && ux <= g_mini_2d_x + 34 &&
            uy >= g_mini_2d_y && uy <= g_mini_2d_y + 15) {
            sy = (uy - g_mini_2d_y) * 3 + 7;
            sx = (ux - g_mini_2d_x) * 2 + 0xEF;
            col = ovr13_get_pixel(sx, sy, &g_mini_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((*(word far *)(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_mini_rect);
            ovr00_hline_clip(sx + 1, sx + 1, sy, 0xEC, &g_mini_rect);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr13_draw_minimap_castles @ 3cb9:06a2 (thunk 15)
 * ------------------------------------------------------------------------- */
void far ovr13_draw_minimap_castles(void)
{
    byte player_reg;
    byte i;
    int cx, cy;
    int sx, sy;
    byte far *reg;

    player_reg = ovr21_find_player_region();
    for (i = 0; i < g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] != 0) {
            cx = *(int far *)(reg + 0x39);
            cy = *(int far *)(reg + 0x3B);
            if ((reg[0x3F] == 0 || g_debug_flag != 0 ||
                 (g_map_flags[cy * MAP_W + cx] & 8U) != 0) &&
                cx >= g_mini_2d_x && cx <= g_mini_2d_x + 34 &&
                cy + 1 >= g_mini_2d_y && cy <= g_mini_2d_y + 15) {
                sy = (cy - g_mini_2d_y) * 3;
                sx = (cx - g_mini_2d_x) * 2;
                if (player_reg == i) {
                    ovr00_hline_clip(sx + 0xEB, sx + 0xF2, sy + 9,  0x75, &g_mini_rect);
                    ovr00_hline_clip(sx + 0xEB, sx + 0xF2, sy + 10, 0x75, &g_mini_rect);
                    ovr00_hline_clip(sx + 0xEB, sx + 0xF2, sy + 11, 0x75, &g_mini_rect);
                } else {
                    ovr00_hline_clip(sx + 0xED, sx + 0xF0, sy + 9,  0x75, &g_mini_rect);
                    ovr00_hline_clip(sx + 0xED, sx + 0xF0, sy + 10, 0x75, &g_mini_rect);
                    ovr00_hline_clip(sx + 0xED, sx + 0xF0, sy + 11, 0x75, &g_mini_rect);
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr13_draw_2d_wall @ 3cb9:0883 (thunk 16)
 * ------------------------------------------------------------------------- */
void far ovr13_draw_2d_wall(int x, int y, byte f_above, byte f_here, word seg)
{
    byte far *p = (byte far *)MK_FP(seg, (word)(y * 320 + x));

    if ((f_above & 1) != 0) {
        p[320] = 0xFD;
        p[321] = 0xFD;
    }
    if ((f_above & 2) != 0) {
        p[0]   = 0xFD;
        p[320] = 0xFD;
    }
    if ((f_here & 2) != 0) {
        p[640] = 0xFD;
        if ((f_here & 1) != 0) {
            p[641] = 0xFD;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr13_draw_minimap_2d @ 3cb9:08ee (thunk 01)
 * ------------------------------------------------------------------------- */
void far ovr13_draw_minimap_2d(void)
{
    word dst_seg;
    int row, col;
    int px, py;
    signed char far *elev_bot;
    signed char far *elev_top;
    word far *fl_cur;
    word far *fl_above;
    int e_bl, e_br, e_tl, e_tr;
    word f_cur, f_above;
    byte c1, c2;
    int bx, by;

    dst_seg = g_mini_rect.seg;

    g_mini_2d_x = g_map_seed_y - 17;
    g_mini_2d_y = g_map_seed_x - 8;
    if (g_mini_2d_x < 0) {
        g_mini_2d_x = 0;
    }
    if (g_mini_2d_y < 0) {
        g_mini_2d_y = 0;
    }
    if (g_mini_2d_x + 34 > 146) {
        g_mini_2d_x = 112;
    }
    if (g_mini_2d_y + 15 > 58) {
        g_mini_2d_y = 43;
    }

    py = 7;
    for (row = 0; row < 16; row++) {
        int my = g_mini_2d_y + row;
        px = 0xEF;
        elev_top = g_map_elev + my * MAP_W + g_mini_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = g_map_flags + my * MAP_W + g_mini_2d_x;
        fl_above = (my > 0) ? (fl_cur - MAP_W) : fl_cur;

        e_br = *elev_bot++;
        e_tr = *elev_top++;

        for (col = 0; col < 35; col++) {
            e_bl = e_br;
            e_tl = e_tr;
            e_br = *elev_bot++;
            e_tr = *elev_top++;
            f_cur   = *fl_cur++;
            f_above = *fl_above++;

            if ((f_cur & 4U) != 0) {
                c2 = ovr10_shade_tri((byte)e_bl, (byte)e_br, (byte)e_tr, (byte)f_cur, 2);
                c1 = ovr10_shade_tri((byte)e_tl, (byte)e_tr, (byte)e_bl, (byte)f_cur, 1);
                ovr00_fn_0652(px, (byte)py, c1, c2, dst_seg);
            } else {
                c2 = ovr10_shade_tri((byte)e_bl, (byte)e_br, (byte)e_tl, (byte)f_cur, 1);
                c1 = ovr10_shade_tri((byte)e_tl, (byte)e_tr, (byte)e_br, (byte)f_cur, 2);
                ovr00_fn_0687(px, (byte)py, c1, c2, dst_seg);
            }

            if (((f_cur | f_above) & 0xC000U) != 0) {
                ovr13_draw_2d_wall(px, py, (byte)(f_above >> 14), (byte)(f_cur >> 14), dst_seg);
            }
            px += 2;
        }
        py += 3;
    }

    ovr13_draw_minimap_castles();

    bx = (g_map_seed_y - g_mini_2d_x) * 2 + 0xEA;
    by = (g_map_seed_x - g_mini_2d_y) * 3 + 8;
    ovr00_hline_clip(bx, bx + 9, by,     0xE0, &g_mini_rect);
    ovr00_hline_clip(bx, bx + 9, by + 4, 0xE0, &g_mini_rect);
    ovr07_fill_rect(bx,     by, bx,     by + 4, 0xE0, &g_mini_rect);
    ovr07_fill_rect(bx + 9, by, bx + 9, by + 4, 0xE0, &g_mini_rect);

    ovr13_draw_minimap_units();
}

/* -------------------------------------------------------------------------
 * ovr13_draw_overview_tile @ 3cb9:0c22 (thunk 17)
 * Draws a single 2x3 clipped terrain tile on the 2D overview map.
 * ------------------------------------------------------------------------- */
void far ovr13_draw_overview_tile(int dx, int dy)
{
    int px = dx * 2 + 12;
    int py = dy * 3 + 7;
    int e_bl = ovr13_get_2d_elev(dx, dy + 1);
    int e_tl = ovr13_get_2d_elev(dx, dy);
    int e_br = ovr13_get_2d_elev(dx + 1, dy + 1);
    int e_tr = ovr13_get_2d_elev(dx + 1, dy);
    word fl  = ovr13_get_2d_flags(dx, dy);
    byte c;

    if ((fl & 4U) != 0) {
        c = ovr10_shade_tri((byte)e_tl, (byte)e_tr, (byte)e_bl, (byte)fl, 1);
        ovr00_hline_clip(px, px + 1, py,     c, &g_view_rect);
        ovr00_hline_clip(px, px,     py + 1, c, &g_view_rect);

        c = ovr10_shade_tri((byte)e_bl, (byte)e_br, (byte)e_tr, (byte)fl, 2);
        ovr00_hline_clip(px + 1, px + 1, py + 1, c, &g_view_rect);
        ovr00_hline_clip(px,     px + 1, py + 2, c, &g_view_rect);
    } else {
        c = ovr10_shade_tri((byte)e_tl, (byte)e_tr, (byte)e_br, (byte)fl, 2);
        ovr00_hline_clip(px,     px + 1, py,     c, &g_view_rect);
        ovr00_hline_clip(px + 1, px + 1, py + 1, c, &g_view_rect);

        c = ovr10_shade_tri((byte)e_bl, (byte)e_br, (byte)e_tl, (byte)fl, 1);
        ovr00_hline_clip(px, px,     py + 1, c, &g_view_rect);
        ovr00_hline_clip(px, px + 1, py + 2, c, &g_view_rect);
    }
}

/* -------------------------------------------------------------------------
 * ovr13_draw_overview_units @ 3cb9:0e03 (thunk 18)
 * ------------------------------------------------------------------------- */
void far ovr13_draw_overview_units(void)
{
    word i;
    int ux, uy;
    int sx, sy;
    int unit_type;
    byte col;
    byte far *u;

    if (g_unit_filter_mode != -1) {
        ovr13_draw_overview_units_filt();
        return;
    }

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = *(int far *)(u + 0x00);
        uy = *(int far *)(u + 0x02) + 1;
        unit_type = (int)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             g_debug_flag != 0 ||
             (g_map_flags[(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= g_view_2d_x && ux <= g_view_2d_x + 105 &&
            uy >= g_view_2d_y && uy <= g_view_2d_y + 47) {
            sy = (uy - g_view_2d_y) * 3 + 7;
            sx = (ux - g_view_2d_x) * 2 + 12;
            col = ovr13_get_pixel(sx, sy, &g_view_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((*(word far *)(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_view_rect);
            ovr00_hline_clip(sx + 1, sx + 1, sy, 0xEC, &g_view_rect);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr13_unit_matches_filter @ 3cb9:1045 (thunk 06)
 * ------------------------------------------------------------------------- */
byte far ovr13_unit_matches_filter(int unit_idx)
{
    byte far *u = UNIT_PTR(unit_idx);

    if (g_unit_filter_mode != -2) {
        if (u[0x0F] < g_unit_lvl_min[(byte)g_unit_filter_mode] ||
            u[0x0F] > g_unit_lvl_max[(byte)g_unit_filter_mode]) {
            return 0;
        }
    }

    if (g_unit_filter_reg == -1) {
        return (byte)(g_unit_defs[u[0x0D]].stats[0] == 0);
    }
    return (byte)((signed char)u[0x1A] == g_unit_filter_reg);
}

/* -------------------------------------------------------------------------
 * ovr13_draw_overview_units_filt @ 3cb9:113d (thunk 08)
 * Note: same original uninitialized unit_type quirk as 0255; initialized here.
 * ------------------------------------------------------------------------- */
void far ovr13_draw_overview_units_filt(void)
{
    word i;
    int ux, uy;
    int sx, sy;
    int unit_type;
    byte col;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = *(int far *)(u + 0x00);
        uy = *(int far *)(u + 0x02) + 1;
        unit_type = (int)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             g_debug_flag != 0 ||
             (g_map_flags[(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ovr13_unit_matches_filter((int)i) != 0 &&
            ux >= g_view_2d_x && ux <= g_view_2d_x + 105 &&
            uy >= g_view_2d_y && uy <= g_view_2d_y + 47) {
            sy = (uy - g_view_2d_y) * 3 + 7;
            sx = (ux - g_view_2d_x) * 2 + 12;
            col = ovr13_get_pixel(sx, sy, &g_view_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((*(word far *)(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_view_rect);
            ovr00_hline_clip(sx + 1, sx + 1, sy, 0xEC, &g_view_rect);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr13_draw_overview_castles @ 3cb9:135d (thunk 19)
 * ------------------------------------------------------------------------- */
void far ovr13_draw_overview_castles(void)
{
    byte player_reg;
    byte i;
    int cx, cy;
    int sx, sy;
    byte far *reg;

    if (g_bldg_filter_type != -1) {
        return;
    }

    player_reg = ovr21_find_player_region();
    for (i = 0; i < g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] != 0) {
            cx = *(int far *)(reg + 0x39);
            cy = *(int far *)(reg + 0x3B);
            if ((reg[0x3F] == 0 || g_debug_flag != 0 ||
                 (g_map_flags[cy * MAP_W + cx] & 8U) != 0) &&
                cx >= g_view_2d_x && cx <= g_view_2d_x + 105 &&
                cy >= g_view_2d_y && cy <= g_view_2d_y + 47) {
                sy = (cy - g_view_2d_y) * 3;
                sx = (cx - g_view_2d_x) * 2;
                if (player_reg == i) {
                    ovr00_hline_clip(sx + 8,  sx + 15, sy + 9,  0x75, &g_view_rect);
                    ovr00_hline_clip(sx + 8,  sx + 15, sy + 10, 0x75, &g_view_rect);
                    ovr00_hline_clip(sx + 8,  sx + 15, sy + 11, 0x75, &g_view_rect);
                } else {
                    ovr00_hline_clip(sx + 10, sx + 13, sy + 9,  0x75, &g_view_rect);
                    ovr00_hline_clip(sx + 10, sx + 13, sy + 10, 0x75, &g_view_rect);
                    ovr00_hline_clip(sx + 10, sx + 13, sy + 11, 0x75, &g_view_rect);
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr13_draw_overview_map @ 3cb9:1558 (thunk 00)
 * Renders the full 2D overview map in the main viewport (105x48 tiles).
 * ------------------------------------------------------------------------- */
void far ovr13_draw_overview_map(void)
{
    word dst_seg;
    word saved_seg;
    int row, col;
    int px, py;
    signed char far *elev_bot;
    signed char far *elev_top;
    word far *fl_cur;
    word far *fl_above;
    int e_bl, e_br, e_tl, e_tr;
    word f_cur, f_above;
    byte c1, c2;
    int bx, by;
    char coord_buf[80];

    g_view_2d_x = g_map_seed_y - 53;
    g_view_2d_y = g_map_seed_x - 24;
    if (g_view_2d_x < 0) {
        g_view_2d_x = 0;
    }
    if (g_view_2d_y < 0) {
        g_view_2d_y = 0;
    }
    if (g_view_2d_x + 105 > 146) {
        g_view_2d_x = 41;
    }
    if (g_view_2d_y + 47 > 58) {
        g_view_2d_y = 11;
    }

    dst_seg = g_view_rect.seg;
    py = 7;
    for (row = 0; row < 48; row++) {
        int my = g_view_2d_y + row;
        px = 12;
        elev_top = g_map_elev + my * MAP_W + g_view_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = g_map_flags + my * MAP_W + g_view_2d_x;
        fl_above = (my > 0) ? (fl_cur - MAP_W) : fl_cur;

        e_br = *elev_bot++;
        e_tr = *elev_top++;

        for (col = 0; col < 105; col++) {
            e_bl = e_br;
            e_tl = e_tr;
            e_br = *elev_bot++;
            e_tr = *elev_top++;
            f_cur   = *fl_cur++;
            f_above = *fl_above++;

            if ((f_cur & 4U) != 0) {
                c2 = ovr10_shade_tri((byte)e_bl, (byte)e_br, (byte)e_tr, (byte)f_cur, 2);
                c1 = ovr10_shade_tri((byte)e_tl, (byte)e_tr, (byte)e_bl, (byte)f_cur, 1);
                ovr00_fn_0652(px, (byte)py, c1, c2, dst_seg);
            } else {
                c2 = ovr10_shade_tri((byte)e_bl, (byte)e_br, (byte)e_tl, (byte)f_cur, 1);
                c1 = ovr10_shade_tri((byte)e_tl, (byte)e_tr, (byte)e_br, (byte)f_cur, 2);
                ovr00_fn_0687(px, (byte)py, c1, c2, dst_seg);
            }

            if (((f_cur | f_above) & 0xC000U) != 0) {
                ovr13_draw_2d_wall(px, py, (byte)(f_above >> 14), (byte)(f_cur >> 14), dst_seg);
            }
            px += 2;
        }
        ovr13_draw_overview_tile(105, row);
        py += 3;
    }

    ovr13_draw_overview_castles();
    ovr13_draw_overview_bldgs();

    bx = (g_map_seed_y - g_view_2d_x) * 2 + 7;
    by = (g_map_seed_x - g_view_2d_y) * 3 + 8;
    ovr00_hline_clip(bx, bx + 9, by,     0xE0, &g_view_rect);
    ovr00_hline_clip(bx, bx + 9, by + 4, 0xE0, &g_view_rect);
    ovr07_fill_rect(bx,     by, bx,     by + 4, 0xE0, &g_view_rect);
    ovr07_fill_rect(bx + 9, by, bx + 9, by + 4, 0xE0, &g_view_rect);

    ovr13_draw_overview_units();

    saved_seg = g_vga_seg;
    g_vga_seg = g_view_rect.seg;
    g_text_x  = 0x00B6;
    g_text_y  = 10;
    if (g_suppress_msgs == 0) {
        ovr02_draw_line(
            ovr17_vsprintf_ret(coord_buf, "(%d, %d)",
                               ovr24_tile_to_map_x(g_map_seed_y),
                               g_map_seed_x),
            g_font_2, 0x13F, 0xE0);
    }
    g_vga_seg = saved_seg;
}

/* -------------------------------------------------------------------------
 * ovr13_click_overview @ 3cb9:1945 (thunk 02)
 * ------------------------------------------------------------------------- */
void far ovr13_click_overview(int x, int y, int btn)
{
    int nx = (g_view_2d_x + x + 2) & ~3;
    int ny = (y - 2) / 3 + g_view_2d_y;

    if (ny < 0) {
        ny = 0;
    }
    if (nx < 4) {
        nx = 4;
    }
    if (nx + 3 > 147) {
        nx = 144;
    }
    if (ny > 57) {
        ny = 57;
    }

    if (btn != 0 || g_map_seed_y != nx || g_map_seed_x != ny) {
        ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, VGA_SEG);
        ovr14_main_menu();
        g_world_flag_9096 = 0;
        g_map_seed_x = ny;
        g_map_seed_y = nx;
        ovr41_draw_sky(1);
    }
}

/* -------------------------------------------------------------------------
 * ovr13_click_minimap @ 3cb9:1a01 (thunk 03)
 * ------------------------------------------------------------------------- */
void far ovr13_click_minimap(int x, int y, int btn)
{
    int nx = (g_mini_2d_x + x + 2) & ~3;
    int ny = (y - 2) / 3 + g_mini_2d_y;

    if (ny < 0) {
        ny = 0;
    }
    if (nx < 4) {
        nx = 4;
    }
    if (nx + 3 > 147) {
        nx = 144;
    }
    if (ny > 57) {
        ny = 57;
    }

    if (btn != 0 || g_map_seed_y != nx || g_map_seed_x != ny) {
        ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, VGA_SEG);
        ovr14_main_menu();
        g_world_flag_9096 = 0;
        g_map_seed_x = ny;
        g_map_seed_y = nx;
        ovr41_draw_sky(1);
    }
}

/* -------------------------------------------------------------------------
 * ovr13_refresh_minimap_2d @ 3cb9:1abd (thunk 04)
 * ------------------------------------------------------------------------- */
void far ovr13_refresh_minimap_2d(void)
{
    byte cursor_free = (byte)(g_cursor_busy == 0);

    g_mini_rect.seg = g_combat_msg_seg;
    if (cursor_free) {
        ovr08_hide_cursor(&g_mini_rect);
    }
    ovr13_draw_minimap_2d();
    if (cursor_free) {
        ovr08_show_cursor(&g_mini_rect);
    }
    ovr10_copy_rect(&g_mini_rect);
    if (cursor_free) {
        ovr08_flush_cursor();
    }
    g_mini_rect.seg = VGA_SEG;
}

/* -------------------------------------------------------------------------
 * ovr13_draw_overview_bldgs @ 3cb9:1b3b (thunk 07)
 * Highlights player buildings matching the active building/region filter.
 * ------------------------------------------------------------------------- */
void far ovr13_draw_overview_bldgs(void)
{
    word i;
    byte reg_idx;
    byte bldg_id;
    int bx, by;
    int sx, sy, w;
    byte far *td;

    if (g_bldg_filter_type == -1) {
        return;
    }

    for (i = 0xF8; i < g_tile_def_count; i++) {
        td = g_tile_defs + i * 9;
        reg_idx = td[2];
        if (reg_idx != 0xFF &&
            REG_PTR(reg_idx)[0x3F] == 0 &&
            ((signed char)reg_idx == g_bldg_filter_reg || g_bldg_filter_reg == -1)) {
            bx = *(int far *)(td + 4);
            by = *(int far *)(td + 6);
            bldg_id = td[0];
            if (((g_bldg_filter_type == -2 && td[1] < 8) ||
                 (signed char)g_bldg_defs[bldg_id].props[23] == g_bldg_filter_type) &&
                bx >= g_view_2d_x && bx <= g_view_2d_x + 105 &&
                by >= g_view_2d_y && by <= g_view_2d_y + 47) {
                sy = (by - g_view_2d_y) * 3;
                sx = (bx - g_view_2d_x) * 2 + 12;
                w  = (int)g_bldg_defs[bldg_id].tile_class * 2 - 1;
                ovr00_hline_clip(sx, sx + w, sy + 9,  0x75, &g_view_rect);
                ovr00_hline_clip(sx, sx + w, sy + 10, 0x75, &g_view_rect);
                ovr00_hline_clip(sx, sx + w, sy + 11, 0x75, &g_view_rect);
            }
        }
    }
}
