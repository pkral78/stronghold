/*
 * world_gen.c: Startup, procedural world/terrain generator, isometric projection
 *              tables, and manual copy-protection check.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_fs.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

#define MAP_W 148 /* 0x94 */
#define MAP_H 60  /* 0x3c */

static int ascii_stricmp(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

/* Draw main screen backdrop, HUD frame, overlay and bottom bar */
void app_draw_backdrop(GameApp &app)
{
    sprite_blit_rle(app, app.assets.backdrop_sprite, 0, app.screen_fb());
    sprite_blit_rle(app, app.assets.hud_frame_sprite, 0x09AFU, app.screen_fb());
    sprite_blit(app, app.assets.hud_overlay_sprite, 0, 0, &app.hud.screen_rect, 16, 0);
    if (app.config.suppress_msgs == 0) {
        sprite_blit_rle(app, app.assets.bottom_bar_sprite, 0xC51DU, app.screen_fb());
        app.hud.bottom_bar_mode = 0;
    }
    app.plat.video.present();
}

/* Copy path into EngineConfig::tmp_path_buf, replace filename component with fname */
char *app_replace_fname(GameApp &app, char *path, const char *fname)
{
    i16 len;
    char *buf = app.config.tmp_path_buf.data();

    strcpy(buf, path);
    len = (i16)strlen(buf);
    while (len > 0 && buf[len - 1] != '\\' && buf[len - 1] != '/') {
        len--;
    }
    buf[len] = '\0';
    strcat(buf, fname);
    return buf;
}

/* Strip trailing slash if path length > 3 (preserve "C:\") */
char *app_strip_slash(char *path)
{
    i16 len = (i16)strlen(path);

    if (len > 3 && (path[len - 1] == '\\' || path[len - 1] == '/')) {
        path[len - 1] = '\0';
    }
    return path;
}

/* Ensure path ends with a trailing backslash */
char *app_add_slash(char *path)
{
    i16 len = (i16)strlen(path);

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
    if (app.plat.fs.getcwd(app.config.sav_path.data(), (u32)app.config.sav_path.size()) &&
        strlen(app.config.sav_path.data()) + 13U < app.config.sav_dir.size()) {
        strcpy(app.config.sav_dir.data(), app.config.sav_path.data());
        app_add_slash(app.config.sav_dir.data());
        strcat(app.config.sav_dir.data(), "strong.sav\\");
    } else {
        app.config.sav_path[0] = '\0';
        strcpy(app.config.sav_dir.data(), "strong.sav\\");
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
    u8 err;
    int fd;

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

    ScopedCfgFd cfg_fd{ app.plat.fs, app.plat.fs.open_read(AssetStore::sprintf(path, "%sgame.cfg", app.config.sav_dir.data())) };
    if (cfg_fd.fd < 0) {
        strcpy(app.config.sav_dir.data(), "strong.sav\\");
        cfg_fd.fd = app.plat.fs.open_read(AssetStore::sprintf(path, "%sgame.cfg", app.config.sav_dir.data()));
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
        app.hud.cfg_dig_char = (char)toupper((unsigned char)ch);
    } else {
        app.fatal_error(0x80);
    }

    /* Line 2: MIDPAK music card ('1'..'9', 'A'..'B') */
    ch = cfg_read_char(app, cfg_fd.fd);
    if (ch == '\0') app.fatal_error(0x80);
    if ((ch >= '1' && ch <= '9') || (ch >= 'A' && ch <= 'B')) {
        app.hud.cfg_midi_char = ch;
    } else if (ch >= 'a' && ch <= 'b') {
        app.hud.cfg_midi_char = (char)toupper((unsigned char)ch);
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
        fd = app.plat.fs.open_write(AssetStore::sprintf(path, "%sgame.cfg", app.config.sav_dir.data()));
        if (fd < 0) {
            app.fatal_error(0x83);
        }
        err  = (u8)(app.plat.fs.write(fd, &app.hud.cfg_dig_char, 1) != 1);
        err |= (u8)(app.plat.fs.write(fd, crlf, 2) != 2);
        err |= (u8)(app.plat.fs.write(fd, &app.hud.cfg_midi_char, 1) != 1);
        err |= (u8)(app.plat.fs.write(fd, crlf, 2) != 2);
        err |= (u8)(app.plat.fs.write(fd, &app.hud.cfg_irq_char, 1) != 1);
        err |= (u8)(app.plat.fs.write(fd, crlf, 2) != 2);
        err |= (u8)(app.plat.fs.write(fd, &mouse_ch, 1) != 1);
        err |= (u8)(app.plat.fs.write(fd, crlf, 2) != 2);
        app.plat.fs.close(fd);
        if (err != 0) {
            app.fatal_error(0x80);
        }
    }
}

/* Full system initialization called from main() */
void app_init(GameApp &app)
{
    cfg_detect_env(app);
    app_setup_dirs(app);
    app_load_config(app);
    app.rng.seed(app.plat.input.ticks());
    (void)app.assets.alloc(0xFA0FUL);

    if (strcmp(app.hud.argv1, "debug") == 0) {
        app.hud.anim_enabled = 1;
    }
    if (strcmp(app.hud.argv1, "grab") == 0) {
        app.hud.anim_enabled = 1;
        manifest_init_dat(app, 1);
        app.assets.init_files();
    } else {
        app.assets.init_files();
        manifest_init_dat(app, 0);
    }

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

/* Mark water triangle bits (1 and 2) in engine_ctx().world.map_flags across full map */
void world_mark_water_tris(GameApp &app)
{
    i16 x, y;

    for (y = 0; y < MAP_H - 1; y++) {
        for (x = 0; x < MAP_W - 1; x++) {
            u16 *flag = &app.world.map_flags[(i32)y * MAP_W + x];
            i8 *el = &app.world.map_elev[(i32)y * MAP_W + x];

            if ((*flag & 4U) == 0) {
                if (el[0] == 0 && el[MAP_W + 1] == 0 && el[MAP_W] == 0) {
                    *flag |= 1U;
                }
                if (el[0] == 0 && el[MAP_W + 1] == 0 && el[1] == 0) {
                    *flag |= 2U;
                }
            } else {
                if (el[MAP_W] == 0 && el[1] == 0 && el[0] == 0) {
                    *flag |= 1U;
                }
                if (el[MAP_W] == 0 && el[1] == 0 && el[MAP_W + 1] == 0) {
                    *flag |= 2U;
                }
            }
        }
    }
}

/* Procedural heightmap, river carving, forest & rock placement */
void world_gen_map(GameApp &app)
{
    i8 drift[MAP_W];
    i8 cur_drift = 0;
    i16 x, y, elev, slope, jitter, r;
    i16 d1, d2;
    u16 obj_id;
    u8 tile_type;

    for (x = 0; x < MAP_W; x++) {
        if (app.engine.rand_range(10) == 0) {
            cur_drift = (i8)(cur_drift + (i16)app.engine.rand_range(2) * 2 - 1);
            if (cur_drift < -1) cur_drift = -1;
            if (cur_drift >  1) cur_drift =  1;
        }
        if (x == 0 || x == MAP_W - 1) {
            cur_drift = 0;
        }
        drift[x] = cur_drift;
    }

    elev  = 0;
    slope = 0;
    memset(app.world.map_objs.data(), 0, 0x4560U);
    memset(app.world.map_flags.data(), 0, 0x4560U);

    for (y = 0; y < MAP_H; y++) {
        if ((y & 1) == 0) {
            for (x = 0; x < MAP_W; x++) {
                elev = 0;
                if (x != 0) {
                    elev = app.world.map_elev[(i32)y * MAP_W + x - 1];
                }
                if (y != 0) {
                    elev = (i16)(elev + app.world.map_elev[(i32)(y - 1) * MAP_W + x + drift[x]]);
                }
                elev >>= 1;

                if (x != 0 && drift[x - 1] != drift[x]) {
                    r = (i16)app.engine.rand_range(8);
                    if (r == 1) drift[x] = drift[x - 1];
                    else if (r == 2) drift[x - 1] = drift[x];
                }

                if (app.engine.rand_range(16) == 0) {
                    if (x != 0) {
                        cur_drift = (i8)(drift[x - 1] + (i16)app.engine.rand_range(2) * 2 - 1);
                        if (cur_drift < -1) cur_drift = -1;
                        if (cur_drift >  1) cur_drift =  1;
                        drift[x] = cur_drift;
                    }
                    if      (elev <  1) slope = (i16)((i16)app.engine.rand_range(9)  - 2);
                    else if (elev < 22) slope = (i16)((i16)app.engine.rand_range(8)  - 5);
                    else if (elev < 43) slope = (i16)((i16)app.engine.rand_range(16) - 8);
                    else if (elev < 65) slope = (i16)((i16)app.engine.rand_range(11) - 5);
                    else if (elev < 86) slope = (i16)((i16)app.engine.rand_range(8)  - 4);
                    else                slope = (i16)((i16)app.engine.rand_range(17) - 8);
                }

                if      (elev <  1) jitter = 11;
                else if (elev < 22) jitter = 5;
                else if (elev < 43) jitter = 15;
                else if (elev < 65) jitter = 5;
                else if (elev < 86) jitter = 19;
                else                jitter = 9;

                elev = (i16)(slope + elev + ((i16)app.engine.rand_range(jitter) - (jitter >> 1)) + 1);
                if (elev < -35) {
                    elev  = -35;
                    slope = (i16)abs(slope);
                }
                if (elev > 127) {
                    elev  = 127;
                    slope = (i16)(-abs(slope));
                }
                app.world.map_elev[(i32)y * MAP_W + x] = (i8)elev;
            }
        } else {
            for (x = MAP_W - 1; x >= 0; x--) {
                elev = 0;
                if (x != MAP_W - 1) {
                    elev = app.world.map_elev[(i32)y * MAP_W + x + 1];
                }
                if (y != 0) {
                    elev = (i16)(elev + app.world.map_elev[(i32)(y - 1) * MAP_W + x + drift[x]]);
                }
                elev >>= 1;

                if (x != MAP_W - 1 && drift[x + 1] != drift[x]) {
                    r = (i16)app.engine.rand_range(16);
                    if (r == 1) drift[x] = drift[x + 1];
                    else if (r == 2) drift[x + 1] = drift[x];
                }

                if (app.engine.rand_range(16) == 0) {
                    if (x != MAP_W - 1) {
                        cur_drift = (i8)(drift[x + 1] + (i16)app.engine.rand_range(2) * 2 - 1);
                        if (cur_drift < -1) cur_drift = -1;
                        if (cur_drift >  1) cur_drift =  1;
                        drift[x] = cur_drift;
                    }
                    if      (elev <  1) slope = (i16)((i16)app.engine.rand_range(9)  - 2);
                    else if (elev < 22) slope = (i16)((i16)app.engine.rand_range(8)  - 5);
                    else if (elev < 43) slope = (i16)((i16)app.engine.rand_range(16) - 8);
                    else if (elev < 65) slope = (i16)((i16)app.engine.rand_range(11) - 5);
                    else if (elev < 86) slope = (i16)((i16)app.engine.rand_range(8)  - 4);
                    else                slope = (i16)((i16)app.engine.rand_range(17) - 8);
                }

                if      (elev <  1) jitter = 11;
                else if (elev < 22) jitter = 5;
                else if (elev < 43) jitter = 15;
                else if (elev < 65) jitter = 5;
                else if (elev < 86) jitter = 19;
                else                jitter = 9;

                elev = (i16)(slope + elev + ((i16)app.engine.rand_range(jitter) - (jitter >> 1)) + 1);
                if (elev < -127) {
                    elev  = -127;
                    slope = (i16)abs(slope);
                }
                if (elev > 127) {
                    elev  = 127;
                    slope = (i16)(-abs(slope));
                }
                app.world.map_elev[(i32)y * MAP_W + x] = (i8)elev;
            }
        }
    }

    /* Clamp negatives to sea level (0) and choose triangle split diagonal */
    for (y = 0; y < MAP_H; y++) {
        for (x = 0; x < MAP_W; x++) {
            if (app.world.map_elev[(i32)y * MAP_W + x] < 0) {
                app.world.map_elev[(i32)y * MAP_W + x] = 0;
            }
            if (x != MAP_W - 1 && y != MAP_H - 1) {
                d1 = (i16)abs((int)app.world.map_elev[(i32)(y + 1) * MAP_W + x] - (int)app.world.map_elev[(i32)y * MAP_W + x + 1]);
                d2 = (i16)abs((int)app.world.map_elev[(i32)y * MAP_W + x] - (int)app.world.map_elev[(i32)(y + 1) * MAP_W + x + 1]);
                if (d1 < d2) {
                    app.world.map_flags[(i32)y * MAP_W + x] |= 4U;
                }
            }
        }
    }

    world_mark_water_tris(app);
    world_carve_rivers(app);
    world_mark_water_tris(app);

    /* Scatter trees (0x3d..0x42) and rocks/features (0x67..0x6f) by elevation */
    for (y = 0; y < MAP_H - 1; y++) {
        for (x = 0; x < MAP_W - 1; x++) {
            if (app.world.map_elev[(i32)y * MAP_W + x] != 0 &&
                app.world.map_elev[(i32)y * MAP_W + x + 1] != 0 &&
                app.world.map_elev[(i32)(y + 1) * MAP_W + x] != 0 &&
                world_get_water_mask(app, x, y) == 0) {
                elev = app.world.map_elev[(i32)y * MAP_W + x];
                if (elev > 0x6A) {
                    r = (i16)app.engine.rand_range(4);
                    if ((r == 2 || r == 3) && render3d_tile_flat(app, x, y)) {
                        app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(9) + 0x67);
                    }
                } else if (elev > 0x55) {
                    r = (i16)app.engine.rand_range(4);
                    if (r == 1 && render3d_tile_flat(app, x, y)) {
                        if (app.engine.rand_range(2) == 0) {
                            app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(6) + 0x3D);
                        } else {
                            app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(9) + 0x67);
                        }
                    } else if (r == 3 && render3d_tile_flat(app, x, y)) {
                        app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(9) + 0x67);
                    }
                } else if (elev > 0x3F) {
                    if (app.engine.rand_range(4) == 3 && render3d_tile_flat(app, x, y) &&
                        app.engine.rand_range(2) != 0) {
                        app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(9) + 0x67);
                    }
                } else if (elev > 0x2A) {
                    r = (i16)app.engine.rand_range(4);
                    if (r == 1) {
                        app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(6) + 0x3D);
                    } else if (r == 3 && render3d_tile_flat(app, x, y)) {
                        app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(9) + 0x67);
                    }
                } else if (elev > 0x15) {
                    switch (app.engine.rand_range(4)) {
                        case 0:
                        case 1:
                        case 2:
                        case 3:
                            app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(6) + 0x3D);
                            break;
                    }
                } else {
                    r = (i16)app.engine.rand_range(4);
                    if (r == 2) {
                        app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(6) + 0x3D);
                    } else if (r == 3 && render3d_tile_flat(app, x, y) && app.engine.rand_range(2) == 0) {
                        app.world.map_objs[(i32)x * MAP_H + y] = (u16)(app.engine.rand_range(9) + 0x67);
                    }
                }
            }
        }
    }

    /* Place 2-tile ridge/cliff formations (0x92..0x96) */
    for (y = 1; y < MAP_H - 2; y++) {
        for (x = 1; x < MAP_W - 2; x++) {
            if (app.engine.rand_range(2) == 0 &&
                app.world.map_elev[(i32)y * MAP_W + x - 1] != 0 &&
                app.world.map_elev[(i32)(y + 1) * MAP_W + x - 1] != 0 &&
                app.world.map_elev[(i32)y * MAP_W + x] != 0 &&
                app.world.map_elev[(i32)(y + 1) * MAP_W + x] != 0 &&
                app.world.map_elev[(i32)y * MAP_W + x + 1] != 0 &&
                app.world.map_elev[(i32)(y + 1) * MAP_W + x + 1] != 0 &&
                app.world.map_elev[(i32)y * MAP_W + x] <= app.world.map_elev[(i32)y * MAP_W + x + 1] &&
                app.world.map_elev[(i32)y * MAP_W + x] <= app.world.map_elev[(i32)y * MAP_W + x - 1] &&
                app.world.map_elev[(i32)y * MAP_W + x] <= app.world.map_elev[(i32)(y - 1) * MAP_W + x] &&
                app.world.map_elev[(i32)y * MAP_W + x + 1] <= app.world.map_elev[(i32)(y - 1) * MAP_W + x + 1] &&
                app.world.map_elev[(i32)y * MAP_W + x] <= app.world.map_elev[(i32)(y + 1) * MAP_W + x] &&
                app.world.map_elev[(i32)y * MAP_W + x + 1] <= app.world.map_elev[(i32)(y + 1) * MAP_W + x + 1] &&
                world_get_water_mask(app, x, y) == 0 &&
                world_get_water_mask(app, (i16)(x - 1), y) == 0 &&
                render3d_tile_slope_class(app, x, y) == 2) {
                obj_id = (x >= 2) ? app.world.map_objs[(i32)(x - 2) * MAP_H + y] : 0;
                tile_type = app.world.tile_defs[obj_id].bldg_id;
                if (kBldgDefs[tile_type].width_tiles < 2 &&
                    render3d_tile_slope_class(app, x, y) < 3) {
                    app.world.map_objs[(i32)(x - 1) * MAP_H + y] = (u16)(app.engine.rand_range(5) + 0x92);
                    app.world.map_objs[(i32)x * MAP_H + y]       = 0;
                }
            }
        }
    }

    world_mark_slopes(app);
}

