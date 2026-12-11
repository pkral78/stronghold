/*
 * render_3d.c: 3D isometric terrain, building & minimap renderer and slope queries.
 */

#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/*
 * Return signed terrain elevation at relative offset (dx, dy) from camera.
 */
i16 render3d_rel_elev(i16 dx, i16 dy)
{
    i16 mx = (i16)(dx + engine_ctx().world.map_seed_y);
    i16 my = (i16)(engine_ctx().world.map_seed_x - dy);

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        return (i16)engine_ctx().world.map_elev[(i32)my * 148 + (i32)mx];
    }
    return 0;
}

/*
 * Return low terrain flag byte at relative offset (dx, dy) from camera (3 = OOB/water).
 */
u8 render3d_rel_flags(i16 dx, i16 dy)
{
    i16 mx = (i16)(dx + engine_ctx().world.map_seed_y);
    i16 my = (i16)(engine_ctx().world.map_seed_x - dy);

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        return (u8)(engine_ctx().world.map_flags[(i32)my * 148 + (i32)mx] & 0xFFU);
    }
    return 3;
}

/*
 * Project relative elevation at (dx, dy) into perspective Y offset and store raw height.
 */
i16 render3d_proj_elev(i16 dx, i16 dy, i16 *raw_elev)
{
    i16 h;

    *raw_elev = render3d_rel_elev(dx, dy);
    h = (i16)((*raw_elev - g_cam_base_elev) * 3);
    if (h < 0) {
        return (i16)(((i32)h * (i32)g_elev_scale[dy + 1]) / 16);
    }
    return (i16)(((i32)h * (i32)g_elev_scale[dy + 1]) >> 4);
}

/*
 * Return building ID at relative offset (dx, dy) and stash construction stage.
 */
u8 render3d_rel_bldg(i16 dx, i16 dy)
{
    i16 mx = (i16)(dx + engine_ctx().world.map_seed_y);
    i16 my = (i16)(engine_ctx().world.map_seed_x - dy);
    u16 tile_idx;

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        tile_idx = engine_ctx().world.map_objs[(i32)mx * 60 + (i32)my];
        engine_ctx().world.tile_bldg_stage = (u16)engine_ctx().world.tile_defs[tile_idx].condition;
        return engine_ctx().world.tile_defs[tile_idx].bldg_id;
    }
    return 0;
}

/*
 * Compute baseline camera elevation from the foreground row so terrain stays in frame.
 */
void render3d_calc_cam_elev(void)
{
    i16 raw;
    i16 min_h;
    i16 max_h;
    i16 h;

    g_cam_base_elev = 0;
    min_h = render3d_proj_elev(-1, -1, &raw);
    max_h = min_h;

    h = render3d_proj_elev(0, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = render3d_proj_elev(1, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = render3d_proj_elev(2, -1, &raw);
    if (h < min_h) min_h = h;

    h = render3d_proj_elev(-2, -1, &raw);
    if (h < min_h) min_h = h;

    if (max_h - min_h > 90) {
        min_h = (i16)(max_h - 90);
    }
    g_cam_base_elev = (i16)(min_h / 3);
}

/*
 * Redraw whichever 2D map panel is currently active plus the bottom status bar.
 */
void render3d_draw_2d_views(void)
{
    if (!g_map_overlay_mode) {
        minimap_draw_2d();
    } else {
        render2d_draw_overview_map();
    }
    sim_refresh_bottom_bar();
}

/*
 * Copy an offscreen rectangle rect to g_screen_fb and present it.
 */
void render3d_copy_rect(RectBuf *rect)
{
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, rect->fb, g_screen_fb);
    plat_video_present_rect(rect->x1, rect->y1, rect->x2, rect->y2);
}

/*
 * Capture a rectangle from g_screen_fb into rect->fb while protecting cursor.
 */
void render3d_capture_rect(RectBuf *rect)
{
    u8 *dst_fb = rect->fb;

    rect->fb = g_screen_fb;
    cursor_hide(rect);
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, g_screen_fb, dst_fb);
    cursor_show(rect);
    rect->fb = dst_fb;
}

/*
 * Offscreen-render and sync the 2D overview and/or minimap panels.
 */
