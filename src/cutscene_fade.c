/*
 * cutscene_fade.c: VGA palette cross-fades & 5-layer parallax scrolling
 *                  promotion/cutscene banner engine.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

/* Draw centered banner text line (with optional shorter fallback string) */
void ovr40_draw_banner_line(char *text, char *short_text, u8 line, u8 color)
{
    i16 w;

    g_msg_active = 1;
    g_vga_fb = g_screen_fb;
    if (!g_suppress_msgs) {
        g_text_x = 0;
        g_text_y = (u16)((u16)line * 11U + 152U);
        w = ovr02_measure_str(text, (u8 *)g_font);
        if (short_text == NULL || w < 320) {
            g_text_x = (u16)(g_text_x + ((u16)(320 - w) >> 1));
        } else {
            text = short_text;
            w = ovr02_measure_str(short_text, (u8 *)g_font);
            if (w < 320) {
                g_text_x = (u16)(g_text_x + ((u16)(320 - w) >> 1));
            }
        }
        g_font_mode = 1;
        ovr02_draw_clipped(text, g_font, 319, color);
        g_font_mode = 0;
        plat_video_present();
    } else {
        ovr42_draw_subtitle_alt(text, line);
    }
}

/* Fade VGA palette down from pal to black over 11 timer ticks */
void ovr40_fade_out(u8 *pal)
{
    u8 tmp[768];
    u32 tick;
    i16 step, i;

    tick = plat_ticks();
    for (step = 10; step >= 0; step--) {
        for (i = 0; i < 768; i++) {
            tmp[i] = (u8)(((u16)pal[i] * (u16)step) / 10U);
        }
        plat_video_set_palette(tmp);
        plat_video_present();
        while (plat_ticks() == tick) {
        }
        tick = plat_ticks();
    }
}

/* Fade VGA palette up from black to pal over 11 timer ticks */
void ovr40_fade_in(u8 *pal)
{
    u8 tmp[768];
    u32 tick;
    u16 step, i;

    tick = plat_ticks();
    for (step = 0; step <= 10U; step++) {
        for (i = 0; i < 768U; i++) {
            tmp[i] = (u8)(((u16)pal[i] * step) / 10U);
        }
        plat_video_set_palette(tmp);
        plat_video_present();
        while (plat_ticks() == tick) {
        }
        tick = plat_ticks();
    }
}

/* Load cutscene palette and merge shared banner/button palette tail */
u8 *ovr40_load_scene_pal(u8 scene)
{
    u8 tail[207];
    u8 *p;

    p = (u8 *)ovr17_load_res(g_scene_sprites[0]);
    memmove(tail, p + 0x231, 0xCF);
    p = (u8 *)ovr17_load_res(g_pal_entry);
    memmove(tail + 0xAB, p + 0x2AC, 0x0C);
    if (scene == 4U) {
        p = (u8 *)ovr17_load_res(g_scene_sprites[27]);
    } else {
        p = (u8 *)ovr17_load_res(g_scene_sprites[1 + scene]);
    }
    memmove(p + 0x231, tail, 0xCF);
    return p;
}

/* Fade the active seasonal game palette out (dir==0) or in (dir!=0) */
void ovr40_fade_game(i16 dir)
{
    u8 pal[768];
    void *raw_pal;

    raw_pal = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(raw_pal, pal);
    if ((char)dir == 0) {
        ovr40_fade_out(pal);
    } else {
        ovr40_fade_in(pal);
    }
}

/* Composite 5-layer parallax panorama into rect->fb and copy to screen */
void ovr40_draw_parallax(u8 scene, i16 scroll_x, RectBuf *rect)
{
    ovr06_blit_rle(g_scene_sprites[7 + scene], 0, rect->fb);
    ovr06_blit_clipped(g_scene_sprites[11 + scene], (i16)(-(scroll_x >> 1)), 0, rect, 0);
    ovr06_blit_clipped(g_scene_sprites[15 + scene], (i16)(220 - (scroll_x >> 1)), 0, rect, 0);
    ovr06_blit_clipped(g_scene_sprites[19 + scene], (i16)(-scroll_x), 0, rect, 0);
    ovr06_blit_clipped(g_scene_sprites[23 + scene], (i16)(280 - scroll_x), 0, rect, 0);
    ovr10_copy_rect(rect);
    plat_video_present();
}

/* Drain keyboard buffer and wait until all mouse buttons are released */
void ovr40_flush_input(void)
{
    u8 had_key;

    do {
        had_key = (u8)(plat_kbhit() ? 1 : 0);
        if (had_key) {
            (void)ovr01_wait_debug_key();
        }
    } while (ovr08_read_mouse_buttons() != 0 || had_key != 0);
    g_wait_aborted = 0;
    g_mouse_mbtn_flag = 0;
}

