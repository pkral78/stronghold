/*
 * OVR_38: Great Achievements / High Score board (`high.txt`).
 * Original overlay 38 (seg 0x656a, 1,423 bytes, 6 functions).
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <io.h>
#include "strong.h"
#include "globals.h"

/* ------------------------------------------------------------------ *
 * 0000: ovr38_load_highscores  (thunk 02)                            *
 * Loads up to 6 achievement records from `<g_sav_dir>high.txt`.      *
 * ------------------------------------------------------------------ */
void far ovr38_load_highscores(char far * far *list)
{
    char path[80];
    int fd;
    int i;

    fd = ovr17_dos_open(ovr17_vsprintf_ret(path, "%shigh.txt", g_sav_dir));
    if (fd < 0) {
        for (i = 0; i < 6; i++) {
            list[i] = NULL;
        }
    } else {
        for (i = 0; i < 6; i++) {
            list[i] = ovr16_read_line(fd);
        }
        _close(fd);
    }
}

/* ------------------------------------------------------------------ *
 * 008a: ovr38_save_highscores  (thunk 03)                            *
 * Writes non-NULL achievement records to `<g_sav_dir>high.txt`.      *
 * ------------------------------------------------------------------ */
void far ovr38_save_highscores(char far * far *list)
{
    char path[80];
    int fd;
    int i;

    fd = ovr17_dos_creat(ovr17_vsprintf_ret(path, "%shigh.txt", g_sav_dir));
    if (fd >= 0) {
        for (i = 0; i < 6; i++) {
            if (list[i] != NULL) {
                ovr16_write_line(fd, list[i]);
            }
        }
        _close(fd);
    }
}

/* ------------------------------------------------------------------ *
 * 00fd: ovr38_free_highscores  (thunk 04)                            *
 * Frees each loaded achievement line and the pointer array itself.   *
 * ------------------------------------------------------------------ */
void far ovr38_free_highscores(char far * far *list)
{
    int i;

    for (i = 0; i < 6; i++) {
        if (list[i] != NULL) {
            ovr17_free(list[i]);
        }
    }
    ovr17_free(list);
}

/* ------------------------------------------------------------------ *
 * 0148: ovr38_leave_victory  (thunk 01)                              *
 * Displays the "Great Achievements" leaderboard dialog.              *
 * ------------------------------------------------------------------ */
void far ovr38_leave_victory(void)
{
    char far *done_menu[10];
    char name_buf[80];
    char far * far *list;
    char far *p;
    int i;
    int k;

    list = (char far * far *)ovr17_alloc(24UL);
    ovr38_load_highscores(list);

    ovr16_clear_dialog();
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
        g_text_y = i * 15 + 0x2A;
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

    memset(done_menu, 0, sizeof(done_menu));
    done_menu[7] = "Done";
    ovr16_run_dialog_menu_1(NULL, done_menu, 8);
    ovr38_free_highscores(list);
    ovr16_clear_dialog();
}

/* ------------------------------------------------------------------ *
 * 0339: ovr38_compare_score  (thunk 05)                              *
 * Returns 1 if entry `a` ranks strictly below `b`, else 0.           *
 * ------------------------------------------------------------------ */
byte far ovr38_compare_score(byte far *a, byte far *b)
{
    word enemies;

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
    if (isdigit(*b)) {
        enemies = (word)(*b - '0');
        b++;
        if (isdigit(*b)) {
            enemies = enemies * 10 + (word)(*b - '0');
        }
    }
    if (enemies > g_state_6a86) {
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ *
 * 03fc: ovr38_enter_victory  (thunk 00)                              *
 * Inserts the current player's achievement into `high.txt` if not    *
 * already recorded (`g_state_6a88 == 0`).                            *
 * ------------------------------------------------------------------ */
void far ovr38_enter_victory(void)
{
    char entry_buf[200];
    char far * far *list;
    byte reg_idx;
    int pos;

    if (g_state_6a88 != 0) {
        return;
    }
    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFF) {
        return;
    }

    list = (char far * far *)ovr17_alloc(24UL);
    ovr38_load_highscores(list);

    if (list[5] != NULL) {
        ovr17_free(list[5]);
    }

    sprintf(
        entry_buf,
        "%c%s%s@%d",
        (int)(((byte far *)g_temp_allocs[reg_idx])[0x86] + 0x2F),
        ovr21_get_lord_title(g_temp_allocs[reg_idx]),
        (char far *)g_temp_allocs[reg_idx],
        (int)g_state_6a86
    );

    pos = 5;
    while (pos > 0 && !ovr38_compare_score((byte far *)entry_buf, (byte far *)list[pos - 1])) {
        list[pos] = list[pos - 1];
        pos--;
    }

    list[pos] = (char far *)ovr17_alloc((dword)strlen(entry_buf) + 1UL);
    strcpy(list[pos], entry_buf);

    ovr38_save_highscores(list);
    ovr38_free_highscores(list);
    g_state_6a88 = 1;
}
