/*
 * save_load.cpp: Headless binary SAVE.000-SAVE.999 serializer/deserializer.
 *                Preserves 100% byte-exact v1.0 51,574-byte binary compatibility.
 */
#include <cstring>
#include <memory>

#include "sim.hpp"

namespace stronghold {

namespace {

constexpr char s_save_magic[40] = "0.21.  Stronghold Save.\x1A               ";

struct SaveReader {
    GameEngine *engine = nullptr;
    int         fd     = -1;
    const u8   *buf    = nullptr;
    size_t      len    = 0U;
    size_t      pos    = 0U;
    bool        is_mem = false;

    bool valid() const noexcept
    {
        return is_mem ? (buf != nullptr) : (fd >= 0);
    }

    u8 read_exact(void *dst, u16 n)
    {
        if (n == 0U) {
            return 1U;
        }
        if (is_mem) {
            if (buf == nullptr || pos + static_cast<size_t>(n) > len) {
                return 0U;
            }
            std::memcpy(dst, buf + pos, static_cast<size_t>(n));
            pos += static_cast<size_t>(n);
            return 1U;
        }
        return save_read_exact(*engine, fd, dst, n);
    }

    u8 read_u8_to_u16(u16 *dst)
    {
        u8 tmp = 0U;
        if (!read_exact(&tmp, 1U)) {
            return 0U;
        }
        *dst = static_cast<u16>(tmp);
        return 1U;
    }
};

u8 write_u16_as_u8(GameEngine &engine, int fd, u16 val)
{
    u8 tmp = static_cast<u8>(val);
    return save_write_exact(engine, fd, &tmp, 1U);
}

u8 save_load_impl(GameEngine &engine, SaveReader &reader)
{
    WorldState &world   = engine.world_mut();
    BattleScene &battle = engine.battle_mut();
    EngineConfig &cfg   = engine.config_mut();
    char magic_buf[40];
    u8 temp_alloc_count = 0;

    engine.events().on_audio_stop();
    engine.events().on_message(MsgTarget::Screen, "Loading...");

    if (reader.valid()) {
        world.game_in_progress = 0;
        battle.view_ents_synced = 0;
        world_reset_session(engine);

        if (reader.read_exact(magic_buf, 0x28) &&
            std::memcmp(magic_buf, s_save_magic, 0x28) == 0 &&
            reader.read_exact(world.map_objs.data(), 0x4560U) &&
            reader.read_exact(world.map_flags.data(), 0x4560U) &&
            reader.read_exact(world.map_elev.data(), 0x22B0U) &&
            reader.read_exact(&world.map_seed_y, 2) &&
            reader.read_exact(&world.map_seed_x, 2) &&
            reader.read_exact(&world.unit_count, 2) &&
            world.unit_count <= world.units.size() &&
            reader.read_exact(world.units.data(), static_cast<u16>(world.unit_count * sizeof(Unit))) &&
            reader.read_exact(&world.tile_order_count, 2) &&
            world.tile_order_count <= world.tile_orders.size() &&
            reader.read_exact(world.tile_orders.data(), static_cast<u16>(world.tile_order_count * sizeof(TileOrderRec))) &&
            reader.read_exact(&temp_alloc_count, 1) &&
            temp_alloc_count <= static_cast<u8>(world.regions.size())) {

            for (i16 i = 0; i < static_cast<i16>(temp_alloc_count); i++) {
                world.regions[i] = std::make_unique<Region>();
                world.region_count = static_cast<u8>(i + 1);
                if (!reader.read_exact(world.regions[i].get(), static_cast<u16>(sizeof(Region)))) {
                    goto load_fail;
                }
            }

            if (reader.read_exact(&world.lord_roll_seed, 4) &&
                reader.read_exact(&world.player_party_count, 1) &&
                reader.read_exact(&world.pending_place_reg, 1) &&
                reader.read_exact(&world.build_queue_count, 2) &&
                world.build_queue_count <= world.build_queue.size() &&
                reader.read_exact(world.build_queue.data(), static_cast<u16>(world.build_queue_count * sizeof(BuildQueueEntry))) &&
                reader.read_exact(&world.tile_def_count, 2) &&
                world.tile_def_count <= world.tile_defs.size() &&
                reader.read_exact(world.tile_defs.data(), static_cast<u16>(world.tile_def_count * sizeof(TileDef))) &&
                reader.read_exact(&cfg.msg_delay, 1) &&
                reader.read_exact(&world.world_id, 1) &&
                reader.read_exact(&world.ai_tick_timer, 1) &&
                reader.read_exact(&world.season_tick_timer, 1) &&
                reader.read_exact(&world.sim_tick_count, 4) &&
                reader.read_exact(&world.enemy_wave, 1) &&
                reader.read_exact(&world.max_party_members, 1) &&
                reader.read_exact(&world.econ_tick_timer, 1) &&
                reader.read_exact(&cfg.victory_msg_delay, 1) &&
                reader.read_exact(&world.game_day, 2) &&
                reader.read_exact(&world.difficulty, 1) &&
                reader.read_exact(&world.spawn_params[7], 1) &&
                reader.read_exact(&world.spawn_params[15], 1) &&
                reader.read_exact(&world.spawn_params[23], 1) &&
                reader.read_exact(&world.spawn_params[31], 1) &&
                reader.read_exact(world.enemy_tier_defeated.data(), 2) &&
                reader.read_exact(&world.growth_promotions, 1) &&
                reader.read_exact(&world.enemies_defeated, 2) &&
                reader.read_u8_to_u16(&world.victory_recorded) &&
                reader.read_exact(&world.paused, 1) &&
                reader.read_exact(&world.common_fund, 4) &&
                reader.read_exact(&cfg.hud_dirty, 1) &&
                reader.read_exact(&world.cur_season, 1) &&
                reader.read_exact(&world.season_day, 2) &&
                reader.read_exact(&world.season_idx, 1) &&
                reader.read_exact(&world.game_unsaved, 1) &&
                reader.read_u8_to_u16(&world.monster_threat) &&
                reader.read_exact(&world.game_year, 2) &&
                reader.read_exact(&world.world_seed, 4) &&
                reader.read_u8_to_u16(&world.outpost_count) &&
                reader.read_exact(world.outpost_objs.data(), 10) &&
                reader.read_exact(magic_buf, 0x28) &&
                std::memcmp(magic_buf, s_save_magic, 0x28) == 0) {

                engine.events().on_message(MsgTarget::Screen, "Load complete.");
                world.game_in_progress = 1;
                offscreen_reset_world_sim(engine);
                save_post_load_fixup(engine);
                return 1;
            }
        }
    }

load_fail:
    if (reader.valid()) {
        world.reset_session();
    }
    if (!world.loading_flag) {
        engine.events().on_message(MsgTarget::Screen, "Load Error");
    }
    return 0;
}

} // namespace

/* Reads `len` bytes from fd; returns 1 on full read, 0 else. */
u8 save_read_exact(GameEngine &engine, int fd, void *buf, u16 len)
{
    if (len == 0) {
        return 1;
    }
    if (engine.fs().read(fd, buf, static_cast<u32>(len)) == static_cast<i32>(len)) {
        return 1;
    }
    return 0;
}

/* Validates loaded units, reconnects walls, recounts units, resets kingdom
 * party mapping, and notifies observers via on_world_loaded(). */
void save_post_load_fixup(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    i16 bad_count = 0;

    for (u16 i = 0; i < world.unit_count; i++) {
        Unit *unit = &world.units[i];
        if (unit->count > 100) {
            unit->count = 15;
            bad_count++;
        }
    }
    if (bad_count != 0) {
        engine.fatal_error(0x4D);
    }

    for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
        TileDef *td = &world.tile_defs[i];
        if ((kBldgDefs[td->bldg_id].wall_flags & 3) != 0) {
            i16 tx = td->x;
            i16 ty = td->y;
            build_update_wall_tile(engine, tx, ty);
            build_update_wall_tile(engine, static_cast<i16>(tx - 1), ty);
            build_update_wall_tile(engine, tx, static_cast<i16>(ty + 1));
        }
    }

