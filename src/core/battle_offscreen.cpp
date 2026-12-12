/*
 * battle_offscreen.cpp: Headless off-screen battle resolver, stronghold capture,
 *                       rusting, disease, wave 2 triggers, victory & defeat events.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

/* Snaps tile X coordinate to its 4-tile sector center. */
i16 offscreen_tile_to_map_x(i16 x)
{
    return static_cast<i16>((x + 2) & ~3);
}

/* Recomputes the in_combat flag for every unit pair sharing a tile. */
void offscreen_reset_world_sim(GameEngine &engine)
{
    WorldState &world = engine.world_mut();

    for (u16 i = 0U; i < world.unit_count; i++) {
        world.units[i].in_combat = 0U;
    }

    for (u16 i = 0U; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (u->in_combat == 0U) {
            const u8 side = kUnitDefs[u->unit_type].side;
            const i16 xm = offscreen_tile_to_map_x(u->x);
            const i16 uy = u->y;

            for (u16 j = 0U; j < world.unit_count; j++) {
                Unit *u2 = &world.units[j];
                if (u2->y == uy &&
                    kUnitDefs[u2->unit_type].side != side &&
                    offscreen_tile_to_map_x(u2->x) == xm) {
                    u->in_combat = 1U;
                    u2->in_combat = 1U;
                    break;
                }
            }
        }
    }
}

/* Computes an off-screen combat rating for world unit `unit_idx`. */
i8 offscreen_unit_combat_rating(GameEngine &engine, i16 unit_idx)
{
    Unit *u = &engine.world_mut().units[static_cast<u16>(unit_idx)];
    i8 rating = static_cast<i8>(static_cast<i8>(u->level) +
                                ent_get_unit_weapon_bonus(u) +
                                static_cast<i8>(kUnitDefs[u->unit_type].undead_hd) +
                                static_cast<i8>(kUnitDefs[u->unit_type].power_bonus) +
                                9 -
                                unit_calc_ac(engine, u));
    if (rating < 0) {
        rating = 0;
    }
    return rating;
}

