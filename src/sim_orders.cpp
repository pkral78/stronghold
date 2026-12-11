/*
 * sim_orders.c: Tile passability, unit orders, simulation tick & status bar.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

#define MAP_FLAGS_AT(x, y) (engine_ctx().world.map_flags[(i32)(y) * 148 + (i32)(x)])
#define MAP_ELEV_AT(x, y)  (engine_ctx().world.map_elev[(i32)(y) * 148 + (i32)(x)])
#define MAP_OBJ_AT(x, y)   (engine_ctx().world.map_objs[(i32)(x) * 60 + (i32)(y)])

static bool unit_can_fly(u8 uid)
{
    return (kUnitDefs[uid].flags2 & UDEF2_FLYING) != 0;
}

static u8 sim_find_nearest_unit(u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty);
static u8 sim_find_furthest_assigned(u16 *out_idx, char reg_idx, i16 tx, i16 ty);
static u8 sim_check_exit_dir(i16 *px, i16 y, u8 dir, u8 is_enemy);
static void sim_sum_view_power(u32 *friendly_out, u32 *enemy_out);
static void sim_sum_ent_hp(u32 *friendly_out, u32 *enemy_out);
static void sim_draw_sun_dial(void);

/* Returns 1 if tile (x, y) and (x, y+1) are in bounds and both dry (water bits == 0). */
u8 sim_tile_has_water(i16 x, i16 y)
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
u8 sim_tile_dry_south(i16 x, i16 y)
{
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0;
    }
    if ((MAP_FLAGS_AT(x, y + 1) & 3U) != 0) {
        return 0;
    }
    return 1;
}

/* Returns 1 if the 4 corner elevations of tile (x, y) differ by < 60. */
u8 sim_tile_slope_ok(i16 x, i16 y)
{
    i16 elev[4];
    i16 mn, mx, i;

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        return 0;
    }
    elev[0] = (i16)MAP_ELEV_AT(x, y);
    elev[1] = (i16)MAP_ELEV_AT(x + 1, y);
    elev[2] = (i16)MAP_ELEV_AT(x, y + 1);
    elev[3] = (i16)MAP_ELEV_AT(x + 1, y + 1);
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

u8 sim_tile_passable(i16 x, i16 y)
{
    u8 bldg_id;

    if (!sim_tile_dry_south(x, y)) {
        return 0;
    }
    if (!sim_tile_slope_ok(x, y)) {
        return 0;
    }
    bldg_id = engine_ctx().world.tile_defs[MAP_OBJ_AT(x, y)].bldg_id;
    if ((kBldgDefs[bldg_id].wall_flags & 3U) == 3U) {
        return 0;
    }
    return 1;
}

u8 sim_tile_blocked(i16 x, i16 y, u8 dir, u8 is_enemy)
{
    u8 wall;

    if (x + (i16)kDirDx[dir] < 2 || y + (i16)kDirDy[dir] < 0 ||
        x + (i16)kDirDx[dir] > 0x91 || y + (i16)kDirDy[dir] > 0x39) {
        return 1;
    }
    wall = (u8)((MAP_FLAGS_AT(x, y) >> (dir + 4)) & 1U);
    if (!wall || is_enemy != 0) {
        return wall;
    }
    return (u8)(((MAP_FLAGS_AT(x, y) >> (dir + 8)) & 1U) ^ 1U);
}

u8 sim_tile_blocked_fly(i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly)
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

u16 orders_get_max_priority(u8 party)
{
    u16 i;
    i16 count = 0;
    Unit *u;

    if (engine_ctx().world.party_exists[party] == -1) {
        return 0;
    }
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if ((i8)u->region_idx == engine_ctx().world.party_exists[party] &&
            ((u16)u->x < (u16)(engine_ctx().world.map_seed_y - 2) ||
             (u16)u->x > (u16)(engine_ctx().world.map_seed_y + 1) ||
             u->y != engine_ctx().world.map_seed_x) &&
            (u->order_flags & UNIT_ORDER_HOME) == 0) {
            count++;
        }
    }
    if (count > 0x50) {
        count = 0x50;
    }
    return (u16)count;
}

