/*
 * OVR_49: Entity AI, collision grid, animation selection & battle renderer
 * Original overlay: OVR_49 (16,332 bytes, 9 functions, 2 CS switches)
 */
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define ENT_PTR(i)   ((byte far *)&g_entities[i])
#define UNIT_PTR(i)  ((byte far *)g_units + (word)(i) * 0x37U)
#define ENT_DEF(e)   (*(UnitDef far * far *)((byte far *)(e) + 0x1d))
#define ENT_UNIT(e)  (*(byte far * far *)((byte far *)(e) + 0x17))
#define ENT_ATBL(e)  (*(AnimTable far * far *)((byte far *)(e) + 0x13))
#define UDEF_W3C(d)  (*(word far *)((byte far *)(d) + 0x3c))
#define UDEF_W3E(d)  (*(word far *)((byte far *)(d) + 0x3e))
#define UDEF_W40(d)  (*(word far *)((byte far *)(d) + 0x40))

static byte far ovr49_find_spell_target(void far *ent, byte far *out_id);
static byte far ovr49_find_melee_target(void far *ent, byte far *out_id);
static void far ovr49_think_entity(void far *ent, byte ent_idx);
static byte far ovr49_is_fleeing(void far *ent);

/*
 * ovr49_find_spell_target @ 80e0:0000 (thunk 06)
 */
static byte far ovr49_find_spell_target(void far *ent_p, byte far *out_id)
{
    byte far *e = (byte far *)ent_p;
    UnitDef far *def = ENT_DEF(e);
    AnimTable far *tbl = ENT_ATBL(e);
    byte far *spec;
    byte side;
    int row, x_start, x_end, dy, r;
    signed char step_x, sgn_y;
    byte tid;

    if (def->stats[0x1f] == 0) {
        *out_id = 0;
        return 0;
    }
    side = e[0x2f];
    spec = (byte far *)tbl->specs[e[0x12]];
    row = (*(int far *)(e + 2)) >> 1;
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    if (e[0x0f] == 0) {
        step_x = 1;
        x_start = (((int)(signed char)def->stats[0x1e] + *(int far *)(spec + 0x17) +
                    *(int far *)(e + 0)) >> 1) - 1;
        x_end = x_start + (((int)(signed char)def->stats[0x1f] -
                            (int)(signed char)def->stats[0x1e]) >> 1);
    } else {
        step_x = -1;
        x_start = (((-*(int far *)(spec + 0x17) - (int)(signed char)def->stats[0x1e]) +
                    *(int far *)(e + 0)) >> 1) + 1;
        x_end = x_start - (((int)(signed char)def->stats[0x1f] -
                            (int)(signed char)def->stats[0x1e]) >> 1);
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start += (int)step_x) {
        for (dy = 0; dy <= ((int)(signed char)def->stats[0x20] >> 1); dy++) {
            sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                r = row + dy * (int)sgn_y;
                if (r >= 0 && r < 10) {
                    tid = g_ent_grid_gnd[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        ENT_PTR(tid - 1)[0x2f] != side &&
                        ENT_PTR(tid - 1)[0x24] == 0) {
                        *out_id = tid;
                        if (ovr12_target_nonzero(out_id)) {
                            return *out_id;
                        }
                    }
                    tid = g_ent_grid_air[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        ENT_PTR(tid - 1)[0x2f] != side &&
                        ENT_PTR(tid - 1)[0x24] == 0) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y += 2;
            }
        }
    }
    *out_id = 0;
    return 0;
}

/*
 * ovr49_find_melee_target @ 80e0:036e (thunk 07)
 */
static byte far ovr49_find_melee_target(void far *ent_p, byte far *out_id)
{
    byte far *e = (byte far *)ent_p;
    UnitDef far *def = ENT_DEF(e);
    AnimTable far *tbl = ENT_ATBL(e);
    byte far *spec;
    byte side;
    int row, x_start, x_end, dy, r;
    signed char step_x, sgn_y;
    byte tid;

    if (def->stats[0x1c] == 0) {
        *out_id = 0;
        return 0;
    }
    side = e[0x2f];
    spec = (byte far *)tbl->specs[e[0x12]];
    row = (*(int far *)(e + 2)) >> 1;
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    if (e[0x0f] == 0) {
        step_x = 1;
        x_start = (((int)(signed char)def->stats[0x1b] + *(int far *)(spec + 0x17) +
                    *(int far *)(e + 0)) >> 1) - 1;
        x_end = x_start + (((int)(signed char)def->stats[0x1c] -
                            (int)(signed char)def->stats[0x1b]) >> 1);
    } else {
        step_x = -1;
        x_start = (((-*(int far *)(spec + 0x17) - (int)(signed char)def->stats[0x1b]) +
                    *(int far *)(e + 0)) >> 1) + 1;
        x_end = x_start - (((int)(signed char)def->stats[0x1c] -
                            (int)(signed char)def->stats[0x1b]) >> 1);
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start += (int)step_x) {
        for (dy = 0; dy <= ((int)(signed char)def->stats[0x1d] >> 1); dy++) {
            sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                r = row + dy * (int)sgn_y;
                if (r >= 0 && r < 10) {
                    tid = g_ent_grid_gnd[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        ENT_PTR(tid - 1)[0x2f] != side &&
                        ENT_PTR(tid - 1)[0x24] == 0) {
                        *out_id = tid;
                        if (ovr12_target_nonzero(out_id)) {
                            return *out_id;
                        }
                    }
                    tid = g_ent_grid_air[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        ENT_PTR(tid - 1)[0x2f] != side &&
                        ENT_PTR(tid - 1)[0x24] == 0) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y += 2;
            }
        }
    }
    *out_id = 0;
    return 0;
}

/*
 * ovr49_ent_collides @ 80e0:06dc (thunk 02)
 */
