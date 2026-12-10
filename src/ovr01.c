/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * OVR_01 - Main Input Polling, Party/Stance Panel, Sparkle & Build-Queue Tick
 */

#include <stdio.h>
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

static i16 read_i16_le(const u8 *p)
{
    return (i16)((u16)p[0] | ((u16)p[1] << 8));
}

/*
 * Draw a party slot's mini priority bar under its right-panel stance triangle.
 */
void ovr01_draw_party_btn(i16 party, u8 *fb)
{
    u16 px;
    i16 y;

    if (party < 5 && g_party_exists[party] != -1) {
        px = (u16)(((u16)ovr14_get_priority_px((u8)party) * 23U) / 81U);
        y = (i16)(party * 13 + 0x91);
        if (px != 0) {
            ovr00_fill_rect(0x124, y, (i16)(px + 0x123U), y, g_pal_hdr[6], fb);
        }
        if (px < 22) {
            ovr00_fill_rect((i16)(px + 0x124U), y, 0x139, y, g_pal_hdr[7], fb);
        }
    }
}

/*
 * Clamp and apply the active party's priority slider, redrawing both bars.
 */
void ovr01_set_priority(i16 level, u8 *fb)
{
    u16 max_lvl;
    u16 px;

    if (g_active_party < 5) {
        if (fb == g_screen_fb) {
            ovr01_clear_sparkle();
        }
        max_lvl = ovr14_get_max_priority(g_active_party);
        if (ovr23_tile_region_owner(g_map_seed_y, g_map_seed_x) < 0) {
            max_lvl = 0;
        }
        if (level < 0) {
            level = 0;
        } else if ((u16)level > max_lvl) {
            level = (i16)max_lvl;
        }
        g_party_priority[g_active_party] = (u8)level;

        px = (u16)ovr14_get_priority_px(g_active_party);
        if (px != 0) {
            ovr00_fill_rect(0xEA, 0x6D, (i16)(px + 0xE9U), 0x6F, g_pal_hdr[6], fb);
        }
        if (px < 80) {
            ovr00_fill_rect((i16)(px + 0xEAU), 0x6D, 0x139, 0x6F, g_pal_hdr[7], fb);
        }
        ovr01_draw_party_btn((i16)g_active_party, fb);
        if (fb == g_screen_fb) {
            plat_video_present();
        }
    }
}

/*
 * Map a party's stance X coordinate to its mini-triangle screen X position.
 */
i16 ovr01_mini_tri_x(i16 party)
{
    i16 sy = (i16)(((i16)g_party_stance_y[party] * 18) / 57);
    i16 sx = (i16)(((i16)g_party_stance_x[party] * 18) / 57);

    if (sx >= 9 && sx - 8 > sy) {
        sx--;
    } else if (sx < 8 && sy < 8 - sx) {
        sx++;
    }
    return (i16)(sx + 0x124);
}

/*
 * Map a party's stance Y coordinate to its mini-triangle screen Y position.
 */
i16 ovr01_mini_tri_y(i16 party)
{
    return (i16)(g_party_bar_y[party] + ((i16)g_party_stance_y[party] * 18) / 57);
}

/*
 * Compute sparkle indicator position for a selected viewport slot.
 */
void ovr01_calc_sparkle_pos(void)
{
    g_sel_ent_x = (i16)((i16)g_sel_slot * 0x34 + 0x26);
    g_sel_ent_y = (i16)((i16)g_terrain_y[g_sel_ent_x - 12] - 15);
}

/*
 * Convert screen X (0..319) to stereo pan value (127..0).
 */
u16 ovr01_x_to_pan(i16 x)
{
    return (u16)(((u16)(319 - x) * 128U) / 320U);
}

/*
 * Position and draw the active-control sparkle highlight and play its chime.
 */
