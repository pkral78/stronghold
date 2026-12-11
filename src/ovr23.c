/*
 * OVR_23: Construction queue, 3D scaffolding, walls, bridges & flooding
 */
#include <string.h>
#include "strong.h"
#include "globals.h"

#define UNIT_PTR(i) ((u8 *)g_units + (u32)(u16)(i) * 0x37U)
#define REG_PTR(r)  ((u8 *)g_temp_allocs[(r)])

#define MAP_FLAGS_AT(x, y) (g_map_flags[(i32)(y) * 148 + (x)])
#define MAP_OBJ_AT(x, y)   (g_map_objs[(i32)(x) * 60 + (y)])

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static void write_u16_le(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)(v >> 8);
}

static void write_i16_le(u8 *p, i16 v)
{
    write_u16_le(p, (u16)v);
}

static i16  ovr23_bldg_base_elev(i16 rel_col, i16 bldg_id);
static i16  ovr23_scaff_base_elev(i16 rel_col, i16 width);
static u8   ovr23_left_is_wide(i16 x, i16 y);
static void ovr23_mark_view_ents_dirty(i16 x, i16 y);
static u8   ovr23_edge_has_gate(i16 x, i16 y, u8 dir);
static void ovr23_draw_scaffold_wide(i16 sx, i16 sy, i16 qidx, RectBuf *clip);
static void ovr23_draw_scaffold(i16 sx, i16 sy, i16 qidx, RectBuf *clip);
static void ovr23_check_site_enemy(i16 qidx);
static void ovr23_flood_tile(i16 x, i16 y);
static u8   ovr23_calc_build_time(u8 base_time, u8 reg_idx, i16 qidx);

