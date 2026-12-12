/*
 * title_demo.c: Intro movie, interactive self-playing demo, character/monster
 *               showcase & credits sequence.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

/* Wait for ticks to elapse; return 2 on ESC/right-click, 1 on Enter/click, 0 on timeout */
u8 demo_wait_abort(GameApp &app, u32 ticks)
{
    u32 start_tick;
    u16 key;

    start_tick = app.plat.input.ticks();
    app.cursor.busy = 1;
    for (;;) {
        if (app.plat.input.kbhit()) {
            key = input_wait_debug_key(app);
            if (to_key(key) == Key::Esc) {
                return 2;
            }
            if (to_key(key) == Key::Enter) {
                return 1;
            }
        }
        if (app.cursor.read_buttons() != 0 || app.cursor.wait_aborted != 0) {
            if (app.cursor.wait_aborted == 0) {
                return 1;
            }
            return 2;
        }
        if (app.engine.orders().elapsed_ticks(start_tick) >= ticks) {
            return 0;
        }
        app.plat.input.idle();
    }
}

/* Animated demo wait loop; steps map animations while polling for abort */
u8 demo_wait_ticks(GameApp &app, u8 ticks)
{
    u8 hid;
    u8 key;

    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    app.cursor.wait_aborted = 0;
    if (app.cursor.busy != 0) {
        app.cursor.show(&app.hud.screen_rect);
        hid = 1;
    } else {
        hid = 0;
    }

    while (input_check(app) != 0) {
        app.plat.input.idle();
    }

    for (;;) {
        u32 now = app.plat.input.ticks();
        if (now != app.hud.last_anim_tick) {
            app.hud.last_anim_tick = now;
            hud_step_anim_tick(app);
        }
        key = input_check(app);
        if (key != 0) {
            break;
        }
        if (app.engine.orders().elapsed_ticks(app.ui.msg_wait().msg_start_tick) >= (u32)ticks) {
            break;
        }
        app.plat.input.idle();
    }

    if (hid) {
        app.cursor.hide(&app.hud.screen_rect);
    }
    return key;
}

/* Tear down demo state, restore main menu backdrop & stop music */
void demo_end(GameApp &app, char mode, u8 *pal)
{
    if (mode != 0 && mode != 3) {
        intro_draw_subtitle(app, "Demo cancelled.", 0);
        app.ui.msg_wait().wait_ticks(9UL);
    }
    if (mode != 2) {
        if (pal == NULL) {
            app.ui.cutscenes().fade_game_palette(0);
        } else {
            app.ui.cutscenes().fade_out_palette(pal);
        }
    }
    app.cursor.hide(&app.hud.screen_rect);
    app.renderer.hud().draw_backdrop();
    app.engine.config_mut().suppress_msgs = 0;
    app.renderer.blitter().blit(app.assets.hud_overlay_sprite, 0, 0, &app.hud.screen_rect, 16, 0);
    app.renderer.blitter().blit_rle(app.assets.hud_frame_sprite, 0x09AFU, app.screen_fb());
    app.renderer.blitter().blit_rle(app.assets.bottom_bar_sprite, 0xC51DU, app.screen_fb());
    app.plat.video.present();
    app.hud.bottom_bar_mode = 0;
    app.engine.world_mut().game_in_progress = 0;
    app.engine.battle_mut().view_ents_synced = 0;
    app.engine.world_gen().reset_session();
    app.audio.set_midi_loop_track(-1);
    app.audio.set_dig_loop_track(-1);
    app.stop_audio();
    if (mode != 0) {
        app.ui.cutscenes().fade_game_palette(1);
    }
}

/* Clear animation coordinates of active non-hero demo units */
void demo_reset_units(GameApp &app)
{
    u16 i;
    Unit *u;

    for (i = 0; i < app.engine.world_mut().unit_count; i++) {
        u = &app.engine.world_mut().units[i];
        if ((i8)u->region_idx != -1 && kUnitDefs[u->unit_type].side != 0) {
            u->x = 0;
            u->y = 0;
        }
    }
}

