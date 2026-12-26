/*
 * spells.cpp: SpellSystem headless spell validation, casting, beam state
 *             stepping, D&D saving throws & undead level drain.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game_engine.hpp"
#include "data_tables.hpp"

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

void apply_spell_fx11(DisplayEntity *de, u8 spell_id) noexcept
{
    de->fx_id       = 11U;
    de->fx_frame    = 0U;
    de->fx_spell_id = spell_id;
    de->hit_flash   = 3U;
}

} // namespace

/* Quick eligibility check whether caster has any castable spells vs target_idx. */
u8 SpellSystem::can_cast_at(const DisplayEntity *caster, i16 target_idx) const
{
    const UnitDef *cdef = caster->unit_def;
    const Unit *cunit = caster->unit;
    const UnitDef *tdef = engine_.battle().entities[target_idx].unit_def;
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
u8 SpellSystem::roll_cast_stat(const DisplayEntity *ent, u8 stat_idx)
{
    const WorldState &world = engine_.world();
    const Unit *unit = ent->unit;
    const u8 reg_idx = unit->region_idx;
    const bool valid_reg = (reg_idx < world.regions.size() && world.regions[reg_idx] != nullptr && stat_idx < 6U);
    const u8 stat_val = valid_reg ? world.regions[reg_idx]->abilities[stat_idx] : 6U;

    return (static_cast<u16>(stat_val) >= static_cast<u16>(engine_.rand_range(40) + 1U)) ? 1U : 0U;
}

/* Checks caster class/level, target immunities/flags, and spell probability. */
u8 SpellSystem::is_valid(const DisplayEntity *caster, const SpellDef *sp, i16 target_idx)
{
    static constexpr u8 mage_lvl[10]   = { 0, 1, 3, 5, 7, 9, 11, 15, 18, 21 };
    static constexpr u8 cleric_lvl[12] = { 0, 2, 4, 6, 8, 10, 12, 17, 17, 17, 17, 0 };
    const UnitDef *cdef = caster->unit_def;
    const Unit *cunit = caster->unit;
    const DisplayEntity *te = &engine_.battle().entities[target_idx];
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
    if (engine_.config().enhanced_combat != 0U && AbilitySystem::is_reviving(te)) return 0U;
    if (tunit->level >= sp->max_target_lvl) return 0U;
    if (sp->cast_chance < 100U && static_cast<u8>(engine_.rand_range(100)) >= sp->cast_chance) return 0U;
    return 1U;
}

u8 SpellSystem::level_cast_check(u8 level, u8 min_lvl)
{
    if (level < min_lvl) {
        return 0U;
    }
    if (level == min_lvl) {
        return (engine_.rand_range(8) == 0U) ? 1U : 0U;
    }
    return 1U;
}

/* Decides whether a spellcasting entity casts a spell instead of melee. */
u8 SpellSystem::should_cast(const DisplayEntity *caster, i16 target_idx)
{
    const UnitDef *cdef = caster->unit_def;
    const Unit *cunit = caster->unit;
    const DisplayEntity *te = &engine_.battle().entities[target_idx];
    const UnitDef *tdef = te->unit_def;
    const u16 cflags = cdef->flags1;

    if ((cflags & UDEF1_MAGE) != 0U) {
        if (level_cast_check(cunit->level, 1U) == 0U) {
            return 0U;
        }
        if ((tdef->flags2 & UDEF2_MISSILE_IMMUNE) == 0U || cunit->level >= 3U) {
            return roll_cast_stat(caster, 1U);
        }
        return 0U;
    }

    if ((cflags & UDEF1_CLERIC) != 0U) {
        u8 min_lvl;
        if (is_valid(caster, &kSpells[8], target_idx) != 0U) {
            min_lvl = 4U;
        } else if (is_valid(caster, &kSpells[10], target_idx) != 0U) {
            min_lvl = 10U;
        } else {
            return 0U;
        }
        if (level_cast_check(cunit->level, min_lvl) == 0U) {
            return 0U;
        }
        return roll_cast_stat(caster, 2U);
    }

    if ((cflags & UDEF1_CHARM_CASTER) != 0U &&
        roll_cast_stat(caster, 5U) != 0U &&
        (te->status_flags & (to_raw(EntStatus::MindAffected) | to_raw(EntStatus::CharmImmune))) == 0U &&
        (tdef->flags3 & UDEF3_MIND_IMMUNE) == 0U &&
        (tdef->flags1 & UDEF1_HUMANOID) != 0U) {
        return 1U;
    }
    return 0U;
}

/* Collects all valid spells (1..15) for caster vs its target and picks one. */
u8 SpellSystem::pick(const DisplayEntity *caster)
{
    u8 valid[16];
    u8 count = 0U;

    if (static_cast<i8>(caster->target_idx) == -1) {
        return 0U;
    }

    std::memset(valid, 0, 15U);
    for (u8 i = 0U; i < 15U; i++) {
        if (is_valid(caster, &kSpells[i], static_cast<i16>(caster->target_idx)) != 0U) {
            valid[count++] = static_cast<u8>(i + 1U);
        }
    }
    if (count == 0U) {
        return 0U;
    }
    return valid[engine_.rand_range(static_cast<i16>(count))];
}

/* Picks and launches a spell for entity caster_idx. */
u8 SpellSystem::begin_cast(i16 caster_idx)
{
    BattleScene &battle = engine_.battle_mut();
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
         BattleSim::get_weapon_bonus(ce) > 0) &&
        engine_.rand_range(2) == 0U) {
        return 0U;
    }

    const u8 spell_id = pick(ce);
    if (spell_id == 0U) {
        engine_.battle_sim().reset_anim(ce);
        return 0U;
    }

    (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s casts a %s spell %s %s.",
                        engine_.units().capitalize_temp(cdef->name),
                        kSpells[spell_id - 1U].name,
                        kSpells[spell_id - 1U].prep,
                        tdef->name);
    engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);

    ce->spell_id = spell_id;
    if (kSpells[spell_id - 1U].cast_sfx == 0x39U) {
        engine_.events().on_sfx(static_cast<u8>(engine_.rand_range(2) + 0x39U), ce->x);
    } else {
        engine_.events().on_sfx(kSpells[spell_id - 1U].cast_sfx, ce->x);
    }

    if (kSpells[spell_id - 1U].fx_anim == 0U) {
        ce->proj_frame = 0xF5U;
        return 1U;
    }

    const AnimSpec *sp = ce->anim_spec();
    if (sp == nullptr) {
        engine_.fatal_error(0x42);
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
void SpellSystem::step_beam(i16 caster_idx, BattleEntityDrawCmd *cmd)
{
    BattleScene &battle = engine_.battle_mut();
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
        engine_.battle_sim().finish_attack(ce, static_cast<i16>(tgt_idx));
        ce->spell_id = 0U;
        ce->action_state = 0U;
    }
}

