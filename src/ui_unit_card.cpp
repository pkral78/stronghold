/*
 * ui_unit_card.c: Unit info / character sheet card & interactive inspection UI.
 */
#include <stdio.h>
#include <string.h>
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Return BECMI demihuman attack rank letter ('A'..'L'), or '0' if none. */
char unit_card_rank_letter(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const UnitDef *def = e->unit_def;
    Unit *u = e->unit;

    if (def->char_class == 4 && u->level > 11) {
        return (char)(u->level + '7');
    } else if (def->char_class == 5 && u->level > 9) {
        return (char)(u->level + '9');
    } else if (def->char_class == 6 && u->level > 7) {
        return (char)(u->level + '9');
    }
    return '0';
}

/* Return displayed level capped at demihuman maximum (Elf 12, Dwarf 10, Halfling 8). */
u8 unit_card_capped_level(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const UnitDef *def = e->unit_def;
    Unit *u = e->unit;

    if (def->char_class == 4 && u->level > 12) {
        return 12;
    } else if (def->char_class == 5 && u->level > 10) {
        return 10;
    } else if (def->char_class == 6 && u->level > 8) {
        return 8;
    }
    return u->level;
}

/* Blit the unit-card parchment backdrop and right-side scroll panel. */
void unit_card_draw_bg(void)
{
    sprite_blit_clipped(engine_ctx().assets.backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    sprite_blit_rle(engine_ctx().assets.hud_buttons[0], 0x0ADFU, g_screen_fb);
    plat_video_present();
}

/* Return 1 if this demihuman unit has an attack rank letter beyond max level. */
u8 unit_card_has_rank_letter(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const UnitDef *def = e->unit_def;
    Unit *u = e->unit;

    if (def->char_class == 4 && u->level > 11) {
        return 1;
    } else if (def->char_class == 5 && u->level > 9) {
        return 1;
    } else if (def->char_class == 6 && u->level > 7) {
        return 1;
    }
    return 0;
}

/* Load card base palette + portrait sub-palette and blit the unit portrait. */
void unit_card_draw_portrait(const void *unit_def, u8 slot, u8 *pal_out)
{
    const UnitDef *def = (const UnitDef *)unit_def;
    u8 uid = (u8)(def - kUnitDefs);
    void *pal_res;
    DatEntry *spr;
    DatEntry *pal_ent;
    u8 *sub_pal;

    pal_res = res_load(engine_ctx().assets.dialog_btns[6]);
    season_unpack_palette(pal_res, pal_out);

    spr = engine_ctx().assets.unit_rt[uid].port_spr[slot];
    pal_ent = engine_ctx().assets.unit_rt[uid].port_pal[slot];
    if (spr != NULL && pal_ent != NULL) {
        sub_pal = (u8 *)res_load(pal_ent);
        memcpy(pal_out + 3, sub_pal + 3, 0xED);
        memcpy(pal_out + 0x1E0, sub_pal + 0x1E0, 0x90);
    }

    if (!g_suppress_msgs) {
        plat_video_set_palette(pal_out);
    }

    if (spr != NULL) {
        gfx_fill_rect(15, 9, 131, 114, 0xEC, g_screen_fb);
        sprite_blit(spr, 16, 10, &g_screen_rect, 16, 0);
    }
    plat_video_present();
}

/* Extract the idx-th comma-separated token from csv into dst. */
char *unit_card_pick_csv_item(u8 idx, char *dst, const char *csv)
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
char *unit_card_format_weapon(char *dst, u8 unit_id, i8 bonus,
                          u8 weapon_idx, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const char *wpn = kUnitDefs[unit_id].weapon;

    if (wpn != NULL) {
        if ((e->unit_def->flags3 & UDEF3_SHORT_SWORD_LABEL) != 0) {
            strcpy(dst, "short sword");
        } else {
            unit_card_pick_csv_item(weapon_idx, dst, wpn);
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
char *unit_card_format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus)
{
    if (unit_id == 1) {
        if (ac_bonus == 0) {
            strcpy(dst, "");
        } else if (ac_bonus > 0) {
            res_sprintf(dst, "+%d ring of prot.", (int)ac_bonus);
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
i8 unit_card_calc_ac(void *unit)
{
    Unit *u = (Unit *)unit;
    u8 uid = u->unit_type;
    const UnitDef *def = &kUnitDefs[uid];

    if (def->char_class == -1) {
        return def->base_ac;
    }
    return (i8)(def->base_ac - ent_get_ac_bonus(unit) -
                ent_get_stat_mod(u->region_idx, 3));
}

/* Format an XP value with commas, abbreviating >= 1,000,000 as "...K". */
char *unit_card_fmt_xp(char *dst, i32 val)
{
    size_t len;

    if (val >= 1000000) {
        kingdom_fmt_commas(dst, (u32)(val / 1000));
        len = strlen(dst);
        dst[len] = 'K';
        dst[len + 1] = '\0';
        return dst;
    }
    return kingdom_fmt_commas(dst, (u32)val);
}

/* Render the complete unit/monster character sheet card into g_screen_fb. */
void unit_card_draw(void *card, u8 *pal)
{
    DisplayEntity *e = (DisplayEntity *)card;
    u8 local_pal[768];
    char tmp2[80];
    char tmp1[120];
    char line_buf[120];
    u8 is_female;
    u8 port_slot;
    i8 bonus;
    Unit *u;
    const UnitDef *def;
    u8 reg_idx;
    char *lord_name;

    g_vga_fb = g_screen_fb;
    if (pal == NULL) {
        pal = local_pal;
    }
    if (!g_suppress_msgs) {
        unit_card_draw_bg();
    }

    u = e->unit;
    def = e->unit_def;

    if (g_debug_flag) {
        printf("Exp %ld \r", (long)(i32)u->xp);
    }

    is_female = 0;
    if ((u->trait_flags & UNIT_TRAIT_FEMALE) != 0) {
        port_slot = 1;
        is_female = 1;
    } else {
        port_slot = 0;
    }
    if (u->level >= 4) {
        port_slot = (u8)(port_slot + 4U);
    }

    unit_card_draw_portrait(def, port_slot, pal);

    /* Unit name / title */
    g_text_y = 10;
    g_text_x = 135;
    font_draw_clipped(ent_format_unit_title(card, line_buf), engine_ctx().assets.font_2, 222, 0xE0);

    /* Ready / Home / Unassigned checkboxes (player units or debug mode) */
    if (!g_suppress_msgs && (def->side == 0 || g_debug_flag)) {
        g_text_y = 0xB5;
        g_text_x = 0x13;
        if ((u->order_flags & UNIT_ORDER_READY) != 0) {
            sprite_blit(engine_ctx().assets.dialog_btns[3], 0x10, 0xB3, &g_screen_rect, 16, 0);
            g_text_x = 0x47;
            font_draw_clipped("\x7f", engine_ctx().assets.font_3, 222, 0xE0);
            g_text_x = 0x13;
        } else {
            sprite_blit(engine_ctx().assets.dialog_btns[2], 0x10, 0xB3, &g_screen_rect, 16, 0);
        }
        font_draw_clipped("Ready", engine_ctx().assets.font_3, 222, 0xE0);

        g_text_y = 0xB5;
        g_text_x = 0x57;
        if (unit_card_is_home(e->unit_idx)) {
            sprite_blit(engine_ctx().assets.dialog_btns[3], 0x54, 0xB3, &g_screen_rect, 16, 0);
            g_text_x = 0x8B;
            font_draw_clipped("\x7f", engine_ctx().assets.font_3, 222, 0xE0);
            g_text_x = 0x57;
        } else {
            sprite_blit(engine_ctx().assets.dialog_btns[2], 0x54, 0xB3, &g_screen_rect, 16, 0);
        }
        font_draw_clipped("Home", engine_ctx().assets.font_4, 222, 0xE0);

        g_text_y = 0xB5;
        g_text_x = 0x9B;
        if (!unit_card_is_home(e->unit_idx) && (u->order_flags & UNIT_ORDER_READY) == 0) {
            sprite_blit(engine_ctx().assets.dialog_btns[3], 0x98, 0xB3, &g_screen_rect, 16, 0);
            g_text_x = 0xCF;
            font_draw_clipped("\x7f", engine_ctx().assets.font_3, 222, 0xE0);
            g_text_x = 0x9B;
        } else {
            sprite_blit(engine_ctx().assets.dialog_btns[2], 0x98, 0xB3, &g_screen_rect, 16, 0);
        }
        font_draw_clipped("Unassigned", engine_ctx().assets.font_4, 222, 0xE0);
    }

    /* Unit count */
    g_text_y = 0x11;
    g_text_x = 135;
    font_draw_clipped(
        res_sprintf(line_buf, "Unit of %d", (int)u->count),
        engine_ctx().assets.font_2, 222, 0xE0);

    /* Loyalty */
    g_text_y = 0x1B;
    g_text_x = 135;
    reg_idx = u->region_idx;
    if (reg_idx != 0xFFU) {
        lord_name = engine_ctx().world.regions[reg_idx]->name;
        if (font_measure_str(lord_name, (u8 *)engine_ctx().assets.font_2) < 48) {
            font_draw_clipped(
                build_menu_fit_text(line_buf,
                               res_sprintf(tmp1, "Loyal to %s", lord_name),
                               engine_ctx().assets.font_2, 86, 3),
                engine_ctx().assets.font_2, 222, 0xE0);
        } else {
            font_draw_clipped(
                build_menu_fit_text(line_buf,
                               res_sprintf(tmp1, "L. to %s", lord_name),
                               engine_ctx().assets.font_2, 86, 3),
                engine_ctx().assets.font_2, 222, 0xE0);
        }
    }

    /* Level + Alignment */
    g_text_y = 0x25;
    g_text_x = 135;
    if (def->char_class != -1) {
        if (unit_card_has_rank_letter(card)) {
            font_draw_clipped(
                res_sprintf(line_buf, "%d%s lv rn %c, ",
                                   (int)unit_card_capped_level(card),
                                   kingdom_ordinal_suffix(unit_card_capped_level(card)),
                                   (int)unit_card_rank_letter(card)),
                engine_ctx().assets.font_2, 222, 0xE0);
        } else {
            font_draw_clipped(
                res_sprintf(line_buf, "%d%s level, ",
                                   (int)unit_card_capped_level(card),
                                   kingdom_ordinal_suffix(unit_card_capped_level(card))),
                engine_ctx().assets.font_2, 222, 0xE0);
        }
    }

    if (def->char_class != -1 && u->region_idx != 0xFFU) {
        font_draw_clipped(
            kAlignNames[engine_ctx().world.regions[u->region_idx]->alignment],
            engine_ctx().assets.font_2, 222, 0xE0);
    } else {
        font_draw_clipped(kAlignNames[def->alignment], engine_ctx().assets.font_2, 222, 0xE0);
    }

    /* Experience points (player) or XP value (monster) */
    g_text_y = 0x2F;
    g_text_x = 135;
    if (def->char_class != -1 && def->side == 0) {
        u8 cls_idx = (u8)def->char_class;
        font_draw_clipped("Experience points", engine_ctx().assets.font_2, 222, 0xE0);
        g_text_y = 0x36;
        g_text_x = 135;
        if (kXpTables[cls_idx][u->level] != 0UL) {
            font_draw_clipped(
                res_sprintf(line_buf, "%s/%s",
                                   unit_card_fmt_xp(tmp1, (i32)u->xp),
                                   unit_card_fmt_xp(tmp2, (i32)kXpTables[cls_idx][u->level])),
                engine_ctx().assets.font_2, 222, 0xE0);
        } else {
            font_draw_clipped(
                res_sprintf(line_buf, "%s",
                                   kingdom_fmt_commas(tmp1, u->xp)),
                engine_ctx().assets.font_2, 222, 0xE0);
        }
    }

    if (def->side != 0) {
        font_draw_clipped(
            res_sprintf(line_buf, "XP value %lu", (unsigned long)combat_get_monster_xp(u)),
            engine_ctx().assets.font_2, 222, 0xE0);
    }

    /* Hit Points */
    g_text_y = 0x40;
    g_text_x = 135;
    font_draw_clipped(
        res_sprintf(line_buf, "Hit Points %d/%d",
                           (int)e->cur_hp, (int)e->max_hp),
        engine_ctx().assets.font_2, 222, 0xE0);

    /* Weapon */
    g_text_y = 0x4A;
    g_text_x = 135;
    if (kUnitDefs[def->unit_id].weapon != NULL) {
        bonus = ent_get_weapon_bonus(card);
        if (bonus == 0) {
            font_draw_clipped(
                unit_card_format_weapon(tmp2, def->unit_id, bonus, is_female, card),
                engine_ctx().assets.font_2, 222, 0xE0);
        } else if (bonus < 0) {
            font_draw_clipped(
                res_sprintf(line_buf, "damaged %s",
                                   unit_card_format_weapon(tmp2, def->unit_id, bonus, is_female, card)),
                engine_ctx().assets.font_2, 222, 0xE0);
        } else {
            font_draw_clipped(
                res_sprintf(line_buf, "+%d %s", (int)bonus,
                                   unit_card_format_weapon(tmp2, def->unit_id, bonus, is_female, card)),
                engine_ctx().assets.font_2, 222, 0xE0);
        }
    } else {
        bonus = 0;
    }

    /* Armor Class */
    g_text_y = 0x54;
    g_text_x = 135;
    if (def->side == 0) {
        bonus = ent_get_armor_bonus(card);
    } else {
        bonus = 0;
    }
    font_draw_clipped(
        res_sprintf(line_buf, "Armor class %d", (int)unit_card_calc_ac(u)),
        engine_ctx().assets.font_2, 222, 0xE0);

    /* Armor description */
    if (def->side == 0) {
        g_text_y = 0x5E;
        g_text_x = 135;
        font_draw_clipped(
            unit_card_format_armor(tmp2, def->unit_id, def->base_ac, bonus),
            engine_ctx().assets.font_2, 222, 0xE0);
    }

    /* Mirror Image status */
    if ((u->status_flags & UNIT_STATUS_MIRROR) != 0) {
        g_text_y = 0x68;
        g_text_x = 135;
        font_draw_clipped("Mirror", engine_ctx().assets.font_2, 222, 0xE0);
    }

    plat_video_present();
    if (g_suppress_msgs) {
        fade_in_palette(pal);
    }
}

/* Format the ready-state suffix string for entity ent_idx into dst. */
char *unit_card_format_ready_status(u8 ent_idx, char *dst)
{
    DisplayEntity *e = &engine_ctx().battle.entities[ent_idx];
    Unit *u = e->unit;
    const UnitDef *def = e->unit_def;

    if ((u->order_flags & UNIT_ORDER_READY) != 0) {
        return res_sprintf(dst, "  %s is ready.",
                                  unit_capitalize_temp(def->name));
    }
    return res_sprintf(dst, "  %s is not readied.",
                              unit_capitalize_temp(def->name));
}

/* Clear the primary-ready flag (bit 2) on all units belonging to reg_idx. */
void unit_card_clear_region_ready(i8 reg_idx)
{
    u16 i;
    Unit *u;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if ((i8)u->region_idx == reg_idx) {
            u->order_flags &= (u8)~UNIT_ORDER_RALLY;
        }
    }
}

/* Toggle the Ready flag on entity ent_idx and update the card message. */
void unit_card_toggle_ready(u8 ent_idx)
{
    char status_buf[80];
    char msg_buf[120];
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &engine_ctx().battle.entities[ent_idx];
    Unit *u = e->unit;
    const UnitDef *def = e->unit_def;

    u->order_flags ^= UNIT_ORDER_READY;
    if ((u->order_flags & UNIT_ORDER_READY) != 0) {
        unit_card_clear_region_ready((i8)u->region_idx);
        u->order_flags |= UNIT_ORDER_RALLY;
        unit_idx = e->unit_idx;
        sim_update_unit_order(unit_idx, 0, 0, tmp);
    } else {
        u->order_flags &= (u8)~UNIT_ORDER_RALLY;
    }
    u->order_flags &= (u8)~UNIT_ORDER_HOME;

    unit_card_draw(e, NULL);

    if ((u->order_flags & UNIT_ORDER_READY) != 0) {
        unit_card_msg(
            res_sprintf(msg_buf,
                               "Ready characters are the first to come when attracted.%s",
                               unit_card_format_ready_status(ent_idx, status_buf)));
    } else {
        unit_card_msg(
            res_sprintf(msg_buf, "%s is no longer ready.",
                               unit_capitalize_temp(def->name)));
    }
}

/* Return 1 if unit_idx has the Home flag set and is stationed at the current tile. */
u8 unit_card_is_home(i16 unit_idx)
{
    Unit *u = &engine_ctx().world.units[(u16)unit_idx];

    if ((u->order_flags & UNIT_ORDER_HOME) == 0) {
        return 0;
    }
    if (offscreen_tile_to_map_x(u->x) != offscreen_tile_to_map_x(engine_ctx().world.map_seed_y)) {
        return 0;
    }
    if (u->y != engine_ctx().world.map_seed_x) {
        return 0;
    }
    if (offscreen_tile_to_map_x(u->home_x) != offscreen_tile_to_map_x(engine_ctx().world.map_seed_y)) {
        return 0;
    }
    if (u->home_y != engine_ctx().world.map_seed_x) {
        return 0;
    }
    if (u->dest_x != 0) {
        return 0;
    }
    if (u->dest_y != 0) {
        return 0;
    }
    return 1;
}

/* Anchor entity ent_idx as Home at the current map tile. */
void unit_card_set_home(u8 ent_idx)
{
    char msg_buf[200];
    const UnitDef *def;
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &engine_ctx().battle.entities[ent_idx];
    Unit *u;
    i16 wx;

    unit_idx = e->unit_idx;
    def = e->unit_def;
    u = &engine_ctx().world.units[(u16)unit_idx];

    wx = build_wrap_map_x(engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x);
    u->x = wx;
    u->y = engine_ctx().world.map_seed_x;
    u->home_x = wx;
    u->home_y = engine_ctx().world.map_seed_x;
    u->order_flags |= UNIT_ORDER_HOME;
    u->order_flags &= (u8)~(UNIT_ORDER_READY | UNIT_ORDER_RALLY);

    sim_update_unit_order(unit_idx, 0, 0, tmp);
    unit_card_msg(
        res_sprintf(msg_buf,
                           "%s is now based at (%d, %d). This unit will remain home when attracted.",
                           unit_capitalize_temp(def->name),
                           (int)offscreen_tile_to_map_x(engine_ctx().world.map_seed_y),
                           (int)engine_ctx().world.map_seed_x));
    unit_card_draw(e, NULL);
}

/* Clear the Home anchor on entity ent_idx. */
void unit_card_clear_home(u8 ent_idx)
{
    char msg_buf[200];
    const UnitDef *def;
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &engine_ctx().battle.entities[ent_idx];
    Unit *u;
    i16 wx;

    unit_idx = e->unit_idx;
    def = e->unit_def;
    u = &engine_ctx().world.units[(u16)unit_idx];

    wx = build_wrap_map_x(engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x);
    u->x = wx;
    u->y = engine_ctx().world.map_seed_x;
    u->home_x = wx;
    u->home_y = engine_ctx().world.map_seed_x;
    u->order_flags &= (u8)~UNIT_ORDER_HOME;

    sim_update_unit_order(unit_idx, 0, 0, tmp);
    unit_card_msg(
        res_sprintf(msg_buf,
                           "%s can now be called away from home.",
                           unit_capitalize_temp(def->name)));
    unit_card_draw(e, NULL);
}

/* Find the display entity with the next higher unit_idx, or 0xFF if none. */
u8 unit_card_next_entity(u8 ent_idx)
{
    u8 best = 0xFF;
    i16 best_uid = 0x7FFF;
    i16 cur_uid = engine_ctx().battle.entities[ent_idx].unit_idx;
    i16 i;
    i16 uid;

    for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
        uid = engine_ctx().battle.entities[i].unit_idx;
        if (uid > cur_uid && uid < best_uid) {
            best_uid = uid;
            best = (u8)i;
        }
    }
    return best;
}

/* Find the display entity with the next lower unit_idx, or 0xFF if none. */
u8 unit_card_prev_entity(u8 ent_idx)
{
    u8 best = 0xFF;
    i16 best_uid = -1;
    i16 cur_uid = engine_ctx().battle.entities[ent_idx].unit_idx;
    i16 i;
    i16 uid;

    for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
        uid = engine_ctx().battle.entities[i].unit_idx;
        if (uid < cur_uid && uid > best_uid) {
            best_uid = uid;
            best = (u8)i;
        }
    }
    return best;
}

/* Split the unit stack represented by display entity ent_idx. */
void unit_card_split_entity(u8 ent_idx)
{
    unit_split(engine_ctx().battle.entities[ent_idx].unit_idx);
}

/* Enter card view for entity ent_idx, draw card, and start class/monster theme. */
void unit_card_open(i16 ent_idx)
{
    DisplayEntity *e = &engine_ctx().battle.entities[ent_idx];
    i16 unit_idx = e->unit_idx;
    u8 uid = engine_ctx().world.units[(u16)unit_idx].unit_type;
    const UnitDef *def = &kUnitDefs[uid];

    kingdom_enter_card_mode();
    g_card_mode = 2;
    unit_card_draw(e, NULL);
    unit_card_msg("");

    i8 midi_track = 0x29;
    if (def->side == 0) {
        if (def->char_class == 0 || def->char_class == 4) {
            midi_track = 0x43;
        } else if (def->char_class == 2) {
            midi_track = 0x42;
        } else if (def->char_class == 5 || def->char_class == 1) {
            midi_track = 0x27;
        } else if (def->char_class == 6) {
            midi_track = 0x28;
        } else if (def->char_class == 3) {
            midi_track = 0x20;
        } else {
            midi_track = 0x0C;
        }
    } else if ((def->flags3 & UDEF3_STR_DMG_BONUS) != 0) {
        midi_track = 0x59;
    }
    engine_ctx().audio.set_midi_loop_track(midi_track);

    if (!audio_any_playing()) {
        audio_play_music((u8)midi_track, 0);
    }
}

/* Interactive character-sheet inspection loop for display entity ent_idx. */
void unit_card_inspect_entity(u8 ent_idx)
{
    const char *menu_items[10];
    u8 menu_ids[10];
    u8 redraw;
    u8 done;
    u8 choice;
    u8 cls;
    i16 count;
    i16 unit_idx;
    DisplayEntity *e;
    Unit *u;
    const UnitDef *def;

    if (ent_idx >= engine_ctx().battle.entity_count) {
        return;
    }

    sprite_blit_rle(engine_ctx().assets.msg_box_sprite, 0xC31DU, g_screen_fb);
    plat_video_present();
    g_force_exit_card = 0;
    orders_flush_cur_tile();
    hud_clear_card_bg();
    audio_stop_all();
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;
    engine_ctx().audio.set_midi_loop_track(-1);

    do {
        while (g_debug_level_up) {
            e = &engine_ctx().battle.entities[ent_idx];
            def = e->unit_def;
            u = e->unit;
            cls = (u8)def->char_class;
            if (cls == 0xFFU) {
                cls = 0;
            }
            if (kXpTables[cls][u->level] != 0UL) {
                u->xp = kXpTables[cls][u->level];
                combat_level_up_unit(u);
            }
            g_debug_level_up--;
        }

        e = &engine_ctx().battle.entities[ent_idx];
        unit_idx = e->unit_idx;
        unit_card_open((i16)ent_idx);

        u = &engine_ctx().world.units[(u16)unit_idx];
        if (u->home_y == engine_ctx().world.map_seed_x &&
            offscreen_tile_to_map_x(u->home_x) == offscreen_tile_to_map_x(engine_ctx().world.map_seed_y)) {
            advisor_speak_neighborhood(e->unit->region_idx);
        }

        do {
            count = 0;

            menu_ids[count] = 4;
            if (unit_card_prev_entity(ent_idx) != 0xFFU) {
                menu_items[count++] = "Previous";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 5;
            if (unit_card_next_entity(ent_idx) != 0xFFU) {
                menu_items[count++] = "Next";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 7;
            if (engine_ctx().battle.entities[ent_idx].unit->region_idx != 0xFFU) {
                menu_items[count++] = "Leader";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 9;
            menu_items[count++] = "Help";

            menu_ids[count] = 6;
            menu_items[count++] = "Done";

            if (engine_ctx().battle.entities[ent_idx].unit_def->side == 0) {
                g_unit_card_hotkeys = 1;
            }
            choice = menu_run(menu_items, count, NULL, 0);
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
                if ((engine_ctx().battle.entities[ent_idx].unit->order_flags & UNIT_ORDER_READY) == 0) {
                    unit_card_toggle_ready(ent_idx);
                }
                break;

            case 2:
            case 8:
            case 0xFD:
                if (!unit_card_is_home(engine_ctx().battle.entities[ent_idx].unit_idx)) {
                    unit_card_set_home(ent_idx);
                }
                break;

            case 0xFE:
                if ((engine_ctx().battle.entities[ent_idx].unit->order_flags & UNIT_ORDER_READY) != 0) {
                    unit_card_toggle_ready(ent_idx);
                }
                if (unit_card_is_home(engine_ctx().battle.entities[ent_idx].unit_idx)) {
                    unit_card_clear_home(ent_idx);
                }
                break;

            case 3:
                unit_card_split_entity(ent_idx);
                redraw = 1;
                break;

            case 4:
                ent_idx = unit_card_prev_entity(ent_idx);
                redraw = 1;
                break;

            case 5:
                ent_idx = unit_card_next_entity(ent_idx);
                redraw = 1;
                break;

            case 7:
                if (engine_ctx().battle.entities[ent_idx].unit->region_idx != 0xFFU) {
                    audio_stop_all();
                    engine_ctx().audio.set_midi_loop_track(-1);
                    kingdom_show_leader(engine_ctx().battle.entities[ent_idx].unit->region_idx);
                    if (g_force_exit_card) {
                        done = 1;
                    } else {
                        e = &engine_ctx().battle.entities[ent_idx];
                        unit_idx = e->unit_idx;
                        unit_card_open((i16)ent_idx);
                        u = &engine_ctx().world.units[(u16)unit_idx];
                        if (u->home_y == engine_ctx().world.map_seed_x &&
                            offscreen_tile_to_map_x(u->home_x) ==
                            offscreen_tile_to_map_x(engine_ctx().world.map_seed_y)) {
                            advisor_speak_neighborhood(e->unit->region_idx);
                        }
                    }
                }
                break;

            case 9:
                help_run_menu();
                redraw = 1;
                break;
            }
        } while (!done && !redraw);
    } while (!done);

    if (!g_force_exit_card) {
        unit_card_close();
        view_redraw_all();
    }
}

/* Hit-test screen coordinates (x, y) against display entities and open card. */
u8 unit_card_click_entity(i16 x, i16 y)
{
    i16 hit = mouse_hit_entity(x, y);

    if (hit == -1) {
        return 0;
    }
    unit_card_inspect_entity((u8)hit);
    return 1;
}

/* Restore main game viewport, HUD, palette, and party panels after closing card. */
void unit_card_close(void)
{
    u8 pal[768];
    void *pal_res;
    RectBuf rect;
    u8 *buf;
    i16 i;

    engine_ctx().cursor.busy = 1;
    buf = (u8 *)res_alloc(0xFA0FUL);
    g_vga_fb = buf;

    rect.y1 = 7;
    rect.y2 = 194;
    rect.x1 = 8;
    rect.x2 = 226;
    rect.fb = buf;

    gfx_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, buf);
    sprite_blit_clipped(engine_ctx().assets.backdrop_sprite, 0, 0, &rect, 0);
    sprite_blit(engine_ctx().assets.hud_overlay_sprite, 0, 0, &rect, 16, 0);

    pal_res = res_load(engine_ctx().assets.pal_entry);
    season_unpack_palette(pal_res, pal);

    gfx_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, g_screen_fb);
    plat_video_set_palette(pal);
    render3d_copy_rect(&rect);

    g_vga_fb = g_screen_fb;
    menu_redraw_world();

    for (i = 0; i <= 4; i++) {
        hud_update_party_slot(i);
        hud_draw_party_btn(i, g_screen_fb);
    }

    g_bottom_bar_mode = 0xFF;
    sim_refresh_bottom_bar();
    plat_video_present();
    res_free(buf);
    audio_stop_all();
    engine_ctx().audio.set_midi_loop_track(-1);
    g_card_mode = 0;
}

/* Display a word-wrapped message inside the unit card's lower message area. */
void unit_card_msg(const char *msg)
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
    sprite_blit(engine_ctx().assets.talkwin_parts[0], 0, 0, &rect, 16, 0);

    g_text_x = 0x13;
    g_text_y = (u16)rect.y1;
    for (;;) {
        len = font_draw_line(msg, engine_ctx().assets.font, 0xD7, 0xED);
        if ((size_t)len >= strlen(msg)) {
            plat_video_present();
            res_flush_msg();
            return;
        }
        msg += len;
        g_text_y = (u16)(g_text_y + 11U);
        g_text_x = 0x13;
    }
}

} // namespace stronghold
