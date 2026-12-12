/*
 * ui_inspector.cpp: InspectorPanel — 3D viewport tile/building inspector,
 *                   F5..F8 tabs & stronghold looting.
 */
#include <cstring>

#include "inspector_panel.hpp"
#include "asset_store.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "hud_state.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui.hpp"
#include "ui_controller.hpp"

namespace stronghold {

static constexpr const char *s_people_word[2] = { "person", "people" };
static constexpr u8 s_train_max_lvl[3] = { 8, 12, 36 };

void InspectorPanel::debug_expand_all()
{
    u8 dirty = 0;
    for (u8 reg = 0; reg < ui_.engine().world().region_count; reg++) {
        for (int i = 0; i < 10; i++) {
            ui_.engine().economy().expand_border(reg, &dirty);
        }
    }
    if (dirty != 0) {
        render3d_redraw_minimap(ui_.legacy_app());
    }
}

void InspectorPanel::open_tab(i16 tab)
{
    const char *done_item[1];
    const char *confirm_items[2];
    u8 menu_codes[10];
    i16 x;
    u8 choice;
    i8 builder_res;
    u8 bldg_id;
    u8 dirty;
    u16 unit_idx;
    u8 build_slot;
    u8 multi;
    u8 done_loop;
    u8 owner_reg;
    u8 water_kind;
    char msg_buf[513];
    const char *menu_items[10];
    char owner_buf[80];
    char active_buf[80];
    i8 slot;
    u16 tile_idx;
    TileDef *td;
    i16 qidx;
    BuildQueueEntry *q;
    int pct;
    i16 nitems;

    WorldState &world = ui_.engine().world_mut();
    done_item[0] = "Done";
    ui_.engine().orders().flush_cur_tile();
    ui_.hud().saved_active_party = ui_.hud().active_party;
    dirty = 0;
    ui_.renderer().hud().draw_msg_frame();

    slot = static_cast<i8>(tab);
    if (slot > 2) {
        slot = 3;
    }
    if (slot < 0) {
        slot = 0;
    }

    build_slot = 0xFF;
    owner_reg = 0xFF;
    x = static_cast<i16>(world.map_seed_y + static_cast<int>(slot) - 2);
    bldg_id = build_menu_find_bldg_origin(ui_.legacy_app(), &x);
    tile_idx = ui_.engine().kingdom().tile_obj(x, world.map_seed_x);
    td = &world.tile_defs[tile_idx];
    if (td->region_idx != 0xFF) {
        owner_reg = td->region_idx;
    }

    qidx = ui_.hud().view_build_slots[static_cast<int>(slot)];
    if (qidx != -1) {
        q = &world.build_queue[qidx];
        if (q->work_total == 0) {
            q->work_total = 1;
        }
        build_slot = static_cast<u8>(slot);
        owner_reg = q->region_idx;
    }

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) == 0 && td->condition < 3) {
        ui_.play_music(static_cast<u8>(ui_.renderer().visual_rng().range(2U) + 0x3FU), 0);
    }

    builder_res = static_cast<i8>(build_menu_find_builder_party(
        ui_.legacy_app(), world.map_seed_y, world.map_seed_x,
        &unit_idx, &multi, static_cast<char>(owner_reg)));
    if (builder_res == -1) {
        view_refresh_panels(ui_.legacy_app());
        return;
    }

    if (builder_res == 0) {
        if (build_slot == 0xFF) {
            if (td->region_idx == 0xFF) {
                if (bldg_id == 0) {
                    water_kind = build_menu_tile_water_class(ui_.legacy_app(), x, world.map_seed_x);
                } else {
                    water_kind = 0;
                }
                if (water_kind == 2) {
                    std::strcpy(msg_buf, "Water:");
                } else if (water_kind == 1) {
                    std::strcpy(msg_buf, "Shore:");
                } else {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s:",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name)));
                }
            } else if (kBldgDefs[bldg_id].durability == 'd') {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Held by %s.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  world.regions[td->region_idx]->name));
            } else {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s (%u/%u): Held by %s.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<unsigned>(build_menu_scale_eighth(td->condition, kBldgDefs[bldg_id].durability)),
                                                  static_cast<unsigned>(kBldgDefs[bldg_id].durability),
                                                  world.regions[td->region_idx]->name));
                if (bldg_needs_guard(static_cast<i16>(tile_idx)) != 0) {
                    std::strcat(msg_buf, " Home a unit here to halt damage.");
                }
            }
        } else {
            q = &world.build_queue[ui_.hud().view_build_slots[build_slot]];
            bldg_id = q->bldg_id;
            pct = 100 - static_cast<int>((static_cast<u32>(q->work_rem) * 100U) / static_cast<u32>(q->work_total));
            std::strcpy(msg_buf,
                        ui_.assets().fmt_temp("%s: %d%% complete. Owned by %s.",
                                              ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                              pct,
                                              build_menu_fit_text(owner_buf, world.regions[q->region_idx]->name,
                                                                  ui_.assets().font, 185, 2)));
        }
        choice = menu_run_paged_0(ui_.legacy_app(), done_item, 1, msg_buf);
        (void)choice;
    } else if (build_slot == 0xFF) {
        if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Rock)) != 0 && tile_idx < 0xF8U) {
            build_menu_excavate(ui_.legacy_app(), multi, bldg_id, static_cast<i16>(unit_idx), x, &dirty);
        } else if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0 && tile_idx < 0xF8U) {
            build_menu_forest(ui_.legacy_app(), multi, bldg_id, static_cast<i16>(unit_idx), x, &dirty);
        } else if (bldg_id == 0) {
            build_menu_open(ui_.legacy_app(), static_cast<i16>(world.map_seed_y + static_cast<int>(slot) - 2),
                            world.map_seed_x, unit_idx, static_cast<char>(builder_res), multi);
        } else {
            inspect_bldg(static_cast<u8>(slot), &dirty, static_cast<i16>(unit_idx), x, world.map_seed_x, multi);
        }
    } else {
        qidx = ui_.hud().view_build_slots[build_slot];
        q = &world.build_queue[qidx];
        bldg_id = q->bldg_id;
        nitems = 0;
        if (bldg_id != 0) {
            menu_items[nitems] = "Suspend";
            menu_codes[nitems] = 1;
            nitems++;
        }
        if (multi != 0) {
            menu_items[nitems] = "Change party";
            menu_codes[nitems] = 2;
            nitems++;
        }
        menu_items[nitems] = "Done";
        menu_codes[nitems] = 3;
        nitems++;

        done_loop = 0;
        do {
            u8 ureg = world.units[unit_idx].region_idx;
            q = &world.build_queue[ui_.hud().view_build_slots[build_slot]];
            pct = 100 - static_cast<int>((static_cast<u32>(q->work_rem) * 100U) / static_cast<u32>(q->work_total));

            if (bldg_id == 0) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("Clearing of land: %d%% complete. Owned by %s. Active party is %s the %s.",
                                                  pct,
                                                  build_menu_fit_text(owner_buf, world.regions[q->region_idx]->name,
                                                                      ui_.assets().font, 74, 2),
                                                  build_menu_fit_text(active_buf, world.regions[ureg]->name,
                                                                      ui_.assets().font, 74, 3),
                                                  ui_.engine().economy().region_class_name(ureg)));
            } else {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: %d%% complete. Owned by %s. Active party is %s the %s.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  pct,
                                                  build_menu_fit_text(owner_buf, world.regions[q->region_idx]->name,
                                                                      ui_.assets().font, 95, 2),
                                                  build_menu_fit_text(active_buf, world.regions[ureg]->name,
                                                                      ui_.assets().font, 95, 3),
                                                  ui_.engine().economy().region_class_name(ureg)));
            }

            ui_.hud().menu_gold_reg = ureg;
            choice = menu_run_paged_0(ui_.legacy_app(), menu_items, nitems, msg_buf);
            ui_.hud().menu_gold_reg = 0xFF;
            if (choice != 0) {
                choice = menu_codes[choice - 1];
            }

            if (choice == 1) {
                confirm_items[0] = menu_items[0];
                confirm_items[1] = "No";
                choice = menu_run_paged_0(ui_.legacy_app(), confirm_items, 2,
                                          ui_.assets().fmt_temp("Construction of %s will be permanently suspended. Are you sure?",
                                                                ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name)));
                if (choice == 1) {
                    ui_.engine().construction().cancel_build(ui_.hud().view_build_slots[build_slot]);
                }
                done_loop = 1;
            } else if (choice == 2) {
                builder_res = static_cast<i8>(build_menu_choose_party(
                    ui_.legacy_app(), static_cast<i16>(world.map_seed_y + static_cast<int>(slot) - 2),
                    world.map_seed_x, &unit_idx));
                if (builder_res == -1) {
                    done_loop = 1;
                }
            } else if (choice == 3 || choice == 0) {
                done_loop = 1;
            }
        } while (done_loop == 0);
    }

    if (dirty != 0) {
        render3d_redraw_minimap(ui_.legacy_app());
    }
    menu_redraw_world(ui_.legacy_app());
    view_refresh_panels(ui_.legacy_app());
}