byte far ovr49_ent_collides(void far *ent_p)
{
    byte far *e = (byte far *)ent_p;
    AnimTable far *tbl = ENT_ATBL(e);
    byte far *spec = (byte far *)tbl->specs[e[0x12]];
    int row, x1, x2;

    row = (*(int far *)(e + 2)) >> 1;
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    x1 = (*(int far *)(e + 0) - *(int far *)(spec + 0x17)) >> 1;
    x2 = (*(int far *)(e + 0) + *(int far *)(spec + 0x17)) >> 1;
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    if (x2 < x1) {
        fatal_error(0x1e);
    }

    if (e[0x11] == 0) {
        for (; x1 <= x2; x1++) {
            if (g_ent_grid_gnd[row][x1] != 0 || g_ent_grid_gnd[row + 1][x1] != 0) {
                return 1;
            }
        }
    } else {
        for (; x1 <= x2; x1++) {
            if (g_ent_grid_air[row][x1] != 0 ||
                g_ent_grid_air[row + 1][x1] != 0 ||
                g_ent_grid_air[row + 2][x1] != 0) {
                return 1;
            }
        }
    }
    return 0;
}

/*
 * ovr49_col_blocked @ 80e0:0849 (thunk 03)
 */
byte far ovr49_col_blocked(int col)
{
    if (col < 0 || col > 0xd2) {
        return 0;
    }
    return (g_terrain_land[col] == 0) ? 1 : 0;
}

/*
 * ovr49_think_entity @ 80e0:0874 (thunk 04)
 */
