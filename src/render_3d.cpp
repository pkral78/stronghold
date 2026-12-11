/*
 * render_3d.c: 3D isometric terrain, building & minimap renderer and slope queries.
 */

#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

/*
 * Return signed terrain elevation at relative offset (dx, dy) from camera.
 */
i16 render3d_rel_elev(GameApp &app, i16 dx, i16 dy)
{
    i16 mx = (i16)(dx + app.world.map_seed_y);
    i16 my = (i16)(app.world.map_seed_x - dy);

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        return (i16)app.world.map_elev[(i32)my * 148 + (i32)mx];
    }
    return 0;
}

/*
 * Return low terrain flag byte at relative offset (dx, dy) from camera (3 = OOB/water).
 */
u8 render3d_rel_flags(GameApp &app, i16 dx, i16 dy)
{
    i16 mx = (i16)(dx + app.world.map_seed_y);
    i16 my = (i16)(app.world.map_seed_x - dy);

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        return (u8)(app.world.map_flags[(i32)my * 148 + (i32)mx] & 0xFFU);
    }
    return 3;
}

/*
 * Project relative elevation at (dx, dy) into perspective Y offset and store raw height.
 */
i16 render3d_proj_elev(GameApp &app, i16 dx, i16 dy, i16 *raw_elev)
{
    i16 h;

    *raw_elev = render3d_rel_elev(app, dx, dy);
    h = (i16)((*raw_elev - app.hud.cam_base_elev) * 3);
    if (h < 0) {
        return (i16)(((i32)h * (i32)HudState::kElevScale[dy + 1]) / 16);
    }
    return (i16)(((i32)h * (i32)HudState::kElevScale[dy + 1]) >> 4);
}

/*
 * Return building ID at relative offset (dx, dy) and stash construction stage.
 */
u8 render3d_rel_bldg(GameApp &app, i16 dx, i16 dy)
{
    i16 mx = (i16)(dx + app.world.map_seed_y);
    i16 my = (i16)(app.world.map_seed_x - dy);
    u16 tile_idx;

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        tile_idx = app.world.map_objs[(i32)mx * 60 + (i32)my];
        app.world.tile_bldg_stage = (u16)app.world.tile_defs[tile_idx].condition;
        return app.world.tile_defs[tile_idx].bldg_id;
    }
    return 0;
}

/*
 * Compute baseline camera elevation from the foreground row so terrain stays in frame.
 */
void render3d_calc_cam_elev(GameApp &app)
{
    i16 raw;
    i16 min_h;
    i16 max_h;
    i16 h;

    app.hud.cam_base_elev = 0;
    min_h = render3d_proj_elev(app, -1, -1, &raw);
    max_h = min_h;

    h = render3d_proj_elev(app, 0, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = render3d_proj_elev(app, 1, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = render3d_proj_elev(app, 2, -1, &raw);
    if (h < min_h) min_h = h;

    h = render3d_proj_elev(app, -2, -1, &raw);
    if (h < min_h) min_h = h;

    if (max_h - min_h > 90) {
        min_h = (i16)(max_h - 90);
    }
    app.hud.cam_base_elev = (i16)(min_h / 3);
}

/*
 * Redraw whichever 2D map panel is currently active plus the bottom status bar.
 */
void render3d_draw_2d_views(GameApp &app)
{
    if (!app.hud.map_overlay_mode) {
        minimap_draw_2d(app);
    } else {
        render2d_draw_overview_map(app);
    }
    sim_refresh_bottom_bar(app);
}

/*
 * Copy an offscreen rectangle rect to g_screen_fb and present it.
 */
void render3d_copy_rect(GameApp &app, RectBuf *rect)
{
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, rect->fb, app.screen_fb());
    app.plat.video.present_rect(rect->x1, rect->y1, rect->x2, rect->y2);
}

/*
 * Capture a rectangle from g_screen_fb into rect->fb while protecting cursor.
 */
void render3d_capture_rect(GameApp &app, RectBuf *rect)
{
    u8 *dst_fb = rect->fb;

    rect->fb = app.screen_fb();
    app.cursor.hide(rect);
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, app.screen_fb(), dst_fb);
    app.cursor.show(rect);
    rect->fb = dst_fb;
}

/*
 * Offscreen-render and sync the 2D overview and/or minimap panels.
 */
void render3d_refresh_2d_views(GameApp &app)
{
    u8 *fb;

    fb = (u8 *)app.assets.alloc(0xFA0FUL);

    if (app.hud.map_overlay_mode) {
        app.hud.view_rect.fb = fb;
        app.cursor.hide(&app.hud.view_rect);
        render2d_draw_overview_map(app);
        app.cursor.show(&app.hud.view_rect);
        render3d_copy_rect(app, &app.hud.view_rect);
        app.cursor.flush();
        app.hud.view_rect.fb = app.screen_fb();
    }

    if (!app.hud.map_overlay_mode || !hud_can_toggle_view(app)) {
        app.hud.mini_rect.fb = fb;
        app.cursor.hide(&app.hud.mini_rect);
        minimap_draw_2d(app);
        app.cursor.show(&app.hud.mini_rect);
        render3d_copy_rect(app, &app.hud.mini_rect);
        app.cursor.flush();
        app.hud.mini_rect.fb = app.screen_fb();
    }

    app.assets.free(fb);
    sim_refresh_bottom_bar(app);
}

/*
 * Return terrain triangle color (water 0xE2 if masked, else slope shader A).
 */
u8 render3d_shade_tri(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask)
{
    if (flags & mask) {
        return 0xE2;
    }
    return gfx_slope_shade_a(e1, e2, e3);
}

/*
 * Return foreground cliff triangle color (water 0xE2 if masked, else slope shader B).
 */
u8 render3d_shade_cliff(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask)
{
    if (flags & mask) {
        return 0xE2;
    }
    return gfx_slope_shade_b(e1, e2, e3);
}

