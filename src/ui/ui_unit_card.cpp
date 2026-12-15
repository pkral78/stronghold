/*
 * ui_unit_card.cpp: UnitCardPanel — unit info / character sheet card &
 *                   interactive inspection UI.
 */
#include <cstdio>
#include <cstring>

#include "unit_card_panel.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "rgba_sprite.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/* Return BECMI demihuman attack rank letter ('A'..'L'), or '0' if none. */
char UnitCardPanel::rank_letter(void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    const UnitDef *def = e->unit_def;
    Unit *u = e->unit;

    if (def->char_class == 4 && u->level > 11) {
        return static_cast<char>(u->level + '7');
    } else if (def->char_class == 5 && u->level > 9) {
        return static_cast<char>(u->level + '9');
    } else if (def->char_class == 6 && u->level > 7) {
        return static_cast<char>(u->level + '9');
    }
    return '0';
}

/* Return displayed level capped at demihuman maximum (Elf 12, Dwarf 10, Halfling 8). */
u8 UnitCardPanel::capped_level(void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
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
void UnitCardPanel::draw_bg()
{
    ui_.renderer().blitter().blit_clipped(ui_.assets().backdrop_sprite, 0, 0, &side_panel_rect, 0);
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[0], 0x0ADFU, ui_.screen_fb());
    ui_.plat().video.present();
}

