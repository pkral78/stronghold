/*
 * hud_input.cpp: HudInputController — main input polling, party/stance panel,
 *                sparkle & build-queue tick, nav prompts, and click dispatch.
 */
#include <cstdio>
#include <cstring>

#include "hud_input_controller.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "endian.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/*
 * Draw a party slot's mini priority bar under its right-panel stance triangle.
 */
void HudInputController::draw_party_btn(i16 party, u8 *fb)
{
    u16 px;
    i16 y;

    if (party < 5 && ui_.engine().world().party_exists[party] != -1) {
        px = static_cast<u16>((static_cast<u16>(ui_.engine().orders().get_priority_px(static_cast<u8>(party))) * 23U) / 81U);
        y = static_cast<i16>(party * 13 + 0x91);
        if (px != 0) {
            gfx_fill_rect(0x124, y, static_cast<i16>(px + 0x123U), y, ui_.hud().pal_hdr[6], fb);
        }
        if (px < 22) {
            gfx_fill_rect(static_cast<i16>(px + 0x124U), y, 0x139, y, ui_.hud().pal_hdr[7], fb);
        }
    }
}

/*
 * Clamp and apply the active party's priority slider, redrawing both bars.
 */
void HudInputController::set_priority(i16 level, u8 *fb)
{
    u16 max_lvl;
    u16 px;

    if (active_party < 5) {
        if (fb == ui_.screen_fb()) {
            clear_sparkle();
        }
        max_lvl = ui_.engine().orders().get_max_priority(active_party);
        if (ui_.engine().construction().tile_region_owner(ui_.engine().world().map_seed_y,
                                                          ui_.engine().world().map_seed_x) < 0) {
            max_lvl = 0;
        }
        if (level < 0) {
            level = 0;
        } else if (static_cast<u16>(level) > max_lvl) {
            level = static_cast<i16>(max_lvl);
        }
        ui_.engine().world_mut().cur_stance.priority[active_party] = static_cast<u8>(level);

        px = static_cast<u16>(ui_.engine().orders().get_priority_px(active_party));
        if (px != 0) {
            gfx_fill_rect(0xEA, 0x6D, static_cast<i16>(px + 0xE9U), 0x6F, ui_.hud().pal_hdr[6], fb);
        }
        if (px < 80) {
            gfx_fill_rect(static_cast<i16>(px + 0xEAU), 0x6D, 0x139, 0x6F, ui_.hud().pal_hdr[7], fb);
        }
        draw_party_btn(static_cast<i16>(active_party), fb);
        if (fb == ui_.screen_fb()) {
            ui_.plat().video.present();
        }
    }
}

/*
 * Map a party's stance X coordinate to its mini-triangle screen X position.
 */
i16 HudInputController::mini_tri_x(i16 party)
{
    const WorldState &world = ui_.engine().world();
    i16 sy = static_cast<i16>((static_cast<i16>(world.cur_stance.stance_y[party]) * 18) / 57);
    i16 sx = static_cast<i16>((static_cast<i16>(world.cur_stance.stance_x[party]) * 18) / 57);

    if (sx >= 9 && sx - 8 > sy) {
        sx--;
    } else if (sx < 8 && sy < 8 - sx) {
        sx++;
    }
    return static_cast<i16>(sx + 0x124);
}

/*
 * Map a party's stance Y coordinate to its mini-triangle screen Y position.
 */
i16 HudInputController::mini_tri_y(i16 party)
{
    return static_cast<i16>(HudState::kPartyBarY[party] +
                            (static_cast<i16>(ui_.engine().world().cur_stance.stance_y[party]) * 18) / 57);
}

/*
 * Compute sparkle indicator position for a selected viewport slot.
 */
void HudInputController::calc_sparkle_pos()
{
    BattleScene &battle = ui_.engine().battle_mut();
    battle.sel_ent_x = static_cast<i16>(static_cast<i16>(battle.sel_slot) * 0x34 + 0x26);
    battle.sel_ent_y = static_cast<i16>(static_cast<i16>(ui_.hud().terrain_y[battle.sel_ent_x - 12]) - 15);
}

/*
 * Convert screen X (0..319) to stereo pan value (127..0).
 */
u16 HudInputController::x_to_pan(i16 x) noexcept
{
    return static_cast<u16>((static_cast<u16>(319 - x) * 128U) / 320U);
}

/*
 * Position and draw the active-control sparkle highlight and play its chime.
 */
