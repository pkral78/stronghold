/*
 * ui_unit_card.c: Unit info / character sheet card & interactive inspection UI.
 */
#include <stdio.h>
#include <string.h>
#include "plat_video.hpp"
#include "strong.hpp"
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
void unit_card_draw_bg(GameApp &app)
{
    app.renderer.blitter().blit_clipped(app.assets.backdrop_sprite, 0, 0, &app.hud.side_panel_rect, 0);
    app.renderer.blitter().blit_rle(app.assets.hud_buttons[0], 0x0ADFU, app.screen_fb());
    app.plat.video.present();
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
void unit_card_draw_portrait(GameApp &app, const void *unit_def, u8 slot, u8 *pal_out)
{
    const UnitDef *def = (const UnitDef *)unit_def;
    u8 uid = (u8)(def - kUnitDefs);
    void *pal_res;
    DatEntry *spr;
    DatEntry *pal_ent;
    u8 *sub_pal;

    pal_res = app.assets.load(app.assets.dialog_btns[6]);
    app.renderer.palette().unpack_season_palette(pal_res, pal_out);

    spr = app.assets.unit_rt[uid].port_spr[slot];
    pal_ent = app.assets.unit_rt[uid].port_pal[slot];
    if (spr != NULL && pal_ent != NULL) {
        sub_pal = (u8 *)app.assets.load(pal_ent);
        memcpy(pal_out + 3, sub_pal + 3, 0xED);
        memcpy(pal_out + 0x1E0, sub_pal + 0x1E0, 0x90);
    }

    if (!app.engine.config_mut().suppress_msgs) {
        app.plat.video.set_palette(pal_out);
    }

    if (spr != NULL) {
        gfx_fill_rect(15, 9, 131, 114, 0xEC, app.screen_fb());
        app.renderer.blitter().blit(spr, 16, 10, &app.hud.screen_rect, 16, 0);
    }
    app.plat.video.present();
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
            AssetStore::sprintf(dst, "+%d ring of prot.", (int)ac_bonus);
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
i8 unit_card_calc_ac(GameApp &app, void *unit)
{
    return app.engine.units().calc_ac(static_cast<const Unit *>(unit));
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
void unit_card_draw(GameApp &app, void *card, u8 *pal)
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

    app.hud.vga_fb = app.screen_fb();
    if (pal == NULL) {
        pal = local_pal;
    }
    if (!app.engine.config_mut().suppress_msgs) {
        unit_card_draw_bg(app);
    }

    u = e->unit;
    def = e->unit_def;

    if (app.engine.config_mut().debug_flag) {
        printf("Exp %ld \r", (long)(i32)u->xp);
    }

    is_female = 0;
    if ((u->trait_flags & to_raw(UnitTrait::Female)) != 0) {
        port_slot = 1;
        is_female = 1;
    } else {
        port_slot = 0;
    }
    if (u->level >= 4) {
        port_slot = (u8)(port_slot + 4U);
    }

    unit_card_draw_portrait(app, def, port_slot, pal);

    /* Unit name / title */
    app.hud.text_y = 10;
    app.hud.text_x = 135;
    app.renderer.font().draw_clipped(BattleSim::format_unit_title(e, line_buf), app.assets.font_2, 222, 0xE0);

    /* Ready / Home / Unassigned checkboxes (player units or debug mode) */
    if (!app.engine.config_mut().suppress_msgs && (def->side == 0 || app.engine.config_mut().debug_flag)) {
        app.hud.text_y = 0xB5;
        app.hud.text_x = 0x13;
        if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
            app.renderer.blitter().blit(app.assets.dialog_btns[3], 0x10, 0xB3, &app.hud.screen_rect, 16, 0);
            app.hud.text_x = 0x47;
            app.renderer.font().draw_clipped("\x7f", app.assets.font_3, 222, 0xE0);
            app.hud.text_x = 0x13;
        } else {
            app.renderer.blitter().blit(app.assets.dialog_btns[2], 0x10, 0xB3, &app.hud.screen_rect, 16, 0);
        }
        app.renderer.font().draw_clipped("Ready", app.assets.font_3, 222, 0xE0);

        app.hud.text_y = 0xB5;
        app.hud.text_x = 0x57;
        if (unit_card_is_home(app, e->unit_idx)) {
            app.renderer.blitter().blit(app.assets.dialog_btns[3], 0x54, 0xB3, &app.hud.screen_rect, 16, 0);
            app.hud.text_x = 0x8B;
            app.renderer.font().draw_clipped("\x7f", app.assets.font_3, 222, 0xE0);
            app.hud.text_x = 0x57;
        } else {
            app.renderer.blitter().blit(app.assets.dialog_btns[2], 0x54, 0xB3, &app.hud.screen_rect, 16, 0);
        }
        app.renderer.font().draw_clipped("Home", app.assets.font_4, 222, 0xE0);

        app.hud.text_y = 0xB5;
        app.hud.text_x = 0x9B;
        if (!unit_card_is_home(app, e->unit_idx) && (u->order_flags & to_raw(UnitOrder::Ready)) == 0) {
            app.renderer.blitter().blit(app.assets.dialog_btns[3], 0x98, 0xB3, &app.hud.screen_rect, 16, 0);
            app.hud.text_x = 0xCF;
            app.renderer.font().draw_clipped("\x7f", app.assets.font_3, 222, 0xE0);
            app.hud.text_x = 0x9B;
        } else {
            app.renderer.blitter().blit(app.assets.dialog_btns[2], 0x98, 0xB3, &app.hud.screen_rect, 16, 0);
        }
        app.renderer.font().draw_clipped("Unassigned", app.assets.font_4, 222, 0xE0);
    }

    /* Unit count */
    app.hud.text_y = 0x11;
    app.hud.text_x = 135;
    app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "Unit of %d", (int)u->count),
        app.assets.font_2, 222, 0xE0);

    /* Loyalty */
    app.hud.text_y = 0x1B;
    app.hud.text_x = 135;
    reg_idx = u->region_idx;
    if (reg_idx != 0xFFU) {
        lord_name = app.engine.world_mut().regions[reg_idx]->name;
        if (FontRenderer::measure_str(lord_name, (u8 *)app.assets.font_2) < 48) {
            app.renderer.font().draw_clipped(build_menu_fit_text(line_buf,
                               AssetStore::sprintf(tmp1, "Loyal to %s", lord_name),
                               app.assets.font_2, 86, 3),
                app.assets.font_2, 222, 0xE0);
        } else {
            app.renderer.font().draw_clipped(build_menu_fit_text(line_buf,
                               AssetStore::sprintf(tmp1, "L. to %s", lord_name),
                               app.assets.font_2, 86, 3),
                app.assets.font_2, 222, 0xE0);
        }
    }

    /* Level + Alignment */
    app.hud.text_y = 0x25;
    app.hud.text_x = 135;
    if (def->char_class != -1) {
        if (unit_card_has_rank_letter(card)) {
            app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "%d%s lv rn %c, ",
                                   (int)unit_card_capped_level(card),
                                   kingdom_ordinal_suffix(unit_card_capped_level(card)),
                                   (int)unit_card_rank_letter(card)),
                app.assets.font_2, 222, 0xE0);
        } else {
            app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "%d%s level, ",
                                   (int)unit_card_capped_level(card),
                                   kingdom_ordinal_suffix(unit_card_capped_level(card))),
                app.assets.font_2, 222, 0xE0);
        }
    }

    if (def->char_class != -1 && u->region_idx != 0xFFU) {
        app.renderer.font().draw_clipped(kAlignNames[app.engine.world_mut().regions[u->region_idx]->alignment],
            app.assets.font_2, 222, 0xE0);
    } else {
        app.renderer.font().draw_clipped(kAlignNames[def->alignment], app.assets.font_2, 222, 0xE0);
    }

    /* Experience points (player) or XP value (monster) */
    app.hud.text_y = 0x2F;
    app.hud.text_x = 135;
    if (def->char_class != -1 && def->side == 0) {
        u8 cls_idx = (u8)def->char_class;
        app.renderer.font().draw_clipped("Experience points", app.assets.font_2, 222, 0xE0);
        app.hud.text_y = 0x36;
        app.hud.text_x = 135;
        if (kXpTables[cls_idx][u->level] != 0UL) {
            app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "%s/%s",
                                   unit_card_fmt_xp(tmp1, (i32)u->xp),
                                   unit_card_fmt_xp(tmp2, (i32)kXpTables[cls_idx][u->level])),
                app.assets.font_2, 222, 0xE0);
        } else {
            app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "%s",
                                   kingdom_fmt_commas(tmp1, u->xp)),
                app.assets.font_2, 222, 0xE0);
        }
    }

    if (def->side != 0) {
        app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "XP value %lu", (unsigned long)BattleSim::get_monster_xp(u)),
            app.assets.font_2, 222, 0xE0);
    }

    /* Hit Points */
    app.hud.text_y = 0x40;
    app.hud.text_x = 135;
    app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "Hit Points %d/%d",
                           (int)e->cur_hp, (int)e->max_hp),
        app.assets.font_2, 222, 0xE0);

    /* Weapon */
    app.hud.text_y = 0x4A;
    app.hud.text_x = 135;
    if (kUnitDefs[def->unit_id].weapon != NULL) {
        bonus = BattleSim::get_weapon_bonus(e);
        if (bonus == 0) {
            app.renderer.font().draw_clipped(unit_card_format_weapon(tmp2, def->unit_id, bonus, is_female, card),
                app.assets.font_2, 222, 0xE0);
        } else if (bonus < 0) {
            app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "damaged %s",
                                   unit_card_format_weapon(tmp2, def->unit_id, bonus, is_female, card)),
                app.assets.font_2, 222, 0xE0);
        } else {
            app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "+%d %s", (int)bonus,
                                   unit_card_format_weapon(tmp2, def->unit_id, bonus, is_female, card)),
                app.assets.font_2, 222, 0xE0);
        }
    } else {
        bonus = 0;
    }

    /* Armor Class */
    app.hud.text_y = 0x54;
    app.hud.text_x = 135;
    if (def->side == 0) {
        bonus = BattleSim::get_armor_bonus(e);
    } else {
        bonus = 0;
    }
    app.renderer.font().draw_clipped(AssetStore::sprintf(line_buf, "Armor class %d", (int)unit_card_calc_ac(app, u)),
        app.assets.font_2, 222, 0xE0);

    /* Armor description */
    if (def->side == 0) {
        app.hud.text_y = 0x5E;
        app.hud.text_x = 135;
        app.renderer.font().draw_clipped(unit_card_format_armor(tmp2, def->unit_id, def->base_ac, bonus),
            app.assets.font_2, 222, 0xE0);
    }

    /* Mirror Image status */
    if ((u->status_flags & to_raw(UnitStatus::Mirror)) != 0) {
        app.hud.text_y = 0x68;
        app.hud.text_x = 135;
        app.renderer.font().draw_clipped("Mirror", app.assets.font_2, 222, 0xE0);
    }

    app.plat.video.present();
    if (app.engine.config_mut().suppress_msgs) {
        fade_in_palette(app, pal);
    }
}