/* Return 1 if this demihuman unit has an attack rank letter beyond max level. */
u8 UnitCardPanel::has_rank_letter(void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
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
void UnitCardPanel::draw_portrait(const void *unit_def, u8 slot, u8 *pal_out)
{
    const UnitDef *def = static_cast<const UnitDef *>(unit_def);
    u8 uid = static_cast<u8>(def - kUnitDefs);
    void *pal_res;
    DatEntry *spr;
    DatEntry *pal_ent;
    u8 *sub_pal;

    pal_res = ui_.assets().load(ui_.assets().dialog_btns[6]);
    ui_.renderer().palette().unpack_season_palette(pal_res, pal_out);

    spr = ui_.assets().unit_rt[uid].port_spr[slot];
    pal_ent = ui_.assets().unit_rt[uid].port_pal[slot];
    if (spr != nullptr && pal_ent != nullptr) {
        sub_pal = static_cast<u8 *>(ui_.assets().load(pal_ent));
        std::memcpy(pal_out + 3, sub_pal + 3, 0xED);
        std::memcpy(pal_out + 0x1E0, sub_pal + 0x1E0, 0x90);
    }

    if (!ui_.engine().config().suppress_msgs) {
        ui_.plat().video.set_palette(pal_out);
    }

    ui_.plat().video.clear_truecolor_if_overlaps(16, 10, 130, 113);

    if (spr != nullptr) {
        gfx_fill_rect(15, 9, 131, 114, 0xEC, ui_.screen_fb());
        ui_.renderer().blitter().blit(spr, 16, 10, &ui_.hud().screen_rect, 16, 0);
    } else if (ui_.plat().video.supports_truecolor()) {
        constexpr u16 kPortW = 115U;
        constexpr u16 kPortH = 104U;
        RgbaSprite loaded;
        char path[32];
        std::snprintf(path, sizeof(path), "PORTRAIT/PORT%02u.TGA", static_cast<unsigned>(uid));
        bool ok = RgbaSprite::load_tga(ui_.plat().fs, path, loaded);
        if (!ok) {
            std::snprintf(path, sizeof(path), "PORT%02u.TGA", static_cast<unsigned>(uid));
            ok = RgbaSprite::load_tga(ui_.plat().fs, path, loaded);
        }
        u32 *tc_back = ui_.plat().video.truecolor_back_fb();
        if (ok && tc_back != nullptr && loaded.width == kPortW && loaded.height == kPortH) {
            gfx_fill_rect(15, 9, 131, 114, 0xEC, ui_.screen_fb());
            gfx_fill_rect(16, 10, 130, 113, kTrueColorSentinel, ui_.screen_fb());
            for (u16 py = 0U; py < kPortH; py++) {
                u32 *dst_row = tc_back + static_cast<size_t>(10U + py) * 320U + 16U;
                const u32 *src_row = loaded.pixels.data() + static_cast<size_t>(py) * kPortW;
                for (u16 px = 0U; px < kPortW; px++) {
                    dst_row[px] = src_row[px] & 0x00FFFFFFU;
                }
            }
            ui_.plat().video.commit_truecolor_rect(16, 10, 130, 113);
            ui_.plat().video.set_truecolor_rect(16, 10, 130, 113, true);
        }
    }
    ui_.plat().video.present();
}

/* Extract the idx-th comma-separated token from csv into dst. */
char *UnitCardPanel::pick_csv_item(u8 idx, char *dst, const char *csv)
{
    u8 cur_idx = 0;
    u8 found = 0;
    char *out = dst;
    size_t len = std::strlen(csv);

    for (size_t i = 0; i < len; i++) {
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
        std::strcpy(dst, csv);
        return dst;
    }
    *out = '\0';
    return out;
}

/* Format the unit's weapon name into dst. */
char *UnitCardPanel::format_weapon(char *dst, u8 unit_id, i8 bonus,
                                   u8 weapon_idx, void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    const char *wpn = kUnitDefs[unit_id].weapon;

    if (wpn != nullptr) {
        if ((e->unit_def->flags3 & UDEF3_SHORT_SWORD_LABEL) != 0) {
            std::strcpy(dst, "short sword");
        } else {
            pick_csv_item(weapon_idx, dst, wpn);
        }
    } else {
        if (bonus == 0) {
            std::strcpy(dst, "normal weaponry");
        } else {
            std::strcpy(dst, "weaponry");
        }
    }
    return dst;
}

/* Format the unit's armor or ring-of-protection description into dst. */
char *UnitCardPanel::format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus)
{
    if (unit_id == 1) {
        if (ac_bonus == 0) {
            std::strcpy(dst, "");
        } else if (ac_bonus > 0) {
            AssetStore::sprintf(dst, "+%d ring of prot.", static_cast<int>(ac_bonus));
        }
        return dst;
    }

    base_ac = static_cast<i8>(base_ac - ac_bonus);

    if (unit_id == 3) {
        switch (static_cast<int>(base_ac)) {
        case 8:
        case 9:
        case 10:
            std::strcpy(dst, "no armor");
            break;
        case 7:
            std::strcpy(dst, "leather armor");
            break;
        case 6:
            std::strcpy(dst, "+1 leather armor");
            break;
        default:
            std::strcpy(dst, "+2 leather armor");
            break;
        }
        return dst;
    }

    switch (static_cast<int>(base_ac)) {
    case 8:  std::strcpy(dst, "shield"); break;
    case 7:  std::strcpy(dst, "leather armor"); break;
    case 6:  std::strcpy(dst, "scale armor"); break;
    case 5:  std::strcpy(dst, "chain mail"); break;
    case 4:  std::strcpy(dst, "banded armor"); break;
    case 3:  std::strcpy(dst, "plate mail"); break;
    case 2:  std::strcpy(dst, "plate and shield"); break;
    case 1:  std::strcpy(dst, "plate and shield +1"); break;
    case 0:  std::strcpy(dst, "suit armor"); break;
    default: std::strcpy(dst, "no armor"); break;
    }
    return dst;
}

/* Compute a unit's effective Armor Class (base AC - armor bonus - Dex mod). */
i8 UnitCardPanel::calc_ac(void *unit)
{
    return ui_.engine().units().calc_ac(static_cast<const Unit *>(unit));
}

/* Format an XP value with commas, abbreviating >= 1,000,000 as "...K". */
char *UnitCardPanel::fmt_xp(char *dst, i32 val)
{
    if (val >= 1000000) {
        KingdomScreen::fmt_commas(dst, static_cast<u32>(val / 1000));
        size_t len = std::strlen(dst);
        dst[len] = 'K';
        dst[len + 1] = '\0';
        return dst;
    }
    return KingdomScreen::fmt_commas(dst, static_cast<u32>(val));
}

