/*
 * src/plat/host/host_driver.cpp - Headless scripted host harness for Stronghold
 *
 * Built with -DSTRONGHOLD_HOST_DRIVER into build/host/strong_test.
 * Drives stronghold_main() deterministically from a line-based script file
 * and dumps Mode 13h framebuffer (.vga, 64000 B) + DAC palette (.pal, 768 B)
 * snapshots for automated E2E and ASan/UBSan testing.
 *
 * CLI:
 *   strong_test --script <file> [--data-dir <dir>] [--dump-dir <dir>]
 *               [--max-ticks <N>] [--arg <str>]... [--help]
 *
 * Script syntax (one command per line; '#' comments and blank lines ignored):
 *   wait <ticks>               Wait <ticks> virtual 18.2 Hz ticks
 *   key <name|char|0xHHHH>     Deliver one BIOS keycode on next keyboard poll
 *   type <text>                Deliver each character of <text> as a key
 *   mouse <x> <y> [buttons]    Move mouse to (x,y) with button mask (0..7)
 *   click <x> <y> [left|right] Move to (x,y), press button, release on next poll
 *   dump <name>                Write <dump-dir>/<name>.vga and <name>.pal
 *   dump_ppm <name>            Write <dump-dir>/<name>.ppm (320x200x24 RGB)
 *   quit                       Shut down cleanly and exit 0
 */

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "game_app.hpp"
#include "platform.hpp"
#include "host/plat_host.hpp"

namespace stronghold {

namespace {

constexpr size_t kMaxScriptCmds = 4096U;

enum class ScriptCmdKind : u8 {
    Wait = 0,
    Key,
    Mouse,
    Click,
    Dump,
    DumpPpm,
    Quit
};

struct ScriptCmd {
    ScriptCmdKind kind    = ScriptCmdKind::Wait;
    u32           ticks   = 0U;
    u16           key     = 0U;
    i16           x       = 0;
    i16           y       = 0;
    u16           buttons = 0U;
    std::string   name;
};

struct DriverExit {
    int code;
};

bool ci_eq(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

u8 ascii_to_at_scancode(unsigned char ch)
{
    static const char *const k_rows[4] = {
        "1234567890-=",
        "qwertyuiop[]",
        "asdfghjkl;'`",
        "zxcvbnm,./"
    };
    static const u8 k_bases[4] = { 0x02, 0x10, 0x1E, 0x2C };
    unsigned char lo = (unsigned char)std::tolower(ch);

    if (ch == ' ') {
        return 0x39;
    }
    if (ch == '\\') {
        return 0x2B;
    }
    for (int r = 0; r < 4; r++) {
        const char *p = std::strchr(k_rows[r], (int)lo);
        if (p != nullptr) {
            return (u8)(k_bases[r] + (u8)(p - k_rows[r]));
        }
    }
    return 0x00;
}

bool parse_key_spec(const char *tok, u16 &out_key)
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

    if (tok == nullptr || tok[0] == '\0') {
        return false;
    }
    for (size_t i = 0; i < sizeof(k_named) / sizeof(k_named[0]); i++) {
        if (ci_eq(tok, k_named[i].name)) {
            out_key = k_named[i].code;
            return true;
        }
    }
    if (tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) {
        char *endp = nullptr;
        unsigned long val = std::strtoul(tok + 2, &endp, 16);
        if (endp != tok + 2 && *endp == '\0' && val <= 0xFFFFUL) {
            out_key = (u16)val;
            return true;
        }
        return false;
    }
    if (tok[1] == '\0' && std::isprint((unsigned char)tok[0])) {
        u8 ch = (u8)tok[0];
        u8 sc = ascii_to_at_scancode(ch);
        out_key = (u16)(((u16)sc << 8) | (u16)ch);
        return true;
    }
    return false;
}

void print_usage(const char *prog)
{
    std::printf(
        "Usage: %s --script <file> [options]\n"
        "  --data-dir <dir>    Directory containing STRONG.DAT and STRONG.SAV (default: .)\n"
        "  --script <file>     Script file driving keys, mouse, waits, and dumps (required)\n"
        "  --dump-dir <dir>    Output directory for .vga / .pal / .ppm dumps (default: .)\n"
        "  --max-ticks <N>     Safety tick limit before exit(2) (default: 100000)\n"
        "  --arg <str>         Optional argument passed to stronghold_main() (repeatable)\n"
        "  --help, -h          Show this help message\n",
        prog
    );
}

} // namespace

class HostDriver final : public IHostHook {
public:
    HostDriver()
        : plat_{ video_, input_, fs_, audio_ }
    {
    }

