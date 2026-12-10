/*
 * OVR_26: 161x161 BFS pathfinding and enemy bridge/breach placement.
 */
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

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

/* Runs a breadth-first wave expansion of radius 80 centered on
 * `(start_x, start_y)` into `g_map_extra` (161 x 161 = 0x6541 bytes). */
void ovr26_flood_fill(i16 start_x, i16 start_y, u8 flags)
{
    i16 qx0[300];
    i16 qy0[300];
    i16 qx1[300];
    i16 qy1[300];
    i16 *cur_x;
    i16 *cur_y;
    i16 *nxt_x;
    i16 *nxt_y;
    i16 *tmp;
    i16 off_x;
    i16 off_y;
    i16 cur_cnt;
    i16 nxt_cnt;
    i16 i;
    i16 cx;
    i16 cy;
    u8 step;
    u8 *grid;

    grid = (u8 *)g_map_extra;
    memset(grid, 0, 0x6541U);

    off_x = (i16)(0x50 - start_x);
    off_y = (i16)(0x50 - start_y);

    cur_x = qx0;
    cur_y = qy0;
    nxt_x = qx1;
    nxt_y = qy1;

    grid[(i32)(start_x + off_x) * 161 + (start_y + off_y)] = 1;
    cur_x[0] = start_x;
    cur_y[0] = start_y;
    cur_cnt = 1;
    step = 2;

    while (step <= 0x50U) {
        nxt_cnt = 0;
        for (i = 0; i < cur_cnt; i++) {
            i32 cell;
            cx = cur_x[i];
            cy = cur_y[i];
            cell = (i32)(cx + off_x) * 161 + (cy + off_y);

            if (grid[cell - 161] == 0 &&
                !ovr14_tile_blocked(cx, cy, 3, flags) && nxt_cnt < 300) {
                grid[cell - 161] = step;
                nxt_x[nxt_cnt] = (i16)(cx - 1);
                nxt_y[nxt_cnt] = cy;
                nxt_cnt++;
            }
            if (grid[cell + 161] == 0 &&
                !ovr14_tile_blocked(cx, cy, 1, flags) && nxt_cnt < 300) {
                grid[cell + 161] = step;
                nxt_x[nxt_cnt] = (i16)(cx + 1);
                nxt_y[nxt_cnt] = cy;
                nxt_cnt++;
            }
            if (grid[cell - 1] == 0 &&
                !ovr14_tile_blocked(cx, cy, 0, flags) && nxt_cnt < 300) {
                grid[cell - 1] = step;
                nxt_x[nxt_cnt] = cx;
                nxt_y[nxt_cnt] = (i16)(cy - 1);
                nxt_cnt++;
            }
            if (grid[cell + 1] == 0 &&
                !ovr14_tile_blocked(cx, cy, 2, flags) && nxt_cnt < 300) {
                grid[cell + 1] = step;
                nxt_x[nxt_cnt] = cx;
                nxt_y[nxt_cnt] = (i16)(cy + 1);
                nxt_cnt++;
            }
        }

        if (nxt_cnt == 0) {
            break;
        }
        tmp = cur_x; cur_x = nxt_x; nxt_x = tmp;
        tmp = cur_y; cur_y = nxt_y; nxt_y = tmp;
        step++;
        cur_cnt = nxt_cnt;
    }
}

/* Computes a packed 2-bit direction path (up to 80 steps) for unit
 * `unit_idx` toward its destination `(unit->tx, unit->ty)`. */
