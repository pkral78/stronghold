#pragma once

/*
 * adnd_rules.hpp: Pure Tier-1 BECMI / D&D Rules Cyclopedia combat tables,
 * THAC0 vs. AC resolution, flanking, morale scoring, ability level scaling,
 * enemy tier caps / lair limits, and off-screen power helpers.
 *
 * Zero render/, ui/, or plat/ dependencies; pure integer math, zero heap allocs.
 */

#include "types.hpp"
#include "game_types.hpp"
#include "ability_defs.hpp"

namespace stronghold {

class BattleScene;
class GameEngine;

namespace adnd {

enum class AttackOutcome : u8 {
    Miss  = 0, /* natural 1, or failed to beat unarmored AC 9 */
    Block = 1, /* beat AC 9, deflected by target's armor/DEX/ward */
    Hit   = 2, /* normal hit */
    Crit  = 3  /* natural 20: guaranteed hit + 2x weapon damage */
};

enum class CombatCue : u8 {
    None        = 0,
    Miss        = 1,
    Block       = 2,
    Crit        = 3,
    MoraleBreak = 4
};

struct LairLimits {
    u8 soft_limit;
    u8 hard_cap;
};

/* BECMI THAC0 (Rules Cyclopedia p. 107) by class level or monster HD. */
i16 thac0(const Unit *u) noexcept;

/* Effective on-screen AC with Braced/Sanctuary/Chilled/Rooted/Webbed, clamped [-10, 10]. */
i16 effective_ac(const GameEngine &engine, const DisplayEntity *def) noexcept;

/* True for ground targets attacked from behind facing or pincered left+right (dx<=28, dy<=10). */
bool is_flanked(const BattleScene &battle, const DisplayEntity *atk, const DisplayEntity *def) noexcept;

/* Attack roll modifier (weapon + STR/DEX + melee flank +2 - Chilled 1 + extra_bonus). */
i16 attack_modifier(const GameEngine &engine, const DisplayEntity *atk, const DisplayEntity *def,
                    bool is_ranged, i16 extra_bonus = 0) noexcept;

/* 1d20 THAC0 vs. AC check (incapacitated auto-hits without consuming RNG). */
AttackOutcome roll_attack_check(GameEngine &engine, const DisplayEntity *atk, const DisplayEntity *def,
                                bool is_ranged, i16 extra_bonus = 0) noexcept;

/* BECMI morale score (2d6 <= score holds; 12 = fearless / immune). */
u8 morale_score(const GameEngine &engine, const DisplayEntity *e) noexcept;

/* Level-scaled ability potency percentage (100..135; +5% per 2 levels above base/unlock). */
i32 ability_level_pct(const Unit *u, const AbilityDef *def) noexcept;

/* Level-scaled ability cooldown ticks (player Lv 6..10: 85%, Lv 11+: 75%, floor 14; 0 passive). */
u8 scaled_ability_cooldown(const Unit *u, const AbilityDef *def) noexcept;

/* Tier-scaled maximum enemy squad size for unit_type at world.monster_threat. */
u8 enemy_squad_cap(u8 unit_type, u8 monster_threat) noexcept;

/* Tier-scaled enemy lair soft/hard total_units limits. */
LairLimits enemy_lair_limits(u8 unit_type) noexcept;

/* Tier-scaled Wave-2 lair squad count from base wave2_unit_count(). */
u16 enemy_wave2_squads(u8 unit_type, u16 base_wave2_cnt) noexcept;

/* Finer off-screen ability rating bonus (+0/+1/+2/+3) for enhanced unit_combat_rating(). */
i8 ability_offscreen_bonus(const Unit *u) noexcept;

/* BECMI-aligned off-screen combat rating clamped to [1, 127]. */
i8 unit_combat_rating(const GameEngine &engine, const Unit *u) noexcept;

/* Sub-quadratic overflow-safe power formula shared by off-screen resolver & power bar. */
i32 offscreen_unit_power(u8 rating, u8 count) noexcept;

} // namespace adnd

} // namespace stronghold
