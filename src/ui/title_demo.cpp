/*
 * title_demo.cpp: TitleDemo — intro movie, interactive self-playing demo,
 *                 character/monster showcase & credits sequence.
 */
#include <cstdio>
#include <cstring>

#include "title_demo.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/* Wait for ticks to elapse; return 2 on ESC/right-click, 1 on Enter/click, 0 on timeout */
u8 TitleDemo::wait_abort(u32 ticks)
{
    u32 start_tick;
    u16 key;

    start_tick = ui_.plat().input.ticks();
    ui_.cursor().busy = 1;
    for (;;) {
        if (ui_.plat().input.kbhit()) {
            key = ui_.hud_input().wait_debug_key();
            if (to_key(key) == Key::Esc) {
                return 2;
            }
            if (to_key(key) == Key::Enter) {
                return 1;
            }
        }
        if (ui_.cursor().read_buttons() != 0 || ui_.cursor().wait_aborted != 0) {
            if (ui_.cursor().wait_aborted == 0) {
                return 1;
            }
            return 2;
        }
        if (ui_.engine().orders().elapsed_ticks(start_tick) >= ticks) {
            return 0;
        }
        ui_.plat().input.idle();
    }
}

/* Animated demo wait loop; steps map animations while polling for abort */
u8 TitleDemo::wait_ticks(u8 ticks)
{
    u8 hid;
    u8 key;

    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    ui_.cursor().wait_aborted = 0;
    if (ui_.cursor().busy != 0) {
        ui_.cursor().show(&ui_.hud().screen_rect);
        hid = 1;
    } else {
        hid = 0;
    }

    while (ui_.hud_input().check_input() != 0) {
        ui_.plat().input.idle();
    }

    for (;;) {
        u32 now = ui_.plat().input.ticks();
        if (now != ui_.hud_input().last_anim_tick) {
            ui_.hud_input().last_anim_tick = now;
            ui_.hud_input().step_anim_tick();
        }
        key = ui_.hud_input().check_input();
        if (key != 0) {
            break;
        }
        if (ui_.engine().orders().elapsed_ticks(ui_.msg_wait().msg_start_tick) >= static_cast<u32>(ticks)) {
            break;
        }
        ui_.plat().input.idle();
    }

    if (hid) {
        ui_.cursor().hide(&ui_.hud().screen_rect);
    }
    return key;
}

/* Tear down demo state, restore main menu backdrop & stop music */
void TitleDemo::end_demo(char mode, u8 *pal)
{
    if (mode != 0 && mode != 3) {
        draw_subtitle("Demo cancelled.", 0);
        ui_.msg_wait().wait_ticks(9UL);
    }
    if (mode != 2) {
        if (pal == nullptr) {
            ui_.cutscenes().fade_game_palette(0);
        } else {
            ui_.cutscenes().fade_out_palette(pal);
        }
    }
    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.renderer().hud().draw_backdrop();
    ui_.engine().config_mut().suppress_msgs = 0;
    ui_.renderer().blitter().blit(ui_.assets().hud_overlay_sprite, 0, 0, &ui_.hud().screen_rect, 16, 0);
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_frame_sprite, 0x09AFU, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().bottom_bar_sprite, 0xC51DU, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.hud().bottom_bar_mode = 0;
    ui_.engine().world_mut().game_in_progress = 0;
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.engine().world_gen().reset_session();
    ui_.audio().set_midi_loop_track(-1);
    ui_.audio().set_dig_loop_track(-1);
    ui_.stop_audio();
    if (mode != 0) {
        ui_.cutscenes().fade_game_palette(1);
    }
}

/* Clear animation coordinates of active non-hero demo units */
void TitleDemo::reset_units()
{
    WorldState &world = ui_.engine().world_mut();
    for (u16 i = 0; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (static_cast<i8>(u->region_idx) != -1 && kUnitDefs[u->unit_type].side != 0) {
            u->x = 0;
            u->y = 0;
        }
    }
}

