/*
 * ui_menu.c: Side-panel menus, paginated menus, pause/view buttons, and gold HUD.
 */
#include <stdio.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

static void draw_menu_buttons(GameApp &app, const char *const *items, i16 count);
static void flash_menu_item(GameApp &app, const char *const *items, i16 idx);

/* Busy-wait for `steps` timer ticks (~18.2 Hz). */
void menu_step_time(GameApp &app, i16 steps)
{
    u32 t0;

    app.plat.video.present();
    while (steps-- > 0) {
        t0 = app.plat.input.ticks();
        while (app.plat.input.ticks() == t0) {
            app.plat.input.idle();
        }
    }
}

/* Restores the message frame and clears the bottom bar if not in card mode. */
void menu_clear_bar(GameApp &app)
{
    if (!app.ui.unit_card().card_mode) {
        app.renderer.hud().draw_msg_frame();
        app.renderer.blitter().blit_rle(app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
        app.plat.video.present();
    }
}

/* Draws the Pause / Resume button on the right side panel. */
void menu_update_pause_btn(GameApp &app)
{
    app.hud.vga_fb = app.screen_fb();
    if (!app.engine.world_mut().paused || (app.engine.units().battle_active() && !app.hud.map_overlay_mode)) {
        app.renderer.blitter().blit(app.assets.dialog_btns[0], 0xEB, 0x74, &app.hud.screen_rect, 16, 0);
        app.hud.text_x = 0xF0;
        app.hud.text_y = 0x76;
        app.renderer.font().draw_clipped("Pause", app.assets.font_3, 0x13F, 0xE0);
    } else {
        app.renderer.blitter().blit(app.assets.dialog_btns[1], 0xEB, 0x74, &app.hud.screen_rect, 16, 0);
        app.hud.text_x = 0xF1;
        app.hud.text_y = 0x76;
        app.renderer.font().draw_clipped("Resume", app.assets.font_4, 0x13F, 0xE0);
    }
    app.plat.video.present();
}

/* Flashes the 2D/3D view toggle button and redraws its state. */
void menu_toggle_view_btn(GameApp &app)
{
    app.renderer.blitter().blit(app.assets.hud_buttons[1], 0xDF, 8, &app.hud.screen_rect, 16, 0);
    menu_step_time(app, 3);
    menu_draw_view_btn(app);
}

/* Draws the 2D/3D view toggle button (disabled, 3D, or 2D). */
void menu_draw_view_btn(GameApp &app)
{
    if (!app.engine.kingdom().can_toggle_view(app.engine.config()) || app.engine.config_mut().suppress_msgs) {
        app.renderer.blitter().blit(app.assets.hud_buttons[1], 0xDF, 8, &app.hud.screen_rect, 16, 0);
    } else if (!app.hud.map_overlay_mode) {
        app.renderer.blitter().blit(app.assets.hud_buttons[3], 0xDF, 8, &app.hud.screen_rect, 16, 0);
    } else {
        app.renderer.blitter().blit(app.assets.hud_buttons[2], 0xDF, 8, &app.hud.screen_rect, 16, 0);
    }
    app.plat.video.present();
}

/* Redraws the right side panel, lord name roster, pause & view btns. */
void menu_redraw_world(GameApp &app)
{
    i16 i;
    u8 cls;
    char cls_ch;
    char fit_buf[128];
    char line_buf[128];

    app.renderer.hud().draw_msg_frame();
    app.renderer.blitter().blit_clipped(app.assets.backdrop_sprite, 0, 0, &app.ui.unit_card().side_panel_rect, 0);
    if (!app.engine.config_mut().suppress_msgs) {
        app.renderer.blitter().blit_rle(app.assets.panel_bgs[0], 0x8FA4U, app.screen_fb());
        app.renderer.blitter().blit_rle(app.assets.hud_buttons[6], 0xE249U, app.screen_fb());
        app.hud.vga_fb = app.screen_fb();
        for (i = 0; i < 5; i++) {
            if (app.engine.world_mut().party_exists[i] != -1) {
                app.hud.text_x = 0xEA;
                app.hud.text_y = (u16)(i * 13 + 0x87);
                cls = (u8)app.engine.world_mut().regions[(u8)app.engine.world_mut().party_exists[i]]->char_class;
                if (cls == 0xFFU) {
                    cls_ch = 'F';
                } else {
                    cls_ch = kClassNames[cls][0];
                }
                app.renderer.font().draw_line(AssetStore::sprintf(
                        line_buf,
                        "%s-%c",
                        build_menu_fit_text(
                            fit_buf,
                            app.engine.world_mut().regions[(u8)app.engine.world_mut().party_exists[i]]->name,
                            app.assets.font,
                            0x2A,
                            3
                        ),
                        (int)cls_ch
                    ),
                    app.assets.font,
                    0x13F,
                    0x0E
                );
            }
        }
        menu_update_pause_btn(app);
        menu_draw_view_btn(app);
    } else {
        app.plat.video.present();
    }
}

/* Toggles game pause state (disallowed during active 3D battle). */
void menu_toggle_pause(GameApp &app)
{
    if (!app.engine.units().battle_active() || app.hud.map_overlay_mode) {
        app.engine.world_mut().paused = (u8)(!app.engine.world_mut().paused);
        if (app.engine.world_mut().paused) {
            app.ui.msg_wait().show(
                "Pause. Select 'Resume' to enable game events. Press SPACE for a single game event.",
                app.screen_fb()
            );
        } else {
            app.ui.msg_wait().show(
                "Resume. Game events will now occur normally.",
                app.screen_fb()
            );
        }
        menu_update_pause_btn(app);
    } else {
        app.ui.msg_wait().show("Sorry, you may not pause during a battle.", app.screen_fb());
        app.engine.world_mut().paused = 0;
    }
}

/* Renders up to `count` menu buttons in the right side panel. */
static void draw_menu_buttons(GameApp &app, const char *const *items, i16 count)
{
    i16 i;
    i16 y;
    i16 x;
    const char *label;
    char fit_buf[120];

    app.renderer.blitter().blit_clipped(app.assets.backdrop_sprite, 0, 0, &app.ui.unit_card().side_panel_rect, 0);
    x = 0xEB;
    y = 0x3C;
    for (i = 0; i < count; i++) {
        if (items[i] != NULL) {
            app.renderer.blitter().blit_rle(app.assets.dialog_btns[4], (u16)(x + y * 320), app.screen_fb());
            app.hud.vga_fb = app.screen_fb();
            app.hud.text_x = (u16)(x + 6);
            app.hud.text_y = (u16)(y + 2);
            label = items[i];
            if (label[0] == '%') {
                app.hud.font_mode = 2;
                app.renderer.font().draw_clipped(build_menu_fit_text(fit_buf, label + 1, app.assets.font_4, 0x45, 3),
                    app.assets.font_4,
                    0x13F,
                    0x0F
                );
                app.hud.font_mode = 0;
            } else if (label[0] == '@') {
                app.renderer.font().draw_clipped(build_menu_fit_text(fit_buf, label + 1, app.assets.font_4, 0x45, 3),
                    app.assets.font_4,
                    0x13F,
                    0x0F
                );
            } else {
                app.renderer.font().draw_clipped(build_menu_fit_text(fit_buf, items[i], app.assets.font_4, 0x45, 3),
                    app.assets.font_4,
                    0x13F,
                    0x0F
                );
            }
        }
        y = (i16)(y + 14);
    }
    if (app.hud.menu_gold_reg != 0xFFU) {
        menu_draw_gold_box(app, app.hud.menu_gold_reg);
    }
    app.plat.video.present();
}

/* Draws centered Gold (and optional Fund) figures for a region. */
void menu_draw_gold_box(GameApp &app, u8 reg_idx)
{
    char buf[80];
    u32 gold;
    u32 fund;

    app.hud.vga_fb = app.screen_fb();
    app.hud.text_x = (u16)(0x10EU - ((u16)FontRenderer::measure_str("Gold", (u8 *)app.assets.font) >> 1));
    app.hud.text_y = 0x9C;
    app.renderer.font().draw_line("Gold", app.assets.font, 0x13F, 0xED);

    gold = (u32)app.engine.world_mut().regions[reg_idx]->gold;
    kingdom_fmt_commas(buf, gold);
    app.hud.text_x = (u16)(0x10EU - ((u16)FontRenderer::measure_str(buf, (u8 *)app.assets.font) >> 1));
    app.hud.text_y = 0xA7;
    app.renderer.font().draw_line(buf, app.assets.font, 0x13F, 0xED);

    if (build_menu_get_region_fund(app, reg_idx) != 0UL) {
        app.hud.text_x = (u16)(0x10EU - ((u16)FontRenderer::measure_str("Fund", (u8 *)app.assets.font) >> 1));
        app.hud.text_y = 0xB2;
        app.renderer.font().draw_line("Fund", app.assets.font, 0x13F, 0xED);

        fund = build_menu_get_region_fund(app, reg_idx);
        kingdom_fmt_commas(buf, fund);
        app.hud.text_x = (u16)(0x10EU - ((u16)FontRenderer::measure_str(buf, (u8 *)app.assets.font) >> 1));
        app.hud.text_y = 0xBD;
        app.renderer.font().draw_line(kingdom_fmt_commas(buf, build_menu_get_region_fund(app, reg_idx)),
            app.assets.font,
            0x13F,
            0xED
        );
    }
    app.plat.video.present();
}

/* Briefly draws a button in its pressed state, then releases it. */
void menu_flash_button(GameApp &app, i16 x, i16 y, const char *label)
{
    char fit_buf[80];

    app.hud.vga_fb = app.screen_fb();
    app.renderer.blitter().blit_rle(app.assets.dialog_btns[5], (u16)(x + y * 320), app.screen_fb());
    app.hud.text_x = (u16)(x + 6);
    app.hud.text_y = (u16)(y + 2);
    if (label[0] == '%') {
        app.hud.font_mode = 2;
        app.renderer.font().draw_clipped(build_menu_fit_text(fit_buf, label + 1, app.assets.font_3, 0x45, 3),
            app.assets.font_3,
            0x13F,
            8
        );
        app.hud.font_mode = 0;
    } else if (label[0] == '@') {
        app.renderer.font().draw_clipped(build_menu_fit_text(fit_buf, label + 1, app.assets.font_3, 0x45, 3),
            app.assets.font_3,
            0x13F,
            8
        );
    } else {
        app.renderer.font().draw_line(build_menu_fit_text(fit_buf, label, app.assets.font_3, 0x45, 3),
            app.assets.font_3,
            0x13F,
            8
        );
    }

    menu_step_time(app, 3);

    app.renderer.blitter().blit_rle(app.assets.dialog_btns[4], (u16)(x + y * 320), app.screen_fb());
    app.hud.text_x = (u16)(x + 6);
    app.hud.text_y = (u16)(y + 2);
    if (label[0] == '%') {
        app.hud.font_mode = 2;
        app.renderer.font().draw_clipped(build_menu_fit_text(fit_buf, label + 1, app.assets.font_4, 0x45, 3),
            app.assets.font_4,
            0x13F,
            8
        );
        app.hud.font_mode = 0;
    } else if (label[0] == '@') {
        app.renderer.font().draw_clipped(build_menu_fit_text(fit_buf, label + 1, app.assets.font_4, 0x45, 3),
            app.assets.font_4,
            0x13F,
            8
        );
    } else {
        app.renderer.font().draw_line(build_menu_fit_text(fit_buf, label, app.assets.font_4, 0x45, 3),
            app.assets.font_4,
            0x13F,
            8
        );
    }
    app.plat.video.present();
}

/* Flashes menu button `idx` if it is a regular side-panel button. */
static void flash_menu_item(GameApp &app, const char *const *items, i16 idx)
{
    i16 x;
    i16 y;

    if (idx < 0xFA) {
        x = 0xEB;
        y = (i16)(idx * 14 + 0x3C);
        menu_flash_button(app, x, y, items[idx]);
    }
}

/* Positions and draws the sparkle cursor on the active menu button. */
void menu_draw_sparkle(GameApp &app)
{
    app.hud.sparkle_suppress = 0;
    app.ui.dialogs().sparkle_tick = 0;
    app.hud.sparkle_frame = 1;

    if (app.hud.active_party == 0) {
        app.engine.battle_mut().sel_ent_x = 3;
        app.engine.battle_mut().sel_ent_y = 0xB0;
    } else if (app.hud.active_party < 0x7FU || !app.ui.unit_card().unit_card_hotkeys) {
        app.engine.battle_mut().sel_ent_x = 0xE7;
        app.engine.battle_mut().sel_ent_y = (i16)((u16)app.hud.active_party * 14U + 0x2BU);
    } else {
        app.engine.battle_mut().sel_ent_x = (i16)(((i16)app.hud.active_party - 0xFC) * 0x44 + 10);
        app.engine.battle_mut().sel_ent_y = 0xB0;
    }

    app.ui.dialogs().set_sparkle_save_buf(app.renderer.blitter().capture_rle(app.screen_fb(),
        app.engine.battle_mut().sel_ent_x,
        app.engine.battle_mut().sel_ent_y,
        (i16)(app.engine.battle_mut().sel_ent_x + 13),
        (i16)(app.engine.battle_mut().sel_ent_y + 9)
    ));
    app.renderer.blitter().blit_rle(app.assets.star_sparkle[0],
        (u16)(app.engine.battle_mut().sel_ent_x + app.engine.battle_mut().sel_ent_y * 320),
        app.screen_fb()
    );
    app.plat.video.present();
    if (!app.cursor.drag) {
        app.play_sfx(0, 1, hud_x_to_pan(app.engine.battle_mut().sel_ent_x));
    }
}

/* Maps a mouse click to a menu selection, card button, or map click. */
u8 menu_hit_test(GameApp &app, const char *const *items, i16 count)
{
    u16 idx;

    if (!app.ui.unit_card().card_mode && !app.cursor.drag &&
        app.cursor.view_x >= 9 && app.cursor.view_x <= 0x18 &&
        app.cursor.view_y >= 0xB5) {
        return 0;
    }

    if (!app.cursor.drag &&
        app.cursor.view_x >= 0xEB && app.cursor.view_y >= 0x3C &&
        app.cursor.view_x <= 0x138) {
        idx = (u16)((app.cursor.view_y - 0x3CU) / 14U);
        if ((i16)idx < count && ((app.cursor.view_y - 0x3CU) % 14U) < 12U &&
            items[idx] != NULL) {
            flash_menu_item(app, items, (i16)idx);
            app.hud.active_party = (u8)(idx + 1U);
            return (u8)(idx + 1U);
        }
    }

    if (!app.cursor.drag && app.ui.unit_card().unit_card_hotkeys &&
        app.cursor.view_x >= 0x10 && app.cursor.view_y >= 0xB3 &&
        app.cursor.view_y <= 0xBE) {
        idx = (u16)((app.cursor.view_x - 0x10U) / 0x44U);
        if (idx < 3U && ((app.cursor.view_x - 0x10U) % 0x44U) < 0x43U) {
            app.hud.active_party = (u8)(idx + 0xFCU);
            return (u8)(idx + 0xFCU);
        }
    }

    if (app.hud.menu_allow_map_click && !app.cursor.drag &&
        app.cursor.view_x >= 0x0C && app.cursor.view_x <= 0xDE &&
        app.cursor.view_y >= 7 && app.cursor.view_y <= 0x96) {
        menu_redraw_world(app);
        render2d_click_overview(app, (i16)((app.cursor.view_x - 0x0CU) >> 1), (i16)(app.cursor.view_y - 7U), 1);
        return 0xFE;
    }

    if (app.hud.menu_allow_map_click && !app.cursor.drag &&
        app.cursor.view_x >= 0xEF && app.cursor.view_x <= 0x134 &&
        app.cursor.view_y >= 7 && app.cursor.view_y <= 0x36) {
        menu_redraw_world(app);
        minimap_click(app, (i16)((app.cursor.view_x - 0xEFU) >> 1), (i16)(app.cursor.view_y - 7U), 1);
        return 0xFE;
    }

    return 0xFF;
}

/* Displays a side-panel menu and runs its keyboard/mouse input loop. */
u8 menu_run(GameApp &app, const char *const *items, i16 count, const char *prompt, u8 flags)
{
    u16 key;
    u8 sel;

    app.ui.dialogs().dialog_cancelled = 0;
    if (prompt != NULL) {
        if (app.ui.unit_card().card_mode) {
            app.ui.unit_card().msg(prompt);
        } else {
            app.ui.msg_wait().show(prompt, app.screen_fb());
        }
    }

    draw_menu_buttons(app, items, count);

    app.hud.active_party = 1;
    while ((i16)app.hud.active_party <= count && items[app.hud.active_party - 1] == NULL) {
        app.hud.active_party++;
    }
    if ((i16)app.hud.active_party > count) {
        app.hud.active_party = 0;
    }

    app.ui.cutscenes().flush_input();
    if (app.hud.menu_open_snd != 0) {
        app.play_music(app.hud.menu_open_snd, 0);
        app.hud.menu_open_snd = 0;
    }

    app.hud.in_menu = 1;
    for (;;) {
        key = app.ui.dialogs().poll_input();
        switch (to_key(key)) {
        case Key::UpperR:
        case Key::LowerR:
            if (app.ui.unit_card().unit_card_hotkeys) {
                app.hud.in_menu = 0;
                return 0xFC;
            }
            break;

        case Key::UpperH:
        case Key::LowerH:
            if (app.ui.unit_card().unit_card_hotkeys) {
                app.hud.in_menu = 0;
                return 0xFD;
            }
            break;

        case Key::UpperU:
        case Key::LowerU:
            if (app.ui.unit_card().unit_card_hotkeys) {
                app.hud.in_menu = 0;
                return 0xFE;
            }
            break;

        case Key::Up:
        case Key::NumUp:
            do {
                if (app.ui.unit_card().unit_card_hotkeys) {
                    if (app.hud.active_party == 0xFCU) {
                        app.hud.active_party = (u8)count;
                    } else if (app.hud.active_party <= 1U) {
                        app.hud.active_party = 0xFEU;
                    } else {
                        app.hud.active_party--;
                    }
                } else if (app.ui.unit_card().card_mode >= 1U) {
                    if (app.hud.active_party <= 1U) {
                        app.hud.active_party = (u8)count;
                    } else {
                        app.hud.active_party--;
                    }
                } else {
                    if (app.hud.active_party == 0U) {
                        app.hud.active_party = (u8)count;
                    } else {
                        app.hud.active_party--;
                    }
                }
            } while (app.hud.active_party != 0U && app.hud.active_party < 0xFCU && items[app.hud.active_party - 1] == NULL);
            menu_draw_sparkle(app);
            break;

        case Key::Down:
        case Key::NumDown:
            do {
                if (app.ui.unit_card().unit_card_hotkeys) {
                    if (app.hud.active_party == 0xFEU) {
                        app.hud.active_party = 1;
                    } else if ((i16)app.hud.active_party == count) {
                        app.hud.active_party = 0xFCU;
                    } else {
                        app.hud.active_party++;
                    }
                } else if (app.ui.unit_card().card_mode >= 1U) {
                    if ((i16)app.hud.active_party >= count) {
                        app.hud.active_party = 1;
                    } else {
                        app.hud.active_party++;
                    }
                } else {
                    if ((i16)app.hud.active_party >= count) {
                        app.hud.active_party = 0;
                    } else {
                        app.hud.active_party++;
                    }
                }
            } while (app.hud.active_party != 0U && app.hud.active_party < 0xFCU && items[app.hud.active_party - 1] == NULL);
            menu_draw_sparkle(app);
            break;

        case Key::MouseLeft:
            sel = menu_hit_test(app, items, count);
            if (sel != 0xFFU) {
                menu_clear_bar(app);
                app.hud.in_menu = 0;
                return sel;
            }
            break;

        case Key::Enter:
            if (app.hud.active_party > 0U) {
                flash_menu_item(app, items, (i16)((i16)app.hud.active_party - 1));
            }
            menu_clear_bar(app);
            app.hud.in_menu = 0;
            return app.hud.active_party;

        case Key::Esc:
            app.ui.dialogs().dialog_cancelled = 1;
            /* fall through */
        case Key::MouseRight:
            menu_clear_bar(app);
            app.hud.in_menu = 0;
            return 0;

        case Key::PgUp:
        case Key::NumPgUp:
            if (flags & 1U) {
                app.hud.in_menu = 0;
                return 1;
            }
            break;

        case Key::PgDn:
        case Key::NumPgDn:
            if (flags & 2U) {
                app.hud.in_menu = 0;
                return (u8)count;
            }
            break;

        default:
            break;
        }
    }
}

/* Paginated wrapper around menu_run for lists > 9 items. */
u8 menu_run_paged(GameApp &app, const char *const *items, i16 count, const char *prompt, u8 *page_ptr)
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
        return menu_run(app, items, count, prompt, 0);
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
        } else if ((i16)((u16)*page_ptr * 8U + 8U) < count) {
            slot_offset = 1;
            first_idx = (u8)(*page_ptr * 8U + 1U);
            page_count = 8;
            nav_flags = 3;
            total_btns = 10;
        } else {
            slot_offset = 1;
            first_idx = (u8)(*page_ptr * 8U + 1U);
            page_count = (u8)(count - first_idx);
            total_btns = (u8)(page_count + 1U);
            nav_flags = 1;
        }

        for (i = 0; i < page_count; i++) {
            page_items[slot_offset + i] = items[first_idx + i];
        }

        sel = menu_run(app, page_items, (i16)total_btns, p, nav_flags);
        if (sel == 0) {
            return 0;
        }
        if (sel == 0xFEU) {
            return 0xFE;
        }
        if ((i16)sel >= (i16)slot_offset + 1 &&
            (i16)sel < (i16)slot_offset + (i16)page_count + 1) {
            return (u8)(first_idx + sel - slot_offset);
        }
        if (sel == 1) {
            (*page_ptr)--;
        } else {
            (*page_ptr)++;
        }
    }
}

/* Convenience wrapper starting a paginated menu at page 0. */
u8 menu_run_paged_0(GameApp &app, const char *const *items, i16 count, const char *prompt)
{
    u8 page = 0;
    return menu_run_paged(app, items, count, prompt, &page);
}

} // namespace stronghold
