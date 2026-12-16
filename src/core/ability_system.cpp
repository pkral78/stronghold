/*
 * ability_system.cpp: Tier-1 headless enhanced combat ability system —
 *                     autonomous trigger evaluation, frame stepping,
 *                     payload resolution, evasion, Chain Lightning fork,
 *                     concurrent buff/debuff timers, off-screen rating
 *                     parity, and Skeleton Bone Reassemble.
 */
#include <algorithm>
#include <array>
#include <cstdlib>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

namespace {

bool is_valid_combatant(const DisplayEntity *e) noexcept
{
    return e != nullptr &&
           e->unit != nullptr &&
           e->unit_def != nullptr &&
           e->state == 0U &&
           e->flee_state == 0U &&
           (e->buff_flags & to_raw(BuffFlag::Reviving)) == 0U;
}

bool is_ranged_or_caster(const DisplayEntity *e) noexcept
{
    if (e == nullptr || e->unit_def == nullptr) {
        return false;
    }
    const UnitDef *ud = e->unit_def;
    return (ud->flags1 & (UDEF1_MAGE | UDEF1_CLERIC | UDEF1_SPELLCASTER | UDEF1_CHARM_CASTER)) != 0U ||
           (ud->flags2 & UDEF2_RANGED_ATTACK) != 0U ||
           (ud->flags3 & UDEF3_KITE_RANGED) != 0U;
}

bool is_poison_susceptible(const DisplayEntity *e) noexcept
{
    if (e == nullptr || e->unit_def == nullptr) {
        return false;
    }
    return (e->unit_def->flags1 & UDEF1_UNDEAD) == 0U &&
           (e->unit_def->flags3 & UDEF3_CONSTRUCT) == 0U;
}

bool find_melee_reach_enemy(const BattleScene &battle, const DisplayEntity *self,
                            bool prefer_poisonable, u8 *out_idx) noexcept
{
    const AnimSpec *self_spec = self->anim_spec();
    const i16 self_hw = (self_spec != nullptr) ? self_spec->half_width : 5;
    i16 best_score = -32767;
    u8 best_idx = 0xFFU;

    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *cand = &battle.entities[i];
        if (!is_valid_combatant(cand) || cand->side == self->side ||
            cand->is_flying != 0U || cand->y > 0x14) {
            continue;
        }
        const AnimSpec *cspec = cand->anim_spec();
        const i16 cand_hw = (cspec != nullptr) ? cspec->half_width : 5;
        const i16 dx = static_cast<i16>(std::abs(static_cast<int>(self->x) - static_cast<int>(cand->x)));
        const i16 dy = static_cast<i16>(std::abs(static_cast<int>(self->y) - static_cast<int>(cand->y)));
        const i16 max_reach = static_cast<i16>(self_hw + cand_hw + 6);
        if (dx > max_reach || dy > 8) {
            continue;
        }
        i16 score = static_cast<i16>(256 - dx - dy);
        if (prefer_poisonable && is_poison_susceptible(cand) &&
            (cand->buff_flags & to_raw(BuffFlag::Poisoned)) == 0U) {
            score = static_cast<i16>(score + 500);
        }
        if (score > best_score) {
            best_score = score;
            best_idx   = i;
        }
    }
    if (best_idx == 0xFFU) {
        return false;
    }
    *out_idx = best_idx;
    return true;
}

i16 abs_dx(const DisplayEntity *a, const DisplayEntity *b) noexcept
{
    return static_cast<i16>(std::abs(static_cast<int>(a->x) - static_cast<int>(b->x)));
}

i16 abs_dy(const DisplayEntity *a, const DisplayEntity *b) noexcept
{
    return static_cast<i16>(std::abs(static_cast<int>(a->y) - static_cast<int>(b->y)));
}

i16 scale_pct(i16 val, i32 num, i32 den) noexcept
{
    const i32 scaled = (static_cast<i32>(val) * num + (den / 2)) / den;
    if (scaled < 1) {
        return 1;
    }
    return static_cast<i16>(scaled > 32767 ? 32767 : scaled);
}

void set_ability_vfx(DisplayEntity *e, AbilityVfxKind kind, u8 timer, u8 count,
                     const i16 *xs, const i16 *ys) noexcept
{
    e->ability_vfx       = static_cast<u8>(kind);
    e->ability_vfx_timer = timer;
    const u8 clamped     = (count > 3U) ? 3U : count;
    e->ability_vfx_count = clamped;
    for (u8 i = 0U; i < 3U; i++) {
        if (i < clamped && xs != nullptr && ys != nullptr) {
            e->ability_vfx_x[i] = xs[i];
            e->ability_vfx_y[i] = ys[i];
        } else {
            e->ability_vfx_x[i] = 0;
            e->ability_vfx_y[i] = 0;
        }
    }
}

void start_ability(DisplayEntity *e, u8 slot, const AbilityDef *def, u8 target_idx) noexcept
{
    e->ability_id      = static_cast<u8>(def->id);
    e->ability_frame   = 0U;
    e->ability_subtick = 0U;
    e->ability_cd[slot] = def->cooldown_ticks;
    e->dx              = 0;
    e->dy              = 0;
    e->action_state    = 0U;
    e->frame_num       = 0U;
    e->target_idx      = target_idx;
}

void clear_active_ability(DisplayEntity *e) noexcept
{
    e->ability_id      = 0U;
    e->ability_frame   = 0U;
    e->ability_subtick = 0U;
    e->target_idx      = 0xFFU;
}

bool find_best_enemy(const BattleScene &battle, const DisplayEntity *self,
                     i16 min_dx, i16 max_dx, i16 max_dy, bool ground_only,
                     u16 prefer_flags1, bool prefer_caster_ranged,
                     bool prefer_unrooted, bool prefer_poisonable,
                     u8 *out_idx) noexcept
{
    i16 best_score = -32767;
    u8  best_idx   = 0xFFU;

    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *cand = &battle.entities[i];
        if (!is_valid_combatant(cand) || cand->side == self->side || cand->y > 0x14) {
            continue;
        }
        if (ground_only && cand->is_flying != 0U) {
            continue;
        }
        const i16 dx = abs_dx(self, cand);
        const i16 dy = abs_dy(self, cand);
        if (dx < min_dx || dx > max_dx || dy > max_dy) {
            continue;
        }

        i16 score = static_cast<i16>(256 - dx - dy);
        if (prefer_flags1 != 0U && (cand->unit_def->flags1 & prefer_flags1) != 0U) {
            score = static_cast<i16>(score + 1000);
        }
        if (prefer_caster_ranged && is_ranged_or_caster(cand)) {
            score = static_cast<i16>(score + 1000);
        }
        if (prefer_unrooted && (cand->buff_flags & to_raw(BuffFlag::Rooted)) == 0U) {
            score = static_cast<i16>(score + 500);
        }
        if (prefer_poisonable && is_poison_susceptible(cand) &&
            (cand->buff_flags & to_raw(BuffFlag::Poisoned)) == 0U) {
            score = static_cast<i16>(score + 500);
        }

        if (score > best_score) {
            best_score = score;
            best_idx   = i;
        }
    }

    if (best_idx == 0xFFU) {
        return false;
    }
    *out_idx = best_idx;
    return true;
}

