/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * OVR_33 - Unit Info / Character Sheet Card & Interactive Inspection UI
 *
 * Reconstructed C source for Borland C++ 3.1 (-ml -2 -Y -G).
 * Original overlay size: 9673 bytes (25 functions, 25 thunks).
 */

#include <dos.h>
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* Helper macros for DisplayEntity and raw Unit (0x37-byte) fields */
#define ENT_UNIT(e)       (*(byte far * far *)((byte far *)(e) + 0x17))
#define ENT_UNIT_IDX(e)   (*(int far *)((byte far *)(e) + 0x1b))
#define ENT_DEF(e)        (*(byte far * far *)((byte far *)(e) + 0x1d))
#define ENT_CUR_HP(e)     (*((byte far *)(e) + 0x21))
#define ENT_MAX_HP(e)     (*((byte far *)(e) + 0x22))
#define UNIT_AT(idx)      ((byte far *)g_units + (idx) * 0x37)

/*
 * Return BECMI demihuman attack rank letter ('A'..'L'), or '0' if none.
 * Original address: OVR_33:0000 (thunk 10)
 */
char far ovr33_rank_letter(void far *ent)
{
    byte far *def = ENT_DEF(ent);
    byte far *u = ENT_UNIT(ent);

    if (def[0x46] == 4 && u[0x0f] > 11) {
        return (char)(u[0x0f] + '7');
    } else if (def[0x46] == 5 && u[0x0f] > 9) {
        return (char)(u[0x0f] + '9');
    } else if (def[0x46] == 6 && u[0x0f] > 7) {
        return (char)(u[0x0f] + '9');
    }
    return '0';
}

/*
 * Return displayed level capped at demihuman maximum (Elf 12, Dwarf 10, Halfling 8).
 * Original address: OVR_33:0088 (thunk 11)
 */
byte far ovr33_capped_level(void far *ent)
{
    byte far *def = ENT_DEF(ent);
    byte far *u = ENT_UNIT(ent);

    if (def[0x46] == 4 && u[0x0f] > 12) {
        return 12;
    } else if (def[0x46] == 5 && u[0x0f] > 10) {
        return 10;
    } else if (def[0x46] == 6 && u[0x0f] > 8) {
        return 8;
    }
    return u[0x0f];
}

/*
 * Blit the unit-card parchment backdrop and right-side scroll panel.
 * Original address: OVR_33:00f8 (thunk 04)
 */
void far ovr33_draw_card_bg(void)
{
    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    ovr06_blit_rle(g_res_89a9[0], 0x0ADFU, VGA_SEG);
}

/*
 * Return 1 if this demihuman unit has an attack rank letter beyond max level.
 * Original address: OVR_33:013d (thunk 12)
 */
byte far ovr33_has_rank_letter(void far *ent)
{
    byte far *def = ENT_DEF(ent);
    byte far *u = ENT_UNIT(ent);

    if (def[0x46] == 4 && u[0x0f] > 11) {
        return 1;
    } else if (def[0x46] == 5 && u[0x0f] > 9) {
        return 1;
    } else if (def[0x46] == 6 && u[0x0f] > 7) {
        return 1;
    }
    return 0;
}

/*
 * Load card base palette + portrait sub-palette and blit the unit portrait.
 * Original address: OVR_33:01a4 (thunk 07)
 */
void far ovr33_draw_portrait(void far *unit_def, byte slot, byte far *pal_out)
{
    byte far *def = (byte far *)unit_def;
    void far *pal_res;
    void far *spr;
    DatEntry far *pal_ent;
    byte far *sub_pal;

    pal_res = ovr17_load_res(g_res_926c[6]);
    ovr37_unpack_palette(pal_res, pal_out);

    spr = *(void far * far *)(def + 0x60 + (word)slot * 4);
    pal_ent = *(DatEntry far * far *)(def + 0x78 + (word)slot * 4);
    if (spr != NULL && pal_ent != NULL) {
        sub_pal = (byte far *)ovr17_load_res(pal_ent);
        memcpy(pal_out + 3, sub_pal + 3, 0xED);
        memcpy(pal_out + 0x1E0, sub_pal + 0x1E0, 0x90);
    }

    if (!g_suppress_msgs) {
        ovr00_set_palette(pal_out);
    }

    if (spr != NULL) {
        ovr00_fill_rect(15, 9, 131, 114, 0xEC, VGA_SEG);
        ovr06_blit(spr, 16, 10, &g_screen_rect, 16, 0);
    }
}

