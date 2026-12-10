/*
 * OVR_24: Off-screen battle resolver, stronghold capture, rusting & disease
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define MAP_W        148
#define UNIT_STRIDE  55U

#define UNIT_PTR(i)  ((u8 *)g_units + (u32)(u16)(i) * UNIT_STRIDE)
#define REG_PTR(i)   ((u8 *)g_temp_allocs[(i)])

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static void write_u16_le(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)(v >> 8);
}

static void write_i16_le(u8 *p, i16 v)
{
    write_u16_le(p, (u16)v);
}

/* Snaps tile X coordinate to its 4-tile sector center. */
i16 ovr24_tile_to_map_x(i16 x)
{
    return (i16)((x + 2) & ~3);
}

/* Recomputes the in-combat flag (unit +0x18) for every unit pair sharing a tile. */
void ovr24_reset_world_sim(void)
{
    u16 i, j;

    for (i = 0; i < g_unit_count; i++) {
        UNIT_PTR(i)[0x18] = 0;
    }

    for (i = 0; i < g_unit_count; i++) {
        u8 *u = UNIT_PTR(i);
        if (u[0x18] == 0) {
            u8 side = g_unit_defs[u[0x0D]].stats[0];
            i16 xm = ovr24_tile_to_map_x(read_i16_le(u + 0x00));
            i16 uy = read_i16_le(u + 0x02);

            for (j = 0; j < g_unit_count; j++) {
                u8 *u2 = UNIT_PTR(j);
                if (read_i16_le(u2 + 0x02) == uy &&
                    g_unit_defs[u2[0x0D]].stats[0] != side &&
                    ovr24_tile_to_map_x(read_i16_le(u2 + 0x00)) == xm) {
                    u[0x18] = 1;
                    u2[0x18] = 1;
                    break;
                }
            }
        }
    }
}

/* Computes an off-screen combat rating for world unit `unit_idx`. */
i8 ovr24_unit_combat_rating(i16 unit_idx)
{
    u8 *u = UNIT_PTR(unit_idx);
    i8 rating;

    rating = (i8)((i8)u[0x0F] +
                  ovr12_get_unit_weapon_bonus(u) +
                  (i8)g_unit_defs[u[0x0D]].extra[22] +
                  (i8)g_unit_defs[u[0x0D]].extra[24] +
                  9 -
                  ovr33_calc_ac(u));
    if (rating < 0) {
        rating = 0;
    }
    return rating;
}

