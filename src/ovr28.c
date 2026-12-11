/*
 * OVR_28: Side-panel menus, paginated menus, pause/view buttons, and gold HUD.
 */
#include <stdio.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

static u32 read_u32_le(const u8 *p)
{
    return (u32)p[0] |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

static void draw_menu_buttons(char **items, i16 count);
static void flash_menu_item(char **items, i16 idx);

/* Busy-wait for `steps` timer ticks (~18.2 Hz). */
void ovr28_step_time(i16 steps)
{
    u32 t0;

    plat_video_present();
    while (steps-- > 0) {
        t0 = plat_ticks();
        while (plat_ticks() == t0) {
        }
    }
}

/* Restores the message frame and clears the bottom bar if not in card mode. */
void ovr28_clear_menu_bar(void)
{
    if (!g_card_mode) {
        ovr18_draw_msg_frame();
        ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, g_screen_fb);
        plat_video_present();
    }
}

/* Draws the Pause / Resume button on the right side panel. */
void ovr28_update_pause_btn(void)
{
    g_vga_fb = g_screen_fb;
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
    plat_video_present();
}

/* Flashes the 2D/3D view toggle button and redraws its state. */
void ovr28_toggle_view_btn(void)
{
    ovr06_blit(g_res_89a9[1], 0xDF, 8, &g_screen_rect, 16, 0);
    ovr28_step_time(3);
    ovr28_draw_view_btn();
}

/* Draws the 2D/3D view toggle button (disabled, 3D, or 2D). */
void ovr28_draw_view_btn(void)
{
    if (!ovr01_can_toggle_view() || g_suppress_msgs) {
        ovr06_blit(g_res_89a9[1], 0xDF, 8, &g_screen_rect, 16, 0);
    } else if (!g_map_overlay_mode) {
        ovr06_blit(g_res_89a9[3], 0xDF, 8, &g_screen_rect, 16, 0);
    } else {
        ovr06_blit(g_res_89a9[2], 0xDF, 8, &g_screen_rect, 16, 0);
    }
    plat_video_present();
}

