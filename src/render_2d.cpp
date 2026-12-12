/*
 * render_2d.c: 2D overview/minimap renderer, palette cycling & map click handlers.
 */
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

#define MAP_W        148
#define MAP_H         60

/* Advances the 6-frame sun/clock animation on the bottom bar. */
void render2d_step_sun_anim(GameApp &app)
{
    if (app.hud.in_menu == 0) {
        app.hud.sun_anim_tick = app.plat.input.ticks();
        if (app.hud.sun_anim_frame > 5) {
            app.hud.sun_anim_frame = 0;
        }
        sprite_blit_rle(app, app.assets.sun_anim_frames[app.hud.sun_anim_frame], 0xDB93U, app.screen_fb());
        app.hud.sun_anim_frame++;
    }
}

/* Cycles alert palette entries (0xEF, 0xEE, 0xEB) and animates the sun icon. */
void render2d_tick_fx(GameApp &app)
{
    u8 pal_ef[2][3] = { { 0x3F, 0x00, 0x00 }, { 0x3F, 0x3F, 0x3F } };
    u8 pal_ee[2][3] = { { 0x20, 0x20, 0x20 }, { 0x3F, 0x3F, 0x3F } };
    u8 pal_eb[2][3] = { { 0x3F, 0x28, 0x00 }, { 0x3F, 0x30, 0x00 } };
    RectBuf sun_rect = { 0x00D3, 0x00AF, 0x00DF, 0x00B2, app.screen_fb() };

    if (sim_elapsed_ticks(app.engine, app.hud.pal_cycle_tick) >= 9UL) {
        app.hud.pal_cycle_tick = app.plat.input.ticks();
        app.hud.pal_cycle_toggle = (u8)(!app.hud.pal_cycle_toggle);
        gfx_set_palette_range(app.plat.video, pal_ef[app.hud.pal_cycle_toggle], 0xEF, 1);
        gfx_set_palette_range(app.plat.video, pal_ee[app.hud.pal_cycle_toggle], 0xEE, 1);
        gfx_set_palette_range(app.plat.video, pal_eb[app.hud.pal_cycle_toggle], 0xEB, 1);
    }

    if (app.hud.sun_anim_suppress == 0 && app.world.paused == 0 && app.hud.bottom_bar_mode == 1 &&
        sim_elapsed_ticks(app.engine, app.hud.sun_anim_tick) >= 4UL) {
        app.cursor.hide(&sun_rect);
        render2d_step_sun_anim(app);
        app.cursor.show(&sun_rect);
    }
}

u8 render2d_get_pixel(i16 x, i16 y, RectBuf *rect)
{
    return rect->fb[(i32)y * 320 + (i32)x];
}

i16 render2d_get_elev(GameApp &app, i16 dx, i16 dy)
{
    i16 mx = (i16)(app.hud.view_2d_x + dx);
    i16 my = (i16)(app.hud.view_2d_y + dy);

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return (i16)app.world.map_elev[(i32)my * MAP_W + mx];
    }
    return 0;
}

u16 render2d_get_flags(GameApp &app, i16 dx, i16 dy)
{
    i16 mx = (i16)(app.hud.view_2d_x + dx);
    i16 my = (i16)(app.hud.view_2d_y + dy);

    if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
        return app.world.map_flags[(i32)my * MAP_W + mx];
    }
    return 0;
}

void minimap_draw_units_filtered(GameApp &app)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             app.config.debug_flag != 0 ||
             (app.world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            render2d_unit_matches_filter(app, (i16)i) != 0 &&
            ux >= app.hud.mini_2d_x && ux <= app.hud.mini_2d_x + 34 &&
            uy >= app.hud.mini_2d_y && uy <= app.hud.mini_2d_y + 15) {
            sy = (i16)((uy - app.hud.mini_2d_y) * 3 + 7);
            sx = (i16)((ux - app.hud.mini_2d_x) * 2 + 0xEF);
            col = render2d_get_pixel(sx, sy, &app.hud.mini_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &app.hud.mini_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &app.hud.mini_rect);
        }
    }
}

