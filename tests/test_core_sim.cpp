/*
 * test_core_sim.cpp: Standalone headless core engine unit test.
 * Compiled strictly with -Iinclude/core -Isrc/plat/fs -Isrc/plat/host and
 * linked ONLY against libstronghold_core.a + plat_fs_host.o (zero HostVideo,
 * HostInput, AssetStore, HudState, or STRONG.DAT).
 */
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "grid2d.hpp"
#include "world_map.hpp"
#include "binary_io.hpp"
#include "scope_guard.hpp"
#include "save_serializer.hpp"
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

class RecordingGameEvents final : public IGameEvents {
public:
    int msg_count         = 0;
    int sfx_count         = 0;
    int music_count       = 0;
    int hud_dirty_count   = 0;
    int world_loaded_cnt  = 0;
    int season_change_cnt = 0;
    int total_events      = 0;
    std::string last_msg;

    void on_message(MsgTarget /*target*/, const char *text, bool /*to_combat_fb*/) override
    {
        msg_count++;
        total_events++;
        if (text != nullptr) {
            last_msg = text;
        }
    }
    void on_sfx(u8 /*snd_id*/, i16 /*param*/) override
    {
        sfx_count++;
        total_events++;
    }
    void on_music_track(u8 /*track_id*/) override
    {
        music_count++;
        total_events++;
    }
    void on_hud_dirty(u8 /*flags*/) override
    {
        hud_dirty_count++;
        total_events++;
    }
    void on_world_loaded() override
    {
        world_loaded_cnt++;
        total_events++;
    }
    void on_season_changed(u8 /*new_season*/, bool /*is_summer*/) override
    {
        season_change_cnt++;
        total_events++;
    }
};

const char *resolve_golden_save_path(HostFileSystem &fs)
{
    static constexpr const char *kCandidates[2] = {
        "/tmp/strong_golden/SAVE.000",
        "original/STRONG.SAV/SAVE.000"
    };
    for (const char *path : kCandidates) {
        int fd = fs.open_read(path);
        if (fd >= 0) {
            fs.close(fd);
            return path;
        }
    }
    return nullptr;
}

std::vector<u8> read_all_bytes(HostFileSystem &fs, const char *path)
{
    int fd = fs.open_read(path);
    assert(fd >= 0);
    i32 sz = fs.size(fd);
    assert(sz > 0);
    std::vector<u8> out(static_cast<size_t>(sz));
    i32 got = fs.read(fd, out.data(), static_cast<u32>(sz));
    fs.close(fd);
    assert(got == sz);
    return out;
}

template <typename T>
concept CanBinaryRead = requires(BinaryReader &r, T &v) { r.read(v); };

template <typename T>
concept CanBinaryReadU8As = requires(BinaryReader &r, T &v) { r.read_u8_as(v); };

template <typename T>
concept CanBinaryWrite = requires(BinaryWriter &w, const T &v) { w.write(v); };

static_assert(CanBinaryRead<u16> && CanBinaryWrite<u16>,
              "Trivially copyable u16 must satisfy BinaryReader/BinaryWriter");
static_assert(CanBinaryReadU8As<u16> && !CanBinaryReadU8As<const u16>,
              "read_u8_as must accept mutable integral and reject const integral");
static_assert(!CanBinaryRead<std::string> && !CanBinaryWrite<std::string>,
              "Non-trivially-copyable std::string must be rejected by BinaryReader/BinaryWriter");

template <typename Grid>
concept HasBitmaskRect = requires(Grid &g) {
    g.or_rect(0, 0, 1, 1, static_cast<u16>(1U));
    g.and_rect(0, 0, 1, 1, static_cast<u16>(1U));
};

static_assert(HasBitmaskRect<HeapGrid2D<u16, 148, 60, GridLayout::RowMajor>>,
              "RowMajor unsigned HeapGrid2D must support or_rect/and_rect");
static_assert(!HasBitmaskRect<HeapGrid2D<u16, 148, 60, GridLayout::ColMajor>>,
              "ColMajor HeapGrid2D must not expose row-major or_rect/and_rect");
static_assert(!HasBitmaskRect<HeapGrid2D<i8, 148, 60, GridLayout::RowMajor>>,
              "Signed HeapGrid2D must not expose unsigned or_rect/and_rect");