u8 ovr26_find_path(i16 unit_idx)
{
    u8 steps[80];
    u8 *u;
    u8 *grid;
    u8 *p;
    i16 gx;
    i16 gy;
    i16 best_x = 0;
    i16 best_y = 0;
    i16 base_dx;
    i16 base_dy;
    u16 best_dist;
    u16 dist;
    u8 unit_type;
    u8 dir;
    u8 nsteps;
    i16 out_idx;
    i16 k;
    i16 nx;
    i16 ny;

    u = (u8 *)g_units + (u32)(u16)unit_idx * 0x37U;
    unit_type = u[0x0D];
    if ((u16)(g_world_state_9067 - read_u16_le(u + 0x34)) < 25U) {
        return 0;
    }

    g_path_req_cnt++;
    ovr26_flood_fill(read_i16_le(u + 0), read_i16_le(u + 2), g_unit_defs[unit_type].stats[0]);

    gx = (i16)(read_i16_le(u + 8) - (read_i16_le(u + 0) - 0x50));
    if (gx < 0) gx = 0;
    if (gx > 0xA0) gx = 0xA0;

    gy = (i16)(read_i16_le(u + 10) - (read_i16_le(u + 2) - 0x50));
    if (gy < 0) gy = 0;
    if (gy > 0xA0) gy = 0xA0;

    grid = (u8 *)g_map_extra;
    if (grid[(i32)gx * 161 + gy] == 0) {
        g_path_fail_cnt++;
        best_dist = 0xFFFFU;
        base_dx = (i16)((read_i16_le(u + 0) - 0x50) - read_i16_le(u + 8));
        base_dy = (i16)((read_i16_le(u + 2) - 0x50) - read_i16_le(u + 10));
        p = grid;
        for (gx = 0; gx < 161; gx++) {
            for (gy = 0; gy < 161; gy++) {
                if (*p++ != 0) {
                    dist = (u16)(abs((int)base_dx + (int)gx) + abs((int)base_dy + (int)gy));
                    if (dist < best_dist) {
                        best_x = gx;
                        best_y = gy;
                        best_dist = dist;
                    }
                }
            }
        }
        if (best_dist == 0xFFFFU) {
            u[0x2F] = 0;
            u[0x30] = 0;
            write_u16_le(u + 0x34, g_world_state_9067);
            return 0;
        }
        gx = best_x;
        gy = best_y;
    }

    if (gx == 0x50 && gy == 0x50) {
        u[0x2F] = 0;
        u[0x30] = 0;
        write_u16_le(u + 0x34, g_world_state_9067);
        return 0;
    }

    nsteps = 0;
    while (grid[(i32)gx * 161 + gy] != 1) {
        dir = 0;
        while (dir < 4) {
            nx = (i16)(gx + g_dir_dx[dir]);
            ny = (i16)(gy + g_dir_dy[dir]);
            if (nx >= 0 && nx <= 0xA0 && ny >= 0 && ny <= 0xA0 &&
                (u16)(grid[(i32)nx * 161 + ny] + 1) == (u16)grid[(i32)gx * 161 + gy]) {
                break;
            }
            dir++;
        }
        if (dir >= 4) {
            fatal_error(0x19);
        }
        steps[nsteps++] = (u8)(dir ^ 2U);
        gx = (i16)(gx + g_dir_dx[dir]);
        gy = (i16)(gy + g_dir_dy[dir]);
    }

    if (nsteps == 0) {
        u[0x2F] = 0;
        u[0x30] = 0;
        write_u16_le(u + 0x34, g_world_state_9067);
        return 0;
    }

    memset(u + 0x1B, 0, 20);
    u[0x30] = nsteps;
    out_idx = 0;
    for (k = (i16)((i16)nsteps - 1); k >= 0; k--) {
        u[(out_idx >> 2) + 0x1B] |= (u8)(steps[k] << ((out_idx & 3) << 1));
        out_idx++;
    }
    u[0x2F] = 0;
    return 1;
}

/* Attempts to place a bridge across water toward a blocked target. */
u8 ovr26_try_breach_wall(i16 unit_idx, void *a, void *b)
{
    u8 *u;
    i16 ux;
    i16 uy;
    i16 tx;
    i16 ty;
    i16 dx;
    i16 dy;
    u8 bldg_id;
    u8 cur_bldg;
    u8 ok;

    u = (u8 *)g_units + (u32)(u16)unit_idx * 0x37U;
    if (g_unit_defs[u[0x0D]].stats[0] == 0) {
        return 0;
    }
    if ((read_u16_le(&g_unit_defs[u[0x0D]].extra[0x10]) & 0x80U) != 0) {
        return 0;
    }
    if (u[0x18] != 0) {
        return 0;
    }

    ux = read_i16_le(u + 0);
    uy = read_i16_le(u + 2);
    tx = read_i16_le(u + 8);
    ty = read_i16_le(u + 10);

    dx = ovr07_sign((i16)(tx - ux));
    dy = ovr07_sign((i16)(ty - uy));

    if (dx != 0 && (g_map_flags[(i32)(uy + 1) * 148 + (ux + dx)] & 3U) == 0) {
        dx = 0;
    }
    if (dy != 0 && (g_map_flags[(i32)(uy + dy + 1) * 148 + ux] & 3U) == 0) {
        dy = 0;
    }
    if (dx == 0 && dy == 0) {
        return 0;
    }

    if (dx != 0 && dy != 0) {
        if (ovr17_rand_range(2) == 0) {
            dx = 0;
        } else {
            dy = 0;
        }
    }

    bldg_id = (dx != 0) ? 0xA0U : 0xA1U;
    cur_bldg = ovr45_get_tile_bldg((i16)(ux + dx), (i16)(uy + dy));
    ok = 0;
    if ((g_bldg_defs[cur_bldg].props[2] & 0x0CU) == 0) {
        ovr23_queue_build(bldg_id, (i16)(ux + dx), (i16)(uy + dy), a, u[0x1A]);
        ok = 1;
    }
    if (!ok) {
        return 0;
    }

    ovr14_update_unit_order(unit_idx, (i16)(ux + dx), (i16)(uy + dy), b);
    write_i16_le(u + 4, (i16)(ux + dx));
    write_i16_le(u + 6, (i16)(uy + dy));
    u[0x33] |= 2U;
    u[0x33] &= 0xFAU;
    ovr25_add_waypoint(u[0x1A], 1, tx, ty);
    return 1;
}
