/*
 * spells.c: Spell casting, lightning/beam FX, saving throws & level drain.
 */
#include <stdlib.h>
#include <string.h>
#include "strong.hpp"
namespace stronghold {

/* D&D Rules Cyclopedia saving throw tables by class (level_max, 5 save categories) */
static const u8 s_save_fighter[][6] = {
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

static const u8 s_save_mage[][6] = {
    {   5, 13, 14, 13, 16, 15 },
    {  10, 11, 12, 11, 14, 12 },
    {  15,  9, 10,  9, 12,  9 },
    {  20,  7,  8,  7, 10,  6 },
    {  24,  5,  6,  5,  8,  5 },
    {  28,  4,  4,  4,  6,  3 },
    {  32,  3,  3,  3,  4,  2 },
    { 255,  2,  2,  2,  2,  2 }
};

static const u8 s_save_cleric[][6] = {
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

static const u8 s_save_thief[][6] = {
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

static const u8 s_save_dwarf[][6] = {
    {   3,  8, 10, 10, 11, 12 },
    {   6,  6,  7,  8, 10,  9 },
    {   9,  4,  5,  6,  7,  6 },
    { 255,  2,  3,  4,  4,  3 }
};

static const u8 s_save_elf[][6] = {
    {   3, 12, 13, 13, 15, 15 },
    {   6,  8, 10, 10, 11, 11 },
    {   9,  4,  7,  7,  7,  7 },
    { 255,  2,  4,  4,  3,  3 }
};

static const u8 s_save_halfling[][6] = {
    {   3,  8,  9, 10, 14, 12 },
    {   6,  5,  6,  7,  9,  8 },
    { 255,  2,  3,  4,  5,  4 }
};

static const u8 *const s_save_tables[7] = {
    &s_save_fighter[0][0],
    &s_save_mage[0][0],
    &s_save_cleric[0][0],
    &s_save_thief[0][0],
    &s_save_dwarf[0][0],
    &s_save_elf[0][0],
    &s_save_halfling[0][0]
};

/* Renders an animated jagged lightning bolt between (x1, y1) and (x2, y2). */
void spell_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
{
    static const i16 bolt_y[16] = { 0, -1, -2, -3, -1, 1, 3, 4, 2, 0, -1, 0, 1, 2, 1, 0 };
    i16 step_y, rem_y, sgn_y, err, x;
    u8 k;

    if (x2 < x1) {
        i16 tmp = x1;
        x1 = x2;
        x2 = tmp;
        tmp = y1;
        y1 = y2;
        y2 = tmp;
    }
    if (x1 < clip->x1) {
        x1 = clip->x1;
    }
    if (x2 > clip->x2) {
        x2 = clip->x2;
    }
    if (x1 > x2) {
        return;
    }

    if (x1 == x2) {
        step_y = 0;
        rem_y = 0;
    } else {
        step_y = (i16)((y2 - y1) / (x2 - x1));
        rem_y = (i16)abs((int)(y2 - y1) % (int)(x2 - x1));
    }
    sgn_y = geom_sign_i16((i16)(y2 - y1));
    err = (i16)((x2 - x1) >> 1);
    k = 0;

    for (x = x1; x <= x2; x++) {
        i16 yc = (i16)(y1 + bolt_y[(k + phase) & 0x0FU]);
        i16 yt = (i16)(yc - 1);
        i16 yb = (i16)(yc + 1);
        k++;

        if (yt >= clip->y1 && yt <= clip->y2) {
            clip->fb[(i32)yt * 320 + x] = 0x0C;
        }
        if (yc >= clip->y1 && yc <= clip->y2) {
            clip->fb[(i32)yc * 320 + x] = 0x0F;
        }
        if (yb >= clip->y1 && yb <= clip->y2) {
            clip->fb[(i32)yb * 320 + x] = 0x0C;
        }

        y1 = (i16)(y1 + step_y);
        err = (i16)(err + rem_y);
        if (err >= x2 - x1) {
            y1 = (i16)(y1 + sgn_y);
            err = (i16)(err - (x2 - x1));
        }
    }
}

/* Renders a speckled web/ray beam between (x1, y1) and (x2, y2). */
void spell_draw_web_beam(GameApp &app, i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
{
    static const u8 beam_top[16] = {  0,  0,  4, 12, 13, 13, 13, 13, 12,  4,  0,  0,  0,  0,  0,  0 };
    static const u8 beam_mid[16] = { 13, 13, 13, 13, 12,  4,  4, 12, 13, 13, 13, 13, 12,  4,  4, 12 };
    static const u8 beam_bot[16] = { 12,  4,  0,  0,  0,  0,  0,  0,  0,  0,  4, 12, 13, 13, 13, 13 };
    i16 step_y, rem_y, sgn_y, err, x;
    u8 k;

    if (x2 < x1) {
        i16 tmp = x1;
        x1 = x2;
        x2 = tmp;
        tmp = y1;
        y1 = y2;
        y2 = tmp;
    }
    if (x1 < clip->x1) {
        x1 = clip->x1;
    }
    if (x2 > clip->x2) {
        x2 = clip->x2;
    }
    if (x1 > x2) {
        return;
    }

    if (x1 == x2) {
        step_y = 0;
        rem_y = 0;
    } else {
        step_y = (i16)((y2 - y1) / (x2 - x1));
        rem_y = (i16)abs((int)(y2 - y1) % (int)(x2 - x1));
    }
    sgn_y = geom_sign_i16((i16)(y2 - y1));
    err = (i16)((x2 - x1) >> 1);
    k = phase;

    for (x = x1; x <= x2; x++) {
        i16 yt = (i16)(y1 - 1);
        i16 yb = (i16)(y1 + 1);
        k = (u8)((k + 1U) & 0x0FU);

        if (yt >= clip->y1 && yt <= clip->y2 &&
            beam_top[k] != 0 && app.hud.visual_rng.range(3U) == 0) {
            clip->fb[(i32)yt * 320 + x] = beam_top[k];
        }
        if (y1 >= clip->y1 && y1 <= clip->y2 &&
            beam_mid[k] != 0 && app.hud.visual_rng.range(3U) == 0) {
            clip->fb[(i32)y1 * 320 + x] = beam_mid[k];
        }
        if (yb >= clip->y1 && yb <= clip->y2 &&
            beam_bot[k] != 0 && app.hud.visual_rng.range(3U) == 0) {
            clip->fb[(i32)yb * 320 + x] = beam_bot[k];
        }

        y1 = (i16)(y1 + step_y);
        err = (i16)(err + rem_y);
        if (err >= x2 - x1) {
            y1 = (i16)(y1 + sgn_y);
            err = (i16)(err - (x2 - x1));
        }
    }
}

/* Quick eligibility check whether caster has any castable spells vs target_idx. */
u8 spell_can_cast_at(GameApp &app, void *caster, i16 target_idx)
{
    DisplayEntity *ce = (DisplayEntity *)caster;
    const UnitDef *cdef = ce->unit_def;
    Unit *cunit = ce->unit;
    const UnitDef *tdef = app.battle.entities[target_idx].unit_def;
    u16 cflags = cdef->flags1;

    if ((cflags & UDEF1_MAGE) != 0) {
        if ((tdef->flags2 & UDEF2_MISSILE_IMMUNE) == 0 || cunit->level >= 3) {
            return 1;
        }
        return 0;
    }

    if ((cflags & UDEF1_CLERIC) != 0) {
        if ((tdef->flags1 & UDEF1_HUMANOID) != 0 && cunit->level >= 4) {
            return 1;
        }
        if (cunit->level >= 10) {
            return 1;
        }
    }

    if ((cflags & UDEF1_CHARM_CASTER) != 0 && (tdef->flags1 & UDEF1_HUMANOID) != 0) {
        return 1;
    }
    return 0;
}

/* Rolls 1..40 against a lord's ability score (default 6 if unaffiliated). */
u8 spell_roll_cast_stat(GameApp &app, void *ent, u8 stat_idx)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    Unit *unit = e->unit;
    u8 reg_idx = unit->region_idx;
    u8 stat_val = (reg_idx == 0xFFU) ? 6 : app.world.regions[reg_idx]->abilities[stat_idx];

    return (u8)((u16)stat_val >= (u16)(app.engine.rand_range(40) + 1U));
}

/* Checks caster class/level, target immunities/flags, and spell probability. */
u8 spell_is_valid(GameApp &app, void *caster, const SpellDef *sp, i16 target_idx)
{
    static const u8 mage_lvl[10]   = { 0, 1, 3, 5, 7, 9, 11, 15, 18, 21 };
    static const u8 cleric_lvl[12] = { 0, 2, 4, 6, 8, 10, 12, 17, 17, 17, 17, 0 };
    DisplayEntity *ce = (DisplayEntity *)caster;
    const UnitDef *cdef = ce->unit_def;
    Unit *cunit = ce->unit;
    DisplayEntity *te = &app.battle.entities[target_idx];
    const UnitDef *tdef = te->unit_def;
    Unit *tunit = te->unit;
    u16 cflags = cdef->flags1;
    u16 req;

    if (sp->caster_type == 0) {
        if ((cflags & UDEF1_MAGE) == 0) {
            return 0;
        }
        if (cunit->level < mage_lvl[sp->spell_level]) {
            return 0;
        }
    } else if (sp->caster_type == 1) {
        if ((cflags & UDEF1_CLERIC) == 0) {
            return 0;
        }
        if (cunit->level < cleric_lvl[sp->spell_level]) {
            return 0;
        }
    } else if (sp->caster_type == 2) {
        if ((cflags & UDEF1_CHARM_CASTER) == 0) {
            return 0;
        }
    }

    if ((tdef->flags1 & sp->forbid_flags1) != 0) {
        return 0;
    }
    if ((tdef->flags2 & sp->forbid_flags2) != 0) {
        return 0;
    }
    if ((tdef->flags3 & sp->forbid_flags3) != 0) {
        return 0;
    }
    if ((te->status_flags & sp->forbid_ent_status) != 0) {
        return 0;
    }
    if ((tunit->status_flags & (u16)sp->forbid_unit_status) != 0) {
        return 0;
    }

    req = sp->req_flags1;
    if (req != 0 && (tdef->flags1 & req) == 0) {
        return 0;
    }
    req = sp->req_flags2;
    if (req != 0 && (tdef->flags2 & req) == 0) {
        return 0;
    }
    req = sp->req_flags3;
    if (req != 0 && (tdef->flags3 & req) == 0) {
        return 0;
    }
    req = sp->req_ent_status;
    if (req != 0 && (te->status_flags & req) == 0) {
        return 0;
    }
    if (sp->req_unit_status != 0 && (tunit->status_flags & (u16)sp->req_unit_status) == 0) {
        return 0;
    }
    if (sp->ground_only != 0 && te->is_flying != 0) {
        return 0;
    }
    if (tunit->level >= sp->max_target_lvl) {
        return 0;
    }
    if (sp->cast_chance < 100 && (u8)app.engine.rand_range(100) >= sp->cast_chance) {
        return 0;
    }
    return 1;
}

u8 spell_level_cast_check(GameApp &app, u8 level, u8 min_lvl)
{
    if (level < min_lvl) {
        return 0;
    }
    if (level == min_lvl) {
        return (u8)(app.engine.rand_range(8) == 0);
    }
    return 1;
}

/* Decides whether a spellcasting entity casts a spell instead of melee. */
u8 spell_should_cast(GameApp &app, void *caster, i16 target_idx)
{
    DisplayEntity *ce = (DisplayEntity *)caster;
    const UnitDef *cdef = ce->unit_def;
    Unit *cunit = ce->unit;
    DisplayEntity *te = &app.battle.entities[target_idx];
    const UnitDef *tdef = te->unit_def;
    u16 cflags = cdef->flags1;

    if ((cflags & UDEF1_MAGE) != 0) {
        if (!spell_level_cast_check(app, cunit->level, 1)) {
            return 0;
        }
        if ((tdef->flags2 & UDEF2_MISSILE_IMMUNE) == 0 || cunit->level >= 3) {
            return spell_roll_cast_stat(app, caster, 1);
        }
        return 0;
    }

    if ((cflags & UDEF1_CLERIC) != 0) {
        u8 min_lvl;
        if (spell_is_valid(app, caster, &kSpells[8], target_idx)) {
            min_lvl = 4;
        } else if (spell_is_valid(app, caster, &kSpells[10], target_idx)) {
            min_lvl = 10;
        } else {
            return 0;
        }
        if (!spell_level_cast_check(app, cunit->level, min_lvl)) {
            return 0;
        }
        return spell_roll_cast_stat(app, caster, 2);
    }

    if ((cflags & UDEF1_CHARM_CASTER) != 0 &&
        spell_roll_cast_stat(app, caster, 5) &&
        (te->status_flags & (to_raw(EntStatus::MindAffected) | to_raw(EntStatus::CharmImmune))) == 0 &&
        (tdef->flags3 & UDEF3_MIND_IMMUNE) == 0 &&
        (tdef->flags1 & UDEF1_HUMANOID) != 0) {
        return 1;
    }
    return 0;
}

/* Collects all valid spells (1..15) for caster vs its target and picks one. */
u8 spell_pick(GameApp &app, void *caster)
{
    DisplayEntity *ce = (DisplayEntity *)caster;
    u8 valid[16];
    u8 count = 0;
    u8 i;

    if ((i8)ce->target_idx == -1) {
        return 0;
    }

    memset(valid, 0, 15);
    for (i = 0; i < 15; i++) {
        if (spell_is_valid(app, caster, &kSpells[i], (i16)ce->target_idx)) {
            valid[count++] = (u8)(i + 1U);
        }
    }
    if (count == 0) {
        return 0;
    }
    return valid[app.engine.rand_range((i16)count)];
}

/* Picks and launches a spell for entity caster_idx. */
u8 spell_begin_cast(GameApp &app, i16 caster_idx)
{
    DisplayEntity *ce = &app.battle.entities[caster_idx];
    const UnitDef *cdef = ce->unit_def;
    DisplayEntity *te;
    const UnitDef *tdef;
    u8 spell_id;
    char msg_buf[151];

    if ((cdef->flags1 & (UDEF1_CLERIC | UDEF1_MAGE | UDEF1_CHARM_CASTER)) == 0) {
        return 0;
    }
    if ((i8)ce->proj_frame != -1) {
        return 0;
    }

    te = &app.battle.entities[ce->target_idx];
    tdef = te->unit_def;

    if ((cdef->flags1 & UDEF1_PREFER_BOW) != 0 &&
        (tdef->flags2 & UDEF2_MISSILE_IMMUNE) == 0 &&
        ((tdef->flags2 & UDEF2_REQ_MAGIC_WPN) == 0 ||
         ent_get_weapon_bonus(ce) > 0) &&
        app.engine.rand_range(2) == 0) {
        return 0;
    }

    spell_id = spell_pick(app, ce);
    if (spell_id == 0) {
        ent_reset_anim(app.engine, ce);
        return 0;
    }

    msg_show_modal(app, 
        AssetStore::sprintf(msg_buf, "%s casts a %s spell %s %s.",
                           unit_capitalize_temp(app.engine, cdef->name),
                           kSpells[spell_id - 1].name,
                           kSpells[spell_id - 1].prep,
                           tdef->name),
        app.hud.combat_msg_fb);

    ce->spell_id = spell_id;
    if (kSpells[spell_id - 1].cast_sfx == 0x39U) {
        u16 pan = (u16)AudioEngine::screen_x_to_pan(ce->x);
        app.play_sfx((u8)(app.engine.rand_range(2) + 0x39U), 0, pan);
    } else {
        u16 pan = (u16)AudioEngine::screen_x_to_pan(ce->x);
        app.play_sfx(kSpells[spell_id - 1].cast_sfx, 0, pan);
    }

    if (kSpells[spell_id - 1].fx_anim == 0) {
        ce->proj_frame = 0xF5;
        return 1;
    } else {
        const AnimSpec *sp = ce->anim_spec();
        if (sp == NULL) {
            app.fatal_error(0x42);
            return 0;
        }
        ce->proj_frame = 0;
        ce->proj_y = (u8)((u8)sp->proj_off_y + (u8)ce->screen_y);
        if (ce->facing == 0) {
            ce->proj_x = (i16)(ce->screen_x + sp->proj_off_x);
        } else {
            ce->proj_x = (i16)(ce->screen_x - sp->proj_off_x);
        }
        ce->proj_facing = ce->facing;
        return 1;
    }
}

/* Steps instant-beam spell animations (Lightning Bolt = 1, Web = 8). */
void spell_step_beam(GameApp &app, i16 caster_idx, RectBuf *clip)
{
    DisplayEntity *ce = &app.battle.entities[caster_idx];
    u8 tgt_idx = ce->target_idx;
    DisplayEntity *te;
    const AnimSpec *sp;
    const AnimSpec *tspr;
    i16 sx;

    if (ce->state != 0 || (i8)tgt_idx == -1 || (i8)ce->proj_frame == -1) {
        ce->proj_frame = 0xFF;
        ce->spell_id = 0;
        return;
    }

    te = &app.battle.entities[tgt_idx];
    sp = (ce->is_flying == 0) ? unit_anim_spec(ce->unit_def, 3) : unit_anim_spec(ce->unit_def, 4);

    if (ce->facing == 0) {
        sx = (i16)(ce->screen_x + sp->proj_off_x);
        if ((u16)te->screen_x <= (u16)sx) {
            ce->proj_frame = 0xFF;
            ce->spell_id = 0;
            return;
        }
    } else {
        sx = (i16)(ce->screen_x - sp->proj_off_x);
        if ((u16)sx <= (u16)te->screen_x) {
            ce->proj_frame = 0xFF;
            ce->spell_id = 0;
            return;
        }
    }

    if (te->screen_y == 0 && te->screen_x == 0) {
        return;
    }
    tspr = te->anim_spec();

    if (ce->spell_id == 1) {
        if (ce->proj_frame < 0xFCU) {
            spell_draw_lightning(sx, (i16)(sp->proj_off_y + ce->screen_y),
                                 te->screen_x,
                                 (i16)(te->screen_y - (tspr->anchor_y >> 1)),
                                 clip, ce->proj_frame);
        }
        sprite_blit(app, app.assets.spell_bolts[ce->proj_frame & 3U],
                   te->screen_x,
                   (i16)(te->screen_y - (tspr->anchor_y >> 1)),
                   clip, 16, 0);
    } else {
        i16 tx;
        if ((u16)sx < (u16)te->screen_x) {
            ce->beam_flip = 0;
            tx = (i16)(te->screen_x - 8);
        } else {
            ce->beam_flip = 1;
            tx = (i16)(te->screen_x + 8);
        }
        if (ce->proj_frame < 0xFBU) {
            spell_draw_web_beam(app, sx, (i16)(sp->proj_off_y + ce->screen_y),
                                tx, (i16)(te->screen_y - 6),
                                clip, (u8)(ce->proj_frame << 1));
        }
        if (ce->proj_frame >= 0xF9U) {
            u8 *fr = (u8 *)app.assets.get_frame(app.assets.fx_anim_table->frames[13],
                                           (u8)(ce->proj_frame + 7U));
            sprite_blit(app, fr + 6, te->screen_x, te->screen_y,
                       clip, 16, (char)ce->beam_flip);
        }
    }

    ce->proj_frame++;
    ce->action_state = 2;
    if (ce->proj_frame == 0xFFU) {
        combat_finish_attack(app, ce, (i16)tgt_idx);
        ce->spell_id = 0;
        ce->action_state = 0;
    }
}

/* High-level Dwarf (lvl >= 16) / Halfling (lvl >= 9) half damage from spells. */
u8 spell_save_vs_spell_half(GameApp &app, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const UnitDef *udef = e->unit_def;
    Unit *unit = e->unit;
    char name_buf[80];
    char msg_buf[120];

    if ((udef->char_class == 4 && unit->level >= 16) ||
        (udef->char_class == 6 && unit->level >= 9)) {
        msg_show_modal(app, 
            AssetStore::sprintf(msg_buf, "%s takes half damage from spells.",
                               unit_capitalize_temp(app.engine, ent_format_unit_title(ent, name_buf))),
            app.hud.combat_msg_fb);
        return 1;
    }
    return 0;
}

/* High-level Elf (lvl >= 14) / Halfling (lvl >= 15) half damage from breath. */
u8 spell_save_vs_breath(GameApp &app, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const UnitDef *udef = e->unit_def;
    Unit *unit = e->unit;
    char name_buf[80];
    char msg_buf[120];

    if ((udef->char_class == 5 && unit->level >= 14) ||
        (udef->char_class == 6 && unit->level >= 15)) {
        msg_show_modal(app, 
            AssetStore::sprintf(msg_buf, "%s takes half damage from dragon breath.",
                               unit_capitalize_temp(app.engine, ent_format_unit_title(ent, name_buf))),
            app.hud.combat_msg_fb);
        return 1;
    }
    return 0;
}

/* Resolves all 15 spell effects (Lightning, Magic Missile, Charm, Fireball,
 * Hold, Sleep, Web, Finger of Death, Disintegrate, Flesh to Stone, Mass Charm). */
void spell_resolve_hit(GameApp &app, void *atk, i16 def_idx)
{
    DisplayEntity *ae = (DisplayEntity *)atk;
    const UnitDef *audef = ae->unit_def;
    Unit *aunit = ae->unit;
    DisplayEntity *de = &app.battle.entities[def_idx];
    const UnitDef *dudef = de->unit_def;
    Unit *dunit = de->unit;
    u8 spell = ae->spell_id;
    char buf_a[80];
    char buf_d[80];
    char msg_buf[120];

    if (spell == 1) {
        i16 dmg;
        if ((audef->flags3 & UDEF3_LIGHTNING_BREATH) == 0) {
            dmg = (i16)lord_roll_dice(app.engine, (i16)aunit->level, 6);
            if (spell_save_vs_spell_half(app, de)) {
                dmg >>= 1;
            }
        } else {
            dmg = (i16)ae->cur_hp;
            if (spell_save_vs_breath(app, de)) {
                dmg >>= 1;
            }
        }
        if ((dudef->flags3 & UDEF3_LIGHTNING_BREATH) == 0) {
            if (spell_saving_throw(app, de, 3)) {
                dmg >>= 1;
            }
            combat_apply_damage(app, atk, de, dmg);
            de->fx_id = 11;
            de->fx_frame = 0;
        } else {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s takes half damage from lightning.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d))),
                app.hud.combat_msg_fb);
        }
    } else if (spell == 2) {
        i16 missiles = (i16)((aunit->level / 5) * 2 + 1);
        i16 dmg = (i16)((i16)lord_roll_dice(app.engine, missiles, 6) + missiles);
        if (spell_save_vs_spell_half(app, de)) {
            dmg >>= 1;
        }
        combat_apply_damage(app, atk, de, dmg);
        de->fx_id = 11;
        de->fx_frame = 0;
    } else if (spell == 10) {
        if ((de->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::CharmImmune))) == 0) {
            if (app.engine.rand_range(3) == 0 && !spell_saving_throw(app, de, 3)) {
                msg_show_modal(app, 
                    AssetStore::sprintf(msg_buf, "%s is charmed by %s.",
                                       unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d)),
                                       ent_format_unit_title(atk, buf_a)),
                    app.hud.combat_msg_fb);
                combat_dec_if_active(app, de);
                de->side = ae->side;
                de->status_flags |= to_raw(EntStatus::Charmed);
                app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
            } else {
                msg_show_modal(app, 
                    AssetStore::sprintf(msg_buf, "%s fails to charm %s.",
                                       unit_capitalize_temp(app.engine, ent_format_unit_title(atk, buf_d)),
                                       ent_format_unit_title(de, buf_a)),
                    app.hud.combat_msg_fb);
                de->status_flags |= to_raw(EntStatus::CharmImmune);
            }
        }
    } else if (spell == 3 || spell == 5) {
        if ((de->status_flags & to_raw(EntStatus::Charmed)) == 0 && !spell_saving_throw(app, de, 3)) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s is charmed by %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d)),
                                   ent_format_unit_title(atk, buf_a)),
                app.hud.combat_msg_fb);
            de->side = ae->side;
            combat_dec_if_active(app, de);
            de->status_flags |= to_raw(EntStatus::Charmed);
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
        }
    } else if (spell == 4) {
        app.play_sfx(0x4C, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
        if ((dudef->flags3 & UDEF3_FIRE_IMMUNE) == 0) {
            i16 dmg;
            menu_step_time(app, 6);
            dmg = (i16)((i16)lord_roll_dice(app.engine, (i16)aunit->level, 6) + 1);
            if (spell_saving_throw(app, de, 3)) {
                dmg >>= 1;
            }
            if (spell_save_vs_spell_half(app, de)) {
                dmg >>= 1;
            }
            if ((dudef->flags2 & UDEF2_FIRE_BREATH) != 0) {
                msg_show_modal(app, 
                    AssetStore::sprintf(msg_buf, "%s takes half damage from fire.",
                                       unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d))),
                    app.hud.combat_msg_fb);
                dmg >>= 1;
            }
            combat_apply_damage(app, atk, de, dmg);
            de->fx_id = 10;
            de->fx_frame = 0;
        } else {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s is immune to fire.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d))),
                app.hud.combat_msg_fb);
        }
    } else if (spell == 6) {
        if (de->is_flying == 0 && (de->status_flags & to_raw(EntStatus::Held)) == 0 &&
            !spell_saving_throw(app, de, 3)) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s is held by %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d)),
                                   ent_format_unit_title(atk, buf_a)),
                app.hud.combat_msg_fb);
            combat_dec_if_active(app, de);
            de->status_flags |= to_raw(EntStatus::Held);
            de->fx_id = 16;
            de->fx_frame = 0;
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
        }
    } else if (spell == 7) {
        if (de->is_flying == 0 && (de->status_flags & to_raw(EntStatus::Asleep)) == 0 &&
            dunit->level < 5) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s is put to sleep by %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d)),
                                   ent_format_unit_title(atk, buf_a)),
                app.hud.combat_msg_fb);
            combat_dec_if_active(app, de);
            de->status_flags |= to_raw(EntStatus::Asleep);
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
            de->fx_id = 12;
            de->fx_frame = 0;
        }
    } else if (spell == 8) {
        if (de->is_flying == 0 && (de->status_flags & to_raw(EntStatus::Webbed)) == 0) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s is entangled in a web created by %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d)),
                                   ent_format_unit_title(atk, buf_a)),
                app.hud.combat_msg_fb);
            de->fx_flip = ae->beam_flip;
            de->fx_id = 13;
            de->fx_frame = 5;
            de->status_flags |= to_raw(EntStatus::Webbed);
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
        }
    } else if (spell == 9) {
        if ((de->status_flags & to_raw(EntStatus::Held)) == 0 && !spell_saving_throw(app, de, 3)) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s is held by %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(de, buf_d)),
                                   ent_format_unit_title(atk, buf_a)),
                app.hud.combat_msg_fb);
            combat_dec_if_active(app, de);
            de->status_flags |= to_raw(EntStatus::Held);
            de->fx_id = 16;
            de->fx_frame = 0;
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
        }
    } else if (spell == 11) {
        if (!spell_saving_throw(app, de, 3)) {
            combat_apply_damage(app, atk, de, (i16)de->cur_hp);
            de->fx_id = 11;
            de->fx_frame = 0;
        }
    } else if (spell == 12) {
        if (dunit->level < 8 && !spell_saving_throw(app, de, 3)) {
            combat_apply_damage(app, atk, de, (i16)de->cur_hp);
            de->fx_id = 11;
            de->fx_frame = 0;
        }
    } else if (spell == 13) {
        if (!spell_saving_throw(app, de, 3)) {
            combat_apply_damage(app, atk, de, (i16)de->cur_hp);
            de->fx_id = 11;
            de->fx_frame = 0;
        }
    } else if (spell == 14) {
        if (de->is_flying == 0 && !spell_saving_throw(app, de, 3)) {
            combat_dec_if_active(app, de);
            de->status_flags |= to_raw(EntStatus::Stoned);
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
        }
    } else if (spell == 15) {
        i16 rem_hd = 30;
        i16 cursor = 0;
        DisplayEntity *cur = de;

        do {
            if ((cur->status_flags & to_raw(EntStatus::Charmed)) == 0 &&
                !spell_saving_throw(app, cur, 3)) {
                msg_show_modal(app, 
                    AssetStore::sprintf(msg_buf, "%s is charmed by %s.",
                                       unit_capitalize_temp(app.engine, ent_format_unit_title(cur, buf_d)),
                                       ent_format_unit_title(atk, buf_a)),
                    app.hud.combat_msg_fb);
                combat_dec_if_active(app, cur);
                cur->side = ae->side;
                cur->status_flags |= to_raw(EntStatus::Charmed);
                app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(cur->x));
            }
            do {
                cur = (DisplayEntity *)spell_find_mass_target(app, atk, 14, (u8)rem_hd, &cursor);
                if (cur == NULL) {
                    break;
                }
            } while (cursor == def_idx);
            if (cur == NULL) {
                break;
            }
            rem_hd = (i16)(rem_hd - (i16)cur->unit->level);
        } while (rem_hd > 0);
    }
}

