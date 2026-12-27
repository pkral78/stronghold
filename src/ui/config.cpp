/*
 * config.cpp: ConfigManager — portable startup configuration (strong.sav/game.cfg).
 *
 * Preserves full format compatibility with Stronghold v1.0 GAME.CFG
 * (4 lines: dig_ch, midi_ch, irq_ch, mouse_ch) and routes enabled audio
 * settings to the unified plat_audio backend.
 */
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "config_manager.hpp"
#include "hud_state.hpp"
#include "platform.hpp"
#include "ui_controller.hpp"

namespace stronghold {

int ConfigManager::file_create(const char *path)
{
    return ui_.plat().fs.open_write(path);
}

int ConfigManager::file_open(const char *path)
{
    return ui_.plat().fs.open_read(path);
}

u8 ConfigManager::file_exists(const char *path)
{
    int fd = ui_.plat().fs.open_read(path);

    if (fd < 0) {
        return 0;
    }
    ui_.plat().fs.close(fd);
    return 1;
}

/* Write format-compatible strong.sav/game.cfg (4 CRLF-terminated lines) */
u8 ConfigManager::write(char dig_ch, char midi_ch, char irq_ch)
{
    char buf[16];
    int  fd;
    u32  len;

    (void)ui_.plat().fs.mkdir("strong.sav");
    fd = ui_.plat().fs.open_write("strong.sav\\game.cfg");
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

    if (ui_.plat().fs.write(fd, buf, len) != static_cast<i32>(len)) {
        ui_.plat().fs.close(fd);
        return 0;
    }
    ui_.plat().fs.close(fd);
    return 1;
}

/* Read first char of a config line, then discard through '\n' */
char ConfigManager::read_char(int fd)
{
    char ch = 0;
    char skip = 0;

    if (ui_.plat().fs.read(fd, &ch, 1U) != 1) {
        return 0;
    }
    do {
        if (ui_.plat().fs.read(fd, &skip, 1U) != 1) {
            return 0;
        }
    } while (skip != '\n');
    return ch;
}

u8 ConfigManager::valid_path_char(char *buf, char ch)
{
    (void)buf;
    if (std::isalnum(static_cast<unsigned char>(ch)) ||
        ch == ':' || ch == '.' || ch == '\\' || ch == '/' ||
        ch == '!' || ch == '@' || ch == '#'  || ch == '$' ||
        ch == '%' || ch == '^' || ch == '&'  || ch == '(' ||
        ch == ')' || ch == '-' || ch == '_'  || ch == '{' ||
        ch == '}' || ch == '~' || ch == '`') {
        return 1;
    }
    return 0;
}

void ConfigManager::read_path_line(char *buf)
{
    i16 pos = 0;
    u16 key;
    char ch;

    buf[0] = '\0';
    for (;;) {
        ui_.plat().input.idle();
        key = ui_.plat().input.getkey();
        if (to_key(key) == Key::Esc) {
            std::printf("\n");
            throw GameExit{ 0 };
        }
        if (to_key(key) == Key::Enter) {
            return;
        }
        if (to_key(key) == Key::Backspace && pos > 0) {
            std::printf("\x08 \x08");
            buf[--pos] = '\0';
            continue;
        }
        ch = static_cast<char>(key & 0xFFU);
        if (pos < 65 && valid_path_char(buf, ch)) {
            std::printf("%c", static_cast<int>(static_cast<u8>(ch)));
            buf[pos++] = ch;
            buf[pos]   = '\0';
        }
    }
}

/* Validate existing strong.sav/game.cfg; return 1 if valid, 0 otherwise */
u8 ConfigManager::find_or_prompt()
{
    char ch;
    int  fd;

    fd = ui_.plat().fs.open_read("strong.sav\\game.cfg");
    if (fd >= 0) {
        ch = read_char(fd);
        if (ch == '\0' || ((ch < '1' || ch > '9') && (ch < 'A' || ch > 'B') && (ch < 'a' || ch > 'b'))) {
            ui_.plat().fs.close(fd);
            return 0;
        }
        ch = read_char(fd);
        if (ch == '\0' || ((ch < '1' || ch > '9') && (ch < 'A' || ch > 'B') && (ch < 'a' || ch > 'b'))) {
            ui_.plat().fs.close(fd);
            return 0;
        }
        ch = read_char(fd);
        if (ch == '\0' || ((ch < '0' || ch > '9') && (ch < 'A' || ch > 'F'))) {
            ui_.plat().fs.close(fd);
            return 0;
        }
        ui_.plat().fs.close(fd);
        return 1;
    }
    return 0;
}

/* Startup configuration: accept existing GAME.CFG or simple Sound/Music toggle */
void ConfigManager::detect_env()
{
    u16 key;
    char dig_ch  = '5';
    char midi_ch = '5';
    char irq_ch  = '7';

    check_memory();
    (void)ui_.plat().fs.getcwd(orig_cwd, static_cast<u32>(sizeof(orig_cwd)));

    if (skip_interactive_prompt) {
        if (!find_or_prompt()) {
            const char d = default_audio_enabled ? '5' : '3';
            const char m = default_audio_enabled ? '5' : '3';
            const char q = default_audio_enabled ? '7' : '0';
            if (!write(d, m, q)) {
                std::fprintf(stderr, "%s\n", HudState::kErrMsgs[3]);
                throw GameExit{ 0x83 };
            }
        }
        return;
    }

    if (find_or_prompt()) {
        while (ui_.plat().input.kbhit()) {
            (void)ui_.plat().input.getkey();
        }
        std::printf("ENTER: use previous configuration, SPACE: reconfigure, ESC: quit\n");
        std::fflush(stdout);
        for (;;) {
            ui_.plat().input.idle();
            key = static_cast<u16>(ui_.plat().input.getkey() & 0xFFU);
            if (key == key_ascii(Key::Esc)) {
                std::printf("\n");
                throw GameExit{ 0 };
            }
            if (key == ' ') {
                break;
            }
            if (key == '\r' || key == '\n') {
                return;
            }
        }
    }

    std::printf("Audio (1. Sound & Music On  2. Sound Off / Music On  3. Sound On / Music Off  4. All Off):\n");
    std::fflush(stdout);
    for (;;) {
        while (ui_.plat().input.kbhit()) {
            (void)ui_.plat().input.getkey();
        }
        ui_.plat().input.idle();
        key = static_cast<u16>(ui_.plat().input.getkey() & 0xFFU);
        if (key == key_ascii(Key::Esc)) {
            std::printf("\n");
            throw GameExit{ 0 };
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

    if (!write(dig_ch, midi_ch, irq_ch)) {
        std::fprintf(stderr, "%s\n", HudState::kErrMsgs[3]);
        throw GameExit{ 0x83 };
    }
}

/* No-op in flat 32/64-bit mode (16-bit 585 KB conventional RAM check removed) */
void ConfigManager::check_memory()
{
}

} // namespace stronghold
