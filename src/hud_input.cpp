/*
 * hud_input.c: Main input polling, party/stance panel, sparkle & build-queue tick.
 */

#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"
#include "endian.hpp"

namespace stronghold {

/*
 * Draw a party slot's mini priority bar under its right-panel stance triangle.
 */
void hud_draw_party_btn(i16 party, u8 *fb)
{
    u16 px;
    i16 y;

    if (party < 5 && engine_ctx().world.party_exists[party] != -1) {
        px = (u16)(((u16)orders_get_priority_px((u8)party) * 23U) / 81U);
        y = (i16)(party * 13 + 0x91);
        if (px != 0) {
            gfx_fill_rect(0x124, y, (i16)(px + 0x123U), y, g_pal_hdr[6], fb);
        }
        if (px < 22) {
            gfx_fill_rect((i16)(px + 0x124U), y, 0x139, y, g_pal_hdr[7], fb);
        }
    }
}

/*
 * Clamp and apply the active party's priority slider, redrawing both bars.
 */
void hud_set_priority(i16 level, u8 *fb)
{
    u16 max_lvl;
    u16 px;

    if (g_active_party < 5) {
        if (fb == g_screen_fb) {
            hud_clear_sparkle();
        }
        max_lvl = orders_get_max_priority(g_active_party);
        if (build_tile_region_owner(engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x) < 0) {
            max_lvl = 0;
        }
        if (level < 0) {
            level = 0;
        } else if ((u16)level > max_lvl) {
            level = (i16)max_lvl;
        }
        engine_ctx().world.cur_stance.priority[g_active_party] = (u8)level;

        px = (u16)orders_get_priority_px(g_active_party);
        if (px != 0) {
            gfx_fill_rect(0xEA, 0x6D, (i16)(px + 0xE9U), 0x6F, g_pal_hdr[6], fb);
        }
        if (px < 80) {
            gfx_fill_rect((i16)(px + 0xEAU), 0x6D, 0x139, 0x6F, g_pal_hdr[7], fb);
        }
        hud_draw_party_btn((i16)g_active_party, fb);
        if (fb == g_screen_fb) {
            plat_video_present();
        }
    }
}

/*
 * Map a party's stance X coordinate to its mini-triangle screen X position.
 */
i16 hud_mini_tri_x(i16 party)
{
    i16 sy = (i16)(((i16)engine_ctx().world.cur_stance.stance_y[party] * 18) / 57);
    i16 sx = (i16)(((i16)engine_ctx().world.cur_stance.stance_x[party] * 18) / 57);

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
i16 hud_mini_tri_y(i16 party)
{
    return (i16)(g_party_bar_y[party] + ((i16)engine_ctx().world.cur_stance.stance_y[party] * 18) / 57);
}

/*
 * Compute sparkle indicator position for a selected viewport slot.
 */
void hud_calc_sparkle_pos(void)
{
    engine_ctx().battle.sel_ent_x = (i16)((i16)engine_ctx().battle.sel_slot * 0x34 + 0x26);
    engine_ctx().battle.sel_ent_y = (i16)((i16)g_terrain_y[engine_ctx().battle.sel_ent_x - 12] - 15);
}

/*
 * Convert screen X (0..319) to stereo pan value (127..0).
 */
u16 hud_x_to_pan(i16 x)
{
    return (u16)(((u16)(319 - x) * 128U) / 320U);
}

/*
 * Position and draw the active-control sparkle highlight and play its chime.
 */
void hud_redraw_view(void)
{
    if (g_suppress_msgs) {
        return;
    }

    g_sparkle_suppress = 0;
    g_sparkle_tick = 0;
    g_sparkle_frame = 1;

    if (g_sparkle_save_buf != NULL) {
        res_free(g_sparkle_save_buf);
        g_sparkle_save_buf = NULL;
    }

    if (g_party_mode == 1) {
        if (g_active_party == 5) {
            switch (g_compass_dir) {
                case 0: engine_ctx().battle.sel_ent_x = 0x108; engine_ctx().battle.sel_ent_y = 0x46; break;
                case 2: engine_ctx().battle.sel_ent_x = 0x10C; engine_ctx().battle.sel_ent_y = 0x49; break;
                case 4: engine_ctx().battle.sel_ent_x = 0x108; engine_ctx().battle.sel_ent_y = 0x4D; break;
                case 6: engine_ctx().battle.sel_ent_x = 0x103; engine_ctx().battle.sel_ent_y = 0x49; break;
            }
        } else if (g_active_party <= 4) {
            engine_ctx().battle.sel_ent_x = (i16)((i16)engine_ctx().world.cur_stance.stance_x[g_active_party] + 0xED);
            engine_ctx().battle.sel_ent_y = (i16)((i16)engine_ctx().world.cur_stance.stance_y[g_active_party] + 0x3B - 5);
        }
    } else if (g_party_mode == 2) {
        if (g_active_party == 5) {
            engine_ctx().battle.sel_ent_x = 0x128;
            engine_ctx().battle.sel_ent_y = 0x73;
        } else {
            engine_ctx().battle.sel_ent_x = (i16)((i16)orders_get_priority_px(g_active_party) + 0xE4);
            engine_ctx().battle.sel_ent_y = 0x68;
        }
    } else {
        if (g_active_party == 5) {
            engine_ctx().battle.sel_ent_x = 0x128;
            engine_ctx().battle.sel_ent_y = 0x73;
        } else if (g_active_party <= 4) {
            engine_ctx().battle.sel_ent_x = (i16)(hud_mini_tri_x((i16)g_active_party) - 6);
            engine_ctx().battle.sel_ent_y = (i16)(hud_mini_tri_y((i16)g_active_party) - 5);
        }
    }

    if (!g_sparkle_suppress) {
        g_sparkle_save_buf = sprite_capture_rle(
            g_screen_fb,
            engine_ctx().battle.sel_ent_x, engine_ctx().battle.sel_ent_y,
            (i16)(engine_ctx().battle.sel_ent_x + 13), (i16)(engine_ctx().battle.sel_ent_y + 9));
        sprite_blit_rle(engine_ctx().assets.star_sparkle[0],
                       (u16)((i32)engine_ctx().battle.sel_ent_y * 320 + engine_ctx().battle.sel_ent_x), g_screen_fb);
        plat_video_present_rect(engine_ctx().battle.sel_ent_x, engine_ctx().battle.sel_ent_y,
                                (i16)(engine_ctx().battle.sel_ent_x + 13), (i16)(engine_ctx().battle.sel_ent_y + 9));
    }

    if (!engine_ctx().cursor.drag) {
        audio_play_sfx_pan(0, 1, hud_x_to_pan(engine_ctx().battle.sel_ent_x));
    }
}

/*
 * Advance the 4-frame sparkle highlight animation on the active HUD control.
 */
void hud_tick_anim(void)
{
    RectBuf rect;

    if (g_sparkle_suppress) {
        return;
    }
    if (g_sparkle_save_buf != NULL) {
        g_sparkle_tick++;
        if (g_sparkle_tick > 2) {
            g_sparkle_tick = 0;
            if (g_sparkle_frame != 0 && g_sparkle_frame < 5) {
                rect.x1 = engine_ctx().battle.sel_ent_x;
                rect.y1 = engine_ctx().battle.sel_ent_y;
                rect.x2 = (i16)(engine_ctx().battle.sel_ent_x + rd_i16_le((const u8 *)g_sparkle_save_buf + 5) - 1);
                rect.y2 = (i16)(engine_ctx().battle.sel_ent_y + rd_i16_le((const u8 *)g_sparkle_save_buf + 7) - 1);
                rect.fb = g_screen_fb;

                cursor_hide(&rect);
                sprite_blit_rle(g_sparkle_save_buf,
                               (u16)((i32)engine_ctx().battle.sel_ent_y * 320 + engine_ctx().battle.sel_ent_x), g_screen_fb);
                if (g_sparkle_frame < 4) {
                    sprite_blit_rle(engine_ctx().assets.star_sparkle[g_sparkle_frame],
                                   (u16)((i32)engine_ctx().battle.sel_ent_y * 320 + engine_ctx().battle.sel_ent_x), g_screen_fb);
                }
                cursor_show(&rect);
                g_sparkle_frame++;
            }
        }
    }
}

/*
 * Restore the saved background beneath the sparkle highlight and free it.
 */
void hud_clear_sparkle(void)
{
    if (g_sparkle_frame != 0 && g_sparkle_save_buf != NULL) {
        g_sparkle_frame = 0;
        sprite_blit_rle(g_sparkle_save_buf,
                       (u16)((i32)engine_ctx().battle.sel_ent_y * 320 + engine_ctx().battle.sel_ent_x), g_screen_fb);
        plat_video_present_rect(engine_ctx().battle.sel_ent_x, engine_ctx().battle.sel_ent_y,
                                (i16)(engine_ctx().battle.sel_ent_x + 13), (i16)(engine_ctx().battle.sel_ent_y + 9));
        res_free(g_sparkle_save_buf);
        g_sparkle_save_buf = NULL;
    }
}

/*
 * Advance active construction / timed tile-effect entries.
 */
void hud_step_build_queue(void)
{
    u8 need_sprites;
    u8 need_minimap;
    i16 ty;
    i16 tx;
    u16 i;
    BuildQueueEntry *q;

    if (sim_elapsed_ticks(engine_ctx().world.build_last_tick) < 2UL) {
        return;
    }

    engine_ctx().world.build_last_tick = plat_ticks();
    need_minimap = 0;
    need_sprites = 0;

    for (i = 0; i < engine_ctx().world.build_queue_count; i++) {
        q = &engine_ctx().world.build_queue[i];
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
                if (build_tile_in_view(tx, ty) && q->bldg_id != 0) {
                    audio_play_music(0x50, 0);
                }
                if (region_reveal_tile((u8)tx, (u8)ty)) {
                    need_minimap = 1;
                }
                if (!build_check_special(tx, ty, q->bldg_id, q->region_idx)) {
                    build_finish(tx, ty, q->bldg_id, q->region_idx);
                }
                q->timer = 0;
            }
        } else if (q->state == 2 && q->timer > 9U) {
            if (i + 1U < engine_ctx().world.build_queue_count) {
                memmove(&engine_ctx().world.build_queue[i], &engine_ctx().world.build_queue[i + 1U],
                        (size_t)(engine_ctx().world.build_queue_count - i - 1U) * sizeof(BuildQueueEntry));
                i--;
            }
            engine_ctx().world.build_queue_count--;
            need_sprites = 1;
        }
    }

