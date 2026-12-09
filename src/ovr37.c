/*
 * OVR_37: Castle promotion, victory condition checks, seasonal palette unpacker
 *         & seasonal time/repair transitions.
 * Original STRONG.EXE overlay 37 (seg[66], 2,919 bytes, 11 functions).
 */
#include <mem.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Return 1 if no enemy stronghold/region remains active, else 0 */
byte far ovr37_all_enemies_defeated(void)
{
    int i;
    byte far *reg;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        reg = (byte far *)g_temp_allocs[i];
        if (reg[0x3d] != 0 && reg[0x3f] != 0) {
            return 0;
        }
    }
    return 1;
}

/* 0x004d: Promote player's castle rank (1..9) and check victory condition */
byte far ovr37_promote_castle(byte is_growth)
{
    char title_buf[80];
    char name_buf[80];
    byte far *reg;
    byte won;
    byte reg_idx;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFF) {
        return 0;
    }

    reg = (byte far *)g_temp_allocs[reg_idx];
    if (reg[0x86] >= 9) {
        return 0;
    }

    reg[0x86]++;
    strcpy(title_buf, g_castle_titles[reg[0x86]][reg[0x34]]);
    title_buf[strlen(title_buf) - 1] = '\0';

    if ((byte)g_state_6a88 == 0 &&
        ((g_world_flag_9210 > 1 &&
          ((byte far *)g_temp_allocs[reg_idx])[0x33] == 2 &&
          ovr37_all_enemies_defeated()) ||
         (((byte far *)g_temp_allocs[reg_idx])[0x86] > 8 &&
          (((byte far *)g_temp_allocs[reg_idx])[0x33] == 0 ||
           (((byte far *)g_temp_allocs[reg_idx])[0x33] == 1 &&
            ovr37_all_enemies_defeated()))))) {
        won = 1;
    } else {
        won = 0;
    }

    if (won) {
        ovr40_show_promotion(2, ovr15_format_lord_name(name_buf, reg), title_buf, is_growth);
    } else {
        ovr40_show_promotion(0, ovr15_format_lord_name(name_buf, reg), title_buf, is_growth);
    }

    if (won) {
        ovr11_stop_all();
        g_midi_loop_track = 0x54;
        ovr11_play_music(0x54, 0);
        ovr38_enter_victory();
        ovr08_hide_cursor(&g_screen_rect);
        ovr33_victory_screen();
        ovr02_show_msg_vga("Your may continue playing, but your score will not be recorded.");
        ovr38_leave_victory();
        ovr28_redraw_world();
        ovr41_redraw_all();
        ovr08_show_cursor(&g_screen_rect);
        ovr11_stop_all();
        g_midi_loop_track = -1;
    }

    return 1;
}

/* 0x026a: Trigger castle promotion when an enemy region is defeated */
byte far ovr37_on_enemy_defeated(byte region_idx)
{
    byte far *reg;
    byte slot;

    reg = (byte far *)g_temp_allocs[region_idx];
    if (reg[0x3f] == 0) {
        return 0;
    }

    slot = ovr30_get_enemy_slot(g_unit_defs[reg[0x3e]].extra[0x27]);
    if (slot < 2) {
        if (g_world_arr_92cd[slot] != 0) {
            return 0;
        }
        g_world_arr_92cd[slot] = 1;
    }

    return ovr37_promote_castle(0);
}

/* 0x030a: Count player-controlled functional buildings into g_world_state_92ca */
void far ovr37_count_player_buildings(void)
{
    word i;
    int mx, j;
    word flags;
    byte far *td;
    byte owner;
    word bldg_flags;

    g_world_state_92ca = 0;
    for (i = 0xF8; i < g_tile_def_count; i++) {
        td = g_tile_defs + i * 9;
        owner = td[2];
        bldg_flags = *(word far *)(&g_bldg_defs[td[0]].props[5]);
        if ((bldg_flags & 0x60U) == 0 && owner != 0xFF &&
            ((byte far *)g_temp_allocs[owner])[0x3f] == 0) {
            mx = ovr24_tile_to_map_x(*(int far *)(td + 4));
            flags = 0;
            for (j = 0; j < 4; j++) {
                flags |= g_map_flags[*(int far *)(g_tile_defs + i * 9 + 6) * 0x94 + (mx + j) - 2] & 0x3000U;
            }
            if (flags == 0x1000U) {
                g_world_state_92ca++;
            }
        }
    }
}

