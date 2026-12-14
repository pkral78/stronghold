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
#include <type_traits>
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
#include "rgba_sprite.hpp"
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
    static_assert(!std::is_copy_constructible_v<HostVideo>);
    static_assert(!std::is_copy_assignable_v<HostVideo>);
    static_assert(!std::is_move_constructible_v<HostVideo>);
    static_assert(!std::is_move_assignable_v<HostVideo>);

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

void write_bytes_file(IFileSystem &fs, const char *path, const std::vector<u8> &bytes)
{
    const int fd = fs.open_write(path);
    assert(fd >= 0);
    const i32 written = fs.write(fd, bytes.data(), static_cast<u32>(bytes.size()));
    assert(written == static_cast<i32>(bytes.size()));
    fs.close(fd);
}

void append_bgra(std::vector<u8> &out, u32 argb)
{
    out.push_back(static_cast<u8>(argb & 0xFFU));
    out.push_back(static_cast<u8>((argb >> 8) & 0xFFU));
    out.push_back(static_cast<u8>((argb >> 16) & 0xFFU));
    out.push_back(static_cast<u8>((argb >> 24) & 0xFFU));
}

std::vector<u8> make_tga_header(u8 id_len, u8 cmap_type, u8 img_type,
                                u16 w, u16 h, u8 bpp, u8 desc)
{
    std::vector<u8> hdr(18U, 0U);
    hdr[0] = id_len;
    hdr[1] = cmap_type;
    hdr[2] = img_type;
    hdr[12] = static_cast<u8>(w & 0xFFU);
    hdr[13] = static_cast<u8>(w >> 8);
    hdr[14] = static_cast<u8>(h & 0xFFU);
    hdr[15] = static_cast<u8>(h >> 8);
    hdr[16] = bpp;
    hdr[17] = desc;
    return hdr;
}