void ovr23_refresh_build_sprites(void)
{
    u16 mask = 0;
    i16 sx, i, k, rel;
    u16 qidx;
    u8 w;
    BuildQueueEntry *q;

    sx = ovr24_tile_to_map_x(g_map_seed_y);
    for (i = 0; i < 4; i++) {
        mask |= (MAP_FLAGS_AT((i16)(sx + i - 2), g_map_seed_x) & 0x3000U);
    }

    g_proj_active_91d6 = 0;
    memset(g_view_build_slots, 0xFF, sizeof(g_view_build_slots));
    memset(g_view_build_cont, 0, sizeof(g_view_build_cont));

    for (qidx = 0; qidx < g_world_flag_91df; qidx++) {
        q = &g_build_queue[qidx];
        if (q->y == g_map_seed_x && (q->pad_0a[3] & 1U) != 0) {
            w = q->pad_07;
            rel = (i16)(q->x - (g_map_seed_y - 2));
            if (rel + (i16)w > 0 && rel < 4) {
                if (q->timer > 20000U) {
                    q->timer = 3;
                }
                for (k = 0; k < (i16)w; k++) {
                    if (rel + k >= 0 && rel + k < 4) {
                        g_view_build_slots[rel + k] = (i16)qidx;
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
            u8 min_lvl = 0xFF;
            u8 cnt_86 = 0;
            i16 total_w = 0;
            u8 bldg_id, owner;
            u16 obj;
            i8 amb;

            for (i = -2; i <= 1; i++) {
                obj = ovr45_get_tile_obj((i16)(g_map_seed_y + i), g_map_seed_x);
                bldg_id = ovr45_get_tile_bldg((i16)(g_map_seed_y + i), g_map_seed_x);
                owner = g_tile_defs[(u32)obj * 9U + 2U];
                if (obj >= 0xF8U && owner != 0xFFU &&
                    REG_PTR(owner)[0x3F] == 0 &&
                    g_tile_defs[(u32)obj * 9U + 1U] <= min_lvl) {
                    min_lvl = g_tile_defs[(u32)obj * 9U + 1U];
                }
                if (owner != 0xFFU && REG_PTR(owner)[0x3F] == 0) {
                    total_w = (i16)(total_w + (i16)g_bldg_defs[bldg_id].tile_class);
                }
                amb = (i8)g_bldg_defs[bldg_id].props[22];
                if (g_tile_defs[(u32)obj * 9U + 1U] > 5 && amb == (i8)0x86) {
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

            if (mask == 0x1000U && g_dig_loop_track == -1 && min_lvl != 0xFFU) {
                if (min_lvl < 5) {
                    g_dig_loop_track = 'a';
                } else if (total_w >= 3) {
                    g_dig_loop_track = '^';
                }
            }

            if (g_dig_loop_track == -1) {
                switch (ovr10_tile_slope_class(g_map_seed_y, (i16)(g_map_seed_x + 1))) {
                case 0:
                    g_dig_loop_track = (i8)0x80;
                    break;
                case 1:
                    g_dig_loop_track = (i8)0x83;
                    break;
                case 2:
                    if (g_cur_season == 2) {
                        g_dig_loop_track = 0x7A;
                    } else {
                        g_dig_loop_track = 0x76;
                    }
                    break;
                case 3:
                    if (g_cur_season == 2) {
                        g_dig_loop_track = 0x7A;
                    } else {
                        g_dig_loop_track = 0x7D;
                    }
                    break;
                case 4:
                    g_dig_loop_track = 0x7A;
                    break;
                }
            }
        }
    }
}

u8 ovr23_advance_build_at(i16 x, i16 y, u8 side)
{
    i16 sx = ovr24_tile_to_map_x(x);
    u8 found = 0;
    u16 i;
    BuildQueueEntry *q;

    for (i = 0; i < g_world_flag_91df; i++) {
        q = &g_build_queue[i];
        if (q->y == y &&
            (u16)q->x <= (u16)(sx + 1) &&
            (u16)(sx - 2) <= (u16)(q->x + (i16)q->pad_07 - 1)) {
            if (q->region_idx != 0xFFU && REG_PTR(q->region_idx)[0x3F] == side) {
                write_u16_le(q->pad_0f, g_world_state_9067);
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

u8 ovr23_tile_in_view(i16 x, i16 y)
{
    if (ovr24_tile_to_map_x(x) == ovr24_tile_to_map_x(g_map_seed_y) &&
        g_map_seed_x == y) {
        return 1;
    }
    return 0;
}

static i16 ovr23_bldg_base_elev(i16 rel_col, i16 bldg_id)
{
    i16 e0, e1, e2, e3;
    i16 raw0, raw1, raw2, raw3;
    i16 avg, top_min, bias;

    e0 = ovr10_proj_elev(rel_col, -1, &raw0);
    e1 = ovr10_proj_elev(rel_col, 0, &raw1);
    if (g_bldg_defs[bldg_id].tile_class < 2) {
        e2 = ovr10_proj_elev((i16)(rel_col + 1), -1, &raw2);
        e3 = ovr10_proj_elev((i16)(rel_col + 1), 0, &raw3);
    } else if (g_bldg_defs[bldg_id].tile_class < 3) {
        e2 = ovr10_proj_elev((i16)(rel_col + 2), -1, &raw2);
        e3 = ovr10_proj_elev((i16)(rel_col + 2), 0, &raw3);
    } else {
        e2 = ovr10_proj_elev((i16)(rel_col + 4), -1, &raw2);
        e3 = ovr10_proj_elev((i16)(rel_col + 4), 0, &raw3);
    }

    bias = (i16)g_bldg_y_bias[0];
    avg = (i16)((e0 + e1 + e2 + e3) >> 2);
    top_min = ((e0 - bias) < (e2 - bias)) ? (i16)(e0 - bias) : (i16)(e2 - bias);
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

static i16 ovr23_scaff_base_elev(i16 rel_col, i16 width)
{
    i16 e0, e1, e2, e3;
    i16 raw0, raw1, raw2, raw3;
    i16 avg, top_min;

    if (width == 4) {
        e0 = ovr10_proj_elev((i16)(rel_col + 1), -1, &raw0);
        e1 = ovr10_proj_elev((i16)(rel_col + 1), 0, &raw1);
        e2 = ovr10_proj_elev((i16)(rel_col + 2), -1, &raw2);
        e3 = ovr10_proj_elev((i16)(rel_col + 2), 0, &raw3);
    } else {
        e0 = ovr10_proj_elev(rel_col, -1, &raw0);
        e1 = ovr10_proj_elev(rel_col, 0, &raw1);
        e2 = ovr10_proj_elev((i16)(rel_col + width), -1, &raw2);
        e3 = ovr10_proj_elev((i16)(rel_col + width), 0, &raw3);
    }

    avg = (i16)((e0 + e1 + e2 + e3) >> 2);
    top_min = (e0 < e2) ? e0 : e2;
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

void ovr23_draw_3d_overlays(RectBuf *clip)
{
    u8 drew = 0;
    u16 i;
    i16 col, bldg_id, elev, qidx;

    g_anim_dirty = 0;
    for (i = g_proj_row_start[0]; i < g_proj_row_end[0]; i++) {
        col = g_proj_sq_col[i];
        if (col > -3 && col < 2) {
            bldg_id = (i16)ovr10_rel_bldg(col, 0);
            if (g_bldg_anim_flags[bldg_id][g_proj_sq_side[i]] != 0) {
                elev = ovr23_bldg_base_elev(col, bldg_id);
                ovr29_draw(col, g_bldg_anim_flags[bldg_id][g_proj_sq_side[i]],
                           g_proj_sq_x1[i], (i16)((i16)g_proj_y_tbl[0] - elev), clip);
                drew = 1;
            }
            if (g_view_build_slots[col + 2] != -1) {
                if (g_view_build_cont[col + 2] == 0) {
                    qidx = g_view_build_slots[col + 2];
                    elev = ovr23_scaff_base_elev(col, (i16)g_build_queue[qidx].pad_07);
                    ovr23_draw_scaffold(g_proj_sq_x1[i], (i16)((i16)g_proj_y_tbl[0] - elev), qidx, clip);
                    drew = 1;
                } else if (col == -2) {
                    qidx = g_view_build_slots[0];
                    elev = ovr23_scaff_base_elev(-2, (i16)g_build_queue[qidx].pad_07);
                    ovr23_draw_scaffold((i16)(g_proj_sq_x1[i] - 0x30), (i16)((i16)g_proj_y_tbl[0] - elev), qidx, clip);
                    drew = 1;
                }
            }
        }
    }
    if (drew) {
        ovr10_draw_foreground(clip);
    }
}

static u8 ovr23_left_is_wide(i16 x, i16 y)
{
    u8 b = g_tile_defs[(u32)MAP_OBJ_AT((i16)(x - 1), y) * 9U];
    return (g_bldg_defs[b].tile_class >= 2) ? 1 : 0;
}

static void ovr23_mark_view_ents_dirty(i16 x, i16 y)
{
    if (g_map_seed_x == y && x >= g_map_seed_y - 2 && x <= g_map_seed_y + 1) {
        g_clear_ents_on_draw = 1;
    }
}

u8 ovr23_edge_steep(i16 x, i16 y, u8 dir)
{
    u8 b;

    if (!ovr14_tile_passable((i16)(x + (i16)g_dir_dx[dir]), (i16)(y + (i16)g_dir_dy[dir]))) {
        return 1;
    }
    switch (dir) {
    case 0:
        b = g_tile_defs[(u32)MAP_OBJ_AT(x, (i16)(y - 1)) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 1U) != 0) {
            return 1;
        }
        break;
    case 1:
        b = g_tile_defs[(u32)MAP_OBJ_AT((i16)(x + 1), y) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 2U) != 0) {
            return 1;
        }
        break;
    case 2:
        b = g_tile_defs[(u32)MAP_OBJ_AT(x, y) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 1U) != 0) {
            return 1;
        }
        break;
    case 3:
        b = g_tile_defs[(u32)MAP_OBJ_AT(x, y) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 2U) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

static u8 ovr23_edge_has_gate(i16 x, i16 y, u8 dir)
{
    u8 b;

    if (!ovr14_tile_passable((i16)(x + (i16)g_dir_dx[dir]), (i16)(y + (i16)g_dir_dy[dir]))) {
        return 0;
    }
    switch (dir) {
    case 0:
        b = g_tile_defs[(u32)MAP_OBJ_AT(x, (i16)(y - 1)) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 1U) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20U) != 0) {
            return 1;
        }
        break;
    case 1:
        b = g_tile_defs[(u32)MAP_OBJ_AT((i16)(x + 1), y) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 2U) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20U) != 0) {
            return 1;
        }
        break;
    case 2:
        b = g_tile_defs[(u32)MAP_OBJ_AT(x, y) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 1U) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20U) != 0) {
            return 1;
        }
        break;
    case 3:
        b = g_tile_defs[(u32)MAP_OBJ_AT(x, y) * 9U];
        if (b < 0xF8U && (g_bldg_defs[b].props[2] & 2U) != 0 &&
            (g_bldg_defs[b].props[2] & 0x20U) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

void ovr23_update_wall_tile(i16 x, i16 y)
{
    u8 d;

    if (x < 0 || x >= 0x94 || y < 0 || y >= 0x3C) {
        return;
    }
    MAP_FLAGS_AT(x, y) &= 0xFF0FU;
    for (d = 0; d < 4; d++) {
        if (ovr23_edge_steep(x, y, d)) {
            MAP_FLAGS_AT(x, y) |= (u16)(0x0010U << d);
        }
        if (ovr23_edge_has_gate(x, y, d)) {
            MAP_FLAGS_AT(x, y) |= (u16)(0x0100U << d);
        }
    }
}

void ovr23_finish_build(i16 x, i16 y, u8 bldg_id, u8 reg_idx)
{
    u16 old_obj, new_obj;
    u8 old_bldg;

    old_obj = MAP_OBJ_AT(x, y);
    old_bldg = g_tile_defs[(u32)old_obj * 9U];
    if ((read_u16_le(g_bldg_defs[old_bldg].props + 5) & 4U) != 0) {
        g_world_state_91e2 = 1;
    }
    new_obj = ovr18_place_bldg(x, y, bldg_id, reg_idx);

    if ((g_bldg_defs[bldg_id].props[2] & 2U) == 2U) {
        ovr23_mark_view_ents_dirty(x, y);
    }
    if ((g_bldg_defs[bldg_id].props[2] & 0x0FU) != 0 ||
        (g_bldg_defs[old_bldg].props[2] & 0x0FU) != 0) {
        ovr23_update_wall_tile(x, y);
    }
    if ((g_bldg_defs[old_bldg].props[2] & 1U) != 0 ||
        (g_bldg_defs[bldg_id].props[2] & 1U) != 0) {
        ovr23_update_wall_tile(x, (i16)(y + 1));
    }
    if ((g_bldg_defs[bldg_id].props[2] & 2U) != 0 ||
        (g_bldg_defs[old_bldg].props[2] & 2U) != 0) {
        ovr23_update_wall_tile((i16)(x - 1), y);
    }
    if ((g_bldg_defs[bldg_id].props[2] & 3U) == 3U ||
        (g_bldg_defs[old_bldg].props[2] & 3U) == 3U) {
        ovr23_update_wall_tile((i16)(x + 1), y);
        ovr23_update_wall_tile(x, (i16)(y + 1));
    }

    /* Placing a bridge clears water bits on spanned tiles and records flags in tile_def[3] */
    if (g_bldg_defs[bldg_id].field_0c == 2) {
        if ((MAP_FLAGS_AT(x, (i16)(y + 1)) & 3U) != 0) {
            g_tile_defs[(u32)new_obj * 9U + 3U] |= 4U;
            MAP_FLAGS_AT(x, (i16)(y + 1)) &= 0xFFFCU;
        }
        if ((g_bldg_defs[bldg_id].props[2] & 4U) != 0) {
            if ((MAP_FLAGS_AT((i16)(x - 1), (i16)(y + 1)) & 3U) != 0) {
                g_tile_defs[(u32)new_obj * 9U + 3U] |= 8U;
                MAP_FLAGS_AT((i16)(x - 1), (i16)(y + 1)) &= 0xFFFCU;
                ovr23_update_wall_tile((i16)(x - 2), y);
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y - 1));
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y + 1));
            }
            if ((MAP_FLAGS_AT((i16)(x + 1), (i16)(y + 1)) & 3U) != 0) {
                g_tile_defs[(u32)new_obj * 9U + 3U] |= 0x10U;
                MAP_FLAGS_AT((i16)(x + 1), (i16)(y + 1)) &= 0xFFFCU;
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y - 1));
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y + 1));
                ovr23_update_wall_tile((i16)(x + 2), y);
            }
        }
        if ((g_bldg_defs[bldg_id].props[2] & 8U) != 0) {
            if ((MAP_FLAGS_AT(x, y) & 3U) != 0) {
                g_tile_defs[(u32)new_obj * 9U + 3U] |= 8U;
                MAP_FLAGS_AT(x, y) &= 0xFFFCU;
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y - 1));
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y - 1));
                ovr23_update_wall_tile(x, (i16)(y - 2));
            }
            if ((MAP_FLAGS_AT(x, (i16)(y + 2)) & 3U) != 0) {
                g_tile_defs[(u32)new_obj * 9U + 3U] |= 0x10U;
                MAP_FLAGS_AT(x, (i16)(y + 2)) &= 0xFFFCU;
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y + 1));
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y + 1));
                ovr23_update_wall_tile(x, (i16)(y + 2));
            }
        }
        ovr23_update_wall_tile(x, y);
        ovr23_update_wall_tile((i16)(x + 1), y);
        ovr23_update_wall_tile((i16)(x - 1), y);
        ovr23_update_wall_tile(x, (i16)(y - 1));
        ovr23_update_wall_tile(x, (i16)(y + 1));
    }

    /* Removing a bridge re-floods spanned tiles */
    if (g_bldg_defs[old_bldg].field_0c == 2) {
        ovr23_mark_view_ents_dirty(x, y);
        if ((g_tile_defs[(u32)old_obj * 9U + 3U] & 4U) != 0) {
            ovr23_flood_tile(x, y);
        }
        if (g_bldg_defs[old_bldg].props[2] == 4) {
            if (ovr45_get_tile_bldg((i16)(x - 1), y) == 0 &&
                (g_tile_defs[(u32)old_obj * 9U + 3U] & 8U) != 0) {
                ovr23_mark_view_ents_dirty((i16)(x - 1), y);
                ovr23_flood_tile((i16)(x - 1), y);
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y - 1));
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y + 1));
                ovr23_update_wall_tile((i16)(x - 2), y);
            }
            if (ovr45_get_tile_bldg((i16)(x + 1), y) == 0 &&
                (g_tile_defs[(u32)old_obj * 9U + 3U] & 0x10U) != 0) {
                ovr23_mark_view_ents_dirty((i16)(x + 1), y);
                ovr23_flood_tile((i16)(x + 1), y);
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y - 1));
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y + 1));
                ovr23_update_wall_tile((i16)(x + 2), y);
            }
        } else if (g_bldg_defs[old_bldg].props[2] == 8) {
            if (ovr45_get_tile_bldg(x, (i16)(y - 1)) == 0 &&
                (g_tile_defs[(u32)old_obj * 9U + 3U] & 8U) != 0) {
                ovr23_mark_view_ents_dirty(x, (i16)(y - 1));
                ovr23_flood_tile(x, (i16)(y - 1));
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y - 1));
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y - 1));
                ovr23_update_wall_tile(x, (i16)(y - 2));
            }
            if (ovr45_get_tile_bldg(x, (i16)(y + 1)) == 0 &&
                (g_tile_defs[(u32)old_obj * 9U + 3U] & 0x10U) != 0) {
                ovr23_mark_view_ents_dirty(x, (i16)(y + 1));
                ovr23_flood_tile(x, (i16)(y + 1));
                ovr23_update_wall_tile((i16)(x - 1), (i16)(y + 1));
                ovr23_update_wall_tile((i16)(x + 1), (i16)(y + 1));
                ovr23_update_wall_tile(x, (i16)(y + 2));
            }
        }
        ovr23_update_wall_tile(x, y);
        ovr23_update_wall_tile((i16)(x + 1), y);
        ovr23_update_wall_tile((i16)(x - 1), y);
        ovr23_update_wall_tile(x, (i16)(y - 1));
        ovr23_update_wall_tile(x, (i16)(y + 1));
    }

    if (g_bldg_defs[bldg_id].props[23] == 0x12 && g_world_state_92c6 < 5U) {
        g_world_arr_92bc[g_world_state_92c6] = new_obj;
        g_world_state_92c6++;
    }
    if (read_i16_le(g_bldg_defs[bldg_id].props + 18) != 0 ||
        read_i16_le(g_bldg_defs[old_bldg].props + 18) != 0) {
        ovr34_clear_command_mode();
    }
}

