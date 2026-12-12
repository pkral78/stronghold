/*
 * ui_menu.cpp: MainMenu — side-panel menus, paginated menus, pause/view
 *              buttons, and region gold/fund HUD display.
 */
#include <cstdio>

#include "main_menu.hpp"
#include "asset_store.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/* Busy-wait for `steps` timer ticks (~18.2 Hz). */
void MainMenu::step_time(i16 steps)
{
    u32 t0;

    ui_.plat().video.present();
    while (steps-- > 0) {
        t0 = ui_.plat().input.ticks();
        while (ui_.plat().input.ticks() == t0) {
            ui_.plat().input.idle();
        }
    }
}

/* Restores the message frame and clears the bottom bar if not in card mode. */
void MainMenu::clear_bar()
{
    if (!ui_.unit_card().card_mode) {
        ui_.renderer().hud().draw_msg_frame();
        ui_.renderer().blitter().blit_rle(ui_.assets().msg_box_sprite, 0xC31DU, ui_.screen_fb());
        ui_.plat().video.present();
    }
}

/* Draws the Pause / Resume button on the right side panel. */
void MainMenu::update_pause_btn()
{
    ui_.hud().vga_fb = ui_.screen_fb();
    if (!ui_.engine().world().paused || (ui_.engine().units().battle_active() && !ui_.hud().map_overlay_mode)) {
        ui_.renderer().blitter().blit(ui_.assets().dialog_btns[0], 0xEB, 0x74, &ui_.hud().screen_rect, 16, 0);
        ui_.hud().text_x = 0xF0;
        ui_.hud().text_y = 0x76;
        ui_.renderer().font().draw_clipped("Pause", ui_.assets().font_3, 0x13F, 0xE0);
    } else {
        ui_.renderer().blitter().blit(ui_.assets().dialog_btns[1], 0xEB, 0x74, &ui_.hud().screen_rect, 16, 0);
        ui_.hud().text_x = 0xF1;
        ui_.hud().text_y = 0x76;
        ui_.renderer().font().draw_clipped("Resume", ui_.assets().font_4, 0x13F, 0xE0);
    }
    ui_.plat().video.present();
}

/* Flashes the 2D/3D view toggle button and redraws its state. */
void MainMenu::toggle_view_btn()
{
    ui_.renderer().blitter().blit(ui_.assets().hud_buttons[1], 0xDF, 8, &ui_.hud().screen_rect, 16, 0);
    step_time(3);
    draw_view_btn();
}

/* Draws the 2D/3D view toggle button (disabled, 3D, or 2D). */
void MainMenu::draw_view_btn()
{
    if (!ui_.engine().kingdom().can_toggle_view(ui_.engine().config()) || ui_.engine().config().suppress_msgs) {
        ui_.renderer().blitter().blit(ui_.assets().hud_buttons[1], 0xDF, 8, &ui_.hud().screen_rect, 16, 0);
    } else if (!ui_.hud().map_overlay_mode) {
        ui_.renderer().blitter().blit(ui_.assets().hud_buttons[3], 0xDF, 8, &ui_.hud().screen_rect, 16, 0);
    } else {
        ui_.renderer().blitter().blit(ui_.assets().hud_buttons[2], 0xDF, 8, &ui_.hud().screen_rect, 16, 0);
    }
    ui_.plat().video.present();
}

