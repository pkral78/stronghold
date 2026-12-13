/*
 * build_menu.cpp: BuildMenu — building placement menus, region gold/funds,
 *                 terrain queries & text fit.
 */
#include <cstring>

#include "build_menu.hpp"
#include "asset_store.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

static constexpr i16 kMapW = 148;
static constexpr const char *s_people_word[2] = { "person", "people" };

u8 BuildMenu::elev_blocked(i16 x, i16 y)
{
    const WorldMap &map = ui_.engine().world().map;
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

i16 BuildMenu::next_party_on_tile(i16 min_reg, i16 xm, i16 y, u16 *out_unit)
{
    const WorldState &world = ui_.engine().world();
    u8 best = 0xFF;

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (BattleSim::tile_to_map_x(u->x) == xm &&
            u->y == y &&
            kUnitDefs[u->unit_type].side == 0 &&
            static_cast<int>(u->region_idx) > static_cast<int>(min_reg) &&
            u->region_idx < best) {
            best = u->region_idx;
            *out_unit = i;
        }
    }
    return (best == 0xFF) ? -1 : static_cast<i16>(best);
}

u8 BuildMenu::find_builder_party(i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg)
{
    WorldState &world = ui_.engine().world_mut();
    i16 xm = BattleSim::tile_to_map_x(x);
    u16 pref_last = 0xFFFFU;
    u16 any_unit = 0xFFFFU;
    u16 seen_reg = 0xFFFFU;

    *multi = 0;
    *out_unit = 0xFFFFU;

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (BattleSim::tile_to_map_x(u->x) == xm && u->y == y) {
            u8 uid = u->unit_type;
            if (kUnitDefs[uid].side != 0) {
                return 0;
            }
            if (kUnitDefs[uid].char_class != -1 && static_cast<i8>(u->region_idx) != -1) {
                if (u->region_idx == static_cast<u8>(pref_reg)) {
                    *out_unit = i;
                } else if (u->region_idx == world.last_build_reg) {
                    pref_last = i;
                }
                if (seen_reg != 0xFFFFU && static_cast<u16>(u->region_idx) != seen_reg) {
                    *multi = 1;
                }
                seen_reg = static_cast<u16>(u->region_idx);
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
        const Unit *u = &world.units[*out_unit];
        world.last_build_reg = u->region_idx;
        return static_cast<u8>(1U << (static_cast<u8>(kUnitDefs[u->unit_type].char_class) & 0x1F));
    }
}

u8 BuildMenu::choose_party(i16 x, i16 y, u16 *unit_ptr)
{
    WorldState &world = ui_.engine().world_mut();
    i16 xm = BattleSim::tile_to_map_x(x);
    u16 unit_ids[10];
    char *names[10];
    u16 u_cur = *unit_ptr;
    i16 reg = -1;
    i16 count;

    for (count = 0; count < 10; count++) {
        reg = next_party_on_tile(reg, xm, y, &u_cur);
        if (reg == -1) {
            break;
        }
        unit_ids[count] = u_cur;
        names[count] = world.regions[reg]->name;
    }

    if (count < 2) {
        *unit_ptr = u_cur;
        const Unit *u = &world.units[*unit_ptr];
        return static_cast<u8>(1U << (static_cast<u8>(kUnitDefs[u->unit_type].char_class) & 0x1F));
    }

    {
        u8 cur_reg = world.units[*unit_ptr].region_idx;
        char *prompt = ui_.assets().fmt_temp(
            "Choose party to build for.  Now building for %s the %s.",
            world.regions[cur_reg]->name,
            ui_.engine().economy().region_class_name(cur_reg));
        u8 sel = ui_.menu().run_paged_0(names, count, prompt);
        if (sel == 0) {
            return 0xFF;
        }
        *unit_ptr = unit_ids[sel - 1];
        {
            const Unit *u = &world.units[*unit_ptr];
            world.last_build_reg = u->region_idx;
            return static_cast<u8>(1U << (static_cast<u8>(kUnitDefs[u->unit_type].char_class) & 0x1F));
        }
    }
}

u8 BuildMenu::tile_is_water_or_bridge(i16 x, i16 y)
{
    const WorldState &world = ui_.engine().world();
    if (world.map.water_mask(x, static_cast<i16>(y + 1)) != 0U) {
        return 1;
    }
    u16 obj = ui_.engine().kingdom().tile_obj(x, y);
    u8 bid = world.tile_defs[obj].bldg_id;
    return (kBldgDefs[bid].flags & (to_raw(BldgFlag::BridgeEW) | to_raw(BldgFlag::BridgeNS))) != 0 ? 1 : 0;
}

u8 BuildMenu::tile_is_deep_water(i16 x, i16 y)
{
    return (ui_.engine().world().map.water_mask(x, static_cast<i16>(y + 1)) == 3U) ? 1 : 0;
}

u8 BuildMenu::tile_has_any_water(i16 x, i16 y)
{
    return (ui_.engine().world().map.water_mask(x, static_cast<i16>(y + 1)) != 0U) ? 1 : 0;
}

u8 BuildMenu::check_bridge_placement(u8 bldg_id, i16 x, i16 y)
{
    u16 bflags = kBldgDefs[bldg_id].flags;

    if ((bflags & to_raw(BldgFlag::BridgeNS)) != 0) {
        if (!tile_is_water_or_bridge(x, static_cast<i16>(y + 1)) &&
            !tile_is_water_or_bridge(x, y) &&
            !tile_is_water_or_bridge(x, static_cast<i16>(y - 1))) {
            return 0;
        }
        if (tile_is_deep_water(x, static_cast<i16>(y + 1)) &&
            tile_is_deep_water(x, y) &&
            tile_is_deep_water(x, static_cast<i16>(y - 1))) {
            return 0;
        }
        if (!tile_has_any_water(x, static_cast<i16>(y + 1)) &&
            !tile_has_any_water(x, y) &&
            !tile_has_any_water(x, static_cast<i16>(y - 1))) {
            return 0;
        }
    }

    if ((bflags & to_raw(BldgFlag::BridgeEW)) != 0) {
        if (!tile_is_water_or_bridge(x, y) &&
            !tile_is_water_or_bridge(static_cast<i16>(x - 1), y) &&
            !tile_is_water_or_bridge(static_cast<i16>(x + 1), y)) {
            return 0;
        }
        if (tile_is_deep_water(x, y) &&
            tile_is_deep_water(static_cast<i16>(x - 1), y) &&
            tile_is_deep_water(static_cast<i16>(x + 1), y)) {
            return 0;
        }
        if (!tile_has_any_water(x, y) &&
            !tile_has_any_water(static_cast<i16>(x - 1), y) &&
            !tile_has_any_water(static_cast<i16>(x + 1), y)) {
            return 0;
        }
    }
    return 1;
}

u32 BuildMenu::get_region_fund(u8 reg_idx)
{
    const WorldState &world = ui_.engine().world();
    u16 share = world.regions[reg_idx]->fund_share;

    if (share > 10) {
        share = 10;
    }
    return (static_cast<u32>(world.common_fund) * static_cast<u32>(share)) / 10U;
}

i16 BuildMenu::get_fund_pct(u8 reg_idx)
{
    u16 share = ui_.engine().world().regions[reg_idx]->fund_share;

    return (share <= 10) ? static_cast<i16>(share * 10U) : 100;
}

i32 BuildMenu::get_avail_gold(u8 reg_idx)
{
    return ui_.engine().world().regions[reg_idx]->gold + static_cast<i32>(get_region_fund(reg_idx));
}

void BuildMenu::spend_gold(u8 reg_idx, u32 amount)
{
    WorldState &world = ui_.engine().world_mut();
    Region *reg = world.region(reg_idx);
    u32 own = static_cast<u32>(reg->gold);

    if (own >= amount) {
        reg->gold = static_cast<i32>(own - amount);
    } else {
        u32 rem = amount - own;
        u32 allow = get_region_fund(reg_idx);
        reg->gold = 0;
        if (rem < allow) {
            world.common_fund = static_cast<i32>(static_cast<u32>(world.common_fund) - rem);
        } else {
            world.common_fund = static_cast<i32>(static_cast<u32>(world.common_fund) - allow);
        }
    }
}

u8 BuildMenu::next_outpost_rank()
{
    u8 preg = ui_.engine().kingdom().find_player_region();
    u8 rank;

    if (preg == 0xFF) {
        return 0;
    }
    rank = ui_.engine().world().regions[preg]->castle_rank;
    if (rank < 4) {
        return 4;
    }
    if (rank < 9) {
        return static_cast<u8>(rank + 1);
    }
    return 0;
}

u8 BuildMenu::arena_exists(u8 bldg_id)
{
    const WorldState &world = ui_.engine().world();
    u16 i;

    if (kBldgDefs[bldg_id].group_id != 0x17) {
        return 0;
    }

    for (i = 0xF8U; i < world.tile_def_count; i++) {
        const TileDef *td = &world.tile_defs[i];
        u8 reg_idx = td->region_idx;
        if (kBldgDefs[td->bldg_id].group_id == 0x17 &&
            reg_idx != 0xFF &&
            world.regions[reg_idx]->side == 0) {
            return 1;
        }
    }

    for (i = 0; i < world.build_queue_count; i++) {
        u8 reg_idx = world.build_queue[i].region_idx;
        if (kBldgDefs[world.build_queue[i].bldg_id].group_id == 0x17 &&
            reg_idx != 0xFF &&
            world.regions[reg_idx]->side == 0) {
            return 1;
        }
    }
    return 0;
}

void BuildMenu::open(i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi)
{
    WorldState &world = ui_.engine().world_mut();
    u8 sub_x = static_cast<u8>(x - (BattleSim::tile_to_map_x(x) - 2));
    u8 done;
    const char *items[10];
    u8 actions[10];
    char prompt_buf[356];
    char fit_buf[80];
    char sub_buf[161];

    (void)class_mask;

    do {
        u8 reg_idx = world.units[unit_idx].region_idx;
        u8 bldg_id = KingdomRules::group_first_bldg(world.regions[reg_idx]->ai_build_grp);
        u8 blocked = 0;
        i16 n_items = 0;
        u8 choice;
        u16 bflags = kBldgDefs[bldg_id].flags;
        u16 bcost = kBldgDefs[bldg_id].cost;

        done = 0;
        if (kBldgDefs[bldg_id].desc != nullptr) {
            AssetStore::sprintf(prompt_buf, kBldgDefs[bldg_id].desc,
                                ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name));
        } else {
            AssetStore::sprintf(prompt_buf, "%s:",
                                ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name));
        }

        if (arena_exists(bldg_id)) {
            std::strcat(prompt_buf, " You can only place a single arena.");
            blocked = 1;
        } else if (!check_bridge_placement(bldg_id, x, y)) {
            std::strcat(prompt_buf, " Bridges must be near water's edge.");
            blocked = 1;
        } else if (!can_build_type(bldg_id, reg_idx)) {
            if (kBldgDefs[bldg_id].group_id == 0x12) {
                if (next_outpost_rank() != 0) {
                    AssetStore::sprintf(sub_buf, " Next outpost available at rank %s.",
                                        kCastleTitles[next_outpost_rank()][0]);
                    std::strcat(prompt_buf, sub_buf);
                } else {
                    std::strcat(prompt_buf, " No more outposts are available.");
                }
            } else if ((kBldgDefs[bldg_id].req_rank_or_level & 0x80) != 0) {
                AssetStore::sprintf(sub_buf, " Requires a rank of %s.",
                                    kCastleTitles[kBldgDefs[bldg_id].req_rank_or_level & 0x7F][0]);
                std::strcat(prompt_buf, sub_buf);
            } else {
                AssetStore::sprintf(sub_buf, " Requires a unit of level %d.",
                                    static_cast<int>(kBldgDefs[bldg_id].req_rank_or_level & 0x7F));
                std::strcat(prompt_buf, sub_buf);
            }
            blocked = 1;
        } else if (kBldgDefs[bldg_id].width_tiles == 4 &&
                   (!ui_.engine().kingdom().is_clear_land(static_cast<i16>(x - static_cast<int>(sub_x)), y) ||
                    !ui_.engine().kingdom().is_clear_land(static_cast<i16>(x - static_cast<int>(sub_x) + 1), y) ||
                    !ui_.engine().kingdom().is_clear_land(static_cast<i16>(x - static_cast<int>(sub_x) + 2), y) ||
                    !ui_.engine().kingdom().is_clear_land(static_cast<i16>(x - static_cast<int>(sub_x) + 3), y))) {
            AssetStore::sprintf(sub_buf, " Location is too narrow for %s.",
                                kBldgDefs[bldg_id].name);
            std::strcat(prompt_buf, sub_buf);
            blocked = 1;
        } else if (kBldgDefs[bldg_id].width_tiles == 2 &&
                   ((sub_x == 3 || !ui_.engine().kingdom().is_clear_land(static_cast<i16>(x + 1), y)) &&
                    (sub_x == 0 || !ui_.engine().kingdom().is_clear_land(static_cast<i16>(x - 1), y)))) {
            AssetStore::sprintf(sub_buf, " Location is too narrow for a %s.",
                                kBldgDefs[bldg_id].name);
            std::strcat(prompt_buf, sub_buf);
            blocked = 1;
        } else if (wall_water_blocked(kBldgDefs[bldg_id].wall_flags, x, y)) {
            std::strcat(prompt_buf, " Walls must be near land.");
            blocked = 1;
        } else if (kBldgDefs[bldg_id].bldg_kind != 2 &&
                   kBldgDefs[bldg_id].wall_flags != 1 &&
                   kBldgDefs[bldg_id].wall_flags != 2 &&
                   !ui_.engine().orders().tile_has_water(x, y)) {
            std::strcpy(prompt_buf, "Buildings cannot be placed over water.");
            blocked = 1;
        } else if (!world.map.is_flat(x, y, &world.flat_fail_reason) && (bflags & to_raw(BldgFlag::Tree)) == 0 &&
                   kBldgDefs[bldg_id].wall_flags == 0) {
            std::strcpy(prompt_buf, "This location is unsuitable for buildings.");
            blocked = 1;
        } else {
            AssetStore::sprintf(sub_buf, " It will cost %s the %s %d gp. ",
                                fit_text(fit_buf, world.regions[reg_idx]->name,
                                         ui_.assets().font, 0x55, 3),
                                ui_.engine().economy().region_class_name(world.units[unit_idx].region_idx),
                                static_cast<int>(bcost));
            std::strcat(prompt_buf + std::strlen(prompt_buf), sub_buf);
        }

        if (blocked == 0 &&
            (world.map.is_flat(x, y, &world.flat_fail_reason) || (bflags & to_raw(BldgFlag::Tree)) != 0 ||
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

        ui_.menu().menu_gold_reg = reg_idx;
        choice = ui_.menu().run_paged_0(items, n_items, prompt_buf);
        ui_.menu().menu_gold_reg = 0xFF;
        if (choice != 0) {
            choice = actions[choice - 1];
        }

        switch (choice) {
        case 0:
        case 4:
            done = 1;
            break;
        case 1:
            if (get_avail_gold(reg_idx) < static_cast<i32>(bcost)) {
                ui_.msg_wait().show_vga(
                    AssetStore::sprintf(sub_buf,
                        "Party member %s doesn't have enough gold to construct a %s.",
                        world.regions[reg_idx]->name,
                        kBldgDefs[bldg_id].name));
                ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
                ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U + 36U);
            } else if (world.build_queue_count >= 50) {
                ui_.msg_wait().show_vga("Too many construction sites.");
                ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
                ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U + 36U);
            } else {
                u8 tmp_flag = 0;
                if (kBldgDefs[bldg_id].width_tiles == 2) {
                    if ((sub_x == 3 || !ui_.engine().kingdom().is_clear_land(static_cast<i16>(x + 1), y)) &&
                        sub_x != 0 && ui_.engine().kingdom().is_clear_land(static_cast<i16>(x - 1), y)) {
                        x--;
                    }
                }
                if (kBldgDefs[bldg_id].width_tiles == 4) {
                    x = static_cast<i16>(x - static_cast<int>(sub_x));
                }
                if ((bflags & to_raw(BldgFlag::Tree)) != 0) {
                    ui_.play_music(0x56, 0);
                } else {
                    ui_.play_music(0x4F, 0);
                }
                spend_gold(reg_idx, static_cast<u32>(bcost));
                ui_.engine().construction().queue_build(
                    ui_.engine().kingdom().pick_group_bldg(world.regions[reg_idx]->ai_build_grp),
                    x, y, &tmp_flag, world.units[unit_idx].region_idx);
                done = 1;
            }
            break;
        case 2:
            run_select_menu(reg_idx);
            break;
        case 3:
            if (choose_party(x, world.map_seed_x, &unit_idx) == 0xFF) {
                done = 1;
            }
            break;
        }
    } while (!done);
}

