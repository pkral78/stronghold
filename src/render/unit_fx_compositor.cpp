/*
 * unit_fx_compositor.cpp: Tier-2 32-bit true-color unit sprite compositor,
 * full 42-unit & 15-spell FX profiles, fixed-point shadows/glows/beams,
 * status shading, and deterministic particle effects.
 *
 * Strictly Tier-2 (RENDER_CPPFLAGS): zero ui/ or platform-backend headers.
 */
#include "unit_fx_compositor.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "ability_defs.hpp"
#include "adnd_rules.hpp"

namespace stronghold {

namespace {

constexpr i16 kFbWidth   = 320;
constexpr i16 kFbHeight  = 200;
constexpr i16 kViewX0    = 12;
constexpr i16 kViewY0    = 7;
constexpr i16 kViewX1    = 222;
constexpr i16 kViewY1    = 150;
constexpr i32 kMaxShAlt  = 48;

struct Rgb {
    i32 r;
    i32 g;
    i32 b;
};

constexpr std::array<i16, 16> kCos256 = {
    256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98, 0, 98, 181, 237
};
constexpr std::array<i16, 16> kSin256 = {
    0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98
};

struct ClippedVp {
    i16  x1;
    i16  y1;
    i16  x2;
    i16  y2;
    bool valid;
};

struct ScratchWindow {
    i32  base_x;
    i32  base_y;
    i32  sx1;
    i32  sy1;
    i32  sx2;
    i32  sy2;
    bool valid;
};

inline ClippedVp clamp_vp(const RectBuf &vp) noexcept
{
    const i16 x1 = (vp.x1 < 0) ? 0 : vp.x1;
    const i16 y1 = (vp.y1 < 0) ? 0 : vp.y1;
    const i16 x2 = (vp.x2 >= kFbWidth) ? static_cast<i16>(kFbWidth - 1) : vp.x2;
    const i16 y2 = (vp.y2 >= kFbHeight) ? static_cast<i16>(kFbHeight - 1) : vp.y2;
    return { x1, y1, x2, y2, (x1 <= x2 && y1 <= y2) };
}

inline ClippedVp clamp_battle_vp(const RectBuf &vp) noexcept
{
    const i16 x1 = std::max<i16>(kViewX0, vp.x1);
    const i16 y1 = std::max<i16>(kViewY0, vp.y1);
    const i16 x2 = std::min<i16>(kViewX1, vp.x2);
    const i16 y2 = std::min<i16>(kViewY1, vp.y2);
    return { x1, y1, x2, y2, (x1 <= x2 && y1 <= y2) };
}

inline i32 resolve_ground_y(const u16 *terrain_y_lut, i32 x, i32 fallback_y) noexcept
{
    if (terrain_y_lut == nullptr) {
        return fallback_y;
    }
    const i32 idx = std::clamp<i32>(x - static_cast<i32>(kViewX0), 0, static_cast<i32>(kViewX1 - kViewX0));
    return static_cast<i32>(terrain_y_lut[idx]);
}

inline Rgb scale_rgb(Rgb c, i32 w_256) noexcept
{
    const i32 w = std::max<i32>(0, w_256);
    return { (c.r * w) >> 8, (c.g * w) >> 8, (c.b * w) >> 8 };
}

inline Rgb lerp_rgb(Rgb a, Rgb b, i32 t_256) noexcept
{
    const i32 t  = std::clamp<i32>(t_256, 0, 256);
    const i32 it = 256 - t;
    return {
        (a.r * it + b.r * t) >> 8,
        (a.g * it + b.g * t) >> 8,
        (a.b * it + b.b * t) >> 8
    };
}

inline void approx_dir_256(i32 dx, i32 dy, i32 &ux, i32 &uy) noexcept
{
    const i32 ax = std::abs(dx);
    const i32 ay = std::abs(dy);
    const i32 hi = std::max(ax, ay);
    const i32 lo = std::min(ax, ay);
    if (hi == 0) {
        ux = 256;
        uy = 0;
        return;
    }
    /* Alpha-max-plus-beta-min integer norm (~3.5% accuracy, zero sqrt/float) */
    const i32 len = hi + ((lo * 3) >> 3);
    ux = (dx * 256) / len;
    uy = (dy * 256) / len;
}

inline ScratchWindow compute_scratch_window(const ClippedVp &cvp, i16 dst_ax, i16 dst_ay) noexcept
{
    const i32 base_x = static_cast<i32>(dst_ax) - static_cast<i32>(UnitFxCompositor::kScratchAnchorX);
    const i32 base_y = static_cast<i32>(dst_ay) - static_cast<i32>(UnitFxCompositor::kScratchAnchorY);
    const i32 sx1 = std::max<i32>(0, static_cast<i32>(cvp.x1) - base_x);
    const i32 sy1 = std::max<i32>(0, static_cast<i32>(cvp.y1) - base_y);
    const i32 sx2 = std::min<i32>(UnitFxCompositor::kScratchW - 1, static_cast<i32>(cvp.x2) - base_x);
    const i32 sy2 = std::min<i32>(UnitFxCompositor::kScratchH - 1, static_cast<i32>(cvp.y2) - base_y);
    return { base_x, base_y, sx1, sy1, sx2, sy2, (sx1 <= sx2 && sy1 <= sy2) };
}

inline u8 clamp_u8(i32 v) noexcept
{
    return (v <= 0) ? 0U : ((v >= 255) ? 255U : static_cast<u8>(v));
}

inline u32 pack_rgb(i32 r, i32 g, i32 b) noexcept
{
    return (static_cast<u32>(clamp_u8(r)) << 16) |
           (static_cast<u32>(clamp_u8(g)) << 8)  |
            static_cast<u32>(clamp_u8(b));
}

inline void add_rgb_pixel(u32 &dst, i32 ar, i32 ag, i32 ab) noexcept
{
    const u32 c = dst;
    const i32 r = static_cast<i32>((c >> 16) & 0xFFU) + ar;
    const i32 g = static_cast<i32>((c >> 8)  & 0xFFU) + ag;
    const i32 b = static_cast<i32>(c         & 0xFFU) + ab;
    dst = pack_rgb(r, g, b);
}

inline void add_clipped_pixel(u32 *rgb_fb, const ClippedVp &cvp,
                              i32 x, i32 y, i32 ar, i32 ag, i32 ab) noexcept
{
    if (x >= cvp.x1 && x <= cvp.x2 && y >= cvp.y1 && y <= cvp.y2) {
        add_rgb_pixel(rgb_fb[static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) + static_cast<size_t>(x)],
                      ar, ag, ab);
    }
}

inline void max_clipped_pixel(u32 *rgb_fb, const ClippedVp &cvp,
                              i32 x, i32 y, i32 sr, i32 sg, i32 sb) noexcept
{
    if (x >= cvp.x1 && x <= cvp.x2 && y >= cvp.y1 && y <= cvp.y2) {
        u32 &dst = rgb_fb[static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) + static_cast<size_t>(x)];
        const u32 c = dst;
        const i32 r = std::max<i32>(static_cast<i32>((c >> 16) & 0xFFU), sr);
        const i32 g = std::max<i32>(static_cast<i32>((c >> 8)  & 0xFFU), sg);
        const i32 b = std::max<i32>(static_cast<i32>(c         & 0xFFU), sb);
        dst = pack_rgb(r, g, b);
    }
}

inline void alpha_blend_pixel(u32 &dst, i32 sr, i32 sg, i32 sb, u32 alpha_256) noexcept
{
    const i32 cr = static_cast<i32>(clamp_u8(sr));
    const i32 cg = static_cast<i32>(clamp_u8(sg));
    const i32 cb = static_cast<i32>(clamp_u8(sb));
    if (alpha_256 == 0U) {
        return;
    }
    if (alpha_256 >= 256U) {
        dst = (static_cast<u32>(cr) << 16) | (static_cast<u32>(cg) << 8) | static_cast<u32>(cb);
        return;
    }
    const u32 c  = dst;
    const i32 dr = static_cast<i32>((c >> 16) & 0xFFU);
    const i32 dg = static_cast<i32>((c >> 8)  & 0xFFU);
    const i32 db = static_cast<i32>(c         & 0xFFU);
    const i32 a  = static_cast<i32>(alpha_256);
    const i32 ia = 256 - a;
    const i32 rr = (cr * a + dr * ia + 128) >> 8;
    const i32 gg = (cg * a + dg * ia + 128) >> 8;
    const i32 bb = (cb * a + db * ia + 128) >> 8;
    dst = pack_rgb(rr, gg, bb);
}

inline void alpha_blend_clipped(u32 *rgb_fb, const ClippedVp &cvp,
                                i32 x, i32 y, i32 sr, i32 sg, i32 sb, u32 alpha_256) noexcept
{
    if (alpha_256 != 0U && x >= cvp.x1 && x <= cvp.x2 && y >= cvp.y1 && y <= cvp.y2) {
        alpha_blend_pixel(rgb_fb[static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) + static_cast<size_t>(x)],
                          sr, sg, sb, alpha_256);
    }
}

inline void darken_shadow_clipped(u32 *rgb_fb, const ClippedVp &cvp,
                                  i32 x, i32 y, i32 dark_256) noexcept
{
    if (dark_256 <= 0 || x < cvp.x1 || x > cvp.x2 || y < cvp.y1 || y > cvp.y2) {
        return;
    }
    const i32 d      = std::min<i32>(dark_256, 220);
    const i32 keep   = 256 - d;
    u32 &dst         = rgb_fb[static_cast<size_t>(y) * static_cast<size_t>(kFbWidth) + static_cast<size_t>(x)];
    const u32 c      = dst;
    const i32 src_b  = static_cast<i32>(c & 0xFFU);
    const i32 r      = (static_cast<i32>((c >> 16) & 0xFFU) * keep) >> 8;
    const i32 g      = (static_cast<i32>((c >> 8)  & 0xFFU) * keep) >> 8;
    const i32 b_mod  = (src_b * keep) >> 8;
    const i32 bounce = std::min<i32>(d / 24, (src_b - b_mod) >> 1);
    dst = pack_rgb(r, g, b_mod + bounce);
}

inline void blend_toward(i32 &r, i32 &g, i32 &b,
                         i32 tr, i32 tg, i32 tb, i32 weight_256) noexcept
{
    const i32 w  = std::clamp<i32>(weight_256, 0, 256);
    const i32 nw = 256 - w;
    r = (clamp_u8(r) * nw + tr * w) >> 8;
    g = (clamp_u8(g) * nw + tg * w) >> 8;
    b = (clamp_u8(b) * nw + tb * w) >> 8;
}

inline void apply_status_tone(i32 &r, i32 &g, i32 &b,
                              UnitStatusTone tone, bool is_edge) noexcept
{
    switch (tone) {
    case UnitStatusTone::None:
        break;
    case UnitStatusTone::AlphaDeath:
        if (is_edge) {
            r += 55;
            g += 27;
        }
        break;
    case UnitStatusTone::Petrified: {
        const i32 lum = (clamp_u8(r) * 77 + clamp_u8(g) * 150 + clamp_u8(b) * 29) >> 8;
        const i32 st  = (lum * 135) / 100 + 36 + (is_edge ? 26 : 0);
        r = st;
        g = st - 2;
        b = st + 6;
        break;
    }
    case UnitStatusTone::Charmed:
        blend_toward(r, g, b, 255, 95, 200, 64);
        break;
    case UnitStatusTone::Held:
        blend_toward(r, g, b, 255, 195, 70, 64);
        break;
    case UnitStatusTone::Turned:
        blend_toward(r, g, b, 120, 180, 255, 64);
        break;
    }
}

inline bool eval_unit_glow(UnitGlowRule rule, i32 raw_r, i32 raw_g, i32 raw_b, bool is_edge,
                           i16 &out_rad, u8 &out_gr, u8 &out_gg, u8 &out_gb, u8 &out_int) noexcept
{
    switch (rule) {
    case UnitGlowRule::None:
        return false;
    case UnitGlowRule::BlueWeapon:
        if (raw_b > 175 && raw_b > raw_r + 55) {
            out_rad = 5; out_gr = 65U; out_gg = 175U; out_gb = 255U; out_int = 42U;
            return true;
        }
        return false;
    case UnitGlowRule::RedStaff:
        if (raw_r > 185 && raw_g < 95 && raw_b < 80) {
            out_rad = 5; out_gr = 255U; out_gg = 70U; out_gb = 45U; out_int = 42U;
            return true;
        }
        return false;
    case UnitGlowRule::FireTips:
        if (raw_r > 205 && raw_g > 95 && raw_b < 80) {
            out_rad = 5; out_gr = 255U; out_gg = 145U; out_gb = 35U; out_int = 34U;
            return true;
        }
        return false;
    case UnitGlowRule::ArcaneAura:
        if (raw_b > 165 || (raw_r > 180 && raw_b > 150)) {
            out_rad = 5; out_gr = 130U; out_gg = 155U; out_gb = 255U; out_int = 38U;
            return true;
        }
        return false;
    case UnitGlowRule::UndeadCold:
        if ((raw_b > 135 && raw_g > 115 && raw_r < 150) ||
            (is_edge && (raw_r + raw_g + raw_b > 220))) {
            out_rad = 4; out_gr = 75U; out_gg = 215U; out_gb = 185U; out_int = 32U;
            return true;
        }
        return false;
    case UnitGlowRule::SporeGlow:
        if ((raw_g > raw_r + 25 && raw_g >= 50) ||
            (raw_g > 135 && raw_g > raw_b + 30) ||
            (raw_r > 180 && raw_g > 140 && raw_b < 90)) {
            out_rad = 5; out_gr = 175U; out_gg = 230U; out_gb = 55U; out_int = 38U;
            return true;
        }
        return false;
    case UnitGlowRule::CrimsonEye:
        if (raw_r > 165 && raw_g < 75 && raw_b < 75) {
            out_rad = 4; out_gr = 235U; out_gg = 35U; out_gb = 55U; out_int = 36U;
            return true;
        }
        return false;
    }
    return false;
}

inline u32 fx_hash(u32 v) noexcept
{
    v ^= v >> 16;
    v *= 0x7FEB352DU;
    v ^= v >> 15;
    v *= 0x846CA68BU;
    v ^= v >> 16;
    return v;
}

struct UnitShadeParams {
    i32            lit_256;
    i32            shade_inv;
    bool           sun_rim;
    i32            flash_w;
    UnitStatusTone tone;
};

inline UnitShadeParams make_unit_shade_params(
    u8 sun_vis_255, UnitStatusTone tone, u8 hit_flash) noexcept
{
    return {
        158 + ((108 * static_cast<i32>(sun_vis_255)) >> 8),
        255 - static_cast<i32>(sun_vis_255),
        (sun_vis_255 > 165U) &&
            (tone != UnitStatusTone::Petrified) &&
            (tone != UnitStatusTone::AlphaDeath),
        (hit_flash > 0U) ? std::min<i32>(static_cast<i32>(hit_flash) * 48, 256) : 0,
        tone
    };
}

inline void shade_and_blend_unit_pixel(
    u32 &dst_px, u32 raw_rgb, const UnitShadeParams &sp,
    bool is_edge, u32 eff_alpha) noexcept
{
    i32 r = (static_cast<i32>((raw_rgb >> 16) & 0xFFU) * sp.lit_256) >> 8;
    i32 g = (static_cast<i32>((raw_rgb >> 8)  & 0xFFU) * sp.lit_256) >> 8;
    i32 b = (static_cast<i32>(raw_rgb         & 0xFFU) * sp.lit_256) >> 8;
    b += (sp.shade_inv * std::min<i32>(b, 128)) >> 11;

    if (sp.sun_rim && is_edge) {
        r += 28;
        g += 22;
        b += 6;
    }

    apply_status_tone(r, g, b, sp.tone, is_edge);

    if (sp.flash_w > 0) {
        blend_toward(r, g, b, 255, 70, 50, sp.flash_w);
    }

    alpha_blend_pixel(dst_px, r, g, b, eff_alpha);
}

