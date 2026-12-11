/*
 * src/plat/host/host_driver.c - Headless scripted host harness for Stronghold
 *
 * Built with -DSTRONGHOLD_HOST_DRIVER into build/host/strong_test.
 * Drives stronghold_main() deterministically from a line-based script file
 * and dumps Mode 13h framebuffer (.vga, 64000 B) + DAC palette (.pal, 768 B)
 * snapshots for automated E2E and ASan/UBSan testing.
 *
 * CLI:
 *   strong_test --script <file> [--data-dir <dir>] [--dump-dir <dir>]
 *               [--max-ticks <N>] [--arg <str>] [--help]
 *
 * Script syntax (one command per line; '#' comments and blank lines ignored):
 *   wait <ticks>               Wait <ticks> virtual 18.2 Hz ticks
 *   key <name|char|0xHHHH>     Deliver one BIOS keycode on next keyboard poll
 *   type <text>                Deliver each character of <text> as a key
 *   mouse <x> <y> [buttons]    Move mouse to (x,y) with button mask (0..7)
 *   click <x> <y> [left|right] Move to (x,y), press button, release on next poll
 *   dump <name>                Write <dump-dir>/<name>.vga and <name>.pal
 *   quit                       Shut down cleanly and exit 0
 */

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "strong.hpp"
#include "globals.hpp"
#include "plat_audio.hpp"
#include "plat_fs.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "host/plat_host.hpp"

