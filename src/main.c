/*
 * main.c: Main game entry point, top-level event loop, and fatal error handler.
 */
#include <stdio.h>
#include <stdlib.h>
#include "plat_audio.h"
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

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

    ovr09_init();
    do {
    } while (!ovr42_title_screen());

    g_loading_flag = 1;
    ovr19_load_save(0);
    g_loading_flag = 0;

    g_map_overlay_mode = 0;
    g_party_flag_9b = 0;
    g_active_party = 5;
    g_party_mode = 1;
    g_game_started = 1;
    ovr41_refresh_hud();
    ovr11_play_music(7, 0);

    for (;;) {
        g_cursor_enabled = 1;
        key = ovr01_poll_event();
        g_vga_fb = g_screen_fb;
        g_sub_err = 0x21;
        if (g_debug_flag) {
            printf("%d \r", (int)g_sub_err);
        }
        if (key == -1) {
            ovr01_handle_click();
        }
        g_sub_err = 0x16;
        if (g_debug_flag) {
            printf("%d \r", (int)g_sub_err);
        }

        switch (key) {
        case 0x0F09: /* Tab */
        case 0x0F00: /* Shift+Tab */
            do {
                if (g_active_party == 0) {
                    g_active_party = 5;
                } else {
                    g_active_party--;
                }
            } while (g_active_party != 5 && g_party_exists[g_active_party] == -1);
            g_party_mode = 0;
            ovr01_redraw_panel();
            ovr01_redraw_view();
            break;

        case 0x1C0D: /* Enter */
            do {
                g_active_party++;
                if (g_active_party > 5) {
                    g_active_party = 0;
                }
            } while (g_active_party != 5 && g_party_exists[g_active_party] == -1);
            g_party_mode = 0;
            ovr01_redraw_panel();
            ovr01_redraw_view();
            break;

        case 0x4800: /* Up */
            ovr41_scroll_map(0, 0);
            break;
        case 0x4B00: /* Left */
            ovr41_scroll_map(3, 0);
            break;
        case 0x5000: /* Down */
            ovr41_scroll_map(2, 0);
            break;
        case 0x4D00: /* Right */
            ovr41_scroll_map(1, 0);
            break;
        case 0x4900: /* PgUp */
            ovr41_scroll_map(0, 1);
            break;
        case 0x4700: /* Home */
            ovr41_scroll_map(3, 1);
            break;
        case 0x5100: /* PgDn */
            ovr41_scroll_map(2, 1);
            break;
        case 0x4F00: /* End */
            ovr41_scroll_map(1, 1);
            break;

        case 0x3F00: /* F5 */
            ovr47_open_tab(0);
            break;
        case 0x4000: /* F6 */
            ovr47_open_tab(1);
            break;
        case 0x4100: /* F7 */
            ovr47_open_tab(2);
            break;
        case 0x4200: /* F8 */
            ovr47_open_tab(3);
            break;

        case 0x2247: /* 'G' */
        case 0x2267: /* 'g' */
            g_active_party = 5;
            g_party_mode = 1;
            ovr01_redraw_panel();
            ovr01_redraw_view();
            break;

        case 0x1950: /* 'P' */
        case 0x1970: /* 'p' */
            ovr28_toggle_pause();
            break;

        case 0x2F56: /* 'V' */
        case 0x2F76: /* 'v' */
            ovr41_toggle_view();
            break;

        case 0x011B: /* Esc */
        case 0x3B00: /* F1 */
            ovr14_main_menu();
            ovr41_refresh_hud();
            break;

        case 0x0231: /* '1' */
        case 0x0332: /* '2' */
        case 0x0433: /* '3' */
        case 0x0534: /* '4' */
        case 0x0635: /* '5' */
        case 0x4F31: /* Numpad 1 */
        case 0x5032: /* Numpad 2 */
        case 0x5133: /* Numpad 3 */
        case 0x4B34: /* Numpad 4 */
        case 0x4C35: /* Numpad 5 */
            party = (u8)(((u8)key & 0x0FU) - 1U);
            if (g_party_exists[party] != -1) {
                if (g_active_party == party && g_party_mode == 1) {
                    g_party_mode = 2;
                } else {
                    g_party_mode = 1;
                }
                g_active_party = party;
                if (g_party_mode == 2) {
                    ovr14_focus_party(party, 1);
                }
                ovr01_redraw_panel();
                ovr01_redraw_view();
                if (g_party_mode == 1) {
                    ovr41_update_party_ui(g_active_party);
                }
            }
            break;

        case 0x184F: /* 'O' */
        case 0x186F: /* 'o' */
            if (g_overview_unlocked) {
                ovr21_overview();
            }
            break;

        case 0x1E41: /* 'A' */
        case 0x1E61: /* 'a' */
            if (g_active_party < 5) {
                if (!g_map_overlay_mode) {
                    ovr41_toggle_view();
                }
                ovr34_command_region(g_active_party);
            }
            break;

        case 0x2E43: /* 'C' */
        case 0x2E63: /* 'c' */
            if (g_active_party < 5) {
                ovr01_set_stance(28, 14);
                ovr41_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case 0x1454: /* 'T' */
        case 0x1474: /* 't' */
        case 0x332C: /* ',' */
            if (g_active_party < 5) {
                ovr01_set_stance(0, 28);
                ovr41_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case 0x1352: /* 'R' */
        case 0x1372: /* 'r' */
        case 0x342E: /* '.' */
            if (g_active_party < 5) {
                ovr01_set_stance(56, 28);
                ovr41_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case 0x2646: /* 'L' (typo/alt scancode in original) */
        case 0x266C: /* 'l' */
        case 0x3042: /* 'B' */
        case 0x3062: /* 'b' */
            if (g_active_party < 5) {
                ovr01_set_stance(28, 0);
                ovr41_update_party_ui(g_active_party);
                g_party_mode = 1;
            }
            break;

        case 0x0C2D: /* '-' */
        case 0x333C: /* '<' */
        case 0x492D:
        case 0x4A2D: /* Numpad - */
            if (g_active_party < 5) {
                g_party_mode = 2;
                ovr01_set_priority((i16)(g_party_priority[g_active_party] - 1), g_screen_fb);
                ovr14_focus_party(g_active_party, 1);
                ovr01_redraw_view();
            }
            break;

        case 0x0D2B: /* '+' */
        case 0x0D3B:
        case 0x0D3D: /* '=' */
        case 0x343E: /* '>' */
        case 0x4E2B: /* Numpad + */
            if (g_active_party < 5) {
                g_party_mode = 2;
                ovr01_set_priority((i16)(g_party_priority[g_active_party] + 1), g_screen_fb);
                ovr14_focus_party(g_active_party, 1);
                ovr01_redraw_view();
            }
            break;

        case 0x3920: /* Space */
            if (!g_map_overlay_mode && ovr15_battle_active()) {
                ovr02_show_msg("Sorry, you may not pass time during a battle.", g_screen_fb);
            } else {
                g_pass_time_flag = 1;
                ovr02_show_msg("Time passes...", g_screen_fb);
                if (g_paused) {
                    g_paused = 0;
                    ovr28_update_pause_btn();
                    ovr28_step_time(3);
                    g_paused = 1;
                    ovr28_update_pause_btn();
                }
            }
            break;
        }

        if (g_hud_dirty) {
            ovr41_refresh_hud();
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
        printf("%s\n", err_msgs[err - 0x80]);
    } else if (err) {
        printf("Error %d %d.  (Give Cathryn BOTH numbers.)\n", (int)g_sub_err, err);
    }
    if (g_mouse_active) {
        plat_mouse_shutdown();
    }
    plat_audio_shutdown();
    if (g_dat_fd >= 0) {
        ovr17_close_file((i16)g_dat_fd);
    }
    ovr17_shutdown();
    ovr09_cleanup(g_sav_path);
    if (err) {
        exit(0x80);
    } else {
        exit(0);
    }
}

#ifndef STRONGHOLD_HOST_DRIVER
int main(int argc, char **argv)
{
    return stronghold_main(argc, argv);
}
#endif
