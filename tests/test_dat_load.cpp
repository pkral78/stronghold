#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

#include "types.hpp"
#include "plat_video.hpp"
#include "i_file_system.hpp"
#include "asset_types.hpp"
#include "host/plat_host.hpp"
#include "rng.hpp"
#include "engine_config.hpp"
#include "game_events.hpp"
#include "view_query.hpp"
#include "game_engine.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "world_state.hpp"
#include "battle_scene.hpp"
#include "hud_state.hpp"
#include "data_tables.hpp"
#include "gfx.hpp"
#include "rgba_sprite.hpp"
#include "game_app.hpp"
#include "ui_controller.hpp"
#include "unit_card_panel.hpp"

using namespace stronghold;

static_assert(sizeof(SoundHdr) == 13, "SoundHdr must be 13 bytes");
static_assert(sizeof(Unit) == 55 &&
              sizeof(Region) == 174 &&
              sizeof(TileDef) == 9 &&
              sizeof(TileOrderRec) == 19 &&
              sizeof(BuildQueueEntry) == 18,
              "Packed savegame record sizes must stay binary compatible");
static_assert(std::is_trivially_copyable_v<Unit> &&
              std::is_trivially_copyable_v<Region> &&
              std::is_trivially_copyable_v<TileDef> &&
              std::is_trivially_copyable_v<TileOrderRec> &&
              std::is_trivially_copyable_v<BuildQueueEntry>,
              "Packed savegame records must stay trivially copyable");

static_assert(std::is_const_v<std::remove_reference_t<decltype(kBldgDefs[0])>>,
              "kBldgDefs must be immutable");
static_assert(std::is_const_v<std::remove_reference_t<decltype(kUnitDefs[0])>>,
              "kUnitDefs must be immutable");
static_assert(std::is_const_v<std::remove_reference_t<decltype(kSpells[0])>>,
              "kSpells must be immutable");
static_assert(std::is_const_v<std::remove_reference_t<decltype(kXpTables[0][0])>>,
              "kXpTables must be immutable");
static_assert(std::is_const_v<std::remove_reference_t<decltype(kFileNames[0])>>,
              "kFileNames must be immutable");
static_assert(std::is_const_v<std::remove_reference_t<decltype(kAnimSpecs[0])>>,
              "kAnimSpecs must be immutable");
static_assert(std::is_const_v<std::remove_reference_t<decltype(kFxAnims[0])>>,
              "kFxAnims must be immutable");
static_assert(sizeof(EngineConfig::msg_delay) == 1 &&
              sizeof(EngineConfig::victory_msg_delay) == 1 &&
              sizeof(EngineConfig::hud_dirty) == 1,
              "SAVE.000 EngineConfig byte fields must be exact 1-byte u8");
static_assert(kBldgHasVariant.size() == 248U,
              "kBldgHasVariant must cover all 248 building definitions");
static_assert(std::is_const_v<std::remove_reference_t<decltype(kBldgHasVariant[0])>>,
              "kBldgHasVariant must be immutable");
static_assert(!std::is_constructible_v<AssetStore, IVideo &, IFileSystem &, Rng &>,
              "AssetStore must not accept Rng&");
static_assert(std::is_constructible_v<AssetStore, IVideo &, IFileSystem &, IFatalHandler &>,
              "AssetStore must construct with (IVideo&, IFileSystem&, IFatalHandler&)");
static_assert(std::is_constructible_v<GameEngine, IFileSystem &, IFatalHandler &, IGameEvents &, const IViewQuery &>,
              "GameEngine must construct headlessly with (IFileSystem&, IFatalHandler&, IGameEvents&, const IViewQuery&)");
template <typename T>
concept HasAnimTbl = requires(T e) { e.anim_tbl; };
template <typename T>
concept HasAnimVariant = requires(T e) { e.anim_variant; };
static_assert(!HasAnimTbl<DisplayEntity>,
              "DisplayEntity must not hold AnimTable* anim_tbl");
static_assert(HasAnimVariant<DisplayEntity>,
              "DisplayEntity must hold u8 anim_variant");

STATIC_ASSERT(offsetof(Unit, xp) == 0x10 &&
              offsetof(Unit, region_idx) == 0x1A &&
              offsetof(Unit, path_steps) == 0x1B &&
              offsetof(Unit, path_idx) == 0x2F &&
              offsetof(Unit, order_flags) == 0x33 &&
              offsetof(Unit, path_fail_day) == 0x34 &&
              offsetof(Unit, equip_packed) == 0x36,
              "Unit layout mismatch");