static void far ovr49_think_entity(void far *ent_p, byte ent_idx)
{
    byte far *e = (byte far *)ent_p;
    UnitDef far *def = ENT_DEF(e);
    byte tid;
    int dx_s, dy_s;
    word dist;
    char title[80];
    char msg[80];

    if (e[0x24] != 0 || (signed char)e[0x0e] != -1) {
        return;
    }

    /* Paralyze recovery */
    if ((*(word far *)(e + 0x2b) & 0x0200U) != 0 && ovr17_rand_range(0x0c) == 0) {
        *(word far *)(e + 0x2b) &= 0xfdffU;
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s is no longer paralyzed.",
                ovr15_capitalize_temp(ovr12_format_unit_title(e, title))),
            g_combat_msg_seg);
        ovr41_inc_unit_count(e);
        ovr14_refresh_bottom_bar();
    }

    /* Web recovery */
    if ((*(word far *)(e + 0x2b) & 0x0100U) != 0 &&
        (ovr17_rand_range(0x40) == 0 ||
         ((UDEF_W40(def) & 0x2000U) != 0 && ovr17_rand_range(0x20) == 0))) {
        *(word far *)(e + 0x2b) &= 0xfeffU;
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s breaks free of the web.",
                ovr15_capitalize_temp(ovr12_format_unit_title(e, title))),
            g_combat_msg_seg);
        e[0x30] = 0;
        ovr12_refresh_ent_fx(e);
        ovr14_refresh_bottom_bar();
    }

    if ((*(word far *)(e + 0x2b) & 0x0bc0U) != 0) {
        e[0x04] = 0;
        e[0x05] = 0;
        e[0x10] = 0;
        return;
    }

    if ((signed char)e[0x05] >= 0 && *(int far *)(e + 2) >= 0x15 && !ovr49_is_fleeing(e)) {
        e[0x05] = (byte)-1;
        if ((signed char)e[0x04] == 0) {
            e[0x04] = (byte)((int)ovr17_rand_range(3) - 1);
        }
        return;
    }

    if (ovr49_is_fleeing(e)) {
        if (e[0x25] != 2 &&
            (((signed char)e[0x05] == 0 && (signed char)e[0x04] == 0 && ovr17_rand_range(4) == 0) ||
             ((signed char)e[0x05] < 0 || e[0x25] != 1 || ovr17_rand_range(8) == 0))) {
            e[0x25] = 1;
            e[0x05] = (byte)ovr17_rand_range(2);
            e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
            if (*(int far *)(e + 0) < 0x2a) {
                e[0x04] = (byte)-1;
            } else if (*(int far *)(e + 0) < 0xb5) {
                e[0x05] = 1;
            } else {
                e[0x04] = 1;
            }
        }
        return;
    }

    /* Flying entity AI */
    if (e[0x11] != 0 && ovr12_ent_can_act(e)) {
        if ((UDEF_W3C(def) & 0x0400U) != 0 && *(int far *)(e + 2) <= 0x14 &&
            ovr49_find_spell_target(e, &tid) &&
            *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14 &&
            ovr27_should_cast_spell(e, (int)tid - 1)) {
            e[0x10] = 2;
            *(word far *)(e + 6) = 0;
            e[0x0c] = (byte)(tid - 1);
            e[0x0d] = 1;
        } else if (*(int far *)(e + 2) <= 0x14 &&
                   ovr27_roll_cast_stat(e, 3) &&
                   ovr49_find_melee_target(e, &tid) &&
                   *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14) {
            e[0x10] = 2;
            *(word far *)(e + 6) = 0;
            e[0x0c] = (byte)(tid - 1);
            e[0x0d] = 0;
        } else if ((UDEF_W3E(def) & 0x0200U) != 0 && *(int far *)(e + 2) <= 0x14 &&
                   ovr12_find_attack_target(e, &tid) &&
                   *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14) {
            e[0x10] = 2;
            *(word far *)(e + 6) = 0;
            e[0x0c] = (byte)(tid - 1);
            e[0x0d] = 4;
        } else if ((UDEF_W40(def) & 1U) != 0 && *(int far *)(e + 2) <= 0x14 &&
                   ovr12_find_attack_target(e, &tid) &&
                   *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14) {
            e[0x10] = 2;
            *(word far *)(e + 6) = 0;
            e[0x0c] = (byte)(tid - 1);
            e[0x0d] = 5;
        } else if ((((signed char)e[0x04] > 0 && *(int far *)(e + 0) > 0xaa) ||
                    ((signed char)e[0x04] < 0 && *(int far *)(e + 0) < 0x34)) &&
                   ovr17_rand_range(8) == 0) {
            if (!ovr12_find_nearest_enemy(e, &dx_s, &dy_s, &dist)) {
                e[0x05] = 0;
            } else {
                e[0x05] = (byte)dy_s;
            }
            e[0x04] = (byte)(-(signed char)e[0x04]);
            ENT_PTR(ent_idx)[0x10] = 1;
            *(word far *)(e + 6) = 0;
        }
        return;
    }

    /* Ground entity AI */
    if (e[0x11] == 0 && ovr12_ent_can_act(e) && e[0x25] == 0 && (signed char)e[0x0e] == -1) {
        if ((UDEF_W3C(def) & 1U) != 0 && ovr27_roll_cast_stat(e, 2) &&
            ovr12_find_turn_target(e, &tid)) {
            e[0x10] = 3;
            *(word far *)(e + 6) = 0;
            e[0x0c] = (byte)(tid - 1);
            e[0x0d] = 6;
        } else if ((UDEF_W3C(def) & 1U) != 0 && ENT_UNIT(e)[0x0f] >= 2 &&
                   ovr27_roll_cast_stat(e, 2) &&
                   ovr12_find_heal_target(e, &tid, (char)ent_idx)) {
            e[0x10] = 3;
            *(word far *)(e + 6) = 0;
            e[0x0c] = (byte)(tid - 1);
            *(word far *)(e + 0x2b) |= 0x0018U;
            e[0x0d] = 0;
        } else if ((UDEF_W3C(def) & 0x0400U) != 0 && *(int far *)(e + 2) <= 0x14 &&
                   ovr49_find_spell_target(e, &tid) &&
                   *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14 &&
                   ovr27_should_cast_spell(e, (int)tid - 1)) {
            e[0x10] = 2;
            *(word far *)(e + 6) = 0;
            e[0x0c] = (byte)(tid - 1);
            e[0x0d] = 1;
        } else if (*(int far *)(e + 2) <= 0x14 && ovr27_roll_cast_stat(e, 3)) {
            if (ovr49_find_melee_target(e, &tid) &&
                *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14) {
                e[0x10] = 2;
                *(word far *)(e + 6) = 0;
                e[0x0c] = (byte)(tid - 1);
                e[0x0d] = 0;
            } else if ((UDEF_W3E(def) & 1U) != 0 &&
                       ovr12_find_attack_target(e, &tid) &&
                       *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14 &&
                       ((UDEF_W40(def) & 0x0400U) == 0 || ovr17_rand_range(0x14) == 0) &&
                       ovr12_weapon_hits_target(e, ENT_PTR(tid - 1))) {
                e[0x10] = 2;
                *(word far *)(e + 6) = 0;
                e[0x0c] = (byte)(tid - 1);
                e[0x0d] = 2;
            } else if ((UDEF_W3E(def) & 0x0200U) != 0 &&
                       ovr12_find_attack_target(e, &tid) &&
                       ((UDEF_W40(def) & 0x0400U) == 0 || ovr17_rand_range(0x14) == 0) &&
                       *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14) {
                e[0x10] = 2;
                *(word far *)(e + 6) = 0;
                e[0x0c] = (byte)(tid - 1);
                e[0x0d] = 4;
            } else if ((UDEF_W40(def) & 1U) != 0 &&
                       ovr12_find_attack_target(e, &tid) &&
                       *(int far *)(ENT_PTR(tid - 1) + 2) <= 0x14) {
                e[0x10] = 2;
                *(word far *)(e + 6) = 0;
                e[0x0c] = (byte)(tid - 1);
                e[0x0d] = 5;
            }
        } else if (*(int far *)(e + 2) <= 0x14 && ovr17_rand_range(0x20) == 0 &&
                   (UDEF_W3C(def) & 0x4000U) != 0 && e[0x10] != 4 &&
                   ENT_UNIT(e)[0x18] != 0) {
            e[0x10] = 4;
            *(word far *)(e + 6) = 0;
            ovr11_play_sound_pan(0x32, 0, (word)ovr11_screen_x_to_pan((int far *)e));
        } else if (*(int far *)(e + 2) <= 0x14 && ovr17_rand_range(8) == 0 &&
                   (UDEF_W3E(def) & 0x0040U) != 0 && e[0x10] != 5 &&
                   ovr49_find_spell_target(e, &tid) &&
                   (UDEF_W3E(ENT_DEF(ENT_PTR(tid - 1))) & 0x0080U) != 0) {
            ovr11_play_sound_pan(0x1e, 0, (word)ovr11_screen_x_to_pan((int far *)ENT_PTR(ent_idx)));
            e[0x0c] = (byte)(tid - 1);
            e[0x10] = 5;
            *(word far *)(e + 6) = 0;
        } else if (*(int far *)(e + 2) <= 0x14 && (UDEF_W3E(def) & 0x0100U) != 0 &&
                   e[0x10] != 6 &&
                   ovr49_find_spell_target(e, &tid) &&
                   ovr12_ent_facing_other(e, ENT_PTR(tid - 1)) &&
                   (*(word far *)(ENT_PTR(tid - 1) + 0x2b) & 0x0800U) == 0 &&
                   (UDEF_W3C(ENT_DEF(ENT_PTR(tid - 1))) & 4U) != 0) {
            ovr11_play_sound_pan(0x1f, 0, (word)ovr11_screen_x_to_pan((int far *)ENT_PTR(ent_idx)));
            e[0x0c] = (byte)(tid - 1);
            e[0x10] = 6;
            *(word far *)(e + 6) = 0;
            e[0x0d] = 3;
        } else if ((UDEF_W40(def) & 0x0200U) != 0 &&
                   (word)e[0x22] >= (word)e[0x21] + 3U &&
                   ovr17_rand_range(0x40) == 0) {
            e[0x21] += 3;
            ovr11_play_sound_pan(0x4a, 0, (word)ovr11_screen_x_to_pan((int far *)e));
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg,
                    "%s regenerates 3 hitpoints to a total of %d hitpoints.",
                    ovr15_capitalize_temp(ovr12_format_unit_title(e, title)),
                    (word)e[0x21]),
                g_combat_msg_seg);
        } else if ((((signed char)e[0x04] == 0 && (signed char)e[0x05] == 0) ||
                    ovr17_rand_range(8) == 0) &&
                   e[0x10] != 4) {
            if (ovr17_rand_range(0x0c) == 0) {
                if ((signed char)e[0x04] == 0 && (signed char)e[0x05] == 0) {
                    e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
                    e[0x05] = (byte)((int)ovr17_rand_range(3) - 1);
                } else {
                    e[0x04] = 0;
                    e[0x05] = 0;
                }
            } else {
                if (!ovr12_find_nearest_enemy(e, &dx_s, &dy_s, &dist)) {
                    if (ovr17_rand_range(8) == 0) {
                        if ((signed char)e[0x04] == 0) {
                            e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
                        } else {
                            e[0x04] = 0;
                        }
                    }
                    e[0x05] = 0;
                } else {
                    e[0x05] = (byte)dy_s;
                    if (dist < 0x6eU && (UDEF_W40(def) & 0x0010U) != 0) {
                        if (dist < 0x30U) {
                            if ((word)(*(int far *)(e + 0x26)) < 0x14U ||
                                (word)(*(int far *)(e + 0x26)) > 0xbeU) {
                                e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
                                e[0x05] = (byte)((int)ovr17_rand_range(3) - 1);
                            } else if (dx_s == 0) {
                                e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
                            } else {
                                e[0x04] = (byte)(-dx_s);
                            }
                        } else {
                            e[0x0f] = (dx_s < 0) ? 1 : 0;
                            e[0x04] = 0;
                            e[0x05] = 0;
                        }
                    } else if (dist < 6U) {
                        e[0x0f] = (dx_s < 0) ? 1 : 0;
                        e[0x04] = 0;
                        e[0x05] = 0;
                    } else if (dx_s == 0) {
                        e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
                    } else {
                        e[0x04] = (byte)dx_s;
                    }
                }
            }
            if (((signed char)e[0x04] > 0 && e[0x0f] != 0) ||
                ((signed char)e[0x04] < 0 && e[0x0f] == 0)) {
                e[0x10] = 1;
            } else {
                e[0x10] = 0;
            }
        }
    }
}

