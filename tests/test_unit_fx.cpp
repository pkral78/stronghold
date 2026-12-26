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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

#include "types.hpp"
#include "plat_video.hpp"
#include "host/plat_host.hpp"
#include "ability_defs.hpp"
#include "adnd_rules.hpp"
#include "asset_types.hpp"
#include "asset_store.hpp"
#include "battle_scene.hpp"
#include "battle_vfx_pool.hpp"
#include "data_tables.hpp"
#include "engine_config.hpp"
#include "game_engine.hpp"
#include "game_events.hpp"
#include "hud_state.hpp"
#include "renderer.hpp"
#include "rng.hpp"
#include "sprite_blitter.hpp"
#include "unit_fx_compositor.hpp"
#include "view_query.hpp"
#include "world_state.hpp"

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

    /* 7. Glow suppressed when alpha_256 <= 180 or status is Petrified/AlphaDeath; RedStaff / FireTips / SporeGlow emit halos */
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, blue_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 180U, UnitStatusTone::None, 0U, UnitGlowRule::BlueWeapon, true);
    assert(pixel_at(ctx.fb, 102, 80) == neutral_bg);

    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, blue_spr.get(), 0);
    ctx.comp->blit_unit_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                               100, 80, 255U, 256U, UnitStatusTone::Petrified, 0U, UnitGlowRule::BlueWeapon, true);
    assert(pixel_at(ctx.fb, 102, 80) == neutral_bg);
    assert(pixel_at(ctx.fb, 98, 80) == neutral_bg);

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

    /* 8. blit_fx_sprite emits asymmetric outer spark flecks hugging silhouette (zero circular glow) */
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, flame_spr.get(), 1);
    ctx.comp->blit_fx_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                             100, 80, 256U, 255U, 130U, 25U, 10U, 160U);
    size_t outer_flecks = 0U;
    for (i16 y = 75; y <= 85; y++) {
        for (i16 x = 95; x <= 105; x++) {
            const bool inside_spr = (x >= 99 && x <= 101 && y >= 79 && y <= 81);
            if (!inside_spr && rgb_r(pixel_at(ctx.fb, x, y)) > 30U) {
                outer_flecks++;
            }
        }
    }
    assert(outer_flecks >= 4U && outer_flecks <= 24U);

    /* 8b. Large 24x24 FX sprite: reservoir-sampled flecks cover both top and bottom halves
     *     and stay strictly outside the sprite silhouette (no top-edge bias or corner leak). */
    ScopedAssetPtr<u8> big_fx_spr = make_solid_type2_sprite(ctx, 24, 24, 12, 12, 7U);
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->decode_sprite_scratch(*ctx.blitter, big_fx_spr.get(), 0);
    ctx.comp->blit_fx_sprite(ctx.fb.data(), ctx.vp, ctx.pal_lut.data(),
                             100, 80, 0U, 255U, 130U, 25U, 10U, 180U);
    size_t top_flecks = 0U;
    size_t bot_flecks = 0U;
    for (i16 y = 64; y <= 95; y++) {
        for (i16 x = 84; x <= 115; x++) {
            const bool inside_spr = (x >= 88 && x <= 111 && y >= 68 && y <= 91);
            if (pixel_at(ctx.fb, x, y) != neutral_bg) {
                assert(!inside_spr);
                if (y < 80) {
                    top_flecks++;
                } else {
                    bot_flecks++;
                }
            }
        }
    }
    assert(top_flecks >= 1U && bot_flecks >= 1U);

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

    /* 2b. Steep vertical/diagonal beam renders continuous pixels across every scanline */
    fill_fb(ctx.fb, mid_bg);
    ctx.comp->draw_web_beam_tc(ctx.fb.data(), ctx.vp, 100, 40, 104, 120, 1U);
    for (i16 y = 40; y <= 120; y++) {
        bool row_lit = false;
        for (i16 x = 98; x <= 106; x++) {
            if (pixel_at(ctx.fb, x, y) != mid_bg) {
                row_lit = true;
                break;
            }
        }
        assert(row_lit);
    }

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

struct RealRenderHarness {
    HostFileSystem fs{};
    TestFatalHandler fatal{};
    NullGameEvents events{};
    HeadlessViewQuery view{};
    std::unique_ptr<HostVideo> video{ std::make_unique<HostVideo>() };
    std::unique_ptr<GameEngine> engine{ std::make_unique<GameEngine>(fs, fatal, events, view) };
    std::unique_ptr<AssetStore> assets{ std::make_unique<AssetStore>(*video, fs, fatal) };
    std::unique_ptr<HudState> hud{ std::make_unique<HudState>(assets.get()) };
    std::unique_ptr<GameRenderer> renderer;

    explicit RealRenderHarness(const char *data_root = "original")
    {
        std::vector<u8> save_bytes;
        for (const char *p : { "original/STRONG.SAV/SAVE.000", "/tmp/strong_golden/SAVE.000" }) {
            int fd = fs.open_read(p);
            if (fd >= 0) {
                const i32 sz = fs.size(fd);
                if (sz > 0) {
                    save_bytes.resize(static_cast<size_t>(sz));
                    if (fs.read(fd, save_bytes.data(), static_cast<u32>(sz)) == sz) {
                        fs.close(fd);
                        break;
                    }
                    save_bytes.clear();
                }
                fs.close(fd);
            }
        }
        assert(!save_bytes.empty());

        fs.set_root(data_root);
        assets->init_files();
        renderer = std::make_unique<GameRenderer>(*video, *assets, *hud, *engine);
        renderer->packer().init_dat(0);
        assets->set_dat_fd(assets->open_file(0));
        video->set_mode(0x13U);
        hud->init_view_rects(*video);
        renderer->init_noise();
        renderer->terrain3d().build_proj_tables();
        renderer->terrain3d().build_remap_lut();
        renderer->packer().init_gfx();

        assert(engine->saves().load_from_buffer(save_bytes.data(), save_bytes.size()) == 1U);
        engine->config_mut().suppress_msgs = 1U;
        engine->set_camera_tile(123, 9);
    }

    void render_terrain(bool sota_on)
    {
        engine->config_mut().sota_terrain_3d = sota_on ? 1U : 0U;
        video->set_truecolor_enabled(sota_on);
        hud->view_rect.fb = video->screen_fb();
        std::memset(video->screen_fb(), 0, kScreenFbSize);
        renderer->terrain3d().calc_cam_elev();
        (void)renderer->terrain3d().refresh_build_sprites();
        renderer->terrain3d().render_terrain_and_horizon();
        renderer->terrain3d().copy_rect(&hud->view_rect);
    }
};

BattleEntityDrawCmd make_draw_cmd(u8 unit_type, u8 anim_variant, u8 frame_idx,
                                  i16 sx, i16 sy, u8 facing, u8 is_flying)
{
    BattleEntityDrawCmd cmd{};
    cmd.unit_type    = unit_type;
    cmd.anim_variant = anim_variant;
    cmd.frame_idx    = frame_idx;
    cmd.frame_num    = 0U;
    cmd.screen_x     = sx;
    cmd.screen_y     = sy;
    cmd.facing       = facing;
    cmd.is_flying    = is_flying;
    return cmd;
}

