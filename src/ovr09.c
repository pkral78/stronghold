/*
 * OVR_09: Startup, config (game.cfg), procedural world/terrain generator,
 *         isometric projection tables & manual check.
 * Original STRONG.EXE overlay 9 (seg[38], 12,583 bytes, 31 functions).
 */
#include <conio.h>
#include <ctype.h>
#include <dir.h>
#include <dos.h>
#include <io.h>
#include <mem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define MAP_W 148 /* 0x94 */
#define MAP_H 60  /* 0x3c */

/* 0x0000: Draw main screen backdrop, HUD frame, overlay and bottom bar */
void far ovr09_draw_backdrop(void)
{
    ovr06_blit_rle(g_backdrop_sprite, 0, VGA_SEG);
    ovr06_blit_rle(g_hud_frame_sprite, 0x9af, VGA_SEG);
    ovr06_blit(g_hud_overlay_sprite, 0, 0, &g_screen_rect, 16, 0);
    if (g_suppress_msgs == 0) {
        ovr06_blit_rle(g_bottom_bar_sprite, 0xc51d, VGA_SEG);
        g_bar_state_9016 = 0;
    }
}

/* 0x009a: Copy path into g_tmp_path_buf, replace filename component with fname */
char far * far ovr09_replace_fname(char far *path, char far *fname)
{
    int len;

    strcpy(g_tmp_path_buf, path);
    len = (int)strlen(g_tmp_path_buf);
    while (len > 0 && g_tmp_path_buf[len - 1] != '\\') {
        len--;
    }
    g_tmp_path_buf[len] = '\0';
    strcat(g_tmp_path_buf, fname);
    return g_tmp_path_buf;
}

/* 0x00fe: Strip trailing backslash if path length > 3 (preserve "C:\") */
char far * far ovr09_strip_slash(char far *path)
{
    int len = (int)strlen(path);

    if (len > 3 && path[len - 1] == '\\') {
        path[len - 1] = '\0';
    }
    return path;
}

/* 0x0132: Ensure path ends with a trailing backslash */
char far * far ovr09_add_slash(char far *path)
{
    int len = (int)strlen(path);

    if (len == 0 || path[len - 1] != '\\') {
        path[len]     = '\\';
        path[len + 1] = '\0';
    }
    return path;
}

/* 0x016c: Change working directory and active DOS drive letter */
void far ovr09_cleanup(char far *path)
{
    char drv;

    if (chdir(path) == 0) {
        drv = (char)toupper(path[0]);
        if (path[1] == ':' && drv >= 'A' && drv <= 'Z') {
            setdisk(toupper(drv) - 'A');
        }
    }
}

/* 0x01c8: Record launch CWD, build strong.sav\ path, chdir to EXE directory */
void far ovr09_setup_dirs(void)
{
    getcwd(g_sav_path, 0x44);
    strcpy(g_sav_dir, g_sav_path);
    ovr09_add_slash(g_sav_dir);
    strcat(g_sav_dir, "strong.sav\\");
    ovr09_cleanup(ovr09_strip_slash(ovr09_replace_fname(g_argv0, "")));
}

/* 0x023c: Default mouse enabled flag */
void far ovr09_enable_mouse(void)
{
    g_mouse_active = 1;
}

/* 0x024d: Read and validate <sav_dir>game.cfg (rewrite if mouse line missing) */
void far ovr09_load_config(void)
{
    char path[80];
    word crlf = g_crlf_word;
    char rewrite = 0;
    char ch, mouse_ch;
    byte err;
    int  fd;

    fd = ovr17_dos_open(ovr17_vsprintf_ret(path, "%sgame.cfg", g_sav_dir));
    if (fd < 0) {
        fatal_error(0x80);
    }

    /* Line 1: DIGPAK sound card ('1'..'9', 'A'..'B') */
    ch = ovr31_read_cfg_char(fd);
    if (ch == '\0') fatal_error(0x80);
    if ((ch >= '1' && ch <= '9') || (ch >= 'A' && ch <= 'B')) {
        g_cfg_dig_char = ch;
    } else if (ch >= 'a' && ch <= 'b') {
        g_cfg_dig_char = (char)toupper(ch);
    } else {
        fatal_error(0x80);
    }

    /* Line 2: MIDPAK music card ('1'..'9', 'A'..'B') */
    ch = ovr31_read_cfg_char(fd);
    if (ch == '\0') fatal_error(0x80);
    if ((ch >= '1' && ch <= '9') || (ch >= 'A' && ch <= 'B')) {
        g_cfg_midi_char = ch;
    } else if (ch >= 'a' && ch <= 'b') {
        g_cfg_midi_char = (char)toupper(ch);
    } else {
        fatal_error(0x80);
    }

    /* Line 3: IRQ hex digit ('0'..'9', 'A'..'F') */
    ch = ovr31_read_cfg_char(fd);
    if (ch == '\0') fatal_error(0x80);
    if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F')) {
        g_cfg_irq_char = ch;
    } else {
        fatal_error(0x80);
    }

    /* Line 4: Mouse ('1' = enabled, '2' = disabled) */
    mouse_ch = ovr31_read_cfg_char(fd);
    if (mouse_ch < '1' || mouse_ch > '2') {
        ovr09_enable_mouse();
        rewrite = 1;
        mouse_ch = (g_mouse_active != 0) ? '1' : '2';
    } else if (mouse_ch == '1') {
        g_mouse_active = 1;
    } else {
        g_mouse_active = 0;
    }
    _close(fd);

    if (rewrite != 0) {
        fd = ovr17_dos_creat(ovr17_vsprintf_ret(path, "%sgame.cfg", g_sav_dir));
        if (fd < 0) {
            fatal_error(0x83);
        }
        err  = (byte)(_write(fd, &g_cfg_dig_char, 1) != 1);
        err |= (byte)(_write(fd, &crlf, 2) != 2);
        err  = (byte)(_write(fd, &g_cfg_midi_char, 1) != 1);
        err |= (byte)(_write(fd, &crlf, 2) != 2);
        err  = (byte)(_write(fd, &g_cfg_irq_char, 1) != 1);
        err |= (byte)(_write(fd, &crlf, 2) != 2);
        err |= (byte)(_write(fd, &mouse_ch, 1) != 1);
        err |= (byte)(_write(fd, &crlf, 2) != 2);
        err |= (byte)_close(fd);
        if (err != 0) {
            fatal_error(0x80);
        }
        clrscr();
    }
}

