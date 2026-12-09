/*
 * src/ovr47.c - Overlay 47: 3D viewport tile/building inspector & stronghold looting
 *
 * Reconstructed from STRONG.EXE OVR_47 (12,142 bytes, 6 functions).
 * Compiled with Borland C++ 3.1 (-ml -2 -Y -G).
 */

#include <string.h>
#include "strong.h"
#include "globals.h"

#define TILE_PTR(idx)  ((byte far *)g_tile_defs + (word)(idx) * 9U)
#define UNIT_PTR(idx)  ((byte far *)g_units + (word)(idx) * 0x37U)
#define REG_PTR(idx)   ((byte far *)g_temp_allocs[(byte)(idx)])
#define BLDG_FLAGS(id) (*(word far *)&g_bldg_defs[(byte)(id)].props[5])
#define BLDG_COST(id)  (*(word far *)&g_bldg_defs[(byte)(id)].props[9])
#define BLDG_STORE(id) (*(word far *)&g_bldg_defs[(byte)(id)].props[14])
#define COMMON_FUND    (*(long far *)&g_state_8991)

static char far *s_people_word[2] = { "person", "people" };
static byte s_train_max_lvl[3] = { 8, 12, 36 };

/* -------------------------------------------------------------------------
 * ovr47_debug_info @ 7984:0000 (thunk 01)
 * Expand borders 10 times for every region and redraw minimap if changed.
 * ------------------------------------------------------------------------- */
