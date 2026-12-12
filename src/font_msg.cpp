/*
 * font_msg.c: Proportional bitmap font loader, text rendering & message bar.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "endian.hpp"

namespace stronghold {

static void copy_glyph_rect(u8 *src, u8 *dst, i16 w, i16 h)
{
    while (h != 0) {
        memcpy(dst, src, (size_t)w);
        dst += w;
        src += 320;
        h--;
    }
}

u8 *font_parse(GameApp &app, u8 *lbm_pixels)
{
    u8 *font;
    u16 glyph;
    i16 w;
    i16 h;
    i16 total_bytes;
    u16 row_off;
    u16 src_offs[96];
    u16 glyph_offs[96];
    u8 widths[96];
    u16 x;
    u16 pos;
    i32 scan;

    scan = 320;
    h = 0;
    while (lbm_pixels[scan] != 0xFF) {
        if (h == 200) {
            app.fatal_error(1);
        }
        h++;
        scan += 320;
    }
    if (h == 0) {
        app.fatal_error(1);
    }

    pos = 0;
    total_bytes = 0;
    row_off = 0;
    x = 0;
    for (glyph = 0; glyph < 96; glyph++) {
        do {
            if (x > 319) {
                x = 0;
                for (pos = (u16)(h * 320 + row_off + 640); lbm_pixels[pos] != 0xFF; pos = (u16)(pos + 320)) {
                    if (pos > 64000U) {
                        app.fatal_error(2);
                    }
                }
                row_off = pos;
            }
            while (lbm_pixels[pos] != 0xFF && x < 320) {
                pos++;
                x++;
            }
        } while (x > 319);

        src_offs[glyph] = (u16)(pos + 320);
        glyph_offs[glyph] = (u16)total_bytes;
        w = 2;
        while (lbm_pixels[pos + 1] != 0xFF) {
            w++;
            pos++;
            x++;
        }
        if (x + 1 > 319) {
            app.fatal_error(3);
        }
        widths[glyph] = (u8)w;
        total_bytes = (i16)(total_bytes + (i16)((i32)w * (i32)h));
        x = (u16)(x + 2);
        pos = (u16)(pos + 2);
    }

    app.assets.last_font_size = (u32)((u16)total_bytes + 0x121U);
    font = (u8 *)app.assets.alloc(app.assets.last_font_size);
    font[0] = (u8)h;
    for (glyph = 0; glyph < 96; glyph++) {
        copy_glyph_rect(lbm_pixels + src_offs[glyph],
                        font + glyph_offs[glyph] + 0x121,
                        widths[glyph], h);
        wr_u16_le(font + glyph * 2U + 1U, glyph_offs[glyph]);
        font[glyph + 0xC1] = widths[glyph];
    }
    return font;
}

u8 *font_load(GameApp &app, i16 res_id)
{
    LbmImage *img;
    u8 *font;

    img = lbm_load(app, res_id, 0, 0);
    if (img == NULL) {
        app.fatal_error(6);
    }
    font = font_parse(app, img->pixels);
    app.assets.free(img->alloc);
    app.assets.free(img);
    return font;
}

void font_draw_char(GameApp &app, char ch, u8 *font, u8 color)
{
    u8 idx;
    u16 h;
    u16 w;
    i16 col;
    u16 row;
    u8 *src;
    u8 *dst;

    if (ch == '\r' || ch == '\n' || ch == 0x1A) {
        return;
    }
    if (ch == 0x7F) {
        sprite_blit_rle(app, app.assets.glyph_7f_sprite, (u16)(app.hud.text_y * 320 + app.hud.text_x + 320), app.hud.vga_fb);
        return;
    }
    idx = (u8)((u8)ch - 0x20U);
    if (idx > 0x60) {
        printf("Error 4 %u \r", (unsigned)idx);
        (void)app.plat.input.getkey();
        return;
    }
    h = font[0];
    w = font[idx + 0xC1];
    dst = app.hud.vga_fb + (i32)app.hud.text_y * 320 + (i32)app.hud.text_x;
    src = font + (u32)rd_u16_le(font + (u32)idx * 2U + 1U) + 0x121U;
    if (app.hud.font_mode == 2) {
        for (row = 0; row < h; row++) {
            for (col = 0; col < (i16)w; col++) {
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
    } else if (app.hud.font_mode == 0) {
        for (row = 0; row < h; row++) {
            for (col = 0; col < (i16)w; col++) {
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
            for (col = 0; col < (i16)w; col++) {
                if (*src == 1) {
                    *dst = 0xEC;
                } else if (*src == 0x0E) {
                    *dst = color;
                } else if (*src >= 0xE4 && *src <= 0xE7) {
                    *dst = (u8)(*src | 0x10U);
                } else if (*src != 0) {
                    *dst = *src;
                }
                dst++;
                src++;
            }
            dst += 320 - w;
        }
    }
    app.hud.text_x = (u16)(app.hud.text_x + w);
}

u8 font_char_width(u8 *font, u8 ch)
{
    if (ch < 0x20) {
        return 0;
    }
    return font[ch + 0xA1];
}

u16 font_draw_line(GameApp &app, const char *text, void *font, i16 max_x, u8 color)
{
    u16 break_pos;
    u16 last_fit;
    i16 cur_x;
    u16 i;

    if (*text == '\0') {
        return 0;
    }
    break_pos = 0;
    last_fit = 0;
    cur_x = (i16)app.hud.text_x;
    i = 0;
    while (text[i] != '\0' && text[i] != '\n' && text[i] != 0x1A &&
           (u16)(cur_x + font_char_width((u8 *)font, (u8)text[i])) <= (u16)(max_x + 1)) {
        if (text[i] == ' ') {
            break_pos = (u16)(i + 1);
        }
        last_fit = (u16)(i + 1);
        cur_x = (i16)(cur_x + font_char_width((u8 *)font, (u8)text[i]));
        i++;
    }
    if (text[i] == '\0' || text[i] == '\n' || text[i] == ' ' || text[i] == 0x1A) {
        break_pos = i;
    }
    if (break_pos == 0) {
        break_pos = last_fit;
    }
    for (i = 0; i < break_pos; i++) {
        font_draw_char(app, text[i], (u8 *)font, color);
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

u16 font_draw_clipped(GameApp &app, const char *text, void *font, i16 max_x, u8 color)
{
    u16 count;
    i16 i;
    i16 cur_x;
    u16 k;
    u8 *f = (u8 *)font;

    if (*text == '\0') {
        return 0;
    }
    count = 0;
    i = 0;
    cur_x = (i16)app.hud.text_x;
    while (text[i] != '\0' && text[i] != '\n' &&
           (u16)(cur_x + f[(u8)text[i] + 0xA1]) <= (u16)(max_x + 1)) {
        count = (u16)(i + 1);
        cur_x = (i16)(cur_x + f[(u8)text[i] + 0xA1]);
        i++;
    }
    for (k = 0; k < count; k++) {
        font_draw_char(app, text[k], f, color);
    }
    return count;
}

i16 font_measure_str(const char *text, void *font)
{
    const u8 *f = static_cast<const u8 *>(font);
    i16 w;
    i16 i;

    if (text == NULL) {
        return 0;
    }
    w = 0;
    for (i = 0; text[i] != '\0'; i++) {
        w = (i16)(w + f[(u8)text[i] + 0xA1]);
    }
    return w;
}

u8 wait_ticks(GameApp &app, u32 ticks)
{
    u8 saved_anim;
    u8 inp;
    u8 was_busy;

    app.cursor.wait_aborted = 0;
    was_busy = (u8)(app.cursor.busy != 0);
    if (was_busy) {
        app.cursor.show(&app.hud.screen_rect);
    }
    saved_anim = app.hud.anim_enabled;
    app.hud.anim_enabled = 0;
    while (input_check(app) != 0) {
        app.plat.input.idle();
    }
    do {
        u32 now = app.plat.input.ticks();
        if (now != app.hud.last_anim_tick) {
            app.hud.last_anim_tick = now;
            hud_tick_anim(app);
        }
        inp = input_check(app);
        app.plat.video.present();
        if (inp != 0) {
            break;
        }
        app.plat.input.idle();
    } while (sim_elapsed_ticks(app.engine, app.hud.msg_start_tick) < ticks);

    if (was_busy) {
        app.cursor.hide(&app.hud.screen_rect);
    }
    app.hud.anim_enabled = saved_anim;
    return inp;
}

u8 wait_sound(GameApp &app, u8 fallback_ticks)
{
    u8 was_busy;
    u8 inp = 0;

    app.cursor.wait_aborted = 0;
    if (!app.audio.midi_playing()) {
        app.hud.msg_start_tick = app.plat.input.ticks();
        wait_ticks(app, (u32)fallback_ticks);
        return 0;
    }
    if (app.cursor.busy == 0) {
        was_busy = 0;
    } else {
        app.cursor.show(&app.hud.screen_rect);
        was_busy = 1;
    }
    while (input_check(app) != 0) {
        app.plat.input.idle();
    }
    do {
        u32 now;
        if (!app.audio.midi_playing()) {
            break;
        }
        now = app.plat.input.ticks();
        if (now != app.hud.last_anim_tick) {
            app.hud.last_anim_tick = now;
            hud_tick_anim(app);
        }
        inp = input_check(app);
        app.plat.video.present();
        if (inp == 0) {
            app.plat.input.idle();
        }
    } while (inp == 0);
    if (was_busy) {
        app.cursor.hide(&app.hud.screen_rect);
    }
    return inp;
}

void msg_show(GameApp &app, const char *msg, u8 *fb)
{
    u16 n;

    if (app.config.suppress_msgs == 0) {
        app.hud.msg_active = 1;
        app.hud.vga_fb = fb;
        app.hud.msg_start_tick = app.plat.input.ticks();
        sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, fb);
        for (app.hud.text_y = 0x9C; app.hud.text_x = 0x1D, app.hud.text_y + 9 < 200; app.hud.text_y = (u16)(app.hud.text_y + 11)) {
            n = font_draw_line(app, msg, app.assets.font, 0xCF, 0xED);
            if (strlen(msg) <= n) {
                app.assets.flush_temp_strings();
                if (fb == app.screen_fb()) {
                    app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
                }
                return;
            }
            msg += n;
        }
        if (fb == app.screen_fb()) {
            app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
        }
    } else if (fb != app.screen_fb()) {
        gfx_blit_rect(0x1D, 0x9C, 0xCF, 199, app.screen_fb(), fb);
    }
}

void msg_show_delayed(GameApp &app, const char *msg, u8 *fb)
{
    wait_ticks(app, (u32)((u16)app.config.msg_delay << 1));
    msg_show(app, msg, fb);
}

void msg_show_vga(GameApp &app, const char *msg)
{
    msg_show_delayed(app, msg, app.screen_fb());
}

void msg_reset_timer(GameApp &app)
{
    app.hud.msg_start_tick = 0;
}

void msg_show_modal(GameApp &app, const char *msg, u8 *fb)
{
    u8 need_hide;

    wait_ticks(app, (u32)((u16)app.config.msg_delay << 1));
    app.hud.msg_start_tick = app.plat.input.ticks();
    app.hud.msg_rect.fb = fb;
    need_hide = (u8)(app.cursor.busy == 0);
    if (need_hide) {
        app.cursor.hide(&app.hud.msg_rect);
    }
    msg_show(app, msg, fb);
    if (need_hide) {
        app.cursor.show(&app.hud.msg_rect);
    }
    if (fb != app.screen_fb()) {
        render3d_copy_rect(app, &app.hud.msg_rect);
        app.cursor.flush();
    }
    app.hud.msg_rect.fb = app.screen_fb();
}

} // namespace stronghold