/* Render the complete unit/monster character sheet card into screen_fb. */
void UnitCardPanel::draw(void *card, u8 *pal)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(card);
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

    ui_.hud().vga_fb = ui_.screen_fb();
    if (pal == nullptr) {
        pal = local_pal;
    }
    if (!ui_.engine().config().suppress_msgs) {
        draw_bg();
    }

    u = e->unit;
    def = e->unit_def;

    if (ui_.engine().config().debug_flag) {
        std::printf("Exp %ld \r", static_cast<long>(static_cast<i32>(u->xp)));
    }

    is_female = 0;
    if ((u->trait_flags & to_raw(UnitTrait::Female)) != 0) {
        port_slot = 1;
        is_female = 1;
    } else {
        port_slot = 0;
    }
    if (u->level >= 4) {
        port_slot = static_cast<u8>(port_slot + 4U);
    }

    draw_portrait(def, port_slot, pal);

    /* Unit name / title */
    ui_.hud().text_y = 10;
    ui_.hud().text_x = 135;
    ui_.renderer().font().draw_clipped(BattleSim::format_unit_title(e, line_buf), ui_.assets().font_2, 222, 0xE0);

    /* Ready / Home / Unassigned checkboxes (player units or debug mode) */
    if (!ui_.engine().config().suppress_msgs && (def->side == 0 || ui_.engine().config().debug_flag)) {
        ui_.hud().text_y = 0xB5;
        ui_.hud().text_x = 0x13;
        if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
            ui_.renderer().blitter().blit(ui_.assets().dialog_btns[3], 0x10, 0xB3, &ui_.hud().screen_rect, 16, 0);
            ui_.hud().text_x = 0x47;
            ui_.renderer().font().draw_clipped("\x7f", ui_.assets().font_3, 222, 0xE0);
            ui_.hud().text_x = 0x13;
        } else {
            ui_.renderer().blitter().blit(ui_.assets().dialog_btns[2], 0x10, 0xB3, &ui_.hud().screen_rect, 16, 0);
        }
        ui_.renderer().font().draw_clipped("Ready", ui_.assets().font_3, 222, 0xE0);

        ui_.hud().text_y = 0xB5;
        ui_.hud().text_x = 0x57;
        if (is_home(e->unit_idx)) {
            ui_.renderer().blitter().blit(ui_.assets().dialog_btns[3], 0x54, 0xB3, &ui_.hud().screen_rect, 16, 0);
            ui_.hud().text_x = 0x8B;
            ui_.renderer().font().draw_clipped("\x7f", ui_.assets().font_3, 222, 0xE0);
            ui_.hud().text_x = 0x57;
        } else {
            ui_.renderer().blitter().blit(ui_.assets().dialog_btns[2], 0x54, 0xB3, &ui_.hud().screen_rect, 16, 0);
        }
        ui_.renderer().font().draw_clipped("Home", ui_.assets().font_4, 222, 0xE0);

        ui_.hud().text_y = 0xB5;
        ui_.hud().text_x = 0x9B;
        if (!is_home(e->unit_idx) && (u->order_flags & to_raw(UnitOrder::Ready)) == 0) {
            ui_.renderer().blitter().blit(ui_.assets().dialog_btns[3], 0x98, 0xB3, &ui_.hud().screen_rect, 16, 0);
            ui_.hud().text_x = 0xCF;
            ui_.renderer().font().draw_clipped("\x7f", ui_.assets().font_3, 222, 0xE0);
            ui_.hud().text_x = 0x9B;
        } else {
            ui_.renderer().blitter().blit(ui_.assets().dialog_btns[2], 0x98, 0xB3, &ui_.hud().screen_rect, 16, 0);
        }
        ui_.renderer().font().draw_clipped("Unassigned", ui_.assets().font_4, 222, 0xE0);
    }

    /* Unit count */
    ui_.hud().text_y = 0x11;
    ui_.hud().text_x = 135;
    ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "Unit of %d", static_cast<int>(u->count)),
        ui_.assets().font_2, 222, 0xE0);

    /* Loyalty */
    ui_.hud().text_y = 0x1B;
    ui_.hud().text_x = 135;
    reg_idx = u->region_idx;
    if (reg_idx != 0xFFU) {
        lord_name = ui_.engine().world_mut().regions[reg_idx]->name;
        if (FontRenderer::measure_str(lord_name, static_cast<u8 *>(ui_.assets().font_2)) < 48) {
            ui_.renderer().font().draw_clipped(BuildMenu::fit_text(line_buf,
                               AssetStore::sprintf(tmp1, "Loyal to %s", lord_name),
                               ui_.assets().font_2, 86, 3),
                ui_.assets().font_2, 222, 0xE0);
        } else {
            ui_.renderer().font().draw_clipped(BuildMenu::fit_text(line_buf,
                               AssetStore::sprintf(tmp1, "L. to %s", lord_name),
                               ui_.assets().font_2, 86, 3),
                ui_.assets().font_2, 222, 0xE0);
        }
    }

    /* Level + Alignment */
    ui_.hud().text_y = 0x25;
    ui_.hud().text_x = 135;
    if (def->char_class != -1) {
        if (has_rank_letter(card)) {
            ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "%d%s lv rn %c, ",
                                   static_cast<int>(capped_level(card)),
                                   KingdomScreen::ordinal_suffix(capped_level(card)),
                                   static_cast<int>(rank_letter(card))),
                ui_.assets().font_2, 222, 0xE0);
        } else {
            ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "%d%s level, ",
                                   static_cast<int>(capped_level(card)),
                                   KingdomScreen::ordinal_suffix(capped_level(card))),
                ui_.assets().font_2, 222, 0xE0);
        }
    }

    if (def->char_class != -1 && u->region_idx != 0xFFU) {
        ui_.renderer().font().draw_clipped(kAlignNames[ui_.engine().world().regions[u->region_idx]->alignment],
            ui_.assets().font_2, 222, 0xE0);
    } else {
        ui_.renderer().font().draw_clipped(kAlignNames[def->alignment], ui_.assets().font_2, 222, 0xE0);
    }

    /* Experience points (player) or XP value (monster) */
    ui_.hud().text_y = 0x2F;
    ui_.hud().text_x = 135;
    if (def->char_class != -1 && def->side == 0) {
        u8 cls_idx = static_cast<u8>(def->char_class);
        ui_.renderer().font().draw_clipped("Experience points", ui_.assets().font_2, 222, 0xE0);
        ui_.hud().text_y = 0x36;
        ui_.hud().text_x = 135;
        if (kXpTables[cls_idx][u->level] != 0UL) {
            ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "%s/%s",
                                   fmt_xp(tmp1, static_cast<i32>(u->xp)),
                                   fmt_xp(tmp2, static_cast<i32>(kXpTables[cls_idx][u->level]))),
                ui_.assets().font_2, 222, 0xE0);
        } else {
            ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "%s",
                                   KingdomScreen::fmt_commas(tmp1, u->xp)),
                ui_.assets().font_2, 222, 0xE0);
        }
    }

    if (def->side != 0) {
        ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "XP value %lu",
                                           static_cast<unsigned long>(BattleSim::get_monster_xp(u))),
            ui_.assets().font_2, 222, 0xE0);
    }

    /* Hit Points */
    ui_.hud().text_y = 0x40;
    ui_.hud().text_x = 135;
    ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "Hit Points %d/%d",
                           static_cast<int>(e->cur_hp), static_cast<int>(e->max_hp)),
        ui_.assets().font_2, 222, 0xE0);

    /* Weapon */
    ui_.hud().text_y = 0x4A;
    ui_.hud().text_x = 135;
    if (kUnitDefs[def->unit_id].weapon != nullptr) {
        bonus = BattleSim::get_weapon_bonus(e);
        if (bonus == 0) {
            ui_.renderer().font().draw_clipped(format_weapon(tmp2, def->unit_id, bonus, is_female, card),
                ui_.assets().font_2, 222, 0xE0);
        } else if (bonus < 0) {
            ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "damaged %s",
                                   format_weapon(tmp2, def->unit_id, bonus, is_female, card)),
                ui_.assets().font_2, 222, 0xE0);
        } else {
            ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "+%d %s", static_cast<int>(bonus),
                                   format_weapon(tmp2, def->unit_id, bonus, is_female, card)),
                ui_.assets().font_2, 222, 0xE0);
        }
    } else {
        bonus = 0;
    }

    /* Armor Class */
    ui_.hud().text_y = 0x54;
    ui_.hud().text_x = 135;
    if (def->side == 0) {
        bonus = BattleSim::get_armor_bonus(e);
    } else {
        bonus = 0;
    }
    ui_.renderer().font().draw_clipped(AssetStore::sprintf(line_buf, "Armor class %d", static_cast<int>(calc_ac(u))),
        ui_.assets().font_2, 222, 0xE0);

    /* Armor description */
    if (def->side == 0) {
        ui_.hud().text_y = 0x5E;
        ui_.hud().text_x = 135;
        ui_.renderer().font().draw_clipped(format_armor(tmp2, def->unit_id, def->base_ac, bonus),
            ui_.assets().font_2, 222, 0xE0);
    }

    /* Mirror Image status */
    if ((u->status_flags & to_raw(UnitStatus::Mirror)) != 0) {
        ui_.hud().text_y = 0x68;
        ui_.hud().text_x = 135;
        ui_.renderer().font().draw_clipped("Mirror", ui_.assets().font_2, 222, 0xE0);
    }

    ui_.plat().video.present();
    if (ui_.engine().config().suppress_msgs) {
        ui_.cutscenes().fade_in_palette(pal);
    }
}

