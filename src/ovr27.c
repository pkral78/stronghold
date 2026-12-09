/*
 * OVR_27: Spell casting, lightning/beam FX, saving throws & level drain
 * Original segment: 5b66:0000..2105 (8,454 bytes, 18 functions)
 */
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include "strong.h"
#include "globals.h"

#define ENT_PTR(i)   ((byte far *)&g_entities[(i)])
#define REG_PTR(i)   ((byte far *)g_temp_allocs[(i)])

/* D&D Rules Cyclopedia saving throw tables by class (level_max, 5 save categories) */
static byte s_save_fighter[][6] = {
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

static byte s_save_mage[][6] = {
    {   5, 13, 14, 13, 16, 15 },
    {  10, 11, 12, 11, 14, 12 },
    {  15,  9, 10,  9, 12,  9 },
    {  20,  7,  8,  7, 10,  6 },
    {  24,  5,  6,  5,  8,  5 },
    {  28,  4,  4,  4,  6,  3 },
    {  32,  3,  3,  3,  4,  2 },
    { 255,  2,  2,  2,  2,  2 }
};

static byte s_save_cleric[][6] = {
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

static byte s_save_thief[][6] = {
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

static byte s_save_dwarf[][6] = {
    {   3,  8, 10, 10, 11, 12 },
    {   6,  6,  7,  8, 10,  9 },
    {   9,  4,  5,  6,  7,  6 },
    { 255,  2,  3,  4,  4,  3 }
};

static byte s_save_elf[][6] = {
    {   3, 12, 13, 13, 15, 15 },
    {   6,  8, 10, 10, 11, 11 },
    {   9,  4,  7,  7,  7,  7 },
    { 255,  2,  4,  4,  3,  3 }
};

static byte s_save_halfling[][6] = {
    {   3,  8,  9, 10, 14, 12 },
    {   6,  5,  6,  7,  9,  8 },
    { 255,  2,  3,  4,  5,  4 }
};

static byte far *s_save_tables[7] = {
    &s_save_fighter[0][0],
    &s_save_mage[0][0],
    &s_save_cleric[0][0],
    &s_save_thief[0][0],
    &s_save_dwarf[0][0],
    &s_save_elf[0][0],
    &s_save_halfling[0][0]
};

/* -------------------------------------------------------------------------
 * ovr27_draw_lightning @ 5b66:0000 (thunk 12)
 * Renders an animated jagged lightning bolt between (x1, y1) and (x2, y2).
 * ------------------------------------------------------------------------- */
void far ovr27_draw_lightning(int x1, int y1, int x2, int y2, RectSeg far *clip, byte phase)
{
    int bolt_y[16] = { 0, -1, -2, -3, -1, 1, 3, 4, 2, 0, -1, 0, 1, 2, 1, 0 };
    int step_y, rem_y, sgn_y, err, x;
    byte k;

    if (x2 < x1) {
        int tmp = x1;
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
        step_y = (y2 - y1) / (x2 - x1);
        rem_y = abs((y2 - y1) % (x2 - x1));
    }
    sgn_y = ovr07_sign(y2 - y1);
    err = (x2 - x1) >> 1;
    k = 0;

    for (x = x1; x <= x2; x++) {
        int yc = y1 + bolt_y[(k + phase) & 0x0F];
        int yt = yc - 1;
        byte far *p = (byte far *)MK_FP(clip->seg, (word)(yt * 320 + x));
        k++;

        if (yt >= clip->y1 && yt <= clip->y2) {
            p[0] = 0x0C;
        }
        if (yc >= clip->y1 && yc <= clip->y2) {
            p[320] = 0x0F;
        }
        if (yc + 1 >= clip->y1 && yc + 1 <= clip->y2) {
            p[640] = 0x0C;
        }

        y1 += step_y;
        err += rem_y;
        if (err >= x2 - x1) {
            y1 += sgn_y;
            err -= (x2 - x1);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr27_draw_web_beam @ 5b66:01ac (thunk 13)
 * Renders a speckled web/ray beam between (x1, y1) and (x2, y2).
 * ------------------------------------------------------------------------- */
void far ovr27_draw_web_beam(int x1, int y1, int x2, int y2, RectSeg far *clip, byte phase)
{
    int beam_top[16] = {  0,  0,  4, 12, 13, 13, 13, 13, 12,  4,  0,  0,  0,  0,  0,  0 };
    int beam_mid[16] = { 13, 13, 13, 13, 12,  4,  4, 12, 13, 13, 13, 13, 12,  4,  4, 12 };
    int beam_bot[16] = { 12,  4,  0,  0,  0,  0,  0,  0,  0,  0,  4, 12, 13, 13, 13, 13 };
    int step_y, rem_y, sgn_y, err, x;
    byte k;

    if (x2 < x1) {
        int tmp = x1;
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
        step_y = (y2 - y1) / (x2 - x1);
        rem_y = abs((y2 - y1) % (x2 - x1));
    }
    sgn_y = ovr07_sign(y2 - y1);
    err = (x2 - x1) >> 1;
    k = phase;

    for (x = x1; x <= x2; x++) {
        int yt = y1 - 1;
        byte far *p = (byte far *)MK_FP(clip->seg, (word)(yt * 320 + x));
        k = (byte)((k + 1) & 0x0F);

        if (yt >= clip->y1 && yt <= clip->y2 &&
            beam_top[k] != 0 && ovr17_rand_range(3) == 0) {
            p[0] = (byte)beam_top[k];
        }
        if (y1 >= clip->y1 && y1 <= clip->y2 &&
            beam_mid[k] != 0 && ovr17_rand_range(3) == 0) {
            p[320] = (byte)beam_mid[k];
        }
        if (y1 + 1 >= clip->y1 && y1 + 1 <= clip->y2 &&
            beam_bot[k] != 0 && ovr17_rand_range(3) == 0) {
            p[640] = (byte)beam_bot[k];
        }

        y1 += step_y;
        err += rem_y;
        if (err >= x2 - x1) {
            y1 += sgn_y;
            err -= (x2 - x1);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr27_can_cast_at @ 5b66:0404 (thunk 03)
 * Quick eligibility check whether caster has any castable spells vs target_idx.
 * ------------------------------------------------------------------------- */
byte far ovr27_can_cast_at(void far *caster, int target_idx)
{
    byte far *ce = (byte far *)caster;
    byte far *cdef = *(byte far * far *)(ce + 0x1D);
    byte far *cunit = *(byte far * far *)(ce + 0x17);
    byte far *tdef = *(byte far * far *)(ENT_PTR(target_idx) + 0x1D);
    word cflags = *(word far *)(cdef + 0x3C);

    if ((cflags & 0x0002U) != 0) {
        if ((*(word far *)(tdef + 0x3E) & 0x0010U) == 0 || cunit[0x0F] >= 3) {
            return 1;
        }
        return 0;
    }

    if ((cflags & 0x0001U) != 0) {
        if ((*(word far *)(tdef + 0x3C) & 0x0004U) != 0 && cunit[0x0F] >= 4) {
            return 1;
        }
        if (cunit[0x0F] >= 10) {
            return 1;
        }
    }

    if ((cflags & 0x0800U) != 0 && (*(word far *)(tdef + 0x3C) & 0x0004U) != 0) {
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr27_roll_cast_stat @ 5b66:04cd (thunk 05)
 * Rolls 1..40 against a lord's ability score (default 6 if unaffiliated).
 * ------------------------------------------------------------------------- */
byte far ovr27_roll_cast_stat(void far *ent, byte stat_idx)
{
    byte far *unit = *(byte far * far *)((byte far *)ent + 0x17);
    byte reg_idx = unit[0x1A];
    byte stat_val = (reg_idx == 0xFF) ? 6 : REG_PTR(reg_idx)[0x29 + stat_idx];

    return (byte)((word)stat_val >= (word)(ovr17_rand_range(40) + 1));
}

/* -------------------------------------------------------------------------
 * ovr27_spell_valid @ 5b66:052d (thunk 14)
 * Checks caster class/level, target immunities/flags, and spell probability.
 * ------------------------------------------------------------------------- */
byte far ovr27_spell_valid(void far *caster, SpellDef far *sp, int target_idx)
{
    byte mage_lvl[10]   = { 0, 1, 3, 5, 7, 9, 11, 15, 18, 21 };
    byte cleric_lvl[12] = { 0, 2, 4, 6, 8, 10, 12, 17, 17, 17, 17, 0 };
    byte far *ce = (byte far *)caster;
    byte far *cdef = *(byte far * far *)(ce + 0x1D);
    byte far *cunit = *(byte far * far *)(ce + 0x17);
    byte far *te = ENT_PTR(target_idx);
    byte far *tdef = *(byte far * far *)(te + 0x1D);
    byte far *tunit = *(byte far * far *)(te + 0x17);
    word cflags = *(word far *)(cdef + 0x3C);
    word req;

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

    if ((*(word far *)(tdef + 0x3C) & *(word far *)&sp->props[13]) != 0) {
        return 0;
    }
    if ((*(word far *)(tdef + 0x3E) & *(word far *)&sp->props[17]) != 0) {
        return 0;
    }
    if ((*(word far *)(tdef + 0x40) & *(word far *)&sp->props[21]) != 0) {
        return 0;
    }
    if ((*(word far *)(te + 0x2B) & *(word far *)&sp->props[7]) != 0) {
        return 0;
    }
    if ((*(word far *)(tunit + 0x14) & (word)sp->props[11]) != 0) {
        return 0;
    }

    req = *(word far *)&sp->props[15];
    if (req != 0 && (*(word far *)(tdef + 0x3C) & req) == 0) {
        return 0;
    }
    req = *(word far *)&sp->props[19];
    if (req != 0 && (*(word far *)(tdef + 0x3E) & req) == 0) {
        return 0;
    }
    req = *(word far *)&sp->props[23];
    if (req != 0 && (*(word far *)(tdef + 0x40) & req) == 0) {
        return 0;
    }
    req = *(word far *)&sp->props[9];
    if (req != 0 && (*(word far *)(te + 0x2B) & req) == 0) {
        return 0;
    }
    if (sp->props[12] != 0 && (*(word far *)(tunit + 0x14) & (word)sp->props[12]) == 0) {
        return 0;
    }
    if (sp->props[4] != 0 && te[0x11] != 0) {
        return 0;
    }
    if (tunit[0x0F] >= sp->props[6]) {
        return 0;
    }
    if (sp->props[5] < 100 && (byte)ovr17_rand_range(100) >= sp->props[5]) {
        return 0;
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr27_level_cast_check @ 5b66:079d (thunk 15)
 * ------------------------------------------------------------------------- */
byte far ovr27_level_cast_check(byte level, byte min_lvl)
{
    if (level < min_lvl) {
        return 0;
    }
    if (level == min_lvl) {
        return (byte)(ovr17_rand_range(8) == 0);
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr27_should_cast_spell @ 5b66:07d0 (thunk 04)
 * Decides whether a spellcasting entity casts a spell instead of melee.
 * ------------------------------------------------------------------------- */
byte far ovr27_should_cast_spell(void far *caster, int target_idx)
{
    byte far *ce = (byte far *)caster;
    byte far *cdef = *(byte far * far *)(ce + 0x1D);
    byte far *cunit = *(byte far * far *)(ce + 0x17);
    byte far *te = ENT_PTR(target_idx);
    byte far *tdef = *(byte far * far *)(te + 0x1D);
    word cflags = *(word far *)(cdef + 0x3C);

    if ((cflags & 0x0002U) != 0) {
        if (!ovr27_level_cast_check(cunit[0x0F], 1)) {
            return 0;
        }
        if ((*(word far *)(tdef + 0x3E) & 0x0010U) == 0 || cunit[0x0F] >= 3) {
            return ovr27_roll_cast_stat(caster, 1);
        }
        return 0;
    }

    if ((cflags & 0x0001U) != 0) {
        byte min_lvl;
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
        (*(word far *)(te + 0x2B) & 0x07E0U) == 0 &&
        (*(word far *)(tdef + 0x40) & 0x0080U) == 0 &&
        (*(word far *)(tdef + 0x3C) & 0x0004U) != 0) {
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr27_pick_spell @ 5b66:0960 (thunk 16)
 * Collects all valid spells (1..15) for caster vs its target and picks one.
 * ------------------------------------------------------------------------- */
byte far ovr27_pick_spell(void far *caster)
{
    byte far *ce = (byte far *)caster;
    byte valid[16];
    byte count = 0;
    byte i;

    if ((signed char)ce[0x0C] == -1) {
        return 0;
    }

    memset(valid, 0, 15);
    for (i = 0; i < 15; i++) {
        if (ovr27_spell_valid(caster, &g_spells[i], (int)ce[0x0C])) {
            valid[count++] = (byte)(i + 1);
        }
    }
    if (count == 0) {
        return 0;
    }
    return valid[ovr17_rand_range(count)];
}

/* -------------------------------------------------------------------------
 * ovr27_begin_spell_cast @ 5b66:0a05 (thunk 00)
 * Picks and launches a spell for entity caster_idx.
 * ------------------------------------------------------------------------- */
byte far ovr27_begin_spell_cast(int caster_idx)
{
    byte far *ce = ENT_PTR(caster_idx);
    UnitDef far *cdef = *(UnitDef far * far *)(ce + 0x1D);
    byte far *te;
    UnitDef far *tdef;
    byte spell_id;
    char msg_buf[151];

    if ((*(word far *)((byte far *)cdef + 0x3C) & 0x0803U) == 0) {
        return 0;
    }
    if ((signed char)ce[0x0E] != -1) {
        return 0;
    }

    te = ENT_PTR(ce[0x0C]);
    tdef = *(UnitDef far * far *)(te + 0x1D);

    if ((*(word far *)((byte far *)cdef + 0x3C) & 0x1000U) != 0 &&
        (*(word far *)((byte far *)tdef + 0x3E) & 0x0010U) == 0 &&
        ((*(word far *)((byte far *)tdef + 0x3E) & 0x0008U) == 0 ||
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
        g_combat_msg_seg);

    ce[0x2E] = spell_id;
    if (g_spells[spell_id - 1].props[2] == 0x39) {
        word pan = (word)ovr11_screen_x_to_pan((int far *)ce);
        ovr11_play_sound_pan((byte)(ovr17_rand_range(2) + 0x39), 0, pan);
    } else {
        word pan = (word)ovr11_screen_x_to_pan((int far *)ce);
        ovr11_play_sound_pan(g_spells[spell_id - 1].props[2], 0, pan);
    }

    if (g_spells[spell_id - 1].props[3] == 0) {
        ce[0x0E] = 0xF5;
        return 1;
    } else {
        AnimTable far *at = *(AnimTable far * far *)(ce + 0x13);
        byte far *sp = (byte far *)at->specs[ce[0x12]];
        if (sp == NULL) {
            fatal_error(0x42);
        }
        ce[0x0E] = 0;
        ce[0x0A] = (byte)(sp[0x15] + ce[0x28]);
        if (ce[0x0F] == 0) {
            *(int far *)(ce + 0x08) = *(int far *)(ce + 0x26) + *(int far *)(sp + 0x13);
        } else {
            *(int far *)(ce + 0x08) = *(int far *)(ce + 0x26) - *(int far *)(sp + 0x13);
        }
        ce[0x0B] = ce[0x0F];
        return 1;
    }
}

/* -------------------------------------------------------------------------
 * ovr27_step_spell_beam @ 5b66:0cc2 (thunk 01)
 * Steps instant-beam spell animations (Lightning Bolt = 1, Web = 8).
 * ------------------------------------------------------------------------- */
void far ovr27_step_spell_beam(int caster_idx, RectSeg far *clip)
{
    byte far *ce = ENT_PTR(caster_idx);
    byte tgt_idx = ce[0x0C];
    byte far *te;
    AnimTable far *at;
    byte far *sp;
    SpriteDesc far *tspr;
    int sx;

    if (ce[0x24] != 0 || (signed char)tgt_idx == -1 || (signed char)ce[0x0E] == -1) {
        ce[0x0E] = 0xFF;
        ce[0x2E] = 0;
        return;
    }

    te = ENT_PTR(tgt_idx);
    at = *(AnimTable far * far *)(ce + 0x13);
    sp = (byte far *)((ce[0x11] == 0) ? at->specs[3] : at->specs[4]);

    if (ce[0x0F] == 0) {
        sx = *(int far *)(ce + 0x26) + *(int far *)(sp + 0x13);
        if ((word)*(int far *)(te + 0x26) <= (word)sx) {
            ce[0x0E] = 0xFF;
            ce[0x2E] = 0;
            return;
        }
    } else {
        sx = *(int far *)(ce + 0x26) - *(int far *)(sp + 0x13);
        if ((word)sx <= (word)*(int far *)(te + 0x26)) {
            ce[0x0E] = 0xFF;
            ce[0x2E] = 0;
            return;
        }
    }

    tspr = ((DisplayEntity far *)te)->frames[te[0x12]];
    if (*(int far *)(te + 0x28) == 0 && *(int far *)(te + 0x26) == 0) {
        return;
    }

    if (ce[0x2E] == 1) {
        if (ce[0x0E] < 0xFC) {
            ovr27_draw_lightning(sx, *(int far *)(sp + 0x15) + *(int far *)(ce + 0x28),
                                 *(int far *)(te + 0x26),
                                 *(int far *)(te + 0x28) - (tspr->height >> 1),
                                 clip, ce[0x0E]);
        }
        ovr06_blit(g_ui_strip_91ec[ce[0x0E] & 3],
                   *(int far *)(te + 0x26),
                   *(int far *)(te + 0x28) - (tspr->height >> 1),
                   clip, 16, 0);
    } else {
        int tx;
        if ((word)sx < (word)*(int far *)(te + 0x26)) {
            ce[0x32] = 0;
            tx = *(int far *)(te + 0x26) - 8;
        } else {
            ce[0x32] = 1;
            tx = *(int far *)(te + 0x26) + 8;
        }
        if (ce[0x0E] < 0xFB) {
            ovr27_draw_web_beam(sx, *(int far *)(sp + 0x15) + *(int far *)(ce + 0x28),
                                tx, *(int far *)(te + 0x28) - 6,
                                clip, (byte)(ce[0x0E] << 1));
        }
        if (ce[0x0E] >= 0xF9) {
            byte far *fr = (byte far *)ovr17_get_frame(g_fx_anim_table->frames[13],
                                                       (byte)(ce[0x0E] + 7));
            ovr06_blit(fr + 6, *(int far *)(te + 0x26), *(int far *)(te + 0x28),
                       clip, 16, (char)ce[0x32]);
        }
    }

    ce[0x0E]++;
    ce[0x10] = 2;
    if (ce[0x0E] == 0xFF) {
        ovr41_finish_attack(ce, (int)tgt_idx);
        ce[0x2E] = 0;
        ce[0x10] = 0;
    }
}

/* -------------------------------------------------------------------------
 * ovr27_save_vs_spell_half @ 5b66:0fd2 (thunk 17)
 * High-level Dwarf (lvl >= 16) / Halfling (lvl >= 9) half damage from spells.
 * ------------------------------------------------------------------------- */
byte far ovr27_save_vs_spell_half(void far *ent)
{
    byte far *e = (byte far *)ent;
    byte far *udef = *(byte far * far *)(e + 0x1D);
    byte far *unit = *(byte far * far *)(e + 0x17);
    char name_buf[80];
    char msg_buf[120];

    if ((udef[0x46] == 4 && unit[0x0F] >= 16) ||
        (udef[0x46] == 6 && unit[0x0F] >= 9)) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s takes half damage from spells.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(ent, name_buf))),
            g_combat_msg_seg);
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr27_save_vs_breath @ 5b66:105e (thunk 09)
 * High-level Elf (lvl >= 14) / Halfling (lvl >= 15) half damage from breath.
 * ------------------------------------------------------------------------- */
byte far ovr27_save_vs_breath(void far *ent)
{
    byte far *e = (byte far *)ent;
    byte far *udef = *(byte far * far *)(e + 0x1D);
    byte far *unit = *(byte far * far *)(e + 0x17);
    char name_buf[80];
    char msg_buf[120];

    if ((udef[0x46] == 5 && unit[0x0F] >= 14) ||
        (udef[0x46] == 6 && unit[0x0F] >= 15)) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s takes half damage from dragon breath.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(ent, name_buf))),
            g_combat_msg_seg);
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr27_resolve_spell_hit @ 5b66:10ea (thunk 02)
 * Resolves all 15 spell effects (Lightning, Magic Missile, Charm, Fireball,
 * Hold, Sleep, Web, Finger of Death, Disintegrate, Flesh to Stone, Mass Charm).
 * ------------------------------------------------------------------------- */
void far ovr27_resolve_spell_hit(void far *atk, int def_idx)
{
    byte far *ae = (byte far *)atk;
    byte far *audef = *(byte far * far *)(ae + 0x1D);
    byte far *aunit = *(byte far * far *)(ae + 0x17);
    byte far *de = ENT_PTR(def_idx);
    byte far *dudef = *(byte far * far *)(de + 0x1D);
    byte far *dunit = *(byte far * far *)(de + 0x17);
    byte spell = ae[0x2E];
    char buf_a[80];
    char buf_d[80];
    char msg_buf[120];

    if (spell == 1) {
        int dmg;
        if ((*(word far *)(audef + 0x40) & 1U) == 0) {
            dmg = (int)ovr21_roll_dice((int)aunit[0x0F], 6);
            if (ovr27_save_vs_spell_half(de)) {
                dmg >>= 1;
            }
        } else {
            dmg = (int)ae[0x21];
            if (ovr27_save_vs_breath(de)) {
                dmg >>= 1;
            }
        }
        if ((*(word far *)(dudef + 0x40) & 1U) == 0) {
            if (ovr27_saving_throw(de, 3)) {
                dmg >>= 1;
            }
            ovr41_apply_damage(atk, de, dmg);
            de[0x30] = 11;
            de[0x31] = 0;
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s takes half damage from lightning.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d))),
                g_combat_msg_seg);
        }
    } else if (spell == 2) {
        int missiles = (aunit[0x0F] / 5) * 2 + 1;
        int dmg = (int)ovr21_roll_dice(missiles, 6) + missiles;
        if (ovr27_save_vs_spell_half(de)) {
            dmg >>= 1;
        }
        ovr41_apply_damage(atk, de, dmg);
        de[0x30] = 11;
        de[0x31] = 0;
    } else if (spell == 10) {
        if ((*(word far *)(de + 0x2B) & 0x0420U) == 0) {
            if (ovr17_rand_range(3) == 0 && !ovr27_saving_throw(de, 3)) {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s is charmed by %s.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                       ovr12_format_unit_title(atk, buf_a)),
                    g_combat_msg_seg);
                ovr41_dec_if_active(de);
                de[0x2F] = ae[0x2F];
                *(word far *)(de + 0x2B) |= 0x0020U;
                ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)de));
            } else {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s fails to charm %s.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(atk, buf_d)),
                                       ovr12_format_unit_title(de, buf_a)),
                    g_combat_msg_seg);
                *(word far *)(de + 0x2B) |= 0x0400U;
            }
        }
    } else if (spell == 3 || spell == 5) {
        if ((*(word far *)(de + 0x2B) & 0x0020U) == 0 && !ovr27_saving_throw(de, 3)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is charmed by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_seg);
            de[0x2F] = ae[0x2F];
            ovr41_dec_if_active(de);
            *(word far *)(de + 0x2B) |= 0x0020U;
            ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)de));
        }
    } else if (spell == 4) {
        ovr11_play_sound_pan(0x4C, 0, (word)ovr11_screen_x_to_pan((int far *)de));
        if ((*(word far *)(dudef + 0x40) & 0x0020U) == 0) {
            int dmg;
            ovr28_step_time(6);
            dmg = (int)ovr21_roll_dice((int)aunit[0x0F], 6) + 1;
            if (ovr27_saving_throw(de, 3)) {
                dmg >>= 1;
            }
            if (ovr27_save_vs_spell_half(de)) {
                dmg >>= 1;
            }
            if ((*(word far *)(dudef + 0x3E) & 0x0200U) != 0) {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s takes half damage from fire.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d))),
                    g_combat_msg_seg);
                dmg >>= 1;
            }
            ovr41_apply_damage(atk, de, dmg);
            de[0x30] = 10;
            de[0x31] = 0;
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is immune to fire.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d))),
                g_combat_msg_seg);
        }
    } else if (spell == 6) {
        if (de[0x11] == 0 && (*(word far *)(de + 0x2B) & 0x0040U) == 0 &&
            !ovr27_saving_throw(de, 3)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is held by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_seg);
            ovr41_dec_if_active(de);
            *(word far *)(de + 0x2B) |= 0x0040U;
            de[0x30] = 16;
            de[0x31] = 0;
            ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)de));
        }
    } else if (spell == 7) {
        if (de[0x11] == 0 && (*(word far *)(de + 0x2B) & 0x0080U) == 0 &&
            dunit[0x0F] < 5) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is put to sleep by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_seg);
            ovr41_dec_if_active(de);
            *(word far *)(de + 0x2B) |= 0x0080U;
            ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)de));
            de[0x30] = 12;
            de[0x31] = 0;
        }
    } else if (spell == 8) {
        if (de[0x11] == 0 && (*(word far *)(de + 0x2B) & 0x0100U) == 0) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is entangled in a web created by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_seg);
            de[0x33] = ae[0x32];
            de[0x30] = 13;
            de[0x31] = 5;
            *(word far *)(de + 0x2B) |= 0x0100U;
            ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)de));
        }
    } else if (spell == 9) {
        if ((*(word far *)(de + 0x2B) & 0x0040U) == 0 && !ovr27_saving_throw(de, 3)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s is held by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(de, buf_d)),
                                   ovr12_format_unit_title(atk, buf_a)),
                g_combat_msg_seg);
            ovr41_dec_if_active(de);
            *(word far *)(de + 0x2B) |= 0x0040U;
            de[0x30] = 16;
            de[0x31] = 0;
            ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)de));
        }
    } else if (spell == 11) {
        if (!ovr27_saving_throw(de, 3)) {
            ovr41_apply_damage(atk, de, (int)de[0x21]);
            de[0x30] = 11;
            de[0x31] = 0;
        }
    } else if (spell == 12) {
        if (dunit[0x0F] < 8 && !ovr27_saving_throw(de, 3)) {
            ovr41_apply_damage(atk, de, (int)de[0x21]);
            de[0x30] = 11;
            de[0x31] = 0;
        }
    } else if (spell == 13) {
        if (!ovr27_saving_throw(de, 3)) {
            ovr41_apply_damage(atk, de, (int)de[0x21]);
            de[0x30] = 11;
            de[0x31] = 0;
        }
    } else if (spell == 14) {
        if (de[0x11] == 0 && !ovr27_saving_throw(de, 3)) {
            ovr41_dec_if_active(de);
            *(word far *)(de + 0x2B) |= 0x0800U;
            ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)de));
        }
    } else if (spell == 15) {
        int rem_hd = 30;
        int cursor = 0;
        byte far *cur = de;

        do {
            if ((*(word far *)(cur + 0x2B) & 0x0020U) == 0 &&
                !ovr27_saving_throw(cur, 3)) {
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(msg_buf, "%s is charmed by %s.",
                                       ovr15_capitalize_temp(ovr12_format_unit_title(cur, buf_d)),
                                       ovr12_format_unit_title(atk, buf_a)),
                    g_combat_msg_seg);
                ovr41_dec_if_active(cur);
                cur[0x2F] = ae[0x2F];
                *(word far *)(cur + 0x2B) |= 0x0020U;
                ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)cur));
            }
            do {
                cur = (byte far *)ovr27_find_mass_target(atk, 14, (byte)rem_hd, &cursor);
                if (cur == NULL) {
                    break;
                }
            } while (cursor == def_idx);
            if (cur == NULL) {
                break;
            }
            rem_hd -= (int)(*(byte far * far *)(cur + 0x17))[0x0F];
        } while (rem_hd != 0);
    }
}