/* Run scrolling promotion/victory/defeat cutscene banner */
u8 ovr40_show_promotion(i16 scene_arg, char *lord_name, char *title, u8 mode)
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
    RectBuf view_rect = { 0, 0, 319, 143, g_screen_fb };
    char buf2[256];
    char buf1[256];
    u8 scene;
    i8 step;
    u8 frames_left;
    u8 aborted;
    u8 *pal;
    void *off_raw;
    u32 tick;
    i16 scroll_x;
    i16 mx, my;
    u16 key;

    scene = (u8)scene_arg;
    aborted = 0;
    ovr11_stop_all();
    ovr40_flush_input();
    ovr01_clear_card_bg();
    g_cursor_enabled = 0;

    off_raw = ovr17_alloc(0xFA0FUL);
    view_rect.fb = (u8 *)off_raw;

    if (!g_suppress_msgs) {
        ovr40_fade_game(0);
    }
    g_cursor_busy = 1;
    ovr00_fill_rect(0, 0, 319, 199, 0xEC, g_screen_fb);
    ovr06_blit_rle(g_scene_sprites[6], 0xB400U, g_screen_fb);

    step = (scene == 2U) ? 2 : -2;
    if (scene == 4U) {
        ovr06_blit_rle(g_res_9358[1], 0, g_screen_fb);
        plat_video_present();
    } else if (step < 0) {
        ovr40_draw_parallax(scene, 0xEF, &view_rect);
    } else {
        ovr40_draw_parallax(scene, 0, &view_rect);
    }

    pal = ovr40_load_scene_pal(scene);
    if (mode == 4U) {
        g_midi_loop_track = 0x44;
    } else if (mode == 0 || mode == 6U) {
        g_midi_loop_track = 0x21;
    } else {
        g_midi_loop_track = 0x2D;
    }
    ovr11_play_music((u8)g_midi_loop_track, 0);
    ovr40_fade_in(pal);

    if (mode == 2U) {
        ovr40_draw_banner_line(lines[4], lines[4], 0, 0xF2);
        ovr40_draw_banner_line(lines[5], lines[5], 1, 0xF2);
        ovr40_draw_banner_line(lines[14], lines[5], 2, 0xF2);
    } else if (mode == 3U) {
        ovr40_draw_banner_line(lines[6], lines[6], 0, 0xF2);
        ovr40_draw_banner_line(lines[7], lines[7], 1, 0xF2);
        ovr40_draw_banner_line(lines[8], lines[8], 2, 0xF2);
    } else if (mode == 4U || mode == 6U) {
        ovr15_format_lord_name(buf2, lord_name);
        ovr40_draw_banner_line(ovr17_vsprintf_ret(buf1, lines[12], buf2), NULL, 1, 0xF2);
    } else if (mode == 5U) {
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
    tick = plat_ticks();

    if (scene == 4U) {
        if (ovr02_wait_ticks(180UL) > 1U) {
            aborted = 2;
        }
    } else {
        scroll_x = (step < 0) ? 0xEE : 1;
        frames_left = 119;
        while (frames_left-- != 0) {
            if (scroll_x == 100 && mode == 2U) {
                ovr06_blit_rle(g_scene_sprites[6], 0xB400U, g_screen_fb);
                ovr40_draw_banner_line(lines[9], lines[9], 0, 0xF2);
                ovr40_draw_banner_line(lines[10], lines[10], 1, 0xF2);
                ovr40_draw_banner_line(lines[11], lines[11], 2, 0xF2);
            }
            ovr40_draw_parallax(scene, scroll_x, &view_rect);
            if (plat_kbhit()) {
                key = ovr01_wait_debug_key();
                if (key == 0x011BU) {
                    aborted = 2;
                    break;
                }
                if (key == 0x1C0DU) {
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
            } while (plat_ticks() == tick);
            tick = plat_ticks();
            scroll_x = (i16)(scroll_x + step);
        }

        if (step <= 0) {
            ovr40_draw_parallax(scene, 0, &view_rect);
        } else {
            ovr40_draw_parallax(scene, 0xEF, &view_rect);
        }
        ovr40_flush_input();
        g_wait_aborted = 0;

        if (mode == 2U || mode == 3U) {
            g_msg_start_tick = plat_ticks();
            if (aborted == 0) {
                aborted = ovr02_wait_ticks(72UL);
            }
        } else {
            ovr06_blit_rle(g_scene_sprites[5], 0xE908U, g_screen_fb);
            g_cursor_drawn = 0;
            ovr08_show_cursor(&g_screen_rect);
            plat_video_present();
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
                if (plat_kbhit()) {
                    key = ovr01_wait_debug_key();
                    if (key == 0x011BU) {
                        aborted = 2;
                        break;
                    }
                    if (key == 0x1C0DU) {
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
