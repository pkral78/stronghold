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

namespace stronghold {

namespace {

constexpr i16 kFbWidth  = 320;
constexpr i16 kFbHeight = 200;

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

void draw_ellipse_ring_glow(
    u32 *rgb_fb, const ClippedVp &cvp,
    i16 cx, i16 cy, i16 rx, i16 ry,
    u8 gr, u8 gg, u8 gb, u8 intensity_256) noexcept
{
    if (rx <= 1 || ry <= 1 || intensity_256 == 0U) {
        return;
    }
    const i32 y1 = std::max<i32>(cvp.y1, static_cast<i32>(cy) - static_cast<i32>(ry));
    const i32 y2 = std::min<i32>(cvp.y2, static_cast<i32>(cy) + static_cast<i32>(ry));
    const i32 x1 = std::max<i32>(cvp.x1, static_cast<i32>(cx) - static_cast<i32>(rx));
    const i32 x2 = std::min<i32>(cvp.x2, static_cast<i32>(cx) + static_cast<i32>(rx));
    if (y1 > y2 || x1 > x2) {
        return;
    }

    const i32 rx2   = static_cast<i32>(rx) * static_cast<i32>(rx);
    const i32 ry2   = static_cast<i32>(ry) * static_cast<i32>(ry);
    const i32 inten = static_cast<i32>(intensity_256);

    for (i32 y = y1; y <= y2; y++) {
        const i32 dy      = y - static_cast<i32>(cy);
        const i32 ry_term = (dy * dy * 256) / ry2;
        if (ry_term > 268) {
            continue;
        }
        u32 *row = rgb_fb + static_cast<size_t>(y) * static_cast<size_t>(kFbWidth);
        for (i32 x = x1; x <= x2; x++) {
            const i32 dx = x - static_cast<i32>(cx);
            const i32 d2 = (dx * dx * 256) / rx2 + ry_term;
            if (d2 < 128 || d2 > 268) {
                continue;
            }
            const i32 dist = std::abs(d2 - 200);
            const i32 band = std::max<i32>(0, 72 - dist);
            const i32 w    = (band * inten) / 72;
            if (w <= 0) {
                continue;
            }
            add_rgb_pixel(row[x],
                          (static_cast<i32>(gr) * w) >> 8,
                          (static_cast<i32>(gg) * w) >> 8,
                          (static_cast<i32>(gb) * w) >> 8);
        }
    }
}

void draw_dome_overlay(
    u32 *rgb_fb, const ClippedVp &cvp,
    i16 cx, i16 cy, i16 rx, i16 ry,
    u8 r, u8 g, u8 b, u32 fill_alpha, u32 rim_alpha) noexcept
{
    if (rx <= 1 || ry <= 1) {
        return;
    }
    const i32 y1 = std::max<i32>(cvp.y1, static_cast<i32>(cy) - static_cast<i32>(ry));
    const i32 y2 = std::min<i32>(cvp.y2, static_cast<i32>(cy) + 4);
    const i32 x1 = std::max<i32>(cvp.x1, static_cast<i32>(cx) - static_cast<i32>(rx));
    const i32 x2 = std::min<i32>(cvp.x2, static_cast<i32>(cx) + static_cast<i32>(rx));
    if (y1 > y2 || x1 > x2) {
        return;
    }

    const i32 rx2 = static_cast<i32>(rx) * static_cast<i32>(rx);
    const i32 ry2 = static_cast<i32>(ry) * static_cast<i32>(ry);

    for (i32 y = y1; y <= y2; y++) {
        const i32 dy      = y - static_cast<i32>(cy);
        const i32 ry_term = (dy * dy * 256) / ry2;
        if (ry_term > 256) {
            continue;
        }
        u32 *row = rgb_fb + static_cast<size_t>(y) * static_cast<size_t>(kFbWidth);
        for (i32 x = x1; x <= x2; x++) {
            const i32 dx = x - static_cast<i32>(cx);
            const i32 d2 = (dx * dx * 256) / rx2 + ry_term;
            if (d2 > 256) {
                continue;
            }
            const u32 alpha = (d2 >= 164) ? rim_alpha : fill_alpha;
            if (alpha != 0U) {
                alpha_blend_pixel(row[x], r, g, b, alpha);
            }
        }
    }
}

void draw_parabolic_arc(
    const UnitFxCompositor &comp, u32 *rgb_fb, const RectBuf &vp, const ClippedVp &cvp,
    i16 x1, i16 y1, i16 x2, i16 y2, i16 arc_lift,
    u8 r, u8 g, u8 b, u8 inten) noexcept
{
    constexpr i32 kSteps = 16;
    for (i32 i = 0; i <= kSteps; i++) {
        const i32 px    = static_cast<i32>(x1) + ((static_cast<i32>(x2) - static_cast<i32>(x1)) * i) / kSteps;
        const i32 lin_y = static_cast<i32>(y1) + ((static_cast<i32>(y2) - static_cast<i32>(y1)) * i) / kSteps;
        const i32 lift  = (i * (kSteps - i) * static_cast<i32>(arc_lift)) >> 6;
        const i32 py    = lin_y - lift;
        if ((i & 3) == 0) {
            comp.draw_radial_glow(rgb_fb, vp, static_cast<i16>(px), static_cast<i16>(py),
                                  3, r, g, b, inten);
        }
        add_clipped_pixel(rgb_fb, cvp, px, py,
                          (static_cast<i32>(r) * static_cast<i32>(inten)) >> 8,
                          (static_cast<i32>(g) * static_cast<i32>(inten)) >> 8,
                          (static_cast<i32>(b) * static_cast<i32>(inten)) >> 8);
    }
}

template <typename Fn>
void step_beam_line(i16 x1, i16 y1, i16 x2, i16 y2, Fn &&per_step) noexcept
{
    const i32 dx    = std::abs(static_cast<i32>(x2) - static_cast<i32>(x1));
    const i32 dy    = std::abs(static_cast<i32>(y2) - static_cast<i32>(y1));
    const i16 sx    = (x1 < x2) ? 1 : -1;
    const i16 sy    = (y1 < y2) ? 1 : -1;
    const i32 steps = (dx >= dy) ? dx : dy;
    i32 err         = dx - dy;
    i16 cx          = x1;
    i16 cy          = y1;

    for (i32 i = 0; i <= steps; i++) {
        per_step(cx, cy, static_cast<u16>(i));
        if (cx == x2 && cy == y2) {
            break;
        }
        const i32 e2 = err * 2;
        if (e2 > -dy) {
            err -= dy;
            cx = static_cast<i16>(cx + sx);
        }
        if (e2 < dx) {
            err += dx;
            cy = static_cast<i16>(cy + sy);
        }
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
    const ClippedVp cvp = clamp_vp(vp);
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
        }
    }