STATIC_ASSERT(offsetof(Region, abilities) == 0x29 &&
              offsetof(Region, xp) == 0x35 &&
              offsetof(Region, side) == 0x3F &&
              offsetof(Region, gold) == 0x56 &&
              offsetof(Region, food_stored) == 0x60 &&
              offsetof(Region, granary_cap) == 0x7E &&
              offsetof(Region, vault_cap) == 0x8A &&
              offsetof(Region, build_tier_cap) == 0x9A &&
              offsetof(Region, thief_count) == 0xAD,
              "Region layout mismatch");
STATIC_ASSERT(offsetof(TileDef, x) == 4 &&
              offsetof(TileDef, y) == 6 &&
              offsetof(TileDef, mine_timer) == 8,
              "TileDef layout mismatch");
STATIC_ASSERT(offsetof(BuildQueueEntry, width_tiles) == 0x07 &&
              offsetof(BuildQueueEntry, work_rem) == 0x0B &&
              offsetof(BuildQueueEntry, work_total) == 0x0C &&
              offsetof(BuildQueueEntry, flags) == 0x0D &&
              offsetof(BuildQueueEntry, last_work_day) == 0x0F &&
              offsetof(BuildQueueEntry, frame) == 0x11,
              "BuildQueueEntry layout mismatch");

class OrderCheckAudio final : public IAudio {
public:
    const AssetStore *assets = nullptr;
    bool shutdown_saw_valid_dat = false;
    int shutdown_calls = 0;

    bool init(const AudioConfig &) override { return true; }
    void shutdown() override
    {
        shutdown_calls++;
        if (assets != nullptr && assets->dat_image_size() > 0U) {
            shutdown_saw_valid_dat = true;
        }
    }
    bool has_dig() const override { return false; }
    bool has_midi() const override { return false; }
    bool dig_playing() override { return false; }
    bool midi_playing() override { return false; }
    void play_pcm(const u8 *, u32, u16, u8) override {}
    void stop_dig() override {}
    void set_pan(u8) override {}
    void play_xmi(const u8 *, u32, u8) override {}
    void stop_midi() override {}
    void set_midi_vol(u8) override {}
};

