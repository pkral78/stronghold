/*
 * src/ovr45.c - Overlay 45: Building placement menus, region gold/funds,
 *                           terrain queries & text fit
 *
 * Portable flat C11 port of Stronghold (1993) OVR_45.
 */

#include <string.h>
#include "strong.h"
#include "globals.h"
#include "plat_input.h"

#define MAP_W        148
#define UNIT_STRIDE   55

#define UNIT_PTR(i)  ((u8 *)g_units + (u32)(i) * UNIT_STRIDE)
#define REG_PTR(i)   ((u8 *)g_temp_allocs[(u8)(i)])
#define COMMON_FUND  (g_state_8991)

static i16 rd_i16(const u8 *p)
{
    u16 v = (u16)((u16)p[0] | ((u16)p[1] << 8));
    return (i16)v;
}

static u16 rd_u16(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i32 rd_i32(const u8 *p)
{
    u32 v = (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
    return (i32)v;
}

static u32 rd_u32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void wr_u32(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

static char *s_people_word[2] = { "person", "people" };

u8 ovr45_elev_blocked(i16 x, i16 y)
{
    i8 *p = g_map_elev + (int)y * MAP_W + (int)x;
    i8 e00 = p[0];
    i8 e10 = p[1];
    i8 e01 = p[MAP_W];
    i8 e11 = p[MAP_W + 1];
    i8 e02 = p[MAP_W * 2];
    i8 e12 = p[MAP_W * 2 + 1];

    if ((((e00 == 0 && e10 == 0) || (e02 == 0 && e12 == 0)) &&
         (e01 == 0 || e11 == 0)) ||
        (e01 == 0 && e11 == 0 &&
         (e00 == 0 || e10 == 0 || e02 == 0 || e12 == 0))) {
        return 0;
    }
    return 1;
}

u8 ovr45_get_tile_bldg(i16 x, i16 y)
{
    if (x >= 0 && x < MAP_W && y >= 0 && y < 60) {
        return g_tile_defs[(u32)g_map_objs[(int)x * 60 + (int)y] * 9U];
    }
    return 0;
}

u16 ovr45_get_tile_obj(i16 x, i16 y)
{
    if (x >= 0 && x < MAP_W && y >= 0 && y < 60) {
        return g_map_objs[(int)x * 60 + (int)y];
    }
    return 0;
}

i16 ovr45_next_party_on_tile(i16 min_reg, i16 xm, i16 y, u16 *out_unit)
{
    u8 best = 0xFF;
    u16 i;

    for (i = 0; i < g_unit_count; i++) {
        u8 *u = UNIT_PTR(i);
        if (ovr24_tile_to_map_x(rd_i16(u + 0x00)) == xm &&
            rd_i16(u + 0x02) == y &&
            g_unit_defs[u[0x0D]].stats[0] == 0 &&
            (int)u[0x1A] > (int)min_reg &&
            u[0x1A] < best) {
            best = u[0x1A];
            *out_unit = i;
        }
    }
    return (best == 0xFF) ? -1 : (i16)best;
}

u8 ovr45_find_builder_party(i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg)
{
    i16 xm = ovr24_tile_to_map_x(x);
    u16 pref_last = 0xFFFFU;
    u16 any_unit = 0xFFFFU;
    u16 seen_reg = 0xFFFFU;
    u16 i;

    *multi = 0;
    *out_unit = 0xFFFFU;

    for (i = 0; i < g_unit_count; i++) {
        u8 *u = UNIT_PTR(i);
        if (ovr24_tile_to_map_x(rd_i16(u + 0x00)) == xm &&
            rd_i16(u + 0x02) == y) {
            u8 uid = u[0x0D];
            if (g_unit_defs[uid].stats[0] != 0) {
                return 0;
            }
            if ((i8)g_unit_defs[uid].extra[26] != -1 && (i8)u[0x1A] != -1) {
                if (u[0x1A] == (u8)pref_reg) {
                    *out_unit = i;
                } else if (u[0x1A] == g_last_build_reg) {
                    pref_last = i;
                }
                if (seen_reg != 0xFFFFU && (u16)u[0x1A] != seen_reg) {
                    *multi = 1;
                }
                seen_reg = (u16)u[0x1A];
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
        u8 *u = UNIT_PTR(*out_unit);
        g_last_build_reg = u[0x1A];
        return (u8)(1U << (g_unit_defs[u[0x0D]].extra[26] & 0x1F));
    }
}

u8 ovr45_choose_build_party(i16 x, i16 y, u16 *unit_ptr)
{
    i16 xm = ovr24_tile_to_map_x(x);
    u16 unit_ids[10];
    char *names[10];
    u16 u_cur = *unit_ptr;
    i16 reg = -1;
    i16 count;

    for (count = 0; count < 10; count++) {
        reg = ovr45_next_party_on_tile(reg, xm, y, &u_cur);
        if (reg == -1) {
            break;
        }
        unit_ids[count] = u_cur;
        names[count] = (char *)REG_PTR(reg);
    }

    if (count < 2) {
        u8 *u;
        *unit_ptr = u_cur;
        u = UNIT_PTR(*unit_ptr);
        return (u8)(1U << (g_unit_defs[u[0x0D]].extra[26] & 0x1F));
    }

    {
        u8 cur_reg = UNIT_PTR(*unit_ptr)[0x1A];
        char *prompt = ovr17_fmt_temp(
            "Choose party to build for.  Now building for %s the %s.",
            (char *)REG_PTR(cur_reg),
            ovr22_get_region_class_name(cur_reg));
        u8 sel = ovr28_run_paged_menu_0(names, count, prompt);
        if (sel == 0) {
            return 0xFF;
        }
        *unit_ptr = unit_ids[sel - 1];
        {
            u8 *u = UNIT_PTR(*unit_ptr);
            g_last_build_reg = u[0x1A];
            return (u8)(1U << (g_unit_defs[u[0x0D]].extra[26] & 0x1F));
        }
    }
}

u8 ovr45_tile_is_water_or_bridge(i16 x, i16 y)
{
    if ((g_map_flags[((int)y + 1) * MAP_W + (int)x] & 3U) != 0) {
        return 1;
    }
    {
        u16 obj = ovr45_get_tile_obj(x, y);
        u8 bid = g_tile_defs[(u32)obj * 9U];
        return (rd_u16(g_bldg_defs[bid].props + 5) & 0x18U) != 0 ? 1 : 0;
    }
}

u8 ovr45_tile_is_deep_water(i16 x, i16 y)
{
    return ((g_map_flags[((int)y + 1) * MAP_W + (int)x] & 3U) == 3U) ? 1 : 0;
}

u8 ovr45_tile_has_any_water(i16 x, i16 y)
{
    return ((g_map_flags[((int)y + 1) * MAP_W + (int)x] & 3U) != 0) ? 1 : 0;
}

u8 ovr45_check_bridge_placement(u8 bldg_id, i16 x, i16 y)
{
    u16 bflags = rd_u16(g_bldg_defs[bldg_id].props + 5);

    if ((bflags & 0x10U) != 0) {
        if (!ovr45_tile_is_water_or_bridge(x, (i16)(y + 1)) &&
            !ovr45_tile_is_water_or_bridge(x, y) &&
            !ovr45_tile_is_water_or_bridge(x, (i16)(y - 1))) {
            return 0;
        }
        if (ovr45_tile_is_deep_water(x, (i16)(y + 1)) &&
            ovr45_tile_is_deep_water(x, y) &&
            ovr45_tile_is_deep_water(x, (i16)(y - 1))) {
            return 0;
        }
        if (!ovr45_tile_has_any_water(x, (i16)(y + 1)) &&
            !ovr45_tile_has_any_water(x, y) &&
            !ovr45_tile_has_any_water(x, (i16)(y - 1))) {
            return 0;
        }
    }

    if ((bflags & 0x08U) != 0) {
        if (!ovr45_tile_is_water_or_bridge(x, y) &&
            !ovr45_tile_is_water_or_bridge((i16)(x - 1), y) &&
            !ovr45_tile_is_water_or_bridge((i16)(x + 1), y)) {
            return 0;
        }
        if (ovr45_tile_is_deep_water(x, y) &&
            ovr45_tile_is_deep_water((i16)(x - 1), y) &&
            ovr45_tile_is_deep_water((i16)(x + 1), y)) {
            return 0;
        }
        if (!ovr45_tile_has_any_water(x, y) &&
            !ovr45_tile_has_any_water((i16)(x - 1), y) &&
            !ovr45_tile_has_any_water((i16)(x + 1), y)) {
            return 0;
        }
    }
    return 1;
}

u32 ovr45_get_region_fund(u8 reg_idx)
{
    u16 share = rd_u16(REG_PTR(reg_idx) + 0x87);

    if (share > 10) {
        share = 10;
    }
    return ((u32)COMMON_FUND * (u32)share) / 10U;
}

i16 ovr45_get_fund_pct(u8 reg_idx)
{
    u16 share = rd_u16(REG_PTR(reg_idx) + 0x87);

    return (share <= 10) ? (i16)(share * 10U) : 100;
}

i32 ovr45_get_avail_gold(u8 reg_idx)
{
    return rd_i32(REG_PTR(reg_idx) + 0x56) + (i32)ovr45_get_region_fund(reg_idx);
}

void ovr45_spend_gold(u8 reg_idx, u32 amount)
{
    u8 *reg = REG_PTR(reg_idx);
    u32 own = rd_u32(reg + 0x56);

    if (own >= amount) {
        wr_u32(reg + 0x56, own - amount);
    } else {
        u32 rem = amount - own;
        u32 allow = ovr45_get_region_fund(reg_idx);
        wr_u32(reg + 0x56, 0U);
        if (rem < allow) {
            COMMON_FUND = (i32)((u32)COMMON_FUND - rem);
        } else {
            COMMON_FUND = (i32)((u32)COMMON_FUND - allow);
        }
    }
}

u8 ovr45_is_clear_land(i16 x, i16 y)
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
    if (g_bldg_defs[ovr45_get_tile_bldg((i16)(x - 1), y)].tile_class >= 2) {
        return 0;
    }
    if (g_bldg_defs[ovr45_get_tile_bldg((i16)(x - 2), y)].tile_class >= 3) {
        return 0;
    }
    if (g_bldg_defs[ovr45_get_tile_bldg((i16)(x - 3), y)].tile_class >= 4) {
        return 0;
    }
    return 1;
}

u8 ovr45_next_outpost_rank(void)
{
    u8 preg = ovr21_find_player_region();
    u8 rank;

    if (preg == 0xFF) {
        return 0;
    }
    rank = REG_PTR(preg)[0x86];
    if (rank < 4) {
        return 4;
    }
    if (rank < 9) {
        return (u8)(rank + 1);
    }
    return 0;
}

u8 ovr45_arena_exists(u8 bldg_id)
{
    u16 i;

    if (g_bldg_defs[bldg_id].props[23] != 0x17) {
        return 0;
    }

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        u8 *td = g_tile_defs + (u32)i * 9U;
        u8 reg_idx = td[2];
        if (g_bldg_defs[td[0]].props[23] == 0x17 &&
            reg_idx != 0xFF &&
            REG_PTR(reg_idx)[0x3F] == 0) {
            return 1;
        }
    }

    for (i = 0; i < g_world_flag_91df; i++) {
        u8 reg_idx = g_build_queue[i].region_idx;
        if (g_bldg_defs[g_build_queue[i].bldg_id].props[23] == 0x17 &&
            reg_idx != 0xFF &&
            REG_PTR(reg_idx)[0x3F] == 0) {
            return 1;
        }
    }
    return 0;
}

void ovr45_build_menu(i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi)
{
    u8 sub_x = (u8)(x - (ovr24_tile_to_map_x(x) - 2));
    u8 done;
    char *items[10];
    u8 actions[10];
    char prompt_buf[356];
    char fit_buf[80];
    char sub_buf[161];

    (void)class_mask;

    do {
        u8 reg_idx = UNIT_PTR(unit_idx)[0x1A];
        u8 bldg_id = ovr35_group_first_bldg(REG_PTR(reg_idx)[0x85]);
        u8 blocked = 0;
        i16 n_items = 0;
        u8 choice;
        u16 bflags = rd_u16(g_bldg_defs[bldg_id].props + 5);
        u16 bcost = rd_u16(g_bldg_defs[bldg_id].props + 9);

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
                   (!ovr45_is_clear_land((i16)(x - (int)sub_x), y) ||
                    !ovr45_is_clear_land((i16)(x - (int)sub_x + 1), y) ||
                    !ovr45_is_clear_land((i16)(x - (int)sub_x + 2), y) ||
                    !ovr45_is_clear_land((i16)(x - (int)sub_x + 3), y))) {
            ovr17_vsprintf_ret(sub_buf, " Location is too narrow for %s.",
                               g_bldg_defs[bldg_id].name);
            strcat(prompt_buf, sub_buf);
            blocked = 1;
        } else if (g_bldg_defs[bldg_id].tile_class == 2 &&
                   ((sub_x == 3 || !ovr45_is_clear_land((i16)(x + 1), y)) &&
                    (sub_x == 0 || !ovr45_is_clear_land((i16)(x - 1), y)))) {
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
                               ovr45_fit_text(fit_buf, (char *)REG_PTR(reg_idx),
                                              g_font, 0x55, 3),
                               ovr22_get_region_class_name(UNIT_PTR(unit_idx)[0x1A]),
                               (int)bcost);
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
            if (ovr45_get_avail_gold(reg_idx) < (i32)bcost) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(sub_buf,
                        "Party member %s doesn't have enough gold to construct a %s.",
                        (char *)REG_PTR(reg_idx),
                        g_bldg_defs[bldg_id].name));
                g_msg_start_tick = plat_ticks();
                ovr02_wait_ticks((u32)g_msg_delay * 2U + 36U);
            } else if (g_world_flag_91df >= 50) {
                ovr02_show_msg_vga("Too many construction sites.");
                g_msg_start_tick = plat_ticks();
                ovr02_wait_ticks((u32)g_msg_delay * 2U + 36U);
            } else {
                u8 tmp_flag = 0;
                if (g_bldg_defs[bldg_id].tile_class == 2) {
                    if ((sub_x == 3 || !ovr45_is_clear_land((i16)(x + 1), y)) &&
                        sub_x != 0 && ovr45_is_clear_land((i16)(x - 1), y)) {
                        x--;
                    }
                }
                if (g_bldg_defs[bldg_id].tile_class == 4) {
                    x = (i16)(x - (int)sub_x);
                }
                if ((bflags & 0x20U) != 0) {
                    ovr11_play_music(0x56, 0);
                } else {
                    ovr11_play_music(0x4F, 0);
                }
                ovr45_spend_gold(reg_idx, (u32)bcost);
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

u8 ovr45_roll_excavate(i16 unit_idx)
{
    u8 reg_idx = UNIT_PTR(unit_idx)[0x1A];
    u8 cls;

    if (reg_idx == 0xFF) {
        return 0;
    }
    cls = REG_PTR(reg_idx)[0x2F];
    if (cls == 4) {
        return (ovr17_rand_range(5) < 4) ? 1 : 0;
    }
    if (cls == 5) {
        return (ovr17_rand_range(3) == 0) ? 1 : 0;
    }
    return (ovr17_rand_range(4) < 2) ? 1 : 0;
}

void ovr45_excavate_menu(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr)
{
    char *items[4];
    u8 actions[10];
    i16 n_items = 0;
    u8 done = 0;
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
        u8 reg_idx = UNIT_PTR(unit_idx)[0x1A];
        u8 sel;

        strcpy(prompt_buf,
               ovr17_fmt_temp("%s: Search this location for minerals?  Active party is %s the %s.",
                              ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                              ovr45_fit_text(fit_buf, (char *)REG_PTR(reg_idx),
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
            ovr02_wait_ticks((u32)g_msg_delay * 2U + 18U);
            done = 1;
        } else if (sel == 2) {
            char *yn[2] = { "Remove", "No" };
            u8 c = ovr28_run_paged_menu_0(
                yn, 2,
                ovr17_fmt_temp("Remove %s permanently. Are you sure?",
                               g_bldg_defs[bldg_id].name));
            if (c == 1) {
                ovr23_queue_build(0, x, g_map_seed_x, flag_ptr, reg_idx);
            }
            done = 1;
        } else if (sel == 3) {
            u16 u_tmp = (u16)unit_idx;
            if (ovr45_choose_build_party(x, g_map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = (i16)u_tmp;
        } else {
            done = 1;
        }
    } while (!done);
}

u8 ovr45_is_plural_people(i16 count)
{
    return (count != 1) ? 1 : 0;
}

void ovr45_forest_menu(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr)
{
    u16 harvest_gp = (u16)(rd_u16(g_bldg_defs[bldg_id].props + 9) / 10U);
    char *items[4];
    u8 actions[10];
    i16 n_items = 0;
    u8 done = 0;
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
        u8 reg_idx = UNIT_PTR(unit_idx)[0x1A];
        u8 sel;

        strcpy(prompt_buf,
               ovr17_fmt_temp(
                   "%s: Claim this tree? Harvest value is %d gold. Active party is %s the %s.",
                   ovr15_capitalize_temp(g_bldg_defs[bldg_id].name),
                   (int)harvest_gp,
                   ovr45_fit_text(fit_buf, (char *)REG_PTR(reg_idx), g_font, 0x55, 3),
                   ovr22_get_region_class_name(reg_idx)));

        g_menu_gold_reg = reg_idx;
        sel = ovr28_run_paged_menu_0(items, n_items, prompt_buf);
        g_menu_gold_reg = 0xFF;
        if (sel != 0) {
            sel = actions[sel - 1];
        }

        if (sel == 1) {
            u8 new_id;
            u8 saved_prop;
            i16 food, income;

            ovr11_play_music(0x56, 0);
            if (g_bldg_defs[bldg_id].props[21] == 0) {
                if (g_unit_defs[UNIT_PTR(unit_idx)[0x0D]].extra[26] == 5) {
                    new_id = (u8)(bldg_id + 24);
                } else {
                    new_id = (u8)(bldg_id + 6);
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
                               (int)income, (int)food, s_people_word[ovr45_is_plural_people(food)]));
            ovr02_wait_ticks((u32)g_msg_delay * 2U);
            done = 1;
        } else if (sel == 2) {
            u8 *reg = REG_PTR(reg_idx);
            u32 gold;
            u32 cap;
            ovr11_play_music(0x30, 0);
            ovr23_queue_build(0, x, g_map_seed_x, flag_ptr, reg_idx);
            done = 1;
            gold = rd_u32(reg + 0x56) + (u32)harvest_gp;
            cap = rd_u32(reg + 0x8A);
            if (gold > cap) {
                gold = cap;
            }
            wr_u32(reg + 0x56, gold);
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(fit_buf, "Tree cut down. %d gold obtained.", (int)harvest_gp));
            ovr02_wait_ticks((u32)g_msg_delay * 2U);
        } else if (sel == 3) {
            u16 u_tmp = (u16)unit_idx;
            if (ovr45_choose_build_party(x, g_map_seed_x, &u_tmp) == 0xFF) {
                done = 1;
            }
            unit_idx = (i16)u_tmp;
        } else {
            done = 1;
        }
    } while (!done);
}

u8 ovr45_find_bldg_origin(i16 *x_ptr)
{
    u8 off;
    u8 bid = 0;

    for (off = 0; off < 4; off++) {
        bid = ovr45_get_tile_bldg((i16)(*x_ptr - (int)off), g_map_seed_x);
        if (bid != 0) {
            break;
        }
    }
    if (off >= 4) {
        return 0;
    }
    if (off < g_bldg_defs[bid].tile_class) {
        *x_ptr = (i16)(*x_ptr - (int)off);
        return bid;
    }
    return 0;
}

u8 ovr45_tile_water_class(i16 x, i16 y)
{
    u16 w;

    if (x < 0 || y < 0 || x + 1 >= MAP_W || y + 1 >= 60) {
        return 2;
    }
    w = g_map_flags[(int)y * MAP_W + (int)x] & 3U;
    if (w == 3U) {
        return 2;
    }
    if (w == 0U) {
        return 0;
    }
    return 1;
}

u8 ovr45_scale_eighth(u8 a, u8 b)
{
    return (u8)(((u16)a * (u16)b) >> 3);
}

u8 ovr45_click_viewport(i16 x, i16 y)
{
    if (!mouse_in_terrain_bounds(x, y)) {
        return 0;
    }
    ovr47_open_tab((i16)(((u16)x - 9U) / 48U));
    return 1;
}

u8 ovr45_is_player_region(u8 reg_idx)
{
    if (reg_idx == 0xFF) {
        return 0;
    }
    return (REG_PTR(reg_idx)[0x3F] == 0) ? 1 : 0;
}

char *ovr45_income_label(i16 val)
{
    return (val < 1) ? "Maintenance cost is" : "Income created is";
}

char *ovr45_fit_text(char *dst, char *src, void *font, i16 max_w, i16 mode)
{
    FontData *f = (FontData *)font;
    i16 ellipsis_w;
    int i, w;

    if ((u16)ovr02_measure_str(src, (u8 *)font) <= (u16)max_w) {
        return src;
    }

    ellipsis_w = ovr02_measure_str((mode == 2) ? ".." : "...", (u8 *)font);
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

u8 ovr45_wall_water_blocked(u8 mode, i16 x, i16 y)
{
    if (mode == 1) {
        u16 f = g_map_flags[((int)y + 1) * MAP_W + (int)x];
        if ((f & 4U) == 0) {
            if ((f & 1U) != 0) {
                return 1;
            }
        } else if ((f & 2U) != 0) {
            return 1;
        }
    } else if (mode == 2) {
        if ((g_map_flags[((int)y + 1) * MAP_W + (int)x] & 1U) != 0 &&
            (g_map_flags[(int)y * MAP_W + (int)x] & 1U) != 0 &&
            (g_map_flags[((int)y + 1) * MAP_W + ((int)x - 1)] & 2U) != 0 &&
            (g_map_flags[(int)y * MAP_W + ((int)x - 1)] & 2U) != 0) {
            return 1;
        }
    }
    return 0;
}
