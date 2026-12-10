/*
 * highscores.c: Great Achievements / High Score board (`high.txt`).
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "plat_fs.h"
#include "strong.h"
#include "globals.h"

/* Loads up to 6 achievement records from `<g_sav_dir>high.txt`. */
void ovr38_load_highscores(char **list)
{
    char path[80];
    int fd;
    i16 i;

    fd = plat_fs_open_read(ovr17_vsprintf_ret(path, "%shigh.txt", g_sav_dir));
    if (fd < 0) {
        for (i = 0; i < 6; i++) {
            list[i] = NULL;
        }
    } else {
        for (i = 0; i < 6; i++) {
            list[i] = ovr16_read_line(fd);
        }
        plat_fs_close(fd);
    }
}

/* Writes non-NULL achievement records to `<g_sav_dir>high.txt`. */
void ovr38_save_highscores(char **list)
{
    char path[80];
    int fd;
    i16 i;

    fd = plat_fs_open_write(ovr17_vsprintf_ret(path, "%shigh.txt", g_sav_dir));
    if (fd >= 0) {
        for (i = 0; i < 6; i++) {
            if (list[i] != NULL) {
                ovr16_write_line(fd, list[i]);
            }
        }
        plat_fs_close(fd);
    }
}

/* Frees each loaded achievement line and the pointer array itself. */
void ovr38_free_highscores(char **list)
{
    i16 i;

    for (i = 0; i < 6; i++) {
        if (list[i] != NULL) {
            ovr17_free(list[i]);
        }
    }
    ovr17_free(list);
}

/* Displays the "Great Achievements" leaderboard dialog. */
void ovr38_leave_victory(void)
{
    char *done_menu[10];
    char name_buf[80];
    char **list;
    char *p;
    i16 i;
    i16 k;

    list = (char **)ovr17_alloc((u32)(6U * sizeof(char *)));
    ovr38_load_highscores(list);

    ovr16_clear_dialog();
    g_vga_fb = g_screen_fb;
    g_text_x = 0x16;
    g_text_y = 0x0B;
    ovr02_draw_line("Great Achievements", g_font, 0xDE, 7);

    g_text_x = 0x16;
    g_text_y = 0x1A;
    ovr02_draw_line("Name", g_font, 0xDE, 7);

    g_text_x = 0xAE;
    ovr02_draw_line("Enemies", g_font, 0xDE, 7);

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
            ovr02_draw_line(name_buf, g_font, 0xDE, 8);

            g_text_x = 0xC2;
            if (*p == '@') {
                p++;
            }
            ovr02_draw_line(p, g_font, 0xDE, 8);
        }
    }
    plat_video_present();

    memset(done_menu, 0, sizeof(done_menu));
    done_menu[7] = "Done";
    ovr16_run_dialog_menu_1(NULL, done_menu, 8);
    ovr38_free_highscores(list);
    ovr16_clear_dialog();
}

/* Returns 1 if entry `a` ranks strictly below `b`, else 0. */
u8 ovr38_compare_score(u8 *a, u8 *b)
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
    if (enemies > g_state_6a86) {
        return 1;
    }
    return 0;
}

/* Inserts the current player's achievement into `high.txt` if not
 * already recorded (`g_state_6a88 == 0`). */
void ovr38_enter_victory(void)
{
    char entry_buf[200];
    char **list;
    u8 reg_idx;
    i16 pos;

    if (g_state_6a88 != 0) {
        return;
    }
    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFFU) {
        return;
    }

    list = (char **)ovr17_alloc((u32)(6U * sizeof(char *)));
    ovr38_load_highscores(list);

    if (list[5] != NULL) {
        ovr17_free(list[5]);
    }

    snprintf(
        entry_buf,
        sizeof(entry_buf),
        "%c%s%s@%d",
        (int)(g_temp_allocs[reg_idx]->castle_rank + 0x2F),
        ovr21_get_lord_title(g_temp_allocs[reg_idx]),
        g_temp_allocs[reg_idx]->name,
        (int)g_state_6a86
    );

    pos = 5;
    while (pos > 0 && !ovr38_compare_score((u8 *)entry_buf, (u8 *)list[pos - 1])) {
        list[pos] = list[pos - 1];
        pos--;
    }

    list[pos] = (char *)ovr17_alloc((u32)strlen(entry_buf) + 1UL);
    strcpy(list[pos], entry_buf);

    ovr38_save_highscores(list);
    ovr38_free_highscores(list);
    g_state_6a88 = 1;
}
