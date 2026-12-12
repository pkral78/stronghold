/*
 * stronghold_place.cpp: Stronghold placement, building-slot allocator & wave unit spawner.
 */
#include <cstdlib>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

/* Spawns undead/minion reinforcements for summoner or boss lords. */
void stronghold_spawn_undead_minion(
    GameEngine &engine,
    i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode)
{
    const WorldState &world = engine.world();
    u8 lord_type = world.regions[reg_idx]->unit_type;
    u8 unit_type = 0x1A;

    if ((kUnitDefs[lord_type].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        switch (engine.rand_range(5)) {
        case 0: unit_type = 0x13; break;
        case 1: unit_type = 0x19; break;
        case 2: unit_type = 0x06; break;
        case 3:
        case 4: unit_type = 0x1A; break;
        default: break;
        }
        if (mode == 2) {
            unit_spawn(engine, sx, sy, tx, ty, unit_type, 10, reg_idx);
        } else {
            unit_spawn(
                engine,
                sx, sy, tx, ty, unit_type,
                world.regions[reg_idx]->unit_size_cap,
                reg_idx
            );
        }
    } else {
        if (level <= 5) {
            unit_type = 0x06;
        } else if (level <= 10) {
            unit_type = 0x19;
        } else {
            unit_type = 0x13;
        }
        unit_spawn(
            engine,
            sx, sy, tx, ty, unit_type,
            world.regions[reg_idx]->unit_size_cap,
            reg_idx
        );
    }
}

/* Spawns an initial or garrison unit for `reg_idx` by lord class. */
void stronghold_spawn_wave_unit(GameEngine &engine, u8 reg_idx, i16 tx, i16 ty, i16 mode)
{
    const Region *reg = engine.world().regions[reg_idx].get();
    i16 sx = reg->castle_x;
    i16 sy = reg->castle_y;

    switch (static_cast<u8>(reg->char_class)) {
    case 0: /* Fighter */
        if (engine.rand_range(2) == 0) {
            unit_spawn(engine, sx, sy, tx, ty, 0, 1, reg_idx);
            if (engine.rand_range(2) == 0) {
                unit_spawn(engine, sx, sy, tx, ty, 5, 1, reg_idx);
            }
        } else {
            unit_spawn(engine, sx, sy, tx, ty, 5, 1, reg_idx);
            if (engine.rand_range(2) == 0) {
                unit_spawn(engine, sx, sy, tx, ty, 0, 1, reg_idx);
            }
        }
        break;
    case 1: /* Mage */
        unit_spawn(engine, sx, sy, tx, ty, 1, 1, reg_idx);
        break;
    case 2: /* Cleric */
        unit_spawn(engine, sx, sy, tx, ty, 2, 1, reg_idx);
        break;
    case 3: /* Thief */
        unit_spawn(engine, sx, sy, tx, ty, 3, 1, reg_idx);
        break;
    case 4: /* Dwarf */
        unit_spawn(engine, sx, sy, tx, ty, 10, 1, reg_idx);
        break;
    case 5: /* Elf */
        unit_spawn(engine, sx, sy, tx, ty, 8, 1, reg_idx);
        break;
    case 6: /* Halfling */
        unit_spawn(engine, sx, sy, tx, ty, 11, 1, reg_idx);
        break;
    case 0xFF: /* Monster lord */
        if ((kUnitDefs[reg->unit_type].flags3 & UDEF3_BOSS_MINDARK) == 0) {
            unit_spawn(engine, sx, sy, tx, ty, reg->unit_type, 1, reg_idx);
        }
        break;
    }

    if ((kUnitDefs[reg->unit_type].flags2 & UDEF2_SPAWN_UNDEAD) != 0) {
        stronghold_spawn_undead_minion(engine, sx, sy, tx, ty, 1, reg_idx, static_cast<u8>(mode));
    }
}

/* Validates terrain/enemies/distance and places the pending lord's
 * stronghold (`mode == 2` for main castle, else outpost). */
void place_stronghold(GameEngine &engine, char mode)
{
    static constexpr const char *reasons[3] = {
        "Strongholds cannot be placed on rivers.",
        "Strongholds cannot be placed over seas.",
        "The ground is too steep.."
    };
    WorldState &world = engine.world_mut();
    EngineConfig &cfg = engine.config_mut();
    u8 flag = 0;

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(world.map_seed_y) &&
            u->y == world.map_seed_x) {
            engine.events().on_unit_card_close();
            engine.events().on_message(MsgTarget::CombatBar, "A fortress cannot be placed among enemy units.");
            cfg.suppress_nav_msg = 1;
            return;
        }
    }

    for (i16 r = 0; r < static_cast<i16>(world.region_count); r++) {
        const Region *reg = world.regions[r].get();
        if (reg->is_active != 0 &&
            reg->castle_x == world.map_seed_y &&
            reg->castle_y == world.map_seed_x) {
            engine.events().on_unit_card_close();
            engine.events().on_message(MsgTarget::CombatBar, "Cannot place another fortress here.");
            cfg.suppress_nav_msg = 1;
            return;
        }
    }

    if (mode == 2) {
        if (!render3d_tile_flat(engine, static_cast<i16>(world.map_seed_y - 2), world.map_seed_x) ||
            !render3d_tile_flat(engine, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x) ||
            !render3d_tile_flat(engine, world.map_seed_y,                       world.map_seed_x) ||
            !render3d_tile_flat(engine, static_cast<i16>(world.map_seed_y + 1), world.map_seed_x)) {
            engine.events().on_unit_card_close();
            engine.events().on_message(
                MsgTarget::CombatBar,
                engine.fmt_temp(
                    "This location is unsuitable for a main stronghold.  %s",
                    reasons[world.flat_fail_reason - 1]
                )
            );
            cfg.suppress_nav_msg = 1;
            return;
        }
    } else {
        if (!render3d_tile_flat(engine, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x) ||
            !render3d_tile_flat(engine, world.map_seed_y,                       world.map_seed_x)) {
            engine.events().on_unit_card_close();
            engine.events().on_message(
                MsgTarget::CombatBar,
                engine.fmt_temp(
                    "This location is unsuitable.  %s",
                    reasons[world.flat_fail_reason - 1]
                )
            );
            cfg.suppress_nav_msg = 1;
            return;
        }
    }

    if (!hud_can_toggle_view(engine)) {
        engine.events().on_unit_card_close();
        engine.events().on_message(MsgTarget::CombatBar, "Your stronghold is too far away.");
        cfg.suppress_nav_msg = 1;
        return;
    }

    if (world.player_party_count > 1) {
        u16 min_dist = 0xFFFFU;
        for (i16 r = 0; r < static_cast<i16>(world.region_count); r++) {
            const Region *reg = world.regions[r].get();
            if (reg->is_active != 0 && reg->side == 0) {
                u16 dist = static_cast<u16>(std::abs(static_cast<int>(reg->castle_x) - static_cast<int>(world.map_seed_y)) +
                                            std::abs(static_cast<int>(reg->castle_y) - static_cast<int>(world.map_seed_x)));
                if (dist < min_dist) {
                    min_dist = dist;
                }
            }
        }
        if (min_dist > 30) {
            engine.events().on_unit_card_close();
            engine.events().on_message(MsgTarget::CombatBar, "Your stronghold is too far away.");
            cfg.suppress_nav_msg = 1;
            return;
        }
    }

    u8 reg_idx = static_cast<u8>(world.pending_place_reg - 1);
    Region *reg = world.regions[reg_idx].get();
    reg->castle_x = world.map_seed_y;
    reg->castle_y = world.map_seed_x;
    reg->is_active = 1;
    reg->party_idx = static_cast<u8>(world.player_party_count - 1);

    if (mode == 2) {
        reg->place_mode = 1;
        build_queue(engine, 0x89, static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, &flag, reg_idx);
        stronghold_spawn_wave_unit(engine, reg_idx, world.map_seed_y, world.map_seed_x, 0);
        region_expand_border(engine, reg_idx, &flag);
    } else {
        reg->place_mode = static_cast<u8>(mode);
        build_queue(
            engine,
            kUnitDefs[reg->unit_type].stronghold_bldg_id,
            static_cast<i16>(world.map_seed_y - 1),
            world.map_seed_x,
            &flag,
            reg_idx
        );
        stronghold_spawn_wave_unit(engine, reg_idx, world.map_seed_y, world.map_seed_x, 0);
    }

    if (world.difficulty > 2) {
        region_expand_border(engine, reg_idx, &flag);
    }
    region_init_ai(engine, reg_idx);
    world.pending_place_reg = 0;
    kingdom_reset_ui(engine);
    engine.events().on_unit_card_close();
    cmd_clear_mode(engine);
    engine.events().on_message(MsgTarget::CombatBar, "");
    if (world.enemy_wave == 0) {
        enemy_spawn_wave(engine, 2);
    }
}

