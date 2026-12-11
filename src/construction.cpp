/*
 * construction.c: Construction queue, 3D scaffolding, walls, bridges & flooding.
 */
#include <string.h>
#include "strong.hpp"
namespace stronghold {

#define MAP_FLAGS_AT(x, y) (app.world.map_flags[(i32)(y) * 148 + (x)])
#define MAP_OBJ_AT(x, y)   (app.world.map_objs[(i32)(x) * 60 + (y)])

static i16  build_bldg_base_elev(GameApp &app, i16 rel_col, i16 bldg_id);
static i16  build_scaff_base_elev(GameApp &app, i16 rel_col, i16 width);
static u8   build_left_is_wide(GameApp &app, i16 x, i16 y);
static void build_mark_view_ents_dirty(GameApp &app, i16 x, i16 y);
static u8   build_edge_has_gate(GameApp &app, i16 x, i16 y, u8 dir);
static void build_draw_scaffold_wide(GameApp &app, i16 sx, i16 sy, i16 qidx, RectBuf *clip);
static void build_draw_scaffold(GameApp &app, i16 sx, i16 sy, i16 qidx, RectBuf *clip);
static void build_check_site_enemy(GameApp &app, i16 qidx);
static void build_flood_tile(GameApp &app, i16 x, i16 y);
static u8   build_calc_time(GameApp &app, u8 base_time, u8 reg_idx, i16 qidx);

void build_refresh_sprites(GameApp &app)
{
    u16 mask = 0;
    i16 sx, i, k, rel;
    u16 qidx;
    u8 w;
    BuildQueueEntry *q;

    sx = offscreen_tile_to_map_x(app.world.map_seed_y);
    for (i = 0; i < 4; i++) {
        mask |= (MAP_FLAGS_AT((i16)(sx + i - 2), app.world.map_seed_x) & 0x3000U);
    }

    app.hud.scaffold_anim_active = 0;
    memset(app.hud.view_build_slots.data(), 0xFF, sizeof(app.hud.view_build_slots));
    memset(app.hud.view_build_cont.data(), 0, sizeof(app.hud.view_build_cont));

    for (qidx = 0; qidx < app.world.build_queue_count; qidx++) {
        q = &app.world.build_queue[qidx];
        if (q->y == app.world.map_seed_x && (q->flags & to_raw(BuildQueueFlag::Started)) != 0) {
            w = q->width_tiles;
            rel = (i16)(q->x - (app.world.map_seed_y - 2));
            if (rel + (i16)w > 0 && rel < 4) {
                if (q->timer > 20000U) {
                    q->timer = 3;
                }
                for (k = 0; k < (i16)w; k++) {
                    if (rel + k >= 0 && rel + k < 4) {
                        app.hud.view_build_slots[rel + k] = (i16)qidx;
                        if (k > 0) {
                            app.hud.view_build_cont[rel + k] = 1;
                        }
                    }
                }
                app.hud.scaffold_anim_active = 1;
            }
        }
    }

    i8 dig_track = -1;
    if (app.hud.map_overlay_mode == 0 && mask != 0x3000U) {
        if (app.hud.scaffold_anim_active != 0) {
            dig_track = 'p';
        } else {
            u8 min_lvl = 0xFF;
            u8 cnt_86 = 0;
            i16 total_w = 0;
            u8 bldg_id, owner;
            u16 obj;
            i8 amb;

            for (i = -2; i <= 1; i++) {
                obj = build_menu_get_tile_obj(app, (i16)(app.world.map_seed_y + i), app.world.map_seed_x);
                bldg_id = build_menu_get_tile_bldg(app, (i16)(app.world.map_seed_y + i), app.world.map_seed_x);
                owner = app.world.tile_defs[obj].region_idx;
                if (obj >= 0xF8U && owner != 0xFFU &&
                    app.world.regions[owner]->side == 0 &&
                    app.world.tile_defs[obj].condition <= min_lvl) {
                    min_lvl = app.world.tile_defs[obj].condition;
                }
                if (owner != 0xFFU && app.world.regions[owner]->side == 0) {
                    total_w = (i16)(total_w + (i16)kBldgDefs[bldg_id].width_tiles);
                }
                amb = kBldgDefs[bldg_id].ambient_snd;
                if (app.world.tile_defs[obj].condition > 5 && amb == (i8)0x86) {
                    cnt_86++;
                    if (cnt_86 < 2) {
                        amb = 0;
                    }
                }
                if (amb != 0) {
                    if (dig_track == -1) {
                        dig_track = amb;
                    } else if (app.hud.visual_rng.range(2U) == 0) {
                        dig_track = amb;
                    }
                }
            }

            if (mask == 0x1000U && dig_track == -1 && min_lvl != 0xFFU) {
                if (min_lvl < 5) {
                    dig_track = 'a';
                } else if (total_w >= 3) {
                    dig_track = '^';
                }
            }

            if (dig_track == -1) {
                switch (render3d_tile_slope_class(app, app.world.map_seed_y, (i16)(app.world.map_seed_x + 1))) {
                case 0:
                    dig_track = (i8)0x80;
                    break;
                case 1:
                    dig_track = (i8)0x83;
                    break;
                case 2:
                    if (app.world.cur_season == 2) {
                        dig_track = 0x7A;
                    } else {
                        dig_track = 0x76;
                    }
                    break;
                case 3:
                    if (app.world.cur_season == 2) {
                        dig_track = 0x7A;
                    } else {
                        dig_track = 0x7D;
                    }
                    break;
                case 4:
                    dig_track = 0x7A;
                    break;
                }
            }
        }
    }
    app.audio.set_dig_loop_track(dig_track);
}

u8 build_advance_at(GameApp &app, i16 x, i16 y, u8 side)
{
    i16 sx = offscreen_tile_to_map_x(x);
    u8 found = 0;
    u16 i;
    BuildQueueEntry *q;

    for (i = 0; i < app.world.build_queue_count; i++) {
        q = &app.world.build_queue[i];
        if (q->y == y &&
            (u16)q->x <= (u16)(sx + 1) &&
            (u16)(sx - 2) <= (u16)(q->x + (i16)q->width_tiles - 1)) {
            if (q->region_idx != 0xFFU && app.world.regions[q->region_idx]->side == side) {
                q->last_work_day = app.world.game_day;
                if (q->work_rem != 0) {
                    q->work_rem--;
                }
                if (q->work_rem == 0) {
                    q->state = 1;
                }
                found = 1;
            }
        }
    }
    return found;
}

u8 build_tile_in_view(GameApp &app, i16 x, i16 y)
{
    if (offscreen_tile_to_map_x(x) == offscreen_tile_to_map_x(app.world.map_seed_y) &&
        app.world.map_seed_x == y) {
        return 1;
    }
    return 0;
}

static i16 build_bldg_base_elev(GameApp &app, i16 rel_col, i16 bldg_id)
{
    i16 e0, e1, e2, e3;
    i16 raw0, raw1, raw2, raw3;
    i16 avg, top_min, bias;

    e0 = render3d_proj_elev(app, rel_col, -1, &raw0);
    e1 = render3d_proj_elev(app, rel_col, 0, &raw1);
    if (kBldgDefs[bldg_id].width_tiles < 2) {
        e2 = render3d_proj_elev(app, (i16)(rel_col + 1), -1, &raw2);
        e3 = render3d_proj_elev(app, (i16)(rel_col + 1), 0, &raw3);
    } else if (kBldgDefs[bldg_id].width_tiles < 3) {
        e2 = render3d_proj_elev(app, (i16)(rel_col + 2), -1, &raw2);
        e3 = render3d_proj_elev(app, (i16)(rel_col + 2), 0, &raw3);
    } else {
        e2 = render3d_proj_elev(app, (i16)(rel_col + 4), -1, &raw2);
        e3 = render3d_proj_elev(app, (i16)(rel_col + 4), 0, &raw3);
    }

    bias = (i16)HudState::kBldgYBias[0];
    avg = (i16)((e0 + e1 + e2 + e3) >> 2);
    top_min = ((e0 - bias) < (e2 - bias)) ? (i16)(e0 - bias) : (i16)(e2 - bias);
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

static i16 build_scaff_base_elev(GameApp &app, i16 rel_col, i16 width)
{
    i16 e0, e1, e2, e3;
    i16 raw0, raw1, raw2, raw3;
    i16 avg, top_min;

    if (width == 4) {
        e0 = render3d_proj_elev(app, (i16)(rel_col + 1), -1, &raw0);
        e1 = render3d_proj_elev(app, (i16)(rel_col + 1), 0, &raw1);
        e2 = render3d_proj_elev(app, (i16)(rel_col + 2), -1, &raw2);
        e3 = render3d_proj_elev(app, (i16)(rel_col + 2), 0, &raw3);
    } else {
        e0 = render3d_proj_elev(app, rel_col, -1, &raw0);
        e1 = render3d_proj_elev(app, rel_col, 0, &raw1);
        e2 = render3d_proj_elev(app, (i16)(rel_col + width), -1, &raw2);
        e3 = render3d_proj_elev(app, (i16)(rel_col + width), 0, &raw3);
    }

    avg = (i16)((e0 + e1 + e2 + e3) >> 2);
    top_min = (e0 < e2) ? e0 : e2;
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

void build_draw_3d_overlays(GameApp &app, RectBuf *clip)
{
    u8 drew = 0;
    u16 i;
    i16 col, bldg_id, elev, qidx;

    app.hud.anim_dirty = 0;
    for (i = app.hud.proj_row_start[0]; i < app.hud.proj_row_end[0]; i++) {
        col = app.hud.proj_sq_col[i];
        if (col > -3 && col < 2) {
            bldg_id = (i16)render3d_rel_bldg(app, col, 0);
            if (app.assets.bldg_anim_flags[bldg_id][app.hud.proj_sq_side[i]] != 0) {
                elev = build_bldg_base_elev(app, col, bldg_id);
                sprite_anim_draw(app, col, app.assets.bldg_anim_flags[bldg_id][app.hud.proj_sq_side[i]],
                           app.hud.proj_sq_x1[i], (i16)((i16)HudState::kProjYTbl[0] - elev), clip);
                drew = 1;
            }
            if (app.hud.view_build_slots[col + 2] != -1) {
                if (app.hud.view_build_cont[col + 2] == 0) {
                    qidx = app.hud.view_build_slots[col + 2];
                    elev = build_scaff_base_elev(app, col, (i16)app.world.build_queue[qidx].width_tiles);
                    build_draw_scaffold(app, app.hud.proj_sq_x1[i], (i16)((i16)HudState::kProjYTbl[0] - elev), qidx, clip);
                    drew = 1;
                } else if (col == -2) {
                    qidx = app.hud.view_build_slots[0];
                    elev = build_scaff_base_elev(app, -2, (i16)app.world.build_queue[qidx].width_tiles);
                    build_draw_scaffold(app, (i16)(app.hud.proj_sq_x1[i] - 0x30), (i16)((i16)HudState::kProjYTbl[0] - elev), qidx, clip);
                    drew = 1;
                }
            }
        }
    }
    if (drew) {
        render3d_draw_foreground(app, clip);
    }
}

static u8 build_left_is_wide(GameApp &app, i16 x, i16 y)
{
    u8 b = app.world.tile_defs[MAP_OBJ_AT((i16)(x - 1), y)].bldg_id;
    return (kBldgDefs[b].width_tiles >= 2) ? 1 : 0;
}

static void build_mark_view_ents_dirty(GameApp &app, i16 x, i16 y)
{
    if (app.world.map_seed_x == y && x >= app.world.map_seed_y - 2 && x <= app.world.map_seed_y + 1) {
        app.battle.clear_ents_on_draw = 1;
    }
}

u8 build_edge_steep(GameApp &app, i16 x, i16 y, u8 dir)
{
    u8 b;

    if (!sim_tile_passable(app, (i16)(x + (i16)kDirDx[dir]), (i16)(y + (i16)kDirDy[dir]))) {
        return 1;
    }
    switch (dir) {
    case 0:
        b = app.world.tile_defs[MAP_OBJ_AT(x, (i16)(y - 1))].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0) {
            return 1;
        }
        break;
    case 1:
        b = app.world.tile_defs[MAP_OBJ_AT((i16)(x + 1), y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0) {
            return 1;
        }
        break;
    case 2:
        b = app.world.tile_defs[MAP_OBJ_AT(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0) {
            return 1;
        }
        break;
    case 3:
        b = app.world.tile_defs[MAP_OBJ_AT(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

static u8 build_edge_has_gate(GameApp &app, i16 x, i16 y, u8 dir)
{
    u8 b;

    if (!sim_tile_passable(app, (i16)(x + (i16)kDirDx[dir]), (i16)(y + (i16)kDirDy[dir]))) {
        return 0;
    }
    switch (dir) {
    case 0:
        b = app.world.tile_defs[MAP_OBJ_AT(x, (i16)(y - 1))].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    case 1:
        b = app.world.tile_defs[MAP_OBJ_AT((i16)(x + 1), y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    case 2:
        b = app.world.tile_defs[MAP_OBJ_AT(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    case 3:
        b = app.world.tile_defs[MAP_OBJ_AT(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

void build_update_wall_tile(GameApp &app, i16 x, i16 y)
{
    u8 d;

    if (x < 0 || x >= 0x94 || y < 0 || y >= 0x3C) {
        return;
    }
    MAP_FLAGS_AT(x, y) &= 0xFF0FU;
    for (d = 0; d < 4; d++) {
        if (build_edge_steep(app, x, y, d)) {
            MAP_FLAGS_AT(x, y) |= (u16)(0x0010U << d);
        }
        if (build_edge_has_gate(app, x, y, d)) {
            MAP_FLAGS_AT(x, y) |= (u16)(0x0100U << d);
        }
    }
}

void build_finish(GameApp &app, i16 x, i16 y, u8 bldg_id, u8 reg_idx)
{
    u16 old_obj, new_obj;
    u8 old_bldg;

    old_obj = MAP_OBJ_AT(x, y);
    old_bldg = app.world.tile_defs[old_obj].bldg_id;
    if ((kBldgDefs[old_bldg].flags & to_raw(BldgFlag::Stronghold)) != 0) {
        app.world.events_dirty = 1;
    }
    new_obj = place_bldg(app, x, y, bldg_id, reg_idx);

    if ((kBldgDefs[bldg_id].wall_flags & 2U) == 2U) {
        build_mark_view_ents_dirty(app, x, y);
    }
    if ((kBldgDefs[bldg_id].wall_flags & 0x0FU) != 0 ||
        (kBldgDefs[old_bldg].wall_flags & 0x0FU) != 0) {
        build_update_wall_tile(app, x, y);
    }
    if ((kBldgDefs[old_bldg].wall_flags & 1U) != 0 ||
        (kBldgDefs[bldg_id].wall_flags & 1U) != 0) {
        build_update_wall_tile(app, x, (i16)(y + 1));
    }
    if ((kBldgDefs[bldg_id].wall_flags & 2U) != 0 ||
        (kBldgDefs[old_bldg].wall_flags & 2U) != 0) {
        build_update_wall_tile(app, (i16)(x - 1), y);
    }
    if ((kBldgDefs[bldg_id].wall_flags & 3U) == 3U ||
        (kBldgDefs[old_bldg].wall_flags & 3U) == 3U) {
        build_update_wall_tile(app, (i16)(x + 1), y);
        build_update_wall_tile(app, x, (i16)(y + 1));
    }

    /* Placing a bridge clears water bits on spanned tiles and records flags in active_flags */
    if (kBldgDefs[bldg_id].bldg_kind == 2) {
        if ((MAP_FLAGS_AT(x, (i16)(y + 1)) & 3U) != 0) {
            app.world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_CENTER;
            MAP_FLAGS_AT(x, (i16)(y + 1)) &= 0xFFFCU;
        }
        if ((kBldgDefs[bldg_id].wall_flags & 4U) != 0) {
            if ((MAP_FLAGS_AT((i16)(x - 1), (i16)(y + 1)) & 3U) != 0) {
                app.world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_A;
                MAP_FLAGS_AT((i16)(x - 1), (i16)(y + 1)) &= 0xFFFCU;
                build_update_wall_tile(app, (i16)(x - 2), y);
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y - 1));
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y + 1));
            }
            if ((MAP_FLAGS_AT((i16)(x + 1), (i16)(y + 1)) & 3U) != 0) {
                app.world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_B;
                MAP_FLAGS_AT((i16)(x + 1), (i16)(y + 1)) &= 0xFFFCU;
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y - 1));
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y + 1));
                build_update_wall_tile(app, (i16)(x + 2), y);
            }
        }
        if ((kBldgDefs[bldg_id].wall_flags & 8U) != 0) {
            if ((MAP_FLAGS_AT(x, y) & 3U) != 0) {
                app.world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_A;
                MAP_FLAGS_AT(x, y) &= 0xFFFCU;
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y - 1));
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y - 1));
                build_update_wall_tile(app, x, (i16)(y - 2));
            }
            if ((MAP_FLAGS_AT(x, (i16)(y + 2)) & 3U) != 0) {
                app.world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_B;
                MAP_FLAGS_AT(x, (i16)(y + 2)) &= 0xFFFCU;
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y + 1));
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y + 1));
                build_update_wall_tile(app, x, (i16)(y + 2));
            }
        }
        build_update_wall_tile(app, x, y);
        build_update_wall_tile(app, (i16)(x + 1), y);
        build_update_wall_tile(app, (i16)(x - 1), y);
        build_update_wall_tile(app, x, (i16)(y - 1));
        build_update_wall_tile(app, x, (i16)(y + 1));
    }

