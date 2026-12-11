/*
 * OVR_14: Tile passability, unit orders, sim tick & status bar
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

#define UNIT_PTR(i) ((u8 *)g_units + (u32)(i) * 0x37U)
#define REG_PTR(r)  ((u8 *)g_temp_allocs[(r)])

#define MAP_FLAGS_AT(x, y) (g_map_flags[(i32)(y) * 148 + (i32)(x)])
#define MAP_ELEV_AT(x, y)  (g_map_elev[(i32)(y) * 148 + (i32)(x)])
#define MAP_OBJ_AT(x, y)   (g_map_objs[(i32)(x) * 60 + (i32)(y)])

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static void write_i16_le(u8 *p, i16 v)
{
    p[0] = (u8)((u16)v & 0xFFU);
    p[1] = (u8)((u16)v >> 8);
}

static bool unit_can_fly(u8 uid)
{
    return (read_u16_le(g_unit_defs[uid].extra + 0x12) & 0x4000U) != 0;
}

static u8 ovr14_find_nearest_unit(u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty);
static u8 ovr14_find_furthest_assigned(u16 *out_idx, char reg_idx, i16 tx, i16 ty);
static u8 ovr14_check_exit_dir(i16 *px, i16 y, u8 dir, u8 is_enemy);
static void ovr14_sum_view_power(u32 *friendly_out, u32 *enemy_out);
static void ovr14_sum_ent_hp(u32 *friendly_out, u32 *enemy_out);
static void ovr14_draw_sun_dial(void);

/* Returns 1 if tile (x, y) and (x, y+1) are in bounds and both dry (water bits == 0). */
u8 ovr14_tile_has_water(i16 x, i16 y)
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
u8 ovr14_tile_dry_south(i16 x, i16 y)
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
u8 ovr14_tile_slope_ok(i16 x, i16 y)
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

u8 ovr14_tile_passable(i16 x, i16 y)
{
    u8 bldg_id;

    if (!ovr14_tile_dry_south(x, y)) {
        return 0;
    }
    if (!ovr14_tile_slope_ok(x, y)) {
        return 0;
    }
    bldg_id = g_tile_defs[(u32)MAP_OBJ_AT(x, y) * 9U];
    if ((g_bldg_defs[bldg_id].props[2] & 3U) == 3U) {
        return 0;
    }
    return 1;
}

u8 ovr14_tile_blocked(i16 x, i16 y, u8 dir, u8 is_enemy)
{
    u8 wall;

    if (x + (i16)g_dir_dx[dir] < 2 || y + (i16)g_dir_dy[dir] < 0 ||
        x + (i16)g_dir_dx[dir] > 0x91 || y + (i16)g_dir_dy[dir] > 0x39) {
        return 1;
    }
    wall = (u8)((MAP_FLAGS_AT(x, y) >> (dir + 4)) & 1U);
    if (!wall || is_enemy != 0) {
        return wall;
    }
    return (u8)(((MAP_FLAGS_AT(x, y) >> (dir + 8)) & 1U) ^ 1U);
}