namespace stronghold {

#define MAX_SCRIPT_CMDS 4096U
#define NAME_CAP        128U

typedef enum {
    CMD_WAIT = 0,
    CMD_KEY,
    CMD_MOUSE,
    CMD_CLICK,
    CMD_DUMP,
    CMD_QUIT
} ScriptCmdKind;

typedef struct {
    ScriptCmdKind kind;
    u32           ticks;
    u16           key;
    i16           x;
    i16           y;
    u16           buttons;
    char          name[NAME_CAP];
} ScriptCmd;

static ScriptCmd s_cmds[MAX_SCRIPT_CMDS];
static size_t    s_cmd_count = 0;
static size_t    s_cmd_idx = 0;

static u32  s_wait_rem = 0;
static u32  s_total_ticks = 0;
static u32  s_max_ticks = 100000U;
static u32  s_subtick = 0;
static u32  s_anim_tick_polls = 0;
static int  s_click_phase = 0; /* 0 = idle, 1 = pressed, 2 = release pending */
static bool s_key_delivered_this_tick = true; /* suppress kbhit() flush before first tick */
static bool s_has_script = false;

static const char *s_dump_dir = ".";

static int ci_eq(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

static u8 ascii_to_at_scancode(unsigned char ch)
{
    static const char *const k_rows[4] = {
        "1234567890-=",
        "qwertyuiop[]",
        "asdfghjkl;'`",
        "zxcvbnm,./"
    };
    static const u8 k_bases[4] = { 0x02, 0x10, 0x1E, 0x2C };
    unsigned char lo = (unsigned char)tolower(ch);
    int r;

    if (ch == ' ') {
        return 0x39;
    }
    if (ch == '\\') {
        return 0x2B;
    }
    for (r = 0; r < 4; r++) {
        const char *p = strchr(k_rows[r], (int)lo);
        if (p != NULL) {
            return (u8)(k_bases[r] + (u8)(p - k_rows[r]));
        }
    }
    return 0x00;
}

static bool parse_key_spec(const char *tok, u16 *out_key)
{
    static const struct {
        const char *name;
        u16         code;
    } k_named[] = {
        { "enter",     0x1C0D },
        { "return",    0x1C0D },
        { "esc",       0x011B },
        { "escape",    0x011B },
        { "space",     0x3920 },
        { "tab",       0x0F09 },
        { "btab",      0x0F00 },
        { "shift+tab", 0x0F00 },
        { "bksp",      0x0E08 },
        { "backspace", 0x0E08 },
        { "up",        0x4800 },
        { "down",      0x5000 },
        { "left",      0x4B00 },
        { "right",     0x4D00 },
        { "pgup",      0x4900 },
        { "pgdn",      0x5100 },
        { "home",      0x4700 },
        { "end",       0x4F00 },
        { "f1",        0x3B00 },
        { "f2",        0x3C00 },
        { "f3",        0x3D00 },
        { "f4",        0x3E00 },
        { "f5",        0x3F00 },
        { "f6",        0x4000 },
        { "f7",        0x4100 },
        { "f8",        0x4200 },
        { "f9",        0x4300 },
        { "f10",       0x4400 }
    };
    size_t i;

    if (tok == NULL || tok[0] == '\0') {
        return false;
    }
    for (i = 0; i < sizeof(k_named) / sizeof(k_named[0]); i++) {
        if (ci_eq(tok, k_named[i].name)) {
            *out_key = k_named[i].code;
            return true;
        }
    }
    if (tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) {
        char *endp = NULL;
        unsigned long val = strtoul(tok + 2, &endp, 16);
        if (endp != tok + 2 && *endp == '\0' && val <= 0xFFFFUL) {
            *out_key = (u16)val;
            return true;
        }
        return false;
    }
    if (tok[1] == '\0' && isprint((unsigned char)tok[0])) {
        u8 ch = (u8)tok[0];
        u8 sc = ascii_to_at_scancode(ch);
        *out_key = (u16)(((u16)sc << 8) | (u16)ch);
        return true;
    }
    return false;
}

static bool push_cmd(const ScriptCmd *cmd)
{
    if (s_cmd_count >= MAX_SCRIPT_CMDS) {
        fprintf(stderr, "host_driver: script exceeds %u commands\n",
                (unsigned)MAX_SCRIPT_CMDS);
        return false;
    }
    s_cmds[s_cmd_count++] = *cmd;
    return true;
}

static bool load_script(const char *path)
{
    FILE *fp = fopen(path, "r");
    char line[512];
    int lineno = 0;

    if (fp == NULL) {
        fprintf(stderr, "host_driver: cannot open script '%s'\n", path);
        return false;
    }

    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        char *p = line;
        char *hash;
        char cmd_tok[64];
        char arg1[128];
        char arg2[128];
        char arg3[128];
        int ntok;
        ScriptCmd cmd;

        lineno++;
        hash = strchr(p, '#');
        if (hash != NULL) {
            *hash = '\0';
        }
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            continue;
        }

        /* Special handling for `type <text>` to preserve spaces inside text */
        if ((strncmp(p, "type ", 5) == 0 || strncmp(p, "type\t", 5) == 0)) {
            char *t = p + 5;
            size_t len;
            while (*t == ' ' || *t == '\t') {
                t++;
            }
            len = strlen(t);
            while (len > 0 && (t[len - 1] == '\n' || t[len - 1] == '\r')) {
                t[--len] = '\0';
            }
            for (size_t i = 0; i < len; i++) {
                u8 ch = (u8)t[i];
                u8 sc = ascii_to_at_scancode(ch);
                memset(&cmd, 0, sizeof(cmd));
                cmd.kind = CMD_KEY;
                cmd.key = (u16)(((u16)sc << 8) | (u16)ch);
                if (!push_cmd(&cmd)) {
                    fclose(fp);
                    return false;
                }
            }
            continue;
        }

        cmd_tok[0] = arg1[0] = arg2[0] = arg3[0] = '\0';
        ntok = sscanf(p, "%63s %127s %127s %127s", cmd_tok, arg1, arg2, arg3);
        if (ntok < 1) {
            continue;
        }

        memset(&cmd, 0, sizeof(cmd));
        if (ci_eq(cmd_tok, "wait") || ci_eq(cmd_tok, "tick")) {
            long n = (ntok >= 2) ? strtol(arg1, NULL, 0) : 1L;
            if (n < 1L) {
                n = 1L;
            }
            cmd.kind = CMD_WAIT;
            cmd.ticks = (u32)n;
        } else if (ci_eq(cmd_tok, "key")) {
            u16 k = 0;
            if (ntok < 2 || !parse_key_spec(arg1, &k)) {
                fprintf(stderr, "host_driver: %s:%d: invalid key '%s'\n",
                        path, lineno, arg1);
                fclose(fp);
                return false;
            }
            cmd.kind = CMD_KEY;
            cmd.key = k;
        } else if (ci_eq(cmd_tok, "mouse")) {
            if (ntok < 3) {
                fprintf(stderr, "host_driver: %s:%d: mouse requires x y [buttons]\n",
                        path, lineno);
                fclose(fp);
                return false;
            }
            cmd.kind = CMD_MOUSE;
            cmd.x = (i16)strtol(arg1, NULL, 0);
            cmd.y = (i16)strtol(arg2, NULL, 0);
            cmd.buttons = (ntok >= 4) ? (u16)(strtoul(arg3, NULL, 0) & 7UL) : 0U;
        } else if (ci_eq(cmd_tok, "click")) {
            if (ntok < 3) {
                fprintf(stderr, "host_driver: %s:%d: click requires x y [left|right]\n",
                        path, lineno);
                fclose(fp);
                return false;
            }
            cmd.kind = CMD_CLICK;
            cmd.x = (i16)strtol(arg1, NULL, 0);
            cmd.y = (i16)strtol(arg2, NULL, 0);
            if (ntok >= 4 && ci_eq(arg3, "right")) {
                cmd.buttons = 2U;
            } else {
                cmd.buttons = 1U;
            }
        } else if (ci_eq(cmd_tok, "dump")) {
            if (ntok < 2) {
                fprintf(stderr, "host_driver: %s:%d: dump requires a snapshot name\n",
                        path, lineno);
                fclose(fp);
                return false;
            }
            cmd.kind = CMD_DUMP;
            strncpy(cmd.name, arg1, NAME_CAP - 1U);
            cmd.name[NAME_CAP - 1U] = '\0';
        } else if (ci_eq(cmd_tok, "quit") || ci_eq(cmd_tok, "exit")) {
            cmd.kind = CMD_QUIT;
        } else {
            fprintf(stderr, "host_driver: %s:%d: unknown command '%s'\n",
                    path, lineno, cmd_tok);
            fclose(fp);
            return false;
        }

        if (!push_cmd(&cmd)) {
            fclose(fp);
            return false;
        }
    }

