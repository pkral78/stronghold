/*
 * OVR_27: Spell casting, lightning/beam FX, saving throws & level drain
 */
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define REG_PTR(i)   ((u8 *)g_temp_allocs[(i)])

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static void write_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

static u16 udef_w3c(const UnitDef *d) { return read_u16_le(d->extra + 0x10); }
static u16 udef_w3e(const UnitDef *d) { return read_u16_le(d->extra + 0x12); }
static u16 udef_w40(const UnitDef *d) { return read_u16_le(d->extra + 0x14); }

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
void ovr27_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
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
    sgn_y = ovr07_sign((i16)(y2 - y1));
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
void ovr27_draw_web_beam(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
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
    sgn_y = ovr07_sign((i16)(y2 - y1));
    err = (i16)((x2 - x1) >> 1);
    k = phase;

    for (x = x1; x <= x2; x++) {
        i16 yt = (i16)(y1 - 1);
        i16 yb = (i16)(y1 + 1);
        k = (u8)((k + 1U) & 0x0FU);

        if (yt >= clip->y1 && yt <= clip->y2 &&
            beam_top[k] != 0 && ovr17_rand_range(3) == 0) {
            clip->fb[(i32)yt * 320 + x] = beam_top[k];
        }
        if (y1 >= clip->y1 && y1 <= clip->y2 &&
            beam_mid[k] != 0 && ovr17_rand_range(3) == 0) {
            clip->fb[(i32)y1 * 320 + x] = beam_mid[k];
        }
        if (yb >= clip->y1 && yb <= clip->y2 &&
            beam_bot[k] != 0 && ovr17_rand_range(3) == 0) {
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
u8 ovr27_can_cast_at(void *caster, i16 target_idx)
{
    DisplayEntity *ce = (DisplayEntity *)caster;
    UnitDef *cdef = ce->unit_def;
    u8 *cunit = ce->unit;
    UnitDef *tdef = g_entities[target_idx].unit_def;
    u16 cflags = udef_w3c(cdef);

    if ((cflags & 0x0002U) != 0) {
        if ((udef_w3e(tdef) & 0x0010U) == 0 || cunit[0x0F] >= 3) {
            return 1;
        }
        return 0;
    }

    if ((cflags & 0x0001U) != 0) {
        if ((udef_w3c(tdef) & 0x0004U) != 0 && cunit[0x0F] >= 4) {
            return 1;
        }
        if (cunit[0x0F] >= 10) {
            return 1;
        }
    }

    if ((cflags & 0x0800U) != 0 && (udef_w3c(tdef) & 0x0004U) != 0) {
        return 1;
    }
    return 0;
}

/* Rolls 1..40 against a lord's ability score (default 6 if unaffiliated). */
u8 ovr27_roll_cast_stat(void *ent, u8 stat_idx)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *unit = e->unit;
    u8 reg_idx = unit[0x1A];
    u8 stat_val = (reg_idx == 0xFFU) ? 6 : REG_PTR(reg_idx)[0x29 + stat_idx];

    return (u8)((u16)stat_val >= (u16)(ovr17_rand_range(40) + 1U));
}

/* Checks caster class/level, target immunities/flags, and spell probability. */
u8 ovr27_spell_valid(void *caster, SpellDef *sp, i16 target_idx)
{
    static const u8 mage_lvl[10]   = { 0, 1, 3, 5, 7, 9, 11, 15, 18, 21 };
    static const u8 cleric_lvl[12] = { 0, 2, 4, 6, 8, 10, 12, 17, 17, 17, 17, 0 };
    DisplayEntity *ce = (DisplayEntity *)caster;
    UnitDef *cdef = ce->unit_def;
    u8 *cunit = ce->unit;
    DisplayEntity *te = &g_entities[target_idx];
    UnitDef *tdef = te->unit_def;
    u8 *tunit = te->unit;
    u16 cflags = udef_w3c(cdef);
    u16 req;

    if (sp->props[0] == 0) {
        if ((cflags & 0x0002U) == 0) {
            return 0;
        }
        if (cunit[0x0F] < mage_lvl[sp->props[1]]) {
            return 0;
        }
    } else if (sp->props[0] == 1) {
        if ((cflags & 0x0001U) == 0) {
            return 0;
        }
        if (cunit[0x0F] < cleric_lvl[sp->props[1]]) {
            return 0;
        }
    } else if (sp->props[0] == 2) {
        if ((cflags & 0x0800U) == 0) {
            return 0;
        }
    }

    if ((udef_w3c(tdef) & read_u16_le(&sp->props[13])) != 0) {
        return 0;
    }
    if ((udef_w3e(tdef) & read_u16_le(&sp->props[17])) != 0) {
        return 0;
    }
    if ((udef_w40(tdef) & read_u16_le(&sp->props[21])) != 0) {
        return 0;
    }
    if ((te->status_flags & read_u16_le(&sp->props[7])) != 0) {
        return 0;
    }
    if ((read_u16_le(tunit + 0x14) & (u16)sp->props[11]) != 0) {
        return 0;
    }

    req = read_u16_le(&sp->props[15]);
    if (req != 0 && (udef_w3c(tdef) & req) == 0) {
        return 0;
    }
    req = read_u16_le(&sp->props[19]);
    if (req != 0 && (udef_w3e(tdef) & req) == 0) {
        return 0;
    }
    req = read_u16_le(&sp->props[23]);
    if (req != 0 && (udef_w40(tdef) & req) == 0) {
        return 0;
    }
    req = read_u16_le(&sp->props[9]);
    if (req != 0 && (te->status_flags & req) == 0) {
        return 0;
    }
    if (sp->props[12] != 0 && (read_u16_le(tunit + 0x14) & (u16)sp->props[12]) == 0) {
        return 0;
    }
    if (sp->props[4] != 0 && te->is_flying != 0) {
        return 0;
    }
    if (tunit[0x0F] >= sp->props[6]) {
        return 0;
    }
    if (sp->props[5] < 100 && (u8)ovr17_rand_range(100) >= sp->props[5]) {
        return 0;
    }
    return 1;
}

u8 ovr27_level_cast_check(u8 level, u8 min_lvl)
{
    if (level < min_lvl) {
        return 0;
    }
    if (level == min_lvl) {
        return (u8)(ovr17_rand_range(8) == 0);
    }
    return 1;
}

/* Decides whether a spellcasting entity casts a spell instead of melee. */
u8 ovr27_should_cast_spell(void *caster, i16 target_idx)
{
    DisplayEntity *ce = (DisplayEntity *)caster;
    UnitDef *cdef = ce->unit_def;
    u8 *cunit = ce->unit;
    DisplayEntity *te = &g_entities[target_idx];
    UnitDef *tdef = te->unit_def;
    u16 cflags = udef_w3c(cdef);

    if ((cflags & 0x0002U) != 0) {
        if (!ovr27_level_cast_check(cunit[0x0F], 1)) {
            return 0;
        }
        if ((udef_w3e(tdef) & 0x0010U) == 0 || cunit[0x0F] >= 3) {
            return ovr27_roll_cast_stat(caster, 1);
        }
        return 0;
    }

    if ((cflags & 0x0001U) != 0) {
        u8 min_lvl;
        if (ovr27_spell_valid(caster, &g_spells[8], target_idx)) {
            min_lvl = 4;
        } else if (ovr27_spell_valid(caster, &g_spells[10], target_idx)) {
            min_lvl = 10;
        } else {
            return 0;
        }
        if (!ovr27_level_cast_check(cunit[0x0F], min_lvl)) {
            return 0;
        }
        return ovr27_roll_cast_stat(caster, 2);
    }

    if ((cflags & 0x0800U) != 0 &&
        ovr27_roll_cast_stat(caster, 5) &&
        (te->status_flags & 0x07E0U) == 0 &&
        (udef_w40(tdef) & 0x0080U) == 0 &&
        (udef_w3c(tdef) & 0x0004U) != 0) {
        return 1;
    }
    return 0;
}

/* Collects all valid spells (1..15) for caster vs its target and picks one. */
u8 ovr27_pick_spell(void *caster)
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
        if (ovr27_spell_valid(caster, &g_spells[i], (i16)ce->target_idx)) {
            valid[count++] = (u8)(i + 1U);
        }
    }
    if (count == 0) {
        return 0;
    }
    return valid[ovr17_rand_range((i16)count)];
}