void test_tga_loader_uncompressed_and_rle()
{
    HostFileSystem fs;
    const std::array<u32, 6> top_down_expected = {
        0xFF112233U, 0x80445566U, 0x00778899U,
        0xFFAABBCCU, 0x40DDEEFFU, 0xFF010203U
    };

    /* 1. Uncompressed Type 2, bottom-up (bit 5 = 0) with 3-byte image ID */
    {
        const char *path = "/tmp/test_rgba_t2_bu.tga";
        std::vector<u8> bytes = make_tga_header(3U, 0U, 2U, 3U, 2U, 32U, 0x08U);
        bytes.push_back('I');
        bytes.push_back('D');
        bytes.push_back('!');
        /* Bottom row first (row 1), then top row (row 0) */
        for (size_t x = 0; x < 3U; x++) {
            append_bgra(bytes, top_down_expected[3U + x]);
        }
        for (size_t x = 0; x < 3U; x++) {
            append_bgra(bytes, top_down_expected[x]);
        }
        write_bytes_file(fs, path, bytes);

        RgbaSprite spr;
        assert(RgbaSprite::load_tga(fs, path, spr));
        fs.remove(path);
        assert(spr.width == 3U && spr.height == 2U);
        assert(spr.pixels.size() == 6U);
        for (size_t i = 0; i < 6U; i++) {
            assert(spr.pixels[i] == top_down_expected[i]);
        }
    }

    /* 2. Uncompressed Type 2, top-down (bit 5 = 1 -> desc 0x28) */
    {
        const char *path = "/tmp/test_rgba_t2_td.tga";
        std::vector<u8> bytes = make_tga_header(0U, 0U, 2U, 3U, 2U, 32U, 0x28U);
        for (u32 px : top_down_expected) {
            append_bgra(bytes, px);
        }
        write_bytes_file(fs, path, bytes);

        RgbaSprite spr;
        assert(RgbaSprite::load_tga(fs, path, spr));
        fs.remove(path);
        assert(spr.width == 3U && spr.height == 2U);
        for (size_t i = 0; i < 6U; i++) {
            assert(spr.pixels[i] == top_down_expected[i]);
        }
    }

    /* 3. RLE Type 10, top-down AND bottom-up, mixing RLE packets and raw packets */
    {
        const std::array<u32, 12> img = {
            0xFFFF0000U, 0xFFFF0000U, 0xFFFF0000U, 0x8000FF00U,
            0x000000FFU, 0xFF123456U, 0xFF789ABCU, 0xFF789ABCU,
            0xFF789ABCU, 0xFF789ABCU, 0x40112233U, 0xFF445566U
        };

        /* Top-down RLE: RLE(3), RAW(3), RLE(4), RAW(2) */
        const char *td_path = "/tmp/test_rgba_t10_td.tga";
        std::vector<u8> td = make_tga_header(0U, 0U, 10U, 4U, 3U, 32U, 0x28U);
        td.push_back(0x82U); /* RLE count 3 */
        append_bgra(td, img[0]);
        td.push_back(0x02U); /* RAW count 3 */
        append_bgra(td, img[3]);
        append_bgra(td, img[4]);
        append_bgra(td, img[5]);
        td.push_back(0x83U); /* RLE count 4 */
        append_bgra(td, img[6]);
        td.push_back(0x01U); /* RAW count 2 */
        append_bgra(td, img[10]);
        append_bgra(td, img[11]);
        write_bytes_file(fs, td_path, td);

        RgbaSprite spr_td;
        assert(RgbaSprite::load_tga(fs, td_path, spr_td));
        fs.remove(td_path);
        assert(spr_td.width == 4U && spr_td.height == 3U);
        for (size_t i = 0; i < 12U; i++) {
            assert(spr_td.pixels[i] == img[i]);
        }

        /* Bottom-up RLE */
        const char *bu_path = "/tmp/test_rgba_t10_bu.tga";
        std::vector<u8> bu = make_tga_header(0U, 0U, 10U, 4U, 3U, 32U, 0x08U);
        /* Row 2: RAW(4) */
        bu.push_back(0x03U);
        for (size_t x = 0; x < 4U; x++) {
            append_bgra(bu, img[8U + x]);
        }
        /* Row 1: RAW(2), RLE(2) */
        bu.push_back(0x01U);
        append_bgra(bu, img[4]);
        append_bgra(bu, img[5]);
        bu.push_back(0x81U);
        append_bgra(bu, img[6]);
        /* Row 0: RLE(3), RAW(1) */
        bu.push_back(0x82U);
        append_bgra(bu, img[0]);
        bu.push_back(0x00U);
        append_bgra(bu, img[3]);
        write_bytes_file(fs, bu_path, bu);

        RgbaSprite spr_bu;
        assert(RgbaSprite::load_tga(fs, bu_path, spr_bu));
        fs.remove(bu_path);
        assert(spr_bu.width == 4U && spr_bu.height == 3U);
        for (size_t i = 0; i < 12U; i++) {
            assert(spr_bu.pixels[i] == img[i]);
        }
    }

    /* 4. Reject invalid files: missing, short header, 24-bit, color-mapped, zero dims, truncated RLE */
    {
        RgbaSprite out;
        assert(!RgbaSprite::load_tga(fs, nullptr, out));
        assert(!RgbaSprite::load_tga(fs, "/tmp/does_not_exist_12345.tga", out));

        const char *bad_path = "/tmp/test_rgba_bad.tga";

        /* Short header */
        write_bytes_file(fs, bad_path, std::vector<u8>(10U, 0U));
        assert(!RgbaSprite::load_tga(fs, bad_path, out));

        /* 24-bit TGA */
        std::vector<u8> b24 = make_tga_header(0U, 0U, 2U, 2U, 2U, 24U, 0x20U);
        b24.resize(18U + 12U, 0xAAU);
        write_bytes_file(fs, bad_path, b24);
        assert(!RgbaSprite::load_tga(fs, bad_path, out));

        /* Unsupported image type (type 1 color-mapped) */
        std::vector<u8> t1 = make_tga_header(0U, 1U, 1U, 2U, 2U, 32U, 0x28U);
        t1.resize(18U + 16U, 0U);
        write_bytes_file(fs, bad_path, t1);
        assert(!RgbaSprite::load_tga(fs, bad_path, out));

        /* Zero width */
        std::vector<u8> zdim = make_tga_header(0U, 0U, 2U, 0U, 2U, 32U, 0x28U);
        write_bytes_file(fs, bad_path, zdim);
        assert(!RgbaSprite::load_tga(fs, bad_path, out));

        /* Truncated type 2 payload */
        std::vector<u8> trunc2 = make_tga_header(0U, 0U, 2U, 2U, 2U, 32U, 0x28U);
        trunc2.resize(18U + 12U, 0U);
        write_bytes_file(fs, bad_path, trunc2);
        assert(!RgbaSprite::load_tga(fs, bad_path, out));

        /* RLE packet overrun */
        std::vector<u8> rle_over = make_tga_header(0U, 0U, 10U, 2U, 1U, 32U, 0x28U);
        rle_over.push_back(0x84U); /* count 5 > 2 pixels */
        append_bgra(rle_over, 0xFFFFFFFFU);
        write_bytes_file(fs, bad_path, rle_over);
        assert(!RgbaSprite::load_tga(fs, bad_path, out));

        fs.remove(bad_path);
    }
}

