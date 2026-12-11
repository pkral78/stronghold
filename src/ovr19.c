/*
 * OVR_19: Save/Load game serialization, demo world loader, and save deletion.
 * Preserves 100% byte-exact v1.0 SAVE.000-SAVE.999 binary compatibility.
 */
#include <stdio.h>
#include <string.h>
#include "plat_fs.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

static char s_save_magic[40] = "0.21.  Stronghold Save.\x1A               ";

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

/* Reads `len` bytes from fd; returns 1 on full read, 0 else. */
u8 ovr19_read_exact(int fd, void *buf, u16 len)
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
    if (!ovr19_read_exact(fd, &tmp, 1)) {
        return 0;
    }
    *dst = (u16)tmp;
    return 1;
}

static u8 write_u16_as_u8(int fd, u16 val)
{
    u8 tmp = (u8)val;
    return ovr19_write_exact(fd, &tmp, 1);
}

/* Validates loaded units, reconnects walls, recounts units, reloads
 * seasonal palette, and resets kingdom UI. */
void ovr19_post_load_fixup(void)
{
    u8 pal[768];
    void *pal_res;
    u16 i;
    i16 bad_count;
    u8 *unit;
    u8 *td;
    i16 tx;
    i16 ty;

    bad_count = 0;
    for (i = 0; i < g_unit_count; i++) {
        unit = (u8 *)g_units + (u32)i * 0x37U;
        if (unit[0x0E] > 100) {
            unit[0x0E] = 15;
            bad_count++;
        }
    }
    if (bad_count != 0) {
        fatal_error(0x4D);
    }

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        td = g_tile_defs + (u32)i * 9U;
        if ((g_bldg_defs[td[0]].props[2] & 3) != 0) {
            tx = read_i16_le(td + 4);
            ty = read_i16_le(td + 6);
            ovr23_update_wall_tile(tx, ty);
            ovr23_update_wall_tile((i16)(tx - 1), ty);
            ovr23_update_wall_tile(tx, (i16)(ty + 1));
        }
    }

    ovr14_recount_units();
    ovr37_count_player_buildings();
    pal_res = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(pal_res, pal);
    plat_video_set_palette(pal);
    ovr21_reset_kingdom_ui();
    g_world_state_91e2 = 0;
}

