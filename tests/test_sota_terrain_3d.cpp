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
}

} // namespace

int main()
{
    test_lighting_cache_sea_and_inland_rivers();
    test_camera_row0_calibration_and_terrain_y();
    test_elevated_inland_river_pixels_visible();
    test_mini_3d_viewport_bounds();
    test_pass3_synthetic_sprites_and_zbuffer();
    std::printf("PASS\n");
    return 0;
}