/*
 * ovr49_is_fleeing @ 80e0:1711 (thunk 08)
 */
static byte far ovr49_is_fleeing(void far *ent_p)
{
    byte far *e = (byte far *)ent_p;

    if (e[0x25] < 2 &&
        ((*(word far *)(e + 0x2b) & 4U) != 0 ||
         e[0x25] == 1 ||
         (e[0x2a] == 2 && g_battle_both_sides != 0))) {
        return 1;
    }
    return 0;
}

/*
 * ovr49_mark_ent_grid @ 80e0:1753 (thunk 00)
 */
void far ovr49_mark_ent_grid(byte ent_id, void far *ent_p)
{
    byte far *e = (byte far *)ent_p;
    AnimTable far *tbl = ENT_ATBL(e);
    byte far *spec = (byte far *)tbl->specs[e[0x12]];
    int row, x1, x2;
    word len;

    row = (*(int far *)(e + 2)) >> 1;
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    x1 = (*(int far *)(e + 0) - *(int far *)(spec + 0x17)) >> 1;
    x2 = (*(int far *)(e + 0) + *(int far *)(spec + 0x17)) >> 1;
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    len = (word)(x2 - x1 + 1);

    if (e[0x11] == 0) {
        memset(&g_ent_grid_gnd[row][x1], ent_id, len);
        memset(&g_ent_grid_gnd[row + 1][x1], ent_id, len);
    } else {
        memset(&g_ent_grid_air[row][x1], ent_id, len);
        memset(&g_ent_grid_air[row + 1][x1], ent_id, len);
        memset(&g_ent_grid_air[row + 2][x1], ent_id, len);
    }
}

/*
 * ovr49_update_ent_screen @ 80e0:18c4 (thunk 01)
 * Selects facing & animation slot for entity, and advances/loops frame counter.
 */
