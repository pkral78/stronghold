/*
 * src/ovr47.c - Overlay 47: 3D viewport tile/building inspector & stronghold looting
 *
 * Portable flat C11 port of Stronghold (1993) OVR_47.
 */

#include <string.h>
#include "strong.h"
#include "globals.h"
#include "endian.h"
#include "plat_input.h"

#define COMMON_FUND    (g_state_8991)

#define BLDG_FLAGS(id) rd_u16_le(&g_bldg_defs[(u8)(id)].props[5])
#define BLDG_COST(id)  rd_u16_le(&g_bldg_defs[(u8)(id)].props[9])
#define BLDG_STORE(id) rd_u16_le(&g_bldg_defs[(u8)(id)].props[14])

static char *s_people_word[2] = { "person", "people" };
static u8 s_train_max_lvl[3] = { 8, 12, 36 };

void ovr47_debug_info(void)
{
    u8 reg;
    u8 dirty;
    int i;

    dirty = 0;
    for (reg = 0; reg < g_temp_alloc_count; reg++) {
        for (i = 0; i < 10; i++) {
            ovr22_expand_border(reg, &dirty);
        }
    }
    if (dirty != 0) {
        ovr10_redraw_minimap();
    }
}

void ovr47_open_tab(i16 tab)
{
    char *done_item[1];
    char *confirm_items[2];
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
    char *menu_items[10];
    char owner_buf[80];
    char active_buf[80];
    i8 slot;
    u16 tile_idx;
    TileDef *td;
    i16 qidx;
    BuildQueueEntry *q;
    int pct;
    i16 nitems;

    done_item[0] = "Done";
    ovr14_main_menu();
    g_saved_active_party = g_active_party;
    dirty = 0;
    ovr18_draw_msg_frame();

    slot = (i8)tab;
    if (slot > 2) {
        slot = 3;
    }
    if (slot < 0) {
        slot = 0;
    }

    build_slot = 0xFF;
    owner_reg = 0xFF;
    x = (i16)(g_map_seed_y + (int)slot - 2);
    bldg_id = ovr45_find_bldg_origin(&x);
    tile_idx = ovr45_get_tile_obj(x, g_map_seed_x);
    td = &g_tile_defs[tile_idx];
    if (td->region_idx != 0xFF) {
        owner_reg = td->region_idx;
    }

    qidx = g_view_build_slots[(int)slot];
    if (qidx != -1) {
        q = &g_build_queue[qidx];
        if (q->work_total == 0) {
            q->work_total = 1;
        }
        build_slot = (u8)slot;
        owner_reg = q->region_idx;
    }

    if ((BLDG_FLAGS(bldg_id) & 0x0080U) == 0 && td->condition < 3) {
        ovr11_play_music((u8)(ovr17_rand_range(2) + 0x3FU), 0);
    }

    builder_res = (i8)ovr45_find_builder_party(g_map_seed_y, g_map_seed_x,
                                               &unit_idx, &multi, (char)owner_reg);
    if (builder_res == -1) {
        ovr41_refresh_panels();
        return;
    }

    if (builder_res == 0) {
        if (build_slot == 0xFF) {
            if (td->region_idx == 0xFF) {
                if (bldg_id == 0) {
                    water_kind = ovr45_tile_water_class(x, g_map_seed_x);
                } else {
                    water_kind = 0;
                }
                if (water_kind == 2) {
                    strcpy(msg_buf, "Water:");
                } else if (water_kind == 1) {
                    strcpy(msg_buf, "Shore:");
                } else {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s:",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
                }
            } else if (g_bldg_defs[bldg_id].props[20] == 'd') {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Held by %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      g_temp_allocs[td->region_idx]->name));
            } else {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s (%u/%u): Held by %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (unsigned)ovr45_scale_eighth(td->condition, g_bldg_defs[bldg_id].props[20]),
                                      (unsigned)g_bldg_defs[bldg_id].props[20],
                                      g_temp_allocs[td->region_idx]->name));
                if (ovr47_bldg_needs_guard((i16)tile_idx) != 0) {
                    strcat(msg_buf, " Home a unit here to halt damage.");
                }
            }
        } else {
            q = &g_build_queue[g_view_build_slots[build_slot]];
            bldg_id = q->bldg_id;
            pct = 100 - (int)(((u32)q->work_rem * 100U) / (u32)q->work_total);
            strcpy(msg_buf,
                   ovr17_fmt_temp("%s: %d%% complete. Owned by %s.",
                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                  pct,
                                  ovr45_fit_text(owner_buf, g_temp_allocs[q->region_idx]->name,
                                                 g_font, 185, 2)));
        }
        choice = ovr28_run_paged_menu_0(done_item, 1, msg_buf);
        (void)choice;
    } else if (build_slot == 0xFF) {
        if ((BLDG_FLAGS(bldg_id) & 0x0002U) != 0 && tile_idx < 0xF8U) {
            ovr45_excavate_menu(multi, bldg_id, (i16)unit_idx, x, &dirty);
        } else if ((BLDG_FLAGS(bldg_id) & 0x0020U) != 0 && tile_idx < 0xF8U) {
            ovr45_forest_menu(multi, bldg_id, (i16)unit_idx, x, &dirty);
        } else if (bldg_id == 0) {
            ovr45_build_menu((i16)(g_map_seed_y + (int)slot - 2), g_map_seed_x,
                             unit_idx, (char)builder_res, multi);
        } else {
            ovr47_inspect_bldg((u8)slot, &dirty, (i16)unit_idx, x, g_map_seed_x, multi);
        }
    } else {
        qidx = g_view_build_slots[build_slot];
        q = &g_build_queue[qidx];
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
            u8 ureg = g_units[unit_idx].region_idx;
            q = &g_build_queue[g_view_build_slots[build_slot]];
            pct = 100 - (int)(((u32)q->work_rem * 100U) / (u32)q->work_total);

            if (bldg_id == 0) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("Clearing of land: %d%% complete. Owned by %s. Active party is %s the %s.",
                                      pct,
                                      ovr45_fit_text(owner_buf, g_temp_allocs[q->region_idx]->name,
                                                     g_font, 74, 2),
                                      ovr45_fit_text(active_buf, g_temp_allocs[ureg]->name,
                                                     g_font, 74, 3),
                                      ovr22_get_region_class_name(ureg)));
            } else {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: %d%% complete. Owned by %s. Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      pct,
                                      ovr45_fit_text(owner_buf, g_temp_allocs[q->region_idx]->name,
                                                     g_font, 95, 2),
                                      ovr45_fit_text(active_buf, g_temp_allocs[ureg]->name,
                                                     g_font, 95, 3),
                                      ovr22_get_region_class_name(ureg)));
            }

            g_menu_gold_reg = ureg;
            choice = ovr28_run_paged_menu_0(menu_items, nitems, msg_buf);
            g_menu_gold_reg = 0xFF;
            if (choice != 0) {
                choice = menu_codes[choice - 1];
            }

            if (choice == 1) {
                confirm_items[0] = menu_items[0];
                confirm_items[1] = "No";
                choice = ovr28_run_paged_menu_0(confirm_items, 2,
                                                ovr17_fmt_temp("Construction of %s will be permanently suspended. Are you sure?",
                                                               ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
                if (choice == 1) {
                    ovr23_cancel_build(g_view_build_slots[build_slot]);
                }
                done_loop = 1;
            } else if (choice == 2) {
                builder_res = (i8)ovr45_choose_build_party((i16)(g_map_seed_y + (int)slot - 2),
                                                           g_map_seed_x, &unit_idx);
                if (builder_res == -1) {
                    done_loop = 1;
                }
            } else if (choice == 3 || choice == 0) {
                done_loop = 1;
            }
        } while (done_loop == 0);
    }

    if (dirty != 0) {
        ovr10_redraw_minimap();
    }
    ovr28_redraw_world();
    ovr41_refresh_panels();
}

