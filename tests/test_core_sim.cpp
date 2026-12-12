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

} // namespace

int main()
{
    test_core_templates();
    test_headless_world_gen();
    test_headless_save_roundtrip();
    test_headless_sim_and_events();
    test_headless_battle_wall_collision();
    std::printf("PASS\n");
    return 0;
}
