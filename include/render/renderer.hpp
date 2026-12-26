#pragma once

/*
 * Read-only OOP rendering layer: SpriteBlitter, FontRenderer, PaletteFader,
 * AssetPacker, Terrain3DRenderer, Map2DRenderer, EntityRenderer, HudRenderer,
 * and GameRenderer (owning isolated visual_rng_).
 *
 * Strictly reads const WorldState&, const BattleScene&, const EngineConfig&,
 * const BattleFrameSnapshot&, and const GameEngine& with zero mutable casts
 * and zero UI/input/audio/cursor dependencies.
 */

#include <vector>

#include "types.hpp"
#include "plat_video.hpp"
#include "rng.hpp"
#include "world_state.hpp"
#include "battle_scene.hpp"
#include "engine_config.hpp"
#include "game_engine.hpp"
#include "asset_types.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "sprite_blitter.hpp"
#include "font_renderer.hpp"
#include "palette_fader.hpp"
#include "asset_packer.hpp"
#include "sota_terrain_3d.hpp"
#include "battle_vfx_pool.hpp"
#include "unit_fx_compositor.hpp"

namespace stronghold {

class Map2DRenderer;

/*
 * 3D isometric terrain, projection LUT, monochrome remap LUT, building, wall,
 * foliage, construction-overlay, foreground cutaway, and 3D minimap renderer.
 */
class Terrain3DRenderer {
public:
    Terrain3DRenderer(const WorldState &world, const BattleScene &battle,
                      const EngineConfig &config, HudState &hud,
                      AssetStore &assets, IVideo &video, Rng &visual_rng,
                      SpriteBlitter &blitter, FontRenderer &font) noexcept
        : world_(world)
        , battle_(battle)
        , config_(config)
        , hud_(hud)
        , assets_(assets)
        , video_(video)
        , visual_rng_(visual_rng)
        , blitter_(blitter)
        , font_(font)
    {
    }

    /* Precompute isometric 3D/minimap projection LUTs & monochrome remap LUT (projection.cpp) */
    void build_proj_tables();
    void build_remap_lut();

    i16  rel_elev(i16 dx, i16 dy) const noexcept;
    u8   rel_flags(i16 dx, i16 dy) const noexcept;
    i16  proj_elev(i16 dx, i16 dy, i16 *raw_elev) const noexcept;
    u8   rel_bldg(i16 dx, i16 dy, u16 *out_stage = nullptr) const noexcept;
    void calc_cam_elev() noexcept;

    static u8 shade_tri(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask) noexcept;
    static u8 shade_cliff(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask) noexcept;

    /* Draw cutaway skirt & front posts; outputs projected wall-block columns into hud_.wall_block_cols */
    void draw_foreground(RectBuf *clip);
    void draw_front_walls(RectBuf *clip) const;

    /* Render 3D sky, 9 perspective terrain rows, buildings, walls, foreground & horizon tables */
    void render_terrain_and_horizon();

    /* Render 3-row 3D miniature preview in minimap box (falls back to 2D minimap if !can_toggle_view) */
    void render_mini_3d(bool can_toggle_view, Map2DRenderer &map2d);

    /* Construction viewport slot sync & ambient track selection (returns dig_track, stored in hud_.pending_dig_track) */
    i8   refresh_build_sprites();
    void draw_3d_overlays(RectBuf *clip);

    /* Copy an offscreen rectangle into video screen_fb and present it */
    void copy_rect(const RectBuf *rect) const;

    [[nodiscard]] bool use_sota() const noexcept
    {
        return config_.sota_terrain_3d != 0U && video_.supports_truecolor();
    }

    [[nodiscard]] const SotaTerrain3D &sota() const noexcept { return sota_; }

private:
    i16  build_bldg_base_elev(i16 rel_col, i16 bldg_id) const noexcept;
    i16  build_scaff_base_elev(i16 rel_col, i16 width) const noexcept;
    void draw_scaffold_wide(i16 sx, i16 sy, i16 qidx, RectBuf *clip);
    void draw_scaffold(i16 sx, i16 sy, i16 qidx, RectBuf *clip);