/* Populate temporary unit & card structs and display D&D character/monster card */
void demo_show_unit_card(GameApp &app, u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level)
{
    Unit unit_rec;
    DisplayEntity card;
    RectBuf clip;
    u8 lvl;
    u8 cls;
    u32 xp;

    hud_clear_card_bg(app);
    clip = app.hud.screen_rect;
    clip.y2 = 150;
    app.renderer.blitter().blit(app.assets.talkwin_bg, 0, 0, &clip, 16, 0);
    memset(&card, 0, sizeof(card));
    memset(&unit_rec, 0, sizeof(unit_rec));

    card.unit_def       = &kUnitDefs[unit_id];
    card.unit           = &unit_rec;
    unit_rec.unit_type  = unit_id;
    unit_rec.count      = 1;
    unit_rec.region_idx = reg_idx;
    card.side           = kUnitDefs[unit_id].side;
    card.cur_hp         = kUnitDefs[unit_id].base_hp;

    if (is_female != 0) {
        unit_rec.trait_flags |= to_raw(UnitTrait::Female);
    }

    if (level != 0) {
        lvl = level;
        card.cur_hp = (u8)(card.cur_hp + (u8)(level * 3U));
    } else {
        lvl = kUnitDefs[unit_id].base_level;
    }
    unit_rec.level = lvl;
    card.max_hp = card.cur_hp;

    cls = (u8)kUnitDefs[unit_id].char_class;
    if ((i8)cls == -1) {
        xp = kXpTables[0][lvl - 1];
    } else {
        xp = kXpTables[cls][lvl - 1];
    }
    if (xp == 0UL) {
        xp = 100UL;
    }
    unit_rec.xp = xp;

    app.ui.unit_card().draw(&card, pal);
}

/* Scatter random demo city buildings and wandering townsfolk around seed */
void demo_populate_city(GameApp &app, u8 reg_idx)
{
    static const u8 bldgs[14] = { 7, 40, 37, 52, 53, 1, 2, 3, 46, 47, 48, 28, 31, 113 };
    static const u8 units[8]  = { 0,  1,  2,  3,  5, 8, 10, 11 };
    i16 dx, dy;
    i16 mx, my;

    for (dy = -20; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = (i16)(app.engine.world_mut().map_seed_y + dy);
            mx = (i16)(app.engine.world_mut().map_seed_x + dx);
            if (dy > -11 || app.engine.rand_range(3) == 0) {
                if (mx == 0x24 && BattleSim::tile_to_map_x(my) == BattleSim::tile_to_map_x(0x48)) {
                    continue;
                }
                if ((mx != app.engine.world_mut().map_seed_x || my < app.engine.world_mut().map_seed_y - 1 || my > app.engine.world_mut().map_seed_y + 1) &&
                    app.engine.world().map.is_flat(my, mx, &app.engine.world_mut().flat_fail_reason)) {
                    app.engine.world_mut().map.set_obj(my, mx, (u16)bldgs[app.engine.rand_range(14)]);
                    if (app.engine.rand_range(5) == 0) {
                        app.engine.units().spawn(my, mx, my, mx, units[app.engine.rand_range(8)], 1, reg_idx);
                    }
                }
            }
        }
    }
}

/* Upgrade all upgradeable buildings in the demo city area by one tier */
void demo_grow_city(GameApp &app)
{
    i16 dy, dx;
    i16 my, mx;
    u16 obj_idx;
    u8 bldg_id;

    for (dy = -10; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = (i16)(app.engine.world_mut().map_seed_y + dy);
            mx = (i16)(app.engine.world_mut().map_seed_x + dx);
            if (app.engine.world().map.is_flat(my, mx, &app.engine.world_mut().flat_fail_reason)) {
                obj_idx = app.engine.world().map.obj(my, mx);
                bldg_id = app.engine.world().tile_defs[obj_idx].bldg_id;
                if (kBldgDefs[bldg_id].upgrade_delta != 0) {
                    app.engine.world_mut().map.set_obj(my, mx, (u16)((u16)bldg_id + (u16)kBldgDefs[bldg_id].upgrade_delta));
                }
            }
        }
    }
}

