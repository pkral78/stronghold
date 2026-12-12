/*
 * hud_input.c: Main input polling, party/stance panel, sparkle & build-queue tick.
 */

#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "endian.hpp"

namespace stronghold {

/*
 * Draw a party slot's mini priority bar under its right-panel stance triangle.
 */
void hud_draw_party_btn(GameApp &app, i16 party, u8 *fb)
{
    u16 px;
    i16 y;

    if (party < 5 && app.engine.world_mut().party_exists[party] != -1) {
        px = (u16)(((u16)orders_get_priority_px(app.engine, (u8)party) * 23U) / 81U);
        y = (i16)(party * 13 + 0x91);
        if (px != 0) {
            gfx_fill_rect(0x124, y, (i16)(px + 0x123U), y, app.hud.pal_hdr[6], fb);
        }
        if (px < 22) {
            gfx_fill_rect((i16)(px + 0x124U), y, 0x139, y, app.hud.pal_hdr[7], fb);
        }
    }
}

/*
 * Clamp and apply the active party's priority slider, redrawing both bars.
 */
void hud_set_priority(GameApp &app, i16 level, u8 *fb)
{
    u16 max_lvl;
    u16 px;

    if (app.hud.active_party < 5) {
        if (fb == app.screen_fb()) {
            hud_clear_sparkle(app);
        }
        max_lvl = orders_get_max_priority(app.engine, app.hud.active_party);
        if (app.engine.construction().tile_region_owner(app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x) < 0) {
            max_lvl = 0;
        }
        if (level < 0) {
            level = 0;
        } else if ((u16)level > max_lvl) {
            level = (i16)max_lvl;
        }
        app.engine.world_mut().cur_stance.priority[app.hud.active_party] = (u8)level;

        px = (u16)orders_get_priority_px(app.engine, app.hud.active_party);
        if (px != 0) {
            gfx_fill_rect(0xEA, 0x6D, (i16)(px + 0xE9U), 0x6F, app.hud.pal_hdr[6], fb);
        }
        if (px < 80) {
            gfx_fill_rect((i16)(px + 0xEAU), 0x6D, 0x139, 0x6F, app.hud.pal_hdr[7], fb);
        }
        hud_draw_party_btn(app, (i16)app.hud.active_party, fb);
        if (fb == app.screen_fb()) {
            app.plat.video.present();
        }
    }
}

/*
 * Map a party's stance X coordinate to its mini-triangle screen X position.
 */
i16 hud_mini_tri_x(GameApp &app, i16 party)
{
    i16 sy = (i16)(((i16)app.engine.world_mut().cur_stance.stance_y[party] * 18) / 57);
    i16 sx = (i16)(((i16)app.engine.world_mut().cur_stance.stance_x[party] * 18) / 57);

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
i16 hud_mini_tri_y(GameApp &app, i16 party)
{
    return (i16)(HudState::kPartyBarY[party] + ((i16)app.engine.world_mut().cur_stance.stance_y[party] * 18) / 57);
}

/*
 * Compute sparkle indicator position for a selected viewport slot.
 */
void hud_calc_sparkle_pos(GameApp &app)
{
    app.engine.battle_mut().sel_ent_x = (i16)((i16)app.engine.battle_mut().sel_slot * 0x34 + 0x26);
    app.engine.battle_mut().sel_ent_y = (i16)((i16)app.hud.terrain_y[app.engine.battle_mut().sel_ent_x - 12] - 15);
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
void hud_redraw_view(GameApp &app)
{
    if (app.engine.config_mut().suppress_msgs) {
        return;
    }

    app.hud.sparkle_suppress = 0;
    app.hud.sparkle_tick = 0;
    app.hud.sparkle_frame = 1;

    if (app.hud.sparkle_save_buf != NULL) {
        app.assets.free(app.hud.sparkle_save_buf);
        app.hud.sparkle_save_buf = NULL;
    }

    if (app.hud.party_mode == 1) {
        if (app.hud.active_party == 5) {
            switch (app.hud.compass_dir) {
                case 0: app.engine.battle_mut().sel_ent_x = 0x108; app.engine.battle_mut().sel_ent_y = 0x46; break;
                case 2: app.engine.battle_mut().sel_ent_x = 0x10C; app.engine.battle_mut().sel_ent_y = 0x49; break;
                case 4: app.engine.battle_mut().sel_ent_x = 0x108; app.engine.battle_mut().sel_ent_y = 0x4D; break;
                case 6: app.engine.battle_mut().sel_ent_x = 0x103; app.engine.battle_mut().sel_ent_y = 0x49; break;
            }
        } else if (app.hud.active_party <= 4) {
            app.engine.battle_mut().sel_ent_x = (i16)((i16)app.engine.world_mut().cur_stance.stance_x[app.hud.active_party] + 0xED);
            app.engine.battle_mut().sel_ent_y = (i16)((i16)app.engine.world_mut().cur_stance.stance_y[app.hud.active_party] + 0x3B - 5);
        }
    } else if (app.hud.party_mode == 2) {
        if (app.hud.active_party == 5) {
            app.engine.battle_mut().sel_ent_x = 0x128;
            app.engine.battle_mut().sel_ent_y = 0x73;
        } else {
            app.engine.battle_mut().sel_ent_x = (i16)((i16)orders_get_priority_px(app.engine, app.hud.active_party) + 0xE4);
            app.engine.battle_mut().sel_ent_y = 0x68;
        }
    } else {
        if (app.hud.active_party == 5) {
            app.engine.battle_mut().sel_ent_x = 0x128;
            app.engine.battle_mut().sel_ent_y = 0x73;
        } else if (app.hud.active_party <= 4) {
            app.engine.battle_mut().sel_ent_x = (i16)(hud_mini_tri_x(app, (i16)app.hud.active_party) - 6);
            app.engine.battle_mut().sel_ent_y = (i16)(hud_mini_tri_y(app, (i16)app.hud.active_party) - 5);
        }
    }

    if (!app.hud.sparkle_suppress) {
        app.hud.sparkle_save_buf = sprite_capture_rle(app, 
            app.screen_fb(),
            app.engine.battle_mut().sel_ent_x, app.engine.battle_mut().sel_ent_y,
            (i16)(app.engine.battle_mut().sel_ent_x + 13), (i16)(app.engine.battle_mut().sel_ent_y + 9));
        sprite_blit_rle(app, app.assets.star_sparkle[0],
                       (u16)((i32)app.engine.battle_mut().sel_ent_y * 320 + app.engine.battle_mut().sel_ent_x), app.screen_fb());
        app.plat.video.present_rect(app.engine.battle_mut().sel_ent_x, app.engine.battle_mut().sel_ent_y,
                                (i16)(app.engine.battle_mut().sel_ent_x + 13), (i16)(app.engine.battle_mut().sel_ent_y + 9));
    }

    if (!app.cursor.drag) {
        app.play_sfx(0, 1, hud_x_to_pan(app.engine.battle_mut().sel_ent_x));
    }
}

/*
 * Advance the 4-frame sparkle highlight animation on the active HUD control.
 */
void hud_tick_anim(GameApp &app)
{
    RectBuf rect;

    if (app.hud.sparkle_suppress) {
        return;
    }
    if (app.hud.sparkle_save_buf != NULL) {
        app.hud.sparkle_tick++;
        if (app.hud.sparkle_tick > 2) {
            app.hud.sparkle_tick = 0;
            if (app.hud.sparkle_frame != 0 && app.hud.sparkle_frame < 5) {
                rect.x1 = app.engine.battle_mut().sel_ent_x;
                rect.y1 = app.engine.battle_mut().sel_ent_y;
                rect.x2 = (i16)(app.engine.battle_mut().sel_ent_x + rd_i16_le((const u8 *)app.hud.sparkle_save_buf + 5) - 1);
                rect.y2 = (i16)(app.engine.battle_mut().sel_ent_y + rd_i16_le((const u8 *)app.hud.sparkle_save_buf + 7) - 1);
                rect.fb = app.screen_fb();

                app.cursor.hide(&rect);
                sprite_blit_rle(app, app.hud.sparkle_save_buf,
                               (u16)((i32)app.engine.battle_mut().sel_ent_y * 320 + app.engine.battle_mut().sel_ent_x), app.screen_fb());
                if (app.hud.sparkle_frame < 4) {
                    sprite_blit_rle(app, app.assets.star_sparkle[app.hud.sparkle_frame],
                                   (u16)((i32)app.engine.battle_mut().sel_ent_y * 320 + app.engine.battle_mut().sel_ent_x), app.screen_fb());
                }
                app.cursor.show(&rect);
                app.hud.sparkle_frame++;
            }
        }
    }
}

/*
 * Restore the saved background beneath the sparkle highlight and free it.
 */
void hud_clear_sparkle(GameApp &app)
{
    if (app.hud.sparkle_frame != 0 && app.hud.sparkle_save_buf != NULL) {
        app.hud.sparkle_frame = 0;
        sprite_blit_rle(app, app.hud.sparkle_save_buf,
                       (u16)((i32)app.engine.battle_mut().sel_ent_y * 320 + app.engine.battle_mut().sel_ent_x), app.screen_fb());
        app.plat.video.present_rect(app.engine.battle_mut().sel_ent_x, app.engine.battle_mut().sel_ent_y,
                                (i16)(app.engine.battle_mut().sel_ent_x + 13), (i16)(app.engine.battle_mut().sel_ent_y + 9));
        app.assets.free(app.hud.sparkle_save_buf);
        app.hud.sparkle_save_buf = NULL;
    }
}

/*
 * Advance active construction / timed tile-effect entries.
 */
void hud_step_build_queue(GameApp &app)
{
    u8 need_sprites;
    u8 need_minimap;
    i16 ty;
    i16 tx;
    u16 i;
    BuildQueueEntry *q;

    if (sim_elapsed_ticks(app.engine, app.engine.world_mut().build_last_tick) < 2UL) {
        return;
    }

    app.engine.world_mut().build_last_tick = app.plat.input.ticks();
    need_minimap = 0;
    need_sprites = 0;

    for (i = 0; i < app.engine.world_mut().build_queue_count; i++) {
        q = &app.engine.world_mut().build_queue[i];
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
                if (app.engine.construction().tile_in_view(tx, ty) && q->bldg_id != 0) {
                    app.play_music(0x50, 0);
                }
                if (app.engine.economy().reveal_tile((u8)tx, (u8)ty)) {
                    need_minimap = 1;
                }
                if (!app.engine.construction().check_special(tx, ty, q->bldg_id, q->region_idx)) {
                    app.engine.construction().finish_build(tx, ty, q->bldg_id, q->region_idx);
                }
                q->timer = 0;
            }
        } else if (q->state == 2 && q->timer > 9U) {
            if (i + 1U < app.engine.world_mut().build_queue_count) {
                memmove(&app.engine.world_mut().build_queue[i], &app.engine.world_mut().build_queue[i + 1U],
                        (size_t)(app.engine.world_mut().build_queue_count - i - 1U) * sizeof(BuildQueueEntry));
                i--;
            }
            app.engine.world_mut().build_queue_count--;
            need_sprites = 1;
        }
    }

    if (need_sprites) {
        build_refresh_sprites(app);
    }
    if (need_minimap) {
        render3d_redraw_minimap(app);
    }
}

/*
 * Per-tick animation, entity step, simulation heartbeat, and build queue pump.
 */
void hud_step_anim_tick(GameApp &app)
{
    app.cursor.enabled = 1;
    app.hud.in_tick_anim = 1;

    app.engine.config_mut().sub_err = 1;
    if (app.engine.config_mut().debug_flag) {
        printf("%d \r", 1);
    }
    hud_tick_anim(app);

    app.engine.config_mut().sub_err = 2;
    if (app.engine.config_mut().debug_flag) {
        printf("%d \r", 2);
    }
    ent_step_all(app);

    if (app.engine.world_mut().pass_time_flag ||
        ((!app.engine.world_mut().paused || (unit_battle_active(app.engine) && !app.hud.map_overlay_mode)) &&
         sim_elapsed_ticks(app.engine, app.engine.world_mut().sim_last_tick) > 90UL)) {
        app.engine.step_simulation();
    }

    if (!app.engine.config_mut().hud_dirty) {
        app.engine.config_mut().sub_err = 4;
        if (app.engine.config_mut().debug_flag) {
            printf("%d \r", 4);
        }
        render2d_tick_fx(app);

        app.engine.config_mut().sub_err = 6;
        if (app.engine.config_mut().debug_flag) {
            printf("%d \r", 6);
        }
        hud_step_build_queue(app);

        app.engine.config_mut().sub_err = 8;
        if (app.engine.config_mut().debug_flag) {
            printf("%d \r", 8);
        }
        if ((u8)app.engine.world_mut().events_dirty) {
            battle_offscreen_tick_events(app.engine);
        }
    }

    app.hud.in_tick_anim = 0;
}

/*
 * Clear sparkle highlight and reset the message bar timeout.
 */
void hud_reset_idle_fx(GameApp &app)
{
    hud_clear_sparkle(app);
    msg_reset_timer(app);
}

/*
 * Read a keystroke and dispatch global sound toggles and Alt+ debug keys.
 */
u16 input_wait_debug_key(GameApp &app)
{
    char buf[80];
    u16 key;

    key = app.plat.input.getkey();
    const Key k = to_key(key);

    if (k == Key::CtrlM) { /* Ctrl+M: toggle music */
        AudioEngine &audio = app.audio;
        if (audio.music_enabled() != 0U) {
            app.stop_audio();
        }
        audio.set_music_enabled(static_cast<u8>(!audio.music_enabled()));
    } else if (k == Key::CtrlS) { /* Ctrl+S: toggle SFX */
        AudioEngine &audio = app.audio;
        if (audio.sfx_enabled() != 0U) {
            app.stop_audio();
        }
        audio.set_sfx_enabled(static_cast<u8>(!audio.sfx_enabled()));
    } else if (app.hud.anim_enabled) {
        if (k == Key::AltQ) {
            app.engine.ai().debug_spawn(app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x);
        } else if (k == Key::AltR && !app.engine.world_mut().promo_reentry) {
            app.engine.world_mut().promo_reentry = 1;
            app.cursor.show(&app.hud.screen_rect);
            cutscene_show_promotion(app, 0, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",
                                 "Archduchess", 0);
            app.cursor.hide(&app.hud.screen_rect);
            app.engine.world_mut().promo_reentry = 0;
        } else if (k == Key::AltY) {
            combat_debug_petrify(app);
        } else if (k == Key::AltP && !app.engine.world_mut().promo_reentry) {
            app.engine.world_mut().promo_reentry = 1;
            app.cursor.show(&app.hud.screen_rect);
            app.engine.seasons().promote_castle((u8)app.engine.rand_range(2));
            app.cursor.hide(&app.hud.screen_rect);
            app.engine.world_mut().promo_reentry = 0;
        } else if (k == Key::AltS) {
            app.engine.world_mut().force_season_flag = 1;
        } else if (k == Key::AltD) {
            app.engine.config_mut().debug_flag = (u8)!app.engine.config_mut().debug_flag;
        } else if (k == Key::AltF) {
            combat_debug_add_gold(app, 10);
        } else if (k == Key::AltG) {
            app.engine.config_mut().debug_kill_player = 1;
        } else if (k == Key::AltH) {
            msg_show_vga(app, AssetStore::sprintf(buf, "The seed is %lx.", (unsigned long)app.engine.world_mut().world_seed));
        } else if (k == Key::AltJ) {
            inspector_debug_expand_all(app);
        } else if (k == Key::AltK) {
            app.engine.config_mut().debug_kill_enemy = 1;
        } else if (k == Key::AltL) {
            app.hud.debug_level_up++;
            msg_show_vga(app, 
                AssetStore::sprintf(buf,
                                   "Increase by %d levels.  Click on character for higher levels.",
                                   (int)app.hud.debug_level_up));
        } else if (k == Key::AltZ) {
            view_debug_reveal_map(app);
        } else if (k == Key::AltC) {
            combat_debug_spawn_all(app);
        } else if (k == Key::AltB) {
            combat_debug_add_gold(app, 1);
        } else if (k == Key::AltM) {
            packer_dump_lru_lists(app);
        }
    }

    return key;
}

/*
 * Main interactive wait loop: pumps animations on every tick and returns
 * a BIOS keycode, -1 on mouse click/drag, or 0 if g_hud_dirty was set.
 */
i16 input_poll_event(GameApp &app)
{
    u32 last_tick = 0xFFFFFFFFUL;
    u16 prev_y;
    u16 prev_x;
    u8 released = 0;
    u16 key;
    i16 mx, my;
    u8 btn;

    app.cursor.show(&app.hud.screen_rect);
    prev_y = app.cursor.view_y;
    prev_x = app.cursor.view_x;
    app.cursor.drag = 0;

    for (;;) {
        u32 now = app.plat.input.ticks();
        if (now != last_tick) {
            last_tick = now;
            hud_step_anim_tick(app);
            if (app.engine.config_mut().hud_dirty) {
                app.cursor.hide(&app.hud.screen_rect);
                hud_reset_idle_fx(app);
                return 0;
            }
        }

        if (app.plat.input.kbhit()) {
            app.engine.config_mut().sub_err = 0x3B;
            if (app.engine.config_mut().debug_flag) {
                printf("%d \r", 0x3B);
            }
            app.cursor.hide(&app.hud.screen_rect);
            hud_reset_idle_fx(app);
            key = input_wait_debug_key(app);
            while (app.plat.input.kbhit()) {
                key = input_wait_debug_key(app);
            }
            app.engine.config_mut().sub_err = 0x35;
            if (app.engine.config_mut().debug_flag) {
                printf("%d \r", 0x35);
            }
            return (i16)key;
        }

        mx = (i16)app.cursor.view_x;
        my = (i16)app.cursor.view_y;
        btn = app.cursor.poll(&mx, &my);
        app.cursor.view_x = (u16)mx;
        app.cursor.view_y = (u16)my;

        if (!btn) {
            released = 1;
        } else if (released || prev_x != app.cursor.view_x || prev_y != app.cursor.view_y) {
            if (!released) {
                app.cursor.drag = 1;
            }
            app.cursor.hide(&app.hud.screen_rect);
            app.cursor.pixel = app.screen_fb()[(i32)app.cursor.view_y * 320 + (i32)app.cursor.view_x];
            hud_reset_idle_fx(app);
            app.engine.config_mut().sub_err = 0x36;
            if (app.engine.config_mut().debug_flag) {
                printf("%d \r", 0x36);
            }
            return -1;
        }
        app.plat.input.idle();
    }
}

/*
 * Redraw one right-panel party slot's mini stance triangle and priority bar.
 */
void hud_update_party_slot(GameApp &app, i16 party)
{
    i16 base_y;
    i16 tx;
    i16 ty;

    if (app.engine.world_mut().party_exists[party] != -1) {
        base_y = HudState::kPartyBarY[party];
        sprite_blit_rle(app, app.assets.mini_tri_bg, (u16)((i32)base_y * 320 + 0x124), app.hud.vga_fb);
        tx = (i16)(hud_mini_tri_x(app, party) + 2);
        ty = hud_mini_tri_y(app, party);

        gfx_fill_tri_fast(0x12E, base_y, tx, ty, 0x126, (i16)(base_y + 8), app.hud.pal_hdr[0], app.hud.vga_fb);
        gfx_fill_tri_fast(0x12E, base_y, tx, ty, 0x136, (i16)(base_y + 8), app.hud.pal_hdr[1], app.hud.vga_fb);
        gfx_fill_tri_fast(tx, ty, 0x126, (i16)(base_y + 8), 0x136, (i16)(base_y + 8), app.hud.pal_hdr[2], app.hud.vga_fb);

        gfx_draw_line_raw(0x12E, base_y, tx, ty, app.hud.pal_hdr[3], app.hud.vga_fb);
        gfx_draw_line_raw(tx, ty, 0x136, (i16)(base_y + 8), app.hud.pal_hdr[4], app.hud.vga_fb);
        gfx_draw_line_raw(0x126, (i16)(base_y + 8), tx, ty, app.hud.pal_hdr[5], app.hud.vga_fb);
        gfx_fill_rect(tx, ty, tx, ty, 0x6C, app.hud.vga_fb);

        hud_draw_party_btn(app, (i16)app.hud.active_party, app.hud.vga_fb);
    }
}

/*
 * Clamp and render the active party's large Recruit/Train/Build stance triangle.
 */
void hud_set_stance(GameApp &app, i16 x, i16 y)
{
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > 0x38) x = 0x38;
    if (y > 0x1C) y = 0x1C;

