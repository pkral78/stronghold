/*
 * OVR_24: Off-screen battle resolver, stronghold capture, rusting & disease
 * Original segment: 570d:0000..1f7e (8,063 bytes, 11 functions)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define MAP_W        148
#define UNIT_STRIDE   55

#define UNIT_PTR(i)  ((byte far *)g_units + (word)(i) * UNIT_STRIDE)
#define REG_PTR(i)   ((byte far *)g_temp_allocs[(i)])
#define ENT_PTR(i)   ((byte far *)&g_entities[(i)])

/* -------------------------------------------------------------------------
 * ovr24_tile_to_map_x @ 570d:0000 (thunk 07)
 * Snaps tile X coordinate to its 4-tile sector center.
 * ------------------------------------------------------------------------- */
int far ovr24_tile_to_map_x(int x)
{
    return (x + 2) & ~3;
}

/* -------------------------------------------------------------------------
 * ovr24_reset_world_sim @ 570d:000e (thunk 00)
 * Recomputes the in-combat flag (unit +0x18) for every unit pair sharing a tile.
 * ------------------------------------------------------------------------- */
void far ovr24_reset_world_sim(void)
{
    word i, j;

    for (i = 0; i < g_unit_count; i++) {
        UNIT_PTR(i)[0x18] = 0;
    }

    for (i = 0; i < g_unit_count; i++) {
        byte far *u = UNIT_PTR(i);
        if (u[0x18] == 0) {
            byte side = g_unit_defs[u[0x0D]].stats[0];
            int xm = ovr24_tile_to_map_x(*(int far *)(u + 0x00));
            int uy = *(int far *)(u + 0x02);

            for (j = 0; j < g_unit_count; j++) {
                byte far *u2 = UNIT_PTR(j);
                if (*(int far *)(u2 + 0x02) == uy &&
                    g_unit_defs[u2[0x0D]].stats[0] != side &&
                    ovr24_tile_to_map_x(*(int far *)(u2 + 0x00)) == xm) {
                    u[0x18] = 1;
                    u2[0x18] = 1;
                    break;
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr24_unit_combat_rating @ 570d:0196 (thunk 08)
 * Computes an off-screen combat rating for world unit `unit_idx`.
 * ------------------------------------------------------------------------- */
signed char far ovr24_unit_combat_rating(int unit_idx)
{
    byte far *u = UNIT_PTR(unit_idx);
    signed char rating;

    rating = (signed char)((signed char)u[0x0F] +
                           ovr12_get_unit_weapon_bonus(u) +
                           (signed char)g_unit_defs[u[0x0D]].extra[22] +
                           (signed char)g_unit_defs[u[0x0D]].extra[24] +
                           9 -
                           ovr33_calc_ac(u));
    if (rating < 0) {
        rating = 0;
    }
    return rating;
}

/* -------------------------------------------------------------------------
 * ovr24_resolve_tile_battle @ 570d:026e (thunk 09)
 * Resolves one off-screen combat round on the tile occupied by first_idx.
 * ------------------------------------------------------------------------- */
void far ovr24_resolve_tile_battle(word first_idx)
{
    long power[2];
    signed char best_wpn[2];
    signed char best_mag[2];
    int ty, txm;
    word cur, last_idx, i;
    long max_pwr;
    word roll0, roll1, dmg0, dmg1, losses;
    byte losing_side;
    byte best_victim_lvl, best_killer_lvl;
    word victim_idx, killer_idx;
    byte far *u;

    u = UNIT_PTR(first_idx);
    ty = *(int far *)(u + 0x02);
    txm = ovr24_tile_to_map_x(*(int far *)(u + 0x00));

    memset(power, 0, sizeof(power));
    memset(best_mag, -127, sizeof(best_mag));
    memset(best_wpn, -127, sizeof(best_wpn));

    cur = first_idx;
    do {
        byte uid, side;
        byte rating;
        word w0, w1;

        u = UNIT_PTR(cur);
        uid = u[0x0D];
        u[0x19] = 1;
        side = g_unit_defs[uid].stats[0];
        rating = (byte)ovr24_unit_combat_rating((int)cur);
        power[side] += (long)((word)rating * (word)rating * (word)u[0x0E]);

        w0 = *(word far *)(g_unit_defs[uid].extra + 16); /* +0x3C */
        w1 = *(word far *)(g_unit_defs[uid].extra + 18); /* +0x3E */
        if ((w0 & 8U) == 0 && (w1 & 0x0020U) == 0) {
            signed char b = ovr12_get_unit_weapon_bonus(u);
            if (best_wpn[side] < b) {
                best_wpn[side] = b;
            }
        }
        if ((w0 & 8U) == 0) {
            signed char b = ovr12_get_unit_weapon_bonus(u);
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
                 (*(int far *)(UNIT_PTR(cur) + 0x02) != ty ||
                  ovr24_tile_to_map_x(*(int far *)(UNIT_PTR(cur) + 0x00)) != txm));
    } while (cur < g_unit_count);

    max_pwr = 200L;
    if (power[0] > max_pwr) {
        max_pwr = power[0];
    }
    if (power[1] > max_pwr) {
        max_pwr = power[1];
    }

    power[0] = (power[0] * 200L) / max_pwr + 20L;
    power[1] = (power[1] * 200L) / max_pwr + 20L;

    roll0 = ovr17_rand_range((int)power[0]);
    roll1 = ovr17_rand_range((int)power[1]);
    dmg0  = ovr17_rand_range((int)power[0]);
    dmg1  = ovr17_rand_range((int)power[1]);

    if (roll0 > roll1) {
        losses = dmg0 / (dmg1 + 1) + 1;
        losing_side = 1;
    } else if (dmg1 > dmg0) {
        losses = dmg1 / (dmg0 + 1) + 1;
        losing_side = 0;
    } else {
        return;
    }
    if (losses > 2) {
        losses = 2;
    }

    best_victim_lvl = 0xFF;
    best_killer_lvl = 0;
    victim_idx = 0xFFFFU;
    killer_idx = 0xFFFFU;

    for (i = first_idx; (int)i <= (int)last_idx; i++) {
        u = UNIT_PTR(i);
        if (*(int far *)(u + 0x02) == ty &&
            ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == txm) {
            byte uid = u[0x0D];
            if (g_unit_defs[uid].stats[0] == losing_side) {
                if (u[0x0F] < best_victim_lvl ||
                    (u[0x0F] == best_victim_lvl && ovr17_rand_range(2) == 0)) {
                    word w1 = *(word far *)(g_unit_defs[uid].extra + 18); /* +0x3E */
                    word w2 = *(word far *)(g_unit_defs[uid].extra + 20); /* +0x40 */
                    byte win_side = (byte)(losing_side ^ 1);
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
        byte far *ku = UNIT_PTR(killer_idx);
        byte kuid = ku[0x0D];
        ovr14_on_unit_exit_view(ku, ku[0x0C]);
        ovr14_update_unit_order((int)killer_idx, 0, 0, NULL);
        if (g_unit_defs[kuid].stats[0] == 0) {
            byte far *iu = UNIT_PTR(i);
            ovr02_show_msg_modal(
                ovr17_fmt_temp("Intelligence reports %s unit fleeing from battle. (%d, %d)",
                               g_unit_defs[kuid].name,
                               ovr24_tile_to_map_x(*(int far *)(iu + 0x00)),
                               *(int far *)(iu + 0x02)),
                VGA_SEG);
        }
    } else {
        byte far *vu = UNIT_PTR(victim_idx);
        byte far *ku = UNIT_PTR(killer_idx);
        byte far *iu = UNIT_PTR(i);
        byte kuid = ku[0x0D];
        word kw1;

        if ((word)vu[0x0E] <= losses) {
            losses = (word)vu[0x0E];
        }
        vu[0x0E] = (byte)(vu[0x0E] - (byte)losses);
        ovr41_award_kill_xp(vu, (byte)losses, ku);
        ovr25_on_unit_casualty(vu[0x1A]);

        if (vu[0x0E] == 0) {
            return;
        }

        ovr24_try_rust_weapon((int)victim_idx);

        kw1 = *(word far *)(g_unit_defs[kuid].extra + 18); /* +0x3E */
        if ((kw1 & 4U) != 0 && (*(word far *)(vu + 0x14) & 1U) == 0) {
            if (!ovr27_unit_saving_throw(vu, 0)) {
                *(word far *)(vu + 0x14) |= 1U;
                ovr02_show_msg_modal(
                    ovr17_fmt_temp("Intelligence reports %s unit infected with disease. (%d, %d)",
                                   g_unit_defs[vu[0x0D]].name,
                                   ovr24_tile_to_map_x(*(int far *)(iu + 0x00)),
                                   *(int far *)(iu + 0x02)),
                    VGA_SEG);
            }
        }

        if ((kw1 & 0x0C00U) != 0) {
            if (!ovr27_unit_saving_throw(vu, 3)) {
                byte drain = ((kw1 & 0x0800U) != 0) ? 2 : 1;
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
                                   ovr24_tile_to_map_x(*(int far *)(iu + 0x00)),
                                   *(int far *)(iu + 0x02)),
                    VGA_SEG);
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr24_tick_battles @ 570d:0d5a (thunk 01)
 * Steps all off-screen battles, unit disease, and cleans up 0-member units.
 * ------------------------------------------------------------------------- */
void far ovr24_tick_battles(byte far *dirty_out)
{
    word i;
    int j;

    if (g_suppress_msgs != 0) {
        return;
    }

    for (i = 0; i < g_unit_count; i++) {
        UNIT_PTR(i)[0x19] = 0;
    }

    for (i = 0; i < g_unit_count; i++) {
        byte far *u = UNIT_PTR(i);
        if (u[0x18] != 0 && u[0x19] == 0) {
            if (!(g_map_overlay_mode == 0 &&
                  *(int far *)(u + 0x02) == g_map_seed_x &&
                  ovr24_tile_to_map_x(*(int far *)(u + 0x00)) == ovr24_tile_to_map_x(g_map_seed_y))) {
                ovr24_resolve_tile_battle(i);
            }
        }
        ovr24_tick_unit_disease((int)i);
    }

    g_sub_err = 0x20;
    for (j = (int)g_unit_count - 1; j >= 0; j--) {
        byte far *u = UNIT_PTR(j);
        if (u[0x0E] == 0) {
            if (g_map_overlay_mode == 0 &&
                ovr23_tile_in_view(*(int far *)(u + 0x00), *(int far *)(u + 0x02))) {
                int k;
                for (k = (int)g_entity_count - 1; k >= 0; k--) {
                    if (*(int far *)(ENT_PTR(k) + 0x1B) == j) {
                        break;
                    }
                }
                if (k < 0) {
                    if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                        ovr11_play_music(8, 0);
                    } else {
                        ovr11_play_music(11, 0);
                    }
                    ovr15_remove_unit((word)j);
                }
            } else {
                ovr02_show_msg_modal(
                    ovr17_fmt_temp("Intelligence reports %s unit destroyed. (%d, %d)",
                                   g_unit_defs[u[0x0D]].name,
                                   ovr24_tile_to_map_x(*(int far *)(u + 0x00)),
                                   *(int far *)(u + 0x02)),
                    VGA_SEG);
                ovr15_remove_unit((word)j);
            }
            *dirty_out = 1;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr24_stronghold_vulnerable @ 570d:1007 (thunk 10)
 * Returns 1 if region reg_idx's stronghold structure can be destroyed.
 * ------------------------------------------------------------------------- */
byte far ovr24_stronghold_vulnerable(byte reg_idx)
{
    byte far *reg = REG_PTR(reg_idx);
    int rx = *(int far *)(reg + 0x39);
    int ry = *(int far *)(reg + 0x3B);
    word obj;
    byte far *td;

    if (reg_idx == ovr21_find_player_region()) {
        obj = g_map_objs[(rx - 2) * 60 + ry];
    } else {
        obj = g_map_objs[(rx - 1) * 60 + ry];
    }

    td = g_tile_defs + obj * 9;
    if (td[2] == reg_idx) {
        if ((*(word far *)(g_bldg_defs[td[0]].props + 5) & 4U) == 0) {
            return 1;
        }
        if (reg[0x3F] == 0 && td[1] == 0) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr24_tick_events @ 570d:112e (thunk 02)
 * Checks stronghold captures/destructions, triggers wave 2, victory, and game over.
 * ------------------------------------------------------------------------- */
void far ovr24_tick_events(void)
{
    byte player_reg;
    byte won_game = 0;
    byte any_fallen = 0;
    byte enemy_fallen = 0;
    byte sides_alive[2];
    byte tmp_flag;
    word r;
    int i;
    char lord_buf[80];
    char msg_buf[120];

    g_world_state_91e2 = 0;
    if (g_suppress_msgs != 0) {
        return;
    }

    for (r = 0; r < g_temp_alloc_count; r++) {
        byte far *reg = REG_PTR(r);
        if (reg[0x3D] == 0) {
            continue;
        }

        {
            byte uid = reg[0x3E];
            byte side = reg[0x3F];
            word enemy_mask = (word)(0x1000U << (1 - (side != 0)));
            byte friendly_mask = (byte)(0 << side);
            int rxm = ovr24_tile_to_map_x(*(int far *)(reg + 0x39));
            int ry = *(int far *)(reg + 0x3B);
            word flags = 0;
            int dx;

            for (dx = -2; dx < 2; dx++) {
                flags |= g_map_flags[ry * MAP_W + (rxm + dx)];
            }

            if ((((flags & (word)friendly_mask) == 0 && (flags & enemy_mask) != 0 &&
                  ovr24_stronghold_vulnerable((byte)r) &&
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

                if ((*(word far *)(g_unit_defs[uid].extra + 20) & 0x0800U) != 0) {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf, "Mindark's keep destroyed. (%d, %d)",
                                           ovr24_tile_to_map_x(*(int far *)(reg + 0x39)), ry),
                        VGA_SEG);
                } else {
                    ovr02_show_msg_modal(
                        ovr17_vsprintf_ret(msg_buf, "%s stronghold destroyed. (%d, %d)",
                                           ovr15_format_lord_name(lord_buf, g_unit_defs[uid].name),
                                           ovr24_tile_to_map_x(*(int far *)(reg + 0x39)), ry),
                        VGA_SEG);
                }

                if (player_reg == (byte)r) {
                    ovr23_queue_build(0, *(int far *)(reg + 0x39) - 2, ry, &tmp_flag, 0xFF);
                } else {
                    ovr23_queue_build(0, *(int far *)(reg + 0x39) - 1, ry, &tmp_flag, 0xFF);
                }

                g_dig_loop_track = -1;
                reg[0x3D] = 0;
                any_fallen = 1;
                ovr21_reset_kingdom_ui();
                ovr02_wait_sound(0x5A);

                memset(sides_alive, 0, sizeof(sides_alive));
                if (side == 0) {
                    ovr40_show_promotion(1, g_unit_defs[reg[0x3E]].name, NULL, 4);
                } else if (!ovr37_on_enemy_defeated((byte)r)) {
                    for (i = 0; i < (int)g_temp_alloc_count; i++) {
                        if (REG_PTR(i)[0x3D] != 0) {
                            sides_alive[REG_PTR(i)[0x3F]] = 1;
                        }
                    }
                    if (sides_alive[1] == 0 && g_world_flag_9210 >= 2 && g_state_6a88 == 0) {
                        byte far *preg = REG_PTR(player_reg);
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
                ovr24_on_stronghold_fallen((byte)r);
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

        if (player_reg == 0xFF || REG_PTR(player_reg)[0x3D] == 0) {
            ovr11_play_music(0x44, 0);
            g_midi_loop_track = 0x44;
            ovr02_show_msg_modal("Your main stronghold has been destroyed. Game over.", VGA_SEG);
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
            ovr02_show_msg_modal("You have defeated all enemies.", VGA_SEG);
            ovr02_wait_sound(0x5A);
            if (won_game == 0) {
                ovr02_wait_ticks((dword)g_msg_flag_2f4 << 4);
            } else {
                ovr38_enter_victory();
                ovr08_hide_cursor(&g_screen_rect);
                ovr33_draw_card_bg();
                ovr02_show_msg_modal(
                    "You may continue playing, but your score will not be recorded.", VGA_SEG);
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

/* -------------------------------------------------------------------------
 * ovr24_try_rust_weapon @ 570d:181d (thunk 05)
 * 1-in-8 chance in off-screen combat to degrade weapon bonus by 1.
 * ------------------------------------------------------------------------- */
void far ovr24_try_rust_weapon(int unit_idx)
{
    if (((long)rand() << 3) / 32768L == 0) {
        byte far *u = UNIT_PTR(unit_idx);
        if ((*(word far *)(g_unit_defs[u[0x0D]].extra + 16) & 0x2000U) != 0) {
            signed char b = ovr12_get_unit_weapon_bonus(u);
            if (b >= 0) {
                byte base = (byte)(u[0x36] - (u[0x36] % 6));
                u[0x36] = (byte)(base + (byte)ovr22_wrap_mod6((signed char)(b - 1)));
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr24_on_stronghold_fallen @ 570d:190b (thunk 06)
 * Reassigns surviving units of a fallen stronghold and unclaims its buildings.
 * ------------------------------------------------------------------------- */
void far ovr24_on_stronghold_fallen(byte reg_idx)
{
    byte far *reg = REG_PTR(reg_idx);
    word best_ally_d = 0xFFFFU;
    word best_tgt_d = 0xFFFFU;
    byte ally_reg = 0xFF;
    byte tgt_reg = 0xFF;
    byte i;
    word u_idx, t_idx;

    if (reg[0x3F] == 0) {
        for (i = 0; i < g_temp_alloc_count; i++) {
            byte far *o = REG_PTR(i);
            if (o[0x3D] != 0 && o[0x3F] == reg[0x3F]) {
                word d = (word)(abs(*(int far *)(o + 0x39) - *(int far *)(reg + 0x39)) +
                                abs(*(int far *)(o + 0x3B) - *(int far *)(reg + 0x3B)));
                if (d < best_ally_d) {
                    best_ally_d = d;
                    ally_reg = i;
                }
            }
        }
    } else {
        for (i = 0; i < g_temp_alloc_count; i++) {
            byte far *o = REG_PTR(i);
            if (o[0x3D] != 0 && o[0x3F] == 0) {
                word d = (word)(abs(*(int far *)(o + 0x39) - *(int far *)(reg + 0x39)) +
                                abs(*(int far *)(o + 0x3B) - *(int far *)(reg + 0x3B)) * 2);
                if (d < best_tgt_d) {
                    best_tgt_d = d;
                    tgt_reg = i;
                }
            }
        }
    }

    for (u_idx = 0; u_idx < g_unit_count; u_idx++) {
        byte far *u = UNIT_PTR(u_idx);
        if (u[0x1A] == reg_idx) {
            u[0x1A] = ally_reg;
            if (tgt_reg != 0xFF) {
                byte far *tr = REG_PTR(tgt_reg);
                *(int far *)(u + 0x08) = *(int far *)(tr + 0x39);
                *(int far *)(u + 0x0A) = *(int far *)(tr + 0x3B);
            }
        }
    }

    for (t_idx = 0xF8; t_idx < g_tile_def_count; t_idx++) {
        byte far *td = g_tile_defs + t_idx * 9;
        if (td[2] == reg_idx) {
            td[2] = 0xFF;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr24_tick_unit_disease @ 570d:1bff (thunk 04)
 * Checks cure by cleric/temple or progression of blast spore disease.
 * ------------------------------------------------------------------------- */
void far ovr24_tick_unit_disease(int unit_idx)
{
    byte far *u = UNIT_PTR(unit_idx);

    if ((*(word far *)(u + 0x14) & 1U) == 0) {
        return;
    }

    {
        int xm = ovr24_tile_to_map_x(*(int far *)(u + 0x00));
        int uy = *(int far *)(u + 0x02);

        if (u[0x18] == 0) {
            byte cured = 0;
            word i;

            for (i = 0; i < g_unit_count; i++) {
                byte far *u2 = UNIT_PTR(i);
                if ((*(word far *)(g_unit_defs[u2[0x0D]].extra + 16) & 1U) != 0 &&
                    u2[0x0F] >= 6) {
                    cured = 1;
                    break;
                }
            }
            if (!cured) {
                int dx;
                for (dx = 0; dx < 4; dx++) {
                    byte bid = ovr45_get_tile_bldg(xm + dx - 2, uy);
                    if ((*(word far *)(g_bldg_defs[bid].props + 5) & 0x0100U) != 0) {
                        cured = 1;
                        break;
                    }
                }
            }
            if (cured) {
                *(word far *)(u + 0x14) &= (word)~1U;
                ovr02_show_msg_modal(
                    ovr17_fmt_temp("Intelligence reports %s unit cured of disease. (%d, %d)",
                                   g_unit_defs[u[0x0D]].name,
                                   ovr24_tile_to_map_x(*(int far *)(u + 0x00)),
                                   *(int far *)(u + 0x02)),
                    VGA_SEG);
                return;
            }
        }

        if (ovr17_rand_range(40) == 0) {
            word i;
            for (i = 0; i < g_unit_count; i++) {
                byte far *u2 = UNIT_PTR(i);
                if ((*(word far *)(g_unit_defs[u2[0x0D]].extra + 18) & 4U) != 0) {
                    break;
                }
            }
            if (i < g_unit_count) {
                byte far *spore = UNIT_PTR(i);
                ovr02_show_msg_modal(
                    ovr17_fmt_temp(
                        "Intelligence reports %s unit succombs to blast spore disease. (%d, %d)",
                        g_unit_defs[u[0x0D]].name,
                        ovr24_tile_to_map_x(*(int far *)(u + 0x00)),
                        *(int far *)(u + 0x02)),
                    VGA_SEG);
                ovr15_promote_unit(unit_idx, spore[0x0D], (char)spore[0x1A]);
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr24_has_defenders_in_view @ 570d:1eeb (thunk 03)
 * Returns 1 if the camera is currently on (x, y) and an active defender is visible.
 * ------------------------------------------------------------------------- */
byte far ovr24_has_defenders_in_view(int x, int y, byte side)
{
    int i;

    if (g_map_overlay_mode == 0 &&
        g_map_seed_x == y &&
        ovr24_tile_to_map_x(x) == ovr24_tile_to_map_x(g_map_seed_y)) {
        for (i = 0; i < (int)g_entity_count; i++) {
            byte far *e = ENT_PTR(i);
            if ((*(word far *)(e + 0x2B) & 0x0AE4U) == 0 && e[0x2F] == side) {
                return 1;
            }
        }
    }
    return 0;
}