void render3d_refresh_2d_views(void)
{
    u8 *fb;

    fb = (u8 *)res_alloc(0xFA0FUL);

    if (g_map_overlay_mode) {
        g_view_rect.fb = fb;
        cursor_hide(&g_view_rect);
        render2d_draw_overview_map();
        cursor_show(&g_view_rect);
        render3d_copy_rect(&g_view_rect);
        cursor_flush();
        g_view_rect.fb = g_screen_fb;
    }

    if (!g_map_overlay_mode || !hud_can_toggle_view()) {
        g_mini_rect.fb = fb;
        cursor_hide(&g_mini_rect);
        minimap_draw_2d();
        cursor_show(&g_mini_rect);
        render3d_copy_rect(&g_mini_rect);
        cursor_flush();
        g_mini_rect.fb = g_screen_fb;
    }

    res_free(fb);
    sim_refresh_bottom_bar();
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
void render3d_draw_foreground(RectBuf *clip)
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

    for (sq = (i16)g_proj_row_start[0]; sq < (i16)g_proj_row_end[0]; sq++) {
        if (g_proj_sq_x2[sq] > 11 && g_proj_sq_x1[sq] < 223) {
            col = g_proj_sq_col[sq];
            elev_fl = render3d_rel_elev(col, -2);
            elev_fr = render3d_rel_elev((i16)(col + 1), -2);
            py_l = render3d_proj_elev(col, -1, &raw_l);
            py_r = render3d_proj_elev((i16)(col + 1), -1, &raw_r);
            flags = render3d_rel_flags(col, -1);

            if ((flags & 4U) == 0) {
                col1 = render3d_shade_cliff((u8)raw_l, (u8)raw_r, (u8)elev_fr, flags, 2);
                geom_fill_triangle(g_proj_sq_x1[sq], (i16)(g_proj_y_top[0] - py_l),
                                    g_proj_sq_x2[sq], (i16)(g_proj_y_top[0] - py_r),
                                    g_proj_sq_x2[sq], 150, col1, clip);
                col2 = render3d_shade_cliff((u8)elev_fl, (u8)elev_fr, (u8)raw_l, flags, 1);
                geom_fill_triangle(g_proj_sq_x1[sq], (i16)(g_proj_y_top[0] - py_l),
                                    g_proj_sq_x1[sq], 150,
                                    g_proj_sq_x2[sq], 150, col2, clip);
            } else {
                col1 = render3d_shade_cliff((u8)raw_l, (u8)raw_r, (u8)elev_fl, flags, 1);
                geom_fill_triangle(g_proj_sq_x1[sq], (i16)(g_proj_y_top[0] - py_l),
                                    g_proj_sq_x2[sq], (i16)(g_proj_y_top[0] - py_r),
                                    g_proj_sq_x1[sq], 150, col1, clip);
                col2 = render3d_shade_cliff((u8)elev_fl, (u8)elev_fr, (u8)raw_r, flags, 2);
                geom_fill_triangle(g_proj_sq_x2[sq], (i16)(g_proj_y_top[0] - py_r),
                                    g_proj_sq_x1[sq], 150,
                                    g_proj_sq_x2[sq], 150, col2, clip);
            }

            if (render3d_tile_flat((i16)(col + engine_ctx().world.map_seed_y), engine_ctx().world.map_seed_x)) {
                geom_draw_line(g_proj_sq_x1[sq], (i16)(g_proj_y_top[0] - py_l),
                                g_proj_sq_x2[sq], (i16)(g_proj_y_top[0] - py_r),
                                (u8)(col1 - 2), clip);
                geom_draw_line(g_proj_sq_x1[sq], (i16)(g_proj_y_top[0] - py_l + 1),
                                g_proj_sq_x2[sq], (i16)(g_proj_y_top[0] - py_r + 1),
                                (u8)(col1 - 1), clip);
            }
        }
    }

    for (sq = (i16)g_proj_row_start[0]; sq < (i16)g_proj_row_end[0]; sq++) {
        col = g_proj_sq_col[sq];
        bldg = (i16)render3d_rel_bldg(col, 0);
        if (bldg != 0) {
            py_l = render3d_proj_elev(col, -1, &raw_l);
            if (kBldgDefs[bldg].wall_flags & 2U) {
                sprite_blit_column(engine_ctx().assets.bldg_sprites_a[bldg][1],
                                  g_proj_sq_x1[sq],
                                  (i16)((i16)g_proj_y_tbl[0] - py_l), 16,
                                  99, 16, clip);
                unit_block_ent_col((u16)(g_proj_sq_x1[sq] - 12));
            }
        }
    }
}

/*
 * Draw foreground row front-facing wall facades on top of entities.
 */
void render3d_draw_front_walls(RectBuf *clip)
{
    i16 sq;
    i16 col;
    i16 bldg;

    for (sq = (i16)g_proj_row_start[0]; sq < (i16)g_proj_row_end[0]; sq++) {
        col = g_proj_sq_col[sq];
        if (col + 47 > 11 && col < 223) {
            bldg = (i16)render3d_rel_bldg(col, 0);
            if (kBldgDefs[bldg].wall_flags & 5U) {
                sprite_blit(engine_ctx().assets.bldg_sprites_a[bldg][2],
                           g_proj_sq_x1[sq], 144, clip, 16, 0);
            }
        }
    }
}

/*
 * Full 3D isometric scene renderer: sky, 9 terrain rows, buildings, walls,
 * foliage, foreground cliff, g_terrain_y[] horizon table, coords, and entities.
 */
