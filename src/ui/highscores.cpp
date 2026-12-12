/*
 * highscores.c: Great Achievements / High Score board (`high.txt`).
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "plat_fs.hpp"
#include "strong.hpp"
namespace stronghold {

/* Loads up to 6 achievement records from `<g_sav_dir>high.txt`. */
void highscores_load(GameApp &app, char **list)
{
    char path[128];
    int fd;
    i16 i;

    std::snprintf(path, sizeof(path), "%shigh.txt", app.engine.config_mut().sav_dir.data());
    fd = app.plat.fs.open_read(path);
    if (fd < 0) {
        for (i = 0; i < 6; i++) {
            list[i] = NULL;
        }
    } else {
        for (i = 0; i < 6; i++) {
            list[i] = dialog_read_line(app, fd);
        }
        app.plat.fs.close(fd);
    }
}

/* Writes non-NULL achievement records to `<g_sav_dir>high.txt`. */
void highscores_save(GameApp &app, char **list)
{
    char path[128];
    int fd;
    i16 i;

    std::snprintf(path, sizeof(path), "%shigh.txt", app.engine.config_mut().sav_dir.data());
    fd = app.plat.fs.open_write(path);
    if (fd >= 0) {
        for (i = 0; i < 6; i++) {
            if (list[i] != NULL) {
                dialog_write_line(app, fd, list[i]);
            }
        }
        app.plat.fs.close(fd);
    }
}

/* Frees each loaded achievement line and the pointer array itself. */
void highscores_free(GameApp &app, char **list)
{
    i16 i;

    for (i = 0; i < 6; i++) {
        if (list[i] != NULL) {
            app.assets.free(list[i]);
        }
    }
    app.assets.free(list);
}

/* Displays the "Great Achievements" leaderboard dialog. */
void highscores_show(GameApp &app)
{
    const char *done_menu[10];
    char name_buf[80];
    char **list;
    char *p;
    i16 i;
    i16 k;

    list = (char **)app.assets.alloc((u32)(6U * sizeof(char *)));
    highscores_load(app, list);

    dialog_clear(app);
    app.hud.vga_fb = app.screen_fb();
    app.hud.text_x = 0x16;
    app.hud.text_y = 0x0B;
    app.renderer.font().draw_line("Great Achievements", app.assets.font, 0xDE, 7);

    app.hud.text_x = 0x16;
    app.hud.text_y = 0x1A;
    app.renderer.font().draw_line("Name", app.assets.font, 0xDE, 7);

    app.hud.text_x = 0xAE;
    app.renderer.font().draw_line("Enemies", app.assets.font, 0xDE, 7);

    for (i = 0; i < 6; i++) {
        app.hud.text_x = 0x16;
        app.hud.text_y = (u16)(i * 15 + 0x2A);
        if (list[i] != NULL) {
            k = 0;
            p = list[i] + 1;
            while (k < 79 && *p != '@' && *p != '\0') {
                name_buf[k++] = *p++;
            }
            name_buf[k] = '\0';
            app.renderer.font().draw_line(name_buf, app.assets.font, 0xDE, 8);

            app.hud.text_x = 0xC2;
            if (*p == '@') {
                p++;
            }
            app.renderer.font().draw_line(p, app.assets.font, 0xDE, 8);
        }
    }
    app.plat.video.present();

    memset(done_menu, 0, sizeof(done_menu));
    done_menu[7] = "Done";
    dialog_run_menu_1(app, NULL, done_menu, 8);
    highscores_free(app, list);
    dialog_clear(app);
}

/* Returns 1 if entry `a` ranks strictly below `b`, else 0. */
u8 highscores_compare(GameApp &app, u8 *a, u8 *b)
{
    u16 enemies;

    if (b == NULL) {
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
    if (isdigit((unsigned char)*b)) {
        enemies = (u16)(*b - '0');
        b++;
        if (isdigit((unsigned char)*b)) {
            enemies = (u16)(enemies * 10U + (u16)(*b - '0'));
        }
    }
    if (enemies > app.engine.world_mut().enemies_defeated) {
        return 1;
    }
    return 0;
}

/* Inserts the current player's achievement into `high.txt` if not
 * already recorded (`engine_ctx().world.victory_recorded == 0`). */
void highscores_record(GameApp &app)
{
    char entry_buf[200];
    char **list;
    u8 reg_idx;
    i16 pos;

    if (app.engine.world_mut().victory_recorded != 0) {
        return;
    }
    reg_idx = app.engine.kingdom().find_player_region();
    if (reg_idx == 0xFFU) {
        return;
    }

    list = (char **)app.assets.alloc((u32)(6U * sizeof(char *)));
    highscores_load(app, list);

    if (list[5] != NULL) {
        app.assets.free(list[5]);
    }

    snprintf(
        entry_buf,
        sizeof(entry_buf),
        "%c%s%s@%d",
        (int)(app.engine.world_mut().regions[reg_idx]->castle_rank + 0x2F),
        lord_get_title(app.engine.world_mut().regions[reg_idx].get()),
        app.engine.world_mut().regions[reg_idx]->name,
        (int)app.engine.world_mut().enemies_defeated
    );

    pos = 5;
    while (pos > 0 && !highscores_compare(app, (u8 *)entry_buf, (u8 *)list[pos - 1])) {
        list[pos] = list[pos - 1];
        pos--;
    }

    list[pos] = (char *)app.assets.alloc((u32)strlen(entry_buf) + 1UL);
    strcpy(list[pos], entry_buf);

    highscores_save(app, list);
    highscores_free(app, list);
    app.engine.world_mut().victory_recorded = 1;
}

} // namespace stronghold
