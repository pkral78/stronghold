/*
 * seasons_victory.c: Castle promotion, victory condition checks, seasonal palette
 *                    unpacker & seasonal time/repair transitions.
 */
#include <string.h>
#include "strong.hpp"
namespace stronghold {

/* Return 1 if no enemy stronghold/region remains active, else 0 */
u8 victory_all_enemies_defeated(GameApp &app)
{
    i16 i;
    Region *reg;

    for (i = 0; i < (i16)app.world.region_count; i++) {
        reg = app.world.regions[i].get();
        if (reg->is_active != 0 && reg->side != 0) {
            return 0;
        }
    }
    return 1;
}

/* Promote player's castle rank (1..9) and check victory condition */
u8 victory_promote_castle(GameApp &app, u8 is_growth)
{
    char title_buf[80];
    char name_buf[80];
    Region *reg;
    u8 won;
    u8 reg_idx;

    reg_idx = kingdom_find_player_region(app);
    if (reg_idx == 0xFFU) {
        return 0;
    }

    reg = app.world.regions[reg_idx].get();
    if (reg->castle_rank >= 9) {
        return 0;
    }

    reg->castle_rank++;
    strcpy(title_buf, kCastleTitles[reg->castle_rank][reg->gender]);
    title_buf[strlen(title_buf) - 1] = '\0';

    if ((u8)app.world.victory_recorded == 0 &&
        ((app.world.enemy_wave > 1 &&
          reg->alignment == 2 &&
          victory_all_enemies_defeated(app)) ||
         (reg->castle_rank > 8 &&
          (reg->alignment == 0 ||
           (reg->alignment == 1 &&
            victory_all_enemies_defeated(app)))))) {
        won = 1;
    } else {
        won = 0;
    }

    if (won) {
        cutscene_show_promotion(app, 2, unit_format_lord_name(name_buf, reg->name), title_buf, is_growth);
    } else {
        cutscene_show_promotion(app, 0, unit_format_lord_name(name_buf, reg->name), title_buf, is_growth);
    }

    if (won) {
        app.stop_audio();
        app.audio.set_midi_loop_track(0x54);
        app.play_music(0x54, 0);
        highscores_record(app);
        app.cursor.hide(&app.hud.screen_rect);
        unit_card_draw_bg(app);
        msg_show_vga(app, "Your may continue playing, but your score will not be recorded.");
        highscores_show(app);
        menu_redraw_world(app);
        view_redraw_all(app);
        app.cursor.show(&app.hud.screen_rect);
        app.stop_audio();
        app.audio.set_midi_loop_track(-1);
    }

    return 1;
}

/* Trigger castle promotion when an enemy region is defeated */
u8 victory_on_enemy_defeated(GameApp &app, u8 region_idx)
{
    Region *reg;
    u8 slot;

    reg = app.world.regions[region_idx].get();
    if (reg->side == 0) {
        return 0;
    }

    slot = enemy_get_tier_slot(kUnitDefs[reg->unit_type].monster_tier);
    if (slot < 2) {
        if (app.world.enemy_tier_defeated[slot] != 0) {
            return 0;
        }
        app.world.enemy_tier_defeated[slot] = 1;
    }

    return victory_promote_castle(app, 0);
}

/* Count player-controlled functional buildings into engine_ctx().world.player_bldg_count */
void victory_count_player_buildings(GameApp &app)
{
    u16 i;
    i16 mx, j;
    u16 flags;
    TileDef *td;
    u8 owner;
    u16 bldg_flags;

    app.world.player_bldg_count = 0;
    for (i = 0xF8U; i < app.world.tile_def_count; i++) {
        td = &app.world.tile_defs[i];
        owner = td->region_idx;
        bldg_flags = kBldgDefs[td->bldg_id].flags;
        if ((bldg_flags & (to_raw(BldgFlag::Tree) | to_raw(BldgFlag::Mine))) == 0 && owner != 0xFFU &&
            app.world.regions[owner]->side == 0) {
            i16 ty = td->y;
            mx = offscreen_tile_to_map_x(td->x);
            flags = 0;
            for (j = 0; j < 4; j++) {
                flags |= app.world.map_flags[(i32)ty * 0x94 + (mx + j) - 2] & 0x3000U;
            }
            if (flags == 0x1000U) {
                app.world.player_bldg_count++;
            }
        }
    }
}

/* Evaluate building count & popularity thresholds for castle promotion */
void victory_check_castle_growth(GameApp &app)
{
    u8 reg_idx;

    victory_count_player_buildings(app);
    reg_idx = kingdom_find_player_region(app);
    if (reg_idx != 0xFFU && app.world.regions[reg_idx]->castle_rank < 9) {
        if ((u16)victory_needed_popularity(app) <= kingdom_get_popularity(app)) {
            if (victory_needed_buildings(app) <= app.world.player_bldg_count) {
                if (victory_promote_castle(app, 1)) {
                    app.world.growth_promotions++;
                }
            }
        }
    }
}

/* Required building count for next castle rank */
u16 victory_needed_buildings(GameApp &app)
{
    u8 reg_idx;

    reg_idx = kingdom_find_player_region(app);
    if (reg_idx == 0xFFU) {
        return 0;
    }
    if (app.world.regions[reg_idx]->castle_rank < 9) {
        return (u16)((u16)app.world.growth_promotions * 50U + 50U);
    }
    return app.world.player_bldg_count;
}

/* Required popularity percentage for next castle rank */
u8 victory_needed_popularity(GameApp &app)
{
    u8 reg_idx;
    Region *reg;
    u8 lvl;

    reg_idx = kingdom_find_player_region(app);
    if (reg_idx == 0xFFU) {
        return 100;
    }
    reg = app.world.regions[reg_idx].get();
    lvl = reg->castle_rank;
    if (lvl < 9) {
        if (app.world.difficulty == 1) {
            if (lvl < 5) {
                return (u8)(lvl * 2 + 53);
            }
            return (u8)(lvl + 57);
        }
        if (app.world.difficulty == 2) {
            return (u8)(lvl * 2 + 53);
        }
        return (u8)(lvl * 3 + 52);
    }
    return 100;
}

/* Composite base 768-byte palette with seasonal sky & terrain tints */
DatEntry *season_unpack_palette(GameApp &app, void *src, u8 *pal_out)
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
    pal_entry = app.assets.season_pals[(u16)app.world.season_idx + (u16)app.world.cur_season];
    season_pal = app.assets.load(pal_entry);
    memmove(pal_out + 0x1E0, season_pal, 0x90);
    memmove(pal_out + 0x2D0, tints[app.world.cur_season], 0x2D);
    if (!app.config.suppress_msgs) {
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
void season_advance(GameApp &app)
{
    static const char *const season_names[3] = { "spring", "fall", "winter" };
    u8 pal[768];
    char msg_buf[80];
    void *raw_pal;
    u8 season_4;
    u8 new_season;

    new_season = app.world.cur_season;
    app.world.season_day++;

    if (app.world.force_season_flag != 0 && app.world.cur_season == 0 && app.world.season_day < 15U) {
        app.world.season_day = 15;
        app.world.force_season_flag = 0;
    }

    if (app.world.cur_season == 0) {
        if (app.world.force_season_flag != 0 || app.world.season_day > 29U) {
            new_season = 1;
            app.world.season_day = 0;
        }
    } else if (app.world.force_season_flag != 0 || app.world.season_day > 14U) {
        new_season = (u8)(app.world.cur_season + 1U);
        app.world.season_day = 0;
    }

    if (new_season > 2U) {
        new_season = 0;
    }

    if (app.world.cur_season != new_season || (new_season == 0 && app.world.season_day == 15U)) {
        if (new_season == 0 && app.world.season_day == 0) {
            app.world.game_year++;
        }

        raw_pal = app.assets.load(app.assets.pal_entry);
        season_unpack_palette(app, raw_pal, pal);
        fade_out_palette(app, pal);

        app.cursor.hide(&app.hud.screen_rect);
        app.world.cur_season = new_season;
        view_rebuild_screen(app, 0);
        app.cursor.show(&app.hud.screen_rect);

        if (new_season == 0 && app.world.season_day == 15U) {
            msg_show_modal(app, "The season has changed to summer.", app.screen_fb());
        } else {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "The season has changed to %s.", season_names[new_season]),
                app.screen_fb());
        }

        raw_pal = app.assets.load(app.assets.pal_entry);
        season_unpack_palette(app, raw_pal, pal);
        fade_in_palette(app, pal);
        app.world.force_season_flag = 0;

        if (new_season == 0 && app.world.season_day == 15U) {
            season_4 = 1;
        } else if (new_season == 0) {
            season_4 = 0;
        } else {
            season_4 = (u8)(new_season + 1U);
        }

        season_repair_buildings(app, season_4);

        if ((u8)app.world.monster_threat < 100U) {
            switch (app.world.difficulty) {
            case 1:
                if (season_4 == 0) {
                    app.world.monster_threat++;
                }
                break;
            case 3:
                app.world.monster_threat++;
                break;
            default:
                if (season_4 & 1U) {
                    app.world.monster_threat++;
                }
                break;
            }
        }
    }
}