/* Format the ready-state suffix string for entity ent_idx into dst. */
char *unit_card_format_ready_status(GameApp &app, u8 ent_idx, char *dst)
{
    DisplayEntity *e = &app.engine.battle_mut().entities[ent_idx];
    Unit *u = e->unit;
    const UnitDef *def = e->unit_def;

    if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
        return AssetStore::sprintf(dst, "  %s is ready.",
                                  app.engine.units().capitalize_temp(def->name));
    }
    return AssetStore::sprintf(dst, "  %s is not readied.",
                              app.engine.units().capitalize_temp(def->name));
}

/* Clear the primary-ready flag (bit 2) on all units belonging to reg_idx. */
void unit_card_clear_region_ready(GameApp &app, i8 reg_idx)
{
    u16 i;
    Unit *u;

    for (i = 0; i < app.engine.world_mut().unit_count; i++) {
        u = &app.engine.world_mut().units[i];
        if ((i8)u->region_idx == reg_idx) {
            u->order_flags &= (u8)~to_raw(UnitOrder::Rally);
        }
    }
}

/* Toggle the Ready flag on entity ent_idx and update the card message. */
void unit_card_toggle_ready(GameApp &app, u8 ent_idx)
{
    char status_buf[80];
    char msg_buf[120];
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &app.engine.battle_mut().entities[ent_idx];
    Unit *u = e->unit;
    const UnitDef *def = e->unit_def;

    u->order_flags ^= to_raw(UnitOrder::Ready);
    if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
        unit_card_clear_region_ready(app, (i8)u->region_idx);
        u->order_flags |= to_raw(UnitOrder::Rally);
        unit_idx = e->unit_idx;
        app.engine.orders().update_unit_order(unit_idx, 0, 0, tmp);
    } else {
        u->order_flags &= (u8)~to_raw(UnitOrder::Rally);
    }
    u->order_flags &= (u8)~to_raw(UnitOrder::Home);

    unit_card_draw(app, e, NULL);

    if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
        unit_card_msg(app, 
            AssetStore::sprintf(msg_buf,
                               "Ready characters are the first to come when attracted.%s",
                               unit_card_format_ready_status(app, ent_idx, status_buf)));
    } else {
        unit_card_msg(app, 
            AssetStore::sprintf(msg_buf, "%s is no longer ready.",
                               app.engine.units().capitalize_temp(def->name)));
    }
}

