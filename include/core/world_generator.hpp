#pragma once

/*
 * WorldGenerator: Procedural world/terrain generator, river carving, elevation,
 * slope passability, and new-game/session reset owned by GameEngine.
 */

#include "types.hpp"

namespace stronghold {

class GameEngine;

class WorldGenerator {
public:
    explicit WorldGenerator(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    WorldGenerator(const WorldGenerator &) = delete;
    WorldGenerator &operator=(const WorldGenerator &) = delete;
    WorldGenerator(WorldGenerator &&) = delete;
    WorldGenerator &operator=(WorldGenerator &&) = delete;

    void mark_water_tris();
    void generate_map();
    void init_tile_defs();
    void clear_units();
    void reset_session();
    void new_game();
    void mark_slopes();

    static void normalize_answer(char *str) noexcept;

private:
    i16  river_dir_clear(i16 x, i16 y, u8 dir) const;
    u8   pick_river_dir(i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt);
    void mark_water_cell(i16 x, i16 y);
    void carve_rivers();

    GameEngine &engine_;
};

} // namespace stronghold