/* Initialize first 248 (0xf8) base tile definitions (9 bytes each) */
void world_init_tile_defs(GameApp &app)
{
    app.world.init_tile_defs();
}

/* Allocate core world/map/unit tables and build projection tables */
void world_alloc(GameApp &app)
{
    app.world.alloc();
    world_build_proj_tables(app);
    app.hud.bottom_bar_mode = 0xFF;
}

/* Precompute isometric viewport (432 squares) & minimap (36 squares) LUTs */
void world_build_proj_tables(GameApp &app)
{
    u8 scales[10] = { 16, 12, 6, 4, 2, 1, 1, 1, 1, 1 };
    i16 row;
    u16 w_top, w_bot, half_top, half_bot;
    i16 xl, xr, yl, yr, col_l, col_r;

    app.hud.proj_sq_count = 0;
    for (row = 8; row >= 0; row--) {
        app.hud.proj_row_start[row] = app.hud.proj_sq_count;

        w_top = (u16)(((u16)scales[row] * 0x30U) / 16U);
        w_bot = (u16)(((u16)scales[row + 1] * 0x30U) / 16U);

        app.hud.proj_y_bot[row] = (i16)((i16)HudState::kProjYTbl[row + 1] + (i16)(((u16)scales[row + 1] * 0x38U) / 16U));
        app.hud.proj_y_top[row] = (i16)((i16)HudState::kProjYTbl[row]     + (i16)(((u16)scales[row]     * 0x38U) / 16U));

        half_top = (u16)(((u16)scales[row]     * 0x27U) / 16U);
        half_bot = (u16)(((u16)scales[row + 1] * 0x27U) / 16U);

        xl    = (i16)(0x75 - (i16)half_top);
        col_l = 0;
        for (yl = (i16)(0x75 - (i16)half_bot); (yl - (i16)w_bot) + (i16)half_bot + (i16)w_bot > 11; yl = (i16)(yl - (i16)w_bot)) {
            xl = (i16)(xl - (i16)w_top);
            col_l--;
        }
        app.hud.proj_min_col[row] = col_l;

        xr    = (i16)(0x75 - (i16)half_top);
        col_r = 0;
        for (yr = (i16)(0x75 - (i16)half_bot); (i16)w_bot + yr + (i16)half_bot < 223; yr = (i16)(yr + (i16)w_bot)) {
            xr = (i16)(xr + (i16)w_top);
            col_r++;
        }
        app.hud.proj_max_col[row] = col_r;

        while (col_l < 0 || col_r >= 0) {
            if (col_l < 0) {
                if (app.hud.proj_sq_count > 0x1AFU) {
                    app.fatal_error(7);
                }
                app.hud.proj_sq_y1[app.hud.proj_sq_count]   = (i16)(yl + (i16)half_bot);
                app.hud.proj_sq_y2[app.hud.proj_sq_count]   = (i16)(app.hud.proj_sq_y1[app.hud.proj_sq_count] + (i16)w_bot);
                app.hud.proj_sq_x1[app.hud.proj_sq_count]   = (i16)(xl + (i16)half_top);
                app.hud.proj_sq_x2[app.hud.proj_sq_count]   = (i16)(app.hud.proj_sq_x1[app.hud.proj_sq_count] + (i16)w_top);
                app.hud.proj_sq_col[app.hud.proj_sq_count]  = col_l;
                app.hud.proj_sq_side[app.hud.proj_sq_count] = (col_l < -1) ? 0U : 1U;
                app.hud.proj_sq_count++;
                xl = (i16)(xl + (i16)w_top);
                yl = (i16)(yl + (i16)w_bot);
                col_l++;
            }
            if (col_r >= 0) {
                if (app.hud.proj_sq_count > 0x1AFU) {
                    app.fatal_error(7);
                }
                app.hud.proj_sq_y1[app.hud.proj_sq_count]   = (i16)(yr + (i16)half_bot);
                app.hud.proj_sq_y2[app.hud.proj_sq_count]   = (i16)(app.hud.proj_sq_y1[app.hud.proj_sq_count] + (i16)w_bot);
                app.hud.proj_sq_x1[app.hud.proj_sq_count]   = (i16)(xr + (i16)half_top);
                app.hud.proj_sq_x2[app.hud.proj_sq_count]   = (i16)(app.hud.proj_sq_x1[app.hud.proj_sq_count] + (i16)w_top);
                app.hud.proj_sq_col[app.hud.proj_sq_count]  = col_r;
                app.hud.proj_sq_side[app.hud.proj_sq_count] = (col_r < 1) ? 1U : 2U;
                app.hud.proj_sq_count++;
                xr = (i16)(xr - (i16)w_top);
                yr = (i16)(yr - (i16)w_bot);
                col_r--;
            }
        }
        app.hud.proj_row_end[row] = app.hud.proj_sq_count;
    }

    if (app.hud.proj_sq_count != 0x1B0U) {
        printf("NEW MAXSQUARE %u \r", (unsigned)app.hud.proj_sq_count);
        input_wait_debug_key(app);
    }

    /* Minimap 3-row perspective projection table (36 squares) */
    app.hud.mini_sq_count = 0;
    for (row = 2; row >= 0; row--) {
        app.hud.mini_row_start[row] = app.hud.mini_sq_count;

        w_top = (u16)(((u16)scales[row]     * 0x30U) / 0x30U);
        w_bot = (u16)(((u16)scales[row + 1] * 0x30U) / 0x30U);

        app.hud.mini_y_bot[row] = (i16)((i16)HudState::kMiniYTbl[row + 1] + (i16)(((u16)scales[row + 1] * 0x3CU) / 0x30U));
        app.hud.mini_y_top[row] = (i16)((i16)HudState::kMiniYTbl[row]     + (i16)(((u16)scales[row]     * 0x3CU) / 0x30U));

        half_top = (u16)(((u16)scales[row]     * 0x27U) / 0x30U);
        half_bot = (u16)(((u16)scales[row + 1] * 0x27U) / 0x30U);

        xr    = (i16)(0x111 - (i16)half_top);
        col_l = 0;
        for (yr = (i16)(0x111 - (i16)half_bot); (yr - (i16)w_bot) + (i16)half_bot + (i16)w_bot > 0xEE; yr = (i16)(yr - (i16)w_bot)) {
            xr = (i16)(xr - (i16)w_top);
            col_l--;
        }
        for (; col_l < 0; col_l++) {
            if (app.hud.mini_sq_count > 0x23U) {
                app.fatal_error(8);
            }
            app.hud.mini_sq_y1[app.hud.mini_sq_count]   = (i16)(yr + (i16)half_bot);
            app.hud.mini_sq_y2[app.hud.mini_sq_count]   = (i16)(app.hud.mini_sq_y1[app.hud.mini_sq_count] + (i16)w_bot);
            app.hud.mini_sq_x1[app.hud.mini_sq_count]   = (i16)(xr + (i16)half_top);
            app.hud.mini_sq_x2[app.hud.mini_sq_count]   = (i16)(app.hud.mini_sq_x1[app.hud.mini_sq_count] + (i16)w_top);
            app.hud.mini_sq_col[app.hud.mini_sq_count]  = col_l;
            app.hud.mini_sq_side[app.hud.mini_sq_count] = (col_l < -1) ? 0U : 1U;
            app.hud.mini_sq_count++;
            xr = (i16)(xr + (i16)w_top);
            yr = (i16)(yr + (i16)w_bot);
        }

        xr    = (i16)(0x111 - (i16)half_top);
        col_r = 0;
        for (yr = (i16)(0x111 - (i16)half_bot); (i16)w_bot + yr + (i16)half_bot < 0x135; yr = (i16)(yr + (i16)w_bot)) {
            xr = (i16)(xr + (i16)w_top);
            col_r++;
        }
        for (; col_r >= 0; col_r--) {
            if (app.hud.mini_sq_count > 0x23U) {
                app.fatal_error(8);
            }
            app.hud.mini_sq_y1[app.hud.mini_sq_count]   = (i16)(yr + (i16)half_bot);
            app.hud.mini_sq_y2[app.hud.mini_sq_count]   = (i16)(app.hud.mini_sq_y1[app.hud.mini_sq_count] + (i16)w_bot);
            app.hud.mini_sq_x1[app.hud.mini_sq_count]   = (i16)(xr + (i16)half_top);
            app.hud.mini_sq_x2[app.hud.mini_sq_count]   = (i16)(app.hud.mini_sq_x1[app.hud.mini_sq_count] + (i16)w_top);
            app.hud.mini_sq_col[app.hud.mini_sq_count]  = col_r;
            app.hud.mini_sq_side[app.hud.mini_sq_count] = (col_r < 1) ? 1U : 2U;
            app.hud.mini_sq_count++;
            xr = (i16)(xr - (i16)w_top);
            yr = (i16)(yr - (i16)w_bot);
        }
        app.hud.mini_row_end[row] = app.hud.mini_sq_count;
    }

    if (app.hud.mini_sq_count != 0x24U) {
        printf("NEW SMAXSQUARE %u \r", (unsigned)app.hud.mini_sq_count);
        input_wait_debug_key(app);
    }
}