/* Resolves one off-screen combat round on the tile occupied by first_idx. */
void ovr24_resolve_tile_battle(u16 first_idx)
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
    u8 *u;

    u = UNIT_PTR(first_idx);
    ty = read_i16_le(u + 0x02);
    txm = ovr24_tile_to_map_x(read_i16_le(u + 0x00));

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

        u = UNIT_PTR(cur);
        uid = u[0x0D];
        u[0x19] = 1;
        side = g_unit_defs[uid].stats[0];
        rating = (u8)ovr24_unit_combat_rating((i16)cur);
        power[side] += (i32)((u32)rating * (u32)rating * (u32)u[0x0E]);

        w0 = read_u16_le(g_unit_defs[uid].extra + 16);
        w1 = read_u16_le(g_unit_defs[uid].extra + 18);
        if ((w0 & 8U) == 0 && (w1 & 0x0020U) == 0) {
            i8 b = ovr12_get_unit_weapon_bonus(u);
            if (best_wpn[side] < b) {
                best_wpn[side] = b;
            }
        }
        if ((w0 & 8U) == 0) {
            i8 b = ovr12_get_unit_weapon_bonus(u);
            if (best_mag[side] < b) {
                best_mag[side] = b;
            }
        }
        if (best_mag[side] < 2 && (w0 & 2U) != 0) {
            best_mag[side] = 2;
        }
        if (best_wpn[side] < 2 && (w0 & 2U) != 0 && u[0x0F] >= 5) {
            best_wpn[side] = 2;
        }

        last_idx = cur;
        do {
            cur++;
        } while (cur < g_unit_count &&
                 (read_i16_le(UNIT_PTR(cur) + 0x02) != ty ||
                  ovr24_tile_to_map_x(read_i16_le(UNIT_PTR(cur) + 0x00)) != txm));
    } while (cur < g_unit_count);

    max_pwr = 200;
    if (power[0] > max_pwr) {
        max_pwr = power[0];
    }
    if (power[1] > max_pwr) {
        max_pwr = power[1];
    }

    power[0] = (power[0] * 200) / max_pwr + 20;
    power[1] = (power[1] * 200) / max_pwr + 20;

    roll0 = ovr17_rand_range((i16)power[0]);
    roll1 = ovr17_rand_range((i16)power[1]);
    dmg0  = ovr17_rand_range((i16)power[0]);
    dmg1  = ovr17_rand_range((i16)power[1]);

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
        u = UNIT_PTR(i);
        if (read_i16_le(u + 0x02) == ty &&
            ovr24_tile_to_map_x(read_i16_le(u + 0x00)) == txm) {
            u8 uid = u[0x0D];
            if (g_unit_defs[uid].stats[0] == losing_side) {
                if (u[0x0F] < best_victim_lvl ||
                    (u[0x0F] == best_victim_lvl && ovr17_rand_range(2) == 0)) {
                    u16 w1 = read_u16_le(g_unit_defs[uid].extra + 18);
                    u16 w2 = read_u16_le(g_unit_defs[uid].extra + 20);
                    u8 win_side = (u8)(losing_side ^ 1U);
                    if (((w2 & 0x0040U) == 0 || best_mag[win_side] >= 2) &&
                        ((w1 & 0x0008U) == 0 || best_mag[win_side] >= 1) &&
                        ((w1 & 0x0010U) == 0 || best_wpn[win_side] >= 0)) {
                        best_victim_lvl = u[0x0F];
                        victim_idx = i;
                    }
                }
            } else {
                if (u[0x0F] > best_killer_lvl ||
                    (u[0x0F] == best_killer_lvl && ovr17_rand_range(2) == 0)) {
                    best_killer_lvl = u[0x0F];
                    killer_idx = i;
                }
            }
        }
    }

    if (killer_idx == 0xFFFFU) {
        return;
    }

    if (victim_idx == 0xFFFFU) {
        u8 *ku = UNIT_PTR(killer_idx);
        u8 kuid = ku[0x0D];
        ovr14_on_unit_exit_view(ku, ku[0x0C]);
        ovr14_update_unit_order((i16)killer_idx, 0, 0, NULL);
        if (g_unit_defs[kuid].stats[0] == 0) {
            ovr02_show_msg_modal(
                ovr17_fmt_temp("Intelligence reports %s unit fleeing from battle. (%d, %d)",
                               g_unit_defs[kuid].name,
                               (int)txm,
                               (int)ty),
                g_screen_fb);
        }
    } else {
        u8 *vu = UNIT_PTR(victim_idx);
        u8 *ku = UNIT_PTR(killer_idx);
        u8 kuid = ku[0x0D];
        u16 kw1;

        if ((u16)vu[0x0E] <= losses) {
            losses = (u16)vu[0x0E];
        }
        vu[0x0E] = (u8)(vu[0x0E] - (u8)losses);
        ovr41_award_kill_xp(vu, (u8)losses, ku);
        ovr25_on_unit_casualty(vu[0x1A]);

        if (vu[0x0E] == 0) {
            return;
        }

        ovr24_try_rust_weapon((i16)victim_idx);

        kw1 = read_u16_le(g_unit_defs[kuid].extra + 18);
        if ((kw1 & 4U) != 0 && (read_u16_le(vu + 0x14) & 1U) == 0) {
            if (!ovr27_unit_saving_throw(vu, 0)) {
                write_u16_le(vu + 0x14, (u16)(read_u16_le(vu + 0x14) | 1U));
                ovr02_show_msg_modal(
                    ovr17_fmt_temp("Intelligence reports %s unit infected with disease. (%d, %d)",
                                   g_unit_defs[vu[0x0D]].name,
                                   (int)txm,
                                   (int)ty),
                    g_screen_fb);
            }
        }

        if ((kw1 & 0x0C00U) != 0) {
            if (!ovr27_unit_saving_throw(vu, 3)) {
                u8 drain = ((kw1 & 0x0800U) != 0) ? 2 : 1;
                if (ovr27_drain_unit_levels(vu, drain)) {
                    if (g_debug_flag != 0) {
                        printf("kill 3\r");
                    }
                    if (vu[0x0E] != 0) {
                        vu[0x0E]--;
                    }
                }
                ovr02_show_msg_modal(
                    ovr17_fmt_temp("Intelligence reports %s unit drained of energy. (%d, %d)",
                                   g_unit_defs[vu[0x0D]].name,
                                   (int)txm,
                                   (int)ty),
                    g_screen_fb);
            }
        }
    }
}