/* Shift intro palette indices 0x50..0x9F up by +0x60 in palette and screen FB */
void intro_remap_palette(GameApp &app, u8 *pal)
{
    u32 i;
    u8 c;

    memmove(pal + 0x210, pal + 0xF0, 0xF0);
    for (i = 0; i < 0xFA00U; i++) {
        c = app.screen_fb()[i];
        if (c >= 0x50U && c <= 0x9FU) {
            app.screen_fb()[i] = (u8)(c + 0x60U);
        }
    }
    app.plat.video.present();
}

/* Render a subtitle line into the bottom bar (line 0 clears bar with backdrop) */
void intro_draw_subtitle(GameApp &app, const char *text, u8 line)
{
    RectBuf bar_rect = { 0, 152, 319, 199, app.screen_fb() };
    void *font;

    if (line == 0) {
        app.renderer.blitter().blit_clipped(app.assets.backdrop_sprite, 0, 0, &bar_rect, 0);
    }
    app.hud.text_y = (u16)((u16)line * 13U + 158U);
    app.hud.text_x = 11;
    font = app.assets.load(app.assets.intro_assets[0]);
    app.hud.vga_fb = app.screen_fb();
    app.renderer.font().draw_clipped(text, font, 319, 0xE0);
    app.plat.video.present();
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
}

/* Render a subtitle line using alternate font mode 1 */
void intro_draw_subtitle_alt(GameApp &app, const char *text, u8 line)
{
    void *font;

    app.hud.font_mode = 1;
    app.hud.text_y = (u16)((u16)line * 13U + 156U);
    app.hud.text_x = 11;
    font = app.assets.load(app.assets.intro_assets[0]);
    app.hud.vga_fb = app.screen_fb();
    app.renderer.font().draw_clipped(text, font, 319, 0xE0);
    app.plat.video.present();
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    app.hud.font_mode = 0;
}