void ovr23_cancel_build(i16 queue_idx)
{
    if ((u16)(queue_idx + 1) < g_world_flag_91df) {
        memmove(&g_build_queue[queue_idx],
                &g_build_queue[queue_idx + 1],
                (size_t)(g_world_flag_91df - (u16)queue_idx - 1U) * sizeof(BuildQueueEntry));
    }
    g_world_flag_91df--;
    ovr23_refresh_build_sprites();
}

void ovr23_start_build(u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx, char flag)
{
    u16 i, evict_idx, oldest_age;
    i16 existing;
    u8 old_bldg, old_h, old_w;
    BuildQueueEntry *q;
    u8 *dirty = (u8 *)dirty_ptr;

    for (i = 0; i < (u16)g_bldg_defs[bldg_id].tile_class; i++) {
        existing = ovr23_find_build_at((i16)(x + (i16)i), y);
        if (existing >= 0) {
            ovr23_cancel_build(existing);
        }
    }

    if (ovr23_left_is_wide(x, y)) {
        ovr23_finish_build((i16)(x - 1), y, 0, reg_idx);
        if (ovr22_reveal_tile((u8)(x - 1), (u8)y)) {
            *dirty = 1;
        }
    }

    for (i = 1; i < (u16)g_bldg_defs[bldg_id].tile_class; i++) {
        ovr23_finish_build((i16)(x + (i16)i), y, 0, reg_idx);
        if (ovr22_reveal_tile((u8)(x + (i16)i), (u8)y)) {
            *dirty = 1;
        }
    }

    if (reg_idx != 0xFFU && REG_PTR(reg_idx)[0x3F] != 0) {
        ovr23_finish_build(x, y, bldg_id, reg_idx);
        if (ovr22_reveal_tile((u8)x, (u8)y)) {
            *dirty = 1;
        }
        return;
    }

    if (g_world_flag_91df >= 50U) {
        oldest_age = 0;
        evict_idx = 0xFFFFU;
        for (i = 0; i < g_world_flag_91df; i++) {
            q = &g_build_queue[i];
            if (!ovr22_reveal_tile((u8)q->x, (u8)q->y) &&
                (u16)(g_world_state_9067 - read_u16_le(q->pad_0f)) >= oldest_age) {
                oldest_age = (u16)(g_world_state_9067 - read_u16_le(q->pad_0f));
                evict_idx = i;
            }
        }
        if (evict_idx == 0xFFFFU) {
            for (i = 0; i < g_world_flag_91df; i++) {
                q = &g_build_queue[i];
                if ((u16)(g_world_state_9067 - read_u16_le(q->pad_0f)) >= oldest_age) {
                    oldest_age = (u16)(g_world_state_9067 - read_u16_le(q->pad_0f));
                    evict_idx = i;
                }
            }
        }
        if (evict_idx == 0xFFFFU) {
            return;
        }
        if (evict_idx + 1U < g_world_flag_91df) {
            memmove(&g_build_queue[evict_idx],
                    &g_build_queue[evict_idx + 1U],
                    (size_t)(g_world_flag_91df - evict_idx - 1U) * sizeof(BuildQueueEntry));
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
        old_bldg = g_tile_defs[(u32)MAP_OBJ_AT(x, y) * 9U];
    } else {
        old_bldg = g_tile_defs[(u32)MAP_OBJ_AT((i16)(x - 1), y) * 9U];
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

    write_u16_le(q->pad_0f, g_world_state_9067);
    q->timer = 0;
    q->pad_0a[2] = ovr23_calc_build_time(g_bldg_defs[bldg_id].props[4], reg_idx, (i16)g_world_flag_91df);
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
            q->pad_0a[2] = (u8)flag;
            q->state = 0;
        }
        q->pad_0a[3] |= 3U;
    } else {
        q->pad_07 = g_bldg_defs[bldg_id].tile_class;
        if (flag != 0) {
            ovr23_finish_build(x, y, 0, reg_idx);
            if (ovr22_reveal_tile((u8)x, (u8)y)) {
                *dirty = 1;
            }
        }
        q->state = 0;
    }

    q->frame = 0;
    q->pad_0a[1] = q->pad_0a[2];
    i = g_world_flag_91df;
    g_world_flag_91df++;
    ovr23_check_site_enemy((i16)i);
    ovr23_refresh_build_sprites();
}

