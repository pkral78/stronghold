/*
 * spells.cpp: Pure headless spell validation, casting, beam state stepping,
 *             D&D saving throws & undead level drain.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

namespace {

/* D&D Rules Cyclopedia saving throw tables by class (level_max, 5 save categories) */
constexpr u8 s_save_fighter[][6] = {
    {   0, 14, 12, 16, 17, 17 },
    {   3, 12, 12, 14, 15, 16 },
    {   6, 10, 10, 12, 13, 14 },
    {   9,  8, 10, 10, 11, 12 },
    {  12,  6,  8,  8,  9, 10 },
    {  15,  6,  7,  7,  8,  9 },
    {  18,  5,  7,  6,  7,  8 },
    {  21,  5,  6,  6,  6,  7 },
    {  24,  4,  5,  5,  5,  6 },
    {  27,  4,  4,  5,  4,  5 },
    {  30,  3,  3,  4,  3,  4 },
    {  33,  3,  3,  3,  2,  3 },
    { 255,  2,  2,  2,  2,  2 }
};

constexpr u8 s_save_mage[][6] = {
    {   5, 13, 14, 13, 16, 15 },
    {  10, 11, 12, 11, 14, 12 },
    {  15,  9, 10,  9, 12,  9 },
    {  20,  7,  8,  7, 10,  6 },
    {  24,  5,  6,  5,  8,  5 },
    {  28,  4,  4,  4,  6,  3 },
    {  32,  3,  3,  3,  4,  2 },
    { 255,  2,  2,  2,  2,  2 }
};

constexpr u8 s_save_cleric[][6] = {
    {   4, 11, 12, 14, 16, 15 },
    {   8,  9, 10, 12, 14, 13 },
    {  12,  7,  8, 10, 12, 11 },
    {  16,  6,  7,  8, 10,  9 },
    {  20,  5,  6,  6,  8,  7 },
    {  24,  4,  5,  5,  6,  5 },
    {  28,  3,  4,  4,  4,  4 },
    {  32,  2,  3,  3,  3,  3 },
    { 255,  2,  2,  2,  2,  2 }
};

constexpr u8 s_save_thief[][6] = {
    {   4, 13, 14, 13, 16, 15 },
    {   8, 11, 12, 11, 14, 13 },
    {  12,  9, 10,  9, 12, 11 },
    {  16,  7,  8,  7, 10,  9 },
    {  20,  5,  6,  5,  8,  7 },
    {  24,  4,  5,  4,  6,  5 },
    {  28,  3,  4,  3,  4,  4 },
    {  32,  2,  3,  2,  3,  3 },
    { 255,  2,  2,  2,  2,  2 }
};

constexpr u8 s_save_dwarf[][6] = {
    {   3,  8, 10, 10, 11, 12 },
    {   6,  6,  7,  8, 10,  9 },
    {   9,  4,  5,  6,  7,  6 },
    { 255,  2,  3,  4,  4,  3 }
};

constexpr u8 s_save_elf[][6] = {
    {   3, 12, 13, 13, 15, 15 },
    {   6,  8, 10, 10, 11, 11 },
    {   9,  4,  7,  7,  7,  7 },
    { 255,  2,  4,  4,  3,  3 }
};

constexpr u8 s_save_halfling[][6] = {
    {   3,  8,  9, 10, 14, 12 },
    {   6,  5,  6,  7,  9,  8 },
    { 255,  2,  3,  4,  5,  4 }
};

constexpr const u8 *s_save_tables[7] = {
    &s_save_fighter[0][0],
    &s_save_mage[0][0],
    &s_save_cleric[0][0],
    &s_save_thief[0][0],
    &s_save_dwarf[0][0],
    &s_save_elf[0][0],
    &s_save_halfling[0][0]
};

} // namespace