static void test_struct_layouts_and_subsystems(HostVideo &video, AssetStore &assets, HudState &hud)
{
    BattleScene battle;
    WorldState world;
    DisplayEntity *ent;

    assert(hud.vga_fb == video.screen_fb());
    assert(hud.combat_msg_fb == video.screen_fb());
    assert(hud.view_rect.fb == video.screen_fb());
    assert(hud.screen_rect.fb == video.screen_fb());
    assert(hud.mini_rect.fb == video.screen_fb());

    assert(assets.unit_rt.size() == 42U);
    assert(battle.entities.size() == BattleScene::kMaxEntities);
    assert(BattleScene::kMaxEntities == 48U);
    assert(HudRenderer::compute_power_bar_height(0ULL, 0ULL) == 0U);
    assert(HudRenderer::compute_power_bar_height(0ULL, 100ULL) == 0U);
    assert(HudRenderer::compute_power_bar_height(100ULL, 0ULL) == 0x26U);
    assert(HudRenderer::compute_power_bar_height(100ULL, 100ULL) == 19U);
    assert(HudRenderer::compute_power_bar_height(10000000000ULL, 10000000000ULL) == 19U);
    assert(sizeof(kBldgDefs) / sizeof(kBldgDefs[0]) == 248U);
    assert(sizeof(kUnitDefs) / sizeof(kUnitDefs[0]) == 42U);
    assert(sizeof(kSpells) / sizeof(kSpells[0]) == 15U);
    assert(sizeof(kAnimSpecs) / sizeof(kAnimSpecs[0]) == 139U);
    assert(sizeof(kFxAnims) / sizeof(kFxAnims[0]) == 9U);
    assert(sizeof(kFileNames) / sizeof(kFileNames[0]) == 544U);

    ent = &battle.entities[0];
    memset(ent, 0, sizeof(*ent));
    ent->x = 123;
    ent->y = 45;
    ent->dx = -1;
    ent->dy = 1;
    ent->frame_num = 3;
    ent->frame_idx = 2;
    ent->anim_variant = 0U;
    ent->unit = nullptr;
    ent->unit_def = nullptr;
    assert(ent->anim_spec() == nullptr);
    ent->unit_def = &kUnitDefs[0];
    ent->screen_x = 100;
    ent->screen_y = 80;
    ent->status_flags = 0x0040U;
    ent->fx_id = 12;
    assert(ent->x == 123 && ent->y == 45);
    assert(ent->dx == -1 && ent->dy == 1);
    assert(ent->unit_def == &kUnitDefs[0]);
    assert(ent->screen_x == 100 && ent->screen_y == 80);
    assert(unit_anim_spec(&kUnitDefs[0], 0) != nullptr);
    assert(ent->anim_spec() == unit_anim_spec(&kUnitDefs[0], 2));
    assert(ent->is_alive());
    assert(ent->is_player_side());
    ent->side = 1;
    ent->state = 2;
    assert(!ent->is_player_side());
    assert(!ent->is_alive());

    /* Record helper methods on PACKED Unit (by-value access, UBSan-clean) */
    Unit u{};
    assert(!u.is_ready() && !u.is_home() && !u.is_rallied());
    assert(!u.is_diseased() && !u.has_mirror() && !u.is_female());
    assert(u.weapon_bonus() == 0 && u.armor_bonus() == 0);
    u.set_order(UnitOrder::Ready);
    assert(u.is_ready() && !u.is_home());
    u.set_order(UnitOrder::Home);
    assert(u.is_ready() && u.is_home());
    u.clear_order(UnitOrder::Ready);
    assert(!u.is_ready() && u.is_home());
    u.set_status(UnitStatus::Diseased | UnitStatus::Mirror);
    u.set_trait(UnitTrait::Female);
    assert(u.is_diseased() && u.has_mirror() && u.is_female());
    u.equip_packed = static_cast<u8>(3 + 6 * 2); /* +3 weapon, +2 armor */
    assert(u.weapon_bonus() == 3 && u.armor_bonus() == 2);
    u.equip_packed = static_cast<u8>(5 + 6 * 5); /* -1 weapon (5-6), -1 armor (5-6) */
    assert(u.weapon_bonus() == -1 && u.armor_bonus() == -1);
    u.equip_packed = static_cast<u8>(4 + 6 * 4); /* -2 weapon (4-6), +4 armor */
    assert(u.weapon_bonus() == -2 && u.armor_bonus() == 4);
    u.path_idx = 3;
    u.path_len = 5;
    u.clear_path();
    assert(u.path_idx == 0 && u.path_len == 0);

    /* Record helper methods on PACKED Region */
    Region reg{};
    assert(reg.is_player() && !reg.is_enemy() && !reg.is_standing());
    reg.side = 1;
    reg.is_active = 1;
    assert(!reg.is_player() && reg.is_enemy() && reg.is_standing());
    assert(!reg.has_flag(RegionFlag::AtWar));
    reg.set_flag(RegionFlag::AtWar);
    assert(reg.has_flag(RegionFlag::AtWar));
    reg.clear_flag(RegionFlag::AtWar);
    assert(!reg.has_flag(RegionFlag::AtWar));
    assert(!reg.has_sheet(SheetFlag::Active));
    reg.set_sheet(SheetFlag::Active);
    assert(reg.has_sheet(SheetFlag::Active));

    /* Record helper methods on PACKED TileDef */
    TileDef td{};
    assert(td.is_empty() && td.is_ruined() && !td.is_static_terrain() && !td.is_repairable());
    td.bldg_id = 61;
    td.condition = 0xFFU;
    td.region_idx = 0xFFU;
    assert(!td.is_empty() && !td.is_ruined() && td.is_static_terrain() && !td.is_repairable());
    td.region_idx = 0;
    td.condition = 4;
    assert(!td.is_static_terrain() && td.is_repairable());
    td.condition = 8;
    assert(!td.is_repairable());
    td.condition = 0;
    assert(td.is_ruined() && td.is_repairable());

    /* Record helper methods on PACKED BuildQueueEntry */
    BuildQueueEntry bq{};
    assert(!bq.is_started() && !bq.is_replace() && bq.tier_slot() == 0U);
    bq.set_flag(BuildQueueFlag::Started | BuildQueueFlag::Replace | BuildQueueFlag::Tier2);
    assert(bq.is_started() && bq.is_replace() && bq.tier_slot() == 2U);

    /* WorldState RAII allocation & reset_session */
    world.alloc();
    assert(world.tile_def_count == 0xF8U);
    assert(world.tile_defs[0].is_static_terrain());
    world.regions[0] = std::make_unique<Region>();
    world.region_count = 1U;
    world.reset_session();
    assert(world.region_count == 0U && world.regions[0] == nullptr);

    battle.reset();
    assert(battle.entity_count == 0U);
}