void test_entity_renderer_sota_battle_no_ghosting()
{
    RealRenderHarness h;
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();

    const std::vector<u32> clean_backdrop(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);

    /* Capture expected 8-bit combat_msg_fb after clean backdrop + front walls only */
    std::vector<u8> expected_8bit(kScreenFbSize, kTrueColorSentinel);
    RectBuf wall_clip = { 12, 7, 222, 150, expected_8bit.data() };
    h.renderer->terrain3d().draw_front_walls(&wall_clip);

    /* Frame 1: Grounded Fighter T3 at x=80, Flying Red Dragon at (160, 68),
     * Mage at x=40 casting Lightning Bolt at Orc at x=120. */
    const i16 fighter_y = static_cast<i16>(h.renderer->entities().terrain_y(80) + 5);
    const i16 mage_y    = static_cast<i16>(h.renderer->entities().terrain_y(40) + 5);
    const i16 orc_y     = static_cast<i16>(h.renderer->entities().terrain_y(120) + 5);
    const i16 drag_gy   = static_cast<i16>(h.renderer->entities().terrain_y(160));
    assert(drag_gy > 84); /* Verify dragon at y=68 is genuinely airborne above terrain_y(160) */

    BattleFrameSnapshot snap1{};
    snap1.count = 4U;
    snap1.cmds[0] = make_draw_cmd(0U, 2U, 0U, 80, fighter_y, 0U, 0U);
    snap1.cmds[1] = make_draw_cmd(4U, 0U, 4U, 160, 68, 1U, 1U);
    snap1.cmds[2] = make_draw_cmd(1U, 0U, 3U, 40, mage_y, 0U, 0U);
    snap1.cmds[3] = make_draw_cmd(7U, 0U, 0U, 120, orc_y, 1U, 0U);

    snap1.cmds[2].spell_id        = 1U;
    snap1.cmds[2].proj_frame      = 0xF5U;
    snap1.cmds[2].target_idx      = 3U;
    snap1.cmds[2].target_screen_x = 120;
    snap1.cmds[2].target_screen_y = orc_y;
    snap1.cmds[2].target_anchor_y = unit_anim_spec(&kUnitDefs[7], 0U)->anchor_y;

    h.hud->combat_msg_fb = h.video->scratch_fb();
    h.renderer->entities().draw_battle(snap1, h.renderer->terrain3d());

    /* combat_msg_fb must remain kTrueColorSentinel everywhere except front walls */
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(h.hud->combat_msg_fb[off] == expected_8bit[off]);
        }
    }

    const u32 *tc_fb = h.video->truecolor_back_fb();

    /* 1. Grounded Fighter T3 sprite & ground shadow changed truecolor_back_fb() */
    size_t fighter_changed = 0U;
    for (i16 y = static_cast<i16>(fighter_y - 20); y <= static_cast<i16>(fighter_y + 3); y++) {
        for (i16 x = 70; x <= 90; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (tc_fb[off] != clean_backdrop[off]) {
                fighter_changed++;
            }
        }
    }
    assert(fighter_changed > 40U);

    /* Fighter ground shadow pixels just below feet darkened */
    size_t fighter_shadow_dark = 0U;
    for (i16 x = 74; x <= 86; x++) {
        const size_t off = static_cast<size_t>(fighter_y + 2) * 320U + static_cast<size_t>(x);
        if (rgb_g(tc_fb[off]) < rgb_g(clean_backdrop[off])) {
            fighter_shadow_dark++;
        }
    }
    assert(fighter_shadow_dark >= 3U);

    /* 2. Flying Red Dragon sprite at (160, 68) and altitude shadow at terrain_y(160) */
    const i32 alt = static_cast<i32>(drag_gy) - 68;
    const i16 shadow_cx = static_cast<i16>(160 + std::clamp<i32>(alt / 5, 0, 12));
    size_t dragon_shadow_dark = 0U;
    for (i16 y = static_cast<i16>(drag_gy - 3); y <= static_cast<i16>(drag_gy + 3); y++) {
        for (i16 x = static_cast<i16>(shadow_cx - 12); x <= static_cast<i16>(shadow_cx + 12); x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (rgb_g(tc_fb[off]) < rgb_g(clean_backdrop[off]) &&
                rgb_r(tc_fb[off]) <= rgb_r(clean_backdrop[off])) {
                dragon_shadow_dark++;
            }
        }
    }
    assert(dragon_shadow_dark >= 20U);

    /* 3. Lightning Bolt beam path between Mage and Orc brightened */
    size_t bolt_bright = 0U;
    const i16 bolt_y_lo = static_cast<i16>(std::min(mage_y, orc_y) - 24);
    const i16 bolt_y_hi = static_cast<i16>(std::max(mage_y, orc_y) + 4);
    for (i16 y = bolt_y_lo; y <= bolt_y_hi; y++) {
        for (i16 x = 58; x <= 112; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (rgb_b(tc_fb[off]) > rgb_b(clean_backdrop[off]) + 40) {
                bolt_bright++;
            }
        }
    }
    assert(bolt_bright >= 15U);

    /* Frame 2: move all entities +35 px; vacated Frame 1 pixels must match clean_backdrop bit-for-bit */
    BattleFrameSnapshot snap2 = snap1;
    for (u8 i = 0U; i < snap2.count; i++) {
        snap2.cmds[i].screen_x = static_cast<i16>(snap2.cmds[i].screen_x + 35);
    }
    snap2.cmds[2].target_screen_x = static_cast<i16>(snap2.cmds[2].target_screen_x + 35);
    snap2.cmds[2].proj_frame      = 0xFFU; /* Turn off lightning in Frame 2 to verify vacated bolt path */

    h.renderer->entities().draw_battle(snap2, h.renderer->terrain3d());

    /* Vacated Mage area (x=34..46 around mage_y), vacated Dragon air body (x=140..162, y=42..68),
     * vacated Dragon altitude shadow (x=168..178 at drag_gy), and vacated bolt path (x=54..62). */
    for (i16 y = static_cast<i16>(mage_y - 16); y <= static_cast<i16>(mage_y + 3); y++) {
        for (i16 x = 34; x <= 46; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }
    for (i16 y = 42; y <= 68; y++) {
        for (i16 x = 140; x <= 162; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }
    for (i16 y = static_cast<i16>(drag_gy - 3); y <= static_cast<i16>(drag_gy + 3); y++) {
        for (i16 x = 168; x <= 178; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }
    for (i16 y = bolt_y_lo; y <= bolt_y_hi; y++) {
        for (i16 x = 54; x <= 62; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }

    /* Frame 3: empty snapshot restores entire viewport exact-pixel-for-pixel */
    BattleFrameSnapshot snap_empty{};
    h.renderer->entities().draw_battle(snap_empty, h.renderer->terrain3d());
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }

    /* Frame 4: invalid unit_type >= 42 or missing/out-of-range frame_idx leaves truecolor_back_fb()
     * untouched (zero orphan Pass-1 shadows). */
    BattleFrameSnapshot snap_invalid{};
    snap_invalid.count = 3U;
    snap_invalid.cmds[0] = make_draw_cmd(42U, 0U, 0U, 80, fighter_y, 0U, 0U);
    snap_invalid.cmds[1] = make_draw_cmd(0U, 0U, 19U, 110, fighter_y, 0U, 0U);
    snap_invalid.cmds[2] = make_draw_cmd(0U, 0U, 22U, 140, fighter_y, 0U, 1U);
    h.renderer->entities().draw_battle(snap_invalid, h.renderer->terrain3d());
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }

    std::printf("  PASS test_entity_renderer_sota_battle_no_ghosting\n");
}

void test_entity_renderer_season_fade_resilience()
{
    RealRenderHarness h;
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();

    const std::vector<u32> clean_backdrop(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);

    /* Fade hardware DAC palette & scale completely to black */
    std::array<u8, 768> zero_pal{};
    h.video->set_palette(zero_pal.data());
    h.video->set_fade_scale(0U);

    const i16 fighter_y = static_cast<i16>(h.renderer->entities().terrain_y(80) + 5);
    BattleFrameSnapshot snap{};
    snap.count = 2U;
    snap.cmds[0] = make_draw_cmd(0U, 2U, 0U, 80, fighter_y, 0U, 0U);
    snap.cmds[1] = make_draw_cmd(4U, 0U, 4U, 150, 72, 1U, 1U);

    h.hud->combat_msg_fb = h.video->scratch_fb();
    h.renderer->entities().draw_battle(snap, h.renderer->terrain3d());

    const u32 *tc_fb = h.video->truecolor_back_fb();
    size_t bright_fighter_px = 0U;
    for (i16 y = static_cast<i16>(fighter_y - 20); y <= fighter_y; y++) {
        for (i16 x = 70; x <= 90; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            const u32 c = tc_fb[off];
            if (c != clean_backdrop[off] &&
                (rgb_r(c) > 90U || rgb_g(c) > 90U || rgb_b(c) > 90U)) {
                bright_fighter_px++;
            }
        }
    }
    assert(bright_fighter_px >= 15U);

    size_t bright_dragon_px = 0U;
    for (i16 y = 42; y <= 78; y++) {
        for (i16 x = 125; x <= 175; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            const u32 c = tc_fb[off];
            if (c != clean_backdrop[off] &&
                (rgb_r(c) > 90U || rgb_g(c) > 90U || rgb_b(c) > 90U)) {
                bright_dragon_px++;
            }
        }
    }
    assert(bright_dragon_px >= 40U);

    std::printf("  PASS test_entity_renderer_season_fade_resilience\n");
}

void test_entity_renderer_classic_8bit_unchanged()
{
    RealRenderHarness h;
    h.render_terrain(false);
    h.renderer->entities().capture_view_backdrop();

    constexpr u32 kTcCanary = 0x0055AA33U;
    std::fill_n(h.video->truecolor_back_fb(), kScreenFbSize, kTcCanary);

    const std::vector<u8> clean_8bit(
        h.hud->combat_msg_fb,
        h.hud->combat_msg_fb + kScreenFbSize);

    const i16 fighter_y = static_cast<i16>(h.renderer->entities().terrain_y(80) + 5);
    BattleFrameSnapshot snap{};
    snap.count = 2U;
    snap.cmds[0] = make_draw_cmd(0U, 2U, 0U, 80, fighter_y, 0U, 0U);
    snap.cmds[1] = make_draw_cmd(4U, 0U, 4U, 150, 72, 1U, 1U);

    h.renderer->entities().draw_battle(snap, h.renderer->terrain3d());

    size_t fighter_8bit_px = 0U;
    for (i16 y = static_cast<i16>(fighter_y - 20); y <= fighter_y; y++) {
        for (i16 x = 70; x <= 90; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (h.hud->combat_msg_fb[off] != clean_8bit[off] &&
                h.hud->combat_msg_fb[off] != 0U) {
                fighter_8bit_px++;
            }
        }
    }
    assert(fighter_8bit_px >= 15U);

    for (size_t i = 0U; i < kScreenFbSize; i++) {
        assert(h.video->truecolor_back_fb()[i] == kTcCanary);
    }

    std::printf("  PASS test_entity_renderer_classic_8bit_unchanged\n");
}

void test_entity_renderer_fx_beams_phoenix_and_sparkle()
{
    RealRenderHarness h;
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();

    const std::vector<u32> clean_backdrop(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);
    h.hud->combat_msg_fb = h.video->scratch_fb();

    /* 1. Phoenix backlight + embers when live vs suppressed when Petrified/AlphaDeath */
    BattleFrameSnapshot snap_live{};
    snap_live.count = 1U;
    snap_live.cmds[0] = make_draw_cmd(37U, 0U, 4U, 80, 90, 0U, 1U);
    h.renderer->entities().draw_battle(snap_live, h.renderer->terrain3d());
    const std::vector<u32> phoenix_live_fb(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);

    BattleFrameSnapshot snap_stoned = snap_live;
    snap_stoned.cmds[0].status_flags = to_raw(EntStatus::Stoned);
    h.renderer->entities().draw_battle(snap_stoned, h.renderer->terrain3d());

    size_t stone_neutral_px = 0U;
    size_t live_warm_diff = 0U;
    for (i16 y = 55; y <= 95; y++) {
        for (i16 x = 52; x <= 108; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            const u32 st_c = h.video->truecolor_back_fb()[off];
            const u32 lv_c = phoenix_live_fb[off];
            if (st_c != clean_backdrop[off] &&
                std::abs(static_cast<int>(rgb_r(st_c)) - static_cast<int>(rgb_g(st_c))) <= 8 &&
                std::abs(static_cast<int>(rgb_b(st_c)) - static_cast<int>(rgb_g(st_c))) <= 12) {
                stone_neutral_px++;
            }
            if (rgb_r(lv_c) > rgb_b(lv_c) + 30 && st_c == clean_backdrop[off]) {
                live_warm_diff++;
            }
        }
    }
    assert(stone_neutral_px >= 60U);
    assert(live_warm_diff >= 20U); /* Live Phoenix emitted warm halo/particles where stoned stayed clean terrain */

    /* Dying Phoenix (AlphaDeath) */
    BattleFrameSnapshot snap_dying = snap_live;
    snap_dying.cmds[0].state = 2U;
    snap_dying.cmds[0].action_timer = 5U;
    h.renderer->entities().draw_battle(snap_dying, h.renderer->terrain3d());

    /* 2. All fx_id styles (10, 11, 12, 13, 16), Web Beam (spell 8), Fireball proj (spell 4),
     *    Archer arrow (spell 0), Dragon breath (spell 0), combat stars, heal_glow, clash_spark, hit_flash */
    const i16 gy = static_cast<i16>(h.renderer->entities().terrain_y(80) + 5);
    BattleFrameSnapshot snap_fx{};
    snap_fx.count = 7U;
    snap_fx.cmds[0] = make_draw_cmd(0U, 2U, 0U, 45, gy, 0U, 0U);
    snap_fx.cmds[0].fx_id = 10U; /* Fireball impact */
    snap_fx.cmds[0].hit_flash = 3U;
    snap_fx.cmds[0].heal_glow = 4U;

    snap_fx.cmds[1] = make_draw_cmd(7U, 0U, 0U, 75, gy, 1U, 0U);
    snap_fx.cmds[1].fx_id = 11U; /* Finger of Death / Disintegrate */
    snap_fx.cmds[1].fx_spell_id = 13U;
    snap_fx.cmds[1].status_flags = to_raw(EntStatus::Held);
    snap_fx.cmds[1].clash_spark = 2U;
    snap_fx.cmds[1].clash_x = 60;
    snap_fx.cmds[1].clash_y = static_cast<i16>(gy - 10);

    snap_fx.cmds[2] = make_draw_cmd(1U, 0U, 3U, 105, gy, 0U, 0U);
    snap_fx.cmds[2].fx_id = 12U; /* Sleep */
    snap_fx.cmds[2].spell_id = 8U; /* Web Beam + impact */
    snap_fx.cmds[2].proj_frame = 0xFAU;
    snap_fx.cmds[2].target_idx = 3U;
    snap_fx.cmds[2].target_screen_x = 155;
    snap_fx.cmds[2].target_screen_y = gy;
    snap_fx.cmds[2].target_anchor_y = 18;

    snap_fx.cmds[3] = make_draw_cmd(7U, 0U, 0U, 155, gy, 1U, 0U);
    snap_fx.cmds[3].fx_id = 13U; /* Web */
    snap_fx.cmds[3].fx_frame = 5U;
    snap_fx.cmds[3].state = 1U; /* Stunned combat stars */

    snap_fx.cmds[4] = make_draw_cmd(0U, 1U, 0U, 185, gy, 1U, 0U);
    snap_fx.cmds[4].fx_id = 16U; /* Hold Person */
    snap_fx.cmds[4].spell_id = 4U; /* Fireball projectile */
    snap_fx.cmds[4].proj_frame = 0U;
    snap_fx.cmds[4].proj_x = 170;
    snap_fx.cmds[4].proj_y = static_cast<u8>(gy - 12);

    snap_fx.cmds[5] = make_draw_cmd(5U, 0U, 0U, 200, gy, 1U, 0U);
    snap_fx.cmds[5].spell_id = 0U; /* Mundane Archer arrow */
    snap_fx.cmds[5].proj_frame = 0U;
    snap_fx.cmds[5].proj_x = 190;
    snap_fx.cmds[5].proj_y = static_cast<u8>(gy - 10);

    snap_fx.cmds[6] = make_draw_cmd(4U, 0U, 4U, 140, 68, 1U, 1U);
    snap_fx.cmds[6].spell_id = 0U; /* Red Dragon fire breath */
    snap_fx.cmds[6].proj_frame = 0U;
    snap_fx.cmds[6].proj_x = 115;
    snap_fx.cmds[6].proj_y = 65;

    h.renderer->entities().draw_battle(snap_fx, h.renderer->terrain3d());

    /* Verify Web Beam + impact & Disintegrate green glow modified truecolor_back_fb() */
    size_t web_or_fx_changed = 0U;
    for (i16 y = static_cast<i16>(gy - 25); y <= static_cast<i16>(gy + 4); y++) {
        for (i16 x = 40; x <= 205; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (h.video->truecolor_back_fb()[off] != clean_backdrop[off]) {
                web_or_fx_changed++;
            }
        }
    }
    assert(web_or_fx_changed > 400U);

    /* fx_id == 11U with fx_spell_id == 0U emits cyan-white fallback glow */
    BattleFrameSnapshot snap_fx11_fallback{};
    snap_fx11_fallback.count = 1U;
    snap_fx11_fallback.cmds[0] = make_draw_cmd(7U, 0U, 0U, 75, gy, 1U, 0U);
    h.renderer->entities().draw_battle(snap_fx11_fallback, h.renderer->terrain3d());
    const std::vector<u32> orc_no_fx(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);

    snap_fx11_fallback.cmds[0].fx_id = 11U;
    snap_fx11_fallback.cmds[0].fx_spell_id = 0U;
    h.renderer->entities().draw_battle(snap_fx11_fallback, h.renderer->terrain3d());
    size_t cyan_glow_px = 0U;
    for (i16 y = static_cast<i16>(gy - 20); y <= static_cast<i16>(gy + 2); y++) {
        for (i16 x = 62; x <= 88; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            const u32 c = h.video->truecolor_back_fb()[off];
            if (c != orc_no_fx[off] && rgb_b(c) > rgb_r(c)) {
                cyan_glow_px++;
            }
        }
    }
    assert(cyan_glow_px >= 10U);

    /* 3. draw_sparkle() SOTA golden halo + frame advancement (1..4 -> 0) and Classic fallback */
    BattleFrameSnapshot snap_sp{};
    snap_sp.sparkle_active = true;
    snap_sp.sparkle_x = 100;
    snap_sp.sparkle_y = 80;
    h.hud->sparkle_suppress = 1U;
    h.hud->sparkle_frame = 1U;

    h.renderer->entities().draw_battle(snap_sp, h.renderer->terrain3d());
    const std::vector<u32> pre_sparkle(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);
    h.renderer->entities().draw_sparkle(snap_sp);
    assert(h.hud->sparkle_frame == 2U);
    /* Warm golden halo around (106, 84) in truecolor_back_fb() */
    assert(rgb_r(h.video->truecolor_back_fb()[84U * 320U + 106U]) >
           rgb_r(pre_sparkle[84U * 320U + 106U]));
    h.renderer->entities().draw_sparkle(snap_sp);
    assert(h.hud->sparkle_frame == 3U);
    h.renderer->entities().draw_sparkle(snap_sp);
    assert(h.hud->sparkle_frame == 4U);
    h.renderer->entities().draw_sparkle(snap_sp);
    assert(h.hud->sparkle_frame == 0U);

    /* Classic draw_sparkle does not touch truecolor_back_fb() */
    h.render_terrain(false);
    h.renderer->entities().capture_view_backdrop();
    constexpr u32 kTcCanary = 0x0013579BU;
    std::fill_n(h.video->truecolor_back_fb(), kScreenFbSize, kTcCanary);
    h.hud->sparkle_suppress = 1U;
    h.hud->sparkle_frame = 1U;
    h.renderer->entities().draw_sparkle(snap_sp);
    assert(h.hud->sparkle_frame == 2U);
    for (size_t i = 0U; i < kScreenFbSize; i++) {
        assert(h.video->truecolor_back_fb()[i] == kTcCanary);
    }

    /* Even if sota_terrain_3d == 1U and tc_view_save_valid_ == true, supports_truecolor() == false
     * prevents draw_sparkle() from touching truecolor_back_fb(). */
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();
    h.video->set_truecolor_enabled(false);
    std::fill_n(h.video->truecolor_back_fb(), kScreenFbSize, kTcCanary);
    h.hud->sparkle_suppress = 1U;
    h.hud->sparkle_frame = 1U;
    h.renderer->entities().draw_sparkle(snap_sp);
    assert(h.hud->sparkle_frame == 2U);
    for (size_t i = 0U; i < kScreenFbSize; i++) {
        assert(h.video->truecolor_back_fb()[i] == kTcCanary);
    }

    std::printf("  PASS test_entity_renderer_fx_beams_phoenix_and_sparkle\n");
}

RgbaSprite make_synthetic_4frame_strip()
{
    RgbaSprite strip;
    strip.width  = 160U;
    strip.height = 32U;
    strip.pixels.assign(static_cast<size_t>(strip.width) * static_cast<size_t>(strip.height), 0U);

    const std::array<u32, 4> frame_colors = {
        0xFFDC2814U, /* frame 0: crimson red */
        0xFF28C83CU, /* frame 1: emerald green */
        0xFF2878F0U, /* frame 2: bright blue (triggers BlueWeapon glow) */
        0xFFEBE620U  /* frame 3: gold */
    };
    const std::array<u32, 4> marker_colors = {
        0xFF00FFFFU, /* frame 0 marker: cyan */
        0xFFFF8800U, /* frame 1 marker: orange */
        0xFFFF00FFU, /* frame 2 marker: magenta */
        0xFF88FF00U  /* frame 3 marker: lime */
    };

    for (u16 f = 0U; f < 4U; f++) {
        const u16 x_off = static_cast<u16>(f * 40U);
        const u32 body_col = (f == 2U) ? 0xFF2060A8U : frame_colors[f];
        for (u16 ly = 18U; ly <= 27U; ly++) {
            for (u16 lx = 15U; lx <= 24U; lx++) {
                strip.pixels[static_cast<size_t>(ly) * strip.width + x_off + lx] = body_col;
            }
        }
        if (f == 2U) {
            /* Bright blue blade edge (triggers BlueWeapon glow without 100-pixel whiteout) */
            for (u16 ly = 19U; ly <= 25U; ly++) {
                for (u16 lx = 23U; lx <= 24U; lx++) {
                    strip.pixels[static_cast<size_t>(ly) * strip.width + x_off + lx] = frame_colors[2];
                }
            }
        }
        /* Asymmetric marker pixel at cell (5, 22) */
        strip.pixels[22U * strip.width + x_off + 5U] = marker_colors[f];
    }
    return strip;
}

bool write_rle_bgra_tga(const std::filesystem::path &path, const RgbaSprite &spr)
{
    std::vector<u8> out;
    out.reserve(18U + spr.pixels.size() * 5U);
    out.push_back(0U); /* id length */
    out.push_back(0U); /* color map type */
    out.push_back(10U); /* RLE true-color */
    for (int i = 0; i < 5; i++) {
        out.push_back(0U);
    }
    out.push_back(0U); out.push_back(0U); /* x_origin */
    out.push_back(0U); out.push_back(0U); /* y_origin */
    out.push_back(static_cast<u8>(spr.width & 0xFFU));
    out.push_back(static_cast<u8>((spr.width >> 8) & 0xFFU));
    out.push_back(static_cast<u8>(spr.height & 0xFFU));
    out.push_back(static_cast<u8>((spr.height >> 8) & 0xFFU));
    out.push_back(32U);   /* 32-bit BGRA */
    out.push_back(0x28U); /* top-down, 8 alpha bits */

    const size_t total = spr.pixels.size();
    size_t idx = 0U;
    while (idx < total) {
        const size_t row_end = std::min(total, ((idx / spr.width) + 1U) * spr.width);
        const u32 argb = spr.pixels[idx];
        size_t run = 1U;
        while (idx + run < row_end && run < 128U && spr.pixels[idx + run] == argb) {
            run++;
        }
        out.push_back(static_cast<u8>(0x80U | (run - 1U)));
        out.push_back(static_cast<u8>(argb & 0xFFU));
        out.push_back(static_cast<u8>((argb >> 8) & 0xFFU));
        out.push_back(static_cast<u8>((argb >> 16) & 0xFFU));
        out.push_back(static_cast<u8>((argb >> 24) & 0xFFU));
        idx += run;
    }

    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) {
        return false;
    }
    ofs.write(reinterpret_cast<const char *>(out.data()), static_cast<std::streamsize>(out.size()));
    return ofs.good();
}

