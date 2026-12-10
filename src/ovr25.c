/*
 * OVR_25: AI strategic commander, raid dispatch, dispersion & war declarations
 */
#include <stdlib.h>
#include "strong.h"
#include "globals.h"

#define UNIT_STRIDE  55U
#define UNIT_PTR(i)  ((u8 *)g_units + (u32)(u16)(i) * UNIT_STRIDE)
#define REG_PTR(i)   ((u8 *)g_temp_allocs[(i)])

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

/* Finds a region unit not currently stationed at home that can be sent to (tx, ty). */
i16 ovr25_find_raid_unit(u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty)
{
    i16 tx_m = ovr24_tile_to_map_x(tx);
    i16 hx_m = ovr24_tile_to_map_x(hx);
    u16 i;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx && (u[0x33] & 2U) == 0) {
            i16 ux_m = ovr24_tile_to_map_x(read_i16_le(u + 0x00));
            if ((ux_m == hx_m && read_i16_le(u + 0x02) == hy) ||
                (ovr24_tile_to_map_x(read_i16_le(u + 0x08)) != tx_m ||
                 read_i16_le(u + 0x0A) != ty)) {
                return (i16)i;
            }
        }
    }
    return -1;
}

/* Marks units already heading to (tx, ty) as busy and dispatches up to count more. */
i16 ovr25_dispatch_raid(u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy)
{
    u16 i;
    i16 sent;
    i16 idx;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            if ((ovr24_tile_to_map_x(read_i16_le(u + 0x00)) == ovr24_tile_to_map_x(tx) &&
                 read_i16_le(u + 0x02) == ty) ||
                (ovr24_tile_to_map_x(read_i16_le(u + 0x08)) == ovr24_tile_to_map_x(tx) &&
                 read_i16_le(u + 0x0A) == ty)) {
                u[0x33] |= 8U;
            }
        }
    }

    if (count != 0) {
        sent = 0;
        while (sent < (i16)count &&
               (idx = ovr25_find_raid_unit(reg_idx, hx, hy, tx, ty)) >= 0) {
            u = UNIT_PTR(idx);
            u[0x30] = 0;
            write_i16_le(u + 0x08, tx);
            write_i16_le(u + 0x0A, ty);
            u[0x33] |= 8U;
            sent++;
        }
    }
    return -1;
}

/* Finds the nearest eligible unit belonging to reg_idx to (tx, ty). */
u8 ovr25_find_nearest_unit(u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty)
{
    u16 best_dist = 0xFFFFU;
    i16 tx_m = ovr24_tile_to_map_x(tx);
    u16 i;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            i16 ux_m = ovr24_tile_to_map_x(read_i16_le(u + 0x00));
            u16 dist = (u16)(abs((int)ux_m - (int)tx_m) + abs((int)read_i16_le(u + 0x02) - (int)ty) * 2);
            if (dist != 0 && dist < best_dist &&
                (u[0x33] & 2U) == 0 &&
                (allow_busy != 0 || (u[0x33] & 8U) == 0)) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (u8)(best_dist != 0xFFFFU);
}

/* Ensures at least count units from reg_idx are at or heading to (tx, ty). */
void ovr25_dispatch_units(u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy)
{
    i16 have;
    u16 i;
    u8 *u;

    if (count == 0) {
        return;
    }

    have = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            if ((ovr24_tile_to_map_x(read_i16_le(u + 0x00)) == ovr24_tile_to_map_x(tx) &&
                 read_i16_le(u + 0x02) == ty) ||
                (ovr24_tile_to_map_x(read_i16_le(u + 0x08)) == ovr24_tile_to_map_x(tx) &&
                 read_i16_le(u + 0x0A) == ty)) {
                have++;
                if (mark_busy != 0) {
                    u[0x33] |= 8U;
                }
            }
        }
    }

    while (have < (i16)count && ovr25_find_nearest_unit(&i, mark_busy, reg_idx, tx, ty)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        write_i16_le(u + 0x08, tx);
        write_i16_le(u + 0x0A, ty);
        if (mark_busy != 0) {
            u[0x33] |= 8U;
        }
        have++;
    }
}