void HudInputController::redraw_view()
{
    if (ui_.engine().config().suppress_msgs) {
        return;
    }

    BattleScene &battle = ui_.engine().battle_mut();
    const WorldState &world = ui_.engine().world();

    ui_.hud().sparkle_suppress = 0;
    ui_.dialogs().sparkle_tick = 0;
    ui_.hud().sparkle_frame = 1;

    ui_.dialogs().clear_sparkle_save_buf();

    if (party_mode == 1) {
        if (active_party == 5) {
            switch (ui_.view_input().compass_dir) {
                case 0: battle.sel_ent_x = 0x108; battle.sel_ent_y = 0x46; break;
                case 2: battle.sel_ent_x = 0x10C; battle.sel_ent_y = 0x49; break;
                case 4: battle.sel_ent_x = 0x108; battle.sel_ent_y = 0x4D; break;
                case 6: battle.sel_ent_x = 0x103; battle.sel_ent_y = 0x49; break;
            }
        } else if (active_party <= 4) {
            battle.sel_ent_x = static_cast<i16>(static_cast<i16>(world.cur_stance.stance_x[active_party]) + 0xED);
            battle.sel_ent_y = static_cast<i16>(static_cast<i16>(world.cur_stance.stance_y[active_party]) + 0x3B - 5);
        }
    } else if (party_mode == 2) {
        if (active_party == 5) {
            battle.sel_ent_x = 0x128;
            battle.sel_ent_y = 0x73;
        } else {
            battle.sel_ent_x = static_cast<i16>(static_cast<i16>(ui_.engine().orders().get_priority_px(active_party)) + 0xE4);
            battle.sel_ent_y = 0x68;
        }
    } else {
        if (active_party == 5) {
            battle.sel_ent_x = 0x128;
            battle.sel_ent_y = 0x73;
        } else if (active_party <= 4) {
            battle.sel_ent_x = static_cast<i16>(mini_tri_x(static_cast<i16>(active_party)) - 6);
            battle.sel_ent_y = static_cast<i16>(mini_tri_y(static_cast<i16>(active_party)) - 5);
        }
    }

    if (!ui_.hud().sparkle_suppress) {
        ui_.dialogs().set_sparkle_save_buf(ui_.renderer().blitter().capture_rle(
            ui_.screen_fb(),
            battle.sel_ent_x, battle.sel_ent_y,
            static_cast<i16>(battle.sel_ent_x + 13), static_cast<i16>(battle.sel_ent_y + 9)));
        ui_.renderer().blitter().blit_rle(
            ui_.assets().star_sparkle[0],
            static_cast<u16>(static_cast<i32>(battle.sel_ent_y) * 320 + battle.sel_ent_x), ui_.screen_fb());
        ui_.plat().video.present_rect(
            battle.sel_ent_x, battle.sel_ent_y,
            static_cast<i16>(battle.sel_ent_x + 13), static_cast<i16>(battle.sel_ent_y + 9));
    }

    if (!ui_.cursor().drag) {
        ui_.play_sfx(0, 1, x_to_pan(battle.sel_ent_x));
    }
}

/*
 * Advance the 4-frame sparkle highlight animation on the active HUD control.
 */
void HudInputController::tick_anim()
{
    RectBuf rect;

    if (ui_.hud().sparkle_suppress) {
        return;
    }
    if (ui_.dialogs().sparkle_save_buf() != nullptr) {
        ui_.dialogs().sparkle_tick++;
        if (ui_.dialogs().sparkle_tick > 2) {
            ui_.dialogs().sparkle_tick = 0;
            if (ui_.hud().sparkle_frame != 0 && ui_.hud().sparkle_frame < 5) {
                const BattleScene &battle = ui_.engine().battle();
                rect.x1 = battle.sel_ent_x;
                rect.y1 = battle.sel_ent_y;
                rect.x2 = static_cast<i16>(battle.sel_ent_x + rd_i16_le(ui_.dialogs().sparkle_save_buf() + 5) - 1);
                rect.y2 = static_cast<i16>(battle.sel_ent_y + rd_i16_le(ui_.dialogs().sparkle_save_buf() + 7) - 1);
                rect.fb = ui_.screen_fb();

                ui_.cursor().hide(&rect);
                ui_.renderer().blitter().blit_rle(
                    ui_.dialogs().sparkle_save_buf(),
                    static_cast<u16>(static_cast<i32>(battle.sel_ent_y) * 320 + battle.sel_ent_x), ui_.screen_fb());
                if (ui_.hud().sparkle_frame < 4) {
                    ui_.renderer().blitter().blit_rle(
                        ui_.assets().star_sparkle[ui_.hud().sparkle_frame],
                        static_cast<u16>(static_cast<i32>(battle.sel_ent_y) * 320 + battle.sel_ent_x), ui_.screen_fb());
                }
                ui_.cursor().show(&rect);
                ui_.hud().sparkle_frame++;
            }
        }
    }
}

/*
 * Restore the saved background beneath the sparkle highlight and free it.
 */