    if (x >= 0x1D && x - 0x1C > y) {
        x = (i16)app.engine.world_mut().cur_stance.stance_x[app.hud.active_party];
        y = (i16)app.engine.world_mut().cur_stance.stance_y[app.hud.active_party];
    } else if (x < 0x1C && y < 0x1C - x) {
        x = (i16)app.engine.world_mut().cur_stance.stance_x[app.hud.active_party];
        y = (i16)app.engine.world_mut().cur_stance.stance_y[app.hud.active_party];
    }

    app.engine.world_mut().cur_stance.stance_x[app.hud.active_party] = (i8)x;
    app.engine.world_mut().cur_stance.stance_y[app.hud.active_party] = (i8)y;

    gfx_fill_tri_fast(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, app.hud.pal_hdr[0], app.hud.vga_fb);
    gfx_fill_tri_fast(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), 0x12B, 0x57, app.hud.pal_hdr[1], app.hud.vga_fb);
    gfx_fill_tri_fast((i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, 0x12B, 0x57, app.hud.pal_hdr[2], app.hud.vga_fb);

    gfx_draw_line_raw(0x10F, 0x3B, (i16)(x + 0xF3), (i16)(y + 0x3B), app.hud.pal_hdr[3], app.hud.vga_fb);
    gfx_draw_line_raw((i16)(x + 0xF3), (i16)(y + 0x3B), 0x12B, 0x57, app.hud.pal_hdr[4], app.hud.vga_fb);
    gfx_draw_line_raw((i16)(x + 0xF3), (i16)(y + 0x3B), 0xF3, 0x57, app.hud.pal_hdr[5], app.hud.vga_fb);
    gfx_fill_rect((i16)(x + 0xF3), (i16)(y + 0x3B), (i16)(x + 0xF3), (i16)(y + 0x3B), 0x6C, app.hud.vga_fb);

    hud_update_party_slot(app, (i16)app.hud.active_party);
    if (app.hud.vga_fb == app.screen_fb()) {
        app.plat.video.present();
    }
}

