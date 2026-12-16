#pragma once

/*
 * AbilitySystem: Tier-1 headless enhanced combat ability unlock queries,
 * off-screen power rating parity, and on-death Skeleton Bone Reassemble hook.
 */

#include "types.hpp"
#include "game_types.hpp"
#include "ability_defs.hpp"

namespace stronghold {

class GameEngine;

class AbilitySystem {
public:
    explicit AbilitySystem(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    AbilitySystem(const AbilitySystem &) = delete;
    AbilitySystem &operator=(const AbilitySystem &) = delete;
    AbilitySystem(AbilitySystem &&) = delete;
    AbilitySystem &operator=(AbilitySystem &&) = delete;

    static i8   offscreen_rating_bonus(const Unit *u) noexcept;
    static bool unit_has_ability_unlocked(const Unit *u, AbilityId id) noexcept;
    bool        try_on_death_reassemble(DisplayEntity *victim);

private:
    GameEngine &engine_;
};

} // namespace stronghold
