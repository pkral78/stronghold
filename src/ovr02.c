#include <stdio.h>
#include <string.h>
#include <dos.h>
#include "globals.h"

static void copy_glyph_rect(byte far *src, byte far *dst, int w, int h)
{
    while (h != 0) {
        memcpy(dst, src, w);
        dst += w;
        src += 320;
        h--;
    }
}

byte far * far ovr02_font_parse(byte far *lbm_pixels)
{
    byte far *font;
    word glyph;
    int w;
    int h;
    int total_bytes;
    word row_off;
    word src_offs[96];
    int glyph_offs[96];
    byte widths[96];
    word x;
    word pos;
    int scan;

    scan = 320;
    h = 0;
    while (lbm_pixels[scan] != 0xFF) {
        if (h == 200) {
            fatal_error(1);
        }
        h++;
        scan += 320;
    }
    if (h == 0) {
        fatal_error(1);
    }

    pos = 0;
    total_bytes = 0;
    row_off = 0;
    x = 0;
    for (glyph = 0; glyph < 96; glyph++) {
        do {
            if (x > 319) {
                x = 0;
                for (pos = h * 320 + row_off + 640; lbm_pixels[pos] != 0xFF; pos += 320) {
                    if (pos > 64000U) {
                        fatal_error(2);
                    }
                }
                row_off = pos;
            }
            while (lbm_pixels[pos] != 0xFF && x < 320) {
                pos++;
                x++;
            }
        } while (x > 319);

        src_offs[glyph] = pos + 320;
        glyph_offs[glyph] = total_bytes;
        w = 2;
        while (lbm_pixels[pos + 1] != 0xFF) {
            w++;
            pos++;
            x++;
        }
        if (x + 1 > 319) {
            fatal_error(3);
        }
        widths[glyph] = (byte)w;
        total_bytes += (int)((long)w * (long)h);
        x += 2;
        pos += 2;
    }

    g_last_font_size = (dword)(total_bytes + 0x121);
    font = (byte far *)ovr17_alloc(g_last_font_size);
    font[0] = (byte)h;
    for (glyph = 0; glyph < 96; glyph++) {
        copy_glyph_rect(lbm_pixels + src_offs[glyph],
                        font + glyph_offs[glyph] + 0x121,
                        widths[glyph], h);
        *(int far *)(font + glyph * 2 + 1) = glyph_offs[glyph];
        font[glyph + 0xC1] = widths[glyph];
    }
    return font;
}

byte far * far ovr02_font_load(int res_id)
{
    LbmImage far *img;
    byte far *font;

    img = ovr03_load_lbm(res_id, 0, 0);
    if (img == 0) {
        fatal_error(6);
    }
    font = ovr02_font_parse(img->pixels);
    ovr17_free(img->alloc);
    ovr17_free(img);
    return font;
}

void far ovr02_draw_char(char ch, byte far *font, byte color)
{
    byte idx;
    word h;
    word w;
    int col;
    word row;
    byte far *src;
    byte far *dst;

    if (ch == '\r' || ch == '\n' || ch == 0x1A) {
        return;
    }
    if (ch == 0x7F) {
        ovr06_blit_rle(g_glyph_7f_sprite, g_text_y * 320 + g_text_x + 320, g_vga_seg);
        return;
    }
    idx = (byte)(ch - 0x20);
    if (idx > 0x60) {
        printf("Error 4 %d \r", (word)idx);
        ovr00_wait_key();
        return;
    }
    h = font[0];
    w = font[idx + 0xC1];
    dst = (byte far *)MK_FP(g_vga_seg, g_text_x + g_text_y * 320);
    src = font + *(int far *)(font + (word)idx * 2 + 1) + 0x121;
    if (g_font_mode == 2) {
        for (row = 0; row < h; row++) {
            for (col = 0; col < (int)w; col++) {
                if (*src == 0x9F || *src == 0x9B) {
                    *dst = 0x92;
                } else if (*src != 0) {
                    *dst = *src;
                }
                dst++;
                src++;
            }
            dst += 320 - w;
        }
    } else if (g_font_mode == 0) {
        for (row = 0; row < h; row++) {
            for (col = 0; col < (int)w; col++) {
                if (*src == 1) {
                    *dst = 0xEC;
                } else if (*src == 0x0E) {
                    *dst = color;
                } else if (*src != 0) {
                    *dst = *src;
                }
                dst++;
                src++;
            }
            dst += 320 - w;
        }
    } else {
        for (row = 0; row < h; row++) {
            for (col = 0; col < (int)w; col++) {
                if (*src == 1) {
                    *dst = 0xEC;
                } else if (*src == 0x0E) {
                    *dst = color;
                } else if (*src >= 0xE4 && *src <= 0xE7) {
                    *dst = *src | 0x10;
                } else if (*src != 0) {
                    *dst = *src;
                }
                dst++;
                src++;
            }
            dst += 320 - w;
        }
    }
    g_text_x += w;
}

byte far ovr02_char_width(byte far *font, byte ch)
{
    if (ch < 0x20) {
        return 0;
    }
    return font[ch + 0xA1];
}