/* Return 1 if tile (x, y) is non-zero land elevation */
u8 world_tile_is_land(GameApp &app, i16 x, i16 y)
{
    if (app.world.map_elev[(i32)y * MAP_W + x] == 0 ||
        app.world.map_elev[(i32)y * MAP_W + x + 1] == 0 ||
        app.world.map_elev[(i32)(y + 1) * MAP_W + x] == 0) {
        return 0;
    }
    return 1;
}

/* Reset active unit count to 0 */
void world_clear_units(GameApp &app)
{
    app.world.clear_units();
}

/* Free per-session dynamic allocations and temp string ring */
void world_free_temp_buffers(GameApp &app)
{
    app.world.reset_session();

    if (app.hud.view_save_top != NULL)  app.assets.free(app.hud.view_save_top);
    if (app.hud.view_save_bot != NULL)  app.assets.free(app.hud.view_save_bot);
    app.config.capitalize_buf[0] = '\0';
    app.hud.view_save_top  = NULL;
    app.hud.view_save_bot  = NULL;

    app.assets.flush_temp_strings();
    app.engine.flush_temp_strings();

    if (app.hud.sparkle_save_buf != NULL) {
        app.assets.free(app.hud.sparkle_save_buf);
    }
    app.hud.sparkle_save_buf = NULL;
    app.cursor.reset_drawn();
}

