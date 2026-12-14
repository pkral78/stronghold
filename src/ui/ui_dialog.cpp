/*
 * ui_dialog.cpp: DialogSystem — modal dialogs, text/number input, system menu,
 *                save/load manager, message delay configurator, and new world
 *                selection dialog.
 */
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "dialog_system.hpp"
#include "asset_store.hpp"
#include "game_engine.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

static constexpr char s_empty_slot[] = "<Empty>";

namespace {

struct ScopedSaveList {
    DialogSystem            &dialogs;
    std::array<char *, 100>  entries{};
    u16                      count = 0;

    explicit ScopedSaveList(DialogSystem &d) noexcept : dialogs(d) {}
    ScopedSaveList(const ScopedSaveList &)            = delete;
    ScopedSaveList &operator=(const ScopedSaveList &) = delete;

    ~ScopedSaveList()
    {
        clear();
    }

    void clear()
    {
        dialogs.free_save_list(entries.data(), count);
        count = 0;
    }
};

} // namespace

void DialogSystem::set_sparkle_save_buf(u8 *ptr) noexcept
{
    sparkle_save_buf_.reset(ui_.assets(), ptr);
}

/* Polls mouse and keyboard while animating ticks and FX.
 * Returns KEY_MOUSE_LEFT on left click, KEY_MOUSE_RIGHT on right click, or BIOS key. */
u16 DialogSystem::poll_input()
{
    u32 last_tick = 0xFFFFFFFFUL;
    i16 old_x;
    i16 old_y;
    i16 released;
    i16 mx, my;
    u8 btn;

    ui_.cursor().enabled = 0;
    ui_.cursor().clear_buttons();
    ui_.cursor().drawn = 0;
    ui_.cursor().show(&ui_.hud().screen_rect);

    old_x = static_cast<i16>(ui_.cursor().view_x);
    old_y = static_cast<i16>(ui_.cursor().view_y);
    released = 0;
    ui_.cursor().drag = 0;

    for (;;) {
        u32 now = ui_.plat().input.ticks();
        if (now != last_tick) {
            last_tick = now;
            ui_.hud_input().tick_anim();
            ui_.view_input().tick_fx();
        }
        if (ui_.plat().input.kbhit()) {
            ui_.cursor().hide(&ui_.hud().screen_rect);
            ui_.hud_input().clear_sparkle();
            ui_.msg_wait().reset_timer();
            return ui_.hud_input().wait_debug_key();
        }
        mx = static_cast<i16>(ui_.cursor().view_x);
        my = static_cast<i16>(ui_.cursor().view_y);
        btn = ui_.cursor().poll(&mx, &my);
        ui_.cursor().view_x = static_cast<u16>(mx);
        ui_.cursor().view_y = static_cast<u16>(my);

        if (!btn) {
            released = 1;
        } else if (released || static_cast<i16>(ui_.cursor().view_x) != old_x ||
                   static_cast<i16>(ui_.cursor().view_y) != old_y) {
            if (!released) {
                ui_.cursor().drag = 1;
            }
            ui_.cursor().hide(&ui_.hud().screen_rect);
            ui_.cursor().pixel = ui_.screen_fb()[static_cast<i32>(ui_.cursor().view_y) * 320 +
                                                 static_cast<i32>(ui_.cursor().view_x)];
            ui_.hud_input().clear_sparkle();
            ui_.msg_wait().reset_timer();
            return key_raw(Key::MouseLeft);
        }
        if (ui_.cursor().wait_aborted) {
            ui_.cursor().hide(&ui_.hud().screen_rect);
            ui_.cursor().pixel = ui_.screen_fb()[static_cast<i32>(ui_.cursor().view_y) * 320 +
                                                 static_cast<i32>(ui_.cursor().view_x)];
            ui_.hud_input().clear_sparkle();
            ui_.msg_wait().reset_timer();
            return key_raw(Key::MouseRight);
        }
        ui_.plat().input.idle();
    }
}