/* Resolves one off-screen combat round on the tile occupied by first_idx. */
void battle_offscreen_resolve_tile(GameEngine &engine, u16 first_idx)
{
    WorldState &world = engine.world_mut();
    i32 power[2] = { 0, 0 };
    i8 best_wpn[2] = { -127, -127 };
    i8 best_mag[2] = { -127, -127 };

    Unit *u = &world.units[first_idx];
    const i16 ty = u->y;
    const i16 txm = offscreen_tile_to_map_x(u->x);

    u16 cur = first_idx;
    u16 last_idx = first_idx;
    do {
        u = &world.units[cur];
        const u8 uid = u->unit_type;
        u->battle_done = 1U;
        const u8 side = kUnitDefs[uid].side;
        const u8 rating = static_cast<u8>(offscreen_unit_combat_rating(engine, static_cast<i16>(cur)));
        power[side] += static_cast<i32>(static_cast<u32>(rating) * static_cast<u32>(rating) * static_cast<u32>(u->count));

        const u16 w0 = kUnitDefs[uid].flags1;
        const u16 w1 = kUnitDefs[uid].flags2;
        if ((w0 & UDEF1_NO_MELEE_WPN) == 0U && (w1 & UDEF2_RANGED_NO_WPN_BON) == 0U) {
            const i8 b = ent_get_unit_weapon_bonus(u);
            if (best_wpn[side] < b) {
                best_wpn[side] = b;
            }
        }
        if ((w0 & UDEF1_NO_MELEE_WPN) == 0U) {
            const i8 b = ent_get_unit_weapon_bonus(u);
            if (best_mag[side] < b) {
                best_mag[side] = b;
            }
        }
        if (best_mag[side] < 2 && (w0 & UDEF1_MAGE) != 0U) {
            best_mag[side] = 2;
        }
        if (best_wpn[side] < 2 && (w0 & UDEF1_MAGE) != 0U && u->level >= 5U) {
            best_wpn[side] = 2;
        }

        last_idx = cur;
        do {
            cur++;
        } while (cur < world.unit_count &&
                 (world.units[cur].y != ty ||
                  offscreen_tile_to_map_x(world.units[cur].x) != txm));
    } while (cur < world.unit_count);

    i32 max_pwr = 200;
    if (power[0] > max_pwr) max_pwr = power[0];
    if (power[1] > max_pwr) max_pwr = power[1];

    power[0] = (power[0] * 200) / max_pwr + 20;
    power[1] = (power[1] * 200) / max_pwr + 20;

    const u16 roll0 = engine.rand_range(static_cast<i16>(power[0]));
    const u16 roll1 = engine.rand_range(static_cast<i16>(power[1]));
    const u16 dmg0  = engine.rand_range(static_cast<i16>(power[0]));
    const u16 dmg1  = engine.rand_range(static_cast<i16>(power[1]));

    u16 losses;
    u8 losing_side;
    if (roll0 > roll1) {
        losses = static_cast<u16>(dmg0 / (dmg1 + 1U) + 1U);
        losing_side = 1U;
    } else if (dmg1 > dmg0) {
        losses = static_cast<u16>(dmg1 / (dmg0 + 1U) + 1U);
        losing_side = 0U;
    } else {
        return;
    }
    if (losses > 2U) {
        losses = 2U;
    }

    u8 best_victim_lvl = 0xFFU;
    u8 best_killer_lvl = 0U;
    u16 victim_idx = 0xFFFFU;
    u16 killer_idx = 0xFFFFU;

    for (u16 i = first_idx; i <= last_idx; i++) {
        u = &world.units[i];
        if (u->y == ty && offscreen_tile_to_map_x(u->x) == txm) {
            const u8 uid = u->unit_type;
            if (kUnitDefs[uid].side == losing_side) {
                if (u->level < best_victim_lvl ||
                    (u->level == best_victim_lvl && engine.rand_range(2) == 0U)) {
                    const u16 w1 = kUnitDefs[uid].flags2;
                    const u16 w2 = kUnitDefs[uid].flags3;
                    const u8 win_side = static_cast<u8>(losing_side ^ 1U);
                    if (((w2 & UDEF3_REQ_PLUS2_WPN) == 0U || best_mag[win_side] >= 2) &&
                        ((w1 & UDEF2_REQ_MAGIC_WPN) == 0U || best_mag[win_side] >= 1) &&
                        ((w1 & UDEF2_MISSILE_IMMUNE) == 0U || best_wpn[win_side] >= 0)) {
                        best_victim_lvl = u->level;
                        victim_idx = i;
                    }
                }
            } else {
                if (u->level > best_killer_lvl ||
                    (u->level == best_killer_lvl && engine.rand_range(2) == 0U)) {
                    best_killer_lvl = u->level;
                    killer_idx = i;
                }
            }
        }
    }

    if (killer_idx == 0xFFFFU) {
        return;
    }

    if (victim_idx == 0xFFFFU) {
        Unit *ku = &world.units[killer_idx];
        const u8 kuid = ku->unit_type;
        sim_on_unit_exit_view(engine, ku, ku->move_dir);
        sim_update_unit_order(engine, static_cast<i16>(killer_idx), 0, 0, nullptr);
        if (kUnitDefs[kuid].side == 0U) {
            engine.events().on_message(
                MsgTarget::ModalBanner,
                engine.fmt_temp("Intelligence reports %s unit fleeing from battle. (%d, %d)",
                                kUnitDefs[kuid].name,
                                static_cast<int>(txm),
                                static_cast<int>(ty)),
                false);
        }
    } else {
        Unit *vu = &world.units[victim_idx];
        Unit *ku = &world.units[killer_idx];
        const u8 kuid = ku->unit_type;

        if (static_cast<u16>(vu->count) <= losses) {
            losses = static_cast<u16>(vu->count);
        }
        vu->count = static_cast<u8>(vu->count - static_cast<u8>(losses));
        combat_award_kill_xp(engine, vu, static_cast<u8>(losses), ku);
        engine.ai().on_unit_casualty(vu->region_idx);

        if (vu->count == 0U) {
            return;
        }

        offscreen_try_rust_weapon(engine, static_cast<i16>(victim_idx));

        const u16 kw1 = kUnitDefs[kuid].flags2;
        if ((kw1 & UDEF2_DISEASE) != 0U && (vu->status_flags & to_raw(UnitStatus::Diseased)) == 0U) {
            if (spell_unit_saving_throw(engine, vu, 0U) == 0U) {
                vu->status_flags |= to_raw(UnitStatus::Diseased);
                engine.events().on_message(
                    MsgTarget::ModalBanner,
                    engine.fmt_temp("Intelligence reports %s unit infected with disease. (%d, %d)",
                                    kUnitDefs[vu->unit_type].name,
                                    static_cast<int>(txm),
                                    static_cast<int>(ty)),
                    false);
            }
        }

        if ((kw1 & (UDEF2_DRAIN_1_LVL | UDEF2_DRAIN_2_LVL)) != 0U) {
            if (spell_unit_saving_throw(engine, vu, 3U) == 0U) {
                const u8 drain = ((kw1 & UDEF2_DRAIN_2_LVL) != 0U) ? 2U : 1U;
                if (spell_drain_unit_levels(engine, vu, drain) != 0U) {
                    if (engine.config().debug_flag != 0U) {
                        std::printf("kill 3\r");
                    }
                    if (vu->count != 0U) {
                        vu->count--;
                    }
                }
                engine.events().on_message(
                    MsgTarget::ModalBanner,
                    engine.fmt_temp("Intelligence reports %s unit drained of energy. (%d, %d)",
                                    kUnitDefs[vu->unit_type].name,
                                    static_cast<int>(txm),
                                    static_cast<int>(ty)),
                    false);
            }
        }
    }
}

