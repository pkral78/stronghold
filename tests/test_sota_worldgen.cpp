/*
 * test_sota_worldgen.cpp: Tier-1 headless unit tests for EngineConfig::sota_terrain_3d,
 * WorldMap::terrain_generation() / operator==, classic worldgen preservation, and
 * pure integer fixed-point fractal world generation invariants.
 *
 * Compiled strictly with HOST_CORE_CXXFLAGS (-Iinclude/core -Isrc/plat/fs) + -Isrc/plat/host
 * and linked ONLY against libstronghold_core.a + plat_fs_host.o.
 */
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include "engine_config.hpp"
#include "world_map.hpp"
#include "scope_guard.hpp"
#include "game_engine.hpp"
#include "data_tables.hpp"
#include "plat_fs_host.hpp"

using namespace stronghold;

namespace {

class TestFatalHandler final : public IFatalHandler {
public:
    [[noreturn]] void fatal_error(int err) override
    {
        std::fprintf(stderr, "Unexpected core fatal_error(%d)\n", err);
        throw GameExit{ err };
    }
};

void test_terrain_generation_and_equality()
{
    WorldMap a;
    WorldMap b;

    u32 gen = a.terrain_generation();
    assert(gen >= 1U);

    a.allocate();
    assert(a.terrain_generation() == gen + 1U);
    gen = a.terrain_generation();

    b.allocate();

    a.set_elev(10, 12, 25);
    assert(a.terrain_generation() == gen + 1U);
    gen = a.terrain_generation();

    a.clear_all();
    assert(a.terrain_generation() == gen + 1U);
    gen = a.terrain_generation();

    (void)a.raw_elev_span();
    assert(a.terrain_generation() == gen + 1U);
    gen = a.terrain_generation();

    (void)a.raw_flags_span();
    assert(a.terrain_generation() == gen + 1U);
    gen = a.terrain_generation();

    a.bump_terrain_generation();
    assert(a.terrain_generation() == gen + 1U);
    gen = a.terrain_generation();

    /* Const raw spans must not mutate terrain_generation */
    const WorldMap &const_a = a;
    (void)const_a.raw_elev_span();
    (void)const_a.raw_flags_span();
    assert(a.terrain_generation() == gen);

    /* Identical elev/flags/objs must compare == despite different terrain_generation counts */
    a.clear_all();
    b.clear_all();
    a.set_elev(5, 7, 18);
    a.set_elev(5, 7, 18);
    a.bump_terrain_generation();
    a.bump_terrain_generation();
    b.set_elev(5, 7, 18);

    a.set_flags(5, 7, 3U);
    b.set_flags(5, 7, 3U);
    a.set_obj(5, 7, 42U);
    b.set_obj(5, 7, 42U);

    assert(a.terrain_generation() != b.terrain_generation());
    assert(a == b);

    /* Modifying elev, flags, or objs breaks equality */
    b.set_elev(5, 7, 19);
    assert(!(a == b));
    b.set_elev(5, 7, 18);
    assert(a == b);

    b.set_flags(5, 7, 1U);
    assert(!(a == b));
    b.set_flags(5, 7, 3U);
    assert(a == b);

    b.set_obj(5, 7, 43U);
    assert(!(a == b));
}

void test_classic_worldgen_unchanged()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    /* Default config enables SOTA 3D terrain */
    EngineConfig default_cfg;
    assert(default_cfg.sota_terrain_3d == 1U);

    GameEngine eng1(fs, fatal, events, view);
    GameEngine eng2(fs, fatal, events, view);
    eng1.config_mut().sota_terrain_3d = 0U;
    eng2.config_mut().sota_terrain_3d = 0U;

    const u32 gen1_before = eng1.world().map.terrain_generation();
    eng1.new_game(0x12345678U);
    eng2.new_game(0x12345678U);
    assert(eng1.world().map.terrain_generation() > gen1_before);

    assert(eng1.world().map == eng2.world().map);
    assert(std::memcmp(eng1.world().map.raw_elev_span().data(),
                       eng2.world().map.raw_elev_span().data(),
                       WorldMap::kSize) == 0);
    assert(std::memcmp(eng1.world().map.raw_flags_span().data(),
                       eng2.world().map.raw_flags_span().data(),
                       WorldMap::kSize * sizeof(u16)) == 0);

