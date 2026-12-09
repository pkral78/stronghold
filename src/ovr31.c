/*
 * OVR_31: DOS environment check (585 KB RAM), strong.sav\game.cfg wizard & I/O
 * Original STRONG.EXE overlay 31 (seg[60], 2,812 bytes, 10 functions).
 */
#include <conio.h>
#include <ctype.h>
#include <dir.h>
#include <dos.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Create DOS file with critical-error retry on sharing violation */
int far ovr31_dos_creat(char far *path)
{
    int fd;
    word err;

    do {
        criterr_init();
        fd = _creat(path, 0);
        err = criterr_restore();
        if (fd != -1) {
            return fd;
        }
    } while (err == 0x20);
    return -1;
}

/* 0x003b: Open DOS file with critical-error retry on sharing violation */
int far ovr31_dos_open(char far *path)
{
    int fd;
    word err;

    do {
        criterr_init();
        fd = _open(path, 0x41);
        err = criterr_restore();
        if (fd != -1) {
            return fd;
        }
    } while (err == 0x20);
    return -1;
}

/* 0x0077: Check whether path can be opened */
byte far ovr31_file_exists(char far *path)
{
    int fd = ovr31_dos_open(path);

    if (fd < 0) {
        return 0;
    }
    _close(fd);
    return 1;
}

/* 0x009f: Create strong.sav\game.cfg and write 3 configuration lines */
byte far ovr31_write_cfg(char dig_ch, char midi_ch, char irq_ch)
{
    char line[4] = "x\r\n";
    int  fd;
    byte err;

    mkdir("strong.sav");
    fd = ovr31_dos_creat("strong.sav\\game.cfg");
    if (fd < 0) {
        return 0;
    }

    line[0] = dig_ch;
    err = (byte)(_write(fd, line, strlen(line)) != (int)strlen(line));
    if (err) {
        return 0;
    }

    line[0] = midi_ch;
    err = (byte)(_write(fd, line, strlen(line)) != (int)strlen(line));
    if (err) {
        return 0;
    }

    line[0] = irq_ch;
    err = (byte)(_write(fd, line, strlen(line)) != (int)strlen(line));
    err |= (byte)_close(fd);
    if (err) {
        return 0;
    }

    clrscr();
    return 1;
}

/* 0x01cc: Read first char of a config line, then discard through '\n' */
char far ovr31_read_cfg_char(int fd)
{
    char ch, skip;

    if (_read(fd, &ch, 1) != 1) {
        return 0;
    }
    do {
        if (_read(fd, &skip, 1) != 1) {
            return 0;
        }
    } while (skip != '\n');
    return ch;
}

/* 0x021e: Validate allowed DOS path characters */
byte far ovr31_valid_path_char(char far *buf, char ch)
{
    (void)buf;
    if (isalnum(ch) ||
        ch == ':' || ch == '.' || ch == '\\' || ch == '}' ||
        ch == '!' || ch == '@' || ch == '#'  || ch == '$' ||
        ch == '%' || ch == '^' || ch == '&'  || ch == '(' ||
        ch == ')' || ch == '-' || ch == '_'  || ch == '{' ||
        ch == '}' || ch == '~' || ch == '`') {
        return 1;
    }
    return 0;
}

/* 0x029f: Interactive DOS console path prompt */
void far ovr31_read_path_line(char far *buf)
{
    int  pos = 0;
    word key;
    char ch;

    buf[0] = '\0';
    for (;;) {
        key = ovr00_wait_key();
        if (key == 0x011bU) {
            printf("\n");
            exit(0);
        }
        if (key == 0x1c0dU) {
            return;
        }
        if (key == 0x0e08U && pos > 0) {
            printf("\x08 \x08");
            buf[--pos] = '\0';
            continue;
        }
        ch = (char)(key & 0xff);
        if (pos < 65 && ovr31_valid_path_char(buf, ch)) {
            printf("%c", (int)(byte)ch);
            buf[pos++] = ch;
            buf[pos]   = '\0';
        }
    }
}