/* 0x0579: Full system initialization called from main() */
void far ovr09_init(void)
{
    _OvrInitExt(0UL, 0UL);
    _OvrInitEms(0U, 0U, 0U);
    ovr31_detect_env();
    ovr09_setup_dirs();
    ovr09_load_config();
    clrscr();
    rng_seed(*g_bios_ticks);
    ovr17_alloc(0xfa0fUL);

    if (strcmp(g_argv1, "debug") == 0) {
        g_anim_enabled = 1;
    }
    if (strcmp(g_argv1, "grab") == 0) {
        g_anim_enabled = 1;
        ovr44_init_dat(1);
    } else {
        ovr44_init_dat(0);
    }

    ovr17_init_files();
    g_dat_fd = ovr17_open_file(0);
    ovr11_init_digpak();
    ovr11_init_midpak();
    ovr06_init_noise();
    ovr08_init_mouse();
    ovr00_set_video_mode(0x13);
    ovr09_build_remap_lut();
    ovr20_init_gfx_assets();
    ovr09_alloc_world();
    ovr17_flush_msg();
    ovr32_init_heap();
    ovr11_play_music(0x53, 0);
}

/* 0x0693: Mark water triangle bits (1 and 2) in g_map_flags across full map */
void far ovr09_mark_water_tris(void)
{
    int x, y;

    for (y = 0; y < MAP_H - 1; y++) {
        for (x = 0; x < MAP_W - 1; x++) {
            word far *flag = &g_map_flags[y * MAP_W + x];
            signed char far *el = &g_map_elev[y * MAP_W + x];

            if ((*flag & 4) == 0) {
                if (el[0] == 0 && el[MAP_W + 1] == 0 && el[MAP_W] == 0) {
                    *flag |= 1;
                }
                if (el[0] == 0 && el[MAP_W + 1] == 0 && el[1] == 0) {
                    *flag |= 2;
                }
            } else {
                if (el[MAP_W] == 0 && el[1] == 0 && el[0] == 0) {
                    *flag |= 1;
                }
                if (el[MAP_W] == 0 && el[1] == 0 && el[MAP_W + 1] == 0) {
                    *flag |= 2;
                }
            }
        }
    }
}

