/*
 * render_bldg.cpp: 3D construction scaffolding & building animation overlays,
 *                  plus viewport build-slot / ambient audio sync.
 */
#include <cstring>

#include "strong.hpp"

namespace stronghold {

namespace {

inline u16 map_flags_at(const WorldState &world, i16 x, i16 y)
{
    return world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)];
}

i16 build_bldg_base_elev(GameApp &app, i16 rel_col, i16 bldg_id)
{
    i16 e0, e1, e2, e3;
    i16 raw0, raw1, raw2, raw3;

    e0 = render3d_proj_elev(app, rel_col, -1, &raw0);
    e1 = render3d_proj_elev(app, rel_col, 0, &raw1);
    if (kBldgDefs[bldg_id].width_tiles < 2) {
        e2 = render3d_proj_elev(app, static_cast<i16>(rel_col + 1), -1, &raw2);
        e3 = render3d_proj_elev(app, static_cast<i16>(rel_col + 1), 0, &raw3);
    } else if (kBldgDefs[bldg_id].width_tiles < 3) {
        e2 = render3d_proj_elev(app, static_cast<i16>(rel_col + 2), -1, &raw2);
        e3 = render3d_proj_elev(app, static_cast<i16>(rel_col + 2), 0, &raw3);
    } else {
        e2 = render3d_proj_elev(app, static_cast<i16>(rel_col + 4), -1, &raw2);
        e3 = render3d_proj_elev(app, static_cast<i16>(rel_col + 4), 0, &raw3);
    }

    i16 bias = static_cast<i16>(HudState::kBldgYBias[0]);
    i16 avg = static_cast<i16>((e0 + e1 + e2 + e3) >> 2);
    i16 top_min = ((e0 - bias) < (e2 - bias)) ? static_cast<i16>(e0 - bias) : static_cast<i16>(e2 - bias);
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

i16 build_scaff_base_elev(GameApp &app, i16 rel_col, i16 width)
{
    i16 e0, e1, e2, e3;
    i16 raw0, raw1, raw2, raw3;

    if (width == 4) {
        e0 = render3d_proj_elev(app, static_cast<i16>(rel_col + 1), -1, &raw0);
        e1 = render3d_proj_elev(app, static_cast<i16>(rel_col + 1), 0, &raw1);
        e2 = render3d_proj_elev(app, static_cast<i16>(rel_col + 2), -1, &raw2);
        e3 = render3d_proj_elev(app, static_cast<i16>(rel_col + 2), 0, &raw3);
    } else {
        e0 = render3d_proj_elev(app, rel_col, -1, &raw0);
        e1 = render3d_proj_elev(app, rel_col, 0, &raw1);
        e2 = render3d_proj_elev(app, static_cast<i16>(rel_col + width), -1, &raw2);
        e3 = render3d_proj_elev(app, static_cast<i16>(rel_col + width), 0, &raw3);
    }

    i16 avg = static_cast<i16>((e0 + e1 + e2 + e3) >> 2);
    i16 top_min = (e0 < e2) ? e0 : e2;
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

void build_draw_scaffold_wide(GameApp &app, i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    const BuildQueueEntry *q = &app.world.build_queue[qidx];
    u16 stories = q->max_frames;
    u16 timer = q->timer;
    u8 state = q->state;
    u8 frame = q->frame;
    void *spr;

    if (static_cast<u16>(frame) < stories) {
        stories = static_cast<u16>(frame) + 1U;
    }
    i16 bx = static_cast<i16>(sx - 1);
    i16 by = static_cast<i16>(sy - static_cast<i16>(stories) * 0x26 - 0x32);

    for (i16 floor_idx = static_cast<i16>(stories) - 1; floor_idx >= 0; floor_idx--) {
        i16 ny = static_cast<i16>(by + 0x26);
        if (state != 2 && timer <= 19U) {
            if (static_cast<i16>(stories) - 1 == floor_idx && timer < 15U) {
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
            if (floor_idx == 0 && ((timer - static_cast<u16>(bx)) & 0x3FU) < 0x20U) {
                spr = app.assets.csite_crane[(timer - static_cast<u16>(bx)) & 0x3FU];
            } else {
                spr = app.assets.csite_wide[14];
            }
            if (floor_idx == 0) {
                sprite_blit(app, app.assets.worker_walk[(timer + static_cast<u16>(app.world.map_seed_x)) % 14U],
                            static_cast<i16>(sx + 0x0E), static_cast<i16>(by + 0x8B), clip, 0x10, 1);
            }
            sprite_blit(app, spr, bx, ny, clip, 0x10, 0);

            u16 idx = static_cast<u16>((timer + static_cast<u16>(floor_idx) + static_cast<u16>(app.world.map_seed_x) + static_cast<u16>(bx)) & 0x1FU);
            if (idx < 17U) {
                u8 n = app.hud.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) + static_cast<u16>(app.world.map_seed_x) + static_cast<u16>(bx))) >> 5) +
                                           static_cast<u16>(floor_idx) + static_cast<u16>(app.world.map_seed_x)) & 0xFFU)];
                sprite_blit(app, app.assets.worker_hammer[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x50U) / 0x100U)),
                            static_cast<i16>(by + 0x66), clip, 0x10, 0);
            }
            idx = static_cast<u16>(((timer + static_cast<u16>(floor_idx)) - static_cast<u16>(app.world.map_seed_x) - static_cast<u16>(bx)) & 0x0FU);
            if (idx < 7U) {
                u8 n = app.hud.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) - static_cast<u16>(app.world.map_seed_x) - static_cast<u16>(bx))) >> 4) +
                                           static_cast<u16>(floor_idx) - static_cast<u16>(app.world.map_seed_x) + 0x0EU) & 0xFFU)];
                sprite_blit(app, app.assets.worker_saw[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x50U) / 0x100U)),
                            static_cast<i16>(by + 0x66), clip, 0x10, 0);
            }
            sprite_blit(app, app.assets.worker_climb[(timer + 5U) % 7U], static_cast<i16>(sx + 9),    static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[timer % 7U],        static_cast<i16>(sx + 0x0D), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[(timer + 2U) % 7U], static_cast<i16>(sx + 0x31), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[(timer + 3U) & 7U], static_cast<i16>(sx + 0x45), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[timer & 7U],        static_cast<i16>(sx + 0x3B), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x27), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x3F), static_cast<i16>(by + 0x62), clip, 0x10, 0);
        }
        by = ny;
    }
}

