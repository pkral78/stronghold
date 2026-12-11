/*
 * OVR_13: 2D overview/minimap renderer, palette cycling & map click handlers
 */
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

#define MAP_W        148
#define MAP_H         60
#define UNIT_STRIDE   55

#define REG_PTR(i)   ((u8 *)g_temp_allocs[(i)])
#define UNIT_PTR(i)  ((u8 *)g_units + (u32)(i) * UNIT_STRIDE)

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

/* Advances the 6-frame sun/clock animation on the bottom bar. */
void ovr13_step_sun_anim(void)
{
    if (g_in_menu == 0) {
        g_sun_anim_tick = plat_ticks();
        if (g_sun_anim_frame > 5) {
            g_sun_anim_frame = 0;
        }
        ovr06_blit_rle(g_ui_sprites_901b[g_sun_anim_frame], 0xDB93U, g_screen_fb);
        g_sun_anim_frame++;
    }
}

/* Cycles alert palette entries (0xEF, 0xEE, 0xEB) and animates the sun icon. */
void ovr13_tick_fx(void)
{
    u8 pal_ef[2][3] = { { 0x3F, 0x00, 0x00 }, { 0x3F, 0x3F, 0x3F } };
    u8 pal_ee[2][3] = { { 0x20, 0x20, 0x20 }, { 0x3F, 0x3F, 0x3F } };
    u8 pal_eb[2][3] = { { 0x3F, 0x28, 0x00 }, { 0x3F, 0x30, 0x00 } };
    RectBuf sun_rect = { 0x00D3, 0x00AF, 0x00DF, 0x00B2, g_screen_fb };

    if (ovr14_elapsed_ticks(g_pal_cycle_tick) >= 9UL) {
        g_pal_cycle_tick = plat_ticks();
        g_pal_cycle_toggle = (u8)(!g_pal_cycle_toggle);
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

u8 ovr13_get_pixel(i16 x, i16 y, RectBuf *rect)
{
    return rect->fb[(i32)y * 320 + (i32)x];
}

i16 ovr13_get_2d_elev(i16 dx, i16 dy)
{
    i16 mx = (i16)(g_view_2d_x + dx);
    i16 my = (i16)(g_view_2d_y + dy);

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return (i16)g_map_elev[(i32)my * MAP_W + mx];
    }
    return 0;
}

u16 ovr13_get_2d_flags(i16 dx, i16 dy)
{
    i16 mx = (i16)(g_view_2d_x + dx);
    i16 my = (i16)(g_view_2d_y + dy);

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return g_map_flags[(i32)my * MAP_W + mx];
    }
    return 0;
}

void ovr13_draw_minimap_units_filt(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = read_i16_le(u + 0x00);
        uy = (i16)(read_i16_le(u + 0x02) + 1);
        unit_type = (i16)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             g_debug_flag != 0 ||
             (g_map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ovr13_unit_matches_filter((i16)i) != 0 &&
            ux >= g_mini_2d_x && ux <= g_mini_2d_x + 34 &&
            uy >= g_mini_2d_y && uy <= g_mini_2d_y + 15) {
            sy = (i16)((uy - g_mini_2d_y) * 3 + 7);
            sx = (i16)((ux - g_mini_2d_x) * 2 + 0xEF);
            col = ovr13_get_pixel(sx, sy, &g_mini_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((read_u16_le(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1U) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_mini_rect);
            ovr00_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_mini_rect);
        }
    }
}

void ovr13_draw_minimap_units(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    u8 *u;

    if (g_unit_filter_mode != -1) {
        ovr13_draw_minimap_units_filt();
        return;
    }

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = read_i16_le(u + 0x00);
        uy = (i16)(read_i16_le(u + 0x02) + 1);
        unit_type = (i16)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             (g_map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= g_mini_2d_x && ux <= g_mini_2d_x + 34 &&
            uy >= g_mini_2d_y && uy <= g_mini_2d_y + 15) {
            sy = (i16)((uy - g_mini_2d_y) * 3 + 7);
            sx = (i16)((ux - g_mini_2d_x) * 2 + 0xEF);
            col = ovr13_get_pixel(sx, sy, &g_mini_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((read_u16_le(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1U) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_mini_rect);
            ovr00_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_mini_rect);
        }
    }
}

