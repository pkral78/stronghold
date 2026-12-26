/*
 * adnd_rules.cpp: Pure Tier-1 BECMI / D&D Rules Cyclopedia combat rules,
 * THAC0 tables, flanking, morale scoring, ability level scaling, enemy tier
 * caps / lair limits, and off-screen power helpers.
 */
#include <algorithm>
#include <cstdlib>

#include "adnd_rules.hpp"
#include "battle_scene.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"

namespace stronghold::adnd {

namespace {

constexpr bool has_valid_region(const WorldState &world, u8 region_idx) noexcept
{
    return region_idx < world.regions.size() && world.regions[region_idx] != nullptr;
}

i8 safe_stat_mod(const GameEngine &engine, u8 region_idx, u8 stat_id) noexcept
{
    const WorldState &world = engine.world();
    if (!has_valid_region(world, region_idx) || stat_id >= 6U) {
        return 0;
    }
    const u8 val = world.regions[region_idx]->abilities[stat_id];
    if (val < 4U)  return -3;
    if (val < 6U)  return -2;
    if (val < 9U)  return -1;
    if (val < 13U) return  0;
    if (val < 16U) return  1;
    if (val < 18U) return  2;
    return 3;
}

i16 safe_unit_ac(const GameEngine &engine, const Unit *u) noexcept
{
    const UnitDef *def = &kUnitDefs[u->unit_type];
    if (def->char_class == -1) {
        return static_cast<i16>(def->base_ac);
    }
    if (has_valid_region(engine.world(), u->region_idx)) {
        return static_cast<i16>(engine.units().calc_ac(u));
    }
    return static_cast<i16>(def->base_ac) - static_cast<i16>(u->armor_bonus());
}

bool is_valid_flank_combatant(const DisplayEntity *e) noexcept
{
    return e != nullptr &&
           e->unit != nullptr &&
           e->unit_def != nullptr &&
           e->state == 0U &&
           e->flee_state == 0U &&
           e->is_flying == 0U &&
           (e->buff_flags & to_raw(BuffFlag::Reviving)) == 0U &&
           (e->status_flags & to_raw(EntStatus::Incapacitated)) == 0U;
}

} // namespace

i16 thac0(const Unit *u) noexcept
{
    if (u == nullptr || u->unit_type >= 42U) {
        return 19;
    }
    const i8 cls = kUnitDefs[u->unit_type].char_class;
    const u8 lv  = std::max<u8>(1U, u->level);

    switch (cls) {
    case 0: /* Fighter */
    case 4: /* Dwarf */
    case 5: /* Elf */
    case 6: /* Halfling */
        if (lv >= 28U) {
            return 2;
        }
        return static_cast<i16>(19 - ((static_cast<i16>(lv) - 1) / 3) * 2);

    case 2: /* Cleric */
    case 3: /* Thief */
        if (lv >= 33U) {
            return 3;
        }
        return static_cast<i16>(19 - ((static_cast<i16>(lv) - 1) / 4) * 2);

    case 1: /* Mage */
        if (lv >= 36U) {
            return 5;
        }
        return static_cast<i16>(19 - ((static_cast<i16>(lv) - 1) / 5) * 2);

    default: /* Monster indexed by HD = max(1, level) */
        if (lv <= 9U) {
            return static_cast<i16>(20 - static_cast<i16>(lv));
        }
        return std::max<i16>(4, static_cast<i16>(10 - (static_cast<i16>(lv) - 10) / 2));
    }
}

i16 effective_ac(const GameEngine &engine, const DisplayEntity *def) noexcept
{
    if (def == nullptr || def->unit == nullptr || def->unit->unit_type >= 42U) {
        return 9;
    }
    i16 ac = safe_unit_ac(engine, def->unit);

    if ((def->buff_flags & to_raw(BuffFlag::Braced)) != 0U) {
        ac = static_cast<i16>(ac - 1);
    }
    if ((def->buff_flags & to_raw(BuffFlag::Sanctuary)) != 0U) {
        ac = static_cast<i16>(ac - 2);
    }
    if ((def->buff_flags & (to_raw(BuffFlag::Chilled) | to_raw(BuffFlag::Rooted))) != 0U ||
        (def->status_flags & to_raw(EntStatus::Webbed)) != 0U) {
        ac = static_cast<i16>(ac + 2);
    }
    return std::clamp<i16>(ac, -10, 10);
}

bool is_flanked(const BattleScene &battle, const DisplayEntity *atk, const DisplayEntity *def) noexcept
{
    if (atk == nullptr || def == nullptr || def->is_flying != 0U) {
        return false;
    }
    if ((def->facing == 0U && atk->x < def->x) ||
        (def->facing != 0U && atk->x > def->x)) {
        return true;
    }

    bool has_left  = false;
    bool has_right = false;
    const u8 count = std::min<u8>(battle.entity_count, static_cast<u8>(BattleScene::kMaxEntities));
    for (u8 i = 0U; i < count; i++) {
        const DisplayEntity *e = &battle.entities[i];
        if (!is_valid_flank_combatant(e) || e->side == def->side) {
            continue;
        }
        const i32 dx = std::abs(static_cast<i32>(e->x) - static_cast<i32>(def->x));
        const i32 dy = std::abs(static_cast<i32>(e->y) - static_cast<i32>(def->y));
        if (dx <= 28 && dy <= 10) {
            if (e->x < def->x) {
                has_left = true;
            } else if (e->x > def->x) {
                has_right = true;
            }
            if (has_left && has_right) {
                return true;
            }
        }
    }
    return false;
}

i16 attack_modifier(const GameEngine &engine, const DisplayEntity *atk, const DisplayEntity *def,
                    bool is_ranged, i16 extra_bonus) noexcept
{
    if (atk == nullptr || atk->unit == nullptr || atk->unit->unit_type >= 42U) {
        return extra_bonus;
    }
    const Unit *u = atk->unit;
    const UnitDef *ad = (atk->unit_def != nullptr) ? atk->unit_def : &kUnitDefs[u->unit_type];
    i16 mod = static_cast<i16>(static_cast<i16>(u->weapon_bonus()) + extra_bonus);

    if (!is_ranged) {
        if (ad->char_class != -1 || (ad->flags3 & UDEF3_STR_DMG_BONUS) != 0U) {
            mod = static_cast<i16>(mod + static_cast<i16>(safe_stat_mod(engine, u->region_idx, 0U)));
        }
        if (def != nullptr && is_flanked(engine.battle(), atk, def)) {
            mod = static_cast<i16>(mod + 2);
        }
    } else if (ad->char_class != -1) {
        mod = static_cast<i16>(mod + static_cast<i16>(safe_stat_mod(engine, u->region_idx, 3U)));
    }

    if ((atk->buff_flags & to_raw(BuffFlag::Chilled)) != 0U) {
        mod = static_cast<i16>(mod - 1);
    }
    return mod;
}

AttackOutcome roll_attack_check(GameEngine &engine, const DisplayEntity *atk, const DisplayEntity *def,
                                bool is_ranged, i16 extra_bonus) noexcept
{
    if (atk == nullptr || atk->unit == nullptr || atk->unit->unit_type >= 42U ||
        def == nullptr || def->unit == nullptr || def->unit->unit_type >= 42U) {
        return AttackOutcome::Miss;
    }
    constexpr u16 kAutoHitMask = to_raw(EntStatus::Asleep) |
                                 to_raw(EntStatus::Held) |
                                 to_raw(EntStatus::Paralyzed) |
                                 to_raw(EntStatus::Stoned);
    if ((def->status_flags & kAutoHitMask) != 0U) {
        return AttackOutcome::Hit;
    }

    const i16 d20 = static_cast<i16>(engine.rand_range(20) + 1U);
    if (d20 == 1) {
        return AttackOutcome::Miss;
    }
    if (d20 == 20) {
        return AttackOutcome::Crit;
    }

    const i16 atk_thac0 = thac0(atk->unit);
    const i16 atk_mod   = attack_modifier(engine, atk, def, is_ranged, extra_bonus);
    const i16 target_ac = effective_ac(engine, def);
    const i16 total     = static_cast<i16>(d20 + atk_mod);
    const i16 need      = static_cast<i16>(atk_thac0 - target_ac);

    if (total >= need) {
        return AttackOutcome::Hit;
    }
    if (total >= static_cast<i16>(atk_thac0 - 9)) {
        return AttackOutcome::Block;
    }
    return AttackOutcome::Miss;
}

u8 morale_score(const GameEngine &engine, const DisplayEntity *e) noexcept
{
    if (e == nullptr || e->unit == nullptr || e->unit->unit_type >= 42U) {
        return 12U;
    }
    const Unit *u = e->unit;
    const UnitDef *ud = (e->unit_def != nullptr) ? e->unit_def : &kUnitDefs[u->unit_type];

    if ((ud->flags1 & (UDEF1_UNDEAD | UDEF1_DRAGON)) != 0U ||
        (ud->flags3 & (UDEF3_CONSTRUCT | UDEF3_MIND_IMMUNE | UDEF3_BOSS_MINDARK)) != 0U ||
        (e->buff_flags & (to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary))) != 0U) {
        return 12U;
    }