    if (need_sprites) {
        build_refresh_sprites();
    }
    if (need_minimap) {
        render3d_redraw_minimap();
    }
}

/*
 * Per-tick animation, entity step, simulation heartbeat, and build queue pump.
 */
void hud_step_anim_tick(void)
{
    engine_ctx().cursor.enabled = 1;
    g_in_tick_anim = 1;

    g_sub_err = 1;
    if (g_debug_flag) {
        printf("%d \r", 1);
    }
    hud_tick_anim();

    g_sub_err = 2;
    if (g_debug_flag) {
        printf("%d \r", 2);
    }
    ent_step_all();

    if (engine_ctx().world.pass_time_flag ||
        ((!engine_ctx().world.paused || (unit_battle_active() && !g_map_overlay_mode)) &&
         sim_elapsed_ticks(engine_ctx().world.sim_last_tick) > 90UL)) {
        sim_tick();
    }

    if (!g_hud_dirty) {
        g_sub_err = 4;
        if (g_debug_flag) {
            printf("%d \r", 4);
        }
        render2d_tick_fx();

        g_sub_err = 6;
        if (g_debug_flag) {
            printf("%d \r", 6);
        }
        hud_step_build_queue();

        g_sub_err = 8;
        if (g_debug_flag) {
            printf("%d \r", 8);
        }
        if ((u8)engine_ctx().world.events_dirty) {
            battle_offscreen_tick_events();
        }
    }

    g_in_tick_anim = 0;
}