/* Places or clears a building instance in `world.tile_defs` & map grids. */
u16 place_bldg(GameEngine &engine, i16 x, i16 y, u8 bldg_id, u8 region_idx)
{
    WorldState &world = engine.world_mut();
    u16 slot = 0;

    if (bldg_id == 0) {
        if (world.map_objs[static_cast<i32>(x) * 60 + y] < 0xF8U) {
            world.map_objs[static_cast<i32>(x) * 60 + y] = 0;
        } else {
            slot = world.map_objs[static_cast<i32>(x) * 60 + y];
            TileDef *td = &world.tile_defs[slot];
            td->bldg_id = 0;
            td->condition = 8;
            td->region_idx = 0xFF;
            world.map_objs[static_cast<i32>(x) * 60 + y] = 0;
        }
        world.map_flags[static_cast<i32>(y) * 148 + x] &= 0x3FFFU;
        return slot;
    }

    if (world.map_objs[static_cast<i32>(x) * 60 + y] < 0xF8U) {
        slot = 0xF8U;
        while (slot < world.tile_def_count && world.tile_defs[slot].bldg_id != 0) {
            slot++;
        }
        if (slot >= world.tile_def_count) {
            if (static_cast<u32>(world.tile_def_count) + 1U < 0x4B0U) {
                world.tile_def_count++;
            } else {
                u16 start = static_cast<u16>(engine.rand_range(0x3B8) + 0xF8U);
                slot = start;
                do {
                    u8 cur_bldg = world.tile_defs[slot].bldg_id;
                    if (cur_bldg < 248U &&
                        ((kBldgDefs[cur_bldg].flags & (to_raw(BldgFlag::Tree) | to_raw(BldgFlag::Farm))) != 0 ||
                         kBldgDefs[cur_bldg].group_id == 0 ||
                         kBldgDefs[cur_bldg].group_id == 7)) {
                        break;
                    }
                    slot++;
                    if (slot > 0x4AFU) {
                        slot = 0xF8U;
                    }
                } while (slot != start);

                for (u16 mx = 0; mx < 0x94U; mx++) {
                    for (u16 my = 0; my < 0x3CU; my++) {
                        if (world.map_objs[static_cast<u32>(mx) * 60U + my] == slot) {
                            world.map_objs[static_cast<u32>(mx) * 60U + my] = 0;
                        }
                    }
                }
            }
        }
    } else {
        slot = world.map_objs[static_cast<i32>(x) * 60 + y];
    }

    TileDef *td = &world.tile_defs[slot];
    td->bldg_id = bldg_id;
    td->condition = 8;
    td->region_idx = region_idx;
    td->x = x;
    td->y = y;
    world.map_objs[static_cast<i32>(x) * 60 + y] = slot;
    world.map_flags[static_cast<i32>(y) * 148 + x] =
        static_cast<u16>((world.map_flags[static_cast<i32>(y) * 148 + x] & 0x3FFFU) |
                         (static_cast<u16>(kBldgDefs[bldg_id].wall_flags) << 14));

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Mine)) == 0) {
        td->mine_timer = 0;
    } else {
        u8 terrain = render3d_tile_slope_class(engine, x, y);
        if (terrain == 3) {
            td->mine_timer = static_cast<u8>(engine.rand_range(40) + 30U);
        } else if (terrain == 4) {
            td->mine_timer = static_cast<u8>(engine.rand_range(80) + 60U);
        } else {
            td->mine_timer = static_cast<u8>(engine.rand_range(20) + 15U);
        }
    }
    return slot;
}

