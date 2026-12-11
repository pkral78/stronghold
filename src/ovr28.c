/*
 * OVR_28: Side-panel menus, paginated menus, pause/view buttons, and gold HUD.
 * Original overlay 28 (seg 0x5d77, 5,454 bytes, 16 functions).
 */
#include <stdio.h>
#include "strong.h"
#include "globals.h"

/* Forward declarations for static helpers */
static void far draw_menu_buttons(char far * far *items, int count);
static void far flash_menu_item(char far * far *items, int idx);

/* ------------------------------------------------------------------ *
 * 0000: ovr28_step_time  (thunk 08)                                  *
 * Busy-wait for `steps` BIOS timer ticks (~18.2 Hz).                 *
 * ------------------------------------------------------------------ */
void far ovr28_step_time(int steps)
{
    dword t0;

    while (steps--) {
        t0 = *g_bios_ticks;
        while (*g_bios_ticks == t0) {
        }
    }
}

/* ------------------------------------------------------------------ *
 * 0048: ovr28_clear_menu_bar  (thunk 09)                             *
 * Restores the message frame and clears the bottom bar if not in     *
 * card mode.                                                         *
 * ------------------------------------------------------------------ */
void far ovr28_clear_menu_bar(void)
{
    if (!g_card_mode) {
        ovr18_draw_msg_frame();
        ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, VGA_SEG);
    }
}

/* ------------------------------------------------------------------ *
 * 007e: ovr28_update_pause_btn  (thunk 10)                           *
 * Draws the Pause / Resume button on the right side panel.           *
 * ------------------------------------------------------------------ */
void far ovr28_update_pause_btn(void)
{
    g_vga_seg = VGA_SEG;
    if (!g_paused || (ovr15_battle_active() && !g_map_overlay_mode)) {
        ovr06_blit(g_res_926c[0], 0xEB, 0x74, &g_screen_rect, 16, 0);
        g_text_x = 0xF0;
        g_text_y = 0x76;
        ovr02_draw_clipped("Pause", g_font_3, 0x13F, 0xE0);
    } else {
        ovr06_blit(g_res_926c[1], 0xEB, 0x74, &g_screen_rect, 16, 0);
        g_text_x = 0xF1;
        g_text_y = 0x76;
        ovr02_draw_clipped("Resume", g_font_4, 0x13F, 0xE0);
    }
}

/* ------------------------------------------------------------------ *
 * 0176: ovr28_toggle_view_btn  (thunk 05)                            *
 * Flashes the 2D/3D view toggle button and redraws its state.        *
 * ------------------------------------------------------------------ */
void far ovr28_toggle_view_btn(void)
{
    ovr06_blit(g_res_89a9[1], 0xDF, 8, &g_screen_rect, 16, 0);
    ovr28_step_time(3);
    ovr28_draw_view_btn();
}

/* ------------------------------------------------------------------ *
 * 01af: ovr28_draw_view_btn  (thunk 04)                              *
 * Draws the 2D/3D view toggle button (disabled, 3D, or 2D).          *
 * ------------------------------------------------------------------ */
void far ovr28_draw_view_btn(void)
{
    if (!ovr01_can_toggle_view() || g_suppress_msgs) {
        ovr06_blit(g_res_89a9[1], 0xDF, 8, &g_screen_rect, 16, 0);
    } else if (!g_map_overlay_mode) {
        ovr06_blit(g_res_89a9[3], 0xDF, 8, &g_screen_rect, 16, 0);
    } else {
        ovr06_blit(g_res_89a9[2], 0xDF, 8, &g_screen_rect, 16, 0);
    }
}

/* ------------------------------------------------------------------ *
 * 0251: ovr28_redraw_world  (thunk 11)                               *
 * Redraws the right side panel, lord name roster, pause & view btns. *
 * ------------------------------------------------------------------ */
void far ovr28_redraw_world(void)
{
    int i;
    byte cls;
    char cls_ch;
    char fit_buf[128];
    char line_buf[128];

    ovr18_draw_msg_frame();
    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    if (!g_suppress_msgs) {
        ovr06_blit_rle(g_res_89f5[0], 0x8FA4U, VGA_SEG);
        ovr06_blit_rle(g_res_89a9[6], 0xE249U, VGA_SEG);
        for (i = 0; i < 5; i++) {
            if (g_party_exists[i] != -1) {
                g_text_x = 0xEA;
                g_text_y = i * 13 + 0x87;
                cls = ((byte far *)g_temp_allocs[(byte)g_party_exists[i]])[0x2F];
                if (cls == 0xFF) {
                    cls_ch = 'F';
                } else {
                    cls_ch = g_class_names[cls][0];
                }
                ovr02_draw_line(
                    ovr17_vsprintf_ret(
                        line_buf,
                        "%s-%c",
                        ovr45_fit_text(
                            fit_buf,
                            (char far *)g_temp_allocs[(byte)g_party_exists[i]],
                            g_font,
                            0x2A,
                            3
                        ),
                        (int)cls_ch
                    ),
                    g_font,
                    0x13F,
                    0x0E
                );
            }
        }
        ovr28_update_pause_btn();
        ovr28_draw_view_btn();
    }
}