/*
 * Clear sparkle highlight and reset the message bar timeout.
 */
void hud_reset_idle_fx(void)
{
    hud_clear_sparkle();
    msg_reset_timer();
}

/*
 * Read a keystroke and dispatch global sound toggles and Alt+ debug keys.
 */
u16 input_wait_debug_key(void)
{
    char buf[80];
    u16 key;

    key = plat_getkey();

    if (key == KEY_CTRL_M) { /* Ctrl+M: toggle music */
        AudioEngine &audio = engine_ctx().audio;
        if (audio.music_enabled() != 0U) {
            audio_stop_all();
        }
        audio.set_music_enabled(static_cast<u8>(!audio.music_enabled()));
    } else if (key == KEY_CTRL_S) { /* Ctrl+S: toggle SFX */
        AudioEngine &audio = engine_ctx().audio;
        if (audio.sfx_enabled() != 0U) {
            audio_stop_all();
        }
        audio.set_sfx_enabled(static_cast<u8>(!audio.sfx_enabled()));
    } else if (g_anim_enabled) {
        if (key == KEY_ALT_Q) {
            enemy_debug_spawn(engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x);
        } else if (key == KEY_ALT_R && !engine_ctx().world.promo_reentry) {
            engine_ctx().world.promo_reentry = 1;
            cursor_show(&g_screen_rect);
            cutscene_show_promotion(0, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",
                                 "Archduchess", 0);
            cursor_hide(&g_screen_rect);
            engine_ctx().world.promo_reentry = 0;
        } else if (key == KEY_ALT_Y) {
            combat_debug_petrify();
        } else if (key == KEY_ALT_P && !engine_ctx().world.promo_reentry) {
            engine_ctx().world.promo_reentry = 1;
            cursor_show(&g_screen_rect);
            victory_promote_castle((u8)res_rand_range(2));
            cursor_hide(&g_screen_rect);
            engine_ctx().world.promo_reentry = 0;
        } else if (key == KEY_ALT_S) {
            engine_ctx().world.force_season_flag = 1;
        } else if (key == KEY_ALT_D) {
            g_debug_flag = (u8)!g_debug_flag;
        } else if (key == KEY_ALT_F) {
            combat_debug_add_gold(10);
        } else if (key == KEY_ALT_G) {
            g_debug_kill_player = 1;
        } else if (key == KEY_ALT_H) {
            msg_show_vga(res_sprintf(buf, "The seed is %lx.", (unsigned long)engine_ctx().world.world_seed));
        } else if (key == KEY_ALT_J) {
            inspector_debug_expand_all();
        } else if (key == KEY_ALT_K) {
            g_debug_kill_enemy = 1;
        } else if (key == KEY_ALT_L) {
            g_debug_level_up++;
            msg_show_vga(
                res_sprintf(buf,
                                   "Increase by %d levels.  Click on character for higher levels.",
                                   (int)g_debug_level_up));
        } else if (key == KEY_ALT_Z) {
            view_debug_reveal_map();
        } else if (key == KEY_ALT_C) {
            combat_debug_spawn_all();
        } else if (key == KEY_ALT_B) {
            combat_debug_add_gold(1);
        } else if (key == KEY_ALT_M) {
            packer_dump_lru_lists();
        }
    }

    return key;
}

