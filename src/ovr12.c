/*
 * OVR_12: Entity animation, targeting, depth-sorting & stat helpers
 * Original segment: 3ad8:0000..1e03 (7,684 bytes, 34 functions)
 */
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include "strong.h"
#include "globals.h"

#define ENT_PTR(i)   ((byte far *)&g_entities[(i)])
#define REG_PTR(i)   ((byte far *)g_temp_allocs[(i)])

/* -------------------------------------------------------------------------
 * ovr12_any_anim_active @ 3ad8:0000 (thunk 22)
 * ------------------------------------------------------------------------- */
byte far ovr12_any_anim_active(void)
{
    return (byte)(g_entity_count != 0 || g_proj_active_91d6 != 0 || g_anim_dirty != 0);
}

/* -------------------------------------------------------------------------
 * ovr12_get_terrain_y @ 3ad8:0032 (thunk 20)
 * ------------------------------------------------------------------------- */
word far ovr12_get_terrain_y(int x)
{
    if (x < 12) {
        x = 12;
    }
    if (x > 222) {
        x = 222;
    }
    return g_terrain_y[x - 12];
}

/* -------------------------------------------------------------------------
 * ovr12_clamp_ent_x @ 3ad8:005e (thunk 05)
 * ------------------------------------------------------------------------- */
int far ovr12_clamp_ent_x(int x)
{
    if (x < 0) {
        x = 0;
    }
    if (x > 210) {
        x = 210;
    }
    return x;
}

/* -------------------------------------------------------------------------
 * ovr12_ent_blocked @ 3ad8:0079 (thunk 19)
 * ------------------------------------------------------------------------- */