void ovr01_redraw_view(void)
{
    if (g_suppress_msgs) {
        return;
    }

    g_sparkle_suppress = 0;
    g_sparkle_tick = 0;
    g_sparkle_frame = 1;

    if (g_temp_buf_434 != NULL) {
        ovr17_free(g_temp_buf_434);
        g_temp_buf_434 = NULL;
    }

    if (g_party_mode == 1) {
        if (g_active_party == 5) {
            switch (g_compass_dir) {
                case 0: g_sel_ent_x = 0x108; g_sel_ent_y = 0x46; break;
                case 2: g_sel_ent_x = 0x10C; g_sel_ent_y = 0x49; break;
                case 4: g_sel_ent_x = 0x108; g_sel_ent_y = 0x4D; break;
                case 6: g_sel_ent_x = 0x103; g_sel_ent_y = 0x49; break;
            }
        } else if (g_active_party <= 4) {
            g_sel_ent_x = (i16)((i16)g_party_stance_x[g_active_party] + 0xED);
            g_sel_ent_y = (i16)((i16)g_party_stance_y[g_active_party] + 0x3B - 5);
        }
    } else if (g_party_mode == 2) {
        if (g_active_party == 5) {
            g_sel_ent_x = 0x128;
            g_sel_ent_y = 0x73;
        } else {
            g_sel_ent_x = (i16)((i16)ovr14_get_priority_px(g_active_party) + 0xE4);
            g_sel_ent_y = 0x68;
        }
    } else {
        if (g_active_party == 5) {
            g_sel_ent_x = 0x128;
            g_sel_ent_y = 0x73;
        } else if (g_active_party <= 4) {
            g_sel_ent_x = (i16)(ovr01_mini_tri_x((i16)g_active_party) - 6);
            g_sel_ent_y = (i16)(ovr01_mini_tri_y((i16)g_active_party) - 5);
        }
    }

    if (!g_sparkle_suppress) {
        g_temp_buf_434 = ovr06_capture_rle(
            g_screen_fb,
            g_sel_ent_x, g_sel_ent_y,
            (i16)(g_sel_ent_x + 13), (i16)(g_sel_ent_y + 9));
        ovr06_blit_rle(g_ui_strip_8b75[0],
                       (u16)((i32)g_sel_ent_y * 320 + g_sel_ent_x), g_screen_fb);
        plat_video_present_rect(g_sel_ent_x, g_sel_ent_y,
                                (i16)(g_sel_ent_x + 13), (i16)(g_sel_ent_y + 9));
    }

    if (!g_mouse_drag) {
        ovr11_play_sound_pan(0, 1, ovr01_x_to_pan(g_sel_ent_x));
    }
}

/*
 * Advance the 4-frame sparkle highlight animation on the active HUD control.
 */
void ovr01_tick_anim(void)
{
    RectBuf rect;

    if (g_sparkle_suppress) {
        return;
    }
    if (g_temp_buf_434 != NULL) {
        g_sparkle_tick++;
        if (g_sparkle_tick > 2) {
            g_sparkle_tick = 0;
            if (g_sparkle_frame != 0 && g_sparkle_frame < 5) {
                rect.x1 = g_sel_ent_x;
                rect.y1 = g_sel_ent_y;
                rect.x2 = (i16)(g_sel_ent_x + read_i16_le((const u8 *)g_temp_buf_434 + 5) - 1);
                rect.y2 = (i16)(g_sel_ent_y + read_i16_le((const u8 *)g_temp_buf_434 + 7) - 1);
                rect.fb = g_screen_fb;

                ovr08_hide_cursor(&rect);
                ovr06_blit_rle(g_temp_buf_434,
                               (u16)((i32)g_sel_ent_y * 320 + g_sel_ent_x), g_screen_fb);
                if (g_sparkle_frame < 4) {
                    ovr06_blit_rle(g_ui_strip_8b75[g_sparkle_frame],
                                   (u16)((i32)g_sel_ent_y * 320 + g_sel_ent_x), g_screen_fb);
                }
                ovr08_show_cursor(&rect);
                g_sparkle_frame++;
            }
        }
    }
}

/*
 * Restore the saved background beneath the sparkle highlight and free it.
 */
