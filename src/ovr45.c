/*
 * OVR_45: Building placement menus, region gold/funds, terrain queries & text fit
 * Original segment: 736c:0000..2466 (9,319 bytes, 30 functions)
 */
#include <string.h>
#include "strong.h"
#include "globals.h"

#define MAP_W        148
#define UNIT_STRIDE   55

#define UNIT_PTR(i)  ((byte far *)g_units + (word)(i) * UNIT_STRIDE)
#define REG_PTR(i)   ((byte far *)g_temp_allocs[(i)])
#define COMMON_FUND  (*(dword far *)&g_state_8991)

static char far *s_people_word[2] = { "person", "people" };

/* -------------------------------------------------------------------------
 * ovr45_elev_blocked @ 736c:0000 (thunk 06)
 * ------------------------------------------------------------------------- */
byte far ovr45_elev_blocked(int x, int y)
{
    signed char far *p = g_map_elev + y * MAP_W + x;
    signed char e00 = p[0];
    signed char e10 = p[1];
    signed char e01 = p[MAP_W];
    signed char e11 = p[MAP_W + 1];
    signed char e02 = p[MAP_W * 2];
    signed char e12 = p[MAP_W * 2 + 1];

    if ((((e00 == 0 && e10 == 0) || (e02 == 0 && e12 == 0)) &&
         (e01 == 0 || e11 == 0)) ||
        (e01 == 0 && e11 == 0 &&
         (e00 == 0 || e10 == 0 || e02 == 0 || e12 == 0))) {
        return 0;
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr45_get_tile_bldg @ 736c:0121 (thunk 01)
 * ------------------------------------------------------------------------- */
byte far ovr45_get_tile_bldg(int x, int y)
{
    if (x >= 0 && x < MAP_W && y >= 0 && y < 60) {
        return g_tile_defs[g_map_objs[x * 60 + y] * 9];
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr45_get_tile_obj @ 736c:0179 (thunk 00)
 * ------------------------------------------------------------------------- */
word far ovr45_get_tile_obj(int x, int y)
{
    if (x >= 0 && x < MAP_W && y >= 0 && y < 60) {
        return g_map_objs[x * 60 + y];
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr45_next_party_on_tile @ 736c:01bb (thunk 07)
 * Finds the lowest player region index > min_reg with a unit on tile (xm, y).
 * ------------------------------------------------------------------------- */
int far ovr45_next_party_on_tile(int min_reg, int xm, int y, word far *out_unit)
{
    byte best = 0xFF;
    word i;

    for (i = 0; i < g_unit_count; i++) {
        byte far *u = UNIT_PTR(i);
        if (ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == xm &&
            *(int far *)(u + 0x02) == y &&
            g_unit_defs[u[0x0D]].stats[0] == 0 &&
            (int)u[0x1A] > min_reg &&
            u[0x1A] < best) {
            best = u[0x1A];
            *out_unit = i;
        }
    }
    return (best == 0xFF) ? -1 : (int)best;
}

/* -------------------------------------------------------------------------
 * ovr45_find_builder_party @ 736c:02c1 (thunk 08)
 * Returns bitmask (1 << class) of builder party on (x, y), or 0 if none/enemy.
 * ------------------------------------------------------------------------- */
byte far ovr45_find_builder_party(int x, int y, word far *out_unit, byte far *multi, char pref_reg)
{
    int xm = ovr24_tile_to_map_x(x);
    word pref_last = 0xFFFFU;
    word any_unit = 0xFFFFU;
    word seen_reg = 0xFFFFU;
    word i;

    *multi = 0;
    *out_unit = 0xFFFFU;

    for (i = 0; i < g_unit_count; i++) {
        byte far *u = UNIT_PTR(i);
        if (ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == xm &&
            *(int far *)(u + 0x02) == y) {
            byte uid = u[0x0D];
            if (g_unit_defs[uid].stats[0] != 0) {
                return 0;
            }
            if ((signed char)g_unit_defs[uid].extra[26] != -1 && (signed char)u[0x1A] != -1) {
                if ((char)u[0x1A] == pref_reg) {
                    *out_unit = i;
                } else if (u[0x1A] == g_last_build_reg) {
                    pref_last = i;
                }
                if (seen_reg != 0xFFFFU && (word)u[0x1A] != seen_reg) {
                    *multi = 1;
                }
                seen_reg = (word)u[0x1A];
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
        byte far *u = UNIT_PTR(*out_unit);
        g_last_build_reg = u[0x1A];
        return (byte)(1 << (g_unit_defs[u[0x0D]].extra[26] & 0x1F));
    }
}

/* -------------------------------------------------------------------------
 * ovr45_choose_build_party @ 736c:04d8 (thunk 09)
 * Prompts the user to pick which party on (x, y) should build.
 * ------------------------------------------------------------------------- */
byte far ovr45_choose_build_party(int x, int y, word far *unit_ptr)
{
    int xm = ovr24_tile_to_map_x(x);
    word unit_ids[10];
    char far *names[10];
    word u_cur = *unit_ptr;
    int reg = -1;
    int count;

    for (count = 0; count < 10; count++) {
        reg = ovr45_next_party_on_tile(reg, xm, y, &u_cur);
        if (reg == -1) {
            break;
        }
        unit_ids[count] = u_cur;
        names[count] = (char far *)REG_PTR(reg);
    }

    if (count < 2) {
        byte far *u;
        *unit_ptr = u_cur;
        u = UNIT_PTR(*unit_ptr);
        return (byte)(1 << (g_unit_defs[u[0x0D]].extra[26] & 0x1F));
    }

    {
        byte cur_reg = UNIT_PTR(*unit_ptr)[0x1A];
        char far *prompt = ovr17_fmt_temp(
            "Choose party to build for.  Now building for %s the %s.",
            (char far *)REG_PTR(cur_reg),
            ovr22_get_region_class_name(cur_reg));
        byte sel = ovr28_run_paged_menu_0(names, count, prompt);
        if (sel == 0) {
            return 0xFF;
        }
        *unit_ptr = unit_ids[sel - 1];
        {
            byte far *u = UNIT_PTR(*unit_ptr);
            g_last_build_reg = u[0x1A];
            return (byte)(1 << (g_unit_defs[u[0x0D]].extra[26] & 0x1F));
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr45_tile_is_water_or_bridge @ 736c:0683 (thunk 10)
 * ------------------------------------------------------------------------- */
byte far ovr45_tile_is_water_or_bridge(int x, int y)
{
    if ((g_map_flags[(y + 1) * MAP_W + x] & 3U) != 0) {
        return 1;
    }
    {
        word obj = ovr45_get_tile_obj(x, y);
        byte bid = g_tile_defs[obj * 9];
        return (byte)((*(word far *)(g_bldg_defs[bid].props + 5) & 0x18U) != 0);
    }
}

/* -------------------------------------------------------------------------
 * ovr45_tile_is_deep_water @ 736c:0708 (thunk 11)
 * ------------------------------------------------------------------------- */
byte far ovr45_tile_is_deep_water(int x, int y)
{
    return (byte)((g_map_flags[(y + 1) * MAP_W + x] & 3U) == 3U);
}

/* -------------------------------------------------------------------------
 * ovr45_tile_has_any_water @ 736c:0742 (thunk 28)
 * ------------------------------------------------------------------------- */
byte far ovr45_tile_has_any_water(int x, int y)
{
    return (byte)((g_map_flags[(y + 1) * MAP_W + x] & 3U) != 0);
}

/* -------------------------------------------------------------------------
 * ovr45_check_bridge_placement @ 736c:0778 (thunk 12)
 * Validates bridge placement adjacent to water/land.
 * ------------------------------------------------------------------------- */
byte far ovr45_check_bridge_placement(byte bldg_id, int x, int y)
{
    word bflags = *(word far *)(g_bldg_defs[bldg_id].props + 5);

    if ((bflags & 0x10U) != 0) {
        if (!ovr45_tile_is_water_or_bridge(x, y + 1) &&
            !ovr45_tile_is_water_or_bridge(x, y) &&
            !ovr45_tile_is_water_or_bridge(x, y - 1)) {
            return 0;
        }
        if (ovr45_tile_is_deep_water(x, y + 1) &&
            ovr45_tile_is_deep_water(x, y) &&
            ovr45_tile_is_deep_water(x, y - 1)) {
            return 0;
        }
        if (!ovr45_tile_has_any_water(x, y + 1) &&
            !ovr45_tile_has_any_water(x, y) &&
            !ovr45_tile_has_any_water(x, y - 1)) {
            return 0;
        }
    }

    if ((bflags & 0x08U) != 0) {
        if (!ovr45_tile_is_water_or_bridge(x, y) &&
            !ovr45_tile_is_water_or_bridge(x - 1, y) &&
            !ovr45_tile_is_water_or_bridge(x + 1, y)) {
            return 0;
        }
        if (ovr45_tile_is_deep_water(x, y) &&
            ovr45_tile_is_deep_water(x - 1, y) &&
            ovr45_tile_is_deep_water(x + 1, y)) {
            return 0;
        }
        if (!ovr45_tile_has_any_water(x, y) &&
            !ovr45_tile_has_any_water(x - 1, y) &&
            !ovr45_tile_has_any_water(x + 1, y)) {
            return 0;
        }
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr45_get_region_fund @ 736c:0904 (thunk 04)
 * Returns region reg_idx's share of the kingdom common fund.
 * ------------------------------------------------------------------------- */
dword far ovr45_get_region_fund(byte reg_idx)
{
    word share = *(word far *)(REG_PTR(reg_idx) + 0x87);

    if (share > 10) {
        share = 10;
    }
    return (COMMON_FUND * (dword)share) / 10UL;
}

/* -------------------------------------------------------------------------
 * ovr45_get_fund_pct @ 736c:0976 (thunk 13)
 * ------------------------------------------------------------------------- */
int far ovr45_get_fund_pct(byte reg_idx)
{
    word share = *(word far *)(REG_PTR(reg_idx) + 0x87);

    return (share <= 10) ? (int)(share * 10) : 100;
}

/* -------------------------------------------------------------------------
 * ovr45_get_avail_gold @ 736c:09c1 (thunk 03)
 * Returns region personal treasury + common fund allowance.
 * ------------------------------------------------------------------------- */
long far ovr45_get_avail_gold(byte reg_idx)
{
    return *(long far *)(REG_PTR(reg_idx) + 0x56) + (long)ovr45_get_region_fund(reg_idx);
}

/* -------------------------------------------------------------------------
 * ovr45_spend_gold @ 736c:0a02 (thunk 14)
 * Deducts amount from reg_idx treasury first, then spills over to common fund.
 * ------------------------------------------------------------------------- */
void far ovr45_spend_gold(byte reg_idx, dword amount)
{
    byte far *reg = REG_PTR(reg_idx);
    dword own = *(dword far *)(reg + 0x56);

    if (own >= amount) {
        *(dword far *)(reg + 0x56) = own - amount;
    } else {
        dword rem = amount - own;
        dword allow = ovr45_get_region_fund(reg_idx);
        *(dword far *)(reg + 0x56) = 0UL;
        if (rem < allow) {
            COMMON_FUND -= rem;
        } else {
            COMMON_FUND -= allow;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr45_is_clear_land @ 736c:0aea (thunk 15)
 * Returns 1 if tile (x, y) is flat, unqueued, and not overlapped by any building.
 * ------------------------------------------------------------------------- */
byte far ovr45_is_clear_land(int x, int y)
{
    if (!ovr10_tile_flat(x, y)) {
        return 0;
    }
    if (ovr23_find_build_at(x, y) != -1) {
        return 0;
    }
    if (ovr45_get_tile_bldg(x, y) != 0) {
        return 0;
    }
    if (g_bldg_defs[ovr45_get_tile_bldg(x - 1, y)].tile_class >= 2) {
        return 0;
    }
    if (g_bldg_defs[ovr45_get_tile_bldg(x - 2, y)].tile_class >= 3) {
        return 0;
    }
    if (g_bldg_defs[ovr45_get_tile_bldg(x - 3, y)].tile_class >= 4) {
        return 0;
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr45_next_outpost_rank @ 736c:0bc1 (thunk 16)
 * ------------------------------------------------------------------------- */
byte far ovr45_next_outpost_rank(void)
{
    byte preg = ovr21_find_player_region();
    byte rank;

    if (preg == 0xFF) {
        return 0;
    }
    rank = REG_PTR(preg)[0x86];
    if (rank < 4) {
        return 4;
    }
    if (rank < 9) {
        return (byte)(rank + 1);
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr45_arena_exists @ 736c:0c36 (thunk 29)
 * Returns 1 if bldg_id is an Arena (group 0x17) and player already has/queued one.
 * ------------------------------------------------------------------------- */
byte far ovr45_arena_exists(byte bldg_id)
{
    word i;

    if (g_bldg_defs[bldg_id].props[23] != 0x17) {
        return 0;
    }

    for (i = 0xF8; i < g_tile_def_count; i++) {
        byte far *td = g_tile_defs + i * 9;
        byte reg_idx = td[2];
        if (g_bldg_defs[td[0]].props[23] == 0x17 &&
            reg_idx != 0xFF &&
            REG_PTR(reg_idx)[0x3F] == 0) {
            return 1;
        }
    }

    for (i = 0; i < g_world_flag_91df; i++) {
        byte reg_idx = g_build_queue[i].region_idx;
        if (g_bldg_defs[g_build_queue[i].bldg_id].props[23] == 0x17 &&
            reg_idx != 0xFF &&
            REG_PTR(reg_idx)[0x3F] == 0) {
            return 1;
        }
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr45_build_menu @ 736c:0d61 (thunk 17)
 * Interactive building placement menu for tile (x, y).
 * ------------------------------------------------------------------------- */
void far ovr45_build_menu(int x, int y, word unit_idx, char class_mask, byte multi)
{
    byte sub_x = (byte)(x - (ovr24_tile_to_map_x(x) - 2));
    byte done;
    char far *items[10];
    byte actions[10];
    char prompt_buf[356];
    char fit_buf[80];
    char sub_buf[161];

    (void)class_mask;

    do {
        byte reg_idx = UNIT_PTR(unit_idx)[0x1A];
        byte bldg_id = ovr35_group_first_bldg(REG_PTR(reg_idx)[0x85]);
        byte blocked = 0;
        int n_items = 0;
        byte choice;
        word bflags = *(word far *)(g_bldg_defs[bldg_id].props + 5);

        done = 0;
        if (g_bldg_defs[bldg_id].desc != NULL) {
            ovr17_vsprintf_ret(prompt_buf, g_bldg_defs[bldg_id].desc,
                               ovr15_capitalize_temp(g_bldg_defs[bldg_id].name));
        } else {
            ovr17_vsprintf_ret(prompt_buf, "%s:",
                               ovr15_capitalize_temp(g_bldg_defs[bldg_id].name));
        }

        if (ovr45_arena_exists(bldg_id)) {
            strcat(prompt_buf, " You can only place a single arena.");
            blocked = 1;
        } else if (!ovr45_check_bridge_placement(bldg_id, x, y)) {
            strcat(prompt_buf, " Bridges must be near water's edge.");
            blocked = 1;
        } else if (!ovr35_can_build_type(bldg_id, reg_idx)) {
            if (g_bldg_defs[bldg_id].props[23] == 0x12) {
                if (ovr45_next_outpost_rank() != 0) {
                    ovr17_vsprintf_ret(sub_buf, " Next outpost available at rank %s.",
                                       g_castle_titles[ovr45_next_outpost_rank()][0]);
                    strcat(prompt_buf, sub_buf);
                } else {
                    strcat(prompt_buf, " No more outposts are available.");
                }
            } else if ((g_bldg_defs[bldg_id].props[24] & 0x80) != 0) {
                ovr17_vsprintf_ret(sub_buf, " Requires a rank of %s.",
                                   g_castle_titles[g_bldg_defs[bldg_id].props[24] & 0x7F][0]);
                strcat(prompt_buf, sub_buf);
            } else {
                ovr17_vsprintf_ret(sub_buf, " Requires a unit of level %d.",
                                   (int)(g_bldg_defs[bldg_id].props[24] & 0x7F));
                strcat(prompt_buf, sub_buf);
            }
            blocked = 1;
        } else if (g_bldg_defs[bldg_id].tile_class == 4 &&
                   (!ovr45_is_clear_land(x - (int)sub_x, y) ||
                    !ovr45_is_clear_land(x - (int)sub_x + 1, y) ||
                    !ovr45_is_clear_land(x - (int)sub_x + 2, y) ||
                    !ovr45_is_clear_land(x - (int)sub_x + 3, y))) {
            ovr17_vsprintf_ret(sub_buf, " Location is too narrow for %s.",
                               g_bldg_defs[bldg_id].name);
            strcat(prompt_buf, sub_buf);
            blocked = 1;
        } else if (g_bldg_defs[bldg_id].tile_class == 2 &&
                   ((sub_x == 3 || !ovr45_is_clear_land(x + 1, y)) &&
                    (sub_x == 0 || !ovr45_is_clear_land(x - 1, y)))) {
            ovr17_vsprintf_ret(sub_buf, " Location is too narrow for a %s.",
                               g_bldg_defs[bldg_id].name);
            strcat(prompt_buf, sub_buf);
            blocked = 1;
        } else if (ovr45_wall_water_blocked(g_bldg_defs[bldg_id].props[2], x, y)) {
            strcat(prompt_buf, " Walls must be near land.");
            blocked = 1;
        } else if (g_bldg_defs[bldg_id].field_0c != 2 &&
                   g_bldg_defs[bldg_id].props[2] != 1 &&
                   g_bldg_defs[bldg_id].props[2] != 2 &&
                   !ovr14_tile_has_water(x, y)) {
            strcpy(prompt_buf, "Buildings cannot be placed over water.");
            blocked = 1;
        } else if (!ovr10_tile_flat(x, y) && (bflags & 0x20U) == 0 &&
                   g_bldg_defs[bldg_id].props[2] == 0) {
            strcpy(prompt_buf, "This location is unsuitable for buildings.");
            blocked = 1;
        } else {
            ovr17_vsprintf_ret(sub_buf, " It will cost %s the %s %d gp. ",
                               ovr45_fit_text(fit_buf, (char far *)REG_PTR(reg_idx),
                                              g_font, 0x55, 3),
                               ovr22_get_region_class_name(UNIT_PTR(unit_idx)[0x1A]),
                               *(word far *)(g_bldg_defs[bldg_id].props + 9));
            strcat(prompt_buf + strlen(prompt_buf), sub_buf);
        }

        if (blocked == 0 &&
            (ovr10_tile_flat(x, y) || (bflags & 0x20U) != 0 ||
             g_bldg_defs[bldg_id].props[2] != 0)) {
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

        g_menu_gold_reg = reg_idx;
        choice = ovr28_run_paged_menu_0(items, n_items, prompt_buf);
        g_menu_gold_reg = 0xFF;
        if (choice != 0) {
            choice = actions[choice - 1];
        }

        switch (choice) {
        case 0:
        case 4:
            done = 1;
            break;
        case 1:
            if (ovr45_get_avail_gold(reg_idx) < (long)*(word far *)(g_bldg_defs[bldg_id].props + 9)) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(sub_buf,
                        "Party member %s doesn't have enough gold to construct a %s.",
                        (char far *)REG_PTR(reg_idx),
                        g_bldg_defs[bldg_id].name));
                g_msg_start_tick = *g_bios_ticks;
                ovr02_wait_ticks((dword)g_msg_delay * 2UL + 36UL);
            } else if (g_world_flag_91df >= 50) {
                ovr02_show_msg_vga("Too many construction sites.");
                g_msg_start_tick = *g_bios_ticks;
                ovr02_wait_ticks((dword)g_msg_delay * 2UL + 36UL);
            } else {
                byte tmp_flag;
                if (g_bldg_defs[bldg_id].tile_class == 2) {
                    if ((sub_x == 3 || !ovr45_is_clear_land(x + 1, y)) &&
                        sub_x != 0 && ovr45_is_clear_land(x - 1, y)) {
                        x--;
                    }
                }
                if (g_bldg_defs[bldg_id].tile_class == 4) {
                    x -= (int)sub_x;
                }
                if ((bflags & 0x20U) != 0) {
                    ovr11_play_music(0x56, 0);
                } else {
                    ovr11_play_music(0x4F, 0);
                }
                ovr45_spend_gold(reg_idx, (dword)*(word far *)(g_bldg_defs[bldg_id].props + 9));
                ovr23_queue_build(ovr35_group_rand_bldg(REG_PTR(reg_idx)[0x85]),
                                  x, y, &tmp_flag, UNIT_PTR(unit_idx)[0x1A]);
                done = 1;
            }
            break;
        case 2:
            ovr35_select_bldg_menu(reg_idx);
            break;
        case 3:
            if (ovr45_choose_build_party(x, g_map_seed_x, &unit_idx) == 0xFF) {
                done = 1;
            }
            break;
        }
    } while (!done);
}

/* -------------------------------------------------------------------------
 * ovr45_roll_excavate @ 736c:16b2 (thunk 18)
 * Rolls mineral excavation success (Dwarf 4/5, Elf 1/3, others 2/4).
 * ------------------------------------------------------------------------- */
byte far ovr45_roll_excavate(int unit_idx)
{
    byte reg_idx = UNIT_PTR(unit_idx)[0x1A];
    byte cls;

    if (reg_idx == 0xFF) {
        return 0;
    }
    cls = REG_PTR(reg_idx)[0x2F];
    if (cls == 4) {
        return (byte)(ovr17_rand_range(5) < 4);
    }
    if (cls == 5) {
        return (byte)(ovr17_rand_range(3) == 0);
    }
    return (byte)(ovr17_rand_range(4) < 2);
}

/* -------------------------------------------------------------------------
 * ovr45_excavate_menu @ 736c:1754 (thunk 19)
 * ------------------------------------------------------------------------- */
void far ovr45_excavate_menu(byte multi, byte bldg_id, int unit_idx, int x, byte far *flag_ptr)
{
    char far *items[4];
    byte actions[10];
    int n_items = 0;
    byte done = 0;
    char prompt_buf[512];
    char fit_buf[81];

    items[n_items] = "Excavate";
    actions[n_items++] = 1;
    items[n_items] = (g_bldg_defs[bldg_id].action != NULL)
                     ? g_bldg_defs[bldg_id].action : "Remove";
    actions[n_items++] = 2;
    if (multi != 0) {
        items[n_items] = "Change party";
        actions[n_items++] = 3;
    }
    items[n_items] = "Done";
    actions[n_items++] = 4;

    do {
        byte reg_idx = UNIT_PTR(unit_idx)[0x1A];
        byte sel;

        strcpy(prompt_buf,
               ovr17_fmt_temp("%s: Search this location for minerals?  Active party is %s the %s.",
                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                              ovr45_fit_text(fit_buf, (char far *)REG_PTR(reg_idx),
                                             g_font, 0x55, 3),
                              ovr22_get_region_class_name(reg_idx)));

        g_menu_gold_reg = reg_idx;
        sel = ovr28_run_paged_menu_0(items, n_items, prompt_buf);
        g_menu_gold_reg = 0xFF;
        if (sel != 0) {
            sel = actions[sel - 1];
        }

        if (sel == 1) {
            if (!ovr45_roll_excavate(unit_idx)) {
                ovr11_play_music(0x2F, 0);
                ovr02_show_msg_vga("No minerals were found.");
                ovr23_queue_build(0, x, g_map_seed_x, flag_ptr, reg_idx);
            } else if (ovr17_rand_range(16) == 0) {
                ovr11_play_music(0x2A, 0);
                ovr02_show_msg_vga("Gems discovered.");
                ovr23_queue_build(0x72, x, g_map_seed_x, flag_ptr, reg_idx);
            } else if (ovr17_rand_range(4) == 0) {
                ovr11_play_music(0x2B, 0);
                ovr02_show_msg_vga("Gold discovered.");
                ovr23_queue_build(0x71, x, g_map_seed_x, flag_ptr, reg_idx);
            } else {
                ovr11_play_music(0x2A, 0);
                ovr02_show_msg_vga("Iron deposits discovered.");
                ovr23_queue_build(0x70, x, g_map_seed_x, flag_ptr, reg_idx);
            }
            ovr02_wait_ticks((dword)g_msg_delay * 2UL + 18UL);
            done = 1;
        } else if (sel == 2) {
            char far *yn[2] = { "Remove", "No" };
            byte c = ovr28_run_paged_menu_0(
                yn, 2,
                ovr17_fmt_temp("Remove %s permanently. Are you sure?",
                               g_bldg_defs[bldg_id].name));
            if (c == 1) {
                ovr23_queue_build(0, x, g_map_seed_x, flag_ptr, reg_idx);
            }
            done = 1;
        } else if (sel == 3) {
            word u_tmp = (word)unit_idx;
            if (ovr45_choose_build_party(x, g_map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = (int)u_tmp;
        } else {
            done = 1;
        }
    } while (!done);
}

/* -------------------------------------------------------------------------
 * ovr45_is_plural_people @ 736c:1ba2 (thunk 20)
 * ------------------------------------------------------------------------- */
byte far ovr45_is_plural_people(int count)
{
    return (byte)(count != 1);
}

/* -------------------------------------------------------------------------
 * ovr45_forest_menu @ 736c:1bb3 (thunk 21)
 * Claim or chop down a forest tile.
 * ------------------------------------------------------------------------- */
void far ovr45_forest_menu(byte multi, byte bldg_id, int unit_idx, int x, byte far *flag_ptr)
{
    word harvest_gp = *(word far *)(g_bldg_defs[bldg_id].props + 9) / 10;
    char far *items[4];
    byte actions[10];
    int n_items = 0;
    byte done = 0;
    char prompt_buf[512];
    char fit_buf[80];

    items[n_items] = "Claim";
    actions[n_items++] = 1;
    items[n_items] = (g_bldg_defs[bldg_id].action != NULL)
                     ? g_bldg_defs[bldg_id].action : "Chop down";
    actions[n_items++] = 2;
    if (multi != 0) {
        items[n_items] = "Change party";
        actions[n_items++] = 3;
    }
    items[n_items] = "Done";
    actions[n_items++] = 4;

    do {
        byte reg_idx = UNIT_PTR(unit_idx)[0x1A];
        byte sel;

        strcpy(prompt_buf,
               ovr17_fmt_temp(
                   "%s: Claim this tree? Harvest value is %d gold. Active party is %s the %s.",
                   ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                   harvest_gp,
                   ovr45_fit_text(fit_buf, (char far *)REG_PTR(reg_idx), g_font, 0x55, 3),
                   ovr22_get_region_class_name(reg_idx)));

        g_menu_gold_reg = reg_idx;
        sel = ovr28_run_paged_menu_0(items, n_items, prompt_buf);
        g_menu_gold_reg = 0xFF;
        if (sel != 0) {
            sel = actions[sel - 1];
        }

        if (sel == 1) {
            byte new_id;
            byte saved_prop;
            int food, income;

            ovr11_play_music(0x56, 0);
            if (g_bldg_defs[bldg_id].props[21] == 0) {
                if (g_unit_defs[UNIT_PTR(unit_idx)[0x0D]].extra[26] == 5) {
                    new_id = (byte)(bldg_id + 24);
                } else {
                    new_id = (byte)(bldg_id + 6);
                }
            } else {
                new_id = bldg_id;
            }

            saved_prop = g_bldg_defs[new_id].props[4];
            g_bldg_defs[new_id].props[4] = 1;
            ovr23_start_build(new_id, x, g_map_seed_x, flag_ptr, reg_idx, 0);
            g_bldg_defs[new_id].props[4] = saved_prop;

            food = ovr22_calc_bldg_food(new_id, reg_idx, x, g_map_seed_x);
            income = ovr22_calc_bldg_income(new_id, reg_idx, x, g_map_seed_x);
            ovr02_show_msg_vga(
                ovr17_fmt_temp("Forest claimed. This forest creates %d gold of income and feeds %d %s.",
                               income, food, s_people_word[ovr45_is_plural_people(food)]));
            ovr02_wait_ticks((dword)g_msg_delay * 2UL);
            done = 1;
        } else if (sel == 2) {
            byte far *reg = REG_PTR(reg_idx);
            ovr11_play_music(0x30, 0);
            ovr23_queue_build(0, x, g_map_seed_x, flag_ptr, reg_idx);
            done = 1;
            *(dword far *)(reg + 0x56) += (dword)harvest_gp;
            if (*(dword far *)(reg + 0x56) > *(dword far *)(reg + 0x8A)) {
                *(dword far *)(reg + 0x56) = *(dword far *)(reg + 0x8A);
            }
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(fit_buf, "Tree cut down. %d gold obtained.", harvest_gp));
            ovr02_wait_ticks((dword)g_msg_delay * 2UL);
        } else if (sel == 3) {
            word u_tmp = (word)unit_idx;
            if (ovr45_choose_build_party(x, g_map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = (int)u_tmp;
        } else {
            done = 1;
        }
    } while (!done);
}

/* -------------------------------------------------------------------------
 * ovr45_find_bldg_origin @ 736c:20e8 (thunk 22)
 * Walks left up to 3 tiles from *x_ptr to find the building covering it.
 * ------------------------------------------------------------------------- */
byte far ovr45_find_bldg_origin(int far *x_ptr)
{
    byte off;
    byte bid = 0;

    for (off = 0; off < 4; off++) {
        bid = ovr45_get_tile_bldg(*x_ptr - (int)off, g_map_seed_x);
        if (bid != 0) {
            break;
        }
    }
    if (off >= 4) {
        return 0;
    }
    if (off < g_bldg_defs[bid].tile_class) {
        *x_ptr -= (int)off;
        return bid;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr45_tile_water_class @ 736c:215a (thunk 23)
 * Returns 0 = dry, 1 = shore, 2 = deep water / out of bounds.
 * ------------------------------------------------------------------------- */
byte far ovr45_tile_water_class(int x, int y)
{
    word w;

    if (x < 0 || y < 0 || x + 1 >= MAP_W || y + 1 >= 60) {
        return 2;
    }
    w = g_map_flags[y * MAP_W + x] & 3U;
    if (w == 3U) {
        return 2;
    }
    if (w == 0U) {
        return 0;
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr45_scale_eighth @ 736c:21d3 (thunk 24)
 * ------------------------------------------------------------------------- */
byte far ovr45_scale_eighth(byte a, byte b)
{
    return (byte)(((word)a * (word)b) >> 3);
}

/* -------------------------------------------------------------------------
 * ovr45_click_viewport @ 736c:21f1 (thunk 02)
 * Handles clicks inside the 3D terrain viewport (opens tile inspector tab).
 * ------------------------------------------------------------------------- */
byte far ovr45_click_viewport(int x, int y)
{
    if (!mouse_in_terrain_bounds(x, y)) {
        return 0;
    }
    ovr47_open_tab((int)(((word)x - 9U) / 48U));
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr45_is_player_region @ 736c:2226 (thunk 25)
 * ------------------------------------------------------------------------- */
byte far ovr45_is_player_region(byte reg_idx)
{
    if (reg_idx == 0xFF) {
        return 0;
    }
    return (byte)(REG_PTR(reg_idx)[0x3F] == 0);
}

/* -------------------------------------------------------------------------
 * ovr45_income_label @ 736c:2257 (thunk 26)
 * ------------------------------------------------------------------------- */
char far * far ovr45_income_label(int val)
{
    return (val < 1) ? "Maintenance cost is" : "Income created is";
}

/* -------------------------------------------------------------------------
 * ovr45_fit_text @ 736c:226e (thunk 05)
 * Truncates src with ".." (mode 2) or "..." into dst to fit within max_w px.
 * ------------------------------------------------------------------------- */
char far * far ovr45_fit_text(char far *dst, char far *src, void far *font, int max_w, int mode)
{
    FontData far *f = (FontData far *)font;
    int ellipsis_w;
    int i, w;

    if ((word)ovr02_measure_str(src, (byte far *)font) <= (word)max_w) {
        return src;
    }

    ellipsis_w = ovr02_measure_str((mode == 2) ? ".." : "...", (byte far *)font);
    i = 0;
    w = 0;
    while (src[i] != '\0') {
        byte cw = f->widths[(byte)src[i] - 0x20];
        if (ellipsis_w + w + (int)cw > max_w) {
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

/* -------------------------------------------------------------------------
 * ovr45_wall_water_blocked @ 736c:234a (thunk 27)
 * ------------------------------------------------------------------------- */
byte far ovr45_wall_water_blocked(byte mode, int x, int y)
{
    if (mode == 1) {
        word f = g_map_flags[(y + 1) * MAP_W + x];
        if ((f & 4U) == 0) {
            if ((f & 1U) != 0) {
                return 1;
            }
        } else if ((f & 2U) != 0) {
            return 1;
        }
    } else if (mode == 2) {
        if ((g_map_flags[(y + 1) * MAP_W + x] & 1U) != 0 &&
            (g_map_flags[y * MAP_W + x] & 1U) != 0 &&
            (g_map_flags[(y + 1) * MAP_W + (x - 1)] & 2U) != 0 &&
            (g_map_flags[y * MAP_W + (x - 1)] & 2U) != 0) {
            return 1;
        }
    }
    return 0;
}
