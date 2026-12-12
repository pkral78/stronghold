/*
 * render_bldg.cpp: Pure read-only 3D construction scaffolding, building
 *                  animation overlays & viewport build-slot / ambient selection.
 */
#include <cstring>

#include "data_tables.hpp"
#include "sim.hpp"
#include "gfx.hpp"
#include "renderer.hpp"

namespace stronghold {

namespace {

inline u16 map_flags_at(const WorldState &world, i16 x, i16 y) noexcept
{
    return world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)];
}

} // namespace

i16 Terrain3DRenderer::build_bldg_base_elev(i16 rel_col, i16 bldg_id) const noexcept
{
    i16 raw0, raw1, raw2, raw3;

    const i16 e0 = proj_elev(rel_col, -1, &raw0);
    const i16 e1 = proj_elev(rel_col, 0, &raw1);
    i16 e2, e3;
    if (kBldgDefs[bldg_id].width_tiles < 2) {
        e2 = proj_elev(static_cast<i16>(rel_col + 1), -1, &raw2);
        e3 = proj_elev(static_cast<i16>(rel_col + 1), 0, &raw3);
    } else if (kBldgDefs[bldg_id].width_tiles < 3) {
        e2 = proj_elev(static_cast<i16>(rel_col + 2), -1, &raw2);
        e3 = proj_elev(static_cast<i16>(rel_col + 2), 0, &raw3);
    } else {
        e2 = proj_elev(static_cast<i16>(rel_col + 4), -1, &raw2);
        e3 = proj_elev(static_cast<i16>(rel_col + 4), 0, &raw3);
    }

    const i16 bias = static_cast<i16>(HudState::kBldgYBias[0]);
    i16 avg = static_cast<i16>((e0 + e1 + e2 + e3) >> 2);
    const i16 top_min = ((e0 - bias) < (e2 - bias)) ? static_cast<i16>(e0 - bias) : static_cast<i16>(e2 - bias);
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

i16 Terrain3DRenderer::build_scaff_base_elev(i16 rel_col, i16 width) const noexcept
{
    i16 raw0, raw1, raw2, raw3;
    i16 e0, e1, e2, e3;

    if (width == 4) {
        e0 = proj_elev(static_cast<i16>(rel_col + 1), -1, &raw0);
        e1 = proj_elev(static_cast<i16>(rel_col + 1), 0, &raw1);
        e2 = proj_elev(static_cast<i16>(rel_col + 2), -1, &raw2);
        e3 = proj_elev(static_cast<i16>(rel_col + 2), 0, &raw3);
    } else {
        e0 = proj_elev(rel_col, -1, &raw0);
        e1 = proj_elev(rel_col, 0, &raw1);
        e2 = proj_elev(static_cast<i16>(rel_col + width), -1, &raw2);
        e3 = proj_elev(static_cast<i16>(rel_col + width), 0, &raw3);
    }

    i16 avg = static_cast<i16>((e0 + e1 + e2 + e3) >> 2);
    const i16 top_min = (e0 < e2) ? e0 : e2;
    if (avg < top_min) {
        avg = top_min;
    }
    return avg;
}

void Terrain3DRenderer::draw_scaffold_wide(i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    const BuildQueueEntry *q = &world_.build_queue[qidx];
    u16 stories = q->max_frames;
    const u16 timer = q->timer;
    const u8 state = q->state;
    const u8 frame = q->frame;
    void *spr;

    if (static_cast<u16>(frame) < stories) {
        stories = static_cast<u16>(frame) + 1U;
    }
    const i16 bx = static_cast<i16>(sx - 1);
    i16 by = static_cast<i16>(sy - static_cast<i16>(stories) * 0x26 - 0x32);

    for (i16 floor_idx = static_cast<i16>(stories) - 1; floor_idx >= 0; floor_idx--) {
        const i16 ny = static_cast<i16>(by + 0x26);
        if (state != 2U && timer <= 19U) {
            if (static_cast<i16>(stories) - 1 == floor_idx && timer < 15U) {
                spr = assets_.csite_wide[timer];
            } else {
                spr = assets_.csite_wide[14];
            }
            sprite_blit(assets_, spr, bx, ny, clip, 0x10, 0);
        } else if (state >= 2U) {
            if (timer < 9U) {
                spr = assets_.csite_wide[timer + 14U];
            } else {
                spr = assets_.csite_wide[23];
            }
            sprite_blit(assets_, spr, bx, ny, clip, 0x10, 0);
        } else {
            if (floor_idx == 0 && ((timer - static_cast<u16>(bx)) & 0x3FU) < 0x20U) {
                spr = assets_.csite_crane[(timer - static_cast<u16>(bx)) & 0x3FU];
            } else {
                spr = assets_.csite_wide[14];
            }
            if (floor_idx == 0) {
                sprite_blit(assets_, assets_.worker_walk[(timer + static_cast<u16>(world_.map_seed_x)) % 14U],
                            static_cast<i16>(sx + 0x0E), static_cast<i16>(by + 0x8B), clip, 0x10, 1);
            }
            sprite_blit(assets_, spr, bx, ny, clip, 0x10, 0);

            u16 idx = static_cast<u16>((timer + static_cast<u16>(floor_idx) + static_cast<u16>(world_.map_seed_x) + static_cast<u16>(bx)) & 0x1FU);
            if (idx < 17U) {
                const u8 n = hud_.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) + static_cast<u16>(world_.map_seed_x) + static_cast<u16>(bx))) >> 5) +
                                              static_cast<u16>(floor_idx) + static_cast<u16>(world_.map_seed_x)) & 0xFFU)];
                sprite_blit(assets_, assets_.worker_hammer[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x50U) / 0x100U)),
                            static_cast<i16>(by + 0x66), clip, 0x10, 0);
            }
            idx = static_cast<u16>(((timer + static_cast<u16>(floor_idx)) - static_cast<u16>(world_.map_seed_x) - static_cast<u16>(bx)) & 0x0FU);
            if (idx < 7U) {
                const u8 n = hud_.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) - static_cast<u16>(world_.map_seed_x) - static_cast<u16>(bx))) >> 4) +
                                              static_cast<u16>(floor_idx) - static_cast<u16>(world_.map_seed_x) + 0x0EU) & 0xFFU)];
                sprite_blit(assets_, assets_.worker_saw[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x50U) / 0x100U)),
                            static_cast<i16>(by + 0x66), clip, 0x10, 0);
            }
            sprite_blit(assets_, assets_.worker_climb[(timer + 5U) % 7U], static_cast<i16>(sx + 9),    static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_climb[timer % 7U],        static_cast<i16>(sx + 0x0D), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_climb[(timer + 2U) % 7U], static_cast<i16>(sx + 0x31), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_carry[(timer + 3U) & 7U], static_cast<i16>(sx + 0x45), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_carry[timer & 7U],        static_cast<i16>(sx + 0x3B), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x27), static_cast<i16>(by + 0x62), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x3F), static_cast<i16>(by + 0x62), clip, 0x10, 0);
        }
        by = ny;
    }
}