/* Quick eligibility check whether caster has any castable spells vs target_idx. */
u8 spell_can_cast_at(GameEngine &engine, void *caster, i16 target_idx)
{
    const DisplayEntity *ce = static_cast<const DisplayEntity *>(caster);
    const UnitDef *cdef = ce->unit_def;
    const Unit *cunit = ce->unit;
    const UnitDef *tdef = engine.battle().entities[target_idx].unit_def;
    const u16 cflags = cdef->flags1;

    if ((cflags & UDEF1_MAGE) != 0U) {
        if ((tdef->flags2 & UDEF2_MISSILE_IMMUNE) == 0U || cunit->level >= 3U) {
            return 1U;
        }
        return 0U;
    }

    if ((cflags & UDEF1_CLERIC) != 0U) {
        if ((tdef->flags1 & UDEF1_HUMANOID) != 0U && cunit->level >= 4U) {
            return 1U;
        }
        if (cunit->level >= 10U) {
            return 1U;
        }
    }

    if ((cflags & UDEF1_CHARM_CASTER) != 0U && (tdef->flags1 & UDEF1_HUMANOID) != 0U) {
        return 1U;
    }
    return 0U;
}

/* Rolls 1..40 against a lord's ability score (default 6 if unaffiliated). */
u8 spell_roll_cast_stat(GameEngine &engine, void *ent, u8 stat_idx)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const Unit *unit = e->unit;
    const u8 reg_idx = unit->region_idx;
    const u8 stat_val = (reg_idx == 0xFFU) ? 6U : engine.world().regions[reg_idx]->abilities[stat_idx];

    return (static_cast<u16>(stat_val) >= static_cast<u16>(engine.rand_range(40) + 1U)) ? 1U : 0U;
}

/* Checks caster class/level, target immunities/flags, and spell probability. */
u8 spell_is_valid(GameEngine &engine, void *caster, const SpellDef *sp, i16 target_idx)
{
    static constexpr u8 mage_lvl[10]   = { 0, 1, 3, 5, 7, 9, 11, 15, 18, 21 };
    static constexpr u8 cleric_lvl[12] = { 0, 2, 4, 6, 8, 10, 12, 17, 17, 17, 17, 0 };
    const DisplayEntity *ce = static_cast<const DisplayEntity *>(caster);
    const UnitDef *cdef = ce->unit_def;
    const Unit *cunit = ce->unit;
    const DisplayEntity *te = &engine.battle().entities[target_idx];
    const UnitDef *tdef = te->unit_def;
    const Unit *tunit = te->unit;
    const u16 cflags = cdef->flags1;

    if (sp->caster_type == 0U) {
        if ((cflags & UDEF1_MAGE) == 0U) {
            return 0U;
        }
        if (cunit->level < mage_lvl[sp->spell_level]) {
            return 0U;
        }
    } else if (sp->caster_type == 1U) {
        if ((cflags & UDEF1_CLERIC) == 0U) {
            return 0U;
        }
        if (cunit->level < cleric_lvl[sp->spell_level]) {
            return 0U;
        }
    } else if (sp->caster_type == 2U) {
        if ((cflags & UDEF1_CHARM_CASTER) == 0U) {
            return 0U;
        }
    }

    if ((tdef->flags1 & sp->forbid_flags1) != 0U) return 0U;
    if ((tdef->flags2 & sp->forbid_flags2) != 0U) return 0U;
    if ((tdef->flags3 & sp->forbid_flags3) != 0U) return 0U;
    if ((te->status_flags & sp->forbid_ent_status) != 0U) return 0U;
    if ((tunit->status_flags & static_cast<u16>(sp->forbid_unit_status)) != 0U) return 0U;

    if (sp->req_flags1 != 0U && (tdef->flags1 & sp->req_flags1) == 0U) return 0U;
    if (sp->req_flags2 != 0U && (tdef->flags2 & sp->req_flags2) == 0U) return 0U;
    if (sp->req_flags3 != 0U && (tdef->flags3 & sp->req_flags3) == 0U) return 0U;
    if (sp->req_ent_status != 0U && (te->status_flags & sp->req_ent_status) == 0U) return 0U;
    if (sp->req_unit_status != 0U && (tunit->status_flags & static_cast<u16>(sp->req_unit_status)) == 0U) return 0U;
    if (sp->ground_only != 0U && te->is_flying != 0U) return 0U;
    if (tunit->level >= sp->max_target_lvl) return 0U;
    if (sp->cast_chance < 100U && static_cast<u8>(engine.rand_range(100)) >= sp->cast_chance) return 0U;
    return 1U;
}

