/*
 * sim_orders.c: Tile passability, unit orders, simulation tick & status bar.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

#define MAP_FLAGS_AT(x, y) (app.world.map_flags[(i32)(y) * 148 + (i32)(x)])
#define MAP_ELEV_AT(x, y)  (app.world.map_elev[(i32)(y) * 148 + (i32)(x)])
#define MAP_OBJ_AT(x, y)   (app.world.map_objs[(i32)(x) * 60 + (i32)(y)])

static bool unit_can_fly(u8 uid)
{
    return (kUnitDefs[uid].flags2 & UDEF2_FLYING) != 0;
}

static u8 sim_find_nearest_unit(GameApp &app, u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty);
static u8 sim_find_furthest_assigned(GameApp &app, u16 *out_idx, char reg_idx, i16 tx, i16 ty);
static u8 sim_check_exit_dir(GameEngine &engine, i16 *px, i16 y, u8 dir, u8 is_enemy);
static void sim_sum_view_power(GameApp &app, u32 *friendly_out, u32 *enemy_out);
static void sim_sum_ent_hp(GameApp &app, u32 *friendly_out, u32 *enemy_out);
static void sim_draw_sun_dial(GameApp &app);

/* Returns 1 if tile (x, y) and (x, y+1) are in bounds and both dry (water bits == 0). */
u8 sim_tile_has_water(GameApp &app, i16 x, i16 y)
{
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0;
    }
    if ((MAP_FLAGS_AT(x, y) & 3U) != 0) {
        return 0;
    }
    if ((MAP_FLAGS_AT(x, y + 1) & 3U) != 0) {
        return 0;
    }
    return 1;
}

/* Returns 1 if (x, y) is in bounds and (x, y+1) has water bits == 0. */
u8 sim_tile_dry_south(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0;
    }
    if ((world.map_flags[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)] & 3U) != 0) {
        return 0;
    }
    return 1;
}

/* Returns 1 if the 4 corner elevations of tile (x, y) differ by < 60. */
u8 sim_tile_slope_ok(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    i16 elev[4];
    i16 mn, mx, i;

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0;
    }
    elev[0] = (i16)world.map_elev[static_cast<i32>(y) * 148 + static_cast<i32>(x)];
    elev[1] = (i16)world.map_elev[static_cast<i32>(y) * 148 + static_cast<i32>(x + 1)];
    elev[2] = (i16)world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)];
    elev[3] = (i16)world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x + 1)];
    mn = elev[0];
    mx = elev[0];
    for (i = 1; i < 4; i++) {
        if (elev[i] < mn) {
            mn = elev[i];
        }
        if (elev[i] > mx) {
            mx = elev[i];
        }
    }
    if (mx - mn < 0x3C) {
        return 1;
    }
    return 0;
}

u8 sim_tile_passable(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    u8 bldg_id;

    if (!sim_tile_dry_south(engine, x, y)) {
        return 0;
    }
    if (!sim_tile_slope_ok(engine, x, y)) {
        return 0;
    }
    bldg_id = world.tile_defs[world.map_objs[static_cast<i32>(x) * 60 + static_cast<i32>(y)]].bldg_id;
    if ((kBldgDefs[bldg_id].wall_flags & 3U) == 3U) {
        return 0;
    }
    return 1;
}

u8 sim_tile_blocked(GameEngine &engine, i16 x, i16 y, u8 dir, u8 is_enemy)
{
    const WorldState &world = engine.world();
    u8 wall;

    if (x + (i16)kDirDx[dir] < 2 || y + (i16)kDirDy[dir] < 0 ||
        x + (i16)kDirDx[dir] > 0x91 || y + (i16)kDirDy[dir] > 0x39) {
        return 1;
    }
    u16 fl = world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)];
    wall = (u8)((fl >> (dir + 4)) & 1U);
    if (!wall || is_enemy != 0) {
        return wall;
    }
    return (u8)(((fl >> (dir + 8)) & 1U) ^ 1U);
}

u8 sim_tile_blocked_fly(GameApp &app, i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly)
{
    u8 wall;

    if (x + (i16)kDirDx[dir] < 2 || y + (i16)kDirDy[dir] < 0 ||
        x + (i16)kDirDx[dir] > 0x91 || y + (i16)kDirDy[dir] > 0x39) {
        return 1;
    }
    if (can_fly != 0) {
        return 0;
    }
    wall = (u8)((MAP_FLAGS_AT(x, y) >> (dir + 4)) & 1U);
    if (!wall || is_enemy != 0) {
        return wall;
    }
    return (u8)(((MAP_FLAGS_AT(x, y) >> (dir + 8)) & 1U) ^ 1U);
}