/* Deserializes complete game state from an open file descriptor. */
u8 ovr19_load_from_fd(int fd)
{
    char magic_buf[40];
    u8 temp_alloc_count = 0;
    i16 i;

    ovr11_stop_all();
    ovr02_show_msg("Loading...", g_screen_fb);

    if (fd >= 0) {
        g_game_in_progress = 0;
        g_world_flag_9096 = 0;
        ovr09_reset_session();

        if (ovr19_read_exact(fd, magic_buf, 0x28) &&
            memcmp(magic_buf, s_save_magic, 0x28) == 0 &&
            ovr19_read_exact(fd, g_map_objs, 0x4560U) &&
            ovr19_read_exact(fd, g_map_flags, 0x4560U) &&
            ovr19_read_exact(fd, g_map_elev, 0x22B0U) &&
            ovr19_read_exact(fd, &g_map_seed_y, 2) &&
            ovr19_read_exact(fd, &g_map_seed_x, 2) &&
            ovr19_read_exact(fd, &g_unit_count, 2) &&
            ovr19_read_exact(fd, g_units, (u16)(g_unit_count * 0x37U)) &&
            ovr19_read_exact(fd, &g_seg11_count, 2) &&
            ovr19_read_exact(fd, g_seg11_items, (u16)(g_seg11_count * 0x13U)) &&
            ovr19_read_exact(fd, &temp_alloc_count, 1) &&
            temp_alloc_count <= (u8)(sizeof(g_temp_allocs) / sizeof(g_temp_allocs[0]))) {

            for (i = 0; i < (i16)temp_alloc_count; i++) {
                g_temp_allocs[i] = ovr17_alloc(0xAEUL);
                g_temp_alloc_count = (u8)(i + 1);
                if (!ovr19_read_exact(fd, g_temp_allocs[i], 0xAE)) {
                    goto load_fail;
                }
            }

            if (ovr19_read_exact(fd, &g_state_4a12, 4) &&
                ovr19_read_exact(fd, &g_world_flag_90e5, 1) &&
                ovr19_read_exact(fd, &g_world_flag_90e4, 1) &&
                ovr19_read_exact(fd, &g_world_flag_91df, 2) &&
                ovr19_read_exact(fd, g_build_queue, (u16)(g_world_flag_91df * 0x12U)) &&
                ovr19_read_exact(fd, &g_tile_def_count, 2) &&
                ovr19_read_exact(fd, g_tile_defs, (u16)(g_tile_def_count * 9U)) &&
                ovr19_read_exact(fd, &g_msg_delay, 1) &&
                ovr19_read_exact(fd, &g_world_id, 1) &&
                ovr19_read_exact(fd, &g_world_state_906f, 1) &&
                ovr19_read_exact(fd, &g_world_state_906e, 1) &&
                ovr19_read_exact(fd, &g_world_state_9069, 4) &&
                ovr19_read_exact(fd, &g_world_flag_9210, 1) &&
                ovr19_read_exact(fd, &g_world_flag_90e3, 1) &&
                ovr19_read_exact(fd, &g_world_state_906d, 1) &&
                ovr19_read_exact(fd, &g_msg_flag_2f4, 1) &&
                ovr19_read_exact(fd, &g_world_state_9067, 2) &&
                ovr19_read_exact(fd, &g_difficulty, 1) &&
                ovr19_read_exact(fd, &g_anim_counts[7], 1) &&
                ovr19_read_exact(fd, &g_anim_counts[15], 1) &&
                ovr19_read_exact(fd, &g_anim_counts[23], 1) &&
                ovr19_read_exact(fd, &g_anim_counts[31], 1) &&
                ovr19_read_exact(fd, g_world_arr_92cd, 2) &&
                ovr19_read_exact(fd, &g_world_state_92cc, 1) &&
                ovr19_read_exact(fd, &g_state_6a86, 2) &&
                read_u8_to_u16(fd, &g_state_6a88) &&
                ovr19_read_exact(fd, &g_paused, 1) &&
                ovr19_read_exact(fd, &g_state_8991, 4) &&
                ovr19_read_exact(fd, &g_hud_dirty, 1) &&
                ovr19_read_exact(fd, &g_cur_season, 1) &&
                ovr19_read_exact(fd, &g_world_state_92c8, 2) &&
                ovr19_read_exact(fd, &g_season_idx, 1) &&
                ovr19_read_exact(fd, &g_world_flag_909b, 1) &&
                read_u8_to_u16(fd, &g_world_state_91e6) &&
                ovr19_read_exact(fd, &g_world_state_91e4, 2) &&
                ovr19_read_exact(fd, &g_world_seed, 4) &&
                read_u8_to_u16(fd, &g_world_state_92c6) &&
                ovr19_read_exact(fd, g_world_arr_92bc, 10) &&
                ovr19_read_exact(fd, magic_buf, 0x28) &&
                memcmp(magic_buf, s_save_magic, 0x28) == 0) {

                ovr02_show_msg("Load complete.", g_screen_fb);
                g_game_in_progress = 1;
                ovr24_reset_world_sim();
                ovr19_post_load_fixup();
                return 1;
            }
        }
    }

load_fail:
    if (!g_loading_flag) {
        ovr02_show_msg("Load Error", g_screen_fb);
    }
    return 0;
}

