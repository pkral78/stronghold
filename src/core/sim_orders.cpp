/*
 * sim_orders.cpp: Headless tile passability, unit orders, movement,
 *                 combat recount, and main simulation tick.
 */
#include <cstdio>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

namespace {

bool unit_can_fly(u8 uid)
{
    return (kUnitDefs[uid].flags2 & UDEF2_FLYING) != 0U;
}

u8 sim_find_nearest_unit(GameEngine &engine, u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty)
{
    const WorldState &world = engine.world();
    u16 best_dist = 0xFFFFU;
    const i16 t_sx = offscreen_tile_to_map_x(tx);

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (static_cast<char>(u->region_idx) == reg_idx) {
            const i16 u_sx = offscreen_tile_to_map_x(u->x);
            i16 dx = static_cast<i16>(u_sx - t_sx);
            if (dx < 0) dx = static_cast<i16>(-dx);
            i16 dy = static_cast<i16>(u->y - ty);
            if (dy < 0) dy = static_cast<i16>(-dy);
            const u16 dist = static_cast<u16>(dx + dy * 2);
            if (dist != 0U && dist < best_dist) {
                if ((offscreen_tile_to_map_x(u->dest_x) != t_sx || u->dest_y != ty) &&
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

u8 sim_find_furthest_assigned(GameEngine &engine, u16 *out_idx, char reg_idx, i16 tx, i16 ty)
{
    const WorldState &world = engine.world();
    u16 best_dist = 0U;
    const i16 t_sx = offscreen_tile_to_map_x(tx);

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (static_cast<char>(u->region_idx) == reg_idx) {
            const i16 u_sx = offscreen_tile_to_map_x(u->x);
            i16 dx = static_cast<i16>(u_sx - t_sx);
            if (dx < 0) dx = static_cast<i16>(-dx);
            i16 dy = static_cast<i16>(u->y - ty);
            if (dy < 0) dy = static_cast<i16>(-dy);
            const u16 dist = static_cast<u16>(dx + dy * 2);
            if (dist > best_dist &&
                offscreen_tile_to_map_x(u->dest_x) == t_sx &&
                u->dest_y == ty) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (best_dist == 0U) ? 0U : 1U;
}

u8 sim_check_exit_dir(GameEngine &engine, i16 *px, i16 y, u8 dir, u8 is_enemy)
{
    if ((dir & 1U) == 0U) {
        return sim_tile_blocked(engine, *px, y, dir, is_enemy);
    }
    i16 x = *px;
    do {
        if (sim_tile_blocked(engine, *px, y, dir, is_enemy) != 0U) {
            return 1U;
        }
        x = static_cast<i16>(x + static_cast<i16>(kDirDx[dir]));
    } while (offscreen_tile_to_map_x(*px) == offscreen_tile_to_map_x(x));
    *px = x;
    return 0U;
}

} // namespace

/* Returns 1 if tile (x, y) and (x, y+1) are in bounds and both dry (water bits == 0). */
u8 sim_tile_has_water(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0U;
    }
    if ((world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)] & 3U) != 0U) {
        return 0U;
    }
    if ((world.map_flags[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)] & 3U) != 0U) {
        return 0U;
    }
    return 1U;
}

/* Returns 1 if (x, y) is in bounds and (x, y+1) has water bits == 0. */
u8 sim_tile_dry_south(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0U;
    }
    if ((world.map_flags[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)] & 3U) != 0U) {
        return 0U;
    }
    return 1U;
}

/* Returns 1 if the 4 corner elevations of tile (x, y) differ by < 60. */
u8 sim_tile_slope_ok(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    i16 elev[4];

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0U;
    }
    elev[0] = static_cast<i16>(world.map_elev[static_cast<i32>(y) * 148 + static_cast<i32>(x)]);
    elev[1] = static_cast<i16>(world.map_elev[static_cast<i32>(y) * 148 + static_cast<i32>(x + 1)]);
    elev[2] = static_cast<i16>(world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)]);
    elev[3] = static_cast<i16>(world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x + 1)]);
    i16 mn = elev[0];
    i16 mx = elev[0];
    for (i16 i = 1; i < 4; i++) {
        if (elev[i] < mn) mn = elev[i];
        if (elev[i] > mx) mx = elev[i];
    }
    return (mx - mn < 0x3C) ? 1U : 0U;
}

