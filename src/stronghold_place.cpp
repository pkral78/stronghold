/*
 * stronghold_place.c: Stronghold placement, building-slot allocator, wave unit spawner,
 *                     and overview/action prompt button bar.
 */
#include <stdlib.h>
#include <string.h>
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Draws the action bullet at bottom-left and unlocks overview click. */
void stronghold_draw_action_btn(void)
{
    sprite_blit_rle(engine_ctx().assets.hud_buttons[7], 0xC306U, g_screen_fb);
    g_overview_unlocked = 1;
}

/* Draws the empty/inactive bottom-left message frame icon. */
void stronghold_draw_msg_frame(void)
{
    if (!g_suppress_msgs) {
        sprite_blit_rle(engine_ctx().assets.msg_frame_icon, 0xC306U, g_screen_fb);
    }
}

/* Updates the bottom message/action prompt based on cursor position
 * (View lord, Place pending lord, or Create baron/party member). */
void stronghold_update_nav_nodes(void)
{
    char counts[2];
    char *name;
    i16 i;
    Region *reg;

    g_overview_unlocked = 0;
    if (!g_suppress_nav_msg && !g_suppress_msgs) {
        memset(counts, 0, sizeof(counts));
        for (i = 0; i < (i16)engine_ctx().world.region_count; i++) {
            reg = engine_ctx().world.regions[i].get();
            if (reg->is_active != 0) {
                counts[reg->side]++;
                if (reg->castle_x == engine_ctx().world.map_seed_y &&
                    reg->castle_y == engine_ctx().world.map_seed_x) {
                    if (!hud_can_toggle_view()) {
                        return;
                    }
                    name = reg->name;
                    if (!g_suppress_msgs) {
                        msg_show_vga(res_fmt_temp("View %s.", name));
                    }
                    stronghold_draw_action_btn();
                    return;
                }
            }
        }

        if (engine_ctx().world.pending_place_reg != 0) {
            name = engine_ctx().world.regions[engine_ctx().world.pending_place_reg - 1]->name;
            if (stronghold_can_place()) {
                msg_show_vga(res_fmt_temp("Place %s.", name));
            } else {
                msg_show_vga(res_fmt_temp("View %s. (Cannot place)", name));
            }
            g_overview_unlocked = 1;
            stronghold_draw_action_btn();
            return;
        }

        if (engine_ctx().world.player_party_count < engine_ctx().world.max_party_members) {
            if (!g_suppress_msgs) {
                if (engine_ctx().world.player_party_count == 0) {
                    msg_show_vga("Create baron or baroness.");
                } else {
                    msg_show_vga("Create party member.");
                }
            }
            g_overview_unlocked = 1;
            stronghold_draw_action_btn();
            return;
        }
    } else {
        g_suppress_nav_msg = 0;
    }

    stronghold_draw_msg_frame();
}

