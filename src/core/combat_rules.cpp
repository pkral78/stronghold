/*
 * combat_rules.cpp: Pure D&D combat resolution, turn undead, cure spells,
 *                   blast spore AoE, XP awards & leveling.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "sim.hpp"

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

} // namespace

/* Return "" for singular (count == 1), "s" for plural. */
const char *combat_plural_s(i16 count)
{
    return (count == 1) ? "" : "s";
}

/* Duplicate plural suffix helper. */
const char *combat_plural_s_alt(i16 count)
{
    return (count == 1) ? "" : "s";
}

/* Return "is" for singular (count == 1) or "are" for plural. */
const char *combat_is_or_are(i16 count)
{
    return (count == 1) ? "is" : "are";
}

/* Return singular or plural class name string for party slot (0..4). */
const char *combat_party_class_name(GameEngine &engine, u8 party, i16 singular)
{
    const WorldState &world = engine.world();
    if (world.party_exists[party] == -1) {
        return "";
    }
    const u8 cls = static_cast<u8>(world.regions[static_cast<u8>(world.party_exists[party])]->char_class);
    return singular ? kClassSingular[cls] : kClassPlural[cls];
}

/* Check a unit's XP against kXpTables and apply level-up + rolled HP gain. */
void combat_level_up_unit(GameEngine &engine, void *unit)
{
    Unit *u = static_cast<Unit *>(unit);
    u8 cls = static_cast<u8>(kUnitDefs[u->unit_type].char_class);
    if (cls == 0xFFU) {
        cls = 0U;
    }

    const u32 next_xp = kXpTables[cls][u->level];
    if (next_xp == 0UL) {
        u->xp = kXpTables[cls][u->level - 1] + 1UL;
    } else if (u->xp >= next_xp) {
        u->xp = next_xp + 1UL;
        u->level++;
        const u8 hp_gain = unit_roll_level_hp(engine, u);
        u->cur_hp = static_cast<u8>(u->cur_hp + hp_gain);
        u->max_hp = static_cast<u8>(u->max_hp + hp_gain);
    }
}

/* Award XP to killer for defeating count members of victim's unit. */
void combat_award_kill_xp(GameEngine &engine, void *victim, u8 count, void *killer)
{
    Unit *k = static_cast<Unit *>(killer);
    if (count == 0U) {
        return;
    }
    if (kUnitDefs[k->unit_type].char_class != -1) {
        u32 xp = combat_get_monster_xp(victim) * static_cast<u32>(count);
        xp = unit_apply_prime_req_xp(engine, k, xp);
        k->xp += xp;
        combat_level_up_unit(engine, k);
    }
}

/* Decrement the unit member count for display entity ent and flag combat dirty. */
void combat_dec_unit_count(GameEngine &engine, void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    Unit *u = e->unit;

    if (engine.config().debug_flag != 0U) {
        std::printf("kill 4\r");
    }
    if (u->count != 0U) {
        u->count--;
    }
    engine.battle_mut().combat_dirty = 1U;
}

/* Decrement member count only if entity is not paralyzed/stoned/charmed/turned. */
void combat_dec_if_active(GameEngine &engine, void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    if ((e->status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
        combat_dec_unit_count(engine, ent);
    }
}

/* Increment the unit member count for display entity ent (e.g. uncharming). */
void combat_inc_unit_count(void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    e->unit->count++;
}

/* Remove display entity ent_idx from battle.entities[], fixing target indices & grid. */
void combat_remove_entity(GameEngine &engine, i16 ent_idx, i16 flag)
{
    BattleScene &battle = engine.battle_mut();
    const WorldState &world = engine.world();
    DisplayEntity *e = &battle.entities[ent_idx];
    Unit *u = e->unit;
    const i16 unit_idx = e->unit_idx;
    u8 still_present = 0U;

    ent_clear_from_grid(engine, static_cast<i16>(ent_idx + 1));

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
        sim_on_unit_exit_view(engine, u, u->move_dir);
    }
}

/* Process an entity casualty: award XP to killer, transition state to dying/hurt,
 * notify casualty handler, and decrement unit count. */
