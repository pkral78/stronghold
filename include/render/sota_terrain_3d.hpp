#pragma once

/*
 * SotaTerrain3D: Tier-2 320x200 True-Color triangulated terrain mesh,
 * 32-bit Z-buffer, optical sea & elevated inland river water, and Z-buffered
 * STRONG.DAT building/tree/wall/crop renderer.
 *
 * Strictly Tier-2 (RENDER_CPPFLAGS): zero ui/ or platform-backend headers.
 */

#include <cstdint>
#include <array>
#include <vector>

#include "types.hpp"
#include "asset_types.hpp"
#include "world_state.hpp"
#include "hud_state.hpp"
#include "asset_store.hpp"
#include "sprite_blitter.hpp"
#include "plat_video.hpp"

namespace stronghold {

class SotaTerrain3D {
public:
    static constexpr float kHeightScale      = 0.068f;
    static constexpr float kWaterLevel       = 0.032f;
    static constexpr float kRiverTroughDepth = 3.5f;

    SotaTerrain3D() noexcept { row0_sun_vis_.fill(255U); }
    ~SotaTerrain3D() = default;

    SotaTerrain3D(const SotaTerrain3D &) = delete;
    SotaTerrain3D &operator=(const SotaTerrain3D &) = delete;
    SotaTerrain3D(SotaTerrain3D &&) = delete;
    SotaTerrain3D &operator=(SotaTerrain3D &&) = delete;

    /* Render sky/horizon, Catmull-Rom terrain, optical sea/rivers, and Z-buffered sprites into truecolor_back_fb */
    void render_viewport(const WorldState &world, HudState &hud, AssetStore &assets,
                         SpriteBlitter &blitter, IVideo &video,
                         const RectBuf &clip, bool is_mini);

    /* Project world point (wx, wy, wz) through active Camera3D */
    [[nodiscard]] bool project_world(float wx, float wy, float wz,
                                     float &out_sx, float &out_sy, float &out_cz) const noexcept;

    /* Project row-0 build slot (rel_col relative to map_seed_y) for overlays, front walls & click-slots */
    [[nodiscard]] bool project_row0_slot(i16 rel_col, i16 width_tiles,
                                         i16 &out_sx, i16 &out_ground_sy,
                                         u8 &out_scale_16, float &out_cz) const noexcept;

    /* Sample terrain bed world-Y and ray-marched shadow [0..1] at continuous world coordinates */
    [[nodiscard]] float sample_world_y(float wx, float wz) const noexcept;
    [[nodiscard]] float sample_shadow(float wx, float wz) const noexcept;
    [[nodiscard]] u8    row0_sun_vis(i16 sx) const noexcept;
    [[nodiscard]] const u32 *active_pal_lut() const noexcept;

    [[nodiscard]] u32 baked_generation() const noexcept { return baked_generation_; }

    /* Read-only TerrainLightingCache inspectors */
    [[nodiscard]] float bed_elev_at(i16 mx, i16 my) const noexcept;
    [[nodiscard]] float river_surf_at(i16 mx, i16 my) const noexcept;
    [[nodiscard]] bool  is_river_at(i16 mx, i16 my) const noexcept;
    [[nodiscard]] float shadow_at(i16 mx, i16 my) const noexcept;
    [[nodiscard]] float ao_at(i16 mx, i16 my) const noexcept;

private:
    struct Camera3D {
        float eye_x     = 0.0f;
        float eye_y     = 0.0f;
        float eye_z     = 0.0f;
        float rx        = 1.0f;
        float ry        = 0.0f;
        float rz        = 0.0f;
        float ux        = 0.0f;
        float uy        = 1.0f;
        float uz        = 0.0f;
        float fx        = 0.0f;
        float fy        = 0.0f;
        float fz        = -1.0f;
        float fx_px     = 129.89f;
        float fy_px     = 129.89f;
        float cx_screen = 117.0f;
        float cy_screen = 79.0f;
        bool  valid     = false;

        void init(float cam_x, float cam_h, float cam_z,
                  const RectBuf &clip, bool is_mini) noexcept;
        void world_to_cam(float wx, float wy, float wz,
                          float &out_cx, float &out_cy, float &out_cz) const noexcept;
        bool cam_to_screen(float cx, float cy, float cz,
                           float &out_sx, float &out_sy) const noexcept;
        bool project(float wx, float wy, float wz,
                     float &out_sx, float &out_sy, float &out_cz) const noexcept;
    };

    struct BakedVert {
        float wy = 0.0f;
        float r  = 0.0f;
        float g  = 0.0f;
        float b  = 0.0f;
    };

    void ensure_lighting_cache(const WorldState &world);
    void ensure_baked_verts(const WorldState &world);
    [[nodiscard]] const u32 *resolve_season_pal_lut(const WorldState &world, AssetStore &assets,
                                                    const IVideo &video);
    void setup_camera(const WorldState &world, const RectBuf &clip, bool is_mini) noexcept;
    void render_sky_and_horizon(const WorldState &world, AssetStore &assets,
                                const u32 *pal_lut, u32 *rgb_fb,
                                const RectBuf &clip, bool is_mini) const;
    void render_terrain_pass(const WorldState &world, u32 *rgb_fb,
                             const RectBuf &clip, i16 vw, bool is_mini);
    void render_water_pass(const WorldState &world, u32 *rgb_fb,
                           const RectBuf &clip, i16 vw, bool is_mini);
    void render_objects_pass(const WorldState &world, HudState &hud,
                             AssetStore &assets, SpriteBlitter &blitter,
                             const u32 *pal_lut, u32 *rgb_fb,
                             const RectBuf &clip, i16 vw, bool is_mini);
    void populate_row0_hud(const WorldState &world, HudState &hud) noexcept;

    [[nodiscard]] float sample_bed_bicubic(float wx, float wz) const noexcept;
    [[nodiscard]] float sample_bed_bilinear(float wx, float wz) const noexcept;
    [[nodiscard]] float sample_elev_bilinear(const WorldMap &map, float wx, float wz) const noexcept;
    [[nodiscard]] float sample_ao(float wx, float wz) const noexcept;
    [[nodiscard]] float slot_ground_y(const WorldMap &map, i16 mx, i16 my, i16 width_tiles) const noexcept;

    std::vector<float> bed_elev_{};
    std::vector<float> river_surf_{};
    std::vector<u8>    is_river_{};
    std::vector<float> shadow_{};
    std::vector<float> ao_{};
    std::vector<float> zbuf_{};
    std::vector<float> ybuf_{};
    std::vector<float>     dist_scratch_{};
    std::vector<BakedVert> baked_verts_{};

    u32      baked_generation_ = 0U;
    u8       baked_season_     = 0xFFU;
    i16      cam_x_            = 0;
    i16      cam_z_            = 0;
    i16      cam_base_elev_    = 0;
    Camera3D camera_{};
    std::vector<i8> cached_raw_elev_{}; /* lightweight mirror for project_row0_slot */
    std::array<u32, 256> season_pal_lut_{};
    bool                 season_pal_valid_  = false;
    u8                   season_pal_season_ = 0xFFU;
    u8                   season_pal_idx_    = 0xFFU;
    std::array<u8, 211>  row0_sun_vis_{};
    const u32           *active_pal_lut_    = nullptr;
};

} // namespace stronghold
