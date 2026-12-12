/*
 * palette_fade.cpp: Pure palette interpolation step helpers, scene palette
 *                   merging, and 5-layer parallax panorama compositing.
 */
#include <cstring>

#include "gfx.hpp"

namespace stronghold {

void palette_scale_step(const u8 *src_pal, u8 *dst_pal, u16 step, u16 max_steps)
{
    if (src_pal == nullptr || dst_pal == nullptr || max_steps == 0U) {
        return;
    }
    for (u16 i = 0U; i < 768U; i++) {
        dst_pal[i] = static_cast<u8>((static_cast<u16>(src_pal[i]) * step) / max_steps);
    }
}

void palette_apply_fade_step(IVideo &video, const u8 *pal, u16 step, u16 max_steps)
{
    u8 tmp[768];
    palette_scale_step(pal, tmp, step, max_steps);
    video.set_palette(tmp);
    video.present();
}

u8 *cutscene_load_scene_pal(AssetStore &assets, u8 scene)
{
    u8 tail[207];
    u8 *p = static_cast<u8 *>(assets.load(assets.scene_sprites[0]));
    std::memmove(tail, p + 0x231, 0xCF);
    p = static_cast<u8 *>(assets.load(assets.pal_entry));
    std::memmove(tail + 0xAB, p + 0x2AC, 0x0C);
    if (scene == 4U) {
        p = static_cast<u8 *>(assets.load(assets.scene_sprites[27]));
    } else {
        p = static_cast<u8 *>(assets.load(assets.scene_sprites[1 + scene]));
    }
    std::memmove(p + 0x231, tail, 0xCF);
    return p;
}

void cutscene_render_parallax(AssetStore &assets, IVideo &video, u8 scene, i16 scroll_x, RectBuf *rect)
{
    sprite_blit_rle(assets, assets.scene_sprites[7 + scene], 0, rect->fb);
    sprite_blit_clipped(assets, assets.scene_sprites[11 + scene], static_cast<i16>(-(scroll_x >> 1)), 0, rect, 0);
    sprite_blit_clipped(assets, assets.scene_sprites[15 + scene], static_cast<i16>(220 - (scroll_x >> 1)), 0, rect, 0);
    sprite_blit_clipped(assets, assets.scene_sprites[19 + scene], static_cast<i16>(-scroll_x), 0, rect, 0);
    sprite_blit_clipped(assets, assets.scene_sprites[23 + scene], static_cast<i16>(280 - scroll_x), 0, rect, 0);
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, rect->fb, video.screen_fb());
    video.present_rect(rect->x1, rect->y1, rect->x2, rect->y2);
    video.present();
}

} // namespace stronghold