/*
 * Offscreen-render and blit the right-side control panel (compass or stance).
 */
void hud_redraw_panel(GameApp &app)
{
    char name_buf[44];
    u8 *buf;

    if (app.engine.config_mut().suppress_msgs) {
        return;
    }

    buf = (u8 *)app.assets.alloc(0xFA0FUL);
    app.hud.vga_fb = buf;

    sprite_blit_rle(app, app.assets.panel_bgs[2], 0x4826U, app.hud.vga_fb);

    if (app.hud.active_party == 5) {
        sprite_blit_rle(app, app.assets.portrait_sprites[app.hud.compass_dir], 0x4975U, app.hud.vga_fb);
        app.hud.text_x = 0xEA;
        app.hud.text_y = 0x62;
        font_draw_line(app, "Movement", app.assets.font, 0x13F, 0x0E);
    } else if (app.hud.active_party <= 4 && app.engine.world_mut().party_exists[app.hud.active_party] != -1) {
        sprite_blit_rle(app, app.assets.panel_bgs[1], 0x482AU, app.hud.vga_fb);

        app.hud.text_x = 0xE6;
        app.hud.text_y = 0x3E;
        font_draw_line(app, "Recruit", app.assets.font_2, 0x13F, 0x0E);

        app.hud.text_x = 0x11E;
        app.hud.text_y = 0x3E;
        font_draw_line(app, "Train", app.assets.font_2, 0x13F, 0x0E);

        app.hud.text_x = 0x104;
        app.hud.text_y = 0x5B;
        font_draw_line(app, "Build", app.assets.font_2, 0x13F, 0x0E);

        app.hud.text_x = 0xEA;
        app.hud.text_y = 0x62;
        font_draw_line(app, 
            build_menu_fit_text(name_buf,
                           app.engine.world_mut().regions[(u8)app.engine.world_mut().party_exists[app.hud.active_party]]->name,
                           app.assets.font, 0x54, 3),
            app.assets.font, 0x13F, 0x0E);

        hud_set_stance(app, (i16)app.engine.world_mut().cur_stance.stance_x[app.hud.active_party],
                         (i16)app.engine.world_mut().cur_stance.stance_y[app.hud.active_party]);
        hud_set_priority(app, (i16)app.engine.world_mut().cur_stance.priority[app.hud.active_party], app.hud.vga_fb);
    }

    gfx_blit_rect(0xE6, 0x39, 0x13A, 0x71, app.hud.vga_fb, app.screen_fb());
    app.plat.video.present_rect(0xE6, 0x39, 0x13A, 0x71);
    app.hud.vga_fb = app.screen_fb();
    app.assets.free(buf);
}

