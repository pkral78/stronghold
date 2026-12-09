/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * OVR_10 - 3D Isometric Terrain, Building & Minimap Renderer + Slope Queries
 *
 * Reconstructed C source for Borland C++ 3.1 (-ml -2 -Y -G).
 * Original overlay size: 13282 bytes (20 functions, 20 thunks).
 */

#include <dos.h>
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define BLDG_WALL_FLAGS(b)    (g_bldg_defs[(b)].props[2])
#define BLDG_RENDER_FLAGS(b)  (*(word far *)&g_bldg_defs[(b)].props[5])

/*
 * Return signed terrain elevation at relative offset (dx, dy) from camera.
 * Original address: OVR_10:0000 (thunk 01)
 */
int far ovr10_rel_elev(int dx, int dy)
{
    int mx = dx + g_map_seed_y;
    int my = g_map_seed_x - dy;

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        return (int)g_map_elev[my * 148 + mx];
    }
    return 0;
}

/*
 * Return low terrain flag byte at relative offset (dx, dy) from camera (3 = OOB/water).
 * Original address: OVR_10:0080 (thunk 15)
 */
byte far ovr10_rel_flags(int dx, int dy)
{
    int mx = dx + g_map_seed_y;
    int my = g_map_seed_x - dy;

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        return (byte)(g_map_flags[my * 148 + mx] & 0xFFU);
    }
    return 3;
}

/*
 * Project relative elevation at (dx, dy) into perspective Y offset and store raw height.
 * Original address: OVR_10:0101 (thunk 16)
 */
int far ovr10_proj_elev(int dx, int dy, int far *raw_elev)
{
    int h;

    *raw_elev = ovr10_rel_elev(dx, dy);
    h = (*raw_elev - g_cam_base_elev) * 3;
    if (h < 0) {
        return (h * (int)g_elev_scale[dy + 1]) / 16;
    }
    return (h * (int)g_elev_scale[dy + 1]) >> 4;
}

/*
 * Return building ID at relative offset (dx, dy) and stash construction stage.
 * Original address: OVR_10:0159 (thunk 17)
 */
byte far ovr10_rel_bldg(int dx, int dy)
{
    int mx = dx + g_map_seed_y;
    int my = g_map_seed_x - dy;
    word tile_idx;

    if (mx >= 0 && mx < 148 && my >= 0 && my < 60) {
        tile_idx = g_map_objs[mx * 60 + my];
        g_tile_bldg_stage = (word)g_tile_defs[tile_idx * 9U + 1U];
        return g_tile_defs[tile_idx * 9U];
    }
    return 0;
}

/*
 * Compute baseline camera elevation from the foreground row so terrain stays in frame.
 * Original address: OVR_10:023c (thunk 18)
 */
void far ovr10_calc_cam_elev(void)
{
    int raw;
    int min_h;
    int max_h;
    int h;

    g_cam_base_elev = 0;
    min_h = ovr10_proj_elev(-1, -1, &raw);
    max_h = min_h;

    h = ovr10_proj_elev(0, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = ovr10_proj_elev(1, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = ovr10_proj_elev(2, -1, &raw);
    if (h < min_h) min_h = h;

    h = ovr10_proj_elev(-2, -1, &raw);
    if (h < min_h) min_h = h;

    if (max_h - min_h > 90) {
        min_h = max_h - 90;
    }
    g_cam_base_elev = min_h / 3;
}

/*
 * Redraw whichever 2D map panel is currently active plus the bottom status bar.
 * Original address: OVR_10:02f0 (thunk 03)
 */
void far ovr10_draw_2d_views(void)
{
    if (!g_map_overlay_mode) {
        ovr13_draw_minimap_2d();
    } else {
        ovr13_draw_overview_map();
    }
    ovr14_refresh_bottom_bar();
}

/*
 * Copy an offscreen rectangle rect to VGA Mode 13h (0xA000).
 * Original address: OVR_10:0313 (thunk 06)
 */
void far ovr10_copy_rect(RectSeg far *rect)
{
    ovr00_vga_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, rect->seg, VGA_SEG);
}

/*
 * Capture a rectangle from VGA Mode 13h into rect->seg while protecting cursor.
 * Original address: OVR_10:0345 (thunk 07)
 */
void far ovr10_capture_rect(RectSeg far *rect)
{
    word dst_seg = rect->seg;

    rect->seg = VGA_SEG;
    ovr08_hide_cursor(rect);
    ovr00_vga_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, VGA_SEG, dst_seg);
    ovr08_show_cursor(rect);
    rect->seg = dst_seg;
}

/*
 * Offscreen-render and sync the 2D overview and/or minimap panels.
 * Original address: OVR_10:03a6 (thunk 04)
 */
void far ovr10_refresh_2d_views(void)
{
    void far *buf;
    word seg;

    buf = ovr17_alloc(0xFA0FUL);
    seg = FP_SEG(ovr03_align_seg(buf));

    if (g_map_overlay_mode) {
        g_view_rect.seg = seg;
        ovr08_hide_cursor(&g_view_rect);
        ovr13_draw_overview_map();
        ovr08_show_cursor(&g_view_rect);
        ovr10_copy_rect(&g_view_rect);
        ovr08_flush_cursor();
        g_view_rect.seg = VGA_SEG;
    }

    if (!g_map_overlay_mode || !ovr01_can_toggle_view()) {
        g_mini_rect.seg = seg;
        ovr08_hide_cursor(&g_mini_rect);
        ovr13_draw_minimap_2d();
        ovr08_show_cursor(&g_mini_rect);
        ovr10_copy_rect(&g_mini_rect);
        ovr08_flush_cursor();
        g_mini_rect.seg = VGA_SEG;
    }

    ovr17_free(buf);
    ovr14_refresh_bottom_bar();
}

