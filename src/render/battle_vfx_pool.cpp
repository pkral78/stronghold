/*
 * battle_vfx_pool.cpp: Zero-allocation Tier-2 ballistic particle & fading
 * ground-decal pool with altitude-offset ground shadow projection and organic
 * seed-varied pixel-art decals.
 *
 * Pure integer / 8.8 fixed-point math only (zero float/double/std::sqrt(),
 * zero heap allocations). Strictly Tier-2 (RENDER_CPPFLAGS).
 */
#include "battle_vfx_pool.hpp"

#include <algorithm>
#include <cstdlib>

#include "adnd_rules.hpp"

namespace stronghold {

namespace {

constexpr i16 kFbWidth     = 320;
constexpr i32 kMaxCoord    = 2048;
constexpr i32 kMaxShadowAlt = 48;

struct ClippedVp {
    i16  x1;
    i16  y1;
    i16  x2;
    i16  y2;
    bool valid;
};

inline ClippedVp clamp_battle_vp(const RectBuf &vp) noexcept
{
    const i16 x1 = std::max<i16>(BattleVfxPool::kViewX0, vp.x1);
    const i16 y1 = std::max<i16>(BattleVfxPool::kViewY0, vp.y1);
    const i16 x2 = std::min<i16>(BattleVfxPool::kViewX1, vp.x2);
    const i16 y2 = std::min<i16>(BattleVfxPool::kViewY1, vp.y2);
    return { x1, y1, x2, y2, (x1 <= x2 && y1 <= y2) };
}

inline u32 vfx_hash(u32 v) noexcept
{
    v ^= v >> 16;
    v *= 0x7FEB352DU;
    v ^= v >> 15;
    v *= 0x846CA68BU;
    v ^= v >> 16;
    return v;
}

inline i32 clamp_coord(i16 c) noexcept
{
    return std::clamp<i32>(static_cast<i32>(c), -kMaxCoord, kMaxCoord);
}

inline u8 clamp_u8(i32 v) noexcept
{
    return (v <= 0) ? 0U : ((v >= 255) ? 255U : static_cast<u8>(v));
}

inline u32 pack_rgb(i32 r, i32 g, i32 b) noexcept
{
    return (static_cast<u32>(clamp_u8(r)) << 16) |
           (static_cast<u32>(clamp_u8(g)) << 8) |
           static_cast<u32>(clamp_u8(b));
}

inline bool in_vp(const ClippedVp &cvp, i32 x, i32 y) noexcept
{
    return x >= cvp.x1 && x <= cvp.x2 && y >= cvp.y1 && y <= cvp.y2;
}

inline void add_clipped(u32 *rgb_fb, const ClippedVp &cvp,
                        i32 x, i32 y, i32 ar, i32 ag, i32 ab) noexcept
{
    if (!in_vp(cvp, x, y)) {
        return;
    }
    u32 &dst = rgb_fb[static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) + static_cast<size_t>(x)];
    const u32 c = dst;
    dst = pack_rgb(static_cast<i32>((c >> 16) & 0xFFU) + ar,
                   static_cast<i32>((c >> 8) & 0xFFU) + ag,
                   static_cast<i32>(c & 0xFFU) + ab);
}

inline void alpha_blend_clipped(u32 *rgb_fb, const ClippedVp &cvp,
                                i32 x, i32 y, i32 sr, i32 sg, i32 sb, i32 alpha_256) noexcept
{
    if (alpha_256 <= 0 || !in_vp(cvp, x, y)) {
        return;
    }
    u32 &dst = rgb_fb[static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) + static_cast<size_t>(x)];
    if (alpha_256 >= 256) {
        dst = pack_rgb(sr, sg, sb);
        return;
    }
    const u32 c  = dst;
    const i32 a  = alpha_256;
    const i32 ia = 256 - a;
    const i32 rr = (static_cast<i32>(clamp_u8(sr)) * a + static_cast<i32>((c >> 16) & 0xFFU) * ia + 128) >> 8;
    const i32 gg = (static_cast<i32>(clamp_u8(sg)) * a + static_cast<i32>((c >> 8) & 0xFFU) * ia + 128) >> 8;
    const i32 bb = (static_cast<i32>(clamp_u8(sb)) * a + static_cast<i32>(c & 0xFFU) * ia + 128) >> 8;
    dst = pack_rgb(rr, gg, bb);
}

inline void darken_shadow_clipped(u32 *rgb_fb, const ClippedVp &cvp,
                                  i32 x, i32 y, i32 dark_256) noexcept
{
    if (dark_256 <= 0 || !in_vp(cvp, x, y)) {
        return;
    }
    const i32 d    = std::min<i32>(dark_256, 220);
    const i32 keep = 256 - d;
    u32 &dst = rgb_fb[static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) + static_cast<size_t>(x)];
    const u32 c     = dst;
    const i32 src_b = static_cast<i32>(c & 0xFFU);
    const i32 r     = (static_cast<i32>((c >> 16) & 0xFFU) * keep) >> 8;
    const i32 g     = (static_cast<i32>((c >> 8) & 0xFFU) * keep) >> 8;
    const i32 b_mod = (src_b * keep) >> 8;
    const i32 bounce = std::min<i32>(d / 24, (src_b - b_mod) >> 1);
    dst = pack_rgb(r, g, b_mod + bounce);
}

inline bool is_particle_active(const VfxParticle &p) noexcept
{
    return p.max_age > 0U && p.age < p.max_age;
}

inline bool is_decal_active(const VfxDecal &d) noexcept
{
    return d.kind != VfxDecalKind::None && d.max_age > 0U && d.age < d.max_age;
}

inline bool decal_pixel_survives(u32 seed, u32 idx, i32 life_left_256) noexcept
{
    if (life_left_256 >= 256) {
        return true;
    }
    const i32 threshold = static_cast<i32>(vfx_hash(seed ^ (idx * 0x9E3779B9U)) & 0xFFU);
    return life_left_256 > threshold;
}

