/*
 * combat_rules.cpp: BattleSim D&D combat resolution, turn undead, cure spells,
 *                   blast spore AoE, XP awards & leveling.
 */
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "adnd_rules.hpp"
#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

namespace {

constexpr i16 s_lunge_dx[4] = { 54, 39, 29, 16 };

constexpr const char *s_cure_names[4] = {
    "cure light wounds",
    "cure serious wounds",
    "cure critical wounds",
    "cure all"
};

constexpr u16 s_hd_xp_table[22] = {
       5,   10,   20,   35,   75,  175,  275,  450,
     650,  900, 1000, 1100, 1250, 1350, 1500, 1650,
    1850, 2000, 2125, 2250, 2375, 2500
};

bool is_morale_eligible(const DisplayEntity *e) noexcept
{
    return e != nullptr &&
           e->unit != nullptr &&
           e->unit_def != nullptr &&
           e->state != 2U &&
           e->flee_state == 0U &&
           (e->buff_flags & to_raw(BuffFlag::Reviving)) == 0U &&
           (e->status_flags & to_raw(EntStatus::Incapacitated)) == 0U;
}

} // namespace

/* Return "" for singular (count == 1), "s" for plural. */
const char *BattleSim::plural_s(i16 count) noexcept
{
    return (count == 1) ? "" : "s";
}

/* Duplicate plural suffix helper. */
const char *BattleSim::plural_s_alt(i16 count) noexcept
{
    return (count == 1) ? "" : "s";
}

/* Return "is" for singular (count == 1) or "are" for plural. */
const char *BattleSim::is_or_are(i16 count) noexcept
{
    return (count == 1) ? "is" : "are";
}

/* Return singular or plural class name string for party slot (0..4). */
const char *BattleSim::party_class_name(u8 party, i16 singular) const
{
    const WorldState &world = engine_.world();
    if (world.party_exists[party] == -1) {
        return "";
    }
    const u8 cls = static_cast<u8>(world.regions[static_cast<u8>(world.party_exists[party])]->char_class);
    return singular ? kClassSingular[cls] : kClassPlural[cls];
}

/* Check a unit's XP against kXpTables and apply level-up + rolled HP gain. */
void BattleSim::level_up_unit(Unit *unit)
{
    u8 cls = static_cast<u8>(kUnitDefs[unit->unit_type].char_class);
    if (cls == 0xFFU) {
        cls = 0U;
    }

    const u32 next_xp = kXpTables[cls][unit->level];
    if (next_xp == 0UL) {
        unit->xp = kXpTables[cls][unit->level - 1] + 1UL;
    } else if (unit->xp >= next_xp) {
        unit->xp = next_xp + 1UL;
        unit->level++;
        const u8 hp_gain = engine_.units().roll_level_hp(unit);
        const u16 new_cur = static_cast<u16>(unit->cur_hp) + static_cast<u16>(hp_gain);
        const u16 new_max = static_cast<u16>(unit->max_hp) + static_cast<u16>(hp_gain);
        if (engine_.config().enhanced_combat != 0U) {
            unit->cur_hp = static_cast<u8>(std::min<u16>(255U, new_cur));
            unit->max_hp = static_cast<u8>(std::min<u16>(255U, new_max));
            BattleScene &battle = engine_.battle_mut();
            const u8 count = std::min<u8>(battle.entity_count, static_cast<u8>(BattleScene::kMaxEntities));
            for (u8 i = 0U; i < count; i++) {
                DisplayEntity *e = &battle.entities[i];
                if (e->unit == unit && e->state != 2U) {
                    const u16 ent_cur = static_cast<u16>(e->cur_hp) + static_cast<u16>(hp_gain);
                    const u16 ent_max = static_cast<u16>(e->max_hp) + static_cast<u16>(hp_gain);
                    e->cur_hp = static_cast<u8>(std::min<u16>(255U, ent_cur));
                    e->max_hp = static_cast<u8>(std::min<u16>(255U, ent_max));
                    e->heal_glow = 4U;
                }
            }
        } else {
            unit->cur_hp = static_cast<u8>(new_cur);
            unit->max_hp = static_cast<u8>(new_max);
        }
    }
}

/* Award XP to killer for defeating count members of victim's unit. */
void BattleSim::award_kill_xp(const Unit *victim, u8 count, Unit *killer)
{
    if (count == 0U) {
        return;
    }
    if (kUnitDefs[killer->unit_type].char_class != -1) {
        u32 xp = get_monster_xp(victim) * static_cast<u32>(count);
        xp = engine_.units().apply_prime_req_xp(killer, xp);
        killer->xp += xp;
        level_up_unit(killer);
    }
}

/* Decrement the unit member count for display entity ent and flag combat dirty. */
void BattleSim::dec_unit_count(DisplayEntity *ent)
{
    Unit *u = ent->unit;

    if (engine_.config().debug_flag != 0U) {
        std::printf("kill 4\r");
    }
    if (u->count != 0U) {
        u->count--;
    }
    engine_.battle_mut().combat_dirty = 1U;
}

