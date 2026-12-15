/*
 * test_sota_terrain_3d.cpp: Tier-2 unit tests for SotaTerrain3D lighting cache,
 * camera row-0 calibration, optical sea/inland river water, mini-3D bounds,
 * and Z-buffered sprite anchoring.
 *
 * Compiled strictly with $(HOST_RENDER_CXXFLAGS) -Isrc/plat/host (zero UI headers).
 */
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <vector>

#include "types.hpp"
#include "plat_video.hpp"
#include "host/plat_host.hpp"
#include "engine_config.hpp"
#include "game_engine.hpp"
#include "game_events.hpp"
#include "view_query.hpp"
#include "world_state.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "sprite_blitter.hpp"
#include "sota_terrain_3d.hpp"
#include "renderer.hpp"
#include "data_tables.hpp"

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

struct TestContext {
    HostFileSystem fs{};
    TestFatalHandler fatal{};
    NullGameEvents events{};
    HeadlessViewQuery view{};
    std::unique_ptr<HostVideo> video{ std::make_unique<HostVideo>() };
    std::unique_ptr<GameEngine> engine{ std::make_unique<GameEngine>(fs, fatal, events, view) };
    std::unique_ptr<AssetStore> assets{ std::make_unique<AssetStore>(*video, fs, fatal) };
    std::unique_ptr<HudState> hud{ std::make_unique<HudState>(assets.get()) };
    Rng visual_rng{};
    std::unique_ptr<SpriteBlitter> blitter{ std::make_unique<SpriteBlitter>(*assets, *video, *hud, visual_rng) };
    std::unique_ptr<SotaTerrain3D> sota{ std::make_unique<SotaTerrain3D>() };

    TestContext()
    {
        std::array<u8, 768> pal{};
        for (int i = 1; i < 256; i++) {
            pal[static_cast<size_t>(i) * 3U + 0U] = static_cast<u8>((i * 5) & 63);
            pal[static_cast<size_t>(i) * 3U + 1U] = static_cast<u8>((i * 3 + 11) & 63);
            pal[static_cast<size_t>(i) * 3U + 2U] = static_cast<u8>((i * 7 + 19) & 63);
        }
        pal[1U * 3U + 0U] = 56U; pal[1U * 3U + 1U] = 18U; pal[1U * 3U + 2U] = 12U;
        pal[2U * 3U + 0U] = 44U; pal[2U * 3U + 1U] = 44U; pal[2U * 3U + 2U] = 48U;
        pal[3U * 3U + 0U] = 63U; pal[3U * 3U + 1U] =  0U; pal[3U * 3U + 2U] = 63U;
        video->set_palette(pal.data());
        hud->init_view_rects(*video);
    }
};

void load_save000(TestContext &ctx)
{
    static constexpr const char *kPaths[] = {
        "original/STRONG.SAV/SAVE.000",
        "/tmp/strong_golden/SAVE.000"
    };
    std::vector<u8> bytes;
    for (const char *p : kPaths) {
        int fd = ctx.fs.open_read(p);
        if (fd >= 0) {
            const i32 sz = ctx.fs.size(fd);
            if (sz > 0) {
                bytes.resize(static_cast<size_t>(sz));
                const i32 got = ctx.fs.read(fd, bytes.data(), static_cast<u32>(sz));
                ctx.fs.close(fd);
                if (got == sz) {
                    break;
                }
                bytes.clear();
            } else {
                ctx.fs.close(fd);
            }
        }
    }
    assert(!bytes.empty());
    const u8 ok = ctx.engine->saves().load_from_buffer(bytes.data(), bytes.size());
    assert(ok == 1U);
}

size_t count_unique_colors(const u32 *fb, const RectBuf &rect)
{
    std::vector<u32> colors;
    colors.reserve(static_cast<size_t>(rect.x2 - rect.x1 + 1) * static_cast<size_t>(rect.y2 - rect.y1 + 1));
    for (i16 y = rect.y1; y <= rect.y2; y++) {
        for (i16 x = rect.x1; x <= rect.x2; x++) {
            colors.push_back(fb[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] & 0x00FFFFFFU);
        }
    }
    std::sort(colors.begin(), colors.end());
    colors.erase(std::unique(colors.begin(), colors.end()), colors.end());
    return colors.size();
}