/* Iterates display entities matching Mass Charm HD budget & spell validity. */
void *spell_find_mass_target(GameApp &app, void *caster, u8 spell_idx, u8 max_hd, i16 *cursor)
{
    DisplayEntity *ce = (DisplayEntity *)caster;

    while (*cursor < (i16)app.battle.entity_count) {
        i16 idx = *cursor;
        DisplayEntity *te = &app.battle.entities[idx];
        Unit *tunit = te->unit;
        const UnitDef *tdef = te->unit_def;
        if (tunit->level <= max_hd &&
            tdef->side != ce->side &&
            spell_is_valid(app, caster, &kSpells[spell_idx], idx)) {
            (*cursor)++;
            return te;
        }
        (*cursor)++;
    }
    return NULL;
}

/* Performs a D&D saving throw for display entity ent. */
u8 spell_saving_throw(GameApp &app, void *ent, i16 save_type)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    Unit *unit = e->unit;
    const UnitDef *udef = e->unit_def;
    u8 lvl = unit->level;
    u8 cls = (u8)udef->char_class;
    const u8 *row;
    i8 target;

    if (cls == 0xFFU) {
        cls = 0;
        if (udef->monster_tier < 4) {
            lvl >>= 1;
        }
    }

    row = s_save_tables[cls];
    while (*row != 0xFFU && *row < lvl) {
        row += 6;
    }

    target = (i8)row[save_type + 1];
    if (save_type == 3 && unit->region_idx != 0xFFU) {
        target = (i8)(target - lord_wisdom_save_mod(app.world.regions[unit->region_idx]->abilities[2]));
    }
    return (u8)((i16)(app.engine.rand_range(20) + 1U) >= (i16)target);
}

