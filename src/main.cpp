/*
 * main.c: Main game entry point, top-level event loop, and fatal error handler.
 */
#include <cstdio>
#include <cstdlib>
#include <memory>
#include "plat_audio.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"
#ifndef STRONGHOLD_HOST_DRIVER
#include "dos/dos_platform.hpp"
#endif

namespace stronghold {

int stronghold_main(int argc, char **argv)
{
    i16 key;
    u8 party;

    g_argv0 = (argc >= 1 && argv[0] != NULL) ? argv[0] : "";
    if (argc >= 2 && argv[1] != NULL) {
        g_argv1 = argv[1];
    } else {
        g_argv1 = "";
    }

    init_view_rects(g_screen_fb);
    app_init();
    do {
    } while (!title_run_screen());

    engine_ctx().world.loading_flag = 1;
    save_load_slot(0);
    engine_ctx().world.loading_flag = 0;

    g_map_overlay_mode = 0;
    g_view_2d_pref = 0;
    g_active_party = 5;
    g_party_mode = 1;
    engine_ctx().world.game_started = 1;
    view_refresh_hud();
    audio_play_music(7, 0);

    for (;;) {
        engine_ctx().cursor.enabled = 1;
        key = input_poll_event();
        g_vga_fb = g_screen_fb;
        g_sub_err = 0x21;
        if (g_debug_flag) {
            printf("%d \r", (int)g_sub_err);
        }
        if (key == -1) {
            input_handle_click();
        }
        g_sub_err = 0x16;
        if (g_debug_flag) {
            printf("%d \r", (int)g_sub_err);
        }

        switch (key) {
        case KEY_TAB:
        case KEY_SHIFT_TAB:
            do {
                if (g_active_party == 0) {
                    g_active_party = 5;
                } else {
                    g_active_party--;
                }
            } while (g_active_party != 5 && engine_ctx().world.party_exists[g_active_party] == -1);
            g_party_mode = 0;
            hud_redraw_panel();
            hud_redraw_view();
            break;

        case KEY_ENTER:
            do {
                g_active_party++;
                if (g_active_party > 5) {
                    g_active_party = 0;
                }
            } while (g_active_party != 5 && engine_ctx().world.party_exists[g_active_party] == -1);
            g_party_mode = 0;
            hud_redraw_panel();
            hud_redraw_view();
            break;

        case KEY_UP:
            view_scroll_map(0, 0);
            break;
        case KEY_LEFT:
            view_scroll_map(3, 0);
            break;
        case KEY_DOWN:
            view_scroll_map(2, 0);
            break;
        case KEY_RIGHT:
            view_scroll_map(1, 0);
            break;
        case KEY_PGUP:
            view_scroll_map(0, 1);
            break;
        case KEY_HOME:
            view_scroll_map(3, 1);
            break;
        case KEY_PGDN:
            view_scroll_map(2, 1);
            break;
        case KEY_END:
            view_scroll_map(1, 1);
            break;

        case KEY_F5:
            inspector_open_tab(0);
            break;
        case KEY_F6:
            inspector_open_tab(1);
            break;
        case KEY_F7:
            inspector_open_tab(2);
            break;
        case KEY_F8:
            inspector_open_tab(3);
            break;

        case KEY_UPPER_G:
        case KEY_LOWER_G:
            g_active_party = 5;
            g_party_mode = 1;
            hud_redraw_panel();
            hud_redraw_view();
            break;

        case KEY_UPPER_P:
        case KEY_LOWER_P:
            menu_toggle_pause();
            break;

        case KEY_UPPER_V:
        case KEY_LOWER_V:
            view_toggle();
            break;

        case KEY_ESC:
        case KEY_F1:
            orders_flush_cur_tile();
            view_refresh_hud();
            break;

        case KEY_1:
        case KEY_2:
        case KEY_3:
        case KEY_4:
        case KEY_5:
        case KEY_NUM_1:
        case KEY_NUM_2:
        case KEY_NUM_3:
        case KEY_NUM_4:
        case KEY_NUM_5:
            party = (u8)(((u8)key & 0x0FU) - 1U);
            if (engine_ctx().world.party_exists[party] != -1) {
                if (g_active_party == party && g_party_mode == 1) {
                    g_party_mode = 2;
                } else {
                    g_party_mode = 1;
                }
                g_active_party = party;
                if (g_party_mode == 2) {
                    orders_focus_party(party, 1);
                }
                hud_redraw_panel();
                hud_redraw_view();
                if (g_party_mode == 1) {
                    view_update_party_ui(g_active_party);
                }
            }
            break;

        case KEY_UPPER_O:
        case KEY_LOWER_O:
            if (g_overview_unlocked) {
                kingdom_overview();
            }
            break;

        case KEY_UPPER_A:
        case KEY_LOWER_A:
            if (g_active_party < 5) {
                if (!g_map_overlay_mode) {
                    view_toggle();
                }
                cmd_command_region(g_active_party);
            }
            break;

        case KEY_UPPER_C:
        case KEY_LOWER_C:
            if (g_active_party < 5) {
                hud_set_stance(28, 14);
                view_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case KEY_UPPER_T:
        case KEY_LOWER_T:
        case KEY_COMMA:
            if (g_active_party < 5) {
                hud_set_stance(0, 28);
                view_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case KEY_UPPER_R:
        case KEY_LOWER_R:
        case KEY_PERIOD:
            if (g_active_party < 5) {
                hud_set_stance(56, 28);
                view_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case KEY_ORIG_SHIFT_L:
        case KEY_LOWER_L:
        case KEY_UPPER_B:
        case KEY_LOWER_B:
            if (g_active_party < 5) {
                hud_set_stance(28, 0);
                view_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case KEY_MINUS:
        case KEY_LESS:
        case KEY_ORIG_ALT_MINUS:
        case KEY_NUM_MINUS:
            if (g_active_party < 5) {
                g_party_mode = 2;
                hud_set_priority((i16)(engine_ctx().world.cur_stance.priority[g_active_party] - 1), g_screen_fb);
                orders_focus_party(g_active_party, 1);
                hud_redraw_view();
            }
            break;

        case KEY_PLUS:
        case KEY_ORIG_ALT_PLUS:
        case KEY_EQUALS:
        case KEY_GREATER:
        case KEY_NUM_PLUS:
            if (g_active_party < 5) {
                g_party_mode = 2;
                hud_set_priority((i16)(engine_ctx().world.cur_stance.priority[g_active_party] + 1), g_screen_fb);
                orders_focus_party(g_active_party, 1);
                hud_redraw_view();
            }
            break;

        case KEY_SPACE:
            if (!g_map_overlay_mode && unit_battle_active()) {
                msg_show("Sorry, you may not pass time during a battle.", g_screen_fb);
            } else {
                engine_ctx().world.pass_time_flag = 1;
                msg_show("Time passes...", g_screen_fb);
                if (engine_ctx().world.paused) {
                    engine_ctx().world.paused = 0;
                    menu_update_pause_btn();
                    menu_step_time(3);
                    engine_ctx().world.paused = 1;
                    menu_update_pause_btn();
                }
            }
            break;
        }

        if (g_hud_dirty) {
            view_refresh_hud();
        }
        g_sub_err = 0x17;
        if (g_debug_flag) {
            printf("%d \r", (int)g_sub_err);
        }
    }
}

void fatal_error(int err)
{
    if (err && err < 0x80) {
        printf("\n\rError %d\n", err);
        (void)plat_getkey();
    }
    plat_video_set_mode(0x03);
    if (err >= 0x80) {
        printf("%s\n", g_err_msgs[err - 0x80]);
    } else if (err) {
        printf("Error %d %d.  (Give Cathryn BOTH numbers.)\n", (int)g_sub_err, err);
    }
    if (g_engine_ctx != nullptr) {
        if (g_engine_ctx->cursor.active != 0) {
            plat_mouse_shutdown();
        }
        g_engine_ctx->audio.shutdown();
        if (g_engine_ctx->assets.dat_fd() >= 0) {
            g_engine_ctx->assets.close_file(static_cast<i16>(g_engine_ctx->assets.dat_fd()));
        }
        g_engine_ctx->assets.shutdown();
    } else {
        plat_mouse_shutdown();
        plat_audio_shutdown();
    }
    app_cleanup(g_sav_path);
    if (err) {
        exit(0x80);
    } else {
        exit(0);
    }
}

} // namespace stronghold

#ifndef STRONGHOLD_HOST_DRIVER
int main(int argc, char **argv)
{
    auto video = std::make_unique<stronghold::DosVideo>();
    stronghold::DosInput input;
    stronghold::DosFileSystem fs;
#ifdef STRONGHOLD_DOS32_NULL_AUDIO
    stronghold::NullAudio audio;
#else
    stronghold::Ail32Audio audio;
#endif
    stronghold::Platform plat{ *video, input, fs, audio };
    stronghold::ScopedPlatformBridge bridge(plat);
    auto ctx = std::make_unique<stronghold::EngineContext>(plat);
    stronghold::ScopedEngineContext ctx_scope(*ctx);

    try {
        return stronghold::stronghold_main(argc, argv);
    } catch (const stronghold::GameExit &e) {
        return e.err_code != 0 ? 0x80 : 0;
    }
}
#endif
