/*
 * ui_dialog.c: Modal dialogs, text/number input, system menu, save/load manager,
 *              message delay configurator, and new world selection dialog.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_fs.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

static char s_empty_slot[] = "<Empty>";

static void flash_dialog_item(const char *const *items, i16 row, i16 offset);

/* Polls mouse and keyboard while animating ticks and FX.
 * Returns KEY_MOUSE_LEFT on left click, KEY_MOUSE_RIGHT on right click, or BIOS key. */
u16 dialog_poll_input(void)
{
    u32 last_tick = 0xFFFFFFFFUL;
    i16 old_x;
    i16 old_y;
    i16 released;
    i16 mx, my;
    u8 btn;

    engine_ctx().cursor.enabled = 0;
    mouse_clear_buttons();
    engine_ctx().cursor.drawn = 0;
    cursor_show(&g_screen_rect);

    old_x = (i16)engine_ctx().cursor.view_x;
    old_y = (i16)engine_ctx().cursor.view_y;
    released = 0;
    engine_ctx().cursor.drag = 0;

    for (;;) {
        u32 now = plat_ticks();
        if (now != last_tick) {
            last_tick = now;
            hud_tick_anim();
            render2d_tick_fx();
        }
        if (plat_kbhit()) {
            cursor_hide(&g_screen_rect);
            hud_clear_sparkle();
            msg_reset_timer();
            return input_wait_debug_key();
        }
        mx = (i16)engine_ctx().cursor.view_x;
        my = (i16)engine_ctx().cursor.view_y;
        btn = cursor_poll(&mx, &my);
        engine_ctx().cursor.view_x = (u16)mx;
        engine_ctx().cursor.view_y = (u16)my;

        if (!btn) {
            released = 1;
        } else if (released || (i16)engine_ctx().cursor.view_x != old_x || (i16)engine_ctx().cursor.view_y != old_y) {
            if (!released) {
                engine_ctx().cursor.drag = 1;
            }
            cursor_hide(&g_screen_rect);
            engine_ctx().cursor.pixel = g_screen_fb[(i32)engine_ctx().cursor.view_y * 320 + (i32)engine_ctx().cursor.view_x];
            hud_clear_sparkle();
            msg_reset_timer();
            return KEY_MOUSE_LEFT;
        }
        if (engine_ctx().cursor.wait_aborted) {
            cursor_hide(&g_screen_rect);
            engine_ctx().cursor.pixel = g_screen_fb[(i32)engine_ctx().cursor.view_y * 320 + (i32)engine_ctx().cursor.view_x];
            hud_clear_sparkle();
            msg_reset_timer();
            return KEY_MOUSE_RIGHT;
        }
        plat_idle();
    }
}

/* Draws the sparkle cursor on the active dialog item. */
void dialog_draw_sparkle(void)
{
    g_sparkle_suppress = 0;
    g_sparkle_tick = 0;
    g_sparkle_frame = 1;

    if (g_active_party == 0) {
        engine_ctx().battle.sel_ent_x = 3;
        engine_ctx().battle.sel_ent_y = 0xB0;
    } else {
        engine_ctx().battle.sel_ent_x = 0x16;
        engine_ctx().battle.sel_ent_y = (i16)((i16)g_active_party * 15 + 11);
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
        (u16)((i32)engine_ctx().battle.sel_ent_y * 320 + engine_ctx().battle.sel_ent_x),
        g_screen_fb
    );
    plat_video_present_rect(engine_ctx().battle.sel_ent_x, engine_ctx().battle.sel_ent_y,
                            (i16)(engine_ctx().battle.sel_ent_x + 13), (i16)(engine_ctx().battle.sel_ent_y + 9));
    if (!engine_ctx().cursor.drag) {
        audio_play_sfx_pan(0, 1, hud_x_to_pan(engine_ctx().battle.sel_ent_x));
    }
}