u16 orders_get_max_priority(GameApp &app, u8 party)
{
    u16 i;
    i16 count = 0;
    Unit *u;

    if (app.world.party_exists[party] == -1) {
        return 0;
    }
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if ((i8)u->region_idx == app.world.party_exists[party] &&
            ((u16)u->x < (u16)(app.world.map_seed_y - 2) ||
             (u16)u->x > (u16)(app.world.map_seed_y + 1) ||
             u->y != app.world.map_seed_x) &&
            (u->order_flags & to_raw(UnitOrder::Home)) == 0) {
            count++;
        }
    }
    if (count > 0x50) {
        count = 0x50;
    }
    return (u16)count;
}

i16 orders_px_to_priority(GameApp &app, i16 px, u8 party)
{
    i16 res;

    app.world.focus_max_prio = orders_get_max_priority(app, party);
    res = (i16)(((i32)px * (i32)(app.world.focus_max_prio + 1U)) / 81L);
    return res;
}

void orders_clear_all(GameEngine &engine)
{
    engine.world_mut().tile_order_count = 0;
}

TileOrderRec *orders_find_for_tile(GameEngine &engine, i16 x, i16 y)
{
    WorldState &world = engine.world_mut();
    u16 i;

    for (i = 0; i < world.tile_order_count; i++) {
        if (world.tile_orders[i].x == x &&
            world.tile_orders[i].y == y) {
            return &world.tile_orders[i];
        }
    }
    return &world.default_stance;
}

/* Loads the current sector's tile-order record into engine_ctx().world.cur_stance. */
void orders_load_cur_tile(GameApp &app)
{
    u16 i;

    for (i = 0; i < app.world.tile_order_count; i++) {
        if (app.world.tile_orders[i].x == app.world.map_seed_y &&
            app.world.tile_orders[i].y == app.world.map_seed_x) {
            app.world.cur_stance = app.world.tile_orders[i];
            app.world.tile_order_cur_idx = i;
            return;
        }
    }
    app.world.default_stance.x = app.world.map_seed_y;
    app.world.default_stance.y = app.world.map_seed_x;
    app.world.cur_stance = app.world.default_stance;
    app.world.tile_order_cur_idx = app.world.tile_order_count;
}

/* Flushes display-entity HP to units, saves current tile orders, and dispatches units. */
void orders_flush_cur_tile(GameApp &app)
{
    i16 i;
    DisplayEntity *ent;
    Unit *u;

    if (app.battle.view_ents_synced != 0) {
        if (!unit_battle_active(app.engine)) {
            for (i = 0; i < (i16)app.battle.entity_count; i++) {
                ent = &app.battle.entities[i];
                u = ent->unit;
                u->cur_hp = u->max_hp;
            }
        } else {
            for (i = 0; i < (i16)app.battle.entity_count; i++) {
                ent = &app.battle.entities[i];
                u = ent->unit;
                u->cur_hp = ent->cur_hp;
            }
        }
    }

    if (app.world.tile_order_cur_idx < app.world.tile_order_count) {
        if (app.world.tile_order_cur_idx + 1U < app.world.tile_order_count) {
            memmove(&app.world.tile_orders[app.world.tile_order_cur_idx],
                    &app.world.tile_orders[app.world.tile_order_cur_idx + 1U],
                    (size_t)(app.world.tile_order_count - app.world.tile_order_cur_idx - 1U) * sizeof(TileOrderRec));
        }
        app.world.tile_order_count--;
        if (memcmp(&app.world.default_stance, &app.world.cur_stance, sizeof(TileOrderRec)) == 0) {
            orders_apply_to_tile(app, &app.world.cur_stance);
            return;
        }
    } else {
        if (memcmp(&app.world.default_stance, &app.world.cur_stance, sizeof(TileOrderRec)) == 0) {
            orders_apply_to_tile(app, &app.world.cur_stance);
            return;
        }
        if (app.world.tile_order_count >= 300U) {
            memmove(&app.world.tile_orders[0], &app.world.tile_orders[1], 299U * sizeof(TileOrderRec));
            app.world.tile_order_count = 299U;
        }
    }

    app.world.tile_orders[app.world.tile_order_count] = app.world.cur_stance;
    app.world.tile_order_count++;
    orders_apply_to_tile(app, &app.world.tile_orders[app.world.tile_order_count - 1U]);
}

u32 sim_elapsed_ticks(GameApp &app, u32 start_tick)
{
    u32 now = app.plat.input.ticks();

    if (start_tick > now) {
        return (now + 0x1800B0UL) - start_tick;
    }
    return now - start_tick;
}

void sim_dec_byte(u8 *p)
{
    if (*p != 0) {
        (*p)--;
    }
}

i16 sim_missing_view_ents(GameApp &app, i16 unit_idx)
{
    u8 i;
    u8 active = 0;
    u16 needed;
    DisplayEntity *ent;
    Unit *u;

    for (i = 0; i < app.battle.entity_count; i++) {
        ent = &app.battle.entities[i];
        if (ent->unit_idx == unit_idx &&
            ent->flee_state != 2 &&
            (ent->status_flags & to_raw(EntStatus::Incapacitated)) == 0) {
            active++;
        }
    }
    u = &app.world.units[(u16)unit_idx];
    needed = (u16)(((u16)u->count + 15U) / 16U);
    if (needed < (u16)active) {
        return 0;
    }
    return (i16)(needed - (u16)active);
}

