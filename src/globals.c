/*
 * globals.c: Shared initialized and BSS global state (portable flat 32/64-bit model).
 */
#include <stdio.h>
#include "strong.h"
#include "globals.h"

/* --- Initialized globals (originally DGROUP 0x00d8..0x78e2) --- */
u8        g_compass_dir      = 0;                       /* DGROUP 0x00d8 */
u8        g_msg_active       = 0;                       /* DGROUP 0x00d9 */
i16       g_party_bar_y[5]   = { 134, 147, 160, 173, 186 }; /* DGROUP 0x00da */
u16       g_mouse_view_x     = 0xFFFFU;                 /* DGROUP 0x00e4 */
u16       g_mouse_view_y     = 0xFFFFU;                 /* DGROUP 0x00e6 */
i16       g_mouse_drag       = 0;                       /* DGROUP 0x00e8 */
u8        g_mouse_pixel      = 0;                       /* DGROUP 0x00ea */
char     *g_class_names[7]   = {                        /* DGROUP 0x00eb */
    "Fighter", "Mage", "Cleric", "Thief", "Dwarf", "Elf", "Halfling"
};
char     *g_class_plural[7]  = {                        /* DGROUP 0x0107 */
    "fighters", "mages", "clerics", "thieves", "dwarves", "elves", "halflings"
};
char     *g_class_singular[7] = {                       /* DGROUP 0x0123 */
    "fighter", "mage", "cleric", "thief", "dwarf", "elf", "halfling"
};
char     *g_class_unit_names[7] = {                     /* DGROUP 0x013f */
    "fighter unit", "mage unit", "clerical unit", "thief unit",
    "dwarf unit", "elf unit", "halfling unit"
};
u8        g_sparkle_frame    = 0;                       /* DGROUP 0x015f */
u8        g_in_tick_anim     = 0;                       /* DGROUP 0x0160 */
u8        g_pass_time_flag   = 0;                       /* DGROUP 0x0161 */
u8        g_debug_level_up   = 0;                       /* DGROUP 0x0163 */
u8        g_debug_kill_enemy   = 0;                       /* DGROUP 0x0164 */
u8        g_debug_kill_player   = 0;                       /* DGROUP 0x0165 */
u8        g_force_season_flag = 0;                      /* DGROUP 0x0166 */
i16       g_promo_reentry    = 0;                       /* DGROUP 0x0167 */
u8        g_font_mode        = 0;                       /* DGROUP 0x02f2 */
u8        g_msg_delay        = 3;                       /* DGROUP 0x02f3 */
u8        g_victory_msg_delay     = 15;                      /* DGROUP 0x02f4 */

char *g_err_msgs[5] = {                                   /* DGROUP 0x033e */
    "Bad 'game.cfg' file. Please reconfigure.",
    "Cannot find sound card.",
    "Cannot find music card.",
    "Cannot create configuration file.  Stronghold aborted.",
    "Mouse error."
};

u16       g_text_x           = 0;                       /* DGROUP 0x042c */
u16       g_text_y           = 0;                       /* DGROUP 0x042e */
u8       *g_vga_fb           = g_screen_fb;             /* DGROUP 0x0430 */
i16       g_mouse_active     = 1;                       /* DGROUP 0x0432 */
void     *g_sparkle_save_buf     = NULL;                    /* DGROUP 0x0434 */
u8        g_debug_flag       = 0;                       /* DGROUP 0x0438 */
u8        g_paused           = 0;                       /* DGROUP 0x0439 */
u8        g_anim_enabled     = 0;                       /* DGROUP 0x043a */

RectBuf   g_view_rect        = { 12,   7, 222, 150, g_screen_fb }; /* DGROUP 0x0440 */
RectBuf   g_screen_rect      = {  0,   0, 319, 199, g_screen_fb }; /* DGROUP 0x044a */
RectBuf   g_mini_rect        = {239,   7, 308,  54, g_screen_fb }; /* DGROUP 0x045e */
RectBuf   g_msg_rect         = { 29, 156, 207, 199, g_screen_fb }; /* DGROUP 0x0468 */

