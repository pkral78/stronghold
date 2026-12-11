/*
 * render_2d.c: 2D overview/minimap renderer, palette cycling & map click handlers.
 */
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

#define MAP_W        148
#define MAP_H         60

/* Advances the 6-frame sun/clock animation on the bottom bar. */
void render2d_step_sun_anim(void)
{
    if (g_in_menu == 0) {
        g_sun_anim_tick = plat_ticks();
        if (g_sun_anim_frame > 5) {
            g_sun_anim_frame = 0;
        }
        sprite_blit_rle(engine_ctx().assets.sun_anim_frames[g_sun_anim_frame], 0xDB93U, g_screen_fb);
        g_sun_anim_frame++;
    }
}

/* Cycles alert palette entries (0xEF, 0xEE, 0xEB) and animates the sun icon. */
void render2d_tick_fx(void)
{
    u8 pal_ef[2][3] = { { 0x3F, 0x00, 0x00 }, { 0x3F, 0x3F, 0x3F } };
    u8 pal_ee[2][3] = { { 0x20, 0x20, 0x20 }, { 0x3F, 0x3F, 0x3F } };
    u8 pal_eb[2][3] = { { 0x3F, 0x28, 0x00 }, { 0x3F, 0x30, 0x00 } };
    RectBuf sun_rect = { 0x00D3, 0x00AF, 0x00DF, 0x00B2, g_screen_fb };

    if (sim_elapsed_ticks(g_pal_cycle_tick) >= 9UL) {
        g_pal_cycle_tick = plat_ticks();
        g_pal_cycle_toggle = (u8)(!g_pal_cycle_toggle);
        gfx_set_palette_range(pal_ef[g_pal_cycle_toggle], 0xEF, 1);
        gfx_set_palette_range(pal_ee[g_pal_cycle_toggle], 0xEE, 1);
        gfx_set_palette_range(pal_eb[g_pal_cycle_toggle], 0xEB, 1);
    }

    if (g_sun_anim_suppress == 0 && engine_ctx().world.paused == 0 && g_bottom_bar_mode == 1 &&
        sim_elapsed_ticks(g_sun_anim_tick) >= 4UL) {
        cursor_hide(&sun_rect);
        render2d_step_sun_anim();
        cursor_show(&sun_rect);
    }
}

u8 render2d_get_pixel(i16 x, i16 y, RectBuf *rect)
{
    return rect->fb[(i32)y * 320 + (i32)x];
}

i16 render2d_get_elev(i16 dx, i16 dy)
{
    i16 mx = (i16)(g_view_2d_x + dx);
    i16 my = (i16)(g_view_2d_y + dy);

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return (i16)engine_ctx().world.map_elev[(i32)my * MAP_W + mx];
    }
    return 0;
}

u16 render2d_get_flags(i16 dx, i16 dy)
{
    i16 mx = (i16)(g_view_2d_x + dx);
    i16 my = (i16)(g_view_2d_y + dy);

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return engine_ctx().world.map_flags[(i32)my * MAP_W + mx];
    }
    return 0;
}

void minimap_draw_units_filtered(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             g_debug_flag != 0 ||
             (engine_ctx().world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            render2d_unit_matches_filter((i16)i) != 0 &&
            ux >= g_mini_2d_x && ux <= g_mini_2d_x + 34 &&
            uy >= g_mini_2d_y && uy <= g_mini_2d_y + 15) {
            sy = (i16)((uy - g_mini_2d_y) * 3 + 7);
            sx = (i16)((ux - g_mini_2d_x) * 2 + 0xEF);
            col = render2d_get_pixel(sx, sy, &g_mini_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & UNIT_STATUS_DISEASED) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & UNIT_ORDER_READY) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &g_mini_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_mini_rect);
        }
    }
}

void minimap_draw_units(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    if (g_unit_filter_mode != -1) {
        minimap_draw_units_filtered();
        return;
    }

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             (engine_ctx().world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= g_mini_2d_x && ux <= g_mini_2d_x + 34 &&
            uy >= g_mini_2d_y && uy <= g_mini_2d_y + 15) {
            sy = (i16)((uy - g_mini_2d_y) * 3 + 7);
            sx = (i16)((ux - g_mini_2d_x) * 2 + 0xEF);
            col = render2d_get_pixel(sx, sy, &g_mini_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & UNIT_STATUS_DISEASED) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & UNIT_ORDER_READY) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &g_mini_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_mini_rect);
        }
    }
}