/* Steps all off-screen battles, unit disease, and cleans up 0-member units. */
void ovr24_tick_battles(u8 *dirty_out)
{
    u16 i;
    i16 j;

    if (g_suppress_msgs != 0) {
        return;
    }

    for (i = 0; i < g_unit_count; i++) {
        UNIT_PTR(i)[0x19] = 0;
    }

    for (i = 0; i < g_unit_count; i++) {
        u8 *u = UNIT_PTR(i);
        if (u[0x18] != 0 && u[0x19] == 0) {
            if (!(g_map_overlay_mode == 0 &&
                  read_i16_le(u + 0x02) == g_map_seed_x &&
                  ovr24_tile_to_map_x(read_i16_le(u + 0x00)) == ovr24_tile_to_map_x(g_map_seed_y))) {
                ovr24_resolve_tile_battle(i);
            }
        }
        ovr24_tick_unit_disease((i16)i);
    }

    g_sub_err = 0x20;
    for (j = (i16)((i16)g_unit_count - 1); j >= 0; j--) {
        u8 *u = UNIT_PTR(j);
        if (u[0x0E] == 0) {
            if (g_map_overlay_mode == 0 &&
                ovr23_tile_in_view(read_i16_le(u + 0x00), read_i16_le(u + 0x02))) {
                i16 k;
                for (k = (i16)((i16)g_entity_count - 1); k >= 0; k--) {
                    if (g_entities[k].unit_idx == j) {
                        break;
                    }
                }
                if (k < 0) {
                    if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                        ovr11_play_music(8, 0);
                    } else {
                        ovr11_play_music(11, 0);
                    }
                    ovr15_remove_unit((u16)j);
                }
            } else {
                ovr02_show_msg_modal(
                    ovr17_fmt_temp("Intelligence reports %s unit destroyed. (%d, %d)",
                                   g_unit_defs[u[0x0D]].name,
                                   (int)ovr24_tile_to_map_x(read_i16_le(u + 0x00)),
                                   (int)read_i16_le(u + 0x02)),
                    g_screen_fb);
                ovr15_remove_unit((u16)j);
            }
            *dirty_out = 1;
        }
    }
}

