/*
 * ui_dialog.c: Modal dialogs, text/number input, system menu, save/load manager,
 *              message delay configurator, and new world selection dialog.
 */
#include <array>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_fs.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

static constexpr char s_empty_slot[] = "<Empty>";

static void flash_dialog_item(GameApp &app, const char *const *items, i16 row, i16 offset);

namespace {

struct ScopedAssetBuf {
    AssetStore &assets;
    void       *ptr = nullptr;

    ScopedAssetBuf(AssetStore &a, void *p) noexcept : assets(a), ptr(p) {}
    ScopedAssetBuf(const ScopedAssetBuf &)            = delete;
    ScopedAssetBuf &operator=(const ScopedAssetBuf &) = delete;

    ~ScopedAssetBuf()
    {
        if (ptr != nullptr) {
            assets.free(ptr);
        }
    }

    void *release() noexcept
    {
        void *p = ptr;
        ptr = nullptr;
        return p;
    }
};

struct ScopedSaveList {
    GameApp                 &app;
    std::array<char *, 100>  entries{};
    u16                      count = 0;

    explicit ScopedSaveList(GameApp &a) noexcept : app(a) {}
    ScopedSaveList(const ScopedSaveList &)            = delete;
    ScopedSaveList &operator=(const ScopedSaveList &) = delete;

    ~ScopedSaveList()
    {
        clear();
    }

    void clear()
    {
        dialog_free_save_list(app, entries.data(), count);
        count = 0;
    }
};

} // namespace

/* Polls mouse and keyboard while animating ticks and FX.
 * Returns KEY_MOUSE_LEFT on left click, KEY_MOUSE_RIGHT on right click, or BIOS key. */
u16 dialog_poll_input(GameApp &app)
{
    u32 last_tick = 0xFFFFFFFFUL;
    i16 old_x;
    i16 old_y;
    i16 released;
    i16 mx, my;
    u8 btn;

    app.cursor.enabled = 0;
    app.cursor.clear_buttons();
    app.cursor.drawn = 0;
    app.cursor.show(&app.hud.screen_rect);

    old_x = (i16)app.cursor.view_x;
    old_y = (i16)app.cursor.view_y;
    released = 0;
    app.cursor.drag = 0;

    for (;;) {
        u32 now = app.plat.input.ticks();
        if (now != last_tick) {
            last_tick = now;
            hud_tick_anim(app);
            render2d_tick_fx(app);
        }
        if (app.plat.input.kbhit()) {
            app.cursor.hide(&app.hud.screen_rect);
            hud_clear_sparkle(app);
            msg_reset_timer(app);
            return input_wait_debug_key(app);
        }
        mx = (i16)app.cursor.view_x;
        my = (i16)app.cursor.view_y;
        btn = app.cursor.poll(&mx, &my);
        app.cursor.view_x = (u16)mx;
        app.cursor.view_y = (u16)my;

        if (!btn) {
            released = 1;
        } else if (released || (i16)app.cursor.view_x != old_x || (i16)app.cursor.view_y != old_y) {
            if (!released) {
                app.cursor.drag = 1;
            }
            app.cursor.hide(&app.hud.screen_rect);
            app.cursor.pixel = app.screen_fb()[(i32)app.cursor.view_y * 320 + (i32)app.cursor.view_x];
            hud_clear_sparkle(app);
            msg_reset_timer(app);
            return key_raw(Key::MouseLeft);
        }
        if (app.cursor.wait_aborted) {
            app.cursor.hide(&app.hud.screen_rect);
            app.cursor.pixel = app.screen_fb()[(i32)app.cursor.view_y * 320 + (i32)app.cursor.view_x];
            hud_clear_sparkle(app);
            msg_reset_timer(app);
            return key_raw(Key::MouseRight);
        }
        app.plat.input.idle();
    }
}

