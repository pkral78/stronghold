/*
 * native_main.cpp: Native desktop SDL2 composition root for macOS, Windows,
 *                  and Linux — portable-first STRONG.DAT discovery, friendly
 *                  missing-asset dialog, bundled custom TGA lookup, and clean
 *                  GameApp lifecycle.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <SDL.h>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "game_app.hpp"
#include "plat_sdl2.hpp"

namespace fs = std::filesystem;

namespace {

void add_unique_dir(std::vector<fs::path> &dirs, const fs::path &p)
{
    if (p.empty()) {
        return;
    }
    std::error_code ec;
    fs::path norm = fs::weakly_canonical(p, ec);
    if (ec) {
        norm = p;
    }
    for (const fs::path &existing : dirs) {
        if (existing == norm) {
            return;
        }
    }
    dirs.push_back(norm);
}

bool should_show_startup_dialog(bool headless_smoke) noexcept
{
    if (headless_smoke) {
        return false;
    }
#ifdef _WIN32
    /* On Windows, double-clicking stronghold.exe opens a transient console that closes
     * immediately on exit, so always show the Win32 MessageBox. */
    return true;
#else
    /* On macOS/Linux, when run interactively from a terminal (stderr is a TTY),
     * the formatted error is already visible on stderr — do not block the terminal
     * on a modal NSAlert/X11 dialog that may open behind the terminal window.
     * When launched via Finder (Stronghold.app) or a desktop launcher, stderr is
     * not a TTY, so show the GUI error dialog. */
    return ::isatty(STDERR_FILENO) == 0;
#endif
}

void print_usage(const char *argv0)
{
    std::printf(
        "Usage: %s [options]\n"
        "  --data-dir <dir>        Directory containing STRONG.DAT (optional)\n"
        "  -classic                Start in 1993 8-bit classic mode\n"
        "  --fullscreen            Start in fullscreen mode (toggle anytime with Alt+Enter)\n"
        "  --windowed              Start in windowed mode (default)\n"
        "  --no-audio              Start with audio disabled\n"
        "  --headless-smoke <N>    Run headlessly for N 18.2 Hz ticks and exit 0 (CI smoke test)\n"
        "  --help                  Show this help\n",
        (argv0 != nullptr && argv0[0] != '\0') ? argv0 : "stronghold");
}

} // namespace