u8 collect_enemies_sorted(const BattleScene &battle, const DisplayEntity *self,
                          i16 max_dx, i16 max_dy, bool ground_only,
                          u8 max_out, std::array<u8, 8> &out_indices,
                          const DisplayEntity *origin = nullptr) noexcept
{
    struct Cand {
        u8  idx;
        i16 dist;
    };
    std::array<Cand, BattleScene::kMaxEntities> cands{};
    u8 count = 0U;
    const DisplayEntity *ref = (origin != nullptr) ? origin : self;

    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *e = &battle.entities[i];
        if (!is_valid_combatant(e) || e->side == self->side || e->y > 0x14) {
            continue;
        }
        if (ground_only && e->is_flying != 0U) {
            continue;
        }
        const i16 dx = abs_dx(ref, e);
        const i16 dy = abs_dy(ref, e);
        if (dx <= max_dx && dy <= max_dy) {
            cands[count++] = { i, static_cast<i16>(dx + dy) };
        }
    }

    std::sort(cands.begin(), cands.begin() + count,
              [](const Cand &a, const Cand &b) { return a.dist < b.dist; });

    const u8 limit = (count < max_out) ? count : max_out;
    for (u8 i = 0U; i < limit; i++) {
        out_indices[i] = cands[i].idx;
    }
    return limit;
}

bool can_physical_hit(const DisplayEntity *atk, const DisplayEntity *def,
                      bool is_ranged, i8 min_wpn_override = -10) noexcept
{
    const UnitDef *td = def->unit_def;
    const i8 wpn = std::max(BattleSim::get_weapon_bonus(atk), min_wpn_override);
    if ((td->flags2 & UDEF2_REQ_MAGIC_WPN) != 0U && wpn <= 0) {
        return false;
    }
    if ((td->flags3 & UDEF3_REQ_PLUS2_WPN) != 0U && wpn <= 1) {
        return false;
    }
    if (is_ranged && (td->flags2 & UDEF2_MISSILE_IMMUNE) != 0U) {
        return false;
    }
    return true;
}

i16 roll_base_physical_dmg(GameEngine &engine, const DisplayEntity *atk)
{
    const UnitDef *ad = atk->unit_def;
    i16 dmg = static_cast<i16>(
        static_cast<i16>(engine.kingdom().roll_dice(static_cast<i16>(ad->dmg_dice_num),
                                                    static_cast<i16>(ad->dmg_dice_sides))) +
        static_cast<i16>(ad->dmg_bonus) +
        static_cast<i16>(BattleSim::get_weapon_bonus(atk)));

    if (dmg != 0 && (ad->flags3 & UDEF3_STR_DMG_BONUS) != 0U && atk->unit != nullptr) {
        const u8 reg = atk->unit->region_idx;
        if (reg < engine.world().regions.size() && engine.world().regions[reg] != nullptr) {
            dmg = static_cast<i16>(dmg + static_cast<i16>(engine.battle_sim().get_stat_mod(reg, 0U)));
        }
    }
    return (dmg < 1) ? 1 : dmg;
}

void apply_ability_stun(BattleSim &sim, DisplayEntity *tgt, u8 ticks)
{
    if (tgt == nullptr || tgt->state == 2U || tgt->flee_state != 0U ||
        (tgt->buff_flags & (to_raw(BuffFlag::Reviving) | to_raw(BuffFlag::Braced))) != 0U) {
        return;
    }
    tgt->dx           = 0;
    tgt->dy           = 0;
    tgt->state        = 1U;
    tgt->action_timer = ticks;
    tgt->frame_num    = 0U;
    sim.reset_anim(tgt);
    clear_active_ability(tgt);
}

void apply_ability_knockback(BattleSim &sim, const DisplayEntity *src,
                             DisplayEntity *tgt, u8 tgt_idx, i16 dist_px)
{
    if (tgt == nullptr || tgt->state == 2U || tgt->flee_state != 0U ||
        tgt->is_flying != 0U ||
        (tgt->buff_flags & (to_raw(BuffFlag::Reviving) | to_raw(BuffFlag::Braced))) != 0U) {
        return;
    }
    const i16 dir = (tgt->x >= src->x) ? 1 : -1;
    (void)sim.move_entity_clamped(tgt, tgt_idx, static_cast<i16>(tgt->x + dir * dist_px), false);
}

bool resolve_physical_strike(GameEngine &engine, DisplayEntity *atk, DisplayEntity *def,
                             u8 def_idx, i16 dmg, bool is_ranged, i8 min_wpn_override,
                             bool check_evade, bool clash_fx, bool *out_killed = nullptr)
{
    if (out_killed != nullptr) {
        *out_killed = false;
    }
    if (!is_valid_combatant(def)) {
        return false;
    }
    if (!can_physical_hit(atk, def, is_ranged, min_wpn_override)) {
        return false;
    }
    if (check_evade && engine.abilities().try_evade_hit(def, def_idx, false)) {
        return false;
    }

    const u8 killed = engine.battle_sim().apply_damage(atk, def, dmg, false);
    const bool reviving = AbilitySystem::is_reviving(def);
    if (!reviving && (dmg > 0 || killed != 0U)) {
        def->hit_flash = 3U;
        if (clash_fx) {
            atk->clash_spark = 2U;
            atk->clash_x     = static_cast<i16>((atk->screen_x + def->screen_x) / 2);
            atk->clash_y     = static_cast<i16>((atk->screen_y + def->screen_y) / 2 - 10);
        }
    }
    if (out_killed != nullptr) {
        *out_killed = (killed != 0U);
    }
    return !reviving;
}

bool try_retreat_blink(BattleSim &sim, DisplayEntity *e, u8 ent_idx, i16 threat_x, i16 dist_px)
{
    const i16 dir_away = (threat_x >= e->x) ? -1 : 1;
    if (sim.move_entity_clamped(e, ent_idx, static_cast<i16>(e->x + dir_away * dist_px), true)) {
        return true;
    }
    return sim.move_entity_clamped(e, ent_idx, static_cast<i16>(e->x - dir_away * dist_px), true);
}

DisplayEntity *resolve_or_refresh_target(BattleScene &battle, const DisplayEntity *self,
                                         u8 &tgt_idx, i16 min_dx, i16 max_dx, i16 max_dy,
                                         bool ground_only, u16 prefer_flags1,
                                         bool prefer_cr, bool prefer_unrooted,
                                         bool prefer_poisonable, i16 max_valid_dx) noexcept
{
    if (tgt_idx < battle.entity_count && is_valid_combatant(&battle.entities[tgt_idx]) &&
        battle.entities[tgt_idx].side != self->side &&
        abs_dx(self, &battle.entities[tgt_idx]) <= max_valid_dx &&
        abs_dy(self, &battle.entities[tgt_idx]) <= max_dy) {
        return &battle.entities[tgt_idx];
    }
    if (find_best_enemy(battle, self, min_dx, max_dx, max_dy, ground_only, prefer_flags1,
                        prefer_cr, prefer_unrooted, prefer_poisonable, &tgt_idx)) {
        return &battle.entities[tgt_idx];
    }
    return nullptr;
}

u8 find_secondary_enemy_near(const BattleScene &battle, const DisplayEntity *self,
                             const DisplayEntity *origin, u8 exclude_idx,
                             i16 max_dx, i16 max_dy) noexcept
{
    u8 sec_idx = 0xFFU;
    i16 best_dist = 32767;
    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *cand = &battle.entities[i];
        if (i == exclude_idx || cand == origin) {
            continue;
        }
        if (!is_valid_combatant(cand) || cand->side == self->side || cand->y > 0x14) {
            continue;
        }
        const i16 dx = abs_dx(origin, cand);
        const i16 dy = abs_dy(origin, cand);
        if (dx <= max_dx && dy <= max_dy) {
            const i16 d = static_cast<i16>(dx + dy);
            if (d < best_dist) {
                best_dist = d;
                sec_idx   = i;
            }
        }
    }
    return sec_idx;
}