u8 ovr14_tile_blocked_fly(i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly)
{
    u8 wall;

    if (x + (i16)g_dir_dx[dir] < 2 || y + (i16)g_dir_dy[dir] < 0 ||
        x + (i16)g_dir_dx[dir] > 0x91 || y + (i16)g_dir_dy[dir] > 0x39) {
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

u16 ovr14_get_max_priority(u8 party)
{
    u16 i;
    i16 count = 0;
    u8 *u;

    if (g_party_exists[party] == -1) {
        return 0;
    }
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((i8)u[0x1A] == g_party_exists[party] &&
            ((u16)read_i16_le(u + 0) < (u16)(g_map_seed_y - 2) ||
             (u16)read_i16_le(u + 0) > (u16)(g_map_seed_y + 1) ||
             read_i16_le(u + 2) != g_map_seed_x) &&
            (u[0x33] & 2U) == 0) {
            count++;
        }
    }
    if (count > 0x50) {
        count = 0x50;
    }
    return (u16)count;
}

i16 ovr14_px_to_priority(i16 px, u8 party)
{
    i16 res;

    g_focus_max_prio = ovr14_get_max_priority(party);
    res = (i16)(((i32)px * (i32)(g_focus_max_prio + 1U)) / 81L);
    return res;
}

void ovr14_init_regions(void)
{
    g_seg11_count = 0;
}

u8 *ovr14_find_tile_orders(i16 x, i16 y)
{
    u16 i;

    for (i = 0; i < g_seg11_count; i++) {
        if (read_i16_le(&g_seg11_items[i][0]) == x &&
            read_i16_le(&g_seg11_items[i][2]) == y) {
            return g_seg11_items[i];
        }
    }
    return g_default_stance;
}

/* Loads the current sector's tile-order record into g_cur_stance. */
void ovr14_draw_party_names(void)
{
    u16 i;

    for (i = 0; i < g_seg11_count; i++) {
        if (read_i16_le(&g_seg11_items[i][0]) == g_map_seed_y &&
            read_i16_le(&g_seg11_items[i][2]) == g_map_seed_x) {
            memcpy(&g_cur_stance, g_seg11_items[i], 19);
            g_seg11_cur_idx = i;
            return;
        }
    }
    write_i16_le(&g_default_stance[0], g_map_seed_y);
    write_i16_le(&g_default_stance[2], g_map_seed_x);
    memcpy(&g_cur_stance, g_default_stance, 19);
    g_seg11_cur_idx = g_seg11_count;
}

/* Flushes display-entity HP to units, saves current tile orders, and dispatches units. */
void ovr14_main_menu(void)
{
    i16 i;
    DisplayEntity *ent;
    u8 *u;

    if (g_world_flag_9096 != 0) {
        if (!ovr15_battle_active()) {
            for (i = 0; i < (i16)g_entity_count; i++) {
                ent = &g_entities[i];
                u = ent->unit;
                u[0x31] = u[0x32];
            }
        } else {
            for (i = 0; i < (i16)g_entity_count; i++) {
                ent = &g_entities[i];
                u = ent->unit;
                u[0x31] = ent->cur_hp;
            }
        }
    }

    if (g_seg11_cur_idx < g_seg11_count) {
        if (g_seg11_cur_idx + 1U < g_seg11_count) {
            memmove(g_seg11_items[g_seg11_cur_idx],
                    g_seg11_items[g_seg11_cur_idx + 1U],
                    (size_t)(g_seg11_count - g_seg11_cur_idx - 1U) * 19U);
        }
        g_seg11_count--;
        if (memcmp(g_default_stance, &g_cur_stance, 19) == 0) {
            ovr14_apply_tile_orders((u8 *)&g_cur_stance);
            return;
        }
    } else {
        if (memcmp(g_default_stance, &g_cur_stance, 19) == 0) {
            ovr14_apply_tile_orders((u8 *)&g_cur_stance);
            return;
        }
        if (g_seg11_count >= 300U) {
            memmove(g_seg11_items[0], g_seg11_items[1], 299U * 19U);
            g_seg11_count = 299U;
        }
    }

    memcpy(g_seg11_items[g_seg11_count], &g_cur_stance, 19);
    g_seg11_count++;
    ovr14_apply_tile_orders(g_seg11_items[g_seg11_count - 1U]);
}

u32 ovr14_elapsed_ticks(u32 start_tick)
{
    u32 now = plat_ticks();

    if (start_tick > now) {
        return (now + 0x1800B0UL) - start_tick;
    }
    return now - start_tick;
}

void ovr14_dec_byte(u8 *p)
{
    if (*p != 0) {
        (*p)--;
    }
}

i16 ovr14_missing_view_ents(i16 unit_idx)
{
    u8 i;
    u8 active = 0;
    u16 needed;
    DisplayEntity *ent;
    u8 *u;

    for (i = 0; i < g_entity_count; i++) {
        ent = &g_entities[i];
        if (ent->unit_idx == unit_idx &&
            ent->flee_state != 2 &&
            (ent->status_flags & 0x0AE4U) == 0) {
            active++;
        }
    }
    u = UNIT_PTR(unit_idx);
    needed = (u16)(((u16)u[0x0E] + 15U) / 16U);
    if (needed < (u16)active) {
        return 0;
    }
    return (i16)(needed - (u16)active);
}

void ovr14_update_region_unit(i16 x, i16 y, u8 reg_idx, u8 *dirty_arr)
{
    i16 sector_x;
    u8 party;
    u16 i, j, cnt;
    u8 *u;

    if ((i8)reg_idx == -1) {
        return;
    }
    sector_x = ovr24_tile_to_map_x(x);
    for (party = 0; party < 5; party++) {
        if (g_party_exists[party] == (i8)reg_idx) {
            for (i = 0; i < g_seg11_count; i++) {
                if (ovr24_tile_to_map_x(read_i16_le(&g_seg11_items[i][0])) == sector_x &&
                    read_i16_le(&g_seg11_items[i][2]) == y) {
                    break;
                }
            }
            if (i >= g_seg11_count) {
                return;
            }
            cnt = 0;
            for (j = 0; j < g_unit_count; j++) {
                u = UNIT_PTR(j);
                if (ovr24_tile_to_map_x(read_i16_le(u + 8)) == sector_x &&
                    read_i16_le(u + 10) == y &&
                    u[0x1A] == reg_idx) {
                    cnt++;
                }
            }
            if (g_seg11_items[i][party + 0x0E] != (u8)cnt) {
                g_seg11_items[i][party + 0x0E] = (u8)cnt;
                if (ovr24_tile_to_map_x(g_map_seed_y) == sector_x &&
                    g_map_seed_x == y) {
                    if (dirty_arr == NULL) {
                        ovr41_redraw_party_slider(party);
                    } else {
                        dirty_arr[party] = 1;
                    }
                }
            }
        }
    }
}

void ovr14_update_unit_order(i16 unit_idx, i16 tx, i16 ty, void *dirty_arr)
{
    u8 *u = UNIT_PTR(unit_idx);
    i16 old_x, old_y;

    u[0x2F] = 0;
    u[0x30] = 0;
    old_x = read_i16_le(u + 8);
    old_y = read_i16_le(u + 10);
    if (read_i16_le(u + 0) == tx && read_i16_le(u + 2) == ty) {
        tx = 0;
        ty = 0;
    }
    write_i16_le(u + 8, tx);
    write_i16_le(u + 10, ty);
    if (old_x != 0 || old_y != 0) {
        ovr14_update_region_unit(old_x, old_y, u[0x1A], (u8 *)dirty_arr);
    }
    if (tx != 0 || ty != 0) {
        ovr14_update_region_unit(tx, ty, u[0x1A], (u8 *)dirty_arr);
    }
}

void ovr14_recount_units(void)
{
    u16 i;
    i16 sx, sy, k;
    u16 mask;
    u8 in_battle, friendly_new, enemy_new;
    u8 *u;
    char msg[80];

    ovr00_fn_0a67(g_map_flags, 0, 0, 0x93, 0x3B, 0xCFFFU);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        sx = read_i16_le(u + 0);
        sy = read_i16_le(u + 2);
        MAP_FLAGS_AT(sx, sy) |= (u16)(0x1000U << g_unit_defs[u[0x0D]].stats[0]);
    }

    friendly_new = 0;
    enemy_new = 0;
    in_battle = ovr15_battle_active();

    for (i = 0; i < g_unit_count; i++) {
        i16 ux, uy;
        u = UNIT_PTR(i);
        ux = read_i16_le(u + 0);
        uy = read_i16_le(u + 2);
        sx = ovr24_tile_to_map_x(ux);
        sy = uy;
        mask = 0;
        for (k = 0; k < 4; k++) {
            mask |= (MAP_FLAGS_AT(sx + k - 2, sy) & 0x3000U);
        }
        if (mask == 0x3000U) {
            if (u[0x18] == 0) {
                if (g_suppress_msgs == 0 && g_unit_defs[u[0x0D]].stats[0] == 0) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg,
                            "Intelligence reports %s unit engaged in combat. (%d, %d)",
                            g_unit_defs[u[0x0D]].name,
                            (int)ovr24_tile_to_map_x(ux),
                            (int)uy),
                        g_screen_fb);
                }
                u[0x18] = 1;
                if (ovr23_tile_in_view(ux, uy)) {
                    if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                        friendly_new = 1;
                    } else {
                        enemy_new = 1;
                    }
                }
            }
        } else {
            if (u[0x18] != 0) {
                if (ovr23_tile_in_view(ux, uy)) {
                    if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                        ovr11_play_music(0x26, 0);
                    } else {
                        ovr11_play_music(0x24, 0);
                    }
                }
                u[0x18] = 0;
                u[0x31] = u[0x32];
            }
        }
    }

    if (enemy_new != 0 || friendly_new != 0) {
        if (in_battle == 0) {
            ovr11_stop_all();
            g_dig_loop_track = -1;
            ovr11_play_music(0x5A, 0);
        } else if (friendly_new != 0) {
            ovr11_play_music(0x23, 0);
        } else if (enemy_new != 0) {
            ovr11_play_music(0x25, 0);
        }
    }

    g_sub_err = 0x3D;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }
    ovr23_update_build_state();
}