    fclose(fp);
    s_has_script = true;
    return true;
}

static void clean_exit(int code)
{
    plat_host_set_hook(NULL);
    plat_audio_shutdown();
    plat_mouse_shutdown();
    if (g_dat_entries != NULL || g_dat_image != NULL) {
        res_shutdown();
    }
    exit(code);
}

static void do_dump(const char *name)
{
    char vga_path[1024];
    char pal_path[1024];

    snprintf(vga_path, sizeof(vga_path), "%s/%s.vga", s_dump_dir, name);
    snprintf(pal_path, sizeof(pal_path), "%s/%s.pal", s_dump_dir, name);
    if (!plat_host_dump_frame(vga_path, pal_path)) {
        fprintf(stderr, "host_driver: failed to write snapshot '%s' in '%s'\n",
                name, s_dump_dir);
        clean_exit(1);
    }
}

/* Execute any immediate non-blocking commands (mouse, dump, quit) at s_cmd_idx. */
static void drain_immediate_cmds(void)
{
    while (s_wait_rem == 0U && s_click_phase == 0 && s_cmd_idx < s_cmd_count) {
        const ScriptCmd *c = &s_cmds[s_cmd_idx];
        if (c->kind == CMD_MOUSE) {
            plat_host_set_mouse(c->x, c->y, c->buttons);
            s_cmd_idx++;
        } else if (c->kind == CMD_DUMP) {
            do_dump(c->name);
            s_cmd_idx++;
        } else if (c->kind == CMD_QUIT) {
            s_cmd_idx++;
            clean_exit(0);
        } else if (c->kind == CMD_WAIT) {
            s_wait_rem = c->ticks;
            s_cmd_idx++;
            break;
        } else {
            break;
        }
    }
}

