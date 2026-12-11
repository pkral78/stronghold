/*
 * enemy_spawn.c: Enemy wave spawner, monster selector, and lord/lair creation.
 */
#include <stdlib.h>
#include <string.h>
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Computes units per wave-2 lair (1..10) from difficulty table. */
u16 enemy_wave2_unit_count(void)
{
    u16 cnt;
    u8 div_val;

    div_val = engine_ctx().assets.anim_counts[28 + engine_ctx().world.difficulty];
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
void enemy_spawn_wave(u8 flags)
{
    char msg[121];
    u8 n;

    if (engine_ctx().world.enemy_wave >= 2) {
        return;
    }
    engine_ctx().world.enemy_wave++;

    if (engine_ctx().world.enemy_wave == 1) {
        n = (u8)(engine_ctx().assets.anim_counts[3 + engine_ctx().world.difficulty] +
                 (u8)res_rand_range((i16)(engine_ctx().assets.anim_counts[7 + engine_ctx().world.difficulty] + 1)));
        while (n--) {
            enemy_create_lord(enemy_pick_monster_type(0), 1, 1, 25);
        }

        n = (u8)(engine_ctx().assets.anim_counts[11 + engine_ctx().world.difficulty] +
                 (u8)res_rand_range((i16)(engine_ctx().assets.anim_counts[7 + engine_ctx().world.difficulty] + 1)));
        while (n--) {
            enemy_create_lord(enemy_pick_monster_type(1), 1, 1, 25);
        }

        n = (u8)(engine_ctx().assets.anim_counts[19 + engine_ctx().world.difficulty] +
                 (u8)res_rand_range((i16)(engine_ctx().assets.anim_counts[23 + engine_ctx().world.difficulty] + 1)));
        while (n--) {
            enemy_create_lord(enemy_pick_monster_type(2), 1, 1, 0);
        }
    } else {
        n = engine_ctx().assets.anim_counts[27 + engine_ctx().world.difficulty];
        while (n--) {
            enemy_create_lord(enemy_pick_monster_type(3), 1, 1, 0);
        }
        if (engine_ctx().world.difficulty > 1) {
            enemy_create_lord(enemy_pick_monster_type(4), 1, 1, 0);
        }
        if (flags & 1U) {
            msg_show_modal("All enemies destroyed.", g_screen_fb);
            wait_ticks((u32)g_msg_delay * 2UL + 54UL);
        }
        msg_show_modal(
            res_sprintf(msg, "Next wave of enemies appear."),
            g_screen_fb
        );
        wait_ticks((u32)g_msg_delay * 2UL + 54UL);
    }

    if ((flags & 2U) == 0) {
        render3d_refresh_2d_views();
    }
}

/* Selects a random enemy unit ID within HD tier `tier` (4 = boss). */
u8 enemy_pick_monster_type(u8 tier)
{
    u8 min_hd[4];
    u8 max_hd[4];
    u8 m;

    min_hd[0] = engine_ctx().assets.anim_counts[36];
    min_hd[1] = engine_ctx().assets.anim_counts[37];
    min_hd[2] = engine_ctx().assets.anim_counts[38];
    min_hd[3] = engine_ctx().assets.anim_counts[39];
    max_hd[0] = engine_ctx().assets.anim_counts[40];
    max_hd[1] = engine_ctx().assets.anim_counts[41];
    max_hd[2] = engine_ctx().assets.anim_counts[42];
    max_hd[3] = engine_ctx().assets.anim_counts[43];

    if (tier == 4) {
        return 0x29;
    }

    for (;;) {
        do {
            m = (u8)res_rand_range(42);
        } while (m == 0x29U);

        if (kUnitDefs[m].side != 0 &&
            kUnitDefs[m].monster_tier >= min_hd[tier] &&
            kUnitDefs[m].monster_tier <= max_hd[tier]) {
            return m;
        }
    }
}

/* Maps monster HD/level to difficulty slot 0 (<5), 1 (5..8), 2 (9+). */
u8 enemy_get_tier_slot(u8 hd)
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
u8 enemy_init_region(u8 monster_id, i16 x, i16 y)
{
    Region *reg;
    u16 slot;

    slot = 0;
    while (slot < (u16)engine_ctx().world.region_count &&
           engine_ctx().world.regions[slot]->sheet_flags != 0) {
        slot++;
    }

    if (slot < (u16)engine_ctx().world.region_count) {
        reg = engine_ctx().world.regions[slot].get();
    } else {
        if (engine_ctx().world.region_count >= 80) {
            fatal_error(0x21);
        }
        if (!g_suppress_msgs) {
            audio_purge(1);
        }
        slot = engine_ctx().world.region_count;
        engine_ctx().world.regions[slot] = std::make_unique<Region>();
        reg = engine_ctx().world.regions[slot].get();
        engine_ctx().world.region_count++;
    }

    memset(reg, 0, sizeof(Region));
    strcpy(reg->name, kUnitDefs[monster_id].name);
    reg->is_active = 1;
    reg->castle_x = x;
    reg->castle_y = y;
    reg->unit_type = monster_id;
    reg->char_class = -1;
    reg->level = 3;
    reg->gender = (u8)res_rand_range(1);
    lord_roll_stats(reg);

    if ((i8)kUnitDefs[monster_id].monster_tier != -1) {
        reg->abilities[1] = kUnitDefs[monster_id].monster_tier;
    }
    if ((kUnitDefs[monster_id].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        reg->abilities[4] = 18;
    }
    reg->side = kUnitDefs[monster_id].side;
    reg->alignment = kUnitDefs[monster_id].alignment;
    reg->cur_hp = kUnitDefs[monster_id].base_hp;
    reg->max_hp = reg->cur_hp;
    reg->sheet_flags |= (SHEET_NAME | SHEET_ALIGN | SHEET_HP);
    reg->ai_enabled = 1;
    reg->gold = 100L;
    reg->party_idx = 0xFF;

    region_init_ai((u8)slot);
    return (u8)slot;
}

/* Places `count` enemy strongholds of `unit_id`, spawning initial
 * garrison units, lair building, and optional corrupted terrain. */
u8 enemy_create_lord(u8 unit_id, i16 count, char mode, u8 scatter_pct)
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
    Region *reg;
    u8 bldg_id;

    tries = 1;
    reg_idx = 0xFF;
    min_dist = (i16)(ai_monster_power(unit_id) * 3 + 15);
    if (min_dist > 49) {
        min_dist = 50;
    }

    while (count > 0) {
        if (mode == 2) {
            x = engine_ctx().world.spawn_y;
            y = engine_ctx().world.spawn_x;
            mode = 1;
        } else if (mode == 0) {
            lo = (i16)(engine_ctx().world.spawn_y - tries * 8);
            hi = (i16)(engine_ctx().world.spawn_y + tries * 8);
            if (lo < 8) lo = 8;
            if (hi > 0x8C) hi = 0x8C;
            x = (i16)(((i16)res_rand_range((i16)(hi - lo + 1)) + lo) & ~3);

            lo = (i16)(engine_ctx().world.spawn_x - tries * 4);
            hi = (i16)(engine_ctx().world.spawn_x + tries * 4);
            if (lo < 8) lo = 8;
            if (hi > 0x34) hi = 0x34;
            y = (i16)((i16)res_rand_range((i16)(hi - lo + 1)) + lo);
        } else {
            retry = 0;
            do {
                overlap = 0;
                x = (i16)(((i16)res_rand_range(0x8C) + 4) & ~3);
                y = (i16)res_rand_range(0x3A);
                for (i = 0; i < (i16)engine_ctx().world.region_count; i++) {
                    reg = engine_ctx().world.regions[i].get();
                    if (reg->is_active != 0 && reg->side != 0 &&
                        abs((int)reg->castle_x - (int)x) / 2 +
                        abs((int)reg->castle_y - (int)y) < 10) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                    if (reg->is_active != 0 && reg->side == 0 &&
                        abs((int)reg->castle_x - (int)x) / 2 +
                        abs((int)reg->castle_y - (int)y) < (int)min_dist) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                }
            } while (overlap && retry < 100);
        }

        if (render3d_tile_flat((i16)(x - 1), y) &&
            render3d_tile_flat(x, y) &&
            !place_tile_occupied(x, y)) {
            reg_idx = enemy_init_region(unit_id, x, y);
            reg = engine_ctx().world.regions[reg_idx].get();
            if (engine_ctx().world.enemy_wave > 1) {
                reg->flags |= REG_FLAG_START_LV5;
            }

            if ((kUnitDefs[unit_id].flags3 & UDEF3_BOSS_MINDARK) == 0) {
                if (engine_ctx().world.enemy_wave < 2) {
                    unit_spawn(x, y, x, y, unit_id, reg->unit_size_cap, reg_idx);
                } else {
                    for (k = 0; k < (i16)enemy_wave2_unit_count(); k++) {
                        unit_spawn(x, y, x, y, unit_id, 10, reg_idx);
                    }
                }
            } else {
                unit_spawn(x, y, x, y, unit_id, 1, reg_idx);
                for (k = 0; k < (i16)enemy_wave2_unit_count() * 2; k++) {
                    stronghold_spawn_wave_unit(reg_idx, x, y, 2);
                }
            }

            if ((kUnitDefs[unit_id].flags3 & UDEF3_SPAWN_MINIONS) != 0) {
                enemy_debug_spawn(x, y);
            }

            reg->place_mode = 0;
            bldg_id = kUnitDefs[unit_id].stronghold_bldg_id;
            engine_ctx().world.map_objs[(i32)(x - 1) * 60 + y] = bldg_id;
            build_finish((i16)(x - 1), y, bldg_id, reg_idx);
            build_finish(x, y, 0, reg_idx);
            engine_ctx().world.map_objs[(i32)x * 60 + y] = 0;

            count--;
            engine_ctx().world.spawn_x = y;
            engine_ctx().world.spawn_y = x;
            mode = ((u8)res_rand_range(100) < scatter_pct) ? 1 : 0;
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
void enemy_debug_spawn(i16 x, i16 y)
{
    i16 dx;
    i16 dy;

    for (dx = -12; dx <= 12; dx++) {
        for (dy = -8; dy <= 8; dy++) {
            if (res_rand_range(2) == 0 &&
                build_menu_is_clear_land((i16)(x + dx), (i16)(y + dy))) {
                engine_ctx().world.map_objs[(i32)(x + dx) * 60 + (y + dy)] = (u16)(res_rand_range(9) + 0xEFU);
            }
        }
    }
}

} // namespace stronghold