void test_rgba_unit_sprite_flip_clip_lighting_and_status()
{
    FxTestCtx ctx;
    const RgbaSprite strip = make_synthetic_4frame_strip();
    const u32 bg = pack_rgb(40U, 160U, 80U);

    /* 1. Frame selection (frame 2 = blue block + magenta marker at cell (5, 22))
     *    Anchor is (cell_w / 2, cell_h - 4) = (20, 28).
     *    Drawing at (100, 100): cell (20, 23) -> (100, 95); cell (5, 22) -> (85, 94). */
    fill_fb(ctx.fb, bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 2U, 4U, false,
                                    100, 100, 255U, 256U, UnitStatusTone::None, 0U,
                                    UnitGlowRule::None, false);
    const u32 f2_center = pixel_at(ctx.fb, 100, 95);
    assert(rgb_b(f2_center) > rgb_r(f2_center) + 100);
    assert(rgb_b(f2_center) > rgb_g(f2_center) + 60);
    const u32 f2_marker = pixel_at(ctx.fb, 85, 94);
    assert(rgb_r(f2_marker) > 150U && rgb_b(f2_marker) > 150U && rgb_g(f2_marker) < 60U);
    assert(pixel_at(ctx.fb, 115, 94) == bg);

    /* 2. Horizontal mirroring (flip_x == true) mirrors marker cleanly around dst_ax=100 */
    fill_fb(ctx.fb, bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 2U, 4U, true,
                                    100, 100, 255U, 256U, UnitStatusTone::None, 0U,
                                    UnitGlowRule::None, false);
    const u32 flipped_marker = pixel_at(ctx.fb, 115, 94);
    assert(rgb_r(flipped_marker) > 150U && rgb_b(flipped_marker) > 150U && rgb_g(flipped_marker) < 60U);
    assert(pixel_at(ctx.fb, 85, 94) == bg);
    /* Top-left screen edge of flipped 10x10 block at (96, 90) receives warm sun-rim vs interior (100, 95) */
    const u32 flipped_edge     = pixel_at(ctx.fb, 96, 90);
    const u32 flipped_interior = pixel_at(ctx.fb, 100, 95);
    assert(rgb_r(flipped_edge) > rgb_r(flipped_interior));
    assert(rgb_g(flipped_edge) > rgb_g(flipped_interior));

    /* 3. Sun visibility + top-left warm sun-rim */
    fill_fb(ctx.fb, bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 0U, 4U, false,
                                    100, 100, 255U, 256U, UnitStatusTone::None, 0U,
                                    UnitGlowRule::None, false);
    const u32 lit_int  = pixel_at(ctx.fb, 100, 95);
    const u32 lit_edge = pixel_at(ctx.fb, 95, 90);

    fill_fb(ctx.fb, bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 0U, 4U, false,
                                    100, 100, 80U, 256U, UnitStatusTone::None, 0U,
                                    UnitGlowRule::None, false);
    const u32 shade_int = pixel_at(ctx.fb, 100, 95);
    assert(rgb_r(lit_int) > rgb_r(shade_int));
    assert(rgb_r(lit_edge) > rgb_r(lit_int));
    assert(rgb_g(lit_edge) > rgb_g(lit_int));

    /* 4. Hit flash shifts sprite toward warm red (255, 70, 50) */
    fill_fb(ctx.fb, bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 1U, 4U, false,
                                    100, 100, 200U, 256U, UnitStatusTone::None, 3U,
                                    UnitGlowRule::None, false);
    const u32 flash_px = pixel_at(ctx.fb, 100, 95);
    assert(rgb_r(flash_px) > 120U);
    assert(rgb_r(flash_px) > rgb_b(flash_px) + 50);

    /* 5. Petrified converts colored sprite to carved limestone AND suppresses Pass-2 glow */
    const u32 neutral_bg = pack_rgb(30U, 40U, 50U);
    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 2U, 4U, false,
                                    100, 100, 255U, 256U, UnitStatusTone::Petrified, 0U,
                                    UnitGlowRule::BlueWeapon, true);
    const u32 stone_int  = pixel_at(ctx.fb, 100, 95);
    const u32 stone_edge = pixel_at(ctx.fb, 95, 90);
    assert(std::abs(static_cast<int>(rgb_r(stone_int)) - static_cast<int>(rgb_g(stone_int))) <= 4);
    assert(std::abs(static_cast<int>(rgb_r(stone_edge)) - static_cast<int>(rgb_g(stone_edge))) <= 4);
    assert(rgb_r(stone_edge) > rgb_r(stone_int));
    assert(pixel_at(ctx.fb, 107, 95) == neutral_bg);

    /* 6. AlphaDeath blends smoothly and suppresses Pass-2 glow; alpha_256 = 180 suppresses glow;
     *    alpha_256 = 256 with BlueWeapon emits blue halo onto neighbor pixels. */
    fill_fb(ctx.fb, bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 0U, 4U, false,
                                    100, 100, 220U, 128U, UnitStatusTone::AlphaDeath, 0U,
                                    UnitGlowRule::BlueWeapon, true);
    const u32 death_px = pixel_at(ctx.fb, 100, 95);
    assert(rgb_r(death_px) > 90U && rgb_r(death_px) < 170U);
    assert(rgb_g(death_px) > 80U && rgb_g(death_px) < 130U);

    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 2U, 4U, false,
                                    100, 100, 255U, 128U, UnitStatusTone::AlphaDeath, 0U,
                                    UnitGlowRule::BlueWeapon, true);
    assert(pixel_at(ctx.fb, 107, 95) == neutral_bg);

    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 2U, 4U, false,
                                    100, 100, 255U, 180U, UnitStatusTone::None, 0U,
                                    UnitGlowRule::BlueWeapon, true);
    assert(pixel_at(ctx.fb, 107, 95) == neutral_bg);

    fill_fb(ctx.fb, neutral_bg);
    ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip, 2U, 4U, false,
                                    100, 100, 255U, 256U, UnitStatusTone::None, 0U,
                                    UnitGlowRule::BlueWeapon, true);
    const u32 glow_nbr = pixel_at(ctx.fb, 107, 95);
    assert(rgb_b(glow_nbr) > 50U);
    assert(rgb_b(glow_nbr) - 50 > rgb_r(glow_nbr) - 30);

    /* 7. Strict viewport clipping to (12, 7)..(222, 150) on both flip_x=false and flip_x=true */
    const u32 sentinel = 0x00123456U;
    fill_fb(ctx.fb, sentinel);
    const std::array<std::pair<i16, i16>, 8> edge_pts = {{
        { 5, 2 }, { 228, 2 }, { 5, 155 }, { 228, 155 },
        { 12, 7 }, { 222, 150 }, { -5, 80 }, { 240, 80 }
    }};
    for (size_t i = 0U; i < edge_pts.size(); i++) {
        const bool flip = (i & 1U) != 0U;
        ctx.comp->blit_rgba_unit_sprite(ctx.fb.data(), ctx.vp, strip,
                                        static_cast<u8>(i & 3U), 4U, flip,
                                        edge_pts[i].first, edge_pts[i].second,
                                        255U, 256U, UnitStatusTone::None, 0U,
                                        UnitGlowRule::BlueWeapon, true);
    }
    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
            if (!inside) {
                assert(pixel_at(ctx.fb, x, y) == sentinel);
            }
        }
    }

    std::printf("  PASS test_rgba_unit_sprite_flip_clip_lighting_and_status\n");
}

