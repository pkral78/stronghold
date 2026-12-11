/*
 * OVR_18: Stronghold placement, building-slot allocator, wave unit spawner,
 *         and overview/action prompt button bar.
 * Original overlay 18 (seg 0x4796, 4,889 bytes, 9 functions).
 */
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* ------------------------------------------------------------------ *
 * 0000: ovr18_draw_action_btn  (thunk 06)                            *
 * Draws the action bullet at bottom-left and unlocks overview click. *
 * ------------------------------------------------------------------ */
void far ovr18_draw_action_btn(void)
{
    ovr06_blit_rle(g_res_89a9[7], 0xC306U, VGA_SEG);
    g_overview_unlocked = 1;
}

/* ------------------------------------------------------------------ *
 * 0027: ovr18_draw_msg_frame  (thunk 07)                             *
 * Draws the empty/inactive bottom-left message frame icon.           *
 * ------------------------------------------------------------------ */
void far ovr18_draw_msg_frame(void)
{
    if (!g_suppress_msgs) {
        ovr06_blit_rle(g_res_90a8, 0xC306U, VGA_SEG);
    }
}

/* ------------------------------------------------------------------ *
 * 0051: ovr18_update_nav_nodes  (thunk 00)                           *
 * Updates the bottom message/action prompt based on cursor position  *
 * (View lord, Place pending lord, or Create baron/party member).     *
 * ------------------------------------------------------------------ */