    /* Removing a bridge re-floods spanned tiles */
    if (kBldgDefs[old_bldg].bldg_kind == 2) {
        build_mark_view_ents_dirty(app, x, y);
        if ((app.world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_CENTER) != 0) {
            build_flood_tile(app, x, y);
        }
        if (kBldgDefs[old_bldg].wall_flags == 4) {
            if (build_menu_get_tile_bldg(app, (i16)(x - 1), y) == 0 &&
                (app.world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_A) != 0) {
                build_mark_view_ents_dirty(app, (i16)(x - 1), y);
                build_flood_tile(app, (i16)(x - 1), y);
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y - 1));
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y + 1));
                build_update_wall_tile(app, (i16)(x - 2), y);
            }
            if (build_menu_get_tile_bldg(app, (i16)(x + 1), y) == 0 &&
                (app.world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_B) != 0) {
                build_mark_view_ents_dirty(app, (i16)(x + 1), y);
                build_flood_tile(app, (i16)(x + 1), y);
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y - 1));
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y + 1));
                build_update_wall_tile(app, (i16)(x + 2), y);
            }
        } else if (kBldgDefs[old_bldg].wall_flags == 8) {
            if (build_menu_get_tile_bldg(app, x, (i16)(y - 1)) == 0 &&
                (app.world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_A) != 0) {
                build_mark_view_ents_dirty(app, x, (i16)(y - 1));
                build_flood_tile(app, x, (i16)(y - 1));
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y - 1));
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y - 1));
                build_update_wall_tile(app, x, (i16)(y - 2));
            }
            if (build_menu_get_tile_bldg(app, x, (i16)(y + 1)) == 0 &&
                (app.world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_B) != 0) {
                build_mark_view_ents_dirty(app, x, (i16)(y + 1));
                build_flood_tile(app, x, (i16)(y + 1));
                build_update_wall_tile(app, (i16)(x - 1), (i16)(y + 1));
                build_update_wall_tile(app, (i16)(x + 1), (i16)(y + 1));
                build_update_wall_tile(app, x, (i16)(y + 2));
            }
        }
        build_update_wall_tile(app, x, y);
        build_update_wall_tile(app, (i16)(x + 1), y);
        build_update_wall_tile(app, (i16)(x - 1), y);
        build_update_wall_tile(app, x, (i16)(y - 1));
        build_update_wall_tile(app, x, (i16)(y + 1));
    }

    if (kBldgDefs[bldg_id].group_id == 0x12 && app.world.outpost_count < 5U) {
        app.world.outpost_objs[app.world.outpost_count] = new_obj;
        app.world.outpost_count++;
    }
    if (kBldgDefs[bldg_id].sight_radius != 0 ||
        kBldgDefs[old_bldg].sight_radius != 0) {
        cmd_clear_mode(app);
    }
}

