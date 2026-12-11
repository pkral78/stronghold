/*
 * stronghold_place.c: Stronghold placement, building-slot allocator, wave unit spawner,
 *                     and overview/action prompt button bar.
 */
#include <stdlib.h>
#include <string.h>
#include "strong.hpp"
namespace stronghold {

/* Draws the action bullet at bottom-left and unlocks overview click. */
void stronghold_draw_action_btn(GameApp &app)
{
    sprite_blit_rle(app, app.assets.hud_buttons[7], 0xC306U, app.screen_fb());
    app.hud.overview_unlocked = 1;
}

/* Draws the empty/inactive bottom-left message frame icon. */
void stronghold_draw_msg_frame(GameApp &app)
{
    if (!app.config.suppress_msgs) {
        sprite_blit_rle(app, app.assets.msg_frame_icon, 0xC306U, app.screen_fb());
    }
}

/* Updates the bottom message/action prompt based on cursor position
 * (View lord, Place pending lord, or Create baron/party member). */
void stronghold_update_nav_nodes(GameApp &app)
{
    char counts[2];
    char *name;
    i16 i;
    Region *reg;

    app.hud.overview_unlocked = 0;
    if (!app.config.suppress_nav_msg && !app.config.suppress_msgs) {
        memset(counts, 0, sizeof(counts));
        for (i = 0; i < (i16)app.world.region_count; i++) {
            reg = app.world.regions[i].get();
            if (reg->is_active != 0) {
                counts[reg->side]++;
                if (reg->castle_x == app.world.map_seed_y &&
                    reg->castle_y == app.world.map_seed_x) {
                    if (!hud_can_toggle_view(app)) {
                        return;
                    }
                    name = reg->name;
                    if (!app.config.suppress_msgs) {
                        msg_show_vga(app, app.assets.fmt_temp("View %s.", name));
                    }
                    stronghold_draw_action_btn(app);
                    return;
                }
            }
        }

        if (app.world.pending_place_reg != 0) {
            name = app.world.regions[app.world.pending_place_reg - 1]->name;
            if (stronghold_can_place(app)) {
                msg_show_vga(app, app.assets.fmt_temp("Place %s.", name));
            } else {
                msg_show_vga(app, app.assets.fmt_temp("View %s. (Cannot place)", name));
            }
            app.hud.overview_unlocked = 1;
            stronghold_draw_action_btn(app);
            return;
        }

        if (app.world.player_party_count < app.world.max_party_members) {
            if (!app.config.suppress_msgs) {
                if (app.world.player_party_count == 0) {
                    msg_show_vga(app, "Create baron or baroness.");
                } else {
                    msg_show_vga(app, "Create party member.");
                }
            }
            app.hud.overview_unlocked = 1;
            stronghold_draw_action_btn(app);
            return;
        }
    } else {
        app.config.suppress_nav_msg = 0;
    }

    stronghold_draw_msg_frame(app);
}

/* Spawns undead/minion reinforcements for summoner or boss lords. */
void stronghold_spawn_undead_minion(GameApp &app, 
    i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode)
{
    u8 lord_type;
    u8 unit_type = 0x1A;

    lord_type = app.world.regions[reg_idx]->unit_type;
    if ((kUnitDefs[lord_type].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        switch (app.engine.rand_range(5)) {
        case 0: unit_type = 0x13; break;
        case 1: unit_type = 0x19; break;
        case 2: unit_type = 0x06; break;
        case 3:
        case 4: unit_type = 0x1A; break;
        default: break;
        }
        if (mode == 2) {
            unit_spawn(app, sx, sy, tx, ty, unit_type, 10, reg_idx);
        } else {
            unit_spawn(app, 
                sx, sy, tx, ty, unit_type,
                app.world.regions[reg_idx]->unit_size_cap,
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
        unit_spawn(app, 
            sx, sy, tx, ty, unit_type,
            app.world.regions[reg_idx]->unit_size_cap,
            reg_idx
        );
    }
}

/* Spawns an initial or garrison unit for `reg_idx` by lord class. */
void stronghold_spawn_wave_unit(GameApp &app, u8 reg_idx, i16 tx, i16 ty, i16 mode)
{
    Region *reg;
    i16 sx;
    i16 sy;
    u8 lord_type;

    reg = app.world.regions[reg_idx].get();
    sx = reg->castle_x;
    sy = reg->castle_y;

    switch ((u8)reg->char_class) {
    case 0: /* Fighter */
        if (app.engine.rand_range(2) == 0) {
            unit_spawn(app, sx, sy, tx, ty, 0, 1, reg_idx);
            if (app.engine.rand_range(2) == 0) {
                unit_spawn(app, sx, sy, tx, ty, 5, 1, reg_idx);
            }
        } else {
            unit_spawn(app, sx, sy, tx, ty, 5, 1, reg_idx);
            if (app.engine.rand_range(2) == 0) {
                unit_spawn(app, sx, sy, tx, ty, 0, 1, reg_idx);
            }
        }
        break;
    case 1: /* Mage */
        unit_spawn(app, sx, sy, tx, ty, 1, 1, reg_idx);
        break;
    case 2: /* Cleric */
        unit_spawn(app, sx, sy, tx, ty, 2, 1, reg_idx);
        break;
    case 3: /* Thief */
        unit_spawn(app, sx, sy, tx, ty, 3, 1, reg_idx);
        break;
    case 4: /* Dwarf */
        unit_spawn(app, sx, sy, tx, ty, 10, 1, reg_idx);
        break;
    case 5: /* Elf */
        unit_spawn(app, sx, sy, tx, ty, 8, 1, reg_idx);
        break;
    case 6: /* Halfling */
        unit_spawn(app, sx, sy, tx, ty, 11, 1, reg_idx);
        break;
    case 0xFF: /* Monster lord */
        lord_type = reg->unit_type;
        if ((kUnitDefs[lord_type].flags3 & UDEF3_BOSS_MINDARK) == 0) {
            if ((u8)mode != 0) {
                unit_spawn(app, sx, sy, tx, ty, reg->unit_type, 1, reg_idx);
            } else {
                unit_spawn(app, sx, sy, tx, ty, reg->unit_type, 1, reg_idx);
            }
        }
        break;
    }

    if ((kUnitDefs[reg->unit_type].flags2 & UDEF2_SPAWN_UNDEAD) != 0) {
        stronghold_spawn_undead_minion(app, sx, sy, tx, ty, 1, reg_idx, (u8)mode);
    }
}

/* Validates terrain/enemies/distance and places the pending lord's
 * stronghold (`mode == 2` for main castle, else outpost). */
void place_stronghold(GameApp &app, char mode)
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

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(app.world.map_seed_y) &&
            u->y == app.world.map_seed_x) {
            unit_card_close(app);
            msg_show_vga(app, "A fortress cannot be placed among enemy units.");
            app.config.suppress_nav_msg = 1;
            return;
        }
    }

    for (r = 0; r < (i16)app.world.region_count; r++) {
        reg = app.world.regions[r].get();
        if (reg->is_active != 0 &&
            reg->castle_x == app.world.map_seed_y &&
            reg->castle_y == app.world.map_seed_x) {
            unit_card_close(app);
            msg_show_vga(app, "Cannot place another fortress here.");
            app.config.suppress_nav_msg = 1;
            return;
        }
    }

    if (mode == 2) {
        if (!render3d_tile_flat(app, (i16)(app.world.map_seed_y - 2), app.world.map_seed_x) ||
            !render3d_tile_flat(app, (i16)(app.world.map_seed_y - 1), app.world.map_seed_x) ||
            !render3d_tile_flat(app, app.world.map_seed_y,           app.world.map_seed_x) ||
            !render3d_tile_flat(app, (i16)(app.world.map_seed_y + 1), app.world.map_seed_x)) {
            unit_card_close(app);
            msg_show_vga(app, 
                app.assets.fmt_temp(
                    "This location is unsuitable for a main stronghold.  %s",
                    reasons[app.world.flat_fail_reason - 1]
                )
            );
            app.config.suppress_nav_msg = 1;
            return;
        }
    } else {
        if (!render3d_tile_flat(app, (i16)(app.world.map_seed_y - 1), app.world.map_seed_x) ||
            !render3d_tile_flat(app, app.world.map_seed_y,           app.world.map_seed_x)) {
            unit_card_close(app);
            msg_show_vga(app, 
                app.assets.fmt_temp(
                    "This location is unsuitable.  %s",
                    reasons[app.world.flat_fail_reason - 1]
                )
            );
            app.config.suppress_nav_msg = 1;
            return;
        }
    }

    if (!hud_can_toggle_view(app)) {
        unit_card_close(app);
        msg_show_vga(app, "Your stronghold is too far away.");
        app.config.suppress_nav_msg = 1;
        return;
    }

    if (app.world.player_party_count > 1) {
        min_dist = 0xFFFFU;
        for (r = 0; r < (i16)app.world.region_count; r++) {
            reg = app.world.regions[r].get();
            if (reg->is_active != 0 && reg->side == 0) {
                dist = (u16)(abs((int)reg->castle_x - (int)app.world.map_seed_y) +
                             abs((int)reg->castle_y - (int)app.world.map_seed_x));
                if (dist < min_dist) {
                    min_dist = dist;
                }
            }
        }
        if (min_dist > 30) {
            unit_card_close(app);
            msg_show_vga(app, "Your stronghold is too far away.");
            app.config.suppress_nav_msg = 1;
            return;
        }
    }

    reg_idx = (u8)(app.world.pending_place_reg - 1);
    reg = app.world.regions[reg_idx].get();
    reg->castle_x = app.world.map_seed_y;
    reg->castle_y = app.world.map_seed_x;
    reg->is_active = 1;
    reg->party_idx = (u8)(app.world.player_party_count - 1);

    if (mode == 2) {
        reg->place_mode = 1;
        build_queue(app, 0x89, (i16)(app.world.map_seed_y - 2), app.world.map_seed_x, &flag, reg_idx);
        stronghold_spawn_wave_unit(app, reg_idx, app.world.map_seed_y, app.world.map_seed_x, 0);
        region_expand_border(app, reg_idx, &flag);
    } else {
        reg->place_mode = (u8)mode;
        build_queue(app, 
            kUnitDefs[reg->unit_type].stronghold_bldg_id,
            (i16)(app.world.map_seed_y - 1),
            app.world.map_seed_x,
            &flag,
            reg_idx
        );
        stronghold_spawn_wave_unit(app, reg_idx, app.world.map_seed_y, app.world.map_seed_x, 0);
    }

    if (app.world.difficulty > 2) {
        region_expand_border(app, reg_idx, &flag);
    }
    region_init_ai(app, reg_idx);
    app.world.pending_place_reg = 0;
    kingdom_reset_ui(app);
    unit_card_close(app);
    cmd_clear_mode(app);
    msg_show_vga(app, "");
    if (app.world.enemy_wave == 0) {
        enemy_spawn_wave(app, 2);
    }
}

/* Places or clears a building instance in `engine_ctx().world.tile_defs` & map grids. */
u16 place_bldg(GameApp &app, i16 x, i16 y, u8 bldg_id, u8 region_idx)
{
    u16 slot = 0;
    u16 start;
    u16 mx;
    u16 my;
    TileDef *td;
    u8 terrain;

    if (bldg_id == 0) {
        if (app.world.map_objs[(i32)x * 60 + y] < 0xF8U) {
            app.world.map_objs[(i32)x * 60 + y] = 0;
        } else {
            slot = app.world.map_objs[(i32)x * 60 + y];
            td = &app.world.tile_defs[slot];
            td->bldg_id = 0;
            td->condition = 8;
            td->region_idx = 0xFF;
            app.world.map_objs[(i32)x * 60 + y] = 0;
        }
        app.world.map_flags[(i32)y * 148 + x] &= 0x3FFFU;
        return slot;
    }

    if (app.world.map_objs[(i32)x * 60 + y] < 0xF8U) {
        slot = 0xF8U;
        while (slot < app.world.tile_def_count && app.world.tile_defs[slot].bldg_id != 0) {
            slot++;
        }
        if (slot >= app.world.tile_def_count) {
            if ((u32)app.world.tile_def_count + 1U < 0x4B0U) {
                app.world.tile_def_count++;
            } else {
                start = (u16)(app.engine.rand_range(0x3B8) + 0xF8U);
                slot = start;
                do {
                    u8 cur_bldg = app.world.tile_defs[slot].bldg_id;
                    if (cur_bldg < 248U &&
                        ((kBldgDefs[cur_bldg].flags & (to_raw(BldgFlag::Tree) | to_raw(BldgFlag::Farm))) != 0 ||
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
                        if (app.world.map_objs[(u32)mx * 60U + my] == slot) {
                            app.world.map_objs[(u32)mx * 60U + my] = 0;
                        }
                    }
                }
            }
        }
    } else {
        slot = app.world.map_objs[(i32)x * 60 + y];
    }

    td = &app.world.tile_defs[slot];
    td->bldg_id = bldg_id;
    td->condition = 8;
    td->region_idx = region_idx;
    td->x = x;
    td->y = y;
    app.world.map_objs[(i32)x * 60 + y] = slot;
    app.world.map_flags[(i32)y * 148 + x] =
        (u16)((app.world.map_flags[(i32)y * 148 + x] & 0x3FFFU) |
              ((u16)kBldgDefs[bldg_id].wall_flags << 14));

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Mine)) == 0) {
        td->mine_timer = 0;
    } else {
        terrain = render3d_tile_slope_class(app, x, y);
        if (terrain == 3) {
            td->mine_timer = (u8)(app.engine.rand_range(40) + 30U);
        } else if (terrain == 4) {
            td->mine_timer = (u8)(app.engine.rand_range(80) + 60U);
        } else {
            td->mine_timer = (u8)(app.engine.rand_range(20) + 15U);
        }
    }
    return slot;
}

