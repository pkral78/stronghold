/*
 * sim_orders.cpp: OrderSystem headless tile passability, unit orders, movement,
 *                 combat recount, and main simulation tick.
 */
#include <cstdio>
#include <cstring>

#include "adnd_rules.hpp"
#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

namespace {

bool unit_can_fly(u8 uid)
{
    return (kUnitDefs[uid].flags2 & UDEF2_FLYING) != 0U;
}

} // namespace

u8 OrderSystem::find_nearest_unit(u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty) const
{
    const WorldState &world = engine_.world();
    u16 best_dist = 0xFFFFU;
    const i16 t_sx = BattleSim::tile_to_map_x(tx);

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (static_cast<char>(u->region_idx) == reg_idx) {
            const i16 u_sx = BattleSim::tile_to_map_x(u->x);
            i16 dx = static_cast<i16>(u_sx - t_sx);
            if (dx < 0) dx = static_cast<i16>(-dx);
            i16 dy = static_cast<i16>(u->y - ty);
            if (dy < 0) dy = static_cast<i16>(-dy);
            const u16 dist = static_cast<u16>(dx + dy * 2);
            if (dist != 0U && dist < best_dist) {
                if ((BattleSim::tile_to_map_x(u->dest_x) != t_sx || u->dest_y != ty) &&
                    ((mode == 0 && (u->order_flags & to_raw(UnitOrder::Home)) == 0U) ||
                     (mode == 1 && u->dest_x == 0 && u->dest_y == 0 && (u->order_flags & to_raw(UnitOrder::Home)) == 0U) ||
                     (mode == 2 && (u->order_flags & to_raw(UnitOrder::Ready)) != 0U) ||
                     (mode == 3 && (u->order_flags & to_raw(UnitOrder::Rally)) != 0U))) {
                    *out_idx = i;
                    best_dist = dist;
                }
            }
        }
    }
    return (best_dist == 0xFFFFU) ? 0U : 1U;
}

u8 OrderSystem::find_furthest_assigned(u16 *out_idx, char reg_idx, i16 tx, i16 ty) const
{
    const WorldState &world = engine_.world();
    u16 best_dist = 0U;
    const i16 t_sx = BattleSim::tile_to_map_x(tx);

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (static_cast<char>(u->region_idx) == reg_idx) {
            const i16 u_sx = BattleSim::tile_to_map_x(u->x);
            i16 dx = static_cast<i16>(u_sx - t_sx);
            if (dx < 0) dx = static_cast<i16>(-dx);
            i16 dy = static_cast<i16>(u->y - ty);
            if (dy < 0) dy = static_cast<i16>(-dy);
            const u16 dist = static_cast<u16>(dx + dy * 2);
            if (dist > best_dist &&
                BattleSim::tile_to_map_x(u->dest_x) == t_sx &&
                u->dest_y == ty) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (best_dist == 0U) ? 0U : 1U;
}

u8 OrderSystem::check_exit_dir(i16 *px, i16 y, u8 dir, u8 is_enemy) const
{
    if ((dir & 1U) == 0U) {
        return tile_blocked(*px, y, dir, is_enemy);
    }
    i16 x = *px;
    do {
        if (tile_blocked(*px, y, dir, is_enemy) != 0U) {
            return 1U;
        }
        x = static_cast<i16>(x + static_cast<i16>(kDirDx[dir]));
    } while (BattleSim::tile_to_map_x(*px) == BattleSim::tile_to_map_x(x));
    *px = x;
    return 0U;
}

/* Returns 1 if tile (x, y) and (x, y+1) are in bounds and both dry (water bits == 0). */
u8 OrderSystem::tile_has_water(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0U;
    }
    if (world.map.water_mask(x, y) != 0U) {
        return 0U;
    }
    if (world.map.water_mask(x, static_cast<i16>(y + 1)) != 0U) {
        return 0U;
    }
    return 1U;
}

/* Returns 1 if (x, y) is in bounds and (x, y+1) has water bits == 0. */
u8 OrderSystem::tile_dry_south(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0U;
    }
    if (world.map.water_mask(x, static_cast<i16>(y + 1)) != 0U) {
        return 0U;
    }
    return 1U;
}