/* -------------------------------------------------------------------------
 * ovr27_find_mass_target @ 5b66:1beb (thunk 11)
 * Iterates display entities matching Mass Charm HD budget & spell validity.
 * ------------------------------------------------------------------------- */
void far * far ovr27_find_mass_target(void far *caster, byte spell_idx, byte max_hd, int far *cursor)
{
    byte far *ce = (byte far *)caster;

    while (*cursor < (int)g_entity_count) {
        int idx = *cursor;
        byte far *te = ENT_PTR(idx);
        byte far *tunit = *(byte far * far *)(te + 0x17);
        byte far *tdef = *(byte far * far *)(te + 0x1D);
        if (tunit[0x0F] <= max_hd &&
            tdef[0x00] != ce[0x2F] &&
            ovr27_spell_valid(caster, &g_spells[spell_idx], idx)) {
            (*cursor)++;
            return te;
        }
        (*cursor)++;
    }
    return NULL;
}

/* -------------------------------------------------------------------------
 * ovr27_saving_throw @ 5b66:1c94 (thunk 06)
 * Performs a D&D saving throw for display entity ent.
 * ------------------------------------------------------------------------- */
byte far ovr27_saving_throw(void far *ent, int save_type)
{
    byte far *e = (byte far *)ent;
    byte far *unit = *(byte far * far *)(e + 0x17);
    byte far *udef = *(byte far * far *)(e + 0x1D);
    byte lvl = unit[0x0F];
    byte cls = udef[0x46];
    byte far *row;
    signed char target;

    if (cls == 0xFF) {
        cls = 0;
        if (udef[0x53] < 4) {
            lvl >>= 1;
        }
    }

    row = s_save_tables[cls];
    while (*row != 0xFF && *row < lvl) {
        row += 6;
    }

    target = (signed char)row[save_type + 1];
    if (save_type == 3 && unit[0x1A] != 0xFF) {
        target -= ovr21_wisdom_save_mod(REG_PTR(unit[0x1A])[0x2B]);
    }
    return (byte)((int)(ovr17_rand_range(20) + 1) >= (int)target);
}