void ovr23_queue_build(u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx)
{
    ovr23_start_build(bldg_id, x, y, dirty_ptr, reg_idx, 1);
}

static void ovr23_draw_scaffold_wide(i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    BuildQueueEntry *q = &g_build_queue[qidx];
    u16 stories = q->max_frames;
    u16 timer = q->timer;
    u8 state = q->state;
    u8 frame = q->frame;
    i16 bx, by, ny, floor_idx;
    void *spr;
    u16 idx;

    if ((u16)frame < stories) {
        stories = (u16)frame + 1U;
    }
    bx = (i16)(sx - 1);
    by = (i16)(sy - (i16)stories * 0x26 - 0x32);

    for (floor_idx = (i16)stories - 1; floor_idx >= 0; floor_idx--) {
        ny = (i16)(by + 0x26);
        if (state != 2 && timer <= 19U) {
            if ((i16)stories - 1 == floor_idx && timer < 15U) {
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
            if (floor_idx == 0 && ((timer - (u16)bx) & 0x3FU) < 0x20U) {
                spr = g_ui_strip_8a29[(timer - (u16)bx) & 0x3FU];
            } else {
                spr = g_ui_strip_8aa9[14];
            }
            if (floor_idx == 0) {
                ovr06_blit(g_ui_strip_919e[(timer + (u16)g_map_seed_x) % 14U],
                           (i16)(sx + 0x0E), (i16)(by + 0x8B), clip, 0x10, 1);
            }
            ovr06_blit(spr, bx, ny, clip, 0x10, 0);

            idx = (u16)((timer + (u16)floor_idx + (u16)g_map_seed_x + (u16)bx) & 0x1FU);
            if (idx < 17U) {
                u8 n = g_noise_lut[((((u16)(timer + (u16)floor_idx + (u16)g_map_seed_x + (u16)bx) >> 5) +
                                     (u16)floor_idx + (u16)g_map_seed_x) & 0xFFU)];
                ovr06_blit(g_ui_strip_915a[idx],
                           (i16)(bx + (i16)(((u16)n * 0x50U) / 0x100U)),
                           (i16)(by + 0x66), clip, 0x10, 0);
            }
            idx = (u16)(((timer + (u16)floor_idx) - (u16)g_map_seed_x - (u16)bx) & 0x0FU);
            if (idx < 7U) {
                u8 n = g_noise_lut[((((u16)(timer + (u16)floor_idx - (u16)g_map_seed_x - (u16)bx) >> 4) +
                                     (u16)floor_idx - (u16)g_map_seed_x + 0x0EU) & 0xFFU)];
                ovr06_blit(g_ui_strip_913e[idx],
                           (i16)(bx + (i16)(((u16)n * 0x50U) / 0x100U)),
                           (i16)(by + 0x66), clip, 0x10, 0);
            }
            ovr06_blit(g_ui_strip_9122[(timer + 5U) % 7U], (i16)(sx + 9),    (i16)(by + 0x62), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[timer % 7U],        (i16)(sx + 0x0D), (i16)(by + 0x62), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[(timer + 2U) % 7U], (i16)(sx + 0x31), (i16)(by + 0x62), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[(timer + 3U) & 7U], (i16)(sx + 0x45), (i16)(by + 0x62), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[timer & 7U],        (i16)(sx + 0x3B), (i16)(by + 0x62), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        (i16)(sx + 0x27), (i16)(by + 0x62), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        (i16)(sx + 0x3F), (i16)(by + 0x62), clip, 0x10, 0);
        }
        by = ny;
    }
}

static void ovr23_draw_scaffold(i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    BuildQueueEntry *q = &g_build_queue[qidx];
    u8 w = q->pad_07;
    u16 stories, timer, idx;
    u8 state, frame;
    i16 bx, by, ny, floor_idx;
    void *spr;

    if (w >= 2) {
        ovr23_draw_scaffold_wide(sx, (i16)(sy + 10), qidx, clip);
        if (w > 2) {
            ovr23_draw_scaffold_wide((i16)(sx + 0x5E), (i16)(sy + 10), qidx, clip);
        }
        return;
    }

    stories = q->max_frames;
    timer = q->timer;
    state = q->state;
    frame = q->frame;
    if ((u16)frame < stories) {
        stories = (u16)frame + 1U;
    }
    bx = (i16)(sx - 1);
    by = (i16)(sy - (i16)stories * 0x13 + 0x2A);

    for (floor_idx = (i16)stories - 1; floor_idx >= 0; floor_idx--) {
        ny = (i16)(by + 0x13);
        if (state != 2 && timer <= 19U) {
            if ((i16)stories - 1 == floor_idx && timer < 13U) {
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
                ovr06_blit(g_ui_strip_919e[(timer + (u16)g_map_seed_x) % 14U],
                           (i16)(sx + 0x0E), (i16)(by + 0x22), clip, 0x10, 1);
            }
            ovr06_blit(g_ui_strip_8b09[12], bx, ny, clip, 0x10, 0);

            idx = (u16)((timer + (u16)floor_idx + (u16)g_map_seed_x + (u16)bx) & 0x1FU);
            if (idx < 17U) {
                u8 n = g_noise_lut[((((u16)(timer + (u16)floor_idx + (u16)g_map_seed_x + (u16)bx) >> 5) +
                                     (u16)floor_idx + (u16)g_map_seed_x) & 0xFFU)];
                ovr06_blit(g_ui_strip_915a[idx],
                           (i16)(bx + (i16)(((u16)n * 0x25U) >> 8) + 3),
                           (i16)(by + 0x10), clip, 0x10, 0);
            }
            idx = (u16)(((timer + (u16)floor_idx) - (u16)g_map_seed_x - (u16)bx) & 0x0FU);
            if (idx < 7U) {
                u8 n = g_noise_lut[((((u16)(timer + (u16)floor_idx - (u16)g_map_seed_x - (u16)bx) >> 4) +
                                     (u16)floor_idx - (u16)g_map_seed_x + 0x0EU) & 0xFFU)];
                ovr06_blit(g_ui_strip_913e[idx],
                           (i16)(bx + (i16)(((u16)n * 0x25U) >> 8) + 3),
                           (i16)(by + 0x10), clip, 0x10, 0);
            }
            ovr06_blit(g_ui_strip_9122[(timer + 5U) % 7U], (i16)(sx + 4),    (i16)(by + 0x0D), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[timer % 7U],        (i16)(sx + 6),    (i16)(by + 0x0D), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9122[(timer + 2U) % 7U], (i16)(sx + 0x18), (i16)(by + 0x0D), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[(timer + 3U) & 7U], (i16)(sx + 0x22), (i16)(by + 0x0D), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_9102[timer & 7U],        (i16)(sx + 0x1D), (i16)(by + 0x0D), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        (i16)(sx + 0x13), (i16)(by + 0x0D), clip, 0x10, 0);
            ovr06_blit(g_ui_strip_90ee[timer % 5U],        (i16)(sx + 0x1F), (i16)(by + 0x0D), clip, 0x10, 0);
        }
        by = ny;
    }
}

i16 ovr23_find_build_at(i16 x, i16 y)
{
    u16 i;
    BuildQueueEntry *q;

    for (i = 0; i < g_world_flag_91df; i++) {
        q = &g_build_queue[i];
        if (q->y == y && x >= q->x && x <= q->x + (i16)q->pad_07 - 1) {
            return (i16)i;
        }
    }
    return -1;
}

static void ovr23_check_site_enemy(i16 qidx)
{
    BuildQueueEntry *q = &g_build_queue[qidx];
    u8 reg_idx = q->region_idx;
    u8 side;
    i16 sx, sy;
    u16 mask = 0;
    u8 k;

    if (reg_idx == 0xFFU || REG_PTR(reg_idx)[0x3F] != 0) {
        return;
    }
    sx = ovr24_tile_to_map_x(q->x);
    sy = q->y;
    side = REG_PTR(reg_idx)[0x3F];
    for (k = 0; k < 4; k++) {
        mask |= (MAP_FLAGS_AT((i16)(sx + (i16)k - 2), sy) & 0x3000U);
    }

    if ((q->pad_0a[3] & 3U) == 1U &&
        mask == (u16)(0x1000U << (side ^ 1U)) &&
        !ovr24_has_defenders_in_view(sx, sy, side)) {
        if (ovr23_tile_in_view(sx, sy)) {
            ovr02_show_msg_vga("Construction abandoned.");
        }
        if ((u16)(qidx + 1) < g_world_flag_91df) {
            memmove(&g_build_queue[qidx],
                    &g_build_queue[qidx + 1],
                    (size_t)(g_world_flag_91df - (u16)qidx - 1U) * sizeof(BuildQueueEntry));
        }
        g_world_flag_91df--;
        ovr23_refresh_build_sprites();
    } else if ((q->pad_0a[3] & 1U) == 0 &&
               (mask & (u16)(0x1000U << side)) != 0) {
        q->pad_0a[3] |= 1U;
    }
}

void ovr23_update_build_state(void)
{
    i16 i;

    for (i = (i16)((i16)g_world_flag_91df - 1); i >= 0; i--) {
        ovr23_check_site_enemy(i);
    }
}

u8 ovr23_check_build_special(i16 x, i16 y, u8 bldg_id, u8 reg_idx)
{
    u8 prop = g_bldg_defs[bldg_id].props[2];
    u8 nb;

    if (prop == 0) {
        return 0;
    }
    if (prop == 1) {
        nb = ovr45_get_tile_bldg(x, (i16)(y - 1));
        if (g_bldg_defs[nb].props[2] == 2) {
            ovr23_finish_build(x, y, (u8)(bldg_id + 2U), reg_idx);
        } else {
            ovr23_finish_build(x, y, bldg_id, reg_idx);
        }
        nb = ovr45_get_tile_bldg((i16)(x - 1), y);
        if (g_bldg_defs[nb].props[2] == 2) {
            ovr23_finish_build((i16)(x - 1), y, (u8)(nb + 1U), reg_idx);
        }
        return 1;
    }
    if (prop == 2) {
        nb = ovr45_get_tile_bldg((i16)(x + 1), y);
        if (g_bldg_defs[nb].props[2] == 1) {
            ovr23_finish_build(x, y, (u8)(bldg_id + 1U), reg_idx);
        } else {
            ovr23_finish_build(x, y, bldg_id, reg_idx);
        }
        nb = ovr45_get_tile_bldg(x, (i16)(y + 1));
        if (g_bldg_defs[nb].props[2] == 1) {
            ovr23_finish_build(x, (i16)(y + 1), (u8)(nb + 2U), reg_idx);
        }
        return 1;
    }
    if (prop == 0x21U) {
        nb = ovr45_get_tile_bldg((i16)(x - 1), y);
        if (g_bldg_defs[nb].props[2] == 2) {
            ovr23_finish_build((i16)(x - 1), y, (u8)(nb + 1U), reg_idx);
        }
        return 0;
    }
    if (prop == 0x22U) {
        nb = ovr45_get_tile_bldg(x, (i16)(y + 1));
        if (g_bldg_defs[nb].props[2] == 1) {
            ovr23_finish_build(x, (i16)(y + 1), (u8)(nb + 2U), reg_idx);
        }
        return 0;
    }
    return 0;
}

/* Finds a dry tile X in the 4-tile sector containing (x, y), or returns -1 if all water. */
i16 ovr23_tile_region_owner(i16 x, i16 y)
{
    i16 sx, i;

    if ((MAP_FLAGS_AT(x, (i16)(y + 1)) & 3U) != 0) {
        sx = ovr24_tile_to_map_x(x);
        for (i = 0; i < 4; i++) {
            if ((MAP_FLAGS_AT((i16)(sx + i - 2), (i16)(y + 1)) & 3U) == 0) {
                return (i16)(sx + i - 2);
            }
        }
        return -1;
    }
    return x;
}

i16 ovr23_wrap_map_x(i16 x, i16 y)
{
    i16 dry_x = ovr23_tile_region_owner(x, y);
    if (dry_x < 0) {
        return x;
    }
    return dry_x;
}

static void ovr23_flood_tile(i16 x, i16 y)
{
    i16 i, dry_x;
    u8 uid;
    u8 *u;
    char name_buf[80];
    char msg_buf[80];

    MAP_FLAGS_AT(x, (i16)(y + 1)) |= 3U;
    for (i = (i16)((i16)g_unit_count - 1); i >= 0; i--) {
        u = UNIT_PTR(i);
        if (read_i16_le(u + 0) == x && read_i16_le(u + 2) == y) {
            dry_x = ovr23_tile_region_owner(x, y);
            if (dry_x < 0) {
                uid = u[0x0D];
                if (g_unit_defs[uid].stats[0] == 0) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf,
                            "%s unit drowns.  (%d, %d)",
                            ovr15_format_lord_name(name_buf, g_unit_defs[uid].name),
                            (int)x, (int)y),
                        g_screen_fb);
                }
                ovr15_remove_unit((u16)i);
            } else {
                write_i16_le(u + 0, dry_x);
            }
        }
    }
}