inline void draw_scorch_decal(u32 *rgb_fb, const ClippedVp &cvp, const VfxDecal &d, i32 life_256) noexcept
{
    const i32 arms = 4 + static_cast<i32>(d.seed & 1U);
    u32 pid = 0U;
    /* Irregular charred center specks */
    for (i32 i = 0; i < 6; i++) {
        const u32 h  = vfx_hash(d.seed ^ static_cast<u32>(i * 73 + 17));
        const i32 ox = static_cast<i32>(h % 7U) - 3;
        const i32 oy = static_cast<i32>((h >> 4) % 3U) - 1;
        if (decal_pixel_survives(d.seed, pid++, life_256)) {
            alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(d.x) + ox, static_cast<i32>(d.y) + oy,
                                28, 21, 18, (life_256 * 150) >> 8);
        }
    }
    /* Asymmetric charred rays breaking outward */
    for (i32 a = 0; a < arms; a++) {
        const u32 h   = vfx_hash(d.seed ^ static_cast<u32>(a * 193 + 5));
        const i32 dx  = ((a & 1) == 0) ? 1 : -1;
        const i32 len = 4 + static_cast<i32>(h % 5U);
        i32 px = static_cast<i32>(d.x) + static_cast<i32>((h >> 4) % 3U) - 1;
        i32 py = static_cast<i32>(d.y) + ((a < 2) ? 0 : (((a & 2) != 0) ? -1 : 1));
        for (i32 s = 0; s < len; s++) {
            const u32 sh = vfx_hash(h ^ static_cast<u32>(s * 41));
            if (decal_pixel_survives(d.seed, pid++, life_256)) {
                const i32 soot_a = ((life_256 * (145 - s * 14)) >> 8);
                alpha_blend_clipped(rgb_fb, cvp, px, py, 32, 24, 20, std::max<i32>(0, soot_a));
            }
            if ((sh & 3U) == 0U && s > 0 && decal_pixel_survives(d.seed, pid++, life_256)) {
                alpha_blend_clipped(rgb_fb, cvp, px, py + (((sh & 4U) != 0U) ? 1 : -1),
                                    44, 34, 28, (life_256 * 90) >> 8);
            }
            px += dx + (((sh & 8U) != 0U) ? dx : 0);
            if ((sh % 3U) == 0U) {
                py += ((sh & 16U) != 0U) ? 1 : -1;
            }
        }
    }
    /* Fading warm ember flecks during first half of lifetime */
    if (d.age * 2U < d.max_age) {
        const i32 ember_256 = ((static_cast<i32>(d.max_age) - static_cast<i32>(d.age * 2U)) * 256) /
                              static_cast<i32>(d.max_age);
        for (i32 e = 0; e < 3; e++) {
            const u32 h  = vfx_hash(d.seed ^ static_cast<u32>(e * 311 + 99));
            const i32 ox = static_cast<i32>(h % 9U) - 4;
            const i32 oy = static_cast<i32>((h >> 5) % 3U) - 1;
            add_clipped(rgb_fb, cvp, static_cast<i32>(d.x) + ox, static_cast<i32>(d.y) + oy,
                        (210 * ember_256) >> 8, (88 * ember_256) >> 8, (20 * ember_256) >> 8);
        }
    }
}

inline void draw_frost_rime_decal(u32 *rgb_fb, const ClippedVp &cvp, const VfxDecal &d, i32 life_256) noexcept
{
    const i32 spikes = 4 + static_cast<i32>((d.seed >> 2) & 1U);
    u32 pid = 0U;
    for (i32 k = 0; k < spikes; k++) {
        const u32 h   = vfx_hash(d.seed ^ static_cast<u32>(k * 131 + 29));
        const i32 dir = ((k & 1) == 0) ? 1 : -1;
        const i32 len = 4 + static_cast<i32>(h % 5U);
        i32 px = static_cast<i32>(d.x) + static_cast<i32>((h >> 3) % 5U) - 2;
        i32 py = static_cast<i32>(d.y) + static_cast<i32>((h >> 6) % 3U) - 1;
        for (i32 s = 0; s < len; s++) {
            const u32 sh = vfx_hash(h ^ static_cast<u32>(s * 59));
            if (decal_pixel_survives(d.seed, pid++, life_256)) {
                const i32 bright = (s == 0 || (sh & 1U) == 0U) ? 195 : 135;
                alpha_blend_clipped(rgb_fb, cvp, px, py, bright, std::min<i32>(245, bright + 38), 252,
                                    (life_256 * (165 - s * 16)) >> 8);
            }
            if ((sh & 3U) == 0U && decal_pixel_survives(d.seed, pid++, life_256)) {
                alpha_blend_clipped(rgb_fb, cvp, px, py - 1, 115, 182, 232, (life_256 * 110) >> 8);
            }
            px += dir;
            if ((sh % 3U) == 0U) {
                py += ((sh & 2U) != 0U) ? 1 : -1;
            }
        }
    }
}