/* 0x08dc: Procedural heightmap, river carving, forest & rock placement */
void far ovr09_gen_map(void)
{
    signed char drift[MAP_W];
    signed char cur_drift = 0;
    int x, y, elev, slope, jitter, r;
    int d1, d2;
    word obj_id;
    byte tile_type;

    for (x = 0; x < MAP_W; x++) {
        if (ovr17_rand_range(10) == 0) {
            cur_drift = (signed char)(cur_drift + (int)ovr17_rand_range(2) * 2 - 1);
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
    setmem(g_map_objs, 0x4560, 0);
    setmem(g_map_flags, 0x4560, 0);

    for (y = 0; y < MAP_H; y++) {
        if ((y & 1) == 0) {
            for (x = 0; x < MAP_W; x++) {
                elev = 0;
                if (x != 0) {
                    elev = g_map_elev[y * MAP_W + x - 1];
                }
                if (y != 0) {
                    elev += g_map_elev[(y - 1) * MAP_W + x + drift[x]];
                }
                elev >>= 1;

                if (x != 0 && drift[x - 1] != drift[x]) {
                    r = ovr17_rand_range(8);
                    if (r == 1) drift[x] = drift[x - 1];
                    else if (r == 2) drift[x - 1] = drift[x];
                }

                if (ovr17_rand_range(16) == 0) {
                    if (x != 0) {
                        cur_drift = (signed char)(drift[x - 1] + (int)ovr17_rand_range(2) * 2 - 1);
                        if (cur_drift < -1) cur_drift = -1;
                        if (cur_drift >  1) cur_drift =  1;
                        drift[x] = cur_drift;
                    }
                    if      (elev <  1) slope = (int)ovr17_rand_range(9)  - 2;
                    else if (elev < 22) slope = (int)ovr17_rand_range(8)  - 5;
                    else if (elev < 43) slope = (int)ovr17_rand_range(16) - 8;
                    else if (elev < 65) slope = (int)ovr17_rand_range(11) - 5;
                    else if (elev < 86) slope = (int)ovr17_rand_range(8)  - 4;
                    else                slope = (int)ovr17_rand_range(17) - 8;
                }

                if      (elev <  1) jitter = 11;
                else if (elev < 22) jitter = 5;
                else if (elev < 43) jitter = 15;
                else if (elev < 65) jitter = 5;
                else if (elev < 86) jitter = 19;
                else                jitter = 9;

                elev = slope + elev + ((int)ovr17_rand_range(jitter) - (jitter >> 1)) + 1;
                if (elev < -35) {
                    elev  = -35;
                    slope = abs(slope);
                }
                if (elev > 127) {
                    elev  = 127;
                    slope = -abs(slope);
                }
                g_map_elev[y * MAP_W + x] = (signed char)elev;
            }
        } else {
            for (x = MAP_W - 1; x >= 0; x--) {
                elev = 0;
                if (x != MAP_W - 1) {
                    elev = g_map_elev[y * MAP_W + x + 1];
                }
                if (y != 0) {
                    elev += g_map_elev[(y - 1) * MAP_W + x + drift[x]];
                }
                elev >>= 1;

                if (x != MAP_W - 1 && drift[x + 1] != drift[x]) {
                    r = ovr17_rand_range(16);
                    if (r == 1) drift[x] = drift[x + 1];
                    else if (r == 2) drift[x + 1] = drift[x];
                }

                if (ovr17_rand_range(16) == 0) {
                    if (x != MAP_W - 1) {
                        cur_drift = (signed char)(drift[x + 1] + (int)ovr17_rand_range(2) * 2 - 1);
                        if (cur_drift < -1) cur_drift = -1;
                        if (cur_drift >  1) cur_drift =  1;
                        drift[x] = cur_drift;
                    }
                    if      (elev <  1) slope = (int)ovr17_rand_range(9)  - 2;
                    else if (elev < 22) slope = (int)ovr17_rand_range(8)  - 5;
                    else if (elev < 43) slope = (int)ovr17_rand_range(16) - 8;
                    else if (elev < 65) slope = (int)ovr17_rand_range(11) - 5;
                    else if (elev < 86) slope = (int)ovr17_rand_range(8)  - 4;
                    else                slope = (int)ovr17_rand_range(17) - 8;
                }

                if      (elev <  1) jitter = 11;
                else if (elev < 22) jitter = 5;
                else if (elev < 43) jitter = 15;
                else if (elev < 65) jitter = 5;
                else if (elev < 86) jitter = 19;
                else                jitter = 9;

                elev = slope + elev + ((int)ovr17_rand_range(jitter) - (jitter >> 1)) + 1;
                if (elev < -127) {
                    elev  = -127;
                    slope = abs(slope);
                }
                if (elev > 127) {
                    elev  = 127;
                    slope = -abs(slope);
                }
                g_map_elev[y * MAP_W + x] = (signed char)elev;
            }
        }
    }

    /* Clamp negatives to sea level (0) and choose triangle split diagonal */
    for (y = 0; y < MAP_H; y++) {
        for (x = 0; x < MAP_W; x++) {
            if (g_map_elev[y * MAP_W + x] < 0) {
                g_map_elev[y * MAP_W + x] = 0;
            }
            if (x != MAP_W - 1 && y != MAP_H) {
                d1 = abs((int)g_map_elev[(y + 1) * MAP_W + x] - (int)g_map_elev[y * MAP_W + x + 1]);
                d2 = abs((int)g_map_elev[y * MAP_W + x] - (int)g_map_elev[(y + 1) * MAP_W + x + 1]);
                if (d1 < d2) {
                    g_map_flags[y * MAP_W + x] |= 4;
                }
            }
        }
    }

    ovr09_mark_water_tris();
    ovr09_carve_rivers();
    ovr09_mark_water_tris();

    /* Scatter trees (0x3d..0x42) and rocks/features (0x67..0x6f) by elevation */
    for (y = 0; y < MAP_H - 1; y++) {
        for (x = 0; x < MAP_W - 1; x++) {
            if (g_map_elev[y * MAP_W + x] != 0 &&
                g_map_elev[y * MAP_W + x + 1] != 0 &&
                g_map_elev[(y + 1) * MAP_W + x] != 0 &&
                g_map_elev[(y + 1) * MAP_W + x] != 0 &&
                ovr09_get_water_mask(x, y) == 0) {
                elev = g_map_elev[y * MAP_W + x];
                if (elev > 0x6a) {
                    r = ovr17_rand_range(4);
                    if ((r == 2 || r == 3) && ovr10_tile_flat(x, y)) {
                        g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(9) + 0x67);
                    }
                } else if (elev > 0x55) {
                    r = ovr17_rand_range(4);
                    if (r == 1 && ovr10_tile_flat(x, y)) {
                        if (ovr17_rand_range(2) == 0) {
                            g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(6) + 0x3d);
                        } else {
                            g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(9) + 0x67);
                        }
                    } else if (r == 3 && ovr10_tile_flat(x, y)) {
                        g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(9) + 0x67);
                    }
                } else if (elev > 0x3f) {
                    if (ovr17_rand_range(4) == 3 && ovr10_tile_flat(x, y) &&
                        ovr17_rand_range(2) != 0) {
                        g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(9) + 0x67);
                    }
                } else if (elev > 0x2a) {
                    r = ovr17_rand_range(4);
                    if (r == 1) {
                        g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(6) + 0x3d);
                    } else if (r == 3 && ovr10_tile_flat(x, y)) {
                        g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(9) + 0x67);
                    }
                } else if (elev > 0x15) {
                    switch (ovr17_rand_range(4)) {
                        case 0:
                        case 1:
                        case 2:
                        case 3:
                            g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(6) + 0x3d);
                            break;
                    }
                } else {
                    r = ovr17_rand_range(4);
                    if (r == 2) {
                        g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(6) + 0x3d);
                    } else if (r == 3 && ovr10_tile_flat(x, y) && ovr17_rand_range(2) == 0) {
                        g_map_objs[x * MAP_H + y] = (word)(ovr17_rand_range(9) + 0x67);
                    }
                }
            }
        }
    }

    /* Place 2-tile ridge/cliff formations (0x92..0x96) */
    for (y = 1; y < MAP_H - 2; y++) {
        for (x = 1; x < MAP_W - 2; x++) {
            if (ovr17_rand_range(2) == 0 &&
                g_map_elev[y * MAP_W + x - 1] != 0 &&
                g_map_elev[(y + 1) * MAP_W + x - 1] != 0 &&
                g_map_elev[y * MAP_W + x] != 0 &&
                g_map_elev[(y + 1) * MAP_W + x] != 0 &&
                g_map_elev[y * MAP_W + x + 1] != 0 &&
                g_map_elev[(y + 1) * MAP_W + x + 1] != 0 &&
                g_map_elev[y * MAP_W + x] <= g_map_elev[y * MAP_W + x + 1] &&
                g_map_elev[y * MAP_W + x] <= g_map_elev[y * MAP_W + x - 1] &&
                g_map_elev[y * MAP_W + x] <= g_map_elev[(y - 1) * MAP_W + x] &&
                g_map_elev[y * MAP_W + x + 1] <= g_map_elev[(y - 1) * MAP_W + x + 1] &&
                g_map_elev[y * MAP_W + x] <= g_map_elev[(y + 1) * MAP_W + x] &&
                g_map_elev[y * MAP_W + x + 1] <= g_map_elev[(y + 1) * MAP_W + x + 1] &&
                ovr09_get_water_mask(x, y) == 0 &&
                ovr09_get_water_mask(x - 1, y) == 0 &&
                ovr10_tile_slope_class(x, y) == 2) {
                obj_id = g_map_objs[(x - 2) * MAP_H + y];
                tile_type = g_tile_defs[obj_id * 9];
                if (g_tile_class_tbl[(word)tile_type * 0x27] < 2 &&
                    ovr10_tile_slope_class(x, y) < 3) {
                    g_map_objs[(x - 1) * MAP_H + y] = (word)(ovr17_rand_range(5) + 0x92);
                    g_map_objs[x * MAP_H + y]       = 0;
                }
            }
        }
    }

    ovr09_mark_slopes();
}