/* Populate temporary unit & card structs and display D&D character/monster card */
void TitleDemo::show_unit_card(u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level)
{
    Unit unit_rec;
    DisplayEntity card;
    RectBuf clip;
    u8 lvl;
    u8 cls;
    u32 xp;

    ui_.plat().video.set_truecolor_rect(0, 0, 0, 0, false);
    ui_.hud_input().clear_card_bg();
    clip = ui_.hud().screen_rect;
    clip.y2 = 150;
    ui_.renderer().blitter().blit(ui_.assets().talkwin_bg, 0, 0, &clip, 16, 0);
    std::memset(&card, 0, sizeof(card));
    std::memset(&unit_rec, 0, sizeof(unit_rec));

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
        card.cur_hp = static_cast<u8>(card.cur_hp + static_cast<u8>(level * 3U));
    } else {
        lvl = kUnitDefs[unit_id].base_level;
    }
    unit_rec.level = lvl;
    card.max_hp = card.cur_hp;

    cls = static_cast<u8>(kUnitDefs[unit_id].char_class);
    if (static_cast<i8>(cls) == -1) {
        xp = kXpTables[0][lvl - 1];
    } else {
        xp = kXpTables[cls][lvl - 1];
    }
    if (xp == 0UL) {
        xp = 100UL;
    }
    unit_rec.xp = xp;

    ui_.unit_card().draw(&card, pal);
}

/* Scatter random demo city buildings and wandering townsfolk around seed */
void TitleDemo::populate_city(u8 reg_idx)
{
    static constexpr u8 bldgs[14] = { 7, 40, 37, 52, 53, 1, 2, 3, 46, 47, 48, 28, 31, 113 };
    static constexpr u8 units[8]  = { 0,  1,  2,  3,  5, 8, 10, 11 };
    WorldState &world = ui_.engine().world_mut();
    i16 dx, dy;
    i16 mx, my;

    for (dy = -20; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = static_cast<i16>(world.map_seed_y + dy);
            mx = static_cast<i16>(world.map_seed_x + dx);
            if (dy > -11 || ui_.engine().rand_range(3) == 0) {
                if (mx == 0x24 && BattleSim::tile_to_map_x(my) == BattleSim::tile_to_map_x(0x48)) {
                    continue;
                }
                if ((mx != world.map_seed_x || my < world.map_seed_y - 1 || my > world.map_seed_y + 1) &&
                    world.map.is_flat(my, mx, &world.flat_fail_reason)) {
                    world.map.set_obj(my, mx, static_cast<u16>(bldgs[ui_.engine().rand_range(14)]));
                    if (ui_.engine().rand_range(5) == 0) {
                        ui_.engine().units().spawn(my, mx, my, mx, units[ui_.engine().rand_range(8)], 1, reg_idx);
                    }
                }
            }
        }
    }
}

/* Upgrade all upgradeable buildings in the demo city area by one tier */
void TitleDemo::grow_city()
{
    WorldState &world = ui_.engine().world_mut();
    i16 dy, dx;
    i16 my, mx;
    u16 obj_idx;
    u8 bldg_id;

    for (dy = -10; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = static_cast<i16>(world.map_seed_y + dy);
            mx = static_cast<i16>(world.map_seed_x + dx);
            if (world.map.is_flat(my, mx, &world.flat_fail_reason)) {
                obj_idx = world.map.obj(my, mx);
                bldg_id = world.tile_defs[obj_idx].bldg_id;
                if (kBldgDefs[bldg_id].upgrade_delta != 0) {
                    world.map.set_obj(my, mx, static_cast<u16>(static_cast<u16>(bldg_id) + static_cast<u16>(kBldgDefs[bldg_id].upgrade_delta)));
                }
            }
        }
    }
}

/* Shift intro palette indices 0x50..0x9F up by +0x60 in palette and screen FB */
void TitleDemo::remap_palette(u8 *pal)
{
    u32 i;
    u8 c;

    std::memmove(pal + 0x210, pal + 0xF0, 0xF0);
    for (i = 0; i < 0xFA00U; i++) {
        c = ui_.screen_fb()[i];
        if (c >= 0x50U && c <= 0x9FU) {
            ui_.screen_fb()[i] = static_cast<u8>(c + 0x60U);
        }
    }
    ui_.plat().video.present();
}

/* Render a subtitle line into the bottom bar (line 0 clears bar with backdrop) */
void TitleDemo::draw_subtitle(const char *text, u8 line)
{
    RectBuf bar_rect = { 0, 152, 319, 199, ui_.screen_fb() };
    void *font;

    if (line == 0) {
        ui_.renderer().blitter().blit_clipped(ui_.assets().backdrop_sprite, 0, 0, &bar_rect, 0);
    }
    ui_.hud().text_y = static_cast<u16>(static_cast<u16>(line) * 13U + 158U);
    ui_.hud().text_x = 11;
    font = ui_.assets().load(ui_.assets().intro_assets[0]);
    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.renderer().font().draw_clipped(text, font, 319, 0xE0);
    ui_.plat().video.present();
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
}