    if (e->side == 0U) {
        i16 score = static_cast<i16>(8 + static_cast<i16>(std::min<u8>(3U, static_cast<u8>(u->level / 3U))));
        if (u->is_home()) {
            score = static_cast<i16>(score + 2);
        }
        if (has_valid_region(engine.world(), u->region_idx)) {
            const u8 reg_morale = engine.world().regions[u->region_idx]->morale;
            if (reg_morale >= 75U) {
                score = static_cast<i16>(score + 1);
            } else if (reg_morale < 35U) {
                score = static_cast<i16>(score - 1);
            }
        }
        return static_cast<u8>(std::clamp<i16>(score, 6, 11));
    }

    switch (u->unit_type) {
    case 18U: /* kobold */
        return 6U;

    case 16U: /* giant bat */
    case 17U: /* blast spore */
    case 20U: /* giant toad */
    case 22U: /* goblin */
        return 7U;

    case 7U:  /* orc */
    case 13U: /* giant ant */
    case 14U: /* harpy */
    case 15U: /* dire wolf */
    case 26U: /* evil mage */
    case 29U: /* evil thief */
        return 8U;

    case 9U:  /* evil fighter */
    case 12U: /* carrion crawler */
    case 21U: /* hobgoblin */
    case 24U: /* giant scorpion */
    case 27U: /* medusa */
    case 28U: /* evil cleric */
    case 35U: /* troll */
    case 38U: /* minotaur */
    case 39U: /* cockatrice */
        return 9U;

    case 23U: /* manscorpion */
    case 32U: /* purple worm */
    case 33U: /* griffon */
    case 34U: /* stone giant */
    case 36U: /* fire giant */
    case 37U: /* lesser phoenix */
        return 10U;

    default:
        return 8U;
    }
}