/* Redraws the right side panel, lord name roster, pause & view btns. */
void ovr28_redraw_world(void)
{
    i16 i;
    u8 cls;
    char cls_ch;
    char fit_buf[128];
    char line_buf[128];

    ovr18_draw_msg_frame();
    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    if (!g_suppress_msgs) {
        ovr06_blit_rle(g_res_89f5[0], 0x8FA4U, g_screen_fb);
        ovr06_blit_rle(g_res_89a9[6], 0xE249U, g_screen_fb);
        g_vga_fb = g_screen_fb;
        for (i = 0; i < 5; i++) {
            if (g_party_exists[i] != -1) {
                g_text_x = 0xEA;
                g_text_y = (u16)(i * 13 + 0x87);
                cls = ((u8 *)g_temp_allocs[(u8)g_party_exists[i]])[0x2F];
                if (cls == 0xFFU) {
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
                            (char *)g_temp_allocs[(u8)g_party_exists[i]],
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
    } else {
        plat_video_present();
    }
}

/* Toggles game pause state (disallowed during active 3D battle). */
void ovr28_toggle_pause(void)
{
    if (!ovr15_battle_active() || g_map_overlay_mode) {
        g_paused = (u8)(!g_paused);
        if (g_paused) {
            ovr02_show_msg(
                "Pause. Select 'Resume' to enable game events. Press SPACE for a single game event.",
                g_screen_fb
            );
        } else {
            ovr02_show_msg(
                "Resume. Game events will now occur normally.",
                g_screen_fb
            );
        }
        ovr28_update_pause_btn();
    } else {
        ovr02_show_msg("Sorry, you may not pause during a battle.", g_screen_fb);
        g_paused = 0;
    }
}

/* Renders up to `count` menu buttons in the right side panel. */
static void draw_menu_buttons(char **items, i16 count)
{
    i16 i;
    i16 y;
    i16 x;
    char *label;
    char fit_buf[120];

    ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &g_side_panel_rect, 0);
    x = 0xEB;
    y = 0x3C;
    for (i = 0; i < count; i++) {
        if (items[i] != NULL) {
            ovr06_blit_rle(g_res_926c[4], (u16)(x + y * 320), g_screen_fb);
            g_vga_fb = g_screen_fb;
            g_text_x = (u16)(x + 6);
            g_text_y = (u16)(y + 2);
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
        y = (i16)(y + 14);
    }
    if (g_menu_gold_reg != 0xFFU) {
        ovr28_draw_gold_box(g_menu_gold_reg);
    }
    plat_video_present();
}

/* Draws centered Gold (and optional Fund) figures for a region. */
void ovr28_draw_gold_box(u8 reg_idx)
{
    char buf[80];
    u32 gold;
    u32 fund;

    g_vga_fb = g_screen_fb;
    g_text_x = (u16)(0x10EU - ((u16)ovr02_measure_str("Gold", (u8 *)g_font) >> 1));
    g_text_y = 0x9C;
    ovr02_draw_line("Gold", g_font, 0x13F, 0xED);

    gold = read_u32_le((u8 *)g_temp_allocs[reg_idx] + 0x56);
    ovr21_fmt_commas(buf, gold);
    g_text_x = (u16)(0x10EU - ((u16)ovr02_measure_str(buf, (u8 *)g_font) >> 1));
    g_text_y = 0xA7;
    ovr02_draw_line(buf, g_font, 0x13F, 0xED);

    if (ovr45_get_region_fund(reg_idx) != 0UL) {
        g_text_x = (u16)(0x10EU - ((u16)ovr02_measure_str("Fund", (u8 *)g_font) >> 1));
        g_text_y = 0xB2;
        ovr02_draw_line("Fund", g_font, 0x13F, 0xED);

        fund = ovr45_get_region_fund(reg_idx);
        ovr21_fmt_commas(buf, fund);
        g_text_x = (u16)(0x10EU - ((u16)ovr02_measure_str(buf, (u8 *)g_font) >> 1));
        g_text_y = 0xBD;
        ovr02_draw_line(
            ovr21_fmt_commas(buf, ovr45_get_region_fund(reg_idx)),
            g_font,
            0x13F,
            0xED
        );
    }
    plat_video_present();
}

/* Briefly draws a button in its pressed state, then releases it. */
void ovr28_flash_button(i16 x, i16 y, char *label)
{
    char fit_buf[80];

    g_vga_fb = g_screen_fb;
    ovr06_blit_rle(g_res_926c[5], (u16)(x + y * 320), g_screen_fb);
    g_text_x = (u16)(x + 6);
    g_text_y = (u16)(y + 2);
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

    ovr06_blit_rle(g_res_926c[4], (u16)(x + y * 320), g_screen_fb);
    g_text_x = (u16)(x + 6);
    g_text_y = (u16)(y + 2);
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
    plat_video_present();
}

/* Flashes menu button `idx` if it is a regular side-panel button. */
static void flash_menu_item(char **items, i16 idx)
{
    i16 x;
    i16 y;

    if (idx < 0xFA) {
        x = 0xEB;
        y = (i16)(idx * 14 + 0x3C);
        ovr28_flash_button(x, y, items[idx]);
    }
}

/* Positions and draws the sparkle cursor on the active menu button. */
void ovr28_draw_menu_sparkle(void)
{
    g_sparkle_suppress = 0;
    g_sparkle_tick = 0;
    g_sparkle_frame = 1;

    if (g_active_party == 0) {
        g_sel_ent_x = 3;
        g_sel_ent_y = 0xB0;
    } else if (g_active_party < 0x7FU || !g_unit_card_hotkeys) {
        g_sel_ent_x = 0xE7;
        g_sel_ent_y = (i16)((u16)g_active_party * 14U + 0x2BU);
    } else {
        g_sel_ent_x = (i16)(((i16)g_active_party - 0xFC) * 0x44 + 10);
        g_sel_ent_y = 0xB0;
    }

    if (g_temp_buf_434 != NULL) {
        ovr17_free(g_temp_buf_434);
    }
    g_temp_buf_434 = ovr06_capture_rle(
        g_screen_fb,
        g_sel_ent_x,
        g_sel_ent_y,
        (i16)(g_sel_ent_x + 13),
        (i16)(g_sel_ent_y + 9)
    );
    ovr06_blit_rle(
        g_ui_strip_8b75[0],
        (u16)(g_sel_ent_x + g_sel_ent_y * 320),
        g_screen_fb
    );
    plat_video_present();
    if (!g_mouse_drag) {
        ovr11_play_sound_pan(0, 1, ovr01_x_to_pan(g_sel_ent_x));
    }
}

/* Maps a mouse click to a menu selection, card button, or map click. */
u8 ovr28_hit_test_menu(char **items, i16 count)
{
    u16 idx;

    if (!g_card_mode && !g_mouse_drag &&
        g_mouse_view_x >= 9 && g_mouse_view_x <= 0x18 &&
        g_mouse_view_y >= 0xB5) {
        return 0;
    }

    if (!g_mouse_drag &&
        g_mouse_view_x >= 0xEB && g_mouse_view_y >= 0x3C &&
        g_mouse_view_x <= 0x138) {
        idx = (u16)((g_mouse_view_y - 0x3CU) / 14U);
        if ((i16)idx < count && ((g_mouse_view_y - 0x3CU) % 14U) < 12U &&
            items[idx] != NULL) {
            flash_menu_item(items, (i16)idx);
            g_active_party = (u8)(idx + 1U);
            return (u8)(idx + 1U);
        }
    }

    if (!g_mouse_drag && g_unit_card_hotkeys &&
        g_mouse_view_x >= 0x10 && g_mouse_view_y >= 0xB3 &&
        g_mouse_view_y <= 0xBE) {
        idx = (u16)((g_mouse_view_x - 0x10U) / 0x44U);
        if (idx < 3U && ((g_mouse_view_x - 0x10U) % 0x44U) < 0x43U) {
            g_active_party = (u8)(idx + 0xFCU);
            return (u8)(idx + 0xFCU);
        }
    }

    if (g_menu_allow_map_click && !g_mouse_drag &&
        g_mouse_view_x >= 0x0C && g_mouse_view_x <= 0xDE &&
        g_mouse_view_y >= 7 && g_mouse_view_y <= 0x96) {
        ovr28_redraw_world();
        ovr13_click_overview((i16)((g_mouse_view_x - 0x0CU) >> 1), (i16)(g_mouse_view_y - 7U), 1);
        return 0xFE;
    }

    if (g_menu_allow_map_click && !g_mouse_drag &&
        g_mouse_view_x >= 0xEF && g_mouse_view_x <= 0x134 &&
        g_mouse_view_y >= 7 && g_mouse_view_y <= 0x36) {
        ovr28_redraw_world();
        ovr13_click_minimap((i16)((g_mouse_view_x - 0xEFU) >> 1), (i16)(g_mouse_view_y - 7U), 1);
        return 0xFE;
    }

    return 0xFF;
}

/* Displays a side-panel menu and runs its keyboard/mouse input loop. */
u8 ovr28_run_menu(char **items, i16 count, char *prompt, u8 flags)
{
    u16 key;
    u8 sel;

    g_dialog_cancelled = 0;
    if (prompt != NULL) {
        if (g_card_mode) {
            ovr33_card_msg(prompt);
        } else {
            ovr02_show_msg(prompt, g_screen_fb);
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
            ovr28_draw_menu_sparkle();
            break;

        case 0x5000: /* Down Arrow */
        case 0x5032: /* Numpad 2 */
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
            ovr28_draw_menu_sparkle();
            break;

        case 0xFFFFU: /* Mouse left click */
            sel = ovr28_hit_test_menu(items, count);
            if (sel != 0xFFU) {
                ovr28_clear_menu_bar();
                g_in_menu = 0;
                return sel;
            }
            break;

        case 0x1C0D: /* Enter */
            if (g_active_party > 0U) {
                flash_menu_item(items, (i16)((i16)g_active_party - 1));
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
            if (flags & 1U) {
                g_in_menu = 0;
                return 1;
            }
            break;

        case 0x5100: /* Page Down */
        case 0x5133: /* Numpad 3 */
            if (flags & 2U) {
                g_in_menu = 0;
                return (u8)count;
            }
            break;
        }
    }
}

/* Paginated wrapper around ovr28_run_menu for lists > 9 items. */
u8 ovr28_run_paged_menu(char **items, i16 count, char *prompt, u8 *page_ptr)
{
    char *page_items[10];
    char *p;
    u8 total_btns;
    u8 nav_flags;
    u8 i;
    u8 first_idx;
    u8 page_count;
    u8 slot_offset;
    u8 sel;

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

        sel = ovr28_run_menu(page_items, (i16)total_btns, p, nav_flags);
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
u8 ovr28_run_paged_menu_0(char **items, i16 count, char *prompt)
{
    u8 page = 0;
    return ovr28_run_paged_menu(items, count, prompt, &page);
}