/* Evaluate BECMI morale checks on first side loss and half-strength / critical HP. */
void BattleSim::check_morale_on_loss(u8 victim_side, DisplayEntity *victim,
                                     bool trigger_first_loss, bool exclude_victim)
{
    if (engine_.config().enhanced_combat == 0U || victim_side >= 2U) {
        return;
    }
    BattleScene &battle = engine_.battle_mut();
    const u8 count = std::min<u8>(battle.entity_count, static_cast<u8>(BattleScene::kMaxEntities));

    if (trigger_first_loss && battle.morale_first_loss[victim_side] == 0U) {
        battle.morale_first_loss[victim_side] = 1U;
        for (u8 i = 0U; i < count; i++) {
            DisplayEntity *e = &battle.entities[i];
            if (e->side != victim_side || (exclude_victim && e == victim)) {
                continue;
            }
            if (!is_morale_eligible(e) || (e->morale_flags & 0x01U) != 0U) {
                continue;
            }
            e->morale_flags |= 0x01U;
            const u8 score = adnd::morale_score(engine_, e);
            if (score >= 12U) {
                continue;
            }
            if (e->start_count == 1U &&
                static_cast<u16>(e->cur_hp) * 4U >= static_cast<u16>(e->max_hp) * 3U &&
                score >= 9U) {
                continue;
            }
            const u8 roll = engine_.kingdom().roll_dice(2, 6);
            if (roll > score) {
                e->flee_state       = 1U;
                e->combat_cue       = static_cast<u8>(adnd::CombatCue::MoraleBreak);
                e->combat_cue_timer = 4U;
            }
        }
    }

    if (exclude_victim || !is_morale_eligible(victim) ||
        (victim->morale_flags & 0x02U) != 0U || victim->start_count == 0U) {
        return;
    }
    bool half_or_crit = false;
    if (victim->start_count >= 2U) {
        half_or_crit = (victim->unit->count > 0U &&
                        victim->unit->count <= static_cast<u8>(victim->start_count / 2U));
    } else {
        half_or_crit = (victim->max_hp > 0U &&
                        victim->cur_hp <= static_cast<u8>(victim->max_hp / 4U));
    }
    if (!half_or_crit) {
        return;
    }
    victim->morale_flags |= 0x02U;
    const u8 score = adnd::morale_score(engine_, victim);
    if (score >= 12U) {
        return;
    }
    const u8 roll = engine_.kingdom().roll_dice(2, 6);
    if (roll > score) {
        victim->flee_state       = 1U;
        victim->combat_cue       = static_cast<u8>(adnd::CombatCue::MoraleBreak);
        victim->combat_cue_timer = 4U;
    }
}

/* Decrement member count only if entity is not paralyzed/stoned/charmed/turned. */
void BattleSim::dec_if_active(DisplayEntity *ent)
{
    if ((ent->status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
        dec_unit_count(ent);
        if (engine_.config().enhanced_combat != 0U) {
            check_morale_on_loss(ent->side, ent, true, true);
        }
    }
}

/* Increment the unit member count for display entity ent (e.g. uncharming). */
void BattleSim::inc_unit_count(DisplayEntity *ent) noexcept
{
    ent->unit->count++;
}

/* Remove display entity ent_idx from battle.entities[], fixing target indices & grid. */
void BattleSim::remove_entity(i16 ent_idx, i16 flag)
{
    BattleScene &battle = engine_.battle_mut();
    const WorldState &world = engine_.world();
    DisplayEntity *e = &battle.entities[ent_idx];
    Unit *u = e->unit;
    const i16 unit_idx = e->unit_idx;
    u8 still_present = 0U;

    clear_from_grid(static_cast<i16>(ent_idx + 1));

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *other = &battle.entities[i];
        if (i != ent_idx && other->unit_idx == unit_idx) {
            still_present = 1U;
        }
        if (other->target_idx != 0xFFU) {
            if (static_cast<i16>(other->target_idx) > ent_idx) {
                other->target_idx--;
            } else if (static_cast<i16>(other->target_idx) == ent_idx) {
                other->target_idx = 0xFFU;
            }
        }
    }

    if (ent_idx + 1 < static_cast<i16>(battle.entity_count)) {
        std::memmove(&battle.entities[ent_idx], &battle.entities[ent_idx + 1],
                     static_cast<size_t>(static_cast<i16>(battle.entity_count) - ent_idx - 1) * sizeof(DisplayEntity));
    }
    battle.entity_count--;

    if (flag != 0 && still_present == 0U &&
        u->y == world.map_seed_x &&
        static_cast<u16>(world.map_seed_y - 2) <= static_cast<u16>(u->x)) {
        u->dest_x = u->home_x;
        u->dest_y = u->home_y;
        engine_.orders().on_unit_exit_view(u, u->move_dir);
    }
}