/* ------------------------------------------------------------------ *
 * 03d3: ovr28_toggle_pause  (thunk 03)                               *
 * Toggles game pause state (disallowed during active 3D battle).     *
 * ------------------------------------------------------------------ */
void far ovr28_toggle_pause(void)
{
    if (!ovr15_battle_active() || g_map_overlay_mode) {
        g_paused = !g_paused;
        if (g_paused) {
            ovr02_show_msg(
                "Pause. Select 'Resume' to enable game events. Press SPACE for a single game event.",
                VGA_SEG
            );
        } else {
            ovr02_show_msg(
                "Resume. Game events will now occur normally.",
                VGA_SEG
            );
        }
        ovr28_update_pause_btn();
    } else {
        ovr02_show_msg("Sorry, you may not pause during a battle.", VGA_SEG);
        g_paused = 0;
    }
}

/* ------------------------------------------------------------------ *
 * 0456: draw_menu_buttons  (static)                                  *
 * Renders up to `count` menu buttons in the right side panel.        *
 * ------------------------------------------------------------------ */
static void far draw_menu_buttons(char far * far *items, int count)
{
    int i;
    int y;
    int x;
    char far *label;
    char fit_buf[120];

    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    x = 0xEB;
    y = 0x3C;
    for (i = 0; i < count; i++) {
        if (items[i] != NULL) {
            ovr06_blit_rle(g_res_926c[4], (word)(x + y * 320), VGA_SEG);
            g_vga_seg = VGA_SEG;
            g_text_x = x + 6;
            g_text_y = y + 2;
            label = items[i];
            if (label[0] == '%') {
                g_font_mode = 2;
                ovr02_draw_clipped(
                    ovr45_fit_text(fit_buf, label + 1, g_font_4, 0x45, 3),
                    g_font_4,
                    0x13F,
                    0x0F
                );
                g_font_mode = 0;
            } else if (label[0] == '@') {
                ovr02_draw_clipped(
                    ovr45_fit_text(fit_buf, label + 1, g_font_4, 0x45, 3),
                    g_font_4,
                    0x13F,
                    0x0F
                );
            } else {
                ovr02_draw_clipped(
                    ovr45_fit_text(fit_buf, items[i], g_font_4, 0x45, 3),
                    g_font_4,
                    0x13F,
                    0x0F
                );
            }
        }
        y += 14;
    }
    if (g_menu_gold_reg != 0xFF) {
        ovr28_draw_gold_box(g_menu_gold_reg);
    }
}

/* ------------------------------------------------------------------ *
 * 0634: ovr28_draw_gold_box  (thunk 07)                              *
 * Draws centered Gold (and optional Fund) figures for a region.      *
 * ------------------------------------------------------------------ */
void far ovr28_draw_gold_box(byte reg_idx)
{
    char buf[80];
    dword gold;
    dword fund;

    g_text_x = 0x10E - ((word)ovr02_measure_str("Gold", (byte far *)g_font) >> 1);
    g_text_y = 0x9C;
    ovr02_draw_line("Gold", g_font, 0x13F, 0xED);

    gold = *(dword far *)((byte far *)g_temp_allocs[reg_idx] + 0x56);
    ovr21_fmt_commas(buf, gold);
    g_text_x = 0x10E - ((word)ovr02_measure_str(buf, (byte far *)g_font) >> 1);
    g_text_y = 0xA7;
    ovr02_draw_line(buf, g_font, 0x13F, 0xED);

    if (ovr45_get_region_fund(reg_idx) != 0UL) {
        g_text_x = 0x10E - ((word)ovr02_measure_str("Fund", (byte far *)g_font) >> 1);
        g_text_y = 0xB2;
        ovr02_draw_line("Fund", g_font, 0x13F, 0xED);

        fund = ovr45_get_region_fund(reg_idx);
        ovr21_fmt_commas(buf, fund);
        g_text_x = 0x10E - ((word)ovr02_measure_str(buf, (byte far *)g_font) >> 1);
        g_text_y = 0xBD;
        ovr02_draw_line(
            ovr21_fmt_commas(buf, ovr45_get_region_fund(reg_idx)),
            g_font,
            0x13F,
            0xED
        );
    }
}

