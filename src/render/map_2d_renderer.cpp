/*
 * map_2d_renderer.cpp: Read-only 2D strategic overview & minimap renderer
 *                      (zero camera mutations, zero cursor/input coupling).
 */
#include "data_tables.hpp"
#include "sim.hpp"
#include "gfx.hpp"
#include "renderer.hpp"

namespace stronghold {

namespace {

constexpr i16 kMapW = 148;
constexpr i16 kMapH = 60;

} // namespace

u8 render2d_get_pixel(i16 x, i16 y, const RectBuf *rect)
{
    return Map2DRenderer::get_pixel(x, y, rect);
}

void render2d_draw_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb)
{
    Map2DRenderer::draw_wall(x, y, f_above, f_here, fb);
}

u8 Map2DRenderer::get_pixel(i16 x, i16 y, const RectBuf *rect) noexcept
{
    return rect->fb[static_cast<i32>(y) * 320 + static_cast<i32>(x)];
}

i16 Map2DRenderer::get_elev(i16 dx, i16 dy) const noexcept
{
    const i16 mx = static_cast<i16>(hud_.view_2d_x + dx);
    const i16 my = static_cast<i16>(hud_.view_2d_y + dy);

    if (mx >= 0 && mx < kMapW && my >= 0 && my < kMapH) {
        return static_cast<i16>(world_.map_elev[static_cast<i32>(my) * kMapW + mx]);
    }
    return 0;
}

u16 Map2DRenderer::get_flags(i16 dx, i16 dy) const noexcept
{
    const i16 mx = static_cast<i16>(hud_.view_2d_x + dx);
    const i16 my = static_cast<i16>(hud_.view_2d_y + dy);

    if (mx >= 0 && mx < kMapW && my >= 0 && my < kMapH) {
        return world_.map_flags[static_cast<i32>(my) * kMapW + mx];
    }
    return 0U;
}

u8 Map2DRenderer::unit_matches_filter(i16 unit_idx) const noexcept
{
    const Unit *u = &world_.units[static_cast<size_t>(unit_idx)];

    if (hud_.unit_filter_mode != -2) {
        if (u->level < kUnitLvlMin[static_cast<u8>(hud_.unit_filter_mode)] ||
            u->level > kUnitLvlMax[static_cast<u8>(hud_.unit_filter_mode)]) {
            return 0U;
        }
    }

    if (hud_.unit_filter_reg == -1) {
        return static_cast<u8>(kUnitDefs[u->unit_type].side == 0U);
    }
    return static_cast<u8>(static_cast<i8>(u->region_idx) == hud_.unit_filter_reg);
}

void Map2DRenderer::draw_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb) noexcept
{
    u8 *p = fb + static_cast<i32>(y) * 320 + static_cast<i32>(x);

    if ((f_above & 1U) != 0U) {
        p[320] = 0xFDU;
        p[321] = 0xFDU;
    }
    if ((f_above & 2U) != 0U) {
        p[0]   = 0xFDU;
        p[320] = 0xFDU;
    }
    if ((f_here & 2U) != 0U) {
        p[640] = 0xFDU;
        if ((f_here & 1U) != 0U) {
            p[641] = 0xFDU;
        }
    }
}

void Map2DRenderer::step_sun_anim(u32 current_ticks)
{
    if (hud_.in_menu == 0U) {
        hud_.sun_anim_tick = current_ticks;
        if (hud_.sun_anim_frame > 5U) {
            hud_.sun_anim_frame = 0U;
        }
        sprite_blit_rle(assets_, assets_.sun_anim_frames[hud_.sun_anim_frame], 0xDB93U, video_.screen_fb());
        hud_.sun_anim_frame++;
    }
}

