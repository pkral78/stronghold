/*
 * OVR_23: Construction queue, 3D scaffolding, walls, bridges & flooding
 * Original overlay: OVR_23 (12,536 bytes, 23 functions, 3 CS switches)
 */
#include <string.h>
#include "strong.h"
#include "globals.h"

#define UNIT_PTR(i) ((byte far *)g_units + (word)(i) * 0x37U)
#define REG_PTR(r)  ((byte far *)g_temp_allocs[r])

#define MAP_FLAGS_AT(x, y) (g_map_flags[(y) * 148 + (x)])
#define MAP_OBJ_AT(x, y)   (g_map_objs[(x) * 60 + (y)])

static int  far ovr23_bldg_base_elev(int rel_col, int bldg_id);
static int  far ovr23_scaff_base_elev(int rel_col, int width);
static byte far ovr23_left_is_wide(int x, int y);
static void far ovr23_mark_view_ents_dirty(int x, int y);
static byte far ovr23_edge_has_gate(int x, int y, byte dir);
static void far ovr23_draw_scaffold_wide(int sx, int sy, int qidx, RectSeg far *clip);
static void far ovr23_draw_scaffold(int sx, int sy, int qidx, RectSeg far *clip);
static void far ovr23_check_site_enemy(int qidx);
static void far ovr23_flood_tile(int x, int y);
static byte far ovr23_calc_build_time(byte base_time, byte reg_idx, int qidx);

/*
 * ovr23_refresh_build_sprites @ 53fd:0000 (thunk 01)
 */
void far ovr23_refresh_build_sprites(void)
{
    word mask = 0;
    int sx, i, k, rel;
    word qidx;
    byte w;
    BuildQueueEntry far *q;

    sx = ovr24_tile_to_map_x(g_map_seed_y);
    for (i = 0; i < 4; i++) {
        mask |= (MAP_FLAGS_AT(sx + i - 2, g_map_seed_x) & 0x3000U);
    }

    g_proj_active_91d6 = 0;
    memset(g_view_build_slots, 0xff, 8);
    memset(g_view_build_cont, 0, 4);

    for (qidx = 0; qidx < g_world_flag_91df; qidx++) {
        q = &g_build_queue[qidx];
        if (q->y == g_map_seed_x && (q->pad_0a[3] & 1) != 0) {
            w = q->pad_07;
            rel = q->x - (g_map_seed_y - 2);
            if (rel + (int)w > 0 && rel < 4) {
                if (q->timer > 20000U) {
                    q->timer = 3;
                }
                for (k = 0; k < (int)w; k++) {
                    if (rel + k >= 0 && rel + k < 4) {
                        g_view_build_slots[rel + k] = (int)qidx;
                        if (k > 0) {
                            g_view_build_cont[rel + k] = 1;
                        }
                    }
                }
                g_proj_active_91d6 = 1;
            }
        }
    }

    g_dig_loop_track = -1;
    if (g_map_overlay_mode == 0 && mask != 0x3000U) {
        if (g_proj_active_91d6 != 0) {
            g_dig_loop_track = 'p';
        } else {
            byte min_lvl = 0xff;
            byte cnt_86 = 0;
            int total_w = 0;
            byte bldg_id, owner;
            word obj;
            signed char amb;

            for (i = -2; i <= 1; i++) {
                obj = ovr45_get_tile_obj(g_map_seed_y + i, g_map_seed_x);
                bldg_id = ovr45_get_tile_bldg(g_map_seed_y + i, g_map_seed_x);
                owner = g_tile_defs[obj * 9 + 2];
                if (obj >= 0xf8U && owner != 0xff &&
                    REG_PTR(owner)[0x3f] == 0 &&
                    g_tile_defs[obj * 9 + 1] <= min_lvl) {
                    min_lvl = g_tile_defs[obj * 9 + 1];
                }
                if (owner != 0xff && REG_PTR(owner)[0x3f] == 0) {
                    total_w += (int)g_bldg_defs[bldg_id].tile_class;
                }
                amb = (signed char)g_bldg_defs[bldg_id].props[22];
                if (g_tile_defs[obj * 9 + 1] > 5 && amb == (signed char)0x86) {
                    cnt_86++;
                    if (cnt_86 < 2) {
                        amb = 0;
                    }
                }
                if (amb != 0) {
                    if (g_dig_loop_track == -1) {
                        g_dig_loop_track = amb;
                    } else if (ovr17_rand_range(2) == 0) {
                        g_dig_loop_track = amb;
                    }
                }
            }

            if (mask == 0x1000U && g_dig_loop_track == -1 && min_lvl != 0xff) {
                if (min_lvl < 5) {
                    g_dig_loop_track = 'a';
                } else if (total_w >= 3) {
                    g_dig_loop_track = '^';
                }
            }

            if (g_dig_loop_track == -1) {
                switch (ovr10_tile_slope_class(g_map_seed_y, g_map_seed_x + 1)) {
                case 0:
                    g_dig_loop_track = (signed char)0x80;
                    break;
                case 1:
                    g_dig_loop_track = (signed char)0x83;
                    break;
                case 2:
                    if (g_cur_season == 2) {
                        g_dig_loop_track = 0x7a;
                    } else {
                        g_dig_loop_track = 0x76;
                    }
                    break;
                case 3:
                    if (g_cur_season == 2) {
                        g_dig_loop_track = 0x7a;
                    } else {
                        g_dig_loop_track = 0x7d;
                    }
                    break;
                case 4:
                    g_dig_loop_track = 0x7a;
                    break;
                }
            }
        }
    }
}