void ovr14_tick_units(void)
{
    u8 dirty_parties[5];
    u8 moved = 0;
    u16 i, j;
    i16 ox, oy, sx, sy, side;
    u8 can_fly, is_enemy, party, step_idx, cnt;
    u8 now_in_view, was_in_view;
    u8 *u;

    ovr14_main_menu();
    memset(dirty_parties, 0, 5);
    g_sub_err = 0x3F;
    if (g_debug_flag != 0) {
        printf("%d %u %u \r", (int)g_sub_err, (unsigned)g_path_req_cnt, (unsigned)g_path_fail_cnt);
    }
    g_path_req_cnt = 0;
    g_path_fail_cnt = 0;

    for (i = 0; i < g_unit_count; i++) {
        i16 ux, uy, tx, ty;
        u = UNIT_PTR(i);
        ux = read_i16_le(u + 0);
        uy = read_i16_le(u + 2);
        tx = read_i16_le(u + 8);
        ty = read_i16_le(u + 10);

        if (ovr24_tile_to_map_x(tx) == ovr24_tile_to_map_x(ux) && ty == uy) {
            ovr14_update_unit_order((i16)i, tx, ty, dirty_parties);
            tx = read_i16_le(u + 8);
            ty = read_i16_le(u + 10);
        }
        if ((tx | ty) == 0) {
            continue;
        }
        if (u[0x18] != 0) {
            continue;
        }

        can_fly = unit_can_fly(u[0x0D]) ? 1 : 0;
        ox = ux;
        oy = uy;
        is_enemy = g_unit_defs[u[0x0D]].stats[0];

        if (u[0x2F] < u[0x30]) {
            step_idx = u[0x2F];
            u[0x0C] = (u8)((u[0x1B + (step_idx >> 2)] >> ((step_idx & 3) << 1)) & 3U);
            if (!ovr14_tile_blocked(ux, uy, u[0x0C], is_enemy)) {
                ux = (i16)(ux + (i16)g_dir_dx[u[0x0C]]);
                uy = (i16)(uy + (i16)g_dir_dy[u[0x0C]]);
                write_i16_le(u + 0, ux);
                write_i16_le(u + 2, uy);
                u[0x2F]++;
            } else {
                u[0x2F] = 0;
                u[0x30] = 0;
            }
        } else {
            sx = ovr07_sign((i16)(tx - ux));
            sy = ovr07_sign((i16)(ty - uy));
            if (sx != 0 && ovr17_rand_range(2) != 0 &&
                !ovr14_tile_blocked_fly(ox, oy, (u8)(2 - sx), is_enemy, can_fly)) {
                ux = (i16)(ux + sx);
                write_i16_le(u + 0, ux);
                u[0x0C] = (u8)(2 - sx);
            } else if (sy != 0 &&
                       !ovr14_tile_blocked_fly(ox, oy, (u8)(sy + 1), is_enemy, can_fly)) {
                uy = (i16)(uy + sy);
                write_i16_le(u + 2, uy);
                u[0x0C] = (u8)(sy + 1);
            } else if (sx != 0 &&
                       !ovr14_tile_blocked_fly(ox, oy, (u8)(2 - sx), is_enemy, can_fly)) {
                ux = (i16)(ux + sx);
                write_i16_le(u + 0, ux);
                u[0x0C] = (u8)(2 - sx);
            } else if (ovr26_find_path((i16)i)) {
                step_idx = u[0x2F];
                u[0x0C] = (u8)((u[0x1B + (step_idx >> 2)] >> ((step_idx & 3) << 1)) & 3U);
                if (!ovr14_tile_blocked(ox, oy, u[0x0C], is_enemy)) {
                    ux = (i16)(ux + (i16)g_dir_dx[u[0x0C]]);
                    uy = (i16)(uy + (i16)g_dir_dy[u[0x0C]]);
                    write_i16_le(u + 0, ux);
                    write_i16_le(u + 2, uy);
                    u[0x2F]++;
                }
            } else if (!ovr26_try_breach_wall((i16)i, &moved, dirty_parties)) {
                if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                    ovr14_update_unit_order((i16)i, read_i16_le(u + 4), read_i16_le(u + 6), dirty_parties);
                }
            }
        }

        ux = read_i16_le(u + 0);
        uy = read_i16_le(u + 2);
        tx = read_i16_le(u + 8);
        ty = read_i16_le(u + 10);

        moved = 1;
        if (ovr24_tile_to_map_x(tx) == ovr24_tile_to_map_x(ux) && ty == uy) {
            write_i16_le(u + 8, 0);
            write_i16_le(u + 10, 0);
            if ((i8)u[0x1A] == -1) {
                party = 0xFF;
            } else {
                party = REG_PTR(u[0x1A])[0x89];
            }
            if ((i8)party != -1) {
                for (j = 0; j < g_seg11_count; j++) {
                    if (ovr24_tile_to_map_x(read_i16_le(&g_seg11_items[j][0])) ==
                        ovr24_tile_to_map_x(ux) &&
                        read_i16_le(&g_seg11_items[j][2]) == uy) {
                        ovr14_dec_byte(&g_seg11_items[j][party + 0x0E]);
                        if (read_i16_le(&g_seg11_items[j][2]) == g_map_seed_x &&
                            ovr24_tile_to_map_x(read_i16_le(&g_seg11_items[j][0])) ==
                            ovr24_tile_to_map_x(g_map_seed_y)) {
                            dirty_parties[party] = 1;
                        }
                        break;
                    }
                }
            }
        }

        if (g_world_flag_9096 != 0) {
            now_in_view = ((u16)ux >= (u16)(g_map_seed_y - 2) &&
                           (u16)ux <= (u16)(g_map_seed_y + 1) &&
                           uy == g_map_seed_x) ? 1 : 0;
            was_in_view = ((u16)ox >= (u16)(g_map_seed_y - 2) &&
                           (u16)ox <= (u16)(g_map_seed_y + 1) &&
                           oy == g_map_seed_x) ? 1 : 0;
            if (was_in_view || now_in_view) {
                if (!was_in_view) {
                    ovr15_unmark_entities();
                    cnt = (u8)(((u16)u[0x0E] + 15U) / 16U);
                    side = ((u[0x0C] & 1U) != 0) ? (i16)((i16)u[0x0C] - 2) : 0;
                    while (cnt-- != 0) {
                        ovr15_add_display_entity((i16)i, side, 0);
                    }
                } else if (!now_in_view) {
                    cnt = (u8)(((u16)u[0x0E] + 15U) / 16U);
                    while (cnt-- != 0) {
                        ovr12_notify_unit_moved(u);
                    }
                } else {
                    cnt = (u8)ovr14_missing_view_ents((i16)i);
                    while (cnt != 0) {
                        side = ((u[0x0C] & 1U) != 0) ? (i16)((i16)u[0x0C] - 2) : 0;
                        if (!ovr15_add_display_entity((i16)i, side, 0)) {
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
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)g_path_fail_cnt, (unsigned)g_path_req_cnt);
    }
    ovr14_recount_units();
    g_sub_err = 0x3D;
    if (g_debug_flag != 0) {
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)g_path_fail_cnt, (unsigned)g_path_req_cnt);
    }
    ovr23_update_build_state();
    g_sub_err = 0x0C;
    if (g_debug_flag != 0) {
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)g_path_fail_cnt, (unsigned)g_path_req_cnt);
    }
    ovr24_tick_battles(&moved);
    g_sub_err = 0x1F;
    if (moved != 0) {
        ovr10_refresh_2d_views();
        g_sub_err = 0x13;
    }
    ovr14_draw_party_names();
    g_sub_err = 0x1D;
    for (j = 0; j < 5; j++) {
        if (dirty_parties[j] != 0) {
            ovr41_redraw_party_slider((i16)j);
        }
    }
    g_sub_err = 0x0D;
    if (g_debug_flag != 0) {
        printf("%d %u %u  \r", (int)g_sub_err, (unsigned)g_path_fail_cnt, (unsigned)g_path_req_cnt);
    }
    ovr24_tick_events();
    g_sub_err = 0x0E;
    g_units_dirty = 1;
}

