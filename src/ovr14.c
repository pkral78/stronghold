/*
 * OVR_14: Tile passability, unit orders, sim tick & status bar
 * Original overlay: OVR_14 (11,419 bytes, 35 functions, 0 CS switches)
 */
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define UNIT_PTR(i) ((byte far *)g_units + (word)(i) * 0x37U)
#define ENT_PTR(i)  ((byte far *)&g_entities[i])
#define REG_PTR(r)  ((byte far *)g_temp_allocs[r])

#define MAP_FLAGS_AT(x, y) (g_map_flags[(y) * 148 + (x)])
#define MAP_ELEV_AT(x, y)  (g_map_elev[(y) * 148 + (x)])
#define MAP_OBJ_AT(x, y)   (g_map_objs[(x) * 60 + (y)])
#define UNIT_FLY(uid)      ((*(word far *)(g_unit_defs[uid].extra + 0x12) & 0x4000U) != 0)

static byte far ovr14_find_nearest_unit(word far *out_idx, int mode, char reg_idx, int tx, int ty);
static byte far ovr14_find_furthest_assigned(word far *out_idx, char reg_idx, int tx, int ty);
static byte far ovr14_find_furthest_unit(word far *out_idx, char reg_idx, int tx, int ty);
static byte far ovr14_check_exit_dir(int far *px, int y, byte dir, byte is_enemy);
static void far ovr14_sum_view_power(dword far *friendly_out, dword far *enemy_out);
static void far ovr14_sum_ent_hp(dword far *friendly_out, dword far *enemy_out);
static void far ovr14_draw_sun_dial(void);

/*
 * ovr14_tile_has_water @ 3e8d:0000 (thunk 13)
 * Returns 1 if tile (x, y) and (x, y+1) are in bounds and both dry (water bits == 0).
 */
byte far ovr14_tile_has_water(int x, int y)
{
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3b) {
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

/*
 * ovr14_tile_dry_south @ 3e8d:007e (thunk 14)
 * Returns 1 if (x, y) is in bounds and (x, y+1) has water bits == 0.
 */
byte far ovr14_tile_dry_south(int x, int y)
{
    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3b) {
        return 0;
    }
    if ((MAP_FLAGS_AT(x, y + 1) & 3U) != 0) {
        return 0;
    }
    return 1;
}

/*
 * ovr14_tile_slope_ok @ 3e8d:00d8 (thunk 22)
 * Returns 1 if the 4 corner elevations of tile (x, y) differ by < 60.
 */
byte far ovr14_tile_slope_ok(int x, int y)
{
    int elev[4];
    int mn, mx, i;

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3b) {
        return 0;
    }
    elev[0] = (int)MAP_ELEV_AT(x, y);
    elev[1] = (int)MAP_ELEV_AT(x + 1, y);
    elev[2] = (int)MAP_ELEV_AT(x, y + 1);
    elev[3] = (int)MAP_ELEV_AT(x + 1, y + 1);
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
    if (mx - mn < 0x3c) {
        return 1;
    }
    return 0;
}

/*
 * ovr14_tile_passable @ 3e8d:01ec (thunk 15)
 */
byte far ovr14_tile_passable(int x, int y)
{
    byte bldg_id;

    if (!ovr14_tile_dry_south(x, y)) {
        return 0;
    }
    if (!ovr14_tile_slope_ok(x, y)) {
        return 0;
    }
    bldg_id = g_tile_defs[MAP_OBJ_AT(x, y) * 9];
    if ((g_bldg_defs[bldg_id].props[2] & 3) == 3) {
        return 0;
    }
    return 1;
}

/*
 * ovr14_tile_blocked @ 3e8d:027d (thunk 20)
 */
byte far ovr14_tile_blocked(int x, int y, byte dir, byte is_enemy)
{
    byte wall;

    if (x + (int)g_dir_dx[dir] < 2 || y + (int)g_dir_dy[dir] < 0 ||
        x + (int)g_dir_dx[dir] > 0x91 || y + (int)g_dir_dy[dir] > 0x39) {
        return 1;
    }
    wall = (byte)((MAP_FLAGS_AT(x, y) >> (dir + 4)) & 1U);
    if (!wall || is_enemy != 0) {
        return wall;
    }
    return (byte)(((MAP_FLAGS_AT(x, y) >> (dir + 8)) & 1U) ^ 1U);
}

/*
 * ovr14_tile_blocked_fly @ 3e8d:0362 (thunk 23)
 */
byte far ovr14_tile_blocked_fly(int x, int y, byte dir, byte is_enemy, byte can_fly)
{
    byte wall;

    if (x + (int)g_dir_dx[dir] < 2 || y + (int)g_dir_dy[dir] < 0 ||
        x + (int)g_dir_dx[dir] > 0x91 || y + (int)g_dir_dy[dir] > 0x39) {
        return 1;
    }
    if (can_fly != 0) {
        return 0;
    }
    wall = (byte)((MAP_FLAGS_AT(x, y) >> (dir + 4)) & 1U);
    if (!wall || is_enemy != 0) {
        return wall;
    }
    return (byte)(((MAP_FLAGS_AT(x, y) >> (dir + 8)) & 1U) ^ 1U);
}