/*
 * ovr23_advance_build_at @ 53fd:0487 (thunk 12)
 */
byte far ovr23_advance_build_at(int x, int y, byte side)
{
    int sx = ovr24_tile_to_map_x(x);
    byte found = 0;
    word i;
    BuildQueueEntry far *q;

    for (i = 0; i < g_world_flag_91df; i++) {
        q = &g_build_queue[i];
        if (q->y == y &&
            (word)q->x <= (word)(sx + 1) &&
            (word)(sx - 2) <= (word)(q->x + (int)q->pad_07 - 1)) {
            if (q->region_idx != 0xff && REG_PTR(q->region_idx)[0x3f] == side) {
                *(word far *)q->pad_0f = g_world_state_9067;
                if (q->pad_0a[1] != 0) {
                    q->pad_0a[1]--;
                }
                if (q->pad_0a[1] == 0) {
                    q->state = 1;
                }
                found = 1;
            }
        }
    }
    return found;
}

/*
 * ovr23_tile_in_view @ 53fd:05db (thunk 04)
 */
byte far ovr23_tile_in_view(int x, int y)
{
    if (ovr24_tile_to_map_x(x) == ovr24_tile_to_map_x(g_map_seed_y) &&
        g_map_seed_x == y) {
        return 1;
    }
    return 0;
}

/*
 * ovr23_bldg_base_elev @ 53fd:0617 (thunk 19)
 */
