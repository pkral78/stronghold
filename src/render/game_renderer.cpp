/*
 * game_renderer.cpp: GameRenderer facade owning isolated visual_rng_ and
 *                    composing Terrain3DRenderer, Map2DRenderer,
 *                    EntityRenderer, and HudRenderer over const GameEngine&.
 */
#include "gfx.hpp"
#include "renderer.hpp"

namespace stronghold {

GameRenderer::GameRenderer(IVideo &video, AssetStore &assets, HudState &hud,
                           const GameEngine &engine) noexcept
    : video_(video)
    , assets_(assets)
    , hud_(hud)
    , engine_(engine)
    , visual_rng_()
    , terrain_(engine.world(), engine.battle(), engine.config(), hud, assets, video, visual_rng_)
    , map2d_(engine.world(), engine.battle(), engine.config(), hud, assets, video)
    , entities_(engine.world(), engine.battle(), engine.config(), hud, assets, video, visual_rng_)
    , hud_renderer_(engine.world(), engine.battle(), engine.config(), engine, hud, assets, video)
{
}

void GameRenderer::init_noise()
{
    sprite_init_noise(hud_, visual_rng_, engine_.world());
}

void GameRenderer::build_proj_tables()
{
    world_build_proj_tables(assets_, hud_);
}

void GameRenderer::build_remap_lut()
{
    world_build_remap_lut(assets_, hud_);
}

DatEntry *GameRenderer::unpack_season_palette(void *src, u8 *pal_out)
{
    return season_unpack_palette(assets_, engine_.world(), engine_.config(), src, pal_out);
}

} // namespace stronghold