/* Format the ready-state suffix string for entity ent_idx into dst. */
char *UnitCardPanel::format_ready_status(u8 ent_idx, char *dst)
{
    DisplayEntity *e = &ui_.engine().battle_mut().entities[ent_idx];
    Unit *u = e->unit;
    const UnitDef *def = e->unit_def;

    if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
        return AssetStore::sprintf(dst, "  %s is ready.",
                                   ui_.engine().units().capitalize_temp(def->name));
    }
    return AssetStore::sprintf(dst, "  %s is not readied.",
                               ui_.engine().units().capitalize_temp(def->name));
}

/* Clear the primary-ready flag (bit 2) on all units belonging to reg_idx. */
void UnitCardPanel::clear_region_ready(i8 reg_idx)
{
    WorldState &world = ui_.engine().world_mut();
    for (u16 i = 0; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (static_cast<i8>(u->region_idx) == reg_idx) {
            u->order_flags &= static_cast<u8>(~to_raw(UnitOrder::Rally));
        }
    }
}

/* Toggle the Ready flag on entity ent_idx and update the card message. */
void UnitCardPanel::toggle_ready(u8 ent_idx)
{
    char status_buf[80];
    char msg_buf[120];
    u8 tmp[6];
    DisplayEntity *e = &ui_.engine().battle_mut().entities[ent_idx];
    Unit *u = e->unit;
    const UnitDef *def = e->unit_def;

    u->order_flags ^= to_raw(UnitOrder::Ready);
    if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
        clear_region_ready(static_cast<i8>(u->region_idx));
        u->order_flags |= to_raw(UnitOrder::Rally);
        ui_.engine().orders().update_unit_order(e->unit_idx, 0, 0, tmp);
    } else {
        u->order_flags &= static_cast<u8>(~to_raw(UnitOrder::Rally));
    }
    u->order_flags &= static_cast<u8>(~to_raw(UnitOrder::Home));

    draw(e, nullptr);

    if ((u->order_flags & to_raw(UnitOrder::Ready)) != 0) {
        msg(AssetStore::sprintf(msg_buf,
                                "Ready characters are the first to come when attracted.%s",
                                format_ready_status(ent_idx, status_buf)));
    } else {
        msg(AssetStore::sprintf(msg_buf, "%s is no longer ready.",
                                ui_.engine().units().capitalize_temp(def->name)));
    }
}