/* Purge audio and free session temp buffers */
void world_reset_session(GameApp &app)
{
    app.audio.purge(1);
    world_free_temp_buffers(app);
}

/* Reset all kingdom/world state and generate a new map */
void world_new_game(GameApp &app)
{
    u8 pal[768];
    void *pal_src;

    app.world.tile_def_count = 0xF8;
    world_init_tile_defs(app);
    app.battle.view_ents_synced = 0;
    world_reset_session(app);

    app.world.region_count = 0;
    app.world.player_party_count  = 0;
    app.world.max_party_members  = 5;
    app.world.pending_place_reg  = 0;
    app.world.build_queue_count  = 0;
    app.world.ai_tick_timer = 0;
    app.world.season_tick_timer = 0;
    app.world.econ_tick_timer = 0;
    app.world.sim_tick_count = 0UL;
    app.world.enemy_wave  = 0;

    app.world.season_idx = (u8)(app.engine.rand_range(4) * 3);
    if (app.config.suppress_msgs == 0) {
        app.world.river_count = (u8)app.engine.rand_range(40);
    } else {
        app.world.season_idx  = 0;
        app.world.river_count = 20;
    }

    world_gen_map(app);
    orders_clear_all(app);
    world_clear_units(app);
    offscreen_reset_world_sim(app);

    app.world.map_seed_y       = 0x48;
    app.world.map_seed_x       = 0x1E;
    app.world.game_in_progress = 1;
    app.world.lord_roll_seed       = 0UL;
    app.world.game_day = 0;
    memset(app.world.enemy_tier_defeated.data(), 0, 2);
    app.world.growth_promotions = 0;
    app.world.enemies_defeated       = 0;
    app.world.victory_recorded       = 0;
    app.world.player_bldg_count = 0;
    app.world.common_fund       = 0L;
    app.config.hud_dirty        = 0;
    app.world.cur_season       = 0;
    app.world.season_day = 0;

    if (app.world.difficulty > 2) {
        app.world.monster_threat = 2;
    }
    app.world.game_year = 0;
    app.world.outpost_count = 0;
    app.world.events_dirty = 0;

    pal_src = app.assets.load(app.assets.pal_entry);
    season_unpack_palette(app, pal_src, pal);
    if (app.config.suppress_msgs == 0) {
        app.plat.video.set_palette(pal);
    }
    kingdom_reset_ui(app);
}

