/*
 * cutscene_player.cpp: CutscenePlayer — interactive VGA palette cross-fades &
 *                      5-layer parallax promotion/victory/defeat cutscene player.
 */
#include <cstdio>
#include <cstring>

#include "cutscene_player.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/* Draw centered banner text line (with optional shorter fallback string) */
void CutscenePlayer::draw_banner_line(const char *text, const char *short_text, u8 line, u8 color)
{
    ui_.hud().msg_active = 1U;
    ui_.hud().vga_fb = ui_.screen_fb();
    if (!ui_.engine().config().suppress_msgs) {
        ui_.hud().text_x = 0U;
        ui_.hud().text_y = static_cast<u16>(static_cast<u16>(line) * 11U + 152U);
        i16 w = FontRenderer::measure_str(text, ui_.assets().font);
        if (short_text == nullptr || w < 320) {
            ui_.hud().text_x = static_cast<u16>(ui_.hud().text_x + (static_cast<u16>(320 - w) >> 1));
        } else {
            text = short_text;
            w = FontRenderer::measure_str(short_text, ui_.assets().font);
            if (w < 320) {
                ui_.hud().text_x = static_cast<u16>(ui_.hud().text_x + (static_cast<u16>(320 - w) >> 1));
            }
        }
        ui_.hud().font_mode = 1U;
        ui_.renderer().font().draw_clipped(text, ui_.assets().font, 319, color);
        ui_.hud().font_mode = 0U;
        ui_.plat().video.present();
    } else {
        intro_draw_subtitle_alt(ui_.legacy_app(), text, line);
    }
}

/* Fade VGA palette down from pal to black over 11 timer ticks */
void CutscenePlayer::fade_out_palette(u8 *pal)
{
    u32 tick = ui_.plat().input.ticks();
    for (i16 step = 10; step >= 0; step--) {
        ui_.renderer().palette().apply_fade_step(pal, static_cast<u16>(step), 10U);
        while (ui_.plat().input.ticks() == tick) {
            ui_.plat().input.idle();
        }
        tick = ui_.plat().input.ticks();
    }
}

/* Fade VGA palette up from black to pal over 11 timer ticks */
void CutscenePlayer::fade_in_palette(u8 *pal)
{
    u32 tick = ui_.plat().input.ticks();
    for (u16 step = 0U; step <= 10U; step++) {
        ui_.renderer().palette().apply_fade_step(pal, step, 10U);
        while (ui_.plat().input.ticks() == tick) {
            ui_.plat().input.idle();
        }
        tick = ui_.plat().input.ticks();
    }
}

/* Fade the active seasonal game palette out (dir==0) or in (dir!=0) */
void CutscenePlayer::fade_game_palette(i16 dir)
{
    u8 pal[768];
    void *raw_pal = ui_.assets().load(ui_.assets().pal_entry);
    ui_.renderer().palette().unpack_season_palette(raw_pal, pal);
    if (static_cast<char>(dir) == 0) {
        fade_out_palette(pal);
    } else {
        fade_in_palette(pal);
    }
}

/* Composite 5-layer parallax panorama into rect->fb and copy to screen */
void CutscenePlayer::draw_parallax(u8 scene, i16 scroll_x, RectBuf *rect)
{
    ui_.renderer().palette().render_parallax(scene, scroll_x, rect);
}

/* Drain keyboard buffer and wait until all mouse buttons are released */
void CutscenePlayer::flush_input()
{
    u8 had_key;

    do {
        had_key = static_cast<u8>(ui_.plat().input.kbhit() ? 1 : 0);
        if (had_key != 0U) {
            (void)input_wait_debug_key(ui_.legacy_app());
        }
        ui_.plat().input.idle();
    } while (ui_.cursor().read_buttons() != 0 || had_key != 0U);
    ui_.cursor().wait_aborted = 0U;
    ui_.cursor().mbtn_flag = 0U;
}