/* Return 1 if unit_idx has the Home flag set and is stationed at the current tile. */
u8 UnitCardPanel::is_home(i16 unit_idx)
{
    const WorldState &world = ui_.engine().world();
    const Unit *u = &world.units[static_cast<u16>(unit_idx)];

    if ((u->order_flags & to_raw(UnitOrder::Home)) == 0) {
        return 0;
    }
    if (BattleSim::tile_to_map_x(u->x) != BattleSim::tile_to_map_x(world.map_seed_y)) {
        return 0;
    }
    if (u->y != world.map_seed_x) {
        return 0;
    }
    if (BattleSim::tile_to_map_x(u->home_x) != BattleSim::tile_to_map_x(world.map_seed_y)) {
        return 0;
    }
    if (u->home_y != world.map_seed_x) {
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
void UnitCardPanel::set_home(u8 ent_idx)
{
    char msg_buf[200];
    u8 tmp[6];
    WorldState &world = ui_.engine().world_mut();
    DisplayEntity *e = &ui_.engine().battle_mut().entities[ent_idx];
    i16 unit_idx = e->unit_idx;
    const UnitDef *def = e->unit_def;
    Unit *u = &world.units[static_cast<u16>(unit_idx)];

    i16 wx = ui_.engine().construction().wrap_map_x(world.map_seed_y, world.map_seed_x);
    u->x = wx;
    u->y = world.map_seed_x;
    u->home_x = wx;
    u->home_y = world.map_seed_x;
    u->order_flags |= to_raw(UnitOrder::Home);
    u->order_flags &= static_cast<u8>(~(to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Rally)));

    ui_.engine().orders().update_unit_order(unit_idx, 0, 0, tmp);
    msg(AssetStore::sprintf(msg_buf,
                            "%s is now based at (%d, %d). This unit will remain home when attracted.",
                            ui_.engine().units().capitalize_temp(def->name),
                            static_cast<int>(BattleSim::tile_to_map_x(world.map_seed_y)),
                            static_cast<int>(world.map_seed_x)));
    draw(e, nullptr);
}

/* Clear the Home anchor on entity ent_idx. */
void UnitCardPanel::clear_home(u8 ent_idx)
{
    char msg_buf[200];
    u8 tmp[6];
    WorldState &world = ui_.engine().world_mut();
    DisplayEntity *e = &ui_.engine().battle_mut().entities[ent_idx];
    i16 unit_idx = e->unit_idx;
    const UnitDef *def = e->unit_def;
    Unit *u = &world.units[static_cast<u16>(unit_idx)];

    i16 wx = ui_.engine().construction().wrap_map_x(world.map_seed_y, world.map_seed_x);
    u->x = wx;
    u->y = world.map_seed_x;
    u->home_x = wx;
    u->home_y = world.map_seed_x;
    u->order_flags &= static_cast<u8>(~to_raw(UnitOrder::Home));

    ui_.engine().orders().update_unit_order(unit_idx, 0, 0, tmp);
    msg(AssetStore::sprintf(msg_buf,
                            "%s can now be called away from home.",
                            ui_.engine().units().capitalize_temp(def->name)));
    draw(e, nullptr);
}

/* Find the display entity with the next higher unit_idx, or 0xFF if none. */
u8 UnitCardPanel::next_entity(u8 ent_idx)
{
    const BattleScene &battle = ui_.engine().battle();
    u8 best = 0xFF;
    i16 best_uid = 0x7FFF;
    i16 cur_uid = battle.entities[ent_idx].unit_idx;

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        i16 uid = battle.entities[i].unit_idx;
        if (uid > cur_uid && uid < best_uid) {
            best_uid = uid;
            best = static_cast<u8>(i);
        }
    }
    return best;
}