void ovr14_focus_party(u8 party, i16 force)
{
    u16 val;
    i8 reg_idx;
    i8 cls;
    char buf[80];

    if ((i16)party >= 5) {
        return;
    }
    val = (u16)g_party_priority[party];
    if (force == 0 && g_focus_last_prio == val) {
        return;
    }
    g_focus_last_prio = val;
    ovr02_reset_msg_timer();
    reg_idx = g_party_exists[party];
    if (reg_idx == -1) {
        return;
    }
    if (ovr23_tile_region_owner(g_map_seed_y, g_map_seed_x) < 0) {
        ovr02_show_msg("You cannot attract units to this location.", g_screen_fb);
        g_party_priority[party] = 0;
        return;
    }
    g_focus_max_prio = ovr14_get_max_priority(party);
    if (val > g_focus_max_prio) {
        val = g_focus_max_prio;
        g_party_priority[party] = (u8)val;
    }
    cls = (i8)REG_PTR((u8)reg_idx)[0x2F];
    if (cls != -1) {
        ovr02_show_msg(
            ovr17_vsprintf_ret(buf,
                "Attracting %u of a possible %u %s%s to this location.",
                (unsigned)val, (unsigned)g_focus_max_prio,
                g_class_unit_names[(u8)cls],
                ovr41_plural_s((i16)val)),
            g_screen_fb);
    }
}