void HudInputController::clear_sparkle()
{
    if (ui_.hud().sparkle_frame != 0 && ui_.dialogs().sparkle_save_buf() != nullptr) {
        const BattleScene &battle = ui_.engine().battle();
        ui_.hud().sparkle_frame = 0;
        ui_.renderer().blitter().blit_rle(
            ui_.dialogs().sparkle_save_buf(),
            static_cast<u16>(static_cast<i32>(battle.sel_ent_y) * 320 + battle.sel_ent_x), ui_.screen_fb());
        ui_.plat().video.present_rect(
            battle.sel_ent_x, battle.sel_ent_y,
            static_cast<i16>(battle.sel_ent_x + 13), static_cast<i16>(battle.sel_ent_y + 9));
        ui_.dialogs().clear_sparkle_save_buf();
    }
}

/*
 * Advance active construction / timed tile-effect entries.
 */
void HudInputController::step_build_queue()
{
    WorldState &world = ui_.engine().world_mut();
    u8 need_sprites;
    u8 need_minimap;
    i16 ty;
    i16 tx;
    u16 i;
    BuildQueueEntry *q;

    if (ui_.engine().orders().elapsed_ticks(world.build_last_tick) < 2UL) {
        return;
    }

    world.build_last_tick = ui_.plat().input.ticks();
    need_minimap = 0;
    need_sprites = 0;

    for (i = 0; i < world.build_queue_count; i++) {
        q = &world.build_queue[i];
        q->timer++;
        if (q->timer > 20000U) {
            q->timer = 20;
        }

        if (q->state == 0) {
            if (static_cast<u16>(q->frame) + 1U < static_cast<u16>(q->max_frames) && q->timer > 19U) {
                q->timer = 0;
                q->frame++;
            }
        } else if (q->state == 1) {
            if (static_cast<u16>(q->frame) + 1U < static_cast<u16>(q->max_frames)) {
                if (q->timer > 19U) {
                    q->timer = 0;
                    q->frame++;
                }
            } else {
                q->state = 2;
                tx = q->x;
                ty = q->y;
                if (ui_.engine().construction().tile_in_view(tx, ty) && q->bldg_id != 0) {
                    ui_.play_music(0x50, 0);
                }
                if (ui_.engine().economy().reveal_tile(static_cast<u8>(tx), static_cast<u8>(ty))) {
                    need_minimap = 1;
                }
                if (!ui_.engine().construction().check_special(tx, ty, q->bldg_id, q->region_idx)) {
                    ui_.engine().construction().finish_build(tx, ty, q->bldg_id, q->region_idx);
                }
                q->timer = 0;
            }
        } else if (q->state == 2 && q->timer > 9U) {
            if (i + 1U < world.build_queue_count) {
                std::memmove(&world.build_queue[i], &world.build_queue[i + 1U],
                             static_cast<size_t>(world.build_queue_count - i - 1U) * sizeof(BuildQueueEntry));
                i--;
            }
            world.build_queue_count--;
            need_sprites = 1;
        }
    }

    if (need_sprites) {
        ui_.view_input().build_refresh_sprites();
    }
    if (need_minimap) {
        ui_.view_input().redraw_minimap();
    }
}

/*
 * Per-tick animation, entity step, simulation heartbeat, and build queue pump.
 */
void HudInputController::step_anim_tick()
{
    EngineConfig &cfg = ui_.engine().config_mut();
    const WorldState &world = ui_.engine().world();

    ui_.cursor().enabled = 1;
    in_tick_anim = 1;

    cfg.sub_err = 1;
    if (cfg.debug_flag) {
        std::printf("%d \r", 1);
    }
    tick_anim();

    cfg.sub_err = 2;
    if (cfg.debug_flag) {
        std::printf("%d \r", 2);
    }
    ui_.view_input().ent_step_all();

    if (world.pass_time_flag ||
        ((!world.paused || (ui_.engine().units().battle_active() && !ui_.hud().map_overlay_mode)) &&
         ui_.engine().orders().elapsed_ticks(world.sim_last_tick) > 90UL)) {
        ui_.engine().step_simulation();
    }

    if (!cfg.hud_dirty) {
        cfg.sub_err = 4;
        if (cfg.debug_flag) {
            std::printf("%d \r", 4);
        }
        ui_.view_input().tick_fx();

        cfg.sub_err = 6;
        if (cfg.debug_flag) {
            std::printf("%d \r", 6);
        }
        step_build_queue();

        cfg.sub_err = 8;
        if (cfg.debug_flag) {
            std::printf("%d \r", 8);
        }
        if (static_cast<u8>(world.events_dirty)) {
            ui_.engine().battle_sim().offscreen_tick_events();
        }
    }

    in_tick_anim = 0;
}

