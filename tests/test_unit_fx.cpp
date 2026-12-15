/*
 * test_unit_fx.cpp: Tier-2 unit tests for UnitFxCompositor, kUnitFxProfiles[42],
 * kSpellFxProfiles[16], lighting/shadows/status tones, selective glow, beams,
 * particles, and strict viewport edge clipping.
 *
 * Compiled strictly with $(HOST_RENDER_CXXFLAGS) -Isrc/plat/host (zero UI headers).
 */
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#include "types.hpp"
#include "plat_video.hpp"
#include "host/plat_host.hpp"
#include "asset_types.hpp"
#include "asset_store.hpp"
#include "battle_scene.hpp"
#include "hud_state.hpp"
#include "rng.hpp"
#include "sprite_blitter.hpp"
#include "unit_fx_compositor.hpp"

using namespace stronghold;

namespace {

class TestFatalHandler final : public IFatalHandler {
public:
    [[noreturn]] void fatal_error(int err) override
    {
        std::fprintf(stderr, "Unexpected fatal_error(%d)\n", err);
        throw GameExit{ err };
    }
};

struct FxTestCtx {
    HostFileSystem fs{};
    TestFatalHandler fatal{};
    std::unique_ptr<HostVideo> video{ std::make_unique<HostVideo>() };
    std::unique_ptr<AssetStore> assets{ std::make_unique<AssetStore>(*video, fs, fatal) };
    std::unique_ptr<HudState> hud{ std::make_unique<HudState>(assets.get()) };
    Rng visual_rng{};
    std::unique_ptr<SpriteBlitter> blitter{ std::make_unique<SpriteBlitter>(*assets, *video, *hud, visual_rng) };
    std::unique_ptr<UnitFxCompositor> comp{ std::make_unique<UnitFxCompositor>() };
    std::vector<u32> fb{ std::vector<u32>(kScreenFbSize, 0U) };
    std::array<u32, 256> pal_lut{};
    RectBuf vp{ 12, 7, 222, 150, nullptr };

    FxTestCtx()
    {
        pal_lut[1] = 0x00787878U; /* neutral grey (120, 120, 120) */
        pal_lut[2] = 0x00DC2814U; /* saturated crimson/red (220, 40, 20) */
        pal_lut[3] = 0x00E61E14U; /* bright red (230, 30, 20) */
        pal_lut[4] = 0x002878F0U; /* bright blue (40, 120, 240) */
        pal_lut[5] = 0x00C86428U; /* warm brown/orange (200, 100, 40) */
        pal_lut[6] = 0x00646464U; /* mid grey (100, 100, 100) */
        pal_lut[7] = 0x00EBE620U; /* hot flame orange-yellow (235, 230, 32) */
        pal_lut[8] = 0x008CE678U; /* bioluminescent green (140, 230, 120) */
    }
};

constexpr u8 rgb_r(u32 c) noexcept { return static_cast<u8>((c >> 16) & 0xFFU); }
constexpr u8 rgb_g(u32 c) noexcept { return static_cast<u8>((c >> 8) & 0xFFU); }
constexpr u8 rgb_b(u32 c) noexcept { return static_cast<u8>(c & 0xFFU); }
constexpr u32 pack_rgb(u8 r, u8 g, u8 b) noexcept
{
    return (static_cast<u32>(r) << 16) | (static_cast<u32>(g) << 8) | static_cast<u32>(b);
}

void fill_fb(std::vector<u32> &fb, u32 color) noexcept
{
    std::fill(fb.begin(), fb.end(), color);
}

u32 pixel_at(const std::vector<u32> &fb, i16 x, i16 y) noexcept
{
    return fb[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)];
}