/* Returns 1 if the 4 corner elevations of tile (x, y) differ by < 60. */
u8 OrderSystem::tile_slope_ok(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    i16 elev[4];

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0U;
    }
    elev[0] = static_cast<i16>(world.map.elev(x, y));
    elev[1] = static_cast<i16>(world.map.elev(static_cast<i16>(x + 1), y));
    elev[2] = static_cast<i16>(world.map.elev(x, static_cast<i16>(y + 1)));
    elev[3] = static_cast<i16>(world.map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)));
    i16 mn = elev[0];
    i16 mx = elev[0];
    for (i16 i = 1; i < 4; i++) {
        if (elev[i] < mn) mn = elev[i];
        if (elev[i] > mx) mx = elev[i];
    }
    return (mx - mn < 0x3C) ? 1U : 0U;
}

u8 OrderSystem::tile_passable(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    if (tile_dry_south(x, y) == 0U) {
        return 0U;
    }
    if (tile_slope_ok(x, y) == 0U) {
        return 0U;
    }
    const u8 bldg_id = world.tile_defs[world.map.obj(x, y)].bldg_id;
    if ((kBldgDefs[bldg_id].wall_flags & 3U) == 3U) {
        return 0U;
    }
    return 1U;
}

u8 OrderSystem::tile_blocked(i16 x, i16 y, u8 dir, u8 is_enemy) const
{
    const WorldState &world = engine_.world();

    if (x + static_cast<i16>(kDirDx[dir]) < 2 || y + static_cast<i16>(kDirDy[dir]) < 0 ||
        x + static_cast<i16>(kDirDx[dir]) > 0x91 || y + static_cast<i16>(kDirDy[dir]) > 0x39) {
        return 1U;
    }
    const u16 fl = world.map.flags(x, y);
    const u8 wall = static_cast<u8>((fl >> (dir + 4U)) & 1U);
    if (wall == 0U || is_enemy != 0U) {
        return wall;
    }
    return static_cast<u8>(((fl >> (dir + 8U)) & 1U) ^ 1U);
}

u8 OrderSystem::tile_blocked_fly(i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly) const
{
    const WorldState &world = engine_.world();

    if (x + static_cast<i16>(kDirDx[dir]) < 2 || y + static_cast<i16>(kDirDy[dir]) < 0 ||
        x + static_cast<i16>(kDirDx[dir]) > 0x91 || y + static_cast<i16>(kDirDy[dir]) > 0x39) {
        return 1U;
    }
    if (can_fly != 0U) {
        return 0U;
    }
    const u16 fl = world.map.flags(x, y);
    const u8 wall = static_cast<u8>((fl >> (dir + 4U)) & 1U);
    if (wall == 0U || is_enemy != 0U) {
        return wall;
    }
    return static_cast<u8>(((fl >> (dir + 8U)) & 1U) ^ 1U);
}

u16 OrderSystem::get_max_priority(u8 party) const
{
    const WorldState &world = engine_.world();
    i16 count = 0;

    if (world.party_exists[party] == -1) {
        return 0U;
    }
    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (static_cast<i8>(u->region_idx) == world.party_exists[party] &&
            (static_cast<u16>(u->x) < static_cast<u16>(world.map_seed_y - 2) ||
             static_cast<u16>(u->x) > static_cast<u16>(world.map_seed_y + 1) ||
             u->y != world.map_seed_x) &&
            (u->order_flags & to_raw(UnitOrder::Home)) == 0U) {
            count++;
        }
    }
    if (count > 0x50) {
        count = 0x50;
    }
    return static_cast<u16>(count);
}

i16 OrderSystem::px_to_priority(i16 px, u8 party)
{
    WorldState &world = engine_.world_mut();
    world.focus_max_prio = get_max_priority(party);
    return static_cast<i16>((static_cast<i32>(px) * static_cast<i32>(world.focus_max_prio + 1U)) / 81L);
}

void OrderSystem::clear_all()
{
    engine_.world_mut().tile_order_count = 0U;
}

TileOrderRec *OrderSystem::find_for_tile(i16 x, i16 y)
{
    WorldState &world = engine_.world_mut();
    for (u16 i = 0U; i < world.tile_order_count; i++) {
        if (world.tile_orders[i].x == x && world.tile_orders[i].y == y) {
            return &world.tile_orders[i];
        }
    }
    return &world.default_stance;
}

