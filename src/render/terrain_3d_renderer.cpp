/*
 * terrain_3d_renderer.cpp: Read-only 3D isometric terrain, building, wall,
 *                          foliage, foreground cutaway & 3D minimap renderer.
 */
#include <cstdio>
#include <cstring>

#include "data_tables.hpp"
#include "gfx.hpp"
#include "renderer.hpp"

namespace stronghold {

i16 Terrain3DRenderer::rel_elev(i16 dx, i16 dy) const noexcept
{
    const i16 mx = static_cast<i16>(dx + world_.map_seed_y);
    const i16 my = static_cast<i16>(world_.map_seed_x - dy);

    return static_cast<i16>(world_.map.elev(mx, my));
}

u8 Terrain3DRenderer::rel_flags(i16 dx, i16 dy) const noexcept
{
    const i16 mx = static_cast<i16>(dx + world_.map_seed_y);
    const i16 my = static_cast<i16>(world_.map_seed_x - dy);

    if (world_.map.in_bounds(mx, my)) {
        return static_cast<u8>(world_.map.flags(mx, my) & 0xFFU);
    }
    return 3U;
}

i16 Terrain3DRenderer::proj_elev(i16 dx, i16 dy, i16 *raw_elev) const noexcept
{
    *raw_elev = rel_elev(dx, dy);
    const i16 h = static_cast<i16>((*raw_elev - hud_.cam_base_elev) * 3);
    if (h < 0) {
        return static_cast<i16>((static_cast<i32>(h) * static_cast<i32>(HudState::kElevScale[static_cast<size_t>(dy + 1)])) / 16);
    }
    return static_cast<i16>((static_cast<i32>(h) * static_cast<i32>(HudState::kElevScale[static_cast<size_t>(dy + 1)])) >> 4);
}

u8 Terrain3DRenderer::rel_bldg(i16 dx, i16 dy, u16 *out_stage) const noexcept
{
    const i16 mx = static_cast<i16>(dx + world_.map_seed_y);
    const i16 my = static_cast<i16>(world_.map_seed_x - dy);

    if (world_.map.in_bounds(mx, my)) {
        const u16 tile_idx = world_.map.obj(mx, my);
        if (out_stage != nullptr) {
            *out_stage = static_cast<u16>(world_.tile_defs[tile_idx].condition);
        }
        return world_.tile_defs[tile_idx].bldg_id;
    }
    if (out_stage != nullptr) {
        *out_stage = 0U;
    }
    return 0U;
}

void Terrain3DRenderer::calc_cam_elev() noexcept
{
    i16 raw;

    hud_.cam_base_elev = 0;
    i16 min_h = proj_elev(-1, -1, &raw);
    i16 max_h = min_h;

    i16 h = proj_elev(0, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = proj_elev(1, -1, &raw);
    if (h < min_h) min_h = h;
    if (h > max_h) max_h = h;

    h = proj_elev(2, -1, &raw);
    if (h < min_h) min_h = h;

    h = proj_elev(-2, -1, &raw);
    if (h < min_h) min_h = h;

    if (max_h - min_h > 90) {
        min_h = static_cast<i16>(max_h - 90);
    }
    hud_.cam_base_elev = static_cast<i16>(min_h / 3);
}

u8 Terrain3DRenderer::shade_tri(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask) noexcept
{
    if (flags & mask) {
        return 0xE2U;
    }
    return gfx_slope_shade_a(e1, e2, e3);
}

u8 Terrain3DRenderer::shade_cliff(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask) noexcept
{
    if (flags & mask) {
        return 0xE2U;
    }
    return gfx_slope_shade_b(e1, e2, e3);
}

void Terrain3DRenderer::copy_rect(const RectBuf *rect) const
{
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, rect->fb, video_.screen_fb());
    video_.commit_truecolor_rect(rect->x1, rect->y1, rect->x2, rect->y2);
    video_.present_rect(rect->x1, rect->y1, rect->x2, rect->y2);
}

void Terrain3DRenderer::draw_foreground(RectBuf *clip)
{
    i16 raw_l;
    i16 raw_r;

    for (i16 sq = static_cast<i16>(hud_.proj_row_start[0]); sq < static_cast<i16>(hud_.proj_row_end[0]); sq++) {
        if (hud_.proj_sq_x2[sq] > 11 && hud_.proj_sq_x1[sq] < 223) {
            const i16 col = hud_.proj_sq_col[sq];
            const i16 elev_fl = rel_elev(col, -2);
            const i16 elev_fr = rel_elev(static_cast<i16>(col + 1), -2);
            const i16 py_l = proj_elev(col, -1, &raw_l);
            const i16 py_r = proj_elev(static_cast<i16>(col + 1), -1, &raw_r);
            const u8 flags = rel_flags(col, -1);
            u8 col1;
            u8 col2;

            if ((flags & 4U) == 0U) {
                col1 = shade_cliff(static_cast<u8>(raw_l), static_cast<u8>(raw_r), static_cast<u8>(elev_fr), flags, 2U);
                geom_fill_triangle(hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[0] - py_l),
                                   hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[0] - py_r),
                                   hud_.proj_sq_x2[sq], 150, col1, clip);
                col2 = shade_cliff(static_cast<u8>(elev_fl), static_cast<u8>(elev_fr), static_cast<u8>(raw_l), flags, 1U);
                geom_fill_triangle(hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[0] - py_l),
                                   hud_.proj_sq_x1[sq], 150,
                                   hud_.proj_sq_x2[sq], 150, col2, clip);
            } else {
                col1 = shade_cliff(static_cast<u8>(raw_l), static_cast<u8>(raw_r), static_cast<u8>(elev_fl), flags, 1U);
                geom_fill_triangle(hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[0] - py_l),
                                   hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[0] - py_r),
                                   hud_.proj_sq_x1[sq], 150, col1, clip);
                col2 = shade_cliff(static_cast<u8>(elev_fl), static_cast<u8>(elev_fr), static_cast<u8>(raw_r), flags, 2U);
                geom_fill_triangle(hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[0] - py_r),
                                   hud_.proj_sq_x1[sq], 150,
                                   hud_.proj_sq_x2[sq], 150, col2, clip);
            }

            if (world_.map.is_flat(static_cast<i16>(col + world_.map_seed_y), world_.map_seed_x)) {
                geom_draw_line(hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[0] - py_l),
                               hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[0] - py_r),
                               static_cast<u8>(col1 - 2U), clip);
                geom_draw_line(hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[0] - py_l + 1),
                               hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[0] - py_r + 1),
                               static_cast<u8>(col1 - 1U), clip);
            }
        }
    }

    hud_.wall_block_count = 0U;
    for (i16 sq = static_cast<i16>(hud_.proj_row_start[0]); sq < static_cast<i16>(hud_.proj_row_end[0]); sq++) {
        const i16 col = hud_.proj_sq_col[sq];
        const i16 bldg = static_cast<i16>(rel_bldg(col, 0));
        if (bldg != 0) {
            const i16 py_l = proj_elev(col, -1, &raw_l);
            if (kBldgDefs[bldg].wall_flags & 2U) {
                blitter_.blit_column(assets_.bldg_sprites_a[bldg][1],
                                     hud_.proj_sq_x1[sq],
                                     static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[0]) - py_l), 16,
                                     99, 16, clip);
                if (hud_.wall_block_count < hud_.wall_block_cols.size()) {
                    hud_.wall_block_cols[hud_.wall_block_count++] = static_cast<i16>(hud_.proj_sq_x1[sq] - 12);
                }
            }
        }
    }
}