/* Debug dump of STRONG.DAT resident image stats (LRU removed in flat port). */
void packer_dump_lru_lists(GameApp &app)
{
    std::printf("DAT entries=%lu image=%lu B \r",
                static_cast<unsigned long>(app.assets.dat_entry_count()),
                static_cast<unsigned long>(app.assets.dat_image_size()));
    (void)input_wait_debug_key(app);
}

/* Updates the bottom message/action prompt based on cursor position
 * (View lord, Place pending lord, or Create baron/party member). */
void stronghold_update_nav_nodes(GameApp &app)
{
    char counts[2];
    char *name;
    i16 i;
    Region *reg;

    app.hud.overview_unlocked = 0;
    if (!app.engine.config_mut().suppress_nav_msg && !app.engine.config_mut().suppress_msgs) {
        memset(counts, 0, sizeof(counts));
        for (i = 0; i < (i16)app.engine.world_mut().region_count; i++) {
            reg = app.engine.world_mut().regions[i].get();
            if (reg->is_active != 0) {
                counts[reg->side]++;
                if (reg->castle_x == app.engine.world_mut().map_seed_y &&
                    reg->castle_y == app.engine.world_mut().map_seed_x) {
                    if (!app.engine.kingdom().can_toggle_view(app.engine.config())) {
                        return;
                    }
                    name = reg->name;
                    if (!app.engine.config_mut().suppress_msgs) {
                        msg_show_vga(app, app.assets.fmt_temp("View %s.", name));
                    }
                    stronghold_draw_action_btn(app);
                    return;
                }
            }
        }

        if (app.engine.world_mut().pending_place_reg != 0) {
            name = app.engine.world_mut().regions[app.engine.world_mut().pending_place_reg - 1]->name;
            if (app.engine.construction().can_place_stronghold()) {
                msg_show_vga(app, app.assets.fmt_temp("Place %s.", name));
            } else {
                msg_show_vga(app, app.assets.fmt_temp("View %s. (Cannot place)", name));
            }
            app.hud.overview_unlocked = 1;
            stronghold_draw_action_btn(app);
            return;
        }

        if (app.engine.world_mut().player_party_count < app.engine.world_mut().max_party_members) {
            if (!app.engine.config_mut().suppress_msgs) {
                if (app.engine.world_mut().player_party_count == 0) {
                    msg_show_vga(app, "Create baron or baroness.");
                } else {
                    msg_show_vga(app, "Create party member.");
                }
            }
            app.hud.overview_unlocked = 1;
            stronghold_draw_action_btn(app);
            return;
        }
    } else {
        app.engine.config_mut().suppress_nav_msg = 0;
    }

    stronghold_draw_msg_frame(app);
}