/* ------------------------------------------------------------------ *
 * 0813: ovr28_flash_button  (thunk 02)                               *
 * Briefly draws a button in its pressed state, then releases it.     *
 * ------------------------------------------------------------------ */
void far ovr28_flash_button(int x, int y, char far *label)
{
    char fit_buf[80];

    ovr06_blit_rle(g_res_926c[5], (word)(x + y * 320), VGA_SEG);
    g_text_x = x + 6;
    g_text_y = y + 2;
    if (label[0] == '%') {
        g_font_mode = 2;
        ovr02_draw_clipped(
            ovr45_fit_text(fit_buf, label + 1, g_font_3, 0x45, 3),
            g_font_3,
            0x13F,
            8
        );
        g_font_mode = 0;
    } else if (label[0] == '@') {
        ovr02_draw_clipped(
            ovr45_fit_text(fit_buf, label + 1, g_font_3, 0x45, 3),
            g_font_3,
            0x13F,
            8
        );
    } else {
        ovr02_draw_line(
            ovr45_fit_text(fit_buf, label, g_font_3, 0x45, 3),
            g_font_3,
            0x13F,
            8
        );
    }

    ovr28_step_time(3);

    ovr06_blit_rle(g_res_926c[4], (word)(x + y * 320), VGA_SEG);
    g_text_x = x + 6;
    g_text_y = y + 2;
    if (label[0] == '%') {
        g_font_mode = 2;
        ovr02_draw_clipped(
            ovr45_fit_text(fit_buf, label + 1, g_font_4, 0x45, 3),
            g_font_4,
            0x13F,
            8
        );
        g_font_mode = 0;
    } else if (label[0] == '@') {
        ovr02_draw_clipped(
            ovr45_fit_text(fit_buf, label + 1, g_font_4, 0x45, 3),
            g_font_4,
            0x13F,
            8
        );
    } else {
        ovr02_draw_line(
            ovr45_fit_text(fit_buf, label, g_font_4, 0x45, 3),
            g_font_4,
            0x13F,
            8
        );
    }
}

/* ------------------------------------------------------------------ *
 * 0aac: flash_menu_item  (static)                                    *
 * Flashes menu button `idx` if it is a regular side-panel button.    *
 * ------------------------------------------------------------------ */
static void far flash_menu_item(char far * far *items, int idx)
{
    int x;
    int y;

    if (idx < 0xFA) {
        x = 0xEB;
        y = idx * 14 + 0x3C;
        ovr28_flash_button(x, y, items[idx]);
    }
}

/* ------------------------------------------------------------------ *
 * 0aef: ovr28_draw_menu_sparkle  (thunk 12)                          *
 * Positions and draws the sparkle cursor on the active menu button.  *
 * ------------------------------------------------------------------ */
void far ovr28_draw_menu_sparkle(void)
{
    g_sparkle_suppress = 0;
    g_sparkle_tick = 0;
    g_sparkle_frame = 1;

    if (g_active_party == 0) {
        g_sel_ent_x = 3;
        g_sel_ent_y = 0xB0;
    } else if (g_active_party < 0x7F || !g_unit_card_hotkeys) {
        g_sel_ent_x = 0xE7;
        g_sel_ent_y = (word)g_active_party * 14 + 0x2B;
    } else {
        g_sel_ent_x = ((int)g_active_party - 0xFC) * 0x44 + 10;
        g_sel_ent_y = 0xB0;
    }

    if (g_temp_buf_434 != NULL) {
        ovr17_free(g_temp_buf_434);
    }
    g_temp_buf_434 = ovr06_capture_rle(
        (byte far *)0xA0000000UL,
        g_sel_ent_x,
        g_sel_ent_y,
        g_sel_ent_x + 13,
        g_sel_ent_y + 9
    );
    ovr06_blit_rle(
        g_ui_strip_8b75[0],
        (word)(g_sel_ent_x + g_sel_ent_y * 320),
        VGA_SEG
    );
    if (!g_mouse_drag) {
        ovr11_play_sound_pan(0, 1, ovr01_x_to_pan(g_sel_ent_x));
    }
}

/* ------------------------------------------------------------------ *
 * 0c76: ovr28_hit_test_menu  (thunk 13)                              *
 * Maps a mouse click to a menu selection, card button, or map click. *
 * ------------------------------------------------------------------ */
