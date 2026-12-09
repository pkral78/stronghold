/*
 * GLOBALS: Shared DGROUP initialized globals & BSS variables.
 * Initial values extracted verbatim from original STRONG.EXE seg[80] (DGROUP).
 */
#include <stdio.h>
#include "strong.h"
#include "globals.h"

/* --- Initialized globals (originally DGROUP 0x00d8..0x78e2) --- */
byte far       g_compass_dir      = 0;                       /* DGROUP 0x00d8 */
byte far       g_msg_active       = 0;                       /* DGROUP 0x00d9 */
int  far       g_party_bar_y[5]   = { 134, 147, 160, 173, 186 }; /* DGROUP 0x00da */
word far       g_mouse_view_x     = 0xFFFFU;                 /* DGROUP 0x00e4 */
word far       g_mouse_view_y     = 0xFFFFU;                 /* DGROUP 0x00e6 */
int  far       g_mouse_drag       = 0;                       /* DGROUP 0x00e8 */
byte far       g_mouse_pixel      = 0;                       /* DGROUP 0x00ea */
char far * far g_class_names[7]   = {                        /* DGROUP 0x00eb */
    "Fighter", "Mage", "Cleric", "Thief", "Dwarf", "Elf", "Halfling"
};
char far * far g_class_plural[7]  = {                        /* DGROUP 0x0107 */
    "fighters", "mages", "clerics", "thieves", "dwarves", "elves", "halflings"
};
char far * far g_class_singular[7] = {                       /* DGROUP 0x0123 */
    "fighter", "mage", "cleric", "thief", "dwarf", "elf", "halfling"
};
char far * far g_class_unit_names[7] = {                     /* DGROUP 0x013f */
    "fighter unit", "mage unit", "clerical unit", "thief unit",
    "dwarf unit", "elf unit", "halfling unit"
};
dword far * far g_bios_ticks      = (dword far *)0x0040006CUL; /* DGROUP 0x015b */
byte far       g_sparkle_frame    = 0;                       /* DGROUP 0x015f */
byte far       g_in_tick_anim     = 0;                       /* DGROUP 0x0160 */
byte far       g_pass_time_flag   = 0;                       /* DGROUP 0x0161 */
byte far       g_debug_level_up   = 0;                       /* DGROUP 0x0163 */
byte far       g_debug_flag_164   = 0;                       /* DGROUP 0x0164 */
byte far       g_debug_flag_165   = 0;                       /* DGROUP 0x0165 */
byte far       g_force_season_flag = 0;                      /* DGROUP 0x0166 */
int  far       g_promo_reentry    = 0;                       /* DGROUP 0x0167 */
byte far       g_font_mode        = 0;                       /* DGROUP 0x02f2 */
byte far       g_msg_delay        = 3;                       /* DGROUP 0x02f3 */
byte far       g_msg_flag_2f4     = 15;                      /* DGROUP 0x02f4 */

char *err_msgs[5] = {                                        /* DGROUP 0x033e */
    "Bad 'game.cfg' file. Please reconfigure.",
    "Cannot find sound card.",
    "Cannot find music card.",
    "Cannot create configuration file.  Stronghold aborted.",
    "Mouse error."
};

word far       g_text_x           = 0;                       /* DGROUP 0x042c */
word far       g_text_y           = 0;                       /* DGROUP 0x042e */
word far       g_vga_seg          = 0xA000U;                 /* DGROUP 0x0430 */
int  far       g_mouse_active     = 1;                       /* DGROUP 0x0432 */
void far * far g_temp_buf_434     = NULL;                    /* DGROUP 0x0434 */
byte far       g_debug_flag       = 0;                       /* DGROUP 0x0438 */
byte far       g_paused           = 0;                       /* DGROUP 0x0439 */
byte far       g_anim_enabled     = 0;                       /* DGROUP 0x043a */
unsigned       _ovrbuffer         = 0x1100U;                 /* DGROUP 0x043b (69,632 B VROOMM buffer) */
unsigned       _stklen            = 0x1400U;                 /* DGROUP 0x043d (5,120 B stack) */