void minimap_draw_units(GameApp &app)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    if (app.hud.unit_filter_mode != -1) {
        minimap_draw_units_filtered(app);
        return;
    }

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             (app.world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= app.hud.mini_2d_x && ux <= app.hud.mini_2d_x + 34 &&
            uy >= app.hud.mini_2d_y && uy <= app.hud.mini_2d_y + 15) {
            sy = (i16)((uy - app.hud.mini_2d_y) * 3 + 7);
            sx = (i16)((ux - app.hud.mini_2d_x) * 2 + 0xEF);
            col = render2d_get_pixel(sx, sy, &app.hud.mini_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &app.hud.mini_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &app.hud.mini_rect);
        }
    }
}

void minimap_draw_castles(GameApp &app)
{
    u8 player_reg;
    u8 i;
    i16 cx, cy;
    i16 sx, sy;
    Region *reg;

    player_reg = kingdom_find_player_region(app.engine);
    for (i = 0; i < app.world.region_count; i++) {
        reg = app.world.regions[i].get();
        if (reg->is_active != 0) {
            cx = reg->castle_x;
            cy = reg->castle_y;
            if ((reg->side == 0 || app.config.debug_flag != 0 ||
                 (app.world.map_flags[(i32)cy * MAP_W + cx] & 8U) != 0) &&
                cx >= app.hud.mini_2d_x && cx <= app.hud.mini_2d_x + 34 &&
                cy + 1 >= app.hud.mini_2d_y && cy <= app.hud.mini_2d_y + 15) {
                sy = (i16)((cy - app.hud.mini_2d_y) * 3);
                sx = (i16)((cx - app.hud.mini_2d_x) * 2);
                if (player_reg == i) {
                    gfx_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 9),  0x75, &app.hud.mini_rect);
                    gfx_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 10), 0x75, &app.hud.mini_rect);
                    gfx_hline_clip((i16)(sx + 0xEB), (i16)(sx + 0xF2), (i16)(sy + 11), 0x75, &app.hud.mini_rect);
                } else {
                    gfx_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 9),  0x75, &app.hud.mini_rect);
                    gfx_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 10), 0x75, &app.hud.mini_rect);
                    gfx_hline_clip((i16)(sx + 0xED), (i16)(sx + 0xF0), (i16)(sy + 11), 0x75, &app.hud.mini_rect);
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

void minimap_draw_2d(GameApp &app)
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

    dst_fb = app.hud.mini_rect.fb;

    app.hud.mini_2d_x = (i16)(app.world.map_seed_y - 17);
    app.hud.mini_2d_y = (i16)(app.world.map_seed_x - 8);
    if (app.hud.mini_2d_x < 0) {
        app.hud.mini_2d_x = 0;
    }
    if (app.hud.mini_2d_y < 0) {
        app.hud.mini_2d_y = 0;
    }
    if (app.hud.mini_2d_x + 34 > 146) {
        app.hud.mini_2d_x = 112;
    }
    if (app.hud.mini_2d_y + 15 > 58) {
        app.hud.mini_2d_y = 43;
    }

    py = 7;
    for (row = 0; row < 16; row++) {
        i16 my = (i16)(app.hud.mini_2d_y + row);
        px = 0xEF;
        elev_top = app.world.map_elev.data() + (i32)my * MAP_W + app.hud.mini_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = app.world.map_flags.data() + (i32)my * MAP_W + app.hud.mini_2d_x;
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

    minimap_draw_castles(app);

    bx = (i16)((app.world.map_seed_y - app.hud.mini_2d_x) * 2 + 0xEA);
    by = (i16)((app.world.map_seed_x - app.hud.mini_2d_y) * 3 + 8);
    gfx_hline_clip(bx, (i16)(bx + 9), by,     0xE0, &app.hud.mini_rect);
    gfx_hline_clip(bx, (i16)(bx + 9), (i16)(by + 4), 0xE0, &app.hud.mini_rect);
    geom_fill_rect(bx,     by, bx,     (i16)(by + 4), 0xE0, &app.hud.mini_rect);
    geom_fill_rect((i16)(bx + 9), by, (i16)(bx + 9), (i16)(by + 4), 0xE0, &app.hud.mini_rect);

    minimap_draw_units(app);
}

