/*
 * ui_menu.c: Side-panel menus, paginated menus, pause/view buttons, and gold HUD.
 */
#include <stdio.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

static void draw_menu_buttons(const char *const *items, i16 count);
static void flash_menu_item(const char *const *items, i16 idx);

/* Busy-wait for `steps` timer ticks (~18.2 Hz). */
void menu_step_time(i16 steps)
{
    u32 t0;

    plat_video_present();
    while (steps-- > 0) {
        t0 = plat_ticks();
        while (plat_ticks() == t0) {
            plat_idle();
        }
    }
}

/* Restores the message frame and clears the bottom bar if not in card mode. */
void menu_clear_bar(void)
{
    if (!g_card_mode) {
        stronghold_draw_msg_frame();
        sprite_blit_rle(engine_ctx().assets.msg_box_sprite, 0xC31DU, g_screen_fb);
        plat_video_present();
    }
}

/* Draws the Pause / Resume button on the right side panel. */
void menu_update_pause_btn(void)
{
    g_vga_fb = g_screen_fb;
    if (!engine_ctx().world.paused || (unit_battle_active() && !g_map_overlay_mode)) {
        sprite_blit(engine_ctx().assets.dialog_btns[0], 0xEB, 0x74, &g_screen_rect, 16, 0);
        g_text_x = 0xF0;
        g_text_y = 0x76;
        font_draw_clipped("Pause", engine_ctx().assets.font_3, 0x13F, 0xE0);
    } else {
        sprite_blit(engine_ctx().assets.dialog_btns[1], 0xEB, 0x74, &g_screen_rect, 16, 0);
        g_text_x = 0xF1;
        g_text_y = 0x76;
        font_draw_clipped("Resume", engine_ctx().assets.font_4, 0x13F, 0xE0);
    }
    plat_video_present();
}

/* Flashes the 2D/3D view toggle button and redraws its state. */
void menu_toggle_view_btn(void)
{
    sprite_blit(engine_ctx().assets.hud_buttons[1], 0xDF, 8, &g_screen_rect, 16, 0);
    menu_step_time(3);
    menu_draw_view_btn();
}

/* Draws the 2D/3D view toggle button (disabled, 3D, or 2D). */
void menu_draw_view_btn(void)
{
    if (!hud_can_toggle_view() || g_suppress_msgs) {
        sprite_blit(engine_ctx().assets.hud_buttons[1], 0xDF, 8, &g_screen_rect, 16, 0);
    } else if (!g_map_overlay_mode) {
        sprite_blit(engine_ctx().assets.hud_buttons[3], 0xDF, 8, &g_screen_rect, 16, 0);
    } else {
        sprite_blit(engine_ctx().assets.hud_buttons[2], 0xDF, 8, &g_screen_rect, 16, 0);
    }
    plat_video_present();
}