void ovr13_draw_minimap_castles(void)
{
    u8 player_reg;
    u8 i;
    i16 cx, cy;
    i16 sx, sy;
    u8 *reg;

    player_reg = ovr21_find_player_region();
    for (i = 0; i < g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] != 0) {
            cx = read_i16_le(reg + 0x39);
            cy = read_i16_le(reg + 0x3B);
            if ((reg[0x3F] == 0 || g_debug_flag != 0 ||
                 (g_map_flags[(i32)cy * MAP_W + cx] & 8U) != 0) &&
                cx >= g_mini_2d_x && cx <= g_mini_2d_x + 34 &&
                cy + 1 >= g_mini_2d_y && cy <= g_mini_2d_y + 15) {
                sy = (i16)((cy - g_mini_2d_y) * 3);
                sx = (i16)((cx - g_mini_2d_x) * 2);
                if (player_reg == i) {
                    ovr00_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 9),  0x75, &g_mini_rect);
                    ovr00_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 10), 0x75, &g_mini_rect);
                    ovr00_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 11), 0x75, &g_mini_rect);
                } else {
                    ovr00_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 9),  0x75, &g_mini_rect);
                    ovr00_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 10), 0x75, &g_mini_rect);
                    ovr00_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 11), 0x75, &g_mini_rect);
                }
            }
        }
    }
}

void ovr13_draw_2d_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb)
{
    u8 *p = fb + (i32)y * 320 + (i32)x;

    if ((f_above & 1U) != 0) {
        p[320] = 0xFD;
        p[321] = 0xFD;
    }
    if ((f_above & 2U) != 0) {
        p[0]   = 0xFD;
        p[320] = 0xFD;
    }
    if ((f_here & 2U) != 0) {
        p[640] = 0xFD;
        if ((f_here & 1U) != 0) {
            p[641] = 0xFD;
        }
    }
}

void ovr13_draw_minimap_2d(void)
{
    u8 *dst_fb;
    i16 row, col;
    i16 px, py;
    i8 *elev_bot;
    i8 *elev_top;
    u16 *fl_cur;
    u16 *fl_above;
    i16 e_bl, e_br, e_tl, e_tr;
    u16 f_cur, f_above;
    u8 c1, c2;
    i16 bx, by;

    dst_fb = g_mini_rect.fb;

    g_mini_2d_x = (i16)(g_map_seed_y - 17);
    g_mini_2d_y = (i16)(g_map_seed_x - 8);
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
        i16 my = (i16)(g_mini_2d_y + row);
        px = 0xEF;
        elev_top = g_map_elev + (i32)my * MAP_W + g_mini_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = g_map_flags + (i32)my * MAP_W + g_mini_2d_x;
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
                c2 = ovr10_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tr, (u8)f_cur, 2);
                c1 = ovr10_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_bl, (u8)f_cur, 1);
                ovr00_fn_0652(px, (u8)py, c1, c2, dst_fb);
            } else {
                c2 = ovr10_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tl, (u8)f_cur, 1);
                c1 = ovr10_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_br, (u8)f_cur, 2);
                ovr00_fn_0687(px, (u8)py, c1, c2, dst_fb);
            }

            if (((f_cur | f_above) & 0xC000U) != 0) {
                ovr13_draw_2d_wall(px, py, (u8)(f_above >> 14), (u8)(f_cur >> 14), dst_fb);
            }
            px = (i16)(px + 2);
        }
        py = (i16)(py + 3);
    }

    ovr13_draw_minimap_castles();

    bx = (i16)((g_map_seed_y - g_mini_2d_x) * 2 + 0xEA);
    by = (i16)((g_map_seed_x - g_mini_2d_y) * 3 + 8);
    ovr00_hline_clip(bx, (i16)(bx + 9), by,     0xE0, &g_mini_rect);
    ovr00_hline_clip(bx, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_mini_rect);
    ovr07_fill_rect(bx,     by, bx,     (i16)(by + 4), 0xE0, &g_mini_rect);
    ovr07_fill_rect((i16)(bx + 9), by, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_mini_rect);

    ovr13_draw_minimap_units();
}

