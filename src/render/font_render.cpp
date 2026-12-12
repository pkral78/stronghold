/*
 * font_render.cpp: Pure proportional bitmap font loader, glyph/line drawing,
 *                  and non-interactive message box rendering.
 */
#include <cstdio>
#include <cstring>

#include "endian.hpp"
#include "gfx.hpp"

namespace stronghold {

namespace {

void copy_glyph_rect(const u8 *src, u8 *dst, i16 w, i16 h)
{
    while (h != 0) {
        std::memcpy(dst, src, static_cast<size_t>(w));
        dst += w;
        src += 320;
        h--;
    }
}

} // namespace

u8 *font_parse(AssetStore &assets, u8 *lbm_pixels)
{
    u16 src_offs[96];
    u16 glyph_offs[96];
    u8 widths[96];

    i32 scan = 320;
    i16 h = 0;
    while (lbm_pixels[scan] != 0xFFU) {
        if (h == 200) {
            assets.fatal_error(1);
        }
        h++;
        scan += 320;
    }
    if (h == 0) {
        assets.fatal_error(1);
    }

    u16 pos = 0U;
    i16 total_bytes = 0;
    u16 row_off = 0U;
    u16 x = 0U;
    for (u16 glyph = 0U; glyph < 96U; glyph++) {
        do {
            if (x > 319U) {
                x = 0U;
                for (pos = static_cast<u16>(h * 320 + row_off + 640);
                     lbm_pixels[pos] != 0xFFU;
                     pos = static_cast<u16>(pos + 320U)) {
                    if (pos > 64000U) {
                        assets.fatal_error(2);
                    }
                }
                row_off = pos;
            }
            while (lbm_pixels[pos] != 0xFFU && x < 320U) {
                pos++;
                x++;
            }
        } while (x > 319U);

        src_offs[glyph] = static_cast<u16>(pos + 320U);
        glyph_offs[glyph] = static_cast<u16>(total_bytes);
        i16 w = 2;
        while (lbm_pixels[pos + 1] != 0xFFU) {
            w++;
            pos++;
            x++;
        }
        if (x + 1U > 319U) {
            assets.fatal_error(3);
        }
        widths[glyph] = static_cast<u8>(w);
        total_bytes = static_cast<i16>(total_bytes + static_cast<i16>(static_cast<i32>(w) * static_cast<i32>(h)));
        x = static_cast<u16>(x + 2U);
        pos = static_cast<u16>(pos + 2U);
    }

    assets.last_font_size = static_cast<u32>(static_cast<u16>(total_bytes) + 0x121U);
    u8 *font = static_cast<u8 *>(assets.alloc(assets.last_font_size));
    font[0] = static_cast<u8>(h);
    for (u16 glyph = 0U; glyph < 96U; glyph++) {
        copy_glyph_rect(lbm_pixels + src_offs[glyph],
                        font + glyph_offs[glyph] + 0x121,
                        widths[glyph], h);
        wr_u16_le(font + glyph * 2U + 1U, glyph_offs[glyph]);
        font[glyph + 0xC1] = widths[glyph];
    }
    return font;
}

u8 *font_load(AssetStore &assets, i16 res_id, u8 debug_flag)
{
    LbmImage *img = lbm_load(assets, res_id, 0, 0, debug_flag);
    if (img == nullptr) {
        assets.fatal_error(6);
    }
    u8 *font = font_parse(assets, img->pixels);
    assets.free(img->alloc);
    assets.free(img);
    return font;
}

void font_draw_char(AssetStore &assets, HudState &hud, char ch, u8 *font, u8 color)
{
    if (ch == '\r' || ch == '\n' || ch == 0x1A) {
        return;
    }
    if (ch == 0x7F) {
        sprite_blit_rle(assets, assets.glyph_7f_sprite,
                        static_cast<u16>(hud.text_y * 320 + hud.text_x + 320), hud.vga_fb);
        return;
    }
    const u8 idx = static_cast<u8>(static_cast<u8>(ch) - 0x20U);
    if (idx > 0x60U) {
        std::printf("Error 4 %u \r", static_cast<unsigned>(idx));
        return;
    }
    const u16 h = font[0];
    const u16 w = font[idx + 0xC1];
    u8 *dst = hud.vga_fb + static_cast<i32>(hud.text_y) * 320 + static_cast<i32>(hud.text_x);
    const u8 *src = font + static_cast<u32>(rd_u16_le(font + static_cast<u32>(idx) * 2U + 1U)) + 0x121U;

    if (hud.font_mode == 2U) {
        for (u16 row = 0U; row < h; row++) {
            for (i16 col = 0; col < static_cast<i16>(w); col++) {
                if (*src == 0x9FU || *src == 0x9BU) {
                    *dst = 0x92U;
                } else if (*src != 0U) {
                    *dst = *src;
                }
                dst++;
                src++;
            }
            dst += 320 - w;
        }
    } else if (hud.font_mode == 0U) {
        for (u16 row = 0U; row < h; row++) {
            for (i16 col = 0; col < static_cast<i16>(w); col++) {
                if (*src == 1U) {
                    *dst = 0xECU;
                } else if (*src == 0x0EU) {
                    *dst = color;
                } else if (*src != 0U) {
                    *dst = *src;
                }
                dst++;
                src++;
            }
            dst += 320 - w;
        }
    } else {
        for (u16 row = 0U; row < h; row++) {
            for (i16 col = 0; col < static_cast<i16>(w); col++) {
                if (*src == 1U) {
                    *dst = 0xECU;
                } else if (*src == 0x0EU) {
                    *dst = color;
                } else if (*src >= 0xE4U && *src <= 0xE7U) {
                    *dst = static_cast<u8>(*src | 0x10U);
                } else if (*src != 0U) {
                    *dst = *src;
                }
                dst++;
                src++;
            }
            dst += 320 - w;
        }
    }
    hud.text_x = static_cast<u16>(hud.text_x + w);
}

u8 font_char_width(u8 *font, u8 ch)
{
    if (ch < 0x20U) {
        return 0U;
    }
    return font[ch + 0xA1];
}

u16 font_draw_line(AssetStore &assets, HudState &hud, const char *text, void *font, i16 max_x, u8 color)
{
    if (*text == '\0') {
        return 0U;
    }
    u16 break_pos = 0U;
    u16 last_fit = 0U;
    i16 cur_x = static_cast<i16>(hud.text_x);
    u16 i = 0U;
    while (text[i] != '\0' && text[i] != '\n' && text[i] != 0x1A &&
           static_cast<u16>(cur_x + font_char_width(static_cast<u8 *>(font), static_cast<u8>(text[i]))) <= static_cast<u16>(max_x + 1)) {
        if (text[i] == ' ') {
            break_pos = static_cast<u16>(i + 1U);
        }
        last_fit = static_cast<u16>(i + 1U);
        cur_x = static_cast<i16>(cur_x + font_char_width(static_cast<u8 *>(font), static_cast<u8>(text[i])));
        i++;
    }
    if (text[i] == '\0' || text[i] == '\n' || text[i] == ' ' || text[i] == 0x1A) {
        break_pos = i;
    }
    if (break_pos == 0U) {
        break_pos = last_fit;
    }
    for (i = 0U; i < break_pos; i++) {
        font_draw_char(assets, hud, text[i], static_cast<u8 *>(font), color);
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

u16 font_draw_clipped(AssetStore &assets, HudState &hud, const char *text, void *font, i16 max_x, u8 color)
{
    u8 *f = static_cast<u8 *>(font);

    if (*text == '\0') {
        return 0U;
    }
    u16 count = 0U;
    i16 i = 0;
    i16 cur_x = static_cast<i16>(hud.text_x);
    while (text[i] != '\0' && text[i] != '\n' &&
           static_cast<u16>(cur_x + f[static_cast<u8>(text[i]) + 0xA1]) <= static_cast<u16>(max_x + 1)) {
        count = static_cast<u16>(i + 1);
        cur_x = static_cast<i16>(cur_x + f[static_cast<u8>(text[i]) + 0xA1]);
        i++;
    }
    for (u16 k = 0U; k < count; k++) {
        font_draw_char(assets, hud, text[k], f, color);
    }
    return count;
}

i16 font_measure_str(const char *text, void *font)
{
    const u8 *f = static_cast<const u8 *>(font);

    if (text == nullptr) {
        return 0;
    }
    i16 w = 0;
    for (i16 i = 0; text[i] != '\0'; i++) {
        w = static_cast<i16>(w + f[static_cast<u8>(text[i]) + 0xA1]);
    }
    return w;
}

void msg_render_box(AssetStore &assets, HudState &hud, IVideo &video,
                    const EngineConfig &config, const char *msg, u8 *fb)
{
    if (config.suppress_msgs == 0U) {
        hud.msg_active = 1U;
        hud.vga_fb = fb;
        sprite_blit_rle(assets, assets.msg_box_sprite, 0xC31DU, fb);
        for (hud.text_y = 0x9CU;
             hud.text_x = 0x1DU, hud.text_y + 9U < 200U;
             hud.text_y = static_cast<u16>(hud.text_y + 11U)) {
            const u16 n = font_draw_line(assets, hud, msg, assets.font, 0xCF, 0xED);
            if (std::strlen(msg) <= n) {
                assets.flush_temp_strings();
                if (fb == video.screen_fb()) {
                    video.present_rect(0x1D, 0x9C, 0xCF, 199);
                }
                return;
            }
            msg += n;
        }
        if (fb == video.screen_fb()) {
            video.present_rect(0x1D, 0x9C, 0xCF, 199);
        }
    } else if (fb != video.screen_fb()) {
        gfx_blit_rect(0x1D, 0x9C, 0xCF, 199, video.screen_fb(), fb);
    }
}

} // namespace stronghold