void test_lighting_cache_sea_and_inland_rivers()
{
    TestContext ctx;
    load_save000(ctx);

    const WorldState &world = ctx.engine->world();
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    assert(ctx.sota->baked_generation() == world.map.terrain_generation());

    size_t sea_cnt = 0U;
    size_t river_cnt = 0U;
    size_t shadow_dark_cnt = 0U;
    size_t ao_dark_cnt = 0U;

    for (i16 y = 0; y < WorldMap::kHeight; y++) {
        for (i16 x = 0; x < WorldMap::kWidth; x++) {
            const i8 elev = world.map.elev(x, y);
            const u8 wm = world.map.water_mask(x, y);
            const float bed = ctx.sota->bed_elev_at(x, y);
            const float sh = ctx.sota->shadow_at(x, y);
            const float ao = ctx.sota->ao_at(x, y);

            assert(sh >= 0.0f && sh <= 1.0f);
            assert(ao >= 0.42f && ao <= 1.0f);
            if (sh < 0.90f) {
                shadow_dark_cnt++;
            }
            if (ao < 0.96f) {
                ao_dark_cnt++;
            }

            if (elev == 0) {
                assert(bed < 0.0f);
                sea_cnt++;
            } else if (wm != 0U) {
                assert(ctx.sota->is_river_at(x, y));
                assert(bed < static_cast<float>(elev));
                assert(ctx.sota->river_surf_at(x, y) >= static_cast<float>(elev) - 0.001f);
                river_cnt++;
            } else {
                assert(!ctx.sota->is_river_at(x, y));
            }
        }
    }

    assert(sea_cnt == 1023U);
    assert(river_cnt == 246U);
    assert(shadow_dark_cnt > 50U);
    assert(ao_dark_cnt > 100U);

    /* Generating a fractal map bumps terrain_generation and rebuilds cache lazily */
    const u32 old_gen = ctx.sota->baked_generation();
    ctx.engine->new_game(0x12345678U);
    assert(ctx.engine->world().map.terrain_generation() != old_gen);
    ctx.sota->render_viewport(ctx.engine->world(), *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    assert(ctx.sota->baked_generation() == ctx.engine->world().map.terrain_generation());
    for (i16 y = 0; y < WorldMap::kHeight; y++) {
        for (i16 x = 0; x < WorldMap::kWidth; x++) {
            const i8 elev = ctx.engine->world().map.elev(x, y);
            if (elev == 0) {
                assert(ctx.sota->bed_elev_at(x, y) < 0.0f);
            }
            if (ctx.engine->world().map.water_mask(x, y) != 0U && elev > 0) {
                assert(ctx.sota->is_river_at(x, y));
                assert(ctx.sota->bed_elev_at(x, y) < static_cast<float>(elev));
            }
            assert(ctx.sota->shadow_at(x, y) >= 0.0f && ctx.sota->shadow_at(x, y) <= 1.0f);
            assert(ctx.sota->ao_at(x, y) >= 0.42f && ctx.sota->ao_at(x, y) <= 1.0f);
        }
    }
}

void test_camera_row0_calibration_and_terrain_y()
{
    TestContext ctx;
    load_save000(ctx);

    std::array<std::vector<u32>, 3> season_frames;
    std::array<u64, 3> blue_sum{};
    std::array<u64, 3> green_sum{};

    for (u8 season = 0U; season < 3U; season++) {
        ctx.engine->world_mut().cur_season = season;
        std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
        ctx.sota->render_viewport(ctx.engine->world(), *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

        for (size_t i = 0U; i < 211U; i++) {
            assert(ctx.hud->terrain_y[i] >= 36U && ctx.hud->terrain_y[i] <= 148U);
        }

        i16 sx_m2 = 0, sx_m1 = 0, sx_0 = 0, sx_p1 = 0;
        i16 gsy = 0;
        u8 scale = 0U;
        float cz = 0.0f;
        assert(ctx.sota->project_row0_slot(-2, 1, sx_m2, gsy, scale, cz));
        assert(ctx.sota->project_row0_slot(-1, 1, sx_m1, gsy, scale, cz));
        assert(ctx.sota->project_row0_slot(0,  1, sx_0,  gsy, scale, cz));
        assert(ctx.sota->project_row0_slot(1,  1, sx_p1, gsy, scale, cz));

        const i16 w_m2 = static_cast<i16>(sx_m1 - sx_m2);
        const i16 w_m1 = static_cast<i16>(sx_0  - sx_m1);
        const i16 w_0  = static_cast<i16>(sx_p1 - sx_0);
        assert(w_m2 >= 42 && w_m2 <= 54);
        assert(w_m1 >= 42 && w_m1 <= 54);
        assert(w_0  >= 42 && w_0  <= 54);
        assert(sx_0 >= 112 && sx_0 <= 122);
        assert(scale >= 14U && scale <= 16U);

        float px = 0.0f, py = 0.0f, pcz = 0.0f;
        const float cam_x = static_cast<float>(ctx.engine->world().map_seed_y);
        const float cam_z = static_cast<float>(ctx.engine->world().map_seed_x);
        const float wy = ctx.sota->sample_world_y(cam_x, cam_z + 1.0f);
        assert(ctx.sota->project_world(cam_x, wy, cam_z + 1.0f, px, py, pcz));
        assert(std::fabs(px - static_cast<float>(sx_0)) <= 1.5f);
        assert(pcz > 1.0f);

        const size_t uniq = count_unique_colors(ctx.video->truecolor_back_fb(), ctx.hud->view_rect);
        assert(uniq > 400U);

        const u32 *fb = ctx.video->truecolor_back_fb();
        season_frames[season].assign(fb, fb + kScreenFbSize);
        for (i16 y = ctx.hud->view_rect.y1; y <= ctx.hud->view_rect.y2; y++) {
            for (i16 x = ctx.hud->view_rect.x1; x <= ctx.hud->view_rect.x2; x++) {
                const u32 c = fb[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)];
                green_sum[season] += (c >> 8) & 0xFFU;
                blue_sum[season]  += c & 0xFFU;
            }
        }
    }

    auto diff_pixels = [](const std::vector<u32> &a, const std::vector<u32> &b, const RectBuf &r) {
        size_t diffs = 0U;
        for (i16 y = r.y1; y <= r.y2; y++) {
            for (i16 x = r.x1; x <= r.x2; x++) {
                const size_t idx = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
                if (a[idx] != b[idx]) {
                    diffs++;
                }
            }
        }
        return diffs;
    };
    assert(diff_pixels(season_frames[0], season_frames[1], ctx.hud->view_rect) > 10000U);
    assert(diff_pixels(season_frames[0], season_frames[2], ctx.hud->view_rect) > 10000U);
    assert(blue_sum[2] > blue_sum[0]);
    (void)green_sum;
}

void test_elevated_inland_river_pixels_visible()
{
    TestContext ctx;
    load_save000(ctx);

    /* Position camera overlooking elevated inland river channel (120, 22..26), elev 17..24 */
    WorldState &world = ctx.engine->world_mut();
    world.map_seed_y = 120;
    world.map_seed_x = 26;
    assert(world.map.elev(120, 24) > 15 && world.map.water_mask(120, 24) != 0U);
    assert(world.map.elev(120, 25) > 15 && world.map.water_mask(120, 25) != 0U);

    world.sim_tick_count = 0U;
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    const std::vector<u32> river_tick0(ctx.video->truecolor_back_fb(), ctx.video->truecolor_back_fb() + kScreenFbSize);

    /* Animated ripples must change pixels when sim_tick_count advances */
    world.sim_tick_count = 20U;
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    const std::vector<u32> river_tick20(ctx.video->truecolor_back_fb(), ctx.video->truecolor_back_fb() + kScreenFbSize);

    /* Clear water_mask WITHOUT bumping terrain_generation() -> Pass 2 must read live water_mask! */
    const u32 gen_before = world.map.terrain_generation();
    for (i16 my = 21; my <= 27; my++) {
        for (i16 mx = 119; mx <= 122; mx++) {
            world.map.set_flags(mx, my, static_cast<u16>(world.map.flags(mx, my) & ~3U));
        }
    }
    assert(world.map.terrain_generation() == gen_before);
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    const std::vector<u32> dry_frame(ctx.video->truecolor_back_fb(), ctx.video->truecolor_back_fb() + kScreenFbSize);

    size_t river_vs_dry_diffs = 0U;
    size_t blue_river_pixels = 0U;
    size_t ripple_diffs = 0U;
    for (i16 y = 70; y <= 145; y++) {
        for (i16 x = 90; x <= 170; x++) {
            const size_t idx = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            const u32 c_riv = river_tick0[idx];
            const u32 c_dry = dry_frame[idx];
            if (c_riv != c_dry) {
                river_vs_dry_diffs++;
                const int r = static_cast<int>((c_riv >> 16) & 0xFFU);
                const int g = static_cast<int>((c_riv >> 8) & 0xFFU);
                const int b = static_cast<int>(c_riv & 0xFFU);
                if (b > r + 15 && b >= g) {
                    blue_river_pixels++;
                }
            }
            if (river_tick0[idx] != river_tick20[idx]) {
                ripple_diffs++;
            }
        }
    }

    assert(river_vs_dry_diffs > 100U);
    assert(blue_river_pixels > 80U);
    assert(ripple_diffs > 20U);

    /* Also test flooding a previously uncarved visible dry tile (121, 25) WITHOUT bumping terrain_generation() */
    const i16 flood_mx = 121;
    const i16 flood_my = 25;
    assert(!ctx.sota->is_river_at(flood_mx, flood_my) && world.map.elev(flood_mx, flood_my) > 0);
    world.map.set_flags(flood_mx, flood_my, static_cast<u16>(world.map.flags(flood_mx, flood_my) | 3U));
    assert(world.map.terrain_generation() == gen_before);
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    const u32 *flood_fb = ctx.video->truecolor_back_fb();
    size_t uncarved_flood_diffs = 0U;
    for (i16 y = 70; y <= 145; y++) {
        for (i16 x = 50; x <= 200; x++) {
            const size_t idx = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (flood_fb[idx] != dry_frame[idx]) {
                uncarved_flood_diffs++;
            }
        }
    }
    assert(uncarved_flood_diffs > 25U);
}

void test_mini_3d_viewport_bounds()
{
    TestContext ctx;
    load_save000(ctx);

    constexpr u32 kSentinelColor = 0x0013579BU;
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, kSentinelColor);
    ctx.hud->terrain_y.fill(0xBEEFU);

    ctx.sota->render_viewport(ctx.engine->world(), *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->mini_rect, true);

    const RectBuf &mr = ctx.hud->mini_rect;
    assert(mr.x1 == 239 && mr.y1 == 7 && mr.x2 == 308 && mr.y2 == 54);

    const u32 *fb = ctx.video->truecolor_back_fb();
    for (i16 y = 0; y < 200; y++) {
        for (i16 x = 0; x < 320; x++) {
            const bool inside = (x >= mr.x1 && x <= mr.x2 && y >= mr.y1 && y <= mr.y2);
            if (!inside) {
                assert(fb[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] == kSentinelColor);
            }
        }
    }
    assert(count_unique_colors(fb, mr) > 100U);
    assert(ctx.hud->terrain_y[0] == 0xBEEFU);
}

