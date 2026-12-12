/*
 * app_boot.cpp: Application bootstrap, config loader, directory setup, manual
 *               copy-protection dialog, session temp cleanup, and demo save loader.
 */
#include <cctype>
#include <cstdio>
#include <cstring>

#include "strong.hpp"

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
char *app_replace_fname(GameApp &app, char *path, const char *fname)
{
    char *buf = app.engine.config_mut().tmp_path_buf.data();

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
char *app_strip_slash(char *path)
{
    i16 len = static_cast<i16>(std::strlen(path));

    if (len > 3 && (path[len - 1] == '\\' || path[len - 1] == '/')) {
        path[len - 1] = '\0';
    }
    return path;
}

/* Ensure path ends with a trailing backslash */
char *app_add_slash(char *path)
{
    i16 len = static_cast<i16>(std::strlen(path));

    if (len == 0 || (path[len - 1] != '\\' && path[len - 1] != '/')) {
        path[len]     = '\\';
        path[len + 1] = '\0';
    }
    return path;
}

/* Portable no-op cleanup hook (CWD is managed by host/DOS launch environment) */
void app_cleanup(char *path)
{
    (void)path;
}

/* Record launch CWD and build strong.sav\ path */
void app_setup_dirs(GameApp &app)
{
    if (app.plat.fs.getcwd(app.engine.config_mut().sav_path.data(), static_cast<u32>(app.engine.config_mut().sav_path.size())) &&
        std::strlen(app.engine.config_mut().sav_path.data()) + 13U < app.engine.config_mut().sav_dir.size()) {
        std::strcpy(app.engine.config_mut().sav_dir.data(), app.engine.config_mut().sav_path.data());
        app_add_slash(app.engine.config_mut().sav_dir.data());
        std::strcat(app.engine.config_mut().sav_dir.data(), "strong.sav\\");
    } else {
        app.engine.config_mut().sav_path[0] = '\0';
        std::strcpy(app.engine.config_mut().sav_dir.data(), "strong.sav\\");
    }
}

/* Default mouse enabled flag */
void app_enable_mouse(GameApp &app)
{
    app.cursor.active = 1;
}

/* Read and validate <sav_dir>game.cfg (rewrite if mouse line missing) */
void app_load_config(GameApp &app)
{
    char path[128];
    u8 crlf[2] = { '\r', '\n' };
    char rewrite = 0;
    char ch, mouse_ch;

    struct ScopedCfgFd {
        IFileSystem &fs;
        int          fd = -1;
        ~ScopedCfgFd()
        {
            if (fd >= 0) {
                fs.close(fd);
            }
        }
        void close()
        {
            if (fd >= 0) {
                fs.close(fd);
                fd = -1;
            }
        }
    };

    ScopedCfgFd cfg_fd{ app.plat.fs, app.plat.fs.open_read(AssetStore::sprintf(path, "%sgame.cfg", app.engine.config_mut().sav_dir.data())) };
    if (cfg_fd.fd < 0) {
        std::strcpy(app.engine.config_mut().sav_dir.data(), "strong.sav\\");
        cfg_fd.fd = app.plat.fs.open_read(AssetStore::sprintf(path, "%sgame.cfg", app.engine.config_mut().sav_dir.data()));
    }
    if (cfg_fd.fd < 0) {
        app.fatal_error(0x80);
    }

    /* Line 1: DIGPAK sound card ('1'..'9', 'A'..'B') */
    ch = cfg_read_char(app, cfg_fd.fd);
    if (ch == '\0') app.fatal_error(0x80);
    if ((ch >= '1' && ch <= '9') || (ch >= 'A' && ch <= 'B')) {
        app.hud.cfg_dig_char = ch;
    } else if (ch >= 'a' && ch <= 'b') {
        app.hud.cfg_dig_char = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    } else {
        app.fatal_error(0x80);
    }

    /* Line 2: MIDPAK music card ('1'..'9', 'A'..'B') */
    ch = cfg_read_char(app, cfg_fd.fd);
    if (ch == '\0') app.fatal_error(0x80);
    if ((ch >= '1' && ch <= '9') || (ch >= 'A' && ch <= 'B')) {
        app.hud.cfg_midi_char = ch;
    } else if (ch >= 'a' && ch <= 'b') {
        app.hud.cfg_midi_char = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    } else {
        app.fatal_error(0x80);
    }

    /* Line 3: IRQ hex digit ('0'..'9', 'A'..'F') */
    ch = cfg_read_char(app, cfg_fd.fd);
    if (ch == '\0') app.fatal_error(0x80);
    if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F')) {
        app.hud.cfg_irq_char = ch;
    } else {
        app.fatal_error(0x80);
    }

    /* Line 4: Mouse ('1' = enabled, '2' = disabled) */
    mouse_ch = cfg_read_char(app, cfg_fd.fd);
    if (mouse_ch < '1' || mouse_ch > '2') {
        app_enable_mouse(app);
        rewrite = 1;
        mouse_ch = (app.cursor.active != 0) ? '1' : '2';
    } else if (mouse_ch == '1') {
        app.cursor.active = 1;
    } else {
        app.cursor.active = 0;
    }
    cfg_fd.close();

    if (rewrite != 0) {
        int fd = app.plat.fs.open_write(AssetStore::sprintf(path, "%sgame.cfg", app.engine.config_mut().sav_dir.data()));
        if (fd < 0) {
            app.fatal_error(0x83);
        }
        u8 err  = static_cast<u8>(app.plat.fs.write(fd, &app.hud.cfg_dig_char, 1) != 1);
        err    |= static_cast<u8>(app.plat.fs.write(fd, crlf, 2) != 2);
        err    |= static_cast<u8>(app.plat.fs.write(fd, &app.hud.cfg_midi_char, 1) != 1);
        err    |= static_cast<u8>(app.plat.fs.write(fd, crlf, 2) != 2);
        err    |= static_cast<u8>(app.plat.fs.write(fd, &app.hud.cfg_irq_char, 1) != 1);
        err    |= static_cast<u8>(app.plat.fs.write(fd, crlf, 2) != 2);
        err    |= static_cast<u8>(app.plat.fs.write(fd, &mouse_ch, 1) != 1);
        err    |= static_cast<u8>(app.plat.fs.write(fd, crlf, 2) != 2);
        app.plat.fs.close(fd);
        if (err != 0) {
            app.fatal_error(0x80);
        }
    }
}