u8 spell_level_cast_check(GameEngine &engine, u8 level, u8 min_lvl)
{
    if (level < min_lvl) {
        return 0U;
    }
    if (level == min_lvl) {
        return (engine.rand_range(8) == 0U) ? 1U : 0U;
    }
    return 1U;
}

/* Decides whether a spellcasting entity casts a spell instead of melee. */
u8 spell_should_cast(GameEngine &engine, void *caster, i16 target_idx)
{
    const DisplayEntity *ce = static_cast<const DisplayEntity *>(caster);
    const UnitDef *cdef = ce->unit_def;
    const Unit *cunit = ce->unit;
    const DisplayEntity *te = &engine.battle().entities[target_idx];
    const UnitDef *tdef = te->unit_def;
    const u16 cflags = cdef->flags1;

    if ((cflags & UDEF1_MAGE) != 0U) {
        if (spell_level_cast_check(engine, cunit->level, 1U) == 0U) {
            return 0U;
        }
        if ((tdef->flags2 & UDEF2_MISSILE_IMMUNE) == 0U || cunit->level >= 3U) {
            return spell_roll_cast_stat(engine, caster, 1U);
        }
        return 0U;
    }

    if ((cflags & UDEF1_CLERIC) != 0U) {
        u8 min_lvl;
        if (spell_is_valid(engine, caster, &kSpells[8], target_idx) != 0U) {
            min_lvl = 4U;
        } else if (spell_is_valid(engine, caster, &kSpells[10], target_idx) != 0U) {
            min_lvl = 10U;
        } else {
            return 0U;
        }
        if (spell_level_cast_check(engine, cunit->level, min_lvl) == 0U) {
            return 0U;
        }
        return spell_roll_cast_stat(engine, caster, 2U);
    }

    if ((cflags & UDEF1_CHARM_CASTER) != 0U &&
        spell_roll_cast_stat(engine, caster, 5U) != 0U &&
        (te->status_flags & (to_raw(EntStatus::MindAffected) | to_raw(EntStatus::CharmImmune))) == 0U &&
        (tdef->flags3 & UDEF3_MIND_IMMUNE) == 0U &&
        (tdef->flags1 & UDEF1_HUMANOID) != 0U) {
        return 1U;
    }
    return 0U;
}

/* Collects all valid spells (1..15) for caster vs its target and picks one. */
u8 spell_pick(GameEngine &engine, void *caster)
{
    const DisplayEntity *ce = static_cast<const DisplayEntity *>(caster);
    u8 valid[16];
    u8 count = 0U;

    if (static_cast<i8>(ce->target_idx) == -1) {
        return 0U;
    }

    std::memset(valid, 0, 15U);
    for (u8 i = 0U; i < 15U; i++) {
        if (spell_is_valid(engine, caster, &kSpells[i], static_cast<i16>(ce->target_idx)) != 0U) {
            valid[count++] = static_cast<u8>(i + 1U);
        }
    }
    if (count == 0U) {
        return 0U;
    }
    return valid[engine.rand_range(static_cast<i16>(count))];
}