void ovr13_draw_overview_tile(i16 dx, i16 dy)
{
    i16 px = (i16)(dx * 2 + 12);
    i16 py = (i16)(dy * 3 + 7);
    i16 e_bl = ovr13_get_2d_elev(dx, (i16)(dy + 1));
    i16 e_tl = ovr13_get_2d_elev(dx, dy);
    i16 e_br = ovr13_get_2d_elev((i16)(dx + 1), (i16)(dy + 1));
    i16 e_tr = ovr13_get_2d_elev((i16)(dx + 1), dy);
    u16 fl   = ovr13_get_2d_flags(dx, dy);
    u8 c;

    if ((fl & 4U) != 0) {
        c = ovr10_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_bl, (u8)fl, 1);
        ovr00_hline_clip(px, (i16)(px + 1), py,     c, &g_view_rect);
        ovr00_hline_clip(px, px,            (i16)(py + 1), c, &g_view_rect);

        c = ovr10_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tr, (u8)fl, 2);
        ovr00_hline_clip((i16)(px + 1), (i16)(px + 1), (i16)(py + 1), c, &g_view_rect);
        ovr00_hline_clip(px,            (i16)(px + 1), (i16)(py + 2), c, &g_view_rect);
    } else {
        c = ovr10_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_br, (u8)fl, 2);
        ovr00_hline_clip(px,            (i16)(px + 1), py,     c, &g_view_rect);
        ovr00_hline_clip((i16)(px + 1), (i16)(px + 1), (i16)(py + 1), c, &g_view_rect);

        c = ovr10_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tl, (u8)fl, 1);
        ovr00_hline_clip(px, px,            (i16)(py + 1), c, &g_view_rect);
        ovr00_hline_clip(px, (i16)(px + 1), (i16)(py + 2), c, &g_view_rect);
    }
}

void ovr13_draw_overview_units(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    u8 *u;

    if (g_unit_filter_mode != -1) {
        ovr13_draw_overview_units_filt();
        return;
    }

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = read_i16_le(u + 0x00);
        uy = (i16)(read_i16_le(u + 0x02) + 1);
        unit_type = (i16)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             g_debug_flag != 0 ||
             (g_map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= g_view_2d_x && ux <= g_view_2d_x + 105 &&
            uy >= g_view_2d_y && uy <= g_view_2d_y + 47) {
            sy = (i16)((uy - g_view_2d_y) * 3 + 7);
            sx = (i16)((ux - g_view_2d_x) * 2 + 12);
            col = ovr13_get_pixel(sx, sy, &g_view_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((read_u16_le(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1U) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_view_rect);
            ovr00_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_view_rect);
        }
    }
}

u8 ovr13_unit_matches_filter(i16 unit_idx)
{
    u8 *u = UNIT_PTR(unit_idx);

    if (g_unit_filter_mode != -2) {
        if (u[0x0F] < g_unit_lvl_min[(u8)g_unit_filter_mode] ||
            u[0x0F] > g_unit_lvl_max[(u8)g_unit_filter_mode]) {
            return 0;
        }
    }

    if (g_unit_filter_reg == -1) {
        return (u8)(g_unit_defs[u[0x0D]].stats[0] == 0);
    }
    return (u8)((i8)u[0x1A] == g_unit_filter_reg);
}