byte far ovr49_update_ent_screen(void far *ent_p)
{
    byte far *e = (byte far *)ent_p;
    AnimTable far *tbl = ENT_ATBL(e);
    byte far *spec;
    int slope, base_dir;
    byte flip = e[0x0f];
    byte anim = 0;

    slope = g_terrain_slope[ovr12_clamp_ent_x(*(int far *)(e + 0))];

    if (e[0x24] == 1) {
        if ((UDEF_W40(ENT_DEF(e)) & 2U) != 0) {
            anim = 0x12;
        } else if (e[0x11] == 0) {
            if ((signed char)e[0x04] > 0) {
                if ((signed char)e[0x05] < 0) base_dir = 0;
                else if ((signed char)e[0x05] == 0) base_dir = 1;
                else base_dir = 2;
            } else {
                if ((signed char)e[0x05] < 0) base_dir = 5;
                else if ((signed char)e[0x05] == 0) base_dir = 4;
                else base_dir = 3;
            }
            switch (((int)e[0x23] + base_dir) % 6) {
            case 0: flip = 0; anim = 2; break;
            case 1: flip = 0; anim = 0; break;
            case 2: flip = 0; anim = 1; break;
            case 3: flip = 1; anim = 1; break;
            case 4: flip = 1; anim = 0; break;
            case 5: flip = 1; anim = 2; break;
            }
        } else {
            switch (e[0x23] & 3) {
            case 0: flip = 0; anim = 4; break;
            case 1: flip = 1; anim = 5; break;
            case 2: flip = 1; anim = 4; break;
            case 3: flip = 0; anim = 5; break;
            }
        }
    } else if (e[0x24] == 2) {
        if (tbl->frames[0x12] != NULL) {
            anim = 0x12;
        } else if (e[0x11] == 0) {
            anim = 0;
        } else {
            anim = 4;
        }
    } else {
        if ((signed char)e[0x04] > 0) {
            flip = 0;
            if ((signed char)e[0x05] > 0) anim = 1;
            else if ((signed char)e[0x05] < 0) anim = 2;
            else if (slope > 7) anim = 2;
            else if (slope < -7) anim = 1;
            else anim = 0;
        } else if ((signed char)e[0x04] < 0) {
            flip = 1;
            if ((signed char)e[0x05] > 0) anim = 1;
            else if ((signed char)e[0x05] < 0) anim = 2;
            else if (slope > 7) anim = 1;
            else if (slope < -7) anim = 2;
            else anim = 0;
        } else {
            flip = e[0x0f];
            if ((signed char)e[0x05] > 0) anim = 1;
            else if ((signed char)e[0x05] < 0) anim = 2;
            else if ((*(word far *)(e + 0x2b) & 0x0100U) == 0) anim = 1;
            else {
                word r = ovr17_rand_range(3);
                if (r == 0) anim = 0;
                else if (r == 1) anim = 2;
                else if (r == 2) anim = 1;
            }
        }

        if (e[0x11] != 0) {
            anim = 4;
            if (e[0x10] == 2) {
                anim = 0x0f;
            } else if (e[0x10] == 1) {
                anim = 5;
            }
            if (tbl->frames[anim] == NULL) {
                anim = 4;
            }
        } else if (e[0x10] == 2) {
            if (e[0x0d] == 1 && tbl->frames[7] != NULL) {
                anim = 7;
            } else if (e[0x0d] == 2 && tbl->frames[0x14] != NULL) {
                anim = 0x14;
            } else {
                anim = 3;
            }
        } else if (e[0x10] == 3) {
            anim = (tbl->frames[7] != NULL) ? 7 : 3;
        } else if (e[0x10] == 1) {
            if (tbl->frames[0x11] != NULL) anim = 0x11;
        } else if (e[0x10] == 4) {
            if (tbl->frames[0x13] != NULL) anim = 0x13;
        } else if (e[0x10] == 5 || e[0x10] == 6) {
            if (tbl->frames[0x15] != NULL) anim = 0x15;
        }
    }

    if (tbl->frames[anim] == NULL) {
        anim = (e[0x11] != 0) ? 4 : 0;
    }

    if (e[0x11] == 0 && anim != 0x12 && e[0x10] == 0 &&
        (signed char)e[0x05] == 0 && (signed char)e[0x04] == 0) {
        *(word far *)(e + 6) = 0;
    }

    e[0x0f] = flip;
    e[0x12] = anim;
    spec = (byte far *)tbl->specs[anim];

    if ((signed char)spec[0x1a] == -1) {
        if ((int)spec[0x1b] <= *(int far *)(e + 6) + 1) {
            if ((UDEF_W40(ENT_DEF(e)) & 4U) != 0) {
                if ((signed char)e[0x0e] == -1) {
                    g_ent_step_flag = 1;
                    ovr12_end_ent_attack(e);
                } else {
                    e[0x10] = 0;
                }
            } else {
                e[0x10] = 0;
            }
            if ((int)spec[0x1b] <= *(int far *)(e + 6)) {
                *(word far *)(e + 6) = 0;
            }
        }
    } else if ((int)spec[0x1b] <= *(int far *)(e + 6)) {
        *(word far *)(e + 6) = (word)spec[0x1a];
    }

    return anim;
}

/*
 * ovr49_render_entities @ 80e0:1e09 (thunk 05)
 */