void render2d_draw_overview_tile(GameApp &app, i16 dx, i16 dy)
{
    i16 px = (i16)(dx * 2 + 12);
    i16 py = (i16)(dy * 3 + 7);
    i16 e_bl = render2d_get_elev(app, dx, (i16)(dy + 1));
    i16 e_tl = render2d_get_elev(app, dx, dy);
    i16 e_br = render2d_get_elev(app, (i16)(dx + 1), (i16)(dy + 1));
    i16 e_tr = render2d_get_elev(app, (i16)(dx + 1), dy);
    u16 fl   = render2d_get_flags(app, dx, dy);
    u8 c;

    if ((fl & 4U) != 0) {
        c = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_bl, (u8)fl, 1);
        gfx_hline_clip(px, (i16)(px + 1), py,     c, &app.hud.view_rect);
        gfx_hline_clip(px, px,            (i16)(py + 1), c, &app.hud.view_rect);

        c = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tr, (u8)fl, 2);
        gfx_hline_clip((i16)(px + 1), (i16)(px + 1), (i16)(py + 1), c, &app.hud.view_rect);
        gfx_hline_clip(px,            (i16)(px + 1), (i16)(py + 2), c, &app.hud.view_rect);
    } else {
        c = render3d_shade_tri((u8)e_tl, (u8)e_tr, (u8)e_br, (u8)fl, 2);
        gfx_hline_clip(px,            (i16)(px + 1), py,     c, &app.hud.view_rect);
        gfx_hline_clip((i16)(px + 1), (i16)(px + 1), (i16)(py + 1), c, &app.hud.view_rect);

        c = render3d_shade_tri((u8)e_bl, (u8)e_br, (u8)e_tl, (u8)fl, 1);
        gfx_hline_clip(px, px,            (i16)(py + 1), c, &app.hud.view_rect);
        gfx_hline_clip(px, (i16)(px + 1), (i16)(py + 2), c, &app.hud.view_rect);
    }
}

void render2d_draw_overview_units(GameApp &app)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    if (app.hud.unit_filter_mode != -1) {
        render2d_draw_overview_units_filtered(app);
        return;
    }

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             app.config.debug_flag != 0 ||
             (app.world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            ux >= app.hud.view_2d_x && ux <= app.hud.view_2d_x + 105 &&
            uy >= app.hud.view_2d_y && uy <= app.hud.view_2d_y + 47) {
            sy = (i16)((uy - app.hud.view_2d_y) * 3 + 7);
            sx = (i16)((ux - app.hud.view_2d_x) * 2 + 12);
            col = render2d_get_pixel(sx, sy, &app.hud.view_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &app.hud.view_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &app.hud.view_rect);
        }
    }
}

u8 render2d_unit_matches_filter(GameApp &app, i16 unit_idx)
{
    Unit *u = &app.world.units[unit_idx];

    if (app.hud.unit_filter_mode != -2) {
        if (u->level < kUnitLvlMin[(u8)app.hud.unit_filter_mode] ||
            u->level > kUnitLvlMax[(u8)app.hud.unit_filter_mode]) {
            return 0;
        }
    }

    if (app.hud.unit_filter_reg == -1) {
        return (u8)(kUnitDefs[u->unit_type].side == 0);
    }
    return (u8)((i8)u->region_idx == app.hud.unit_filter_reg);
}

void render2d_draw_overview_units_filtered(GameApp &app)
{
    u16 i;
    i16 ux, uy;
    i16 sx, sy;
    i16 unit_type;
    u8 col;
    Unit *u;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        ux = u->x;
        uy = (i16)(u->y + 1);
        unit_type = (i16)u->unit_type;

        if ((u->in_combat != 0 || kUnitDefs[unit_type].side == 0 ||
             app.config.debug_flag != 0 ||
             (app.world.map_flags[(i32)(uy - 1) * MAP_W + ux] & 8U) != 0) &&
            render2d_unit_matches_filter(app, (i16)i) != 0 &&
            ux >= app.hud.view_2d_x && ux <= app.hud.view_2d_x + 105 &&
            uy >= app.hud.view_2d_y && uy <= app.hud.view_2d_y + 47) {
            sy = (i16)((uy - app.hud.view_2d_y) * 3 + 7);
            sx = (i16)((ux - app.hud.view_2d_x) * 2 + 12);
            col = render2d_get_pixel(sx, sy, &app.hud.view_rect);

            if (u->in_combat != 0) {
                col = 0xEF;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0) {
                col = 0xEB;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
                col = 0xEE;
            } else if (col != 0xEF && col != 0xEE && col != 0xEB) {
                if (kUnitDefs[u->unit_type].side != 0) {
                    col = 0xEA;
                } else {
                    col = 0xFF;
                }
            }
            gfx_hline_clip(sx, sx, sy, col, &app.hud.view_rect);
            gfx_hline_clip((i16)(sx + 1), (i16)(sx + 1), sy, 0xEC, &app.hud.view_rect);
        }
    }
}