void test_from_paletted_rect_with_shadow()
{
    std::array<u32, 256> lut{};
    lut[1] = 0x00112233U;
    lut[2] = 0x00AABBCCU;

    const std::array<u8, 16> src = {
        0U, 0U, 0U, 0U,
        0U, 1U, 0U, 0U,
        0U, 0U, 0U, 0U,
        0U, 2U, 0U, 1U
    };

    const RgbaSprite no_shadow = RgbaSprite::from_paletted_rect(src.data(), 4U, 4U, lut.data(), false, 1, 2);
    assert(no_shadow.width == 4U && no_shadow.height == 4U);
    assert(no_shadow.anchor_x == 1 && no_shadow.anchor_y == 2);
    assert(no_shadow.pixels[0] == 0x00000000U);
    assert(no_shadow.pixels[1 * 4 + 1] == 0xFF112233U);
    assert(no_shadow.pixels[2 * 4 + 2] == 0x00000000U);
    assert(no_shadow.pixels[3 * 4 + 1] == 0xFFAABBCCU);
    assert(no_shadow.pixels[3 * 4 + 3] == 0xFF112233U);

    const RgbaSprite shadowed = RgbaSprite::from_paletted_rect(src.data(), 4U, 4U, lut.data(), true, 1, 2);
    assert(shadowed.pixels[1 * 4 + 1] == 0xFF112233U);
    assert(shadowed.pixels[2 * 4 + 2] == (110U << 24)); /* (1+1, 1+1) drop shadow */
    assert(shadowed.pixels[1 * 4 + 2] == 0x00000000U); /* (2, 1) stays transparent */
    assert(shadowed.pixels[2 * 4 + 1] == 0x00000000U); /* (1, 2) stays transparent */
    assert(shadowed.pixels[3 * 4 + 1] == 0xFFAABBCCU);
    assert(shadowed.pixels[3 * 4 + 3] == 0xFF112233U);

    /* Drop shadow must not clobber opaque pixel at (x+1, y+1) */
    const std::array<u8, 4> src_diag = { 1U, 0U, 0U, 2U };
    const RgbaSprite diag = RgbaSprite::from_paletted_rect(src_diag.data(), 2U, 2U, lut.data(), true);
    assert(diag.pixels[0] == 0xFF112233U);
    assert(diag.pixels[3] == 0xFFAABBCCU);
}