/* Flashes the bullet and text of a dialog option row. */
static void flash_dialog_item(const char *const *items, i16 row, i16 offset)
{
    sprite_blit_rle(engine_ctx().assets.hud_buttons[8], (u16)(0x2096U + (u16)row * 4800U), g_screen_fb);
    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    font_draw_line(items[row + offset], engine_ctx().assets.font, 0xDE, 8);
    plat_video_present();

    menu_step_time(3);

    sprite_blit_rle(engine_ctx().assets.hud_buttons[7], (u16)(0x2096U + (u16)row * 4800U), g_screen_fb);
    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    font_draw_line(items[row + offset], engine_ctx().assets.font, 0xDE, 0x0F);
    plat_video_present();
}

/* Hit-tests a mouse click against cancel icon or dialog list items. */
u8 dialog_hit_test(const char *const *items, i16 count, i16 offset)
{
    u16 row;

    /* Preserve original 1993 cancel-icon hit check (original y <= 0xB5 | 0x0E was always true) */
    if (!engine_ctx().cursor.drag &&
        engine_ctx().cursor.view_x >= 9 && engine_ctx().cursor.view_x <= 0x18 &&
        engine_ctx().cursor.view_y >= 0xB5) {
        return 0;
    }

    if (!engine_ctx().cursor.drag &&
        engine_ctx().cursor.view_x >= 0x16 && engine_ctx().cursor.view_x <= 0x25 &&
        engine_ctx().cursor.view_y >= 0x1A && engine_ctx().cursor.view_y <= (u16)(count * 15 + 0x19)) {
        row = (u16)((engine_ctx().cursor.view_y - 0x1A) / 15);
        if ((u16)(engine_ctx().cursor.view_y - (row * 15 + 0x1A)) < 15 &&
            items[row + offset] != NULL) {
            flash_dialog_item(items, (i16)row, offset);
            g_active_party = (u8)(row + 1);
            return (u8)(row + 1);
        }
    }

    return 0xFF;
}

/* Restores the message frame and clears the dialog viewport. */
void dialog_clear(void)
{
    stronghold_draw_msg_frame();
    sprite_blit(engine_ctx().assets.hud_overlay_sprite, 0, 0, &g_screen_rect, 16, 0);
    plat_video_present();
}

/* Redraws the editable text line and trailing underscore cursor. */
void dialog_draw_input_line(void *bg, const char *text, u16 *cursor_x, i16 row)
{
    RectBuf clip = { 22, 29, 222, 39, g_screen_fb };

    clip.x1 = (i16)*cursor_x;
    clip.y1 = (i16)(row * 15 + 0x1D);
    clip.y2 = (i16)(clip.y1 + 11);
    sprite_blit_clipped(bg, 0x16, (i16)(row * 15 + 0x1D), &clip, 0);

    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    font_draw_line(text, engine_ctx().assets.font, 0xDE, 0x0F);

    if (g_text_x < *cursor_x) {
        clip.x1 = (i16)g_text_x;
        sprite_blit_clipped(bg, 0x16, (i16)(row * 15 + 0x1D), &clip, 0);
    }
    *cursor_x = g_text_x;
    font_draw_char('_', (u8 *)engine_ctx().assets.font, 0x0F);
    plat_video_present();
}

/* Draws bullet sprites and labels for `count` dialog rows. */
void dialog_draw_items(const char *const *items, i16 count)
{
    i16 i;

    for (i = 0; i < count; i++) {
        if (items[i] != NULL) {
            sprite_blit_rle(engine_ctx().assets.hud_buttons[7], (u16)(0x2096U + (u16)i * 4800U), g_screen_fb);
            g_text_x = 0x2A;
            g_text_y = (u16)(i * 15 + 0x1D);
            font_draw_line(items[i], engine_ctx().assets.font, 0xDE, 0x0F);
        }
    }
    plat_video_present();
}