word far ovr02_draw_line(char *text, void far *font, int max_x, byte color)
{
    word break_pos;
    word last_fit;
    int cur_x;
    word i;

    if (*text == '\0') {
        return 0;
    }
    break_pos = 0;
    last_fit = 0;
    cur_x = g_text_x;
    i = 0;
    while (text[i] != '\0' && text[i] != '\n' && text[i] != 0x1A &&
           (word)(cur_x + ovr02_char_width((byte far *)font, (byte)text[i])) <= (word)(max_x + 1)) {
        if (text[i] == ' ') {
            break_pos = i + 1;
        }
        last_fit = i + 1;
        cur_x += ovr02_char_width((byte far *)font, (byte)text[i]);
        i++;
    }
    if (text[i] == '\0' || text[i] == '\n' || text[i] == ' ' || text[i] == 0x1A) {
        break_pos = i;
    }
    if (break_pos == 0) {
        break_pos = last_fit;
    }
    for (i = 0; i < break_pos; i++) {
        ovr02_draw_char(text[i], (byte far *)font, color);
    }
    while (text[break_pos] == '\r') {
        break_pos++;
    }
    if (text[break_pos] == '\n') {
        break_pos++;
    } else {
        while (text[break_pos] == ' ') {
            break_pos++;
        }
    }
    while (text[break_pos] == 0x1A) {
        break_pos++;
    }
    return break_pos;
}

word far ovr02_draw_clipped(char *text, void far *font, int max_x, byte color)
{
    word count;
    int i;
    int cur_x;
    word k;
    byte far *f = (byte far *)font;

    if (*text == '\0') {
        return 0;
    }
    count = 0;
    i = 0;
    cur_x = g_text_x;
    while (text[i] != '\0' && text[i] != '\n' &&
           (word)(cur_x + f[(byte)text[i] + 0xA1]) <= (word)(max_x + 1)) {
        count = i + 1;
        cur_x += f[(byte)text[i] + 0xA1];
        i++;
    }
    for (k = 0; k < count; k++) {
        ovr02_draw_char(text[k], f, color);
    }
    return count;
}

int far ovr02_measure_str(char *text, byte far *font)
{
    int w;
    int i;

    if (text == 0) {
        return 0;
    }
    w = 0;
    for (i = 0; text[i] != '\0'; i++) {
        w += font[(byte)text[i] + 0xA1];
    }
    return w;
}

byte far ovr02_wait_ticks(dword ticks)
{
    byte saved_anim;
    byte inp;
    byte was_busy;

    g_wait_aborted = 0;
    was_busy = (g_cursor_busy != 0);
    if (was_busy) {
        ovr08_show_cursor(&g_screen_rect);
    }
    saved_anim = g_anim_enabled;
    g_anim_enabled = 0;
    while (ovr01_check_input() != 0) {
    }
    do {
        if (*g_bios_ticks != g_last_anim_tick) {
            g_last_anim_tick = *g_bios_ticks;
            ovr01_tick_anim();
        }
        inp = ovr01_check_input();
        if (inp != 0) {
            break;
        }
    } while (ovr14_elapsed_ticks(g_msg_start_tick) < ticks);

    if (was_busy) {
        ovr08_hide_cursor(&g_screen_rect);
    }
    g_anim_enabled = saved_anim;
    return inp;
}

byte far ovr02_wait_sound(byte fallback_ticks)
{
    byte was_busy;
    byte inp;

    g_wait_aborted = 0;
    if (!ovr11_sound_playing()) {
        g_msg_start_tick = *g_bios_ticks;
        ovr02_wait_ticks((dword)fallback_ticks);
        return 0;
    }
    if (g_cursor_busy == 0) {
        was_busy = 0;
    } else {
        ovr08_show_cursor(&g_screen_rect);
        was_busy = 1;
    }
    while (ovr01_check_input() != 0) {
    }
    do {
        if (!ovr11_sound_playing()) {
            break;
        }
        if (*g_bios_ticks != g_last_anim_tick) {
            g_last_anim_tick = *g_bios_ticks;
            ovr01_tick_anim();
        }
        inp = ovr01_check_input();
    } while (inp == 0);
    if (was_busy) {
        ovr08_hide_cursor(&g_screen_rect);
    }
    return inp;
}

void far ovr02_show_msg(char *msg, word vga_seg)
{
    word n;

    if (g_suppress_msgs == 0) {
        g_msg_active = 1;
        g_vga_seg = vga_seg;
        g_msg_start_tick = *g_bios_ticks;
        ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, vga_seg);
        for (g_text_y = 0x9C; g_text_x = 0x1D, g_text_y + 9 < 200; g_text_y += 11) {
            n = ovr02_draw_line(msg, g_font, 0xCF, 0xED);
            if (strlen(msg) <= n) {
                ovr17_flush_msg();
                return;
            }
            msg += n;
        }
    } else if (vga_seg != 0xA000U) {
        ovr00_vga_blit_rect(0x1D, 0x9C, 0xCF, 199, 0xA000U, vga_seg);
    }
}

void far ovr02_show_msg_delayed(char *msg, word vga_seg)
{
    ovr02_wait_ticks((dword)((word)g_msg_delay << 1));
    ovr02_show_msg(msg, vga_seg);
}

void far ovr02_show_msg_vga(char *msg)
{
    ovr02_show_msg_delayed(msg, 0xA000U);
}

void far ovr02_reset_msg_timer(void)
{
    g_msg_start_tick = 0;
}

void far ovr02_show_msg_modal(char *msg, word vga_seg)
{
    byte need_hide;

    ovr02_wait_ticks((dword)((word)g_msg_delay << 1));
    g_msg_start_tick = *g_bios_ticks;
    g_msg_rect.seg = vga_seg;
    need_hide = (g_cursor_busy == 0);
    if (need_hide) {
        ovr08_hide_cursor(&g_msg_rect);
    }
    ovr02_show_msg(msg, vga_seg);
    if (need_hide) {
        ovr08_show_cursor(&g_msg_rect);
    }
    if (vga_seg != 0xA000U) {
        ovr10_copy_rect(&g_msg_rect);
        ovr08_flush_cursor();
    }
    g_msg_rect.seg = 0xA000U;
}