static void test_dat_load_and_resources(HostFileSystem &fs, AssetStore &assets)
{
    u32 count;
    u32 i;
    u32 pcm_count = 0;
    u32 xmi_count = 0;
    const u8 *cur0;
    i16 w;
    i16 h;
    u8 *copy;
    int fh;
    u8 hdr4[4];
    u32 dir_off_read;
    u32 shortfall;

    fs.set_root("original");
    assets.init_files();
    assert(assets.dat_image_data() != nullptr);
    assert(assets.dat_image_size() == 5259205UL);
    assert(assets.file_sizes[0] == assets.dat_image_size());

    count = assets.load_dat_directory();
    assert(count == 3451U);
    assert(assets.dat_entry_count() == 3451U);
    assert(assets.dat_entries_data() != nullptr);
    assert(assets.dat_write_pos() == 5186734UL);
    assert(assets.dat_cursor() == assets.dat_entries_data());
    assert(assets.dat_count() == 0U);

    DatEntry *entries = assets.dat_entries_data();

    /* Cursor sprite #0 checks: type == 1, w == 11, h == 16 */
    cur0 = (const u8 *)assets.load(&entries[0]);
    assert(cur0 != nullptr);
    assert(cur0 == assets.dat_image_data() + entries[0].offset);
    assert(cur0[0] == 1U);
    w = (i16)((u16)cur0[5] | ((u16)cur0[6] << 8));
    h = (i16)((u16)cur0[7] | ((u16)cur0[8] << 8));
    assert(w == 11);
    assert(h == 16);

    /* Freeing an interior dat_image pointer returned by load() must be a safe no-op */
    assets.free((void *)cur0);
    assert(cur0[0] == 1U);

    /* Reallocating an interior dat_image pointer must preserve existing bytes and be heap-freeable */
    copy = (u8 *)assets.realloc((void *)cur0, entries[0].size + 32U);
    assert(copy != nullptr);
    assert(copy != cur0);
    assert(memcmp(copy, cur0, entries[0].size) == 0);
    assets.free(copy);

    /* Copy loader allocates independent heap block */
    copy = (u8 *)assets.load_copy(&entries[0]);
    assert(copy != nullptr);
    assert(copy != cur0);
    assert(memcmp(copy, cur0, entries[0].size) == 0);
    assets.free(copy);

    /* Sound entry count check across STRONG.DAT: 95 PCM + 43 XMI = 138 */
    for (i = 0; i < count; i++) {
        if (entries[i].size >= (u32)sizeof(SoundHdr)) {
            const SoundHdr *hdr = (const SoundHdr *)assets.load(&entries[i]);
            assert(hdr != nullptr);
            if (hdr->type == 3U &&
                (u32)hdr->sndlen + (u32)sizeof(SoundHdr) == entries[i].size) {
                if (hdr->frequency != 0U) {
                    pcm_count++;
                } else {
                    xmi_count++;
                }
            }
        }
    }
    assert(pcm_count == 95U);
    assert(xmi_count == 43U);

    /* Sequential DatEntry animation frame lookup */
    assert(assets.get_frame(&entries[0], 0U) == (void *)cur0);
    assert(assets.get_frame(&entries[971], 1U) == assets.load(&entries[972]));

    /* File table access for file_id 0 backed by dat_image_ */
    assert(assets.get_file_size(0) == assets.dat_image_size());
    fh = assets.open_file(0);
    assert(fh == 0);
    assert(assets.tell_file(fh) == 0U);
    shortfall = assets.read_file(fh, hdr4, 4U);
    assert(shortfall == 0U);
    dir_off_read = (u32)hdr4[0] | ((u32)hdr4[1] << 8) |
                   ((u32)hdr4[2] << 16) | ((u32)hdr4[3] << 24);
    assert(dir_off_read == assets.dat_write_pos());
    assert(assets.tell_file(fh) == 4U);
    assets.seek_file(fh, assets.dat_image_size() - 2U);
    assert(assets.tell_file(fh) == assets.dat_image_size() - 2U);
    assert(assets.read_file(fh, hdr4, 4U) == 2U);
    assert(assets.tell_file(fh) == assets.dat_image_size());
    assets.close_file(fh);
}

static void test_alloc_realloc_free_and_fmt(HostVideo &video, AssetStore &assets, Rng &rng)
{
    void *scratch;
    u8 *p;
    void *c;
    char *s0 = nullptr;
    char *s1;
    char dst[64];
    int i;

    /* 0xFA0FUL returns scratch_fb() and free(scratch_fb()) / nullptr are safe no-ops */
    scratch = assets.alloc(0xFA0FUL);
    assert(scratch == video.scratch_fb());
    assert(assets.realloc(scratch, 0xFA0FUL) == video.scratch_fb());
    for (i = 0; i < 64; i++) {
        video.scratch_fb()[i] = (u8)(i ^ 0x5A);
    }
    p = (u8 *)assets.realloc(scratch, 128U);
    assert(p != nullptr && p != video.scratch_fb());
    for (i = 0; i < 64; i++) {
        assert(p[i] == (u8)(i ^ 0x5A));
    }
    assets.free(p);
    memset(video.scratch_fb(), 0, 64U);
    assets.free(scratch);
    assets.free(nullptr);

    /* Standard alloc / realloc grow / realloc shrink / free under ASan/UBSan */
    p = (u8 *)assets.alloc(64U);
    assert(p != nullptr);
    memset(p, 0xA5, 64U);
    p = (u8 *)assets.realloc(p, 512U);
    assert(p != nullptr);
    for (i = 0; i < 64; i++) {
        assert(p[i] == 0xA5);
    }
    p[511] = 0x5A;
    p = (u8 *)assets.realloc(p, 32U);
    assert(p != nullptr);
    for (i = 0; i < 32; i++) {
        assert(p[i] == 0xA5);
    }
    assets.free(p);

    c = assets.realloc(nullptr, 48U);
    assert(c != nullptr);
    assets.free(c);

    c = assets.alloc_cache(128U);
    assert(c != nullptr);
    memset(c, 0x77, 128U);
    assets.free(c);

    /* Temp string ring formatting and cleanup */
    for (i = 0; i < 10; i++) {
        s0 = assets.fmt_temp("val=%d", i);
        assert(s0 != nullptr);
    }
    assert(strcmp(s0, "val=9") == 0);
    s1 = AssetStore::sprintf(dst, "%s:%d", "ok", 42);
    assert(s1 == dst && strcmp(dst, "ok:42") == 0);
    assets.flush_temp_strings();

    /* PRNG range */
    rng.seed(0x12345678UL);
    for (i = 0; i < 16; i++) {
        assert(rng.range(100U) < 100U);
    }

    assets.shutdown();
    assert(assets.dat_entries_data() == nullptr);
    assert(assets.dat_image_data() == nullptr);
    assert(assets.dat_image_size() == 0U);
    assert(assets.dat_entry_count() == 0U);
    /* Second shutdown must be a safe idempotent no-op */
    assets.shutdown();
}

