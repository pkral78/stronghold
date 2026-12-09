/*
 * OVR_26: 161x161 BFS pathfinding and enemy bridge/breach placement.
 * Original overlay 26 (seg 0x5ac4, 2,583 bytes, 3 functions).
 */
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* ------------------------------------------------------------------ *
 * 0000: ovr26_flood_fill  (thunk 02)                                 *
 * Runs a breadth-first wave expansion of radius 80 centered on       *
 * `(start_x, start_y)` into `g_map_extra` (161 x 161 = 0x6541 bytes).*
 * ------------------------------------------------------------------ */
void far ovr26_flood_fill(int start_x, int start_y, byte flags)
{
    int qx0[300];
    int qy0[300];
    int qx1[300];
    int qy1[300];
    int far *cur_x;
    int far *cur_y;
    int far *nxt_x;
    int far *nxt_y;
    int far *tmp;
    int off_x;
    int off_y;
    int cur_cnt;
    int nxt_cnt;
    int i;
    int cx;
    int cy;
    byte step;
    byte far *grid;

    grid = (byte far *)g_map_extra;
    memset(grid, 0, 0x6541U);

    off_x = 0x50 - start_x;
    off_y = 0x50 - start_y;

    cur_x = qx0;
    cur_y = qy0;
    nxt_x = qx1;
    nxt_y = qy1;

    grid[(start_x + off_x) * 161 + (start_y + off_y)] = 1;
    cur_x[0] = start_x;
    cur_y[0] = start_y;
    cur_cnt = 1;
    step = 2;

    while (step <= 0x50) {
        nxt_cnt = 0;
        for (i = 0; i < cur_cnt; i++) {
            cx = cur_x[i];
            cy = cur_y[i];

            if (grid[(cx + off_x) * 161 + (cy + off_y) - 161] == 0 &&
                !ovr14_tile_blocked(cx, cy, 3, flags) && nxt_cnt < 300) {
                grid[(cx + off_x) * 161 + (cy + off_y) - 161] = step;
                nxt_x[nxt_cnt] = cx - 1;
                nxt_y[nxt_cnt] = cy;
                nxt_cnt++;
            }
            if (grid[(cx + off_x) * 161 + (cy + off_y) + 161] == 0 &&
                !ovr14_tile_blocked(cx, cy, 1, flags) && nxt_cnt < 300) {
                grid[(cx + off_x) * 161 + (cy + off_y) + 161] = step;
                nxt_x[nxt_cnt] = cx + 1;
                nxt_y[nxt_cnt] = cy;
                nxt_cnt++;
            }
            if (grid[(cx + off_x) * 161 + (cy + off_y) - 1] == 0 &&
                !ovr14_tile_blocked(cx, cy, 0, flags) && nxt_cnt < 300) {
                grid[(cx + off_x) * 161 + (cy + off_y) - 1] = step;
                nxt_x[nxt_cnt] = cx;
                nxt_y[nxt_cnt] = cy - 1;
                nxt_cnt++;
            }
            if (grid[(cx + off_x) * 161 + (cy + off_y) + 1] == 0 &&
                !ovr14_tile_blocked(cx, cy, 2, flags) && nxt_cnt < 300) {
                grid[(cx + off_x) * 161 + (cy + off_y) + 1] = step;
                nxt_x[nxt_cnt] = cx;
                nxt_y[nxt_cnt] = cy + 1;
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

/* ------------------------------------------------------------------ *
 * 031f: ovr26_find_path  (thunk 00)                                  *
 * Computes a packed 2-bit direction path (up to 80 steps) for unit   *
 * `unit_idx` toward its destination `(unit->tx, unit->ty)`.          *
 * ------------------------------------------------------------------ */
byte far ovr26_find_path(int unit_idx)
{
    byte steps[80];
    byte far *u;
    byte far *grid;
    byte far *p;
    int gx;
    int gy;
    int best_x;
    int best_y;
    int base_dx;
    int base_dy;
    word best_dist;
    word dist;
    byte unit_type;
    byte dir;
    byte nsteps;
    int out_idx;
    int k;
    int nx;
    int ny;

    u = (byte far *)g_units + unit_idx * 0x37;
    unit_type = u[0x0D];
    if ((word)(g_world_state_9067 - *(word far *)(u + 0x34)) < 25) {
        return 0;
    }

    g_path_req_cnt++;
    ovr26_flood_fill(*(int far *)(u + 0), *(int far *)(u + 2), g_unit_defs[unit_type].stats[0]);

    gx = *(int far *)(u + 8) - (*(int far *)(u + 0) - 0x50);
    if (gx < 0) gx = 0;
    if (gx > 0xA0) gx = 0xA0;

    gy = *(int far *)(u + 10) - (*(int far *)(u + 2) - 0x50);
    if (gy < 0) gy = 0;
    if (gy > 0xA0) gy = 0xA0;

    grid = (byte far *)g_map_extra;
    if (grid[gx * 161 + gy] == 0) {
        g_path_fail_cnt++;
        best_dist = 0xFFFFU;
        base_dx = (*(int far *)(u + 0) - 0x50) - *(int far *)(u + 8);
        base_dy = (*(int far *)(u + 2) - 0x50) - *(int far *)(u + 10);
        p = grid;
        for (gx = 0; gx < 161; gx++) {
            for (gy = 0; gy < 161; gy++) {
                if (*p++ != 0) {
                    dist = (word)(abs(base_dx + gx) + abs(base_dy + gy));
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
            *(word far *)(u + 0x34) = g_world_state_9067;
            return 0;
        }
        gx = best_x;
        gy = best_y;
    }

    if (gx == 0x50 && gy == 0x50) {
        u[0x2F] = 0;
        u[0x30] = 0;
        *(word far *)(u + 0x34) = g_world_state_9067;
        return 0;
    }

    nsteps = 0;
    while (grid[gx * 161 + gy] != 1) {
        dir = 0;
        while (dir < 4) {
            nx = gx + g_dir_dx[dir];
            ny = gy + g_dir_dy[dir];
            if (nx >= 0 && nx <= 0xA0 && ny >= 0 && ny <= 0xA0 &&
                (word)(grid[nx * 161 + ny] + 1) == (word)grid[gx * 161 + gy]) {
                break;
            }
            dir++;
        }
        if (dir >= 4) {
            fatal_error(0x19);
        }
        steps[nsteps++] = (byte)(dir ^ 2);
        gx += g_dir_dx[dir];
        gy += g_dir_dy[dir];
    }

    if (nsteps == 0) {
        u[0x2F] = 0;
        u[0x30] = 0;
        *(word far *)(u + 0x34) = g_world_state_9067;
        return 0;
    }

    memset(u + 0x1B, 0, 20);
    u[0x30] = nsteps;
    out_idx = 0;
    for (k = (int)nsteps - 1; k >= 0; k--) {
        u[(out_idx >> 2) + 0x1B] |= (byte)(steps[k] << ((out_idx & 3) << 1));
        out_idx++;
    }
    u[0x2F] = 0;
    return 1;
}

/* ------------------------------------------------------------------ *
 * 06f0: ovr26_try_breach_wall  (thunk 01)                            *
 * Attempts to place a bridge across water toward a blocked target.   *
 * ------------------------------------------------------------------ */
byte far ovr26_try_breach_wall(int unit_idx, void far *a, void far *b)
{
    byte far *u;
    int ux;
    int uy;
    int tx;
    int ty;
    int dx;
    int dy;
    byte bldg_id;
    byte cur_bldg;
    byte ok;

    u = (byte far *)g_units + unit_idx * 0x37;
    if (g_unit_defs[u[0x0D]].stats[0] == 0) {
        return 0;
    }
    if ((*(word far *)(&g_unit_defs[u[0x0D]].extra[0x10]) & 0x80) != 0) {
        return 0;
    }
    if (u[0x18] != 0) {
        return 0;
    }

    ux = *(int far *)(u + 0);
    uy = *(int far *)(u + 2);
    tx = *(int far *)(u + 8);
    ty = *(int far *)(u + 10);

    dx = ovr07_sign(tx - ux);
    dy = ovr07_sign(ty - uy);

    if (dx != 0 && (g_map_flags[(uy + 1) * 148 + (ux + dx)] & 3) == 0) {
        dx = 0;
    }
    if (dy != 0 && (g_map_flags[(uy + dy + 1) * 148 + ux] & 3) == 0) {
        dy = 0;
    }
    if (dx == 0 && dy == 0) {
        return 0;
    }

    if (dx != 0 && dx != 0) {
        if (ovr17_rand_range(2) == 0) {
            dx = 0;
        } else {
            dy = 0;
        }
    }

    bldg_id = (dx != 0) ? 0xA0 : 0xA1;
    cur_bldg = ovr45_get_tile_bldg(ux + dx, uy + dy);
    ok = 0;
    if ((g_bldg_defs[cur_bldg].props[2] & 0x0C) == 0) {
        ovr23_queue_build(bldg_id, ux + dx, uy + dy, a, u[0x1A]);
        ok = 1;
    }
    if (!ok) {
        return 0;
    }

    ovr14_update_unit_order(unit_idx, ux + dx, uy + dy, b);
    *(int far *)(u + 4) = ux + dx;
    *(int far *)(u + 6) = uy + dy;
    u[0x33] |= 2;
    u[0x33] &= 0xFA;
    ovr25_add_waypoint(u[0x1A], 1, tx, ty);
    return 1;
}
