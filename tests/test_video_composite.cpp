/*
 * test_video_composite.cpp: Unit tests for IVideo true-color sentinel compositing,
 * double-buffered commit, clear_truecolor_if_overlaps, PaletteFader fade_scale sync,
 * non-destructive RGBA32 overlay cursor, and PPM dump.
 *
 * Compiled with $(HOST_UI_CXXFLAGS) under ASan + UBSan.
 */
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include "types.hpp"
#include "plat_video.hpp"
#include "plat_input.hpp"
#include "host/plat_host.hpp"
#include "world_state.hpp"
#include "engine_config.hpp"
#include "rng.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "sprite_blitter.hpp"
#include "palette_fader.hpp"

using namespace stronghold;

namespace {

void set_pal_entry(u8 *pal768, u8 idx, u8 r6, u8 g6, u8 b6)
{
    pal768[static_cast<size_t>(idx) * 3U + 0U] = r6;
    pal768[static_cast<size_t>(idx) * 3U + 1U] = g6;
    pal768[static_cast<size_t>(idx) * 3U + 2U] = b6;
}

void test_sentinel_compositing_and_double_buffer()
{
    auto video = std::make_unique<HostVideo>();
    IVideo &vid = *video;
    HostInput input;
    IInput &inp = input;

    inp.mouse_reapply_bounds();
    assert(vid.supports_truecolor());
    assert(vid.truecolor_back_fb() != nullptr);
    assert(video->rgb32_fb() != nullptr);

    vid.set_truecolor_enabled(false);
    assert(!vid.supports_truecolor());
    vid.set_truecolor_enabled(true);
    assert(vid.supports_truecolor());

    std::array<u8, 768> pal{};
    set_pal_entry(pal.data(), 1U, 63U, 0U, 0U);
    set_pal_entry(pal.data(), 2U, 0U, 63U, 0U);
    set_pal_entry(pal.data(), kTrueColorSentinel, 0U, 0U, 63U);
    vid.set_palette(pal.data());
    assert(vid.palette_lut32() != nullptr);

    vid.set_truecolor_rect(12, 7, 222, 150, true);

    u8 *sfb = vid.screen_fb();
    sfb[10 * 320 + 20]  = kTrueColorSentinel;
    sfb[10 * 320 + 30]  = kTrueColorSentinel;
    sfb[10 * 320 + 21]  = 2U;
    sfb[5 * 320 + 5]    = kTrueColorSentinel;
    sfb[150 * 320 + 223] = kTrueColorSentinel;
    sfb[151 * 320 + 12] = kTrueColorSentinel;

    u32 *back = vid.truecolor_back_fb();
    back[10 * 320 + 20] = 0x00123456U;
    back[10 * 320 + 30] = 0x00ABCDEFU;

    /* Before commit_truecolor_rect(), back writes must NOT affect rgb32_fb() */
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x00000000U);
    assert(video->rgb32_fb()[10 * 320 + 30] == 0x00000000U);
    assert(video->rgb32_fb()[10 * 320 + 21] == 0x0000FF00U);
    assert(video->rgb32_fb()[5 * 320 + 5]   == 0x000000FFU);
    assert(video->rgb32_fb()[150 * 320 + 223] == 0x000000FFU);
    assert(video->rgb32_fb()[151 * 320 + 12] == 0x000000FFU);

    /* Commit only [12..25, 7..20]; still invisible until present() */
    vid.commit_truecolor_rect(12, 7, 25, 20);
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x00000000U);

    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x00123456U);
    assert(video->rgb32_fb()[10 * 320 + 30] == 0x00000000U);
    assert(video->rgb32_fb()[10 * 320 + 21] == 0x0000FF00U);
    assert(video->rgb32_fb()[5 * 320 + 5]   == 0x000000FFU);

    /* Commit remaining pixel and present via present_rect() */
    vid.commit_truecolor_rect(30, 10, 30, 10);
    vid.present_rect(30, 10, 30, 10);
    assert(video->rgb32_fb()[10 * 320 + 30] == 0x00ABCDEFU);

    /* Disabling truecolor falls back to palette_lut32()[0xF9] */
    vid.set_truecolor_enabled(false);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x000000FFU);
}