/* Bounds-checked elevation lookup */
u8 world_get_elev(GameApp &app, i16 x, i16 y)
{
    return app.world.get_elev(x, y);
}

/* Bounds-checked elevation write */
void world_set_elev(GameApp &app, i16 x, i16 y, u8 val)
{
    app.world.set_elev(x, y, val);
}

/* Bounds-checked water mask lookup (bits 0..1 of map_flags) */
u8 world_get_water_mask(GameApp &app, i16 x, i16 y)
{
    return app.world.get_water_mask(x, y);
}

/* Sum elevation of 4 corners of tile (x, y) */
i16 world_quad_elev_sum(GameApp &app, i16 x, i16 y)
{
    return (i16)((i16)world_get_elev(app, x, y) +
                 (i16)world_get_elev(app, (i16)(x + 1), y) +
                 (i16)world_get_elev(app, x, (i16)(y + 1)) +
                 (i16)world_get_elev(app, (i16)(x + 1), (i16)(y + 1)));
}

/* Check if stepping into (x, y) from dir avoids touching existing water */
i16 world_river_dir_clear(GameApp &app, i16 x, i16 y, u8 dir)
{
    u8 d;

    for (d = 0; d < 4; d++) {
        if (d != (u8)(dir ^ 2U) &&
            world_get_water_mask(app, (i16)(x + kDirDx[d]), (i16)(y + kDirDy[d])) != 0) {
            return 0;
        }
    }
    return 1;
}