void render2d_draw_overview_castles(GameApp &app)
{
    u8 player_reg;
    u8 i;
    i16 cx, cy;
    i16 sx, sy;
    Region *reg;

    if (app.hud.bldg_filter_type != -1) {
        return;
    }

    player_reg = kingdom_find_player_region(app.engine);
    for (i = 0; i < app.world.region_count; i++) {
        reg = app.world.regions[i].get();
        if (reg->is_active != 0) {
            cx = reg->castle_x;
            cy = reg->castle_y;
            if ((reg->side == 0 || app.config.debug_flag != 0 ||
                 (app.world.map_flags[(i32)cy * MAP_W + cx] & 8U) != 0) &&
                cx >= app.hud.view_2d_x && cx <= app.hud.view_2d_x + 105 &&
                cy >= app.hud.view_2d_y && cy <= app.hud.view_2d_y + 47) {
                sy = (i16)((cy - app.hud.view_2d_y) * 3);
                sx = (i16)((cx - app.hud.view_2d_x) * 2);
                if (player_reg == i) {
                    gfx_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 9),  0x75, &app.hud.view_rect);
                    gfx_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 10), 0x75, &app.hud.view_rect);
                    gfx_hline_clip((i16)(sx + 8),  (i16)(sx + 15), (i16)(sy + 11), 0x75, &app.hud.view_rect);
                } else {
                    gfx_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 9),  0x75, &app.hud.view_rect);
                    gfx_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 10), 0x75, &app.hud.view_rect);
                    gfx_hline_clip((i16)(sx + 10), (i16)(sx + 13), (i16)(sy + 11), 0x75, &app.hud.view_rect);
                }
            }
        }
    }
}

void render2d_draw_overview_map(GameApp &app)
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

    app.hud.view_2d_x = (i16)(app.world.map_seed_y - 53);
    app.hud.view_2d_y = (i16)(app.world.map_seed_x - 24);
    if (app.hud.view_2d_x < 0) {
        app.hud.view_2d_x = 0;
    }
    if (app.hud.view_2d_y < 0) {
        app.hud.view_2d_y = 0;
    }
    if (app.hud.view_2d_x + 105 > 146) {
        app.hud.view_2d_x = 41;
    }
    if (app.hud.view_2d_y + 47 > 58) {
        app.hud.view_2d_y = 11;
    }

    dst_fb = app.hud.view_rect.fb;
    py = 7;
    for (row = 0; row < 48; row++) {
        i16 my = (i16)(app.hud.view_2d_y + row);
        px = 12;
        elev_top = app.world.map_elev.data() + (i32)my * MAP_W + app.hud.view_2d_x;
        elev_bot = elev_top + MAP_W;
        fl_cur   = app.world.map_flags.data() + (i32)my * MAP_W + app.hud.view_2d_x;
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
        render2d_draw_overview_tile(app, 105, row);
        py = (i16)(py + 3);
    }

    render2d_draw_overview_castles(app);
    render2d_draw_overview_bldgs(app);

    bx = (i16)((app.world.map_seed_y - app.hud.view_2d_x) * 2 + 7);
    by = (i16)((app.world.map_seed_x - app.hud.view_2d_y) * 3 + 8);
    gfx_hline_clip(bx, (i16)(bx + 9), by,     0xE0, &app.hud.view_rect);
    gfx_hline_clip(bx, (i16)(bx + 9), (i16)(by + 4), 0xE0, &app.hud.view_rect);
    geom_fill_rect(bx,     by, bx,     (i16)(by + 4), 0xE0, &app.hud.view_rect);
    geom_fill_rect((i16)(bx + 9), by, (i16)(bx + 9), (i16)(by + 4), 0xE0, &app.hud.view_rect);

    render2d_draw_overview_units(app);

    saved_fb = app.hud.vga_fb;
    app.hud.vga_fb = app.hud.view_rect.fb;
    app.hud.text_x = 0x00B6;
    app.hud.text_y = 10;
    if (app.config.suppress_msgs == 0) {
        font_draw_line(app, 
            AssetStore::sprintf(coord_buf, "(%d, %d)",
                               (int)offscreen_tile_to_map_x(app.world.map_seed_y),
                               (int)app.world.map_seed_x),
            app.assets.font_2, 0x13F, 0xE0);
    }
    app.hud.vga_fb = saved_fb;
}