/* Draws the sparkle cursor on the active dialog item. */
void DialogSystem::draw_sparkle()
{
    ui_.hud().sparkle_suppress = 0;
    sparkle_tick = 0;
    ui_.hud().sparkle_frame = 1;

    BattleScene &battle = ui_.engine().battle_mut();
    if (ui_.hud_input().active_party == 0) {
        battle.sel_ent_x = 3;
        battle.sel_ent_y = 0xB0;
    } else {
        battle.sel_ent_x = 0x16;
        battle.sel_ent_y = static_cast<i16>(static_cast<i16>(ui_.hud_input().active_party) * 15 + 11);
    }

    sparkle_save_buf_.reset();
    set_sparkle_save_buf(ui_.renderer().blitter().capture_rle(
        ui_.screen_fb(),
        battle.sel_ent_x,
        battle.sel_ent_y,
        static_cast<i16>(battle.sel_ent_x + 13),
        static_cast<i16>(battle.sel_ent_y + 9)
    ));
    ui_.renderer().blitter().blit_rle(
        ui_.assets().star_sparkle[0],
        static_cast<u16>(static_cast<i32>(battle.sel_ent_y) * 320 + battle.sel_ent_x),
        ui_.screen_fb()
    );
    ui_.plat().video.present_rect(
        battle.sel_ent_x,
        battle.sel_ent_y,
        static_cast<i16>(battle.sel_ent_x + 13),
        static_cast<i16>(battle.sel_ent_y + 9)
    );
    if (!ui_.cursor().drag) {
        ui_.play_sfx(0, 1, HudInputController::x_to_pan(battle.sel_ent_x));
    }
}

/* Flashes the bullet and text of a dialog option row. */
void DialogSystem::flash_item(const char *const *items, i16 row, i16 offset)
{
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[8], static_cast<u16>(0x2096U + static_cast<u16>(row) * 4800U), ui_.screen_fb());
    ui_.hud().text_x = 0x2A;
    ui_.hud().text_y = static_cast<u16>(row * 15 + 0x1D);
    ui_.renderer().font().draw_line(items[row + offset], ui_.assets().font, 0xDE, 8);
    ui_.plat().video.present();

    ui_.menu().step_time(3);

    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[7], static_cast<u16>(0x2096U + static_cast<u16>(row) * 4800U), ui_.screen_fb());
    ui_.hud().text_x = 0x2A;
    ui_.hud().text_y = static_cast<u16>(row * 15 + 0x1D);
    ui_.renderer().font().draw_line(items[row + offset], ui_.assets().font, 0xDE, 0x0F);
    ui_.plat().video.present();
}

/* Hit-tests a mouse click against cancel icon or dialog list items. */
u8 DialogSystem::hit_test(const char *const *items, i16 count, i16 offset)
{
    u16 row;

    /* Preserve original 1993 cancel-icon hit check (original y <= 0xB5 | 0x0E was always true) */
    if (!ui_.cursor().drag &&
        ui_.cursor().view_x >= 9 && ui_.cursor().view_x <= 0x18 &&
        ui_.cursor().view_y >= 0xB5) {
        return 0;
    }

    if (!ui_.cursor().drag &&
        ui_.cursor().view_x >= 0x16 && ui_.cursor().view_x <= 0x25 &&
        ui_.cursor().view_y >= 0x1A && ui_.cursor().view_y <= static_cast<u16>(count * 15 + 0x19)) {
        row = static_cast<u16>((ui_.cursor().view_y - 0x1A) / 15);
        if (static_cast<u16>(ui_.cursor().view_y - (row * 15 + 0x1A)) < 15 &&
            items[row + offset] != nullptr) {
            flash_item(items, static_cast<i16>(row), offset);
            ui_.hud_input().active_party = static_cast<u8>(row + 1);
            return static_cast<u8>(row + 1);
        }
    }

    return 0xFF;
}

/* Restores the message frame and clears the dialog viewport. */
void DialogSystem::clear()
{
    ui_.plat().video.set_truecolor_rect(0, 0, 0, 0, false);
    ui_.renderer().hud().draw_msg_frame();
    ui_.renderer().blitter().blit(ui_.assets().hud_overlay_sprite, 0, 0, &ui_.hud().screen_rect, 16, 0);
    ui_.plat().video.present();
}

/* Redraws the editable text line and trailing underscore cursor. */
void DialogSystem::draw_input_line(void *bg, const char *text, u16 *cursor_x, i16 row)
{
    RectBuf clip = { 22, 29, 222, 39, ui_.screen_fb() };

    clip.x1 = static_cast<i16>(*cursor_x);
    clip.y1 = static_cast<i16>(row * 15 + 0x1D);
    clip.y2 = static_cast<i16>(clip.y1 + 11);
    ui_.renderer().blitter().blit_clipped(bg, 0x16, static_cast<i16>(row * 15 + 0x1D), &clip, 0);

    ui_.hud().text_x = 0x2A;
    ui_.hud().text_y = static_cast<u16>(row * 15 + 0x1D);
    ui_.renderer().font().draw_line(text, ui_.assets().font, 0xDE, 0x0F);

    if (ui_.hud().text_x < *cursor_x) {
        clip.x1 = static_cast<i16>(ui_.hud().text_x);
        ui_.renderer().blitter().blit_clipped(bg, 0x16, static_cast<i16>(row * 15 + 0x1D), &clip, 0);
    }
    *cursor_x = ui_.hud().text_x;
    ui_.renderer().font().draw_char('_', static_cast<u8 *>(ui_.assets().font), 0x0F);
    ui_.plat().video.present();
}