/* 0x042b: Evaluate building count & popularity thresholds for castle promotion */
void far ovr37_check_castle_growth(void)
{
    byte reg_idx;

    ovr37_count_player_buildings();
    reg_idx = ovr21_find_player_region();
    if (reg_idx != 0xFF && ((byte far *)g_temp_allocs[reg_idx])[0x86] < 9) {
        if ((word)ovr37_needed_popularity() <= ovr21_get_popularity()) {
            if (ovr37_needed_buildings() <= g_world_state_92ca) {
                if (ovr37_promote_castle(1)) {
                    g_world_state_92cc++;
                }
            }
        }
    }
}

/* 0x048f: Required building count for next castle rank */
word far ovr37_needed_buildings(void)
{
    byte reg_idx;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFF) {
        return 0;
    }
    if (((byte far *)g_temp_allocs[reg_idx])[0x86] < 9) {
        return (word)g_world_state_92cc * 50U + 50U;
    }
    return g_world_state_92ca;
}

/* 0x04e5: Required popularity percentage for next castle rank */
byte far ovr37_needed_popularity(void)
{
    byte reg_idx;
    byte far *reg;
    byte lvl;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFF) {
        return 100;
    }
    reg = (byte far *)g_temp_allocs[reg_idx];
    lvl = reg[0x86];
    if (lvl < 9) {
        if ((byte)g_difficulty == 1) {
            if (lvl < 5) {
                return (byte)(lvl * 2 + 53);
            }
            return (byte)(lvl + 57);
        }
        if ((byte)g_difficulty == 2) {
            return (byte)(lvl * 2 + 53);
        }
        return (byte)(lvl * 3 + 52);
    }
    return 100;
}

/* 0x058d: Composite base 768-byte palette with seasonal sky & terrain tints */
DatEntry far * far ovr37_unpack_palette(void far *src, byte far *pal_out)
{
    byte tints[3][45] = {
        {
             67, 139,  39,  63, 127,  47,  67, 115,  55,  67, 103,  59,  67,  95,  63,
            223, 163, 111, 207, 155, 111, 195, 151, 107, 179, 147, 103, 167, 139, 103,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        },
        {
            163, 179, 111, 147, 167, 111, 135, 155, 111, 127, 143, 111, 119, 131, 111,
            223, 195, 171, 207, 179, 155, 195, 167, 143, 179, 155, 131, 167, 143, 119,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        },
        {
            223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
            223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        }
    };
    DatEntry far *pal_entry;
    byte i;
    byte col_a[3] = { 34, 36, 63 };
    byte col_b[3] = { 41, 44, 63 };
    byte col_c[3] = { 63,  0,  0 };
    void far *season_pal;

    memmove(pal_out, src, 0x300);
    pal_entry = g_season_pals[(word)g_season_idx + (word)g_cur_season];
    season_pal = ovr17_load_res(pal_entry);
    memmove(pal_out + 0x1e0, season_pal, 0x90);
    memmove(pal_out + 0x2d0, tints[g_cur_season], 0x2d);
    if (!g_suppress_msgs) {
        memmove(pal_out + 0x2ac, col_a, 3);
        memmove(pal_out + 0x2af, col_a, 3);
        memmove(pal_out + 0x2b2, col_b, 3);
        memmove(pal_out + 0x2b5, col_b, 3);
        memmove(pal_out + 0x2be, col_c, 3);
    }
    for (i = 0; i < 0x2d; i++) {
        pal_out[0x2d0 + i] = (byte)((int)pal_out[0x2d0 + i] >> 2);
    }
    return pal_entry;
}