void test_clear_truecolor_if_overlaps()
{
    auto video = std::make_unique<HostVideo>();
    IVideo &vid = *video;

    std::array<u8, 768> pal{};
    set_pal_entry(pal.data(), kTrueColorSentinel, 0U, 0U, 63U);
    vid.set_palette(pal.data());

    vid.screen_fb()[10 * 320 + 240] = kTrueColorSentinel;
    vid.truecolor_back_fb()[10 * 320 + 240] = 0x0044AA22U;
    vid.commit_truecolor_rect(239, 7, 308, 54);
    vid.set_truecolor_rect(239, 7, 308, 54, true);

    /* Main overview map (12,7,222,150) must NOT clear mini_rect (239,7,308,54) */
    vid.clear_truecolor_if_overlaps(12, 7, 222, 150);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 240] == 0x0044AA22U);

    /* Adjacent non-overlapping rects must NOT clear mini_rect */
    vid.clear_truecolor_if_overlaps(238, 7, 238, 54);
    vid.clear_truecolor_if_overlaps(239, 55, 308, 60);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 240] == 0x0044AA22U);

    /* Exact mini_rect clears it */
    vid.clear_truecolor_if_overlaps(239, 7, 308, 54);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 240] == 0x000000FFU);

    /* Partial corner overlap clears it */
    vid.set_truecolor_rect(239, 7, 308, 54, true);
    vid.clear_truecolor_if_overlaps(230, 5, 239, 7);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 240] == 0x000000FFU);

    /* set_mode(0x13) clears active tc_rect */
    vid.set_truecolor_rect(239, 7, 308, 54, true);
    vid.set_mode(0x13U);
    vid.screen_fb()[10 * 320 + 240] = kTrueColorSentinel;
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 240] == 0x000000FFU);
}

void test_fade_scale_and_palette_range_isolation()
{
    auto video = std::make_unique<HostVideo>();
    HostFileSystem fs;
    auto world = std::make_unique<WorldState>();
    EngineConfig config;
    Rng visual_rng;
    AssetStore assets(*video, fs);
    auto hud = std::make_unique<HudState>(&assets);
    SpriteBlitter blitter(assets, *video, *hud, visual_rng);
    PaletteFader fader(*video, assets, *hud, *world, config, blitter);
    IVideo &vid = *video;

    std::array<u8, 768> pal{};
    set_pal_entry(pal.data(), 1U, 63U, 32U, 1U);
    set_pal_entry(pal.data(), 2U, 63U, 63U, 63U);

    const u32 gen0 = vid.palette_generation();
    vid.set_palette(pal.data());
    const u32 gen1 = vid.palette_generation();
    assert(gen1 == gen0 + 1U);

    /* 6-bit (c << 2) | (c >> 4): 63->255, 32->130, 1->4 */
    assert(vid.palette_lut32()[1] == 0x00FF8204U);
    assert(vid.palette_lut32()[2] == 0x00FFFFFFU);

    vid.set_truecolor_rect(12, 7, 222, 150, true);
    vid.screen_fb()[10 * 320 + 10] = 1U;
    vid.screen_fb()[10 * 320 + 20] = kTrueColorSentinel;
    vid.truecolor_back_fb()[10 * 320 + 20] = 0x00FF8040U;
    vid.commit_truecolor_rect(12, 7, 222, 150);

    /* Fade to 0/16 -> pure 0x000000 for BOTH indexed and truecolor_front_ pixels */
    fader.apply_fade_step(pal.data(), 0U, 16U);
    assert(video->rgb32_fb()[10 * 320 + 10] == 0x00000000U);
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x00000000U);

    /* 9-tick alert blink set_palette_range(rgb, 0xEB, 3) must NOT reset fade_scale_ */
    const u8 alert_rgb[9] = {
        63U, 0U, 0U,
        0U, 63U, 0U,
        0U, 0U, 63U
    };
    vid.set_palette_range(alert_rgb, 0xEB, 3U);
    assert(vid.palette_generation() == gen1 + 2U);
    assert(vid.palette_lut32()[0xEB] == 0x00FF0000U);
    assert(vid.palette_lut32()[0xEC] == 0x0000FF00U);
    assert(vid.palette_lut32()[0xED] == 0x000000FFU);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x00000000U);

    /* set_truecolor_rect() & commit_truecolor_rect() must NOT reset fade_scale_ */
    vid.set_truecolor_rect(12, 7, 222, 150, true);
    vid.commit_truecolor_rect(12, 7, 222, 150);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x00000000U);

    /* Mid fade step 8/16 dims both indexed and truecolor pixels */
    fader.apply_fade_step(pal.data(), 8U, 16U);
    const u32 mid_idx = video->rgb32_fb()[10 * 320 + 10];
    const u32 mid_tc  = video->rgb32_fb()[10 * 320 + 20];
    assert(mid_idx != 0x00000000U && mid_idx != 0x00FF8204U);
    assert(mid_tc  != 0x00000000U && mid_tc  != 0x00FF8040U);

    /* set_palette() resets fade_scale_ back to 255 and increments palette_generation() */
    const u32 gen_before = vid.palette_generation();
    vid.set_palette(pal.data());
    assert(vid.palette_generation() == gen_before + 1U);
    vid.present();
    assert(video->rgb32_fb()[10 * 320 + 10] == 0x00FF8204U);
    assert(video->rgb32_fb()[10 * 320 + 20] == 0x00FF8040U);
}

