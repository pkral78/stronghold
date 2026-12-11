/*
 * save_load.c: Save/load game serialization, demo world loader, and save deletion.
 *              Preserves 100% byte-exact v1.0 SAVE.000-SAVE.999 binary compatibility.
 */
#include <stdio.h>
#include <string.h>
#include "plat_fs.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

static constexpr char s_save_magic[40] = "0.21.  Stronghold Save.\x1A               ";

/* Reads `len` bytes from fd; returns 1 on full read, 0 else. */
u8 save_read_exact(GameApp &app, int fd, void *buf, u16 len)
{
    if (len == 0) {
        return 1;
    }
    if (app.plat.fs.read(fd, buf, (u32)len) == (i32)len) {
        return 1;
    }
    return 0;
}

static u8 read_u8_to_u16(GameApp &app, int fd, u16 *dst)
{
    u8 tmp = 0;
    if (!save_read_exact(app, fd, &tmp, 1)) {
        return 0;
    }
    *dst = (u16)tmp;
    return 1;
}

static u8 write_u16_as_u8(GameApp &app, int fd, u16 val)
{
    u8 tmp = (u8)val;
    return save_write_exact(app, fd, &tmp, 1);
}

/* Validates loaded units, reconnects walls, recounts units, reloads
 * seasonal palette, and resets kingdom UI. */
void save_post_load_fixup(GameApp &app)
{
    u8 pal[768];
    void *pal_res;
    u16 i;
    i16 bad_count;
    Unit *unit;
    TileDef *td;
    i16 tx;
    i16 ty;

    bad_count = 0;
    for (i = 0; i < app.world.unit_count; i++) {
        unit = &app.world.units[i];
        if (unit->count > 100) {
            unit->count = 15;
            bad_count++;
        }
    }
    if (bad_count != 0) {
        app.fatal_error(0x4D);
    }

    for (i = 0xF8U; i < app.world.tile_def_count; i++) {
        td = &app.world.tile_defs[i];
        if ((kBldgDefs[td->bldg_id].wall_flags & 3) != 0) {
            tx = td->x;
            ty = td->y;
            build_update_wall_tile(app, tx, ty);
            build_update_wall_tile(app, (i16)(tx - 1), ty);
            build_update_wall_tile(app, tx, (i16)(ty + 1));
        }
    }

    sim_recount_units(app);
    victory_count_player_buildings(app);
    pal_res = app.assets.load(app.assets.pal_entry);
    season_unpack_palette(app, pal_res, pal);
    app.plat.video.set_palette(pal);
    kingdom_reset_ui(app);
    app.world.events_dirty = 0;
}