i16 orders_px_to_priority(i16 px, u8 party)
{
    i16 res;

    engine_ctx().world.focus_max_prio = orders_get_max_priority(party);
    res = (i16)(((i32)px * (i32)(engine_ctx().world.focus_max_prio + 1U)) / 81L);
    return res;
}

void orders_clear_all(void)
{
    engine_ctx().world.tile_order_count = 0;
}

TileOrderRec *orders_find_for_tile(i16 x, i16 y)
{
    u16 i;

    for (i = 0; i < engine_ctx().world.tile_order_count; i++) {
        if (engine_ctx().world.tile_orders[i].x == x &&
            engine_ctx().world.tile_orders[i].y == y) {
            return &engine_ctx().world.tile_orders[i];
        }
    }
    return &engine_ctx().world.default_stance;
}

/* Loads the current sector's tile-order record into engine_ctx().world.cur_stance. */
void orders_load_cur_tile(void)
{
    u16 i;

    for (i = 0; i < engine_ctx().world.tile_order_count; i++) {
        if (engine_ctx().world.tile_orders[i].x == engine_ctx().world.map_seed_y &&
            engine_ctx().world.tile_orders[i].y == engine_ctx().world.map_seed_x) {
            engine_ctx().world.cur_stance = engine_ctx().world.tile_orders[i];
            engine_ctx().world.tile_order_cur_idx = i;
            return;
        }
    }
    engine_ctx().world.default_stance.x = engine_ctx().world.map_seed_y;
    engine_ctx().world.default_stance.y = engine_ctx().world.map_seed_x;
    engine_ctx().world.cur_stance = engine_ctx().world.default_stance;
    engine_ctx().world.tile_order_cur_idx = engine_ctx().world.tile_order_count;
}

/* Flushes display-entity HP to units, saves current tile orders, and dispatches units. */
void orders_flush_cur_tile(void)
{
    i16 i;
    DisplayEntity *ent;
    Unit *u;

    if (engine_ctx().battle.view_ents_synced != 0) {
        if (!unit_battle_active()) {
            for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
                ent = &engine_ctx().battle.entities[i];
                u = ent->unit;
                u->cur_hp = u->max_hp;
            }
        } else {
            for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
                ent = &engine_ctx().battle.entities[i];
                u = ent->unit;
                u->cur_hp = ent->cur_hp;
            }
        }
    }

    if (engine_ctx().world.tile_order_cur_idx < engine_ctx().world.tile_order_count) {
        if (engine_ctx().world.tile_order_cur_idx + 1U < engine_ctx().world.tile_order_count) {
            memmove(&engine_ctx().world.tile_orders[engine_ctx().world.tile_order_cur_idx],
                    &engine_ctx().world.tile_orders[engine_ctx().world.tile_order_cur_idx + 1U],
                    (size_t)(engine_ctx().world.tile_order_count - engine_ctx().world.tile_order_cur_idx - 1U) * sizeof(TileOrderRec));
        }
        engine_ctx().world.tile_order_count--;
        if (memcmp(&engine_ctx().world.default_stance, &engine_ctx().world.cur_stance, sizeof(TileOrderRec)) == 0) {
            orders_apply_to_tile(&engine_ctx().world.cur_stance);
            return;
        }
    } else {
        if (memcmp(&engine_ctx().world.default_stance, &engine_ctx().world.cur_stance, sizeof(TileOrderRec)) == 0) {
            orders_apply_to_tile(&engine_ctx().world.cur_stance);
            return;
        }
        if (engine_ctx().world.tile_order_count >= 300U) {
            memmove(&engine_ctx().world.tile_orders[0], &engine_ctx().world.tile_orders[1], 299U * sizeof(TileOrderRec));
            engine_ctx().world.tile_order_count = 299U;
        }
    }

    engine_ctx().world.tile_orders[engine_ctx().world.tile_order_count] = engine_ctx().world.cur_stance;
    engine_ctx().world.tile_order_count++;
    orders_apply_to_tile(&engine_ctx().world.tile_orders[engine_ctx().world.tile_order_count - 1U]);
}