void test_rgba_cursor_overlay_non_destructive()
{
    auto video = std::make_unique<HostVideo>();
    IVideo &vid = *video;

    std::array<u8, 768> pal{};
    /* 0x00004080 = R:0, G:64 (6-bit 16 -> 64+1=65; wait: 6-bit 16 -> (16<<2)|(16>>4)=65! Let's use 0x00004182 or exact 6-bit value) */
    set_pal_entry(pal.data(), 1U, 0U, 16U, 32U);
    vid.set_palette(pal.data());
    const u32 hud_rgb = vid.palette_lut32()[1];
    assert(hud_rgb == 0x00004182U);

    /* Put HUD index 1 at x=12,13 (inside tc_rect, non-sentinel) and sentinel at x=14..30 */
    vid.set_truecolor_rect(12, 7, 222, 150, true);
    u8 *sfb = vid.screen_fb();
    u32 *back = vid.truecolor_back_fb();
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 320; x++) {
            sfb[y * 320 + x] = 1U;
            back[y * 320 + x] = hud_rgb;
        }
    }
    for (int y = 7; y <= 150; y++) {
        for (int x = 14; x <= 222; x++) {
            sfb[y * 320 + x] = kTrueColorSentinel;
        }
    }
    vid.commit_truecolor_rect(12, 7, 222, 150);

    std::vector<u8> orig_sfb(sfb, sfb + kScreenFbSize);

    /* 4x2 cursor straddling HUD (x=12,13) and truecolor sentinel (x=14,15) */
    std::vector<u32> cur_pix = {
        0x00000000U, 0x80FF0000U, 0x80FF0000U, 0xFFFF00FFU,
        0x80FF0000U, 0x80FF0000U, 0x80FF0000U, 0x00000000U
    };
    RgbaCursorView view{ cur_pix.data(), 4, 2, 1, 0, 13, 10, true };
    vid.set_rgba_cursor(view);

    /* Mutate caller buffer to ensure HostVideo copied pixel storage */
    std::fill(cur_pix.begin(), cur_pix.end(), 0xDEADBEEFU);

    vid.present();
    assert(std::memcmp(vid.screen_fb(), orig_sfb.data(), kScreenFbSize) == 0);

    const u32 r_blend = (255U * 128U + ((hud_rgb >> 16) & 0xFFU) * 127U + 128U) >> 8;
    const u32 g_blend = (0U   * 128U + ((hud_rgb >> 8)  & 0xFFU) * 127U + 128U) >> 8;
    const u32 b_blend = (0U   * 128U + (hud_rgb & 0xFFU)         * 127U + 128U) >> 8;
    const u32 expected_blend = (r_blend << 16) | (g_blend << 8) | b_blend;

    assert(video->rgb32_fb()[10 * 320 + 12] == hud_rgb);        /* alpha == 0 */
    assert(video->rgb32_fb()[10 * 320 + 13] == expected_blend); /* 0x80FF0000 over HUD */
    assert(video->rgb32_fb()[10 * 320 + 14] == expected_blend); /* 0x80FF0000 over truecolor_front_ */
    assert(video->rgb32_fb()[10 * 320 + 15] == 0x00FF00FFU);    /* alpha == 255 */
    assert(video->rgb32_fb()[11 * 320 + 12] == expected_blend);
    assert(video->rgb32_fb()[11 * 320 + 15] == hud_rgb);

    /* Partial present_rect over cursor must not erase or double-blend */
    vid.present_rect(12, 10, 15, 11);
    assert(video->rgb32_fb()[10 * 320 + 13] == expected_blend);
    assert(video->rgb32_fb()[10 * 320 + 14] == expected_blend);

    /* Move cursor via set_rgba_cursor + present_rect: old position must restore cleanly */
    std::vector<u32> cur_pix2 = {
        0x80FF0000U, 0xFFFF00FFU,
        0x00000000U, 0x80FF0000U
    };
    vid.set_rgba_cursor({ cur_pix2.data(), 2, 2, 0, 0, 100, 100, true });
    vid.present_rect(100, 100, 101, 101);
    assert(std::memcmp(vid.screen_fb(), orig_sfb.data(), kScreenFbSize) == 0);
    assert(video->rgb32_fb()[10 * 320 + 13] == hud_rgb);
    assert(video->rgb32_fb()[10 * 320 + 14] == hud_rgb);
    assert(video->rgb32_fb()[10 * 320 + 15] == hud_rgb);
    assert(video->rgb32_fb()[100 * 320 + 100] == expected_blend);
    assert(video->rgb32_fb()[100 * 320 + 101] == 0x00FF00FFU);

    /* Hide cursor -> restores underlying pixels cleanly */
    vid.set_rgba_cursor({ nullptr, 0, 0, 0, 0, 0, 0, false });
    vid.present_rect(0, 0, 1, 1);
    assert(video->rgb32_fb()[100 * 320 + 100] == hud_rgb);
    assert(video->rgb32_fb()[100 * 320 + 101] == hud_rgb);

    /* Screen-edge clipping & fade_scale == 0 */
    vid.set_rgba_cursor({ cur_pix2.data(), 2, 2, 1, 1, 0, 0, true });
    vid.present();
    assert(video->rgb32_fb()[0] == expected_blend);

    vid.set_rgba_cursor({ cur_pix2.data(), 2, 2, 0, 0, 319, 199, true });
    vid.present();
    assert(video->rgb32_fb()[199 * 320 + 319] == expected_blend);

    /* fade_scale == 0 dims semi-transparent cursor over sentinel and opaque cursor over HUD to 0 */
    vid.set_rgba_cursor({ cur_pix2.data(), 2, 2, 0, 0, 100, 100, true });
    vid.set_fade_scale(0U);
    vid.present();
    assert(video->rgb32_fb()[100 * 320 + 100] == 0x00000000U);
    assert(video->rgb32_fb()[100 * 320 + 101] == 0x00000000U);

    vid.set_rgba_cursor({ cur_pix2.data(), 2, 2, 1, 0, 319, 199, true });
    vid.present();
    assert(video->rgb32_fb()[199 * 320 + 319] == 0x00000000U);
}

