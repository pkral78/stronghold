/*
 * seasons_victory.cpp: Castle promotion, victory condition checks, seasonal time
 *                      progression & seasonal building repairs.
 */
#include <cstdio>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

/* Return 1 if no enemy stronghold/region remains active, else 0 */
u8 victory_all_enemies_defeated(GameEngine &engine)
{
    const WorldState &world = engine.world();

    for (i16 i = 0; i < static_cast<i16>(world.region_count); i++) {
        const Region *reg = world.regions[i].get();
        if (reg->is_active != 0 && reg->side != 0) {
            return 0;
        }
    }
    return 1;
}

/* Promote player's castle rank (1..9) and check victory condition */
u8 victory_promote_castle(GameEngine &engine, u8 is_growth)
{
    WorldState &world = engine.world_mut();
    char title_buf[80];
    char name_buf[80];

    u8 reg_idx = kingdom_find_player_region(engine);
    if (reg_idx == 0xFFU) {
        return 0;
    }

    Region *reg = world.regions[reg_idx].get();
    if (reg->castle_rank >= 9) {
        return 0;
    }

    reg->castle_rank++;
    std::strcpy(title_buf, kCastleTitles[reg->castle_rank][reg->gender]);
    title_buf[std::strlen(title_buf) - 1] = '\0';

    u8 won;
    if (static_cast<u8>(world.victory_recorded) == 0 &&
        ((world.enemy_wave > 1 &&
          reg->alignment == 2 &&
          victory_all_enemies_defeated(engine)) ||
         (reg->castle_rank > 8 &&
          (reg->alignment == 0 ||
           (reg->alignment == 1 &&
            victory_all_enemies_defeated(engine)))))) {
        won = 1;
    } else {
        won = 0;
    }

    const char *lord_name = unit_format_lord_name(name_buf, reg->name);
    engine.events().on_promotion(won ? 2U : 0U, lord_name, title_buf, is_growth);

    if (won) {
        engine.events().on_campaign_victory(lord_name, title_buf);
    }

    return 1;
}

/* Trigger castle promotion when an enemy region is defeated */
u8 victory_on_enemy_defeated(GameEngine &engine, u8 region_idx)
{
    WorldState &world = engine.world_mut();
    Region *reg = world.regions[region_idx].get();

    if (reg->side == 0) {
        return 0;
    }

    u8 slot = enemy_get_tier_slot(kUnitDefs[reg->unit_type].monster_tier);
    if (slot < 2) {
        if (world.enemy_tier_defeated[slot] != 0) {
            return 0;
        }
        world.enemy_tier_defeated[slot] = 1;
    }

    return victory_promote_castle(engine, 0);
}

/* Count player-controlled functional buildings into world.player_bldg_count */
void victory_count_player_buildings(GameEngine &engine)
{
    WorldState &world = engine.world_mut();

    world.player_bldg_count = 0;
    for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
        TileDef *td = &world.tile_defs[i];
        u8 owner = td->region_idx;
        u16 bldg_flags = kBldgDefs[td->bldg_id].flags;
        if ((bldg_flags & (to_raw(BldgFlag::Tree) | to_raw(BldgFlag::Mine))) == 0 &&
            owner != 0xFFU &&
            world.regions[owner]->side == 0) {
            i16 ty = td->y;
            i16 mx = offscreen_tile_to_map_x(td->x);
            u16 flags = 0;
            for (i16 j = 0; j < 4; j++) {
                flags |= world.map_flags[static_cast<i32>(ty) * 0x94 + (mx + j) - 2] & 0x3000U;
            }
            if (flags == 0x1000U) {
                world.player_bldg_count++;
            }
        }
    }
}

/* Evaluate building count & popularity thresholds for castle promotion */
void victory_check_castle_growth(GameEngine &engine)
{
    WorldState &world = engine.world_mut();

    victory_count_player_buildings(engine);
    u8 reg_idx = kingdom_find_player_region(engine);
    if (reg_idx != 0xFFU && world.regions[reg_idx]->castle_rank < 9) {
        if (static_cast<u16>(victory_needed_popularity(engine)) <= kingdom_get_popularity(engine)) {
            if (victory_needed_buildings(engine) <= world.player_bldg_count) {
                if (victory_promote_castle(engine, 1)) {
                    world.growth_promotions++;
                }
            }
        }
    }
}

/* Required building count for next castle rank */
u16 victory_needed_buildings(GameEngine &engine)
{
    const WorldState &world = engine.world();
    u8 reg_idx = kingdom_find_player_region(engine);
    if (reg_idx == 0xFFU) {
        return 0;
    }
    if (world.regions[reg_idx]->castle_rank < 9) {
        return static_cast<u16>(static_cast<u16>(world.growth_promotions) * 50U + 50U);
    }
    return world.player_bldg_count;
}

