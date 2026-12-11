/*
 * seasons_victory.c: Castle promotion, victory condition checks, seasonal palette
 *                    unpacker & seasonal time/repair transitions.
 */
#include <string.h>
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Return 1 if no enemy stronghold/region remains active, else 0 */
u8 victory_all_enemies_defeated(void)
{
    i16 i;
    Region *reg;

    for (i = 0; i < (i16)engine_ctx().world.region_count; i++) {
        reg = engine_ctx().world.regions[i].get();
        if (reg->is_active != 0 && reg->side != 0) {
            return 0;
        }
    }
    return 1;
}

/* Promote player's castle rank (1..9) and check victory condition */
u8 victory_promote_castle(u8 is_growth)
{
    char title_buf[80];
    char name_buf[80];
    Region *reg;
    u8 won;
    u8 reg_idx;

    reg_idx = kingdom_find_player_region();
    if (reg_idx == 0xFFU) {
        return 0;
    }

    reg = engine_ctx().world.regions[reg_idx].get();
    if (reg->castle_rank >= 9) {
        return 0;
    }

    reg->castle_rank++;
    strcpy(title_buf, kCastleTitles[reg->castle_rank][reg->gender]);
    title_buf[strlen(title_buf) - 1] = '\0';

    if ((u8)engine_ctx().world.victory_recorded == 0 &&
        ((engine_ctx().world.enemy_wave > 1 &&
          reg->alignment == 2 &&
          victory_all_enemies_defeated()) ||
         (reg->castle_rank > 8 &&
          (reg->alignment == 0 ||
           (reg->alignment == 1 &&
            victory_all_enemies_defeated()))))) {
        won = 1;
    } else {
        won = 0;
    }

    if (won) {
        cutscene_show_promotion(2, unit_format_lord_name(name_buf, reg->name), title_buf, is_growth);
    } else {
        cutscene_show_promotion(0, unit_format_lord_name(name_buf, reg->name), title_buf, is_growth);
    }

    if (won) {
        audio_stop_all();
        engine_ctx().audio.set_midi_loop_track(0x54);
        audio_play_music(0x54, 0);
        highscores_record();
        cursor_hide(&g_screen_rect);
        unit_card_draw_bg();
        msg_show_vga("Your may continue playing, but your score will not be recorded.");
        highscores_show();
        menu_redraw_world();
        view_redraw_all();
        cursor_show(&g_screen_rect);
        audio_stop_all();
        engine_ctx().audio.set_midi_loop_track(-1);
    }

    return 1;
}

/* Trigger castle promotion when an enemy region is defeated */
u8 victory_on_enemy_defeated(u8 region_idx)
{
    Region *reg;
    u8 slot;

    reg = engine_ctx().world.regions[region_idx].get();
    if (reg->side == 0) {
        return 0;
    }

    slot = enemy_get_tier_slot(kUnitDefs[reg->unit_type].monster_tier);
    if (slot < 2) {
        if (engine_ctx().world.enemy_tier_defeated[slot] != 0) {
            return 0;
        }
        engine_ctx().world.enemy_tier_defeated[slot] = 1;
    }

    return victory_promote_castle(0);
}

/* Count player-controlled functional buildings into engine_ctx().world.player_bldg_count */
void victory_count_player_buildings(void)
{
    u16 i;
    i16 mx, j;
    u16 flags;
    TileDef *td;
    u8 owner;
    u16 bldg_flags;

    engine_ctx().world.player_bldg_count = 0;
    for (i = 0xF8U; i < engine_ctx().world.tile_def_count; i++) {
        td = &engine_ctx().world.tile_defs[i];
        owner = td->region_idx;
        bldg_flags = kBldgDefs[td->bldg_id].flags;
        if ((bldg_flags & (BLDG_FLAG_TREE | BLDG_FLAG_MINE)) == 0 && owner != 0xFFU &&
            engine_ctx().world.regions[owner]->side == 0) {
            i16 ty = td->y;
            mx = offscreen_tile_to_map_x(td->x);
            flags = 0;
            for (j = 0; j < 4; j++) {
                flags |= engine_ctx().world.map_flags[(i32)ty * 0x94 + (mx + j) - 2] & 0x3000U;
            }
            if (flags == 0x1000U) {
                engine_ctx().world.player_bldg_count++;
            }
        }
    }
}

/* Evaluate building count & popularity thresholds for castle promotion */
void victory_check_castle_growth(void)
{
    u8 reg_idx;

    victory_count_player_buildings();
    reg_idx = kingdom_find_player_region();
    if (reg_idx != 0xFFU && engine_ctx().world.regions[reg_idx]->castle_rank < 9) {
        if ((u16)victory_needed_popularity() <= kingdom_get_popularity()) {
            if (victory_needed_buildings() <= engine_ctx().world.player_bldg_count) {
                if (victory_promote_castle(1)) {
                    engine_ctx().world.growth_promotions++;
                }
            }
        }
    }
}

/* Required building count for next castle rank */
u16 victory_needed_buildings(void)
{
    u8 reg_idx;

    reg_idx = kingdom_find_player_region();
    if (reg_idx == 0xFFU) {
        return 0;
    }
    if (engine_ctx().world.regions[reg_idx]->castle_rank < 9) {
        return (u16)((u16)engine_ctx().world.growth_promotions * 50U + 50U);
    }
    return engine_ctx().world.player_bldg_count;
}