void sim_update_region_unit(GameEngine &engine, i16 x, i16 y, u8 reg_idx, u8 *dirty_arr)
{
    WorldState &world = engine.world_mut();
    i16 sector_x;
    u8 party;
    u16 i, j, cnt;
    Unit *u;

    if ((i8)reg_idx == -1) {
        return;
    }
    sector_x = offscreen_tile_to_map_x(x);
    for (party = 0; party < 5; party++) {
        if (world.party_exists[party] == (i8)reg_idx) {
            for (i = 0; i < world.tile_order_count; i++) {
                if (offscreen_tile_to_map_x(world.tile_orders[i].x) == sector_x &&
                    world.tile_orders[i].y == y) {
                    break;
                }
            }
            if (i >= world.tile_order_count) {
                return;
            }
            cnt = 0;
            for (j = 0; j < world.unit_count; j++) {
                u = &world.units[j];
                if (offscreen_tile_to_map_x(u->dest_x) == sector_x &&
                    u->dest_y == y &&
                    u->region_idx == reg_idx) {
                    cnt++;
                }
            }
            if (world.tile_orders[i].priority[party] != (u8)cnt) {
                world.tile_orders[i].priority[party] = (u8)cnt;
                if (offscreen_tile_to_map_x(world.map_seed_y) == sector_x &&
                    world.map_seed_x == y) {
                    if (dirty_arr == NULL) {
                        engine.events().on_party_slider_dirty(party);
                    } else {
                        dirty_arr[party] = 1;
                    }
                }
            }
        }
    }
}

void sim_update_unit_order(GameEngine &engine, i16 unit_idx, i16 tx, i16 ty, void *dirty_arr)
{
    Unit *u = &engine.world_mut().units[(u16)unit_idx];
    i16 old_x, old_y;

    u->path_idx = 0;
    u->path_len = 0;
    old_x = u->dest_x;
    old_y = u->dest_y;
    if (u->x == tx && u->y == ty) {
        tx = 0;
        ty = 0;
    }
    u->dest_x = tx;
    u->dest_y = ty;
    if (old_x != 0 || old_y != 0) {
        sim_update_region_unit(engine, old_x, old_y, u->region_idx, (u8 *)dirty_arr);
    }
    if (tx != 0 || ty != 0) {
        sim_update_region_unit(engine, tx, ty, u->region_idx, (u8 *)dirty_arr);
    }
}

void sim_recount_units(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    EngineConfig &cfg = engine.config_mut();
    u16 i;
    i16 sx, sy, k;
    u16 mask;
    u8 in_battle, friendly_new, enemy_new;
    Unit *u;
    char msg[80];

    gfx_map_flags_and_rect(world.map_flags.data(), 0, 0, 0x93, 0x3B, 0xCFFFU);
    for (i = 0; i < world.unit_count; i++) {
        u = &world.units[i];
        sx = u->x;
        sy = u->y;
        world.map_flags[static_cast<i32>(sy) * 148 + static_cast<i32>(sx)] |= (u16)(0x1000U << kUnitDefs[u->unit_type].side);
    }

    friendly_new = 0;
    enemy_new = 0;
    in_battle = unit_battle_active(engine);

    for (i = 0; i < world.unit_count; i++) {
        i16 ux, uy;
        u = &world.units[i];
        ux = u->x;
        uy = u->y;
        sx = offscreen_tile_to_map_x(ux);
        sy = uy;
        mask = 0;
        for (k = 0; k < 4; k++) {
            mask |= (world.map_flags[static_cast<i32>(sy) * 148 + static_cast<i32>(sx + k - 2)] & 0x3000U);
        }
        if (mask == 0x3000U) {
            if (u->in_combat == 0) {
                if (cfg.suppress_msgs == 0 && kUnitDefs[u->unit_type].side == 0) {
                    (void)snprintf(msg, sizeof(msg),
                                   "Intelligence reports %s unit engaged in combat. (%d, %d)",
                                   kUnitDefs[u->unit_type].name,
                                   (int)offscreen_tile_to_map_x(ux),
                                   (int)uy);
                    engine.events().on_message(MsgTarget::ModalBanner, msg, false);
                }
                u->in_combat = 1;
                if (build_tile_in_view(engine, ux, uy)) {
                    if (kUnitDefs[u->unit_type].side == 0) {
                        friendly_new = 1;
                    } else {
                        enemy_new = 1;
                    }
                }
            }
        } else {
            if (u->in_combat != 0) {
                if (build_tile_in_view(engine, ux, uy)) {
                    if (kUnitDefs[u->unit_type].side == 0) {
                        engine.events().on_music_track(0x26);
                    } else {
                        engine.events().on_music_track(0x24);
                    }
                }
                u->in_combat = 0;
                u->cur_hp = u->max_hp;
            }
        }
    }

    if (enemy_new != 0 || friendly_new != 0) {
        if (in_battle == 0) {
            engine.events().on_audio_stop();
            engine.events().on_ambient_track(0xFFU);
            engine.events().on_music_track(0x5A);
        } else if (friendly_new != 0) {
            engine.events().on_music_track(0x23);
        } else if (enemy_new != 0) {
            engine.events().on_music_track(0x25);
        }
    }

    cfg.sub_err = 0x3D;
    if (cfg.debug_flag != 0) {
        printf("%d \r", (int)cfg.sub_err);
    }
    build_update_state(engine);
}