void render3d_render_scene(void)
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

    memcpy(scales, g_row_scales, 6);

    if (g_map_overlay_mode) {
        render3d_render_mini_3d();
        render2d_draw_overview_map();
        sim_refresh_bottom_bar();
        return;
    }

    minimap_draw_2d();
    render3d_calc_cam_elev();
    build_refresh_sprites();

    g_sub_err = 0x24;
    if (g_debug_flag) {
        printf("%d \r", 0x24);
    }

    /* Parallax sky banner */
    sky_off = (i16)(engine_ctx().world.map_seed_y >> 2);
    sky_idx = (i16)(((i16)engine_ctx().world.season_idx + (i16)engine_ctx().world.cur_season) * 2);
    if (0x14B - sky_off > 11) {
        sprite_blit(engine_ctx().assets.sky_banners[sky_idx], (i16)(12 - sky_off), 7, &g_view_rect, 16, 0);
    }
    if (0x14C - sky_off < 223) {
        sprite_blit(engine_ctx().assets.sky_banners[sky_idx + 1], (i16)(0x14C - sky_off), 7, &g_view_rect, 16, 0);
    }
    gfx_fill_rect(12, 67, 222, 86, 0xF0, g_view_rect.fb);

    g_sub_err = 0x53;
    if (g_debug_flag) {
        printf("%d \r", 0x53);
    }

    /* Back-to-front painter's loop across 9 perspective rows (8..0) */
    for (row = 8; row >= 0; row--) {
        for (sq = (i16)g_proj_row_start[row]; sq < (i16)g_proj_row_end[row]; sq++) {
            col = g_proj_sq_col[sq];
            py_tl = render3d_proj_elev(col, (i16)(row - 1), &raw_tl);
            py_tr = render3d_proj_elev((i16)(col + 1), (i16)(row - 1), &raw_tr);
            py_bl = render3d_proj_elev(col, row, &raw_bl);
            py_br = render3d_proj_elev((i16)(col + 1), row, &raw_br);
            flags = render3d_rel_flags(col, row);

            if ((flags & 4U) == 0) {
                if (col < 0) {
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(g_proj_sq_y1[sq], (i16)(g_proj_y_bot[row] - py_bl),
                                        g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                        g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                        tri_col, &g_view_rect);
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(g_proj_sq_y1[sq], (i16)(g_proj_y_bot[row] - py_bl),
                                        g_proj_sq_y2[sq], (i16)(g_proj_y_bot[row] - py_br),
                                        g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                        tri_col, &g_view_rect);
                } else {
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(g_proj_sq_y1[sq], (i16)(g_proj_y_bot[row] - py_bl),
                                        g_proj_sq_y2[sq], (i16)(g_proj_y_bot[row] - py_br),
                                        g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                        tri_col, &g_view_rect);
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(g_proj_sq_y1[sq], (i16)(g_proj_y_bot[row] - py_bl),
                                        g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                        g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                        tri_col, &g_view_rect);
                }
            } else {
                if (col < 0) {
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(g_proj_sq_y1[sq], (i16)(g_proj_y_bot[row] - py_bl),
                                        g_proj_sq_y2[sq], (i16)(g_proj_y_bot[row] - py_br),
                                        g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                        tri_col, &g_view_rect);
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(g_proj_sq_y2[sq], (i16)(g_proj_y_bot[row] - py_br),
                                        g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                        g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                        tri_col, &g_view_rect);
                } else {
                    tri_col = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(g_proj_sq_y2[sq], (i16)(g_proj_y_bot[row] - py_br),
                                        g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                        g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                        tri_col, &g_view_rect);
                    tri_col = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(g_proj_sq_y1[sq], (i16)(g_proj_y_bot[row] - py_bl),
                                        g_proj_sq_y2[sq], (i16)(g_proj_y_bot[row] - py_br),
                                        g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                        tri_col, &g_view_rect);
                }
            }
        }

        /* Buildings, walls & foliage on rows 5..0 (2 passes: ground layer then structures) */
        if (row < 6) {
            for (pass = 0; pass < 2; pass++) {
                for (sq = (i16)g_proj_row_start[row]; sq < (i16)g_proj_row_end[row]; sq++) {
                    col = g_proj_sq_col[sq];
                    bldg = (i16)render3d_rel_bldg(col, row);
                    g_sub_err = 0x37;
                    if (g_debug_flag) {
                        printf("%d \r", 0x37);
                    }
                    if (bldg >= 248) {
                        printf("Bad House # %d \r", (int)bldg);
                        (void)plat_getkey();
                        continue;
                    }
                    if (bldg == 0) {
                        continue;
                    }
                    if (!((pass == 0 && (kBldgDefs[bldg].flags & BLDG_FLAG_GROUND_LAYER)) ||
                          (pass != 0 && !(kBldgDefs[bldg].flags & BLDG_FLAG_GROUND_LAYER)))) {
                        continue;
                    }

                    if (kBldgDefs[bldg].width_tiles < 2) {
                        py_tl = render3d_proj_elev(col, (i16)(row - 1), &raw_tl);
                        py_bl = render3d_proj_elev(col, row, &raw_bl);
                        py_tr = render3d_proj_elev((i16)(col + 1), (i16)(row - 1), &raw_tr);
                        py_br = render3d_proj_elev((i16)(col + 1), row, &raw_br);
                    } else if (kBldgDefs[bldg].width_tiles < 3) {
                        py_tl = render3d_proj_elev(col, (i16)(row - 1), &raw_tl);
                        py_bl = render3d_proj_elev(col, row, &raw_bl);
                        py_tr = render3d_proj_elev((i16)(col + 2), (i16)(row - 1), &raw_tr);
                        py_br = render3d_proj_elev((i16)(col + 2), row, &raw_br);
                    } else {
                        py_tl = render3d_proj_elev((i16)(col + 1), (i16)(row - 1), &raw_tl);
                        py_bl = render3d_proj_elev((i16)(col + 1), row, &raw_bl);
                        py_tr = render3d_proj_elev((i16)(col + 2), (i16)(row - 1), &raw_tr);
                        py_br = render3d_proj_elev((i16)(col + 2), row, &raw_br);
                    }

                    bias = (u16)g_bldg_y_bias[row];
                    avg_y = (i16)((py_bl + py_tl + py_tr + py_br) >> 2);
                    min_b = (i16)((py_tl - (i16)bias < py_tr - (i16)bias)
                                ? (py_tl - (i16)bias) : (py_tr - (i16)bias));
                    if (avg_y < min_b) {
                        avg_y = min_b;
                    }

                    if (kBldgDefs[bldg].wall_flags == 0) {
                        if ((kBldgDefs[bldg].flags & BLDG_FLAG_TREE) == 0) {
                            side = g_proj_sq_side[sq];
                            if (engine_ctx().assets.bldg_sprites_b[bldg][side] == NULL ||
                                row > 2 || engine_ctx().world.tile_bldg_stage > 7) {
                                sprite_blit(engine_ctx().assets.bldg_sprites_a[bldg][side],
                                           g_proj_sq_x1[sq],
                                           (i16)((i16)g_proj_y_tbl[row] - avg_y),
                                           &g_view_rect, scales[row], 0);
                            } else {
                                sprite_blit(engine_ctx().assets.bldg_sprites_b[bldg][side],
                                           g_proj_sq_x1[sq],
                                           (i16)((i16)g_proj_y_tbl[row] - avg_y),
                                           &g_view_rect, scales[row], 0);
                                if (engine_ctx().world.tile_bldg_stage > 1) {
                                    sprite_blit_tinted(engine_ctx().assets.bldg_sprites_a[bldg][side],
                                                      g_proj_sq_x1[sq],
                                                      (i16)((i16)g_proj_y_tbl[row] - avg_y),
                                                      &g_view_rect, scales[row], 0, 0,
                                                      (u8)((engine_ctx().world.tile_bldg_stage * 255U) >> 3), 0);
                                }
                            }
                        } else {
                            sprite_blit(engine_ctx().assets.bldg_sprites_a[bldg][engine_ctx().world.cur_season],
                                       g_proj_sq_x1[sq],
                                       (i16)((i16)g_proj_y_tbl[row] - avg_y),
                                       &g_view_rect, scales[row], 0);
                        }
                    } else {
                        if (kBldgDefs[bldg].wall_flags & 0x10U) {
                            for (k = 0; k < 6; k++) {
                                sprite_blit_foliage_line(
                                    engine_ctx().assets.bldg_sprites_a[bldg][1],
                                    engine_ctx().assets.bldg_sprites_b[bldg][1],
                                    (i16)((g_proj_sq_x1[sq] * (5 - k)) / 5 + (g_proj_sq_x2[sq] * k) / 5),
                                    (i16)((((i16)g_proj_y_tbl[row] - py_tl) * (5 - k)) / 5 +
                                        (((i16)g_proj_y_tbl[row] - py_tr) * k) / 5),
                                    scales[row],
                                    (i16)((g_proj_sq_y1[sq] * (5 - k)) / 5 + (g_proj_sq_y2[sq] * k) / 5),
                                    (i16)((((i16)g_proj_y_tbl[row + 1] - py_bl) * (5 - k)) / 5 +
                                        (((i16)g_proj_y_tbl[row + 1] - py_br) * k) / 5),
                                    scales[row + 1],
                                    &g_view_rect, (u8)engine_ctx().world.tile_bldg_stage);
                            }
                        }
                        if (kBldgDefs[bldg].wall_flags & 0x0AU) {
                            if (g_proj_sq_x1[sq] == g_proj_sq_y1[sq]) {
                                sprite_blit_column(engine_ctx().assets.bldg_sprites_a[bldg][1],
                                                  g_proj_sq_x1[sq],
                                                  (i16)((i16)g_proj_y_tbl[row] - py_tl), scales[row],
                                                  (i16)((i16)g_proj_y_tbl[row + 1] - py_bl), scales[row + 1],
                                                  &g_view_rect);
                            } else {
                                sprite_blit_slanted(engine_ctx().assets.bldg_sprites_a[bldg][0],
                                                   g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                                   scales[row],
                                                   g_proj_sq_y1[sq], (i16)(g_proj_y_bot[row] - py_bl),
                                                   scales[row + 1],
                                                   &g_view_rect, 0);
                            }
                        }
                        if (kBldgDefs[bldg].wall_flags & 0x08U) {
                            if (g_proj_sq_y2[sq] == g_proj_sq_x2[sq]) {
                                sprite_blit_column(engine_ctx().assets.bldg_sprites_a[bldg][1],
                                                  g_proj_sq_x2[sq],
                                                  (i16)((i16)g_proj_y_tbl[row] - py_tr), scales[row],
                                                  (i16)((i16)g_proj_y_tbl[row + 1] - py_br), scales[row + 1],
                                                  &g_view_rect);
                            } else {
                                sprite_blit_slanted(engine_ctx().assets.bldg_sprites_a[bldg][0],
                                                   g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                                   scales[row],
                                                   g_proj_sq_y2[sq], (i16)(g_proj_y_bot[row] - py_br),
                                                   scales[row + 1],
                                                   &g_view_rect, 0);
                            }
                        }
                        if ((kBldgDefs[bldg].wall_flags & 0x04U) ||
                            ((kBldgDefs[bldg].wall_flags & 0x01U) && row != 0)) {
                            sprite_blit_slanted(engine_ctx().assets.bldg_sprites_a[bldg][0],
                                               g_proj_sq_x1[sq], (i16)(g_proj_y_top[row] - py_tl),
                                               scales[row],
                                               g_proj_sq_x2[sq], (i16)(g_proj_y_top[row] - py_tr),
                                               scales[row],
                                               &g_view_rect, 0);
                        }
                    }
                }
            }
        }
    }

    g_sub_err = 0x25;
    if (g_debug_flag) {
        printf("%d \r", 0x25);
    }

    render3d_draw_foreground(&g_view_rect);

    /* Populate per-column ground horizon arrays */
    for (sq = (i16)g_proj_row_start[0]; sq < (i16)g_proj_row_end[0]; sq++) {
        if (g_proj_sq_x2[sq] > 11 && g_proj_sq_x1[sq] < 223) {
            col = g_proj_sq_col[sq];
            py_l = render3d_proj_elev(col, -1, &raw_bl);
            py_r = render3d_proj_elev((i16)(col + 1), -1, &raw_br);
            flags = render3d_rel_flags(col, -1);
            base_y = (i16)(g_proj_y_top[0] - py_l);
            dy_slope = (i16)(py_l - py_r);
            span_w = (i16)(g_proj_sq_x2[sq] - g_proj_sq_x1[sq]);

            for (sx = g_proj_sq_x1[sq]; sx <= g_proj_sq_x2[sq]; sx++) {
                if (sx > 11 && sx < 223) {
                    g_terrain_y[sx - 12] = (u16)(base_y + ((i32)dy_slope * (i32)(sx - g_proj_sq_x1[sq])) / span_w);
                    g_terrain_slope[sx - 12] = (i16)(-dy_slope);
                    if ((flags & 3U) == 0) {
                        g_terrain_land[sx - 12] = 1;
                    } else {
                        g_terrain_land[sx - 12] = 0;
                    }
                }
            }
        }
    }

    if (engine_ctx().battle.clear_ents_on_draw) {
        unit_clear_entities();
        engine_ctx().battle.clear_ents_on_draw = 0;
    }

    g_anim_dirty = 1;
    g_sub_err = 0x26;
    if (g_debug_flag) {
        printf("%d \r", 0x26);
    }

    saved_fb = g_vga_fb;
    g_vga_fb = g_view_rect.fb;
    g_text_x = 0xB6;
    g_text_y = 10;
    if (!g_suppress_msgs) {
        font_draw_line(
            res_sprintf(coord_buf, "(%d, %d)",
                               (int)offscreen_tile_to_map_x(engine_ctx().world.map_seed_y), (int)engine_ctx().world.map_seed_x),
            engine_ctx().assets.font_2, 0x13F, 0xE0);
    }
    g_vga_fb = saved_fb;

    ent_draw_all();

    g_sub_err = 0x27;
    if (g_debug_flag) {
        printf("x:%d y:%d  %x %x %x %x   %x %x %x %x    \r",
               (int)engine_ctx().world.map_seed_y, (int)engine_ctx().world.map_seed_x,
               (unsigned)((engine_ctx().world.map_flags[(i32)engine_ctx().world.map_seed_x * 148 + engine_ctx().world.map_seed_y - 2] >> 4) & 0xFU),
               (unsigned)((engine_ctx().world.map_flags[(i32)engine_ctx().world.map_seed_x * 148 + engine_ctx().world.map_seed_y - 1] >> 4) & 0xFU),
               (unsigned)((engine_ctx().world.map_flags[(i32)engine_ctx().world.map_seed_x * 148 + engine_ctx().world.map_seed_y + 0] >> 4) & 0xFU),
               (unsigned)((engine_ctx().world.map_flags[(i32)engine_ctx().world.map_seed_x * 148 + engine_ctx().world.map_seed_y + 1] >> 4) & 0xFU),
               (unsigned)(engine_ctx().world.map_flags[(i32)(engine_ctx().world.map_seed_x + 1) * 148 + engine_ctx().world.map_seed_y - 2] & 3U),
               (unsigned)(engine_ctx().world.map_flags[(i32)(engine_ctx().world.map_seed_x + 1) * 148 + engine_ctx().world.map_seed_y - 1] & 3U),
               (unsigned)(engine_ctx().world.map_flags[(i32)(engine_ctx().world.map_seed_x + 1) * 148 + engine_ctx().world.map_seed_y + 0] & 3U),
               (unsigned)(engine_ctx().world.map_flags[(i32)(engine_ctx().world.map_seed_x + 1) * 148 + engine_ctx().world.map_seed_y + 1] & 3U));
    }

    sim_refresh_bottom_bar();
}

