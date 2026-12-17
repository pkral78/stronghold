#pragma once

/*
 * AbilitySystem: Tier-1 headless enhanced combat ability unlock queries,
 * autonomous trigger evaluation, frame stepping, payload resolution, evasion,
 * Chain Lightning fork, concurrent buff/debuff timer ticks, off-screen power
 * rating parity, and on-death Skeleton Bone Reassemble / Lesser Phoenix
 * Rebirth Flare hooks.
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

    static constexpr u8 kEnemyGlobalCooldownTicks = 24U;

    static i8   offscreen_rating_bonus(const Unit *u) noexcept;
    static bool unit_has_ability_unlocked(const Unit *u, AbilityId id) noexcept;
    static void init_entity_cooldowns(DisplayEntity *e, u8 spawn_ordinal) noexcept;
    static bool is_reviving(const DisplayEntity *e) noexcept
    {
        return e != nullptr && (e->buff_flags & to_raw(BuffFlag::Reviving)) != 0U;
    }

    bool try_on_death_ability(DisplayEntity *victim);
    bool try_trigger_ability(u8 ent_idx);
    void step_active_ability(u8 ent_idx);
    bool try_evade_hit(DisplayEntity *def, u8 def_idx, bool is_aoe);
    void on_lightning_bolt_hit(DisplayEntity *caster, DisplayEntity *primary, i16 primary_dmg = 0);
    void tick_entity_timers(u8 ent_idx);
    void tick_battle_timers() noexcept;

private:
    bool try_trigger_slot(DisplayEntity *e, u8 ent_idx, u8 slot);
    void resolve_ability_impact(DisplayEntity *e, u8 ent_idx, const AbilityDef *def);

    GameEngine &engine_;
};

} // namespace stronghold