/* Draws bullet sprites and labels for `count` dialog rows. */
void DialogSystem::draw_items(const char *const *items, i16 count)
{
    for (i16 i = 0; i < count; i++) {
        if (items[i] != nullptr) {
            ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[7], static_cast<u16>(0x2096U + static_cast<u16>(i) * 4800U), ui_.screen_fb());
            ui_.hud().text_x = 0x2A;
            ui_.hud().text_y = static_cast<u16>(i * 15 + 0x1D);
            ui_.renderer().font().draw_line(items[i], ui_.assets().font, 0xDE, 0x0F);
        }
    }
    ui_.plat().video.present();
}

/* Runs a modal dialog list (with "More" pagination when > 8 items). */
u8 DialogSystem::run_menu(const char *title, const char *const *items, i16 count, u8 init_sel)
{
    const char *page_items[8];
    i16 page_count;
    i16 page_off;
    u8 i;
    u8 hit;
    u16 key;

    ui_.hud().vga_fb = ui_.screen_fb();
    if (title != nullptr) {
        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = 0x0B;
        ui_.renderer().font().draw_line(title, ui_.assets().font, 0xDE, 7);
    }

    page_off = 0;
    if (count > 8) {
        page_count = 8;
    } else {
        page_count = count;
    }

    for (i = 0; static_cast<i16>(i) < page_count; i++) {
        page_items[i] = items[i];
    }
    if (count > 8) {
        page_items[7] = "More";
    }

    draw_items(page_items, page_count);

    ui_.hud_input().active_party = init_sel;
    while (static_cast<i16>(ui_.hud_input().active_party) <= page_count &&
           page_items[ui_.hud_input().active_party - 1] == nullptr) {
        ui_.hud_input().active_party++;
    }
    if (static_cast<i16>(ui_.hud_input().active_party) > page_count) {
        ui_.hud_input().active_party = 0;
    }

    draw_sparkle();
    ui_.cutscenes().flush_input();
    ui_.hud().in_menu = 1;

    for (;;) {
        key = poll_input();
        switch (to_key(key)) {
        case Key::Up:
        case Key::NumUp:
            do {
                ui_.hud_input().active_party--;
                if (ui_.hud_input().active_party == 0xFF) {
                    ui_.hud_input().active_party = static_cast<u8>(page_count);
                }
            } while (ui_.hud_input().active_party != 0 && page_items[ui_.hud_input().active_party - 1] == nullptr);
            draw_sparkle();
            break;

        case Key::Down:
        case Key::NumDown:
            do {
                ui_.hud_input().active_party++;
                if (static_cast<i16>(ui_.hud_input().active_party) > page_count) {
                    ui_.hud_input().active_party = 0;
                }
            } while (ui_.hud_input().active_party != 0 && page_items[ui_.hud_input().active_party - 1] == nullptr);
            draw_sparkle();
            break;

        case Key::PgUp:
        case Key::NumPgUp:
            if (count > 8) {
                if (page_off == 0) {
                    page_off = static_cast<i16>(((count - 1) / 7) * 7);
                } else {
                    page_off = static_cast<i16>(page_off - 7);
                }
                std::memset(page_items, 0, 7U * sizeof(page_items[0]));
                for (i = 0; i < 7 && static_cast<i16>(i) + page_off < count; i++) {
                    page_items[i] = items[i + page_off];
                }
                clear();
                if (title != nullptr) {
                    ui_.hud().text_x = 0x16;
                    ui_.hud().text_y = 0x0B;
                    ui_.renderer().font().draw_line(title, ui_.assets().font, 0xDE, 7);
                }
                draw_items(page_items, page_count);
                ui_.hud_input().active_party = 8;
                draw_sparkle();
            }
            break;

        case Key::PgDn:
        case Key::NumPgDn:
            if (count > 8) {
                if (page_off + 7 < count) {
                    page_off = static_cast<i16>(page_off + 7);
                } else {
                    page_off = 0;
                }
                std::memset(page_items, 0, 7U * sizeof(page_items[0]));
                for (i = 0; i < 7 && static_cast<i16>(i) + page_off < count; i++) {
                    page_items[i] = items[i + page_off];
                }
                clear();
                if (title != nullptr) {
                    ui_.hud().text_x = 0x16;
                    ui_.hud().text_y = 0x0B;
                    ui_.renderer().font().draw_line(title, ui_.assets().font, 0xDE, 7);
                }
                draw_items(page_items, page_count);
                ui_.hud_input().active_party = 8;
                draw_sparkle();
            }
            break;

        case Key::MouseLeft:
            hit = hit_test(page_items, page_count, 0);
            if (hit == 0xFF) {
                break;
            }
            ui_.hud_input().active_party = hit;
            /* fall through */
        case Key::Enter:
            if (ui_.hud_input().active_party > 0) {
                flash_item(page_items, static_cast<i16>(static_cast<i16>(ui_.hud_input().active_party) - 1), 0);
            }
            if (count > 8 && ui_.hud_input().active_party == 8) {
                if (page_off + 7 < count) {
                    page_off = static_cast<i16>(page_off + 7);
                } else {
                    page_off = 0;
                }
                std::memset(page_items, 0, 7U * sizeof(page_items[0]));
                for (i = 0; i < 7 && static_cast<i16>(i) + page_off < count; i++) {
                    page_items[i] = items[i + page_off];
                }
                clear();
                if (title != nullptr) {
                    ui_.hud().text_x = 0x16;
                    ui_.hud().text_y = 0x0B;
                    ui_.renderer().font().draw_line(title, ui_.assets().font, 0xDE, 7);
                }
                draw_items(page_items, page_count);
                draw_sparkle();
            } else {
                ui_.hud().in_menu = 0;
                if (ui_.hud_input().active_party == 0) {
                    return 0;
                }
                return static_cast<u8>(ui_.hud_input().active_party + page_off);
            }
            break;

        case Key::Esc:
        case Key::MouseRight:
            ui_.hud().in_menu = 0;
            return 0;

        default:
            break;
        }
    }
}