/*
 * ovr14_get_max_priority @ 3e8d:0451 (thunk 08)
 */
word far ovr14_get_max_priority(byte party)
{
    word i;
    int count = 0;
    byte far *u;

    if (g_party_exists[party] == -1) {
        return 0;
    }
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((signed char)u[0x1a] == g_party_exists[party] &&
            ((word)(*(int far *)(u + 0)) < (word)(g_map_seed_y - 2) ||
             (word)(*(int far *)(u + 0)) > (word)(g_map_seed_y + 1) ||
             *(int far *)(u + 2) != g_map_seed_x) &&
            (u[0x33] & 2) == 0) {
            count++;
        }
    }
    if (count > 0x50) {
        count = 0x50;
    }
    return (word)count;
}

/*
 * ovr14_px_to_priority @ 3e8d:0540 (thunk 07)
 */
int far ovr14_px_to_priority(int px, byte party)
{
    int res;

    g_focus_max_prio = ovr14_get_max_priority(party);
    res = (int)(((long)px * (long)(g_focus_max_prio + 1U)) / 81L);
    return res;
}

/*
 * ovr14_init_regions @ 3e8d:057a (thunk 02)
 */
void far ovr14_init_regions(void)
{
    g_seg11_count = 0;
}

/*
 * ovr14_find_tile_orders @ 3e8d:0585 (thunk 12)
 */
byte far * far ovr14_find_tile_orders(int x, int y)
{
    word i;

    for (i = 0; i < g_seg11_count; i++) {
        if (*(int far *)&g_seg11_items[i][0] == x &&
            *(int far *)&g_seg11_items[i][2] == y) {
            return g_seg11_items[i];
        }
    }
    return g_default_stance;
}

/*
 * ovr14_draw_party_names @ 3e8d:05df (thunk 01)
 * Loads the current sector's tile-order record into g_cur_stance_x..g_party_priority[4].
 */
void far ovr14_draw_party_names(void)
{
    word i;

    for (i = 0; i < g_seg11_count; i++) {
        if (*(int far *)&g_seg11_items[i][0] == g_map_seed_y &&
            *(int far *)&g_seg11_items[i][2] == g_map_seed_x) {
            memcpy(&g_cur_stance_x, g_seg11_items[i], 19);
            g_seg11_cur_idx = i;
            return;
        }
    }
    *(int far *)&g_default_stance[0] = g_map_seed_y;
    *(int far *)&g_default_stance[2] = g_map_seed_x;
    memcpy(&g_cur_stance_x, g_default_stance, 19);
    g_seg11_cur_idx = g_seg11_count;
}

/*
 * ovr14_main_menu @ 3e8d:0685 (thunk 00)
 * Flushes display-entity HP to units, saves current tile orders, and dispatches units.
 */
void far ovr14_main_menu(void)
{
    int i;
    byte far *ent;
    byte far *u;

    if (g_world_flag_9096 != 0) {
        if (!ovr15_battle_active()) {
            for (i = 0; i < (int)g_entity_count; i++) {
                ent = ENT_PTR(i);
                u = *(byte far * far *)(ent + 0x17);
                u[0x31] = u[0x32];
            }
        } else {
            for (i = 0; i < (int)g_entity_count; i++) {
                ent = ENT_PTR(i);
                u = *(byte far * far *)(ent + 0x17);
                u[0x31] = ent[0x21];
            }
        }
    }

    if (g_seg11_cur_idx < g_seg11_count) {
        if (g_seg11_cur_idx + 1U < g_seg11_count) {
            memmove(g_seg11_items[g_seg11_cur_idx],
                    g_seg11_items[g_seg11_cur_idx + 1U],
                    (g_seg11_count - g_seg11_cur_idx - 1U) * 19U);
        }
        g_seg11_count--;
        if (memcmp(g_default_stance, &g_cur_stance_x, 19) == 0) {
            ovr14_apply_tile_orders((byte far *)&g_cur_stance_x);
            return;
        }
    } else {
        if (memcmp(g_default_stance, &g_cur_stance_x, 19) == 0) {
            ovr14_apply_tile_orders((byte far *)&g_cur_stance_x);
            return;
        }
        if (g_seg11_count >= 300U) {
            memmove(g_seg11_items[0], g_seg11_items[1], 299U * 19U);
            g_seg11_count = 299U;
        }
    }

    memcpy(g_seg11_items[g_seg11_count], &g_cur_stance_x, 19);
    g_seg11_count++;
    ovr14_apply_tile_orders(g_seg11_items[g_seg11_count - 1U]);
}

/*
 * ovr14_elapsed_ticks @ 3e8d:082f (thunk 04)
 */
dword far ovr14_elapsed_ticks(dword start_tick)
{
    dword now = *g_bios_ticks;

    if (start_tick > now) {
        return (now + 0x1800b0UL) - start_tick;
    }
    return now - start_tick;
}

/*
 * ovr14_dec_byte @ 3e8d:0880 (thunk 24)
 */
void far ovr14_dec_byte(byte far *p)
{
    if (*p != 0) {
        (*p)--;
    }
}