u8 combat_kill_entity(GameEngine &engine, void *killer, void *victim)
{
    DisplayEntity *v = static_cast<DisplayEntity *>(victim);
    Unit *vu = v->unit;
    const UnitDef *vd = v->unit_def;

    if (v->state == 2U) {
        return 0U;
    }

    if (killer != nullptr) {
        DisplayEntity *k = static_cast<DisplayEntity *>(killer);
        if (k->unit_def->side == k->side) {
            combat_award_kill_xp(engine, vu, 1U, k->unit);
        }
    }

    if (vu->count == 0U || (vu->count % 16U) == 1U ||
        (v->status_flags & to_raw(EntStatus::Incapacitated)) != 0U ||
        (vd->flags2 & UDEF2_DISEASE) != 0U) {
        v->cur_hp = 0U;
        v->action_timer = 10U;
        v->state = 2U;
        v->frame_num = 0U;
    } else {
        v->cur_hp = vd->base_hp;
        v->action_timer = 6U;
        v->state = 1U;
        v->frame_num = 0U;
    }

    ent_reset_anim(engine, v);
    engine.ai().on_unit_casualty(engine.world().units[static_cast<u16>(v->unit_idx)].region_idx);

    if ((v->status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
        combat_dec_unit_count(engine, v);
        return 1U;
    }
    return 0U;
}

/* Blast spore / explosive death AoE (6d6 damage, save vs. death/breath for half). */
void combat_blast_spore_aoe(GameEngine &engine, i16 ent_idx)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *src = &battle.entities[ent_idx];

    if ((src->unit_def->flags2 & UDEF2_DISEASE) == 0U) {
        return;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *dst = &battle.entities[i];
        if (i != ent_idx && std::abs(static_cast<int>(src->x) - static_cast<int>(dst->x)) < 50) {
            i16 dmg = static_cast<i16>(engine.kingdom().roll_dice(6, 6));
            if (spell_saving_throw(engine, dst, 1) != 0U) {
                dmg >>= 1;
            }
            combat_apply_damage(engine, src, dst, dmg);
        }
    }
}