    if (glow_rad > 0U && glow_intensity_256 > 0U && (glow_r | glow_g | glow_b) != 0U) {
        const i16 gcx = (min_x <= max_x) ? static_cast<i16>((min_x + max_x) >> 1) : dst_ax;
        const i16 gcy = (min_y <= max_y) ? static_cast<i16>((min_y + max_y) >> 1) : dst_ay;
        draw_radial_glow(rgb_fb, vp, gcx, gcy, static_cast<i16>(glow_rad),
                         glow_r, glow_g, glow_b, glow_intensity_256);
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
    static constexpr i16 kBoltY[16] = { 0, -1, -2, -3, -1, 1, 3, 4, 2, 0, -1, 0, 1, 2, 1, 0 };

    if (rgb_fb == nullptr) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i16 orig_x2 = x2;
    const i16 orig_y2 = y2;

    if (draw_impact_burst) {
        draw_radial_glow(rgb_fb, vp, orig_x2, orig_y2, 16, 75U, 175U, 255U, 165U);
    }

    step_beam_line(x1, y1, x2, y2, [&](i16 x, i16 y, u16 step) {
        if ((step & 1U) == 0U) {
            const i16 yc = static_cast<i16>(y + kBoltY[(step + phase) & 0x0FU]);
            draw_radial_glow(rgb_fb, vp, x, yc, 9, 60U, 145U, 255U, 34U);
        }
    });

    step_beam_line(x1, y1, x2, y2, [&](i16 x, i16 y, u16 step) {
        const i16 yc = static_cast<i16>(y + kBoltY[(step + phase) & 0x0FU]);
        add_clipped_pixel(rgb_fb, cvp, x, yc - 1, 90, 185, 255);
        add_clipped_pixel(rgb_fb, cvp, x, yc + 1, 90, 185, 255);
        max_clipped_pixel(rgb_fb, cvp, x, yc, 0xF4, 0xFB, 0xFF);
    });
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
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i16 rad   = (clash_timer >= 2U) ? 9 : 7;
    const u8 inten  = (clash_timer >= 2U) ? 185U : 115U;
    const i32 arm   = (clash_timer >= 2U) ? 4 : 3;

    draw_radial_glow(rgb_fb, vp, cx, cy, rad, 255U, 210U, 95U, inten);
    add_clipped_pixel(rgb_fb, cvp, cx, cy, 255, 245, 200);
    for (i32 d = 1; d <= arm; d++) {
        const i32 fade = ((255 - d * 45) * static_cast<i32>(inten)) >> 8;
        const i32 ag   = (230 * fade) >> 8;
        const i32 ab   = (140 * fade) >> 8;
        add_clipped_pixel(rgb_fb, cvp, cx - d, cy, fade, ag, ab);
        add_clipped_pixel(rgb_fb, cvp, cx + d, cy, fade, ag, ab);
        add_clipped_pixel(rgb_fb, cvp, cx, cy - d, fade, ag, ab);
        add_clipped_pixel(rgb_fb, cvp, cx, cy + d, fade, ag, ab);
    }
}

void UnitFxCompositor::draw_heal_glow(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, u8 heal_timer) const noexcept
{
    if (rgb_fb == nullptr || heal_timer == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i32 t     = std::clamp<i32>(static_cast<i32>(heal_timer), 1, 4);
    const i16 rad   = static_cast<i16>(10 + t);
    const u8 inten  = static_cast<u8>(t * 38);

    draw_radial_glow(rgb_fb, vp, cx, cy, rad, 255U, 225U, 110U, inten);
    for (i32 p = 0; p < 4; p++) {
        const i32 mx = static_cast<i32>(cx) + ((p & 1) != 0 ? 4 : -4) + ((p >> 1) != 0 ? 1 : -1);
        const i32 my = static_cast<i32>(cy) - (5 - t) * 2 - p * 2;
        add_clipped_pixel(rgb_fb, cvp, mx, my, inten, (inten * 225) >> 8, (inten * 110) >> 8);
    }
}

void UnitFxCompositor::draw_sparkle_tc(
    u32 *rgb_fb, const RectBuf &vp,
    i16 cx, i16 cy, u8 frame_1_to_4) const noexcept
{
    static constexpr std::array<u8, 4> kRad = { 7U, 10U, 11U, 8U };
    static constexpr std::array<u8, 4> kInt = { 105U, 145U, 160U, 115U };

    if (rgb_fb == nullptr || frame_1_to_4 < 1U || frame_1_to_4 > 4U) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const size_t fi = static_cast<size_t>(frame_1_to_4 - 1U);
    draw_radial_glow(rgb_fb, vp, cx, cy, static_cast<i16>(kRad[fi]),
                     255U, 225U, 105U, kInt[fi]);

    const i32 arm = (frame_1_to_4 == 2U || frame_1_to_4 == 3U) ? 5 : 3;
    add_clipped_pixel(rgb_fb, cvp, cx, cy, 255, 248, 210);
    for (i32 d = 1; d <= arm; d++) {
        const i32 w  = 220 - d * 32;
        const i32 ar = w;
        const i32 ag = (w * 240) >> 8;
        const i32 ab = (w * 165) >> 8;
        add_clipped_pixel(rgb_fb, cvp, cx - d, cy, ar, ag, ab);
        add_clipped_pixel(rgb_fb, cvp, cx + d, cy, ar, ag, ab);
        add_clipped_pixel(rgb_fb, cvp, cx, cy - d, ar, ag, ab);
        add_clipped_pixel(rgb_fb, cvp, cx, cy + d, ar, ag, ab);
    }
}

void UnitFxCompositor::draw_ability_vfx(
    u32 *rgb_fb, const RectBuf &vp,
    const BattleEntityDrawCmd &cmd, u32 anim_tick) const noexcept
{
    if (rgb_fb == nullptr || cmd.ability_vfx == 0U ||
        cmd.ability_vfx >= static_cast<u8>(AbilityVfxKind::Count) ||
        cmd.ability_vfx_timer == 0U) {
        return;
    }
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const AbilityVfxKind kind = static_cast<AbilityVfxKind>(cmd.ability_vfx);
    const i32 t       = std::clamp<i32>(static_cast<i32>(cmd.ability_vfx_timer), 1, 6);
    const i32 elapsed = 6 - t;
    const u8 fade_int = clamp_u8(70 + t * 24);

    u8 pt_cnt = std::min<u8>(cmd.ability_vfx_count, 3U);
    std::array<i16, 3> px = { cmd.ability_vfx_x[0], cmd.ability_vfx_x[1], cmd.ability_vfx_x[2] };
    std::array<i16, 3> py = { cmd.ability_vfx_y[0], cmd.ability_vfx_y[1], cmd.ability_vfx_y[2] };
    if (pt_cnt == 0U) {
        pt_cnt = 1U;
        px[0]  = cmd.screen_x;
        py[0]  = cmd.screen_y;
    }

    switch (kind) {
    case AbilityVfxKind::FrostNova: {
        const i16 rx = static_cast<i16>(12 + elapsed * 4);
        const i16 ry = static_cast<i16>(5 + elapsed * 2);
        draw_ellipse_ring_glow(rgb_fb, cvp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 4),
                               rx, ry, 105U, 215U, 255U, fade_int);
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 8),
                             8, 125U, 225U, 255U, fade_int);
            add_clipped_pixel(rgb_fb, cvp, px[k], static_cast<i32>(py[k]) - 9, 210, 245, 255);
        }
        break;
    }
    case AbilityVfxKind::RadiantSmite: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 tx = px[k];
            const i16 ty = py[k];
            draw_radial_glow(rgb_fb, vp, tx, static_cast<i16>(ty - 6),
                             14, 255U, 230U, 110U, fade_int);
            for (i32 y = static_cast<i32>(ty) - 38; y <= static_cast<i32>(ty); y++) {
                add_clipped_pixel(rgb_fb, cvp, tx, y, fade_int, (fade_int * 240) >> 8, (fade_int * 150) >> 8);
                add_clipped_pixel(rgb_fb, cvp, tx - 1, y, fade_int >> 1, (fade_int * 200) >> 9, (fade_int * 80) >> 9);
                add_clipped_pixel(rgb_fb, cvp, tx + 1, y, fade_int >> 1, (fade_int * 200) >> 9, (fade_int * 80) >> 9);
            }
        }
        break;
    }
    case AbilityVfxKind::SanctuaryDome: {
        const u32 fill_a = static_cast<u32>(16 + t * 5);
        const u32 rim_a  = static_cast<u32>(56 + t * 14);
        draw_dome_overlay(rgb_fb, cvp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 8),
                          12, 13, 255U, 220U, 105U, fill_a, rim_a);
        draw_radial_glow(rgb_fb, vp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 9),
                         11, 255U, 215U, 95U, static_cast<u8>(fade_int >> 1));
        for (u8 k = 0U; k < pt_cnt; k++) {
            if (px[k] != cmd.screen_x || py[k] != cmd.screen_y) {
                draw_dome_overlay(rgb_fb, cvp, px[k], static_cast<i16>(py[k] - 8),
                                  11, 12, 255U, 220U, 105U, fill_a, rim_a);
            }
        }
        break;
    }
    case AbilityVfxKind::ChainFork: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_lightning_tc(rgb_fb, vp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 10),
                              px[k], static_cast<i16>(py[k] - 8),
                              static_cast<u8>((anim_tick + k) & 0x0FU), true);
        }
        break;
    }
    case AbilityVfxKind::SmokePuff: {
        const bool bat_swarm = (cmd.unit_type == 40U);
        const i32 sr         = bat_swarm ? 150 : 160;
        const i32 sg         = bat_swarm ? 70 : 165;
        const i32 sb         = bat_swarm ? 115 : 180;
        const u32 alpha      = static_cast<u32>(45 + t * 20);
        for (u8 k = 0U; k < pt_cnt; k++) {
            for (u32 p = 0U; p < 6U; p++) {
                const u32 h  = fx_hash(static_cast<u32>(k) * 53U + p * 37U + static_cast<u32>(elapsed) * 11U);
                const i32 dx = static_cast<i32>((h % 13U)) - 6;
                const i32 dy = static_cast<i32>(((h >> 4) % 9U)) - 4 - elapsed;
                const i32 cx = static_cast<i32>(px[k]) + dx;
                const i32 cy = static_cast<i32>(py[k]) - 8 + dy;
                for (i32 oy = -2; oy <= 2; oy++) {
                    for (i32 ox = -2; ox <= 2; ox++) {
                        if (ox * ox + oy * oy <= 4) {
                            alpha_blend_clipped(rgb_fb, cvp, cx + ox, cy + oy, sr, sg, sb, alpha);
                        }
                    }
                }
            }
            if (bat_swarm) {
                draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 8),
                                 7, 220U, 45U, 80U, static_cast<u8>(fade_int >> 1));
            }
        }
        break;
    }
    case AbilityVfxKind::MultiArrows: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            step_beam_line(cmd.screen_x, static_cast<i16>(cmd.screen_y - 10),
                           px[k], static_cast<i16>(py[k] - 9),
                           [&](i16 x, i16 y, u16 step) {
                               if ((step & 1U) == 0U || step < 6U) {
                                   add_clipped_pixel(rgb_fb, cvp, x, y, 220, 210, 175);
                               }
                           });
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 9),
                             4, 240U, 215U, 145U, static_cast<u8>(fade_int >> 1));
        }
        break;
    }
    case AbilityVfxKind::StarfallArrows: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 sx0 = static_cast<i16>(px[k] + ((cmd.facing == 0U) ? -14 : 14));
            const i16 sy0 = static_cast<i16>(py[k] - 26);
            step_beam_line(sx0, sy0, px[k], static_cast<i16>(py[k] - 8),
                           [&](i16 x, i16 y, u16 step) {
                               add_clipped_pixel(rgb_fb, cvp, x, y, 165, 225, 255);
                               if ((step & 3U) == 0U) {
                                   draw_radial_glow(rgb_fb, vp, x, y, 3, 130U, 200U, 255U, 55U);
                               }
                           });
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 8),
                             7, 155U, 220U, 255U, fade_int);
        }
        break;
    }
    case AbilityVfxKind::Shockwave: {
        const i16 rx = static_cast<i16>(11 + elapsed * 4);
        const i16 ry = static_cast<i16>(4 + elapsed);
        draw_ellipse_ring_glow(rgb_fb, cvp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 1),
                               rx, ry, 215U, 170U, 95U, fade_int);
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 3),
                             8, 225U, 180U, 100U, static_cast<u8>(fade_int >> 1));
            alpha_blend_clipped(rgb_fb, cvp, px[k] - 2, py[k] - 2, 165, 135, 95, 140U);
            alpha_blend_clipped(rgb_fb, cvp, px[k] + 2, py[k] - 3, 175, 145, 105, 140U);
        }
        break;
    }
    case AbilityVfxKind::RicochetArc: {
        draw_parabolic_arc(*this, rgb_fb, vp, cvp,
                           cmd.screen_x, static_cast<i16>(cmd.screen_y - 9),
                           px[0], static_cast<i16>(py[0] - 9),
                           8, 255U, 220U, 95U, fade_int);
        draw_radial_glow(rgb_fb, vp, px[0], static_cast<i16>(py[0] - 9),
                         7, 255U, 230U, 110U, fade_int);
        if (pt_cnt >= 2U) {
            draw_parabolic_arc(*this, rgb_fb, vp, cvp,
                               px[0], static_cast<i16>(py[0] - 9),
                               px[1], static_cast<i16>(py[1] - 9),
                               10, 255U, 235U, 130U, fade_int);
            draw_radial_glow(rgb_fb, vp, px[1], static_cast<i16>(py[1] - 9),
                             7, 255U, 225U, 105U, fade_int);
        }
        break;
    }
    case AbilityVfxKind::WingGust: {
        const i32 dir = (cmd.facing == 0U) ? 1 : -1;
        for (u8 k = 0U; k < pt_cnt; k++) {
            for (i32 s = -1; s <= 1; s++) {
                const i32 sy = static_cast<i32>(py[k]) - 6 + s * 4;
                for (i32 d = 0; d < 12; d++) {
                    const i32 wx = static_cast<i32>(px[k]) + dir * (d - 6 + elapsed * 2);
                    alpha_blend_clipped(rgb_fb, cvp, wx, sy, 200, 232, 248,
                                        static_cast<u32>(65 + t * 18));
                }
            }
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 6),
                             6, 175U, 220U, 245U, static_cast<u8>(fade_int >> 1));
        }
        break;
    }
    case AbilityVfxKind::FireCone: {
        const i16 sx0 = static_cast<i16>(cmd.screen_x + ((cmd.facing == 0U) ? 16 : -16));
        const i16 sy0 = static_cast<i16>(cmd.screen_y - 12);
        for (u8 k = 0U; k < pt_cnt; k++) {
            step_beam_line(sx0, sy0,
                           px[k], static_cast<i16>(py[k] - 6),
                           [&](i16 x, i16 y, u16 step) {
                               add_clipped_pixel(rgb_fb, cvp, x, y, 255, 220, 90);
                               if ((step & 3U) == 0U) {
                                   draw_radial_glow(rgb_fb, vp, x, y, 7, 255U, 130U, 25U, 85U);
                               }
                           });
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 6),
                             11, 255U, 145U, 35U, fade_int);
        }
        break;
    }
    case AbilityVfxKind::DarkRift: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_dome_overlay(rgb_fb, cvp, px[k], static_cast<i16>(py[k] - 9),
                              8, 10, 40U, 18U, 70U, 110U, 0U);
            draw_ellipse_ring_glow(rgb_fb, cvp, px[k], static_cast<i16>(py[k] - 9),
                                   10, 12, 165U, 70U, 240U, fade_int);
        }
        draw_radial_glow(rgb_fb, vp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 9),
                         8, 150U, 70U, 230U, static_cast<u8>(fade_int >> 1));
        break;
    }
    case AbilityVfxKind::VoidNova: {
        const i16 rx = static_cast<i16>(11 + elapsed * 5);
        const i16 ry = static_cast<i16>(5 + elapsed * 2);
        draw_ellipse_ring_glow(rgb_fb, cvp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 4),
                               rx, ry, 180U, 75U, 255U, fade_int);
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 8),
                             8, 195U, 95U, 255U, fade_int);
        }
        break;
    }
    case AbilityVfxKind::RegenPulse: {
        draw_radial_glow(rgb_fb, vp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 10),
                         static_cast<i16>(10 + t), 70U, 245U, 110U, fade_int);
        for (i32 p = 0; p < 4; p++) {
            const i32 rx = static_cast<i32>(cmd.screen_x) + ((p & 1) != 0 ? 4 : -4);
            const i32 ry = static_cast<i32>(cmd.screen_y) - 4 - elapsed * 2 - p * 2;
            add_clipped_pixel(rgb_fb, cvp, rx, ry, 110, 255, 130);
        }
        break;
    }
    case AbilityVfxKind::ShieldBashArc: {
        const i32 dir = (cmd.facing == 0U) ? 1 : -1;
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 8),
                             9, 255U, 220U, 115U, fade_int);
            for (i32 dy = -6; dy <= 6; dy++) {
                const i32 arc_x = static_cast<i32>(px[k]) + dir * (4 - ((dy * dy) >> 3));
                const i32 arc_y = static_cast<i32>(py[k]) - 8 + dy;
                add_clipped_pixel(rgb_fb, cvp, arc_x, arc_y, 255, 230, 145);
            }
        }
        break;
    }
    case AbilityVfxKind::WhirlwindArc: {
        draw_ellipse_ring_glow(rgb_fb, cvp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 8),
                               16, 7, 215U, 235U, 255U, fade_int);
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 8),
                             7, 220U, 240U, 255U, fade_int);
        }
        break;
    }
    case AbilityVfxKind::RageTrail: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            step_beam_line(cmd.screen_x, static_cast<i16>(cmd.screen_y - 8),
                           px[k], static_cast<i16>(py[k] - 8),
                           [&](i16 x, i16 y, u16 step) {
                               add_clipped_pixel(rgb_fb, cvp, x, y, 255, 75, 50);
                               if ((step & 3U) == 0U) {
                                   draw_radial_glow(rgb_fb, vp, x, y, 5, 255U, 65U, 45U, 80U);
                               }
                           });
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 8),
                             8, 255U, 65U, 45U, fade_int);
        }
        break;
    }
    case AbilityVfxKind::AcidSplash: {
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 ty = static_cast<i16>(py[k] - 7);
            draw_radial_glow(rgb_fb, vp, px[k], ty, 9, 125U, 245U, 55U, fade_int);
            if (std::abs(static_cast<i32>(px[k]) - static_cast<i32>(cmd.screen_x)) > 12) {
                step_beam_line(cmd.screen_x, static_cast<i16>(cmd.screen_y - 8),
                               px[k], ty,
                               [&](i16 x, i16 y, u16 step) {
                                   if ((step & 3U) == 0U) {
                                       draw_radial_glow(rgb_fb, vp, x, y, 2, 130U, 250U, 60U, 95U);
                                       add_clipped_pixel(rgb_fb, cvp, x, y, 165, 255, 80);
                                   }
                               });
            }
            for (u32 d = 0U; d < 6U; d++) {
                const u32 h     = fx_hash(static_cast<u32>(k) * 67U + d * 41U + anim_tick * 7U);
                const i32 dir_x = static_cast<i32>(h % 15U) - 7;
                const i32 dir_y = static_cast<i32>((h >> 4) % 11U) - 7;
                const i32 sx    = static_cast<i32>(px[k]) + ((dir_x * (2 + elapsed)) >> 2);
                const i32 sy    = static_cast<i32>(ty) + ((dir_y * (2 + elapsed)) >> 2) + (elapsed >> 1);
                draw_radial_glow(rgb_fb, vp, static_cast<i16>(sx), static_cast<i16>(sy),
                                 2, 115U, 245U, 50U, fade_int);
                add_clipped_pixel(rgb_fb, cvp, sx, sy, 175, 255, 85);
            }
        }
        break;
    }
    case AbilityVfxKind::SonicRing: {
        const i16 cy  = static_cast<i16>(cmd.screen_y - 8);
        const i16 rx1 = static_cast<i16>(10 + elapsed * 4);
        const i16 ry1 = static_cast<i16>(5 + elapsed * 2);
        const i16 rx2 = static_cast<i16>(5 + elapsed * 3);
        const i16 ry2 = static_cast<i16>(3 + elapsed);
        draw_ellipse_ring_glow(rgb_fb, cvp, cmd.screen_x, cy, rx1, ry1, 215U, 175U, 255U, fade_int);
        draw_ellipse_ring_glow(rgb_fb, cvp, cmd.screen_x, cy, rx2, ry2, 240U, 225U, 255U, fade_int);
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 ty = static_cast<i16>(py[k] - 8);
            draw_radial_glow(rgb_fb, vp, px[k], ty, 7, 220U, 185U, 255U, static_cast<u8>(fade_int >> 1));
            if (px[k] != cmd.screen_x || py[k] != cmd.screen_y) {
                draw_ellipse_ring_glow(rgb_fb, cvp, px[k], ty,
                                       static_cast<i16>(7 + elapsed * 2),
                                       static_cast<i16>(4 + elapsed),
                                       230U, 200U, 255U, fade_int);
            }
        }
        break;
    }
    case AbilityVfxKind::TongueWhip: {
        static constexpr i8 kWhipWave[8] = { 0, 1, 1, 0, 0, -1, -1, 0 };
        const i16 mx = static_cast<i16>(cmd.screen_x + ((cmd.facing == 0U) ? 7 : -7));
        const i16 my = static_cast<i16>(cmd.screen_y - 7);
        const u32 beam_a = static_cast<u32>(165 + t * 14);
        const u32 hi_a   = static_cast<u32>(110 + t * 12);
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 ty = static_cast<i16>(py[k] - 7);
            step_beam_line(mx, my, px[k], ty,
                           [&](i16 x, i16 y, u16 step) {
                               const i32 wy = static_cast<i32>(kWhipWave[(step + static_cast<u16>(elapsed)) & 7U]);
                               alpha_blend_clipped(rgb_fb, cvp, x, static_cast<i32>(y) + wy,
                                                   235, 65, 125, beam_a);
                               alpha_blend_clipped(rgb_fb, cvp, x, static_cast<i32>(y) + wy - 1,
                                                   255, 130, 175, hi_a);
                               if ((step & 3U) == 0U) {
                                   draw_radial_glow(rgb_fb, vp, x, static_cast<i16>(y + wy),
                                                    3, 245U, 80U, 140U, 70U);
                               }
                           });
            draw_radial_glow(rgb_fb, vp, px[k], ty, 9, 255U, 95U, 150U, fade_int);
            for (i32 d = 0; d < 4; d++) {
                const i32 dx = (((d & 1) != 0) ? 1 : -1) * (2 + (elapsed >> 1));
                const i32 dy = (((d & 2) != 0) ? 1 : -1) * (2 + (elapsed >> 1));
                alpha_blend_clipped(rgb_fb, cvp,
                                    static_cast<i32>(px[k]) + dx,
                                    static_cast<i32>(ty) + dy,
                                    255, 135, 180, 210U);
            }
        }
        break;
    }
    case AbilityVfxKind::RootTendrils: {
        static constexpr i8 kRootJagged[8] = { 0, -1, -2, -1, 0, 1, 2, 1 };
        const i16 sy0    = static_cast<i16>(cmd.screen_y - 1);
        const u32 bark_a = static_cast<u32>(140 + t * 18);
        const u32 leaf_a = static_cast<u32>(115 + t * 18);
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 ty = static_cast<i16>(py[k] - 1);
            step_beam_line(cmd.screen_x, sy0, px[k], ty,
                           [&](i16 x, i16 y, u16 step) {
                               const i32 ry = static_cast<i32>(y) +
                                              static_cast<i32>(kRootJagged[(step + static_cast<u16>(k) * 3U) & 7U]);
                               alpha_blend_clipped(rgb_fb, cvp, x, ry, 135, 90, 48, bark_a);
                               if ((step & 1U) == 0U) {
                                   alpha_blend_clipped(rgb_fb, cvp, x, ry - 1, 80, 175, 65, leaf_a);
                               }
                           });
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 2),
                             6, 95U, 175U, 65U, static_cast<u8>(fade_int >> 1));
            for (i32 dx = -6; dx <= 6; dx++) {
                const i32 ry = static_cast<i32>(py[k]) - 1 - ((std::abs(dx) + elapsed) & 1);
                alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(px[k]) + dx, ry,
                                    145, 98, 52, bark_a);
                if ((std::abs(dx) & 3) == 1) {
                    alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(px[k]) + dx, ry - 2,
                                        95, 195, 75, leaf_a);
                }
            }
        }
        break;
    }
    case AbilityVfxKind::SoulChillSlash: {
        const i32 dir = (cmd.facing == 0U) ? 1 : -1;
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 ty = static_cast<i16>(py[k] - 8);
            draw_radial_glow(rgb_fb, vp, px[k], ty, 10, 75U, 220U, 240U, fade_int);
            for (i32 dy = -8; dy <= 8; dy++) {
                const i32 curve = 5 - ((dy * dy) >> 4);
                const i32 ax    = static_cast<i32>(px[k]) + dir * curve;
                const i32 ay    = static_cast<i32>(ty) + dy;
                add_clipped_pixel(rgb_fb, cvp, ax, ay, 210, 250, 255);
                add_clipped_pixel(rgb_fb, cvp, ax - dir, ay, 85, 220, 245);
            }
            for (u32 m = 0U; m < 4U; m++) {
                const u32 h  = fx_hash(static_cast<u32>(k) * 43U + m * 29U + anim_tick * 5U);
                const i32 mx = static_cast<i32>(px[k]) + static_cast<i32>(h % 13U) - 6;
                const i32 my = static_cast<i32>(py[k]) - 5 - static_cast<i32>((h >> 4) % 8U) - (elapsed >> 1);
                draw_radial_glow(rgb_fb, vp, static_cast<i16>(mx), static_cast<i16>(my),
                                 2, 115U, 235U, 250U, static_cast<u8>(fade_int >> 1));
                add_clipped_pixel(rgb_fb, cvp, mx, my, 175, 245, 255);
            }
        }
        break;
    }
    case AbilityVfxKind::LightningCone: {
        const i16 sx0 = static_cast<i16>(cmd.screen_x + ((cmd.facing == 0U) ? 16 : -16));
        const i16 sy0 = static_cast<i16>(cmd.screen_y - 12);
        const i32 dir = (cmd.facing == 0U) ? 1 : -1;
        draw_radial_glow(rgb_fb, vp, sx0, sy0, 8, 95U, 215U, 255U, fade_int);
        add_clipped_pixel(rgb_fb, cvp, sx0, sy0, 220, 248, 255);
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 ty = static_cast<i16>(py[k] - 6);
            draw_lightning_tc(rgb_fb, vp, sx0, sy0, px[k], ty,
                              static_cast<u8>((anim_tick + k * 5U) & 0x0FU), true);
            for (i32 dy = -6; dy <= 6; dy += 2) {
                const i32 ax = static_cast<i32>(px[k]) + dir * (4 - ((dy * dy) >> 3));
                const i32 ay = static_cast<i32>(ty) + dy;
                add_clipped_pixel(rgb_fb, cvp, ax, ay, 135, 225, 255);
            }
        }
        break;
    }
    case AbilityVfxKind::SolarNova: {
        const i16 rx = static_cast<i16>(12 + elapsed * 5);
        const i16 ry = static_cast<i16>(6 + elapsed * 2);
        draw_ellipse_ring_glow(rgb_fb, cvp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 6),
                               rx, ry, 255U, 155U, 35U, fade_int);
        draw_radial_glow(rgb_fb, vp, cmd.screen_x, static_cast<i16>(cmd.screen_y - 8),
                         static_cast<i16>(10 + t), 255U, 220U, 115U, fade_int);
        for (u32 p = 0U; p < 8U; p++) {
            const u32 h  = fx_hash(p * 59U + static_cast<u32>(elapsed) * 19U + anim_tick * 3U);
            const i32 ex = static_cast<i32>(cmd.screen_x) + static_cast<i32>(h % 21U) - 10;
            const i32 ey = static_cast<i32>(cmd.screen_y) - 4 - elapsed * 2 - static_cast<i32>((h >> 4) % 10U);
            draw_radial_glow(rgb_fb, vp, static_cast<i16>(ex), static_cast<i16>(ey),
                             2, 255U, 170U, 45U, fade_int);
            add_clipped_pixel(rgb_fb, cvp, ex, ey, 255, 235, 130);
        }
        for (u8 k = 0U; k < pt_cnt; k++) {
            draw_radial_glow(rgb_fb, vp, px[k], static_cast<i16>(py[k] - 7),
                             9, 255U, 145U, 35U, fade_int);
        }
        break;
    }
    case AbilityVfxKind::ShadowLance: {
        const i16 sy0 = static_cast<i16>(cmd.screen_y - 10);
        draw_radial_glow(rgb_fb, vp, cmd.screen_x, sy0, 6, 185U, 35U, 160U,
                         static_cast<u8>(fade_int >> 1));
        for (u8 k = 0U; k < pt_cnt; k++) {
            const i16 ty = static_cast<i16>(py[k] - 8);
            step_beam_line(cmd.screen_x, sy0, px[k], ty,
                           [&](i16 x, i16 y, u16 step) {
                               alpha_blend_clipped(rgb_fb, cvp, x, static_cast<i32>(y) - 1,
                                                   95, 18, 85, 160U);
                               alpha_blend_clipped(rgb_fb, cvp, x, static_cast<i32>(y) + 1,
                                                   95, 18, 85, 160U);
                               add_clipped_pixel(rgb_fb, cvp, x, y, 215, 55, 155);
                               if ((step & 3U) == 0U) {
                                   draw_radial_glow(rgb_fb, vp, x, y, 5, 195U, 35U, 150U, 85U);
                               }
                           });
            draw_radial_glow(rgb_fb, vp, px[k], ty, 10, 210U, 45U, 165U, fade_int);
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
    const ClippedVp cvp = clamp_vp(vp);
    if (!cvp.valid) {
        return;
    }

    const i16 cx = cmd.screen_x;
    const i16 cy = cmd.screen_y;

    if ((cmd.buff_flags & to_raw(BuffFlag::Braced)) != 0U) {
        draw_ellipse_ring_glow(rgb_fb, cvp, cx, static_cast<i16>(cy - 8),
                               9, 10, 235U, 210U, 130U, 75U);
        const i32 glint_dx = ((anim_tick & 3U) < 2U) ? -5 : 5;
        add_clipped_pixel(rgb_fb, cvp, static_cast<i32>(cx) + glint_dx, static_cast<i32>(cy) - 10,
                          245, 235, 190);
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Sanctuary)) != 0U) {
        draw_dome_overlay(rgb_fb, cvp, cx, static_cast<i16>(cy - 8),
                          11, 12, 255U, 220U, 105U, 22U, 68U);
        draw_radial_glow(rgb_fb, vp, cx, static_cast<i16>(cy - 8),
                         11, 255U, 220U, 105U, 42U);
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Chilled)) != 0U) {
        draw_radial_glow(rgb_fb, vp, cx, static_cast<i16>(cy - 8),
                         10, 85U, 195U, 255U, 58U);
        for (u32 p = 0U; p < 3U; p++) {
            const u32 phase = (anim_tick + p * 5U) & 7U;
            const i32 fx    = static_cast<i32>(cx) + static_cast<i32>(phase) - 4;
            const i32 fy    = static_cast<i32>(cy) - 4 - static_cast<i32>(p * 4U);
            add_clipped_pixel(rgb_fb, cvp, fx, fy, 175, 235, 255);
        }
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Rooted)) != 0U) {
        for (i32 dx = -7; dx <= 7; dx++) {
            const i32 snare_y = static_cast<i32>(cy) - 1 - ((std::abs(dx) + 1) & 1);
            alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(cx) + dx, snare_y,
                                145, 105, 65, 210U);
            if ((std::abs(dx) & 3) == 1) {
                alpha_blend_clipped(rgb_fb, cvp, static_cast<i32>(cx) + dx, snare_y - 1,
                                    195, 200, 185, 190U);
            }
        }
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Poisoned)) != 0U) {
        for (u32 p = 0U; p < 3U; p++) {
            const u32 cyc = (anim_tick + p * 4U) & 7U;
            const i32 vx  = static_cast<i32>(cx) + ((p == 0U) ? -4 : ((p == 1U) ? 4 : 0));
            const i32 vy  = static_cast<i32>(cy) - 4 - static_cast<i32>(cyc);
            draw_radial_glow(rgb_fb, vp, static_cast<i16>(vx), static_cast<i16>(vy),
                             2, 95U, 235U, 70U, 120U);
            add_clipped_pixel(rgb_fb, cvp, vx, vy, 125, 250, 90);
        }
    }

    if ((cmd.buff_flags & to_raw(BuffFlag::Reviving)) != 0U) {
        draw_radial_glow(rgb_fb, vp, cx, static_cast<i16>(cy - 5),
                         9, 150U, 135U, 225U, 75U);
    }
}

} // namespace stronghold