/*
 * Render the foreground cutaway skirt, buildable ridge edge highlight, and front posts.
 */
void render3d_draw_foreground(GameApp &app, RectBuf *clip)
{
    i16 sq;
    i16 col;
    i16 raw_l;
    i16 raw_r;
    i16 elev_fl;
    i16 elev_fr;
    i16 py_l;
    i16 py_r;
    u8 flags;
    u8 col1;
    u8 col2;
    i16 bldg;

    for (sq = (i16)app.hud.proj_row_start[0]; sq < (i16)app.hud.proj_row_end[0]; sq++) {
        if (app.hud.proj_sq_x2[sq] > 11 && app.hud.proj_sq_x1[sq] < 223) {
            col = app.hud.proj_sq_col[sq];
            elev_fl = render3d_rel_elev(app, col, -2);
            elev_fr = render3d_rel_elev(app, (i16)(col + 1), -2);
            py_l = render3d_proj_elev(app, col, -1, &raw_l);
            py_r = render3d_proj_elev(app, (i16)(col + 1), -1, &raw_r);
            flags = render3d_rel_flags(app, col, -1);

            if ((flags & 4U) == 0) {
                col1 = render3d_shade_cliff((u8)raw_l, (u8)raw_r, (u8)elev_fr, flags, 2);
                geom_fill_triangle(app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[0] - py_l),
                                    app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[0] - py_r),
                                    app.hud.proj_sq_x2[sq], 150, col1, clip);
                col2 = render3d_shade_cliff((u8)elev_fl, (u8)elev_fr, (u8)raw_l, flags, 1);
                geom_fill_triangle(app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[0] - py_l),
                                    app.hud.proj_sq_x1[sq], 150,
                                    app.hud.proj_sq_x2[sq], 150, col2, clip);
            } else {
                col1 = render3d_shade_cliff((u8)raw_l, (u8)raw_r, (u8)elev_fl, flags, 1);
                geom_fill_triangle(app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[0] - py_l),
                                    app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[0] - py_r),
                                    app.hud.proj_sq_x1[sq], 150, col1, clip);
                col2 = render3d_shade_cliff((u8)elev_fl, (u8)elev_fr, (u8)raw_r, flags, 2);
                geom_fill_triangle(app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[0] - py_r),
                                    app.hud.proj_sq_x1[sq], 150,
                                    app.hud.proj_sq_x2[sq], 150, col2, clip);
            }

            if (render3d_tile_flat(app, (i16)(col + app.world.map_seed_y), app.world.map_seed_x)) {
                geom_draw_line(app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[0] - py_l),
                                app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[0] - py_r),
                                (u8)(col1 - 2), clip);
                geom_draw_line(app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[0] - py_l + 1),
                                app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[0] - py_r + 1),
                                (u8)(col1 - 1), clip);
            }
        }
    }

    for (sq = (i16)app.hud.proj_row_start[0]; sq < (i16)app.hud.proj_row_end[0]; sq++) {
        col = app.hud.proj_sq_col[sq];
        bldg = (i16)render3d_rel_bldg(app, col, 0);
        if (bldg != 0) {
            py_l = render3d_proj_elev(app, col, -1, &raw_l);
            if (kBldgDefs[bldg].wall_flags & 2U) {
                sprite_blit_column(app, app.assets.bldg_sprites_a[bldg][1],
                                  app.hud.proj_sq_x1[sq],
                                  (i16)((i16)HudState::kProjYTbl[0] - py_l), 16,
                                  99, 16, clip);
                unit_block_ent_col(app, (u16)(app.hud.proj_sq_x1[sq] - 12));
            }
        }
    }
}

/*
 * Draw foreground row front-facing wall facades on top of entities.
 */
void render3d_draw_front_walls(GameApp &app, RectBuf *clip)
{
    i16 sq;
    i16 col;
    i16 bldg;

    for (sq = (i16)app.hud.proj_row_start[0]; sq < (i16)app.hud.proj_row_end[0]; sq++) {
        col = app.hud.proj_sq_col[sq];
        if (col + 47 > 11 && col < 223) {
            bldg = (i16)render3d_rel_bldg(app, col, 0);
            if (kBldgDefs[bldg].wall_flags & 5U) {
                sprite_blit(app, app.assets.bldg_sprites_a[bldg][2],
                           app.hud.proj_sq_x1[sq], 144, clip, 16, 0);
            }
        }
    }
}

/*
 * Full 3D isometric scene renderer: sky, 9 terrain rows, buildings, walls,
 * foliage, foreground cliff, g_terrain_y[] horizon table, coords, and entities.
 */