void ovr13_draw_overview_units_filt(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        ux = read_i16_le(u + 0x00);
        uy = (i16)(read_i16_le(u + 0x02) + 1);
        unit_type = (i16)u[0x0D];

        if ((u[0x18] != 0 || g_unit_defs[unit_type].stats[0] == 0 ||
             g_debug_flag != 0 ||
             (g_map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ovr13_unit_matches_filter((i16)i) != 0 &&
            ux >= g_view_2d_x && ux <= g_view_2d_x + 105 &&
            uy >= g_view_2d_y && uy <= g_view_2d_y + 47) {
            sy = (i16)((uy - g_view_2d_y) * 3 + 7);
            sx = (i16)((ux - g_view_2d_x) * 2 + 12);
            col = ovr13_get_pixel(sx, sy, &g_view_rect);

            if (u[0x18] != 0) {
                col = 0xEF;
            } else if ((read_u16_le(u + 0x14) & 1U) != 0) {
                col = 0xEB;
            } else if ((u[0x33] & 1U) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (g_unit_defs[u[0x0D]].stats[0] != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            ovr00_hline_clip(sx, sx, sy, col, &g_view_rect);
            ovr00_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_view_rect);
        }
    }
}

void ovr13_draw_overview_castles(void)
{
    u8 player_reg;
    u8 i;
    i16 cx, cy;
    i16 sx, sy;
    u8 *reg;

    if (g_bldg_filter_type != -1) {
        return;
    }

    player_reg = ovr21_find_player_region();
    for (i = 0; i < g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] != 0) {
            cx = read_i16_le(reg + 0x39);
            cy = read_i16_le(reg + 0x3B);
            if ((reg[0x3F] == 0 || g_debug_flag != 0 ||
                 (g_map_flags[(i32)cy * MAP_W + cx] & 8U) != 0) &&
                cx >= g_view_2d_x && cx <= g_view_2d_x + 105 &&
                cy >= g_view_2d_y && cy <= g_view_2d_y + 47) {
                sy = (i16)((cy - g_view_2d_y) * 3);
                sx = (i16)((cx - g_view_2d_x) * 2);
                if (player_reg == i) {
                    ovr00_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 9),  0x75, &g_view_rect);
                    ovr00_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 10), 0x75, &g_view_rect);
                    ovr00_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 11), 0x75, &g_view_rect);
                } else {
                    ovr00_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 9),  0x75, &g_view_rect);
                    ovr00_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 10), 0x75, &g_view_rect);
                    ovr00_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 11), 0x75, &g_view_rect);
                }
            }
        }
    }
}

void ovr13_draw_overview_map(void)
{
    u8 *dst_fb;
    u8 *saved_fb;
    i16 row, col;
    i16 px, py;
    i8 *elev_bot;
    i8 *elev_top;
    u16 *fl_cur;
    u16 *fl_above;
    i16 e_bl, e_br, e_tl, e_tr;
    u16 f_cur, f_above;
    u8 c1, c2;
    i16 bx, by;
    char coord_buf[80];

    g_view_2d_x = (i16)(g_map_seed_y - 53);
    g_view_2d_y = (i16)(g_map_seed_x - 24);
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

    dst_fb = g_view_rect.fb;
    py = 7;
    for (row = 0; row < 48; row++) {
        i16 my = (i16)(g_view_2d_y + row);
        px = 12;
        elev_top = g_map_elev + (i32)my * MAP_W + g_view_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = g_map_flags + (i32)my * MAP_W + g_view_2d_x;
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
                c2 = ovr10_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tr, (u8)f_cur, 2);
                c1 = ovr10_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_bl, (u8)f_cur, 1);
                ovr00_fn_0652(px, (u8)py, c1, c2, dst_fb);
            } else {
                c2 = ovr10_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tl, (u8)f_cur, 1);
                c1 = ovr10_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_br, (u8)f_cur, 2);
                ovr00_fn_0687(px, (u8)py, c1, c2, dst_fb);
            }

            if (((f_cur | f_above) & 0xC000U) != 0) {
                ovr13_draw_2d_wall(px, py, (u8)(f_above >> 14), (u8)(f_cur >> 14), dst_fb);
            }
            px = (i16)(px + 2);
        }
        ovr13_draw_overview_tile(105, row);
        py = (i16)(py + 3);
    }

    ovr13_draw_overview_castles();
    ovr13_draw_overview_bldgs();

    bx = (i16)((g_map_seed_y - g_view_2d_x) * 2 + 7);
    by = (i16)((g_map_seed_x - g_view_2d_y) * 3 + 8);
    ovr00_hline_clip(bx, (i16)(bx + 9), by,     0xE0, &g_view_rect);
    ovr00_hline_clip(bx, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_view_rect);
    ovr07_fill_rect(bx,     by, bx,     (i16)(by + 4), 0xE0, &g_view_rect);
    ovr07_fill_rect((i16)(bx + 9), by, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_view_rect);

    ovr13_draw_overview_units();

    saved_fb = g_vga_fb;
    g_vga_fb = g_view_rect.fb;
    g_text_x = 0x00B6;
    g_text_y = 10;
    if (g_suppress_msgs == 0) {
        ovr02_draw_line(
            ovr17_vsprintf_ret(coord_buf, "(%d, %d)",
                               (int)ovr24_tile_to_map_x(g_map_seed_y),
                               (int)g_map_seed_x),
            g_font_2, 0x13F, 0xE0);
    }
    g_vga_fb = saved_fb;
}