/* Picks and launches a spell for entity caster_idx. */
u8 spell_begin_cast(GameEngine &engine, i16 caster_idx)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *ce = &battle.entities[caster_idx];
    const UnitDef *cdef = ce->unit_def;
    char msg_buf[160];

    if ((cdef->flags1 & (UDEF1_CLERIC | UDEF1_MAGE | UDEF1_CHARM_CASTER)) == 0U) {
        return 0U;
    }
    if (static_cast<i8>(ce->proj_frame) != -1) {
        return 0U;
    }

    const DisplayEntity *te = &battle.entities[ce->target_idx];
    const UnitDef *tdef = te->unit_def;

    if ((cdef->flags1 & UDEF1_PREFER_BOW) != 0U &&
        (tdef->flags2 & UDEF2_MISSILE_IMMUNE) == 0U &&
        ((tdef->flags2 & UDEF2_REQ_MAGIC_WPN) == 0U ||
         ent_get_weapon_bonus(ce) > 0) &&
        engine.rand_range(2) == 0U) {
        return 0U;
    }

    const u8 spell_id = spell_pick(engine, ce);
    if (spell_id == 0U) {
        ent_reset_anim(engine, ce);
        return 0U;
    }

    (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s casts a %s spell %s %s.",
                        unit_capitalize_temp(engine, cdef->name),
                        kSpells[spell_id - 1U].name,
                        kSpells[spell_id - 1U].prep,
                        tdef->name);
    engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);

    ce->spell_id = spell_id;
    if (kSpells[spell_id - 1U].cast_sfx == 0x39U) {
        engine.events().on_sfx(static_cast<u8>(engine.rand_range(2) + 0x39U), ce->x);
    } else {
        engine.events().on_sfx(kSpells[spell_id - 1U].cast_sfx, ce->x);
    }

    if (kSpells[spell_id - 1U].fx_anim == 0U) {
        ce->proj_frame = 0xF5U;
        return 1U;
    }

    const AnimSpec *sp = ce->anim_spec();
    if (sp == nullptr) {
        engine.fatal_error(0x42);
    }
    ce->proj_frame = 0U;
    ce->proj_y = static_cast<u8>(static_cast<u8>(sp->proj_off_y) + static_cast<u8>(ce->screen_y));
    if (ce->facing == 0U) {
        ce->proj_x = static_cast<i16>(ce->screen_x + sp->proj_off_x);
    } else {
        ce->proj_x = static_cast<i16>(ce->screen_x - sp->proj_off_x);
    }
    ce->proj_facing = ce->facing;
    return 1U;
}

/* Steps instant-beam spell state (Lightning Bolt = 1, Web = 8) and captures draw cmd. */
void spell_step_beam(GameEngine &engine, i16 caster_idx, BattleEntityDrawCmd *cmd)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *ce = &battle.entities[caster_idx];
    const u8 tgt_idx = ce->target_idx;

    if (ce->state != 0U || static_cast<i8>(tgt_idx) == -1 || static_cast<i8>(ce->proj_frame) == -1) {
        ce->proj_frame = 0xFFU;
        ce->spell_id = 0U;
        return;
    }

    const DisplayEntity *te = &battle.entities[tgt_idx];
    const AnimSpec *sp = (ce->is_flying == 0U)
                             ? unit_anim_spec(ce->unit_def, 3U)
                             : unit_anim_spec(ce->unit_def, 4U);

    i16 sx;
    if (ce->facing == 0U) {
        sx = static_cast<i16>(ce->screen_x + sp->proj_off_x);
        if (static_cast<u16>(te->screen_x) <= static_cast<u16>(sx)) {
            ce->proj_frame = 0xFFU;
            ce->spell_id = 0U;
            return;
        }
    } else {
        sx = static_cast<i16>(ce->screen_x - sp->proj_off_x);
        if (static_cast<u16>(sx) <= static_cast<u16>(te->screen_x)) {
            ce->proj_frame = 0xFFU;
            ce->spell_id = 0U;
            return;
        }
    }

    if (te->screen_y == 0 && te->screen_x == 0) {
        return;
    }
    const AnimSpec *tspr = te->anim_spec();

    if (ce->spell_id != 1U) {
        ce->beam_flip = (static_cast<u16>(sx) < static_cast<u16>(te->screen_x)) ? 0U : 1U;
    }

    /* Record pre-mutation beam draw command for EntityRenderer */
    if (cmd != nullptr) {
        cmd->spell_id        = ce->spell_id;
        cmd->proj_frame      = ce->proj_frame;
        cmd->beam_flip       = ce->beam_flip;
        cmd->target_idx      = tgt_idx;
        cmd->target_screen_x = te->screen_x;
        cmd->target_screen_y = te->screen_y;
        cmd->target_anchor_y = tspr->anchor_y;
    }

    ce->proj_frame++;
    ce->action_state = 2U;
    if (ce->proj_frame == 0xFFU) {
        combat_finish_attack(engine, ce, static_cast<i16>(tgt_idx));
        ce->spell_id = 0U;
        ce->action_state = 0U;
    }
}