/* Prompts the player for a text string in the modal dialog area. */
char *DialogSystem::prompt_text(const char *title, i16 row, char *initial_buf)
{
    ScopedAssetPtr<char> owned_initial{ ui_.assets(), initial_buf };
    char buf[80];
    u16 cursor_x;
    u8 len;
    u16 key;
    u8 ch;

    dialog_cancelled = 0;
    ui_.hud_input().input_cancelled = 0;
    if (title != nullptr) {
        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = 0x0B;
        ui_.renderer().font().draw_line(title, ui_.assets().font, 0xDE, 7);
    }

    if (initial_buf != nullptr) {
        std::strcpy(buf, initial_buf);
    } else {
        buf[0] = '\0';
    }
    len = static_cast<u8>(std::strlen(buf));

    ScopedAssetPtr<u8> bg{ ui_.assets(), ui_.renderer().blitter().capture_rle(
        ui_.screen_fb(),
        0x16,
        static_cast<i16>(row * 15 + 0x1D),
        0xDE,
        static_cast<i16>(row * 15 + 0x29)
    ) };

    ui_.hud().text_x = 0x2A;
    ui_.hud().text_y = static_cast<u16>(row * 15 + 0x1D);
    cursor_x = 0;
    draw_input_line(bg.get(), buf, &cursor_x, row);
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[7], static_cast<u16>(0x2096U + static_cast<u16>(row) * 4800U), ui_.screen_fb());
    ui_.plat().video.present();
    ui_.cutscenes().flush_input();
    ui_.hud().in_menu = 1;

    for (;;) {
        key = poll_input();
        ch = static_cast<u8>(key & 0xFFU);
        if (ch >= 0x20 && ch <= 0x7E && len < 79 && ch != '@') {
            buf[len] = static_cast<char>(ch);
            buf[len + 1] = '\0';
            if (static_cast<u16>(FontRenderer::measure_str(buf, static_cast<u8 *>(ui_.assets().font)) +
                                 FontRenderer::measure_str("_", static_cast<u8 *>(ui_.assets().font)) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            draw_input_line(bg.get(), buf, &cursor_x, row);
        } else {
            switch (to_key(key)) {
            case Key::Backspace:
            case Key::Left:
            case Key::NumLeft:
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    draw_input_line(bg.get(), buf, &cursor_x, row);
                }
                break;

            case Key::MouseLeft:
                if (!ui_.cursor().drag &&
                    ui_.cursor().view_x >= 9 && ui_.cursor().view_x <= 0x18 &&
                    ui_.cursor().view_y >= 0xB5) {
                    ui_.hud_input().input_cancelled = 1;
                    ui_.hud().in_menu = 0;
                    return nullptr;
                }
                if (!(!ui_.cursor().drag &&
                      ui_.cursor().view_x >= 0x16 && ui_.cursor().view_x <= 0x25 &&
                      ui_.cursor().view_y >= static_cast<u16>(row * 15 + 0x1A) &&
                      ui_.cursor().view_y <= static_cast<u16>(row * 15 + 0x28))) {
                    break;
                }
                /* fall through */
            case Key::Enter:
                ui_.hud().in_menu = 0;
                if (len == 0) {
                    return nullptr;
                }
                (void)owned_initial.realloc(static_cast<u32>(len) + 1UL);
                return std::strcpy(owned_initial.release(), buf);

            case Key::Esc:
                dialog_cancelled = 1;
                /* fall through */
            case Key::MouseRight:
                ui_.hud_input().input_cancelled = 1;
                ui_.hud().in_menu = 0;
                return nullptr;

            default:
                break;
            }
        }
    }
}