    int run(int argc, char **argv)
    {
        const char *data_dir = ".";
        const char *script_path = nullptr;
        std::vector<std::string> game_args;
        std::vector<char *> game_argv;

        for (int i = 1; i < argc; i++) {
            if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
                print_usage(argv[0]);
                return 0;
            } else if (std::strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
                data_dir = argv[++i];
            } else if (std::strcmp(argv[i], "--script") == 0 && i + 1 < argc) {
                script_path = argv[++i];
            } else if (std::strcmp(argv[i], "--dump-dir") == 0 && i + 1 < argc) {
                dump_dir_ = argv[++i];
            } else if (std::strcmp(argv[i], "--max-ticks") == 0 && i + 1 < argc) {
                unsigned long v = std::strtoul(argv[++i], nullptr, 0);
                if (v > 0UL) {
                    max_ticks_ = (u32)v;
                }
            } else if (std::strcmp(argv[i], "--arg") == 0 && i + 1 < argc) {
                game_args.emplace_back(argv[++i]);
            } else {
                std::fprintf(stderr, "host_driver: unknown or incomplete option '%s'\n", argv[i]);
                print_usage(argv[0]);
                return 1;
            }
        }

        if (script_path == nullptr) {
            std::fprintf(stderr, "host_driver: --script <file> is required\n");
            print_usage(argv[0]);
            return 1;
        }
        if (!load_script(script_path)) {
            return 1;
        }

        fs_.set_root(data_dir);

        /* Start virtual BIOS tick counter well past 0 (like real DOS time-of-day)
         * so msg_reset_timer() (g_msg_start_tick = 0) behaves as expired. */
        input_.advance_ticks(10000U);
        input_.set_hook(this);

        game_argv.reserve(game_args.size() + 2U);
        game_argv.push_back(argv[0]);
        for (std::string &arg : game_args) {
            game_argv.push_back(arg.data());
        }
        const int game_argc = static_cast<int>(game_argv.size());
        game_argv.push_back(nullptr);

        auto app = std::make_unique<GameApp>(plat_);
        active_app_ = app.get();
        int rc = 0;
        try {
            rc = app->run(game_argc, game_argv.data());
        } catch (const DriverExit &e) {
            rc = e.code;
        } catch (const GameExit &e) {
            rc = e.err_code != 0 ? 0x80 : 0;
        } catch (const std::exception &e) {
            std::fprintf(stderr, "host_driver: unhandled exception: %s\n", e.what());
            rc = 0x80;
        }
        input_.set_hook(nullptr);
        active_app_ = nullptr;
        app.reset();
        audio_.shutdown();
        input_.mouse_shutdown();
        return rc;
    }