u16 g_scale_masks[17] = {                               /* DGROUP 0x0470 */
    0xA000U, 0x0001U, 0x0101U, 0x0821U, 0x1111U, 0x2249U, 0x4545U, 0x2A55U,
    0x5555U, 0xAAD5U, 0xB5B5U, 0xDB6DU, 0xDDDDU, 0xDEF7U, 0xEFEFU, 0xFEFFU,
    0xFFFFU
};

i16       g_cursor_dirty     = 0;                       /* DGROUP 0x04b8 */
i16       g_cursor_w[4]      = { 10, 16, 13, 12 };      /* DGROUP 0x04be */
i16       g_cursor_h[4]      = { 15, 16,  7, 10 };      /* DGROUP 0x04c6 */
i16       g_cursor_hot_x[4]  = {  0,  1,  5,  6 };      /* DGROUP 0x04ce */
i16       g_cursor_hot_y[4]  = {  0, 15,  3,  5 };      /* DGROUP 0x04d6 */
u16       g_cursor_shape     = 0;                       /* DGROUP 0x04de */
u8        g_cursor_enabled   = 0;                       /* DGROUP 0x04e0 */
int       g_dat_fd           = -1;                      /* DGROUP 0x04e4 */
u16       g_crlf_word        = 0x0A0DU;                 /* DGROUP 0x04e6 */
u8       *g_remap_lut        = NULL;                    /* DGROUP 0x050a */
u8        g_cp_passed        = 0;                       /* DGROUP 0x0519 */

u8 g_cp_pages[25] = {                                   /* DGROUP 0x051a */
     2,  3, 16, 20, 27,  5,  9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 21, 22, 26,  2,  4,  6,  6,  8
};
u8 g_cp_lines[25] = {                                   /* DGROUP 0x0533 */
    1, 1, 2, 2, 1, 1, 2, 1, 2, 2, 1, 1, 2,
    1, 1, 2, 2, 1, 1, 1, 2, 3, 1, 2, 1
};
char *g_cp_words[25] = {                                /* DGROUP 0x054c */
    "choose", "movement", "button", "gold", "plan",
    "hit", "squares", "swamps", "would", "repair",
    "controlling", "setting", "sage", "when", "home",
    "needed", "screen", "spellcasting", "opponents", "expense",
    "after", "dots", "longbow", "spells", "constructing"
};

u8        g_proj_y_tbl[10]   = { 78, 73, 71, 69, 67, 65, 64, 63, 62, 61 }; /* DGROUP 0x0728 */
u8        g_elev_scale[10]   = { 16, 12,  6,  4,  2,  1,  1,  1,  1,  1 }; /* DGROUP 0x0732 */
u8        g_bldg_y_bias[6]   = { 13, 10,  5,  3,  2,  1 };                 /* DGROUP 0x073c */
i16       g_cam_base_elev    = 0;                       /* DGROUP 0x0742 */
u8        g_season_idx       = 0;                       /* DGROUP 0x0744 */
u8        g_row_scales[6]    = { 16, 12,  6,  4,  2,  1 };                 /* DGROUP 0x0745 */
u8        g_mini_y_tbl[10]   = { 31, 28, 25, 22, 16, 12,  6,  4,  2,  1 }; /* DGROUP 0x074b */