/* Picks and launches a spell for entity caster_idx. */
u8 ovr27_begin_spell_cast(i16 caster_idx)
{
    DisplayEntity *ce = &g_entities[caster_idx];
    UnitDef *cdef = ce->unit_def;
    DisplayEntity *te;
    UnitDef *tdef;
    u8 spell_id;
    char msg_buf[151];

    if ((udef_w3c(cdef) & 0x0803U) == 0) {
        return 0;
    }
    if ((i8)ce->proj_frame != -1) {
        return 0;
    }

    te = &g_entities[ce->target_idx];
    tdef = te->unit_def;

    if ((udef_w3c(cdef) & 0x1000U) != 0 &&
        (udef_w3e(tdef) & 0x0010U) == 0 &&
        ((udef_w3e(tdef) & 0x0008U) == 0 ||
         ovr12_get_weapon_bonus(ce) > 0) &&
        ovr17_rand_range(2) == 0) {
        return 0;
    }

    spell_id = ovr27_pick_spell(ce);
    if (spell_id == 0) {
        ovr12_reset_ent_anim(ce);
        return 0;
    }

    ovr02_show_msg_modal(
        ovr17_vsprintf_ret(msg_buf, "%s casts a %s spell %s %s.",
                           ovr15_capitalize_temp(cdef->name),
                           g_spells[spell_id - 1].name,
                           g_spells[spell_id - 1].prep,
                           tdef->name),
        g_combat_msg_fb);

    ce->spell_id = spell_id;
    if (g_spells[spell_id - 1].props[2] == 0x39U) {
        u16 pan = (u16)ovr11_screen_x_to_pan(&ce->x);
        ovr11_play_sound_pan((u8)(ovr17_rand_range(2) + 0x39U), 0, pan);
    } else {
        u16 pan = (u16)ovr11_screen_x_to_pan(&ce->x);
        ovr11_play_sound_pan(g_spells[spell_id - 1].props[2], 0, pan);
    }

    if (g_spells[spell_id - 1].props[3] == 0) {
        ce->proj_frame = 0xF5;
        return 1;
    } else {
        AnimTable *at = ce->anim_tbl;
        u8 *sp = (u8 *)at->specs[ce->frame_idx];
        if (sp == NULL) {
            fatal_error(0x42);
            return 0;
        }
        ce->proj_frame = 0;
        ce->proj_y = (u8)(sp[0x15] + (u8)ce->screen_y);
        if (ce->facing == 0) {
            ce->proj_x = (i16)(ce->screen_x + read_i16_le(sp + 0x13));
        } else {
            ce->proj_x = (i16)(ce->screen_x - read_i16_le(sp + 0x13));
        }
        ce->proj_facing = ce->facing;
        return 1;
    }
}