void test_pass3_synthetic_sprites_and_zbuffer()
{
    TestContext ctx;
    load_save000(ctx);

    /* Create a synthetic Type-2 building sprite (16x24, color index 1) and Type-1 wall column (12x24, index 2) */
    std::vector<u8> scratch(kScreenFbSize, 0U);
    for (int y = 0; y < 24; y++) {
        for (int x = 0; x < 16; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 1U;
        }
    }
    ScopedAssetPtr<u8> bldg_spr(*ctx.assets, ctx.blitter->capture_anchored(scratch.data(), 0, 0, 15, 23, 0, 0));

    std::fill(scratch.begin(), scratch.end(), 0U);
    for (int y = 0; y < 24; y++) {
        for (int x = 0; x < 12; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 2U;
        }
    }
    ScopedAssetPtr<u8> wall_col(*ctx.assets, ctx.blitter->capture_rle(scratch.data(), 0, 0, 11, 23));

    WorldState &world = ctx.engine->world_mut();
    world.map_seed_y = 120;
    world.map_seed_x = 9;
    /* Place building #7 (1-tile, wall_flags==0) at (120, 9) (row=0, col=0) and N/S wall #152 (wall_flags==2) at (119, 9) */
    ctx.assets->bldg_sprites_a[7][1] = bldg_spr.get();
    ctx.assets->bldg_sprites_a[152][1] = wall_col.get();
    world.map.set_obj(120, 9, 7U);
    world.map.set_obj(119, 9, 152U);

    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    assert(ctx.hud->wall_block_count >= 1U);
    const u32 pal1 = ctx.video->palette_lut32()[1];
    size_t bldg_pixels = 0U;
    for (i16 y = 60; y <= 130; y++) {
        for (i16 x = 112; x <= 145; x++) {
            const u32 c = ctx.video->truecolor_back_fb()[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)];
            if (c == pal1 || ((c >> 16) & 0xFFU) > ((c & 0xFFU) + 120U)) {
                bldg_pixels++;
            }
        }
    }
    assert(bldg_pixels > 50U);

    /* Clean up pointers to ScopedAssetPtr before destruction */
    ctx.assets->bldg_sprites_a[7][1] = nullptr;
    ctx.assets->bldg_sprites_a[152][1] = nullptr;

    /* Verify front-edge anchoring for wall_flags & 1/3 (row != 0) and wall_flags & 4 (row == 0 bridge) */
    std::fill(scratch.begin(), scratch.end(), 0U);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 48; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 3U;
        }
    }
    ScopedAssetPtr<u8> wall_slanted(*ctx.assets, ctx.blitter->capture_rle(scratch.data(), 0, 0, 47, 15));

    auto is_magenta = [](u32 c) -> bool {
        const int r = static_cast<int>((c >> 16) & 0xFFU);
        const int g = static_cast<int>((c >> 8)  & 0xFFU);
        const int b = static_cast<int>(c & 0xFFU);
        return r > 180 && b > 180 && g < 30;
    };

    /* Flatten nearby tiles so hill slopes don't occlude row-1 wall or row-0 bridge */
    for (i16 my = 7; my <= 11; my++) {
        for (i16 mx = 118; mx <= 122; mx++) {
            world.map.set_elev(mx, my, 12);
            world.map.set_flags(mx, my, 0U);
            world.map.set_obj(mx, my, 0U);
        }
    }

    /* Case A: corner wall #153 (wall_flags==0x03) on row=1 at (120, 8) -> front edge sits at wz=9.0, not wz=8.0 */
    ctx.assets->bldg_sprites_a[153][0] = wall_slanted.get();
    ctx.assets->bldg_sprites_a[153][1] = nullptr;
    world.map.set_obj(120, 8, 153U);
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    float fx1 = 0.0f, fy1 = 0.0f, fcz1 = 0.0f;
    float bx1 = 0.0f, by1 = 0.0f, bcz1 = 0.0f;
    assert(ctx.sota->project_world(120.5f, 12.0f * SotaTerrain3D::kHeightScale, 9.0f, fx1, fy1, fcz1));
    assert(ctx.sota->project_world(120.5f, 12.0f * SotaTerrain3D::kHeightScale, 8.0f, bx1, by1, bcz1));
    const i16 row1_front_y = static_cast<i16>(std::lround(fy1));
    const i16 row1_back_y  = static_cast<i16>(std::lround(by1));
    assert(row1_front_y - row1_back_y >= 10);

    size_t corner_front_px = 0U;
    for (i16 y = static_cast<i16>(row1_front_y - 11); y <= static_cast<i16>(row1_front_y - 1); y++) {
        for (i16 x = static_cast<i16>(std::lround(fx1) - 10); x <= static_cast<i16>(std::lround(fx1) + 10); x++) {
            if (is_magenta(ctx.video->truecolor_back_fb()[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)])) {
                corner_front_px++;
            }
        }
    }
    assert(corner_front_px > 60U);

    /* Case B: E/W bridge #160 (wall_flags==0x04) on row=0 at (120, 9) -> sits on wz=10.0, not wz=9.0 */
    world.map.set_obj(120, 8, 0U);
    ctx.assets->bldg_sprites_a[160][0] = wall_slanted.get();
    world.map.set_obj(120, 9, 160U);
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    float fx0 = 0.0f, fy0 = 0.0f, fcz0 = 0.0f;
    assert(ctx.sota->project_world(120.5f, 12.0f * SotaTerrain3D::kHeightScale, 10.0f, fx0, fy0, fcz0));
    const i16 row0_front_y = static_cast<i16>(std::lround(fy0));
    assert(row0_front_y - row1_front_y >= 12);

    size_t bridge_front_px = 0U;
    size_t bridge_back_px  = 0U;
    for (i16 x = static_cast<i16>(std::lround(fx0) - 12); x <= static_cast<i16>(std::lround(fx0) + 12); x++) {
        for (i16 y = static_cast<i16>(row0_front_y - 14); y <= static_cast<i16>(row0_front_y - 1); y++) {
            if (is_magenta(ctx.video->truecolor_back_fb()[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)])) {
                bridge_front_px++;
            }
        }
        for (i16 y = static_cast<i16>(row1_front_y - 14); y < static_cast<i16>(row0_front_y - 16); y++) {
            if (is_magenta(ctx.video->truecolor_back_fb()[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)])) {
                bridge_back_px++;
            }
        }
    }
    assert(bridge_front_px > 100U);
    assert(bridge_back_px == 0U);

    ctx.assets->bldg_sprites_a[153][0] = nullptr;
    ctx.assets->bldg_sprites_a[160][0] = nullptr;
}