void Terrain3DRenderer::draw_front_walls(RectBuf *clip) const
{
    if (use_sota()) {
        for (i16 col = -3; col <= 3; col++) {
            const i16 bldg = static_cast<i16>(rel_bldg(col, 0));
            if (bldg != 0 && (kBldgDefs[bldg].wall_flags & 5U) != 0U) {
                i16 sx = 0;
                i16 ground_sy = 0;
                u8 scale_16 = 16U;
                float cz = 0.0f;
                if (sota_.project_row0_slot(col, 1, sx, ground_sy, scale_16, cz) &&
                    sx + 47 > 11 && sx < 223) {
                    blitter_.blit(assets_.bldg_sprites_a[bldg][2], sx, 144, clip, scale_16, 0);
                }
            }
        }
        return;
    }

    for (i16 sq = static_cast<i16>(hud_.proj_row_start[0]); sq < static_cast<i16>(hud_.proj_row_end[0]); sq++) {
        const i16 col = hud_.proj_sq_col[sq];
        if (col + 47 > 11 && col < 223) {
            const i16 bldg = static_cast<i16>(rel_bldg(col, 0));
            if (kBldgDefs[bldg].wall_flags & 5U) {
                blitter_.blit(assets_.bldg_sprites_a[bldg][2],
                              hud_.proj_sq_x1[sq], 144, clip, 16, 0);
            }
        }
    }
}