u32 sim_elapsed_ticks(u32 start_tick)
{
    u32 now = plat_ticks();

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

i16 sim_missing_view_ents(i16 unit_idx)
{
    u8 i;
    u8 active = 0;
    u16 needed;
    DisplayEntity *ent;
    Unit *u;

    for (i = 0; i < engine_ctx().battle.entity_count; i++) {
        ent = &engine_ctx().battle.entities[i];
        if (ent->unit_idx == unit_idx &&
            ent->flee_state != 2 &&
            (ent->status_flags & ENT_STATUS_INCAPACITATED) == 0) {
            active++;
        }
    }
    u = &engine_ctx().world.units[(u16)unit_idx];
    needed = (u16)(((u16)u->count + 15U) / 16U);
    if (needed < (u16)active) {
        return 0;
    }
    return (i16)(needed - (u16)active);
}

void sim_update_region_unit(i16 x, i16 y, u8 reg_idx, u8 *dirty_arr)
{
    i16 sector_x;
    u8 party;
    u16 i, j, cnt;
    Unit *u;

    if ((i8)reg_idx == -1) {
        return;
    }
    sector_x = offscreen_tile_to_map_x(x);
    for (party = 0; party < 5; party++) {
        if (engine_ctx().world.party_exists[party] == (i8)reg_idx) {
            for (i = 0; i < engine_ctx().world.tile_order_count; i++) {
                if (offscreen_tile_to_map_x(engine_ctx().world.tile_orders[i].x) == sector_x &&
                    engine_ctx().world.tile_orders[i].y == y) {
                    break;
                }
            }
            if (i >= engine_ctx().world.tile_order_count) {
                return;
            }
            cnt = 0;
            for (j = 0; j < engine_ctx().world.unit_count; j++) {
                u = &engine_ctx().world.units[j];
                if (offscreen_tile_to_map_x(u->dest_x) == sector_x &&
                    u->dest_y == y &&
                    u->region_idx == reg_idx) {
                    cnt++;
                }
            }
            if (engine_ctx().world.tile_orders[i].priority[party] != (u8)cnt) {
                engine_ctx().world.tile_orders[i].priority[party] = (u8)cnt;
                if (offscreen_tile_to_map_x(engine_ctx().world.map_seed_y) == sector_x &&
                    engine_ctx().world.map_seed_x == y) {
                    if (dirty_arr == NULL) {
                        view_redraw_party_slider(party);
                    } else {
                        dirty_arr[party] = 1;
                    }
                }
            }
        }
    }
}

void sim_update_unit_order(i16 unit_idx, i16 tx, i16 ty, void *dirty_arr)
{
    Unit *u = &engine_ctx().world.units[(u16)unit_idx];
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
        sim_update_region_unit(old_x, old_y, u->region_idx, (u8 *)dirty_arr);
    }
    if (tx != 0 || ty != 0) {
        sim_update_region_unit(tx, ty, u->region_idx, (u8 *)dirty_arr);
    }
}

