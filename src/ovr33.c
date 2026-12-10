/*
 * OVR_33: Unit Info / Character Sheet Card & Interactive Inspection UI
 */
#include <stdio.h>
#include <string.h>
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

#define UNIT_AT(idx) ((u8 *)g_units + (u32)(u16)(idx) * 0x37U)

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static u32 read_u32_le(const u8 *p)
{
    return (u32)p[0] |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

static void write_i16_le(u8 *p, i16 v)
{
    u16 u = (u16)v;
    p[0] = (u8)(u & 0xFFU);
    p[1] = (u8)(u >> 8);
}

static void write_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

/* Return BECMI demihuman attack rank letter ('A'..'L'), or '0' if none. */
char ovr33_rank_letter(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    UnitDef *def = e->unit_def;
    u8 *u = e->unit;

    if (def->extra[0x1A] == 4 && u[0x0F] > 11) {
        return (char)(u[0x0F] + '7');
    } else if (def->extra[0x1A] == 5 && u[0x0F] > 9) {
        return (char)(u[0x0F] + '9');
    } else if (def->extra[0x1A] == 6 && u[0x0F] > 7) {
        return (char)(u[0x0F] + '9');
    }
    return '0';
}

/* Return displayed level capped at demihuman maximum (Elf 12, Dwarf 10, Halfling 8). */
u8 ovr33_capped_level(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    UnitDef *def = e->unit_def;
    u8 *u = e->unit;

    if (def->extra[0x1A] == 4 && u[0x0F] > 12) {
        return 12;
    } else if (def->extra[0x1A] == 5 && u[0x0F] > 10) {
        return 10;
    } else if (def->extra[0x1A] == 6 && u[0x0F] > 8) {
        return 8;
    }
    return u[0x0F];
}

/* Blit the unit-card parchment backdrop and right-side scroll panel. */
void ovr33_draw_card_bg(void)
{
    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    ovr06_blit_rle(g_res_89a9[0], 0x0ADFU, g_screen_fb);
    plat_video_present();
}

/* Return 1 if this demihuman unit has an attack rank letter beyond max level. */
u8 ovr33_has_rank_letter(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    UnitDef *def = e->unit_def;
    u8 *u = e->unit;

    if (def->extra[0x1A] == 4 && u[0x0F] > 11) {
        return 1;
    } else if (def->extra[0x1A] == 5 && u[0x0F] > 9) {
        return 1;
    } else if (def->extra[0x1A] == 6 && u[0x0F] > 7) {
        return 1;
    }
    return 0;
}

/* Load card base palette + portrait sub-palette and blit the unit portrait. */
void ovr33_draw_portrait(void *unit_def, u8 slot, u8 *pal_out)
{
    UnitDef *def = (UnitDef *)unit_def;
    u8 uid = (u8)(def - g_unit_defs);
    void *pal_res;
    DatEntry *spr;
    DatEntry *pal_ent;
    u8 *sub_pal;

    pal_res = ovr17_load_res(g_res_926c[6]);
    ovr37_unpack_palette(pal_res, pal_out);

    spr = g_unit_rt[uid].port_spr[slot];
    pal_ent = g_unit_rt[uid].port_pal[slot];
    if (spr != NULL && pal_ent != NULL) {
        sub_pal = (u8 *)ovr17_load_res(pal_ent);
        memcpy(pal_out + 3, sub_pal + 3, 0xED);
        memcpy(pal_out + 0x1E0, sub_pal + 0x1E0, 0x90);
    }

    if (!g_suppress_msgs) {
        plat_video_set_palette(pal_out);
    }

    if (spr != NULL) {
        ovr00_fill_rect(15, 9, 131, 114, 0xEC, g_screen_fb);
        ovr06_blit(spr, 16, 10, &g_screen_rect, 16, 0);
    }
    plat_video_present();
}

/* Extract the idx-th comma-separated token from csv into dst. */
char *ovr33_pick_csv_item(u8 idx, char *dst, char *csv)
{
    u8 cur_idx = 0;
    u8 found = 0;
    char *out = dst;
    size_t i;
    size_t len = strlen(csv);

    for (i = 0; i < len; i++) {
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

/* Format the unit's weapon name into dst. */
char *ovr33_format_weapon(char *dst, u8 unit_id, i8 bonus,
                          u8 weapon_idx, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    char *wpn = g_unit_defs[unit_id].weapon;

    if (wpn != NULL) {
        if ((read_u16_le(e->unit_def->extra + 0x14) & 0x4000U) != 0) {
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

/* Format the unit's armor or ring-of-protection description into dst. */
char *ovr33_format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus)
{
    if (unit_id == 1) {
        if (ac_bonus == 0) {
            strcpy(dst, "");
        } else if (ac_bonus > 0) {
            ovr17_vsprintf_ret(dst, "+%d ring of prot.", (int)ac_bonus);
        }
        return dst;
    }

    base_ac = (i8)(base_ac - ac_bonus);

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

/* Compute a unit's effective Armor Class (base AC - armor bonus - Dex mod). */
i8 ovr33_calc_ac(void *unit)
{
    u8 *u = (u8 *)unit;
    u8 uid = u[0x0D];
    UnitDef *def = &g_unit_defs[uid];

    if ((i8)def->extra[0x1A] == -1) {
        return (i8)def->extra[0x1B];
    }
    return (i8)((i8)def->extra[0x1B] - ovr12_get_ac_bonus(unit) -
                ovr12_get_stat_mod(u[0x1A], 3));
}

/* Format an XP value with commas, abbreviating >= 1,000,000 as "...K". */
char *ovr33_fmt_xp(char *dst, i32 val)
{
    size_t len;

    if (val >= 1000000) {
        ovr21_fmt_commas(dst, (u32)(val / 1000));
        len = strlen(dst);
        dst[len] = 'K';
        dst[len + 1] = '\0';
        return dst;
    }
    return ovr21_fmt_commas(dst, (u32)val);
}

/* Render the complete unit/monster character sheet card into g_screen_fb. */
void ovr33_draw_unit_card(void *card, u8 *pal)
{
    DisplayEntity *e = (DisplayEntity *)card;
    u8 local_pal[768];
    char tmp2[80];
    char tmp1[120];
    char line_buf[120];
    u8 is_female;
    u8 port_slot;
    i8 bonus;
    u8 *u;
    UnitDef *def;
    u8 reg_idx;
    char *lord_name;

    g_vga_fb = g_screen_fb;
    if (pal == NULL) {
        pal = local_pal;
    }
    if (!g_suppress_msgs) {
        ovr33_draw_card_bg();
    }

    u = e->unit;
    def = e->unit_def;

    if (g_debug_flag) {
        printf("Exp %ld \r", (long)(i32)read_u32_le(u + 0x10));
    }

    is_female = 0;
    if ((read_u16_le(u + 0x16) & 1U) != 0) {
        port_slot = 1;
        is_female = 1;
    } else {
        port_slot = 0;
    }
    if (u[0x0F] >= 4) {
        port_slot = (u8)(port_slot + 4U);
    }

    ovr33_draw_portrait(def, port_slot, pal);

    /* Unit name / title */
    g_text_y = 10;
    g_text_x = 135;
    ovr02_draw_clipped(ovr12_format_unit_title(card, line_buf), g_font_2, 222, 0xE0);

    /* Ready / Home / Unassigned checkboxes (player units or debug mode) */
    if (!g_suppress_msgs && (def->stats[0] == 0 || g_debug_flag)) {
        g_text_y = 0xB5;
        g_text_x = 0x13;
        if ((u[0x33] & 1U) != 0) {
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
        if (ovr33_is_home(e->unit_idx)) {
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
        if (!ovr33_is_home(e->unit_idx) && (u[0x33] & 1U) == 0) {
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
        ovr17_vsprintf_ret(line_buf, "Unit of %d", (int)u[0x0E]),
        g_font_2, 222, 0xE0);

    /* Loyalty */
    g_text_y = 0x1B;
    g_text_x = 135;
    reg_idx = u[0x1A];
    if (reg_idx != 0xFFU) {
        lord_name = (char *)g_temp_allocs[reg_idx];
        if (ovr02_measure_str(lord_name, (u8 *)g_font_2) < 48) {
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
    if ((i8)def->extra[0x1A] != -1) {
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

    if ((i8)def->extra[0x1A] != -1 && u[0x1A] != 0xFFU) {
        ovr02_draw_clipped(
            g_align_names[((u8 *)g_temp_allocs[u[0x1A]])[0x33]],
            g_font_2, 222, 0xE0);
    } else {
        ovr02_draw_clipped(g_align_names[def->extra[0x19]], g_font_2, 222, 0xE0);
    }

    /* Experience points (player) or XP value (monster) */
    g_text_y = 0x2F;
    g_text_x = 135;
    if ((i8)def->extra[0x1A] != -1 && def->stats[0] == 0) {
        u8 cls_idx = def->extra[0x1A];
        ovr02_draw_clipped("Experience points", g_font_2, 222, 0xE0);
        g_text_y = 0x36;
        g_text_x = 135;
        if (g_xp_tables[cls_idx][u[0x0F]] != 0UL) {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "%s/%s",
                                   ovr33_fmt_xp(tmp1, (i32)read_u32_le(u + 0x10)),
                                   ovr33_fmt_xp(tmp2, (i32)g_xp_tables[cls_idx][u[0x0F]])),
                g_font_2, 222, 0xE0);
        } else {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "%s",
                                   ovr21_fmt_commas(tmp1, read_u32_le(u + 0x10))),
                g_font_2, 222, 0xE0);
        }
    }

    if (def->stats[0] != 0) {
        ovr02_draw_clipped(
            ovr17_vsprintf_ret(line_buf, "XP value %lu", (unsigned long)ovr41_get_monster_xp(u)),
            g_font_2, 222, 0xE0);
    }

    /* Hit Points */
    g_text_y = 0x40;
    g_text_x = 135;
    ovr02_draw_clipped(
        ovr17_vsprintf_ret(line_buf, "Hit Points %d/%d",
                           (int)e->cur_hp, (int)e->max_hp),
        g_font_2, 222, 0xE0);

    /* Weapon */
    g_text_y = 0x4A;
    g_text_x = 135;
    if (g_unit_defs[def->stats[1]].weapon != NULL) {
        bonus = ovr12_get_weapon_bonus(card);
        if (bonus == 0) {
            ovr02_draw_clipped(
                ovr33_format_weapon(tmp2, def->stats[1], bonus, is_female, card),
                g_font_2, 222, 0xE0);
        } else if (bonus < 0) {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "damaged %s",
                                   ovr33_format_weapon(tmp2, def->stats[1], bonus, is_female, card)),
                g_font_2, 222, 0xE0);
        } else {
            ovr02_draw_clipped(
                ovr17_vsprintf_ret(line_buf, "+%d %s", (int)bonus,
                                   ovr33_format_weapon(tmp2, def->stats[1], bonus, is_female, card)),
                g_font_2, 222, 0xE0);
        }
    } else {
        bonus = 0;
    }

    /* Armor Class */
    g_text_y = 0x54;
    g_text_x = 135;
    if (def->stats[0] == 0) {
        bonus = ovr12_get_armor_bonus(card);
    } else {
        bonus = 0;
    }
    ovr02_draw_clipped(
        ovr17_vsprintf_ret(line_buf, "Armor class %d", (int)ovr33_calc_ac(u)),
        g_font_2, 222, 0xE0);

    /* Armor description */
    if (def->stats[0] == 0) {
        g_text_y = 0x5E;
        g_text_x = 135;
        ovr02_draw_clipped(
            ovr33_format_armor(tmp2, def->stats[1], (i8)def->extra[0x1B], bonus),
            g_font_2, 222, 0xE0);
    }

    /* Mirror Image status */
    if ((read_u16_le(u + 0x14) & 2U) != 0) {
        g_text_y = 0x68;
        g_text_x = 135;
        ovr02_draw_clipped("Mirror", g_font_2, 222, 0xE0);
    }

    plat_video_present();
    if (g_suppress_msgs) {
        ovr40_fade_in(pal);
    }
}

/* Format the ready-state suffix string for entity ent_idx into dst. */
char *ovr33_format_ready_status(u8 ent_idx, char *dst)
{
    DisplayEntity *e = &g_entities[ent_idx];
    u8 *u = e->unit;
    UnitDef *def = e->unit_def;

    if ((u[0x33] & 1U) != 0) {
        return ovr17_vsprintf_ret(dst, "  %s is ready.",
                                  ovr15_capitalize_temp(def->name));
    }
    return ovr17_vsprintf_ret(dst, "  %s is not readied.",
                              ovr15_capitalize_temp(def->name));
}

/* Clear the primary-ready flag (bit 2) on all units belonging to reg_idx. */
void ovr33_clear_region_ready(i8 reg_idx)
{
    u16 i;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_AT(i);
        if ((i8)u[0x1A] == reg_idx) {
            u[0x33] &= (u8)~0x04U;
        }
    }
}

/* Toggle the Ready flag on entity ent_idx and update the card message. */
void ovr33_toggle_ready(u8 ent_idx)
{
    char status_buf[80];
    char msg_buf[120];
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &g_entities[ent_idx];
    u8 *u = e->unit;
    UnitDef *def = e->unit_def;

    u[0x33] ^= 1U;
    if ((u[0x33] & 1U) != 0) {
        ovr33_clear_region_ready((i8)u[0x1A]);
        u[0x33] |= 4U;
        unit_idx = e->unit_idx;
        ovr14_update_unit_order(unit_idx, 0, 0, tmp);
    } else {
        u[0x33] &= (u8)~0x04U;
    }
    u[0x33] &= (u8)~0x02U;

    ovr33_draw_unit_card(e, NULL);

    if ((u[0x33] & 1U) != 0) {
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

/* Return 1 if unit_idx has the Home flag set and is stationed at the current tile. */
u8 ovr33_is_home(i16 unit_idx)
{
    u8 *u = UNIT_AT(unit_idx);

    if ((u[0x33] & 2U) == 0) {
        return 0;
    }
    if (ovr24_tile_to_map_x(read_i16_le(u + 0)) != ovr24_tile_to_map_x(g_map_seed_y)) {
        return 0;
    }
    if (read_i16_le(u + 2) != g_map_seed_x) {
        return 0;
    }
    if (ovr24_tile_to_map_x(read_i16_le(u + 4)) != ovr24_tile_to_map_x(g_map_seed_y)) {
        return 0;
    }
    if (read_i16_le(u + 6) != g_map_seed_x) {
        return 0;
    }
    if (read_i16_le(u + 8) != 0) {
        return 0;
    }
    if (read_i16_le(u + 10) != 0) {
        return 0;
    }
    return 1;
}

/* Anchor entity ent_idx as Home at the current map tile. */
void ovr33_set_home(u8 ent_idx)
{
    char msg_buf[200];
    UnitDef *def;
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &g_entities[ent_idx];
    u8 *u;
    i16 wx;

    unit_idx = e->unit_idx;
    def = e->unit_def;
    u = UNIT_AT(unit_idx);

    wx = ovr23_wrap_map_x(g_map_seed_y, g_map_seed_x);
    write_i16_le(u + 0, wx);
    write_i16_le(u + 2, g_map_seed_x);
    write_i16_le(u + 4, wx);
    write_i16_le(u + 6, g_map_seed_x);
    u[0x33] |= 2U;
    u[0x33] &= (u8)~0x05U;

    ovr14_update_unit_order(unit_idx, 0, 0, tmp);
    ovr33_card_msg(
        ovr17_vsprintf_ret(msg_buf,
                           "%s is now based at (%d, %d). This unit will remain home when attracted.",
                           ovr15_capitalize_temp(def->name),
                           (int)ovr24_tile_to_map_x(g_map_seed_y),
                           (int)g_map_seed_x));
    ovr33_draw_unit_card(e, NULL);
}

/* Clear the Home anchor on entity ent_idx. */
void ovr33_clear_home(u8 ent_idx)
{
    char msg_buf[200];
    UnitDef *def;
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &g_entities[ent_idx];
    u8 *u;
    i16 wx;

    unit_idx = e->unit_idx;
    def = e->unit_def;
    u = UNIT_AT(unit_idx);

    wx = ovr23_wrap_map_x(g_map_seed_y, g_map_seed_x);
    write_i16_le(u + 0, wx);
    write_i16_le(u + 2, g_map_seed_x);
    write_i16_le(u + 4, wx);
    write_i16_le(u + 6, g_map_seed_x);
    u[0x33] &= (u8)~0x02U;

    ovr14_update_unit_order(unit_idx, 0, 0, tmp);
    ovr33_card_msg(
        ovr17_vsprintf_ret(msg_buf,
                           "%s can now be called away from home.",
                           ovr15_capitalize_temp(def->name)));
    ovr33_draw_unit_card(e, NULL);
}

/* Find the display entity with the next higher unit_idx, or 0xFF if none. */
u8 ovr33_next_entity(u8 ent_idx)
{
    u8 best = 0xFF;
    i16 best_uid = 0x7FFF;
    i16 cur_uid = g_entities[ent_idx].unit_idx;
    i16 i;
    i16 uid;

    for (i = 0; i < (i16)g_entity_count; i++) {
        uid = g_entities[i].unit_idx;
        if (uid > cur_uid && uid < best_uid) {
            best_uid = uid;
            best = (u8)i;
        }
    }
    return best;
}

/* Find the display entity with the next lower unit_idx, or 0xFF if none. */
u8 ovr33_prev_entity(u8 ent_idx)
{
    u8 best = 0xFF;
    i16 best_uid = -1;
    i16 cur_uid = g_entities[ent_idx].unit_idx;
    i16 i;
    i16 uid;

    for (i = 0; i < (i16)g_entity_count; i++) {
        uid = g_entities[i].unit_idx;
        if (uid < cur_uid && uid > best_uid) {
            best_uid = uid;
            best = (u8)i;
        }
    }
    return best;
}

/* Split the unit stack represented by display entity ent_idx. */
void ovr33_split_entity(u8 ent_idx)
{
    ovr15_split_unit(g_entities[ent_idx].unit_idx);
}

/* Enter card view for entity ent_idx, draw card, and start class/monster theme. */
void ovr33_open_card_view(i16 ent_idx)
{
    DisplayEntity *e = &g_entities[ent_idx];
    i16 unit_idx = e->unit_idx;
    u8 uid = UNIT_AT(unit_idx)[0x0D];
    UnitDef *def = &g_unit_defs[uid];

    ovr21_enter_card_mode();
    g_card_mode = 2;
    ovr33_draw_unit_card(e, NULL);
    ovr33_card_msg("");

    if (def->stats[0] == 0) {
        if (def->extra[0x1A] == 0 || def->extra[0x1A] == 4) {
            g_midi_loop_track = 0x43;
        } else if (def->extra[0x1A] == 2) {
            g_midi_loop_track = 0x42;
        } else if (def->extra[0x1A] == 5 || def->extra[0x1A] == 1) {
            g_midi_loop_track = 0x27;
        } else if (def->extra[0x1A] == 6) {
            g_midi_loop_track = 0x28;
        } else if (def->extra[0x1A] == 3) {
            g_midi_loop_track = 0x20;
        } else {
            g_midi_loop_track = 0x0C;
        }
    } else if ((read_u16_le(def->extra + 0x14) & 8U) != 0) {
        g_midi_loop_track = 0x59;
    } else {
        g_midi_loop_track = 0x29;
    }

    if (!ovr11_any_playing()) {
        ovr11_play_music((u8)g_midi_loop_track, 0);
    }
}

/* Interactive character-sheet inspection loop for display entity ent_idx. */
void ovr33_inspect_entity(u8 ent_idx)
{
    char *menu_items[10];
    u8 menu_ids[10];
    u8 redraw;
    u8 done;
    u8 choice;
    u8 cls;
    i16 count;
    i16 unit_idx;
    DisplayEntity *e;
    u8 *u;
    UnitDef *def;

    if (ent_idx >= g_entity_count) {
        return;
    }

    ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, g_screen_fb);
    plat_video_present();
    g_force_exit_card = 0;
    ovr14_main_menu();
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;
    g_midi_loop_track = -1;

    do {
        while (g_debug_level_up) {
            e = &g_entities[ent_idx];
            def = e->unit_def;
            u = e->unit;
            cls = def->extra[0x1A];
            if (cls == 0xFFU) {
                cls = 0;
            }
            if (g_xp_tables[cls][u[0x0F]] != 0UL) {
                write_u32_le(u + 0x10, g_xp_tables[cls][u[0x0F]]);
                ovr41_level_up_unit(u);
            }
            g_debug_level_up--;
        }

        e = &g_entities[ent_idx];
        unit_idx = e->unit_idx;
        ovr33_open_card_view((i16)ent_idx);

        u = UNIT_AT(unit_idx);
        if (read_i16_le(u + 6) == g_map_seed_x &&
            ovr24_tile_to_map_x(read_i16_le(u + 4)) == ovr24_tile_to_map_x(g_map_seed_y)) {
            ovr39_draw_banner_crest(e->unit[0x1A]);
        }

        do {
            count = 0;

            menu_ids[count] = 4;
            if (ovr33_prev_entity(ent_idx) != 0xFFU) {
                menu_items[count++] = "Previous";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 5;
            if (ovr33_next_entity(ent_idx) != 0xFFU) {
                menu_items[count++] = "Next";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 7;
            if (g_entities[ent_idx].unit[0x1A] != 0xFFU) {
                menu_items[count++] = "Leader";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 9;
            menu_items[count++] = "Help";

            menu_ids[count] = 6;
            menu_items[count++] = "Done";

            if (g_entities[ent_idx].unit_def->stats[0] == 0) {
                g_unit_card_hotkeys = 1;
            }
            choice = ovr28_run_menu(menu_items, count, NULL, 0);
            g_unit_card_hotkeys = 0;

            if (choice > 0 && choice < 10U) {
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
                if ((g_entities[ent_idx].unit[0x33] & 1U) == 0) {
                    ovr33_toggle_ready(ent_idx);
                }
                break;

            case 2:
            case 8:
            case 0xFD:
                if (!ovr33_is_home(g_entities[ent_idx].unit_idx)) {
                    ovr33_set_home(ent_idx);
                }
                break;

            case 0xFE:
                if ((g_entities[ent_idx].unit[0x33] & 1U) != 0) {
                    ovr33_toggle_ready(ent_idx);
                }
                if (ovr33_is_home(g_entities[ent_idx].unit_idx)) {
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
                if (g_entities[ent_idx].unit[0x1A] != 0xFFU) {
                    ovr11_stop_all();
                    g_midi_loop_track = -1;
                    ovr21_show_leader(g_entities[ent_idx].unit[0x1A]);
                    if (g_force_exit_card) {
                        done = 1;
                    } else {
                        e = &g_entities[ent_idx];
                        unit_idx = e->unit_idx;
                        ovr33_open_card_view((i16)ent_idx);
                        u = UNIT_AT(unit_idx);
                        if (read_i16_le(u + 6) == g_map_seed_x &&
                            ovr24_tile_to_map_x(read_i16_le(u + 4)) ==
                            ovr24_tile_to_map_x(g_map_seed_y)) {
                            ovr39_draw_banner_crest(e->unit[0x1A]);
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

/* Hit-test screen coordinates (x, y) against display entities and open card. */
u8 ovr33_click_entity(i16 x, i16 y)
{
    i16 hit = mouse_hit_entity(x, y);

    if (hit == -1) {
        return 0;
    }
    ovr33_inspect_entity((u8)hit);
    return 1;
}

/* Restore main game viewport, HUD, palette, and party panels after closing card. */
void ovr33_close_card(void)
{
    u8 pal[768];
    void *pal_res;
    RectBuf rect;
    u8 *buf;
    i16 i;

    g_cursor_busy = 1;
    buf = (u8 *)ovr17_alloc(0xFA0FUL);
    g_vga_fb = buf;

    rect.y1 = 7;
    rect.y2 = 194;
    rect.x1 = 8;
    rect.x2 = 226;
    rect.fb = buf;

    ovr00_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, buf);
    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &rect, 0);
    ovr06_blit(g_hud_overlay_sprite, 0, 0, &rect, 16, 0);

    pal_res = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(pal_res, pal);

    ovr00_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, g_screen_fb);
    plat_video_set_palette(pal);
    ovr10_copy_rect(&rect);

    g_vga_fb = g_screen_fb;
    ovr28_redraw_world();

    for (i = 0; i <= 4; i++) {
        ovr01_update_party_slot(i);
        ovr01_draw_party_btn(i, g_screen_fb);
    }

    g_bar_state_9016 = 0xFF;
    ovr14_refresh_bottom_bar();
    plat_video_present();
    ovr17_free(buf);
    ovr11_stop_all();
    g_midi_loop_track = -1;
    g_card_mode = 0;
}

/* Display a word-wrapped message inside the unit card's lower message area. */
void ovr33_card_msg(char *msg)
{
    RectBuf rect;
    u16 len;

    rect = g_screen_rect;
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
    g_vga_fb = g_screen_fb;
    ovr06_blit(g_res_929c[0], 0, 0, &rect, 16, 0);

    g_text_x = 0x13;
    g_text_y = (u16)rect.y1;
    for (;;) {
        len = ovr02_draw_line(msg, g_font, 0xD7, 0xED);
        if ((size_t)len >= strlen(msg)) {
            plat_video_present();
            ovr17_flush_msg();
            return;
        }
        msg += len;
        g_text_y = (u16)(g_text_y + 11U);
        g_text_x = 0x13;
    }
}
