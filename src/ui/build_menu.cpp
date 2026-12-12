/*
 * build_menu.c: Building placement menus, region gold/funds, terrain queries & text fit.
 */

#include <string.h>
#include "strong.hpp"
#include "plat_input.hpp"

namespace stronghold {

#define MAP_W        148
#define COMMON_FUND  (app.engine.world_mut().common_fund)

static constexpr const char *s_people_word[2] = { "person", "people" };

u8 build_menu_elev_blocked(GameApp &app, i16 x, i16 y)
{
    const WorldMap &map = app.engine.world().map;
    i8 e00 = map.elev(x,                       y);
    i8 e10 = map.elev(static_cast<i16>(x + 1), y);
    i8 e01 = map.elev(x,                       static_cast<i16>(y + 1));
    i8 e11 = map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1));
    i8 e02 = map.elev(x,                       static_cast<i16>(y + 2));
    i8 e12 = map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 2));

    if ((((e00 == 0 && e10 == 0) || (e02 == 0 && e12 == 0)) &&
         (e01 == 0 || e11 == 0)) ||
        (e01 == 0 && e11 == 0 &&
         (e00 == 0 || e10 == 0 || e02 == 0 || e12 == 0))) {
        return 0;
    }
    return 1;
}

i16 build_menu_next_party_on_tile(GameApp &app, i16 min_reg, i16 xm, i16 y, u16 *out_unit)
{
    u8 best = 0xFF;
    u16 i;

    for (i = 0; i < app.engine.world_mut().unit_count; i++) {
        Unit *u = &app.engine.world_mut().units[i];
        if (BattleSim::tile_to_map_x(u->x) == xm &&
            u->y == y &&
            kUnitDefs[u->unit_type].side == 0 &&
            (int)u->region_idx > (int)min_reg &&
            u->region_idx < best) {
            best = u->region_idx;
            *out_unit = i;
        }
    }
    return (best == 0xFF) ? -1 : (i16)best;
}

u8 build_menu_find_builder_party(GameApp &app, i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg)
{
    i16 xm = BattleSim::tile_to_map_x(x);
    u16 pref_last = 0xFFFFU;
    u16 any_unit = 0xFFFFU;
    u16 seen_reg = 0xFFFFU;
    u16 i;

    *multi = 0;
    *out_unit = 0xFFFFU;

    for (i = 0; i < app.engine.world_mut().unit_count; i++) {
        Unit *u = &app.engine.world_mut().units[i];
        if (BattleSim::tile_to_map_x(u->x) == xm &&
            u->y == y) {
            u8 uid = u->unit_type;
            if (kUnitDefs[uid].side != 0) {
                return 0;
            }
            if (kUnitDefs[uid].char_class != -1 && (i8)u->region_idx != -1) {
                if (u->region_idx == (u8)pref_reg) {
                    *out_unit = i;
                } else if (u->region_idx == app.engine.world_mut().last_build_reg) {
                    pref_last = i;
                }
                if (seen_reg != 0xFFFFU && (u16)u->region_idx != seen_reg) {
                    *multi = 1;
                }
                seen_reg = (u16)u->region_idx;
                any_unit = i;
            }
        }
    }

    if (*out_unit == 0xFFFFU) {
        if (pref_last != 0xFFFFU) {
            *out_unit = pref_last;
        } else if (any_unit != 0xFFFFU) {
            *out_unit = any_unit;
        } else {
            return 0;
        }
    }

    {
        Unit *u = &app.engine.world_mut().units[*out_unit];
        app.engine.world_mut().last_build_reg = u->region_idx;
        return (u8)(1U << ((u8)kUnitDefs[u->unit_type].char_class & 0x1F));
    }
}