/* Allocate core world/map/unit tables and build projection tables */
void world_alloc(GameApp &app)
{
    app.engine.world_mut().alloc();
    world_build_proj_tables(app);
    app.hud.bottom_bar_mode = 0xFF;
}

/* Free per-session dynamic allocations and temp string ring */
void world_free_temp_buffers(GameApp &app)
{
    app.engine.world_mut().reset_session();
    app.engine.config_mut().capitalize_buf[0] = '\0';
    app.engine.flush_temp_strings();
    app.events.on_session_reset();
}

/* Runtime bootstrap of VGA palette, 3 bitmap fonts & 4 mouse cursors */
void assets_init_gfx(GameApp &app)
{
    assets_init_fonts_and_pal(app.assets, app.hud, app.plat.video, app.engine.world_mut(), app.engine.config_mut());

    u8 *fb_buf = static_cast<u8 *>(app.assets.alloc(0xFA0FUL));
    for (i16 i = 0; i < 4; i++) {
        gfx_fill_rect(0, 0, 17, 17, 0, fb_buf);
        sprite_blit_rle(app.assets, app.assets.cursor_entries[i], 0, fb_buf);
        assets_unload_entry(app.assets, app.assets.cursor_entries[i]);
        app.cursor.save_under(fb_buf, 0, 0);
        app.cursor.set_sprite_copy(static_cast<size_t>(i), app.cursor.save_buf.data());
    }
    app.assets.free(fb_buf);
}