/* Return 1 if unit_idx has the Home flag set and is stationed at the current tile. */
u8 unit_card_is_home(GameApp &app, i16 unit_idx)
{
    Unit *u = &app.engine.world_mut().units[(u16)unit_idx];

    if ((u->order_flags & to_raw(UnitOrder::Home)) == 0) {
        return 0;
    }
    if (BattleSim::tile_to_map_x(u->x) != BattleSim::tile_to_map_x(app.engine.world_mut().map_seed_y)) {
        return 0;
    }
    if (u->y != app.engine.world_mut().map_seed_x) {
        return 0;
    }
    if (BattleSim::tile_to_map_x(u->home_x) != BattleSim::tile_to_map_x(app.engine.world_mut().map_seed_y)) {
        return 0;
    }
    if (u->home_y != app.engine.world_mut().map_seed_x) {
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
void unit_card_set_home(GameApp &app, u8 ent_idx)
{
    char msg_buf[200];
    const UnitDef *def;
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &app.engine.battle_mut().entities[ent_idx];
    Unit *u;
    i16 wx;

    unit_idx = e->unit_idx;
    def = e->unit_def;
    u = &app.engine.world_mut().units[(u16)unit_idx];

    wx = app.engine.construction().wrap_map_x(app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x);
    u->x = wx;
    u->y = app.engine.world_mut().map_seed_x;
    u->home_x = wx;
    u->home_y = app.engine.world_mut().map_seed_x;
    u->order_flags |= to_raw(UnitOrder::Home);
    u->order_flags &= (u8)~(to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Rally));

    app.engine.orders().update_unit_order(unit_idx, 0, 0, tmp);
    unit_card_msg(app, 
        AssetStore::sprintf(msg_buf,
                           "%s is now based at (%d, %d). This unit will remain home when attracted.",
                           app.engine.units().capitalize_temp(def->name),
                           (int)BattleSim::tile_to_map_x(app.engine.world_mut().map_seed_y),
                           (int)app.engine.world_mut().map_seed_x));
    unit_card_draw(app, e, NULL);
}

/* Clear the Home anchor on entity ent_idx. */
void unit_card_clear_home(GameApp &app, u8 ent_idx)
{
    char msg_buf[200];
    const UnitDef *def;
    u8 tmp[6];
    i16 unit_idx;
    DisplayEntity *e = &app.engine.battle_mut().entities[ent_idx];
    Unit *u;
    i16 wx;

    unit_idx = e->unit_idx;
    def = e->unit_def;
    u = &app.engine.world_mut().units[(u16)unit_idx];

    wx = app.engine.construction().wrap_map_x(app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x);
    u->x = wx;
    u->y = app.engine.world_mut().map_seed_x;
    u->home_x = wx;
    u->home_y = app.engine.world_mut().map_seed_x;
    u->order_flags &= (u8)~to_raw(UnitOrder::Home);

    app.engine.orders().update_unit_order(unit_idx, 0, 0, tmp);
    unit_card_msg(app, 
        AssetStore::sprintf(msg_buf,
                           "%s can now be called away from home.",
                           app.engine.units().capitalize_temp(def->name)));
    unit_card_draw(app, e, NULL);
}

/* Find the display entity with the next higher unit_idx, or 0xFF if none. */
u8 unit_card_next_entity(GameApp &app, u8 ent_idx)
{
    u8 best = 0xFF;
    i16 best_uid = 0x7FFF;
    i16 cur_uid = app.engine.battle_mut().entities[ent_idx].unit_idx;
    i16 i;
    i16 uid;

    for (i = 0; i < (i16)app.engine.battle_mut().entity_count; i++) {
        uid = app.engine.battle_mut().entities[i].unit_idx;
        if (uid > cur_uid && uid < best_uid) {
            best_uid = uid;
            best = (u8)i;
        }
    }
    return best;
}

/* Find the display entity with the next lower unit_idx, or 0xFF if none. */
u8 unit_card_prev_entity(GameApp &app, u8 ent_idx)
{
    u8 best = 0xFF;
    i16 best_uid = -1;
    i16 cur_uid = app.engine.battle_mut().entities[ent_idx].unit_idx;
    i16 i;
    i16 uid;

    for (i = 0; i < (i16)app.engine.battle_mut().entity_count; i++) {
        uid = app.engine.battle_mut().entities[i].unit_idx;
        if (uid < cur_uid && uid > best_uid) {
            best_uid = uid;
            best = (u8)i;
        }
    }
    return best;
}

/* Split the unit stack represented by display entity ent_idx. */
void unit_card_split_entity(GameApp &app, u8 ent_idx)
{
    app.engine.units().split(app.engine.battle_mut().entities[ent_idx].unit_idx);
}

/* Enter card view for entity ent_idx, draw card, and start class/monster theme. */
void unit_card_open(GameApp &app, i16 ent_idx)
{
    DisplayEntity *e = &app.engine.battle_mut().entities[ent_idx];
    i16 unit_idx = e->unit_idx;
    u8 uid = app.engine.world_mut().units[(u16)unit_idx].unit_type;
    const UnitDef *def = &kUnitDefs[uid];

    kingdom_enter_card_mode(app);
    app.hud.card_mode = 2;
    unit_card_draw(app, e, NULL);
    unit_card_msg(app, "");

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
    app.audio.set_midi_loop_track(midi_track);

    if (!app.audio.any_playing()) {
        app.play_music((u8)midi_track, 0);
    }
}

/* Interactive character-sheet inspection loop for display entity ent_idx. */
void unit_card_inspect_entity(GameApp &app, u8 ent_idx)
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

    if (ent_idx >= app.engine.battle_mut().entity_count) {
        return;
    }

    app.renderer.blitter().blit_rle(app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
    app.plat.video.present();
    app.hud.force_exit_card = 0;
    app.engine.orders().flush_cur_tile();
    hud_clear_card_bg(app);
    app.stop_audio();
    app.hud.saved_active_party = app.hud.active_party;
    app.hud.saved_party_mode = app.hud.party_mode;
    app.audio.set_midi_loop_track(-1);

    do {
        while (app.hud.debug_level_up) {
            e = &app.engine.battle_mut().entities[ent_idx];
            def = e->unit_def;
            u = e->unit;
            cls = (u8)def->char_class;
            if (cls == 0xFFU) {
                cls = 0;
            }
            if (kXpTables[cls][u->level] != 0UL) {
                u->xp = kXpTables[cls][u->level];
                app.engine.battle_sim().level_up_unit(u);
            }
            app.hud.debug_level_up--;
        }

        e = &app.engine.battle_mut().entities[ent_idx];
        unit_idx = e->unit_idx;
        unit_card_open(app, (i16)ent_idx);

        u = &app.engine.world_mut().units[(u16)unit_idx];
        if (u->home_y == app.engine.world_mut().map_seed_x &&
            BattleSim::tile_to_map_x(u->home_x) == BattleSim::tile_to_map_x(app.engine.world_mut().map_seed_y)) {
            advisor_speak_neighborhood(app, e->unit->region_idx);
        }

        do {
            count = 0;

            menu_ids[count] = 4;
            if (unit_card_prev_entity(app, ent_idx) != 0xFFU) {
                menu_items[count++] = "Previous";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 5;
            if (unit_card_next_entity(app, ent_idx) != 0xFFU) {
                menu_items[count++] = "Next";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 7;
            if (app.engine.battle_mut().entities[ent_idx].unit->region_idx != 0xFFU) {
                menu_items[count++] = "Leader";
            } else {
                menu_items[count++] = NULL;
            }

            menu_ids[count] = 9;
            menu_items[count++] = "Help";

            menu_ids[count] = 6;
            menu_items[count++] = "Done";

            if (app.engine.battle_mut().entities[ent_idx].unit_def->side == 0) {
                app.hud.unit_card_hotkeys = 1;
            }
            choice = menu_run(app, menu_items, count, NULL, 0);
            app.hud.unit_card_hotkeys = 0;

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
                if ((app.engine.battle_mut().entities[ent_idx].unit->order_flags & to_raw(UnitOrder::Ready)) == 0) {
                    unit_card_toggle_ready(app, ent_idx);
                }
                break;

            case 2:
            case 8:
            case 0xFD:
                if (!unit_card_is_home(app, app.engine.battle_mut().entities[ent_idx].unit_idx)) {
                    unit_card_set_home(app, ent_idx);
                }
                break;

            case 0xFE:
                if ((app.engine.battle_mut().entities[ent_idx].unit->order_flags & to_raw(UnitOrder::Ready)) != 0) {
                    unit_card_toggle_ready(app, ent_idx);
                }
                if (unit_card_is_home(app, app.engine.battle_mut().entities[ent_idx].unit_idx)) {
                    unit_card_clear_home(app, ent_idx);
                }
                break;

            case 3:
                unit_card_split_entity(app, ent_idx);
                redraw = 1;
                break;

            case 4:
                ent_idx = unit_card_prev_entity(app, ent_idx);
                redraw = 1;
                break;

            case 5:
                ent_idx = unit_card_next_entity(app, ent_idx);
                redraw = 1;
                break;

            case 7:
                if (app.engine.battle_mut().entities[ent_idx].unit->region_idx != 0xFFU) {
                    app.stop_audio();
                    app.audio.set_midi_loop_track(-1);
                    kingdom_show_leader(app, app.engine.battle_mut().entities[ent_idx].unit->region_idx);
                    if (app.hud.force_exit_card) {
                        done = 1;
                    } else {
                        e = &app.engine.battle_mut().entities[ent_idx];
                        unit_idx = e->unit_idx;
                        unit_card_open(app, (i16)ent_idx);
                        u = &app.engine.world_mut().units[(u16)unit_idx];
                        if (u->home_y == app.engine.world_mut().map_seed_x &&
                            BattleSim::tile_to_map_x(u->home_x) ==
                            BattleSim::tile_to_map_x(app.engine.world_mut().map_seed_y)) {
                            advisor_speak_neighborhood(app, e->unit->region_idx);
                        }
                    }
                }
                break;

            case 9:
                help_run_menu(app);
                redraw = 1;
                break;
            }
        } while (!done && !redraw);
    } while (!done);

    if (!app.hud.force_exit_card) {
        unit_card_close(app);
        view_redraw_all(app);
    }
}

/* Hit-test screen coordinates (x, y) against display entities and open card. */
u8 unit_card_click_entity(GameApp &app, i16 x, i16 y)
{
    i16 hit = app.cursor.hit_entity(x, y);

    if (hit == -1) {
        return 0;
    }
    unit_card_inspect_entity(app, (u8)hit);
    return 1;
}

/* Restore main game viewport, HUD, palette, and party panels after closing card. */
void unit_card_close(GameApp &app)
{
    u8 pal[768];
    void *pal_res;
    RectBuf rect;
    u8 *buf;
    i16 i;

    app.cursor.busy = 1;
    buf = (u8 *)app.assets.alloc(0xFA0FUL);
    app.hud.vga_fb = buf;

    rect.y1 = 7;
    rect.y2 = 194;
    rect.x1 = 8;
    rect.x2 = 226;
    rect.fb = buf;

    gfx_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, buf);
    app.renderer.blitter().blit_clipped(app.assets.backdrop_sprite, 0, 0, &rect, 0);
    app.renderer.blitter().blit(app.assets.hud_overlay_sprite, 0, 0, &rect, 16, 0);

    pal_res = app.assets.load(app.assets.pal_entry);
    app.renderer.palette().unpack_season_palette(pal_res, pal);

    gfx_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, app.screen_fb());
    app.plat.video.set_palette(pal);
    render3d_copy_rect(app, &rect);

    app.hud.vga_fb = app.screen_fb();
    menu_redraw_world(app);

    for (i = 0; i <= 4; i++) {
        hud_update_party_slot(app, i);
        hud_draw_party_btn(app, i, app.screen_fb());
    }

    app.hud.bottom_bar_mode = 0xFF;
    sim_refresh_bottom_bar(app);
    app.plat.video.present();
    app.assets.free(buf);
    app.stop_audio();
    app.audio.set_midi_loop_track(-1);
    app.hud.card_mode = 0;
}

/* Display a word-wrapped message inside the unit card's lower message area. */
void unit_card_msg(GameApp &app, const char *msg)
{
    RectBuf rect;
    u16 len;

    rect = app.hud.screen_rect;
    if (app.hud.card_mode == 1) {
        rect.y1 = 0x9C;
        rect.y2 = 0xBE;
    } else {
        rect.y1 = 0x75;
        rect.y2 = app.engine.config_mut().suppress_msgs ? 0x96 : 0xB2;
    }
    rect.x1 = 0x13;
    rect.x2 = 0xD7;

    app.hud.msg_active = 1;
    app.hud.vga_fb = app.screen_fb();
    app.renderer.blitter().blit(app.assets.talkwin_parts[0], 0, 0, &rect, 16, 0);

    app.hud.text_x = 0x13;
    app.hud.text_y = (u16)rect.y1;
    for (;;) {
        len = app.renderer.font().draw_line(msg, app.assets.font, 0xD7, 0xED);
        if ((size_t)len >= strlen(msg)) {
            app.plat.video.present();
            app.assets.flush_temp_strings();
            return;
        }
        msg += len;
        app.hud.text_y = (u16)(app.hud.text_y + 11U);
        app.hud.text_x = 0x13;
    }
}

} // namespace stronghold
