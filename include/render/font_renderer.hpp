#pragma once

/*
 * FontRenderer: Proportional bitmap font parser, glyph/line drawing,
 * text measurement, and non-interactive message box rendering.
 *
 * FontRenderer::parse() is static so AssetPacker can parse fonts without
 * introducing a FontRenderer <-> AssetPacker dependency cycle.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "engine_config.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "sprite_blitter.hpp"

namespace stronghold {

class FontRenderer {
public:
    FontRenderer(AssetStore &assets, IVideo &video, HudState &hud, SpriteBlitter &blitter) noexcept
        : assets_(assets)
        , video_(video)
        , hud_(hud)
        , blitter_(blitter)
    {
    }

    ~FontRenderer() = default;

    FontRenderer(const FontRenderer &) = delete;
    FontRenderer &operator=(const FontRenderer &) = delete;
    FontRenderer(FontRenderer &&) = delete;
    FontRenderer &operator=(FontRenderer &&) = delete;

    /* Parse 96-glyph proportional font bitmap from a 320x200 LBM pixel buffer */
    static u8  *parse(AssetStore &assets, u8 *lbm_pixels);

    /* Pure glyph/string measurement */
    static u8   char_width(const void *font, u8 ch) noexcept;
    static i16  measure_str(const char *text, const void *font) noexcept;

    /* Glyph & wrapped/clipped line rendering using HudState::text_x/text_y/vga_fb */
    void        draw_char(char ch, const void *font, u8 color);
    u16         draw_line(const char *text, const void *font, i16 max_x, u8 color);
    u16         draw_clipped(const char *text, const void *font, i16 max_x, u8 color);

    /* Non-interactive message box rendering */
    void        msg_show(const EngineConfig &config, const char *msg, u8 *fb);

private:
    AssetStore    &assets_;
    IVideo        &video_;
    HudState      &hud_;
    SpriteBlitter &blitter_;
};

} // namespace stronghold