/* Run scrolling promotion/victory/defeat cutscene banner */
u8 CutscenePlayer::show_promotion(i16 scene_arg, const char *lord_name, const char *title, u8 mode)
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
    RectBuf view_rect = { 0, 0, 319, 143, ui_.screen_fb() };
    char buf2[256];
    char buf1[256];

    const u8 scene = static_cast<u8>(scene_arg);
    u8 aborted = 0U;
    ui_.stop_audio();
    flush_input();
    hud_clear_card_bg(ui_.legacy_app());
    ui_.cursor().enabled = 0U;

    auto off_buf = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
    view_rect.fb = off_buf.get();

    if (!ui_.engine().config().suppress_msgs) {
        fade_game_palette(0);
    }
    ui_.cursor().busy = 1U;
    gfx_fill_rect(0, 0, 319, 199, 0xECU, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().scene_sprites[6], 0xB400U, ui_.screen_fb());

    const i8 step = (scene == 2U) ? 2 : -2;
    if (scene == 4U) {
        ui_.renderer().blitter().blit_rle(ui_.assets().title_screens[1], 0U, ui_.screen_fb());
        ui_.plat().video.present();
    } else if (step < 0) {
        draw_parallax(scene, 0xEF, &view_rect);
    } else {
        draw_parallax(scene, 0, &view_rect);
    }

    u8 *pal = ui_.renderer().palette().load_scene_pal(scene);
    i8 midi_track = 0x2D;
    if (mode == 4U) {
        midi_track = 0x44;
    } else if (mode == 0U || mode == 6U) {
        midi_track = 0x21;
    }
    ui_.audio().set_midi_loop_track(midi_track);
    ui_.play_music(static_cast<u8>(midi_track), 0);
    fade_in_palette(pal);

    if (mode == 2U) {
        draw_banner_line(lines[4], lines[4], 0, 0xF2U);
        draw_banner_line(lines[5], lines[5], 1, 0xF2U);
        draw_banner_line(lines[14], lines[5], 2, 0xF2U);
    } else if (mode == 3U) {
        draw_banner_line(lines[6], lines[6], 0, 0xF2U);
        draw_banner_line(lines[7], lines[7], 1, 0xF2U);
        draw_banner_line(lines[8], lines[8], 2, 0xF2U);
    } else if (mode == 4U || mode == 6U) {
        UnitManager::format_lord_name(buf2, lord_name);
        draw_banner_line(AssetStore::sprintf(buf1, lines[12], buf2), nullptr, 1, 0xF2U);
    } else if (mode == 5U) {
        UnitManager::format_lord_name(buf2, lord_name);
        draw_banner_line(AssetStore::sprintf(buf1, lines[12], buf2), nullptr, 0, 0xF2U);
        draw_banner_line(lines[13], nullptr, 1, 0xF2U);
    } else {
        draw_banner_line(lines[0], lines[0], 0, 0xF2U);
        draw_banner_line(
            AssetStore::sprintf(buf1, lines[1], lord_name),
            AssetStore::sprintf(buf2, short_lines[1], lord_name),
            1, 0xF2U);
        draw_banner_line(
            AssetStore::sprintf(buf1, lines[2 + mode], title),
            AssetStore::sprintf(buf2, short_lines[2 + mode], title),
            2, 0xF2U);
    }

    flush_input();
    ui_.cursor().clear_buttons();
    u32 tick = ui_.plat().input.ticks();

    if (scene == 4U) {
        if (ui_.msg_wait().wait_ticks(180UL) > 1U) {
            aborted = 2U;
        }
    } else {
        i16 scroll_x = (step < 0) ? 0xEE : 1;
        u8 frames_left = 119U;
        while (frames_left-- != 0U) {
            if (scroll_x == 100 && mode == 2U) {
                ui_.renderer().blitter().blit_rle(ui_.assets().scene_sprites[6], 0xB400U, ui_.screen_fb());
                draw_banner_line(lines[9], lines[9], 0, 0xF2U);
                draw_banner_line(lines[10], lines[10], 1, 0xF2U);
                draw_banner_line(lines[11], lines[11], 2, 0xF2U);
            }
            draw_parallax(scene, scroll_x, &view_rect);
            if (ui_.plat().input.kbhit()) {
                const u16 key = input_wait_debug_key(ui_.legacy_app());
                if (to_key(key) == Key::Esc) {
                    aborted = 2U;
                    break;
                }
                if (to_key(key) == Key::Enter) {
                    break;
                }
            }
            if (ui_.cursor().read_buttons() != 0) {
                break;
            }
            if (ui_.cursor().wait_aborted != 0U) {
                aborted = 2U;
                break;
            }
            do {
                ui_.poll_audio();
                ui_.plat().input.idle();
            } while (ui_.plat().input.ticks() == tick);
            tick = ui_.plat().input.ticks();
            scroll_x = static_cast<i16>(scroll_x + step);
        }

        if (step <= 0) {
            draw_parallax(scene, 0, &view_rect);
        } else {
            draw_parallax(scene, 0xEF, &view_rect);
        }
        flush_input();
        ui_.cursor().wait_aborted = 0U;

        if (mode == 2U || mode == 3U) {
            ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
            if (aborted == 0U) {
                aborted = ui_.msg_wait().wait_ticks(72UL);
            }
        } else {
            i16 mx = 0, my = 0;
            ui_.renderer().blitter().blit_rle(ui_.assets().scene_sprites[5], 0xE908U, ui_.screen_fb());
            ui_.cursor().drawn = 0U;
            ui_.cursor().show(&ui_.hud().screen_rect);
            ui_.plat().video.present();
            for (;;) {
                ui_.poll_audio();
                if (ui_.cursor().poll(&mx, &my) != 0 &&
                    mx > 135 && my > 185 && mx < 214 && my < 198) {
                    break;
                }
                if (ui_.cursor().wait_aborted != 0U) {
                    aborted = 2U;
                    break;
                }
                if (ui_.plat().input.kbhit()) {
                    const u16 key = input_wait_debug_key(ui_.legacy_app());
                    if (to_key(key) == Key::Esc) {
                        aborted = 2U;
                        break;
                    }
                    if (to_key(key) == Key::Enter) {
                        break;
                    }
                }
                ui_.plat().input.idle();
            }
        }
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cursor().reset_drawn();
    off_buf.reset();
    pal = ui_.renderer().palette().load_scene_pal(scene);
    fade_out_palette(pal);
    ui_.stop_audio();
    ui_.audio().set_midi_loop_track(-1);
    ui_.renderer().hud().draw_backdrop();
    if (!ui_.engine().config().suppress_msgs) {
        fade_game_palette(1);
    }
    menu_redraw_world(ui_.legacy_app());
    view_redraw_all(ui_.legacy_app());
    ui_.cursor().show(&ui_.hud().screen_rect);
    return aborted;
}

} // namespace stronghold
