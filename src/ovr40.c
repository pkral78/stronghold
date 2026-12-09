/*
 * OVR_40: VGA palette cross-fades & 5-layer parallax scrolling promotion/cutscene
 *         banner engine.
 * Original STRONG.EXE overlay 40 (seg[69], 2,939 bytes, 8 functions).
 */
#include <dos.h>
#include <mem.h>
#include <stdio.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Draw centered banner text line (with optional shorter fallback string) */
void far ovr40_draw_banner_line(char far *text, char far *short_text, byte line, byte color)
{
    int w;

    g_msg_active = 1;
    g_vga_seg = 0xA000U;
    if (!g_suppress_msgs) {
        g_text_x = 0;
        g_text_y = (word)line * 11U + 152U;
        w = ovr02_measure_str(text, g_font);
        if (short_text == NULL || w < 320) {
            g_text_x += (word)(320 - w) >> 1;
        } else {
            text = short_text;
            w = ovr02_measure_str(short_text, g_font);
            if (w < 320) {
                g_text_x += (word)(320 - w) >> 1;
            }
        }
        g_font_mode = 1;
        ovr02_draw_clipped(text, g_font, 319, color);
        g_font_mode = 0;
    } else {
        ovr42_draw_subtitle_alt(text, line);
    }
}

/* 0x011e: Fade VGA palette down from pal to black over 11 BIOS ticks */
void far ovr40_fade_out(byte far *pal)
{
    byte tmp[768];
    dword tick;
    int step, i;

    tick = *g_bios_ticks;
    for (step = 10; step >= 0; step--) {
        for (i = 0; i < 768; i++) {
            tmp[i] = (byte)(((word)pal[i] * (word)step) / 10U);
        }
        ovr00_set_palette(tmp);
        while (*g_bios_ticks == tick) {
        }
        tick = *g_bios_ticks;
    }
}

/* 0x01ac: Fade VGA palette up from black to pal over 11 BIOS ticks */
void far ovr40_fade_in(byte far *pal)
{
    byte tmp[768];
    dword tick;
    word step, i;

    tick = *g_bios_ticks;
    for (step = 0; step <= 10; step++) {
        for (i = 0; i < 768; i++) {
            tmp[i] = (byte)(((word)pal[i] * step) / 10U);
        }
        ovr00_set_palette(tmp);
        while (*g_bios_ticks == tick) {
        }
        tick = *g_bios_ticks;
    }
}

/* 0x023a: Load cutscene palette and merge shared banner/button palette tail */
byte far * far ovr40_load_scene_pal(byte scene)
{
    byte tail[207];
    byte far *p;

    p = (byte far *)ovr17_load_res(g_scene_sprites[0]);
    memmove(tail, p + 0x231, 0xCF);
    p = (byte far *)ovr17_load_res(g_pal_entry);
    memmove(tail + 0xAB, p + 0x2AC, 0x0C);
    if (scene == 4) {
        p = (byte far *)ovr17_load_res(g_scene_sprites[27]);
    } else {
        p = (byte far *)ovr17_load_res(g_scene_sprites[1 + scene]);
    }
    memmove(p + 0x231, tail, 0xCF);
    return p;
}

/* 0x0317: Fade the active seasonal game palette out (dir==0) or in (dir!=0) */
void far ovr40_fade_game(int dir)
{
    byte pal[768];
    void far *raw_pal;

    raw_pal = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(raw_pal, pal);
    if ((char)dir == 0) {
        ovr40_fade_out(pal);
    } else {
        ovr40_fade_in(pal);
    }
}

/* 0x0373: Composite 5-layer parallax panorama into rect->seg and copy to VGA */
void far ovr40_draw_parallax(byte scene, int scroll_x, RectSeg far *rect)
{
    ovr06_blit_rle(g_scene_sprites[7 + scene], 0, rect->seg);
    ovr06_blit_clipped(g_scene_sprites[11 + scene], -(scroll_x >> 1), 0, rect, 0);
    ovr06_blit_clipped(g_scene_sprites[15 + scene], 220 - (scroll_x >> 1), 0, rect, 0);
    ovr06_blit_clipped(g_scene_sprites[19 + scene], -scroll_x, 0, rect, 0);
    ovr06_blit_clipped(g_scene_sprites[23 + scene], 280 - scroll_x, 0, rect, 0);
    ovr10_copy_rect(rect);
}