void Map2DRenderer::apply_alert_palette_cycle(u32 current_ticks)
{
    static constexpr u8 pal_ef[2][3] = { { 0x3F, 0x00, 0x00 }, { 0x3F, 0x3F, 0x3F } };
    static constexpr u8 pal_ee[2][3] = { { 0x20, 0x20, 0x20 }, { 0x3F, 0x3F, 0x3F } };
    static constexpr u8 pal_eb[2][3] = { { 0x3F, 0x28, 0x00 }, { 0x3F, 0x30, 0x00 } };

    hud_.pal_cycle_tick = current_ticks;
    hud_.pal_cycle_toggle = static_cast<u8>(hud_.pal_cycle_toggle == 0U ? 1U : 0U);
    gfx_set_palette_range(video_, pal_ef[hud_.pal_cycle_toggle], 0xEF, 1);
    gfx_set_palette_range(video_, pal_ee[hud_.pal_cycle_toggle], 0xEE, 1);
    gfx_set_palette_range(video_, pal_eb[hud_.pal_cycle_toggle], 0xEB, 1);
}

void Map2DRenderer::draw_minimap_units_filtered()
{
    (void)battle_;
    for (u16 i = 0U; i < world_.unit_count; i++) {
        const Unit *u = &world_.units[i];
        const i16 ux = u->x;
        const i16 uy = static_cast<i16>(u->y + 1);
        const i16 unit_type = static_cast<i16>(u->unit_type);

        if ((u->in_combat != 0U || kUnitDefs[unit_type].side == 0U ||
             config_.debug_flag != 0U ||
             (world_.map_flags[static_cast<i32>(uy - 1) * kMapW + ux] & 8U) != 0U) &&
            unit_matches_filter(static_cast<i16>(i)) != 0U &&
            ux >= hud_.mini_2d_x && ux <= hud_.mini_2d_x + 34 &&
            uy >= hud_.mini_2d_y && uy <= hud_.mini_2d_y + 15) {
            const i16 sy = static_cast<i16>((uy - hud_.mini_2d_y) * 3 + 7);
            const i16 sx = static_cast<i16>((ux - hud_.mini_2d_x) * 2 + 0xEF);
            u8 col = get_pixel(sx, sy, &hud_.mini_rect);

            if (u->in_combat != 0U) {
                col = 0xEFU;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0U) {
                col = 0xEBU;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0U) {
                col = 0xEEU;
            } else if (col != 0xEFU && col != 0xEEU && col != 0xEBU) {
                col = (kUnitDefs[u->unit_type].side != 0U) ? 0xEAU : 0xFFU;
            }
            gfx_hline_clip(sx, sx, sy, col, &hud_.mini_rect);
            gfx_hline_clip(static_cast<i16>(sx + 1), static_cast<i16>(sx + 1), sy, 0xECU, &hud_.mini_rect);
        }
    }
}

void Map2DRenderer::draw_minimap_units()
{
    if (hud_.unit_filter_mode != -1) {
        draw_minimap_units_filtered();
        return;
    }

    for (u16 i = 0U; i < world_.unit_count; i++) {
        const Unit *u = &world_.units[i];
        const i16 ux = u->x;
        const i16 uy = static_cast<i16>(u->y + 1);
        const i16 unit_type = static_cast<i16>(u->unit_type);

        if ((u->in_combat != 0U || kUnitDefs[unit_type].side == 0U ||
             (world_.map_flags[static_cast<i32>(uy - 1) * kMapW + ux] & 8U) != 0U) &&
            ux >= hud_.mini_2d_x && ux <= hud_.mini_2d_x + 34 &&
            uy >= hud_.mini_2d_y && uy <= hud_.mini_2d_y + 15) {
            const i16 sy = static_cast<i16>((uy - hud_.mini_2d_y) * 3 + 7);
            const i16 sx = static_cast<i16>((ux - hud_.mini_2d_x) * 2 + 0xEF);
            u8 col = get_pixel(sx, sy, &hud_.mini_rect);

            if (u->in_combat != 0U) {
                col = 0xEFU;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0U) {
                col = 0xEBU;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0U) {
                col = 0xEEU;
            } else if (col != 0xEFU && col != 0xEEU && col != 0xEBU) {
                col = (kUnitDefs[u->unit_type].side != 0U) ? 0xEAU : 0xFFU;
            }
            gfx_hline_clip(sx, sx, sy, col, &hud_.mini_rect);
            gfx_hline_clip(static_cast<i16>(sx + 1), static_cast<i16>(sx + 1), sy, 0xECU, &hud_.mini_rect);
        }
    }
}

