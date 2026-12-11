/*
 * battle_offscreen.c: Off-screen battle resolver, stronghold capture, rusting & disease.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

#define MAP_W        148

/* Snaps tile X coordinate to its 4-tile sector center. */
i16 offscreen_tile_to_map_x(i16 x)
{
    return (i16)((x + 2) & ~3);
}

/* Recomputes the in_combat flag for every unit pair sharing a tile. */
void offscreen_reset_world_sim(void)
{
    u16 i, j;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        engine_ctx().world.units[i].in_combat = 0;
    }

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        Unit *u = &engine_ctx().world.units[i];
        if (u->in_combat == 0) {
            u8 side = kUnitDefs[u->unit_type].side;
            i16 xm = offscreen_tile_to_map_x(u->x);
            i16 uy = u->y;

            for (j = 0; j < engine_ctx().world.unit_count; j++) {
                Unit *u2 = &engine_ctx().world.units[j];
                if (u2->y == uy &&
                    kUnitDefs[u2->unit_type].side != side &&
                    offscreen_tile_to_map_x(u2->x) == xm) {
                    u->in_combat = 1;
                    u2->in_combat = 1;
                    break;
                }
            }
        }
    }
}

/* Computes an off-screen combat rating for world unit `unit_idx`. */
i8 offscreen_unit_combat_rating(i16 unit_idx)
{
    Unit *u = &engine_ctx().world.units[(u16)unit_idx];
    i8 rating;

    rating = (i8)((i8)u->level +
                  ent_get_unit_weapon_bonus(u) +
                  (i8)kUnitDefs[u->unit_type].undead_hd +
                  (i8)kUnitDefs[u->unit_type].power_bonus +
                  9 -
                  unit_card_calc_ac(u));
    if (rating < 0) {
        rating = 0;
    }
    return rating;
}