/* Redraws the right side panel, lord name roster, pause & view btns. */
void MainMenu::redraw_world()
{
    const WorldState &world = ui_.engine().world();
    i16 i;
    u8 cls;
    char cls_ch;
    char fit_buf[128];
    char line_buf[128];

    ui_.renderer().hud().draw_msg_frame();
    ui_.renderer().blitter().blit_clipped(ui_.assets().backdrop_sprite, 0, 0, &ui_.unit_card().side_panel_rect, 0);
    if (!ui_.engine().config().suppress_msgs) {
        ui_.renderer().blitter().blit_rle(ui_.assets().panel_bgs[0], 0x8FA4U, ui_.screen_fb());
        ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[6], 0xE249U, ui_.screen_fb());
        ui_.hud().vga_fb = ui_.screen_fb();
        for (i = 0; i < 5; i++) {
            if (world.party_exists[i] != -1) {
                ui_.hud().text_x = 0xEA;
                ui_.hud().text_y = static_cast<u16>(i * 13 + 0x87);
                cls = static_cast<u8>(world.regions[static_cast<u8>(world.party_exists[i])]->char_class);
                if (cls == 0xFFU) {
                    cls_ch = 'F';
                } else {
                    cls_ch = kClassNames[cls][0];
                }
                ui_.renderer().font().draw_line(
                    AssetStore::sprintf(
                        line_buf,
                        "%s-%c",
                        BuildMenu::fit_text(
                            fit_buf,
                            world.regions[static_cast<u8>(world.party_exists[i])]->name,
                            ui_.assets().font,
                            0x2A,
                            3
                        ),
                        static_cast<int>(cls_ch)
                    ),
                    ui_.assets().font,
                    0x13F,
                    0x0E
                );
            }
        }
        update_pause_btn();
        draw_view_btn();
    } else {
        ui_.plat().video.present();
    }
}

/* Toggles game pause state (disallowed during active 3D battle). */
void MainMenu::toggle_pause()
{
    if (!ui_.engine().units().battle_active() || ui_.hud().map_overlay_mode) {
        ui_.engine().world_mut().paused = static_cast<u8>(!ui_.engine().world().paused);
        if (ui_.engine().world().paused) {
            ui_.msg_wait().show(
                "Pause. Select 'Resume' to enable game events. Press SPACE for a single game event.",
                ui_.screen_fb()
            );
        } else {
            ui_.msg_wait().show(
                "Resume. Game events will now occur normally.",
                ui_.screen_fb()
            );
        }
        update_pause_btn();
    } else {
        ui_.msg_wait().show("Sorry, you may not pause during a battle.", ui_.screen_fb());
        ui_.engine().world_mut().paused = 0;
    }
}

/* Renders up to `count` menu buttons in the right side panel. */
void MainMenu::draw_buttons(const char *const *items, i16 count)
{
    i16 i;
    i16 y;
    i16 x;
    const char *label;
    char fit_buf[120];

    ui_.renderer().blitter().blit_clipped(ui_.assets().backdrop_sprite, 0, 0, &ui_.unit_card().side_panel_rect, 0);
    x = 0xEB;
    y = 0x3C;
    for (i = 0; i < count; i++) {
        if (items[i] != nullptr) {
            ui_.renderer().blitter().blit_rle(ui_.assets().dialog_btns[4], static_cast<u16>(x + y * 320), ui_.screen_fb());
            ui_.hud().vga_fb = ui_.screen_fb();
            ui_.hud().text_x = static_cast<u16>(x + 6);
            ui_.hud().text_y = static_cast<u16>(y + 2);
            label = items[i];
            if (label[0] == '%') {
                ui_.hud().font_mode = 2;
                ui_.renderer().font().draw_clipped(
                    BuildMenu::fit_text(fit_buf, label + 1, ui_.assets().font_4, 0x45, 3),
                    ui_.assets().font_4,
                    0x13F,
                    0x0F
                );
                ui_.hud().font_mode = 0;
            } else if (label[0] == '@') {
                ui_.renderer().font().draw_clipped(
                    BuildMenu::fit_text(fit_buf, label + 1, ui_.assets().font_4, 0x45, 3),
                    ui_.assets().font_4,
                    0x13F,
                    0x0F
                );
            } else {
                ui_.renderer().font().draw_clipped(
                    BuildMenu::fit_text(fit_buf, items[i], ui_.assets().font_4, 0x45, 3),
                    ui_.assets().font_4,
                    0x13F,
                    0x0F
                );
            }
        }
        y = static_cast<i16>(y + 14);
    }
    if (menu_gold_reg != 0xFFU) {
        draw_gold_box(menu_gold_reg);
    }
    ui_.plat().video.present();
}