void Map2DRenderer::draw_minimap_castles()
{
    const u8 player_reg = kingdom_find_player_region(world_);
    for (u8 i = 0U; i < world_.region_count; i++) {
        const Region *reg = world_.regions[i].get();
        if (reg->is_active != 0U) {
            const i16 cx = reg->castle_x;
            const i16 cy = reg->castle_y;
            if ((reg->side == 0U || config_.debug_flag != 0U ||
                 (world_.map_flags[static_cast<i32>(cy) * kMapW + cx] & 8U) != 0U) &&
                cx >= hud_.mini_2d_x && cx <= hud_.mini_2d_x + 34 &&
                cy + 1 >= hud_.mini_2d_y && cy <= hud_.mini_2d_y + 15) {
                const i16 sy = static_cast<i16>((cy - hud_.mini_2d_y) * 3);
                const i16 sx = static_cast<i16>((cx - hud_.mini_2d_x) * 2);
                if (player_reg == i) {
                    gfx_hline_clip(static_cast<i16>(sx + 0xEB), static_cast<i16>(sx + 0xF2), static_cast<i16>(sy + 9),  0x75U, &hud_.mini_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 0xEB), static_cast<i16>(sx + 0xF2), static_cast<i16>(sy + 10), 0x75U, &hud_.mini_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 0xEB), static_cast<i16>(sx + 0xF2), static_cast<i16>(sy + 11), 0x75U, &hud_.mini_rect);
                } else {
                    gfx_hline_clip(static_cast<i16>(sx + 0xED), static_cast<i16>(sx + 0xF0), static_cast<i16>(sy + 9),  0x75U, &hud_.mini_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 0xED), static_cast<i16>(sx + 0xF0), static_cast<i16>(sy + 10), 0x75U, &hud_.mini_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 0xED), static_cast<i16>(sx + 0xF0), static_cast<i16>(sy + 11), 0x75U, &hud_.mini_rect);
                }
            }
        }
    }
}

void Map2DRenderer::draw_minimap()
{
    u8 *dst_fb = hud_.mini_rect.fb;

    hud_.mini_2d_x = static_cast<i16>(world_.map_seed_y - 17);
    hud_.mini_2d_y = static_cast<i16>(world_.map_seed_x - 8);
    if (hud_.mini_2d_x < 0) hud_.mini_2d_x = 0;
    if (hud_.mini_2d_y < 0) hud_.mini_2d_y = 0;
    if (hud_.mini_2d_x + 34 > 146) hud_.mini_2d_x = 112;
    if (hud_.mini_2d_y + 15 > 58)  hud_.mini_2d_y = 43;

    i16 py = 7;
    for (i16 row = 0; row < 16; row++) {
        const i16 my = static_cast<i16>(hud_.mini_2d_y + row);
        i16 px = 0xEF;
        const i8 *elev_top = world_.map_elev.data() + static_cast<i32>(my) * kMapW + hud_.mini_2d_x;
        const i8 *elev_bot = elev_top + kMapW;
        const u16 *fl_cur   = world_.map_flags.data() + static_cast<i32>(my) * kMapW + hud_.mini_2d_x;
        const u16 *fl_above = (my > 0) ? (fl_cur - kMapW) : fl_cur;

        i16 e_br = *elev_bot++;
        i16 e_tr = *elev_top++;

        for (i16 col = 0; col < 35; col++) {
            const i16 e_bl = e_br;
            const i16 e_tl = e_tr;
            e_br = *elev_bot++;
            e_tr = *elev_top++;
            const u16 f_cur   = *fl_cur++;
            const u16 f_above = *fl_above++;
            u8 c1, c2;

            if ((f_cur & 4U) != 0U) {
                c2 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_bl), static_cast<u8>(e_br), static_cast<u8>(e_tr), static_cast<u8>(f_cur), 2U);
                c1 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_tl), static_cast<u8>(e_tr), static_cast<u8>(e_bl), static_cast<u8>(f_cur), 1U);
                gfx_draw_map_slash(px, static_cast<u8>(py), c1, c2, dst_fb);
            } else {
                c2 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_bl), static_cast<u8>(e_br), static_cast<u8>(e_tl), static_cast<u8>(f_cur), 1U);
                c1 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_tl), static_cast<u8>(e_tr), static_cast<u8>(e_br), static_cast<u8>(f_cur), 2U);
                gfx_draw_map_backslash(px, static_cast<u8>(py), c1, c2, dst_fb);
            }

            if (((f_cur | f_above) & 0xC000U) != 0U) {
                draw_wall(px, py, static_cast<u8>(f_above >> 14), static_cast<u8>(f_cur >> 14), dst_fb);
            }
            px = static_cast<i16>(px + 2);
        }
        py = static_cast<i16>(py + 3);
    }

    draw_minimap_castles();

    const i16 bx = static_cast<i16>((world_.map_seed_y - hud_.mini_2d_x) * 2 + 0xEA);
    const i16 by = static_cast<i16>((world_.map_seed_x - hud_.mini_2d_y) * 3 + 8);
    gfx_hline_clip(bx, static_cast<i16>(bx + 9), by,     0xE0U, &hud_.mini_rect);
    gfx_hline_clip(bx, static_cast<i16>(bx + 9), static_cast<i16>(by + 4), 0xE0U, &hud_.mini_rect);
    geom_fill_rect(bx,     by, bx,     static_cast<i16>(by + 4), 0xE0U, &hud_.mini_rect);
    geom_fill_rect(static_cast<i16>(bx + 9), by, static_cast<i16>(bx + 9), static_cast<i16>(by + 4), 0xE0U, &hud_.mini_rect);

    draw_minimap_units();
}