void Terrain3DRenderer::draw_scaffold(i16 sx, i16 sy, i16 qidx, RectBuf *clip)
{
    const BuildQueueEntry *q = &world_.build_queue[qidx];
    const u8 w = q->width_tiles;
    void *spr;

    if (w >= 2U) {
        draw_scaffold_wide(sx, static_cast<i16>(sy + 10), qidx, clip);
        if (w > 2U) {
            draw_scaffold_wide(static_cast<i16>(sx + 0x5E), static_cast<i16>(sy + 10), qidx, clip);
        }
        return;
    }

    u16 stories = q->max_frames;
    const u16 timer = q->timer;
    const u8 state = q->state;
    const u8 frame = q->frame;
    if (static_cast<u16>(frame) < stories) {
        stories = static_cast<u16>(frame) + 1U;
    }
    const i16 bx = static_cast<i16>(sx - 1);
    i16 by = static_cast<i16>(sy - static_cast<i16>(stories) * 0x13 + 0x2A);

    for (i16 floor_idx = static_cast<i16>(stories) - 1; floor_idx >= 0; floor_idx--) {
        const i16 ny = static_cast<i16>(by + 0x13);
        if (state != 2U && timer <= 19U) {
            if (static_cast<i16>(stories) - 1 == floor_idx && timer < 13U) {
                spr = assets_.csite_small[timer];
            } else {
                spr = assets_.csite_small[12];
            }
            sprite_blit(assets_, spr, bx, ny, clip, 0x10, 0);
        } else if (state >= 2U) {
            if (timer < 10U) {
                spr = assets_.csite_small[timer + 12U];
            } else {
                spr = assets_.csite_small[22];
            }
            sprite_blit(assets_, spr, bx, ny, clip, 0x10, 0);
        } else {
            if (floor_idx == 0) {
                sprite_blit(assets_, assets_.worker_walk[(timer + static_cast<u16>(world_.map_seed_x)) % 14U],
                            static_cast<i16>(sx + 0x0E), static_cast<i16>(by + 0x22), clip, 0x10, 1);
            }
            sprite_blit(assets_, assets_.csite_small[12], bx, ny, clip, 0x10, 0);

            u16 idx = static_cast<u16>((timer + static_cast<u16>(floor_idx) + static_cast<u16>(world_.map_seed_x) + static_cast<u16>(bx)) & 0x1FU);
            if (idx < 17U) {
                const u8 n = hud_.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) + static_cast<u16>(world_.map_seed_x) + static_cast<u16>(bx))) >> 5) +
                                              static_cast<u16>(floor_idx) + static_cast<u16>(world_.map_seed_x)) & 0xFFU)];
                sprite_blit(assets_, assets_.worker_hammer[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x25U) >> 8) + 3),
                            static_cast<i16>(by + 0x10), clip, 0x10, 0);
            }
            idx = static_cast<u16>(((timer + static_cast<u16>(floor_idx)) - static_cast<u16>(world_.map_seed_x) - static_cast<u16>(bx)) & 0x0FU);
            if (idx < 7U) {
                const u8 n = hud_.noise_lut[((((static_cast<u16>(timer + static_cast<u16>(floor_idx) - static_cast<u16>(world_.map_seed_x) - static_cast<u16>(bx))) >> 4) +
                                              static_cast<u16>(floor_idx) - static_cast<u16>(world_.map_seed_x) + 0x0EU) & 0xFFU)];
                sprite_blit(assets_, assets_.worker_saw[idx],
                            static_cast<i16>(bx + static_cast<i16>((static_cast<u16>(n) * 0x25U) >> 8) + 3),
                            static_cast<i16>(by + 0x10), clip, 0x10, 0);
            }
            sprite_blit(assets_, assets_.worker_climb[(timer + 5U) % 7U], static_cast<i16>(sx + 4),    static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_climb[timer % 7U],        static_cast<i16>(sx + 6),    static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_climb[(timer + 2U) % 7U], static_cast<i16>(sx + 0x18), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_carry[(timer + 3U) & 7U], static_cast<i16>(sx + 0x22), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_carry[timer & 7U],        static_cast<i16>(sx + 0x1D), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x13), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
            sprite_blit(assets_, assets_.worker_dig[timer % 5U],          static_cast<i16>(sx + 0x1F), static_cast<i16>(by + 0x0D), clip, 0x10, 0);
        }
        by = ny;
    }
}