static u8 ovr23_calc_build_time(u8 base_time, u8 reg_idx, i16 qidx)
{
    u8 res = base_time;
    u8 tiers[3];
    u16 i;
    BuildQueueEntry *q;

    if (reg_idx == 0xFFU) {
        return res;
    }

    memset(tiers, 0, 3);
    for (i = 0; i < g_world_flag_91df; i++) {
        q = &g_build_queue[i];
        if (q->region_idx == reg_idx) {
            if ((q->pad_0a[3] & 4U) != 0) tiers[0]++;
            if ((q->pad_0a[3] & 8U) != 0) tiers[1]++;
            if ((q->pad_0a[3] & 0x10U) != 0) tiers[2]++;
        }
    }

    q = &g_build_queue[qidx];
    if (tiers[2] < REG_PTR(reg_idx)[0x9C]) {
        res = (u8)(((i32)base_time * 7L) / 10L);
        q->pad_0a[3] |= 0x10U;
    } else if (tiers[1] < REG_PTR(reg_idx)[0x9B]) {
        /* Authentic 1993 quirk: (base_time * 8) / 100 instead of / 10 */
        res = (u8)(((u16)base_time << 3) / 100U);
        q->pad_0a[3] |= 8U;
    } else if (tiers[0] < REG_PTR(reg_idx)[0x9A]) {
        res = (u8)(((i32)base_time * 9L) / 10L);
        q->pad_0a[3] |= 4U;
    }
    return res;
}