i16 ovr47_arena_bonus_pct(void)
{
    u8 reg;
    u8 rank;

    reg = ovr21_find_player_region();
    if (reg == 0xFF) {
        return 0;
    }
    rank = g_temp_allocs[reg]->castle_rank;
    if (rank < 5) {
        return 20;
    }
    return (i16)((int)rank * 4 + 20);
}

void ovr47_inspect_bldg(u8 slot, u8 *dirty_ptr, i16 unit_idx,
                        i16 map_x, i16 map_y, u8 multi)
{
    char *confirm_items[2];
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
    u8 info_mode;
    char owner_buf[80];
    char active_buf[80];
    char msg_buf[400];
    char *menu_items[10];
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

    info_mode = 0;
    x = (i16)(g_map_seed_y + (int)slot - 2);
    bldg_id = ovr45_find_bldg_origin(&x);
    tile_idx = ovr45_get_tile_obj(x, g_map_seed_x);
    u_idx = (u16)unit_idx;
    msg_buf[0] = '\0';

    for (;;) {
        active_reg = g_units[u_idx].region_idx;
        td = &g_tile_defs[tile_idx];

        if (info_mode == 0) {
            if (td->region_idx == 0xFF) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      ovr45_fit_text(owner_buf, g_temp_allocs[active_reg]->name,
                                                     g_font, 85, 3),
                                      ovr22_get_region_class_name(active_reg)));
            } else if (g_bldg_defs[bldg_id].props[20] == 'd') {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Owned by %s. Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      ovr45_fit_text(owner_buf, g_temp_allocs[td->region_idx]->name,
                                                     g_font, 70, 2),
                                      ovr45_fit_text(active_buf, g_temp_allocs[active_reg]->name,
                                                     g_font, 70, 3),
                                      ovr22_get_region_class_name(active_reg)));
            } else {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s (%d/%d): Owned by %s. Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)ovr45_scale_eighth(td->condition, g_bldg_defs[bldg_id].props[20]),
                                      (int)g_bldg_defs[bldg_id].props[20],
                                      ovr45_fit_text(owner_buf, g_temp_allocs[td->region_idx]->name,
                                                     g_font, 70, 2),
                                      ovr45_fit_text(active_buf, g_temp_allocs[active_reg]->name,
                                                     g_font, 70, 3),
                                      ovr22_get_region_class_name(active_reg)));
            }
        } else {
            if (td->region_idx == 0xFF) {
                food_val = 0;
                income_val = 0;
                house_val = 0;
            } else {
                food_val = ovr22_calc_bldg_food(bldg_id, td->region_idx,
                                                td->x, td->y);
                income_val = ovr22_calc_bldg_income(bldg_id, td->region_idx,
                                                    td->x, td->y);
                house_val = (u16)g_bldg_defs[bldg_id].props[11];
            }

            grp = g_bldg_defs[bldg_id].props[23];
            tier = g_bldg_defs[bldg_id].props[21];

            if (grp == 0x06) {
                train_lvl = s_train_max_lvl[tier - 1];
                cls = (u8)g_temp_allocs[active_reg]->char_class;
                if (cls == 4) {
                    if (train_lvl > 12) train_lvl = 12;
                } else if (cls == 5) {
                    if (train_lvl > 10) train_lvl = 10;
                } else if (cls == 6) {
                    if (train_lvl > 8) train_lvl = 8;
                }
                ovr17_vsprintf_ret(msg_buf,
                                   "%s: Costs %d gold and provides training to level %d.",
                                   ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                   (int)(-income_val), (int)train_lvl);
            } else if (grp == 0x01) {
                if (tier == 1) {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Replaces broken weapons.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          (int)(-income_val)));
                } else {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Forges +%d weapons.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          (int)(-income_val), (int)tier - 1));
                }
            } else if (grp == 0x1D) {
                if (tier == 1) {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Improves armor.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          (int)(-income_val)));
                }
            } else if (grp == 0x0D) {
                if (tier == 1) {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Replaces broken bows.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          (int)(-income_val)));
                } else {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Creates +%d bow and arrows.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          (int)(-income_val), (int)tier - 1));
                }
            } else if (grp == 0x0E) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Increases unit size of five units by %d.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val), (int)tier));
            } else if (grp == 0x0F) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Increases building speed by %d0%%.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val), (int)tier));
            } else if (grp == 0x17) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Enhances training by %d%%.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val), (int)ovr47_arena_bonus_pct()));
            } else if (grp == 0x10) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Produces +%d rings of protection.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val), (int)tier));
            } else if (grp == 0x11) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Produces mirrors for medusae combat. Increases tower range by 5.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val)));
            } else if (grp == 0x12) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Attracts new units to this location.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val)));
            } else if (grp == 0x13) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Provides %u units of gold storage.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val), (unsigned)BLDG_STORE(bldg_id)));
            } else if (grp == 0x14) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Claim trees automatically.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val)));
            } else if (grp == 0x15) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Repairs buildings at season changes.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val)));
            } else if (grp == 0x16) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Trades %d food for gold. Total trade is %d food.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)g_bldg_defs[bldg_id].props[12],
                                      (int)g_temp_allocs[active_reg]->max_trade));
            } else if (grp == 0x04) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Creates %d gold of income, and accesses %d%% of the market fund.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)income_val,
                                      (int)ovr45_get_fund_pct(td->region_idx)));
            } else if (grp == 0x02) {
                sight = ovr34_bldg_sight_radius((i16)tile_idx);
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold of income and provides visibility of %d squares n/s, %d squares e/w.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val),
                                      (int)ovr34_bldg_sight_radius((i16)tile_idx),
                                      (int)sight * 2));
            } else if (grp == 0x05) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold of income and provides storage for %u food.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)(-income_val), (unsigned)BLDG_STORE(bldg_id)));
            } else if (grp == 0x00 || grp == 0x08) {
                b = ovr45_is_plural_people((i16)house_val);
                if (BLDG_STORE(bldg_id) == 0) {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Provides housing for %d %s.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          (int)house_val, s_people_word[b]));
                } else {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Provides housing for %d %s and storage for %d food.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          (int)house_val, s_people_word[b],
                                          (int)BLDG_STORE(bldg_id)));
                }
            } else {
                abs_inc = (income_val < 0) ? (int)(-income_val) : (int)income_val;
                if (grp == 0x09) {
                    b = ovr45_is_plural_people(food_val);
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: %s %d gold. Feeds %d %s.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          ovr45_income_label(income_val),
                                          abs_inc, (int)food_val, s_people_word[b]));
                } else if (food_val != 0 || income_val != 0 || house_val != 0) {
                    if (food_val == 0) {
                        if (house_val == 0) {
                            strcpy(msg_buf,
                                   ovr17_fmt_temp("%s: %s %d gold.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                                  ovr45_income_label(income_val),
                                                  abs_inc));
                        } else {
                            b = ovr45_is_plural_people((i16)house_val);
                            strcpy(msg_buf,
                                   ovr17_fmt_temp("%s: %s %d gold. Provides housing for %d %s.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                                  ovr45_income_label(income_val),
                                                  abs_inc, (int)house_val, s_people_word[b]));
                        }
                    } else if (house_val == 0) {
                        b = ovr45_is_plural_people(food_val);
                        strcpy(msg_buf,
                               ovr17_fmt_temp("%s: %s %d gold. Feeds %d %s.",
                                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                              ovr45_income_label(income_val),
                                              abs_inc, (int)food_val, s_people_word[b]));
                    } else {
                        u8 bh = ovr45_is_plural_people((i16)house_val);
                        u8 bf = ovr45_is_plural_people(food_val);
                        strcpy(msg_buf,
                               ovr17_fmt_temp("%s: %s %d gold. provides housing for %d %s and feeds %d %s.",
                                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                              ovr45_income_label(income_val),
                                              abs_inc,
                                              (int)house_val, s_people_word[bh],
                                              (int)food_val, s_people_word[bf]));
                    }
                }
            }
        }

        nitems = 0;
        salvage_val = (u16)(((u16)(BLDG_COST(bldg_id) * (u16)td->condition)) / 24U + 1U);
        menu_codes[0] = 1;

        if (g_bldg_defs[bldg_id].action != NULL) {
            menu_items[nitems] = g_bldg_defs[bldg_id].action;
            nitems++;
        } else if (tile_idx < 0xF8U || BLDG_COST(bldg_id) == 0 ||
                   (BLDG_FLAGS(bldg_id) & 0x0004U) != 0) {
            if ((BLDG_FLAGS(bldg_id) & 0x0004U) == 0 || td->region_idx == 0xFF ||
                g_temp_allocs[td->region_idx]->side != 0) {
                menu_items[nitems] = "Demolish";
                nitems++;
            }
            salvage_val = 0;
        } else {
            menu_items[nitems] = "Salvage";
            nitems++;
            if (info_mode != 0) {
                strcat(msg_buf, ovr17_fmt_temp(" Salvage value %d gold.", (int)salvage_val));
            }
        }

        if (ovr45_is_player_region(td->region_idx) != 0 && td->condition <= 7) {
            menu_codes[nitems] = 2;
            menu_items[nitems] = "Repair";
            nitems++;
            action_cost = (u16)(BLDG_COST(bldg_id) / 5U + 1U);
            if (info_mode == 0) {
                strcat(msg_buf, ovr17_fmt_temp(" Repair costs %d gp.", (int)action_cost));
            }
        } else if (ovr45_is_player_region(td->region_idx) != 0 &&
                   g_bldg_defs[bldg_id].props[16] != 0) {
            menu_codes[nitems] = 3;
            menu_items[nitems] = "Upgrade";
            nitems++;
            next_id = (u8)(bldg_id + g_bldg_defs[bldg_id].props[16]);
            action_cost = BLDG_COST(next_id);
            if (info_mode == 0) {
                strcat(msg_buf, ovr17_fmt_temp(" Upgrade costs %d gp.", (int)action_cost));
            }
        }

        owner_reg = td->region_idx;
        if ((BLDG_FLAGS(bldg_id) & 0x0400U) == 0 && owner_reg != 0xFF &&
            g_temp_allocs[owner_reg]->side == 0) {
            menu_codes[nitems] = 7;
            menu_items[nitems] = "Information";
            nitems++;
        }

        if ((BLDG_FLAGS(bldg_id) & 0x0004U) == 0 && tile_idx >= 0xF8U &&
            g_units[u_idx].region_idx != owner_reg) {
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

        g_menu_gold_reg = active_reg;
        choice = ovr28_run_paged_menu_0(menu_items, nitems, msg_buf);
        g_menu_gold_reg = 0xFF;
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
                    choice = ovr28_run_paged_menu_0(confirm_items, 2,
                                                    ovr17_fmt_temp("%s will be salvaged for %d gold. Are you sure?",
                                                                   ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                                                   (int)salvage_val));
                } else if ((BLDG_FLAGS(bldg_id) & 0x0004U) != 0) {
                    choice = 1;
                } else {
                    choice = ovr28_run_paged_menu_0(confirm_items, 2,
                                                    ovr17_fmt_temp("Get rid of %s permanently. Are you sure?",
                                                                   g_bldg_defs[bldg_id].name));
                }
                if (choice != 1) {
                    return;
                }
            } else {
                action_cost = 0;
            }

            if ((BLDG_FLAGS(bldg_id) & 0x0004U) != 0) {
                ovr47_loot_stronghold(td->region_idx, (i16)u_idx);
                ovr23_queue_build(0, x, g_map_seed_x, dirty_ptr, g_units[u_idx].region_idx);
                salvage_val = 0;
            } else if ((BLDG_FLAGS(bldg_id) & 0x0400U) != 0) {
                ovr23_start_build(0, x, g_map_seed_x, dirty_ptr, g_units[u_idx].region_idx, 3);
            } else {
                ovr23_queue_build(0, x, g_map_seed_x, dirty_ptr, g_units[u_idx].region_idx);
            }

            if ((BLDG_FLAGS(bldg_id) & 0x0020U) != 0) {
                ovr11_play_music(0x30, 0);
            } else {
                ovr11_play_music(0x2F, 0);
            }

            if ((BLDG_FLAGS(bldg_id) & 0x0400U) != 0) {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s is being filled.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
                ovr02_wait_ticks((u32)g_msg_delay * 2U);
            } else if (salvage_val != 0) {
                Region *regp;
                i32 gold;
                i32 cap;
                ovr02_show_msg_vga(ovr17_fmt_temp("%s salvaged for %d gold.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                                  (int)salvage_val));
                active_reg = g_units[u_idx].region_idx;
                regp = g_temp_allocs[active_reg];
                gold = regp->gold + (i32)salvage_val;
                cap = (i32)regp->vault_cap;
                if (gold > cap) {
                    gold = cap;
                }
                regp->gold = gold;
                ovr02_wait_ticks((u32)g_msg_delay * 2U + 18U);
            } else {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s is demolished.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
                ovr02_wait_ticks((u32)g_msg_delay * 2U);
            }

            if ((BLDG_FLAGS(bldg_id) & 0x0004U) != 0) {
                ovr24_tick_events();
            }
            return;

        case 2:
            gold_avail = ovr45_get_avail_gold(g_units[u_idx].region_idx);
            if (gold_avail < (i32)action_cost) {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s does not have enough gold.",
                                                  ovr15_capitalize_temp(g_temp_allocs[g_units[u_idx].region_idx]->name)));
                ovr02_wait_ticks((u32)g_msg_delay * 2U + 18U);
                return;
            }
            ovr11_play_music(0x4D, 0);
            ovr02_show_msg_vga(ovr17_fmt_temp("%s repaired.",
                                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
            td->condition = 8;
            ovr45_spend_gold(g_units[u_idx].region_idx, (u32)action_cost);
            b = td->bldg_id;
            if (g_bldg_sprites_b[b][1] != NULL || g_bldg_defs[b].props[2] == 0x10) {
                *dirty_ptr = 1;
            }
            ovr02_wait_ticks((u32)g_msg_delay * 2U);
            return;

        case 3:
            gold_avail = ovr45_get_avail_gold(g_units[u_idx].region_idx);
            if (gold_avail < (i32)action_cost) {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s does not have enough gold.",
                                                  ovr15_capitalize_temp(g_temp_allocs[g_units[u_idx].region_idx]->name)));
                return;
            }
            if (g_world_flag_91df >= 50) {
                ovr02_show_msg_vga("Too many construction sites.");
                ovr02_wait_ticks((u32)g_msg_delay * 2U + 18U);
                return;
            }
            ovr11_play_music(0x4E, 0);
            ovr02_show_msg_vga(ovr17_fmt_temp("%s upgraded.",
                                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
            next_id = (u8)(bldg_id + g_bldg_defs[bldg_id].props[16]);
            ovr23_start_build(next_id, x, g_map_seed_x, dirty_ptr, td->region_idx, 0);
            ovr45_spend_gold(g_units[u_idx].region_idx, (u32)action_cost);
            *dirty_ptr = 1;
            ovr02_wait_ticks((u32)g_msg_delay * 2U);
            return;

        case 4:
            if ((i8)ovr45_choose_build_party(map_x, map_y, &u_idx) == -1) {
                return;
            }
            active_reg = g_units[u_idx].region_idx;
            break;

        case 6:
            td->region_idx = g_units[u_idx].region_idx;
            break;

        case 7:
            info_mode = (info_mode == 0) ? 1 : 0;
            break;

        default:
            break;
        }
    }
}