void Map2DRenderer::draw_overview_tile(i16 dx, i16 dy)
{
    const i16 px = static_cast<i16>(dx * 2 + 12);
    const i16 py = static_cast<i16>(dy * 3 + 7);
    const i16 e_bl = get_elev(dx, static_cast<i16>(dy + 1));
    const i16 e_tl = get_elev(dx, dy);
    const i16 e_br = get_elev(static_cast<i16>(dx + 1), static_cast<i16>(dy + 1));
    const i16 e_tr = get_elev(static_cast<i16>(dx + 1), dy);
    const u16 fl   = get_flags(dx, dy);

    if ((fl & 4U) != 0U) {
        u8 c = Terrain3DRenderer::shade_tri(static_cast<u8>(e_tl), static_cast<u8>(e_tr), static_cast<u8>(e_bl), static_cast<u8>(fl), 1U);
        gfx_hline_clip(px, static_cast<i16>(px + 1), py,     c, &hud_.view_rect);
        gfx_hline_clip(px, px,            static_cast<i16>(py + 1), c, &hud_.view_rect);

        c = Terrain3DRenderer::shade_tri(static_cast<u8>(e_bl), static_cast<u8>(e_br), static_cast<u8>(e_tr), static_cast<u8>(fl), 2U);
        gfx_hline_clip(static_cast<i16>(px + 1), static_cast<i16>(px + 1), static_cast<i16>(py + 1), c, &hud_.view_rect);
        gfx_hline_clip(px,            static_cast<i16>(px + 1), static_cast<i16>(py + 2), c, &hud_.view_rect);
    } else {
        u8 c = Terrain3DRenderer::shade_tri(static_cast<u8>(e_tl), static_cast<u8>(e_tr), static_cast<u8>(e_br), static_cast<u8>(fl), 2U);
        gfx_hline_clip(px,            static_cast<i16>(px + 1), py,     c, &hud_.view_rect);
        gfx_hline_clip(static_cast<i16>(px + 1), static_cast<i16>(px + 1), static_cast<i16>(py + 1), c, &hud_.view_rect);

        c = Terrain3DRenderer::shade_tri(static_cast<u8>(e_bl), static_cast<u8>(e_br), static_cast<u8>(e_tl), static_cast<u8>(fl), 1U);
        gfx_hline_clip(px, px,            static_cast<i16>(py + 1), c, &hud_.view_rect);
        gfx_hline_clip(px, static_cast<i16>(px + 1), static_cast<i16>(py + 2), c, &hud_.view_rect);
    }
}