/*
 * Return terrain triangle color (water 0xE2 if masked, else slope shader A).
 * Original address: OVR_10:049f (thunk 11)
 */
byte far ovr10_shade_tri(byte e1, byte e2, byte e3, byte flags, byte mask)
{
    if (flags & mask) {
        return 0xE2;
    }
    return ovr00_fn_0107(e1, e2, e3);
}

/*
 * Return foreground cliff triangle color (water 0xE2 if masked, else slope shader B).
 * Original address: OVR_10:04c4 (thunk 19)
 */
byte far ovr10_shade_cliff(byte e1, byte e2, byte e3, byte flags, byte mask)
{
    if (flags & mask) {
        return 0xE2;
    }
    return ovr00_fn_014b(e1, e2, e3);
}

/*
 * Render the foreground cutaway skirt, buildable ridge edge highlight, and front posts.
 * Original address: OVR_10:04e9 (thunk 09)
 */
void far ovr10_draw_foreground(RectSeg far *clip)
{
    int sq;
    int col;
    int raw_l;
    int raw_r;
    int elev_fl;
    int elev_fr;
    int py_l;
    int py_r;
    byte flags;
    byte col1;
    byte col2;
    int bldg;

    for (sq = (int)g_proj_row_start[0]; sq < (int)g_proj_row_end[0]; sq++) {
        if (g_proj_sq_x2[sq] > 11 && g_proj_sq_x1[sq] < 223) {
            col = g_proj_sq_col[sq];
            elev_fl = ovr10_rel_elev(col, -2);
            elev_fr = ovr10_rel_elev(col + 1, -2);
            py_l = ovr10_proj_elev(col, -1, &raw_l);
            py_r = ovr10_proj_elev(col + 1, -1, &raw_r);
            flags = ovr10_rel_flags(col, -1);

            if ((flags & 4) == 0) {
                col1 = ovr10_shade_cliff((byte)raw_l, (byte)raw_r, (byte)elev_fr, flags, 2);
                ovr07_fill_triangle(g_proj_sq_x1[sq], g_proj_y_top[0] - py_l,
                                    g_proj_sq_x2[sq], g_proj_y_top[0] - py_r,
                                    g_proj_sq_x2[sq], 150, col1, clip);
                col2 = ovr10_shade_cliff((byte)elev_fl, (byte)elev_fr, (byte)raw_l, flags, 1);
                ovr07_fill_triangle(g_proj_sq_x1[sq], g_proj_y_top[0] - py_l,
                                    g_proj_sq_x1[sq], 150,
                                    g_proj_sq_x2[sq], 150, col2, clip);
            } else {
                col1 = ovr10_shade_cliff((byte)raw_l, (byte)raw_r, (byte)elev_fl, flags, 1);
                ovr07_fill_triangle(g_proj_sq_x1[sq], g_proj_y_top[0] - py_l,
                                    g_proj_sq_x2[sq], g_proj_y_top[0] - py_r,
                                    g_proj_sq_x1[sq], 150, col1, clip);
                col2 = ovr10_shade_cliff((byte)elev_fl, (byte)elev_fr, (byte)raw_r, flags, 2);
                ovr07_fill_triangle(g_proj_sq_x2[sq], g_proj_y_top[0] - py_r,
                                    g_proj_sq_x1[sq], 150,
                                    g_proj_sq_x2[sq], 150, col2, clip);
            }

            if (ovr10_tile_flat(col + g_map_seed_y, g_map_seed_x)) {
                ovr07_draw_line(g_proj_sq_x1[sq], g_proj_y_top[0] - py_l,
                                g_proj_sq_x2[sq], g_proj_y_top[0] - py_r,
                                (byte)(col1 - 2), clip);
                ovr07_draw_line(g_proj_sq_x1[sq], g_proj_y_top[0] - py_l + 1,
                                g_proj_sq_x2[sq], g_proj_y_top[0] - py_r + 1,
                                (byte)(col1 - 1), clip);
            }
        }
    }

    for (sq = (int)g_proj_row_start[0]; sq < (int)g_proj_row_end[0]; sq++) {
        col = g_proj_sq_col[sq];
        bldg = (int)ovr10_rel_bldg(col, 0);
        if (bldg != 0) {
            py_l = ovr10_proj_elev(col, -1, &raw_l);
            if (BLDG_WALL_FLAGS(bldg) & 2) {
                ovr06_blit_column(g_bldg_sprites_a[bldg][1],
                                  g_proj_sq_x1[sq],
                                  (int)g_proj_y_tbl[0] - py_l, 16,
                                  99, 16, clip);
                ovr15_block_ent_col(g_proj_sq_x1[sq] - 12);
            }
        }
    }
}

/*
 * Draw foreground row front-facing wall facades on top of entities.
 * Original address: OVR_10:08ee (thunk 12)
 */
void far ovr10_draw_front_walls(RectSeg far *clip)
{
    int sq;
    int col;
    int bldg;

    for (sq = (int)g_proj_row_start[0]; sq < (int)g_proj_row_end[0]; sq++) {
        col = g_proj_sq_col[sq];
        if (col + 47 > 11 && col < 223) {
            bldg = (int)ovr10_rel_bldg(col, 0);
            if (BLDG_WALL_FLAGS(bldg) & 5) {
                ovr06_blit(g_bldg_sprites_a[bldg][2],
                           g_proj_sq_x1[sq], 144, clip, 16, 0);
            }
        }
    }
}

/*
 * Full 3D isometric scene renderer: sky, 9 terrain rows, buildings, walls,
 * foliage, foreground cliff, g_terrain_y[] horizon table, coords, and entities.
 * Original address: OVR_10:0995 (thunk 00)
 */