/*
 * ovr14_missing_view_ents @ 3e8d:0894 (thunk 25)
 */
int far ovr14_missing_view_ents(int unit_idx)
{
    byte i;
    byte active = 0;
    word needed;
    byte far *ent;
    byte far *u;

    for (i = 0; i < g_entity_count; i++) {
        ent = ENT_PTR(i);
        if (*(int far *)(ent + 0x1b) == unit_idx &&
            ent[0x25] != 2 &&
            (*(word far *)(ent + 0x2b) & 0x0ae4U) == 0) {
            active++;
        }
    }
    u = UNIT_PTR(unit_idx);
    needed = (word)(((word)u[0x0e] + 15U) / 16U);
    if (needed < (word)active) {
        return 0;
    }
    return (int)(needed - (word)active);
}

/*
 * ovr14_update_region_unit @ 3e8d:0941 (thunk 26)
 */
void far ovr14_update_region_unit(int x, int y, byte reg_idx, byte far *dirty_arr)
{
    int sector_x;
    byte party;
    word i, j, cnt;
    byte far *u;

    if ((signed char)reg_idx == -1) {
        return;
    }
    sector_x = ovr24_tile_to_map_x(x);
    for (party = 0; party < 5; party++) {
        if (g_party_exists[party] == (signed char)reg_idx) {
            for (i = 0; i < g_seg11_count; i++) {
                if (ovr24_tile_to_map_x(*(int far *)&g_seg11_items[i][0]) == sector_x &&
                    *(int far *)&g_seg11_items[i][2] == y) {
                    break;
                }
            }
            if (i >= g_seg11_count) {
                return;
            }
            cnt = 0;
            for (j = 0; j < g_unit_count; j++) {
                u = UNIT_PTR(j);
                if (ovr24_tile_to_map_x(*(int far *)(u + 8)) == sector_x &&
                    *(int far *)(u + 10) == y &&
                    u[0x1a] == reg_idx) {
                    cnt++;
                }
            }
            if (g_seg11_items[i][party + 0x0e] != (byte)cnt) {
                g_seg11_items[i][party + 0x0e] = (byte)cnt;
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

/*
 * ovr14_update_unit_order @ 3e8d:0ade (thunk 18)
 */
void far ovr14_update_unit_order(int unit_idx, int tx, int ty, void far *dirty_arr)
{
    byte far *u = UNIT_PTR(unit_idx);
    int old_x, old_y;

    u[0x2f] = 0;
    u[0x30] = 0;
    old_x = *(int far *)(u + 8);
    old_y = *(int far *)(u + 10);
    if (*(int far *)(u + 0) == tx && *(int far *)(u + 2) == ty) {
        tx = 0;
        ty = 0;
    }
    *(int far *)(u + 8) = tx;
    *(int far *)(u + 10) = ty;
    if (old_x != 0 || old_y != 0) {
        ovr14_update_region_unit(old_x, old_y, u[0x1a], (byte far *)dirty_arr);
    }
    if (tx != 0 || ty != 0) {
        ovr14_update_region_unit(tx, ty, u[0x1a], (byte far *)dirty_arr);
    }
}

/*
 * ovr14_recount_units @ 3e8d:0c2a (thunk 19)
 */
void far ovr14_recount_units(void)
{
    word i;
    int sx, sy, k;
    word mask;
    byte in_battle, friendly_new, enemy_new;
    byte far *u;
    char msg[80];

    ovr00_fn_0a67(g_map_flags, 0, 0, 0x93, 0x3b, 0xcfffU);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        sx = *(int far *)(u + 0);
        sy = *(int far *)(u + 2);
        MAP_FLAGS_AT(sx, sy) |= (word)(0x1000U << g_unit_defs[u[0x0d]].stats[0]);
    }

    friendly_new = 0;
    enemy_new = 0;
    in_battle = ovr15_battle_active();

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        sx = ovr24_tile_to_map_x(*(int far *)(u + 0));
        sy = *(int far *)(u + 2);
        mask = 0;
        for (k = 0; k < 4; k++) {
            mask |= (MAP_FLAGS_AT(sx + k - 2, sy) & 0x3000U);
        }
        if (mask == 0x3000U) {
            if (u[0x18] == 0) {
                if (g_suppress_msgs == 0 && g_unit_defs[u[0x0d]].stats[0] == 0) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg,
                            "Intelligence reports %s unit engaged in combat. (%d, %d)",
                            g_unit_defs[u[0x0d]].name,
                            ovr24_tile_to_map_x(*(int far *)(u + 0)),
                            *(int far *)(u + 2)),
                        VGA_SEG);
                }
                u[0x18] = 1;
                if (ovr23_tile_in_view(*(int far *)(u + 0), *(int far *)(u + 2))) {
                    if (g_unit_defs[u[0x0d]].stats[0] == 0) {
                        friendly_new = 1;
                    } else {
                        enemy_new = 1;
                    }
                }
            }
        } else {
            if (u[0x18] != 0) {
                if (ovr23_tile_in_view(*(int far *)(u + 0), *(int far *)(u + 2))) {
                    if (g_unit_defs[u[0x0d]].stats[0] == 0) {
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
            ovr11_play_music(0x5a, 0);
        } else if (friendly_new != 0) {
            ovr11_play_music(0x23, 0);
        } else if (enemy_new != 0) {
            ovr11_play_music(0x25, 0);
        }
    }

    g_sub_err = 0x3d;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }
    ovr23_update_build_state();
}

/*
 * ovr14_tick_units @ 3e8d:1082 (thunk 27)
 */
void far ovr14_tick_units(void)
{
    byte dirty_parties[5];
    byte moved = 0;
    word i, j;
    int ox, oy, sx, sy, side;
    byte can_fly, is_enemy, party, step_idx, cnt;
    byte now_in_view, was_in_view;
    byte far *u;

    ovr14_main_menu();
    memset(dirty_parties, 0, 5);
    g_sub_err = 0x3f;
    if (g_debug_flag != 0) {
        printf("%d %d %d \r", g_sub_err, g_path_req_cnt, g_path_fail_cnt);
    }
    g_path_req_cnt = 0;
    g_path_fail_cnt = 0;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (ovr24_tile_to_map_x(*(int far *)(u + 8)) ==
            ovr24_tile_to_map_x(*(int far *)(u + 0)) &&
            *(int far *)(u + 10) == *(int far *)(u + 2)) {
            ovr14_update_unit_order((int)i, *(int far *)(u + 8), *(int far *)(u + 10), dirty_parties);
        }
        if ((*(int far *)(u + 8) | *(int far *)(u + 10)) == 0) {
            continue;
        }
        if (u[0x18] != 0) {
            continue;
        }

        can_fly = UNIT_FLY(u[0x0d]) ? 1 : 0;
        ox = *(int far *)(u + 0);
        oy = *(int far *)(u + 2);
        is_enemy = g_unit_defs[u[0x0d]].stats[0];

        if (u[0x2f] < u[0x30]) {
            step_idx = u[0x2f];
            u[0x0c] = (byte)((u[0x1b + (step_idx >> 2)] >> ((step_idx & 3) << 1)) & 3);
            if (!ovr14_tile_blocked(*(int far *)(u + 0), *(int far *)(u + 2), u[0x0c], is_enemy)) {
                *(int far *)(u + 0) += (int)g_dir_dx[u[0x0c]];
                *(int far *)(u + 2) += (int)g_dir_dy[u[0x0c]];
                u[0x2f]++;
            } else {
                u[0x2f] = 0;
                u[0x30] = 0;
            }
        } else {
            sx = ovr07_sign(*(int far *)(u + 8) - *(int far *)(u + 0));
            sy = ovr07_sign(*(int far *)(u + 10) - *(int far *)(u + 2));
            if (sx != 0 && ovr17_rand_range(2) != 0 &&
                !ovr14_tile_blocked_fly(ox, oy, (byte)(2 - sx), is_enemy, can_fly)) {
                *(int far *)(u + 0) += sx;
                u[0x0c] = (byte)(2 - sx);
            } else if (sy != 0 &&
                       !ovr14_tile_blocked_fly(ox, oy, (byte)(sy + 1), is_enemy, can_fly)) {
                *(int far *)(u + 2) += sy;
                u[0x0c] = (byte)(sy + 1);
            } else if (sx != 0 &&
                       !ovr14_tile_blocked_fly(ox, oy, (byte)(2 - sx), is_enemy, can_fly)) {
                *(int far *)(u + 0) += sx;
                u[0x0c] = (byte)(2 - sx);
            } else if (ovr26_find_path((int)i)) {
                step_idx = u[0x2f];
                u[0x0c] = (byte)((u[0x1b + (step_idx >> 2)] >> ((step_idx & 3) << 1)) & 3);
                if (!ovr14_tile_blocked(ox, oy, u[0x0c], is_enemy)) {
                    *(int far *)(u + 0) += (int)g_dir_dx[u[0x0c]];
                    *(int far *)(u + 2) += (int)g_dir_dy[u[0x0c]];
                    u[0x2f]++;
                }
            } else if (!ovr26_try_breach_wall((int)i, &moved, dirty_parties)) {
                if (g_unit_defs[u[0x0d]].stats[0] == 0) {
                    ovr14_update_unit_order((int)i, *(int far *)(u + 4), *(int far *)(u + 6), dirty_parties);
                }
            }
        }

        moved = 1;
        if (ovr24_tile_to_map_x(*(int far *)(u + 8)) ==
            ovr24_tile_to_map_x(*(int far *)(u + 0)) &&
            *(int far *)(u + 10) == *(int far *)(u + 2)) {
            *(int far *)(u + 8) = 0;
            *(int far *)(u + 10) = 0;
            if ((signed char)u[0x1a] == -1) {
                party = 0xff;
            } else {
                party = REG_PTR(u[0x1a])[0x89];
            }
            if ((signed char)party != -1) {
                for (j = 0; j < g_seg11_count; j++) {
                    if (ovr24_tile_to_map_x(*(int far *)&g_seg11_items[j][0]) ==
                        ovr24_tile_to_map_x(*(int far *)(u + 0)) &&
                        *(int far *)&g_seg11_items[j][2] == *(int far *)(u + 2)) {
                        ovr14_dec_byte(&g_seg11_items[j][party + 0x0e]);
                        if (*(int far *)&g_seg11_items[j][2] == g_map_seed_x &&
                            ovr24_tile_to_map_x(*(int far *)&g_seg11_items[j][0]) ==
                            ovr24_tile_to_map_x(g_map_seed_y)) {
                            dirty_parties[party] = 1;
                        }
                        break;
                    }
                }
            }
        }

        if (g_world_flag_9096 != 0) {
            now_in_view = ((word)(*(int far *)(u + 0)) >= (word)(g_map_seed_y - 2) &&
                           (word)(*(int far *)(u + 0)) <= (word)(g_map_seed_y + 1) &&
                           *(int far *)(u + 2) == g_map_seed_x) ? 1 : 0;
            was_in_view = ((word)ox >= (word)(g_map_seed_y - 2) &&
                           (word)ox <= (word)(g_map_seed_y + 1) &&
                           oy == g_map_seed_x) ? 1 : 0;
            if (was_in_view || now_in_view) {
                if (!was_in_view) {
                    ovr15_unmark_entities();
                    cnt = (byte)(((word)u[0x0e] + 15U) / 16U);
                    side = ((u[0x0c] & 1) != 0) ? ((int)u[0x0c] - 2) : 0;
                    while (cnt-- != 0) {
                        ovr15_add_display_entity((int)i, side, 0);
                    }
                } else if (!now_in_view) {
                    cnt = (byte)(((word)u[0x0e] + 15U) / 16U);
                    while (cnt-- != 0) {
                        ovr12_notify_unit_moved(u);
                    }
                } else {
                    cnt = (byte)ovr14_missing_view_ents((int)i);
                    while (cnt != 0) {
                        side = ((u[0x0c] & 1) != 0) ? ((int)u[0x0c] - 2) : 0;
                        if (!ovr15_add_display_entity((int)i, side, 0)) {
                            break;
                        }
                        cnt--;
                    }
                }
            }
        }
    }

    g_sub_err = 0x3c;
    if (g_debug_flag != 0) {
        printf("%d %d %d  \r", g_sub_err, g_path_fail_cnt, g_path_req_cnt);
    }
    ovr14_recount_units();
    g_sub_err = 0x3d;
    if (g_debug_flag != 0) {
        printf("%d %d %d  \r", g_sub_err, g_path_fail_cnt, g_path_req_cnt);
    }
    ovr23_update_build_state();
    g_sub_err = 0x0c;
    if (g_debug_flag != 0) {
        printf("%d %d %d  \r", g_sub_err, g_path_fail_cnt, g_path_req_cnt);
    }
    ovr24_tick_battles(&moved);
    g_sub_err = 0x1f;
    if (moved != 0) {
        ovr10_refresh_2d_views();
        g_sub_err = 0x13;
    }
    ovr14_draw_party_names();
    g_sub_err = 0x1d;
    for (j = 0; j < 5; j++) {
        if (dirty_parties[j] != 0) {
            ovr41_redraw_party_slider((int)j);
        }
    }
    g_sub_err = 0x1e;
    g_sub_err = 0x0d;
    if (g_debug_flag != 0) {
        printf("%d %d %d  \r", g_sub_err, g_path_fail_cnt, g_path_req_cnt);
    }
    ovr24_tick_events();
    g_sub_err = 0x0e;
    g_units_dirty = 1;
}