/*
 * Clear sparkle highlight and reset the message bar timeout.
 */
void HudInputController::reset_idle_fx()
{
    clear_sparkle();
    ui_.msg_wait().reset_timer();
}

/*
 * Read a keystroke and dispatch global sound toggles and Alt+ debug keys.
 */
u16 HudInputController::wait_debug_key()
{
    char buf[80];
    u16 key;

    key = ui_.plat().input.getkey();
    const Key k = to_key(key);

    if (k == Key::CtrlM) { /* Ctrl+M: toggle music */
        AudioEngine &audio = ui_.audio();
        if (audio.music_enabled() != 0U) {
            ui_.stop_audio();
        }
        audio.set_music_enabled(static_cast<u8>(!audio.music_enabled()));
    } else if (k == Key::CtrlS) { /* Ctrl+S: toggle SFX */
        AudioEngine &audio = ui_.audio();
        if (audio.sfx_enabled() != 0U) {
            ui_.stop_audio();
        }
        audio.set_sfx_enabled(static_cast<u8>(!audio.sfx_enabled()));
    } else if (anim_enabled) {
        WorldState &world = ui_.engine().world_mut();
        EngineConfig &cfg = ui_.engine().config_mut();
        if (k == Key::AltQ) {
            ui_.engine().ai().debug_spawn(world.map_seed_y, world.map_seed_x);
        } else if (k == Key::AltR && !world.promo_reentry) {
            world.promo_reentry = 1;
            ui_.cursor().show(&ui_.hud().screen_rect);
            ui_.cutscenes().show_promotion(0, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",
                                           "Archduchess", 0);
            ui_.cursor().hide(&ui_.hud().screen_rect);
            world.promo_reentry = 0;
        } else if (k == Key::AltY) {
            ui_.view_input().debug_petrify();
        } else if (k == Key::AltP && !world.promo_reentry) {
            world.promo_reentry = 1;
            ui_.cursor().show(&ui_.hud().screen_rect);
            ui_.engine().seasons().promote_castle(static_cast<u8>(ui_.engine().rand_range(2)));
            ui_.cursor().hide(&ui_.hud().screen_rect);
            world.promo_reentry = 0;
        } else if (k == Key::AltS) {
            world.force_season_flag = 1;
        } else if (k == Key::AltD) {
            cfg.debug_flag = static_cast<u8>(!cfg.debug_flag);
        } else if (k == Key::AltF) {
            ui_.view_input().debug_add_gold(10);
        } else if (k == Key::AltG) {
            cfg.debug_kill_player = 1;
        } else if (k == Key::AltH) {
            ui_.msg_wait().show_vga(AssetStore::sprintf(buf, "The seed is %lx.", static_cast<unsigned long>(world.world_seed)));
        } else if (k == Key::AltJ) {
            ui_.inspector().debug_expand_all();
        } else if (k == Key::AltK) {
            cfg.debug_kill_enemy = 1;
        } else if (k == Key::AltL) {
            ui_.unit_card().debug_level_up++;
            ui_.msg_wait().show_vga(
                AssetStore::sprintf(buf,
                                    "Increase by %d levels.  Click on character for higher levels.",
                                    static_cast<int>(ui_.unit_card().debug_level_up)));
        } else if (k == Key::AltZ) {
            ui_.view_input().debug_reveal_map();
        } else if (k == Key::AltC) {
            ui_.view_input().debug_spawn_all();
        } else if (k == Key::AltB) {
            ui_.view_input().debug_add_gold(1);
        } else if (k == Key::AltM) {
            dump_lru_lists();
        }
    }

    return key;
}

/*
 * Main interactive wait loop: pumps animations on every tick and returns
 * a BIOS keycode, -1 on mouse click/drag, or 0 if g_hud_dirty was set.
 */