    sim_recount_units(engine);
    victory_count_player_buildings(engine);
    kingdom_reset_ui(engine);
    engine.events().on_world_loaded();
    world.events_dirty = 0;
}

/* Deserializes complete game state from an open file descriptor. */
u8 save_load_from_fd(GameEngine &engine, int fd)
{
    SaveReader reader{};
    reader.engine = &engine;
    reader.fd     = fd;
    reader.is_mem = false;
    return save_load_impl(engine, reader);
}

/* Deserializes complete game state from an in-memory buffer. */
u8 save_load_from_buffer(GameEngine &engine, const u8 *data, size_t len)
{
    SaveReader reader{};
    reader.engine = &engine;
    reader.buf    = data;
    reader.len    = len;
    reader.pos    = 0U;
    reader.is_mem = true;
    return save_load_impl(engine, reader);
}

/* Opens `<sav_dir>save.%03d` and loads game state. */
u8 save_load_slot(GameEngine &engine, u8 slot)
{
    int fd = engine.fs().open_read(engine.fmt_temp("%ssave.%03d",
                                                   engine.config().sav_dir.data(),
                                                   static_cast<int>(slot)));
    u8 ok = save_load_from_fd(engine, fd);
    if (fd >= 0) {
        engine.fs().close(fd);
    }
    return ok;
}