void ovr01_clear_sparkle(void)
{
    if (g_sparkle_frame != 0 && g_temp_buf_434 != NULL) {
        g_sparkle_frame = 0;
        ovr06_blit_rle(g_temp_buf_434,
                       (u16)((i32)g_sel_ent_y * 320 + g_sel_ent_x), g_screen_fb);
        plat_video_present_rect(g_sel_ent_x, g_sel_ent_y,
                                (i16)(g_sel_ent_x + 13), (i16)(g_sel_ent_y + 9));
        ovr17_free(g_temp_buf_434);
        g_temp_buf_434 = NULL;
    }
}

/*
 * Advance active construction / timed tile-effect entries.
 */
void ovr01_step_build_queue(void)
{
    u8 need_sprites;
    u8 need_minimap;
    i16 ty;
    i16 tx;
    u16 i;
    BuildQueueEntry *q;

    if (ovr14_elapsed_ticks(g_build_last_tick) < 2UL) {
        return;
    }

    g_build_last_tick = plat_ticks();
    need_minimap = 0;
    need_sprites = 0;

    for (i = 0; i < g_world_flag_91df; i++) {
        q = &g_build_queue[i];
        q->timer++;
        if (q->timer > 20000U) {
            q->timer = 20;
        }

        if (q->state == 0) {
            if ((u16)q->frame + 1U < (u16)q->max_frames && q->timer > 19U) {
                q->timer = 0;
                q->frame++;
            }
        } else if (q->state == 1) {
            if ((u16)q->frame + 1U < (u16)q->max_frames) {
                if (q->timer > 19U) {
                    q->timer = 0;
                    q->frame++;
                }
            } else {
                q->state = 2;
                tx = q->x;
                ty = q->y;
                if (ovr23_tile_in_view(tx, ty) && q->bldg_id != 0) {
                    ovr11_play_music(0x50, 0);
                }
                if (ovr22_reveal_tile((u8)tx, (u8)ty)) {
                    need_minimap = 1;
                }
                if (!ovr23_check_build_special(tx, ty, q->bldg_id, q->region_idx)) {
                    ovr23_finish_build(tx, ty, q->bldg_id, q->region_idx);
                }
                q->timer = 0;
            }
        } else if (q->state == 2 && q->timer > 9U) {
            if (i + 1U < g_world_flag_91df) {
                memmove(&g_build_queue[i], &g_build_queue[i + 1U],
                        (size_t)(g_world_flag_91df - i - 1U) * sizeof(BuildQueueEntry));
                i--;
            }
            g_world_flag_91df--;
            need_sprites = 1;
        }
    }

    if (need_sprites) {
        ovr23_refresh_build_sprites();
    }
    if (need_minimap) {
        ovr10_redraw_minimap();
    }
}

/*
 * Per-tick animation, entity step, simulation heartbeat, and build queue pump.
 */
void ovr01_step_anim_tick(void)
{
    g_cursor_enabled = 1;
    g_in_tick_anim = 1;

    g_sub_err = 1;
    if (g_debug_flag) {
        printf("%d \r", 1);
    }
    ovr01_tick_anim();

    g_sub_err = 2;
    if (g_debug_flag) {
        printf("%d \r", 2);
    }
    ovr12_step_entities();

    if (g_pass_time_flag ||
        ((!g_paused || (ovr15_battle_active() && !g_map_overlay_mode)) &&
         ovr14_elapsed_ticks(g_sim_last_tick) > 90UL)) {
        ovr14_sim_tick();
    }

    if (!g_hud_dirty) {
        g_sub_err = 4;
        if (g_debug_flag) {
            printf("%d \r", 4);
        }
        ovr13_tick_fx();

        g_sub_err = 6;
        if (g_debug_flag) {
            printf("%d \r", 6);
        }
        ovr01_step_build_queue();

        g_sub_err = 8;
        if (g_debug_flag) {
            printf("%d \r", 8);
        }
        if ((u8)g_world_state_91e2) {
            ovr24_tick_events();
        }
    }

    g_in_tick_anim = 0;
}

/*
 * Clear sparkle highlight and reset the message bar timeout.
 */