i8 Terrain3DRenderer::refresh_build_sprites()
{
    u16 mask = 0U;
    const i16 sx = offscreen_tile_to_map_x(world_.map_seed_y);
    for (i16 i = 0; i < 4; i++) {
        mask |= (map_flags_at(world_, static_cast<i16>(sx + i - 2), world_.map_seed_x) & 0x3000U);
    }

    hud_.scaffold_anim_active = 0U;
    std::memset(hud_.view_build_slots.data(), 0xFF, sizeof(hud_.view_build_slots));
    std::memset(hud_.view_build_cont.data(), 0, sizeof(hud_.view_build_cont));

    for (u16 qidx = 0U; qidx < world_.build_queue_count; qidx++) {
        const BuildQueueEntry *q = &world_.build_queue[qidx];
        if (q->y == world_.map_seed_x && (q->flags & to_raw(BuildQueueFlag::Started)) != 0U) {
            const u8 w = q->width_tiles;
            const i16 rel = static_cast<i16>(q->x - (world_.map_seed_y - 2));
            if (rel + static_cast<i16>(w) > 0 && rel < 4) {
                for (i16 k = 0; k < static_cast<i16>(w); k++) {
                    if (rel + k >= 0 && rel + k < 4) {
                        hud_.view_build_slots[static_cast<size_t>(rel + k)] = static_cast<i16>(qidx);
                        if (k > 0) {
                            hud_.view_build_cont[static_cast<size_t>(rel + k)] = 1U;
                        }
                    }
                }
                hud_.scaffold_anim_active = 1U;
            }
        }
    }

    i8 dig_track = -1;
    if (hud_.map_overlay_mode == 0U && mask != 0x3000U) {
        if (hud_.scaffold_anim_active != 0U) {
            dig_track = 'p';
        } else {
            u8 min_lvl = 0xFFU;
            u8 cnt_86 = 0U;
            i16 total_w = 0;

            for (i16 i = -2; i <= 1; i++) {
                const u16 obj = build_menu_get_tile_obj(world_, static_cast<i16>(world_.map_seed_y + i), world_.map_seed_x);
                const u8 bldg_id = build_menu_get_tile_bldg(world_, static_cast<i16>(world_.map_seed_y + i), world_.map_seed_x);
                const u8 owner = world_.tile_defs[obj].region_idx;
                if (obj >= 0xF8U && owner != 0xFFU &&
                    world_.regions[owner]->side == 0U &&
                    world_.tile_defs[obj].condition <= min_lvl) {
                    min_lvl = world_.tile_defs[obj].condition;
                }
                if (owner != 0xFFU && world_.regions[owner]->side == 0U) {
                    total_w = static_cast<i16>(total_w + static_cast<i16>(kBldgDefs[bldg_id].width_tiles));
                }
                i8 amb = kBldgDefs[bldg_id].ambient_snd;
                if (world_.tile_defs[obj].condition > 5U && amb == static_cast<i8>(0x86)) {
                    cnt_86++;
                    if (cnt_86 < 2U) {
                        amb = 0;
                    }
                }
                if (amb != 0) {
                    if (dig_track == -1) {
                        dig_track = amb;
                    } else if (visual_rng_.range(2U) == 0U) {
                        dig_track = amb;
                    }
                }
            }

            if (mask == 0x1000U && dig_track == -1 && min_lvl != 0xFFU) {
                if (min_lvl < 5U) {
                    dig_track = 'a';
                } else if (total_w >= 3) {
                    dig_track = '^';
                }
            }

            if (dig_track == -1) {
                switch (terrain_tile_slope_class(world_, world_.map_seed_y, static_cast<i16>(world_.map_seed_x + 1))) {
                case 0:
                    dig_track = static_cast<i8>(0x80);
                    break;
                case 1:
                    dig_track = static_cast<i8>(0x83);
                    break;
                case 2:
                    dig_track = (world_.cur_season == 2U) ? static_cast<i8>(0x7A) : static_cast<i8>(0x76);
                    break;
                case 3:
                    dig_track = (world_.cur_season == 2U) ? static_cast<i8>(0x7A) : static_cast<i8>(0x7D);
                    break;
                case 4:
                    dig_track = static_cast<i8>(0x7A);
                    break;
                }
            }
        }
    }
    hud_.pending_dig_track = dig_track;
    return dig_track;
}