/* Runs a modal dialog list (with "More" pagination when > 8 items). */
u8 dialog_run_menu(const char *title, const char *const *items, i16 count, u8 init_sel)
{
    const char *page_items[8];
    i16 page_count;
    i16 page_off;
    u8 i;
    u8 hit;
    u16 key;

    g_vga_fb = g_screen_fb;
    if (title != NULL) {
        g_text_x = 0x16;
        g_text_y = 0x0B;
        font_draw_line(title, engine_ctx().assets.font, 0xDE, 7);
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

    dialog_draw_items(page_items, page_count);

    g_active_party = init_sel;
    while ((i16)g_active_party <= page_count && page_items[g_active_party - 1] == NULL) {
        g_active_party++;
    }
    if ((i16)g_active_party > page_count) {
        g_active_party = 0;
    }

    dialog_draw_sparkle();
    cutscene_flush_input();
    g_in_menu = 1;

    for (;;) {
        key = dialog_poll_input();
        switch (key) {
        case KEY_UP:
        case KEY_NUM_UP:
            do {
                g_active_party--;
                if (g_active_party == 0xFF) {
                    g_active_party = (u8)page_count;
                }
            } while (g_active_party != 0 && page_items[g_active_party - 1] == NULL);
            dialog_draw_sparkle();
            break;

        case KEY_DOWN:
        case KEY_NUM_DOWN:
            do {
                g_active_party++;
                if ((i16)g_active_party > page_count) {
                    g_active_party = 0;
                }
            } while (g_active_party != 0 && page_items[g_active_party - 1] == NULL);
            dialog_draw_sparkle();
            break;

        case KEY_PGUP:
        case KEY_NUM_PGUP:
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
                dialog_clear();
                if (title != NULL) {
                    g_text_x = 0x16;
                    g_text_y = 0x0B;
                    font_draw_line(title, engine_ctx().assets.font, 0xDE, 7);
                }
                dialog_draw_items(page_items, page_count);
                g_active_party = 8;
                dialog_draw_sparkle();
            }
            break;

        case KEY_PGDN:
        case KEY_NUM_PGDN:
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
                dialog_clear();
                if (title != NULL) {
                    g_text_x = 0x16;
                    g_text_y = 0x0B;
                    font_draw_line(title, engine_ctx().assets.font, 0xDE, 7);
                }
                dialog_draw_items(page_items, page_count);
                g_active_party = 8;
                dialog_draw_sparkle();
            }
            break;

        case KEY_MOUSE_LEFT:
            hit = dialog_hit_test(page_items, page_count, 0);
            if (hit == 0xFF) {
                break;
            }
            g_active_party = hit;
            /* fall through */
        case KEY_ENTER:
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
                dialog_clear();
                if (title != NULL) {
                    g_text_x = 0x16;
                    g_text_y = 0x0B;
                    font_draw_line(title, engine_ctx().assets.font, 0xDE, 7);
                }
                dialog_draw_items(page_items, page_count);
                dialog_draw_sparkle();
            } else {
                g_in_menu = 0;
                if (g_active_party == 0) {
                    return 0;
                }
                return (u8)(g_active_party + page_off);
            }
            break;

        case KEY_ESC:
        case KEY_MOUSE_RIGHT:
            g_in_menu = 0;
            return 0;
        }
    }
}