void test_blit_rgba32_zbuf_occlusion_and_crossfade()
{
    auto video = std::make_unique<HostVideo>();
    HostFileSystem fs;
    Rng visual_rng;
    AssetStore assets(*video, fs);
    auto hud = std::make_unique<HudState>(&assets);
    SpriteBlitter blitter(assets, *video, *hud, visual_rng);

    const RectBuf clip{ 12, 7, 222, 150, nullptr };
    const i16 zbuf_w = static_cast<i16>(clip.x2 - clip.x1 + 1);
    const i16 zbuf_h = static_cast<i16>(clip.y2 - clip.y1 + 1);
    std::vector<u32> rgb_fb(kScreenFbSize, 0x00000000U);
    std::vector<float> zbuf(static_cast<size_t>(zbuf_w) * static_cast<size_t>(zbuf_h), 100.0f);

    /* Un-zbuffered blit_rgba32: alpha=0 skip, alpha=128 blend, alpha=255 copy, clip & flip_x */
    RgbaSprite spr;
    spr.width = 4U;
    spr.height = 1U;
    spr.pixels = {
        0x00FF0000U, /* A=0 */
        0x80C86432U, /* A=128 over 0x00643210 */
        0xFFC86432U, /* A=255 (200, 100, 50) */
        0x40FFFFFFU  /* A=64 */
    };
    rgb_fb[7 * 320 + 12] = 0x00112233U;
    rgb_fb[7 * 320 + 13] = 0x00643210U;
    blitter.blit_rgba32(spr, 12, 7, clip, rgb_fb.data(), 16U, false);
    assert(rgb_fb[7 * 320 + 12] == 0x00112233U); /* A=0 skipped */
    const u32 r_50 = (200U * 128U + 100U * 127U + 128U) >> 8;
    const u32 g_50 = (100U * 128U + 50U  * 127U + 128U) >> 8;
    const u32 b_50 = (50U  * 128U + 16U  * 127U + 128U) >> 8;
    assert(rgb_fb[7 * 320 + 13] == ((r_50 << 16) | (g_50 << 8) | b_50));
    assert(rgb_fb[7 * 320 + 14] == 0x00C86432U); /* A=255 copied */

    /* flip_x + left-edge clip (x=11 clips pixel 0 of flipped row -> pixel index 2 is at x=12) */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00000000U);
    rgb_fb[7 * 320 + 11] = 0x00ABCDEFU; /* outside clip.x1=12: must remain untouched */
    blitter.blit_rgba32(spr, 11, 7, clip, rgb_fb.data(), 16U, true);
    assert(rgb_fb[7 * 320 + 11] == 0x00ABCDEFU);
    assert(rgb_fb[7 * 320 + 12] == 0x00C86432U); /* flipped src[2] lands at x=12 */
    assert(rgb_fb[7 * 320 + 14] == 0x00000000U); /* flipped src[0] (A=0) skipped */

    /* Downscale scale_16=8 (kScaleMasks[8] = 0x5555 -> even cols 0,2 & even rows 0,2) + anchor */
    RgbaSprite scaled_spr;
    scaled_spr.width = 4U;
    scaled_spr.height = 4U;
    scaled_spr.anchor_x = 2;
    scaled_spr.anchor_y = 2;
    scaled_spr.pixels.assign(16U, 0xFF010203U);
    scaled_spr.pixels[0 * 4 + 0] = 0xFFAA0000U;
    scaled_spr.pixels[0 * 4 + 2] = 0xFF00BB00U;
    scaled_spr.pixels[2 * 4 + 0] = 0xFF0000CCU;
    scaled_spr.pixels[2 * 4 + 2] = 0xFFDDDDDDU;
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00000000U);
    /* anchor (2,2) at scale=8 shifts origin by -((8*2)>>4) = -1 -> top-left (19, 19) */
    blitter.blit_rgba32(scaled_spr, 20, 20, clip, rgb_fb.data(), 8U, false);
    assert(rgb_fb[19 * 320 + 19] == 0x00AA0000U);
    assert(rgb_fb[19 * 320 + 20] == 0x0000BB00U);
    assert(rgb_fb[20 * 320 + 19] == 0x000000CCU);
    assert(rgb_fb[20 * 320 + 20] == 0x00DDDDDDU);
    assert(rgb_fb[19 * 320 + 21] == 0x00000000U);

    /* Z-buffered blit_rgba32_zbuf */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00643210U);
    std::fill(zbuf.begin(), zbuf.end(), 10.0f);

    /* Pixel (12, 8): closer occluder at z=4.0f -> sprite at depth_z=4.26f (> 4.25f) must be rejected */
    zbuf[(8 - clip.y1) * zbuf_w + (12 - clip.x1)] = 4.0f;
    /* Pixel (13, 8): equal depth z=4.26f (<= 4.26f + 0.25f) -> passes and a=128 blends & updates zbuf */
    zbuf[(8 - clip.y1) * zbuf_w + (13 - clip.x1)] = 4.26f;
    /* Pixel (14, 8): pass 1 damaged-building at z=4.26f -> pass 2 crossfade at depth_z=4.26f passes */
    zbuf[(8 - clip.y1) * zbuf_w + (14 - clip.x1)] = 4.26f;
    /* Pixel (15, 8): z=10.0f, a=64 (< 128) -> blends color, does NOT overwrite zbuf */
    zbuf[(8 - clip.y1) * zbuf_w + (15 - clip.x1)] = 10.0f;

    RgbaSprite zspr;
    zspr.width = 4U;
    zspr.height = 1U;
    zspr.pixels = {
        0xFFC86432U, /* (12,8): A=255 -> rejected */
        0x80C86432U, /* (13,8): A=128 -> blends & updates zbuf */
        0xFFC86432U, /* (14,8): A=255 -> passes equal depth & sun_vis=0.0f darkens to 0.76x */
        0x40C86432U  /* (15,8): A=64  -> blends color, leaves zbuf at 10.0f */
    };

    blitter.blit_rgba32_zbuf(zspr, 12, 8, clip, rgb_fb.data(), zbuf.data(), zbuf_w,
                             4.26f, 0.0f, 16U, false);

    /* (12,8) rejected */
    assert(rgb_fb[8 * 320 + 12] == 0x00643210U);
    assert(zbuf[(8 - clip.y1) * zbuf_w + (12 - clip.x1)] == 4.0f);

    /* 0.76x darkened (200, 100, 50) -> (152, 76, 38) */
    assert(rgb_fb[8 * 320 + 14] == 0x00984C26U);
    assert(zbuf[(8 - clip.y1) * zbuf_w + (14 - clip.x1)] == 4.26f);

    /* (13,8) a=128 blends 50% of darkened (152, 76, 38) over (100, 50, 16) and updates zbuf */
    const u32 rz = (152U * 128U + 100U * 127U + 128U) >> 8;
    const u32 gz = (76U  * 128U + 50U  * 127U + 128U) >> 8;
    const u32 bz = (38U  * 128U + 16U  * 127U + 128U) >> 8;
    assert(rgb_fb[8 * 320 + 13] == ((rz << 16) | (gz << 8) | bz));
    assert(zbuf[(8 - clip.y1) * zbuf_w + (13 - clip.x1)] == 4.26f);

    /* (15,8) a=64 blends color but does NOT update zbuf (< 128) */
    assert(rgb_fb[8 * 320 + 15] != 0x00643210U);
    assert(zbuf[(8 - clip.y1) * zbuf_w + (15 - clip.x1)] == 10.0f);
}