/*
 * Extract the idx-th comma-separated token from csv into dst.
 * Original address: OVR_33:02db (thunk 13)
 */
char far * far ovr33_pick_csv_item(byte idx, char far *dst, char far *csv)
{
    byte cur_idx = 0;
    byte found = 0;
    char far *out = dst;
    word i;

    for (i = 0; i < strlen(csv); i++) {
        if (csv[i] == ',') {
            cur_idx++;
            if (found) {
                break;
            }
        } else if (cur_idx == idx) {
            *out++ = csv[i];
            found = 1;
        }
    }

    if (!found) {
        strcpy(dst, csv);
        return dst;
    }
    *out = '\0';
    return out;
}

/*
 * Format the unit's weapon name into dst.
 * Original address: OVR_33:0367 (thunk 14)
 */
char far * far ovr33_format_weapon(char far *dst, byte unit_id, signed char bonus,
                                   byte weapon_idx, void far *ent)
{
    char far *wpn = g_unit_defs[unit_id].weapon;

    if (wpn != NULL) {
        if ((*(word far *)(ENT_DEF(ent) + 0x40)) & 0x4000U) {
            strcpy(dst, "short sword");
        } else {
            ovr33_pick_csv_item(weapon_idx, dst, wpn);
        }
    } else {
        if (bonus == 0) {
            strcpy(dst, "normal weaponry");
        } else {
            strcpy(dst, "weaponry");
        }
    }
    return dst;
}

/*
 * Format the unit's armor or ring-of-protection description into dst.
 * Original address: OVR_33:0411 (thunk 15)
 */
char far * far ovr33_format_armor(char far *dst, byte unit_id,
                                  signed char base_ac, signed char ac_bonus)
{
    if (unit_id == 1) {
        if (ac_bonus == 0) {
            strcpy(dst, "");
        } else if (ac_bonus > 0) {
            ovr17_vsprintf_ret(dst, "+%d ring of prot.", (int)ac_bonus);
        }
        return dst;
    }

    base_ac = (signed char)(base_ac - ac_bonus);

    if (unit_id == 3) {
        switch ((int)base_ac) {
            case 8:
            case 9:
            case 10:
                strcpy(dst, "no armor");
                break;
            case 7:
                strcpy(dst, "leather armor");
                break;
            case 6:
                strcpy(dst, "+1 leather armor");
                break;
            default:
                strcpy(dst, "+2 leather armor");
                break;
        }
        return dst;
    }

    switch ((int)base_ac) {
        case 8:  strcpy(dst, "shield"); break;
        case 7:  strcpy(dst, "leather armor"); break;
        case 6:  strcpy(dst, "scale armor"); break;
        case 5:  strcpy(dst, "chain mail"); break;
        case 4:  strcpy(dst, "banded armor"); break;
        case 3:  strcpy(dst, "plate mail"); break;
        case 2:  strcpy(dst, "plate and shield"); break;
        case 1:  strcpy(dst, "plate and shield +1"); break;
        case 0:  strcpy(dst, "suit armor"); break;
        default: strcpy(dst, "no armor"); break;
    }
    return dst;
}

/*
 * Compute a unit's effective Armor Class (base AC - armor bonus - Dex mod).
 * Original address: OVR_33:05d3 (thunk 08)
 */
signed char far ovr33_calc_ac(void far *unit)
{
    byte far *u = (byte far *)unit;
    byte uid = u[0x0d];
    byte far *def = (byte far *)&g_unit_defs[uid];

    if ((signed char)def[0x46] == -1) {
        return (signed char)def[0x47];
    }
    return (signed char)(def[0x47] - ovr12_get_ac_bonus(unit) -
                         ovr12_get_stat_mod(u[0x1a], 3));
}

/*
 * Format an XP value with commas, abbreviating >= 1,000,000 as "...K".
 * Original address: OVR_33:065c (thunk 16)
 */
char far * far ovr33_fmt_xp(char far *dst, long val)
{
    word len;

    if (val >= 1000000L) {
        ovr21_fmt_commas(dst, (dword)(val / 1000L));
        len = strlen(dst);
        dst[len] = 'K';
        dst[len + 1] = '\0';
        return dst;
    }
    return ovr21_fmt_commas(dst, (dword)val);
}