u8 build_menu_choose_party(GameApp &app, i16 x, i16 y, u16 *unit_ptr)
{
    i16 xm = BattleSim::tile_to_map_x(x);
    u16 unit_ids[10];
    char *names[10];
    u16 u_cur = *unit_ptr;
    i16 reg = -1;
    i16 count;

    for (count = 0; count < 10; count++) {
        reg = build_menu_next_party_on_tile(app, reg, xm, y, &u_cur);
        if (reg == -1) {
            break;
        }
        unit_ids[count] = u_cur;
        names[count] = app.engine.world_mut().regions[reg]->name;
    }

    if (count < 2) {
        Unit *u;
        *unit_ptr = u_cur;
        u = &app.engine.world_mut().units[*unit_ptr];
        return (u8)(1U << ((u8)kUnitDefs[u->unit_type].char_class & 0x1F));
    }

    {
        u8 cur_reg = app.engine.world_mut().units[*unit_ptr].region_idx;
        char *prompt = app.assets.fmt_temp(
            "Choose party to build for.  Now building for %s the %s.",
            app.engine.world_mut().regions[cur_reg]->name,
            app.engine.economy().region_class_name(cur_reg));
        u8 sel = menu_run_paged_0(app, names, count, prompt);
        if (sel == 0) {
            return 0xFF;
        }
        *unit_ptr = unit_ids[sel - 1];
        {
            Unit *u = &app.engine.world_mut().units[*unit_ptr];
            app.engine.world_mut().last_build_reg = u->region_idx;
            return (u8)(1U << ((u8)kUnitDefs[u->unit_type].char_class & 0x1F));
        }
    }
}

u8 build_menu_tile_is_water_or_bridge(GameApp &app, i16 x, i16 y)
{
    if (app.engine.world().map.water_mask(x, static_cast<i16>(y + 1)) != 0U) {
        return 1;
    }
    {
        u16 obj = app.engine.kingdom().tile_obj(x, y);
        u8 bid = app.engine.world_mut().tile_defs[obj].bldg_id;
        return (kBldgDefs[bid].flags & (to_raw(BldgFlag::BridgeEW) | to_raw(BldgFlag::BridgeNS))) != 0 ? 1 : 0;
    }
}

u8 build_menu_tile_is_deep_water(GameApp &app, i16 x, i16 y)
{
    return (app.engine.world().map.water_mask(x, static_cast<i16>(y + 1)) == 3U) ? 1 : 0;
}

u8 build_menu_tile_has_any_water(GameApp &app, i16 x, i16 y)
{
    return (app.engine.world().map.water_mask(x, static_cast<i16>(y + 1)) != 0U) ? 1 : 0;
}

u8 build_menu_check_bridge_placement(GameApp &app, u8 bldg_id, i16 x, i16 y)
{
    u16 bflags = kBldgDefs[bldg_id].flags;

    if ((bflags & to_raw(BldgFlag::BridgeNS)) != 0) {
        if (!build_menu_tile_is_water_or_bridge(app, x, (i16)(y + 1)) &&
            !build_menu_tile_is_water_or_bridge(app, x, y) &&
            !build_menu_tile_is_water_or_bridge(app, x, (i16)(y - 1))) {
            return 0;
        }
        if (build_menu_tile_is_deep_water(app, x, (i16)(y + 1)) &&
            build_menu_tile_is_deep_water(app, x, y) &&
            build_menu_tile_is_deep_water(app, x, (i16)(y - 1))) {
            return 0;
        }
        if (!build_menu_tile_has_any_water(app, x, (i16)(y + 1)) &&
            !build_menu_tile_has_any_water(app, x, y) &&
            !build_menu_tile_has_any_water(app, x, (i16)(y - 1))) {
            return 0;
        }
    }

    if ((bflags & to_raw(BldgFlag::BridgeEW)) != 0) {
        if (!build_menu_tile_is_water_or_bridge(app, x, y) &&
            !build_menu_tile_is_water_or_bridge(app, (i16)(x - 1), y) &&
            !build_menu_tile_is_water_or_bridge(app, (i16)(x + 1), y)) {
            return 0;
        }
        if (build_menu_tile_is_deep_water(app, x, y) &&
            build_menu_tile_is_deep_water(app, (i16)(x - 1), y) &&
            build_menu_tile_is_deep_water(app, (i16)(x + 1), y)) {
            return 0;
        }
        if (!build_menu_tile_has_any_water(app, x, y) &&
            !build_menu_tile_has_any_water(app, (i16)(x - 1), y) &&
            !build_menu_tile_has_any_water(app, (i16)(x + 1), y)) {
            return 0;
        }
    }
    return 1;
}

