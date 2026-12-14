/*
 * app_boot.cpp: AppBootstrap — application bootstrap, config loader, directory
 *               setup, manual copy-protection dialog, session temp cleanup,
 *               and demo save loader.
 */
#include <cctype>
#include <cstdio>
#include <cstring>

#include "app_bootstrap.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "scope_guard.hpp"
#include "ui_controller.hpp"

namespace stronghold {

namespace {

int ascii_stricmp(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        int ca = std::tolower(static_cast<unsigned char>(*a));
        int cb = std::tolower(static_cast<unsigned char>(*b));
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return std::tolower(static_cast<unsigned char>(*a)) -
           std::tolower(static_cast<unsigned char>(*b));
}

} // namespace

/* Copy path into EngineConfig::tmp_path_buf, replace filename component with fname */
char *AppBootstrap::replace_fname(char *path, const char *fname)
{
    char *buf = ui_.engine().config_mut().tmp_path_buf.data();

    std::strcpy(buf, path);
    i16 len = static_cast<i16>(std::strlen(buf));
    while (len > 0 && buf[len - 1] != '\\' && buf[len - 1] != '/') {
        len--;
    }
    buf[len] = '\0';
    std::strcat(buf, fname);
    return buf;
}

/* Strip trailing slash if path length > 3 (preserve "C:\") */
char *AppBootstrap::strip_slash(char *path)
{
    i16 len = static_cast<i16>(std::strlen(path));

    if (len > 3 && (path[len - 1] == '\\' || path[len - 1] == '/')) {
        path[len - 1] = '\0';
    }
    return path;
}

/* Ensure path ends with a trailing backslash */
char *AppBootstrap::add_slash(char *path)
{
    i16 len = static_cast<i16>(std::strlen(path));

    if (len == 0 || (path[len - 1] != '\\' && path[len - 1] != '/')) {
        path[len]     = '\\';
        path[len + 1] = '\0';
    }
    return path;
}

/* Portable no-op cleanup hook (CWD is managed by host/DOS launch environment) */
void AppBootstrap::cleanup(char *path)
{
    (void)path;
}

/* Record launch CWD and build strong.sav\ path */
void AppBootstrap::setup_dirs()
{
    EngineConfig &cfg = ui_.engine().config_mut();
    if (ui_.plat().fs.getcwd(cfg.sav_path.data(), static_cast<u32>(cfg.sav_path.size())) &&
        std::strlen(cfg.sav_path.data()) + 13U < cfg.sav_dir.size()) {
        std::strcpy(cfg.sav_dir.data(), cfg.sav_path.data());
        add_slash(cfg.sav_dir.data());
        std::strcat(cfg.sav_dir.data(), "strong.sav\\");
    } else {
        cfg.sav_path[0] = '\0';
        std::strcpy(cfg.sav_dir.data(), "strong.sav\\");
    }
}

/* Default mouse enabled flag */
void AppBootstrap::enable_mouse()
{
    ui_.cursor().active = 1;
}

/* Read and validate <sav_dir>game.cfg (rewrite if mouse line missing) */
void AppBootstrap::load_config()
{
    char path[128];
    u8 crlf[2] = { '\r', '\n' };
    char rewrite = 0;
    char ch, mouse_ch;
    EngineConfig &ecfg = ui_.engine().config_mut();
    ConfigManager &cfg = ui_.config();

    int cfg_fd = ui_.plat().fs.open_read(AssetStore::sprintf(path, "%sgame.cfg", ecfg.sav_dir.data()));
    auto close_cfg = make_scope_exit([this, &cfg_fd]() noexcept {
        if (cfg_fd >= 0) {
            ui_.plat().fs.close(cfg_fd);
            cfg_fd = -1;
        }
    });
    if (cfg_fd < 0) {
        std::strcpy(ecfg.sav_dir.data(), "strong.sav\\");
        cfg_fd = ui_.plat().fs.open_read(AssetStore::sprintf(path, "%sgame.cfg", ecfg.sav_dir.data()));
    }
    if (cfg_fd < 0) {
        ui_.fatal_error(0x80);
    }

    /* Line 1: DIGPAK sound card ('1'..'9', 'A'..'B') */
    ch = cfg.read_char(cfg_fd);
    if (ch == '\0') ui_.fatal_error(0x80);
    if ((ch >= '1' && ch <= '9') || (ch >= 'A' && ch <= 'B')) {
        cfg.cfg_dig_char = ch;
    } else if (ch >= 'a' && ch <= 'b') {
        cfg.cfg_dig_char = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    } else {
        ui_.fatal_error(0x80);
    }

    /* Line 2: MIDPAK music card ('1'..'9', 'A'..'B') */
    ch = cfg.read_char(cfg_fd);
    if (ch == '\0') ui_.fatal_error(0x80);
    if ((ch >= '1' && ch <= '9') || (ch >= 'A' && ch <= 'B')) {
        cfg.cfg_midi_char = ch;
    } else if (ch >= 'a' && ch <= 'b') {
        cfg.cfg_midi_char = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    } else {
        ui_.fatal_error(0x80);
    }

    /* Line 3: IRQ hex digit ('0'..'9', 'A'..'F') */
    ch = cfg.read_char(cfg_fd);
    if (ch == '\0') ui_.fatal_error(0x80);
    if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F')) {
        cfg.cfg_irq_char = ch;
    } else {
        ui_.fatal_error(0x80);
    }