/*
 * Main interactive wait loop: pumps animations on every tick and returns
 * a BIOS keycode, -1 on mouse click/drag, or 0 if g_hud_dirty was set.
 */
i16 input_poll_event(void)
{
    u32 last_tick = 0xFFFFFFFFUL;
    u16 prev_y;
    u16 prev_x;
    u8 released = 0;
    u16 key;
    i16 mx, my;
    u8 btn;

    cursor_show(&g_screen_rect);
    prev_y = engine_ctx().cursor.view_y;
    prev_x = engine_ctx().cursor.view_x;
    engine_ctx().cursor.drag = 0;

    for (;;) {
        u32 now = plat_ticks();
        if (now != last_tick) {
            last_tick = now;
            hud_step_anim_tick();
            if (g_hud_dirty) {
                cursor_hide(&g_screen_rect);
                hud_reset_idle_fx();
                return 0;
            }
        }

        if (plat_kbhit()) {
            g_sub_err = 0x3B;
            if (g_debug_flag) {
                printf("%d \r", 0x3B);
            }
            cursor_hide(&g_screen_rect);
            hud_reset_idle_fx();
            key = input_wait_debug_key();
            while (plat_kbhit()) {
                key = input_wait_debug_key();
            }
            g_sub_err = 0x35;
            if (g_debug_flag) {
                printf("%d \r", 0x35);
            }
            return (i16)key;
        }

        mx = (i16)engine_ctx().cursor.view_x;
        my = (i16)engine_ctx().cursor.view_y;
        btn = cursor_poll(&mx, &my);
        engine_ctx().cursor.view_x = (u16)mx;
        engine_ctx().cursor.view_y = (u16)my;

        if (!btn) {
            released = 1;
        } else if (released || prev_x != engine_ctx().cursor.view_x || prev_y != engine_ctx().cursor.view_y) {
            if (!released) {
                engine_ctx().cursor.drag = 1;
            }
            cursor_hide(&g_screen_rect);
            engine_ctx().cursor.pixel = g_screen_fb[(i32)engine_ctx().cursor.view_y * 320 + (i32)engine_ctx().cursor.view_x];
            hud_reset_idle_fx();
            g_sub_err = 0x36;
            if (g_debug_flag) {
                printf("%d \r", 0x36);
            }
            return -1;
        }
        plat_idle();
    }
}