void build_draw_scaffold(GameApp &app, i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    const BuildQueueEntry *q = &app.world.build_queue[qidx];
    u8 w = q->width_tiles;
    void *spr;

    if (w >= 2) {
        build_draw_scaffold_wide(app, sx, static_cast<i16>(sy + 10), qidx, clip);
        if (w > 2) {
            build_draw_scaffold_wide(app, static_cast<i16>(sx + 0x5E), static_cast<i16>(sy + 10), qidx, clip);
        }
        return;
    }

    u16 stories = q->max_frames;
    u16 timer = q->timer;
    u8 state = q->state;
    u8 frame = q->frame;
    if (static_cast<u16>(frame) < stories) {
        stories = static_cast<u16>(frame) + 1U;
    }
    i16 bx = static_cast<i16>(sx - 1);
    i16 by = static_cast<i16>(sy - static_cast<i16>(stories) * 0x13 + 0x2A);

    for (i16 floor_idx = static_cast<i16>(stories) - 1; floor_idx >= 0; floor_idx--) {
        i16 ny = static_cast<i16>(by + 0x13);
        if (state != 2 && timer <= 19U) {
            if (static_cast<i16>(stories) - 1 == floor_idx && timer < 13U) {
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
                sprite_blit(app, app.assets.worker_walk[(timer + static_cast<u16>(app.world.map_seed_x)) % 14U],
                            static_cast<i16>(sx + 0x0E), static_cast<i16>(by + 0x22), clip, 0x10, 1);
            }
            sprite_blit(app, app.assets.csite_small[12], bx, ny, clip, 0x10, 0);

            u16 idx = static_cast<u16>((timer + static_cast<u16>(floor_idx) + static_cast<u16>(app.world.map_seed_x) + static_cast<u16>(bx)) & 0x1FU);
            if (idx < 17U) {
                u8 n = app.hud.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) + static_cast<u16>(app.world.map_seed_x) + static_cast<u16>(bx))) >> 5) +
                                           static_cast<u16>(floor_idx) + static_cast<u16>(app.world.map_seed_x)) & 0xFFU)];
                sprite_blit(app, app.assets.worker_hammer[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x25U) >> 8) + 3),
                            static_cast<i16>(by + 0x10), clip, 0x10, 0);
            }
            idx = static_cast<u16>(((timer + static_cast<u16>(floor_idx)) - static_cast<u16>(app.world.map_seed_x) - static_cast<u16>(bx)) & 0x0FU);
            if (idx < 7U) {
                u8 n = app.hud.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) - static_cast<u16>(app.world.map_seed_x) - static_cast<u16>(bx))) >> 4) +
                                           static_cast<u16>(floor_idx) - static_cast<u16>(app.world.map_seed_x) + 0x0EU) & 0xFFU)];
                sprite_blit(app, app.assets.worker_saw[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x25U) >> 8) + 3),
                            static_cast<i16>(by + 0x10), clip, 0x10, 0);
            }
            sprite_blit(app, app.assets.worker_climb[(timer + 5U) % 7U], static_cast<i16>(sx + 4),    static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[timer % 7U],        static_cast<i16>(sx + 6),    static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_climb[(timer + 2U) % 7U], static_cast<i16>(sx + 0x18), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[(timer + 3U) & 7U], static_cast<i16>(sx + 0x22), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_carry[timer & 7U],        static_cast<i16>(sx + 0x1D), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x13), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(app, app.assets.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x1F), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
        }
        by = ny;
    }
}

} // namespace