/* Loads the current sector's tile-order record into world.cur_stance. */
void OrderSystem::load_cur_tile()
{
    WorldState &world = engine_.world_mut();
    for (u16 i = 0U; i < world.tile_order_count; i++) {
        if (world.tile_orders[i].x == world.map_seed_y &&
            world.tile_orders[i].y == world.map_seed_x) {
            world.cur_stance = world.tile_orders[i];
            world.tile_order_cur_idx = i;
            return;
        }
    }
    world.default_stance.x = world.map_seed_y;
    world.default_stance.y = world.map_seed_x;
    world.cur_stance = world.default_stance;
    world.tile_order_cur_idx = world.tile_order_count;
}

/* Flushes display-entity HP to units, saves current tile orders, and dispatches units. */
void OrderSystem::flush_cur_tile()
{
    WorldState &world = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();

    if (battle.view_ents_synced != 0U) {
        if (engine_.units().battle_active() == 0U) {
            for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
                Unit *u = battle.entities[i].unit;
                u->cur_hp = u->max_hp;
            }
        } else {
            for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
                DisplayEntity *ent = &battle.entities[i];
                ent->unit->cur_hp = ent->cur_hp;
            }
        }
    }

    if (world.tile_order_cur_idx < world.tile_order_count) {
        if (world.tile_order_cur_idx + 1U < world.tile_order_count) {
            std::memmove(&world.tile_orders[world.tile_order_cur_idx],
                         &world.tile_orders[world.tile_order_cur_idx + 1U],
                         static_cast<size_t>(world.tile_order_count - world.tile_order_cur_idx - 1U) * sizeof(TileOrderRec));
        }
        world.tile_order_count--;
        if (std::memcmp(&world.default_stance, &world.cur_stance, sizeof(TileOrderRec)) == 0) {
            apply_to_tile(&world.cur_stance);
            return;
        }
    } else {
        if (std::memcmp(&world.default_stance, &world.cur_stance, sizeof(TileOrderRec)) == 0) {
            apply_to_tile(&world.cur_stance);
            return;
        }
        if (world.tile_order_count >= 300U) {
            std::memmove(&world.tile_orders[0], &world.tile_orders[1], 299U * sizeof(TileOrderRec));
            world.tile_order_count = 299U;
        }
    }

    world.tile_orders[world.tile_order_count] = world.cur_stance;
    world.tile_order_count++;
    apply_to_tile(&world.tile_orders[world.tile_order_count - 1U]);
}

u32 OrderSystem::elapsed_ticks(u32 start_tick) const
{
    const u32 now = engine_.view().current_ticks();
    if (start_tick > now) {
        return (now + 0x1800B0UL) - start_tick;
    }
    return now - start_tick;
}

void OrderSystem::dec_byte(u8 *p) noexcept
{
    if (*p != 0U) {
        (*p)--;
    }
}

i16 OrderSystem::missing_view_ents(i16 unit_idx) const
{
    const BattleScene &battle = engine_.battle();
    const WorldState &world = engine_.world();
    u8 active = 0U;

    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *ent = &battle.entities[i];
        if (ent->unit_idx == unit_idx &&
            ent->flee_state != 2U &&
            (ent->status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
            active++;
        }
    }
    const Unit *u = &world.units[static_cast<u16>(unit_idx)];
    const u16 needed = static_cast<u16>((static_cast<u16>(u->count) + 15U) / 16U);
    if (needed < static_cast<u16>(active)) {
        return 0;
    }
    return static_cast<i16>(needed - static_cast<u16>(active));
}

void OrderSystem::update_region_unit(i16 x, i16 y, u8 reg_idx, u8 *dirty_arr)
{
    WorldState &world = engine_.world_mut();

    if (static_cast<i8>(reg_idx) == -1) {
        return;
    }
    const i16 sector_x = BattleSim::tile_to_map_x(x);
    for (u8 party = 0U; party < 5U; party++) {
        if (world.party_exists[party] == static_cast<i8>(reg_idx)) {
            u16 i;
            for (i = 0U; i < world.tile_order_count; i++) {
                if (BattleSim::tile_to_map_x(world.tile_orders[i].x) == sector_x &&
                    world.tile_orders[i].y == y) {
                    break;
                }
            }
            if (i >= world.tile_order_count) {
                return;
            }
            u16 cnt = 0U;
            for (u16 j = 0U; j < world.unit_count; j++) {
                const Unit *u = &world.units[j];
                if (BattleSim::tile_to_map_x(u->dest_x) == sector_x &&
                    u->dest_y == y &&
                    u->region_idx == reg_idx) {
                    cnt++;
                }
            }
            if (world.tile_orders[i].priority[party] != static_cast<u8>(cnt)) {
                world.tile_orders[i].priority[party] = static_cast<u8>(cnt);
                if (BattleSim::tile_to_map_x(world.map_seed_y) == sector_x &&
                    world.map_seed_x == y) {
                    if (dirty_arr == nullptr) {
                        engine_.events().on_party_slider_dirty(party);
                    } else {
                        dirty_arr[party] = 1U;
                    }
                }
            }
        }
    }
}