    const WorldState   &world_;
    const BattleScene  &battle_;
    const EngineConfig &config_;
    HudState           &hud_;
    AssetStore         &assets_;
    IVideo             &video_;
    Rng                &visual_rng_;
    SpriteBlitter      &blitter_;
    FontRenderer       &font_;
    SotaTerrain3D       sota_{};
    std::vector<u8>     overlay_scratch_{};
};

/*
 * 2D strategic overview map & top-right minimap renderer (zero camera mutations).
 */
class Map2DRenderer {
public:
    Map2DRenderer(const WorldState &world, const BattleScene &battle,
                  const EngineConfig &config, HudState &hud,
                  AssetStore &assets, IVideo &video,
                  SpriteBlitter &blitter, FontRenderer &font) noexcept
        : world_(world)
        , battle_(battle)
        , config_(config)
        , hud_(hud)
        , assets_(assets)
        , video_(video)
        , blitter_(blitter)
        , font_(font)
    {
    }

    static u8   get_pixel(i16 x, i16 y, const RectBuf *rect) noexcept;
    i16         get_elev(i16 dx, i16 dy) const noexcept;
    u16         get_flags(i16 dx, i16 dy) const noexcept;
    u8          unit_matches_filter(i16 unit_idx) const noexcept;
    static void draw_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb) noexcept;

    void draw_minimap_units_filtered();
    void draw_minimap_units();
    void draw_minimap_castles();
    void draw_minimap();

    void draw_overview_tile(i16 dx, i16 dy);
    void draw_overview_units();
    void draw_overview_units_filtered();
    void draw_overview_castles();
    void draw_overview_bldgs();
    void draw_overview_map();

    /* Pure visual frame/palette updates (tick timing driven by caller) */
    void step_sun_anim(u32 current_ticks);
    void apply_alert_palette_cycle(u32 current_ticks);

private:
    const WorldState   &world_;
    const BattleScene  &battle_;
    const EngineConfig &config_;
    HudState           &hud_;
    AssetStore         &assets_;
    IVideo             &video_;
    SpriteBlitter      &blitter_;
    FontRenderer       &font_;
};

/*
 * Read-only battle entity, combat-star, status-FX, projectile,
 * lightning/web-beam & sparkle renderer consuming BattleFrameSnapshot.
 */
class EntityRenderer {
public:
    EntityRenderer(const WorldState &world, const BattleScene &battle,
                   const EngineConfig &config, HudState &hud,
                   AssetStore &assets, IVideo &video, Rng &visual_rng,
                   SpriteBlitter &blitter) noexcept
        : world_(world)
        , battle_(battle)
        , config_(config)
        , hud_(hud)
        , assets_(assets)
        , video_(video)
        , visual_rng_(visual_rng)
        , blitter_(blitter)
    {
    }

    u16         terrain_y(i16 x) const noexcept;
    static void draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
    void        draw_web_beam(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);

    /* Capture RLE strips of the current 3D viewport background before compositing entities */
    void capture_view_backdrop();

    /* Pure read-only battle draw pass over BattleFrameSnapshot */
    void draw_battle(const BattleFrameSnapshot &snap, Terrain3DRenderer &terrain);

    /* Blit active selection sparkle frame into combat_msg_fb */
    void draw_sparkle(const BattleFrameSnapshot &snap);

private:
    struct EntityVfxTrack {
        u32  track_key             = 0U;
        u8   ability_vfx           = 0U;
        u8   ability_vfx_timer     = 0U;
        u8   hit_flash             = 0U;
        u8   clash_spark           = 0U;
        u8   prev_combat_cue       = 0U;
        u8   prev_combat_cue_timer = 0U;
        bool valid                 = false;
    };

    void reset_battle_vfx() noexcept;
    void ingest_battle_vfx_events(const BattleFrameSnapshot &snap,
                                  const std::array<bool, kMaxBattleEntities> &valid_mask) noexcept;
    void draw_fx_cmd(const BattleEntityDrawCmd &cmd, AnimTable *unit_tbl,
                     const AnimSpec *base_spr, RectBuf *clip);
    void draw_fx_cmd_sota(const BattleEntityDrawCmd &cmd, AnimTable *unit_tbl,
                          const AnimSpec *base_spr, u32 *rgb_fb,
                          const RectBuf &clip, const u32 *pal_lut);
    void draw_projectile_sota(const BattleEntityDrawCmd &cmd, const UnitDef *udef,
                              AnimTable *tbl, const UnitFxProfile &prof,
                              u32 *rgb_fb, const RectBuf &clip, const u32 *pal_lut);
    void draw_battle_sota(const BattleFrameSnapshot &snap, Terrain3DRenderer &terrain,
                          RectBuf &clip);