void Terrain3DRenderer::render_terrain_and_horizon()
{
    char coord_buf[81];

    (void)battle_;

    if (use_sota()) {
        sota_.render_viewport(world_, hud_, assets_, blitter_, video_, hud_.view_rect, false);
        gfx_fill_rect(12, 7, 222, 150, kTrueColorSentinel, hud_.view_rect.fb);
        video_.set_truecolor_rect(12, 7, 222, 150, true);
    } else {
        video_.clear_truecolor_if_overlaps(12, 7, 222, 150);

        u8 scales[6];
        i16 raw_br, raw_bl, raw_tr, raw_tl;
        i16 py_br, py_bl, py_tr, py_tl;

        std::memcpy(scales, HudState::kRowScales.data(), 6U);

        /* Parallax sky banner */
        const i16 sky_off = static_cast<i16>(world_.map_seed_y >> 2);
        const i16 sky_idx = static_cast<i16>((static_cast<i16>(world_.season_idx) + static_cast<i16>(world_.cur_season)) * 2);
        if (0x14B - sky_off > 11) {
            blitter_.blit(assets_.sky_banners[sky_idx], static_cast<i16>(12 - sky_off), 7, &hud_.view_rect, 16, 0);
        }
        if (0x14C - sky_off < 223) {
            blitter_.blit(assets_.sky_banners[sky_idx + 1], static_cast<i16>(0x14C - sky_off), 7, &hud_.view_rect, 16, 0);
        }
        gfx_fill_rect(12, 67, 222, 86, 0xF0U, hud_.view_rect.fb);

    /* Back-to-front painter's loop across 9 perspective rows (8..0) */
    for (i16 row = 8; row >= 0; row--) {
        for (i16 sq = static_cast<i16>(hud_.proj_row_start[row]); sq < static_cast<i16>(hud_.proj_row_end[row]); sq++) {
            const i16 col = hud_.proj_sq_col[sq];
            py_tl = proj_elev(col, static_cast<i16>(row - 1), &raw_tl);
            py_tr = proj_elev(static_cast<i16>(col + 1), static_cast<i16>(row - 1), &raw_tr);
            py_bl = proj_elev(col, row, &raw_bl);
            py_br = proj_elev(static_cast<i16>(col + 1), row, &raw_br);
            const u8 flags = rel_flags(col, row);
            u16 tri_col;

            if ((flags & 4U) == 0U) {
                if (col < 0) {
                    tri_col = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_bl), flags, 1U);
                    geom_fill_triangle(hud_.proj_sq_y1[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_bl),
                                       hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                       hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                       tri_col, &hud_.view_rect);
                    tri_col = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tr), flags, 2U);
                    geom_fill_triangle(hud_.proj_sq_y1[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_bl),
                                       hud_.proj_sq_y2[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_br),
                                       hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                       tri_col, &hud_.view_rect);
                } else {
                    tri_col = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tr), flags, 2U);
                    geom_fill_triangle(hud_.proj_sq_y1[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_bl),
                                       hud_.proj_sq_y2[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_br),
                                       hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                       tri_col, &hud_.view_rect);
                    tri_col = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_bl), flags, 1U);
                    geom_fill_triangle(hud_.proj_sq_y1[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_bl),
                                       hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                       hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                       tri_col, &hud_.view_rect);
                }
            } else {
                if (col < 0) {
                    tri_col = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tl), flags, 1U);
                    geom_fill_triangle(hud_.proj_sq_y1[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_bl),
                                       hud_.proj_sq_y2[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_br),
                                       hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                       tri_col, &hud_.view_rect);
                    tri_col = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_br), flags, 2U);
                    geom_fill_triangle(hud_.proj_sq_y2[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_br),
                                       hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                       hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                       tri_col, &hud_.view_rect);
                } else {
                    tri_col = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_br), flags, 2U);
                    geom_fill_triangle(hud_.proj_sq_y2[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_br),
                                       hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                       hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                       tri_col, &hud_.view_rect);
                    tri_col = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tl), flags, 1U);
                    geom_fill_triangle(hud_.proj_sq_y1[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_bl),
                                       hud_.proj_sq_y2[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_br),
                                       hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                       tri_col, &hud_.view_rect);
                }
            }
        }

        /* Buildings, walls & foliage on rows 5..0 (2 passes: ground layer then structures) */
        if (row < 6) {
            for (u8 pass = 0U; pass < 2U; pass++) {
                for (i16 sq = static_cast<i16>(hud_.proj_row_start[row]); sq < static_cast<i16>(hud_.proj_row_end[row]); sq++) {
                    const i16 col = hud_.proj_sq_col[sq];
                    u16 bldg_stage = 0U;
                    const i16 bldg = static_cast<i16>(rel_bldg(col, row, &bldg_stage));
                    if (bldg >= 248) {
                        std::printf("Bad House # %d \r", static_cast<int>(bldg));
                        continue;
                    }
                    if (bldg == 0) {
                        continue;
                    }
                    if (!((pass == 0U && (kBldgDefs[bldg].flags & to_raw(BldgFlag::GroundLayer))) ||
                          (pass != 0U && !(kBldgDefs[bldg].flags & to_raw(BldgFlag::GroundLayer))))) {
                        continue;
                    }

                    if (kBldgDefs[bldg].width_tiles < 2) {
                        py_tl = proj_elev(col, static_cast<i16>(row - 1), &raw_tl);
                        py_bl = proj_elev(col, row, &raw_bl);
                        py_tr = proj_elev(static_cast<i16>(col + 1), static_cast<i16>(row - 1), &raw_tr);
                        py_br = proj_elev(static_cast<i16>(col + 1), row, &raw_br);
                    } else if (kBldgDefs[bldg].width_tiles < 3) {
                        py_tl = proj_elev(col, static_cast<i16>(row - 1), &raw_tl);
                        py_bl = proj_elev(col, row, &raw_bl);
                        py_tr = proj_elev(static_cast<i16>(col + 2), static_cast<i16>(row - 1), &raw_tr);
                        py_br = proj_elev(static_cast<i16>(col + 2), row, &raw_br);
                    } else {
                        py_tl = proj_elev(static_cast<i16>(col + 1), static_cast<i16>(row - 1), &raw_tl);
                        py_bl = proj_elev(static_cast<i16>(col + 1), row, &raw_bl);
                        py_tr = proj_elev(static_cast<i16>(col + 2), static_cast<i16>(row - 1), &raw_tr);
                        py_br = proj_elev(static_cast<i16>(col + 2), row, &raw_br);
                    }

                    const u16 bias = static_cast<u16>(HudState::kBldgYBias[row]);
                    i16 avg_y = static_cast<i16>((py_bl + py_tl + py_tr + py_br) >> 2);
                    const i16 min_b = static_cast<i16>((py_tl - static_cast<i16>(bias) < py_tr - static_cast<i16>(bias))
                                                       ? (py_tl - static_cast<i16>(bias))
                                                       : (py_tr - static_cast<i16>(bias)));
                    if (avg_y < min_b) {
                        avg_y = min_b;
                    }

                    if (kBldgDefs[bldg].wall_flags == 0U) {
                        if ((kBldgDefs[bldg].flags & to_raw(BldgFlag::Tree)) == 0U) {
                            const u16 side = hud_.proj_sq_side[sq];
                            if (assets_.bldg_sprites_b[bldg][side] == nullptr ||
                                row > 2 || bldg_stage > 7U) {
                                blitter_.blit(assets_.bldg_sprites_a[bldg][side],
                                              hud_.proj_sq_x1[sq],
                                              static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) - avg_y),
                                              &hud_.view_rect, scales[row], 0);
                            } else {
                                blitter_.blit(assets_.bldg_sprites_b[bldg][side],
                                              hud_.proj_sq_x1[sq],
                                              static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) - avg_y),
                                              &hud_.view_rect, scales[row], 0);
                                if (bldg_stage > 1U) {
                                    blitter_.blit_tinted(assets_.bldg_sprites_a[bldg][side],
                                                         hud_.proj_sq_x1[sq],
                                                         static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) - avg_y),
                                                         &hud_.view_rect, scales[row], 0, 0,
                                                         static_cast<u8>((bldg_stage * 255U) >> 3), 0);
                                }
                            }
                        } else {
                            blitter_.blit(assets_.bldg_sprites_a[bldg][world_.cur_season],
                                          hud_.proj_sq_x1[sq],
                                          static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) - avg_y),
                                          &hud_.view_rect, scales[row], 0);
                        }
                    } else {
                        if (kBldgDefs[bldg].wall_flags & 0x10U) {
                            for (i16 k = 0; k < 6; k++) {
                                blitter_.blit_foliage_line(
                                    assets_.bldg_sprites_a[bldg][1],
                                    assets_.bldg_sprites_b[bldg][1],
                                    static_cast<i16>((hud_.proj_sq_x1[sq] * (5 - k)) / 5 + (hud_.proj_sq_x2[sq] * k) / 5),
                                    static_cast<i16>(((static_cast<i16>(HudState::kProjYTbl[row]) - py_tl) * (5 - k)) / 5 +
                                                     ((static_cast<i16>(HudState::kProjYTbl[row]) - py_tr) * k) / 5),
                                    scales[row],
                                    static_cast<i16>((hud_.proj_sq_y1[sq] * (5 - k)) / 5 + (hud_.proj_sq_y2[sq] * k) / 5),
                                    static_cast<i16>(((static_cast<i16>(HudState::kProjYTbl[row + 1]) - py_bl) * (5 - k)) / 5 +
                                                     ((static_cast<i16>(HudState::kProjYTbl[row + 1]) - py_br) * k) / 5),
                                    scales[row + 1],
                                    &hud_.view_rect, static_cast<u8>(bldg_stage));
                            }
                        }
                        if (kBldgDefs[bldg].wall_flags & 0x0AU) {
                            if (hud_.proj_sq_x1[sq] == hud_.proj_sq_y1[sq]) {
                                blitter_.blit_column(assets_.bldg_sprites_a[bldg][1],
                                                     hud_.proj_sq_x1[sq],
                                                     static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) - py_tl), scales[row],
                                                     static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row + 1]) - py_bl), scales[row + 1],
                                                     &hud_.view_rect);
                            } else {
                                blitter_.blit_slanted(assets_.bldg_sprites_a[bldg][0],
                                                      hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                                      scales[row],
                                                      hud_.proj_sq_y1[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_bl),
                                                      scales[row + 1],
                                                      &hud_.view_rect, 0);
                            }
                        }
                        if (kBldgDefs[bldg].wall_flags & 0x08U) {
                            if (hud_.proj_sq_y2[sq] == hud_.proj_sq_x2[sq]) {
                                blitter_.blit_column(assets_.bldg_sprites_a[bldg][1],
                                                     hud_.proj_sq_x2[sq],
                                                     static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) - py_tr), scales[row],
                                                     static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row + 1]) - py_br), scales[row + 1],
                                                     &hud_.view_rect);
                            } else {
                                blitter_.blit_slanted(assets_.bldg_sprites_a[bldg][0],
                                                      hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                                      scales[row],
                                                      hud_.proj_sq_y2[sq], static_cast<i16>(hud_.proj_y_bot[row] - py_br),
                                                      scales[row + 1],
                                                      &hud_.view_rect, 0);
                            }
                        }
                        if ((kBldgDefs[bldg].wall_flags & 0x04U) ||
                            ((kBldgDefs[bldg].wall_flags & 0x01U) && row != 0)) {
                            blitter_.blit_slanted(assets_.bldg_sprites_a[bldg][0],
                                                  hud_.proj_sq_x1[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tl),
                                                  scales[row],
                                                  hud_.proj_sq_x2[sq], static_cast<i16>(hud_.proj_y_top[row] - py_tr),
                                                  scales[row],
                                                  &hud_.view_rect, 0);
                        }
                    }
                }
            }
        }
    }

    draw_foreground(&hud_.view_rect);

    /* Populate per-column ground horizon arrays */
    for (i16 sq = static_cast<i16>(hud_.proj_row_start[0]); sq < static_cast<i16>(hud_.proj_row_end[0]); sq++) {
        if (hud_.proj_sq_x2[sq] > 11 && hud_.proj_sq_x1[sq] < 223) {
            const i16 col = hud_.proj_sq_col[sq];
            const i16 py_l = proj_elev(col, -1, &raw_bl);
            const i16 py_r = proj_elev(static_cast<i16>(col + 1), -1, &raw_br);
            const u8 flags = rel_flags(col, -1);
            const i16 base_y = static_cast<i16>(hud_.proj_y_top[0] - py_l);
            const i16 dy_slope = static_cast<i16>(py_l - py_r);
            const i16 span_w = static_cast<i16>(hud_.proj_sq_x2[sq] - hud_.proj_sq_x1[sq]);

            for (i16 sx = hud_.proj_sq_x1[sq]; sx <= hud_.proj_sq_x2[sq]; sx++) {
                if (sx > 11 && sx < 223) {
                    hud_.terrain_y[static_cast<size_t>(sx - 12)] =
                        static_cast<u16>(base_y + (static_cast<i32>(dy_slope) * static_cast<i32>(sx - hud_.proj_sq_x1[sq])) / span_w);
                    hud_.terrain_slope[static_cast<size_t>(sx - 12)] = static_cast<i16>(-dy_slope);
                    hud_.terrain_land[static_cast<size_t>(sx - 12)] = ((flags & 3U) == 0U) ? 1U : 0U;
                }
            }
        }
        }
    }

    hud_.anim_dirty = 1U;

    u8 *saved_fb = hud_.vga_fb;
    hud_.vga_fb = hud_.view_rect.fb;
    hud_.text_x = 0xB6U;
    hud_.text_y = 10U;
    if (!config_.suppress_msgs) {
        font_.draw_line(
            AssetStore::sprintf(coord_buf, "(%d, %d)",
                                static_cast<int>(BattleSim::tile_to_map_x(world_.map_seed_y)),
                                static_cast<int>(world_.map_seed_x)),
            assets_.font_2, 0x13F, 0xE0);
    }
    hud_.vga_fb = saved_fb;
}