void sim_recount_units(void)
{
    u16 i;
    i16 sx, sy, k;
    u16 mask;
    u8 in_battle, friendly_new, enemy_new;
    Unit *u;
    char msg[80];

    gfx_map_flags_and_rect(engine_ctx().world.map_flags.data(), 0, 0, 0x93, 0x3B, 0xCFFFU);
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        sx = u->x;
        sy = u->y;
        MAP_FLAGS_AT(sx, sy) |= (u16)(0x1000U << kUnitDefs[u->unit_type].side);
    }

    friendly_new = 0;
    enemy_new = 0;
    in_battle = unit_battle_active();

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        i16 ux, uy;
        u = &engine_ctx().world.units[i];
        ux = u->x;
        uy = u->y;
        sx = offscreen_tile_to_map_x(ux);
        sy = uy;
        mask = 0;
        for (k = 0; k < 4; k++) {
            mask |= (MAP_FLAGS_AT(sx + k - 2, sy) & 0x3000U);
        }
        if (mask == 0x3000U) {
            if (u->in_combat == 0) {
                if (g_suppress_msgs == 0 && kUnitDefs[u->unit_type].side == 0) {
                    msg_show_modal(
                        res_sprintf(msg,
                            "Intelligence reports %s unit engaged in combat. (%d, %d)",
                            kUnitDefs[u->unit_type].name,
                            (int)offscreen_tile_to_map_x(ux),
                            (int)uy),
                        g_screen_fb);
                }
                u->in_combat = 1;
                if (build_tile_in_view(ux, uy)) {
                    if (kUnitDefs[u->unit_type].side == 0) {
                        friendly_new = 1;
                    } else {
                        enemy_new = 1;
                    }
                }
            }
        } else {
            if (u->in_combat != 0) {
                if (build_tile_in_view(ux, uy)) {
                    if (kUnitDefs[u->unit_type].side == 0) {
                        audio_play_music(0x26, 0);
                    } else {
                        audio_play_music(0x24, 0);
                    }
                }
                u->in_combat = 0;
                u->cur_hp = u->max_hp;
            }
        }
    }

    if (enemy_new != 0 || friendly_new != 0) {
        if (in_battle == 0) {
            audio_stop_all();
            engine_ctx().audio.set_dig_loop_track(-1);
            audio_play_music(0x5A, 0);
        } else if (friendly_new != 0) {
            audio_play_music(0x23, 0);
        } else if (enemy_new != 0) {
            audio_play_music(0x25, 0);
        }
    }

    g_sub_err = 0x3D;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }
    build_update_state();
}