/* Draws centered Gold (and optional Fund) figures for a region. */
void MainMenu::draw_gold_box(u8 reg_idx)
{
    char buf[80];
    u32 gold;
    u32 fund;

    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.hud().text_x = static_cast<u16>(0x10EU - (static_cast<u16>(FontRenderer::measure_str("Gold", static_cast<u8 *>(ui_.assets().font))) >> 1));
    ui_.hud().text_y = 0x9C;
    ui_.renderer().font().draw_line("Gold", ui_.assets().font, 0x13F, 0xED);

    gold = static_cast<u32>(ui_.engine().world().regions[reg_idx]->gold);
    KingdomScreen::fmt_commas(buf, gold);
    ui_.hud().text_x = static_cast<u16>(0x10EU - (static_cast<u16>(FontRenderer::measure_str(buf, static_cast<u8 *>(ui_.assets().font))) >> 1));
    ui_.hud().text_y = 0xA7;
    ui_.renderer().font().draw_line(buf, ui_.assets().font, 0x13F, 0xED);

    if (ui_.build_menu().get_region_fund(reg_idx) != 0UL) {
        ui_.hud().text_x = static_cast<u16>(0x10EU - (static_cast<u16>(FontRenderer::measure_str("Fund", static_cast<u8 *>(ui_.assets().font))) >> 1));
        ui_.hud().text_y = 0xB2;
        ui_.renderer().font().draw_line("Fund", ui_.assets().font, 0x13F, 0xED);

        fund = ui_.build_menu().get_region_fund(reg_idx);
        KingdomScreen::fmt_commas(buf, fund);
        ui_.hud().text_x = static_cast<u16>(0x10EU - (static_cast<u16>(FontRenderer::measure_str(buf, static_cast<u8 *>(ui_.assets().font))) >> 1));
        ui_.hud().text_y = 0xBD;
        ui_.renderer().font().draw_line(
            KingdomScreen::fmt_commas(buf, ui_.build_menu().get_region_fund(reg_idx)),
            ui_.assets().font,
            0x13F,
            0xED
        );
    }
    ui_.plat().video.present();
}

/* Briefly draws a button in its pressed state, then releases it. */
void MainMenu::flash_button(i16 x, i16 y, const char *label)
{
    char fit_buf[80];

    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.renderer().blitter().blit_rle(ui_.assets().dialog_btns[5], static_cast<u16>(x + y * 320), ui_.screen_fb());
    ui_.hud().text_x = static_cast<u16>(x + 6);
    ui_.hud().text_y = static_cast<u16>(y + 2);
    if (label[0] == '%') {
        ui_.hud().font_mode = 2;
        ui_.renderer().font().draw_clipped(
            BuildMenu::fit_text(fit_buf, label + 1, ui_.assets().font_3, 0x45, 3),
            ui_.assets().font_3,
            0x13F,
            8
        );
        ui_.hud().font_mode = 0;
    } else if (label[0] == '@') {
        ui_.renderer().font().draw_clipped(
            BuildMenu::fit_text(fit_buf, label + 1, ui_.assets().font_3, 0x45, 3),
            ui_.assets().font_3,
            0x13F,
            8
        );
    } else {
        ui_.renderer().font().draw_line(
            BuildMenu::fit_text(fit_buf, label, ui_.assets().font_3, 0x45, 3),
            ui_.assets().font_3,
            0x13F,
            8
        );
    }

    step_time(3);

    ui_.renderer().blitter().blit_rle(ui_.assets().dialog_btns[4], static_cast<u16>(x + y * 320), ui_.screen_fb());
    ui_.hud().text_x = static_cast<u16>(x + 6);
    ui_.hud().text_y = static_cast<u16>(y + 2);
    if (label[0] == '%') {
        ui_.hud().font_mode = 2;
        ui_.renderer().font().draw_clipped(
            BuildMenu::fit_text(fit_buf, label + 1, ui_.assets().font_4, 0x45, 3),
            ui_.assets().font_4,
            0x13F,
            8
        );
        ui_.hud().font_mode = 0;
    } else if (label[0] == '@') {
        ui_.renderer().font().draw_clipped(
            BuildMenu::fit_text(fit_buf, label + 1, ui_.assets().font_4, 0x45, 3),
            ui_.assets().font_4,
            0x13F,
            8
        );
    } else {
        ui_.renderer().font().draw_line(
            BuildMenu::fit_text(fit_buf, label, ui_.assets().font_4, 0x45, 3),
            ui_.assets().font_4,
            0x13F,
            8
        );
    }
    ui_.plat().video.present();
}