void     *g_dig_pcm_buf        = NULL;                    /* DGROUP 0x079e */
void     *g_midi_xmi_buf        = NULL;                    /* DGROUP 0x07a2 */
i8        g_midi_loop_track  = -1;                      /* DGROUP 0x07a6 */
i8        g_dig_loop_track   = -1;                      /* DGROUP 0x07a7 */
u8        g_dig_busy_lock    = 0;                       /* DGROUP 0x07a8 */
u8        g_midi_busy_lock   = 0;                       /* DGROUP 0x07a9 */
u8        g_sfx_enabled       = 0;                       /* DGROUP 0x07aa */
u8        g_music_enabled       = 0;                       /* DGROUP 0x07ab */
char      g_sound_active     = 0;                       /* DGROUP 0x07ac */
char      g_dig_active       = 0;                       /* DGROUP 0x07ad */
u32       g_ambient_tick     = 0;                       /* DGROUP 0x07ae */
u16       g_ambient_delay    = 0;                       /* DGROUP 0x07b2 */
u8        g_last_dig_id      = 0;                       /* DGROUP 0x07b4 */
u8        g_last_midi_id     = 0;                       /* DGROUP 0x07b5 */
void     *g_dig_drv_raw      = NULL;                    /* DGROUP 0x07b6 */
void     *g_digpak_drv_buf             = NULL;                    /* DGROUP 0x07ba */
void     *g_cmidpak_raw      = NULL;                    /* DGROUP 0x07be */
void     *g_midpak_drv_buf             = NULL;                    /* DGROUP 0x07c2 */
void     *g_midi_adv_raw     = NULL;                    /* DGROUP 0x07c6 */
void     *g_midi_adv_aligned = NULL;                    /* DGROUP 0x07ca */
void     *g_midpak_ad_buf    = NULL;                    /* DGROUP 0x07ce */
u8        g_ent_step_flag    = 0;                       /* DGROUP 0x07e2 */
void     *g_view_save_top     = NULL;                    /* DGROUP 0x07e3 */
void     *g_view_save_bot     = NULL;                    /* DGROUP 0x07e7 */
u8        g_entities_dirty   = 0;                       /* DGROUP 0x07eb */
u8        g_ent_frame_skip   = 0;                       /* DGROUP 0x07f6 */
u8        g_in_menu          = 0;                       /* DGROUP 0x0844 */
u8        g_sun_anim_suppress  = 0;                       /* DGROUP 0x0845 */
i8        g_bldg_filter_type = -1;                      /* DGROUP 0x0862 */
i8        g_bldg_filter_reg  = -1;                      /* DGROUP 0x0863 */
TileOrderRec g_default_stance = {                       /* DGROUP 0x086e */
    0, 0,
    { 28, 28, 28, 28, 28 },
    { 14, 14, 14, 14, 14 },
    {  0,  0,  0,  0,  0 }
};
u16       g_tile_order_count      = 0;                       /* DGROUP 0x0881 */
u16       g_tile_order_cur_idx    = 0;                       /* DGROUP 0x0883 */

i8        g_dir_dx[4]        = {  0,  1,  0, -1 };      /* DGROUP 0x0885 */
i8        g_dir_dy[4]        = { -1,  0,  1,  0 };      /* DGROUP 0x0889 */