/* Find the display entity with the next lower unit_idx, or 0xFF if none. */
u8 UnitCardPanel::prev_entity(u8 ent_idx)
{
    const BattleScene &battle = ui_.engine().battle();
    u8 best = 0xFF;
    i16 best_uid = -1;
    i16 cur_uid = battle.entities[ent_idx].unit_idx;

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        i16 uid = battle.entities[i].unit_idx;
        if (uid < cur_uid && uid > best_uid) {
            best_uid = uid;
            best = static_cast<u8>(i);
        }
    }
    return best;
}

/* Split the unit stack represented by display entity ent_idx. */
void UnitCardPanel::split_entity(u8 ent_idx)
{
    ui_.engine().units().split(ui_.engine().battle().entities[ent_idx].unit_idx);
}

/* Enter card view for entity ent_idx, draw card, and start class/monster theme. */
void UnitCardPanel::open(i16 ent_idx)
{
    DisplayEntity *e = &ui_.engine().battle_mut().entities[ent_idx];
    i16 unit_idx = e->unit_idx;
    u8 uid = ui_.engine().world().units[static_cast<u16>(unit_idx)].unit_type;
    const UnitDef *def = &kUnitDefs[uid];

    ui_.kingdom().enter_card_mode();
    card_mode = 2;
    draw(e, nullptr);
    msg("");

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
    ui_.audio().set_midi_loop_track(midi_track);

    if (!ui_.audio().any_playing()) {
        ui_.play_music(static_cast<u8>(midi_track), 0);
    }
}