void far ovr10_render_scene(void)
{
    char coord_buf[81];
    byte pass;
    int span_w;
    int dy_slope;
    int base_y;
    int sx;
    word tri_col;
    int avg_y;
    int col;
    int raw_br, raw_bl, raw_tr, raw_tl;
    int py_br, py_bl, py_tr, py_tl;
    int py_r, py_l;
    byte scales[6];
    int sky_off;
    word bias;
    int bldg;
    byte flags;
    int water_cnt, land_cnt;
    int k;
    word saved_seg;
    int row;
    int sq;
    int min_b;
    int sky_idx;
    word side;

    memcpy(scales, g_row_scales, 6);

    if (g_map_overlay_mode) {
        ovr10_render_mini_3d();
        ovr13_draw_overview_map();
        ovr14_refresh_bottom_bar();
        return;
    }

    ovr13_draw_minimap_2d();
    ovr10_calc_cam_elev();
    ovr23_refresh_build_sprites();

    g_sub_err = 0x24;
    if (g_debug_flag) {
        printf("%d \r", 0x24);
    }

    /* Parallax sky banner */
    sky_off = g_map_seed_y >> 2;
    sky_idx = ((int)g_season_idx + (int)g_cur_season) * 2;
    if (0x14B - sky_off > 11) {
        ovr06_blit(g_sky_banners[sky_idx], 12 - sky_off, 7, &g_view_rect, 16, 0);
    }
    if (0x14C - sky_off < 223) {
        ovr06_blit(g_sky_banners[sky_idx + 1], 0x14C - sky_off, 7, &g_view_rect, 16, 0);
    }
    ovr00_fill_rect(12, 67, 222, 86, 0xF0, g_view_rect.seg);

    g_sub_err = 0x53;
    if (g_debug_flag) {
        printf("%d \r", 0x53);
    }

    /* Back-to-front painter's loop across 9 perspective rows (8..0) */
    for (row = 8; row >= 0; row--) {
        for (sq = (int)g_proj_row_start[row]; sq < (int)g_proj_row_end[row]; sq++) {
            col = g_proj_sq_col[sq];
            py_tl = ovr10_proj_elev(col, row - 1, &raw_tl);
            py_tr = ovr10_proj_elev(col + 1, row - 1, &raw_tr);
            py_bl = ovr10_proj_elev(col, row, &raw_bl);
            py_br = ovr10_proj_elev(col + 1, row, &raw_br);
            flags = ovr10_rel_flags(col, row);

            if ((flags & 4) == 0) {
                if (col < 0) {
                    tri_col = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_bl, flags, 1);
                    ovr07_fill_triangle(g_proj_sq_y1[sq], g_proj_y_bot[row] - py_bl,
                                        g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                        g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
                                        tri_col, &g_view_rect);
                    tri_col = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tr, flags, 2);
                    ovr07_fill_triangle(g_proj_sq_y1[sq], g_proj_y_bot[row] - py_bl,
                                        g_proj_sq_y2[sq], g_proj_y_bot[row] - py_br,
                                        g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
                                        tri_col, &g_view_rect);
                } else {
                    tri_col = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tr, flags, 2);
                    ovr07_fill_triangle(g_proj_sq_y1[sq], g_proj_y_bot[row] - py_bl,
                                        g_proj_sq_y2[sq], g_proj_y_bot[row] - py_br,
                                        g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
                                        tri_col, &g_view_rect);
                    tri_col = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_bl, flags, 1);
                    ovr07_fill_triangle(g_proj_sq_y1[sq], g_proj_y_bot[row] - py_bl,
                                        g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                        g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
                                        tri_col, &g_view_rect);
                }
            } else {
                if (col < 0) {
                    tri_col = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tl, flags, 1);
                    ovr07_fill_triangle(g_proj_sq_y1[sq], g_proj_y_bot[row] - py_bl,
                                        g_proj_sq_y2[sq], g_proj_y_bot[row] - py_br,
                                        g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                        tri_col, &g_view_rect);
                    tri_col = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_br, flags, 2);
                    ovr07_fill_triangle(g_proj_sq_y2[sq], g_proj_y_bot[row] - py_br,
                                        g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                        g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
                                        tri_col, &g_view_rect);
                } else {
                    tri_col = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_br, flags, 2);
                    ovr07_fill_triangle(g_proj_sq_y2[sq], g_proj_y_bot[row] - py_br,
                                        g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                        g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
                                        tri_col, &g_view_rect);
                    tri_col = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tl, flags, 1);
                    ovr07_fill_triangle(g_proj_sq_y1[sq], g_proj_y_bot[row] - py_bl,
                                        g_proj_sq_y2[sq], g_proj_y_bot[row] - py_br,
                                        g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                        tri_col, &g_view_rect);
                }
            }
        }

        /* Buildings, walls & foliage on rows 5..0 (2 passes: ground layer then structures) */
        if (row < 6) {
            for (pass = 0; pass < 2; pass++) {
                for (sq = (int)g_proj_row_start[row]; sq < (int)g_proj_row_end[row]; sq++) {
                    col = g_proj_sq_col[sq];
                    bldg = (int)ovr10_rel_bldg(col, row);
                    g_sub_err = 0x37;
                    if (g_debug_flag) {
                        printf("%d \r", 0x37);
                    }
                    if (bldg >= 248) {
                        printf("Bad House # %d \r", bldg);
                        ovr00_wait_key();
                        continue;
                    }
                    if (bldg == 0) {
                        continue;
                    }
                    if (!((pass == 0 && (BLDG_RENDER_FLAGS(bldg) & 0x800U)) ||
                          (pass != 0 && !(BLDG_RENDER_FLAGS(bldg) & 0x800U)))) {
                        continue;
                    }

                    if (g_bldg_defs[bldg].tile_class < 2) {
                        py_tl = ovr10_proj_elev(col, row - 1, &raw_tl);
                        py_bl = ovr10_proj_elev(col, row, &raw_bl);
                        py_tr = ovr10_proj_elev(col + 1, row - 1, &raw_tr);
                        py_br = ovr10_proj_elev(col + 1, row, &raw_br);
                    } else if (g_bldg_defs[bldg].tile_class < 3) {
                        py_tl = ovr10_proj_elev(col, row - 1, &raw_tl);
                        py_bl = ovr10_proj_elev(col, row, &raw_bl);
                        py_tr = ovr10_proj_elev(col + 2, row - 1, &raw_tr);
                        py_br = ovr10_proj_elev(col + 2, row, &raw_br);
                    } else {
                        py_tl = ovr10_proj_elev(col + 1, row - 1, &raw_tl);
                        py_bl = ovr10_proj_elev(col + 1, row, &raw_bl);
                        py_tr = ovr10_proj_elev(col + 2, row - 1, &raw_tr);
                        py_br = ovr10_proj_elev(col + 2, row, &raw_br);
                    }

                    bias = (word)g_bldg_y_bias[row];
                    avg_y = (py_bl + py_tl + py_tr + py_br) >> 2;
                    min_b = (py_tl - (int)bias < py_tr - (int)bias)
                                ? (py_tl - (int)bias) : (py_tr - (int)bias);
                    if (avg_y < min_b) {
                        avg_y = min_b;
                    }

                    if (BLDG_WALL_FLAGS(bldg) == 0) {
                        if ((BLDG_RENDER_FLAGS(bldg) & 0x20U) == 0) {
                            side = g_proj_sq_side[sq];
                            if (g_bldg_sprites_b[bldg][side] == NULL ||
                                row > 2 || g_tile_bldg_stage > 7) {
                                ovr06_blit(g_bldg_sprites_a[bldg][side],
                                           g_proj_sq_x1[sq],
                                           (int)g_proj_y_tbl[row] - avg_y,
                                           &g_view_rect, scales[row], 0);
                            } else {
                                ovr06_blit(g_bldg_sprites_b[bldg][side],
                                           g_proj_sq_x1[sq],
                                           (int)g_proj_y_tbl[row] - avg_y,
                                           &g_view_rect, scales[row], 0);
                                if (g_tile_bldg_stage > 1) {
                                    ovr06_blit_tinted(g_bldg_sprites_a[bldg][side],
                                                      g_proj_sq_x1[sq],
                                                      (int)g_proj_y_tbl[row] - avg_y,
                                                      &g_view_rect, scales[row], 0, 0,
                                                      (byte)((g_tile_bldg_stage * 255U) >> 3), 0);
                                }
                            }
                        } else {
                            ovr06_blit(g_bldg_sprites_a[bldg][g_cur_season],
                                       g_proj_sq_x1[sq],
                                       (int)g_proj_y_tbl[row] - avg_y,
                                       &g_view_rect, scales[row], 0);
                        }
                    } else {
                        if (BLDG_WALL_FLAGS(bldg) & 0x10) {
                            for (k = 0; k < 6; k++) {
                                ovr06_blit_foliage_line(
                                    g_bldg_sprites_a[bldg][1],
                                    g_bldg_sprites_b[bldg][1],
                                    (g_proj_sq_x1[sq] * (5 - k)) / 5 + (g_proj_sq_x2[sq] * k) / 5,
                                    (((int)g_proj_y_tbl[row] - py_tl) * (5 - k)) / 5 +
                                        (((int)g_proj_y_tbl[row] - py_tr) * k) / 5,
                                    scales[row],
                                    (g_proj_sq_y1[sq] * (5 - k)) / 5 + (g_proj_sq_y2[sq] * k) / 5,
                                    (((int)g_proj_y_tbl[row + 1] - py_bl) * (5 - k)) / 5 +
                                        (((int)g_proj_y_tbl[row + 1] - py_br) * k) / 5,
                                    scales[row + 1],
                                    &g_view_rect, (byte)g_tile_bldg_stage);
                            }
                        }
                        if (BLDG_WALL_FLAGS(bldg) & 0x0A) {
                            if (g_proj_sq_x1[sq] == g_proj_sq_y1[sq]) {
                                ovr06_blit_column(g_bldg_sprites_a[bldg][1],
                                                  g_proj_sq_x1[sq],
                                                  (int)g_proj_y_tbl[row] - py_tl, scales[row],
                                                  (int)g_proj_y_tbl[row + 1] - py_bl, scales[row + 1],
                                                  &g_view_rect);
                            } else {
                                ovr06_blit_slanted(g_bldg_sprites_a[bldg][0],
                                                   g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                                   scales[row],
                                                   g_proj_sq_y1[sq], g_proj_y_bot[row] - py_bl,
                                                   scales[row + 1],
                                                   &g_view_rect, 0);
                            }
                        }
                        if (BLDG_WALL_FLAGS(bldg) & 0x08) {
                            if (g_proj_sq_y2[sq] == g_proj_sq_x2[sq]) {
                                ovr06_blit_column(g_bldg_sprites_a[bldg][1],
                                                  g_proj_sq_x2[sq],
                                                  (int)g_proj_y_tbl[row] - py_tr, scales[row],
                                                  (int)g_proj_y_tbl[row + 1] - py_br, scales[row + 1],
                                                  &g_view_rect);
                            } else {
                                ovr06_blit_slanted(g_bldg_sprites_a[bldg][0],
                                                   g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
                                                   scales[row],
                                                   g_proj_sq_y2[sq], g_proj_y_bot[row] - py_br,
                                                   scales[row + 1],
                                                   &g_view_rect, 0);
                            }
                        }
                        if ((BLDG_WALL_FLAGS(bldg) & 0x04) ||
                            ((BLDG_WALL_FLAGS(bldg) & 0x01) && row != 0)) {
                            ovr06_blit_slanted(g_bldg_sprites_a[bldg][0],
                                               g_proj_sq_x1[sq], g_proj_y_top[row] - py_tl,
                                               scales[row],
                                               g_proj_sq_x2[sq], g_proj_y_top[row] - py_tr,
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

    ovr10_draw_foreground(&g_view_rect);

    /* Populate per-column ground horizon arrays in seg[8] */
    land_cnt = 0;
    water_cnt = 0;
    for (sq = (int)g_proj_row_start[0]; sq < (int)g_proj_row_end[0]; sq++) {
        if (g_proj_sq_x2[sq] > 11 && g_proj_sq_x1[sq] < 223) {
            col = g_proj_sq_col[sq];
            py_l = ovr10_proj_elev(col, -1, &raw_bl);
            py_r = ovr10_proj_elev(col + 1, -1, &raw_br);
            flags = ovr10_rel_flags(col, -1);
            base_y = g_proj_y_top[0] - py_l;
            dy_slope = py_l - py_r;
            span_w = g_proj_sq_x2[sq] - g_proj_sq_x1[sq];

            for (sx = g_proj_sq_x1[sq]; sx <= g_proj_sq_x2[sq]; sx++) {
                if (sx > 11 && sx < 223) {
                    g_terrain_y[sx - 12] = (word)(base_y + (dy_slope * (sx - g_proj_sq_x1[sq])) / span_w);
                    g_terrain_slope[sx - 12] = -dy_slope;
                    if ((flags & 3) == 0) {
                        g_terrain_land[sx - 12] = 1;
                    } else {
                        g_terrain_land[sx - 12] = 0;
                        if (flags & 3) {
                            water_cnt++;
                        }
                        land_cnt++;
                    }
                }
            }
        }
    }

    if (g_clear_ents_on_draw) {
        ovr15_clear_entities();
        g_clear_ents_on_draw = 0;
    }

    g_anim_dirty = 1;
    g_sub_err = 0x26;
    if (g_debug_flag) {
        printf("%d \r", 0x26);
    }

    saved_seg = g_vga_seg;
    g_vga_seg = g_view_rect.seg;
    g_text_x = 0xB6;
    g_text_y = 10;
    if (!g_suppress_msgs) {
        ovr02_draw_line(
            ovr17_vsprintf_ret(coord_buf, "(%d, %d)",
                               ovr24_tile_to_map_x(g_map_seed_y), g_map_seed_x),
            g_font_2, 0x13F, 0xE0);
    }
    g_vga_seg = saved_seg;

    ovr12_draw_entities();

    g_sub_err = 0x27;
    if (g_debug_flag) {
        printf("x:%d y:%d  %x %x %x %x   %x %x %x %x    \r",
               g_map_seed_y, g_map_seed_x,
               (g_map_flags[g_map_seed_x * 148 + g_map_seed_y - 2] >> 4) & 0xF,
               (g_map_flags[g_map_seed_x * 148 + g_map_seed_y - 1] >> 4) & 0xF,
               (g_map_flags[g_map_seed_x * 148 + g_map_seed_y + 0] >> 4) & 0xF,
               (g_map_flags[g_map_seed_x * 148 + g_map_seed_y + 1] >> 4) & 0xF,
               g_map_flags[(g_map_seed_x + 1) * 148 + g_map_seed_y - 2] & 3,
               g_map_flags[(g_map_seed_x + 1) * 148 + g_map_seed_y - 1] & 3,
               g_map_flags[(g_map_seed_x + 1) * 148 + g_map_seed_y + 0] & 3,
               g_map_flags[(g_map_seed_x + 1) * 148 + g_map_seed_y + 1] & 3);
    }

    ovr14_refresh_bottom_bar();
}

/*
 * Offscreen-render and sync both main viewport and minimap with cursor safety.
 * Original address: OVR_10:1db4 (thunk 05)
 */
void far ovr10_redraw_minimap(void)
{
    void far *buf;
    word seg;

    buf = ovr17_alloc(0xFA0FUL);
    seg = FP_SEG(ovr03_align_seg(buf));
    g_view_rect.seg = seg;
    g_mini_rect.seg = seg;

    ovr08_hide_cursor(&g_view_rect);
    ovr08_hide_cursor(&g_mini_rect);
    ovr10_render_scene();
    ovr08_show_cursor(&g_view_rect);
    ovr10_copy_rect(&g_view_rect);
    ovr08_flush_cursor();
    ovr08_show_cursor(&g_mini_rect);
    ovr10_copy_rect(&g_mini_rect);

    g_mini_rect.seg = VGA_SEG;
    g_view_rect.seg = VGA_SEG;
    ovr17_free(buf);
}

/*
 * Offscreen-render and sync only the 3D minimap preview box.
 * Original address: OVR_10:1e76 (thunk 10)
 */
void far ovr10_redraw_mini_3d(void)
{
    void far *buf;
    word seg;

    buf = ovr17_alloc(0xFA0FUL);
    seg = FP_SEG(ovr03_align_seg(buf));
    g_mini_rect.seg = seg;

    ovr08_hide_cursor(&g_mini_rect);
    ovr10_render_mini_3d();
    ovr08_show_cursor(&g_mini_rect);
    ovr10_copy_rect(&g_mini_rect);
    ovr08_flush_cursor();

    g_mini_rect.seg = VGA_SEG;
    ovr17_free(buf);
}

/*
 * Offscreen-render and blit both viewports without cursor hide/show wrapper.
 * Original address: OVR_10:1efc (thunk 08)
 */
void far ovr10_redraw_scene_raw(void)
{
    void far *buf;
    word seg;

    buf = ovr17_alloc(0xFA0FUL);
    seg = FP_SEG(ovr03_align_seg(buf));
    g_view_rect.seg = seg;
    g_mini_rect.seg = seg;

    g_sub_err = 0x22;
    ovr10_render_scene();
    g_sub_err = 0x23;

    ovr10_copy_rect(&g_view_rect);
    ovr10_copy_rect(&g_mini_rect);

    g_mini_rect.seg = VGA_SEG;
    g_view_rect.seg = VGA_SEG;
    ovr17_free(buf);
}

/*
 * Render the 3-row 3D miniature preview in the top-right minimap box (while in 2D map mode).
 * Original address: OVR_10:1f99 (thunk 14)
 */
void far ovr10_render_mini_3d(void)
{
    byte scales[6];
    int avg_y;
    int raw_br, raw_bl;
    int raw_tr, raw_tl;
    int py_br, py_bl, py_tr, py_tl;
    int py_r, py_l;
    int bldg;
    int sky_off;
    word bias;
    int row;
    int sq;
    int col;
    int sky_idx;
    int min_b;
    byte flags;
    byte col1, col2;
    word side;

    memcpy(scales, &g_mini_y_tbl[4], 6);

    if (!ovr01_can_toggle_view()) {
        ovr13_draw_minimap_2d();
        return;
    }

    sky_off = (g_map_seed_y * 6) >> 6;
    sky_idx = ((int)g_season_idx + (int)g_cur_season) * 2;
    if (0x166 - sky_off > 0xEE) {
        ovr06_blit(g_sky_banners[sky_idx], 0xEF - sky_off, 7, &g_mini_rect, 6, 0);
    }
    if (0x167 - sky_off < 0x135) {
        ovr06_blit(g_sky_banners[sky_idx + 1], 0x22F - sky_off, 7, &g_mini_rect, 6, 0);
    }
    ovr00_fill_rect(0xEF, 0x1D, 0x134, 0x24, 0xF0, g_mini_rect.seg);

    ovr10_calc_cam_elev();

    for (row = 2; row >= 0; row--) {
        for (sq = (int)g_mini_row_start[row]; sq < (int)g_mini_row_end[row]; sq++) {
            col = g_mini_sq_col[sq];
            py_tl = ovr10_proj_elev(col, row - 1, &raw_tl) / 3;
            py_tr = ovr10_proj_elev(col + 1, row - 1, &raw_tr) / 3;
            py_bl = ovr10_proj_elev(col, row, &raw_bl) / 3;
            py_br = ovr10_proj_elev(col + 1, row, &raw_br) / 3;
            flags = ovr10_rel_flags(col, row);

            if ((flags & 4) == 0) {
                if (col < 0) {
                    col1 = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_bl, flags, 1);
                    ovr07_fill_triangle(g_mini_sq_y1[sq], g_mini_y_bot[row] - py_bl,
                                        g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                        g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                        col1, &g_mini_rect);
                    col2 = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tr, flags, 2);
                    ovr07_fill_triangle(g_mini_sq_y1[sq], g_mini_y_bot[row] - py_bl,
                                        g_mini_sq_y2[sq], g_mini_y_bot[row] - py_br,
                                        g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                        col2, &g_mini_rect);
                } else {
                    col1 = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tr, flags, 2);
                    ovr07_fill_triangle(g_mini_sq_y1[sq], g_mini_y_bot[row] - py_bl,
                                        g_mini_sq_y2[sq], g_mini_y_bot[row] - py_br,
                                        g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                        col1, &g_mini_rect);
                    col2 = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_bl, flags, 1);
                    ovr07_fill_triangle(g_mini_sq_y1[sq], g_mini_y_bot[row] - py_bl,
                                        g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                        g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                        col2, &g_mini_rect);
                }
            } else {
                if (col < 0) {
                    col1 = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tl, flags, 1);
                    ovr07_fill_triangle(g_mini_sq_y1[sq], g_mini_y_bot[row] - py_bl,
                                        g_mini_sq_y2[sq], g_mini_y_bot[row] - py_br,
                                        g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                        col1, &g_mini_rect);
                    col2 = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_br, flags, 2);
                    ovr07_fill_triangle(g_mini_sq_y2[sq], g_mini_y_bot[row] - py_br,
                                        g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                        g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                        col2, &g_mini_rect);
                } else {
                    col1 = ovr10_shade_tri((byte)raw_tl, (byte)raw_tr, (byte)raw_br, flags, 2);
                    ovr07_fill_triangle(g_mini_sq_y2[sq], g_mini_y_bot[row] - py_br,
                                        g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                        g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                        col1, &g_mini_rect);
                    col2 = ovr10_shade_tri((byte)raw_bl, (byte)raw_br, (byte)raw_tl, flags, 1);
                    ovr07_fill_triangle(g_mini_sq_y1[sq], g_mini_y_bot[row] - py_bl,
                                        g_mini_sq_y2[sq], g_mini_y_bot[row] - py_br,
                                        g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                        col2, &g_mini_rect);
                }
            }
        }

        for (sq = (int)g_mini_row_start[row]; sq < (int)g_mini_row_end[row]; sq++) {
            col = g_mini_sq_col[sq];
            bldg = (int)ovr10_rel_bldg(col, row);
            if (bldg == 0) {
                continue;
            }
            py_tl = ovr10_proj_elev(col, row - 1, &raw_tl) / 3;
            py_bl = ovr10_proj_elev(col, row, &raw_bl) / 3;
            if (g_bldg_defs[bldg].tile_class < 2) {
                py_tr = ovr10_proj_elev(col + 1, row - 1, &raw_tr) / 3;
                py_br = ovr10_proj_elev(col + 1, row, &raw_br) / 3;
            } else if (g_bldg_defs[bldg].tile_class < 3) {
                py_tr = ovr10_proj_elev(col + 2, row - 1, &raw_tr) / 3;
                py_br = ovr10_proj_elev(col + 2, row, &raw_br) / 3;
            } else {
                py_tr = ovr10_proj_elev(col + 4, row - 1, &raw_tr) / 3;
                py_br = ovr10_proj_elev(col + 4, row, &raw_br) / 3;
            }

            avg_y = (py_bl + py_tl + py_tr + py_br) >> 2;
            bias = (word)g_bldg_y_bias[row + 2];
            min_b = (py_tl - (int)bias < py_tr - (int)bias)
                        ? (py_tl - (int)bias) : (py_tr - (int)bias);
            if (avg_y < min_b) {
                avg_y = min_b;
            }

            if (BLDG_WALL_FLAGS(bldg) == 0) {
                if ((BLDG_RENDER_FLAGS(bldg) & 0x20U) == 0) {
                    side = g_mini_sq_side[sq];
                    if (g_bldg_sprites_b[bldg][side] == NULL ||
                        row > 1 || g_tile_bldg_stage > 7) {
                        ovr06_blit(g_bldg_sprites_a[bldg][side],
                                   g_mini_sq_x1[sq],
                                   (int)g_mini_y_tbl[row] - avg_y,
                                   &g_mini_rect, scales[row + 2], 0);
                    } else {
                        ovr06_blit(g_bldg_sprites_b[bldg][side],
                                   g_mini_sq_x1[sq],
                                   (int)g_mini_y_tbl[row] - avg_y,
                                   &g_mini_rect, scales[row + 2], 0);
                        if (g_tile_bldg_stage > 1) {
                            ovr06_blit_tinted(g_bldg_sprites_a[bldg][side],
                                              g_mini_sq_x1[sq],
                                              (int)g_mini_y_tbl[row] - avg_y,
                                              &g_mini_rect, scales[row + 2], 0, 0,
                                              (byte)((g_tile_bldg_stage * 255U) >> 3), 0);
                        }
                    }
                } else {
                    ovr06_blit(g_bldg_sprites_a[bldg][g_cur_season],
                               g_mini_sq_x1[sq],
                               (int)g_mini_y_tbl[row] - avg_y,
                               &g_mini_rect, scales[row + 2], 0);
                }
            } else {
                if (BLDG_WALL_FLAGS(bldg) & 0x0A) {
                    if (g_mini_sq_x1[sq] == g_mini_sq_y1[sq]) {
                        ovr06_blit_column(g_bldg_sprites_a[bldg][1],
                                          g_mini_sq_x1[sq],
                                          (int)g_mini_y_tbl[row] - py_tl, scales[row + 2],
                                          (int)g_mini_y_tbl[row + 1] - py_bl, scales[row + 3],
                                          &g_mini_rect);
                    } else {
                        ovr06_blit_slanted(g_bldg_sprites_a[bldg][0],
                                           g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                           scales[row + 2],
                                           g_mini_sq_y1[sq], g_mini_y_bot[row] - py_bl,
                                           scales[row + 3],
                                           &g_mini_rect, 0);
                    }
                }
                if (BLDG_WALL_FLAGS(bldg) & 0x08) {
                    if (g_mini_sq_y2[sq] == g_mini_sq_x2[sq]) {
                        ovr06_blit_column(g_bldg_sprites_a[bldg][1],
                                          g_mini_sq_x2[sq],
                                          (int)g_mini_y_tbl[row] - py_tr, scales[row + 2],
                                          (int)g_mini_y_tbl[row + 1] - py_br, scales[row + 3],
                                          &g_mini_rect);
                    } else {
                        ovr06_blit_slanted(g_bldg_sprites_a[bldg][0],
                                           g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                           scales[row + 2],
                                           g_mini_sq_y2[sq], g_mini_y_bot[row] - py_br,
                                           scales[row + 3],
                                           &g_mini_rect, 0);
                    }
                }
                if ((BLDG_WALL_FLAGS(bldg) & 0x04) ||
                    ((BLDG_WALL_FLAGS(bldg) & 0x01) && row != 0)) {
                    ovr06_blit_slanted(g_bldg_sprites_a[bldg][0],
                                       g_mini_sq_x1[sq], g_mini_y_top[row] - py_tl,
                                       scales[row + 2],
                                       g_mini_sq_x2[sq], g_mini_y_top[row] - py_tr,
                                       scales[row + 2],
                                       &g_mini_rect, 0);
                }
            }
        }
    }

    /* Minimap foreground cliff skirt */
    for (sq = (int)g_mini_row_start[0]; sq < (int)g_mini_row_end[0]; sq++) {
        if (g_mini_sq_x2[sq] > 0xEE && g_mini_sq_x1[sq] < 0x135) {
            col = g_mini_sq_col[sq];
            raw_tl = ovr10_rel_elev(col, -2);
            raw_tr = ovr10_rel_elev(col + 1, -2);
            py_l = ovr10_proj_elev(col, -1, &raw_bl) / 3;
            py_r = ovr10_proj_elev(col + 1, -1, &raw_br) / 3;
            flags = ovr10_rel_flags(col, -1);

            if ((flags & 4) == 0) {
                col1 = ovr10_shade_cliff((byte)raw_bl, (byte)raw_br, (byte)raw_tr, flags, 2);
                ovr07_fill_triangle(g_mini_sq_x1[sq], g_mini_y_top[0] - py_l,
                                    g_mini_sq_x2[sq], g_mini_y_top[0] - py_r,
                                    g_mini_sq_x2[sq], 0x36, col1, &g_mini_rect);
                col2 = ovr10_shade_cliff((byte)raw_tl, (byte)raw_tr, (byte)raw_bl, flags, 1);
                ovr07_fill_triangle(g_mini_sq_x1[sq], g_mini_y_top[0] - py_l,
                                    g_mini_sq_x1[sq], 0x36,
                                    g_mini_sq_x2[sq], 0x36, col2, &g_mini_rect);
            } else {
                col1 = ovr10_shade_cliff((byte)raw_bl, (byte)raw_br, (byte)raw_tl, flags, 1);
                ovr07_fill_triangle(g_mini_sq_x1[sq], g_mini_y_top[0] - py_l,
                                    g_mini_sq_x2[sq], g_mini_y_top[0] - py_r,
                                    g_mini_sq_x1[sq], 0x36, col1, &g_mini_rect);
                col2 = ovr10_shade_cliff((byte)raw_tl, (byte)raw_tr, (byte)raw_br, flags, 2);
                ovr07_fill_triangle(g_mini_sq_x2[sq], g_mini_y_top[0] - py_r,
                                    g_mini_sq_x1[sq], 0x36,
                                    g_mini_sq_x2[sq], 0x36, col2, &g_mini_rect);
            }

            if (ovr10_tile_flat(col + g_map_seed_y, g_map_seed_x)) {
                ovr07_draw_line(g_mini_sq_x1[sq], g_mini_y_top[0] - py_l,
                                g_mini_sq_x2[sq], g_mini_y_top[0] - py_r,
                                (byte)(col1 - 1), &g_mini_rect);
            }
        }
    }

    for (sq = (int)g_mini_row_start[0]; sq < (int)g_mini_row_end[0]; sq++) {
        col = g_mini_sq_col[sq];
        bldg = (int)ovr10_rel_bldg(col, 0);
        if (BLDG_WALL_FLAGS(bldg) & 2) {
            py_l = ovr10_proj_elev(col, -1, &raw_bl) / 3;
            ovr06_blit_column(g_bldg_sprites_a[bldg][1],
                              g_mini_sq_x1[sq],
                              (int)g_mini_y_tbl[0] - py_l, 6,
                              0x27, 6, &g_mini_rect);
        }
        if (BLDG_WALL_FLAGS(bldg) & 1) {
            ovr06_blit(g_bldg_sprites_a[bldg][2],
                       g_mini_sq_x1[sq], 0x33, &g_mini_rect, scales[2], 0);
        }
    }
}