int main(int argc, char **argv)
{
    fs::path cli_data_dir;
    bool start_fullscreen = false;
    bool no_audio         = false;
    bool headless_smoke   = false;
    stronghold::u32 smoke_ticks = 0U;

    std::vector<char *> game_argv;
    game_argv.push_back((argc >= 1 && argv[0] != nullptr) ? argv[0] : const_cast<char *>("stronghold"));

    for (int i = 1; i < argc; i++) {
        if (argv[i] == nullptr) {
            continue;
        }
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        if (std::strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) {
            cli_data_dir = fs::path(argv[++i]);
        } else if (std::strcmp(argv[i], "--fullscreen") == 0) {
            start_fullscreen = true;
        } else if (std::strcmp(argv[i], "--windowed") == 0) {
            start_fullscreen = false;
        } else if (std::strcmp(argv[i], "--no-audio") == 0) {
            no_audio = true;
        } else if (std::strcmp(argv[i], "--headless-smoke") == 0 && i + 1 < argc) {
            headless_smoke = true;
            smoke_ticks = static_cast<stronghold::u32>(std::strtoul(argv[++i], nullptr, 10));
            if (smoke_ticks == 0U) {
                smoke_ticks = 36U;
            }
        } else {
            game_argv.push_back(argv[i]);
        }
    }

    Uint32 sdl_flags = SDL_INIT_TIMER;
    if (!headless_smoke) {
        sdl_flags |= SDL_INIT_VIDEO;
        if (!no_audio) {
            sdl_flags |= SDL_INIT_AUDIO;
        }
    } else {
        sdl_flags |= SDL_INIT_EVENTS;
    }

    /* Never swallow Ctrl+C (SIGINT) / SIGTERM when run from a terminal. */
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");

    if (SDL_Init(sdl_flags) != 0) {
        std::fprintf(stderr, "Failed to initialize SDL2: %s\n", SDL_GetError());
        return 1;
    }

    /* Resolve portable base directory (exe dir, plus macOS .app parent dir) and OS pref dir. */
    fs::path base_dir;
    if (char *raw_base = SDL_GetBasePath()) {
        base_dir = fs::path(raw_base);
        SDL_free(raw_base);
    }

    fs::path pref_dir;
    if (char *raw_pref = SDL_GetPrefPath("Stronghold", "Stronghold")) {
        pref_dir = fs::path(raw_pref);
        SDL_free(raw_pref);
    }

    fs::path bundle_parent_dir;
    fs::path bundle_resources_dir;
#ifdef __APPLE__
    /* On macOS, SDL_GetBasePath() returns Stronghold.app/Contents/Resources/ (with trailing '/').
     * Support both Contents/Resources and Contents/MacOS so Stronghold.app's parent folder
     * (where users drop STRONG.DAT) and Contents/Resources (bundled PORTRAIT/ & ANIM/) resolve cleanly. */
    if (!base_dir.empty()) {
        fs::path norm_base = base_dir.lexically_normal();
        if (!norm_base.has_filename()) {
            norm_base = norm_base.parent_path();
        }
        const std::string leaf = norm_base.filename().string();
        if ((leaf == "Resources" || leaf == "MacOS") &&
            norm_base.parent_path().filename() == "Contents") {
            const fs::path contents_dir = norm_base.parent_path();
            bundle_resources_dir = contents_dir / "Resources";
            bundle_parent_dir    = contents_dir.parent_path().parent_path();
        }
    }
#endif

    const char *env_dir_raw = std::getenv("STRONGHOLD_DATA_DIR");
    const bool explicit_data_dir = !cli_data_dir.empty() ||
                                   (env_dir_raw != nullptr && env_dir_raw[0] != '\0');

    std::vector<fs::path> data_roots;
    std::vector<fs::path> external_install_roots;
    if (!cli_data_dir.empty()) {
        add_unique_dir(data_roots, cli_data_dir);
    } else if (env_dir_raw != nullptr && env_dir_raw[0] != '\0') {
        add_unique_dir(data_roots, fs::path(env_dir_raw));
    } else {
        /* 1. Portable drop-in folder (next to Stronghold.app / stronghold executable) */
        if (!bundle_parent_dir.empty()) {
            add_unique_dir(data_roots, bundle_parent_dir);
        }
        if (!base_dir.empty()) {
            add_unique_dir(data_roots, base_dir);
        }
        /* 2. OS user-data directory */
        if (!pref_dir.empty()) {
            add_unique_dir(data_roots, pref_dir);
        }
        /* 3. Current working directory & ./original (repo dev convenience) */
        {
            std::error_code ec;
            const fs::path cwd = fs::current_path(ec);
            if (!ec) {
                add_unique_dir(data_roots, cwd);
                const fs::path orig_dir = cwd / "original";
                add_unique_dir(data_roots, orig_dir);
                add_unique_dir(external_install_roots, orig_dir);
            }
        }
        /* 4. Standard GOG & Steam installation directories */
        for (const fs::path &inst : stronghold::SdlFileSystem::standard_install_dirs()) {
            std::error_code ec;
            if (fs::is_directory(inst, ec)) {
                add_unique_dir(data_roots, inst);
                add_unique_dir(external_install_roots, inst);
            }
        }
    }

    /* Probe STRONG.DAT strictly within data_roots so explicit --data-dir never
     * silently falls back to an unrelated directory. */
    stronghold::SdlFileSystem file_sys;
    file_sys.configure(data_roots, pref_dir / "strong.sav");

    const fs::path primary_drop = explicit_data_dir
                                      ? data_roots.front()
                                      : (!bundle_parent_dir.empty()
                                             ? bundle_parent_dir
                                             : (!base_dir.empty() ? base_dir : pref_dir));

    fs::path dat_path;
    if (!file_sys.has_strong_dat(&dat_path)) {
        std::string msg =
            "Could not find STRONG.DAT.\n\n"
            "To play Stronghold (1993), please first copy STRONG.DAT from your legal "
            "GOG or Steam copy into this folder:\n\n  " +
            primary_drop.string();
        if (!explicit_data_dir && !pref_dir.empty() && pref_dir != primary_drop) {
            msg += "\n\nOr into your user data folder:\n\n  " + pref_dir.string();
        }
        if (!explicit_data_dir) {
            msg += "\n\n(Standard GOG and Steam installation folders are also checked automatically.)";
        }
        msg += "\n\nThen start Stronghold again, or launch with --data-dir <folder>.";

        std::fprintf(stderr, "ERROR: %s\n", msg.c_str());
        if (should_show_startup_dialog(headless_smoke)) {
            (void)SDL_ShowSimpleMessageBox(
                SDL_MESSAGEBOX_ERROR,
                "Stronghold (1993) — Missing STRONG.DAT",
                msg.c_str(),
                nullptr);
        }
        SDL_Quit();
        return 1;
    }

    /* Append bundled supplementary asset dirs (PORTRAIT/, ANIM/) AFTER data_roots */
    std::vector<fs::path> read_roots = data_roots;
    if (!bundle_resources_dir.empty()) {
        add_unique_dir(read_roots, bundle_resources_dir);
    }
    if (!base_dir.empty()) {
        add_unique_dir(read_roots, base_dir);
    }
    if (!explicit_data_dir) {
        std::error_code ec;
        const fs::path cwd = fs::current_path(ec);
        if (!ec) {
            add_unique_dir(read_roots, cwd);
        }
    }

    /* Choose writable save root:
     * - If STRONG.DAT was auto-detected inside an external GOG/Steam install folder,
     *   do NOT mutate that install folder — store saves next to our app (if writable)
     *   or in the OS user-data directory.
     * - Otherwise prefer portable <STRONG.DAT dir>/strong.sav when writable, else OS pref_dir. */
    const fs::path dat_dir = dat_path.parent_path();
    bool from_external_install = false;
    {
        std::error_code ec;
        const fs::path canon_dat = fs::weakly_canonical(dat_dir, ec);
        for (const fs::path &ext : external_install_roots) {
            if (canon_dat == ext) {
                from_external_install = true;
                break;
            }
        }
    }

    fs::path save_root = pref_dir / "strong.sav";
    if (from_external_install) {
        if (!primary_drop.empty() && stronghold::SdlFileSystem::is_directory_writable(primary_drop)) {
            save_root = primary_drop / "strong.sav";
        }
    } else if (!dat_dir.empty() && stronghold::SdlFileSystem::is_directory_writable(dat_dir)) {
        save_root = dat_dir / "strong.sav";
    }
    file_sys.configure(read_roots, save_root);

    stronghold::SdlWindowState win_state{};
    win_state.fullscreen      = start_fullscreen;
    win_state.headless        = headless_smoke;
    win_state.idle_sleep_ms   = headless_smoke ? 0U : 1U;
    win_state.smoke_max_ticks = smoke_ticks;
    win_state.start_ticks_ms  = SDL_GetTicks64();

    int exit_code = 0;
    {
        auto video = std::make_unique<stronghold::SdlVideo>(win_state);
        stronghold::SdlInput input(win_state, video.get());
        stronghold::SdlAudio audio;
        stronghold::Platform plat{ *video, input, file_sys, audio };
        auto app = std::make_unique<stronghold::GameApp>(plat);

        app->ui.config().skip_interactive_prompt = true;
        app->ui.config().default_audio_enabled   = (!no_audio && !headless_smoke);
        app->ui.config().force_audio_override    = true;

        try {
            exit_code = app->run(static_cast<int>(game_argv.size()), game_argv.data());
        } catch (const stronghold::GameExit &e) {
            if (e.err_code != 0) {
                exit_code = 1;
                if (!headless_smoke) {
                    char err_buf[160];
                    std::snprintf(err_buf, sizeof(err_buf),
                                  "Stronghold exited with error %d (sub_err=%u).",
                                  e.err_code,
                                  static_cast<unsigned>(app->engine.config().sub_err));
                    (void)SDL_ShowSimpleMessageBox(
                        SDL_MESSAGEBOX_ERROR,
                        "Stronghold Error",
                        err_buf,
                        win_state.window);
                }
            } else {
                exit_code = 0;
            }
        } catch (const std::exception &e) {
            std::fprintf(stderr, "Fatal error: %s\n", e.what());
            if (!headless_smoke) {
                (void)SDL_ShowSimpleMessageBox(
                    SDL_MESSAGEBOX_ERROR,
                    "Stronghold Fatal Error",
                    e.what(),
                    win_state.window);
            }
            exit_code = 1;
        }

        app.reset();
        audio.shutdown();
        video->shutdown_window();
    }

    SDL_Quit();
    return exit_code;
}