void execute_escape_blink(GameEngine &engine, BattleScene &battle, BattleSim &sim,
                          DisplayEntity *e, u8 ent_idx, DisplayEntity *tgt, u8 tgt_idx,
                          i16 search_range, i16 blink_dist, AbilityVfxKind vfx_kind, u8 vfx_timer)
{
    if ((e->buff_flags & to_raw(BuffFlag::Rooted)) != 0U) {
        return;
    }
    i16 vfx_x = e->screen_x;
    i16 vfx_y = e->screen_y;
    i16 threat_x = static_cast<i16>(e->x + ((e->facing == 0U) ? 10 : -10));
    if (tgt != nullptr) {
        threat_x = tgt->x;
    } else if (find_best_enemy(battle, e, 0, search_range, 14, false, 0U, false, false, false, &tgt_idx)) {
        tgt = &battle.entities[tgt_idx];
        threat_x = tgt->x;
    }
    (void)try_retreat_blink(sim, e, ent_idx, threat_x, blink_dist);
    if (tgt != nullptr) {
        e->facing = (tgt->x < e->x) ? 1U : 0U;
    }
    set_ability_vfx(e, vfx_kind, vfx_timer, 1U, &vfx_x, &vfx_y);
    engine.events().on_sfx(0x1BU, e->x);
}

void execute_backstab_blink(GameEngine &engine, BattleScene &battle, BattleSim &sim,
                            DisplayEntity *e, u8 ent_idx, DisplayEntity *tgt, u8 tgt_idx,
                            i16 search_range, bool prefer_cr, i16 behind_off,
                            i32 dmg_pct, u8 heal_hp)
{
    if ((e->buff_flags & to_raw(BuffFlag::Rooted)) != 0U) {
        return;
    }
    tgt = resolve_or_refresh_target(battle, e, tgt_idx, 0, search_range, 14, true,
                                    0U, prefer_cr, false, false, static_cast<i16>(search_range + 8));
    if (tgt == nullptr) {
        return;
    }
    const i16 vfx_x = e->screen_x;
    const i16 vfx_y = e->screen_y;
    const i16 behind_x = (tgt->facing == 0U)
                             ? static_cast<i16>(tgt->x - behind_off)
                             : static_cast<i16>(tgt->x + behind_off);
    (void)sim.move_entity_clamped(e, ent_idx, behind_x, true);
    e->facing = (tgt->x < e->x) ? 1U : 0U;
    if (abs_dx(e, tgt) <= 26) {
        const i16 dmg = scale_pct(roll_base_physical_dmg(engine, e), dmg_pct, 100);
        if (resolve_physical_strike(engine, e, tgt, tgt_idx, dmg, false, -10, true, true) &&
            heal_hp > 0U) {
            const u16 healed = static_cast<u16>(e->cur_hp) + heal_hp;
            e->cur_hp = static_cast<u8>(healed > e->max_hp ? e->max_hp : healed);
            e->heal_glow = 4U;
        }
    }
    set_ability_vfx(e, AbilityVfxKind::SmokePuff, 5U, 1U, &vfx_x, &vfx_y);
    engine.events().on_sfx(0x1BU, e->x);
}

bool has_nearby_ally_below_hp(const BattleScene &battle, const DisplayEntity *self,
                              i16 max_dx, i16 max_dy, u8 pct_num, u8 pct_den) noexcept
{
    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *ally = &battle.entities[i];
        if (!is_valid_combatant(ally) || ally->side != self->side || ally->y > 0x14) {
            continue;
        }
        if (abs_dx(self, ally) <= max_dx && abs_dy(self, ally) <= max_dy &&
            static_cast<u16>(ally->cur_hp) * pct_den < static_cast<u16>(ally->max_hp) * pct_num) {
            return true;
        }
    }
    return false;
}

u8 find_unit_slot(u8 unit_type, AbilityId id) noexcept
{
    if (unit_type >= 42U) {
        return 0xFFU;
    }
    const UnitAbilitySlots &slots = kUnitAbilities[unit_type];
    for (u8 s = 0U; s < slots.count && s < 3U; s++) {
        if (slots.slots[s] == id) {
            return s;
        }
    }
    return 0xFFU;
}

} // namespace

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