byte far ovr12_ent_blocked(void far *ent)
{
    byte far *e = (byte far *)ent;
    int x = *(int far *)(e + 0x00);
    int y = *(int far *)(e + 0x02);

    if ((y < 21 || e[0x25] == 1) && x <= 210 && x >= 0) {
        return ovr49_ent_collides(ent);
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr12_target_nonzero @ 3ad8:00b7 (thunk 18)
 * ------------------------------------------------------------------------- */
byte far ovr12_target_nonzero(byte far *p)
{
    return (byte)(*p != 0);
}

/* -------------------------------------------------------------------------
 * ovr12_find_attack_target @ 3ad8:00ce (thunk 17)
 * Scans ground and air collision grids in front of ent for an enemy target.
 * ------------------------------------------------------------------------- */
byte far ovr12_find_attack_target(void far *ent, byte far *out_id)
{
    byte far *e = (byte far *)ent;
    int x = *(int far *)(e + 0x00);
    int y = *(int far *)(e + 0x02);
    byte side;
    SpriteDesc far *spr;
    byte far *udef;
    int row_base, row, drow;
    int col_start, col_end;
    signed char step_x, step_y;

    if (y >= 21) {
        *out_id = 0;
        return 0;
    }

    side = e[0x2F];
    spr = ((DisplayEntity far *)e)->frames[e[0x12]];
    udef = *(byte far * far *)(e + 0x1D);

    row_base = y >> 1;
    if (row_base < 0) {
        row_base = 0;
    }
    if (row_base > 9) {
        row_base = 9;
    }

    if (e[0x0F] == 0) {
        step_x = 1;
        col_start = (((int)(signed char)udef[0x21] + spr->half_width + x) >> 1) - 1;
        col_end = col_start + (((int)(signed char)udef[0x22] - (int)(signed char)udef[0x21]) >> 1);
    } else {
        step_x = -1;
        col_start = ((-spr->half_width - (int)(signed char)udef[0x21] + x) >> 1) + 1;
        col_end = col_start - (((int)(signed char)udef[0x22] - (int)(signed char)udef[0x21]) >> 1);
    }

    if (col_start < 0) {
        col_start = 0;
    }
    if (col_end < 0) {
        col_end = 0;
    }
    if (col_start > 104) {
        col_start = 104;
    }
    if (col_end > 104) {
        col_end = 104;
    }

    for (;;) {
        for (drow = 0; drow <= ((int)(signed char)udef[0x23] >> 1); drow++) {
            step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                row = row_base + drow * (int)step_y;
                if (row >= 0 && row < 10) {
                    byte g = g_ent_grid_gnd[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        byte far *te = ENT_PTR(g - 1);
                        if (te[0x2F] != side && te[0x24] == 0) {
                            *out_id = g;
                            if (ovr12_target_nonzero(out_id)) {
                                return *out_id;
                            }
                        }
                    }
                    g = g_ent_grid_air[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        byte far *te = ENT_PTR(g - 1);
                        if (te[0x2F] != side && te[0x24] == 0) {
                            *out_id = g;
                            return *out_id;
                        }
                    }
                }
                step_y += 2;
            }
        }
        if (col_start == col_end) {
            break;
        }
        col_start += step_x;
    }

    *out_id = 0;
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr12_find_heal_target @ 3ad8:0426 (thunk 16)
 * Finds a wounded friendly entity (or self) within healing range.
 * ------------------------------------------------------------------------- */
byte far ovr12_find_heal_target(void far *ent, byte far *out_id, char self_idx)
{
    byte far *e = (byte far *)ent;
    byte far *udef = *(byte far * far *)(e + 0x1D);
    int x = *(int far *)(e + 0x00);
    int y = *(int far *)(e + 0x02);
    byte side;
    SpriteDesc far *spr;
    int row_base, row, drow;
    int col_start, col_end;
    signed char step_x, step_y;

    if (e[0x21] < e[0x22] &&
        (*(word far *)(e + 0x2B) & 0x0820U) == 0 &&
        (*(word far *)(udef + 0x3C) & 0x0020U) == 0) {
        *out_id = (byte)(self_idx + 1);
        return 1;
    }

    side = e[0x2F];
    spr = ((DisplayEntity far *)e)->frames[e[0x12]];

    row_base = y >> 1;
    if (row_base < 0) {
        row_base = 0;
    }
    if (row_base > 9) {
        row_base = 9;
    }

    if (e[0x0F] == 0) {
        step_x = 1;
        col_start = (((int)(signed char)udef[0x1B] + spr->half_width + x) >> 1) - 1;
        col_end = col_start + (((int)(signed char)udef[0x1C] - (int)(signed char)udef[0x1B]) >> 1);
    } else {
        step_x = -1;
        col_start = ((-spr->half_width - (int)(signed char)udef[0x1B] + x) >> 1) + 1;
        col_end = col_start - (((int)(signed char)udef[0x1C] - (int)(signed char)udef[0x1B]) >> 1);
    }

    if (col_start < 0) {
        col_start = 0;
    }
    if (col_end < 0) {
        col_end = 0;
    }
    if (col_start > 104) {
        col_start = 104;
    }
    if (col_end > 104) {
        col_end = 104;
    }

    for (; col_start != col_end; col_start += step_x) {
        for (drow = 0; drow <= ((int)(signed char)udef[0x1D] >> 1); drow++) {
            step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                row = row_base + drow * (int)step_y;
                if (row >= 0 && row < 10) {
                    byte g = g_ent_grid_gnd[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        byte far *te = ENT_PTR(g - 1);
                        byte far *tudef = *(byte far * far *)(te + 0x1D);
                        if (te[0x21] < te[0x22] &&
                            te[0x2F] == side &&
                            tudef[0x00] == side &&
                            (*(word far *)(tudef + 0x3C) & 0x0020U) == 0) {
                            *out_id = g;
                            if (ovr12_target_nonzero(out_id)) {
                                byte far *te2 = ENT_PTR(*out_id - 1);
                                if (te2[0x21] < te2[0x22] &&
                                    (*(word far *)(te2 + 0x2B) & 0x0820U) == 0) {
                                    return g;
                                }
                            }
                        }
                    }
                    g = g_ent_grid_air[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        byte far *te = ENT_PTR(g - 1);
                        byte far *tudef = *(byte far * far *)(te + 0x1D);
                        if (te[0x21] < te[0x22] &&
                            te[0x2F] == side &&
                            tudef[0x00] == side &&
                            (*(word far *)(tudef + 0x3C) & 0x0020U) == 0) {
                            *out_id = g;
                            return g;
                        }
                    }
                }
                step_y += 2;
            }
        }
    }

    *out_id = 0;
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr12_find_nearest_enemy @ 3ad8:093e (thunk 23)
 * ------------------------------------------------------------------------- */
byte far ovr12_find_nearest_enemy(void far *ent, int far *dx_s, int far *dy_s, word far *dist)
{
    byte far *e = (byte far *)ent;
    byte side = e[0x2F];
    int ex = *(int far *)(e + 0x00);
    int ey = *(int far *)(e + 0x02);
    byte i;

    *dist = 0xFFFFU;
    for (i = 0; i < g_entity_count; i++) {
        byte far *oe = ENT_PTR(i);
        if (oe[0x2F] != side) {
            int ox = *(int far *)(oe + 0x00);
            int oy = *(int far *)(oe + 0x02);
            word d = (word)(abs(ox - ex) + abs(oy - ey));
            if (d < *dist) {
                *dist = d;
                *dx_s = ovr07_sign(ox - ex);
                *dy_s = ovr07_sign(oy - ey);
            }
        }
    }
    return (byte)(*dist != 0xFFFFU);
}

/* -------------------------------------------------------------------------
 * ovr12_reset_ent_anim @ 3ad8:0a53 (thunk 04)
 * ------------------------------------------------------------------------- */
void far ovr12_reset_ent_anim(void far *ent)
{
    byte far *e = (byte far *)ent;

    e[0x0E] = 0xFF;
    e[0x0C] = 0xFF;
    e[0x10] = 0;
    e[0x0D] = 0;
    *(word far *)(e + 0x2B) &= 0xFFF5U;
    e[0x2E] = 0;
    g_ent_step_flag = 0;
}

/* -------------------------------------------------------------------------
 * ovr12_clear_ent_state @ 3ad8:0a8d (thunk 24)
 * ------------------------------------------------------------------------- */
void far ovr12_clear_ent_state(void far *ent)
{
    ((byte far *)ent)[0x10] = 0;
    g_ent_step_flag = 0;
}

/* -------------------------------------------------------------------------
 * ovr12_end_ent_attack @ 3ad8:0a9f (thunk 25)
 * ------------------------------------------------------------------------- */
void far ovr12_end_ent_attack(void far *ent)
{
    byte far *e = (byte far *)ent;
    byte far *udef = *(byte far * far *)(e + 0x1D);

    if ((*(word far *)(udef + 0x40) & 4U) == 0) {
        ovr12_reset_ent_anim(ent);
    }
}

/* -------------------------------------------------------------------------
 * ovr12_format_unit_title @ 3ad8:0ac0 (thunk 03)
 * Prepends active status prefix (charmed, turned, stoned, etc.) to unit name.
 * ------------------------------------------------------------------------- */
char far * far ovr12_format_unit_title(void far *ent, char far *dst)
{
    byte far *e = (byte far *)ent;
    word flags = *(word far *)(e + 0x2B);
    byte far *unit = *(byte far * far *)(e + 0x17);
    UnitDef far *udef = *(UnitDef far * far *)(e + 0x1D);

    if ((flags & 0x0020U) != 0) {
        return ovr17_vsprintf_ret(dst, "charmed %s", udef->name);
    }
    if ((flags & 0x0004U) != 0) {
        return ovr17_vsprintf_ret(dst, "turned %s", udef->name);
    }
    if ((flags & 0x0800U) != 0) {
        return ovr17_vsprintf_ret(dst, "stoned %s", udef->name);
    }
    if ((*(word far *)(unit + 0x14) & 0x0001U) != 0) {
        return ovr17_vsprintf_ret(dst, "diseased %s", udef->name);
    }
    if ((flags & 0x0200U) != 0) {
        return ovr17_vsprintf_ret(dst, "paralyzed %s", udef->name);
    }
    if ((flags & 0x0080U) != 0) {
        return ovr17_vsprintf_ret(dst, "sleeping %s", udef->name);
    }
    if ((flags & 0x0040U) != 0) {
        return ovr17_vsprintf_ret(dst, "held %s", udef->name);
    }
    return udef->name;
}

/* -------------------------------------------------------------------------
 * ovr12_get_stat_mod @ 3ad8:0c1e (thunk 06)
 * D&D ability score modifier (-3..+3).
 * ------------------------------------------------------------------------- */
signed char far ovr12_get_stat_mod(byte reg_idx, byte stat_id)
{
    byte val = REG_PTR(reg_idx)[0x29 + stat_id];

    if (val < 4) {
        return -3;
    }
    if (val < 6) {
        return -2;
    }
    if (val < 9) {
        return -1;
    }
    if (val < 13) {
        return 0;
    }
    if (val < 16) {
        return 1;
    }
    if (val < 18) {
        return 2;
    }
    return 3;
}

/* -------------------------------------------------------------------------
 * ovr12_get_unit_weapon_bonus @ 3ad8:0c7c (thunk 08)
 * ------------------------------------------------------------------------- */
signed char far ovr12_get_unit_weapon_bonus(void far *unit)
{
    signed char v = (signed char)(((byte far *)unit)[0x36] % 6);

    if (v > 3) {
        v -= 6;
    }
    return v;
}

/* -------------------------------------------------------------------------
 * ovr12_get_weapon_bonus @ 3ad8:0c9f (thunk 07)
 * ------------------------------------------------------------------------- */
signed char far ovr12_get_weapon_bonus(void far *ent)
{
    byte far *unit = *(byte far * far *)((byte far *)ent + 0x17);
    signed char v = (signed char)(unit[0x36] % 6);

    if (v > 3) {
        v -= 6;
    }
    return v;
}

/* -------------------------------------------------------------------------
 * ovr12_get_ac_bonus @ 3ad8:0cc6 (thunk 11)
 * ------------------------------------------------------------------------- */
signed char far ovr12_get_ac_bonus(void far *unit)
{
    signed char v = (signed char)((((byte far *)unit)[0x36] / 6) % 6);

    if (v > 4) {
        v -= 6;
    }
    return v;
}

/* -------------------------------------------------------------------------
 * ovr12_get_armor_bonus @ 3ad8:0cef (thunk 10)
 * ------------------------------------------------------------------------- */
signed char far ovr12_get_armor_bonus(void far *ent)
{
    byte far *unit = *(byte far * far *)((byte far *)ent + 0x17);
    signed char v = (signed char)((unit[0x36] / 6) % 6);

    if (v > 4) {
        v -= 6;
    }
    return v;
}

/* -------------------------------------------------------------------------
 * ovr12_ent_can_act @ 3ad8:0d1c (thunk 26)
 * ------------------------------------------------------------------------- */
byte far ovr12_ent_can_act(void far *ent)
{
    byte far *e = (byte far *)ent;

    if ((signed char)e[0x0E] == -1) {
        if ((signed char)e[0x10] < 2 || e[0x10] == 4) {
            return 1;
        }
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr12_ent_facing_other @ 3ad8:0d4d (thunk 27)
 * ------------------------------------------------------------------------- */
byte far ovr12_ent_facing_other(void far *other, void far *ent)
{
    int ox = *(int far *)other;
    byte far *e = (byte far *)ent;
    int ex = *(int far *)e;

    if (ox < ex) {
        if (e[0x0F] != 0) {
            return 1;
        }
    } else if (e[0x0F] == 0) {
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr12_step_projectile @ 3ad8:0d82 (thunk 28)
 * Advances an in-flight projectile/missile toward its target display entity.
 * ------------------------------------------------------------------------- */
void far ovr12_step_projectile(void far *ent, void far *spec, void far *frame)
{
    byte far *e = (byte far *)ent;
    byte far *sp = (byte far *)spec;
    byte far *fr = (byte far *)frame;
    byte tgt_idx = e[0x0C];
    byte far *te = ENT_PTR(tgt_idx);
    SpriteDesc far *tspr = ((DisplayEntity far *)te)->frames[te[0x12]];
    int dx, dy;
    int max_x, max_y;

    if (tspr == NULL) {
        fatal_error(0x12);
    }

    dx = *(int far *)(te + 0x26) - *(int far *)(e + 0x08);
    dy = (*(int far *)(te + 0x28) - (int)e[0x0A]) - (tspr->height >> 1);

    if (abs(dx) < 4 && abs(dy) < 4) {
        ovr41_finish_attack(ent, (int)tgt_idx);
        g_ent_step_flag = 3;
        ovr12_reset_ent_anim(ent);
        return;
    }

    max_y = *(int far *)(sp + 0x11);
    if (dy < -max_y) {
        dy = -max_y;
    } else if (dy > max_y) {
        dy = max_y;
    }
    if (fr[5] != 0) {
        e[0x0A] = (byte)(e[0x0A] + (signed char)dy);
    }

    max_x = *(int far *)(sp + 0x0F);
    if (dx > max_x) {
        dx = max_x;
    } else if (dx < -max_x) {
        dx = -max_x;
    }

    if ((sp[0x1C] & 4) == 0 &&
        (*(int far *)(te + 0x28) - (int)e[0x0A] != (tspr->height >> 1) ||
         (e[0x0B] == 0 && dx < 0) ||
         (e[0x0B] != 0 && dx > 0))) {
        dx = (e[0x0B] == 0) ? max_x : -max_x;
    }

    if (fr[5] != 0) {
        *(int far *)(e + 0x08) += dx;
    }

    dx = *(int far *)(te + 0x26) - *(int far *)(e + 0x08);
    dy = (*(int far *)(te + 0x28) - (int)e[0x0A]) - (tspr->height >> 1);

    if (abs(dx) < 4 && abs(dy) < 4) {
        ovr41_finish_attack(ent, (int)tgt_idx);
        g_ent_step_flag = 5;
        ovr12_reset_ent_anim(ent);
    } else if (*(int far *)(e + 0x08) < -14 || *(int far *)(e + 0x08) > 224) {
        g_ent_step_flag = 4;
        ovr12_reset_ent_anim(ent);
    } else {
        e[0x0E]++;
        if (e[0x0E] >= sp[0x1B]) {
            if ((signed char)sp[0x1A] == -1) {
                ovr12_reset_ent_anim(ent);
                g_ent_step_flag = 6;
            } else {
                e[0x0E] = sp[0x1A];
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_draw_ent_fx @ 3ad8:1035 (thunk 29)
 * Renders overlay status/spell FX sprite on display entity ent_idx.
 * ------------------------------------------------------------------------- */
void far ovr12_draw_ent_fx(byte ent_idx, RectSeg far *clip)
{
    byte far *e = ENT_PTR(ent_idx);
    AnimTable far *at = *(AnimTable far * far *)(e + 0x13);
    SpriteDesc far *base_spr = (SpriteDesc far *)at->specs[e[0x12]];
    byte fx_id = e[0x30];
    byte far *fx_spec;
    byte far *frame_hdr;
    int sy;

    if (at->specs[fx_id] == NULL) {
        at = g_fx_anim_table;
    }
    fx_spec = (byte far *)at->specs[fx_id];
    frame_hdr = (byte far *)ovr17_get_frame(at->frames[fx_id], e[0x31]);

    if (fx_id == 13) {
        sy = *(int far *)(e + 0x28);
    } else if (fx_id == 12) {
        sy = *(int far *)(e + 0x28) - base_spr->height;
    } else {
        sy = *(int far *)(e + 0x28) - (base_spr->height >> 1);
    }

    ovr06_blit(frame_hdr + 6, *(int far *)(e + 0x26), sy, clip, 16, (char)e[0x33]);

    e[0x31]++;
    if (e[0x31] >= fx_spec[0x1B]) {
        if ((signed char)fx_spec[0x1A] == -1) {
            e[0x30] = 0;
        } else {
            e[0x31] = fx_spec[0x1A];
        }
    }
    ovr12_refresh_ent_fx(e);
}

/* -------------------------------------------------------------------------
 * ovr12_refresh_ent_fx @ 3ad8:11c1 (thunk 14)
 * Restarts persistent status FX loops (web = 13, sleep = 12).
 * ------------------------------------------------------------------------- */
void far ovr12_refresh_ent_fx(void far *ent)
{
    byte far *e = (byte far *)ent;

    if (e[0x30] == 0) {
        word flags = *(word far *)(e + 0x2B);
        if ((flags & 0x0100U) != 0) {
            e[0x30] = 13;
            e[0x31] = 5;
        } else if ((flags & 0x0080U) != 0) {
            e[0x30] = 12;
            e[0x31] = 0;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_reorder_ent_grid @ 3ad8:120b (thunk 30)
 * Remaps entity IDs in collision grids and target slots after depth move.
 * ------------------------------------------------------------------------- */
void far ovr12_reorder_ent_grid(int old_idx, int new_idx)
{
    int r, c, i;

    if (old_idx < new_idx) {
        for (r = 0; r < 10; r++) {
            for (c = 0; c < 105; c++) {
                byte v = g_ent_grid_gnd[r][c];
                if ((int)v > old_idx + 1 && (int)v <= new_idx + 1) {
                    g_ent_grid_gnd[r][c] = (byte)(v - 1);
                } else if ((int)v == old_idx + 1) {
                    g_ent_grid_gnd[r][c] = (byte)(new_idx + 1);
                }

                v = g_ent_grid_air[r][c];
                if ((int)v > old_idx + 1 && (int)v <= new_idx + 1) {
                    g_ent_grid_air[r][c] = (byte)(v - 1);
                } else if ((int)v == old_idx + 1) {
                    g_ent_grid_air[r][c] = (byte)(new_idx + 1);
                }
            }
        }
        for (i = 0; i < (int)g_entity_count; i++) {
            byte far *e = ENT_PTR(i);
            if ((signed char)e[0x0C] != -1) {
                byte t = e[0x0C];
                if ((int)t > old_idx && (int)t <= new_idx) {
                    e[0x0C] = (byte)(t - 1);
                } else if ((int)t == old_idx) {
                    e[0x0C] = (byte)new_idx;
                }
            }
        }
    } else {
        for (r = 0; r < 10; r++) {
            for (c = 0; c < 105; c++) {
                byte v = g_ent_grid_gnd[r][c];
                if ((int)v >= new_idx + 1 && (int)v < old_idx + 1) {
                    g_ent_grid_gnd[r][c] = (byte)(v + 1);
                } else if ((int)v == old_idx + 1) {
                    g_ent_grid_gnd[r][c] = (byte)(new_idx + 1);
                }

                v = g_ent_grid_air[r][c];
                if ((int)v >= new_idx + 1 && (int)v < old_idx + 1) {
                    g_ent_grid_air[r][c] = (byte)(v + 1);
                } else if ((int)v == old_idx + 1) {
                    g_ent_grid_air[r][c] = (byte)(new_idx + 1);
                }
            }
        }
        for (i = 0; i < (int)g_entity_count; i++) {
            byte far *e = ENT_PTR(i);
            if ((signed char)e[0x0C] != -1) {
                byte t = e[0x0C];
                if ((int)t >= new_idx && (int)t < old_idx) {
                    e[0x0C] = (byte)(t + 1);
                } else if ((int)t == old_idx) {
                    e[0x0C] = (byte)new_idx;
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_clear_ent_from_grid @ 3ad8:15bd (thunk 31)
 * Removes 1-based ent_id from both collision grids and decrements higher IDs.
 * ------------------------------------------------------------------------- */
void far ovr12_clear_ent_from_grid(int ent_id)
{
    int r, c;

    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            byte v = g_ent_grid_gnd[r][c];
            if (v <= g_entity_count && (int)v > ent_id) {
                g_ent_grid_gnd[r][c] = (byte)(v - 1);
            } else if ((int)v == ent_id) {
                g_ent_grid_gnd[r][c] = 0;
            }

            v = g_ent_grid_air[r][c];
            if (v <= g_entity_count && (int)v > ent_id) {
                g_ent_grid_air[r][c] = (byte)(v - 1);
            } else if ((int)v == ent_id) {
                g_ent_grid_air[r][c] = 0;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_shift_ent_grid @ 3ad8:16cd (thunk 33)
 * Increments all 1-based entity IDs >= min_id in both collision grids.
 * ------------------------------------------------------------------------- */
void far ovr12_shift_ent_grid(int min_id)
{
    int r, c;

    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            byte v = g_ent_grid_gnd[r][c];
            if (v <= g_entity_count && (int)v >= min_id) {
                g_ent_grid_gnd[r][c] = (byte)(v + 1);
            }

            v = g_ent_grid_air[r][c];
            if (v <= g_entity_count && (int)v >= min_id) {
                g_ent_grid_air[r][c] = (byte)(v + 1);
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_sort_ent_depth @ 3ad8:177f (thunk 21)
 * Keeps g_entities sorted by ascending Y depth; returns 1 if moved down.
 * ------------------------------------------------------------------------- */
byte far ovr12_sort_ent_depth(int ent_idx)
{
    DisplayEntity tmp;
    int target;
    int cur_y = *(int far *)(ENT_PTR(ent_idx) + 0x02);

    if (ent_idx > 0 && *(int far *)(ENT_PTR(ent_idx - 1) + 0x02) > cur_y) {
        target = ent_idx;
        do {
            target--;
        } while (target > 0 && *(int far *)(ENT_PTR(target - 1) + 0x02) > cur_y);

        memcpy(&tmp, &g_entities[ent_idx], sizeof(DisplayEntity));
        memmove(&g_entities[target + 1], &g_entities[target],
                (size_t)(ent_idx - target) * sizeof(DisplayEntity));
        memcpy(&g_entities[target], &tmp, sizeof(DisplayEntity));
        ovr12_reorder_ent_grid(ent_idx, target);
        return 0;
    }

    if (ent_idx + 1 < (int)g_entity_count &&
        *(int far *)(ENT_PTR(ent_idx + 1) + 0x02) < cur_y) {
        target = ent_idx + 1;
        while (target + 1 < (int)g_entity_count &&
               *(int far *)(ENT_PTR(target + 1) + 0x02) < cur_y) {
            target++;
        }
        memcpy(&tmp, &g_entities[ent_idx], sizeof(DisplayEntity));
        memmove(&g_entities[ent_idx], &g_entities[ent_idx + 1],
                (size_t)(target - ent_idx) * sizeof(DisplayEntity));
        memcpy(&g_entities[target], &tmp, sizeof(DisplayEntity));
        ovr12_reorder_ent_grid(ent_idx, target);
        return 1;
    }

    return 0;
}

/* -------------------------------------------------------------------------
 * ovr12_notify_unit_moved @ 3ad8:196b (thunk 02)
 * Marks display entities attached to unit as exiting/re-evaluating.
 * ------------------------------------------------------------------------- */
void far ovr12_notify_unit_moved(void far *unit)
{
    int i;

    for (i = 0; i < (int)g_entity_count; i++) {
        byte far *e = ENT_PTR(i);
        if (*(void far * far *)(e + 0x17) == unit) {
            if (e[0x25] < 2) {
                e[0x25] = 1;
            }
            e[0x04] = 0;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_draw_entities @ 3ad8:19e0 (thunk 01)
 * Captures viewport backdrop strips, syncs visible entities, and renders them.
 * ------------------------------------------------------------------------- */
void far ovr12_draw_entities(void)
{
    if (g_temp_buf_7e3 != NULL) {
        ovr17_free(g_temp_buf_7e3);
    }
    if (g_temp_buf_7e7 != NULL) {
        ovr17_free(g_temp_buf_7e7);
    }

    g_sub_err = 0x28;
    ovr11_purge_sound((char)(g_suppress_msgs == 0));

    g_temp_buf_7e3 = ovr06_capture_rle((byte far *)MK_FP(g_view_rect.seg, 0), 12, 7, 222, 77);
    g_temp_buf_7e7 = ovr06_capture_rle((byte far *)MK_FP(g_view_rect.seg, 0), 12, 78, 222, 150);
    g_sub_err = 0x29;

    if (g_entities_dirty != 0) {
        ovr15_sync_view_entities();
    }
    g_entities_dirty = 0;
    g_combat_msg_seg = g_view_rect.seg;
    g_sub_err = 0x2A;

    ovr49_render_entities();
    if (ovr12_any_anim_active()) {
        g_ent_anim_active = 1;
    }
}

/* -------------------------------------------------------------------------
 * ovr12_step_entities @ 3ad8:1ad8 (thunk 00)
 * Double-buffers one animation tick of the 3D viewport entities to VGA.
 * ------------------------------------------------------------------------- */
void far ovr12_step_entities(void)
{
    RectSeg view_clip = { 12, 7, 222, 150, VGA_SEG };

    g_ent_map_dirty = 0;
    if (ovr12_any_anim_active()) {
        g_ent_anim_active = 1;
    }

    if (g_ent_anim_active != 0 && g_map_overlay_mode == 0) {
        g_ent_frame_skip++;
        if (g_ent_frame_skip >= 3) {
            void far *aligned;
            g_fli_buf = ovr17_alloc(0xFA0FUL);
            aligned = ovr03_align_seg(g_fli_buf);
            g_combat_msg_seg = FP_SEG(aligned);
            view_clip.seg = g_combat_msg_seg;

            if (!ovr12_any_anim_active()) {
                g_ent_anim_active = 0;
            }
            ovr49_render_entities();
            g_ent_frame_skip = 0;
            ovr12_draw_sparkle();

            ovr08_show_cursor(&view_clip);
            ovr00_vga_blit_rect(12, 7, 222, 150, g_combat_msg_seg, VGA_SEG);
            ovr08_flush_cursor();
            ovr17_free(g_fli_buf);

            if (g_ent_map_dirty != 0) {
                ovr10_refresh_2d_views();
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_cleric_turn_rank @ 3ad8:1bc1 (thunk 09)
 * Maps cleric level (1..36) to turn-undead table column.
 * ------------------------------------------------------------------------- */
byte far ovr12_cleric_turn_rank(byte level)
{
    if (level > 8) {
        if (level <= 16) {
            level = (byte)(((int)(level - 9) >> 1) + 9);
        } else {
            level = (byte)(((int)(level - 17) >> 2) + 13);
        }
    }
    return level;
}

/* -------------------------------------------------------------------------
 * ovr12_can_turn_undead_hd @ 3ad8:1bf5 (thunk 32)
 * ------------------------------------------------------------------------- */
byte far ovr12_can_turn_undead_hd(byte undead_hd, byte cleric_lv)
{
    if (undead_hd == 0) {
        return 0;
    }
    return (byte)((word)(ovr12_cleric_turn_rank(cleric_lv) + 2) >= (word)undead_hd);
}

/* -------------------------------------------------------------------------
 * ovr12_find_turn_target @ 3ad8:1c26 (thunk 13)
 * Scans visible entities for a turnable undead opponent.
 * ------------------------------------------------------------------------- */
byte far ovr12_find_turn_target(void far *ent, byte far *out_id)
{
    byte far *e = (byte far *)ent;
    byte far *unit = *(byte far * far *)(e + 0x17);
    int i;

    if ((*(word far *)(e + 0x2B) & 1U) != 0) {
        return 0;
    }

    for (i = 0; i < (int)g_entity_count; i++) {
        byte far *te = ENT_PTR(i);
        byte far *tudef = *(byte far * far *)(te + 0x1D);
        if (te[0x2F] != e[0x2F] &&
            (*(word far *)(te + 0x2B) & 0x0AE4U) == 0 &&
            te[0x24] == 0 &&
            ovr12_can_turn_undead_hd(tudef[0x42], unit[0x0F])) {
            *(word far *)(e + 0x2B) |= 3U;
            *out_id = (byte)(i + 1);
            ovr11_play_sound_pan(0x3B, 0, (word)ovr11_screen_x_to_pan((int far *)ent));
            return 1;
        }
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr12_draw_sparkle @ 3ad8:1d0c (thunk 12)
 * Blits the active selection sparkle frame into g_combat_msg_seg.
 * ------------------------------------------------------------------------- */
void far ovr12_draw_sparkle(void)
{
    if (g_sparkle_suppress != 0 && g_sparkle_frame != 0 && g_sparkle_frame <= 4) {
        ovr06_blit_rle(g_ui_strip_8b75[g_sparkle_frame - 1],
                       (word)(g_sel_ent_x + g_sel_ent_y * 320),
                       g_combat_msg_seg);
        g_sparkle_frame++;
        if (g_sparkle_frame > 4) {
            g_sparkle_frame = 0;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr12_weapon_hits_target @ 3ad8:1da5 (thunk 15)
 * Checks if attacker's magical weapon bonus can damage target monster.
 * ------------------------------------------------------------------------- */
byte far ovr12_weapon_hits_target(void far *atk, void far *def)
{
    byte far *audef = *(byte far * far *)((byte far *)atk + 0x1D);
    byte far *dudef = *(byte far * far *)((byte far *)def + 0x1D);
    signed char bonus;

    if ((*(word far *)(audef + 0x3C) & 2U) == 0) {
        return 1;
    }

    bonus = ovr12_get_weapon_bonus(atk);
    if ((*(word far *)(dudef + 0x40) & 0x0040U) != 0 && bonus <= 1) {
        return 0;
    }
    if ((*(word far *)(dudef + 0x3E) & 0x0008U) != 0 && bonus <= 0) {
        return 0;
    }
    return 1;
}