/* Steps instant-beam spell animations (Lightning Bolt = 1, Web = 8). */
void ovr27_step_spell_beam(i16 caster_idx, RectBuf *clip)
{
    DisplayEntity *ce = &g_entities[caster_idx];
    u8 tgt_idx = ce->target_idx;
    DisplayEntity *te;
    AnimTable *at;
    u8 *sp;
    SpriteDesc tspr;
    i16 sx;

    if (ce->state != 0 || (i8)tgt_idx == -1 || (i8)ce->proj_frame == -1) {
        ce->proj_frame = 0xFF;
        ce->spell_id = 0;
        return;
    }

    te = &g_entities[tgt_idx];
    at = ce->anim_tbl;
    sp = (u8 *)((ce->is_flying == 0) ? at->specs[3] : at->specs[4]);

    if (ce->facing == 0) {
        sx = (i16)(ce->screen_x + read_i16_le(sp + 0x13));
        if ((u16)te->screen_x <= (u16)sx) {
            ce->proj_frame = 0xFF;
            ce->spell_id = 0;
            return;
        }
    } else {
        sx = (i16)(ce->screen_x - read_i16_le(sp + 0x13));
        if ((u16)sx <= (u16)te->screen_x) {
            ce->proj_frame = 0xFF;
            ce->spell_id = 0;
            return;
        }
    }

    if (te->screen_y == 0 && te->screen_x == 0) {
        return;
    }
    memcpy(&tspr, te->anim_tbl->specs[te->frame_idx], sizeof(tspr));

    if (ce->spell_id == 1) {
        if (ce->proj_frame < 0xFCU) {
            ovr27_draw_lightning(sx, (i16)(read_i16_le(sp + 0x15) + ce->screen_y),
                                 te->screen_x,
                                 (i16)(te->screen_y - (tspr.height >> 1)),
                                 clip, ce->proj_frame);
        }
        ovr06_blit(g_ui_strip_91ec[ce->proj_frame & 3U],
                   te->screen_x,
                   (i16)(te->screen_y - (tspr.height >> 1)),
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
            ovr27_draw_web_beam(sx, (i16)(read_i16_le(sp + 0x15) + ce->screen_y),
                                tx, (i16)(te->screen_y - 6),
                                clip, (u8)(ce->proj_frame << 1));
        }
        if (ce->proj_frame >= 0xF9U) {
            u8 *fr = (u8 *)ovr17_get_frame(g_fx_anim_table->frames[13],
                                           (u8)(ce->proj_frame + 7U));
            ovr06_blit(fr + 6, te->screen_x, te->screen_y,
                       clip, 16, (char)ce->beam_flip);
        }
    }

    ce->proj_frame++;
    ce->action_state = 2;
    if (ce->proj_frame == 0xFFU) {
        ovr41_finish_attack(ce, (i16)tgt_idx);
        ce->spell_id = 0;
        ce->action_state = 0;
    }
}