void test_dry_concave_valley_no_false_pebbles()
{
    TestContext ctx;
    ctx.engine->new_game(0x99887766U);
    WorldState &world = ctx.engine->world_mut();
    world.cur_season = 2U; /* Winter snow makes brown false-pebble contamination starkly obvious */
    world.map_seed_y = 72;
    world.map_seed_x = 30;

    /* Steep dry concave [60, 20, 20, 60] valley: Catmull-Rom sags below bilinear raw_e with zero water */
    for (i16 my = 0; my < WorldMap::kHeight; my++) {
        for (i16 mx = 0; mx < WorldMap::kWidth; mx++) {
            world.map.set_flags(mx, my, 0U);
            world.map.set_obj(mx, my, 0U);
            const i8 e = (mx <= 71 || mx >= 74) ? static_cast<i8>(60) : static_cast<i8>(20);
            world.map.set_elev(mx, my, e);
        }
    }

    /* Case 1: Steep dry Winter concave [60, 20, 20, 60] valley must render snow/ice (b > r && g >= r), not brown pebble (r > g > b) */
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    size_t checked_winter = 0U;
    const u32 *fb = ctx.video->truecolor_back_fb();
    for (float wz = 28.0f; wz <= 30.0f; wz += 0.5f) {
        const float wy = ctx.sota->sample_world_y(72.5f, wz);
        float sx = 0.0f, sy = 0.0f, cz = 0.0f;
        if (ctx.sota->project_world(72.5f, wy, wz, sx, sy, cz)) {
            const i16 ix = static_cast<i16>(std::lround(sx));
            const i16 iy = static_cast<i16>(std::lround(sy));
            if (ix >= ctx.hud->view_rect.x1 && ix <= ctx.hud->view_rect.x2 &&
                iy >= ctx.hud->view_rect.y1 && iy <= ctx.hud->view_rect.y2) {
                const u32 c = fb[static_cast<size_t>(iy) * 320U + static_cast<size_t>(ix)];
                const int r = static_cast<int>((c >> 16) & 0xFFU);
                const int g = static_cast<int>((c >> 8)  & 0xFFU);
                const int b = static_cast<int>(c & 0xFFU);
                assert(b > r);
                assert(g >= r);
                checked_winter++;
            }
        }
    }
    assert(checked_winter >= 3U);

    /* Case 2: Dry Summer concave [30, 15, 15, 30] valley must stay green meadow (g > r + 10), not brown pebble (r > g) */
    world.cur_season = 0U;
    for (i16 my = 0; my < WorldMap::kHeight; my++) {
        for (i16 mx = 0; mx < WorldMap::kWidth; mx++) {
            const i8 e = (mx <= 71 || mx >= 74) ? static_cast<i8>(30) : static_cast<i8>(15);
            world.map.set_elev(mx, my, e);
        }
    }
    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    size_t checked_summer = 0U;
    for (float wz = 28.0f; wz <= 30.0f; wz += 0.5f) {
        const float wy = ctx.sota->sample_world_y(72.5f, wz);
        float sx = 0.0f, sy = 0.0f, cz = 0.0f;
        if (ctx.sota->project_world(72.5f, wy, wz, sx, sy, cz)) {
            const i16 ix = static_cast<i16>(std::lround(sx));
            const i16 iy = static_cast<i16>(std::lround(sy));
            if (ix >= ctx.hud->view_rect.x1 && ix <= ctx.hud->view_rect.x2 &&
                iy >= ctx.hud->view_rect.y1 && iy <= ctx.hud->view_rect.y2) {
                const u32 c = fb[static_cast<size_t>(iy) * 320U + static_cast<size_t>(ix)];
                const int r = static_cast<int>((c >> 16) & 0xFFU);
                const int g = static_cast<int>((c >> 8)  & 0xFFU);
                assert(g > r + 10);
                checked_summer++;
            }
        }
    }
    assert(checked_summer >= 3U);
}

void test_dry_elev1_coastal_meadow_not_flooded()
{
    TestContext ctx;
    ctx.engine->new_game(0x11223344U);
    WorldState &world = ctx.engine->world_mut();
    world.cur_season = 0U;
    world.map_seed_y = 72;
    world.map_seed_x = 30;

    /* Sea (elev == 0) on mx <= 70 or my <= 25; dry coastal meadow (elev == 1) directly adjacent */
    for (i16 my = 0; my < WorldMap::kHeight; my++) {
        for (i16 mx = 0; mx < WorldMap::kWidth; mx++) {
            world.map.set_flags(mx, my, 0U);
            world.map.set_obj(mx, my, 0U);
            const i8 e = (mx <= 70 || my <= 25) ? static_cast<i8>(0) : static_cast<i8>(1);
            world.map.set_elev(mx, my, e);
        }
    }

    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    const u32 *fb = ctx.video->truecolor_back_fb();
    size_t checked_meadow = 0U;
    for (float wz = 26.5f; wz <= 29.5f; wz += 1.0f) {
        for (float wx = 71.5f; wx <= 73.5f; wx += 1.0f) {
            const float wy = ctx.sota->sample_world_y(wx, wz);
            float sx = 0.0f, sy = 0.0f, cz = 0.0f;
            if (ctx.sota->project_world(wx, wy, wz, sx, sy, cz)) {
                const i16 ix = static_cast<i16>(std::lround(sx));
                const i16 iy = static_cast<i16>(std::lround(sy));
                if (ix >= ctx.hud->view_rect.x1 && ix <= ctx.hud->view_rect.x2 &&
                    iy >= ctx.hud->view_rect.y1 && iy <= ctx.hud->view_rect.y2) {
                    const u32 c = fb[static_cast<size_t>(iy) * 320U + static_cast<size_t>(ix)];
                    const int r = static_cast<int>((c >> 16) & 0xFFU);
                    const int g = static_cast<int>((c >> 8)  & 0xFFU);
                    const int b = static_cast<int>(c & 0xFFU);
                    /* Must render green meadow, never flooded cyan water or white shoreline foam */
                    assert(g > r + 15);
                    assert(g > b + 20);
                    checked_meadow++;
                }
            }
        }
    }
    assert(checked_meadow >= 6U);

    /* Adjacent sea tiles (elev == 0) must still render blue sea water */
    size_t checked_sea = 0U;
    for (float wz = 22.5f; wz <= 24.5f; wz += 1.0f) {
        for (float wx = 68.5f; wx <= 71.5f; wx += 1.0f) {
            float sx = 0.0f, sy = 0.0f, cz = 0.0f;
            if (ctx.sota->project_world(wx, SotaTerrain3D::kWaterLevel, wz, sx, sy, cz)) {
                const i16 ix = static_cast<i16>(std::lround(sx));
                const i16 iy = static_cast<i16>(std::lround(sy));
                if (ix >= ctx.hud->view_rect.x1 && ix <= ctx.hud->view_rect.x2 &&
                    iy >= ctx.hud->view_rect.y1 && iy <= ctx.hud->view_rect.y2) {
                    const u32 c = fb[static_cast<size_t>(iy) * 320U + static_cast<size_t>(ix)];
                    const int r = static_cast<int>((c >> 16) & 0xFFU);
                    const int b = static_cast<int>(c & 0xFFU);
                    assert(b > r + 15);
                    checked_sea++;
                }
            }
        }
    }
    assert(checked_sea >= 6U);
}