/* Run full Stronghold intro movie, self-playing demo showcase & credits */
u8 title_run_screen(GameApp &app)
{
    u8 pal[768];
    void *raw_pal;
    u8 reg_final;
    u8 reg_kaunas;
    u8 reg_fordor;
    u8 reg_nasher;
    u8 reg_mindark;
    i16 x, y;

    app.engine.rng().seed(100UL);
    app.hud.party_mode = 0;
    app.engine.world_mut().difficulty = 0;
    app.engine.config_mut().suppress_msgs = 1;
    app.engine.world_gen().new_game();
    app.engine.config_mut().suppress_msgs = 0;
    app.engine.rng().seed(0xDAUL);

    app.engine.world_mut().spawn_y = 0x58;
    app.engine.world_mut().spawn_x = 0x24;
    reg_nasher = app.engine.ai().create_enemy_lord(10, 1, 2, 100);
    app.engine.world_mut().map_seed_y = app.engine.world_mut().spawn_y;
    app.engine.world_mut().map_seed_x = app.engine.world_mut().spawn_x;
    strcpy(app.engine.world_mut().regions[reg_nasher]->name, "Nasher");

    reg_fordor = app.engine.ai().create_enemy_lord(10, 1, 2, 100);
    strcpy(app.engine.world_mut().regions[reg_fordor]->name, "Fordor");

    reg_kaunas = app.engine.ai().create_enemy_lord(10, 1, 2, 100);
    strcpy(app.engine.world_mut().regions[reg_kaunas]->name, "Kaunas");

    demo_populate_city(app, reg_nasher);

    for (y = -2; y < 3; y++) {
        for (x = -1; x < 1; x++) {
            app.engine.construction().place_bldg((i16)(y + 0x48), (i16)(x + 0x24), 0, 0xFF);
        }
    }
    app.engine.construction().place_bldg(0x49, 0x24, 0x40, 0xFF);
    app.engine.construction().place_bldg(0x47, 0x23, 0x3E, 0xFF);
    app.engine.construction().place_bldg(0x46, 0x23, 0x26, 0xFF);
    app.engine.construction().place_bldg(app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0, 0xFF);
    app.engine.construction().place_bldg((i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 0x8C, 0xFF);

    app.engine.ai().create_enemy_lord(4, 1, 1, 100);
    reg_mindark = app.engine.ai().create_enemy_lord(0x1A, 1, 1, 100);
    strcpy(app.engine.world_mut().regions[reg_mindark]->name, "Mindark");

    app.engine.units().spawn(0x48, 0x24, 0x48, 0x24, 1, 1, 1);
    app.engine.units().spawn(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    app.engine.units().spawn(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    app.engine.units().spawn(0x48, 0x24, 0x48, 0x24, 11, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, (i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 10, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, (i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 8, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, (i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 3, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 5), app.engine.world_mut().map_seed_x, (i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 10, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 5), app.engine.world_mut().map_seed_x, (i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 1, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 5), app.engine.world_mut().map_seed_x, (i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 0, 1, 1);
    app.engine.world_mut().map_seed_y = (i16)(app.engine.world_mut().map_seed_y - 16);

    memset(pal, 0, sizeof(pal));
    app.plat.video.set_palette(pal);
    gfx_fill_rect(0, 0, 319, 199, 0, app.screen_fb());
    app.plat.video.present();
    app.assets.evict_all();
    app.play_music(0x89, 0);

    if (app.ui.fli().play(app.assets.intro_assets[1], pal, 2) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }
    if (demo_wait_abort(app, 0x48UL) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }

    app.ui.cutscenes().fade_out_palette(pal);
    raw_pal = app.assets.load(app.assets.title_screens[0]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, app.screen_fb());
    app.renderer.blitter().blit_rle(app.assets.ssi_logo, 0, app.screen_fb());
    app.plat.video.present();
    app.ui.cutscenes().fade_in_palette(pal);
    if (demo_wait_abort(app, 0x48UL) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }

    app.ui.cutscenes().fade_out_palette(pal);
    app.assets.evict_all();
    app.play_music(0x2E, 3);
    app.engine.config_mut().suppress_msgs = 1;
    app.renderer.hud().draw_backdrop();
    raw_pal = app.assets.load(app.assets.pal_entry);
    app.renderer.palette().unpack_season_palette(raw_pal, pal);
    intro_remap_palette(app, pal);
    gfx_fill_rect(0, 0, 319, 199, 0, app.screen_fb());
    app.plat.video.present();
    if (app.ui.fli().play_intro(0x184, pal) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }
    if (demo_wait_abort(app, 0x10UL) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }

    app.ui.cutscenes().fade_out_palette(pal);
    app.renderer.hud().draw_backdrop();
    menu_redraw_world(app);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    demo_position_entities(app);
    intro_draw_subtitle(app, "A new land lies before you. Choose carefully", 0);
    intro_draw_subtitle(app, "where you settle.", 1);
    app.ui.cutscenes().fade_game_palette(1);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 50) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.engine.world_mut().map_seed_y = (i16)(app.engine.world_mut().map_seed_y + 4);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 50) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.engine.world_mut().map_seed_y = (i16)(app.engine.world_mut().map_seed_y + 4);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 50) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.engine.world_mut().map_seed_y = (i16)(app.engine.world_mut().map_seed_y + 4);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    intro_draw_subtitle(app, "Your goal: Create a thriving community.", 0);
    intro_draw_subtitle(app, "Balance building, money, and food production", 1);
    intro_draw_subtitle(app, "to keep your people happy.", 2);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 50) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.engine.world_mut().map_seed_y = (i16)(app.engine.world_mut().map_seed_y + 4);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 75) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_game_palette(0);
    intro_draw_subtitle(app, "Your world will be filled with a full range", 0);
    intro_draw_subtitle(app, "of official D&D@ game characters.", 1);
    demo_show_unit_card(app, 0, reg_nasher, 0, pal, 0);
    app.cursor.show(&app.hud.screen_rect);
    app.cursor.enabled = 0;
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(60UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    demo_show_unit_card(app, 3, reg_fordor, 1, pal, 0);
    app.cursor.show(&app.hud.screen_rect);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(50UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    demo_show_unit_card(app, 8, reg_kaunas, 1, pal, 0);
    app.cursor.show(&app.hud.screen_rect);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(50UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    demo_show_unit_card(app, 1, reg_kaunas, 0, pal, 12);
    app.cursor.show(&app.hud.screen_rect);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(50UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    intro_draw_subtitle(app, "You are not alone in this pristine land.", 0);
    intro_draw_subtitle(app, "Official D&D@ game monsters will fight to", 1);
    intro_draw_subtitle(app, "destroy your city.", 2);
    demo_show_unit_card(app, 0x15, reg_mindark, 1, pal, 0);
    app.cursor.show(&app.hud.screen_rect);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(50UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    demo_show_unit_card(app, 0x24, reg_mindark, 1, pal, 0);
    app.cursor.show(&app.hud.screen_rect);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(50UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    demo_show_unit_card(app, 0x0E, reg_mindark, 1, pal, 0);
    app.cursor.show(&app.hud.screen_rect);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(50UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    menu_redraw_world(app);
    app.engine.world_mut().map_seed_y = 0x68;
    app.engine.world_mut().map_seed_x = 0x10;
    app.engine.construction().place_bldg(0x68, 0x10, 0, 0xFF);
    app.engine.construction().place_bldg((i16)(app.engine.world_mut().map_seed_y - 1), app.engine.world_mut().map_seed_x, 0x86, 0xFF);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 2), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x0D, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 2), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x21, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 2), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x16, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y - 2), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x07, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y + 1), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x01, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y + 1), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x01, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y + 1), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x00, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y + 1), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x00, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y + 1), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x03, 1, 1);
    app.engine.units().spawn((i16)(app.engine.world_mut().map_seed_y + 1), app.engine.world_mut().map_seed_x, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x, 0x05, 1, 1);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    intro_draw_subtitle(app, "Force and fury meet magic spells as battles", 0);
    intro_draw_subtitle(app, "play out in the courtyards of mighty castles.", 1);
    app.ui.cutscenes().fade_game_palette(1);
    if (demo_wait_ticks(app, 160) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.ui.cutscenes().fade_game_palette(0);
    app.cursor.hide(&app.hud.screen_rect);
    demo_reset_units(app);
    app.engine.world_mut().map_seed_y = 0x58;
    app.engine.world_mut().map_seed_x = 0x24;
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    intro_draw_subtitle(app, "Your people will fight bravely and work", 0);
    intro_draw_subtitle(app, "hard. Your city will grow...", 1);
    app.ui.cutscenes().fade_game_palette(1);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 50) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    demo_grow_city(app);
    intro_draw_subtitle(app, "and grow...", 2);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 50) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    demo_grow_city(app);
    intro_draw_subtitle(app, "                     and grow...", 2);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 100) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_game_palette(0);
    intro_draw_subtitle(app, "But beware the evil Mindark, whose", 0);
    intro_draw_subtitle(app, "hordes destroyed your homeland long ago.", 1);
    demo_show_unit_card(app, 0x29, reg_mindark, 1, pal, 0);
    app.cursor.show(&app.hud.screen_rect);
    app.cursor.enabled = 0;
    if (app.ui.msg_wait().wait_ticks(120UL) >= 2U) {
        demo_end(app, 1, pal);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_out_palette(pal);
    if (app.ui.cutscenes().show_promotion(4, "", "", 2) >= 2U) {
        demo_end(app, 2, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.engine.world_mut().spawn_y = 0x58;
    app.engine.world_mut().spawn_x = 0x1E;
    reg_final = app.engine.ai().create_enemy_lord(11, 1, 2, 100);
    app.engine.world_mut().map_seed_y = app.engine.world_mut().spawn_y;
    app.engine.world_mut().map_seed_x = (i16)(app.engine.world_mut().spawn_x + 2);
    demo_populate_city(app, reg_nasher);
    app.engine.construction().place_bldg((i16)(app.engine.world_mut().map_seed_y - 1), (i16)(app.engine.world_mut().map_seed_x - 2), 0, reg_final);
    app.engine.construction().place_bldg(app.engine.world_mut().map_seed_y,            (i16)(app.engine.world_mut().map_seed_x - 2), 0, reg_final);
    app.engine.construction().place_bldg((i16)(app.engine.world_mut().map_seed_y + 1), (i16)(app.engine.world_mut().map_seed_x - 2), 0, reg_final);
    app.engine.construction().place_bldg((i16)(app.engine.world_mut().map_seed_y - 2), (i16)(app.engine.world_mut().map_seed_x - 2), 0x8B, reg_final);
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.ui.cutscenes().fade_game_palette(1);
    intro_draw_subtitle(app, "If you lead with wisdom and cunning...", 0);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 60) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.engine.world_mut().map_seed_x--;
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.cursor.hide(&app.hud.screen_rect);
    intro_draw_subtitle(app, "If you fight with valor and guile...", 1);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 60) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.engine.world_mut().map_seed_x--;
    app.engine.battle_mut().view_ents_synced = 0;
    view_rebuild_screen(app, 0);
    app.cursor.hide(&app.hud.screen_rect);
    intro_draw_subtitle(app, "You will truly be master of your...", 2);
    app.cursor.show(&app.hud.screen_rect);
    if (demo_wait_ticks(app, 60) >= 2U) {
        demo_end(app, 1, NULL);
        return 1;
    }

    app.cursor.hide(&app.hud.screen_rect);
    app.ui.cutscenes().fade_game_palette(0);
    gfx_fill_rect(0, 0, 319, 199, 0, app.screen_fb());
    app.plat.video.present();
    app.ui.boot().free_temp_buffers();
    if (app.ui.fli().play(app.assets.intro_assets[2], pal, 4) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (demo_wait_abort(app, 0x30UL) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }

    /* Credits screen 1 (cred01.lbm) */
    app.ui.cutscenes().fade_out_palette(pal);
    raw_pal = app.assets.load(app.assets.scene_sprites[28]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, app.screen_fb());
    app.renderer.blitter().blit_rle(app.assets.title_screens[2], 0, app.screen_fb());
    app.plat.video.present();
    app.ui.cutscenes().fade_in_palette(pal);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(180UL) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }

    /* Credits screen 2 (cred02.lbm) */
    app.ui.cutscenes().fade_out_palette(pal);
    raw_pal = app.assets.load(app.assets.scene_sprites[29]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, app.screen_fb());
    app.renderer.blitter().blit_rle(app.assets.title_screens[3], 0, app.screen_fb());
    app.plat.video.present();
    app.ui.cutscenes().fade_in_palette(pal);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(180UL) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }

    /* Credits screen 3 (cred03.lbm) */
    app.ui.cutscenes().fade_out_palette(pal);
    raw_pal = app.assets.load(app.assets.scene_sprites[30]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, app.screen_fb());
    app.renderer.blitter().blit_rle(app.assets.title_screens[4], 0, app.screen_fb());
    app.plat.video.present();
    app.ui.cutscenes().fade_in_palette(pal);
    app.ui.msg_wait().msg_start_tick = app.plat.input.ticks();
    if (app.ui.msg_wait().wait_ticks(180UL) >= 2U) {
        demo_end(app, 3, pal);
        return 1;
    }

    demo_end(app, 0, pal);
    app.engine.config_mut().suppress_msgs = 0;
    app.audio.set_midi_loop_track(-1);
    app.audio.set_dig_loop_track(-1);
    return 0;
}

/* Position initial demo display entities & advance 4 animation frames */
void demo_position_entities(GameApp &app)
{
    i16 i;
    u8 seen_type2;

    seen_type2 = 0;
    for (i = 0; i < (i16)app.engine.battle_mut().entity_count; i++) {
        DisplayEntity *ent = &app.engine.battle_mut().entities[i];
        const UnitDef *desc = ent->unit_def;
        if (desc->unit_id == 2) {
            if (!seen_type2) {
                ent->x = 0x2B;
                ent->y = 2;
            } else {
                ent->x = 0x6E;
                ent->y = 11;
            }
            seen_type2 = 1;
        } else if (desc->unit_id == 1) {
            ent->x = 0x3D;
            ent->y = 18;
        } else if (desc->unit_id == 11) {
            ent->x = 0x56;
            ent->y = 20;
        }
    }
    ent_step_all(app);
    ent_step_all(app);
    ent_step_all(app);
    ent_step_all(app);
}

} // namespace stronghold