/* Flashes menu button `idx` if it is a regular side-panel button. */
void MainMenu::flash_item(const char *const *items, i16 idx)
{
    if (idx < 0xFA) {
        const i16 x = 0xEB;
        const i16 y = static_cast<i16>(idx * 14 + 0x3C);
        flash_button(x, y, items[idx]);
    }
}

/* Positions and draws the sparkle cursor on the active menu button. */
void MainMenu::draw_sparkle()
{
    BattleScene &battle = ui_.engine().battle_mut();
    const u8 active = ui_.hud_input().active_party;

    ui_.hud().sparkle_suppress = 0;
    ui_.dialogs().sparkle_tick = 0;
    ui_.hud().sparkle_frame = 1;

    if (active == 0) {
        battle.sel_ent_x = 3;
        battle.sel_ent_y = 0xB0;
    } else if (active < 0x7FU || !ui_.unit_card().unit_card_hotkeys) {
        battle.sel_ent_x = 0xE7;
        battle.sel_ent_y = static_cast<i16>(static_cast<u16>(active) * 14U + 0x2BU);
    } else {
        battle.sel_ent_x = static_cast<i16>((static_cast<i16>(active) - 0xFC) * 0x44 + 10);
        battle.sel_ent_y = 0xB0;
    }

    ui_.dialogs().set_sparkle_save_buf(ui_.renderer().blitter().capture_rle(
        ui_.screen_fb(),
        battle.sel_ent_x,
        battle.sel_ent_y,
        static_cast<i16>(battle.sel_ent_x + 13),
        static_cast<i16>(battle.sel_ent_y + 9)
    ));
    ui_.renderer().blitter().blit_rle(
        ui_.assets().star_sparkle[0],
        static_cast<u16>(battle.sel_ent_x + battle.sel_ent_y * 320),
        ui_.screen_fb()
    );
    ui_.plat().video.present();
    if (!ui_.cursor().drag) {
        ui_.play_sfx(0, 1, HudInputController::x_to_pan(battle.sel_ent_x));
    }
}

/* Maps a mouse click to a menu selection, card button, or map click. */
u8 MainMenu::hit_test(const char *const *items, i16 count)
{
    u16 idx;

    if (!ui_.unit_card().card_mode && !ui_.cursor().drag &&
        ui_.cursor().view_x >= 9 && ui_.cursor().view_x <= 0x18 &&
        ui_.cursor().view_y >= 0xB5) {
        return 0;
    }

    if (!ui_.cursor().drag &&
        ui_.cursor().view_x >= 0xEB && ui_.cursor().view_y >= 0x3C &&
        ui_.cursor().view_x <= 0x138) {
        idx = static_cast<u16>((ui_.cursor().view_y - 0x3CU) / 14U);
        if (static_cast<i16>(idx) < count && ((ui_.cursor().view_y - 0x3CU) % 14U) < 12U &&
            items[idx] != nullptr) {
            flash_item(items, static_cast<i16>(idx));
            ui_.hud_input().active_party = static_cast<u8>(idx + 1U);
            return static_cast<u8>(idx + 1U);
        }
    }

    if (!ui_.cursor().drag && ui_.unit_card().unit_card_hotkeys &&
        ui_.cursor().view_x >= 0x10 && ui_.cursor().view_y >= 0xB3 &&
        ui_.cursor().view_y <= 0xBE) {
        idx = static_cast<u16>((ui_.cursor().view_x - 0x10U) / 0x44U);
        if (idx < 3U && ((ui_.cursor().view_x - 0x10U) % 0x44U) < 0x43U) {
            ui_.hud_input().active_party = static_cast<u8>(idx + 0xFCU);
            return static_cast<u8>(idx + 0xFCU);
        }
    }

    if (menu_allow_map_click && !ui_.cursor().drag &&
        ui_.cursor().view_x >= 0x0C && ui_.cursor().view_x <= 0xDE &&
        ui_.cursor().view_y >= 7 && ui_.cursor().view_y <= 0x96) {
        redraw_world();
        ui_.view_input().click_overview(static_cast<i16>((ui_.cursor().view_x - 0x0CU) >> 1),
                                        static_cast<i16>(ui_.cursor().view_y - 7U), 1);
        return 0xFE;
    }

    if (menu_allow_map_click && !ui_.cursor().drag &&
        ui_.cursor().view_x >= 0xEF && ui_.cursor().view_x <= 0x134 &&
        ui_.cursor().view_y >= 7 && ui_.cursor().view_y <= 0x36) {
        redraw_world();
        ui_.view_input().minimap_click(static_cast<i16>((ui_.cursor().view_x - 0xEFU) >> 1),
                                       static_cast<i16>(ui_.cursor().view_y - 7U), 1);
        return 0xFE;
    }

    return 0xFF;
}