void build_refresh_sprites(GameApp &app)
{
    build_sync_visible_timers(app.engine);

    const WorldState &world = app.engine.world();
    u16 mask = 0;
    i16 sx = offscreen_tile_to_map_x(world.map_seed_y);
    for (i16 i = 0; i < 4; i++) {
        mask |= (map_flags_at(world, static_cast<i16>(sx + i - 2), world.map_seed_x) & 0x3000U);
    }

    app.hud.scaffold_anim_active = 0;
    std::memset(app.hud.view_build_slots.data(), 0xFF, sizeof(app.hud.view_build_slots));
    std::memset(app.hud.view_build_cont.data(), 0, sizeof(app.hud.view_build_cont));

    for (u16 qidx = 0; qidx < world.build_queue_count; qidx++) {
        const BuildQueueEntry *q = &world.build_queue[qidx];
        if (q->y == world.map_seed_x && (q->flags & to_raw(BuildQueueFlag::Started)) != 0) {
            u8 w = q->width_tiles;
            i16 rel = static_cast<i16>(q->x - (world.map_seed_y - 2));
            if (rel + static_cast<i16>(w) > 0 && rel < 4) {
                for (i16 k = 0; k < static_cast<i16>(w); k++) {
                    if (rel + k >= 0 && rel + k < 4) {
                        app.hud.view_build_slots[rel + k] = static_cast<i16>(qidx);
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

            for (i16 i = -2; i <= 1; i++) {
                u16 obj = build_menu_get_tile_obj(app.engine, static_cast<i16>(world.map_seed_y + i), world.map_seed_x);
                u8 bldg_id = build_menu_get_tile_bldg(app.engine, static_cast<i16>(world.map_seed_y + i), world.map_seed_x);
                u8 owner = world.tile_defs[obj].region_idx;
                if (obj >= 0xF8U && owner != 0xFFU &&
                    world.regions[owner]->side == 0 &&
                    world.tile_defs[obj].condition <= min_lvl) {
                    min_lvl = world.tile_defs[obj].condition;
                }
                if (owner != 0xFFU && world.regions[owner]->side == 0) {
                    total_w = static_cast<i16>(total_w + static_cast<i16>(kBldgDefs[bldg_id].width_tiles));
                }
                i8 amb = kBldgDefs[bldg_id].ambient_snd;
                if (world.tile_defs[obj].condition > 5 && amb == static_cast<i8>(0x86)) {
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
                switch (render3d_tile_slope_class(app.engine, world.map_seed_y, static_cast<i16>(world.map_seed_x + 1))) {
                case 0:
                    dig_track = static_cast<i8>(0x80);
                    break;
                case 1:
                    dig_track = static_cast<i8>(0x83);
                    break;
                case 2:
                    if (world.cur_season == 2) {
                        dig_track = 0x7A;
                    } else {
                        dig_track = 0x76;
                    }
                    break;
                case 3:
                    if (world.cur_season == 2) {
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

void build_draw_3d_overlays(GameApp &app, RectBuf *clip)
{
    u8 drew = 0;

    app.hud.anim_dirty = 0;
    for (u16 i = app.hud.proj_row_start[0]; i < app.hud.proj_row_end[0]; i++) {
        i16 col = app.hud.proj_sq_col[i];
        if (col > -3 && col < 2) {
            i16 bldg_id = static_cast<i16>(render3d_rel_bldg(app, col, 0));
            if (app.assets.bldg_anim_flags[bldg_id][app.hud.proj_sq_side[i]] != 0) {
                i16 elev = build_bldg_base_elev(app, col, bldg_id);
                sprite_anim_draw(app, col, app.assets.bldg_anim_flags[bldg_id][app.hud.proj_sq_side[i]],
                                 app.hud.proj_sq_x1[i], static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[0]) - elev), clip);
                drew = 1;
            }
            if (app.hud.view_build_slots[col + 2] != -1) {
                if (app.hud.view_build_cont[col + 2] == 0) {
                    i16 qidx = app.hud.view_build_slots[col + 2];
                    i16 elev = build_scaff_base_elev(app, col, static_cast<i16>(app.world.build_queue[qidx].width_tiles));
                    build_draw_scaffold(app, app.hud.proj_sq_x1[i], static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[0]) - elev), qidx, clip);
                    drew = 1;
                } else if (col == -2) {
                    i16 qidx = app.hud.view_build_slots[0];
                    i16 elev = build_scaff_base_elev(app, -2, static_cast<i16>(app.world.build_queue[qidx].width_tiles));
                    build_draw_scaffold(app, static_cast<i16>(app.hud.proj_sq_x1[i] - 0x30), static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[0]) - elev), qidx, clip);
                    drew = 1;
                }
            }
        }
    }
    if (drew) {
        render3d_draw_foreground(app, clip);
    }
}

} // namespace stronghold