inline void draw_acid_puddle_decal(u32 *rgb_fb, const ClippedVp &cvp, const VfxDecal &d, i32 life_256) noexcept
{
    u32 pid = 0U;
    /* Warped 3-lobe irregular splash (zero uniform ellipses) */
    for (i32 lobe = 0; lobe < 3; lobe++) {
        const u32 h  = vfx_hash(d.seed ^ static_cast<u32>(lobe * 157 + 11));
        const i32 lx = static_cast<i32>(d.x) + static_cast<i32>(h % 9U) - 4;
        const i32 ly = static_cast<i32>(d.y) + static_cast<i32>((h >> 4) % 3U) - 1;
        const i32 span_l = 1 + static_cast<i32>((h >> 7) % 3U);
        const i32 span_r = 1 + static_cast<i32>((h >> 9) % 3U);
        for (i32 ox = -span_l; ox <= span_r; ox++) {
            const u32 ph = vfx_hash(h ^ static_cast<u32>(ox + 16));
            const bool is_edge = (ox == -span_l || ox == span_r);
            if (decal_pixel_survives(d.seed, pid++, life_256)) {
                if (is_edge) {
                    alpha_blend_clipped(rgb_fb, cvp, lx + ox, ly, 58, 96, 18, (life_256 * 150) >> 8);
                } else {
                    alpha_blend_clipped(rgb_fb, cvp, lx + ox, ly, 128, 212, 36, (life_256 * 165) >> 8);
                }
            }
            if ((ph & 1U) == 0U && decal_pixel_survives(d.seed, pid++, life_256)) {
                alpha_blend_clipped(rgb_fb, cvp, lx + ox, ly + (((ph & 2U) != 0U) ? 1 : -1),
                                    82, 148, 24, (life_256 * 120) >> 8);
            }
        }
    }
    /* Disconnected satellite droplets + occasional sizzling bubble */
    for (i32 s = 0; s < 4; s++) {
        const u32 h  = vfx_hash(d.seed ^ static_cast<u32>(s * 241 + 61));
        const i32 ox = static_cast<i32>(h % 13U) - 6;
        const i32 oy = static_cast<i32>((h >> 5) % 5U) - 2;
        if (decal_pixel_survives(d.seed, pid++, life_256)) {
            const bool bubble = ((s == 0 || s == 2) && ((d.age + static_cast<u32>(s)) & 1U) == 0U);
            if (bubble) {
                alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(d.x) + ox, static_cast<i32>(d.y) + oy,
                                    214, 250, 118, (life_256 * 195) >> 8);
            } else {
                alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(d.x) + ox, static_cast<i32>(d.y) + oy,
                                    104, 186, 30, (life_256 * 140) >> 8);
            }
        }
    }
}

inline void draw_earth_crack_decal(u32 *rgb_fb, const ClippedVp &cvp, const VfxDecal &d, i32 life_256) noexcept
{
    const i32 branches = 3 + static_cast<i32>((d.seed >> 1) & 1U);
    u32 pid = 0U;
    for (i32 b = 0; b < branches; b++) {
        const u32 h   = vfx_hash(d.seed ^ static_cast<u32>(b * 179 + 43));
        const i32 dir = ((b & 1) == 0) ? 1 : -1;
        const i32 len = 4 + static_cast<i32>(h % 6U);
        i32 px = static_cast<i32>(d.x) + static_cast<i32>((h >> 4) % 3U) - 1;
        i32 py = static_cast<i32>(d.y);
        for (i32 s = 0; s < len; s++) {
            const u32 sh = vfx_hash(h ^ static_cast<u32>(s * 67 + 3));
            if (decal_pixel_survives(d.seed, pid++, life_256)) {
                alpha_blend_clipped(rgb_fb, cvp, px, py, 34, 24, 16, (life_256 * 185) >> 8);
            }
            /* Subtle raised sunlit lip on one edge of the crevice */
            if ((sh & 1U) == 0U && decal_pixel_survives(d.seed, pid++, life_256)) {
                alpha_blend_clipped(rgb_fb, cvp, px, py - 1, 128, 106, 78, (life_256 * 90) >> 8);
            }
            px += dir + (((sh & 6U) == 6U) ? dir : 0);
            if ((sh % 3U) == 0U) {
                py += ((sh & 8U) != 0U) ? 1 : -1;
            }
        }
    }
    /* Kicked-out dirt clod specks */
    for (i32 p = 0; p < 3; p++) {
        const u32 h  = vfx_hash(d.seed ^ static_cast<u32>(p * 337 + 19));
        const i32 ox = static_cast<i32>(h % 13U) - 6;
        const i32 oy = static_cast<i32>((h >> 5) % 5U) - 2;
        if (decal_pixel_survives(d.seed, pid++, life_256)) {
            alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(d.x) + ox, static_cast<i32>(d.y) + oy,
                                68, 52, 34, (life_256 * 145) >> 8);
        }
    }
}

inline void draw_dark_scar_decal(u32 *rgb_fb, const ClippedVp &cvp, const VfxDecal &d, i32 life_256) noexcept
{
    const i32 splits = 3 + static_cast<i32>((d.seed >> 3) & 1U);
    u32 pid = 0U;
    for (i32 b = 0; b < splits; b++) {
        const u32 h   = vfx_hash(d.seed ^ static_cast<u32>(b * 211 + 13));
        const i32 dir = ((b & 1) == 0) ? 1 : -1;
        const i32 len = 4 + static_cast<i32>(h % 5U);
        i32 px = static_cast<i32>(d.x) + static_cast<i32>((h >> 3) % 3U) - 1;
        i32 py = static_cast<i32>(d.y) + ((b == 2) ? -1 : 0);
        for (i32 s = 0; s < len; s++) {
            const u32 sh = vfx_hash(h ^ static_cast<u32>(s * 83));
            if (decal_pixel_survives(d.seed, pid++, life_256)) {
                alpha_blend_clipped(rgb_fb, cvp, px, py, 22, 12, 34, (life_256 * 185) >> 8);
            }
            if ((sh & 3U) == 0U) {
                const u32 rim_pid = pid++;
                if (d.age * 2U < d.max_age && decal_pixel_survives(d.seed, rim_pid, life_256)) {
                    add_clipped(rgb_fb, cvp, px, py + (((sh & 4U) != 0U) ? 1 : -1),
                                (120 * life_256) >> 8, (36 * life_256) >> 8, (175 * life_256) >> 8);
                }
            }
            px += dir;
            if ((sh % 3U) == 0U) {
                py += ((sh & 16U) != 0U) ? 1 : -1;
            }
        }
    }
}