/* Returns 1 if any unit stands on wrapped tile `(x, y)`. */
u8 place_tile_occupied(GameEngine &engine, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    i16 mx = offscreen_tile_to_map_x(x);

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (offscreen_tile_to_map_x(u->x) == mx && u->y == y) {
            return 1;
        }
    }
    return 0;
}

/* Silently tests whether the current cursor tile can host a fortress. */
u8 stronghold_can_place(GameEngine &engine)
{
    const WorldState &world = engine.world();

    if (!hud_can_toggle_view(engine)) {
        return 0;
    }

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(world.map_seed_y) &&
            u->y == world.map_seed_x) {
            return 0;
        }
    }

    for (i16 r = 0; r < static_cast<i16>(world.region_count); r++) {
        const Region *reg = world.regions[r].get();
        if (reg->is_active != 0 &&
            reg->castle_x == world.map_seed_y &&
            reg->castle_y == world.map_seed_x) {
            return 0;
        }
    }

    if (!render3d_tile_flat(engine, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x) ||
        !render3d_tile_flat(engine, world.map_seed_y,                       world.map_seed_x)) {
        return 0;
    }

    if (world.player_party_count == 1 &&
        (!render3d_tile_flat(engine, static_cast<i16>(world.map_seed_y - 2), world.map_seed_x) ||
         !render3d_tile_flat(engine, static_cast<i16>(world.map_seed_y + 1), world.map_seed_x))) {
        return 0;
    }

    if (world.player_party_count > 1) {
        u16 min_dist = 0xFFFFU;
        for (i16 r = 0; r < static_cast<i16>(world.region_count); r++) {
            const Region *reg = world.regions[r].get();
            if (reg->is_active != 0 && reg->side == 0) {
                u16 dist = static_cast<u16>(std::abs(static_cast<int>(reg->castle_x) - static_cast<int>(world.map_seed_y)) +
                                            std::abs(static_cast<int>(reg->castle_y) - static_cast<int>(world.map_seed_x)));
                if (dist < min_dist) {
                    min_dist = dist;
                }
            }
        }
        if (min_dist > 30) {
            return 0;
        }
    }

    return 1;
}

} // namespace stronghold