/* Position target entity relative to attacker during a lunge/knockback animation. */
void combat_position_lunge(GameEngine &engine, i16 ent_idx)
{
    BattleScene &battle = engine.battle_mut();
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
u8 combat_turn_undead_target(u8 undead_hd, u8 cleric_lv)
{
    const u8 rank = ent_cleric_turn_rank(cleric_lv);

    if (static_cast<i16>(undead_hd) > static_cast<i16>(rank) + 2) return 13U;
    if (static_cast<i16>(undead_hd) == static_cast<i16>(rank) + 2) return 11U;
    if (static_cast<i16>(undead_hd) == static_cast<i16>(rank) + 1) return 9U;
    if (undead_hd == rank) return 7U;
    return 2U;
}

/* Roll total HD of undead affected by a successful Turn Undead attempt. */
u8 combat_turn_undead_roll(GameEngine &engine, u8 undead_hd, u8 cleric_lv)
{
    const u8 rank = ent_cleric_turn_rank(cleric_lv);

    if (static_cast<i16>(rank) + 1 >= static_cast<i16>(undead_hd) + 15) {
        return engine.kingdom().roll_dice(4, 6);
    }
    if (static_cast<i16>(rank) + 1 >= static_cast<i16>(undead_hd) + 10) {
        return engine.kingdom().roll_dice(3, 6);
    }
    return engine.kingdom().roll_dice(2, 6);
}

/* Return 1 if cleric destroys undead outright ("D" result on BECMI Turn table). */
u8 combat_turn_undead_destroys(u8 undead_hd, u8 cleric_lv)
{
    const u8 rank = ent_cleric_turn_rank(cleric_lv);
    return (static_cast<i16>(rank) + 1 >= static_cast<i16>(undead_hd) + 4) ? 1U : 0U;
}

/* Execute a cleric's Turn Undead action if status bit 0x0002 is set. */
u8 combat_try_turn_undead(GameEngine &engine, void *ent)
{
    BattleScene &battle = engine.battle_mut();
    char title_buf[80];
    char msg_buf[120];
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);

    if ((e->status_flags & to_raw(EntStatus::TurnPending)) == 0U) {
        return 0U;
    }

    e->action_state = 0U;
    e->status_flags &= static_cast<u16>(~to_raw(EntStatus::TurnPending));
    if (e->target_idx == 0xFFU) {
        return 0U;
    }

    DisplayEntity *tgt = &battle.entities[e->target_idx];
    const u8 target_hd = tgt->unit_def->undead_hd;
    if (target_hd == 0U) {
        return 0U;
    }

    const u8 roll = engine.kingdom().roll_dice(2, 6);
    if (roll < combat_turn_undead_target(target_hd, e->unit->level)) {
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s fails to turn.",
                            unit_capitalize_temp(engine, ent_format_unit_title(e, title_buf)));
        engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        ent_reset_anim(engine, e);
        return 1U;
    }

    i16 budget = static_cast<i16>(combat_turn_undead_roll(engine, target_hd, e->unit->level));
    const u8 destroys = combat_turn_undead_destroys(target_hd, e->unit->level);
    u8 turned_cnt = 0U;

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count) && budget != 0; i++) {
        DisplayEntity *cand = &battle.entities[i];
        if (cand->unit_def->undead_hd != 0U &&
            cand->side != e->side &&
            (cand->status_flags & to_raw(EntStatus::Turned)) == 0U &&
            cand->state == 0U &&
            (turned_cnt == 0U || static_cast<i16>(cand->unit->level) <= budget) &&
            cand->unit_def->undead_hd <= target_hd) {

            u8 members = ((cand->status_flags & to_raw(EntStatus::Incapacitated)) == 0U)
                             ? cand->unit->count
                             : 1U;
            while (members != 0U && budget != 0) {
                if (destroys == 0U) {
                    combat_dec_if_active(engine, cand);
                    cand->dx = 0;
                    cand->dy = 0;
                    cand->status_flags |= to_raw(EntStatus::Turned);
                    cand->state = 1U;
                    cand->frame_num = 0U;
                    cand->action_timer = 5U;
                    ent_reset_anim(engine, cand);
                } else {
                    combat_kill_entity(engine, e, cand);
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
                            unit_capitalize_temp(engine, ent_format_unit_title(e, title_buf)));
        engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
    } else {
        if (destroys != 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s destroys %d undead.",
                                unit_capitalize_temp(engine, ent_format_unit_title(e, title_buf)),
                                static_cast<int>(turned_cnt));
        } else {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s turns %d undead.",
                                unit_capitalize_temp(engine, ent_format_unit_title(e, title_buf)),
                                static_cast<int>(turned_cnt));
        }
        engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        engine.events().on_sfx(0x3BU, e->x);
    }

    ent_reset_anim(engine, e);
    return 1U;
}

/* Apply damage from atk to def, checking paralysis, petrification, hit SFX,
 * uncharming on hit, and death. Returns 1 if def died, 0 otherwise. */