/* Draws the sparkle cursor on the active dialog item. */
void dialog_draw_sparkle(GameApp &app)
{
    app.hud.sparkle_suppress = 0;
    app.hud.sparkle_tick = 0;
    app.hud.sparkle_frame = 1;

    if (app.hud.active_party == 0) {
        app.engine.battle_mut().sel_ent_x = 3;
        app.engine.battle_mut().sel_ent_y = 0xB0;
    } else {
        app.engine.battle_mut().sel_ent_x = 0x16;
        app.engine.battle_mut().sel_ent_y = (i16)((i16)app.hud.active_party * 15 + 11);
    }

    if (app.hud.sparkle_save_buf != nullptr) {
        app.assets.free(app.hud.sparkle_save_buf);
        app.hud.sparkle_save_buf = nullptr;
    }
    app.hud.sparkle_save_buf = sprite_capture_rle(app, 
        app.screen_fb(),
        app.engine.battle_mut().sel_ent_x,
        app.engine.battle_mut().sel_ent_y,
        (i16)(app.engine.battle_mut().sel_ent_x + 13),
        (i16)(app.engine.battle_mut().sel_ent_y + 9)
    );
    sprite_blit_rle(app, 
        app.assets.star_sparkle[0],
        (u16)((i32)app.engine.battle_mut().sel_ent_y * 320 + app.engine.battle_mut().sel_ent_x),
        app.screen_fb()
    );
    app.plat.video.present_rect(app.engine.battle_mut().sel_ent_x, app.engine.battle_mut().sel_ent_y,
                            (i16)(app.engine.battle_mut().sel_ent_x + 13), (i16)(app.engine.battle_mut().sel_ent_y + 9));
    if (!app.cursor.drag) {
        app.play_sfx(0, 1, hud_x_to_pan(app.engine.battle_mut().sel_ent_x));
    }
}

/* Flashes the bullet and text of a dialog option row. */
static void flash_dialog_item(GameApp &app, const char *const *items, i16 row, i16 offset)
{
    sprite_blit_rle(app, app.assets.hud_buttons[8], (u16)(0x2096U + (u16)row * 4800U), app.screen_fb());
    app.hud.text_x = 0x2A;
    app.hud.text_y = (u16)(row * 15 + 0x1D);
    font_draw_line(app, items[row + offset], app.assets.font, 0xDE, 8);
    app.plat.video.present();

    menu_step_time(app, 3);

    sprite_blit_rle(app, app.assets.hud_buttons[7], (u16)(0x2096U + (u16)row * 4800U), app.screen_fb());
    app.hud.text_x = 0x2A;
    app.hud.text_y = (u16)(row * 15 + 0x1D);
    font_draw_line(app, items[row + offset], app.assets.font, 0xDE, 0x0F);
    app.plat.video.present();
}

/* Hit-tests a mouse click against cancel icon or dialog list items. */
u8 dialog_hit_test(GameApp &app, const char *const *items, i16 count, i16 offset)
{
    u16 row;

    /* Preserve original 1993 cancel-icon hit check (original y <= 0xB5 | 0x0E was always true) */
    if (!app.cursor.drag &&
        app.cursor.view_x >= 9 && app.cursor.view_x <= 0x18 &&
        app.cursor.view_y >= 0xB5) {
        return 0;
    }

    if (!app.cursor.drag &&
        app.cursor.view_x >= 0x16 && app.cursor.view_x <= 0x25 &&
        app.cursor.view_y >= 0x1A && app.cursor.view_y <= (u16)(count * 15 + 0x19)) {
        row = (u16)((app.cursor.view_y - 0x1A) / 15);
        if ((u16)(app.cursor.view_y - (row * 15 + 0x1A)) < 15 &&
            items[row + offset] != NULL) {
            flash_dialog_item(app, items, (i16)row, offset);
            app.hud.active_party = (u8)(row + 1);
            return (u8)(row + 1);
        }
    }

    return 0xFF;
}

/* Restores the message frame and clears the dialog viewport. */
void dialog_clear(GameApp &app)
{
    stronghold_draw_msg_frame(app);
    sprite_blit(app, app.assets.hud_overlay_sprite, 0, 0, &app.hud.screen_rect, 16, 0);
    app.plat.video.present();
}

