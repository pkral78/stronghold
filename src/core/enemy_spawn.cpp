/*
 * enemy_spawn.cpp: Enemy wave spawner, monster selector, and lord/lair creation.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "sim.hpp"

namespace stronghold {

/* Computes units per wave-2 lair (1..10) from difficulty table. */
u16 enemy_wave2_unit_count(GameEngine &engine)
{
    const WorldState &world = engine.world();
    u8 div_val = world.spawn_params[28 + world.difficulty];
    if (div_val == 0) {
        return 10;
    }
    u16 cnt = static_cast<u16>(60UL / static_cast<u32>(div_val));
    if (cnt == 0) {
        cnt = 1;
    }
    if (cnt > 9) {
        cnt = 10;
    }
    return cnt;
}

/* Spawns enemy wave 1 (3 tiers) or wave 2 (+ boss on difficulty > 1). */
void enemy_spawn_wave(GameEngine &engine, u8 flags)
{
    WorldState &world = engine.world_mut();
    char msg[121];
    u8 n;

    if (world.enemy_wave >= 2) {
        return;
    }
    world.enemy_wave++;

    if (world.enemy_wave == 1) {
        n = static_cast<u8>(world.spawn_params[3 + world.difficulty] +
                            static_cast<u8>(engine.rand_range(static_cast<i16>(world.spawn_params[7 + world.difficulty] + 1))));
        while (n--) {
            enemy_create_lord(engine, enemy_pick_monster_type(engine, 0), 1, 1, 25);
        }

        n = static_cast<u8>(world.spawn_params[11 + world.difficulty] +
                            static_cast<u8>(engine.rand_range(static_cast<i16>(world.spawn_params[7 + world.difficulty] + 1))));
        while (n--) {
            enemy_create_lord(engine, enemy_pick_monster_type(engine, 1), 1, 1, 25);
        }

        n = static_cast<u8>(world.spawn_params[19 + world.difficulty] +
                            static_cast<u8>(engine.rand_range(static_cast<i16>(world.spawn_params[23 + world.difficulty] + 1))));
        while (n--) {
            enemy_create_lord(engine, enemy_pick_monster_type(engine, 2), 1, 1, 0);
        }
    } else {
        n = world.spawn_params[27 + world.difficulty];
        while (n--) {
            enemy_create_lord(engine, enemy_pick_monster_type(engine, 3), 1, 1, 0);
        }
        if (world.difficulty > 1) {
            enemy_create_lord(engine, enemy_pick_monster_type(engine, 4), 1, 1, 0);
        }
        if (flags & 1U) {
            engine.events().on_message(MsgTarget::ModalBanner, "All enemies destroyed.", false);
            engine.events().on_wait_ticks(static_cast<u32>(engine.config().msg_delay) * 2UL + 54UL);
        }
        (void)std::snprintf(msg, sizeof(msg), "Next wave of enemies appear.");
        engine.events().on_message(MsgTarget::ModalBanner, msg, false);
        engine.events().on_wait_ticks(static_cast<u32>(engine.config().msg_delay) * 2UL + 54UL);
    }

    if ((flags & 2U) == 0) {
        engine.events().on_hud_dirty(kHudDirty2DViews);
    }
}