/*
 * Render the complete unit/monster character sheet card into VGA memory.
 * Original address: OVR_33:06cd (thunk 01)
 */
void far ovr33_draw_unit_card(void far *card, byte far *pal)
{
    byte local_pal[768];
    char tmp2[80];
    char tmp1[120];
    char line_buf[120];
    byte is_female;
    byte port_slot;
    signed char bonus;
    byte far *u;
    byte far *def;
    byte reg_idx;
    char far *lord_name;

    g_vga_seg = VGA_SEG;
    if (pal == NULL) {
        pal = local_pal;
    }
    if (!g_suppress_msgs) {
        ovr33_draw_card_bg();
    }

    u = ENT_UNIT(card);
    def = ENT_DEF(card);

    if (g_debug_flag) {
        printf("Exp %ld \r", *(long far *)(u + 0x10));
    }

    is_female = 0;
    if (*(word far *)(u + 0x16) & 1) {
        port_slot = 1;
        is_female = 1;
    } else {
        port_slot = 0;
    }
    if (u[0x0f] >= 4) {
        port_slot += 4;
    }

    ovr33_draw_portrait(def, port_slot, pal);

    /* Unit name / title */
    g_text_y = 10;
    g_text_x = 135;
    ovr02_draw_clipped(ovr12_format_unit_title(card, line_buf), g_font_2, 222, 0xE0);

    /* Ready / Home / Unassigned checkboxes (player units or debug mode) */
    if (!g_suppress_msgs && (def[0] == 0 || g_debug_flag)) {
        g_text_y = 0xB5;
        g_text_x = 0x13;
        if (u[0x33] & 1) {
            ovr06_blit(g_res_926c[3], 0x10, 0xB3, &g_screen_rect, 16, 0);
            g_text_x = 0x47;
            ovr02_draw_clipped("\x7f", g_font_3, 222, 0xE0);
            g_text_x = 0x13;
        } else {
            ovr06_blit(g_res_926c[2], 0x10, 0xB3, &g_screen_rect, 16, 0);
        }
        ovr02_draw_clipped("Ready", g_font_3, 222, 0xE0);

        g_text_y = 0xB5;
        g_text_x = 0x57;
        if (ovr33_is_home(ENT_UNIT_IDX(card))) {
            ovr06_blit(g_res_926c[3], 0x54, 0xB3, &g_screen_rect, 16, 0);
            g_text_x = 0x8B;
            ovr02_draw_clipped("\x7f", g_font_3, 222, 0xE0);
            g_text_x = 0x57;
        } else {
            ovr06_blit(g_res_926c[2], 0x54, 0xB3, &g_screen_rect, 16, 0);
        }
        ovr02_draw_clipped("Home", g_font_4, 222, 0xE0);

        g_text_y = 0xB5;
        g_text_x = 0x9B;
        if (!ovr33_is_home(ENT_UNIT_IDX(card)) && !(u[0x33] & 1)) {
            ovr06_blit(g_res_926c[3], 0x98, 0xB3, &g_screen_rect, 16, 0);
            g_text_x = 0xCF;
            ovr02_draw_clipped("\x7f", g_font_3, 222, 0xE0);
            g_text_x = 0x9B;
        } else {
            ovr06_blit(g_res_926c[2], 0x98, 0xB3, &g_screen_rect, 16, 0);
        }
        ovr02_draw_clipped("Unassigned", g_font_4, 222, 0xE0);
    }

    /* Unit count */
    g_text_y = 0x11;
    g_text_x = 135;
    ovr02_draw_clipped(
        ovr17_vsprintf_ret(line_buf, "Unit of %d", (int)u[0x0e]),
        g_font_2, 222, 0xE0);

    /* Loyalty */
    g_text_y = 0x1B;
    g_text_x = 135;
    reg_idx = u[0x1a];
    if (reg_idx != 0xFF) {
        lord_name = (char far *)g_temp_allocs[reg_idx];
        if (ovr02_measure_str(lord_name, (byte far *)g_font_2) < 48) {
            ovr02_draw_clipped(
                ovr45_fit_text(line_buf,
                               ovr17_vsprintf_ret(tmp1, "Loyal to %s", lord_name),
                               g_font_2, 86, 3),
                g_font_2, 222, 0xE0);
        } else {
            ovr02_draw_clipped(
                ovr45_fit_text(line_buf,
                               ovr17_vsprintf_ret(tmp1, "L. to %s", lord_name),
                               g_font_2, 86, 3),
                g_font_2, 222, 0xE0);
        }
    }

    /* Level + Alignment */
    g_text_y = 0x25;
    g_text_x = 135;
    if ((signed char)def[0x46] != -1) {
        if (ovr33_has_rank_letter(card)) {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "%d%s lv rn %c, ",
                                   (int)ovr33_capped_level(card),
                                   ovr21_ordinal_suffix(ovr33_capped_level(card)),
                                   (int)ovr33_rank_letter(card)),
                g_font_2, 222, 0xE0);
        } else {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "%d%s level, ",
                                   (int)ovr33_capped_level(card),
                                   ovr21_ordinal_suffix(ovr33_capped_level(card))),
                g_font_2, 222, 0xE0);
        }
    }

    if ((signed char)def[0x46] != -1 && u[0x1a] != 0xFF) {
        ovr02_draw_clipped(
            g_align_names[((byte far *)g_temp_allocs[u[0x1a]])[0x33]],
            g_font_2, 222, 0xE0);
    } else {
        ovr02_draw_clipped(g_align_names[def[0x45]], g_font_2, 222, 0xE0);
    }

    /* Experience points (player) or XP value (monster) */
    g_text_y = 0x2F;
    g_text_x = 135;
    if ((signed char)def[0x46] != -1 && def[0] == 0) {
        ovr02_draw_clipped("Experience points", g_font_2, 222, 0xE0);
        g_text_y = 0x36;
        g_text_x = 135;
        if (g_xp_tables[def[0x46]][u[0x0f]] != 0UL) {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "%s/%s",
                                   ovr33_fmt_xp(tmp1, *(long far *)(u + 0x10)),
                                   ovr33_fmt_xp(tmp2, (long)g_xp_tables[def[0x46]][u[0x0f]])),
                g_font_2, 222, 0xE0);
        } else {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "%s",
                                   ovr21_fmt_commas(tmp1, *(dword far *)(u + 0x10))),
                g_font_2, 222, 0xE0);
        }
    }

    if (def[0] != 0) {
        ovr02_draw_clipped(
            ovr17_vsprintf_ret(line_buf, "XP value %d", ovr41_get_monster_xp(u)),
            g_font_2, 222, 0xE0);
    }

    /* Hit Points */
    g_text_y = 0x40;
    g_text_x = 135;
    ovr02_draw_clipped(
        ovr17_vsprintf_ret(line_buf, "Hit Points %d/%d",
                           (int)ENT_CUR_HP(card), (int)ENT_MAX_HP(card)),
        g_font_2, 222, 0xE0);

    /* Weapon */
    g_text_y = 0x4A;
    g_text_x = 135;
    if (g_unit_defs[def[1]].weapon != NULL) {
        bonus = ovr12_get_weapon_bonus(card);
        if (bonus == 0) {
            ovr02_draw_clipped(
                ovr33_format_weapon(tmp2, def[1], bonus, is_female, card),
                g_font_2, 222, 0xE0);
        } else if (bonus < 0) {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "damaged %s",
                                   ovr33_format_weapon(tmp2, def[1], bonus, is_female, card)),
                g_font_2, 222, 0xE0);
        } else {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "+%d %s", (int)bonus,
                                   ovr33_format_weapon(tmp2, def[1], bonus, is_female, card)),
                g_font_2, 222, 0xE0);
        }
    } else {
        bonus = 0;
    }

    /* Armor Class */
    g_text_y = 0x54;
    g_text_x = 135;
    if (def[0] == 0) {
        bonus = ovr12_get_armor_bonus(card);
    } else {
        bonus = 0;
    }
    ovr02_draw_clipped(
        ovr17_vsprintf_ret(line_buf, "Armor class %d", (int)ovr33_calc_ac(u)),
        g_font_2, 222, 0xE0);

    /* Armor description */
    if (def[0] == 0) {
        g_text_y = 0x5E;
        g_text_x = 135;
        ovr02_draw_clipped(
            ovr33_format_armor(tmp2, def[1], (signed char)def[0x47], bonus),
            g_font_2, 222, 0xE0);
    } else {
        bonus = 0;
    }

    /* Mirror Image status */
    if (*(word far *)(u + 0x14) & 2) {
        g_text_y = 0x68;
        g_text_x = 135;
        ovr02_draw_clipped("Mirror", g_font_2, 222, 0xE0);
    }

    if (g_suppress_msgs) {
        ovr40_fade_in(pal);
    }
}