i16 HudInputController::poll_event()
{
    EngineConfig &cfg = ui_.engine().config_mut();
    u32 last_tick = 0xFFFFFFFFUL;
    u16 prev_y;
    u16 prev_x;
    u8 released = 0;
    u16 key;
    i16 mx, my;
    u8 btn;

    ui_.cursor().show(&ui_.hud().screen_rect);
    prev_y = ui_.cursor().view_y;
    prev_x = ui_.cursor().view_x;
    ui_.cursor().drag = 0;

    for (;;) {
        u32 now = ui_.plat().input.ticks();
        if (now != last_tick) {
            last_tick = now;
            step_anim_tick();
            if (cfg.hud_dirty) {
                ui_.cursor().hide(&ui_.hud().screen_rect);
                reset_idle_fx();
                return 0;
            }
        }

        if (ui_.plat().input.kbhit()) {
            cfg.sub_err = 0x3B;
            if (cfg.debug_flag) {
                std::printf("%d \r", 0x3B);
            }
            ui_.cursor().hide(&ui_.hud().screen_rect);
            reset_idle_fx();
            key = wait_debug_key();
            while (ui_.plat().input.kbhit()) {
                key = wait_debug_key();
            }
            cfg.sub_err = 0x35;
            if (cfg.debug_flag) {
                std::printf("%d \r", 0x35);
            }
            return static_cast<i16>(key);
        }

        mx = static_cast<i16>(ui_.cursor().view_x);
        my = static_cast<i16>(ui_.cursor().view_y);
        btn = ui_.cursor().poll(&mx, &my);
        ui_.cursor().view_x = static_cast<u16>(mx);
        ui_.cursor().view_y = static_cast<u16>(my);

        if (!btn) {
            released = 1;
        } else if (released || prev_x != ui_.cursor().view_x || prev_y != ui_.cursor().view_y) {
            if (!released) {
                ui_.cursor().drag = 1;
            }
            ui_.cursor().hide(&ui_.hud().screen_rect);
            ui_.cursor().pixel = ui_.screen_fb()[static_cast<i32>(ui_.cursor().view_y) * 320 +
                                                 static_cast<i32>(ui_.cursor().view_x)];
            reset_idle_fx();
            cfg.sub_err = 0x36;
            if (cfg.debug_flag) {
                std::printf("%d \r", 0x36);
            }
            return -1;
        }
        ui_.plat().input.idle();
    }
}

/*
 * Redraw one right-panel party slot's mini stance triangle and priority bar.
 */
void HudInputController::update_party_slot(i16 party)
{
    i16 base_y;
    i16 tx;
    i16 ty;

    if (ui_.engine().world().party_exists[party] != -1) {
        base_y = HudState::kPartyBarY[party];
        ui_.renderer().blitter().blit_rle(ui_.assets().mini_tri_bg,
                                          static_cast<u16>(static_cast<i32>(base_y) * 320 + 0x124), ui_.hud().vga_fb);
        tx = static_cast<i16>(mini_tri_x(party) + 2);
        ty = mini_tri_y(party);

        gfx_fill_tri_fast(0x12E, base_y, tx, ty, 0x126, static_cast<i16>(base_y + 8), ui_.hud().pal_hdr[0], ui_.hud().vga_fb);
        gfx_fill_tri_fast(0x12E, base_y, tx, ty, 0x136, static_cast<i16>(base_y + 8), ui_.hud().pal_hdr[1], ui_.hud().vga_fb);
        gfx_fill_tri_fast(tx, ty, 0x126, static_cast<i16>(base_y + 8), 0x136, static_cast<i16>(base_y + 8), ui_.hud().pal_hdr[2], ui_.hud().vga_fb);

        gfx_draw_line_raw(0x12E, base_y, tx, ty, ui_.hud().pal_hdr[3], ui_.hud().vga_fb);
        gfx_draw_line_raw(tx, ty, 0x136, static_cast<i16>(base_y + 8), ui_.hud().pal_hdr[4], ui_.hud().vga_fb);
        gfx_draw_line_raw(0x126, static_cast<i16>(base_y + 8), tx, ty, ui_.hud().pal_hdr[5], ui_.hud().vga_fb);
        gfx_fill_rect(tx, ty, tx, ty, 0x6C, ui_.hud().vga_fb);

        draw_party_btn(static_cast<i16>(active_party), ui_.hud().vga_fb);
    }
}

/*
 * Clamp and render the active party's large Recruit/Train/Build stance triangle.
 */
void HudInputController::set_stance(i16 x, i16 y)
{
    WorldState &world = ui_.engine().world_mut();

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > 0x38) x = 0x38;
    if (y > 0x1C) y = 0x1C;

    if (x >= 0x1D && x - 0x1C > y) {
        x = static_cast<i16>(world.cur_stance.stance_x[active_party]);
        y = static_cast<i16>(world.cur_stance.stance_y[active_party]);
    } else if (x < 0x1C && y < 0x1C - x) {
        x = static_cast<i16>(world.cur_stance.stance_x[active_party]);
        y = static_cast<i16>(world.cur_stance.stance_y[active_party]);
    }

    world.cur_stance.stance_x[active_party] = static_cast<i8>(x);
    world.cur_stance.stance_y[active_party] = static_cast<i8>(y);

    gfx_fill_tri_fast(0x10F, 0x3B, static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), 0xF3, 0x57, ui_.hud().pal_hdr[0], ui_.hud().vga_fb);
    gfx_fill_tri_fast(0x10F, 0x3B, static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), 0x12B, 0x57, ui_.hud().pal_hdr[1], ui_.hud().vga_fb);
    gfx_fill_tri_fast(static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), 0xF3, 0x57, 0x12B, 0x57, ui_.hud().pal_hdr[2], ui_.hud().vga_fb);

    gfx_draw_line_raw(0x10F, 0x3B, static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), ui_.hud().pal_hdr[3], ui_.hud().vga_fb);
    gfx_draw_line_raw(static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), 0x12B, 0x57, ui_.hud().pal_hdr[4], ui_.hud().vga_fb);
    gfx_draw_line_raw(static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), 0xF3, 0x57, ui_.hud().pal_hdr[5], ui_.hud().vga_fb);
    gfx_fill_rect(static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), static_cast<i16>(x + 0xF3), static_cast<i16>(y + 0x3B), 0x6C, ui_.hud().vga_fb);

    update_party_slot(static_cast<i16>(active_party));
    if (ui_.hud().vga_fb == ui_.screen_fb()) {
        ui_.plat().video.present();
    }
}

