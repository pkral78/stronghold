/*
 * config.c: Portable startup configuration (strong.sav/game.cfg).
 *
 * Preserves full format compatibility with Stronghold v1.0 GAME.CFG
 * (4 lines: dig_ch, midi_ch, irq_ch, mouse_ch) and routes enabled audio
 * settings to the unified plat_audio backend.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_fs.hpp"
#include "plat_input.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

int cfg_file_create(const char *path)
{
    return plat_fs_open_write(path);
}

int cfg_file_open(const char *path)
{
    return plat_fs_open_read(path);
}

u8 cfg_file_exists(const char *path)
{
    int fd = plat_fs_open_read(path);

    if (fd < 0) {
        return 0;
    }
    plat_fs_close(fd);
    return 1;
}

/* Write format-compatible strong.sav/game.cfg (4 CRLF-terminated lines) */
u8 cfg_write(char dig_ch, char midi_ch, char irq_ch)
{
    char buf[16];
    int  fd;
    u32  len;

    (void)plat_fs_mkdir("strong.sav");
    fd = plat_fs_open_write("strong.sav\\game.cfg");
    if (fd < 0) {
        return 0;
    }

    buf[0]  = dig_ch;
    buf[1]  = '\r';
    buf[2]  = '\n';
    buf[3]  = midi_ch;
    buf[4]  = '\r';
    buf[5]  = '\n';
    buf[6]  = irq_ch;
    buf[7]  = '\r';
    buf[8]  = '\n';
    buf[9]  = '1';
    buf[10] = '\r';
    buf[11] = '\n';
    len = 12U;

    if (plat_fs_write(fd, buf, len) != (i32)len) {
        plat_fs_close(fd);
        return 0;
    }
    plat_fs_close(fd);
    return 1;
}

/* Read first char of a config line, then discard through '\n' */
char cfg_read_char(int fd)
{
    char ch = 0;
    char skip = 0;

    if (plat_fs_read(fd, &ch, 1U) != 1) {
        return 0;
    }
    do {
        if (plat_fs_read(fd, &skip, 1U) != 1) {
            return 0;
        }
    } while (skip != '\n');
    return ch;
}

u8 cfg_valid_path_char(char *buf, char ch)
{
    (void)buf;
    if (isalnum((unsigned char)ch) ||
        ch == ':' || ch == '.' || ch == '\\' || ch == '/' ||
        ch == '!' || ch == '@' || ch == '#'  || ch == '$' ||
        ch == '%' || ch == '^' || ch == '&'  || ch == '(' ||
        ch == ')' || ch == '-' || ch == '_'  || ch == '{' ||
        ch == '}' || ch == '~' || ch == '`') {
        return 1;
    }
    return 0;
}

void cfg_read_path_line(char *buf)
{
    i16 pos = 0;
    u16 key;
    char ch;

    buf[0] = '\0';
    for (;;) {
        plat_idle();
        key = plat_getkey();
        if (key == KEY_ESC) {
            printf("\n");
            exit(0);
        }
        if (key == KEY_ENTER) {
            return;
        }
        if (key == KEY_BACKSPACE && pos > 0) {
            printf("\x08 \x08");
            buf[--pos] = '\0';
            continue;
        }
        ch = (char)(key & 0xFFU);
        if (pos < 65 && cfg_valid_path_char(buf, ch)) {
            printf("%c", (int)(u8)ch);
            buf[pos++] = ch;
            buf[pos]   = '\0';
        }
    }
}

/* Validate existing strong.sav/game.cfg; return 1 if valid, 0 otherwise */
u8 cfg_find_or_prompt(void)
{
    char ch;
    int  fd;

    fd = plat_fs_open_read("strong.sav\\game.cfg");
    if (fd >= 0) {
        ch = cfg_read_char(fd);
        if (ch == '\0' || ((ch < '1' || ch > '9') && (ch < 'A' || ch > 'B') && (ch < 'a' || ch > 'b'))) {
            plat_fs_close(fd);
            return 0;
        }
        ch = cfg_read_char(fd);
        if (ch == '\0' || ((ch < '1' || ch > '9') && (ch < 'A' || ch > 'B') && (ch < 'a' || ch > 'b'))) {
            plat_fs_close(fd);
            return 0;
        }
        ch = cfg_read_char(fd);
        if (ch == '\0' || ((ch < '0' || ch > '9') && (ch < 'A' || ch > 'F'))) {
            plat_fs_close(fd);
            return 0;
        }
        plat_fs_close(fd);
        return 1;
    }
    return 0;
}

/* Startup configuration: accept existing GAME.CFG or simple Sound/Music toggle */
void cfg_detect_env(void)
{
    u16 key;
    char dig_ch  = '5';
    char midi_ch = '5';
    char irq_ch  = '7';

    cfg_check_memory();
    (void)plat_fs_getcwd(g_orig_cwd, (u32)sizeof(g_orig_cwd));

    if (cfg_find_or_prompt()) {
        while (plat_kbhit()) {
            (void)plat_getkey();
        }
        printf("ENTER: use previous configuration, SPACE: reconfigure, ESC: quit\n");
        fflush(stdout);
        for (;;) {
            plat_idle();
            key = (u16)(plat_getkey() & 0xFFU);
            if (key == (KEY_ESC & 0xFFU)) {
                printf("\n");
                exit(0);
            }
            if (key == ' ') {
                break;
            }
            if (key == '\r' || key == '\n') {
                return;
            }
        }
    }

    printf("Audio (1. Sound & Music On  2. Sound Off / Music On  3. Sound On / Music Off  4. All Off):\n");
    fflush(stdout);
    for (;;) {
        while (plat_kbhit()) {
            (void)plat_getkey();
        }
        plat_idle();
        key = (u16)(plat_getkey() & 0xFFU);
        if (key == (KEY_ESC & 0xFFU)) {
            printf("\n");
            exit(0);
        }
        if (key == '1' || key == '\r' || key == '\n') {
            dig_ch  = '5';
            midi_ch = '5';
            irq_ch  = '7';
            break;
        }
        if (key == '2') {
            dig_ch  = '3';
            midi_ch = '5';
            irq_ch  = '7';
            break;
        }
        if (key == '3') {
            dig_ch  = '5';
            midi_ch = '3';
            irq_ch  = '7';
            break;
        }
        if (key == '4') {
            dig_ch  = '3';
            midi_ch = '3';
            irq_ch  = '0';
            break;
        }
    }

    if (!cfg_write(dig_ch, midi_ch, irq_ch)) {
        fprintf(stderr, "%s\n", g_err_msgs[3]);
        exit(0x83);
    }
}

/* No-op in flat 32/64-bit mode (16-bit 585 KB conventional RAM check removed) */
void cfg_check_memory(void)
{
}

} // namespace stronghold