/* Writes `len` bytes to fd; returns 1 on full write, 0 else. */
u8 save_write_exact(GameEngine &engine, int fd, const void *buf, u16 len)
{
    if (len == 0) {
        return 1;
    }
    if (engine.fs().write(fd, buf, static_cast<u32>(len)) == static_cast<i32>(len)) {
        return 1;
    }
    return 0;
}

/* Serializes complete game state to an already-open file descriptor (51,574 bytes). */
u8 save_write_to_fd(GameEngine &engine, int fd)
{
    const WorldState &world = engine.world();
    const EngineConfig &cfg = engine.config();

    if (fd < 0) {
        return 0;
    }

    if (save_write_exact(engine, fd, s_save_magic, 0x28) &&
        save_write_exact(engine, fd, world.map_objs.data(), 0x4560U) &&
        save_write_exact(engine, fd, world.map_flags.data(), 0x4560U) &&
        save_write_exact(engine, fd, world.map_elev.data(), 0x22B0U) &&
        save_write_exact(engine, fd, &world.map_seed_y, 2) &&
        save_write_exact(engine, fd, &world.map_seed_x, 2) &&
        save_write_exact(engine, fd, &world.unit_count, 2) &&
        save_write_exact(engine, fd, world.units.data(), static_cast<u16>(world.unit_count * sizeof(Unit))) &&
        save_write_exact(engine, fd, &world.tile_order_count, 2) &&
        save_write_exact(engine, fd, world.tile_orders.data(), static_cast<u16>(world.tile_order_count * sizeof(TileOrderRec))) &&
        save_write_exact(engine, fd, &world.region_count, 1)) {

        for (i16 i = 0; i < static_cast<i16>(world.region_count); i++) {
            if (!save_write_exact(engine, fd, world.regions[i].get(), static_cast<u16>(sizeof(Region)))) {
                return 0;
            }
        }

        if (save_write_exact(engine, fd, &world.lord_roll_seed, 4) &&
            save_write_exact(engine, fd, &world.player_party_count, 1) &&
            save_write_exact(engine, fd, &world.pending_place_reg, 1) &&
            save_write_exact(engine, fd, &world.build_queue_count, 2) &&
            save_write_exact(engine, fd, world.build_queue.data(), static_cast<u16>(world.build_queue_count * sizeof(BuildQueueEntry))) &&
            save_write_exact(engine, fd, &world.tile_def_count, 2) &&
            save_write_exact(engine, fd, world.tile_defs.data(), static_cast<u16>(world.tile_def_count * sizeof(TileDef))) &&
            save_write_exact(engine, fd, &cfg.msg_delay, 1) &&
            save_write_exact(engine, fd, &world.world_id, 1) &&
            save_write_exact(engine, fd, &world.ai_tick_timer, 1) &&
            save_write_exact(engine, fd, &world.season_tick_timer, 1) &&
            save_write_exact(engine, fd, &world.sim_tick_count, 4) &&
            save_write_exact(engine, fd, &world.enemy_wave, 1) &&
            save_write_exact(engine, fd, &world.max_party_members, 1) &&
            save_write_exact(engine, fd, &world.econ_tick_timer, 1) &&
            save_write_exact(engine, fd, &cfg.victory_msg_delay, 1) &&
            save_write_exact(engine, fd, &world.game_day, 2) &&
            save_write_exact(engine, fd, &world.difficulty, 1) &&
            save_write_exact(engine, fd, &world.spawn_params[7], 1) &&
            save_write_exact(engine, fd, &world.spawn_params[15], 1) &&
            save_write_exact(engine, fd, &world.spawn_params[23], 1) &&
            save_write_exact(engine, fd, &world.spawn_params[31], 1) &&
            save_write_exact(engine, fd, world.enemy_tier_defeated.data(), 2) &&
            save_write_exact(engine, fd, &world.growth_promotions, 1) &&
            save_write_exact(engine, fd, &world.enemies_defeated, 2) &&
            write_u16_as_u8(engine, fd, world.victory_recorded) &&
            save_write_exact(engine, fd, &world.paused, 1) &&
            save_write_exact(engine, fd, &world.common_fund, 4) &&
            save_write_exact(engine, fd, &cfg.hud_dirty, 1) &&
            save_write_exact(engine, fd, &world.cur_season, 1) &&
            save_write_exact(engine, fd, &world.season_day, 2) &&
            save_write_exact(engine, fd, &world.season_idx, 1) &&
            save_write_exact(engine, fd, &world.game_unsaved, 1) &&
            write_u16_as_u8(engine, fd, world.monster_threat) &&
            save_write_exact(engine, fd, &world.game_year, 2) &&
            save_write_exact(engine, fd, &world.world_seed, 4) &&
            write_u16_as_u8(engine, fd, world.outpost_count) &&
            save_write_exact(engine, fd, world.outpost_objs.data(), 10) &&
            save_write_exact(engine, fd, s_save_magic, 0x28)) {
            return 1;
        }
    }
    return 0;
}