    /* Classic path with sota_terrain_3d = 0U matches suppress_msgs = 1U scanline path */
    GameEngine eng_suppress(fs, fatal, events, view);
    GameEngine eng_classic_direct(fs, fatal, events, view);
    eng_suppress.config_mut().sota_terrain_3d = 1U;
    eng_suppress.config_mut().suppress_msgs   = 1U;
    eng_classic_direct.config_mut().sota_terrain_3d = 0U;
    eng_classic_direct.config_mut().suppress_msgs   = 0U;

    eng_suppress.rng().seed(0xABCDEF01U);
    eng_classic_direct.rng().seed(0xABCDEF01U);
    eng_suppress.world_mut().river_count       = 20U;
    eng_classic_direct.world_mut().river_count = 20U;
    eng_suppress.world_gen().generate_map();
    eng_classic_direct.world_gen().generate_map();

    assert(std::memcmp(eng_suppress.world().map.raw_elev_span().data(),
                       eng_classic_direct.world().map.raw_elev_span().data(),
                       WorldMap::kSize) == 0);
    assert(std::memcmp(eng_suppress.world().map.raw_flags_span().data(),
                       eng_classic_direct.world().map.raw_flags_span().data(),
                       WorldMap::kSize * sizeof(u16)) == 0);

    /* SOTA fractal worldgen produces a distinct heightmap from classic for the same seed */
    GameEngine eng_sota(fs, fatal, events, view);
    eng_sota.new_game(0x12345678U);
    assert(!(eng_sota.world().map == eng1.world().map));
}

void test_fractal_worldgen_invariants()
{
    static constexpr std::array<u32, 10> kSeeds = {
        1U,
        100U,
        0x12345678U,
        0x87654321U,
        0xDEADBEEFU,
        0xCAFEBABEU,
        42U,
        999U,
        0x7FFFFFFFU,
        0xA55AA55AU
    };

    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    for (u32 seed : kSeeds) {
        GameEngine eng_a(fs, fatal, events, view);
        GameEngine eng_b(fs, fatal, events, view);

        assert(eng_a.config().sota_terrain_3d == 1U);
        assert(eng_a.config().suppress_msgs == 0U);

        eng_a.world_mut().difficulty = 2U;
        eng_b.world_mut().difficulty = 2U;

        const u32 gen_before = eng_a.world().map.terrain_generation();
        eng_a.new_game(seed);
        eng_b.new_game(seed);

        const WorldMap &map = eng_a.world().map;
        assert(map.terrain_generation() > gen_before);
        assert(map == eng_b.world().map);
        assert(std::memcmp(map.raw_elev_span().data(),
                           eng_b.world().map.raw_elev_span().data(),
                           WorldMap::kSize) == 0);

        /* Elevation bounds [0..127] and water fraction [8%, 40%] */
        size_t water_tiles = 0U;
        for (i16 y = 0; y < WorldMap::kHeight; y++) {
            for (i16 x = 0; x < WorldMap::kWidth; x++) {
                const i8 e = map.elev(x, y);
                assert(e >= 0 && e <= 127);
                if (e == 0) {
                    water_tiles++;
                }
            }
        }
        assert(water_tiles * 100U >= WorldMap::kSize * 8U);
        assert(water_tiles * 100U <= WorldMap::kSize * 40U);

        /* Initial camera spawn around (72, 30) is dry */
        assert(map.elev(72, 30) > 0);

        /* Each of the 4 quadrants has >= 4 distinct x%4==0 check_flat_area(x, y, 4) sites */
        std::array<int, 4> quad_sites{};
        for (i16 y = 0; y < WorldMap::kHeight - 1; y++) {
            for (i16 x = 0; x <= WorldMap::kWidth - 5; x += 4) {
                if (map.check_flat_area(x, y, 4)) {
                    const int q = (x >= 74 ? 1 : 0) + (y >= 30 ? 2 : 0);
                    quad_sites[static_cast<size_t>(q)]++;
                }
            }
        }
        for (int q = 0; q < 4; q++) {
            assert(quad_sites[static_cast<size_t>(q)] >= 4);
        }

        /* place_stronghold() succeeds for player + 3 AI lords without failing */
        WorldState &w = eng_a.world_mut();
        w.regions[0] = std::make_unique<Region>();
        std::memset(w.regions[0].get(), 0, sizeof(Region));
        w.regions[0]->is_active     = 1U;
        w.regions[0]->side          = 0U;
        w.regions[0]->char_class    = 0;
        w.regions[0]->unit_type     = 0U;
        w.regions[0]->self_idx      = 0U;
        w.regions[0]->castle_rank   = 1U;
        w.regions[0]->unit_size_cap = 5U;
        w.regions[0]->sheet_flags   = to_raw(SheetFlag::Active);
        for (u8 a = 0U; a < 6U; a++) {
            w.regions[0]->abilities[a] = 12U;
        }
        w.region_count       = 1U;
        w.pending_place_reg  = 1U;
        w.player_party_count = 1U;

        i16 place_x = 72;
        i16 place_y = 30;
        if (!map.check_flat_area(static_cast<i16>(place_x - 2), place_y, 4)) {
            bool found = false;
            for (i16 r = 1; r < 60 && !found; r++) {
                for (i16 y = 0; y < WorldMap::kHeight - 1 && !found; y++) {
                    for (i16 x = 4; x <= WorldMap::kWidth - 4 && !found; x += 4) {
                        const i16 dist = static_cast<i16>(
                            (x > 72 ? x - 72 : 72 - x) + (y > 30 ? y - 30 : 30 - y));
                        if (dist <= r && map.check_flat_area(static_cast<i16>(x - 2), y, 4)) {
                            place_x = x;
                            place_y = y;
                            found   = true;
                        }
                    }
                }
            }
            assert(found);
        }

        eng_a.set_camera_tile(place_x, place_y);
        eng_a.construction().place_stronghold(2);
        assert(w.pending_place_reg == 0U);
        assert(w.regions[0]->castle_x == place_x);
        assert(w.regions[0]->castle_y == place_y);

        int ai_lords = 0;
        for (u8 r = 0U; r < w.region_count; r++) {
            if (w.regions[r] != nullptr && w.regions[r]->is_active != 0U && w.regions[r]->side != 0U) {
                ai_lords++;
            }
        }
        assert(ai_lords >= 3);

        for (int k = 0; k < 3; k++) {
            const u8 prev_cnt = w.region_count;
            const u8 lord_unit = eng_a.ai().pick_monster_type(static_cast<u8>(k % 3));
            const u8 new_reg = eng_a.ai().create_enemy_lord(lord_unit, 1, 1, 25);
            assert(w.region_count == static_cast<u8>(prev_cnt + 1U));
            assert(new_reg == prev_cnt);
            assert(w.regions[new_reg] != nullptr && w.regions[new_reg]->is_active != 0U);
        }
    }
}