/* Steps all off-screen battles, unit disease, and cleans up 0-member units. */
void battle_offscreen_tick(GameEngine &engine, u8 *dirty_out)
{
    WorldState &world = engine.world_mut();
    const BattleScene &battle = engine.battle();
    EngineConfig &cfg = engine.config_mut();

    if (cfg.suppress_msgs != 0U) {
        return;
    }

    for (u16 i = 0U; i < world.unit_count; i++) {
        world.units[i].battle_done = 0U;
    }

    const bool is_2d = engine.view().is_2d_map_view();
    for (u16 i = 0U; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (u->in_combat != 0U && u->battle_done == 0U) {
            if (!(!is_2d &&
                  u->y == world.map_seed_x &&
                  offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(world.map_seed_y))) {
                battle_offscreen_resolve_tile(engine, i);
            }
        }
        offscreen_tick_unit_disease(engine, static_cast<i16>(i));
    }

    cfg.sub_err = 0x20U;
    for (i16 j = static_cast<i16>(static_cast<i16>(world.unit_count) - 1); j >= 0; j--) {
        Unit *u = &world.units[static_cast<u16>(j)];
        if (u->count == 0U) {
            if (!is_2d && engine.construction().tile_in_view(u->x, u->y) != 0U) {
                i16 k;
                for (k = static_cast<i16>(static_cast<i16>(battle.entity_count) - 1); k >= 0; k--) {
                    if (battle.entities[k].unit_idx == j) {
                        break;
                    }
                }
                if (k < 0) {
                    if (kUnitDefs[u->unit_type].side == 0U) {
                        engine.events().on_music_track(8U);
                    } else {
                        engine.events().on_music_track(11U);
                    }
                    unit_remove(engine, static_cast<u16>(j));
                }
            } else {
                engine.events().on_message(
                    MsgTarget::ModalBanner,
                    engine.fmt_temp("Intelligence reports %s unit destroyed. (%d, %d)",
                                    kUnitDefs[u->unit_type].name,
                                    static_cast<int>(offscreen_tile_to_map_x(u->x)),
                                    static_cast<int>(u->y)),
                    false);
                unit_remove(engine, static_cast<u16>(j));
            }
            *dirty_out = 1U;
        }
    }
}