/* Build a solid w x h anchored Type-2 RLE sprite filled with palette index `idx`, anchored at `(ax, ay)`. */
ScopedAssetPtr<u8> make_solid_type2_sprite(FxTestCtx &ctx, i16 w, i16 h, i16 ax, i16 ay, u8 idx)
{
    std::vector<u8> src(kScreenFbSize, 0U);
    for (i16 y = 0; y < h; y++) {
        for (i16 x = 0; x < w; x++) {
            src[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = idx;
        }
    }
    return ScopedAssetPtr<u8>(*ctx.assets, ctx.blitter->capture_anchored(src.data(), 0, 0, static_cast<i16>(w - 1), static_cast<i16>(h - 1), ax, ay));
}

void test_profiles_complete_and_safe()
{
    for (size_t i = 0U; i < kUnitFxProfiles.size(); i++) {
        const UnitFxProfile &p = kUnitFxProfiles[i];
        assert(p.shadow_rx >= 7U && p.shadow_rx <= 22U);
        assert(p.shadow_ry >= 2U && p.shadow_ry <= 6U);
    }

    /* Red Dragon (4) and Blue Dragon (31): crisp scales (None) + glowing breath projectile */
    assert(kUnitFxProfiles[4].glow_rule == UnitGlowRule::None);
    assert(kUnitFxProfiles[4].proj_glow_rad >= 10U);
    assert(kUnitFxProfiles[31].glow_rule == UnitGlowRule::None);
    assert(kUnitFxProfiles[31].proj_glow_rad >= 10U);

    /* Mundane ranged projectiles: zero magic halo */
    assert(kUnitFxProfiles[5].proj_glow_rad == 0U);  /* Archer */
    assert(kUnitFxProfiles[8].proj_glow_rad == 0U);  /* Elf */
    assert(kUnitFxProfiles[11].proj_glow_rad == 0U); /* Halfling */
    assert(kUnitFxProfiles[34].proj_glow_rad == 0U); /* Stone Giant */

    /* All 15 spells (1..15) have non-zero glow color and radius > 0 */
    for (u8 s = 1U; s <= 15U; s++) {
        const SpellFxProfile &sp = kSpellFxProfiles[s];
        assert((sp.r | sp.g | sp.b) != 0U);
        assert(sp.radius > 0U);
    }

    /* Out-of-bounds clamping */
    const UnitFxProfile &u_oob = unit_fx_profile(255U);
    assert(u_oob.shadow_rx >= 7U && u_oob.shadow_rx <= 22U);
    assert(u_oob.shadow_ry >= 2U && u_oob.shadow_ry <= 6U);
    const SpellFxProfile &s_oob = spell_fx_profile(255U);
    assert(&s_oob >= kSpellFxProfiles.data() && &s_oob < kSpellFxProfiles.data() + kSpellFxProfiles.size());

    std::printf("  PASS test_profiles_complete_and_safe\n");
}

void test_female_tier1_armor_glow_rule()
{
    const UnitFxProfile &fighter = unit_fx_profile(0U);
    assert(fighter.min_glow_tier == 1U);
    assert(!UnitFxCompositor::is_glow_enabled(fighter, 0U)); /* M T1 */
    assert(!UnitFxCompositor::is_glow_enabled(fighter, 3U)); /* F T1 */
    assert(UnitFxCompositor::is_glow_enabled(fighter, 1U));  /* M T2 */
    assert(UnitFxCompositor::is_glow_enabled(fighter, 4U));  /* F T2 */
    assert(UnitFxCompositor::is_glow_enabled(fighter, 5U));  /* F T3 */

    const UnitFxProfile &thief = unit_fx_profile(3U);
    assert(thief.min_glow_tier == 2U);
    assert(!UnitFxCompositor::is_glow_enabled(thief, 0U));
    assert(!UnitFxCompositor::is_glow_enabled(thief, 1U));
    assert(!UnitFxCompositor::is_glow_enabled(thief, 3U));
    assert(!UnitFxCompositor::is_glow_enabled(thief, 4U));
    assert(UnitFxCompositor::is_glow_enabled(thief, 2U));
    assert(UnitFxCompositor::is_glow_enabled(thief, 5U));

    const UnitFxProfile &archer = unit_fx_profile(5U);
    for (u8 v = 0U; v < 6U; v++) {
        assert(!UnitFxCompositor::is_glow_enabled(archer, v));
    }

    std::printf("  PASS test_female_tier1_armor_glow_rule\n");
}

void test_ground_and_altitude_shadows()
{
    FxTestCtx ctx;
    const u32 grass = pack_rgb(80U, 140U, 60U);
    fill_fb(ctx.fb, grass);

    /* Grounded Fighter at (100, 100) */
    BattleEntityDrawCmd gcmd{};
    gcmd.unit_type = 0U;
    gcmd.screen_x  = 100;
    gcmd.screen_y  = 100;
    gcmd.is_flying = 0U;
    ctx.comp->draw_unit_shadow(ctx.fb.data(), ctx.vp, gcmd, 100, 255U);

    const u32 center = pixel_at(ctx.fb, 100, 100);
    assert(rgb_r(center) > 0U && rgb_r(center) < 80U);
    assert(rgb_g(center) > 0U && rgb_g(center) < 140U);
    assert(rgb_b(center) > 0U && rgb_b(center) < 60U);

    /* Smooth radial falloff: edge pixel inside ellipse is darker than grass, lighter than center */
    const u32 edge = pixel_at(ctx.fb, 106, 100);
    assert(rgb_g(edge) > rgb_g(center) && rgb_g(edge) < 140U);
    assert(pixel_at(ctx.fb, 120, 100) == grass);

    /* Flying Red Dragon at screen_y = 60, ground_y = 115 casts shadow shifted right at y = 115 */
    fill_fb(ctx.fb, grass);
    BattleEntityDrawCmd fcmd{};
    fcmd.unit_type = 4U;
    fcmd.screen_x  = 110;
    fcmd.screen_y  = 60;
    fcmd.is_flying = 1U;
    ctx.comp->draw_unit_shadow(ctx.fb.data(), ctx.vp, fcmd, 115, 255U);

    /* y = 60 around flyer must be untouched */
    for (i16 x = 90; x <= 140; x++) {
        assert(pixel_at(ctx.fb, x, 60) == grass);
    }
    /* Ground shadow at y = 115 shifted right (alt = 55 -> alt_dx = 11 -> cx = 121) */
    const u32 shifted = pixel_at(ctx.fb, 121, 115);
    assert(rgb_g(shifted) < 140U);
    /* Shifted center is darker than unshifted screen_x = 110 */
    assert(rgb_g(shifted) < rgb_g(pixel_at(ctx.fb, 110, 115)));

    std::printf("  PASS test_ground_and_altitude_shadows\n");
}

void test_lighting_sun_rim_status_and_selective_glow()
{
    FxTestCtx ctx;
    const u32 bg = pack_rgb(40U, 160U, 80U);

    /* 1. Sunlit vs shaded + warm top-left sun-rim */
    ScopedAssetPtr<u8> grey_spr = make_solid_type2_sprite(ctx, 5, 5, 2, 2, 1U);

    fill_fb(ctx.fb, bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, grey_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::None, false);
    const u32 sunlit_interior = pixel_at(ctx.fb, 100, 80);
    const u32 sunlit_edge     = pixel_at(ctx.fb, 98, 78);

    fill_fb(ctx.fb, bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, grey_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 80U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::None, false);
    const u32 shaded_interior = pixel_at(ctx.fb, 100, 80);

    assert(rgb_r(sunlit_interior) > rgb_r(shaded_interior));
    assert(rgb_g(sunlit_interior) > rgb_g(shaded_interior));
    assert(rgb_r(sunlit_edge) > rgb_r(sunlit_interior));
    assert(rgb_g(sunlit_edge) > rgb_g(sunlit_interior));
    assert(rgb_r(sunlit_edge) > rgb_b(sunlit_edge)); /* warm rim boost */

    /* 2. Petrified: colored sprite -> greyscale limestone with top-left chisel highlight */
    ScopedAssetPtr<u8> red_spr = make_solid_type2_sprite(ctx, 5, 5, 2, 2, 2U);
    fill_fb(ctx.fb, bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, red_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::Petrified, 0U, UnitGlowRule::None, false);
    const u32 stone_int  = pixel_at(ctx.fb, 100, 80);
    const u32 stone_edge = pixel_at(ctx.fb, 98, 78);
    assert(std::abs(static_cast<int>(rgb_r(stone_int)) - static_cast<int>(rgb_g(stone_int))) <= 4);
    assert(std::abs(static_cast<int>(rgb_r(stone_edge)) - static_cast<int>(rgb_g(stone_edge))) <= 4);
    assert(rgb_r(stone_edge) > rgb_r(stone_int));

    /* 3. AlphaDeath with alpha_256 = 128 smoothly blends halfway toward background RGB */
    ScopedAssetPtr<u8> warm_spr = make_solid_type2_sprite(ctx, 5, 5, 2, 2, 5U);
    fill_fb(ctx.fb, bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, warm_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 220U, 128U, UnitStatusTone::AlphaDeath, 0U, UnitGlowRule::None, false);
    const u32 alpha_int = pixel_at(ctx.fb, 100, 80);
    /* Source ~ (200, 100, 40), bg = (40, 160, 80) -> halfway ~ (120, 130, 60) */
    assert(rgb_r(alpha_int) > 85U && rgb_r(alpha_int) < 160U);
    assert(rgb_g(alpha_int) > 105U && rgb_g(alpha_int) < 150U);
    assert(rgb_b(alpha_int) > 45U && rgb_b(alpha_int) < 80U);

    /* 4. hit_flash = 3 shifts pixel strongly toward red-warm (255, 70, 50) */
    fill_fb(ctx.fb, bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, grey_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 200U, 256U, UnitStatusTone::None, 3U, UnitGlowRule::None, false);
    const u32 flash_int = pixel_at(ctx.fb, 100, 80);
    assert(rgb_r(flash_int) > 175U);
    assert(rgb_r(flash_int) > rgb_g(flash_int) + 70);
    assert(rgb_r(flash_int) > rgb_b(flash_int) + 80);

    /* 5. Selective glow: None adds zero halo to neighbors; BlueWeapon adds positive blue halo */
    const u32 neutral_bg = pack_rgb(30U, 40U, 50U);
    ScopedAssetPtr<u8> bright_red_spr = make_solid_type2_sprite(ctx, 3, 3, 1, 1, 3U);
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, bright_red_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::None, false);
    assert(pixel_at(ctx.fb, 102, 80) == neutral_bg);
    assert(pixel_at(ctx.fb, 98, 80) == neutral_bg);

    ScopedAssetPtr<u8> blue_spr = make_solid_type2_sprite(ctx, 3, 3, 1, 1, 4U);
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, blue_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::BlueWeapon, true);
    const u32 neighbor = pixel_at(ctx.fb, 102, 80);
    assert(rgb_b(neighbor) > 50U);
    assert(rgb_b(neighbor) - 50 > rgb_r(neighbor) - 30);

    /* Also check saturation without overflow on near-white background */
    const u32 near_white = pack_rgb(250U, 250U, 250U);
    fill_fb(ctx.fb, near_white);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, blue_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::BlueWeapon, true);
    assert(rgb_b(pixel_at(ctx.fb, 102, 80)) == 255U);

    /* 6. Status tints: Charmed (rose), Held (amber), Turned (holy-blue) */
    fill_fb(ctx.fb, bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, grey_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 200U, 256U, UnitStatusTone::Charmed, 0U, UnitGlowRule::None, false);
    const u32 charmed_px = pixel_at(ctx.fb, 100, 80);
    assert(rgb_r(charmed_px) > rgb_g(charmed_px) && rgb_b(charmed_px) > rgb_g(charmed_px));

    fill_fb(ctx.fb, bg);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 200U, 256U, UnitStatusTone::Held, 0U, UnitGlowRule::None, false);
    const u32 held_px = pixel_at(ctx.fb, 100, 80);
    assert(rgb_r(held_px) > rgb_b(held_px) && rgb_g(held_px) > rgb_b(held_px));

    fill_fb(ctx.fb, bg);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 200U, 256U, UnitStatusTone::Turned, 0U, UnitGlowRule::None, false);
    const u32 turned_px = pixel_at(ctx.fb, 100, 80);
    assert(rgb_b(turned_px) > rgb_r(turned_px));

    /* 7. Glow suppressed when alpha_256 <= 180; RedStaff / FireTips / SporeGlow emit halos */
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, blue_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 180U, UnitStatusTone::None, 0U, UnitGlowRule::BlueWeapon, true);
    assert(pixel_at(ctx.fb, 102, 80) == neutral_bg);

    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, bright_red_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::RedStaff, true);
    assert(rgb_r(pixel_at(ctx.fb, 102, 80)) > 30U);

    ScopedAssetPtr<u8> flame_spr = make_solid_type2_sprite(ctx, 3, 3, 1, 1, 7U);
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, flame_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::FireTips, true);
    assert(rgb_r(pixel_at(ctx.fb, 102, 80)) > 30U);

    ScopedAssetPtr<u8> spore_spr = make_solid_type2_sprite(ctx, 3, 3, 1, 1, 8U);
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, spore_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::None, 0U, UnitGlowRule::SporeGlow, true);
    assert(rgb_g(pixel_at(ctx.fb, 102, 80)) > 40U);

    /* 8. blit_fx_sprite adds centered glow around sprite and handles flip */
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, flame_spr.get(), 1);
    ctx.comp->blit_fx_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                             100, 80, 256U, 255U, 130U, 25U, 10U, 160U);
    assert(rgb_r(pixel_at(ctx.fb, 104, 80)) > 30U);

    std::printf("  PASS test_lighting_sun_rim_status_and_selective_glow\n");
}

