/*
 * OVR_30: Enemy wave spawner, monster selector, and lord/lair creation.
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

static void write_i16_le(u8 *p, i16 v)
{
    u16 u = (u16)v;
    p[0] = (u8)(u & 0xFFU);
    p[1] = (u8)(u >> 8);
}

static void write_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

/* Computes units per wave-2 lair (1..10) from difficulty table. */
u16 ovr30_wave2_unit_count(void)
{
    u16 cnt;
    u8 div_val;

    div_val = g_anim_counts[28 + g_difficulty];
    if (div_val == 0) {
        return 10;
    }
    cnt = (u16)(60UL / (u32)div_val);
    if (cnt == 0) {
        cnt = 1;
    }
    if (cnt > 9) {
        cnt = 10;
    }
    return cnt;
}

/* Spawns enemy wave 1 (3 tiers) or wave 2 (+ boss on difficulty > 1). */
void ovr30_spawn_enemy_wave(u8 flags)
{
    char msg[121];
    u8 n;

    if (g_world_flag_9210 >= 2) {
        return;
    }
    g_world_flag_9210++;

    if (g_world_flag_9210 == 1) {
        n = (u8)(g_anim_counts[3 + g_difficulty] +
                 (u8)ovr17_rand_range((i16)(g_anim_counts[7 + g_difficulty] + 1)));
        while (n--) {
            ovr30_create_lord(ovr30_pick_monster_type(0), 1, 1, 25);
        }

        n = (u8)(g_anim_counts[11 + g_difficulty] +
                 (u8)ovr17_rand_range((i16)(g_anim_counts[7 + g_difficulty] + 1)));
        while (n--) {
            ovr30_create_lord(ovr30_pick_monster_type(1), 1, 1, 25);
        }

        n = (u8)(g_anim_counts[19 + g_difficulty] +
                 (u8)ovr17_rand_range((i16)(g_anim_counts[23 + g_difficulty] + 1)));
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
        if (flags & 1U) {
            ovr02_show_msg_modal("All enemies destroyed.", g_screen_fb);
            ovr02_wait_ticks((u32)g_msg_delay * 2UL + 54UL);
        }
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "Next wave of enemies appear."),
            g_screen_fb
        );
        ovr02_wait_ticks((u32)g_msg_delay * 2UL + 54UL);
    }

    if ((flags & 2U) == 0) {
        ovr10_refresh_2d_views();
    }
}

/* Selects a random enemy unit ID within HD tier `tier` (4 = boss). */
u8 ovr30_pick_monster_type(u8 tier)
{
    u8 min_hd[4];
    u8 max_hd[4];
    u8 m;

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
            m = (u8)ovr17_rand_range(42);
        } while (m == 0x29U);

        if (g_unit_defs[m].stats[0] != 0 &&
            g_unit_defs[m].extra[0x27] >= min_hd[tier] &&
            g_unit_defs[m].extra[0x27] <= max_hd[tier]) {
            return m;
        }
    }
}

/* Maps monster HD/level to difficulty slot 0 (<5), 1 (5..8), 2 (9+). */
u8 ovr30_get_enemy_slot(u8 hd)
{
    if (hd < 5) {
        return 0;
    }
    if (hd < 9) {
        return 1;
    }
    return 2;
}

/* Allocates and initializes an enemy lord region struct at `(x, y)`. */
u8 ovr30_init_enemy_region(u8 monster_id, i16 x, i16 y)
{
    u8 *reg;
    u16 slot;

    slot = 0;
    while (slot < (u16)g_temp_alloc_count &&
           ((u8 *)g_temp_allocs[slot])[0x28] != 0) {
        slot++;
    }

    if (slot < (u16)g_temp_alloc_count) {
        reg = (u8 *)g_temp_allocs[slot];
    } else {
        if (g_temp_alloc_count >= 80) {
            fatal_error(0x21);
        }
        if (!g_suppress_msgs) {
            ovr11_purge_sound(1);
        }
        reg = (u8 *)ovr17_alloc(0xAEUL);
        slot = g_temp_alloc_count;
        g_temp_allocs[g_temp_alloc_count++] = reg;
    }

    memset(reg, 0, 0xAE);
    strcpy((char *)reg, g_unit_defs[monster_id].name);
    reg[0x3D] = 1;
    write_i16_le(reg + 0x39, x);
    write_i16_le(reg + 0x3B, y);
    reg[0x3E] = monster_id;
    reg[0x2F] = 0xFF;
    reg[0x30] = 3;
    reg[0x34] = (u8)ovr17_rand_range(1);
    ovr21_roll_lord_stats(reg);

    if ((i8)g_unit_defs[monster_id].extra[0x27] != -1) {
        reg[0x2A] = g_unit_defs[monster_id].extra[0x27];
    }
    if ((read_u16_le(&g_unit_defs[monster_id].extra[0x14]) & 0x0800U) != 0) {
        reg[0x2D] = 18;
    }
    reg[0x3F] = g_unit_defs[monster_id].stats[0];
    reg[0x33] = g_unit_defs[monster_id].extra[0x19];
    reg[0x31] = g_unit_defs[monster_id].extra[0x0F];
    reg[0x32] = reg[0x31];
    reg[0x28] |= 0x16U;
    reg[0x40] = 1;
    write_u32_le(reg + 0x56, 100UL);
    reg[0x89] = 0xFF;

    ovr22_init_region_ai((u8)slot);
    return (u8)slot;
}