/* Deserializes complete game state from an open file descriptor. */
u8 save_load_from_fd(GameApp &app, int fd)
{
    char magic_buf[40];
    u8 temp_alloc_count = 0;
    i16 i;

    app.stop_audio();
    msg_show(app, "Loading...", app.screen_fb());

    if (fd >= 0) {
        app.world.game_in_progress = 0;
        app.battle.view_ents_synced = 0;
        world_reset_session(app);

        if (save_read_exact(app, fd, magic_buf, 0x28) &&
            memcmp(magic_buf, s_save_magic, 0x28) == 0 &&
            save_read_exact(app, fd, app.world.map_objs.data(), 0x4560U) &&
            save_read_exact(app, fd, app.world.map_flags.data(), 0x4560U) &&
            save_read_exact(app, fd, app.world.map_elev.data(), 0x22B0U) &&
            save_read_exact(app, fd, &app.world.map_seed_y, 2) &&
            save_read_exact(app, fd, &app.world.map_seed_x, 2) &&
            save_read_exact(app, fd, &app.world.unit_count, 2) &&
            app.world.unit_count <= app.world.units.size() &&
            save_read_exact(app, fd, app.world.units.data(), (u16)(app.world.unit_count * sizeof(Unit))) &&
            save_read_exact(app, fd, &app.world.tile_order_count, 2) &&
            app.world.tile_order_count <= app.world.tile_orders.size() &&
            save_read_exact(app, fd, app.world.tile_orders.data(), (u16)(app.world.tile_order_count * sizeof(TileOrderRec))) &&
            save_read_exact(app, fd, &temp_alloc_count, 1) &&
            temp_alloc_count <= (u8)app.world.regions.size()) {

            for (i = 0; i < (i16)temp_alloc_count; i++) {
                app.world.regions[i] = std::make_unique<Region>();
                app.world.region_count = (u8)(i + 1);
                if (!save_read_exact(app, fd, app.world.regions[i].get(), (u16)sizeof(Region))) {
                    goto load_fail;
                }
            }

            if (save_read_exact(app, fd, &app.world.lord_roll_seed, 4) &&
                save_read_exact(app, fd, &app.world.player_party_count, 1) &&
                save_read_exact(app, fd, &app.world.pending_place_reg, 1) &&
                save_read_exact(app, fd, &app.world.build_queue_count, 2) &&
                app.world.build_queue_count <= app.world.build_queue.size() &&
                save_read_exact(app, fd, app.world.build_queue.data(), (u16)(app.world.build_queue_count * sizeof(BuildQueueEntry))) &&
                save_read_exact(app, fd, &app.world.tile_def_count, 2) &&
                app.world.tile_def_count <= app.world.tile_defs.size() &&
                save_read_exact(app, fd, app.world.tile_defs.data(), (u16)(app.world.tile_def_count * sizeof(TileDef))) &&
                save_read_exact(app, fd, &app.config.msg_delay, 1) &&
                save_read_exact(app, fd, &app.world.world_id, 1) &&
                save_read_exact(app, fd, &app.world.ai_tick_timer, 1) &&
                save_read_exact(app, fd, &app.world.season_tick_timer, 1) &&
                save_read_exact(app, fd, &app.world.sim_tick_count, 4) &&
                save_read_exact(app, fd, &app.world.enemy_wave, 1) &&
                save_read_exact(app, fd, &app.world.max_party_members, 1) &&
                save_read_exact(app, fd, &app.world.econ_tick_timer, 1) &&
                save_read_exact(app, fd, &app.config.victory_msg_delay, 1) &&
                save_read_exact(app, fd, &app.world.game_day, 2) &&
                save_read_exact(app, fd, &app.world.difficulty, 1) &&
                save_read_exact(app, fd, &app.world.spawn_params[7], 1) &&
                save_read_exact(app, fd, &app.world.spawn_params[15], 1) &&
                save_read_exact(app, fd, &app.world.spawn_params[23], 1) &&
                save_read_exact(app, fd, &app.world.spawn_params[31], 1) &&
                save_read_exact(app, fd, app.world.enemy_tier_defeated.data(), 2) &&
                save_read_exact(app, fd, &app.world.growth_promotions, 1) &&
                save_read_exact(app, fd, &app.world.enemies_defeated, 2) &&
                read_u8_to_u16(app, fd, &app.world.victory_recorded) &&
                save_read_exact(app, fd, &app.world.paused, 1) &&
                save_read_exact(app, fd, &app.world.common_fund, 4) &&
                save_read_exact(app, fd, &app.config.hud_dirty, 1) &&
                save_read_exact(app, fd, &app.world.cur_season, 1) &&
                save_read_exact(app, fd, &app.world.season_day, 2) &&
                save_read_exact(app, fd, &app.world.season_idx, 1) &&
                save_read_exact(app, fd, &app.world.game_unsaved, 1) &&
                read_u8_to_u16(app, fd, &app.world.monster_threat) &&
                save_read_exact(app, fd, &app.world.game_year, 2) &&
                save_read_exact(app, fd, &app.world.world_seed, 4) &&
                read_u8_to_u16(app, fd, &app.world.outpost_count) &&
                save_read_exact(app, fd, app.world.outpost_objs.data(), 10) &&
                save_read_exact(app, fd, magic_buf, 0x28) &&
                memcmp(magic_buf, s_save_magic, 0x28) == 0) {

                msg_show(app, "Load complete.", app.screen_fb());
                app.world.game_in_progress = 1;
                offscreen_reset_world_sim(app);
                save_post_load_fixup(app);
                return 1;
            }
        }
    }

load_fail:
    if (fd >= 0) {
        app.world.reset_session();
    }
    if (!app.world.loading_flag) {
        msg_show(app, "Load Error", app.screen_fb());
    }
    return 0;
}

/* Opens `<g_sav_dir>save.%03d` and loads game state. */
u8 save_load_slot(GameApp &app, u8 slot)
{
    int fd;
    u8 ok;

    fd = app.plat.fs.open_read(app.engine.fmt_temp("%ssave.%03d", app.config.sav_dir.data(), (int)slot));
    ok = save_load_from_fd(app, fd);
    if (fd >= 0) {
        app.plat.fs.close(fd);
    }
    return ok;
}

/* Loads the built-in "First City" tutorial save from STRONG.DAT. */
u8 save_load_demo_world(GameApp &app)
{
    int fd;
    u8 ok;

    fd = app.plat.fs.open_read(kFileNames[0]);
    if (fd < 0) {
        return 0;
    }
    if (app.plat.fs.seek(fd, (i32)app.assets.demo_save_entry->offset, SEEK_SET) < 0) {
        app.plat.fs.close(fd);
        return 0;
    }
    ok = save_load_from_fd(app, fd);
    app.plat.fs.close(fd);
    return ok;
}

/* Writes `len` bytes to fd; returns 1 on full write, 0 else. */
u8 save_write_exact(GameApp &app, int fd, const void *buf, u16 len)
{
    if (len == 0) {
        return 1;
    }
    if (app.plat.fs.write(fd, buf, (u32)len) == (i32)len) {
        return 1;
    }
    return 0;
}