struct BurstStyle {
    u8           count;
    u8           r0, g0, b0;
    u8           r1, g1, b1;
    i16          min_vy8;
    i16          max_vy8;
    i16          spread_vx8;
    i16          gravity8;
    u8           min_age;
    u8           age_span;
    u8           flags;
    u8           style_mask; /* bit pattern picking styles */
    VfxDecalKind decal;
};

inline BurstStyle resolve_burst_style(AbilityVfxKind kind) noexcept
{
    constexpr u8 S = BattleVfxPool::kParticleFlagShadow;
    constexpr u8 A = BattleVfxPool::kParticleFlagAdditive;
    constexpr u8 B = BattleVfxPool::kParticleFlagBounces;

    switch (kind) {
    case AbilityVfxKind::FireCone:
        return { 8U, 255U, 150U,  35U, 255U, 225U, 105U, -420, -140, 320,  64, 7U, 5U, S | A | B, 2U, VfxDecalKind::Scorch };
    case AbilityVfxKind::SolarNova:
        return { 8U, 255U, 195U,  55U, 255U, 245U, 165U, -460, -160, 360,  72, 7U, 5U, S | A | B, 2U, VfxDecalKind::Scorch };
    case AbilityVfxKind::FrostNova:
        return { 7U, 165U, 228U, 255U, 230U, 248U, 255U, -360, -110, 340, 118, 7U, 5U, S | A | B, 1U, VfxDecalKind::FrostRime };
    case AbilityVfxKind::SoulChillSlash:
        return { 6U,  95U, 220U, 235U, 210U, 250U, 255U, -320,  -90, 310,  96, 6U, 5U, S | A,     3U, VfxDecalKind::FrostRime };
    case AbilityVfxKind::AcidSplash:
        return { 7U, 130U, 225U,  40U, 210U, 250U,  95U, -240,  -60, 290, 138, 7U, 5U, S | B,     2U, VfxDecalKind::AcidPuddle };
    case AbilityVfxKind::Shockwave:
        return { 8U, 118U,  92U,  64U,  76U,  58U,  40U, -440, -180, 380, 148, 8U, 5U, S | B,     1U, VfxDecalKind::EarthCrack };
    case AbilityVfxKind::RootTendrils:
        return { 6U,  98U,  74U,  44U,  92U, 152U,  58U, -310, -110, 280, 128, 7U, 4U, S | B,     1U, VfxDecalKind::EarthCrack };
    case AbilityVfxKind::VoidNova:
        return { 8U, 155U,  62U, 225U,  90U,  35U, 145U, -360, -100, 350,  84, 7U, 5U, S | A,     3U, VfxDecalKind::DarkScar };
    case AbilityVfxKind::ShadowLance:
        return { 6U, 185U,  55U, 155U, 115U,  38U, 140U, -300,  -90, 340,  96, 6U, 5U, S | A,     3U, VfxDecalKind::DarkScar };
    case AbilityVfxKind::DarkRift:
        return { 7U, 145U,  58U, 215U,  62U,  28U,  98U, -340, -110, 260,  56, 7U, 5U, S | A,     0U, VfxDecalKind::DarkScar };
    case AbilityVfxKind::RadiantSmite:
        return { 7U, 255U, 232U, 120U, 255U, 252U, 210U, -380, -130, 300,  92, 6U, 5U, S | A,     3U, VfxDecalKind::None };
    case AbilityVfxKind::SanctuaryDome:
        return { 5U, 255U, 222U, 118U, 255U, 248U, 195U, -260, -120, 180, -24, 7U, 5U, A,         0U, VfxDecalKind::None };
    case AbilityVfxKind::ChainFork:
        return { 6U, 110U, 205U, 255U, 235U, 248U, 255U, -380, -140, 380, 104, 5U, 4U, S | A,     3U, VfxDecalKind::None };
    case AbilityVfxKind::LightningCone:
        return { 7U,  95U, 195U, 255U, 240U, 250U, 255U, -400, -140, 390, 108, 5U, 4U, S | A,     3U, VfxDecalKind::None };
    case AbilityVfxKind::SmokePuff:
        return { 6U, 105U, 102U, 112U, 148U, 142U, 152U, -220,  -80, 220, -18, 8U, 5U, 0U,        2U, VfxDecalKind::None };
    case AbilityVfxKind::MultiArrows:
        return { 5U, 168U, 134U,  88U, 235U, 228U, 200U, -300, -110, 320, 136, 6U, 4U, S | B,     1U, VfxDecalKind::None };
    case AbilityVfxKind::StarfallArrows:
        return { 6U, 155U, 212U, 255U, 255U, 240U, 160U, -340, -120, 320, 112, 6U, 5U, S | A,     3U, VfxDecalKind::None };
    case AbilityVfxKind::RicochetArc:
        return { 5U, 225U, 232U, 245U, 255U, 224U, 130U, -380, -160, 360, 132, 6U, 4U, S | A | B, 0U, VfxDecalKind::None };
    case AbilityVfxKind::WingGust:
        return { 6U, 190U, 228U, 242U, 135U, 185U, 205U, -200,  -60, 380,  36, 6U, 4U, S,         3U, VfxDecalKind::None };
    case AbilityVfxKind::RegenPulse:
        return { 5U, 115U, 235U, 128U, 242U, 248U, 150U, -240, -100, 160, -28, 7U, 5U, A,         0U, VfxDecalKind::None };
    case AbilityVfxKind::ShieldBashArc:
        return { 6U, 255U, 218U, 118U, 240U, 236U, 220U, -390, -150, 340, 128, 6U, 4U, S | A | B, 1U, VfxDecalKind::None };
    case AbilityVfxKind::WhirlwindArc:
        return { 6U, 235U, 240U, 252U, 185U, 215U, 248U, -360, -130, 380, 116, 6U, 4U, S | A | B, 3U, VfxDecalKind::None };
    case AbilityVfxKind::RageTrail:
        return { 6U, 235U,  58U,  48U, 255U, 138U,  78U, -330, -110, 340, 108, 6U, 4U, S | A,     3U, VfxDecalKind::None };
    case AbilityVfxKind::SonicRing:
        return { 5U, 192U, 225U, 255U, 238U, 246U, 255U, -240,  -80, 380,  48, 5U, 4U, S | A,     3U, VfxDecalKind::None };
    case AbilityVfxKind::TongueWhip:
        return { 5U, 218U,  72U,  96U, 250U, 148U, 164U, -260,  -80, 280, 136, 6U, 4U, S | B,     2U, VfxDecalKind::None };
    case AbilityVfxKind::None:
    case AbilityVfxKind::Count:
        break;
    }
    return { 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0, 0, 0, 0, 0U, 0U, 0U, 0U, VfxDecalKind::None };
}

} // namespace

