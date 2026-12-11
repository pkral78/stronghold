/*
 * OVR_25: AI strategic commander, raid dispatch, dispersion & war declarations
 * Original segment: 5905:0000..1be8 (7,145 bytes, 15 functions)
 */
#include <stdlib.h>
#include "strong.h"
#include "globals.h"

#define UNIT_STRIDE  55
#define UNIT_PTR(i)  ((byte far *)g_units + (word)(i) * UNIT_STRIDE)
#define REG_PTR(i)   ((byte far *)g_temp_allocs[(i)])

/* -------------------------------------------------------------------------
 * ovr25_find_raid_unit @ 5905:0000 (thunk 07)
 * Finds a region unit not currently stationed at home that can be sent to (tx, ty).
 * ------------------------------------------------------------------------- */
int far ovr25_find_raid_unit(byte reg_idx, int hx, int hy, int tx, int ty)
{
    int tx_m = ovr24_tile_to_map_x(tx);
    int hx_m = ovr24_tile_to_map_x(hx);
    word i;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx && (u[0x33] & 2) == 0) {
            int ux_m = ovr24_tile_to_map_x(*(int far *)(u + 0x00));
            if ((ux_m == hx_m && *(int far *)(u + 0x02) == hy) ||
                (ovr24_tile_to_map_x(*(int far *)(u + 0x08)) != tx_m ||
                 *(int far *)(u + 0x0A) != ty)) {
                return (int)i;
            }
        }
    }
    return -1;
}

/* -------------------------------------------------------------------------
 * ovr25_dispatch_raid @ 5905:00ff (thunk 08)
 * Marks units already heading to (tx, ty) as busy and dispatches up to count more.
 * ------------------------------------------------------------------------- */
int far ovr25_dispatch_raid(byte reg_idx, byte count, int tx, int ty, int hx, int hy)
{
    word i;
    int sent;
    int idx;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            if ((ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == ovr24_tile_to_map_x(tx) &&
                 *(int far *)(u + 0x02) == ty) ||
                (ovr24_tile_to_map_x(*(int far *)(u + 0x08)) == ovr24_tile_to_map_x(tx) &&
                 *(int far *)(u + 0x0A) == ty)) {
                u[0x33] |= 8;
            }
        }
    }

    if (count != 0) {
        sent = 0;
        while (sent < (int)count &&
               (idx = ovr25_find_raid_unit(reg_idx, hx, hy, tx, ty)) >= 0) {
            u = UNIT_PTR(idx);
            u[0x30] = 0;
            *(int far *)(u + 0x08) = tx;
            *(int far *)(u + 0x0A) = ty;
            u[0x33] |= 8;
            sent++;
        }
    }
    return -1;
}

/* -------------------------------------------------------------------------
 * ovr25_find_nearest_unit @ 5905:028d (thunk 09)
 * Finds the nearest eligible unit belonging to reg_idx to (tx, ty).
 * ------------------------------------------------------------------------- */
byte far ovr25_find_nearest_unit(word far *out_idx, byte allow_busy, byte reg_idx, int tx, int ty)
{
    word best_dist = 0xFFFFU;
    int tx_m = ovr24_tile_to_map_x(tx);
    word i;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            int ux_m = ovr24_tile_to_map_x(*(int far *)(u + 0x00));
            word dist = (word)(abs(ux_m - tx_m) + abs(*(int far *)(u + 0x02) - ty) * 2);
            if (dist != 0 && dist < best_dist &&
                (u[0x33] & 2) == 0 &&
                (allow_busy != 0 || (u[0x33] & 8) == 0)) {
                *out_idx = i;
                best_dist = dist;
            }
        }
    }
    return (byte)(best_dist != 0xFFFFU);
}

/* -------------------------------------------------------------------------
 * ovr25_dispatch_units @ 5905:038d (thunk 10)
 * Ensures at least count units from reg_idx are at or heading to (tx, ty).
 * ------------------------------------------------------------------------- */
void far ovr25_dispatch_units(byte reg_idx, byte count, int tx, int ty, byte mark_busy)
{
    int have;
    word i;
    byte far *u;

    if (count == 0) {
        return;
    }

    have = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            if ((ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == ovr24_tile_to_map_x(tx) &&
                 *(int far *)(u + 0x02) == ty) ||
                (ovr24_tile_to_map_x(*(int far *)(u + 0x08)) == ovr24_tile_to_map_x(tx) &&
                 *(int far *)(u + 0x0A) == ty)) {
                have++;
                if (mark_busy != 0) {
                    u[0x33] |= 8;
                }
            }
        }
    }

    while (have < (int)count && ovr25_find_nearest_unit(&i, mark_busy, reg_idx, tx, ty)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        *(int far *)(u + 0x08) = tx;
        *(int far *)(u + 0x0A) = ty;
        if (mark_busy != 0) {
            u[0x33] |= 8;
        }
        have++;
    }
}