byte far ovr28_hit_test_menu(char far * far *items, int count)
{
    word idx;

    /* Preserve original 1993 operator precedence: (y <= 0xB5) | 0x0E */
    if (!g_card_mode && !g_mouse_drag &&
        g_mouse_view_x >= 9 && g_mouse_view_x <= 0x18 &&
        g_mouse_view_y >= 0xB5 && ((g_mouse_view_y <= 0xB5) | 0x0E)) {
        return 0;
    }

    if (!g_mouse_drag &&
        g_mouse_view_x >= 0xEB && g_mouse_view_y >= 0x3C &&
        g_mouse_view_x <= 0x138) {
        idx = (g_mouse_view_y - 0x3C) / 14;
        if ((int)idx < count && ((g_mouse_view_y - 0x3C) % 14) < 12 &&
            items[idx] != NULL) {
            flash_menu_item(items, idx);
            g_active_party = (byte)(idx + 1);
            return (byte)(idx + 1);
        }
    }

    if (!g_mouse_drag && g_unit_card_hotkeys &&
        g_mouse_view_x >= 0x10 && g_mouse_view_y >= 0xB3 &&
        g_mouse_view_y <= 0xBE) {
        idx = (g_mouse_view_x - 0x10) / 0x44;
        if (idx < 3 && ((g_mouse_view_x - 0x10) % 0x44) < 0x43) {
            g_active_party = (byte)(idx + 0xFC);
            return (byte)(idx + 0xFC);
        }
    }

    if (g_menu_allow_map_click && !g_mouse_drag &&
        g_mouse_view_x >= 0x0C && g_mouse_view_x <= 0xDE &&
        g_mouse_view_y >= 7 && g_mouse_view_y <= 0x96) {
        ovr28_redraw_world();
        ovr13_click_overview((g_mouse_view_x - 0x0C) >> 1, g_mouse_view_y - 7, 1);
        return 0xFE;
    }

    if (g_menu_allow_map_click && !g_mouse_drag &&
        g_mouse_view_x >= 0xEF && g_mouse_view_x <= 0x134 &&
        g_mouse_view_y >= 7 && g_mouse_view_y <= 0x36) {
        ovr28_redraw_world();
        ovr13_click_minimap((g_mouse_view_x - 0xEF) >> 1, g_mouse_view_y - 7, 1);
        return 0xFE;
    }

    return 0xFF;
}

/* ------------------------------------------------------------------ *
 * 0f29: ovr28_run_menu  (thunk 00)                                   *
 * Displays a side-panel menu and runs its keyboard/mouse input loop. *
 * ------------------------------------------------------------------ */