static void test_raii_destruction_order(HostVideo &video, HostFileSystem &fs)
{
    OrderCheckAudio mock_audio;
    fs.set_root("original");
    {
        AssetStore assets(video, fs);
        mock_audio.assets = &assets;
        AudioEngine audio(mock_audio, assets);

        assets.init_files();
        assert(assets.load_dat_directory() == 3451U);
        audio.init(AudioConfig{ true, true });
        audio.set_sfx_enabled(1U);
        audio.set_music_enabled(1U);
        assert(!audio.any_playing());
        assert(AudioEngine::screen_x_to_pan(0) == 127);
        assert(AudioEngine::screen_x_to_pan(210) == 0);
        /* Scope exit destroys AudioEngine BEFORE AssetStore with 0 leaks. */
    }
    assert(mock_audio.shutdown_calls == 1);
    assert(mock_audio.shutdown_saw_valid_dat);
}

class TestFatalHandler final : public IFatalHandler {
public:
    [[noreturn]] void fatal_error(int err) override
    {
        throw GameExit{ err };
    }
};

static void test_headless_game_engine_and_contracts(HostVideo &video, HostFileSystem &fs)
{
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    GameEngine engine(fs, fatal, events, view);

    assert(engine.config().msg_delay == 3U);
    assert(engine.config().victory_msg_delay == 15U);
    assert(engine.config().hud_dirty == 0U);
    assert(engine.world().spawn_params.size() == 44U);
    assert(engine.world().spawn_params[0] == 5U);
    assert(engine.world().spawn_params[7] == 5U);
    assert(engine.last_battle_snapshot().count == 0U);

    engine.rng().seed(0x12345678UL);
    for (int i = 0; i < 16; i++) {
        assert(engine.rand_range(100) < 100U);
    }
    char *s = engine.fmt_temp("day=%d", 7);
    assert(s != nullptr && strcmp(s, "day=7") == 0);
    engine.flush_temp_strings();

    /* kBldgHasVariant sanity checks across key building ID ranges */
    assert(!kBldgHasVariant[0]);
    assert(kBldgHasVariant[1]);
    assert(kBldgHasVariant[45]);
    assert(!kBldgHasVariant[46]);
    assert(kBldgHasVariant[52]);
    assert(!kBldgHasVariant[61]);
    assert(kBldgHasVariant[115]);
    assert(!kBldgHasVariant[146]);
    assert(kBldgHasVariant[168]);
    assert(kBldgHasVariant[171]);
    assert(kBldgHasVariant[238]);
    assert(!kBldgHasVariant[239]);
    assert(!kBldgHasVariant[247]);

    /* 3-arg AssetStore constructor without Rng& */
    AssetStore store3(video, fs, fatal);
    assert(!store3.is_loaded());
}