/* Interactive character-sheet inspection loop for display entity ent_idx. */
void UnitCardPanel::inspect_entity(u8 ent_idx)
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

    if (ent_idx >= ui_.engine().battle().entity_count) {
        return;
    }

    ui_.renderer().blitter().blit_rle(ui_.assets().msg_box_sprite, 0xC31DU, ui_.screen_fb());
    ui_.plat().video.present();
    force_exit_card = 0;
    ui_.engine().orders().flush_cur_tile();
    ui_.hud_input().clear_card_bg();
    ui_.stop_audio();
    ui_.hud_input().saved_active_party = ui_.hud_input().active_party;
    ui_.hud_input().saved_party_mode = ui_.hud_input().party_mode;
    ui_.audio().set_midi_loop_track(-1);

    do {
        while (debug_level_up) {
            e = &ui_.engine().battle_mut().entities[ent_idx];
            def = e->unit_def;
            u = e->unit;
            cls = static_cast<u8>(def->char_class);
            if (cls == 0xFFU) {
                cls = 0;
            }
            if (kXpTables[cls][u->level] != 0UL) {
                u->xp = kXpTables[cls][u->level];
                ui_.engine().battle_sim().level_up_unit(u);
            }
            debug_level_up--;
        }

        e = &ui_.engine().battle_mut().entities[ent_idx];
        unit_idx = e->unit_idx;
        open(static_cast<i16>(ent_idx));

        u = &ui_.engine().world_mut().units[static_cast<u16>(unit_idx)];
        if (u->home_y == ui_.engine().world().map_seed_x &&
            BattleSim::tile_to_map_x(u->home_x) == BattleSim::tile_to_map_x(ui_.engine().world().map_seed_y)) {
            ui_.advisor().speak_neighborhood(e->unit->region_idx);
        }

        do {
            count = 0;

            menu_ids[count] = 4;
            if (prev_entity(ent_idx) != 0xFFU) {
                menu_items[count++] = "Previous";
            } else {
                menu_items[count++] = nullptr;
            }

            menu_ids[count] = 5;
            if (next_entity(ent_idx) != 0xFFU) {
                menu_items[count++] = "Next";
            } else {
                menu_items[count++] = nullptr;
            }

            menu_ids[count] = 7;
            if (ui_.engine().battle().entities[ent_idx].unit->region_idx != 0xFFU) {
                menu_items[count++] = "Leader";
            } else {
                menu_items[count++] = nullptr;
            }

            menu_ids[count] = 9;
            menu_items[count++] = "Help";

            menu_ids[count] = 6;
            menu_items[count++] = "Done";

            if (ui_.engine().battle().entities[ent_idx].unit_def->side == 0) {
                unit_card_hotkeys = 1;
            }
            choice = ui_.menu().run(menu_items, count, nullptr, 0);
            unit_card_hotkeys = 0;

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
                if ((ui_.engine().battle().entities[ent_idx].unit->order_flags & to_raw(UnitOrder::Ready)) == 0) {
                    toggle_ready(ent_idx);
                }
                break;

            case 2:
            case 8:
            case 0xFD:
                if (!is_home(ui_.engine().battle().entities[ent_idx].unit_idx)) {
                    set_home(ent_idx);
                }
                break;

            case 0xFE:
                if ((ui_.engine().battle().entities[ent_idx].unit->order_flags & to_raw(UnitOrder::Ready)) != 0) {
                    toggle_ready(ent_idx);
                }
                if (is_home(ui_.engine().battle().entities[ent_idx].unit_idx)) {
                    clear_home(ent_idx);
                }
                break;

            case 3:
                split_entity(ent_idx);
                redraw = 1;
                break;

            case 4:
                ent_idx = prev_entity(ent_idx);
                redraw = 1;
                break;

            case 5:
                ent_idx = next_entity(ent_idx);
                redraw = 1;
                break;

            case 7:
                if (ui_.engine().battle().entities[ent_idx].unit->region_idx != 0xFFU) {
                    ui_.stop_audio();
                    ui_.audio().set_midi_loop_track(-1);
                    ui_.kingdom().show_leader(ui_.engine().battle().entities[ent_idx].unit->region_idx);
                    if (force_exit_card) {
                        done = 1;
                    } else {
                        e = &ui_.engine().battle_mut().entities[ent_idx];
                        unit_idx = e->unit_idx;
                        open(static_cast<i16>(ent_idx));
                        u = &ui_.engine().world_mut().units[static_cast<u16>(unit_idx)];
                        if (u->home_y == ui_.engine().world().map_seed_x &&
                            BattleSim::tile_to_map_x(u->home_x) ==
                            BattleSim::tile_to_map_x(ui_.engine().world().map_seed_y)) {
                            ui_.advisor().speak_neighborhood(e->unit->region_idx);
                        }
                    }
                }
                break;

            case 9:
                ui_.advisor().run_menu();
                redraw = 1;
                break;
            }
        } while (!done && !redraw);
    } while (!done);

    if (!force_exit_card) {
        close();
        ui_.view_input().redraw_all();
    }
}