/* Prompts the player for a text string in the modal dialog area. */
char *dialog_prompt_text(const char *title, i16 row, char *initial_buf)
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
        font_draw_line(title, engine_ctx().assets.font, 0xDE, 7);
    }

    if (initial_buf != NULL) {
        strcpy(buf, initial_buf);
    } else {
        buf[0] = '\0';
    }
    len = (u8)strlen(buf);

    bg = sprite_capture_rle(
        g_screen_fb,
        0x16,
        (i16)(row * 15 + 0x1D),
        0xDE,
        (i16)(row * 15 + 0x29)
    );

    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    cursor_x = 0;
    dialog_draw_input_line(bg, buf, &cursor_x, row);
    sprite_blit_rle(engine_ctx().assets.hud_buttons[7], (u16)(0x2096U + (u16)row * 4800U), g_screen_fb);
    plat_video_present();
    cutscene_flush_input();
    g_in_menu = 1;

    for (;;) {
        key = dialog_poll_input();
        ch = (u8)(key & 0xFFU);
        if (ch >= 0x20 && ch <= 0x7E && len < 79 && ch != '@') {
            buf[len] = (char)ch;
            buf[len + 1] = '\0';
            if ((u16)(font_measure_str(buf, (u8 *)engine_ctx().assets.font) +
                      font_measure_str("_", (u8 *)engine_ctx().assets.font) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            dialog_draw_input_line(bg, buf, &cursor_x, row);
        } else {
            switch (key) {
            case KEY_BACKSPACE:
            case KEY_LEFT:
            case KEY_NUM_LEFT:
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    dialog_draw_input_line(bg, buf, &cursor_x, row);
                }
                break;

            case KEY_MOUSE_LEFT:
                if (!engine_ctx().cursor.drag &&
                    engine_ctx().cursor.view_x >= 9 && engine_ctx().cursor.view_x <= 0x18 &&
                    engine_ctx().cursor.view_y >= 0xB5) {
                    g_input_cancelled = 1;
                    res_free(bg);
                    if (initial_buf != NULL) {
                        res_free(initial_buf);
                    }
                    g_in_menu = 0;
                    return NULL;
                }
                if (!(!engine_ctx().cursor.drag &&
                      engine_ctx().cursor.view_x >= 0x16 && engine_ctx().cursor.view_x <= 0x25 &&
                      engine_ctx().cursor.view_y >= (u16)(row * 15 + 0x1A) &&
                      engine_ctx().cursor.view_y <= (u16)(row * 15 + 0x28))) {
                    break;
                }
                /* fall through */
            case KEY_ENTER:
                res_free(bg);
                g_in_menu = 0;
                if (len == 0) {
                    if (initial_buf != NULL) {
                        res_free(initial_buf);
                    }
                    return NULL;
                }
                return strcpy((char *)res_realloc(initial_buf, (u32)len + 1UL), buf);

            case KEY_ESC:
                g_dialog_cancelled = 1;
                /* fall through */
            case KEY_MOUSE_RIGHT:
                g_input_cancelled = 1;
                res_free(bg);
                if (initial_buf != NULL) {
                    res_free(initial_buf);
                }
                g_in_menu = 0;
                return NULL;
            }
        }
    }
}

/* Wrapper around dialog_run_menu starting at item 1. */
u8 dialog_run_menu_1(const char *title, const char *const *items, i16 count)
{
    return dialog_run_menu(title, items, count, 1);
}

/* Writes a text line followed by CRLF to a file descriptor. */
void dialog_write_line(int fd, const char *str)
{
    if (str != NULL) {
        (void)plat_fs_write(fd, str, (u32)strlen(str));
    }
    (void)plat_fs_write(fd, "\r\n", 2U);
}

/* Reads one line (up to 79 chars) from `fd` into an allocated buffer. */
char *dialog_read_line(int fd)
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
    return strcpy((char *)res_alloc((u32)len + 1UL), buf);
}

/* Loads save-slot names from `<g_sav_dir>saves.txt`. */
i16 dialog_load_save_list(char **list)
{
    int fd;
    i16 count;
    i16 i;
    char *line;

    count = 0;
    fd = plat_fs_open_read(res_fmt_temp("%ssaves.txt", g_sav_dir));
    if (fd >= 0) {
        line = dialog_read_line(fd);
        if (line != NULL) {
            count = (i16)atol(line);
            res_free(line);
        }
        for (i = 0; i < count; i++) {
            list[i] = dialog_read_line(fd);
        }
        plat_fs_close(fd);
    }
    return count;
}

/* Writes save-slot names back to `<g_sav_dir>saves.txt`. */
void dialog_write_save_list(const char *const *list, u16 count)
{
    int fd;
    u16 i;
    char num_buf[20];

    fd = plat_fs_open_write(res_fmt_temp("%ssaves.txt", g_sav_dir));
    if (fd >= 0) {
        snprintf(num_buf, sizeof(num_buf), "%u", (unsigned)count);
        dialog_write_line(fd, num_buf);
        for (i = 0; i < count; i++) {
            dialog_write_line(fd, list[i]);
        }
        plat_fs_close(fd);
    }
}

