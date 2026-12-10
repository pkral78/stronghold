/*
 * ui_dialog.c: Modal dialogs, text/number input, system menu, save/load manager,
 *              message delay configurator, and new world selection dialog.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_fs.h"
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

static char *s_empty_slot = "<Empty>";

static void flash_dialog_item(char **items, i16 row, i16 offset);

/* Polls mouse and keyboard while animating ticks and FX.
 * Returns 0xFFFF on left click, 0xFFFE on right click, or BIOS key. */
u16 ovr16_poll_input(void)
{
    u32 last_tick = 0xFFFFFFFFUL;
    i16 old_x;
    i16 old_y;
    i16 released;
    i16 mx, my;
    u8 btn;

    g_cursor_enabled = 0;
    ovr08_clear_mouse_buttons();
    g_cursor_drawn = 0;
    ovr08_show_cursor(&g_screen_rect);

    old_x = (i16)g_mouse_view_x;
    old_y = (i16)g_mouse_view_y;
    released = 0;
    g_mouse_drag = 0;

    for (;;) {
        u32 now = plat_ticks();
        if (now != last_tick) {
            last_tick = now;
            ovr01_tick_anim();
            ovr13_tick_fx();
        }
        if (plat_kbhit()) {
            ovr08_hide_cursor(&g_screen_rect);
            ovr01_clear_sparkle();
            ovr02_reset_msg_timer();
            return ovr01_wait_debug_key();
        }
        mx = (i16)g_mouse_view_x;
        my = (i16)g_mouse_view_y;
        btn = ovr08_poll_mouse(&mx, &my);
        g_mouse_view_x = (u16)mx;
        g_mouse_view_y = (u16)my;

        if (!btn) {
            released = 1;
        } else if (released || (i16)g_mouse_view_x != old_x || (i16)g_mouse_view_y != old_y) {
            if (!released) {
                g_mouse_drag = 1;
            }
            ovr08_hide_cursor(&g_screen_rect);
            g_mouse_pixel = g_screen_fb[(i32)g_mouse_view_y * 320 + (i32)g_mouse_view_x];
            ovr01_clear_sparkle();
            ovr02_reset_msg_timer();
            return 0xFFFFU;
        }
        if (g_wait_aborted) {
            ovr08_hide_cursor(&g_screen_rect);
            g_mouse_pixel = g_screen_fb[(i32)g_mouse_view_y * 320 + (i32)g_mouse_view_x];
            ovr01_clear_sparkle();
            ovr02_reset_msg_timer();
            return 0xFFFEU;
        }
    }
}

/* Draws the sparkle cursor on the active dialog item. */
void ovr16_draw_dialog_sparkle(void)
{
    g_sparkle_suppress = 0;
    g_sparkle_tick = 0;
    g_sparkle_frame = 1;

    if (g_active_party == 0) {
        g_sel_ent_x = 3;
        g_sel_ent_y = 0xB0;
    } else {
        g_sel_ent_x = 0x16;
        g_sel_ent_y = (i16)((i16)g_active_party * 15 + 11);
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
        (u16)((i32)g_sel_ent_y * 320 + g_sel_ent_x),
        g_screen_fb
    );
    plat_video_present_rect(g_sel_ent_x, g_sel_ent_y,
                            (i16)(g_sel_ent_x + 13), (i16)(g_sel_ent_y + 9));
    if (!g_mouse_drag) {
        ovr11_play_sound_pan(0, 1, ovr01_x_to_pan(g_sel_ent_x));
    }
}

/* Flashes the bullet and text of a dialog option row. */
static void flash_dialog_item(char **items, i16 row, i16 offset)
{
    ovr06_blit_rle(g_res_89a9[8], (u16)(0x2096U + (u16)row * 4800U), g_screen_fb);
    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    ovr02_draw_line(items[row + offset], g_font, 0xDE, 8);
    plat_video_present();

    ovr28_step_time(3);

    ovr06_blit_rle(g_res_89a9[7], (u16)(0x2096U + (u16)row * 4800U), g_screen_fb);
    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    ovr02_draw_line(items[row + offset], g_font, 0xDE, 0x0F);
    plat_video_present();
}