/* Redraws the editable text line and trailing underscore cursor. */
void dialog_draw_input_line(GameApp &app, void *bg, const char *text, u16 *cursor_x, i16 row)
{
    RectBuf clip = { 22, 29, 222, 39, app.screen_fb() };

    clip.x1 = (i16)*cursor_x;
    clip.y1 = (i16)(row * 15 + 0x1D);
    clip.y2 = (i16)(clip.y1 + 11);
    sprite_blit_clipped(app, bg, 0x16, (i16)(row * 15 + 0x1D), &clip, 0);

    app.hud.text_x = 0x2A;
    app.hud.text_y = (u16)(row * 15 + 0x1D);
    font_draw_line(app, text, app.assets.font, 0xDE, 0x0F);

    if (app.hud.text_x < *cursor_x) {
        clip.x1 = (i16)app.hud.text_x;
        sprite_blit_clipped(app, bg, 0x16, (i16)(row * 15 + 0x1D), &clip, 0);
    }
    *cursor_x = app.hud.text_x;
    font_draw_char(app, '_', (u8 *)app.assets.font, 0x0F);
    app.plat.video.present();
}

/* Draws bullet sprites and labels for `count` dialog rows. */
void dialog_draw_items(GameApp &app, const char *const *items, i16 count)
{
    i16 i;

    for (i = 0; i < count; i++) {
        if (items[i] != NULL) {
            sprite_blit_rle(app, app.assets.hud_buttons[7], (u16)(0x2096U + (u16)i * 4800U), app.screen_fb());
            app.hud.text_x = 0x2A;
            app.hud.text_y = (u16)(i * 15 + 0x1D);
            font_draw_line(app, items[i], app.assets.font, 0xDE, 0x0F);
        }
    }
    app.plat.video.present();
}

/* Runs a modal dialog list (with "More" pagination when > 8 items). */
u8 dialog_run_menu(GameApp &app, const char *title, const char *const *items, i16 count, u8 init_sel)
{
    const char *page_items[8];
    i16 page_count;
    i16 page_off;
    u8 i;
    u8 hit;
    u16 key;

    app.hud.vga_fb = app.screen_fb();
    if (title != NULL) {
        app.hud.text_x = 0x16;
        app.hud.text_y = 0x0B;
        font_draw_line(app, title, app.assets.font, 0xDE, 7);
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

    dialog_draw_items(app, page_items, page_count);

    app.hud.active_party = init_sel;
    while ((i16)app.hud.active_party <= page_count && page_items[app.hud.active_party - 1] == NULL) {
        app.hud.active_party++;
    }
    if ((i16)app.hud.active_party > page_count) {
        app.hud.active_party = 0;
    }

    dialog_draw_sparkle(app);
    cutscene_flush_input(app);
    app.hud.in_menu = 1;

    for (;;) {
        key = dialog_poll_input(app);
        switch (to_key(key)) {
        case Key::Up:
        case Key::NumUp:
            do {
                app.hud.active_party--;
                if (app.hud.active_party == 0xFF) {
                    app.hud.active_party = (u8)page_count;
                }
            } while (app.hud.active_party != 0 && page_items[app.hud.active_party - 1] == NULL);
            dialog_draw_sparkle(app);
            break;

        case Key::Down:
        case Key::NumDown:
            do {
                app.hud.active_party++;
                if ((i16)app.hud.active_party > page_count) {
                    app.hud.active_party = 0;
                }
            } while (app.hud.active_party != 0 && page_items[app.hud.active_party - 1] == NULL);
            dialog_draw_sparkle(app);
            break;

        case Key::PgUp:
        case Key::NumPgUp:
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
                dialog_clear(app);
                if (title != NULL) {
                    app.hud.text_x = 0x16;
                    app.hud.text_y = 0x0B;
                    font_draw_line(app, title, app.assets.font, 0xDE, 7);
                }
                dialog_draw_items(app, page_items, page_count);
                app.hud.active_party = 8;
                dialog_draw_sparkle(app);
            }
            break;

        case Key::PgDn:
        case Key::NumPgDn:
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
                dialog_clear(app);
                if (title != NULL) {
                    app.hud.text_x = 0x16;
                    app.hud.text_y = 0x0B;
                    font_draw_line(app, title, app.assets.font, 0xDE, 7);
                }
                dialog_draw_items(app, page_items, page_count);
                app.hud.active_party = 8;
                dialog_draw_sparkle(app);
            }
            break;

        case Key::MouseLeft:
            hit = dialog_hit_test(app, page_items, page_count, 0);
            if (hit == 0xFF) {
                break;
            }
            app.hud.active_party = hit;
            /* fall through */
        case Key::Enter:
            if (app.hud.active_party > 0) {
                flash_dialog_item(app, page_items, (i16)((i16)app.hud.active_party - 1), 0);
            }
            if (count > 8 && app.hud.active_party == 8) {
                if (page_off + 7 < count) {
                    page_off = (i16)(page_off + 7);
                } else {
                    page_off = 0;
                }
                memset(page_items, 0, 7U * sizeof(page_items[0]));
                for (i = 0; i < 7 && (i16)i + page_off < count; i++) {
                    page_items[i] = items[i + page_off];
                }
                dialog_clear(app);
                if (title != NULL) {
                    app.hud.text_x = 0x16;
                    app.hud.text_y = 0x0B;
                    font_draw_line(app, title, app.assets.font, 0xDE, 7);
                }
                dialog_draw_items(app, page_items, page_count);
                dialog_draw_sparkle(app);
            } else {
                app.hud.in_menu = 0;
                if (app.hud.active_party == 0) {
                    return 0;
                }
                return (u8)(app.hud.active_party + page_off);
            }
            break;

        case Key::Esc:
        case Key::MouseRight:
            app.hud.in_menu = 0;
            return 0;

        default:
            break;
        }
    }
}