void test_ability_vfx_and_buff_overlays()
{
    FxTestCtx ctx;
    const u32 bg = pack_rgb(48U, 48U, 48U);

    const std::array<AbilityVfxKind, 25> all_vfx = {{
        AbilityVfxKind::FrostNova,
        AbilityVfxKind::RadiantSmite,
        AbilityVfxKind::SanctuaryDome,
        AbilityVfxKind::ChainFork,
        AbilityVfxKind::SmokePuff,
        AbilityVfxKind::MultiArrows,
        AbilityVfxKind::StarfallArrows,
        AbilityVfxKind::Shockwave,
        AbilityVfxKind::RicochetArc,
        AbilityVfxKind::WingGust,
        AbilityVfxKind::FireCone,
        AbilityVfxKind::DarkRift,
        AbilityVfxKind::VoidNova,
        AbilityVfxKind::RegenPulse,
        AbilityVfxKind::ShieldBashArc,
        AbilityVfxKind::WhirlwindArc,
        AbilityVfxKind::RageTrail,
        AbilityVfxKind::AcidSplash,
        AbilityVfxKind::SonicRing,
        AbilityVfxKind::TongueWhip,
        AbilityVfxKind::RootTendrils,
        AbilityVfxKind::SoulChillSlash,
        AbilityVfxKind::LightningCone,
        AbilityVfxKind::SolarNova,
        AbilityVfxKind::ShadowLance
    }};

    for (AbilityVfxKind kind : all_vfx) {
        fill_fb(ctx.fb, bg);
        BattleEntityDrawCmd cmd{};
        cmd.unit_type         = (kind == AbilityVfxKind::SmokePuff) ? 3U : 0U;
        cmd.screen_x          = 95;
        cmd.screen_y          = 90;
        cmd.facing            = 0U;
        cmd.ability_vfx       = static_cast<u8>(kind);
        cmd.ability_vfx_timer = 5U;
        cmd.ability_vfx_count = 3U;
        cmd.ability_vfx_x[0]  = 125; cmd.ability_vfx_y[0] = 90;
        cmd.ability_vfx_x[1]  = 75;  cmd.ability_vfx_y[1] = 92;
        cmd.ability_vfx_x[2]  = 112; cmd.ability_vfx_y[2] = 84;

        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, cmd, 7U);

        size_t inside_changed = 0U;
        for (i16 y = 0; y < 200; y++) {
            for (i16 x = 0; x < 320; x++) {
                const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
                if (pixel_at(ctx.fb, x, y) != bg) {
                    assert(inside);
                    inside_changed++;
                }
            }
        }
        assert(inside_changed >= 8U);
    }

    /* LightningCone originates from Blue Dragon snout (+16,-12 facing right; -16,-12 facing left) */
    {
        BattleEntityDrawCmd lcmd{};
        lcmd.unit_type         = 31U;
        lcmd.screen_x          = 100;
        lcmd.screen_y          = 90;
        lcmd.ability_vfx       = static_cast<u8>(AbilityVfxKind::LightningCone);
        lcmd.ability_vfx_timer = 6U;
        lcmd.ability_vfx_count = 1U;
        lcmd.ability_vfx_x[0]  = 100;
        lcmd.ability_vfx_y[0]  = 90;

        fill_fb(ctx.fb, bg);
        lcmd.facing = 0U;
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, lcmd, 3U);
        const u32 right_snout = pixel_at(ctx.fb, 116, 78);
        assert(rgb_b(right_snout) > rgb_b(bg) + 30U);

        fill_fb(ctx.fb, bg);
        lcmd.facing = 1U;
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, lcmd, 3U);
        const u32 left_snout = pixel_at(ctx.fb, 84, 78);
        assert(rgb_b(left_snout) > rgb_b(bg) + 30U);
    }

    /* TongueWhip draws elastic crimson-pink beam from toad mouth to target + impact splash */
    {
        BattleEntityDrawCmd tcmd{};
        tcmd.unit_type         = 20U;
        tcmd.screen_x          = 80;
        tcmd.screen_y          = 90;
        tcmd.facing            = 0U;
        tcmd.ability_vfx       = static_cast<u8>(AbilityVfxKind::TongueWhip);
        tcmd.ability_vfx_timer = 5U;
        tcmd.ability_vfx_count = 1U;
        tcmd.ability_vfx_x[0]  = 120;
        tcmd.ability_vfx_y[0]  = 90;

        fill_fb(ctx.fb, bg);
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, tcmd, 4U);
        size_t beam_red_px = 0U;
        for (i16 y = 80; y <= 86; y++) {
            for (i16 x = 92; x <= 112; x++) {
                const u32 c = pixel_at(ctx.fb, x, y);
                if (c != bg && rgb_r(c) > rgb_g(c) + 40U) {
                    beam_red_px++;
                }
            }
        }
        assert(beam_red_px >= 10U);
    }

    const std::array<u8, 7> buff_cases = {{
        to_raw(BuffFlag::Braced),
        to_raw(BuffFlag::Sanctuary),
        to_raw(BuffFlag::Chilled),
        to_raw(BuffFlag::Rooted),
        to_raw(BuffFlag::Poisoned),
        to_raw(BuffFlag::Reviving),
        static_cast<u8>(to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Chilled) | to_raw(BuffFlag::Poisoned))
    }};

    for (u8 bflags : buff_cases) {
        fill_fb(ctx.fb, bg);
        BattleEntityDrawCmd cmd{};
        cmd.unit_type  = 10U;
        cmd.screen_x   = 110;
        cmd.screen_y   = 96;
        cmd.buff_flags = bflags;
        ctx.comp->draw_buff_overlay(ctx.fb.data(), ctx.vp, cmd, 5U);

        size_t inside_changed = 0U;
        for (i16 y = 0; y < 200; y++) {
            for (i16 x = 0; x < 320; x++) {
                const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
                if (pixel_at(ctx.fb, x, y) != bg) {
                    assert(inside);
                    inside_changed++;
                }
            }
        }
        assert(inside_changed >= 6U);
    }

    /* Extreme edge coordinates: zero out-of-bounds writes outside (12, 7)..(222, 150) */
    const u32 sentinel = 0x00123456U;
    fill_fb(ctx.fb, sentinel);
    const std::array<std::pair<i16, i16>, 6> extreme_pts = {{
        { -10, 5 }, { 5, 2 }, { 228, 2 }, { 5, 155 }, { 228, 155 }, { 240, 160 }
    }};
    for (size_t e = 0U; e < extreme_pts.size(); e++) {
        for (AbilityVfxKind kind : all_vfx) {
            BattleEntityDrawCmd cmd{};
            cmd.screen_x          = extreme_pts[e].first;
            cmd.screen_y          = extreme_pts[e].second;
            cmd.facing            = static_cast<u8>(e & 1U);
            cmd.ability_vfx       = static_cast<u8>(kind);
            cmd.ability_vfx_timer = static_cast<u8>(1U + (e % 6U));
            cmd.ability_vfx_count = 3U;
            cmd.ability_vfx_x[0]  = static_cast<i16>(extreme_pts[e].first + 18);
            cmd.ability_vfx_y[0]  = extreme_pts[e].second;
            cmd.ability_vfx_x[1]  = static_cast<i16>(extreme_pts[e].first - 18);
            cmd.ability_vfx_y[1]  = static_cast<i16>(extreme_pts[e].second + 10);
            cmd.ability_vfx_x[2]  = extreme_pts[e].first;
            cmd.ability_vfx_y[2]  = static_cast<i16>(extreme_pts[e].second - 15);
            cmd.buff_flags        = static_cast<u8>(to_raw(BuffFlag::Braced) |
                                                    to_raw(BuffFlag::Sanctuary) |
                                                    to_raw(BuffFlag::Chilled) |
                                                    to_raw(BuffFlag::Rooted) |
                                                    to_raw(BuffFlag::Poisoned));
            ctx.comp->draw_buff_overlay(ctx.fb.data(), ctx.vp, cmd, static_cast<u32>(e));
            ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, cmd, static_cast<u32>(e));
        }
    }
    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
            if (!inside) {
                assert(pixel_at(ctx.fb, x, y) == sentinel);
            }
        }
    }

    std::printf("  PASS test_ability_vfx_and_buff_overlays\n");
}

void test_entity_renderer_ability_strip_and_missing_fallback()
{
    static_assert(AssetStore::kAbilityStripCount == 56U, "Expected 56 ability strip slots (0..55)");
    /* 1. Missing ANM01.TGA: get_ability_strip(1) returns nullptr and draw_battle_sota
     *    falls back cleanly to the exact 8-bit base Fighter sprite. */
    {
        RealRenderHarness h_missing("original");
        assert(h_missing.assets->get_ability_strip(1U) == nullptr);
        assert(h_missing.assets->get_ability_strip(1U) == nullptr);
        assert(h_missing.assets->get_ability_strip(55U) == nullptr);
        assert(h_missing.assets->get_ability_strip(56U) == nullptr);
        assert(h_missing.assets->get_ability_strip(255U) == nullptr);

        h_missing.render_terrain(true);
        h_missing.renderer->entities().capture_view_backdrop();
        h_missing.hud->combat_msg_fb = h_missing.video->scratch_fb();

        const i16 fighter_y = static_cast<i16>(h_missing.renderer->entities().terrain_y(80) + 5);
        BattleFrameSnapshot snap_base{};
        snap_base.count   = 1U;
        snap_base.cmds[0] = make_draw_cmd(0U, 1U, 0U, 80, fighter_y, 0U, 0U);
        h_missing.renderer->entities().draw_battle(snap_base, h_missing.renderer->terrain3d());
        const std::vector<u32> fb_base(
            h_missing.video->truecolor_back_fb(),
            h_missing.video->truecolor_back_fb() + kScreenFbSize);

        BattleFrameSnapshot snap_fallback = snap_base;
        snap_fallback.cmds[0].ability_id    = 1U;
        snap_fallback.cmds[0].ability_frame = 2U;
        h_missing.renderer->entities().draw_battle(snap_fallback, h_missing.renderer->terrain3d());

        for (size_t i = 0U; i < kScreenFbSize; i++) {
            assert(h_missing.video->truecolor_back_fb()[i] == fb_base[i]);
        }
    }

    /* 2. Present ANIM/ANM01.TGA: AssetStore loads lazily, EntityRenderer composites
     *    RGBA frame + Pass-1 shadow + ShieldBashArc VFX + Braced overlay cleanly. */
    namespace fs = std::filesystem;
    const fs::path stage_dir = "/tmp/stronghold_task3_anim_test";
    std::error_code ec;
    fs::remove_all(stage_dir, ec);
    fs::create_directories(stage_dir / "ANIM", ec);
    assert(!ec);
    fs::create_symlink(fs::absolute("original/STRONG.DAT"), stage_dir / "STRONG.DAT", ec);
    assert(!ec);

    const RgbaSprite synthetic = make_synthetic_4frame_strip();
    assert(write_rle_bgra_tga(stage_dir / "ANIM" / "ANM01.TGA", synthetic));
    assert(write_rle_bgra_tga(stage_dir / "ANIM" / "ANM55.TGA", synthetic));

    {
        RealRenderHarness h_present(stage_dir.c_str());
        const RgbaSprite *strip = h_present.assets->get_ability_strip(1U);
        assert(strip != nullptr);
        assert(strip->width == 160U && strip->height == 32U);
        const RgbaSprite *strip55 = h_present.assets->get_ability_strip(55U);
        assert(strip55 != nullptr);
        assert(strip55->width == 160U && strip55->height == 32U);
        assert(h_present.assets->get_ability_strip(27U) == nullptr);
        assert(h_present.assets->get_ability_strip(28U) == nullptr);
        assert(h_present.assets->get_ability_strip(54U) == nullptr);
        assert(h_present.assets->get_ability_strip(0U) == nullptr);
        assert(h_present.assets->get_ability_strip(56U) == nullptr);

        h_present.render_terrain(true);
        h_present.renderer->entities().capture_view_backdrop();
        h_present.hud->combat_msg_fb = h_present.video->scratch_fb();

        const std::vector<u32> clean_backdrop(
            h_present.video->truecolor_back_fb(),
            h_present.video->truecolor_back_fb() + kScreenFbSize);
        std::vector<u8> expected_8bit(kScreenFbSize, kTrueColorSentinel);
        RectBuf wall_clip = { 12, 7, 222, 150, expected_8bit.data() };
        h_present.renderer->terrain3d().draw_front_walls(&wall_clip);

        const i16 fighter_y = static_cast<i16>(h_present.renderer->entities().terrain_y(80) + 5);
        BattleFrameSnapshot snap_rgba{};
        snap_rgba.count = 1U;
        snap_rgba.cmds[0] = make_draw_cmd(0U, 1U, 0U, 80, fighter_y, 0U, 0U);
        snap_rgba.cmds[0].ability_id        = 1U;
        snap_rgba.cmds[0].ability_frame     = 2U; /* blue 10x10 block */
        snap_rgba.cmds[0].buff_flags        = to_raw(BuffFlag::Braced);
        snap_rgba.cmds[0].ability_vfx       = static_cast<u8>(AbilityVfxKind::ShieldBashArc);
        snap_rgba.cmds[0].ability_vfx_timer = 5U;
        snap_rgba.cmds[0].ability_vfx_count = 1U;
        snap_rgba.cmds[0].ability_vfx_x[0]  = 115;
        snap_rgba.cmds[0].ability_vfx_y[0]  = fighter_y;

        h_present.renderer->entities().draw_battle(snap_rgba, h_present.renderer->terrain3d());

        for (i16 y = 7; y <= 150; y++) {
            for (i16 x = 12; x <= 222; x++) {
                const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
                assert(h_present.hud->combat_msg_fb[off] == expected_8bit[off]);
            }
        }

        const u32 *tc_fb = h_present.video->truecolor_back_fb();
        /* Frame 2 blue pixels rendered around (80, fighter_y - 5) */
        size_t blue_sprite_px = 0U;
        for (i16 y = static_cast<i16>(fighter_y - 10); y <= static_cast<i16>(fighter_y - 1); y++) {
            for (i16 x = 75; x <= 84; x++) {
                const u32 c = tc_fb[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)];
                if (rgb_b(c) > rgb_r(c) + 80) {
                    blue_sprite_px++;
                }
            }
        }
        assert(blue_sprite_px >= 40U);

        /* Pass-1 shadow darkened pixels below feet */
        size_t shadow_px = 0U;
        for (i16 x = 74; x <= 86; x++) {
            const size_t off = static_cast<size_t>(fighter_y + 2) * 320U + static_cast<size_t>(x);
            if (rgb_g(tc_fb[off]) < rgb_g(clean_backdrop[off])) {
                shadow_px++;
            }
        }
        assert(shadow_px >= 3U);

        /* ShieldBashArc VFX brightened near target (115, fighter_y - 8) */
        size_t vfx_bright_px = 0U;
        for (i16 y = static_cast<i16>(fighter_y - 18); y <= static_cast<i16>(fighter_y); y++) {
            for (i16 x = 105; x <= 125; x++) {
                const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
                if (rgb_r(tc_fb[off]) > rgb_r(clean_backdrop[off]) + 20) {
                    vfx_bright_px++;
                }
            }
        }
        assert(vfx_bright_px >= 10U);

        /* Left-facing (facing = 1 -> flip_x = true) renders cleanly */
        snap_rgba.cmds[0].facing = 1U;
        h_present.renderer->entities().draw_battle(snap_rgba, h_present.renderer->terrain3d());
        const size_t flipped_marker_off = static_cast<size_t>(fighter_y - 6) * 320U + 95U;
        assert(tc_fb[flipped_marker_off] != clean_backdrop[flipped_marker_off]);
    }

    fs::remove_all(stage_dir, ec);
    std::printf("  PASS test_entity_renderer_ability_strip_and_missing_fallback\n");
}