i16 InspectorPanel::arena_bonus_pct()
{
    u8 reg = ui_.engine().kingdom().find_player_region();
    if (reg == 0xFF) {
        return 0;
    }
    u8 rank = ui_.engine().world().regions[reg]->castle_rank;
    if (rank < 5) {
        return 20;
    }
    return static_cast<i16>(static_cast<int>(rank) * 4 + 20);
}

void InspectorPanel::inspect_bldg(u8 slot, u8 *dirty_ptr, i16 unit_idx,
                                  i16 map_x, i16 map_y, u8 multi)
{
    const char *confirm_items[2];
    u8 menu_codes[10];
    i16 x;
    i16 food_val;
    u16 house_val;
    u8 choice;
    u16 action_cost = 0;
    u16 salvage_val;
    u8 bldg_id;
    u8 active_reg;
    u8 owner_reg;
    u16 tile_idx;
    u8 train_lvl;
    u8 info_mode = 0;
    char owner_buf[80];
    char active_buf[80];
    char msg_buf[400];
    const char *menu_items[10];
    i16 income_val;
    i16 nitems;
    TileDef *td;
    u8 grp;
    u8 tier;
    u8 cls;
    u8 b;
    i16 sight;
    int abs_inc;
    u8 next_id;
    i32 gold_avail;
    u16 u_idx;

    WorldState &world = ui_.engine().world_mut();
    x = static_cast<i16>(world.map_seed_y + static_cast<int>(slot) - 2);
    bldg_id = build_menu_find_bldg_origin(ui_.legacy_app(), &x);
    tile_idx = ui_.engine().kingdom().tile_obj(x, world.map_seed_x);
    u_idx = static_cast<u16>(unit_idx);
    msg_buf[0] = '\0';

    for (;;) {
        active_reg = world.units[u_idx].region_idx;
        td = &world.tile_defs[tile_idx];

        if (info_mode == 0) {
            if (td->region_idx == 0xFF) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Active party is %s the %s.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  build_menu_fit_text(owner_buf, world.regions[active_reg]->name,
                                                                      ui_.assets().font, 85, 3),
                                                  ui_.engine().economy().region_class_name(active_reg)));
            } else if (kBldgDefs[bldg_id].durability == 'd') {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Owned by %s. Active party is %s the %s.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  build_menu_fit_text(owner_buf, world.regions[td->region_idx]->name,
                                                                      ui_.assets().font, 70, 2),
                                                  build_menu_fit_text(active_buf, world.regions[active_reg]->name,
                                                                      ui_.assets().font, 70, 3),
                                                  ui_.engine().economy().region_class_name(active_reg)));
            } else {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s (%d/%d): Owned by %s. Active party is %s the %s.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(build_menu_scale_eighth(td->condition, kBldgDefs[bldg_id].durability)),
                                                  static_cast<int>(kBldgDefs[bldg_id].durability),
                                                  build_menu_fit_text(owner_buf, world.regions[td->region_idx]->name,
                                                                      ui_.assets().font, 70, 2),
                                                  build_menu_fit_text(active_buf, world.regions[active_reg]->name,
                                                                      ui_.assets().font, 70, 3),
                                                  ui_.engine().economy().region_class_name(active_reg)));
            }
        } else {
            if (td->region_idx == 0xFF) {
                food_val = 0;
                income_val = 0;
                house_val = 0;
            } else {
                food_val = ui_.engine().economy().calc_bldg_food(bldg_id, td->region_idx, td->x, td->y);
                income_val = ui_.engine().economy().calc_bldg_income(bldg_id, td->region_idx, td->x, td->y);
                house_val = static_cast<u16>(kBldgDefs[bldg_id].housing);
            }

            grp = kBldgDefs[bldg_id].group_id;
            tier = kBldgDefs[bldg_id].tier;

            if (grp == 0x06) {
                train_lvl = s_train_max_lvl[tier - 1];
                cls = static_cast<u8>(world.regions[active_reg]->char_class);
                if (cls == 4) {
                    if (train_lvl > 12) train_lvl = 12;
                } else if (cls == 5) {
                    if (train_lvl > 10) train_lvl = 10;
                } else if (cls == 6) {
                    if (train_lvl > 8) train_lvl = 8;
                }
                AssetStore::sprintf(msg_buf,
                                    "%s: Costs %d gold and provides training to level %d.",
                                    ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                    static_cast<int>(-income_val), static_cast<int>(train_lvl));
            } else if (grp == 0x01) {
                if (tier == 1) {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: Costs %d gold of income. Replaces broken weapons.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      static_cast<int>(-income_val)));
                } else {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: Costs %d gold of income. Forges +%d weapons.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      static_cast<int>(-income_val), static_cast<int>(tier) - 1));
                }
            } else if (grp == 0x1D) {
                if (tier == 1) {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: Costs %d gold of income. Improves armor.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      static_cast<int>(-income_val)));
                }
            } else if (grp == 0x0D) {
                if (tier == 1) {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: Costs %d gold of income. Replaces broken bows.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      static_cast<int>(-income_val)));
                } else {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: Costs %d gold of income. Creates +%d bow and arrows.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      static_cast<int>(-income_val), static_cast<int>(tier) - 1));
                }
            } else if (grp == 0x0E) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Increases unit size of five units by %d.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val), static_cast<int>(tier)));
            } else if (grp == 0x0F) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Increases building speed by %d0%%.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val), static_cast<int>(tier)));
            } else if (grp == 0x17) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Enhances training by %d%%.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val), static_cast<int>(arena_bonus_pct())));
            } else if (grp == 0x10) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Produces +%d rings of protection.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val), static_cast<int>(tier)));
            } else if (grp == 0x11) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Produces mirrors for medusae combat. Increases tower range by 5.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val)));
            } else if (grp == 0x12) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Attracts new units to this location.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val)));
            } else if (grp == 0x13) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Provides %u units of gold storage.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val), static_cast<unsigned>(kBldgDefs[bldg_id].storage_cap)));
            } else if (grp == 0x14) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Claim trees automatically.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val)));
            } else if (grp == 0x15) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold. Repairs buildings at season changes.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val)));
            } else if (grp == 0x16) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Trades %d food for gold. Total trade is %d food.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(kBldgDefs[bldg_id].food_or_trade),
                                                  static_cast<int>(world.regions[active_reg]->max_trade)));
            } else if (grp == 0x04) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Creates %d gold of income, and accesses %d%% of the market fund.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(income_val),
                                                  static_cast<int>(build_menu_get_fund_pct(ui_.legacy_app(), td->region_idx))));
            } else if (grp == 0x02) {
                sight = ui_.engine().orders().bldg_sight_radius(static_cast<i16>(tile_idx));
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold of income and provides visibility of %d squares n/s, %d squares e/w.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val),
                                                  static_cast<int>(ui_.engine().orders().bldg_sight_radius(static_cast<i16>(tile_idx))),
                                                  static_cast<int>(sight) * 2));
            } else if (grp == 0x05) {
                std::strcpy(msg_buf,
                            ui_.assets().fmt_temp("%s: Costs %d gold of income and provides storage for %u food.",
                                                  ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                  static_cast<int>(-income_val), static_cast<unsigned>(kBldgDefs[bldg_id].storage_cap)));
            } else if (grp == 0x00 || grp == 0x08) {
                b = build_menu_is_plural_people(static_cast<i16>(house_val));
                if (kBldgDefs[bldg_id].storage_cap == 0) {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: Provides housing for %d %s.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      static_cast<int>(house_val), s_people_word[b]));
                } else {
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: Provides housing for %d %s and storage for %d food.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      static_cast<int>(house_val), s_people_word[b],
                                                      static_cast<int>(kBldgDefs[bldg_id].storage_cap)));
                }
            } else {
                abs_inc = (income_val < 0) ? static_cast<int>(-income_val) : static_cast<int>(income_val);
                if (grp == 0x09) {
                    b = build_menu_is_plural_people(food_val);
                    std::strcpy(msg_buf,
                                ui_.assets().fmt_temp("%s: %s %d gold. Feeds %d %s.",
                                                      ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                      build_menu_income_label(income_val),
                                                      abs_inc, static_cast<int>(food_val), s_people_word[b]));
                } else if (food_val != 0 || income_val != 0 || house_val != 0) {
                    if (food_val == 0) {
                        if (house_val == 0) {
                            std::strcpy(msg_buf,
                                        ui_.assets().fmt_temp("%s: %s %d gold.",
                                                              ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                              build_menu_income_label(income_val),
                                                              abs_inc));
                        } else {
                            b = build_menu_is_plural_people(static_cast<i16>(house_val));
                            std::strcpy(msg_buf,
                                        ui_.assets().fmt_temp("%s: %s %d gold. Provides housing for %d %s.",
                                                              ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                              build_menu_income_label(income_val),
                                                              abs_inc, static_cast<int>(house_val), s_people_word[b]));
                        }
                    } else if (house_val == 0) {
                        b = build_menu_is_plural_people(food_val);
                        std::strcpy(msg_buf,
                                    ui_.assets().fmt_temp("%s: %s %d gold. Feeds %d %s.",
                                                          ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                          build_menu_income_label(income_val),
                                                          abs_inc, static_cast<int>(food_val), s_people_word[b]));
                    } else {
                        u8 bh = build_menu_is_plural_people(static_cast<i16>(house_val));
                        u8 bf = build_menu_is_plural_people(food_val);
                        std::strcpy(msg_buf,
                                    ui_.assets().fmt_temp("%s: %s %d gold. provides housing for %d %s and feeds %d %s.",
                                                          ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                          build_menu_income_label(income_val),
                                                          abs_inc,
                                                          static_cast<int>(house_val), s_people_word[bh],
                                                          static_cast<int>(food_val), s_people_word[bf]));
                    }
                }
            }
        }

        nitems = 0;
        salvage_val = static_cast<u16>((static_cast<u16>(kBldgDefs[bldg_id].cost * static_cast<u16>(td->condition))) / 24U + 1U);
        menu_codes[0] = 1;

        if (kBldgDefs[bldg_id].action != nullptr) {
            menu_items[nitems] = kBldgDefs[bldg_id].action;
            nitems++;
        } else if (tile_idx < 0xF8U || kBldgDefs[bldg_id].cost == 0 ||
                   (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) != 0) {
            if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) == 0 || td->region_idx == 0xFF ||
                world.regions[td->region_idx]->side != 0) {
                menu_items[nitems] = "Demolish";
                nitems++;
            }
            salvage_val = 0;
        } else {
            menu_items[nitems] = "Salvage";
            nitems++;
            if (info_mode != 0) {
                std::strcat(msg_buf, ui_.assets().fmt_temp(" Salvage value %d gold.", static_cast<int>(salvage_val)));
            }
        }

        if (build_menu_is_player_region(ui_.legacy_app(), td->region_idx) != 0 && td->condition <= 7) {
            menu_codes[nitems] = 2;
            menu_items[nitems] = "Repair";
            nitems++;
            action_cost = static_cast<u16>(kBldgDefs[bldg_id].cost / 5U + 1U);
            if (info_mode == 0) {
                std::strcat(msg_buf, ui_.assets().fmt_temp(" Repair costs %d gp.", static_cast<int>(action_cost)));
            }
        } else if (build_menu_is_player_region(ui_.legacy_app(), td->region_idx) != 0 &&
                   kBldgDefs[bldg_id].upgrade_delta != 0) {
            menu_codes[nitems] = 3;
            menu_items[nitems] = "Upgrade";
            nitems++;
            next_id = static_cast<u8>(bldg_id + kBldgDefs[bldg_id].upgrade_delta);
            action_cost = kBldgDefs[next_id].cost;
            if (info_mode == 0) {
                std::strcat(msg_buf, ui_.assets().fmt_temp(" Upgrade costs %d gp.", static_cast<int>(action_cost)));
            }
        }

        owner_reg = td->region_idx;
        if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Swamp)) == 0 && owner_reg != 0xFF &&
            world.regions[owner_reg]->side == 0) {
            menu_codes[nitems] = 7;
            menu_items[nitems] = "Information";
            nitems++;
        }

        if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) == 0 && tile_idx >= 0xF8U &&
            world.units[u_idx].region_idx != owner_reg) {
            menu_codes[nitems] = 6;
            menu_items[nitems] = "New Owner";
            nitems++;
        }

        if (multi != 0) {
            menu_codes[nitems] = 4;
            menu_items[nitems] = "Change Party";
            nitems++;
        }

        menu_codes[nitems] = 5;
        menu_items[nitems] = "Done";
        nitems++;

        ui_.hud().menu_gold_reg = active_reg;
        choice = menu_run_paged_0(ui_.legacy_app(), menu_items, nitems, msg_buf);
        ui_.hud().menu_gold_reg = 0xFF;
        if (choice != 0) {
            choice = menu_codes[choice - 1];
        }

        switch (choice) {
        case 0:
        case 5:
            return;

        case 1:
            if (tile_idx >= 0xF8U) {
                confirm_items[0] = menu_items[0];
                confirm_items[1] = "No";
                if (salvage_val != 0) {
                    choice = menu_run_paged_0(ui_.legacy_app(), confirm_items, 2,
                                              ui_.assets().fmt_temp("%s will be salvaged for %d gold. Are you sure?",
                                                                    ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                                    static_cast<int>(salvage_val)));
                } else if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) != 0) {
                    choice = 1;
                } else {
                    choice = menu_run_paged_0(ui_.legacy_app(), confirm_items, 2,
                                              ui_.assets().fmt_temp("Get rid of %s permanently. Are you sure?",
                                                                    kBldgDefs[bldg_id].name));
                }
                if (choice != 1) {
                    return;
                }
            } else {
                action_cost = 0;
            }

            if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) != 0) {
                loot_stronghold(td->region_idx, static_cast<i16>(u_idx));
                ui_.engine().construction().queue_build(0, x, world.map_seed_x, dirty_ptr, world.units[u_idx].region_idx);
                salvage_val = 0;
            } else if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Swamp)) != 0) {
                ui_.engine().construction().start_build(0, x, world.map_seed_x, dirty_ptr, world.units[u_idx].region_idx, 3);
            } else {
                ui_.engine().construction().queue_build(0, x, world.map_seed_x, dirty_ptr, world.units[u_idx].region_idx);
            }

            if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0) {
                ui_.play_music(0x30, 0);
            } else {
                ui_.play_music(0x2F, 0);
            }

            if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Swamp)) != 0) {
                ui_.msg_wait().show_vga(ui_.assets().fmt_temp("%s is being filled.",
                                                              ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name)));
                ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U);
            } else if (salvage_val != 0) {
                Region *regp;
                i32 gold;
                i32 cap;
                ui_.msg_wait().show_vga(ui_.assets().fmt_temp("%s salvaged for %d gold.",
                                                              ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name),
                                                              static_cast<int>(salvage_val)));
                active_reg = world.units[u_idx].region_idx;
                regp = world.regions[active_reg].get();
                gold = regp->gold + static_cast<i32>(salvage_val);
                cap = static_cast<i32>(regp->vault_cap);
                if (gold > cap) {
                    gold = cap;
                }
                regp->gold = gold;
                ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U + 18U);
            } else {
                ui_.msg_wait().show_vga(ui_.assets().fmt_temp("%s is demolished.",
                                                              ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name)));
                ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U);
            }

            if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) != 0) {
                ui_.engine().battle_sim().offscreen_tick_events();
            }
            return;

        case 2:
            gold_avail = build_menu_get_avail_gold(ui_.legacy_app(), world.units[u_idx].region_idx);
            if (gold_avail < static_cast<i32>(action_cost)) {
                ui_.msg_wait().show_vga(ui_.assets().fmt_temp(
                    "%s does not have enough gold.",
                    ui_.engine().units().capitalize_temp(world.regions[world.units[u_idx].region_idx]->name)));
                ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U + 18U);
                return;
            }
            ui_.play_music(0x4D, 0);
            ui_.msg_wait().show_vga(ui_.assets().fmt_temp("%s repaired.",
                                                          ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name)));
            td->condition = 8;
            build_menu_spend_gold(ui_.legacy_app(), world.units[u_idx].region_idx, static_cast<u32>(action_cost));
            b = td->bldg_id;
            if (ui_.assets().bldg_sprites_b[b][1] != nullptr || kBldgDefs[b].wall_flags == 0x10) {
                *dirty_ptr = 1;
            }
            ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U);
            return;

        case 3:
            gold_avail = build_menu_get_avail_gold(ui_.legacy_app(), world.units[u_idx].region_idx);
            if (gold_avail < static_cast<i32>(action_cost)) {
                ui_.msg_wait().show_vga(ui_.assets().fmt_temp(
                    "%s does not have enough gold.",
                    ui_.engine().units().capitalize_temp(world.regions[world.units[u_idx].region_idx]->name)));
                return;
            }
            if (world.build_queue_count >= 50) {
                ui_.msg_wait().show_vga("Too many construction sites.");
                ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U + 18U);
                return;
            }
            ui_.play_music(0x4E, 0);
            ui_.msg_wait().show_vga(ui_.assets().fmt_temp("%s upgraded.",
                                                          ui_.engine().units().capitalize_temp(kBldgDefs[bldg_id].name)));
            next_id = static_cast<u8>(bldg_id + kBldgDefs[bldg_id].upgrade_delta);
            ui_.engine().construction().start_build(next_id, x, world.map_seed_x, dirty_ptr, td->region_idx, 0);
            build_menu_spend_gold(ui_.legacy_app(), world.units[u_idx].region_idx, static_cast<u32>(action_cost));
            *dirty_ptr = 1;
            ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2U);
            return;

        case 4:
            if (static_cast<i8>(build_menu_choose_party(ui_.legacy_app(), map_x, map_y, &u_idx)) == -1) {
                return;
            }
            active_reg = world.units[u_idx].region_idx;
            break;

        case 6:
            td->region_idx = world.units[u_idx].region_idx;
            break;

        case 7:
            info_mode = (info_mode == 0) ? 1 : 0;
            break;

        default:
            break;
        }
    }
}