/* Evaluates tactical trigger conditions for a single slot on entity e. */
bool AbilitySystem::try_trigger_slot(DisplayEntity *e, u8 ent_idx, u8 slot)
{
    (void)ent_idx;
    const BattleScene &battle = engine_.battle();
    const u8 uid = e->unit->unit_type;
    const AbilityId id = kUnitAbilities[uid].slots[slot];
    const AbilityDef *def = ability_def(id);
    if (def == nullptr || e->ability_cd[slot] != 0U ||
        !unit_has_ability_unlocked(e->unit, id)) {
        return false;
    }

    if ((def->flags & (ABILITY_FLAG_ON_DEATH | ABILITY_FLAG_ON_INCOMING_HIT)) != 0U) {
        return false;
    }

    const bool rooted = (e->buff_flags & to_raw(BuffFlag::Rooted)) != 0U;
    if (rooted && (def->flags & (ABILITY_FLAG_DASH | ABILITY_FLAG_BLINK)) != 0U) {
        return false;
    }
    if ((def->flags & ABILITY_FLAG_AIR) != 0U && e->is_flying == 0U) {
        return false;
    }
    if ((def->flags & ABILITY_FLAG_DASH) != 0U && e->is_flying != 0U) {
        return false;
    }

    u8 tidx = 0xFFU;
    std::array<u8, 8> cluster{};

    switch (id) {
    case AbilityId::ShieldCharge:
        if (find_best_enemy(battle, e, 14, 48, 8, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::WhirlwindCleave: {
        if (e->is_flying != 0U) {
            return false;
        }
        const u8 near_cnt = collect_enemies_sorted(battle, e, 24, 10, true, 3U, cluster);
        if (near_cnt >= 2U) {
            e->facing = (battle.entities[cluster[0]].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, cluster[0]);
            return true;
        }
        if (near_cnt == 1U && abs_dx(e, &battle.entities[cluster[0]]) <= 14 &&
            engine_.rand_range(100) < 25U) {
            e->facing = (battle.entities[cluster[0]].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, cluster[0]);
            return true;
        }
        return false;
    }

    case AbilityId::FrostNova:
        if (find_best_enemy(battle, e, 0, 24, 12, false, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::ArcaneBlink:
        if (e->is_flying != 0U ||
            static_cast<u16>(e->cur_hp) * 4U >= static_cast<u16>(e->max_hp) * 3U) {
            return false;
        }
        if (find_best_enemy(battle, e, 0, 18, 12, false, 0U, false, false, false, &tidx)) {
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::RadiantSmite:
        if (find_best_enemy(battle, e, 0, 64, 14, false, UDEF1_UNDEAD, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::SanctuaryWard:
        if ((e->buff_flags & to_raw(BuffFlag::Sanctuary)) != 0U) {
            return false;
        }
        if (has_nearby_ally_below_hp(battle, e, 48, 14, 7U, 10U)) {
            start_ability(e, slot, def, 0xFFU);
            return true;
        }
        return false;

    case AbilityId::SmokeStepBackstab:
        if (e->is_flying != 0U) {
            return false;
        }
        if (find_best_enemy(battle, e, 0, 56, 12, true, 0U, true, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::VenomBlade: {
        if (e->is_flying != 0U) {
            return false;
        }
        if (find_melee_reach_enemy(battle, e, true, &tidx) &&
            is_poison_susceptible(&battle.entities[tidx])) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;
    }

    case AbilityId::SplitVolley: {
        if (!find_best_enemy(battle, e, 32, 120, 14, false, 0U, false, false, false, &tidx)) {
            return false;
        }
        const u8 pin_slot = find_unit_slot(uid, AbilityId::PinningShot);
        const bool pin_ready = (pin_slot < 3U) && (e->ability_cd[pin_slot] == 0U) &&
                               unit_has_ability_unlocked(e->unit, AbilityId::PinningShot);
        if (pin_ready) {
            const u8 near_t = collect_enemies_sorted(battle, e, 36, 14, false, 2U, cluster,
                                                     &battle.entities[tidx]);
            if (near_t < 2U) {
                return false;
            }
        }
        e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
        start_ability(e, slot, def, tidx);
        return true;
    }

    case AbilityId::PinningShot:
        if (find_best_enemy(battle, e, 24, 110, 14, false, 0U, false, true, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::AcrobaticVault:
        if (e->is_flying != 0U) {
            return false;
        }
        if (find_best_enemy(battle, e, 0, 22, 12, false, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::StarfallBarrage:
        if (find_best_enemy(battle, e, 36, 120, 14, false, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::ShieldWallBrace: {
        if ((e->buff_flags & to_raw(BuffFlag::Braced)) != 0U) {
            return false;
        }
        const bool low_hp = static_cast<u16>(e->cur_hp) * 10U < static_cast<u16>(e->max_hp) * 7U;
        const bool in_melee = find_melee_reach_enemy(battle, e, false, &tidx) ||
                              find_best_enemy(battle, e, 0, 16, 10, true, 0U, false, false, false, &tidx);
        if (low_hp || in_melee) {
            start_ability(e, slot, def, 0xFFU);
            return true;
        }
        return false;
    }

    case AbilityId::HammerShockwave:
        if (e->is_flying != 0U) {
            return false;
        }
        if (find_best_enemy(battle, e, 0, 26, 10, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::DazzlingStone:
        if (find_best_enemy(battle, e, 28, 100, 14, false, 0U, true, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::ScamperLeap:
        if (find_best_enemy(battle, e, 16, 44, 8, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::BerserkRush:
        if (find_best_enemy(battle, e, 16, 52, 8, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::BullCharge:
        if (find_best_enemy(battle, e, 20, 64, 8, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::BoulderSlam:
        if (e->is_flying != 0U) {
            return false;
        }
        if (find_best_enemy(battle, e, 0, 26, 10, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::BatSwarmBlink: {
        if (e->is_flying != 0U) {
            return false;
        }
        const bool low_hp = static_cast<u16>(e->cur_hp) * 5U < static_cast<u16>(e->max_hp) * 4U;
        const i16 min_r = low_hp ? 0 : 30;
        if (find_best_enemy(battle, e, min_r, 90, 14, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;
    }

    case AbilityId::WingGust: {
        const u8 cnt = collect_enemies_sorted(battle, e, 60, 16, true, 4U, cluster);
        if (cnt >= 2U) {
            e->facing = (battle.entities[cluster[0]].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, cluster[0]);
            return true;
        }
        return false;
    }

    case AbilityId::SwoopInferno:
        if (find_best_enemy(battle, e, 24, 80, 16, true, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::DarkRiftTeleport:
        if (e->is_flying != 0U) {
            return false;
        }
        if (find_best_enemy(battle, e, 0, 26, 12, false, 0U, false, false, false, &tidx)) {
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    case AbilityId::VoidNova:
        if (find_best_enemy(battle, e, 0, 44, 14, false, 0U, false, false, false, &tidx)) {
            e->facing = (battle.entities[tidx].x < e->x) ? 1U : 0U;
            start_ability(e, slot, def, tidx);
            return true;
        }
        return false;

    default:
        return false;
    }
}

/* Evaluates and triggers an autonomous Wave-1 ability for ent_idx. */
bool AbilitySystem::try_trigger_ability(u8 ent_idx)
{
    if (engine_.config().enhanced_combat == 0U) {
        return false;
    }
    BattleScene &battle = engine_.battle_mut();
    if (ent_idx >= battle.entity_count) {
        return false;
    }
    DisplayEntity *e = &battle.entities[ent_idx];
    if (!is_valid_combatant(e) || e->ability_id != 0U || e->y > 0x14 ||
        e->unit->unit_type >= 42U) {
        return false;
    }
    if ((e->status_flags & (to_raw(EntStatus::Incapacitated) | to_raw(EntStatus::Immobilized))) != 0U ||
        static_cast<i8>(e->proj_frame) != -1 || BattleSim::can_act(e) == 0U) {
        return false;
    }

    const u8 uid = e->unit->unit_type;
    const UnitAbilitySlots &slots = kUnitAbilities[uid];
    if (slots.count == 0U) {
        return false;
    }

    /* Priority order per unit so defensive / multi-target triggers evaluate first. */
    std::array<u8, 3> order = { 0U, 1U, 2U };
    u8 order_count = slots.count;
    switch (uid) {
    case 0U:  /* Fighter: WhirlwindCleave before ShieldCharge */
    case 1U:  /* Mage: ArcaneBlink before FrostNova */
    case 2U:  /* Cleric: SanctuaryWard before RadiantSmite */
        order = { 1U, 0U, 2U };
        break;
    case 3U:  /* Thief: VenomBlade (melee) -> SmokeStepBackstab (gap closer) */
        order = { 2U, 1U, 0U };
        break;
    default:
        break;
    }

    for (u8 k = 0U; k < order_count && k < 3U; k++) {
        const u8 slot = order[k];
        if (slot < slots.count && try_trigger_slot(e, ent_idx, slot)) {
            return true;
        }
    }
    return false;
}

/* Resolves the mechanical & VFX payload of an active ability at impact_frame. */
void AbilitySystem::resolve_ability_impact(DisplayEntity *e, u8 ent_idx, const AbilityDef *def)
{
    BattleScene &battle = engine_.battle_mut();
    BattleSim &sim = engine_.battle_sim();
    const AbilityId id = def->id;
    const bool rooted = (e->buff_flags & to_raw(BuffFlag::Rooted)) != 0U;

    std::array<u8, 8> targets{};
    std::array<i16, 3> vfx_x{};
    std::array<i16, 3> vfx_y{};
    u8 vfx_cnt = 0U;

    DisplayEntity *tgt = nullptr;
    u8 tgt_idx = e->target_idx;
    if (tgt_idx < battle.entity_count && is_valid_combatant(&battle.entities[tgt_idx]) &&
        battle.entities[tgt_idx].side != e->side) {
        tgt = &battle.entities[tgt_idx];
    }

    switch (id) {
    case AbilityId::ShieldCharge: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 0, 26, 10, true, 0U, false, false, false, 28);
        if (tgt != nullptr) {
            const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 135, 100);
            bool killed = false;
            if (resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg, false, -10, true, true, &killed)) {
                if (!killed) {
                    apply_ability_knockback(sim, e, tgt, tgt_idx, 14);
                    apply_ability_stun(sim, tgt, 6U);
                }
            }
            vfx_x[0] = tgt->screen_x;
            vfx_y[0] = tgt->screen_y;
            set_ability_vfx(e, AbilityVfxKind::ShieldBashArc, 5U, 1U, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x03U, e->x);
        }
        break;
    }

    case AbilityId::WhirlwindCleave: {
        const u8 cnt = collect_enemies_sorted(battle, e, 24, 12, true, 3U, targets);
        for (u8 k = 0U; k < cnt; k++) {
            const u8 idx = targets[k];
            DisplayEntity *t = &battle.entities[idx];
            const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 125, 100);
            (void)resolve_physical_strike(engine_, e, t, idx, dmg, false, -10, false, true);
            vfx_x[vfx_cnt] = t->screen_x;
            vfx_y[vfx_cnt] = t->screen_y;
            vfx_cnt++;
        }
        if (vfx_cnt > 0U) {
            set_ability_vfx(e, AbilityVfxKind::WhirlwindArc, 5U, vfx_cnt, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x03U, e->x);
        }
        break;
    }

    case AbilityId::FrostNova: {
        const u8 cnt = collect_enemies_sorted(battle, e, 32, 14, false, 8U, targets);
        for (u8 k = 0U; k < cnt; k++) {
            const u8 idx = targets[k];
            DisplayEntity *t = &battle.entities[idx];
            i16 dmg = static_cast<i16>(engine_.kingdom().roll_dice(2, 4) +
                                       static_cast<i16>(e->unit->level / 2U));
            if (engine_.spells().save_vs_spell_half(t) != 0U) {
                dmg >>= 1;
            }
            if (dmg < 1) {
                dmg = 1;
            }
            const u8 killed = sim.apply_damage(e, t, dmg, false);
            if (!is_reviving(t)) {
                t->hit_flash = 3U;
                if (killed == 0U && t->state != 2U) {
                    t->buff_flags |= to_raw(BuffFlag::Chilled);
                    t->chill_timer = 18U;
                }
            }
            if (vfx_cnt < 3U) {
                vfx_x[vfx_cnt] = t->screen_x;
                vfx_y[vfx_cnt] = t->screen_y;
                vfx_cnt++;
            }
        }
        if (vfx_cnt == 0U) {
            vfx_x[0] = e->screen_x;
            vfx_y[0] = e->screen_y;
            vfx_cnt = 1U;
        }
        set_ability_vfx(e, AbilityVfxKind::FrostNova, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
        engine_.events().on_sfx(0x3BU, e->x);
        break;
    }

    case AbilityId::ArcaneBlink:
        execute_escape_blink(engine_, battle, sim, e, ent_idx, tgt, tgt_idx,
                             24, 44, AbilityVfxKind::ChainFork, 5U);
        break;

    case AbilityId::RadiantSmite: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 0, 64, 14, false, UDEF1_UNDEAD,
                                        false, false, false, 72);
        if (tgt != nullptr) {
            i16 dmg = static_cast<i16>(engine_.kingdom().roll_dice(2, 6) +
                                       static_cast<i16>(e->unit->level / 2U));
            if ((tgt->unit_def->flags1 & UDEF1_UNDEAD) != 0U) {
                dmg = static_cast<i16>(dmg * 2);
            }
            if (engine_.spells().save_vs_spell_half(tgt) != 0U) {
                dmg >>= 1;
            }
            if (dmg < 1) {
                dmg = 1;
            }
            (void)sim.apply_damage(e, tgt, dmg, false);
            if (!is_reviving(tgt)) {
                tgt->hit_flash = 3U;
            }
            vfx_x[0] = tgt->screen_x;
            vfx_y[0] = tgt->screen_y;
            set_ability_vfx(e, AbilityVfxKind::RadiantSmite, 6U, 1U, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x3BU, e->x);
        }
        break;
    }

    case AbilityId::SanctuaryWard: {
        e->buff_flags |= to_raw(BuffFlag::Sanctuary);
        e->sanctuary_timer = 20U;
        e->heal_glow = 4U;

        struct AllyCand {
            u8  idx;
            i16 dist;
        };
        std::array<AllyCand, BattleScene::kMaxEntities> allies{};
        u8 ally_cnt = 0U;
        for (u8 i = 0U; i < battle.entity_count; i++) {
            const DisplayEntity *a = &battle.entities[i];
            if (i == ent_idx || !is_valid_combatant(a) || a->side != e->side || a->y > 0x14) {
                continue;
            }
            const i16 dx = abs_dx(e, a);
            const i16 dy = abs_dy(e, a);
            if (dx <= 48 && dy <= 14) {
                allies[ally_cnt++] = { i, static_cast<i16>(dx + dy) };
            }
        }
        std::sort(allies.begin(), allies.begin() + ally_cnt,
                  [](const AllyCand &a, const AllyCand &b) { return a.dist < b.dist; });
        const u8 give_cnt = (ally_cnt < 3U) ? ally_cnt : 3U;
        for (u8 k = 0U; k < give_cnt; k++) {
            DisplayEntity *ally = &battle.entities[allies[k].idx];
            ally->buff_flags |= to_raw(BuffFlag::Sanctuary);
            ally->sanctuary_timer = 20U;
            ally->heal_glow = 4U;
            vfx_x[vfx_cnt] = ally->screen_x;
            vfx_y[vfx_cnt] = ally->screen_y;
            vfx_cnt++;
        }
        if (vfx_cnt == 0U) {
            vfx_x[0] = e->screen_x;
            vfx_y[0] = e->screen_y;
            vfx_cnt = 1U;
        }
        set_ability_vfx(e, AbilityVfxKind::SanctuaryDome, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
        engine_.events().on_sfx(0x3BU, e->x);
        break;
    }

    case AbilityId::SmokeStepBackstab:
        execute_backstab_blink(engine_, battle, sim, e, ent_idx, tgt, tgt_idx,
                               56, true, 10, 180, 0U);
        break;

    case AbilityId::VenomBlade: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 0, 18, 10, true, 0U,
                                        false, false, true, 22);
        if (tgt != nullptr) {
            const i16 dmg = roll_base_physical_dmg(engine_, e);
            bool killed = false;
            if (resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg, false, -10, true, true, &killed)) {
                if (!killed && is_poison_susceptible(tgt)) {
                    tgt->buff_flags |= to_raw(BuffFlag::Poisoned);
                    tgt->poison_ticks   = 3U;
                    tgt->poison_subtick = 6U;
                }
            }
            engine_.events().on_sfx(0x03U, e->x);
        }
        break;
    }

    case AbilityId::SplitVolley: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 24, 120, 14, false, 0U,
                                        false, false, false, 128);
        if (tgt != nullptr) {
            const u8 sec_idx = find_secondary_enemy_near(battle, e, tgt, tgt_idx, 36, 14);

            const i16 d1 = scale_pct(roll_base_physical_dmg(engine_, e), 75, 100);
            (void)resolve_physical_strike(engine_, e, tgt, tgt_idx, d1, true, -10, true, false);
            vfx_x[0] = tgt->screen_x;
            vfx_y[0] = tgt->screen_y;

            if (sec_idx != 0xFFU) {
                DisplayEntity *t2 = &battle.entities[sec_idx];
                const i16 d2 = scale_pct(roll_base_physical_dmg(engine_, e), 75, 100);
                (void)resolve_physical_strike(engine_, e, t2, sec_idx, d2, true, -10, true, false);
                vfx_x[1] = t2->screen_x;
                vfx_y[1] = t2->screen_y;
            } else {
                if (is_valid_combatant(tgt)) {
                    const i16 d2 = scale_pct(roll_base_physical_dmg(engine_, e), 75, 100);
                    (void)resolve_physical_strike(engine_, e, tgt, tgt_idx, d2, true, -10, true, false);
                }
                vfx_x[1] = tgt->screen_x;
                vfx_y[1] = static_cast<i16>(tgt->screen_y - 3);
            }
            set_ability_vfx(e, AbilityVfxKind::MultiArrows, 5U, 2U, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x02U, e->x);
        }
        break;
    }

    case AbilityId::PinningShot: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 16, 110, 14, false, 0U,
                                        false, true, false, 120);
        if (tgt != nullptr) {
            const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 125, 100);
            bool killed = false;
            if (resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg, true, -10, true, false, &killed)) {
                if (!killed) {
                    tgt->buff_flags |= to_raw(BuffFlag::Rooted);
                    tgt->root_timer = 14U;
                    tgt->dx = 0;
                    tgt->dy = 0;
                }
            }
            vfx_x[0] = tgt->screen_x;
            vfx_y[0] = tgt->screen_y;
            set_ability_vfx(e, AbilityVfxKind::MultiArrows, 5U, 1U, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x02U, e->x);
        }
        break;
    }

    case AbilityId::AcrobaticVault: {
        if (!rooted) {
            i16 threat_x = static_cast<i16>(e->x + ((e->facing == 0U) ? 10 : -10));
            if (tgt != nullptr) {
                threat_x = tgt->x;
            } else if (find_best_enemy(battle, e, 0, 28, 12, false, 0U, false, false, false, &tgt_idx)) {
                tgt = &battle.entities[tgt_idx];
                threat_x = tgt->x;
            }
            (void)try_retreat_blink(sim, e, ent_idx, threat_x, 34);
            if (tgt != nullptr) {
                e->facing = (tgt->x < e->x) ? 1U : 0U;
                const i16 dmg = roll_base_physical_dmg(engine_, e);
                (void)resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg, true, -10, true, false);
                vfx_x[0] = tgt->screen_x;
                vfx_y[0] = tgt->screen_y;
                set_ability_vfx(e, AbilityVfxKind::MultiArrows, 5U, 1U, vfx_x.data(), vfx_y.data());
            }
            engine_.events().on_sfx(0x02U, e->x);
        }
        break;
    }

    case AbilityId::StarfallBarrage: {
        const u8 cnt = collect_enemies_sorted(battle, e, 120, 14, false, 3U, targets);
        if (cnt > 0U) {
            for (u8 shot = 0U; shot < 3U; shot++) {
                const u8 idx = targets[(shot < cnt) ? shot : 0U];
                DisplayEntity *t = &battle.entities[idx];
                if (is_valid_combatant(t)) {
                    const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 65, 100);
                    /* Counts as +2 magical missile */
                    (void)resolve_physical_strike(engine_, e, t, idx, dmg, true, 2, false, false);
                }
                vfx_x[shot] = t->screen_x;
                vfx_y[shot] = t->screen_y;
            }
            set_ability_vfx(e, AbilityVfxKind::StarfallArrows, 6U, 3U, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x02U, e->x);
        }
        break;
    }

    case AbilityId::ShieldWallBrace: {
        e->buff_flags |= to_raw(BuffFlag::Braced);
        e->brace_timer = 18U;
        vfx_x[0] = e->screen_x;
        vfx_y[0] = e->screen_y;
        set_ability_vfx(e, AbilityVfxKind::ShieldBashArc, 5U, 1U, vfx_x.data(), vfx_y.data());
        engine_.events().on_sfx(0x14U, e->x);
        break;
    }

    case AbilityId::HammerShockwave: {
        const u8 cnt = collect_enemies_sorted(battle, e, 34, 12, true, 6U, targets);
        for (u8 k = 0U; k < cnt && vfx_cnt < 3U; k++) {
            const u8 idx = targets[k];
            DisplayEntity *t = &battle.entities[idx];
            const bool ahead = (e->facing == 0U) ? (t->x >= e->x - 6) : (t->x <= e->x + 6);
            if (!ahead && cnt > 3U) {
                continue;
            }
            const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 140, 100);
            bool killed = false;
            if (resolve_physical_strike(engine_, e, t, idx, dmg, false, -10, false, true, &killed)) {
                if (!killed) {
                    apply_ability_stun(sim, t, 8U);
                }
            }
            vfx_x[vfx_cnt] = t->screen_x;
            vfx_y[vfx_cnt] = t->screen_y;
            vfx_cnt++;
        }
        if (vfx_cnt == 0U) {
            vfx_x[0] = static_cast<i16>(e->screen_x + ((e->facing == 0U) ? 24 : -24));
            vfx_y[0] = e->screen_y;
            vfx_cnt = 1U;
        }
        set_ability_vfx(e, AbilityVfxKind::Shockwave, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
        engine_.events().on_sfx(0x03U, e->x);
        break;
    }

    case AbilityId::DazzlingStone: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 20, 100, 14, false, 0U,
                                        true, false, false, 108);
        if (tgt != nullptr) {
            const i16 dmg1 = scale_pct(roll_base_physical_dmg(engine_, e), 120, 100);
            bool k1 = false;
            if (resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg1, true, -10, true, false, &k1)) {
                if (!k1) {
                    apply_ability_stun(sim, tgt, 7U);
                }
            }
            vfx_x[0] = tgt->screen_x;
            vfx_y[0] = tgt->screen_y;
            vfx_cnt = 1U;

            if (e->unit->level >= 10U) {
                const u8 sec_idx = find_secondary_enemy_near(battle, e, tgt, tgt_idx, 44, 14);
                if (sec_idx != 0xFFU) {
                    DisplayEntity *t2 = &battle.entities[sec_idx];
                    const i16 dmg2 = scale_pct(roll_base_physical_dmg(engine_, e), 80, 100);
                    (void)resolve_physical_strike(engine_, e, t2, sec_idx, dmg2, true, -10, true, false);
                    vfx_x[1] = t2->screen_x;
                    vfx_y[1] = t2->screen_y;
                    vfx_cnt = 2U;
                }
            }
            set_ability_vfx(e, AbilityVfxKind::RicochetArc, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x02U, e->x);
        }
        break;
    }

    case AbilityId::ScamperLeap: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 0, 26, 10, true, 0U,
                                        false, false, false, 26);
        if (tgt != nullptr) {
            i16 dmg = roll_base_physical_dmg(engine_, e);
            bool pack_bonus = false;
            for (u8 i = 0U; i < battle.entity_count; i++) {
                if (i == ent_idx) {
                    continue;
                }
                const DisplayEntity *ally = &battle.entities[i];
                if (is_valid_combatant(ally) && ally->side == e->side &&
                    ally->unit_def->unit_id == 22U &&
                    abs_dx(e, ally) <= 32 && abs_dy(e, ally) <= 14) {
                    pack_bonus = true;
                    break;
                }
            }
            if (pack_bonus) {
                dmg = scale_pct(dmg, 125, 100);
            }
            (void)resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg, false, -10, true, true);
            engine_.events().on_sfx(0x03U, e->x);
        }
        break;
    }

    case AbilityId::BerserkRush: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 0, 26, 10, true, 0U,
                                        false, false, false, 28);
        if (tgt != nullptr) {
            const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 150, 100);
            (void)resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg, false, -10, true, true);
            vfx_x[0] = tgt->screen_x;
            vfx_y[0] = tgt->screen_y;
            set_ability_vfx(e, AbilityVfxKind::RageTrail, 5U, 1U, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x03U, e->x);
        }
        break;
    }

    case AbilityId::BullCharge: {
        tgt = resolve_or_refresh_target(battle, e, tgt_idx, 0, 28, 10, true, 0U,
                                        false, false, false, 32);
        if (tgt != nullptr) {
            const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 160, 100);
            bool killed = false;
            if (resolve_physical_strike(engine_, e, tgt, tgt_idx, dmg, false, -10, true, true, &killed)) {
                if (!killed) {
                    apply_ability_knockback(sim, e, tgt, tgt_idx, 18);
                    apply_ability_stun(sim, tgt, 8U);
                }
            }
            vfx_x[0] = tgt->screen_x;
            vfx_y[0] = tgt->screen_y;
            set_ability_vfx(e, AbilityVfxKind::Shockwave, 6U, 1U, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x03U, e->x);
        }
        break;
    }

    case AbilityId::BoulderSlam: {
        const u8 cnt = collect_enemies_sorted(battle, e, 30, 12, true, 3U, targets);
        for (u8 k = 0U; k < cnt; k++) {
            const u8 idx = targets[k];
            DisplayEntity *t = &battle.entities[idx];
            const i16 dmg = scale_pct(roll_base_physical_dmg(engine_, e), 135, 100);
            bool killed = false;
            if (resolve_physical_strike(engine_, e, t, idx, dmg, false, -10, false, true, &killed)) {
                if (!killed) {
                    apply_ability_stun(sim, t, 5U);
                }
            }
            vfx_x[vfx_cnt] = t->screen_x;
            vfx_y[vfx_cnt] = t->screen_y;
            vfx_cnt++;
        }
        if (vfx_cnt > 0U) {
            set_ability_vfx(e, AbilityVfxKind::Shockwave, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x03U, e->x);
        }
        break;
    }

    case AbilityId::BatSwarmBlink:
        execute_backstab_blink(engine_, battle, sim, e, ent_idx, tgt, tgt_idx,
                               90, false, 12, 130, 3U);
        break;

    case AbilityId::WingGust: {
        const u8 cnt = collect_enemies_sorted(battle, e, 60, 16, true, 8U, targets);
        for (i16 k = static_cast<i16>(cnt) - 1; k >= 0; k--) {
            const u8 idx = targets[static_cast<size_t>(k)];
            DisplayEntity *t = &battle.entities[idx];
            const i16 dmg = static_cast<i16>(engine_.kingdom().roll_dice(1, 6));
            const u8 killed = sim.apply_damage(e, t, dmg, false);
            if (!is_reviving(t)) {
                t->hit_flash = 3U;
                if (killed == 0U) {
                    apply_ability_knockback(sim, e, t, idx, 18);
                }
            }
            if (vfx_cnt < 3U) {
                vfx_x[vfx_cnt] = t->screen_x;
                vfx_y[vfx_cnt] = t->screen_y;
                vfx_cnt++;
            }
        }
        if (vfx_cnt > 0U) {
            set_ability_vfx(e, AbilityVfxKind::WingGust, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x13U, e->x);
        }
        break;
    }

    case AbilityId::SwoopInferno: {
        const i16 cone_dx = (tgt != nullptr) ? 34 : 80;
        const u8 cnt = collect_enemies_sorted(battle, e, cone_dx, 16, true, 3U, targets, tgt);
        for (u8 k = 0U; k < cnt; k++) {
            const u8 idx = targets[k];
            DisplayEntity *t = &battle.entities[idx];
            if ((t->unit_def->flags3 & UDEF3_FIRE_IMMUNE) == 0U) {
                i16 dmg = static_cast<i16>(engine_.kingdom().roll_dice(2, 8));
                if (engine_.spells().save_vs_breath(t) != 0U) {
                    dmg >>= 1;
                }
                if ((t->unit_def->flags2 & UDEF2_FIRE_BREATH) != 0U) {
                    dmg >>= 1;
                }
                if (dmg < 1) {
                    dmg = 1;
                }
                (void)sim.apply_damage(e, t, dmg, false);
                if (!is_reviving(t)) {
                    t->hit_flash = 3U;
                }
            }
            if (vfx_cnt < 3U) {
                vfx_x[vfx_cnt] = t->screen_x;
                vfx_y[vfx_cnt] = t->screen_y;
                vfx_cnt++;
            }
        }
        if (vfx_cnt > 0U) {
            set_ability_vfx(e, AbilityVfxKind::FireCone, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
            engine_.events().on_sfx(0x4CU, e->x);
        }
        break;
    }

    case AbilityId::DarkRiftTeleport:
        execute_escape_blink(engine_, battle, sim, e, ent_idx, tgt, tgt_idx,
                             32, 56, AbilityVfxKind::DarkRift, 6U);
        break;

    case AbilityId::VoidNova: {
        const u8 cnt = collect_enemies_sorted(battle, e, 44, 16, false, 8U, targets);
        for (i16 k = static_cast<i16>(cnt) - 1; k >= 0; k--) {
            const u8 idx = targets[static_cast<size_t>(k)];
            DisplayEntity *t = &battle.entities[idx];
            i16 dmg = static_cast<i16>(engine_.kingdom().roll_dice(3, 6));
            if (engine_.spells().save_vs_spell_half(t) != 0U) {
                dmg >>= 1;
            }
            if (dmg < 1) {
                dmg = 1;
            }
            const u8 killed = sim.apply_damage(e, t, dmg, false);
            if (!is_reviving(t)) {
                t->hit_flash = 3U;
                if (killed == 0U) {
                    apply_ability_knockback(sim, e, t, idx, 16);
                }
            }
            if (vfx_cnt < 3U) {
                vfx_x[vfx_cnt] = t->screen_x;
                vfx_y[vfx_cnt] = t->screen_y;
                vfx_cnt++;
            }
        }
        if (vfx_cnt == 0U) {
            vfx_x[0] = e->screen_x;
            vfx_y[0] = e->screen_y;
            vfx_cnt = 1U;
        }
        set_ability_vfx(e, AbilityVfxKind::VoidNova, 6U, vfx_cnt, vfx_x.data(), vfx_y.data());
        engine_.events().on_sfx(0x1BU, e->x);
        break;
    }

    default:
        break;
    }
}

/* Advances active ability frame/subtick, steps dashes, triggers impact, and clears after frame 3. */
void AbilitySystem::step_active_ability(u8 ent_idx)
{
    if (engine_.config().enhanced_combat == 0U) {
        return;
    }
    BattleScene &battle = engine_.battle_mut();
    if (ent_idx >= battle.entity_count) {
        return;
    }
    DisplayEntity *e = &battle.entities[ent_idx];
    if (e->ability_id == 0U) {
        return;
    }

    const AbilityId id = static_cast<AbilityId>(e->ability_id);
    const AbilityDef *def = ability_def(id);
    if (def == nullptr) {
        clear_active_ability(e);
        return;
    }

    if (e->state == 2U || e->flee_state != 0U ||
        (e->status_flags & to_raw(EntStatus::Incapacitated)) != 0U) {
        clear_active_ability(e);
        if (id == AbilityId::BoneReassemble) {
            e->buff_flags &= static_cast<u8>(~to_raw(BuffFlag::Reviving));
        }
        return;
    }

    /* Step dash movement prior to and on impact frame */
    if ((def->flags & ABILITY_FLAG_DASH) != 0U &&
        (e->buff_flags & to_raw(BuffFlag::Rooted)) == 0U &&
        e->ability_frame <= def->impact_frame &&
        !(e->ability_frame == def->impact_frame && e->ability_subtick > 0U)) {
        i16 dash_step = 6;
        if (id == AbilityId::ScamperLeap) {
            dash_step = 8;
        } else if (id == AbilityId::BullCharge) {
            dash_step = 7;
        }

        i16 target_x = static_cast<i16>(e->x + ((e->facing == 0U) ? dash_step : -dash_step));
        if (e->target_idx < battle.entity_count &&
            is_valid_combatant(&battle.entities[e->target_idx])) {
            const DisplayEntity *tgt = &battle.entities[e->target_idx];
            const i16 dir = (tgt->x >= e->x) ? 1 : -1;
            e->facing = (dir < 0) ? 1U : 0U;
            const i16 desired = static_cast<i16>(e->x + dir * dash_step);
            if (dir > 0) {
                target_x = (desired > tgt->x) ? tgt->x : desired;
            } else {
                target_x = (desired < tgt->x) ? tgt->x : desired;
            }
        }
        (void)engine_.battle_sim().move_entity_clamped(e, ent_idx, target_x, false);
        if (id == AbilityId::BerserkRush) {
            const i16 vx = e->screen_x;
            const i16 vy = e->screen_y;
            set_ability_vfx(e, AbilityVfxKind::RageTrail, 3U, 1U, &vx, &vy);
        }
    }

    if (e->ability_frame == def->impact_frame && e->ability_subtick == 0U) {
        resolve_ability_impact(e, ent_idx, def);
    }

    if (e->ability_subtick == 0U) {
        e->ability_subtick = 1U;
    } else {
        e->ability_subtick = 0U;
        e->ability_frame++;
        if (e->ability_frame >= def->duration_frames) {
            clear_active_ability(e);
            if (id == AbilityId::BoneReassemble) {
                e->buff_flags &= static_cast<u8>(~to_raw(BuffFlag::Reviving));
            }
        }
    }
}

/* Thief NimbleEvade (12 px) / Halfling TumbleDodge (14 px) vs single-target physical hits. */
bool AbilitySystem::try_evade_hit(DisplayEntity *def, u8 def_idx, bool is_aoe)
{
    if (engine_.config().enhanced_combat == 0U || is_aoe ||
        !is_valid_combatant(def) || def->ability_id != 0U) {
        return false;
    }
    if ((def->status_flags & (to_raw(EntStatus::Incapacitated) | to_raw(EntStatus::Immobilized))) != 0U ||
        (def->buff_flags & to_raw(BuffFlag::Rooted)) != 0U ||
        def->is_flying != 0U) {
        return false;
    }

    AbilityId id = AbilityId::None;
    i16 step_px = 0;
    if (def->unit->unit_type == 3U) {
        id = AbilityId::NimbleEvade;
        step_px = 12;
    } else if (def->unit->unit_type == 11U) {
        id = AbilityId::TumbleDodge;
        step_px = 14;
    } else {
        return false;
    }

    const u8 slot = find_unit_slot(def->unit->unit_type, id);
    const AbilityDef *ab = ability_def(id);
    if (slot >= 3U || ab == nullptr || def->ability_cd[slot] != 0U ||
        !unit_has_ability_unlocked(def->unit, id)) {
        return false;
    }

    if (engine_.rand_range(100) >= 25U) {
        return false;
    }

    const i16 old_sx = def->screen_x;
    const i16 old_sy = def->screen_y;
    const i16 back_dir = (def->facing == 0U) ? -1 : 1;
    if (!engine_.battle_sim().move_entity_clamped(def, def_idx,
                                                   static_cast<i16>(def->x + back_dir * step_px), false)) {
        (void)engine_.battle_sim().move_entity_clamped(def, def_idx,
                                                       static_cast<i16>(def->x - back_dir * step_px), false);
    }

    def->ability_id      = static_cast<u8>(id);
    def->ability_frame   = 0U;
    def->ability_subtick = 0U;
    def->ability_cd[slot] = ab->cooldown_ticks;
    set_ability_vfx(def, AbilityVfxKind::SmokePuff, 4U, 1U, &old_sx, &old_sy);
    engine_.events().on_sfx(0x1BU, def->x);
    return true;
}

/* Mage T3 (level >= 10) passive Chain Lightning fork onto 1 nearby foe within 42 px for 60% dmg. */
void AbilitySystem::on_lightning_bolt_hit(DisplayEntity *caster, DisplayEntity *primary, i16 primary_dmg)
{
    if (engine_.config().enhanced_combat == 0U ||
        caster == nullptr || caster->unit == nullptr || primary == nullptr) {
        return;
    }
    if (caster->unit->unit_type != 1U || caster->unit->level < 10U) {
        return;
    }

    BattleScene &battle = engine_.battle_mut();
    const u8 sec_idx = find_secondary_enemy_near(battle, caster, primary, 0xFFU, 42, 14);

    if (sec_idx == 0xFFU) {
        return;
    }

    DisplayEntity *sec = &battle.entities[sec_idx];
    if ((sec->unit_def->flags3 & UDEF3_LIGHTNING_BREATH) != 0U) {
        return;
    }

    i16 base = primary_dmg;
    if (base <= 0) {
        base = static_cast<i16>(engine_.kingdom().roll_dice(static_cast<i16>(caster->unit->level), 6));
    }
    i16 dmg = scale_pct(base, 60, 100);
    if (engine_.spells().save_vs_spell_half(sec) != 0U) {
        dmg >>= 1;
    }
    if (engine_.spells().saving_throw(sec, 3) != 0U) {
        dmg >>= 1;
    }
    if (dmg < 1) {
        dmg = 1;
    }

    (void)engine_.battle_sim().apply_damage(caster, sec, dmg, false);
    if (!is_reviving(sec)) {
        sec->hit_flash   = 3U;
        sec->fx_id       = 11U;
        sec->fx_frame    = 0U;
        sec->fx_spell_id = 1U;
    }

    const i16 vx = sec->screen_x;
    const i16 vy = sec->screen_y;
    set_ability_vfx(primary, AbilityVfxKind::ChainFork, 6U, 1U, &vx, &vy);
}

/* Decrements cooldowns, VFX timer, independent buff/debuff timers, and Poisoned DoT. */
void AbilitySystem::tick_entity_timers(u8 ent_idx)
{
    if (engine_.config().enhanced_combat == 0U) {
        return;
    }
    BattleScene &battle = engine_.battle_mut();
    if (ent_idx >= battle.entity_count) {
        return;
    }
    DisplayEntity *e = &battle.entities[ent_idx];

    for (u8 s = 0U; s < 3U; s++) {
        if (e->ability_cd[s] > 0U) {
            e->ability_cd[s]--;
        }
    }

    if (e->ability_vfx_timer > 0U) {
        e->ability_vfx_timer--;
        if (e->ability_vfx_timer == 0U) {
            e->ability_vfx       = 0U;
            e->ability_vfx_count = 0U;
        }
    } else {
        e->ability_vfx       = 0U;
        e->ability_vfx_count = 0U;
    }

    auto tick_flag_timer = [&](u8 &timer, BuffFlag flag) {
        if (timer > 0U) {
            timer--;
            if (timer == 0U) {
                e->buff_flags &= static_cast<u8>(~to_raw(flag));
            }
        } else {
            e->buff_flags &= static_cast<u8>(~to_raw(flag));
        }
    };

    tick_flag_timer(e->brace_timer, BuffFlag::Braced);
    tick_flag_timer(e->sanctuary_timer, BuffFlag::Sanctuary);
    tick_flag_timer(e->chill_timer, BuffFlag::Chilled);
    tick_flag_timer(e->root_timer, BuffFlag::Rooted);

    if ((e->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U && e->poison_ticks > 0U) {
        if (e->state != 2U && e->flee_state != 2U &&
            !is_reviving(e) && is_poison_susceptible(e)) {
            if (e->poison_subtick > 1U) {
                e->poison_subtick--;
            } else {
                e->poison_subtick = 6U;
                e->poison_ticks--;
                if (e->poison_ticks == 0U) {
                    e->buff_flags &= static_cast<u8>(~to_raw(BuffFlag::Poisoned));
                    e->poison_subtick = 0U;
                }
                (void)engine_.battle_sim().apply_damage(nullptr, e, 2, false);
            }
        } else {
            e->poison_ticks   = 0U;
            e->poison_subtick = 0U;
            e->buff_flags &= static_cast<u8>(~to_raw(BuffFlag::Poisoned));
        }
    } else {
        e->poison_ticks   = 0U;
        e->poison_subtick = 0U;
        e->buff_flags &= static_cast<u8>(~to_raw(BuffFlag::Poisoned));
    }
}

} // namespace stronghold