/* Hit-test screen coordinates (x, y) against display entities and open card. */
u8 UnitCardPanel::click_entity(i16 x, i16 y)
{
    i16 hit = ui_.cursor().hit_entity(x, y);

    if (hit == -1) {
        return 0;
    }
    inspect_entity(static_cast<u8>(hit));
    return 1;
}

/* Restore main game viewport, HUD, palette, and party panels after closing card. */
void UnitCardPanel::close()
{
    u8 pal[768];
    void *pal_res;
    RectBuf rect;

    ui_.plat().video.set_truecolor_rect(0, 0, 0, 0, false);
    ui_.cursor().busy = 1;
    auto buf = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
    ui_.hud().vga_fb = buf.get();

    rect.y1 = 7;
    rect.y2 = 194;
    rect.x1 = 8;
    rect.x2 = 226;
    rect.fb = buf.get();

    gfx_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, buf.get());
    ui_.renderer().blitter().blit_clipped(ui_.assets().backdrop_sprite, 0, 0, &rect, 0);
    ui_.renderer().blitter().blit(ui_.assets().hud_overlay_sprite, 0, 0, &rect, 16, 0);

    pal_res = ui_.assets().load(ui_.assets().pal_entry);
    ui_.renderer().palette().unpack_season_palette(pal_res, pal);

    gfx_fill_rect(rect.x1, rect.y1, rect.x2, rect.y2, 0, ui_.screen_fb());
    ui_.plat().video.set_palette(pal);
    ui_.renderer().terrain3d().copy_rect(&rect);

    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.menu().redraw_world();

    for (i16 i = 0; i <= 4; i++) {
        ui_.hud_input().update_party_slot(i);
        ui_.hud_input().draw_party_btn(i, ui_.screen_fb());
    }

    ui_.hud().bottom_bar_mode = 0xFF;
    ui_.view_input().refresh_bottom_bar();
    ui_.plat().video.present();
    buf.reset();
    ui_.stop_audio();
    ui_.audio().set_midi_loop_track(-1);
    card_mode = 0;
}

/* Display a word-wrapped message inside the unit card's lower message area. */
void UnitCardPanel::msg(const char *msg_text)
{
    RectBuf rect = ui_.hud().screen_rect;
    if (card_mode == 1) {
        rect.y1 = 0x9C;
        rect.y2 = 0xBE;
    } else {
        rect.y1 = 0x75;
        rect.y2 = ui_.engine().config().suppress_msgs ? 0x96 : 0xB2;
    }
    rect.x1 = 0x13;
    rect.x2 = 0xD7;

    ui_.hud().msg_active = 1;
    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.renderer().blitter().blit(ui_.assets().talkwin_parts[0], 0, 0, &rect, 16, 0);

    ui_.hud().text_x = 0x13;
    ui_.hud().text_y = static_cast<u16>(rect.y1);
    for (;;) {
        u16 len = ui_.renderer().font().draw_line(msg_text, ui_.assets().font, 0xD7, 0xED);
        if (static_cast<size_t>(len) >= std::strlen(msg_text)) {
            ui_.plat().video.present();
            ui_.assets().flush_temp_strings();
            return;
        }
        msg_text += len;
        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 11U);
        ui_.hud().text_x = 0x13;
    }
}

} // namespace stronghold