/*
 * Redraw one right-panel party slot's mini stance triangle and priority bar.
 */
void hud_update_party_slot(i16 party)
{
    i16 base_y;
    i16 tx;
    i16 ty;

    if (engine_ctx().world.party_exists[party] != -1) {
        base_y = g_party_bar_y[party];
        sprite_blit_rle(engine_ctx().assets.mini_tri_bg, (u16)((i32)base_y * 320 + 0x124), g_vga_fb);
        tx = (i16)(hud_mini_tri_x(party) + 2);
        ty = hud_mini_tri_y(party);

        gfx_fill_tri_fast(0x12E, base_y, tx, ty, 0x126, (i16)(base_y + 8), g_pal_hdr[0], g_vga_fb);
        gfx_fill_tri_fast(0x12E, base_y, tx, ty, 0x136, (i16)(base_y + 8), g_pal_hdr[1], g_vga_fb);
        gfx_fill_tri_fast(tx, ty, 0x126, (i16)(base_y + 8), 0x136, (i16)(base_y + 8), g_pal_hdr[2], g_vga_fb);

        gfx_draw_line_raw(0x12E, base_y, tx, ty, g_pal_hdr[3], g_vga_fb);
        gfx_draw_line_raw(tx, ty, 0x136, (i16)(base_y + 8), g_pal_hdr[4], g_vga_fb);
        gfx_draw_line_raw(0x126, (i16)(base_y + 8), tx, ty, g_pal_hdr[5], g_vga_fb);
        gfx_fill_rect(tx, ty, tx, ty, 0x6C, g_vga_fb);

        hud_draw_party_btn((i16)g_active_party, g_vga_fb);
    }
}

/*
 * Clamp and render the active party's large Recruit/Train/Build stance triangle.
 */