void sim_tick_units(GameApp &app)
{
    u8 dirty_parties[5];
    u8 moved = 0;
    u16 i, j;
    i16 ox, oy, sx, sy, side;
    u8 can_fly, is_enemy, party, step_idx, cnt;
    u8 now_in_view, was_in_view;
    Unit *u;

    orders_flush_cur_tile(app);
    memset(dirty_parties, 0, 5);
    app.config.sub_err = 0x3F;
    if (app.config.debug_flag != 0) {
        printf("%d %u %u \r", (int)app.config.sub_err, (unsigned)app.world.path_req_cnt, (unsigned)app.world.path_fail_cnt);
    }
    app.world.path_req_cnt = 0;
    app.world.path_fail_cnt = 0;

    for (i = 0; i < app.world.unit_count; i++) {
        i16 ux, uy, tx, ty;
        u = &app.world.units[i];
        ux = u->x;
        uy = u->y;
        tx = u->dest_x;
        ty = u->dest_y;

        if (offscreen_tile_to_map_x(tx) == offscreen_tile_to_map_x(ux) && ty == uy) {
            sim_update_unit_order(app.engine, (i16)i, tx, ty, dirty_parties);
            tx = u->dest_x;
            ty = u->dest_y;
        }
        if ((tx | ty) == 0) {
            continue;
        }
        if (u->in_combat != 0) {
            continue;
        }

        can_fly = unit_can_fly(u->unit_type) ? 1 : 0;
        ox = ux;
        oy = uy;
        is_enemy = kUnitDefs[u->unit_type].side;

        if (u->path_idx < u->path_len) {
            step_idx = u->path_idx;
            u->move_dir = (u8)((u->path_steps[step_idx >> 2] >> ((step_idx & 3) << 1)) & 3U);
            if (!sim_tile_blocked(app.engine, ux, uy, u->move_dir, is_enemy)) {
                ux = (i16)(ux + (i16)kDirDx[u->move_dir]);
                uy = (i16)(uy + (i16)kDirDy[u->move_dir]);
                u->x = ux;
                u->y = uy;
                u->path_idx++;
            } else {
                u->path_idx = 0;
                u->path_len = 0;
            }
        } else {
            sx = geom_sign_i16((i16)(tx - ux));
            sy = geom_sign_i16((i16)(ty - uy));
            if (sx != 0 && app.engine.rand_range(2) != 0 &&
                !sim_tile_blocked_fly(app, ox, oy, (u8)(2 - sx), is_enemy, can_fly)) {
                ux = (i16)(ux + sx);
                u->x = ux;
                u->move_dir = (u8)(2 - sx);
            } else if (sy != 0 &&
                       !sim_tile_blocked_fly(app, ox, oy, (u8)(sy + 1), is_enemy, can_fly)) {
                uy = (i16)(uy + sy);
                u->y = uy;
                u->move_dir = (u8)(sy + 1);
            } else if (sx != 0 &&
                       !sim_tile_blocked_fly(app, ox, oy, (u8)(2 - sx), is_enemy, can_fly)) {
                ux = (i16)(ux + sx);
                u->x = ux;
                u->move_dir = (u8)(2 - sx);
            } else if (path_find(app.engine, (i16)i)) {
                step_idx = u->path_idx;
                u->move_dir = (u8)((u->path_steps[step_idx >> 2] >> ((step_idx & 3) << 1)) & 3U);
                if (!sim_tile_blocked(app.engine, ox, oy, u->move_dir, is_enemy)) {
                    ux = (i16)(ux + (i16)kDirDx[u->move_dir]);
                    uy = (i16)(uy + (i16)kDirDy[u->move_dir]);
                    u->x = ux;
                    u->y = uy;
                    u->path_idx++;
                }
            } else if (!path_try_breach_wall(app.engine, (i16)i, &moved, dirty_parties)) {
                if (kUnitDefs[u->unit_type].side == 0) {
                    sim_update_unit_order(app.engine, (i16)i, u->home_x, u->home_y, dirty_parties);
                }
            }
        }

        ux = u->x;
        uy = u->y;
        tx = u->dest_x;
        ty = u->dest_y;

        moved = 1;
        if (offscreen_tile_to_map_x(tx) == offscreen_tile_to_map_x(ux) && ty == uy) {
            u->dest_x = 0;
            u->dest_y = 0;
            if ((i8)u->region_idx == -1) {
                party = 0xFF;
            } else {
                party = app.world.regions[u->region_idx]->party_idx;
            }
            if ((i8)party != -1) {
                for (j = 0; j < app.world.tile_order_count; j++) {
                    if (offscreen_tile_to_map_x(app.world.tile_orders[j].x) ==
                        offscreen_tile_to_map_x(ux) &&
                        app.world.tile_orders[j].y == uy) {
                        sim_dec_byte(&app.world.tile_orders[j].priority[party]);
                        if (app.world.tile_orders[j].y == app.world.map_seed_x &&
                            offscreen_tile_to_map_x(app.world.tile_orders[j].x) ==
                            offscreen_tile_to_map_x(app.world.map_seed_y)) {
                            dirty_parties[party] = 1;
                        }
                        break;
                    }
                }
            }
        }

        if (app.battle.view_ents_synced != 0) {
            now_in_view = ((u16)ux >= (u16)(app.world.map_seed_y - 2) &&
                           (u16)ux <= (u16)(app.world.map_seed_y + 1) &&
                           uy == app.world.map_seed_x) ? 1 : 0;
            was_in_view = ((u16)ox >= (u16)(app.world.map_seed_y - 2) &&
                           (u16)ox <= (u16)(app.world.map_seed_y + 1) &&
                           oy == app.world.map_seed_x) ? 1 : 0;
            if (was_in_view || now_in_view) {
                if (!was_in_view) {
                    unit_unmark_entities(app);
                    cnt = (u8)(((u16)u->count + 15U) / 16U);
                    side = ((u->move_dir & 1U) != 0) ? (i16)((i16)u->move_dir - 2) : 0;
                    while (cnt-- != 0) {
                        unit_add_display_entity(app.engine, (i16)i, side, 0);
                    }
                } else if (!now_in_view) {
                    cnt = (u8)(((u16)u->count + 15U) / 16U);
                    while (cnt-- != 0) {
                        ent_notify_unit_moved(app, u);
                    }
                } else {
                    cnt = (u8)sim_missing_view_ents(app, (i16)i);
                    while (cnt != 0) {
                        side = ((u->move_dir & 1U) != 0) ? (i16)((i16)u->move_dir - 2) : 0;
                        if (!unit_add_display_entity(app.engine, (i16)i, side, 0)) {
                            break;
                        }
                        cnt--;
                    }
                }
            }
        }
    }

    app.config.sub_err = 0x3C;
    if (app.config.debug_flag != 0) {
        printf("%d %u %u  \r", (int)app.config.sub_err, (unsigned)app.world.path_fail_cnt, (unsigned)app.world.path_req_cnt);
    }
    sim_recount_units(app.engine);
    app.config.sub_err = 0x3D;
    if (app.config.debug_flag != 0) {
        printf("%d %u %u  \r", (int)app.config.sub_err, (unsigned)app.world.path_fail_cnt, (unsigned)app.world.path_req_cnt);
    }
    build_update_state(app.engine);
    app.config.sub_err = 0x0C;
    if (app.config.debug_flag != 0) {
        printf("%d %u %u  \r", (int)app.config.sub_err, (unsigned)app.world.path_fail_cnt, (unsigned)app.world.path_req_cnt);
    }
    battle_offscreen_tick(app, &moved);
    app.config.sub_err = 0x1F;
    if (moved != 0) {
        render3d_refresh_2d_views(app);
        app.config.sub_err = 0x13;
    }
    orders_load_cur_tile(app);
    app.config.sub_err = 0x1D;
    for (j = 0; j < 5; j++) {
        if (dirty_parties[j] != 0) {
            view_redraw_party_slider(app, (i16)j);
        }
    }
    app.config.sub_err = 0x0D;
    if (app.config.debug_flag != 0) {
        printf("%d %u %u  \r", (int)app.config.sub_err, (unsigned)app.world.path_fail_cnt, (unsigned)app.world.path_req_cnt);
    }
    battle_offscreen_tick_events(app);
    app.config.sub_err = 0x0E;
    app.world.units_dirty = 1;
}