/* Render a subtitle line using alternate font mode 1 */
void TitleDemo::draw_subtitle_alt(const char *text, u8 line)
{
    void *font;

    ui_.hud().font_mode = 1;
    ui_.hud().text_y = static_cast<u16>(static_cast<u16>(line) * 13U + 156U);
    ui_.hud().text_x = 11;
    font = ui_.assets().load(ui_.assets().intro_assets[0]);
    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.renderer().font().draw_clipped(text, font, 319, 0xE0);
    ui_.plat().video.present();
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    ui_.hud().font_mode = 0;
}

/* Run full Stronghold intro movie, self-playing demo showcase & credits */
u8 TitleDemo::run_screen()
{
    WorldState &world = ui_.engine().world_mut();
    u8 pal[768];
    void *raw_pal;
    u8 reg_final;
    u8 reg_kaunas;
    u8 reg_fordor;
    u8 reg_nasher;
    u8 reg_mindark;
    i16 x, y;

    ui_.engine().rng().seed(100UL);
    ui_.hud_input().party_mode = 0;
    world.difficulty = 0;
    ui_.engine().config_mut().suppress_msgs = 1;
    ui_.engine().world_gen().new_game();
    ui_.engine().config_mut().suppress_msgs = 0;
    ui_.engine().rng().seed(0xDAUL);

    world.spawn_y = 0x58;
    world.spawn_x = 0x24;
    reg_nasher = ui_.engine().ai().create_enemy_lord(10, 1, 2, 100);
    world.map_seed_y = world.spawn_y;
    world.map_seed_x = world.spawn_x;
    std::strcpy(world.regions[reg_nasher]->name, "Nasher");

    reg_fordor = ui_.engine().ai().create_enemy_lord(10, 1, 2, 100);
    std::strcpy(world.regions[reg_fordor]->name, "Fordor");

    reg_kaunas = ui_.engine().ai().create_enemy_lord(10, 1, 2, 100);
    std::strcpy(world.regions[reg_kaunas]->name, "Kaunas");

    populate_city(reg_nasher);

    for (y = -2; y < 3; y++) {
        for (x = -1; x < 1; x++) {
            ui_.engine().construction().place_bldg(static_cast<i16>(y + 0x48), static_cast<i16>(x + 0x24), 0, 0xFF);
        }
    }
    ui_.engine().construction().place_bldg(0x49, 0x24, 0x40, 0xFF);
    ui_.engine().construction().place_bldg(0x47, 0x23, 0x3E, 0xFF);
    ui_.engine().construction().place_bldg(0x46, 0x23, 0x26, 0xFF);
    ui_.engine().construction().place_bldg(world.map_seed_y, world.map_seed_x, 0, 0xFF);
    ui_.engine().construction().place_bldg(static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 0x8C, 0xFF);

    ui_.engine().ai().create_enemy_lord(4, 1, 1, 100);
    reg_mindark = ui_.engine().ai().create_enemy_lord(0x1A, 1, 1, 100);
    std::strcpy(world.regions[reg_mindark]->name, "Mindark");

    ui_.engine().units().spawn(0x48, 0x24, 0x48, 0x24, 1, 1, 1);
    ui_.engine().units().spawn(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    ui_.engine().units().spawn(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    ui_.engine().units().spawn(0x48, 0x24, 0x48, 0x24, 11, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 10, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 8, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 3, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 5), world.map_seed_x, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 10, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 5), world.map_seed_x, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 1, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 5), world.map_seed_x, static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 0, 1, 1);
    world.map_seed_y = static_cast<i16>(world.map_seed_y - 16);

    std::memset(pal, 0, sizeof(pal));
    ui_.plat().video.set_palette(pal);
    gfx_fill_rect(0, 0, 319, 199, 0, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.assets().evict_all();
    ui_.play_music(0x89, 0);

    if (ui_.fli().play(ui_.assets().intro_assets[1], pal, 2) >= 2U) {
        end_demo(3, pal);
        return 1;
    }
    if (wait_abort(0x48UL) >= 2U) {
        end_demo(3, pal);
        return 1;
    }

    ui_.cutscenes().fade_out_palette(pal);
    raw_pal = ui_.assets().load(ui_.assets().title_screens[0]);
    std::memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().ssi_logo, 0, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.cutscenes().fade_in_palette(pal);
    if (wait_abort(0x48UL) >= 2U) {
        end_demo(3, pal);
        return 1;
    }

    ui_.cutscenes().fade_out_palette(pal);
    ui_.assets().evict_all();
    ui_.play_music(0x2E, 3);
    ui_.engine().config_mut().suppress_msgs = 1;
    ui_.renderer().hud().draw_backdrop();
    raw_pal = ui_.assets().load(ui_.assets().pal_entry);
    ui_.renderer().palette().unpack_season_palette(raw_pal, pal);
    remap_palette(pal);
    gfx_fill_rect(0, 0, 319, 199, 0, ui_.screen_fb());
    ui_.plat().video.present();
    if (ui_.fli().play_intro(0x184, pal) >= 2U) {
        end_demo(3, pal);
        return 1;
    }
    if (wait_abort(0x10UL) >= 2U) {
        end_demo(3, pal);
        return 1;
    }

    ui_.cutscenes().fade_out_palette(pal);
    ui_.renderer().hud().draw_backdrop();
    ui_.menu().redraw_world();
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    position_entities();
    draw_subtitle("A new land lies before you. Choose carefully", 0);
    draw_subtitle("where you settle.", 1);
    ui_.cutscenes().fade_game_palette(1);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(50) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    world.map_seed_y = static_cast<i16>(world.map_seed_y + 4);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(50) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    world.map_seed_y = static_cast<i16>(world.map_seed_y + 4);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(50) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    world.map_seed_y = static_cast<i16>(world.map_seed_y + 4);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    draw_subtitle("Your goal: Create a thriving community.", 0);
    draw_subtitle("Balance building, money, and food production", 1);
    draw_subtitle("to keep your people happy.", 2);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(50) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    world.map_seed_y = static_cast<i16>(world.map_seed_y + 4);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(75) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_game_palette(0);
    draw_subtitle("Your world will be filled with a full range", 0);
    draw_subtitle("of official D&D@ game characters.", 1);
    show_unit_card(0, reg_nasher, 0, pal, 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.cursor().enabled = 0;
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(60UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    show_unit_card(3, reg_fordor, 1, pal, 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(50UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    show_unit_card(8, reg_kaunas, 1, pal, 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(50UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    show_unit_card(1, reg_kaunas, 0, pal, 12);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(50UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    draw_subtitle("You are not alone in this pristine land.", 0);
    draw_subtitle("Official D&D@ game monsters will fight to", 1);
    draw_subtitle("destroy your city.", 2);
    show_unit_card(0x15, reg_mindark, 1, pal, 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(50UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    show_unit_card(0x24, reg_mindark, 1, pal, 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(50UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    show_unit_card(0x0E, reg_mindark, 1, pal, 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(50UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    ui_.menu().redraw_world();
    world.map_seed_y = 0x68;
    world.map_seed_x = 0x10;
    ui_.engine().construction().place_bldg(0x68, 0x10, 0, 0xFF);
    ui_.engine().construction().place_bldg(static_cast<i16>(world.map_seed_y - 1), world.map_seed_x, 0x86, 0xFF);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x0D, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x21, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x16, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y - 2), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x07, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y + 1), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x01, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y + 1), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x01, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y + 1), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x00, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y + 1), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x00, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y + 1), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x03, 1, 1);
    ui_.engine().units().spawn(static_cast<i16>(world.map_seed_y + 1), world.map_seed_x, world.map_seed_y, world.map_seed_x, 0x05, 1, 1);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    draw_subtitle("Force and fury meet magic spells as battles", 0);
    draw_subtitle("play out in the courtyards of mighty castles.", 1);
    ui_.cutscenes().fade_game_palette(1);
    if (wait_ticks(160) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cutscenes().fade_game_palette(0);
    ui_.cursor().hide(&ui_.hud().screen_rect);
    reset_units();
    world.map_seed_y = 0x58;
    world.map_seed_x = 0x24;
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    draw_subtitle("Your people will fight bravely and work", 0);
    draw_subtitle("hard. Your city will grow...", 1);
    ui_.cutscenes().fade_game_palette(1);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(50) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    grow_city();
    draw_subtitle("and grow...", 2);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(50) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    grow_city();
    draw_subtitle("                     and grow...", 2);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(100) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_game_palette(0);
    draw_subtitle("But beware the evil Mindark, whose", 0);
    draw_subtitle("hordes destroyed your homeland long ago.", 1);
    show_unit_card(0x29, reg_mindark, 1, pal, 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    ui_.cursor().enabled = 0;
    if (ui_.msg_wait().wait_ticks(120UL) >= 2U) {
        end_demo(1, pal);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_out_palette(pal);
    if (ui_.cutscenes().show_promotion(4, "", "", 2) >= 2U) {
        end_demo(2, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    world.spawn_y = 0x58;
    world.spawn_x = 0x1E;
    reg_final = ui_.engine().ai().create_enemy_lord(11, 1, 2, 100);
    world.map_seed_y = world.spawn_y;
    world.map_seed_x = static_cast<i16>(world.spawn_x + 2);
    populate_city(reg_nasher);
    ui_.engine().construction().place_bldg(static_cast<i16>(world.map_seed_y - 1), static_cast<i16>(world.map_seed_x - 2), 0, reg_final);
    ui_.engine().construction().place_bldg(world.map_seed_y,                       static_cast<i16>(world.map_seed_x - 2), 0, reg_final);
    ui_.engine().construction().place_bldg(static_cast<i16>(world.map_seed_y + 1), static_cast<i16>(world.map_seed_x - 2), 0, reg_final);
    ui_.engine().construction().place_bldg(static_cast<i16>(world.map_seed_y - 2), static_cast<i16>(world.map_seed_x - 2), 0x8B, reg_final);
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cutscenes().fade_game_palette(1);
    draw_subtitle("If you lead with wisdom and cunning...", 0);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(60) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    world.map_seed_x--;
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cursor().hide(&ui_.hud().screen_rect);
    draw_subtitle("If you fight with valor and guile...", 1);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(60) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    world.map_seed_x--;
    ui_.engine().battle_mut().view_ents_synced = 0;
    ui_.view_input().rebuild_screen(0);
    ui_.cursor().hide(&ui_.hud().screen_rect);
    draw_subtitle("You will truly be master of your...", 2);
    ui_.cursor().show(&ui_.hud().screen_rect);
    if (wait_ticks(60) >= 2U) {
        end_demo(1, nullptr);
        return 1;
    }

    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.cutscenes().fade_game_palette(0);
    gfx_fill_rect(0, 0, 319, 199, 0, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.boot().free_temp_buffers();
    if (ui_.fli().play(ui_.assets().intro_assets[2], pal, 4) >= 2U) {
        end_demo(3, pal);
        return 1;
    }
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (wait_abort(0x30UL) >= 2U) {
        end_demo(3, pal);
        return 1;
    }

    /* Credits screen 1 (cred01.lbm) */
    ui_.cutscenes().fade_out_palette(pal);
    raw_pal = ui_.assets().load(ui_.assets().scene_sprites[28]);
    std::memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().title_screens[2], 0, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.cutscenes().fade_in_palette(pal);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(180UL) >= 2U) {
        end_demo(3, pal);
        return 1;
    }

    /* Credits screen 2 (cred02.lbm) */
    ui_.cutscenes().fade_out_palette(pal);
    raw_pal = ui_.assets().load(ui_.assets().scene_sprites[29]);
    std::memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().title_screens[3], 0, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.cutscenes().fade_in_palette(pal);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(180UL) >= 2U) {
        end_demo(3, pal);
        return 1;
    }

    /* Credits screen 3 (cred03.lbm) */
    ui_.cutscenes().fade_out_palette(pal);
    raw_pal = ui_.assets().load(ui_.assets().scene_sprites[30]);
    std::memcpy(pal, raw_pal, sizeof(pal));
    gfx_fill_rect(0, 0, 319, 199, 0, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().title_screens[4], 0, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.cutscenes().fade_in_palette(pal);
    ui_.msg_wait().msg_start_tick = ui_.plat().input.ticks();
    if (ui_.msg_wait().wait_ticks(180UL) >= 2U) {
        end_demo(3, pal);
        return 1;
    }

    end_demo(0, pal);
    ui_.engine().config_mut().suppress_msgs = 0;
    ui_.audio().set_midi_loop_track(-1);
    ui_.audio().set_dig_loop_track(-1);
    return 0;
}

/* Position initial demo display entities & advance 4 animation frames */
void TitleDemo::position_entities()
{
    BattleScene &battle = ui_.engine().battle_mut();
    u8 seen_type2 = 0;

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *ent = &battle.entities[i];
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
    ui_.view_input().ent_step_all();
    ui_.view_input().ent_step_all();
    ui_.view_input().ent_step_all();
    ui_.view_input().ent_step_all();
}

} // namespace stronghold