void hud_set_stance(i16 x, i16 y)
{
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > 0x38) x = 0x38;
    if (y > 0x1C) y = 0x1C;

    if (x >= 0x1D && x - 0x1C > y) {
        x = (i16)engine_ctx().world.cur_stance.stance_x[g_active_party];
        y = (i16)engine_ctx().world.cur_stance.stance_y[g_active_party];
    } else if (x < 0x1C && y < 0x1C - x) {
        x = (i16)engine_ctx().world.cur_stance.stance_x[g_active_party];
        y = (i16)engine_ctx().world.cur_stance.stance_y[g_active_party];
    }

    engine_ctx().world.cur_stance.stance_x[g_active_party] = (i8)x;
    engine_ctx().world.cur_stance.stance_y[g_active_party] = (i8)y;

    gfx_fill_tri_fast(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, g_pal_hdr[0], g_vga_fb);
    gfx_fill_tri_fast(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), 0x12B, 0x57, g_pal_hdr[1], g_vga_fb);
    gfx_fill_tri_fast((i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, 0x12B, 0x57, g_pal_hdr[2], g_vga_fb);

    gfx_draw_line_raw(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), g_pal_hdr[3], g_vga_fb);
    gfx_draw_line_raw((i16)(x + 0xF3), (i16)(y + 0x3B), 0x12B, 0x57, g_pal_hdr[4], g_vga_fb);
    gfx_draw_line_raw((i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, g_pal_hdr[5], g_vga_fb);
    gfx_fill_rect((i16)(x + 0xF3), (i16)(y + 0x3B), (i16)(x + 0xF3), (i16)(y + 0x3B), 0x6C, g_vga_fb);

    hud_update_party_slot((i16)g_active_party);
    if (g_vga_fb == g_screen_fb) {
        plat_video_present();
    }
}

/*
 * Offscreen-render and blit the right-side control panel (compass or stance).
 */
void hud_redraw_panel(void)
{
    char name_buf[44];
    u8 *buf;

    if (g_suppress_msgs) {
        return;
    }

    buf = (u8 *)res_alloc(0xFA0FUL);
    g_vga_fb = buf;

    sprite_blit_rle(engine_ctx().assets.panel_bgs[2], 0x4826U, g_vga_fb);

    if (g_active_party == 5) {
        sprite_blit_rle(engine_ctx().assets.portrait_sprites[g_compass_dir], 0x4975U, g_vga_fb);
        g_text_x = 0xEA;
        g_text_y = 0x62;
        font_draw_line("Movement", engine_ctx().assets.font, 0x13F, 0x0E);
    } else if (g_active_party <= 4 && engine_ctx().world.party_exists[g_active_party] != -1) {
        sprite_blit_rle(engine_ctx().assets.panel_bgs[1], 0x482AU, g_vga_fb);

        g_text_x = 0xE6;
        g_text_y = 0x3E;
        font_draw_line("Recruit", engine_ctx().assets.font_2, 0x13F, 0x0E);

        g_text_x = 0x11E;
        g_text_y = 0x3E;
        font_draw_line("Train", engine_ctx().assets.font_2, 0x13F, 0x0E);

        g_text_x = 0x104;
        g_text_y = 0x5B;
        font_draw_line("Build", engine_ctx().assets.font_2, 0x13F, 0x0E);

        g_text_x = 0xEA;
        g_text_y = 0x62;
        font_draw_line(
            build_menu_fit_text(name_buf,
                           engine_ctx().world.regions[(u8)engine_ctx().world.party_exists[g_active_party]]->name,
                           engine_ctx().assets.font, 0x54, 3),
            engine_ctx().assets.font, 0x13F, 0x0E);

        hud_set_stance((i16)engine_ctx().world.cur_stance.stance_x[g_active_party],
                         (i16)engine_ctx().world.cur_stance.stance_y[g_active_party]);
        hud_set_priority((i16)engine_ctx().world.cur_stance.priority[g_active_party], g_vga_fb);
    }

    gfx_blit_rect(0xE6, 0x39, 0x13A, 0x71, g_vga_fb, g_screen_fb);
    plat_video_present_rect(0xE6, 0x39, 0x13A, 0x71);
    g_vga_fb = g_screen_fb;
    res_free(buf);
}

/*
 * Return 1 if toggling between isometric view and strategic map is permitted.
 */