/* Displays a side-panel menu and runs its keyboard/mouse input loop. */
u8 MainMenu::run(const char *const *items, i16 count, const char *prompt, u8 flags)
{
    u16 key;
    u8 sel;
    u8 &active_party = ui_.hud_input().active_party;

    ui_.dialogs().dialog_cancelled = 0;
    if (prompt != nullptr) {
        if (ui_.unit_card().card_mode) {
            ui_.unit_card().msg(prompt);
        } else {
            ui_.msg_wait().show(prompt, ui_.screen_fb());
        }
    }

    draw_buttons(items, count);

    active_party = 1;
    while (static_cast<i16>(active_party) <= count && items[active_party - 1] == nullptr) {
        active_party++;
    }
    if (static_cast<i16>(active_party) > count) {
        active_party = 0;
    }

    ui_.cutscenes().flush_input();
    if (menu_open_snd != 0) {
        ui_.play_music(menu_open_snd, 0);
        menu_open_snd = 0;
    }

    ui_.hud().in_menu = 1;
    for (;;) {
        key = ui_.dialogs().poll_input();
        switch (to_key(key)) {
        case Key::UpperR:
        case Key::LowerR:
            if (ui_.unit_card().unit_card_hotkeys) {
                ui_.hud().in_menu = 0;
                return 0xFC;
            }
            break;

        case Key::UpperH:
        case Key::LowerH:
            if (ui_.unit_card().unit_card_hotkeys) {
                ui_.hud().in_menu = 0;
                return 0xFD;
            }
            break;

        case Key::UpperU:
        case Key::LowerU:
            if (ui_.unit_card().unit_card_hotkeys) {
                ui_.hud().in_menu = 0;
                return 0xFE;
            }
            break;

        case Key::Up:
        case Key::NumUp:
            do {
                if (ui_.unit_card().unit_card_hotkeys) {
                    if (active_party == 0xFCU) {
                        active_party = static_cast<u8>(count);
                    } else if (active_party <= 1U) {
                        active_party = 0xFEU;
                    } else {
                        active_party--;
                    }
                } else if (ui_.unit_card().card_mode >= 1U) {
                    if (active_party <= 1U) {
                        active_party = static_cast<u8>(count);
                    } else {
                        active_party--;
                    }
                } else {
                    if (active_party == 0U) {
                        active_party = static_cast<u8>(count);
                    } else {
                        active_party--;
                    }
                }
            } while (active_party != 0U && active_party < 0xFCU && items[active_party - 1] == nullptr);
            draw_sparkle();
            break;

        case Key::Down:
        case Key::NumDown:
            do {
                if (ui_.unit_card().unit_card_hotkeys) {
                    if (active_party == 0xFEU) {
                        active_party = 1;
                    } else if (static_cast<i16>(active_party) == count) {
                        active_party = 0xFCU;
                    } else {
                        active_party++;
                    }
                } else if (ui_.unit_card().card_mode >= 1U) {
                    if (static_cast<i16>(active_party) >= count) {
                        active_party = 1;
                    } else {
                        active_party++;
                    }
                } else {
                    if (static_cast<i16>(active_party) >= count) {
                        active_party = 0;
                    } else {
                        active_party++;
                    }
                }
            } while (active_party != 0U && active_party < 0xFCU && items[active_party - 1] == nullptr);
            draw_sparkle();
            break;

        case Key::MouseLeft:
            sel = hit_test(items, count);
            if (sel != 0xFFU) {
                clear_bar();
                ui_.hud().in_menu = 0;
                return sel;
            }
            break;

        case Key::Enter:
            if (active_party > 0U) {
                flash_item(items, static_cast<i16>(static_cast<i16>(active_party) - 1));
            }
            clear_bar();
            ui_.hud().in_menu = 0;
            return active_party;

        case Key::Esc:
            ui_.dialogs().dialog_cancelled = 1;
            /* fall through */
        case Key::MouseRight:
            clear_bar();
            ui_.hud().in_menu = 0;
            return 0;

        case Key::PgUp:
        case Key::NumPgUp:
            if (flags & 1U) {
                ui_.hud().in_menu = 0;
                return 1;
            }
            break;

        case Key::PgDn:
        case Key::NumPgDn:
            if (flags & 2U) {
                ui_.hud().in_menu = 0;
                return static_cast<u8>(count);
            }
            break;

        default:
            break;
        }
    }
}