/* Process an entity casualty: award XP to killer, transition state to dying/hurt,
 * notify casualty handler, and decrement unit count. */
u8 BattleSim::kill_entity(DisplayEntity *killer, DisplayEntity *victim)
{
    Unit *vu = victim->unit;
    const UnitDef *vd = victim->unit_def;

    if (victim->state == 2U) {
        return 0U;
    }

    if (killer != nullptr) {
        if (killer->unit_def->side == killer->side) {
            award_kill_xp(vu, 1U, killer->unit);
        }
    }

    if (vu->count == 0U || (vu->count % 16U) == 1U ||
        (victim->status_flags & to_raw(EntStatus::Incapacitated)) != 0U ||
        (vd->flags2 & UDEF2_DISEASE) != 0U) {
        victim->cur_hp = 0U;
        victim->action_timer = 10U;
        victim->state = 2U;
        victim->frame_num = 0U;
    } else {
        victim->cur_hp = victim->max_hp;
        victim->action_timer = 6U;
        victim->state = 1U;
        victim->frame_num = 0U;
    }

    victim->ability_id = 0U;
    victim->ability_frame = 0U;
    victim->ability_subtick = 0U;
    reset_anim(victim);
    engine_.ai().on_unit_casualty(engine_.world().units[static_cast<u16>(victim->unit_idx)].region_idx);

    if ((victim->status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
        dec_unit_count(victim);
        if (engine_.config().enhanced_combat != 0U) {
            check_morale_on_loss(victim->side, victim, true, false);
        }
        return 1U;
    }
    return 0U;
}

/* Blast spore / explosive death AoE (6d6 damage, save vs. death/breath for half). */
void BattleSim::blast_spore_aoe(i16 ent_idx)
{
    BattleScene &battle = engine_.battle_mut();
    DisplayEntity *src = &battle.entities[ent_idx];

    if ((src->unit_def->flags2 & UDEF2_DISEASE) == 0U) {
        return;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *dst = &battle.entities[i];
        if (i != ent_idx && std::abs(static_cast<int>(src->x) - static_cast<int>(dst->x)) < 50 &&
            (engine_.config().enhanced_combat == 0U ||
             !AbilitySystem::is_reviving(dst))) {
            i16 dmg = static_cast<i16>(engine_.kingdom().roll_dice(6, 6));
            if (engine_.spells().saving_throw(dst, 1) != 0U) {
                dmg >>= 1;
            }
            apply_damage(src, dst, dmg);
        }
    }
}

/* Position target entity relative to attacker during a lunge/knockback animation. */
void BattleSim::position_lunge(i16 ent_idx)
{
    BattleScene &battle = engine_.battle_mut();
    DisplayEntity *src = &battle.entities[ent_idx];
    DisplayEntity *tgt = &battle.entities[src->target_idx];
    i16 step = static_cast<i16>(src->frame_num);

    if (step > 2) {
        step = 3;
    }

    if (src->facing == 0U) {
        tgt->x = static_cast<i16>(src->x + s_lunge_dx[step]);
    } else {
        tgt->x = static_cast<i16>(src->x - s_lunge_dx[step]);
    }
    if (tgt->x > 210) tgt->x = 210;
    if (tgt->x < 0) tgt->x = 0;

    tgt->y = src->y;
    tgt->dy = 0;
    tgt->dx = 0;
}

/* Return 2d6 target number needed for a cleric to turn undead of rank undead_hd. */
u8 BattleSim::turn_undead_target(u8 undead_hd, u8 cleric_lv) noexcept
{
    const u8 rank = cleric_turn_rank(cleric_lv);

    if (static_cast<i16>(undead_hd) > static_cast<i16>(rank) + 2) return 13U;
    if (static_cast<i16>(undead_hd) == static_cast<i16>(rank) + 2) return 11U;
    if (static_cast<i16>(undead_hd) == static_cast<i16>(rank) + 1) return 9U;
    if (undead_hd == rank) return 7U;
    return 2U;
}

/* Roll total HD of undead affected by a successful Turn Undead attempt. */
u8 BattleSim::turn_undead_roll(u8 undead_hd, u8 cleric_lv)
{
    const u8 rank = cleric_turn_rank(cleric_lv);

    if (static_cast<i16>(rank) + 1 >= static_cast<i16>(undead_hd) + 15) {
        return engine_.kingdom().roll_dice(4, 6);
    }
    if (static_cast<i16>(rank) + 1 >= static_cast<i16>(undead_hd) + 10) {
        return engine_.kingdom().roll_dice(3, 6);
    }
    return engine_.kingdom().roll_dice(2, 6);
}

/* Return 1 if cleric destroys undead outright ("D" result on BECMI Turn table). */
u8 BattleSim::turn_undead_destroys(u8 undead_hd, u8 cleric_lv) noexcept
{
    const u8 rank = cleric_turn_rank(cleric_lv);
    return (static_cast<i16>(rank) + 1 >= static_cast<i16>(undead_hd) + 4) ? 1U : 0U;
}

/* Execute a cleric's Turn Undead action if status bit 0x0002 is set. */
u8 BattleSim::try_turn_undead(DisplayEntity *ent)
{
    BattleScene &battle = engine_.battle_mut();
    char title_buf[80];
    char msg_buf[120];

    if ((ent->status_flags & to_raw(EntStatus::TurnPending)) == 0U) {
        return 0U;
    }

    ent->action_state = 0U;
    ent->status_flags &= static_cast<u16>(~to_raw(EntStatus::TurnPending));
    if (ent->target_idx == 0xFFU) {
        return 0U;
    }

    DisplayEntity *tgt = &battle.entities[ent->target_idx];
    const u8 target_hd = tgt->unit_def->undead_hd;
    if (target_hd == 0U) {
        return 0U;
    }

    const u8 roll = engine_.kingdom().roll_dice(2, 6);
    if (roll < turn_undead_target(target_hd, ent->unit->level)) {
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s fails to turn.",
                            engine_.units().capitalize_temp(format_unit_title(ent, title_buf)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        reset_anim(ent);
        return 1U;
    }

    i16 budget = static_cast<i16>(turn_undead_roll(target_hd, ent->unit->level));
    const u8 destroys = turn_undead_destroys(target_hd, ent->unit->level);
    u8 turned_cnt = 0U;

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count) && budget != 0; i++) {
        DisplayEntity *cand = &battle.entities[i];
        if (cand->unit_def->undead_hd != 0U &&
            cand->side != ent->side &&
            (cand->status_flags & to_raw(EntStatus::Turned)) == 0U &&
            cand->state == 0U &&
            (engine_.config().enhanced_combat == 0U ||
             !AbilitySystem::is_reviving(cand)) &&
            (turned_cnt == 0U || static_cast<i16>(cand->unit->level) <= budget) &&
            cand->unit_def->undead_hd <= target_hd) {

            u8 members = ((cand->status_flags & to_raw(EntStatus::Incapacitated)) == 0U)
                             ? cand->unit->count
                             : 1U;
            while (members != 0U && budget != 0) {
                if (destroys == 0U) {
                    dec_if_active(cand);
                    cand->dx = 0;
                    cand->dy = 0;
                    cand->status_flags |= to_raw(EntStatus::Turned);
                    cand->state = 1U;
                    cand->frame_num = 0U;
                    cand->action_timer = 5U;
                    reset_anim(cand);
                } else if (engine_.config().enhanced_combat != 0U) {
                    apply_damage(ent, cand, static_cast<i16>(cand->cur_hp), true);
                } else {
                    kill_entity(ent, cand);
                }
                turned_cnt++;
                if (budget < static_cast<i16>(cand->unit->level)) {
                    budget = 0;
                } else {
                    budget = static_cast<i16>(budget - static_cast<i16>(cand->unit->level));
                }
                members--;
            }
        }
    }

    if (turned_cnt == 0U) {
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s cannot turn.",
                            engine_.units().capitalize_temp(format_unit_title(ent, title_buf)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
    } else {
        if (destroys != 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s destroys %d undead.",
                                engine_.units().capitalize_temp(format_unit_title(ent, title_buf)),
                                static_cast<int>(turned_cnt));
        } else {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s turns %d undead.",
                                engine_.units().capitalize_temp(format_unit_title(ent, title_buf)),
                                static_cast<int>(turned_cnt));
        }
        engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        engine_.events().on_sfx(0x3BU, ent->x);
    }

    reset_anim(ent);
    return 1U;
}

