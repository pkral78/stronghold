/*
 * title_demo.c: Intro movie, interactive self-playing demo, character/monster
 *               showcase & credits sequence.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Wait for ticks to elapse; return 2 on ESC/right-click, 1 on Enter/click, 0 on timeout */
u8 demo_wait_abort(u32 ticks)
{
    u32 start_tick;
    u16 key;

    start_tick = plat_ticks();
    engine_ctx().cursor.busy = 1;
    for (;;) {
        if (plat_kbhit()) {
            key = input_wait_debug_key();
            if (key == KEY_ESC) {
                return 2;
            }
            if (key == KEY_ENTER) {
                return 1;
            }
        }
        if (mouse_read_buttons() != 0 || engine_ctx().cursor.wait_aborted != 0) {
            if (engine_ctx().cursor.wait_aborted == 0) {
                return 1;
            }
            return 2;
        }
        if (sim_elapsed_ticks(start_tick) >= ticks) {
            return 0;
        }
        plat_idle();
    }
}

/* Animated demo wait loop; steps map animations while polling for abort */
u8 demo_wait_ticks(u8 ticks)
{
    u8 hid;
    u8 key;

    g_msg_start_tick = plat_ticks();
    engine_ctx().cursor.wait_aborted = 0;
    if (engine_ctx().cursor.busy != 0) {
        cursor_show(&g_screen_rect);
        hid = 1;
    } else {
        hid = 0;
    }

    while (input_check() != 0) {
        plat_idle();
    }

    for (;;) {
        u32 now = plat_ticks();
        if (now != g_last_anim_tick) {
            g_last_anim_tick = now;
            hud_step_anim_tick();
        }
        key = input_check();
        if (key != 0) {
            break;
        }
        if (sim_elapsed_ticks(g_msg_start_tick) >= (u32)ticks) {
            break;
        }
        plat_idle();
    }

    if (hid) {
        cursor_hide(&g_screen_rect);
    }
    return key;
}

/* Tear down demo state, restore main menu backdrop & stop music */
void demo_end(char mode, u8 *pal)
{
    if (mode != 0 && mode != 3) {
        intro_draw_subtitle("Demo cancelled.", 0);
        wait_ticks(9UL);
    }
    if (mode != 2) {
        if (pal == NULL) {
            fade_game_palette(0);
        } else {
            fade_out_palette(pal);
        }
    }
    cursor_hide(&g_screen_rect);
    app_draw_backdrop();
    g_suppress_msgs = 0;
    sprite_blit(engine_ctx().assets.hud_overlay_sprite, 0, 0, &g_screen_rect, 16, 0);
    sprite_blit_rle(engine_ctx().assets.hud_frame_sprite, 0x09AFU, g_screen_fb);
    sprite_blit_rle(engine_ctx().assets.bottom_bar_sprite, 0xC51DU, g_screen_fb);
    plat_video_present();
    g_bottom_bar_mode = 0;
    engine_ctx().world.game_in_progress = 0;
    engine_ctx().battle.view_ents_synced = 0;
    world_reset_session();
    engine_ctx().audio.set_midi_loop_track(-1);
    engine_ctx().audio.set_dig_loop_track(-1);
    audio_stop_all();
    if (mode != 0) {
        fade_game_palette(1);
    }
}

/* Clear animation coordinates of active non-hero demo units */
void demo_reset_units(void)
{
    u16 i;
    Unit *u;

    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if ((i8)u->region_idx != -1 && kUnitDefs[u->unit_type].side != 0) {
            u->x = 0;
            u->y = 0;
        }
    }
}

/* Populate temporary unit & card structs and display D&D character/monster card */
void demo_show_unit_card(u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level)
{
    Unit unit_rec;
    DisplayEntity card;
    RectBuf clip;
    u8 lvl;
    u8 cls;
    u32 xp;

    hud_clear_card_bg();
    clip = g_screen_rect;
    clip.y2 = 150;
    sprite_blit(engine_ctx().assets.talkwin_bg, 0, 0, &clip, 16, 0);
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
        unit_rec.trait_flags |= UNIT_TRAIT_FEMALE;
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

    unit_card_draw(&card, pal);
}