/*
 * Format the ready-state suffix string for entity ent_idx into dst.
 * Original address: OVR_33:12b7 (thunk 17)
 */
char far * far ovr33_format_ready_status(byte ent_idx, char far *dst)
{
    byte far *e = (byte far *)&g_entities[ent_idx];
    byte far *u = ENT_UNIT(e);
    UnitDef far *def = (UnitDef far *)ENT_DEF(e);

    if (u[0x33] & 1) {
        return ovr17_vsprintf_ret(dst, "  %s is ready.",
                                  ovr15_capitalize_temp(def->name));
    }
    return ovr17_vsprintf_ret(dst, "  %s is not readied.",
                              ovr15_capitalize_temp(def->name));
}

/*
 * Clear the primary-ready flag (bit 2) on all units belonging to reg_idx.
 * Original address: OVR_33:1353 (thunk 18)
 */
void far ovr33_clear_region_ready(signed char reg_idx)
{
    word i;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_AT(i);
        if ((signed char)u[0x1a] == reg_idx) {
            u[0x33] &= (byte)~0x04;
        }
    }
}

/*
 * Toggle the Ready flag on entity ent_idx and update the card message.
 * Original address: OVR_33:13a1 (thunk 19)
 */
void far ovr33_toggle_ready(byte ent_idx)
{
    char status_buf[80];
    char msg_buf[120];
    byte tmp[6];
    int unit_idx;
    byte far *e = (byte far *)&g_entities[ent_idx];
    byte far *u = ENT_UNIT(e);
    UnitDef far *def = (UnitDef far *)ENT_DEF(e);

    u[0x33] ^= 1;
    if (u[0x33] & 1) {
        ovr33_clear_region_ready((signed char)u[0x1a]);
        u[0x33] |= 4;
        unit_idx = ENT_UNIT_IDX(e);
        ovr14_update_unit_order(unit_idx, 0, 0, tmp);
    } else {
        u[0x33] &= (byte)~0x04;
    }
    u[0x33] &= (byte)~0x02;

    ovr33_draw_unit_card(e, NULL);

    if (u[0x33] & 1) {
        ovr33_card_msg(
            ovr17_vsprintf_ret(msg_buf,
                               "Ready characters are the first to come when attracted.%s",
                               ovr33_format_ready_status(ent_idx, status_buf)));
    } else {
        ovr33_card_msg(
            ovr17_vsprintf_ret(msg_buf, "%s is no longer ready.",
                               ovr15_capitalize_temp(def->name)));
    }
}

