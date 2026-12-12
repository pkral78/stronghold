/*
 * cutscene_player.cpp: Interactive VGA palette cross-fades & 5-layer parallax
 *                      promotion/victory/defeat cutscene player (split out of
 *                      cutscene_fade.cpp).
 */
#include <cstdio>
#include <cstring>

#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"

namespace stronghold {

/* Draw centered banner text line (with optional shorter fallback string) */
void cutscene_draw_banner_line(GameApp &app, const char *text, const char *short_text, u8 line, u8 color)
{
    app.hud.msg_active = 1U;
    app.hud.vga_fb = app.screen_fb();
    if (!app.engine.config_mut().suppress_msgs) {
        app.hud.text_x = 0U;
        app.hud.text_y = static_cast<u16>(static_cast<u16>(line) * 11U + 152U);
        i16 w = font_measure_str(text, static_cast<u8 *>(app.assets.font));
        if (short_text == nullptr || w < 320) {
            app.hud.text_x = static_cast<u16>(app.hud.text_x + (static_cast<u16>(320 - w) >> 1));
        } else {
            text = short_text;
            w = font_measure_str(short_text, static_cast<u8 *>(app.assets.font));
            if (w < 320) {
                app.hud.text_x = static_cast<u16>(app.hud.text_x + (static_cast<u16>(320 - w) >> 1));
            }
        }
        app.hud.font_mode = 1U;
        font_draw_clipped(app, text, app.assets.font, 319, color);
        app.hud.font_mode = 0U;
        app.plat.video.present();
    } else {
        intro_draw_subtitle_alt(app, text, line);
    }
}

/* Fade VGA palette down from pal to black over 11 timer ticks */
void fade_out_palette(GameApp &app, u8 *pal)
{
    u32 tick = app.plat.input.ticks();
    for (i16 step = 10; step >= 0; step--) {
        palette_apply_fade_step(app.plat.video, pal, static_cast<u16>(step), 10U);
        while (app.plat.input.ticks() == tick) {
            app.plat.input.idle();
        }
        tick = app.plat.input.ticks();
    }
}

/* Fade VGA palette up from black to pal over 11 timer ticks */
void fade_in_palette(GameApp &app, u8 *pal)
{
    u32 tick = app.plat.input.ticks();
    for (u16 step = 0U; step <= 10U; step++) {
        palette_apply_fade_step(app.plat.video, pal, step, 10U);
        while (app.plat.input.ticks() == tick) {
            app.plat.input.idle();
        }
        tick = app.plat.input.ticks();
    }
}

/* Load cutscene palette and merge shared banner/button palette tail */
u8 *cutscene_load_scene_pal(GameApp &app, u8 scene)
{
    return cutscene_load_scene_pal(app.assets, scene);
}

/* Fade the active seasonal game palette out (dir==0) or in (dir!=0) */
void fade_game_palette(GameApp &app, i16 dir)
{
    u8 pal[768];
    void *raw_pal = app.assets.load(app.assets.pal_entry);
    app.renderer.unpack_season_palette(raw_pal, pal);
    if (static_cast<char>(dir) == 0) {
        fade_out_palette(app, pal);
    } else {
        fade_in_palette(app, pal);
    }
}

/* Composite 5-layer parallax panorama into rect->fb and copy to screen */
void cutscene_draw_parallax(GameApp &app, u8 scene, i16 scroll_x, RectBuf *rect)
{
    cutscene_render_parallax(app.assets, app.plat.video, scene, scroll_x, rect);
}

/* Drain keyboard buffer and wait until all mouse buttons are released */
void cutscene_flush_input(GameApp &app)
{
    u8 had_key;

    do {
        had_key = static_cast<u8>(app.plat.input.kbhit() ? 1 : 0);
        if (had_key != 0U) {
            (void)input_wait_debug_key(app);
        }
        app.plat.input.idle();
    } while (app.cursor.read_buttons() != 0 || had_key != 0U);
    app.cursor.wait_aborted = 0U;
    app.cursor.mbtn_flag = 0U;
}

/* Run scrolling promotion/victory/defeat cutscene banner */
u8 cutscene_show_promotion(GameApp &app, i16 scene_arg, const char *lord_name, const char *title, u8 mode)
{
    const char *lines[15] = {
        "On this day it was declared to all the Realms",
        "that %s shall henceforth hold the rank of",
        "%s, in recognition of valor on the field of battle.",
        "%s, in recognition for city management.",
        "Your desire to destroy him and",
        "gain revenge inspires you to new heights",
        "You will be promoted to ever-greater ranks",
        "of nobility. You will truly be the master",
        "of your...",
        "Your desire to destroy him and gain revenge",
        "inspired you to seek a life of glory and",
        "adventure.",
        "%s stronghold destroyed",
        "Congratulations, you have achieved your objective.",
        "of adventure and glory."
    };
    const char *short_lines[4] = {
        "",
        "that %s shall hold the rank of",
        "%s, for valor in battle.",
        "%s, for city management."
    };
    RectBuf view_rect = { 0, 0, 319, 143, app.screen_fb() };
    char buf2[256];
    char buf1[256];

    const u8 scene = static_cast<u8>(scene_arg);
    u8 aborted = 0U;
    app.stop_audio();
    cutscene_flush_input(app);
    hud_clear_card_bg(app);
    app.cursor.enabled = 0U;

    void *off_raw = app.assets.alloc(0xFA0FUL);
    view_rect.fb = static_cast<u8 *>(off_raw);

    if (!app.engine.config_mut().suppress_msgs) {
        fade_game_palette(app, 0);
    }
    app.cursor.busy = 1U;
    gfx_fill_rect(0, 0, 319, 199, 0xECU, app.screen_fb());
    sprite_blit_rle(app, app.assets.scene_sprites[6], 0xB400U, app.screen_fb());

    const i8 step = (scene == 2U) ? 2 : -2;
    if (scene == 4U) {
        sprite_blit_rle(app, app.assets.title_screens[1], 0U, app.screen_fb());
        app.plat.video.present();
    } else if (step < 0) {
        cutscene_draw_parallax(app, scene, 0xEF, &view_rect);
    } else {
        cutscene_draw_parallax(app, scene, 0, &view_rect);
    }

    u8 *pal = cutscene_load_scene_pal(app, scene);
    i8 midi_track = 0x2D;
    if (mode == 4U) {
        midi_track = 0x44;
    } else if (mode == 0U || mode == 6U) {
        midi_track = 0x21;
    }
    app.audio.set_midi_loop_track(midi_track);
    app.play_music(static_cast<u8>(midi_track), 0);
    fade_in_palette(app, pal);

    if (mode == 2U) {
        cutscene_draw_banner_line(app, lines[4], lines[4], 0, 0xF2U);
        cutscene_draw_banner_line(app, lines[5], lines[5], 1, 0xF2U);
        cutscene_draw_banner_line(app, lines[14], lines[5], 2, 0xF2U);
    } else if (mode == 3U) {
        cutscene_draw_banner_line(app, lines[6], lines[6], 0, 0xF2U);
        cutscene_draw_banner_line(app, lines[7], lines[7], 1, 0xF2U);
        cutscene_draw_banner_line(app, lines[8], lines[8], 2, 0xF2U);
    } else if (mode == 4U || mode == 6U) {
        unit_format_lord_name(buf2, lord_name);
        cutscene_draw_banner_line(app, AssetStore::sprintf(buf1, lines[12], buf2), nullptr, 1, 0xF2U);
    } else if (mode == 5U) {
        unit_format_lord_name(buf2, lord_name);
        cutscene_draw_banner_line(app, AssetStore::sprintf(buf1, lines[12], buf2), nullptr, 0, 0xF2U);
        cutscene_draw_banner_line(app, lines[13], nullptr, 1, 0xF2U);
    } else {
        cutscene_draw_banner_line(app, lines[0], lines[0], 0, 0xF2U);
        cutscene_draw_banner_line(app,
            AssetStore::sprintf(buf1, lines[1], lord_name),
            AssetStore::sprintf(buf2, short_lines[1], lord_name),
            1, 0xF2U);
        cutscene_draw_banner_line(app,
            AssetStore::sprintf(buf1, lines[2 + mode], title),
            AssetStore::sprintf(buf2, short_lines[2 + mode], title),
            2, 0xF2U);
    }

    cutscene_flush_input(app);
    app.cursor.clear_buttons();
    u32 tick = app.plat.input.ticks();

    if (scene == 4U) {
        if (wait_ticks(app, 180UL) > 1U) {
            aborted = 2U;
        }
    } else {
        i16 scroll_x = (step < 0) ? 0xEE : 1;
        u8 frames_left = 119U;
        while (frames_left-- != 0U) {
            if (scroll_x == 100 && mode == 2U) {
                sprite_blit_rle(app, app.assets.scene_sprites[6], 0xB400U, app.screen_fb());
                cutscene_draw_banner_line(app, lines[9], lines[9], 0, 0xF2U);
                cutscene_draw_banner_line(app, lines[10], lines[10], 1, 0xF2U);
                cutscene_draw_banner_line(app, lines[11], lines[11], 2, 0xF2U);
            }
            cutscene_draw_parallax(app, scene, scroll_x, &view_rect);
            if (app.plat.input.kbhit()) {
                const u16 key = input_wait_debug_key(app);
                if (to_key(key) == Key::Esc) {
                    aborted = 2U;
                    break;
                }
                if (to_key(key) == Key::Enter) {
                    break;
                }
            }
            if (app.cursor.read_buttons() != 0) {
                break;
            }
            if (app.cursor.wait_aborted != 0U) {
                aborted = 2U;
                break;
            }
            do {
                app.poll_audio();
                app.plat.input.idle();
            } while (app.plat.input.ticks() == tick);
            tick = app.plat.input.ticks();
            scroll_x = static_cast<i16>(scroll_x + step);
        }

        if (step <= 0) {
            cutscene_draw_parallax(app, scene, 0, &view_rect);
        } else {
            cutscene_draw_parallax(app, scene, 0xEF, &view_rect);
        }
        cutscene_flush_input(app);
        app.cursor.wait_aborted = 0U;

        if (mode == 2U || mode == 3U) {
            app.hud.msg_start_tick = app.plat.input.ticks();
            if (aborted == 0U) {
                aborted = wait_ticks(app, 72UL);
            }
        } else {
            i16 mx = 0, my = 0;
            sprite_blit_rle(app, app.assets.scene_sprites[5], 0xE908U, app.screen_fb());
            app.cursor.drawn = 0U;
            app.cursor.show(&app.hud.screen_rect);
            app.plat.video.present();
            for (;;) {
                app.poll_audio();
                if (app.cursor.poll(&mx, &my) != 0 &&
                    mx > 135 && my > 185 && mx < 214 && my < 198) {
                    break;
                }
                if (app.cursor.wait_aborted != 0U) {
                    aborted = 2U;
                    break;
                }
                if (app.plat.input.kbhit()) {
                    const u16 key = input_wait_debug_key(app);
                    if (to_key(key) == Key::Esc) {
                        aborted = 2U;
                        break;
                    }
                    if (to_key(key) == Key::Enter) {
                        break;
                    }
                }
                app.plat.input.idle();
            }
        }
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.cursor.reset_drawn();
    app.assets.free(off_raw);
    pal = cutscene_load_scene_pal(app, scene);
    fade_out_palette(app, pal);
    app.stop_audio();
    app.audio.set_midi_loop_track(-1);
    app_draw_backdrop(app);
    if (!app.engine.config_mut().suppress_msgs) {
        fade_game_palette(app, 1);
    }
    menu_redraw_world(app);
    view_redraw_all(app);
    app.cursor.show(&app.hud.screen_rect);
    return aborted;
}

} // namespace stronghold