u8 hud_can_toggle_view(void)
{
    i16 i;

    if (g_debug_flag) {
        return 1;
    }
    if (engine_ctx().world.player_party_count == 0) {
        return 1;
    }
    if (engine_ctx().world.player_party_count == 1 && engine_ctx().world.pending_place_reg != 0) {
        return 1;
    }
    for (i = 0; i < 3; i++) {
        if (engine_ctx().world.map_flags[(i32)engine_ctx().world.map_seed_x * 148 + engine_ctx().world.map_seed_y + i - 2] & 8U) {
            return 1;
        }
    }
    return 0;
}

/*
 * Free cached HUD/card temporary buffers and reset cursor-drawn state.
 */
void hud_clear_card_bg(void)
{
    if (g_view_save_top != NULL) {
        res_free(g_view_save_top);
    }
    g_view_save_top = NULL;

    if (g_view_save_bot != NULL) {
        res_free(g_view_save_bot);
    }
    g_view_save_bot = NULL;

    if (g_capitalize_buf != NULL) {
        res_free(g_capitalize_buf);
    }
    g_capitalize_buf = NULL;

    res_flush_msg();

    if (g_sparkle_save_buf != NULL) {
        res_free(g_sparkle_save_buf);
    }
    g_sparkle_save_buf = NULL;

    cursor_reset_drawn();
}

/*
 * Return 1 if palette index col is one of the 12 interactive gold emblem colors.
 */