void render2d_click_overview(GameApp &app, i16 x, i16 y, i16 btn)
{
    i16 nx = (i16)((app.hud.view_2d_x + x + 2) & ~3);
    i16 ny = (i16)((y - 2) / 3 + app.hud.view_2d_y);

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

    if (btn != 0 || app.world.map_seed_y != nx || app.world.map_seed_x != ny) {
        sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
        app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
        orders_flush_cur_tile(app.engine);
        app.battle.view_ents_synced = 0;
        app.world.map_seed_x = ny;
        app.world.map_seed_y = nx;
        view_rebuild_screen(app, 1);
    }
}

void minimap_click(GameApp &app, i16 x, i16 y, i16 btn)
{
    i16 nx = (i16)((app.hud.mini_2d_x + x + 2) & ~3);
    i16 ny = (i16)((y - 2) / 3 + app.hud.mini_2d_y);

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

    if (btn != 0 || app.world.map_seed_y != nx || app.world.map_seed_x != ny) {
        sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
        app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
        orders_flush_cur_tile(app.engine);
        app.battle.view_ents_synced = 0;
        app.world.map_seed_x = ny;
        app.world.map_seed_y = nx;
        view_rebuild_screen(app, 1);
    }
}

void minimap_refresh_2d(GameApp &app)
{
    u8 cursor_free = (u8)(app.cursor.busy == 0);

    app.hud.mini_rect.fb = app.hud.combat_msg_fb;
    if (cursor_free) {
        app.cursor.hide(&app.hud.mini_rect);
    }
    minimap_draw_2d(app);
    if (cursor_free) {
        app.cursor.show(&app.hud.mini_rect);
    }
    render3d_copy_rect(app, &app.hud.mini_rect);
    if (cursor_free) {
        app.cursor.flush();
    }
    app.hud.mini_rect.fb = app.screen_fb();
}

void render2d_draw_overview_bldgs(GameApp &app)
{
    u16 i;
    u8 reg_idx;
    u8 bldg_id;
    i16 bx, by;
    i16 sx, sy, w;
    TileDef *td;

    if (app.hud.bldg_filter_type == -1) {
        return;
    }

    for (i = 0xF8; i < app.world.tile_def_count; i++) {
        td = &app.world.tile_defs[i];
        reg_idx = td->region_idx;
        if (reg_idx != 0xFF &&
            app.world.regions[reg_idx]->side == 0 &&
            ((i8)reg_idx == app.hud.bldg_filter_reg || app.hud.bldg_filter_reg == -1)) {
            bx = td->x;
            by = td->y;
            bldg_id = td->bldg_id;
            if (((app.hud.bldg_filter_type == -2 && td->condition < 8) ||
                 (i8)kBldgDefs[bldg_id].group_id == app.hud.bldg_filter_type) &&
                bx >= app.hud.view_2d_x && bx <= app.hud.view_2d_x + 105 &&
                by >= app.hud.view_2d_y && by <= app.hud.view_2d_y + 47) {
                sy = (i16)((by - app.hud.view_2d_y) * 3);
                sx = (i16)((bx - app.hud.view_2d_x) * 2 + 12);
                w  = (i16)((i16)kBldgDefs[bldg_id].width_tiles * 2 - 1);
                gfx_hline_clip(sx, (i16)(sx + w), (i16)(sy + 9),  0x75, &app.hud.view_rect);
                gfx_hline_clip(sx, (i16)(sx + w), (i16)(sy + 10), 0x75, &app.hud.view_rect);
                gfx_hline_clip(sx, (i16)(sx + w), (i16)(sy + 11), 0x75, &app.hud.view_rect);
            }
        }
    }
}

} // namespace stronghold