/* Dispatches up to count units of reg_idx to waypoint (x, y). */
void ovr25_add_waypoint(u8 reg_idx, u8 kind, i16 x, i16 y)
{
    i16 have;
    u16 i;
    u8 *u;

    if (kind == 0) {
        return;
    }

    have = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            if (ovr24_tile_to_map_x(read_i16_le(u + 0x08)) == ovr24_tile_to_map_x(x) &&
                read_i16_le(u + 0x0A) == y) {
                have++;
            }
        }
    }

    while (have < (i16)kind && ovr25_find_nearest_unit(&i, 2, reg_idx, x, y)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        write_i16_le(u + 0x08, x);
        write_i16_le(u + 0x0A, y);
        have++;
    }
    while (have < (i16)kind && ovr25_find_nearest_unit(&i, 1, reg_idx, x, y)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        write_i16_le(u + 0x08, x);
        write_i16_le(u + 0x0A, y);
        have++;
    }
    while (have < (i16)kind && ovr25_find_nearest_unit(&i, 0, reg_idx, x, y)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        write_i16_le(u + 0x08, x);
        write_i16_le(u + 0x0A, y);
        have++;
    }
}

/* Spiral search for the nearest passable tile.
 * Preserves the original 1993 sign-multiplier quirk (uses sy for both axes). */
u8 ovr25_find_passable_near(i16 *x, i16 *y)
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
                        if (ovr14_tile_passable(cx, cy)) {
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
void ovr25_clear_busy_flags(u8 reg_idx)
{
    u16 i;

    for (i = 0; i < g_unit_count; i++) {
        u8 *u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            u[0x33] &= (u8)~8U;
        }
    }
}