void sim_tick_units(void)
{
    u8 dirty_parties[5];
    u8 moved = 0;
    u16 i, j;
    i16 ox, oy, sx, sy, side;
    u8 can_fly, is_enemy, party, step_idx, cnt;
    u8 now_in_view, was_in_view;
    Unit *u;

    orders_flush_cur_tile();
    memset(dirty_parties, 0, 5);
    g_sub_err = 0x3F;
    if (g_debug_flag != 0) {
        printf("%d %u %u \r", (int)g_sub_err, (unsigned)engine_ctx().world.path_req_cnt, (unsigned)engine_ctx().world.path_fail_cnt);
    }
    engine_ctx().world.path_req_cnt = 0;
    engine_ctx().world.path_fail_cnt = 0;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        i16 ux, uy, tx, ty;
        u = &engine_ctx().world.units[i];
        ux = u->x;
        uy = u->y;
        tx = u->dest_x;
        ty = u->dest_y;

        if (offscreen_tile_to_map_x(tx) == offscreen_tile_to_map_x(ux) && ty == uy) {
            sim_update_unit_order((i16)i, tx, ty, dirty_parties);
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
            if (!sim_tile_blocked(ux, uy, u->move_dir, is_enemy)) {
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
            if (sx != 0 && res_rand_range(2) != 0 &&
                !sim_tile_blocked_fly(ox, oy, (u8)(2 - sx), is_enemy, can_fly)) {
                ux = (i16)(ux + sx);
                u->x = ux;
                u->move_dir = (u8)(2 - sx);
            } else if (sy != 0 &&
                       !sim_tile_blocked_fly(ox, oy, (u8)(sy + 1), is_enemy, can_fly)) {
                uy = (i16)(uy + sy);
                u->y = uy;
                u->move_dir = (u8)(sy + 1);
            } else if (sx != 0 &&
                       !sim_tile_blocked_fly(ox, oy, (u8)(2 - sx), is_enemy, can_fly)) {
                ux = (i16)(ux + sx);
                u->x = ux;
                u->move_dir = (u8)(2 - sx);
            } else if (path_find((i16)i)) {
                step_idx = u->path_idx;
                u->move_dir = (u8)((u->path_steps[step_idx >> 2] >> ((step_idx & 3) << 1)) & 3U);
                if (!sim_tile_blocked(ox, oy, u->move_dir, is_enemy)) {
                    ux = (i16)(ux + (i16)kDirDx[u->move_dir]);
                    uy = (i16)(uy + (i16)kDirDy[u->move_dir]);
                    u->x = ux;
                    u->y = uy;
                    u->path_idx++;
                }
            } else if (!path_try_breach_wall((i16)i, &moved, dirty_parties)) {
                if (kUnitDefs[u->unit_type].side == 0) {
                    sim_update_unit_order((i16)i, u->home_x, u->home_y, dirty_parties);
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
                party = engine_ctx().world.regions[u->region_idx]->party_idx;
            }
            if ((i8)party != -1) {
                for (j = 0; j < engine_ctx().world.tile_order_count; j++) {
                    if (offscreen_tile_to_map_x(engine_ctx().world.tile_orders[j].x) ==
                        offscreen_tile_to_map_x(ux) &&
                        engine_ctx().world.tile_orders[j].y == uy) {
                        sim_dec_byte(&engine_ctx().world.tile_orders[j].priority[party]);
                        if (engine_ctx().world.tile_orders[j].y == engine_ctx().world.map_seed_x &&
                            offscreen_tile_to_map_x(engine_ctx().world.tile_orders[j].x) ==
                            offscreen_tile_to_map_x(engine_ctx().world.map_seed_y)) {
                            dirty_parties[party] = 1;
                        }
                        break;
                    }
                }
            }
        }

        if (engine_ctx().battle.view_ents_synced != 0) {
            now_in_view = ((u16)ux >= (u16)(engine_ctx().world.map_seed_y - 2) &&
                           (u16)ux <= (u16)(engine_ctx().world.map_seed_y + 1) &&
                           uy == engine_ctx().world.map_seed_x) ? 1 : 0;
            was_in_view = ((u16)ox >= (u16)(engine_ctx().world.map_seed_y - 2) &&
                           (u16)ox <= (u16)(engine_ctx().world.map_seed_y + 1) &&
                           oy == engine_ctx().world.map_seed_x) ? 1 : 0;
            if (was_in_view || now_in_view) {
                if (!was_in_view) {
                    unit_unmark_entities();
                    cnt = (u8)(((u16)u->count + 15U) / 16U);
                    side = ((u->move_dir & 1U) != 0) ? (i16)((i16)u->move_dir - 2) : 0;
                    while (cnt-- != 0) {
                        unit_add_display_entity((i16)i, side, 0);
                    }
                } else if (!now_in_view) {
                    cnt = (u8)(((u16)u->count + 15U) / 16U);
                    while (cnt-- != 0) {
                        ent_notify_unit_moved(u);
                    }
                } else {
                    cnt = (u8)sim_missing_view_ents((i16)i);
                    while (cnt != 0) {
                        side = ((u->move_dir & 1U) != 0) ? (i16)((i16)u->move_dir - 2) : 0;
                        if (!unit_add_display_entity((i16)i, side, 0)) {
                            break;
                        }
                        cnt--;
                    }
                }
            }
        }
    }

    g_sub_err = 0x3C;
    if (g_debug_flag != 0) {
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)engine_ctx().world.path_fail_cnt, (unsigned)engine_ctx().world.path_req_cnt);
    }
    sim_recount_units();
    g_sub_err = 0x3D;
    if (g_debug_flag != 0) {
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)engine_ctx().world.path_fail_cnt, (unsigned)engine_ctx().world.path_req_cnt);
    }
    build_update_state();
    g_sub_err = 0x0C;
    if (g_debug_flag != 0) {
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)engine_ctx().world.path_fail_cnt, (unsigned)engine_ctx().world.path_req_cnt);
    }
    battle_offscreen_tick(&moved);
    g_sub_err = 0x1F;
    if (moved != 0) {
        render3d_refresh_2d_views();
        g_sub_err = 0x13;
    }
    orders_load_cur_tile();
    g_sub_err = 0x1D;
    for (j = 0; j < 5; j++) {
        if (dirty_parties[j] != 0) {
            view_redraw_party_slider((i16)j);
        }
    }
    g_sub_err = 0x0D;
    if (g_debug_flag != 0) {
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)engine_ctx().world.path_fail_cnt, (unsigned)engine_ctx().world.path_req_cnt);
    }
    battle_offscreen_tick_events();
    g_sub_err = 0x0E;
    engine_ctx().world.units_dirty = 1;
}