void Terrain3DRenderer::draw_3d_overlays(RectBuf *clip)
{
    u8 drew = 0U;

    hud_.anim_dirty = 0U;
    for (u16 i = hud_.proj_row_start[0]; i < hud_.proj_row_end[0]; i++) {
        const i16 col = hud_.proj_sq_col[i];
        if (col > -3 && col < 2) {
            const i16 bldg_id = static_cast<i16>(rel_bldg(col, 0));
            if (assets_.bldg_anim_flags[bldg_id][hud_.proj_sq_side[i]] != 0U) {
                const i16 elev = build_bldg_base_elev(col, bldg_id);
                sprite_anim_draw(assets_, hud_, col, assets_.bldg_anim_flags[bldg_id][hud_.proj_sq_side[i]],
                                 hud_.proj_sq_x1[i], static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[0]) - elev), clip);
                drew = 1U;
            }
            if (hud_.view_build_slots[static_cast<size_t>(col + 2)] != -1) {
                if (hud_.view_build_cont[static_cast<size_t>(col + 2)] == 0U) {
                    const i16 qidx = hud_.view_build_slots[static_cast<size_t>(col + 2)];
                    const i16 elev = build_scaff_base_elev(col, static_cast<i16>(world_.build_queue[qidx].width_tiles));
                    draw_scaffold(hud_.proj_sq_x1[i], static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[0]) - elev), qidx, clip);
                    drew = 1U;
                } else if (col == -2) {
                    const i16 qidx = hud_.view_build_slots[0];
                    const i16 elev = build_scaff_base_elev(-2, static_cast<i16>(world_.build_queue[qidx].width_tiles));
                    draw_scaffold(static_cast<i16>(hud_.proj_sq_x1[i] - 0x30),
                                  static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[0]) - elev), qidx, clip);
                    drew = 1U;
                }
            }
        }
    }
    if (drew != 0U) {
        draw_foreground(clip);
    }
}

} // namespace stronghold