inline bool should_emit_unit_glow(
    bool glow_enabled, UnitGlowRule glow_rule,
    UnitStatusTone tone, u16 alpha_256) noexcept
{
    return glow_enabled &&
           glow_rule != UnitGlowRule::None &&
           tone != UnitStatusTone::Petrified &&
           tone != UnitStatusTone::AlphaDeath &&
           alpha_256 > 180U;
}

inline u32 make_strike_seed(const BattleEntityDrawCmd &cmd, i16 px, i16 py) noexcept
{
    return fx_hash((static_cast<u32>(cmd.unit_type) * 97U) ^
                   (static_cast<u32>(cmd.ability_vfx) * 193U) ^
                   (static_cast<u32>(static_cast<u16>(px)) * 37U) ^
                   (static_cast<u32>(static_cast<u16>(py)) * 73U) ^
                   (static_cast<u32>(cmd.facing) * 17U));
}

inline void add_rgb_clipped(u32 *rgb_fb, const ClippedVp &cvp, i32 x, i32 y, Rgb c) noexcept
{
    add_clipped_pixel(rgb_fb, cvp, x, y, c.r, c.g, c.b);
}

inline void draw_cross_glint(u32 *rgb_fb, const ClippedVp &cvp,
                             i32 cx, i32 cy, Rgb core, Rgb arm, i32 arm_len) noexcept
{
    add_rgb_clipped(rgb_fb, cvp, cx, cy, core);
    for (i32 d = 1; d <= arm_len; d++) {
        const Rgb f = scale_rgb(arm, std::max<i32>(64, 256 - d * 72));
        add_rgb_clipped(rgb_fb, cvp, cx - d, cy, f);
        add_rgb_clipped(rgb_fb, cvp, cx + d, cy, f);
        add_rgb_clipped(rgb_fb, cvp, cx, cy - d, f);
        add_rgb_clipped(rgb_fb, cvp, cx, cy + d, f);
    }
}

/* Primitive 1: Curved asymmetric tapered pixel slash ribbon (zero uniform circles). */
void draw_tapered_slash_ribbon(
    u32 *rgb_fb, const ClippedVp &cvp,
    i32 cx, i32 cy, u32 seed, i32 elapsed, i32 dir_x,
    Rgb core, Rgb mid, Rgb edge, i32 base_len, i32 bend_override = 0) noexcept
{
    const i32 len      = std::clamp<i32>(base_len + static_cast<i32>(seed & 7U) - 3, 10, 18);
    const i32 half     = len >> 1;
    const i32 ang_idx  = static_cast<i32>(((seed >> 3) + static_cast<u32>(dir_x < 0 ? 6 : 0)) & 15U);
    const i32 tx       = static_cast<i32>(kCos256[static_cast<size_t>(ang_idx)]);
    const i32 ty       = static_cast<i32>(kSin256[static_cast<size_t>(ang_idx)]);
    const i32 nx       = -ty;
    const i32 ny       = tx;
    const i32 bend_sgn = (bend_override != 0) ? ((bend_override > 0) ? 1 : -1)
                                              : (((seed & 128U) != 0U) ? 1 : -1);
    const i32 arch     = 3 + static_cast<i32>((seed >> 8) % 4U);
    const i32 fade_256 = std::clamp<i32>(256 - elapsed * 28, 84, 256);
    const i32 slide    = elapsed - 1;
    const i32 denom    = half * half + 1;

    for (i32 s = -half; s <= half; s++) {
        const i32 abs_s = std::abs(s);
        const i32 bow   = bend_sgn * (((half * half - s * s) * arch) / denom);
        const i32 px    = cx + ((tx * (s + slide) + nx * bow) >> 8);
        const i32 py    = cy + ((ty * (s + slide) + ny * bow) >> 8);

        if (elapsed >= 3 && ((fx_hash(seed ^ static_cast<u32>(s + 32) ^ static_cast<u32>(elapsed)) & 3U) == 0U)) {
            continue;
        }

        const i32 tip_fade = std::max<i32>(72, 256 - (abs_s * 160) / (half + 1));
        const i32 w_256    = (tip_fade * fade_256) >> 8;

        if (abs_s <= (half >> 1)) {
            add_rgb_clipped(rgb_fb, cvp, px, py, scale_rgb(core, w_256));
            const i32 ox = (nx >= 0) ? 1 : -1;
            const i32 oy = (ny >= 0) ? 1 : -1;
            const i32 side_x = (std::abs(nx) >= std::abs(ny)) ? ox : 0;
            const i32 side_y = (std::abs(ny) >  std::abs(nx)) ? oy : 0;
            add_rgb_clipped(rgb_fb, cvp, px + side_x, py + side_y, scale_rgb(mid, (w_256 * 200) >> 8));
            if (abs_s <= (half >> 2) && elapsed <= 3) {
                add_rgb_clipped(rgb_fb, cvp, px - side_x, py - side_y, scale_rgb(edge, (w_256 * 150) >> 8));
            }
        } else {
            add_rgb_clipped(rgb_fb, cvp, px, py, scale_rgb(edge, w_256));
        }
    }

    /* Detached trailing slash flecks as swing advances */
    const i32 fleck_cnt = (elapsed >= 2) ? 2 : 1;
    for (i32 f = 0; f < fleck_cnt; f++) {
        const u32 fh = fx_hash(seed ^ static_cast<u32>(f * 131 + elapsed * 29));
        const i32 fs = static_cast<i32>(fh % static_cast<u32>(len)) - half;
        const i32 fo = bend_sgn * (2 + elapsed + static_cast<i32>((fh >> 5) & 3U));
        const i32 fx = cx + ((tx * fs - nx * fo) >> 8);
        const i32 fy = cy + ((ty * fs - ny * fo) >> 8);
        add_rgb_clipped(rgb_fb, cvp, fx, fy, scale_rgb(mid, (fade_256 * 185) >> 8));
    }
}

/* Primitive 2: Jagged terrain-hugging fissure / root / frost cracks + optional crystal spikes. */
void draw_jagged_fissure(
    u32 *rgb_fb, const ClippedVp &cvp,
    i32 cx, i32 ground_y, u32 seed, i32 elapsed,
    Rgb crevice, Rgb rim, bool spike_mode) noexcept
{
    const i32 branches = 2 + static_cast<i32>(seed % 3U);
    const i32 fade_256 = std::clamp<i32>(256 - elapsed * 26, 72, 256);
    const u32 crev_a   = static_cast<u32>((fade_256 * 205) >> 8);
    const u32 rim_a    = static_cast<u32>((fade_256 * 175) >> 8);

    for (i32 b = 0; b < branches; b++) {
        const u32 bh  = fx_hash(seed ^ static_cast<u32>(b * 197 + 13));
        const i32 dir = (((b + static_cast<i32>(bh & 1U)) & 1) == 0) ? 1 : -1;
        const i32 len = std::min<i32>(12, 5 + static_cast<i32>((bh >> 3) % 6U) + std::min<i32>(elapsed, 3));
        i32 px        = cx + static_cast<i32>((bh >> 7) % 5U) - 2;
        i32 py        = ground_y + static_cast<i32>((bh >> 10) % 3U) - 1;

        for (i32 s = 0; s < len; s++) {
            const u32 sh = fx_hash(bh ^ static_cast<u32>(s * 53 + 7));
            if (elapsed >= 4 && ((sh & 3U) == 0U)) {
                continue;
            }
            const i32 step_fade = std::max<i32>(80, 256 - s * 16);
            alpha_blend_clipped(rgb_fb, cvp, px, py, crevice.r, crevice.g, crevice.b,
                                (crev_a * static_cast<u32>(step_fade)) >> 8);
            alpha_blend_clipped(rgb_fb, cvp, px, py - 1, rim.r, rim.g, rim.b,
                                (rim_a * static_cast<u32>(step_fade)) >> 8);

            /* Occasional secondary hairline fork */
            if (s == (len >> 1) && ((bh & 12U) == 0U)) {
                const i32 fy_dir = ((sh & 2U) != 0U) ? 1 : -1;
                alpha_blend_clipped(rgb_fb, cvp, px + dir, py + fy_dir, crevice.r, crevice.g, crevice.b, crev_a);
                alpha_blend_clipped(rgb_fb, cvp, px + dir * 2, py + fy_dir * 2, rim.r, rim.g, rim.b, rim_a >> 1);
            }

            if (spike_mode && (s == 1 || (s == 4 && (sh & 1U) == 0U))) {
                const i32 spike_h = 3 + static_cast<i32>((sh >> 4) % 5U) - std::max<i32>(0, elapsed - 3);
                const i32 tilt    = ((sh & 4U) != 0U) ? dir : 0;
                for (i32 h = 1; h <= spike_h; h++) {
                    const i32 sx = px + ((h * tilt) >> 1);
                    const i32 sy = py - h;
                    const Rgb sc = (h == spike_h) ? Rgb{ 235, 250, 255 } : rim;
                    add_rgb_clipped(rgb_fb, cvp, sx, sy, scale_rgb(sc, fade_256));
                    if (h <= 2) {
                        alpha_blend_clipped(rgb_fb, cvp, sx - dir, sy, crevice.r, crevice.g, crevice.b, rim_a);
                    }
                }
            }

            px += dir;
            if ((sh % 3U) == 0U) {
                py += ((sh & 8U) != 0U) ? 1 : -1;
            }
        }
    }
}

/* Primitive 3: Angled pixel shard/crystal/splinter burst biased along impact vector. */
void draw_shard_burst(
    u32 *rgb_fb, const ClippedVp &cvp,
    i32 cx, i32 cy, u32 seed, i32 elapsed,
    i32 bias_ux, i32 bias_uy, Rgb bright, Rgb mid, i32 count) noexcept
{
    const i32 n        = std::clamp<i32>(count, 1, 8);
    const i32 fade_256 = std::clamp<i32>(256 - elapsed * 28, 70, 256);

    for (i32 i = 0; i < n; i++) {
        const u32 h       = fx_hash(seed ^ static_cast<u32>(i * 227 + 41));
        const i32 ang_idx = static_cast<i32>(h & 15U);
        const i32 raw_dx  = static_cast<i32>(kCos256[static_cast<size_t>(ang_idx)]) + ((bias_ux * 3) >> 2);
        const i32 raw_dy  = static_cast<i32>(kSin256[static_cast<size_t>(ang_idx)]) + ((bias_uy * 3) >> 2);
        i32 ux = 256;
        i32 uy = 0;
        approx_dir_256(raw_dx, raw_dy, ux, uy);

        const i32 base_off = 1 + elapsed * 2 + static_cast<i32>((h >> 5) & 1U);
        const i32 shard_l  = (elapsed <= 2) ? std::min<i32>(4, 2 + static_cast<i32>((h >> 6) & 1U) + elapsed)
                                            : 1;
        for (i32 s = 0; s < shard_l; s++) {
            const i32 dist = base_off + s;
            const i32 px   = cx + ((ux * dist) >> 8);
            const i32 py   = cy + ((uy * dist) >> 8);
            const Rgb col  = (s == shard_l - 1) ? bright : mid;
            const i32 sw   = (s == 0 && shard_l > 1) ? ((fade_256 * 175) >> 8) : fade_256;
            add_rgb_clipped(rgb_fb, cvp, px, py, scale_rgb(col, sw));
        }
    }
}

/* Primitive 4: Undulating tapered flame/plasma tongues cooling from core to dark soot tip. */
void draw_flame_plumes(
    u32 *rgb_fb, const ClippedVp &cvp,
    i32 cx, i32 cy, u32 seed, u32 anim_tick, i32 elapsed,
    Rgb core, Rgb mid, Rgb tip, i32 plume_count) noexcept
{
    const i32 n        = std::clamp<i32>(plume_count, 2, 6);
    const i32 fade_256 = std::clamp<i32>(256 - elapsed * 24, 96, 256);

    for (i32 p = 0; p < n; p++) {
        const u32 h       = fx_hash(seed ^ static_cast<u32>(p * 149 + 19));
        const i32 base_ox = static_cast<i32>(h % 9U) - 4;
        const i32 base_oy = static_cast<i32>((h >> 4) % 3U) - 1;
        const i32 stretch = (elapsed <= 2) ? elapsed : (4 - elapsed);
        const i32 height  = std::clamp<i32>(5 + static_cast<i32>((h >> 7) % 6U) + stretch, 3, 12);
        const u32 flick   = fx_hash(seed ^ static_cast<u32>(p * 61) ^ (anim_tick * 131U));

        for (i32 y = 0; y < height; y++) {
            const i32 wave_arg = static_cast<i32>((flick + static_cast<u32>(y * 3 + p * 5)) & 15U);
            const i32 sway     = (static_cast<i32>(kSin256[static_cast<size_t>(wave_arg)]) * (y + 1)) >> 10;
            const i32 px       = cx + base_ox + sway;
            const i32 py       = cy + base_oy - y;
            const i32 ratio    = (y * 256) / std::max<i32>(1, height - 1);

            if (ratio < 96) {
                add_rgb_clipped(rgb_fb, cvp, px, py, scale_rgb(core, fade_256));
                if (height >= 7 && y <= 2) {
                    const i32 side = ((flick & (1U << static_cast<u32>(y & 3))) != 0U) ? 1 : -1;
                    add_rgb_clipped(rgb_fb, cvp, px + side, py, scale_rgb(mid, (fade_256 * 190) >> 8));
                }
            } else if (ratio < 192) {
                const Rgb mc = lerp_rgb(core, mid, (ratio - 96) * 256 / 96);
                add_rgb_clipped(rgb_fb, cvp, px, py, scale_rgb(mc, (fade_256 * 220) >> 8));
            } else {
                const Rgb tc = lerp_rgb(mid, tip, (ratio - 192) * 256 / 64);
                alpha_blend_clipped(rgb_fb, cvp, px, py, tc.r, tc.g, tc.b,
                                    static_cast<u32>((fade_256 * 175) >> 8));
            }
        }
    }
}

/* Primitive 5: Irregular non-circular drifting pixel wisps (replaces circular smoke balls). */
void draw_organic_wisps(
    u32 *rgb_fb, const ClippedVp &cvp,
    i32 cx, i32 cy, u32 seed, i32 elapsed,
    Rgb main_rgb, Rgb edge_rgb, i32 wisp_count, u32 base_alpha) noexcept
{
    static constexpr std::array<i8, 8> kClusterX = { 0, 1, -1, 2, -2, 0, 1, -1 };
    static constexpr std::array<i8, 8> kClusterY = { 0, 0, 1, -1, 0, -1, 1, -2 };

    const i32 n = std::clamp<i32>(wisp_count, 2, 7);
    for (i32 w = 0; w < n; w++) {
        const u32 h   = fx_hash(seed ^ static_cast<u32>(w * 173 + 23));
        const i32 dx  = static_cast<i32>(h % 13U) - 6 + (((h & 1U) != 0U ? 1 : -1) * (elapsed >> 1));
        const i32 dy  = static_cast<i32>((h >> 4) % 9U) - 4 - elapsed - (elapsed >> 1);
        const i32 wx  = cx + dx;
        const i32 wy  = cy + dy;
        const i32 pts = 2 + static_cast<i32>((h >> 8) % 4U); /* 2..5 irregular pixels */
        const i32 a_fade = std::max<i32>(24, static_cast<i32>(base_alpha) - elapsed * 14);

        for (i32 p = 0; p < pts; p++) {
            const u32 ph = fx_hash(h ^ static_cast<u32>(p * 37 + 11));
            if (elapsed >= 3 && ((ph & 3U) == 0U)) {
                continue;
            }
            const size_t ci = static_cast<size_t>((ph + static_cast<u32>(p * 3)) & 7U);
            const i32 ox    = static_cast<i32>(kClusterX[ci]);
            const i32 oy    = static_cast<i32>(kClusterY[ci]);
            const bool edge = (p >= pts - 1);
            const Rgb col   = edge ? edge_rgb : main_rgb;
            const u32 al    = static_cast<u32>(edge ? ((a_fade * 165) >> 8) : a_fade);
            alpha_blend_clipped(rgb_fb, cvp, wx + ox, wy + oy, col.r, col.g, col.b, al);
        }
    }
}

