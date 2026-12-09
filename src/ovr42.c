/*
 * OVR_42: Intro movie, interactive self-playing demo, character/monster showcase
 *         & credits sequence.
 * Original STRONG.EXE overlay 42 (seg[71], 8,297 bytes, 12 functions).
 */
#include <dos.h>
#include <mem.h>
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Wait for ticks to elapse; return 2 on ESC/right-click, 1 on Enter/click, 0 on timeout */
byte far ovr42_wait_abort(dword ticks)
{
    dword start_tick;
    word key;

    start_tick = *g_bios_ticks;
    g_cursor_busy = 1;
    for (;;) {
        if (ovr00_kbhit()) {
            key = ovr01_wait_debug_key();
            if (key == 0x011B) {
                return 2;
            }
            if (key == 0x1C0D) {
                return 1;
            }
        }
        if (ovr08_read_mouse_buttons() != 0 || g_wait_aborted != 0) {
            if (g_wait_aborted == 0) {
                return 1;
            }
            return 2;
        }
        if (ovr14_elapsed_ticks(start_tick) >= ticks) {
            return 0;
        }
    }
}

/* 0x009b: Animated demo wait loop; steps map animations while polling for abort */
byte far ovr42_demo_wait(byte ticks)
{
    byte hid;
    byte key;

    g_msg_start_tick = *g_bios_ticks;
    g_wait_aborted = 0;
    if (g_cursor_busy != 0) {
        ovr08_show_cursor(&g_screen_rect);
        hid = 1;
    } else {
        hid = 0;
    }

    while (ovr01_check_input() != 0) {
    }

    for (;;) {
        if (*g_bios_ticks != g_last_anim_tick) {
            g_last_anim_tick = *g_bios_ticks;
            ovr01_step_anim_tick();
        }
        key = ovr01_check_input();
        if (key != 0) {
            break;
        }
        if (ovr14_elapsed_ticks(g_msg_start_tick) >= (dword)ticks) {
            break;
        }
    }

    if (hid) {
        ovr08_hide_cursor(&g_screen_rect);
    }
    return key;
}

/* 0x0190: Tear down demo state, restore main menu backdrop & stop music */
void far ovr42_end_demo(char mode, byte far *pal)
{
    if (mode != 0 && mode != 3) {
        ovr42_draw_subtitle("Demo cancelled.", 0);
        ovr02_wait_ticks(9UL);
    }
    if (mode != 2) {
        if (pal == NULL) {
            ovr40_fade_game(0);
        } else {
            ovr40_fade_out(pal);
        }
    }
    ovr08_hide_cursor(&g_screen_rect);
    ovr09_draw_backdrop();
    g_suppress_msgs = 0;
    ovr06_blit(g_hud_overlay_sprite, 0, 0, &g_screen_rect, 16, 0);
    ovr06_blit_rle(g_hud_frame_sprite, 0x09AFU, 0xA000U);
    ovr06_blit_rle(g_bottom_bar_sprite, 0xC51DU, 0xA000U);
    g_bar_state_9016 = 0;
    g_game_in_progress = 0;
    g_world_flag_9096 = 0;
    ovr09_reset_session();
    g_midi_loop_track = -1;
    g_dig_loop_track = -1;
    ovr11_stop_all();
    if (mode != 0) {
        ovr40_fade_game(1);
    }
}

/* 0x02ab: Clear animation coordinates of active non-hero demo units */
void far ovr42_reset_demo_units(void)
{
    word i;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = (byte far *)g_units + i * 0x37;
        if ((signed char)u[0x1a] != -1 && g_unit_defs[u[0x0d]].stats[0] != 0) {
            *(word far *)(u + 0) = 0;
            *(word far *)(u + 2) = 0;
        }
    }
}