/* 0x0345: Verify existing strong.sav\game.cfg or ensure writable data path */
byte far ovr31_find_or_prompt_cfg(void)
{
    char path[81];
    char ch;
    int  fd;

    for (;;) {
        fd = ovr31_dos_open("strong.sav\\game.cfg");
        if (fd >= 0) {
            ch = ovr31_read_cfg_char(fd);
            if (ch == '\0' || ((ch < '1' || ch > '9') && (ch < 'A' || ch > 'B'))) {
                _close(fd);
                return 0;
            }
            ch = ovr31_read_cfg_char(fd);
            if (ch == '\0' || ((ch < '1' || ch > '9') && (ch < 'A' || ch > 'B'))) {
                _close(fd);
                return 0;
            }
            ch = ovr31_read_cfg_char(fd);
            if (ch == '\0' || ((ch < '0' || ch > '9') && (ch < 'A' || ch > 'F'))) {
                _close(fd);
                return 0;
            }
            _close(fd);
            return 1;
        }

        mkdir("strong.sav");
        fd = ovr31_dos_creat("strong.sav\\strong.$$$");
        if (fd >= 0) {
            _close(fd);
            remove("strong.sav\\strong.$$$");
            return 0;
        }

        clrscr();
        printf("Path to write game data:\n");
        ovr31_read_path_line(path);
        ovr09_cleanup(ovr09_strip_slash(path));
    }
}