/* Choose next downhill direction for river carving */
u8 world_pick_river_dir(GameApp &app, i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt)
{
    u16 best_clean_elev, best_any_elev, cand_elev;
    u8 best_clean = 0xFF, best_any = 0xFF, any_clean = 0xFF, fallback = 0xFF;
    u8 start_dir, d, turn;

    best_clean_elev = (u16)(world_quad_elev_sum(app, x, y) + 20);
    best_any_elev   = best_clean_elev;
    start_dir       = (u8)app.engine.rand_range(4);
    d               = start_dir;

    do {
        turn = (u8)((d - (u8)prev_dir) & 3U);
        if (turn != 2 && (*turn_cnt < 2 || *turn_dir != turn)) {
            fallback  = d;
            cand_elev = (u16)world_quad_elev_sum(app, (i16)(x + kDirDx[d]), (i16)(y + kDirDy[d]));
            if (cand_elev <= best_any_elev) {
                best_any      = d;
                best_any_elev = cand_elev;
            }
            if (world_river_dir_clear(app, (i16)(x + kDirDx[d]), (i16)(y + kDirDy[d]), d)) {
                any_clean = d;
                if (cand_elev <= best_clean_elev) {
                    best_clean      = d;
                    best_clean_elev = cand_elev;
                }
            }
        }
        d = (u8)((d + 1U) & 3U);
    } while (d != start_dir);

    if      (best_clean != 0xFF) d = best_clean;
    else if (any_clean  != 0xFF) d = any_clean;
    else if (best_any   != 0xFF) d = best_any;
    else                         d = fallback;

    turn = (u8)((d - (u8)prev_dir) & 3U);
    if (turn != 0) {
        if (*turn_dir == turn) {
            (*turn_cnt)++;
        } else {
            *turn_cnt = 0;
            *turn_dir = turn;
        }
    }
    return d;
}