/* 0x073e: Advance season counter, cross-fade palette & trigger seasonal repairs */
void far ovr37_advance_season(void)
{
    byte pal[768];
    char *season_names[3] = { "spring", "fall", "winter" };
    char msg_buf[80];
    byte old_season;
    void far *raw_pal;
    byte season_4;
    byte new_season;

    old_season = g_cur_season;
    new_season = g_cur_season;
    g_world_state_92c8++;

    if (g_force_season_flag != 0 && g_cur_season == 0 && g_world_state_92c8 < 15) {
        g_world_state_92c8 = 15;
        g_force_season_flag = 0;
    }

    if (g_cur_season == 0) {
        if (g_force_season_flag != 0 || g_world_state_92c8 > 29) {
            new_season = 1;
            g_world_state_92c8 = 0;
        }
    } else if (g_force_season_flag != 0 || g_world_state_92c8 > 14) {
        new_season = (byte)(g_cur_season + 1);
        g_world_state_92c8 = 0;
    }

    if (new_season > 2) {
        new_season = 0;
    }

    if (g_cur_season != new_season || (new_season == 0 && g_world_state_92c8 == 15)) {
        if (new_season == 0 && g_world_state_92c8 == 0) {
            g_world_state_91e4++;
        }

        raw_pal = ovr17_load_res(g_pal_entry);
        ovr37_unpack_palette(raw_pal, pal);
        ovr40_fade_out(pal);

        ovr08_hide_cursor(&g_screen_rect);
        g_cur_season = new_season;
        ovr41_draw_sky(0);
        ovr08_show_cursor(&g_screen_rect);

        if (new_season == 0 && g_world_state_92c8 == 15) {
            ovr02_show_msg_modal("The season has changed to summer.", 0xA000U);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "The season has changed to %s.", season_names[new_season]),
                0xA000U);
        }

        raw_pal = ovr17_load_res(g_pal_entry);
        ovr37_unpack_palette(raw_pal, pal);
        ovr40_fade_in(pal);
        g_force_season_flag = 0;

        if (new_season == 0 && g_world_state_92c8 == 15) {
            season_4 = 1;
        } else if (new_season == 0) {
            season_4 = 0;
        } else {
            season_4 = (byte)(new_season + 1);
        }

        ovr37_repair_buildings(season_4);

        if ((byte)g_world_state_91e6 < 100) {
            switch ((byte)g_difficulty) {
            case 1:
                if (season_4 == 0) {
                    (*(byte far *)&g_world_state_91e6)++;
                }
                break;
            case 3:
                (*(byte far *)&g_world_state_91e6)++;
                break;
            default:
                if (season_4 & 1) {
                    (*(byte far *)&g_world_state_91e6)++;
                }
                break;
            }
        }
    }
    (void)old_season;
}

/* 0x09b9: Return 1 if all 4 map corners of tile_idx belong to region_idx's side */
byte far ovr37_tile_owned_by(int tile_idx, byte region_idx)
{
    int mx, j;
    word flags;
    word want;

    mx = ovr24_tile_to_map_x(*(int far *)(g_tile_defs + tile_idx * 9 + 4));
    flags = 0;
    for (j = 0; j < 4; j++) {
        flags |= g_map_flags[*(int far *)(g_tile_defs + tile_idx * 9 + 6) * 0x94 + (mx + j) - 2] & 0x3000U;
    }
    want = (word)(0x1000U << ((byte far *)g_temp_allocs[region_idx])[0x3f]);
    return (flags == want) ? 1 : 0;
}

/* 0x0a5c: Repair damaged buildings in eligible regions at season change */
void far ovr37_repair_buildings(byte season_4)
{
    char msg_buf[120];
    byte reg_idx;
    byte thresh[4] = { 1, 3, 2, 4 };
    word i;
    int repaired;

    repaired = 0;
    for (reg_idx = 0; reg_idx < g_temp_alloc_count; reg_idx++) {
        if (((byte far *)g_temp_allocs[reg_idx])[0xa5] >= thresh[season_4]) {
            for (i = 0xF8; i < g_tile_def_count; i++) {
                if (g_tile_defs[i * 9 + 2] == reg_idx &&
                    g_tile_defs[i * 9 + 1] < 8 &&
                    ovr37_tile_owned_by((int)i, reg_idx)) {
                    g_tile_defs[i * 9 + 1] = 8;
                    repaired++;
                }
            }
        }
    }

    if (repaired > 0) {
        ovr02_wait_ticks(36UL);
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%d building%s repaired.", repaired, ovr41_plural_s(repaired)),
            0xA000U);
    }
}