/* -------------------------------------------------------------------------
 * ovr27_unit_saving_throw @ 5b66:1d8e (thunk 07)
 * Performs a D&D saving throw directly on a world unit record.
 * Preserves the original 1993 quirk setting reg[0x2B] = 18 on save_type == 3.
 * ------------------------------------------------------------------------- */
byte far ovr27_unit_saving_throw(void far *unit, byte save_type)
{
    byte far *u = (byte far *)unit;
    byte lvl = u[0x0F];
    byte uid = u[0x0D];
    byte cls = g_unit_defs[uid].extra[26]; /* UnitDef +0x46 */
    byte far *row;
    signed char target;

    if (cls == 0xFF) {
        cls = 0;
        if (g_unit_defs[uid].extra[39] < 4) { /* UnitDef +0x53 */
            lvl >>= 1;
        }
    }

    row = s_save_tables[cls];
    while (*row != 0xFF && *row < lvl) {
        row += 6;
    }

    target = (signed char)row[save_type + 1];
    if (save_type == 3 && u[0x1A] != 0xFF) {
        REG_PTR(u[0x1A])[0x2B] = 18;
        target -= ovr21_wisdom_save_mod(REG_PTR(u[0x1A])[0x2B]);
    }
    return (byte)((int)(ovr17_rand_range(20) + 1) >= (int)target);
}