void draw_parabolic_arc(
    u32 *rgb_fb, const ClippedVp &cvp,
    i32 x1, i32 y1, i32 x2, i32 y2, i32 arc_lift,
    u32 seed, i32 elapsed, Rgb col, i32 inten) noexcept
{
    constexpr i32 kSteps = 16;
    for (i32 i = 0; i <= kSteps; i++) {
        /* Broken stone-skip dash pattern that shifts slightly as elapsed advances */
        if (((i + elapsed) % 4) == 2) {
            continue;
        }
        const i32 px    = x1 + ((x2 - x1) * i) / kSteps;
        const i32 lin_y = y1 + ((y2 - y1) * i) / kSteps;
        const i32 lift  = (i * (kSteps - i) * arc_lift) >> 6;
        const i32 py    = lin_y - lift;
        const i32 fade  = std::max<i32>(80, inten - std::abs(i - (kSteps >> 1)) * 6);
        add_rgb_clipped(rgb_fb, cvp, px, py, scale_rgb(col, fade));
        if ((i & 3) == 0) {
            const u32 sh = fx_hash(seed ^ static_cast<u32>(i * 47 + elapsed * 13));
            add_rgb_clipped(rgb_fb, cvp,
                            px + static_cast<i32>(sh % 3U) - 1,
                            py + (((sh & 4U) != 0U) ? 1 : -1),
                            scale_rgb(col, fade >> 1));
        }
    }
}

template <typename Fn>
void step_beam_line(i32 x1, i32 y1, i32 x2, i32 y2, Fn &&per_step) noexcept
{
    const i32 cx1   = std::clamp<i32>(x1, -256, 640);
    const i32 cy1   = std::clamp<i32>(y1, -256, 512);
    const i32 cx2   = std::clamp<i32>(x2, -256, 640);
    const i32 cy2   = std::clamp<i32>(y2, -256, 512);
    const i32 dx    = std::abs(cx2 - cx1);
    const i32 dy    = std::abs(cy2 - cy1);
    const i32 sx    = (cx1 < cx2) ? 1 : -1;
    const i32 sy    = (cy1 < cy2) ? 1 : -1;
    const i32 steps = (dx >= dy) ? dx : dy;
    i32 err         = dx - dy;
    i32 cx          = cx1;
    i32 cy          = cy1;

    for (i32 i = 0; i <= steps; i++) {
        per_step(cx, cy, static_cast<u16>(i));
        if (cx == cx2 && cy == cy2) {
            break;
        }
        const i32 e2 = err * 2;
        if (e2 > -dy) {
            err -= dy;
            cx += sx;
        }
        if (e2 < dx) {
            err += dx;
            cy += sy;
        }
    }
}

/* Shared jagged forked lightning arc with secondary branches and angled shard impact. */
void draw_forked_bolt(
    u32 *rgb_fb, const ClippedVp &cvp,
    i32 x1, i32 y1, i32 x2, i32 y2,
    u32 seed, u8 phase, bool draw_impact_burst) noexcept
{
    i32 ux = 256;
    i32 uy = 0;
    approx_dir_256(x2 - x1, y2 - y1, ux, uy);
    const i32 nx = -uy;
    const i32 ny = ux;

    constexpr i32 kSegs = 6;
    std::array<i32, kSegs + 1> bx{};
    std::array<i32, kSegs + 1> by{};
    bx[0] = x1;
    by[0] = y1;
    bx[kSegs] = x2;
    by[kSegs] = y2;

    for (i32 s = 1; s < kSegs; s++) {
        const u32 h   = fx_hash(seed ^ static_cast<u32>(s * 97 + phase * 31));
        const i32 jit = static_cast<i32>(h % 9U) - 4;
        const i32 lx  = x1 + ((x2 - x1) * s) / kSegs;
        const i32 ly  = y1 + ((y2 - y1) * s) / kSegs;
        bx[static_cast<size_t>(s)] = lx + ((nx * jit) >> 8);
        by[static_cast<size_t>(s)] = ly + ((ny * jit) >> 8);
    }

    for (i32 s = 0; s < kSegs; s++) {
        const i32 sx1 = bx[static_cast<size_t>(s)];
        const i32 sy1 = by[static_cast<size_t>(s)];
        const i32 sx2 = bx[static_cast<size_t>(s + 1)];
        const i32 sy2 = by[static_cast<size_t>(s + 1)];
        step_beam_line(sx1, sy1, sx2, sy2, [&](i32 x, i32 y, u16) {
            add_clipped_pixel(rgb_fb, cvp, x, y - 1, 80, 175, 255);
            add_clipped_pixel(rgb_fb, cvp, x, y + 1, 80, 175, 255);
            max_clipped_pixel(rgb_fb, cvp, x, y, 0xF4, 0xFB, 0xFF);
        });
    }

    /* 2 asymmetric crackling side forks branching off interior vertices */
    for (i32 f = 0; f < 2; f++) {
        const u32 fh  = fx_hash(seed ^ static_cast<u32>(f * 263 + phase * 17 + 5));
        const size_t vi = static_cast<size_t>(1 + static_cast<i32>(fh % static_cast<u32>(kSegs - 1)));
        const i32 fx1 = bx[vi];
        const i32 fy1 = by[vi];
        const i32 side = ((fh & 1U) != 0U) ? 1 : -1;
        const i32 f_len = 5 + static_cast<i32>((fh >> 3) % 5U);
        const i32 fx2 = fx1 + (((ux * 2 + nx * side * 3) * f_len) >> 10);
        const i32 fy2 = fy1 + (((uy * 2 + ny * side * 3) * f_len) >> 10);
        step_beam_line(fx1, fy1, fx2, fy2, [&](i32 x, i32 y, u16 step) {
            if (step <= 2U) {
                max_clipped_pixel(rgb_fb, cvp, x, y, 190, 232, 255);
            } else {
                add_clipped_pixel(rgb_fb, cvp, x, y, 95, 190, 255);
            }
        });
    }

    if (draw_impact_burst) {
        draw_shard_burst(rgb_fb, cvp, x2, y2, seed ^ 0x4E11U, static_cast<i32>(phase & 1U),
                         ux, uy, Rgb{ 235, 250, 255 }, Rgb{ 90, 195, 255 }, 5);
    }
}

constexpr UnitFxProfile kFallbackUnitProfile = {
    9U, 3U, UnitGlowRule::None, 0U, 0U, 0U, 0U, 0U, AmbientParticle::None
};

} // namespace