    void on_host_event(HostEvent evt) override
    {
        if (evt == HostEvent::Ticks) {
            /* Model real 18.2 Hz BIOS tick pacing:
             * - Normal non-blocking checks inside hud_step_anim_tick() read the
             *   same tick value (unless a modal wait spins > 16 polls).
             * - Outside hud_step_anim_tick(), advance 1 tick every 8 polls so
             *   bursts of timestamp snapshots (e.g. during view_redraw_all) stay
             *   within a single tick while poll/fade loops advance smoothly. */
            if (active_app_ != nullptr && active_app_->ui.hud_input().in_tick_anim != 0) {
                anim_tick_polls_++;
                if (anim_tick_polls_ <= 16U) {
                    return;
                }
            } else {
                anim_tick_polls_ = 0;
            }
            subtick_++;
            if (subtick_ < 8U) {
                return;
            }
            subtick_ = 0;
            input_.advance_ticks(1U);
            total_ticks_++;
            key_delivered_this_tick_ = false;
            if (total_ticks_ > max_ticks_) {
                std::fprintf(stderr, "host_driver: exceeded max ticks (%u) at cmd %zu/%zu\n",
                             (unsigned)max_ticks_, cmd_idx_, cmds_.size());
                request_exit(2);
            }
            if (wait_rem_ > 0U) {
                wait_rem_--;
                if (wait_rem_ > 0U) {
                    return;
                }
            }
            drain_immediate_cmds();
            if (has_script_ && wait_rem_ == 0U && click_phase_ == 0 &&
                cmd_idx_ >= cmds_.size()) {
                request_exit(0);
            }
            return;
        }

        /* Non-tick events: process immediate commands first if not waiting. */
        if (wait_rem_ == 0U && click_phase_ == 0) {
            drain_immediate_cmds();
        }

        if (evt == HostEvent::KbHit || evt == HostEvent::GetKey) {
            if (evt == HostEvent::GetKey && !has_script_) {
                request_exit(1);
            }
            /* On blocking getkey() (e.g. GAME.CFG prompt), skip remaining wait
             * ticks so blocking prompts never stall if a wait preceded them. */
            if (evt == HostEvent::GetKey && wait_rem_ > 0U) {
                input_.advance_ticks(wait_rem_);
                wait_rem_ = 0U;
                drain_immediate_cmds();
            }
            if (wait_rem_ == 0U && click_phase_ == 0 && cmd_idx_ < cmds_.size() &&
                cmds_[cmd_idx_].kind == ScriptCmdKind::Key) {
                if (evt == HostEvent::GetKey || !key_delivered_this_tick_) {
                    input_.push_key(cmds_[cmd_idx_].key);
                    cmd_idx_++;
                    key_delivered_this_tick_ = true;
                }
                return;
            }
            if (evt == HostEvent::GetKey && has_script_ && cmd_idx_ >= cmds_.size()) {
                request_exit(0);
            }
            return;
        }

        if (evt == HostEvent::MousePoll) {
            if (click_phase_ == 1) {
                /* Second poll: press button at target coords */
                const ScriptCmd &c = cmds_[cmd_idx_];
                input_.set_mouse(c.x, c.y, c.buttons);
                click_phase_ = 2;
                return;
            }
            if (click_phase_ == 2) {
                /* Third poll: release button and advance past click cmd */
                const ScriptCmd &c = cmds_[cmd_idx_];
                input_.set_mouse(c.x, c.y, 0U);
                click_phase_ = 0;
                cmd_idx_++;
                return;
            }
            if (wait_rem_ == 0U && cmd_idx_ < cmds_.size() &&
                cmds_[cmd_idx_].kind == ScriptCmdKind::Click) {
                /* First poll: move cursor to target with buttons released */
                const ScriptCmd &c = cmds_[cmd_idx_];
                input_.set_mouse(c.x, c.y, 0U);
                click_phase_ = 1;
                return;
            }
            if (has_script_ && wait_rem_ == 0U && click_phase_ == 0 &&
                cmd_idx_ >= cmds_.size()) {
                request_exit(0);
            }
        }
    }

private:
    bool push_cmd(ScriptCmd cmd)
    {
        if (cmds_.size() >= kMaxScriptCmds) {
            std::fprintf(stderr, "host_driver: script exceeds %u commands\n",
                         (unsigned)kMaxScriptCmds);
            return false;
        }
        cmds_.push_back(std::move(cmd));
        return true;
    }