void Map2DRenderer::draw_overview_units_filtered()
{
    for (u16 i = 0U; i < world_.unit_count; i++) {
        const Unit *u = &world_.units[i];
        const i16 ux = u->x;
        const i16 uy = static_cast<i16>(u->y + 1);
        const i16 unit_type = static_cast<i16>(u->unit_type);

        if ((u->in_combat != 0U || kUnitDefs[unit_type].side == 0U ||
             config_.debug_flag != 0U ||
             (world_.map_flags[static_cast<i32>(uy - 1) * kMapW + ux] & 8U) != 0U) &&
            unit_matches_filter(static_cast<i16>(i)) != 0U &&
            ux >= hud_.view_2d_x && ux <= hud_.view_2d_x + 105 &&
            uy >= hud_.view_2d_y && uy <= hud_.view_2d_y + 47) {
            const i16 sy = static_cast<i16>((uy - hud_.view_2d_y) * 3 + 7);
            const i16 sx = static_cast<i16>((ux - hud_.view_2d_x) * 2 + 12);
            u8 col = get_pixel(sx, sy, &hud_.view_rect);

            if (u->in_combat != 0U) {
                col = 0xEFU;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0U) {
                col = 0xEBU;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0U) {
                col = 0xEEU;
            } else if (col != 0xEFU && col != 0xEEU && col != 0xEBU) {
                col = (kUnitDefs[u->unit_type].side != 0U) ? 0xEAU : 0xFFU;
            }
            gfx_hline_clip(sx, sx, sy, col, &hud_.view_rect);
            gfx_hline_clip(static_cast<i16>(sx + 1), static_cast<i16>(sx + 1), sy, 0xECU, &hud_.view_rect);
        }
    }
}

void Map2DRenderer::draw_overview_units()
{
    if (hud_.unit_filter_mode != -1) {
        draw_overview_units_filtered();
        return;
    }

    for (u16 i = 0U; i < world_.unit_count; i++) {
        const Unit *u = &world_.units[i];
        const i16 ux = u->x;
        const i16 uy = static_cast<i16>(u->y + 1);
        const i16 unit_type = static_cast<i16>(u->unit_type);

        if ((u->in_combat != 0U || kUnitDefs[unit_type].side == 0U ||
             config_.debug_flag != 0U ||
             (world_.map_flags[static_cast<i32>(uy - 1) * kMapW + ux] & 8U) != 0U) &&
            ux >= hud_.view_2d_x && ux <= hud_.view_2d_x + 105 &&
            uy >= hud_.view_2d_y && uy <= hud_.view_2d_y + 47) {
            const i16 sy = static_cast<i16>((uy - hud_.view_2d_y) * 3 + 7);
            const i16 sx = static_cast<i16>((ux - hud_.view_2d_x) * 2 + 12);
            u8 col = get_pixel(sx, sy, &hud_.view_rect);

            if (u->in_combat != 0U) {
                col = 0xEFU;
            } else if ((u->status_flags & to_raw(UnitStatus::Diseased)) != 0U) {
                col = 0xEBU;
            } else if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0U) {
                col = 0xEEU;
            } else if (col != 0xEFU && col != 0xEEU && col != 0xEBU) {
                col = (kUnitDefs[u->unit_type].side != 0U) ? 0xEAU : 0xFFU;
            }
            gfx_hline_clip(sx, sx, sy, col, &hud_.view_rect);
            gfx_hline_clip(static_cast<i16>(sx + 1), static_cast<i16>(sx + 1), sy, 0xECU, &hud_.view_rect);
        }
    }
}