u32 build_menu_get_region_fund(GameApp &app, u8 reg_idx)
{
    u16 share = app.engine.world_mut().regions[reg_idx]->fund_share;

    if (share > 10) {
        share = 10;
    }
    return ((u32)COMMON_FUND * (u32)share) / 10U;
}

i16 build_menu_get_fund_pct(GameApp &app, u8 reg_idx)
{
    u16 share = app.engine.world_mut().regions[reg_idx]->fund_share;

    return (share <= 10) ? (i16)(share * 10U) : 100;
}

i32 build_menu_get_avail_gold(GameApp &app, u8 reg_idx)
{
    return app.engine.world_mut().regions[reg_idx]->gold + (i32)build_menu_get_region_fund(app, reg_idx);
}

void build_menu_spend_gold(GameApp &app, u8 reg_idx, u32 amount)
{
    Region *reg = app.engine.world_mut().region(reg_idx);
    u32 own = (u32)reg->gold;

    if (own >= amount) {
        reg->gold = (i32)(own - amount);
    } else {
        u32 rem = amount - own;
        u32 allow = build_menu_get_region_fund(app, reg_idx);
        reg->gold = 0;
        if (rem < allow) {
            COMMON_FUND = (i32)((u32)COMMON_FUND - rem);
        } else {
            COMMON_FUND = (i32)((u32)COMMON_FUND - allow);
        }
    }
}

u8 build_menu_next_outpost_rank(GameApp &app)
{
    u8 preg = app.engine.kingdom().find_player_region();
    u8 rank;

    if (preg == 0xFF) {
        return 0;
    }
    rank = app.engine.world_mut().regions[preg]->castle_rank;
    if (rank < 4) {
        return 4;
    }
    if (rank < 9) {
        return (u8)(rank + 1);
    }
    return 0;
}

u8 build_menu_arena_exists(GameApp &app, u8 bldg_id)
{
    u16 i;

    if (kBldgDefs[bldg_id].group_id != 0x17) {
        return 0;
    }

    for (i = 0xF8U; i < app.engine.world_mut().tile_def_count; i++) {
        TileDef *td = &app.engine.world_mut().tile_defs[i];
        u8 reg_idx = td->region_idx;
        if (kBldgDefs[td->bldg_id].group_id == 0x17 &&
            reg_idx != 0xFF &&
            app.engine.world_mut().regions[reg_idx]->side == 0) {
            return 1;
        }
    }

    for (i = 0; i < app.engine.world_mut().build_queue_count; i++) {
        u8 reg_idx = app.engine.world_mut().build_queue[i].region_idx;
        if (kBldgDefs[app.engine.world_mut().build_queue[i].bldg_id].group_id == 0x17 &&
            reg_idx != 0xFF &&
            app.engine.world_mut().regions[reg_idx]->side == 0) {
            return 1;
        }
    }
    return 0;
}