void far ovr18_update_nav_nodes(void)
{
    char counts[2];
    char far *name;
    int i;
    byte far *reg;

    g_overview_unlocked = 0;
    if (!g_suppress_nav_msg && !g_suppress_msgs) {
        memset(counts, 0, sizeof(counts));
        for (i = 0; i < (int)g_temp_alloc_count; i++) {
            reg = (byte far *)g_temp_allocs[i];
            if (reg[0x3D] != 0) {
                counts[reg[0x3F]]++;
                if (*(int far *)(reg + 0x39) == g_map_seed_y &&
                    *(int far *)(reg + 0x3B) == g_map_seed_x) {
                    if (!ovr01_can_toggle_view()) {
                        return;
                    }
                    name = (char far *)reg;
                    if (!g_suppress_msgs) {
                        ovr02_show_msg_vga(ovr17_fmt_temp("View %s.", name));
                    }
                    ovr18_draw_action_btn();
                    return;
                }
            }
        }

        if (g_world_flag_90e4 != 0) {
            name = (char far *)g_temp_allocs[g_world_flag_90e4 - 1];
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

/* ------------------------------------------------------------------ *
 * 0251: ovr18_spawn_undead_minion  (thunk 08)                        *
 * Spawns undead/minion reinforcements for summoner or boss lords.    *
 * ------------------------------------------------------------------ */
void far ovr18_spawn_undead_minion(
    int sx, int sy, int tx, int ty, byte level, byte reg_idx, byte mode)
{
    byte lord_type;
    byte unit_type;

    lord_type = ((byte far *)g_temp_allocs[reg_idx])[0x3E];
    if ((*(word far *)(&g_unit_defs[lord_type].extra[0x14]) & 0x0800) != 0) {
        switch (ovr17_rand_range(5)) {
        case 0: unit_type = 0x13; break;
        case 1: unit_type = 0x19; break;
        case 2: unit_type = 0x06; break;
        case 3:
        case 4: unit_type = 0x1A; break;
        }
        if (mode == 2) {
            ovr15_spawn_unit(sx, sy, tx, ty, unit_type, 10, reg_idx);
        } else {
            ovr15_spawn_unit(
                sx, sy, tx, ty, unit_type,
                ((byte far *)g_temp_allocs[reg_idx])[0xA4],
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
            ((byte far *)g_temp_allocs[reg_idx])[0xA4],
            reg_idx
        );
    }
}

/* ------------------------------------------------------------------ *
 * 0382: ovr18_spawn_wave_unit  (thunk 02)                            *
 * Spawns an initial or garrison unit for `reg_idx` by lord class.    *
 * ------------------------------------------------------------------ */
void far ovr18_spawn_wave_unit(byte reg_idx, int tx, int ty, int mode)
{
    byte far *reg;
    int sx;
    int sy;
    byte lord_type;

    reg = (byte far *)g_temp_allocs[reg_idx];
    sx = *(int far *)(reg + 0x39);
    sy = *(int far *)(reg + 0x3B);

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
        if ((*(word far *)(&g_unit_defs[lord_type].extra[0x14]) & 0x0800) == 0) {
            if ((byte)mode != 0) {
                ovr15_spawn_unit(sx, sy, tx, ty, reg[0x3E], 1, reg_idx);
            } else {
                ovr15_spawn_unit(sx, sy, tx, ty, reg[0x3E], 1, reg_idx);
            }
        }
        break;
    }

    if ((*(word far *)(&g_unit_defs[reg[0x3E]].extra[0x12]) & 0x8000U) != 0) {
        ovr18_spawn_undead_minion(sx, sy, tx, ty, 1, reg_idx, (byte)mode);
    }
}

/* ------------------------------------------------------------------ *
 * 05f2: ovr18_place_stronghold  (thunk 01)                           *
 * Validates terrain/enemies/distance and places the pending lord's   *
 * stronghold (`mode == 2` for main castle, else outpost).            *
 * ------------------------------------------------------------------ */
void far ovr18_place_stronghold(char mode)
{
    char far *reasons[3] = {
        "Strongholds cannot be placed on rivers.",
        "Strongholds cannot be placed over seas.",
        "The ground is too steep.."
    };
    word i;
    int r;
    word min_dist;
    word dist;
    byte flag;
    byte reg_idx;
    byte far *u;
    byte far *reg;

    for (i = 0; i < g_unit_count; i++) {
        u = (byte far *)g_units + i * 0x37;
        if (g_unit_defs[u[0x0D]].stats[0] != 0 &&
            ovr24_tile_to_map_x(*(int far *)(u + 0)) == ovr24_tile_to_map_x(g_map_seed_y) &&
            *(int far *)(u + 2) == g_map_seed_x) {
            ovr33_close_card();
            ovr02_show_msg_vga("A fortress cannot be placed among enemy units.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    for (r = 0; r < (int)g_temp_alloc_count; r++) {
        reg = (byte far *)g_temp_allocs[r];
        if (reg[0x3D] != 0 &&
            *(int far *)(reg + 0x39) == g_map_seed_y &&
            *(int far *)(reg + 0x3B) == g_map_seed_x) {
            ovr33_close_card();
            ovr02_show_msg_vga("Cannot place another fortress here.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    if (mode == 2) {
        if (!ovr10_tile_flat(g_map_seed_y - 2, g_map_seed_x) ||
            !ovr10_tile_flat(g_map_seed_y - 1, g_map_seed_x) ||
            !ovr10_tile_flat(g_map_seed_y,     g_map_seed_x) ||
            !ovr10_tile_flat(g_map_seed_y + 1, g_map_seed_x)) {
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
        if (!ovr10_tile_flat(g_map_seed_y - 1, g_map_seed_x) ||
            !ovr10_tile_flat(g_map_seed_y,     g_map_seed_x)) {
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
        for (r = 0; r < (int)g_temp_alloc_count; r++) {
            reg = (byte far *)g_temp_allocs[r];
            if (reg[0x3D] != 0 && reg[0x3F] == 0) {
                dist = (word)(abs(*(int far *)(reg + 0x39) - g_map_seed_y) +
                              abs(*(int far *)(reg + 0x3B) - g_map_seed_x));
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

    reg_idx = (byte)(g_world_flag_90e4 - 1);
    reg = (byte far *)g_temp_allocs[reg_idx];
    *(int far *)(reg + 0x39) = g_map_seed_y;
    *(int far *)(reg + 0x3B) = g_map_seed_x;
    reg[0x3D] = 1;
    reg[0x89] = (byte)(g_world_flag_90e5 - 1);

    if (mode == 2) {
        reg[0x5A] = 1;
        ovr23_queue_build(0x89, g_map_seed_y - 2, g_map_seed_x, &flag, reg_idx);
        ovr18_spawn_wave_unit(reg_idx, g_map_seed_y, g_map_seed_x, 0);
        ovr22_expand_border(reg_idx, &flag);
    } else {
        reg[0x5A] = (byte)mode;
        ovr23_queue_build(
            g_unit_defs[reg[0x3E]].extra[0x21],
            g_map_seed_y - 1,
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

/* ------------------------------------------------------------------ *
 * 0bf4: ovr18_place_bldg  (thunk 04)                                 *
 * Places or clears a building instance in `g_tile_defs` & map grids. *
 * ------------------------------------------------------------------ */
word far ovr18_place_bldg(int x, int y, byte bldg_id, byte region_idx)
{
    word slot;
    word start;
    word mx;
    word my;
    byte far *td;
    byte terrain;

    if (bldg_id == 0) {
        if (g_map_objs[x * 60 + y] < 0xF8) {
            g_map_objs[x * 60 + y] = 0;
        } else {
            slot = g_map_objs[x * 60 + y];
            td = g_tile_defs + slot * 9;
            td[0] = 0;
            td[1] = 8;
            td[2] = 0xFF;
            g_map_objs[x * 60 + y] = 0;
        }
        g_map_flags[y * 148 + x] &= 0x3FFFU;
        return slot;
    }

    if (g_map_objs[x * 60 + y] < 0xF8) {
        slot = 0xF8;
        while (slot < g_tile_def_count && g_tile_defs[slot * 9] != 0) {
            slot++;
        }
        if (slot >= g_tile_def_count) {
            if (g_tile_def_count + 1 < 0x4B0) {
                g_tile_def_count++;
            } else {
                start = (word)ovr17_rand_range(0x3B8) + 0xF8;
                slot = start;
                do {
                    if ((*(word far *)(&g_bldg_defs[slot].props[5]) & 0xA0) != 0 ||
                        g_bldg_defs[slot].props[23] == 0 ||
                        g_bldg_defs[slot].props[23] == 7) {
                        break;
                    }
                    slot++;
                    if (slot > 0x4AF) {
                        slot = 0xF8;
                    }
                } while (slot != start);

                for (mx = 0; mx < 0x94; mx++) {
                    for (my = 0; my < 0x3C; my++) {
                        if (g_map_objs[mx * 60 + my] == slot) {
                            g_map_objs[mx * 60 + my] = 0;
                        }
                    }
                }
            }
        }
    } else {
        slot = g_map_objs[x * 60 + y];
    }

    td = g_tile_defs + slot * 9;
    td[0] = bldg_id;
    td[1] = 8;
    td[2] = region_idx;
    *(int far *)(td + 4) = x;
    *(int far *)(td + 6) = y;
    g_map_objs[x * 60 + y] = slot;
    g_map_flags[y * 148 + x] =
        (g_map_flags[y * 148 + x] & 0x3FFFU) | ((word)g_bldg_defs[bldg_id].props[2] << 14);

    if ((*(word far *)(&g_bldg_defs[bldg_id].props[5]) & 0x40) == 0) {
        td[8] = 0;
    } else {
        terrain = ovr10_tile_slope_class(x, y);
        if (terrain == 3) {
            td[8] = (byte)(ovr17_rand_range(40) + 30);
        } else if (terrain == 4) {
            td[8] = (byte)(ovr17_rand_range(80) + 60);
        } else {
            td[8] = (byte)(ovr17_rand_range(20) + 15);
        }
    }
    return slot;
}

/* ------------------------------------------------------------------ *
 * 1022: ovr18_tile_occupied  (thunk 03)                              *
 * Returns 1 if any unit stands on wrapped tile `(x, y)`.             *
 * ------------------------------------------------------------------ */
byte far ovr18_tile_occupied(int x, int y)
{
    int mx;
    word i;
    byte far *u;

    mx = ovr24_tile_to_map_x(x);
    for (i = 0; i < g_unit_count; i++) {
        u = (byte far *)g_units + i * 0x37;
        if (ovr24_tile_to_map_x(*(int far *)(u + 0)) == mx &&
            *(int far *)(u + 2) == y) {
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ *
 * 1092: ovr18_can_place_stronghold  (thunk 05)                       *
 * Silently tests whether the current cursor tile can host a fortress.*
 * ------------------------------------------------------------------ */
byte far ovr18_can_place_stronghold(void)
{
    word i;
    int r;
    word min_dist;
    word dist;
    byte far *u;
    byte far *reg;

    if (!ovr01_can_toggle_view()) {
        return 0;
    }

    for (i = 0; i < g_unit_count; i++) {
        u = (byte far *)g_units + i * 0x37;
        if (g_unit_defs[u[0x0D]].stats[0] != 0 &&
            ovr24_tile_to_map_x(*(int far *)(u + 0)) == ovr24_tile_to_map_x(g_map_seed_y) &&
            *(int far *)(u + 2) == g_map_seed_x) {
            return 0;
        }
    }

    for (r = 0; r < (int)g_temp_alloc_count; r++) {
        reg = (byte far *)g_temp_allocs[r];
        if (reg[0x3D] != 0 &&
            *(int far *)(reg + 0x39) == g_map_seed_y &&
            *(int far *)(reg + 0x3B) == g_map_seed_x) {
            return 0;
        }
    }

    if (!ovr10_tile_flat(g_map_seed_y - 1, g_map_seed_x) ||
        !ovr10_tile_flat(g_map_seed_y,     g_map_seed_x)) {
        return 0;
    }

    if (g_world_flag_90e5 == 1 &&
        (!ovr10_tile_flat(g_map_seed_y - 2, g_map_seed_x) ||
         !ovr10_tile_flat(g_map_seed_y + 1, g_map_seed_x))) {
        return 0;
    }

    if (g_world_flag_90e5 > 1) {
        min_dist = 0xFFFFU;
        for (r = 0; r < (int)g_temp_alloc_count; r++) {
            reg = (byte far *)g_temp_allocs[r];
            if (reg[0x3D] != 0 && reg[0x3F] == 0) {
                dist = (word)(abs(*(int far *)(reg + 0x39) - g_map_seed_y) +
                              abs(*(int far *)(reg + 0x3B) - g_map_seed_x));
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