/*
 * ovr14_focus_party @ 3e8d:18fe (thunk 05)
 */
void far ovr14_focus_party(byte party, int force)
{
    word val;
    signed char reg_idx;
    signed char cls;
    char buf[80];

    if ((int)party >= 5) {
        return;
    }
    val = (word)g_party_priority[party];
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
        ovr02_show_msg("You cannot attract units to this location.", VGA_SEG);
        g_party_priority[party] = 0;
        return;
    }
    g_focus_max_prio = ovr14_get_max_priority(party);
    if (val > g_focus_max_prio) {
        val = g_focus_max_prio;
        g_party_priority[party] = (byte)val;
    }
    cls = (signed char)REG_PTR((byte)reg_idx)[0x2f];
    if (cls != -1) {
        ovr02_show_msg(
            ovr17_vsprintf_ret(buf,
                "Attracting %d of a possible %d %s%s to this location.",
                val, g_focus_max_prio,
                g_class_unit_names[(byte)cls],
                ovr41_plural_s((int)val)),
            VGA_SEG);
    }
}

/*
 * ovr14_find_nearest_unit @ 3e8d:1a2f (thunk 28)
 */
static byte far ovr14_find_nearest_unit(word far *out_idx, int mode, char reg_idx, int tx, int ty)
{
    word best_dist = 0xffffU;
    int t_sx, u_sx, dx, dy;
    word dist, i;
    byte far *u;

    t_sx = ovr24_tile_to_map_x(tx);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((char)u[0x1a] == reg_idx) {
            u_sx = ovr24_tile_to_map_x(*(int far *)(u + 0));
            dx = u_sx - t_sx;
            if (dx < 0) dx = -dx;
            dy = *(int far *)(u + 2) - ty;
            if (dy < 0) dy = -dy;
            dist = (word)(dx + dy * 2);
            if (dist != 0 && dist < best_dist) {
                if ((ovr24_tile_to_map_x(*(int far *)(u + 8)) != t_sx ||
                     *(int far *)(u + 10) != ty) &&
                    ((mode == 0 && (u[0x33] & 2) == 0) ||
                     (mode == 1 && *(int far *)(u + 8) == 0 &&
                      *(int far *)(u + 10) == 0 && (u[0x33] & 2) == 0) ||
                     (mode == 2 && (u[0x33] & 1) != 0) ||
                     (mode == 3 && (u[0x33] & 4) != 0))) {
                    *out_idx = i;
                    best_dist = dist;
                }
            }
        }
    }
    return (best_dist == 0xffffU) ? 0 : 1;
}