void test_lightning_web_and_edge_clipping()
{
    FxTestCtx ctx;

    /* 1. Lightning brightens bolt pixels and saturates cleanly to 255 without wraparound */
    const u32 mid_bg = pack_rgb(40U, 40U, 40U);
    fill_fb(ctx.fb, mid_bg);
    ctx.comp->draw_lightning_tc(ctx.fb.data(), ctx.vp, 50, 70, 140, 85, 0U, true);
    bool saw_bright = false;
    for (i16 y = 55; y <= 105; y++) {
        for (i16 x = 45; x <= 145; x++) {
            const u32 c = pixel_at(ctx.fb, x, y);
            if (c != mid_bg) {
                assert(rgb_b(c) >= 40U);
                if (c == 0x00F4FBFFU) {
                    saw_bright = true;
                }
            }
        }
    }
    assert(saw_bright);

    const u32 bright_bg = pack_rgb(252U, 252U, 252U);
    fill_fb(ctx.fb, bright_bg);
    ctx.comp->draw_lightning_tc(ctx.fb.data(), ctx.vp, 50, 70, 140, 85, 1U, true);
    for (i16 y = ctx.vp.y1; y <= ctx.vp.y2; y++) {
        for (i16 x = ctx.vp.x1; x <= ctx.vp.x2; x++) {
            const u32 c = pixel_at(ctx.fb, x, y);
            assert(rgb_r(c) >= 252U);
            assert(rgb_g(c) >= 252U);
            assert(rgb_b(c) >= 252U);
        }
    }

    /* 2. Web beam draws deterministic translucent gossamer strands */
    fill_fb(ctx.fb, mid_bg);
    ctx.comp->draw_web_beam_tc(ctx.fb.data(), ctx.vp, 60, 60, 130, 80, 2U);
    std::vector<u32> web_copy = ctx.fb;
    fill_fb(ctx.fb, mid_bg);
    ctx.comp->draw_web_beam_tc(ctx.fb.data(), ctx.vp, 60, 60, 130, 80, 2U);
    assert(ctx.fb == web_copy);
    bool saw_web = false;
    for (i16 y = 55; y <= 85; y++) {
        for (i16 x = 60; x <= 130; x++) {
            const u32 c = pixel_at(ctx.fb, x, y);
            if (c != mid_bg) {
                saw_web = true;
                assert(rgb_b(c) > 40U);
            }
        }
    }
    assert(saw_web);

    /* 3. Strict viewport clipping at all extreme edges */
    const u32 sentinel = 0x00123456U;
    fill_fb(ctx.fb, sentinel);
    ScopedAssetPtr<u8> edge_spr = make_solid_type2_sprite(ctx, 20, 20, 10, 15, 4U);

    const std::array<std::pair<i16, i16>, 8> edge_pts = {{
        { 5, 2 }, { 228, 2 }, { 5, 155 }, { 228, 155 },
        { 12, 7 }, { 222, 150 }, { -5, 80 }, { 240, 80 }
    }};
    for (size_t i = 0U; i < edge_pts.size(); i++) {
        const i16 ex = edge_pts[i].first;
        const i16 ey = edge_pts[i].second;

        ctx.comp->draw_soft_ellipse_shadow(ctx.fb.data(), ctx.vp, ex, ey, 16, 5, 140U);
        ctx.comp->draw_radial_glow(ctx.fb.data(), ctx.vp, ex, ey, 18, 255U, 150U, 50U, 200U);

        BattleEntityDrawCmd cmd{};
        cmd.unit_type    = 37U; /* Lesser Phoenix */
        cmd.screen_x     = ex;
        cmd.screen_y     = ey;
        cmd.is_flying    = 1U;
        cmd.action_timer = 5U;
        ctx.comp->draw_unit_shadow(ctx.fb.data(), ctx.vp, cmd, 152, 255U);
        ctx.comp->draw_ambient_particles(ctx.fb.data(), ctx.vp, cmd, static_cast<u32>(i + 1U));
        ctx.comp->draw_death_embers(ctx.fb.data(), ctx.vp, ex, ey, static_cast<u8>(i), 5U, static_cast<u32>(i));
        ctx.comp->draw_clash_spark(ctx.fb.data(), ctx.vp, ex, ey, 2U);
        ctx.comp->draw_heal_glow(ctx.fb.data(), ctx.vp, ex, ey, 4U);
        ctx.comp->draw_sparkle_tc(ctx.fb.data(), ctx.vp, ex, ey, 2U);

        ctx.comp->decode_sprite_scratch(*ctx.blitter, edge_spr.get(), 0);
        ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                                   ex, ey, 255U, 256U, UnitStatusTone::None, 2U, UnitGlowRule::BlueWeapon, true);
        ctx.comp->blit_fx_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                                 ex, ey, 200U, 255U, 130U, 25U, 14U, 180U);
    }
    ctx.comp->draw_lightning_tc(ctx.fb.data(), ctx.vp, 5, 2, 228, 155, 0U, true);
    ctx.comp->draw_web_beam_tc(ctx.fb.data(), ctx.vp, 228, 2, 5, 155, 3U);

    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
            if (!inside) {
                assert(pixel_at(ctx.fb, x, y) == sentinel);
            }
        }
    }

    std::printf("  PASS test_lightning_web_and_edge_clipping\n");
}

} // namespace

int main()
{
    std::printf("Running test_unit_fx...\n");
    test_profiles_complete_and_safe();
    test_female_tier1_armor_glow_rule();
    test_ground_and_altitude_shadows();
    test_lighting_sun_rim_status_and_selective_glow();
    test_lightning_web_and_edge_clipping();
    std::printf("All test_unit_fx checks passed.\n");
    return 0;
}
