/*
 * save_load.c: Save/load game serialization, demo world loader, and save deletion.
 *              Preserves 100% byte-exact v1.0 SAVE.000-SAVE.999 binary compatibility.
 */
#include <stdio.h>
#include <string.h>
#include "plat_fs.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

static char s_save_magic[40] = "0.21.  Stronghold Save.\x1A               ";

/* Reads `len` bytes from fd; returns 1 on full read, 0 else. */
u8 save_read_exact(int fd, void *buf, u16 len)
{
    if (len == 0) {
        return 1;
    }
    if (plat_fs_read(fd, buf, (u32)len) == (i32)len) {
        return 1;
    }
    return 0;
}

static u8 read_u8_to_u16(int fd, u16 *dst)
{
    u8 tmp = 0;
    if (!save_read_exact(fd, &tmp, 1)) {
        return 0;
    }
    *dst = (u16)tmp;
    return 1;
}

static u8 write_u16_as_u8(int fd, u16 val)
{
    u8 tmp = (u8)val;
    return save_write_exact(fd, &tmp, 1);
}

/* Validates loaded units, reconnects walls, recounts units, reloads
 * seasonal palette, and resets kingdom UI. */
void save_post_load_fixup(void)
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
    for (i = 0; i < g_unit_count; i++) {
        unit = &g_units[i];
        if (unit->count > 100) {
            unit->count = 15;
            bad_count++;
        }
    }
    if (bad_count != 0) {
        fatal_error(0x4D);
    }

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        td = &g_tile_defs[i];
        if ((g_bldg_defs[td->bldg_id].wall_flags & 3) != 0) {
            tx = td->x;
            ty = td->y;
            build_update_wall_tile(tx, ty);
            build_update_wall_tile((i16)(tx - 1), ty);
            build_update_wall_tile(tx, (i16)(ty + 1));
        }
    }

    sim_recount_units();
    victory_count_player_buildings();
    pal_res = res_load(engine_ctx().assets.pal_entry);
    season_unpack_palette(pal_res, pal);
    plat_video_set_palette(pal);
    kingdom_reset_ui();
    g_events_dirty = 0;
}