    bool load_script(const char *path)
    {
        FILE *fp = std::fopen(path, "r");
        char line[512];
        int lineno = 0;

        if (fp == nullptr) {
            std::fprintf(stderr, "host_driver: cannot open script '%s'\n", path);
            return false;
        }

        while (std::fgets(line, (int)sizeof(line), fp) != nullptr) {
            char *p = line;
            char *hash;
            char cmd_tok[64];
            char arg1[128];
            char arg2[128];
            char arg3[128];
            int ntok;

            lineno++;
            hash = std::strchr(p, '#');
            if (hash != nullptr) {
                *hash = '\0';
            }
            while (*p != '\0' && std::isspace((unsigned char)*p)) {
                p++;
            }
            if (*p == '\0') {
                continue;
            }

            /* Special handling for `type <text>` to preserve spaces inside text */
            if (std::strncmp(p, "type ", 5) == 0 || std::strncmp(p, "type\t", 5) == 0) {
                char *t = p + 5;
                while (*t == ' ' || *t == '\t') {
                    t++;
                }
                size_t len = std::strlen(t);
                while (len > 0 && (t[len - 1] == '\n' || t[len - 1] == '\r')) {
                    t[--len] = '\0';
                }
                for (size_t i = 0; i < len; i++) {
                    u8 ch = (u8)t[i];
                    u8 sc = ascii_to_at_scancode(ch);
                    ScriptCmd cmd;
                    cmd.kind = ScriptCmdKind::Key;
                    cmd.key = (u16)(((u16)sc << 8) | (u16)ch);
                    if (!push_cmd(std::move(cmd))) {
                        std::fclose(fp);
                        return false;
                    }
                }
                continue;
            }

            cmd_tok[0] = arg1[0] = arg2[0] = arg3[0] = '\0';
            ntok = std::sscanf(p, "%63s %127s %127s %127s", cmd_tok, arg1, arg2, arg3);
            if (ntok < 1) {
                continue;
            }

            ScriptCmd cmd;
            if (ci_eq(cmd_tok, "wait") || ci_eq(cmd_tok, "tick")) {
                long n = (ntok >= 2) ? std::strtol(arg1, nullptr, 0) : 1L;
                if (n < 1L) {
                    n = 1L;
                }
                cmd.kind = ScriptCmdKind::Wait;
                cmd.ticks = (u32)n;
            } else if (ci_eq(cmd_tok, "key")) {
                u16 k = 0;
                if (ntok < 2 || !parse_key_spec(arg1, k)) {
                    std::fprintf(stderr, "host_driver: %s:%d: invalid key '%s'\n",
                                 path, lineno, arg1);
                    std::fclose(fp);
                    return false;
                }
                cmd.kind = ScriptCmdKind::Key;
                cmd.key = k;
            } else if (ci_eq(cmd_tok, "mouse")) {
                if (ntok < 3) {
                    std::fprintf(stderr, "host_driver: %s:%d: mouse requires x y [buttons]\n",
                                 path, lineno);
                    std::fclose(fp);
                    return false;
                }
                cmd.kind = ScriptCmdKind::Mouse;
                cmd.x = (i16)std::strtol(arg1, nullptr, 0);
                cmd.y = (i16)std::strtol(arg2, nullptr, 0);
                cmd.buttons = (ntok >= 4) ? (u16)(std::strtoul(arg3, nullptr, 0) & 7UL) : 0U;
            } else if (ci_eq(cmd_tok, "click")) {
                if (ntok < 3) {
                    std::fprintf(stderr, "host_driver: %s:%d: click requires x y [left|right]\n",
                                 path, lineno);
                    std::fclose(fp);
                    return false;
                }
                cmd.kind = ScriptCmdKind::Click;
                cmd.x = (i16)std::strtol(arg1, nullptr, 0);
                cmd.y = (i16)std::strtol(arg2, nullptr, 0);
                if (ntok >= 4 && ci_eq(arg3, "right")) {
                    cmd.buttons = 2U;
                } else {
                    cmd.buttons = 1U;
                }
            } else if (ci_eq(cmd_tok, "dump")) {
                if (ntok < 2) {
                    std::fprintf(stderr, "host_driver: %s:%d: dump requires a snapshot name\n",
                                 path, lineno);
                    std::fclose(fp);
                    return false;
                }
                cmd.kind = ScriptCmdKind::Dump;
                cmd.name = arg1;
            } else if (ci_eq(cmd_tok, "dump_ppm")) {
                if (ntok < 2) {
                    std::fprintf(stderr, "host_driver: %s:%d: dump_ppm requires a snapshot name\n",
                                 path, lineno);
                    std::fclose(fp);
                    return false;
                }
                cmd.kind = ScriptCmdKind::DumpPpm;
                cmd.name = arg1;
            } else if (ci_eq(cmd_tok, "quit") || ci_eq(cmd_tok, "exit")) {
                cmd.kind = ScriptCmdKind::Quit;
            } else {
                std::fprintf(stderr, "host_driver: %s:%d: unknown command '%s'\n",
                             path, lineno, cmd_tok);
                std::fclose(fp);
                return false;
            }

            if (!push_cmd(std::move(cmd))) {
                std::fclose(fp);
                return false;
            }
        }

        std::fclose(fp);
        has_script_ = true;
        return true;
    }