/* Wrapper around run_menu starting at item 1. */
u8 DialogSystem::run_menu_1(const char *title, const char *const *items, i16 count)
{
    return run_menu(title, items, count, 1);
}

/* Writes a text line followed by CRLF to a file descriptor. */
void DialogSystem::write_line(int fd, const char *str)
{
    if (str != nullptr) {
        (void)ui_.plat().fs.write(fd, str, static_cast<u32>(std::strlen(str)));
    }
    (void)ui_.plat().fs.write(fd, "\r\n", 2U);
}

/* Reads one line (up to 79 chars) from `fd` into an allocated buffer. */
char *DialogSystem::read_line(int fd)
{
    char buf[80];
    i16 len = 0;

    while (len < 79) {
        if (ui_.plat().fs.read(fd, &buf[len], 1U) != 1 || buf[len] == '\n') {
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
        return nullptr;
    }
    return std::strcpy(static_cast<char *>(ui_.assets().alloc(static_cast<u32>(len) + 1UL)), buf);
}

/* Loads save-slot names from `<g_sav_dir>saves.txt`. */
i16 DialogSystem::load_save_list(char **list)
{
    int fd;
    i16 count = 0;
    char *line;

    fd = ui_.plat().fs.open_read(ui_.assets().fmt_temp("%ssaves.txt", ui_.engine().config().sav_dir.data()));
    if (fd >= 0) {
        line = read_line(fd);
        if (line != nullptr) {
            count = static_cast<i16>(std::atol(line));
            ui_.assets().free(line);
        }
        if (count < 0) {
            count = 0;
        } else if (count > 100) {
            count = 100;
        }
        for (i16 i = 0; i < count; i++) {
            list[i] = read_line(fd);
        }
        ui_.plat().fs.close(fd);
    }
    return count;
}

/* Writes save-slot names back to `<g_sav_dir>saves.txt`. */
void DialogSystem::write_save_list(const char *const *list, u16 count)
{
    int fd;
    char num_buf[20];

    fd = ui_.plat().fs.open_write(ui_.assets().fmt_temp("%ssaves.txt", ui_.engine().config().sav_dir.data()));
    if (fd >= 0) {
        std::snprintf(num_buf, sizeof(num_buf), "%u", static_cast<unsigned>(count));
        write_line(fd, num_buf);
        for (u16 i = 0; i < count; i++) {
            write_line(fd, list[i]);
        }
        ui_.plat().fs.close(fd);
    }
}

/* Frees all non-empty save-slot strings and zeroes the list entries. */
void DialogSystem::free_save_list(char **list, u16 count)
{
    for (u16 i = 0; i < count; i++) {
        if (list[i] != nullptr && std::strcmp(list[i], s_empty_slot) != 0) {
            ui_.assets().free(list[i]);
        }
        list[i] = nullptr;
    }
}

/* Interactive menu for adjusting `msg_delay` (0..40). */
void DialogSystem::change_msg_delay()
{
    const char *items[4];
    u8 choice;
    u8 done = 0;

    ui_.hud_input().active_party = 1;
    do {
        ui_.msg_wait().reset_timer();
        clear();
        ui_.msg_wait().show_vga(
            ui_.assets().fmt_temp("Message delay is now %d.", static_cast<int>(ui_.engine().config().msg_delay)));

        items[0] = (ui_.engine().config().msg_delay != 0) ? "Decrease message delay" : nullptr;
        items[1] = (ui_.engine().config().msg_delay < 40) ? "Increase message delay" : nullptr;
        items[2] = "Test";
        items[3] = "Done";

        choice = run_menu("Change message delay:", items, 4, ui_.hud_input().active_party);
        switch (choice) {
        case 1:
            if (ui_.engine().config().msg_delay != 0) {
                ui_.engine().config_mut().msg_delay--;
            }
            break;
        case 2:
            if (ui_.engine().config().msg_delay < 40) {
                ui_.engine().config_mut().msg_delay++;
            }
            break;
        case 3:
            ui_.msg_wait().reset_timer();
            ui_.msg_wait().show_vga(
                ui_.assets().fmt_temp("This message appears at the message delay of %d.",
                                      static_cast<int>(ui_.engine().config().msg_delay)));
            ui_.msg_wait().show_vga("");
            break;
        case 0:
        case 4:
            done = 1;
            break;
        }
    } while (!done);
}

/* Clears the bottom message box on screen. */
void DialogSystem::clear_msg_bar()
{
    ui_.renderer().blitter().blit_rle(ui_.assets().msg_box_sprite, 0xC31DU, ui_.screen_fb());
    ui_.plat().video.present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Clears the bottom message bar and prints "Cancel". */
void DialogSystem::draw_cancel_bar()
{
    clear_msg_bar();
    ui_.hud().text_x = 0x1D;
    ui_.hud().text_y = 0xB7;
    ui_.renderer().font().draw_line("Cancel", ui_.assets().font, 0xCF, 0x0F);
    ui_.plat().video.present_rect(0x1D, 0x9C, 0xCF, 199);
}

/* Main system menu (New/Save/Load/Delete/Quit/Delay/Achievements). */
void DialogSystem::run_system_menu()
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
    ScopedSaveList saves{ *this };
    u16 i;
    u8 choice;
    u8 slot;
    u8 done = 0;
    u8 confirmed;

    ui_.msg_wait().show_vga("Stronghold V 1.00");
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_frame_sprite, 0x09AFU, ui_.screen_fb());
    ui_.unit_card().draw_bg();
    clear();

    do {
        main_items[1] = ui_.engine().world().game_in_progress ? "Save Game" : nullptr;
        main_items[7] = (!ui_.engine().config().hud_dirty && ui_.engine().world().game_in_progress) ? "Begin Play" : nullptr;

        choice = run_menu_1("Select an option:", main_items, 8);
        ui_.msg_wait().show_vga("");

        switch (choice) {
        case 1: /* New Game */
            clear();
            confirmed = 0;
            if (ui_.engine().world().game_in_progress && ui_.engine().world().game_unsaved) {
                if (run_menu_1("Game not saved: Are you sure?", yes_no, 2) == 1) {
                    confirmed = 1;
                }
            } else {
                confirmed = 1;
            }
            clear();
            if (confirmed) {
                ui_.boot().check_manual();
                new_world();
            }
            break;

        case 2: /* Save Game */
            clear();
            saves.clear();
            saves.count = static_cast<u16>(load_save_list(saves.entries.data()));
            for (i = 0; i < saves.count; i++) {
                if (saves.entries[i] == nullptr) {
                    saves.entries[i] = const_cast<char *>(s_empty_slot);
                }
            }
            if (saves.count < 100) {
                saves.entries[saves.count] = const_cast<char *>(s_empty_slot);
                saves.count++;
            }

            draw_cancel_bar();
            slot = run_menu_1("Save Game:", saves.entries.data(), static_cast<i16>(saves.count));
            clear_msg_bar();

            if (slot != 0) {
                if (std::strcmp(saves.entries[slot - 1], s_empty_slot) == 0) {
                    clear();
                    draw_cancel_bar();
                    saves.entries[slot - 1] = prompt_text(
                        "Name this save:  (Esc to cancel)", 0, nullptr
                    );
                    clear_msg_bar();
                } else {
                    clear();
                    draw_cancel_bar();
                    char *prev = saves.entries[slot - 1];
                    saves.entries[slot - 1] = nullptr;
                    saves.entries[slot - 1] = prompt_text(
                        "Name for this save:  (Esc to cancel)", 0, prev
                    );
                    clear_msg_bar();
                }

                if (saves.entries[slot - 1] != nullptr &&
                    std::strcmp(saves.entries[slot - 1], s_empty_slot) == 0) {
                    ui_.assets().free(saves.entries[slot - 1]);
                    saves.entries[slot - 1] = nullptr;
                }

                if (saves.entries[slot - 1] != nullptr) {
                    if (ui_.engine().saves().write_slot(slot)) {
                        ui_.engine().world_mut().game_unsaved = 0;
                    } else {
                        ui_.assets().free(saves.entries[slot - 1]);
                        saves.entries[slot - 1] = nullptr;
                    }
                    for (i = 0; i < saves.count; i++) {
                        if (saves.entries[i] != nullptr && std::strcmp(saves.entries[i], s_empty_slot) == 0) {
                            saves.entries[i] = nullptr;
                        }
                    }
                    while (saves.count != 0 && saves.entries[saves.count - 1] == nullptr) {
                        saves.count--;
                    }
                    write_save_list(saves.entries.data(), saves.count);
                }
            }
            clear();
            break;

        case 3: /* Load Game */
            clear();
            saves.clear();
            saves.count = static_cast<u16>(load_save_list(saves.entries.data()));
            draw_cancel_bar();
            slot = run_menu_1("Load Game:", saves.entries.data(), static_cast<i16>(saves.count));
            clear_msg_bar();
            if (slot != 0) {
                confirmed = 0;
                if (ui_.engine().world().game_in_progress && ui_.engine().world().game_unsaved) {
                    clear();
                    if (run_menu_1("Game not saved: Are you sure?", yes_no, 2) == 1) {
                        confirmed = 1;
                    }
                } else {
                    confirmed = 1;
                }
                clear();
                if (confirmed) {
                    ui_.engine().saves().load_slot(slot);
                    ui_.engine().world_mut().game_unsaved = 0;
                }
            }
            clear();
            break;

        case 4: /* Delete Game */
            clear();
            saves.clear();
            saves.count = static_cast<u16>(load_save_list(saves.entries.data()));
            draw_cancel_bar();
            slot = run_menu_1("Delete Game:", saves.entries.data(), static_cast<i16>(saves.count));
            clear_msg_bar();
            if (slot != 0) {
                clear();
                if (run_menu_1(
                        ui_.assets().fmt_temp("Delete %s: Are you sure?", saves.entries[slot - 1]),
                        yes_no, 2) == 1) {
                    ui_.engine().saves().delete_slot(slot);
                    ui_.assets().free(saves.entries[slot - 1]);
                    saves.entries[slot - 1] = nullptr;
                    while (saves.count != 0 && saves.entries[saves.count - 1] == nullptr) {
                        saves.count--;
                    }
                }
            }
            write_save_list(saves.entries.data(), saves.count);
            clear();
            break;

        case 5: /* Quit Game */
            clear();
            if (ui_.engine().world().game_in_progress) {
                ui_.engine().saves().write_slot(0);
            }
            ui_.fatal_error(0);
            break;

        case 6: /* Message Delay */
            change_msg_delay();
            clear();
            break;

        case 7: /* Great Achievements */
            ui_.highscores().show();
            break;

        case 0:
        case 8: /* Begin Play / Cancel */
            if (!ui_.engine().config().hud_dirty && ui_.engine().world().game_in_progress) {
                done = 1;
            }
            break;
        }
    } while (!ui_.engine().world().game_in_progress || !done);

    saves.clear();
    ui_.menu().redraw_world();
}