/* Performs a D&D saving throw directly on a world unit record.
 * Preserves the original 1993 quirk setting reg->abilities[2] = 18 on save_type == 3. */
u8 spell_unit_saving_throw(GameApp &app, void *unit, u8 save_type)
{
    Unit *u = (Unit *)unit;
    u8 lvl = u->level;
    u8 uid = u->unit_type;
    u8 cls = (u8)kUnitDefs[uid].char_class;
    const u8 *row;
    i8 target;

    if (cls == 0xFFU) {
        cls = 0;
        if (kUnitDefs[uid].monster_tier < 4) {
            lvl >>= 1;
        }
    }

    row = s_save_tables[cls];
    while (*row != 0xFFU && *row < lvl) {
        row += 6;
    }

    target = (i8)row[save_type + 1];
    if (save_type == 3 && u->region_idx != 0xFFU) {
        app.world.regions[u->region_idx]->abilities[2] = 18;
        target = (i8)(target - lord_wisdom_save_mod(app.world.regions[u->region_idx]->abilities[2]));
    }
    return (u8)((i16)(app.engine.rand_range(20) + 1U) >= (i16)target);
}

/* Drains `levels` experience levels from a world unit; returns 1 if killed (lvl 0). */
u8 spell_drain_unit_levels(GameApp &app, void *unit, u8 levels)
{
    Unit *u = (Unit *)unit;
    u16 lost_hp = 0;
    u8 killed;
    u8 cls;

    while (levels != 0 && u->level != 0) {
        lost_hp = (u16)(lost_hp + (u16)unit_roll_level_hp(app.engine, u));
        u->level--;
        levels--;
    }

    killed = (u8)(u->level == 0);
    if (killed) {
        u->level = 1;
    }

    if (lost_hp < (u16)u->max_hp) {
        u->max_hp = (u8)(u->max_hp - (u8)lost_hp);
    } else {
        u->max_hp = 1;
    }
    if (lost_hp < (u16)u->cur_hp) {
        u->cur_hp = (u8)(u->cur_hp - (u8)lost_hp);
    } else {
        u->cur_hp = 1;
    }
    if (u->max_hp < u->cur_hp) {
        u->cur_hp = u->max_hp;
    }

    cls = (u8)kUnitDefs[u->unit_type].char_class;
    if (cls == 0xFFU) {
        cls = 0;
    }
    u->xp = kXpTables[cls][u->level - 1];
    return killed;
}

/* Applies undead energy drain to display entity def; kills if reduced to level 0. */
u8 spell_drain_levels(GameApp &app, void *atk, void *def, i16 levels)
{
    DisplayEntity *de = (DisplayEntity *)def;
    Unit *unit = de->unit;
    i16 i;

    if (spell_drain_unit_levels(app, unit, (u8)levels)) {
        combat_kill_entity(app, atk, def);
        return 0;
    }

    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        DisplayEntity *oe = &app.battle.entities[i];
        if (oe->unit_idx == de->unit_idx) {
            if (unit->max_hp < oe->max_hp) {
                oe->max_hp = unit->max_hp;
            }
            if (oe->max_hp < oe->cur_hp) {
                oe->cur_hp = oe->max_hp;
            }
        }
    }
    app.play_sfx(0x1C, 0, (u16)AudioEngine::screen_x_to_pan(de->x));
    return 1;
}

} // namespace stronghold
