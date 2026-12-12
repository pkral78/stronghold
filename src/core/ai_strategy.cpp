/*
 * ai_strategy.cpp: AI strategic commander, raid dispatch, dispersion & war declarations.
 */
#include <cstdio>
#include <cstdlib>

#include "sim.hpp"

namespace stronghold {

/* Finds a region unit not currently stationed at home that can be sent to (tx, ty). */
i16 ai_find_raid_unit(GameEngine &engine, u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty)
{
    WorldState &world = engine.world_mut();
    i16 tx_m = offscreen_tile_to_map_x(tx);
    i16 hx_m = offscreen_tile_to_map_x(hx);

    for (u16 i = 0; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (u->region_idx == reg_idx && (u->order_flags & to_raw(UnitOrder::Home)) == 0) {
            i16 ux_m = offscreen_tile_to_map_x(u->x);
            if ((ux_m == hx_m && u->y == hy) ||
                (offscreen_tile_to_map_x(u->dest_x) != tx_m ||
                 u->dest_y != ty)) {
                return static_cast<i16>(i);
            }
        }
    }
    return -1;
}

/* Marks units already heading to (tx, ty) as busy and dispatches up to count more. */
i16 ai_dispatch_raid(GameEngine &engine, u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy)
{
    WorldState &world = engine.world_mut();

    for (u16 i = 0; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (u->region_idx == reg_idx) {
            if ((offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(tx) &&
                 u->y == ty) ||
                (offscreen_tile_to_map_x(u->dest_x) == offscreen_tile_to_map_x(tx) &&
                 u->dest_y == ty)) {
                u->order_flags |= to_raw(UnitOrder::RaidBusy);
            }
        }
    }

    if (count != 0) {
        i16 sent = 0;
        i16 idx;
        while (sent < static_cast<i16>(count) &&
               (idx = ai_find_raid_unit(engine, reg_idx, hx, hy, tx, ty)) >= 0) {
            Unit *u = &world.units[static_cast<u16>(idx)];
            u->path_len = 0;
            u->dest_x = tx;
            u->dest_y = ty;
            u->order_flags |= to_raw(UnitOrder::RaidBusy);
            sent++;
        }
    }
    return -1;
}

/* Finds the nearest eligible unit belonging to reg_idx to (tx, ty). */
u8 ai_find_nearest_unit(GameEngine &engine, u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty)
{
    const WorldState &world = engine.world();
    u16 best_dist = 0xFFFFU;
    i16 tx_m = offscreen_tile_to_map_x(tx);

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (u->region_idx == reg_idx) {
            i16 ux_m = offscreen_tile_to_map_x(u->x);
            u16 dist = static_cast<u16>(std::abs(static_cast<int>(ux_m) - static_cast<int>(tx_m)) +
                                        std::abs(static_cast<int>(u->y) - static_cast<int>(ty)) * 2);
            if (dist != 0 && dist < best_dist &&
                (u->order_flags & to_raw(UnitOrder::Home)) == 0 &&
                (allow_busy != 0 || (u->order_flags & to_raw(UnitOrder::RaidBusy)) == 0)) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return static_cast<u8>(best_dist != 0xFFFFU);
}

/* Ensures at least count units from reg_idx are at or heading to (tx, ty). */
void ai_dispatch_units(GameEngine &engine, u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy)
{
    WorldState &world = engine.world_mut();
    i16 have = 0;
    u16 i;

    if (count == 0) {
        return;
    }

    for (i = 0; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (u->region_idx == reg_idx) {
            if ((offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(tx) &&
                 u->y == ty) ||
                (offscreen_tile_to_map_x(u->dest_x) == offscreen_tile_to_map_x(tx) &&
                 u->dest_y == ty)) {
                have++;
                if (mark_busy != 0) {
                    u->order_flags |= to_raw(UnitOrder::RaidBusy);
                }
            }
        }
    }

    while (have < static_cast<i16>(count) && ai_find_nearest_unit(engine, &i, mark_busy, reg_idx, tx, ty)) {
        Unit *u = &world.units[i];
        u->path_len = 0;
        u->dest_x = tx;
        u->dest_y = ty;
        if (mark_busy != 0) {
            u->order_flags |= to_raw(UnitOrder::RaidBusy);
        }
        have++;
    }
}

/* Dispatches up to count units of reg_idx to waypoint (x, y). */
void ai_add_waypoint(GameEngine &engine, u8 reg_idx, u8 kind, i16 x, i16 y)
{
    WorldState &world = engine.world_mut();
    i16 have = 0;
    u16 i;

    if (kind == 0) {
        return;
    }

    for (i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (u->region_idx == reg_idx) {
            if (offscreen_tile_to_map_x(u->dest_x) == offscreen_tile_to_map_x(x) &&
                u->dest_y == y) {
                have++;
            }
        }
    }

    while (have < static_cast<i16>(kind) && ai_find_nearest_unit(engine, &i, 2, reg_idx, x, y)) {
        Unit *u = &world.units[i];
        u->path_len = 0;
        u->dest_x = x;
        u->dest_y = y;
        have++;
    }
    while (have < static_cast<i16>(kind) && ai_find_nearest_unit(engine, &i, 1, reg_idx, x, y)) {
        Unit *u = &world.units[i];
        u->path_len = 0;
        u->dest_x = x;
        u->dest_y = y;
        have++;
    }
    while (have < static_cast<i16>(kind) && ai_find_nearest_unit(engine, &i, 0, reg_idx, x, y)) {
        Unit *u = &world.units[i];
        u->path_len = 0;
        u->dest_x = x;
        u->dest_y = y;
        have++;
    }
}

/* Spiral search for the nearest passable tile.
 * Preserves the original 1993 sign-multiplier quirk (uses sy for both axes). */
u8 ai_find_passable_near(GameEngine &engine, i16 *x, i16 *y)
{
    i16 bx = *x;
    i16 by = *y;

    for (u16 r = 0; r < 100U; r++) {
        for (u16 dx = 0; dx <= r; dx++) {
            for (u16 dy = 0; dy <= r; dy++) {
                for (i8 sx = -1; sx <= -1 || (dx != 0 && sx <= 1); sx = static_cast<i8>(sx + 2)) {
                    for (i8 sy = -1; sy <= -1 || (dy != 0 && sy <= 1); sy = static_cast<i8>(sy + 2)) {
                        i16 cx = static_cast<i16>(bx + static_cast<i16>(dx) * static_cast<i16>(sy));
                        i16 cy = static_cast<i16>(by + static_cast<i16>(dy) * static_cast<i16>(sy));
                        if (sim_tile_passable(engine, cx, cy)) {
                            *x = cx;
                            *y = cy;
                            return 1;
                        }
                    }
                }
            }
        }
    }
    return 0;
}

/* Clears the bit-3 busy/raid flag on all units belonging to reg_idx. */
void ai_clear_busy_flags(GameEngine &engine, u8 reg_idx)
{
    WorldState &world = engine.world_mut();

    for (u16 i = 0; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (u->region_idx == reg_idx) {
            u->order_flags &= static_cast<u8>(~to_raw(UnitOrder::RaidBusy));
        }
    }
}

/* Counts forces per region, triggers AI defense/raids/patrols, then disperses crowds. */
void ai_strategic_tick(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    u16 r, u_idx, target_u;
    u16 near_enemy_dist, near_reg_dist;
    i16 home_xm;
    u8 near_reg;
    Region *reg;
    Unit *u;
    char msg_buf[81];

    for (r = 0; r < world.region_count; r++) {
        i16 rx, ry;
        reg = world.regions[r].get();
        if (reg->is_active == 0) {
            continue;
        }

        reg->home_units = 0;
        reg->near_own_units = 0;
        reg->near_enemies = 0;
        reg->total_units = 0;
        near_enemy_dist = 0xFFFFU;
        target_u = 0xFFFFU;
        rx = reg->castle_x;
        ry = reg->castle_y;
        home_xm = offscreen_tile_to_map_x(rx);

        for (u_idx = 0; u_idx < world.unit_count; u_idx++) {
            int dx, dy, dist;
            u = &world.units[u_idx];
            if (u->region_idx == static_cast<u8>(r)) {
                dx = std::abs(static_cast<int>(rx) - static_cast<int>(u->x));
                dy = std::abs(static_cast<int>(ry) - static_cast<int>(u->y));
                reg->total_units++;
                if (dx / 2 + dy < 10) {
                    reg->near_own_units++;
                    if (ry == u->y &&
                        offscreen_tile_to_map_x(u->x) == home_xm) {
                        reg->home_units++;
                    }
                }
            } else if (kUnitDefs[u->unit_type].side != reg->side) {
                dx = std::abs(static_cast<int>(rx) - static_cast<int>(u->x));
                dy = std::abs(static_cast<int>(ry) - static_cast<int>(u->y));
                dist = dx / 2 + dy;
                if (static_cast<u16>(dist) < near_enemy_dist) {
                    target_u = u_idx;
                    near_enemy_dist = static_cast<u16>(dist);
                }
                if (dist < 10) {
                    reg->near_enemies++;
                }
            }
        }
        reg->target_unit = static_cast<i16>(target_u);

        near_reg = 0xFF;
        if (reg->ai_enabled != 0) {
            near_reg_dist = 0xFFFFU;
            for (u_idx = 0; u_idx < world.region_count; u_idx++) {
                Region *other = world.regions[u_idx].get();
                if (other->side != reg->side) {
                    int dx = std::abs(static_cast<int>(rx) - static_cast<int>(other->castle_x));
                    int dy = std::abs(static_cast<int>(ry) - static_cast<int>(other->castle_y));
                    u16 d = static_cast<u16>(dx / 2 + dy);
                    if (d < near_reg_dist) {
                        near_reg = static_cast<u8>(u_idx);
                        near_reg_dist = d;
                    }
                }
            }
        }
        reg->target_region = near_reg;
    }

    for (r = 0; r < world.region_count; r++) {
        i16 rx, ry;
        reg = world.regions[r].get();
        if (reg->ai_enabled == 0 || reg->is_active == 0) {
            continue;
        }

        rx = reg->castle_x;
        ry = reg->castle_y;

        ai_check_war_trigger(engine, static_cast<u8>(r));

        if (reg->target_unit == -1) {
            near_enemy_dist = 0xFFFFU;
            target_u = 0xFFFFU;
        } else {
            target_u = static_cast<u16>(reg->target_unit);
            u = &world.units[target_u];
            near_enemy_dist = static_cast<u16>(std::abs(static_cast<int>(rx) - static_cast<int>(u->x)) / 2 +
                                               std::abs(static_cast<int>(ry) - static_cast<int>(u->y)));
        }

        if (reg->near_enemies != 0 && near_enemy_dist < 10U) {
            ai_clear_busy_flags(engine, static_cast<u8>(r));
            if (reg->home_units >= 10U && target_u != 0xFFFFU) {
                u = &world.units[target_u];
                ai_dispatch_units(engine, static_cast<u8>(r), 5, u->x, u->y, 1);
            }
            ai_dispatch_units(engine, static_cast<u8>(r), 10, rx, ry, 0);
            reg->ai_state = 1;
        } else if (reg->target_region != 0xFFU && (reg->flags & to_raw(RegionFlag::AtWar)) != 0) {
            u8 tgt = reg->target_region;
            Region *tgt_reg = world.regions[tgt].get();
            i16 trx = tgt_reg->castle_x;
            i16 try_ = tgt_reg->castle_y;
            ai_clear_busy_flags(engine, static_cast<u8>(r));
            if (reg->home_units >= 15U) {
                ai_dispatch_raid(engine, static_cast<u8>(r), 10, trx, try_, rx, ry);
                if (reg->ai_state != 2) {
                    (void)std::snprintf(msg_buf, sizeof(msg_buf),
                                        "Spies report %s heading towards stronghold. (%d, %d)",
                                        kUnitDefs[reg->unit_type].name,
                                        static_cast<int>(offscreen_tile_to_map_x(trx)),
                                        static_cast<int>(try_));
                    engine.events().on_message(MsgTarget::ModalBanner, msg_buf, false);
                }
            }
            ai_dispatch_units(engine, static_cast<u8>(r), 15, rx, ry, 0);
            reg->ai_state = 2;
        } else if (reg->home_units < 10U) {
            ai_dispatch_units(engine, static_cast<u8>(r), 10, rx, ry, 0);
            reg->ai_state = 0;
        } else {
            reg->ai_state = 0;
            i16 pwr = ai_monster_power(reg->unit_type);
            if (static_cast<i16>(world.monster_threat) < pwr) {
                i16 px = static_cast<i16>(rx - 20 + static_cast<i16>(engine.rand_range(40)));
                i16 py = static_cast<i16>(ry - 10 + static_cast<i16>(engine.rand_range(20)));
                if (px < 4) {
                    px = 4;
                }
                if (px > 140) {
                    px = 139;
                }
                if (py < 1) {
                    py = 1;
                }
                if (py > 58) {
                    py = 58;
                }
                ai_add_waypoint(engine, static_cast<u8>(r), 1, px, py);
            }
        }
    }

    ai_disperse_crowds(engine);
}

/* Counts same-side units on tile (x, y), returning 0xFF if an enemy is present. */
i16 ai_count_tile_units(GameEngine &engine, i16 x, i16 y, char is_enemy, u8 *has_home)
{
    const WorldState &world = engine.world();
    i16 xm = offscreen_tile_to_map_x(x);
    i16 count = 0;

    *has_home = 0;
    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if ((u->order_flags & to_raw(UnitOrder::Home)) != 0 &&
            offscreen_tile_to_map_x(u->home_x) == xm &&
            u->home_y == y) {
            *has_home = 1;
        }
        if (offscreen_tile_to_map_x(u->x) == xm &&
            u->y == y) {
            if (static_cast<char>(kUnitDefs[u->unit_type].side) != is_enemy) {
                return 0xFF;
            }
            count++;
        }
    }
    return count;
}

/* Nudges idle stacked units onto less-crowded adjacent tiles. */
void ai_disperse_crowds(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    u16 i, j;
    u16 pick;
    u16 stack_cnt;
    u8 reg_idx, unit_id;
    char is_enemy;
    u8 has_home;
    i16 xm, nx, ny;
    u8 start_dir, dir;
    Unit *u;
    Unit *u2;

    for (i = 0; i < world.unit_count; i++) {
        world.units[i].battle_done = 0;
    }

    for (i = 0; i < world.unit_count; i++) {
        u = &world.units[i];
        if (u->battle_done != 0) {
            continue;
        }
        u->battle_done = 1;
        reg_idx = u->region_idx;
        unit_id = u->unit_type;
        is_enemy = static_cast<char>(kUnitDefs[unit_id].side);

        if ((u->in_combat == 0 && is_enemy == 0) ||
            (is_enemy != 0 && reg_idx != 0xFFU && world.regions[reg_idx]->ai_state == 0)) {
            xm = offscreen_tile_to_map_x(u->x);
            if (u->dest_x == 0 && u->dest_y == 0 &&
                (u->order_flags & (to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Home))) == 0) {
                pick = i;
            } else {
                pick = 0xFFFFU;
            }

            stack_cnt = 1;
            for (j = static_cast<u16>(i + 1U); j < world.unit_count; j++) {
                u2 = &world.units[j];
                if (offscreen_tile_to_map_x(u2->x) == xm &&
                    u2->y == u->y) {
                    u2->battle_done = 1;
                    if (u2->dest_x == 0 && u2->dest_y == 0 &&
                        u2->in_combat == 0 &&
                        static_cast<char>(kUnitDefs[u2->unit_type].side) == is_enemy) {
                        stack_cnt++;
                        if ((u2->order_flags & (to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Home))) == 0) {
                            pick = j;
                        }
                    }
                }
            }

            if (pick != 0xFFFFU && stack_cnt > 1U) {
                Unit *up = &world.units[pick];
                start_dir = static_cast<u8>(engine.rand_range(4));
                dir = start_dir;
                do {
                    nx = offscreen_tile_to_map_x(static_cast<i16>(up->x + kDirDx[dir] * 4));
                    ny = static_cast<i16>(up->y + kDirDy[dir]);
                    if (sim_tile_passable(engine, nx, ny)) {
                        u16 adj_cnt = static_cast<u16>(ai_count_tile_units(engine, nx, ny, is_enemy, &has_home));
                        if (adj_cnt < stack_cnt) {
                            up->dest_x = nx;
                            up->dest_y = ny;
                            if (is_enemy == 0 && has_home == 0) {
                                up->home_x = nx;
                                up->home_y = ny;
                                up->order_flags = to_raw(UnitOrder::Home);
                            }
                        }
                        break;
                    }
                    dir = static_cast<u8>((dir + 1U) & 3U);
                } while (dir != start_dir);
            }
        }
    }
}