/*
 * Return 1 if unit_idx has the Home flag set and is stationed at the current tile.
 * Original address: OVR_33:1572 (thunk 09)
 */
byte far ovr33_is_home(int unit_idx)
{
    byte far *u = UNIT_AT(unit_idx);

    if (!(u[0x33] & 2)) {
        return 0;
    }
    if (ovr24_tile_to_map_x(*(int far *)(u + 0)) != ovr24_tile_to_map_x(g_map_seed_y)) {
        return 0;
    }
    if (*(int far *)(u + 2) != g_map_seed_x) {
        return 0;
    }
    if (ovr24_tile_to_map_x(*(int far *)(u + 4)) != ovr24_tile_to_map_x(g_map_seed_y)) {
        return 0;
    }
    if (*(int far *)(u + 6) != g_map_seed_x) {
        return 0;
    }
    if (*(int far *)(u + 8) != 0) {
        return 0;
    }
    if (*(int far *)(u + 10) != 0) {
        return 0;
    }
    return 1;
}

/*
 * Anchor entity ent_idx as Home at the current map tile.
 * Original address: OVR_33:16a2 (thunk 20)
 */
void far ovr33_set_home(byte ent_idx)
{
    char msg_buf[200];
    UnitDef far *def;
    byte tmp[6];
    int unit_idx;
    byte far *e = (byte far *)&g_entities[ent_idx];
    byte far *u;

    unit_idx = ENT_UNIT_IDX(e);
    def = (UnitDef far *)ENT_DEF(e);
    u = UNIT_AT(unit_idx);

    *(int far *)(u + 0) = ovr23_wrap_map_x(g_map_seed_y, g_map_seed_x);
    *(int far *)(u + 2) = g_map_seed_x;
    *(int far *)(u + 4) = *(int far *)(u + 0);
    *(int far *)(u + 6) = g_map_seed_x;
    u[0x33] |= 2;
    u[0x33] &= (byte)~0x05;

    ovr14_update_unit_order(unit_idx, 0, 0, tmp);
    ovr33_card_msg(
        ovr17_vsprintf_ret(msg_buf,
                           "%s is now based at (%d, %d). This unit will remain home when attracted.",
                           ovr15_capitalize_temp(def->name),
                           ovr24_tile_to_map_x(g_map_seed_y),
                           g_map_seed_x));
    ovr33_draw_unit_card(e, NULL);
}