/* Resolves one off-screen combat round on the tile occupied by first_idx. */
void battle_offscreen_resolve_tile(u16 first_idx)
{
    i32 power[2];
    i8 best_wpn[2];
    i8 best_mag[2];
    i16 ty, txm;
    u16 cur, last_idx, i;
    i32 max_pwr;
    u16 roll0, roll1, dmg0, dmg1, losses;
    u8 losing_side;
    u8 best_victim_lvl, best_killer_lvl;
    u16 victim_idx, killer_idx;
    Unit *u;

    u = &engine_ctx().world.units[first_idx];
    ty = u->y;
    txm = offscreen_tile_to_map_x(u->x);

    memset(power, 0, sizeof(power));
    best_mag[0] = -127;
    best_mag[1] = -127;
    best_wpn[0] = -127;
    best_wpn[1] = -127;

    cur = first_idx;
    do {
        u8 uid, side;
        u8 rating;
        u16 w0, w1;

        u = &engine_ctx().world.units[cur];
        uid = u->unit_type;
        u->battle_done = 1;
        side = kUnitDefs[uid].side;
        rating = (u8)offscreen_unit_combat_rating((i16)cur);
        power[side] += (i32)((u32)rating * (u32)rating * (u32)u->count);

        w0 = kUnitDefs[uid].flags1;
        w1 = kUnitDefs[uid].flags2;
        if ((w0 & UDEF1_NO_MELEE_WPN) == 0 && (w1 & UDEF2_RANGED_NO_WPN_BON) == 0) {
            i8 b = ent_get_unit_weapon_bonus(u);
            if (best_wpn[side] < b) {
                best_wpn[side] = b;
            }
        }
        if ((w0 & UDEF1_NO_MELEE_WPN) == 0) {
            i8 b = ent_get_unit_weapon_bonus(u);
            if (best_mag[side] < b) {
                best_mag[side] = b;
            }
        }
        if (best_mag[side] < 2 && (w0 & UDEF1_MAGE) != 0) {
            best_mag[side] = 2;
        }
        if (best_wpn[side] < 2 && (w0 & UDEF1_MAGE) != 0 && u->level >= 5) {
            best_wpn[side] = 2;
        }

        last_idx = cur;
        do {
            cur++;
        } while (cur < engine_ctx().world.unit_count &&
                 (engine_ctx().world.units[cur].y != ty ||
                  offscreen_tile_to_map_x(engine_ctx().world.units[cur].x) != txm));
    } while (cur < engine_ctx().world.unit_count);

    max_pwr = 200;
    if (power[0] > max_pwr) {
        max_pwr = power[0];
    }
    if (power[1] > max_pwr) {
        max_pwr = power[1];
    }

    power[0] = (power[0] * 200) / max_pwr + 20;
    power[1] = (power[1] * 200) / max_pwr + 20;

    roll0 = res_rand_range((i16)power[0]);
    roll1 = res_rand_range((i16)power[1]);
    dmg0  = res_rand_range((i16)power[0]);
    dmg1  = res_rand_range((i16)power[1]);

    if (roll0 > roll1) {
        losses = (u16)(dmg0 / (dmg1 + 1U) + 1U);
        losing_side = 1;
    } else if (dmg1 > dmg0) {
        losses = (u16)(dmg1 / (dmg0 + 1U) + 1U);
        losing_side = 0;
    } else {
        return;
    }
    if (losses > 2U) {
        losses = 2;
    }

    best_victim_lvl = 0xFF;
    best_killer_lvl = 0;
    victim_idx = 0xFFFFU;
    killer_idx = 0xFFFFU;

    for (i = first_idx; i <= last_idx; i++) {
        u = &engine_ctx().world.units[i];
        if (u->y == ty &&
            offscreen_tile_to_map_x(u->x) == txm) {
            u8 uid = u->unit_type;
            if (kUnitDefs[uid].side == losing_side) {
                if (u->level < best_victim_lvl ||
                    (u->level == best_victim_lvl && res_rand_range(2) == 0)) {
                    u16 w1 = kUnitDefs[uid].flags2;
                    u16 w2 = kUnitDefs[uid].flags3;
                    u8 win_side = (u8)(losing_side ^ 1U);
                    if (((w2 & UDEF3_REQ_PLUS2_WPN) == 0 || best_mag[win_side] >= 2) &&
                        ((w1 & UDEF2_REQ_MAGIC_WPN) == 0 || best_mag[win_side] >= 1) &&
                        ((w1 & UDEF2_MISSILE_IMMUNE) == 0 || best_wpn[win_side] >= 0)) {
                        best_victim_lvl = u->level;
                        victim_idx = i;
                    }
                }
            } else {
                if (u->level > best_killer_lvl ||
                    (u->level == best_killer_lvl && res_rand_range(2) == 0)) {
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
        Unit *ku = &engine_ctx().world.units[killer_idx];
        u8 kuid = ku->unit_type;
        sim_on_unit_exit_view(ku, ku->move_dir);
        sim_update_unit_order((i16)killer_idx, 0, 0, NULL);
        if (kUnitDefs[kuid].side == 0) {
            msg_show_modal(
                res_fmt_temp("Intelligence reports %s unit fleeing from battle. (%d, %d)",
                               kUnitDefs[kuid].name,
                               (int)txm,
                               (int)ty),
                g_screen_fb);
        }
    } else {
        Unit *vu = &engine_ctx().world.units[victim_idx];
        Unit *ku = &engine_ctx().world.units[killer_idx];
        u8 kuid = ku->unit_type;
        u16 kw1;

        if ((u16)vu->count <= losses) {
            losses = (u16)vu->count;
        }
        vu->count = (u8)(vu->count - (u8)losses);
        combat_award_kill_xp(vu, (u8)losses, ku);
        ai_on_unit_casualty(vu->region_idx);

        if (vu->count == 0) {
            return;
        }

        offscreen_try_rust_weapon((i16)victim_idx);

        kw1 = kUnitDefs[kuid].flags2;
        if ((kw1 & UDEF2_DISEASE) != 0 && (vu->status_flags & UNIT_STATUS_DISEASED) == 0) {
            if (!spell_unit_saving_throw(vu, 0)) {
                vu->status_flags |= UNIT_STATUS_DISEASED;
                msg_show_modal(
                    res_fmt_temp("Intelligence reports %s unit infected with disease. (%d, %d)",
                                   kUnitDefs[vu->unit_type].name,
                                   (int)txm,
                                   (int)ty),
                    g_screen_fb);
            }
        }

        if ((kw1 & (UDEF2_DRAIN_1_LVL | UDEF2_DRAIN_2_LVL)) != 0) {
            if (!spell_unit_saving_throw(vu, 3)) {
                u8 drain = ((kw1 & UDEF2_DRAIN_2_LVL) != 0) ? 2 : 1;
                if (spell_drain_unit_levels(vu, drain)) {
                    if (g_debug_flag != 0) {
                        printf("kill 3\r");
                    }
                    if (vu->count != 0) {
                        vu->count--;
                    }
                }
                msg_show_modal(
                    res_fmt_temp("Intelligence reports %s unit drained of energy. (%d, %d)",
                                   kUnitDefs[vu->unit_type].name,
                                   (int)txm,
                                   (int)ty),
                    g_screen_fb);
            }
        }
    }
}

/* Steps all off-screen battles, unit disease, and cleans up 0-member units. */
void battle_offscreen_tick(u8 *dirty_out)
{
    u16 i;
    i16 j;

    if (g_suppress_msgs != 0) {
        return;
    }

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        engine_ctx().world.units[i].battle_done = 0;
    }

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        Unit *u = &engine_ctx().world.units[i];
        if (u->in_combat != 0 && u->battle_done == 0) {
            if (!(g_map_overlay_mode == 0 &&
                  u->y == engine_ctx().world.map_seed_x &&
                  offscreen_tile_to_map_x(u->x) == offscreen_tile_to_map_x(engine_ctx().world.map_seed_y))) {
                battle_offscreen_resolve_tile(i);
            }
        }
        offscreen_tick_unit_disease((i16)i);
    }

    g_sub_err = 0x20;
    for (j = (i16)((i16)engine_ctx().world.unit_count - 1); j >= 0; j--) {
        Unit *u = &engine_ctx().world.units[(u16)j];
        if (u->count == 0) {
            if (g_map_overlay_mode == 0 &&
                build_tile_in_view(u->x, u->y)) {
                i16 k;
                for (k = (i16)((i16)engine_ctx().battle.entity_count - 1); k >= 0; k--) {
                    if (engine_ctx().battle.entities[k].unit_idx == j) {
                        break;
                    }
                }
                if (k < 0) {
                    if (kUnitDefs[u->unit_type].side == 0) {
                        audio_play_music(8, 0);
                    } else {
                        audio_play_music(11, 0);
                    }
                    unit_remove((u16)j);
                }
            } else {
                msg_show_modal(
                    res_fmt_temp("Intelligence reports %s unit destroyed. (%d, %d)",
                                   kUnitDefs[u->unit_type].name,
                                   (int)offscreen_tile_to_map_x(u->x),
                                   (int)u->y),
                    g_screen_fb);
                unit_remove((u16)j);
            }
            *dirty_out = 1;
        }
    }
}

/* Returns 1 if region reg_idx's stronghold structure can be destroyed. */
u8 offscreen_stronghold_vulnerable(u8 reg_idx)
{
    Region *reg = engine_ctx().world.regions[reg_idx].get();
    i16 rx = reg->castle_x;
    i16 ry = reg->castle_y;
    u16 obj;
    TileDef *td;

    if (reg_idx == kingdom_find_player_region()) {
        obj = engine_ctx().world.map_objs[(i32)(rx - 2) * 60 + ry];
    } else {
        obj = engine_ctx().world.map_objs[(i32)(rx - 1) * 60 + ry];
    }

    td = &engine_ctx().world.tile_defs[obj];
    if (td->region_idx == reg_idx) {
        if ((kBldgDefs[td->bldg_id].flags & BLDG_FLAG_STRONGHOLD) == 0) {
            return 1;
        }
        if (reg->side == 0 && td->condition == 0) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* Checks stronghold captures/destructions, triggers wave 2, victory, and game over. */
void battle_offscreen_tick_events(void)
{
    u8 player_reg;
    u8 won_game = 0;
    u8 any_fallen = 0;
    u8 enemy_fallen = 0;
    u8 sides_alive[2];
    u8 tmp_flag = 0;
    u16 r;
    i16 i;
    char lord_buf[80];
    char msg_buf[120];

    engine_ctx().world.events_dirty = 0;
    if (g_suppress_msgs != 0) {
        return;
    }

    for (r = 0; r < engine_ctx().world.region_count; r++) {
        Region *reg = engine_ctx().world.regions[r].get();
        if (reg->is_active == 0) {
            continue;
        }

        {
            u8 uid = reg->unit_type;
            u8 side = reg->side;
            u16 enemy_mask = (u16)(0x1000U << (1U - (side != 0 ? 1U : 0U)));
            u8 friendly_mask = 0;
            i16 rx = reg->castle_x;
            i16 rxm = offscreen_tile_to_map_x(rx);
            i16 ry = reg->castle_y;
            u16 flags = 0;
            i16 dx;

            for (dx = -2; dx < 2; dx++) {
                flags |= engine_ctx().world.map_flags[(i32)ry * MAP_W + (rxm + dx)];
            }

            if ((((flags & (u16)friendly_mask) == 0 && (flags & enemy_mask) != 0 &&
                  offscreen_stronghold_vulnerable((u8)r) &&
                  !offscreen_has_defenders_in_view(rxm, ry, side)) ||
                 (g_debug_kill_enemy != 0 && side != 0) ||
                 (g_debug_kill_player != 0 && side == 0))) {
                audio_stop_all();
                g_debug_kill_enemy = 0;
                g_debug_kill_player = 0;
                player_reg = kingdom_find_player_region();

                if (side == 0) {
                    audio_play_music(0x44, 0);
                } else {
                    audio_play_music(0x2C, 0);
                    engine_ctx().world.enemies_defeated++;
                    enemy_fallen = 1;
                }

                if ((kUnitDefs[uid].flags3 & UDEF3_BOSS_MINDARK) != 0) {
                    msg_show_modal(
                        res_sprintf(msg_buf, "Mindark's keep destroyed. (%d, %d)",
                                           (int)rxm, (int)ry),
                        g_screen_fb);
                } else {
                    msg_show_modal(
                        res_sprintf(msg_buf, "%s stronghold destroyed. (%d, %d)",
                                           unit_format_lord_name(lord_buf, kUnitDefs[uid].name),
                                           (int)rxm, (int)ry),
                        g_screen_fb);
                }

                if (player_reg == (u8)r) {
                    build_queue(0, (i16)(rx - 2), ry, &tmp_flag, 0xFF);
                } else {
                    build_queue(0, (i16)(rx - 1), ry, &tmp_flag, 0xFF);
                }

                engine_ctx().audio.set_dig_loop_track(-1);
                reg->is_active = 0;
                any_fallen = 1;
                kingdom_reset_ui();
                wait_sound(0x5A);

                memset(sides_alive, 0, sizeof(sides_alive));
                if (side == 0) {
                    cutscene_show_promotion(1, kUnitDefs[reg->unit_type].name, NULL, 4);
                } else if (!victory_on_enemy_defeated((u8)r)) {
                    for (i = 0; i < (i16)engine_ctx().world.region_count; i++) {
                        if (engine_ctx().world.regions[i]->is_active != 0) {
                            sides_alive[engine_ctx().world.regions[i]->side] = 1;
                        }
                    }
                    if (sides_alive[1] == 0 && engine_ctx().world.enemy_wave >= 2 && engine_ctx().world.victory_recorded == 0 &&
                        player_reg != 0xFFU) {
                        Region *preg = engine_ctx().world.regions[player_reg].get();
                        if (preg->alignment == 2 || (preg->alignment == 1 && preg->castle_rank >= 9)) {
                            won_game = 1;
                        }
                    }
                    if (won_game != 0) {
                        cutscene_show_promotion(2, kUnitDefs[reg->unit_type].name, NULL, 5);
                    } else {
                        cutscene_show_promotion(3, kUnitDefs[reg->unit_type].name, NULL, 6);
                    }
                }
                offscreen_on_stronghold_fallen((u8)r);
            }
        }
    }

    if (any_fallen != 0) {
        player_reg = kingdom_find_player_region();
        memset(sides_alive, 0, sizeof(sides_alive));
        for (r = 0; r < engine_ctx().world.region_count; r++) {
            if (engine_ctx().world.regions[r]->is_active != 0) {
                sides_alive[engine_ctx().world.regions[r]->side] = 1;
            }
        }

        if (player_reg == 0xFFU || engine_ctx().world.regions[player_reg]->is_active == 0) {
            audio_play_music(0x44, 0);
            engine_ctx().audio.set_midi_loop_track(0x44);
            msg_show_modal("Your main stronghold has been destroyed. Game over.", g_screen_fb);
            g_hud_dirty = 1;
            highscores_record();
            cursor_hide(&g_screen_rect);
            unit_card_draw_bg();
            highscores_show();
            cursor_reset_drawn();
            cursor_show(&g_screen_rect);
            audio_stop_all();
            engine_ctx().audio.set_midi_loop_track(-1);
        } else if (sides_alive[1] == 0 && engine_ctx().world.enemy_wave == 1) {
            enemy_spawn_wave(1);
        } else if (enemy_fallen != 0 && sides_alive[1] == 0 && engine_ctx().world.enemy_wave >= 2) {
            audio_stop_all();
            engine_ctx().audio.set_midi_loop_track(0x54);
            audio_play_music(0x54, 0);
            msg_show_modal("You have defeated all enemies.", g_screen_fb);
            wait_sound(0x5A);
            if (won_game == 0) {
                wait_ticks((u32)g_victory_msg_delay << 4);
            } else {
                highscores_record();
                cursor_hide(&g_screen_rect);
                unit_card_draw_bg();
                msg_show_modal(
                    "You may continue playing, but your score will not be recorded.", g_screen_fb);
                highscores_show();
                cursor_reset_drawn();
                menu_redraw_world();
                view_redraw_all();
                cursor_show(&g_screen_rect);
            }
            engine_ctx().audio.set_midi_loop_track(-1);
            audio_stop_all();
        }
    }
}

/* 1-in-8 chance in off-screen combat to degrade weapon bonus by 1. */
void offscreen_try_rust_weapon(i16 unit_idx)
{
    if ((((uint64_t)(u32)rand() * 8ULL) / ((uint64_t)(u32)RAND_MAX + 1ULL)) == 0ULL) {
        Unit *u = &engine_ctx().world.units[(u16)unit_idx];
        if ((kUnitDefs[u->unit_type].flags1 & UDEF1_METAL_WEAPONS) != 0) {
            i8 b = ent_get_unit_weapon_bonus(u);
            if (b >= 0) {
                u8 base = (u8)(u->equip_packed - (u->equip_packed % 6U));
                u->equip_packed = (u8)(base + (u8)econ_wrap_mod6((i8)(b - 1)));
            }
        }
    }
}

/* Reassigns surviving units of a fallen stronghold and unclaims its buildings. */
void offscreen_on_stronghold_fallen(u8 reg_idx)
{
    Region *reg = engine_ctx().world.regions[reg_idx].get();
    u16 best_ally_d = 0xFFFFU;
    u16 best_tgt_d = 0xFFFFU;
    u8 ally_reg = 0xFF;
    u8 tgt_reg = 0xFF;
    u8 i;
    u16 u_idx, t_idx;

    if (reg->side == 0) {
        for (i = 0; i < engine_ctx().world.region_count; i++) {
            Region *o = engine_ctx().world.regions[i].get();
            if (o->is_active != 0 && o->side == reg->side) {
                u16 d = (u16)(abs((int)o->castle_x - (int)reg->castle_x) +
                              abs((int)o->castle_y - (int)reg->castle_y));
                if (d < best_ally_d) {
                    best_ally_d = d;
                    ally_reg = i;
                }
            }
        }
    } else {
        for (i = 0; i < engine_ctx().world.region_count; i++) {
            Region *o = engine_ctx().world.regions[i].get();
            if (o->is_active != 0 && o->side == 0) {
                u16 d = (u16)(abs((int)o->castle_x - (int)reg->castle_x) +
                              abs((int)o->castle_y - (int)reg->castle_y) * 2);
                if (d < best_tgt_d) {
                    best_tgt_d = d;
                    tgt_reg = i;
                }
            }
        }
    }

    for (u_idx = 0; u_idx < engine_ctx().world.unit_count; u_idx++) {
        Unit *u = &engine_ctx().world.units[u_idx];
        if (u->region_idx == reg_idx) {
            u->region_idx = ally_reg;
            if (tgt_reg != 0xFFU) {
                Region *tr = engine_ctx().world.regions[tgt_reg].get();
                u->dest_x = tr->castle_x;
                u->dest_y = tr->castle_y;
            }
        }
    }

    for (t_idx = 0xF8U; t_idx < engine_ctx().world.tile_def_count; t_idx++) {
        TileDef *td = &engine_ctx().world.tile_defs[t_idx];
        if (td->region_idx == reg_idx) {
            td->region_idx = 0xFF;
        }
    }
}

/* Checks cure by cleric/temple or progression of blast spore disease. */
void offscreen_tick_unit_disease(i16 unit_idx)
{
    Unit *u = &engine_ctx().world.units[(u16)unit_idx];

    if ((u->status_flags & UNIT_STATUS_DISEASED) == 0) {
        return;
    }

    {
        i16 xm = offscreen_tile_to_map_x(u->x);
        i16 uy = u->y;

        if (u->in_combat == 0) {
            u8 cured = 0;
            u16 i;

            for (i = 0; i < engine_ctx().world.unit_count; i++) {
                Unit *u2 = &engine_ctx().world.units[i];
                if ((kUnitDefs[u2->unit_type].flags1 & UDEF1_CLERIC) != 0 &&
                    u2->level >= 6) {
                    cured = 1;
                    break;
                }
            }
            if (!cured) {
                i16 dx;
                for (dx = 0; dx < 4; dx++) {
                    u8 bid = build_menu_get_tile_bldg((i16)(xm + dx - 2), uy);
                    if ((kBldgDefs[bid].flags & BLDG_FLAG_CURE_DISEASE) != 0) {
                        cured = 1;
                        break;
                    }
                }
            }
            if (cured) {
                u->status_flags &= (u16)~UNIT_STATUS_DISEASED;
                msg_show_modal(
                    res_fmt_temp("Intelligence reports %s unit cured of disease. (%d, %d)",
                                   kUnitDefs[u->unit_type].name,
                                   (int)xm,
                                   (int)uy),
                    g_screen_fb);
                return;
            }
        }

        if (res_rand_range(40) == 0) {
            u16 i;
            for (i = 0; i < engine_ctx().world.unit_count; i++) {
                Unit *u2 = &engine_ctx().world.units[i];
                if ((kUnitDefs[u2->unit_type].flags2 & UDEF2_DISEASE) != 0) {
                    break;
                }
            }
            if (i < engine_ctx().world.unit_count) {
                Unit *spore = &engine_ctx().world.units[i];
                msg_show_modal(
                    res_fmt_temp(
                        "Intelligence reports %s unit succombs to blast spore disease. (%d, %d)",
                        kUnitDefs[u->unit_type].name,
                        (int)xm,
                        (int)uy),
                    g_screen_fb);
                unit_promote(unit_idx, spore->unit_type, (char)spore->region_idx);
            }
        }
    }
}

/* Returns 1 if the camera is currently on (x, y) and an active defender is visible. */
u8 offscreen_has_defenders_in_view(i16 x, i16 y, u8 side)
{
    i16 i;

    if (g_map_overlay_mode == 0 &&
        engine_ctx().world.map_seed_x == y &&
        offscreen_tile_to_map_x(x) == offscreen_tile_to_map_x(engine_ctx().world.map_seed_y)) {
        for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
            if ((engine_ctx().battle.entities[i].status_flags & ENT_STATUS_INCAPACITATED) == 0 &&
                engine_ctx().battle.entities[i].side == side) {
                return 1;
            }
        }
    }
    return 0;
}

} // namespace stronghold