void orders_focus_party(GameApp &app, u8 party, i16 force)
{
    u16 val;
    i8 reg_idx;
    i8 cls;
    char buf[80];

    if ((i16)party >= 5) {
        return;
    }
    val = (u16)app.world.cur_stance.priority[party];
    if (force == 0 && app.world.focus_last_prio == val) {
        return;
    }
    app.world.focus_last_prio = val;
    msg_reset_timer(app);
    reg_idx = app.world.party_exists[party];
    if (reg_idx == -1) {
        return;
    }
    if (build_tile_region_owner(app.engine, app.world.map_seed_y, app.world.map_seed_x) < 0) {
        msg_show(app, "You cannot attract units to this location.", app.screen_fb());
        app.world.cur_stance.priority[party] = 0;
        return;
    }
    app.world.focus_max_prio = orders_get_max_priority(app, party);
    if (val > app.world.focus_max_prio) {
        val = app.world.focus_max_prio;
        app.world.cur_stance.priority[party] = (u8)val;
    }
    cls = app.world.regions[(u8)reg_idx]->char_class;
    if (cls != -1) {
        msg_show(app, 
            AssetStore::sprintf(buf,
                "Attracting %u of a possible %u %s%s to this location.",
                (unsigned)val, (unsigned)app.world.focus_max_prio,
                kClassUnitNames[(u8)cls],
                combat_plural_s((i16)val)),
            app.screen_fb());
    }
}

