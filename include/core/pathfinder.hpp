#pragma once

/*
 * Pathfinder: 161x161 BFS pathfinding and enemy bridge/breach placement
 * owned by GameEngine.
 */

#include "types.hpp"

namespace stronghold {

class GameEngine;

class Pathfinder {
public:
    explicit Pathfinder(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    Pathfinder(const Pathfinder &) = delete;
    Pathfinder &operator=(const Pathfinder &) = delete;
    Pathfinder(Pathfinder &&) = delete;
    Pathfinder &operator=(Pathfinder &&) = delete;

    void flood_fill(i16 start_x, i16 start_y, u8 flags);
    u8   find_path(i16 unit_idx);
    u8   try_breach_wall(i16 unit_idx, void *a, void *b);

private:
    GameEngine &engine_;
};

} // namespace stronghold
