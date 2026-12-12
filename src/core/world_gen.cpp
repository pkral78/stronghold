/*
 * world_gen.cpp: Procedural world/terrain generator, river carving, elevation,
 *                slope passability, and new-game/session reset.
 */
#include <cctype>
#include <cstdlib>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

namespace {

constexpr i16 kMapW = 148; /* 0x94 */
constexpr i16 kMapH = 60;  /* 0x3C */

} // namespace

/* Mark water triangle bits (1 and 2) in world.map across full map */
void world_mark_water_tris(GameEngine &engine)
{
    WorldMap &map = engine.world_mut().map;

    for (i16 y = 0; y < kMapH - 1; y++) {
        for (i16 x = 0; x < kMapW - 1; x++) {
            u16 &flag = map.flags_mut(x, y);
            const i8 e00 = map.elev(x, y);
            const i8 e10 = map.elev(static_cast<i16>(x + 1), y);
            const i8 e01 = map.elev(x, static_cast<i16>(y + 1));
            const i8 e11 = map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1));

            if ((flag & 4U) == 0U) {
                if (e00 == 0 && e11 == 0 && e01 == 0) {
                    flag |= 1U;
                }
                if (e00 == 0 && e11 == 0 && e10 == 0) {
                    flag |= 2U;
                }
            } else {
                if (e01 == 0 && e10 == 0 && e00 == 0) {
                    flag |= 1U;
                }
                if (e01 == 0 && e10 == 0 && e11 == 0) {
                    flag |= 2U;
                }
            }
        }
    }
}