/* Paginated wrapper around run() for lists > 9 items. */
u8 MainMenu::run_paged(const char *const *items, i16 count, const char *prompt, u8 *page_ptr)
{
    const char *page_items[10];
    const char *p;
    u8 total_btns;
    u8 nav_flags;
    u8 i;
    u8 first_idx;
    u8 page_count;
    u8 slot_offset;
    u8 sel;

    p = prompt;
    if (count < 10) {
        return run(items, count, prompt, 0);
    }

    for (;;) {
        page_items[0] = "Previous";
        page_items[9] = "Next";

        if (*page_ptr == 0) {
            slot_offset = 0;
            first_idx = 0;
            page_count = 9;
            nav_flags = 2;
            total_btns = 10;
        } else if (static_cast<i16>(static_cast<u16>(*page_ptr) * 8U + 8U) < count) {
            slot_offset = 1;
            first_idx = static_cast<u8>(*page_ptr * 8U + 1U);
            page_count = 8;
            nav_flags = 3;
            total_btns = 10;
        } else {
            slot_offset = 1;
            first_idx = static_cast<u8>(*page_ptr * 8U + 1U);
            page_count = static_cast<u8>(count - first_idx);
            total_btns = static_cast<u8>(page_count + 1U);
            nav_flags = 1;
        }

        for (i = 0; i < page_count; i++) {
            page_items[slot_offset + i] = items[first_idx + i];
        }

        sel = run(page_items, static_cast<i16>(total_btns), p, nav_flags);
        if (sel == 0) {
            return 0;
        }
        if (sel == 0xFEU) {
            return 0xFE;
        }
        if (static_cast<i16>(sel) >= static_cast<i16>(slot_offset) + 1 &&
            static_cast<i16>(sel) < static_cast<i16>(slot_offset) + static_cast<i16>(page_count) + 1) {
            return static_cast<u8>(first_idx + sel - slot_offset);
        }
        if (sel == 1) {
            (*page_ptr)--;
        } else {
            (*page_ptr)++;
        }
    }
}

/* Convenience wrapper starting a paginated menu at page 0. */
u8 MainMenu::run_paged_0(const char *const *items, i16 count, const char *prompt)
{
    u8 page = 0;
    return run_paged(items, count, prompt, &page);
}

} // namespace stronghold