/* Prompts the player for a text string in the modal dialog area. */
char *dialog_prompt_text(GameApp &app, const char *title, i16 row, char *initial_buf)
{
    ScopedAssetBuf owned_initial{ app.assets, initial_buf };
    char buf[80];
    u16 cursor_x;
    u8 len;
    u16 key;
    u8 ch;

    app.hud.dialog_cancelled = 0;
    app.hud.input_cancelled = 0;
    if (title != NULL) {
        app.hud.text_x = 0x16;
        app.hud.text_y = 0x0B;
        font_draw_line(app, title, app.assets.font, 0xDE, 7);
    }

    if (initial_buf != NULL) {
        strcpy(buf, initial_buf);
    } else {
        buf[0] = '\0';
    }
    len = (u8)strlen(buf);

    ScopedAssetBuf bg{ app.assets, sprite_capture_rle(app,
        app.screen_fb(),
        0x16,
        (i16)(row * 15 + 0x1D),
        0xDE,
        (i16)(row * 15 + 0x29)
    ) };

    app.hud.text_x = 0x2A;
    app.hud.text_y = (u16)(row * 15 + 0x1D);
    cursor_x = 0;
    dialog_draw_input_line(app, bg.ptr, buf, &cursor_x, row);
    sprite_blit_rle(app, app.assets.hud_buttons[7], (u16)(0x2096U + (u16)row * 4800U), app.screen_fb());
    app.plat.video.present();
    cutscene_flush_input(app);
    app.hud.in_menu = 1;

    for (;;) {
        key = dialog_poll_input(app);
        ch = (u8)(key & 0xFFU);
        if (ch >= 0x20 && ch <= 0x7E && len < 79 && ch != '@') {
            buf[len] = (char)ch;
            buf[len + 1] = '\0';
            if ((u16)(font_measure_str(buf, (u8 *)app.assets.font) +
                      font_measure_str("_", (u8 *)app.assets.font) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            dialog_draw_input_line(app, bg.ptr, buf, &cursor_x, row);
        } else {
            switch (to_key(key)) {
            case Key::Backspace:
            case Key::Left:
            case Key::NumLeft:
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    dialog_draw_input_line(app, bg.ptr, buf, &cursor_x, row);
                }
                break;

            case Key::MouseLeft:
                if (!app.cursor.drag &&
                    app.cursor.view_x >= 9 && app.cursor.view_x <= 0x18 &&
                    app.cursor.view_y >= 0xB5) {
                    app.hud.input_cancelled = 1;
                    app.hud.in_menu = 0;
                    return NULL;
                }
                if (!(!app.cursor.drag &&
                      app.cursor.view_x >= 0x16 && app.cursor.view_x <= 0x25 &&
                      app.cursor.view_y >= (u16)(row * 15 + 0x1A) &&
                      app.cursor.view_y <= (u16)(row * 15 + 0x28))) {
                    break;
                }
                /* fall through */
            case Key::Enter:
                app.hud.in_menu = 0;
                if (len == 0) {
                    return NULL;
                }
                {
                    char *out = (char *)app.assets.realloc(owned_initial.ptr, (u32)len + 1UL);
                    owned_initial.release();
                    return strcpy(out, buf);
                }

            case Key::Esc:
                app.hud.dialog_cancelled = 1;
                /* fall through */
            case Key::MouseRight:
                app.hud.input_cancelled = 1;
                app.hud.in_menu = 0;
                return NULL;

            default:
                break;
            }
        }
    }
}

/* Wrapper around dialog_run_menu starting at item 1. */
u8 dialog_run_menu_1(GameApp &app, const char *title, const char *const *items, i16 count)
{
    return dialog_run_menu(app, title, items, count, 1);
}

/* Writes a text line followed by CRLF to a file descriptor. */
void dialog_write_line(GameApp &app, int fd, const char *str)
{
    if (str != NULL) {
        (void)app.plat.fs.write(fd, str, (u32)strlen(str));
    }
    (void)app.plat.fs.write(fd, "\r\n", 2U);
}

/* Reads one line (up to 79 chars) from `fd` into an allocated buffer. */
char *dialog_read_line(GameApp &app, int fd)
{
    char buf[80];
    i16 len;

    len = 0;
    while (len < 79) {
        if (app.plat.fs.read(fd, &buf[len], 1U) != 1 || buf[len] == '\n') {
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
    return strcpy((char *)app.assets.alloc((u32)len + 1UL), buf);
}

/* Loads save-slot names from `<g_sav_dir>saves.txt`. */
i16 dialog_load_save_list(GameApp &app, char **list)
{
    int fd;
    i16 count;
    i16 i;
    char *line;

    count = 0;
    fd = app.plat.fs.open_read(app.assets.fmt_temp("%ssaves.txt", app.engine.config_mut().sav_dir.data()));
    if (fd >= 0) {
        line = dialog_read_line(app, fd);
        if (line != NULL) {
            count = (i16)atol(line);
            app.assets.free(line);
        }
        if (count < 0) {
            count = 0;
        } else if (count > 100) {
            count = 100;
        }
        for (i = 0; i < count; i++) {
            list[i] = dialog_read_line(app, fd);
        }
        app.plat.fs.close(fd);
    }
    return count;
}

/* Writes save-slot names back to `<g_sav_dir>saves.txt`. */
void dialog_write_save_list(GameApp &app, const char *const *list, u16 count)
{
    int fd;
    u16 i;
    char num_buf[20];

    fd = app.plat.fs.open_write(app.assets.fmt_temp("%ssaves.txt", app.engine.config_mut().sav_dir.data()));
    if (fd >= 0) {
        snprintf(num_buf, sizeof(num_buf), "%u", (unsigned)count);
        dialog_write_line(app, fd, num_buf);
        for (i = 0; i < count; i++) {
            dialog_write_line(app, fd, list[i]);
        }
        app.plat.fs.close(fd);
    }
}

/* Frees all non-empty save-slot strings and zeroes the list entries. */
void dialog_free_save_list(GameApp &app, char **list, u16 count)
{
    u16 i;

    for (i = 0; i < count; i++) {
        if (list[i] != NULL && strcmp(list[i], s_empty_slot) != 0) {
            app.assets.free(list[i]);
        }
        list[i] = NULL;
    }
}

/* Interactive menu for adjusting `g_msg_delay` (0..40). */
void dialog_change_msg_delay(GameApp &app)
{
    const char *items[4];
    u8 choice;
    u8 done;

    done = 0;
    app.hud.active_party = 1;
    do {
        msg_reset_timer(app);
        dialog_clear(app);
        msg_show_vga(app, app.assets.fmt_temp("Message delay is now %d.", (int)app.engine.config_mut().msg_delay));

        items[0] = (app.engine.config_mut().msg_delay != 0) ? "Decrease message delay" : NULL;
        items[1] = (app.engine.config_mut().msg_delay < 40) ? "Increase message delay" : NULL;
        items[2] = "Test";
        items[3] = "Done";

        choice = dialog_run_menu(app, "Change message delay:", items, 4, app.hud.active_party);
        switch (choice) {
        case 1:
            if (app.engine.config_mut().msg_delay != 0) {
                app.engine.config_mut().msg_delay--;
            }
            break;
        case 2:
            if (app.engine.config_mut().msg_delay < 40) {
                app.engine.config_mut().msg_delay++;
            }
            break;
        case 3:
            msg_reset_timer(app);
            msg_show_vga(app, 
                app.assets.fmt_temp("This message appears at the message delay of %d.", (int)app.engine.config_mut().msg_delay)
            );
            msg_show_vga(app, "");
            break;
        case 0:
        case 4:
            done = 1;
            break;
        }
    } while (!done);
}

/* Clears the bottom message box on screen. */
void ui_clear_msg_bar(GameApp &app)
{
    sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
    app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Clears the bottom message bar and prints "Cancel". */
void ui_draw_cancel_bar(GameApp &app)
{
    ui_clear_msg_bar(app);
    app.hud.text_x = 0x1D;
    app.hud.text_y = 0xB7;
    font_draw_line(app, "Cancel", app.assets.font, 0xCF, 0x0F);
    app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Main system menu (New/Save/Load/Delete/Quit/Delay/Achievements). */
void dialog_run_system_menu(GameApp &app)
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
    ScopedSaveList saves{ app };
    u16 i;
    u8 choice;
    u8 slot;
    u8 done;
    u8 confirmed;

    msg_show_vga(app, "Stronghold V 1.00");
    sprite_blit_rle(app, app.assets.hud_frame_sprite, 0x09AFU, app.screen_fb());
    unit_card_draw_bg(app);
    dialog_clear(app);

    done = 0;

    do {
        main_items[1] = app.engine.world_mut().game_in_progress ? "Save Game" : NULL;
        main_items[7] = (!app.engine.config_mut().hud_dirty && app.engine.world_mut().game_in_progress) ? "Begin Play" : NULL;

        choice = dialog_run_menu_1(app, "Select an option:", main_items, 8);
        msg_show_vga(app, "");

        switch (choice) {
        case 1: /* New Game */
            dialog_clear(app);
            confirmed = 0;
            if (app.engine.world_mut().game_in_progress && app.engine.world_mut().game_unsaved) {
                if (dialog_run_menu_1(app, "Game not saved: Are you sure?", yes_no, 2) == 1) {
                    confirmed = 1;
                }
            } else {
                confirmed = 1;
            }
            dialog_clear(app);
            if (confirmed) {
                app_check_manual(app);
                dialog_new_world(app);
            }
            break;

        case 2: /* Save Game */
            dialog_clear(app);
            saves.clear();
            saves.count = (u16)dialog_load_save_list(app, saves.entries.data());
            for (i = 0; i < saves.count; i++) {
                if (saves.entries[i] == NULL) {
                    saves.entries[i] = const_cast<char *>(s_empty_slot);
                }
            }
            if (saves.count < 100) {
                saves.entries[saves.count] = const_cast<char *>(s_empty_slot);
                saves.count++;
            }

            ui_draw_cancel_bar(app);
            slot = dialog_run_menu_1(app, "Save Game:", saves.entries.data(), (i16)saves.count);
            ui_clear_msg_bar(app);

            if (slot != 0) {
                if (strcmp(saves.entries[slot - 1], s_empty_slot) == 0) {
                    dialog_clear(app);
                    ui_draw_cancel_bar(app);
                    saves.entries[slot - 1] = dialog_prompt_text(app, 
                        "Name this save:  (Esc to cancel)", 0, NULL
                    );
                    ui_clear_msg_bar(app);
                } else {
                    dialog_clear(app);
                    ui_draw_cancel_bar(app);
                    char *prev = saves.entries[slot - 1];
                    saves.entries[slot - 1] = NULL;
                    saves.entries[slot - 1] = dialog_prompt_text(app, 
                        "Name for this save:  (Esc to cancel)", 0, prev
                    );
                    ui_clear_msg_bar(app);
                }

                if (saves.entries[slot - 1] != NULL &&
                    strcmp(saves.entries[slot - 1], s_empty_slot) == 0) {
                    app.assets.free(saves.entries[slot - 1]);
                    saves.entries[slot - 1] = NULL;
                }

                if (saves.entries[slot - 1] != NULL) {
                    if (app.engine.saves().write_slot(slot)) {
                        app.engine.world_mut().game_unsaved = 0;
                    } else {
                        app.assets.free(saves.entries[slot - 1]);
                        saves.entries[slot - 1] = NULL;
                    }
                    for (i = 0; i < saves.count; i++) {
                        if (saves.entries[i] != NULL && strcmp(saves.entries[i], s_empty_slot) == 0) {
                            saves.entries[i] = NULL;
                        }
                    }
                    while (saves.count != 0 && saves.entries[saves.count - 1] == NULL) {
                        saves.count--;
                    }
                    dialog_write_save_list(app, saves.entries.data(), saves.count);
                }
            }
            dialog_clear(app);
            break;

        case 3: /* Load Game */
            dialog_clear(app);
            saves.clear();
            saves.count = (u16)dialog_load_save_list(app, saves.entries.data());
            ui_draw_cancel_bar(app);
            slot = dialog_run_menu_1(app, "Load Game:", saves.entries.data(), (i16)saves.count);
            ui_clear_msg_bar(app);
            if (slot != 0) {
                confirmed = 0;
                if (app.engine.world_mut().game_in_progress && app.engine.world_mut().game_unsaved) {
                    dialog_clear(app);
                    if (dialog_run_menu_1(app, "Game not saved: Are you sure?", yes_no, 2) == 1) {
                        confirmed = 1;
                    }
                } else {
                    confirmed = 1;
                }
                dialog_clear(app);
                if (confirmed) {
                    app.engine.saves().load_slot(slot);
                    app.engine.world_mut().game_unsaved = 0;
                }
            }
            dialog_clear(app);
            break;

        case 4: /* Delete Game */
            dialog_clear(app);
            saves.clear();
            saves.count = (u16)dialog_load_save_list(app, saves.entries.data());
            ui_draw_cancel_bar(app);
            slot = dialog_run_menu_1(app, "Delete Game:", saves.entries.data(), (i16)saves.count);
            ui_clear_msg_bar(app);
            if (slot != 0) {
                dialog_clear(app);
                if (dialog_run_menu_1(app, 
                        app.assets.fmt_temp("Delete %s: Are you sure?", saves.entries[slot - 1]),
                        yes_no, 2) == 1) {
                    app.engine.saves().delete_slot(slot);
                    app.assets.free(saves.entries[slot - 1]);
                    saves.entries[slot - 1] = NULL;
                    while (saves.count != 0 && saves.entries[saves.count - 1] == NULL) {
                        saves.count--;
                    }
                }
            }
            dialog_write_save_list(app, saves.entries.data(), saves.count);
            dialog_clear(app);
            break;

        case 5: /* Quit Game */
            dialog_clear(app);
            if (app.engine.world_mut().game_in_progress) {
                app.engine.saves().write_slot(0);
            }
            app.fatal_error(0);
            break;

        case 6: /* Message Delay */
            dialog_change_msg_delay(app);
            dialog_clear(app);
            break;

        case 7: /* Great Achievements */
            highscores_show(app);
            break;

        case 0:
        case 8: /* Begin Play / Cancel */
            if (!app.engine.config_mut().hud_dirty && app.engine.world_mut().game_in_progress) {
                done = 1;
            }
            break;
        }
    } while (!app.engine.world_mut().game_in_progress || !done);

    saves.clear();
    menu_redraw_world(app);
}

/* World seed & hostility level picker for New Game. */
void dialog_new_world(GameApp &app)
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

    choice = dialog_run_menu_1(app, "Which new world:", world_items, 7);
    dialog_clear(app);
    if (choice == 8 || choice == 0) {
        return;
    }
    if (choice == 7) {
        app.engine.world_mut().world_seed = app.plat.input.ticks();
    } else if (choice == 1) {
        save_load_demo_world(app);
        return;
    } else {
        app.engine.world_mut().world_seed = world_seeds[choice - 2];
    }

    app.engine.rng().seed(app.engine.world_mut().world_seed);
    world_idx = (u8)(choice - 1);

    choice = dialog_run_menu_1(app, "Hostility level:", hostility_items, 5);
    dialog_clear(app);
    if (choice == 5 || choice == 0) {
        return;
    }

    if (choice == 4) {
        low_cnt = dialog_prompt_num(app, "Low intelligence enemies:", 6);
        dialog_clear(app);
        if (low_cnt < 0) {
            if (app.hud.input_cancelled) {
                return;
            }
            low_cnt = 0;
        }
        med_cnt = dialog_prompt_num(app, "Medium intelligence enemies:", 6);
        dialog_clear(app);
        if (med_cnt < 0) {
            if (app.hud.input_cancelled) {
                return;
            }
            med_cnt = 0;
        }
        high_cnt = dialog_prompt_num(app, "High intelligence enemies:", 6);
        dialog_clear(app);
        if (high_cnt < 0) {
            if (app.hud.input_cancelled) {
                return;
            }
            high_cnt = 0;
        }
        wave2_cnt = dialog_prompt_num(app, "Size of second wave:", 6);
        dialog_clear(app);
        if (wave2_cnt < 0) {
            if (app.hud.input_cancelled) {
                return;
            }
            wave2_cnt = 0;
        }
        if (low_cnt + med_cnt + high_cnt + wave2_cnt > 60) {
            msg_show_vga(app, "Too many enemies. 60 enemies maximum.");
            return;
        }
        app.engine.world_mut().spawn_params[7]  = (u8)low_cnt;
        app.engine.world_mut().spawn_params[15] = (u8)med_cnt;
        app.engine.world_mut().spawn_params[23] = (u8)high_cnt;
        app.engine.world_mut().spawn_params[31] = (u8)wave2_cnt;
    }

    app.engine.world_mut().difficulty = choice;
    app.engine.world_mut().world_id = world_idx;
    msg_show_vga(app, "Resetting game...");
    app.engine.world_gen().new_game();
    msg_show_vga(app, "New world complete.");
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
i16 dialog_prompt_num(GameApp &app, const char *title, i16 row)
{
    char buf[80];
    u16 cursor_x;
    u8 len;
    u16 key;
    u8 ch;

    app.hud.input_cancelled = 0;
    if (title != NULL) {
        app.hud.text_x = 0x16;
        app.hud.text_y = 0x0B;
        font_draw_line(app, title, app.assets.font, 0xDE, 7);
    }

    len = 0;
    buf[0] = '\0';
    ScopedAssetBuf bg{ app.assets, sprite_capture_rle(app,
        app.screen_fb(),
        0x16,
        (i16)(row * 15 + 0x1D),
        0xDE,
        (i16)(row * 15 + 0x27)
    ) };

    app.hud.text_x = 0x2A;
    app.hud.text_y = (u16)(row * 15 + 0x1D);
    cursor_x = 0;
    dialog_draw_input_line(app, bg.ptr, buf, &cursor_x, row);
    cutscene_flush_input(app);

    for (;;) {
        key = dialog_poll_input(app);
        ch = (u8)(key & 0xFFU);
        if (isdigit((unsigned char)ch) && len < 2) {
            buf[len] = (char)ch;
            buf[len + 1] = '\0';
            if ((u16)(font_measure_str(buf, (u8 *)app.assets.font) +
                      font_measure_str("_", (u8 *)app.assets.font) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            dialog_draw_input_line(app, bg.ptr, buf, &cursor_x, row);
        } else {
            switch (to_key(key)) {
            case Key::Backspace:
            case Key::Left:
            case Key::NumLeft:
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    dialog_draw_input_line(app, bg.ptr, buf, &cursor_x, row);
                }
                break;

            case Key::MouseLeft:
                if (app.cursor.drag) {
                    break;
                }
                /* fall through */
            case Key::Enter:
                if (len == 0) {
                    return -1;
                }
                return dialog_parse_digits(buf);

            case Key::Esc:
            case Key::MouseRight:
                app.hud.input_cancelled = 1;
                return -1;

            default:
                break;
            }
        }
    }
}

} // namespace stronghold