/* Spawns undead/minion reinforcements for summoner or boss lords. */
void stronghold_spawn_undead_minion(
    i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode)
{
    u8 lord_type;
    u8 unit_type = 0x1A;

    lord_type = engine_ctx().world.regions[reg_idx]->unit_type;
    if ((kUnitDefs[lord_type].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        switch (res_rand_range(5)) {
        case 0: unit_type = 0x13; break;
        case 1: unit_type = 0x19; break;
        case 2: unit_type = 0x06; break;
        case 3:
        case 4: unit_type = 0x1A; break;
        default: break;
        }
        if (mode == 2) {
            unit_spawn(sx, sy, tx, ty, unit_type, 10, reg_idx);
        } else {
            unit_spawn(
                sx, sy, tx, ty, unit_type,
                engine_ctx().world.regions[reg_idx]->unit_size_cap,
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
        unit_spawn(
            sx, sy, tx, ty, unit_type,
            engine_ctx().world.regions[reg_idx]->unit_size_cap,
            reg_idx
        );
    }
}

/* Spawns an initial or garrison unit for `reg_idx` by lord class. */
void stronghold_spawn_wave_unit(u8 reg_idx, i16 tx, i16 ty, i16 mode)
{
    Region *reg;
    i16 sx;
    i16 sy;
    u8 lord_type;

    reg = engine_ctx().world.regions[reg_idx].get();
    sx = reg->castle_x;
    sy = reg->castle_y;

    switch ((u8)reg->char_class) {
    case 0: /* Fighter */
        if (res_rand_range(2) == 0) {
            unit_spawn(sx, sy, tx, ty, 0, 1, reg_idx);
            if (res_rand_range(2) == 0) {
                unit_spawn(sx, sy, tx, ty, 5, 1, reg_idx);
            }
        } else {
            unit_spawn(sx, sy, tx, ty, 5, 1, reg_idx);
            if (res_rand_range(2) == 0) {
                unit_spawn(sx, sy, tx, ty, 0, 1, reg_idx);
            }
        }
        break;
    case 1: /* Mage */
        unit_spawn(sx, sy, tx, ty, 1, 1, reg_idx);
        break;
    case 2: /* Cleric */
        unit_spawn(sx, sy, tx, ty, 2, 1, reg_idx);
        break;
    case 3: /* Thief */
        unit_spawn(sx, sy, tx, ty, 3, 1, reg_idx);
        break;
    case 4: /* Dwarf */
        unit_spawn(sx, sy, tx, ty, 10, 1, reg_idx);
        break;
    case 5: /* Elf */
        unit_spawn(sx, sy, tx, ty, 8, 1, reg_idx);
        break;
    case 6: /* Halfling */
        unit_spawn(sx, sy, tx, ty, 11, 1, reg_idx);
        break;
    case 0xFF: /* Monster lord */
        lord_type = reg->unit_type;
        if ((kUnitDefs[lord_type].flags3 & UDEF3_BOSS_MINDARK) == 0) {
            if ((u8)mode != 0) {
                unit_spawn(sx, sy, tx, ty, reg->unit_type, 1, reg_idx);
            } else {
                unit_spawn(sx, sy, tx, ty, reg->unit_type, 1, reg_idx);
            }
        }
        break;
    }

    if ((kUnitDefs[reg->unit_type].flags2 & UDEF2_SPAWN_UNDEAD) != 0) {
        stronghold_spawn_undead_minion(sx, sy, tx, ty, 1, reg_idx, (u8)mode);
    }
}

/* Validates terrain/enemies/distance and places the pending lord's
 * stronghold (`mode == 2` for main castle, else outpost). */
void place_stronghold(char mode)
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
    Unit *u;
    Region *reg;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(engine_ctx().world.map_seed_y) &&
            u->y == engine_ctx().world.map_seed_x) {
            unit_card_close();
            msg_show_vga("A fortress cannot be placed among enemy units.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    for (r = 0; r < (i16)engine_ctx().world.region_count; r++) {
        reg = engine_ctx().world.regions[r].get();
        if (reg->is_active != 0 &&
            reg->castle_x == engine_ctx().world.map_seed_y &&
            reg->castle_y == engine_ctx().world.map_seed_x) {
            unit_card_close();
            msg_show_vga("Cannot place another fortress here.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    if (mode == 2) {
        if (!render3d_tile_flat((i16)(engine_ctx().world.map_seed_y - 2), engine_ctx().world.map_seed_x) ||
            !render3d_tile_flat((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x) ||
            !render3d_tile_flat(engine_ctx().world.map_seed_y,           engine_ctx().world.map_seed_x) ||
            !render3d_tile_flat((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x)) {
            unit_card_close();
            msg_show_vga(
                res_fmt_temp(
                    "This location is unsuitable for a main stronghold.  %s",
                    reasons[engine_ctx().world.flat_fail_reason - 1]
                )
            );
            g_suppress_nav_msg = 1;
            return;
        }
    } else {
        if (!render3d_tile_flat((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x) ||
            !render3d_tile_flat(engine_ctx().world.map_seed_y,           engine_ctx().world.map_seed_x)) {
            unit_card_close();
            msg_show_vga(
                res_fmt_temp(
                    "This location is unsuitable.  %s",
                    reasons[engine_ctx().world.flat_fail_reason - 1]
                )
            );
            g_suppress_nav_msg = 1;
            return;
        }
    }

    if (!hud_can_toggle_view()) {
        unit_card_close();
        msg_show_vga("Your stronghold is too far away.");
        g_suppress_nav_msg = 1;
        return;
    }

    if (engine_ctx().world.player_party_count > 1) {
        min_dist = 0xFFFFU;
        for (r = 0; r < (i16)engine_ctx().world.region_count; r++) {
            reg = engine_ctx().world.regions[r].get();
            if (reg->is_active != 0 && reg->side == 0) {
                dist = (u16)(abs((int)reg->castle_x - (int)engine_ctx().world.map_seed_y) +
                             abs((int)reg->castle_y - (int)engine_ctx().world.map_seed_x));
                if (dist < min_dist) {
                    min_dist = dist;
                }
            }
        }
        if (min_dist > 30) {
            unit_card_close();
            msg_show_vga("Your stronghold is too far away.");
            g_suppress_nav_msg = 1;
            return;
        }
    }

    reg_idx = (u8)(engine_ctx().world.pending_place_reg - 1);
    reg = engine_ctx().world.regions[reg_idx].get();
    reg->castle_x = engine_ctx().world.map_seed_y;
    reg->castle_y = engine_ctx().world.map_seed_x;
    reg->is_active = 1;
    reg->party_idx = (u8)(engine_ctx().world.player_party_count - 1);

    if (mode == 2) {
        reg->place_mode = 1;
        build_queue(0x89, (i16)(engine_ctx().world.map_seed_y - 2), engine_ctx().world.map_seed_x, &flag, reg_idx);
        stronghold_spawn_wave_unit(reg_idx, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0);
        region_expand_border(reg_idx, &flag);
    } else {
        reg->place_mode = (u8)mode;
        build_queue(
            kUnitDefs[reg->unit_type].stronghold_bldg_id,
            (i16)(engine_ctx().world.map_seed_y - 1),
            engine_ctx().world.map_seed_x,
            &flag,
            reg_idx
        );
        stronghold_spawn_wave_unit(reg_idx, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0);
    }

    if (engine_ctx().world.difficulty > 2) {
        region_expand_border(reg_idx, &flag);
    }
    region_init_ai(reg_idx);
    engine_ctx().world.pending_place_reg = 0;
    kingdom_reset_ui();
    unit_card_close();
    cmd_clear_mode();
    msg_show_vga("");
    if (engine_ctx().world.enemy_wave == 0) {
        enemy_spawn_wave(2);
    }
}

/* Places or clears a building instance in `engine_ctx().world.tile_defs` & map grids. */
u16 place_bldg(i16 x, i16 y, u8 bldg_id, u8 region_idx)
{
    u16 slot = 0;
    u16 start;
    u16 mx;
    u16 my;
    TileDef *td;
    u8 terrain;

    if (bldg_id == 0) {
        if (engine_ctx().world.map_objs[(i32)x * 60 + y] < 0xF8U) {
            engine_ctx().world.map_objs[(i32)x * 60 + y] = 0;
        } else {
            slot = engine_ctx().world.map_objs[(i32)x * 60 + y];
            td = &engine_ctx().world.tile_defs[slot];
            td->bldg_id = 0;
            td->condition = 8;
            td->region_idx = 0xFF;
            engine_ctx().world.map_objs[(i32)x * 60 + y] = 0;
        }
        engine_ctx().world.map_flags[(i32)y * 148 + x] &= 0x3FFFU;
        return slot;
    }

    if (engine_ctx().world.map_objs[(i32)x * 60 + y] < 0xF8U) {
        slot = 0xF8U;
        while (slot < engine_ctx().world.tile_def_count && engine_ctx().world.tile_defs[slot].bldg_id != 0) {
            slot++;
        }
        if (slot >= engine_ctx().world.tile_def_count) {
            if ((u32)engine_ctx().world.tile_def_count + 1U < 0x4B0U) {
                engine_ctx().world.tile_def_count++;
            } else {
                start = (u16)(res_rand_range(0x3B8) + 0xF8U);
                slot = start;
                do {
                    u8 cur_bldg = engine_ctx().world.tile_defs[slot].bldg_id;
                    if (cur_bldg < 248U &&
                        ((kBldgDefs[cur_bldg].flags & (BLDG_FLAG_TREE | BLDG_FLAG_FARM)) != 0 ||
                         kBldgDefs[cur_bldg].group_id == 0 ||
                         kBldgDefs[cur_bldg].group_id == 7)) {
                        break;
                    }
                    slot++;
                    if (slot > 0x4AFU) {
                        slot = 0xF8U;
                    }
                } while (slot != start);

                for (mx = 0; mx < 0x94U; mx++) {
                    for (my = 0; my < 0x3CU; my++) {
                        if (engine_ctx().world.map_objs[(u32)mx * 60U + my] == slot) {
                            engine_ctx().world.map_objs[(u32)mx * 60U + my] = 0;
                        }
                    }
                }
            }
        }
    } else {
        slot = engine_ctx().world.map_objs[(i32)x * 60 + y];
    }

    td = &engine_ctx().world.tile_defs[slot];
    td->bldg_id = bldg_id;
    td->condition = 8;
    td->region_idx = region_idx;
    td->x = x;
    td->y = y;
    engine_ctx().world.map_objs[(i32)x * 60 + y] = slot;
    engine_ctx().world.map_flags[(i32)y * 148 + x] =
        (u16)((engine_ctx().world.map_flags[(i32)y * 148 + x] & 0x3FFFU) |
              ((u16)kBldgDefs[bldg_id].wall_flags << 14));

    if ((kBldgDefs[bldg_id].flags & BLDG_FLAG_MINE) == 0) {
        td->mine_timer = 0;
    } else {
        terrain = render3d_tile_slope_class(x, y);
        if (terrain == 3) {
            td->mine_timer = (u8)(res_rand_range(40) + 30U);
        } else if (terrain == 4) {
            td->mine_timer = (u8)(res_rand_range(80) + 60U);
        } else {
            td->mine_timer = (u8)(res_rand_range(20) + 15U);
        }
    }
    return slot;
}

/* Returns 1 if any unit stands on wrapped tile `(x, y)`. */
u8 place_tile_occupied(i16 x, i16 y)
{
    i16 mx;
    u16 i;
    Unit *u;

    mx = offscreen_tile_to_map_x(x);
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if (offscreen_tile_to_map_x(u->x) == mx && u->y == y) {
            return 1;
        }
    }
    return 0;
}

/* Silently tests whether the current cursor tile can host a fortress. */
u8 stronghold_can_place(void)
{
    u16 i;
    i16 r;
    u16 min_dist;
    u16 dist;
    Unit *u;
    Region *reg;

    if (!hud_can_toggle_view()) {
        return 0;
    }

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(engine_ctx().world.map_seed_y) &&
            u->y == engine_ctx().world.map_seed_x) {
            return 0;
        }
    }

    for (r = 0; r < (i16)engine_ctx().world.region_count; r++) {
        reg = engine_ctx().world.regions[r].get();
        if (reg->is_active != 0 &&
            reg->castle_x == engine_ctx().world.map_seed_y &&
            reg->castle_y == engine_ctx().world.map_seed_x) {
            return 0;
        }
    }

    if (!render3d_tile_flat((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x) ||
        !render3d_tile_flat(engine_ctx().world.map_seed_y,           engine_ctx().world.map_seed_x)) {
        return 0;
    }

    if (engine_ctx().world.player_party_count == 1 &&
        (!render3d_tile_flat((i16)(engine_ctx().world.map_seed_y - 2), engine_ctx().world.map_seed_x) ||
         !render3d_tile_flat((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x))) {
        return 0;
    }

    if (engine_ctx().world.player_party_count > 1) {
        min_dist = 0xFFFFU;
        for (r = 0; r < (i16)engine_ctx().world.region_count; r++) {
            reg = engine_ctx().world.regions[r].get();
            if (reg->is_active != 0 && reg->side == 0) {
                dist = (u16)(abs((int)reg->castle_x - (int)engine_ctx().world.map_seed_y) +
                             abs((int)reg->castle_y - (int)engine_ctx().world.map_seed_x));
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

} // namespace stronghold