/* Returns 1 if region reg_idx's stronghold structure can be destroyed. */
u8 offscreen_stronghold_vulnerable(GameEngine &engine, u8 reg_idx)
{
    const WorldState &world = engine.world();
    const Region *reg = world.regions[reg_idx].get();
    const i16 rx = reg->castle_x;
    const i16 ry = reg->castle_y;
    const u16 obj = (reg_idx == engine.kingdom().find_player_region())
                        ? world.map.obj(static_cast<i16>(rx - 2), ry)
                        : world.map.obj(static_cast<i16>(rx - 1), ry);

    const TileDef *td = &world.tile_defs[obj];
    if (td->region_idx == reg_idx) {
        if ((kBldgDefs[td->bldg_id].flags & to_raw(BldgFlag::Stronghold)) == 0U) {
            return 1U;
        }
        if (reg->side == 0U && td->condition == 0U) {
            return 1U;
        }
        return 0U;
    }
    return 1U;
}

/* Checks stronghold captures/destructions, triggers wave 2, victory, and game over. */
void battle_offscreen_tick_events(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    EngineConfig &cfg = engine.config_mut();
    u8 won_game = 0U;
    u8 any_fallen = 0U;
    u8 enemy_fallen = 0U;
    u8 sides_alive[2] = { 0U, 0U };
    u8 tmp_flag = 0U;
    char lord_buf[80];
    char msg_buf[120];

    world.events_dirty = 0U;
    if (cfg.suppress_msgs != 0U) {
        return;
    }

    for (u16 r = 0U; r < world.region_count; r++) {
        Region *reg = world.regions[r].get();
        if (reg->is_active == 0U) {
            continue;
        }

        const u8 uid = reg->unit_type;
        const u8 side = reg->side;
        const u16 enemy_mask = static_cast<u16>(0x1000U << (1U - (side != 0U ? 1U : 0U)));
        const i16 rx = reg->castle_x;
        const i16 rxm = offscreen_tile_to_map_x(rx);
        const i16 ry = reg->castle_y;
        u16 flags = 0U;

        for (i16 dx = -2; dx < 2; dx++) {
            flags |= world.map.flags(static_cast<i16>(rxm + dx), ry);
        }

        if ((((flags & enemy_mask) != 0U &&
              offscreen_stronghold_vulnerable(engine, static_cast<u8>(r)) != 0U &&
              offscreen_has_defenders_in_view(engine, rxm, ry, side) == 0U) ||
             (cfg.debug_kill_enemy != 0U && side != 0U) ||
             (cfg.debug_kill_player != 0U && side == 0U))) {
            engine.events().on_audio_stop();
            cfg.debug_kill_enemy = 0U;
            cfg.debug_kill_player = 0U;
            const u8 player_reg = engine.kingdom().find_player_region();

            if (side == 0U) {
                engine.events().on_music_track(0x44U);
            } else {
                engine.events().on_music_track(0x2CU);
                world.enemies_defeated++;
                enemy_fallen = 1U;
            }

            if ((kUnitDefs[uid].flags3 & UDEF3_BOSS_MINDARK) != 0U) {
                (void)std::snprintf(msg_buf, sizeof(msg_buf),
                                    "Mindark's keep destroyed. (%d, %d)",
                                    static_cast<int>(rxm), static_cast<int>(ry));
            } else {
                (void)std::snprintf(msg_buf, sizeof(msg_buf),
                                    "%s stronghold destroyed. (%d, %d)",
                                    unit_format_lord_name(lord_buf, kUnitDefs[uid].name),
                                    static_cast<int>(rxm), static_cast<int>(ry));
            }
            engine.events().on_message(MsgTarget::ModalBanner, msg_buf, false);

            if (player_reg == static_cast<u8>(r)) {
                engine.construction().queue_build(0U, static_cast<i16>(rx - 2), ry, &tmp_flag, 0xFFU);
            } else {
                engine.construction().queue_build(0U, static_cast<i16>(rx - 1), ry, &tmp_flag, 0xFFU);
            }

            engine.events().on_ambient_track(0xFFU);
            reg->is_active = 0U;
            any_fallen = 1U;
            engine.kingdom().reset_party_flags();
            engine.events().on_wait_sound(0x5AU);

            std::memset(sides_alive, 0, sizeof(sides_alive));
            if (side == 0U) {
                engine.events().on_stronghold_fallen(4U, kUnitDefs[reg->unit_type].name, 1U, true);
            } else if (engine.seasons().on_enemy_defeated(static_cast<u8>(r)) == 0U) {
                for (i16 i = 0; i < static_cast<i16>(world.region_count); i++) {
                    if (world.regions[i]->is_active != 0U) {
                        sides_alive[world.regions[i]->side] = 1U;
                    }
                }
                if (sides_alive[1] == 0U && world.enemy_wave >= 2U && world.victory_recorded == 0U &&
                    player_reg != 0xFFU) {
                    const Region *preg = world.regions[player_reg].get();
                    if (preg->alignment == 2U || (preg->alignment == 1U && preg->castle_rank >= 9U)) {
                        won_game = 1U;
                    }
                }
                if (won_game != 0U) {
                    engine.events().on_stronghold_fallen(5U, kUnitDefs[reg->unit_type].name, 2U, false);
                } else {
                    engine.events().on_stronghold_fallen(6U, kUnitDefs[reg->unit_type].name, 3U, false);
                }
            }
            offscreen_on_stronghold_fallen(engine, static_cast<u8>(r));
        }
    }

    if (any_fallen != 0U) {
        const u8 player_reg = engine.kingdom().find_player_region();
        std::memset(sides_alive, 0, sizeof(sides_alive));
        for (u16 r = 0U; r < world.region_count; r++) {
            if (world.regions[r]->is_active != 0U) {
                sides_alive[world.regions[r]->side] = 1U;
            }
        }

        if (player_reg == 0xFFU || world.regions[player_reg]->is_active == 0U) {
            cfg.hud_dirty = 1U;
            engine.events().on_campaign_defeat(nullptr);
        } else if (sides_alive[1] == 0U && world.enemy_wave == 1U) {
            engine.ai().spawn_wave(1U);
        } else if (enemy_fallen != 0U && sides_alive[1] == 0U && world.enemy_wave >= 2U) {
            engine.events().on_all_enemies_defeated(won_game != 0U);
        }
    }
}