static void host_script_hook(PlatHostEvent evt)
{
    if (evt == PLAT_HOST_EVT_TICKS) {
        /* Model real 18.2 Hz BIOS tick pacing:
         * - Normal non-blocking checks inside hud_step_anim_tick() read the
         *   same tick value (unless a modal wait spins > 16 polls).
         * - Outside hud_step_anim_tick(), advance 1 tick every 8 polls so
         *   bursts of timestamp snapshots (e.g. during view_redraw_all) stay
         *   within a single tick while poll/fade loops advance smoothly. */
        if (g_in_tick_anim != 0) {
            s_anim_tick_polls++;
            if (s_anim_tick_polls <= 16U) {
                return;
            }
        } else {
            s_anim_tick_polls = 0;
        }
        s_subtick++;
        if (s_subtick < 8U) {
            return;
        }
        s_subtick = 0;
        plat_host_advance_ticks(1U);
        s_total_ticks++;
        s_key_delivered_this_tick = false;
        if (s_total_ticks > s_max_ticks) {
            fprintf(stderr, "host_driver: exceeded max ticks (%u) at cmd %zu/%zu\n",
                    (unsigned)s_max_ticks, s_cmd_idx, s_cmd_count);
            clean_exit(2);
        }
        if (s_wait_rem > 0U) {
            s_wait_rem--;
            if (s_wait_rem > 0U) {
                return;
            }
        }
        drain_immediate_cmds();
        if (s_has_script && s_wait_rem == 0U && s_click_phase == 0 &&
            s_cmd_idx >= s_cmd_count) {
            clean_exit(0);
        }
        return;
    }

    /* Non-tick events: process immediate commands first if not waiting. */
    if (s_wait_rem == 0U && s_click_phase == 0) {
        drain_immediate_cmds();
    }

    if (evt == PLAT_HOST_EVT_KBHIT || evt == PLAT_HOST_EVT_GETKEY) {
        if (evt == PLAT_HOST_EVT_GETKEY && !s_has_script) {
            clean_exit(1);
        }
        /* On blocking plat_getkey() (e.g. GAME.CFG prompt), skip remaining wait
         * ticks so blocking prompts never stall if a wait preceded them. */
        if (evt == PLAT_HOST_EVT_GETKEY && s_wait_rem > 0U) {
            plat_host_advance_ticks(s_wait_rem);
            s_wait_rem = 0U;
            drain_immediate_cmds();
        }
        if (s_wait_rem == 0U && s_click_phase == 0 && s_cmd_idx < s_cmd_count &&
            s_cmds[s_cmd_idx].kind == CMD_KEY) {
            if (evt == PLAT_HOST_EVT_GETKEY || !s_key_delivered_this_tick) {
                plat_host_push_key(s_cmds[s_cmd_idx].key);
                s_cmd_idx++;
                s_key_delivered_this_tick = true;
            }
            return;
        }
        if (evt == PLAT_HOST_EVT_GETKEY && s_has_script && s_cmd_idx >= s_cmd_count) {
            clean_exit(0);
        }
        return;
    }

    if (evt == PLAT_HOST_EVT_MOUSE_POLL) {
        if (s_click_phase == 1) {
            /* Second poll: press button at target coords */
            const ScriptCmd *c = &s_cmds[s_cmd_idx];
            plat_host_set_mouse(c->x, c->y, c->buttons);
            s_click_phase = 2;
            return;
        }
        if (s_click_phase == 2) {
            /* Third poll: release button and advance past click cmd */
            const ScriptCmd *c = &s_cmds[s_cmd_idx];
            plat_host_set_mouse(c->x, c->y, 0U);
            s_click_phase = 0;
            s_cmd_idx++;
            return;
        }
        if (s_wait_rem == 0U && s_cmd_idx < s_cmd_count &&
            s_cmds[s_cmd_idx].kind == CMD_CLICK) {
            /* First poll: move cursor to target with buttons released */
            const ScriptCmd *c = &s_cmds[s_cmd_idx];
            plat_host_set_mouse(c->x, c->y, 0U);
            s_click_phase = 1;
            return;
        }
        if (s_has_script && s_wait_rem == 0U && s_click_phase == 0 &&
            s_cmd_idx >= s_cmd_count) {
            clean_exit(0);
        }
    }
}

static void print_usage(const char *prog)
{
    printf(
        "Usage: %s --script <file> [options]\n"
        "  --data-dir <dir>    Directory containing STRONG.DAT and STRONG.SAV (default: .)\n"
        "  --script <file>     Script file driving keys, mouse, waits, and dumps (required)\n"
        "  --dump-dir <dir>    Output directory for .vga / .pal dumps (default: .)\n"
        "  --max-ticks <N>     Safety tick limit before exit(2) (default: 100000)\n"
        "  --arg <str>         Optional argument passed to stronghold_main()\n"
        "  --help, -h          Show this help message\n",
        prog
    );
}

} // namespace stronghold

int main(int argc, char **argv)
{
    using namespace stronghold;
    const char *data_dir = ".";
    const char *script_path = NULL;
    const char *game_arg = NULL;
    char *game_argv[3];
    int game_argc = 1;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
            data_dir = argv[++i];
        } else if (strcmp(argv[i], "--script") == 0 && i + 1 < argc) {
            script_path = argv[++i];
        } else if (strcmp(argv[i], "--dump-dir") == 0 && i + 1 < argc) {
            s_dump_dir = argv[++i];
        } else if (strcmp(argv[i], "--max-ticks") == 0 && i + 1 < argc) {
            unsigned long v = strtoul(argv[++i], NULL, 0);
            if (v > 0UL) {
                s_max_ticks = (u32)v;
            }
        } else if (strcmp(argv[i], "--arg") == 0 && i + 1 < argc) {
            game_arg = argv[++i];
        } else {
            fprintf(stderr, "host_driver: unknown or incomplete option '%s'\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (script_path == NULL) {
        fprintf(stderr, "host_driver: --script <file> is required\n");
        print_usage(argv[0]);
        return 1;
    }
    if (!load_script(script_path)) {
        return 1;
    }

    plat_fs_set_root(data_dir);

    /* Start virtual BIOS tick counter well past 0 (like real DOS time-of-day)
     * so msg_reset_timer() (g_msg_start_tick = 0) behaves as expired. */
    plat_host_advance_ticks(10000U);

    plat_host_set_hook(host_script_hook);

    game_argv[0] = argv[0];
    if (game_arg != NULL) {
        game_argv[1] = (char *)game_arg;
        game_argv[2] = NULL;
        game_argc = 2;
    } else {
        game_argv[1] = NULL;
    }

    return stronghold_main(game_argc, game_argv);
}