void OrderSystem::update_unit_order(i16 unit_idx, i16 tx, i16 ty, u8 *dirty_arr)
{
    Unit *u = &engine_.world_mut().units[static_cast<u16>(unit_idx)];

    u->path_idx = 0U;
    u->path_len = 0U;
    const i16 old_x = u->dest_x;
    const i16 old_y = u->dest_y;
    if (u->x == tx && u->y == ty) {
        tx = 0;
        ty = 0;
    }
    u->dest_x = tx;
    u->dest_y = ty;
    if (old_x != 0 || old_y != 0) {
        update_region_unit(old_x, old_y, u->region_idx, dirty_arr);
    }
    if (tx != 0 || ty != 0) {
        update_region_unit(tx, ty, u->region_idx, dirty_arr);
    }
}

void OrderSystem::recount_units()
{
    WorldState &world = engine_.world_mut();
    EngineConfig &cfg = engine_.config_mut();
    char msg[80];

    world.map.and_flags_rect(0, 0, 0x93, 0x3B, 0xCFFFU);
    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        world.map.flags_mut(u->x, u->y) |=
            static_cast<u16>(0x1000U << kUnitDefs[u->unit_type].side);
    }

    u8 friendly_new = 0U;
    u8 enemy_new = 0U;
    const u8 in_battle = engine_.units().battle_active();

    for (u16 i = 0U; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        const i16 ux = u->x;
        const i16 uy = u->y;
        const i16 sx = BattleSim::tile_to_map_x(ux);
        u16 mask = 0U;
        for (i16 k = 0; k < 4; k++) {
            mask |= (world.map.flags(static_cast<i16>(sx + k - 2), uy) & 0x3000U);
        }
        if (mask == 0x3000U) {
            if (u->in_combat == 0U) {
                if (cfg.suppress_msgs == 0U && kUnitDefs[u->unit_type].side == 0U) {
                    (void)std::snprintf(msg, sizeof(msg),
                                        "Intelligence reports %s unit engaged in combat. (%d, %d)",
                                        kUnitDefs[u->unit_type].name,
                                        static_cast<int>(BattleSim::tile_to_map_x(ux)),
                                        static_cast<int>(uy));
                    engine_.events().on_message(MsgTarget::ModalBanner, msg, false);
                }
                u->in_combat = 1U;
                if (engine_.construction().tile_in_view(ux, uy) != 0U) {
                    if (kUnitDefs[u->unit_type].side == 0U) {
                        friendly_new = 1U;
                    } else {
                        enemy_new = 1U;
                    }
                }
            }
        } else {
            if (u->in_combat != 0U) {
                if (engine_.construction().tile_in_view(ux, uy) != 0U) {
                    if (kUnitDefs[u->unit_type].side == 0U) {
                        engine_.events().on_music_track(0x26U);
                    } else {
                        engine_.events().on_music_track(0x24U);
                    }
                }
                u->in_combat = 0U;
                u->cur_hp = u->max_hp;
            }
        }
    }

    if (enemy_new != 0U || friendly_new != 0U) {
        if (in_battle == 0U) {
            engine_.events().on_audio_stop();
            engine_.events().on_ambient_track(0xFFU);
            engine_.events().on_music_track(0x5AU);
        } else if (friendly_new != 0U) {
            engine_.events().on_music_track(0x23U);
        } else if (enemy_new != 0U) {
            engine_.events().on_music_track(0x25U);
        }
    }

    cfg.sub_err = 0x3DU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }
    engine_.construction().update_state();
}