static int far ovr23_bldg_base_elev(int rel_col, int bldg_id)
{
    int e0, e1, e2, e3;
    int raw0, raw1, raw2, raw3;
    int avg, top_min, bias;

    e0 = ovr10_proj_elev(rel_col, -1, &raw0);
    e1 = ovr10_proj_elev(rel_col, 0, &raw1);
    if (g_bldg_defs[bldg_id].tile_class < 2) {
        e2 = ovr10_proj_elev(rel_col + 1, -1, &raw2);
        e3 = ovr10_proj_elev(rel_col + 1, 0, &raw3);
    } else if (g_bldg_defs[bldg_id].tile_class < 3) {
        e2 = ovr10_proj_elev(rel_col + 2, -1, &raw2);
        e3 = ovr10_proj_elev(rel_col + 2, 0, &raw3);
    } else {
        e2 = ovr10_proj_elev(rel_col + 4, -1, &raw2);
        e3 = ovr10_proj_elev(rel_col + 4, 0, &raw3);
    }

    bias = (int)g_bldg_y_bias[0];
    avg = (e0 + e1 + e2 + e3) >> 2;
    top_min = ((e0 - bias) < (e2 - bias)) ? (e0 - bias) : (e2 - bias);
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

/*
 * ovr23_scaff_base_elev @ 53fd:0768 (thunk 20)
 */
static int far ovr23_scaff_base_elev(int rel_col, int width)
{
    int e0, e1, e2, e3;
    int raw0, raw1, raw2, raw3;
    int avg, top_min;

    if (width == 4) {
        e0 = ovr10_proj_elev(rel_col + 1, -1, &raw0);
        e1 = ovr10_proj_elev(rel_col + 1, 0, &raw1);
        e2 = ovr10_proj_elev(rel_col + 2, -1, &raw2);
        e3 = ovr10_proj_elev(rel_col + 2, 0, &raw3);
    } else {
        e0 = ovr10_proj_elev(rel_col, -1, &raw0);
        e1 = ovr10_proj_elev(rel_col, 0, &raw1);
        e2 = ovr10_proj_elev(rel_col + width, -1, &raw2);
        e3 = ovr10_proj_elev(rel_col + width, 0, &raw3);
    }

    avg = (e0 + e1 + e2 + e3) >> 2;
    top_min = (e0 < e2) ? e0 : e2;
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

/*
 * ovr23_draw_3d_overlays @ 53fd:0863 (thunk 00)
 */
void far ovr23_draw_3d_overlays(RectSeg far *clip)
{
    byte drew = 0;
    word i;
    int col, bldg_id, elev, qidx;

    g_anim_dirty = 0;
    for (i = g_proj_row_start[0]; i < g_proj_row_end[0]; i++) {
        col = g_proj_sq_col[i];
        if (col > -3 && col < 2) {
            bldg_id = (int)ovr10_rel_bldg(col, 0);
            if (g_bldg_anim_flags[bldg_id][g_proj_sq_side[i]] != 0) {
                elev = ovr23_bldg_base_elev(col, bldg_id);
                ovr29_draw(col, g_bldg_anim_flags[bldg_id][g_proj_sq_side[i]],
                           g_proj_sq_x1[i], (int)g_proj_y_tbl[0] - elev, clip);
                drew = 1;
            }
            if (g_view_build_slots[col + 2] != -1) {
                if (g_view_build_cont[col + 2] == 0) {
                    qidx = g_view_build_slots[col + 2];
                    elev = ovr23_scaff_base_elev(col, (int)g_build_queue[qidx].pad_07);
                    ovr23_draw_scaffold(g_proj_sq_x1[i], (int)g_proj_y_tbl[0] - elev, qidx, clip);
                    drew = 1;
                } else if (col == -2) {
                    qidx = g_view_build_slots[0];
                    elev = ovr23_scaff_base_elev(-2, (int)g_build_queue[qidx].pad_07);
                    ovr23_draw_scaffold(g_proj_sq_x1[i] - 0x30, (int)g_proj_y_tbl[0] - elev, qidx, clip);
                    drew = 1;
                }
            }
        }
    }
    if (drew) {
        ovr10_draw_foreground(clip);
    }
}

/*
 * ovr23_left_is_wide @ 53fd:0a56 (thunk 21)
 */
static byte far ovr23_left_is_wide(int x, int y)
{
    byte b = g_tile_defs[MAP_OBJ_AT(x - 1, y) * 9];
    return (g_bldg_defs[b].tile_class >= 2) ? 1 : 0;
}

/*
 * ovr23_mark_view_ents_dirty @ 53fd:0aba (thunk 22)
 */
static void far ovr23_mark_view_ents_dirty(int x, int y)
{
    if (g_map_seed_x == y && x >= g_map_seed_y - 2 && x <= g_map_seed_y + 1) {
        g_clear_ents_on_draw = 1;
    }
}

/*
 * ovr23_edge_steep @ 53fd:0af5 (thunk 08)
 */
byte far ovr23_edge_steep(int x, int y, byte dir)
{
    byte b;

    if (!ovr14_tile_passable(x + (int)g_dir_dx[dir], y + (int)g_dir_dy[dir])) {
        return 1;
    }
    switch (dir) {
    case 0:
        b = g_tile_defs[MAP_OBJ_AT(x, y - 1) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 1) != 0) {
            return 1;
        }
        break;
    case 1:
        b = g_tile_defs[MAP_OBJ_AT(x + 1, y) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 2) != 0) {
            return 1;
        }
        break;
    case 2:
        b = g_tile_defs[MAP_OBJ_AT(x, y) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 1) != 0) {
            return 1;
        }
        break;
    case 3:
        b = g_tile_defs[MAP_OBJ_AT(x, y) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 2) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

/*
 * ovr23_edge_has_gate @ 53fd:0cdf (thunk 23)
 */
static byte far ovr23_edge_has_gate(int x, int y, byte dir)
{
    byte b;

    if (!ovr14_tile_passable(x + (int)g_dir_dx[dir], y + (int)g_dir_dy[dir])) {
        return 0;
    }
    switch (dir) {
    case 0:
        b = g_tile_defs[MAP_OBJ_AT(x, y - 1) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 1) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20) != 0) {
            return 1;
        }
        break;
    case 1:
        b = g_tile_defs[MAP_OBJ_AT(x + 1, y) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 2) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20) != 0) {
            return 1;
        }
        break;
    case 2:
        b = g_tile_defs[MAP_OBJ_AT(x, y) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 1) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20) != 0) {
            return 1;
        }
        break;
    case 3:
        b = g_tile_defs[MAP_OBJ_AT(x, y) * 9];
        if (b < 0xf8 && (g_bldg_defs[b].props[2] & 2) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

/*
 * ovr23_update_wall_tile @ 53fd:0f39 (thunk 07)
 */
void far ovr23_update_wall_tile(int x, int y)
{
    byte d;

    if (x < 0 || x >= 0x94 || y < 0 || y >= 0x3c) {
        return;
    }
    MAP_FLAGS_AT(x, y) &= 0xff0fU;
    for (d = 0; d < 4; d++) {
        if (ovr23_edge_steep(x, y, d)) {
            MAP_FLAGS_AT(x, y) |= (word)(0x0010U << d);
        }
        if (ovr23_edge_has_gate(x, y, d)) {
            MAP_FLAGS_AT(x, y) |= (word)(0x0100U << d);
        }
    }
}

/*
 * ovr23_finish_build @ 53fd:1005 (thunk 10)
 */
void far ovr23_finish_build(int x, int y, byte bldg_id, byte reg_idx)
{
    word old_obj, new_obj;
    byte old_bldg;

    old_obj = MAP_OBJ_AT(x, y);
    old_bldg = g_tile_defs[old_obj * 9];
    if ((*(word far *)(g_bldg_defs[old_bldg].props + 5) & 4U) != 0) {
        g_world_state_91e2 = 1;
    }
    new_obj = ovr18_place_bldg(x, y, bldg_id, reg_idx);

    if ((g_bldg_defs[bldg_id].props[2] & 2) == 2) {
        ovr23_mark_view_ents_dirty(x, y);
    }
    if ((g_bldg_defs[bldg_id].props[2] & 0x0f) != 0 ||
        (g_bldg_defs[old_bldg].props[2] & 0x0f) != 0) {
        ovr23_update_wall_tile(x, y);
    }
    if ((g_bldg_defs[old_bldg].props[2] & 1) != 0 ||
        (g_bldg_defs[bldg_id].props[2] & 1) != 0) {
        ovr23_update_wall_tile(x, y + 1);
    }
    if ((g_bldg_defs[bldg_id].props[2] & 2) != 0 ||
        (g_bldg_defs[old_bldg].props[2] & 2) != 0) {
        ovr23_update_wall_tile(x - 1, y);
    }
    if ((g_bldg_defs[bldg_id].props[2] & 3) == 3 ||
        (g_bldg_defs[old_bldg].props[2] & 3) == 3) {
        ovr23_update_wall_tile(x + 1, y);
        ovr23_update_wall_tile(x, y + 1);
    }

    /* Placing a bridge clears water bits on spanned tiles and records flags in tile_def[3] */
    if (g_bldg_defs[bldg_id].field_0c == 2) {
        if ((MAP_FLAGS_AT(x, y + 1) & 3U) != 0) {
            g_tile_defs[new_obj * 9 + 3] |= 4;
            MAP_FLAGS_AT(x, y + 1) &= 0xfffcU;
        }
        if ((g_bldg_defs[bldg_id].props[2] & 4) != 0) {
            if ((MAP_FLAGS_AT(x - 1, y + 1) & 3U) != 0) {
                g_tile_defs[new_obj * 9 + 3] |= 8;
                MAP_FLAGS_AT(x - 1, y + 1) &= 0xfffcU;
                ovr23_update_wall_tile(x - 2, y);
                ovr23_update_wall_tile(x - 1, y - 1);
                ovr23_update_wall_tile(x - 1, y + 1);
            }
            if ((MAP_FLAGS_AT(x + 1, y + 1) & 3U) != 0) {
                g_tile_defs[new_obj * 9 + 3] |= 0x10;
                MAP_FLAGS_AT(x + 1, y + 1) &= 0xfffcU;
                ovr23_update_wall_tile(x + 1, y - 1);
                ovr23_update_wall_tile(x + 1, y + 1);
                ovr23_update_wall_tile(x + 2, y);
            }
        }
        if ((g_bldg_defs[bldg_id].props[2] & 8) != 0) {
            if ((MAP_FLAGS_AT(x, y) & 3U) != 0) {
                g_tile_defs[new_obj * 9 + 3] |= 8;
                MAP_FLAGS_AT(x, y) &= 0xfffcU;
                ovr23_update_wall_tile(x - 1, y - 1);
                ovr23_update_wall_tile(x + 1, y - 1);
                ovr23_update_wall_tile(x, y - 2);
            }
            if ((MAP_FLAGS_AT(x, y + 2) & 3U) != 0) {
                g_tile_defs[new_obj * 9 + 3] |= 0x10;
                MAP_FLAGS_AT(x, y + 2) &= 0xfffcU;
                ovr23_update_wall_tile(x - 1, y + 1);
                ovr23_update_wall_tile(x + 1, y + 1);
                ovr23_update_wall_tile(x, y + 2);
            }
        }
        ovr23_update_wall_tile(x, y);
        ovr23_update_wall_tile(x + 1, y);
        ovr23_update_wall_tile(x - 1, y);
        ovr23_update_wall_tile(x, y - 1);
        ovr23_update_wall_tile(x, y + 1);
    }

    /* Removing a bridge re-floods spanned tiles */
    if (g_bldg_defs[old_bldg].field_0c == 2) {
        ovr23_mark_view_ents_dirty(x, y);
        if ((g_tile_defs[old_obj * 9 + 3] & 4) != 0) {
            ovr23_flood_tile(x, y);
        }
        if (g_bldg_defs[old_bldg].props[2] == 4) {
            if (ovr45_get_tile_bldg(x - 1, y) == 0 &&
                (g_tile_defs[old_obj * 9 + 3] & 8) != 0) {
                ovr23_mark_view_ents_dirty(x - 1, y);
                ovr23_flood_tile(x - 1, y);
                ovr23_update_wall_tile(x - 1, y - 1);
                ovr23_update_wall_tile(x - 1, y + 1);
                ovr23_update_wall_tile(x - 2, y);
            }
            if (ovr45_get_tile_bldg(x + 1, y) == 0 &&
                (g_tile_defs[old_obj * 9 + 3] & 0x10) != 0) {
                ovr23_mark_view_ents_dirty(x + 1, y);
                ovr23_flood_tile(x + 1, y);
                ovr23_update_wall_tile(x + 1, y - 1);
                ovr23_update_wall_tile(x + 1, y + 1);
                ovr23_update_wall_tile(x + 2, y);
            }
        } else if (g_bldg_defs[old_bldg].props[2] == 8) {
            if (ovr45_get_tile_bldg(x, y - 1) == 0 &&
                (g_tile_defs[old_obj * 9 + 3] & 8) != 0) {
                ovr23_mark_view_ents_dirty(x, y - 1);
                ovr23_flood_tile(x, y - 1);
                ovr23_update_wall_tile(x - 1, y - 1);
                ovr23_update_wall_tile(x + 1, y - 1);
                ovr23_update_wall_tile(x, y - 2);
            }
            if (ovr45_get_tile_bldg(x, y + 1) == 0 &&
                (g_tile_defs[old_obj * 9 + 3] & 0x10) != 0) {
                ovr23_mark_view_ents_dirty(x, y + 1);
                ovr23_flood_tile(x, y + 1);
                ovr23_update_wall_tile(x - 1, y + 1);
                ovr23_update_wall_tile(x + 1, y + 1);
                ovr23_update_wall_tile(x, y + 2);
            }
        }
        ovr23_update_wall_tile(x, y);
        ovr23_update_wall_tile(x + 1, y);
        ovr23_update_wall_tile(x - 1, y);
        ovr23_update_wall_tile(x, y - 1);
        ovr23_update_wall_tile(x, y + 1);
    }

    if (g_bldg_defs[bldg_id].props[23] == 0x12 && g_world_state_92c6 < 5U) {
        g_world_arr_92bc[g_world_state_92c6] = new_obj;
        g_world_state_92c6++;
    }
    if (*(int far *)(g_bldg_defs[bldg_id].props + 18) != 0 ||
        *(int far *)(g_bldg_defs[old_bldg].props + 18) != 0) {
        ovr34_clear_command_mode();
    }
}

/*
 * ovr23_cancel_build @ 53fd:1803 (thunk 03)
 */
void far ovr23_cancel_build(int queue_idx)
{
    if ((word)(queue_idx + 1) < g_world_flag_91df) {
        memmove(&g_build_queue[queue_idx],
                &g_build_queue[queue_idx + 1],
                (g_world_flag_91df - (word)queue_idx - 1U) * sizeof(BuildQueueEntry));
    }
    g_world_flag_91df--;
    ovr23_refresh_build_sprites();
}

/*
 * ovr23_start_build @ 53fd:184e (thunk 06)
 */
void far ovr23_start_build(byte bldg_id, int x, int y, void far *dirty_ptr, byte reg_idx, char flag)
{
    word i, evict_idx, oldest_age;
    int existing;
    byte old_bldg, old_h, old_w;
    BuildQueueEntry far *q;
    byte far *dirty = (byte far *)dirty_ptr;

    for (i = 0; i < (word)g_bldg_defs[bldg_id].tile_class; i++) {
        existing = ovr23_find_build_at(x + (int)i, y);
        if (existing >= 0) {
            ovr23_cancel_build(existing);
        }
    }

    if (ovr23_left_is_wide(x, y)) {
        ovr23_finish_build(x - 1, y, 0, reg_idx);
        if (ovr22_reveal_tile((byte)(x - 1), (byte)y)) {
            *dirty = 1;
        }
    }

    for (i = 1; i < (word)g_bldg_defs[bldg_id].tile_class; i++) {
        ovr23_finish_build(x + (int)i, y, 0, reg_idx);
        if (ovr22_reveal_tile((byte)(x + (int)i), (byte)y)) {
            *dirty = 1;
        }
    }

    if (REG_PTR(reg_idx)[0x3f] != 0) {
        ovr23_finish_build(x, y, bldg_id, reg_idx);
        if (ovr22_reveal_tile((byte)x, (byte)y)) {
            *dirty = 1;
        }
        return;
    }

    if (g_world_flag_91df >= 50U) {
        oldest_age = 0;
        evict_idx = 0xffffU;
        for (i = 0; i < g_world_flag_91df; i++) {
            q = &g_build_queue[i];
            if (!ovr22_reveal_tile((byte)q->x, (byte)q->y) &&
                (word)(g_world_state_9067 - *(word far *)q->pad_0f) >= oldest_age) {
                oldest_age = (word)(g_world_state_9067 - *(word far *)q->pad_0f);
                evict_idx = i;
            }
        }
        if (evict_idx == 0xffffU) {
            for (i = 0; i < g_world_flag_91df; i++) {
                q = &g_build_queue[i];
                if ((word)(g_world_state_9067 - *(word far *)q->pad_0f) >= oldest_age) {
                    oldest_age = (word)(g_world_state_9067 - *(word far *)q->pad_0f);
                    evict_idx = i;
                }
            }
        }
        if (evict_idx == 0xffffU) {
            return;
        }
        if (evict_idx + 1U < g_world_flag_91df) {
            memmove(&g_build_queue[evict_idx],
                    &g_build_queue[evict_idx + 1U],
                    (g_world_flag_91df - evict_idx - 1U) * sizeof(BuildQueueEntry));
        }
        g_world_flag_91df--;
    }

    q = &g_build_queue[g_world_flag_91df];
    memset(q, 0, sizeof(BuildQueueEntry));
    q->bldg_id = bldg_id;
    q->x = x;
    q->y = y;
    q->region_idx = reg_idx;

    if (!ovr23_left_is_wide(x, y)) {
        old_bldg = g_tile_defs[MAP_OBJ_AT(x, y) * 9];
    } else {
        old_bldg = g_tile_defs[MAP_OBJ_AT(x - 1, y) * 9];
    }
    old_h = g_bldg_defs[old_bldg].props[1];
    old_w = g_bldg_defs[old_bldg].tile_class;
    if (old_h == 0) {
        old_h = 1;
    }
    if (old_h < g_bldg_defs[bldg_id].props[0]) {
        q->max_frames = g_bldg_defs[bldg_id].props[0];
    } else {
        q->max_frames = old_h;
    }

    *(word far *)q->pad_0f = g_world_state_9067;
    q->timer = 0;
    q->pad_0a[2] = ovr23_calc_build_time(g_bldg_defs[bldg_id].props[4], reg_idx, (int)g_world_flag_91df);
    if (q->pad_0a[2] == 0) {
        q->pad_0a[2] = 1;
    }

    if (bldg_id == 0) {
        if (ovr23_left_is_wide(x, y)) {
            q->x--;
        }
        q->pad_07 = old_w;
        if (flag == 1) {
            q->state = 1;
        } else {
            q->pad_0a[2] = (byte)flag;
            q->state = 0;
        }
        q->pad_0a[3] |= 3;
    } else {
        q->pad_07 = g_bldg_defs[bldg_id].tile_class;
        if (flag != 0) {
            ovr23_finish_build(x, y, 0, reg_idx);
            if (ovr22_reveal_tile((byte)x, (byte)y)) {
                *dirty = 1;
            }
        }
        q->state = 0;
    }

    q->frame = 0;
    q->pad_0a[1] = q->pad_0a[2];
    i = g_world_flag_91df;
    g_world_flag_91df++;
    ovr23_check_site_enemy((int)i);
    ovr23_refresh_build_sprites();
}

/*
 * ovr23_queue_build @ 53fd:1e87 (thunk 02)
 */
void far ovr23_queue_build(byte bldg_id, int x, int y, void far *dirty_ptr, byte reg_idx)
{
    ovr23_start_build(bldg_id, x, y, dirty_ptr, reg_idx, 1);
}

/*
 * ovr23_draw_scaffold_wide @ 53fd:1ea9 (thunk 24)
 */
static void far ovr23_draw_scaffold_wide(int sx, int sy, int qidx, RectSeg far *clip)
{
    BuildQueueEntry far *q = &g_build_queue[qidx];
    word stories = q->max_frames;
    word timer = q->timer;
    byte state = q->state;
    byte frame = q->frame;
    int bx, by, ny, floor_idx;
    void far *spr;
    word idx;

    if ((word)frame < stories) {
        stories = (word)frame + 1U;
    }
    bx = sx - 1;
    by = sy - (int)stories * 0x26 - 0x32;

    for (floor_idx = (int)stories - 1; floor_idx >= 0; floor_idx--) {
        ny = by + 0x26;
        if (state != 2 && timer <= 19U) {
            if ((int)stories - 1 == floor_idx && timer < 15U) {
                spr = g_ui_strip_8aa9[timer];
            } else {
                spr = g_ui_strip_8aa9[14];
            }
            ovr06_blit(spr, bx, ny, clip, 0x10, 0);
        } else if (state >= 2) {
            if (timer < 9U) {
                spr = g_ui_strip_8aa9[timer + 14U];
            } else {
                spr = g_ui_strip_8aa9[23];
            }
            ovr06_blit(spr, bx, ny, clip, 0x10, 0);
        } else {
            if (floor_idx == 0 && ((timer - (word)bx) & 0x3fU) < 0x20U) {
                spr = g_ui_strip_8a29[(timer - (word)bx) & 0x3fU];
            } else {
                spr = g_ui_strip_8aa9[14];
            }
            if (floor_idx == 0) {
                ovr06_blit(g_ui_strip_919e[(timer + (word)g_map_seed_x) % 14U],
                           sx + 0x0e, by + 0x8b, clip, 0x10, 1);
            }
            ovr06_blit(spr, bx, ny, clip, 0x10, 0);

            idx = (timer + (word)floor_idx + (word)g_map_seed_x + (word)bx) & 0x1fU;
            if (idx < 17U) {
                ovr06_blit(g_ui_strip_915a[idx],
                           bx + ((int)((word)g_noise_lut[(((timer + (word)floor_idx + (word)g_map_seed_x + (word)bx) >> 5) + (word)floor_idx + (word)g_map_seed_x) & 0xffU] * 0x50U) / 0x100),
                           by + 0x66, clip, 0x10, 0);
            }
            idx = ((timer + (word)floor_idx) - (word)g_map_seed_x - (word)bx) & 0x0fU;
            if (idx < 7U) {
                ovr06_blit(g_ui_strip_913e[idx],
                           bx + ((int)((word)g_noise_lut[((((timer + (word)floor_idx - (word)g_map_seed_x - (word)bx) >> 4) + (word)floor_idx - (word)g_map_seed_x) + 0x0eU) & 0xffU] * 0x50U) / 0x100),
                           by + 0x66, clip, 0x10, 0);
            }
            ovr06_blit(g_ui_strip_9122[(timer + 5U) % 7U], sx + 9,    by + 0x62, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[timer % 7U],        sx + 0x0d, by + 0x62, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[(timer + 2U) % 7U], sx + 0x31, by + 0x62, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[(timer + 3U) & 7U], sx + 0x45, by + 0x62, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[timer & 7U],        sx + 0x3b, by + 0x62, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        sx + 0x27, by + 0x62, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        sx + 0x3f, by + 0x62, clip, 0x10, 0);
        }
        by = ny;
    }
}

/*
 * ovr23_draw_scaffold @ 53fd:23d8 (thunk 18)
 */
static void far ovr23_draw_scaffold(int sx, int sy, int qidx, RectSeg far *clip)
{
    BuildQueueEntry far *q = &g_build_queue[qidx];
    byte w = q->pad_07;
    word stories, timer, idx;
    byte state, frame;
    int bx, by, ny, floor_idx;
    void far *spr;

    if (w >= 2) {
        ovr23_draw_scaffold_wide(sx, sy + 10, qidx, clip);
        if (w > 2) {
            ovr23_draw_scaffold_wide(sx + 0x5e, sy + 10, qidx, clip);
        }
        return;
    }

    stories = q->max_frames;
    timer = q->timer;
    state = q->state;
    frame = q->frame;
    if ((word)frame < stories) {
        stories = (word)frame + 1U;
    }
    bx = sx - 1;
    by = sy - (int)stories * 0x13 + 0x2a;

    for (floor_idx = (int)stories - 1; floor_idx >= 0; floor_idx--) {
        ny = by + 0x13;
        if (state != 2 && timer <= 19U) {
            if ((int)stories - 1 == floor_idx && timer < 13U) {
                spr = g_ui_strip_8b09[timer];
            } else {
                spr = g_ui_strip_8b09[12];
            }
            ovr06_blit(spr, bx, ny, clip, 0x10, 0);
        } else if (state >= 2) {
            if (timer < 10U) {
                spr = g_ui_strip_8b09[timer + 12U];
            } else {
                spr = g_ui_strip_8b09[22];
            }
            ovr06_blit(spr, bx, ny, clip, 0x10, 0);
        } else {
            if (floor_idx == 0) {
                ovr06_blit(g_ui_strip_919e[(timer + (word)g_map_seed_x) % 14U],
                           sx + 0x0e, by + 0x22, clip, 0x10, 1);
            }
            ovr06_blit(g_ui_strip_8b09[12], bx, ny, clip, 0x10, 0);

            idx = (timer + (word)floor_idx + (word)g_map_seed_x + (word)bx) & 0x1fU;
            if (idx < 17U) {
                ovr06_blit(g_ui_strip_915a[idx],
                           bx + ((int)((word)g_noise_lut[(((timer + (word)floor_idx + (word)g_map_seed_x + (word)bx) >> 5) + (word)floor_idx + (word)g_map_seed_x) & 0xffU] * 0x25U) >> 8) + 3,
                           by + 0x10, clip, 0x10, 0);
            }
            idx = ((timer + (word)floor_idx) - (word)g_map_seed_x - (word)bx) & 0x0fU;
            if (idx < 7U) {
                ovr06_blit(g_ui_strip_913e[idx],
                           bx + ((int)((word)g_noise_lut[((((timer + (word)floor_idx - (word)g_map_seed_x - (word)bx) >> 4) + (word)floor_idx - (word)g_map_seed_x) + 0x0eU) & 0xffU] * 0x25U) >> 8) + 3,
                           by + 0x10, clip, 0x10, 0);
            }
            ovr06_blit(g_ui_strip_9122[(timer + 5U) % 7U], sx + 4,    by + 0x0d, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[timer % 7U],        sx + 6,    by + 0x0d, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[(timer + 2U) % 7U], sx + 0x18, by + 0x0d, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[(timer + 3U) & 7U], sx + 0x22, by + 0x0d, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[timer & 7U],        sx + 0x1d, by + 0x0d, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        sx + 0x13, by + 0x0d, clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        sx + 0x1f, by + 0x0d, clip, 0x10, 0);
        }
        by = ny;
    }
}

/*
 * ovr23_find_build_at @ 53fd:2937 (thunk 05)
 */
int far ovr23_find_build_at(int x, int y)
{
    word i;
    BuildQueueEntry far *q;

    for (i = 0; i < g_world_flag_91df; i++) {
        q = &g_build_queue[i];
        if (q->y == y && x >= q->x && x <= q->x + (int)q->pad_07 - 1) {
            return (int)i;
        }
    }
    return -1;
}

/*
 * ovr23_check_site_enemy @ 53fd:29a2 (thunk 16)
 */
static void far ovr23_check_site_enemy(int qidx)
{
    BuildQueueEntry far *q = &g_build_queue[qidx];
    byte reg_idx = q->region_idx;
    byte side;
    int sx, sy;
    word mask = 0;
    byte k;

    if (REG_PTR(reg_idx)[0x3f] != 0) {
        return;
    }
    sx = ovr24_tile_to_map_x(q->x);
    sy = q->y;
    side = REG_PTR(reg_idx)[0x3f];
    for (k = 0; k < 4; k++) {
        mask |= (MAP_FLAGS_AT(sx + (int)k - 2, sy) & 0x3000U);
    }

    if ((q->pad_0a[3] & 3) == 1 &&
        mask == (word)(0x1000U << (side ^ 1)) &&
        !ovr24_has_defenders_in_view(sx, sy, side)) {
        if (ovr23_tile_in_view(sx, sy)) {
            ovr02_show_msg_vga("Construction abandoned.");
        }
        if ((word)(qidx + 1) < g_world_flag_91df) {
            memmove(&g_build_queue[qidx],
                    &g_build_queue[qidx + 1],
                    (g_world_flag_91df - (word)qidx - 1U) * sizeof(BuildQueueEntry));
        }
        g_world_flag_91df--;
        ovr23_refresh_build_sprites();
    } else if ((q->pad_0a[3] & 1) == 0 &&
               (mask & (word)(0x1000U << side)) != 0) {
        q->pad_0a[3] |= 1;
    }
}

/*
 * ovr23_update_build_state @ 53fd:2b82 (thunk 09)
 */
void far ovr23_update_build_state(void)
{
    int i;

    for (i = (int)g_world_flag_91df - 1; i >= 0; i--) {
        ovr23_check_site_enemy(i);
    }
}

/*
 * ovr23_check_build_special @ 53fd:2b9e (thunk 11)
 */
byte far ovr23_check_build_special(int x, int y, byte bldg_id, byte reg_idx)
{
    byte prop = g_bldg_defs[bldg_id].props[2];
    byte nb;

    if (prop == 0) {
        return 0;
    }
    if (prop == 1) {
        nb = ovr45_get_tile_bldg(x, y - 1);
        if (g_bldg_defs[nb].props[2] == 2) {
            ovr23_finish_build(x, y, (byte)(bldg_id + 2), reg_idx);
        } else {
            ovr23_finish_build(x, y, bldg_id, reg_idx);
        }
        nb = ovr45_get_tile_bldg(x - 1, y);
        if (g_bldg_defs[nb].props[2] == 2) {
            ovr23_finish_build(x - 1, y, (byte)(nb + 1), reg_idx);
        }
        return 1;
    }
    if (prop == 2) {
        nb = ovr45_get_tile_bldg(x + 1, y);
        if (g_bldg_defs[nb].props[2] == 1) {
            ovr23_finish_build(x, y, (byte)(bldg_id + 1), reg_idx);
        } else {
            ovr23_finish_build(x, y, bldg_id, reg_idx);
        }
        nb = ovr45_get_tile_bldg(x, y + 1);
        if (g_bldg_defs[nb].props[2] == 1) {
            ovr23_finish_build(x, y + 1, (byte)(nb + 2), reg_idx);
        }
        return 1;
    }
    if (prop == 0x21) {
        nb = ovr45_get_tile_bldg(x - 1, y);
        if (g_bldg_defs[nb].props[2] == 2) {
            ovr23_finish_build(x - 1, y, (byte)(nb + 1), reg_idx);
        }
        return 0;
    }
    if (prop == 0x22) {
        nb = ovr45_get_tile_bldg(x, y + 1);
        if (g_bldg_defs[nb].props[2] == 1) {
            ovr23_finish_build(x, y + 1, (byte)(nb + 2), reg_idx);
        }
        return 0;
    }
    return 0;
}

/*
 * ovr23_tile_region_owner @ 53fd:2da3 (thunk 13)
 * Finds a dry tile X in the 4-tile sector containing (x, y), or returns -1 if all water.
 */
int far ovr23_tile_region_owner(int x, int y)
{
    int sx, i;

    if ((MAP_FLAGS_AT(x, y + 1) & 3U) != 0) {
        sx = ovr24_tile_to_map_x(x);
        for (i = 0; i < 4; i++) {
            if ((MAP_FLAGS_AT(sx + i - 2, y + 1) & 3U) == 0) {
                return sx + i - 2;
            }
        }
        return -1;
    }
    return x;
}

/*
 * ovr23_wrap_map_x @ 53fd:2e2b (thunk 14)
 */
int far ovr23_wrap_map_x(int x, int y)
{
    int dry_x = ovr23_tile_region_owner(x, y);
    if (dry_x < 0) {
        return x;
    }
    return dry_x;
}

/*
 * ovr23_flood_tile @ 53fd:2e4c (thunk 17)
 */
static void far ovr23_flood_tile(int x, int y)
{
    int i, dry_x;
    byte uid;
    byte far *u;
    char name_buf[80];
    char msg_buf[80];

    MAP_FLAGS_AT(x, y + 1) |= 3U;
    for (i = (int)g_unit_count - 1; i >= 0; i--) {
        u = UNIT_PTR(i);
        if (*(int far *)(u + 0) == x && *(int far *)(u + 2) == y) {
            dry_x = ovr23_tile_region_owner(x, y);
            if (dry_x < 0) {
                uid = u[0x0d];
                if (g_unit_defs[uid].stats[0] == 0) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf,
                            "%s unit drowns.  (%d, %d)",
                            ovr15_format_lord_name(name_buf, g_unit_defs[uid].name),
                            x, y),
                        VGA_SEG);
                }
                ovr15_remove_unit((word)i);
            } else {
                *(int far *)(u + 0) = dry_x;
            }
        }
    }
}

