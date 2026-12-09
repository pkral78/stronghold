/*
 * OVR_30: Enemy wave spawner, monster selector, and lord/lair creation.
 * Original overlay 30 (seg 0x5ed7, 2,787 bytes, 7 functions).
 */
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* ------------------------------------------------------------------ *
 * 0000: ovr30_wave2_unit_count  (thunk 06)                           *
 * Computes units per wave-2 lair (1..10) from difficulty table.      *
 * ------------------------------------------------------------------ */
word far ovr30_wave2_unit_count(void)
{
    word cnt;
    byte div_val;

    div_val = g_anim_counts[28 + g_difficulty];
    if (div_val == 0) {
        return 10;
    }
    cnt = (word)(60UL / (dword)div_val);
    if (cnt == 0) {
        cnt = 1;
    }
    if (cnt > 9) {
        cnt = 10;
    }
    return cnt;
}

/* ------------------------------------------------------------------ *
 * 004e: ovr30_spawn_enemy_wave  (thunk 00)                           *
 * Spawns enemy wave 1 (3 tiers) or wave 2 (+ boss on difficulty > 1).*
 * ------------------------------------------------------------------ */
void far ovr30_spawn_enemy_wave(byte flags)
{
    char msg[121];
    byte n;

    if (g_world_flag_9210 >= 2) {
        return;
    }
    g_world_flag_9210++;

    if (g_world_flag_9210 == 1) {
        n = (byte)(g_anim_counts[3 + g_difficulty] +
                   (byte)ovr17_rand_range(g_anim_counts[7 + g_difficulty] + 1));
        while (n--) {
            ovr30_create_lord(ovr30_pick_monster_type(0), 1, 1, 25);
        }

        /* Original 1993 code indexes 0x5dcf (7 + g_difficulty) here too */
        n = (byte)(g_anim_counts[11 + g_difficulty] +
                   (byte)ovr17_rand_range(g_anim_counts[7 + g_difficulty] + 1));
        while (n--) {
            ovr30_create_lord(ovr30_pick_monster_type(1), 1, 1, 25);
        }

        n = (byte)(g_anim_counts[19 + g_difficulty] +
                   (byte)ovr17_rand_range(g_anim_counts[23 + g_difficulty] + 1));
        while (n--) {
            ovr30_create_lord(ovr30_pick_monster_type(2), 1, 1, 0);
        }
    } else {
        n = g_anim_counts[27 + g_difficulty];
        while (n--) {
            ovr30_create_lord(ovr30_pick_monster_type(3), 1, 1, 0);
        }
        if (g_difficulty > 1) {
            ovr30_create_lord(ovr30_pick_monster_type(4), 1, 1, 0);
        }
        if (flags & 1) {
            ovr02_show_msg_modal("All enemies destroyed.", VGA_SEG);
            ovr02_wait_ticks((dword)g_msg_delay * 2UL + 54UL);
        }
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "Next wave of enemies appear.", (int)g_world_flag_9210 + 1),
            VGA_SEG
        );
        ovr02_wait_ticks((dword)g_msg_delay * 2UL + 54UL);
    }

    if ((flags & 2) == 0) {
        ovr10_refresh_2d_views();
    }
}

/* ------------------------------------------------------------------ *
 * 025d: ovr30_pick_monster_type  (thunk 05)                          *
 * Selects a random enemy unit ID within HD tier `tier` (4 = boss).   *
 * ------------------------------------------------------------------ */
byte far ovr30_pick_monster_type(byte tier)
{
    byte min_hd[4];
    byte max_hd[4];
    byte m;

    min_hd[0] = g_anim_counts[36];
    min_hd[1] = g_anim_counts[37];
    min_hd[2] = g_anim_counts[38];
    min_hd[3] = g_anim_counts[39];
    max_hd[0] = g_anim_counts[40];
    max_hd[1] = g_anim_counts[41];
    max_hd[2] = g_anim_counts[42];
    max_hd[3] = g_anim_counts[43];

    if (tier == 4) {
        return 0x29;
    }

    for (;;) {
        do {
            m = (byte)ovr17_rand_range(42);
        } while (m == 0x29);

        if (g_unit_defs[m].stats[0] != 0 &&
            g_unit_defs[m].extra[0x27] >= min_hd[tier] &&
            g_unit_defs[m].extra[0x27] <= max_hd[tier]) {
            return m;
        }
    }
}