void test_core_templates()
{
    /* 1. HeapGrid2D<u16, 148, 60, RowMajor> */
    HeapGrid2D<u16, 148, 60, GridLayout::RowMajor> row_grid;
    assert(!row_grid.allocated());
    row_grid.allocate();
    assert(row_grid.allocated());
    assert(row_grid.size_bytes() == 17760U);
    assert(row_grid.in_bounds(0, 0));
    assert(row_grid.in_bounds(147, 59));
    assert(!row_grid.in_bounds(-1, 0));
    assert(!row_grid.in_bounds(148, 0));
    assert(!row_grid.in_bounds(0, 60));
    assert(row_grid.clamp_x(-5) == 0);
    assert(row_grid.clamp_x(200) == 147);
    assert(row_grid.clamp_y(-3) == 0);
    assert(row_grid.clamp_y(99) == 59);

    row_grid.at(5, 3) = 0x1234U;
    assert(row_grid.data()[3 * 148 + 5] == 0x1234U);
    assert(row_grid[3 * 148 + 5] == 0x1234U);

    row_grid.fill(0U);
    row_grid.or_rect(10, 20, 12, 22, 0x0008U);
    assert(row_grid.at(10, 20) == 0x0008U);
    assert(row_grid.at(12, 22) == 0x0008U);
    assert(row_grid.at(10, 19) == 0x0000U);
    row_grid.and_rect(10, 20, 11, 21, 0xFFF7U);
    assert(row_grid.at(10, 20) == 0x0000U);
    assert(row_grid.at(12, 22) == 0x0008U);

    /* OOB & inverted rect clamping for or_rect / and_rect */
    row_grid.fill(0U);
    row_grid.or_rect(20, 20, 10, 25, 0x00FFU);    /* inverted X -> no-op */
    row_grid.or_rect(10, 25, 20, 20, 0x00FFU);    /* inverted Y -> no-op */
    row_grid.or_rect(-10, -10, -1, -1, 0x00FFU);  /* fully negative OOB -> no-op */
    row_grid.or_rect(148, 60, 200, 100, 0x00FFU); /* fully positive OOB -> no-op */
    assert(row_grid.at(0, 0) == 0U && row_grid.at(147, 59) == 0U && row_grid.at(10, 20) == 0U);

    row_grid.or_rect(-5, -5, 1, 1, 0x000FU);      /* partially OOB top-left -> clamps to (0..1, 0..1) */
    assert(row_grid.at(0, 0) == 0x000FU);
    assert(row_grid.at(1, 1) == 0x000FU);
    assert(row_grid.at(2, 0) == 0x0000U);
    assert(row_grid.at(0, 2) == 0x0000U);

    row_grid.or_rect(146, 58, 200, 99, 0x00F0U);  /* partially OOB bottom-right -> clamps to (146..147, 58..59) */
    assert(row_grid.at(146, 58) == 0x00F0U);
    assert(row_grid.at(147, 59) == 0x00F0U);
    assert(row_grid.at(145, 58) == 0x0000U);

    row_grid.and_rect(10, 10, 5, 5, 0x0000U);     /* inverted -> no-op */
    row_grid.and_rect(-3, -3, 0, 0, 0x0000U);     /* clamps to (0, 0) only */
    assert(row_grid.at(0, 0) == 0x0000U);
    assert(row_grid.at(1, 1) == 0x000FU);
    row_grid.and_rect(147, 59, 200, 200, 0x0000U);/* clamps to (147, 59) only */
    assert(row_grid.at(147, 59) == 0x0000U);
    assert(row_grid.at(146, 58) == 0x00F0U);

    /* 2. HeapGrid2D<u16, 148, 60, ColMajor> (Review Focus #1) */
    HeapGrid2D<u16, 148, 60, GridLayout::ColMajor> col_grid;
    col_grid.allocate();
    assert(col_grid.size_bytes() == 17760U);
    col_grid.at(5, 3) = 0xBEEFU;
    assert(col_grid.data()[5 * 60 + 3] == 0xBEEFU);
    assert(col_grid[5 * 60 + 3] == 0xBEEFU);

    /* 3. Encapsulated WorldMap (RowMajor elev_/flags_, ColMajor objs_) */
    WorldMap map;
    map.allocate();
    assert(map.allocated());
    map.set_obj(5, 3, 42U);
    assert(map.obj(5, 3) == 42U);
    assert(map.raw_objs_span()[5 * 60 + 3] == 42U);

    map.set_elev(5, 3, 7);
    assert(map.elev(5, 3) == 7);
    assert(map.raw_elev_span()[3 * 148 + 5] == 7);

    /* Build a dry flat land patch around (10, 10) */
    for (i16 y = 9; y <= 12; y++) {
        for (i16 x = 9; x <= 13; x++) {
            map.set_elev(x, y, 20);
            map.set_flags(x, y, 0U);
        }
    }
    assert(map.is_land(10, 10));
    assert(map.is_flat(10, 10));
    assert(map.check_flat_area(10, 10, 2));
    assert(map.tile_slope_class(10, 10) == 2U || map.tile_slope_class(10, 10) == 3U || map.tile_slope_class(10, 10) == 4U);

    /* Mark (10, 10) water and verify queries */
    map.set_flags(10, 10, 3U);
    assert(map.water_mask(10, 10) == 3U);
    assert(map.tile_slope_class(10, 10) == 0U);
    u16 fail_reason = 0U;
    assert(!map.is_flat(10, 10, &fail_reason));
    assert(fail_reason == 1U);
    /* Adjacent dry tile becomes shoreline (class 1) */
    assert(map.tile_slope_class(11, 10) == 1U);

    /* 4. FixedGrid2D<u8, 210, 18> */
    FixedGrid2D<u8, 210, 18> fixed_grid;
    fixed_grid.fill(0x5AU);
    assert(fixed_grid.in_bounds(0, 0));
    assert(fixed_grid.in_bounds(209, 17));
    assert(!fixed_grid.in_bounds(210, 0));
    assert(!fixed_grid.in_bounds(0, 18));
    assert(fixed_grid.at(100, 9) == 0x5AU);
    fixed_grid.at(12, 4) = 0x77U;
    assert(fixed_grid.row(4)[12] == 0x77U);
    assert(fixed_grid.row(4).size() == 210U);

    /* 5. BinaryReader / BinaryWriter */
    std::array<u8, 64> io_buf{};
    BinaryWriter writer(io_buf.data(), io_buf.size());
    assert(writer.valid());
    const u16 w_val = 0xCAFEU;
    const u16 w_byte_as_u16 = 0x00ABU;
    const std::array<u16, 3> w_arr = { 10U, 20U, 30U };
    assert(writer.write(w_val));
    assert(writer.write_as_u8(w_byte_as_u16));
    assert(writer.write_span(std::span<const u16>(w_arr)));
    assert(writer.bytes_written() == 2U + 1U + 6U);

    BinaryReader reader(io_buf.data(), writer.bytes_written());
    assert(reader.valid());
    u16 r_val = 0U;
    u16 r_byte_as_u16 = 0U;
    std::array<u16, 3> r_arr{};
    assert(reader.read(r_val));
    assert(reader.read_u8_as(r_byte_as_u16));
    assert(reader.read_span(std::span<u16>(r_arr)));
    assert(r_val == 0xCAFEU);
    assert(r_byte_as_u16 == 0x00ABU);
    assert(r_arr == w_arr);
    /* Reading past EOF must fail cleanly */
    u8 extra = 0U;
    assert(!reader.read(extra));

    /* 6. ScopeExit / make_scope_exit */
    int cleanup_count = 0;
    {
        auto guard = make_scope_exit([&cleanup_count]() noexcept { cleanup_count++; });
        assert(guard.active());
    }
    assert(cleanup_count == 1);

    {
        auto guard = make_scope_exit([&cleanup_count]() noexcept { cleanup_count++; });
        guard.release();
        assert(!guard.active());
    }
    assert(cleanup_count == 1);

    bool caught_exc = false;
    try {
        auto guard = make_scope_exit([&cleanup_count]() noexcept { cleanup_count += 10; });
        throw std::runtime_error("unwind test");
    } catch (const std::runtime_error &) {
        caught_exc = true;
    }
    assert(caught_exc);
    assert(cleanup_count == 11);
}