/* Procedural heightmap, river carving, forest & rock placement */
void world_gen_map(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    WorldMap &map = world.map;
    i8 drift[kMapW];
    i8 cur_drift = 0;
    i16 x, y, elev, slope, jitter, r;
    i16 d1, d2;
    u16 obj_id;
    u8 tile_type;

    for (x = 0; x < kMapW; x++) {
        if (engine.rand_range(10) == 0) {
            cur_drift = static_cast<i8>(cur_drift + static_cast<i16>(engine.rand_range(2)) * 2 - 1);
            if (cur_drift < -1) cur_drift = -1;
            if (cur_drift >  1) cur_drift =  1;
        }
        if (x == 0 || x == kMapW - 1) {
            cur_drift = 0;
        }
        drift[x] = cur_drift;
    }

    elev  = 0;
    slope = 0;
    map.clear_flags_and_objs();

    for (y = 0; y < kMapH; y++) {
        if ((y & 1) == 0) {
            for (x = 0; x < kMapW; x++) {
                elev = 0;
                if (x != 0) {
                    elev = map.elev(static_cast<i16>(x - 1), y);
                }
                if (y != 0) {
                    /* Preserve classic 1993 linear-row wrap when drift[0] == -1 or drift[kMapW-1] == +1 */
                    const i32 lin = static_cast<i32>(y - 1) * kMapW + x + drift[x];
                    elev = static_cast<i16>(elev + map.elev(static_cast<i16>(lin % kMapW),
                                                            static_cast<i16>(lin / kMapW)));
                }
                elev >>= 1;

                if (x != 0 && drift[x - 1] != drift[x]) {
                    r = static_cast<i16>(engine.rand_range(8));
                    if (r == 1) drift[x] = drift[x - 1];
                    else if (r == 2) drift[x - 1] = drift[x];
                }

                if (engine.rand_range(16) == 0) {
                    if (x != 0) {
                        cur_drift = static_cast<i8>(drift[x - 1] + static_cast<i16>(engine.rand_range(2)) * 2 - 1);
                        if (cur_drift < -1) cur_drift = -1;
                        if (cur_drift >  1) cur_drift =  1;
                        drift[x] = cur_drift;
                    }
                    if      (elev <  1) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(9))  - 2);
                    else if (elev < 22) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(8))  - 5);
                    else if (elev < 43) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(16)) - 8);
                    else if (elev < 65) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(11)) - 5);
                    else if (elev < 86) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(8))  - 4);
                    else                slope = static_cast<i16>(static_cast<i16>(engine.rand_range(17)) - 8);
                }

                if      (elev <  1) jitter = 11;
                else if (elev < 22) jitter = 5;
                else if (elev < 43) jitter = 15;
                else if (elev < 65) jitter = 5;
                else if (elev < 86) jitter = 19;
                else                jitter = 9;

                elev = static_cast<i16>(slope + elev + (static_cast<i16>(engine.rand_range(jitter)) - (jitter >> 1)) + 1);
                if (elev < -35) {
                    elev  = -35;
                    slope = static_cast<i16>(std::abs(slope));
                }
                if (elev > 127) {
                    elev  = 127;
                    slope = static_cast<i16>(-std::abs(slope));
                }
                map.set_elev(x, y, static_cast<i8>(elev));
            }
        } else {
            for (x = kMapW - 1; x >= 0; x--) {
                elev = 0;
                if (x != kMapW - 1) {
                    elev = map.elev(static_cast<i16>(x + 1), y);
                }
                if (y != 0) {
                    /* Preserve classic 1993 linear-row wrap when drift[0] == -1 or drift[kMapW-1] == +1 */
                    const i32 lin = static_cast<i32>(y - 1) * kMapW + x + drift[x];
                    elev = static_cast<i16>(elev + map.elev(static_cast<i16>(lin % kMapW),
                                                            static_cast<i16>(lin / kMapW)));
                }
                elev >>= 1;

                if (x != kMapW - 1 && drift[x + 1] != drift[x]) {
                    r = static_cast<i16>(engine.rand_range(16));
                    if (r == 1) drift[x] = drift[x + 1];
                    else if (r == 2) drift[x + 1] = drift[x];
                }

                if (engine.rand_range(16) == 0) {
                    if (x != kMapW - 1) {
                        cur_drift = static_cast<i8>(drift[x + 1] + static_cast<i16>(engine.rand_range(2)) * 2 - 1);
                        if (cur_drift < -1) cur_drift = -1;
                        if (cur_drift >  1) cur_drift =  1;
                        drift[x] = cur_drift;
                    }
                    if      (elev <  1) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(9))  - 2);
                    else if (elev < 22) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(8))  - 5);
                    else if (elev < 43) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(16)) - 8);
                    else if (elev < 65) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(11)) - 5);
                    else if (elev < 86) slope = static_cast<i16>(static_cast<i16>(engine.rand_range(8))  - 4);
                    else                slope = static_cast<i16>(static_cast<i16>(engine.rand_range(17)) - 8);
                }

                if      (elev <  1) jitter = 11;
                else if (elev < 22) jitter = 5;
                else if (elev < 43) jitter = 15;
                else if (elev < 65) jitter = 5;
                else if (elev < 86) jitter = 19;
                else                jitter = 9;

                elev = static_cast<i16>(slope + elev + (static_cast<i16>(engine.rand_range(jitter)) - (jitter >> 1)) + 1);
                if (elev < -127) {
                    elev  = -127;
                    slope = static_cast<i16>(std::abs(slope));
                }
                if (elev > 127) {
                    elev  = 127;
                    slope = static_cast<i16>(-std::abs(slope));
                }
                map.set_elev(x, y, static_cast<i8>(elev));
            }
        }
    }

    /* Clamp negatives to sea level (0) and choose triangle split diagonal */
    for (y = 0; y < kMapH; y++) {
        for (x = 0; x < kMapW; x++) {
            if (map.elev(x, y) < 0) {
                map.set_elev(x, y, 0);
            }
            if (x != kMapW - 1 && y != kMapH - 1) {
                d1 = static_cast<i16>(std::abs(static_cast<int>(map.elev(x, static_cast<i16>(y + 1))) -
                                               static_cast<int>(map.elev(static_cast<i16>(x + 1), y))));
                d2 = static_cast<i16>(std::abs(static_cast<int>(map.elev(x, y)) -
                                               static_cast<int>(map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)))));
                if (d1 < d2) {
                    map.flags_mut(x, y) |= 4U;
                }
            }
        }
    }

    world_mark_water_tris(engine);
    world_carve_rivers(engine);
    world_mark_water_tris(engine);

    /* Scatter trees (0x3d..0x42) and rocks/features (0x67..0x6f) by elevation */
    for (y = 0; y < kMapH - 1; y++) {
        for (x = 0; x < kMapW - 1; x++) {
            if (map.elev(x, y) != 0 &&
                map.elev(static_cast<i16>(x + 1), y) != 0 &&
                map.elev(x, static_cast<i16>(y + 1)) != 0 &&
                map.water_mask(x, y) == 0U) {
                elev = map.elev(x, y);
                if (elev > 0x6A) {
                    r = static_cast<i16>(engine.rand_range(4));
                    if ((r == 2 || r == 3) && map.is_flat(x, y, &world.flat_fail_reason)) {
                        map.set_obj(x, y, static_cast<u16>(engine.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x55) {
                    r = static_cast<i16>(engine.rand_range(4));
                    if (r == 1 && map.is_flat(x, y, &world.flat_fail_reason)) {
                        if (engine.rand_range(2) == 0) {
                            map.set_obj(x, y, static_cast<u16>(engine.rand_range(6) + 0x3D));
                        } else {
                            map.set_obj(x, y, static_cast<u16>(engine.rand_range(9) + 0x67));
                        }
                    } else if (r == 3 && map.is_flat(x, y, &world.flat_fail_reason)) {
                        map.set_obj(x, y, static_cast<u16>(engine.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x3F) {
                    if (engine.rand_range(4) == 3 && map.is_flat(x, y, &world.flat_fail_reason) &&
                        engine.rand_range(2) != 0) {
                        map.set_obj(x, y, static_cast<u16>(engine.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x2A) {
                    r = static_cast<i16>(engine.rand_range(4));
                    if (r == 1) {
                        map.set_obj(x, y, static_cast<u16>(engine.rand_range(6) + 0x3D));
                    } else if (r == 3 && map.is_flat(x, y, &world.flat_fail_reason)) {
                        map.set_obj(x, y, static_cast<u16>(engine.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x15) {
                    switch (engine.rand_range(4)) {
                        case 0:
                        case 1:
                        case 2:
                        case 3:
                            map.set_obj(x, y, static_cast<u16>(engine.rand_range(6) + 0x3D));
                            break;
                    }
                } else {
                    r = static_cast<i16>(engine.rand_range(4));
                    if (r == 2) {
                        map.set_obj(x, y, static_cast<u16>(engine.rand_range(6) + 0x3D));
                    } else if (r == 3 && map.is_flat(x, y, &world.flat_fail_reason) && engine.rand_range(2) == 0) {
                        map.set_obj(x, y, static_cast<u16>(engine.rand_range(9) + 0x67));
                    }
                }
            }
        }
    }

    /* Place 2-tile ridge/cliff formations (0x92..0x96) */
    for (y = 1; y < kMapH - 2; y++) {
        for (x = 1; x < kMapW - 2; x++) {
            const i8 e_cur = map.elev(x, y);
            const i8 e_r   = map.elev(static_cast<i16>(x + 1), y);
            if (engine.rand_range(2) == 0 &&
                map.elev(static_cast<i16>(x - 1), y) != 0 &&
                map.elev(static_cast<i16>(x - 1), static_cast<i16>(y + 1)) != 0 &&
                e_cur != 0 &&
                map.elev(x, static_cast<i16>(y + 1)) != 0 &&
                e_r != 0 &&
                map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) != 0 &&
                e_cur <= e_r &&
                e_cur <= map.elev(static_cast<i16>(x - 1), y) &&
                e_cur <= map.elev(x, static_cast<i16>(y - 1)) &&
                e_r <= map.elev(static_cast<i16>(x + 1), static_cast<i16>(y - 1)) &&
                e_cur <= map.elev(x, static_cast<i16>(y + 1)) &&
                e_r <= map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) &&
                map.water_mask(x, y) == 0U &&
                map.water_mask(static_cast<i16>(x - 1), y) == 0U &&
                map.tile_slope_class(x, y) == 2U) {
                obj_id = (x >= 2) ? map.obj(static_cast<i16>(x - 2), y) : 0U;
                tile_type = world.tile_defs[obj_id].bldg_id;
                if (kBldgDefs[tile_type].width_tiles < 2 &&
                    map.tile_slope_class(x, y) < 3U) {
                    map.set_obj(static_cast<i16>(x - 1), y, static_cast<u16>(engine.rand_range(5) + 0x92));
                    map.set_obj(x, y, 0U);
                }
            }
        }
    }

    world_mark_slopes(engine);
}

/* Initialize first 248 (0xf8) base tile definitions (9 bytes each) */
void world_init_tile_defs(GameEngine &engine)
{
    engine.world_mut().init_tile_defs();
}

/* Reset active unit count to 0 */
void world_clear_units(GameEngine &engine)
{
    engine.world_mut().clear_units();
}

/* Purge audio, reset session world state, and notify UI/render to free temp buffers */
void world_reset_session(GameEngine &engine)
{
    engine.events().on_audio_purge();
    engine.world_mut().reset_session();
    engine.config_mut().capitalize_buf[0] = '\0';
    engine.flush_temp_strings();
    engine.events().on_session_reset();
}

/* Reset all kingdom/world state and generate a new map */
void world_new_game(GameEngine &engine)
{
    WorldState &world   = engine.world_mut();
    BattleScene &battle = engine.battle_mut();
    EngineConfig &cfg   = engine.config_mut();

    world.tile_def_count = 0xF8;
    world_init_tile_defs(engine);
    battle.view_ents_synced = 0;
    world_reset_session(engine);

    world.region_count      = 0;
    world.player_party_count = 0;
    world.max_party_members = 5;
    world.pending_place_reg = 0;
    world.build_queue_count = 0;
    world.ai_tick_timer     = 0;
    world.season_tick_timer = 0;
    world.econ_tick_timer   = 0;
    world.sim_tick_count    = 0UL;
    world.enemy_wave        = 0;

    world.season_idx = static_cast<u8>(engine.rand_range(4) * 3);
    if (cfg.suppress_msgs == 0) {
        world.river_count = static_cast<u8>(engine.rand_range(40));
    } else {
        world.season_idx  = 0;
        world.river_count = 20;
    }

    world_gen_map(engine);
    orders_clear_all(engine);
    world_clear_units(engine);
    offscreen_reset_world_sim(engine);

    world.map_seed_y        = 0x48;
    world.map_seed_x        = 0x1E;
    world.game_in_progress  = 1;
    world.lord_roll_seed    = 0UL;
    world.game_day          = 0;
    std::memset(world.enemy_tier_defeated.data(), 0, 2);
    world.growth_promotions = 0;
    world.enemies_defeated  = 0;
    world.victory_recorded  = 0;
    world.player_bldg_count = 0;
    world.common_fund       = 0L;
    cfg.hud_dirty           = 0;
    world.cur_season        = 0;
    world.season_day        = 0;

    if (world.difficulty > 2) {
        world.monster_threat = 2;
    }
    world.game_year     = 0;
    world.outpost_count = 0;
    world.events_dirty  = 0;

    kingdom_reset_ui(engine);
    engine.events().on_world_loaded();
}

/* Check if stepping into (x, y) from dir avoids touching existing water */
i16 world_river_dir_clear(GameEngine &engine, i16 x, i16 y, u8 dir)
{
    const WorldMap &map = engine.world().map;
    for (u8 d = 0; d < 4; d++) {
        if (d != static_cast<u8>(dir ^ 2U) &&
            map.water_mask(static_cast<i16>(x + kDirDx[d]), static_cast<i16>(y + kDirDy[d])) != 0U) {
            return 0;
        }
    }
    return 1;
}

/* Choose next downhill direction for river carving */
u8 world_pick_river_dir(GameEngine &engine, i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt)
{
    const WorldMap &map = engine.world().map;
    u16 best_clean_elev, best_any_elev, cand_elev;
    u8 best_clean = 0xFF, best_any = 0xFF, any_clean = 0xFF, fallback = 0xFF;
    u8 start_dir, d, turn;

    best_clean_elev = static_cast<u16>(map.quad_elev_sum(x, y) + 20);
    best_any_elev   = best_clean_elev;
    start_dir       = static_cast<u8>(engine.rand_range(4));
    d               = start_dir;

    do {
        turn = static_cast<u8>((d - static_cast<u8>(prev_dir)) & 3U);
        if (turn != 2 && (*turn_cnt < 2 || *turn_dir != turn)) {
            fallback  = d;
            cand_elev = static_cast<u16>(map.quad_elev_sum(static_cast<i16>(x + kDirDx[d]),
                                                           static_cast<i16>(y + kDirDy[d])));
            if (cand_elev <= best_any_elev) {
                best_any      = d;
                best_any_elev = cand_elev;
            }
            if (world_river_dir_clear(engine, static_cast<i16>(x + kDirDx[d]), static_cast<i16>(y + kDirDy[d]), d)) {
                any_clean = d;
                if (cand_elev <= best_clean_elev) {
                    best_clean      = d;
                    best_clean_elev = cand_elev;
                }
            }
        }
        d = static_cast<u8>((d + 1U) & 3U);
    } while (d != start_dir);

    if      (best_clean != 0xFF) d = best_clean;
    else if (any_clean  != 0xFF) d = any_clean;
    else if (best_any   != 0xFF) d = best_any;
    else                         d = fallback;

    turn = static_cast<u8>((d - static_cast<u8>(prev_dir)) & 3U);
    if (turn != 0) {
        if (*turn_dir == turn) {
            (*turn_cnt)++;
        } else {
            *turn_cnt = 0;
            *turn_dir = turn;
        }
    }
    return d;
}

/* Mark water triangle flags for a single tile (x, y) */
void world_mark_water_cell(GameEngine &engine, i16 x, i16 y)
{
    WorldMap &map = engine.world_mut().map;

    if (x < 0 || x >= kMapW - 1 || y < 0 || y >= kMapH - 1) {
        return;
    }

    u16 &flag = map.flags_mut(x, y);
    const i8 e00 = map.elev(x, y);
    const i8 e10 = map.elev(static_cast<i16>(x + 1), y);
    const i8 e01 = map.elev(x, static_cast<i16>(y + 1));
    const i8 e11 = map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1));

    if ((flag & 4U) == 0U) {
        if (e00 == 0 && e11 == 0 && e01 == 0) {
            flag |= 1U;
        }
        if (e00 == 0 && e11 == 0 && e10 == 0) {
            flag |= 2U;
        }
    } else {
        if (e01 == 0 && e10 == 0 && e00 == 0) {
            flag |= 1U;
        }
        if (e01 == 0 && e10 == 0 && e11 == 0) {
            flag |= 2U;
        }
    }
}

/* Carve world.river_count rivers downhill toward the sea */
void world_carve_rivers(GameEngine &engine)
{
    static constexpr u8 river_bits[16] = { 3, 6, 0, 1, 5, 3, 1, 0, 0, 2, 3, 5, 2, 0, 6, 3 };
    static constexpr u8 corner_lut[8]  = { 0, 1, 1, 2, 2, 3, 3, 0 };
    WorldState &world = engine.world_mut();
    WorldMap &map = world.map;

    for (i16 r = 0; r < static_cast<i16>(world.river_count); r++) {
        i16 x = static_cast<i16>(engine.rand_range(kMapW - 1));
        i16 y = static_cast<i16>(engine.rand_range(kMapH - 1));

        u8 min_e = 100;
        u8 e1;
        e1 = map.elev_u8(x, y);                                                   if (e1 < min_e) min_e = e1;
        e1 = map.elev_u8(static_cast<i16>(x + 1), y);                             if (e1 < min_e) min_e = e1;
        e1 = map.elev_u8(x, static_cast<i16>(y + 1));                             if (e1 < min_e) min_e = e1;
        e1 = map.elev_u8(static_cast<i16>(x + 1), static_cast<i16>(y + 1));       if (e1 < min_e) min_e = e1;

        map.set_elev(x, y, static_cast<i8>(min_e));
        map.set_elev(static_cast<i16>(x + 1), y, static_cast<i8>(min_e));
        map.set_elev(x, static_cast<i16>(y + 1), static_cast<i8>(min_e));
        map.set_elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1), static_cast<i8>(min_e));

        if (min_e == 0) {
            world_mark_water_cell(engine, x, y);
            world_mark_water_cell(engine, static_cast<i16>(x - 1), y);
            world_mark_water_cell(engine, static_cast<i16>(x + 1), y);
            world_mark_water_cell(engine, x, static_cast<i16>(y - 1));
            world_mark_water_cell(engine, x, static_cast<i16>(y + 1));
        }

        u8 turn_dir = 0;
        u8 turn_cnt = 0;
        u8 cur_dir  = static_cast<u8>(engine.rand_range(4));

        while (x >= 0 && x < kMapW - 1 && y >= 0 && y < kMapH - 1) {
            if (map.elev(x, y) == 0 &&
                map.elev(static_cast<i16>(x + 1), y) == 0 &&
                map.elev(x, static_cast<i16>(y + 1)) == 0 &&
                map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) == 0) {
                break;
            }
            if ((map.flags(x, y) & 3U) == 3U) {
                break;
            }
            if ((map.flags(x, y) & 3U) != 0U) {
                map.flags_mut(x, y) |= 3U;
            }

            u8 next_dir = world_pick_river_dir(engine, x, y, static_cast<char>(cur_dir), &turn_dir, &turn_cnt);
            if (next_dir == 0xFF || cur_dir == static_cast<u8>(next_dir ^ 2U) ||
                river_bits[static_cast<u16>(cur_dir) * 4U + static_cast<u16>(next_dir)] == 0) {
                break;
            }

            map.flags_mut(x, y) &= 0xFFFBU;
            map.flags_mut(x, y) |=
                static_cast<u16>(river_bits[static_cast<u16>(cur_dir) * 4U + static_cast<u16>(next_dir)]);

            e1 = map.elev_u8(static_cast<i16>(x + (corner_lut[cur_dir * 2] & 1U)),
                             static_cast<i16>(y + (corner_lut[cur_dir * 2] >> 1)));
            u8 e2 = map.elev_u8(static_cast<i16>(x + (corner_lut[cur_dir * 2 + 1] & 1U)),
                                static_cast<i16>(y + (corner_lut[cur_dir * 2 + 1] >> 1)));
            if (e1 < min_e) min_e = e1;
            if (e2 < min_e) min_e = e2;

            map.set_elev(static_cast<i16>(x + (corner_lut[next_dir * 2] & 1U)),
                         static_cast<i16>(y + (corner_lut[next_dir * 2] >> 1)), static_cast<i8>(min_e));
            map.set_elev(static_cast<i16>(x + (corner_lut[next_dir * 2 + 1] & 1U)),
                         static_cast<i16>(y + (corner_lut[next_dir * 2 + 1] >> 1)), static_cast<i8>(min_e));

            if (min_e == 0) {
                world_mark_water_cell(engine, x, y);
                world_mark_water_cell(engine, static_cast<i16>(x - 1), y);
                world_mark_water_cell(engine, static_cast<i16>(x + 1), y);
                world_mark_water_cell(engine, x, static_cast<i16>(y - 1));
                world_mark_water_cell(engine, x, static_cast<i16>(y + 1));
            }

            x = static_cast<i16>(x + kDirDx[next_dir]);
            y = static_cast<i16>(y + kDirDy[next_dir]);
            cur_dir = next_dir;
        }
    }
}

/* Precompute steep-slope impassability bits (bits 4..7) in world.map */
void world_mark_slopes(GameEngine &engine)
{
    WorldMap &map = engine.world_mut().map;

    for (i16 x = 0; x < kMapW; x++) {
        for (i16 y = 0; y < kMapH; y++) {
            for (u8 d = 0; d < 4; d++) {
                if (build_edge_steep(engine, x, y, d) != 0) {
                    map.flags_mut(x, y) |= static_cast<u16>(0x10U << d);
                }
            }
        }
    }
}

/* Strip spaces and lowercase answer string in-place */
void app_normalize_answer(char *str)
{
    if (str == nullptr) {
        return;
    }
    i16 w = 0;
    for (i16 r = 0; str[r] != '\0'; r++) {
        if (str[r] != ' ') {
            str[w++] = static_cast<char>(std::tolower(static_cast<unsigned char>(str[r])));
        }
    }
    str[w] = '\0';
}

} // namespace stronghold
