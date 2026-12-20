#pragma once

/*
 * UnitFxCompositor: Tier-2 32-bit true-color unit sprite compositor,
 * ground/altitude soft shadows, directional terrain sunlight & rim lighting,
 * status shading, selective additive emissive glows, spell beams, and
 * deterministic combat/ambient particles.
 *
 * Strictly Tier-2 (RENDER_CPPFLAGS): zero ui/ or platform-backend headers.
 */

#include <array>
#include <vector>

#include "types.hpp"
#include "asset_types.hpp"
#include "battle_scene.hpp"
#include "rgba_sprite.hpp"
#include "sprite_blitter.hpp"

namespace stronghold {

enum class UnitGlowRule : u8 {
    None,       /* Crisp pixel art only (no sprite emissive bloom) */
    BlueWeapon, /* Tier 2/3 magic weapons (b > 175 && b > r + 55) */
    RedStaff,   /* Cleric/Evil Cleric glowing red/crimson staff (r > 185 && g < 95 && b < 80) */
    FireTips,   /* Lesser Phoenix / Fire Giant hot yellow-orange flame tips (r > 205 && g > 95 && b < 80) */
    ArcaneAura, /* Mage / Evil Mage / Mindark bright magic pixels (b > 165 || (r > 180 && b > 150)) */
    UndeadCold, /* Wight eerie cyan-green spectral edge shimmer */
    SporeGlow,  /* Blast Spore toxic amber-green bioluminescent core */
    CrimsonEye  /* Vampire subtle crimson highlight glint */
};

enum class AmbientParticle : u8 {
    None,
    Embers,
    ArcaneMotes,
    ColdMist,
    SporeDust
};

enum class UnitStatusTone : u8 {
    None,
    AlphaDeath,
    Petrified,
    Charmed,
    Held,
    Turned
};

struct UnitFxProfile {
    u8              shadow_rx;     /* Ground shadow semi-major axis in pixels (7..22) */
    u8              shadow_ry;     /* Ground shadow semi-minor axis in pixels (2..6) */
    UnitGlowRule    glow_rule;     /* Selective sprite glow rule ((anim_variant % 3) >= min_glow_tier) */
    u8              min_glow_tier; /* Minimum armor tier (0=Tier 1+, 1=Tier 2+, 2=Tier 3 only) */
    u8              proj_glow_r;   /* Ranged projectile glow R (0,0,0 = mundane arrow/rock) */
    u8              proj_glow_g;   /* Ranged projectile glow G */
    u8              proj_glow_b;   /* Ranged projectile glow B */
    u8              proj_glow_rad; /* Projectile glow radius (0 = none) */
    AmbientParticle ambient;       /* Ambient particle trail/aura */
};

struct SpellFxProfile {
    u8  r;
    u8  g;
    u8  b;
    u8  radius;
    u8  intensity_256;
    u16 sprite_alpha_256;
};

extern const std::array<UnitFxProfile, 42>  kUnitFxProfiles;
extern const std::array<SpellFxProfile, 16> kSpellFxProfiles;

[[nodiscard]] const UnitFxProfile  &unit_fx_profile(u8 unit_type) noexcept;
[[nodiscard]] const SpellFxProfile &spell_fx_profile(u8 spell_id) noexcept;

class UnitFxCompositor {
public:
    static constexpr i16 kScratchW       = 96;
    static constexpr i16 kScratchH       = 96;
    static constexpr i16 kScratchStride  = 320;
    static constexpr i16 kScratchAnchorX = 48;
    static constexpr i16 kScratchAnchorY = 72;

    UnitFxCompositor() = default;
    ~UnitFxCompositor() = default;

    UnitFxCompositor(const UnitFxCompositor &) = delete;
    UnitFxCompositor &operator=(const UnitFxCompositor &) = delete;
    UnitFxCompositor(UnitFxCompositor &&) = delete;
    UnitFxCompositor &operator=(UnitFxCompositor &&) = delete;

    /* Decode sprite frame into reusable 96x96 row-strided 320-wide buffer anchored at (48, 72) */
    u8 *decode_sprite_scratch(SpriteBlitter &blitter, void *sprite_data, char flip) noexcept;