/* Required popularity percentage for next castle rank */
u8 victory_needed_popularity(void)
{
    u8 reg_idx;
    Region *reg;
    u8 lvl;

    reg_idx = kingdom_find_player_region();
    if (reg_idx == 0xFFU) {
        return 100;
    }
    reg = engine_ctx().world.regions[reg_idx].get();
    lvl = reg->castle_rank;
    if (lvl < 9) {
        if (engine_ctx().world.difficulty == 1) {
            if (lvl < 5) {
                return (u8)(lvl * 2 + 53);
            }
            return (u8)(lvl + 57);
        }
        if (engine_ctx().world.difficulty == 2) {
            return (u8)(lvl * 2 + 53);
        }
        return (u8)(lvl * 3 + 52);
    }
    return 100;
}

/* Composite base 768-byte palette with seasonal sky & terrain tints */
DatEntry *season_unpack_palette(void *src, u8 *pal_out)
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
    pal_entry = engine_ctx().assets.season_pals[(u16)engine_ctx().world.season_idx + (u16)engine_ctx().world.cur_season];
    season_pal = res_load(pal_entry);
    memmove(pal_out + 0x1E0, season_pal, 0x90);
    memmove(pal_out + 0x2D0, tints[engine_ctx().world.cur_season], 0x2D);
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
void season_advance(void)
{
    static const char *const season_names[3] = { "spring", "fall", "winter" };
    u8 pal[768];
    char msg_buf[80];
    void *raw_pal;
    u8 season_4;
    u8 new_season;

    new_season = engine_ctx().world.cur_season;
    engine_ctx().world.season_day++;

    if (engine_ctx().world.force_season_flag != 0 && engine_ctx().world.cur_season == 0 && engine_ctx().world.season_day < 15U) {
        engine_ctx().world.season_day = 15;
        engine_ctx().world.force_season_flag = 0;
    }

    if (engine_ctx().world.cur_season == 0) {
        if (engine_ctx().world.force_season_flag != 0 || engine_ctx().world.season_day > 29U) {
            new_season = 1;
            engine_ctx().world.season_day = 0;
        }
    } else if (engine_ctx().world.force_season_flag != 0 || engine_ctx().world.season_day > 14U) {
        new_season = (u8)(engine_ctx().world.cur_season + 1U);
        engine_ctx().world.season_day = 0;
    }

    if (new_season > 2U) {
        new_season = 0;
    }

    if (engine_ctx().world.cur_season != new_season || (new_season == 0 && engine_ctx().world.season_day == 15U)) {
        if (new_season == 0 && engine_ctx().world.season_day == 0) {
            engine_ctx().world.game_year++;
        }

        raw_pal = res_load(engine_ctx().assets.pal_entry);
        season_unpack_palette(raw_pal, pal);
        fade_out_palette(pal);

        cursor_hide(&g_screen_rect);
        engine_ctx().world.cur_season = new_season;
        view_rebuild_screen(0);
        cursor_show(&g_screen_rect);

        if (new_season == 0 && engine_ctx().world.season_day == 15U) {
            msg_show_modal("The season has changed to summer.", g_screen_fb);
        } else {
            msg_show_modal(
                res_sprintf(msg_buf, "The season has changed to %s.", season_names[new_season]),
                g_screen_fb);
        }

        raw_pal = res_load(engine_ctx().assets.pal_entry);
        season_unpack_palette(raw_pal, pal);
        fade_in_palette(pal);
        engine_ctx().world.force_season_flag = 0;

        if (new_season == 0 && engine_ctx().world.season_day == 15U) {
            season_4 = 1;
        } else if (new_season == 0) {
            season_4 = 0;
        } else {
            season_4 = (u8)(new_season + 1U);
        }

        season_repair_buildings(season_4);

        if ((u8)engine_ctx().world.monster_threat < 100U) {
            switch (engine_ctx().world.difficulty) {
            case 1:
                if (season_4 == 0) {
                    engine_ctx().world.monster_threat++;
                }
                break;
            case 3:
                engine_ctx().world.monster_threat++;
                break;
            default:
                if (season_4 & 1U) {
                    engine_ctx().world.monster_threat++;
                }
                break;
            }
        }
    }
}

/* Return 1 if all 4 map corners of tile_idx belong to region_idx's side */
u8 victory_tile_owned_by(i16 tile_idx, u8 region_idx)
{
    i16 mx, ty, j;
    u16 flags;
    u16 want;
    TileDef *td = &engine_ctx().world.tile_defs[(u16)tile_idx];

    mx = offscreen_tile_to_map_x(td->x);
    ty = td->y;
    flags = 0;
    for (j = 0; j < 4; j++) {
        flags |= engine_ctx().world.map_flags[(i32)ty * 0x94 + (mx + j) - 2] & 0x3000U;
    }
    want = (u16)(0x1000U << engine_ctx().world.regions[region_idx]->side);
    return (flags == want) ? 1 : 0;
}

/* Repair damaged buildings in eligible regions at season change */
void season_repair_buildings(u8 season_4)
{
    static const u8 thresh[4] = { 1, 3, 2, 4 };
    char msg_buf[120];
    u8 reg_idx;
    u16 i;
    i16 repaired;

    repaired = 0;
    for (reg_idx = 0; reg_idx < engine_ctx().world.region_count; reg_idx++) {
        if (engine_ctx().world.regions[reg_idx]->mason_count >= thresh[season_4]) {
            for (i = 0xF8U; i < engine_ctx().world.tile_def_count; i++) {
                TileDef *td = &engine_ctx().world.tile_defs[i];
                if (td->region_idx == reg_idx &&
                    td->condition < 8 &&
                    victory_tile_owned_by((i16)i, reg_idx)) {
                    td->condition = 8;
                    repaired++;
                }
            }
        }
    }

    if (repaired > 0) {
        wait_ticks(36UL);
        msg_show_modal(
            res_sprintf(msg_buf, "%d building%s repaired.", (int)repaired, combat_plural_s(repaired)),
            g_screen_fb);
    }
}

} // namespace stronghold