    const WorldState   &world_;
    const BattleScene  &battle_;
    const EngineConfig &config_;
    HudState           &hud_;
    AssetStore         &assets_;
    IVideo             &video_;
    Rng                &visual_rng_;
    SpriteBlitter      &blitter_;
    UnitFxCompositor                               fx_compositor_{};
    BattleVfxPool                                  vfx_pool_{};
    std::array<EntityVfxTrack, kMaxBattleEntities> prev_vfx_track_{};
    std::vector<u32>                               tc_view_save_{};
    bool                tc_view_save_valid_ = false;
    u32                 anim_tick_ = 0U;
};

/*
 * Pure HUD, backdrop, bottom bar, hourglass/sun dial, action button,
 * message box & debug grid renderer.
 */
class HudRenderer {
public:
    HudRenderer(const WorldState &world, const BattleScene &battle,
                const EngineConfig &config,
                HudState &hud, AssetStore &assets, IVideo &video,
                SpriteBlitter &blitter, FontRenderer &font) noexcept
        : world_(world)
        , battle_(battle)
        , config_(config)
        , hud_(hud)
        , assets_(assets)
        , video_(video)
        , blitter_(blitter)
        , font_(font)
    {
    }

    void draw_backdrop();
    void draw_sun_dial(Map2DRenderer &map2d, u32 current_ticks);
    void draw_power_bar_chrome();
    void draw_power_bar_fill(u16 h1);
    static u16 compute_power_bar_height(u64 friendly_power, u64 enemy_power) noexcept;
    void draw_action_btn();
    void draw_msg_frame();
    void draw_debug_grids() const;
    void draw_msg_box(const char *msg, u8 *fb);

    static void draw_debug_grids(const BattleScene &battle, const EngineConfig &config, IVideo &video);

private:
    const WorldState   &world_;
    const BattleScene  &battle_;
    const EngineConfig &config_;
    HudState           &hud_;
    AssetStore         &assets_;
    IVideo             &video_;
    SpriteBlitter      &blitter_;
    FontRenderer       &font_;
};

/*
 * Root read-only rendering facade owning isolated visual_rng_ and composing
 * all Layer-2 render/asset subsystems in strict acyclic order:
 *   visual_rng_ -> blitter_ -> font_ -> palette_ -> packer_
 *   -> terrain3d_ -> map2d_ -> entities_ -> hud_
 */
class GameRenderer {
public:
    GameRenderer(IVideo &video, AssetStore &assets, HudState &hud,
                 const GameEngine &engine) noexcept;
    ~GameRenderer() = default;

    GameRenderer(const GameRenderer &) = delete;
    GameRenderer &operator=(const GameRenderer &) = delete;
    GameRenderer(GameRenderer &&) = delete;
    GameRenderer &operator=(GameRenderer &&) = delete;

    IVideo            &video() noexcept { return video_; }
    AssetStore        &assets() noexcept { return assets_; }
    HudState          &hud_state() noexcept { return hud_state_; }
    void               present() { video_.present(); }
    Rng               &visual_rng() noexcept { return visual_rng_; }
    const Rng         &visual_rng() const noexcept { return visual_rng_; }

    SpriteBlitter     &blitter() noexcept { return blitter_; }
    FontRenderer      &font() noexcept { return font_; }
    PaletteFader      &palette() noexcept { return palette_; }
    AssetPacker       &packer() noexcept { return packer_; }
    Terrain3DRenderer &terrain3d() noexcept { return terrain3d_; }
    Terrain3DRenderer &terrain() noexcept { return terrain3d_; }
    Map2DRenderer     &map2d() noexcept { return map2d_; }
    EntityRenderer    &entities() noexcept { return entities_; }
    HudRenderer       &hud() noexcept { return hud_; }
    HudRenderer       &hud_renderer() noexcept { return hud_; }

    /* Convenience delegates preserving existing GameRenderer facade */
    void      init_noise();
    void      build_proj_tables();
    void      build_remap_lut();
    DatEntry *unpack_season_palette(void *src, u8 *pal_out);

private:
    IVideo            &video_;
    AssetStore        &assets_;
    HudState          &hud_state_;
    const GameEngine  &engine_;
    Rng                visual_rng_{};

    SpriteBlitter      blitter_;
    FontRenderer       font_;
    PaletteFader       palette_;
    AssetPacker        packer_;
    Terrain3DRenderer  terrain3d_;
    Map2DRenderer      map2d_;
    EntityRenderer     entities_;
    HudRenderer        hud_;
};

} // namespace stronghold