void Terrain3DRenderer::render_mini_3d(bool can_toggle_view, Map2DRenderer &map2d)
{
    if (!can_toggle_view) {
        map2d.draw_minimap();
        return;
    }

    if (use_sota()) {
        calc_cam_elev();
        sota_.render_viewport(world_, hud_, assets_, blitter_, video_, hud_.mini_rect, true);
        gfx_fill_rect(239, 7, 308, 54, kTrueColorSentinel, hud_.mini_rect.fb);
        video_.set_truecolor_rect(239, 7, 308, 54, true);
        return;
    }

    video_.clear_truecolor_if_overlaps(239, 7, 308, 54);

    u8 scales[6];
    i16 raw_br, raw_bl;
    i16 raw_tr, raw_tl;
    i16 py_br, py_bl, py_tr, py_tl;

    std::memcpy(scales, &HudState::kMiniYTbl[4], 6U);

    const i16 sky_off = static_cast<i16>((world_.map_seed_y * 6) >> 6);
    const i16 sky_idx = static_cast<i16>((static_cast<i16>(world_.season_idx) + static_cast<i16>(world_.cur_season)) * 2);
    if (0x166 - sky_off > 0xEE) {
        blitter_.blit(assets_.sky_banners[sky_idx], static_cast<i16>(0xEF - sky_off), 7, &hud_.mini_rect, 6, 0);
    }
    if (0x167 - sky_off < 0x135) {
        blitter_.blit(assets_.sky_banners[sky_idx + 1], static_cast<i16>(0x22F - sky_off), 7, &hud_.mini_rect, 6, 0);
    }
    gfx_fill_rect(0xEF, 0x1D, 0x134, 0x24, 0xF0U, hud_.mini_rect.fb);

    calc_cam_elev();

    for (i16 row = 2; row >= 0; row--) {
        for (i16 sq = static_cast<i16>(hud_.mini_row_start[row]); sq < static_cast<i16>(hud_.mini_row_end[row]); sq++) {
            const i16 col = hud_.mini_sq_col[sq];
            py_tl = static_cast<i16>(proj_elev(col, static_cast<i16>(row - 1), &raw_tl) / 3);
            py_tr = static_cast<i16>(proj_elev(static_cast<i16>(col + 1), static_cast<i16>(row - 1), &raw_tr) / 3);
            py_bl = static_cast<i16>(proj_elev(col, row, &raw_bl) / 3);
            py_br = static_cast<i16>(proj_elev(static_cast<i16>(col + 1), row, &raw_br) / 3);
            const u8 flags = rel_flags(col, row);
            u8 col1, col2;

            if ((flags & 4U) == 0U) {
                if (col < 0) {
                    col1 = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_bl), flags, 1U);
                    geom_fill_triangle(hud_.mini_sq_y1[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_bl),
                                       hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                       hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                       col1, &hud_.mini_rect);
                    col2 = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tr), flags, 2U);
                    geom_fill_triangle(hud_.mini_sq_y1[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_bl),
                                       hud_.mini_sq_y2[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_br),
                                       hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                       col2, &hud_.mini_rect);
                } else {
                    col1 = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tr), flags, 2U);
                    geom_fill_triangle(hud_.mini_sq_y1[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_bl),
                                       hud_.mini_sq_y2[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_br),
                                       hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                       col1, &hud_.mini_rect);
                    col2 = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_bl), flags, 1U);
                    geom_fill_triangle(hud_.mini_sq_y1[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_bl),
                                       hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                       hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                       col2, &hud_.mini_rect);
                }
            } else {
                if (col < 0) {
                    col1 = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tl), flags, 1U);
                    geom_fill_triangle(hud_.mini_sq_y1[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_bl),
                                       hud_.mini_sq_y2[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_br),
                                       hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                       col1, &hud_.mini_rect);
                    col2 = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_br), flags, 2U);
                    geom_fill_triangle(hud_.mini_sq_y2[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_br),
                                       hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                       hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                       col2, &hud_.mini_rect);
                } else {
                    col1 = shade_tri(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_br), flags, 2U);
                    geom_fill_triangle(hud_.mini_sq_y2[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_br),
                                       hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                       hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                       col1, &hud_.mini_rect);
                    col2 = shade_tri(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tl), flags, 1U);
                    geom_fill_triangle(hud_.mini_sq_y1[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_bl),
                                       hud_.mini_sq_y2[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_br),
                                       hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                       col2, &hud_.mini_rect);
                }
            }
        }

        for (i16 sq = static_cast<i16>(hud_.mini_row_start[row]); sq < static_cast<i16>(hud_.mini_row_end[row]); sq++) {
            const i16 col = hud_.mini_sq_col[sq];
            u16 bldg_stage = 0U;
            const i16 bldg = static_cast<i16>(rel_bldg(col, row, &bldg_stage));
            if (bldg == 0) {
                continue;
            }
            py_tl = static_cast<i16>(proj_elev(col, static_cast<i16>(row - 1), &raw_tl) / 3);
            py_bl = static_cast<i16>(proj_elev(col, row, &raw_bl) / 3);
            if (kBldgDefs[bldg].width_tiles < 2) {
                py_tr = static_cast<i16>(proj_elev(static_cast<i16>(col + 1), static_cast<i16>(row - 1), &raw_tr) / 3);
                py_br = static_cast<i16>(proj_elev(static_cast<i16>(col + 1), row, &raw_br) / 3);
            } else if (kBldgDefs[bldg].width_tiles < 3) {
                py_tr = static_cast<i16>(proj_elev(static_cast<i16>(col + 2), static_cast<i16>(row - 1), &raw_tr) / 3);
                py_br = static_cast<i16>(proj_elev(static_cast<i16>(col + 2), row, &raw_br) / 3);
            } else {
                py_tr = static_cast<i16>(proj_elev(static_cast<i16>(col + 4), static_cast<i16>(row - 1), &raw_tr) / 3);
                py_br = static_cast<i16>(proj_elev(static_cast<i16>(col + 4), row, &raw_br) / 3);
            }

            i16 avg_y = static_cast<i16>((py_bl + py_tl + py_tr + py_br) >> 2);
            const u16 bias = static_cast<u16>(HudState::kBldgYBias[row + 2]);
            const i16 min_b = static_cast<i16>((py_tl - static_cast<i16>(bias) < py_tr - static_cast<i16>(bias))
                                               ? (py_tl - static_cast<i16>(bias))
                                               : (py_tr - static_cast<i16>(bias)));
            if (avg_y < min_b) {
                avg_y = min_b;
            }

            if (kBldgDefs[bldg].wall_flags == 0U) {
                if ((kBldgDefs[bldg].flags & to_raw(BldgFlag::Tree)) == 0U) {
                    const u16 side = hud_.mini_sq_side[sq];
                    if (assets_.bldg_sprites_b[bldg][side] == nullptr ||
                        row > 1 || bldg_stage > 7U) {
                        blitter_.blit(assets_.bldg_sprites_a[bldg][side],
                                      hud_.mini_sq_x1[sq],
                                      static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) - avg_y),
                                      &hud_.mini_rect, scales[row + 2], 0);
                    } else {
                        blitter_.blit(assets_.bldg_sprites_b[bldg][side],
                                      hud_.mini_sq_x1[sq],
                                      static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) - avg_y),
                                      &hud_.mini_rect, scales[row + 2], 0);
                        if (bldg_stage > 1U) {
                            blitter_.blit_tinted(assets_.bldg_sprites_a[bldg][side],
                                                 hud_.mini_sq_x1[sq],
                                                 static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) - avg_y),
                                                 &hud_.mini_rect, scales[row + 2], 0, 0,
                                                 static_cast<u8>((bldg_stage * 255U) >> 3), 0);
                        }
                    }
                } else {
                    blitter_.blit(assets_.bldg_sprites_a[bldg][world_.cur_season],
                                  hud_.mini_sq_x1[sq],
                                  static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) - avg_y),
                                  &hud_.mini_rect, scales[row + 2], 0);
                }
            } else {
                if (kBldgDefs[bldg].wall_flags & 0x0AU) {
                    if (hud_.mini_sq_x1[sq] == hud_.mini_sq_y1[sq]) {
                        blitter_.blit_column(assets_.bldg_sprites_a[bldg][1],
                                             hud_.mini_sq_x1[sq],
                                             static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) - py_tl), scales[row + 2],
                                             static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row + 1]) - py_bl), scales[row + 3],
                                             &hud_.mini_rect);
                    } else {
                        blitter_.blit_slanted(assets_.bldg_sprites_a[bldg][0],
                                              hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                              scales[row + 2],
                                              hud_.mini_sq_y1[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_bl),
                                              scales[row + 3],
                                              &hud_.mini_rect, 0);
                    }
                }
                if (kBldgDefs[bldg].wall_flags & 0x08U) {
                    if (hud_.mini_sq_y2[sq] == hud_.mini_sq_x2[sq]) {
                        blitter_.blit_column(assets_.bldg_sprites_a[bldg][1],
                                             hud_.mini_sq_x2[sq],
                                             static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) - py_tr), scales[row + 2],
                                             static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row + 1]) - py_br), scales[row + 3],
                                             &hud_.mini_rect);
                    } else {
                        blitter_.blit_slanted(assets_.bldg_sprites_a[bldg][0],
                                              hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                              scales[row + 2],
                                              hud_.mini_sq_y2[sq], static_cast<i16>(hud_.mini_y_bot[row] - py_br),
                                              scales[row + 3],
                                              &hud_.mini_rect, 0);
                    }
                }
                if ((kBldgDefs[bldg].wall_flags & 0x04U) ||
                    ((kBldgDefs[bldg].wall_flags & 0x01U) && row != 0)) {
                    blitter_.blit_slanted(assets_.bldg_sprites_a[bldg][0],
                                          hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tl),
                                          scales[row + 2],
                                          hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[row] - py_tr),
                                          scales[row + 2],
                                          &hud_.mini_rect, 0);
                }
            }
        }
    }

    /* Minimap foreground cliff skirt */
    for (i16 sq = static_cast<i16>(hud_.mini_row_start[0]); sq < static_cast<i16>(hud_.mini_row_end[0]); sq++) {
        if (hud_.mini_sq_x2[sq] > 0xEE && hud_.mini_sq_x1[sq] < 0x135) {
            const i16 col = hud_.mini_sq_col[sq];
            raw_tl = rel_elev(col, -2);
            raw_tr = rel_elev(static_cast<i16>(col + 1), -2);
            const i16 py_l = static_cast<i16>(proj_elev(col, -1, &raw_bl) / 3);
            const i16 py_r = static_cast<i16>(proj_elev(static_cast<i16>(col + 1), -1, &raw_br) / 3);
            const u8 flags = rel_flags(col, -1);
            u8 col1, col2;

            if ((flags & 4U) == 0U) {
                col1 = shade_cliff(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tr), flags, 2U);
                geom_fill_triangle(hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[0] - py_l),
                                   hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[0] - py_r),
                                   hud_.mini_sq_x2[sq], 0x36, col1, &hud_.mini_rect);
                col2 = shade_cliff(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_bl), flags, 1U);
                geom_fill_triangle(hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[0] - py_l),
                                   hud_.mini_sq_x1[sq], 0x36,
                                   hud_.mini_sq_x2[sq], 0x36, col2, &hud_.mini_rect);
            } else {
                col1 = shade_cliff(static_cast<u8>(raw_bl), static_cast<u8>(raw_br), static_cast<u8>(raw_tl), flags, 1U);
                geom_fill_triangle(hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[0] - py_l),
                                   hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[0] - py_r),
                                   hud_.mini_sq_x1[sq], 0x36, col1, &hud_.mini_rect);
                col2 = shade_cliff(static_cast<u8>(raw_tl), static_cast<u8>(raw_tr), static_cast<u8>(raw_br), flags, 2U);
                geom_fill_triangle(hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[0] - py_r),
                                   hud_.mini_sq_x1[sq], 0x36,
                                   hud_.mini_sq_x2[sq], 0x36, col2, &hud_.mini_rect);
            }

            if (world_.map.is_flat(static_cast<i16>(col + world_.map_seed_y), world_.map_seed_x)) {
                geom_draw_line(hud_.mini_sq_x1[sq], static_cast<i16>(hud_.mini_y_top[0] - py_l),
                               hud_.mini_sq_x2[sq], static_cast<i16>(hud_.mini_y_top[0] - py_r),
                               static_cast<u8>(col1 - 1U), &hud_.mini_rect);
            }
        }
    }

    for (i16 sq = static_cast<i16>(hud_.mini_row_start[0]); sq < static_cast<i16>(hud_.mini_row_end[0]); sq++) {
        const i16 col = hud_.mini_sq_col[sq];
        const i16 bldg = static_cast<i16>(rel_bldg(col, 0));
        if (kBldgDefs[bldg].wall_flags & 2U) {
            const i16 py_l = static_cast<i16>(proj_elev(col, -1, &raw_bl) / 3);
            blitter_.blit_column(assets_.bldg_sprites_a[bldg][1],
                                 hud_.mini_sq_x1[sq],
                                 static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[0]) - py_l), 6,
                                 0x27, 6, &hud_.mini_rect);
        }
        if (kBldgDefs[bldg].wall_flags & 1U) {
            blitter_.blit(assets_.bldg_sprites_a[bldg][2],
                          hud_.mini_sq_x1[sq], 0x33, &hud_.mini_rect, scales[2], 0);
        }
    }
}

} // namespace stronghold