void render3d_render_scene(GameApp &app)
{
    char coord_buf[81];
    u8 pass;
    i16 span_w;
    i16 dy_slope;
    i16 base_y;
    i16 sx;
    u16 tri_col;
    i16 avg_y;
    i16 col;
    i16 raw_br, raw_bl, raw_tr, raw_tl;
    i16 py_br, py_bl, py_tr, py_tl;
    i16 py_r, py_l;
    u8 scales[6];
    i16 sky_off;
    u16 bias;
    i16 bldg;
    u8 flags;
    i16 k;
    u8 *saved_fb;
    i16 row;
    i16 sq;
    i16 min_b;
    i16 sky_idx;
    u16 side;

    memcpy(scales, HudState::kRowScales.data(), 6);

    if (app.hud.map_overlay_mode) {
        render3d_render_mini_3d(app);
        render2d_draw_overview_map(app);
        sim_refresh_bottom_bar(app);
        return;
    }

    minimap_draw_2d(app);
    render3d_calc_cam_elev(app);
    build_refresh_sprites(app);

    app.config.sub_err = 0x24;
    if (app.config.debug_flag) {
        printf("%d \r", 0x24);
    }

    /* Parallax sky banner */
    sky_off = (i16)(app.world.map_seed_y >> 2);
    sky_idx = (i16)(((i16)app.world.season_idx + (i16)app.world.cur_season) * 2);
    if (0x14B - sky_off > 11) {
        sprite_blit(app, app.assets.sky_banners[sky_idx], (i16)(12 - sky_off), 7, &app.hud.view_rect, 16, 0);
    }
    if (0x14C - sky_off < 223) {
        sprite_blit(app, app.assets.sky_banners[sky_idx + 1], (i16)(0x14C - sky_off), 7, &app.hud.view_rect, 16, 0);
    }
    gfx_fill_rect(12, 67, 222, 86, 0xF0, app.hud.view_rect.fb);

    app.config.sub_err = 0x53;
    if (app.config.debug_flag) {
        printf("%d \r", 0x53);
    }

    /* Back-to-front painter's loop across 9 perspective rows (8..0) */
    for (row = 8; row >= 0; row--) {
        for (sq = (i16)app.hud.proj_row_start[row]; sq < (i16)app.hud.proj_row_end[row]; sq++) {
            col = app.hud.proj_sq_col[sq];
            py_tl = render3d_proj_elev(app, col, (i16)(row - 1), &raw_tl);
            py_tr = render3d_proj_elev(app, (i16)(col + 1), (i16)(row - 1), &raw_tr);
            py_bl = render3d_proj_elev(app, col, row, &raw_bl);
            py_br = render3d_proj_elev(app, (i16)(col + 1), row, &raw_br);
            flags = render3d_rel_flags(app, col, row);

            if ((flags & 4U) == 0) {
                if (col < 0) {
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(app.hud.proj_sq_y1[sq], (i16)(app.hud.proj_y_bot[row] - py_bl),
                                        app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                        app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                        tri_col, &app.hud.view_rect);
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(app.hud.proj_sq_y1[sq], (i16)(app.hud.proj_y_bot[row] - py_bl),
                                        app.hud.proj_sq_y2[sq], (i16)(app.hud.proj_y_bot[row] - py_br),
                                        app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                        tri_col, &app.hud.view_rect);
                } else {
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(app.hud.proj_sq_y1[sq], (i16)(app.hud.proj_y_bot[row] - py_bl),
                                        app.hud.proj_sq_y2[sq], (i16)(app.hud.proj_y_bot[row] - py_br),
                                        app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                        tri_col, &app.hud.view_rect);
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(app.hud.proj_sq_y1[sq], (i16)(app.hud.proj_y_bot[row] - py_bl),
                                        app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                        app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                        tri_col, &app.hud.view_rect);
                }
            } else {
                if (col < 0) {
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(app.hud.proj_sq_y1[sq], (i16)(app.hud.proj_y_bot[row] - py_bl),
                                        app.hud.proj_sq_y2[sq], (i16)(app.hud.proj_y_bot[row] - py_br),
                                        app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                        tri_col, &app.hud.view_rect);
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(app.hud.proj_sq_y2[sq], (i16)(app.hud.proj_y_bot[row] - py_br),
                                        app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                        app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                        tri_col, &app.hud.view_rect);
                } else {
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(app.hud.proj_sq_y2[sq], (i16)(app.hud.proj_y_bot[row] - py_br),
                                        app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                        app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                        tri_col, &app.hud.view_rect);
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(app.hud.proj_sq_y1[sq], (i16)(app.hud.proj_y_bot[row] - py_bl),
                                        app.hud.proj_sq_y2[sq], (i16)(app.hud.proj_y_bot[row] - py_br),
                                        app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                        tri_col, &app.hud.view_rect);
                }
            }
        }

        /* Buildings, walls & foliage on rows 5..0 (2 passes: ground layer then structures) */
        if (row < 6) {
            for (pass = 0; pass < 2; pass++) {
                for (sq = (i16)app.hud.proj_row_start[row]; sq < (i16)app.hud.proj_row_end[row]; sq++) {
                    col = app.hud.proj_sq_col[sq];
                    bldg = (i16)render3d_rel_bldg(app, col, row);
                    app.config.sub_err = 0x37;
                    if (app.config.debug_flag) {
                        printf("%d \r", 0x37);
                    }
                    if (bldg >= 248) {
                        printf("Bad House # %d \r", (int)bldg);
                        (void)app.plat.input.getkey();
                        continue;
                    }
                    if (bldg == 0) {
                        continue;
                    }
                    if (!((pass == 0 && (kBldgDefs[bldg].flags & to_raw(BldgFlag::GroundLayer))) ||
                          (pass != 0 && !(kBldgDefs[bldg].flags & to_raw(BldgFlag::GroundLayer))))) {
                        continue;
                    }

                    if (kBldgDefs[bldg].width_tiles < 2) {
                        py_tl = render3d_proj_elev(app, col, (i16)(row - 1), &raw_tl);
                        py_bl = render3d_proj_elev(app, col, row, &raw_bl);
                        py_tr = render3d_proj_elev(app, (i16)(col + 1), (i16)(row - 1), &raw_tr);
                        py_br = render3d_proj_elev(app, (i16)(col + 1), row, &raw_br);
                    } else if (kBldgDefs[bldg].width_tiles < 3) {
                        py_tl = render3d_proj_elev(app, col, (i16)(row - 1), &raw_tl);
                        py_bl = render3d_proj_elev(app, col, row, &raw_bl);
                        py_tr = render3d_proj_elev(app, (i16)(col + 2), (i16)(row - 1), &raw_tr);
                        py_br = render3d_proj_elev(app, (i16)(col + 2), row, &raw_br);
                    } else {
                        py_tl = render3d_proj_elev(app, (i16)(col + 1), (i16)(row - 1), &raw_tl);
                        py_bl = render3d_proj_elev(app, (i16)(col + 1), row, &raw_bl);
                        py_tr = render3d_proj_elev(app, (i16)(col + 2), (i16)(row - 1), &raw_tr);
                        py_br = render3d_proj_elev(app, (i16)(col + 2), row, &raw_br);
                    }

                    bias = (u16)HudState::kBldgYBias[row];
                    avg_y = (i16)((py_bl + py_tl + py_tr + py_br) >> 2);
                    min_b = (i16)((py_tl - (i16)bias < py_tr - (i16)bias)
                                ? (py_tl - (i16)bias) : (py_tr - (i16)bias));
                    if (avg_y < min_b) {
                        avg_y = min_b;
                    }

                    if (kBldgDefs[bldg].wall_flags == 0) {
                        if ((kBldgDefs[bldg].flags & to_raw(BldgFlag::Tree)) == 0) {
                            side = app.hud.proj_sq_side[sq];
                            if (app.assets.bldg_sprites_b[bldg][side] == NULL ||
                                row > 2 || app.world.tile_bldg_stage > 7) {
                                sprite_blit(app, app.assets.bldg_sprites_a[bldg][side],
                                           app.hud.proj_sq_x1[sq],
                                           (i16)((i16)HudState::kProjYTbl[row] - avg_y),
                                           &app.hud.view_rect, scales[row], 0);
                            } else {
                                sprite_blit(app, app.assets.bldg_sprites_b[bldg][side],
                                           app.hud.proj_sq_x1[sq],
                                           (i16)((i16)HudState::kProjYTbl[row] - avg_y),
                                           &app.hud.view_rect, scales[row], 0);
                                if (app.world.tile_bldg_stage > 1) {
                                    sprite_blit_tinted(app, app.assets.bldg_sprites_a[bldg][side],
                                                      app.hud.proj_sq_x1[sq],
                                                      (i16)((i16)HudState::kProjYTbl[row] - avg_y),
                                                      &app.hud.view_rect, scales[row], 0, 0,
                                                      (u8)((app.world.tile_bldg_stage * 255U) >> 3), 0);
                                }
                            }
                        } else {
                            sprite_blit(app, app.assets.bldg_sprites_a[bldg][app.world.cur_season],
                                       app.hud.proj_sq_x1[sq],
                                       (i16)((i16)HudState::kProjYTbl[row] - avg_y),
                                       &app.hud.view_rect, scales[row], 0);
                        }
                    } else {
                        if (kBldgDefs[bldg].wall_flags & 0x10U) {
                            for (k = 0; k < 6; k++) {
                                sprite_blit_foliage_line(app, 
                                    app.assets.bldg_sprites_a[bldg][1],
                                    app.assets.bldg_sprites_b[bldg][1],
                                    (i16)((app.hud.proj_sq_x1[sq] * (5 - k)) / 5 + (app.hud.proj_sq_x2[sq] * k) / 5),
                                    (i16)((((i16)HudState::kProjYTbl[row] - py_tl) * (5 - k)) / 5 +
                                        (((i16)HudState::kProjYTbl[row] - py_tr) * k) / 5),
                                    scales[row],
                                    (i16)((app.hud.proj_sq_y1[sq] * (5 - k)) / 5 + (app.hud.proj_sq_y2[sq] * k) / 5),
                                    (i16)((((i16)HudState::kProjYTbl[row + 1] - py_bl) * (5 - k)) / 5 +
                                        (((i16)HudState::kProjYTbl[row + 1] - py_br) * k) / 5),
                                    scales[row + 1],
                                    &app.hud.view_rect, (u8)app.world.tile_bldg_stage);
                            }
                        }
                        if (kBldgDefs[bldg].wall_flags & 0x0AU) {
                            if (app.hud.proj_sq_x1[sq] == app.hud.proj_sq_y1[sq]) {
                                sprite_blit_column(app, app.assets.bldg_sprites_a[bldg][1],
                                                  app.hud.proj_sq_x1[sq],
                                                  (i16)((i16)HudState::kProjYTbl[row] - py_tl), scales[row],
                                                  (i16)((i16)HudState::kProjYTbl[row + 1] - py_bl), scales[row + 1],
                                                  &app.hud.view_rect);
                            } else {
                                sprite_blit_slanted(app, app.assets.bldg_sprites_a[bldg][0],
                                                   app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                                   scales[row],
                                                   app.hud.proj_sq_y1[sq], (i16)(app.hud.proj_y_bot[row] - py_bl),
                                                   scales[row + 1],
                                                   &app.hud.view_rect, 0);
                            }
                        }
                        if (kBldgDefs[bldg].wall_flags & 0x08U) {
                            if (app.hud.proj_sq_y2[sq] == app.hud.proj_sq_x2[sq]) {
                                sprite_blit_column(app, app.assets.bldg_sprites_a[bldg][1],
                                                  app.hud.proj_sq_x2[sq],
                                                  (i16)((i16)HudState::kProjYTbl[row] - py_tr), scales[row],
                                                  (i16)((i16)HudState::kProjYTbl[row + 1] - py_br), scales[row + 1],
                                                  &app.hud.view_rect);
                            } else {
                                sprite_blit_slanted(app, app.assets.bldg_sprites_a[bldg][0],
                                                   app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                                   scales[row],
                                                   app.hud.proj_sq_y2[sq], (i16)(app.hud.proj_y_bot[row] - py_br),
                                                   scales[row + 1],
                                                   &app.hud.view_rect, 0);
                            }
                        }
                        if ((kBldgDefs[bldg].wall_flags & 0x04U) ||
                            ((kBldgDefs[bldg].wall_flags & 0x01U) && row != 0)) {
                            sprite_blit_slanted(app, app.assets.bldg_sprites_a[bldg][0],
                                               app.hud.proj_sq_x1[sq], (i16)(app.hud.proj_y_top[row] - py_tl),
                                               scales[row],
                                               app.hud.proj_sq_x2[sq], (i16)(app.hud.proj_y_top[row] - py_tr),
                                               scales[row],
                                               &app.hud.view_rect, 0);
                        }
                    }
                }
            }
        }
    }

    app.config.sub_err = 0x25;
    if (app.config.debug_flag) {
        printf("%d \r", 0x25);
    }

    render3d_draw_foreground(app, &app.hud.view_rect);

    /* Populate per-column ground horizon arrays */
    for (sq = (i16)app.hud.proj_row_start[0]; sq < (i16)app.hud.proj_row_end[0]; sq++) {
        if (app.hud.proj_sq_x2[sq] > 11 && app.hud.proj_sq_x1[sq] < 223) {
            col = app.hud.proj_sq_col[sq];
            py_l = render3d_proj_elev(app, col, -1, &raw_bl);
            py_r = render3d_proj_elev(app, (i16)(col + 1), -1, &raw_br);
            flags = render3d_rel_flags(app, col, -1);
            base_y = (i16)(app.hud.proj_y_top[0] - py_l);
            dy_slope = (i16)(py_l - py_r);
            span_w = (i16)(app.hud.proj_sq_x2[sq] - app.hud.proj_sq_x1[sq]);

            for (sx = app.hud.proj_sq_x1[sq]; sx <= app.hud.proj_sq_x2[sq]; sx++) {
                if (sx > 11 && sx < 223) {
                    app.hud.terrain_y[sx - 12] = (u16)(base_y + ((i32)dy_slope * (i32)(sx - app.hud.proj_sq_x1[sq])) / span_w);
                    app.hud.terrain_slope[sx - 12] = (i16)(-dy_slope);
                    if ((flags & 3U) == 0) {
                        app.hud.terrain_land[sx - 12] = 1;
                    } else {
                        app.hud.terrain_land[sx - 12] = 0;
                    }
                }
            }
        }
    }

    if (app.battle.clear_ents_on_draw) {
        unit_clear_entities(app);
        app.battle.clear_ents_on_draw = 0;
    }

    app.hud.anim_dirty = 1;
    app.config.sub_err = 0x26;
    if (app.config.debug_flag) {
        printf("%d \r", 0x26);
    }

    saved_fb = app.hud.vga_fb;
    app.hud.vga_fb = app.hud.view_rect.fb;
    app.hud.text_x = 0xB6;
    app.hud.text_y = 10;
    if (!app.config.suppress_msgs) {
        font_draw_line(app, 
            AssetStore::sprintf(coord_buf, "(%d, %d)",
                               (int)offscreen_tile_to_map_x(app.world.map_seed_y), (int)app.world.map_seed_x),
            app.assets.font_2, 0x13F, 0xE0);
    }
    app.hud.vga_fb = saved_fb;

    ent_draw_all(app);

    app.config.sub_err = 0x27;
    if (app.config.debug_flag) {
        printf("x:%d y:%d  %x %x %x %x   %x %x %x %x    \r",
               (int)app.world.map_seed_y, (int)app.world.map_seed_x,
               (unsigned)((app.world.map_flags[(i32)app.world.map_seed_x * 148 + app.world.map_seed_y - 2] >> 4) & 0xFU),
               (unsigned)((app.world.map_flags[(i32)app.world.map_seed_x * 148 + app.world.map_seed_y - 1] >> 4) & 0xFU),
               (unsigned)((app.world.map_flags[(i32)app.world.map_seed_x * 148 + app.world.map_seed_y + 0] >> 4) & 0xFU),
               (unsigned)((app.world.map_flags[(i32)app.world.map_seed_x * 148 + app.world.map_seed_y + 1] >> 4) & 0xFU),
               (unsigned)(app.world.map_flags[(i32)(app.world.map_seed_x + 1) * 148 + app.world.map_seed_y - 2] & 3U),
               (unsigned)(app.world.map_flags[(i32)(app.world.map_seed_x + 1) * 148 + app.world.map_seed_y - 1] & 3U),
               (unsigned)(app.world.map_flags[(i32)(app.world.map_seed_x + 1) * 148 + app.world.map_seed_y + 0] & 3U),
               (unsigned)(app.world.map_flags[(i32)(app.world.map_seed_x + 1) * 148 + app.world.map_seed_y + 1] & 3U));
    }

    sim_refresh_bottom_bar(app);
}