/* 0x033e: Populate temporary unit & card structs and display D&D character/monster card */
void far ovr42_show_unit_card(byte unit_id, byte reg_idx, byte is_female, byte far *pal, byte level)
{
    byte unit_rec[0x37];
    byte card[0x34];
    RectSeg clip;
    byte lvl;
    byte cls;
    dword xp;

    ovr01_clear_card_bg();
    memcpy(&clip, &g_screen_rect, sizeof(RectSeg));
    clip.y2 = 150;
    ovr06_blit(g_res_8b85, 0, 0, &clip, 16, 0);
    memset(card, 0, sizeof(card));
    memset(unit_rec, 0, sizeof(unit_rec));

    *(UnitDef far **)(card + 0x1d) = &g_unit_defs[unit_id];
    *(byte far **)(card + 0x17) = unit_rec;
    unit_rec[0x0d] = unit_id;
    unit_rec[0x0e] = 1;
    unit_rec[0x1a] = reg_idx;
    card[0x2f] = g_unit_defs[unit_id].stats[0];
    card[0x21] = g_unit_defs[unit_id].extra[0x0f];

    if (is_female != 0) {
        *(word *)(unit_rec + 0x16) |= 1;
    }

    if (level != 0) {
        lvl = level;
        card[0x21] = (byte)(card[0x21] + (byte)(level * 3));
    } else {
        lvl = g_unit_defs[unit_id].extra[0x17];
    }
    unit_rec[0x0f] = lvl;
    card[0x22] = card[0x21];

    cls = g_unit_defs[unit_id].extra[0x1a];
    if ((signed char)cls == -1) {
        xp = g_xp_tables[0][lvl - 1];
    } else {
        xp = g_xp_tables[cls][lvl - 1];
    }
    if (xp == 0) {
        xp = 100UL;
    }
    *(dword *)(unit_rec + 0x10) = xp;

    ovr33_draw_unit_card(card, pal);
}

/* 0x04f2: Scatter random demo city buildings and wandering townsfolk around seed */
void far ovr42_populate_demo_city(byte reg_idx)
{
    byte bldgs[14] = { 7, 40, 37, 52, 53, 1, 2, 3, 46, 47, 48, 28, 31, 113 };
    byte units[8]  = { 0,  1,  2,  3,  5, 8, 10, 11 };
    int dx, dy;
    int mx, my;

    for (dy = -20; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = g_map_seed_y + dy;
            mx = g_map_seed_x + dx;
            if (dy > -11 || ovr17_rand_range(3) == 0) {
                if (mx == 0x24 && ovr24_tile_to_map_x(my) == ovr24_tile_to_map_x(0x48)) {
                    continue;
                }
                if ((mx != g_map_seed_x || my < g_map_seed_y - 1 || my > g_map_seed_y + 1) &&
                    ovr10_tile_flat(my, mx)) {
                    g_map_objs[my * 60 + mx] = (word)bldgs[ovr17_rand_range(14)];
                    if (ovr17_rand_range(5) == 0) {
                        ovr15_spawn_unit(my, mx, my, mx, units[ovr17_rand_range(8)], 1, reg_idx);
                    }
                }
            }
        }
    }
}

/* 0x0643: Upgrade all upgradeable buildings in the demo city area by one tier */
void far ovr42_grow_demo_city(void)
{
    int dy, dx;
    int my, mx;
    word obj_idx;
    byte bldg_id;

    for (dy = -10; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = g_map_seed_y + dy;
            mx = g_map_seed_x + dx;
            if (ovr10_tile_flat(my, mx)) {
                obj_idx = g_map_objs[my * 60 + mx];
                bldg_id = g_tile_defs[obj_idx * 9];
                if (g_bldg_defs[bldg_id].props[0x10] != 0) {
                    g_map_objs[my * 60 + mx] = (word)bldg_id + (word)g_bldg_defs[bldg_id].props[0x10];
                }
            }
        }
    }
}

/* 0x0736: Shift intro palette indices 0x50..0x9F up by +0x60 in palette and VGA RAM */
void far ovr42_remap_intro_pal(byte far *pal)
{
    word i;
    byte c;

    memmove(pal + 0x210, pal + 0xf0, 0xf0);
    for (i = 0; i < 0xFA00U; i++) {
        c = ((byte far *)MK_FP(0xA000U, 0))[i];
        if (c >= 0x50 && c <= 0x9F) {
            ((byte far *)MK_FP(0xA000U, 0))[i] = (byte)(c + 0x60);
        }
    }
}