/* Apply damage from atk to def, checking paralysis, petrification, hit SFX,
 * uncharming on hit, and death. Returns 1 if def died, 0 otherwise. */
u8 BattleSim::apply_damage(DisplayEntity *atk, DisplayEntity *def, i16 dmg, bool is_instant_kill)
{
    char atk_title[80];
    char def_title[80];
    char msg[120];
    u8 killed = 0U;
    const UnitDef *ad = (atk != nullptr) ? atk->unit_def : nullptr;
    const UnitDef *dd = def->unit_def;
    const bool enhanced = (engine_.config().enhanced_combat != 0U);

    if (enhanced && !is_instant_kill &&
        (def->buff_flags & to_raw(BuffFlag::Reviving)) != 0U) {
        return 0U;
    }

    if (enhanced && !is_instant_kill && dmg > 0) {
        if (def->ability_id == static_cast<u8>(AbilityId::BerserkRush)) {
            const i32 boosted = (static_cast<i32>(dmg) * 6 + 2) / 5;
            dmg = static_cast<i16>(boosted > 32767 ? 32767 : boosted);
        }
        if ((def->buff_flags & (to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary))) != 0U) {
            const i16 halved = static_cast<i16>(dmg >> 1);
            dmg = (halved < 1) ? 1 : halved;
        }
    }

    if ((def->status_flags & to_raw(EntStatus::Asleep)) != 0U) {
        dmg = static_cast<i16>(def->cur_hp);
    }

    if (dmg < static_cast<i16>(def->cur_hp)) {
        const bool suppress_flinch = enhanced && !is_instant_kill &&
                                     ((def->buff_flags & to_raw(BuffFlag::Braced)) != 0U ||
                                      def->ability_id != 0U);
        if (!suppress_flinch) {
            def->action_timer = 6U;
            def->state = 1U;
            def->frame_num = 0U;
            reset_anim(def);
        }

        /* Paralysis touch (suppressed during active abilities in enhanced mode; Save vs. Paralysis) */
        if (atk != nullptr && ad != nullptr &&
            (!enhanced || atk->ability_id == 0U) &&
            def->is_flying == 0U && (def->status_flags & to_raw(EntStatus::Paralyzed)) == 0U &&
            (ad->flags1 & UDEF1_PARALYZE_TOUCH) != 0U &&
            (!enhanced || engine_.spells().saving_throw(def, 2) == 0U)) {
            (void)std::snprintf(msg, sizeof(msg), "%s is paralyzed by %s.",
                                engine_.units().capitalize_temp(format_unit_title(def, def_title)),
                                format_unit_title(atk, atk_title));
            engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
            engine_.events().on_sfx(3U, def->x);
            dec_if_active(def);
            def->status_flags |= to_raw(EntStatus::Paralyzed);
            engine_.events().on_hud_dirty(kHudDirtyBottomBar);
            return killed;
        }

        /* Petrification gaze/touch (suppressed during active abilities in enhanced mode) */
        if (atk != nullptr && ad != nullptr &&
            (!enhanced || atk->ability_id == 0U) &&
            def->is_flying == 0U && (def->status_flags & to_raw(EntStatus::Stoned)) == 0U &&
            (ad->flags3 & UDEF3_PETRIFY_TOUCH) != 0U &&
            engine_.spells().saving_throw(def, 2) == 0U) {
            (void)std::snprintf(msg, sizeof(msg), "%s is stoned by %s.",
                                engine_.units().capitalize_temp(format_unit_title(def, def_title)),
                                format_unit_title(atk, atk_title));
            engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
            def->status_flags |= to_raw(EntStatus::Stoned);
            engine_.events().on_sfx(0x1BU, def->x);
            dec_if_active(def);
            engine_.events().on_hud_dirty(kHudDirtyBottomBar);
            return killed;
        }

        def->cur_hp = static_cast<u8>(def->cur_hp - static_cast<u8>(dmg));
        if (enhanced && dmg > 0) {
            check_morale_on_loss(def->side, def, false, false);
        }

        /* Hit sound effect */
        if (ad == nullptr) {
            engine_.events().on_sfx(0x3DU, def->x);
        } else if ((ad->flags1 & UDEF1_METAL_CLASH) != 0U &&
                   (dd->flags1 & UDEF1_METAL_CLASH) != 0U) {
            engine_.events().on_sfx(static_cast<u8>(0x14U + engine_.rand_range(2)), def->x);
        } else if (ad->attack_snd == 0U) {
            engine_.events().on_sfx(static_cast<u8>(0x3DU + engine_.rand_range(2)), def->x);
        } else if (ad->attack_snd == 0x15U) {
            engine_.events().on_music_track(engine_.rand_range(2) == 0U ? 0x15U : 0x47U);
        } else if (ad->attack_snd == 3U) {
            engine_.events().on_sfx(static_cast<u8>(0x14U + engine_.rand_range(2)), def->x);
        } else {
            engine_.events().on_music_track(ad->attack_snd);
        }

        /* Charmed attacker breaks charm when landing a blow */
        if (atk != nullptr && ad != nullptr &&
            (atk->status_flags & to_raw(EntStatus::Charmed)) != 0U) {
            atk->status_flags &= static_cast<u16>(~to_raw(EntStatus::Charmed));
            (void)std::snprintf(msg, sizeof(msg), "%s is no longer charmed.",
                                engine_.units().capitalize_temp(format_unit_title(def, def_title)));
            engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
            atk->side = ad->side;
            inc_unit_count(atk);
            engine_.events().on_hud_dirty(kHudDirtyBottomBar);
        }
    } else {
        if (enhanced && !is_instant_kill && engine_.abilities().try_on_death_ability(def)) {
            engine_.events().on_hud_dirty(kHudDirtyBottomBar);
            return 0U;
        }
        if (dd->death_snd == -1) {
            engine_.events().on_sfx(4U, def->x);
        } else {
            engine_.events().on_sfx(static_cast<u8>(dd->death_snd), def->x);
        }
        kill_entity(atk, def);
        killed = 1U;
    }

    engine_.events().on_hud_dirty(kHudDirtyBottomBar);
    return killed;
}