/* High-level Dwarf (lvl >= 16) / Halfling (lvl >= 9) half damage from spells. */
u8 ovr27_save_vs_spell_half(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    UnitDef *udef = e->unit_def;
    u8 *unit = e->unit;
    char name_buf[80];
    char msg_buf[120];

    if ((udef->extra[0x1A] == 4 && unit[0x0F] >= 16) ||
        (udef->extra[0x1A] == 6 && unit[0x0F] >= 9)) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s takes half damage from spells.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(ent, name_buf))),
            g_combat_msg_fb);
        return 1;
    }
    return 0;
}

/* High-level Elf (lvl >= 14) / Halfling (lvl >= 15) half damage from breath. */
u8 ovr27_save_vs_breath(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    UnitDef *udef = e->unit_def;
    u8 *unit = e->unit;
    char name_buf[80];
    char msg_buf[120];

    if ((udef->extra[0x1A] == 5 && unit[0x0F] >= 14) ||
        (udef->extra[0x1A] == 6 && unit[0x0F] >= 15)) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s takes half damage from dragon breath.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(ent, name_buf))),
            g_combat_msg_fb);
        return 1;
    }
    return 0;
}

/* Resolves all 15 spell effects (Lightning, Magic Missile, Charm, Fireball,
 * Hold, Sleep, Web, Finger of Death, Disintegrate, Flesh to Stone, Mass Charm). */