void test_save_load_bumps_terrain_generation()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine writer_eng(fs, fatal, events, view);
    writer_eng.new_game(0x13572468U);

    const char *tmp_save = "/tmp/test_sota_worldgen_save.000";
    (void)fs.remove(tmp_save);
    auto cleanup = make_scope_exit([&fs, tmp_save]() noexcept {
        (void)fs.remove(tmp_save);
    });

    int wfd = fs.open_write(tmp_save);
    assert(wfd >= 0);
    const u8 wrote = writer_eng.saves().write_to_fd(wfd);
    fs.close(wfd);
    assert(wrote == 1U);

    int rfd = fs.open_read(tmp_save);
    assert(rfd >= 0);
    const i32 sz = fs.size(rfd);
    assert(sz > 0);
    std::vector<u8> bytes(static_cast<size_t>(sz));
    const i32 got = fs.read(rfd, bytes.data(), static_cast<u32>(sz));
    fs.close(rfd);
    assert(got == sz);

    GameEngine loader_eng(fs, fatal, events, view);
    const u32 gen_before = loader_eng.world().map.terrain_generation();
    const u8 loaded = loader_eng.saves().load_from_buffer(bytes.data(), bytes.size());
    assert(loaded == 1U);
    assert(loader_eng.world().map.terrain_generation() > gen_before);
    assert(loader_eng.world().map == writer_eng.world().map);
}

} // namespace

int main()
{
    test_terrain_generation_and_equality();
    test_classic_worldgen_unchanged();
    test_fractal_worldgen_invariants();
    test_save_load_bumps_terrain_generation();
    std::printf("PASS\n");
    return 0;
}