void OrderSystem::tick_units()
{
    WorldState &world = engine_.world_mut();
    const BattleScene &battle = engine_.battle();
    EngineConfig &cfg = engine_.config_mut();
    u8 dirty_parties[5];
    u8 moved = 0U;
    bool need_view_refill = false;

    flush_cur_tile();
    std::memset(dirty_parties, 0, sizeof(dirty_parties));
    cfg.sub_err = 0x3FU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_req_cnt),
                    static_cast<unsigned>(world.path_fail_cnt));
    }
    world.path_req_cnt = 0U;
    world.path_fail_cnt = 0U;

    for (u16 i = 0U; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        i16 ux = u->x;
        i16 uy = u->y;
        i16 tx = u->dest_x;
        i16 ty = u->dest_y;

        if (BattleSim::tile_to_map_x(tx) == BattleSim::tile_to_map_x(ux) && ty == uy) {
            update_unit_order(static_cast<i16>(i), tx, ty, dirty_parties);
            tx = u->dest_x;
            ty = u->dest_y;
        }
        if ((tx | ty) == 0) {
            continue;
        }
        if (u->in_combat != 0U) {
            continue;
        }

        const u8 can_fly = unit_can_fly(u->unit_type) ? 1U : 0U;
        const i16 ox = ux;
        const i16 oy = uy;
        const u8 is_enemy = kUnitDefs[u->unit_type].side;

        if (u->path_idx < u->path_len) {
            const u8 step_idx = u->path_idx;
            u->move_dir = static_cast<u8>((u->path_steps[step_idx >> 2] >> ((step_idx & 3U) << 1)) & 3U);
            if (tile_blocked(ux, uy, u->move_dir, is_enemy) == 0U) {
                ux = static_cast<i16>(ux + static_cast<i16>(kDirDx[u->move_dir]));
                uy = static_cast<i16>(uy + static_cast<i16>(kDirDy[u->move_dir]));
                u->x = ux;
                u->y = uy;
                u->path_idx++;
            } else {
                u->path_idx = 0U;
                u->path_len = 0U;
            }
        } else {
            const i16 sx = geom_sign_i16(static_cast<i16>(tx - ux));
            const i16 sy = geom_sign_i16(static_cast<i16>(ty - uy));
            if (sx != 0 && engine_.rand_range(2) != 0U &&
                tile_blocked_fly(ox, oy, static_cast<u8>(2 - sx), is_enemy, can_fly) == 0U) {
                ux = static_cast<i16>(ux + sx);
                u->x = ux;
                u->move_dir = static_cast<u8>(2 - sx);
            } else if (sy != 0 &&
                       tile_blocked_fly(ox, oy, static_cast<u8>(sy + 1), is_enemy, can_fly) == 0U) {
                uy = static_cast<i16>(uy + sy);
                u->y = uy;
                u->move_dir = static_cast<u8>(sy + 1);
            } else if (sx != 0 &&
                       tile_blocked_fly(ox, oy, static_cast<u8>(2 - sx), is_enemy, can_fly) == 0U) {
                ux = static_cast<i16>(ux + sx);
                u->x = ux;
                u->move_dir = static_cast<u8>(2 - sx);
            } else if (engine_.pathfinder().find_path(static_cast<i16>(i)) != 0U) {
                const u8 step_idx = u->path_idx;
                u->move_dir = static_cast<u8>((u->path_steps[step_idx >> 2] >> ((step_idx & 3U) << 1)) & 3U);
                if (tile_blocked(ox, oy, u->move_dir, is_enemy) == 0U) {
                    ux = static_cast<i16>(ux + static_cast<i16>(kDirDx[u->move_dir]));
                    uy = static_cast<i16>(uy + static_cast<i16>(kDirDy[u->move_dir]));
                    u->x = ux;
                    u->y = uy;
                    u->path_idx++;
                }
            } else if (engine_.pathfinder().try_breach_wall(static_cast<i16>(i), &moved, dirty_parties) == 0U) {
                if (kUnitDefs[u->unit_type].side == 0U) {
                    update_unit_order(static_cast<i16>(i), u->home_x, u->home_y, dirty_parties);
                }
            }
        }

        ux = u->x;
        uy = u->y;
        tx = u->dest_x;
        ty = u->dest_y;

        moved = 1U;
        if (BattleSim::tile_to_map_x(tx) == BattleSim::tile_to_map_x(ux) && ty == uy) {
            u->dest_x = 0;
            u->dest_y = 0;
            const u8 party = (static_cast<i8>(u->region_idx) == -1)
                                 ? 0xFFU
                                 : world.regions[u->region_idx]->party_idx;
            if (static_cast<i8>(party) != -1) {
                for (u16 j = 0U; j < world.tile_order_count; j++) {
                    if (BattleSim::tile_to_map_x(world.tile_orders[j].x) == BattleSim::tile_to_map_x(ux) &&
                        world.tile_orders[j].y == uy) {
                        dec_byte(&world.tile_orders[j].priority[party]);
                        if (world.tile_orders[j].y == world.map_seed_x &&
                            BattleSim::tile_to_map_x(world.tile_orders[j].x) ==
                                BattleSim::tile_to_map_x(world.map_seed_y)) {
                            dirty_parties[party] = 1U;
                        }
                        break;
                    }
                }
            }
        }

        if (battle.view_ents_synced != 0U) {
            const u8 now_in_view = (static_cast<u16>(ux) >= static_cast<u16>(world.map_seed_y - 2) &&
                                    static_cast<u16>(ux) <= static_cast<u16>(world.map_seed_y + 1) &&
                                    uy == world.map_seed_x)
                                       ? 1U
                                       : 0U;
            const u8 was_in_view = (static_cast<u16>(ox) >= static_cast<u16>(world.map_seed_y - 2) &&
                                    static_cast<u16>(ox) <= static_cast<u16>(world.map_seed_y + 1) &&
                                    oy == world.map_seed_x)
                                       ? 1U
                                       : 0U;
            if (was_in_view != 0U || now_in_view != 0U) {
                if (now_in_view == 0U) {
                    u8 cnt = static_cast<u8>((static_cast<u16>(u->count) + 15U) / 16U);
                    while (cnt-- != 0U) {
                        engine_.battle_sim().notify_unit_moved(u);
                    }
                } else {
                    need_view_refill = true;
                }
            }
        }
    }

    if (need_view_refill) {
        on_entity_stoned();
    }

    cfg.sub_err = 0x3CU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    recount_units();
    cfg.sub_err = 0x3DU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    engine_.construction().update_state();
    cfg.sub_err = 0x0CU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    engine_.battle_sim().offscreen_tick(&moved);
    cfg.sub_err = 0x1FU;
    if (moved != 0U) {
        engine_.events().on_hud_dirty(kHudDirty2DViews);
        cfg.sub_err = 0x13U;
    }
    load_cur_tile();
    cfg.sub_err = 0x1DU;
    for (u16 j = 0U; j < 5U; j++) {
        if (dirty_parties[j] != 0U) {
            engine_.events().on_party_slider_dirty(static_cast<u8>(j));
        }
    }
    cfg.sub_err = 0x0DU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    engine_.battle_sim().offscreen_tick_events();
    cfg.sub_err = 0x0EU;
    world.units_dirty = 1U;
}