i32 ability_level_pct(const Unit *u, const AbilityDef *def) noexcept
{
    if (u == nullptr || def == nullptr || u->unit_type >= 42U) {
        return 100;
    }
    const u8 base_lv = std::max<u8>(def->min_level, kUnitDefs[u->unit_type].base_level);
    if (u->level <= base_lv) {
        return 100;
    }
    const i32 bonus = std::min<i32>(35, (static_cast<i32>(u->level - base_lv) / 2) * 5);
    return 100 + bonus;
}

u8 scaled_ability_cooldown(const Unit *u, const AbilityDef *def) noexcept
{
    if (u == nullptr || def == nullptr || u->unit_type >= 42U || def->cooldown_ticks == 0U) {
        return 0U;
    }
    const u8 base_cd = def->cooldown_ticks;
    if (kUnitDefs[u->unit_type].side != 0U || u->level < 6U) {
        return base_cd;
    }
    const i32 pct    = (u->level >= 11U) ? 75 : 85;
    const i32 scaled = (static_cast<i32>(base_cd) * pct + 50) / 100;
    return static_cast<u8>(std::max<i32>(14, scaled));
}

u8 enemy_squad_cap(u8 unit_type, u8 monster_threat) noexcept
{
    if (unit_type >= 42U || kUnitDefs[unit_type].side == 0U) {
        return 10U;
    }
    switch (unit_type) {
    /* Tier 1: Horde / Swarm (up to 10) */
    case 6U:  /* skeleton */
    case 7U:  /* orc */
    case 16U: /* giant bat */
    case 18U: /* kobold */
    case 20U: /* giant toad */
    case 21U: /* hobgoblin */
    case 22U: /* goblin */
        return std::min<u8>(10U, static_cast<u8>(monster_threat / 2U + 2U));

    /* Tier 2: Mid-Tier / Evil Humanoids (up to 6) */
    case 9U:  /* evil fighter */
    case 13U: /* giant ant */
    case 14U: /* harpy */
    case 15U: /* dire wolf */
    case 19U: /* obsidian statue */
    case 25U: /* wood golem */
    case 26U: /* evil mage */
    case 28U: /* evil cleric */
    case 29U: /* evil thief */
    case 35U: /* troll */
    case 38U: /* minotaur */
        return std::min<u8>(6U, static_cast<u8>(monster_threat / 3U + 2U));

    /* Tier 2b: Volatile AoE (up to 4) */
    case 17U: /* blast spore */
        return std::min<u8>(4U, static_cast<u8>(monster_threat / 4U + 2U));

    /* Tier 3: Lethal Save-or-Die Specialists (2..4) */
    case 12U: /* carrion crawler */
    case 30U: /* wight */
        return std::min<u8>(4U, static_cast<u8>(monster_threat / 4U + 1U));
    case 24U: /* giant scorpion */
    case 27U: /* medusa */
    case 39U: /* cockatrice */
        return std::min<u8>(3U, static_cast<u8>(monster_threat / 4U + 1U));
    case 23U: /* manscorpion */
    case 40U: /* vampire */
        return std::min<u8>(2U, static_cast<u8>(monster_threat / 4U + 1U));

    /* Tier 4: Apex Giants, Dragons & Mythic (1..3) */
    case 33U: /* griffon */
        return std::min<u8>(3U, static_cast<u8>(monster_threat / 4U + 1U));
    case 32U: /* purple worm */
    case 34U: /* stone giant */
    case 36U: /* fire giant */
        return std::min<u8>(2U, static_cast<u8>(monster_threat / 4U + 1U));
    case 4U:  /* red dragon */
    case 31U: /* blue dragon */
    case 37U: /* lesser phoenix */
        return (monster_threat >= 6U) ? 2U : 1U;
    case 41U: /* Mindark */
        return 1U;

    default:
        return std::min<u8>(6U, static_cast<u8>(monster_threat / 3U + 2U));
    }
}

