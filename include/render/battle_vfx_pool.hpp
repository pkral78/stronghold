#pragma once

/*
 * BattleVfxPool: Zero-allocation Tier-2 ballistic particle & fading ground-decal
 * pool with altitude-offset ground shadow projection and organic seed-varied
 * pixel-art decals.
 *
 * Pure integer / 8.8 fixed-point math only (zero float/double/std::sqrt(),
 * zero heap allocations). Strictly Tier-2 (RENDER_CPPFLAGS): zero ui/ or
 * platform-backend headers.
 */

#include <array>

#include "types.hpp"
#include "asset_types.hpp"
#include "ability_defs.hpp"

namespace stronghold {

struct VfxParticle {
    i32 x8;       /* Screen X in 8.8 fixed-point (i32: viewport x=222 -> 56832 overflows i16) */
    i32 y8;       /* Screen Y in 8.8 fixed-point (i32: viewport y=150 -> 38400 overflows i16) */
    i16 vx8;      /* Velocity X per step tick (8.8) */
    i16 vy8;      /* Velocity Y per step tick (8.8) */
    i16 ground_y; /* Terrain Y beneath particle for shadow & landing */
    i16 gravity8; /* Downward accel (positive = falls, negative = rises) */
    u8  r;        /* Base true-color R */
    u8  g;        /* Base true-color G */
    u8  b;        /* Base true-color B */
    u8  style;    /* 0=1x1 spark, 1=2x1 chip, 2=2x2 ember/drop, 3=velocity streak */
    u8  age;      /* Ticks elapsed */
    u8  max_age;  /* 0 = inactive; active lifetime 5..14 ticks */
    u8  flags;    /* bit0: casts_shadow, bit1: additive, bit2: bounces */
};

enum class VfxDecalKind : u8 {
    None = 0,
    Scorch,     /* Irregular dark charred patch + fading ember pixels */
    FrostRime,  /* Jagged icy ground splinters */
    AcidPuddle, /* Irregular bubbling lime-green corrosive stain */
    EarthCrack, /* Branching dark ground fracture + dirt specks */
    DarkScar    /* Jagged violet-black void scorch */
};

struct VfxDecal {
    i16          x;
    i16          y;       /* Anchored to terrain_y(x) */
    u32          seed;    /* Unique shape seed */
    VfxDecalKind kind;
    u8           age;
    u8           max_age; /* 0 = inactive; active lifetime 14..26 ticks */
};

class BattleVfxPool {
public:
    static constexpr size_t kMaxParticles = 128U;
    static constexpr size_t kMaxDecals    = 24U;

    static constexpr i16 kViewX0 = 12;
    static constexpr i16 kViewY0 = 7;
    static constexpr i16 kViewX1 = 222;
    static constexpr i16 kViewY1 = 150;

    static constexpr u8 kParticleFlagShadow   = 0x01U;
    static constexpr u8 kParticleFlagAdditive = 0x02U;
    static constexpr u8 kParticleFlagBounces  = 0x04U;

    BattleVfxPool() noexcept = default;
    ~BattleVfxPool() = default;

    void clear() noexcept;

    void spawn_clash_sparks(i16 cx, i16 cy, i16 ground_y, u32 seed) noexcept;
    void spawn_hit_sparks(i16 cx, i16 cy, i16 ground_y, u8 hit_dir, u32 seed) noexcept;
    void spawn_combat_cue_burst(u8 combat_cue, i16 x, i16 y, i16 ground_y, u32 seed) noexcept;
    void spawn_ability_burst(AbilityVfxKind kind,
                             i16 src_x, i16 src_y,
                             i16 hit_x, i16 hit_y,
                             i16 ground_y, u32 seed) noexcept;

    void draw_decals(u32 *rgb_fb, const RectBuf &vp) const noexcept;
    void draw_particle_shadows(u32 *rgb_fb, const RectBuf &vp,
                               const u8 *sun_vis_row0) const noexcept;
    void draw_particles(u32 *rgb_fb, const RectBuf &vp) const noexcept;

    void step() noexcept;

    [[nodiscard]] size_t active_particle_count() const noexcept;
    [[nodiscard]] size_t active_decal_count() const noexcept;

private:
    void push_particle(const VfxParticle &p) noexcept;
    void push_decal(const VfxDecal &d) noexcept;

    std::array<VfxParticle, kMaxParticles> particles_{};
    std::array<VfxDecal, kMaxDecals>       decals_{};
    size_t                                 particle_cursor_ = 0U;
    size_t                                 decal_cursor_    = 0U;
};

} // namespace stronghold