void InspectorPanel::loot_stronghold(u8 fallen_reg, i16 unit_idx)
{
    char msg_buf[140];
    u8 victor_reg;
    u8 mtype;
    i32 xp_each;
    i32 tax_share;
    i32 gold_total;
    i32 xp_total;
    int count;
    Region *regp;
    i32 cap;
    i32 gold;

    WorldState &world = ui_.engine().world_mut();
    victor_reg = world.units[unit_idx].region_idx;
    if (fallen_reg == 0xFF || victor_reg == 0xFF) {
        return;
    }

    mtype = world.regions[fallen_reg]->unit_type;
    xp_total = static_cast<i32>(kUnitDefs[mtype].xp_value) * 15;
    gold_total = xp_total;

    count = 0;
    for (u16 i = 0; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (ui_.engine().construction().tile_in_view(u->x, u->y) != 0) {
            mtype = u->unit_type;
            if (kUnitDefs[mtype].side == 0) {
                count++;
            }
        }
    }

    if (count > 0) {
        xp_each = xp_total / static_cast<i32>(count) + 1;
        xp_total = xp_each * static_cast<i32>(count);
    } else {
        xp_each = 0;
    }

    ui_.msg_wait().show_vga(AssetStore::sprintf(
        msg_buf,
        "%ld experience obtained. %ld experience given to each unit. %ld gold recovered.",
        static_cast<long>(xp_total), static_cast<long>(xp_each), static_cast<long>(gold_total)));

    tax_share = gold_total / 10;
    regp = world.regions[victor_reg].get();
    gold = regp->gold + (gold_total - tax_share);
    world.common_fund += tax_share;

    cap = static_cast<i32>(regp->vault_cap);
    if (gold > cap) {
        gold = cap;
    }
    regp->gold = gold;

    /* Original 1993 quirk: loop index was initialized to 0 and checked != 0,
     * skipping the per-unit XP award loop. */
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    ui_.msg_wait().wait_ticks(54U);
}

u8 InspectorPanel::bldg_needs_guard(i16 tile_idx)
{
    const WorldState &world = ui_.engine().world();
    const TileDef *td = &world.tile_defs[tile_idx];
    u8 owner = td->region_idx;
    if (owner == 0xFF) {
        return 0;
    }
    if (world.regions[owner]->side != 0) {
        return 0;
    }

    i16 map_x = BattleSim::tile_to_map_x(td->x);
    u16 map_y = static_cast<u16>(td->y);
    u16 flags = 0;
    for (int i = 0; i < 4; i++) {
        flags |= world.map.flags(static_cast<i16>(map_x + i - 2), static_cast<i16>(map_y)) & 0x1000U;
    }
    return (flags == 0) ? 1 : 0;
}

} // namespace stronghold
