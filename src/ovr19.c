/*
 * OVR_19: Save/Load game serialization, demo world loader, and save deletion.
 * Original overlay 19 (seg 0x48c8, 3,947 bytes, 8 functions).
 */
#include <stdio.h>
#include <string.h>
#include <io.h>
#include "strong.h"
#include "globals.h"

static char far *s_save_magic = "0.21.  Stronghold Save.\x1A               ";

/* ------------------------------------------------------------------ *
 * 0000: ovr19_read_exact  (thunk 04)                                 *
 * Reads `len` bytes from DOS fd `fd`; returns 1 on full read, 0 else.*
 * ------------------------------------------------------------------ */
byte far ovr19_read_exact(int fd, void far *buf, word len)
{
    if (len == 0) {
        return 1;
    }
    if ((word)_read(fd, buf, len) == len) {
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ *
 * 0035: ovr19_post_load_fixup  (thunk 05)                            *
 * Validates loaded units, reconnects walls, recounts units, reloads  *
 * seasonal palette, and resets kingdom UI.                           *
 * ------------------------------------------------------------------ */
void far ovr19_post_load_fixup(void)
{
    byte pal[768];
    void far *pal_res;
    word i;
    int bad_count;
    byte far *unit;
    byte far *td;
    int tx;
    int ty;

    bad_count = 0;
    for (i = 0; i < g_unit_count; i++) {
        unit = (byte far *)g_units + i * 0x37;
        if (unit[0x0E] > 100) {
            unit[0x0E] = 15;
            bad_count++;
        }
    }
    if (bad_count != 0) {
        fatal_error(0x4D);
    }

    for (i = 0xF8; i < g_tile_def_count; i++) {
        td = g_tile_defs + i * 9;
        if ((g_bldg_defs[td[0]].props[2] & 3) != 0) {
            tx = *(int far *)(td + 4);
            ty = *(int far *)(td + 6);
            ovr23_update_wall_tile(tx, ty);
            ovr23_update_wall_tile(tx - 1, ty);
            ovr23_update_wall_tile(tx, ty + 1);
        }
    }

    ovr14_recount_units();
    ovr37_count_player_buildings();
    pal_res = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(pal_res, pal);
    ovr00_set_palette(pal);
    ovr21_reset_kingdom_ui();
    *(byte far *)&g_world_state_91e2 = 0;
}

/* ------------------------------------------------------------------ *
 * 01da: ovr19_load_from_fd  (thunk 06)                               *
 * Deserializes complete game state from an open file descriptor.     *
 * ------------------------------------------------------------------ */
byte far ovr19_load_from_fd(int fd)
{
    char magic_buf[40];
    int i;

    ovr11_stop_all();
    ovr02_show_msg("Loading...", VGA_SEG);

    if (fd >= 0) {
        g_game_in_progress = 0;
        g_world_flag_9096 = 0;
        ovr09_reset_session();

        if (ovr19_read_exact(fd, magic_buf, 0x28) &&
            strcmp(magic_buf, s_save_magic) == 0 &&
            ovr19_read_exact(fd, g_map_objs, 0x4560U) &&
            ovr19_read_exact(fd, g_map_flags, 0x4560U) &&
            ovr19_read_exact(fd, g_map_elev, 0x22B0U) &&
            ovr19_read_exact(fd, (void far *)&g_map_seed_y, 2) &&
            ovr19_read_exact(fd, (void far *)&g_map_seed_x, 2) &&
            ovr19_read_exact(fd, (void far *)&g_unit_count, 2) &&
            ovr19_read_exact(fd, g_units, (word)(g_unit_count * 0x37)) &&
            ovr19_read_exact(fd, (void far *)&g_seg11_count, 2) &&
            ovr19_read_exact(fd, g_seg11_items, (word)(g_seg11_count * 0x13)) &&
            ovr19_read_exact(fd, (void far *)&g_temp_alloc_count, 1)) {

            for (i = 0; i < (int)g_temp_alloc_count; i++) {
                g_temp_allocs[i] = ovr17_alloc(0xAEUL);
                if (!ovr19_read_exact(fd, g_temp_allocs[i], 0xAE)) {
                    goto load_fail;
                }
            }

            if (ovr19_read_exact(fd, (void far *)&g_state_4a12, 4) &&
                ovr19_read_exact(fd, (void far *)&g_world_flag_90e5, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_flag_90e4, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_flag_91df, 2) &&
                ovr19_read_exact(fd, g_build_queue, (word)(g_world_flag_91df * 0x12)) &&
                ovr19_read_exact(fd, (void far *)&g_tile_def_count, 2) &&
                ovr19_read_exact(fd, g_tile_defs, (word)(g_tile_def_count * 9)) &&
                ovr19_read_exact(fd, (void far *)&g_msg_delay, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_id, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_906f, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_906e, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_9069, 4) &&
                ovr19_read_exact(fd, (void far *)&g_world_flag_9210, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_flag_90e3, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_906d, 1) &&
                ovr19_read_exact(fd, (void far *)&g_msg_flag_2f4, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_9067, 2) &&
                ovr19_read_exact(fd, (void far *)&g_difficulty, 1) &&
                ovr19_read_exact(fd, (void far *)&g_anim_counts[7], 1) &&
                ovr19_read_exact(fd, (void far *)&g_anim_counts[15], 1) &&
                ovr19_read_exact(fd, (void far *)&g_anim_counts[23], 1) &&
                ovr19_read_exact(fd, (void far *)&g_anim_counts[31], 1) &&
                ovr19_read_exact(fd, (void far *)g_world_arr_92cd, 2) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_92cc, 1) &&
                ovr19_read_exact(fd, (void far *)&g_state_6a86, 2) &&
                ovr19_read_exact(fd, (void far *)&g_state_6a88, 1) &&
                ovr19_read_exact(fd, (void far *)&g_paused, 1) &&
                ovr19_read_exact(fd, (void far *)&g_state_8991, 4) &&
                ovr19_read_exact(fd, (void far *)&g_hud_dirty, 1) &&
                ovr19_read_exact(fd, (void far *)&g_cur_season, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_92c8, 2) &&
                ovr19_read_exact(fd, (void far *)&g_season_idx, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_flag_909b, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_91e6, 1) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_91e4, 2) &&
                ovr19_read_exact(fd, (void far *)&g_world_seed, 4) &&
                ovr19_read_exact(fd, (void far *)&g_world_state_92c6, 1) &&
                ovr19_read_exact(fd, (void far *)g_world_arr_92bc, 10) &&
                ovr19_read_exact(fd, magic_buf, 0x28) &&
                strcmp(magic_buf, s_save_magic) == 0) {

                ovr02_show_msg("Load complete.", VGA_SEG);
                g_game_in_progress = 1;
                ovr24_reset_world_sim();
                ovr19_post_load_fixup();
                return 1;
            }
        }
    }

load_fail:
    if (!g_loading_flag) {
        ovr02_show_msg("Load Error", VGA_SEG);
    }
    return 0;
}