static u8 ovr14_find_nearest_unit(u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0xFFFFU;
    i16 t_sx, u_sx, dx, dy;
    u16 dist, i;
    u8 *u;

    t_sx = ovr24_tile_to_map_x(tx);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((char)u[0x1A] == reg_idx) {
            u_sx = ovr24_tile_to_map_x(read_i16_le(u + 0));
            dx = (i16)(u_sx - t_sx);
            if (dx < 0) dx = (i16)(-dx);
            dy = (i16)(read_i16_le(u + 2) - ty);
            if (dy < 0) dy = (i16)(-dy);
            dist = (u16)(dx + dy * 2);
            if (dist != 0 && dist < best_dist) {
                if ((ovr24_tile_to_map_x(read_i16_le(u + 8)) != t_sx ||
                     read_i16_le(u + 10) != ty) &&
                    ((mode == 0 && (u[0x33] & 2U) == 0) ||
                     (mode == 1 && read_i16_le(u + 8) == 0 &&
                      read_i16_le(u + 10) == 0 && (u[0x33] & 2U) == 0) ||
                     (mode == 2 && (u[0x33] & 1U) != 0) ||
                     (mode == 3 && (u[0x33] & 4U) != 0))) {
                    *out_idx = i;
                    best_dist = dist;
                }
            }
        }
    }
    return (best_dist == 0xFFFFU) ? 0 : 1;
}

