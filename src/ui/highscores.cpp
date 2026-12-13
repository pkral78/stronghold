/*
 * highscores.cpp: HighScoresView — Great Achievements / High Score board (`high.txt`).
 */
#include <cctype>
#include <cstdio>
#include <cstring>

#include "highscores_view.hpp"
#include "asset_store.hpp"
#include "game_engine.hpp"
#include "hud_state.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "scope_guard.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/* Loads up to 6 achievement records from `<sav_dir>high.txt`. */
void HighScoresView::load(char **list)
{
    char path[128];
    int fd;

    std::snprintf(path, sizeof(path), "%shigh.txt", ui_.engine().config().sav_dir.data());
    fd = ui_.plat().fs.open_read(path);
    if (fd < 0) {
        for (i16 i = 0; i < 6; i++) {
            list[i] = nullptr;
        }
    } else {
        for (i16 i = 0; i < 6; i++) {
            list[i] = ui_.dialogs().read_line(fd);
        }
        ui_.plat().fs.close(fd);
    }
}

/* Writes non-NULL achievement records to `<sav_dir>high.txt`. */
void HighScoresView::save(char **list)
{
    char path[128];
    int fd;

    std::snprintf(path, sizeof(path), "%shigh.txt", ui_.engine().config().sav_dir.data());
    fd = ui_.plat().fs.open_write(path);
    if (fd >= 0) {
        for (i16 i = 0; i < 6; i++) {
            if (list[i] != nullptr) {
                ui_.dialogs().write_line(fd, list[i]);
            }
        }
        ui_.plat().fs.close(fd);
    }
}

/* Frees each loaded achievement line and the pointer array itself. */
void HighScoresView::free_list(char **list)
{
    for (i16 i = 0; i < 6; i++) {
        if (list[i] != nullptr) {
            ui_.assets().free(list[i]);
        }
    }
    ui_.assets().free(list);
}

/* Displays the "Great Achievements" leaderboard dialog. */
void HighScoresView::show()
{
    const char *done_menu[10];
    char name_buf[80];
    char **list;
    char *p;
    i16 k;

    list = static_cast<char **>(ui_.assets().alloc(static_cast<u32>(6U * sizeof(char *))));
    load(list);
    auto guard = make_scope_exit([this, list]() noexcept {
        free_list(list);
    });

    ui_.dialogs().clear();
    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.hud().text_x = 0x16;
    ui_.hud().text_y = 0x0B;
    ui_.renderer().font().draw_line("Great Achievements", ui_.assets().font, 0xDE, 7);

    ui_.hud().text_x = 0x16;
    ui_.hud().text_y = 0x1A;
    ui_.renderer().font().draw_line("Name", ui_.assets().font, 0xDE, 7);

    ui_.hud().text_x = 0xAE;
    ui_.renderer().font().draw_line("Enemies", ui_.assets().font, 0xDE, 7);

    for (i16 i = 0; i < 6; i++) {
        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = static_cast<u16>(i * 15 + 0x2A);
        if (list[i] != nullptr) {
            k = 0;
            p = list[i] + 1;
            while (k < 79 && *p != '@' && *p != '\0') {
                name_buf[k++] = *p++;
            }
            name_buf[k] = '\0';
            ui_.renderer().font().draw_line(name_buf, ui_.assets().font, 0xDE, 8);

            ui_.hud().text_x = 0xC2;
            if (*p == '@') {
                p++;
            }
            ui_.renderer().font().draw_line(p, ui_.assets().font, 0xDE, 8);
        }
    }
    ui_.plat().video.present();

    std::memset(done_menu, 0, sizeof(done_menu));
    done_menu[7] = "Done";
    ui_.dialogs().run_menu_1(nullptr, done_menu, 8);
    guard.release();
    free_list(list);
    ui_.dialogs().clear();
}

/* Returns 1 if entry `a` ranks strictly below `b`, else 0. */
u8 HighScoresView::compare(u8 *a, u8 *b)
{
    u16 enemies;

    if (b == nullptr) {
        return 0;
    }
    if (*a < *b) {
        return 1;
    }
    if (*a > *b) {
        return 0;
    }

    while (*b != '\0' && *b != '@') {
        b++;
    }
    if (*b == '@') {
        b++;
    }
    enemies = 0;
    if (std::isdigit(static_cast<unsigned char>(*b))) {
        enemies = static_cast<u16>(*b - '0');
        b++;
        if (std::isdigit(static_cast<unsigned char>(*b))) {
            enemies = static_cast<u16>(enemies * 10U + static_cast<u16>(*b - '0'));
        }
    }
    if (enemies > ui_.engine().world().enemies_defeated) {
        return 1;
    }
    return 0;
}

/* Inserts the current player's achievement into `high.txt` if not
 * already recorded (`world.victory_recorded == 0`). */
void HighScoresView::record()
{
    char entry_buf[200];
    char **list;
    u8 reg_idx;
    i16 pos;

    if (ui_.engine().world().victory_recorded != 0) {
        return;
    }
    reg_idx = ui_.engine().kingdom().find_player_region();
    if (reg_idx == 0xFFU) {
        return;
    }

    list = static_cast<char **>(ui_.assets().alloc(static_cast<u32>(6U * sizeof(char *))));
    load(list);
    auto guard = make_scope_exit([this, list]() noexcept {
        free_list(list);
    });

    if (list[5] != nullptr) {
        ui_.assets().free(list[5]);
        list[5] = nullptr;
    }

    Region *reg = ui_.engine().world_mut().regions[reg_idx].get();
    std::snprintf(
        entry_buf,
        sizeof(entry_buf),
        "%c%s%s@%d",
        static_cast<int>(reg->castle_rank + 0x2F),
        KingdomScreen::get_title(reg),
        reg->name,
        static_cast<int>(ui_.engine().world().enemies_defeated)
    );

    pos = 5;
    while (pos > 0 && !compare(reinterpret_cast<u8 *>(entry_buf), reinterpret_cast<u8 *>(list[pos - 1]))) {
        list[pos] = list[pos - 1];
        pos--;
    }

    list[pos] = nullptr;
    list[pos] = static_cast<char *>(ui_.assets().alloc(static_cast<u32>(std::strlen(entry_buf)) + 1UL));
    std::strcpy(list[pos], entry_buf);

    save(list);
    guard.release();
    free_list(list);
    ui_.engine().world_mut().victory_recorded = 1;
}

} // namespace stronghold