/* Serializes complete game state to `<sav_dir>save.%03d`. */
u8 save_write_slot(GameEngine &engine, u8 slot)
{
    const EngineConfig &cfg = engine.config();

    engine.events().on_message(MsgTarget::Screen, "Saving...");
    engine.events().on_audio_stop();
    int fd = engine.fs().open_write(engine.fmt_temp("%ssave.%03d",
                                                    cfg.sav_dir.data(),
                                                    static_cast<int>(slot)));

    if (fd >= 0) {
        u8 ok = save_write_to_fd(engine, fd);
        engine.fs().close(fd);
        if (ok != 0U) {
            engine.events().on_message(MsgTarget::Screen, "Save complete.");
            return 1;
        }
        (void)engine.fs().remove(engine.fmt_temp("%ssave.%03d",
                                                 cfg.sav_dir.data(),
                                                 static_cast<int>(slot)));
    }

    engine.events().on_message(MsgTarget::Screen, "Save Error");
    return 0;
}

/* Deletes `<sav_dir>save.%03d`. */
void save_delete_slot(GameEngine &engine, u8 slot)
{
    engine.events().on_message(MsgTarget::Screen, "Deleting...");
    (void)engine.fs().remove(engine.fmt_temp("%ssave.%03d",
                                             engine.config().sav_dir.data(),
                                             static_cast<int>(slot)));
    engine.events().on_message(MsgTarget::Screen, "Delete complete.");
}

} // namespace stronghold