/* Returns 1 if any unit stands on wrapped tile `(x, y)`. */
u8 place_tile_occupied(GameApp &app, i16 x, i16 y)
{
    i16 mx;
    u16 i;
    Unit *u;

    mx = offscreen_tile_to_map_x(x);
    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (offscreen_tile_to_map_x(u->x) == mx && u->y == y) {
            return 1;
        }
    }
    return 0;
}

/* Silently tests whether the current cursor tile can host a fortress. */
u8 stronghold_can_place(GameApp &app)
{
    u16 i;
    i16 r;
    u16 min_dist;
    u16 dist;
    Unit *u;
    Region *reg;

    if (!hud_can_toggle_view(app)) {
        return 0;
    }

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if (kUnitDefs[u->unit_type].side != 0 &&
            offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(app.world.map_seed_y) &&
            u->y == app.world.map_seed_x) {
            return 0;
        }
    }

    for (r = 0; r < (i16)app.world.region_count; r++) {
        reg = app.world.regions[r].get();
        if (reg->is_active != 0 &&
            reg->castle_x == app.world.map_seed_y &&
            reg->castle_y == app.world.map_seed_x) {
            return 0;
        }
    }

    if (!render3d_tile_flat(app, (i16)(app.world.map_seed_y - 1), app.world.map_seed_x) ||
        !render3d_tile_flat(app, app.world.map_seed_y,           app.world.map_seed_x)) {
        return 0;
    }

    if (app.world.player_party_count == 1 &&
        (!render3d_tile_flat(app, (i16)(app.world.map_seed_y - 2), app.world.map_seed_x) ||
         !render3d_tile_flat(app, (i16)(app.world.map_seed_y + 1), app.world.map_seed_x))) {
        return 0;
    }

    if (app.world.player_party_count > 1) {
        min_dist = 0xFFFFU;
        for (r = 0; r < (i16)app.world.region_count; r++) {
            reg = app.world.regions[r].get();
            if (reg->is_active != 0 && reg->side == 0) {
                dist = (u16)(abs((int)reg->castle_x - (int)app.world.map_seed_y) +
                             abs((int)reg->castle_y - (int)app.world.map_seed_x));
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
