/*
 * OVR_42: Intro movie, interactive self-playing demo, character/monster showcase
 *         & credits sequence.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static void write_u16_le(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)(v >> 8);
}

static void write_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

/* Wait for ticks to elapse; return 2 on ESC/right-click, 1 on Enter/click, 0 on timeout */
u8 ovr42_wait_abort(u32 ticks)
{
    u32 start_tick;
    u16 key;

    start_tick = plat_ticks();
    g_cursor_busy = 1;
    for (;;) {
        if (plat_kbhit()) {
            key = ovr01_wait_debug_key();
            if (key == 0x011BU) {
                return 2;
            }
            if (key == 0x1C0DU) {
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

/* Animated demo wait loop; steps map animations while polling for abort */
u8 ovr42_demo_wait(u8 ticks)
{
    u8 hid;
    u8 key;

    g_msg_start_tick = plat_ticks();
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
        u32 now = plat_ticks();
        if (now != g_last_anim_tick) {
            g_last_anim_tick = now;
            ovr01_step_anim_tick();
        }
        key = ovr01_check_input();
        if (key != 0) {
            break;
        }
        if (ovr14_elapsed_ticks(g_msg_start_tick) >= (u32)ticks) {
            break;
        }
    }

    if (hid) {
        ovr08_hide_cursor(&g_screen_rect);
    }
    return key;
}

/* Tear down demo state, restore main menu backdrop & stop music */
void ovr42_end_demo(char mode, u8 *pal)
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
    ovr06_blit_rle(g_hud_frame_sprite, 0x09AFU, g_screen_fb);
    ovr06_blit_rle(g_bottom_bar_sprite, 0xC51DU, g_screen_fb);
    plat_video_present();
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

/* Clear animation coordinates of active non-hero demo units */
void ovr42_reset_demo_units(void)
{
    u16 i;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = (u8 *)g_units + (u32)i * 0x37U;
        if ((i8)u[0x1A] != -1 && g_unit_defs[u[0x0D]].stats[0] != 0) {
            write_u16_le(u + 0, 0);
            write_u16_le(u + 2, 0);
        }
    }
}

/* Populate temporary unit & card structs and display D&D character/monster card */
void ovr42_show_unit_card(u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level)
{
    u8 unit_rec[0x37];
    DisplayEntity card;
    RectBuf clip;
    u8 lvl;
    u8 cls;
    u32 xp;

    ovr01_clear_card_bg();
    clip = g_screen_rect;
    clip.y2 = 150;
    ovr06_blit(g_res_8b85, 0, 0, &clip, 16, 0);
    memset(&card, 0, sizeof(card));
    memset(unit_rec, 0, sizeof(unit_rec));

    card.unit_def = &g_unit_defs[unit_id];
    card.unit     = unit_rec;
    unit_rec[0x0D] = unit_id;
    unit_rec[0x0E] = 1;
    unit_rec[0x1A] = reg_idx;
    card.side     = g_unit_defs[unit_id].stats[0];
    card.cur_hp   = g_unit_defs[unit_id].extra[0x0F];

    if (is_female != 0) {
        write_u16_le(unit_rec + 0x16, (u16)(read_u16_le(unit_rec + 0x16) | 1U));
    }

    if (level != 0) {
        lvl = level;
        card.cur_hp = (u8)(card.cur_hp + (u8)(level * 3U));
    } else {
        lvl = g_unit_defs[unit_id].extra[0x17];
    }
    unit_rec[0x0F] = lvl;
    card.max_hp = card.cur_hp;

    cls = g_unit_defs[unit_id].extra[0x1A];
    if ((i8)cls == -1) {
        xp = g_xp_tables[0][lvl - 1];
    } else {
        xp = g_xp_tables[cls][lvl - 1];
    }
    if (xp == 0UL) {
        xp = 100UL;
    }
    write_u32_le(unit_rec + 0x10, xp);

    ovr33_draw_unit_card(&card, pal);
}

/* Scatter random demo city buildings and wandering townsfolk around seed */
void ovr42_populate_demo_city(u8 reg_idx)
{
    static const u8 bldgs[14] = { 7, 40, 37, 52, 53, 1, 2, 3, 46, 47, 48, 28, 31, 113 };
    static const u8 units[8]  = { 0,  1,  2,  3,  5, 8, 10, 11 };
    i16 dx, dy;
    i16 mx, my;

    for (dy = -20; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = (i16)(g_map_seed_y + dy);
            mx = (i16)(g_map_seed_x + dx);
            if (dy > -11 || ovr17_rand_range(3) == 0) {
                if (mx == 0x24 && ovr24_tile_to_map_x(my) == ovr24_tile_to_map_x(0x48)) {
                    continue;
                }
                if ((mx != g_map_seed_x || my < g_map_seed_y - 1 || my > g_map_seed_y + 1) &&
                    ovr10_tile_flat(my, mx)) {
                    g_map_objs[(i32)my * 60 + mx] = (u16)bldgs[ovr17_rand_range(14)];
                    if (ovr17_rand_range(5) == 0) {
                        ovr15_spawn_unit(my, mx, my, mx, units[ovr17_rand_range(8)], 1, reg_idx);
                    }
                }
            }
        }
    }
}

/* Upgrade all upgradeable buildings in the demo city area by one tier */
void ovr42_grow_demo_city(void)
{
    i16 dy, dx;
    i16 my, mx;
    u16 obj_idx;
    u8 bldg_id;

    for (dy = -10; dy <= 10; dy++) {
        for (dx = -20; dx < 3; dx++) {
            my = (i16)(g_map_seed_y + dy);
            mx = (i16)(g_map_seed_x + dx);
            if (ovr10_tile_flat(my, mx)) {
                obj_idx = g_map_objs[(i32)my * 60 + mx];
                bldg_id = g_tile_defs[(u32)obj_idx * 9U];
                if (g_bldg_defs[bldg_id].props[0x10] != 0) {
                    g_map_objs[(i32)my * 60 + mx] = (u16)((u16)bldg_id + (u16)g_bldg_defs[bldg_id].props[0x10]);
                }
            }
        }
    }
}

/* Shift intro palette indices 0x50..0x9F up by +0x60 in palette and screen FB */
void ovr42_remap_intro_pal(u8 *pal)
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
void ovr42_draw_subtitle(char *text, u8 line)
{
    RectBuf bar_rect = { 0, 152, 319, 199, g_screen_fb };
    void *font;

    if (line == 0) {
        ovr06_blit_clipped(g_backdrop_sprite, 0, 0, &bar_rect, 0);
    }
    g_text_y = (u16)((u16)line * 13U + 158U);
    g_text_x = 11;
    font = ovr17_load_res(g_res_937c[0]);
    g_vga_fb = g_screen_fb;
    ovr02_draw_clipped(text, font, 319, 0xE0);
    plat_video_present();
    g_msg_start_tick = plat_ticks();
}

/* Render a subtitle line using alternate font mode 1 */
void ovr42_draw_subtitle_alt(char *text, u8 line)
{
    void *font;

    g_font_mode = 1;
    g_text_y = (u16)((u16)line * 13U + 156U);
    g_text_x = 11;
    font = ovr17_load_res(g_res_937c[0]);
    g_vga_fb = g_screen_fb;
    ovr02_draw_clipped(text, font, 319, 0xE0);
    plat_video_present();
    g_msg_start_tick = plat_ticks();
    g_font_mode = 0;
}

/* Run full Stronghold intro movie, self-playing demo showcase & credits */
u8 ovr42_title_screen(void)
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
    strcpy((char *)g_temp_allocs[reg_nasher], "Nasher");

    reg_fordor = ovr30_create_lord(10, 1, 2, 100);
    strcpy((char *)g_temp_allocs[reg_fordor], "Fordor");

    reg_kaunas = ovr30_create_lord(10, 1, 2, 100);
    strcpy((char *)g_temp_allocs[reg_kaunas], "Kaunas");

    ovr42_populate_demo_city(reg_nasher);

    for (y = -2; y < 3; y++) {
        for (x = -1; x < 1; x++) {
            ovr18_place_bldg((i16)(y + 0x48), (i16)(x + 0x24), 0, 0xFF);
        }
    }
    ovr18_place_bldg(0x49, 0x24, 0x40, 0xFF);
    ovr18_place_bldg(0x47, 0x23, 0x3E, 0xFF);
    ovr18_place_bldg(0x46, 0x23, 0x26, 0xFF);
    ovr18_place_bldg(g_map_seed_y, g_map_seed_x, 0, 0xFF);
    ovr18_place_bldg((i16)(g_map_seed_y - 1), g_map_seed_x, 0x8C, 0xFF);

    ovr30_create_lord(4, 1, 1, 100);
    reg_mindark = ovr30_create_lord(0x1A, 1, 1, 100);
    strcpy((char *)g_temp_allocs[reg_mindark], "Mindark");

    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 1, 1, 1);
    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 2, 1, 1);
    ovr15_spawn_unit(0x48, 0x24, 0x48, 0x24, 11, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 1), g_map_seed_x, (i16)(g_map_seed_y - 1), g_map_seed_x, 10, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 1), g_map_seed_x, (i16)(g_map_seed_y - 1), g_map_seed_x, 8, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 1), g_map_seed_x, (i16)(g_map_seed_y - 1), g_map_seed_x, 3, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 5), g_map_seed_x, (i16)(g_map_seed_y - 1), g_map_seed_x, 10, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 5), g_map_seed_x, (i16)(g_map_seed_y - 1), g_map_seed_x, 1, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 5), g_map_seed_x, (i16)(g_map_seed_y - 1), g_map_seed_x, 0, 1, 1);
    g_map_seed_y = (i16)(g_map_seed_y - 16);

    memset(pal, 0, sizeof(pal));
    plat_video_set_palette(pal);
    ovr00_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    plat_video_present();
    ovr17_evict_all();
    ovr11_play_music(0x89, 0);

    if (ovr43_play_fli(g_res_937c[1], pal, 2) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }
    if (ovr42_wait_abort(0x48UL) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_res_9358[0]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    ovr06_blit_rle(g_res_9374, 0, g_screen_fb);
    plat_video_present();
    ovr40_fade_in(pal);
    if (ovr42_wait_abort(0x48UL) >= 2U) {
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
    ovr00_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    plat_video_present();
    if (ovr43_play_intro_anim(0x184, pal) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }
    if (ovr42_wait_abort(0x10UL) >= 2U) {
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
    if (ovr42_demo_wait(50) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y = (i16)(g_map_seed_y + 4);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y = (i16)(g_map_seed_y + 4);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y = (i16)(g_map_seed_y + 4);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr42_draw_subtitle("Your goal: Create a thriving community.", 0);
    ovr42_draw_subtitle("Balance building, money, and food production", 1);
    ovr42_draw_subtitle("to keep your people happy.", 2);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_map_seed_y = (i16)(g_map_seed_y + 4);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(75) >= 2U) {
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
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(60UL) >= 2U) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(3, reg_fordor, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(50UL) >= 2U) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(8, reg_kaunas, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(50UL) >= 2U) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(1, reg_kaunas, 0, pal, 12);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(50UL) >= 2U) {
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
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(50UL) >= 2U) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(0x24, reg_mindark, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(50UL) >= 2U) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr42_show_unit_card(0x0E, reg_mindark, 1, pal, 0);
    ovr08_show_cursor(&g_screen_rect);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(50UL) >= 2U) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    ovr28_redraw_world();
    g_map_seed_y = 0x68;
    g_map_seed_x = 0x10;
    ovr18_place_bldg(0x68, 0x10, 0, 0xFF);
    ovr18_place_bldg((i16)(g_map_seed_y - 1), g_map_seed_x, 0x86, 0xFF);
    ovr15_spawn_unit((i16)(g_map_seed_y - 2), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x0D, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 2), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x21, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 2), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x16, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y - 2), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x07, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y + 1), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x01, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y + 1), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x01, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y + 1), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x00, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y + 1), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x00, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y + 1), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x03, 1, 1);
    ovr15_spawn_unit((i16)(g_map_seed_y + 1), g_map_seed_x, g_map_seed_y, g_map_seed_x, 0x05, 1, 1);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr42_draw_subtitle("Force and fury meet magic spells as battles", 0);
    ovr42_draw_subtitle("play out in the courtyards of mighty castles.", 1);
    ovr40_fade_game(1);
    if (ovr42_demo_wait(160) >= 2U) {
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
    if (ovr42_demo_wait(50) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr42_grow_demo_city();
    ovr42_draw_subtitle("and grow...", 2);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(50) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr42_grow_demo_city();
    ovr42_draw_subtitle("                     and grow...", 2);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(100) >= 2U) {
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
    if (ovr02_wait_ticks(120UL) >= 2U) {
        ovr42_end_demo(1, pal);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_out(pal);
    if (ovr40_show_promotion(4, "", "", 2) >= 2U) {
        ovr42_end_demo(2, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    g_spawn_y = 0x58;
    g_spawn_x = 0x1E;
    reg_final = ovr30_create_lord(11, 1, 2, 100);
    g_map_seed_y = g_spawn_y;
    g_map_seed_x = (i16)(g_spawn_x + 2);
    ovr42_populate_demo_city(reg_nasher);
    ovr18_place_bldg((i16)(g_map_seed_y - 1), (i16)(g_map_seed_x - 2), 0, reg_final);
    ovr18_place_bldg(g_map_seed_y,            (i16)(g_map_seed_x - 2), 0, reg_final);
    ovr18_place_bldg((i16)(g_map_seed_y + 1), (i16)(g_map_seed_x - 2), 0, reg_final);
    ovr18_place_bldg((i16)(g_map_seed_y - 2), (i16)(g_map_seed_x - 2), 0x8B, reg_final);
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr40_fade_game(1);
    ovr42_draw_subtitle("If you lead with wisdom and cunning...", 0);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(60) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    g_map_seed_x--;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_hide_cursor(&g_screen_rect);
    ovr42_draw_subtitle("If you fight with valor and guile...", 1);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(60) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    g_map_seed_x--;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(0);
    ovr08_hide_cursor(&g_screen_rect);
    ovr42_draw_subtitle("You will truly be master of your...", 2);
    ovr08_show_cursor(&g_screen_rect);
    if (ovr42_demo_wait(60) >= 2U) {
        ovr42_end_demo(1, NULL);
        return 1;
    }

    ovr08_hide_cursor(&g_screen_rect);
    ovr40_fade_game(0);
    ovr00_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    plat_video_present();
    ovr09_free_temp_buffers();
    if (ovr43_play_fli(g_res_937c[2], pal, 4) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }
    g_msg_start_tick = plat_ticks();
    if (ovr42_wait_abort(0x30UL) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    /* Credits screen 1 (cred01.lbm) */
    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_scene_sprites[28]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    ovr06_blit_rle(g_res_9358[2], 0, g_screen_fb);
    plat_video_present();
    ovr40_fade_in(pal);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(180UL) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    /* Credits screen 2 (cred02.lbm) */
    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_scene_sprites[29]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    ovr06_blit_rle(g_res_9358[3], 0, g_screen_fb);
    plat_video_present();
    ovr40_fade_in(pal);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(180UL) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    /* Credits screen 3 (cred03.lbm) */
    ovr40_fade_out(pal);
    raw_pal = ovr17_load_res(g_scene_sprites[30]);
    memcpy(pal, raw_pal, sizeof(pal));
    ovr00_fill_rect(0, 0, 319, 199, 0, g_screen_fb);
    ovr06_blit_rle(g_res_9358[4], 0, g_screen_fb);
    plat_video_present();
    ovr40_fade_in(pal);
    g_msg_start_tick = plat_ticks();
    if (ovr02_wait_ticks(180UL) >= 2U) {
        ovr42_end_demo(3, pal);
        return 1;
    }

    ovr42_end_demo(0, pal);
    g_suppress_msgs = 0;
    g_midi_loop_track = -1;
    g_dig_loop_track = -1;
    return 0;
}

/* Position initial demo display entities & advance 4 animation frames */
void ovr42_position_demo_entities(void)
{
    i16 i;
    u8 seen_type2;

    seen_type2 = 0;
    for (i = 0; i < (i16)g_entity_count; i++) {
        DisplayEntity *ent = &g_entities[i];
        UnitDef *desc = ent->unit_def;
        if (desc->stats[1] == 2) {
            if (!seen_type2) {
                ent->x = 0x2B;
                ent->y = 2;
            } else {
                ent->x = 0x6E;
                ent->y = 11;
            }
            seen_type2 = 1;
        } else if (desc->stats[1] == 1) {
            ent->x = 0x3D;
            ent->y = 18;
        } else if (desc->stats[1] == 11) {
            ent->x = 0x56;
            ent->y = 20;
        }
    }
    ovr12_step_entities();
    ovr12_step_entities();
    ovr12_step_entities();
    ovr12_step_entities();
}