void ovr27_resolve_spell_hit(void *atk, i16 def_idx)
{
    DisplayEntity *ae = (DisplayEntity *)atk;
    UnitDef *audef = ae->unit_def;
    u8 *aunit = ae->unit;
    DisplayEntity *de = &g_entities[def_idx];
    UnitDef *dudef = de->unit_def;
    u8 *dunit = de->unit;
    u8 spell = ae->spell_id;
    char buf_a[80];
    char buf_d[80];
    char msg_buf[120];

    if (spell == 1) {
        i16 dmg;
        if ((udef_w40(audef) & 1U) == 0) {
            dmg = (i16)ovr21_roll_dice((i16)aunit[0x0F], 6);
            if (ovr27_save_vs_spell_half(de)) {
                dmg >>= 1;
            }
        } else {
            dmg = (i16)ae->cur_hp;
            if (ovr27_save_vs_breath(de)) {
                dmg >>= 1;
            }
        }
        if ((udef_w40(dudef) & 1U) == 0) {
            if (ovr27_saving_throw(de, 3)) {
                dmg >>= 1;
            }
            ovr41_apply_damage(atk, de, dmg);
            de->fx_id = 11;
            de->fx_frame = 0;
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s takes half damage from lightning.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d))),
                g_combat_msg_fb);
        }
    } else if (spell == 2) {
        i16 missiles = (i16)((aunit[0x0F] / 5) * 2 + 1);
        i16 dmg = (i16)((i16)ovr21_roll_dice(missiles, 6) + missiles);
        if (ovr27_save_vs_spell_half(de)) {
            dmg >>= 1;
        }
        ovr41_apply_damage(atk, de, dmg);
        de->fx_id = 11;
        de->fx_frame = 0;
    } else if (spell == 10) {
        if ((de->status_flags & 0x0420U) == 0) {
            if (ovr17_rand_range(3) == 0 && !ovr27_saving_throw(de, 3)) {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s is charmed by %s.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                       ovr12_format_unit_title(atk, buf_a)),
                    g_combat_msg_fb);
                ovr41_dec_if_active(de);
                de->side = ae->side;
                de->status_flags |= 0x0020U;
                ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&de->x));
            } else {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s fails to charm %s.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(atk, buf_d)),
                                       ovr12_format_unit_title(de, buf_a)),
                    g_combat_msg_fb);
                de->status_flags |= 0x0400U;
            }
        }
    } else if (spell == 3 || spell == 5) {
        if ((de->status_flags & 0x0020U) == 0 && !ovr27_saving_throw(de, 3)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is charmed by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_fb);
            de->side = ae->side;
            ovr41_dec_if_active(de);
            de->status_flags |= 0x0020U;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&de->x));
        }
    } else if (spell == 4) {
        ovr11_play_sound_pan(0x4C, 0, (u16)ovr11_screen_x_to_pan(&de->x));
        if ((udef_w40(dudef) & 0x0020U) == 0) {
            i16 dmg;
            ovr28_step_time(6);
            dmg = (i16)((i16)ovr21_roll_dice((i16)aunit[0x0F], 6) + 1);
            if (ovr27_saving_throw(de, 3)) {
                dmg >>= 1;
            }
            if (ovr27_save_vs_spell_half(de)) {
                dmg >>= 1;
            }
            if ((udef_w3e(dudef) & 0x0200U) != 0) {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s takes half damage from fire.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d))),
                    g_combat_msg_fb);
                dmg >>= 1;
            }
            ovr41_apply_damage(atk, de, dmg);
            de->fx_id = 10;
            de->fx_frame = 0;
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is immune to fire.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d))),
                g_combat_msg_fb);
        }
    } else if (spell == 6) {
        if (de->is_flying == 0 && (de->status_flags & 0x0040U) == 0 &&
            !ovr27_saving_throw(de, 3)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is held by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_fb);
            ovr41_dec_if_active(de);
            de->status_flags |= 0x0040U;
            de->fx_id = 16;
            de->fx_frame = 0;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&de->x));
        }
    } else if (spell == 7) {
        if (de->is_flying == 0 && (de->status_flags & 0x0080U) == 0 &&
            dunit[0x0F] < 5) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is put to sleep by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_fb);
            ovr41_dec_if_active(de);
            de->status_flags |= 0x0080U;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&de->x));
            de->fx_id = 12;
            de->fx_frame = 0;
        }
    } else if (spell == 8) {
        if (de->is_flying == 0 && (de->status_flags & 0x0100U) == 0) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is entangled in a web created by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_fb);
            de->fx_flip = ae->beam_flip;
            de->fx_id = 13;
            de->fx_frame = 5;
            de->status_flags |= 0x0100U;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&de->x));
        }
    } else if (spell == 9) {
        if ((de->status_flags & 0x0040U) == 0 && !ovr27_saving_throw(de, 3)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is held by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_fb);
            ovr41_dec_if_active(de);
            de->status_flags |= 0x0040U;
            de->fx_id = 16;
            de->fx_frame = 0;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&de->x));
        }
    } else if (spell == 11) {
        if (!ovr27_saving_throw(de, 3)) {
            ovr41_apply_damage(atk, de, (i16)de->cur_hp);
            de->fx_id = 11;
            de->fx_frame = 0;
        }
    } else if (spell == 12) {
        if (dunit[0x0F] < 8 && !ovr27_saving_throw(de, 3)) {
            ovr41_apply_damage(atk, de, (i16)de->cur_hp);
            de->fx_id = 11;
            de->fx_frame = 0;
        }
    } else if (spell == 13) {
        if (!ovr27_saving_throw(de, 3)) {
            ovr41_apply_damage(atk, de, (i16)de->cur_hp);
            de->fx_id = 11;
            de->fx_frame = 0;
        }
    } else if (spell == 14) {
        if (de->is_flying == 0 && !ovr27_saving_throw(de, 3)) {
            ovr41_dec_if_active(de);
            de->status_flags |= 0x0800U;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&de->x));
        }
    } else if (spell == 15) {
        i16 rem_hd = 30;
        i16 cursor = 0;
        DisplayEntity *cur = de;

        do {
            if ((cur->status_flags & 0x0020U) == 0 &&
                !ovr27_saving_throw(cur, 3)) {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s is charmed by %s.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(cur, buf_d)),
                                       ovr12_format_unit_title(atk, buf_a)),
                    g_combat_msg_fb);
                ovr41_dec_if_active(cur);
                cur->side = ae->side;
                cur->status_flags |= 0x0020U;
                ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&cur->x));
            }
            do {
                cur = (DisplayEntity *)ovr27_find_mass_target(atk, 14, (u8)rem_hd, &cursor);
                if (cur == NULL) {
                    break;
                }
            } while (cursor == def_idx);
            if (cur == NULL) {
                break;
            }
            rem_hd = (i16)(rem_hd - (i16)cur->unit[0x0F]);
        } while (rem_hd > 0);
    }
}