/* Required popularity percentage for next castle rank */
u8 victory_needed_popularity(GameEngine &engine)
{
    const WorldState &world = engine.world();
    u8 reg_idx = kingdom_find_player_region(engine);
    if (reg_idx == 0xFFU) {
        return 100;
    }
    const Region *reg = world.regions[reg_idx].get();
    u8 lvl = reg->castle_rank;
    if (lvl < 9) {
        if (world.difficulty == 1) {
            if (lvl < 5) {
                return static_cast<u8>(lvl * 2 + 53);
            }
            return static_cast<u8>(lvl + 57);
        }
        if (world.difficulty == 2) {
            return static_cast<u8>(lvl * 2 + 53);
        }
        return static_cast<u8>(lvl * 3 + 52);
    }
    return 100;
}

/* Advance season counter, emit season lifecycle events & trigger seasonal repairs */
void season_advance(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    u8 new_season = world.cur_season;

    world.season_day++;

    if (world.force_season_flag != 0 && world.cur_season == 0 && world.season_day < 15U) {
        world.season_day = 15;
        world.force_season_flag = 0;
    }

    if (world.cur_season == 0) {
        if (world.force_season_flag != 0 || world.season_day > 29U) {
            new_season = 1;
            world.season_day = 0;
        }
    } else if (world.force_season_flag != 0 || world.season_day > 14U) {
        new_season = static_cast<u8>(world.cur_season + 1U);
        world.season_day = 0;
    }

    if (new_season > 2U) {
        new_season = 0;
    }

    if (world.cur_season != new_season || (new_season == 0 && world.season_day == 15U)) {
        if (new_season == 0 && world.season_day == 0) {
            world.game_year++;
        }

        const u8 old_season = world.cur_season;
        const bool is_summer = (new_season == 0U && world.season_day == 15U);

        engine.events().on_season_will_change(old_season);
        world.cur_season = new_season;
        engine.events().on_season_changed(new_season, is_summer);
        world.force_season_flag = 0;

        u8 season_4;
        if (is_summer) {
            season_4 = 1;
        } else if (new_season == 0) {
            season_4 = 0;
        } else {
            season_4 = static_cast<u8>(new_season + 1U);
        }

        season_repair_buildings(engine, season_4);

        if (static_cast<u8>(world.monster_threat) < 100U) {
            switch (world.difficulty) {
            case 1:
                if (season_4 == 0) {
                    world.monster_threat++;
                }
                break;
            case 3:
                world.monster_threat++;
                break;
            default:
                if (season_4 & 1U) {
                    world.monster_threat++;
                }
                break;
            }
        }
    }
}

/* Return 1 if all 4 map corners of tile_idx belong to region_idx's side */
u8 victory_tile_owned_by(GameEngine &engine, i16 tile_idx, u8 region_idx)
{
    const WorldState &world = engine.world();
    const TileDef *td = &world.tile_defs[static_cast<u16>(tile_idx)];
    i16 mx = offscreen_tile_to_map_x(td->x);
    i16 ty = td->y;
    u16 flags = 0;

    for (i16 j = 0; j < 4; j++) {
        flags |= world.map_flags[static_cast<i32>(ty) * 0x94 + (mx + j) - 2] & 0x3000U;
    }
    u16 want = static_cast<u16>(0x1000U << world.regions[region_idx]->side);
    return (flags == want) ? 1 : 0;
}

/* Repair damaged buildings in eligible regions at season change */
void season_repair_buildings(GameEngine &engine, u8 season_4)
{
    static constexpr u8 thresh[4] = { 1, 3, 2, 4 };
    WorldState &world = engine.world_mut();
    char msg_buf[120];
    i16 repaired = 0;

    for (u8 reg_idx = 0; reg_idx < world.region_count; reg_idx++) {
        if (world.regions[reg_idx]->mason_count >= thresh[season_4]) {
            for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
                TileDef *td = &world.tile_defs[i];
                if (td->region_idx == reg_idx &&
                    td->condition < 8 &&
                    victory_tile_owned_by(engine, static_cast<i16>(i), reg_idx)) {
                    td->condition = 8;
                    repaired++;
                }
            }
        }
    }

    if (repaired > 0) {
        engine.events().on_wait_ticks(36UL);
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%d building%s repaired.",
                            static_cast<int>(repaired), combat_plural_s(repaired));
        engine.events().on_message(MsgTarget::ModalBanner, msg_buf, false);
    }
}

} // namespace stronghold