i16 hud_is_gold_pixel(u8 col)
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
void input_handle_click(void)
{
    i16 x = (i16)engine_ctx().cursor.view_x;
    i16 y = (i16)engine_ctx().cursor.view_y;
    i16 dir;
    i16 row;
    i16 rem;

    g_sub_err = 0x36;
    if (g_debug_flag) {
        printf("%d \r", 0x36);
    }

    /* Main viewport click */
    if (x >= VIEW_X_MIN && x <= VIEW_X_MAX && y >= VIEW_Y_MIN && y <= VIEW_Y_MAX && !engine_ctx().cursor.drag) {
        if (!g_map_overlay_mode) {
            if (!unit_card_click_entity((i16)(x - VIEW_X_MIN), (i16)(y - VIEW_Y_MIN))) {
                build_menu_click_viewport((i16)(x - VIEW_X_MIN), (i16)(y - VIEW_Y_MIN));
            }
        } else {
            render2d_click_overview((i16)((x - VIEW_X_MIN) >> 1), (i16)(y - VIEW_Y_MIN), 0);
        }
        return;
    }

    /* View-toggle icon or minimap click while in map overlay */
    if (!engine_ctx().cursor.drag &&
        ((x > 0xDE && x < 0xEE && y > 7 && y < 0x33) ||
         (g_map_overlay_mode && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
          hud_can_toggle_view()))) {
        view_toggle();
        return;
    }

    /* Minimap click */
    if (!engine_ctx().cursor.drag && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
        (!g_map_overlay_mode || !hud_can_toggle_view())) {
        minimap_click((i16)((x - 0xEF) >> 1), (i16)(y - 7), 0);
        return;
    }

    /* Bottom-left main menu button */
    if (x >= 9 && x <= 0x18 && y >= 0xB5 && y <= 0xC4 && !engine_ctx().cursor.drag) {
        orders_flush_cur_tile();
        view_refresh_hud();
        return;
    }

    /* Overview / kingdom stats button */
    if (g_overview_unlocked && x >= 10 && x <= 0x16 && y >= 0x9E && y <= 0xAA && !engine_ctx().cursor.drag) {
        kingdom_overview();
        return;
    }

    /* Movement compass rose (when g_active_party == 5) */
    if (g_active_party == 5 &&
        x > 0xF4 && y > 0x39 && x < 0x128 && y < 0x65 &&
        hud_is_gold_pixel(engine_ctx().cursor.pixel)) {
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
        view_scroll_map(dir, 0);
        hud_redraw_view();
        return;
    }

    /* Large stance triangle (when g_active_party <= 4) */
    if (g_active_party <= 4 &&
        x >= 0xF3 && x <= 0x12B && y >= 0x3B && y <= 0x57 &&
        ((x <= 0x10F && y - 0x3B >= 0x10F - x) ||
         (x > 0x10F && y - 0x3B >= x - 0x10F))) {
        hud_set_stance((i16)(x - 0xF3), (i16)(y - 0x3B));
        g_party_mode = 1;
        hud_redraw_view();
        view_update_party_ui(g_active_party);
        return;
    }

    /* Large priority slider bar */
    if (x >= 0xEA && x <= 0x13A && y >= 0x6D && y <= 0x6F && g_active_party <= 4) {
        hud_set_priority(orders_px_to_priority((i16)(x - 0xEA), g_active_party), g_screen_fb);
        orders_focus_party(g_active_party, (g_party_mode == 2) ? 0 : 1);
        g_party_mode = 2;
        hud_redraw_view();
        return;
    }

    /* Right-column mini stance triangles & mini priority bars */
    if (x > 0x123 && x < 0x139 && y > 0x85 && y < 200) {
        rem = (i16)((y - 0x86) % 13);
        if (rem < 9 &&
            ((x <= 0x12E && 0x12E - x <= rem) ||
             (x > 0x12E && x - 0x12E <= rem))) {
            row = (i16)((y - 0x86) / 13);
            if (row < 5 && engine_ctx().world.party_exists[row] != -1) {
                if (g_active_party != (u8)row) {
                    g_active_party = (u8)row;
                    g_party_mode = 1;
                    hud_redraw_panel();
                    view_update_party_ui(g_active_party);
                    hud_redraw_view();
                    return;
                }
                if (!g_map_overlay_mode) {
                    g_party_mode = 1;
                    hud_redraw_panel();
                    hud_redraw_view();
                    view_update_party_ui(g_active_party);
                    return;
                }
                cmd_command_region((u8)row);
                return;
            }
        }
        if (rem == 11) {
            row = (i16)((y - 0x86) / 13);
            if (engine_ctx().world.party_exists[row] == -1) {
                return;
            }
            g_active_party = (u8)row;
            g_party_mode = 2;
            hud_redraw_panel();
            hud_redraw_view();
            orders_focus_party(g_active_party, 1);
            return;
        }
    }

    /* Lord name list rows */
    if (x >= 0xEA && x <= 0x123 && y >= 0x86 && y <= 199) {
        row = (i16)((y - 0x86) / 13);
        rem = (i16)((y - 0x86) % 13);
        if (rem <= 8 && row < 5 && engine_ctx().world.party_exists[row] != -1) {
            kingdom_click_lord_row((u8)engine_ctx().world.party_exists[row]);
            return;
        }
    }

    /* Compass-mode emblem button */
    if (x >= 0x125 && x <= 0x137 && y >= 0x72 && y <= 0x82 &&
        !engine_ctx().cursor.drag && hud_is_gold_pixel(engine_ctx().cursor.pixel)) {
        g_active_party = 5;
        g_party_mode = 1;
        hud_redraw_panel();
        hud_redraw_view();
        return;
    }

    /* Pause / Resume toggle button */
    if (!engine_ctx().cursor.drag && x > 0xEA && x < 0x115 && y > 0x73 && y < 0x80) {
        menu_toggle_pause();
        hud_redraw_panel();
    }
}

/*
 * Non-blocking cutscene/wait input check: returns 1 (LMB/Enter), 2 (RMB/Esc), 0 (none).
 */
u8 input_check(void)
{
    i16 mx = 0, my = 0;
    u16 btn = plat_mouse_poll(&mx, &my);
    u16 key;

    if (engine_ctx().cursor.active != 0) {
        mouse_isr_update((i16)(mx << 1), my, 0);
    }
    plat_video_present();

    if (btn & 1U) {
        return 1;
    }
    if (btn & 2U) {
        return 2;
    }
    if (plat_kbhit()) {
        key = input_wait_debug_key();
        if (key == KEY_ESC) {
            return 2;
        }
        if (key == KEY_ENTER) {
            return 1;
        }
    }
    audio_poll();
    return 0;
}

} // namespace stronghold