void ovr01_reset_idle_fx(void)
{
    ovr01_clear_sparkle();
    ovr02_reset_msg_timer();
}

/*
 * Read a keystroke and dispatch global sound toggles and Alt+ debug keys.
 */
u16 ovr01_wait_debug_key(void)
{
    char buf[80];
    u16 key;

    key = plat_getkey();

    if (key == 0x320DU) { /* Ctrl+M: toggle music */
        if (g_snd_flag_2) {
            ovr11_stop_all();
        }
        g_snd_flag_2 = (u8)!g_snd_flag_2;
    } else if (key == 0x1F13U) { /* Ctrl+S: toggle SFX */
        if (g_snd_flag_1) {
            ovr11_stop_all();
        }
        g_snd_flag_1 = (u8)!g_snd_flag_1;
    } else if (g_anim_enabled) {
        if (key == 0x1000U) { /* Alt+Q */
            ovr30_debug_spawn(g_map_seed_y, g_map_seed_x);
        } else if (key == 0x1300U && !g_promo_reentry) { /* Alt+R */
            g_promo_reentry = 1;
            ovr08_show_cursor(&g_screen_rect);
            ovr40_show_promotion(0, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",
                                 "Archduchess", 0);
            ovr08_hide_cursor(&g_screen_rect);
            g_promo_reentry = 0;
        } else if (key == 0x1500U) { /* Alt+Y */
            ovr41_debug_win();
        } else if (key == 0x1900U && !g_promo_reentry) { /* Alt+P */
            g_promo_reentry = 1;
            ovr08_show_cursor(&g_screen_rect);
            ovr37_promote_castle((u8)ovr17_rand_range(2));
            ovr08_hide_cursor(&g_screen_rect);
            g_promo_reentry = 0;
        } else if (key == 0x1F00U) { /* Alt+S */
            g_force_season_flag = 1;
        } else if (key == 0x2000U) { /* Alt+D */
            g_debug_flag = (u8)!g_debug_flag;
        } else if (key == 0x2100U) { /* Alt+F */
            ovr41_debug_add_gold(10);
        } else if (key == 0x2200U) { /* Alt+G */
            g_debug_flag_165 = 1;
        } else if (key == 0x2300U) { /* Alt+H */
            ovr02_show_msg_vga(ovr17_vsprintf_ret(buf, "The seed is %lx.", (unsigned long)g_world_seed));
        } else if (key == 0x2400U) { /* Alt+J */
            ovr47_debug_info();
        } else if (key == 0x2500U) { /* Alt+K */
            g_debug_flag_164 = 1;
        } else if (key == 0x2600U) { /* Alt+L */
            g_debug_level_up++;
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(buf,
                                   "Increase by %d levels.  Click on character for higher levels.",
                                   (int)g_debug_level_up));
        } else if (key == 0x2C00U) { /* Alt+Z */
            ovr41_debug_reveal_map();
        } else if (key == 0x2E00U) { /* Alt+C */
            ovr41_debug_spawn_all();
        } else if (key == 0x3000U) { /* Alt+B */
            ovr41_debug_add_gold(1);
        } else if (key == 0x3200U) { /* Alt+M */
            ovr20_dump_lru_lists();
        }
    }

    return key;
}

/*
 * Main interactive wait loop: pumps animations on every tick and returns
 * a BIOS keycode, -1 on mouse click/drag, or 0 if g_hud_dirty was set.
 */
