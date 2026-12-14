/*
 * save_load.cpp: SaveSerializer — headless binary SAVE.000-SAVE.999
 *                serializer/deserializer built on BinaryReader/BinaryWriter
 *                and WorldMap::raw_*_span() for 100% byte-exact 51,574-byte
 *                Stronghold v1.0 compatibility.
 */
#include <cstring>
#include <memory>
#include <span>

#include "binary_io.hpp"
#include "scope_guard.hpp"
#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

namespace {

constexpr char kSaveMagic[40] = "0.21.  Stronghold Save.\x1A               ";
static_assert(sizeof(kSaveMagic) == 40U, "SAVE.000 magic header must be 40 bytes");

} // namespace

/* Validates loaded units, reconnects walls, recounts units, resets kingdom
 * party mapping, and notifies observers via on_world_loaded(). */
void SaveSerializer::post_load_fixup()
{
    WorldState &world = engine_.world_mut();
    i16 bad_count = 0;

    for (u16 i = 0U; i < world.unit_count; i++) {
        Unit *unit = &world.units[i];
        if (unit->count > 100U) {
            unit->count = 15U;
            bad_count++;
        }
    }
    if (bad_count != 0) {
        engine_.fatal_error(0x4D);
    }

    for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
        TileDef *td = &world.tile_defs[i];
        if ((kBldgDefs[td->bldg_id].wall_flags & 3U) != 0U) {
            const i16 tx = td->x;
            const i16 ty = td->y;
            engine_.construction().update_wall_tile(tx, ty);
            engine_.construction().update_wall_tile(static_cast<i16>(tx - 1), ty);
            engine_.construction().update_wall_tile(tx, static_cast<i16>(ty + 1));
        }
    }

    engine_.orders().recount_units();
    engine_.seasons().count_player_buildings();
    engine_.kingdom().reset_party_flags();
    engine_.events().on_world_loaded();
    world.events_dirty = 0U;
}