void     *g_capitalize_buf    = NULL;                    /* DGROUP 0x1d05 */
u8        g_card_mode        = 0;                       /* DGROUP 0x26a8 */
u32       g_world_seed       = 0;                       /* DGROUP 0x26df */
u8        g_allow_oom_null   = 0;                       /* DGROUP 0x2a4e */
char     *g_temp_strs[8]     = { NULL };                /* DGROUP 0x2a5b */
u8        g_temp_str_idx     = 0;                       /* DGROUP 0x2a7b */
u8        g_suppress_nav_msg = 0;                       /* DGROUP 0x45b8 */
u8        g_game_in_progress = 0;                       /* DGROUP 0x4756 */
u8        g_loading_flag     = 0;                       /* DGROUP 0x4757 */
u32       g_dat_write_pos    = 0;                       /* DGROUP 0x47fe */
u8       *g_dat_image        = NULL;
u32       g_dat_image_size   = 0;
u32       g_dat_entry_count  = 0;
u8        g_force_exit_card  = 0;                       /* DGROUP 0x4926 */
char     *g_align_names[3]   = {                        /* DGROUP 0x4927 */
    "Lawful", "Neutral", "Chaotic"
};
char     *g_castle_titles[10][2] = {                    /* DGROUP 0x4955 */
    { "CON",       "CHA"          },
    { "Baron ",    "Baroness "    },
    { "Viscount ", "Viscountess " },
    { "Count ",    "Countess "    },
    { "Marquis ",  "Marquise "    },
    { "Duke ",     "Duchess "     },
    { "Archduke ", "Archduchess " },
    { "Prince ",   "Princess "    },
    { "King ",     "Queen "       },
    { "Emperor ",  "Emperess "    }
};
u32       g_lord_roll_seed       = 0;                       /* DGROUP 0x4a12..0x4a15 */
u8        g_unit_lvl_min[12] = {                        /* DGROUP 0x4aee */
    0, 2, 3, 4, 5, 6, 11, 16, 20, 26, 31, 36
};
u8        g_unit_lvl_max[12] = {                        /* DGROUP 0x4afa */
    1, 2, 3, 4, 5, 10, 15, 20, 25, 30, 35, 255
};
i8        g_unit_filter_mode = -1;                      /* DGROUP 0x4b6d */
i8        g_unit_filter_reg  = -1;                      /* DGROUP 0x4b6e */
u16       g_econ_unit_cursor = 0;                       /* DGROUP 0x55d6 */
u8        g_clear_ents_on_draw = 0;                     /* DGROUP 0x564c */
u8        g_unit_card_hotkeys = 0;                      /* DGROUP 0x5ce4 */
RectBuf   g_side_panel_rect  = { 230, 57, 319, 199, g_screen_fb }; /* DGROUP 0x5ce5 */
u8        g_menu_gold_reg    = 0xFF;                    /* DGROUP 0x5cef */
u8        g_menu_allow_map_click = 0;                   /* DGROUP 0x5cf0 */
u8        g_menu_open_snd    = 0;                       /* DGROUP 0x5cf1 */

u8 g_anim_counts[44] = {                                /* DGROUP 0x5dc8 */
    5, 7, 7, 0, 2, 3, 5, 5, 1, 3, 4, 0, 1, 2, 4, 3,
    0, 2, 2, 0, 0, 1, 2, 2, 0, 1, 2, 0, 1, 3, 4, 4,
    3, 5, 7, 7, 0, 5, 9, 0, 4, 8, 255, 255
};

i16       g_spawn_y          = 0;                       /* DGROUP 0x5df4 */
i16       g_spawn_x          = 0;                       /* DGROUP 0x5df6 */
u8        g_units_dirty      = 0;                       /* DGROUP 0x648e */
u8        g_cur_season       = 0;                       /* DGROUP 0x693a */
u16       g_enemies_defeated       = 0;                       /* DGROUP 0x6a86 */
u16       g_victory_recorded       = 0;                       /* DGROUP 0x6a88 */
u8        g_suppress_msgs    = 0;                       /* DGROUP 0x7144 */
u8        g_last_build_reg   = 0xFF;                    /* DGROUP 0x74ac */
u8        g_cursor_drawn     = 0;                       /* DGROUP 0x78e0 */
u8        g_cursor_busy      = 1;                       /* DGROUP 0x78e1 */
u8        g_mouse_clicked    = 0;                       /* DGROUP 0x78e2 */
u8       *g_combat_msg_fb    = g_screen_fb;             /* DGROUP 0x8ff7 */
int       g_dat_out_fd       = -1;                      /* DGROUP 0x90b4 */