/*
 * Offscreen-render and sync both main viewport and minimap with cursor safety.
 */
void render3d_redraw_minimap(void)
{
    u8 *fb;

    fb = (u8 *)res_alloc(0xFA0FUL);
    g_view_rect.fb = fb;
    g_mini_rect.fb = fb;

    cursor_hide(&g_view_rect);
    cursor_hide(&g_mini_rect);
    render3d_render_scene();
    cursor_show(&g_view_rect);
    render3d_copy_rect(&g_view_rect);
    cursor_flush();
    cursor_show(&g_mini_rect);
    render3d_copy_rect(&g_mini_rect);

    g_mini_rect.fb = g_screen_fb;
    g_view_rect.fb = g_screen_fb;
    res_free(fb);
}

/*
 * Offscreen-render and sync only the 3D minimap preview box.
 */
void render3d_redraw_mini_3d(void)
{
    u8 *fb;

    fb = (u8 *)res_alloc(0xFA0FUL);
    g_mini_rect.fb = fb;

    cursor_hide(&g_mini_rect);
    render3d_render_mini_3d();
    cursor_show(&g_mini_rect);
    render3d_copy_rect(&g_mini_rect);
    cursor_flush();

    g_mini_rect.fb = g_screen_fb;
    res_free(fb);
}