void orders_focus_party(u8 party, i16 force)
{
    u16 val;
    i8 reg_idx;
    i8 cls;
    char buf[80];

    if ((i16)party >= 5) {
        return;
    }
    val = (u16)engine_ctx().world.cur_stance.priority[party];
    if (force == 0 && engine_ctx().world.focus_last_prio == val) {
        return;
    }
    engine_ctx().world.focus_last_prio = val;
    msg_reset_timer();
    reg_idx = engine_ctx().world.party_exists[party];
    if (reg_idx == -1) {
        return;
    }
    if (build_tile_region_owner(engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x) < 0) {
        msg_show("You cannot attract units to this location.", g_screen_fb);
        engine_ctx().world.cur_stance.priority[party] = 0;
        return;
    }
    engine_ctx().world.focus_max_prio = orders_get_max_priority(party);
    if (val > engine_ctx().world.focus_max_prio) {
        val = engine_ctx().world.focus_max_prio;
        engine_ctx().world.cur_stance.priority[party] = (u8)val;
    }
    cls = engine_ctx().world.regions[(u8)reg_idx]->char_class;
    if (cls != -1) {
        msg_show(
            res_sprintf(buf,
                "Attracting %u of a possible %u %s%s to this location.",
                (unsigned)val, (unsigned)engine_ctx().world.focus_max_prio,
                kClassUnitNames[(u8)cls],
                combat_plural_s((i16)val)),
            g_screen_fb);
    }
}

static u8 sim_find_nearest_unit(u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0xFFFFU;
    i16 t_sx, u_sx, dx, dy;
    u16 dist, i;
    Unit *u;

    t_sx = offscreen_tile_to_map_x(tx);
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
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
                    ((mode == 0 && (u->order_flags & UNIT_ORDER_HOME) == 0) ||
                     (mode == 1 && u->dest_x == 0 &&
                      u->dest_y == 0 && (u->order_flags & UNIT_ORDER_HOME) == 0) ||
                     (mode == 2 && (u->order_flags & UNIT_ORDER_READY) != 0) ||
                     (mode == 3 && (u->order_flags & UNIT_ORDER_RALLY) != 0))) {
                    *out_idx = i;
                    best_dist = dist;
                }
            }
        }
    }
    return (best_dist == 0xFFFFU) ? 0 : 1;
}

static u8 sim_find_furthest_assigned(u16 *out_idx, char reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0;
    i16 t_sx, u_sx, dx, dy;
    u16 dist, i;
    Unit *u;

    t_sx = offscreen_tile_to_map_x(tx);
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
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

void orders_apply_to_tile(TileOrderRec *order_rec)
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
    if (!sim_tile_dry_south(dst_x, dst_y)) {
        for (k = -2; k < 2; k++) {
            if (sim_tile_dry_south((i16)(dst_x + k), dst_y)) {
                break;
            }
        }
        if (k < 2) {
            dst_x = (i16)(dst_x + k);
        }
    }

    for (party = 0; party < 5; party++) {
        cnt = 0;
        for (i = 0; i < engine_ctx().world.unit_count; i++) {
            u = &engine_ctx().world.units[i];
            reg_idx = u->region_idx;
            if (reg_idx != 0xFF &&
                (i16)engine_ctx().world.regions[reg_idx]->party_idx == party &&
                offscreen_tile_to_map_x(u->dest_x) == sector_x &&
                u->dest_y == dst_y) {
                cnt++;
            }
        }
        reg_idx = (u8)engine_ctx().world.party_exists[party];
        if (order_rec->priority[party] != (u8)cnt) {
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(&uidx, 3, (char)reg_idx, rec_x, dst_y)) {
                u = &engine_ctx().world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                u->order_flags &= (u8)~UNIT_ORDER_RALLY;
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(&uidx, 2, (char)reg_idx, rec_x, dst_y)) {
                u = &engine_ctx().world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(&uidx, 1, (char)reg_idx, rec_x, dst_y)) {
                u = &engine_ctx().world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec->priority[party] &&
                   sim_find_nearest_unit(&uidx, 0, (char)reg_idx, rec_x, dst_y)) {
                u = &engine_ctx().world.units[uidx];
                u->path_len = 0;
                u->dest_x = dst_x;
                u->dest_y = dst_y;
                cnt++;
            }
            while ((i16)cnt > (i16)order_rec->priority[party] &&
                   sim_find_furthest_assigned(&uidx, (char)reg_idx, rec_x, dst_y)) {
                u = &engine_ctx().world.units[uidx];
                u->path_len = 0;
                u->dest_x = u->home_x;
                u->dest_y = u->home_y;
                cnt--;
            }
        }
    }
}