void test_headless_world_gen()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine eng1(fs, fatal, events, view);
    GameEngine eng2(fs, fatal, events, view);

    eng1.new_game(0x12345678U);
    eng2.new_game(0x12345678U);

    assert(eng1.world().map == eng2.world().map);
    assert(eng1.world().region_count == eng2.world().region_count);
    for (u8 i = 0U; i < eng1.world().region_count; i++) {
        assert((eng1.world().regions[i] == nullptr) == (eng2.world().regions[i] == nullptr));
        if (eng1.world().regions[i] != nullptr) {
            assert(std::memcmp(eng1.world().regions[i].get(),
                               eng2.world().regions[i].get(),
                               sizeof(Region)) == 0);
        }
    }
    /* Verify non-trivial terrain was generated */
    bool any_elev = false;
    for (i8 e : eng1.world().map.raw_elev_span()) {
        if (e > 0) {
            any_elev = true;
            break;
        }
    }
    assert(any_elev);
}

void test_headless_save_roundtrip()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    RecordingGameEvents events;
    HeadlessViewQuery view;

    const char *src_path = resolve_golden_save_path(fs);
    assert(src_path != nullptr);

    GameEngine engine(fs, fatal, events, view);
    int rfd = fs.open_read(src_path);
    assert(rfd >= 0);
    u8 loaded = engine.saves().load_from_fd(rfd);
    fs.close(rfd);
    assert(loaded == 1U);
    assert(events.world_loaded_cnt == 1);
    assert(engine.world().game_in_progress == 1U);
    assert(engine.world().region_count > 0U);
    assert(engine.world().unit_count > 0U);

    const char *dst_path = "/tmp/test_core_save.001";
    (void)fs.remove(dst_path);
    int wfd = fs.open_write(dst_path);
    assert(wfd >= 0);
    u8 written = engine.saves().write_to_fd(wfd);
    fs.close(wfd);
    assert(written == 1U);

    std::vector<u8> orig_bytes = read_all_bytes(fs, src_path);
    std::vector<u8> out_bytes  = read_all_bytes(fs, dst_path);
    (void)fs.remove(dst_path);

    assert(orig_bytes.size() == 51574U);
    assert(out_bytes.size() == 51574U);

    size_t diff_bytes = 0U;
    for (size_t i = 0U; i < orig_bytes.size(); i++) {
        if (orig_bytes[i] != out_bytes[i]) {
            diff_bytes++;
        }
    }
    assert(diff_bytes == 0U);
}

void test_headless_sim_and_events()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    RecordingGameEvents events;
    HeadlessViewQuery view;

    const char *src_path = resolve_golden_save_path(fs);
    assert(src_path != nullptr);

    GameEngine engine(fs, fatal, events, view);
    int rfd = fs.open_read(src_path);
    assert(rfd >= 0);
    assert(engine.saves().load_from_fd(rfd) == 1U);
    fs.close(rfd);

    const u16 start_day   = engine.world().game_day;
    const u32 start_ticks = engine.world().sim_tick_count;
    const int start_evts  = events.total_events;

    /* Advance 220 headless simulation ticks with deterministic synthetic clock */
    for (int step = 0; step < 220; step++) {
        view.tick += 18U;
        engine.step_simulation();
    }

    assert(engine.world().game_day == static_cast<u16>(start_day + 220U));
    assert(engine.world().sim_tick_count >= start_ticks + 200U);
    assert(engine.world().sim_last_tick == view.tick);
    assert(events.total_events > start_evts);
}

void test_headless_battle_wall_collision()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    RecordingGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    engine.new_game(0x12345678U);

    /* Ensure HeadlessViewQuery defaults for ground movement */
    assert(view.terrain_land_at(105) == true);
    assert(view.terrain_slope_at(105) == 0);

    /* Create a player region and set camera tile */
    WorldState &world = engine.world_mut();
    world.regions[0] = std::make_unique<Region>();
    std::memset(world.regions[0].get(), 0, sizeof(Region));
    world.regions[0]->is_active = 1U;
    world.regions[0]->side = 0U;
    world.regions[0]->char_class = 0;
    world.regions[0]->self_idx = 0U;
    for (u8 a = 0U; a < 6U; a++) {
        world.regions[0]->abilities[a] = 12U;
    }
    world.region_count = 1U;
    engine.set_camera_tile(40, 20);

    /* Find a wall building with wall_flags bit 1 (0x02) set and place it on foreground row */
    u8 wall_bldg = 0U;
    for (u16 b = 1U; b < 248U; b++) {
        if ((kBldgDefs[b].wall_flags & 2U) != 0U) {
            wall_bldg = static_cast<u8>(b);
            break;
        }
    }
    assert(wall_bldg != 0U);
    const u16 wall_tile_idx = world.tile_def_count++;
    world.tile_defs[wall_tile_idx].bldg_id = wall_bldg;
    world.tile_defs[wall_tile_idx].condition = 8U;
    world.tile_defs[wall_tile_idx].region_idx = 0U;
    world.tile_defs[wall_tile_idx].x = 40;
    world.tile_defs[wall_tile_idx].y = 20;
    world.map.set_obj(40, 20, wall_tile_idx);

    /* Spawn a ground fighter unit at the camera tile */
    Unit *u = engine.units().spawn(40, 20, 40, 20, 0U, 5U, 0U);
    assert(u != nullptr);

    engine.battle_mut().reset();
    engine.battle_mut().entities_dirty = 1U;

    /* Derive wall-blocked columns headlessly, then sync and step battle */
    engine.compute_default_wall_columns();

    bool found_wall_blocker = false;
    for (size_t r = 0U; r < BattleScene::kGridRows; r++) {
        for (size_t c = 0U; c < BattleScene::kGridCols; c++) {
            if (engine.battle().ent_grid_gnd.at(static_cast<i16>(c), static_cast<i16>(r)) == 0xFFU) {
                found_wall_blocker = true;
                break;
            }
        }
    }
    assert(found_wall_blocker);

    engine.sync_and_step_battle();

    /* Wall blockers remain present and BattleFrameSnapshot recorded our active ground entity */
    bool still_has_wall = false;
    for (size_t r = 0U; r < BattleScene::kGridRows; r++) {
        if (engine.battle().ent_grid_gnd.at(52, static_cast<i16>(r)) == 0xFFU) {
            still_has_wall = true;
            break;
        }
    }
    assert(still_has_wall);
    assert(engine.battle().entity_count >= 1U);
    assert(engine.last_battle_snapshot().count >= 1U);
    assert(engine.last_battle_snapshot().cmds[0].unit_type == 0U);
}