/* High-level Dwarf (lvl >= 16) / Halfling (lvl >= 9) half damage from spells. */
u8 spell_save_vs_spell_half(GameEngine &engine, void *ent)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const UnitDef *udef = e->unit_def;
    const Unit *unit = e->unit;
    char name_buf[80];
    char msg_buf[120];

    if ((udef->char_class == 4 && unit->level >= 16U) ||
        (udef->char_class == 6 && unit->level >= 9U)) {
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from spells.",
                            unit_capitalize_temp(engine, ent_format_unit_title(ent, name_buf)));
        engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        return 1U;
    }
    return 0U;
}

/* High-level Elf (lvl >= 14) / Halfling (lvl >= 15) half damage from breath. */
u8 spell_save_vs_breath(GameEngine &engine, void *ent)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const UnitDef *udef = e->unit_def;
    const Unit *unit = e->unit;
    char name_buf[80];
    char msg_buf[120];

    if ((udef->char_class == 5 && unit->level >= 14U) ||
        (udef->char_class == 6 && unit->level >= 15U)) {
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from dragon breath.",
                            unit_capitalize_temp(engine, ent_format_unit_title(ent, name_buf)));
        engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        return 1U;
    }
    return 0U;
}

/* Resolves all 15 spell effects (Lightning, Magic Missile, Charm, Fireball,
 * Hold, Sleep, Web, Finger of Death, Disintegrate, Flesh to Stone, Mass Charm). */