void BattleVfxPool::clear() noexcept
{
    particles_.fill(VfxParticle{});
    decals_.fill(VfxDecal{});
    particle_cursor_ = 0U;
    decal_cursor_    = 0U;
}

void BattleVfxPool::push_particle(const VfxParticle &p) noexcept
{
    size_t target = particle_cursor_;
    bool found_free = false;
    for (size_t i = 0U; i < kMaxParticles; i++) {
        const size_t idx = (particle_cursor_ + i) % kMaxParticles;
        if (!is_particle_active(particles_[idx])) {
            target = idx;
            found_free = true;
            break;
        }
    }
    if (!found_free) {
        /* Pool full: overwrite oldest-age entry (FIFO ring tie-break from particle_cursor_) */
        u8 max_age_seen = particles_[target].age;
        for (size_t i = 1U; i < kMaxParticles; i++) {
            const size_t idx = (particle_cursor_ + i) % kMaxParticles;
            if (particles_[idx].age > max_age_seen) {
                max_age_seen = particles_[idx].age;
                target = idx;
            }
        }
    }
    particles_[target] = p;
    particle_cursor_   = (target + 1U) % kMaxParticles;
}

void BattleVfxPool::push_decal(const VfxDecal &d) noexcept
{
    size_t target = decal_cursor_;
    bool found_free = false;
    for (size_t i = 0U; i < kMaxDecals; i++) {
        const size_t idx = (decal_cursor_ + i) % kMaxDecals;
        if (!is_decal_active(decals_[idx])) {
            target = idx;
            found_free = true;
            break;
        }
    }
    if (!found_free) {
        u8 max_age_seen = decals_[target].age;
        for (size_t i = 1U; i < kMaxDecals; i++) {
            const size_t idx = (decal_cursor_ + i) % kMaxDecals;
            if (decals_[idx].age > max_age_seen) {
                max_age_seen = decals_[idx].age;
                target = idx;
            }
        }
    }
    decals_[target] = d;
    decal_cursor_   = (target + 1U) % kMaxDecals;
}

void BattleVfxPool::spawn_clash_sparks(i16 cx, i16 cy, i16 ground_y, u32 seed) noexcept
{
    const u32 count = 4U + (vfx_hash(seed) & 1U) + ((vfx_hash(seed ^ 0x55U) & 1U) != 0U ? 1U : 0U);
    const i32 bx = clamp_coord(cx);
    const i32 by = clamp_coord(cy);
    const i16 gy = static_cast<i16>(clamp_coord(ground_y));

    for (u32 i = 0U; i < count; i++) {
        const u32 h0 = vfx_hash(seed ^ (i * 0x9E3779B9U + 17U));
        const u32 h1 = vfx_hash(h0 ^ 0xA5A5A5A5U);
        const i32 jx = static_cast<i32>(h0 % 3U) - 1;
        const i32 jy = static_cast<i32>((h0 >> 4) % 3U) - 1;
        const bool is_chip = (i & 1U) != 0U;

        VfxParticle p{};
        p.x8       = (bx + jx) * 256;
        p.y8       = (by + jy) * 256;
        p.vx8      = static_cast<i16>(static_cast<i32>(h0 % 761U) - 380);
        p.vy8      = static_cast<i16>(-420 + static_cast<i32>(h1 % 241U));
        p.ground_y = gy;
        p.gravity8 = static_cast<i16>(96 + static_cast<i32>((h1 >> 8) % 41U));
        if ((i % 3U) == 0U) {
            p.r = 255U; p.g = 242U; p.b = 185U;
        } else if ((i % 3U) == 1U) {
            p.r = 255U; p.g = 196U; p.b = 98U;
        } else {
            p.r = 232U; p.g = 228U; p.b = 212U;
        }
        p.style   = is_chip ? 1U : 3U;
        p.age     = 0U;
        p.max_age = static_cast<u8>(6U + ((h1 >> 16) % 4U));
        p.flags   = static_cast<u8>(kParticleFlagShadow | kParticleFlagAdditive |
                                    (is_chip ? kParticleFlagBounces : 0U));
        push_particle(p);
    }
}