void far ovr49_render_entities(void)
{
    RectSeg clip = { 0x000c, 0x0007, 0x00de, 0x0096, VGA_SEG };
    int sy, sx, i, uidx;
    int old_x, old_y;
    byte sides_present[2];
    byte anim_id, fx_anim, tid;
    byte moved, in_bounds, in_depth;
    byte has_f, has_e, battle_over, any_recovered;
    word frame_idx;
    AnimTable far *tbl;
    AnimTable far *fx_tbl;
    byte far *spec;
    byte far *frame;
    byte far *e;

    g_combat_dirty = 0;
    clip.seg = g_combat_msg_seg;

    g_sub_err = 0x2b;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }

    ovr06_blit_rle(g_temp_buf_7e3, 0x08ccU, g_combat_msg_seg);
    ovr06_blit_rle(g_temp_buf_7e7, 0x618cU, g_combat_msg_seg);

    g_sub_err = 0x2c;
    ovr23_draw_3d_overlays(&clip);

    memset(sides_present, 0, 2);
    for (i = 0; i < (int)g_entity_count; i++) {
        sides_present[ENT_PTR(i)[0x2f]] = 1;
    }
    g_battle_both_sides = (sides_present[0] != 0 && sides_present[1] != 0) ? 1 : 0;

    g_sub_err = 0x2d;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }

    /* Phase 1: Think, move, collide, and depth-sort entities */
    for (i = 0; i < (int)g_entity_count; i++) {
        e = ENT_PTR(i);
        tbl = ENT_ATBL(e);
        ovr49_mark_ent_grid(0, e);
        ovr49_think_entity(e, (byte)i);

        old_x = *(int far *)(e + 0);
        old_y = *(int far *)(e + 2);
        anim_id = ovr49_update_ent_screen(e);
        spec = (byte far *)tbl->specs[anim_id];
        frame = (byte far *)ovr17_get_frame(tbl->frames[anim_id], (byte)(*(word far *)(e + 6)));

        if ((signed char)e[0x04] > 0) {
            *(int far *)(e + 0) += (int)(signed char)frame[5];
        } else if ((signed char)e[0x04] < 0) {
            *(int far *)(e + 0) -= (int)(signed char)frame[5];
        }

        moved = 1;
        if ((signed char)e[0x05] > 0) {
            *(int far *)(e + 2) += *(int far *)(spec + 0x11);
        } else if ((signed char)e[0x05] < 0) {
            *(int far *)(e + 2) -= *(int far *)(spec + 0x11);
        } else {
            moved = 0;
        }

        if (*(int far *)(e + 2) > 0x14) {
            if ((signed char)e[0x05] > 0) {
                *(int far *)(e + 2) += *(int far *)(spec + 0x11);
            } else if ((signed char)e[0x05] < 0) {
                *(int far *)(e + 2) -= *(int far *)(spec + 0x11);
            }
        }

        if (*(int far *)(e + 0) < 0 || *(int far *)(e + 0) > 0xd2 ||
            *(int far *)(e + 2) < 0 ||
            (e[0x11] == 0 && ovr49_col_blocked(*(int far *)(e + 0)))) {
            in_bounds = 0;
        } else {
            in_bounds = 1;
        }
        in_depth = (in_bounds != 0 && *(int far *)(e + 2) <= 0x14) ? 1 : 0;

        if (e[0x11] == 0) {
            sy = (int)g_terrain_y[ovr12_clamp_ent_x(*(int far *)(e + 0))] + *(int far *)(e + 2) + 3;
        } else {
            sy = (int)g_terrain_y[ovr12_clamp_ent_x(*(int far *)(e + 0))] + *(int far *)(e + 2) - 0x16;
        }
        *(int far *)(e + 0x28) = sy;

        if (e[0x10] == 5 && (signed char)e[0x0c] != -1) {
            ovr41_position_lunge(i);
        }

        if (ovr49_is_fleeing(e) && *(int far *)(e + 2) >= 0 &&
            (*(int far *)(e + 0) < 0 || *(int far *)(e + 0) >= 0xd3 ||
             (word)(*(int far *)(e + 0x28) - *(int far *)(frame + 9)) >= 0x96U)) {
            e[0x25] = 2;
        } else if (e[0x11] == 0 && ovr49_col_blocked(*(int far *)(e + 0))) {
            *(int far *)(e + 0) = old_x;
            *(int far *)(e + 2) = old_y;
            if ((signed char)e[0x04] == 0) {
                e[0x04] = (byte)((int)ovr17_rand_range(3) - 1);
            } else {
                e[0x04] = (byte)(-(signed char)e[0x04]);
            }
            if (!ovr49_is_fleeing(e)) {
                e[0x05] = (byte)((int)ovr17_rand_range(3) - 1);
            } else {
                e[0x05] = (byte)ovr17_rand_range(2);
            }
            if ((signed char)e[0x04] == 0) {
                e[0x05] = 0;
            }
            if (((signed char)e[0x04] > 0 && e[0x0f] != 0) ||
                ((signed char)e[0x04] < 0 && e[0x0f] == 0)) {
                e[0x10] = 1;
            }
            moved = 0;
            *(word far *)(e + 6) = 0;
            ovr49_update_ent_screen(e);
        } else if (!in_bounds ||
                   (!in_depth && (signed char)e[0x05] >= 0 && !ovr49_is_fleeing(e))) {
            if (e[0x25] != 2) {
                *(int far *)(e + 0) = old_x;
                *(int far *)(e + 2) = old_y;
                if ((*(word far *)(e + 0x2b) & 0x0bc0U) == 0) {
                    if ((signed char)e[0x04] == 0) {
                        e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
                    } else {
                        e[0x04] = (byte)(-(signed char)e[0x04]);
                    }
                    e[0x05] = (byte)((int)ovr17_rand_range(3) - 1);
                }
                if (((signed char)e[0x04] > 0 && e[0x0f] != 0) ||
                    ((signed char)e[0x04] < 0 && e[0x0f] == 0)) {
                    e[0x10] = 1;
                }
                moved = 0;
                *(word far *)(e + 6) = 0;
                ovr49_update_ent_screen(e);
            }
        } else if (ovr49_ent_collides(e)) {
            *(int far *)(e + 0) = old_x;
            *(int far *)(e + 2) = old_y;
            if (e[0x11] != 0 && (signed char)e[0x04] == 0) {
                e[0x04] = (byte)((int)ovr17_rand_range(2) * 2 - 1);
            } else if (e[0x11] == 0) {
                e[0x04] = 0;
            } else {
                e[0x04] = (byte)(-(signed char)e[0x04]);
            }
            e[0x05] = 0;
            *(word far *)(e + 6) = 0;
            if (((signed char)e[0x04] > 0 && e[0x0f] != 0) ||
                ((signed char)e[0x04] < 0 && e[0x0f] == 0)) {
                e[0x10] = 1;
            }
            moved = 0;
            ovr49_update_ent_screen(e);
        }

        ovr49_mark_ent_grid((byte)(i + 1), e);
        if (moved != 0 && ovr12_sort_ent_depth(i)) {
            i--;
        }
    }

    g_sub_err = 0x2e;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }

    /* Phase 2: Render entities, trigger attack/spell frames, step projectiles */
    for (i = 0; i < (int)g_entity_count; i++) {
        e = ENT_PTR(i);
        tbl = ENT_ATBL(e);
        frame_idx = *(word far *)(e + 6);
        anim_id = e[0x12];
        spec = (byte far *)tbl->specs[anim_id];

        g_sub_err = 0x37;
        if (g_debug_flag != 0) {
            printf("%d \r", g_sub_err);
        }
        frame = (byte far *)ovr17_get_frame(tbl->frames[anim_id], (byte)frame_idx);

        g_sub_err = 0x38;
        if (g_debug_flag != 0) {
            printf("%d \r", g_sub_err);
        }

        sx = *(int far *)(e + 0) + 0x0c;
        if (e[0x11] == 0) {
            sy = (int)g_terrain_y[ovr12_clamp_ent_x(*(int far *)(e + 0))] + *(int far *)(e + 2) + 3;
        } else {
            sy = (int)g_terrain_y[ovr12_clamp_ent_x(*(int far *)(e + 0))] + *(int far *)(e + 2) +
                 (int)(signed char)((byte far *)ENT_DEF(e))[0x52] - 0x16;
        }
        *(int far *)(e + 0x26) = sx;
        *(int far *)(e + 0x28) = sy;

        if ((*(word far *)(e + 0x2b) & 0x0800U) != 0) {
            ovr06_blit_tinted(frame + 6, sx, sy, &clip, 0x10, (char)e[0x0f], 0xff, 0, 0);
        } else if (e[0x24] == 0) {
            g_sub_err = 0x32;
            ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e[0x0f]);
            g_sub_err = 0x33;
            if ((*(word far *)(e + 0x2b) & 100U) != 0) {
                byte st = e[0x23];
                e[0x23]--;
                ovr06_blit(g_ui_strip_8b65[st & 3], sx, sy - *(int far *)(spec + 0x0d),
                           &clip, 0x10, 0);
            }
        } else if (e[0x24] == 1) {
            if ((UDEF_W40(ENT_DEF(e)) & 2U) == 0) {
                ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e[0x0f]);
                ovr06_blit(g_ui_strip_8b65[e[0x23] & 3], sx, sy - *(int far *)(spec + 0x0d),
                           &clip, 0x10, 0);
                if (e[0x23] == 0) {
                    e[0x24] = 0;
                } else {
                    e[0x23]--;
                }
            } else {
                ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e[0x0f]);
                if ((int)spec[0x1b] <= *(int far *)(e + 6) + 1) {
                    e[0x24] = 0;
                }
            }
        } else if (e[0x24] == 2) {
            if (anim_id == 0x12) {
                ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e[0x0f]);
                if ((int)spec[0x1b] <= *(int far *)(e + 6) + 1) {
                    e[0x25] = 2;
                    ovr41_blast_spore_aoe(i);
                }
            } else {
                ovr06_blit_tinted(frame + 6, sx, sy, &clip, 0x10, (char)e[0x0f],
                                  1, (byte)(e[0x23] * 25), (byte)ovr17_rand_range(0x100));
                if (e[0x23] == 0) {
                    e[0x25] = 2;
                    ovr41_blast_spore_aoe(i);
                } else {
                    e[0x23]--;
                }
            }
        }

        if (e[0x30] != 0) {
            ovr12_draw_ent_fx((byte)i, &clip);
        }

        if ((*(word far *)(e + 0x2b) & 8U) != 0 && (word)spec[0x19] == *(word far *)(e + 6)) {
            ovr41_finish_attack(e, (int)e[0x0c]);
        } else if ((word)spec[0x19] == *(word far *)(e + 6) &&
                   e[0x24] == 0 && (signed char)e[0x0e] == -1) {
            if (e[0x0d] == 0) {
                if (!ovr49_find_melee_target(e, &tid)) {
                    if (e[0x12] == 3 || e[0x12] == 0x0f) {
                        ovr11_play_sound_pan(0x33, 0, (word)ovr11_screen_x_to_pan((int far *)e));
                    }
                    g_ent_step_flag = 9;
                    ovr12_end_ent_attack(e);
                } else {
                    e[0x0c] = (byte)(tid - 1);
                }
            } else if (e[0x0d] == 1) {
                if (!ovr49_find_spell_target(e, &tid) ||
                    !ovr27_can_cast_at(e, (int)tid - 1)) {
                    g_ent_step_flag = 10;
                    ovr12_end_ent_attack(e);
                } else {
                    e[0x0c] = (byte)(tid - 1);
                }
            } else if (e[0x0d] == 2 || e[0x0d] == 4 || e[0x0d] == 5) {
                if (!ovr12_find_attack_target(e, &tid)) {
                    g_ent_step_flag = 11;
                    ovr12_end_ent_attack(e);
                } else {
                    e[0x0c] = (byte)(tid - 1);
                }
            }

            tid = (byte)((signed char)e[0x0c] + 1);
            if (tid == 0 || ENT_PTR(tid - 1)[0x24] != 0 ||
                (e[0x0d] != 6 &&
                 (*(int far *)(e + 2) > 0x14 || *(int far *)(ENT_PTR(tid - 1) + 2) > 0x14))) {
                g_ent_step_flag = 12;
                ovr12_end_ent_attack(e);
            } else if (e[0x0d] == 1) {
                if (!ovr27_begin_spell_cast(i)) {
                    g_ent_step_flag = 15;
                    ovr12_end_ent_attack(e);
                }
            } else if ((e[0x0d] == 2 || e[0x0d] == 4) && (signed char)e[0x0e] == -1) {
                ovr11_play_sound_pan(spec[0x1d], 0, (word)ovr11_screen_x_to_pan((int far *)e));
                e[0x0e] = 0;
                e[0x2e] = 0;
                e[0x0a] = (byte)((signed char)spec[0x15] + (signed char)sy);
                if (e[0x0f] == 0) {
                    *(int far *)(e + 8) = sx + *(int far *)(spec + 0x13);
                } else {
                    *(int far *)(e + 8) = sx - *(int far *)(spec + 0x13);
                }
                e[0x0b] = e[0x0f];
            } else if (e[0x0d] == 0 && (UDEF_W3C(ENT_DEF(e)) & 8U) == 0) {
                ovr11_play_sound_pan(spec[0x1d], 0, (word)ovr11_screen_x_to_pan((int far *)e));
                ovr41_finish_attack(e, (int)e[0x0c]);
            } else if (e[0x0d] == 3) {
                byte far *te = ENT_PTR(tid - 1);
                if (ovr12_ent_facing_other(e, te) && (*(word far *)(te + 0x2b) & 0x0800U) == 0) {
                    if ((*(word far *)(ENT_UNIT(te) + 0x14) & 2U) == 0 ||
                        ovr17_rand_range(2) != 0 ||
                        (*(word far *)(e + 0x2b) & 0x0800U) == 0) {
                        ovr41_dec_if_active(te);
                        *(word far *)(te + 0x2b) |= 0x0800U;
                        ovr11_play_sound_pan(0x1b, 0, (word)ovr11_screen_x_to_pan((int far *)te));
                    } else {
                        ovr11_play_sound_pan(0x1b, 0, (word)ovr11_screen_x_to_pan((int far *)e));
                        ovr41_dec_if_active(te);
                        *(word far *)(e + 0x2b) |= 0x0800U;
                    }
                }
                g_ent_step_flag = 13;
                ovr12_end_ent_attack(e);
            } else if (e[0x0d] == 5) {
                ovr11_play_sound_pan(spec[0x1d], 0, (word)ovr11_screen_x_to_pan((int far *)e));
                e[0x0e] = 0xf5;
                e[0x2e] = 1;
            } else if (e[0x0d] == 6) {
                ovr11_play_sound_pan(spec[0x1d], 0, (word)ovr11_screen_x_to_pan((int far *)e));
                ovr41_finish_attack(e, (int)e[0x0c]);
            } else {
                g_ent_step_flag = 14;
                ovr12_end_ent_attack(e);
            }
        }

        g_sub_err = 0x39;
        if (g_debug_flag != 0) {
            printf("%d \r", g_sub_err);
        }

        (*(word far *)(e + 6))++;

        if ((signed char)e[0x0e] != -1) {
            if ((signed char)e[0x0c] == -1) {
                ovr12_reset_ent_anim(e);
                g_ent_step_flag = 7;
            } else if (e[0x2e] == 0 || g_spells[e[0x2e] - 1].props[3] != 0) {
                frame_idx = e[0x0e];
                fx_tbl = tbl;
                fx_anim = (e[0x2e] == 0) ? 6 : g_spells[e[0x2e] - 1].props[3];
                if (tbl->specs[fx_anim] == NULL) {
                    fx_tbl = g_fx_anim_table;
                }
                spec = (byte far *)fx_tbl->specs[fx_anim];
                if (spec == NULL) {
                    fatal_error(0x0f);
                }
                frame = (byte far *)ovr17_get_frame(fx_tbl->frames[fx_anim], (byte)frame_idx);
                g_sub_err = 0x30;
                ovr06_blit(frame + 6, *(int far *)(e + 8), (int)e[0x0a], &clip, 0x10, (char)e[0x0b]);
                g_sub_err = 0x31;
                if ((spec[0x1c] & 2) == 0) {
                    if (e[0x0b] == 0) {
                        *(int far *)(e + 8) += (int)(signed char)frame[5];
                    } else {
                        *(int far *)(e + 8) -= (int)(signed char)frame[5];
                    }
                    frame_idx++;
                    if ((word)spec[0x19] + 1U == frame_idx) {
                        ovr41_resolve_attack(e, (int)e[0x0c]);
                    }
                    if ((int)frame_idx < (int)spec[0x1b]) {
                        e[0x0e] = (byte)frame_idx;
                    } else {
                        g_ent_step_flag = 8;
                        ovr12_reset_ent_anim(e);
                    }
                } else {
                    ovr12_step_projectile(e, spec, frame);
                }
            } else {
                ovr27_step_spell_beam(i, &clip);
            }
        }
    }

    g_sub_err = 0x3a;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }
    ovr10_draw_front_walls(&clip);

    g_sub_err = 0x2f;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }

    if (g_combat_dirty != 0) {
        ovr14_on_entity_stoned();
        g_combat_dirty = 0;
    }

    has_f = 0;
    has_e = 0;
    for (i = (int)g_entity_count - 1; i >= 0; i--) {
        e = ENT_PTR(i);
        if ((*(word far *)(e + 0x2b) & 0x0ae4U) == 0 && e[0x25] != 2) {
            if (e[0x2f] == 0) has_f = 1;
            else has_e = 1;
            if (has_f && has_e) break;
        }
    }
    battle_over = (!has_f || !has_e) ? 1 : 0;

    any_recovered = 0;
    for (i = (int)g_entity_count - 1; i >= 0; i--) {
        e = ENT_PTR(i);
        if (e[0x25] == 2) {
            ovr41_remove_entity(i, 0);
            g_combat_dirty = 1;
        } else if (battle_over && (*(word far *)(e + 0x2b) & 0x0ae4U) != 0) {
            any_recovered = 1;
            e[0x30] = 0;
            if ((*(word far *)(e + 0x2b) & 0x0800U) == 0 &&
                (ENT_DEF(e)->stats[0] == 0 || has_e != 0) &&
                (ENT_DEF(e)->stats[0] != 0 || has_f != 0)) {
                *(word far *)(e + 0x2b) &= 0xf51bU;
                e[0x2f] = ENT_DEF(e)->stats[0];
                ovr41_inc_unit_count(e);
            } else {
                *(word far *)(e + 0x2b) &= 0xf51bU;
                e[0x21] = 0;
                e[0x23] = 10;
                e[0x24] = 2;
                *(word far *)(e + 6) = 0;
            }
            g_combat_dirty = 1;
        }
    }

    if (g_combat_dirty != 0) {
        ovr14_on_entity_stoned();
        g_combat_dirty = 0;
    }
    if (any_recovered != 0) {
        ovr11_play_sound_pan(0x3b, 0, 0x80);
    }

    /* Clean up depleted in-view units that have no remaining display entities */
    for (uidx = (int)g_unit_count - 1; uidx >= 0; uidx--) {
        byte far *u = UNIT_PTR(uidx);
        if (u[0x0e] == 0 && ovr23_tile_in_view(*(int far *)(u + 0), *(int far *)(u + 2))) {
            for (i = (int)g_entity_count - 1; i >= 0; i--) {
                if (*(int far *)(ENT_PTR(i) + 0x1b) == uidx) {
                    break;
                }
            }
            if (i < 0) {
                ovr15_remove_unit((word)uidx);
                g_ent_map_dirty = 1;
            }
        }
    }
    ovr41_debug_draw_grids();
}
