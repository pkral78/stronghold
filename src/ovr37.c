/*
 * OVR_37: Castle promotion, victory condition checks, seasonal palette unpacker
 *         & seasonal time/repair transitions.
 */
#include <string.h>
#include "strong.h"
#include "globals.h"

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

/* Return 1 if no enemy stronghold/region remains active, else 0 */
u8 ovr37_all_enemies_defeated(void)
{
    i16 i;
    u8 *reg;

    for (i = 0; i < (i16)g_temp_alloc_count; i++) {
        reg = (u8 *)g_temp_allocs[i];
        if (reg[0x3D] != 0 && reg[0x3F] != 0) {
            return 0;
        }
    }
    return 1;
}

/* Promote player's castle rank (1..9) and check victory condition */
u8 ovr37_promote_castle(u8 is_growth)
{
    char title_buf[80];
    char name_buf[80];
    u8 *reg;
    u8 won;
    u8 reg_idx;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFFU) {
        return 0;
    }

    reg = (u8 *)g_temp_allocs[reg_idx];
    if (reg[0x86] >= 9) {
        return 0;
    }

    reg[0x86]++;
    strcpy(title_buf, g_castle_titles[reg[0x86]][reg[0x34]]);
    title_buf[strlen(title_buf) - 1] = '\0';

    if ((u8)g_state_6a88 == 0 &&
        ((g_world_flag_9210 > 1 &&
          ((u8 *)g_temp_allocs[reg_idx])[0x33] == 2 &&
          ovr37_all_enemies_defeated()) ||
         (((u8 *)g_temp_allocs[reg_idx])[0x86] > 8 &&
          (((u8 *)g_temp_allocs[reg_idx])[0x33] == 0 ||
           (((u8 *)g_temp_allocs[reg_idx])[0x33] == 1 &&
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
        ovr33_draw_card_bg();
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

/* Trigger castle promotion when an enemy region is defeated */
u8 ovr37_on_enemy_defeated(u8 region_idx)
{
    u8 *reg;
    u8 slot;

    reg = (u8 *)g_temp_allocs[region_idx];
    if (reg[0x3F] == 0) {
        return 0;
    }

    slot = ovr30_get_enemy_slot(g_unit_defs[reg[0x3E]].extra[0x27]);
    if (slot < 2) {
        if (g_world_arr_92cd[slot] != 0) {
            return 0;
        }
        g_world_arr_92cd[slot] = 1;
    }

    return ovr37_promote_castle(0);
}

/* Count player-controlled functional buildings into g_world_state_92ca */
void ovr37_count_player_buildings(void)
{
    u16 i;
    i16 mx, j;
    u16 flags;
    u8 *td;
    u8 owner;
    u16 bldg_flags;

    g_world_state_92ca = 0;
    for (i = 0xF8U; i < g_tile_def_count; i++) {
        td = g_tile_defs + (u32)i * 9U;
        owner = td[2];
        bldg_flags = read_u16_le(&g_bldg_defs[td[0]].props[5]);
        if ((bldg_flags & 0x60U) == 0 && owner != 0xFFU &&
            ((u8 *)g_temp_allocs[owner])[0x3F] == 0) {
            i16 ty = read_i16_le(td + 6);
            mx = ovr24_tile_to_map_x(read_i16_le(td + 4));
            flags = 0;
            for (j = 0; j < 4; j++) {
                flags |= g_map_flags[(i32)ty * 0x94 + (mx + j) - 2] & 0x3000U;
            }
            if (flags == 0x1000U) {
                g_world_state_92ca++;
            }
        }
    }
}

/* Evaluate building count & popularity thresholds for castle promotion */
void ovr37_check_castle_growth(void)
{
    u8 reg_idx;

    ovr37_count_player_buildings();
    reg_idx = ovr21_find_player_region();
    if (reg_idx != 0xFFU && ((u8 *)g_temp_allocs[reg_idx])[0x86] < 9) {
        if ((u16)ovr37_needed_popularity() <= ovr21_get_popularity()) {
            if (ovr37_needed_buildings() <= g_world_state_92ca) {
                if (ovr37_promote_castle(1)) {
                    g_world_state_92cc++;
                }
            }
        }
    }
}

/* Required building count for next castle rank */
u16 ovr37_needed_buildings(void)
{
    u8 reg_idx;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFFU) {
        return 0;
    }
    if (((u8 *)g_temp_allocs[reg_idx])[0x86] < 9) {
        return (u16)((u16)g_world_state_92cc * 50U + 50U);
    }
    return g_world_state_92ca;
}

/* Required popularity percentage for next castle rank */
u8 ovr37_needed_popularity(void)
{
    u8 reg_idx;
    u8 *reg;
    u8 lvl;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFFU) {
        return 100;
    }
    reg = (u8 *)g_temp_allocs[reg_idx];
    lvl = reg[0x86];
    if (lvl < 9) {
        if (g_difficulty == 1) {
            if (lvl < 5) {
                return (u8)(lvl * 2 + 53);
            }
            return (u8)(lvl + 57);
        }
        if (g_difficulty == 2) {
            return (u8)(lvl * 2 + 53);
        }
        return (u8)(lvl * 3 + 52);
    }
    return 100;
}

/* Composite base 768-byte palette with seasonal sky & terrain tints */
DatEntry *ovr37_unpack_palette(void *src, u8 *pal_out)
{
    static const u8 tints[3][45] = {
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
    static const u8 col_a[3] = { 34, 36, 63 };
    static const u8 col_b[3] = { 41, 44, 63 };
    static const u8 col_c[3] = { 63,  0,  0 };
    DatEntry *pal_entry;
    u8 i;
    void *season_pal;

    memmove(pal_out, src, 0x300);
    pal_entry = g_season_pals[(u16)g_season_idx + (u16)g_cur_season];
    season_pal = ovr17_load_res(pal_entry);
    memmove(pal_out + 0x1E0, season_pal, 0x90);
    memmove(pal_out + 0x2D0, tints[g_cur_season], 0x2D);
    if (!g_suppress_msgs) {
        memmove(pal_out + 0x2AC, col_a, 3);
        memmove(pal_out + 0x2AF, col_a, 3);
        memmove(pal_out + 0x2B2, col_b, 3);
        memmove(pal_out + 0x2B5, col_b, 3);
        memmove(pal_out + 0x2BE, col_c, 3);
    }
    for (i = 0; i < 0x2DU; i++) {
        pal_out[0x2D0 + i] = (u8)(pal_out[0x2D0 + i] >> 2);
    }
    return pal_entry;
}

/* Advance season counter, cross-fade palette & trigger seasonal repairs */
void ovr37_advance_season(void)
{
    static const char *const season_names[3] = { "spring", "fall", "winter" };
    u8 pal[768];
    char msg_buf[80];
    void *raw_pal;
    u8 season_4;
    u8 new_season;

    new_season = g_cur_season;
    g_world_state_92c8++;

    if (g_force_season_flag != 0 && g_cur_season == 0 && g_world_state_92c8 < 15U) {
        g_world_state_92c8 = 15;
        g_force_season_flag = 0;
    }

    if (g_cur_season == 0) {
        if (g_force_season_flag != 0 || g_world_state_92c8 > 29U) {
            new_season = 1;
            g_world_state_92c8 = 0;
        }
    } else if (g_force_season_flag != 0 || g_world_state_92c8 > 14U) {
        new_season = (u8)(g_cur_season + 1U);
        g_world_state_92c8 = 0;
    }

    if (new_season > 2U) {
        new_season = 0;
    }

    if (g_cur_season != new_season || (new_season == 0 && g_world_state_92c8 == 15U)) {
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

        if (new_season == 0 && g_world_state_92c8 == 15U) {
            ovr02_show_msg_modal("The season has changed to summer.", g_screen_fb);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "The season has changed to %s.", season_names[new_season]),
                g_screen_fb);
        }

        raw_pal = ovr17_load_res(g_pal_entry);
        ovr37_unpack_palette(raw_pal, pal);
        ovr40_fade_in(pal);
        g_force_season_flag = 0;

        if (new_season == 0 && g_world_state_92c8 == 15U) {
            season_4 = 1;
        } else if (new_season == 0) {
            season_4 = 0;
        } else {
            season_4 = (u8)(new_season + 1U);
        }

        ovr37_repair_buildings(season_4);

        if ((u8)g_world_state_91e6 < 100U) {
            switch (g_difficulty) {
            case 1:
                if (season_4 == 0) {
                    g_world_state_91e6++;
                }
                break;
            case 3:
                g_world_state_91e6++;
                break;
            default:
                if (season_4 & 1U) {
                    g_world_state_91e6++;
                }
                break;
            }
        }
    }
}

/* Return 1 if all 4 map corners of tile_idx belong to region_idx's side */
u8 ovr37_tile_owned_by(i16 tile_idx, u8 region_idx)
{
    i16 mx, ty, j;
    u16 flags;
    u16 want;
    u8 *td = g_tile_defs + (u32)(u16)tile_idx * 9U;

    mx = ovr24_tile_to_map_x(read_i16_le(td + 4));
    ty = read_i16_le(td + 6);
    flags = 0;
    for (j = 0; j < 4; j++) {
        flags |= g_map_flags[(i32)ty * 0x94 + (mx + j) - 2] & 0x3000U;
    }
    want = (u16)(0x1000U << ((u8 *)g_temp_allocs[region_idx])[0x3F]);
    return (flags == want) ? 1 : 0;
}

/* Repair damaged buildings in eligible regions at season change */
void ovr37_repair_buildings(u8 season_4)
{
    static const u8 thresh[4] = { 1, 3, 2, 4 };
    char msg_buf[120];
    u8 reg_idx;
    u16 i;
    i16 repaired;

    repaired = 0;
    for (reg_idx = 0; reg_idx < g_temp_alloc_count; reg_idx++) {
        if (((u8 *)g_temp_allocs[reg_idx])[0xA5] >= thresh[season_4]) {
            for (i = 0xF8U; i < g_tile_def_count; i++) {
                u8 *td = g_tile_defs + (u32)i * 9U;
                if (td[2] == reg_idx &&
                    td[1] < 8 &&
                    ovr37_tile_owned_by((i16)i, reg_idx)) {
                    td[1] = 8;
                    repaired++;
                }
            }
        }
    }

    if (repaired > 0) {
        ovr02_wait_ticks(36UL);
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%d building%s repaired.", (int)repaired, ovr41_plural_s(repaired)),
            g_screen_fb);
    }
}