/* 0x047f: Drain keyboard buffer and wait until all mouse buttons are released */
void far ovr40_flush_input(void)
{
    byte had_key;

    do {
        had_key = (byte)ovr00_kbhit();
        if (had_key) {
            ovr01_wait_debug_key();
        }
    } while (ovr00_mouse_buttons() != 0 || had_key != 0);
    g_wait_aborted = 0;
    g_mouse_mbtn_flag = 0;
}

/* 0x04c6: Run scrolling promotion/victory/defeat cutscene banner */
byte far ovr40_show_promotion(int scene_arg, char far *lord_name, char far *title, byte mode)
{
    char *lines[15] = {
        "On this day it was declared to all the Realms",
        "that %s shall henceforth hold the rank of",
        "%s, in recognition of valor on the field of battle.",
        "%s, in recognition for city management.",
        "Your desire to destroy him and",
        "gain revenge inspires you to new heights",
        "You will be promoted to ever-greater ranks",
        "of nobility. You will truly be the master",
        "of your...",
        "Your desire to destroy him and gain revenge",
        "inspired you to seek a life of glory and",
        "adventure.",
        "%s stronghold destroyed",
        "Congratulations, you have achieved your objective.",
        "of adventure and glory."
    };
    char *short_lines[4] = {
        "",
        "that %s shall hold the rank of",
        "%s, for valor in battle.",
        "%s, for city management."
    };
    RectSeg view_rect = { 0, 0, 319, 143, 0xA000U };
    char buf2[256];
    char buf1[256];
    byte scene;
    signed char step;
    byte frames_left;
    byte aborted;
    byte far *pal;
    void far *off_raw;
    dword tick;
    int scroll_x;
    int mx, my;
    word key;

    scene = (byte)scene_arg;
    aborted = 0;
    ovr11_stop_all();
    ovr40_flush_input();
    ovr01_clear_card_bg();
    g_cursor_enabled = 0;

    off_raw = ovr17_alloc(0xFA0FUL);
    view_rect.seg = FP_SEG(ovr03_align_seg(off_raw));

    if (!g_suppress_msgs) {
        ovr40_fade_game(0);
    }
    g_cursor_busy = 1;
    ovr00_fill_rect(0, 0, 319, 199, 0xEC, 0xA000U);
    ovr06_blit_rle(g_scene_sprites[6], 0xB400U, 0xA000U);

    step = (scene == 2) ? 2 : -2;
    if (scene == 4) {
        ovr06_blit_rle(g_res_9358[1], 0, 0xA000U);
    } else if (step < 0) {
        ovr40_draw_parallax(scene, 0xEF, &view_rect);
    } else {
        ovr40_draw_parallax(scene, 0, &view_rect);
    }

    pal = ovr40_load_scene_pal(scene);
    if (mode == 4) {
        g_midi_loop_track = 0x44;
    } else if (mode == 0 || mode == 6) {
        g_midi_loop_track = 0x21;
    } else {
        g_midi_loop_track = 0x2D;
    }
    ovr11_play_music((byte)g_midi_loop_track, 0);
    ovr40_fade_in(pal);

    if (mode == 2) {
        ovr40_draw_banner_line(lines[4], lines[4], 0, 0xF2);
        ovr40_draw_banner_line(lines[5], lines[5], 1, 0xF2);
        ovr40_draw_banner_line(lines[14], lines[5], 2, 0xF2);
    } else if (mode == 3) {
        ovr40_draw_banner_line(lines[6], lines[6], 0, 0xF2);
        ovr40_draw_banner_line(lines[7], lines[7], 1, 0xF2);
        ovr40_draw_banner_line(lines[8], lines[8], 2, 0xF2);
    } else if (mode == 4 || mode == 6) {
        ovr15_format_lord_name(buf2, lord_name);
        ovr40_draw_banner_line(ovr17_vsprintf_ret(buf1, lines[12], buf2), NULL, 1, 0xF2);
    } else if (mode == 5) {
        ovr15_format_lord_name(buf2, lord_name);
        ovr40_draw_banner_line(ovr17_vsprintf_ret(buf1, lines[12], buf2), NULL, 0, 0xF2);
        ovr40_draw_banner_line(lines[13], NULL, 1, 0xF2);
    } else {
        ovr40_draw_banner_line(lines[0], lines[0], 0, 0xF2);
        ovr40_draw_banner_line(
            ovr17_vsprintf_ret(buf1, lines[1], lord_name),
            ovr17_vsprintf_ret(buf2, short_lines[1], lord_name),
            1, 0xF2);
        ovr40_draw_banner_line(
            ovr17_vsprintf_ret(buf1, lines[2 + mode], title),
            ovr17_vsprintf_ret(buf2, short_lines[2 + mode], title),
            2, 0xF2);
    }

    ovr40_flush_input();
    ovr08_clear_mouse_buttons();
    tick = *g_bios_ticks;

    if (scene == 4) {
        if (ovr02_wait_ticks(180UL) > 1) {
            aborted = 2;
        }
    } else {
        scroll_x = (step < 0) ? 0xEE : 1;
        frames_left = 119;
        while (frames_left-- != 0) {
            if (scroll_x == 100 && mode == 2) {
                ovr06_blit_rle(g_scene_sprites[6], 0xB400U, 0xA000U);
                ovr40_draw_banner_line(lines[9], lines[9], 0, 0xF2);
                ovr40_draw_banner_line(lines[10], lines[10], 1, 0xF2);
                ovr40_draw_banner_line(lines[11], lines[11], 2, 0xF2);
            }
            ovr40_draw_parallax(scene, scroll_x, &view_rect);
            if (ovr00_kbhit()) {
                key = ovr01_wait_debug_key();
                if (key == 0x011B) {
                    aborted = 2;
                    break;
                }
                if (key == 0x1C0D) {
                    break;
                }
            }
            if (ovr08_read_mouse_buttons() != 0) {
                break;
            }
            if (g_wait_aborted != 0) {
                aborted = 2;
                break;
            }
            do {
                ovr11_poll_sound();
            } while (*g_bios_ticks == tick);
            tick = *g_bios_ticks;
            scroll_x += step;
        }

        if (step <= 0) {
            ovr40_draw_parallax(scene, 0, &view_rect);
        } else {
            ovr40_draw_parallax(scene, 0xEF, &view_rect);
        }
        ovr40_flush_input();
        g_wait_aborted = 0;

        if (mode == 2 || mode == 3) {
            g_msg_start_tick = *g_bios_ticks;
            if (aborted == 0) {
                aborted = ovr02_wait_ticks(72UL);
            }
        } else {
            ovr06_blit_rle(g_scene_sprites[5], 0xE908U, 0xA000U);
            g_cursor_drawn = 0;
            ovr08_show_cursor(&g_screen_rect);
            for (;;) {
                ovr11_poll_sound();
                if (ovr08_poll_mouse(&mx, &my) != 0 &&
                    mx > 135 && my > 185 && mx < 214 && my < 198) {
                    break;
                }
                if (g_wait_aborted != 0) {
                    aborted = 2;
                    break;
                }
                if (ovr00_kbhit()) {
                    key = ovr01_wait_debug_key();
                    if (key == 0x011B) {
                        aborted = 2;
                        break;
                    }
                    if (key == 0x1C0D) {
                        break;
                    }
                }
            }
        }
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr08_reset_cursor_drawn();
    ovr17_free(off_raw);
    pal = ovr40_load_scene_pal(scene);
    ovr40_fade_out(pal);
    ovr11_stop_all();
    g_midi_loop_track = -1;
    ovr09_draw_backdrop();
    if (!g_suppress_msgs) {
        ovr40_fade_game(1);
    }
    ovr28_redraw_world();
    ovr41_redraw_all();
    ovr08_show_cursor(&g_screen_rect);
    return aborted;
}