/* Deserializes complete game state from an open file descriptor. */
u8 save_load_from_fd(int fd)
{
    char magic_buf[40];
    u8 temp_alloc_count = 0;
    i16 i;

    audio_stop_all();
    msg_show("Loading...", g_screen_fb);

    if (fd >= 0) {
        g_game_in_progress = 0;
        g_view_ents_synced = 0;
        world_reset_session();

        if (save_read_exact(fd, magic_buf, 0x28) &&
            memcmp(magic_buf, s_save_magic, 0x28) == 0 &&
            save_read_exact(fd, g_map_objs, 0x4560U) &&
            save_read_exact(fd, g_map_flags, 0x4560U) &&
            save_read_exact(fd, g_map_elev, 0x22B0U) &&
            save_read_exact(fd, &g_map_seed_y, 2) &&
            save_read_exact(fd, &g_map_seed_x, 2) &&
            save_read_exact(fd, &g_unit_count, 2) &&
            save_read_exact(fd, g_units, (u16)(g_unit_count * sizeof(Unit))) &&
            save_read_exact(fd, &g_tile_order_count, 2) &&
            save_read_exact(fd, g_tile_orders, (u16)(g_tile_order_count * sizeof(TileOrderRec))) &&
            save_read_exact(fd, &temp_alloc_count, 1) &&
            temp_alloc_count <= (u8)(sizeof(g_regions) / sizeof(g_regions[0]))) {

            for (i = 0; i < (i16)temp_alloc_count; i++) {
                g_regions[i] = (Region *)res_alloc((u32)sizeof(Region));
                g_region_count = (u8)(i + 1);
                if (!save_read_exact(fd, g_regions[i], (u16)sizeof(Region))) {
                    goto load_fail;
                }
            }

            if (save_read_exact(fd, &g_lord_roll_seed, 4) &&
                save_read_exact(fd, &g_player_party_count, 1) &&
                save_read_exact(fd, &g_pending_place_reg, 1) &&
                save_read_exact(fd, &g_build_queue_count, 2) &&
                save_read_exact(fd, g_build_queue, (u16)(g_build_queue_count * sizeof(BuildQueueEntry))) &&
                save_read_exact(fd, &g_tile_def_count, 2) &&
                save_read_exact(fd, g_tile_defs, (u16)(g_tile_def_count * sizeof(TileDef))) &&
                save_read_exact(fd, &g_msg_delay, 1) &&
                save_read_exact(fd, &g_world_id, 1) &&
                save_read_exact(fd, &g_ai_tick_timer, 1) &&
                save_read_exact(fd, &g_season_tick_timer, 1) &&
                save_read_exact(fd, &g_sim_tick_count, 4) &&
                save_read_exact(fd, &g_enemy_wave, 1) &&
                save_read_exact(fd, &g_max_party_members, 1) &&
                save_read_exact(fd, &g_econ_tick_timer, 1) &&
                save_read_exact(fd, &g_victory_msg_delay, 1) &&
                save_read_exact(fd, &g_game_day, 2) &&
                save_read_exact(fd, &g_difficulty, 1) &&
                save_read_exact(fd, &engine_ctx().assets.anim_counts[7], 1) &&
                save_read_exact(fd, &engine_ctx().assets.anim_counts[15], 1) &&
                save_read_exact(fd, &engine_ctx().assets.anim_counts[23], 1) &&
                save_read_exact(fd, &engine_ctx().assets.anim_counts[31], 1) &&
                save_read_exact(fd, g_enemy_tier_defeated, 2) &&
                save_read_exact(fd, &g_growth_promotions, 1) &&
                save_read_exact(fd, &g_enemies_defeated, 2) &&
                read_u8_to_u16(fd, &g_victory_recorded) &&
                save_read_exact(fd, &g_paused, 1) &&
                save_read_exact(fd, &g_common_fund, 4) &&
                save_read_exact(fd, &g_hud_dirty, 1) &&
                save_read_exact(fd, &g_cur_season, 1) &&
                save_read_exact(fd, &g_season_day, 2) &&
                save_read_exact(fd, &g_season_idx, 1) &&
                save_read_exact(fd, &g_game_unsaved, 1) &&
                read_u8_to_u16(fd, &g_monster_threat) &&
                save_read_exact(fd, &g_game_year, 2) &&
                save_read_exact(fd, &g_world_seed, 4) &&
                read_u8_to_u16(fd, &g_outpost_count) &&
                save_read_exact(fd, g_outpost_objs, 10) &&
                save_read_exact(fd, magic_buf, 0x28) &&
                memcmp(magic_buf, s_save_magic, 0x28) == 0) {

                msg_show("Load complete.", g_screen_fb);
                g_game_in_progress = 1;
                offscreen_reset_world_sim();
                save_post_load_fixup();
                return 1;
            }
        }
    }

load_fail:
    if (!g_loading_flag) {
        msg_show("Load Error", g_screen_fb);
    }
    return 0;
}