/*
 * Free cached HUD/card temporary buffers and reset cursor-drawn state.
 */
void hud_clear_card_bg(GameApp &app)
{
    if (app.hud.view_save_top != NULL) {
        app.assets.free(app.hud.view_save_top);
    }
    app.hud.view_save_top = NULL;

    if (app.hud.view_save_bot != NULL) {
        app.assets.free(app.hud.view_save_bot);
    }
    app.hud.view_save_bot = NULL;

    app.engine.config_mut().capitalize_buf[0] = '\0';

    app.assets.flush_temp_strings();
    app.engine.flush_temp_strings();

    if (app.hud.sparkle_save_buf != NULL) {
        app.assets.free(app.hud.sparkle_save_buf);
    }
    app.hud.sparkle_save_buf = NULL;

    app.cursor.reset_drawn();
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
 * Dispatch a mouse click/drag at (cursor.view_x, cursor.view_y).
 */
void input_handle_click(GameApp &app)
{
    i16 x = (i16)app.cursor.view_x;
    i16 y = (i16)app.cursor.view_y;
    i16 dir;
    i16 row;
    i16 rem;

    app.engine.config_mut().sub_err = 0x36;
    if (app.engine.config_mut().debug_flag) {
        printf("%d \r", 0x36);
    }

    /* Main viewport click */
    if (x >= VIEW_X_MIN && x <= VIEW_X_MAX && y >= VIEW_Y_MIN && y <= VIEW_Y_MAX && !app.cursor.drag) {
        if (!app.hud.map_overlay_mode) {
            if (!unit_card_click_entity(app, (i16)(x - VIEW_X_MIN), (i16)(y - VIEW_Y_MIN))) {
                build_menu_click_viewport(app, (i16)(x - VIEW_X_MIN), (i16)(y - VIEW_Y_MIN));
            }
        } else {
            render2d_click_overview(app, (i16)((x - VIEW_X_MIN) >> 1), (i16)(y - VIEW_Y_MIN), 0);
        }
        return;
    }

    /* View-toggle icon or minimap click while in map overlay */
    if (!app.cursor.drag &&
        ((x > 0xDE && x < 0xEE && y > 7 && y < 0x33) ||
         (app.hud.map_overlay_mode && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
          app.engine.kingdom().can_toggle_view(app.engine.config())))) {
        view_toggle(app);
        return;
    }

    /* Minimap click */
    if (!app.cursor.drag && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
        (!app.hud.map_overlay_mode || !app.engine.kingdom().can_toggle_view(app.engine.config()))) {
        minimap_click(app, (i16)((x - 0xEF) >> 1), (i16)(y - 7), 0);
        return;
    }

    /* Bottom-left main menu button */
    if (x >= 9 && x <= 0x18 && y >= 0xB5 && y <= 0xC4 && !app.cursor.drag) {
        orders_flush_cur_tile(app.engine);
        view_refresh_hud(app);
        return;
    }

    /* Overview / kingdom stats button */
    if (app.hud.overview_unlocked && x >= 10 && x <= 0x16 && y >= 0x9E && y <= 0xAA && !app.cursor.drag) {
        kingdom_overview(app);
        return;
    }

    /* Movement compass rose (when g_active_party == 5) */
    if (app.hud.active_party == 5 &&
        x > 0xF4 && y > 0x39 && x < 0x128 && y < 0x65 &&
        hud_is_gold_pixel(app.cursor.pixel)) {
        dir = 0;
        app.hud.party_mode = 1;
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
        view_scroll_map(app, dir, 0);
        hud_redraw_view(app);
        return;
    }

    /* Large stance triangle (when g_active_party <= 4) */
    if (app.hud.active_party <= 4 &&
        x >= 0xF3 && x <= 0x12B && y >= 0x3B && y <= 0x57 &&
        ((x <= 0x10F && y - 0x3B >= 0x10F - x) ||
         (x > 0x10F && y - 0x3B >= x - 0x10F))) {
        hud_set_stance(app, (i16)(x - 0xF3), (i16)(y - 0x3B));
        app.hud.party_mode = 1;
        hud_redraw_view(app);
        view_update_party_ui(app, app.hud.active_party);
        return;
    }

    /* Large priority slider bar */
    if (x >= 0xEA && x <= 0x13A && y >= 0x6D && y <= 0x6F && app.hud.active_party <= 4) {
        hud_set_priority(app, orders_px_to_priority(app.engine, (i16)(x - 0xEA), app.hud.active_party), app.screen_fb());
        orders_focus_party(app, app.hud.active_party, (app.hud.party_mode == 2) ? 0 : 1);
        app.hud.party_mode = 2;
        hud_redraw_view(app);
        return;
    }

    /* Right-column mini stance triangles & mini priority bars */
    if (x > 0x123 && x < 0x139 && y > 0x85 && y < 200) {
        rem = (i16)((y - 0x86) % 13);
        if (rem < 9 &&
            ((x <= 0x12E && 0x12E - x <= rem) ||
             (x > 0x12E && x - 0x12E <= rem))) {
            row = (i16)((y - 0x86) / 13);
            if (row < 5 && app.engine.world_mut().party_exists[row] != -1) {
                if (app.hud.active_party != (u8)row) {
                    app.hud.active_party = (u8)row;
                    app.hud.party_mode = 1;
                    hud_redraw_panel(app);
                    view_update_party_ui(app, app.hud.active_party);
                    hud_redraw_view(app);
                    return;
                }
                if (!app.hud.map_overlay_mode) {
                    app.hud.party_mode = 1;
                    hud_redraw_panel(app);
                    hud_redraw_view(app);
                    view_update_party_ui(app, app.hud.active_party);
                    return;
                }
                cmd_command_region(app, (u8)row);
                return;
            }
        }
        if (rem == 11) {
            row = (i16)((y - 0x86) / 13);
            if (app.engine.world_mut().party_exists[row] == -1) {
                return;
            }
            app.hud.active_party = (u8)row;
            app.hud.party_mode = 2;
            hud_redraw_panel(app);
            hud_redraw_view(app);
            orders_focus_party(app, app.hud.active_party, 1);
            return;
        }
    }

    /* Lord name list rows */
    if (x >= 0xEA && x <= 0x123 && y >= 0x86 && y <= 199) {
        row = (i16)((y - 0x86) / 13);
        rem = (i16)((y - 0x86) % 13);
        if (rem <= 8 && row < 5 && app.engine.world_mut().party_exists[row] != -1) {
            kingdom_click_lord_row(app, (u8)app.engine.world_mut().party_exists[row]);
            return;
        }
    }

    /* Compass-mode emblem button */
    if (x >= 0x125 && x <= 0x137 && y >= 0x72 && y <= 0x82 &&
        !app.cursor.drag && hud_is_gold_pixel(app.cursor.pixel)) {
        app.hud.active_party = 5;
        app.hud.party_mode = 1;
        hud_redraw_panel(app);
        hud_redraw_view(app);
        return;
    }

    /* Pause / Resume toggle button */
    if (!app.cursor.drag && x > 0xEA && x < 0x115 && y > 0x73 && y < 0x80) {
        menu_toggle_pause(app);
        hud_redraw_panel(app);
    }
}

/*
 * Non-blocking cutscene/wait input check: returns 1 (LMB/Enter), 2 (RMB/Esc), 0 (none).
 */
u8 input_check(GameApp &app)
{
    i16 mx = 0, my = 0;
    u16 btn = app.plat.input.mouse_poll(mx, my);
    u16 key;

    if (app.cursor.active != 0) {
        app.cursor.isr_update((i16)(mx << 1), my, 0);
    }
    app.plat.video.present();

    if (btn & 1U) {
        return 1;
    }
    if (btn & 2U) {
        return 2;
    }
    if (app.plat.input.kbhit()) {
        key = input_wait_debug_key(app);
        if (to_key(key) == Key::Esc) {
            return 2;
        }
        if (to_key(key) == Key::Enter) {
            return 1;
        }
    }
    app.poll_audio();
    return 0;
}

} // namespace stronghold