/* Places `count` enemy strongholds of `unit_id`, spawning initial
 * garrison units, lair building, and optional corrupted terrain. */
u8 ovr30_create_lord(u8 unit_id, i16 count, char mode, u8 scatter_pct)
{
    i16 tries;
    i16 min_dist;
    i16 lo;
    i16 hi;
    i16 x;
    i16 y;
    i16 i;
    i16 k;
    i16 overlap;
    u8 retry;
    u8 reg_idx;
    u8 *reg;
    u8 bldg_id;

    tries = 1;
    reg_idx = 0xFF;
    min_dist = (i16)(ovr25_monster_power(unit_id) * 3 + 15);
    if (min_dist > 49) {
        min_dist = 50;
    }

    while (count > 0) {
        if (mode == 2) {
            x = g_spawn_y;
            y = g_spawn_x;
            mode = 1;
        } else if (mode == 0) {
            lo = (i16)(g_spawn_y - tries * 8);
            hi = (i16)(g_spawn_y + tries * 8);
            if (lo < 8) lo = 8;
            if (hi > 0x8C) hi = 0x8C;
            x = (i16)(((i16)ovr17_rand_range((i16)(hi - lo + 1)) + lo) & ~3);

            lo = (i16)(g_spawn_x - tries * 4);
            hi = (i16)(g_spawn_x + tries * 4);
            if (lo < 8) lo = 8;
            if (hi > 0x34) hi = 0x34;
            y = (i16)((i16)ovr17_rand_range((i16)(hi - lo + 1)) + lo);
        } else {
            retry = 0;
            do {
                overlap = 0;
                x = (i16)(((i16)ovr17_rand_range(0x8C) + 4) & ~3);
                y = (i16)ovr17_rand_range(0x3A);
                for (i = 0; i < (i16)g_temp_alloc_count; i++) {
                    reg = (u8 *)g_temp_allocs[i];
                    if (reg[0x3D] != 0 && reg[0x3F] != 0 &&
                        abs((int)read_i16_le(reg + 0x39) - (int)x) / 2 +
                        abs((int)read_i16_le(reg + 0x3B) - (int)y) < 10) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                    if (reg[0x3D] != 0 && reg[0x3F] == 0 &&
                        abs((int)read_i16_le(reg + 0x39) - (int)x) / 2 +
                        abs((int)read_i16_le(reg + 0x3B) - (int)y) < (int)min_dist) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                }
            } while (overlap && retry < 100);
        }

        if (ovr10_tile_flat((i16)(x - 1), y) &&
            ovr10_tile_flat(x, y) &&
            !ovr18_tile_occupied(x, y)) {
            reg_idx = ovr30_init_enemy_region(unit_id, x, y);
            reg = (u8 *)g_temp_allocs[reg_idx];
            if (g_world_flag_9210 > 1) {
                reg[0x5D] |= 0x10U;
            }

            if ((read_u16_le(&g_unit_defs[unit_id].extra[0x14]) & 0x0800U) == 0) {
                if (g_world_flag_9210 < 2) {
                    ovr15_spawn_unit(x, y, x, y, unit_id, reg[0xA4], reg_idx);
                } else {
                    for (k = 0; k < (i16)ovr30_wave2_unit_count(); k++) {
                        ovr15_spawn_unit(x, y, x, y, unit_id, 10, reg_idx);
                    }
                }
            } else {
                ovr15_spawn_unit(x, y, x, y, unit_id, 1, reg_idx);
                for (k = 0; k < (i16)ovr30_wave2_unit_count() * 2; k++) {
                    ovr18_spawn_wave_unit(reg_idx, x, y, 2);
                }
            }

            if ((read_u16_le(&g_unit_defs[unit_id].extra[0x14]) & 0x1000U) != 0) {
                ovr30_debug_spawn(x, y);
            }

            reg[0x5A] = 0;
            bldg_id = g_unit_defs[unit_id].extra[0x21];
            g_map_objs[(i32)(x - 1) * 60 + y] = bldg_id;
            ovr23_finish_build((i16)(x - 1), y, bldg_id, reg_idx);
            ovr23_finish_build(x, y, 0, reg_idx);
            g_map_objs[(i32)x * 60 + y] = 0;

            count--;
            g_spawn_x = y;
            g_spawn_y = x;
            mode = ((u8)ovr17_rand_range(100) < scatter_pct) ? 1 : 0;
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

/* Corrupts clear land tiles in a 25x17 box around `(x, y)` to
 * blighted/dark terrain tiles (0xEF..0xF7). */
void ovr30_debug_spawn(i16 x, i16 y)
{
    i16 dx;
    i16 dy;

    for (dx = -12; dx <= 12; dx++) {
        for (dy = -8; dy <= 8; dy++) {
            if (ovr17_rand_range(2) == 0 &&
                ovr45_is_clear_land((i16)(x + dx), (i16)(y + dy))) {
                g_map_objs[(i32)(x + dx) * 60 + (y + dy)] = (u16)(ovr17_rand_range(9) + 0xEFU);
            }
        }
    }
}