static void test_game_app_teardown_on_game_exit()
{
    /* Exercise full GameApp construction + GameExit & custom exception unwinds
     * verifying acyclic RAII destruction order (ui -> renderer -> cursor ->
     * engine -> events -> view_query -> audio -> hud -> assets -> Platform&)
     * with zero leaks under ASan/UBSan. */
    HostVideo video;
    HostInput input;
    HostFileSystem fs;
    OrderCheckAudio mock_audio;
    Platform plat{ video, input, fs, mock_audio };

    fs.set_root("original");

    /* 1. Normal GameExit(0) unwind via GameApp::fatal_error(0) */
    bool caught_normal = false;
    try {
        GameApp app(plat);
        assert(app.events.is_bound());
        assert(app.view_query.is_bound());
        assert(&app.ui.engine() == &app.engine);
        assert(&app.ui.renderer() == &app.renderer);
        assert(&app.ui.audio() == &app.audio);
        assert(&app.ui.cursor() == &app.cursor);

        mock_audio.assets = &app.assets;
        app.ui.init_view_rects();
        assert(app.ui.msg_wait().msg_rect.fb == plat.video.screen_fb());
        assert(app.ui.unit_card().side_panel_rect.fb == plat.video.screen_fb());
        app.assets.init_files();
        assert(app.assets.load_dat_directory() == 3451U);
        app.audio.init(AudioConfig{ true, true });
        app.engine.world_mut().alloc();
        app.renderer.init_noise();
        /* Verify HudState ScopedAssetPtr buffers + FliPlayer::fli_buf_ +
         * DialogSystem::sparkle_save_buf_ destroy cleanly before AssetStore
         * on GameExit unwind (0 leaks / 0 double-frees). */
        app.hud.view_save_top.reset(static_cast<u8 *>(app.assets.alloc(64U)));
        app.hud.view_save_bot.reset(static_cast<u8 *>(app.assets.alloc(64U)));
        app.hud.remap_lut.reset(static_cast<u8 *>(app.assets.alloc(256U)));
        assert(app.hud.view_save_top.get() != nullptr);
        assert(app.hud.view_save_bot.get() != nullptr);
        assert(app.hud.remap_lut.get() != nullptr);
        app.ui.fli().alloc_buf(64U);
        assert(app.ui.fli().buf() != nullptr);
        app.ui.dialogs().set_sparkle_save_buf(static_cast<u8 *>(app.assets.alloc(64U)));
        assert(app.ui.dialogs().sparkle_save_buf() != nullptr);

        app.fatal_error(0);
    } catch (const GameExit &e) {
        caught_normal = (e.err_code == 0);
    }
    assert(caught_normal);
    assert(mock_audio.shutdown_calls == 1);
    assert(mock_audio.shutdown_saw_valid_dat);

    /* 2. Fatal GameExit(0x80) unwind via GameApp::fatal_error(0x80) */
    mock_audio.shutdown_calls = 0;
    mock_audio.shutdown_saw_valid_dat = false;
    bool caught_fatal = false;
    try {
        auto app = std::make_unique<GameApp>(plat);
        mock_audio.assets = &app->assets;
        app->hud.init_view_rects(plat.video);
        app->assets.init_files();
        assert(app->assets.load_dat_directory() == 3451U);
        app->audio.init(AudioConfig{ true, true });
        app->fatal_error(0x80);
    } catch (const GameExit &e) {
        caught_fatal = (e.err_code == 0x80);
    }
    assert(caught_fatal);
    assert(mock_audio.shutdown_calls == 1);
    assert(mock_audio.shutdown_saw_valid_dat);

    /* 3. Non-GameExit (DriverExit-style) unwind with NullAudio */
    struct SimulatedDriverExit { int code; };
    NullAudio null_audio;
    Platform plat_null{ video, input, fs, null_audio };
    bool caught_driver = false;
    try {
        GameApp app(plat_null);
        app.hud.init_view_rects(plat_null.video);
        app.assets.init_files();
        assert(app.assets.load_dat_directory() == 3451U);
        app.audio.init(AudioConfig{ true, true });
        throw SimulatedDriverExit{ 0 };
    } catch (const SimulatedDriverExit &e) {
        caught_driver = (e.code == 0);
    }
    assert(caught_driver);

    /* 4. Unbound ClassicGameEvents calls must be safe no-ops */
    ClassicGameEvents unbound_events;
    assert(!unbound_events.is_bound());
    unbound_events.on_message(MsgTarget::Screen, "unbound");
    unbound_events.on_wait_ticks(1U);
    unbound_events.on_wait_sound(1U);
    unbound_events.on_sfx(0U, 105);
    unbound_events.on_music_track(0U);
    unbound_events.on_ambient_track(0U);
    unbound_events.on_audio_purge();
    unbound_events.on_audio_stop();
    unbound_events.on_hud_dirty(0xFFU);
    unbound_events.on_party_slider_dirty(0U);
    unbound_events.on_world_loaded();
    unbound_events.on_session_reset();
    unbound_events.on_unit_card_close();
    unbound_events.on_spell_impact_delay(1U);
    unbound_events.on_season_will_change(0U);
    unbound_events.on_season_changed(1U, false);
    unbound_events.on_promotion(0U, "Lord", "Baron", 0U);
    unbound_events.on_stronghold_fallen(4U, "Orc", 1U, false);
    unbound_events.on_campaign_victory("Lord", "Emperor");
    unbound_events.on_campaign_defeat("Lord");
    unbound_events.on_all_enemies_defeated(false);
}