/* -------------------------------------------------------------------------
 * ovr27_drain_unit_levels @ 5b66:1eb7 (thunk 10)
 * Drains `levels` experience levels from a world unit; returns 1 if killed (lvl 0).
 * ------------------------------------------------------------------------- */
byte far ovr27_drain_unit_levels(void far *unit, byte levels)
{
    byte far *u = (byte far *)unit;
    word lost_hp = 0;
    byte killed;
    byte cls;

    while (levels != 0 && u[0x0F] != 0) {
        lost_hp += (word)ovr15_roll_level_hp(u);
        u[0x0F]--;
        levels--;
    }

    killed = (byte)(u[0x0F] == 0);
    if (killed) {
        u[0x0F] = 1;
    }

    if (lost_hp < (word)u[0x32]) {
        u[0x32] = (byte)(u[0x32] - (byte)lost_hp);
    } else {
        u[0x32] = 1;
    }
    if (lost_hp < (word)u[0x31]) {
        u[0x31] = (byte)(u[0x31] - (byte)lost_hp);
    } else {
        u[0x31] = 1;
    }
    if (u[0x32] < u[0x31]) {
        u[0x31] = u[0x32];
    }

    cls = g_unit_defs[u[0x0D]].extra[26];
    if (cls == 0xFF) {
        cls = 0;
    }
    *(dword far *)(u + 0x10) = g_xp_tables[cls][u[0x0F] - 1];
    return killed;
}

/* -------------------------------------------------------------------------
 * ovr27_drain_levels @ 5b66:1fe1 (thunk 08)
 * Applies undead energy drain to display entity def; kills if reduced to level 0.
 * ------------------------------------------------------------------------- */
byte far ovr27_drain_levels(void far *atk, void far *def, int levels)
{
    byte far *de = (byte far *)def;
    byte far *unit = *(byte far * far *)(de + 0x17);
    int i;

    if (ovr27_drain_unit_levels(unit, (byte)levels)) {
        ovr41_kill_entity(atk, def);
        return 0;
    }

    for (i = 0; i < (int)g_entity_count; i++) {
        byte far *oe = ENT_PTR(i);
        if (*(int far *)(oe + 0x1B) == *(int far *)(de + 0x1B)) {
            if (unit[0x32] < oe[0x22]) {
                oe[0x22] = unit[0x32];
            }
            if (oe[0x22] < oe[0x21]) {
                oe[0x21] = oe[0x22];
            }
        }
    }
    ovr11_play_sound_pan(0x1C, 0, (word)ovr11_screen_x_to_pan((int far *)def));
    return 1;
}