/* Return 1 if all 4 map corners of tile_idx belong to region_idx's side */
u8 victory_tile_owned_by(GameApp &app, i16 tile_idx, u8 region_idx)
{
    i16 mx, ty, j;
    u16 flags;
    u16 want;
    TileDef *td = &app.world.tile_defs[(u16)tile_idx];

    mx = offscreen_tile_to_map_x(td->x);
    ty = td->y;
    flags = 0;
    for (j = 0; j < 4; j++) {
        flags |= app.world.map_flags[(i32)ty * 0x94 + (mx + j) - 2] & 0x3000U;
    }
    want = (u16)(0x1000U << app.world.regions[region_idx]->side);
    return (flags == want) ? 1 : 0;
}

/* Repair damaged buildings in eligible regions at season change */
void season_repair_buildings(GameApp &app, u8 season_4)
{
    static const u8 thresh[4] = { 1, 3, 2, 4 };
    char msg_buf[120];
    u8 reg_idx;
    u16 i;
    i16 repaired;

    repaired = 0;
    for (reg_idx = 0; reg_idx < app.world.region_count; reg_idx++) {
        if (app.world.regions[reg_idx]->mason_count >= thresh[season_4]) {
            for (i = 0xF8U; i < app.world.tile_def_count; i++) {
                TileDef *td = &app.world.tile_defs[i];
                if (td->region_idx == reg_idx &&
                    td->condition < 8 &&
                    victory_tile_owned_by(app, (i16)i, reg_idx)) {
                    td->condition = 8;
                    repaired++;
                }
            }
        }
    }

    if (repaired > 0) {
        wait_ticks(app, 36UL);
        msg_show_modal(app, 
            AssetStore::sprintf(msg_buf, "%d building%s repaired.", (int)repaired, combat_plural_s(repaired)),
            app.screen_fb());
    }
}

} // namespace stronghold