byte far ovr28_run_menu(char far * far *items, int count, char far *prompt, byte flags)
{
    word key;
    byte sel;

    g_dialog_cancelled = 0;
    if (prompt != NULL) {
        if (g_card_mode) {
            ovr33_card_msg(prompt);
        } else {
            ovr02_show_msg(prompt, VGA_SEG);
        }
    }

    draw_menu_buttons(items, count);

    g_active_party = 1;
    while ((int)g_active_party <= count && items[g_active_party - 1] == NULL) {
        g_active_party++;
    }
    if ((int)g_active_party > count) {
        g_active_party = 0;
    }

    ovr40_flush_input();
    if (g_menu_open_snd != 0) {
        ovr11_play_music(g_menu_open_snd, 0);
        g_menu_open_snd = 0;
    }

    g_in_menu = 1;
    for (;;) {
        key = ovr16_poll_input();
        switch (key) {
        case 0x1352: /* 'R' */
        case 0x1372: /* 'r' */
            if (g_unit_card_hotkeys) {
                g_in_menu = 0;
                return 0xFC;
            }
            break;

        case 0x2348: /* 'H' */
        case 0x2368: /* 'h' */
            if (g_unit_card_hotkeys) {
                g_in_menu = 0;
                return 0xFD;
            }
            break;

        case 0x1655: /* 'U' */
        case 0x1675: /* 'u' */
            if (g_unit_card_hotkeys) {
                g_in_menu = 0;
                return 0xFE;
            }
            break;

        case 0x4800: /* Up Arrow */
        case 0x4838: /* Numpad 8 */
            do {
                if (g_unit_card_hotkeys) {
                    if (g_active_party == 0xFC) {
                        g_active_party = (byte)count;
                    } else if (g_active_party <= 1) {
                        g_active_party = 0xFE;
                    } else {
                        g_active_party--;
                    }
                } else if (g_card_mode >= 1) {
                    if (g_active_party <= 1) {
                        g_active_party = (byte)count;
                    } else {
                        g_active_party--;
                    }
                } else {
                    if (g_active_party == 0) {
                        g_active_party = (byte)count;
                    } else {
                        g_active_party--;
                    }
                }
            } while (g_active_party != 0 && items[g_active_party - 1] == NULL);
            ovr28_draw_menu_sparkle();
            break;

        case 0x5000: /* Down Arrow */
        case 0x5032: /* Numpad 2 */
            do {
                if (g_unit_card_hotkeys) {
                    if (g_active_party == 0xFE) {
                        g_active_party = 1;
                    } else if ((int)g_active_party == count) {
                        g_active_party = 0xFC;
                    } else {
                        g_active_party++;
                    }
                } else if (g_card_mode >= 1) {
                    if ((int)g_active_party >= count) {
                        g_active_party = 1;
                    } else {
                        g_active_party++;
                    }
                } else {
                    if ((int)g_active_party >= count) {
                        g_active_party = 0;
                    } else {
                        g_active_party++;
                    }
                }
            } while (g_active_party != 0 && items[g_active_party - 1] == NULL);
            ovr28_draw_menu_sparkle();
            break;

        case 0xFFFFU: /* Mouse left click */
            sel = ovr28_hit_test_menu(items, count);
            if (sel != 0xFF) {
                ovr28_clear_menu_bar();
                g_in_menu = 0;
                return sel;
            }
            break;

        case 0x1C0D: /* Enter */
            if (g_active_party > 0) {
                flash_menu_item(items, (int)g_active_party - 1);
            }
            ovr28_clear_menu_bar();
            g_in_menu = 0;
            return g_active_party;

        case 0x011B: /* Escape */
            g_dialog_cancelled = 1;
            /* fall through */
        case 0xFFFEU: /* Mouse right click */
            ovr28_clear_menu_bar();
            g_in_menu = 0;
            return 0;

        case 0x4900: /* Page Up */
        case 0x4939: /* Numpad 9 */
            if (flags & 1) {
                g_in_menu = 0;
                return 1;
            }
            break;

        case 0x5100: /* Page Down */
        case 0x5133: /* Numpad 3 */
            if (flags & 2) {
                g_in_menu = 0;
                return (byte)count;
            }
            break;
        }
    }
}

/* ------------------------------------------------------------------ *
 * 1398: ovr28_run_paged_menu  (thunk 06)                             *
 * Paginated wrapper around ovr28_run_menu for lists > 9 items.       *
 * ------------------------------------------------------------------ */
byte far ovr28_run_paged_menu(char far * far *items, int count, char far *prompt, byte far *page_ptr)
{
    char far *page_items[10];
    char far *p;
    byte total_btns;
    byte nav_flags;
    byte i;
    byte first_idx;
    byte page_count;
    byte slot_offset;
    byte sel;

    p = prompt;
    if (count < 10) {
        return ovr28_run_menu(items, count, prompt, 0);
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
        } else if ((int)((word)*page_ptr * 8 + 8) < count) {
            slot_offset = 1;
            first_idx = (byte)(*page_ptr * 8 + 1);
            page_count = 8;
            nav_flags = 3;
            total_btns = 10;
        } else {
            slot_offset = 1;
            first_idx = (byte)(*page_ptr * 8 + 1);
            page_count = (byte)(count - first_idx);
            total_btns = (byte)(page_count + 1);
            nav_flags = 1;
        }

        for (i = 0; i < page_count; i++) {
            page_items[slot_offset + i] = items[first_idx + i];
        }

        sel = ovr28_run_menu(page_items, (int)total_btns, p, nav_flags);
        if (sel == 0) {
            return 0;
        }
        if (sel == 0xFE) {
            return 0xFE;
        }
        if ((int)sel >= (int)slot_offset + 1 &&
            (int)sel < (int)slot_offset + (int)page_count + 1) {
            return (byte)(first_idx + sel - slot_offset);
        }
        if (sel == 1) {
            (*page_ptr)--;
        } else {
            (*page_ptr)++;
        }
    }
}

/* ------------------------------------------------------------------ *
 * 1527: ovr28_run_paged_menu_0  (thunk 01)                           *
 * Convenience wrapper starting a paginated menu at page 0.           *
 * ------------------------------------------------------------------ */
byte far ovr28_run_paged_menu_0(char far * far *items, int count, char far *prompt)
{
    byte page;

    page = 0;
    return ovr28_run_paged_menu(items, count, prompt, &page);
}