/* Counts forces per region, triggers AI defense/raids/patrols, then disperses crowds. */
void ovr25_ai_strategic_tick(void)
{
    u16 r, u_idx, target_u;
    u16 near_enemy_dist, near_reg_dist;
    i16 home_xm;
    u8 near_reg;
    u8 *reg;
    u8 *u;
    char msg_buf[81];

    for (r = 0; r < g_temp_alloc_count; r++) {
        i16 rx, ry;
        reg = REG_PTR(r);
        if (reg[0x3D] == 0) {
            continue;
        }

        write_u16_le(reg + 0x47, 0);
        write_u16_le(reg + 0x41, 0);
        write_u16_le(reg + 0x43, 0);
        write_u16_le(reg + 0x45, 0);
        near_enemy_dist = 0xFFFFU;
        target_u = 0xFFFFU;
        rx = read_i16_le(reg + 0x39);
        ry = read_i16_le(reg + 0x3B);
        home_xm = ovr24_tile_to_map_x(rx);

        for (u_idx = 0; u_idx < g_unit_count; u_idx++) {
            int dx, dy, dist;
            u = UNIT_PTR(u_idx);
            if (u[0x1A] == (u8)r) {
                dx = abs((int)rx - (int)read_i16_le(u + 0x00));
                dy = abs((int)ry - (int)read_i16_le(u + 0x02));
                write_u16_le(reg + 0x45, (u16)(read_u16_le(reg + 0x45) + 1U));
                if (dx / 2 + dy < 10) {
                    write_u16_le(reg + 0x41, (u16)(read_u16_le(reg + 0x41) + 1U));
                    if (ry == read_i16_le(u + 0x02) &&
                        ovr24_tile_to_map_x(read_i16_le(u + 0x00)) == home_xm) {
                        write_u16_le(reg + 0x47, (u16)(read_u16_le(reg + 0x47) + 1U));
                    }
                }
            } else if (g_unit_defs[u[0x0D]].stats[0] != reg[0x3F]) {
                dx = abs((int)rx - (int)read_i16_le(u + 0x00));
                dy = abs((int)ry - (int)read_i16_le(u + 0x02));
                dist = dx / 2 + dy;
                if ((u16)dist < near_enemy_dist) {
                    target_u = u_idx;
                    near_enemy_dist = (u16)dist;
                }
                if (dist < 10) {
                    write_u16_le(reg + 0x43, (u16)(read_u16_le(reg + 0x43) + 1U));
                }
            }
        }
        write_u16_le(reg + 0x4B, target_u);

        near_reg = 0xFF;
        if (reg[0x40] != 0) {
            near_reg_dist = 0xFFFFU;
            for (u_idx = 0; u_idx < g_temp_alloc_count; u_idx++) {
                u8 *other = REG_PTR(u_idx);
                if (other[0x3F] != reg[0x3F]) {
                    int dx = abs((int)rx - (int)read_i16_le(other + 0x39));
                    int dy = abs((int)ry - (int)read_i16_le(other + 0x3B));
                    u16 d = (u16)(dx / 2 + dy);
                    if (d < near_reg_dist) {
                        near_reg = (u8)u_idx;
                        near_reg_dist = d;
                    }
                }
            }
        }
        reg[0x49] = near_reg;
    }

    for (r = 0; r < g_temp_alloc_count; r++) {
        i16 rx, ry;
        reg = REG_PTR(r);
        if (reg[0x40] == 0 || reg[0x3D] == 0) {
            continue;
        }

        rx = read_i16_le(reg + 0x39);
        ry = read_i16_le(reg + 0x3B);

        ovr25_check_war_trigger((u8)r);

        if (read_i16_le(reg + 0x4B) == -1) {
            near_enemy_dist = 0xFFFFU;
            target_u = 0xFFFFU;
        } else {
            target_u = read_u16_le(reg + 0x4B);
            u = UNIT_PTR(target_u);
            near_enemy_dist = (u16)(abs((int)rx - (int)read_i16_le(u + 0x00)) / 2 +
                                    abs((int)ry - (int)read_i16_le(u + 0x02)));
        }

        if (read_u16_le(reg + 0x43) != 0 && near_enemy_dist < 10U) {
            ovr25_clear_busy_flags((u8)r);
            if (read_u16_le(reg + 0x47) >= 10U && target_u != 0xFFFFU) {
                u = UNIT_PTR(target_u);
                ovr25_dispatch_units((u8)r, 5,
                                     read_i16_le(u + 0x00), read_i16_le(u + 0x02), 1);
            }
            ovr25_dispatch_units((u8)r, 10, rx, ry, 0);
            reg[0x4A] = 1;
        } else if (reg[0x49] != 0xFFU && (reg[0x5D] & 1U) != 0) {
            u8 tgt = reg[0x49];
            u8 *tgt_reg = REG_PTR(tgt);
            i16 trx = read_i16_le(tgt_reg + 0x39);
            i16 try_ = read_i16_le(tgt_reg + 0x3B);
            ovr25_clear_busy_flags((u8)r);
            if (read_u16_le(reg + 0x47) >= 15U) {
                ovr25_dispatch_raid((u8)r, 10, trx, try_, rx, ry);
                if (reg[0x4A] != 2) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf,
                            "Spies report %s heading towards stronghold. (%d, %d)",
                            g_unit_defs[reg[0x3E]].name,
                            (int)ovr24_tile_to_map_x(trx),
                            (int)try_),
                        g_screen_fb);
                }
            }
            ovr25_dispatch_units((u8)r, 15, rx, ry, 0);
            reg[0x4A] = 2;
        } else if (read_u16_le(reg + 0x47) < 10U) {
            ovr25_dispatch_units((u8)r, 10, rx, ry, 0);
            reg[0x4A] = 0;
        } else {
            i16 pwr;
            reg[0x4A] = 0;
            pwr = ovr25_monster_power(reg[0x3E]);
            if ((i16)g_world_state_91e6 < pwr) {
                i16 px = (i16)(rx - 20 + (i16)ovr17_rand_range(40));
                i16 py = (i16)(ry - 10 + (i16)ovr17_rand_range(20));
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
                ovr25_add_waypoint((u8)r, 1, px, py);
            }
        }
    }

    ovr25_disperse_crowds();
}

