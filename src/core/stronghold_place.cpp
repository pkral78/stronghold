/*
 * stronghold_place.cpp: Stronghold placement, building-slot allocator & wave unit spawner.
 */
#include <cstdlib>
#include <cstring>

#include "adnd_rules.hpp"
#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

/* Spawns undead/minion reinforcements for summoner or boss lords. */
void ConstructionSim::spawn_undead_minion(
    i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode)
{
    const WorldState &world = engine_.world();
    u8 lord_type = world.regions[reg_idx]->unit_type;
    u8 unit_type = 0x1A;

    const bool use_tier_cap = (world.regions[reg_idx]->side != 0U &&
                               engine_.config().enhanced_combat != 0U);
    if ((kUnitDefs[lord_type].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        switch (engine_.rand_range(5)) {
        case 0: unit_type = 0x13; break;
        case 1: unit_type = 0x19; break;
        case 2: unit_type = 0x06; break;
        case 3:
        case 4: unit_type = 0x1A; break;
        default: break;
        }
        if (mode == 2) {
            const u8 cnt = use_tier_cap
                               ? adnd::enemy_squad_cap(unit_type, world.monster_threat)
                               : 10U;
            engine_.units().spawn(sx, sy, tx, ty, unit_type, cnt, reg_idx);
        } else {
            const u8 cnt = use_tier_cap
                               ? adnd::enemy_squad_cap(unit_type, world.monster_threat)
                               : world.regions[reg_idx]->unit_size_cap;
            engine_.units().spawn(sx, sy, tx, ty, unit_type, cnt, reg_idx);
        }
    } else {
        if (level <= 5) {
            unit_type = 0x06;
        } else if (level <= 10) {
            unit_type = 0x19;
        } else {
            unit_type = 0x13;
        }
        const u8 cnt = use_tier_cap
                           ? adnd::enemy_squad_cap(unit_type, world.monster_threat)
                           : world.regions[reg_idx]->unit_size_cap;
        engine_.units().spawn(sx, sy, tx, ty, unit_type, cnt, reg_idx);
    }
}

/* Spawns an initial or garrison unit for `reg_idx` by lord class. */
void ConstructionSim::spawn_wave_unit(u8 reg_idx, i16 tx, i16 ty, i16 mode)
{
    const Region *reg = engine_.world().regions[reg_idx].get();
    i16 sx = reg->castle_x;
    i16 sy = reg->castle_y;

    switch (static_cast<u8>(reg->char_class)) {
    case 0: /* Fighter */
        if (engine_.rand_range(2) == 0) {
            engine_.units().spawn(sx, sy, tx, ty, 0, 1, reg_idx);
            if (engine_.rand_range(2) == 0) {
                engine_.units().spawn(sx, sy, tx, ty, 5, 1, reg_idx);
            }
        } else {
            engine_.units().spawn(sx, sy, tx, ty, 5, 1, reg_idx);
            if (engine_.rand_range(2) == 0) {
                engine_.units().spawn(sx, sy, tx, ty, 0, 1, reg_idx);
            }
        }
        break;
    case 1: /* Mage */
        engine_.units().spawn(sx, sy, tx, ty, 1, 1, reg_idx);
        break;
    case 2: /* Cleric */
        engine_.units().spawn(sx, sy, tx, ty, 2, 1, reg_idx);
        break;
    case 3: /* Thief */
        engine_.units().spawn(sx, sy, tx, ty, 3, 1, reg_idx);
        break;
    case 4: /* Dwarf */
        engine_.units().spawn(sx, sy, tx, ty, 10, 1, reg_idx);
        break;
    case 5: /* Elf */
        engine_.units().spawn(sx, sy, tx, ty, 8, 1, reg_idx);
        break;
    case 6: /* Halfling */
        engine_.units().spawn(sx, sy, tx, ty, 11, 1, reg_idx);
        break;
    case 0xFF: /* Monster lord */
        if ((kUnitDefs[reg->unit_type].flags3 & UDEF3_BOSS_MINDARK) == 0) {
            engine_.units().spawn(sx, sy, tx, ty, reg->unit_type, 1, reg_idx);
        }
        break;
    }

    if ((kUnitDefs[reg->unit_type].flags2 & UDEF2_SPAWN_UNDEAD) != 0) {
        spawn_undead_minion(sx, sy, tx, ty, 1, reg_idx, static_cast<u8>(mode));
    }
}

/* Validates terrain/enemies/distance and places the pending lord's
 * stronghold (`mode == 2` for main castle, else outpost). */
void ConstructionSim::place_stronghold(char mode)
{
    static constexpr const char *reasons[3] = {
        "Strongholds cannot be placed on rivers.",
        "Strongholds cannot be placed over seas.",
        "The ground is too steep.."
    };
    WorldState &world = engine_.world_mut();
    EngineConfig &cfg = engine_.config_mut();
    u8 flag = 0;

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            BattleSim::tile_to_map_x(u->x) == BattleSim::tile_to_map_x(world.map_seed_y) &&
            u->y == world.map_seed_x) {
            engine_.events().on_unit_card_close();
            engine_.events().on_message(MsgTarget::CombatBar, "A fortress cannot be placed among enemy units.");
            cfg.suppress_nav_msg = 1;
            return;
        }
    }

    for (i16 r = 0; r < static_cast<i16>(world.region_count); r++) {
        const Region *reg = world.regions[r].get();
        if (reg->is_active != 0 &&
            reg->castle_x == world.map_seed_y &&
            reg->castle_y == world.map_seed_x) {
            engine_.events().on_unit_card_close();
            engine_.events().on_message(MsgTarget::CombatBar, "Cannot place another fortress here.");
            cfg.suppress_nav_msg = 1;
            return;
        }
    }

    if (mode == 2) {
        if (!world.map.check_flat_area(static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, 4, &world.flat_fail_reason)) {
            engine_.events().on_unit_card_close();
            engine_.events().on_message(
                MsgTarget::CombatBar,
                engine_.fmt_temp(
                    "This location is unsuitable for a main stronghold.  %s",
                    reasons[world.flat_fail_reason - 1]
                )
            );
            cfg.suppress_nav_msg = 1;
            return;
        }
    } else {
        if (!world.map.check_flat_area(static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 2, &world.flat_fail_reason)) {
            engine_.events().on_unit_card_close();
            engine_.events().on_message(
                MsgTarget::CombatBar,
                engine_.fmt_temp(
                    "This location is unsuitable.  %s",
                    reasons[world.flat_fail_reason - 1]
                )
            );
            cfg.suppress_nav_msg = 1;
            return;
        }
    }

    if (!engine_.kingdom().can_toggle_view(engine_.config())) {
        engine_.events().on_unit_card_close();
        engine_.events().on_message(MsgTarget::CombatBar, "Your stronghold is too far away.");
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
            engine_.events().on_unit_card_close();
            engine_.events().on_message(MsgTarget::CombatBar, "Your stronghold is too far away.");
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
        queue_build(0x89, static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, &flag, reg_idx);
        spawn_wave_unit(reg_idx, world.map_seed_y, world.map_seed_x, 0);
        engine_.economy().expand_border(reg_idx, &flag);
    } else {
        reg->place_mode = static_cast<u8>(mode);
        queue_build(
            kUnitDefs[reg->unit_type].stronghold_bldg_id,
            static_cast<i16>(world.map_seed_y - 1),
            world.map_seed_x,
            &flag,
            reg_idx
        );
        spawn_wave_unit(reg_idx, world.map_seed_y, world.map_seed_x, 0);
    }

    if (world.difficulty > 2) {
        engine_.economy().expand_border(reg_idx, &flag);
    }
    engine_.economy().init_region_ai(reg_idx);
    world.pending_place_reg = 0;
    engine_.kingdom().reset_party_flags();
    engine_.events().on_unit_card_close();
    engine_.orders().clear_mode();
    engine_.events().on_message(MsgTarget::CombatBar, "");
    if (world.enemy_wave == 0) {
        engine_.ai().spawn_wave(2);
    }
}