/* Opens `<g_sav_dir>save.%03d` and loads game state. */
u8 save_load_slot(u8 slot)
{
    int fd;
    u8 ok;

    fd = plat_fs_open_read(res_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    ok = save_load_from_fd(fd);
    if (fd >= 0) {
        plat_fs_close(fd);
    }
    return ok;
}

/* Loads the built-in "First City" tutorial save from STRONG.DAT. */
u8 save_load_demo_world(void)
{
    int fd;
    u8 ok;

    fd = plat_fs_open_read(g_file_names[0]);
    if (fd < 0) {
        return 0;
    }
    if (plat_fs_seek(fd, (i32)engine_ctx().assets.demo_save_entry->offset, SEEK_SET) < 0) {
        plat_fs_close(fd);
        return 0;
    }
    ok = save_load_from_fd(fd);
    plat_fs_close(fd);
    return ok;
}

/* Writes `len` bytes to fd; returns 1 on full write, 0 else. */
u8 save_write_exact(int fd, void *buf, u16 len)
{
    if (len == 0) {
        return 1;
    }
    if (plat_fs_write(fd, buf, (u32)len) == (i32)len) {
        return 1;
    }
    return 0;
}

/* Serializes complete game state to `<g_sav_dir>save.%03d`. */
u8 save_write_slot(u8 slot)
{
    int fd;
    i16 i;

    msg_show("Saving...", g_screen_fb);
    audio_stop_all();
    fd = plat_fs_open_write(res_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));

    if (fd >= 0) {
        if (save_write_exact(fd, s_save_magic, 0x28) &&
            save_write_exact(fd, g_map_objs, 0x4560U) &&
            save_write_exact(fd, g_map_flags, 0x4560U) &&
            save_write_exact(fd, g_map_elev, 0x22B0U) &&
            save_write_exact(fd, &g_map_seed_y, 2) &&
            save_write_exact(fd, &g_map_seed_x, 2) &&
            save_write_exact(fd, &g_unit_count, 2) &&
            save_write_exact(fd, g_units, (u16)(g_unit_count * sizeof(Unit))) &&
            save_write_exact(fd, &g_tile_order_count, 2) &&
            save_write_exact(fd, g_tile_orders, (u16)(g_tile_order_count * sizeof(TileOrderRec))) &&
            save_write_exact(fd, &g_region_count, 1)) {

            for (i = 0; i < (i16)g_region_count; i++) {
                if (!save_write_exact(fd, g_regions[i], (u16)sizeof(Region))) {
                    goto save_fail;
                }
            }

            if (save_write_exact(fd, &g_lord_roll_seed, 4) &&
                save_write_exact(fd, &g_player_party_count, 1) &&
                save_write_exact(fd, &g_pending_place_reg, 1) &&
                save_write_exact(fd, &g_build_queue_count, 2) &&
                save_write_exact(fd, g_build_queue, (u16)(g_build_queue_count * sizeof(BuildQueueEntry))) &&
                save_write_exact(fd, &g_tile_def_count, 2) &&
                save_write_exact(fd, g_tile_defs, (u16)(g_tile_def_count * sizeof(TileDef))) &&
                save_write_exact(fd, &g_msg_delay, 1) &&
                save_write_exact(fd, &g_world_id, 1) &&
                save_write_exact(fd, &g_ai_tick_timer, 1) &&
                save_write_exact(fd, &g_season_tick_timer, 1) &&
                save_write_exact(fd, &g_sim_tick_count, 4) &&
                save_write_exact(fd, &g_enemy_wave, 1) &&
                save_write_exact(fd, &g_max_party_members, 1) &&
                save_write_exact(fd, &g_econ_tick_timer, 1) &&
                save_write_exact(fd, &g_victory_msg_delay, 1) &&
                save_write_exact(fd, &g_game_day, 2) &&
                save_write_exact(fd, &g_difficulty, 1) &&
                save_write_exact(fd, &engine_ctx().assets.anim_counts[7], 1) &&
                save_write_exact(fd, &engine_ctx().assets.anim_counts[15], 1) &&
                save_write_exact(fd, &engine_ctx().assets.anim_counts[23], 1) &&
                save_write_exact(fd, &engine_ctx().assets.anim_counts[31], 1) &&
                save_write_exact(fd, g_enemy_tier_defeated, 2) &&
                save_write_exact(fd, &g_growth_promotions, 1) &&
                save_write_exact(fd, &g_enemies_defeated, 2) &&
                write_u16_as_u8(fd, g_victory_recorded) &&
                save_write_exact(fd, &g_paused, 1) &&
                save_write_exact(fd, &g_common_fund, 4) &&
                save_write_exact(fd, &g_hud_dirty, 1) &&
                save_write_exact(fd, &g_cur_season, 1) &&
                save_write_exact(fd, &g_season_day, 2) &&
                save_write_exact(fd, &g_season_idx, 1) &&
                save_write_exact(fd, &g_game_unsaved, 1) &&
                write_u16_as_u8(fd, g_monster_threat) &&
                save_write_exact(fd, &g_game_year, 2) &&
                save_write_exact(fd, &g_world_seed, 4) &&
                write_u16_as_u8(fd, g_outpost_count) &&
                save_write_exact(fd, g_outpost_objs, 10) &&
                save_write_exact(fd, s_save_magic, 0x28)) {

                plat_fs_close(fd);
                msg_show("Save complete.", g_screen_fb);
                return 1;
            }
        }
save_fail:
        plat_fs_close(fd);
        (void)plat_fs_remove(res_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    }

    msg_show("Save Error", g_screen_fb);
    return 0;
}

/* Deletes `<g_sav_dir>save.%03d`. */
void save_delete_slot(u8 slot)
{
    msg_show("Deleting...", g_screen_fb);
    (void)plat_fs_remove(res_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    msg_show("Delete complete.", g_screen_fb);
}

} // namespace stronghold