/* ------------------------------------------------------------------ *
 * 031d: ovr30_get_enemy_slot  (thunk 01)                             *
 * Maps monster HD/level to difficulty slot 0 (<5), 1 (5..8), 2 (9+). *
 * ------------------------------------------------------------------ */
byte far ovr30_get_enemy_slot(byte hd)
{
    if (hd < 5) {
        return 0;
    }
    if (hd < 9) {
        return 1;
    }
    return 2;
}

/* ------------------------------------------------------------------ *
 * 0339: ovr30_init_enemy_region  (thunk 03)                          *
 * Allocates and initializes an enemy lord region struct at `(x, y)`. *
 * ------------------------------------------------------------------ */
byte far ovr30_init_enemy_region(byte monster_id, int x, int y)
{
    byte far *reg;
    word slot;

    slot = 0;
    while (slot < (word)g_temp_alloc_count &&
           ((byte far *)g_temp_allocs[slot])[0x28] != 0) {
        slot++;
    }

    if (slot < (word)g_temp_alloc_count) {
        reg = (byte far *)g_temp_allocs[slot];
    } else {
        if (g_temp_alloc_count >= 80) {
            fatal_error(0x21);
        }
        if (!g_suppress_msgs) {
            ovr11_purge_sound(1);
        }
        reg = (byte far *)ovr17_alloc(0xAEUL);
        slot = g_temp_alloc_count;
        g_temp_allocs[g_temp_alloc_count++] = reg;
    }

    memset(reg, 0, 0xAE);
    strcpy((char far *)reg, g_unit_defs[monster_id].name);
    reg[0x3D] = 1;
    *(int far *)(reg + 0x39) = x;
    *(int far *)(reg + 0x3B) = y;
    reg[0x3E] = monster_id;
    reg[0x2F] = 0xFF;
    reg[0x30] = 3;
    reg[0x34] = (byte)ovr17_rand_range(1);
    ovr21_roll_lord_stats(reg);

    if ((signed char)g_unit_defs[monster_id].extra[0x27] != -1) {
        reg[0x2A] = g_unit_defs[monster_id].extra[0x27];
    }
    if ((*(word far *)(&g_unit_defs[monster_id].extra[0x14]) & 0x0800) != 0) {
        reg[0x2D] = 18;
    }
    reg[0x3F] = g_unit_defs[monster_id].stats[0];
    reg[0x33] = g_unit_defs[monster_id].extra[0x19];
    reg[0x31] = g_unit_defs[monster_id].extra[0x0F];
    reg[0x32] = reg[0x31];
    reg[0x28] |= 0x16;
    reg[0x40] = 1;
    *(dword far *)(reg + 0x56) = 100UL;
    reg[0x89] = 0xFF;

    ovr22_init_region_ai((byte)slot);
    return (byte)slot;
}

/* ------------------------------------------------------------------ *
 * 05a5: ovr30_create_lord  (thunk 02)                                *
 * Places `count` enemy strongholds of `unit_id`, spawning initial    *
 * garrison units, lair building, and optional corrupted terrain.     *
 * ------------------------------------------------------------------ */