/* Hit-tests a mouse click against cancel icon or dialog list items. */
u8 ovr16_hit_test_dialog(char **items, i16 count, i16 offset)
{
    u16 row;

    /* Preserve original 1993 cancel-icon hit check (original y <= 0xB5 | 0x0E was always true) */
    if (!g_mouse_drag &&
        g_mouse_view_x >= 9 && g_mouse_view_x <= 0x18 &&
        g_mouse_view_y >= 0xB5) {
        return 0;
    }

    if (!g_mouse_drag &&
        g_mouse_view_x >= 0x16 && g_mouse_view_x <= 0x25 &&
        g_mouse_view_y >= 0x1A && g_mouse_view_y <= (u16)(count * 15 + 0x19)) {
        row = (u16)((g_mouse_view_y - 0x1A) / 15);
        if ((u16)(g_mouse_view_y - (row * 15 + 0x1A)) < 15 &&
            items[row + offset] != NULL) {
            flash_dialog_item(items, (i16)row, offset);
            g_active_party = (u8)(row + 1);
            return (u8)(row + 1);
        }
    }

    return 0xFF;
}

/* Restores the message frame and clears the dialog viewport. */
void ovr16_clear_dialog(void)
{
    ovr18_draw_msg_frame();
    ovr06_blit(g_hud_overlay_sprite, 0, 0, &g_screen_rect, 16, 0);
    plat_video_present();
}

/* Redraws the editable text line and trailing underscore cursor. */
void ovr16_draw_input_line(void *bg, char *text, u16 *cursor_x, i16 row)
{
    RectBuf clip = { 22, 29, 222, 39, g_screen_fb };

    clip.x1 = (i16)*cursor_x;
    clip.y1 = (i16)(row * 15 + 0x1D);
    clip.y2 = (i16)(clip.y1 + 11);
    ovr06_blit_clipped(bg, 0x16, (i16)(row * 15 + 0x1D), &clip, 0);

    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    ovr02_draw_line(text, g_font, 0xDE, 0x0F);

    if (g_text_x < *cursor_x) {
        clip.x1 = (i16)g_text_x;
        ovr06_blit_clipped(bg, 0x16, (i16)(row * 15 + 0x1D), &clip, 0);
    }
    *cursor_x = g_text_x;
    ovr02_draw_char('_', (u8 *)g_font, 0x0F);
    plat_video_present();
}

/* Draws bullet sprites and labels for `count` dialog rows. */
void ovr16_draw_dialog_items(char **items, i16 count)
{
    i16 i;

    for (i = 0; i < count; i++) {
        if (items[i] != NULL) {
            ovr06_blit_rle(g_res_89a9[7], (u16)(0x2096U + (u16)i * 4800U), g_screen_fb);
            g_text_x = 0x2A;
            g_text_y = (u16)(i * 15 + 0x1D);
            ovr02_draw_line(items[i], g_font, 0xDE, 0x0F);
        }
    }
    plat_video_present();
}