    /* Line 4: Mouse ('1' = enabled, '2' = disabled) */
    mouse_ch = cfg.read_char(cfg_fd);
    if (mouse_ch < '1' || mouse_ch > '2') {
        enable_mouse();
        rewrite = 1;
        mouse_ch = (ui_.cursor().active != 0) ? '1' : '2';
    } else if (mouse_ch == '1') {
        ui_.cursor().active = 1;
    } else {
        ui_.cursor().active = 0;
    }
    ui_.plat().fs.close(cfg_fd);
    cfg_fd = -1;
    close_cfg.release();

    if (rewrite != 0) {
        int fd = ui_.plat().fs.open_write(AssetStore::sprintf(path, "%sgame.cfg", ecfg.sav_dir.data()));
        if (fd < 0) {
            ui_.fatal_error(0x83);
        }
        u8 err  = static_cast<u8>(ui_.plat().fs.write(fd, &cfg.cfg_dig_char, 1) != 1);
        err    |= static_cast<u8>(ui_.plat().fs.write(fd, crlf, 2) != 2);
        err    |= static_cast<u8>(ui_.plat().fs.write(fd, &cfg.cfg_midi_char, 1) != 1);
        err    |= static_cast<u8>(ui_.plat().fs.write(fd, crlf, 2) != 2);
        err    |= static_cast<u8>(ui_.plat().fs.write(fd, &cfg.cfg_irq_char, 1) != 1);
        err    |= static_cast<u8>(ui_.plat().fs.write(fd, crlf, 2) != 2);
        err    |= static_cast<u8>(ui_.plat().fs.write(fd, &mouse_ch, 1) != 1);
        err    |= static_cast<u8>(ui_.plat().fs.write(fd, crlf, 2) != 2);
        ui_.plat().fs.close(fd);
        if (err != 0) {
            ui_.fatal_error(0x80);
        }
    }
}

/* Allocate core world/map/unit tables and build projection tables */
void AppBootstrap::alloc_world()
{
    ui_.engine().world_mut().alloc();
    ui_.renderer().terrain3d().build_proj_tables();
    ui_.hud().bottom_bar_mode = 0xFF;
}

/* Free per-session dynamic allocations and temp string ring */
void AppBootstrap::free_temp_buffers()
{
    ui_.engine().world_mut().reset_session();
    ui_.engine().config_mut().capitalize_buf[0] = '\0';
    ui_.engine().flush_temp_strings();
    ui_.reset_session_buffers();
}

/* Runtime bootstrap of VGA palette, 3 bitmap fonts & 4 mouse cursors */
void AppBootstrap::init_gfx_ui()
{
    ui_.renderer().packer().init_gfx();

    auto fb_buf = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
    for (i16 i = 0; i < 4; i++) {
        gfx_fill_rect(0, 0, 17, 17, 0, fb_buf.get());
        ui_.renderer().blitter().blit_rle(ui_.assets().cursor_entries[i], 0, fb_buf.get());
        ui_.renderer().packer().unload_entry(ui_.assets().cursor_entries[i]);
        ui_.cursor().save_under(fb_buf.get(), 0, 0);
        ui_.cursor().set_sprite_copy(static_cast<size_t>(i), ui_.cursor().save_buf.data());
    }
}