void BattleVfxPool::spawn_hit_sparks(i16 cx, i16 cy, i16 ground_y, u8 hit_dir, u32 seed) noexcept
{
    const u32 count = 3U + (vfx_hash(seed ^ 0x33U) % 3U);
    const i32 bx = clamp_coord(cx);
    const i32 by = clamp_coord(cy);
    const i16 gy = static_cast<i16>(clamp_coord(ground_y));
    const i32 dir_sign = (hit_dir == 0U) ? 1 : -1;

    for (u32 i = 0U; i < count; i++) {
        const u32 h0 = vfx_hash(seed ^ (i * 0x85EBCA6BU + 41U));
        const u32 h1 = vfx_hash(h0 ^ 0xC2B2AE35U);
        const i32 jx = static_cast<i32>(h0 % 3U) - 1;
        const i32 jy = static_cast<i32>((h0 >> 4) % 3U) - 1;

        VfxParticle p{};
        p.x8       = (bx + jx) * 256;
        p.y8       = (by + jy) * 256;
        p.vx8      = static_cast<i16>(dir_sign * (80 + static_cast<i32>(h0 % 281U)));
        p.vy8      = static_cast<i16>(-340 + static_cast<i32>(h1 % 221U));
        p.ground_y = gy;
        p.gravity8 = static_cast<i16>(108 + static_cast<i32>((h1 >> 8) % 37U));
        if ((i & 1U) == 0U) {
            p.r = 255U; p.g = 212U; p.b = 148U;
        } else {
            p.r = 228U; p.g = 96U; p.b = 64U;
        }
        p.style   = ((i & 1U) == 0U) ? 0U : 1U;
        p.age     = 0U;
        p.max_age = static_cast<u8>(5U + ((h1 >> 16) % 4U));
        p.flags   = static_cast<u8>(kParticleFlagShadow | kParticleFlagBounces |
                                    (((i & 1U) == 0U) ? kParticleFlagAdditive : 0U));
        push_particle(p);
    }
}

void BattleVfxPool::spawn_combat_cue_burst(u8 combat_cue, i16 x, i16 y, i16 ground_y, u32 seed) noexcept
{
    const i32 bx = clamp_coord(x);
    const i32 by = clamp_coord(y);
    const i16 gy = static_cast<i16>(clamp_coord(ground_y));

    if (combat_cue == static_cast<u8>(adnd::CombatCue::Block)) {
        /* 4 metallic steel-cyan deflect sparks */
        for (u32 i = 0U; i < 4U; i++) {
            const u32 h0 = vfx_hash(seed ^ (i * 0x9E3779B9U + 53U));
            const u32 h1 = vfx_hash(h0 ^ 0xA24BAED5U);
            const i32 jx = static_cast<i32>(h0 % 3U) - 1;
            const i32 jy = static_cast<i32>((h0 >> 4) % 3U) - 1;

            VfxParticle p{};
            p.x8       = (bx + jx) * 256;
            p.y8       = (by + jy) * 256;
            p.vx8      = static_cast<i16>(static_cast<i32>(h0 % 641U) - 320);
            p.vy8      = static_cast<i16>(-360 + static_cast<i32>(h1 % 241U));
            p.ground_y = gy;
            p.gravity8 = static_cast<i16>(118 + static_cast<i32>((h1 >> 8) % 31U));
            if ((i & 1U) == 0U) {
                p.r = 128U; p.g = 224U; p.b = 255U;
            } else {
                p.r = 218U; p.g = 236U; p.b = 248U;
            }
            p.style   = ((i & 1U) == 0U) ? 1U : 0U;
            p.age     = 0U;
            p.max_age = static_cast<u8>(5U + ((h1 >> 16) % 3U));
            p.flags   = static_cast<u8>(kParticleFlagShadow | kParticleFlagAdditive | kParticleFlagBounces);
            push_particle(p);
        }
        return;
    }

    if (combat_cue == static_cast<u8>(adnd::CombatCue::Crit)) {
        /* 8 gold-amber starburst sparks */
        for (u32 i = 0U; i < 8U; i++) {
            const u32 h0 = vfx_hash(seed ^ (i * 0x85EBCA6BU + 97U));
            const u32 h1 = vfx_hash(h0 ^ 0x27D4EB2DU);
            const i32 jx = static_cast<i32>(h0 % 5U) - 2;
            const i32 jy = static_cast<i32>((h0 >> 4) % 5U) - 2;

            VfxParticle p{};
            p.x8       = (bx + jx) * 256;
            p.y8       = (by + jy) * 256;
            p.vx8      = static_cast<i16>(static_cast<i32>(h0 % 881U) - 440);
            p.vy8      = static_cast<i16>(-460 + static_cast<i32>(h1 % 361U));
            p.ground_y = gy;
            p.gravity8 = static_cast<i16>(88 + static_cast<i32>((h1 >> 8) % 41U));
            if ((i & 1U) == 0U) {
                p.r = 255U; p.g = 246U; p.b = 178U;
            } else {
                p.r = 255U; p.g = 168U; p.b = 42U;
            }
            p.style   = ((i % 3U) == 0U) ? 0U : (((i & 1U) == 0U) ? 3U : 1U);
            p.age     = 0U;
            p.max_age = static_cast<u8>(7U + ((h1 >> 16) % 4U));
            p.flags   = static_cast<u8>(kParticleFlagShadow | kParticleFlagAdditive | kParticleFlagBounces);
            push_particle(p);
        }
    }
}

