/*
 * test_core_sim.cpp: Standalone headless core engine unit test.
 * Compiled strictly with -Iinclude/core -Isrc/plat/fs -Isrc/plat/host and
 * linked ONLY against libstronghold_core.a + plat_fs_host.o (zero HostVideo,
 * HostInput, AssetStore, HudState, or STRONG.DAT).
 */
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "sim.hpp"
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

    assert(eng1.world().map_objs == eng2.world().map_objs);
    assert(eng1.world().map_flags == eng2.world().map_flags);
    assert(eng1.world().map_elev == eng2.world().map_elev);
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
    for (i8 e : eng1.world().map_elev) {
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
    u8 loaded = save_load_from_fd(engine, rfd);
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
    u8 written = save_write_to_fd(engine, wfd);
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
    assert(save_load_from_fd(engine, rfd) == 1U);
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
    world.map_objs[static_cast<size_t>(40) * 60U + 20U] = wall_tile_idx;

    /* Spawn a ground fighter unit at the camera tile */
    Unit *u = unit_spawn(engine, 40, 20, 40, 20, 0U, 5U, 0U);
    assert(u != nullptr);

    engine.battle_mut().reset();
    engine.battle_mut().entities_dirty = 1U;

    /* Derive wall-blocked columns headlessly, then sync and step battle */
    engine.compute_default_wall_columns();

    bool found_wall_blocker = false;
    for (size_t r = 0U; r < BattleScene::kGridRows; r++) {
        for (size_t c = 0U; c < BattleScene::kGridCols; c++) {
            if (engine.battle().ent_grid_gnd[r][c] == 0xFFU) {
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
        if (engine.battle().ent_grid_gnd[r][52U] == 0xFFU) {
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
    test_headless_world_gen();
    test_headless_save_roundtrip();
    test_headless_sim_and_events();
    test_headless_battle_wall_collision();
    std::printf("PASS\n");
    return 0;
}