/* Returns 1 if region reg_idx's stronghold structure can be destroyed. */
u8 ovr24_stronghold_vulnerable(u8 reg_idx)
{
    u8 *reg = REG_PTR(reg_idx);
    i16 rx = read_i16_le(reg + 0x39);
    i16 ry = read_i16_le(reg + 0x3B);
    u16 obj;
    u8 *td;

    if (reg_idx == ovr21_find_player_region()) {
        obj = g_map_objs[(i32)(rx - 2) * 60 + ry];
    } else {
        obj = g_map_objs[(i32)(rx - 1) * 60 + ry];
    }

    td = g_tile_defs + (u32)obj * 9U;
    if (td[2] == reg_idx) {
        if ((read_u16_le(g_bldg_defs[td[0]].props + 5) & 4U) == 0) {
            return 1;
        }
        if (reg[0x3F] == 0 && td[1] == 0) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* Checks stronghold captures/destructions, triggers wave 2, victory, and game over. */
void ovr24_tick_events(void)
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

    g_world_state_91e2 = 0;
    if (g_suppress_msgs != 0) {
        return;
    }

    for (r = 0; r < g_temp_alloc_count; r++) {
        u8 *reg = REG_PTR(r);
        if (reg[0x3D] == 0) {
            continue;
        }

        {
            u8 uid = reg[0x3E];
            u8 side = reg[0x3F];
            u16 enemy_mask = (u16)(0x1000U << (1U - (side != 0 ? 1U : 0U)));
            u8 friendly_mask = 0;
            i16 rx = read_i16_le(reg + 0x39);
            i16 rxm = ovr24_tile_to_map_x(rx);
            i16 ry = read_i16_le(reg + 0x3B);
            u16 flags = 0;
            i16 dx;

            for (dx = -2; dx < 2; dx++) {
                flags |= g_map_flags[(i32)ry * MAP_W + (rxm + dx)];
            }

            if ((((flags & (u16)friendly_mask) == 0 && (flags & enemy_mask) != 0 &&
                  ovr24_stronghold_vulnerable((u8)r) &&
                  !ovr24_has_defenders_in_view(rxm, ry, side)) ||
                 (g_debug_flag_164 != 0 && side != 0) ||
                 (g_debug_flag_165 != 0 && side == 0))) {
                ovr11_stop_all();
                g_debug_flag_164 = 0;
                g_debug_flag_165 = 0;
                player_reg = ovr21_find_player_region();

                if (side == 0) {
                    ovr11_play_music(0x44, 0);
                } else {
                    ovr11_play_music(0x2C, 0);
                    g_state_6a86++;
                    enemy_fallen = 1;
                }

                if ((read_u16_le(g_unit_defs[uid].extra + 20) & 0x0800U) != 0) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf, "Mindark's keep destroyed. (%d, %d)",
                                           (int)rxm, (int)ry),
                        g_screen_fb);
                } else {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf, "%s stronghold destroyed. (%d, %d)",
                                           ovr15_format_lord_name(lord_buf, g_unit_defs[uid].name),
                                           (int)rxm, (int)ry),
                        g_screen_fb);
                }

                if (player_reg == (u8)r) {
                    ovr23_queue_build(0, (i16)(rx - 2), ry, &tmp_flag, 0xFF);
                } else {
                    ovr23_queue_build(0, (i16)(rx - 1), ry, &tmp_flag, 0xFF);
                }

                g_dig_loop_track = -1;
                reg[0x3D] = 0;
                any_fallen = 1;
                ovr21_reset_kingdom_ui();
                ovr02_wait_sound(0x5A);

                memset(sides_alive, 0, sizeof(sides_alive));
                if (side == 0) {
                    ovr40_show_promotion(1, g_unit_defs[reg[0x3E]].name, NULL, 4);
                } else if (!ovr37_on_enemy_defeated((u8)r)) {
                    for (i = 0; i < (i16)g_temp_alloc_count; i++) {
                        if (REG_PTR(i)[0x3D] != 0) {
                            sides_alive[REG_PTR(i)[0x3F]] = 1;
                        }
                    }
                    if (sides_alive[1] == 0 && g_world_flag_9210 >= 2 && g_state_6a88 == 0 &&
                        player_reg != 0xFFU) {
                        u8 *preg = REG_PTR(player_reg);
                        if (preg[0x33] == 2 || (preg[0x33] == 1 && preg[0x86] >= 9)) {
                            won_game = 1;
                        }
                    }
                    if (won_game != 0) {
                        ovr40_show_promotion(2, g_unit_defs[reg[0x3E]].name, NULL, 5);
                    } else {
                        ovr40_show_promotion(3, g_unit_defs[reg[0x3E]].name, NULL, 6);
                    }
                }
                ovr24_on_stronghold_fallen((u8)r);
            }
        }
    }

    if (any_fallen != 0) {
        player_reg = ovr21_find_player_region();
        memset(sides_alive, 0, sizeof(sides_alive));
        for (r = 0; r < g_temp_alloc_count; r++) {
            if (REG_PTR(r)[0x3D] != 0) {
                sides_alive[REG_PTR(r)[0x3F]] = 1;
            }
        }

        if (player_reg == 0xFFU || REG_PTR(player_reg)[0x3D] == 0) {
            ovr11_play_music(0x44, 0);
            g_midi_loop_track = 0x44;
            ovr02_show_msg_modal("Your main stronghold has been destroyed. Game over.", g_screen_fb);
            g_hud_dirty = 1;
            ovr38_enter_victory();
            ovr08_hide_cursor(&g_screen_rect);
            ovr33_draw_card_bg();
            ovr38_leave_victory();
            ovr08_reset_cursor_drawn();
            ovr08_show_cursor(&g_screen_rect);
            ovr11_stop_all();
            g_midi_loop_track = -1;
        } else if (sides_alive[1] == 0 && g_world_flag_9210 == 1) {
            ovr30_spawn_enemy_wave(1);
        } else if (enemy_fallen != 0 && sides_alive[1] == 0 && g_world_flag_9210 >= 2) {
            ovr11_stop_all();
            g_midi_loop_track = 0x54;
            ovr11_play_music(0x54, 0);
            ovr02_show_msg_modal("You have defeated all enemies.", g_screen_fb);
            ovr02_wait_sound(0x5A);
            if (won_game == 0) {
                ovr02_wait_ticks((u32)g_msg_flag_2f4 << 4);
            } else {
                ovr38_enter_victory();
                ovr08_hide_cursor(&g_screen_rect);
                ovr33_draw_card_bg();
                ovr02_show_msg_modal(
                    "You may continue playing, but your score will not be recorded.", g_screen_fb);
                ovr38_leave_victory();
                ovr08_reset_cursor_drawn();
                ovr28_redraw_world();
                ovr41_redraw_all();
                ovr08_show_cursor(&g_screen_rect);
            }
            g_midi_loop_track = -1;
            ovr11_stop_all();
        }
    }
}