void test_large_battle_and_power_bar()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    RecordingGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    engine.new_game(0x87654321U);

    WorldState &world = engine.world_mut();
    world.reset_session();
    world.clear_units();

    /* Region 0: player fighters, Region 1: enemy orcs */
    world.regions[0] = std::make_unique<Region>();
    std::memset(world.regions[0].get(), 0, sizeof(Region));
    world.regions[0]->is_active  = 1U;
    world.regions[0]->side       = 0U;
    world.regions[0]->char_class = 0;
    world.regions[0]->self_idx   = 0U;
    for (u8 a = 0U; a < 6U; a++) {
        world.regions[0]->abilities[a] = 12U;
    }

    world.regions[1] = std::make_unique<Region>();
    std::memset(world.regions[1].get(), 0, sizeof(Region));
    world.regions[1]->is_active  = 1U;
    world.regions[1]->side       = 1U;
    world.regions[1]->char_class = -1;
    world.regions[1]->self_idx   = 1U;
    world.region_count = 2U;

    /* Clear camera tile and make sure no walls block ground placement */
    engine.set_camera_tile(40, 20);
    for (i16 dx = -2; dx <= 2; dx++) {
        world.map.set_obj(static_cast<i16>(40 + dx), 20, 0U);
    }

    /* 1. Large battle cap: 30 player fighters (lower indices) vs 30 enemy orcs (higher indices) */
    for (int i = 0; i < 30; i++) {
        Unit *u = engine.units().spawn(static_cast<i16>(38 + (i % 4)), 20, 40, 20, 0U, 10U, 0U);
        assert(u != nullptr);
    }
    for (int i = 0; i < 30; i++) {
        Unit *u = engine.units().spawn(static_cast<i16>(38 + (i % 4)), 20, 40, 20, 7U, 10U, 1U);
        assert(u != nullptr);
    }

    engine.battle_mut().reset();
    engine.units().sync_view_entities();

    /* Cap raised from 24 to 48 */
    assert(BattleScene::kMaxEntities == 48U);
    assert(engine.battle().entity_count > 24U);

    auto count_sides = [&]() {
        int f = 0, e = 0;
        for (u8 i = 0U; i < engine.battle().entity_count; i++) {
            if (engine.battle().entities[i].side == 0U) f++;
            else e++;
        }
        return std::pair<int, int>{ f, e };
    };

    const auto [init_f, init_e] = count_sides();
    assert(init_f > 0 && init_e > 0);
    assert(std::abs(init_f - init_e) <= 1);

    /* 2. Fair alternating refill in on_entity_stoned(): remove 6 enemy entities,
     *    friendly units at lower indices must NOT steal those 6 slots! */
    int removed = 0;
    for (i16 i = static_cast<i16>(engine.battle().entity_count) - 1; i >= 0 && removed < 6; i--) {
        if (engine.battle().entities[i].side == 1U) {
            engine.battle_sim().remove_entity(i, 0);
            removed++;
        }
    }
    assert(removed == 6);
    engine.orders().on_entity_stoned();
    const auto [refill_f, refill_e] = count_sides();
    assert(std::abs(refill_f - refill_e) <= 1);
    assert(refill_f <= init_f + 1);

    /* 2b. Scroll 1 tile away and back: power balance must stay identical (no flip!) */
    {
        u64 f_before = 0ULL, e_before = 0ULL;
        engine.orders().sum_view_power(&f_before, &e_before);
        assert(f_before > 0ULL && e_before > 0ULL);

        assert(engine.pan_camera(0, false)); /* North 1 tile */
        engine.units().clear_entities();
        assert(engine.pan_camera(2, false)); /* South 1 tile (back) */
        engine.units().clear_entities();
        engine.units().sync_view_entities();

        u64 f_after = 0ULL, e_after = 0ULL;
        engine.orders().sum_view_power(&f_after, &e_after);
        assert(f_after == f_before);
        assert(e_after == e_before);
    }

    /* 3. kill_entity() must reset surviving stack HP to max_hp, NOT level-1 base_hp */
    {
        engine.battle_mut().reset();
        world.clear_units();
        Unit *hero = engine.units().spawn(40, 20, 40, 20, 0U, 10U, 0U);
        assert(hero != nullptr);
        hero->level  = 10U;
        hero->max_hp = 60U;
        hero->cur_hp = 60U;

        engine.units().sync_view_entities();
        assert(engine.battle().entity_count == 1U);
        DisplayEntity &ent = engine.battle_mut().entities[0];
        assert(ent.max_hp == 60U);
        assert(ent.cur_hp == 60U);

        (void)engine.battle_sim().kill_entity(nullptr, &ent);
        assert(hero->count == 9U);
        assert(ent.state == 1U);
        assert(ent.cur_hp == 60U); /* NOT kUnitDefs[0].base_hp (8) */
    }

    /* 4. sum_view_power(): no i16 sign-extension overflow on large/high-level stacks,
     *    and live fractional HP responsiveness in 1v1 duels */
    {
        engine.battle_mut().reset();
        world.clear_units();
        Unit *big_f = engine.units().spawn(40, 20, 40, 20, 0U, 50U, 0U);
        Unit *small_e = engine.units().spawn(40, 20, 40, 20, 7U, 5U, 1U);
        assert(big_f != nullptr && small_e != nullptr);
        big_f->level  = 30U; /* 50 * 30 * 30 = 45000 > 32767 (overflows i16!) */
        big_f->max_hp = 80U;
        big_f->cur_hp = 80U;
        small_e->level  = 1U;
        small_e->max_hp = 40U;
        small_e->cur_hp = 40U;

        u64 f_pwr = 0ULL, e_pwr = 0ULL;
        engine.orders().sum_view_power(&f_pwr, &e_pwr);
        assert(f_pwr > e_pwr);
        assert(f_pwr < 1000000000ULL); /* Must NOT wrap to ~4.29B */

        /* 1v1 live HP responsiveness */
        engine.battle_mut().reset();
        world.clear_units();
        Unit *duel_f = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        Unit *duel_e = engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);
        assert(duel_f != nullptr && duel_e != nullptr);
        duel_f->max_hp = 40U; duel_f->cur_hp = 40U;
        duel_e->max_hp = 40U; duel_e->cur_hp = 40U;
        engine.units().sync_view_entities();

        u64 f_full = 0ULL, e_full = 0ULL;
        engine.orders().sum_view_power(&f_full, &e_full);
        assert(f_full > 0ULL && e_full > 0ULL);

        /* Wound enemy entity to 50% HP */
        for (u8 i = 0U; i < engine.battle().entity_count; i++) {
            if (engine.battle().entities[i].side == 1U) {
                engine.battle_mut().entities[i].cur_hp = 20U;
            }
        }
        u64 f_half = 0ULL, e_half = 0ULL;
        engine.orders().sum_view_power(&f_half, &e_half);
        assert(f_half == f_full);
        assert(e_half == e_full / 2ULL);
    }
}