u8 SaveSerializer::load_impl(BinaryReader &reader)
{
    WorldState &world   = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();
    EngineConfig &cfg   = engine_.config_mut();
    char magic_buf[40];
    u8 temp_alloc_count = 0U;

    engine_.events().on_audio_stop();
    engine_.events().on_message(MsgTarget::Screen, "Loading...");

    if (reader.valid()) {
        world.game_in_progress = 0U;
        battle.view_ents_synced = 0U;
        engine_.world_gen().reset_session();

        if (reader.read(magic_buf) &&
            std::memcmp(magic_buf, kSaveMagic, sizeof(kSaveMagic)) == 0 &&
            reader.read_span(world.map.raw_objs_span()) &&
            reader.read_span(world.map.raw_flags_span()) &&
            reader.read_span(world.map.raw_elev_span()) &&
            reader.read(world.map_seed_y) &&
            reader.read(world.map_seed_x) &&
            reader.read(world.unit_count) &&
            world.unit_count <= world.units.size() &&
            reader.read_span(std::span<Unit>(world.units.data(), world.unit_count)) &&
            reader.read(world.tile_order_count) &&
            world.tile_order_count <= world.tile_orders.size() &&
            reader.read_span(std::span<TileOrderRec>(world.tile_orders.data(), world.tile_order_count)) &&
            reader.read(temp_alloc_count) &&
            temp_alloc_count <= static_cast<u8>(world.regions.size())) {

            for (i16 i = 0; i < static_cast<i16>(temp_alloc_count); i++) {
                world.regions[static_cast<size_t>(i)] = std::make_unique<Region>();
                world.region_count = static_cast<u8>(i + 1);
                if (!reader.read(*world.regions[static_cast<size_t>(i)])) {
                    goto load_fail;
                }
            }

            if (reader.read(world.lord_roll_seed) &&
                reader.read(world.player_party_count) &&
                reader.read(world.pending_place_reg) &&
                reader.read(world.build_queue_count) &&
                world.build_queue_count <= world.build_queue.size() &&
                reader.read_span(std::span<BuildQueueEntry>(world.build_queue.data(), world.build_queue_count)) &&
                reader.read(world.tile_def_count) &&
                world.tile_def_count <= world.tile_defs.size() &&
                reader.read_span(std::span<TileDef>(world.tile_defs.data(), world.tile_def_count)) &&
                reader.read(cfg.msg_delay) &&
                reader.read(world.world_id) &&
                reader.read(world.ai_tick_timer) &&
                reader.read(world.season_tick_timer) &&
                reader.read(world.sim_tick_count) &&
                reader.read(world.enemy_wave) &&
                reader.read(world.max_party_members) &&
                reader.read(world.econ_tick_timer) &&
                reader.read(cfg.victory_msg_delay) &&
                reader.read(world.game_day) &&
                reader.read(world.difficulty) &&
                reader.read(world.spawn_params[7]) &&
                reader.read(world.spawn_params[15]) &&
                reader.read(world.spawn_params[23]) &&
                reader.read(world.spawn_params[31]) &&
                reader.read_span(std::span<u8>(world.enemy_tier_defeated)) &&
                reader.read(world.growth_promotions) &&
                reader.read(world.enemies_defeated) &&
                reader.read_u8_as(world.victory_recorded) &&
                reader.read(world.paused) &&
                reader.read(world.common_fund) &&
                reader.read(cfg.hud_dirty) &&
                reader.read(world.cur_season) &&
                reader.read(world.season_day) &&
                reader.read(world.season_idx) &&
                reader.read(world.game_unsaved) &&
                reader.read_u8_as(world.monster_threat) &&
                reader.read(world.game_year) &&
                reader.read(world.world_seed) &&
                reader.read_u8_as(world.outpost_count) &&
                reader.read_span(std::span<u16>(world.outpost_objs)) &&
                reader.read(magic_buf) &&
                std::memcmp(magic_buf, kSaveMagic, sizeof(kSaveMagic)) == 0) {

                engine_.events().on_message(MsgTarget::Screen, "Load complete.");
                world.game_in_progress = 1U;
                engine_.battle_sim().reset_world_sim();
                post_load_fixup();
                world.map.bump_terrain_generation();
                return 1U;
            }
        }
    }

load_fail:
    if (reader.valid()) {
        world.reset_session();
    }
    if (world.loading_flag == 0U) {
        engine_.events().on_message(MsgTarget::Screen, "Load Error");
    }
    return 0U;
}

/* Deserializes complete game state from an open file descriptor. */
u8 SaveSerializer::load_from_fd(int fd)
{
    BinaryReader reader(engine_.fs(), fd);
    return load_impl(reader);
}

/* Deserializes complete game state from an in-memory buffer. */
u8 SaveSerializer::load_from_buffer(const u8 *data, size_t len)
{
    BinaryReader reader(data, len);
    return load_impl(reader);
}

/* Opens `<sav_dir>save.%03d` and loads game state. */
u8 SaveSerializer::load_slot(u8 slot)
{
    int fd = engine_.fs().open_read(engine_.fmt_temp("%ssave.%03d",
                                                     engine_.config().sav_dir.data(),
                                                     static_cast<int>(slot)));
    auto close_fd = make_scope_exit([this, &fd]() noexcept {
        if (fd >= 0) {
            engine_.fs().close(fd);
            fd = -1;
        }
    });
    return load_from_fd(fd);
}