/* Full system initialization called from UiController::run() */
void AppBootstrap::init()
{
    ui_.config().detect_env();
    setup_dirs();
    load_config();
    ui_.engine().rng().seed(ui_.plat().input.ticks());
    (void)ui_.assets().alloc(0xFA0FUL);

    if (std::strcmp(argv1, "debug") == 0) {
        ui_.hud_input().anim_enabled = 1;
    }
    if (std::strcmp(argv1, "grab") == 0) {
        ui_.hud_input().anim_enabled = 1;
        ui_.renderer().packer().init_dat(1);
        ui_.assets().init_files();
    } else {
        ui_.assets().init_files();
        ui_.renderer().packer().init_dat(0);
    }

    ui_.audio().set_sfx_enabled(1U);
    ui_.audio().set_music_enabled(1U);
    ui_.assets().set_dat_fd(ui_.assets().open_file(0));
    const AudioConfig acfg = ui_.config().audio_config();
    ui_.audio().init_dig(acfg);
    ui_.audio().init_midi(acfg);
    ui_.renderer().init_noise();
    ui_.cursor().init();
    ui_.plat().video.set_mode(0x13);
    ui_.plat().input.mouse_reapply_bounds();
    ui_.cursor().load_rgba_overrides(ui_.plat().fs);
    ui_.renderer().terrain3d().build_remap_lut();
    init_gfx_ui();
    alloc_world();
    ui_.assets().flush_temp_strings();
    ui_.play_music(0x53, 0);
}

/* Loads the built-in "First City" tutorial save from STRONG.DAT into GameEngine. */
u8 AppBootstrap::load_demo_world()
{
    if (ui_.assets().demo_save_entry == nullptr) {
        return 0;
    }
    const u8 *data = static_cast<const u8 *>(ui_.assets().load(ui_.assets().demo_save_entry));
    if (data == nullptr) {
        return 0;
    }
    return ui_.engine().saves().load_from_buffer(data, static_cast<size_t>(ui_.assets().demo_save_entry->size));
}

/* Original manual word lookup check */
void AppBootstrap::check_manual()
{
    char msg[80];

    if (cp_passed != 0) {
        return;
    }

    u8 idx = static_cast<u8>(ui_.engine().rand_range(25));
    for (u8 tries = 0; tries <= 3; tries++) {
        ui_.dialogs().clear();

        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = 0x0C;
        ui_.renderer().font().draw_line("Stronghold copy protection.", ui_.assets().font, 0xDE, 8);

        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = 0x2F;
        ui_.renderer().font().draw_line(
            AssetStore::sprintf(msg, "Turn to page #%d of the manual.", static_cast<int>(HudState::kCpPages[idx])),
            ui_.assets().font, 0xDE, 8);

        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = 0x43;
        ui_.renderer().font().draw_line(
            AssetStore::sprintf(msg, "Including titles, count to line #%d.", static_cast<int>(HudState::kCpLines[idx])),
            ui_.assets().font, 0xDE, 8);

        ui_.hud().text_x = 0x16;
        ui_.hud().text_y = 0x57;
        ui_.renderer().font().draw_line("Enter the first word.", ui_.assets().font, 0xDE, 8);

        char *hint = static_cast<char *>(ui_.assets().alloc(2UL));
        hint[0] = HudState::kCpWords[idx][0];
        hint[1] = '\0';

        ScopedAssetPtr<char> input{ ui_.assets(), ui_.dialogs().prompt_text(nullptr, 6, hint) };
        WorldGenerator::normalize_answer(input.get());

        if (ui_.dialogs().dialog_cancelled != 0) {
            if (ui_.engine().world_mut().game_in_progress != 0) {
                ui_.engine().saves().write_slot(0);
            }
            ui_.fatal_error(0);
        }

        if (input && ascii_stricmp(input.get(), HudState::kCpWords[idx]) == 0) {
            ui_.dialogs().clear();
            cp_passed = 1;
            return;
        }
    }

    if (ui_.engine().world_mut().game_in_progress != 0) {
        ui_.engine().saves().write_slot(0);
    }
    ui_.fatal_error(0);
}

} // namespace stronghold