void build_menu_open(GameApp &app, i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi)
{
    u8 sub_x = (u8)(x - (BattleSim::tile_to_map_x(x) - 2));
    u8 done;
    const char *items[10];
    u8 actions[10];
    char prompt_buf[356];
    char fit_buf[80];
    char sub_buf[161];

    (void)class_mask;

    do {
        u8 reg_idx = app.engine.world_mut().units[unit_idx].region_idx;
        u8 bldg_id = KingdomRules::group_first_bldg(app.engine.world_mut().regions[reg_idx]->ai_build_grp);
        u8 blocked = 0;
        i16 n_items = 0;
        u8 choice;
        u16 bflags = kBldgDefs[bldg_id].flags;
        u16 bcost = kBldgDefs[bldg_id].cost;

        done = 0;
        if (kBldgDefs[bldg_id].desc != NULL) {
            AssetStore::sprintf(prompt_buf, kBldgDefs[bldg_id].desc,
                               app.engine.units().capitalize_temp(kBldgDefs[bldg_id].name));
        } else {
            AssetStore::sprintf(prompt_buf, "%s:",
                               app.engine.units().capitalize_temp(kBldgDefs[bldg_id].name));
        }

        if (build_menu_arena_exists(app, bldg_id)) {
            strcat(prompt_buf, " You can only place a single arena.");
            blocked = 1;
        } else if (!build_menu_check_bridge_placement(app, bldg_id, x, y)) {
            strcat(prompt_buf, " Bridges must be near water's edge.");
            blocked = 1;
        } else if (!build_select_can_build_type(app, bldg_id, reg_idx)) {
            if (kBldgDefs[bldg_id].group_id == 0x12) {
                if (build_menu_next_outpost_rank(app) != 0) {
                    AssetStore::sprintf(sub_buf, " Next outpost available at rank %s.",
                                       kCastleTitles[build_menu_next_outpost_rank(app)][0]);
                    strcat(prompt_buf, sub_buf);
                } else {
                    strcat(prompt_buf, " No more outposts are available.");
                }
            } else if ((kBldgDefs[bldg_id].req_rank_or_level & 0x80) != 0) {
                AssetStore::sprintf(sub_buf, " Requires a rank of %s.",
                                   kCastleTitles[kBldgDefs[bldg_id].req_rank_or_level & 0x7F][0]);
                strcat(prompt_buf, sub_buf);
            } else {
                AssetStore::sprintf(sub_buf, " Requires a unit of level %d.",
                                   (int)(kBldgDefs[bldg_id].req_rank_or_level & 0x7F));
                strcat(prompt_buf, sub_buf);
            }
            blocked = 1;
        } else if (kBldgDefs[bldg_id].width_tiles == 4 &&
                   (!app.engine.kingdom().is_clear_land((i16)(x - (int)sub_x), y) ||
                    !app.engine.kingdom().is_clear_land((i16)(x - (int)sub_x + 1), y) ||
                    !app.engine.kingdom().is_clear_land((i16)(x - (int)sub_x + 2), y) ||
                    !app.engine.kingdom().is_clear_land((i16)(x - (int)sub_x + 3), y))) {
            AssetStore::sprintf(sub_buf, " Location is too narrow for %s.",
                               kBldgDefs[bldg_id].name);
            strcat(prompt_buf, sub_buf);
            blocked = 1;
        } else if (kBldgDefs[bldg_id].width_tiles == 2 &&
                   ((sub_x == 3 || !app.engine.kingdom().is_clear_land((i16)(x + 1), y)) &&
                    (sub_x == 0 || !app.engine.kingdom().is_clear_land((i16)(x - 1), y)))) {
            AssetStore::sprintf(sub_buf, " Location is too narrow for a %s.",
                               kBldgDefs[bldg_id].name);
            strcat(prompt_buf, sub_buf);
            blocked = 1;
        } else if (build_menu_wall_water_blocked(app, kBldgDefs[bldg_id].wall_flags, x, y)) {
            strcat(prompt_buf, " Walls must be near land.");
            blocked = 1;
        } else if (kBldgDefs[bldg_id].bldg_kind != 2 &&
                   kBldgDefs[bldg_id].wall_flags != 1 &&
                   kBldgDefs[bldg_id].wall_flags != 2 &&
                   !app.engine.orders().tile_has_water(x, y)) {
            strcpy(prompt_buf, "Buildings cannot be placed over water.");
            blocked = 1;
        } else if (!app.engine.world().map.is_flat(x, y, &app.engine.world_mut().flat_fail_reason) && (bflags & to_raw(BldgFlag::Tree)) == 0 &&
                   kBldgDefs[bldg_id].wall_flags == 0) {
            strcpy(prompt_buf, "This location is unsuitable for buildings.");
            blocked = 1;
        } else {
            AssetStore::sprintf(sub_buf, " It will cost %s the %s %d gp. ",
                               build_menu_fit_text(fit_buf, app.engine.world_mut().regions[reg_idx]->name,
                                              app.assets.font, 0x55, 3),
                               app.engine.economy().region_class_name(app.engine.world_mut().units[unit_idx].region_idx),
                               (int)bcost);
            strcat(prompt_buf + strlen(prompt_buf), sub_buf);
        }

        if (blocked == 0 &&
            (app.engine.world().map.is_flat(x, y, &app.engine.world_mut().flat_fail_reason) || (bflags & to_raw(BldgFlag::Tree)) != 0 ||
             kBldgDefs[bldg_id].wall_flags != 0)) {
            items[n_items] = "Place";
            actions[n_items++] = 1;
        }
        items[n_items] = "Change Building";
        actions[n_items++] = 2;
        if (multi != 0) {
            items[n_items] = "Change Party";
            actions[n_items++] = 3;
        }
        items[n_items] = "Done";
        actions[n_items++] = 4;

        app.hud.menu_gold_reg = reg_idx;
        choice = menu_run_paged_0(app, items, n_items, prompt_buf);
        app.hud.menu_gold_reg = 0xFF;
        if (choice != 0) {
            choice = actions[choice - 1];
        }

        switch (choice) {
        case 0:
        case 4:
            done = 1;
            break;
        case 1:
            if (build_menu_get_avail_gold(app, reg_idx) < (i32)bcost) {
                app.ui.msg_wait().show_vga(
                    AssetStore::sprintf(sub_buf,
                        "Party member %s doesn't have enough gold to construct a %s.",
                        app.engine.world_mut().regions[reg_idx]->name,
                        kBldgDefs[bldg_id].name));
                app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
                app.ui.msg_wait().wait_ticks((u32)app.engine.config_mut().msg_delay * 2U + 36U);
            } else if (app.engine.world_mut().build_queue_count >= 50) {
                app.ui.msg_wait().show_vga("Too many construction sites.");
                app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
                app.ui.msg_wait().wait_ticks((u32)app.engine.config_mut().msg_delay * 2U + 36U);
            } else {
                u8 tmp_flag = 0;
                if (kBldgDefs[bldg_id].width_tiles == 2) {
                    if ((sub_x == 3 || !app.engine.kingdom().is_clear_land((i16)(x + 1), y)) &&
                        sub_x != 0 && app.engine.kingdom().is_clear_land((i16)(x - 1), y)) {
                        x--;
                    }
                }
                if (kBldgDefs[bldg_id].width_tiles == 4) {
                    x = (i16)(x - (int)sub_x);
                }
                if ((bflags & to_raw(BldgFlag::Tree)) != 0) {
                    app.play_music(0x56, 0);
                } else {
                    app.play_music(0x4F, 0);
                }
                build_menu_spend_gold(app, reg_idx, (u32)bcost);
                app.engine.construction().queue_build(app.engine.kingdom().pick_group_bldg(app.engine.world_mut().regions[reg_idx]->ai_build_grp),
                                  x, y, &tmp_flag, app.engine.world_mut().units[unit_idx].region_idx);
                done = 1;
            }
            break;
        case 2:
            build_select_run_menu(app, reg_idx);
            break;
        case 3:
            if (build_menu_choose_party(app, x, app.engine.world_mut().map_seed_x, &unit_idx) == 0xFF) {
                done = 1;
            }
            break;
        }
    } while (!done);
}