/* Full 42-unit FX profile table indexed by unit_id (0..41) */
const std::array<UnitFxProfile, 42> kUnitFxProfiles = {{
    /*  0: fighter         */ { 10U, 3U, UnitGlowRule::BlueWeapon, 1U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  1: mage            */ {  9U, 3U, UnitGlowRule::ArcaneAura, 0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  2: cleric          */ {  9U, 3U, UnitGlowRule::RedStaff,   0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  3: thief           */ {  9U, 3U, UnitGlowRule::BlueWeapon, 2U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  4: red dragon      */ { 21U, 5U, UnitGlowRule::None,       0U, 255U, 125U,  25U, 12U, AmbientParticle::Embers },
    /*  5: archer          */ {  9U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  6: skeleton        */ {  9U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  7: orc             */ {  9U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  8: elf             */ {  9U, 3U, UnitGlowRule::BlueWeapon, 1U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /*  9: evil fighter    */ { 10U, 3U, UnitGlowRule::BlueWeapon, 1U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 10: dwarf           */ {  9U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 11: halfling        */ {  7U, 2U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 12: carrion crawler */ { 13U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 13: giant ant       */ { 13U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 14: harpy           */ { 10U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 15: dire wolf       */ { 12U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 16: giant bat       */ { 10U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 17: blast spore     */ {  8U, 3U, UnitGlowRule::SporeGlow,  0U,   0U,   0U,   0U,  0U, AmbientParticle::SporeDust },
    /* 18: kobold          */ {  7U, 2U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 19: obsidian statue */ { 12U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 20: giant toad      */ { 12U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 21: hobgoblin       */ {  9U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 22: goblin          */ {  7U, 2U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 23: manscorpion     */ { 13U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 24: giant scorpion  */ { 12U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 25: wood golem      */ { 12U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 26: evil mage       */ {  9U, 3U, UnitGlowRule::ArcaneAura, 0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 27: medusa          */ {  9U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 28: evil cleric     */ {  9U, 3U, UnitGlowRule::RedStaff,   0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 29: evil thief      */ {  9U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 30: wight           */ {  9U, 3U, UnitGlowRule::UndeadCold, 0U,   0U,   0U,   0U,  0U, AmbientParticle::ColdMist },
    /* 31: blue dragon     */ { 21U, 5U, UnitGlowRule::None,       0U,  80U, 185U, 255U, 12U, AmbientParticle::None },
    /* 32: purple worm     */ { 18U, 5U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 33: griffon         */ { 15U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 34: stone giant     */ { 13U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 35: troll           */ { 12U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 36: fire giant      */ { 14U, 4U, UnitGlowRule::FireTips,   0U, 255U, 130U,  30U, 10U, AmbientParticle::Embers },
    /* 37: lesser phoenix  */ { 13U, 4U, UnitGlowRule::FireTips,   0U,   0U,   0U,   0U,  0U, AmbientParticle::Embers },
    /* 38: minotaur        */ { 13U, 4U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 39: cockatrice      */ {  8U, 3U, UnitGlowRule::None,       0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 40: vampire         */ {  9U, 3U, UnitGlowRule::CrimsonEye, 0U,   0U,   0U,   0U,  0U, AmbientParticle::None },
    /* 41: Mindark         */ { 11U, 3U, UnitGlowRule::ArcaneAura, 0U,   0U,   0U,   0U,  0U, AmbientParticle::ArcaneMotes }
}};

/* Full 15-spell FX profile table indexed by 1-based spell_id (1..15; 0 = none) */
const std::array<SpellFxProfile, 16> kSpellFxProfiles = {{
    /*  0: none                    */ {   0U,   0U,   0U,  0U,   0U, 256U },
    /*  1: lightning bolt          */ {  75U, 175U, 255U, 16U, 170U, 256U },
    /*  2: magic missile           */ { 150U, 120U, 255U,  9U, 135U, 256U },
    /*  3: charm person            */ { 255U,  95U, 200U,  9U, 115U, 256U },
    /*  4: fireball                */ { 255U, 130U,  25U, 14U, 175U, 256U },
    /*  5: charm monsters          */ { 255U,  85U, 190U, 10U, 120U, 256U },
    /*  6: hold person (mage)      */ { 255U, 195U,  65U,  9U, 120U, 256U },
    /*  7: sleep                   */ { 105U, 135U, 255U, 10U, 105U, 224U },
    /*  8: web                     */ { 210U, 225U, 240U,  4U,  75U, 176U },
    /*  9: hold person (cleric)    */ { 255U, 215U,  95U,  9U, 120U, 256U },
    /* 10: charm (vampire/monster) */ { 230U,  60U, 150U,  9U, 115U, 256U },
    /* 11: finger of death         */ {  95U, 235U, 115U, 11U, 150U, 256U },
    /* 12: death                   */ { 145U,  70U, 220U, 12U, 155U, 256U },
    /* 13: disintegrate            */ { 130U, 255U,  75U, 13U, 165U, 256U },
    /* 14: flesh to stone          */ { 185U, 210U, 235U, 10U, 125U, 256U },
    /* 15: mass charm              */ { 255U, 105U, 215U, 12U, 125U, 256U }
}};

const UnitFxProfile &unit_fx_profile(u8 unit_type) noexcept
{
    if (unit_type >= kUnitFxProfiles.size()) {
        return kFallbackUnitProfile;
    }
    return kUnitFxProfiles[unit_type];
}

const SpellFxProfile &spell_fx_profile(u8 spell_id) noexcept
{
    if (spell_id >= kSpellFxProfiles.size()) {
        return kSpellFxProfiles[0];
    }
    return kSpellFxProfiles[spell_id];
}

bool UnitFxCompositor::is_glow_enabled(const UnitFxProfile &prof, u8 anim_variant) noexcept
{
    const u8 tier = static_cast<u8>(anim_variant % 3U);
    return tier >= prof.min_glow_tier && prof.glow_rule != UnitGlowRule::None;
}

u8 *UnitFxCompositor::decode_sprite_scratch(SpriteBlitter &blitter, void *sprite_data, char flip) noexcept
{
    const size_t total_bytes = static_cast<size_t>(kScratchStride) * static_cast<size_t>(kScratchH);
    if (decode_scratch_.size() < total_bytes) {
        decode_scratch_.assign(total_bytes, 0U);
    } else {
        for (i16 y = 0; y < kScratchH; y++) {
            std::memset(decode_scratch_.data() + static_cast<size_t>(y) * static_cast<size_t>(kScratchStride),
                        0, static_cast<size_t>(kScratchW));
        }
    }

    if (sprite_data != nullptr) {
        RectBuf scratch_clip = {
            0, 0,
            static_cast<i16>(kScratchW - 1), static_cast<i16>(kScratchH - 1),
            decode_scratch_.data()
        };
        blitter.blit(sprite_data, kScratchAnchorX, kScratchAnchorY, &scratch_clip, 16U, flip);
    }

    return decode_scratch_.data();
}

void UnitFxCompositor::draw_soft_ellipse_shadow(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, i16 rx, i16 ry,
    u8 max_dark_256) const noexcept
{
    if (rgb_fb == nullptr || rx <= 0 || ry <= 0 || max_dark_256 == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 y1 = std::max<i32>(cvp.y1, static_cast<i32>(cy) - static_cast<i32>(ry));
    const i32 y2 = std::min<i32>(cvp.y2, static_cast<i32>(cy) + static_cast<i32>(ry));
    const i32 x1 = std::max<i32>(cvp.x1, static_cast<i32>(cx) - static_cast<i32>(rx));
    const i32 x2 = std::min<i32>(cvp.x2, static_cast<i32>(cx) + static_cast<i32>(rx));
    if (y1 > y2 || x1 > x2) {
        return;
    }

    const i32 rx2      = static_cast<i32>(rx) * static_cast<i32>(rx);
    const i32 ry2      = static_cast<i32>(ry) * static_cast<i32>(ry);
    const i32 max_dark = static_cast<i32>(max_dark_256);

    for (i32 y = y1; y <= y2; y++) {
        const i32 dy      = y - static_cast<i32>(cy);
        const i32 ry_term = (dy * dy * 256) / ry2;
        if (ry_term >= 256) {
            continue;
        }
        u32 *row = rgb_fb + static_cast<size_t>(y) * static_cast<size_t>(kFbWidth);
        for (i32 x = x1; x <= x2; x++) {
            const i32 dx = x - static_cast<i32>(cx);
            const i32 d2 = (dx * dx * 256) / rx2 + ry_term;
            if (d2 >= 256) {
                continue;
            }
            const i32 w       = 256 - d2;
            const i32 falloff = (w * w) >> 8;
            const i32 dark    = (max_dark * falloff) >> 8;
            if (dark <= 0) {
                continue;
            }
            const i32 keep   = 256 - dark;
            const u32 c      = row[x];
            const i32 src_b  = static_cast<i32>(c & 0xFFU);
            const i32 r      = (static_cast<i32>((c >> 16) & 0xFFU) * keep) >> 8;
            const i32 g      = (static_cast<i32>((c >> 8)  & 0xFFU) * keep) >> 8;
            const i32 b_mod  = (src_b * keep) >> 8;
            const i32 bounce = std::min<i32>(dark / 24, (src_b - b_mod) >> 1);
            row[x] = pack_rgb(r, g, b_mod + bounce);
        }
    }
}

void UnitFxCompositor::draw_unit_shadow(
    u32 *rgb_fb, const RectBuf &vp,
    const BattleEntityDrawCmd &cmd,
    i16 ground_y, u8 sun_vis_255) const noexcept
{
    if (rgb_fb == nullptr || cmd.flee_state == 2U) {
        return;
    }

    const UnitFxProfile &prof = unit_fx_profile(cmd.unit_type);
    i32 dark = 56 + ((76 * static_cast<i32>(sun_vis_255)) >> 8);

    i16 cx = cmd.screen_x;
    i16 cy = cmd.screen_y;
    i16 rx = static_cast<i16>(prof.shadow_rx);
    const i16 ry = static_cast<i16>(prof.shadow_ry);

    if (cmd.is_flying != 0U) {
        const i32 alt    = std::max<i32>(0, static_cast<i32>(ground_y) - static_cast<i32>(cmd.screen_y));
        const i32 alt_dx = std::clamp<i32>(alt / 5, 0, 12);
        cx   = static_cast<i16>(static_cast<i32>(cmd.screen_x) + alt_dx);
        cy   = ground_y;
        rx   = static_cast<i16>(static_cast<i32>(prof.shadow_rx) + (alt / 12));
        dark = std::max<i32>(62, dark - ((alt * 2) / 3));
    }

    if (cmd.state == 2U && cmd.frame_idx != 0x12U) {
        const i32 death_alpha = std::clamp<i32>(static_cast<i32>(cmd.action_timer) * 25, 16, 256);
        dark = (dark * death_alpha) >> 8;
    }

    draw_soft_ellipse_shadow(rgb_fb, vp, cx, cy, rx, ry, clamp_u8(dark));
}

void UnitFxCompositor::draw_cast_effect_shadow(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, i16 ground_y, i16 base_rx,
    u8 sun_vis_255, u8 max_dark_256) const noexcept
{
    if (rgb_fb == nullptr || base_rx <= 0 || sun_vis_255 == 0U || max_dark_256 == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 alt = std::max<i32>(0, static_cast<i32>(ground_y) - static_cast<i32>(cy));
    if (alt > kMaxShAlt) {
        return;
    }

    const i32 sun_scaled = (static_cast<i32>(max_dark_256) * static_cast<i32>(sun_vis_255)) >> 8;
    const i32 alt_fade   = ((kMaxShAlt + 1 - alt) * 256) / (kMaxShAlt + 1);
    const i32 peak_dark  = (sun_scaled * alt_fade) >> 8;
    if (peak_dark <= 0) {
        return;
    }

    const i32 shadow_dx = alt >> 2;
    const i32 sx        = static_cast<i32>(cx) + shadow_dx;
    const i32 sy        = static_cast<i32>(ground_y);
    const i32 rx        = std::clamp<i32>(static_cast<i32>(base_rx) + (alt >> 4), 1, 16);
    const i32 ry        = std::clamp<i32>((rx + 2) / 3, 1, 3);
    const i32 rx2       = rx * rx;
    const i32 ry2       = ry * ry;
    const u32 seed      = fx_hash((static_cast<u32>(static_cast<u16>(cx)) * 37U) ^
                                  (static_cast<u32>(static_cast<u16>(ground_y)) * 73U));

    for (i32 oy = -ry; oy <= ry; oy++) {
        const i32 ry_term = (oy * oy * 256) / ry2;
        for (i32 ox = -rx; ox <= rx; ox++) {
            if (ox == 0 && oy == 0) {
                darken_shadow_clipped(rgb_fb, cvp, sx, sy, peak_dark);
                continue;
            }
            const i32 d2   = (ox * ox * 256) / rx2 + ry_term;
            const i32 warp = static_cast<i32>(fx_hash(seed ^ static_cast<u32>((ox + 32) * 17 + (oy + 8) * 59)) & 63U) - 24;
            const i32 eff  = d2 + warp;
            if (eff >= 256) {
                continue;
            }
            const i32 w    = 256 - std::max<i32>(0, eff);
            const i32 dark = (peak_dark * ((w * w) >> 8)) >> 8;
            if (dark > 0) {
                darken_shadow_clipped(rgb_fb, cvp, sx + ox, sy + oy, dark);
            }
        }
    }
}

void UnitFxCompositor::draw_radial_glow(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, i16 radius,
    u8 gr, u8 gg, u8 gb, u8 intensity_256) const noexcept
{
    if (rgb_fb == nullptr || radius <= 0 || intensity_256 == 0U || (gr | gg | gb) == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 rad = static_cast<i32>(radius);
    const i32 y1  = std::max<i32>(cvp.y1, static_cast<i32>(cy) - rad + 1);
    const i32 y2  = std::min<i32>(cvp.y2, static_cast<i32>(cy) + rad - 1);
    const i32 x1  = std::max<i32>(cvp.x1, static_cast<i32>(cx) - rad + 1);
    const i32 x2  = std::min<i32>(cvp.x2, static_cast<i32>(cx) + rad - 1);
    if (y1 > y2 || x1 > x2) {
        return;
    }

    const i32 r2    = rad * rad;
    const i32 inten = static_cast<i32>(intensity_256);

    for (i32 y = y1; y <= y2; y++) {
        const i32 dy  = y - static_cast<i32>(cy);
        const i32 dy2 = dy * dy;
        u32 *row      = rgb_fb + static_cast<size_t>(y) * static_cast<size_t>(kFbWidth);
        for (i32 x = x1; x <= x2; x++) {
            const i32 dx = x - static_cast<i32>(cx);
            const i32 d2 = dx * dx + dy2;
            if (d2 >= r2) {
                continue;
            }
            const i32 t = ((r2 - d2) * 256) / r2;
            const i32 w = (t * t * inten) >> 16;
            if (w <= 0) {
                continue;
            }
            const i32 ar = (static_cast<i32>(gr) * w) >> 8;
            const i32 ag = (static_cast<i32>(gg) * w) >> 8;
            const i32 ab = (static_cast<i32>(gb) * w) >> 8;
            if ((ar | ag | ab) != 0) {
                add_rgb_pixel(row[x], ar, ag, ab);
            }
        }
    }
}

void UnitFxCompositor::blit_unit_sprite(
    u32 *rgb_fb, const RectBuf &vp, const u32 *pal_lut,
    i16 dst_ax, i16 dst_ay, u8 sun_vis_255, u16 alpha_256,
    UnitStatusTone tone, u8 hit_flash,
    UnitGlowRule glow_rule, bool glow_enabled) const noexcept
{
    const size_t min_bytes = static_cast<size_t>(kScratchStride) * static_cast<size_t>(kScratchH);
    if (rgb_fb == nullptr || pal_lut == nullptr || alpha_256 == 0U || decode_scratch_.size() < min_bytes) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }
    const ScratchWindow win = compute_scratch_window(cvp, dst_ax, dst_ay);
    if (!win.valid) {
        return;
    }

    const UnitShadeParams sp = make_unit_shade_params(sun_vis_255, tone, hit_flash);
    const u8 *scratch        = decode_scratch_.data();

    /* Pass 1: directional sunlight, cool shadow ambient, sun-rim, status shading, hit-flash & alpha */
    for (i32 sy = win.sy1; sy <= win.sy2; sy++) {
        const size_t s_row = static_cast<size_t>(sy) * static_cast<size_t>(kScratchStride);
        u32 *dst_row       = rgb_fb + static_cast<size_t>(win.base_y + sy) * static_cast<size_t>(kFbWidth);
        for (i32 sx = win.sx1; sx <= win.sx2; sx++) {
            const u8 idx = scratch[s_row + static_cast<size_t>(sx)];
            if (idx == 0U) {
                continue;
            }

            const bool is_edge = (sx == 0 || scratch[s_row + static_cast<size_t>(sx - 1)] == 0U) ||
                                 (sy == 0 || scratch[s_row - static_cast<size_t>(kScratchStride) + static_cast<size_t>(sx)] == 0U);
            shade_and_blend_unit_pixel(dst_row[win.base_x + sx], pal_lut[idx], sp, is_edge, alpha_256);
        }
    }

    /* Pass 2: selective additive emissive glow */
    if (!should_emit_unit_glow(glow_enabled, glow_rule, tone, alpha_256)) {
        return;
    }

    for (i32 sy = win.sy1; sy <= win.sy2; sy++) {
        const size_t s_row = static_cast<size_t>(sy) * static_cast<size_t>(kScratchStride);
        const i16 dst_y    = static_cast<i16>(win.base_y + sy);
        for (i32 sx = win.sx1; sx <= win.sx2; sx++) {
            const u8 idx = scratch[s_row + static_cast<size_t>(sx)];
            if (idx == 0U) {
                continue;
            }
            const u32 raw   = pal_lut[idx];
            const i32 raw_r = static_cast<i32>((raw >> 16) & 0xFFU);
            const i32 raw_g = static_cast<i32>((raw >> 8)  & 0xFFU);
            const i32 raw_b = static_cast<i32>(raw         & 0xFFU);
            const bool is_edge = (glow_rule == UnitGlowRule::UndeadCold) &&
                                 ((sx == 0 || scratch[s_row + static_cast<size_t>(sx - 1)] == 0U) ||
                                  (sy == 0 || scratch[s_row - static_cast<size_t>(kScratchStride) + static_cast<size_t>(sx)] == 0U));

            i16 rad = 0;
            u8 gr = 0U, gg = 0U, gb = 0U, inten = 0U;
            if (eval_unit_glow(glow_rule, raw_r, raw_g, raw_b, is_edge, rad, gr, gg, gb, inten)) {
                draw_radial_glow(rgb_fb, vp, static_cast<i16>(win.base_x + sx), dst_y,
                                 rad, gr, gg, gb, inten);
            }
        }
    }
}

void UnitFxCompositor::blit_rgba_unit_sprite(
    u32 *rgb_fb, const RectBuf &vp, const RgbaSprite &strip,
    u8 frame_idx, u8 frame_count, bool flip_x,
    i16 dst_ax, i16 dst_ay, u8 sun_vis_255, u16 alpha_256,
    UnitStatusTone tone, u8 hit_flash,
    UnitGlowRule glow_rule, bool glow_enabled) const noexcept
{
    if (rgb_fb == nullptr || alpha_256 == 0U || strip.empty() ||
        frame_count == 0U || frame_idx >= frame_count) {
        return;
    }
    const size_t min_px = static_cast<size_t>(strip.width) * static_cast<size_t>(strip.height);
    if (strip.pixels.size() < min_px) {
        return;
    }
    const u16 cell_w = static_cast<u16>(strip.width / frame_count);
    const u16 cell_h = strip.height;
    if (cell_w == 0U || cell_h == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i16 anchor_x = static_cast<i16>(cell_w >> 1);
    const i16 anchor_y = static_cast<i16>(static_cast<i32>(cell_h) - 4);
    const i16 eff_ax   = flip_x ? static_cast<i16>(static_cast<i32>(cell_w) - 1 - anchor_x) : anchor_x;
    const i32 base_x   = static_cast<i32>(dst_ax) - static_cast<i32>(eff_ax);
    const i32 base_y   = static_cast<i32>(dst_ay) - static_cast<i32>(anchor_y);
    const i32 lx1      = std::max<i32>(0, static_cast<i32>(cvp.x1) - base_x);
    const i32 ly1      = std::max<i32>(0, static_cast<i32>(cvp.y1) - base_y);
    const i32 lx2      = std::min<i32>(static_cast<i32>(cell_w) - 1, static_cast<i32>(cvp.x2) - base_x);
    const i32 ly2      = std::min<i32>(static_cast<i32>(cell_h) - 1, static_cast<i32>(cvp.y2) - base_y);
    if (lx1 > lx2 || ly1 > ly2) {
        return;
    }

    const UnitShadeParams sp = make_unit_shade_params(sun_vis_255, tone, hit_flash);
    const size_t stride      = static_cast<size_t>(strip.width);
    const size_t frame_off_x = static_cast<size_t>(frame_idx) * static_cast<size_t>(cell_w);
    const u32 *pixels        = strip.pixels.data();

    auto is_cell_edge = [&](i32 lx, i32 ly, size_t row_off, size_t src_x) noexcept -> bool {
        if (lx == 0 || ly == 0) {
            return true;
        }
        const size_t left_sx = flip_x ? (src_x + 1U) : (src_x - 1U);
        const u32 left_px    = pixels[row_off + frame_off_x + left_sx];
        const u32 top_px     = pixels[(row_off - stride) + frame_off_x + src_x];
        return ((left_px >> 24) & 0xFFU) == 0U || ((top_px >> 24) & 0xFFU) == 0U;
    };

    /* Pass 1: lighting, cool shadow ambient, sun-rim, status tones, hit-flash & straight alpha */
    for (i32 ly = ly1; ly <= ly2; ly++) {
        const size_t row_off = static_cast<size_t>(ly) * stride;
        u32 *dst_row         = rgb_fb + static_cast<size_t>(base_y + ly) * static_cast<size_t>(kFbWidth);
        for (i32 lx = lx1; lx <= lx2; lx++) {
            const size_t src_x = flip_x
                ? static_cast<size_t>(static_cast<i32>(cell_w) - 1 - lx)
                : static_cast<size_t>(lx);
            const u32 argb = pixels[row_off + frame_off_x + src_x];
            const u32 px_a = (argb >> 24) & 0xFFU;
            if (px_a == 0U) {
                continue;
            }
            const bool is_edge   = is_cell_edge(lx, ly, row_off, src_x);
            const u32 eff_alpha  = ((px_a + (px_a >> 7)) * static_cast<u32>(alpha_256)) >> 8;
            shade_and_blend_unit_pixel(dst_row[base_x + lx], argb, sp, is_edge, eff_alpha);
        }
    }

    /* Pass 2: selective additive emissive glow (suppressed when Petrified, AlphaDeath, or alpha <= 180) */
    if (!should_emit_unit_glow(glow_enabled, glow_rule, tone, alpha_256)) {
        return;
    }

    for (i32 ly = ly1; ly <= ly2; ly++) {
        const size_t row_off = static_cast<size_t>(ly) * stride;
        const i16 dst_y      = static_cast<i16>(base_y + ly);
        for (i32 lx = lx1; lx <= lx2; lx++) {
            const size_t src_x = flip_x
                ? static_cast<size_t>(static_cast<i32>(cell_w) - 1 - lx)
                : static_cast<size_t>(lx);
            const u32 argb = pixels[row_off + frame_off_x + src_x];
            const u32 px_a = (argb >> 24) & 0xFFU;
            if (px_a <= 180U) {
                continue;
            }
            const i32 raw_r = static_cast<i32>((argb >> 16) & 0xFFU);
            const i32 raw_g = static_cast<i32>((argb >> 8)  & 0xFFU);
            const i32 raw_b = static_cast<i32>(argb         & 0xFFU);
            const bool is_edge = (glow_rule == UnitGlowRule::UndeadCold) &&
                                 is_cell_edge(lx, ly, row_off, src_x);

            i16 rad = 0;
            u8 gr = 0U, gg = 0U, gb = 0U, inten = 0U;
            if (eval_unit_glow(glow_rule, raw_r, raw_g, raw_b, is_edge, rad, gr, gg, gb, inten)) {
                draw_radial_glow(rgb_fb, vp, static_cast<i16>(base_x + lx), dst_y,
                                 rad, gr, gg, gb, inten);
            }
        }
    }
}

void UnitFxCompositor::blit_fx_sprite(
    u32 *rgb_fb, const RectBuf &vp, const u32 *pal_lut,
    i16 dst_ax, i16 dst_ay, u16 alpha_256,
    u8 glow_r, u8 glow_g, u8 glow_b,
    u8 glow_rad, u8 glow_intensity_256) const noexcept
{
    const size_t min_bytes = static_cast<size_t>(kScratchStride) * static_cast<size_t>(kScratchH);
    if (rgb_fb == nullptr || pal_lut == nullptr || decode_scratch_.size() < min_bytes) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }
    const ScratchWindow win = compute_scratch_window(cvp, dst_ax, dst_ay);
    if (!win.valid) {
        return;
    }

    const u8 *scratch = decode_scratch_.data();
    i32 min_x = kFbWidth;
    i32 max_x = -1;
    i32 min_y = kFbHeight;
    i32 max_y = -1;

    const bool want_flecks = (glow_rad > 0U && glow_intensity_256 > 0U && (glow_r | glow_g | glow_b) != 0U);
    const u32 fleck_seed   = want_flecks
        ? fx_hash((static_cast<u32>(static_cast<u16>(dst_ax)) * 97U) ^
                  (static_cast<u32>(static_cast<u16>(dst_ay)) * 193U) ^
                  (static_cast<u32>(glow_r) << 16) ^
                  (static_cast<u32>(glow_g) << 8) ^
                  static_cast<u32>(glow_b))
        : 0U;

    struct OuterFlecks {
        i32 x;
        i32 y;
        i8  dx;
        i8  dy;
    };
    struct Dir {
        i8 dx;
        i8 dy;
    };
    std::array<OuterFlecks, 24> edge_pts{};
    size_t edge_cnt = 0U;
    u32 seen_edges  = 0U;

    for (i32 sy = win.sy1; sy <= win.sy2; sy++) {
        const size_t s_row = static_cast<size_t>(sy) * static_cast<size_t>(kScratchStride);
        const i32 dst_y    = win.base_y + sy;
        u32 *dst_row       = rgb_fb + static_cast<size_t>(dst_y) * static_cast<size_t>(kFbWidth);
        for (i32 sx = win.sx1; sx <= win.sx2; sx++) {
            const u8 idx = scratch[s_row + static_cast<size_t>(sx)];
            if (idx == 0U) {
                continue;
            }
            const i32 dst_x = win.base_x + sx;
            if (dst_x < min_x) min_x = dst_x;
            if (dst_x > max_x) max_x = dst_x;
            if (dst_y < min_y) min_y = dst_y;
            if (dst_y > max_y) max_y = dst_y;

            if (alpha_256 > 0U) {
                const u32 raw = pal_lut[idx];
                const i32 r   = static_cast<i32>((raw >> 16) & 0xFFU);
                const i32 g   = static_cast<i32>((raw >> 8)  & 0xFFU);
                const i32 b   = static_cast<i32>(raw         & 0xFFU);
                alpha_blend_pixel(dst_row[dst_x], r, g, b, alpha_256);
            }

            if (want_flecks) {
                std::array<Dir, 4> open_dirs{};
                u32 open_cnt = 0U;
                if (sx > 0 && scratch[s_row + static_cast<size_t>(sx - 1)] == 0U) {
                    open_dirs[open_cnt++] = { -1, 0 };
                }
                if (sx + 1 < kScratchW && scratch[s_row + static_cast<size_t>(sx + 1)] == 0U) {
                    open_dirs[open_cnt++] = { 1, 0 };
                }
                if (sy > 0 && scratch[s_row - static_cast<size_t>(kScratchStride) + static_cast<size_t>(sx)] == 0U) {
                    open_dirs[open_cnt++] = { 0, -1 };
                }
                if (sy + 1 < kScratchH && scratch[s_row + static_cast<size_t>(kScratchStride) + static_cast<size_t>(sx)] == 0U) {
                    open_dirs[open_cnt++] = { 0, 1 };
                }
                if (open_cnt > 0U) {
                    const u32 eh = fx_hash(fleck_seed ^ (seen_edges * 2654435761U) ^
                                           (static_cast<u32>(sx) * 31U) ^ static_cast<u32>(sy));
                    const Dir d  = open_dirs[eh % open_cnt];
                    const OuterFlecks cand = { dst_x + d.dx, dst_y + d.dy, d.dx, d.dy };
                    seen_edges++;
                    if (edge_cnt < edge_pts.size()) {
                        edge_pts[edge_cnt++] = cand;
                    } else {
                        const u32 slot = fx_hash(eh ^ 0x9E3779B9U) % seen_edges;
                        if (slot < static_cast<u32>(edge_pts.size())) {
                            edge_pts[slot] = cand;
                        }
                    }
                }
            }
        }
    }

    /* Replace circular backing glow with 4..6 asymmetric silhouette-hugging spark flecks */
    if (want_flecks && min_x <= max_x) {
        const Rgb col     = { static_cast<i32>(glow_r), static_cast<i32>(glow_g), static_cast<i32>(glow_b) };
        const i32 inten   = static_cast<i32>(glow_intensity_256);
        const i32 fleck_n = 4 + static_cast<i32>(fleck_seed % 3U);

        if (edge_cnt > 0U) {
            const size_t start  = static_cast<size_t>(fleck_seed) % edge_cnt;
            const size_t stride = std::max<size_t>(1U, edge_cnt / static_cast<size_t>(fleck_n));
            for (i32 i = 0; i < fleck_n; i++) {
                const u32 h           = fx_hash(fleck_seed ^ static_cast<u32>(i * 137 + 19));
                const OuterFlecks &ef = edge_pts[(start + static_cast<size_t>(i) * stride) % edge_cnt];
                const i32 w1          = std::max<i32>(64, (inten * (190 + static_cast<i32>((h >> 6) & 63U))) >> 8);
                add_rgb_clipped(rgb_fb, cvp, ef.x, ef.y, scale_rgb(col, w1));
                if ((h & 1U) == 0U || glow_rad >= 9U) {
                    const i32 x2  = ef.x + ef.dx;
                    const i32 y2  = ef.y + ef.dy;
                    const i32 sx2 = x2 - win.base_x;
                    const i32 sy2 = y2 - win.base_y;
                    const bool ext_clear = (sx2 < 0 || sx2 >= kScratchW || sy2 < 0 || sy2 >= kScratchH) ||
                                           (scratch[static_cast<size_t>(sy2) * static_cast<size_t>(kScratchStride) +
                                                    static_cast<size_t>(sx2)] == 0U);
                    if (ext_clear) {
                        add_rgb_clipped(rgb_fb, cvp, x2, y2, scale_rgb(col, w1 >> 1));
                    }
                }
            }
        } else {
            const i32 gcx = (min_x + max_x) >> 1;
            const i32 gcy = (min_y + max_y) >> 1;
            draw_shard_burst(rgb_fb, cvp, gcx, gcy, fleck_seed, 0, 0, -128,
                             col, scale_rgb(col, 160), fleck_n);
        }
    }
}

void UnitFxCompositor::draw_ambient_particles(
    u32 *rgb_fb, const RectBuf &vp,
    const BattleEntityDrawCmd &cmd, u32 anim_tick) const noexcept
{
    if (rgb_fb == nullptr || cmd.state == 2U || cmd.flee_state == 2U) {
        return;
    }
    const UnitFxProfile &prof = unit_fx_profile(cmd.unit_type);
    if (prof.ambient == AmbientParticle::None) {
        return;
    }
    if (cmd.unit_type == 4U &&
        static_cast<i8>(cmd.proj_frame) == -1 &&
        cmd.frame_idx != 3U && cmd.frame_idx != 5U && cmd.frame_idx != 6U) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    static constexpr i8 kOrbitX[16] = {  7,  6,  5,  3,  0, -3, -5, -6, -7, -6, -5, -3,  0,  3,  5,  6 };
    static constexpr i8 kOrbitY[16] = {  0,  2,  3,  4,  4,  4,  3,  2,  0, -2, -3, -4, -4, -4, -3, -2 };

    const u32 base_seed = fx_hash(static_cast<u32>(cmd.unit_type) * 131U ^
                                  static_cast<u32>(static_cast<u16>(cmd.screen_x)) * 37U ^
                                  static_cast<u32>(static_cast<u16>(cmd.screen_y)));

    for (u32 p = 0U; p < 4U; p++) {
        const u32 h     = fx_hash(base_seed + p * 79U);
        const u32 cycle = (anim_tick + (h & 15U) + p * 4U) & 15U;
        i32 px          = cmd.screen_x;
        i32 py          = cmd.screen_y;
        u8 pr = 0U, pg = 0U, pb = 0U, inten = 0U;

        switch (prof.ambient) {
        case AmbientParticle::Embers: {
            const i32 sway = static_cast<i32>(((cycle + p) & 3U)) - 1;
            px = static_cast<i32>(cmd.screen_x) + static_cast<i32>((h >> 4) % 13U) - 6 + sway;
            py = static_cast<i32>(cmd.screen_y) - 4 - static_cast<i32>(cycle);
            pr = 255U; pg = static_cast<u8>(185U - cycle * 5U); pb = 55U;
            inten = static_cast<u8>(155U - cycle * 7U);
            break;
        }
        case AmbientParticle::ArcaneMotes: {
            const u32 idx = (anim_tick + p * 4U + (h & 3U)) & 15U;
            px = static_cast<i32>(cmd.screen_x) + static_cast<i32>(kOrbitX[idx]);
            py = static_cast<i32>(cmd.screen_y) - 11 + static_cast<i32>(kOrbitY[idx]);
            pr = ((p & 1U) == 0U) ? 145U : 95U;
            pg = ((p & 1U) == 0U) ? 145U : 210U;
            pb = 255U;
            inten = 130U;
            break;
        }
        case AmbientParticle::ColdMist: {
            const i32 drift = static_cast<i32>(cycle) - 8;
            px = static_cast<i32>(cmd.screen_x) + drift + static_cast<i32>((h >> 4) % 7U) - 3;
            py = static_cast<i32>(cmd.screen_y) - 3 - static_cast<i32>((cycle >> 2) & 3U);
            pr = 120U; pg = 210U; pb = 225U;
            inten = static_cast<u8>(100U - std::abs(drift) * 6);
            break;
        }
        case AmbientParticle::SporeDust: {
            const i32 sway = static_cast<i32>(kOrbitX[(anim_tick + p * 4U) & 15U]) >> 1;
            px = static_cast<i32>(cmd.screen_x) + static_cast<i32>((h >> 4) % 11U) - 5 + sway;
            py = static_cast<i32>(cmd.screen_y) - 5 - static_cast<i32>(cycle >> 1);
            pr = 185U; pg = 235U; pb = 65U;
            inten = static_cast<u8>(135U - cycle * 5U);
            break;
        }
        case AmbientParticle::None:
            continue;
        }

        draw_radial_glow(rgb_fb, vp, static_cast<i16>(px), static_cast<i16>(py),
                         2, pr, pg, pb, inten);
        add_clipped_pixel(rgb_fb, cvp, px, py,
                          (static_cast<i32>(pr) * static_cast<i32>(inten)) >> 9,
                          (static_cast<i32>(pg) * static_cast<i32>(inten)) >> 9,
                          (static_cast<i32>(pb) * static_cast<i32>(inten)) >> 9);
    }
}

void UnitFxCompositor::draw_death_embers(
    u32 *rgb_fb, const RectBuf &vp,
    i16 ax, i16 ay, u8 entity_idx,
    u8 action_timer, u32 anim_tick) const noexcept
{
    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 t_clamped = std::clamp<i32>(static_cast<i32>(action_timer), 0, 10);
    const i32 elapsed   = 10 - t_clamped;
    const i32 fade_int  = 70 + t_clamped * 14;

    for (u32 p = 0U; p < 6U; p++) {
        const u32 h    = fx_hash(static_cast<u32>(entity_idx) * 97U +
                                 static_cast<u32>(action_timer) * 13U +
                                 p * 31U);
        const i32 sway = static_cast<i32>((anim_tick + p * 3U) & 3U) - 1;
        const i32 px   = static_cast<i32>(ax) + static_cast<i32>(h & 15U) - 8 + sway;
        const i32 py   = static_cast<i32>(ay) - 2 - (elapsed * 2 + static_cast<i32>((h >> 4) % 10U));

        draw_radial_glow(rgb_fb, vp, static_cast<i16>(px), static_cast<i16>(py),
                         2, 255U, 130U, 35U, clamp_u8(fade_int));
        add_clipped_pixel(rgb_fb, cvp, px, py,
                          (255 * fade_int) >> 9, (205 * fade_int) >> 9, (80 * fade_int) >> 9);
    }
}

void UnitFxCompositor::draw_lightning_tc(
    u32 *rgb_fb, const RectBuf &vp,
    i16 x1, i16 y1, i16 x2, i16 y2,
    u8 phase, bool draw_impact_burst) const noexcept
{
    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }
    const u32 seed = fx_hash((static_cast<u32>(static_cast<u16>(x1)) * 37U) ^
                             (static_cast<u32>(static_cast<u16>(y1)) * 73U) ^
                             (static_cast<u32>(static_cast<u16>(x2)) * 131U) ^
                             (static_cast<u32>(static_cast<u16>(y2)) * 193U));
    draw_forked_bolt(rgb_fb, cvp, x1, y1, x2, y2, seed, phase, draw_impact_burst);
}

void UnitFxCompositor::draw_web_beam_tc(
    u32 *rgb_fb, const RectBuf &vp,
    i16 x1, i16 y1, i16 x2, i16 y2, u8 phase) const noexcept
{
    static constexpr u8 kBeamTop[16] = {  0,  0,  4, 12, 13, 13, 13, 13, 12,  4,  0,  0,  0,  0,  0,  0 };
    static constexpr u8 kBeamMid[16] = { 13, 13, 13, 13, 12,  4,  4, 12, 13, 13, 13, 13, 12,  4,  4, 12 };
    static constexpr u8 kBeamBot[16] = { 12,  4,  0,  0,  0,  0,  0,  0,  0,  0,  4, 12, 13, 13, 13, 13 };

    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    auto strand_alpha = [](u8 code, u32 shimmer) -> u32 {
        switch (code) {
        case 13U: return 176U + shimmer * 16U;
        case 12U: return 128U + shimmer * 16U;
        case 4U:  return 64U + shimmer * 12U;
        default:  return 0U;
        }
    };

    step_beam_line(x1, y1, x2, y2, [&](i16 x, i16 y, u16 step) {
        const u8  k       = static_cast<u8>((phase + step + 1U) & 0x0FU);
        const u32 shimmer = (static_cast<u32>(static_cast<u16>(x)) * 37U +
                             static_cast<u32>(k) * 13U +
                             static_cast<u32>(phase) * 7U) & 3U;

        if ((step & 3U) == 0U) {
            draw_radial_glow(rgb_fb, vp, x, y, 4, 210U, 225U, 240U, 28U);
        }
        alpha_blend_clipped(rgb_fb, cvp, x, y - 1, 215, 228, 242, strand_alpha(kBeamTop[k], shimmer));
        alpha_blend_clipped(rgb_fb, cvp, x, y,     215, 228, 242, strand_alpha(kBeamMid[k], shimmer));
        alpha_blend_clipped(rgb_fb, cvp, x, y + 1, 215, 228, 242, strand_alpha(kBeamBot[k], shimmer));
    });
}

void UnitFxCompositor::draw_clash_spark(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, u8 clash_timer) const noexcept
{
    if (rgb_fb == nullptr || clash_timer == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const u32 seed  = fx_hash((static_cast<u32>(static_cast<u16>(cx)) * 53U) ^
                              (static_cast<u32>(static_cast<u16>(cy)) * 109U) ^
                              static_cast<u32>(clash_timer * 29U));
    const i32 inten = (clash_timer >= 2U) ? 235 : 155;
    const i32 t_off = (clash_timer >= 2U) ? 0 : 1;

    add_rgb_clipped(rgb_fb, cvp, cx, cy, scale_rgb(Rgb{ 255, 248, 205 }, inten));

    /* Directional asymmetric steel X-sparks */
    for (i32 leg = 0; leg < 4; leg++) {
        const u32 lh      = fx_hash(seed ^ static_cast<u32>(leg * 71 + 17));
        const i32 ang_idx = static_cast<i32>((leg * 4 + 1 + static_cast<i32>(lh & 1U) * 2) & 15);
        const i32 ux      = static_cast<i32>(kCos256[static_cast<size_t>(ang_idx)]);
        const i32 uy      = static_cast<i32>(kSin256[static_cast<size_t>(ang_idx)]);
        const i32 len     = 2 + static_cast<i32>((lh >> 3) % 4U) - (t_off & ((leg & 1) != 0 ? 1 : 0));
        for (i32 d = 1; d <= len; d++) {
            const i32 dist = d + t_off;
            const i32 fade = std::max<i32>(70, inten - d * 36);
            add_rgb_clipped(rgb_fb, cvp,
                            static_cast<i32>(cx) + ((ux * dist) >> 8),
                            static_cast<i32>(cy) + ((uy * dist) >> 8),
                            scale_rgb(Rgb{ 255, 215, 118 }, fade));
        }
    }

    /* 2 detached flying metal chips */
    for (i32 c = 0; c < 2; c++) {
        const u32 ch = fx_hash(seed ^ static_cast<u32>(c * 191 + 7));
        const i32 dx = static_cast<i32>(ch % 11U) - 5;
        const i32 dy = static_cast<i32>((ch >> 4) % 9U) - 4 + t_off;
        add_rgb_clipped(rgb_fb, cvp, static_cast<i32>(cx) + dx, static_cast<i32>(cy) + dy,
                        scale_rgb(Rgb{ 255, 232, 165 }, inten));
    }
}

void UnitFxCompositor::draw_heal_glow(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, u8 heal_timer) const noexcept
{
    if (rgb_fb == nullptr || heal_timer == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 t       = std::clamp<i32>(static_cast<i32>(heal_timer), 1, 4);
    const i32 elapsed = 4 - t;
    const i32 inten   = 110 + t * 34;
    const u32 seed    = fx_hash((static_cast<u32>(static_cast<u16>(cx)) * 41U) ^
                                (static_cast<u32>(static_cast<u16>(cy)) * 89U));

    /* Rising staggered emerald-gold pixel crosses & shimmering motes (zero radial orb) */
    for (i32 p = 0; p < 3; p++) {
        const u32 h  = fx_hash(seed ^ static_cast<u32>(p * 113 + 3));
        const i32 mx = static_cast<i32>(cx) + ((p == 0) ? -5 : ((p == 1) ? 5 : 0)) + static_cast<i32>((h & 3U)) - 1;
        const i32 my = static_cast<i32>(cy) - elapsed * 2 - p * 3 - static_cast<i32>((h >> 3) & 1U);
        const Rgb core = (p == 2) ? Rgb{ 255, 245, 165 } : Rgb{ 140, 255, 155 };
        const Rgb arm  = (p == 2) ? Rgb{ 245, 208, 92 }  : Rgb{ 82, 220, 118 };
        draw_cross_glint(rgb_fb, cvp, mx, my, scale_rgb(core, inten), scale_rgb(arm, inten), 1);
    }
    for (i32 m = 0; m < 3; m++) {
        const u32 h  = fx_hash(seed ^ static_cast<u32>(m * 167 + 29));
        const i32 mx = static_cast<i32>(cx) + static_cast<i32>(h % 13U) - 6;
        const i32 my = static_cast<i32>(cy) + 2 - elapsed * 2 - static_cast<i32>((h >> 4) % 9U);
        add_rgb_clipped(rgb_fb, cvp, mx, my, scale_rgb(Rgb{ 255, 228, 125 }, inten));
    }
}

void UnitFxCompositor::draw_sparkle_tc(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, u8 frame_1_to_4) const noexcept
{
    if (rgb_fb == nullptr || frame_1_to_4 < 1U || frame_1_to_4 > 4U) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 fi    = static_cast<i32>(frame_1_to_4 - 1U);
    const i32 arm_h = (fi == 1 || fi == 2) ? 5 : 3;
    const i32 arm_v = (fi == 1 || fi == 2) ? 4 : 2;
    const i32 inten = (fi == 2) ? 248 : ((fi == 1) ? 225 : 175);

    /* Crisp asymmetric diamond starburst (zero radial halo) */
    add_rgb_clipped(rgb_fb, cvp, cx, cy, scale_rgb(Rgb{ 255, 250, 212 }, inten));
    for (i32 d = 1; d <= arm_h; d++) {
        const i32 w = std::max<i32>(64, inten - d * 36);
        add_rgb_clipped(rgb_fb, cvp, cx - d, cy, scale_rgb(Rgb{ 255, 232, 138 }, w));
        add_rgb_clipped(rgb_fb, cvp, cx + d, cy, scale_rgb(Rgb{ 255, 232, 138 }, w));
    }
    for (i32 d = 1; d <= arm_v; d++) {
        const i32 w = std::max<i32>(64, inten - d * 42);
        add_rgb_clipped(rgb_fb, cvp, cx, cy - d, scale_rgb(Rgb{ 255, 238, 155 }, w));
        add_rgb_clipped(rgb_fb, cvp, cx, cy + d, scale_rgb(Rgb{ 255, 238, 155 }, w));
    }
    if (fi >= 1 && fi <= 2) {
        const i32 diag = (fi == 2) ? 2 : 1;
        const i32 sx   = ((fi & 1) != 0) ? 1 : -1;
        add_rgb_clipped(rgb_fb, cvp, cx + sx * diag, cy - diag, scale_rgb(Rgb{ 255, 240, 165 }, 165));
        add_rgb_clipped(rgb_fb, cvp, cx - sx * diag, cy + diag, scale_rgb(Rgb{ 255, 240, 165 }, 140));
    }
}

void UnitFxCompositor::draw_combat_cue(
    u32 *rgb_fb, const RectBuf &vp,
    const BattleEntityDrawCmd &cmd, u32 anim_tick) const noexcept
{
    if (rgb_fb == nullptr || cmd.combat_cue == 0U || cmd.combat_cue_timer == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 cx   = static_cast<i32>(cmd.screen_x);
    const i32 cy   = static_cast<i32>(cmd.screen_y);
    const i32 dir  = (cmd.facing == 0U) ? 1 : -1;
    const u32 uid  = (cmd.vfx_uid != 0U)
        ? static_cast<u32>(cmd.vfx_uid)
        : static_cast<u32>(cmd.unit_type);
    const u32 seed = fx_hash((uid * 151U) ^
                             (static_cast<u32>(cmd.combat_cue) * 211U) ^
                             (static_cast<u32>(static_cast<u16>(cmd.screen_x)) * 37U) ^
                             (static_cast<u32>(static_cast<u16>(cmd.screen_y)) * 73U));

    switch (static_cast<adnd::CombatCue>(cmd.combat_cue)) {
    case adnd::CombatCue::Miss: {
        /* Crisp 7-px pale-silver curved whiff arc sweeping past defender's upper flank. */
        const i32 t        = std::clamp<i32>(static_cast<i32>(cmd.combat_cue_timer), 1, 3);
        const i32 elapsed  = 3 - t;
        const i32 fade_256 = std::clamp<i32>(110 + t * 48, 110, 254);
        const i32 ax       = cx - dir * (6 + elapsed);
        const i32 ay       = cy - 13 - elapsed;
        for (i32 s = -3; s <= 3; s++) {
            const i32 curve = (9 - s * s) / 4;
            const i32 px    = ax - dir * curve;
            const i32 py    = ay + s;
            const bool mid  = (std::abs(s) <= 1);
            const i32 alpha = mid ? fade_256 : ((fade_256 * 185) >> 8);
            const Rgb col   = mid ? Rgb{ 212, 220, 232 } : Rgb{ 158, 168, 184 };
            alpha_blend_clipped(rgb_fb, cvp, px, py, col.r, col.g, col.b, static_cast<u32>(alpha));
            if (mid) {
                alpha_blend_clipped(rgb_fb, cvp, px + dir, py, 172, 182, 198,
                                    static_cast<u32>((fade_256 * 150) >> 8));
            }
        }
        break;
    }
    case adnd::CombatCue::Block: {
        /* Sharp 7-px steel-cyan angled shield-chevron flash on facing side + 4 ricochet sparks. */
        const i32 t        = std::clamp<i32>(static_cast<i32>(cmd.combat_cue_timer), 1, 3);
        const i32 elapsed  = 3 - t;
        const i32 fade_256 = std::clamp<i32>(120 + t * 44, 120, 252);
        const i32 bx       = cx + dir * 7;
        const i32 by       = cy - 9;

        for (i32 dy = -3; dy <= 3; dy++) {
            const i32 ox = -dir * ((std::abs(dy) * 2) / 3);
            alpha_blend_clipped(rgb_fb, cvp, bx + ox, by + dy, 72, 168, 224, static_cast<u32>(fade_256));
            if (std::abs(dy) <= 1) {
                add_clipped_pixel(rgb_fb, cvp, bx + ox, by + dy,
                                  (12 * fade_256) >> 8, (24 * fade_256) >> 8, (31 * fade_256) >> 8);
                alpha_blend_clipped(rgb_fb, cvp, bx - dir, by + dy, 44, 122, 178,
                                    static_cast<u32>((fade_256 * 210) >> 8));
            }
        }

        static constexpr std::array<i8, 4> kRicochetDy = { -3, -1, 1, 3 };
        for (size_t i = 0U; i < kRicochetDy.size(); i++) {
            const u32 h  = fx_hash(seed ^ (static_cast<u32>(i) * 89U + 13U));
            const i32 rx = bx + dir * (2 + elapsed + static_cast<i32>(h & 1U));
            const i32 ry = by + static_cast<i32>(kRicochetDy[i]) + ((i < 2U) ? -elapsed : elapsed);
            alpha_blend_clipped(rgb_fb, cvp, rx, ry, 102, 206, 252, static_cast<u32>(fade_256));
        }
        break;
    }
    case adnd::CombatCue::Crit: {
        /* Asymmetric bright gold-white starburst slash + cross-glint (zero circles/radial glow). */
        const i32 t        = std::clamp<i32>(static_cast<i32>(cmd.combat_cue_timer), 1, 4);
        const i32 elapsed  = 4 - t;
        const i32 fade_256 = std::clamp<i32>(128 + t * 32, 128, 256);
        const i32 kx       = cx;
        const i32 ky       = cy - 10;

        draw_tapered_slash_ribbon(rgb_fb, cvp, kx, ky, seed, elapsed, dir,
                                  Rgb{ 255, 252, 212 }, Rgb{ 255, 210, 68 }, Rgb{ 238, 134, 24 },
                                  10, dir);
        draw_cross_glint(rgb_fb, cvp, kx + dir, ky - 1,
                         scale_rgb(Rgb{ 255, 255, 232 }, fade_256),
                         scale_rgb(Rgb{ 255, 216, 84 }, fade_256),
                         (t >= 3) ? 4 : 3);
        for (i32 d = 1; d <= 3; d++) {
            const Rgb ray = scale_rgb(Rgb{ 255, 224, 96 }, std::max<i32>(72, fade_256 - d * 48));
            add_rgb_clipped(rgb_fb, cvp, kx + dir * d, ky - d, ray);
            add_rgb_clipped(rgb_fb, cvp, kx - dir * d, ky + d, ray);
        }
        break;
    }
    case adnd::CombatCue::MoraleBreak: {
        /* Flickering crimson-amber cracked chevron / exclamation shard 18..22 px above anchor. */
        const i32 t        = std::clamp<i32>(static_cast<i32>(cmd.combat_cue_timer), 1, 4);
        const i32 elapsed  = 4 - t;
        const i32 fade_256 = std::clamp<i32>(120 + t * 34, 120, 256);
        const u32 flick_u  = (anim_tick + static_cast<u32>(elapsed)) & 1U;
        const i32 mx       = cx + static_cast<i32>((anim_tick >> 1) & 1U);
        const i32 my       = cy - 20 - static_cast<i32>(flick_u);
        const Rgb c_hi     = (flick_u == 0U) ? Rgb{ 255, 168, 44 } : Rgb{ 252, 124, 34 };
        const Rgb c_cr     = (flick_u == 0U) ? Rgb{ 238, 52, 34 } : Rgb{ 255, 86, 32 };
        const u32 al       = static_cast<u32>(fade_256);
        const u32 sh_al    = static_cast<u32>((fade_256 * 185) >> 8);

        /* Subtle dark-crimson backing for sky/grass readability */
        alpha_blend_clipped(rgb_fb, cvp, mx - 1, my - 1, 120, 20, 16, sh_al);
        alpha_blend_clipped(rgb_fb, cvp, mx + 1, my,     120, 20, 16, sh_al);
        alpha_blend_clipped(rgb_fb, cvp, mx,     my + 2, 120, 20, 16, sh_al);

        /* Cracked crimson-amber chevron + exclamation shaft */
        alpha_blend_clipped(rgb_fb, cvp, mx - 2, my - 3, c_cr.r, c_cr.g, c_cr.b, al);
        alpha_blend_clipped(rgb_fb, cvp, mx - 1, my - 2, c_cr.r, c_cr.g, c_cr.b, al);
        alpha_blend_clipped(rgb_fb, cvp, mx,     my - 3, c_hi.r, c_hi.g, c_hi.b, al);
        alpha_blend_clipped(rgb_fb, cvp, mx,     my - 2, c_hi.r, c_hi.g, c_hi.b, al);
        alpha_blend_clipped(rgb_fb, cvp, mx,     my - 1, c_cr.r, c_cr.g, c_cr.b, al);
        alpha_blend_clipped(rgb_fb, cvp, mx + 2, my - 2, c_cr.r, c_cr.g, c_cr.b, al);
        alpha_blend_clipped(rgb_fb, cvp, mx + 1, my - 1, c_hi.r, c_hi.g, c_hi.b, al);

        /* Detached lower shard dot */
        alpha_blend_clipped(rgb_fb, cvp, mx,     my + 1, c_hi.r, c_hi.g, c_hi.b, al);
        break;
    }
    case adnd::CombatCue::None:
    default:
        break;
    }
}

void UnitFxCompositor::draw_flame_wisps(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, u32 seed, u32 anim_tick) const noexcept
{
    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    draw_flame_plumes(rgb_fb, cvp, static_cast<i32>(cx), static_cast<i32>(cy),
                      seed, anim_tick, 0,
                      Rgb{ 255, 240, 145 }, Rgb{ 255, 138, 28 }, Rgb{ 118, 40, 18 }, 4);
    for (i32 e = 0; e < 3; e++) {
        const u32 eh = fx_hash(seed ^ static_cast<u32>(e * 97 + anim_tick * 19));
        const i32 ex = static_cast<i32>(cx) + static_cast<i32>(eh % 13U) - 6;
        const i32 ey = static_cast<i32>(cy) - 5 - static_cast<i32>((eh >> 4) % 10U);
        add_clipped_pixel(rgb_fb, cvp, ex, ey, 255, 185, 65);
    }
}

void UnitFxCompositor::draw_ability_vfx(
    u32 *rgb_fb, const RectBuf &vp,
    const BattleEntityDrawCmd &cmd, u32 anim_tick,
    const u16 *terrain_y_lut) const noexcept
{
    if (rgb_fb == nullptr || cmd.ability_vfx == 0U ||
        cmd.ability_vfx >= static_cast<u8>(AbilityVfxKind::Count) ||
        cmd.ability_vfx_timer == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const AbilityVfxKind kind = static_cast<AbilityVfxKind>(cmd.ability_vfx);
    const i32 t       = std::clamp<i32>(static_cast<i32>(cmd.ability_vfx_timer), 1, 6);
    const i32 elapsed = 6 - t;
    const i32 fade_i  = std::clamp<i32>(90 + t * 28, 90, 255);

    /* Hit-only guard: never stamp a caster-centered fallback for offensive/targeted VFX */
    u8 pt_cnt = std::min<u8>(cmd.ability_vfx_count, 3U);
    std::array<i16, 3> px = { cmd.ability_vfx_x[0], cmd.ability_vfx_x[1], cmd.ability_vfx_x[2] };
    std::array<i16, 3> py = { cmd.ability_vfx_y[0], cmd.ability_vfx_y[1], cmd.ability_vfx_y[2] };
    if (pt_cnt == 0U) {
        if (kind == AbilityVfxKind::RegenPulse) {
            pt_cnt = 1U;
            px[0]  = cmd.screen_x;
            py[0]  = cmd.screen_y;
        } else {
            return;
        }
    }

    const i32 caster_x  = static_cast<i32>(cmd.screen_x);
    const i32 caster_y  = static_cast<i32>(cmd.screen_y);
    const i32 caster_gy = resolve_ground_y(terrain_y_lut, caster_x, caster_y);
    const i32 dir       = (cmd.facing == 0U) ? 1 : -1;

    switch (kind) {
    case AbilityVfxKind::FrostNova: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]);
            const i32 gy   = resolve_ground_y(terrain_y_lut, tx, ty);
            i32 ux = 0, uy = -256;
            approx_dir_256(tx - caster_x, ty - caster_y, ux, uy);
            draw_jagged_fissure(rgb_fb, cvp, tx, gy, seed, elapsed,
                                Rgb{ 58, 125, 185 }, Rgb{ 185, 240, 255 }, true);
            draw_shard_burst(rgb_fb, cvp, tx, ty - 7, seed ^ 0xF057U, elapsed,
                             ux, uy - 96, Rgb{ 225, 250, 255 }, Rgb{ 95, 210, 255 }, 6);
        }
        break;
    }
    case AbilityVfxKind::RadiantSmite: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]);
            const i32 gy   = resolve_ground_y(terrain_y_lut, tx, ty);
            i32 sx = tx;
            for (i32 y = ty - 38; y <= gy; y++) {
                const u32 sh = fx_hash(seed ^ static_cast<u32>(y * 19 + elapsed * 31));
                if ((sh & 7U) == 0U) {
                    sx += ((sh & 8U) != 0U) ? 1 : -1;
                    sx  = std::clamp<i32>(sx, tx - 2, tx + 2);
                }
                const i32 yf = std::max<i32>(90, fade_i - std::max<i32>(0, ty - y) * 2);
                add_rgb_clipped(rgb_fb, cvp, sx, y, scale_rgb(Rgb{ 255, 246, 195 }, yf));
                if ((sh & 3U) != 0U) {
                    add_rgb_clipped(rgb_fb, cvp, sx - 1, y, scale_rgb(Rgb{ 245, 200, 82 }, yf >> 1));
                }
                if ((sh & 5U) == 0U) {
                    add_rgb_clipped(rgb_fb, cvp, sx + 1, y, scale_rgb(Rgb{ 245, 200, 82 }, yf >> 1));
                }
            }
            draw_shard_burst(rgb_fb, cvp, tx, ty - 7, seed ^ 0x5A17U, elapsed,
                             0, -190, Rgb{ 255, 250, 210 }, Rgb{ 255, 210, 85 }, 6);
        }
        break;
    }
    case AbilityVfxKind::SanctuaryDome: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed    = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx      = static_cast<i32>(px[k]);
            const i32 ty      = static_cast<i32>(py[k]);
            const i32 gy      = resolve_ground_y(terrain_y_lut, tx, ty);
            const i32 pillars = 3 + static_cast<i32>(seed & 1U);
            for (i32 p = 0; p < pillars; p++) {
                const u32 ph = fx_hash(seed ^ static_cast<u32>(p * 113 + 7));
                const i32 ox = (p == 0) ? -7 : ((p == 1) ? 7 : ((p == 2) ? -2 : 3));
                const i32 h  = 11 + static_cast<i32>((ph >> 2) % 6U) + (elapsed >> 1);
                const i32 y0 = gy - 1 - elapsed;
                for (i32 s = 0; s < h; s++) {
                    if (s == (h >> 1) && ((elapsed + p) & 1) == 0) {
                        continue; /* ascending break */
                    }
                    const i32 w = (fade_i * (256 - (s * 140) / h)) >> 8;
                    const Rgb c = (s <= 2) ? Rgb{ 255, 248, 198 } : Rgb{ 245, 208, 92 };
                    add_rgb_clipped(rgb_fb, cvp, tx + ox, y0 - s, scale_rgb(c, w));
                }
                add_rgb_clipped(rgb_fb, cvp, tx + ox - 1, y0 - (h >> 1), scale_rgb(Rgb{ 255, 236, 150 }, fade_i >> 1));
                add_rgb_clipped(rgb_fb, cvp, tx + ox + 1, y0 - (h >> 1), scale_rgb(Rgb{ 255, 236, 150 }, fade_i >> 1));
            }
        }
        break;
    }
    case AbilityVfxKind::ChainFork: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            draw_forked_bolt(rgb_fb, cvp, caster_x, caster_y - 10,
                             static_cast<i32>(px[k]), static_cast<i32>(py[k]) - 8,
                             seed, static_cast<u8>((anim_tick + k) & 0x0FU), true);
        }
        break;
    }
    case AbilityVfxKind::SmokePuff: {
        const bool bat_swarm = (cmd.unit_type == 40U);
        const Rgb main_c = bat_swarm ? Rgb{ 118, 48, 86 } : Rgb{ 158, 165, 178 };
        const Rgb edge_c = bat_swarm ? Rgb{ 62, 24, 48 }  : Rgb{ 92, 98, 112 };
        const u32 alpha  = static_cast<u32>(64 + t * 22);
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            draw_organic_wisps(rgb_fb, cvp, tx, ty, seed, elapsed, main_c, edge_c, 6, alpha);
            if (bat_swarm) {
                for (i32 b = 0; b < 3; b++) {
                    const u32 bh   = fx_hash(seed ^ static_cast<u32>(b * 89 + 5));
                    const i32 bx   = tx + static_cast<i32>(bh % 13U) - 6 + ((b & 1) != 0 ? elapsed : -elapsed);
                    const i32 by   = ty + static_cast<i32>((bh >> 4) % 9U) - 4 - elapsed;
                    const i32 flap = (((anim_tick + static_cast<u32>(b)) & 1U) == 0U) ? -1 : 1;
                    alpha_blend_clipped(rgb_fb, cvp, bx, by, 40, 12, 28, 220U);
                    alpha_blend_clipped(rgb_fb, cvp, bx - 1, by + flap, 165, 36, 62, 200U);
                    alpha_blend_clipped(rgb_fb, cvp, bx + 1, by + flap, 165, 36, 62, 200U);
                }
            }
        }
        break;
    }
    case AbilityVfxKind::MultiArrows: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 9;
            i32 ux = 256, uy = 0;
            approx_dir_256(tx - caster_x, ty - (caster_y - 10), ux, uy);
            const i32 nx = -uy;
            const i32 ny = ux;
            const i32 bend = static_cast<i32>(seed % 5U) - 2;
            step_beam_line(caster_x, caster_y - 10, tx, ty, [&](i32 x, i32 y, u16 step) {
                if ((step & 1U) == 0U || step < 5U) {
                    const i32 bx = x + ((nx * bend) >> 8);
                    const i32 by = y + ((ny * bend) >> 8);
                    add_rgb_clipped(rgb_fb, cvp, bx, by, scale_rgb(Rgb{ 235, 222, 180 }, fade_i));
                }
            });
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0xA440U, elapsed,
                             ux, uy, Rgb{ 255, 232, 165 }, Rgb{ 195, 165, 110 }, 4);
        }
        break;
    }
    case AbilityVfxKind::StarfallArrows: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            const i32 jit  = static_cast<i32>(seed % 9U) - 4;
            const i32 sx0  = tx - dir * (12 + std::abs(jit));
            const i32 sy0  = ty - 24 - (jit & 3);
            i32 ux = 128, uy = 220;
            approx_dir_256(tx - sx0, ty - sy0, ux, uy);
            step_beam_line(sx0, sy0, tx, ty, [&](i32 x, i32 y, u16 step) {
                if (step >= static_cast<u16>(elapsed * 3) || (step & 1U) == 0U) {
                    const i32 w = std::min<i32>(256, 110 + static_cast<i32>(step) * 8);
                    add_rgb_clipped(rgb_fb, cvp, x, y, scale_rgb(Rgb{ 185, 235, 255 }, (w * fade_i) >> 8));
                }
            });
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x57A4U, elapsed,
                             ux, uy, Rgb{ 235, 250, 255 }, Rgb{ 125, 205, 255 }, 5);
        }
        break;
    }
    case AbilityVfxKind::Shockwave: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]);
            const i32 gy   = resolve_ground_y(terrain_y_lut, tx, ty);
            draw_jagged_fissure(rgb_fb, cvp, tx, gy, seed, elapsed,
                                Rgb{ 48, 34, 22 }, Rgb{ 212, 168, 96 }, false);
            draw_shard_burst(rgb_fb, cvp, tx, gy - 2, seed ^ 0xD127U, elapsed,
                             0, -220, Rgb{ 220, 178, 108 }, Rgb{ 138, 98, 56 }, 5);
        }
        break;
    }
    case AbilityVfxKind::RicochetArc: {
        const u32 seed0 = make_strike_seed(cmd, px[0], py[0]);
        draw_parabolic_arc(rgb_fb, cvp, caster_x, caster_y - 9,
                           static_cast<i32>(px[0]), static_cast<i32>(py[0]) - 9,
                           8 + static_cast<i32>(seed0 & 3U), seed0, elapsed,
                           Rgb{ 255, 220, 95 }, fade_i);
        draw_shard_burst(rgb_fb, cvp, static_cast<i32>(px[0]), static_cast<i32>(py[0]) - 9,
                         seed0 ^ 0xB017U, elapsed, 0, -140,
                         Rgb{ 255, 240, 160 }, Rgb{ 220, 175, 78 }, 4);
        for (u8 k = 1U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            draw_parabolic_arc(rgb_fb, cvp,
                               static_cast<i32>(px[k - 1U]), static_cast<i32>(py[k - 1U]) - 9,
                               static_cast<i32>(px[k]), static_cast<i32>(py[k]) - 9,
                               10 + static_cast<i32>(seed & 3U), seed, elapsed,
                               Rgb{ 255, 232, 128 }, fade_i);
            draw_shard_burst(rgb_fb, cvp, static_cast<i32>(px[k]), static_cast<i32>(py[k]) - 9,
                             seed ^ 0xB018U, elapsed, 0, -140,
                             Rgb{ 255, 245, 175 }, Rgb{ 220, 180, 88 }, 4);
        }
        break;
    }
    case AbilityVfxKind::WingGust: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 7;
            for (i32 s = 0; s < 4; s++) {
                const u32 sh  = fx_hash(seed ^ static_cast<u32>(s * 83 + 11));
                const i32 sy  = ty - 6 + s * 4 + static_cast<i32>((sh & 1U)) - 1;
                const i32 len = 9 + static_cast<i32>((sh >> 2) % 6U);
                const i32 ox0 = static_cast<i32>((sh >> 5) % 5U) - 4;
                for (i32 d = 0; d < len; d++) {
                    if (elapsed >= 3 && ((d + s) % 3) == 1) {
                        continue;
                    }
                    const i32 wx = tx + dir * (ox0 + d + elapsed * 2);
                    const i32 wy = sy + static_cast<i32>(kSin256[static_cast<size_t>((d + s * 3 + elapsed) & 15)] >> 7);
                    const u32 al = static_cast<u32>(std::max<i32>(32, 70 + t * 22 - std::abs(d - (len >> 1)) * 12));
                    alpha_blend_clipped(rgb_fb, cvp, wx, wy, 204, 236, 250, al);
                }
            }
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x6057U, elapsed,
                             dir * 256, 0, Rgb{ 220, 245, 255 }, Rgb{ 148, 210, 238 }, 3);
        }
        break;
    }
    case AbilityVfxKind::FireCone: {
        const i32 sx0 = caster_x + dir * 16;
        const i32 sy0 = caster_y - 12;
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 6;
            step_beam_line(sx0, sy0, tx, ty, [&](i32 x, i32 y, u16 step) {
                const u32 wh  = fx_hash(seed ^ static_cast<u32>(step * 23) ^ (anim_tick * 41U));
                const i32 j_y = static_cast<i32>(wh % 3U) - 1;
                const Rgb jc  = ((step & 3U) == 0U) ? Rgb{ 255, 238, 132 } : Rgb{ 255, 138, 30 };
                add_rgb_clipped(rgb_fb, cvp, x, y + j_y, scale_rgb(jc, fade_i));
                if ((wh & 3U) == 0U) {
                    add_rgb_clipped(rgb_fb, cvp, x, y + j_y - 1, scale_rgb(Rgb{ 255, 195, 65 }, fade_i >> 1));
                }
            });
            draw_flame_plumes(rgb_fb, cvp, tx, ty + 2, seed, anim_tick, elapsed,
                              Rgb{ 255, 242, 145 }, Rgb{ 255, 130, 24 }, Rgb{ 92, 34, 22 }, 5);
        }
        break;
    }
    case AbilityVfxKind::DarkRift: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 9;
            const i32 max_w = (elapsed <= 2) ? (2 + (elapsed & 1)) : std::max<i32>(1, 4 - elapsed);
            i32 slit_x = tx;
            for (i32 dy = -10; dy <= 10; dy++) {
                const u32 sh = fx_hash(seed ^ static_cast<u32>((dy + 16) * 29 + elapsed * 17));
                if ((sh & 3U) == 0U) {
                    slit_x += ((sh & 4U) != 0U) ? 1 : -1;
                    slit_x  = std::clamp<i32>(slit_x, tx - 3, tx + 3);
                }
                const i32 half_w = std::max<i32>(0, max_w - (std::abs(dy) / 4));
                for (i32 ox = -half_w; ox <= half_w; ox++) {
                    if (std::abs(ox) == half_w) {
                        add_rgb_clipped(rgb_fb, cvp, slit_x + ox, ty + dy, scale_rgb(Rgb{ 182, 80, 248 }, fade_i));
                    } else {
                        alpha_blend_clipped(rgb_fb, cvp, slit_x + ox, ty + dy, 24, 10, 42, 220U);
                    }
                }
            }
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0xD41FU, elapsed,
                             0, -64, Rgb{ 205, 118, 255 }, Rgb{ 112, 34, 185 }, 4);
        }
        break;
    }
    case AbilityVfxKind::VoidNova: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]);
            const i32 gy   = resolve_ground_y(terrain_y_lut, tx, ty);
            draw_jagged_fissure(rgb_fb, cvp, tx, gy, seed, elapsed,
                                Rgb{ 26, 10, 44 }, Rgb{ 188, 86, 255 }, false);
            draw_shard_burst(rgb_fb, cvp, tx, ty - 8, seed ^ 0xF01DU, elapsed,
                             0, -80, Rgb{ 225, 145, 255 }, Rgb{ 148, 52, 232 }, 7);
        }
        break;
    }
    case AbilityVfxKind::RegenPulse: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]);
            for (i32 p = 0; p < 4; p++) {
                const u32 ph = fx_hash(seed ^ static_cast<u32>(p * 79 + 11));
                const i32 rx = tx + static_cast<i32>(ph % 11U) - 5;
                const i32 ry = ty - 3 - elapsed * 2 - p * 3;
                const Rgb cr = ((p & 1) == 0) ? Rgb{ 130, 255, 148 } : Rgb{ 255, 240, 150 };
                draw_cross_glint(rgb_fb, cvp, rx, ry, scale_rgb(cr, fade_i),
                                 scale_rgb(Rgb{ 80, 225, 115 }, fade_i), 1);
            }
        }
        break;
    }
    case AbilityVfxKind::ShieldBashArc: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            i32 ux = dir * 256, uy = 0;
            approx_dir_256(tx - caster_x, ty - (caster_y - 8), ux, uy);
            draw_tapered_slash_ribbon(rgb_fb, cvp, tx, ty, seed, elapsed, dir,
                                      Rgb{ 255, 248, 205 }, Rgb{ 245, 200, 92 }, Rgb{ 182, 128, 48 }, 13, dir);
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x5B45U, elapsed,
                             ux, uy, Rgb{ 255, 245, 195 }, Rgb{ 230, 178, 72 }, 3);
        }
        break;
    }
    case AbilityVfxKind::WhirlwindArc: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            draw_tapered_slash_ribbon(rgb_fb, cvp, tx, ty, seed, elapsed, dir,
                                      Rgb{ 242, 250, 255 }, Rgb{ 175, 218, 248 }, Rgb{ 112, 162, 212 }, 14, 1);
            draw_tapered_slash_ribbon(rgb_fb, cvp, tx, ty + 1, seed ^ 0x5A5AU, elapsed, -dir,
                                      Rgb{ 235, 246, 255 }, Rgb{ 152, 202, 240 }, Rgb{ 96, 142, 198 }, 12, -1);
        }
        break;
    }
    case AbilityVfxKind::RageTrail: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            i32 ux = dir * 256, uy = 0;
            approx_dir_256(tx - caster_x, ty - (caster_y - 8), ux, uy);
            for (i32 claw = -1; claw <= 1; claw++) {
                const i32 ox = claw * 2;
                const i32 oy = claw * 3;
                draw_tapered_slash_ribbon(rgb_fb, cvp, tx + ox, ty + oy,
                                          seed ^ static_cast<u32>((claw + 2) * 59), elapsed, dir,
                                          Rgb{ 255, 190, 140 }, Rgb{ 245, 58, 42 }, Rgb{ 148, 22, 22 }, 12);
            }
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0xC1A0U, elapsed,
                             ux, uy, Rgb{ 255, 120, 75 }, Rgb{ 195, 32, 28 }, 4);
        }
        break;
    }
    case AbilityVfxKind::AcidSplash: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 7;
            const i32 gy   = resolve_ground_y(terrain_y_lut, tx, static_cast<i32>(py[k]));
            if (std::abs(tx - caster_x) > 12) {
                draw_parabolic_arc(rgb_fb, cvp, caster_x, caster_y - 8, tx, ty, 6,
                                   seed, elapsed, Rgb{ 152, 245, 65 }, fade_i);
            }
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0xAC1DU, elapsed,
                             0, 120, Rgb{ 198, 255, 96 }, Rgb{ 112, 228, 42 }, 6);
            /* Gravity-dripping sizzling droplets */
            for (i32 d = 0; d < 4; d++) {
                const u32 dh = fx_hash(seed ^ static_cast<u32>(d * 101 + 17));
                const i32 dx = static_cast<i32>(dh % 11U) - 5;
                const i32 dy = std::min<i32>(gy - ty, -2 + elapsed * 2 + static_cast<i32>((dh >> 4) % 5U));
                add_rgb_clipped(rgb_fb, cvp, tx + dx, ty + dy, scale_rgb(Rgb{ 170, 252, 74 }, fade_i));
                if (dy + 1 <= gy - ty) {
                    alpha_blend_clipped(rgb_fb, cvp, tx + dx, ty + dy + 1, 72, 165, 24, 150U);
                }
            }
        }
        break;
    }
    case AbilityVfxKind::SonicRing: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            i32 ux = dir * 256, uy = 0;
            approx_dir_256(tx - caster_x, ty - (caster_y - 8), ux, uy);
            const i32 nx = -uy;
            const i32 ny = ux;

            /* Two staggered jagged vibrating chevron wave-fronts (zero concentric circles) */
            for (i32 w = 0; w < 2; w++) {
                const u32 wh   = fx_hash(seed ^ static_cast<u32>(w * 151 + 7));
                const i32 frac = 96 + w * 96 + elapsed * 22 + static_cast<i32>(wh % 40U) - 20;
                const i32 cx_w = caster_x + (((tx - caster_x) * std::min<i32>(256, frac)) >> 8);
                const i32 cy_w = (caster_y - 8) + (((ty - (caster_y - 8)) * std::min<i32>(256, frac)) >> 8);
                const i32 half = 6 + w * 3 + static_cast<i32>((wh >> 4) % 4U);
                const i32 skew = static_cast<i32>((wh >> 7) % 5U) - 2;
                for (i32 s = -half; s <= half; s++) {
                    if (elapsed >= 3 && ((fx_hash(wh ^ static_cast<u32>(s + 32)) & 3U) == 0U)) {
                        continue;
                    }
                    const i32 back = std::abs(s) - half / 3;
                    const i32 vib  = (((static_cast<u32>(s) + anim_tick + wh) & 1U) == 0U) ? 0 : 1;
                    const i32 wx   = cx_w + ((nx * (s + skew) - ux * (back + vib)) >> 8);
                    const i32 wy   = cy_w + ((ny * (s + skew) - uy * (back + vib)) >> 8);
                    const Rgb col  = (w == 0) ? Rgb{ 242, 224, 255 } : Rgb{ 206, 152, 255 };
                    add_rgb_clipped(rgb_fb, cvp, wx, wy, scale_rgb(col, fade_i));
                }
            }
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x501CU, elapsed,
                             ux, uy, Rgb{ 245, 232, 255 }, Rgb{ 195, 138, 255 }, 4);
        }
        break;
    }
    case AbilityVfxKind::TongueWhip: {
        const i32 mx     = caster_x + dir * 7;
        const i32 my     = caster_y - 7;
        const u32 beam_a = static_cast<u32>(165 + t * 14);
        const u32 hi_a   = static_cast<u32>(115 + t * 12);
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 7;
            i32 ux = dir * 256, uy = 0;
            approx_dir_256(tx - mx, ty - my, ux, uy);
            step_beam_line(mx, my, tx, ty, [&](i32 x, i32 y, u16 step) {
                const size_t wi = static_cast<size_t>((step + static_cast<u16>(elapsed * 2) + (seed & 7U)) & 15U);
                const i32 wy    = static_cast<i32>(kSin256[wi]) >> 7;
                alpha_blend_clipped(rgb_fb, cvp, x, y + wy, 235, 62, 122, beam_a);
                alpha_blend_clipped(rgb_fb, cvp, x, y + wy - 1, 255, 132, 178, hi_a);
            });
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x706EU, elapsed,
                             ux, uy, Rgb{ 255, 145, 188 }, Rgb{ 225, 58, 118 }, 5);
        }
        break;
    }
    case AbilityVfxKind::RootTendrils: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]);
            const i32 gy   = resolve_ground_y(terrain_y_lut, tx, ty);
            step_beam_line(caster_x, caster_gy - 1, tx, gy - 1, [&](i32 x, i32 y, u16 step) {
                const u32 sh = fx_hash(seed ^ static_cast<u32>(step * 17));
                const i32 ry = y + static_cast<i32>(sh % 3U) - 1;
                alpha_blend_clipped(rgb_fb, cvp, x, ry, 132, 88, 46, static_cast<u32>(140 + t * 18));
                if ((step & 1U) == 0U) {
                    alpha_blend_clipped(rgb_fb, cvp, x, ry - 1, 82, 178, 62, static_cast<u32>(112 + t * 18));
                }
            });
            draw_jagged_fissure(rgb_fb, cvp, tx, gy, seed, elapsed,
                                Rgb{ 118, 76, 38 }, Rgb{ 88, 186, 68 }, false);
            /* Creeping thorn tendrils wrapping ankles */
            for (i32 v = 0; v < 3; v++) {
                const u32 vh = fx_hash(seed ^ static_cast<u32>(v * 107 + 3));
                const i32 ox = static_cast<i32>(vh % 9U) - 4;
                const i32 h  = 3 + static_cast<i32>((vh >> 4) % 4U);
                for (i32 s = 0; s < h; s++) {
                    const i32 twist = ((s + v) & 1) != 0 ? 1 : 0;
                    alpha_blend_clipped(rgb_fb, cvp, tx + ox + twist, gy - s,
                                        138, 92, 48, 210U);
                    if (s == h - 1) {
                        alpha_blend_clipped(rgb_fb, cvp, tx + ox, gy - s - 1, 95, 198, 72, 190U);
                    }
                }
            }
        }
        break;
    }
    case AbilityVfxKind::SoulChillSlash: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            draw_tapered_slash_ribbon(rgb_fb, cvp, tx, ty, seed, elapsed, dir,
                                      Rgb{ 225, 252, 255 }, Rgb{ 92, 224, 248 }, Rgb{ 52, 152, 210 }, 15, dir);
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x5C11U, elapsed,
                             dir * 160, -140, Rgb{ 225, 252, 255 }, Rgb{ 96, 222, 248 }, 5);
        }
        break;
    }
    case AbilityVfxKind::LightningCone: {
        const i32 sx0 = caster_x + dir * 16;
        const i32 sy0 = caster_y - 12;
        add_clipped_pixel(rgb_fb, cvp, sx0, sy0, 220, 248, 255);
        draw_cross_glint(rgb_fb, cvp, sx0, sy0, Rgb{ 235, 252, 255 }, Rgb{ 95, 210, 255 }, 2);
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            draw_forked_bolt(rgb_fb, cvp, sx0, sy0,
                             static_cast<i32>(px[k]), static_cast<i32>(py[k]) - 6,
                             seed, static_cast<u8>((anim_tick + k * 5U) & 0x0FU), true);
        }
        break;
    }
    case AbilityVfxKind::SolarNova: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 6;
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x501AU, elapsed,
                             0, -120, Rgb{ 255, 248, 185 }, Rgb{ 255, 162, 38 }, 7);
            draw_flame_plumes(rgb_fb, cvp, tx, ty + 3, seed, anim_tick, elapsed,
                              Rgb{ 255, 246, 170 }, Rgb{ 255, 148, 32 }, Rgb{ 118, 42, 20 }, 4);
        }
        break;
    }
    case AbilityVfxKind::ShadowLance: {
        const i32 sy0 = caster_y - 10;
        for (u8 k = 0U; k < pt_cnt; k++) {
            const u32 seed = make_strike_seed(cmd, px[k], py[k]);
            const i32 tx   = static_cast<i32>(px[k]);
            const i32 ty   = static_cast<i32>(py[k]) - 8;
            i32 ux = dir * 256, uy = 0;
            approx_dir_256(tx - caster_x, ty - sy0, ux, uy);
            step_beam_line(caster_x, sy0, tx, ty, [&](i32 x, i32 y, u16 step) {
                const u32 sh = fx_hash(seed ^ static_cast<u32>(step * 31));
                const i32 jy = ((sh & 7U) == 0U) ? (((sh & 8U) != 0U) ? 1 : -1) : 0;
                alpha_blend_clipped(rgb_fb, cvp, x, y + jy - 1, 78, 16, 72, 165U);
                alpha_blend_clipped(rgb_fb, cvp, x, y + jy + 1, 78, 16, 72, 165U);
                add_rgb_clipped(rgb_fb, cvp, x, y + jy, scale_rgb(Rgb{ 228, 56, 158 }, fade_i));
                if ((step & 7U) == 3U) {
                    const i32 barb = ((sh & 16U) != 0U) ? -2 : 2;
                    add_rgb_clipped(rgb_fb, cvp, x - (ux >> 8), y + barb, scale_rgb(Rgb{ 182, 42, 138 }, fade_i >> 1));
                }
            });
            draw_shard_burst(rgb_fb, cvp, tx, ty, seed ^ 0x5AD0U, elapsed,
                             ux, uy, Rgb{ 245, 92, 185 }, Rgb{ 142, 24, 118 }, 6);
        }
        break;
    }
    case AbilityVfxKind::None:
    case AbilityVfxKind::Count:
        break;
    }
}

