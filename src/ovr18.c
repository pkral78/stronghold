/*
 * OVR_18: Stronghold placement, building-slot allocator, wave unit spawner,
 *         and overview/action prompt button bar.
 */
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static void write_i16_le(u8 *p, i16 v)
{
    u16 u = (u16)v;
    p[0] = (u8)(u & 0xFFU);
    p[1] = (u8)(u >> 8);
}

/* Draws the action bullet at bottom-left and unlocks overview click. */
void ovr18_draw_action_btn(void)
{
    ovr06_blit_rle(g_res_89a9[7], 0xC306U, g_screen_fb);
    g_overview_unlocked = 1;
}

/* Draws the empty/inactive bottom-left message frame icon. */
void ovr18_draw_msg_frame(void)
{
    if (!g_suppress_msgs) {
        ovr06_blit_rle(g_res_90a8, 0xC306U, g_screen_fb);
    }
}

/* Updates the bottom message/action prompt based on cursor position
 * (View lord, Place pending lord, or Create baron/party member). */
void ovr18_update_nav_nodes(void)
{
    char counts[2];
    char *name;
    i16 i;
    u8 *reg;

    g_overview_unlocked = 0;
    if (!g_suppress_nav_msg && !g_suppress_msgs) {
        memset(counts, 0, sizeof(counts));
        for (i = 0; i < (i16)g_temp_alloc_count; i++) {
            reg = (u8 *)g_temp_allocs[i];
            if (reg[0x3D] != 0) {
                counts[reg[0x3F]]++;
                if (read_i16_le(reg + 0x39) == g_map_seed_y &&
                    read_i16_le(reg + 0x3B) == g_map_seed_x) {
                    if (!ovr01_can_toggle_view()) {
                        return;
                    }
                    name = (char *)reg;
                    if (!g_suppress_msgs) {
                        ovr02_show_msg_vga(ovr17_fmt_temp("View %s.", name));
                    }
                    ovr18_draw_action_btn();
                    return;
                }
            }
        }

        if (g_world_flag_90e4 != 0) {
            name = (char *)g_temp_allocs[g_world_flag_90e4 - 1];
            if (ovr18_can_place_stronghold()) {
                ovr02_show_msg_vga(ovr17_fmt_temp("Place %s.", name));
            } else {
                ovr02_show_msg_vga(ovr17_fmt_temp("View %s. (Cannot place)", name));
            }
            g_overview_unlocked = 1;
            ovr18_draw_action_btn();
            return;
        }

        if (g_world_flag_90e5 < g_world_flag_90e3) {
            if (!g_suppress_msgs) {
                if (g_world_flag_90e5 == 0) {
                    ovr02_show_msg_vga("Create baron or baroness.");
                } else {
                    ovr02_show_msg_vga("Create party member.");
                }
            }
            g_overview_unlocked = 1;
            ovr18_draw_action_btn();
            return;
        }
    } else {
        g_suppress_nav_msg = 0;
    }

    ovr18_draw_msg_frame();
}

/* Spawns undead/minion reinforcements for summoner or boss lords. */
void ovr18_spawn_undead_minion(
    i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode)
{
    u8 lord_type;
    u8 unit_type = 0x1A;

    lord_type = ((u8 *)g_temp_allocs[reg_idx])[0x3E];
    if ((read_u16_le(&g_unit_defs[lord_type].extra[0x14]) & 0x0800U) != 0) {
        switch (ovr17_rand_range(5)) {
        case 0: unit_type = 0x13; break;
        case 1: unit_type = 0x19; break;
        case 2: unit_type = 0x06; break;
        case 3:
        case 4: unit_type = 0x1A; break;
        default: break;
        }
        if (mode == 2) {
            ovr15_spawn_unit(sx, sy, tx, ty, unit_type, 10, reg_idx);
        } else {
            ovr15_spawn_unit(
                sx, sy, tx, ty, unit_type,
                ((u8 *)g_temp_allocs[reg_idx])[0xA4],
                reg_idx
            );
        }
    } else {
        if (level <= 5) {
            unit_type = 0x06;
        } else if (level <= 10) {
            unit_type = 0x19;
        } else {
            unit_type = 0x13;
        }
        ovr15_spawn_unit(
            sx, sy, tx, ty, unit_type,
            ((u8 *)g_temp_allocs[reg_idx])[0xA4],
            reg_idx
        );
    }
}