/*
 * Offscreen-render and blit the right-side control panel (compass or stance).
 */
void HudInputController::redraw_panel()
{
    char name_buf[44];

    if (ui_.engine().config().suppress_msgs) {
        return;
    }

    const WorldState &world = ui_.engine().world();
    auto buf = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
    ui_.hud().vga_fb = buf.get();

    ui_.renderer().blitter().blit_rle(ui_.assets().panel_bgs[2], 0x4826U, ui_.hud().vga_fb);

    if (active_party == 5) {
        ui_.renderer().blitter().blit_rle(ui_.assets().portrait_sprites[ui_.view_input().compass_dir], 0x4975U, ui_.hud().vga_fb);
        ui_.hud().text_x = 0xEA;
        ui_.hud().text_y = 0x62;
        ui_.renderer().font().draw_line("Movement", ui_.assets().font, 0x13F, 0x0E);
    } else if (active_party <= 4 && world.party_exists[active_party] != -1) {
        ui_.renderer().blitter().blit_rle(ui_.assets().panel_bgs[1], 0x482AU, ui_.hud().vga_fb);

        ui_.hud().text_x = 0xE6;
        ui_.hud().text_y = 0x3E;
        ui_.renderer().font().draw_line("Recruit", ui_.assets().font_2, 0x13F, 0x0E);

        ui_.hud().text_x = 0x11E;
        ui_.hud().text_y = 0x3E;
        ui_.renderer().font().draw_line("Train", ui_.assets().font_2, 0x13F, 0x0E);

        ui_.hud().text_x = 0x104;
        ui_.hud().text_y = 0x5B;
        ui_.renderer().font().draw_line("Build", ui_.assets().font_2, 0x13F, 0x0E);

        ui_.hud().text_x = 0xEA;
        ui_.hud().text_y = 0x62;
        ui_.renderer().font().draw_line(
            BuildMenu::fit_text(name_buf,
                                world.regions[static_cast<u8>(world.party_exists[active_party])]->name,
                                ui_.assets().font, 0x54, 3),
            ui_.assets().font, 0x13F, 0x0E);

        set_stance(static_cast<i16>(world.cur_stance.stance_x[active_party]),
                   static_cast<i16>(world.cur_stance.stance_y[active_party]));
        set_priority(static_cast<i16>(world.cur_stance.priority[active_party]), ui_.hud().vga_fb);
    }

    gfx_blit_rect(0xE6, 0x39, 0x13A, 0x71, ui_.hud().vga_fb, ui_.screen_fb());
    ui_.plat().video.present_rect(0xE6, 0x39, 0x13A, 0x71);
    ui_.hud().vga_fb = ui_.screen_fb();
}

/* Debug dump of STRONG.DAT resident image stats (LRU removed in flat port). */
void HudInputController::dump_lru_lists()
{
    std::printf("DAT entries=%lu image=%lu B \r",
                static_cast<unsigned long>(ui_.assets().dat_entry_count()),
                static_cast<unsigned long>(ui_.assets().dat_image_size()));
    (void)wait_debug_key();
}

/* Updates the bottom message/action prompt based on cursor position
 * (View lord, Place pending lord, or Create baron/party member). */