/* Full system initialization called from GameApp::run() */
void app_init(GameApp &app)
{
    cfg_detect_env(app);
    app_setup_dirs(app);
    app_load_config(app);
    app.engine.rng().seed(app.plat.input.ticks());
    (void)app.assets.alloc(0xFA0FUL);

    if (std::strcmp(app.hud.argv1, "debug") == 0) {
        app.hud.anim_enabled = 1;
    }
    if (std::strcmp(app.hud.argv1, "grab") == 0) {
        app.hud.anim_enabled = 1;
        manifest_init_dat(app, 1);
        app.assets.init_files();
    } else {
        app.assets.init_files();
        manifest_init_dat(app, 0);
    }

    app.audio.set_sfx_enabled(1U);
    app.audio.set_music_enabled(1U);
    app.assets.set_dat_fd(app.assets.open_file(0));
    app.audio.init_dig(app.hud.audio_config());
    app.audio.init_midi(app.hud.audio_config());
    sprite_init_noise(app);
    app.cursor.init();
    app.plat.video.set_mode(0x13);
    world_build_remap_lut(app);
    assets_init_gfx(app);
    world_alloc(app);
    app.assets.flush_temp_strings();
    app.play_music(0x53, 0);
}

/* Loads the built-in "First City" tutorial save from STRONG.DAT into GameEngine. */
u8 save_load_demo_world(GameApp &app)
{
    if (app.assets.demo_save_entry == nullptr) {
        return 0;
    }
    const u8 *data = static_cast<const u8 *>(app.assets.load(app.assets.demo_save_entry));
    if (data == nullptr) {
        return 0;
    }
    return save_load_from_buffer(app.engine, data, static_cast<size_t>(app.assets.demo_save_entry->size));
}

/* Original manual word lookup check */
void app_check_manual(GameApp &app)
{
    struct ScopedAssetStr {
        AssetStore &assets;
        char       *ptr = nullptr;

        ScopedAssetStr(AssetStore &a, char *p) noexcept : assets(a), ptr(p) {}
        ScopedAssetStr(const ScopedAssetStr &)            = delete;
        ScopedAssetStr &operator=(const ScopedAssetStr &) = delete;

        ~ScopedAssetStr()
        {
            if (ptr != nullptr) {
                assets.free(ptr);
            }
        }
    };

    char msg[80];

    if (app.hud.cp_passed != 0) {
        return;
    }

    u8 idx = static_cast<u8>(app.engine.rand_range(25));
    for (u8 tries = 0; tries <= 3; tries++) {
        dialog_clear(app);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x0C;
        font_draw_line(app, "Stronghold copy protection.", app.assets.font, 0xDE, 8);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x2F;
        font_draw_line(app,
            AssetStore::sprintf(msg, "Turn to page #%d of the manual.", static_cast<int>(HudState::kCpPages[idx])),
            app.assets.font, 0xDE, 8);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x43;
        font_draw_line(app,
            AssetStore::sprintf(msg, "Including titles, count to line #%d.", static_cast<int>(HudState::kCpLines[idx])),
            app.assets.font, 0xDE, 8);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x57;
        font_draw_line(app, "Enter the first word.", app.assets.font, 0xDE, 8);

        char *hint = static_cast<char *>(app.assets.alloc(2UL));
        hint[0] = HudState::kCpWords[idx][0];
        hint[1] = '\0';

        ScopedAssetStr input{ app.assets, dialog_prompt_text(app, nullptr, 6, hint) };
        app_normalize_answer(input.ptr);

        if (app.hud.dialog_cancelled != 0) {
            if (app.engine.world_mut().game_in_progress != 0) {
                save_write_slot(app.engine, 0);
            }
            app.fatal_error(0);
        }

        if (input.ptr != nullptr && ascii_stricmp(input.ptr, HudState::kCpWords[idx]) == 0) {
            dialog_clear(app);
            app.hud.cp_passed = 1;
            return;
        }
    }

    if (app.engine.world_mut().game_in_progress != 0) {
        save_write_slot(app.engine, 0);
    }
    app.fatal_error(0);
}

} // namespace stronghold