void OrderSystem::apply_to_tile(TileOrderRec *order_rec)
{
    WorldState &world = engine_.world_mut();
    const i16 rec_x = order_rec->x;
    i16 dst_x = rec_x;
    const i16 dst_y = order_rec->y;
    const i16 sector_x = BattleSim::tile_to_map_x(dst_x);

    if (tile_dry_south(dst_x, dst_y) == 0U) {
        i16 k;
        for (k = -2; k < 2; k++) {
            if (tile_dry_south(static_cast<i16>(dst_x + k), dst_y) != 0U) {
                break;
            }
        }
        if (k < 2) {
            dst_x = static_cast<i16>(dst_x + k);
        }
    }

    for (i16 party = 0; party < 5; party++) {
        u16 cnt = 0U;
        for (u16 i = 0U; i < world.unit_count; i++) {
            const Unit *u = &world.units[i];
            const u8 reg_idx = u->region_idx;
            if (reg_idx != 0xFFU &&
                static_cast<i16>(world.regions[reg_idx]->party_idx) == party &&
                BattleSim::tile_to_map_x(u->dest_x) == sector_x &&
                u->dest_y == dst_y) {
                cnt++;
            }
        }
        const u8 reg_idx = static_cast<u8>(world.party_exists[party]);
        if (order_rec->priority[party] != static_cast<u8>(cnt)) {
            u16 uidx = 0U;
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   find_nearest_unit(&uidx, 3, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                u->order_flags &= static_cast<u8>(~to_raw(UnitOrder::Rally));
                cnt++;
            }
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   find_nearest_unit(&uidx, 2, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   find_nearest_unit(&uidx, 1, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   find_nearest_unit(&uidx, 0, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while (static_cast<i16>(cnt) > static_cast<i16>(order_rec->priority[party]) &&
                   find_furthest_assigned(&uidx, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = u->home_x;
                u->dest_y = u->home_y;
                cnt--;
            }
        }
    }
}

u8 OrderSystem::get_priority_px(u8 party)
{
    WorldState &world = engine_.world_mut();
    world.focus_max_prio = get_max_priority(party);
    u16 px = (world.focus_max_prio == 0U)
                 ? 0U
                 : static_cast<u16>((static_cast<i32>(world.cur_stance.priority[party]) * 80L) /
                                    static_cast<i32>(world.focus_max_prio));
    if (px > 0x50U) {
        px = 0x50U;
    }
    return static_cast<u8>(px);
}

void OrderSystem::get_stance_pcts(u8 party, u8 *build, u8 *train, u8 *recruit) const
{
    calc_stance_pcts(&engine_.world().cur_stance, party, build, train, recruit);
}

void OrderSystem::calc_stance_pcts(const TileOrderRec *order_rec, u8 party,
                                   u8 *build, u8 *train, u8 *recruit) noexcept
{
    const i8 sx = order_rec->stance_x[party];
    const i8 sy = order_rec->stance_y[party];

    *build = static_cast<u8>(((28 - static_cast<i16>(sy)) * 100) / 28);
    const i16 span = static_cast<i16>(static_cast<i16>(sy) << 1);
    if (span == 0) {
        *recruit = 0U;
        *train = 0U;
    } else {
        *recruit = static_cast<u8>(((100 - static_cast<i16>(*build)) * (static_cast<i16>(sx) + span / 2 - 28)) / span);
        *train = static_cast<u8>((100 - *build) - *recruit);
    }
}

void OrderSystem::on_unit_exit_view(Unit *unit, u8 dir)
{
    const u8 is_enemy = kUnitDefs[unit->unit_type].side;
    i16 tx = unit->x;

    if (dir == 0xFFU) {
        dir = static_cast<u8>(engine_.rand_range(4));
        const u8 start_dir = dir;
        do {
            tx = unit->x;
            if (check_exit_dir(&tx, unit->y, dir, is_enemy) == 0U) {
                goto do_move;
            }
            dir = static_cast<u8>((dir + 1U) & 3U);
        } while (dir != start_dir);
        return;
    }
    tx = unit->x;
    dir ^= 2U;

do_move:
    const i16 ty = static_cast<i16>(unit->y + static_cast<i16>(kDirDy[dir]));
    unit->y = ty;
    unit->x = engine_.construction().wrap_map_x(static_cast<i16>(tx + static_cast<i16>(kDirDx[dir])), ty);
    recount_units();
    engine_.battle_mut().ent_map_dirty = 1U;
}

void OrderSystem::tick()
{
    WorldState &world = engine_.world_mut();
    EngineConfig &cfg = engine_.config_mut();

    world.game_unsaved = 1U;
    world.game_day++;
    cfg.sub_err = 3U;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }
    world.pass_time_flag = 0U;
    tick_units();
    if (cfg.hud_dirty == 0U) {
        world.ai_tick_timer++;
        if (world.ai_tick_timer > 9U) {
            world.ai_tick_timer = 0U;
            cfg.sub_err = 7U;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
            engine_.ai().strategic_tick();
        }
        world.season_tick_timer++;
        if (world.season_tick_timer > 14U) {
            world.season_tick_timer = 0U;
            cfg.sub_err = 5U;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
            engine_.economy().season_tick();
            engine_.seasons().check_castle_growth();
            clear_mode();
            engine_.seasons().advance_season();
        }
        if (world.force_season_flag != 0U) {
            engine_.seasons().advance_season();
        }
        world.econ_tick_timer++;
        if (world.econ_tick_timer > 4U) {
            world.econ_tick_timer = 0U;
            cfg.sub_err = 0x20U;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
            engine_.economy().tick();
            cfg.sub_err = 0x3CU;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
        }
        world.sim_tick_count++;
        world.sim_last_tick = engine_.view().current_ticks();
    }
}

void OrderSystem::on_entity_stoned()
{
    const WorldState &world = engine_.world();
    const BattleScene &battle = engine_.battle();
    u16 active_side[2] = { 0U, 0U };
    u16 side_units[2][WorldState::kMaxUnits];
    u16 side_len[2] = { 0U, 0U };
    u16 side_pos[2] = { 0U, 0U };

    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity &e = battle.entities[i];
        if ((e.status_flags & to_raw(EntStatus::Incapacitated)) == 0U &&
            e.state != 2U && e.flee_state != 2U) {
            const u8 s = (e.side == 0U) ? 0U : 1U;
            active_side[s]++;
        }
    }

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (u->count != 0U && engine_.construction().tile_in_view(u->x, u->y) != 0U) {
            const u8 s = (kUnitDefs[u->unit_type].side == 0U) ? 0U : 1U;
            side_units[s][side_len[s]++] = i;
        }
    }

    auto try_spawn_side = [&](u8 s) -> bool {
        while (side_pos[s] < side_len[s]) {
            const u16 idx = side_units[s][side_pos[s]];
            if (missing_view_ents(static_cast<i16>(idx)) <= 0) {
                side_pos[s]++;
                continue;
            }
            const Unit *u = &world.units[idx];
            const i8 side_dir = ((u->move_dir & 1U) == 0U)
                                    ? static_cast<i8>(0)
                                    : static_cast<i8>(static_cast<i16>(u->move_dir) - 2);
            if (engine_.units().add_display_entity(static_cast<i16>(idx), side_dir, 0U) != 0U) {
                active_side[s]++;
                return true;
            }
            side_pos[s]++;
        }
        return false;
    };

    while (battle.entity_count < BattleScene::kMaxEntities) {
        const u8 first = (active_side[0] <= active_side[1]) ? 0U : 1U;
        const u8 second = static_cast<u8>(1U - first);
        if (!try_spawn_side(first) && !try_spawn_side(second)) {
            break;
        }
    }
}

void OrderSystem::sum_view_power(u64 *friendly_out, u64 *enemy_out) const
{
    static constexpr u64 kHpScale = 256ULL;
    const WorldState &world = engine_.world();
    const BattleScene &battle = engine_.battle();
    *enemy_out = 0ULL;
    *friendly_out = 0ULL;

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (u->count == 0U || engine_.construction().tile_in_view(u->x, u->y) == 0U) {
            continue;
        }

        const i8 raw_rating = engine_.battle_sim().unit_combat_rating(static_cast<i16>(i));
        const u64 r = (raw_rating > 0) ? static_cast<u64>(raw_rating) : 1ULL;
        u64 member_pwr;
        u64 full_pwr;
        if (engine_.config().enhanced_combat != 0U) {
            const u64 single_pwr = static_cast<u64>(adnd::offscreen_unit_power(static_cast<u8>(r), 1U));
            member_pwr = (single_pwr > 0ULL) ? single_pwr : 1ULL;
            full_pwr = static_cast<u64>(adnd::offscreen_unit_power(static_cast<u8>(r), u->count)) * kHpScale;
        } else {
            member_pwr = r * r;
            full_pwr = static_cast<u64>(u->count) * member_pwr * kHpScale;
        }

        u64 damage_deduct = 0ULL;
        if (battle.view_ents_synced != 0U) {
            u16 counted_ents = 0U;
            for (u8 e_idx = 0U; e_idx < battle.entity_count && counted_ents < static_cast<u16>(u->count); e_idx++) {
                const DisplayEntity &ent = battle.entities[e_idx];
                if (ent.unit_idx == static_cast<i16>(i) &&
                    ent.state != 2U &&
                    ent.flee_state != 2U &&
                    (ent.status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
                    counted_ents++;
                    if (ent.max_hp > 0U && ent.cur_hp < ent.max_hp) {
                        damage_deduct += (static_cast<u64>(ent.max_hp - ent.cur_hp) * member_pwr * kHpScale) /
                                         static_cast<u64>(ent.max_hp);
                    }
                }
            }
        }

        const u64 unit_pwr = (damage_deduct < full_pwr) ? (full_pwr - damage_deduct) : 1ULL;
        if (kUnitDefs[u->unit_type].side == 0U) {
            *friendly_out += unit_pwr;
        } else {
            *enemy_out += unit_pwr;
        }
    }
}

void OrderSystem::sum_ent_hp(u32 *friendly_out, u32 *enemy_out) const
{
    const BattleScene &battle = engine_.battle();
    *enemy_out = 0U;
    *friendly_out = 0U;
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        const DisplayEntity *ent = &battle.entities[i];
        if ((ent->status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
            if (ent->side == 0U) {
                *friendly_out += static_cast<u32>(ent->cur_hp);
            } else {
                *enemy_out += static_cast<u32>(ent->cur_hp);
            }
        }
    }
}

} // namespace stronghold
