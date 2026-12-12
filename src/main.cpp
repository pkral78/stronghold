/*
 * main.cpp: GameApp::run(), GameApp::fatal_error() RAII unwind, and DOS main().
 */
#include <cstdio>
#include <exception>
#include <memory>

#include "strong.hpp"
#ifndef STRONGHOLD_HOST_DRIVER
#include "dos/dos_platform.hpp"
#endif

namespace stronghold {

int GameApp::run(int argc, char **argv)
{
    i16 raw_key;
    u8 party;

    hud.argv0 = (argc >= 1 && argv[0] != nullptr) ? argv[0] : "";
    if (argc >= 2 && argv[1] != nullptr) {
        hud.argv1 = argv[1];
    } else {
        hud.argv1 = "";
    }

    hud.init_view_rects(plat.video);
    app_init(*this);
    do {
    } while (!title_run_screen(*this));

    world.loading_flag = 1;
    save_load_slot(engine, 0);
    world.loading_flag = 0;

    hud.map_overlay_mode = 0;
    hud.view_2d_pref = 0;
    hud.active_party = 5;
    hud.party_mode = 1;
    world.game_started = 1;
    view_refresh_hud(*this);
    play_music(7, 0);

    for (;;) {
        cursor.enabled = 1;
        raw_key = input_poll_event(*this);
        hud.vga_fb = screen_fb();
        config.sub_err = 0x21;
        if (config.debug_flag) {
            std::printf("%d \r", static_cast<int>(config.sub_err));
        }
        if (raw_key == -1) {
            input_handle_click(*this);
        }
        config.sub_err = 0x16;
        if (config.debug_flag) {
            std::printf("%d \r", static_cast<int>(config.sub_err));
        }

        if (raw_key != -1) {
            const Key key = to_key(static_cast<u16>(raw_key));
            switch (key) {
            case Key::Tab:
            case Key::ShiftTab:
                do {
                    if (hud.active_party == 0) {
                        hud.active_party = 5;
                    } else {
                        hud.active_party--;
                    }
                } while (hud.active_party != 5 && world.party_exists[hud.active_party] == -1);
                hud.party_mode = 0;
                hud_redraw_panel(*this);
                hud_redraw_view(*this);
                break;

            case Key::Enter:
                do {
                    hud.active_party++;
                    if (hud.active_party > 5) {
                        hud.active_party = 0;
                    }
                } while (hud.active_party != 5 && world.party_exists[hud.active_party] == -1);
                hud.party_mode = 0;
                hud_redraw_panel(*this);
                hud_redraw_view(*this);
                break;

            case Key::Up:
                view_scroll_map(*this, 0, 0);
                break;
            case Key::Left:
                view_scroll_map(*this, 3, 0);
                break;
            case Key::Down:
                view_scroll_map(*this, 2, 0);
                break;
            case Key::Right:
                view_scroll_map(*this, 1, 0);
                break;
            case Key::PgUp:
                view_scroll_map(*this, 0, 1);
                break;
            case Key::Home:
                view_scroll_map(*this, 3, 1);
                break;
            case Key::PgDn:
                view_scroll_map(*this, 2, 1);
                break;
            case Key::End:
                view_scroll_map(*this, 1, 1);
                break;

            case Key::F5:
                inspector_open_tab(*this, 0);
                break;
            case Key::F6:
                inspector_open_tab(*this, 1);
                break;
            case Key::F7:
                inspector_open_tab(*this, 2);
                break;
            case Key::F8:
                inspector_open_tab(*this, 3);
                break;

            case Key::UpperG:
            case Key::LowerG:
                hud.active_party = 5;
                hud.party_mode = 1;
                hud_redraw_panel(*this);
                hud_redraw_view(*this);
                break;

            case Key::UpperP:
            case Key::LowerP:
                menu_toggle_pause(*this);
                break;

            case Key::UpperV:
            case Key::LowerV:
                view_toggle(*this);
                break;

            case Key::Esc:
            case Key::F1:
                orders_flush_cur_tile(engine);
                view_refresh_hud(*this);
                break;

            case Key::Digit1:
            case Key::Digit2:
            case Key::Digit3:
            case Key::Digit4:
            case Key::Digit5:
            case Key::Num1:
            case Key::Num2:
            case Key::Num3:
            case Key::Num4:
            case Key::Num5:
                party = static_cast<u8>((key_ascii(key) & 0x0FU) - 1U);
                if (world.party_exists[party] != -1) {
                    if (hud.active_party == party && hud.party_mode == 1) {
                        hud.party_mode = 2;
                    } else {
                        hud.party_mode = 1;
                    }
                    hud.active_party = party;
                    if (hud.party_mode == 2) {
                        orders_focus_party(*this, party, 1);
                    }
                    hud_redraw_panel(*this);
                    hud_redraw_view(*this);
                    if (hud.party_mode == 1) {
                        view_update_party_ui(*this, hud.active_party);
                    }
                }
                break;

            case Key::UpperO:
            case Key::LowerO:
                if (hud.overview_unlocked) {
                    kingdom_overview(*this);
                }
                break;

            case Key::UpperA:
            case Key::LowerA:
                if (hud.active_party < 5) {
                    if (!hud.map_overlay_mode) {
                        view_toggle(*this);
                    }
                    cmd_command_region(*this, hud.active_party);
                }
                break;

            case Key::UpperC:
            case Key::LowerC:
                if (hud.active_party < 5) {
                    hud_set_stance(*this, 28, 14);
                    view_update_party_ui(*this, hud.active_party);
                    hud.party_mode = 1;
                }
                break;

            case Key::UpperT:
            case Key::LowerT:
            case Key::Comma:
                if (hud.active_party < 5) {
                    hud_set_stance(*this, 0, 28);
                    view_update_party_ui(*this, hud.active_party);
                    hud.party_mode = 1;
                }
                break;

            case Key::UpperR:
            case Key::LowerR:
            case Key::Period:
                if (hud.active_party < 5) {
                    hud_set_stance(*this, 56, 28);
                    view_update_party_ui(*this, hud.active_party);
                    hud.party_mode = 1;
                }
                break;

            case Key::OrigShiftL:
            case Key::LowerL:
            case Key::UpperB:
            case Key::LowerB:
                if (hud.active_party < 5) {
                    hud_set_stance(*this, 28, 0);
                    view_update_party_ui(*this, hud.active_party);
                    hud.party_mode = 1;
                }
                break;

            case Key::Minus:
            case Key::Less:
            case Key::OrigAltMinus:
            case Key::NumMinus:
                if (hud.active_party < 5) {
                    hud.party_mode = 2;
                    hud_set_priority(*this, static_cast<i16>(world.cur_stance.priority[hud.active_party] - 1), screen_fb());
                    orders_focus_party(*this, hud.active_party, 1);
                    hud_redraw_view(*this);
                }
                break;

            case Key::Plus:
            case Key::OrigAltPlus:
            case Key::Equals:
            case Key::Greater:
            case Key::NumPlus:
                if (hud.active_party < 5) {
                    hud.party_mode = 2;
                    hud_set_priority(*this, static_cast<i16>(world.cur_stance.priority[hud.active_party] + 1), screen_fb());
                    orders_focus_party(*this, hud.active_party, 1);
                    hud_redraw_view(*this);
                }
                break;

            case Key::Space:
                if (!hud.map_overlay_mode && unit_battle_active(engine)) {
                    msg_show(*this, "Sorry, you may not pass time during a battle.", screen_fb());
                } else {
                    world.pass_time_flag = 1;
                    msg_show(*this, "Time passes...", screen_fb());
                    if (world.paused) {
                        world.paused = 0;
                        menu_update_pause_btn(*this);
                        menu_step_time(*this, 3);
                        world.paused = 1;
                        menu_update_pause_btn(*this);
                    }
                }
                break;

            default:
                break;
            }
        }

        if (config.hud_dirty) {
            view_refresh_hud(*this);
        }
        config.sub_err = 0x17;
        if (config.debug_flag) {
            std::printf("%d \r", static_cast<int>(config.sub_err));
        }
    }
}

[[noreturn]] void GameApp::fatal_error(int err)
{
    if (err != 0 && err < 0x80) {
        std::printf("\n\rError %d\n", err);
        (void)plat.input.getkey();
    }
    plat.video.set_mode(0x03);
    if (err >= 0x80 && err < 0x85) {
        std::printf("%s\n", HudState::kErrMsgs[static_cast<size_t>(err - 0x80)]);
    } else if (err != 0) {
        std::printf("Error %d %d.  (Give Cathryn BOTH numbers.)\n",
                    static_cast<int>(config.sub_err), err);
    }
    app_cleanup(config.sav_path.data());
    throw GameExit{ err };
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
    auto app = std::make_unique<stronghold::GameApp>(plat);

    try {
        return app->run(argc, argv);
    } catch (const stronghold::GameExit &e) {
        return e.err_code != 0 ? 0x80 : 0;
    } catch (const std::exception &e) {
        plat.video.set_mode(0x03);
        std::fprintf(stderr, "Fatal error: %s\n", e.what());
        return 0x80;
    }
}
#endif