/* Mark water triangle flags for a single tile (x, y) */
void world_mark_water_cell(GameApp &app, i16 x, i16 y)
{
    u16 *flag;
    i8 *el;

    if (x < 0 || x >= MAP_W - 1 || y < 0 || y >= MAP_H - 1) {
        return;
    }

    flag = &app.world.map_flags[(i32)y * MAP_W + x];
    el   = &app.world.map_elev[(i32)y * MAP_W + x];

    if ((*flag & 4U) == 0) {
        if (el[0] == 0 && el[MAP_W + 1] == 0 && el[MAP_W] == 0) {
            *flag |= 1U;
        }
        if (el[0] == 0 && el[MAP_W + 1] == 0 && el[1] == 0) {
            *flag |= 2U;
        }
    } else {
        if (el[MAP_W] == 0 && el[1] == 0 && el[0] == 0) {
            *flag |= 1U;
        }
        if (el[MAP_W] == 0 && el[1] == 0 && el[MAP_W + 1] == 0) {
            *flag |= 2U;
        }
    }
}

/* Carve engine_ctx().world.river_count rivers downhill toward the sea */
void world_carve_rivers(GameApp &app)
{
    u8 river_bits[16] = { 3, 6, 0, 1, 5, 3, 1, 0, 0, 2, 3, 5, 2, 0, 6, 3 };
    u8 corner_lut[8]  = { 0, 1, 1, 2, 2, 3, 3, 0 };
    i16 r, x, y;
    u8 min_e, e1, e2, cur_dir, next_dir;
    u8 turn_dir, turn_cnt;

    for (r = 0; r < (i16)app.world.river_count; r++) {
        x = (i16)app.engine.rand_range(MAP_W - 1);
        y = (i16)app.engine.rand_range(MAP_H - 1);

        min_e = 100;
        e1 = world_get_elev(app, x, y);                     if (e1 < min_e) min_e = e1;
        e1 = world_get_elev(app, (i16)(x + 1), y);          if (e1 < min_e) min_e = e1;
        e1 = world_get_elev(app, x, (i16)(y + 1));          if (e1 < min_e) min_e = e1;
        e1 = world_get_elev(app, (i16)(x + 1), (i16)(y + 1)); if (e1 < min_e) min_e = e1;

        world_set_elev(app, x, y, min_e);
        world_set_elev(app, (i16)(x + 1), y, min_e);
        world_set_elev(app, x, (i16)(y + 1), min_e);
        world_set_elev(app, (i16)(x + 1), (i16)(y + 1), min_e);

        if (min_e == 0) {
            world_mark_water_cell(app, x, y);
            world_mark_water_cell(app, (i16)(x - 1), y);
            world_mark_water_cell(app, (i16)(x + 1), y);
            world_mark_water_cell(app, x, (i16)(y - 1));
            world_mark_water_cell(app, x, (i16)(y + 1));
        }

        turn_dir = 0;
        turn_cnt = 0;
        cur_dir  = (u8)app.engine.rand_range(4);

        while (x >= 0 && x < MAP_W - 1 && y >= 0 && y < MAP_H - 1) {
            if (app.world.map_elev[(i32)y * MAP_W + x] == 0 &&
                app.world.map_elev[(i32)y * MAP_W + x + 1] == 0 &&
                app.world.map_elev[(i32)(y + 1) * MAP_W + x] == 0 &&
                app.world.map_elev[(i32)(y + 1) * MAP_W + x + 1] == 0) {
                break;
            }
            if ((app.world.map_flags[(i32)y * MAP_W + x] & 3U) == 3U) {
                break;
            }
            if ((app.world.map_flags[(i32)y * MAP_W + x] & 3U) != 0) {
                app.world.map_flags[(i32)y * MAP_W + x] |= 3U;
            }

            next_dir = world_pick_river_dir(app, x, y, (char)cur_dir, &turn_dir, &turn_cnt);
            if (next_dir == 0xFF || cur_dir == (u8)(next_dir ^ 2U) ||
                river_bits[(u16)cur_dir * 4U + (u16)next_dir] == 0) {
                break;
            }

            app.world.map_flags[(i32)y * MAP_W + x] &= 0xFFFBU;
            app.world.map_flags[(i32)y * MAP_W + x] |= (u16)river_bits[(u16)cur_dir * 4U + (u16)next_dir];

            e1 = world_get_elev(app, (i16)(x + (corner_lut[cur_dir * 2] & 1U)),
                                (i16)(y + (corner_lut[cur_dir * 2] >> 1)));
            e2 = world_get_elev(app, (i16)(x + (corner_lut[cur_dir * 2 + 1] & 1U)),
                                (i16)(y + (corner_lut[cur_dir * 2 + 1] >> 1)));
            if (e1 < min_e) min_e = e1;
            if (e2 < min_e) min_e = e2;

            world_set_elev(app, (i16)(x + (corner_lut[next_dir * 2] & 1U)),
                           (i16)(y + (corner_lut[next_dir * 2] >> 1)), min_e);
            world_set_elev(app, (i16)(x + (corner_lut[next_dir * 2 + 1] & 1U)),
                           (i16)(y + (corner_lut[next_dir * 2 + 1] >> 1)), min_e);

            if (min_e == 0) {
                world_mark_water_cell(app, x, y);
                world_mark_water_cell(app, (i16)(x - 1), y);
                world_mark_water_cell(app, (i16)(x + 1), y);
                world_mark_water_cell(app, x, (i16)(y - 1));
                world_mark_water_cell(app, x, (i16)(y + 1));
            }

            x = (i16)(x + kDirDx[next_dir]);
            y = (i16)(y + kDirDy[next_dir]);
            cur_dir = next_dir;
        }
    }
}