u8 combat_apply_damage(GameEngine &engine, void *atk, void *def, i16 dmg)
{
    char atk_title[80];
    char def_title[80];
    char msg[120];
    u8 killed = 0U;
    DisplayEntity *a = static_cast<DisplayEntity *>(atk);
    DisplayEntity *d = static_cast<DisplayEntity *>(def);
    const UnitDef *ad = a->unit_def;
    const UnitDef *dd = d->unit_def;

    if ((d->status_flags & to_raw(EntStatus::Asleep)) != 0U) {
        dmg = static_cast<i16>(d->cur_hp);
    }

    if (dmg < static_cast<i16>(d->cur_hp)) {
        d->action_timer = 6U;
        d->state = 1U;
        d->frame_num = 0U;
        ent_reset_anim(engine, d);

        /* Paralysis touch */
        if (d->is_flying == 0U && (d->status_flags & to_raw(EntStatus::Paralyzed)) == 0U &&
            (ad->flags1 & UDEF1_PARALYZE_TOUCH) != 0U) {
            (void)std::snprintf(msg, sizeof(msg), "%s is paralyzed by %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(d, def_title)),
                                ent_format_unit_title(a, atk_title));
            engine.events().on_message(MsgTarget::ModalBanner, msg, true);
            engine.events().on_sfx(3U, d->x);
            combat_dec_if_active(engine, d);
            d->status_flags |= to_raw(EntStatus::Paralyzed);
            engine.events().on_hud_dirty(kHudDirtyBottomBar);
            return killed;
        }

        /* Petrification gaze/touch */
        if (d->is_flying == 0U && (d->status_flags & to_raw(EntStatus::Stoned)) == 0U &&
            (ad->flags3 & UDEF3_PETRIFY_TOUCH) != 0U &&
            spell_saving_throw(engine, d, 2) == 0U) {
            (void)std::snprintf(msg, sizeof(msg), "%s is stoned by %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(d, def_title)),
                                ent_format_unit_title(a, atk_title));
            engine.events().on_message(MsgTarget::ModalBanner, msg, true);
            d->status_flags |= to_raw(EntStatus::Stoned);
            engine.events().on_sfx(0x1BU, d->x);
            combat_dec_if_active(engine, d);
            engine.events().on_hud_dirty(kHudDirtyBottomBar);
            return killed;
        }

        d->cur_hp = static_cast<u8>(d->cur_hp - static_cast<u8>(dmg));

        /* Hit sound effect */
        if ((ad->flags1 & UDEF1_METAL_CLASH) != 0U &&
            (dd->flags1 & UDEF1_METAL_CLASH) != 0U) {
            engine.events().on_sfx(static_cast<u8>(0x14U + engine.rand_range(2)), d->x);
        } else if (ad->attack_snd == 0U) {
            engine.events().on_sfx(static_cast<u8>(0x3DU + engine.rand_range(2)), d->x);
        } else if (ad->attack_snd == 0x15U) {
            engine.events().on_music_track(engine.rand_range(2) == 0U ? 0x15U : 0x47U);
        } else if (ad->attack_snd == 3U) {
            engine.events().on_sfx(static_cast<u8>(0x14U + engine.rand_range(2)), d->x);
        } else {
            engine.events().on_music_track(ad->attack_snd);
        }

        /* Charmed attacker breaks charm when landing a blow */
        if ((a->status_flags & to_raw(EntStatus::Charmed)) != 0U) {
            a->status_flags &= static_cast<u16>(~to_raw(EntStatus::Charmed));
            (void)std::snprintf(msg, sizeof(msg), "%s is no longer charmed.",
                                unit_capitalize_temp(engine, ent_format_unit_title(d, def_title)));
            engine.events().on_message(MsgTarget::ModalBanner, msg, true);
            a->side = ad->side;
            combat_inc_unit_count(a);
            engine.events().on_hud_dirty(kHudDirtyBottomBar);
        }
    } else {
        if (dd->death_snd == -1) {
            engine.events().on_sfx(4U, d->x);
        } else {
            engine.events().on_sfx(static_cast<u8>(dd->death_snd), d->x);
        }
        combat_kill_entity(engine, a, d);
        killed = 1U;
    }

    engine.events().on_hud_dirty(kHudDirtyBottomBar);
    return killed;
}

