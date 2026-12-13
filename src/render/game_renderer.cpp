/*
 * game_renderer.cpp: GameRenderer facade owning isolated visual_rng_ and
 *                    composing SpriteBlitter, FontRenderer, PaletteFader,
 *                    AssetPacker, Terrain3DRenderer, Map2DRenderer,
 *                    EntityRenderer, and HudRenderer over const GameEngine&.
 */
#include "renderer.hpp"

namespace stronghold {

GameRenderer::GameRenderer(IVideo &video, AssetStore &assets, HudState &hud,
                           const GameEngine &engine) noexcept
    : video_(video)
    , assets_(assets)
    , hud_state_(hud)
    , engine_(engine)
    , visual_rng_()
    , blitter_(assets, video, hud, visual_rng_)
    , font_(assets, video, hud, blitter_)
    , palette_(video, assets, hud, engine.world(), engine.config(), blitter_)
    , packer_(assets, video, assets.fs(), hud, engine.world(), engine.config(), blitter_, palette_)
    , terrain3d_(engine.world(), engine.battle(), engine.config(), hud, assets, video, visual_rng_, blitter_, font_)
    , map2d_(engine.world(), engine.battle(), engine.config(), hud, assets, video, blitter_, font_)
    , entities_(engine.world(), engine.battle(), engine.config(), hud, assets, video, visual_rng_, blitter_)
    , hud_(engine.world(), engine.battle(), engine.config(), engine, hud, assets, video, blitter_, font_)
{
}

void GameRenderer::init_noise()
{
    blitter_.init_noise(engine_.world());
}

void GameRenderer::build_proj_tables()
{
    terrain3d_.build_proj_tables();
}

void GameRenderer::build_remap_lut()
{
    terrain3d_.build_remap_lut();
}

DatEntry *GameRenderer::unpack_season_palette(void *src, u8 *pal_out)
{
    return palette_.unpack_season_palette(src, pal_out);
}

} // namespace stronghold