u8 sim_tile_passable(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    if (sim_tile_dry_south(engine, x, y) == 0U) {
        return 0U;
    }
    if (sim_tile_slope_ok(engine, x, y) == 0U) {
        return 0U;
    }
    const u8 bldg_id = world.tile_defs[world.map_objs[static_cast<i32>(x) * 60 + static_cast<i32>(y)]].bldg_id;
    if ((kBldgDefs[bldg_id].wall_flags & 3U) == 3U) {
        return 0U;
    }
    return 1U;
}

u8 sim_tile_blocked(GameEngine &engine, i16 x, i16 y, u8 dir, u8 is_enemy)
{
    const WorldState &world = engine.world();

    if (x + static_cast<i16>(kDirDx[dir]) < 2 || y + static_cast<i16>(kDirDy[dir]) < 0 ||
        x + static_cast<i16>(kDirDx[dir]) > 0x91 || y + static_cast<i16>(kDirDy[dir]) > 0x39) {
        return 1U;
    }
    const u16 fl = world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)];
    const u8 wall = static_cast<u8>((fl >> (dir + 4U)) & 1U);
    if (wall == 0U || is_enemy != 0U) {
        return wall;
    }
    return static_cast<u8>(((fl >> (dir + 8U)) & 1U) ^ 1U);
}

u8 sim_tile_blocked_fly(GameEngine &engine, i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly)
{
    const WorldState &world = engine.world();

    if (x + static_cast<i16>(kDirDx[dir]) < 2 || y + static_cast<i16>(kDirDy[dir]) < 0 ||
        x + static_cast<i16>(kDirDx[dir]) > 0x91 || y + static_cast<i16>(kDirDy[dir]) > 0x39) {
        return 1U;
    }
    if (can_fly != 0U) {
        return 0U;
    }
    const u16 fl = world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)];
    const u8 wall = static_cast<u8>((fl >> (dir + 4U)) & 1U);
    if (wall == 0U || is_enemy != 0U) {
        return wall;
    }
    return static_cast<u8>(((fl >> (dir + 8U)) & 1U) ^ 1U);
}