/* Chance for an enemy stronghold to declare war when one of its units dies. */
void ai_on_unit_casualty(GameEngine &engine, u8 reg_idx)
{
    WorldState &world = engine.world_mut();
    char msg_buf[81];

    if (reg_idx == 0xFFU) {
        return;
    }
    Region *reg = world.regions[reg_idx].get();
    if (reg->side != 0 && reg->war_timer == 0) {
        u8 unit_id = reg->unit_type;
        u16 pwr = static_cast<u16>(static_cast<u16>(kUnitDefs[unit_id].undead_hd) +
                                   static_cast<u16>(kUnitDefs[unit_id].base_level) +
                                   static_cast<u16>(kUnitDefs[unit_id].power_bonus));
        if (pwr < world.monster_threat && (reg->flags & to_raw(RegionFlag::AtWar)) == 0 &&
            static_cast<i16>(engine.rand_range(100)) < static_cast<i16>(world.monster_threat - pwr)) {
            reg->war_timer = 25;
            engine.events().on_music_track(0x52);
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is attacking.",
                                unit_capitalize_temp(engine, reg->name));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            reg->flags |= to_raw(RegionFlag::AtWar);
        }
    }
}

/* Returns sum of monster threat ratings (undead_hd + base_level + power_bonus). */
i16 ai_monster_power(u8 unit_type)
{
    return static_cast<i16>(static_cast<i16>(kUnitDefs[unit_type].undead_hd) +
                            static_cast<i16>(kUnitDefs[unit_type].base_level) +
                            static_cast<i16>(kUnitDefs[unit_type].power_bonus));
}