byte far ovr30_create_lord(byte unit_id, int count, char mode, byte scatter_pct)
{
    int tries;
    int min_dist;
    int lo;
    int hi;
    int x;
    int y;
    int i;
    int k;
    int overlap;
    byte retry;
    byte reg_idx;
    byte far *reg;
    byte bldg_id;

    tries = 1;
    reg_idx = 0xFF;
    min_dist = ovr25_monster_power(unit_id) * 3 + 15;
    if (min_dist > 49) {
        min_dist = 50;
    }

    while (count > 0) {
        if (mode == 2) {
            x = g_spawn_y;
            y = g_spawn_x;
            mode = 1;
        } else if (mode == 0) {
            lo = g_spawn_y - tries * 8;
            hi = g_spawn_y + tries * 8;
            if (lo < 8) lo = 8;
            if (hi > 0x8C) hi = 0x8C;
            x = ((int)ovr17_rand_range(hi - lo + 1) + lo) & ~3;

            lo = g_spawn_x - tries * 4;
            hi = g_spawn_x + tries * 4;
            if (lo < 8) lo = 8;
            if (hi > 0x34) hi = 0x34;
            y = (int)ovr17_rand_range(hi - lo + 1) + lo;
        } else {
            retry = 0;
            do {
                overlap = 0;
                x = ((int)ovr17_rand_range(0x8C) + 4) & ~3;
                y = (int)ovr17_rand_range(0x3A);
                for (i = 0; i < (int)g_temp_alloc_count; i++) {
                    reg = (byte far *)g_temp_allocs[i];
                    if (reg[0x3D] != 0 && reg[0x3F] != 0 &&
                        abs(*(int far *)(reg + 0x39) - x) / 2 +
                        abs(*(int far *)(reg + 0x3B) - y) < 10) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                    if (reg[0x3D] != 0 && reg[0x3F] == 0 &&
                        abs(*(int far *)(reg + 0x39) - x) / 2 +
                        abs(*(int far *)(reg + 0x3B) - y) < min_dist) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                }
            } while (overlap && retry < 100);
        }

        if (ovr10_tile_flat(x - 1, y) &&
            ovr10_tile_flat(x, y) &&
            !ovr18_tile_occupied(x, y)) {
            reg_idx = ovr30_init_enemy_region(unit_id, x, y);
            reg = (byte far *)g_temp_allocs[reg_idx];
            if (g_world_flag_9210 > 1) {
                reg[0x5D] |= 0x10;
            }

            if ((*(word far *)(&g_unit_defs[unit_id].extra[0x14]) & 0x0800) == 0) {
                if (g_world_flag_9210 < 2) {
                    ovr15_spawn_unit(x, y, x, y, unit_id, reg[0xA4], reg_idx);
                } else {
                    for (k = 0; k < (int)ovr30_wave2_unit_count(); k++) {
                        ovr15_spawn_unit(x, y, x, y, unit_id, 10, reg_idx);
                    }
                }
            } else {
                ovr15_spawn_unit(x, y, x, y, unit_id, 1, reg_idx);
                for (k = 0; k < (int)ovr30_wave2_unit_count() * 2; k++) {
                    ovr18_spawn_wave_unit(reg_idx, x, y, 2);
                }
            }

            if ((*(word far *)(&g_unit_defs[unit_id].extra[0x14]) & 0x1000) != 0) {
                ovr30_debug_spawn(x, y);
            }

            reg[0x5A] = 0;
            bldg_id = g_unit_defs[unit_id].extra[0x21];
            g_map_objs[(x - 1) * 60 + y] = bldg_id;
            ovr23_finish_build(x - 1, y, bldg_id, reg_idx);
            ovr23_finish_build(x, y, 0, reg_idx);
            g_map_objs[x * 60 + y] = 0;

            count--;
            g_spawn_x = y;
            g_spawn_y = x;
            mode = ((byte)ovr17_rand_range(100) < scatter_pct) ? 1 : 0;
            tries = 0;
        } else {
            tries++;
            if (tries > 500) {
                break;
            }
        }
    }

    return reg_idx;
}

/* ------------------------------------------------------------------ *
 * 0a5e: ovr30_debug_spawn  (thunk 04)                                *
 * Corrupts clear land tiles in a 25x17 box around `(x, y)` to        *
 * blighted/dark terrain tiles (0xEF..0xF7).                          *
 * ------------------------------------------------------------------ */
void far ovr30_debug_spawn(int x, int y)
{
    int dx;
    int dy;

    for (dx = -12; dx <= 12; dx++) {
        for (dy = -8; dy <= 8; dy++) {
            if (ovr17_rand_range(2) == 0 &&
                ovr45_is_clear_land(x + dx, y + dy)) {
                g_map_objs[(x + dx) * 60 + (y + dy)] = (word)(ovr17_rand_range(9) + 0xEF);
            }
        }
    }
}