    /* Soft quadratic-falloff unit shadows & organic effect-cast ground shadows */
    void draw_soft_ellipse_shadow(u32 *rgb_fb, const RectBuf &vp,
                                  i16 cx, i16 cy, i16 rx, i16 ry,
                                  u8 max_dark_256) const noexcept;
    void draw_unit_shadow(u32 *rgb_fb, const RectBuf &vp,
                          const BattleEntityDrawCmd &cmd,
                          i16 ground_y, u8 sun_vis_255) const noexcept;
    void draw_cast_effect_shadow(u32 *rgb_fb, const RectBuf &vp,
                                 i16 cx, i16 cy, i16 ground_y, i16 base_rx,
                                 u8 sun_vis_255, u8 max_dark_256) const noexcept;

    /* Additive radial glow (kept public for direct legacy unit-test compatibility) */
    void draw_radial_glow(u32 *rgb_fb, const RectBuf &vp,
                          i16 cx, i16 cy, i16 radius,
                          u8 gr, u8 gg, u8 gb, u8 intensity_256) const noexcept;

    /* Pass 1 + Pass 2 unit and FX compositing from scratch buffer */
    void blit_unit_sprite(u32 *rgb_fb, const RectBuf &vp, const u32 *pal_lut,
                          i16 dst_ax, i16 dst_ay, u8 sun_vis_255, u16 alpha_256,
                          UnitStatusTone tone, u8 hit_flash,
                          UnitGlowRule glow_rule, bool glow_enabled) const noexcept;
    void blit_rgba_unit_sprite(u32 *rgb_fb, const RectBuf &vp, const RgbaSprite &strip,
                               u8 frame_idx, u8 frame_count, bool flip_x,
                               i16 dst_ax, i16 dst_ay, u8 sun_vis_255, u16 alpha_256,
                               UnitStatusTone tone, u8 hit_flash,
                               UnitGlowRule glow_rule, bool glow_enabled) const noexcept;
    void blit_fx_sprite(u32 *rgb_fb, const RectBuf &vp, const u32 *pal_lut,
                        i16 dst_ax, i16 dst_ay, u16 alpha_256,
                        u8 glow_r, u8 glow_g, u8 glow_b,
                        u8 glow_rad, u8 glow_intensity_256) const noexcept;

    /* Deterministic particles, organic beams, melee/heal/selection FX & ability/buff VFX */
    void draw_ability_vfx(u32 *rgb_fb, const RectBuf &vp,
                          const BattleEntityDrawCmd &cmd,
                          u32 anim_tick,
                          const u16 *terrain_y_lut = nullptr) const noexcept;
    void draw_buff_overlay(u32 *rgb_fb, const RectBuf &vp,
                           const BattleEntityDrawCmd &cmd,
                           u32 anim_tick) const noexcept;
    void draw_flame_wisps(u32 *rgb_fb, const RectBuf &vp,
                          i16 cx, i16 cy, u32 seed, u32 anim_tick) const noexcept;
    void draw_ambient_particles(u32 *rgb_fb, const RectBuf &vp,
                                const BattleEntityDrawCmd &cmd,
                                u32 anim_tick) const noexcept;
    void draw_death_embers(u32 *rgb_fb, const RectBuf &vp,
                           i16 ax, i16 ay, u8 entity_idx,
                           u8 action_timer, u32 anim_tick) const noexcept;
    void draw_lightning_tc(u32 *rgb_fb, const RectBuf &vp,
                           i16 x1, i16 y1, i16 x2, i16 y2,
                           u8 phase, bool draw_impact_burst) const noexcept;
    void draw_web_beam_tc(u32 *rgb_fb, const RectBuf &vp,
                          i16 x1, i16 y1, i16 x2, i16 y2,
                          u8 phase) const noexcept;
    void draw_clash_spark(u32 *rgb_fb, const RectBuf &vp,
                          i16 cx, i16 cy, u8 clash_timer) const noexcept;
    void draw_heal_glow(u32 *rgb_fb, const RectBuf &vp,
                        i16 cx, i16 cy, u8 heal_timer) const noexcept;
    void draw_sparkle_tc(u32 *rgb_fb, const RectBuf &vp,
                         i16 cx, i16 cy, u8 frame_1_to_4) const noexcept;
    void draw_combat_cue(u32 *rgb_fb, const RectBuf &vp,
                         const BattleEntityDrawCmd &cmd,
                         u32 anim_tick) const noexcept;

    [[nodiscard]] static bool is_glow_enabled(const UnitFxProfile &prof, u8 anim_variant) noexcept;

private:
    std::vector<u8> decode_scratch_{};
};

} // namespace stronghold