/* Places or clears a building instance in `world.tile_defs` & map grids. */
u16 ConstructionSim::place_bldg(i16 x, i16 y, u8 bldg_id, u8 region_idx)
{
    WorldState &world = engine_.world_mut();
    u16 slot = 0;

    if (bldg_id == 0) {
        if (world.map.obj(x, y) < 0xF8U) {
            world.map.set_obj(x, y, 0U);
        } else {
            slot = world.map.obj(x, y);
            TileDef *td = &world.tile_defs[slot];
            td->bldg_id = 0;
            td->condition = 8;
            td->region_idx = 0xFF;
            world.map.set_obj(x, y, 0U);
        }
        world.map.flags_mut(x, y) &= 0x3FFFU;
        return slot;
    }

    if (world.map.obj(x, y) < 0xF8U) {
        slot = 0xF8U;
        while (slot < world.tile_def_count && world.tile_defs[slot].bldg_id != 0) {
            slot++;
        }
        if (slot >= world.tile_def_count) {
            if (static_cast<u32>(world.tile_def_count) + 1U < 0x4B0U) {
                world.tile_def_count++;
            } else {
                u16 start = static_cast<u16>(engine_.rand_range(0x3B8) + 0xF8U);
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

                for (i16 mx = 0; mx < WorldMap::kWidth; mx++) {
                    for (i16 my = 0; my < WorldMap::kHeight; my++) {
                        if (world.map.obj(mx, my) == slot) {
                            world.map.set_obj(mx, my, 0U);
                        }
                    }
                }
            }
        }
    } else {
        slot = world.map.obj(x, y);
    }

    TileDef *td = &world.tile_defs[slot];
    td->bldg_id = bldg_id;
    td->condition = 8;
    td->region_idx = region_idx;
    td->x = x;
    td->y = y;
    world.map.set_obj(x, y, slot);
    world.map.set_flags(x, y,
        static_cast<u16>((world.map.flags(x, y) & 0x3FFFU) |
                         (static_cast<u16>(kBldgDefs[bldg_id].wall_flags) << 14)));

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Mine)) == 0) {
        td->mine_timer = 0;
    } else {
        u8 terrain = world.map.tile_slope_class(x, y);
        if (terrain == 3) {
            td->mine_timer = static_cast<u8>(engine_.rand_range(40) + 30U);
        } else if (terrain == 4) {
            td->mine_timer = static_cast<u8>(engine_.rand_range(80) + 60U);
        } else {
            td->mine_timer = static_cast<u8>(engine_.rand_range(20) + 15U);
        }
    }
    return slot;
}

/* Returns 1 if any unit stands on wrapped tile `(x, y)`. */
u8 ConstructionSim::tile_occupied(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    i16 mx = BattleSim::tile_to_map_x(x);

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (BattleSim::tile_to_map_x(u->x) == mx && u->y == y) {
            return 1;
        }
    }
    return 0;
}

/* Silently tests whether the current cursor tile can host a fortress. */
u8 ConstructionSim::can_place_stronghold()
{
    const WorldState &world = engine_.world();

    if (!engine_.kingdom().can_toggle_view(engine_.config())) {
        return 0;
    }

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            BattleSim::tile_to_map_x(u->x) == BattleSim::tile_to_map_x(world.map_seed_y) &&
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

    u16 &fail_reason = engine_.world_mut().flat_fail_reason;
    if (!world.map.check_flat_area(static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 2, &fail_reason)) {
        return 0;
    }

    if (world.player_party_count == 1 &&
        (!world.map.is_flat(static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, &fail_reason) ||
         !world.map.is_flat(static_cast<i16>(world.map_seed_y + 1), world.map_seed_x, &fail_reason))) {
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