/* 0x078f: Render a subtitle line into the bottom bar (line 0 clears bar with backdrop) */
void far ovr42_draw_subtitle(char far *text, byte line)
{
    RectSeg bar_rect = { 0, 152, 319, 199, 0xA000U };
    void far *font;

    if (line == 0) {
        ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &bar_rect, 0);
    }
    g_text_y = (word)line * 13U + 158U;
    g_text_x = 11;
    font = ovr17_load_res(g_res_937c[0]);
    g_vga_seg = 0xA000U;
    ovr02_draw_clipped(text, font, 319, 0xE0);
    g_msg_start_tick = *g_bios_ticks;
}

/* 0x0850: Render a subtitle line using alternate font mode 1 */
void far ovr42_draw_subtitle_alt(char far *text, byte line)
{
    void far *font;

    g_font_mode = 1;
    g_text_y = (word)line * 13U + 156U;
    g_text_x = 11;
    font = ovr17_load_res(g_res_937c[0]);
    ovr02_draw_clipped(text, font, 319, 0xE0);
    g_msg_start_tick = *g_bios_ticks;
    g_font_mode = 0;
}

/* 0x08df: Run full Stronghold intro movie, self-playing demo showcase & credits */
byte far ovr42_title_screen(void)
{
    byte pal[768];
    void far *raw_pal;
    byte reg_final;
    byte reg_kaunas;
    byte reg_fordor;
    byte reg_nasher;
    byte reg_mindark;
    int x, y;

    rng_seed(100UL);
    g_party_mode = 0;
    g_difficulty = 0;
    g_suppress_msgs = 1;
    ovr09_new_game_world();
    g_suppress_msgs = 0;
    rng_seed(0xDAUL);

    g_spawn_y = 0x58;
    g_spawn_x = 0x24;
    reg_nasher = ovr30_create_lord(10, 1, 2, 100);
    g_map_seed_y = g_spawn_y;
    g_map_seed_x = g_spawn_x;
    strcpy((char far *)g_temp_allocs[reg_nasher], "Nasher");

    reg_fordor = ovr30_create_lord(10, 1, 2, 100);
    strcpy((char far *)g_temp_allocs[reg_fordor], "Fordor");

    reg_kaunas = ovr30_create_lord(10, 1, 2, 100);
    strcpy((char far *)g_temp_allocs[reg_kaunas], "Kaunas");

    ovr42_populate_demo_city(reg_nasher);

    for (y = -2; y < 3; y++) {
        for (x = -1; x < 1; x++) {
            ovr18_place_bldg(y + 0x48, x + 0x24, 0, 0xFF);
        }
    }
    ovr18_place_bldg(0x49, 0x24, 0x40, 0xFF);
    ovr18_place_bldg(0x47, 0x23, 0x3E, 0xFF);
    ovr18_place_bldg(0x46, 0x23, 0x26, 0xFF);
    ovr18_place_bldg(g_map_seed_y, g_map_seed_x, 0, 0xFF);
    ovr18_place_bldg(g_map_seed_y - 1, g_map_seed_x, 0x8C, 0xFF);

    ovr30_create_lord(4, 1, 1, 100);
    reg_mindark = ovr30_create_lord(0x1A, 1, 1, 100);
    strcpy((char far *)g_temp_allocs[reg_mindark], "Mindark");

    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 1, 1, 1);
    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 11, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 1, g_map_seed_x, g_map_seed_y - 1, g_map_seed_x, 10, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 1, g_map_seed_x, g_map_seed_y - 1, g_map_seed_x, 8, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 1, g_map_seed_x, g_map_seed_y - 1, g_map_seed_x, 3, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 5, g_map_seed_x, g_map_seed_y - 1, g_map_seed_x, 10, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 5, g_map_seed_x, g_map_seed_y - 1, g_map_seed_x, 1, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 5, g_map_seed_x, g_map_seed_y - 1, g_map_seed_x, 0, 1, 1);
    g_map_seed_y -= 16;

    memset(pal, 0, sizeof(pal));
    ovr00_set_palette(pal);
    ovr00_fill_rect(0, 0, 319, 199, 0, 0xA000U);
    ovr17_evict_all();
    ovr11_play_music(0x89, 0);

    if (ovr43_play_fli(g_res_937c[1], pal, 2) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }
    if (ovr42_wait_abort(0x48UL) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_res_9358[0]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, 0xA000U);
    ovr06_blit_rle(g_res_9374, 0, 0xA000U);
    ovr40_fade_in(pal);
    if (ovr42_wait_abort(0x48UL) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    ovr40_fade_out(pal);
    ovr17_evict_all();
    ovr11_play_music(0x2E, 3);
    g_suppress_msgs = 1;
    ovr09_draw_backdrop();
    raw_pal = ovr17_load_res(g_pal_entry);
    ovr37_unpack_palette(raw_pal, pal);
    ovr42_remap_intro_pal(pal);
    ovr00_fill_rect(0, 0, 319, 199, 0, 0xA000U);
    if (ovr43_play_intro_anim(0x184, pal) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }
    if (ovr42_wait_abort(0x10UL) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    ovr40_fade_out(pal);
    ovr09_draw_backdrop();
    ovr28_redraw_world();
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr42_position_demo_entities();
    ovr42_draw_subtitle("A new land lies before you. Choose carefully", 0);
    ovr42_draw_subtitle("where you settle.", 1);
    ovr40_fade_game(1);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y += 4;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y += 4;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y += 4;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr42_draw_subtitle("Your goal: Create a thriving community.", 0);
    ovr42_draw_subtitle("Balance building, money, and food production", 1);
    ovr42_draw_subtitle("to keep your people happy.", 2);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y += 4;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(75) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_game(0);
    ovr42_draw_subtitle("Your world will be filled with a full range", 0);
    ovr42_draw_subtitle("of official D&D@ game characters.", 1);
    ovr42_show_unit_card(0, reg_nasher, 0, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_cursor_enabled = 0;
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(60UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(3, reg_fordor, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(50UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(8, reg_kaunas, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(50UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(1, reg_kaunas, 0, pal, 12);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(50UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_draw_subtitle("You are not alone in this pristine land.", 0);
    ovr42_draw_subtitle("Official D&D@ game monsters will fight to", 1);
    ovr42_draw_subtitle("destroy your city.", 2);
    ovr42_show_unit_card(0x15, reg_mindark, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(50UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(0x24, reg_mindark, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(50UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(0x0E, reg_mindark, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(50UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr28_redraw_world();
    g_map_seed_y = 0x68;
    g_map_seed_x = 0x10;
    ovr18_place_bldg(0x68, 0x10, 0, 0xFF);
    ovr18_place_bldg(g_map_seed_y - 1, g_map_seed_x, 0x86, 0xFF);
    ovr15_spawn_unit(g_map_seed_y - 2, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x0D, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 2, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x21, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 2, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x16, 1, 1);
    ovr15_spawn_unit(g_map_seed_y - 2, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x07, 1, 1);
    ovr15_spawn_unit(g_map_seed_y + 1, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x01, 1, 1);
    ovr15_spawn_unit(g_map_seed_y + 1, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x01, 1, 1);
    ovr15_spawn_unit(g_map_seed_y + 1, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x00, 1, 1);
    ovr15_spawn_unit(g_map_seed_y + 1, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x00, 1, 1);
    ovr15_spawn_unit(g_map_seed_y + 1, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x03, 1, 1);
    ovr15_spawn_unit(g_map_seed_y + 1, g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x05, 1, 1);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr42_draw_subtitle("Force and fury meet magic spells as battles", 0);
    ovr42_draw_subtitle("play out in the courtyards of mighty castles.", 1);
    ovr40_fade_game(1);
    if (ovr42_demo_wait(160) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr40_fade_game(0);
    ovr08_hide_cursor(&g_screen_rect);
    ovr42_reset_demo_units();
    g_map_seed_y = 0x58;
    g_map_seed_x = 0x24;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr42_draw_subtitle("Your people will fight bravely and work", 0);
    ovr42_draw_subtitle("hard. Your city will grow...", 1);
    ovr40_fade_game(1);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr42_grow_demo_city();
    ovr42_draw_subtitle("and grow...", 2);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr42_grow_demo_city();
    ovr42_draw_subtitle("                     and grow...", 2);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(100) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_game(0);
    ovr42_draw_subtitle("But beware the evil Mindark, whose", 0);
    ovr42_draw_subtitle("hordes destroyed your homeland long ago.", 1);
    ovr42_show_unit_card(0x29, reg_mindark, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_cursor_enabled = 0;
    if (ovr02_wait_ticks(120UL) >= 2) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    if (ovr40_show_promotion(4, "", "", 2) >= 2) {
        ovr42_end_demo(2, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_spawn_y = 0x58;
    g_spawn_x = 0x1E;
    reg_final = ovr30_create_lord(11, 1, 2, 100);
    g_map_seed_y = g_spawn_y;
    g_map_seed_x = g_spawn_x + 2;
    ovr42_populate_demo_city(reg_nasher);
    ovr18_place_bldg(g_map_seed_y - 1, g_map_seed_x - 2, 0, reg_final);
    ovr18_place_bldg(g_map_seed_y,     g_map_seed_x - 2, 0, reg_final);
    ovr18_place_bldg(g_map_seed_y + 1, g_map_seed_x - 2, 0, reg_final);
    ovr18_place_bldg(g_map_seed_y - 2, g_map_seed_x - 2, 0x8B, reg_final);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr40_fade_game(1);
    ovr42_draw_subtitle("If you lead with wisdom and cunning...", 0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(60) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    g_map_seed_x--;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_hide_cursor(&g_screen_rect);
    ovr42_draw_subtitle("If you fight with valor and guile...", 1);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(60) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    g_map_seed_x--;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_hide_cursor(&g_screen_rect);
    ovr42_draw_subtitle("You will truly be master of your...", 2);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(60) >= 2) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_game(0);
    ovr00_fill_rect(0, 0, 319, 199, 0, 0xA000U);
    ovr09_free_temp_buffers();
    if (ovr43_play_fli(g_res_937c[2], pal, 4) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }
    g_msg_start_tick = *g_bios_ticks;
    if (ovr42_wait_abort(0x30UL) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    /* Credits screen 1 (cred01.lbm) */
    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_scene_sprites[28]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, 0xA000U);
    ovr06_blit_rle(g_res_9358[2], 0, 0xA000U);
    ovr40_fade_in(pal);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(180UL) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    /* Credits screen 2 (cred02.lbm) */
    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_scene_sprites[29]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, 0xA000U);
    ovr06_blit_rle(g_res_9358[3], 0, 0xA000U);
    ovr40_fade_in(pal);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(180UL) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    /* Credits screen 3 (cred03.lbm) */
    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_scene_sprites[30]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, 0xA000U);
    ovr06_blit_rle(g_res_9358[4], 0, 0xA000U);
    ovr40_fade_in(pal);
    g_msg_start_tick = *g_bios_ticks;
    if (ovr02_wait_ticks(180UL) >= 2) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    ovr42_end_demo(0, pal);
    g_suppress_msgs = 0;
    g_midi_loop_track = -1;
    g_dig_loop_track = -1;
    return 0;
}

/* 0x1f25: Position initial demo display entities & advance 4 animation frames */
void far ovr42_position_demo_entities(void)
{
    int i;
    byte seen_type2;
    byte far *ent;
    byte far *desc;

    seen_type2 = 0;
    for (i = 0; i < (int)g_entity_count; i++) {
        ent = (byte far *)&g_entities[i];
        desc = *(byte far **)(ent + 0x1d);
        if (desc[1] == 2) {
            if (!seen_type2) {
                *(word far *)(ent + 0) = 0x2B;
                *(word far *)(ent + 2) = 2;
            } else {
                *(word far *)(ent + 0) = 0x6E;
                *(word far *)(ent + 2) = 11;
            }
            seen_type2 = 1;
        } else if (desc[1] == 1) {
            *(word far *)(ent + 0) = 0x3D;
            *(word far *)(ent + 2) = 18;
        } else if (desc[1] == 11) {
            *(word far *)(ent + 0) = 0x56;
            *(word far *)(ent + 2) = 20;
        }
    }
    ovr12_step_entities();
    ovr12_step_entities();
    ovr12_step_entities();
    ovr12_step_entities();
}
