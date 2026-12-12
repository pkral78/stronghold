/*
 * pathfind.cpp: 161x161 BFS pathfinding and enemy bridge/breach placement.
 */
#include <cstdlib>
#include <cstring>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

/* Runs a breadth-first wave expansion of radius 80 centered on
 * `(start_x, start_y)` into `world.pathfind_grid` (161 x 161 = 0x6541 bytes). */
void Pathfinder::flood_fill(i16 start_x, i16 start_y, u8 flags)
{
    WorldState &world = engine_.world_mut();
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

    grid = world.pathfind_grid.data();
    std::memset(grid, 0, 0x6541U);

    off_x = static_cast<i16>(0x50 - start_x);
    off_y = static_cast<i16>(0x50 - start_y);

    cur_x = qx0;
    cur_y = qy0;
    nxt_x = qx1;
    nxt_y = qy1;

    grid[static_cast<i32>(start_x + off_x) * 161 + (start_y + off_y)] = 1;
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
            cell = static_cast<i32>(cx + off_x) * 161 + (cy + off_y);

            if (grid[cell - 161] == 0 &&
                !engine_.orders().tile_blocked(cx, cy, 3, flags) && nxt_cnt < 300) {
                grid[cell - 161] = step;
                nxt_x[nxt_cnt] = static_cast<i16>(cx - 1);
                nxt_y[nxt_cnt] = cy;
                nxt_cnt++;
            }
            if (grid[cell + 161] == 0 &&
                !engine_.orders().tile_blocked(cx, cy, 1, flags) && nxt_cnt < 300) {
                grid[cell + 161] = step;
                nxt_x[nxt_cnt] = static_cast<i16>(cx + 1);
                nxt_y[nxt_cnt] = cy;
                nxt_cnt++;
            }
            if (grid[cell - 1] == 0 &&
                !engine_.orders().tile_blocked(cx, cy, 0, flags) && nxt_cnt < 300) {
                grid[cell - 1] = step;
                nxt_x[nxt_cnt] = cx;
                nxt_y[nxt_cnt] = static_cast<i16>(cy - 1);
                nxt_cnt++;
            }
            if (grid[cell + 1] == 0 &&
                !engine_.orders().tile_blocked(cx, cy, 2, flags) && nxt_cnt < 300) {
                grid[cell + 1] = step;
                nxt_x[nxt_cnt] = cx;
                nxt_y[nxt_cnt] = static_cast<i16>(cy + 1);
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
u8 Pathfinder::find_path(i16 unit_idx)
{
    WorldState &world = engine_.world_mut();
    u8 steps[80];
    Unit *u;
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

    u = &world.units[static_cast<u16>(unit_idx)];
    unit_type = u->unit_type;
    if (static_cast<u16>(world.game_day - u->path_fail_day) < 25U) {
        return 0;
    }

    world.path_req_cnt++;
    flood_fill(u->x, u->y, kUnitDefs[unit_type].side);

    gx = static_cast<i16>(u->dest_x - (u->x - 0x50));
    if (gx < 0) gx = 0;
    if (gx > 0xA0) gx = 0xA0;

    gy = static_cast<i16>(u->dest_y - (u->y - 0x50));
    if (gy < 0) gy = 0;
    if (gy > 0xA0) gy = 0xA0;

    grid = world.pathfind_grid.data();
    if (grid[static_cast<i32>(gx) * 161 + gy] == 0) {
        world.path_fail_cnt++;
        best_dist = 0xFFFFU;
        base_dx = static_cast<i16>((u->x - 0x50) - u->dest_x);
        base_dy = static_cast<i16>((u->y - 0x50) - u->dest_y);
        p = grid;
        for (gx = 0; gx < 161; gx++) {
            for (gy = 0; gy < 161; gy++) {
                if (*p++ != 0) {
                    dist = static_cast<u16>(std::abs(static_cast<int>(base_dx) + static_cast<int>(gx)) +
                                            std::abs(static_cast<int>(base_dy) + static_cast<int>(gy)));
                    if (dist < best_dist) {
                        best_x = gx;
                        best_y = gy;
                        best_dist = dist;
                    }
                }
            }
        }
        if (best_dist == 0xFFFFU) {
            u->path_idx = 0;
            u->path_len = 0;
            u->path_fail_day = world.game_day;
            return 0;
        }
        gx = best_x;
        gy = best_y;
    }

    if (gx == 0x50 && gy == 0x50) {
        u->path_idx = 0;
        u->path_len = 0;
        u->path_fail_day = world.game_day;
        return 0;
    }

    nsteps = 0;
    while (grid[static_cast<i32>(gx) * 161 + gy] != 1) {
        dir = 0;
        while (dir < 4) {
            nx = static_cast<i16>(gx + kDirDx[dir]);
            ny = static_cast<i16>(gy + kDirDy[dir]);
            if (nx >= 0 && nx <= 0xA0 && ny >= 0 && ny <= 0xA0 &&
                static_cast<u16>(grid[static_cast<i32>(nx) * 161 + ny] + 1) ==
                static_cast<u16>(grid[static_cast<i32>(gx) * 161 + gy])) {
                break;
            }
            dir++;
        }
        if (dir >= 4) {
            engine_.fatal_error(0x19);
        }
        steps[nsteps++] = static_cast<u8>(dir ^ 2U);
        gx = static_cast<i16>(gx + kDirDx[dir]);
        gy = static_cast<i16>(gy + kDirDy[dir]);
    }

    if (nsteps == 0) {
        u->path_idx = 0;
        u->path_len = 0;
        u->path_fail_day = world.game_day;
        return 0;
    }

    std::memset(u->path_steps, 0, sizeof(u->path_steps));
    u->path_len = nsteps;
    out_idx = 0;
    for (k = static_cast<i16>(static_cast<i16>(nsteps) - 1); k >= 0; k--) {
        u->path_steps[out_idx >> 2] |= static_cast<u8>(steps[k] << ((out_idx & 3) << 1));
        out_idx++;
    }
    u->path_idx = 0;
    return 1;
}

/* Attempts to place a bridge across water toward a blocked target. */
u8 Pathfinder::try_breach_wall(i16 unit_idx, void *a, void *b)
{
    WorldState &world = engine_.world_mut();
    Unit *u;
    i16 ux;
    i16 uy;
    i16 tx;
    i16 ty;
    i16 dx;
    i16 dy;
    u8 bldg_id;
    u8 cur_bldg;
    u8 ok;

    u = &world.units[static_cast<u16>(unit_idx)];
    if (kUnitDefs[u->unit_type].side == 0) {
        return 0;
    }
    if ((kUnitDefs[u->unit_type].flags1 & UDEF1_WILD_MONSTER) != 0) {
        return 0;
    }
    if (u->in_combat != 0) {
        return 0;
    }

    ux = u->x;
    uy = u->y;
    tx = u->dest_x;
    ty = u->dest_y;

    dx = geom_sign_i16(static_cast<i16>(tx - ux));
    dy = geom_sign_i16(static_cast<i16>(ty - uy));

    if (dx != 0 && world.map.water_mask(static_cast<i16>(ux + dx), static_cast<i16>(uy + 1)) == 0U) {
        dx = 0;
    }
    if (dy != 0 && world.map.water_mask(ux, static_cast<i16>(uy + dy + 1)) == 0U) {
        dy = 0;
    }
    if (dx == 0 && dy == 0) {
        return 0;
    }

    if (dx != 0 && dy != 0) {
        if (engine_.rand_range(2) == 0) {
            dx = 0;
        } else {
            dy = 0;
        }
    }

    bldg_id = (dx != 0) ? 0xA0U : 0xA1U;
    cur_bldg = engine_.kingdom().tile_bldg(static_cast<i16>(ux + dx), static_cast<i16>(uy + dy));
    ok = 0;
    if ((kBldgDefs[cur_bldg].wall_flags & 0x0CU) == 0) {
        engine_.construction().queue_build(bldg_id, static_cast<i16>(ux + dx), static_cast<i16>(uy + dy), a, u->region_idx);
        ok = 1;
    }
    if (!ok) {
        return 0;
    }

    engine_.orders().update_unit_order(unit_idx, static_cast<i16>(ux + dx), static_cast<i16>(uy + dy), b);
    u->home_x = static_cast<i16>(ux + dx);
    u->home_y = static_cast<i16>(uy + dy);
    u->order_flags |= to_raw(UnitOrder::Home);
    u->order_flags &= static_cast<u8>(~(to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Rally)));
    engine_.ai().add_waypoint(u->region_idx, 1, tx, ty);
    return 1;
}

} // namespace stronghold