void test_all_55_tga_strips_valid()
{
    HostFileSystem fs;
    fs.set_root(".");
    HostVideo video;
    TestFatalHandler fatal;
    AssetStore assets(video, fs, fatal);

    for (u8 aid = 1U; aid <= 55U; aid++) {
        const RgbaSprite *strip = assets.get_ability_strip(aid);
        assert(strip != nullptr);
        assert(!strip->empty());
        assert((strip->width % 4U) == 0U);
        assert(strip->width >= 120U);
        assert(strip->height >= 28U);
        const u16 cell_w = static_cast<u16>(strip->width / 4U);
        for (u8 f = 0U; f < 4U; f++) {
            size_t opaque_count = 0U;
            for (u16 y = 0U; y < strip->height; y++) {
                for (u16 lx = 0U; lx < cell_w; lx++) {
                    const u16 sx = static_cast<u16>(static_cast<u16>(f) * cell_w + lx);
                    const u32 px = strip->pixels[static_cast<size_t>(y) * strip->width + sx];
                    const u8 a = static_cast<u8>((px >> 24) & 0xFFU);
                    if (a == 255U) {
                        opaque_count++;
                        const u8 r = static_cast<u8>((px >> 16) & 0xFFU);
                        const u8 g = static_cast<u8>((px >> 8)  & 0xFFU);
                        const u8 b = static_cast<u8>(px & 0xFFU);
                        /* Zero raw chroma-key green or chroma-key magenta leaks */
                        assert(!(g > 220U && r < 40U && b < 40U));
                        assert(!(r > 220U && b > 220U && g < 40U));
                    }
                }
            }
            assert(opaque_count >= 20U);
        }
    }
    std::printf("  PASS test_all_55_tga_strips_valid\n");
}

void test_battle_vfx_pool_physics_shadows_decals_and_clipping()
{
    static_assert(BattleVfxPool::kMaxParticles == 128U, "Expected 128 particle cap");
    static_assert(BattleVfxPool::kMaxDecals == 24U, "Expected 24 decal cap");

    BattleVfxPool pool;
    const RectBuf vp{ 12, 7, 222, 150, nullptr };
    std::vector<u32> fb(kScreenFbSize, 0U);
    std::array<u8, 211> sun_full{};
    sun_full.fill(255U);
    std::array<u8, 211> sun_zero{};
    sun_zero.fill(0U);

    assert(pool.active_particle_count() == 0U);
    assert(pool.active_decal_count() == 0U);

    /* 1. Out-of-range / None ability bursts are strict no-ops */
    pool.spawn_ability_burst(AbilityVfxKind::None, 80, 80, 100, 80, 100, 1U);
    pool.spawn_ability_burst(static_cast<AbilityVfxKind>(26U), 80, 80, 100, 80, 100, 2U);
    pool.spawn_ability_burst(static_cast<AbilityVfxKind>(255U), 80, 80, 100, 80, 100, 3U);
    assert(pool.active_particle_count() == 0U);
    assert(pool.active_decal_count() == 0U);

    /* 2. Clash & hit sparks populate particles without decals */
    pool.spawn_clash_sparks(100, 84, 100, 0x112233U);
    const size_t after_clash = pool.active_particle_count();
    assert(after_clash >= 4U && after_clash <= 6U);
    assert(pool.active_decal_count() == 0U);

    pool.spawn_hit_sparks(120, 84, 100, 0U, 0x445566U);
    assert(pool.active_particle_count() > after_clash);
    assert(pool.active_decal_count() == 0U);

    /* 3. Particle shadow projection: strictly near (x + shadow_dx, ground_y), sun-modulated, fades above alt > 48 */
    const u32 grass = pack_rgb(80U, 140U, 60U);
    pool.clear();
    pool.spawn_clash_sparks(100, 84, 100, 0xAABBCCU);
    fill_fb(fb, grass);
    pool.draw_particle_shadows(fb.data(), vp, sun_full.data());

    size_t near_dark = 0U;
    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const u32 c = pixel_at(fb, x, y);
            if (c != grass) {
                /* Must be strictly inside viewport and at ground_y = 100 near x + (16 >> 2) = 104 */
                assert(x >= 96 && x <= 114 && y == 100);
                assert(rgb_g(c) < rgb_g(grass));
                near_dark++;
            }
        }
    }
    assert(near_dark >= 1U);

    /* Sun visibility modulation: sun_zero casts zero extra shadow */
    fill_fb(fb, grass);
    pool.draw_particle_shadows(fb.data(), vp, sun_zero.data());
    for (i16 x = 96; x <= 114; x++) {
        assert(pixel_at(fb, x, 100) == grass);
    }

    /* High altitude (alt = 70 > 48) casts zero shadow */
    pool.clear();
    pool.spawn_clash_sparks(100, 30, 100, 0xDDEEFFU);
    fill_fb(fb, grass);
    pool.draw_particle_shadows(fb.data(), vp, sun_full.data());
    for (size_t i = 0U; i < kScreenFbSize; i++) {
        assert(fb[i] == grass);
    }

    /* 4. Elemental ability bursts populate both particles and distinct irregular ground decals */
    const std::array<AbilityVfxKind, 5> decal_kinds = {{
        AbilityVfxKind::FireCone,
        AbilityVfxKind::FrostNova,
        AbilityVfxKind::AcidSplash,
        AbilityVfxKind::Shockwave,
        AbilityVfxKind::VoidNova
    }};
    std::array<std::vector<u32>, 5> decal_renders{};
    for (size_t k = 0U; k < decal_kinds.size(); k++) {
        pool.clear();
        pool.spawn_ability_burst(decal_kinds[k], 80, 90, 110, 94, 110, 0x1000U + static_cast<u32>(k * 97U));
        assert(pool.active_particle_count() >= 5U);
        assert(pool.active_decal_count() == 1U);

        fill_fb(fb, grass);
        pool.draw_decals(fb.data(), vp);
        size_t decal_px = 0U;
        for (i16 y = 7; y <= 150; y++) {
            for (i16 x = 12; x <= 222; x++) {
                if (pixel_at(fb, x, y) != grass) {
                    decal_px++;
                }
            }
        }
        assert(decal_px >= 6U);
        decal_renders[k] = fb;
    }
    for (size_t a = 0U; a < decal_kinds.size(); a++) {
        for (size_t b = a + 1U; b < decal_kinds.size(); b++) {
            assert(decal_renders[a] != decal_renders[b]);
        }
    }

    /* Seed variation produces distinct decal geometry for the same kind */
    pool.clear();
    pool.spawn_ability_burst(AbilityVfxKind::Shockwave, 80, 90, 110, 94, 110, 0x111111U);
    fill_fb(fb, grass);
    pool.draw_decals(fb.data(), vp);
    const std::vector<u32> crack_seed_a = fb;

    pool.clear();
    pool.spawn_ability_burst(AbilityVfxKind::Shockwave, 80, 90, 110, 94, 110, 0x998877U);
    fill_fb(fb, grass);
    pool.draw_decals(fb.data(), vp);
    assert(fb != crack_seed_a);

    /* Non-decal ability bursts emit particles without decals */
    const std::array<AbilityVfxKind, 5> non_decal_kinds = {{
        AbilityVfxKind::ShieldBashArc,
        AbilityVfxKind::MultiArrows,
        AbilityVfxKind::WingGust,
        AbilityVfxKind::SonicRing,
        AbilityVfxKind::LightningCone
    }};
    for (size_t k = 0U; k < non_decal_kinds.size(); k++) {
        pool.clear();
        pool.spawn_ability_burst(non_decal_kinds[k], 80, 90, 115, 92, 110, 0x2000U + static_cast<u32>(k * 31U));
        assert(pool.active_particle_count() >= 4U);
        assert(pool.active_decal_count() == 0U);
    }

    /* 5. Gravity advances particle Y downward over step(), and eventually expires everything to 0 */
    pool.clear();
    pool.spawn_ability_burst(AbilityVfxKind::AcidSplash, 90, 75, 110, 75, 130, 0x555555U);
    const u32 bg = pack_rgb(20U, 20U, 24U);
    auto particle_mean_y = [&]() -> i32 {
        fill_fb(fb, bg);
        pool.draw_particles(fb.data(), vp);
        i64 sum_y = 0;
        i64 cnt   = 0;
        for (i16 y = 7; y <= 150; y++) {
            for (i16 x = 12; x <= 222; x++) {
                if (pixel_at(fb, x, y) != bg) {
                    sum_y += y;
                    cnt++;
                }
            }
        }
        assert(cnt > 0);
        return static_cast<i32>(sum_y / cnt);
    };
    const i32 mean_y0 = particle_mean_y();
    for (int t = 0; t < 4; t++) {
        pool.step();
    }
    const i32 mean_y4 = particle_mean_y();
    assert(mean_y4 > mean_y0);

    for (int t = 0; t < 64; t++) {
        pool.step();
    }
    assert(pool.active_particle_count() == 0U);
    assert(pool.active_decal_count() == 0U);

    /* 6. clear() immediately zeroes both counts */
    pool.spawn_ability_burst(AbilityVfxKind::FireCone, 80, 90, 110, 92, 110, 0x777U);
    assert(pool.active_particle_count() > 0U);
    assert(pool.active_decal_count() > 0U);
    pool.clear();
    assert(pool.active_particle_count() == 0U);
    assert(pool.active_decal_count() == 0U);

    /* 7. Strict viewport clipping across all 6 extreme edge coordinates (initial + stepped) */
    const u32 sentinel = 0x00123456U;
    fill_fb(fb, sentinel);
    const std::array<std::pair<i16, i16>, 6> extreme_pts = {{
        { -20, -10 }, { 12, 7 }, { 222, 7 }, { 12, 150 }, { 222, 150 }, { 315, 195 }
    }};
    for (size_t e = 0U; e < extreme_pts.size(); e++) {
        const i16 ex = extreme_pts[e].first;
        const i16 ey = extreme_pts[e].second;
        pool.clear();
        pool.spawn_clash_sparks(ex, ey, static_cast<i16>(ey + 12), 0x33U + static_cast<u32>(e));
        pool.spawn_hit_sparks(ex, ey, static_cast<i16>(ey + 12), static_cast<u8>(e & 1U), 0x55U + static_cast<u32>(e));
        pool.spawn_ability_burst(decal_kinds[e % decal_kinds.size()],
                                 static_cast<i16>(ex - 10), ey, ex, ey, ey, 0x77U + static_cast<u32>(e));
        for (int s = 0; s < 5; s++) {
            pool.draw_decals(fb.data(), vp);
            pool.draw_particle_shadows(fb.data(), vp, sun_full.data());
            pool.draw_particles(fb.data(), vp);
            pool.step();
        }
    }
    size_t inside_written = 0U;
    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
            if (pixel_at(fb, x, y) != sentinel) {
                assert(inside);
                inside_written++;
            }
        }
    }
    assert(inside_written >= 12U);

    /* 8. Stress-spawning >200 particles and >40 decals stays safely bounded via ring overwrite */
    pool.clear();
    for (u32 i = 0U; i < 45U; i++) {
        pool.spawn_ability_burst(decal_kinds[i % decal_kinds.size()],
                                 60, 80,
                                 static_cast<i16>(25 + (i * 19U) % 180U),
                                 static_cast<i16>(40 + (i * 13U) % 90U),
                                 static_cast<i16>(60 + (i * 11U) % 85U),
                                 0xCAFE0000U + i);
        assert(pool.active_particle_count() <= BattleVfxPool::kMaxParticles);
        assert(pool.active_decal_count() <= BattleVfxPool::kMaxDecals);
    }
    assert(pool.active_particle_count() == BattleVfxPool::kMaxParticles);
    assert(pool.active_decal_count() == BattleVfxPool::kMaxDecals);
    fill_fb(fb, grass);
    pool.draw_decals(fb.data(), vp);
    pool.draw_particle_shadows(fb.data(), vp, sun_full.data());
    pool.draw_particles(fb.data(), vp);
    for (int t = 0; t < 64; t++) {
        pool.step();
    }
    assert(pool.active_particle_count() == 0U);
    assert(pool.active_decal_count() == 0U);

    std::printf("  PASS test_battle_vfx_pool_physics_shadows_decals_and_clipping\n");
}