/*
 * Clear the Home anchor on entity ent_idx.
 * Original address: OVR_33:1837 (thunk 21)
 */
void far ovr33_clear_home(byte ent_idx)
{
    char msg_buf[200];
    UnitDef far *def;
    byte tmp[6];
    int unit_idx;
    byte far *e = (byte far *)&g_entities[ent_idx];
    byte far *u;

    unit_idx = ENT_UNIT_IDX(e);
    def = (UnitDef far *)ENT_DEF(e);
    u = UNIT_AT(unit_idx);

    *(int far *)(u + 0) = ovr23_wrap_map_x(g_map_seed_y, g_map_seed_x);
    *(int far *)(u + 2) = g_map_seed_x;
    *(int far *)(u + 4) = *(int far *)(u + 0);
    *(int far *)(u + 6) = g_map_seed_x;
    u[0x33] &= (byte)~0x02;

    ovr14_update_unit_order(unit_idx, 0, 0, tmp);
    ovr33_card_msg(
        ovr17_vsprintf_ret(msg_buf,
                           "%s can now be called away from home.",
                           ovr15_capitalize_temp(def->name)));
    ovr33_draw_unit_card(e, NULL);
}

/*
 * Find the display entity with the next higher unit_idx, or 0xFF if none.
 * Original address: OVR_33:1997 (thunk 22)
 */
byte far ovr33_next_entity(byte ent_idx)
{
    byte best = 0xFF;
    int best_uid = 0x7FFF;
    int cur_uid = ENT_UNIT_IDX(&g_entities[ent_idx]);
    int i;
    int uid;

    for (i = 0; i < (int)g_entity_count; i++) {
        uid = ENT_UNIT_IDX(&g_entities[i]);
        if (uid > cur_uid && uid < best_uid) {
            best_uid = uid;
            best = (byte)i;
        }
    }
    return best;
}

/*
 * Find the display entity with the next lower unit_idx, or 0xFF if none.
 * Original address: OVR_33:1a19 (thunk 23)
 */
byte far ovr33_prev_entity(byte ent_idx)
{
    byte best = 0xFF;
    int best_uid = -1;
    int cur_uid = ENT_UNIT_IDX(&g_entities[ent_idx]);
    int i;
    int uid;

    for (i = 0; i < (int)g_entity_count; i++) {
        uid = ENT_UNIT_IDX(&g_entities[i]);
        if (uid < cur_uid && uid > best_uid) {
            best_uid = uid;
            best = (byte)i;
        }
    }
    return best;
}

/*
 * Split the unit stack represented by display entity ent_idx.
 * Original address: OVR_33:1a9b (thunk 24)
 */
void far ovr33_split_entity(byte ent_idx)
{
    ovr15_split_unit(ENT_UNIT_IDX(&g_entities[ent_idx]));
}

/*
 * Enter card view for entity ent_idx, draw card, and start class/monster theme.
 * Original address: OVR_33:1abe (thunk 05)
 */