u8 orders_get_priority_px(u8 party)
{
    u16 px;

    engine_ctx().world.focus_max_prio = orders_get_max_priority(party);
    if (engine_ctx().world.focus_max_prio == 0) {
        px = 0;
    } else {
        px = (u16)(((i32)engine_ctx().world.cur_stance.priority[party] * 80L) / (i32)engine_ctx().world.focus_max_prio);
    }
    if (px > 0x50U) {
        px = 0x50U;
    }
    return (u8)px;
}

void orders_get_stance_pcts(u8 party, u8 *build, u8 *train, u8 *recruit)
{
    i16 span;

    *build = (u8)(((28 - (i16)engine_ctx().world.cur_stance.stance_y[party]) * 100) / 28);
    span = (i16)((i16)engine_ctx().world.cur_stance.stance_y[party] << 1);
    if (span == 0) {
        *recruit = 0;
        *train = 0;
    } else {
        *recruit = (u8)(((100 - (i16)(*build)) *
                         ((i16)engine_ctx().world.cur_stance.stance_x[party] + span / 2 - 28)) / span);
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

static u8 sim_check_exit_dir(i16 *px, i16 y, u8 dir, u8 is_enemy)
{
    i16 x;

    if ((dir & 1U) == 0) {
        return sim_tile_blocked(*px, y, dir, is_enemy);
    }
    x = *px;
    do {
        if (sim_tile_blocked(*px, y, dir, is_enemy)) {
            return 1;
        }
        x = (i16)(x + (i16)kDirDx[dir]);
    } while (offscreen_tile_to_map_x(*px) == offscreen_tile_to_map_x(x));
    *px = x;
    return 0;
}

void sim_on_unit_exit_view(void *unit, u8 dir)
{
    Unit *u = (Unit *)unit;
    u8 is_enemy = kUnitDefs[u->unit_type].side;
    u8 start_dir;
    i16 tx, ty;

    if (dir == 0xFF) {
        dir = (u8)res_rand_range(4);
        start_dir = dir;
        do {
            tx = u->x;
            if (!sim_check_exit_dir(&tx, u->y, dir, is_enemy)) {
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
    u->x = build_wrap_map_x((i16)(tx + (i16)kDirDx[dir]), ty);
    sim_recount_units();
    engine_ctx().battle.ent_map_dirty = 1;
}

void sim_tick(void)
{
    engine_ctx().world.game_unsaved = 1;
    engine_ctx().world.game_day++;
    g_sub_err = 3;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }
    engine_ctx().world.pass_time_flag = 0;
    sim_tick_units();
    if (g_hud_dirty == 0) {
        engine_ctx().world.ai_tick_timer++;
        if (engine_ctx().world.ai_tick_timer > 9) {
            engine_ctx().world.ai_tick_timer = 0;
            g_sub_err = 7;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
            ai_strategic_tick();
        }
        engine_ctx().world.season_tick_timer++;
        if (engine_ctx().world.season_tick_timer > 14) {
            engine_ctx().world.season_tick_timer = 0;
            g_sub_err = 5;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
            econ_season_tick();
            victory_check_castle_growth();
            cmd_clear_mode();
            season_advance();
        }
        if (engine_ctx().world.force_season_flag != 0) {
            season_advance();
        }
        engine_ctx().world.econ_tick_timer++;
        if (engine_ctx().world.econ_tick_timer > 4) {
            engine_ctx().world.econ_tick_timer = 0;
            g_sub_err = 0x20;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
            econ_tick();
            g_sub_err = 0x3C;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
        }
        engine_ctx().world.sim_tick_count++;
        engine_ctx().world.sim_last_tick = plat_ticks();
    }
}

void sim_on_entity_stoned(void)
{
    u16 i;
    i16 missing;
    i8 side;
    Unit *u;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if (build_tile_in_view(u->x, u->y)) {
            for (missing = sim_missing_view_ents((i16)i); missing != 0; missing--) {
                if ((u->move_dir & 1U) == 0) {
                    side = 0;
                } else {
                    side = (i8)((i16)u->move_dir - 2);
                }
                if (!unit_add_display_entity((i16)i, side, 0)) {
                    break;
                }
            }
        }
    }
}

static void sim_sum_view_power(u32 *friendly_out, u32 *enemy_out)
{
    u16 i;
    Unit *u;
    i16 power;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if (build_tile_in_view(u->x, u->y)) {
            power = (i16)((u16)u->count * (u16)u->level * (u16)u->level);
            if (kUnitDefs[u->unit_type].side == 0) {
                *friendly_out += (u32)(i32)power;
            } else {
                *enemy_out += (u32)(i32)power;
            }
        }
    }
}

static void sim_sum_ent_hp(u32 *friendly_out, u32 *enemy_out)
{
    i16 i;
    DisplayEntity *ent;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
        ent = &engine_ctx().battle.entities[i];
        if ((ent->status_flags & ENT_STATUS_INCAPACITATED) == 0) {
            if (ent->side == 0) {
                *friendly_out += (u32)ent->cur_hp;
            } else {
                *enemy_out += (u32)ent->cur_hp;
            }
        }
    }
}

static void sim_draw_sun_dial(void)
{
    u16 idx;

    g_bottom_bar_mode = 1;
    if (engine_ctx().world.season_day < 15U) {
        idx = engine_ctx().world.season_day;
    } else {
        idx = (u16)(engine_ctx().world.season_day - 15U);
    }
    if (idx > 14U) {
        idx = 14U;
    }
    sprite_blit_rle(engine_ctx().assets.hourglass_frames[(idx * 12U) / 15U], 0xC510U, g_screen_fb);
    render2d_step_sun_anim();
}

void sim_refresh_bottom_bar(void)
{
    RectBuf bar_rect  = { 0x00DF, 0x009F, 0x00E2, 0x00C4, g_screen_fb };
    RectBuf full_rect = { 0x00D0, 0x009D, 0x00E2, 0x00C4, g_screen_fb };
    u8 hide_cur;
    u32 friendly, enemy;
    u16 h1, h2;

    if (g_suppress_msgs != 0) {
        return;
    }
    hide_cur = (engine_ctx().cursor.busy == 0) ? 1 : 0;

    if (!hud_can_toggle_view()) {
        if (hide_cur) cursor_hide(&full_rect);
        sim_draw_sun_dial();
        if (hide_cur) cursor_show(&full_rect);
        return;
    }

    sim_sum_view_power(&friendly, &enemy);
    if (friendly == 0 || enemy == 0) {
        if (hide_cur) cursor_hide(&full_rect);
        sim_draw_sun_dial();
        if (hide_cur) cursor_show(&full_rect);
        return;
    }

    if (g_bottom_bar_mode != 0) {
        if (hide_cur) cursor_hide(&full_rect);
        sprite_blit_rle(engine_ctx().assets.powerbar_bg, 0xC510U, g_screen_fb);
        sprite_blit_rle(engine_ctx().assets.bottom_bar_sprite, 0xC51DU, g_screen_fb);
        if (hide_cur) cursor_show(&full_rect);
    }

    if (hide_cur) cursor_hide(&bar_rect);
    g_bottom_bar_mode = 0;

    if (friendly == 0 && enemy != 0) {
        h1 = 0;
    } else if (friendly != 0 && enemy == 0) {
        h1 = 0x26;
    } else {
        h1 = (u16)((friendly * 36UL) / (friendly + enemy) + 1UL);
    }

    if (engine_ctx().battle.view_ents_synced != 0) {
        sim_sum_ent_hp(&friendly, &enemy);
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
        gfx_fill_rect(0xDF, 0x9F, 0xE2, (i16)(0xC4 - h1), 0x24, g_screen_fb);
    }
    if (h1 != 0) {
        gfx_fill_rect(0xDF, (i16)(0xC5 - h1), 0xE2, 0xC4, 7, g_screen_fb);
    }

    if (hide_cur) cursor_show(&bar_rect);
}

} // namespace stronghold