/* 1-in-8 chance in off-screen combat to degrade weapon bonus by 1. */
void offscreen_try_rust_weapon(GameEngine &engine, i16 unit_idx)
{
    if (((static_cast<uint64_t>(static_cast<u32>(std::rand())) * 8ULL) /
         (static_cast<uint64_t>(static_cast<u32>(RAND_MAX)) + 1ULL)) == 0ULL) {
        Unit *u = &engine.world_mut().units[static_cast<u16>(unit_idx)];
        if ((kUnitDefs[u->unit_type].flags1 & UDEF1_METAL_WEAPONS) != 0U) {
            const i8 b = ent_get_unit_weapon_bonus(u);
            if (b >= 0) {
                const u8 base = static_cast<u8>(u->equip_packed - (u->equip_packed % 6U));
                u->equip_packed = static_cast<u8>(base + static_cast<u8>(EconomySim::wrap_mod6(static_cast<i8>(b - 1))));
            }
        }
    }
}

/* Reassigns surviving units of a fallen stronghold and unclaims its buildings. */
void offscreen_on_stronghold_fallen(GameEngine &engine, u8 reg_idx)
{
    WorldState &world = engine.world_mut();
    const Region *reg = world.regions[reg_idx].get();
    u16 best_ally_d = 0xFFFFU;
    u16 best_tgt_d = 0xFFFFU;
    u8 ally_reg = 0xFFU;
    u8 tgt_reg = 0xFFU;

    if (reg->side == 0U) {
        for (u8 i = 0U; i < world.region_count; i++) {
            const Region *o = world.regions[i].get();
            if (o->is_active != 0U && o->side == reg->side) {
                const u16 d = static_cast<u16>(std::abs(static_cast<int>(o->castle_x) - static_cast<int>(reg->castle_x)) +
                                               std::abs(static_cast<int>(o->castle_y) - static_cast<int>(reg->castle_y)));
                if (d < best_ally_d) {
                    best_ally_d = d;
                    ally_reg = i;
                }
            }
        }
    } else {
        for (u8 i = 0U; i < world.region_count; i++) {
            const Region *o = world.regions[i].get();
            if (o->is_active != 0U && o->side == 0U) {
                const u16 d = static_cast<u16>(std::abs(static_cast<int>(o->castle_x) - static_cast<int>(reg->castle_x)) +
                                               std::abs(static_cast<int>(o->castle_y) - static_cast<int>(reg->castle_y)) * 2);
                if (d < best_tgt_d) {
                    best_tgt_d = d;
                    tgt_reg = i;
                }
            }
        }
    }

    for (u16 u_idx = 0U; u_idx < world.unit_count; u_idx++) {
        Unit *u = &world.units[u_idx];
        if (u->region_idx == reg_idx) {
            u->region_idx = ally_reg;
            if (tgt_reg != 0xFFU) {
                const Region *tr = world.regions[tgt_reg].get();
                u->dest_x = tr->castle_x;
                u->dest_y = tr->castle_y;
            }
        }
    }

    for (u16 t_idx = 0xF8U; t_idx < world.tile_def_count; t_idx++) {
        TileDef *td = &world.tile_defs[t_idx];
        if (td->region_idx == reg_idx) {
            td->region_idx = 0xFFU;
        }
    }
}