void build_cancel(GameApp &app, i16 queue_idx)
{
    if ((u16)(queue_idx + 1) < app.world.build_queue_count) {
        memmove(&app.world.build_queue[queue_idx],
                &app.world.build_queue[queue_idx + 1],
                (size_t)(app.world.build_queue_count - (u16)queue_idx - 1U) * sizeof(BuildQueueEntry));
    }
    app.world.build_queue_count--;
    build_refresh_sprites(app);
}

void build_start(GameApp &app, u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx, char flag, u8 build_time_override)
{
    u16 i, evict_idx, oldest_age;
    i16 existing;
    u8 old_bldg, old_h, old_w;
    BuildQueueEntry *q;
    u8 *dirty = (u8 *)dirty_ptr;

    for (i = 0; i < (u16)kBldgDefs[bldg_id].width_tiles; i++) {
        existing = build_find_at(app, (i16)(x + (i16)i), y);
        if (existing >= 0) {
            build_cancel(app, existing);
        }
    }

    if (build_left_is_wide(app, x, y)) {
        build_finish(app, (i16)(x - 1), y, 0, reg_idx);
        if (region_reveal_tile(app, (u8)(x - 1), (u8)y)) {
            *dirty = 1;
        }
    }

    for (i = 1; i < (u16)kBldgDefs[bldg_id].width_tiles; i++) {
        build_finish(app, (i16)(x + (i16)i), y, 0, reg_idx);
        if (region_reveal_tile(app, (u8)(x + (i16)i), (u8)y)) {
            *dirty = 1;
        }
    }

    if (reg_idx != 0xFFU && app.world.regions[reg_idx]->side != 0) {
        build_finish(app, x, y, bldg_id, reg_idx);
        if (region_reveal_tile(app, (u8)x, (u8)y)) {
            *dirty = 1;
        }
        return;
    }

    if (app.world.build_queue_count >= 50U) {
        oldest_age = 0;
        evict_idx = 0xFFFFU;
        for (i = 0; i < app.world.build_queue_count; i++) {
            q = &app.world.build_queue[i];
            if (!region_reveal_tile(app, (u8)q->x, (u8)q->y) &&
                (u16)(app.world.game_day - q->last_work_day) >= oldest_age) {
                oldest_age = (u16)(app.world.game_day - q->last_work_day);
                evict_idx = i;
            }
        }
        if (evict_idx == 0xFFFFU) {
            for (i = 0; i < app.world.build_queue_count; i++) {
                q = &app.world.build_queue[i];
                if ((u16)(app.world.game_day - q->last_work_day) >= oldest_age) {
                    oldest_age = (u16)(app.world.game_day - q->last_work_day);
                    evict_idx = i;
                }
            }
        }
        if (evict_idx == 0xFFFFU) {
            return;
        }
        if (evict_idx + 1U < app.world.build_queue_count) {
            memmove(&app.world.build_queue[evict_idx],
                    &app.world.build_queue[evict_idx + 1U],
                    (size_t)(app.world.build_queue_count - evict_idx - 1U) * sizeof(BuildQueueEntry));
        }
        app.world.build_queue_count--;
    }

    q = &app.world.build_queue[app.world.build_queue_count];
    memset(q, 0, sizeof(BuildQueueEntry));
    q->bldg_id = bldg_id;
    q->x = x;
    q->y = y;
    q->region_idx = reg_idx;

    if (!build_left_is_wide(app, x, y)) {
        old_bldg = app.world.tile_defs[MAP_OBJ_AT(x, y)].bldg_id;
    } else {
        old_bldg = app.world.tile_defs[MAP_OBJ_AT((i16)(x - 1), y)].bldg_id;
    }
    old_h = kBldgDefs[old_bldg].demolish_height;
    old_w = kBldgDefs[old_bldg].width_tiles;
    if (old_h == 0) {
        old_h = 1;
    }
    if (old_h < kBldgDefs[bldg_id].build_height) {
        q->max_frames = kBldgDefs[bldg_id].build_height;
    } else {
        q->max_frames = old_h;
    }

    q->last_work_day = app.world.game_day;
    q->timer = 0;
    {
        u8 base_time = (build_time_override != 0U) ? build_time_override : kBldgDefs[bldg_id].build_time;
        q->work_total = build_calc_time(app, base_time, reg_idx, (i16)app.world.build_queue_count);
    }
    if (q->work_total == 0) {
        q->work_total = 1;
    }

    if (bldg_id == 0) {
        if (build_left_is_wide(app, x, y)) {
            q->x--;
        }
        q->width_tiles = old_w;
        if (flag == 1) {
            q->state = 1;
        } else {
            q->work_total = (u8)flag;
            q->state = 0;
        }
        q->flags |= (to_raw(BuildQueueFlag::Started) | to_raw(BuildQueueFlag::Replace));
    } else {
        q->width_tiles = kBldgDefs[bldg_id].width_tiles;
        if (flag != 0) {
            build_finish(app, x, y, 0, reg_idx);
            if (region_reveal_tile(app, (u8)x, (u8)y)) {
                *dirty = 1;
            }
        }
        q->state = 0;
    }

    q->frame = 0;
    q->work_rem = q->work_total;
    i = app.world.build_queue_count;
    app.world.build_queue_count++;
    build_check_site_enemy(app, (i16)i);
    build_refresh_sprites(app);
}