RectSeg far    g_view_rect        = { 12,   7, 222, 150, 0xA000U }; /* DGROUP 0x0440 */
RectSeg far    g_screen_rect      = {  0,   0, 319, 199, 0xA000U }; /* DGROUP 0x044a */
RectSeg far    g_mini_rect        = {239,   7, 308,  54, 0xA000U }; /* DGROUP 0x045e */
RectSeg far    g_msg_rect         = { 29, 156, 207, 199, 0xA000U }; /* DGROUP 0x0468 */

word g_scale_masks[17] = {                                   /* DGROUP 0x0470 */
    0xA000U, 0x0001U, 0x0101U, 0x0821U, 0x1111U, 0x2249U, 0x4545U, 0x2A55U,
    0x5555U, 0xAAD5U, 0xB5B5U, 0xDB6DU, 0xDDDDU, 0xDEF7U, 0xEFEFU, 0xFEFFU,
    0xFFFFU
};

int  far       g_cursor_dirty     = 0;                       /* DGROUP 0x04b8 */
int  far       g_cursor_w[4]      = { 10, 16, 13, 12 };      /* DGROUP 0x04be */
int  far       g_cursor_h[4]      = { 15, 16,  7, 10 };      /* DGROUP 0x04c6 */
int  far       g_cursor_hot_x[4]  = {  0,  1,  5,  6 };      /* DGROUP 0x04ce */
int  far       g_cursor_hot_y[4]  = {  0, 15,  3,  5 };      /* DGROUP 0x04d6 */
word far       g_cursor_shape     = 0;                       /* DGROUP 0x04de */
byte far       g_cursor_enabled   = 0;                       /* DGROUP 0x04e0 */
int  far       g_dat_fd           = -1;                      /* DGROUP 0x04e4 */
word far       g_crlf_word        = 0x0A0DU;                 /* DGROUP 0x04e6 */
byte far * far g_remap_lut        = NULL;                    /* DGROUP 0x050a */
byte far       g_cp_passed        = 0;                       /* DGROUP 0x0519 */

byte far g_cp_pages[25] = {                                  /* DGROUP 0x051a */
     2,  3, 16, 20, 27,  5,  9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 21, 22, 26,  2,  4,  6,  6,  8
};
byte far g_cp_lines[25] = {                                  /* DGROUP 0x0533 */
    1, 1, 2, 2, 1, 1, 2, 1, 2, 2, 1, 1, 2,
    1, 1, 2, 2, 1, 1, 1, 2, 3, 1, 2, 1
};
char far * far g_cp_words[25] = {                            /* DGROUP 0x054c */
    "choose", "movement", "button", "gold", "plan",
    "hit", "squares", "swamps", "would", "repair",
    "controlling", "setting", "sage", "when", "home",
    "needed", "screen", "spellcasting", "opponents", "expense",
    "after", "dots", "longbow", "spells", "constructing"
};

byte far       g_proj_y_tbl[10]   = { 78, 73, 71, 69, 67, 65, 64, 63, 62, 61 }; /* DGROUP 0x0728 */
byte far       g_elev_scale[10]   = { 16, 12,  6,  4,  2,  1,  1,  1,  1,  1 }; /* DGROUP 0x0732 */
byte far       g_bldg_y_bias[6]   = { 13, 10,  5,  3,  2,  1 };                 /* DGROUP 0x073c */
int  far       g_cam_base_elev    = 0;                       /* DGROUP 0x0742 */
byte far       g_season_idx       = 0;                       /* DGROUP 0x0744 */
byte far       g_row_scales[6]    = { 16, 12,  6,  4,  2,  1 };                 /* DGROUP 0x0745 */
byte far       g_mini_y_tbl[10]   = { 31, 28, 25, 22, 16, 12,  6,  4,  2,  1 }; /* DGROUP 0x074b */