/* 0x1697: Initialize first 248 (0xf8) base tile definitions (9 bytes each) */
void far ovr09_init_tile_defs(void)
{
    int i;

    for (i = 0; i < 0xf8; i++) {
        g_tile_defs[i * 9]     = (byte)i;
        g_tile_defs[i * 9 + 1] = 0xff;
        g_tile_defs[i * 9 + 2] = 0xff;
    }
}

/* 0x16ef: Allocate core world/map/unit tables and build projection tables */
void far ovr09_alloc_world(void)
{
    g_tile_defs = (byte far *)ovr17_alloc(0x2a30UL);
    setmem(g_tile_defs, 0x2a30, 0);
    ovr09_init_tile_defs();
    g_tile_def_count = 0xf8;

    g_map_objs  = (word far *)ovr17_alloc(0x4560UL);
    g_map_flags = (word far *)ovr17_alloc(0x4560UL);
    g_map_elev  = (signed char far *)ovr17_alloc(0x22b0UL);
    g_units     = ovr17_alloc(0x80e8UL);
    g_map_extra = ovr17_alloc(0x6541UL);

    ovr09_build_proj_tables();

    g_temp_alloc_count = 0;
    g_world_flag_909b  = 0;
    g_bar_state_9016   = 0xff;
}

/* 0x17e8: Precompute isometric viewport (432 squares) & minimap (36 squares) LUTs */
void far ovr09_build_proj_tables(void)
{
    byte scales[10] = { 16, 12, 6, 4, 2, 1, 1, 1, 1, 1 };
    int  row;
    word w_top, w_bot, half_top, half_bot;
    int  xl, xr, yl, yr, col_l, col_r;

    g_proj_sq_count = 0;
    for (row = 8; row >= 0; row--) {
        g_proj_row_start[row] = g_proj_sq_count;

        w_top = ((word)scales[row] * 0x30U) / 16U;
        w_bot = ((word)scales[row + 1] * 0x30U) / 16U;

        g_proj_y_bot[row] = (int)g_proj_y_tbl[row + 1] + (int)(((word)scales[row + 1] * 0x38U) / 16U);
        g_proj_y_top[row] = (int)g_proj_y_tbl[row]     + (int)(((word)scales[row]     * 0x38U) / 16U);

        half_top = ((word)scales[row]     * 0x27U) / 16U;
        half_bot = ((word)scales[row + 1] * 0x27U) / 16U;

        xl    = 0x75 - (int)half_top;
        col_l = 0;
        for (yl = 0x75 - (int)half_bot; (yl - (int)w_bot) + (int)half_bot + (int)w_bot > 11; yl -= (int)w_bot) {
            xl -= (int)w_top;
            col_l--;
        }
        g_proj_min_col[row] = col_l;

        xr    = 0x75 - (int)half_top;
        col_r = 0;
        for (yr = 0x75 - (int)half_bot; (int)w_bot + yr + (int)half_bot < 223; yr += (int)w_bot) {
            xr += (int)w_top;
            col_r++;
        }
        g_proj_max_col[row] = col_r;

        while (col_l < 0 || col_r >= 0) {
            if (col_l < 0) {
                if (g_proj_sq_count > 0x1afU) {
                    fatal_error(7);
                }
                g_proj_sq_y1[g_proj_sq_count]   = yl + (int)half_bot;
                g_proj_sq_y2[g_proj_sq_count]   = g_proj_sq_y1[g_proj_sq_count] + (int)w_bot;
                g_proj_sq_x1[g_proj_sq_count]   = xl + (int)half_top;
                g_proj_sq_x2[g_proj_sq_count]   = g_proj_sq_x1[g_proj_sq_count] + (int)w_top;
                g_proj_sq_col[g_proj_sq_count]  = col_l;
                g_proj_sq_side[g_proj_sq_count] = (col_l < -1) ? 0 : 1;
                g_proj_sq_count++;
                xl += (int)w_top;
                yl += (int)w_bot;
                col_l++;
            }
            if (col_r >= 0) {
                if (g_proj_sq_count > 0x1afU) {
                    fatal_error(7);
                }
                g_proj_sq_y1[g_proj_sq_count]   = yr + (int)half_bot;
                g_proj_sq_y2[g_proj_sq_count]   = g_proj_sq_y1[g_proj_sq_count] + (int)w_bot;
                g_proj_sq_x1[g_proj_sq_count]   = xr + (int)half_top;
                g_proj_sq_x2[g_proj_sq_count]   = g_proj_sq_x1[g_proj_sq_count] + (int)w_top;
                g_proj_sq_col[g_proj_sq_count]  = col_r;
                g_proj_sq_side[g_proj_sq_count] = (col_r < 1) ? 1 : 2;
                g_proj_sq_count++;
                xr -= (int)w_top;
                yr -= (int)w_bot;
                col_r--;
            }
        }
        g_proj_row_end[row] = g_proj_sq_count;
    }

    if (g_proj_sq_count != 0x1b0U) {
        printf("NEW MAXSQUARE %d \r", g_proj_sq_count);
        ovr01_wait_debug_key();
    }

    /* Minimap 3-row perspective projection table (36 squares) */
    g_mini_sq_count = 0;
    for (row = 2; row >= 0; row--) {
        g_mini_row_start[row] = g_mini_sq_count;

        w_top = ((word)scales[row]     * 0x30U) / 0x30U;
        w_bot = ((word)scales[row + 1] * 0x30U) / 0x30U;

        g_mini_y_bot[row] = (int)g_mini_y_tbl[row + 1] + (int)(((word)scales[row + 1] * 0x3cU) / 0x30U);
        g_mini_y_top[row] = (int)g_mini_y_tbl[row]     + (int)(((word)scales[row]     * 0x3cU) / 0x30U);

        half_top = ((word)scales[row]     * 0x27U) / 0x30U;
        half_bot = ((word)scales[row + 1] * 0x27U) / 0x30U;

        xr    = 0x111 - (int)half_top;
        col_l = 0;
        for (yr = 0x111 - (int)half_bot; (yr - (int)w_bot) + (int)half_bot + (int)w_bot > 0xee; yr -= (int)w_bot) {
            xr -= (int)w_top;
            col_l--;
        }
        for (; col_l < 0; col_l++) {
            if (g_mini_sq_count > 0x23U) {
                fatal_error(8);
            }
            g_mini_sq_y1[g_mini_sq_count]   = yr + (int)half_bot;
            g_mini_sq_y2[g_mini_sq_count]   = g_mini_sq_y1[g_mini_sq_count] + (int)w_bot;
            g_mini_sq_x1[g_mini_sq_count]   = xr + (int)half_top;
            g_mini_sq_x2[g_mini_sq_count]   = g_mini_sq_x1[g_mini_sq_count] + (int)w_top;
            g_mini_sq_col[g_mini_sq_count]  = col_l;
            g_mini_sq_side[g_mini_sq_count] = (col_l < -1) ? 0 : 1;
            g_mini_sq_count++;
            xr += (int)w_top;
            yr += (int)w_bot;
        }

        xr    = 0x111 - (int)half_top;
        col_r = 0;
        for (yr = 0x111 - (int)half_bot; (int)w_bot + yr + (int)half_bot < 0x135; yr += (int)w_bot) {
            xr += (int)w_top;
            col_r++;
        }
        for (; col_r >= 0; col_r--) {
            if (g_mini_sq_count > 0x23U) {
                fatal_error(8);
            }
            g_mini_sq_y1[g_mini_sq_count]   = yr + (int)half_bot;
            g_mini_sq_y2[g_mini_sq_count]   = g_mini_sq_y1[g_mini_sq_count] + (int)w_bot;
            g_mini_sq_x1[g_mini_sq_count]   = xr + (int)half_top;
            g_mini_sq_x2[g_mini_sq_count]   = g_mini_sq_x1[g_mini_sq_count] + (int)w_top;
            g_mini_sq_col[g_mini_sq_count]  = col_r;
            g_mini_sq_side[g_mini_sq_count] = (col_r < 1) ? 1 : 2;
            g_mini_sq_count++;
            xr -= (int)w_top;
            yr -= (int)w_bot;
        }
        g_mini_row_end[row] = g_mini_sq_count;
    }

    if (g_mini_sq_count != 0x24U) {
        printf("NEW SMAXSQUARE %d \r", g_mini_sq_count);
        ovr01_wait_debug_key();
    }
}