LairLimits enemy_lair_limits(u8 unit_type) noexcept
{
    switch (unit_type) {
    /* Tier 1: Horde / Swarm */
    case 6U: case 7U: case 16U: case 18U: case 20U: case 21U: case 22U:
        return { 20U, 28U };

    /* Tier 2: Mid-Tier / Evil Humanoids */
    case 9U: case 13U: case 14U: case 15U: case 19U: case 25U:
    case 26U: case 28U: case 29U: case 35U: case 38U:
        return { 12U, 16U };

    /* Tier 2b: Volatile AoE */
    case 17U:
        return { 8U, 10U };

    /* Tier 3: Lethal Save-or-Die Specialists */
    case 12U: case 24U: case 27U: case 30U: case 39U:
        return { 6U, 8U };
    case 23U: case 40U:
        return { 4U, 6U };

    /* Tier 4: Apex */
    case 33U: /* griffon */
        return { 6U, 8U };
    case 4U: case 31U: case 32U: case 34U: case 36U: case 37U: case 41U:
        return { 4U, 6U };

    default:
        return { 12U, 16U };
    }
}

u16 enemy_wave2_squads(u8 unit_type, u16 base_wave2_cnt) noexcept
{
    switch (unit_type) {
    /* Tier 1: Horde / Swarm */
    case 6U: case 7U: case 16U: case 18U: case 20U: case 21U: case 22U:
        return std::max<u16>(1U, base_wave2_cnt);

    /* Tier 2 & 2b */
    case 9U: case 13U: case 14U: case 15U: case 17U: case 19U: case 25U:
    case 26U: case 28U: case 29U: case 35U: case 38U:
        return std::max<u16>(2U, static_cast<u16>(base_wave2_cnt / 2U));

    /* Tier 3: Lethal Save-or-Die Specialists */
    case 12U: case 23U: case 24U: case 27U: case 30U: case 39U: case 40U:
        return std::max<u16>(2U, static_cast<u16>(base_wave2_cnt / 3U));

    /* Tier 4: Apex */
    case 4U: case 31U: case 32U: case 33U: case 34U: case 36U: case 37U:
        return std::max<u16>(1U, static_cast<u16>(base_wave2_cnt / 4U));

    case 41U: /* Mindark */
        return 1U;

    default:
        return std::max<u16>(2U, static_cast<u16>(base_wave2_cnt / 2U));
    }
}