i16 ovr01_poll_event(void)
{
    u32 last_tick = 0xFFFFFFFFUL;
    u16 prev_y;
    u16 prev_x;
    u8 released = 0;
    u16 key;
    i16 mx, my;
    u8 btn;

    ovr08_show_cursor(&g_screen_rect);
    prev_y = g_mouse_view_y;
    prev_x = g_mouse_view_x;
    g_mouse_drag = 0;

    for (;;) {
        u32 now = plat_ticks();
        if (now != last_tick) {
            last_tick = now;
            ovr01_step_anim_tick();
            if (g_hud_dirty) {
                ovr08_hide_cursor(&g_screen_rect);
                ovr01_reset_idle_fx();
                return 0;
            }
        }

        if (plat_kbhit()) {
            g_sub_err = 0x3B;
            if (g_debug_flag) {
                printf("%d \r", 0x3B);
            }
            ovr08_hide_cursor(&g_screen_rect);
            ovr01_reset_idle_fx();
            key = ovr01_wait_debug_key();
            while (plat_kbhit()) {
                key = ovr01_wait_debug_key();
            }
            g_sub_err = 0x35;
            if (g_debug_flag) {
                printf("%d \r", 0x35);
            }
            return (i16)key;
        }

        mx = (i16)g_mouse_view_x;
        my = (i16)g_mouse_view_y;
        btn = ovr08_poll_mouse(&mx, &my);
        g_mouse_view_x = (u16)mx;
        g_mouse_view_y = (u16)my;

        if (!btn) {
            released = 1;
        } else if (released || prev_x != g_mouse_view_x || prev_y != g_mouse_view_y) {
            if (!released) {
                g_mouse_drag = 1;
            }
            ovr08_hide_cursor(&g_screen_rect);
            g_mouse_pixel = g_screen_fb[(i32)g_mouse_view_y * 320 + (i32)g_mouse_view_x];
            ovr01_reset_idle_fx();
            g_sub_err = 0x36;
            if (g_debug_flag) {
                printf("%d \r", 0x36);
            }
            return -1;
        }
    }
}

/*
 * Redraw one right-panel party slot's mini stance triangle and priority bar.
 */
void ovr01_update_party_slot(i16 party)
{
    i16 base_y;
    i16 tx;
    i16 ty;

    if (g_party_exists[party] != -1) {
        base_y = g_party_bar_y[party];
        ovr06_blit_rle(g_res_8938, (u16)((i32)base_y * 320 + 0x124), g_vga_fb);
        tx = (i16)(ovr01_mini_tri_x(party) + 2);
        ty = ovr01_mini_tri_y(party);

        ovr00_fill_tri_fast(0x12E, base_y, tx, ty, 0x126, (i16)(base_y + 8), g_pal_hdr[0], g_vga_fb);
        ovr00_fill_tri_fast(0x12E, base_y, tx, ty, 0x136, (i16)(base_y + 8), g_pal_hdr[1], g_vga_fb);
        ovr00_fill_tri_fast(tx, ty, 0x126, (i16)(base_y + 8), 0x136, (i16)(base_y + 8), g_pal_hdr[2], g_vga_fb);

        ovr00_draw_line_raw(0x12E, base_y, tx, ty, g_pal_hdr[3], g_vga_fb);
        ovr00_draw_line_raw(tx, ty, 0x136, (i16)(base_y + 8), g_pal_hdr[4], g_vga_fb);
        ovr00_draw_line_raw(0x126, (i16)(base_y + 8), tx, ty, g_pal_hdr[5], g_vga_fb);
        ovr00_fill_rect(tx, ty, tx, ty, 0x6C, g_vga_fb);

        ovr01_draw_party_btn((i16)g_active_party, g_vga_fb);
    }
}

/*
 * Clamp and render the active party's large Recruit/Train/Build stance triangle.
 */
void ovr01_set_stance(i16 x, i16 y)
{
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > 0x38) x = 0x38;
    if (y > 0x1C) y = 0x1C;

    if (x >= 0x1D && x - 0x1C > y) {
        x = (i16)g_party_stance_x[g_active_party];
        y = (i16)g_party_stance_y[g_active_party];
    } else if (x < 0x1C && y < 0x1C - x) {
        x = (i16)g_party_stance_x[g_active_party];
        y = (i16)g_party_stance_y[g_active_party];
    }

    g_party_stance_x[g_active_party] = (i8)x;
    g_party_stance_y[g_active_party] = (i8)y;

    ovr00_fill_tri_fast(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, g_pal_hdr[0], g_vga_fb);
    ovr00_fill_tri_fast(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), 0x12B, 0x57, g_pal_hdr[1], g_vga_fb);
    ovr00_fill_tri_fast((i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, 0x12B, 0x57, g_pal_hdr[2], g_vga_fb);

    ovr00_draw_line_raw(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), g_pal_hdr[3], g_vga_fb);
    ovr00_draw_line_raw((i16)(x + 0xF3), (i16)(y + 0x3B), 0x12B, 0x57, g_pal_hdr[4], g_vga_fb);
    ovr00_draw_line_raw((i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, g_pal_hdr[5], g_vga_fb);
    ovr00_fill_rect((i16)(x + 0xF3), (i16)(y + 0x3B), (i16)(x + 0xF3), (i16)(y + 0x3B), 0x6C, g_vga_fb);

    ovr01_update_party_slot((i16)g_active_party);
    if (g_vga_fb == g_screen_fb) {
        plat_video_present();
    }
}