void HudInputController::update_nav_nodes()
{
    const WorldState &world = ui_.engine().world();
    EngineConfig &cfg = ui_.engine().config_mut();
    char counts[2];
    const char *name;
    i16 i;

    ui_.hud().overview_unlocked = 0;
    if (!cfg.suppress_nav_msg && !cfg.suppress_msgs) {
        std::memset(counts, 0, sizeof(counts));
        for (i = 0; i < static_cast<i16>(world.region_count); i++) {
            const Region *reg = world.regions[i].get();
            if (reg->is_active != 0) {
                counts[reg->side]++;
                if (reg->castle_x == world.map_seed_y &&
                    reg->castle_y == world.map_seed_x) {
                    if (!ui_.engine().kingdom().can_toggle_view(ui_.engine().config())) {
                        return;
                    }
                    name = reg->name;
                    if (!cfg.suppress_msgs) {
                        ui_.msg_wait().show_vga(ui_.assets().fmt_temp("View %s.", name));
                    }
                    ui_.renderer().hud().draw_action_btn();
                    return;
                }
            }
        }

        if (world.pending_place_reg != 0) {
            name = world.regions[world.pending_place_reg - 1]->name;
            if (ui_.engine().construction().can_place_stronghold()) {
                ui_.msg_wait().show_vga(ui_.assets().fmt_temp("Place %s.", name));
            } else {
                ui_.msg_wait().show_vga(ui_.assets().fmt_temp("View %s. (Cannot place)", name));
            }
            ui_.hud().overview_unlocked = 1;
            ui_.renderer().hud().draw_action_btn();
            return;
        }

        if (world.player_party_count < world.max_party_members) {
            if (!cfg.suppress_msgs) {
                if (world.player_party_count == 0) {
                    ui_.msg_wait().show_vga("Create baron or baroness.");
                } else {
                    ui_.msg_wait().show_vga("Create party member.");
                }
            }
            ui_.hud().overview_unlocked = 1;
            ui_.renderer().hud().draw_action_btn();
            return;
        }
    } else {
        cfg.suppress_nav_msg = 0;
    }

    ui_.renderer().hud().draw_msg_frame();
}

/*
 * Free cached HUD/card temporary buffers and reset cursor-drawn state.
 */
void HudInputController::clear_card_bg()
{
    ui_.hud().view_save_top.reset();
    ui_.hud().view_save_bot.reset();

    ui_.engine().config_mut().capitalize_buf[0] = '\0';

    ui_.assets().flush_temp_strings();
    ui_.engine().flush_temp_strings();

    ui_.dialogs().clear_sparkle_save_buf();

    ui_.cursor().reset_drawn();
}

/*
 * Return 1 if palette index col is one of the 12 interactive gold emblem colors.
 */