/* 0x1f1d: Return 1 if tile (x, y) is non-zero land elevation */
byte far ovr09_tile_is_land(int x, int y)
{
    if (g_map_elev[y * MAP_W + x] == 0 ||
        g_map_elev[y * MAP_W + x + 1] == 0 ||
        g_map_elev[(y + 1) * MAP_W + x] == 0 ||
        g_map_elev[(y + 1) * MAP_W + x] == 0) {
        return 0;
    }
    return 1;
}

/* 0x1fa9: Reset active unit count to 0 */
void far ovr09_clear_units(void)
{
    g_unit_count = 0;
}

/* 0x1fba: Free per-session dynamic allocations and temp string ring */
void far ovr09_free_temp_buffers(void)
{
    int i;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        ovr17_free(g_temp_allocs[i]);
    }
    g_temp_alloc_count = 0;

    if (g_temp_buf_7e3 != NULL)  ovr17_free(g_temp_buf_7e3);
    if (g_temp_buf_7e7 != NULL)  ovr17_free(g_temp_buf_7e7);
    if (g_temp_buf_1d05 != NULL) ovr17_free(g_temp_buf_1d05);
    g_temp_buf_1d05 = NULL;
    g_temp_buf_7e3  = NULL;
    g_temp_buf_7e7  = NULL;

    ovr17_flush_msg();

    if (g_temp_buf_434 != NULL) {
        ovr17_free(g_temp_buf_434);
    }
    g_temp_buf_434 = NULL;
    ovr08_reset_cursor_drawn();
}