/* Cast a cleric Cure spell on target_idx scaled by caster's level. */
void BattleSim::cast_cure_spell(DisplayEntity *caster, i16 target_idx)
{
    char target_title[80];
    char caster_title[80];
    char msg[160];
    DisplayEntity *tgt = &engine_.battle_mut().entities[target_idx];
    i16 heal = 0;
    u8 tier;

    if ((tgt->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) != 0U) {
        return;
    }

    caster->status_flags &= static_cast<u16>(~to_raw(EntStatus::Healing));
    if (caster->unit->level < 8U) {
        tier = 0U;
    } else if (caster->unit->level < 10U) {
        tier = 1U;
    } else if (caster->unit->level < 12U) {
        tier = 2U;
    } else {
        tier = 3U;
    }

    switch (tier) {
    case 0:
        heal = static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(1, 6)) + 1);
        break;
    case 1:
        heal = static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(2, 6)) + 2);
        break;
    case 2:
        heal = static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(3, 6)) + 3);
        break;
    case 3:
        heal = static_cast<i16>(static_cast<i16>(tgt->max_hp) - static_cast<i16>(tgt->cur_hp) -
                                static_cast<i16>(engine_.kingdom().roll_dice(1, 6)));
        if (heal < 6) {
            heal = static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(3, 6)) + 3);
            tier = 2U;
        }
        break;
    }

    const u8 prev_hp = tgt->cur_hp;
    tgt->cur_hp = static_cast<u8>(tgt->cur_hp + static_cast<u8>(heal));
    if (tgt->cur_hp > tgt->max_hp) {
        tgt->cur_hp = tgt->max_hp;
    }
    if (tgt->cur_hp == prev_hp) {
        return;
    }

    tgt->heal_glow = 4U;
    engine_.events().on_sfx(0x3BU, caster->x);
    const i16 healed = static_cast<i16>(static_cast<i16>(tgt->cur_hp) - static_cast<i16>(prev_hp));
    (void)std::snprintf(msg, sizeof(msg),
                        "%s casts %s on %s to heal %d hitpoint%s for a total of %d hitpoint%s.",
                        engine_.units().capitalize_temp(format_unit_title(caster, caster_title)),
                        s_cure_names[tier],
                        format_unit_title(tgt, target_title),
                        static_cast<int>(healed), plural_s(healed),
                        static_cast<int>(tgt->cur_hp), plural_s(static_cast<i16>(tgt->cur_hp)));
    engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
}