void minimap_draw_castles(void)
{
    u8 player_reg;
    u8 i;
    i16 cx, cy;
    i16 sx, sy;
    Region *reg;

    player_reg = kingdom_find_player_region();
    for (i = 0; i < engine_ctx().world.region_count; i++) {
        reg = engine_ctx().world.regions[i].get();
        if (reg->is_active != 0) {
            cx = reg->castle_x;
            cy = reg->castle_y;
            if ((reg->side == 0 || g_debug_flag != 0 ||
                 (engine_ctx().world.map_flags[(i32)cy * MAP_W + cx] & 8U) != 0) &&
                cx >= g_mini_2d_x && cx <= g_mini_2d_x + 34 &&
                cy + 1 >= g_mini_2d_y && cy <= g_mini_2d_y + 15) {
                sy = (i16)((cy - g_mini_2d_y) * 3);
                sx = (i16)((cx - g_mini_2d_x) * 2);
                if (player_reg == i) {
                    gfx_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 9),  0x75, &g_mini_rect);
                    gfx_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 10), 0x75, &g_mini_rect);
                    gfx_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 11), 0x75, &g_mini_rect);
                } else {
                    gfx_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 9),  0x75, &g_mini_rect);
                    gfx_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 10), 0x75, &g_mini_rect);
                    gfx_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 11), 0x75, &g_mini_rect);
                }
            }
        }
    }
}

void render2d_draw_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb)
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

void minimap_draw_2d(void)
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

    g_mini_2d_x = (i16)(engine_ctx().world.map_seed_y - 17);
    g_mini_2d_y = (i16)(engine_ctx().world.map_seed_x - 8);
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
        elev_top = engine_ctx().world.map_elev.data() + (i32)my * MAP_W + g_mini_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = engine_ctx().world.map_flags.data() + (i32)my * MAP_W + g_mini_2d_x;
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
                c2 = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tr, (u8)f_cur, 2);
                c1 = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_bl, (u8)f_cur, 1);
                gfx_draw_map_slash(px, (u8)py, c1, c2, dst_fb);
            } else {
                c2 = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tl, (u8)f_cur, 1);
                c1 = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_br, (u8)f_cur, 2);
                gfx_draw_map_backslash(px, (u8)py, c1, c2, dst_fb);
            }

            if (((f_cur | f_above) & 0xC000U) != 0) {
                render2d_draw_wall(px, py, (u8)(f_above >> 14), (u8)(f_cur >> 14), dst_fb);
            }
            px = (i16)(px + 2);
        }
        py = (i16)(py + 3);
    }

    minimap_draw_castles();

    bx = (i16)((engine_ctx().world.map_seed_y - g_mini_2d_x) * 2 + 0xEA);
    by = (i16)((engine_ctx().world.map_seed_x - g_mini_2d_y) * 3 + 8);
    gfx_hline_clip(bx, (i16)(bx + 9), by,     0xE0, &g_mini_rect);
    gfx_hline_clip(bx, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_mini_rect);
    geom_fill_rect(bx,     by, bx,     (i16)(by + 4), 0xE0, &g_mini_rect);
    geom_fill_rect((i16)(bx + 9), by, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_mini_rect);

    minimap_draw_units();
}

void render2d_draw_overview_tile(i16 dx, i16 dy)
{
    i16 px = (i16)(dx * 2 + 12);
    i16 py = (i16)(dy * 3 + 7);
    i16 e_bl = render2d_get_elev(dx, (i16)(dy + 1));
    i16 e_tl = render2d_get_elev(dx, dy);
    i16 e_br = render2d_get_elev((i16)(dx + 1), (i16)(dy + 1));
    i16 e_tr = render2d_get_elev((i16)(dx + 1), dy);
    u16 fl   = render2d_get_flags(dx, dy);
    u8 c;

    if ((fl & 4U) != 0) {
        c = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_bl, (u8)fl, 1);
        gfx_hline_clip(px, (i16)(px + 1), py,     c, &g_view_rect);
        gfx_hline_clip(px, px,            (i16)(py + 1), c, &g_view_rect);

        c = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tr, (u8)fl, 2);
        gfx_hline_clip((i16)(px + 1), (i16)(px + 1), (i16)(py + 1), c, &g_view_rect);
        gfx_hline_clip(px,            (i16)(px + 1), (i16)(py + 2), c, &g_view_rect);
    } else {
        c = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_br, (u8)fl, 2);
        gfx_hline_clip(px,            (i16)(px + 1), py,     c, &g_view_rect);
        gfx_hline_clip((i16)(px + 1), (i16)(px + 1), (i16)(py + 1), c, &g_view_rect);

        c = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tl, (u8)fl, 1);
        gfx_hline_clip(px, px,            (i16)(py + 1), c, &g_view_rect);
        gfx_hline_clip(px, (i16)(px + 1), (i16)(py + 2), c, &g_view_rect);
    }
}