/* Scatter random demo city buildings and wandering townsfolk around seed */
void demo_populate_city(u8 reg_idx)
{
    static const u8 bldgs[14] = { 7, 40, 37, 52, 53, 1, 2, 3, 46, 47, 48, 28, 31, 113 };
    static const u8 units[8]  = { 0,  1,  2,  3,  5, 8, 10, 11 };
    i16 dx, dy;
    i16 mx, my;

    for (dy = -20; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = (i16)(engine_ctx().world.map_seed_y + dy);
            mx = (i16)(engine_ctx().world.map_seed_x + dx);
            if (dy > -11 || res_rand_range(3) == 0) {
                if (mx == 0x24 && offscreen_tile_to_map_x(my) == offscreen_tile_to_map_x(0x48)) {
                    continue;
                }
                if ((mx != engine_ctx().world.map_seed_x || my < engine_ctx().world.map_seed_y - 1 || my > engine_ctx().world.map_seed_y + 1) &&
                    render3d_tile_flat(my, mx)) {
                    engine_ctx().world.map_objs[(i32)my * 60 + mx] = (u16)bldgs[res_rand_range(14)];
                    if (res_rand_range(5) == 0) {
                        unit_spawn(my, mx, my, mx, units[res_rand_range(8)], 1, reg_idx);
                    }
                }
            }
        }
    }
}

/* Upgrade all upgradeable buildings in the demo city area by one tier */
void demo_grow_city(void)
{
    i16 dy, dx;
    i16 my, mx;
    u16 obj_idx;
    u8 bldg_id;

    for (dy = -10; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = (i16)(engine_ctx().world.map_seed_y + dy);
            mx = (i16)(engine_ctx().world.map_seed_x + dx);
            if (render3d_tile_flat(my, mx)) {
                obj_idx = engine_ctx().world.map_objs[(i32)my * 60 + mx];
                bldg_id = engine_ctx().world.tile_defs[obj_idx].bldg_id;
                if (kBldgDefs[bldg_id].upgrade_delta != 0) {
                    engine_ctx().world.map_objs[(i32)my * 60 + mx] = (u16)((u16)bldg_id + (u16)kBldgDefs[bldg_id].upgrade_delta);
                }
            }
        }
    }
}

/* Shift intro palette indices 0x50..0x9F up by +0x60 in palette and screen FB */
void intro_remap_palette(u8 *pal)
{
    u32 i;
    u8 c;

    memmove(pal + 0x210, pal + 0xF0, 0xF0);
    for (i = 0; i < 0xFA00U; i++) {
        c = g_screen_fb[i];
        if (c >= 0x50U && c <= 0x9FU) {
            g_screen_fb[i] = (u8)(c + 0x60U);
        }
    }
    plat_video_present();
}

/* Render a subtitle line into the bottom bar (line 0 clears bar with backdrop) */
void intro_draw_subtitle(const char *text, u8 line)
{
    RectBuf bar_rect = { 0, 152, 319, 199, g_screen_fb };
    void *font;

    if (line == 0) {
        sprite_blit_clipped(engine_ctx().assets.backdrop_sprite, 0, 0, &bar_rect, 0);
    }
    g_text_y = (u16)((u16)line * 13U + 158U);
    g_text_x = 11;
    font = res_load(engine_ctx().assets.intro_assets[0]);
    g_vga_fb = g_screen_fb;
    font_draw_clipped(text, font, 319, 0xE0);
    plat_video_present();
    g_msg_start_tick = plat_ticks();
}

/* Render a subtitle line using alternate font mode 1 */
void intro_draw_subtitle_alt(const char *text, u8 line)
{
    void *font;

    g_font_mode = 1;
    g_text_y = (u16)((u16)line * 13U + 156U);
    g_text_x = 11;
    font = res_load(engine_ctx().assets.intro_assets[0]);
    g_vga_fb = g_screen_fb;
    font_draw_clipped(text, font, 319, 0xE0);
    plat_video_present();
    g_msg_start_tick = plat_ticks();
    g_font_mode = 0;
}

