/*
 * unit_commands.cpp: Pure headless fog-of-war visibility grid recomputation,
 *                    per-tile stance override table, and batch unit commands.
 */
#include <cstring>

#include "sim.hpp"

namespace stronghold {

/* Computes sight radius of building `tile_def_idx` with elevation
 * scaling and region bonus. */
i16 vis_bldg_sight_radius(GameEngine &engine, i16 tile_def_idx)
{
    const WorldState &world = engine.world();
    const TileDef *td = &world.tile_defs[static_cast<u16>(tile_def_idx)];
    i16 radius = kBldgDefs[td->bldg_id].sight_radius;
    const u8 slope = render3d_tile_slope_class(engine, td->x, td->y);
    if (slope == 3U) {
        radius = static_cast<i16>((radius * 3) >> 1);
    } else if (slope == 4U) {
        radius = static_cast<i16>(radius << 1);
    }
    const u8 owner = td->region_idx;
    if (owner != 0xFFU && (world.regions[owner]->flags & to_raw(RegionFlag::Observatory)) != 0U) {
        radius = static_cast<i16>(radius + 5);
    }
    return radius;
}

/* Recomputes bit 3 (0x0008, currently visible) of `world.map_flags` from
 * all friendly units and lookout buildings when `world.units_dirty`. */
void cmd_clear_mode(GameEngine &engine)
{
    WorldState &world = engine.world_mut();

    if (world.units_dirty == 0U) {
        return;
    }
    world.units_dirty = 0U;

    gfx_map_flags_and_rect(world.map_flags.data(), 0, 0, 0x93, 0x3B, 0xFFF7U);

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        const u8 utype = u->unit_type;
        if (kUnitDefs[utype].side == 0U) {
            i16 rad;
            if (utype == 3U) {
                rad = 15;
            } else if (utype == 11U) {
                rad = 8;
            } else {
                rad = 5;
            }
            const i16 ux = u->x;
            const i16 uy = u->y;
            i16 x1 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux - rad * 2)) - 2);
            i16 x2 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux + rad * 2)) + 1);
            if (x1 < 0) x1 = 0;
            if (x2 > 0x93) x2 = 0x93;
            i16 y1 = static_cast<i16>(uy - rad);
            i16 y2 = static_cast<i16>(uy + rad);
            if (y1 < 0) y1 = 0;
            if (y2 > 0x3B) y2 = 0x3B;
            gfx_map_flags_or_rect(world.map_flags.data(), x1, y1, x2, y2, 8U);
        }
    }

    for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
        const TileDef *td = &world.tile_defs[i];
        if (kBldgDefs[td->bldg_id].sight_radius != 0) {
            const u8 owner = td->region_idx;
            if (owner != 0xFFU && world.regions[owner]->side == 0U) {
                const i16 rad = vis_bldg_sight_radius(engine, static_cast<i16>(i));
                const i16 ux = td->x;
                const i16 uy = td->y;
                i16 x1 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux - rad * 2)) - 2);
                i16 x2 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux + rad * 2)) + 1);
                if (x1 < 0) x1 = 0;
                if (x2 > 0x93) x2 = 0x93;
                i16 y1 = static_cast<i16>(uy - rad);
                i16 y2 = static_cast<i16>(uy + rad);
                if (y1 < 0) y1 = 0;
                if (y2 > 0x3B) y2 = 0x3B;
                gfx_map_flags_or_rect(world.map_flags.data(), x1, y1, x2, y2, 8U);
            }
        }
    }
}

/* Updates the 19-byte stance override entry for `(x, y)` in world.tile_orders. */
void cmd_set_tile_stance(GameEngine &engine, u8 party, i16 x, i16 y)
{
    WorldState &world = engine.world_mut();
    TileOrderRec rec;
    const i16 mx = offscreen_tile_to_map_x(x);
    u16 i;

    for (i = 0U; i < world.tile_order_count; i++) {
        if (offscreen_tile_to_map_x(world.tile_orders[i].x) == mx &&
            world.tile_orders[i].y == y) {
            rec = world.tile_orders[i];
            break;
        }
    }

    if (i >= world.tile_order_count) {
        rec = world.default_stance;
    }

    rec.x = world.map_seed_y;
    rec.y = world.map_seed_x;
    rec.stance_x[party] = world.cur_stance.stance_x[party];
    rec.stance_y[party] = world.cur_stance.stance_y[party];

    if (i < world.tile_order_count) {
        if (i + 1U < world.tile_order_count) {
            std::memmove(&world.tile_orders[i], &world.tile_orders[i + 1U],
                         static_cast<size_t>(world.tile_order_count - i - 1U) * sizeof(TileOrderRec));
        }
        world.tile_order_count--;
        if (std::memcmp(&world.default_stance, &rec, sizeof(TileOrderRec)) == 0) {
            return;
        }
    } else {
        if (std::memcmp(&world.default_stance, &rec, sizeof(TileOrderRec)) == 0) {
            return;
        }
        if (world.tile_order_count >= 300U) {
            std::memmove(&world.tile_orders[0], &world.tile_orders[1], 299U * sizeof(TileOrderRec));
            world.tile_order_count = 299U;
        }
    }

    rec.x = mx;
    rec.y = y;
    world.tile_orders[world.tile_order_count] = rec;
    world.tile_order_count++;
}

/* Applies Unassign (2), Ready (3), or Home (4) to `unit_idx`. */
void cmd_apply_unit(GameEngine &engine, char cmd, i16 unit_idx, char *dirty_parties)
{
    Unit *u = &engine.world_mut().units[static_cast<u16>(unit_idx)];

    u->order_flags &= static_cast<u8>(~(to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Home) | to_raw(UnitOrder::Rally)));
    if (cmd == 3) {
        u->order_flags |= to_raw(UnitOrder::Ready);
        sim_update_unit_order(engine, unit_idx, 0, 0, dirty_parties);
    } else if (cmd == 4) {
        u->order_flags |= to_raw(UnitOrder::Home);
        u->home_x = u->x;
        u->home_y = u->y;
        u->order_flags &= static_cast<u8>(~(to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Rally)));
        sim_update_unit_order(engine, unit_idx, 0, 0, dirty_parties);
    }
}

} // namespace stronghold