/* Spawns an initial or garrison unit for `reg_idx` by lord class. */
void ovr18_spawn_wave_unit(u8 reg_idx, i16 tx, i16 ty, i16 mode)
{
    u8 *reg;
    i16 sx;
    i16 sy;
    u8 lord_type;

    reg = (u8 *)g_temp_allocs[reg_idx];
    sx = read_i16_le(reg + 0x39);
    sy = read_i16_le(reg + 0x3B);

    switch (reg[0x2F]) {
    case 0: /* Fighter */
        if (ovr17_rand_range(2) == 0) {
            ovr15_spawn_unit(sx, sy, tx, ty, 0, 1, reg_idx);
            if (ovr17_rand_range(2) == 0) {
                ovr15_spawn_unit(sx, sy, tx, ty, 5, 1, reg_idx);
            }
        } else {
            ovr15_spawn_unit(sx, sy, tx, ty, 5, 1, reg_idx);
            if (ovr17_rand_range(2) == 0) {
                ovr15_spawn_unit(sx, sy, tx, ty, 0, 1, reg_idx);
            }
        }
        break;
    case 1: /* Mage */
        ovr15_spawn_unit(sx, sy, tx, ty, 1, 1, reg_idx);
        break;
    case 2: /* Cleric */
        ovr15_spawn_unit(sx, sy, tx, ty, 2, 1, reg_idx);
        break;
    case 3: /* Thief */
        ovr15_spawn_unit(sx, sy, tx, ty, 3, 1, reg_idx);
        break;
    case 4: /* Dwarf */
        ovr15_spawn_unit(sx, sy, tx, ty, 10, 1, reg_idx);
        break;
    case 5: /* Elf */
        ovr15_spawn_unit(sx, sy, tx, ty, 8, 1, reg_idx);
        break;
    case 6: /* Halfling */
        ovr15_spawn_unit(sx, sy, tx, ty, 11, 1, reg_idx);
        break;
    case 0xFF: /* Monster lord */
        lord_type = reg[0x3E];
        if ((read_u16_le(&g_unit_defs[lord_type].extra[0x14]) & 0x0800U) == 0) {
            if ((u8)mode != 0) {
                ovr15_spawn_unit(sx, sy, tx, ty, reg[0x3E], 1, reg_idx);
            } else {
                ovr15_spawn_unit(sx, sy, tx, ty, reg[0x3E], 1, reg_idx);
            }
        }
        break;
    }

    if ((read_u16_le(&g_unit_defs[reg[0x3E]].extra[0x12]) & 0x8000U) != 0) {
        ovr18_spawn_undead_minion(sx, sy, tx, ty, 1, reg_idx, (u8)mode);
    }
}

/* Validates terrain/enemies/distance and places the pending lord's
 * stronghold (`mode == 2` for main castle, else outpost). */