/*
 * ovr14_find_furthest_assigned @ 3e8d:1bfc (thunk 29)
 */
static byte far ovr14_find_furthest_assigned(word far *out_idx, char reg_idx, int tx, int ty)
{
    word best_dist = 0;
    int t_sx, u_sx, dx, dy;
    word dist, i;
    byte far *u;

    t_sx = ovr24_tile_to_map_x(tx);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((char)u[0x1a] == reg_idx) {
            u_sx = ovr24_tile_to_map_x(*(int far *)(u + 0));
            dx = u_sx - t_sx;
            if (dx < 0) dx = -dx;
            dy = *(int far *)(u + 2) - ty;
            if (dy < 0) dy = -dy;
            dist = (word)(dx + dy * 2);
            if (dist > best_dist &&
                ovr24_tile_to_map_x(*(int far *)(u + 8)) == t_sx &&
                *(int far *)(u + 10) == ty) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (best_dist == 0) ? 0 : 1;
}

/*
 * ovr14_find_furthest_unit @ 3e8d:1cfb (thunk 30)
 */
static byte far ovr14_find_furthest_unit(word far *out_idx, char reg_idx, int tx, int ty)
{
    word best_dist = 0;
    int t_sx, u_sx, dx, dy;
    word dist, i;
    byte far *u;

    t_sx = ovr24_tile_to_map_x(tx);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((char)u[0x1a] == reg_idx) {
            u_sx = ovr24_tile_to_map_x(*(int far *)(u + 0));
            dx = u_sx - t_sx;
            if (dx < 0) dx = -dx;
            dy = *(int far *)(u + 2) - ty;
            if (dy < 0) dy = -dy;
            dist = (word)(dx + dy * 2);
            if (dist > best_dist) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (best_dist == 0) ? 0 : 1;
}

/*
 * ovr14_apply_tile_orders @ 3e8d:1db1 (thunk 21)
 */
void far ovr14_apply_tile_orders(byte far *order_rec)
{
    int sector_x, dst_x, dst_y, k;
    int party;
    word cnt, i, uidx;
    byte reg_idx;
    byte far *u;

    dst_x = *(int far *)(order_rec + 0);
    dst_y = *(int far *)(order_rec + 2);
    sector_x = ovr24_tile_to_map_x(dst_x);
    if (!ovr14_tile_dry_south(dst_x, dst_y)) {
        for (k = -2; k < 2; k++) {
            if (ovr14_tile_dry_south(dst_x + k, dst_y)) {
                break;
            }
        }
        if (k < 2) {
            dst_x += k;
        }
    }

    for (party = 0; party < 5; party++) {
        cnt = 0;
        for (i = 0; i < g_unit_count; i++) {
            u = UNIT_PTR(i);
            reg_idx = u[0x1a];
            if (reg_idx != 0xff &&
                (int)REG_PTR(reg_idx)[0x89] == party &&
                ovr24_tile_to_map_x(*(int far *)(u + 8)) == sector_x &&
                *(int far *)(u + 10) == dst_y) {
                cnt++;
            }
        }
        reg_idx = (byte)g_party_exists[party];
        if (order_rec[party + 0x0e] != (byte)cnt) {
            while ((int)cnt < (int)order_rec[party + 0x0e] &&
                   ovr14_find_nearest_unit(&uidx, 3, (char)reg_idx, *(int far *)(order_rec + 0), dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                *(int far *)(u + 8) = dst_x;
                *(int far *)(u + 10) = dst_y;
                u[0x33] &= 0xfb;
                cnt++;
            }
            while ((int)cnt < (int)order_rec[party + 0x0e] &&
                   ovr14_find_nearest_unit(&uidx, 2, (char)reg_idx, *(int far *)(order_rec + 0), dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                *(int far *)(u + 8) = dst_x;
                *(int far *)(u + 10) = dst_y;
                cnt++;
            }
            while ((int)cnt < (int)order_rec[party + 0x0e] &&
                   ovr14_find_nearest_unit(&uidx, 1, (char)reg_idx, *(int far *)(order_rec + 0), dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                *(int far *)(u + 8) = dst_x;
                *(int far *)(u + 10) = dst_y;
                cnt++;
            }
            while ((int)cnt < (int)order_rec[party + 0x0e] &&
                   ovr14_find_nearest_unit(&uidx, 0, (char)reg_idx, *(int far *)(order_rec + 0), dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                *(int far *)(u + 8) = dst_x;
                *(int far *)(u + 10) = dst_y;
                cnt++;
            }
            while ((int)cnt > (int)order_rec[party + 0x0e] &&
                   ovr14_find_furthest_assigned(&uidx, (char)reg_idx, *(int far *)(order_rec + 0), dst_y)) {
                u = UNIT_PTR(uidx);
                u[0x30] = 0;
                *(int far *)(u + 8) = *(int far *)(u + 4);
                *(int far *)(u + 10) = *(int far *)(u + 6);
                cnt--;
            }
        }
    }
    (void)ovr14_find_furthest_unit;
}

/*
 * ovr14_get_priority_px @ 3e8d:21ef (thunk 06)
 */
byte far ovr14_get_priority_px(byte party)
{
    word px;

    g_focus_max_prio = ovr14_get_max_priority(party);
    if (g_focus_max_prio == 0) {
        px = 0;
    } else {
        px = (word)(((long)g_party_priority[party] * 80L) / (long)g_focus_max_prio);
    }
    if (px > 0x50U) {
        px = 0x50U;
    }
    return (byte)px;
}

/*
 * ovr14_get_stance_pcts @ 3e8d:2252 (thunk 09)
 */
void far ovr14_get_stance_pcts(byte party, byte far *build, byte far *train, byte far *recruit)
{
    int span;

    *build = (byte)(((28 - (int)g_party_stance_y[party]) * 100) / 28);
    span = (int)g_party_stance_y[party] << 1;
    if (span == 0) {
        *recruit = 0;
        *train = 0;
    } else {
        *recruit = (byte)(((100 - (int)(*build)) *
                           ((int)g_party_stance_x[party] + span / 2 - 28)) / span);
        *train = (byte)((100 - *build) - *recruit);
    }
}

/*
 * ovr14_calc_stance_pcts @ 3e8d:2303 (thunk 10)
 */
void far ovr14_calc_stance_pcts(byte far *order_rec, byte party,
                                byte far *build, byte far *train, byte far *recruit)
{
    int span;
    signed char sx = (signed char)order_rec[party + 4];
    signed char sy = (signed char)order_rec[party + 9];

    *build = (byte)(((28 - (int)sy) * 100) / 28);
    span = (int)sy << 1;
    if (span == 0) {
        *recruit = 0;
        *train = 0;
    } else {
        *recruit = (byte)(((100 - (int)(*build)) * ((int)sx + span / 2 - 28)) / span);
        *train = (byte)((100 - *build) - *recruit);
    }
}

/*
 * ovr14_check_exit_dir @ 3e8d:23ab (thunk 31)
 */
static byte far ovr14_check_exit_dir(int far *px, int y, byte dir, byte is_enemy)
{
    int x;

    if ((dir & 1) == 0) {
        return ovr14_tile_blocked(*px, y, dir, is_enemy);
    }
    x = *px;
    do {
        if (ovr14_tile_blocked(*px, y, dir, is_enemy)) {
            return 1;
        }
        x += (int)g_dir_dx[dir];
    } while (ovr24_tile_to_map_x(*px) == ovr24_tile_to_map_x(x));
    *px = x;
    return 0;
}

/*
 * ovr14_on_unit_exit_view @ 3e8d:2430 (thunk 11)
 */
void far ovr14_on_unit_exit_view(void far *unit, byte dir)
{
    byte far *u = (byte far *)unit;
    byte is_enemy = g_unit_defs[u[0x0d]].stats[0];
    byte start_dir;
    int tx;

    if (dir == 0xff) {
        dir = (byte)ovr17_rand_range(4);
        start_dir = dir;
        do {
            tx = *(int far *)(u + 0);
            if (!ovr14_check_exit_dir(&tx, *(int far *)(u + 2), dir, is_enemy)) {
                goto do_move;
            }
            dir = (byte)((dir + 1) & 3);
        } while (dir != start_dir);
        return;
    } else {
        tx = *(int far *)(u + 0);
        dir ^= 2;
    }

do_move:
    *(int far *)(u + 2) += (int)g_dir_dy[dir];
    *(int far *)(u + 0) = ovr23_wrap_map_x(tx + (int)g_dir_dx[dir], *(int far *)(u + 2));
    ovr14_recount_units();
    g_ent_map_dirty = 1;
}

/*
 * ovr14_sim_tick @ 3e8d:251d (thunk 03)
 */
void far ovr14_sim_tick(void)
{
    g_world_flag_909b = 1;
    g_world_state_9067++;
    g_sub_err = 3;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }
    g_pass_time_flag = 0;
    ovr14_tick_units();
    if (g_hud_dirty == 0) {
        g_world_state_906f++;
        if (g_world_state_906f > 9) {
            g_world_state_906f = 0;
            g_sub_err = 7;
            if (g_debug_flag != 0) {
                printf("%d \r", g_sub_err);
            }
            ovr25_ai_strategic_tick();
        }
        g_world_state_906e++;
        if (g_world_state_906e > 14) {
            g_world_state_906e = 0;
            g_sub_err = 5;
            if (g_debug_flag != 0) {
                printf("%d \r", g_sub_err);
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
                printf("%d \r", g_sub_err);
            }
            ovr22_economy_tick();
            g_sub_err = 0x3c;
            if (g_debug_flag != 0) {
                printf("%d \r", g_sub_err);
            }
        }
        g_world_state_9069++;
        if (g_world_state_9069 == 0) {
            g_world_state_906b++;
        }
        g_sim_last_tick = *g_bios_ticks;
    }
}

/*
 * ovr14_on_entity_stoned @ 3e8d:26bd (thunk 16)
 */
void far ovr14_on_entity_stoned(void)
{
    word i;
    int missing;
    signed char side;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (ovr23_tile_in_view(*(int far *)(u + 0), *(int far *)(u + 2))) {
            for (missing = ovr14_missing_view_ents((int)i); missing != 0; missing--) {
                if ((u[0x0c] & 1) == 0) {
                    side = 0;
                } else {
                    side = (signed char)((int)u[0x0c] - 2);
                }
                if (!ovr15_add_display_entity((int)i, side, 0)) {
                    break;
                }
            }
        }
    }
}

/*
 * ovr14_sum_view_power @ 3e8d:277b (thunk 32)
 */
static void far ovr14_sum_view_power(dword far *friendly_out, dword far *enemy_out)
{
    word i;
    byte far *u;
    int power;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (ovr23_tile_in_view(*(int far *)(u + 0), *(int far *)(u + 2))) {
            power = (int)((word)u[0x0e] * (word)u[0x0f] * (word)u[0x0f]);
            if (g_unit_defs[u[0x0d]].stats[0] == 0) {
                *friendly_out += (long)power;
            } else {
                *enemy_out += (long)power;
            }
        }
    }
}

/*
 * ovr14_sum_ent_hp @ 3e8d:28eb (thunk 33)
 */
static void far ovr14_sum_ent_hp(dword far *friendly_out, dword far *enemy_out)
{
    int i;
    byte far *ent;

    *enemy_out = 0;
    *friendly_out = 0;
    for (i = 0; i < (int)g_entity_count; i++) {
        ent = ENT_PTR(i);
        if ((*(word far *)(ent + 0x2b) & 0x0ae4U) == 0) {
            if (ent[0x2f] == 0) {
                *friendly_out += (dword)ent[0x21];
            } else {
                *enemy_out += (dword)ent[0x21];
            }
        }
    }
}

/*
 * ovr14_draw_sun_dial @ 3e8d:2997 (thunk 34)
 */
static void far ovr14_draw_sun_dial(void)
{
    word idx;

    g_bar_state_9016 = 1;
    if (g_world_state_92c8 < 15U) {
        idx = g_world_state_92c8;
    } else {
        idx = g_world_state_92c8 - 15U;
    }
    if (idx > 14U) {
        idx = 14U;
    }
    ovr06_blit_rle(g_ui_sprites_9033[(idx * 12U) / 15U], 0xc510U, VGA_SEG);
    ovr13_step_sun_anim();
}

/*
 * ovr14_refresh_bottom_bar @ 3e8d:2a09 (thunk 17)
 */
void far ovr14_refresh_bottom_bar(void)
{
    RectSeg bar_rect  = { 0x00df, 0x009f, 0x00e2, 0x00c4, VGA_SEG };
    RectSeg full_rect = { 0x00d0, 0x009d, 0x00e2, 0x00c4, VGA_SEG };
    byte hide_cur;
    dword friendly, enemy;
    word h1, h2;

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
        ovr06_blit_rle(g_res_9017, 0xc510U, VGA_SEG);
        ovr06_blit_rle(g_bottom_bar_sprite, 0xc51dU, VGA_SEG);
        if (hide_cur) ovr08_show_cursor(&full_rect);
    }

    if (hide_cur) ovr08_hide_cursor(&bar_rect);
    g_bar_state_9016 = 0;

    if (friendly == 0 && enemy != 0) {
        h1 = 0;
    } else if (friendly != 0 && enemy == 0) {
        h1 = 0x26;
    } else {
        h1 = (word)((friendly * 36UL) / (friendly + enemy) + 1UL);
    }

    if (g_world_flag_9096 != 0) {
        ovr14_sum_ent_hp(&friendly, &enemy);
        if (friendly != 0 || enemy != 0) {
            if (friendly == 0 && enemy != 0) {
                h2 = 0;
            } else if (friendly != 0 && enemy == 0) {
                h2 = 0x26;
            } else {
                h2 = (word)((friendly * 36UL) / (friendly + enemy) + 1UL);
            }
            h1 = (word)((h1 + h2) >> 1);
        }
    }

    if ((int)(0xc4 - h1) >= 0x9f) {
        ovr00_fill_rect(0xdf, 0x9f, 0xe2, (int)(0xc4 - h1), 0x24, VGA_SEG);
    }
    if (h1 != 0) {
        ovr00_fill_rect(0xdf, (int)(0xc5 - h1), 0xe2, 0xc4, 7, VGA_SEG);
    }

    if (hide_cur) ovr08_show_cursor(&bar_rect);
}