/* Resolve a single weapon/breath strike with optional AD&D THAC0, crits, cues & multi-attack. */
void BattleSim::resolve_single_weapon_attack(DisplayEntity *atk, i16 target_idx,
                                             i32 dmg_pct, bool allow_followup)
{
    BattleScene &battle = engine_.battle_mut();
    char tgt_title[80];
    char atk_title[80];
    char msg[160];

    if (target_idx < 0 || target_idx >= static_cast<i16>(battle.entity_count)) {
        return;
    }
    DisplayEntity *t = &battle.entities[target_idx];
    const bool enhanced = (engine_.config().enhanced_combat != 0U);
    if (enhanced && AbilitySystem::is_reviving(t)) {
        return;
    }

    const UnitDef *ad = atk->unit_def;
    const UnitDef *td = t->unit_def;
    i16 dmg;

    /* Breath weapon vs. normal weapon damage roll */
    if (atk->atk_mode == 4U && (ad->flags2 & UDEF2_FIRE_BREATH) != 0U) {
        dmg = static_cast<i16>(atk->cur_hp);
        if (engine_.spells().save_vs_breath(t) != 0U) {
            dmg >>= 1;
        }
    } else {
        dmg = static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(static_cast<i16>(ad->dmg_dice_num),
                                                                            static_cast<i16>(ad->dmg_dice_sides))) +
                               static_cast<i16>(ad->dmg_bonus) +
                               static_cast<i16>(get_weapon_bonus(atk)));
    }

    if (dmg != 0 && (ad->flags3 & UDEF3_STR_DMG_BONUS) != 0U) {
        dmg = static_cast<i16>(dmg + static_cast<i16>(get_stat_mod(atk->unit->region_idx, 0U)));
        if (dmg < 1) {
            dmg = 1;
        }
    }

    if (dmg_pct != 100 && dmg > 0) {
        dmg = static_cast<i16>(std::max<i32>(1, (static_cast<i32>(dmg) * dmg_pct + 50) / 100));
    }

    /* Immunity checks: non-magical, < +2 magical, missile immunity */
    if ((td->flags2 & UDEF2_REQ_MAGIC_WPN) != 0U && get_weapon_bonus(atk) <= 0) {
        (void)std::snprintf(msg, sizeof(msg), "%s takes no damage from non-magical weapons.",
                            engine_.units().capitalize_temp(format_unit_title(t, atk_title)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        engine_.events().on_sfx(0x16U, t->x);
        return;
    }
    if ((td->flags3 & UDEF3_REQ_PLUS2_WPN) != 0U && get_weapon_bonus(atk) <= 1) {
        (void)std::snprintf(msg, sizeof(msg), "%s takes no damage from less than +2 weapons.",
                            engine_.units().capitalize_temp(format_unit_title(t, atk_title)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        engine_.events().on_sfx(0x16U, t->x);
        return;
    }
    if ((td->flags2 & UDEF2_MISSILE_IMMUNE) != 0U && atk->atk_mode == 2U) {
        (void)std::snprintf(msg, sizeof(msg), "%s takes no damage from missile attacks.",
                            engine_.units().capitalize_temp(format_unit_title(t, atk_title)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        engine_.events().on_sfx(0x16U, t->x);
        return;
    }

    if (enhanced && atk->atk_mode != 4U &&
        engine_.abilities().try_evade_hit(t, static_cast<u8>(target_idx), false)) {
        return;
    }

    bool connected = true;
    bool is_crit   = false;
    if (enhanced && (atk->atk_mode == 0U || atk->atk_mode == 2U)) {
        const bool is_ranged = (atk->atk_mode == 2U);
        const adnd::AttackOutcome outcome = adnd::roll_attack_check(engine_, atk, t, is_ranged, 0);
        if (outcome == adnd::AttackOutcome::Miss || outcome == adnd::AttackOutcome::Block) {
            connected = false;
            if (t->combat_cue != static_cast<u8>(adnd::CombatCue::Crit) ||
                t->combat_cue_timer < 4U) {
                t->combat_cue       = static_cast<u8>(outcome == adnd::AttackOutcome::Block
                                                          ? adnd::CombatCue::Block
                                                          : adnd::CombatCue::Miss);
                t->combat_cue_timer = 3U;
            }
            if (outcome == adnd::AttackOutcome::Block &&
                ((td->flags1 & (UDEF1_METAL_CLASH | UDEF1_METAL_WEAPONS)) != 0U ||
                 (t->unit != nullptr && t->unit->armor_bonus() > 0))) {
                engine_.events().on_sfx(0x14U, t->x);
            }
        } else if (outcome == adnd::AttackOutcome::Crit) {
            is_crit = true;
            dmg = static_cast<i16>(std::min<i32>(32767, static_cast<i32>(dmg) * 2));
        }
    }

    if (connected) {
        u8 killed = apply_damage(atk, t, dmg);
        const bool target_reviving = enhanced &&
                                     ((t->buff_flags & to_raw(BuffFlag::Reviving)) != 0U);
        if (!target_reviving && (dmg > 0 || killed != 0U)) {
            if (is_crit) {
                t->combat_cue       = static_cast<u8>(adnd::CombatCue::Crit);
                t->combat_cue_timer = 4U;
                t->hit_flash        = 4U;
            } else {
                t->hit_flash = 3U;
            }
            if (atk->atk_mode == 0U) {
                atk->clash_spark = 2U;
                atk->clash_x = static_cast<i16>((atk->screen_x + t->screen_x) / 2);
                atk->clash_y = static_cast<i16>((atk->screen_y + t->screen_y) / 2 - 10);
            }
        }

        if (target_reviving) {
            return;
        }

        /* Poison */
        if (killed == 0U && atk->atk_mode == 0U && (ad->flags2 & UDEF2_POISON) != 0U) {
            if (engine_.spells().saving_throw(t, 0) == 0U) {
                (void)std::snprintf(msg, sizeof(msg), "%s poisons %s.",
                                    engine_.units().capitalize_temp(format_unit_title(atk, atk_title)),
                                    format_unit_title(t, tgt_title));
                engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
                engine_.events().on_sfx(0x55U, atk->x);
                kill_entity(atk, t);
                killed = 1U;
            }
        }

        /* Blast spore disease */
        if (killed == 0U && (ad->flags2 & UDEF2_DISEASE) != 0U) {
            if (engine_.spells().saving_throw(t, 0) == 0U &&
                (t->unit->status_flags & to_raw(UnitStatus::Diseased)) == 0U) {
                (void)std::snprintf(msg, sizeof(msg), "%s infects %s with blast spore disease.",
                                    engine_.units().capitalize_temp(format_unit_title(atk, atk_title)),
                                    format_unit_title(t, tgt_title));
                engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
                engine_.events().on_sfx(5U, t->x);
                t->unit->status_flags |= to_raw(UnitStatus::Diseased);
            }
        }

        /* Single energy drain */
        if (killed == 0U && (ad->flags2 & UDEF2_DRAIN_1_LVL) != 0U &&
            engine_.rand_range(static_cast<i16>(atk->unit->count)) == 0U) {
            if (engine_.spells().drain_levels(atk, t, 1) != 0U) {
                (void)std::snprintf(msg, sizeof(msg), "%s drains all energy from %s.",
                                    engine_.units().capitalize_temp(format_unit_title(atk, atk_title)),
                                    format_unit_title(t, tgt_title));
            } else {
                (void)std::snprintf(msg, sizeof(msg), "%s drains a level from %s.",
                                    engine_.units().capitalize_temp(format_unit_title(atk, atk_title)),
                                    format_unit_title(t, tgt_title));
            }
            engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        }

        /* Double energy drain */
        if (killed == 0U && (ad->flags2 & UDEF2_DRAIN_2_LVL) != 0U &&
            engine_.rand_range(static_cast<i16>(atk->unit->count)) == 0U) {
            if (engine_.spells().drain_levels(atk, t, 2) != 0U) {
                (void)std::snprintf(msg, sizeof(msg), "%s drains all energy from %s.",
                                    engine_.units().capitalize_temp(format_unit_title(atk, atk_title)),
                                    format_unit_title(t, tgt_title));
            } else {
                (void)std::snprintf(msg, sizeof(msg), "%s drains two levels from %s.",
                                    engine_.units().capitalize_temp(format_unit_title(atk, atk_title)),
                                    format_unit_title(t, tgt_title));
            }
            engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        }
    }

    if (!allow_followup || !enhanced || atk->ability_id != 0U ||
        (atk->atk_mode != 0U && atk->atk_mode != 2U) ||
        atk->state == 2U || atk->flee_state != 0U ||
        (atk->status_flags & (to_raw(EntStatus::Incapacitated) | to_raw(EntStatus::Charmed))) != 0U ||
        target_idx >= static_cast<i16>(battle.entity_count)) {
        return;
    }
    DisplayEntity *tgt = &battle.entities[target_idx];
    if (atk->side == tgt->side || tgt->state == 2U || tgt->flee_state != 0U ||
        AbilitySystem::is_reviving(tgt) || tgt->unit == nullptr || tgt->unit->count == 0U) {
        return;
    }

    bool do_followup = false;
    if (atk->atk_mode == 0U && (ad->flags1 & UDEF1_MULTI_STRIKE) != 0U) {
        do_followup = true;
    } else if (ad->side == 0U && atk->unit != nullptr && atk->unit->level >= 7U) {
        const i8 cls = ad->char_class;
        const u8 uid = atk->unit->unit_type;
        const bool melee_martial  = (atk->atk_mode == 0U) && (cls == 0 || cls == 4 || cls == 6);
        const bool ranged_martial = (atk->atk_mode == 2U) && (uid == 5U || uid == 8U);
        if (melee_martial || ranged_martial) {
            const u16 chance = (atk->unit->level >= 12U) ? 65U : 35U;
            do_followup = (engine_.rand_range(100) < chance);
        }
    }
    if (do_followup) {
        resolve_single_weapon_attack(atk, target_idx, 75, false);
    }
}

/* Resolve a melee, missile, breath, spell, poison, disease, or energy-drain attack. */
void BattleSim::resolve_attack(DisplayEntity *atk, i16 target_idx)
{
    BattleScene &battle = engine_.battle_mut();

    if (try_turn_undead(atk) != 0U) {
        return;
    }
    if (target_idx < 0 || target_idx >= static_cast<i16>(battle.entity_count)) {
        return;
    }

    DisplayEntity *t = &battle.entities[target_idx];
    if (engine_.config().enhanced_combat != 0U && AbilitySystem::is_reviving(t)) {
        return;
    }
    if (t->is_flying == 0U) {
        t->dx = 0;
        t->dy = 0;
    }

    if ((atk->status_flags & to_raw(EntStatus::Healing)) != 0U) {
        cast_cure_spell(atk, target_idx);
        return;
    }

    if (atk->spell_id != 0U) {
        engine_.spells().resolve_hit(atk, target_idx);
        return;
    }

    resolve_single_weapon_attack(atk, target_idx, 100, true);
}

/* Resolve an entity's attack and transition it out of the attack state. */
void BattleSim::finish_attack(DisplayEntity *atk, i16 target_idx)
{
    resolve_attack(atk, target_idx);
    end_attack(atk);
}

/* Return XP value for defeating a single member of unit. */
u32 BattleSim::get_monster_xp(const Unit *unit) noexcept
{
    const UnitDef *def = &kUnitDefs[unit->unit_type];

    if (def->char_class == -1) {
        return static_cast<u32>(def->xp_value);
    }

    const u8 lv = unit->level;
    if (lv < 22U) {
        return static_cast<u32>(s_hd_xp_table[lv]);
    }
    return static_cast<u32>(static_cast<i32>(lv) * 250 - 2750);
}

} // namespace stronghold