static u8 sim_find_nearest_unit(GameApp &app, u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0xFFFFU;
    i16 t_sx, u_sx, dx, dy;
    u16 dist, i;
    Unit *u;

    t_sx = offscreen_tile_to_map_x(tx);
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if ((char)u->region_idx == reg_idx) {
            u_sx = offscreen_tile_to_map_x(u->x);
            dx = (i16)(u_sx - t_sx);
            if (dx < 0) dx = (i16)(-dx);
            dy = (i16)(u->y - ty);
            if (dy < 0) dy = (i16)(-dy);
            dist = (u16)(dx + dy * 2);
            if (dist != 0 && dist < best_dist) {
                if ((offscreen_tile_to_map_x(u->dest_x) != t_sx ||
                     u->dest_y != ty) &&
                    ((mode == 0 && (u->order_flags & to_raw(UnitOrder::Home)) == 0) ||
                     (mode == 1 && u->dest_x == 0 &&
                      u->dest_y == 0 && (u->order_flags & to_raw(UnitOrder::Home)) == 0) ||
                     (mode == 2 && (u->order_flags & to_raw(UnitOrder::Ready)) != 0) ||
                     (mode == 3 && (u->order_flags & to_raw(UnitOrder::Rally)) != 0))) {
                    *out_idx = i;
                    best_dist = dist;
                }
            }
        }
    }
    return (best_dist == 0xFFFFU) ? 0 : 1;
}