void test_ability_vfx_hit_only_and_oob_noop()
{
    FxTestCtx ctx;
    const u32 bg = pack_rgb(48U, 48U, 48U);

    /* 1. ability_vfx_count == 0U must leave framebuffer untouched for offensive VFX */
    const std::array<AbilityVfxKind, 4> no_fallback_kinds = {{
        AbilityVfxKind::FrostNova,
        AbilityVfxKind::VoidNova,
        AbilityVfxKind::Shockwave,
        AbilityVfxKind::SolarNova
    }};
    for (AbilityVfxKind kind : no_fallback_kinds) {
        fill_fb(ctx.fb, bg);
        BattleEntityDrawCmd cmd{};
        cmd.unit_type         = 1U;
        cmd.screen_x          = 100;
        cmd.screen_y          = 92;
        cmd.ability_vfx       = static_cast<u8>(kind);
        cmd.ability_vfx_timer = 5U;
        cmd.ability_vfx_count = 0U;
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, cmd, 4U);
        for (size_t i = 0U; i < kScreenFbSize; i++) {
            assert(ctx.fb[i] == bg);
        }
    }

    /* RegenPulse is the sole legitimate self-heal exception when count == 0U */
    {
        fill_fb(ctx.fb, bg);
        BattleEntityDrawCmd cmd{};
        cmd.unit_type         = 35U;
        cmd.screen_x          = 100;
        cmd.screen_y          = 92;
        cmd.ability_vfx       = static_cast<u8>(AbilityVfxKind::RegenPulse);
        cmd.ability_vfx_timer = 5U;
        cmd.ability_vfx_count = 0U;
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, cmd, 4U);
        size_t lit = 0U;
        for (size_t i = 0U; i < kScreenFbSize; i++) {
            if (ctx.fb[i] != bg) {
                lit++;
            }
        }
        assert(lit >= 6U);
    }

    /* 2. Out-of-range AbilityVfxKind (0, 26, 255) leaves framebuffer untouched */
    const std::array<u8, 3> oob_kinds = {{ 0U, 26U, 255U }};
    for (u8 raw_kind : oob_kinds) {
        fill_fb(ctx.fb, bg);
        BattleEntityDrawCmd cmd{};
        cmd.unit_type         = 0U;
        cmd.screen_x          = 100;
        cmd.screen_y          = 92;
        cmd.ability_vfx       = raw_kind;
        cmd.ability_vfx_timer = 5U;
        cmd.ability_vfx_count = 1U;
        cmd.ability_vfx_x[0]  = 118;
        cmd.ability_vfx_y[0]  = 92;
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, cmd, 4U);
        for (size_t i = 0U; i < kScreenFbSize; i++) {
            assert(ctx.fb[i] == bg);
        }
    }

    std::printf("  PASS test_ability_vfx_hit_only_and_oob_noop\n");
}

void test_ability_vfx_organic_variation()
{
    FxTestCtx ctx;
    const u32 bg = pack_rgb(40U, 44U, 48U);

    const std::array<AbilityVfxKind, 6> vary_kinds = {{
        AbilityVfxKind::FrostNova,
        AbilityVfxKind::Shockwave,
        AbilityVfxKind::SolarNova,
        AbilityVfxKind::SonicRing,
        AbilityVfxKind::WhirlwindArc,
        AbilityVfxKind::VoidNova
    }};

    for (AbilityVfxKind kind : vary_kinds) {
        const i16 tx1 = 80,  ty1 = 88;
        const i16 tx2 = 155, ty2 = 106;

        fill_fb(ctx.fb, bg);
        BattleEntityDrawCmd c1{};
        c1.unit_type         = 1U;
        c1.screen_x          = static_cast<i16>(tx1 - 20);
        c1.screen_y          = ty1;
        c1.facing            = 0U;
        c1.ability_vfx       = static_cast<u8>(kind);
        c1.ability_vfx_timer = 5U;
        c1.ability_vfx_count = 1U;
        c1.ability_vfx_x[0]  = tx1;
        c1.ability_vfx_y[0]  = ty1;
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, c1, 3U);
        const std::vector<u32> fb1 = ctx.fb;

        fill_fb(ctx.fb, bg);
        BattleEntityDrawCmd c2 = c1;
        c2.screen_x         = static_cast<i16>(tx2 - 20);
        c2.screen_y         = ty2;
        c2.ability_vfx_x[0] = tx2;
        c2.ability_vfx_y[0] = ty2;
        ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, c2, 3U);
        const std::vector<u32> fb2 = ctx.fb;

        size_t lit_union = 0U;
        size_t diff_px   = 0U;
        for (i16 oy = -20; oy <= 10; oy++) {
            for (i16 ox = -20; ox <= 20; ox++) {
                const bool lit1 = (pixel_at(fb1, static_cast<i16>(tx1 + ox), static_cast<i16>(ty1 + oy)) != bg);
                const bool lit2 = (pixel_at(fb2, static_cast<i16>(tx2 + ox), static_cast<i16>(ty2 + oy)) != bg);
                if (lit1 || lit2) {
                    lit_union++;
                }
                if (lit1 != lit2) {
                    diff_px++;
                }
            }
        }
        assert(lit_union >= 12U);
        assert(diff_px * 100U > lit_union * 15U);
    }

    std::printf("  PASS test_ability_vfx_organic_variation\n");
}

void test_cast_effect_shadow_and_flame_wisps()
{
    FxTestCtx ctx;
    const u32 grass = pack_rgb(80U, 140U, 60U);

    /* 1. Cast effect shadow offset down-right by alt >> 2 */
    fill_fb(ctx.fb, grass);
    ctx.comp->draw_cast_effect_shadow(ctx.fb.data(), ctx.vp, 100, 80, 100, 8, 255U, 120U);
    /* Airborne source pixel untouched */
    assert(pixel_at(ctx.fb, 100, 80) == grass);
    /* alt = 20 -> shadow_dx = 20 >> 2 = 5 -> ground shadow centered at (105, 100) */
    const u32 sh_center = pixel_at(ctx.fb, 105, 100);
    assert(rgb_g(sh_center) < rgb_g(grass));
    assert(rgb_g(sh_center) < rgb_g(pixel_at(ctx.fb, 100, 100)));

    /* Zero sun visibility casts no shadow */
    fill_fb(ctx.fb, grass);
    ctx.comp->draw_cast_effect_shadow(ctx.fb.data(), ctx.vp, 100, 80, 100, 8, 0U, 120U);
    for (size_t i = 0U; i < kScreenFbSize; i++) {
        assert(ctx.fb[i] == grass);
    }

    /* High altitude (alt = 56 > 48) softly vanishes to zero shadow */
    fill_fb(ctx.fb, grass);
    ctx.comp->draw_cast_effect_shadow(ctx.fb.data(), ctx.vp, 100, 44, 100, 8, 255U, 120U);
    for (size_t i = 0U; i < kScreenFbSize; i++) {
        assert(ctx.fb[i] == grass);
    }

    /* 2. terrain_y_lut snapping for Shockwave ground fissures */
    std::array<u16, 211> terr_lut{};
    terr_lut.fill(118U);
    fill_fb(ctx.fb, grass);
    BattleEntityDrawCmd sw{};
    sw.unit_type         = 10U;
    sw.screen_x          = 90;
    sw.screen_y          = 88;
    sw.ability_vfx       = static_cast<u8>(AbilityVfxKind::Shockwave);
    sw.ability_vfx_timer = 5U;
    sw.ability_vfx_count = 1U;
    sw.ability_vfx_x[0]  = 112;
    sw.ability_vfx_y[0]  = 88;
    ctx.comp->draw_ability_vfx(ctx.fb.data(), ctx.vp, sw, 2U, terr_lut.data());
    size_t lut_lit = 0U;
    for (i16 y = 114; y <= 122; y++) {
        for (i16 x = 98; x <= 126; x++) {
            if (pixel_at(ctx.fb, x, y) != grass) {
                lut_lit++;
            }
        }
    }
    assert(lut_lit >= 6U);

    /* 3. Public draw_flame_wisps emits warm asymmetric flickering flames varying by seed */
    const u32 dark_bg = pack_rgb(24U, 28U, 36U);
    fill_fb(ctx.fb, dark_bg);
    ctx.comp->draw_flame_wisps(ctx.fb.data(), ctx.vp, 100, 90, 0x112233U, 3U);
    const std::vector<u32> wisps_a = ctx.fb;
    size_t warm_px = 0U;
    for (i16 y = 70; y <= 100; y++) {
        for (i16 x = 85; x <= 115; x++) {
            const u32 c = pixel_at(wisps_a, x, y);
            if (c != dark_bg && rgb_r(c) > rgb_b(c) + 25U) {
                warm_px++;
            }
        }
    }
    assert(warm_px >= 8U);

    fill_fb(ctx.fb, dark_bg);
    ctx.comp->draw_flame_wisps(ctx.fb.data(), ctx.vp, 100, 90, 0x998877U, 3U);
    assert(ctx.fb != wisps_a);

    /* 4. Strict clipping to (12, 7)..(222, 150) at extreme edge coordinates even with oversized vp */
    const u32 sentinel = 0x00123456U;
    const RectBuf wide_vp{ 0, 0, 319, 199, nullptr };
    fill_fb(ctx.fb, sentinel);
    const std::array<std::pair<i16, i16>, 6> extreme_pts = {{
        { -10, 5 }, { 12, 7 }, { 222, 7 }, { 12, 150 }, { 222, 150 }, { 245, 170 }
    }};
    for (size_t e = 0U; e < extreme_pts.size(); e++) {
        const i16 ex = extreme_pts[e].first;
        const i16 ey = extreme_pts[e].second;
        ctx.comp->draw_cast_effect_shadow(ctx.fb.data(), wide_vp, ex, static_cast<i16>(ey - 12), ey, 10, 255U, 150U);
        ctx.comp->draw_flame_wisps(ctx.fb.data(), wide_vp, ex, ey, 0x55U + static_cast<u32>(e), static_cast<u32>(e));
    }
    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
            if (!inside) {
                assert(pixel_at(ctx.fb, x, y) == sentinel);
            }
        }
    }

    std::printf("  PASS test_cast_effect_shadow_and_flame_wisps\n");
}