/* Opens `<g_sav_dir>save.%03d` and loads game state. */
u8 ovr19_load_save(u8 slot)
{
    int fd;
    u8 ok;

    fd = plat_fs_open_read(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    ok = ovr19_load_from_fd(fd);
    if (fd >= 0) {
        plat_fs_close(fd);
    }
    return ok;
}

/* Loads the built-in "First City" tutorial save from STRONG.DAT. */
u8 ovr19_load_demo_world(void)
{
    int fd;
    u8 ok;

    fd = plat_fs_open_read(g_file_names[0]);
    if (fd < 0) {
        return 0;
    }
    if (plat_fs_seek(fd, (i32)g_demo_save_entry->offset, SEEK_SET) < 0) {
        plat_fs_close(fd);
        return 0;
    }
    ok = ovr19_load_from_fd(fd);
    plat_fs_close(fd);
    return ok;
}

/* Writes `len` bytes to fd; returns 1 on full write, 0 else. */
u8 ovr19_write_exact(int fd, void *buf, u16 len)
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
u8 ovr19_auto_save(u8 slot)
{
    int fd;
    i16 i;

    ovr02_show_msg("Saving...", g_screen_fb);
    ovr11_stop_all();
    fd = plat_fs_open_write(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));

    if (fd >= 0) {
        if (ovr19_write_exact(fd, s_save_magic, 0x28) &&
            ovr19_write_exact(fd, g_map_objs, 0x4560U) &&
            ovr19_write_exact(fd, g_map_flags, 0x4560U) &&
            ovr19_write_exact(fd, g_map_elev, 0x22B0U) &&
            ovr19_write_exact(fd, &g_map_seed_y, 2) &&
            ovr19_write_exact(fd, &g_map_seed_x, 2) &&
            ovr19_write_exact(fd, &g_unit_count, 2) &&
            ovr19_write_exact(fd, g_units, (u16)(g_unit_count * 0x37U)) &&
            ovr19_write_exact(fd, &g_seg11_count, 2) &&
            ovr19_write_exact(fd, g_seg11_items, (u16)(g_seg11_count * 0x13U)) &&
            ovr19_write_exact(fd, &g_temp_alloc_count, 1)) {

            for (i = 0; i < (i16)g_temp_alloc_count; i++) {
                if (!ovr19_write_exact(fd, g_temp_allocs[i], 0xAE)) {
                    goto save_fail;
                }
            }

            if (ovr19_write_exact(fd, &g_state_4a12, 4) &&
                ovr19_write_exact(fd, &g_world_flag_90e5, 1) &&
                ovr19_write_exact(fd, &g_world_flag_90e4, 1) &&
                ovr19_write_exact(fd, &g_world_flag_91df, 2) &&
                ovr19_write_exact(fd, g_build_queue, (u16)(g_world_flag_91df * 0x12U)) &&
                ovr19_write_exact(fd, &g_tile_def_count, 2) &&
                ovr19_write_exact(fd, g_tile_defs, (u16)(g_tile_def_count * 9U)) &&
                ovr19_write_exact(fd, &g_msg_delay, 1) &&
                ovr19_write_exact(fd, &g_world_id, 1) &&
                ovr19_write_exact(fd, &g_world_state_906f, 1) &&
                ovr19_write_exact(fd, &g_world_state_906e, 1) &&
                ovr19_write_exact(fd, &g_world_state_9069, 4) &&
                ovr19_write_exact(fd, &g_world_flag_9210, 1) &&
                ovr19_write_exact(fd, &g_world_flag_90e3, 1) &&
                ovr19_write_exact(fd, &g_world_state_906d, 1) &&
                ovr19_write_exact(fd, &g_msg_flag_2f4, 1) &&
                ovr19_write_exact(fd, &g_world_state_9067, 2) &&
                ovr19_write_exact(fd, &g_difficulty, 1) &&
                ovr19_write_exact(fd, &g_anim_counts[7], 1) &&
                ovr19_write_exact(fd, &g_anim_counts[15], 1) &&
                ovr19_write_exact(fd, &g_anim_counts[23], 1) &&
                ovr19_write_exact(fd, &g_anim_counts[31], 1) &&
                ovr19_write_exact(fd, g_world_arr_92cd, 2) &&
                ovr19_write_exact(fd, &g_world_state_92cc, 1) &&
                ovr19_write_exact(fd, &g_state_6a86, 2) &&
                write_u16_as_u8(fd, g_state_6a88) &&
                ovr19_write_exact(fd, &g_paused, 1) &&
                ovr19_write_exact(fd, &g_state_8991, 4) &&
                ovr19_write_exact(fd, &g_hud_dirty, 1) &&
                ovr19_write_exact(fd, &g_cur_season, 1) &&
                ovr19_write_exact(fd, &g_world_state_92c8, 2) &&
                ovr19_write_exact(fd, &g_season_idx, 1) &&
                ovr19_write_exact(fd, &g_world_flag_909b, 1) &&
                write_u16_as_u8(fd, g_world_state_91e6) &&
                ovr19_write_exact(fd, &g_world_state_91e4, 2) &&
                ovr19_write_exact(fd, &g_world_seed, 4) &&
                write_u16_as_u8(fd, g_world_state_92c6) &&
                ovr19_write_exact(fd, g_world_arr_92bc, 10) &&
                ovr19_write_exact(fd, s_save_magic, 0x28)) {

                plat_fs_close(fd);
                ovr02_show_msg("Save complete.", g_screen_fb);
                return 1;
            }
        }
save_fail:
        plat_fs_close(fd);
        (void)plat_fs_remove(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    }

    ovr02_show_msg("Save Error", g_screen_fb);
    return 0;
}

/* Deletes `<g_sav_dir>save.%03d`. */
void ovr19_delete_save(u8 slot)
{
    ovr02_show_msg("Deleting...", g_screen_fb);
    (void)plat_fs_remove(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    ovr02_show_msg("Delete complete.", g_screen_fb);
}