/* 0x20ee: Purge audio and free session temp buffers */
void far ovr09_reset_session(void)
{
    ovr11_purge_sound(1);
    ovr09_free_temp_buffers();
}

/* 0x2101: Reset all kingdom/world state and generate a new map */
void far ovr09_new_game_world(void)
{
    byte pal[768];
    void far *pal_src;

    g_tile_def_count = 0xf8;
    ovr09_init_tile_defs();
    g_world_flag_9096 = 0;
    ovr09_reset_session();

    g_temp_alloc_count = 0;
    g_world_flag_90e5  = 0;
    g_world_flag_90e3  = 5;
    g_world_flag_90e4  = 0;
    g_world_flag_91df  = 0;
    g_world_state_906f = 0;
    g_world_state_906e = 0;
    g_world_state_906d = 0;
    g_world_state_906b = 0;
    g_world_state_9069 = 0;
    g_world_flag_9210  = 0;

    g_season_idx = (byte)(ovr17_rand_range(4) * 3);
    if (g_suppress_msgs == 0) {
        g_river_count = (byte)ovr17_rand_range(40);
    } else {
        g_season_idx  = 0;
        g_river_count = 20;
    }

    ovr09_gen_map();
    ovr14_init_regions();
    ovr09_clear_units();
    ovr24_reset_world_sim();

    g_map_seed_y       = 0x48;
    g_map_seed_x       = 0x1e;
    g_game_in_progress = 1;
    g_state_4a14       = 0;
    g_state_4a12       = 0;
    g_world_state_9067 = 0;
    memset(g_world_arr_92cd, 0, 2);
    g_world_state_92cc = 0;
    g_state_6a86       = 0;
    g_state_6a88       = 0;
    g_world_state_92ca = 0;
    g_common_fund      = 0;
    g_state_8991       = 0;
    g_hud_dirty        = 0;
    g_state_693a       = 0;
    g_world_state_92c8 = 0;

    if (g_difficulty > 2) {
        g_world_state_91e6 = 2;
    }
    g_world_state_91e4 = 0;
    g_world_state_92c6 = 0;
    g_world_state_91e2 = 0;

    pal_src = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(pal_src, pal);
    if (g_suppress_msgs == 0) {
        ovr00_set_palette(pal);
    }
    ovr21_reset_kingdom_ui();
}

/* 0x233e: Bounds-checked elevation lookup */
byte far ovr09_get_elev(int x, int y)
{
    if (x >= 0 && x < MAP_W && y >= 0 && y < MAP_H) {
        return (byte)g_map_elev[y * MAP_W + x];
    }
    return 0;
}

/* 0x237a: Bounds-checked elevation write */
void far ovr09_set_elev(int x, int y, byte val)
{
    if (x >= 0 && x < MAP_W && y >= 0 && y < MAP_H) {
        g_map_elev[y * MAP_W + x] = (signed char)val;
    }
}

/* 0x23b5: Bounds-checked water mask lookup (bits 0..1 of g_map_flags) */
byte far ovr09_get_water_mask(int x, int y)
{
    if (x >= 0 && x < MAP_W && y >= 0 && y < MAP_H) {
        return (byte)(g_map_flags[y * MAP_W + x] & 3);
    }
    return 0;
}

/* 0x23f9: Sum elevation of 4 corners of tile (x, y) */
int far ovr09_quad_elev_sum(int x, int y)
{
    return (int)ovr09_get_elev(x, y) +
           (int)ovr09_get_elev(x + 1, y) +
           (int)ovr09_get_elev(x, y + 1) +
           (int)ovr09_get_elev(x + 1, y + 1);
}