/*
 * Offscreen-render and blit the right-side control panel (compass or stance).
 */
void ovr01_redraw_panel(void)
{
    char name_buf[44];
    u8 *buf;

    if (g_suppress_msgs) {
        return;
    }

    buf = (u8 *)ovr17_alloc(0xFA0FUL);
    g_vga_fb = buf;

    ovr06_blit_rle(g_res_89f5[2], 0x4826U, g_vga_fb);

    if (g_active_party == 5) {
        ovr06_blit_rle(g_portrait_sprites[g_compass_dir], 0x4975U, g_vga_fb);
        g_text_x = 0xEA;
        g_text_y = 0x62;
        ovr02_draw_line("Movement", g_font, 0x13F, 0x0E);
    } else if (g_active_party <= 4 && g_party_exists[g_active_party] != -1) {
        ovr06_blit_rle(g_res_89f5[1], 0x482AU, g_vga_fb);

        g_text_x = 0xE6;
        g_text_y = 0x3E;
        ovr02_draw_line("Recruit", g_font_2, 0x13F, 0x0E);

        g_text_x = 0x11E;
        g_text_y = 0x3E;
        ovr02_draw_line("Train", g_font_2, 0x13F, 0x0E);

        g_text_x = 0x104;
        g_text_y = 0x5B;
        ovr02_draw_line("Build", g_font_2, 0x13F, 0x0E);

        g_text_x = 0xEA;
        g_text_y = 0x62;
        ovr02_draw_line(
            ovr45_fit_text(name_buf,
                           (char *)g_temp_allocs[(u8)g_party_exists[g_active_party]],
                           g_font, 0x54, 3),
            g_font, 0x13F, 0x0E);

        ovr01_set_stance((i16)g_party_stance_x[g_active_party],
                         (i16)g_party_stance_y[g_active_party]);
        ovr01_set_priority((i16)g_party_priority[g_active_party], g_vga_fb);
    }

    ovr00_vga_blit_rect(0xE6, 0x39, 0x13A, 0x71, g_vga_fb, g_screen_fb);
    plat_video_present_rect(0xE6, 0x39, 0x13A, 0x71);
    g_vga_fb = g_screen_fb;
    ovr17_free(buf);
}

/*
 * Return 1 if toggling between isometric view and strategic map is permitted.
 */
u8 ovr01_can_toggle_view(void)
{
    i16 i;

    if (g_debug_flag) {
        return 1;
    }
    if (g_world_flag_90e5 == 0) {
        return 1;
    }
    if (g_world_flag_90e5 == 1 && g_world_flag_90e4 != 0) {
        return 1;
    }
    for (i = 0; i < 3; i++) {
        if (g_map_flags[(i32)g_map_seed_x * 148 + g_map_seed_y + i - 2] & 8U) {
            return 1;
        }
    }
    return 0;
}

/*
 * Free cached HUD/card temporary buffers and reset cursor-drawn state.
 */