/* Frees all non-empty save-slot strings and zeroes the list entries. */
void dialog_free_save_list(char **list, u16 count)
{
    u16 i;

    for (i = 0; i < count; i++) {
        if (list[i] != NULL && strcmp(list[i], s_empty_slot) != 0) {
            res_free(list[i]);
        }
        list[i] = NULL;
    }
}

/* Interactive menu for adjusting `g_msg_delay` (0..40). */
void dialog_change_msg_delay(void)
{
    const char *items[4];
    u8 choice;
    u8 done;

    done = 0;
    g_active_party = 1;
    do {
        msg_reset_timer();
        dialog_clear();
        msg_show_vga(res_fmt_temp("Message delay is now %d.", (int)g_msg_delay));

        items[0] = (g_msg_delay != 0) ? "Decrease message delay" : NULL;
        items[1] = (g_msg_delay < 40) ? "Increase message delay" : NULL;
        items[2] = "Test";
        items[3] = "Done";

        choice = dialog_run_menu("Change message delay:", items, 4, g_active_party);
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
            msg_reset_timer();
            msg_show_vga(
                res_fmt_temp("This message appears at the message delay of %d.", (int)g_msg_delay)
            );
            msg_show_vga("");
            break;
        case 0:
        case 4:
            done = 1;
            break;
        }
    } while (!done);
}