/* Selects a random enemy unit ID within HD tier `tier` (4 = boss). */
u8 enemy_pick_monster_type(GameEngine &engine, u8 tier)
{
    const WorldState &world = engine.world();
    u8 min_hd[4];
    u8 max_hd[4];

    min_hd[0] = world.spawn_params[36];
    min_hd[1] = world.spawn_params[37];
    min_hd[2] = world.spawn_params[38];
    min_hd[3] = world.spawn_params[39];
    max_hd[0] = world.spawn_params[40];
    max_hd[1] = world.spawn_params[41];
    max_hd[2] = world.spawn_params[42];
    max_hd[3] = world.spawn_params[43];

    if (tier == 4) {
        return 0x29;
    }

    for (;;) {
        u8 m;
        do {
            m = static_cast<u8>(engine.rand_range(42));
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
u8 enemy_init_region(GameEngine &engine, u8 monster_id, i16 x, i16 y)
{
    WorldState &world = engine.world_mut();
    Region *reg;
    u16 slot = 0;

    while (slot < static_cast<u16>(world.region_count) &&
           world.regions[slot]->sheet_flags != 0) {
        slot++;
    }

    if (slot < static_cast<u16>(world.region_count)) {
        reg = world.regions[slot].get();
    } else {
        if (world.region_count >= 80) {
            engine.fatal_error(0x21);
        }
        if (!engine.config().suppress_msgs) {
            engine.events().on_audio_purge();
        }
        slot = world.region_count;
        world.regions[slot] = std::make_unique<Region>();
        reg = world.regions[slot].get();
        world.region_count++;
    }

    std::memset(reg, 0, sizeof(Region));
    std::strcpy(reg->name, kUnitDefs[monster_id].name);
    reg->is_active = 1;
    reg->castle_x = x;
    reg->castle_y = y;
    reg->unit_type = monster_id;
    reg->char_class = -1;
    reg->level = 3;
    reg->gender = static_cast<u8>(engine.rand_range(1));
    lord_roll_stats(engine, reg);

    if (static_cast<i8>(kUnitDefs[monster_id].monster_tier) != -1) {
        reg->abilities[1] = kUnitDefs[monster_id].monster_tier;
    }
    if ((kUnitDefs[monster_id].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        reg->abilities[4] = 18;
    }
    reg->side = kUnitDefs[monster_id].side;
    reg->alignment = kUnitDefs[monster_id].alignment;
    reg->cur_hp = kUnitDefs[monster_id].base_hp;
    reg->max_hp = reg->cur_hp;
    reg->sheet_flags |= (to_raw(SheetFlag::Name) | to_raw(SheetFlag::Align) | to_raw(SheetFlag::Hp));
    reg->ai_enabled = 1;
    reg->gold = 100L;
    reg->party_idx = 0xFF;

    region_init_ai(engine, static_cast<u8>(slot));
    return static_cast<u8>(slot);
}

/* Places `count` enemy strongholds of `unit_id`, spawning initial
 * garrison units, lair building, and optional corrupted terrain. */
u8 enemy_create_lord(GameEngine &engine, u8 unit_id, i16 count, char mode, u8 scatter_pct)
{
    WorldState &world = engine.world_mut();
    i16 tries = 1;
    u8 reg_idx = 0xFF;
    i16 min_dist = static_cast<i16>(ai_monster_power(unit_id) * 3 + 15);
    if (min_dist > 49) {
        min_dist = 50;
    }

    while (count > 0) {
        i16 x;
        i16 y;
        if (mode == 2) {
            x = world.spawn_y;
            y = world.spawn_x;
            mode = 1;
        } else if (mode == 0) {
            i16 lo = static_cast<i16>(world.spawn_y - tries * 8);
            i16 hi = static_cast<i16>(world.spawn_y + tries * 8);
            if (lo < 8) lo = 8;
            if (hi > 0x8C) hi = 0x8C;
            x = static_cast<i16>((static_cast<i16>(engine.rand_range(static_cast<i16>(hi - lo + 1))) + lo) & ~3);

            lo = static_cast<i16>(world.spawn_x - tries * 4);
            hi = static_cast<i16>(world.spawn_x + tries * 4);
            if (lo < 8) lo = 8;
            if (hi > 0x34) hi = 0x34;
            y = static_cast<i16>(static_cast<i16>(engine.rand_range(static_cast<i16>(hi - lo + 1))) + lo);
        } else {
            u8 retry = 0;
            i16 overlap;
            do {
                overlap = 0;
                x = static_cast<i16>((static_cast<i16>(engine.rand_range(0x8C)) + 4) & ~3);
                y = static_cast<i16>(engine.rand_range(0x3A));
                for (i16 i = 0; i < static_cast<i16>(world.region_count); i++) {
                    Region *reg = world.regions[i].get();
                    if (reg->is_active != 0 && reg->side != 0 &&
                        std::abs(static_cast<int>(reg->castle_x) - static_cast<int>(x)) / 2 +
                        std::abs(static_cast<int>(reg->castle_y) - static_cast<int>(y)) < 10) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                    if (reg->is_active != 0 && reg->side == 0 &&
                        std::abs(static_cast<int>(reg->castle_x) - static_cast<int>(x)) / 2 +
                        std::abs(static_cast<int>(reg->castle_y) - static_cast<int>(y)) < static_cast<int>(min_dist)) {
                        overlap = 1;
                        retry++;
                        break;
                    }
                }
            } while (overlap && retry < 100);
        }

        if (render3d_tile_flat(engine, static_cast<i16>(x - 1), y) &&
            render3d_tile_flat(engine, x, y) &&
            !place_tile_occupied(engine, x, y)) {
            reg_idx = enemy_init_region(engine, unit_id, x, y);
            Region *reg = world.regions[reg_idx].get();
            if (world.enemy_wave > 1) {
                reg->flags |= to_raw(RegionFlag::StartLv5);
            }

            if ((kUnitDefs[unit_id].flags3 & UDEF3_BOSS_MINDARK) == 0) {
                if (world.enemy_wave < 2) {
                    unit_spawn(engine, x, y, x, y, unit_id, reg->unit_size_cap, reg_idx);
                } else {
                    for (i16 k = 0; k < static_cast<i16>(enemy_wave2_unit_count(engine)); k++) {
                        unit_spawn(engine, x, y, x, y, unit_id, 10, reg_idx);
                    }
                }
            } else {
                unit_spawn(engine, x, y, x, y, unit_id, 1, reg_idx);
                for (i16 k = 0; k < static_cast<i16>(enemy_wave2_unit_count(engine)) * 2; k++) {
                    stronghold_spawn_wave_unit(engine, reg_idx, x, y, 2);
                }
            }

            if ((kUnitDefs[unit_id].flags3 & UDEF3_SPAWN_MINIONS) != 0) {
                enemy_debug_spawn(engine, x, y);
            }

            reg->place_mode = 0;
            u8 bldg_id = kUnitDefs[unit_id].stronghold_bldg_id;
            world.map_objs[static_cast<i32>(x - 1) * 60 + y] = bldg_id;
            build_finish(engine, static_cast<i16>(x - 1), y, bldg_id, reg_idx);
            build_finish(engine, x, y, 0, reg_idx);
            world.map_objs[static_cast<i32>(x) * 60 + y] = 0;

            count--;
            world.spawn_x = y;
            world.spawn_y = x;
            mode = (static_cast<u8>(engine.rand_range(100)) < scatter_pct) ? 1 : 0;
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
void enemy_debug_spawn(GameEngine &engine, i16 x, i16 y)
{
    WorldState &world = engine.world_mut();

    for (i16 dx = -12; dx <= 12; dx++) {
        for (i16 dy = -8; dy <= 8; dy++) {
            if (engine.rand_range(2) == 0 &&
                build_menu_is_clear_land(engine, static_cast<i16>(x + dx), static_cast<i16>(y + dy))) {
                world.map_objs[static_cast<i32>(x + dx) * 60 + (y + dy)] =
                    static_cast<u16>(engine.rand_range(9) + 0xEFU);
            }
        }
    }
}

} // namespace stronghold