/*
 * ovr23_calc_build_time @ 53fd:2f90 (thunk 15)
 */
static byte far ovr23_calc_build_time(byte base_time, byte reg_idx, int qidx)
{
    byte res = base_time;
    byte tiers[3];
    word i;
    BuildQueueEntry far *q;

    memset(tiers, 0, 3);
    for (i = 0; i < g_world_flag_91df; i++) {
        q = &g_build_queue[i];
        if (q->region_idx == reg_idx) {
            if ((q->pad_0a[3] & 4) != 0) tiers[0]++;
            if ((q->pad_0a[3] & 8) != 0) tiers[1]++;
            if ((q->pad_0a[3] & 0x10) != 0) tiers[2]++;
        }
    }

    q = &g_build_queue[qidx];
    if (tiers[2] < REG_PTR(reg_idx)[0x9c]) {
        res = (byte)(((long)base_time * 7L) / 10L);
        q->pad_0a[3] |= 0x10;
    } else if (tiers[1] < REG_PTR(reg_idx)[0x9b]) {
        /* Authentic 1993 quirk: (base_time * 8) / 100 instead of / 10 */
        res = (byte)(((word)base_time << 3) / 100U);
        q->pad_0a[3] |= 8;
    } else if (tiers[0] < REG_PTR(reg_idx)[0x9a]) {
        res = (byte)(((long)base_time * 9L) / 10L);
        q->pad_0a[3] |= 4;
    }
    return res;
}