u8 ovr25_tile_has_bldg(i16 x, i16 y)
{
    i16 mx = ovr24_tile_to_map_x(x);
    i16 dx;

    if (mx + 3 < 148 && mx >= 0 && y < 60 && y >= 0) {
        for (dx = -2; dx < 2; dx++) {
            u16 obj = g_map_objs[(i32)(mx + dx) * 60 + y];
            u8 bldg_id = g_tile_defs[(u32)obj * 9U];
            if (bldg_id < 0xF8U && g_bldg_defs[bldg_id].field_0c != 0) {
                return 1;
            }
        }
    }
    return 0;
}

/* Counts same-side units on tile (x, y), returning 0xFF if an enemy is present. */
i16 ovr25_count_tile_units(i16 x, i16 y, char is_enemy, u8 *has_home)
{
    i16 xm = ovr24_tile_to_map_x(x);
    i16 count = 0;
    u16 i;
    u8 *u;

    *has_home = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((u[0x33] & 2U) != 0 &&
            ovr24_tile_to_map_x(read_i16_le(u + 0x04)) == xm &&
            read_i16_le(u + 0x06) == y) {
            *has_home = 1;
        }
        if (ovr24_tile_to_map_x(read_i16_le(u + 0x00)) == xm &&
            read_i16_le(u + 0x02) == y) {
            if ((char)g_unit_defs[u[0x0D]].stats[0] != is_enemy) {
                return 0xFF;
            }
            count++;
        }
    }
    return count;
}