void test_entity_renderer_vfx_pool_shadows_decals_and_uid_tracking()
{
    RealRenderHarness h;
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();

    const std::vector<u32> clean_backdrop(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);
    h.hud->combat_msg_fb = h.video->scratch_fb();
    const u32 *tc_fb = h.video->truecolor_back_fb();

    /* Pick a sunlit column for the flying projectile shadow test (x in 155..200) */
    i16 proj_x = 180;
    for (i16 cand = 155; cand <= 200; cand++) {
        if (h.renderer->terrain3d().sota().row0_sun_vis(static_cast<i16>(cand + 4)) > 120U) {
            proj_x = cand;
            break;
        }
    }
    const i16 proj_gy = static_cast<i16>(h.renderer->entities().terrain_y(proj_x));
    const i16 proj_y  = static_cast<i16>(proj_gy - 18);
    assert(proj_y >= 15 && proj_gy <= 145);

    const i16 fighter_x = 68;
    const i16 fighter_y = static_cast<i16>(h.renderer->entities().terrain_y(fighter_x) + 5);
    const i16 hit_x     = 108;
    const i16 hit_gy    = static_cast<i16>(h.renderer->entities().terrain_y(hit_x));
    const i16 hit_y     = static_cast<i16>(hit_gy + 5);
    const i16 orc_x     = 138;
    const i16 orc_y     = static_cast<i16>(h.renderer->entities().terrain_y(orc_x) + 5);
    const i16 archer_x  = 34;
    const i16 archer_y  = static_cast<i16>(h.renderer->entities().terrain_y(archer_x) + 5);

    /* 1. Frame 1: active FireCone hit (vfx_uid=10) + flying Fireball projectile (proj_frame=2) */
    BattleFrameSnapshot snap1{};
    snap1.count = 3U;
    snap1.cmds[0] = make_draw_cmd(0U, 2U, 0U, fighter_x, fighter_y, 0U, 0U);
    snap1.cmds[0].vfx_uid           = 10U;
    snap1.cmds[0].ability_vfx       = static_cast<u8>(AbilityVfxKind::FireCone);
    snap1.cmds[0].ability_vfx_timer = 6U;
    snap1.cmds[0].ability_vfx_count = 1U;
    snap1.cmds[0].ability_vfx_x[0]  = hit_x;
    snap1.cmds[0].ability_vfx_y[0]  = hit_y;

    snap1.cmds[1] = make_draw_cmd(7U, 0U, 0U, orc_x, orc_y, 1U, 0U);
    snap1.cmds[1].vfx_uid = 20U;

    snap1.cmds[2] = make_draw_cmd(5U, 0U, 0U, archer_x, archer_y, 0U, 0U);
    snap1.cmds[2].vfx_uid    = 12U;
    snap1.cmds[2].spell_id   = 4U; /* Fireball flying projectile */
    snap1.cmds[2].proj_frame = 2U;
    snap1.cmds[2].proj_x     = proj_x;
    snap1.cmds[2].proj_y     = static_cast<u8>(proj_y);

    h.renderer->entities().draw_battle(snap1, h.renderer->terrain3d());

    /* Pass-1b flying projectile cast shadow shifted down-right by alt >> 2 = 4 px */
    const i16 shadow_cx = static_cast<i16>(proj_x + ((proj_gy - proj_y) >> 2));
    size_t proj_shadow_dark = 0U;
    for (i16 y = static_cast<i16>(proj_gy - 2); y <= static_cast<i16>(proj_gy + 2); y++) {
        for (i16 x = static_cast<i16>(shadow_cx - 6); x <= static_cast<i16>(shadow_cx + 6); x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (rgb_r(tc_fb[off]) < rgb_r(clean_backdrop[off]) &&
                rgb_g(tc_fb[off]) < rgb_g(clean_backdrop[off])) {
                proj_shadow_dark++;
            }
        }
    }
    assert(proj_shadow_dark >= 6U);

    /* 2. Frame 2..12: turn off ability strip and move unit far away (x=30).
     *    FireCone particles expire at max_age 7..11, while Scorch decal lives 16..24 ticks.
     *    Checking darkened soot pixels strictly in [hit_gy-2..hit_gy+2] at age=11 directly
     *    isolates vfx_pool_.draw_decals() with zero live particles or strips. */
    BattleFrameSnapshot snap_after{};
    snap_after.count = 1U;
    snap_after.cmds[0] = make_draw_cmd(5U, 0U, 0U, 30, archer_y, 0U, 0U);
    snap_after.cmds[0].vfx_uid = 12U;

    for (int step = 0; step < 11; step++) {
        h.renderer->entities().draw_battle(snap_after, h.renderer->terrain3d());
    }
    size_t decal_dark_px = 0U;
    for (i16 y = static_cast<i16>(hit_gy - 2); y <= static_cast<i16>(hit_gy + 2); y++) {
        for (i16 x = static_cast<i16>(hit_x - 14); x <= static_cast<i16>(hit_x + 14); x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (rgb_r(tc_fb[off]) < rgb_r(clean_backdrop[off]) &&
                rgb_g(tc_fb[off]) < rgb_g(clean_backdrop[off])) {
                decal_dark_px++;
            }
        }
    }
    assert(decal_dark_px >= 3U);

    /* 2b. Isolate vfx_pool_.draw_particle_shadows():
     *     Clash sparks are purely additive (never darken pixels) and emit ZERO decals.
     *     Spawn them airborne above a sunlit column with no projectile/ability strip, then
     *     move the lone unit far away so any darkened pixel on y == clash_gy can ONLY come
     *     from vfx_pool_.draw_particle_shadows(). */
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();
    i16 clash_x = 175;
    size_t best_sun_cols = 0U;
    for (i16 cand = 115; cand <= 195; cand++) {
        size_t sun_cols = 0U;
        for (i16 sx = static_cast<i16>(cand - 10); sx <= static_cast<i16>(cand + 14); sx++) {
            if (h.renderer->terrain3d().sota().row0_sun_vis(sx) > 120U) {
                sun_cols++;
            }
        }
        if (sun_cols > best_sun_cols) {
            best_sun_cols = sun_cols;
            clash_x = cand;
        }
    }
    assert(best_sun_cols >= 18U);
    const i16 clash_gy = static_cast<i16>(h.renderer->entities().terrain_y(clash_x));

    BattleFrameSnapshot snap_clash{};
    snap_clash.count = 1U;
    snap_clash.cmds[0] = make_draw_cmd(0U, 2U, 0U, 30, archer_y, 0U, 0U);
    snap_clash.cmds[0].vfx_uid     = 30U;
    snap_clash.cmds[0].clash_spark = 3U;
    snap_clash.cmds[0].clash_x     = clash_x;
    snap_clash.cmds[0].clash_y     = static_cast<i16>(clash_gy - 14);

    h.renderer->entities().draw_battle(snap_clash, h.renderer->terrain3d());

    BattleFrameSnapshot snap_clash_follow{};
    snap_clash_follow.count = 1U;
    snap_clash_follow.cmds[0] = make_draw_cmd(0U, 2U, 0U, 30, archer_y, 0U, 0U);
    snap_clash_follow.cmds[0].vfx_uid = 30U;

    h.renderer->entities().draw_battle(snap_clash_follow, h.renderer->terrain3d());
    size_t particle_shadow_dark = 0U;
    for (i16 x = static_cast<i16>(clash_x - 14); x <= static_cast<i16>(clash_x + 18); x++) {
        const size_t off = static_cast<size_t>(clash_gy) * 320U + static_cast<size_t>(x);
        if (rgb_r(tc_fb[off]) < rgb_r(clean_backdrop[off]) &&
            rgb_g(tc_fb[off]) < rgb_g(clean_backdrop[off])) {
            particle_shadow_dark++;
        }
    }
    assert(particle_shadow_dark >= 2U);

    /* 3. Frame 3: snap_empty (count == 0U) immediately clears pool & restores clean_backdrop bit-for-bit */
    BattleFrameSnapshot snap_empty{};
    h.renderer->entities().draw_battle(snap_empty, h.renderer->terrain3d());
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }

    /* 4. capture_view_backdrop() clears pool even when count > 0 on the next frame */
    h.renderer->entities().draw_battle(snap1, h.renderer->terrain3d());
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();
    h.renderer->entities().draw_battle(snap_after, h.renderer->terrain3d());
    for (i16 y = static_cast<i16>(hit_gy - 12); y <= static_cast<i16>(hit_gy + 4); y++) {
        for (i16 x = static_cast<i16>(hit_x - 12); x <= static_cast<i16>(hit_x + 12); x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }

    /* 5. vfx_uid-keyed rising-edge tracking: reordering snapshot entries (simulating sort_depth())
     *    while keeping vfx_uid=10 and decrementing ability_vfx_timer 6 -> 5 must NOT spawn a phantom
     *    second burst; frame output must be bit-identical to the non-reordered control run. */
    RealRenderHarness h_ctrl;
    h_ctrl.render_terrain(true);
    h_ctrl.renderer->entities().capture_view_backdrop();
    h_ctrl.hud->combat_msg_fb = h_ctrl.video->scratch_fb();

    RealRenderHarness h_swap;
    h_swap.render_terrain(true);
    h_swap.renderer->entities().capture_view_backdrop();
    h_swap.hud->combat_msg_fb = h_swap.video->scratch_fb();

    BattleFrameSnapshot s_t6{};
    s_t6.count = 2U;
    s_t6.cmds[0] = make_draw_cmd(0U, 2U, 0U, fighter_x, fighter_y, 0U, 0U);
    s_t6.cmds[0].vfx_uid           = 10U;
    s_t6.cmds[0].ability_vfx       = static_cast<u8>(AbilityVfxKind::Shockwave);
    s_t6.cmds[0].ability_vfx_timer = 6U;
    s_t6.cmds[0].ability_vfx_count = 1U;
    s_t6.cmds[0].ability_vfx_x[0]  = hit_x;
    s_t6.cmds[0].ability_vfx_y[0]  = hit_y;

    s_t6.cmds[1] = make_draw_cmd(7U, 0U, 0U, 175, static_cast<i16>(h_ctrl.renderer->entities().terrain_y(175) + 5), 1U, 0U);
    s_t6.cmds[1].vfx_uid = 20U;

    h_ctrl.renderer->entities().draw_battle(s_t6, h_ctrl.renderer->terrain3d());
    h_swap.renderer->entities().draw_battle(s_t6, h_swap.renderer->terrain3d());

    BattleFrameSnapshot s_t5_ctrl = s_t6;
    s_t5_ctrl.cmds[0].ability_vfx_timer = 5U;

    BattleFrameSnapshot s_t5_swap{};
    s_t5_swap.count   = 2U;
    s_t5_swap.cmds[0] = s_t5_ctrl.cmds[1]; /* uid=20 moved to slot 0 */
    s_t5_swap.cmds[1] = s_t5_ctrl.cmds[0]; /* uid=10 moved to slot 1 */

    h_ctrl.renderer->entities().draw_battle(s_t5_ctrl, h_ctrl.renderer->terrain3d());
    h_swap.renderer->entities().draw_battle(s_t5_swap, h_swap.renderer->terrain3d());

    const u32 *ctrl_fb = h_ctrl.video->truecolor_back_fb();
    const u32 *swap_fb = h_swap.video->truecolor_back_fb();
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(swap_fb[off] == ctrl_fb[off]);
        }
    }

    std::printf("  PASS test_entity_renderer_vfx_pool_shadows_decals_and_uid_tracking\n");
}