void build_queue(GameApp &app, u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx)
{
    build_start(app, bldg_id, x, y, dirty_ptr, reg_idx, 1);
}

static void build_draw_scaffold_wide(GameApp &app, i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    BuildQueueEntry *q = &app.world.build_queue[qidx];
    u16 stories = q->max_frames;
    u16 timer = q->timer;
    u8 state = q->state;
    u8 frame = q->frame;
    i16 bx, by, ny, floor_idx;
    void *spr;
    u16 idx;

    if ((u16)frame < stories) {
        stories = (u16)frame + 1U;
    }
    bx = (i16)(sx - 1);
    by = (i16)(sy - (i16)stories * 0x26 - 0x32);

    for (floor_idx = (i16)stories - 1; floor_idx >= 0; floor_idx--) {
        ny = (i16)(by + 0x26);
        if (state != 2 && timer <= 19U) {
            if ((i16)stories - 1 == floor_idx && timer < 15U) {
                spr = app.assets.csite_wide[timer];
            } else {
                spr = app.assets.csite_wide[14];
            }
            sprite_blit(app, spr, bx, ny, clip, 0x10, 0);
        } else if (state >= 2) {
            if (timer < 9U) {
                spr = app.assets.csite_wide[timer + 14U];
            } else {
                spr = app.assets.csite_wide[23];
            }
            sprite_blit(app, spr, bx, ny, clip, 0x10, 0);
        } else {
            if (floor_idx == 0 && ((timer - (u16)bx) & 0x3FU) < 0x20U) {
                spr = app.assets.csite_crane[(timer - (u16)bx) & 0x3FU];
            } else {
                spr = app.assets.csite_wide[14];
            }
            if (floor_idx == 0) {
                sprite_blit(app, app.assets.worker_walk[(timer + (u16)app.world.map_seed_x) % 14U],
                           (i16)(sx + 0x0E), (i16)(by + 0x8B), clip, 0x10, 1);
            }
            sprite_blit(app, spr, bx, ny, clip, 0x10, 0);

            idx = (u16)((timer + (u16)floor_idx + (u16)app.world.map_seed_x + (u16)bx) & 0x1FU);
            if (idx < 17U) {
                u8 n = app.hud.noise_lut[((((u16)(timer + (u16)floor_idx + (u16)app.world.map_seed_x + (u16)bx) >> 5) +
                                     (u16)floor_idx + (u16)app.world.map_seed_x) & 0xFFU)];
                sprite_blit(app, app.assets.worker_hammer[idx],
                           (i16)(bx + (i16)(((u16)n * 0x50U) / 0x100U)),
                           (i16)(by + 0x66), clip, 0x10, 0);
            }
            idx = (u16)(((timer + (u16)floor_idx) - (u16)app.world.map_seed_x - (u16)bx) & 0x0FU);
            if (idx < 7U) {
                u8 n = app.hud.noise_lut[((((u16)(timer + (u16)floor_idx - (u16)app.world.map_seed_x - (u16)bx) >> 4) +
                                     (u16)floor_idx - (u16)app.world.map_seed_x + 0x0EU) & 0xFFU)];
                sprite_blit(app, app.assets.worker_saw[idx],
                           (i16)(bx + (i16)(((u16)n * 0x50U) / 0x100U)),
                           (i16)(by + 0x66), clip, 0x10, 0);
            }
            sprite_blit(app, app.assets.worker_climb[(timer + 5U) % 7U], (i16)(sx + 9),    (i16)(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[timer % 7U],        (i16)(sx + 0x0D), (i16)(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[(timer + 2U) % 7U], (i16)(sx + 0x31), (i16)(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[(timer + 3U) & 7U], (i16)(sx + 0x45), (i16)(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[timer & 7U],        (i16)(sx + 0x3B), (i16)(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],        (i16)(sx + 0x27), (i16)(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],        (i16)(sx + 0x3F), (i16)(by + 0x62), clip, 0x10, 0);
        }
        by = ny;
    }
}

static void build_draw_scaffold(GameApp &app, i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    BuildQueueEntry *q = &app.world.build_queue[qidx];
    u8 w = q->width_tiles;
    u16 stories, timer, idx;
    u8 state, frame;
    i16 bx, by, ny, floor_idx;
    void *spr;

    if (w >= 2) {
        build_draw_scaffold_wide(app, sx, (i16)(sy + 10), qidx, clip);
        if (w > 2) {
            build_draw_scaffold_wide(app, (i16)(sx + 0x5E), (i16)(sy + 10), qidx, clip);
        }
        return;
    }

    stories = q->max_frames;
    timer = q->timer;
    state = q->state;
    frame = q->frame;
    if ((u16)frame < stories) {
        stories = (u16)frame + 1U;
    }
    bx = (i16)(sx - 1);
    by = (i16)(sy - (i16)stories * 0x13 + 0x2A);

    for (floor_idx = (i16)stories - 1; floor_idx >= 0; floor_idx--) {
        ny = (i16)(by + 0x13);
        if (state != 2 && timer <= 19U) {
            if ((i16)stories - 1 == floor_idx && timer < 13U) {
                spr = app.assets.csite_small[timer];
            } else {
                spr = app.assets.csite_small[12];
            }
            sprite_blit(app, spr, bx, ny, clip, 0x10, 0);
        } else if (state >= 2) {
            if (timer < 10U) {
                spr = app.assets.csite_small[timer + 12U];
            } else {
                spr = app.assets.csite_small[22];
            }
            sprite_blit(app, spr, bx, ny, clip, 0x10, 0);
        } else {
            if (floor_idx == 0) {
                sprite_blit(app, app.assets.worker_walk[(timer + (u16)app.world.map_seed_x) % 14U],
                           (i16)(sx + 0x0E), (i16)(by + 0x22), clip, 0x10, 1);
            }
            sprite_blit(app, app.assets.csite_small[12], bx, ny, clip, 0x10, 0);

            idx = (u16)((timer + (u16)floor_idx + (u16)app.world.map_seed_x + (u16)bx) & 0x1FU);
            if (idx < 17U) {
                u8 n = app.hud.noise_lut[((((u16)(timer + (u16)floor_idx + (u16)app.world.map_seed_x + (u16)bx) >> 5) +
                                     (u16)floor_idx + (u16)app.world.map_seed_x) & 0xFFU)];
                sprite_blit(app, app.assets.worker_hammer[idx],
                           (i16)(bx + (i16)(((u16)n * 0x25U) >> 8) + 3),
                           (i16)(by + 0x10), clip, 0x10, 0);
            }
            idx = (u16)(((timer + (u16)floor_idx) - (u16)app.world.map_seed_x - (u16)bx) & 0x0FU);
            if (idx < 7U) {
                u8 n = app.hud.noise_lut[((((u16)(timer + (u16)floor_idx - (u16)app.world.map_seed_x - (u16)bx) >> 4) +
                                     (u16)floor_idx - (u16)app.world.map_seed_x + 0x0EU) & 0xFFU)];
                sprite_blit(app, app.assets.worker_saw[idx],
                           (i16)(bx + (i16)(((u16)n * 0x25U) >> 8) + 3),
                           (i16)(by + 0x10), clip, 0x10, 0);
            }
            sprite_blit(app, app.assets.worker_climb[(timer + 5U) % 7U], (i16)(sx + 4),    (i16)(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[timer % 7U],        (i16)(sx + 6),    (i16)(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[(timer + 2U) % 7U], (i16)(sx + 0x18), (i16)(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[(timer + 3U) & 7U], (i16)(sx + 0x22), (i16)(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[timer & 7U],        (i16)(sx + 0x1D), (i16)(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],        (i16)(sx + 0x13), (i16)(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],        (i16)(sx + 0x1F), (i16)(by + 0x0D), clip, 0x10, 0);
        }
        by = ny;
    }
}

i16 build_find_at(GameApp &app, i16 x, i16 y)
{
    u16 i;
    BuildQueueEntry *q;

    for (i = 0; i < app.world.build_queue_count; i++) {
        q = &app.world.build_queue[i];
        if (q->y == y && x >= q->x && x <= q->x + (i16)q->width_tiles - 1) {
            return (i16)i;
        }
    }
    return -1;
}

static void build_check_site_enemy(GameApp &app, i16 qidx)
{
    BuildQueueEntry *q = &app.world.build_queue[qidx];
    u8 reg_idx = q->region_idx;
    u8 side;
    i16 sx, sy;
    u16 mask = 0;
    u8 k;

    if (reg_idx == 0xFFU || app.world.regions[reg_idx]->side != 0) {
        return;
    }
    sx = offscreen_tile_to_map_x(q->x);
    sy = q->y;
    side = app.world.regions[reg_idx]->side;
    for (k = 0; k < 4; k++) {
        mask |= (MAP_FLAGS_AT((i16)(sx + (i16)k - 2), sy) & 0x3000U);
    }

    if ((q->flags & (to_raw(BuildQueueFlag::Started) | to_raw(BuildQueueFlag::Replace))) == to_raw(BuildQueueFlag::Started) &&
        mask == (u16)(0x1000U << (side ^ 1U)) &&
        !offscreen_has_defenders_in_view(app, sx, sy, side)) {
        if (build_tile_in_view(app, sx, sy)) {
            msg_show_vga(app, "Construction abandoned.");
        }
        if ((u16)(qidx + 1) < app.world.build_queue_count) {
            memmove(&app.world.build_queue[qidx],
                    &app.world.build_queue[qidx + 1],
                    (size_t)(app.world.build_queue_count - (u16)qidx - 1U) * sizeof(BuildQueueEntry));
        }
        app.world.build_queue_count--;
        build_refresh_sprites(app);
    } else if ((q->flags & to_raw(BuildQueueFlag::Started)) == 0 &&
               (mask & (u16)(0x1000U << side)) != 0) {
        q->flags |= to_raw(BuildQueueFlag::Started);
    }
}

void build_update_state(GameApp &app)
{
    i16 i;

    for (i = (i16)((i16)app.world.build_queue_count - 1); i >= 0; i--) {
        build_check_site_enemy(app, i);
    }
}

u8 build_check_special(GameApp &app, i16 x, i16 y, u8 bldg_id, u8 reg_idx)
{
    u8 prop = kBldgDefs[bldg_id].wall_flags;
    u8 nb;

    if (prop == 0) {
        return 0;
    }
    if (prop == 1) {
        nb = build_menu_get_tile_bldg(app, x, (i16)(y - 1));
        if (kBldgDefs[nb].wall_flags == 2) {
            build_finish(app, x, y, (u8)(bldg_id + 2U), reg_idx);
        } else {
            build_finish(app, x, y, bldg_id, reg_idx);
        }
        nb = build_menu_get_tile_bldg(app, (i16)(x - 1), y);
        if (kBldgDefs[nb].wall_flags == 2) {
            build_finish(app, (i16)(x - 1), y, (u8)(nb + 1U), reg_idx);
        }
        return 1;
    }
    if (prop == 2) {
        nb = build_menu_get_tile_bldg(app, (i16)(x + 1), y);
        if (kBldgDefs[nb].wall_flags == 1) {
            build_finish(app, x, y, (u8)(bldg_id + 1U), reg_idx);
        } else {
            build_finish(app, x, y, bldg_id, reg_idx);
        }
        nb = build_menu_get_tile_bldg(app, x, (i16)(y + 1));
        if (kBldgDefs[nb].wall_flags == 1) {
            build_finish(app, x, (i16)(y + 1), (u8)(nb + 2U), reg_idx);
        }
        return 1;
    }
    if (prop == 0x21U) {
        nb = build_menu_get_tile_bldg(app, (i16)(x - 1), y);
        if (kBldgDefs[nb].wall_flags == 2) {
            build_finish(app, (i16)(x - 1), y, (u8)(nb + 1U), reg_idx);
        }
        return 0;
    }
    if (prop == 0x22U) {
        nb = build_menu_get_tile_bldg(app, x, (i16)(y + 1));
        if (kBldgDefs[nb].wall_flags == 1) {
            build_finish(app, x, (i16)(y + 1), (u8)(nb + 2U), reg_idx);
        }
        return 0;
    }
    return 0;
}

/* Finds a dry tile X in the 4-tile sector containing (x, y), or returns -1 if all water. */
i16 build_tile_region_owner(GameApp &app, i16 x, i16 y)
{
    i16 sx, i;

    if ((MAP_FLAGS_AT(x, (i16)(y + 1)) & 3U) != 0) {
        sx = offscreen_tile_to_map_x(x);
        for (i = 0; i < 4; i++) {
            if ((MAP_FLAGS_AT((i16)(sx + i - 2), (i16)(y + 1)) & 3U) == 0) {
                return (i16)(sx + i - 2);
            }
        }
        return -1;
    }
    return x;
}

i16 build_wrap_map_x(GameApp &app, i16 x, i16 y)
{
    i16 dry_x = build_tile_region_owner(app, x, y);
    if (dry_x < 0) {
        return x;
    }
    return dry_x;
}

static void build_flood_tile(GameApp &app, i16 x, i16 y)
{
    i16 i, dry_x;
    u8 uid;
    Unit *u;
    char name_buf[80];
    char msg_buf[80];

    MAP_FLAGS_AT(x, (i16)(y + 1)) |= 3U;
    for (i = (i16)((i16)app.world.unit_count - 1); i >= 0; i--) {
        u = &app.world.units[(u16)i];
        if (u->x == x && u->y == y) {
            dry_x = build_tile_region_owner(app, x, y);
            if (dry_x < 0) {
                uid = u->unit_type;
                if (kUnitDefs[uid].side == 0) {
                    msg_show_modal(app, 
                        AssetStore::sprintf(msg_buf,
                            "%s unit drowns.  (%d, %d)",
                            unit_format_lord_name(name_buf, kUnitDefs[uid].name),
                            (int)x, (int)y),
                        app.screen_fb());
                }
                unit_remove(app, (u16)i);
            } else {
                u->x = dry_x;
            }
        }
    }
}

static u8 build_calc_time(GameApp &app, u8 base_time, u8 reg_idx, i16 qidx)
{
    u8 res = base_time;
    u8 tiers[3];
    u16 i;
    BuildQueueEntry *q;

    if (reg_idx == 0xFFU) {
        return res;
    }

    memset(tiers, 0, 3);
    for (i = 0; i < app.world.build_queue_count; i++) {
        q = &app.world.build_queue[i];
        if (q->region_idx == reg_idx) {
            if ((q->flags & to_raw(BuildQueueFlag::Tier1)) != 0) tiers[0]++;
            if ((q->flags & to_raw(BuildQueueFlag::Tier2)) != 0) tiers[1]++;
            if ((q->flags & to_raw(BuildQueueFlag::Tier3)) != 0) tiers[2]++;
        }
    }

    q = &app.world.build_queue[qidx];
    if (tiers[2] < app.world.regions[reg_idx]->build_tier_cap[2]) {
        res = (u8)(((i32)base_time * 7L) / 10L);
        q->flags |= to_raw(BuildQueueFlag::Tier3);
    } else if (tiers[1] < app.world.regions[reg_idx]->build_tier_cap[1]) {
        /* Authentic 1993 quirk: (base_time * 8) / 100 instead of / 10 */
        res = (u8)(((u16)base_time << 3) / 100U);
        q->flags |= to_raw(BuildQueueFlag::Tier2);
    } else if (tiers[0] < app.world.regions[reg_idx]->build_tier_cap[0]) {
        res = (u8)(((i32)base_time * 9L) / 10L);
        q->flags |= to_raw(BuildQueueFlag::Tier1);
    }
    return res;
}

} // namespace stronghold