/* Checks cure by cleric/temple or progression of blast spore disease. */
void offscreen_tick_unit_disease(GameEngine &engine, i16 unit_idx)
{
    WorldState &world = engine.world_mut();
    Unit *u = &world.units[static_cast<u16>(unit_idx)];

    if ((u->status_flags & to_raw(UnitStatus::Diseased)) == 0U) {
        return;
    }

    const i16 xm = offscreen_tile_to_map_x(u->x);
    const i16 uy = u->y;

    if (u->in_combat == 0U) {
        u8 cured = 0U;

        for (u16 i = 0U; i < world.unit_count; i++) {
            const Unit *u2 = &world.units[i];
            if ((kUnitDefs[u2->unit_type].flags1 & UDEF1_CLERIC) != 0U && u2->level >= 6U) {
                cured = 1U;
                break;
            }
        }
        if (cured == 0U) {
            for (i16 dx = 0; dx < 4; dx++) {
                const u8 bid = engine.kingdom().tile_bldg(static_cast<i16>(xm + dx - 2), uy);
                if ((kBldgDefs[bid].flags & to_raw(BldgFlag::CureDisease)) != 0U) {
                    cured = 1U;
                    break;
                }
            }
        }
        if (cured != 0U) {
            u->status_flags &= static_cast<u16>(~to_raw(UnitStatus::Diseased));
            engine.events().on_message(
                MsgTarget::ModalBanner,
                engine.fmt_temp("Intelligence reports %s unit cured of disease. (%d, %d)",
                                kUnitDefs[u->unit_type].name,
                                static_cast<int>(xm),
                                static_cast<int>(uy)),
                false);
            return;
        }
    }

    if (engine.rand_range(40) == 0U) {
        u16 i;
        for (i = 0U; i < world.unit_count; i++) {
            const Unit *u2 = &world.units[i];
            if ((kUnitDefs[u2->unit_type].flags2 & UDEF2_DISEASE) != 0U) {
                break;
            }
        }
        if (i < world.unit_count) {
            const Unit *spore = &world.units[i];
            engine.events().on_message(
                MsgTarget::ModalBanner,
                engine.fmt_temp("Intelligence reports %s unit succombs to blast spore disease. (%d, %d)",
                                kUnitDefs[u->unit_type].name,
                                static_cast<int>(xm),
                                static_cast<int>(uy)),
                false);
            unit_promote(engine, unit_idx, spore->unit_type, static_cast<char>(spore->region_idx));
        }
    }
}

/* Returns 1 if the camera is currently on (x, y) and an active defender is visible. */
u8 offscreen_has_defenders_in_view(GameEngine &engine, i16 x, i16 y, u8 side)
{
    const WorldState &world = engine.world();
    const BattleScene &battle = engine.battle();

    if (!engine.view().is_2d_map_view() &&
        world.map_seed_x == y &&
        offscreen_tile_to_map_x(x) == offscreen_tile_to_map_x(world.map_seed_y)) {
        for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
            if ((battle.entities[i].status_flags & to_raw(EntStatus::Incapacitated)) == 0U &&
                battle.entities[i].side == side) {
                return 1U;
            }
        }
    }
    return 0U;
}

} // namespace stronghold