void test_terrain_slope_sign_and_clamp()
{
    TestContext ctx;
    load_save000(ctx);
    WorldState &world = ctx.engine->world_mut();
    world.map_seed_y = 120;
    world.map_seed_x = 9;

    auto set_col0_profile = [&](i8 left_e, i8 right_e) {
        for (i16 my = 8; my <= 11; my++) {
            for (i16 mx = 118; mx <= 122; mx++) {
                world.map.set_flags(mx, my, 0U);
                world.map.set_elev(mx, my, (mx <= 120) ? left_e : right_e);
            }
        }
    };

    /* Uphill to the right (elev 10 -> 30): sy2 < sy1 => terrain_slope > 0 (matches Terrain3DRenderer & BattleAI) */
    set_col0_profile(10, 30);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    assert(ctx.hud->terrain_slope[static_cast<size_t>(140 - 12)] > 7);

    /* Downhill to the right (elev 30 -> 10): sy2 > sy1 => terrain_slope < 0 */
    set_col0_profile(30, 10);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    assert(ctx.hud->terrain_slope[static_cast<size_t>(140 - 12)] < -7);

    /* Extreme cliff (elev 0 -> 127): clamped safely inside [-127, 127] (no i8 wrap in ClassicViewQuery) */
    set_col0_profile(0, 127);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    for (i16 s : ctx.hud->terrain_slope) {
        assert(s >= -127 && s <= 127);
    }
    assert(ctx.hud->terrain_slope[static_cast<size_t>(140 - 12)] == 127);
}

void test_terrain3d_renderer_wiring_and_clears()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    auto video  = std::make_unique<HostVideo>();
    auto engine = std::make_unique<GameEngine>(fs, fatal, events, view);
    auto assets = std::make_unique<AssetStore>(*video, fs, fatal);
    auto hud    = std::make_unique<HudState>(assets.get());

    std::array<u8, 768> pal{};
    for (int i = 1; i < 256; i++) {
        pal[static_cast<size_t>(i) * 3U + 0U] = static_cast<u8>((i * 5) & 63);
        pal[static_cast<size_t>(i) * 3U + 1U] = static_cast<u8>((i * 3 + 11) & 63);
        pal[static_cast<size_t>(i) * 3U + 2U] = static_cast<u8>((i * 7 + 19) & 63);
    }
    pal[0xE0U * 3U + 0U] = 63U; pal[0xE0U * 3U + 1U] = 63U; pal[0xE0U * 3U + 2U] = 0U;
    pal[kTrueColorSentinel * 3U + 2U] = 63U;
    video->set_palette(pal.data());

    /* Load SAVE.000 via filesystem (try original or /tmp golden) */
    {
        std::vector<u8> bytes;
        for (const char *p : { "original/STRONG.SAV/SAVE.000", "/tmp/strong_golden/SAVE.000" }) {
            int fd = fs.open_read(p);
            if (fd >= 0) {
                const i32 sz = fs.size(fd);
                if (sz > 0) {
                    bytes.resize(static_cast<size_t>(sz));
                    if (fs.read(fd, bytes.data(), static_cast<u32>(sz)) == sz) {
                        fs.close(fd);
                        break;
                    }
                    bytes.clear();
                }
                fs.close(fd);
            }
        }
        assert(!bytes.empty());
        assert(engine->saves().load_from_buffer(bytes.data(), bytes.size()) == 1U);
    }

    hud->init_view_rects(*video);
    engine->config_mut().suppress_msgs = 1U;
    auto renderer = std::make_unique<GameRenderer>(*video, *assets, *hud, *engine);
    renderer->terrain3d().build_proj_tables();

    /* 1. use_sota() reflects config_.sota_terrain_3d && video_.supports_truecolor() */
    engine->config_mut().sota_terrain_3d = 1U;
    video->set_truecolor_enabled(true);
    assert(renderer->terrain3d().use_sota());
    engine->config_mut().sota_terrain_3d = 0U;
    assert(!renderer->terrain3d().use_sota());
    engine->config_mut().sota_terrain_3d = 1U;
    video->set_truecolor_enabled(false);
    assert(!renderer->terrain3d().use_sota());
    video->set_truecolor_enabled(true);

    /* 2. render_terrain_and_horizon offscreen -> copy_rect double-buffered truecolor sync */
    hud->view_rect.fb = video->scratch_fb();
    std::memset(video->scratch_fb(), 0, kScreenFbSize);
    std::memset(video->screen_fb(), 2U, kScreenFbSize);
    renderer->terrain3d().calc_cam_elev();
    renderer->terrain3d().render_terrain_and_horizon();

    /* Scratch has kTrueColorSentinel, screen_fb still untouched before copy_rect */
    assert(video->scratch_fb()[80 * 320 + 100] == kTrueColorSentinel);
    assert(video->screen_fb()[80 * 320 + 100] == 2U);
    /* present() before copy_rect still reads uncommitted truecolor_front_ (0) at sentinel */
    video->present();
    assert(video->rgb32_fb()[80 * 320 + 100] == video->palette_lut32()[2U]);

    renderer->terrain3d().copy_rect(&hud->view_rect);
    hud->view_rect.fb = video->screen_fb();
    assert(video->screen_fb()[80 * 320 + 100] == kTrueColorSentinel);
    assert(count_unique_colors(video->rgb32_fb(), hud->view_rect) > 300U);

    /* 3. draw_3d_overlays & draw_front_walls in SOTA mode skip classic draw_foreground cliffs */
    std::vector<u8> scratch(kScreenFbSize, 0U);
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 48; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 5U;
        }
    }
    ScopedAssetPtr<u8> wall_front(*assets, renderer->blitter().capture_rle(scratch.data(), 0, 0, 47, 6));
    std::fill(scratch.begin(), scratch.end(), 0U);
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 16; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 6U;
        }
    }
    ScopedAssetPtr<u8> scaff_spr(*assets, renderer->blitter().capture_rle(scratch.data(), 0, 0, 15, 11));
    auto *scaff_dat = reinterpret_cast<DatEntry *>(scaff_spr.get());
    for (auto &ptr : assets->csite_small)   { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_walk)   { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_hammer) { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_saw)    { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_climb)  { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_carry)  { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_dig)    { ptr = scaff_dat; }

    WorldState &w = engine->world_mut();
    w.build_queue_count = 1U;
    w.build_queue[0].x = w.map_seed_y;
    w.build_queue[0].y = w.map_seed_x;
    w.build_queue[0].width_tiles = 1U;
    w.build_queue[0].max_frames = 1U;
    w.build_queue[0].frame = 0U;
    w.build_queue[0].state = 1U;
    w.build_queue[0].timer = 0U;
    hud->view_build_slots = { -1, -1, 0, -1 };
    hud->view_build_cont  = { 0U, 0U, 0U, 0U };

    assets->bldg_sprites_a[151][2] = wall_front.get();
    w.map.set_obj(w.map_seed_y, w.map_seed_x, 151U); /* wall_flags == 1 */
    w.map.set_obj(static_cast<i16>(w.map_seed_y - 1), w.map_seed_x, 152U); /* wall_flags == 2 */

    renderer->terrain3d().draw_3d_overlays(&hud->view_rect);
    /* Foreground cliff corner far from scaffold at (20, 148) must stay kTrueColorSentinel (not painted 1993 cliff) */
    assert(video->screen_fb()[148 * 320 + 20] == kTrueColorSentinel);
    assert(hud->wall_block_count >= 1U);

    renderer->terrain3d().draw_front_walls(&hud->view_rect);
    i16 sx0 = 0, gsy0 = 0;
    u8 sc0 = 16U;
    float cz0 = 0.0f;
    assert(renderer->terrain3d().sota().project_row0_slot(0, 1, sx0, gsy0, sc0, cz0));
    assert(video->screen_fb()[145 * 320 + sx0 + 4] == 5U);

    /* Clear temporary pointers cleanly */
    assets->bldg_sprites_a[151][2] = nullptr;
    for (auto &ptr : assets->csite_small)   { ptr = nullptr; }
    for (auto &ptr : assets->worker_walk)   { ptr = nullptr; }
    for (auto &ptr : assets->worker_hammer) { ptr = nullptr; }
    for (auto &ptr : assets->worker_saw)    { ptr = nullptr; }
    for (auto &ptr : assets->worker_climb)  { ptr = nullptr; }
    for (auto &ptr : assets->worker_carry)  { ptr = nullptr; }
    for (auto &ptr : assets->worker_dig)    { ptr = nullptr; }

    /* 4. render_mini_3d + Map2DRenderer::draw_overview_map preserves mini_rect truecolor! */
    std::memset(video->screen_fb(), 1U, kScreenFbSize);
    renderer->terrain3d().render_mini_3d(true, renderer->map2d());
    video->commit_truecolor_rect(239, 7, 308, 54);
    assert(video->screen_fb()[20 * 320 + 270] == kTrueColorSentinel);
    renderer->map2d().draw_overview_map();
    video->present();
    assert(count_unique_colors(video->rgb32_fb(), hud->mini_rect) > 50U);

    /* draw_minimap clears mini truecolor rect */
    renderer->map2d().draw_minimap();
    video->screen_fb()[20 * 320 + 270] = kTrueColorSentinel;
    video->present();
    assert(video->rgb32_fb()[20 * 320 + 270] == video->palette_lut32()[kTrueColorSentinel]);

    /* SOTA -> Classic toggle transition clears main viewport truecolor rect */
    engine->config_mut().sota_terrain_3d = 1U;
    renderer->terrain3d().render_terrain_and_horizon();
    renderer->terrain3d().copy_rect(&hud->view_rect);
    engine->config_mut().sota_terrain_3d = 0U;
    renderer->terrain3d().render_terrain_and_horizon();
    video->screen_fb()[80 * 320 + 100] = kTrueColorSentinel;
    video->present();
    assert(video->rgb32_fb()[80 * 320 + 100] == video->palette_lut32()[kTrueColorSentinel]);
}