static u8 ovr14_find_furthest_assigned(u16 *out_idx, char reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0;
    i16 t_sx, u_sx, dx, dy;
    u16 dist, i;
    u8 *u;

    t_sx = ovr24_tile_to_map_x(tx);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((char)u[0x1A] == reg_idx) {
            u_sx = ovr24_tile_to_map_x(read_i16_le(u + 0));
            dx = (i16)(u_sx - t_sx);
            if (dx < 0) dx = (i16)(-dx);
            dy = (i16)(read_i16_le(u + 2) - ty);
            if (dy < 0) dy = (i16)(-dy);
            dist = (u16)(dx + dy * 2);
            if (dist > best_dist &&
                ovr24_tile_to_map_x(read_i16_le(u + 8)) == t_sx &&
                read_i16_le(u + 10) == ty) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (best_dist == 0) ? 0 : 1;
}

void ovr14_apply_tile_orders(u8 *order_rec)
{
    i16 sector_x, dst_x, dst_y, k;
    i16 party;
    u16 cnt, i, uidx;
    u8 reg_idx;
    u8 *u;
    i16 rec_x;

    rec_x = read_i16_le(order_rec + 0);
    dst_x = rec_x;
    dst_y = read_i16_le(order_rec + 2);
    sector_x = ovr24_tile_to_map_x(dst_x);
    if (!ovr14_tile_dry_south(dst_x, dst_y)) {
        for (k = -2; k < 2; k++) {
            if (ovr14_tile_dry_south((i16)(dst_x + k), dst_y)) {
                break;
            }
        }
        if (k < 2) {
            dst_x = (i16)(dst_x + k);
        }
    }

    for (party = 0; party < 5; party++) {
        cnt = 0;
        for (i = 0; i < g_unit_count; i++) {
            u = UNIT_PTR(i);
            reg_idx = u[0x1A];
            if (reg_idx != 0xFF &&
                (i16)REG_PTR(reg_idx)[0x89] == party &&
                ovr24_tile_to_map_x(read_i16_le(u + 8)) == sector_x &&
                read_i16_le(u + 10) == dst_y) {
                cnt++;
            }
        }
        reg_idx = (u8)g_party_exists[party];
        if (order_rec[party + 0x0E] != (u8)cnt) {
            while ((i16)cnt < (i16)order_rec[party + 0x0E] &&
                   ovr14_find_nearest_unit(&uidx, 3, (char)reg_idx, rec_x, dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                write_i16_le(u + 8, dst_x);
                write_i16_le(u + 10, dst_y);
                u[0x33] &= 0xFBU;
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec[party + 0x0E] &&
                   ovr14_find_nearest_unit(&uidx, 2, (char)reg_idx, rec_x, dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                write_i16_le(u + 8, dst_x);
                write_i16_le(u + 10, dst_y);
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec[party + 0x0E] &&
                   ovr14_find_nearest_unit(&uidx, 1, (char)reg_idx, rec_x, dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                write_i16_le(u + 8, dst_x);
                write_i16_le(u + 10, dst_y);
                cnt++;
            }
            while ((i16)cnt < (i16)order_rec[party + 0x0E] &&
                   ovr14_find_nearest_unit(&uidx, 0, (char)reg_idx, rec_x, dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                write_i16_le(u + 8, dst_x);
                write_i16_le(u + 10, dst_y);
                cnt++;
            }
            while ((i16)cnt > (i16)order_rec[party + 0x0E] &&
                   ovr14_find_furthest_assigned(&uidx, (char)reg_idx, rec_x, dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                write_i16_le(u + 8, read_i16_le(u + 4));
                write_i16_le(u + 10, read_i16_le(u + 6));
                cnt--;
            }
        }
    }
}

u8 ovr14_get_priority_px(u8 party)
{
    u16 px;

    g_focus_max_prio = ovr14_get_max_priority(party);
    if (g_focus_max_prio == 0) {
        px = 0;
    } else {
        px = (u16)(((i32)g_party_priority[party] * 80L) / (i32)g_focus_max_prio);
    }
    if (px > 0x50U) {
        px = 0x50U;
    }
    return (u8)px;
}

void ovr14_get_stance_pcts(u8 party, u8 *build, u8 *train, u8 *recruit)
{
    i16 span;

    *build = (u8)(((28 - (i16)g_party_stance_y[party]) * 100) / 28);
    span = (i16)((i16)g_party_stance_y[party] << 1);
    if (span == 0) {
        *recruit = 0;
        *train = 0;
    } else {
        *recruit = (u8)(((100 - (i16)(*build)) *
                         ((i16)g_party_stance_x[party] + span / 2 - 28)) / span);
        *train = (u8)((100 - *build) - *recruit);
    }
}

void ovr14_calc_stance_pcts(u8 *order_rec, u8 party,
                            u8 *build, u8 *train, u8 *recruit)
{
    i16 span;
    i8 sx = (i8)order_rec[party + 4];
    i8 sy = (i8)order_rec[party + 9];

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

static u8 ovr14_check_exit_dir(i16 *px, i16 y, u8 dir, u8 is_enemy)
{
    i16 x;

    if ((dir & 1U) == 0) {
        return ovr14_tile_blocked(*px, y, dir, is_enemy);
    }
    x = *px;
    do {
        if (ovr14_tile_blocked(*px, y, dir, is_enemy)) {
            return 1;
        }
        x = (i16)(x + (i16)g_dir_dx[dir]);
    } while (ovr24_tile_to_map_x(*px) == ovr24_tile_to_map_x(x));
    *px = x;
    return 0;
}

void ovr14_on_unit_exit_view(void *unit, u8 dir)
{
    u8 *u = (u8 *)unit;
    u8 is_enemy = g_unit_defs[u[0x0D]].stats[0];
    u8 start_dir;
    i16 tx, ty;

    if (dir == 0xFF) {
        dir = (u8)ovr17_rand_range(4);
        start_dir = dir;
        do {
            tx = read_i16_le(u + 0);
            if (!ovr14_check_exit_dir(&tx, read_i16_le(u + 2), dir, is_enemy)) {
                goto do_move;
            }
            dir = (u8)((dir + 1U) & 3U);
        } while (dir != start_dir);
        return;
    } else {
        tx = read_i16_le(u + 0);
        dir ^= 2U;
    }

do_move:
    ty = (i16)(read_i16_le(u + 2) + (i16)g_dir_dy[dir]);
    write_i16_le(u + 2, ty);
    write_i16_le(u + 0, ovr23_wrap_map_x((i16)(tx + (i16)g_dir_dx[dir]), ty));
    ovr14_recount_units();
    g_ent_map_dirty = 1;
}

void ovr14_sim_tick(void)
{
    g_world_flag_909b = 1;
    g_world_state_9067++;
    g_sub_err = 3;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }
    g_pass_time_flag = 0;
    ovr14_tick_units();
    if (g_hud_dirty == 0) {
        g_world_state_906f++;
        if (g_world_state_906f > 9) {
            g_world_state_906f = 0;
            g_sub_err = 7;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
            ovr25_ai_strategic_tick();
        }
        g_world_state_906e++;
        if (g_world_state_906e > 14) {
            g_world_state_906e = 0;
            g_sub_err = 5;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
            ovr22_season_tick();
            ovr37_check_castle_growth();
            ovr34_clear_command_mode();
            ovr37_advance_season();
        }
        if (g_force_season_flag != 0) {
            ovr37_advance_season();
        }
        g_world_state_906d++;
        if (g_world_state_906d > 4) {
            g_world_state_906d = 0;
            g_sub_err = 0x20;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
            ovr22_economy_tick();
            g_sub_err = 0x3C;
            if (g_debug_flag != 0) {
                printf("%d \r", (int)g_sub_err);
            }
        }
        g_world_state_9069++;
        g_sim_last_tick = plat_ticks();
    }
}

void ovr14_on_entity_stoned(void)
{
    u16 i;
    i16 missing;
    i8 side;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (ovr23_tile_in_view(read_i16_le(u + 0), read_i16_le(u + 2))) {
            for (missing = ovr14_missing_view_ents((i16)i); missing != 0; missing--) {
                if ((u[0x0C] & 1U) == 0) {
                    side = 0;
                } else {
                    side = (i8)((i16)u[0x0C] - 2);
                }
                if (!ovr15_add_display_entity((i16)i, side, 0)) {
                    break;
                }
            }
        }
    }
}

static void ovr14_sum_view_power(u32 *friendly_out, u32 *enemy_out)
{
    u16 i;
    u8 *u;
    i16 power;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (ovr23_tile_in_view(read_i16_le(u + 0), read_i16_le(u + 2))) {
            power = (i16)((u16)u[0x0E] * (u16)u[0x0F] * (u16)u[0x0F]);
            if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                *friendly_out += (u32)(i32)power;
            } else {
                *enemy_out += (u32)(i32)power;
            }
        }
    }
}

static void ovr14_sum_ent_hp(u32 *friendly_out, u32 *enemy_out)
{
    i16 i;
    DisplayEntity *ent;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < (i16)g_entity_count; i++) {
        ent = &g_entities[i];
        if ((ent->status_flags & 0x0AE4U) == 0) {
            if (ent->side == 0) {
                *friendly_out += (u32)ent->cur_hp;
            } else {
                *enemy_out += (u32)ent->cur_hp;
            }
        }
    }
}

static void ovr14_draw_sun_dial(void)
{
    u16 idx;

    g_bar_state_9016 = 1;
    if (g_world_state_92c8 < 15U) {
        idx = g_world_state_92c8;
    } else {
        idx = (u16)(g_world_state_92c8 - 15U);
    }
    if (idx > 14U) {
        idx = 14U;
    }
    ovr06_blit_rle(g_ui_sprites_9033[(idx * 12U) / 15U], 0xC510U, g_screen_fb);
    ovr13_step_sun_anim();
}

void ovr14_refresh_bottom_bar(void)
{
    RectBuf bar_rect  = { 0x00DF, 0x009F, 0x00E2, 0x00C4, g_screen_fb };
    RectBuf full_rect = { 0x00D0, 0x009D, 0x00E2, 0x00C4, g_screen_fb };
    u8 hide_cur;
    u32 friendly, enemy;
    u16 h1, h2;

    if (g_suppress_msgs != 0) {
        return;
    }
    hide_cur = (g_cursor_busy == 0) ? 1 : 0;

    if (!ovr01_can_toggle_view()) {
        if (hide_cur) ovr08_hide_cursor(&full_rect);
        ovr14_draw_sun_dial();
        if (hide_cur) ovr08_show_cursor(&full_rect);
        return;
    }

    ovr14_sum_view_power(&friendly, &enemy);
    if (friendly == 0 || enemy == 0) {
        if (hide_cur) ovr08_hide_cursor(&full_rect);
        ovr14_draw_sun_dial();
        if (hide_cur) ovr08_show_cursor(&full_rect);
        return;
    }

    if (g_bar_state_9016 != 0) {
        if (hide_cur) ovr08_hide_cursor(&full_rect);
        ovr06_blit_rle(g_res_9017, 0xC510U, g_screen_fb);
        ovr06_blit_rle(g_bottom_bar_sprite, 0xC51DU, g_screen_fb);
        if (hide_cur) ovr08_show_cursor(&full_rect);
    }

    if (hide_cur) ovr08_hide_cursor(&bar_rect);
    g_bar_state_9016 = 0;

    if (friendly == 0 && enemy != 0) {
        h1 = 0;
    } else if (friendly != 0 && enemy == 0) {
        h1 = 0x26;
    } else {
        h1 = (u16)((friendly * 36UL) / (friendly + enemy) + 1UL);
    }

    if (g_world_flag_9096 != 0) {
        ovr14_sum_ent_hp(&friendly, &enemy);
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
        ovr00_fill_rect(0xDF, 0x9F, 0xE2, (i16)(0xC4 - h1), 0x24, g_screen_fb);
    }
    if (h1 != 0) {
        ovr00_fill_rect(0xDF, (i16)(0xC5 - h1), 0xE2, 0xC4, 7, g_screen_fb);
    }

    if (hide_cur) ovr08_show_cursor(&bar_rect);
}
