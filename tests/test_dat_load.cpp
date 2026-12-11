#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

#include "types.hpp"
#include "plat_video.hpp"
#include "plat_fs.hpp"
#include "host/plat_host.hpp"
#include "rng.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "world_state.hpp"
#include "battle_scene.hpp"
#include "data_tables.hpp"
#include "gfx.hpp"
#include "strong.hpp"
#include "globals.hpp"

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

static int s_fatal_count = 0;
static int s_last_fatal_err = 0;

namespace stronghold {
void fatal_error(int err)
{
    s_fatal_count++;
    s_last_fatal_err = err;
}
} // namespace stronghold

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

static void test_struct_layouts_and_globals(HostVideo &video, AssetStore &assets)
{
    BattleScene battle;
    WorldState world;
    DisplayEntity *ent;

    assert(g_vga_fb == video.screen_fb());
    assert(g_combat_msg_fb == video.screen_fb());
    assert(g_view_rect.fb == video.screen_fb());
    assert(g_screen_rect.fb == video.screen_fb());
    assert(g_mini_rect.fb == video.screen_fb());
    assert(g_msg_rect.fb == video.screen_fb());
    assert(g_side_panel_rect.fb == video.screen_fb());

    assert(assets.unit_rt.size() == 42U);
    assert(battle.entities.size() == 24U);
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
    ent->anim_tbl = nullptr;
    ent->unit = nullptr;
    ent->unit_def = &kUnitDefs[0];
    ent->screen_x = 100;
    ent->screen_y = 80;
    ent->status_flags = 0x0040U;
    ent->fx_id = 12;
    assert(ent->x == 123 && ent->y == 45);
    assert(ent->dx == -1 && ent->dy == 1);
    assert(ent->unit_def == &kUnitDefs[0]);
    assert(ent->screen_x == 100 && ent->screen_y == 80);
    assert(ent->anim_spec() == nullptr);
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
    u.set_order(UNIT_ORDER_READY);
    assert(u.is_ready() && !u.is_home());
    u.set_order(UNIT_ORDER_HOME);
    assert(u.is_ready() && u.is_home());
    u.clear_order(UNIT_ORDER_READY);
    assert(!u.is_ready() && u.is_home());
    u.status_flags = UNIT_STATUS_DISEASED | UNIT_STATUS_MIRROR;
    u.trait_flags = UNIT_TRAIT_FEMALE;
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
    assert(!reg.has_flag(REG_FLAG_AT_WAR));
    reg.set_flag(REG_FLAG_AT_WAR);
    assert(reg.has_flag(REG_FLAG_AT_WAR));
    reg.clear_flag(REG_FLAG_AT_WAR);
    assert(!reg.has_flag(REG_FLAG_AT_WAR));
    assert(!reg.has_sheet(SHEET_ACTIVE));
    reg.set_sheet(SHEET_ACTIVE);
    assert(reg.has_sheet(SHEET_ACTIVE));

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
    bq.flags = BQ_FLAG_STARTED | BQ_FLAG_REPLACE | BQ_FLAG_TIER2;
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
    assert(s_fatal_count == 0);
    assert(assets.dat_image_data() != nullptr);
    assert(assets.dat_image_size() == 5259205UL);
    assert(assets.file_sizes[0] == assets.dat_image_size());

    count = assets.load_dat_directory();
    assert(s_fatal_count == 0);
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
    assert(s_fatal_count == 0);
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
    assert(s_fatal_count == 0);
}

int main(void)
{
    HostVideo video;
    HostFileSystem fs;
    Rng rng;
    AssetStore assets(video, fs, rng);

    init_view_rects(video.screen_fb());
    test_struct_layouts_and_globals(video, assets);
    test_dat_load_and_resources(fs, assets);
    test_alloc_realloc_free_and_fmt(video, assets, rng);
    test_raii_destruction_order(video, fs);
    printf("PASS\n");
    return 0;
}