void ovr01_clear_card_bg(void)
{
    if (g_temp_buf_7e3 != NULL) {
        ovr17_free(g_temp_buf_7e3);
    }
    g_temp_buf_7e3 = NULL;

    if (g_temp_buf_7e7 != NULL) {
        ovr17_free(g_temp_buf_7e7);
    }
    g_temp_buf_7e7 = NULL;

    if (g_temp_buf_1d05 != NULL) {
        ovr17_free(g_temp_buf_1d05);
    }
    g_temp_buf_1d05 = NULL;

    ovr17_flush_msg();

    if (g_temp_buf_434 != NULL) {
        ovr17_free(g_temp_buf_434);
    }
    g_temp_buf_434 = NULL;

    ovr08_reset_cursor_drawn();
}

/*
 * Return 1 if palette index col is one of the 12 interactive gold emblem colors.
 */
i16 ovr01_is_gold_pixel(u8 col)
{
    switch (col) {
        case 0x09:
        case 0x0E:
        case 0x1C:
        case 0x1E:
        case 0x1F:
        case 0x20:
        case 0x37:
        case 0x38:
        case 0x39:
        case 0x44:
        case 0x45:
        case 0x55:
            return 1;
    }
    return 0;
}

/*
 * Dispatch a mouse click/drag at (g_mouse_view_x, g_mouse_view_y).
 */