/* Cast a cleric Cure spell on target_idx scaled by caster's level. */
void combat_cast_cure_spell(GameEngine &engine, void *caster, i16 target_idx)
{
    char target_title[80];
    char caster_title[80];
    char msg[160];
    DisplayEntity *tgt = &engine.battle_mut().entities[target_idx];
    DisplayEntity *c = static_cast<DisplayEntity *>(caster);
    i16 heal = 0;
    u8 tier;

    if ((tgt->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) != 0U) {
        return;
    }

    c->status_flags &= static_cast<u16>(~to_raw(EntStatus::Healing));
    if (c->unit->level < 8U) {
        tier = 0U;
    } else if (c->unit->level < 10U) {
        tier = 1U;
    } else if (c->unit->level < 12U) {
        tier = 2U;
    } else {
        tier = 3U;
    }

    switch (tier) {
    case 0:
        heal = static_cast<i16>(static_cast<i16>(engine.kingdom().roll_dice(1, 6)) + 1);
        break;
    case 1:
        heal = static_cast<i16>(static_cast<i16>(engine.kingdom().roll_dice(2, 6)) + 2);
        break;
    case 2:
        heal = static_cast<i16>(static_cast<i16>(engine.kingdom().roll_dice(3, 6)) + 3);
        break;
    case 3:
        heal = static_cast<i16>(static_cast<i16>(tgt->max_hp) - static_cast<i16>(tgt->cur_hp) -
                                static_cast<i16>(engine.kingdom().roll_dice(1, 6)));
        if (heal < 6) {
            heal = static_cast<i16>(static_cast<i16>(engine.kingdom().roll_dice(3, 6)) + 3);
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

    engine.events().on_sfx(0x3BU, c->x);
    const i16 healed = static_cast<i16>(static_cast<i16>(tgt->cur_hp) - static_cast<i16>(prev_hp));
    (void)std::snprintf(msg, sizeof(msg),
                        "%s casts %s on %s to heal %d hitpoint%s for a total of %d hitpoint%s.",
                        unit_capitalize_temp(engine, ent_format_unit_title(c, caster_title)),
                        s_cure_names[tier],
                        ent_format_unit_title(tgt, target_title),
                        static_cast<int>(healed), combat_plural_s(healed),
                        static_cast<int>(tgt->cur_hp), combat_plural_s(static_cast<i16>(tgt->cur_hp)));
    engine.events().on_message(MsgTarget::ModalBanner, msg, true);
}

/* Resolve a melee, missile, breath, spell, poison, disease, or energy-drain attack. */
void combat_resolve_attack(GameEngine &engine, void *atk, i16 target_idx)
{
    BattleScene &battle = engine.battle_mut();
    char tgt_title[80];
    char atk_title[80];
    char msg[160];
    DisplayEntity *a = static_cast<DisplayEntity *>(atk);

    if (combat_try_turn_undead(engine, a) != 0U) {
        return;
    }
    if (target_idx < 0 || target_idx >= static_cast<i16>(battle.entity_count)) {
        return;
    }

    DisplayEntity *t = &battle.entities[target_idx];
    if (t->is_flying == 0U) {
        t->dx = 0;
        t->dy = 0;
    }

    if ((a->status_flags & to_raw(EntStatus::Healing)) != 0U) {
        combat_cast_cure_spell(engine, a, target_idx);
        return;
    }

    if (a->spell_id != 0U) {
        spell_resolve_hit(engine, a, target_idx);
        return;
    }

    const UnitDef *ad = a->unit_def;
    const UnitDef *td = t->unit_def;
    i16 dmg;

    /* Breath weapon vs. normal weapon damage roll */
    if (a->atk_mode == 4U && (ad->flags2 & UDEF2_FIRE_BREATH) != 0U) {
        dmg = static_cast<i16>(a->cur_hp);
        if (spell_save_vs_breath(engine, t) != 0U) {
            dmg >>= 1;
        }
    } else {
        dmg = static_cast<i16>(static_cast<i16>(engine.kingdom().roll_dice(static_cast<i16>(ad->dmg_dice_num),
                                                                           static_cast<i16>(ad->dmg_dice_sides))) +
                               static_cast<i16>(ad->dmg_bonus) +
                               static_cast<i16>(ent_get_weapon_bonus(a)));
    }

    if (dmg != 0 && (ad->flags3 & UDEF3_STR_DMG_BONUS) != 0U) {
        dmg = static_cast<i16>(dmg + static_cast<i16>(ent_get_stat_mod(engine, a->unit->region_idx, 0U)));
        if (dmg < 1) {
            dmg = 1;
        }
    }

    /* Immunity checks: non-magical, < +2 magical, missile immunity */
    if ((td->flags2 & UDEF2_REQ_MAGIC_WPN) != 0U && ent_get_weapon_bonus(a) <= 0) {
        (void)std::snprintf(msg, sizeof(msg), "%s takes no damage from non-magical weapons.",
                            unit_capitalize_temp(engine, ent_format_unit_title(t, atk_title)));
        engine.events().on_message(MsgTarget::ModalBanner, msg, true);
        engine.events().on_sfx(0x16U, t->x);
        return;
    }
    if ((td->flags3 & UDEF3_REQ_PLUS2_WPN) != 0U && ent_get_weapon_bonus(a) <= 1) {
        (void)std::snprintf(msg, sizeof(msg), "%s takes no damage from less than +2 weapons.",
                            unit_capitalize_temp(engine, ent_format_unit_title(t, atk_title)));
        engine.events().on_message(MsgTarget::ModalBanner, msg, true);
        engine.events().on_sfx(0x16U, t->x);
        return;
    }
    if ((td->flags2 & UDEF2_MISSILE_IMMUNE) != 0U && a->atk_mode == 2U) {
        (void)std::snprintf(msg, sizeof(msg), "%s takes no damage from missile attacks.",
                            unit_capitalize_temp(engine, ent_format_unit_title(t, atk_title)));
        engine.events().on_message(MsgTarget::ModalBanner, msg, true);
        engine.events().on_sfx(0x16U, t->x);
        return;
    }

    u8 killed = combat_apply_damage(engine, a, t, dmg);

    /* Poison */
    if (killed == 0U && a->atk_mode == 0U && (ad->flags2 & UDEF2_POISON) != 0U) {
        if (spell_saving_throw(engine, t, 0) == 0U) {
            (void)std::snprintf(msg, sizeof(msg), "%s poisons %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(a, atk_title)),
                                ent_format_unit_title(t, tgt_title));
            engine.events().on_message(MsgTarget::ModalBanner, msg, true);
            engine.events().on_sfx(0x55U, a->x);
            combat_kill_entity(engine, a, t);
            killed = 1U;
        }
    }

    /* Blast spore disease */
    if (killed == 0U && (ad->flags2 & UDEF2_DISEASE) != 0U) {
        if (spell_saving_throw(engine, t, 0) == 0U &&
            (t->unit->status_flags & to_raw(UnitStatus::Diseased)) == 0U) {
            (void)std::snprintf(msg, sizeof(msg), "%s infects %s with blast spore disease.",
                                unit_capitalize_temp(engine, ent_format_unit_title(a, atk_title)),
                                ent_format_unit_title(t, tgt_title));
            engine.events().on_message(MsgTarget::ModalBanner, msg, true);
            engine.events().on_sfx(5U, t->x);
            t->unit->status_flags |= to_raw(UnitStatus::Diseased);
        }
    }

    /* Single energy drain */
    if (killed == 0U && (ad->flags2 & UDEF2_DRAIN_1_LVL) != 0U &&
        engine.rand_range(static_cast<i16>(a->unit->count)) == 0U) {
        if (spell_drain_levels(engine, a, t, 1) != 0U) {
            (void)std::snprintf(msg, sizeof(msg), "%s drains all energy from %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(a, atk_title)),
                                ent_format_unit_title(t, tgt_title));
        } else {
            (void)std::snprintf(msg, sizeof(msg), "%s drains a level from %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(a, atk_title)),
                                ent_format_unit_title(t, tgt_title));
        }
        engine.events().on_message(MsgTarget::ModalBanner, msg, true);
    }

    /* Double energy drain */
    if (killed == 0U && (ad->flags2 & UDEF2_DRAIN_2_LVL) != 0U &&
        engine.rand_range(static_cast<i16>(a->unit->count)) == 0U) {
        if (spell_drain_levels(engine, a, t, 2) != 0U) {
            (void)std::snprintf(msg, sizeof(msg), "%s drains all energy from %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(a, atk_title)),
                                ent_format_unit_title(t, tgt_title));
        } else {
            (void)std::snprintf(msg, sizeof(msg), "%s drains two levels from %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(a, atk_title)),
                                ent_format_unit_title(t, tgt_title));
        }
        engine.events().on_message(MsgTarget::ModalBanner, msg, true);
    }
}

/* Resolve an entity's attack and transition it out of the attack state. */
void combat_finish_attack(GameEngine &engine, void *atk, i16 target_idx)
{
    combat_resolve_attack(engine, atk, target_idx);
    ent_end_attack(engine, atk);
}

/* Return XP value for defeating a single member of unit. */
u32 combat_get_monster_xp(void *unit)
{
    const Unit *u = static_cast<const Unit *>(unit);
    const UnitDef *def = &kUnitDefs[u->unit_type];

    if (def->char_class == -1) {
        return static_cast<u32>(def->xp_value);
    }

    const u8 lv = u->level;
    if (lv < 22U) {
        return static_cast<u32>(s_hd_xp_table[lv]);
    }
    return static_cast<u32>(static_cast<i32>(lv) * 250 - 2750);
}

} // namespace stronghold