/* Iterates display entities matching Mass Charm HD budget & spell validity. */
void *ovr27_find_mass_target(void *caster, u8 spell_idx, u8 max_hd, i16 *cursor)
{
    DisplayEntity *ce = (DisplayEntity *)caster;

    while (*cursor < (i16)g_entity_count) {
        i16 idx = *cursor;
        DisplayEntity *te = &g_entities[idx];
        u8 *tunit = te->unit;
        UnitDef *tdef = te->unit_def;
        if (tunit[0x0F] <= max_hd &&
            tdef->stats[0] != ce->side &&
            ovr27_spell_valid(caster, &g_spells[spell_idx], idx)) {
            (*cursor)++;
            return te;
        }
        (*cursor)++;
    }
    return NULL;
}

/* Performs a D&D saving throw for display entity ent. */
u8 ovr27_saving_throw(void *ent, i16 save_type)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *unit = e->unit;
    UnitDef *udef = e->unit_def;
    u8 lvl = unit[0x0F];
    u8 cls = udef->extra[0x1A];
    const u8 *row;
    i8 target;

    if (cls == 0xFFU) {
        cls = 0;
        if (udef->extra[0x27] < 4) {
            lvl >>= 1;
        }
    }

    row = s_save_tables[cls];
    while (*row != 0xFFU && *row < lvl) {
        row += 6;
    }

    target = (i8)row[save_type + 1];
    if (save_type == 3 && unit[0x1A] != 0xFFU) {
        target = (i8)(target - ovr21_wisdom_save_mod(REG_PTR(unit[0x1A])[0x2B]));
    }
    return (u8)((i16)(ovr17_rand_range(20) + 1U) >= (i16)target);
}

