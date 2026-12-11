/*
 * highscores.c: Great Achievements / High Score board (`high.txt`).
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "plat_fs.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Loads up to 6 achievement records from `<g_sav_dir>high.txt`. */
void highscores_load(char **list)
{
    char path[80];
    int fd;
    i16 i;

    fd = plat_fs_open_read(res_sprintf(path, "%shigh.txt", g_sav_dir));
    if (fd < 0) {
        for (i = 0; i < 6; i++) {
            list[i] = NULL;
        }
    } else {
        for (i = 0; i < 6; i++) {
            list[i] = dialog_read_line(fd);
        }
        plat_fs_close(fd);
    }
}

/* Writes non-NULL achievement records to `<g_sav_dir>high.txt`. */
void highscores_save(char **list)
{
    char path[80];
    int fd;
    i16 i;

    fd = plat_fs_open_write(res_sprintf(path, "%shigh.txt", g_sav_dir));
    if (fd >= 0) {
        for (i = 0; i < 6; i++) {
            if (list[i] != NULL) {
                dialog_write_line(fd, list[i]);
            }
        }
        plat_fs_close(fd);
    }
}

/* Frees each loaded achievement line and the pointer array itself. */
void highscores_free(char **list)
{
    i16 i;

    for (i = 0; i < 6; i++) {
        if (list[i] != NULL) {
            res_free(list[i]);
        }
    }
    res_free(list);
}

/* Displays the "Great Achievements" leaderboard dialog. */
void highscores_show(void)
{
    const char *done_menu[10];
    char name_buf[80];
    char **list;
    char *p;
    i16 i;
    i16 k;

    list = (char **)res_alloc((u32)(6U * sizeof(char *)));
    highscores_load(list);

    dialog_clear();
    g_vga_fb = g_screen_fb;
    g_text_x = 0x16;
    g_text_y = 0x0B;
    font_draw_line("Great Achievements", engine_ctx().assets.font, 0xDE, 7);

    g_text_x = 0x16;
    g_text_y = 0x1A;
    font_draw_line("Name", engine_ctx().assets.font, 0xDE, 7);

    g_text_x = 0xAE;
    font_draw_line("Enemies", engine_ctx().assets.font, 0xDE, 7);

    for (i = 0; i < 6; i++) {
        g_text_x = 0x16;
        g_text_y = (u16)(i * 15 + 0x2A);
        if (list[i] != NULL) {
            k = 0;
            p = list[i] + 1;
            while (k < 79 && *p != '@' && *p != '\0') {
                name_buf[k++] = *p++;
            }
            name_buf[k] = '\0';
            font_draw_line(name_buf, engine_ctx().assets.font, 0xDE, 8);

            g_text_x = 0xC2;
            if (*p == '@') {
                p++;
            }
            font_draw_line(p, engine_ctx().assets.font, 0xDE, 8);
        }
    }
    plat_video_present();

    memset(done_menu, 0, sizeof(done_menu));
    done_menu[7] = "Done";
    dialog_run_menu_1(NULL, done_menu, 8);
    highscores_free(list);
    dialog_clear();
}

/* Returns 1 if entry `a` ranks strictly below `b`, else 0. */
u8 highscores_compare(u8 *a, u8 *b)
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
    if (enemies > engine_ctx().world.enemies_defeated) {
        return 1;
    }
    return 0;
}

/* Inserts the current player's achievement into `high.txt` if not
 * already recorded (`engine_ctx().world.victory_recorded == 0`). */
void highscores_record(void)
{
    char entry_buf[200];
    char **list;
    u8 reg_idx;
    i16 pos;

    if (engine_ctx().world.victory_recorded != 0) {
        return;
    }
    reg_idx = kingdom_find_player_region();
    if (reg_idx == 0xFFU) {
        return;
    }

    list = (char **)res_alloc((u32)(6U * sizeof(char *)));
    highscores_load(list);

    if (list[5] != NULL) {
        res_free(list[5]);
    }

    snprintf(
        entry_buf,
        sizeof(entry_buf),
        "%c%s%s@%d",
        (int)(engine_ctx().world.regions[reg_idx]->castle_rank + 0x2F),
        lord_get_title(engine_ctx().world.regions[reg_idx].get()),
        engine_ctx().world.regions[reg_idx]->name,
        (int)engine_ctx().world.enemies_defeated
    );

    pos = 5;
    while (pos > 0 && !highscores_compare((u8 *)entry_buf, (u8 *)list[pos - 1])) {
        list[pos] = list[pos - 1];
        pos--;
    }

    list[pos] = (char *)res_alloc((u32)strlen(entry_buf) + 1UL);
    strcpy(list[pos], entry_buf);

    highscores_save(list);
    highscores_free(list);
    engine_ctx().world.victory_recorded = 1;
}

} // namespace stronghold