/* World seed & hostility level picker for New Game. */
void DialogSystem::new_world()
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

    choice = run_menu_1("Which new world:", world_items, 7);
    clear();
    if (choice == 8 || choice == 0) {
        return;
    }
    if (choice == 7) {
        ui_.engine().world_mut().world_seed = ui_.plat().input.ticks();
    } else if (choice == 1) {
        ui_.boot().load_demo_world();
        return;
    } else {
        ui_.engine().world_mut().world_seed = world_seeds[choice - 2];
    }

    ui_.engine().rng().seed(ui_.engine().world().world_seed);
    world_idx = static_cast<u8>(choice - 1);

    choice = run_menu_1("Hostility level:", hostility_items, 5);
    clear();
    if (choice == 5 || choice == 0) {
        return;
    }

    if (choice == 4) {
        low_cnt = prompt_num("Low intelligence enemies:", 6);
        clear();
        if (low_cnt < 0) {
            if (ui_.hud_input().input_cancelled) {
                return;
            }
            low_cnt = 0;
        }
        med_cnt = prompt_num("Medium intelligence enemies:", 6);
        clear();
        if (med_cnt < 0) {
            if (ui_.hud_input().input_cancelled) {
                return;
            }
            med_cnt = 0;
        }
        high_cnt = prompt_num("High intelligence enemies:", 6);
        clear();
        if (high_cnt < 0) {
            if (ui_.hud_input().input_cancelled) {
                return;
            }
            high_cnt = 0;
        }
        wave2_cnt = prompt_num("Size of second wave:", 6);
        clear();
        if (wave2_cnt < 0) {
            if (ui_.hud_input().input_cancelled) {
                return;
            }
            wave2_cnt = 0;
        }
        if (low_cnt + med_cnt + high_cnt + wave2_cnt > 60) {
            ui_.msg_wait().show_vga("Too many enemies. 60 enemies maximum.");
            return;
        }
        ui_.engine().world_mut().spawn_params[7]  = static_cast<u8>(low_cnt);
        ui_.engine().world_mut().spawn_params[15] = static_cast<u8>(med_cnt);
        ui_.engine().world_mut().spawn_params[23] = static_cast<u8>(high_cnt);
        ui_.engine().world_mut().spawn_params[31] = static_cast<u8>(wave2_cnt);
    }

    ui_.engine().world_mut().difficulty = choice;
    ui_.engine().world_mut().world_id = world_idx;
    ui_.msg_wait().show_vga("Resetting game...");
    ui_.engine().world_gen().new_game();
    ui_.msg_wait().show_vga("New world complete.");
}