void far * far g_snd_buf_1        = NULL;                    /* DGROUP 0x079e */
void far * far g_snd_buf_2        = NULL;                    /* DGROUP 0x07a2 */
signed char far g_midi_loop_track = -1;                      /* DGROUP 0x07a6 */
signed char far g_dig_loop_track  = -1;                      /* DGROUP 0x07a7 */
byte far       g_dig_busy_lock    = 0;                       /* DGROUP 0x07a8 */
byte far       g_midi_busy_lock   = 0;                       /* DGROUP 0x07a9 */
byte far       g_snd_flag_1       = 0;                       /* DGROUP 0x07aa */
byte far       g_snd_flag_2       = 0;                       /* DGROUP 0x07ab */
char far       g_sound_active     = 0;                       /* DGROUP 0x07ac */
char far       g_dig_active       = 0;                       /* DGROUP 0x07ad */
dword far      g_ambient_tick     = 0;                       /* DGROUP 0x07ae */
word far       g_ambient_delay    = 0;                       /* DGROUP 0x07b2 */
byte far       g_last_dig_id      = 0;                       /* DGROUP 0x07b4 */
byte far       g_last_midi_id     = 0;                       /* DGROUP 0x07b5 */
void far * far g_dig_drv_raw      = NULL;                    /* DGROUP 0x07b6 */
void far * far g_buf2             = NULL;                    /* DGROUP 0x07ba */
void far * far g_cmidpak_raw      = NULL;                    /* DGROUP 0x07be */
void far * far g_buf1             = NULL;                    /* DGROUP 0x07c2 */
void far * far g_midi_adv_raw     = NULL;                    /* DGROUP 0x07c6 */
void far * far g_midi_adv_aligned = NULL;                    /* DGROUP 0x07ca */
void far * far g_midpak_ad_buf    = NULL;                    /* DGROUP 0x07ce */
byte far       g_ent_step_flag    = 0;                       /* DGROUP 0x07e2 */
void far * far g_temp_buf_7e3     = NULL;                    /* DGROUP 0x07e3 */
void far * far g_temp_buf_7e7     = NULL;                    /* DGROUP 0x07e7 */
byte far       g_entities_dirty   = 0;                       /* DGROUP 0x07eb */
byte far       g_ent_frame_skip   = 0;                       /* DGROUP 0x07f6 */
byte far       g_in_menu          = 0;                       /* DGROUP 0x0844 */
byte far       g_fx_suppress_845  = 0;                       /* DGROUP 0x0845 */
signed char far g_bldg_filter_type = -1;                     /* DGROUP 0x0862 */
signed char far g_bldg_filter_reg = -1;                      /* DGROUP 0x0863 */
byte far       g_default_stance[19] = {                      /* DGROUP 0x086e */
    0, 0, 0, 0, 28, 28, 28, 28, 28, 14, 14, 14, 14, 14, 0, 0, 0, 0, 0
};
word far       g_seg11_count      = 0;                       /* DGROUP 0x0881 */
word far       g_seg11_cur_idx    = 0;                       /* DGROUP 0x0883 */

signed char far g_dir_dx[4]       = {  0,  1,  0, -1 };      /* DGROUP 0x0885 */
signed char far g_dir_dy[4]       = { -1,  0,  1,  0 };      /* DGROUP 0x0889 */