void render2d_draw_overview_units(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    if (g_unit_filter_mode != -1) {
        render2d_draw_overview_units_filtered();
        return;
    }

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             g_debug_flag != 0 ||
             (engine_ctx().world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= g_view_2d_x && ux <= g_view_2d_x + 105 &&
            uy >= g_view_2d_y && uy <= g_view_2d_y + 47) {
            sy = (i16)((uy - g_view_2d_y) * 3 + 7);
            sx = (i16)((ux - g_view_2d_x) * 2 + 12);
            col = render2d_get_pixel(sx, sy, &g_view_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & UNIT_STATUS_DISEASED) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & UNIT_ORDER_READY) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &g_view_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_view_rect);
        }
    }
}

u8 render2d_unit_matches_filter(i16 unit_idx)
{
    Unit *u = &engine_ctx().world.units[unit_idx];

    if (g_unit_filter_mode != -2) {
        if (u->level < kUnitLvlMin[(u8)g_unit_filter_mode] ||
            u->level > kUnitLvlMax[(u8)g_unit_filter_mode]) {
            return 0;
        }
    }

    if (g_unit_filter_reg == -1) {
        return (u8)(kUnitDefs[u->unit_type].side == 0);
    }
    return (u8)((i8)u->region_idx == g_unit_filter_reg);
}

void render2d_draw_overview_units_filtered(void)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             g_debug_flag != 0 ||
             (engine_ctx().world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            render2d_unit_matches_filter((i16)i) != 0 &&
            ux >= g_view_2d_x && ux <= g_view_2d_x + 105 &&
            uy >= g_view_2d_y && uy <= g_view_2d_y + 47) {
            sy = (i16)((uy - g_view_2d_y) * 3 + 7);
            sx = (i16)((ux - g_view_2d_x) * 2 + 12);
            col = render2d_get_pixel(sx, sy, &g_view_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & UNIT_STATUS_DISEASED) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & UNIT_ORDER_READY) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &g_view_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &g_view_rect);
        }
    }
}

void render2d_draw_overview_castles(void)
{
    u8 player_reg;
    u8 i;
    i16 cx, cy;
    i16 sx, sy;
    Region *reg;

    if (g_bldg_filter_type != -1) {
        return;
    }

    player_reg = kingdom_find_player_region();
    for (i = 0; i < engine_ctx().world.region_count; i++) {
        reg = engine_ctx().world.regions[i].get();
        if (reg->is_active != 0) {
            cx = reg->castle_x;
            cy = reg->castle_y;
            if ((reg->side == 0 || g_debug_flag != 0 ||
                 (engine_ctx().world.map_flags[(i32)cy * MAP_W + cx] & 8U) != 0) &&
                cx >= g_view_2d_x && cx <= g_view_2d_x + 105 &&
                cy >= g_view_2d_y && cy <= g_view_2d_y + 47) {
                sy = (i16)((cy - g_view_2d_y) * 3);
                sx = (i16)((cx - g_view_2d_x) * 2);
                if (player_reg == i) {
                    gfx_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 9),  0x75, &g_view_rect);
                    gfx_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 10), 0x75, &g_view_rect);
                    gfx_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 11), 0x75, &g_view_rect);
                } else {
                    gfx_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 9),  0x75, &g_view_rect);
                    gfx_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 10), 0x75, &g_view_rect);
                    gfx_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 11), 0x75, &g_view_rect);
                }
            }
        }
    }
}