/* Performs a D&D saving throw directly on a world unit record.
 * Preserves the original 1993 quirk setting reg[0x2B] = 18 on save_type == 3. */
u8 ovr27_unit_saving_throw(void *unit, u8 save_type)
{
    u8 *u = (u8 *)unit;
    u8 lvl = u[0x0F];
    u8 uid = u[0x0D];
    u8 cls = g_unit_defs[uid].extra[26];
    const u8 *row;
    i8 target;

    if (cls == 0xFFU) {
        cls = 0;
        if (g_unit_defs[uid].extra[39] < 4) {
            lvl >>= 1;
        }
    }

    row = s_save_tables[cls];
    while (*row != 0xFFU && *row < lvl) {
        row += 6;
    }

    target = (i8)row[save_type + 1];
    if (save_type == 3 && u[0x1A] != 0xFFU) {
        REG_PTR(u[0x1A])[0x2B] = 18;
        target = (i8)(target - ovr21_wisdom_save_mod(REG_PTR(u[0x1A])[0x2B]));
    }
    return (u8)((i16)(ovr17_rand_range(20) + 1U) >= (i16)target);
}

/* Drains `levels` experience levels from a world unit; returns 1 if killed (lvl 0). */
u8 ovr27_drain_unit_levels(void *unit, u8 levels)
{
    u8 *u = (u8 *)unit;
    u16 lost_hp = 0;
    u8 killed;
    u8 cls;

    while (levels != 0 && u[0x0F] != 0) {
        lost_hp = (u16)(lost_hp + (u16)ovr15_roll_level_hp(u));
        u[0x0F]--;
        levels--;
    }

    killed = (u8)(u[0x0F] == 0);
    if (killed) {
        u[0x0F] = 1;
    }

    if (lost_hp < (u16)u[0x32]) {
        u[0x32] = (u8)(u[0x32] - (u8)lost_hp);
    } else {
        u[0x32] = 1;
    }
    if (lost_hp < (u16)u[0x31]) {
        u[0x31] = (u8)(u[0x31] - (u8)lost_hp);
    } else {
        u[0x31] = 1;
    }
    if (u[0x32] < u[0x31]) {
        u[0x31] = u[0x32];
    }

    cls = g_unit_defs[u[0x0D]].extra[26];
    if (cls == 0xFFU) {
        cls = 0;
    }
    write_u32_le(u + 0x10, g_xp_tables[cls][u[0x0F] - 1]);
    return killed;
}

/* Applies undead energy drain to display entity def; kills if reduced to level 0. */
u8 ovr27_drain_levels(void *atk, void *def, i16 levels)
{
    DisplayEntity *de = (DisplayEntity *)def;
    u8 *unit = de->unit;
    i16 i;

    if (ovr27_drain_unit_levels(unit, (u8)levels)) {
        ovr41_kill_entity(atk, def);
        return 0;
    }

    for (i = 0; i < (i16)g_entity_count; i++) {
        DisplayEntity *oe = &g_entities[i];
        if (oe->unit_idx == de->unit_idx) {
            if (unit[0x32] < oe->max_hp) {
                oe->max_hp = unit[0x32];
            }
            if (oe->max_hp < oe->cur_hp) {
                oe->cur_hp = oe->max_hp;
            }
        }
    }
    ovr11_play_sound_pan(0x1C, 0, (u16)ovr11_screen_x_to_pan(&de->x));
    return 1;
}