    [[noreturn]] void request_exit(int code)
    {
        input_.set_hook(nullptr);
        throw DriverExit{ code };
    }

    void do_dump(const std::string &name)
    {
        std::string vga_path = dump_dir_ + "/" + name + ".vga";
        std::string pal_path = dump_dir_ + "/" + name + ".pal";
        if (!video_.dump_frame(vga_path.c_str(), pal_path.c_str())) {
            std::fprintf(stderr, "host_driver: failed to write snapshot '%s' in '%s'\n",
                         name.c_str(), dump_dir_.c_str());
            request_exit(1);
        }
    }

    void do_dump_ppm(const std::string &name)
    {
        std::string ppm_path = dump_dir_ + "/" + name + ".ppm";
        if (!video_.dump_ppm(ppm_path.c_str())) {
            std::fprintf(stderr, "host_driver: failed to write PPM snapshot '%s' in '%s'\n",
                         name.c_str(), dump_dir_.c_str());
            request_exit(1);
        }
    }

    /* Execute any immediate non-blocking commands (mouse, dump, dump_ppm, quit) at cmd_idx_. */
    void drain_immediate_cmds()
    {
        while (wait_rem_ == 0U && click_phase_ == 0 && cmd_idx_ < cmds_.size()) {
            const ScriptCmd &c = cmds_[cmd_idx_];
            if (c.kind == ScriptCmdKind::Mouse) {
                input_.set_mouse(c.x, c.y, c.buttons);
                cmd_idx_++;
            } else if (c.kind == ScriptCmdKind::Dump) {
                do_dump(c.name);
                cmd_idx_++;
            } else if (c.kind == ScriptCmdKind::DumpPpm) {
                do_dump_ppm(c.name);
                cmd_idx_++;
            } else if (c.kind == ScriptCmdKind::Quit) {
                cmd_idx_++;
                request_exit(0);
            } else if (c.kind == ScriptCmdKind::Wait) {
                wait_rem_ = c.ticks;
                cmd_idx_++;
                break;
            } else {
                break;
            }
        }
    }

    HostVideo              video_;
    HostInput              input_;
    HostFileSystem         fs_;
    NullAudio              audio_;
    Platform               plat_;
    const GameApp         *active_app_              = nullptr;

    std::vector<ScriptCmd> cmds_;
    size_t                 cmd_idx_                 = 0U;
    u32                    wait_rem_                = 0U;
    u32                    total_ticks_             = 0U;
    u32                    max_ticks_               = 100000U;
    u32                    subtick_                 = 0U;
    u32                    anim_tick_polls_         = 0U;
    int                    click_phase_             = 0; /* 0 = idle, 1 = pressed, 2 = release pending */
    bool                   key_delivered_this_tick_ = true; /* suppress kbhit() flush before first tick */
    bool                   has_script_              = false;
    std::string            dump_dir_                = ".";
};

} // namespace stronghold

int main(int argc, char **argv)
{
    auto driver = std::make_unique<stronghold::HostDriver>();
    return driver->run(argc, argv);
}