u16 orders_get_max_priority(GameEngine &engine, u8 party)
{
    const WorldState &world = engine.world();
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

i16 orders_px_to_priority(GameEngine &engine, i16 px, u8 party)
{
    WorldState &world = engine.world_mut();
    world.focus_max_prio = orders_get_max_priority(engine, party);
    return static_cast<i16>((static_cast<i32>(px) * static_cast<i32>(world.focus_max_prio + 1U)) / 81L);
}

void orders_clear_all(GameEngine &engine)
{
    engine.world_mut().tile_order_count = 0U;
}

TileOrderRec *orders_find_for_tile(GameEngine &engine, i16 x, i16 y)
{
    WorldState &world = engine.world_mut();
    for (u16 i = 0U; i < world.tile_order_count; i++) {
        if (world.tile_orders[i].x == x && world.tile_orders[i].y == y) {
            return &world.tile_orders[i];
        }
    }
    return &world.default_stance;
}

/* Loads the current sector's tile-order record into world.cur_stance. */
void orders_load_cur_tile(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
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
void orders_flush_cur_tile(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    BattleScene &battle = engine.battle_mut();

    if (battle.view_ents_synced != 0U) {
        if (unit_battle_active(engine) == 0U) {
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
            orders_apply_to_tile(engine, &world.cur_stance);
            return;
        }
    } else {
        if (std::memcmp(&world.default_stance, &world.cur_stance, sizeof(TileOrderRec)) == 0) {
            orders_apply_to_tile(engine, &world.cur_stance);
            return;
        }
        if (world.tile_order_count >= 300U) {
            std::memmove(&world.tile_orders[0], &world.tile_orders[1], 299U * sizeof(TileOrderRec));
            world.tile_order_count = 299U;
        }
    }

    world.tile_orders[world.tile_order_count] = world.cur_stance;
    world.tile_order_count++;
    orders_apply_to_tile(engine, &world.tile_orders[world.tile_order_count - 1U]);
}

u32 sim_elapsed_ticks(GameEngine &engine, u32 start_tick)
{
    const u32 now = engine.view().current_ticks();
    if (start_tick > now) {
        return (now + 0x1800B0UL) - start_tick;
    }
    return now - start_tick;
}

void sim_dec_byte(u8 *p)
{
    if (*p != 0U) {
        (*p)--;
    }
}

i16 sim_missing_view_ents(GameEngine &engine, i16 unit_idx)
{
    const BattleScene &battle = engine.battle();
    const WorldState &world = engine.world();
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

void sim_update_region_unit(GameEngine &engine, i16 x, i16 y, u8 reg_idx, u8 *dirty_arr)
{
    WorldState &world = engine.world_mut();

    if (static_cast<i8>(reg_idx) == -1) {
        return;
    }
    const i16 sector_x = offscreen_tile_to_map_x(x);
    for (u8 party = 0U; party < 5U; party++) {
        if (world.party_exists[party] == static_cast<i8>(reg_idx)) {
            u16 i;
            for (i = 0U; i < world.tile_order_count; i++) {
                if (offscreen_tile_to_map_x(world.tile_orders[i].x) == sector_x &&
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
                if (offscreen_tile_to_map_x(u->dest_x) == sector_x &&
                    u->dest_y == y &&
                    u->region_idx == reg_idx) {
                    cnt++;
                }
            }
            if (world.tile_orders[i].priority[party] != static_cast<u8>(cnt)) {
                world.tile_orders[i].priority[party] = static_cast<u8>(cnt);
                if (offscreen_tile_to_map_x(world.map_seed_y) == sector_x &&
                    world.map_seed_x == y) {
                    if (dirty_arr == nullptr) {
                        engine.events().on_party_slider_dirty(party);
                    } else {
                        dirty_arr[party] = 1U;
                    }
                }
            }
        }
    }
}

void sim_update_unit_order(GameEngine &engine, i16 unit_idx, i16 tx, i16 ty, void *dirty_arr)
{
    Unit *u = &engine.world_mut().units[static_cast<u16>(unit_idx)];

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
        sim_update_region_unit(engine, old_x, old_y, u->region_idx, static_cast<u8 *>(dirty_arr));
    }
    if (tx != 0 || ty != 0) {
        sim_update_region_unit(engine, tx, ty, u->region_idx, static_cast<u8 *>(dirty_arr));
    }
}

void sim_recount_units(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    EngineConfig &cfg = engine.config_mut();
    char msg[80];

    gfx_map_flags_and_rect(world.map_flags.data(), 0, 0, 0x93, 0x3B, 0xCFFFU);
    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        world.map_flags[static_cast<i32>(u->y) * 148 + static_cast<i32>(u->x)] |=
            static_cast<u16>(0x1000U << kUnitDefs[u->unit_type].side);
    }

    u8 friendly_new = 0U;
    u8 enemy_new = 0U;
    const u8 in_battle = unit_battle_active(engine);

    for (u16 i = 0U; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        const i16 ux = u->x;
        const i16 uy = u->y;
        const i16 sx = offscreen_tile_to_map_x(ux);
        u16 mask = 0U;
        for (i16 k = 0; k < 4; k++) {
            mask |= (world.map_flags[static_cast<i32>(uy) * 148 + static_cast<i32>(sx + k - 2)] & 0x3000U);
        }
        if (mask == 0x3000U) {
            if (u->in_combat == 0U) {
                if (cfg.suppress_msgs == 0U && kUnitDefs[u->unit_type].side == 0U) {
                    (void)std::snprintf(msg, sizeof(msg),
                                        "Intelligence reports %s unit engaged in combat. (%d, %d)",
                                        kUnitDefs[u->unit_type].name,
                                        static_cast<int>(offscreen_tile_to_map_x(ux)),
                                        static_cast<int>(uy));
                    engine.events().on_message(MsgTarget::ModalBanner, msg, false);
                }
                u->in_combat = 1U;
                if (build_tile_in_view(engine, ux, uy) != 0U) {
                    if (kUnitDefs[u->unit_type].side == 0U) {
                        friendly_new = 1U;
                    } else {
                        enemy_new = 1U;
                    }
                }
            }
        } else {
            if (u->in_combat != 0U) {
                if (build_tile_in_view(engine, ux, uy) != 0U) {
                    if (kUnitDefs[u->unit_type].side == 0U) {
                        engine.events().on_music_track(0x26U);
                    } else {
                        engine.events().on_music_track(0x24U);
                    }
                }
                u->in_combat = 0U;
                u->cur_hp = u->max_hp;
            }
        }
    }

    if (enemy_new != 0U || friendly_new != 0U) {
        if (in_battle == 0U) {
            engine.events().on_audio_stop();
            engine.events().on_ambient_track(0xFFU);
            engine.events().on_music_track(0x5AU);
        } else if (friendly_new != 0U) {
            engine.events().on_music_track(0x23U);
        } else if (enemy_new != 0U) {
            engine.events().on_music_track(0x25U);
        }
    }

    cfg.sub_err = 0x3DU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }
    build_update_state(engine);
}

void sim_tick_units(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    const BattleScene &battle = engine.battle();
    EngineConfig &cfg = engine.config_mut();
    u8 dirty_parties[5];
    u8 moved = 0U;

    orders_flush_cur_tile(engine);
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

        if (offscreen_tile_to_map_x(tx) == offscreen_tile_to_map_x(ux) && ty == uy) {
            sim_update_unit_order(engine, static_cast<i16>(i), tx, ty, dirty_parties);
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
            if (sim_tile_blocked(engine, ux, uy, u->move_dir, is_enemy) == 0U) {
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
            if (sx != 0 && engine.rand_range(2) != 0U &&
                sim_tile_blocked_fly(engine, ox, oy, static_cast<u8>(2 - sx), is_enemy, can_fly) == 0U) {
                ux = static_cast<i16>(ux + sx);
                u->x = ux;
                u->move_dir = static_cast<u8>(2 - sx);
            } else if (sy != 0 &&
                       sim_tile_blocked_fly(engine, ox, oy, static_cast<u8>(sy + 1), is_enemy, can_fly) == 0U) {
                uy = static_cast<i16>(uy + sy);
                u->y = uy;
                u->move_dir = static_cast<u8>(sy + 1);
            } else if (sx != 0 &&
                       sim_tile_blocked_fly(engine, ox, oy, static_cast<u8>(2 - sx), is_enemy, can_fly) == 0U) {
                ux = static_cast<i16>(ux + sx);
                u->x = ux;
                u->move_dir = static_cast<u8>(2 - sx);
            } else if (path_find(engine, static_cast<i16>(i)) != 0U) {
                const u8 step_idx = u->path_idx;
                u->move_dir = static_cast<u8>((u->path_steps[step_idx >> 2] >> ((step_idx & 3U) << 1)) & 3U);
                if (sim_tile_blocked(engine, ox, oy, u->move_dir, is_enemy) == 0U) {
                    ux = static_cast<i16>(ux + static_cast<i16>(kDirDx[u->move_dir]));
                    uy = static_cast<i16>(uy + static_cast<i16>(kDirDy[u->move_dir]));
                    u->x = ux;
                    u->y = uy;
                    u->path_idx++;
                }
            } else if (path_try_breach_wall(engine, static_cast<i16>(i), &moved, dirty_parties) == 0U) {
                if (kUnitDefs[u->unit_type].side == 0U) {
                    sim_update_unit_order(engine, static_cast<i16>(i), u->home_x, u->home_y, dirty_parties);
                }
            }
        }

        ux = u->x;
        uy = u->y;
        tx = u->dest_x;
        ty = u->dest_y;

        moved = 1U;
        if (offscreen_tile_to_map_x(tx) == offscreen_tile_to_map_x(ux) && ty == uy) {
            u->dest_x = 0;
            u->dest_y = 0;
            const u8 party = (static_cast<i8>(u->region_idx) == -1)
                                 ? 0xFFU
                                 : world.regions[u->region_idx]->party_idx;
            if (static_cast<i8>(party) != -1) {
                for (u16 j = 0U; j < world.tile_order_count; j++) {
                    if (offscreen_tile_to_map_x(world.tile_orders[j].x) == offscreen_tile_to_map_x(ux) &&
                        world.tile_orders[j].y == uy) {
                        sim_dec_byte(&world.tile_orders[j].priority[party]);
                        if (world.tile_orders[j].y == world.map_seed_x &&
                            offscreen_tile_to_map_x(world.tile_orders[j].x) ==
                                offscreen_tile_to_map_x(world.map_seed_y)) {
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
                if (was_in_view == 0U) {
                    unit_unmark_entities(engine);
                    u8 cnt = static_cast<u8>((static_cast<u16>(u->count) + 15U) / 16U);
                    const i16 side = ((u->move_dir & 1U) != 0U) ? static_cast<i16>(static_cast<i16>(u->move_dir) - 2) : 0;
                    while (cnt-- != 0U) {
                        (void)unit_add_display_entity(engine, static_cast<i16>(i), side, 0U);
                    }
                } else if (now_in_view == 0U) {
                    u8 cnt = static_cast<u8>((static_cast<u16>(u->count) + 15U) / 16U);
                    while (cnt-- != 0U) {
                        ent_notify_unit_moved(engine, u);
                    }
                } else {
                    u8 cnt = static_cast<u8>(sim_missing_view_ents(engine, static_cast<i16>(i)));
                    while (cnt != 0U) {
                        const i16 side = ((u->move_dir & 1U) != 0U) ? static_cast<i16>(static_cast<i16>(u->move_dir) - 2) : 0;
                        if (unit_add_display_entity(engine, static_cast<i16>(i), side, 0U) == 0U) {
                            break;
                        }
                        cnt--;
                    }
                }
            }
        }
    }

    cfg.sub_err = 0x3CU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    sim_recount_units(engine);
    cfg.sub_err = 0x3DU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    build_update_state(engine);
    cfg.sub_err = 0x0CU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    battle_offscreen_tick(engine, &moved);
    cfg.sub_err = 0x1FU;
    if (moved != 0U) {
        engine.events().on_hud_dirty(kHudDirty2DViews);
        cfg.sub_err = 0x13U;
    }
    orders_load_cur_tile(engine);
    cfg.sub_err = 0x1DU;
    for (u16 j = 0U; j < 5U; j++) {
        if (dirty_parties[j] != 0U) {
            engine.events().on_party_slider_dirty(static_cast<u8>(j));
        }
    }
    cfg.sub_err = 0x0DU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d %u %u  \r", static_cast<int>(cfg.sub_err),
                    static_cast<unsigned>(world.path_fail_cnt),
                    static_cast<unsigned>(world.path_req_cnt));
    }
    battle_offscreen_tick_events(engine);
    cfg.sub_err = 0x0EU;
    world.units_dirty = 1U;
}

void orders_apply_to_tile(GameEngine &engine, TileOrderRec *order_rec)
{
    WorldState &world = engine.world_mut();
    const i16 rec_x = order_rec->x;
    i16 dst_x = rec_x;
    const i16 dst_y = order_rec->y;
    const i16 sector_x = offscreen_tile_to_map_x(dst_x);

    if (sim_tile_dry_south(engine, dst_x, dst_y) == 0U) {
        i16 k;
        for (k = -2; k < 2; k++) {
            if (sim_tile_dry_south(engine, static_cast<i16>(dst_x + k), dst_y) != 0U) {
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
                offscreen_tile_to_map_x(u->dest_x) == sector_x &&
                u->dest_y == dst_y) {
                cnt++;
            }
        }
        const u8 reg_idx = static_cast<u8>(world.party_exists[party]);
        if (order_rec->priority[party] != static_cast<u8>(cnt)) {
            u16 uidx = 0U;
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   sim_find_nearest_unit(engine, &uidx, 3, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                u->order_flags &= static_cast<u8>(~to_raw(UnitOrder::Rally));
                cnt++;
            }
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   sim_find_nearest_unit(engine, &uidx, 2, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   sim_find_nearest_unit(engine, &uidx, 1, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while (static_cast<i16>(cnt) < static_cast<i16>(order_rec->priority[party]) &&
                   sim_find_nearest_unit(engine, &uidx, 0, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while (static_cast<i16>(cnt) > static_cast<i16>(order_rec->priority[party]) &&
                   sim_find_furthest_assigned(engine, &uidx, static_cast<char>(reg_idx), rec_x, dst_y) != 0U) {
                Unit *u = &world.units[uidx];
                u->path_len = 0U;
                u->dest_x = u->home_x;
                u->dest_y = u->home_y;
                cnt--;
            }
        }
    }
}

u8 orders_get_priority_px(GameEngine &engine, u8 party)
{
    WorldState &world = engine.world_mut();
    world.focus_max_prio = orders_get_max_priority(engine, party);
    u16 px = (world.focus_max_prio == 0U)
                 ? 0U
                 : static_cast<u16>((static_cast<i32>(world.cur_stance.priority[party]) * 80L) /
                                    static_cast<i32>(world.focus_max_prio));
    if (px > 0x50U) {
        px = 0x50U;
    }
    return static_cast<u8>(px);
}

void orders_get_stance_pcts(GameEngine &engine, u8 party, u8 *build, u8 *train, u8 *recruit)
{
    orders_calc_stance_pcts(&engine.world_mut().cur_stance, party, build, train, recruit);
}

void orders_calc_stance_pcts(TileOrderRec *order_rec, u8 party,
                             u8 *build, u8 *train, u8 *recruit)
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

void sim_on_unit_exit_view(GameEngine &engine, void *unit, u8 dir)
{
    Unit *u = static_cast<Unit *>(unit);
    const u8 is_enemy = kUnitDefs[u->unit_type].side;
    i16 tx = u->x;

    if (dir == 0xFFU) {
        dir = static_cast<u8>(engine.rand_range(4));
        const u8 start_dir = dir;
        do {
            tx = u->x;
            if (sim_check_exit_dir(engine, &tx, u->y, dir, is_enemy) == 0U) {
                goto do_move;
            }
            dir = static_cast<u8>((dir + 1U) & 3U);
        } while (dir != start_dir);
        return;
    }
    tx = u->x;
    dir ^= 2U;

do_move:
    const i16 ty = static_cast<i16>(u->y + static_cast<i16>(kDirDy[dir]));
    u->y = ty;
    u->x = build_wrap_map_x(engine, static_cast<i16>(tx + static_cast<i16>(kDirDx[dir])), ty);
    sim_recount_units(engine);
    engine.battle_mut().ent_map_dirty = 1U;
}

void sim_tick(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    EngineConfig &cfg = engine.config_mut();

    world.game_unsaved = 1U;
    world.game_day++;
    cfg.sub_err = 3U;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }
    world.pass_time_flag = 0U;
    sim_tick_units(engine);
    if (cfg.hud_dirty == 0U) {
        world.ai_tick_timer++;
        if (world.ai_tick_timer > 9U) {
            world.ai_tick_timer = 0U;
            cfg.sub_err = 7U;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
            ai_strategic_tick(engine);
        }
        world.season_tick_timer++;
        if (world.season_tick_timer > 14U) {
            world.season_tick_timer = 0U;
            cfg.sub_err = 5U;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
            econ_season_tick(engine);
            victory_check_castle_growth(engine);
            cmd_clear_mode(engine);
            season_advance(engine);
        }
        if (world.force_season_flag != 0U) {
            season_advance(engine);
        }
        world.econ_tick_timer++;
        if (world.econ_tick_timer > 4U) {
            world.econ_tick_timer = 0U;
            cfg.sub_err = 0x20U;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
            econ_tick(engine);
            cfg.sub_err = 0x3CU;
            if (cfg.debug_flag != 0U) {
                std::printf("%d \r", static_cast<int>(cfg.sub_err));
            }
        }
        world.sim_tick_count++;
        world.sim_last_tick = engine.view().current_ticks();
    }
}

void sim_on_entity_stoned(GameEngine &engine)
{
    const WorldState &world = engine.world();

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (build_tile_in_view(engine, u->x, u->y) != 0U) {
            for (i16 missing = sim_missing_view_ents(engine, static_cast<i16>(i)); missing != 0; missing--) {
                const i8 side = ((u->move_dir & 1U) == 0U)
                                    ? static_cast<i8>(0)
                                    : static_cast<i8>(static_cast<i16>(u->move_dir) - 2);
                if (unit_add_display_entity(engine, static_cast<i16>(i), side, 0U) == 0U) {
                    break;
                }
            }
        }
    }
}

void sim_sum_view_power(const GameEngine &engine, u32 *friendly_out, u32 *enemy_out)
{
    const WorldState &world = engine.world();
    *enemy_out = 0U;
    *friendly_out = 0U;
    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (build_tile_in_view(engine, u->x, u->y) != 0U) {
            const i16 power = static_cast<i16>(static_cast<u16>(u->count) *
                                               static_cast<u16>(u->level) *
                                               static_cast<u16>(u->level));
            if (kUnitDefs[u->unit_type].side == 0U) {
                *friendly_out += static_cast<u32>(static_cast<i32>(power));
            } else {
                *enemy_out += static_cast<u32>(static_cast<i32>(power));
            }
        }
    }
}

void sim_sum_ent_hp(const GameEngine &engine, u32 *friendly_out, u32 *enemy_out)
{
    const BattleScene &battle = engine.battle();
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