/* 1-in-8 chance in off-screen combat to degrade weapon bonus by 1. */
void ovr24_try_rust_weapon(i16 unit_idx)
{
    if ((((uint64_t)(u32)rand() * 8ULL) / ((uint64_t)(u32)RAND_MAX + 1ULL)) == 0ULL) {
        u8 *u = UNIT_PTR(unit_idx);
        if ((read_u16_le(g_unit_defs[u[0x0D]].extra + 16) & 0x2000U) != 0) {
            i8 b = ovr12_get_unit_weapon_bonus(u);
            if (b >= 0) {
                u8 base = (u8)(u[0x36] - (u[0x36] % 6U));
                u[0x36] = (u8)(base + (u8)ovr22_wrap_mod6((i8)(b - 1)));
            }
        }
    }
}

/* Reassigns surviving units of a fallen stronghold and unclaims its buildings. */
void ovr24_on_stronghold_fallen(u8 reg_idx)
{
    u8 *reg = REG_PTR(reg_idx);
    u16 best_ally_d = 0xFFFFU;
    u16 best_tgt_d = 0xFFFFU;
    u8 ally_reg = 0xFF;
    u8 tgt_reg = 0xFF;
    u8 i;
    u16 u_idx, t_idx;

    if (reg[0x3F] == 0) {
        for (i = 0; i < g_temp_alloc_count; i++) {
            u8 *o = REG_PTR(i);
            if (o[0x3D] != 0 && o[0x3F] == reg[0x3F]) {
                u16 d = (u16)(abs((int)read_i16_le(o + 0x39) - (int)read_i16_le(reg + 0x39)) +
                              abs((int)read_i16_le(o + 0x3B) - (int)read_i16_le(reg + 0x3B)));
                if (d < best_ally_d) {
                    best_ally_d = d;
                    ally_reg = i;
                }
            }
        }
    } else {
        for (i = 0; i < g_temp_alloc_count; i++) {
            u8 *o = REG_PTR(i);
            if (o[0x3D] != 0 && o[0x3F] == 0) {
                u16 d = (u16)(abs((int)read_i16_le(o + 0x39) - (int)read_i16_le(reg + 0x39)) +
                              abs((int)read_i16_le(o + 0x3B) - (int)read_i16_le(reg + 0x3B)) * 2);
                if (d < best_tgt_d) {
                    best_tgt_d = d;
                    tgt_reg = i;
                }
            }
        }
    }

    for (u_idx = 0; u_idx < g_unit_count; u_idx++) {
        u8 *u = UNIT_PTR(u_idx);
        if (u[0x1A] == reg_idx) {
            u[0x1A] = ally_reg;
            if (tgt_reg != 0xFFU) {
                u8 *tr = REG_PTR(tgt_reg);
                write_i16_le(u + 0x08, read_i16_le(tr + 0x39));
                write_i16_le(u + 0x0A, read_i16_le(tr + 0x3B));
            }
        }
    }

    for (t_idx = 0xF8U; t_idx < g_tile_def_count; t_idx++) {
        u8 *td = g_tile_defs + (u32)t_idx * 9U;
        if (td[2] == reg_idx) {
            td[2] = 0xFF;
        }
    }
}