void far ovr33_open_card_view(int ent_idx)
{
    byte far *e = (byte far *)&g_entities[ent_idx];
    int unit_idx = ENT_UNIT_IDX(e);
    byte uid = UNIT_AT(unit_idx)[0x0d];
    byte far *def = (byte far *)&g_unit_defs[uid];

    ovr21_enter_card_mode();
    g_card_mode = 2;
    ovr33_draw_unit_card(e, NULL);
    ovr33_card_msg("");

    if (def[0] == 0) {
        if (def[0x46] == 0 || def[0x46] == 4) {
            g_midi_loop_track = 0x43;
        } else if (def[0x46] == 2) {
            g_midi_loop_track = 0x42;
        } else if (def[0x46] == 5 || def[0x46] == 1) {
            g_midi_loop_track = 0x27;
        } else if (def[0x46] == 6) {
            g_midi_loop_track = 0x28;
        } else if (def[0x46] == 3) {
            g_midi_loop_track = 0x20;
        } else {
            g_midi_loop_track = 0x0C;
        }
    } else if ((*(word far *)(def + 0x40)) & 8) {
        g_midi_loop_track = 0x59;
    } else {
        g_midi_loop_track = 0x29;
    }

    if (!ovr11_any_playing()) {
        ovr11_play_music((byte)g_midi_loop_track, 0);
    }
}

/*
 * Interactive character-sheet inspection loop for display entity ent_idx.
 * Original address: OVR_33:1c9f (thunk 02)
 */
