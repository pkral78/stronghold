/*
 * palette_fade.cpp: PaletteFader — palette interpolation step helpers,
 *                   seasonal palette unpacking, scene palette merging,
 *                   and 5-layer parallax panorama compositing.
 */
#include <cstring>

#include "gfx.hpp"
#include "palette_fader.hpp"

namespace stronghold {

void PaletteFader::scale_step(const u8 *src_pal, u8 *dst_pal, u16 step, u16 max_steps) noexcept
{
    if (src_pal == nullptr || dst_pal == nullptr || max_steps == 0U) {
        return;
    }
    for (u16 i = 0U; i < 768U; i++) {
        dst_pal[i] = static_cast<u8>((static_cast<u16>(src_pal[i]) * step) / max_steps);
    }
}

void PaletteFader::apply_fade_step(const u8 *pal, u16 step, u16 max_steps)
{
    if (pal == nullptr || max_steps == 0U) {
        return;
    }
    u8 tmp[768];
    scale_step(pal, tmp, step, max_steps);
    video_.set_palette(tmp);
    const u32 scaled = (static_cast<u32>(step) * 255U) / static_cast<u32>(max_steps);
    video_.set_fade_scale(static_cast<u8>(scaled > 255U ? 255U : scaled));
    video_.present();
}

DatEntry *PaletteFader::unpack_season_palette(void *src, u8 *pal_out)
{
    static constexpr u8 tints[3][45] = {
        {
             67, 139,  39,  63, 127,  47,  67, 115,  55,  67, 103,  59,  67,  95,  63,
            223, 163, 111, 207, 155, 111, 195, 151, 107, 179, 147, 103, 167, 139, 103,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        },
        {
            163, 179, 111, 147, 167, 111, 135, 155, 111, 127, 143, 111, 119, 131, 111,
            223, 195, 171, 207, 179, 155, 195, 167, 143, 179, 155, 131, 167, 143, 119,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        },
        {
            223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
            223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        }
    };
    static constexpr u8 col_a[3] = { 34, 36, 63 };
    static constexpr u8 col_b[3] = { 41, 44, 63 };
    static constexpr u8 col_c[3] = { 63,  0,  0 };

    std::memmove(pal_out, src, 0x300);
    DatEntry *pal_entry = assets_.season_pals[static_cast<u16>(world_.season_idx) +
                                              static_cast<u16>(world_.cur_season)];
    void *season_pal = assets_.load(pal_entry);
    std::memmove(pal_out + 0x1E0, season_pal, 0x90);
    std::memmove(pal_out + 0x2D0, tints[world_.cur_season], 0x2D);
    if (!config_.suppress_msgs) {
        std::memmove(pal_out + 0x2AC, col_a, 3);
        std::memmove(pal_out + 0x2AF, col_a, 3);
        std::memmove(pal_out + 0x2B2, col_b, 3);
        std::memmove(pal_out + 0x2B5, col_b, 3);
        std::memmove(pal_out + 0x2BE, col_c, 3);
    }
    for (u8 i = 0; i < 0x2DU; i++) {
        pal_out[0x2D0 + i] = static_cast<u8>(pal_out[0x2D0 + i] >> 2);
    }
    return pal_entry;
}

u8 *PaletteFader::load_scene_pal(u8 scene)
{
    u8 tail[207];
    u8 *p = static_cast<u8 *>(assets_.load(assets_.scene_sprites[0]));
    std::memmove(tail, p + 0x231, 0xCF);
    p = static_cast<u8 *>(assets_.load(assets_.pal_entry));
    std::memmove(tail + 0xAB, p + 0x2AC, 0x0C);
    if (scene == 4U) {
        p = static_cast<u8 *>(assets_.load(assets_.scene_sprites[27]));
    } else {
        p = static_cast<u8 *>(assets_.load(assets_.scene_sprites[1 + scene]));
    }
    std::memmove(p + 0x231, tail, 0xCF);
    return p;
}

void PaletteFader::render_parallax(u8 scene, i16 scroll_x, RectBuf *rect)
{
    blitter_.blit_rle(assets_.scene_sprites[7 + scene], 0, rect->fb);
    blitter_.blit_clipped(assets_.scene_sprites[11 + scene], static_cast<i16>(-(scroll_x >> 1)), 0, rect, 0);
    blitter_.blit_clipped(assets_.scene_sprites[15 + scene], static_cast<i16>(220 - (scroll_x >> 1)), 0, rect, 0);
    blitter_.blit_clipped(assets_.scene_sprites[19 + scene], static_cast<i16>(-scroll_x), 0, rect, 0);
    blitter_.blit_clipped(assets_.scene_sprites[23 + scene], static_cast<i16>(280 - scroll_x), 0, rect, 0);
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, rect->fb, video_.screen_fb());
    video_.present_rect(rect->x1, rect->y1, rect->x2, rect->y2);
    video_.present();
}

} // namespace stronghold