/* --- Uninitialized globals (originally DGROUP _BSS 0x8934..0x9499) --- */
u32       g_build_last_tick;
DatEntry *g_res_mini_tri_bg;
u8        g_nav_up[12];
u8        g_nav_down[12];
u8        g_nav_left[12];
u8        g_nav_right[12];
u8        g_sparkle_suppress;
u8        g_sel_slot;
u8        g_sel_entity;
u8        g_party_mode;
u8        g_saved_party_mode;
u8        g_saved_active_party;
char     *g_argv1;
char     *g_argv0;
u8        g_game_started;
u8        g_sparkle_tick;
i16       g_sel_ent_y;
i16       g_sel_ent_x;
u8        g_active_party;
u32       g_last_font_size;
u32       g_last_anim_tick;
u32       g_msg_start_tick;
i16       g_sub_err;
u8        g_hud_dirty;
i32       g_common_fund;                                 /* DGROUP 0x8991..0x8994 */
TileDef  *g_tile_defs;
u16       g_tile_def_count;
i16       g_map_seed_x;
i16       g_map_seed_y;
u8        g_pal_hdr[8];
DatEntry *g_res_hud_buttons[9];
u8        g_view_2d_pref;
u8        g_map_overlay_mode;
void     *g_backdrop_sprite;
void     *g_portrait_sprites[8];
void     *g_bottom_bar_sprite;
DatEntry *g_res_panel_bgs[3];
void     *g_msg_box_sprite;
i8       *g_map_elev;
u16      *g_map_flags;
u16      *g_map_objs;
DatEntry *g_res_tri_corner;
void     *g_font_4;
void     *g_font_3;
void     *g_font_2;
void     *g_font;
DatEntry *g_res_csite_crane[32];
DatEntry *g_res_csite_wide[24];
DatEntry *g_res_csite_small[23];
DatEntry *g_res_combat_stars[4];
DatEntry *g_res_star_sparkle[4];
DatEntry *g_res_talkwin_bg;
i16       g_mouse_y;
i16       g_mouse_x;
u8       *g_cursor_sprites[4];
DatEntry *g_cursor_entries[4];
u8        g_mouse_mbtn_flag;
u8        g_wait_aborted;
u8        g_river_count;
char      g_tmp_path_buf[116];
char      g_cfg_irq_char;
char      g_cfg_midi_char;
char      g_cfg_dig_char;
char      g_sav_path[68];
char      g_sav_dir[68];
i16       g_proj_max_col[9];
i16       g_proj_min_col[9];
u16       g_mini_row_end[3];
u16       g_mini_row_start[3];
i16       g_mini_y_top[3];
i16       g_mini_y_bot[3];
u16       g_mini_sq_side[36];
i16       g_mini_sq_col[36];
i16       g_mini_sq_x2[36];
i16       g_mini_sq_x1[36];
i16       g_mini_sq_y2[36];
i16       g_mini_sq_y1[36];
u16       g_mini_sq_count;
u16       g_proj_row_end[9];
u16       g_proj_row_start[9];
i16       g_proj_y_top[9];
i16       g_proj_y_bot[9];
u16       g_proj_sq_count;
u16       g_tile_bldg_stage;
DatEntry *g_season_pals[9];
DatEntry *g_sky_banners[18];
u16       g_flat_fail_reason;
i16       g_dig_playing;
DatEntry *g_drv_cmidpak;
DatEntry *g_drv_midpak_ad;
DatEntry *g_midi_drv_entries[11];
DatEntry *g_dig_drv_entries[11];
u8        g_battle_both_sides;
u8        g_combat_dirty;
u8        g_ent_anim_active;
void     *g_fli_buf;
u8        g_ent_map_dirty;
u8        g_entity_count;
u8        g_sun_anim_frame;
u32       g_pal_cycle_tick;
u8        g_pal_cycle_toggle;
u32       g_sun_anim_tick;
i16       g_mini_2d_y;
i16       g_mini_2d_x;
i16       g_view_2d_y;
i16       g_view_2d_x;
u16       g_focus_last_prio;
u16       g_focus_max_prio;
u8        g_bottom_bar_mode;
DatEntry *g_res_powerbar_bg;
void     *g_res_sun_anim_frames[6];
void     *g_res_hourglass_frames[12];
u16       g_path_fail_cnt;
u16       g_path_req_cnt;
u16       g_game_day;
u32       g_sim_tick_count;                           /* DGROUP 0x9069..0x906c */
u8        g_econ_tick_timer;
u8        g_season_tick_timer;
u8        g_ai_tick_timer;
u32       g_sim_last_tick;
TileOrderRec g_cur_stance;
u16        g_anim_table_count;
AnimTable *g_anim_tables;
Unit      *g_units;
AnimTable *g_fx_anim_table;
u8         g_view_ents_synced;
u16        g_unit_count;
u8         g_game_unsaved;
u8         g_input_cancelled;
u8         g_difficulty;
u8         g_world_id;
void      *g_hud_frame_sprite;
void      *g_hud_overlay_sprite;
DatEntry  *g_res_msg_frame_icon;
u8         g_overview_unlocked;
DatEntry  *g_demo_save_entry;
u16        g_dat_count;
DatEntry  *g_dat_cursor;
DatEntry  *g_dat_entries;
DatEntry  *g_font_entry_3;
DatEntry  *g_font_entry_2;
DatEntry  *g_font_entry_1;
DatEntry  *g_pal_hdr_entry;
DatEntry  *g_pal_entry;
i16        g_saved_map_x;
i16        g_saved_map_y;
i8         g_party_exists[5];
u8         g_max_party_members;
u8         g_pending_place_reg;
u8         g_player_party_count;
u8         g_region_count;
u8         g_has_xp_bldg;
u8         g_view_build_cont[4];
DatEntry  *g_res_worker_dig[5];
DatEntry  *g_res_worker_carry[8];
DatEntry  *g_res_worker_climb[7];
DatEntry  *g_res_worker_saw[7];
DatEntry  *g_res_worker_hammer[17];
DatEntry  *g_res_worker_walk[14];
u8         g_scaffold_anim_active;
i16        g_view_build_slots[4];
u16        g_build_queue_count;
u16        g_events_dirty;
u16        g_game_year;
u16        g_monster_threat;
void      *g_pathfind_grid;
DatEntry  *g_res_spell_bolts[4];
u8         g_dialog_cancelled;
u8         g_enemy_wave;
char       g_orig_cwd[80];
u8         g_slot_frame[4];
u8         g_anim_dirty;
void     **g_bldg_anim_frames[3];
void      *g_glyph_7f_sprite;
DatEntry  *g_res_dialog_btns[7];
DatEntry  *g_res_talkwin_parts[3];
u16        g_outpost_objs[5];
u16        g_outpost_count;
u16        g_season_day;
u16        g_player_bldg_count;
u8         g_growth_promotions;
u8         g_enemy_tier_defeated[2];
DatEntry  *g_scene_sprites[31];
DatEntry  *g_res_title_screens[5];
DatEntry  *g_res_ssi_logo;
DatEntry  *g_res_intro_assets[3];
i16        g_click_y;
i16        g_click_x;
DatEntry  *g_help_entries[34];

/* --- Uninitialized world/rendering arrays (formerly farbss.c) --- */

u8 g_noise_lut[256];

u16 g_proj_sq_side[432];
i16 g_proj_sq_col[432];
i16 g_proj_sq_x2[432];
i16 g_proj_sq_x1[432];
i16 g_proj_sq_y2[432];
i16 g_proj_sq_y1[432];

u16 g_terrain_land[211];
i16 g_terrain_slope[211];
u16 g_terrain_y[211];

void *g_snd_entries[138];

DisplayEntity g_entities[24];
u8            g_ent_grid_air[10][105];
u8            g_ent_grid_gnd[10][105];

TileOrderRec g_tile_orders[300];

Region *g_regions[80];

BuildQueueEntry g_build_queue[50];

u8 g_cursor_save_buf[289];