/* Serializes complete game state to an already-open file descriptor (51,574 bytes). */
u8 SaveSerializer::write_to_fd(int fd)
{
    const WorldState &world = engine_.world();
    const EngineConfig &cfg = engine_.config();

    BinaryWriter writer(engine_.fs(), fd);
    if (!writer.valid()) {
        return 0U;
    }

    if (writer.write(kSaveMagic) &&
        writer.write_span(world.map.raw_objs_span()) &&
        writer.write_span(world.map.raw_flags_span()) &&
        writer.write_span(world.map.raw_elev_span()) &&
        writer.write(world.map_seed_y) &&
        writer.write(world.map_seed_x) &&
        writer.write(world.unit_count) &&
        writer.write_span(std::span<const Unit>(world.units.data(), world.unit_count)) &&
        writer.write(world.tile_order_count) &&
        writer.write_span(std::span<const TileOrderRec>(world.tile_orders.data(), world.tile_order_count)) &&
        writer.write(world.region_count)) {

        for (i16 i = 0; i < static_cast<i16>(world.region_count); i++) {
            if (!writer.write(*world.regions[static_cast<size_t>(i)])) {
                return 0U;
            }
        }

        if (writer.write(world.lord_roll_seed) &&
            writer.write(world.player_party_count) &&
            writer.write(world.pending_place_reg) &&
            writer.write(world.build_queue_count) &&
            writer.write_span(std::span<const BuildQueueEntry>(world.build_queue.data(), world.build_queue_count)) &&
            writer.write(world.tile_def_count) &&
            writer.write_span(std::span<const TileDef>(world.tile_defs.data(), world.tile_def_count)) &&
            writer.write(cfg.msg_delay) &&
            writer.write(world.world_id) &&
            writer.write(world.ai_tick_timer) &&
            writer.write(world.season_tick_timer) &&
            writer.write(world.sim_tick_count) &&
            writer.write(world.enemy_wave) &&
            writer.write(world.max_party_members) &&
            writer.write(world.econ_tick_timer) &&
            writer.write(cfg.victory_msg_delay) &&
            writer.write(world.game_day) &&
            writer.write(world.difficulty) &&
            writer.write(world.spawn_params[7]) &&
            writer.write(world.spawn_params[15]) &&
            writer.write(world.spawn_params[23]) &&
            writer.write(world.spawn_params[31]) &&
            writer.write_span(std::span<const u8>(world.enemy_tier_defeated)) &&
            writer.write(world.growth_promotions) &&
            writer.write(world.enemies_defeated) &&
            writer.write_as_u8(world.victory_recorded) &&
            writer.write(world.paused) &&
            writer.write(world.common_fund) &&
            writer.write(cfg.hud_dirty) &&
            writer.write(world.cur_season) &&
            writer.write(world.season_day) &&
            writer.write(world.season_idx) &&
            writer.write(world.game_unsaved) &&
            writer.write_as_u8(world.monster_threat) &&
            writer.write(world.game_year) &&
            writer.write(world.world_seed) &&
            writer.write_as_u8(world.outpost_count) &&
            writer.write_span(std::span<const u16>(world.outpost_objs)) &&
            writer.write(kSaveMagic)) {
            return 1U;
        }
    }
    return 0U;
}

/* Serializes complete game state to `<sav_dir>save.%03d`. */
u8 SaveSerializer::write_slot(u8 slot)
{
    const EngineConfig &cfg = engine_.config();

    engine_.events().on_message(MsgTarget::Screen, "Saving...");
    engine_.events().on_audio_stop();
    int fd = engine_.fs().open_write(engine_.fmt_temp("%ssave.%03d",
                                                      cfg.sav_dir.data(),
                                                      static_cast<int>(slot)));

    if (fd >= 0) {
        u8 ok = 0U;
        {
            auto close_fd = make_scope_exit([this, &fd]() noexcept {
                if (fd >= 0) {
                    engine_.fs().close(fd);
                    fd = -1;
                }
            });
            ok = write_to_fd(fd);
        }
        if (ok != 0U) {
            engine_.events().on_message(MsgTarget::Screen, "Save complete.");
            return 1U;
        }
        (void)engine_.fs().remove(engine_.fmt_temp("%ssave.%03d",
                                                   cfg.sav_dir.data(),
                                                   static_cast<int>(slot)));
    }

    engine_.events().on_message(MsgTarget::Screen, "Save Error");
    return 0U;
}

/* Deletes `<sav_dir>save.%03d`. */
void SaveSerializer::delete_slot(u8 slot)
{
    engine_.events().on_message(MsgTarget::Screen, "Deleting...");
    (void)engine_.fs().remove(engine_.fmt_temp("%ssave.%03d",
                                               engine_.config().sav_dir.data(),
                                               static_cast<int>(slot)));
    engine_.events().on_message(MsgTarget::Screen, "Delete complete.");
}

} // namespace stronghold