void render2d_draw_overview_map(void)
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

    g_view_2d_x = (i16)(engine_ctx().world.map_seed_y - 53);
    g_view_2d_y = (i16)(engine_ctx().world.map_seed_x - 24);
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
        elev_top = engine_ctx().world.map_elev.data() + (i32)my * MAP_W + g_view_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = engine_ctx().world.map_flags.data() + (i32)my * MAP_W + g_view_2d_x;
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
                c2 = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tr, (u8)f_cur, 2);
                c1 = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_bl, (u8)f_cur, 1);
                gfx_draw_map_slash(px, (u8)py, c1, c2, dst_fb);
            } else {
                c2 = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tl, (u8)f_cur, 1);
                c1 = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_br, (u8)f_cur, 2);
                gfx_draw_map_backslash(px, (u8)py, c1, c2, dst_fb);
            }

            if (((f_cur | f_above) & 0xC000U) != 0) {
                render2d_draw_wall(px, py, (u8)(f_above >> 14), (u8)(f_cur >> 14), dst_fb);
            }
            px = (i16)(px + 2);
        }
        render2d_draw_overview_tile(105, row);
        py = (i16)(py + 3);
    }

    render2d_draw_overview_castles();
    render2d_draw_overview_bldgs();

    bx = (i16)((engine_ctx().world.map_seed_y - g_view_2d_x) * 2 + 7);
    by = (i16)((engine_ctx().world.map_seed_x - g_view_2d_y) * 3 + 8);
    gfx_hline_clip(bx, (i16)(bx + 9), by,     0xE0, &g_view_rect);
    gfx_hline_clip(bx, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_view_rect);
    geom_fill_rect(bx,     by, bx,     (i16)(by + 4), 0xE0, &g_view_rect);
    geom_fill_rect((i16)(bx + 9), by, (i16)(bx + 9), (i16)(by + 4), 0xE0, &g_view_rect);

    render2d_draw_overview_units();

    saved_fb = g_vga_fb;
    g_vga_fb = g_view_rect.fb;
    g_text_x = 0x00B6;
    g_text_y = 10;
    if (g_suppress_msgs == 0) {
        font_draw_line(
            res_sprintf(coord_buf, "(%d, %d)",
                               (int)offscreen_tile_to_map_x(engine_ctx().world.map_seed_y),
                               (int)engine_ctx().world.map_seed_x),
            engine_ctx().assets.font_2, 0x13F, 0xE0);
    }
    g_vga_fb = saved_fb;
}

void render2d_click_overview(i16 x, i16 y, i16 btn)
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

    if (btn != 0 || engine_ctx().world.map_seed_y != nx || engine_ctx().world.map_seed_x != ny) {
        sprite_blit_rle(engine_ctx().assets.msg_box_sprite, 0xC31DU, g_screen_fb);
        plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
        orders_flush_cur_tile();
        engine_ctx().battle.view_ents_synced = 0;
        engine_ctx().world.map_seed_x = ny;
        engine_ctx().world.map_seed_y = nx;
        view_rebuild_screen(1);
    }
}

void minimap_click(i16 x, i16 y, i16 btn)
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

    if (btn != 0 || engine_ctx().world.map_seed_y != nx || engine_ctx().world.map_seed_x != ny) {
        sprite_blit_rle(engine_ctx().assets.msg_box_sprite, 0xC31DU, g_screen_fb);
        plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
        orders_flush_cur_tile();
        engine_ctx().battle.view_ents_synced = 0;
        engine_ctx().world.map_seed_x = ny;
        engine_ctx().world.map_seed_y = nx;
        view_rebuild_screen(1);
    }
}

void minimap_refresh_2d(void)
{
    u8 cursor_free = (u8)(engine_ctx().cursor.busy == 0);

    g_mini_rect.fb = g_combat_msg_fb;
    if (cursor_free) {
        cursor_hide(&g_mini_rect);
    }
    minimap_draw_2d();
    if (cursor_free) {
        cursor_show(&g_mini_rect);
    }
    render3d_copy_rect(&g_mini_rect);
    if (cursor_free) {
        cursor_flush();
    }
    g_mini_rect.fb = g_screen_fb;
}

void render2d_draw_overview_bldgs(void)
{
    u16 i;
    u8 reg_idx;
    u8 bldg_id;
    i16 bx, by;
    i16 sx, sy, w;
    TileDef *td;

    if (g_bldg_filter_type == -1) {
        return;
    }

    for (i = 0xF8; i < engine_ctx().world.tile_def_count; i++) {
        td = &engine_ctx().world.tile_defs[i];
        reg_idx = td->region_idx;
        if (reg_idx != 0xFF &&
            engine_ctx().world.regions[reg_idx]->side == 0 &&
            ((i8)reg_idx == g_bldg_filter_reg || g_bldg_filter_reg == -1)) {
            bx = td->x;
            by = td->y;
            bldg_id = td->bldg_id;
            if (((g_bldg_filter_type == -2 && td->condition < 8) ||
                 (i8)kBldgDefs[bldg_id].group_id == g_bldg_filter_type) &&
                bx >= g_view_2d_x && bx <= g_view_2d_x + 105 &&
                by >= g_view_2d_y && by <= g_view_2d_y + 47) {
                sy = (i16)((by - g_view_2d_y) * 3);
                sx = (i16)((bx - g_view_2d_x) * 2 + 12);
                w  = (i16)((i16)kBldgDefs[bldg_id].width_tiles * 2 - 1);
                gfx_hline_clip(sx, (i16)(sx + w), (i16)(sy + 9),  0x75, &g_view_rect);
                gfx_hline_clip(sx, (i16)(sx + w), (i16)(sy + 10), 0x75, &g_view_rect);
                gfx_hline_clip(sx, (i16)(sx + w), (i16)(sy + 11), 0x75, &g_view_rect);
            }
        }
    }
}

} // namespace stronghold