void ovr47_loot_stronghold(u8 fallen_reg, i16 unit_idx)
{
    char msg_buf[140];
    u8 victor_reg;
    u8 mtype;
    i32 xp_each;
    i32 tax_share;
    i32 gold_total;
    i32 xp_total;
    int count;
    u16 i;
    Unit *u;
    Region *regp;
    i32 cap;
    i32 gold;

    victor_reg = g_units[unit_idx].region_idx;
    if (fallen_reg == 0xFF || victor_reg == 0xFF) {
        return;
    }

    mtype = g_temp_allocs[fallen_reg]->unit_type;
    xp_total = (i32)rd_i16_le(&g_unit_defs[mtype].extra[0x1C]) * 15;
    gold_total = xp_total;

    count = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = &g_units[i];
        if (ovr23_tile_in_view(u->x, u->y) != 0) {
            mtype = u->unit_type;
            if (g_unit_defs[mtype].stats[0] == 0) {
                count++;
            }
        }
    }

    if (count > 0) {
        xp_each = xp_total / (i32)count + 1;
        xp_total = xp_each * (i32)count;
    } else {
        xp_each = 0;
    }

    ovr02_show_msg_vga(ovr17_vsprintf_ret(msg_buf,
                                          "%ld experience obtained. %ld experience given to each unit. %ld gold recovered.",
                                          (long)xp_total, (long)xp_each, (long)gold_total));

    tax_share = gold_total / 10;
    regp = g_temp_allocs[victor_reg];
    gold = regp->gold + (gold_total - tax_share);
    COMMON_FUND += tax_share;

    cap = (i32)regp->vault_cap;
    if (gold > cap) {
        gold = cap;
    }
    regp->gold = gold;

    /* Original 1993 quirk: loop index was initialized to 0 and checked != 0,
     * skipping the per-unit XP award loop. */
    g_msg_start_tick = plat_ticks();
    ovr02_wait_ticks(54U);
}

u8 ovr47_bldg_needs_guard(i16 tile_idx)
{
    TileDef *td;
    u8 owner;
    i16 map_x;
    u16 map_y;
    u16 flags;
    int i;

    td = &g_tile_defs[tile_idx];
    owner = td->region_idx;
    if (owner == 0xFF) {
        return 0;
    }
    if (g_temp_allocs[owner]->side != 0) {
        return 0;
    }

    map_x = ovr24_tile_to_map_x(td->x);
    map_y = (u16)td->y;
    flags = 0;
    for (i = 0; i < 4; i++) {
        flags |= g_map_flags[(u32)map_y * 148U + (u32)(map_x + i - 2)] & 0x1000U;
    }
    return (flags == 0) ? 1 : 0;
}