void far ovr47_debug_info(void)
{
    byte reg;
    byte dirty;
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

/* -------------------------------------------------------------------------
 * ovr47_open_tab @ 7984:004b (thunk 00)
 * Handle clicking one of the 4 building/tile slots (0..3) in the 3D view.
 * ------------------------------------------------------------------------- */
void far ovr47_open_tab(int tab)
{
    char far *done_item[1];
    char far *confirm_items[2];
    byte menu_codes[10];
    int x;
    byte choice;
    signed char builder_res;
    byte bldg_id;
    byte dirty;
    word unit_idx;
    byte build_slot;
    byte multi;
    byte done_loop;
    byte owner_reg;
    byte water_kind;
    char msg_buf[513];
    char far *menu_items[10];
    char owner_buf[80];
    char active_buf[80];
    signed char slot;
    word tile_idx;
    byte far *td;
    int qidx;
    BuildQueueEntry far *q;
    int pct;
    int nitems;

    done_item[0] = "Done";
    ovr14_main_menu();
    g_saved_active_party = g_active_party;
    dirty = 0;
    ovr18_draw_msg_frame();

    slot = (signed char)tab;
    if (slot > 2) {
        slot = 3;
    }
    if (slot < 0) {
        slot = 0;
    }

    build_slot = 0xFF;
    owner_reg = 0xFF;
    x = g_map_seed_y + (int)slot - 2;
    bldg_id = ovr45_find_bldg_origin(&x);
    tile_idx = ovr45_get_tile_obj(x, g_map_seed_x);
    td = TILE_PTR(tile_idx);
    if (td[2] != 0xFF) {
        owner_reg = td[2];
    }

    qidx = g_view_build_slots[(int)slot];
    if (qidx != -1) {
        q = &g_build_queue[qidx];
        if (q->pad_0a[2] == 0) {
            q->pad_0a[2] = 1;
        }
        build_slot = (byte)slot;
        owner_reg = q->region_idx;
    }

    if ((BLDG_FLAGS(bldg_id) & 0x0080U) == 0 && td[1] < 3) {
        ovr11_play_music((byte)(ovr17_rand_range(2) + 0x3F), 0);
    }

    builder_res = (signed char)ovr45_find_builder_party(g_map_seed_y, g_map_seed_x,
                                                        &unit_idx, &multi, (char)owner_reg);
    if (builder_res == -1) {
        ovr41_refresh_panels();
        return;
    }

    if (builder_res == 0) {
        if (build_slot == 0xFF) {
            if (td[2] == 0xFF) {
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
                                      (char far *)REG_PTR(td[2])));
            } else {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s (%u/%u): Held by %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (word)ovr45_scale_eighth(td[1], g_bldg_defs[bldg_id].props[20]),
                                      (word)g_bldg_defs[bldg_id].props[20],
                                      (char far *)REG_PTR(td[2])));
                if (ovr47_bldg_needs_guard((int)tile_idx) != 0) {
                    strcat(msg_buf, " Home a unit here to halt damage.");
                }
            }
        } else {
            q = &g_build_queue[g_view_build_slots[build_slot]];
            bldg_id = q->bldg_id;
            pct = 100 - (int)(((word)q->pad_0a[1] * 100U) / (word)q->pad_0a[2]);
            strcpy(msg_buf,
                   ovr17_fmt_temp("%s: %d%% complete. Owned by %s.",
                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                  pct,
                                  ovr45_fit_text(owner_buf, (char far *)REG_PTR(q->region_idx),
                                                 g_font, 185, 2)));
        }
        choice = ovr28_run_paged_menu_0(done_item, 1, msg_buf);
        (void)choice;
    } else if (build_slot == 0xFF) {
        if ((BLDG_FLAGS(bldg_id) & 0x0002U) != 0 && tile_idx < 0xF8U) {
            ovr45_excavate_menu(multi, bldg_id, (int)unit_idx, x, &dirty);
        } else if ((BLDG_FLAGS(bldg_id) & 0x0020U) != 0 && tile_idx < 0xF8U) {
            ovr45_forest_menu(multi, bldg_id, (int)unit_idx, x, &dirty);
        } else if (bldg_id == 0) {
            ovr45_build_menu(g_map_seed_y + (int)slot - 2, g_map_seed_x,
                             unit_idx, (char)builder_res, multi);
        } else {
            ovr47_inspect_bldg((byte)slot, &dirty, (int)unit_idx, x, g_map_seed_x, multi);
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
            byte ureg = UNIT_PTR(unit_idx)[0x1A];
            q = &g_build_queue[g_view_build_slots[build_slot]];
            pct = 100 - (int)(((word)q->pad_0a[1] * 100U) / (word)q->pad_0a[2]);

            if (bldg_id == 0) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("Clearing of land: %d%% complete. Owned by %s. Active party is %s the %s.",
                                      pct,
                                      ovr45_fit_text(owner_buf, (char far *)REG_PTR(q->region_idx),
                                                     g_font, 74, 2),
                                      ovr45_fit_text(active_buf, (char far *)REG_PTR(ureg),
                                                     g_font, 74, 3),
                                      ovr22_get_region_class_name(ureg)));
            } else {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: %d%% complete. Owned by %s. Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      pct,
                                      ovr45_fit_text(owner_buf, (char far *)REG_PTR(q->region_idx),
                                                     g_font, 95, 2),
                                      ovr45_fit_text(active_buf, (char far *)REG_PTR(ureg),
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
                builder_res = (signed char)ovr45_choose_build_party(g_map_seed_y + (int)slot - 2,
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

/* -------------------------------------------------------------------------
 * ovr47_arena_bonus_pct @ 7984:0b40 (thunk 05)
 * Arena training bonus percentage based on the player's castle rank.
 * ------------------------------------------------------------------------- */
int far ovr47_arena_bonus_pct(void)
{
    byte reg;
    byte rank;

    reg = ovr21_find_player_region();
    if (reg == 0xFF) {
        return 0;
    }
    rank = REG_PTR(reg)[0x86];
    if (rank < 5) {
        return 20;
    }
    return (int)rank * 4 + 20;
}

/* -------------------------------------------------------------------------
 * ovr47_inspect_bldg @ 7984:0b9c (thunk 02)
 * Interactive building inspector: info view, salvage/demolish/fill,
 * repair, upgrade, change owner, change active party.
 * ------------------------------------------------------------------------- */
void far ovr47_inspect_bldg(byte slot, byte far *dirty_ptr, int unit_idx,
                            int map_x, int map_y, byte multi)
{
    char far *confirm_items[2];
    byte menu_codes[10];
    int x;
    int food_val;
    word house_val;
    byte choice;
    word action_cost;
    word salvage_val;
    byte bldg_id;
    byte active_reg;
    byte owner_reg;
    word tile_idx;
    byte train_lvl;
    byte info_mode;
    char owner_buf[80];
    char active_buf[80];
    char msg_buf[400];
    char far *menu_items[10];
    int income_val;
    int nitems;
    byte far *td;
    byte grp;
    byte tier;
    byte cls;
    byte b;
    int sight;
    int abs_inc;
    byte next_id;
    long gold_avail;
    word u_idx;

    info_mode = 0;
    x = g_map_seed_y + (int)slot - 2;
    bldg_id = ovr45_find_bldg_origin(&x);
    tile_idx = ovr45_get_tile_obj(x, g_map_seed_x);
    u_idx = (word)unit_idx;

    for (;;) {
        active_reg = UNIT_PTR(u_idx)[0x1A];
        td = TILE_PTR(tile_idx);

        if (info_mode == 0) {
            if (td[2] == 0xFF) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      ovr45_fit_text(owner_buf, (char far *)REG_PTR(active_reg),
                                                     g_font, 85, 3),
                                      ovr22_get_region_class_name(active_reg)));
            } else if (g_bldg_defs[bldg_id].props[20] == 'd') {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Owned by %s. Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      ovr45_fit_text(owner_buf, (char far *)REG_PTR(td[2]),
                                                     g_font, 70, 2),
                                      ovr45_fit_text(active_buf, (char far *)REG_PTR(active_reg),
                                                     g_font, 70, 3),
                                      ovr22_get_region_class_name(active_reg)));
            } else {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s (%d/%d): Owned by %s. Active party is %s the %s.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)ovr45_scale_eighth(td[1], g_bldg_defs[bldg_id].props[20]),
                                      (int)g_bldg_defs[bldg_id].props[20],
                                      ovr45_fit_text(owner_buf, (char far *)REG_PTR(td[2]),
                                                     g_font, 70, 2),
                                      ovr45_fit_text(active_buf, (char far *)REG_PTR(active_reg),
                                                     g_font, 70, 3),
                                      ovr22_get_region_class_name(active_reg)));
            }
        } else {
            if (td[2] == 0xFF) {
                food_val = 0;
                income_val = 0;
                house_val = 0;
            } else {
                food_val = ovr22_calc_bldg_food(bldg_id, td[2],
                                                *(int far *)(td + 4), *(int far *)(td + 6));
                income_val = ovr22_calc_bldg_income(bldg_id, td[2],
                                                    *(int far *)(td + 4), *(int far *)(td + 6));
                house_val = (word)g_bldg_defs[bldg_id].props[11];
            }

            grp = g_bldg_defs[bldg_id].props[23];
            tier = g_bldg_defs[bldg_id].props[21];

            if (grp == 0x06) {
                train_lvl = s_train_max_lvl[tier - 1];
                cls = REG_PTR(active_reg)[0x2F];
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
                                   -income_val, (int)train_lvl);
            } else if (grp == 0x01) {
                if (tier == 1) {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Replaces broken weapons.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          -income_val));
                } else {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Forges +%d weapons.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          -income_val, (int)tier - 1));
                }
            } else if (grp == 0x1D) {
                if (tier == 1) {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Improves armor.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          -income_val, (int)tier));
                } else if (tier == 1) {
                    /* Original 1993 quirk: repeated tier == 1 check */
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Improves armor class by -%d.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          -income_val, (int)tier));
                }
            } else if (grp == 0x0D) {
                if (tier == 1) {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Replaces broken bows.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          -income_val, (int)tier - 1));
                } else {
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: Costs %d gold of income. Creates +%d bow and arrows.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          -income_val, (int)tier - 1));
                }
            } else if (grp == 0x0E) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Increases unit size of five units by %d.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val, (int)tier));
            } else if (grp == 0x0F) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Increases building speed by %d0%%.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val, (int)tier));
            } else if (grp == 0x17) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Enhances training by %d%%.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val, ovr47_arena_bonus_pct()));
            } else if (grp == 0x10) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Produces +%d rings of protection.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val, (int)tier));
            } else if (grp == 0x11) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Produces mirrors for medusae combat. Increases tower range by 5.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val));
            } else if (grp == 0x12) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Attracts new units to this location.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val));
            } else if (grp == 0x13) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Provides %u units of gold storage.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val, BLDG_STORE(bldg_id)));
            } else if (grp == 0x14) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Claim trees automatically.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val));
            } else if (grp == 0x15) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold. Repairs buildings at season changes.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val));
            } else if (grp == 0x16) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Trades %d food for gold. Total trade is %d food.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      (int)g_bldg_defs[bldg_id].props[12],
                                      *(int far *)(REG_PTR(active_reg) + 0xA0)));
            } else if (grp == 0x04) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Creates %d gold of income, and accesses %d%% of the market fund.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      income_val,
                                      ovr45_get_fund_pct(td[2])));
            } else if (grp == 0x02) {
                sight = ovr34_bldg_sight_radius((int)tile_idx);
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold of income and provides visibility of %d squares n/s, %d squares e/w.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val,
                                      ovr34_bldg_sight_radius((int)tile_idx),
                                      sight << 1));
            } else if (grp == 0x05) {
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold of income and provides storage for %u food.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val, BLDG_STORE(bldg_id)));
            } else if (grp == 0x13) {
                /* Original 1993 quirk: duplicate grp == 0x13 branch */
                strcpy(msg_buf,
                       ovr17_fmt_temp("%s: Costs %d gold of income and provides storage for %u gold.",
                                      ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                      -income_val, BLDG_STORE(bldg_id)));
            } else if (grp == 0x00 || grp == 0x08) {
                b = ovr45_is_plural_people((int)house_val);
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
                abs_inc = (income_val < 0) ? -income_val : income_val;
                if (grp == 0x09) {
                    b = ovr45_is_plural_people(food_val);
                    strcpy(msg_buf,
                           ovr17_fmt_temp("%s: %s %d gold. Feeds %d %s.",
                                          ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                          ovr45_income_label(income_val),
                                          abs_inc, food_val, s_people_word[b]));
                } else if (food_val != 0 || income_val != 0 || house_val != 0) {
                    if (food_val == 0) {
                        if (house_val == 0) {
                            strcpy(msg_buf,
                                   ovr17_fmt_temp("%s: %s %d gold.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                                  ovr45_income_label(income_val),
                                                  abs_inc));
                        } else {
                            b = ovr45_is_plural_people((int)house_val);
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
                                              abs_inc, food_val, s_people_word[b]));
                    } else {
                        byte bh = ovr45_is_plural_people((int)house_val);
                        byte bf = ovr45_is_plural_people(food_val);
                        strcpy(msg_buf,
                               ovr17_fmt_temp("%s: %s %d gold. provides housing for %d %s and feeds %d %s.",
                                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                              ovr45_income_label(income_val),
                                              abs_inc,
                                              (int)house_val, s_people_word[bh],
                                              food_val, s_people_word[bf]));
                    }
                }
            }
        }

        nitems = 0;
        salvage_val = (word)(((word)(BLDG_COST(bldg_id) * (word)td[1])) / 24U) + 1U;
        menu_codes[0] = 1;

        if (g_bldg_defs[bldg_id].action != NULL) {
            menu_items[nitems] = g_bldg_defs[bldg_id].action;
            nitems++;
        } else if (tile_idx < 0xF8U || BLDG_COST(bldg_id) == 0 ||
                   (BLDG_FLAGS(bldg_id) & 0x0004U) != 0) {
            if ((BLDG_FLAGS(bldg_id) & 0x0004U) == 0 || td[2] == 0xFF ||
                REG_PTR(td[2])[0x3F] != 0) {
                menu_items[nitems] = "Demolish";
                nitems++;
            }
            salvage_val = 0;
        } else {
            menu_items[nitems] = "Salvage";
            nitems++;
            if (info_mode != 0) {
                strcat(msg_buf, ovr17_fmt_temp(" Salvage value %d gold.", salvage_val));
            }
        }

        if (ovr45_is_player_region(td[2]) != 0 && td[1] <= 7) {
            menu_codes[nitems] = 2;
            menu_items[nitems] = "Repair";
            nitems++;
            action_cost = BLDG_COST(bldg_id) / 5U + 1U;
            if (info_mode == 0) {
                strcat(msg_buf, ovr17_fmt_temp(" Repair costs %d gp.", action_cost));
            }
        } else if (ovr45_is_player_region(td[2]) != 0 &&
                   g_bldg_defs[bldg_id].props[16] != 0) {
            menu_codes[nitems] = 3;
            menu_items[nitems] = "Upgrade";
            nitems++;
            next_id = (byte)(bldg_id + g_bldg_defs[bldg_id].props[16]);
            action_cost = BLDG_COST(next_id);
            if (info_mode == 0) {
                strcat(msg_buf, ovr17_fmt_temp(" Upgrade costs %d gp.", action_cost));
            }
        }

        owner_reg = td[2];
        if ((BLDG_FLAGS(bldg_id) & 0x0400U) == 0 && owner_reg != 0xFF &&
            REG_PTR(owner_reg)[0x3F] == 0) {
            menu_codes[nitems] = 7;
            menu_items[nitems] = "Information";
            nitems++;
        }

        if ((BLDG_FLAGS(bldg_id) & 0x0004U) == 0 && tile_idx >= 0xF8U &&
            UNIT_PTR(u_idx)[0x1A] != owner_reg) {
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
                                                                   salvage_val));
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
                ovr47_loot_stronghold(td[2], (int)u_idx);
                ovr23_queue_build(0, x, g_map_seed_x, dirty_ptr, UNIT_PTR(u_idx)[0x1A]);
                salvage_val = 0;
            } else if ((BLDG_FLAGS(bldg_id) & 0x0400U) != 0) {
                ovr23_start_build(0, x, g_map_seed_x, dirty_ptr, UNIT_PTR(u_idx)[0x1A], 3);
            } else {
                ovr23_queue_build(0, x, g_map_seed_x, dirty_ptr, UNIT_PTR(u_idx)[0x1A]);
            }

            if ((BLDG_FLAGS(bldg_id) & 0x0020U) != 0) {
                ovr11_play_music(0x30, 0);
            } else {
                ovr11_play_music(0x2F, 0);
            }

            if ((BLDG_FLAGS(bldg_id) & 0x0400U) != 0) {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s is being filled.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
                ovr02_wait_ticks((dword)((word)g_msg_delay << 1));
            } else if (salvage_val != 0) {
                byte far *regp;
                ovr02_show_msg_vga(ovr17_fmt_temp("%s salvaged for %d gold.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                                                  salvage_val));
                active_reg = UNIT_PTR(u_idx)[0x1A];
                regp = REG_PTR(active_reg);
                *(long far *)(regp + 0x56) += (long)salvage_val;
                if (*(long far *)(regp + 0x56) > *(long far *)(regp + 0x8A)) {
                    *(long far *)(regp + 0x56) = *(long far *)(regp + 0x8A);
                }
                ovr02_wait_ticks((dword)(((word)g_msg_delay << 1) + 18U));
            } else {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s is demolished.",
                                                  ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
                ovr02_wait_ticks((dword)((word)g_msg_delay << 1));
            }

            if ((BLDG_FLAGS(bldg_id) & 0x0004U) != 0) {
                ovr24_tick_events();
            }
            return;

        case 2:
            gold_avail = ovr45_get_avail_gold(UNIT_PTR(u_idx)[0x1A]);
            if (gold_avail < (long)action_cost) {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s does not have enough gold.",
                                                  ovr15_capitalize_temp((char far *)REG_PTR(UNIT_PTR(u_idx)[0x1A]))));
                ovr02_wait_ticks((dword)(((word)g_msg_delay << 1) + 18U));
                return;
            }
            ovr11_play_music(0x4D, 0);
            ovr02_show_msg_vga(ovr17_fmt_temp("%s repaired.",
                                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
            td[1] = 8;
            ovr45_spend_gold(UNIT_PTR(u_idx)[0x1A], (dword)action_cost);
            b = td[0];
            if (g_bldg_sprites_b[b][1] != NULL || g_bldg_defs[b].props[2] == 0x10) {
                *dirty_ptr = 1;
            }
            ovr02_wait_ticks((dword)((word)g_msg_delay << 1));
            return;

        case 3:
            gold_avail = ovr45_get_avail_gold(UNIT_PTR(u_idx)[0x1A]);
            if (gold_avail < (long)action_cost) {
                ovr02_show_msg_vga(ovr17_fmt_temp("%s does not have enough gold.",
                                                  ovr15_capitalize_temp((char far *)REG_PTR(UNIT_PTR(u_idx)[0x1A]))));
                return;
            }
            if (g_world_flag_91df >= 50) {
                ovr02_show_msg_vga("Too many construction sites.");
                ovr02_wait_ticks((dword)(((word)g_msg_delay << 1) + 18U));
                return;
            }
            ovr11_play_music(0x4E, 0);
            ovr02_show_msg_vga(ovr17_fmt_temp("%s upgraded.",
                                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name)));
            next_id = (byte)(bldg_id + g_bldg_defs[bldg_id].props[16]);
            ovr23_start_build(next_id, x, g_map_seed_x, dirty_ptr, td[2], 0);
            ovr45_spend_gold(UNIT_PTR(u_idx)[0x1A], (dword)action_cost);
            *dirty_ptr = 1;
            ovr02_wait_ticks((dword)((word)g_msg_delay << 1));
            return;

        case 4:
            if ((signed char)ovr45_choose_build_party(map_x, map_y, &u_idx) == -1) {
                return;
            }
            active_reg = UNIT_PTR(u_idx)[0x1A];
            break;

        case 6:
            td[2] = UNIT_PTR(u_idx)[0x1A];
            break;

        case 7:
            info_mode = (byte)(!info_mode);
            break;

        default:
            break;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr47_loot_stronghold @ 7984:2b4c (thunk 03)
 * Award XP and recovered gold when demolishing a fallen stronghold.
 * ------------------------------------------------------------------------- */
void far ovr47_loot_stronghold(byte fallen_reg, int unit_idx)
{
    char msg_buf[140];
    byte victor_reg;
    byte mtype;
    long xp_each;
    long tax_share;
    long gold_total;
    long xp_total;
    int count;
    word i;
    byte far *u;
    byte far *regp;
    long cap;

    victor_reg = UNIT_PTR(unit_idx)[0x1A];
    if (fallen_reg == 0xFF || victor_reg == 0xFF) {
        return;
    }

    mtype = REG_PTR(fallen_reg)[0x3E];
    xp_total = (long)(*(int far *)&g_unit_defs[mtype].extra[0x1C] * 15);
    gold_total = xp_total;

    count = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (ovr23_tile_in_view(*(int far *)u, *(int far *)(u + 2)) != 0) {
            mtype = u[0x0D];
            if (g_unit_defs[mtype].stats[0] == 0) {
                count++;
            }
        }
    }

    xp_each = xp_total / (long)count + 1L;
    xp_total = xp_each * (long)count;

    ovr02_show_msg_vga(ovr17_vsprintf_ret(msg_buf,
                                          "%ld experience obtained. %ld experience given to each unit. %ld gold recovered.",
                                          xp_total, xp_each, gold_total));

    tax_share = gold_total / 10L;
    regp = REG_PTR(victor_reg);
    *(long far *)(regp + 0x56) += (gold_total - tax_share);
    COMMON_FUND += tax_share;

    cap = *(long far *)(regp + 0x8A);
    if (*(long far *)(regp + 0x56) > cap) {
        *(long far *)(regp + 0x56) = cap;
    }

    /* Original 1993 quirk: loop index was initialized to 0 and checked != 0,
     * skipping the per-unit XP award loop. */
    g_msg_start_tick = *g_bios_ticks;
    ovr02_wait_ticks(54UL);
}

/* -------------------------------------------------------------------------
 * ovr47_bldg_needs_guard @ 7984:2e8e (thunk 04)
 * Returns 1 if a player-owned building's 4-tile sector has no friendly guard.
 * ------------------------------------------------------------------------- */
byte far ovr47_bldg_needs_guard(int tile_idx)
{
    byte far *td;
    byte owner;
    int map_x;
    word map_y;
    word flags;
    int i;

    td = TILE_PTR(tile_idx);
    owner = td[2];
    if (owner == 0xFF) {
        return 0;
    }
    if (REG_PTR(owner)[0x3F] != 0) {
        return 0;
    }

    map_x = ovr24_tile_to_map_x(*(int far *)(td + 4));
    map_y = *(word far *)(td + 6);
    flags = 0;
    for (i = 0; i < 4; i++) {
        flags |= *(word far *)((byte far *)g_map_flags + map_y * 0x128U + (word)(map_x + i) * 2U - 4U) & 0x1000U;
    }
    return (byte)(flags == 0);
}
