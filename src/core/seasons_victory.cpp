/*
 * seasons_victory.cpp: Castle promotion, victory condition checks, seasonal time
 *                      progression & seasonal building repairs.
 */
#include <cstdio>
#include <cstring>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

/* Return 1 if no enemy stronghold/region remains active, else 0 */
u8 SeasonVictorySim::all_enemies_defeated() const
{
    const WorldState &world = engine_.world();

    for (i16 i = 0; i < static_cast<i16>(world.region_count); i++) {
        const Region *reg = world.regions[i].get();
        if (reg->is_active != 0 && reg->side != 0) {
            return 0;
        }
    }
    return 1;
}

/* Promote player's castle rank (1..9) and check victory condition */
u8 SeasonVictorySim::promote_castle(u8 is_growth)
{
    WorldState &world = engine_.world_mut();
    char title_buf[80];
    char name_buf[80];

    u8 reg_idx = engine_.kingdom().find_player_region();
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
          all_enemies_defeated()) ||
         (reg->castle_rank > 8 &&
          (reg->alignment == 0 ||
           (reg->alignment == 1 &&
            all_enemies_defeated()))))) {
        won = 1;
    } else {
        won = 0;
    }

    const char *lord_name = UnitManager::format_lord_name(name_buf, reg->name);
    engine_.events().on_promotion(won ? 2U : 0U, lord_name, title_buf, is_growth);

    if (won) {
        engine_.events().on_campaign_victory(lord_name, title_buf);
    }

    return 1;
}

/* Trigger castle promotion when an enemy region is defeated */
u8 SeasonVictorySim::on_enemy_defeated(u8 region_idx)
{
    WorldState &world = engine_.world_mut();
    Region *reg = world.regions[region_idx].get();

    if (reg->side == 0) {
        return 0;
    }

    u8 slot = KingdomAI::get_tier_slot(kUnitDefs[reg->unit_type].monster_tier);
    if (slot < 2) {
        if (world.enemy_tier_defeated[slot] != 0) {
            return 0;
        }
        world.enemy_tier_defeated[slot] = 1;
    }

    return promote_castle(0);
}

/* Count player-controlled functional buildings into world.player_bldg_count */
void SeasonVictorySim::count_player_buildings()
{
    WorldState &world = engine_.world_mut();

    world.player_bldg_count = 0;
    for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
        TileDef *td = &world.tile_defs[i];
        u8 owner = td->region_idx;
        u16 bldg_flags = kBldgDefs[td->bldg_id].flags;
        if ((bldg_flags & (to_raw(BldgFlag::Tree) | to_raw(BldgFlag::Mine))) == 0 &&
            owner != 0xFFU &&
            world.regions[owner]->side == 0) {
            i16 ty = td->y;
            i16 mx = BattleSim::tile_to_map_x(td->x);
            u16 flags = 0;
            for (i16 j = 0; j < 4; j++) {
                flags |= world.map.flags(static_cast<i16>(mx + j - 2), ty) & 0x3000U;
            }
            if (flags == 0x1000U) {
                world.player_bldg_count++;
            }
        }
    }
}

/* Evaluate building count & popularity thresholds for castle promotion */
void SeasonVictorySim::check_castle_growth()
{
    WorldState &world = engine_.world_mut();

    count_player_buildings();
    u8 reg_idx = engine_.kingdom().find_player_region();
    if (reg_idx != 0xFFU && world.regions[reg_idx]->castle_rank < 9) {
        if (static_cast<u16>(needed_popularity()) <= engine_.kingdom().get_popularity()) {
            if (needed_buildings() <= world.player_bldg_count) {
                if (promote_castle(1)) {
                    world.growth_promotions++;
                }
            }
        }
    }
}

/* Required building count for next castle rank */
u16 SeasonVictorySim::needed_buildings() const
{
    const WorldState &world = engine_.world();
    u8 reg_idx = engine_.kingdom().find_player_region();
    if (reg_idx == 0xFFU) {
        return 0;
    }
    if (world.regions[reg_idx]->castle_rank < 9) {
        return static_cast<u16>(static_cast<u16>(world.growth_promotions) * 50U + 50U);
    }
    return world.player_bldg_count;
}

/* Required popularity percentage for next castle rank */
u8 SeasonVictorySim::needed_popularity() const
{
    const WorldState &world = engine_.world();
    u8 reg_idx = engine_.kingdom().find_player_region();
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
void SeasonVictorySim::advance_season()
{
    WorldState &world = engine_.world_mut();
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

        engine_.events().on_season_will_change(old_season);
        world.cur_season = new_season;
        engine_.events().on_season_changed(new_season, is_summer);
        world.force_season_flag = 0;

        u8 season_4;
        if (is_summer) {
            season_4 = 1;
        } else if (new_season == 0) {
            season_4 = 0;
        } else {
            season_4 = static_cast<u8>(new_season + 1U);
        }

        repair_buildings(season_4);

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
u8 SeasonVictorySim::tile_owned_by(i16 tile_idx, u8 region_idx) const
{
    const WorldState &world = engine_.world();
    const TileDef *td = &world.tile_defs[static_cast<u16>(tile_idx)];
    i16 mx = BattleSim::tile_to_map_x(td->x);
    i16 ty = td->y;
    u16 flags = 0;

    for (i16 j = 0; j < 4; j++) {
        flags |= world.map.flags(static_cast<i16>(mx + j - 2), ty) & 0x3000U;
    }
    u16 want = static_cast<u16>(0x1000U << world.regions[region_idx]->side);
    return (flags == want) ? 1 : 0;
}

/* Repair damaged buildings in eligible regions at season change */
void SeasonVictorySim::repair_buildings(u8 season_4)
{
    static constexpr u8 thresh[4] = { 1, 3, 2, 4 };
    WorldState &world = engine_.world_mut();
    char msg_buf[120];
    i16 repaired = 0;

    for (u8 reg_idx = 0; reg_idx < world.region_count; reg_idx++) {
        if (world.regions[reg_idx]->mason_count >= thresh[season_4]) {
            for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
                TileDef *td = &world.tile_defs[i];
                if (td->region_idx == reg_idx &&
                    td->condition < 8 &&
                    tile_owned_by(static_cast<i16>(i), reg_idx)) {
                    td->condition = 8;
                    repaired++;
                }
            }
        }
    }

    if (repaired > 0) {
        engine_.events().on_wait_ticks(36UL);
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%d building%s repaired.",
                            static_cast<int>(repaired), BattleSim::plural_s(repaired));
        engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, false);
    }
}

} // namespace stronghold