void test_combat_cue_visuals_clipping_and_rising_edge()
{
    FxTestCtx ctx;
    const u32 dark_bg = pack_rgb(30U, 34U, 40U);

    auto make_cue_cmd = [](u8 cue, u8 timer, i16 sx, i16 sy, u8 facing = 0U, u16 uid = 7U) {
        BattleEntityDrawCmd cmd{};
        cmd.unit_type        = 0U;
        cmd.screen_x         = sx;
        cmd.screen_y         = sy;
        cmd.facing           = facing;
        cmd.vfx_uid          = uid;
        cmd.combat_cue       = cue;
        cmd.combat_cue_timer = timer;
        return cmd;
    };

    /* 1. Strict no-op for combat_cue == 0, timer == 0, or out-of-range cue id */
    fill_fb(ctx.fb, dark_bg);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(0U, 3U, 100, 90), 1U);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(static_cast<u8>(adnd::CombatCue::Miss), 0U, 100, 90), 1U);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(static_cast<u8>(adnd::CombatCue::Crit), 0U, 100, 90), 1U);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(99U, 3U, 100, 90), 1U);
    for (size_t i = 0U; i < kScreenFbSize; i++) {
        assert(ctx.fb[i] == dark_bg);
    }

    /* 2. All 4 cue kinds render visible pixels with distinct spatial/color signatures */
    fill_fb(ctx.fb, dark_bg);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(static_cast<u8>(adnd::CombatCue::Miss), 3U, 100, 90), 1U);
    const std::vector<u32> fb_miss = ctx.fb;

    fill_fb(ctx.fb, dark_bg);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(static_cast<u8>(adnd::CombatCue::Block), 3U, 100, 90), 1U);
    const std::vector<u32> fb_block = ctx.fb;

    fill_fb(ctx.fb, dark_bg);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(static_cast<u8>(adnd::CombatCue::Crit), 4U, 100, 90), 1U);
    const std::vector<u32> fb_crit = ctx.fb;

    fill_fb(ctx.fb, dark_bg);
    ctx.comp->draw_combat_cue(ctx.fb.data(), ctx.vp, make_cue_cmd(static_cast<u8>(adnd::CombatCue::MoraleBreak), 4U, 100, 90), 1U);
    const std::vector<u32> fb_morale = ctx.fb;

    assert(fb_miss != fb_block);
    assert(fb_block != fb_crit);
    assert(fb_crit != fb_morale);
    assert(fb_miss != fb_morale);

    size_t miss_px = 0U, silver_px = 0U;
    size_t block_px = 0U, cyan_px = 0U;
    size_t crit_px = 0U, gold_white_px = 0U;
    size_t morale_px = 0U, overhead_crimson_amber_px = 0U;
    for (i16 y = 50; y <= 110; y++) {
        for (i16 x = 70; x <= 130; x++) {
            const u32 cm = pixel_at(fb_miss, x, y);
            if (cm != dark_bg) {
                miss_px++;
                const int r = static_cast<int>(rgb_r(cm));
                const int g = static_cast<int>(rgb_g(cm));
                const int b = static_cast<int>(rgb_b(cm));
                if (b >= g && g >= r && (b - r) <= 45 && r >= 100) {
                    silver_px++;
                }
            }
            const u32 cb = pixel_at(fb_block, x, y);
            if (cb != dark_bg) {
                block_px++;
                const int r = static_cast<int>(rgb_r(cb));
                const int g = static_cast<int>(rgb_g(cb));
                const int b = static_cast<int>(rgb_b(cb));
                if (b > g && g > r && (b - r) >= 60) {
                    cyan_px++;
                }
            }
            const u32 cc = pixel_at(fb_crit, x, y);
            if (cc != dark_bg) {
                crit_px++;
                const int r = static_cast<int>(rgb_r(cc));
                const int g = static_cast<int>(rgb_g(cc));
                const int b = static_cast<int>(rgb_b(cc));
                if (r >= 220 && g >= 195 && r >= b) {
                    gold_white_px++;
                }
            }
            const u32 cr = pixel_at(fb_morale, x, y);
            if (cr != dark_bg) {
                morale_px++;
                assert(y >= 64 && y <= 76); /* strictly overhead 14..26 px above anchor y=90 */
                const int r = static_cast<int>(rgb_r(cr));
                const int g = static_cast<int>(rgb_g(cr));
                const int b = static_cast<int>(rgb_b(cr));
                if (r >= 170 && r > g + 25 && r > b + 90) {
                    overhead_crimson_amber_px++;
                }
            }
        }
    }
    assert(miss_px >= 6U && silver_px >= 5U);
    assert(block_px >= 8U && cyan_px >= 6U);
    assert(crit_px >= 14U && gold_white_px >= 6U);
    assert(morale_px >= 6U && overhead_crimson_amber_px >= 5U);

    /* 3. Direct BattleVfxPool::spawn_combat_cue_burst() counts and non-Block/Crit no-ops */
    BattleVfxPool pool;
    pool.spawn_combat_cue_burst(0U, 100, 80, 95, 11U);
    pool.spawn_combat_cue_burst(static_cast<u8>(adnd::CombatCue::Miss), 100, 80, 95, 12U);
    pool.spawn_combat_cue_burst(static_cast<u8>(adnd::CombatCue::MoraleBreak), 100, 80, 95, 13U);
    pool.spawn_combat_cue_burst(99U, 100, 80, 95, 14U);
    assert(pool.active_particle_count() == 0U);

    pool.spawn_combat_cue_burst(static_cast<u8>(adnd::CombatCue::Block), 100, 80, 95, 15U);
    assert(pool.active_particle_count() == 4U);

    pool.clear();
    pool.spawn_combat_cue_burst(static_cast<u8>(adnd::CombatCue::Crit), 100, 80, 95, 16U);
    assert(pool.active_particle_count() == 8U);

    /* 4. Extreme viewport-edge clipping with oversized RectBuf{0,0,319,199} */
    const u32 sentinel = 0x00123456U;
    const RectBuf wide_vp{ 0, 0, 319, 199, nullptr };
    fill_fb(ctx.fb, sentinel);
    pool.clear();
    const std::array<std::pair<i16, i16>, 2> edge_anchors = {{
        { 12, 7 }, { 222, 150 }
    }};
    for (size_t e = 0U; e < edge_anchors.size(); e++) {
        const i16 ex = edge_anchors[e].first;
        const i16 ey = edge_anchors[e].second;
        for (u8 cue = 1U; cue <= 4U; cue++) {
            const u8 timer = (cue <= 2U) ? 3U : 4U;
            ctx.comp->draw_combat_cue(ctx.fb.data(), wide_vp, make_cue_cmd(cue, timer, ex, ey, 0U, static_cast<u16>(e * 10U + cue)), static_cast<u32>(e));
            ctx.comp->draw_combat_cue(ctx.fb.data(), wide_vp, make_cue_cmd(cue, timer, ex, ey, 1U, static_cast<u16>(e * 10U + cue + 4U)), static_cast<u32>(e + 1U));
            pool.spawn_combat_cue_burst(cue, ex, ey, static_cast<i16>(ey + 8), 0x44U + static_cast<u32>(e * 8U + cue));
        }
    }
    pool.draw_particles(ctx.fb.data(), wide_vp);
    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const bool inside = (x >= 12 && x <= 222 && y >= 7 && y <= 150);
            if (!inside) {
                assert(pixel_at(ctx.fb, x, y) == sentinel);
            }
        }
    }

    /* 5. EntityRenderer::draw_battle_sota() rising-edge tracking, slot-reorder dedup & clean restore */
    RealRenderHarness h;
    h.render_terrain(true);
    h.renderer->entities().capture_view_backdrop();
    const std::vector<u32> clean_backdrop(
        h.video->truecolor_back_fb(),
        h.video->truecolor_back_fb() + kScreenFbSize);
    h.hud->combat_msg_fb = h.video->scratch_fb();
    const u32 *tc_fb = h.video->truecolor_back_fb();

    const i16 cue_x  = 128;
    const i16 cue_gy = static_cast<i16>(h.renderer->entities().terrain_y(cue_x));
    const i16 cue_y  = static_cast<i16>(cue_gy + 5);
    const i16 away_y = static_cast<i16>(h.renderer->entities().terrain_y(30) + 5);

    /* 5a. Block rising edge spawns persistent BattleVfxPool sparks near cue_x + 7 */
    BattleFrameSnapshot s_block{};
    s_block.count = 1U;
    s_block.cmds[0] = make_draw_cmd(0U, 2U, 0U, cue_x, cue_y, 0U, 0U);
    s_block.cmds[0].vfx_uid          = 41U;
    s_block.cmds[0].combat_cue       = static_cast<u8>(adnd::CombatCue::Block);
    s_block.cmds[0].combat_cue_timer = 3U;
    h.renderer->entities().draw_battle(s_block, h.renderer->terrain3d());

    BattleFrameSnapshot s_away{};
    s_away.count = 1U;
    s_away.cmds[0] = make_draw_cmd(0U, 2U, 0U, 30, away_y, 0U, 0U);
    s_away.cmds[0].vfx_uid = 41U;
    h.renderer->entities().draw_battle(s_away, h.renderer->terrain3d());

    size_t block_burst_px = 0U;
    for (i16 y = static_cast<i16>(cue_y - 24); y <= static_cast<i16>(cue_y + 4); y++) {
        for (i16 x = static_cast<i16>(cue_x - 8); x <= static_cast<i16>(cue_x + 22); x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (tc_fb[off] != clean_backdrop[off] && rgb_b(tc_fb[off]) > rgb_r(tc_fb[off])) {
                block_burst_px++;
            }
        }
    }
    assert(block_burst_px >= 2U);

    /* 5b. snap.count == 0U restores clean_backdrop bit-identically with zero ghosting */
    BattleFrameSnapshot snap_empty{};
    h.renderer->entities().draw_battle(snap_empty, h.renderer->terrain3d());
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }

    /* 5c. Crit rising edge spawns persistent BattleVfxPool gold-amber sparks near cue_x */
    BattleFrameSnapshot s_crit{};
    s_crit.count = 1U;
    s_crit.cmds[0] = make_draw_cmd(0U, 2U, 0U, cue_x, cue_y, 0U, 0U);
    s_crit.cmds[0].vfx_uid          = 42U;
    s_crit.cmds[0].combat_cue       = static_cast<u8>(adnd::CombatCue::Crit);
    s_crit.cmds[0].combat_cue_timer = 4U;
    h.renderer->entities().draw_battle(s_crit, h.renderer->terrain3d());
    h.renderer->entities().draw_battle(s_away, h.renderer->terrain3d());

    size_t crit_burst_px = 0U;
    for (i16 y = static_cast<i16>(cue_y - 24); y <= static_cast<i16>(cue_y + 4); y++) {
        for (i16 x = static_cast<i16>(cue_x - 16); x <= static_cast<i16>(cue_x + 16); x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (tc_fb[off] != clean_backdrop[off] && rgb_r(tc_fb[off]) > rgb_b(tc_fb[off]) + 25) {
                crit_burst_px++;
            }
        }
    }
    assert(crit_burst_px >= 4U);

    h.renderer->entities().draw_battle(snap_empty, h.renderer->terrain3d());
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(tc_fb[off] == clean_backdrop[off]);
        }
    }

    /* 5d. Slot reorder with same vfx_uid and decrementing combat_cue_timer spawns NO duplicate burst */
    RealRenderHarness h_ctrl;
    h_ctrl.render_terrain(true);
    h_ctrl.renderer->entities().capture_view_backdrop();
    h_ctrl.hud->combat_msg_fb = h_ctrl.video->scratch_fb();

    RealRenderHarness h_swap;
    h_swap.render_terrain(true);
    h_swap.renderer->entities().capture_view_backdrop();
    h_swap.hud->combat_msg_fb = h_swap.video->scratch_fb();

    const i16 orc_y = static_cast<i16>(h_ctrl.renderer->entities().terrain_y(175) + 5);
    BattleFrameSnapshot s_t1{};
    s_t1.count = 2U;
    s_t1.cmds[0] = make_draw_cmd(0U, 2U, 0U, cue_x, cue_y, 0U, 0U);
    s_t1.cmds[0].vfx_uid          = 50U;
    s_t1.cmds[0].combat_cue       = static_cast<u8>(adnd::CombatCue::Block);
    s_t1.cmds[0].combat_cue_timer = 3U;

    s_t1.cmds[1] = make_draw_cmd(7U, 0U, 0U, 175, orc_y, 1U, 0U);
    s_t1.cmds[1].vfx_uid          = 60U;
    s_t1.cmds[1].combat_cue       = static_cast<u8>(adnd::CombatCue::Crit);
    s_t1.cmds[1].combat_cue_timer = 4U;

    h_ctrl.renderer->entities().draw_battle(s_t1, h_ctrl.renderer->terrain3d());
    h_swap.renderer->entities().draw_battle(s_t1, h_swap.renderer->terrain3d());

    BattleFrameSnapshot s_t2_ctrl = s_t1;
    s_t2_ctrl.cmds[0].combat_cue_timer = 2U;
    s_t2_ctrl.cmds[1].combat_cue_timer = 3U;

    BattleFrameSnapshot s_t2_swap{};
    s_t2_swap.count   = 2U;
    s_t2_swap.cmds[0] = s_t2_ctrl.cmds[1]; /* uid=60 swapped into slot 0 */
    s_t2_swap.cmds[1] = s_t2_ctrl.cmds[0]; /* uid=50 swapped into slot 1 */

    h_ctrl.renderer->entities().draw_battle(s_t2_ctrl, h_ctrl.renderer->terrain3d());
    h_swap.renderer->entities().draw_battle(s_t2_swap, h_swap.renderer->terrain3d());

    const u32 *ctrl_fb = h_ctrl.video->truecolor_back_fb();
    const u32 *swap_fb = h_swap.video->truecolor_back_fb();
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(swap_fb[off] == ctrl_fb[off]);
        }
    }

    h_swap.renderer->entities().draw_battle(snap_empty, h_swap.renderer->terrain3d());
    for (i16 y = 7; y <= 150; y++) {
        for (i16 x = 12; x <= 222; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            assert(swap_fb[off] == clean_backdrop[off]);
        }
    }

    std::printf("  PASS test_combat_cue_visuals_clipping_and_rising_edge\n");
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
    test_entity_renderer_sota_battle_no_ghosting();
    test_entity_renderer_season_fade_resilience();
    test_entity_renderer_classic_8bit_unchanged();
    test_entity_renderer_fx_beams_phoenix_and_sparkle();
    test_rgba_unit_sprite_flip_clip_lighting_and_status();
    test_ability_vfx_and_buff_overlays();
    test_entity_renderer_ability_strip_and_missing_fallback();
    test_all_55_tga_strips_valid();
    test_battle_vfx_pool_physics_shadows_decals_and_clipping();
    test_ability_vfx_hit_only_and_oob_noop();
    test_ability_vfx_organic_variation();
    test_cast_effect_shadow_and_flame_wisps();
    test_entity_renderer_vfx_pool_shadows_decals_and_uid_tracking();
    test_combat_cue_visuals_clipping_and_rising_edge();
    std::printf("All test_unit_fx checks passed.\n");
    return 0;
}