void test_winter_mountain_behind_camera_no_black_blob()
{
    auto world = std::make_unique<WorldState>();
    world->map.allocate();
    world->cur_season = 2U; /* Winter */
    world->map_seed_y = 116;
    world->map_seed_x = 43;

    /* Snowy valley north & at camera (y <= 43, elev = 18), tall mountain immediately south (y = 44..48, elev = 105) */
    for (i16 y = 0; y < WorldMap::kHeight; y++) {
        for (i16 x = 0; x < WorldMap::kWidth; x++) {
            i8 e = 18;
            if (y >= 44 && y <= 48 && x >= 113 && x <= 122) {
                const int dx = static_cast<int>(x) - 117;
                const int dy = static_cast<int>(y) - 46;
                const int d2 = dx * dx + dy * dy;
                e = static_cast<i8>(std::max(18, 108 - d2 * 10));
            }
            world->map.set_elev(x, y, e);
        }
    }

    auto video = std::make_unique<HostVideo>();
    HostFileSystem fs;
    auto assets = std::make_unique<AssetStore>(*video, fs);
    auto hud = std::make_unique<HudState>();
    Rng rng;
    SpriteBlitter blitter(*assets, *video, *hud, rng);
    SotaTerrain3D sota;

    u8 pal[768]{};
    for (int i = 0; i < 256; i++) {
        pal[i * 3 + 0] = 32;
        pal[i * 3 + 1] = 32;
        pal[i * 3 + 2] = 32;
    }
    video->set_mode(0x13);
    video->set_palette(pal);

    const RectBuf clip{ 12, 7, 222, 150, video->scratch_fb() };
    sota.render_viewport(*world, *hud, *assets, blitter, *video, clip, false);
    const u32 *fb = video->truecolor_back_fb();

    /* Count crushed near-black pixels (mountain-underside blob) and bright snowy valley pixels */
    u32 crushed_black = 0U;
    u32 snow_px = 0U;
    for (int y = clip.y1; y <= clip.y2; y++) {
        for (int x = clip.x1; x <= clip.x2; x++) {
            const u32 px = fb[y * 320 + x];
            const u32 r = (px >> 16) & 0xFFU;
            const u32 g = (px >> 8)  & 0xFFU;
            const u32 b = px & 0xFFU;
            if (r < 28U && g < 28U && b < 28U) {
                crushed_black++;
            }
            if (y >= 90 && r > 120U && g > 125U && b > 140U) {
                snow_px++;
            }
        }
    }
    assert(crushed_black == 0U);
    assert(snow_px > 5000U);

    /* Also step south onto (116, 44) (mountain shoulder edge): must render sunlit
     * snowy foreground apron with zero crushed-black or dark vertical cutaway wall. */
    world->map_seed_x = 44;
    sota.render_viewport(*world, *hud, *assets, blitter, *video, clip, false);
    u32 edge_dark = 0U;
    for (int y = clip.y1; y <= clip.y2; y++) {
        for (int x = clip.x1; x <= clip.x2; x++) {
            const u32 px = fb[y * 320 + x];
            const u32 r = (px >> 16) & 0xFFU;
            const u32 g = (px >> 8)  & 0xFFU;
            const u32 b = px & 0xFFU;
            if (r < 55U && g < 55U && b < 65U) {
                edge_dark++;
            }
        }
    }
    assert(edge_dark == 0U);
}

void test_season_change_fadeout_does_not_blacken_bitmaps()
{
    TestContext ctx;
    WorldState &world = ctx.engine->world_mut();
    world.map.allocate();
    for (i16 y = 0; y < WorldMap::kHeight; y++) {
        for (i16 x = 0; x < WorldMap::kWidth; x++) {
            world.map.set_elev(x, y, 20);
        }
    }
    world.map_seed_y = 40;
    world.map_seed_x = 30;
    world.cur_season = 1U;
    world.season_idx = 0U;

    /* Place a synthetic bright building (24x32, color index 1 = red) on row 1 col 0 */
    std::vector<u8> scratch(kScreenFbSize, 0U);
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 24; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 1U;
        }
    }
    ScopedAssetPtr<u8> spr(*ctx.assets, ctx.blitter->capture_anchored(scratch.data(), 0, 0, 23, 31, 0, 0));
    ctx.assets->bldg_sprites_a[10][0] = spr.get();
    ctx.assets->bldg_sprites_a[10][1] = spr.get();
    ctx.assets->bldg_sprites_a[10][2] = spr.get();

    TileDef td{};
    td.bldg_id   = 10U;
    td.condition = 8U;
    world.tile_defs.assign(2U, TileDef{});
    world.tile_defs[1] = td;
    world.map.set_obj(40, 29, 1U);
    world.map.bump_terrain_generation();

    const RectBuf clip = ctx.hud->view_rect;

    /* Baseline render with full palette */
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, clip, false);
    const u32 *fb = ctx.video->truecolor_back_fb();
    u32 red_baseline = 0U;
    for (int y = clip.y1; y <= clip.y2; y++) {
        for (int x = clip.x1; x <= clip.x2; x++) {
            const u32 px = fb[y * 320 + x];
            const u32 r = (px >> 16) & 0xFFU;
            const u32 g = (px >> 8)  & 0xFFU;
            const u32 b = px & 0xFFU;
            if (r > 130U && g < 90U && b < 80U) {
                red_baseline++;
            }
        }
    }
    assert(red_baseline > 100U);

    /* Simulate on_season_will_change(): fade_out_palette() zeroes video palette & fade_scale */
    std::array<u8, 768> zero_pal{};
    ctx.video->set_palette(zero_pal.data());
    ctx.video->set_fade_scale(0U);

    /* Simulate on_season_changed(): rebuild_screen(0) runs BEFORE fade_in_palette() */
    world.cur_season = 2U;
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, clip, false);

    /* Building pixels in truecolor_back_fb MUST NOT be baked pure black! */
    u32 red_after_fade = 0U;
    u32 pure_black_bldg = 0U;
    for (int y = clip.y1; y <= clip.y2; y++) {
        for (int x = clip.x1; x <= clip.x2; x++) {
            const u32 px = fb[y * 320 + x];
            const u32 r = (px >> 16) & 0xFFU;
            const u32 g = (px >> 8)  & 0xFFU;
            const u32 b = px & 0xFFU;
            if (r > 130U && g < 90U && b < 80U) {
                red_after_fade++;
            }
            if (r == 0U && g == 0U && b == 0U) {
                pure_black_bldg++;
            }
        }
    }
    assert(pure_black_bldg == 0U);
    assert(red_after_fade > 100U);
}