/* 0x2452: Check if stepping into (x, y) from dir avoids touching existing water */
int far ovr09_river_dir_clear(int x, int y, byte dir)
{
    byte d;

    for (d = 0; d < 4; d++) {
        if (d != (byte)(dir ^ 2) &&
            ovr09_get_water_mask(x + g_dir_dx[d], y + g_dir_dy[d]) != 0) {
            return 0;
        }
    }
    return 1;
}

/* 0x24c3: Choose next downhill direction for river carving */
byte far ovr09_pick_river_dir(int x, int y, char prev_dir, byte far *turn_dir, byte far *turn_cnt)
{
    word best_clean_elev, best_any_elev, cand_elev;
    byte best_clean = 0xff, best_any = 0xff, any_clean = 0xff, fallback = 0xff;
    byte start_dir, d, turn;

    best_clean_elev = (word)(ovr09_quad_elev_sum(x, y) + 20);
    best_any_elev   = best_clean_elev;
    start_dir       = (byte)ovr17_rand_range(4);
    d               = start_dir;

    do {
        turn = (byte)((d - (byte)prev_dir) & 3);
        if (turn != 2 && (*turn_cnt < 2 || *turn_dir != turn)) {
            fallback  = d;
            cand_elev = (word)ovr09_quad_elev_sum(x + g_dir_dx[d], y + g_dir_dy[d]);
            if (cand_elev <= best_any_elev) {
                best_any      = d;
                best_any_elev = cand_elev;
            }
            if (ovr09_river_dir_clear(x + g_dir_dx[d], y + g_dir_dy[d], d)) {
                any_clean = d;
                if (cand_elev <= best_clean_elev) {
                    best_clean      = d;
                    best_clean_elev = cand_elev;
                }
            }
        }
        d = (byte)((d + 1) & 3);
    } while (d != start_dir);

    if      (best_clean != 0xff) d = best_clean;
    else if (any_clean  != 0xff) d = any_clean;
    else if (best_any   != 0xff) d = best_any;
    else                         d = fallback;

    turn = (byte)((d - (byte)prev_dir) & 3);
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

/* 0x2651: Mark water triangle flags for a single tile (x, y) */
void far ovr09_mark_water_cell(int x, int y)
{
    word far *flag = &g_map_flags[y * MAP_W + x];
    signed char far *el = &g_map_elev[y * MAP_W + x];

    if ((*flag & 4) == 0) {
        if (el[0] == 0 && el[MAP_W + 1] == 0 && el[MAP_W] == 0) {
            *flag |= 1;
        }
        if (el[0] == 0 && el[MAP_W + 1] == 0 && el[1] == 0) {
            *flag |= 2;
        }
    } else {
        if (el[MAP_W] == 0 && el[1] == 0 && el[0] == 0) {
            *flag |= 1;
        }
        if (el[MAP_W] == 0 && el[1] == 0 && el[MAP_W + 1] == 0) {
            *flag |= 2;
        }
    }
}

/* 0x2883: Carve g_river_count rivers downhill toward the sea */
void far ovr09_carve_rivers(void)
{
    byte river_bits[16] = { 3, 6, 0, 1, 5, 3, 1, 0, 0, 2, 3, 5, 2, 0, 6, 3 };
    byte corner_lut[8]  = { 0, 1, 1, 2, 2, 3, 3, 0 };
    int  r, x, y;
    byte min_e, e1, e2, cur_dir, next_dir;
    byte turn_dir, turn_cnt;

    for (r = 0; r < (int)g_river_count; r++) {
        x = (int)ovr17_rand_range(MAP_W - 1);
        y = (int)ovr17_rand_range(MAP_H - 1);

        min_e = 100;
        e1 = ovr09_get_elev(x, y);         if (e1 < min_e) min_e = e1;
        e1 = ovr09_get_elev(x + 1, y);     if (e1 < min_e) min_e = e1;
        e1 = ovr09_get_elev(x, y + 1);     if (e1 < min_e) min_e = e1;
        e1 = ovr09_get_elev(x + 1, y + 1); if (e1 < min_e) min_e = e1;

        ovr09_set_elev(x, y, min_e);
        ovr09_set_elev(x + 1, y, min_e);
        ovr09_set_elev(x, y + 1, min_e);
        ovr09_set_elev(x + 1, y + 1, min_e);

        if (min_e == 0) {
            ovr09_mark_water_cell(x, y);
            ovr09_mark_water_cell(x - 1, y);
            ovr09_mark_water_cell(x + 1, y);
            ovr09_mark_water_cell(x, y - 1);
            ovr09_mark_water_cell(x, y + 1);
        }

        turn_dir = 0;
        turn_cnt = 0;
        cur_dir  = (byte)ovr17_rand_range(4);

        while (x >= 0 && x < MAP_W - 1 && y >= 0 && y < MAP_H - 1) {
            if (g_map_elev[y * MAP_W + x] == 0 &&
                g_map_elev[y * MAP_W + x + 1] == 0 &&
                g_map_elev[(y + 1) * MAP_W + x] == 0 &&
                g_map_elev[(y + 1) * MAP_W + x + 1] == 0) {
                break;
            }
            if ((g_map_flags[y * MAP_W + x] & 3) == 3) {
                break;
            }
            if ((g_map_flags[y * MAP_W + x] & 3) != 0) {
                g_map_flags[y * MAP_W + x] |= 3;
            }

            next_dir = ovr09_pick_river_dir(x, y, (char)cur_dir, &turn_dir, &turn_cnt);
            if (next_dir == 0xff || cur_dir == (byte)(next_dir ^ 2) ||
                river_bits[(word)cur_dir * 4 + (word)next_dir] == 0) {
                break;
            }

            g_map_flags[y * MAP_W + x] &= 0xfffbU;
            g_map_flags[y * MAP_W + x] |= (word)river_bits[(word)cur_dir * 4 + (word)next_dir];

            e1 = ovr09_get_elev(x + (corner_lut[cur_dir * 2] & 1),
                                y + (corner_lut[cur_dir * 2] >> 1));
            e2 = ovr09_get_elev(x + (corner_lut[cur_dir * 2 + 1] & 1),
                                y + (corner_lut[cur_dir * 2 + 1] >> 1));
            if (e1 < min_e) min_e = e1;
            if (e2 < min_e) min_e = e2;

            ovr09_set_elev(x + (corner_lut[next_dir * 2] & 1),
                           y + (corner_lut[next_dir * 2] >> 1), min_e);
            ovr09_set_elev(x + (corner_lut[next_dir * 2 + 1] & 1),
                           y + (corner_lut[next_dir * 2 + 1] >> 1), min_e);

            if (min_e == 0) {
                ovr09_mark_water_cell(x, y);
                ovr09_mark_water_cell(x - 1, y);
                ovr09_mark_water_cell(x + 1, y);
                ovr09_mark_water_cell(x, y - 1);
                ovr09_mark_water_cell(x, y + 1);
            }

            x += g_dir_dx[next_dir];
            y += g_dir_dy[next_dir];
            cur_dir = next_dir;
        }
    }
}

/* 0x2d36: Precompute steep-slope impassability bits (bits 4..7) in g_map_flags */
void far ovr09_mark_slopes(void)
{
    int x, y;
    byte d;

    for (x = 0; x < MAP_W; x++) {
        for (y = 0; y < MAP_H; y++) {
            for (d = 0; d < 4; d++) {
                if (ovr23_edge_steep(x, y, d) != 0) {
                    g_map_flags[y * MAP_W + x] |= (word)(0x10U << d);
                }
            }
        }
    }
}

/* 0x2d9e: Build 256-byte monochrome/shading color remap table from palette */
void far ovr09_build_remap_lut(void)
{
    byte ramp[12] = { 1, 223, 222, 221, 2, 3, 4, 5, 6, 7, 8, 0 };
    byte far *pal;
    word max_c;
    int  i;

    if (g_remap_lut == NULL) {
        g_remap_lut = (byte far *)ovr17_alloc(256UL);
    }

    pal = (byte far *)ovr17_load_res(g_pal_entry);
    g_remap_lut[0] = 0;

    for (i = 1; i < 256; i++) {
        max_c = pal[i * 3];
        if (pal[i * 3 + 1] > max_c) max_c = pal[i * 3 + 1];
        if (pal[i * 3 + 2] > max_c) max_c = pal[i * 3 + 2];
        g_remap_lut[i] = ramp[(max_c * 11U) >> 6];
    }
}

/* 0x2e9a: Strip spaces and lowercase answer string in-place */
void far ovr09_normalize_answer(char far *str)
{
    int r, w;

    if (str == NULL) {
        return;
    }
    w = 0;
    for (r = 0; str[r] != '\0'; r++) {
        if (str[r] != ' ') {
            str[w++] = (char)tolower(str[r]);
        }
    }
    str[w] = '\0';
}

/* 0x2ee2: Original manual word lookup check */
void far ovr09_check_manual(void)
{
    char msg[80];
    byte idx, tries;
    char far *hint;
    char far *input;

    if (g_cp_passed != 0) {
        return;
    }

    idx = (byte)ovr17_rand_range(25);
    for (tries = 0; tries <= 3; tries++) {
        ovr16_clear_dialog();

        g_text_x = 0x16;
        g_text_y = 0x0c;
        ovr02_draw_line("Stronghold copy protection.", g_font, 0xde, 8);

        g_text_x = 0x16;
        g_text_y = 0x2f;
        ovr02_draw_line(
            ovr17_vsprintf_ret(msg, "Turn to page #%d of the manual.", (int)g_cp_pages[idx]),
            g_font, 0xde, 8);

        g_text_x = 0x16;
        g_text_y = 0x43;
        ovr02_draw_line(
            ovr17_vsprintf_ret(msg, "Including titles, count to line #%d.", (int)g_cp_lines[idx]),
            g_font, 0xde, 8);

        g_text_x = 0x16;
        g_text_y = 0x57;
        ovr02_draw_line("Enter the first word.", g_font, 0xde, 8);

        hint = (char far *)ovr17_alloc(2UL);
        hint[0] = g_cp_words[idx][0];
        hint[1] = '\0';

        input = ovr16_prompt_text(0, 0, 6, hint);
        ovr09_normalize_answer(input);

        if (g_dialog_cancelled != 0) {
            if (g_game_in_progress != 0) {
                ovr19_auto_save(0);
            }
            fatal_error(0);
        }

        if (input != NULL && stricmp(input, g_cp_words[idx]) == 0) {
            ovr17_free(input);
            ovr16_clear_dialog();
            g_cp_passed = 1;
            return;
        }
    }

    if (g_game_in_progress != 0) {
        ovr19_auto_save(0);
    }
    fatal_error(0);
}