void ovr13_click_overview(i16 x, i16 y, i16 btn)
{
    i16 nx = (i16)((g_view_2d_x + x + 2) & ~3);
    i16 ny = (i16)((y - 2) / 3 + g_view_2d_y);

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
        ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, g_screen_fb);
        plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
        ovr14_main_menu();
        g_world_flag_9096 = 0;
        g_map_seed_x = ny;
        g_map_seed_y = nx;
        ovr41_draw_sky(1);
    }
}

void ovr13_click_minimap(i16 x, i16 y, i16 btn)
{
    i16 nx = (i16)((g_mini_2d_x + x + 2) & ~3);
    i16 ny = (i16)((y - 2) / 3 + g_mini_2d_y);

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
        ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, g_screen_fb);
        plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
        ovr14_main_menu();
        g_world_flag_9096 = 0;
        g_map_seed_x = ny;
        g_map_seed_y = nx;
        ovr41_draw_sky(1);
    }
}

void ovr13_refresh_minimap_2d(void)
{
    u8 cursor_free = (u8)(g_cursor_busy == 0);

    g_mini_rect.fb = g_combat_msg_fb;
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
    g_mini_rect.fb = g_screen_fb;
}

void ovr13_draw_overview_bldgs(void)
{
    u16 i;
    u8 reg_idx;
    u8 bldg_id;
    i16 bx, by;
    i16 sx, sy, w;
    u8 *td;

    if (g_bldg_filter_type == -1) {
        return;
    }

    for (i = 0xF8; i < g_tile_def_count; i++) {
        td = g_tile_defs + (u32)i * 9U;
        reg_idx = td[2];
        if (reg_idx != 0xFF &&
            REG_PTR(reg_idx)[0x3F] == 0 &&
            ((i8)reg_idx == g_bldg_filter_reg || g_bldg_filter_reg == -1)) {
            bx = read_i16_le(td + 4);
            by = read_i16_le(td + 6);
            bldg_id = td[0];
            if (((g_bldg_filter_type == -2 && td[1] < 8) ||
                 (i8)g_bldg_defs[bldg_id].props[23] == g_bldg_filter_type) &&
                bx >= g_view_2d_x && bx <= g_view_2d_x + 105 &&
                by >= g_view_2d_y && by <= g_view_2d_y + 47) {
                sy = (i16)((by - g_view_2d_y) * 3);
                sx = (i16)((bx - g_view_2d_x) * 2 + 12);
                w  = (i16)((i16)g_bldg_defs[bldg_id].tile_class * 2 - 1);
                ovr00_hline_clip(sx, (i16)(sx + w), (i16)(sy + 9),  0x75, &g_view_rect);
                ovr00_hline_clip(sx, (i16)(sx + w), (i16)(sy + 10), 0x75, &g_view_rect);
                ovr00_hline_clip(sx, (i16)(sx + w), (i16)(sy + 11), 0x75, &g_view_rect);
            }
        }
    }
}