/* Runs a modal dialog list (with "More" pagination when > 8 items). */
u8 ovr16_run_dialog_menu(char *title, char **items, i16 count, u8 init_sel)
{
    char *page_items[8];
    i16 page_count;
    i16 page_off;
    u8 i;
    u8 hit;
    u16 key;

    g_vga_fb = g_screen_fb;
    if (title != NULL) {
        g_text_x = 0x16;
        g_text_y = 0x0B;
        ovr02_draw_line(title, g_font, 0xDE, 7);
    }

    page_off = 0;
    if (count > 8) {
        page_count = 8;
    } else {
        page_count = count;
    }

    for (i = 0; (i16)i < page_count; i++) {
        page_items[i] = items[i];
    }
    if (count > 8) {
        page_items[7] = "More";
    }

    ovr16_draw_dialog_items(page_items, page_count);

    g_active_party = init_sel;
    while ((i16)g_active_party <= page_count && page_items[g_active_party - 1] == NULL) {
        g_active_party++;
    }
    if ((i16)g_active_party > page_count) {
        g_active_party = 0;
    }

    ovr16_draw_dialog_sparkle();
    ovr40_flush_input();
    g_in_menu = 1;

    for (;;) {
        key = ovr16_poll_input();
        switch (key) {
        case 0x4800: /* Up Arrow */
        case 0x4838: /* Numpad 8 */
            do {
                g_active_party--;
                if (g_active_party == 0xFF) {
                    g_active_party = (u8)page_count;
                }
            } while (g_active_party != 0 && page_items[g_active_party - 1] == NULL);
            ovr16_draw_dialog_sparkle();
            break;

        case 0x5000: /* Down Arrow */
        case 0x5032: /* Numpad 2 */
            do {
                g_active_party++;
                if ((i16)g_active_party > page_count) {
                    g_active_party = 0;
                }
            } while (g_active_party != 0 && page_items[g_active_party - 1] == NULL);
            ovr16_draw_dialog_sparkle();
            break;

        case 0x4900: /* Page Up */
        case 0x4939: /* Numpad 9 */
            if (count > 8) {
                if (page_off == 0) {
                    page_off = (i16)(((count - 1) / 7) * 7);
                } else {
                    page_off = (i16)(page_off - 7);
                }
                memset(page_items, 0, 7U * sizeof(page_items[0]));
                for (i = 0; i < 7 && (i16)i + page_off < count; i++) {
                    page_items[i] = items[i + page_off];
                }
                ovr16_clear_dialog();
                if (title != NULL) {
                    g_text_x = 0x16;
                    g_text_y = 0x0B;
                    ovr02_draw_line(title, g_font, 0xDE, 7);
                }
                ovr16_draw_dialog_items(page_items, page_count);
                g_active_party = 8;
                ovr16_draw_dialog_sparkle();
            }
            break;

        case 0x5100: /* Page Down */
        case 0x5133: /* Numpad 3 */
            if (count > 8) {
                if (page_off + 7 < count) {
                    page_off = (i16)(page_off + 7);
                } else {
                    page_off = 0;
                }
                memset(page_items, 0, 7U * sizeof(page_items[0]));
                for (i = 0; i < 7 && (i16)i + page_off < count; i++) {
                    page_items[i] = items[i + page_off];
                }
                ovr16_clear_dialog();
                if (title != NULL) {
                    g_text_x = 0x16;
                    g_text_y = 0x0B;
                    ovr02_draw_line(title, g_font, 0xDE, 7);
                }
                ovr16_draw_dialog_items(page_items, page_count);
                g_active_party = 8;
                ovr16_draw_dialog_sparkle();
            }
            break;

        case 0xFFFFU: /* Left click */
            hit = ovr16_hit_test_dialog(page_items, page_count, 0);
            if (hit == 0xFF) {
                break;
            }
            g_active_party = hit;
            /* fall through */
        case 0x1C0D: /* Enter */
            if (g_active_party > 0) {
                flash_dialog_item(page_items, (i16)((i16)g_active_party - 1), 0);
            }
            if (count > 8 && g_active_party == 8) {
                if (page_off + 7 < count) {
                    page_off = (i16)(page_off + 7);
                } else {
                    page_off = 0;
                }
                memset(page_items, 0, 7U * sizeof(page_items[0]));
                for (i = 0; i < 7 && (i16)i + page_off < count; i++) {
                    page_items[i] = items[i + page_off];
                }
                ovr16_clear_dialog();
                if (title != NULL) {
                    g_text_x = 0x16;
                    g_text_y = 0x0B;
                    ovr02_draw_line(title, g_font, 0xDE, 7);
                }
                ovr16_draw_dialog_items(page_items, page_count);
                ovr16_draw_dialog_sparkle();
            } else {
                g_in_menu = 0;
                if (g_active_party == 0) {
                    return 0;
                }
                return (u8)(g_active_party + page_off);
            }
            break;

        case 0x011B: /* Escape */
        case 0xFFFEU: /* Right click */
            g_in_menu = 0;
            return 0;
        }
    }
}