/* Parses decimal digits from `str`, skipping non-digit characters. */
i16 DialogSystem::parse_digits(const char *str)
{
    i16 val = 0;

    while (*str != '\0') {
        if (std::isdigit(static_cast<unsigned char>(*str))) {
            val = static_cast<i16>(val * 10 + (*str - '0'));
        }
        str++;
    }
    return val;
}

/* Prompts for a 2-digit non-negative integer; returns -1 on cancel. */
i16 DialogSystem::prompt_num(const char *title, i16 row)
{
    char buf[80];
    u16 cursor_x;
    u8 len;
    u16 key;
    u8 ch;

    ui_.hud_input().input_cancelled = 0;
    if (title != nullptr) {
        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = 0x0B;
        ui_.renderer().font().draw_line(title, ui_.assets().font, 0xDE, 7);
    }

    len = 0;
    buf[0] = '\0';
    ScopedAssetPtr<u8> bg{ ui_.assets(), ui_.renderer().blitter().capture_rle(
        ui_.screen_fb(),
        0x16,
        static_cast<i16>(row * 15 + 0x1D),
        0xDE,
        static_cast<i16>(row * 15 + 0x27)
    ) };

    ui_.hud().text_x = 0x2A;
    ui_.hud().text_y = static_cast<u16>(row * 15 + 0x1D);
    cursor_x = 0;
    draw_input_line(bg.get(), buf, &cursor_x, row);
    ui_.cutscenes().flush_input();

    for (;;) {
        key = poll_input();
        ch = static_cast<u8>(key & 0xFFU);
        if (std::isdigit(static_cast<unsigned char>(ch)) && len < 2) {
            buf[len] = static_cast<char>(ch);
            buf[len + 1] = '\0';
            if (static_cast<u16>(FontRenderer::measure_str(buf, static_cast<u8 *>(ui_.assets().font)) +
                                 FontRenderer::measure_str("_", static_cast<u8 *>(ui_.assets().font)) + 0x2A) < 0xE0) {
                len++;
            }
            buf[len] = '\0';
            draw_input_line(bg.get(), buf, &cursor_x, row);
        } else {
            switch (to_key(key)) {
            case Key::Backspace:
            case Key::Left:
            case Key::NumLeft:
                if (len > 0) {
                    len--;
                    buf[len] = '\0';
                    draw_input_line(bg.get(), buf, &cursor_x, row);
                }
                break;

            case Key::MouseLeft:
                if (ui_.cursor().drag) {
                    break;
                }
                /* fall through */
            case Key::Enter:
                if (len == 0) {
                    return -1;
                }
                return parse_digits(buf);

            case Key::Esc:
            case Key::MouseRight:
                ui_.hud_input().input_cancelled = 1;
                return -1;

            default:
                break;
            }
        }
    }
}

} // namespace stronghold