void BattleVfxPool::spawn_ability_burst(AbilityVfxKind kind,
                                        i16 src_x, i16 src_y,
                                        i16 hit_x, i16 hit_y,
                                        i16 ground_y, u32 seed) noexcept
{
    const u8 raw_kind = static_cast<u8>(kind);
    if (raw_kind == 0U || raw_kind >= static_cast<u8>(AbilityVfxKind::Count)) {
        return;
    }

    const BurstStyle bs = resolve_burst_style(kind);
    if (bs.count == 0U) {
        return;
    }

    const i32 sx  = clamp_coord(src_x);
    const i32 sy  = clamp_coord(src_y);
    const i32 hx  = clamp_coord(hit_x);
    const i32 hy  = clamp_coord(hit_y);
    const i16 gy  = static_cast<i16>(clamp_coord(ground_y));
    const i32 dvx = std::clamp<i32>((hx - sx) * 3, -160, 160);
    const i32 dvy = std::clamp<i32>((hy - sy) * 2, -80, 80);

    const i32 vy_span = std::max<i32>(1, static_cast<i32>(bs.max_vy8) - static_cast<i32>(bs.min_vy8) + 1);
    const i32 vx_span = std::max<i32>(1, static_cast<i32>(bs.spread_vx8) * 2 + 1);

    for (u8 i = 0U; i < bs.count; i++) {
        const u32 h0 = vfx_hash(seed ^ (static_cast<u32>(i) * 0x9E3779B9U + static_cast<u32>(raw_kind) * 193U));
        const u32 h1 = vfx_hash(h0 ^ 0x27D4EB2DU);
        const i32 jx = static_cast<i32>(h0 % 5U) - 2;
        const i32 jy = static_cast<i32>((h0 >> 4) % 5U) - 2;
        const bool alt = (i & 1U) != 0U;

        VfxParticle p{};
        p.x8       = (hx + jx) * 256;
        p.y8       = (hy + jy) * 256;
        p.vx8      = static_cast<i16>(std::clamp<i32>(dvx + static_cast<i32>(h0 % static_cast<u32>(vx_span)) - bs.spread_vx8,
                                                      -1024, 1024));
        p.vy8      = static_cast<i16>(std::clamp<i32>(dvy + bs.min_vy8 + static_cast<i32>(h1 % static_cast<u32>(vy_span)),
                                                      -1024, 1024));
        p.ground_y = gy;
        p.gravity8 = bs.gravity8;
        p.r        = alt ? bs.r1 : bs.r0;
        p.g        = alt ? bs.g1 : bs.g0;
        p.b        = alt ? bs.b1 : bs.b0;
        p.style    = ((i % 3U) == 0U) ? 0U : bs.style_mask;
        p.age      = 0U;
        p.max_age  = static_cast<u8>(bs.min_age + ((h1 >> 16) % bs.age_span));
        p.flags    = bs.flags;
        push_particle(p);
    }

    if (bs.decal != VfxDecalKind::None) {
        const u32 dh = vfx_hash(seed ^ 0xD1B54A35U ^ static_cast<u32>(raw_kind));
        VfxDecal d{};
        d.x       = static_cast<i16>(hx);
        d.y       = gy;
        d.seed    = dh;
        d.kind    = bs.decal;
        d.age     = 0U;
        d.max_age = static_cast<u8>(16U + (dh % 9U));
        push_decal(d);
    }
}

void BattleVfxPool::draw_decals(u32 *rgb_fb, const RectBuf &vp) const noexcept
{
    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    for (size_t i = 0U; i < kMaxDecals; i++) {
        const VfxDecal &d = decals_[i];
        if (!is_decal_active(d)) {
            continue;
        }
        const i32 life_256 = ((static_cast<i32>(d.max_age) - static_cast<i32>(d.age)) * 256) /
                             static_cast<i32>(d.max_age);
        if (life_256 <= 0) {
            continue;
        }
        switch (d.kind) {
        case VfxDecalKind::Scorch:
            draw_scorch_decal(rgb_fb, cvp, d, life_256);
            break;
        case VfxDecalKind::FrostRime:
            draw_frost_rime_decal(rgb_fb, cvp, d, life_256);
            break;
        case VfxDecalKind::AcidPuddle:
            draw_acid_puddle_decal(rgb_fb, cvp, d, life_256);
            break;
        case VfxDecalKind::EarthCrack:
            draw_earth_crack_decal(rgb_fb, cvp, d, life_256);
            break;
        case VfxDecalKind::DarkScar:
            draw_dark_scar_decal(rgb_fb, cvp, d, life_256);
            break;
        case VfxDecalKind::None:
            break;
        }
    }
}

void BattleVfxPool::draw_particle_shadows(u32 *rgb_fb, const RectBuf &vp,
                                          const u8 *sun_vis_row0) const noexcept
{
    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    for (size_t i = 0U; i < kMaxParticles; i++) {
        const VfxParticle &p = particles_[i];
        if (!is_particle_active(p) || (p.flags & kParticleFlagShadow) == 0U) {
            continue;
        }
        const i32 px  = p.x8 >> 8;
        const i32 py  = p.y8 >> 8;
        const i32 alt = static_cast<i32>(p.ground_y) - py;
        if (alt < 0 || alt > kMaxShadowAlt) {
            continue;
        }

        const i32 shadow_dx = alt >> 2;
        const i32 sx        = px + shadow_dx;
        const i32 sy        = static_cast<i32>(p.ground_y);
        if (sy < cvp.y1 || sy > cvp.y2) {
            continue;
        }

        i32 sun_vis = 255;
        if (sun_vis_row0 != nullptr) {
            const i32 idx = std::clamp<i32>(sx, BattleVfxPool::kViewX0, BattleVfxPool::kViewX1) - BattleVfxPool::kViewX0;
            sun_vis = static_cast<i32>(sun_vis_row0[idx]);
            if (sun_vis <= 0) {
                continue;
            }
        }

        const i32 alt_fade = kMaxShadowAlt - alt;
        if (alt_fade <= 0) {
            continue;
        }
        const i32 life_256 = ((static_cast<i32>(p.max_age) - static_cast<i32>(p.age)) * 256) /
                             static_cast<i32>(p.max_age);
        const i32 base_dark = (p.style == 2U) ? 124 : 96;
        const i32 dark = (((base_dark * alt_fade) / kMaxShadowAlt) * sun_vis * life_256) / (255 * 256);
        if (dark <= 0) {
            continue;
        }

        darken_shadow_clipped(rgb_fb, cvp, sx, sy, dark);
        if (p.style != 0U) {
            darken_shadow_clipped(rgb_fb, cvp, sx + 1, sy, dark >> 1);
            if (p.style == 2U || p.style == 3U) {
                darken_shadow_clipped(rgb_fb, cvp, sx - 1, sy, dark >> 1);
            }
        }
    }
}