/*
 * Return 1 if tile (x, y) is dry land with front-edge elevation difference < 9.
 * Original address: OVR_10:306b (thunk 02)
 */
byte far ovr10_tile_flat(int x, int y)
{
    int e1, e2;
    int lo, hi;

    if (x < 0 || y < 0 || x + 1 > 147 || y + 1 > 59) {
        g_flat_fail_reason = 2;
        return 0;
    }

    if ((g_map_flags[y * 148 + x] & 3) == 0 &&
        (g_map_flags[(y + 1) * 148 + x] & 3) == 0) {
        e1 = (int)g_map_elev[(y + 1) * 148 + x];
        e2 = (int)g_map_elev[(y + 1) * 148 + x + 1];
        lo = (e2 < e1) ? e2 : e1;
        hi = (e2 > e1) ? e2 : e1;
        if (hi - lo < 9) {
            g_flat_fail_reason = 3;
            return 1;
        }
        return 0;
    }

    g_flat_fail_reason = 1;
    return 0;
}

/*
 * Classify tile (x, y) terrain slope/water type:
 * 0 = water, 1 = shoreline (adjacent to water), 2 = mountain/steep, 3 = hill, 4 = flat plains.
 * Original address: OVR_10:3172 (thunk 13)
 */
byte far ovr10_tile_slope_class(int x, int y)
{
    word f = g_map_flags[y * 148 + x];
    byte e_bl, e_br, e_tl, e_tr;
    byte s1, s2;

    if (f & 3) {
        return 0;
    }

    if ((g_map_flags[(y - 1) * 148 + x - 1] |
         g_map_flags[(y - 1) * 148 + x    ] |
         g_map_flags[(y - 1) * 148 + x + 1] |
         g_map_flags[ y      * 148 + x - 1] |
         g_map_flags[ y      * 148 + x + 1] |
         g_map_flags[(y + 1) * 148 + x - 1] |
         g_map_flags[(y + 1) * 148 + x    ] |
         g_map_flags[(y + 1) * 148 + x + 1]) & 3) {
        return 1;
    }

    e_bl = (byte)g_map_elev[(y + 1) * 148 + x];
    e_br = (byte)g_map_elev[(y + 1) * 148 + x + 1];
    e_tl = (byte)g_map_elev[ y      * 148 + x];
    e_tr = (byte)g_map_elev[ y      * 148 + x + 1];

    if ((f & 4) == 0) {
        s1 = ovr00_fn_014b(e_tl, e_tr, e_br);
        s2 = ovr00_fn_014b(e_bl, e_br, e_tl);
    } else {
        s1 = ovr00_fn_014b(e_tl, e_tr, e_bl);
        s2 = ovr00_fn_014b(e_bl, e_br, e_tr);
    }

    if (s1 < 0xFA && s2 < 0xFA) {
        if (s1 < 0xF5 && s2 < 0xF5) {
            return 2;
        }
        return 3;
    }
    return 4;
}