/*
 * Offscreen-render and sync both main viewport and minimap with cursor safety.
 */
void render3d_redraw_minimap(GameApp &app)
{
    u8 *fb;

    fb = (u8 *)app.assets.alloc(0xFA0FUL);
    app.hud.view_rect.fb = fb;
    app.hud.mini_rect.fb = fb;

    app.cursor.hide(&app.hud.view_rect);
    app.cursor.hide(&app.hud.mini_rect);
    render3d_render_scene(app);
    app.cursor.show(&app.hud.view_rect);
    render3d_copy_rect(app, &app.hud.view_rect);
    app.cursor.flush();
    app.cursor.show(&app.hud.mini_rect);
    render3d_copy_rect(app, &app.hud.mini_rect);

    app.hud.mini_rect.fb = app.screen_fb();
    app.hud.view_rect.fb = app.screen_fb();
    app.assets.free(fb);
}

/*
 * Offscreen-render and sync only the 3D minimap preview box.
 */
void render3d_redraw_mini_3d(GameApp &app)
{
    u8 *fb;

    fb = (u8 *)app.assets.alloc(0xFA0FUL);
    app.hud.mini_rect.fb = fb;

    app.cursor.hide(&app.hud.mini_rect);
    render3d_render_mini_3d(app);
    app.cursor.show(&app.hud.mini_rect);
    render3d_copy_rect(app, &app.hud.mini_rect);
    app.cursor.flush();

    app.hud.mini_rect.fb = app.screen_fb();
    app.assets.free(fb);
}