void UnitFxCompositor::draw_buff_overlay(
    u32 *rgb_fb, const RectBuf &vp,
    const BattleEntityDrawCmd &cmd, u32 anim_tick) const noexcept
{
    if (rgb_fb == nullptr || cmd.buff_flags == 0U ||
        cmd.state == 2U || cmd.flee_state == 2U) {
        return;
    }
    const ClippedVp cvp = clamp_battle_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 cx   = static_cast<i32>(cmd.screen_x);
    const i32 cy   = static_cast<i32>(cmd.screen_y);
    const i32 dir  = (cmd.facing == 0U) ? 1 : -1;
    const u32 seed = fx_hash((static_cast<u32>(cmd.unit_type) * 71U) ^
                             (static_cast<u32>(static_cast<u16>(cmd.screen_x)) * 37U) ^
                             (static_cast<u32>(static_cast<u16>(cmd.screen_y)) * 101U));

    if ((cmd.buff_flags & to_raw(BuffFlag::Braced)) != 0U) {
        /* 2..3 shifting metallic specular shield-edge glints (no ring) */
        const i32 gx0 = cx + dir * 5;
        const i32 gy0 = cy - 9 + static_cast<i32>(anim_tick & 1U);
        draw_cross_glint(rgb_fb, cvp, gx0, gy0, Rgb{ 255, 248, 200 }, Rgb{ 225, 198, 128 }, 1);
        const i32 gx1 = cx + dir * 4;
        const i32 gy1 = cy - 4 - static_cast<i32>((anim_tick >> 1) & 1U);
        add_clipped_pixel(rgb_fb, cvp, gx1, gy1, 245, 230, 175);
        if ((anim_tick & 2U) != 0U) {
            add_clipped_pixel(rgb_fb, cvp, gx0 + dir, gy0 - 3, 225, 210, 152);
        }
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Sanctuary)) != 0U) {
        /* 3 tiny floating golden vertical light-motes rising along unit edges (no dome) */
        for (i32 p = 0; p < 3; p++) {
            const i32 cycle = static_cast<i32>((anim_tick + static_cast<u32>(p * 3)) & 7U);
            const i32 mx    = cx + ((p == 0) ? -6 : ((p == 1) ? 6 : static_cast<i32>(seed % 5U) - 2));
            const i32 my    = cy - 3 - cycle - p * 2;
            add_clipped_pixel(rgb_fb, cvp, mx, my, 255, 236, 148);
            add_clipped_pixel(rgb_fb, cvp, mx, my - 1, 245, 205, 88);
            add_clipped_pixel(rgb_fb, cvp, mx, my - 2, 165, 128, 42);
        }
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Chilled)) != 0U) {
        /* 4 crisp pale-ice pixel shards clinging asymmetrically to shoulders/feet (no blob) */
        static constexpr std::array<i8, 4> kIceX = { -5, 5, -4, 4 };
        static constexpr std::array<i8, 4> kIceY = { -11, -9, -3, -2 };
        for (i32 p = 0; p < 4; p++) {
            const u32 h  = fx_hash(seed ^ static_cast<u32>(p * 59 + 13));
            const i32 fx = cx + static_cast<i32>(kIceX[static_cast<size_t>(p)]) + static_cast<i32>(h % 3U) - 1;
            const i32 fy = cy + static_cast<i32>(kIceY[static_cast<size_t>(p)]) - static_cast<i32>((anim_tick + static_cast<u32>(p)) & 1U);
            const i32 tilt = ((h & 1U) != 0U) ? 1 : -1;
            add_clipped_pixel(rgb_fb, cvp, fx, fy, 195, 244, 255);
            add_clipped_pixel(rgb_fb, cvp, fx + tilt, fy - 1, 118, 208, 250);
        }
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Rooted)) != 0U) {
        /* Jagged dark-bark + moss pixel brambles gripping the unit's feet */
        for (i32 dx = -7; dx <= 7; dx++) {
            const u32 h       = fx_hash(seed ^ static_cast<u32>((dx + 16) * 41));
            const i32 snare_y = cy - 1 - static_cast<i32>(h & 1U);
            alpha_blend_clipped(rgb_fb, cvp, cx + dx, snare_y, 138, 92, 48, 215U);
            if ((h & 3U) == 1U) {
                alpha_blend_clipped(rgb_fb, cvp, cx + dx, snare_y - 1, 86, 168, 62, 195U);
                alpha_blend_clipped(rgb_fb, cvp, cx + dx + (((h & 4U) != 0U) ? 1 : -1), snare_y - 2,
                                    138, 92, 48, 175U);
            }
        }
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Poisoned)) != 0U) {
        /* Erratic rising irregular toxic pixel wisps (no radial blobs) */
        const i32 cycle = static_cast<i32>(anim_tick & 3U);
        draw_organic_wisps(rgb_fb, cvp, cx, cy - 5, seed ^ (anim_tick & 7U), cycle,
                           Rgb{ 122, 245, 76 }, Rgb{ 68, 145, 36 }, 3, 185U);
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Reviving)) != 0U) {
        /* Rising golden/violet reformation sparks spiraling asymmetrically (no round glow) */
        for (i32 p = 0; p < 5; p++) {
            const u32 phase = (anim_tick + static_cast<u32>(p * 3)) & 15U;
            const i32 ox    = (static_cast<i32>(kCos256[static_cast<size_t>(phase)]) * 5) >> 8;
            const i32 oy    = -2 - static_cast<i32>(phase);
            const Rgb col   = ((p & 1) == 0) ? Rgb{ 255, 222, 118 } : Rgb{ 182, 128, 252 };
            add_rgb_clipped(rgb_fb, cvp, cx + ox, cy + oy, col);
            if ((p & 1) == 0) {
                add_rgb_clipped(rgb_fb, cvp, cx + ox, cy + oy + 1, scale_rgb(col, 128));
            }
        }
    }
}

} // namespace stronghold