static u8 sim_find_furthest_assigned(GameApp &app, u16 *out_idx, char reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0;
    i16 t_sx, u_sx, dx, dy;
    u16 dist, i;
    Unit *u;

    t_sx = offscreen_tile_to_map_x(tx);
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if ((char)u->region_idx == reg_idx) {
            u_sx = offscreen_tile_to_map_x(u->x);
            dx = (i16)(u_sx - t_sx);
            if (dx < 0) dx = (i16)(-dx);
            dy = (i16)(u->y - ty);
            if (dy < 0) dy = (i16)(-dy);
            dist = (u16)(dx + dy * 2);
            if (dist > best_dist &&
                offscreen_tile_to_map_x(u->dest_x) == t_sx &&
                u->dest_y == ty) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (best_dist == 0) ? 0 : 1;
}

void orders_apply_to_tile(GameApp &app, TileOrderRec *order_rec)
{
    i16 sector_x, dst_x, dst_y, k;
    i16 party;
    u16 cnt, i, uidx;
    u8 reg_idx;
    Unit *u;
    i16 rec_x;

    rec_x = order_rec->x;
    dst_x = rec_x;
    dst_y = order_rec->y;
    sector_x = offscreen_tile_to_map_x(dst_x);
    if (!sim_tile_dry_south(app.engine, dst_x, dst_y)) {
        for (k = -2; k < 2; k++) {
            if (sim_tile_dry_south(app.engine, (i16)(dst_x + k), dst_y)) {
                break;
            }
        }
        if (k < 2) {
            dst_x = (i16)(dst_x + k);
        }
    }

    for (party = 0; party < 5; party++) {
        cnt = 0;
        for (i = 0; i < app.world.unit_count; i++) {
            u = &app.world.units[i];
            reg_idx = u->region_idx;
            if (reg_idx != 0xFF &&
                (i16)app.world.regions[reg_idx]->party_idx == party &&
                offscreen_tile_to_map_x(u->dest_x) == sector_x &&
                u->dest_y == dst_y) {
                cnt++;
            }
        }
        reg_idx = (u8)app.world.party_exists[party];
        if (order_rec->priority[party] != (u8)cnt) {
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(app, &uidx, 3, (char)reg_idx, rec_x, dst_y)) {
                u = &app.world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                u->order_flags &= (u8)~to_raw(UnitOrder::Rally);
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(app, &uidx, 2, (char)reg_idx, rec_x, dst_y)) {
                u = &app.world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(app, &uidx, 1, (char)reg_idx, rec_x, dst_y)) {
                u = &app.world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(app, &uidx, 0, (char)reg_idx, rec_x, dst_y)) {
                u = &app.world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while ((i16)cnt > (i16)order_rec->priority[party] &&
                   sim_find_furthest_assigned(app, &uidx, (char)reg_idx, rec_x, dst_y)) {
                u = &app.world.units[uidx];
                u->path_len = 0;
                u->dest_x = u->home_x;
                u->dest_y = u->home_y;
                cnt--;
            }
        }
    }
}

u8 orders_get_priority_px(GameApp &app, u8 party)
{
    u16 px;

    app.world.focus_max_prio = orders_get_max_priority(app, party);
    if (app.world.focus_max_prio == 0) {
        px = 0;
    } else {
        px = (u16)(((i32)app.world.cur_stance.priority[party] * 80L) / (i32)app.world.focus_max_prio);
    }
    if (px > 0x50U) {
        px = 0x50U;
    }
    return (u8)px;
}

void orders_get_stance_pcts(GameApp &app, u8 party, u8 *build, u8 *train, u8 *recruit)
{
    i16 span;

    *build = (u8)(((28 - (i16)app.world.cur_stance.stance_y[party]) * 100) / 28);
    span = (i16)((i16)app.world.cur_stance.stance_y[party] << 1);
    if (span == 0) {
        *recruit = 0;
        *train = 0;
    } else {
        *recruit = (u8)(((100 - (i16)(*build)) *
                         ((i16)app.world.cur_stance.stance_x[party] + span / 2 - 28)) / span);
        *train = (u8)((100 - *build) - *recruit);
    }
}

void orders_calc_stance_pcts(TileOrderRec *order_rec, u8 party,
                            u8 *build, u8 *train, u8 *recruit)
{
    i16 span;
    i8 sx = order_rec->stance_x[party];
    i8 sy = order_rec->stance_y[party];

    *build = (u8)(((28 - (i16)sy) * 100) / 28);
    span = (i16)((i16)sy << 1);
    if (span == 0) {
        *recruit = 0;
        *train = 0;
    } else {
        *recruit = (u8)(((100 - (i16)(*build)) * ((i16)sx + span / 2 - 28)) / span);
        *train = (u8)((100 - *build) - *recruit);
    }
}

static u8 sim_check_exit_dir(GameEngine &engine, i16 *px, i16 y, u8 dir, u8 is_enemy)
{
    i16 x;

    if ((dir & 1U) == 0) {
        return sim_tile_blocked(engine, *px, y, dir, is_enemy);
    }
    x = *px;
    do {
        if (sim_tile_blocked(engine, *px, y, dir, is_enemy)) {
            return 1;
        }
        x = (i16)(x + (i16)kDirDx[dir]);
    } while (offscreen_tile_to_map_x(*px) == offscreen_tile_to_map_x(x));
    *px = x;
    return 0;
}

void sim_on_unit_exit_view(GameEngine &engine, void *unit, u8 dir)
{
    Unit *u = (Unit *)unit;
    u8 is_enemy = kUnitDefs[u->unit_type].side;
    u8 start_dir;
    i16 tx, ty;

    if (dir == 0xFF) {
        dir = (u8)engine.rand_range(4);
        start_dir = dir;
        do {
            tx = u->x;
            if (!sim_check_exit_dir(engine, &tx, u->y, dir, is_enemy)) {
                goto do_move;
            }
            dir = (u8)((dir + 1U) & 3U);
        } while (dir != start_dir);
        return;
    } else {
        tx = u->x;
        dir ^= 2U;
    }

do_move:
    ty = (i16)(u->y + (i16)kDirDy[dir]);
    u->y = ty;
    u->x = build_wrap_map_x(engine, (i16)(tx + (i16)kDirDx[dir]), ty);
    sim_recount_units(engine);
    engine.battle_mut().ent_map_dirty = 1;
}

void sim_tick(GameApp &app)
{
    app.world.game_unsaved = 1;
    app.world.game_day++;
    app.config.sub_err = 3;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }
    app.world.pass_time_flag = 0;
    sim_tick_units(app);
    if (app.config.hud_dirty == 0) {
        app.world.ai_tick_timer++;
        if (app.world.ai_tick_timer > 9) {
            app.world.ai_tick_timer = 0;
            app.config.sub_err = 7;
            if (app.config.debug_flag != 0) {
                printf("%d \r", (int)app.config.sub_err);
            }
            ai_strategic_tick(app.engine);
        }
        app.world.season_tick_timer++;
        if (app.world.season_tick_timer > 14) {
            app.world.season_tick_timer = 0;
            app.config.sub_err = 5;
            if (app.config.debug_flag != 0) {
                printf("%d \r", (int)app.config.sub_err);
            }
            econ_season_tick(app.engine);
            victory_check_castle_growth(app.engine);
            cmd_clear_mode(app.engine);
            season_advance(app.engine);
        }
        if (app.world.force_season_flag != 0) {
            season_advance(app.engine);
        }
        app.world.econ_tick_timer++;
        if (app.world.econ_tick_timer > 4) {
            app.world.econ_tick_timer = 0;
            app.config.sub_err = 0x20;
            if (app.config.debug_flag != 0) {
                printf("%d \r", (int)app.config.sub_err);
            }
            econ_tick(app.engine);
            app.config.sub_err = 0x3C;
            if (app.config.debug_flag != 0) {
                printf("%d \r", (int)app.config.sub_err);
            }
        }
        app.world.sim_tick_count++;
        app.world.sim_last_tick = app.plat.input.ticks();
    }
}