void far ovr33_inspect_entity(byte ent_idx)
{
    char far *menu_items[10];
    byte menu_ids[10];
    byte redraw;
    byte done;
    byte choice;
    byte cls;
    int count;
    int unit_idx;
    byte far *e;
    byte far *u;
    byte far *def;

    if (ent_idx >= g_entity_count) {
        return;
    }

    ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, VGA_SEG);
    g_force_exit_card = 0;
    ovr14_main_menu();
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;
    g_midi_loop_track = -1;

    do {
        while (g_debug_level_up) {
            e = (byte far *)&g_entities[ent_idx];
            def = ENT_DEF(e);
            u = ENT_UNIT(e);
            cls = def[0x46];
            if (cls == 0xFF) {
                cls = 0;
            }
            if (g_xp_tables[cls][u[0x0f]] != 0UL) {
                *(dword far *)(u + 0x10) = g_xp_tables[cls][u[0x0f]];
                ovr41_level_up_unit(u);
            }
            g_debug_level_up--;
        }

        e = (byte far *)&g_entities[ent_idx];
        unit_idx = ENT_UNIT_IDX(e);
        ovr33_open_card_view((int)ent_idx);

        u = UNIT_AT(unit_idx);
        if (*(int far *)(u + 6) == g_map_seed_x &&
            ovr24_tile_to_map_x(*(int far *)(u + 4)) == ovr24_tile_to_map_x(g_map_seed_y)) {
            ovr39_draw_banner_crest(ENT_UNIT(e)[0x1a]);
        }

        do {
            count = 0;

            menu_ids[count] = 4;
            if (ovr33_prev_entity(ent_idx) != 0xFF) {
                menu_items[count++] = "Previous";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 5;
            if (ovr33_next_entity(ent_idx) != 0xFF) {
                menu_items[count++] = "Next";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 7;
            if (ENT_UNIT(&g_entities[ent_idx])[0x1a] != 0xFF) {
                menu_items[count++] = "Leader";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 9;
            menu_items[count++] = "Help";

            menu_ids[count] = 6;
            menu_items[count++] = "Done";

            if (ENT_DEF(&g_entities[ent_idx])[0] == 0) {
                g_unit_card_hotkeys = 1;
            }
            choice = ovr28_run_menu(menu_items, count, NULL, 0);
            g_unit_card_hotkeys = 0;

            if (choice > 0 && choice < 10) {
                choice = menu_ids[choice - 1];
            }

            done = 0;
            redraw = 0;

            switch (choice) {
                case 0:
                case 6:
                    redraw = 1;
                    done = 1;
                    break;

                case 1:
                case 0xFC:
                    if (!(ENT_UNIT(&g_entities[ent_idx])[0x33] & 1)) {
                        ovr33_toggle_ready(ent_idx);
                    }
                    break;

                case 2:
                case 8:
                case 0xFD:
                    if (!ovr33_is_home(ENT_UNIT_IDX(&g_entities[ent_idx]))) {
                        ovr33_set_home(ent_idx);
                    }
                    break;

                case 0xFE:
                    if (ENT_UNIT(&g_entities[ent_idx])[0x33] & 1) {
                        ovr33_toggle_ready(ent_idx);
                    }
                    if (ovr33_is_home(ENT_UNIT_IDX(&g_entities[ent_idx]))) {
                        ovr33_clear_home(ent_idx);
                    }
                    break;

                case 3:
                    ovr33_split_entity(ent_idx);
                    redraw = 1;
                    break;

                case 4:
                    ent_idx = ovr33_prev_entity(ent_idx);
                    redraw = 1;
                    break;

                case 5:
                    ent_idx = ovr33_next_entity(ent_idx);
                    redraw = 1;
                    break;

                case 7:
                    if (ENT_UNIT(&g_entities[ent_idx])[0x1a] != 0xFF) {
                        ovr11_stop_all();
                        g_midi_loop_track = -1;
                        ovr21_show_leader(ENT_UNIT(&g_entities[ent_idx])[0x1a]);
                        if (g_force_exit_card) {
                            done = 1;
                        } else {
                            e = (byte far *)&g_entities[ent_idx];
                            unit_idx = ENT_UNIT_IDX(e);
                            ovr33_open_card_view((int)ent_idx);
                            u = UNIT_AT(unit_idx);
                            if (*(int far *)(u + 6) == g_map_seed_x &&
                                ovr24_tile_to_map_x(*(int far *)(u + 4)) ==
                                ovr24_tile_to_map_x(g_map_seed_y)) {
                                ovr39_draw_banner_crest(ENT_UNIT(e)[0x1a]);
                            }
                        }
                    }
                    break;

                case 9:
                    ovr50_help_menu();
                    redraw = 1;
                    break;
            }
        } while (!done && !redraw);
    } while (!done);

    if (!g_force_exit_card) {
        ovr33_close_card();
        ovr41_redraw_all();
    }
}

/*
 * Hit-test screen coordinates (x, y) against display entities and open card.
 * Original address: OVR_33:22fd (thunk 00)
 */
byte far ovr33_click_entity(int x, int y)
{
    int hit = mouse_hit_entity(x, y);

    if (hit == -1) {
        return 0;
    }
    ovr33_inspect_entity((byte)hit);
    return 1;
}

/*
 * Restore main game viewport, HUD, palette, and party panels after closing card.
 * Original address: OVR_33:232d (thunk 06)
 */
void far ovr33_close_card(void)
{
    byte pal[768];
    void far *pal_res;
    RectSeg rect;
    void far *buf;
    int i;

    g_cursor_busy = 1;
    buf = ovr17_alloc(0xFA0FUL);
    g_vga_seg = FP_SEG(ovr03_align_seg(buf));

    rect.y1 = 7;
    rect.y2 = 194;
    rect.x1 = 8;
    rect.x2 = 226;
    rect.seg = g_vga_seg;

    ovr00_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, g_vga_seg);
    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &rect, 0);
    ovr06_blit(g_hud_overlay_sprite, 0, 0, &rect, 16, 0);

    pal_res = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(pal_res, pal);

    ovr00_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, VGA_SEG);
    ovr00_set_palette(pal);
    ovr10_copy_rect(&rect);

    g_vga_seg = VGA_SEG;
    ovr28_redraw_world();

    for (i = 0; i <= 4; i++) {
        ovr01_update_party_slot(i);
        ovr01_draw_party_btn(i, VGA_SEG);
    }

    g_bar_state_9016 = 0xFF;
    ovr14_refresh_bottom_bar();
    ovr17_free(buf);
    ovr11_stop_all();
    g_midi_loop_track = -1;
    g_card_mode = 0;
}

/*
 * Display a word-wrapped message inside the unit card's lower message area.
 * Original address: OVR_33:24c2 (thunk 03)
 */
void far ovr33_card_msg(char far *msg)
{
    RectSeg rect;
    word len;

    memcpy(&rect, &g_screen_rect, sizeof(RectSeg));
    if (g_card_mode == 1) {
        rect.y1 = 0x9C;
        rect.y2 = 0xBE;
    } else {
        rect.y1 = 0x75;
        rect.y2 = g_suppress_msgs ? 0x96 : 0xB2;
    }
    rect.x1 = 0x13;
    rect.x2 = 0xD7;

    g_msg_active = 1;
    g_vga_seg = VGA_SEG;
    ovr06_blit(g_res_929c[0], 0, 0, &rect, 16, 0);

    g_text_x = 0x13;
    g_text_y = rect.y1;
    for (;;) {
        len = ovr02_draw_line(msg, g_font, 0xD7, 0xED);
        if (len >= strlen(msg)) {
            ovr17_flush_msg();
            return;
        }
        msg += len;
        g_text_y += 11;
        g_text_x = 0x13;
    }
}