/* Prompts the player for a text string in the modal dialog area. */
char *ovr16_prompt_text(char *title, i16 row, char *initial_buf)
{
    char buf[80];
    void *bg;
    u16 cursor_x;
    u8 len;
    u16 key;
    u8 ch;

    g_dialog_cancelled = 0;
    g_input_cancelled = 0;
    if (title != NULL) {
        g_text_x = 0x16;
        g_text_y = 0x0B;
        ovr02_draw_line(title, g_font, 0xDE, 7);
    }

    if (initial_buf != NULL) {
        strcpy(buf, initial_buf);
    } else {
        buf[0] = '\0';
    }
    len = (u8)strlen(buf);

    bg = ovr06_capture_rle(
        g_screen_fb,
        0x16,
        (i16)(row * 15 + 0x1D),
        0xDE,
        (i16)(row * 15 + 0x29)
    );

    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    cursor_x = 0;
    ovr16_draw_input_line(bg, buf, &cursor_x, row);
    ovr06_blit_rle(g_res_89a9[7], (u16)(0x2096U + (u16)row * 4800U), g_screen_fb);
    plat_video_present();
    ovr40_flush_input();
    g_in_menu = 1;

    for (;;) {
        key = ovr16_poll_input();
        ch = (u8)(key & 0xFFU);
        if (ch >= 0x20 && ch <= 0x7E && len < 79 && ch != '@') {
            buf[len] = (char)ch;
            buf[len + 1] = '\0';
            if ((u16)(ovr02_measure_str(buf, (u8 *)g_font) +
                      ovr02_measure_str("_", (u8 *)g_font) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            ovr16_draw_input_line(bg, buf, &cursor_x, row);
        } else {
            switch (key) {
            case 0x0E08: /* Backspace */
            case 0x4B00: /* Left Arrow */
            case 0x4B34: /* Numpad 4 */
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    ovr16_draw_input_line(bg, buf, &cursor_x, row);
                }
                break;

            case 0xFFFFU: /* Left click */
                if (!g_mouse_drag &&
                    g_mouse_view_x >= 9 && g_mouse_view_x <= 0x18 &&
                    g_mouse_view_y >= 0xB5) {
                    g_input_cancelled = 1;
                    ovr17_free(bg);
                    if (initial_buf != NULL) {
                        ovr17_free(initial_buf);
                    }
                    g_in_menu = 0;
                    return NULL;
                }
                if (!(!g_mouse_drag &&
                      g_mouse_view_x >= 0x16 && g_mouse_view_x <= 0x25 &&
                      g_mouse_view_y >= (u16)(row * 15 + 0x1A) &&
                      g_mouse_view_y <= (u16)(row * 15 + 0x28))) {
                    break;
                }
                /* fall through */
            case 0x1C0D: /* Enter */
                ovr17_free(bg);
                g_in_menu = 0;
                if (len == 0) {
                    if (initial_buf != NULL) {
                        ovr17_free(initial_buf);
                    }
                    return NULL;
                }
                return strcpy((char *)ovr17_realloc(initial_buf, (u32)len + 1UL), buf);

            case 0x011B: /* Escape */
                g_dialog_cancelled = 1;
                /* fall through */
            case 0xFFFEU: /* Right click */
                g_input_cancelled = 1;
                ovr17_free(bg);
                if (initial_buf != NULL) {
                    ovr17_free(initial_buf);
                }
                g_in_menu = 0;
                return NULL;
            }
        }
    }
}

/* Wrapper around ovr16_run_dialog_menu starting at item 1. */
u8 ovr16_run_dialog_menu_1(char *title, char **items, i16 count)
{
    return ovr16_run_dialog_menu(title, items, count, 1);
}

/* Writes a text line followed by CRLF to a file descriptor. */
void ovr16_write_line(int fd, char *str)
{
    if (str != NULL) {
        (void)plat_fs_write(fd, str, (u32)strlen(str));
    }
    (void)plat_fs_write(fd, "\r\n", 2U);
}

/* Reads one line (up to 79 chars) from `fd` into an allocated buffer. */
char *ovr16_read_line(int fd)
{
    char buf[80];
    i16 len;

    len = 0;
    while (len < 79) {
        if (plat_fs_read(fd, &buf[len], 1U) != 1 || buf[len] == '\n') {
            break;
        }
        if (buf[len] != '\r') {
            len++;
        }
    }
    if (len > 0 && buf[0] == 0x1A) {
        len = 0;
    }
    buf[len] = '\0';
    if (len == 0) {
        return NULL;
    }
    return strcpy((char *)ovr17_alloc((u32)len + 1UL), buf);
}

/* Loads save-slot names from `<g_sav_dir>saves.txt`. */
i16 ovr16_load_save_list(char **list)
{
    int fd;
    i16 count;
    i16 i;
    char *line;

    count = 0;
    fd = plat_fs_open_read(ovr17_fmt_temp("%ssaves.txt", g_sav_dir));
    if (fd >= 0) {
        line = ovr16_read_line(fd);
        if (line != NULL) {
            count = (i16)atol(line);
            ovr17_free(line);
        }
        for (i = 0; i < count; i++) {
            list[i] = ovr16_read_line(fd);
        }
        plat_fs_close(fd);
    }
    return count;
}

/* Writes save-slot names back to `<g_sav_dir>saves.txt`. */
void ovr16_write_save_list(char **list, u16 count)
{
    int fd;
    u16 i;
    char num_buf[20];

    fd = plat_fs_open_write(ovr17_fmt_temp("%ssaves.txt", g_sav_dir));
    if (fd >= 0) {
        snprintf(num_buf, sizeof(num_buf), "%u", (unsigned)count);
        ovr16_write_line(fd, num_buf);
        for (i = 0; i < count; i++) {
            ovr16_write_line(fd, list[i]);
        }
        plat_fs_close(fd);
    }
}

/* Frees all non-empty save-slot strings and zeroes the list entries. */
void ovr16_free_save_list(char **list, u16 count)
{
    u16 i;

    for (i = 0; i < count; i++) {
        if (list[i] != NULL && strcmp(list[i], s_empty_slot) != 0) {
            ovr17_free(list[i]);
        }
        list[i] = NULL;
    }
}

/* Interactive menu for adjusting `g_msg_delay` (0..40). */
void ovr16_change_msg_delay(void)
{
    char *items[4];
    u8 choice;
    u8 done;

    done = 0;
    g_active_party = 1;
    do {
        ovr02_reset_msg_timer();
        ovr16_clear_dialog();
        ovr02_show_msg_vga(ovr17_fmt_temp("Message delay is now %d.", (int)g_msg_delay));

        items[0] = (g_msg_delay != 0) ? "Decrease message delay" : NULL;
        items[1] = (g_msg_delay < 40) ? "Increase message delay" : NULL;
        items[2] = "Test";
        items[3] = "Done";

        choice = ovr16_run_dialog_menu("Change message delay:", items, 4, g_active_party);
        switch (choice) {
        case 1:
            if (g_msg_delay != 0) {
                g_msg_delay--;
            }
            break;
        case 2:
            if (g_msg_delay < 40) {
                g_msg_delay++;
            }
            break;
        case 3:
            ovr02_reset_msg_timer();
            ovr02_show_msg_vga(
                ovr17_fmt_temp("This message appears at the message delay of %d.", (int)g_msg_delay)
            );
            ovr02_show_msg_vga("");
            break;
        case 0:
        case 4:
            done = 1;
            break;
        }
    } while (!done);
}

/* Clears the bottom message box on screen. */
void ovr16_clear_msg_bar(void)
{
    ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, g_screen_fb);
    plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Clears the bottom message bar and prints "Cancel". */
void ovr16_draw_cancel_bar(void)
{
    ovr16_clear_msg_bar();
    g_text_x = 0x1D;
    g_text_y = 0xB7;
    ovr02_draw_line("Cancel", g_font, 0xCF, 0x0F);
    plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Main system menu (New/Save/Load/Delete/Quit/Delay/Achievements). */
void ovr16_run_menu_dialog(void)
{
    char *main_items[8] = {
        "New Game",
        "Save Game",
        "Load Game",
        "Delete Game",
        "Quit Game",
        "Message Delay",
        "Great Achievements",
        "Begin Play"
    };
    char *yes_no[2] = { "Yes", "No" };
    char **save_list;
    u16 save_count;
    u16 i;
    u8 choice;
    u8 slot;
    u8 done;
    u8 confirmed;

    ovr02_show_msg_vga("Stronghold V 1.00");
    ovr06_blit_rle(g_hud_frame_sprite, 0x09AFU, g_screen_fb);
    ovr33_draw_card_bg();
    ovr16_clear_dialog();

    save_list = (char **)ovr17_alloc((u32)(100U * sizeof(char *)));
    memset(save_list, 0, 100U * sizeof(char *));
    save_count = 0;
    done = 0;

    do {
        main_items[1] = g_game_in_progress ? "Save Game" : NULL;
        main_items[7] = (!g_hud_dirty && g_game_in_progress) ? "Begin Play" : NULL;

        choice = ovr16_run_dialog_menu_1("Select an option:", main_items, 8);
        ovr02_show_msg_vga("");

        switch (choice) {
        case 1: /* New Game */
            ovr16_clear_dialog();
            confirmed = 0;
            if (g_game_in_progress && g_world_flag_909b) {
                if (ovr16_run_dialog_menu_1("Game not saved: Are you sure?", yes_no, 2) == 1) {
                    confirmed = 1;
                }
            } else {
                confirmed = 1;
            }
            ovr16_clear_dialog();
            if (confirmed) {
                ovr09_check_manual();
                ovr16_new_world_dialog();
            }
            break;

        case 2: /* Save Game */
            ovr16_clear_dialog();
            ovr16_free_save_list(save_list, save_count);
            save_count = (u16)ovr16_load_save_list(save_list);
            for (i = 0; i < save_count; i++) {
                if (save_list[i] == NULL) {
                    save_list[i] = s_empty_slot;
                }
            }
            if (save_count < 100) {
                save_list[save_count] = s_empty_slot;
            }
            save_count++;

            ovr16_draw_cancel_bar();
            slot = ovr16_run_dialog_menu_1("Save Game:", save_list, (i16)save_count);
            ovr16_clear_msg_bar();

            if (slot != 0) {
                if (strcmp(save_list[slot - 1], s_empty_slot) == 0) {
                    ovr16_clear_dialog();
                    ovr16_draw_cancel_bar();
                    save_list[slot - 1] = ovr16_prompt_text(
                        "Name this save:  (Esc to cancel)", 0, NULL
                    );
                    ovr16_clear_msg_bar();
                } else {
                    ovr16_clear_dialog();
                    ovr16_draw_cancel_bar();
                    save_list[slot - 1] = ovr16_prompt_text(
                        "Name for this save:  (Esc to cancel)", 0, save_list[slot - 1]
                    );
                    ovr16_clear_msg_bar();
                }

                if (save_list[slot - 1] != NULL &&
                    strcmp(save_list[slot - 1], s_empty_slot) == 0) {
                    ovr17_free(save_list[slot - 1]);
                    save_list[slot - 1] = NULL;
                }

                if (save_list[slot - 1] != NULL) {
                    if (ovr19_auto_save(slot)) {
                        g_world_flag_909b = 0;
                    } else {
                        save_list[slot - 1] = NULL;
                    }
                    for (i = 0; i < save_count; i++) {
                        if (save_list[i] != NULL && strcmp(save_list[i], s_empty_slot) == 0) {
                            save_list[i] = NULL;
                        }
                    }
                    while (save_count != 0 && save_list[save_count - 1] == NULL) {
                        save_count--;
                    }
                    ovr16_write_save_list(save_list, save_count);
                }
            }
            ovr16_clear_dialog();
            break;

        case 3: /* Load Game */
            ovr16_clear_dialog();
            ovr16_free_save_list(save_list, save_count);
            save_count = (u16)ovr16_load_save_list(save_list);
            ovr16_draw_cancel_bar();
            slot = ovr16_run_dialog_menu_1("Load Game:", save_list, (i16)save_count);
            ovr16_clear_msg_bar();
            if (slot != 0) {
                confirmed = 0;
                if (g_game_in_progress && g_world_flag_909b) {
                    ovr16_clear_dialog();
                    if (ovr16_run_dialog_menu_1("Game not saved: Are you sure?", yes_no, 2) == 1) {
                        confirmed = 1;
                    }
                } else {
                    confirmed = 1;
                }
                ovr16_clear_dialog();
                if (confirmed) {
                    ovr19_load_save(slot);
                    g_world_flag_909b = 0;
                }
            }
            ovr16_clear_dialog();
            break;

        case 4: /* Delete Game */
            ovr16_clear_dialog();
            ovr16_free_save_list(save_list, save_count);
            save_count = (u16)ovr16_load_save_list(save_list);
            ovr16_draw_cancel_bar();
            slot = ovr16_run_dialog_menu_1("Delete Game:", save_list, (i16)save_count);
            ovr16_clear_msg_bar();
            if (slot != 0) {
                ovr16_clear_dialog();
                if (ovr16_run_dialog_menu_1(
                        ovr17_fmt_temp("Delete %s: Are you sure?", save_list[slot - 1]),
                        yes_no, 2) == 1) {
                    ovr19_delete_save(slot);
                    ovr17_free(save_list[slot - 1]);
                    save_list[slot - 1] = NULL;
                    while (save_count != 0 && save_list[save_count - 1] == NULL) {
                        save_count--;
                    }
                }
            }
            ovr16_write_save_list(save_list, save_count);
            ovr16_clear_dialog();
            break;

        case 5: /* Quit Game */
            ovr16_clear_dialog();
            if (g_game_in_progress) {
                ovr19_auto_save(0);
            }
            fatal_error(0);
            break;

        case 6: /* Message Delay */
            ovr16_change_msg_delay();
            ovr16_clear_dialog();
            break;

        case 7: /* Great Achievements */
            ovr38_leave_victory();
            break;

        case 0:
        case 8: /* Begin Play / Cancel */
            if (!g_hud_dirty && g_game_in_progress) {
                done = 1;
            }
            break;
        }
    } while (!g_game_in_progress || !done);

    ovr16_free_save_list(save_list, save_count);
    ovr17_free(save_list);
    ovr28_redraw_world();
}

/* World seed & hostility level picker for New Game. */
void ovr16_new_world_dialog(void)
{
    u32 world_seeds[5] = { 100UL, 200UL, 300UL, 400UL, 1026093UL };
    char *hostility_items[5] = {
        "Peaceful", "Aggressive", "Hostile", "Custom", "Return"
    };
    char *world_items[8] = {
        "First City", "World 1", "World 2", "World 3",
        "World 4", "World 5", "Random", "Return"
    };
    u8 choice;
    u8 world_idx;
    i16 low_cnt;
    i16 med_cnt;
    i16 high_cnt;
    i16 wave2_cnt;

    choice = ovr16_run_dialog_menu_1("Which new world:", world_items, 7);
    ovr16_clear_dialog();
    if (choice == 8 || choice == 0) {
        return;
    }
    if (choice == 7) {
        g_world_seed = plat_ticks();
    } else if (choice == 1) {
        ovr19_load_demo_world();
        return;
    } else {
        g_world_seed = world_seeds[choice - 2];
    }

    rng_seed(g_world_seed);
    world_idx = (u8)(choice - 1);

    choice = ovr16_run_dialog_menu_1("Hostility level:", hostility_items, 5);
    ovr16_clear_dialog();
    if (choice == 5 || choice == 0) {
        return;
    }

    if (choice == 4) {
        low_cnt = ovr16_prompt_num("Low intelligence enemies:", 6);
        ovr16_clear_dialog();
        if (low_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            low_cnt = 0;
        }
        med_cnt = ovr16_prompt_num("Medium intelligence enemies:", 6);
        ovr16_clear_dialog();
        if (med_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            med_cnt = 0;
        }
        high_cnt = ovr16_prompt_num("High intelligence enemies:", 6);
        ovr16_clear_dialog();
        if (high_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            high_cnt = 0;
        }
        wave2_cnt = ovr16_prompt_num("Size of second wave:", 6);
        ovr16_clear_dialog();
        if (wave2_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            wave2_cnt = 0;
        }
        if (low_cnt + med_cnt + high_cnt + wave2_cnt > 60) {
            ovr02_show_msg_vga("Too many enemies. 60 enemies maximum.");
            return;
        }
        g_anim_counts[7]  = (u8)low_cnt;
        g_anim_counts[15] = (u8)med_cnt;
        g_anim_counts[23] = (u8)high_cnt;
        g_anim_counts[31] = (u8)wave2_cnt;
    }

    g_difficulty = choice;
    g_world_id = world_idx;
    ovr02_show_msg_vga("Resetting game...");
    ovr09_new_game_world();
    ovr02_show_msg_vga("New world complete.");
}

/* Parses decimal digits from `str`, skipping non-digit characters. */
i16 ovr16_parse_digits(char *str)
{
    i16 val;

    val = 0;
    while (*str != '\0') {
        if (isdigit((unsigned char)*str)) {
            val = (i16)(val * 10 + (*str - '0'));
        }
        str++;
    }
    return val;
}

/* Prompts for a 2-digit non-negative integer; returns -1 on cancel. */
i16 ovr16_prompt_num(char *title, i16 row)
{
    char buf[80];
    void *bg;
    u16 cursor_x;
    u8 len;
    u16 key;
    u8 ch;

    g_input_cancelled = 0;
    if (title != NULL) {
        g_text_x = 0x16;
        g_text_y = 0x0B;
        ovr02_draw_line(title, g_font, 0xDE, 7);
    }

    len = 0;
    buf[0] = '\0';
    bg = ovr06_capture_rle(
        g_screen_fb,
        0x16,
        (i16)(row * 15 + 0x1D),
        0xDE,
        (i16)(row * 15 + 0x27)
    );

    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    cursor_x = 0;
    ovr16_draw_input_line(bg, buf, &cursor_x, row);
    ovr40_flush_input();

    for (;;) {
        key = ovr16_poll_input();
        ch = (u8)(key & 0xFFU);
        if (isdigit((unsigned char)ch) && len < 2) {
            buf[len] = (char)ch;
            buf[len + 1] = '\0';
            if ((u16)(ovr02_measure_str(buf, (u8 *)g_font) +
                      ovr02_measure_str("_", (u8 *)g_font) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            ovr16_draw_input_line(bg, buf, &cursor_x, row);
        } else {
            switch (key) {
            case 0x0E08: /* Backspace */
            case 0x4B00: /* Left Arrow */
            case 0x4B34: /* Numpad 4 */
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    ovr16_draw_input_line(bg, buf, &cursor_x, row);
                }
                break;

            case 0xFFFFU: /* Left click */
                if (g_mouse_drag) {
                    break;
                }
                /* fall through */
            case 0x1C0D: /* Enter */
                ovr17_free(bg);
                if (len == 0) {
                    return -1;
                }
                return ovr16_parse_digits(buf);

            case 0x011B: /* Escape */
            case 0xFFFEU: /* Right click */
                g_input_cancelled = 1;
                ovr17_free(bg);
                return -1;
            }
        }
    }
}