/* Serializes complete game state to `<g_sav_dir>save.%03d`. */
u8 save_write_slot(GameApp &app, u8 slot)
{
    int fd;
    i16 i;

    msg_show(app, "Saving...", app.screen_fb());
    app.stop_audio();
    fd = app.plat.fs.open_write(app.engine.fmt_temp("%ssave.%03d", app.config.sav_dir.data(), (int)slot));

    if (fd >= 0) {
        if (save_write_exact(app, fd, s_save_magic, 0x28) &&
            save_write_exact(app, fd, app.world.map_objs.data(), 0x4560U) &&
            save_write_exact(app, fd, app.world.map_flags.data(), 0x4560U) &&
            save_write_exact(app, fd, app.world.map_elev.data(), 0x22B0U) &&
            save_write_exact(app, fd, &app.world.map_seed_y, 2) &&
            save_write_exact(app, fd, &app.world.map_seed_x, 2) &&
            save_write_exact(app, fd, &app.world.unit_count, 2) &&
            save_write_exact(app, fd, app.world.units.data(), (u16)(app.world.unit_count * sizeof(Unit))) &&
            save_write_exact(app, fd, &app.world.tile_order_count, 2) &&
            save_write_exact(app, fd, app.world.tile_orders.data(), (u16)(app.world.tile_order_count * sizeof(TileOrderRec))) &&
            save_write_exact(app, fd, &app.world.region_count, 1)) {

            for (i = 0; i < (i16)app.world.region_count; i++) {
                if (!save_write_exact(app, fd, app.world.regions[i].get(), (u16)sizeof(Region))) {
                    goto save_fail;
                }
            }

            if (save_write_exact(app, fd, &app.world.lord_roll_seed, 4) &&
                save_write_exact(app, fd, &app.world.player_party_count, 1) &&
                save_write_exact(app, fd, &app.world.pending_place_reg, 1) &&
                save_write_exact(app, fd, &app.world.build_queue_count, 2) &&
                save_write_exact(app, fd, app.world.build_queue.data(), (u16)(app.world.build_queue_count * sizeof(BuildQueueEntry))) &&
                save_write_exact(app, fd, &app.world.tile_def_count, 2) &&
                save_write_exact(app, fd, app.world.tile_defs.data(), (u16)(app.world.tile_def_count * sizeof(TileDef))) &&
                save_write_exact(app, fd, &app.config.msg_delay, 1) &&
                save_write_exact(app, fd, &app.world.world_id, 1) &&
                save_write_exact(app, fd, &app.world.ai_tick_timer, 1) &&
                save_write_exact(app, fd, &app.world.season_tick_timer, 1) &&
                save_write_exact(app, fd, &app.world.sim_tick_count, 4) &&
                save_write_exact(app, fd, &app.world.enemy_wave, 1) &&
                save_write_exact(app, fd, &app.world.max_party_members, 1) &&
                save_write_exact(app, fd, &app.world.econ_tick_timer, 1) &&
                save_write_exact(app, fd, &app.config.victory_msg_delay, 1) &&
                save_write_exact(app, fd, &app.world.game_day, 2) &&
                save_write_exact(app, fd, &app.world.difficulty, 1) &&
                save_write_exact(app, fd, &app.world.spawn_params[7], 1) &&
                save_write_exact(app, fd, &app.world.spawn_params[15], 1) &&
                save_write_exact(app, fd, &app.world.spawn_params[23], 1) &&
                save_write_exact(app, fd, &app.world.spawn_params[31], 1) &&
                save_write_exact(app, fd, app.world.enemy_tier_defeated.data(), 2) &&
                save_write_exact(app, fd, &app.world.growth_promotions, 1) &&
                save_write_exact(app, fd, &app.world.enemies_defeated, 2) &&
                write_u16_as_u8(app, fd, app.world.victory_recorded) &&
                save_write_exact(app, fd, &app.world.paused, 1) &&
                save_write_exact(app, fd, &app.world.common_fund, 4) &&
                save_write_exact(app, fd, &app.config.hud_dirty, 1) &&
                save_write_exact(app, fd, &app.world.cur_season, 1) &&
                save_write_exact(app, fd, &app.world.season_day, 2) &&
                save_write_exact(app, fd, &app.world.season_idx, 1) &&
                save_write_exact(app, fd, &app.world.game_unsaved, 1) &&
                write_u16_as_u8(app, fd, app.world.monster_threat) &&
                save_write_exact(app, fd, &app.world.game_year, 2) &&
                save_write_exact(app, fd, &app.world.world_seed, 4) &&
                write_u16_as_u8(app, fd, app.world.outpost_count) &&
                save_write_exact(app, fd, app.world.outpost_objs.data(), 10) &&
                save_write_exact(app, fd, s_save_magic, 0x28)) {

                app.plat.fs.close(fd);
                msg_show(app, "Save complete.", app.screen_fb());
                return 1;
            }
        }
save_fail:
        app.plat.fs.close(fd);
        (void)app.plat.fs.remove(app.engine.fmt_temp("%ssave.%03d", app.config.sav_dir.data(), (int)slot));
    }

    msg_show(app, "Save Error", app.screen_fb());
    return 0;
}

/* Deletes `<g_sav_dir>save.%03d`. */
void save_delete_slot(GameApp &app, u8 slot)
{
    msg_show(app, "Deleting...", app.screen_fb());
    (void)app.plat.fs.remove(app.engine.fmt_temp("%ssave.%03d", app.config.sav_dir.data(), (int)slot));
    msg_show(app, "Delete complete.", app.screen_fb());
}

} // namespace stronghold