static void test_scoped_asset_ptr(HostVideo &video, HostFileSystem &fs)
{
    static_assert(!std::is_copy_constructible_v<ScopedAssetPtr<u8>>,
                  "ScopedAssetPtr must be non-copy-constructible");
    static_assert(!std::is_copy_assignable_v<ScopedAssetPtr<u8>>,
                  "ScopedAssetPtr must be non-copy-assignable");
    static_assert(std::is_move_constructible_v<ScopedAssetPtr<u8>>,
                  "ScopedAssetPtr must be move-constructible");
    static_assert(std::is_move_assignable_v<ScopedAssetPtr<u8>>,
                  "ScopedAssetPtr must be move-assignable");

    TestFatalHandler fatal;
    AssetStore assets(video, fs, fatal);

    /* 1. Allocate via AssetStore::alloc(), index via operator[], free on scope exit */
    {
        auto buf = ScopedAssetPtr<u8>::alloc(assets, 64U);
        assert(static_cast<bool>(buf));
        assert(buf.get() != nullptr);
        for (size_t i = 0; i < 64U; i++) {
            buf[i] = static_cast<u8>(i ^ 0xA5U);
        }
        assert(buf[0] == 0xA5U && buf[63] == (63U ^ 0xA5U));
        u8 *grown = buf.realloc(128U);
        assert(grown != nullptr && grown == buf.get());
        assert(buf[0] == 0xA5U && buf[63] == (63U ^ 0xA5U));
    }

    /* 2. .reset() frees and nulls */
    {
        ScopedAssetPtr<u8> buf(assets, static_cast<u8 *>(assets.alloc(32U)));
        assert(buf.get() != nullptr);
        buf[0] = 0x77U;
        buf.reset();
        assert(!static_cast<bool>(buf));
        assert(buf.get() == nullptr);
        /* Idempotent second reset */
        buf.reset();
        assert(buf.get() == nullptr);
    }

    /* 3. .release() suppresses free and returns raw pointer */
    {
        u8 *raw = nullptr;
        {
            auto buf = ScopedAssetPtr<u8>::alloc(assets, 48U);
            buf[0] = 0x5AU;
            buf[47] = 0x3CU;
            raw = buf.release();
            assert(!static_cast<bool>(buf));
            assert(buf.get() == nullptr);
        }
        /* Must still be valid after ScopedAssetPtr exited scope */
        assert(raw != nullptr && raw[0] == 0x5AU && raw[47] == 0x3CU);
        assets.free(raw);
    }

    /* 4. Move construction & move assignment (freeing prior buffer cleanly) */
    {
        auto a = ScopedAssetPtr<u8>::alloc(assets, 40U);
        a[0] = 0x11U;
        u8 *orig_a = a.get();

        ScopedAssetPtr<u8> b(std::move(a));
        assert(a.get() == nullptr);
        assert(b.get() == orig_a && b[0] == 0x11U);

        auto c = ScopedAssetPtr<u8>::alloc(assets, 80U);
        c[0] = 0x22U;
        c = std::move(b); /* Frees c's prior 80-byte buffer with 0 leaks */
        assert(b.get() == nullptr);
        assert(c.get() == orig_a && c[0] == 0x11U);

        /* Self-move-assignment must leave buffer intact and valid */
        ScopedAssetPtr<u8> *alias = &c;
        c = std::move(*alias);
        assert(c.get() == orig_a && c[0] == 0x11U);
    }

    /* 5. Throwing realloc(0U) (GameExit{0x13}) unwinds and frees original buffer cleanly */
    bool caught_realloc = false;
    try {
        auto buf = ScopedAssetPtr<u8>::alloc(assets, 64U);
        buf[0] = 0xABU;
        (void)buf.realloc(0U);
    } catch (const GameExit &e) {
        caught_realloc = (e.err_code == 0x13);
    }
    assert(caught_realloc);

    /* 6. Exception unwind (throw GameExit{1}) frees cleanly with 0 ASan leaks */
    bool caught = false;
    try {
        auto guard1 = ScopedAssetPtr<u8>::alloc(assets, 128U);
        auto guard2 = ScopedAssetPtr<char>::alloc(assets, 64U);
        guard1[0] = 0xEEU;
        guard2[0] = 'X';
        throw GameExit{ 1 };
    } catch (const GameExit &e) {
        caught = (e.err_code == 1);
    }
    assert(caught);
}