void test_row0_sun_vis_and_active_pal_lut()
{
    TestContext ctx;
    /* Before first render_viewport(): default sun_vis is 255 and active_pal_lut is nullptr */
    assert(ctx.sota->active_pal_lut() == nullptr);
    assert(ctx.sota->row0_sun_vis(-50) == 255U);
    assert(ctx.sota->row0_sun_vis(12)  == 255U);
    assert(ctx.sota->row0_sun_vis(117) == 255U);
    assert(ctx.sota->row0_sun_vis(222) == 255U);
    assert(ctx.sota->row0_sun_vis(500) == 255U);

    /* Synthetic ridge heightfield: tall mountain on x <= 68, z >= 31 casts shadow over left half of row 0 */
    ctx.engine->new_game(0x13572468U);
    WorldState &world = ctx.engine->world_mut();
    world.cur_season = 0U;
    world.map_seed_y = 72;
    world.map_seed_x = 30;
    for (i16 my = 0; my < WorldMap::kHeight; my++) {
        for (i16 mx = 0; mx < WorldMap::kWidth; mx++) {
            world.map.set_flags(mx, my, 0U);
            world.map.set_obj(mx, my, 0U);
            const i8 e = (mx <= 68 && my >= 31) ? static_cast<i8>(45) : static_cast<i8>(10);
            world.map.set_elev(mx, my, e);
        }
    }
    world.map.bump_terrain_generation();

    std::fill_n(ctx.video->truecolor_back_fb(), kScreenFbSize, 0U);
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);

    /* Out-of-range X clamps cleanly to [12, 222] */
    assert(ctx.sota->row0_sun_vis(-50) == ctx.sota->row0_sun_vis(12));
    assert(ctx.sota->row0_sun_vis(500) == ctx.sota->row0_sun_vis(222));

    /* Left half (mountain-shadowed) has lower sun_vis than right half (sunlit) */
    const u8 shadowed_edge = ctx.sota->row0_sun_vis(12);
    const u8 shadowed_col  = ctx.sota->row0_sun_vis(45);
    const u8 sunlit_col    = ctx.sota->row0_sun_vis(200);
    const u8 sunlit_edge   = ctx.sota->row0_sun_vis(222);
    assert(shadowed_edge < 150U);
    assert(shadowed_col  < 150U);
    assert(sunlit_col == 255U);
    assert(sunlit_edge == 255U);
    assert(sunlit_col > shadowed_col);

    /* Calling video.set_palette(all_zero_pal) must NOT blacken active_pal_lut() */
    const u32 *lut_before = ctx.sota->active_pal_lut();
    assert(lut_before != nullptr);
    const u32 pal1_before = lut_before[1];
    const u32 pal3_before = lut_before[3];
    assert((pal1_before & 0x00FFFFFFU) != 0U);
    assert((pal3_before & 0x00FFFFFFU) != 0U);

    std::array<u8, 768> zero_pal{};
    ctx.video->set_palette(zero_pal.data());
    ctx.video->set_fade_scale(0U);

    const u32 *lut_after = ctx.sota->active_pal_lut();
    assert(lut_after != nullptr);
    assert(lut_after[1] == pal1_before);
    assert(lut_after[3] == pal3_before);
    assert(((lut_after[1] >> 16) & 0xFFU) > 150U);
    assert(((lut_after[3] >> 16) & 0xFFU) > 200U && (lut_after[3] & 0xFFU) > 200U);

    /* Even re-rendering during hardware fadeout preserves bright active_pal_lut() */
    ctx.sota->render_viewport(world, *ctx.hud, *ctx.assets, *ctx.blitter, *ctx.video, ctx.hud->view_rect, false);
    const u32 *lut_rerender = ctx.sota->active_pal_lut();
    assert(lut_rerender != nullptr);
    assert(lut_rerender[1] == pal1_before);
    assert(lut_rerender[3] == pal3_before);
}