void far * far g_temp_buf_1d05    = NULL;                    /* DGROUP 0x1d05 */
byte far       g_card_mode        = 0;                       /* DGROUP 0x26a8 */
dword far      g_world_seed       = 0;                       /* DGROUP 0x26df */
byte far       g_allow_oom_null   = 0;                       /* DGROUP 0x2a4e */
dword far      g_xms_bytes        = 0;                       /* DGROUP 0x2a4f */
dword far      g_ems_bytes        = 0;                       /* DGROUP 0x2a53 */
void far * far g_scratch_64k      = NULL;                    /* DGROUP 0x2a57 */
char far *     g_temp_strs[8]     = { NULL };                /* DGROUP 0x2a5b */
byte           g_temp_str_idx     = 0;                       /* DGROUP 0x2a7b */
byte far       g_suppress_nav_msg = 0;                       /* DGROUP 0x45b8 */
byte far       g_game_in_progress = 0;                       /* DGROUP 0x4756 */
byte far       g_loading_flag     = 0;                       /* DGROUP 0x4757 */
DatEntry far * far g_lru_head     = NULL;                    /* DGROUP 0x47f6 */
DatEntry far * far g_lru_tail     = NULL;                    /* DGROUP 0x47fa */
dword far      g_dat_write_pos    = 0;                       /* DGROUP 0x47fe */
byte far       g_force_exit_card  = 0;                       /* DGROUP 0x4926 */
char far * far g_align_names[3]   = {                        /* DGROUP 0x4927 */
    "Lawful", "Neutral", "Chaotic"
};
char far * far g_castle_titles[10][2] = {                    /* DGROUP 0x4955 */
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
dword far      g_state_4a12       = 0;                       /* DGROUP 0x4a12..0x4a15 */
byte far       g_unit_lvl_min[12] = {                        /* DGROUP 0x4aee */
    0, 2, 3, 4, 5, 6, 11, 16, 20, 26, 31, 36
};
byte far       g_unit_lvl_max[12] = {                        /* DGROUP 0x4afa */
    1, 2, 3, 4, 5, 10, 15, 20, 25, 30, 35, 255
};
signed char far g_unit_filter_mode = -1;                     /* DGROUP 0x4b6d */
signed char far g_unit_filter_reg = -1;                      /* DGROUP 0x4b6e */
word far       g_econ_unit_cursor = 0;                       /* DGROUP 0x55d6 */
byte far       g_clear_ents_on_draw = 0;                     /* DGROUP 0x564c */
byte far       g_unit_card_hotkeys = 0;                      /* DGROUP 0x5ce4 */
RectSeg far    g_side_panel_rect  = { 230, 57, 319, 199, VGA_SEG }; /* DGROUP 0x5ce5 */
byte far       g_menu_gold_reg    = 0xFF;                    /* DGROUP 0x5cef */
byte far       g_menu_allow_map_click = 0;                   /* DGROUP 0x5cf0 */
byte far       g_menu_open_snd    = 0;                       /* DGROUP 0x5cf1 */

byte g_anim_counts[44] = {                                   /* DGROUP 0x5dc8 */
    5, 7, 7, 0, 2, 3, 5, 5, 1, 3, 4, 0, 1, 2, 4, 3,
    0, 2, 2, 0, 0, 1, 2, 2, 0, 1, 2, 0, 1, 3, 4, 4,
    3, 5, 7, 7, 0, 5, 9, 0, 4, 8, 255, 255
};

int  far       g_spawn_y          = 0;                       /* DGROUP 0x5df4 */
int  far       g_spawn_x          = 0;                       /* DGROUP 0x5df6 */
byte far       g_use_custom_heap  = 0;                       /* DGROUP 0x61b0 */
byte far       g_units_dirty      = 0;                       /* DGROUP 0x648e */
byte           g_cur_season       = 0;                       /* DGROUP 0x693a */
word far       g_state_6a86       = 0;                       /* DGROUP 0x6a86 */
word far       g_state_6a88       = 0;                       /* DGROUP 0x6a88 */
byte far       g_suppress_msgs    = 0;                       /* DGROUP 0x7144 */
byte far       g_last_build_reg   = 0xFF;                    /* DGROUP 0x74ac */
byte           g_cursor_drawn     = 0;                       /* DGROUP 0x78e0 */
byte           g_cursor_busy      = 1;                       /* DGROUP 0x78e1 */
byte           g_mouse_clicked    = 0;                       /* DGROUP 0x78e2 */

/* --- Uninitialized globals (originally DGROUP _BSS 0x8934..0x9499) --- */
dword far      g_build_last_tick;
DatEntry far * far g_res_8938;
byte far       g_nav_up[12];
byte far       g_nav_down[12];
byte far       g_nav_left[12];
byte far       g_nav_right[12];
byte far       g_sparkle_suppress;
byte far       g_sel_slot;
byte far       g_sel_entity;
byte far       g_party_mode;
byte far       g_saved_party_mode;
byte far       g_saved_active_party;
char far * far g_argv1;
char far * far g_argv0;
byte far       g_game_started;
byte far       g_sparkle_tick;
int  far       g_sel_ent_y;
int  far       g_sel_ent_x;
byte far       g_active_party;
dword far      g_last_font_size;
dword far      g_last_anim_tick;
dword far      g_msg_start_tick;
int            g_sub_err;
byte far       g_hud_dirty;
long far       g_state_8991;                                 /* DGROUP 0x8991..0x8994 */
byte far * far g_tile_defs;
word far       g_tile_def_count;
int  far       g_map_seed_x;
int  far       g_map_seed_y;
byte far       g_pal_hdr[8];
DatEntry far * far g_res_89a9[9];
byte far       g_party_flag_9b;
byte far       g_map_overlay_mode;
void far * far g_backdrop_sprite;
void far * far g_portrait_sprites[8];
void far * far g_bottom_bar_sprite;
DatEntry far * far g_res_89f5[3];
void far * far g_msg_box_sprite;
signed char far * far g_map_elev;
word far * far g_map_flags;
word far * far g_map_objs;
DatEntry far * far g_res_8a11;
void far * far g_font_4;
void far * far g_font_3;
void far * far g_font_2;
void far * far g_font;
DatEntry far * far g_ui_strip_8a29[32];
DatEntry far * far g_ui_strip_8aa9[24];
DatEntry far * far g_ui_strip_8b09[23];
DatEntry far * far g_ui_strip_8b65[4];
DatEntry far * far g_ui_strip_8b75[4];
DatEntry far * far g_res_8b85;
int  far       g_mouse_y;
int  far       g_mouse_x;
byte far * far g_cursor_sprites[4];
DatEntry far * far g_cursor_entries[4];
byte far       g_mouse_mbtn_flag;
byte far       g_wait_aborted;
byte far       g_river_count;
char far       g_tmp_path_buf[116];
char far       g_cfg_irq_char;
char far       g_cfg_midi_char;
char far       g_cfg_dig_char;
char far       g_sav_path[68];
char far       g_sav_dir[68];
int  far       g_proj_max_col[9];
int  far       g_proj_min_col[9];
word far       g_mini_row_end[3];
word far       g_mini_row_start[3];
int  far       g_mini_y_top[3];
int  far       g_mini_y_bot[3];
word far       g_mini_sq_side[36];
int  far       g_mini_sq_col[36];
int  far       g_mini_sq_x2[36];
int  far       g_mini_sq_x1[36];
int  far       g_mini_sq_y2[36];
int  far       g_mini_sq_y1[36];
word far       g_mini_sq_count;
word far       g_proj_row_end[9];
word far       g_proj_row_start[9];
int  far       g_proj_y_top[9];
int  far       g_proj_y_bot[9];
word far       g_proj_sq_count;
word far       g_tile_bldg_stage;
DatEntry far * far g_season_pals[9];
DatEntry far * far g_sky_banners[18];
word far       g_flat_fail_reason;
int  far       g_dig_playing;
DatEntry far * far g_drv_cmidpak;
DatEntry far * far g_drv_midpak_ad;
DatEntry far * far g_midi_drv_entries[11];
DatEntry far * far g_dig_drv_entries[11];
byte far       g_battle_both_sides;
byte far       g_combat_dirty;
byte far       g_ent_anim_active;
word far       g_combat_msg_seg;
void far * far g_fli_buf;
byte far       g_ent_map_dirty;
byte far       g_entity_count;
byte far       g_sun_anim_frame;
dword far      g_pal_cycle_tick;
byte far       g_pal_cycle_toggle;
dword far      g_sun_anim_tick;
int  far       g_mini_2d_y;
int  far       g_mini_2d_x;
int  far       g_view_2d_y;
int  far       g_view_2d_x;
word far       g_focus_last_prio;
word far       g_focus_max_prio;
byte far       g_bar_state_9016;
DatEntry far * far g_res_9017;
void far * far g_ui_sprites_901b[6];
void far * far g_ui_sprites_9033[12];
word far       g_path_fail_cnt;
word far       g_path_req_cnt;
word far       g_world_state_9067;
dword far      g_world_state_9069;                           /* DGROUP 0x9069..0x906c */
byte far       g_world_state_906d;
byte far       g_world_state_906e;
byte far       g_world_state_906f;
dword far      g_sim_last_tick;
TileOrderRec far g_cur_stance;
word far       g_anim_table_count;
AnimTable far * far g_anim_tables;
void far * far g_units;
AnimTable far * far g_fx_anim_table;
byte far       g_world_flag_9096;
word far       g_unit_count;
byte far       g_world_flag_909b;
byte far       g_input_cancelled;
byte far       g_difficulty;
byte far       g_world_id;
void far * far g_hud_frame_sprite;
void far * far g_hud_overlay_sprite;
DatEntry far * far g_res_90a8;
byte far       g_overview_unlocked;
DatEntry far * far g_demo_save_entry;
int  far       g_dat_out_fd;
word far       g_dat_count;
DatEntry far * far g_dat_cursor;
DatEntry far * far g_dat_entries;
DatEntry far * far g_font_entry_3;
DatEntry far * far g_font_entry_2;
DatEntry far * far g_font_entry_1;
DatEntry far * far g_pal_hdr_entry;
DatEntry far * far g_pal_entry;
int far        g_saved_map_x;
int far        g_saved_map_y;
signed char far g_party_exists[5];
byte far       g_world_flag_90e3;
byte far       g_world_flag_90e4;
byte far       g_world_flag_90e5;
byte far       g_temp_alloc_count;
byte far       g_has_xp_bldg;
byte far       g_view_build_cont[4];
DatEntry far * far g_ui_strip_90ee[5];
DatEntry far * far g_ui_strip_9102[8];
DatEntry far * far g_ui_strip_9122[7];
DatEntry far * far g_ui_strip_913e[7];
DatEntry far * far g_ui_strip_915a[17];
DatEntry far * far g_ui_strip_919e[14];
byte far       g_proj_active_91d6;
int far        g_view_build_slots[4];
word far       g_world_flag_91df;
word far       g_world_state_91e2;
word far       g_world_state_91e4;
word far       g_world_state_91e6;
void far * far g_map_extra;
DatEntry far * far g_ui_strip_91ec[4];
byte far       g_dialog_cancelled;
byte far       g_world_flag_9210;
char far       g_orig_cwd[80];
byte           g_slot_frame[2];
byte           g_anim_dirty;
void far * far * far g_anim_ptrs[3];
word far       g_heap_end;
word far       g_heap_start;
word far       g_lru_min_seg;
void far * far g_glyph_7f_sprite;
DatEntry far * far g_res_926c[7];
DatEntry far * far g_res_929c[3];
word far       g_world_arr_92bc[5];
word far       g_world_state_92c6;
word far       g_world_state_92c8;
word far       g_world_state_92ca;
byte far       g_world_state_92cc;
byte far       g_world_arr_92cd[2];
DatEntry far * far g_scene_sprites[31];
DatEntry far * far g_res_9358[5];
DatEntry far * far g_res_9374;
DatEntry far * far g_res_937c[3];
int            g_click_y;
int            g_click_x;
DatEntry far * far g_help_entries[34];
