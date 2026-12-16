/*
 * ability_system.cpp: Tier-1 headless ability unlock evaluation, off-screen
 *                     power rating bonus, and Skeleton Bone Reassemble hook.
 */
#include "game_engine.hpp"

namespace stronghold {

/* Returns true if unit u is eligible for ability id based on unit_type and level. */
bool AbilitySystem::unit_has_ability_unlocked(const Unit *u, AbilityId id) noexcept
{
    if (u == nullptr || u->unit_type >= 42U) {
        return false;
    }
    const AbilityDef *def = ability_def(id);
    if (def == nullptr || def->unit_type != u->unit_type) {
        return false;
    }
    const UnitAbilitySlots &slots = kUnitAbilities[u->unit_type];
    for (u8 i = 0U; i < slots.count && i < 3U; i++) {
        if (slots.slots[i] == id) {
            return u->level >= def->min_level;
        }
    }
    return false;
}

/* Flat off-screen combat rating bonus: +0 (locked/none), +1 (T1/T2/monster), +2 (T3). */
i8 AbilitySystem::offscreen_rating_bonus(const Unit *u) noexcept
{
    if (u == nullptr || u->unit_type >= 42U) {
        return 0;
    }
    const UnitAbilitySlots &slots = kUnitAbilities[u->unit_type];
    bool has_any = false;
    bool has_t3  = false;
    for (u8 i = 0U; i < slots.count && i < 3U; i++) {
        const AbilityId id = slots.slots[i];
        const AbilityDef *def = ability_def(id);
        if (def != nullptr && u->level >= def->min_level) {
            has_any = true;
            if (def->min_level >= 10U ||
                ((def->flags & ABILITY_FLAG_T3_UPGRADE) != 0U && u->level >= 10U)) {
                has_t3 = true;
            }
        }
    }
    if (!has_any) {
        return 0;
    }
    return has_t3 ? 2 : 1;
}

/* Intercepts lethal normal blow on final-troop Skeleton once per battle (45% chance). */
bool AbilitySystem::try_on_death_reassemble(DisplayEntity *victim)
{
    if (engine_.config().enhanced_combat == 0U ||
        victim == nullptr ||
        victim->unit == nullptr ||
        victim->unit_def == nullptr) {
        return false;
    }
    if (victim->state == 2U || victim->flee_state == 2U) {
        return false;
    }
    if (!unit_has_ability_unlocked(victim->unit, AbilityId::BoneReassemble)) {
        return false;
    }
    if ((victim->status_flags & to_raw(EntStatus::Incapacitated)) != 0U) {
        return false;
    }
    if (victim->unit->count != 1U) {
        return false;
    }
    if ((victim->buff_flags & (to_raw(BuffFlag::Reassembled) | to_raw(BuffFlag::Reviving))) != 0U) {
        return false;
    }
    if (engine_.rand_range(100) >= 45U) {
        return false;
    }

    engine_.battle_sim().reset_anim(victim);
    victim->dx = 0;
    victim->dy = 0;
    victim->state = 0U;
    victim->action_timer = 0U;

    const i32 hp35 = (static_cast<i32>(victim->max_hp) * 35) / 100;
    victim->cur_hp = static_cast<u8>(hp35 < 1 ? 1 : hp35);
    victim->buff_flags = static_cast<u8>(victim->buff_flags |
                                         to_raw(BuffFlag::Reassembled) |
                                         to_raw(BuffFlag::Reviving));
    victim->ability_id = static_cast<u8>(AbilityId::BoneReassemble);
    victim->ability_frame = 0U;
    victim->ability_subtick = 0U;

    const u8 sfx = (victim->unit_def->death_snd >= 0)
                       ? static_cast<u8>(victim->unit_def->death_snd)
                       : 4U;
    engine_.events().on_sfx(sfx, victim->x);
    return true;
}

} // namespace stronghold
