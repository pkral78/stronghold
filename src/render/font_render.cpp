/*
 * font_render.cpp: FontRenderer — proportional bitmap font parser, glyph/line
 *                  drawing, measurement, and non-interactive message box rendering.
 */
#include <cstdio>
#include <cstring>

#include "endian.hpp"
#include "gfx.hpp"
#include "font_renderer.hpp"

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

u8 *FontRenderer::parse(AssetStore &assets, u8 *lbm_pixels)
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

void FontRenderer::draw_char(char ch, const void *font_ptr, u8 color)
{
    const u8 *font = static_cast<const u8 *>(font_ptr);

    if (ch == '\r' || ch == '\n' || ch == 0x1A) {
        return;
    }
    if (ch == 0x7F) {
        blitter_.blit_rle(assets_.glyph_7f_sprite,
                          static_cast<u16>(hud_.text_y * 320 + hud_.text_x + 320), hud_.vga_fb);
        return;
    }
    const u8 idx = static_cast<u8>(static_cast<u8>(ch) - 0x20U);
    if (idx > 0x60U) {
        std::printf("Error 4 %u \r", static_cast<unsigned>(idx));
        return;
    }
    const u16 h = font[0];
    const u16 w = font[idx + 0xC1];
    u8 *dst = hud_.vga_fb + static_cast<i32>(hud_.text_y) * 320 + static_cast<i32>(hud_.text_x);
    const u8 *src = font + static_cast<u32>(rd_u16_le(font + static_cast<u32>(idx) * 2U + 1U)) + 0x121U;

    if (hud_.font_mode == 2U) {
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
    } else if (hud_.font_mode == 0U) {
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
    hud_.text_x = static_cast<u16>(hud_.text_x + w);
}

u8 FontRenderer::char_width(const void *font_ptr, u8 ch) noexcept
{
    const u8 *font = static_cast<const u8 *>(font_ptr);
    if (ch < 0x20U) {
        return 0U;
    }
    return font[ch + 0xA1];
}

u16 FontRenderer::draw_line(const char *text, const void *font, i16 max_x, u8 color)
{
    if (*text == '\0') {
        return 0U;
    }
    u16 break_pos = 0U;
    u16 last_fit = 0U;
    i16 cur_x = static_cast<i16>(hud_.text_x);
    u16 i = 0U;
    while (text[i] != '\0' && text[i] != '\n' && text[i] != 0x1A &&
           static_cast<u16>(cur_x + char_width(font, static_cast<u8>(text[i]))) <= static_cast<u16>(max_x + 1)) {
        if (text[i] == ' ') {
            break_pos = static_cast<u16>(i + 1U);
        }
        last_fit = static_cast<u16>(i + 1U);
        cur_x = static_cast<i16>(cur_x + char_width(font, static_cast<u8>(text[i])));
        i++;
    }
    if (text[i] == '\0' || text[i] == '\n' || text[i] == ' ' || text[i] == 0x1A) {
        break_pos = i;
    }
    if (break_pos == 0U) {
        break_pos = last_fit;
    }
    for (i = 0U; i < break_pos; i++) {
        draw_char(text[i], font, color);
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

u16 FontRenderer::draw_clipped(const char *text, const void *font, i16 max_x, u8 color)
{
    const u8 *f = static_cast<const u8 *>(font);

    if (*text == '\0') {
        return 0U;
    }
    u16 count = 0U;
    i16 i = 0;
    i16 cur_x = static_cast<i16>(hud_.text_x);
    while (text[i] != '\0' && text[i] != '\n' &&
           static_cast<u16>(cur_x + f[static_cast<u8>(text[i]) + 0xA1]) <= static_cast<u16>(max_x + 1)) {
        count = static_cast<u16>(i + 1);
        cur_x = static_cast<i16>(cur_x + f[static_cast<u8>(text[i]) + 0xA1]);
        i++;
    }
    for (u16 k = 0U; k < count; k++) {
        draw_char(text[k], f, color);
    }
    return count;
}

i16 FontRenderer::measure_str(const char *text, const void *font) noexcept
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

void FontRenderer::msg_show(const EngineConfig &config, const char *msg, u8 *fb)
{
    if (config.suppress_msgs == 0U) {
        hud_.msg_active = 1U;
        hud_.vga_fb = fb;
        blitter_.blit_rle(assets_.msg_box_sprite, 0xC31DU, fb);
        for (hud_.text_y = 0x9CU;
             hud_.text_x = 0x1DU, hud_.text_y + 9U < 200U;
             hud_.text_y = static_cast<u16>(hud_.text_y + 11U)) {
            const u16 n = draw_line(msg, assets_.font, 0xCF, 0xED);
            if (std::strlen(msg) <= n) {
                assets_.flush_temp_strings();
                if (fb == video_.screen_fb()) {
                    video_.present_rect(0x1D, 0x9C, 0xCF, 199);
                }
                return;
            }
            msg += n;
        }
        if (fb == video_.screen_fb()) {
            video_.present_rect(0x1D, 0x9C, 0xCF, 199);
        }
    } else if (fb != video_.screen_fb()) {
        gfx_blit_rect(0x1D, 0x9C, 0xCF, 199, video_.screen_fb(), fb);
    }
}

} // namespace stronghold