u8 BuildMenu::roll_excavate(i16 unit_idx)
{
    const WorldState &world = ui_.engine().world();
    u8 reg_idx = world.units[unit_idx].region_idx;
    u8 cls;

    if (reg_idx == 0xFF) {
        return 0;
    }
    cls = static_cast<u8>(world.regions[reg_idx]->char_class);
    if (cls == 4) {
        return (ui_.engine().rand_range(5) < 4) ? 1 : 0;
    }
    if (cls == 5) {
        return (ui_.engine().rand_range(3) == 0) ? 1 : 0;
    }
    return (ui_.engine().rand_range(4) < 2) ? 1 : 0;
}

void BuildMenu::excavate(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr)
{
    const WorldState &world = ui_.engine().world();
    const char *items[4];
    u8 actions[10];
    i16 n_items = 0;
    u8 done = 0;
    char prompt_buf[512];
    char fit_buf[81];

    items[n_items] = "Excavate";
    actions[n_items++] = 1;
    items[n_items] = (kBldgDefs[bldg_id].action != nullptr)
                     ? kBldgDefs[bldg_id].action : "Remove";
    actions[n_items++] = 2;
    if (multi != 0) {
        items[n_items] = "Change party";
        actions[n_items++] = 3;
    }
    items[n_items] = "Done";
    actions[n_items++] = 4;

    do {
        u8 reg_idx = world.units[unit_idx].region_idx;
        u8 sel;

        std::strcpy(prompt_buf,
                    ui_.assets().fmt_temp("%s: Search this location for minerals?  Active party is %s the %s.",
                                          ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                          fit_text(fit_buf, world.regions[reg_idx]->name,
                                                   ui_.assets().font, 0x55, 3),
                                          ui_.engine().economy().region_class_name(reg_idx)));

        ui_.menu().menu_gold_reg = reg_idx;
        sel = ui_.menu().run_paged_0(items, n_items, prompt_buf);
        ui_.menu().menu_gold_reg = 0xFF;
        if (sel != 0) {
            sel = actions[sel - 1];
        }

        if (sel == 1) {
            if (!roll_excavate(unit_idx)) {
                ui_.play_music(0x2F, 0);
                ui_.msg_wait().show_vga("No minerals were found.");
                ui_.engine().construction().queue_build(0, x, world.map_seed_x, flag_ptr, reg_idx);
            } else if (ui_.engine().rand_range(16) == 0) {
                ui_.play_music(0x2A, 0);
                ui_.msg_wait().show_vga("Gems discovered.");
                ui_.engine().construction().queue_build(0x72, x, world.map_seed_x, flag_ptr, reg_idx);
            } else if (ui_.engine().rand_range(4) == 0) {
                ui_.play_music(0x2B, 0);
                ui_.msg_wait().show_vga("Gold discovered.");
                ui_.engine().construction().queue_build(0x71, x, world.map_seed_x, flag_ptr, reg_idx);
            } else {
                ui_.play_music(0x2A, 0);
                ui_.msg_wait().show_vga("Iron deposits discovered.");
                ui_.engine().construction().queue_build(0x70, x, world.map_seed_x, flag_ptr, reg_idx);
            }
            ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U + 18U);
            done = 1;
        } else if (sel == 2) {
            const char *yn[2] = { "Remove", "No" };
            u8 c = ui_.menu().run_paged_0(
                yn, 2,
                ui_.assets().fmt_temp("Remove %s permanently. Are you sure?",
                                      kBldgDefs[bldg_id].name));
            if (c == 1) {
                ui_.engine().construction().queue_build(0, x, world.map_seed_x, flag_ptr, reg_idx);
            }
            done = 1;
        } else if (sel == 3) {
            u16 u_tmp = static_cast<u16>(unit_idx);
            if (choose_party(x, world.map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = static_cast<i16>(u_tmp);
        } else {
            done = 1;
        }
    } while (!done);
}

u8 BuildMenu::is_plural_people(i16 count) noexcept
{
    return (count != 1) ? 1 : 0;
}

void BuildMenu::forest(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr)
{
    WorldState &world = ui_.engine().world_mut();
    u16 harvest_gp = static_cast<u16>(kBldgDefs[bldg_id].cost / 10U);
    const char *items[4];
    u8 actions[10];
    i16 n_items = 0;
    u8 done = 0;
    char prompt_buf[512];
    char fit_buf[80];

    items[n_items] = "Claim";
    actions[n_items++] = 1;
    items[n_items] = (kBldgDefs[bldg_id].action != nullptr)
                     ? kBldgDefs[bldg_id].action : "Chop down";
    actions[n_items++] = 2;
    if (multi != 0) {
        items[n_items] = "Change party";
        actions[n_items++] = 3;
    }
    items[n_items] = "Done";
    actions[n_items++] = 4;

    do {
        u8 reg_idx = world.units[unit_idx].region_idx;
        u8 sel;

        std::strcpy(prompt_buf,
                    ui_.assets().fmt_temp(
                        "%s: Claim this tree? Harvest value is %d gold. Active party is %s the %s.",
                        ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                        static_cast<int>(harvest_gp),
                        fit_text(fit_buf, world.regions[reg_idx]->name, ui_.assets().font, 0x55, 3),
                        ui_.engine().economy().region_class_name(reg_idx)));

        ui_.menu().menu_gold_reg = reg_idx;
        sel = ui_.menu().run_paged_0(items, n_items, prompt_buf);
        ui_.menu().menu_gold_reg = 0xFF;
        if (sel != 0) {
            sel = actions[sel - 1];
        }

        if (sel == 1) {
            u8 new_id;
            i16 food, income;

            ui_.play_music(0x56, 0);
            if (kBldgDefs[bldg_id].tier == 0) {
                if (kUnitDefs[world.units[unit_idx].unit_type].char_class == 5) {
                    new_id = static_cast<u8>(bldg_id + 24);
                } else {
                    new_id = static_cast<u8>(bldg_id + 6);
                }
            } else {
                new_id = bldg_id;
            }

            ui_.engine().construction().start_build(new_id, x, world.map_seed_x, flag_ptr, reg_idx, 0, 1);

            food = ui_.engine().economy().calc_bldg_food(new_id, reg_idx, x, world.map_seed_x);
            income = ui_.engine().economy().calc_bldg_income(new_id, reg_idx, x, world.map_seed_x);
            ui_.msg_wait().show_vga(
                ui_.assets().fmt_temp("Forest claimed. This forest creates %d gold of income and feeds %d %s.",
                                      static_cast<int>(income), static_cast<int>(food),
                                      s_people_word[is_plural_people(food)]));
            ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U);
            done = 1;
        } else if (sel == 2) {
            Region *reg = world.region(reg_idx);
            u32 gold;
            u32 cap;
            ui_.play_music(0x30, 0);
            ui_.engine().construction().queue_build(0, x, world.map_seed_x, flag_ptr, reg_idx);
            done = 1;
            gold = static_cast<u32>(reg->gold) + static_cast<u32>(harvest_gp);
            cap = reg->vault_cap;
            if (gold > cap) {
                gold = cap;
            }
            reg->gold = static_cast<i32>(gold);
            ui_.msg_wait().show_vga(
                AssetStore::sprintf(fit_buf, "Tree cut down. %d gold obtained.", static_cast<int>(harvest_gp)));
            ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U);
        } else if (sel == 3) {
            u16 u_tmp = static_cast<u16>(unit_idx);
            if (choose_party(x, world.map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = static_cast<i16>(u_tmp);
        } else {
            done = 1;
        }
    } while (!done);
}

u8 BuildMenu::find_bldg_origin(i16 *x_ptr)
{
    u8 off;
    u8 bid = 0;

    for (off = 0; off < 4; off++) {
        bid = ui_.engine().kingdom().tile_bldg(static_cast<i16>(*x_ptr - static_cast<int>(off)),
                                               ui_.engine().world().map_seed_x);
        if (bid != 0) {
            break;
        }
    }
    if (off >= 4) {
        return 0;
    }
    if (off < kBldgDefs[bid].width_tiles) {
        *x_ptr = static_cast<i16>(*x_ptr - static_cast<int>(off));
        return bid;
    }
    return 0;
}

u8 BuildMenu::tile_water_class(i16 x, i16 y)
{
    u16 w;

    if (x < 0 || y < 0 || x + 1 >= kMapW || y + 1 >= 60) {
        return 2;
    }
    w = ui_.engine().world().map.water_mask(x, y);
    if (w == 3U) {
        return 2;
    }
    if (w == 0U) {
        return 0;
    }
    return 1;
}

u8 BuildMenu::scale_eighth(u8 a, u8 b) noexcept
{
    return static_cast<u8>((static_cast<u16>(a) * static_cast<u16>(b)) >> 3);
}

u8 BuildMenu::click_viewport(i16 x, i16 y)
{
    if (!ui_.cursor().in_terrain_bounds(x, y)) {
        return 0;
    }
    ui_.inspector().open_tab(static_cast<i16>((static_cast<u16>(x) - 9U) / 48U));
    return 1;
}

u8 BuildMenu::is_player_region(u8 reg_idx)
{
    if (reg_idx == 0xFF) {
        return 0;
    }
    return (ui_.engine().world().regions[reg_idx]->side == 0) ? 1 : 0;
}

const char *BuildMenu::income_label(i16 val) noexcept
{
    return (val < 1) ? "Maintenance cost is" : "Income created is";
}

const char *BuildMenu::fit_text(char *dst, const char *src, void *font, i16 max_w, i16 mode)
{
    FontData *f = static_cast<FontData *>(font);
    i16 ellipsis_w;
    int i, w;

    if (static_cast<u16>(FontRenderer::measure_str(src, static_cast<u8 *>(font))) <= static_cast<u16>(max_w)) {
        return src;
    }

    ellipsis_w = FontRenderer::measure_str((mode == 2) ? ".." : "...", static_cast<u8 *>(font));
    i = 0;
    w = 0;
    while (src[i] != '\0') {
        u8 ch = static_cast<u8>(src[i]);
        u8 cw = (ch >= 0x20U && ch <= 0x7FU) ? f->widths[ch - 0x20U] : 0;
        if (ellipsis_w + w + static_cast<int>(cw) > static_cast<int>(max_w)) {
            break;
        }
        dst[i] = src[i];
        i++;
        w += static_cast<int>(cw);
    }
    dst[i++] = '.';
    dst[i++] = '.';
    if (mode != 2) {
        dst[i++] = '.';
    }
    dst[i] = '\0';
    return dst;
}

u8 BuildMenu::wall_water_blocked(u8 mode, i16 x, i16 y)
{
    const WorldMap &map = ui_.engine().world().map;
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