/* ------------------------------------------------------------------ *
 * 081e: ovr19_load_save  (thunk 00)                                  *
 * Opens `<g_sav_dir>save.%03d` and loads game state.                 *
 * ------------------------------------------------------------------ */
byte far ovr19_load_save(byte slot)
{
    int fd;
    byte ok;

    fd = ovr17_dos_open(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    ok = ovr19_load_from_fd(fd);
    _close(fd);
    return ok;
}

/* ------------------------------------------------------------------ *
 * 0863: ovr19_load_demo_world  (thunk 03)                            *
 * Loads the built-in "First City" tutorial save from STRONG.DAT.     *
 * ------------------------------------------------------------------ */
byte far ovr19_load_demo_world(void)
{
    int fd;
    byte ok;

    if (g_file_handles[0] >= 0) {
        fd = g_file_handles[0];
    } else {
        fd = ovr17_dos_open(g_file_names[0]);
    }
    lseek(fd, g_demo_save_entry->offset, 0);
    ok = ovr19_load_from_fd(fd);
    if (g_file_handles[0] < 0) {
        _close(fd);
    }
    return ok;
}

/* ------------------------------------------------------------------ *
 * 08da: ovr19_write_exact  (thunk 07)                                *
 * Writes `len` bytes to DOS fd `fd`; returns 1 on full write, 0 else.*
 * ------------------------------------------------------------------ */
byte far ovr19_write_exact(int fd, void far *buf, word len)
{
    if (len == 0) {
        return 1;
    }
    if ((word)_write(fd, buf, len) == len) {
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ *
 * 090f: ovr19_auto_save  (thunk 01)                                  *
 * Serializes complete game state to `<g_sav_dir>save.%03d`.          *
 * ------------------------------------------------------------------ */
byte far ovr19_auto_save(byte slot)
{
    int fd;
    int i;

    ovr02_show_msg("Saving...", VGA_SEG);
    ovr11_stop_all();
    fd = ovr17_dos_creat(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));

    if (fd >= 0) {
        if (ovr19_write_exact(fd, s_save_magic, 0x28) &&
            ovr19_write_exact(fd, g_map_objs, 0x4560U) &&
            ovr19_write_exact(fd, g_map_flags, 0x4560U) &&
            ovr19_write_exact(fd, g_map_elev, 0x22B0U) &&
            ovr19_write_exact(fd, (void far *)&g_map_seed_y, 2) &&
            ovr19_write_exact(fd, (void far *)&g_map_seed_x, 2) &&
            ovr19_write_exact(fd, (void far *)&g_unit_count, 2) &&
            ovr19_write_exact(fd, g_units, (word)(g_unit_count * 0x37)) &&
            ovr19_write_exact(fd, (void far *)&g_seg11_count, 2) &&
            ovr19_write_exact(fd, g_seg11_items, (word)(g_seg11_count * 0x13)) &&
            ovr19_write_exact(fd, (void far *)&g_temp_alloc_count, 1)) {

            for (i = 0; i < (int)g_temp_alloc_count; i++) {
                if (!ovr19_write_exact(fd, g_temp_allocs[i], 0xAE)) {
                    goto save_fail;
                }
            }

            if (ovr19_write_exact(fd, (void far *)&g_state_4a12, 4) &&
                ovr19_write_exact(fd, (void far *)&g_world_flag_90e5, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_flag_90e4, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_flag_91df, 2) &&
                ovr19_write_exact(fd, g_build_queue, (word)(g_world_flag_91df * 0x12)) &&
                ovr19_write_exact(fd, (void far *)&g_tile_def_count, 2) &&
                ovr19_write_exact(fd, g_tile_defs, (word)(g_tile_def_count * 9)) &&
                ovr19_write_exact(fd, (void far *)&g_msg_delay, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_id, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_906f, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_906e, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_9069, 4) &&
                ovr19_write_exact(fd, (void far *)&g_world_flag_9210, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_flag_90e3, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_906d, 1) &&
                ovr19_write_exact(fd, (void far *)&g_msg_flag_2f4, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_9067, 2) &&
                ovr19_write_exact(fd, (void far *)&g_difficulty, 1) &&
                ovr19_write_exact(fd, (void far *)&g_anim_counts[7], 1) &&
                ovr19_write_exact(fd, (void far *)&g_anim_counts[15], 1) &&
                ovr19_write_exact(fd, (void far *)&g_anim_counts[23], 1) &&
                ovr19_write_exact(fd, (void far *)&g_anim_counts[31], 1) &&
                ovr19_write_exact(fd, (void far *)g_world_arr_92cd, 2) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_92cc, 1) &&
                ovr19_write_exact(fd, (void far *)&g_state_6a86, 2) &&
                ovr19_write_exact(fd, (void far *)&g_state_6a88, 1) &&
                ovr19_write_exact(fd, (void far *)&g_paused, 1) &&
                ovr19_write_exact(fd, (void far *)&g_state_8991, 4) &&
                ovr19_write_exact(fd, (void far *)&g_hud_dirty, 1) &&
                ovr19_write_exact(fd, (void far *)&g_cur_season, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_92c8, 2) &&
                ovr19_write_exact(fd, (void far *)&g_season_idx, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_flag_909b, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_91e6, 1) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_91e4, 2) &&
                ovr19_write_exact(fd, (void far *)&g_world_seed, 4) &&
                ovr19_write_exact(fd, (void far *)&g_world_state_92c6, 1) &&
                ovr19_write_exact(fd, (void far *)g_world_arr_92bc, 10) &&
                ovr19_write_exact(fd, s_save_magic, 0x28)) {

                _close(fd);
                ovr02_show_msg("Save complete.", VGA_SEG);
                return 1;
            }
        }
save_fail:
        _close(fd);
        remove(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    }

    ovr02_show_msg("Save Error", VGA_SEG);
    return 0;
}

/* ------------------------------------------------------------------ *
 * 0f26: ovr19_delete_save  (thunk 02)                                *
 * Deletes `<g_sav_dir>save.%03d`.                                    *
 * ------------------------------------------------------------------ */
void far ovr19_delete_save(byte slot)
{
    ovr02_show_msg("Deleting...", VGA_SEG);
    remove(ovr17_fmt_temp("%ssave.%03d", g_sav_dir, (int)slot));
    ovr02_show_msg("Delete complete.", VGA_SEG);
}