/* Precompute steep-slope impassability bits (bits 4..7) in engine_ctx().world.map_flags */
void world_mark_slopes(GameApp &app)
{
    i16 x, y;
    u8 d;

    for (x = 0; x < MAP_W; x++) {
        for (y = 0; y < MAP_H; y++) {
            for (d = 0; d < 4; d++) {
                if (build_edge_steep(app, x, y, d) != 0) {
                    app.world.map_flags[(i32)y * MAP_W + x] |= (u16)(0x10U << d);
                }
            }
        }
    }
}

/* Build 256-byte monochrome/shading color remap table from palette */
void world_build_remap_lut(GameApp &app)
{
    u8 ramp[12] = { 1, 223, 222, 221, 2, 3, 4, 5, 6, 7, 8, 0 };
    u8 *pal;
    u16 max_c;
    i16 i;

    if (app.hud.remap_lut == NULL) {
        app.hud.remap_lut = (u8 *)app.assets.alloc(256UL);
    }

    pal = (u8 *)app.assets.load(app.assets.pal_entry);
    app.hud.remap_lut[0] = 0;

    for (i = 1; i < 256; i++) {
        max_c = pal[i * 3];
        if (pal[i * 3 + 1] > max_c) max_c = pal[i * 3 + 1];
        if (pal[i * 3 + 2] > max_c) max_c = pal[i * 3 + 2];
        app.hud.remap_lut[i] = ramp[(max_c * 11U) >> 6];
    }
}

/* Strip spaces and lowercase answer string in-place */
void app_normalize_answer(char *str)
{
    i16 r, w;

    if (str == NULL) {
        return;
    }
    w = 0;
    for (r = 0; str[r] != '\0'; r++) {
        if (str[r] != ' ') {
            str[w++] = (char)tolower((unsigned char)str[r]);
        }
    }
    str[w] = '\0';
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
    u8 idx, tries;
    char *hint;

    if (app.hud.cp_passed != 0) {
        return;
    }

    idx = (u8)app.engine.rand_range(25);
    for (tries = 0; tries <= 3; tries++) {
        dialog_clear(app);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x0C;
        font_draw_line(app, "Stronghold copy protection.", app.assets.font, 0xDE, 8);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x2F;
        font_draw_line(app, 
            AssetStore::sprintf(msg, "Turn to page #%d of the manual.", (int)HudState::kCpPages[idx]),
            app.assets.font, 0xDE, 8);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x43;
        font_draw_line(app, 
            AssetStore::sprintf(msg, "Including titles, count to line #%d.", (int)HudState::kCpLines[idx]),
            app.assets.font, 0xDE, 8);

        app.hud.text_x = 0x16;
        app.hud.text_y = 0x57;
        font_draw_line(app, "Enter the first word.", app.assets.font, 0xDE, 8);

        hint = (char *)app.assets.alloc(2UL);
        hint[0] = HudState::kCpWords[idx][0];
        hint[1] = '\0';

        ScopedAssetStr input{ app.assets, dialog_prompt_text(app, NULL, 6, hint) };
        app_normalize_answer(input.ptr);

        if (app.hud.dialog_cancelled != 0) {
            if (app.world.game_in_progress != 0) {
                save_write_slot(app, 0);
            }
            app.fatal_error(0);
        }

        if (input.ptr != NULL && ascii_stricmp(input.ptr, HudState::kCpWords[idx]) == 0) {
            dialog_clear(app);
            app.hud.cp_passed = 1;
            return;
        }
    }

    if (app.world.game_in_progress != 0) {
        save_write_slot(app, 0);
    }
    app.fatal_error(0);
}

} // namespace stronghold