/* High-level Dwarf (lvl >= 16) / Halfling (lvl >= 9) half damage from spells. */
u8 SpellSystem::save_vs_spell_half(const DisplayEntity *ent)
{
    const UnitDef *udef = ent->unit_def;
    const Unit *unit = ent->unit;
    char name_buf[80];
    char msg_buf[120];

    if ((udef->char_class == 4 && unit->level >= 16U) ||
        (udef->char_class == 6 && unit->level >= 9U)) {
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from spells.",
                            engine_.units().capitalize_temp(BattleSim::format_unit_title(ent, name_buf)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        return 1U;
    }
    return 0U;
}

/* High-level Elf (lvl >= 14) / Halfling (lvl >= 15) half damage from breath in
 * classic mode; authentic BECMI Save vs. Breath (row[4], no WIS mod) in enhanced mode. */
u8 SpellSystem::save_vs_breath(const DisplayEntity *ent)
{
    const UnitDef *udef = ent->unit_def;
    const Unit *unit = ent->unit;
    char name_buf[80];
    char msg_buf[120];

    if (engine_.config().enhanced_combat != 0U) {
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
        const u8 target = row[4];
        if (static_cast<i16>(engine_.rand_range(20) + 1U) >= static_cast<i16>(target)) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from dragon breath.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(ent, name_buf)));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            return 1U;
        }
        return 0U;
    }

    if ((udef->char_class == 5 && unit->level >= 14U) ||
        (udef->char_class == 6 && unit->level >= 15U)) {
        (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from dragon breath.",
                            engine_.units().capitalize_temp(BattleSim::format_unit_title(ent, name_buf)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        return 1U;
    }
    return 0U;
}

/* Resolves all 15 spell effects (Lightning, Magic Missile, Charm, Fireball,
 * Hold, Sleep, Web, Finger of Death, Disintegrate, Flesh to Stone, Mass Charm). */
void SpellSystem::resolve_hit(DisplayEntity *atk, i16 def_idx)
{
    BattleScene &battle = engine_.battle_mut();
    const UnitDef *audef = atk->unit_def;
    const Unit *aunit = atk->unit;
    DisplayEntity *de = &battle.entities[def_idx];
    if (engine_.config().enhanced_combat != 0U && AbilitySystem::is_reviving(de)) {
        return;
    }
    const UnitDef *dudef = de->unit_def;
    const Unit *dunit = de->unit;
    const u8 spell = atk->spell_id;
    char buf_a[80];
    char buf_d[80];
    char msg_buf[160];

    if (spell == 1U) {
        const bool is_breath = (audef->flags3 & UDEF3_LIGHTNING_BREATH) != 0U;
        const i16 raw_bolt_dmg = is_breath
                                     ? static_cast<i16>(atk->cur_hp)
                                     : static_cast<i16>(engine_.kingdom().roll_dice(static_cast<i16>(aunit->level), 6));
        i16 dmg = raw_bolt_dmg;
        if (is_breath ? (save_vs_breath(de) != 0U) : (save_vs_spell_half(de) != 0U)) {
            dmg >>= 1;
        }
        if ((dudef->flags3 & UDEF3_LIGHTNING_BREATH) == 0U) {
            if (saving_throw(de, 3) != 0U) {
                dmg >>= 1;
            }
            engine_.battle_sim().apply_damage(atk, de, dmg);
            apply_spell_fx11(de, spell);
            if (engine_.config().enhanced_combat != 0U) {
                engine_.abilities().on_lightning_bolt_hit(atk, de, raw_bolt_dmg);
            }
        } else {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from lightning.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        }
    } else if (spell == 2U) {
        const i16 missiles = static_cast<i16>((aunit->level / 5U) * 2U + 1U);
        i16 dmg = static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(missiles, 6)) + missiles);
        if (save_vs_spell_half(de) != 0U) {
            dmg >>= 1;
        }
        engine_.battle_sim().apply_damage(atk, de, dmg);
        apply_spell_fx11(de, spell);
    } else if (spell == 10U) {
        if ((de->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::CharmImmune))) == 0U) {
            if (engine_.rand_range(3) == 0U && saving_throw(de, 3) == 0U) {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is charmed by %s.",
                                    engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)),
                                    BattleSim::format_unit_title(atk, buf_a));
                engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                engine_.battle_sim().dec_if_active(de);
                de->side = atk->side;
                de->status_flags |= to_raw(EntStatus::Charmed);
                engine_.events().on_sfx(0x1BU, de->x);
            } else {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s fails to charm %s.",
                                    engine_.units().capitalize_temp(BattleSim::format_unit_title(atk, buf_d)),
                                    BattleSim::format_unit_title(de, buf_a));
                engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                de->status_flags |= to_raw(EntStatus::CharmImmune);
            }
        }
    } else if (spell == 3U || spell == 5U) {
        if ((de->status_flags & to_raw(EntStatus::Charmed)) == 0U &&
            saving_throw(de, 3) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is charmed by %s.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)),
                                BattleSim::format_unit_title(atk, buf_a));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            engine_.battle_sim().dec_if_active(de);
            de->side = atk->side;
            de->status_flags |= to_raw(EntStatus::Charmed);
            engine_.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 4U) {
        engine_.events().on_sfx(0x4CU, de->x);
        if ((dudef->flags3 & UDEF3_FIRE_IMMUNE) == 0U) {
            engine_.events().on_spell_impact_delay(6U);
            i16 dmg = static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(static_cast<i16>(aunit->level), 6)) + 1);
            if (saving_throw(de, 3) != 0U) {
                dmg >>= 1;
            }
            if (save_vs_spell_half(de) != 0U) {
                dmg >>= 1;
            }
            if ((dudef->flags2 & UDEF2_FIRE_BREATH) != 0U) {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s takes half damage from fire.",
                                    engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)));
                engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                dmg >>= 1;
            }
            engine_.battle_sim().apply_damage(atk, de, dmg);
            de->fx_id = 10U;
            de->fx_frame = 0U;
            de->fx_spell_id = 0U;
            de->hit_flash = 3U;
        } else {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is immune to fire.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
        }
    } else if (spell == 6U) {
        if (de->is_flying == 0U && (de->status_flags & to_raw(EntStatus::Held)) == 0U &&
            saving_throw(de, 3) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is held by %s.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)),
                                BattleSim::format_unit_title(atk, buf_a));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            engine_.battle_sim().dec_if_active(de);
            de->status_flags |= to_raw(EntStatus::Held);
            de->fx_id = 16U;
            de->fx_frame = 0U;
            de->fx_spell_id = 0U;
            engine_.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 7U) {
        if (de->is_flying == 0U && (de->status_flags & to_raw(EntStatus::Asleep)) == 0U &&
            dunit->level < 5U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is put to sleep by %s.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)),
                                BattleSim::format_unit_title(atk, buf_a));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            engine_.battle_sim().dec_if_active(de);
            de->status_flags |= to_raw(EntStatus::Asleep);
            engine_.events().on_sfx(0x1BU, de->x);
            de->fx_id = 12U;
            de->fx_frame = 0U;
            de->fx_spell_id = 0U;
        }
    } else if (spell == 8U) {
        if (de->is_flying == 0U && (de->status_flags & to_raw(EntStatus::Webbed)) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is entangled in a web created by %s.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)),
                                BattleSim::format_unit_title(atk, buf_a));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            de->fx_flip = atk->beam_flip;
            de->fx_id = 13U;
            de->fx_frame = 5U;
            de->fx_spell_id = 0U;
            de->status_flags |= to_raw(EntStatus::Webbed);
            engine_.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 9U) {
        if ((de->status_flags & to_raw(EntStatus::Held)) == 0U &&
            saving_throw(de, 3) == 0U) {
            (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is held by %s.",
                                engine_.units().capitalize_temp(BattleSim::format_unit_title(de, buf_d)),
                                BattleSim::format_unit_title(atk, buf_a));
            engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
            engine_.battle_sim().dec_if_active(de);
            de->status_flags |= to_raw(EntStatus::Held);
            de->fx_id = 16U;
            de->fx_frame = 0U;
            de->fx_spell_id = 0U;
            engine_.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 11U) {
        if (saving_throw(de, 3) == 0U) {
            engine_.battle_sim().apply_damage(atk, de, static_cast<i16>(de->cur_hp), true);
            apply_spell_fx11(de, spell);
        }
    } else if (spell == 12U) {
        if (dunit->level < 8U && saving_throw(de, 3) == 0U) {
            engine_.battle_sim().apply_damage(atk, de, static_cast<i16>(de->cur_hp), true);
            apply_spell_fx11(de, spell);
        }
    } else if (spell == 13U) {
        if (saving_throw(de, 3) == 0U) {
            engine_.battle_sim().apply_damage(atk, de, static_cast<i16>(de->cur_hp), true);
            apply_spell_fx11(de, spell);
        }
    } else if (spell == 14U) {
        if (de->is_flying == 0U && saving_throw(de, 3) == 0U) {
            engine_.battle_sim().dec_if_active(de);
            de->status_flags |= to_raw(EntStatus::Stoned);
            engine_.events().on_sfx(0x1BU, de->x);
        }
    } else if (spell == 15U) {
        i16 rem_hd = 30;
        i16 cursor = 0;
        DisplayEntity *cur = de;

        do {
            if ((cur->status_flags & to_raw(EntStatus::Charmed)) == 0U &&
                saving_throw(cur, 3) == 0U) {
                (void)std::snprintf(msg_buf, sizeof(msg_buf), "%s is charmed by %s.",
                                    engine_.units().capitalize_temp(BattleSim::format_unit_title(cur, buf_d)),
                                    BattleSim::format_unit_title(atk, buf_a));
                engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, true);
                engine_.battle_sim().dec_if_active(cur);
                cur->side = atk->side;
                cur->status_flags |= to_raw(EntStatus::Charmed);
                engine_.events().on_sfx(0x1BU, cur->x);
            }
            do {
                cur = find_mass_target(atk, 14U, static_cast<u8>(rem_hd), &cursor);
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
DisplayEntity *SpellSystem::find_mass_target(const DisplayEntity *caster, u8 spell_idx, u8 max_hd, i16 *cursor)
{
    BattleScene &battle = engine_.battle_mut();

    while (*cursor < static_cast<i16>(battle.entity_count)) {
        const i16 idx = *cursor;
        DisplayEntity *te = &battle.entities[idx];
        const Unit *tunit = te->unit;
        const UnitDef *tdef = te->unit_def;
        if (tunit->level <= max_hd &&
            tdef->side != caster->side &&
            is_valid(caster, &kSpells[spell_idx], idx) != 0U) {
            (*cursor)++;
            return te;
        }
        (*cursor)++;
    }
    return nullptr;
}

/* Performs a D&D saving throw for display entity ent. */
u8 SpellSystem::saving_throw(const DisplayEntity *ent, i16 save_type)
{
    const Unit *unit = ent->unit;
    const UnitDef *udef = ent->unit_def;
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
    const WorldState &world = engine_.world();
    if (save_type == 3 && unit->region_idx < world.regions.size() &&
        world.regions[unit->region_idx] != nullptr) {
        target = static_cast<i8>(target - KingdomRules::wisdom_save_mod(world.regions[unit->region_idx]->abilities[2]));
    }
    return (static_cast<i16>(engine_.rand_range(20) + 1U) >= static_cast<i16>(target)) ? 1U : 0U;
}

/* Performs a D&D saving throw directly on a world unit record.
 * Preserves the original 1993 quirk setting reg->abilities[2] = 18 on save_type == 3. */
u8 SpellSystem::unit_saving_throw(const Unit *unit, u8 save_type)
{
    WorldState &world = engine_.world_mut();
    u8 lvl = unit->level;
    const u8 uid = unit->unit_type;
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
    if (save_type == 3U && unit->region_idx < world.regions.size() &&
        world.regions[unit->region_idx] != nullptr) {
        world.regions[unit->region_idx]->abilities[2] = 18U;
        target = static_cast<i8>(target - KingdomRules::wisdom_save_mod(world.regions[unit->region_idx]->abilities[2]));
    }
    return (static_cast<i16>(engine_.rand_range(20) + 1U) >= static_cast<i16>(target)) ? 1U : 0U;
}

/* Drains `levels` experience levels from a world unit; returns 1 if killed (lvl 0). */
u8 SpellSystem::drain_unit_levels(Unit *unit, u8 levels)
{
    u16 lost_hp = 0U;

    while (levels != 0U && unit->level != 0U) {
        lost_hp = static_cast<u16>(lost_hp + static_cast<u16>(engine_.units().roll_level_hp(unit)));
        unit->level--;
        levels--;
    }

    const u8 killed = (unit->level == 0U) ? 1U : 0U;
    if (killed != 0U) {
        unit->level = 1U;
    }

    if (lost_hp < static_cast<u16>(unit->max_hp)) {
        unit->max_hp = static_cast<u8>(unit->max_hp - static_cast<u8>(lost_hp));
    } else {
        unit->max_hp = 1U;
    }
    if (lost_hp < static_cast<u16>(unit->cur_hp)) {
        unit->cur_hp = static_cast<u8>(unit->cur_hp - static_cast<u8>(lost_hp));
    } else {
        unit->cur_hp = 1U;
    }
    if (unit->max_hp < unit->cur_hp) {
        unit->cur_hp = unit->max_hp;
    }

    u8 cls = static_cast<u8>(kUnitDefs[unit->unit_type].char_class);
    if (cls == 0xFFU) {
        cls = 0U;
    }
    unit->xp = kXpTables[cls][unit->level - 1U];
    return killed;
}

/* Applies undead energy drain to display entity def; kills if reduced to level 0. */
u8 SpellSystem::drain_levels(DisplayEntity *atk, DisplayEntity *def, i16 levels)
{
    BattleScene &battle = engine_.battle_mut();
    Unit *unit = def->unit;

    if (drain_unit_levels(unit, static_cast<u8>(levels)) != 0U) {
        engine_.battle_sim().kill_entity(atk, def);
        return 0U;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *oe = &battle.entities[i];
        if (oe->unit_idx == def->unit_idx) {
            if (unit->max_hp < oe->max_hp) {
                oe->max_hp = unit->max_hp;
            }
            if (oe->max_hp < oe->cur_hp) {
                oe->cur_hp = oe->max_hp;
            }
        }
    }
    engine_.events().on_sfx(0x1CU, def->x);
    return 1U;
}

} // namespace stronghold