void sim_on_entity_stoned(GameApp &app)
{
    u16 i;
    i16 missing;
    i8 side;
    Unit *u;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (build_tile_in_view(app.engine, u->x, u->y)) {
            for (missing = sim_missing_view_ents(app, (i16)i); missing != 0; missing--) {
                if ((u->move_dir & 1U) == 0) {
                    side = 0;
                } else {
                    side = (i8)((i16)u->move_dir - 2);
                }
                if (!unit_add_display_entity(app.engine, (i16)i, side, 0)) {
                    break;
                }
            }
        }
    }
}

static void sim_sum_view_power(GameApp &app, u32 *friendly_out, u32 *enemy_out)
{
    u16 i;
    Unit *u;
    i16 power;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (build_tile_in_view(app.engine, u->x, u->y)) {
            power = (i16)((u16)u->count * (u16)u->level * (u16)u->level);
            if (kUnitDefs[u->unit_type].side == 0) {
                *friendly_out += (u32)(i32)power;
            } else {
                *enemy_out += (u32)(i32)power;
            }
        }
    }
}

static void sim_sum_ent_hp(GameApp &app, u32 *friendly_out, u32 *enemy_out)
{
    i16 i;
    DisplayEntity *ent;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        ent = &app.battle.entities[i];
        if ((ent->status_flags & to_raw(EntStatus::Incapacitated)) == 0) {
            if (ent->side == 0) {
                *friendly_out += (u32)ent->cur_hp;
            } else {
                *enemy_out += (u32)ent->cur_hp;
            }
        }
    }
}

static void sim_draw_sun_dial(GameApp &app)
{
    u16 idx;

    app.hud.bottom_bar_mode = 1;
    if (app.world.season_day < 15U) {
        idx = app.world.season_day;
    } else {
        idx = (u16)(app.world.season_day - 15U);
    }
    if (idx > 14U) {
        idx = 14U;
    }
    sprite_blit_rle(app, app.assets.hourglass_frames[(idx * 12U) / 15U], 0xC510U, app.screen_fb());
    render2d_step_sun_anim(app);
}

void sim_refresh_bottom_bar(GameApp &app)
{
    RectBuf bar_rect  = { 0x00DF, 0x009F, 0x00E2, 0x00C4, app.screen_fb() };
    RectBuf full_rect = { 0x00D0, 0x009D, 0x00E2, 0x00C4, app.screen_fb() };
    u8 hide_cur;
    u32 friendly, enemy;
    u16 h1, h2;

    if (app.config.suppress_msgs != 0) {
        return;
    }
    hide_cur = (app.cursor.busy == 0) ? 1 : 0;

    if (!hud_can_toggle_view(app.engine)) {
        if (hide_cur) app.cursor.hide(&full_rect);
        sim_draw_sun_dial(app);
        if (hide_cur) app.cursor.show(&full_rect);
        return;
    }

    sim_sum_view_power(app, &friendly, &enemy);
    if (friendly == 0 || enemy == 0) {
        if (hide_cur) app.cursor.hide(&full_rect);
        sim_draw_sun_dial(app);
        if (hide_cur) app.cursor.show(&full_rect);
        return;
    }

    if (app.hud.bottom_bar_mode != 0) {
        if (hide_cur) app.cursor.hide(&full_rect);
        sprite_blit_rle(app, app.assets.powerbar_bg, 0xC510U, app.screen_fb());
        sprite_blit_rle(app, app.assets.bottom_bar_sprite, 0xC51DU, app.screen_fb());
        if (hide_cur) app.cursor.show(&full_rect);
    }

    if (hide_cur) app.cursor.hide(&bar_rect);
    app.hud.bottom_bar_mode = 0;

    if (friendly == 0 && enemy != 0) {
        h1 = 0;
    } else if (friendly != 0 && enemy == 0) {
        h1 = 0x26;
    } else {
        h1 = (u16)((friendly * 36UL) / (friendly + enemy) + 1UL);
    }

    if (app.battle.view_ents_synced != 0) {
        sim_sum_ent_hp(app, &friendly, &enemy);
        if (friendly != 0 || enemy != 0) {
            if (friendly == 0 && enemy != 0) {
                h2 = 0;
            } else if (friendly != 0 && enemy == 0) {
                h2 = 0x26;
            } else {
                h2 = (u16)((friendly * 36UL) / (friendly + enemy) + 1UL);
            }
            h1 = (u16)((h1 + h2) >> 1);
        }
    }

    if ((i16)(0xC4 - h1) >= 0x9F) {
        gfx_fill_rect(0xDF, 0x9F, 0xE2, (i16)(0xC4 - h1), 0x24, app.screen_fb());
    }
    if (h1 != 0) {
        gfx_fill_rect(0xDF, (i16)(0xC5 - h1), 0xE2, 0xC4, 7, app.screen_fb());
    }

    if (hide_cur) app.cursor.show(&bar_rect);
}

} // namespace stronghold