/* -------------------------------------------------------------------------
 * ovr25_add_waypoint @ 5905:0530 (thunk 00)
 * Dispatches up to count units of reg_idx to waypoint (x, y).
 * ------------------------------------------------------------------------- */
void far ovr25_add_waypoint(byte reg_idx, byte kind, int x, int y)
{
    int have;
    word i;
    byte far *u;

    if (kind == 0) {
        return;
    }

    have = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            if (ovr24_tile_to_map_x(*(int far *)(u + 0x08)) == ovr24_tile_to_map_x(x) &&
                *(int far *)(u + 0x0A) == y) {
                have++;
            }
        }
    }

    while (have < (int)kind && ovr25_find_nearest_unit(&i, 2, reg_idx, x, y)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        *(int far *)(u + 0x08) = x;
        *(int far *)(u + 0x0A) = y;
        have++;
    }
    while (have < (int)kind && ovr25_find_nearest_unit(&i, 1, reg_idx, x, y)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        *(int far *)(u + 0x08) = x;
        *(int far *)(u + 0x0A) = y;
        have++;
    }
    while (have < (int)kind && ovr25_find_nearest_unit(&i, 0, reg_idx, x, y)) {
        u = UNIT_PTR(i);
        u[0x30] = 0;
        *(int far *)(u + 0x08) = x;
        *(int far *)(u + 0x0A) = y;
        have++;
    }
}

/* -------------------------------------------------------------------------
 * ovr25_find_passable_near @ 5905:0722 (thunk 11)
 * Spiral search for the nearest passable tile.
 * Preserves the original 1993 sign-multiplier quirk (uses sy for both axes).
 * ------------------------------------------------------------------------- */