void BattleVfxPool::draw_particles(u32 *rgb_fb, const RectBuf &vp) const noexcept
{
    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    for (size_t i = 0U; i < kMaxParticles; i++) {
        const VfxParticle &p = particles_[i];
        if (!is_particle_active(p)) {
            continue;
        }
        const i32 px = p.x8 >> 8;
        const i32 py = p.y8 >> 8;
        const i32 life_256 = ((static_cast<i32>(p.max_age) - static_cast<i32>(p.age)) * 256) /
                             static_cast<i32>(p.max_age);
        if (life_256 <= 0) {
            continue;
        }

        const bool additive = (p.flags & kParticleFlagAdditive) != 0U;
        const i32 cr = (static_cast<i32>(p.r) * life_256) >> 8;
        const i32 cg = (static_cast<i32>(p.g) * life_256) >> 8;
        const i32 cb = (static_cast<i32>(p.b) * life_256) >> 8;

        auto plot = [&](i32 x, i32 y, i32 r, i32 g, i32 b, i32 a) noexcept {
            if (additive) {
                add_clipped(rgb_fb, cvp, x, y, r, g, b);
            } else {
                alpha_blend_clipped(rgb_fb, cvp, x, y, r, g, b, a);
            }
        };

        switch (p.style) {
        case 0U:
            plot(px, py, additive ? cr : p.r, additive ? cg : p.g, additive ? cb : p.b, life_256);
            break;
        case 1U: {
            const i32 tx = (p.vx8 >= 0) ? -1 : 1;
            plot(px, py, additive ? cr : p.r, additive ? cg : p.g, additive ? cb : p.b, life_256);
            plot(px + tx, py, additive ? (cr >> 1) : p.r, additive ? (cg >> 1) : p.g,
                 additive ? (cb >> 1) : p.b, life_256 >> 1);
            break;
        }
        case 2U:
            plot(px, py, additive ? cr : p.r, additive ? cg : p.g, additive ? cb : p.b, life_256);
            plot(px + 1, py, additive ? (cr >> 1) : p.r, additive ? (cg >> 1) : p.g,
                 additive ? (cb >> 1) : p.b, (life_256 * 3) >> 2);
            plot(px, py + 1, additive ? (cr >> 1) : p.r, additive ? (cg >> 1) : p.g,
                 additive ? (cb >> 1) : p.b, (life_256 * 3) >> 2);
            plot(px + 1, py + 1, additive ? (cr >> 2) : p.r, additive ? (cg >> 2) : p.g,
                 additive ? (cb >> 2) : p.b, life_256 >> 1);
            break;
        case 3U: {
            const i32 step_x = (p.vx8 > 96) ? -1 : ((p.vx8 < -96) ? 1 : 0);
            const i32 step_y = (p.vy8 > 96) ? -1 : ((p.vy8 < -96) ? 1 : 0);
            const i32 sx = (step_x == 0 && step_y == 0) ? -1 : step_x;
            plot(px, py, additive ? cr : p.r, additive ? cg : p.g, additive ? cb : p.b, life_256);
            plot(px + sx, py + step_y,
                 additive ? ((cr * 3) >> 2) : p.r, additive ? ((cg * 3) >> 2) : p.g,
                 additive ? ((cb * 3) >> 2) : p.b, (life_256 * 3) >> 2);
            plot(px + sx * 2, py + step_y * 2,
                 additive ? (cr >> 1) : p.r, additive ? (cg >> 1) : p.g,
                 additive ? (cb >> 1) : p.b, life_256 >> 1);
            break;
        }
        default:
            plot(px, py, additive ? cr : p.r, additive ? cg : p.g, additive ? cb : p.b, life_256);
            break;
        }
    }
}

void BattleVfxPool::step() noexcept
{
    for (size_t i = 0U; i < kMaxParticles; i++) {
        VfxParticle &p = particles_[i];
        if (!is_particle_active(p)) {
            continue;
        }
        p.age = static_cast<u8>(p.age + 1U);
        if (p.age >= p.max_age) {
            p.max_age = 0U;
            continue;
        }

        p.x8 += static_cast<i32>(p.vx8);
        p.y8 += static_cast<i32>(p.vy8);
        p.vy8 = static_cast<i16>(std::clamp<i32>(static_cast<i32>(p.vy8) + static_cast<i32>(p.gravity8),
                                                 -2048, 2048));

        if (p.gravity8 > 0 && (p.y8 >> 8) >= static_cast<i32>(p.ground_y)) {
            p.y8 = static_cast<i32>(p.ground_y) * 256;
            if ((p.flags & kParticleFlagBounces) != 0U && p.vy8 > 64) {
                p.vy8 = static_cast<i16>(-(p.vy8 >> 1));
                p.vx8 = static_cast<i16>(p.vx8 - (p.vx8 >> 2));
            } else {
                p.vy8 = 0;
                p.vx8 = static_cast<i16>(p.vx8 >> 1);
            }
        }
    }

    for (size_t i = 0U; i < kMaxDecals; i++) {
        VfxDecal &d = decals_[i];
        if (!is_decal_active(d)) {
            continue;
        }
        d.age = static_cast<u8>(d.age + 1U);
        if (d.age >= d.max_age) {
            d.kind    = VfxDecalKind::None;
            d.max_age = 0U;
        }
    }
}

size_t BattleVfxPool::active_particle_count() const noexcept
{
    size_t count = 0U;
    for (size_t i = 0U; i < kMaxParticles; i++) {
        if (is_particle_active(particles_[i])) {
            count++;
        }
    }
    return count;
}

size_t BattleVfxPool::active_decal_count() const noexcept
{
    size_t count = 0U;
    for (size_t i = 0U; i < kMaxDecals; i++) {
        if (is_decal_active(decals_[i])) {
            count++;
        }
    }
    return count;
}

} // namespace stronghold
