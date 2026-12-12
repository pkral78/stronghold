#pragma once

/*
 * SeasonVictorySim: Castle promotion, victory condition checks, seasonal time
 * progression & seasonal building repairs owned by GameEngine.
 */

#include "types.hpp"

namespace stronghold {

class GameEngine;

class SeasonVictorySim {
public:
    explicit SeasonVictorySim(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    SeasonVictorySim(const SeasonVictorySim &) = delete;
    SeasonVictorySim &operator=(const SeasonVictorySim &) = delete;
    SeasonVictorySim(SeasonVictorySim &&) = delete;
    SeasonVictorySim &operator=(SeasonVictorySim &&) = delete;

    u8   all_enemies_defeated() const;
    u8   promote_castle(u8 is_growth);
    u8   on_enemy_defeated(u8 region_idx);
    void count_player_buildings();
    void check_castle_growth();
    u16  needed_buildings() const;
    u8   needed_popularity() const;
    void advance_season();
    u8   tile_owned_by(i16 tile_idx, u8 region_idx) const;
    void repair_buildings(u8 season_4);

private:
    GameEngine &engine_;
};

} // namespace stronghold