static void test_truecolor_creature_portraits()
{
    static constexpr u8 kMissingIds[13] = { 6, 12, 13, 15, 16, 17, 19, 20, 24, 25, 32, 33, 39 };

    /* 1. Verify all 13 exported 115x104 RLE BGRA TGA portraits load cleanly via RgbaSprite::load_tga */
    HostFileSystem port_fs;
    port_fs.set_root("assets/portraits");
    for (u8 uid : kMissingIds) {
        char path[32];
        std::snprintf(path, sizeof(path), "PORT%02u.TGA", static_cast<unsigned>(uid));
        RgbaSprite spr;
        const bool ok = RgbaSprite::load_tga(port_fs, path, spr);
        assert(ok);
        assert(spr.width == 115U && spr.height == 104U);
        assert(spr.pixels.size() == 115U * 104U);
        u32 nonzero_rgb = 0U;
        for (u32 px : spr.pixels) {
            assert(((px >> 24) & 0xFFU) == 0xFFU);
            if ((px & 0x00FFFFFFU) != 0U) {
                nonzero_rgb++;
            }
        }
        assert(nonzero_rgb > 9000U);
    }

    /* 2. Verify UnitCardPanel::draw_portrait() renders PORT06.TGA in true-color mode,
     *    clears cleanly when switching to an original 8-bit portrait, and stays blank in -classic. */
    HostVideo video;
    HostInput input;
    HostFileSystem fs;
    NullAudio audio;
    video.set_mode(0x13);

    /* Stage a temporary workdir with STRONG.DAT + PORTRAIT/ symlink */
    const std::string stage = "/tmp/stronghold_portrait_unit_test";
    (void)std::system(("rm -rf " + stage + " && mkdir -p " + stage + "/STRONG.SAV && ln -s \"$(pwd)/original/STRONG.DAT\" " + stage + "/STRONG.DAT && ln -s \"$(pwd)/assets/portraits\" " + stage + "/PORTRAIT").c_str());
    fs.set_root(stage.c_str());

    Platform plat{ video, input, fs, audio };
    GameApp app(plat);
    app.ui.assets().init_files();
    app.ui.renderer().packer().init_dat(0);
    app.ui.assets().set_dat_fd(app.ui.assets().open_file(0));
    app.ui.hud().init_view_rects(video);

    /* Skeleton [6] has no original portrait in STRONG.DAT; Orc [7] does */
    assert(app.ui.assets().unit_rt[6].port_spr[0] == nullptr);
    assert(app.ui.assets().unit_rt[7].port_spr[0] != nullptr);

    u8 pal[768]{};
    video.set_truecolor_enabled(true);
    std::memset(video.screen_fb(), 0x10, kScreenFbSize);
    app.ui.unit_card().draw_portrait(&kUnitDefs[6], 0U, pal);

    /* Border 0xEC at (15, 9), sentinel 0xF9 inside (16, 10)..(130, 113), rich true-color pixels in rgb32_fb */
    assert(video.screen_fb()[9 * 320 + 15] == 0xECU);
    assert(video.screen_fb()[10 * 320 + 16] == kTrueColorSentinel);
    assert(video.screen_fb()[113 * 320 + 130] == kTrueColorSentinel);
    u32 tc_nonzero = 0U;
    for (int y = 10; y <= 113; y++) {
        for (int x = 16; x <= 130; x++) {
            if ((video.rgb32_fb()[static_cast<size_t>(y) * 320U + static_cast<size_t>(x)] & 0x00FFFFFFU) != 0U) {
                tc_nonzero++;
            }
        }
    }
    assert(tc_nonzero > 9000U);

    /* Switching to Orc [7] (original 8-bit portrait) must clear the true-color rect cleanly */
    app.ui.unit_card().draw_portrait(&kUnitDefs[7], 0U, pal);
    assert(video.screen_fb()[50 * 320 + 60] != kTrueColorSentinel);

    /* In -classic mode (true-color disabled), Skeleton [6] must NOT activate true-color or write sentinel */
    video.set_truecolor_enabled(false);
    std::memset(video.screen_fb(), 0x10, kScreenFbSize);
    app.ui.unit_card().draw_portrait(&kUnitDefs[6], 0U, pal);
    assert(video.screen_fb()[10 * 320 + 16] == 0x10U);
    assert(video.screen_fb()[9 * 320 + 15] == 0x10U);

    (void)std::system(("rm -rf " + stage).c_str());
}

int main(void)
{
    HostVideo video;
    HostFileSystem fs;
    Rng rng;
    TestFatalHandler fatal;
    AssetStore assets(video, fs, fatal);
    HudState hud(&assets);

    hud.init_view_rects(video);
    test_headless_game_engine_and_contracts(video, fs);
    test_struct_layouts_and_subsystems(video, assets, hud);
    test_dat_load_and_resources(fs, assets);
    test_alloc_realloc_free_and_fmt(video, assets, rng);
    test_raii_destruction_order(video, fs);
    test_game_app_teardown_on_game_exit();
    test_scoped_asset_ptr(video, fs);
    test_truecolor_creature_portraits();
    printf("PASS\n");
    return 0;
}