i16 HudInputController::is_gold_pixel(u8 col) noexcept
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
void HudInputController::handle_click()
{
    const WorldState &world = ui_.engine().world();
    i16 x = static_cast<i16>(ui_.cursor().view_x);
    i16 y = static_cast<i16>(ui_.cursor().view_y);
    i16 dir;
    i16 row;
    i16 rem;

    ui_.engine().config_mut().sub_err = 0x36;
    if (ui_.engine().config().debug_flag) {
        std::printf("%d \r", 0x36);
    }

    /* Main viewport click */
    if (x >= VIEW_X_MIN && x <= VIEW_X_MAX && y >= VIEW_Y_MIN && y <= VIEW_Y_MAX && !ui_.cursor().drag) {
        if (!ui_.hud().map_overlay_mode) {
            if (!ui_.unit_card().click_entity(static_cast<i16>(x - VIEW_X_MIN), static_cast<i16>(y - VIEW_Y_MIN))) {
                ui_.build_menu().click_viewport(static_cast<i16>(x - VIEW_X_MIN), static_cast<i16>(y - VIEW_Y_MIN));
            }
        } else {
            ui_.view_input().click_overview(static_cast<i16>((x - VIEW_X_MIN) >> 1), static_cast<i16>(y - VIEW_Y_MIN), 0);
        }
        return;
    }

    /* View-toggle icon or minimap click while in map overlay */
    if (!ui_.cursor().drag &&
        ((x > 0xDE && x < 0xEE && y > 7 && y < 0x33) ||
         (ui_.hud().map_overlay_mode && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
          ui_.engine().kingdom().can_toggle_view(ui_.engine().config())))) {
        ui_.view_input().toggle_view();
        return;
    }

    /* Minimap click */
    if (!ui_.cursor().drag && x > 0xEE && x < 0x135 && y > 6 && y < 0x37 &&
        (!ui_.hud().map_overlay_mode || !ui_.engine().kingdom().can_toggle_view(ui_.engine().config()))) {
        ui_.view_input().minimap_click(static_cast<i16>((x - 0xEF) >> 1), static_cast<i16>(y - 7), 0);
        return;
    }

    /* Bottom-left main menu button */
    if (x >= 9 && x <= 0x18 && y >= 0xB5 && y <= 0xC4 && !ui_.cursor().drag) {
        ui_.engine().orders().flush_cur_tile();
        ui_.view_input().refresh_hud();
        return;
    }

    /* Overview / kingdom stats button */
    if (ui_.hud().overview_unlocked && x >= 10 && x <= 0x16 && y >= 0x9E && y <= 0xAA && !ui_.cursor().drag) {
        ui_.kingdom().overview();
        return;
    }

    /* Movement compass rose (when active_party == 5) */
    if (active_party == 5 &&
        x > 0xF4 && y > 0x39 && x < 0x128 && y < 0x65 &&
        is_gold_pixel(ui_.cursor().pixel)) {
        dir = 0;
        party_mode = 1;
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
        ui_.view_input().scroll_map(dir, 0);
        redraw_view();
        return;
    }

    /* Large stance triangle (when active_party <= 4) */
    if (active_party <= 4 &&
        x >= 0xF3 && x <= 0x12B && y >= 0x3B && y <= 0x57 &&
        ((x <= 0x10F && y - 0x3B >= 0x10F - x) ||
         (x > 0x10F && y - 0x3B >= x - 0x10F))) {
        set_stance(static_cast<i16>(x - 0xF3), static_cast<i16>(y - 0x3B));
        party_mode = 1;
        redraw_view();
        ui_.view_input().update_party_ui(active_party);
        return;
    }

    /* Large priority slider bar */
    if (x >= 0xEA && x <= 0x13A && y >= 0x6D && y <= 0x6F && active_party <= 4) {
        set_priority(ui_.engine().orders().px_to_priority(static_cast<i16>(x - 0xEA), active_party), ui_.screen_fb());
        ui_.view_input().focus_party(active_party, (party_mode == 2) ? 0 : 1);
        party_mode = 2;
        redraw_view();
        return;
    }

    /* Right-column mini stance triangles & mini priority bars */
    if (x > 0x123 && x < 0x139 && y > 0x85 && y < 200) {
        rem = static_cast<i16>((y - 0x86) % 13);
        if (rem < 9 &&
            ((x <= 0x12E && 0x12E - x <= rem) ||
             (x > 0x12E && x - 0x12E <= rem))) {
            row = static_cast<i16>((y - 0x86) / 13);
            if (row < 5 && world.party_exists[row] != -1) {
                if (active_party != static_cast<u8>(row)) {
                    active_party = static_cast<u8>(row);
                    party_mode = 1;
                    redraw_panel();
                    ui_.view_input().update_party_ui(active_party);
                    redraw_view();
                    return;
                }
                if (!ui_.hud().map_overlay_mode) {
                    party_mode = 1;
                    redraw_panel();
                    redraw_view();
                    ui_.view_input().update_party_ui(active_party);
                    return;
                }
                ui_.commands().command_region(static_cast<u8>(row));
                return;
            }
        }
        if (rem == 11) {
            row = static_cast<i16>((y - 0x86) / 13);
            if (world.party_exists[row] == -1) {
                return;
            }
            active_party = static_cast<u8>(row);
            party_mode = 2;
            redraw_panel();
            redraw_view();
            ui_.view_input().focus_party(active_party, 1);
            return;
        }
    }

    /* Lord name list rows */
    if (x >= 0xEA && x <= 0x123 && y >= 0x86 && y <= 199) {
        row = static_cast<i16>((y - 0x86) / 13);
        rem = static_cast<i16>((y - 0x86) % 13);
        if (rem <= 8 && row < 5 && world.party_exists[row] != -1) {
            ui_.kingdom().click_lord_row(static_cast<u8>(world.party_exists[row]));
            return;
        }
    }

    /* Compass-mode emblem button */
    if (x >= 0x125 && x <= 0x137 && y >= 0x72 && y <= 0x82 &&
        !ui_.cursor().drag && is_gold_pixel(ui_.cursor().pixel)) {
        active_party = 5;
        party_mode = 1;
        redraw_panel();
        redraw_view();
        return;
    }

    /* Pause / Resume toggle button */
    if (!ui_.cursor().drag && x > 0xEA && x < 0x115 && y > 0x73 && y < 0x80) {
        ui_.menu().toggle_pause();
        redraw_panel();
    }
}

/*
 * Non-blocking cutscene/wait input check: returns 1 (LMB/Enter), 2 (RMB/Esc), 0 (none).
 */
u8 HudInputController::check_input()
{
    i16 mx = 0, my = 0;
    u16 btn = ui_.plat().input.mouse_poll(mx, my);
    u16 key;

    if (ui_.cursor().active != 0) {
        ui_.cursor().isr_update(static_cast<i16>(mx << 1), my, 0);
    }
    ui_.plat().video.present();

    if (btn & 1U) {
        return 1;
    }
    if (btn & 2U) {
        return 2;
    }
    if (ui_.plat().input.kbhit()) {
        key = wait_debug_key();
        if (to_key(key) == Key::Esc) {
            return 2;
        }
        if (to_key(key) == Key::Enter) {
            return 1;
        }
    }
    ui_.poll_audio();
    return 0;
}

} // namespace stronghold