i8 ability_offscreen_bonus(const Unit *u) noexcept
{
    if (u == nullptr || u->unit_type >= 42U) {
        return 0;
    }
    const UnitAbilitySlots &slots = kUnitAbilities[u->unit_type];
    bool has_any = false;
    bool has_t3  = false;
    i32  max_pct = 100;

    for (u8 i = 0U; i < slots.count && i < 3U; i++) {
        const AbilityDef *def = ability_def(slots.slots[i]);
        if (def != nullptr && u->level >= def->min_level) {
            has_any = true;
            if (def->min_level >= 10U ||
                ((def->flags & ABILITY_FLAG_T3_UPGRADE) != 0U && u->level >= 10U)) {
                has_t3 = true;
            }
            const i32 pct = ability_level_pct(u, def);
            if (pct > max_pct) {
                max_pct = pct;
            }
        }
    }

    if (!has_any) {
        return 0;
    }
    if (has_t3 && u->level >= 14U) {
        return 3;
    }
    if (has_t3 || max_pct >= 120) {
        return 2;
    }
    return 1;
}

i8 unit_combat_rating(const GameEngine &engine, const Unit *u) noexcept
{
    if (u == nullptr || u->unit_type >= 42U) {
        return 1;
    }
    const UnitDef *ud = &kUnitDefs[u->unit_type];
    const bool multi_strike = (ud->flags1 & UDEF1_MULTI_STRIKE) != 0U && ud->melee_max_x > 0;
    const bool save_or_die  = (ud->flags1 & UDEF1_PARALYZE_TOUCH) != 0U ||
                              (ud->flags2 & (UDEF2_POISON | UDEF2_PETRIFY_GAZE |
                                             UDEF2_DRAIN_1_LVL | UDEF2_DRAIN_2_LVL)) != 0U ||
                              (ud->flags3 & UDEF3_PETRIFY_TOUCH) != 0U;
    const i32 avg_dmg = (static_cast<i32>(ud->dmg_dice_num) * (static_cast<i32>(ud->dmg_dice_sides) + 1)) / 2 +
                        static_cast<i32>(ud->dmg_bonus);
    const i32 dmg_bonus = std::max<i32>(0, avg_dmg / 2);

    const i32 rating = (20 - static_cast<i32>(thac0(u))) +
                       (9 - static_cast<i32>(safe_unit_ac(engine, u))) +
                       static_cast<i32>(u->weapon_bonus()) +
                       dmg_bonus +
                       static_cast<i32>(u->max_hp / 5U) +
                       static_cast<i32>(ability_offscreen_bonus(u)) +
                       (multi_strike ? 2 : 0) +
                       (save_or_die ? 3 : 0);
    return static_cast<i8>(std::clamp<i32>(rating, 1, 127));
}

i32 offscreen_unit_power(u8 rating, u8 count) noexcept
{
    return static_cast<i32>(
        (static_cast<u32>(rating) * (static_cast<u32>(rating) + 12U) * static_cast<u32>(count)) / 4U);
}

} // namespace stronghold::adnd