void ovr01_handle_click(void)
{
    i16 x = (i16)g_mouse_view_x;
    i16 y = (i16)g_mouse_view_y;
    i16 dir;
    i16 row;
    i16 rem;

    g_sub_err = 0x36;
    if (g_debug_flag) {
        printf("%d \r", 0x36);
    }

    /* Main viewport click */
    if (x >= VIEW_X_MIN && x <= VIEW_X_MAX && y >= VIEW_Y_MIN && y <= VIEW_Y_MAX && !g_mouse_drag) {
        if (!g_map_overlay_mode) {
            if (!ovr33_click_entity((i16)(x - VIEW_X_MIN), (i16)(y - VIEW_Y_MIN))) {
                ovr45_click_viewport((i16)(x - VIEW_X_MIN), (i16)(y - VIEW_Y_MIN));
            }
        } else {
            ovr13_click_overview((i16)((x - VIEW_X_MIN) >> 1), (i16)(y - VIEW_Y_MIN), 0);
        }
        return;
    }

    /* View-toggle icon or minimap click while in map overlay */
    if (!g_mouse_drag &&
        ((x > 0xDE && x < 0xEE && y > 7 && y < 0x33) ||
         (g_map_overlay_mode && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
          ovr01_can_toggle_view()))) {
        ovr41_toggle_view();
        return;
    }

    /* Minimap click */
    if (!g_mouse_drag && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
        (!g_map_overlay_mode || !ovr01_can_toggle_view())) {
        ovr13_click_minimap((i16)((x - 0xEF) >> 1), (i16)(y - 7), 0);
        return;
    }

    /* Bottom-left main menu button */
    if (x >= 9 && x <= 0x18 && y >= 0xB5 && y <= 0xC4 && !g_mouse_drag) {
        ovr14_main_menu();
        ovr41_refresh_hud();
        return;
    }

    /* Overview / kingdom stats button */
    if (g_overview_unlocked && x >= 10 && x <= 0x16 && y >= 0x9E && y <= 0xAA && !g_mouse_drag) {
        ovr21_overview();
        return;
    }

    /* Movement compass rose (when g_active_party == 5) */
    if (g_active_party == 5 &&
        x > 0xF4 && y > 0x39 && x < 0x128 && y < 0x65 &&
        ovr01_is_gold_pixel(g_mouse_pixel)) {
        dir = 0;
        g_party_mode = 1;
        if (x - 0xF5 <= y - 0x36) {
            dir = 2;
        }
        if (0x2E - (y - 0x3A) < x - 0xF5) {
            if (dir == 0) {
                dir = 1;
            }
        } else if (dir == 2) {
            dir = 3;
        }
        ovr41_scroll_map(dir, 0);
        ovr01_redraw_view();
        return;
    }

    /* Large stance triangle (when g_active_party <= 4) */
    if (g_active_party <= 4 &&
        x >= 0xF3 && x <= 0x12B && y >= 0x3B && y <= 0x57 &&
        ((x <= 0x10F && y - 0x3B >= 0x10F - x) ||
         (x > 0x10F && y - 0x3B >= x - 0x10F))) {
        ovr01_set_stance((i16)(x - 0xF3), (i16)(y - 0x3B));
        g_party_mode = 1;
        ovr01_redraw_view();
        ovr41_update_party_ui(g_active_party);
        return;
    }

    /* Large priority slider bar */
    if (x >= 0xEA && x <= 0x13A && y >= 0x6D && y <= 0x6F && g_active_party <= 4) {
        ovr01_set_priority(ovr14_px_to_priority((i16)(x - 0xEA), g_active_party), g_screen_fb);
        ovr14_focus_party(g_active_party, (g_party_mode == 2) ? 0 : 1);
        g_party_mode = 2;
        ovr01_redraw_view();
        return;
    }

    /* Right-column mini stance triangles & mini priority bars */
    if (x > 0x123 && x < 0x139 && y > 0x85 && y < 200) {
        rem = (i16)((y - 0x86) % 13);
        if (rem < 9 &&
            ((x <= 0x12E && 0x12E - x <= rem) ||
             (x > 0x12E && x - 0x12E <= rem))) {
            row = (i16)((y - 0x86) / 13);
            if (row < 5 && g_party_exists[row] != -1) {
                if (g_active_party != (u8)row) {
                    g_active_party = (u8)row;
                    g_party_mode = 1;
                    ovr01_redraw_panel();
                    ovr41_update_party_ui(g_active_party);
                    ovr01_redraw_view();
                    return;
                }
                if (!g_map_overlay_mode) {
                    g_party_mode = 1;
                    ovr01_redraw_panel();
                    ovr01_redraw_view();
                    ovr41_update_party_ui(g_active_party);
                    return;
                }
                ovr34_command_region((u8)row);
                return;
            }
        }
        if (rem == 11) {
            row = (i16)((y - 0x86) / 13);
            if (g_party_exists[row] == -1) {
                return;
            }
            g_active_party = (u8)row;
            g_party_mode = 2;
            ovr01_redraw_panel();
            ovr01_redraw_view();
            ovr14_focus_party(g_active_party, 1);
            return;
        }
    }

    /* Lord name list rows */
    if (x >= 0xEA && x <= 0x123 && y >= 0x86 && y <= 199) {
        row = (i16)((y - 0x86) / 13);
        rem = (i16)((y - 0x86) % 13);
        if (rem <= 8 && row < 5 && g_party_exists[row] != -1) {
            ovr21_click_lord_row((u8)g_party_exists[row]);
            return;
        }
    }

    /* Compass-mode emblem button */
    if (x >= 0x125 && x <= 0x137 && y >= 0x72 && y <= 0x82 &&
        !g_mouse_drag && ovr01_is_gold_pixel(g_mouse_pixel)) {
        g_active_party = 5;
        g_party_mode = 1;
        ovr01_redraw_panel();
        ovr01_redraw_view();
        return;
    }

    /* Pause / Resume toggle button */
    if (!g_mouse_drag && x > 0xEA && x < 0x115 && y > 0x73 && y < 0x80) {
        ovr28_toggle_pause();
        ovr01_redraw_panel();
    }
}

/*
 * Non-blocking cutscene/wait input check: returns 1 (LMB/Enter), 2 (RMB/Esc), 0 (none).
 */
u8 ovr01_check_input(void)
{
    i16 mx = 0, my = 0;
    u16 btn = plat_mouse_poll(&mx, &my);
    u16 key;

    if (g_mouse_active != 0) {
        mouse_isr_update((i16)(mx << 1), my, 0);
    }
    plat_video_present();

    if (btn & 1U) {
        return 1;
    }
    if (btn & 2U) {
        g_wait_aborted = 1;
        return 2;
    }
    if (plat_kbhit()) {
        key = ovr01_wait_debug_key();
        if (key == 0x011BU) {
            return 2;
        }
        if (key == 0x1C0DU) {
            return 1;
        }
    }
    ovr11_poll_sound();
    return 0;
}