void Map2DRenderer::draw_overview_castles()
{
    if (hud_.bldg_filter_type != -1) {
        return;
    }

    const u8 player_reg = kingdom_find_player_region(world_);
    for (u8 i = 0U; i < world_.region_count; i++) {
        const Region *reg = world_.regions[i].get();
        if (reg->is_active != 0U) {
            const i16 cx = reg->castle_x;
            const i16 cy = reg->castle_y;
            if ((reg->side == 0U || config_.debug_flag != 0U ||
                 (world_.map_flags[static_cast<i32>(cy) * kMapW + cx] & 8U) != 0U) &&
                cx >= hud_.view_2d_x && cx <= hud_.view_2d_x + 105 &&
                cy >= hud_.view_2d_y && cy <= hud_.view_2d_y + 47) {
                const i16 sy = static_cast<i16>((cy - hud_.view_2d_y) * 3);
                const i16 sx = static_cast<i16>((cx - hud_.view_2d_x) * 2);
                if (player_reg == i) {
                    gfx_hline_clip(static_cast<i16>(sx + 8),  static_cast<i16>(sx + 15), static_cast<i16>(sy + 9),  0x75U, &hud_.view_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 8),  static_cast<i16>(sx + 15), static_cast<i16>(sy + 10), 0x75U, &hud_.view_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 8),  static_cast<i16>(sx + 15), static_cast<i16>(sy + 11), 0x75U, &hud_.view_rect);
                } else {
                    gfx_hline_clip(static_cast<i16>(sx + 10), static_cast<i16>(sx + 13), static_cast<i16>(sy + 9),  0x75U, &hud_.view_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 10), static_cast<i16>(sx + 13), static_cast<i16>(sy + 10), 0x75U, &hud_.view_rect);
                    gfx_hline_clip(static_cast<i16>(sx + 10), static_cast<i16>(sx + 13), static_cast<i16>(sy + 11), 0x75U, &hud_.view_rect);
                }
            }
        }
    }
}

void Map2DRenderer::draw_overview_bldgs()
{
    if (hud_.bldg_filter_type == -1) {
        return;
    }

    for (u16 i = 0xF8U; i < world_.tile_def_count; i++) {
        const TileDef *td = &world_.tile_defs[i];
        const u8 reg_idx = td->region_idx;
        if (reg_idx != 0xFFU &&
            world_.regions[reg_idx]->side == 0U &&
            (static_cast<i8>(reg_idx) == hud_.bldg_filter_reg || hud_.bldg_filter_reg == -1)) {
            const i16 bx = td->x;
            const i16 by = td->y;
            const u8 bldg_id = td->bldg_id;
            if (((hud_.bldg_filter_type == -2 && td->condition < 8U) ||
                 static_cast<i8>(kBldgDefs[bldg_id].group_id) == hud_.bldg_filter_type) &&
                bx >= hud_.view_2d_x && bx <= hud_.view_2d_x + 105 &&
                by >= hud_.view_2d_y && by <= hud_.view_2d_y + 47) {
                const i16 sy = static_cast<i16>((by - hud_.view_2d_y) * 3);
                const i16 sx = static_cast<i16>((bx - hud_.view_2d_x) * 2 + 12);
                const i16 w  = static_cast<i16>(static_cast<i16>(kBldgDefs[bldg_id].width_tiles) * 2 - 1);
                gfx_hline_clip(sx, static_cast<i16>(sx + w), static_cast<i16>(sy + 9),  0x75U, &hud_.view_rect);
                gfx_hline_clip(sx, static_cast<i16>(sx + w), static_cast<i16>(sy + 10), 0x75U, &hud_.view_rect);
                gfx_hline_clip(sx, static_cast<i16>(sx + w), static_cast<i16>(sy + 11), 0x75U, &hud_.view_rect);
            }
        }
    }
}

