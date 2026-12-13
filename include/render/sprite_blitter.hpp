#pragma once

/*
 * SpriteBlitter: Pure RLE sprite compressor/blitter, isometric perspective
 * scaling, dithering, noise LUT initialization & building animation frames.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "rng.hpp"
#include "world_state.hpp"
#include "asset_types.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"

namespace stronghold {

class SpriteBlitter {
public:
    SpriteBlitter(AssetStore &assets, IVideo &video, HudState &hud, Rng &visual_rng) noexcept
        : assets_(assets)
        , video_(video)
        , hud_(hud)
        , visual_rng_(visual_rng)
    {
    }

    ~SpriteBlitter() = default;

    SpriteBlitter(const SpriteBlitter &) = delete;
    SpriteBlitter &operator=(const SpriteBlitter &) = delete;
    SpriteBlitter(SpriteBlitter &&) = delete;
    SpriteBlitter &operator=(SpriteBlitter &&) = delete;

    IVideo &video() noexcept { return video_; }

    /* RLE capture & compression */
    u8  *compress_rect(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len);
    u8  *capture_rle(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2);
    u8  *capture_anchored(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay);

    /* Unscaled, clipped, opaque, scaled, tinted & anchored RLE blitters */
    void blit_rle(void *sprite, u16 dst_off, u8 *dst_fb);
    void blit_rle_dir(void *sprite, u16 dst_off, u8 *dst_fb, char flip);
    void blit_clipped(void *sprite, i16 x, i16 y, RectBuf *clip, char flip);
    void blit_opaque(void *sprite, i16 x, i16 y, RectBuf *clip);
    void blit_scaled(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
    void dissolve_row(u8 *row, i16 count, u8 color, u8 thresh);
    void remap_row(u8 *row, i16 count) const;
    void blit_tinted(void *sprite, i16 x, i16 y, RectBuf *clip,
                     u8 scale, char flip, u8 color, u8 thresh, u8 seed);
    void blit(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);

    /* 3D isometric column, slanted wall & foliage-line blitters */
    void blit_column(void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip);
    void blit_slanted(void *sprite, i16 x1, i16 y1, u8 s1,
                      i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip);
    void init_noise(const WorldState &world);
    void blit_foliage_line(void *spr1, void *spr2, i16 x1, i16 y1, u8 s1,
                           i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio);

    /* Building animation frame tables */
    void anim_init();
    void anim_draw(i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip);

private:
    AssetStore &assets_;
    IVideo     &video_;
    HudState   &hud_;
    Rng        &visual_rng_;
};

} // namespace stronghold