/* Clears the bottom message box on screen. */
void ui_clear_msg_bar(void)
{
    sprite_blit_rle(engine_ctx().assets.msg_box_sprite, 0xC31DU, g_screen_fb);
    plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Clears the bottom message bar and prints "Cancel". */
void ui_draw_cancel_bar(void)
{
    ui_clear_msg_bar();
    g_text_x = 0x1D;
    g_text_y = 0xB7;
    font_draw_line("Cancel", engine_ctx().assets.font, 0xCF, 0x0F);
    plat_video_present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Main system menu (New/Save/Load/Delete/Quit/Delay/Achievements). */
void dialog_run_system_menu(void)
{
    const char *main_items[8] = {
        "New Game",
        "Save Game",
        "Load Game",
        "Delete Game",
        "Quit Game",
        "Message Delay",
        "Great Achievements",
        "Begin Play"
    };
    const char *yes_no[2] = { "Yes", "No" };
    char **save_list;
    u16 save_count;
    u16 i;
    u8 choice;
    u8 slot;
    u8 done;
    u8 confirmed;

    msg_show_vga("Stronghold V 1.00");
    sprite_blit_rle(engine_ctx().assets.hud_frame_sprite, 0x09AFU, g_screen_fb);
    unit_card_draw_bg();
    dialog_clear();

    save_list = (char **)res_alloc((u32)(100U * sizeof(char *)));
    memset(save_list, 0, 100U * sizeof(char *));
    save_count = 0;
    done = 0;

    do {
        main_items[1] = engine_ctx().world.game_in_progress ? "Save Game" : NULL;
        main_items[7] = (!g_hud_dirty && engine_ctx().world.game_in_progress) ? "Begin Play" : NULL;

        choice = dialog_run_menu_1("Select an option:", main_items, 8);
        msg_show_vga("");

        switch (choice) {
        case 1: /* New Game */
            dialog_clear();
            confirmed = 0;
            if (engine_ctx().world.game_in_progress && engine_ctx().world.game_unsaved) {
                if (dialog_run_menu_1("Game not saved: Are you sure?", yes_no, 2) == 1) {
                    confirmed = 1;
                }
            } else {
                confirmed = 1;
            }
            dialog_clear();
            if (confirmed) {
                app_check_manual();
                dialog_new_world();
            }
            break;

        case 2: /* Save Game */
            dialog_clear();
            dialog_free_save_list(save_list, save_count);
            save_count = (u16)dialog_load_save_list(save_list);
            for (i = 0; i < save_count; i++) {
                if (save_list[i] == NULL) {
                    save_list[i] = s_empty_slot;
                }
            }
            if (save_count < 100) {
                save_list[save_count] = s_empty_slot;
            }
            save_count++;

            ui_draw_cancel_bar();
            slot = dialog_run_menu_1("Save Game:", save_list, (i16)save_count);
            ui_clear_msg_bar();

            if (slot != 0) {
                if (strcmp(save_list[slot - 1], s_empty_slot) == 0) {
                    dialog_clear();
                    ui_draw_cancel_bar();
                    save_list[slot - 1] = dialog_prompt_text(
                        "Name this save:  (Esc to cancel)", 0, NULL
                    );
                    ui_clear_msg_bar();
                } else {
                    dialog_clear();
                    ui_draw_cancel_bar();
                    save_list[slot - 1] = dialog_prompt_text(
                        "Name for this save:  (Esc to cancel)", 0, save_list[slot - 1]
                    );
                    ui_clear_msg_bar();
                }

                if (save_list[slot - 1] != NULL &&
                    strcmp(save_list[slot - 1], s_empty_slot) == 0) {
                    res_free(save_list[slot - 1]);
                    save_list[slot - 1] = NULL;
                }

                if (save_list[slot - 1] != NULL) {
                    if (save_write_slot(slot)) {
                        engine_ctx().world.game_unsaved = 0;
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
                    dialog_write_save_list(save_list, save_count);
                }
            }
            dialog_clear();
            break;

        case 3: /* Load Game */
            dialog_clear();
            dialog_free_save_list(save_list, save_count);
            save_count = (u16)dialog_load_save_list(save_list);
            ui_draw_cancel_bar();
            slot = dialog_run_menu_1("Load Game:", save_list, (i16)save_count);
            ui_clear_msg_bar();
            if (slot != 0) {
                confirmed = 0;
                if (engine_ctx().world.game_in_progress && engine_ctx().world.game_unsaved) {
                    dialog_clear();
                    if (dialog_run_menu_1("Game not saved: Are you sure?", yes_no, 2) == 1) {
                        confirmed = 1;
                    }
                } else {
                    confirmed = 1;
                }
                dialog_clear();
                if (confirmed) {
                    save_load_slot(slot);
                    engine_ctx().world.game_unsaved = 0;
                }
            }
            dialog_clear();
            break;

        case 4: /* Delete Game */
            dialog_clear();
            dialog_free_save_list(save_list, save_count);
            save_count = (u16)dialog_load_save_list(save_list);
            ui_draw_cancel_bar();
            slot = dialog_run_menu_1("Delete Game:", save_list, (i16)save_count);
            ui_clear_msg_bar();
            if (slot != 0) {
                dialog_clear();
                if (dialog_run_menu_1(
                        res_fmt_temp("Delete %s: Are you sure?", save_list[slot - 1]),
                        yes_no, 2) == 1) {
                    save_delete_slot(slot);
                    res_free(save_list[slot - 1]);
                    save_list[slot - 1] = NULL;
                    while (save_count != 0 && save_list[save_count - 1] == NULL) {
                        save_count--;
                    }
                }
            }
            dialog_write_save_list(save_list, save_count);
            dialog_clear();
            break;

        case 5: /* Quit Game */
            dialog_clear();
            if (engine_ctx().world.game_in_progress) {
                save_write_slot(0);
            }
            fatal_error(0);
            break;

        case 6: /* Message Delay */
            dialog_change_msg_delay();
            dialog_clear();
            break;

        case 7: /* Great Achievements */
            highscores_show();
            break;

        case 0:
        case 8: /* Begin Play / Cancel */
            if (!g_hud_dirty && engine_ctx().world.game_in_progress) {
                done = 1;
            }
            break;
        }
    } while (!engine_ctx().world.game_in_progress || !done);

    dialog_free_save_list(save_list, save_count);
    res_free(save_list);
    menu_redraw_world();
}

/* World seed & hostility level picker for New Game. */
void dialog_new_world(void)
{
    u32 world_seeds[5] = { 100UL, 200UL, 300UL, 400UL, 1026093UL };
    const char *hostility_items[5] = {
        "Peaceful", "Aggressive", "Hostile", "Custom", "Return"
    };
    const char *world_items[8] = {
        "First City", "World 1", "World 2", "World 3",
        "World 4", "World 5", "Random", "Return"
    };
    u8 choice;
    u8 world_idx;
    i16 low_cnt;
    i16 med_cnt;
    i16 high_cnt;
    i16 wave2_cnt;

    choice = dialog_run_menu_1("Which new world:", world_items, 7);
    dialog_clear();
    if (choice == 8 || choice == 0) {
        return;
    }
    if (choice == 7) {
        engine_ctx().world.world_seed = plat_ticks();
    } else if (choice == 1) {
        save_load_demo_world();
        return;
    } else {
        engine_ctx().world.world_seed = world_seeds[choice - 2];
    }

    rng_seed(engine_ctx().world.world_seed);
    world_idx = (u8)(choice - 1);

    choice = dialog_run_menu_1("Hostility level:", hostility_items, 5);
    dialog_clear();
    if (choice == 5 || choice == 0) {
        return;
    }

    if (choice == 4) {
        low_cnt = dialog_prompt_num("Low intelligence enemies:", 6);
        dialog_clear();
        if (low_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            low_cnt = 0;
        }
        med_cnt = dialog_prompt_num("Medium intelligence enemies:", 6);
        dialog_clear();
        if (med_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            med_cnt = 0;
        }
        high_cnt = dialog_prompt_num("High intelligence enemies:", 6);
        dialog_clear();
        if (high_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            high_cnt = 0;
        }
        wave2_cnt = dialog_prompt_num("Size of second wave:", 6);
        dialog_clear();
        if (wave2_cnt < 0) {
            if (g_input_cancelled) {
                return;
            }
            wave2_cnt = 0;
        }
        if (low_cnt + med_cnt + high_cnt + wave2_cnt > 60) {
            msg_show_vga("Too many enemies. 60 enemies maximum.");
            return;
        }
        engine_ctx().assets.anim_counts[7]  = (u8)low_cnt;
        engine_ctx().assets.anim_counts[15] = (u8)med_cnt;
        engine_ctx().assets.anim_counts[23] = (u8)high_cnt;
        engine_ctx().assets.anim_counts[31] = (u8)wave2_cnt;
    }

    engine_ctx().world.difficulty = choice;
    engine_ctx().world.world_id = world_idx;
    msg_show_vga("Resetting game...");
    world_new_game();
    msg_show_vga("New world complete.");
}

/* Parses decimal digits from `str`, skipping non-digit characters. */
i16 dialog_parse_digits(const char *str)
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
i16 dialog_prompt_num(const char *title, i16 row)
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
        font_draw_line(title, engine_ctx().assets.font, 0xDE, 7);
    }

    len = 0;
    buf[0] = '\0';
    bg = sprite_capture_rle(
        g_screen_fb,
        0x16,
        (i16)(row * 15 + 0x1D),
        0xDE,
        (i16)(row * 15 + 0x27)
    );

    g_text_x = 0x2A;
    g_text_y = (u16)(row * 15 + 0x1D);
    cursor_x = 0;
    dialog_draw_input_line(bg, buf, &cursor_x, row);
    cutscene_flush_input();

    for (;;) {
        key = dialog_poll_input();
        ch = (u8)(key & 0xFFU);
        if (isdigit((unsigned char)ch) && len < 2) {
            buf[len] = (char)ch;
            buf[len + 1] = '\0';
            if ((u16)(font_measure_str(buf, (u8 *)engine_ctx().assets.font) +
                      font_measure_str("_", (u8 *)engine_ctx().assets.font) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            dialog_draw_input_line(bg, buf, &cursor_x, row);
        } else {
            switch (key) {
            case KEY_BACKSPACE:
            case KEY_LEFT:
            case KEY_NUM_LEFT:
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    dialog_draw_input_line(bg, buf, &cursor_x, row);
                }
                break;

            case KEY_MOUSE_LEFT:
                if (engine_ctx().cursor.drag) {
                    break;
                }
                /* fall through */
            case KEY_ENTER:
                res_free(bg);
                if (len == 0) {
                    return -1;
                }
                return dialog_parse_digits(buf);

            case KEY_ESC:
            case KEY_MOUSE_RIGHT:
                g_input_cancelled = 1;
                res_free(bg);
                return -1;
            }
        }
    }
}

} // namespace stronghold