void Map2DRenderer::draw_overview_map()
{
    char coord_buf[80];

    hud_.view_2d_x = static_cast<i16>(world_.map_seed_y - 53);
    hud_.view_2d_y = static_cast<i16>(world_.map_seed_x - 24);
    if (hud_.view_2d_x < 0) hud_.view_2d_x = 0;
    if (hud_.view_2d_y < 0) hud_.view_2d_y = 0;
    if (hud_.view_2d_x + 105 > 146) hud_.view_2d_x = 41;
    if (hud_.view_2d_y + 47 > 58)   hud_.view_2d_y = 11;

    u8 *dst_fb = hud_.view_rect.fb;
    i16 py = 7;
    for (i16 row = 0; row < 48; row++) {
        const i16 my = static_cast<i16>(hud_.view_2d_y + row);
        i16 px = 12;
        const i8 *elev_top = world_.map_elev.data() + static_cast<i32>(my) * kMapW + hud_.view_2d_x;
        const i8 *elev_bot = elev_top + kMapW;
        const u16 *fl_cur   = world_.map_flags.data() + static_cast<i32>(my) * kMapW + hud_.view_2d_x;
        const u16 *fl_above = (my > 0) ? (fl_cur - kMapW) : fl_cur;

        i16 e_br = *elev_bot++;
        i16 e_tr = *elev_top++;

        for (i16 col = 0; col < 105; col++) {
            const i16 e_bl = e_br;
            const i16 e_tl = e_tr;
            e_br = *elev_bot++;
            e_tr = *elev_top++;
            const u16 f_cur   = *fl_cur++;
            const u16 f_above = *fl_above++;
            u8 c1, c2;

            if ((f_cur & 4U) != 0U) {
                c2 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_bl), static_cast<u8>(e_br), static_cast<u8>(e_tr), static_cast<u8>(f_cur), 2U);
                c1 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_tl), static_cast<u8>(e_tr), static_cast<u8>(e_bl), static_cast<u8>(f_cur), 1U);
                gfx_draw_map_slash(px, static_cast<u8>(py), c1, c2, dst_fb);
            } else {
                c2 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_bl), static_cast<u8>(e_br), static_cast<u8>(e_tl), static_cast<u8>(f_cur), 1U);
                c1 = Terrain3DRenderer::shade_tri(static_cast<u8>(e_tl), static_cast<u8>(e_tr), static_cast<u8>(e_br), static_cast<u8>(f_cur), 2U);
                gfx_draw_map_backslash(px, static_cast<u8>(py), c1, c2, dst_fb);
            }

            if (((f_cur | f_above) & 0xC000U) != 0U) {
                draw_wall(px, py, static_cast<u8>(f_above >> 14), static_cast<u8>(f_cur >> 14), dst_fb);
            }
            px = static_cast<i16>(px + 2);
        }
        draw_overview_tile(105, row);
        py = static_cast<i16>(py + 3);
    }

    draw_overview_castles();
    draw_overview_bldgs();

    const i16 bx = static_cast<i16>((world_.map_seed_y - hud_.view_2d_x) * 2 + 7);
    const i16 by = static_cast<i16>((world_.map_seed_x - hud_.view_2d_y) * 3 + 8);
    gfx_hline_clip(bx, static_cast<i16>(bx + 9), by,     0xE0U, &hud_.view_rect);
    gfx_hline_clip(bx, static_cast<i16>(bx + 9), static_cast<i16>(by + 4), 0xE0U, &hud_.view_rect);
    geom_fill_rect(bx,     by, bx,     static_cast<i16>(by + 4), 0xE0U, &hud_.view_rect);
    geom_fill_rect(static_cast<i16>(bx + 9), by, static_cast<i16>(bx + 9), static_cast<i16>(by + 4), 0xE0U, &hud_.view_rect);

    draw_overview_units();

    u8 *saved_fb = hud_.vga_fb;
    hud_.vga_fb = hud_.view_rect.fb;
    hud_.text_x = 0x00B6U;
    hud_.text_y = 10U;
    if (config_.suppress_msgs == 0U) {
        font_draw_line(
            assets_, hud_,
            AssetStore::sprintf(coord_buf, "(%d, %d)",
                                static_cast<int>(offscreen_tile_to_map_x(world_.map_seed_y)),
                                static_cast<int>(world_.map_seed_x)),
            assets_.font_2, 0x13F, 0xE0);
    }
    hud_.vga_fb = saved_fb;
}

} // namespace stronghold