/* Nudges idle stacked units onto less-crowded adjacent tiles. */
void ovr25_disperse_crowds(void)
{
    u16 i, j;
    u16 pick;
    u16 stack_cnt;
    u8 reg_idx, unit_id;
    char is_enemy;
    u8 has_home;
    i16 xm, nx, ny;
    u8 start_dir, dir;
    u8 *u;
    u8 *u2;

    for (i = 0; i < g_unit_count; i++) {
        UNIT_PTR(i)[0x19] = 0;
    }

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x19] != 0) {
            continue;
        }
        u[0x19] = 1;
        reg_idx = u[0x1A];
        unit_id = u[0x0D];
        is_enemy = (char)g_unit_defs[unit_id].stats[0];

        if ((u[0x18] == 0 && is_enemy == 0) ||
            (is_enemy != 0 && reg_idx != 0xFFU && REG_PTR(reg_idx)[0x4A] == 0)) {
            xm = ovr24_tile_to_map_x(read_i16_le(u + 0x00));
            if (read_i16_le(u + 0x08) == 0 && read_i16_le(u + 0x0A) == 0 &&
                (u[0x33] & 3U) == 0) {
                pick = i;
            } else {
                pick = 0xFFFFU;
            }

            stack_cnt = 1;
            for (j = (u16)(i + 1U); j < g_unit_count; j++) {
                u2 = UNIT_PTR(j);
                if (ovr24_tile_to_map_x(read_i16_le(u2 + 0x00)) == xm &&
                    read_i16_le(u2 + 0x02) == read_i16_le(u + 0x02)) {
                    u2[0x19] = 1;
                    if (read_i16_le(u2 + 0x08) == 0 && read_i16_le(u2 + 0x0A) == 0 &&
                        u2[0x18] == 0 &&
                        (char)g_unit_defs[u2[0x0D]].stats[0] == is_enemy) {
                        stack_cnt++;
                        if ((u2[0x33] & 3U) == 0) {
                            pick = j;
                        }
                    }
                }
            }

            if (pick != 0xFFFFU && stack_cnt > 1U) {
                u8 *up = UNIT_PTR(pick);
                start_dir = (u8)ovr17_rand_range(4);
                dir = start_dir;
                do {
                    nx = ovr24_tile_to_map_x((i16)(read_i16_le(up + 0x00) + g_dir_dx[dir] * 4));
                    ny = (i16)(read_i16_le(up + 0x02) + g_dir_dy[dir]);
                    if (ovr14_tile_passable(nx, ny)) {
                        u16 adj_cnt = (u16)ovr25_count_tile_units(nx, ny, is_enemy, &has_home);
                        if (adj_cnt < stack_cnt) {
                            write_i16_le(up + 0x08, nx);
                            write_i16_le(up + 0x0A, ny);
                            if (is_enemy == 0 && has_home == 0) {
                                write_i16_le(up + 0x04, nx);
                                write_i16_le(up + 0x06, ny);
                                up[0x33] = 2;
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
void ovr25_on_unit_casualty(u8 reg_idx)
{
    u8 *reg;
    u8 unit_id;
    u16 pwr;
    char msg_buf[81];

    if (reg_idx == 0xFFU) {
        return;
    }
    reg = REG_PTR(reg_idx);
    if (reg[0x3F] != 0 && read_i16_le(reg + 0x5E) == 0) {
        unit_id = reg[0x3E];
        pwr = (u16)((u16)g_unit_defs[unit_id].extra[22] +
                    (u16)g_unit_defs[unit_id].extra[23] +
                    (u16)g_unit_defs[unit_id].extra[24]);
        if (pwr < g_world_state_91e6 && (reg[0x5D] & 1U) == 0 &&
            (i16)ovr17_rand_range(100) < (i16)(g_world_state_91e6 - pwr)) {
            write_u16_le(reg + 0x5E, 25);
            ovr11_play_music(0x52, 0);
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is attacking.",
                                   ovr15_capitalize_temp((char *)reg)),
                g_combat_msg_fb);
            reg[0x5D] |= 1U;
        }
    }
}

/* Returns sum of monster threat ratings (extra[22..24], UnitDef +0x42..+0x44). */
i16 ovr25_monster_power(u8 unit_type)
{
    return (i16)((i16)g_unit_defs[unit_type].extra[22] +
                 (i16)g_unit_defs[unit_type].extra[23] +
                 (i16)g_unit_defs[unit_type].extra[24]);
}

/* Periodic chance for a strong monster lord to launch an attack on a neighbor. */
void ovr25_check_war_trigger(u8 reg_idx)
{
    u8 *reg = REG_PTR(reg_idx);
    i16 pwr = ovr25_monster_power(reg[0x3E]);
    u8 target;
    u16 tgt_units;
    char msg_buf[81];

    if (pwr < (i16)g_world_state_91e6 &&
        read_i16_le(reg + 0x5E) == 0 &&
        reg[0x40] != 0 &&
        (reg[0x5D] & 1U) == 0 &&
        read_u16_le(reg + 0x45) >= 10U &&
        reg[0x49] != 0xFFU) {
        target = reg[0x49];
        tgt_units = read_u16_le(REG_PTR(target) + 0x45);
        if ((tgt_units < 80U || ovr17_rand_range(40) == 0) && reg[0x2A] >= 9) {
            u8 roll;
            if (tgt_units < 40U) {
                if (tgt_units < 20U) {
                    return;
                }
                roll = (u8)ovr17_rand_range(120);
            } else {
                roll = (u8)ovr17_rand_range(80);
            }
            if (roll == 0) {
                ovr11_play_music(0x52, 0);
                write_u16_le(reg + 0x5E, 25);
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "Intelligence reports %s attacking.",
                                       ovr15_capitalize_temp((char *)reg)),
                    g_combat_msg_fb);
                reg[0x5D] |= 1U;
            }
        }
    }
}

/* Decrements enemy attack/cooldown timer; switches attack state to cooldown. */
void ovr25_tick_war_timer(i16 reg_idx)
{
    u8 *reg = REG_PTR(reg_idx);
    i16 timer;

    if (reg[0x3F] != 0) {
        timer = read_i16_le(reg + 0x5E);
        if (timer != 0) {
            timer--;
            write_i16_le(reg + 0x5E, timer);
            if ((reg[0x5D] & 1U) != 0 && timer == 0) {
                write_i16_le(reg + 0x5E, 10);
                reg[0x5D] &= (u8)~1U;
            }
        }
    }
}