byte far ovr25_find_passable_near(int far *x, int far *y)
{
    int bx = *x;
    int by = *y;
    word r, dx, dy;
    signed char sx, sy;

    for (r = 0; r < 100; r++) {
        for (dx = 0; dx <= r; dx++) {
            for (dy = 0; dy <= r; dy++) {
                for (sx = -1; sx <= -1 || (dx != 0 && sx <= 1); sx += 2) {
                    for (sy = -1; sy <= -1 || (dy != 0 && sy <= 1); sy += 2) {
                        if (ovr14_tile_passable(bx + (int)dx * (int)sy,
                                                by + (int)dy * (int)sy)) {
                            *x = bx + (int)dx * (int)sy;
                            *y = by + (int)dy * (int)sy;
                            return 1;
                        }
                    }
                }
            }
        }
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr25_clear_busy_flags @ 5905:080f (thunk 12)
 * Clears the bit-3 busy/raid flag on all units belonging to reg_idx.
 * ------------------------------------------------------------------------- */
void far ovr25_clear_busy_flags(byte reg_idx)
{
    word i;

    for (i = 0; i < g_unit_count; i++) {
        byte far *u = UNIT_PTR(i);
        if (u[0x1A] == reg_idx) {
            u[0x33] &= (byte)~8;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr25_ai_strategic_tick @ 5905:085d (thunk 01)
 * Counts forces per region, triggers AI defense/raids/patrols, then disperses crowds.
 * ------------------------------------------------------------------------- */
void far ovr25_ai_strategic_tick(void)
{
    word r, u_idx, target_u;
    word near_enemy_dist, near_reg_dist;
    int home_xm;
    byte near_reg;
    byte far *reg;
    byte far *u;
    char msg_buf[81];

    for (r = 0; r < g_temp_alloc_count; r++) {
        reg = REG_PTR(r);
        if (reg[0x3D] == 0) {
            continue;
        }

        *(word far *)(reg + 0x47) = 0;
        *(word far *)(reg + 0x41) = 0;
        *(word far *)(reg + 0x43) = 0;
        *(word far *)(reg + 0x45) = 0;
        near_enemy_dist = 0xFFFFU;
        target_u = 0xFFFFU;
        home_xm = ovr24_tile_to_map_x(*(int far *)(reg + 0x39));

        for (u_idx = 0; u_idx < g_unit_count; u_idx++) {
            int dx, dy, dist;
            u = UNIT_PTR(u_idx);
            if (u[0x1A] == (byte)r) {
                dx = abs(*(int far *)(reg + 0x39) - *(int far *)(u + 0x00));
                dy = abs(*(int far *)(reg + 0x3B) - *(int far *)(u + 0x02));
                (*(word far *)(reg + 0x45))++;
                if (dx / 2 + dy < 10) {
                    (*(word far *)(reg + 0x41))++;
                    if (*(int far *)(reg + 0x3B) == *(int far *)(u + 0x02) &&
                        ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == home_xm) {
                        (*(word far *)(reg + 0x47))++;
                    }
                }
            } else if (g_unit_defs[u[0x0D]].stats[0] != reg[0x3F]) {
                dx = abs(*(int far *)(reg + 0x39) - *(int far *)(u + 0x00));
                dy = abs(*(int far *)(reg + 0x3B) - *(int far *)(u + 0x02));
                dist = dx / 2 + dy;
                if ((word)dist < near_enemy_dist) {
                    target_u = u_idx;
                    near_enemy_dist = (word)dist;
                }
                if (dist < 10) {
                    (*(word far *)(reg + 0x43))++;
                }
            }
        }
        *(word far *)(reg + 0x4B) = target_u;

        near_reg = 0xFF;
        if (reg[0x40] != 0) {
            near_reg_dist = 0xFFFFU;
            for (u_idx = 0; u_idx < g_temp_alloc_count; u_idx++) {
                byte far *other = REG_PTR(u_idx);
                if (other[0x3F] != reg[0x3F]) {
                    int dx = abs(*(int far *)(reg + 0x39) - *(int far *)(other + 0x39));
                    int dy = abs(*(int far *)(reg + 0x3B) - *(int far *)(other + 0x3B));
                    word d = (word)(dx / 2 + dy);
                    if (d < near_reg_dist) {
                        near_reg = (byte)u_idx;
                        near_reg_dist = d;
                    }
                }
            }
        }
        reg[0x49] = near_reg;
    }

    for (r = 0; r < g_temp_alloc_count; r++) {
        reg = REG_PTR(r);
        if (reg[0x40] == 0 || reg[0x3D] == 0) {
            continue;
        }

        ovr25_check_war_trigger((byte)r);

        if (*(int far *)(reg + 0x4B) == -1) {
            near_enemy_dist = 0xFFFFU;
        } else {
            target_u = *(word far *)(reg + 0x4B);
            u = UNIT_PTR(target_u);
            near_enemy_dist = (word)(abs(*(int far *)(reg + 0x39) - *(int far *)(u + 0x00)) / 2 +
                                     abs(*(int far *)(reg + 0x3B) - *(int far *)(u + 0x02)));
        }

        if (*(word far *)(reg + 0x43) != 0 && near_enemy_dist < 10) {
            ovr25_clear_busy_flags((byte)r);
            if (*(word far *)(reg + 0x47) >= 10) {
                u = UNIT_PTR(target_u);
                ovr25_dispatch_units((byte)r, 5,
                                     *(int far *)(u + 0x00), *(int far *)(u + 0x02), 1);
            }
            ovr25_dispatch_units((byte)r, 10,
                                 *(int far *)(reg + 0x39), *(int far *)(reg + 0x3B), 0);
            reg[0x4A] = 1;
        } else if (reg[0x49] != 0xFF && (reg[0x5D] & 1) != 0) {
            byte tgt = reg[0x49];
            byte far *tgt_reg = REG_PTR(tgt);
            ovr25_clear_busy_flags((byte)r);
            if (*(word far *)(reg + 0x47) >= 15) {
                ovr25_dispatch_raid((byte)r, 10,
                                    *(int far *)(tgt_reg + 0x39), *(int far *)(tgt_reg + 0x3B),
                                    *(int far *)(reg + 0x39), *(int far *)(reg + 0x3B));
                if (reg[0x4A] != 2) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf,
                            "Spies report %s heading towards stronghold. (%d, %d)",
                            g_unit_defs[reg[0x3E]].name,
                            ovr24_tile_to_map_x(*(int far *)(tgt_reg + 0x39)),
                            *(int far *)(tgt_reg + 0x3B)),
                        VGA_SEG);
                }
            }
            ovr25_dispatch_units((byte)r, 15,
                                 *(int far *)(reg + 0x39), *(int far *)(reg + 0x3B), 0);
            reg[0x4A] = 2;
        } else if (*(word far *)(reg + 0x47) < 10) {
            ovr25_dispatch_units((byte)r, 10,
                                 *(int far *)(reg + 0x39), *(int far *)(reg + 0x3B), 0);
            reg[0x4A] = 0;
        } else {
            int pwr;
            reg[0x4A] = 0;
            pwr = ovr25_monster_power(reg[0x3E]);
            if ((int)g_world_state_91e6 < pwr) {
                int px = *(int far *)(reg + 0x39) - 20 + (int)ovr17_rand_range(40);
                int py = *(int far *)(reg + 0x3B) - 10 + (int)ovr17_rand_range(20);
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
                ovr25_add_waypoint((byte)r, 1, px, py);
            }
        }
    }

    ovr25_disperse_crowds();
}

/* -------------------------------------------------------------------------
 * ovr25_tile_has_bldg @ 5905:112d (thunk 13)
 * ------------------------------------------------------------------------- */
byte far ovr25_tile_has_bldg(int x, int y)
{
    int mx = ovr24_tile_to_map_x(x);
    int dx;

    if (mx + 3 < 148 && mx >= 0 && y < 60 && y >= 0) {
        for (dx = -2; dx < 2; dx++) {
            word obj = g_map_objs[(mx + dx) * 60 + y];
            byte bldg_id = g_tile_defs[obj * 9];
            if (bldg_id < 0xF8 && g_bldg_defs[bldg_id].field_0c != 0) {
                return 1;
            }
        }
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr25_count_tile_units @ 5905:11cb (thunk 14)
 * Counts same-side units on tile (x, y), returning 0xFF if an enemy is present.
 * ------------------------------------------------------------------------- */
int far ovr25_count_tile_units(int x, int y, char is_enemy, byte far *has_home)
{
    int xm = ovr24_tile_to_map_x(x);
    int count = 0;
    word i;
    byte far *u;

    *has_home = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((u[0x33] & 2) != 0 &&
            ovr24_tile_to_map_x(*(int far *)(u + 0x04)) == xm &&
            *(int far *)(u + 0x06) == y) {
            *has_home = 1;
        }
        if (ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == xm &&
            *(int far *)(u + 0x02) == y) {
            if ((char)g_unit_defs[u[0x0D]].stats[0] != is_enemy) {
                return 0xFF;
            }
            count++;
        }
    }
    return count;
}

/* -------------------------------------------------------------------------
 * ovr25_disperse_crowds @ 5905:12de (thunk 06)
 * Nudges idle stacked units onto less-crowded adjacent tiles.
 * ------------------------------------------------------------------------- */
void far ovr25_disperse_crowds(void)
{
    word i, j;
    word pick;
    word stack_cnt;
    byte reg_idx, unit_id;
    char is_enemy;
    byte has_home;
    int xm, nx, ny;
    byte start_dir, dir;
    byte far *u;
    byte far *u2;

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
            (is_enemy != 0 && REG_PTR(reg_idx)[0x4A] == 0)) {
            xm = ovr24_tile_to_map_x(*(int far *)(u + 0x00));
            if (*(int far *)(u + 0x08) == 0 && *(int far *)(u + 0x0A) == 0 &&
                (u[0x33] & 3) == 0) {
                pick = i;
            } else {
                pick = 0xFFFFU;
            }

            stack_cnt = 1;
            for (j = i + 1; j < g_unit_count; j++) {
                u2 = UNIT_PTR(j);
                if (ovr24_tile_to_map_x(*(int far *)(u2 + 0x00)) == xm &&
                    *(int far *)(u2 + 0x02) == *(int far *)(u + 0x02)) {
                    u2[0x19] = 1;
                    if (*(int far *)(u2 + 0x08) == 0 && *(int far *)(u2 + 0x0A) == 0 &&
                        u2[0x18] == 0 &&
                        (char)g_unit_defs[u2[0x0D]].stats[0] == is_enemy) {
                        stack_cnt++;
                        if ((u2[0x33] & 3) == 0) {
                            pick = j;
                        }
                    }
                }
            }

            if (pick != 0xFFFFU && stack_cnt > 1) {
                byte far *up = UNIT_PTR(pick);
                start_dir = (byte)ovr17_rand_range(4);
                dir = start_dir;
                do {
                    nx = ovr24_tile_to_map_x(*(int far *)(up + 0x00) + g_dir_dx[dir] * 4);
                    ny = *(int far *)(up + 0x02) + g_dir_dy[dir];
                    if (ovr14_tile_passable(nx, ny)) {
                        word adj_cnt = (word)ovr25_count_tile_units(nx, ny, is_enemy, &has_home);
                        if (adj_cnt < stack_cnt) {
                            *(int far *)(up + 0x08) = nx;
                            *(int far *)(up + 0x0A) = ny;
                            if (is_enemy == 0 && has_home == 0) {
                                *(int far *)(up + 0x04) = nx;
                                *(int far *)(up + 0x06) = ny;
                                up[0x33] = 2;
                            }
                        }
                        break;
                    }
                    dir = (byte)((dir + 1) & 3);
                } while (dir != start_dir);
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr25_on_unit_casualty @ 5905:173b (thunk 02)
 * Chance for an enemy stronghold to declare war when one of its units dies.
 * ------------------------------------------------------------------------- */
void far ovr25_on_unit_casualty(byte reg_idx)
{
    byte far *reg;
    byte unit_id;
    word pwr;
    char msg_buf[81];

    if (reg_idx == 0xFF) {
        return;
    }
    reg = REG_PTR(reg_idx);
    if (reg[0x3F] != 0 && *(int far *)(reg + 0x5E) == 0) {
        unit_id = reg[0x3E];
        pwr = (word)g_unit_defs[unit_id].extra[22] +
              (word)g_unit_defs[unit_id].extra[23] +
              (word)g_unit_defs[unit_id].extra[24];
        if (pwr < g_world_state_91e6 && (reg[0x5D] & 1) == 0 &&
            (int)ovr17_rand_range(100) < (int)(g_world_state_91e6 - pwr)) {
            *(word far *)(reg + 0x5E) = 25;
            ovr11_play_music(0x52, 0);
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is attacking.",
                                   ovr15_capitalize_temp((char far *)reg)),
                g_combat_msg_seg);
            reg[0x5D] |= 1;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr25_monster_power @ 5905:18cc (thunk 04)
 * Returns sum of monster threat ratings (extra[22..24], UnitDef +0x42..+0x44).
 * ------------------------------------------------------------------------- */
int far ovr25_monster_power(byte unit_type)
{
    return (int)g_unit_defs[unit_type].extra[22] +
           (int)g_unit_defs[unit_type].extra[23] +
           (int)g_unit_defs[unit_type].extra[24];
}

/* -------------------------------------------------------------------------
 * ovr25_check_war_trigger @ 5905:1929 (thunk 05)
 * Periodic chance for a strong monster lord to launch an attack on a neighbor.
 * ------------------------------------------------------------------------- */
void far ovr25_check_war_trigger(byte reg_idx)
{
    byte far *reg = REG_PTR(reg_idx);
    int pwr = ovr25_monster_power(reg[0x3E]);
    byte target;
    word tgt_units;
    char msg_buf[81];

    if (pwr < (int)g_world_state_91e6 &&
        *(int far *)(reg + 0x5E) == 0 &&
        reg[0x40] != 0 &&
        (reg[0x5D] & 1) == 0 &&
        *(word far *)(reg + 0x45) >= 10 &&
        reg[0x49] != 0xFF) {
        target = reg[0x49];
        tgt_units = *(word far *)(REG_PTR(target) + 0x45);
        if ((tgt_units < 80 || ovr17_rand_range(40) == 0) && reg[0x2A] >= 9) {
            byte roll;
            if (tgt_units < 40) {
                if (tgt_units < 20) {
                    return;
                }
                roll = (byte)ovr17_rand_range(120);
            } else {
                roll = (byte)ovr17_rand_range(80);
            }
            if (roll == 0) {
                ovr11_play_music(0x52, 0);
                *(word far *)(reg + 0x5E) = 25;
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "Intelligence reports %s attacking.",
                                       ovr15_capitalize_temp((char far *)reg)),
                    g_combat_msg_seg);
                reg[0x5D] |= 1;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr25_tick_war_timer @ 5905:1b48 (thunk 03)
 * Decrements enemy attack/cooldown timer; switches attack state to cooldown.
 * ------------------------------------------------------------------------- */
void far ovr25_tick_war_timer(int reg_idx)
{
    byte far *reg = REG_PTR(reg_idx);

    if (reg[0x3F] != 0 && *(int far *)(reg + 0x5E) != 0) {
        (*(int far *)(reg + 0x5E))--;
        if ((reg[0x5D] & 1) != 0 && *(int far *)(reg + 0x5E) == 0) {
            *(int far *)(reg + 0x5E) = 10;
            reg[0x5D] &= (byte)~1;
        }
    }
}