/* Checks cure by cleric/temple or progression of blast spore disease. */
void ovr24_tick_unit_disease(i16 unit_idx)
{
    u8 *u = UNIT_PTR(unit_idx);

    if ((read_u16_le(u + 0x14) & 1U) == 0) {
        return;
    }

    {
        i16 xm = ovr24_tile_to_map_x(read_i16_le(u + 0x00));
        i16 uy = read_i16_le(u + 0x02);

        if (u[0x18] == 0) {
            u8 cured = 0;
            u16 i;

            for (i = 0; i < g_unit_count; i++) {
                u8 *u2 = UNIT_PTR(i);
                if ((read_u16_le(g_unit_defs[u2[0x0D]].extra + 16) & 1U) != 0 &&
                    u2[0x0F] >= 6) {
                    cured = 1;
                    break;
                }
            }
            if (!cured) {
                i16 dx;
                for (dx = 0; dx < 4; dx++) {
                    u8 bid = ovr45_get_tile_bldg((i16)(xm + dx - 2), uy);
                    if ((read_u16_le(g_bldg_defs[bid].props + 5) & 0x0100U) != 0) {
                        cured = 1;
                        break;
                    }
                }
            }
            if (cured) {
                write_u16_le(u + 0x14, (u16)(read_u16_le(u + 0x14) & (u16)~1U));
                ovr02_show_msg_modal(
                    ovr17_fmt_temp("Intelligence reports %s unit cured of disease. (%d, %d)",
                                   g_unit_defs[u[0x0D]].name,
                                   (int)xm,
                                   (int)uy),
                    g_screen_fb);
                return;
            }
        }

        if (ovr17_rand_range(40) == 0) {
            u16 i;
            for (i = 0; i < g_unit_count; i++) {
                u8 *u2 = UNIT_PTR(i);
                if ((read_u16_le(g_unit_defs[u2[0x0D]].extra + 18) & 4U) != 0) {
                    break;
                }
            }
            if (i < g_unit_count) {
                u8 *spore = UNIT_PTR(i);
                ovr02_show_msg_modal(
                    ovr17_fmt_temp(
                        "Intelligence reports %s unit succombs to blast spore disease. (%d, %d)",
                        g_unit_defs[u[0x0D]].name,
                        (int)xm,
                        (int)uy),
                    g_screen_fb);
                ovr15_promote_unit(unit_idx, spore[0x0D], (char)spore[0x1A]);
            }
        }
    }
}

/* Returns 1 if the camera is currently on (x, y) and an active defender is visible. */
u8 ovr24_has_defenders_in_view(i16 x, i16 y, u8 side)
{
    i16 i;

    if (g_map_overlay_mode == 0 &&
        g_map_seed_x == y &&
        ovr24_tile_to_map_x(x) == ovr24_tile_to_map_x(g_map_seed_y)) {
        for (i = 0; i < (i16)g_entity_count; i++) {
            if ((g_entities[i].status_flags & 0x0AE4U) == 0 &&
                g_entities[i].side == side) {
                return 1;
            }
        }
    }
    return 0;
}