void spell_resolve_hit(GameEngine &engine, void *atk, i16 def_idx)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *ae = static_cast<DisplayEntity *>(atk);
    const UnitDef *audef = ae->unit_def;
    const Unit *aunit = ae->unit;
    DisplayEntity *de = &battle.entities[def_idx];
    const UnitDef *dudef = de->unit_def;
    const Unit *dunit = de->unit;
    const u8 spell = ae->spell_id;
    char buf_a[80];
    char buf_d[80];
    char msg_buf[160];

    if (spell == 1U) {
        i16 dmg;
        if ((audef->flags3 & UDEF3_LIGHTNING_BREATH) == 0U) {
            dmg = static_cast<i16>(engine.kingdom().roll_dice(static_cast<i16>(aunit->level), 6));
            if (spell_save_vs_spell_half(engine, de) != 0U) {
                dmg >>= 1;
            }
        } else {
            dmg = static_cast<i16>(ae->cur_hp);
            if (spell_save_vs_breath(engine, de) != 0U) {
                dmg >>= 1;
            }
        }
        if ((dudef->flags3 & UDEF3_LIGHTNING_BREATH) == 0U) {
            if (spell_saving_throw(engine, de, 3) != 0U) {
                dmg >>= 1;
            }
            combat_apply_damage(engine, atk, de, dmg);
            de->fx_id = 11U;
            de->fx_frame = 0U;
        } else {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from lightning.",
                                unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        }
    } else if (spell == 2U) {
        const i16 missiles = static_cast<i16>((aunit->level / 5U) * 2U + 1U);
        i16 dmg = static_cast<i16>(static_cast<i16>(engine.kingdom().roll_dice(missiles, 6)) + missiles);
        if (spell_save_vs_spell_half(engine, de) != 0U) {
            dmg >>= 1;
        }
        combat_apply_damage(engine, atk, de, dmg);
        de->fx_id = 11U;
        de->fx_frame = 0U;
    } else if (spell == 10U) {
        if ((de->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::CharmImmune))) == 0U) {
            if (engine.rand_range(3) == 0U && spell_saving_throw(engine, de, 3) == 0U) {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is charmed by %s.",
                                    unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)),
                                    ent_format_unit_title(atk, buf_a));
                engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                combat_dec_if_active(engine, de);
                de->side = ae->side;
                de->status_flags |= to_raw(EntStatus::Charmed);
                engine.events().on_sfx(0x1BU, de->x);
            } else {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s fails to charm %s.",
                                    unit_capitalize_temp(engine, ent_format_unit_title(atk, buf_d)),
                                    ent_format_unit_title(de, buf_a));
                engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                de->status_flags |= to_raw(EntStatus::CharmImmune);
            }
        }
    } else if (spell == 3U || spell == 5U) {
        if ((de->status_flags & to_raw(EntStatus::Charmed)) == 0U &&
            spell_saving_throw(engine, de, 3) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is charmed by %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)),
                                ent_format_unit_title(atk, buf_a));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            de->side = ae->side;
            combat_dec_if_active(engine, de);
            de->status_flags |= to_raw(EntStatus::Charmed);
            engine.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 4U) {
        engine.events().on_sfx(0x4CU, de->x);
        if ((dudef->flags3 & UDEF3_FIRE_IMMUNE) == 0U) {
            engine.events().on_spell_impact_delay(6U);
            i16 dmg = static_cast<i16>(static_cast<i16>(engine.kingdom().roll_dice(static_cast<i16>(aunit->level), 6)) + 1);
            if (spell_saving_throw(engine, de, 3) != 0U) {
                dmg >>= 1;
            }
            if (spell_save_vs_spell_half(engine, de) != 0U) {
                dmg >>= 1;
            }
            if ((dudef->flags2 & UDEF2_FIRE_BREATH) != 0U) {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from fire.",
                                    unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)));
                engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                dmg >>= 1;
            }
            combat_apply_damage(engine, atk, de, dmg);
            de->fx_id = 10U;
            de->fx_frame = 0U;
        } else {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is immune to fire.",
                                unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        }
    } else if (spell == 6U) {
        if (de->is_flying == 0U && (de->status_flags & to_raw(EntStatus::Held)) == 0U &&
            spell_saving_throw(engine, de, 3) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is held by %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)),
                                ent_format_unit_title(atk, buf_a));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            combat_dec_if_active(engine, de);
            de->status_flags |= to_raw(EntStatus::Held);
            de->fx_id = 16U;
            de->fx_frame = 0U;
            engine.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 7U) {
        if (de->is_flying == 0U && (de->status_flags & to_raw(EntStatus::Asleep)) == 0U &&
            dunit->level < 5U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is put to sleep by %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)),
                                ent_format_unit_title(atk, buf_a));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            combat_dec_if_active(engine, de);
            de->status_flags |= to_raw(EntStatus::Asleep);
            engine.events().on_sfx(0x1BU, de->x);
            de->fx_id = 12U;
            de->fx_frame = 0U;
        }
    } else if (spell == 8U) {
        if (de->is_flying == 0U && (de->status_flags & to_raw(EntStatus::Webbed)) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is entangled in a web created by %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)),
                                ent_format_unit_title(atk, buf_a));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            de->fx_flip = ae->beam_flip;
            de->fx_id = 13U;
            de->fx_frame = 5U;
            de->status_flags |= to_raw(EntStatus::Webbed);
            engine.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 9U) {
        if ((de->status_flags & to_raw(EntStatus::Held)) == 0U &&
            spell_saving_throw(engine, de, 3) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is held by %s.",
                                unit_capitalize_temp(engine, ent_format_unit_title(de, buf_d)),
                                ent_format_unit_title(atk, buf_a));
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            combat_dec_if_active(engine, de);
            de->status_flags |= to_raw(EntStatus::Held);
            de->fx_id = 16U;
            de->fx_frame = 0U;
            engine.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 11U) {
        if (spell_saving_throw(engine, de, 3) == 0U) {
            combat_apply_damage(engine, atk, de, static_cast<i16>(de->cur_hp));
            de->fx_id = 11U;
            de->fx_frame = 0U;
        }
    } else if (spell == 12U) {
        if (dunit->level < 8U && spell_saving_throw(engine, de, 3) == 0U) {
            combat_apply_damage(engine, atk, de, static_cast<i16>(de->cur_hp));
            de->fx_id = 11U;
            de->fx_frame = 0U;
        }
    } else if (spell == 13U) {
        if (spell_saving_throw(engine, de, 3) == 0U) {
            combat_apply_damage(engine, atk, de, static_cast<i16>(de->cur_hp));
            de->fx_id = 11U;
            de->fx_frame = 0U;
        }
    } else if (spell == 14U) {
        if (de->is_flying == 0U && spell_saving_throw(engine, de, 3) == 0U) {
            combat_dec_if_active(engine, de);
            de->status_flags |= to_raw(EntStatus::Stoned);
            engine.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 15U) {
        i16 rem_hd = 30;
        i16 cursor = 0;
        DisplayEntity *cur = de;

        do {
            if ((cur->status_flags & to_raw(EntStatus::Charmed)) == 0U &&
                spell_saving_throw(engine, cur, 3) == 0U) {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is charmed by %s.",
                                    unit_capitalize_temp(engine, ent_format_unit_title(cur, buf_d)),
                                    ent_format_unit_title(atk, buf_a));
                engine.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                combat_dec_if_active(engine, cur);
                cur->side = ae->side;
                cur->status_flags |= to_raw(EntStatus::Charmed);
                engine.events().on_sfx(0x1BU, cur->x);
            }
            do {
                cur = static_cast<DisplayEntity *>(spell_find_mass_target(engine, atk, 14U, static_cast<u8>(rem_hd), &cursor));
                if (cur == nullptr) {
                    break;
                }
            } while (cursor == def_idx);
            if (cur == nullptr) {
                break;
            }
            rem_hd = static_cast<i16>(rem_hd - static_cast<i16>(cur->unit->level));
        } while (rem_hd > 0);
    }
}