void test_sota_draw_3d_overlays_writes_truecolor()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    auto video  = std::make_unique<HostVideo>();
    auto engine = std::make_unique<GameEngine>(fs, fatal, events, view);
    auto assets = std::make_unique<AssetStore>(*video, fs, fatal);
    auto hud    = std::make_unique<HudState>(assets.get());

    std::array<u8, 768> pal{};
    for (int i = 1; i < 256; i++) {
        pal[static_cast<size_t>(i) * 3U + 0U] = static_cast<u8>((i * 5) & 63);
        pal[static_cast<size_t>(i) * 3U + 1U] = static_cast<u8>((i * 3 + 11) & 63);
        pal[static_cast<size_t>(i) * 3U + 2U] = static_cast<u8>((i * 7 + 19) & 63);
    }
    pal[3U * 3U + 0U] = 63U; pal[3U * 3U + 1U] = 0U; pal[3U * 3U + 2U] = 63U;
    pal[kTrueColorSentinel * 3U + 2U] = 63U;
    video->set_palette(pal.data());

    {
        std::vector<u8> bytes;
        for (const char *p : { "original/STRONG.SAV/SAVE.000", "/tmp/strong_golden/SAVE.000" }) {
            int fd = fs.open_read(p);
            if (fd >= 0) {
                const i32 sz = fs.size(fd);
                if (sz > 0) {
                    bytes.resize(static_cast<size_t>(sz));
                    if (fs.read(fd, bytes.data(), static_cast<u32>(sz)) == sz) {
                        fs.close(fd);
                        break;
                    }
                    bytes.clear();
                }
                fs.close(fd);
            }
        }
        assert(!bytes.empty());
        assert(engine->saves().load_from_buffer(bytes.data(), bytes.size()) == 1U);
    }

    hud->init_view_rects(*video);
    engine->config_mut().suppress_msgs = 1U;
    engine->config_mut().sota_terrain_3d = 1U;
    video->set_truecolor_enabled(true);

    auto renderer = std::make_unique<GameRenderer>(*video, *assets, *hud, *engine);
    renderer->terrain3d().build_proj_tables();

    auto render_clean_sota_terrain = [&]() {
        hud->view_rect.fb = video->scratch_fb();
        std::memset(video->scratch_fb(), 0, kScreenFbSize);
        std::memset(video->screen_fb(), 2U, kScreenFbSize);
        renderer->terrain3d().calc_cam_elev();
        renderer->terrain3d().render_terrain_and_horizon();
        renderer->terrain3d().copy_rect(&hud->view_rect);
        hud->view_rect.fb = video->screen_fb();
    };

    auto assert_all_view_sentinel = [&]() {
        for (i16 y = hud->view_rect.y1; y <= hud->view_rect.y2; y++) {
            for (i16 x = hud->view_rect.x1; x <= hud->view_rect.x2; x++) {
                assert(video->screen_fb()[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] == kTrueColorSentinel);
            }
        }
    };

    auto count_color_in_view = [&](u32 target_rgb) -> size_t {
        size_t cnt = 0U;
        const u32 *fb = video->truecolor_back_fb();
        for (i16 y = hud->view_rect.y1; y <= hud->view_rect.y2; y++) {
            for (i16 x = hud->view_rect.x1; x <= hud->view_rect.x2; x++) {
                if ((fb[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] & 0x00FFFFFFU) ==
                    (target_rgb & 0x00FFFFFFU)) {
                    cnt++;
                }
            }
        }
        return cnt;
    };

    WorldState &w = engine->world_mut();
    for (i16 mx = static_cast<i16>(w.map_seed_y - 3); mx <= static_cast<i16>(w.map_seed_y + 3); mx++) {
        w.map.set_obj(mx, w.map_seed_x, 0U);
    }

    render_clean_sota_terrain();
    assert_all_view_sentinel();
    const u32 *active_lut = renderer->terrain3d().sota().active_pal_lut();
    assert(active_lut != nullptr);
    const u32 magenta_rgb = active_lut[3];
    assert((magenta_rgb & 0x00FFFFFFU) == 0x00FF00FFU);
    assert(count_color_in_view(magenta_rgb) == 0U);

    /* Case A: Construction scaffold on row 0 composites into truecolor_back_fb(), leaving screen_fb at sentinel */
    std::vector<u8> scratch(kScreenFbSize, 0U);
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 16; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 3U;
        }
    }
    ScopedAssetPtr<u8> scaff_spr(*assets, renderer->blitter().capture_rle(scratch.data(), 0, 0, 15, 11));
    auto *scaff_dat = reinterpret_cast<DatEntry *>(scaff_spr.get());
    for (auto &ptr : assets->csite_small)   { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_walk)   { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_hammer) { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_saw)    { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_climb)  { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_carry)  { ptr = scaff_dat; }
    for (auto &ptr : assets->worker_dig)    { ptr = scaff_dat; }

    w.build_queue_count = 1U;
    w.build_queue[0].x = w.map_seed_y;
    w.build_queue[0].y = w.map_seed_x;
    w.build_queue[0].width_tiles = 1U;
    w.build_queue[0].max_frames = 1U;
    w.build_queue[0].frame = 0U;
    w.build_queue[0].state = 1U;
    w.build_queue[0].timer = 0U;
    hud->view_build_slots = { -1, -1, 0, -1 };
    hud->view_build_cont  = { 0U, 0U, 0U, 0U };

    renderer->terrain3d().draw_3d_overlays(&hud->view_rect);
    assert_all_view_sentinel();
    assert(count_color_in_view(magenta_rgb) >= 100U);

    /* Case B: Animated building on row 0 composites using active_pal_lut() even if hardware DAC faded to zero */
    w.build_queue_count = 0U;
    hud->view_build_slots = { -1, -1, -1, -1 };
    for (auto &ptr : assets->csite_small)   { ptr = nullptr; }
    for (auto &ptr : assets->worker_walk)   { ptr = nullptr; }
    for (auto &ptr : assets->worker_hammer) { ptr = nullptr; }
    for (auto &ptr : assets->worker_saw)    { ptr = nullptr; }
    for (auto &ptr : assets->worker_climb)  { ptr = nullptr; }
    for (auto &ptr : assets->worker_carry)  { ptr = nullptr; }
    for (auto &ptr : assets->worker_dig)    { ptr = nullptr; }

    render_clean_sota_terrain();
    assert(count_color_in_view(magenta_rgb) == 0U);

    std::fill(scratch.begin(), scratch.end(), 0U);
    for (int y = 0; y < 20; y++) {
        for (int x = 0; x < 20; x++) {
            scratch[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] = 3U;
        }
    }
    ScopedAssetPtr<u8> anim_spr(*assets, renderer->blitter().capture_anchored(scratch.data(), 0, 0, 19, 19, 0, 0));
    assets->init_bldg_anim_frames();
    for (auto &ptr : assets->bldg_anim_frames[1]) { ptr = anim_spr.get(); }
    assets->bldg_anim_flags[113][1] = 2U;
    assert(w.tile_defs.size() > 113U && w.tile_defs[113].bldg_id == 113U);
    w.map.set_obj(w.map_seed_y, w.map_seed_x, 113U);

    std::array<u8, 768> zero_pal{};
    video->set_palette(zero_pal.data());
    video->set_fade_scale(0U);

    renderer->terrain3d().draw_3d_overlays(&hud->view_rect);
    assert_all_view_sentinel();
    assert(count_color_in_view(magenta_rgb) >= 200U);

    /* Case C: Classic 8-bit mode writes directly to clip->fb without touching truecolor_back_fb() */
    video->set_palette(pal.data());
    engine->config_mut().sota_terrain_3d = 0U;
    constexpr u32 kTcCanary = 0x00112233U;
    std::fill_n(video->truecolor_back_fb(), kScreenFbSize, kTcCanary);
    std::memset(video->screen_fb(), 0x10U, kScreenFbSize);
    hud->view_rect.fb = video->screen_fb();
    renderer->terrain3d().calc_cam_elev();
    renderer->terrain3d().draw_3d_overlays(&hud->view_rect);

    size_t idx3_in_8bit = 0U;
    for (i16 y = hud->view_rect.y1; y <= hud->view_rect.y2; y++) {
        for (i16 x = hud->view_rect.x1; x <= hud->view_rect.x2; x++) {
            const size_t off = static_cast<size_t>(y) * 320U + static_cast<size_t>(x);
            if (video->screen_fb()[off] == 3U) {
                idx3_in_8bit++;
            }
            assert(video->truecolor_back_fb()[off] == kTcCanary);
        }
    }
    assert(idx3_in_8bit >= 200U);

    assets->bldg_anim_flags[113][1] = 0U;
    for (auto &ptr : assets->bldg_anim_frames[1]) { ptr = nullptr; }
    w.map.set_obj(w.map_seed_y, w.map_seed_x, 0U);
}

} // namespace

int main()
{
    test_lighting_cache_sea_and_inland_rivers();
    test_camera_row0_calibration_and_terrain_y();
    test_elevated_inland_river_pixels_visible();
    test_mini_3d_viewport_bounds();
    test_pass3_synthetic_sprites_and_zbuffer();
    test_dry_concave_valley_no_false_pebbles();
    test_dry_elev1_coastal_meadow_not_flooded();
    test_terrain_slope_sign_and_clamp();
    test_terrain3d_renderer_wiring_and_clears();
    test_winter_mountain_behind_camera_no_black_blob();
    test_season_change_fadeout_does_not_blacken_bitmaps();
    test_row0_sun_vis_and_active_pal_lut();
    test_sota_draw_3d_overlays_writes_truecolor();
    std::printf("PASS\n");
    return 0;
}