void ovr18_place_stronghold(char mode)
{
    static const char *const reasons[3] = {
        "Strongholds cannot be placed on rivers.",
        "Strongholds cannot be placed over seas.",
        "The ground is too steep.."
    };
    u16 i;
    i16 r;
    u16 min_dist;
    u16 dist;
    u8 flag = 0;
    u8 reg_idx;
    u8 *u;
    u8 *reg;

    for (i = 0; i < g_unit_count; i++) {
        u = (u8 *)g_units + (u32)i * 0x37U;
        if (g_unit_defs[u[0x0D]].stats[0] != 0 &&
            ovr24_tile_to_map_x(read_i16_le(u + 0)) == ovr24_tile_to_map_x(g_map_seed_y) &&
            read_i16_le(u + 2) == g_map_seed_x) {
            ovr33_close_card();
            ovr02_show_msg_vga("A fortress cannot be placed among enemy units.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    for (r = 0; r < (i16)g_temp_alloc_count; r++) {
        reg = (u8 *)g_temp_allocs[r];
        if (reg[0x3D] != 0 &&
            read_i16_le(reg + 0x39) == g_map_seed_y &&
            read_i16_le(reg + 0x3B) == g_map_seed_x) {
            ovr33_close_card();
            ovr02_show_msg_vga("Cannot place another fortress here.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    if (mode == 2) {
        if (!ovr10_tile_flat((i16)(g_map_seed_y - 2), g_map_seed_x) ||
            !ovr10_tile_flat((i16)(g_map_seed_y - 1), g_map_seed_x) ||
            !ovr10_tile_flat(g_map_seed_y,           g_map_seed_x) ||
            !ovr10_tile_flat((i16)(g_map_seed_y + 1), g_map_seed_x)) {
            ovr33_close_card();
            ovr02_show_msg_vga(
                ovr17_fmt_temp(
                    "This location is unsuitable for a main stronghold.  %s",
                    reasons[g_flat_fail_reason - 1]
                )
            );
            g_suppress_nav_msg = 1;
            return;
        }
    } else {
        if (!ovr10_tile_flat((i16)(g_map_seed_y - 1), g_map_seed_x) ||
            !ovr10_tile_flat(g_map_seed_y,           g_map_seed_x)) {
            ovr33_close_card();
            ovr02_show_msg_vga(
                ovr17_fmt_temp(
                    "This location is unsuitable.  %s",
                    reasons[g_flat_fail_reason - 1]
                )
            );
            g_suppress_nav_msg = 1;
            return;
        }
    }

    if (!ovr01_can_toggle_view()) {
        ovr33_close_card();
        ovr02_show_msg_vga("Your stronghold is too far away.");
        g_suppress_nav_msg = 1;
        return;
    }

    if (g_world_flag_90e5 > 1) {
        min_dist = 0xFFFFU;
        for (r = 0; r < (i16)g_temp_alloc_count; r++) {
            reg = (u8 *)g_temp_allocs[r];
            if (reg[0x3D] != 0 && reg[0x3F] == 0) {
                dist = (u16)(abs((int)read_i16_le(reg + 0x39) - (int)g_map_seed_y) +
                             abs((int)read_i16_le(reg + 0x3B) - (int)g_map_seed_x));
                if (dist < min_dist) {
                    min_dist = dist;
                }
            }
        }
        if (min_dist > 30) {
            ovr33_close_card();
            ovr02_show_msg_vga("Your stronghold is too far away.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    reg_idx = (u8)(g_world_flag_90e4 - 1);
    reg = (u8 *)g_temp_allocs[reg_idx];
    write_i16_le(reg + 0x39, g_map_seed_y);
    write_i16_le(reg + 0x3B, g_map_seed_x);
    reg[0x3D] = 1;
    reg[0x89] = (u8)(g_world_flag_90e5 - 1);

    if (mode == 2) {
        reg[0x5A] = 1;
        ovr23_queue_build(0x89, (i16)(g_map_seed_y - 2), g_map_seed_x, &flag, reg_idx);
        ovr18_spawn_wave_unit(reg_idx, g_map_seed_y, g_map_seed_x, 0);
        ovr22_expand_border(reg_idx, &flag);
    } else {
        reg[0x5A] = (u8)mode;
        ovr23_queue_build(
            g_unit_defs[reg[0x3E]].extra[0x21],
            (i16)(g_map_seed_y - 1),
            g_map_seed_x,
            &flag,
            reg_idx
        );
        ovr18_spawn_wave_unit(reg_idx, g_map_seed_y, g_map_seed_x, 0);
    }

    if (g_difficulty > 2) {
        ovr22_expand_border(reg_idx, &flag);
    }
    ovr22_init_region_ai(reg_idx);
    g_world_flag_90e4 = 0;
    ovr21_reset_kingdom_ui();
    ovr33_close_card();
    ovr34_clear_command_mode();
    ovr02_show_msg_vga("");
    if (g_world_flag_9210 == 0) {
        ovr30_spawn_enemy_wave(2);
    }
}

/* Places or clears a building instance in `g_tile_defs` & map grids. */
u16 ovr18_place_bldg(i16 x, i16 y, u8 bldg_id, u8 region_idx)
{
    u16 slot = 0;
    u16 start;
    u16 mx;
    u16 my;
    u8 *td;
    u8 terrain;

    if (bldg_id == 0) {
        if (g_map_objs[(i32)x * 60 + y] < 0xF8U) {
            g_map_objs[(i32)x * 60 + y] = 0;
        } else {
            slot = g_map_objs[(i32)x * 60 + y];
            td = g_tile_defs + (u32)slot * 9U;
            td[0] = 0;
            td[1] = 8;
            td[2] = 0xFF;
            g_map_objs[(i32)x * 60 + y] = 0;
        }
        g_map_flags[(i32)y * 148 + x] &= 0x3FFFU;
        return slot;
    }

    if (g_map_objs[(i32)x * 60 + y] < 0xF8U) {
        slot = 0xF8U;
        while (slot < g_tile_def_count && g_tile_defs[(u32)slot * 9U] != 0) {
            slot++;
        }
        if (slot >= g_tile_def_count) {
            if ((u32)g_tile_def_count + 1U < 0x4B0U) {
                g_tile_def_count++;
            } else {
                start = (u16)(ovr17_rand_range(0x3B8) + 0xF8U);
                slot = start;
                do {
                    u8 cur_bldg = g_tile_defs[(u32)slot * 9U];
                    if (cur_bldg < 248U &&
                        ((read_u16_le(&g_bldg_defs[cur_bldg].props[5]) & 0xA0U) != 0 ||
                         g_bldg_defs[cur_bldg].props[23] == 0 ||
                         g_bldg_defs[cur_bldg].props[23] == 7)) {
                        break;
                    }
                    slot++;
                    if (slot > 0x4AFU) {
                        slot = 0xF8U;
                    }
                } while (slot != start);

                for (mx = 0; mx < 0x94U; mx++) {
                    for (my = 0; my < 0x3CU; my++) {
                        if (g_map_objs[(u32)mx * 60U + my] == slot) {
                            g_map_objs[(u32)mx * 60U + my] = 0;
                        }
                    }
                }
            }
        }
    } else {
        slot = g_map_objs[(i32)x * 60 + y];
    }

    td = g_tile_defs + (u32)slot * 9U;
    td[0] = bldg_id;
    td[1] = 8;
    td[2] = region_idx;
    write_i16_le(td + 4, x);
    write_i16_le(td + 6, y);
    g_map_objs[(i32)x * 60 + y] = slot;
    g_map_flags[(i32)y * 148 + x] =
        (u16)((g_map_flags[(i32)y * 148 + x] & 0x3FFFU) |
              ((u16)g_bldg_defs[bldg_id].props[2] << 14));

    if ((read_u16_le(&g_bldg_defs[bldg_id].props[5]) & 0x40U) == 0) {
        td[8] = 0;
    } else {
        terrain = ovr10_tile_slope_class(x, y);
        if (terrain == 3) {
            td[8] = (u8)(ovr17_rand_range(40) + 30U);
        } else if (terrain == 4) {
            td[8] = (u8)(ovr17_rand_range(80) + 60U);
        } else {
            td[8] = (u8)(ovr17_rand_range(20) + 15U);
        }
    }
    return slot;
}

/* Returns 1 if any unit stands on wrapped tile `(x, y)`. */
u8 ovr18_tile_occupied(i16 x, i16 y)
{
    i16 mx;
    u16 i;
    u8 *u;

    mx = ovr24_tile_to_map_x(x);
    for (i = 0; i < g_unit_count; i++) {
        u = (u8 *)g_units + (u32)i * 0x37U;
        if (ovr24_tile_to_map_x(read_i16_le(u + 0)) == mx &&
            read_i16_le(u + 2) == y) {
            return 1;
        }
    }
    return 0;
}

/* Silently tests whether the current cursor tile can host a fortress. */
u8 ovr18_can_place_stronghold(void)
{
    u16 i;
    i16 r;
    u16 min_dist;
    u16 dist;
    u8 *u;
    u8 *reg;

    if (!ovr01_can_toggle_view()) {
        return 0;
    }

    for (i = 0; i < g_unit_count; i++) {
        u = (u8 *)g_units + (u32)i * 0x37U;
        if (g_unit_defs[u[0x0D]].stats[0] != 0 &&
            ovr24_tile_to_map_x(read_i16_le(u + 0)) == ovr24_tile_to_map_x(g_map_seed_y) &&
            read_i16_le(u + 2) == g_map_seed_x) {
            return 0;
        }
    }

    for (r = 0; r < (i16)g_temp_alloc_count; r++) {
        reg = (u8 *)g_temp_allocs[r];
        if (reg[0x3D] != 0 &&
            read_i16_le(reg + 0x39) == g_map_seed_y &&
            read_i16_le(reg + 0x3B) == g_map_seed_x) {
            return 0;
        }
    }

    if (!ovr10_tile_flat((i16)(g_map_seed_y - 1), g_map_seed_x) ||
        !ovr10_tile_flat(g_map_seed_y,           g_map_seed_x)) {
        return 0;
    }

    if (g_world_flag_90e5 == 1 &&
        (!ovr10_tile_flat((i16)(g_map_seed_y - 2), g_map_seed_x) ||
         !ovr10_tile_flat((i16)(g_map_seed_y + 1), g_map_seed_x))) {
        return 0;
    }

    if (g_world_flag_90e5 > 1) {
        min_dist = 0xFFFFU;
        for (r = 0; r < (i16)g_temp_alloc_count; r++) {
            reg = (u8 *)g_temp_allocs[r];
            if (reg[0x3D] != 0 && reg[0x3F] == 0) {
                dist = (u16)(abs((int)read_i16_le(reg + 0x39) - (int)g_map_seed_y) +
                             abs((int)read_i16_le(reg + 0x3B) - (int)g_map_seed_x));
                if (dist < min_dist) {
                    min_dist = dist;
                }
            }
        }
        if (min_dist > 30) {
            return 0;
        }
    }

    return 1;
}