/* Redraws the right side panel, lord name roster, pause & view btns. */
void menu_redraw_world(void)
{
    i16 i;
    u8 cls;
    char cls_ch;
    char fit_buf[128];
    char line_buf[128];

    stronghold_draw_msg_frame();
    sprite_blit_clipped(engine_ctx().assets.backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    if (!g_suppress_msgs) {
        sprite_blit_rle(engine_ctx().assets.panel_bgs[0], 0x8FA4U, g_screen_fb);
        sprite_blit_rle(engine_ctx().assets.hud_buttons[6], 0xE249U, g_screen_fb);
        g_vga_fb = g_screen_fb;
        for (i = 0; i < 5; i++) {
            if (engine_ctx().world.party_exists[i] != -1) {
                g_text_x = 0xEA;
                g_text_y = (u16)(i * 13 + 0x87);
                cls = (u8)engine_ctx().world.regions[(u8)engine_ctx().world.party_exists[i]]->char_class;
                if (cls == 0xFFU) {
                    cls_ch = 'F';
                } else {
                    cls_ch = kClassNames[cls][0];
                }
                font_draw_line(
                    res_sprintf(
                        line_buf,
                        "%s-%c",
                        build_menu_fit_text(
                            fit_buf,
                            engine_ctx().world.regions[(u8)engine_ctx().world.party_exists[i]]->name,
                            engine_ctx().assets.font,
                            0x2A,
                            3
                        ),
                        (int)cls_ch
                    ),
                    engine_ctx().assets.font,
                    0x13F,
                    0x0E
                );
            }
        }
        menu_update_pause_btn();
        menu_draw_view_btn();
    } else {
        plat_video_present();
    }
}

/* Toggles game pause state (disallowed during active 3D battle). */
void menu_toggle_pause(void)
{
    if (!unit_battle_active() || g_map_overlay_mode) {
        engine_ctx().world.paused = (u8)(!engine_ctx().world.paused);
        if (engine_ctx().world.paused) {
            msg_show(
                "Pause. Select 'Resume' to enable game events. Press SPACE for a single game event.",
                g_screen_fb
            );
        } else {
            msg_show(
                "Resume. Game events will now occur normally.",
                g_screen_fb
            );
        }
        menu_update_pause_btn();
    } else {
        msg_show("Sorry, you may not pause during a battle.", g_screen_fb);
        engine_ctx().world.paused = 0;
    }
}

/* Renders up to `count` menu buttons in the right side panel. */
static void draw_menu_buttons(const char *const *items, i16 count)
{
    i16 i;
    i16 y;
    i16 x;
    const char *label;
    char fit_buf[120];

    sprite_blit_clipped(engine_ctx().assets.backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    x = 0xEB;
    y = 0x3C;
    for (i = 0; i < count; i++) {
        if (items[i] != NULL) {
            sprite_blit_rle(engine_ctx().assets.dialog_btns[4], (u16)(x + y * 320), g_screen_fb);
            g_vga_fb = g_screen_fb;
            g_text_x = (u16)(x + 6);
            g_text_y = (u16)(y + 2);
            label = items[i];
            if (label[0] == '%') {
                g_font_mode = 2;
                font_draw_clipped(
                    build_menu_fit_text(fit_buf, label + 1, engine_ctx().assets.font_4, 0x45, 3),
                    engine_ctx().assets.font_4,
                    0x13F,
                    0x0F
                );
                g_font_mode = 0;
            } else if (label[0] == '@') {
                font_draw_clipped(
                    build_menu_fit_text(fit_buf, label + 1, engine_ctx().assets.font_4, 0x45, 3),
                    engine_ctx().assets.font_4,
                    0x13F,
                    0x0F
                );
            } else {
                font_draw_clipped(
                    build_menu_fit_text(fit_buf, items[i], engine_ctx().assets.font_4, 0x45, 3),
                    engine_ctx().assets.font_4,
                    0x13F,
                    0x0F
                );
            }
        }
        y = (i16)(y + 14);
    }
    if (g_menu_gold_reg != 0xFFU) {
        menu_draw_gold_box(g_menu_gold_reg);
    }
    plat_video_present();
}

/* Draws centered Gold (and optional Fund) figures for a region. */
void menu_draw_gold_box(u8 reg_idx)
{
    char buf[80];
    u32 gold;
    u32 fund;

    g_vga_fb = g_screen_fb;
    g_text_x = (u16)(0x10EU - ((u16)font_measure_str("Gold", (u8 *)engine_ctx().assets.font) >> 1));
    g_text_y = 0x9C;
    font_draw_line("Gold", engine_ctx().assets.font, 0x13F, 0xED);

    gold = (u32)engine_ctx().world.regions[reg_idx]->gold;
    kingdom_fmt_commas(buf, gold);
    g_text_x = (u16)(0x10EU - ((u16)font_measure_str(buf, (u8 *)engine_ctx().assets.font) >> 1));
    g_text_y = 0xA7;
    font_draw_line(buf, engine_ctx().assets.font, 0x13F, 0xED);

    if (build_menu_get_region_fund(reg_idx) != 0UL) {
        g_text_x = (u16)(0x10EU - ((u16)font_measure_str("Fund", (u8 *)engine_ctx().assets.font) >> 1));
        g_text_y = 0xB2;
        font_draw_line("Fund", engine_ctx().assets.font, 0x13F, 0xED);

        fund = build_menu_get_region_fund(reg_idx);
        kingdom_fmt_commas(buf, fund);
        g_text_x = (u16)(0x10EU - ((u16)font_measure_str(buf, (u8 *)engine_ctx().assets.font) >> 1));
        g_text_y = 0xBD;
        font_draw_line(
            kingdom_fmt_commas(buf, build_menu_get_region_fund(reg_idx)),
            engine_ctx().assets.font,
            0x13F,
            0xED
        );
    }
    plat_video_present();
}

/* Briefly draws a button in its pressed state, then releases it. */
void menu_flash_button(i16 x, i16 y, const char *label)
{
    char fit_buf[80];

    g_vga_fb = g_screen_fb;
    sprite_blit_rle(engine_ctx().assets.dialog_btns[5], (u16)(x + y * 320), g_screen_fb);
    g_text_x = (u16)(x + 6);
    g_text_y = (u16)(y + 2);
    if (label[0] == '%') {
        g_font_mode = 2;
        font_draw_clipped(
            build_menu_fit_text(fit_buf, label + 1, engine_ctx().assets.font_3, 0x45, 3),
            engine_ctx().assets.font_3,
            0x13F,
            8
        );
        g_font_mode = 0;
    } else if (label[0] == '@') {
        font_draw_clipped(
            build_menu_fit_text(fit_buf, label + 1, engine_ctx().assets.font_3, 0x45, 3),
            engine_ctx().assets.font_3,
            0x13F,
            8
        );
    } else {
        font_draw_line(
            build_menu_fit_text(fit_buf, label, engine_ctx().assets.font_3, 0x45, 3),
            engine_ctx().assets.font_3,
            0x13F,
            8
        );
    }

    menu_step_time(3);

    sprite_blit_rle(engine_ctx().assets.dialog_btns[4], (u16)(x + y * 320), g_screen_fb);
    g_text_x = (u16)(x + 6);
    g_text_y = (u16)(y + 2);
    if (label[0] == '%') {
        g_font_mode = 2;
        font_draw_clipped(
            build_menu_fit_text(fit_buf, label + 1, engine_ctx().assets.font_4, 0x45, 3),
            engine_ctx().assets.font_4,
            0x13F,
            8
        );
        g_font_mode = 0;
    } else if (label[0] == '@') {
        font_draw_clipped(
            build_menu_fit_text(fit_buf, label + 1, engine_ctx().assets.font_4, 0x45, 3),
            engine_ctx().assets.font_4,
            0x13F,
            8
        );
    } else {
        font_draw_line(
            build_menu_fit_text(fit_buf, label, engine_ctx().assets.font_4, 0x45, 3),
            engine_ctx().assets.font_4,
            0x13F,
            8
        );
    }
    plat_video_present();
}

/* Flashes menu button `idx` if it is a regular side-panel button. */
static void flash_menu_item(const char *const *items, i16 idx)
{
    i16 x;
    i16 y;

    if (idx < 0xFA) {
        x = 0xEB;
        y = (i16)(idx * 14 + 0x3C);
        menu_flash_button(x, y, items[idx]);
    }
}

/* Positions and draws the sparkle cursor on the active menu button. */
void menu_draw_sparkle(void)
{
    g_sparkle_suppress = 0;
    g_sparkle_tick = 0;
    g_sparkle_frame = 1;

    if (g_active_party == 0) {
        engine_ctx().battle.sel_ent_x = 3;
        engine_ctx().battle.sel_ent_y = 0xB0;
    } else if (g_active_party < 0x7FU || !g_unit_card_hotkeys) {
        engine_ctx().battle.sel_ent_x = 0xE7;
        engine_ctx().battle.sel_ent_y = (i16)((u16)g_active_party * 14U + 0x2BU);
    } else {
        engine_ctx().battle.sel_ent_x = (i16)(((i16)g_active_party - 0xFC) * 0x44 + 10);
        engine_ctx().battle.sel_ent_y = 0xB0;
    }

    if (g_sparkle_save_buf != NULL) {
        res_free(g_sparkle_save_buf);
    }
    g_sparkle_save_buf = sprite_capture_rle(
        g_screen_fb,
        engine_ctx().battle.sel_ent_x,
        engine_ctx().battle.sel_ent_y,
        (i16)(engine_ctx().battle.sel_ent_x + 13),
        (i16)(engine_ctx().battle.sel_ent_y + 9)
    );
    sprite_blit_rle(
        engine_ctx().assets.star_sparkle[0],
        (u16)(engine_ctx().battle.sel_ent_x + engine_ctx().battle.sel_ent_y * 320),
        g_screen_fb
    );
    plat_video_present();
    if (!engine_ctx().cursor.drag) {
        audio_play_sfx_pan(0, 1, hud_x_to_pan(engine_ctx().battle.sel_ent_x));
    }
}

/* Maps a mouse click to a menu selection, card button, or map click. */
u8 menu_hit_test(const char *const *items, i16 count)
{
    u16 idx;

    if (!g_card_mode && !engine_ctx().cursor.drag &&
        engine_ctx().cursor.view_x >= 9 && engine_ctx().cursor.view_x <= 0x18 &&
        engine_ctx().cursor.view_y >= 0xB5) {
        return 0;
    }

    if (!engine_ctx().cursor.drag &&
        engine_ctx().cursor.view_x >= 0xEB && engine_ctx().cursor.view_y >= 0x3C &&
        engine_ctx().cursor.view_x <= 0x138) {
        idx = (u16)((engine_ctx().cursor.view_y - 0x3CU) / 14U);
        if ((i16)idx < count && ((engine_ctx().cursor.view_y - 0x3CU) % 14U) < 12U &&
            items[idx] != NULL) {
            flash_menu_item(items, (i16)idx);
            g_active_party = (u8)(idx + 1U);
            return (u8)(idx + 1U);
        }
    }

    if (!engine_ctx().cursor.drag && g_unit_card_hotkeys &&
        engine_ctx().cursor.view_x >= 0x10 && engine_ctx().cursor.view_y >= 0xB3 &&
        engine_ctx().cursor.view_y <= 0xBE) {
        idx = (u16)((engine_ctx().cursor.view_x - 0x10U) / 0x44U);
        if (idx < 3U && ((engine_ctx().cursor.view_x - 0x10U) % 0x44U) < 0x43U) {
            g_active_party = (u8)(idx + 0xFCU);
            return (u8)(idx + 0xFCU);
        }
    }

    if (g_menu_allow_map_click && !engine_ctx().cursor.drag &&
        engine_ctx().cursor.view_x >= 0x0C && engine_ctx().cursor.view_x <= 0xDE &&
        engine_ctx().cursor.view_y >= 7 && engine_ctx().cursor.view_y <= 0x96) {
        menu_redraw_world();
        render2d_click_overview((i16)((engine_ctx().cursor.view_x - 0x0CU) >> 1), (i16)(engine_ctx().cursor.view_y - 7U), 1);
        return 0xFE;
    }

    if (g_menu_allow_map_click && !engine_ctx().cursor.drag &&
        engine_ctx().cursor.view_x >= 0xEF && engine_ctx().cursor.view_x <= 0x134 &&
        engine_ctx().cursor.view_y >= 7 && engine_ctx().cursor.view_y <= 0x36) {
        menu_redraw_world();
        minimap_click((i16)((engine_ctx().cursor.view_x - 0xEFU) >> 1), (i16)(engine_ctx().cursor.view_y - 7U), 1);
        return 0xFE;
    }

    return 0xFF;
}

/* Displays a side-panel menu and runs its keyboard/mouse input loop. */
u8 menu_run(const char *const *items, i16 count, const char *prompt, u8 flags)
{
    u16 key;
    u8 sel;

    g_dialog_cancelled = 0;
    if (prompt != NULL) {
        if (g_card_mode) {
            unit_card_msg(prompt);
        } else {
            msg_show(prompt, g_screen_fb);
        }
    }

    draw_menu_buttons(items, count);

    g_active_party = 1;
    while ((i16)g_active_party <= count && items[g_active_party - 1] == NULL) {
        g_active_party++;
    }
    if ((i16)g_active_party > count) {
        g_active_party = 0;
    }

    cutscene_flush_input();
    if (g_menu_open_snd != 0) {
        audio_play_music(g_menu_open_snd, 0);
        g_menu_open_snd = 0;
    }

    g_in_menu = 1;
    for (;;) {
        key = dialog_poll_input();
        switch (key) {
        case KEY_UPPER_R:
        case KEY_LOWER_R:
            if (g_unit_card_hotkeys) {
                g_in_menu = 0;
                return 0xFC;
            }
            break;

        case KEY_UPPER_H:
        case KEY_LOWER_H:
            if (g_unit_card_hotkeys) {
                g_in_menu = 0;
                return 0xFD;
            }
            break;

        case KEY_UPPER_U:
        case KEY_LOWER_U:
            if (g_unit_card_hotkeys) {
                g_in_menu = 0;
                return 0xFE;
            }
            break;

        case KEY_UP:
        case KEY_NUM_UP:
            do {
                if (g_unit_card_hotkeys) {
                    if (g_active_party == 0xFCU) {
                        g_active_party = (u8)count;
                    } else if (g_active_party <= 1U) {
                        g_active_party = 0xFEU;
                    } else {
                        g_active_party--;
                    }
                } else if (g_card_mode >= 1U) {
                    if (g_active_party <= 1U) {
                        g_active_party = (u8)count;
                    } else {
                        g_active_party--;
                    }
                } else {
                    if (g_active_party == 0U) {
                        g_active_party = (u8)count;
                    } else {
                        g_active_party--;
                    }
                }
            } while (g_active_party != 0U && g_active_party < 0xFCU && items[g_active_party - 1] == NULL);
            menu_draw_sparkle();
            break;

        case KEY_DOWN:
        case KEY_NUM_DOWN:
            do {
                if (g_unit_card_hotkeys) {
                    if (g_active_party == 0xFEU) {
                        g_active_party = 1;
                    } else if ((i16)g_active_party == count) {
                        g_active_party = 0xFCU;
                    } else {
                        g_active_party++;
                    }
                } else if (g_card_mode >= 1U) {
                    if ((i16)g_active_party >= count) {
                        g_active_party = 1;
                    } else {
                        g_active_party++;
                    }
                } else {
                    if ((i16)g_active_party >= count) {
                        g_active_party = 0;
                    } else {
                        g_active_party++;
                    }
                }
            } while (g_active_party != 0U && g_active_party < 0xFCU && items[g_active_party - 1] == NULL);
            menu_draw_sparkle();
            break;

        case KEY_MOUSE_LEFT:
            sel = menu_hit_test(items, count);
            if (sel != 0xFFU) {
                menu_clear_bar();
                g_in_menu = 0;
                return sel;
            }
            break;

        case KEY_ENTER:
            if (g_active_party > 0U) {
                flash_menu_item(items, (i16)((i16)g_active_party - 1));
            }
            menu_clear_bar();
            g_in_menu = 0;
            return g_active_party;

        case KEY_ESC:
            g_dialog_cancelled = 1;
            /* fall through */
        case KEY_MOUSE_RIGHT:
            menu_clear_bar();
            g_in_menu = 0;
            return 0;

        case KEY_PGUP:
        case KEY_NUM_PGUP:
            if (flags & 1U) {
                g_in_menu = 0;
                return 1;
            }
            break;

        case KEY_PGDN:
        case KEY_NUM_PGDN:
            if (flags & 2U) {
                g_in_menu = 0;
                return (u8)count;
            }
            break;
        }
    }
}

/* Paginated wrapper around menu_run for lists > 9 items. */
u8 menu_run_paged(const char *const *items, i16 count, const char *prompt, u8 *page_ptr)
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
        return menu_run(items, count, prompt, 0);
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

        sel = menu_run(page_items, (i16)total_btns, p, nav_flags);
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
u8 menu_run_paged_0(const char *const *items, i16 count, const char *prompt)
{
    u8 page = 0;
    return menu_run_paged(items, count, prompt, &page);
}

} // namespace stronghold
