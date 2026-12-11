/*
 * ai_strategy.c: AI strategic commander, raid dispatch, dispersion & war declarations.
 */
#include <stdlib.h>
#include "strong.hpp"
namespace stronghold {

/* Finds a region unit not currently stationed at home that can be sent to (tx, ty). */
i16 ai_find_raid_unit(GameApp &app, u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty)
{
    i16 tx_m = offscreen_tile_to_map_x(tx);
    i16 hx_m = offscreen_tile_to_map_x(hx);
    u16 i;
    Unit *u;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (u->region_idx == reg_idx && (u->order_flags & to_raw(UnitOrder::Home)) == 0) {
            i16 ux_m = offscreen_tile_to_map_x(u->x);
            if ((ux_m == hx_m && u->y == hy) ||
                (offscreen_tile_to_map_x(u->dest_x) != tx_m ||
                 u->dest_y != ty)) {
                return (i16)i;
            }
        }
    }
    return -1;
}

/* Marks units already heading to (tx, ty) as busy and dispatches up to count more. */
i16 ai_dispatch_raid(GameApp &app, u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy)
{
    u16 i;
    i16 sent;
    i16 idx;
    Unit *u;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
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
        sent = 0;
        while (sent < (i16)count &&
               (idx = ai_find_raid_unit(app, reg_idx, hx, hy, tx, ty)) >= 0) {
            u = &app.world.units[(u16)idx];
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
u8 ai_find_nearest_unit(GameApp &app, u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0xFFFFU;
    i16 tx_m = offscreen_tile_to_map_x(tx);
    u16 i;
    Unit *u;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (u->region_idx == reg_idx) {
            i16 ux_m = offscreen_tile_to_map_x(u->x);
            u16 dist = (u16)(abs((int)ux_m - (int)tx_m) + abs((int)u->y - (int)ty) * 2);
            if (dist != 0 && dist < best_dist &&
                (u->order_flags & to_raw(UnitOrder::Home)) == 0 &&
                (allow_busy != 0 || (u->order_flags & to_raw(UnitOrder::RaidBusy)) == 0)) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (u8)(best_dist != 0xFFFFU);
}

/* Ensures at least count units from reg_idx are at or heading to (tx, ty). */
void ai_dispatch_units(GameApp &app, u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy)
{
    i16 have;
    u16 i;
    Unit *u;

    if (count == 0) {
        return;
    }

    have = 0;
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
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

    while (have < (i16)count && ai_find_nearest_unit(app, &i, mark_busy, reg_idx, tx, ty)) {
        u = &app.world.units[i];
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
void ai_add_waypoint(GameApp &app, u8 reg_idx, u8 kind, i16 x, i16 y)
{
    i16 have;
    u16 i;
    Unit *u;

    if (kind == 0) {
        return;
    }

    have = 0;
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (u->region_idx == reg_idx) {
            if (offscreen_tile_to_map_x(u->dest_x) == offscreen_tile_to_map_x(x) &&
                u->dest_y == y) {
                have++;
            }
        }
    }

    while (have < (i16)kind && ai_find_nearest_unit(app, &i, 2, reg_idx, x, y)) {
        u = &app.world.units[i];
        u->path_len = 0;
        u->dest_x = x;
        u->dest_y = y;
        have++;
    }
    while (have < (i16)kind && ai_find_nearest_unit(app, &i, 1, reg_idx, x, y)) {
        u = &app.world.units[i];
        u->path_len = 0;
        u->dest_x = x;
        u->dest_y = y;
        have++;
    }
    while (have < (i16)kind && ai_find_nearest_unit(app, &i, 0, reg_idx, x, y)) {
        u = &app.world.units[i];
        u->path_len = 0;
        u->dest_x = x;
        u->dest_y = y;
        have++;
    }
}

/* Spiral search for the nearest passable tile.
 * Preserves the original 1993 sign-multiplier quirk (uses sy for both axes). */
u8 ai_find_passable_near(GameApp &app, i16 *x, i16 *y)
{
    i16 bx = *x;
    i16 by = *y;
    u16 r, dx, dy;
    i8 sx, sy;

    for (r = 0; r < 100U; r++) {
        for (dx = 0; dx <= r; dx++) {
            for (dy = 0; dy <= r; dy++) {
                for (sx = -1; sx <= -1 || (dx != 0 && sx <= 1); sx = (i8)(sx + 2)) {
                    for (sy = -1; sy <= -1 || (dy != 0 && sy <= 1); sy = (i8)(sy + 2)) {
                        i16 cx = (i16)(bx + (i16)dx * (i16)sy);
                        i16 cy = (i16)(by + (i16)dy * (i16)sy);
                        if (sim_tile_passable(app, cx, cy)) {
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
void ai_clear_busy_flags(GameApp &app, u8 reg_idx)
{
    u16 i;

    for (i = 0; i < app.world.unit_count; i++) {
        Unit *u = &app.world.units[i];
        if (u->region_idx == reg_idx) {
            u->order_flags &= (u8)~to_raw(UnitOrder::RaidBusy);
        }
    }
}

/* Counts forces per region, triggers AI defense/raids/patrols, then disperses crowds. */
void ai_strategic_tick(GameApp &app)
{
    u16 r, u_idx, target_u;
    u16 near_enemy_dist, near_reg_dist;
    i16 home_xm;
    u8 near_reg;
    Region *reg;
    Unit *u;
    char msg_buf[81];

    for (r = 0; r < app.world.region_count; r++) {
        i16 rx, ry;
        reg = app.world.regions[r].get();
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

        for (u_idx = 0; u_idx < app.world.unit_count; u_idx++) {
            int dx, dy, dist;
            u = &app.world.units[u_idx];
            if (u->region_idx == (u8)r) {
                dx = abs((int)rx - (int)u->x);
                dy = abs((int)ry - (int)u->y);
                reg->total_units++;
                if (dx / 2 + dy < 10) {
                    reg->near_own_units++;
                    if (ry == u->y &&
                        offscreen_tile_to_map_x(u->x) == home_xm) {
                        reg->home_units++;
                    }
                }
            } else if (kUnitDefs[u->unit_type].side != reg->side) {
                dx = abs((int)rx - (int)u->x);
                dy = abs((int)ry - (int)u->y);
                dist = dx / 2 + dy;
                if ((u16)dist < near_enemy_dist) {
                    target_u = u_idx;
                    near_enemy_dist = (u16)dist;
                }
                if (dist < 10) {
                    reg->near_enemies++;
                }
            }
        }
        reg->target_unit = (i16)target_u;

        near_reg = 0xFF;
        if (reg->ai_enabled != 0) {
            near_reg_dist = 0xFFFFU;
            for (u_idx = 0; u_idx < app.world.region_count; u_idx++) {
                Region *other = app.world.regions[u_idx].get();
                if (other->side != reg->side) {
                    int dx = abs((int)rx - (int)other->castle_x);
                    int dy = abs((int)ry - (int)other->castle_y);
                    u16 d = (u16)(dx / 2 + dy);
                    if (d < near_reg_dist) {
                        near_reg = (u8)u_idx;
                        near_reg_dist = d;
                    }
                }
            }
        }
        reg->target_region = near_reg;
    }

    for (r = 0; r < app.world.region_count; r++) {
        i16 rx, ry;
        reg = app.world.regions[r].get();
        if (reg->ai_enabled == 0 || reg->is_active == 0) {
            continue;
        }

        rx = reg->castle_x;
        ry = reg->castle_y;

        ai_check_war_trigger(app, (u8)r);

        if (reg->target_unit == -1) {
            near_enemy_dist = 0xFFFFU;
            target_u = 0xFFFFU;
        } else {
            target_u = (u16)reg->target_unit;
            u = &app.world.units[target_u];
            near_enemy_dist = (u16)(abs((int)rx - (int)u->x) / 2 +
                                    abs((int)ry - (int)u->y));
        }

        if (reg->near_enemies != 0 && near_enemy_dist < 10U) {
            ai_clear_busy_flags(app, (u8)r);
            if (reg->home_units >= 10U && target_u != 0xFFFFU) {
                u = &app.world.units[target_u];
                ai_dispatch_units(app, (u8)r, 5, u->x, u->y, 1);
            }
            ai_dispatch_units(app, (u8)r, 10, rx, ry, 0);
            reg->ai_state = 1;
        } else if (reg->target_region != 0xFFU && (reg->flags & to_raw(RegionFlag::AtWar)) != 0) {
            u8 tgt = reg->target_region;
            Region *tgt_reg = app.world.regions[tgt].get();
            i16 trx = tgt_reg->castle_x;
            i16 try_ = tgt_reg->castle_y;
            ai_clear_busy_flags(app, (u8)r);
            if (reg->home_units >= 15U) {
                ai_dispatch_raid(app, (u8)r, 10, trx, try_, rx, ry);
                if (reg->ai_state != 2) {
                    msg_show_modal(app, 
                        AssetStore::sprintf(msg_buf,
                            "Spies report %s heading towards stronghold. (%d, %d)",
                            kUnitDefs[reg->unit_type].name,
                            (int)offscreen_tile_to_map_x(trx),
                            (int)try_),
                        app.screen_fb());
                }
            }
            ai_dispatch_units(app, (u8)r, 15, rx, ry, 0);
            reg->ai_state = 2;
        } else if (reg->home_units < 10U) {
            ai_dispatch_units(app, (u8)r, 10, rx, ry, 0);
            reg->ai_state = 0;
        } else {
            i16 pwr;
            reg->ai_state = 0;
            pwr = ai_monster_power(reg->unit_type);
            if ((i16)app.world.monster_threat < pwr) {
                i16 px = (i16)(rx - 20 + (i16)app.engine.rand_range(40));
                i16 py = (i16)(ry - 10 + (i16)app.engine.rand_range(20));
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
                ai_add_waypoint(app, (u8)r, 1, px, py);
            }
        }
    }

    ai_disperse_crowds(app);
}

/* Counts same-side units on tile (x, y), returning 0xFF if an enemy is present. */
i16 ai_count_tile_units(GameApp &app, i16 x, i16 y, char is_enemy, u8 *has_home)
{
    i16 xm = offscreen_tile_to_map_x(x);
    i16 count = 0;
    u16 i;
    Unit *u;

    *has_home = 0;
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if ((u->order_flags & to_raw(UnitOrder::Home)) != 0 &&
            offscreen_tile_to_map_x(u->home_x) == xm &&
            u->home_y == y) {
            *has_home = 1;
        }
        if (offscreen_tile_to_map_x(u->x) == xm &&
            u->y == y) {
            if ((char)kUnitDefs[u->unit_type].side != is_enemy) {
                return 0xFF;
            }
            count++;
        }
    }
    return count;
}

/* Nudges idle stacked units onto less-crowded adjacent tiles. */
void ai_disperse_crowds(GameApp &app)
{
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

    for (i = 0; i < app.world.unit_count; i++) {
        app.world.units[i].battle_done = 0;
    }

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (u->battle_done != 0) {
            continue;
        }
        u->battle_done = 1;
        reg_idx = u->region_idx;
        unit_id = u->unit_type;
        is_enemy = (char)kUnitDefs[unit_id].side;

        if ((u->in_combat == 0 && is_enemy == 0) ||
            (is_enemy != 0 && reg_idx != 0xFFU && app.world.regions[reg_idx]->ai_state == 0)) {
            xm = offscreen_tile_to_map_x(u->x);
            if (u->dest_x == 0 && u->dest_y == 0 &&
                (u->order_flags & (to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Home))) == 0) {
                pick = i;
            } else {
                pick = 0xFFFFU;
            }

            stack_cnt = 1;
            for (j = (u16)(i + 1U); j < app.world.unit_count; j++) {
                u2 = &app.world.units[j];
                if (offscreen_tile_to_map_x(u2->x) == xm &&
                    u2->y == u->y) {
                    u2->battle_done = 1;
                    if (u2->dest_x == 0 && u2->dest_y == 0 &&
                        u2->in_combat == 0 &&
                        (char)kUnitDefs[u2->unit_type].side == is_enemy) {
                        stack_cnt++;
                        if ((u2->order_flags & (to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Home))) == 0) {
                            pick = j;
                        }
                    }
                }
            }

            if (pick != 0xFFFFU && stack_cnt > 1U) {
                Unit *up = &app.world.units[pick];
                start_dir = (u8)app.engine.rand_range(4);
                dir = start_dir;
                do {
                    nx = offscreen_tile_to_map_x((i16)(up->x + kDirDx[dir] * 4));
                    ny = (i16)(up->y + kDirDy[dir]);
                    if (sim_tile_passable(app, nx, ny)) {
                        u16 adj_cnt = (u16)ai_count_tile_units(app, nx, ny, is_enemy, &has_home);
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
                    dir = (u8)((dir + 1U) & 3U);
                } while (dir != start_dir);
            }
        }
    }
}

/* Chance for an enemy stronghold to declare war when one of its units dies. */
void ai_on_unit_casualty(GameApp &app, u8 reg_idx)
{
    Region *reg;
    u8 unit_id;
    u16 pwr;
    char msg_buf[81];

    if (reg_idx == 0xFFU) {
        return;
    }
    reg = app.world.regions[reg_idx].get();
    if (reg->side != 0 && reg->war_timer == 0) {
        unit_id = reg->unit_type;
        pwr = (u16)((u16)kUnitDefs[unit_id].undead_hd +
                    (u16)kUnitDefs[unit_id].base_level +
                    (u16)kUnitDefs[unit_id].power_bonus);
        if (pwr < app.world.monster_threat && (reg->flags & to_raw(RegionFlag::AtWar)) == 0 &&
            (i16)app.engine.rand_range(100) < (i16)(app.world.monster_threat - pwr)) {
            reg->war_timer = 25;
            app.play_music(0x52, 0);
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s is attacking.",
                                   unit_capitalize_temp(app, reg->name)),
                app.hud.combat_msg_fb);
            reg->flags |= to_raw(RegionFlag::AtWar);
        }
    }
}

/* Returns sum of monster threat ratings (undead_hd + base_level + power_bonus). */
i16 ai_monster_power(u8 unit_type)
{
    return (i16)((i16)kUnitDefs[unit_type].undead_hd +
                 (i16)kUnitDefs[unit_type].base_level +
                 (i16)kUnitDefs[unit_type].power_bonus);
}

/* Periodic chance for a strong monster lord to launch an attack on a neighbor. */
void ai_check_war_trigger(GameApp &app, u8 reg_idx)
{
    Region *reg = app.world.regions[reg_idx].get();
    i16 pwr = ai_monster_power(reg->unit_type);
    u8 target;
    u16 tgt_units;
    char msg_buf[81];

    if (pwr < (i16)app.world.monster_threat &&
        reg->war_timer == 0 &&
        reg->ai_enabled != 0 &&
        (reg->flags & to_raw(RegionFlag::AtWar)) == 0 &&
        reg->total_units >= 10U &&
        reg->target_region != 0xFFU) {
        target = reg->target_region;
        tgt_units = app.world.regions[target]->total_units;
        if ((tgt_units < 80U || app.engine.rand_range(40) == 0) && reg->abilities[1] >= 9) {
            u8 roll;
            if (tgt_units < 40U) {
                if (tgt_units < 20U) {
                    return;
                }
                roll = (u8)app.engine.rand_range(120);
            } else {
                roll = (u8)app.engine.rand_range(80);
            }
            if (roll == 0) {
                app.play_music(0x52, 0);
                reg->war_timer = 25;
                msg_show_modal(app, 
                    AssetStore::sprintf(msg_buf, "Intelligence reports %s attacking.",
                                       unit_capitalize_temp(app, reg->name)),
                    app.hud.combat_msg_fb);
                reg->flags |= to_raw(RegionFlag::AtWar);
            }
        }
    }
}

/* Decrements enemy attack/cooldown timer; switches attack state to cooldown. */
void ai_tick_war_timer(GameApp &app, i16 reg_idx)
{
    Region *reg = app.world.regions[(u16)reg_idx].get();
    i16 timer;

    if (reg->side != 0) {
        timer = reg->war_timer;
        if (timer != 0) {
            timer--;
            reg->war_timer = timer;
            if ((reg->flags & to_raw(RegionFlag::AtWar)) != 0 && timer == 0) {
                reg->war_timer = 10;
                reg->flags &= (u8)~to_raw(RegionFlag::AtWar);
            }
        }
    }
}

} // namespace stronghold