void test_paletted_rgb32_zbuf_blitters()
{
    auto video = std::make_unique<HostVideo>();
    HostFileSystem fs;
    Rng visual_rng;
    AssetStore assets(*video, fs);
    auto hud = std::make_unique<HudState>(&assets);
    SpriteBlitter blitter(assets, *video, *hud, visual_rng);

    std::array<u32, 256> lut{};
    lut[1] = 0x00C86432U;
    lut[2] = 0x003264C8U;
    lut[0x35] = 0x00403020U;

    /* Create synthetic Type-1 and Type-2 sprites using SpriteBlitter::capture_* */
    std::vector<u8> scratch(kScreenFbSize, 0U);
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            scratch[y * 320 + x] = (x == y) ? 2U : 1U;
        }
    }
    ScopedAssetPtr<u8> spr_t1(assets, blitter.capture_rle(scratch.data(), 0, 0, 7, 7));
    ScopedAssetPtr<u8> spr_t2(assets, blitter.capture_anchored(scratch.data(), 0, 0, 7, 7, 2, 3));

    const RectBuf clip{ 12, 7, 222, 150, nullptr };
    const i16 zbuf_w = static_cast<i16>(clip.x2 - clip.x1 + 1);
    const i16 zbuf_h = static_cast<i16>(clip.y2 - clip.y1 + 1);
    std::vector<u32> rgb_fb(kScreenFbSize, 0x00FFFFFFU);
    std::vector<float> zbuf(static_cast<size_t>(zbuf_w) * static_cast<size_t>(zbuf_h), 50.0f);

    /* Type-2 blit_rgb32_zbuf at (20, 20) with anchor (2,3) -> top-left (18, 17) */
    blitter.blit_rgb32_zbuf(spr_t2.get(), 20, 20, clip, 16U, 0,
                            rgb_fb.data(), zbuf.data(), zbuf_w, lut.data(), 5.0f, 1.0f);
    assert(rgb_fb[17 * 320 + 18] == 0x003264C8U);
    assert(rgb_fb[17 * 320 + 19] == 0x00C86432U);
    assert(zbuf[(17 - clip.y1) * zbuf_w + (18 - clip.x1)] == 5.0f);

    /* Type-2 flipped & scaled (scale=8, flip=1): eff_ax = 7-2 = 5 -> dx = 30 - ((8*5)>>4) = 28, dy = 20 - ((8*3)>>4) = 19 */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00FFFFFFU);
    std::fill(zbuf.begin(), zbuf.end(), 50.0f);
    blitter.blit_rgb32_zbuf(spr_t2.get(), 30, 20, clip, 8U, 1,
                            rgb_fb.data(), zbuf.data(), zbuf_w, lut.data(), 5.0f, 1.0f);
    /* Kept flipped cols 0,2,4,6 of row 0 correspond to orig cols 7,5,3,1 (all lut[1]), width 4 -> x=28..31 */
    assert(rgb_fb[19 * 320 + 28] == 0x00C86432U);
    assert(rgb_fb[19 * 320 + 31] == 0x00C86432U);
    assert(rgb_fb[19 * 320 + 32] == 0x00FFFFFFU);

    /* Re-establish unflipped (20, 20) depth=5.0f for crossfade test */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00FFFFFFU);
    std::fill(zbuf.begin(), zbuf.end(), 50.0f);
    blitter.blit_rgb32_zbuf(spr_t2.get(), 20, 20, clip, 16U, 0,
                            rgb_fb.data(), zbuf.data(), zbuf_w, lut.data(), 5.0f, 1.0f);

    /* Type-2 blit_tinted_rgb32_zbuf with thresh=255, color=0 (keeps all pixels) at equal depth */
    std::fill(hud->noise_lut.begin(), hud->noise_lut.end(), 100U);
    blitter.blit_tinted_rgb32_zbuf(spr_t2.get(), 20, 20, clip, 16U, 0, 0U, 255U, 0U,
                                   rgb_fb.data(), zbuf.data(), zbuf_w, lut.data(), 5.0f, 0.0f);
    assert(rgb_fb[17 * 320 + 19] == 0x00984C26U); /* 0.76x darkened lut[1] */

    /* blit_column_rgb32_zbuf (pre-offset y1/y2) */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00000000U);
    std::fill(zbuf.begin(), zbuf.end(), 50.0f);
    blitter.blit_column_rgb32_zbuf(spr_t1.get(), 30, 20, 16U, 24, 16U,
                                   clip, rgb_fb.data(), zbuf.data(), zbuf_w, lut.data(), 6.0f, 1.0f);
    assert(rgb_fb[20 * 320 + 30] == 0x003264C8U);
    assert(rgb_fb[24 * 320 + 30] == 0x003264C8U);

    /* blit_slanted_rgb32_zbuf subtracts (h*s)>>4 = (8*16)>>4 = 8 internally -> top at y=30-8=22 */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00000000U);
    std::fill(zbuf.begin(), zbuf.end(), 50.0f);
    blitter.blit_slanted_rgb32_zbuf(spr_t1.get(), 40, 30, 16U, 47, 30, 16U,
                                    clip, 0, rgb_fb.data(), zbuf.data(), zbuf_w, lut.data(), 7.0f, 1.0f);
    assert(rgb_fb[22 * 320 + 40] == 0x003264C8U);
    assert(zbuf[(22 - clip.y1) * zbuf_w + (40 - clip.x1)] == 7.0f);

    /* blit_foliage_line_rgb32_zbuf adds (s*56)>>4 = 56 internally and draws 0x35 line + sprites */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00000000U);
    std::fill(zbuf.begin(), zbuf.end(), 50.0f);
    blitter.blit_foliage_line_rgb32_zbuf(spr_t1.get(), spr_t1.get(), 60, 20, 16U, 60, 28, 16U,
                                         clip, 4U, rgb_fb.data(), zbuf.data(), zbuf_w, lut.data(), 8.0f, 1.0f);
    /* y1 + 56 = 76; sprite drawn at (60-7=53, 76-2=74) */
    assert(rgb_fb[74 * 320 + 53] == 0x003264C8U);
    assert(zbuf[(74 - clip.y1) * zbuf_w + (53 - clip.x1)] == 8.0f);

    /* draw_contact_shadow_zbuf darkens inside ellipse, respects zbuf, leaves zbuf unchanged */
    std::fill(rgb_fb.begin(), rgb_fb.end(), 0x00C8C8C8U);
    std::fill(zbuf.begin(), zbuf.end(), 10.0f);
    zbuf[(50 - clip.y1) * zbuf_w + (51 - clip.x1)] = 2.0f; /* closer occluder at (51, 50) */
    SpriteBlitter::draw_contact_shadow_zbuf(rgb_fb.data(), zbuf.data(), zbuf_w, clip,
                                            50, 50, 4, 2, 9.0f, 1.0f);
    assert(rgb_fb[50 * 320 + 50] < 0x00C8C8C8U);  /* center darkened */
    assert(rgb_fb[50 * 320 + 51] == 0x00C8C8C8U); /* occluded pixel untouched */
    assert(rgb_fb[50 * 320 + 54] == 0x00C8C8C8U); /* r2 == 1.0f edge untouched */
    assert(zbuf[(50 - clip.y1) * zbuf_w + (50 - clip.x1)] == 10.0f); /* zbuf unchanged */
}

} // namespace

int main()
{
    test_sentinel_compositing_and_double_buffer();
    test_clear_truecolor_if_overlaps();
    test_fade_scale_and_palette_range_isolation();
    test_rgba_cursor_overlay_non_destructive();
    test_dump_ppm();
    test_tga_loader_uncompressed_and_rle();
    test_from_paletted_rect_with_shadow();
    test_blit_rgba32_zbuf_occlusion_and_crossfade();
    test_paletted_rgb32_zbuf_blitters();
    std::printf("PASS\n");
    return 0;
}