void test_dump_ppm()
{
    auto video = std::make_unique<HostVideo>();
    IVideo &vid = *video;
    const char *path = "/tmp/test_video_composite.ppm";

    std::remove(path);
    assert(!video->dump_ppm(nullptr));

    vid.set_truecolor_rect(0, 0, 319, 199, true);
    vid.screen_fb()[0] = kTrueColorSentinel;
    vid.screen_fb()[63999] = kTrueColorSentinel;
    vid.truecolor_back_fb()[0] = 0x00112233U;
    vid.truecolor_back_fb()[63999] = 0x00AABBCCU;
    vid.commit_truecolor_rect(0, 0, 319, 199);
    vid.present();

    assert(video->dump_ppm(path));

    FILE *fp = std::fopen(path, "rb");
    assert(fp != nullptr);
    std::fseek(fp, 0, SEEK_END);
    const long fsize = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);

    constexpr long kExpectedSize = 15L + 320L * 200L * 3L;
    assert(fsize == kExpectedSize);

    std::vector<u8> bytes(static_cast<size_t>(fsize));
    assert(std::fread(bytes.data(), 1U, bytes.size(), fp) == bytes.size());
    std::fclose(fp);
    std::remove(path);

    const char expected_hdr[] = "P6\n320 200\n255\n";
    assert(std::memcmp(bytes.data(), expected_hdr, 15U) == 0);
    assert(bytes[15U + 0U] == 0x11U && bytes[15U + 1U] == 0x22U && bytes[15U + 2U] == 0x33U);
    const size_t last = 15U + 63999U * 3U;
    assert(bytes[last + 0U] == 0xAAU && bytes[last + 1U] == 0xBBU && bytes[last + 2U] == 0xCCU);
}

} // namespace

int main()
{
    test_sentinel_compositing_and_double_buffer();
    test_clear_truecolor_if_overlaps();
    test_fade_scale_and_palette_range_isolation();
    test_rgba_cursor_overlay_non_destructive();
    test_dump_ppm();
    std::printf("PASS\n");
    return 0;
}