/* Iterates display entities matching Mass Charm HD budget & spell validity. */
void *spell_find_mass_target(GameEngine &engine, void *caster, u8 spell_idx, u8 max_hd, i16 *cursor)
{
    BattleScene &battle = engine.battle_mut();
    const DisplayEntity *ce = static_cast<const DisplayEntity *>(caster);

    while (*cursor < static_cast<i16>(battle.entity_count)) {
        const i16 idx = *cursor;
        DisplayEntity *te = &battle.entities[idx];
        const Unit *tunit = te->unit;
        const UnitDef *tdef = te->unit_def;
        if (tunit->level <= max_hd &&
            tdef->side != ce->side &&
            spell_is_valid(engine, caster, &kSpells[spell_idx], idx) != 0U) {
            (*cursor)++;
            return te;
        }
        (*cursor)++;
    }
    return nullptr;
}

/* Performs a D&D saving throw for display entity ent. */
u8 spell_saving_throw(GameEngine &engine, void *ent, i16 save_type)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const Unit *unit = e->unit;
    const UnitDef *udef = e->unit_def;
    u8 lvl = unit->level;
    u8 cls = static_cast<u8>(udef->char_class);

    if (cls == 0xFFU) {
        cls = 0U;
        if (udef->monster_tier < 4U) {
            lvl >>= 1;
        }
    }

    const u8 *row = s_save_tables[cls];
    while (*row != 0xFFU && *row < lvl) {
        row += 6;
    }

    i8 target = static_cast<i8>(row[save_type + 1]);
    if (save_type == 3 && unit->region_idx != 0xFFU) {
        target = static_cast<i8>(target - KingdomRules::wisdom_save_mod(engine.world().regions[unit->region_idx]->abilities[2]));
    }
    return (static_cast<i16>(engine.rand_range(20) + 1U) >= static_cast<i16>(target)) ? 1U : 0U;
}