/*
 * Offscreen-render and blit both viewports without cursor hide/show wrapper.
 */
void render3d_redraw_scene_raw(void)
{
    u8 *fb;

    fb = (u8 *)res_alloc(0xFA0FUL);
    g_view_rect.fb = fb;
    g_mini_rect.fb = fb;

    g_sub_err = 0x22;
    render3d_render_scene();
    g_sub_err = 0x23;

    render3d_copy_rect(&g_view_rect);
    render3d_copy_rect(&g_mini_rect);

    g_mini_rect.fb = g_screen_fb;
    g_view_rect.fb = g_screen_fb;
    res_free(fb);
}

/*
 * Render the 3-row 3D miniature preview in the top-right minimap box (while in 2D map mode).
 */
void render3d_render_mini_3d(void)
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

    memcpy(scales, &g_mini_y_tbl[4], 6);

    if (!hud_can_toggle_view()) {
        minimap_draw_2d();
        return;
    }

    sky_off = (i16)((engine_ctx().world.map_seed_y * 6) >> 6);
    sky_idx = (i16)(((i16)engine_ctx().world.season_idx + (i16)engine_ctx().world.cur_season) * 2);
    if (0x166 - sky_off > 0xEE) {
        sprite_blit(engine_ctx().assets.sky_banners[sky_idx], (i16)(0xEF - sky_off), 7, &g_mini_rect, 6, 0);
    }
    if (0x167 - sky_off < 0x135) {
        sprite_blit(engine_ctx().assets.sky_banners[sky_idx + 1], (i16)(0x22F - sky_off), 7, &g_mini_rect, 6, 0);
    }
    gfx_fill_rect(0xEF, 0x1D, 0x134, 0x24, 0xF0, g_mini_rect.fb);

    render3d_calc_cam_elev();

    for (row = 2; row >= 0; row--) {
        for (sq = (i16)g_mini_row_start[row]; sq < (i16)g_mini_row_end[row]; sq++) {
            col = g_mini_sq_col[sq];
            py_tl = (i16)(render3d_proj_elev(col, (i16)(row - 1), &raw_tl) / 3);
            py_tr = (i16)(render3d_proj_elev((i16)(col + 1), (i16)(row - 1), &raw_tr) / 3);
            py_bl = (i16)(render3d_proj_elev(col, row, &raw_bl) / 3);
            py_br = (i16)(render3d_proj_elev((i16)(col + 1), row, &raw_br) / 3);
            flags = render3d_rel_flags(col, row);

            if ((flags & 4U) == 0) {
                if (col < 0) {
                    col1 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(g_mini_sq_y1[sq], (i16)(g_mini_y_bot[row] - py_bl),
                                        g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                        g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                        col1, &g_mini_rect);
                    col2 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(g_mini_sq_y1[sq], (i16)(g_mini_y_bot[row] - py_bl),
                                        g_mini_sq_y2[sq], (i16)(g_mini_y_bot[row] - py_br),
                                        g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                        col2, &g_mini_rect);
                } else {
                    col1 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                    geom_fill_triangle(g_mini_sq_y1[sq], (i16)(g_mini_y_bot[row] - py_bl),
                                        g_mini_sq_y2[sq], (i16)(g_mini_y_bot[row] - py_br),
                                        g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                        col1, &g_mini_rect);
                    col2 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                    geom_fill_triangle(g_mini_sq_y1[sq], (i16)(g_mini_y_bot[row] - py_bl),
                                        g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                        g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                        col2, &g_mini_rect);
                }
            } else {
                if (col < 0) {
                    col1 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(g_mini_sq_y1[sq], (i16)(g_mini_y_bot[row] - py_bl),
                                        g_mini_sq_y2[sq], (i16)(g_mini_y_bot[row] - py_br),
                                        g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                        col1, &g_mini_rect);
                    col2 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(g_mini_sq_y2[sq], (i16)(g_mini_y_bot[row] - py_br),
                                        g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                        g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                        col2, &g_mini_rect);
                } else {
                    col1 = render3d_shade_tri((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                    geom_fill_triangle(g_mini_sq_y2[sq], (i16)(g_mini_y_bot[row] - py_br),
                                        g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                        g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                        col1, &g_mini_rect);
                    col2 = render3d_shade_tri((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                    geom_fill_triangle(g_mini_sq_y1[sq], (i16)(g_mini_y_bot[row] - py_bl),
                                        g_mini_sq_y2[sq], (i16)(g_mini_y_bot[row] - py_br),
                                        g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                        col2, &g_mini_rect);
                }
            }
        }

        for (sq = (i16)g_mini_row_start[row]; sq < (i16)g_mini_row_end[row]; sq++) {
            col = g_mini_sq_col[sq];
            bldg = (i16)render3d_rel_bldg(col, row);
            if (bldg == 0) {
                continue;
            }
            py_tl = (i16)(render3d_proj_elev(col, (i16)(row - 1), &raw_tl) / 3);
            py_bl = (i16)(render3d_proj_elev(col, row, &raw_bl) / 3);
            if (kBldgDefs[bldg].width_tiles < 2) {
                py_tr = (i16)(render3d_proj_elev((i16)(col + 1), (i16)(row - 1), &raw_tr) / 3);
                py_br = (i16)(render3d_proj_elev((i16)(col + 1), row, &raw_br) / 3);
            } else if (kBldgDefs[bldg].width_tiles < 3) {
                py_tr = (i16)(render3d_proj_elev((i16)(col + 2), (i16)(row - 1), &raw_tr) / 3);
                py_br = (i16)(render3d_proj_elev((i16)(col + 2), row, &raw_br) / 3);
            } else {
                py_tr = (i16)(render3d_proj_elev((i16)(col + 4), (i16)(row - 1), &raw_tr) / 3);
                py_br = (i16)(render3d_proj_elev((i16)(col + 4), row, &raw_br) / 3);
            }

            avg_y = (i16)((py_bl + py_tl + py_tr + py_br) >> 2);
            bias = (u16)g_bldg_y_bias[row + 2];
            min_b = (i16)((py_tl - (i16)bias < py_tr - (i16)bias)
                        ? (py_tl - (i16)bias) : (py_tr - (i16)bias));
            if (avg_y < min_b) {
                avg_y = min_b;
            }

            if (kBldgDefs[bldg].wall_flags == 0) {
                if ((kBldgDefs[bldg].flags & BLDG_FLAG_TREE) == 0) {
                    side = g_mini_sq_side[sq];
                    if (engine_ctx().assets.bldg_sprites_b[bldg][side] == NULL ||
                        row > 1 || engine_ctx().world.tile_bldg_stage > 7) {
                        sprite_blit(engine_ctx().assets.bldg_sprites_a[bldg][side],
                                   g_mini_sq_x1[sq],
                                   (i16)((i16)g_mini_y_tbl[row] - avg_y),
                                   &g_mini_rect, scales[row + 2], 0);
                    } else {
                        sprite_blit(engine_ctx().assets.bldg_sprites_b[bldg][side],
                                   g_mini_sq_x1[sq],
                                   (i16)((i16)g_mini_y_tbl[row] - avg_y),
                                   &g_mini_rect, scales[row + 2], 0);
                        if (engine_ctx().world.tile_bldg_stage > 1) {
                            sprite_blit_tinted(engine_ctx().assets.bldg_sprites_a[bldg][side],
                                              g_mini_sq_x1[sq],
                                              (i16)((i16)g_mini_y_tbl[row] - avg_y),
                                              &g_mini_rect, scales[row + 2], 0, 0,
                                              (u8)((engine_ctx().world.tile_bldg_stage * 255U) >> 3), 0);
                        }
                    }
                } else {
                    sprite_blit(engine_ctx().assets.bldg_sprites_a[bldg][engine_ctx().world.cur_season],
                               g_mini_sq_x1[sq],
                               (i16)((i16)g_mini_y_tbl[row] - avg_y),
                               &g_mini_rect, scales[row + 2], 0);
                }
            } else {
                if (kBldgDefs[bldg].wall_flags & 0x0AU) {
                    if (g_mini_sq_x1[sq] == g_mini_sq_y1[sq]) {
                        sprite_blit_column(engine_ctx().assets.bldg_sprites_a[bldg][1],
                                          g_mini_sq_x1[sq],
                                          (i16)((i16)g_mini_y_tbl[row] - py_tl), scales[row + 2],
                                          (i16)((i16)g_mini_y_tbl[row + 1] - py_bl), scales[row + 3],
                                          &g_mini_rect);
                    } else {
                        sprite_blit_slanted(engine_ctx().assets.bldg_sprites_a[bldg][0],
                                           g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                           scales[row + 2],
                                           g_mini_sq_y1[sq], (i16)(g_mini_y_bot[row] - py_bl),
                                           scales[row + 3],
                                           &g_mini_rect, 0);
                    }
                }
                if (kBldgDefs[bldg].wall_flags & 0x08U) {
                    if (g_mini_sq_y2[sq] == g_mini_sq_x2[sq]) {
                        sprite_blit_column(engine_ctx().assets.bldg_sprites_a[bldg][1],
                                          g_mini_sq_x2[sq],
                                          (i16)((i16)g_mini_y_tbl[row] - py_tr), scales[row + 2],
                                          (i16)((i16)g_mini_y_tbl[row + 1] - py_br), scales[row + 3],
                                          &g_mini_rect);
                    } else {
                        sprite_blit_slanted(engine_ctx().assets.bldg_sprites_a[bldg][0],
                                           g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                           scales[row + 2],
                                           g_mini_sq_y2[sq], (i16)(g_mini_y_bot[row] - py_br),
                                           scales[row + 3],
                                           &g_mini_rect, 0);
                    }
                }
                if ((kBldgDefs[bldg].wall_flags & 0x04U) ||
                    ((kBldgDefs[bldg].wall_flags & 0x01U) && row != 0)) {
                    sprite_blit_slanted(engine_ctx().assets.bldg_sprites_a[bldg][0],
                                       g_mini_sq_x1[sq], (i16)(g_mini_y_top[row] - py_tl),
                                       scales[row + 2],
                                       g_mini_sq_x2[sq], (i16)(g_mini_y_top[row] - py_tr),
                                       scales[row + 2],
                                       &g_mini_rect, 0);
                }
            }
        }
    }

    /* Minimap foreground cliff skirt */
    for (sq = (i16)g_mini_row_start[0]; sq < (i16)g_mini_row_end[0]; sq++) {
        if (g_mini_sq_x2[sq] > 0xEE && g_mini_sq_x1[sq] < 0x135) {
            col = g_mini_sq_col[sq];
            raw_tl = render3d_rel_elev(col, -2);
            raw_tr = render3d_rel_elev((i16)(col + 1), -2);
            py_l = (i16)(render3d_proj_elev(col, -1, &raw_bl) / 3);
            py_r = (i16)(render3d_proj_elev((i16)(col + 1), -1, &raw_br) / 3);
            flags = render3d_rel_flags(col, -1);

            if ((flags & 4U) == 0) {
                col1 = render3d_shade_cliff((u8)raw_bl, (u8)raw_br, (u8)raw_tr, flags, 2);
                geom_fill_triangle(g_mini_sq_x1[sq], (i16)(g_mini_y_top[0] - py_l),
                                    g_mini_sq_x2[sq], (i16)(g_mini_y_top[0] - py_r),
                                    g_mini_sq_x2[sq], 0x36, col1, &g_mini_rect);
                col2 = render3d_shade_cliff((u8)raw_tl, (u8)raw_tr, (u8)raw_bl, flags, 1);
                geom_fill_triangle(g_mini_sq_x1[sq], (i16)(g_mini_y_top[0] - py_l),
                                    g_mini_sq_x1[sq], 0x36,
                                    g_mini_sq_x2[sq], 0x36, col2, &g_mini_rect);
            } else {
                col1 = render3d_shade_cliff((u8)raw_bl, (u8)raw_br, (u8)raw_tl, flags, 1);
                geom_fill_triangle(g_mini_sq_x1[sq], (i16)(g_mini_y_top[0] - py_l),
                                    g_mini_sq_x2[sq], (i16)(g_mini_y_top[0] - py_r),
                                    g_mini_sq_x1[sq], 0x36, col1, &g_mini_rect);
                col2 = render3d_shade_cliff((u8)raw_tl, (u8)raw_tr, (u8)raw_br, flags, 2);
                geom_fill_triangle(g_mini_sq_x2[sq], (i16)(g_mini_y_top[0] - py_r),
                                    g_mini_sq_x1[sq], 0x36,
                                    g_mini_sq_x2[sq], 0x36, col2, &g_mini_rect);
            }

            if (render3d_tile_flat((i16)(col + engine_ctx().world.map_seed_y), engine_ctx().world.map_seed_x)) {
                geom_draw_line(g_mini_sq_x1[sq], (i16)(g_mini_y_top[0] - py_l),
                                g_mini_sq_x2[sq], (i16)(g_mini_y_top[0] - py_r),
                                (u8)(col1 - 1), &g_mini_rect);
            }
        }
    }

    for (sq = (i16)g_mini_row_start[0]; sq < (i16)g_mini_row_end[0]; sq++) {
        col = g_mini_sq_col[sq];
        bldg = (i16)render3d_rel_bldg(col, 0);
        if (kBldgDefs[bldg].wall_flags & 2U) {
            py_l = (i16)(render3d_proj_elev(col, -1, &raw_bl) / 3);
            sprite_blit_column(engine_ctx().assets.bldg_sprites_a[bldg][1],
                              g_mini_sq_x1[sq],
                              (i16)((i16)g_mini_y_tbl[0] - py_l), 6,
                              0x27, 6, &g_mini_rect);
        }
        if (kBldgDefs[bldg].wall_flags & 1U) {
            sprite_blit(engine_ctx().assets.bldg_sprites_a[bldg][2],
                       g_mini_sq_x1[sq], 0x33, &g_mini_rect, scales[2], 0);
        }
    }
}

/*
 * Return 1 if tile (x, y) is dry land with front-edge elevation difference < 9.
 */
u8 render3d_tile_flat(i16 x, i16 y)
{
    i16 e1, e2;
    i16 lo, hi;

    if (x < 0 || y < 0 || x + 1 > 147 || y + 1 > 59) {
        engine_ctx().world.flat_fail_reason = 2;
        return 0;
    }

    if ((engine_ctx().world.map_flags[(i32)y * 148 + (i32)x] & 3U) == 0 &&
        (engine_ctx().world.map_flags[(i32)(y + 1) * 148 + (i32)x] & 3U) == 0) {
        e1 = (i16)engine_ctx().world.map_elev[(i32)(y + 1) * 148 + (i32)x];
        e2 = (i16)engine_ctx().world.map_elev[(i32)(y + 1) * 148 + (i32)x + 1];
        lo = (e2 < e1) ? e2 : e1;
        hi = (e2 > e1) ? e2 : e1;
        if (hi - lo < 9) {
            engine_ctx().world.flat_fail_reason = 3;
            return 1;
        }
        return 0;
    }

    engine_ctx().world.flat_fail_reason = 1;
    return 0;
}

/*
 * Classify tile (x, y) terrain slope/water type:
 * 0 = water, 1 = shoreline (adjacent to water), 2 = mountain/steep, 3 = hill, 4 = flat plains.
 */
u8 render3d_tile_slope_class(i16 x, i16 y)
{
    u16 f = engine_ctx().world.map_flags[(i32)y * 148 + (i32)x];
    u8 e_bl, e_br, e_tl, e_tr;
    u8 s1, s2;

    if (f & 3U) {
        return 0;
    }

    if ((engine_ctx().world.map_flags[(i32)(y - 1) * 148 + (i32)x - 1] |
         engine_ctx().world.map_flags[(i32)(y - 1) * 148 + (i32)x    ] |
         engine_ctx().world.map_flags[(i32)(y - 1) * 148 + (i32)x + 1] |
         engine_ctx().world.map_flags[(i32) y      * 148 + (i32)x - 1] |
         engine_ctx().world.map_flags[(i32) y      * 148 + (i32)x + 1] |
         engine_ctx().world.map_flags[(i32)(y + 1) * 148 + (i32)x - 1] |
         engine_ctx().world.map_flags[(i32)(y + 1) * 148 + (i32)x    ] |
         engine_ctx().world.map_flags[(i32)(y + 1) * 148 + (i32)x + 1]) & 3U) {
        return 1;
    }

    e_bl = (u8)engine_ctx().world.map_elev[(i32)(y + 1) * 148 + (i32)x];
    e_br = (u8)engine_ctx().world.map_elev[(i32)(y + 1) * 148 + (i32)x + 1];
    e_tl = (u8)engine_ctx().world.map_elev[(i32) y      * 148 + (i32)x];
    e_tr = (u8)engine_ctx().world.map_elev[(i32) y      * 148 + (i32)x + 1];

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