/* Periodic chance for a strong monster lord to launch an attack on a neighbor. */
void ai_check_war_trigger(GameEngine &engine, u8 reg_idx)
{
    WorldState &world = engine.world_mut();
    Region *reg = world.regions[reg_idx].get();
    i16 pwr = ai_monster_power(reg->unit_type);
    char msg_buf[81];

    if (pwr < static_cast<i16>(world.monster_threat) &&
        reg->war_timer == 0 &&
        reg->ai_enabled != 0 &&
        (reg->flags & to_raw(RegionFlag::AtWar)) == 0 &&
        reg->total_units >= 10U &&
        reg->target_region != 0xFFU) {
        u8 target = reg->target_region;
        u16 tgt_units = world.regions[target]->total_units;
        if ((tgt_units < 80U || engine.rand_range(40) == 0) && reg->abilities[1] >= 9) {
            u8 roll;
            if (tgt_units < 40U) {
                if (tgt_units < 20U) {
                    return;
                }
                roll = static_cast<u8>(engine.rand_range(120));
            } else {
                roll = static_cast<u8>(engine.rand_range(80));
            }
            if (roll == 0) {
                engine.events().on_music_track(0x52);
                reg->war_timer = 25;
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "Intelligence reports %s attacking.",
                                    unit_capitalize_temp(engine, reg->name));
                engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                reg->flags |= to_raw(RegionFlag::AtWar);
            }
        }
    }
}

/* Decrements enemy attack/cooldown timer; switches attack state to cooldown. */
void ai_tick_war_timer(GameEngine &engine, i16 reg_idx)
{
    Region *reg = engine.world_mut().regions[static_cast<u16>(reg_idx)].get();

    if (reg->side != 0) {
        i16 timer = reg->war_timer;
        if (timer != 0) {
            timer--;
            reg->war_timer = timer;
            if ((reg->flags & to_raw(RegionFlag::AtWar)) != 0 && timer == 0) {
                reg->war_timer = 10;
                reg->flags &= static_cast<u8>(~to_raw(RegionFlag::AtWar));
            }
        }
    }
}

} // namespace stronghold