u8 build_menu_roll_excavate(GameApp &app, i16 unit_idx)
{
    u8 reg_idx = app.engine.world_mut().units[unit_idx].region_idx;
    u8 cls;

    if (reg_idx == 0xFF) {
        return 0;
    }
    cls = (u8)app.engine.world_mut().regions[reg_idx]->char_class;
    if (cls == 4) {
        return (app.engine.rand_range(5) < 4) ? 1 : 0;
    }
    if (cls == 5) {
        return (app.engine.rand_range(3) == 0) ? 1 : 0;
    }
    return (app.engine.rand_range(4) < 2) ? 1 : 0;
}

void build_menu_excavate(GameApp &app, u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr)
{
    const char *items[4];
    u8 actions[10];
    i16 n_items = 0;
    u8 done = 0;
    char prompt_buf[512];
    char fit_buf[81];

    items[n_items] = "Excavate";
    actions[n_items++] = 1;
    items[n_items] = (kBldgDefs[bldg_id].action != NULL)
                     ? kBldgDefs[bldg_id].action : "Remove";
    actions[n_items++] = 2;
    if (multi != 0) {
        items[n_items] = "Change party";
        actions[n_items++] = 3;
    }
    items[n_items] = "Done";
    actions[n_items++] = 4;

    do {
        u8 reg_idx = app.engine.world_mut().units[unit_idx].region_idx;
        u8 sel;

        strcpy(prompt_buf,
               app.assets.fmt_temp("%s: Search this location for minerals?  Active party is %s the %s.",
                              app.engine.units().capitalize_temp(kBldgDefs[bldg_id].name),
                              build_menu_fit_text(fit_buf, app.engine.world_mut().regions[reg_idx]->name,
                                             app.assets.font, 0x55, 3),
                              app.engine.economy().region_class_name(reg_idx)));

        app.hud.menu_gold_reg = reg_idx;
        sel = menu_run_paged_0(app, items, n_items, prompt_buf);
        app.hud.menu_gold_reg = 0xFF;
        if (sel != 0) {
            sel = actions[sel - 1];
        }

        if (sel == 1) {
            if (!build_menu_roll_excavate(app, unit_idx)) {
                app.play_music(0x2F, 0);
                app.ui.msg_wait().show_vga("No minerals were found.");
                app.engine.construction().queue_build(0, x, app.engine.world_mut().map_seed_x, flag_ptr, reg_idx);
            } else if (app.engine.rand_range(16) == 0) {
                app.play_music(0x2A, 0);
                app.ui.msg_wait().show_vga("Gems discovered.");
                app.engine.construction().queue_build(0x72, x, app.engine.world_mut().map_seed_x, flag_ptr, reg_idx);
            } else if (app.engine.rand_range(4) == 0) {
                app.play_music(0x2B, 0);
                app.ui.msg_wait().show_vga("Gold discovered.");
                app.engine.construction().queue_build(0x71, x, app.engine.world_mut().map_seed_x, flag_ptr, reg_idx);
            } else {
                app.play_music(0x2A, 0);
                app.ui.msg_wait().show_vga("Iron deposits discovered.");
                app.engine.construction().queue_build(0x70, x, app.engine.world_mut().map_seed_x, flag_ptr, reg_idx);
            }
            app.ui.msg_wait().wait_ticks((u32)app.engine.config_mut().msg_delay * 2U + 18U);
            done = 1;
        } else if (sel == 2) {
            const char *yn[2] = { "Remove", "No" };
            u8 c = menu_run_paged_0(app, 
                yn, 2,
                app.assets.fmt_temp("Remove %s permanently. Are you sure?",
                               kBldgDefs[bldg_id].name));
            if (c == 1) {
                app.engine.construction().queue_build(0, x, app.engine.world_mut().map_seed_x, flag_ptr, reg_idx);
            }
            done = 1;
        } else if (sel == 3) {
            u16 u_tmp = (u16)unit_idx;
            if (build_menu_choose_party(app, x, app.engine.world_mut().map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = (i16)u_tmp;
        } else {
            done = 1;
        }
    } while (!done);
}

u8 build_menu_is_plural_people(i16 count)
{
    return (count != 1) ? 1 : 0;
}

void build_menu_forest(GameApp &app, u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr)
{
    u16 harvest_gp = (u16)(kBldgDefs[bldg_id].cost / 10U);
    const char *items[4];
    u8 actions[10];
    i16 n_items = 0;
    u8 done = 0;
    char prompt_buf[512];
    char fit_buf[80];

    items[n_items] = "Claim";
    actions[n_items++] = 1;
    items[n_items] = (kBldgDefs[bldg_id].action != NULL)
                     ? kBldgDefs[bldg_id].action : "Chop down";
    actions[n_items++] = 2;
    if (multi != 0) {
        items[n_items] = "Change party";
        actions[n_items++] = 3;
    }
    items[n_items] = "Done";
    actions[n_items++] = 4;

    do {
        u8 reg_idx = app.engine.world_mut().units[unit_idx].region_idx;
        u8 sel;

        strcpy(prompt_buf,
               app.assets.fmt_temp(
                   "%s: Claim this tree? Harvest value is %d gold. Active party is %s the %s.",
                   app.engine.units().capitalize_temp(kBldgDefs[bldg_id].name),
                   (int)harvest_gp,
                   build_menu_fit_text(fit_buf, app.engine.world_mut().regions[reg_idx]->name, app.assets.font, 0x55, 3),
                   app.engine.economy().region_class_name(reg_idx)));

        app.hud.menu_gold_reg = reg_idx;
        sel = menu_run_paged_0(app, items, n_items, prompt_buf);
        app.hud.menu_gold_reg = 0xFF;
        if (sel != 0) {
            sel = actions[sel - 1];
        }

        if (sel == 1) {
            u8 new_id;
            i16 food, income;

            app.play_music(0x56, 0);
            if (kBldgDefs[bldg_id].tier == 0) {
                if (kUnitDefs[app.engine.world_mut().units[unit_idx].unit_type].char_class == 5) {
                    new_id = (u8)(bldg_id + 24);
                } else {
                    new_id = (u8)(bldg_id + 6);
                }
            } else {
                new_id = bldg_id;
            }

            app.engine.construction().start_build(new_id, x, app.engine.world_mut().map_seed_x, flag_ptr, reg_idx, 0, 1);

            food = app.engine.economy().calc_bldg_food(new_id, reg_idx, x, app.engine.world_mut().map_seed_x);
            income = app.engine.economy().calc_bldg_income(new_id, reg_idx, x, app.engine.world_mut().map_seed_x);
            app.ui.msg_wait().show_vga(
                app.assets.fmt_temp("Forest claimed. This forest creates %d gold of income and feeds %d %s.",
                               (int)income, (int)food, s_people_word[build_menu_is_plural_people(food)]));
            app.ui.msg_wait().wait_ticks((u32)app.engine.config_mut().msg_delay * 2U);
            done = 1;
        } else if (sel == 2) {
            Region *reg = app.engine.world_mut().region(reg_idx);
            u32 gold;
            u32 cap;
            app.play_music(0x30, 0);
            app.engine.construction().queue_build(0, x, app.engine.world_mut().map_seed_x, flag_ptr, reg_idx);
            done = 1;
            gold = (u32)reg->gold + (u32)harvest_gp;
            cap = reg->vault_cap;
            if (gold > cap) {
                gold = cap;
            }
            reg->gold = (i32)gold;
            app.ui.msg_wait().show_vga(
                AssetStore::sprintf(fit_buf, "Tree cut down. %d gold obtained.", (int)harvest_gp));
            app.ui.msg_wait().wait_ticks((u32)app.engine.config_mut().msg_delay * 2U);
        } else if (sel == 3) {
            u16 u_tmp = (u16)unit_idx;
            if (build_menu_choose_party(app, x, app.engine.world_mut().map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = (i16)u_tmp;
        } else {
            done = 1;
        }
    } while (!done);
}

u8 build_menu_find_bldg_origin(GameApp &app, i16 *x_ptr)
{
    u8 off;
    u8 bid = 0;

    for (off = 0; off < 4; off++) {
        bid = app.engine.kingdom().tile_bldg((i16)(*x_ptr - (int)off), app.engine.world_mut().map_seed_x);
        if (bid != 0) {
            break;
        }
    }
    if (off >= 4) {
        return 0;
    }
    if (off < kBldgDefs[bid].width_tiles) {
        *x_ptr = (i16)(*x_ptr - (int)off);
        return bid;
    }
    return 0;
}

u8 build_menu_tile_water_class(GameApp &app, i16 x, i16 y)
{
    u16 w;

    if (x < 0 || y < 0 || x + 1 >= MAP_W || y + 1 >= 60) {
        return 2;
    }
    w = app.engine.world().map.water_mask(x, y);
    if (w == 3U) {
        return 2;
    }
    if (w == 0U) {
        return 0;
    }
    return 1;
}

u8 build_menu_scale_eighth(u8 a, u8 b)
{
    return (u8)(((u16)a * (u16)b) >> 3);
}

u8 build_menu_click_viewport(GameApp &app, i16 x, i16 y)
{
    if (!app.cursor.in_terrain_bounds(x, y)) {
        return 0;
    }
    app.ui.inspector().open_tab((i16)(((u16)x - 9U) / 48U));
    return 1;
}

u8 build_menu_is_player_region(GameApp &app, u8 reg_idx)
{
    if (reg_idx == 0xFF) {
        return 0;
    }
    return (app.engine.world_mut().regions[reg_idx]->side == 0) ? 1 : 0;
}

const char *build_menu_income_label(i16 val)
{
    return (val < 1) ? "Maintenance cost is" : "Income created is";
}

const char *build_menu_fit_text(char *dst, const char *src, void *font, i16 max_w, i16 mode)
{
    FontData *f = (FontData *)font;
    i16 ellipsis_w;
    int i, w;

    if ((u16)FontRenderer::measure_str(src, (u8 *)font) <= (u16)max_w) {
        return src;
    }

    ellipsis_w = FontRenderer::measure_str((mode == 2) ? ".." : "...", (u8 *)font);
    i = 0;
    w = 0;
    while (src[i] != '\0') {
        u8 ch = (u8)src[i];
        u8 cw = (ch >= 0x20U && ch <= 0x7FU) ? f->widths[ch - 0x20U] : 0;
        if (ellipsis_w + w + (int)cw > (int)max_w) {
            break;
        }
        dst[i] = src[i];
        i++;
        w += (int)cw;
    }
    dst[i++] = '.';
    dst[i++] = '.';
    if (mode != 2) {
        dst[i++] = '.';
    }
    dst[i] = '\0';
    return dst;
}

u8 build_menu_wall_water_blocked(GameApp &app, u8 mode, i16 x, i16 y)
{
    const WorldMap &map = app.engine.world().map;
    if (mode == 1) {
        u16 f = map.flags(x, static_cast<i16>(y + 1));
        if ((f & 4U) == 0) {
            if ((f & 1U) != 0) {
                return 1;
            }
        } else if ((f & 2U) != 0) {
            return 1;
        }
    } else if (mode == 2) {
        if ((map.flags(x,                       static_cast<i16>(y + 1)) & 1U) != 0U &&
            (map.flags(x,                       y)                       & 1U) != 0U &&
            (map.flags(static_cast<i16>(x - 1), static_cast<i16>(y + 1)) & 2U) != 0U &&
            (map.flags(static_cast<i16>(x - 1), y)                       & 2U) != 0U) {
            return 1;
        }
    }
    return 0;
}

} // namespace stronghold
