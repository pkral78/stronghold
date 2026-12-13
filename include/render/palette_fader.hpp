#pragma once

/*
 * PaletteFader: Palette interpolation steps, seasonal palette unpacking,
 * cutscene palette merging, and 5-layer parallax panorama compositing.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "world_state.hpp"
#include "engine_config.hpp"
#include "asset_types.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "sprite_blitter.hpp"

namespace stronghold {

class PaletteFader {
public:
    PaletteFader(IVideo &video, AssetStore &assets, HudState &hud,
                 const WorldState &world, const EngineConfig &config,
                 SpriteBlitter &blitter) noexcept
        : video_(video)
        , assets_(assets)
        , hud_(hud)
        , world_(world)
        , config_(config)
        , blitter_(blitter)
    {
    }

    ~PaletteFader() = default;

    PaletteFader(const PaletteFader &) = delete;
    PaletteFader &operator=(const PaletteFader &) = delete;
    PaletteFader(PaletteFader &&) = delete;
    PaletteFader &operator=(PaletteFader &&) = delete;

    HudState &hud() noexcept { return hud_; }

    /* Palette brightness scaling & immediate VGA fade step */
    static void scale_step(const u8 *src_pal, u8 *dst_pal, u16 step, u16 max_steps = 10U) noexcept;
    void        apply_fade_step(const u8 *pal, u16 step, u16 max_steps = 10U);

    /* Composite base 768-byte palette with seasonal sky & terrain tints */
    DatEntry   *unpack_season_palette(void *src, u8 *pal_out);

    /* Cutscene scene palette merge & 5-layer parallax panorama blit */
    u8         *load_scene_pal(u8 scene);
    void        render_parallax(u8 scene, i16 scroll_x, RectBuf *rect);

private:
    IVideo             &video_;
    AssetStore         &assets_;
    HudState           &hud_;
    const WorldState   &world_;
    const EngineConfig &config_;
    SpriteBlitter      &blitter_;
};

} // namespace stronghold