/* 0x046a: Check RAM, locate/reconfigure sound card & IRQ, write game.cfg */
void far ovr31_detect_env(void)
{
    word key;
    int  dig_ch;
    char midi_ch, irq_ch;
    byte cpu;

    ovr31_check_memory();
    getcwd(g_orig_cwd, 80);

    if (ovr31_find_or_prompt_cfg()) {
        while (ovr00_kbhit()) ovr00_wait_key();
        for (;;) {
            clrscr();
            printf("ENTER: use previous configuration, SPACE: reconfigure, ESC: quit");
            key = ovr00_wait_key() & 0xff;
            if (key == 0x1b) {
                printf("\n");
                exit(0);
            }
            if (key == ' ') {
                break;
            }
            if (key == '\r') {
                clrscr();
                return;
            }
        }
    }

    clrscr();
    printf("Sound (1. PC Speaker  2. Sound Blaster  3. Pro Audio Spectrum\n");
    printf("       4. Adlib       5. Roland         6. Off):");

    dig_ch  = '3';
    irq_ch  = '0';
    midi_ch = '3';

    for (;;) {
        while (ovr00_kbhit()) ovr00_wait_key();
        key = ovr00_wait_key() & 0xff;

        if (key == 0x1b) {
            printf("\n");
            exit(0);
        } else if (key == '1') {
            cpu = ovr00_detect_cpu_speed();
            dig_ch  = (cpu == 0 || cpu == 0x80) ? '1' : '4';
            midi_ch = '3';
            break;
        } else if (key == '2') {
            clrscr();
            printf("Sound Blaster (1. Original  2.  Pro Type 2  3. Pro Type 1):");
            for (;;) {
                irq_ch = '7';
                while (ovr00_kbhit()) ovr00_wait_key();
                key = ovr00_wait_key() & 0xff;
                if (key == 0x1b) { printf("\n"); exit(0); }
                if (key == '1') { dig_ch = '2'; midi_ch = '2'; break; }
                if (key == '2') { dig_ch = '5'; midi_ch = '5'; break; }
                if (key == '3') { dig_ch = '6'; midi_ch = '6'; break; }
            }
            break;
        } else if (key == '3') {
            clrscr();
            printf("Pro Audio Spectrum (1. Plus  2. Spectrum 16):");
            for (;;) {
                while (ovr00_kbhit()) ovr00_wait_key();
                key = ovr00_wait_key() & 0xff;
                if (key == 0x1b) { printf("\n"); exit(0); }
                if (key == '1') { dig_ch = '7'; midi_ch = '7'; break; }
                if (key == '2') { dig_ch = '8'; midi_ch = '8'; irq_ch = '5'; break; }
            }
            break;
        } else if (key == '4') {
            clrscr();
            printf("Adlib (1. Original  2. Gold):");
            for (;;) {
                while (ovr00_kbhit()) ovr00_wait_key();
                key = ovr00_wait_key() & 0xff;
                if (key == 0x1b) { printf("\n"); exit(0); }
                if (key == '1') { dig_ch = '9'; midi_ch = '9'; break; }
                if (key == '2') { dig_ch = 'A'; midi_ch = 'A'; break; }
            }
            break;
        } else if (key == '5') {
            midi_ch = 'B';
            clrscr();
            printf("Sound Effects (1. PC Speaker  2. Sound Blaster  3. Pro Audio Spectrum\n");
            printf("               4. Adlib       5. None):");
            for (;;) {
                while (ovr00_kbhit()) ovr00_wait_key();
                key = ovr00_wait_key() & 0xff;
                if (key == 0x1b) {
                    printf("\n");
                    exit(0);
                } else if (key == '1') {
                    cpu = ovr00_detect_cpu_speed();
                    dig_ch = (cpu == 0 || cpu == 0x80) ? '1' : '4';
                    break;
                } else if (key == '2') {
                    clrscr();
                    printf("Sound Blaster (1. Original  2.  Pro):");
                    for (;;) {
                        irq_ch = '7';
                        while (ovr00_kbhit()) ovr00_wait_key();
                        key = ovr00_wait_key() & 0xff;
                        if (key == 0x1b) { printf("\n"); exit(0); }
                        if (key == '1') { dig_ch = '2'; break; }
                        if (key == '2') { dig_ch = '5'; break; }
                    }
                    break;
                } else if (key == '3') {
                    clrscr();
                    printf("Pro Audio Spectrum (1. Plus  2. Spectrum 16):");
                    for (;;) {
                        while (ovr00_kbhit()) ovr00_wait_key();
                        key = ovr00_wait_key() & 0xff;
                        if (key == 0x1b) { printf("\n"); exit(0); }
                        if (key == '1') { dig_ch = '7'; break; }
                        if (key == '2') { dig_ch = '8'; irq_ch = '5'; break; }
                    }
                    break;
                } else if (key == '4') {
                    clrscr();
                    printf("Adlib (1. Original  2. Gold):");
                    for (;;) {
                        while (ovr00_kbhit()) ovr00_wait_key();
                        key = ovr00_wait_key() & 0xff;
                        if (key == 0x1b) { printf("\n"); exit(0); }
                        if (key == '1') { dig_ch = '9'; break; }
                        if (key == '2') { dig_ch = 'A'; break; }
                    }
                    break;
                } else if (key == '5') {
                    dig_ch = '3';
                    break;
                }
            }
            break;
        } else if (key == '6') {
            dig_ch  = '3';
            midi_ch = '3';
            break;
        }
    }

    if (irq_ch != '0') {
        clrscr();
        printf("Sound IRQ is %c (1. Don't change  2. IRQ 2  3. IRQ 5\n", irq_ch);
        printf("                                 4. IRQ 7  5. IRQ 10):");
        for (;;) {
            while (ovr00_kbhit()) ovr00_wait_key();
            key = ovr00_wait_key() & 0xff;
            if (key == 0x1b) { printf("\n"); exit(0); }
            if (key == '1') break;
            if (key == '2') { irq_ch = '2'; break; }
            if (key == '3') { irq_ch = '5'; break; }
            if (key == '4') { irq_ch = '7'; break; }
            if (key == '5') { irq_ch = 'A'; break; }
        }
    }

    clrscr();
    if (!ovr31_write_cfg((char)dig_ch, midi_ch, irq_ch)) {
        exit(0x83);
    }
}

/* 0x0a81: Require at least 585,000 bytes of conventional DOS RAM */
void far ovr31_check_memory(void)
{
    char buf[80];
    word top_seg;
    dword avail;

    top_seg = *(word far *)MK_FP(_psp, 2);
    avail   = ((dword)(top_seg - _psp + 1) << 4) + 256UL;

    if ((long)avail < 585000L) {
        printf("Largest executable program size is only %s bytes.\n",
               ovr21_fmt_commas(buf, avail));
        printf("Stronghold requires 585,000 bytes.\n");
        exit(0x84);
    }
}