/* Run full Stronghold intro movie, self-playing demo showcase & credits */
u8 title_run_screen(void)
{
    u8 pal[768];
    void *raw_pal;
    u8 reg_final;
    u8 reg_kaunas;
    u8 reg_fordor;
    u8 reg_nasher;
    u8 reg_mindark;
    i16 x, y;

    rng_seed(100UL);
    g_party_mode = 0;
    engine_ctx().world.difficulty = 0;
    g_suppress_msgs = 1;
    world_new_game();
    g_suppress_msgs = 0;
    rng_seed(0xDAUL);

    engine_ctx().world.spawn_y = 0x58;
    engine_ctx().world.spawn_x = 0x24;
    reg_nasher = enemy_create_lord(10, 1, 2, 100);
    engine_ctx().world.map_seed_y = engine_ctx().world.spawn_y;
    engine_ctx().world.map_seed_x = engine_ctx().world.spawn_x;
    strcpy(engine_ctx().world.regions[reg_nasher]->name, "Nasher");

    reg_fordor = enemy_create_lord(10, 1, 2, 100);
    strcpy(engine_ctx().world.regions[reg_fordor]->name, "Fordor");

    reg_kaunas = enemy_create_lord(10, 1, 2, 100);
    strcpy(engine_ctx().world.regions[reg_kaunas]->name, "Kaunas");

    demo_populate_city(reg_nasher);

    for (y = -2; y < 3; y++) {
        for (x = -1; x < 1; x++) {
            place_bldg((i16)(y + 0x48), (i16)(x + 0x24), 0, 0xFF);
        }
    }
    place_bldg(0x49, 0x24, 0x40, 0xFF);
    place_bldg(0x47, 0x23, 0x3E, 0xFF);
    place_bldg(0x46, 0x23, 0x26, 0xFF);
    place_bldg(engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0, 0xFF);
    place_bldg((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 0x8C, 0xFF);

    enemy_create_lord(4, 1, 1, 100);
    reg_mindark = enemy_create_lord(0x1A, 1, 1, 100);
    strcpy(engine_ctx().world.regions[reg_mindark]->name, "Mindark");

    unit_spawn(0x48, 0x24, 0x48, 0x24, 1, 1, 1);
    unit_spawn(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    unit_spawn(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    unit_spawn(0x48, 0x24, 0x48, 0x24, 11, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, (i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 10, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, (i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 8, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, (i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 3, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 5), engine_ctx().world.map_seed_x, (i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 10, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 5), engine_ctx().world.map_seed_x, (i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 1, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 5), engine_ctx().world.map_seed_x, (i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 0, 1, 1);
    engine_ctx().world.map_seed_y = (i16)(engine_ctx().world.map_seed_y - 16);

    memset(pal, 0, sizeof(pal));
    plat_video_set_palette(pal);
    gfx_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    plat_video_present();
    res_evict_all();
    audio_play_music(0x89, 0);

    if (video_fli_play(engine_ctx().assets.intro_assets[1], pal, 2) >= 2U) {
        demo_end(3, pal);
        return 1;
    }
    if (demo_wait_abort(0x48UL) >= 2U) {
        demo_end(3, pal);
        return 1;
    }

    fade_out_palette(pal);
    raw_pal = res_load(engine_ctx().assets.title_screens[0]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    sprite_blit_rle(engine_ctx().assets.ssi_logo, 0, g_screen_fb);
    plat_video_present();
    fade_in_palette(pal);
    if (demo_wait_abort(0x48UL) >= 2U) {
        demo_end(3, pal);
        return 1;
    }

    fade_out_palette(pal);
    res_evict_all();
    audio_play_music(0x2E, 3);
    g_suppress_msgs = 1;
    app_draw_backdrop();
    raw_pal = res_load(engine_ctx().assets.pal_entry);
    season_unpack_palette(raw_pal, pal);
    intro_remap_palette(pal);
    gfx_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    plat_video_present();
    if (video_fli_play_intro(0x184, pal) >= 2U) {
        demo_end(3, pal);
        return 1;
    }
    if (demo_wait_abort(0x10UL) >= 2U) {
        demo_end(3, pal);
        return 1;
    }

    fade_out_palette(pal);
    app_draw_backdrop();
    menu_redraw_world();
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    demo_position_entities();
    intro_draw_subtitle("A new land lies before you. Choose carefully", 0);
    intro_draw_subtitle("where you settle.", 1);
    fade_game_palette(1);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(50) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    engine_ctx().world.map_seed_y = (i16)(engine_ctx().world.map_seed_y + 4);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(50) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    engine_ctx().world.map_seed_y = (i16)(engine_ctx().world.map_seed_y + 4);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(50) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    engine_ctx().world.map_seed_y = (i16)(engine_ctx().world.map_seed_y + 4);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    intro_draw_subtitle("Your goal: Create a thriving community.", 0);
    intro_draw_subtitle("Balance building, money, and food production", 1);
    intro_draw_subtitle("to keep your people happy.", 2);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(50) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    engine_ctx().world.map_seed_y = (i16)(engine_ctx().world.map_seed_y + 4);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(75) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_game_palette(0);
    intro_draw_subtitle("Your world will be filled with a full range", 0);
    intro_draw_subtitle("of official D&D@ game characters.", 1);
    demo_show_unit_card(0, reg_nasher, 0, pal, 0);
    cursor_show(&g_screen_rect);
    engine_ctx().cursor.enabled = 0;
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(60UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    demo_show_unit_card(3, reg_fordor, 1, pal, 0);
    cursor_show(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(50UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    demo_show_unit_card(8, reg_kaunas, 1, pal, 0);
    cursor_show(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(50UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    demo_show_unit_card(1, reg_kaunas, 0, pal, 12);
    cursor_show(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(50UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    intro_draw_subtitle("You are not alone in this pristine land.", 0);
    intro_draw_subtitle("Official D&D@ game monsters will fight to", 1);
    intro_draw_subtitle("destroy your city.", 2);
    demo_show_unit_card(0x15, reg_mindark, 1, pal, 0);
    cursor_show(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(50UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    demo_show_unit_card(0x24, reg_mindark, 1, pal, 0);
    cursor_show(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(50UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    demo_show_unit_card(0x0E, reg_mindark, 1, pal, 0);
    cursor_show(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(50UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    menu_redraw_world();
    engine_ctx().world.map_seed_y = 0x68;
    engine_ctx().world.map_seed_x = 0x10;
    place_bldg(0x68, 0x10, 0, 0xFF);
    place_bldg((i16)(engine_ctx().world.map_seed_y - 1), engine_ctx().world.map_seed_x, 0x86, 0xFF);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 2), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x0D, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 2), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x21, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 2), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x16, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y - 2), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x07, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x01, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x01, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x00, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x00, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x03, 1, 1);
    unit_spawn((i16)(engine_ctx().world.map_seed_y + 1), engine_ctx().world.map_seed_x, engine_ctx().world.map_seed_y, engine_ctx().world.map_seed_x, 0x05, 1, 1);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    intro_draw_subtitle("Force and fury meet magic spells as battles", 0);
    intro_draw_subtitle("play out in the courtyards of mighty castles.", 1);
    fade_game_palette(1);
    if (demo_wait_ticks(160) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    fade_game_palette(0);
    cursor_hide(&g_screen_rect);
    demo_reset_units();
    engine_ctx().world.map_seed_y = 0x58;
    engine_ctx().world.map_seed_x = 0x24;
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    intro_draw_subtitle("Your people will fight bravely and work", 0);
    intro_draw_subtitle("hard. Your city will grow...", 1);
    fade_game_palette(1);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(50) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    demo_grow_city();
    intro_draw_subtitle("and grow...", 2);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(50) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    demo_grow_city();
    intro_draw_subtitle("                     and grow...", 2);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(100) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_game_palette(0);
    intro_draw_subtitle("But beware the evil Mindark, whose", 0);
    intro_draw_subtitle("hordes destroyed your homeland long ago.", 1);
    demo_show_unit_card(0x29, reg_mindark, 1, pal, 0);
    cursor_show(&g_screen_rect);
    engine_ctx().cursor.enabled = 0;
    if (wait_ticks(120UL) >= 2U) {
        demo_end(1, pal);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_out_palette(pal);
    if (cutscene_show_promotion(4, "", "", 2) >= 2U) {
        demo_end(2, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    engine_ctx().world.spawn_y = 0x58;
    engine_ctx().world.spawn_x = 0x1E;
    reg_final = enemy_create_lord(11, 1, 2, 100);
    engine_ctx().world.map_seed_y = engine_ctx().world.spawn_y;
    engine_ctx().world.map_seed_x = (i16)(engine_ctx().world.spawn_x + 2);
    demo_populate_city(reg_nasher);
    place_bldg((i16)(engine_ctx().world.map_seed_y - 1), (i16)(engine_ctx().world.map_seed_x - 2), 0, reg_final);
    place_bldg(engine_ctx().world.map_seed_y,            (i16)(engine_ctx().world.map_seed_x - 2), 0, reg_final);
    place_bldg((i16)(engine_ctx().world.map_seed_y + 1), (i16)(engine_ctx().world.map_seed_x - 2), 0, reg_final);
    place_bldg((i16)(engine_ctx().world.map_seed_y - 2), (i16)(engine_ctx().world.map_seed_x - 2), 0x8B, reg_final);
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    fade_game_palette(1);
    intro_draw_subtitle("If you lead with wisdom and cunning...", 0);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(60) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    engine_ctx().world.map_seed_x--;
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    cursor_hide(&g_screen_rect);
    intro_draw_subtitle("If you fight with valor and guile...", 1);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(60) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    engine_ctx().world.map_seed_x--;
    engine_ctx().battle.view_ents_synced = 0;
    view_rebuild_screen(0);
    cursor_hide(&g_screen_rect);
    intro_draw_subtitle("You will truly be master of your...", 2);
    cursor_show(&g_screen_rect);
    if (demo_wait_ticks(60) >= 2U) {
        demo_end(1, NULL);
        return 1;
    }

    cursor_hide(&g_screen_rect);
    fade_game_palette(0);
    gfx_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    plat_video_present();
    world_free_temp_buffers();
    if (video_fli_play(engine_ctx().assets.intro_assets[2], pal, 4) >= 2U) {
        demo_end(3, pal);
        return 1;
    }
    g_msg_start_tick = plat_ticks();
    if (demo_wait_abort(0x30UL) >= 2U) {
        demo_end(3, pal);
        return 1;
    }

    /* Credits screen 1 (cred01.lbm) */
    fade_out_palette(pal);
    raw_pal = res_load(engine_ctx().assets.scene_sprites[28]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    sprite_blit_rle(engine_ctx().assets.title_screens[2], 0, g_screen_fb);
    plat_video_present();
    fade_in_palette(pal);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(180UL) >= 2U) {
        demo_end(3, pal);
        return 1;
    }

    /* Credits screen 2 (cred02.lbm) */
    fade_out_palette(pal);
    raw_pal = res_load(engine_ctx().assets.scene_sprites[29]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    sprite_blit_rle(engine_ctx().assets.title_screens[3], 0, g_screen_fb);
    plat_video_present();
    fade_in_palette(pal);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(180UL) >= 2U) {
        demo_end(3, pal);
        return 1;
    }

    /* Credits screen 3 (cred03.lbm) */
    fade_out_palette(pal);
    raw_pal = res_load(engine_ctx().assets.scene_sprites[30]);
    memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    sprite_blit_rle(engine_ctx().assets.title_screens[4], 0, g_screen_fb);
    plat_video_present();
    fade_in_palette(pal);
    g_msg_start_tick = plat_ticks();
    if (wait_ticks(180UL) >= 2U) {
        demo_end(3, pal);
        return 1;
    }

    demo_end(0, pal);
    g_suppress_msgs = 0;
    engine_ctx().audio.set_midi_loop_track(-1);
    engine_ctx().audio.set_dig_loop_track(-1);
    return 0;
}

/* Position initial demo display entities & advance 4 animation frames */
void demo_position_entities(void)
{
    i16 i;
    u8 seen_type2;

    seen_type2 = 0;
    for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
        DisplayEntity *ent = &engine_ctx().battle.entities[i];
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
    ent_step_all();
    ent_step_all();
    ent_step_all();
    ent_step_all();
}

} // namespace stronghold