/* Performs a D&D saving throw directly on a world unit record.
 * Preserves the original 1993 quirk setting reg->abilities[2] = 18 on save_type == 3. */
u8 spell_unit_saving_throw(GameEngine &engine, void *unit, u8 save_type)
{
    WorldState &world = engine.world_mut();
    const Unit *u = static_cast<const Unit *>(unit);
    u8 lvl = u->level;
    const u8 uid = u->unit_type;
    u8 cls = static_cast<u8>(kUnitDefs[uid].char_class);

    if (cls == 0xFFU) {
        cls = 0U;
        if (kUnitDefs[uid].monster_tier < 4U) {
            lvl >>= 1;
        }
    }

    const u8 *row = s_save_tables[cls];
    while (*row != 0xFFU && *row < lvl) {
        row += 6;
    }

    i8 target = static_cast<i8>(row[save_type + 1]);
    if (save_type == 3U && u->region_idx != 0xFFU) {
        world.regions[u->region_idx]->abilities[2] = 18U;
        target = static_cast<i8>(target - KingdomRules::wisdom_save_mod(world.regions[u->region_idx]->abilities[2]));
    }
    return (static_cast<i16>(engine.rand_range(20) + 1U) >= static_cast<i16>(target)) ? 1U : 0U;
}

/* Drains `levels` experience levels from a world unit; returns 1 if killed (lvl 0). */
u8 spell_drain_unit_levels(GameEngine &engine, void *unit, u8 levels)
{
    Unit *u = static_cast<Unit *>(unit);
    u16 lost_hp = 0U;

    while (levels != 0U && u->level != 0U) {
        lost_hp = static_cast<u16>(lost_hp + static_cast<u16>(unit_roll_level_hp(engine, u)));
        u->level--;
        levels--;
    }

    const u8 killed = (u->level == 0U) ? 1U : 0U;
    if (killed != 0U) {
        u->level = 1U;
    }

    if (lost_hp < static_cast<u16>(u->max_hp)) {
        u->max_hp = static_cast<u8>(u->max_hp - static_cast<u8>(lost_hp));
    } else {
        u->max_hp = 1U;
    }
    if (lost_hp < static_cast<u16>(u->cur_hp)) {
        u->cur_hp = static_cast<u8>(u->cur_hp - static_cast<u8>(lost_hp));
    } else {
        u->cur_hp = 1U;
    }
    if (u->max_hp < u->cur_hp) {
        u->cur_hp = u->max_hp;
    }

    u8 cls = static_cast<u8>(kUnitDefs[u->unit_type].char_class);
    if (cls == 0xFFU) {
        cls = 0U;
    }
    u->xp = kXpTables[cls][u->level - 1U];
    return killed;
}

/* Applies undead energy drain to display entity def; kills if reduced to level 0. */
u8 spell_drain_levels(GameEngine &engine, void *atk, void *def, i16 levels)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *de = static_cast<DisplayEntity *>(def);
    Unit *unit = de->unit;

    if (spell_drain_unit_levels(engine, unit, static_cast<u8>(levels)) != 0U) {
        combat_kill_entity(engine, atk, def);
        return 0U;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *oe = &battle.entities[i];
        if (oe->unit_idx == de->unit_idx) {
            if (unit->max_hp < oe->max_hp) {
                oe->max_hp = unit->max_hp;
            }
            if (oe->max_hp < oe->cur_hp) {
                oe->cur_hp = oe->max_hp;
            }
        }
    }
    engine.events().on_sfx(0x1CU, de->x);
    return 1U;
}

} // namespace stronghold