void test_battle_visual_fx_cues()
{
    static_assert(std::is_trivially_copyable_v<DisplayEntity>,
                  "DisplayEntity must remain trivially copyable");

    /* Value-initialization / default-initialization of the six visual-only fields */
    {
        DisplayEntity ent{};
        assert(ent.hit_flash == 0U);
        assert(ent.clash_spark == 0U);
        assert(ent.clash_x == 0);
        assert(ent.clash_y == 0);
        assert(ent.fx_spell_id == 0U);
        assert(ent.heal_glow == 0U);

        BattleEntityDrawCmd cmd;
        assert(cmd.hit_flash == 0U);
        assert(cmd.clash_spark == 0U);
        assert(cmd.clash_x == 0);
        assert(cmd.clash_y == 0);
        assert(cmd.fx_spell_id == 0U);
        assert(cmd.heal_glow == 0U);
    }

    HostFileSystem fs;
    TestFatalHandler fatal;
    RecordingGameEvents events;
    HeadlessViewQuery view;

    auto init_battle_engine = [&](GameEngine &engine, u32 seed) {
        engine.new_game(seed);
        WorldState &world = engine.world_mut();
        world.reset_session();
        world.clear_units();

        world.regions[0] = std::make_unique<Region>();
        std::memset(world.regions[0].get(), 0, sizeof(Region));
        world.regions[0]->is_active  = 1U;
        world.regions[0]->side       = 0U;
        world.regions[0]->char_class = 0;
        world.regions[0]->self_idx   = 0U;
        for (u8 a = 0U; a < 6U; a++) {
            world.regions[0]->abilities[a] = 14U;
        }

        world.regions[1] = std::make_unique<Region>();
        std::memset(world.regions[1].get(), 0, sizeof(Region));
        world.regions[1]->is_active  = 1U;
        world.regions[1]->side       = 1U;
        world.regions[1]->char_class = -1;
        world.regions[1]->self_idx   = 1U;
        world.region_count = 2U;

        engine.set_camera_tile(40, 20);
        for (i16 dx = -2; dx <= 2; dx++) {
            world.map.set_obj(static_cast<i16>(40 + dx), 20, 0U);
        }
        engine.battle_mut().reset();
    };

    auto assert_rng_golden = [](Rng &rng, const std::array<u8, 8> &expected) {
        for (size_t i = 0U; i < expected.size(); i++) {
            assert(rng.next_byte() == expected[i]);
        }
    };

    /* 1. Melee encounter via finish_attack(): non-lethal and lethal hits (classic RNG golden) */
    {
        GameEngine engine(fs, fatal, events, view);
        init_battle_engine(engine, 0x12345678U);
        engine.config_mut().enhanced_combat = 0U;

        Unit *uf = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        Unit *uo = engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);
        assert(uf != nullptr && uo != nullptr);
        engine.units().sync_view_entities();

        BattleScene &b = engine.battle_mut();
        assert(b.entity_count == 2U);
        const i16 atk_idx = (b.entities[0].side == 0U) ? 0 : 1;
        const i16 tgt_idx = static_cast<i16>(1 - atk_idx);
        DisplayEntity *atk = &b.entities[atk_idx];
        DisplayEntity *tgt = &b.entities[tgt_idx];

        atk->screen_x = 84;
        atk->screen_y = 102;
        tgt->screen_x = 112;
        tgt->screen_y = 94;
        const i16 expected_cx = static_cast<i16>((atk->screen_x + tgt->screen_x) / 2);
        const i16 expected_cy = static_cast<i16>((atk->screen_y + tgt->screen_y) / 2 - 10);
        assert(expected_cx != 0 && expected_cy != 0);

        /* 1a. Non-lethal melee hit */
        tgt->max_hp     = 50U;
        tgt->cur_hp     = 50U;
        atk->atk_mode   = 0U;
        atk->spell_id   = 0U;
        atk->target_idx = static_cast<u8>(tgt_idx);
        engine.battle_sim().finish_attack(atk, tgt_idx);
        assert(tgt->cur_hp < 50U);
        assert(tgt->hit_flash == 3U);
        assert(atk->clash_spark == 2U);
        assert(atk->clash_x == expected_cx);
        assert(atk->clash_y == expected_cy);
        assert(atk->target_idx == 0xFFU);

        /* 1b. Lethal melee hit kills defender (state == 2) and end_attack clears target_idx */
        tgt->hit_flash   = 0U;
        tgt->state       = 0U;
        tgt->cur_hp      = 1U;
        atk->clash_spark = 0U;
        atk->clash_x     = 0;
        atk->clash_y     = 0;
        atk->atk_mode    = 0U;
        atk->spell_id    = 0U;
        atk->target_idx  = static_cast<u8>(tgt_idx);
        engine.battle_sim().finish_attack(atk, tgt_idx);
        assert(tgt->state == 2U);
        assert(tgt->hit_flash == 3U);
        assert(atk->clash_spark == 2U);
        assert(atk->clash_x == expected_cx);
        assert(atk->clash_y == expected_cy);
        assert(atk->target_idx == 0xFFU);

        assert_rng_golden(engine.rng(), { 0x15U, 0x90U, 0xB6U, 0x65U, 0xF1U, 0x98U, 0xE0U, 0xFDU });

        /* Immunity blocks hit_flash and clash_spark */
        GameEngine eng_imm(fs, fatal, events, view);
        init_battle_engine(eng_imm, 0x12345678U);
        Unit *umund = eng_imm.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        Unit *uwight = eng_imm.units().spawn(40, 20, 40, 20, 30U, 1U, 1U);
        assert(umund != nullptr && uwight != nullptr);
        umund->equip_packed = 0U;
        eng_imm.units().sync_view_entities();
        BattleScene &bi = eng_imm.battle_mut();
        const i16 f_idx = (bi.entities[0].side == 0U) ? 0 : 1;
        const i16 w_idx = static_cast<i16>(1 - f_idx);
        bi.entities[f_idx].atk_mode   = 0U;
        bi.entities[f_idx].spell_id   = 0U;
        bi.entities[f_idx].target_idx = static_cast<u8>(w_idx);
        eng_imm.battle_sim().finish_attack(&bi.entities[f_idx], w_idx);
        assert(bi.entities[w_idx].hit_flash == 0U);
        assert(bi.entities[f_idx].clash_spark == 0U);
    }

    /* 2. Cleric Cure spell sets target->heal_glow == 4U without setting target->fx_id */
    {
        GameEngine engine(fs, fatal, events, view);
        init_battle_engine(engine, 0x22334455U);

        (void)engine.units().spawn(40, 20, 40, 20, 2U, 1U, 0U);
        (void)engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        engine.units().sync_view_entities();

        BattleScene &b = engine.battle_mut();
        assert(b.entity_count == 2U);
        const i16 cleric_idx = (b.entities[0].unit_def->unit_id == 2U) ? 0 : 1;
        const i16 ally_idx   = static_cast<i16>(1 - cleric_idx);
        DisplayEntity *cleric = &b.entities[cleric_idx];
        DisplayEntity *ally   = &b.entities[ally_idx];

        ally->max_hp = 40U;
        ally->cur_hp = 5U;
        ally->fx_id  = 0U;
        cleric->status_flags |= to_raw(EntStatus::Healing);
        engine.battle_sim().cast_cure_spell(cleric, ally_idx);
        assert(ally->cur_hp > 5U);
        assert(ally->heal_glow == 4U);
        assert(ally->fx_id == 0U);
        assert(ally->hit_flash == 0U);

        assert_rng_golden(engine.rng(), { 0x50U, 0xDDU, 0xFAU, 0x22U, 0x3BU, 0x6AU, 0x43U, 0x60U });

        /* Full-HP target receives no cure and no heal_glow */
        ally->cur_hp    = ally->max_hp;
        ally->heal_glow = 0U;
        cleric->status_flags |= to_raw(EntStatus::Healing);
        engine.battle_sim().cast_cure_spell(cleric, ally_idx);
        assert(ally->heal_glow == 0U);
    }

    /* 3. SpellSystem fx_id == 11 spells set fx_spell_id & hit_flash; clearing fx_id resets fx_spell_id */
    {
        GameEngine engine(fs, fatal, events, view);
        init_battle_engine(engine, 0x33445566U);

        Unit *umage = engine.units().spawn(40, 20, 40, 20, 1U, 1U, 0U);
        assert(umage != nullptr);
        umage->level = 12U;
        (void)engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);
        engine.units().sync_view_entities();

        BattleScene &b = engine.battle_mut();
        assert(b.entity_count == 2U);
        const i16 mage_idx = (b.entities[0].side == 0U) ? 0 : 1;
        const i16 orc_idx  = static_cast<i16>(1 - mage_idx);
        DisplayEntity *mage = &b.entities[mage_idx];
        DisplayEntity *orc  = &b.entities[orc_idx];
        orc->max_hp = 200U;
        orc->cur_hp = 200U;

        /* Lightning Bolt (spell_id == 1) */
        mage->spell_id = 1U;
        engine.spells().resolve_hit(mage, orc_idx);
        assert(orc->fx_id == 11U);
        assert(orc->fx_spell_id == 1U);
        assert(orc->hit_flash == 3U);

        for (int f = 0; f < 6; f++) {
            BattleSim::step_fx(orc);
        }
        assert(orc->fx_id == 0U);
        assert(orc->fx_spell_id == 0U);

        /* Finger of Death (spell_id == 11) */
        orc->cur_hp      = 50U;
        orc->state       = 0U;
        orc->flee_state  = 0U;
        orc->fx_id       = 0U;
        orc->fx_spell_id = 0U;
        orc->hit_flash   = 0U;
        engine.rng().seed(0x99887766U);
        mage->spell_id = 11U;
        engine.spells().resolve_hit(mage, orc_idx);
        assert(orc->fx_id == 11U);
        assert(orc->fx_spell_id == 11U);
        assert(orc->hit_flash == 3U);

        /* Direct clearing of fx_id resets fx_spell_id on refresh_fx/step_fx */
        orc->fx_id = 0U;
        BattleSim::refresh_fx(orc);
        assert(orc->fx_spell_id == 0U);

        /* Fireball (spell_id == 4, fx_id == 10) sets hit_flash == 3U without fx_spell_id */
        orc->cur_hp      = 100U;
        orc->state       = 0U;
        orc->flee_state  = 0U;
        orc->fx_id       = 0U;
        orc->fx_spell_id = 0U;
        orc->hit_flash   = 0U;
        mage->spell_id   = 4U;
        engine.spells().resolve_hit(mage, orc_idx);
        assert(orc->fx_id == 10U);
        assert(orc->hit_flash == 3U);
        assert(orc->fx_spell_id == 0U);

        assert_rng_golden(engine.rng(), { 0xFAU, 0x51U, 0x94U, 0x3AU, 0x43U, 0x8FU, 0x76U, 0x45U });

        /* Overwriting active fx_id == 11 with Fireball / Sleep / Web clears fx_spell_id */
        orc->fx_id       = 11U;
        orc->fx_spell_id = 13U;
        orc->cur_hp      = 100U;
        orc->state       = 0U;
        orc->flee_state  = 0U;
        mage->spell_id   = 4U; /* Fireball -> fx_id 10 */
        engine.spells().resolve_hit(mage, orc_idx);
        assert(orc->fx_id == 10U);
        assert(orc->fx_spell_id == 0U);

        orc->fx_id        = 11U;
        orc->fx_spell_id  = 11U;
        orc->status_flags = 0U;
        orc->is_flying    = 0U;
        mage->spell_id    = 7U; /* Sleep -> fx_id 12 */
        engine.spells().resolve_hit(mage, orc_idx);
        assert(orc->fx_id == 12U);
        assert(orc->fx_spell_id == 0U);

        orc->fx_id        = 11U;
        orc->fx_spell_id  = 1U;
        mage->spell_id    = 8U; /* Web -> fx_id 13 */
        engine.spells().resolve_hit(mage, orc_idx);
        assert(orc->fx_id == 13U);
        assert(orc->fx_spell_id == 0U);

        for (u8 hold_spell : { 6U, 9U }) {
            orc->fx_id        = 11U;
            orc->fx_spell_id  = 11U;
            orc->status_flags = 0U;
            mage->spell_id    = hold_spell; /* Hold Person -> fx_id 16 */
            for (int tries = 0; tries < 32 && orc->fx_id == 11U; tries++) {
                engine.spells().resolve_hit(mage, orc_idx);
            }
            assert(orc->fx_id == 16U);
            assert(orc->fx_spell_id == 0U);
        }
    }

    /* 4. step_entities() patches BattleFrameSnapshot immediately on hit tick,
     *    decrements hit_flash/clash_spark/heal_glow down to 0, and preserves classic Rng. */
    {
        GameEngine engine(fs, fatal, events, view);
        init_battle_engine(engine, 0x44556677U);
        engine.config_mut().enhanced_combat = 0U;

        (void)engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);
        (void)engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        (void)engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        Unit *ucleric = engine.units().spawn(40, 20, 40, 20, 2U, 1U, 0U);
        assert(ucleric != nullptr);
        ucleric->level = 1U;

        engine.units().sync_view_entities();
        BattleScene &b = engine.battle_mut();
        assert(b.entity_count == 4U);

        DisplayEntity ordered[4]{};
        int found[4] = { -1, -1, -1, -1 };
        for (int i = 0; i < 4; i++) {
            const u8 uid = b.entities[i].unit_def->unit_id;
            if (uid == 7U) found[0] = i;
            else if (uid == 0U && found[1] == -1) found[1] = i;
            else if (uid == 0U) found[2] = i;
            else if (uid == 2U) found[3] = i;
        }
        for (int i = 0; i < 4; i++) {
            assert(found[i] != -1);
            ordered[i] = b.entities[found[i]];
        }
        for (int i = 0; i < 4; i++) {
            b.entities[i] = ordered[i];
        }
        const i16 orc_uidx     = b.entities[0].unit_idx;
        const i16 fighter_uidx = b.entities[1].unit_idx;
        const i16 ally_uidx    = b.entities[2].unit_idx;

        b.clear_grids();
        for (int i = 0; i < 4; i++) {
            DisplayEntity *e = &b.entities[i];
            e->is_flying    = 0U;
            e->dx           = 0;
            e->dy           = 0;
            e->proj_frame   = 0xFFU;
            e->spell_id     = 0U;
            e->state        = 0U;
            e->flee_state   = 0U;
            e->flee_mode    = 0U;
            e->status_flags = 0U;
            e->target_idx   = 0xFFU;
            e->atk_mode     = 0U;
            e->action_state = 0U;
            e->frame_num    = 0U;
        }
        /* 0: orc defender (captured before index 1 attacks) */
        b.entities[0].x            = 100;
        b.entities[0].y            = 4;
        b.entities[0].facing       = 1U;
        b.entities[0].max_hp       = 80U;
        b.entities[0].cur_hp       = 80U;
        b.entities[0].action_state = 2U;
        b.entities[0].frame_num    = 0U;
        /* 1: fighter melee attacker hitting orc on Tick 0 */
        b.entities[1].x            = 97;
        b.entities[1].y            = 6;
        b.entities[1].facing       = 0U;
        b.entities[1].max_hp       = 80U;
        b.entities[1].cur_hp       = 80U;
        b.entities[1].action_state = 2U;
        b.entities[1].atk_mode     = 0U;
        b.entities[1].frame_num    = 3U;
        b.entities[1].target_idx   = 0U;
        /* 2: injured ally (captured before index 3 heals) */
        b.entities[2].x            = 40;
        b.entities[2].y            = 8;
        b.entities[2].facing       = 0U;
        b.entities[2].max_hp       = 40U;
        b.entities[2].cur_hp       = 10U;
        b.entities[2].status_flags = to_raw(EntStatus::Held);
        b.entities[2].action_timer = 200U;
        /* 3: cleric healing ally on Tick 0 */
        b.entities[3].x            = 60;
        b.entities[3].y            = 10;
        b.entities[3].facing       = 1U;
        b.entities[3].action_state = 3U;
        b.entities[3].frame_num    = 2U;
        b.entities[3].status_flags = to_raw(EntStatus::Healing);
        b.entities[3].target_idx   = 2U;

        for (int i = 0; i < 4; i++) {
            engine.battle_sim().update_ent_screen(&b.entities[i]);
            engine.battle_sim().mark_ent_grid(static_cast<u8>(i + 1), &b.entities[i]);
        }

        auto slot_of = [&](i16 uidx) -> size_t {
            for (size_t i = 0U; i < b.entity_count; i++) {
                if (b.entities[i].unit_idx == uidx) {
                    return i;
                }
            }
            assert(false);
            return 0U;
        };

        /* Tick 0: same-frame patching shows initial 3/2/4 in snapshot, entity counts down to 2/1/3 */
        engine.battle_sim().step_entities();
        const BattleFrameSnapshot &snap0 = engine.last_battle_snapshot();
        assert(snap0.count == 4U);
        const i16 exp_cx = static_cast<i16>((b.entities[1].screen_x + b.entities[0].screen_x) / 2);
        const i16 exp_cy = static_cast<i16>((b.entities[1].screen_y + b.entities[0].screen_y) / 2 - 10);
        assert(snap0.cmds[0].hit_flash == 3U);
        assert(snap0.cmds[1].clash_spark == 2U);
        assert(snap0.cmds[1].clash_x == exp_cx);
        assert(snap0.cmds[1].clash_y == exp_cy);
        assert(snap0.cmds[2].heal_glow == 4U);
        assert(b.entities[slot_of(orc_uidx)].hit_flash == 2U);
        assert(b.entities[slot_of(fighter_uidx)].clash_spark == 1U);
        assert(b.entities[slot_of(ally_uidx)].heal_glow == 3U);

        /* Tick 1: snapshot sees 2/1/3, entities count down to 1/0/2 */
        engine.battle_sim().step_entities();
        const BattleFrameSnapshot &snap1 = engine.last_battle_snapshot();
        assert(snap1.cmds[slot_of(orc_uidx)].hit_flash == 2U);
        assert(snap1.cmds[slot_of(fighter_uidx)].clash_spark == 1U);
        assert(snap1.cmds[slot_of(ally_uidx)].heal_glow == 3U);
        assert(b.entities[slot_of(orc_uidx)].hit_flash == 1U);
        assert(b.entities[slot_of(fighter_uidx)].clash_spark == 0U);
        assert(b.entities[slot_of(ally_uidx)].heal_glow == 2U);

        /* Tick 2: snapshot sees 1/0/2, entities count down to 0/0/1 */
        engine.battle_sim().step_entities();
        const BattleFrameSnapshot &snap2 = engine.last_battle_snapshot();
        assert(snap2.cmds[slot_of(orc_uidx)].hit_flash == 1U);
        assert(snap2.cmds[slot_of(fighter_uidx)].clash_spark == 0U);
        assert(snap2.cmds[slot_of(ally_uidx)].heal_glow == 2U);
        assert(b.entities[slot_of(orc_uidx)].hit_flash == 0U);
        assert(b.entities[slot_of(fighter_uidx)].clash_spark == 0U);
        assert(b.entities[slot_of(ally_uidx)].heal_glow == 1U);

        /* Tick 3: snapshot sees 0/0/1, entities count down to 0/0/0 */
        engine.battle_sim().step_entities();
        const BattleFrameSnapshot &snap3 = engine.last_battle_snapshot();
        assert(snap3.cmds[slot_of(orc_uidx)].hit_flash == 0U);
        assert(snap3.cmds[slot_of(fighter_uidx)].clash_spark == 0U);
        assert(snap3.cmds[slot_of(ally_uidx)].heal_glow == 1U);
        assert(b.entities[slot_of(orc_uidx)].hit_flash == 0U);
        assert(b.entities[slot_of(fighter_uidx)].clash_spark == 0U);
        assert(b.entities[slot_of(ally_uidx)].heal_glow == 0U);

        /* Tick 4: all 0 in snapshot and entities */
        engine.battle_sim().step_entities();
        const BattleFrameSnapshot &snap4 = engine.last_battle_snapshot();
        assert(snap4.cmds[slot_of(orc_uidx)].hit_flash == 0U);
        assert(snap4.cmds[slot_of(fighter_uidx)].clash_spark == 0U);
        assert(snap4.cmds[slot_of(ally_uidx)].heal_glow == 0U);

        assert_rng_golden(engine.rng(), { 0x12U, 0x85U, 0x32U, 0xCBU, 0xF8U, 0x91U, 0x49U, 0x48U });

        /* Beam spell (Lightning Bolt) in step_entities() patches cmd->fx_spell_id & cmd->hit_flash on hit tick */
        GameEngine eng_beam(fs, fatal, events, view);
        init_battle_engine(eng_beam, 0x55667788U);
        (void)eng_beam.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);
        Unit *ubm = eng_beam.units().spawn(40, 20, 40, 20, 1U, 1U, 0U);
        assert(ubm != nullptr);
        ubm->level = 12U;
        eng_beam.units().sync_view_entities();
        BattleScene &bb = eng_beam.battle_mut();
        assert(bb.entity_count == 2U);
        if (bb.entities[0].side == 0U) {
            DisplayEntity tmp = bb.entities[0];
            bb.entities[0] = bb.entities[1];
            bb.entities[1] = tmp;
        }
        bb.clear_grids();
        DisplayEntity *b_orc  = &bb.entities[0];
        DisplayEntity *b_mage = &bb.entities[1];
        b_orc->is_flying = 0U; b_orc->x = 120; b_orc->y = 4; b_orc->dx = 0; b_orc->dy = 0;
        b_orc->max_hp = 200U; b_orc->cur_hp = 200U;
        b_orc->action_state = 2U; b_orc->frame_num = 0U; b_orc->proj_frame = 0xFFU;
        b_mage->is_flying = 0U; b_mage->x = 40; b_mage->y = 8; b_mage->dx = 0; b_mage->dy = 0;
        b_mage->facing = 0U; b_mage->action_state = 2U; b_mage->atk_mode = 1U;
        b_mage->spell_id = 1U; b_mage->proj_frame = 0xFEU; b_mage->target_idx = 0U;
        b_mage->frame_num = 0U;
        eng_beam.battle_sim().update_ent_screen(b_orc);
        eng_beam.battle_sim().update_ent_screen(b_mage);
        eng_beam.battle_sim().mark_ent_grid(1U, b_orc);
        eng_beam.battle_sim().mark_ent_grid(2U, b_mage);

        eng_beam.battle_sim().step_entities();
        assert(eng_beam.last_battle_snapshot().cmds[0].fx_spell_id == 1U);
        assert(eng_beam.last_battle_snapshot().cmds[0].hit_flash == 3U);
        assert(b_orc->fx_id == 11U);
        assert(b_orc->fx_spell_id == 1U);
        assert(b_orc->hit_flash == 2U);

        /* Step through remaining 6 FX frames until fx_id == 0 resets fx_spell_id */
        for (int t = 0; t < 6; t++) {
            eng_beam.battle_sim().step_entities();
        }
        assert(b_orc->fx_id == 0U);
        assert(b_orc->fx_spell_id == 0U);
        assert(b_orc->hit_flash == 0U);
    }
}

} // namespace

int main()
{
    test_core_templates();
    test_headless_world_gen();
    test_headless_save_roundtrip();
    test_headless_sim_and_events();
    test_headless_battle_wall_collision();
    test_large_battle_and_power_bar();
    test_battle_visual_fx_cues();
    std::printf("PASS\n");
    return 0;
}