/*
 * Offscreen-render and blit both viewports without cursor hide/show wrapper.
 */
void render3d_redraw_scene_raw(GameApp &app)
{
    u8 *fb;

    fb = (u8 *)app.assets.alloc(0xFA0FUL);
    app.hud.view_rect.fb = fb;
    app.hud.mini_rect.fb = fb;

    app.config.sub_err = 0x22;
    render3d_render_scene(app);
    app.config.sub_err = 0x23;

    render3d_copy_rect(app, &app.hud.view_rect);
    render3d_copy_rect(app, &app.hud.mini_rect);

    app.hud.mini_rect.fb = app.screen_fb();
    app.hud.view_rect.fb = app.screen_fb();
    app.assets.free(fb);
}

/*
 * Render the 3-row 3D miniature preview in the top-right minimap box (while in 2D map mode).
 */
void render3d_render_mini_3d(GameApp &app)
{
    u8 scales[6];
    i16 avg_y;
    i16 raw_br, raw_bl;
    i16 raw_tr, raw_tl;
    i16 py_br, py_bl, py_tr, py_tl;
    i16 py_r, py_l;
    i16 bldg;
    i16 sky_off;
    u16 bias;
    i16 row;
    i16 sq;
    i16 col;
    i16 sky_idx;
    i16 min_b;
    u8 flags;
    u8 col1, col2;
    u16 side;

    memcpy(scales, &HudState::kMiniYTbl[4], 6);

    if (!hud_can_toggle_view(app)) {
        minimap_draw_2d(app);
        return;
    }

    sky_off = (i16)((app.world.map_seed_y * 6) >> 6);
    sky_idx = (i16)(((i16)app.world.season_idx + (i16)app.world.cur_season) * 2);
    if (0x166 - sky_off > 0xEE) {
        sprite_blit(app, app.assets.sky_banners[sky_idx], (i16)(0xEF - sky_off), 7, &app.hud.mini_rect, 6, 0);
    }
    if (0x167 - sky_off < 0x135) {
        sprite_blit(app, app.assets.sky_banners[sky_idx + 1], (i16)(0x22F - sky_off), 7, &app.hud.mini_rect, 6, 0);
    }
    gfx_fill_rect(0xEF, 0x1D, 0x134, 0x24, 0xF0, app.hud.mini_rect.fb);

    render3d_calc_cam_elev(app);

    for (row = 2; row >= 0; row--) {
        for (sq = (i16)app.hud.mini_row_start[row]; sq < (i16)app.hud.mini_row_end[row]; sq++) {
            col = app.hud.mini_sq_col[sq];
            py_tl = (i16)(render3d_proj_elev(app, col, (i16)(row - 1), &raw_tl) / 3);
            py_tr = (i16)(render3d_proj_elev(app, (i16)(col + 1), (i16)(row - 1), &raw_tr) / 3);
            py_bl = (i16)(render3d_proj_elev(app, col, row, &raw_bl) / 3);
            py_br = (i16)(render3d_proj_elev(app, (i16)(col + 1), row, &raw_br) / 3);
            flags = render3d_rel_flags(app, col, row);

            if ((flags & 4U) == 0) {
                if (col < 0) {
                    col1 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(app.hud.mini_sq_y1[sq], (i16)(app.hud.mini_y_bot[row] - py_bl),
                                        app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                        app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                        col1, &app.hud.mini_rect);
                    col2 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(app.hud.mini_sq_y1[sq], (i16)(app.hud.mini_y_bot[row] - py_bl),
                                        app.hud.mini_sq_y2[sq], (i16)(app.hud.mini_y_bot[row] - py_br),
                                        app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                        col2, &app.hud.mini_rect);
                } else {
                    col1 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(app.hud.mini_sq_y1[sq], (i16)(app.hud.mini_y_bot[row] - py_bl),
                                        app.hud.mini_sq_y2[sq], (i16)(app.hud.mini_y_bot[row] - py_br),
                                        app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                        col1, &app.hud.mini_rect);
                    col2 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(app.hud.mini_sq_y1[sq], (i16)(app.hud.mini_y_bot[row] - py_bl),
                                        app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                        app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                        col2, &app.hud.mini_rect);
                }
            } else {
                if (col < 0) {
                    col1 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(app.hud.mini_sq_y1[sq], (i16)(app.hud.mini_y_bot[row] - py_bl),
                                        app.hud.mini_sq_y2[sq], (i16)(app.hud.mini_y_bot[row] - py_br),
                                        app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                        col1, &app.hud.mini_rect);
                    col2 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(app.hud.mini_sq_y2[sq], (i16)(app.hud.mini_y_bot[row] - py_br),
                                        app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                        app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                        col2, &app.hud.mini_rect);
                } else {
                    col1 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(app.hud.mini_sq_y2[sq], (i16)(app.hud.mini_y_bot[row] - py_br),
                                        app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                        app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                        col1, &app.hud.mini_rect);
                    col2 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(app.hud.mini_sq_y1[sq], (i16)(app.hud.mini_y_bot[row] - py_bl),
                                        app.hud.mini_sq_y2[sq], (i16)(app.hud.mini_y_bot[row] - py_br),
                                        app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                        col2, &app.hud.mini_rect);
                }
            }
        }

        for (sq = (i16)app.hud.mini_row_start[row]; sq < (i16)app.hud.mini_row_end[row]; sq++) {
            col = app.hud.mini_sq_col[sq];
            bldg = (i16)render3d_rel_bldg(app, col, row);
            if (bldg == 0) {
                continue;
            }
            py_tl = (i16)(render3d_proj_elev(app, col, (i16)(row - 1), &raw_tl) / 3);
            py_bl = (i16)(render3d_proj_elev(app, col, row, &raw_bl) / 3);
            if (kBldgDefs[bldg].width_tiles < 2) {
                py_tr = (i16)(render3d_proj_elev(app, (i16)(col + 1), (i16)(row - 1), &raw_tr) / 3);
                py_br = (i16)(render3d_proj_elev(app, (i16)(col + 1), row, &raw_br) / 3);
            } else if (kBldgDefs[bldg].width_tiles < 3) {
                py_tr = (i16)(render3d_proj_elev(app, (i16)(col + 2), (i16)(row - 1), &raw_tr) / 3);
                py_br = (i16)(render3d_proj_elev(app, (i16)(col + 2), row, &raw_br) / 3);
            } else {
                py_tr = (i16)(render3d_proj_elev(app, (i16)(col + 4), (i16)(row - 1), &raw_tr) / 3);
                py_br = (i16)(render3d_proj_elev(app, (i16)(col + 4), row, &raw_br) / 3);
            }

            avg_y = (i16)((py_bl + py_tl + py_tr + py_br) >> 2);
            bias = (u16)HudState::kBldgYBias[row + 2];
            min_b = (i16)((py_tl - (i16)bias < py_tr - (i16)bias)
                        ? (py_tl - (i16)bias) : (py_tr - (i16)bias));
            if (avg_y < min_b) {
                avg_y = min_b;
            }

            if (kBldgDefs[bldg].wall_flags == 0) {
                if ((kBldgDefs[bldg].flags & to_raw(BldgFlag::Tree)) == 0) {
                    side = app.hud.mini_sq_side[sq];
                    if (app.assets.bldg_sprites_b[bldg][side] == NULL ||
                        row > 1 || app.world.tile_bldg_stage > 7) {
                        sprite_blit(app, app.assets.bldg_sprites_a[bldg][side],
                                   app.hud.mini_sq_x1[sq],
                                   (i16)((i16)HudState::kMiniYTbl[row] - avg_y),
                                   &app.hud.mini_rect, scales[row + 2], 0);
                    } else {
                        sprite_blit(app, app.assets.bldg_sprites_b[bldg][side],
                                   app.hud.mini_sq_x1[sq],
                                   (i16)((i16)HudState::kMiniYTbl[row] - avg_y),
                                   &app.hud.mini_rect, scales[row + 2], 0);
                        if (app.world.tile_bldg_stage > 1) {
                            sprite_blit_tinted(app, app.assets.bldg_sprites_a[bldg][side],
                                              app.hud.mini_sq_x1[sq],
                                              (i16)((i16)HudState::kMiniYTbl[row] - avg_y),
                                              &app.hud.mini_rect, scales[row + 2], 0, 0,
                                              (u8)((app.world.tile_bldg_stage * 255U) >> 3), 0);
                        }
                    }
                } else {
                    sprite_blit(app, app.assets.bldg_sprites_a[bldg][app.world.cur_season],
                               app.hud.mini_sq_x1[sq],
                               (i16)((i16)HudState::kMiniYTbl[row] - avg_y),
                               &app.hud.mini_rect, scales[row + 2], 0);
                }
            } else {
                if (kBldgDefs[bldg].wall_flags & 0x0AU) {
                    if (app.hud.mini_sq_x1[sq] == app.hud.mini_sq_y1[sq]) {
                        sprite_blit_column(app, app.assets.bldg_sprites_a[bldg][1],
                                          app.hud.mini_sq_x1[sq],
                                          (i16)((i16)HudState::kMiniYTbl[row] - py_tl), scales[row + 2],
                                          (i16)((i16)HudState::kMiniYTbl[row + 1] - py_bl), scales[row + 3],
                                          &app.hud.mini_rect);
                    } else {
                        sprite_blit_slanted(app, app.assets.bldg_sprites_a[bldg][0],
                                           app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                           scales[row + 2],
                                           app.hud.mini_sq_y1[sq], (i16)(app.hud.mini_y_bot[row] - py_bl),
                                           scales[row + 3],
                                           &app.hud.mini_rect, 0);
                    }
                }
                if (kBldgDefs[bldg].wall_flags & 0x08U) {
                    if (app.hud.mini_sq_y2[sq] == app.hud.mini_sq_x2[sq]) {
                        sprite_blit_column(app, app.assets.bldg_sprites_a[bldg][1],
                                          app.hud.mini_sq_x2[sq],
                                          (i16)((i16)HudState::kMiniYTbl[row] - py_tr), scales[row + 2],
                                          (i16)((i16)HudState::kMiniYTbl[row + 1] - py_br), scales[row + 3],
                                          &app.hud.mini_rect);
                    } else {
                        sprite_blit_slanted(app, app.assets.bldg_sprites_a[bldg][0],
                                           app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                           scales[row + 2],
                                           app.hud.mini_sq_y2[sq], (i16)(app.hud.mini_y_bot[row] - py_br),
                                           scales[row + 3],
                                           &app.hud.mini_rect, 0);
                    }
                }
                if ((kBldgDefs[bldg].wall_flags & 0x04U) ||
                    ((kBldgDefs[bldg].wall_flags & 0x01U) && row != 0)) {
                    sprite_blit_slanted(app, app.assets.bldg_sprites_a[bldg][0],
                                       app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[row] - py_tl),
                                       scales[row + 2],
                                       app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[row] - py_tr),
                                       scales[row + 2],
                                       &app.hud.mini_rect, 0);
                }
            }
        }
    }

    /* Minimap foreground cliff skirt */
    for (sq = (i16)app.hud.mini_row_start[0]; sq < (i16)app.hud.mini_row_end[0]; sq++) {
        if (app.hud.mini_sq_x2[sq] > 0xEE && app.hud.mini_sq_x1[sq] < 0x135) {
            col = app.hud.mini_sq_col[sq];
            raw_tl = render3d_rel_elev(app, col, -2);
            raw_tr = render3d_rel_elev(app, (i16)(col + 1), -2);
            py_l = (i16)(render3d_proj_elev(app, col, -1, &raw_bl) / 3);
            py_r = (i16)(render3d_proj_elev(app, (i16)(col + 1), -1, &raw_br) / 3);
            flags = render3d_rel_flags(app, col, -1);

            if ((flags & 4U) == 0) {
                col1 = render3d_shade_cliff((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                geom_fill_triangle(app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[0] - py_l),
                                    app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[0] - py_r),
                                    app.hud.mini_sq_x2[sq], 0x36, col1, &app.hud.mini_rect);
                col2 = render3d_shade_cliff((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                geom_fill_triangle(app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[0] - py_l),
                                    app.hud.mini_sq_x1[sq], 0x36,
                                    app.hud.mini_sq_x2[sq], 0x36, col2, &app.hud.mini_rect);
            } else {
                col1 = render3d_shade_cliff((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                geom_fill_triangle(app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[0] - py_l),
                                    app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[0] - py_r),
                                    app.hud.mini_sq_x1[sq], 0x36, col1, &app.hud.mini_rect);
                col2 = render3d_shade_cliff((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                geom_fill_triangle(app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[0] - py_r),
                                    app.hud.mini_sq_x1[sq], 0x36,
                                    app.hud.mini_sq_x2[sq], 0x36, col2, &app.hud.mini_rect);
            }

            if (render3d_tile_flat(app, (i16)(col + app.world.map_seed_y), app.world.map_seed_x)) {
                geom_draw_line(app.hud.mini_sq_x1[sq], (i16)(app.hud.mini_y_top[0] - py_l),
                                app.hud.mini_sq_x2[sq], (i16)(app.hud.mini_y_top[0] - py_r),
                                (u8)(col1 - 1), &app.hud.mini_rect);
            }
        }
    }

    for (sq = (i16)app.hud.mini_row_start[0]; sq < (i16)app.hud.mini_row_end[0]; sq++) {
        col = app.hud.mini_sq_col[sq];
        bldg = (i16)render3d_rel_bldg(app, col, 0);
        if (kBldgDefs[bldg].wall_flags & 2U) {
            py_l = (i16)(render3d_proj_elev(app, col, -1, &raw_bl) / 3);
            sprite_blit_column(app, app.assets.bldg_sprites_a[bldg][1],
                              app.hud.mini_sq_x1[sq],
                              (i16)((i16)HudState::kMiniYTbl[0] - py_l), 6,
                              0x27, 6, &app.hud.mini_rect);
        }
        if (kBldgDefs[bldg].wall_flags & 1U) {
            sprite_blit(app, app.assets.bldg_sprites_a[bldg][2],
                       app.hud.mini_sq_x1[sq], 0x33, &app.hud.mini_rect, scales[2], 0);
        }
    }
}

/*
 * Return 1 if tile (x, y) is dry land with front-edge elevation difference < 9.
 */
u8 render3d_tile_flat(GameApp &app, i16 x, i16 y)
{
    i16 e1, e2;
    i16 lo, hi;

    if (x < 0 || y < 0 || x + 1 > 147 || y + 1 > 59) {
        app.world.flat_fail_reason = 2;
        return 0;
    }

    if ((app.world.map_flags[(i32)y * 148 + (i32)x] & 3U) == 0 &&
        (app.world.map_flags[(i32)(y + 1) * 148 + (i32)x] & 3U) == 0) {
        e1 = (i16)app.world.map_elev[(i32)(y + 1) * 148 + (i32)x];
        e2 = (i16)app.world.map_elev[(i32)(y + 1) * 148 + (i32)x + 1];
        lo = (e2 < e1) ? e2 : e1;
        hi = (e2 > e1) ? e2 : e1;
        if (hi - lo < 9) {
            app.world.flat_fail_reason = 3;
            return 1;
        }
        return 0;
    }

    app.world.flat_fail_reason = 1;
    return 0;
}

/*
 * Classify tile (x, y) terrain slope/water type:
 * 0 = water, 1 = shoreline (adjacent to water), 2 = mountain/steep, 3 = hill, 4 = flat plains.
 */
u8 render3d_tile_slope_class(GameApp &app, i16 x, i16 y)
{
    u16 f = app.world.map_flags[(i32)y * 148 + (i32)x];
    u8 e_bl, e_br, e_tl, e_tr;
    u8 s1, s2;

    if (f & 3U) {
        return 0;
    }

    if ((app.world.map_flags[(i32)(y - 1) * 148 + (i32)x - 1] |
         app.world.map_flags[(i32)(y - 1) * 148 + (i32)x    ] |
         app.world.map_flags[(i32)(y - 1) * 148 + (i32)x + 1] |
         app.world.map_flags[(i32) y      * 148 + (i32)x - 1] |
         app.world.map_flags[(i32) y      * 148 + (i32)x + 1] |
         app.world.map_flags[(i32)(y + 1) * 148 + (i32)x - 1] |
         app.world.map_flags[(i32)(y + 1) * 148 + (i32)x    ] |
         app.world.map_flags[(i32)(y + 1) * 148 + (i32)x + 1]) & 3U) {
        return 1;
    }

    e_bl = (u8)app.world.map_elev[(i32)(y + 1) * 148 + (i32)x];
    e_br = (u8)app.world.map_elev[(i32)(y + 1) * 148 + (i32)x + 1];
    e_tl = (u8)app.world.map_elev[(i32) y      * 148 + (i32)x];
    e_tr = (u8)app.world.map_elev[(i32) y      * 148 + (i32)x + 1];

    if ((f & 4U) == 0) {
        s1 = gfx_slope_shade_b(e_tl, e_tr, e_br);
        s2 = gfx_slope_shade_b(e_bl, e_br, e_tl);
    } else {
        s1 = gfx_slope_shade_b(e_tl, e_tr, e_bl);
        s2 = gfx_slope_shade_b(e_bl, e_br, e_tr);
    }

    if (s1 < 0xFA && s2 < 0xFA) {
        if (s1 < 0xF5 && s2 < 0xF5) {
            return 2;
        }
        return 3;
    }
    return 4;
}

} // namespace stronghold
