#ifndef STRONGHOLD_GLOBALS_H
#define STRONGHOLD_GLOBALS_H

#include "strong.h"

/*
 * Shared global variables (modernized flat 32/64-bit portable model).
 * Offsets in comments refer to the original STRONG.EXE layout.
 */

/* Current 19-byte tile-order record (must remain packed/contiguous for SAVE.000) */
typedef struct PACKED {
    i16 x;            /* +0x00 (DGROUP 0x9074) */
    i16 y;            /* +0x02 (DGROUP 0x9076) */
    i8  stance_x[5];  /* +0x04 (DGROUP 0x9078) */
    i8  stance_y[5];  /* +0x09 (DGROUP 0x907d) */
    u8  priority[5];  /* +0x0e (DGROUP 0x9082) */
} TileOrderRec;
STATIC_ASSERT(sizeof(TileOrderRec) == 19, "TileOrderRec must be 19 bytes");

extern u8       g_compass_dir;         /* DGROUP 0x00d8 */
extern u8       g_msg_active;          /* DGROUP 0x00d9 */
extern i16      g_party_bar_y[5];      /* DGROUP 0x00da */
extern u16      g_mouse_view_x;        /* DGROUP 0x00e4 */
extern u16      g_mouse_view_y;        /* DGROUP 0x00e6 */
extern i16      g_mouse_drag;          /* DGROUP 0x00e8 */
extern u8       g_mouse_pixel;         /* DGROUP 0x00ea */
extern char    *g_class_names[7];      /* DGROUP 0x00eb */
extern char    *g_class_plural[7];     /* DGROUP 0x0107 */
extern char    *g_class_singular[7];   /* DGROUP 0x0123 */
extern char    *g_class_unit_names[7]; /* DGROUP 0x013f */
extern u8       g_sparkle_frame;       /* DGROUP 0x015f */
extern u8       g_in_tick_anim;        /* DGROUP 0x0160 */
extern u8       g_pass_time_flag;      /* DGROUP 0x0161 */
extern u8       g_debug_level_up;      /* DGROUP 0x0163 */
extern u8       g_debug_flag_164;      /* DGROUP 0x0164 */
extern u8       g_debug_flag_165;      /* DGROUP 0x0165 */
extern u8       g_force_season_flag;   /* DGROUP 0x0166 */
extern i16      g_promo_reentry;       /* DGROUP 0x0167 */
extern u8       g_font_mode;           /* DGROUP 0x02f2 */
extern u8       g_msg_delay;           /* DGROUP 0x02f3 */
extern u8       g_msg_flag_2f4;        /* DGROUP 0x02f4 */
extern char    *err_msgs[5];           /* DGROUP 0x033e */
extern u16      g_text_x;              /* DGROUP 0x042c */
extern u16      g_text_y;              /* DGROUP 0x042e */
extern u8      *g_vga_fb;              /* replaces g_vga_seg (init g_screen_fb) */
extern i16      g_mouse_active;        /* DGROUP 0x0432 */
extern void    *g_temp_buf_434;        /* DGROUP 0x0434 */
extern u8       g_debug_flag;          /* DGROUP 0x0438 */
extern u8       g_paused;              /* DGROUP 0x0439 */
extern u8       g_anim_enabled;        /* DGROUP 0x043a */
extern RectBuf  g_view_rect;           /* DGROUP 0x0440 */
extern RectBuf  g_screen_rect;         /* DGROUP 0x044a */
extern RectBuf  g_mini_rect;           /* DGROUP 0x045e */
extern RectBuf  g_msg_rect;            /* DGROUP 0x0468 */
extern u16      g_scale_masks[17];     /* DGROUP 0x0470 (indexed by scale 1..16) */
extern i16      g_cursor_dirty;        /* DGROUP 0x04b8 */
extern i16      g_cursor_w[4];         /* DGROUP 0x04be */
extern i16      g_cursor_h[4];         /* DGROUP 0x04c6 */
extern i16      g_cursor_hot_x[4];     /* DGROUP 0x04ce */
extern i16      g_cursor_hot_y[4];     /* DGROUP 0x04d6 */
extern u16      g_cursor_shape;        /* DGROUP 0x04de */
extern u8       g_cursor_enabled;      /* DGROUP 0x04e0 */
extern int      g_dat_fd;              /* DGROUP 0x04e4 */
extern u16      g_crlf_word;           /* DGROUP 0x04e6 ("\r\n") */
extern u8      *g_remap_lut;           /* DGROUP 0x050a */
extern u8       g_cp_passed;           /* DGROUP 0x0519 */
extern u8       g_cp_pages[25];        /* DGROUP 0x051a */
extern u8       g_cp_lines[25];        /* DGROUP 0x0533 */
extern char    *g_cp_words[25];        /* DGROUP 0x054c */
extern u8       g_proj_y_tbl[10];      /* DGROUP 0x0728 */
extern u8       g_elev_scale[10];      /* DGROUP 0x0732 */
extern u8       g_bldg_y_bias[6];      /* DGROUP 0x073c */
extern i16      g_cam_base_elev;       /* DGROUP 0x0742 */
extern u8       g_season_idx;          /* DGROUP 0x0744 */
extern u8       g_row_scales[6];       /* DGROUP 0x0745 */
extern u8       g_mini_y_tbl[10];      /* DGROUP 0x074b */
extern void    *g_snd_buf_1;           /* DGROUP 0x079e (DIGPAK PCM buf) */
extern void    *g_snd_buf_2;           /* DGROUP 0x07a2 (MIDPAK XMI buf) */
extern i8       g_midi_loop_track;     /* DGROUP 0x07a6 */
extern i8       g_dig_loop_track;      /* DGROUP 0x07a7 */
extern u8       g_dig_busy_lock;       /* DGROUP 0x07a8 */
extern u8       g_midi_busy_lock;      /* DGROUP 0x07a9 */
extern u8       g_snd_flag_1;          /* DGROUP 0x07aa (SFX enabled) */
extern u8       g_snd_flag_2;          /* DGROUP 0x07ab (Music enabled) */
extern char     g_sound_active;        /* DGROUP 0x07ac (MIDPAK active) */
extern char     g_dig_active;          /* DGROUP 0x07ad (DIGPAK active) */
extern u32      g_ambient_tick;        /* DGROUP 0x07ae */
extern u16      g_ambient_delay;       /* DGROUP 0x07b2 */
extern u8       g_last_dig_id;         /* DGROUP 0x07b4 */
extern u8       g_last_midi_id;        /* DGROUP 0x07b5 */
extern void    *g_dig_drv_raw;         /* DGROUP 0x07b6 */
extern void    *g_buf2;                /* DGROUP 0x07ba */
extern void    *g_cmidpak_raw;         /* DGROUP 0x07be */
extern void    *g_buf1;                /* DGROUP 0x07c2 */
extern void    *g_midi_adv_raw;        /* DGROUP 0x07c6 */
extern void    *g_midi_adv_aligned;    /* DGROUP 0x07ca */
extern void    *g_midpak_ad_buf;       /* DGROUP 0x07ce */
extern u8       g_ent_step_flag;       /* DGROUP 0x07e2 */
extern void    *g_temp_buf_7e3;        /* DGROUP 0x07e3 */
extern void    *g_temp_buf_7e7;        /* DGROUP 0x07e7 */
extern u8       g_entities_dirty;      /* DGROUP 0x07eb */
extern u8       g_ent_frame_skip;      /* DGROUP 0x07f6 */
extern u8       g_in_menu;             /* DGROUP 0x0844 */
extern u8       g_fx_suppress_845;     /* DGROUP 0x0845 */
extern i8       g_bldg_filter_type;    /* DGROUP 0x0862 */
extern i8       g_bldg_filter_reg;     /* DGROUP 0x0863 */
extern u8       g_default_stance[19];  /* DGROUP 0x086e */
extern u16      g_seg11_count;         /* DGROUP 0x0881 */
extern u16      g_seg11_cur_idx;       /* DGROUP 0x0883 */
extern i8       g_dir_dx[4];           /* DGROUP 0x0885 */
extern i8       g_dir_dy[4];           /* DGROUP 0x0889 */
extern void    *g_temp_buf_1d05;       /* DGROUP 0x1d05 */
extern u8       g_card_mode;           /* DGROUP 0x26a8 */
extern u32      g_world_seed;          /* DGROUP 0x26df */
extern u8       g_allow_oom_null;      /* DGROUP 0x2a4e */
extern char    *g_temp_strs[8];        /* DGROUP 0x2a5b */
extern u8       g_temp_str_idx;        /* DGROUP 0x2a7b */
extern u8       g_suppress_nav_msg;    /* DGROUP 0x45b8 */
extern u8       g_game_in_progress;    /* DGROUP 0x4756 */
extern u8       g_loading_flag;        /* DGROUP 0x4757 */
extern u32      g_dat_write_pos;       /* DGROUP 0x47fe */
extern u8      *g_dat_image;           /* full in-RAM STRONG.DAT image */
extern u32      g_dat_image_size;      /* size of STRONG.DAT image in bytes */
extern u32      g_dat_entry_count;     /* number of parsed entries in STRONG.DAT */
extern u8       g_force_exit_card;     /* DGROUP 0x4926 */
extern char    *g_align_names[3];      /* DGROUP 0x4927 */
extern char    *g_castle_titles[10][2]; /* DGROUP 0x4955 */
extern u32      g_state_4a12;          /* DGROUP 0x4a12..0x4a15 */
extern u8       g_unit_lvl_min[12];    /* DGROUP 0x4aee */
extern u8       g_unit_lvl_max[12];    /* DGROUP 0x4afa */
extern i8       g_unit_filter_mode;    /* DGROUP 0x4b6d */
extern i8       g_unit_filter_reg;     /* DGROUP 0x4b6e */
extern u16      g_econ_unit_cursor;    /* DGROUP 0x55d6 */
extern u8       g_clear_ents_on_draw;  /* DGROUP 0x564c */
extern u8       g_unit_card_hotkeys;   /* DGROUP 0x5ce4 */
extern RectBuf  g_side_panel_rect;     /* DGROUP 0x5ce5 */
extern u8       g_menu_gold_reg;       /* DGROUP 0x5cef */
extern u8       g_menu_allow_map_click;/* DGROUP 0x5cf0 */
extern u8       g_menu_open_snd;       /* DGROUP 0x5cf1 */
extern u8       g_anim_counts[44];     /* DGROUP 0x5dc8 */
extern i16      g_spawn_y;             /* DGROUP 0x5df4 */
extern i16      g_spawn_x;             /* DGROUP 0x5df6 */
extern u8       g_units_dirty;         /* DGROUP 0x648e */
extern u8       g_cur_season;          /* DGROUP 0x693a */
extern u16      g_state_6a86;          /* DGROUP 0x6a86 */
extern u16      g_state_6a88;          /* DGROUP 0x6a88 */
extern u8       g_suppress_msgs;       /* DGROUP 0x7144 */
extern u8       g_last_build_reg;      /* DGROUP 0x74ac */
extern u8       g_cursor_drawn;        /* DGROUP 0x78e0 */
extern u8       g_cursor_busy;         /* DGROUP 0x78e1 */
extern u8       g_mouse_clicked;       /* DGROUP 0x78e2 */
extern u32      g_build_last_tick;     /* DGROUP 0x8934 */
extern DatEntry *g_res_8938;           /* DGROUP 0x8938 */
extern u8       g_nav_up[12];          /* DGROUP 0x893c */
extern u8       g_nav_down[12];        /* DGROUP 0x8948 */
extern u8       g_nav_left[12];        /* DGROUP 0x8954 */
extern u8       g_nav_right[12];       /* DGROUP 0x8960 */
extern u8       g_sparkle_suppress;    /* DGROUP 0x896c */
extern u8       g_sel_slot;            /* DGROUP 0x896d */
extern u8       g_sel_entity;          /* DGROUP 0x896e */
extern u8       g_party_mode;          /* DGROUP 0x896f */
extern u8       g_saved_party_mode;    /* DGROUP 0x8970 */
extern u8       g_saved_active_party;  /* DGROUP 0x8971 */
extern char    *g_argv1;               /* DGROUP 0x8972 */
extern char    *g_argv0;               /* DGROUP 0x8976 */
extern u8       g_game_started;        /* DGROUP 0x897a */
extern u8       g_sparkle_tick;        /* DGROUP 0x897b */
extern i16      g_sel_ent_y;           /* DGROUP 0x897c */
extern i16      g_sel_ent_x;           /* DGROUP 0x897e */
extern u8       g_active_party;        /* DGROUP 0x8980 */
extern u32      g_last_font_size;      /* DGROUP 0x8982 */
extern u32      g_last_anim_tick;      /* DGROUP 0x8986 */
extern u32      g_msg_start_tick;      /* DGROUP 0x898a */
extern i16      g_sub_err;             /* DGROUP 0x898e */
extern u8       g_hud_dirty;           /* DGROUP 0x8990 */
extern i32      g_state_8991;          /* DGROUP 0x8991..0x8994 (common fund) */
extern u8      *g_tile_defs;           /* DGROUP 0x8995 */
extern u16      g_tile_def_count;      /* DGROUP 0x8999 */
extern i16      g_map_seed_x;          /* DGROUP 0x899d */
extern i16      g_map_seed_y;          /* DGROUP 0x899f */
extern u8       g_pal_hdr[8];          /* DGROUP 0x89a1 */
extern DatEntry *g_res_89a9[9];        /* DGROUP 0x89a9 */
extern u8       g_party_flag_9b;       /* DGROUP 0x899b */
extern u8       g_map_overlay_mode;    /* DGROUP 0x899c */
extern void    *g_backdrop_sprite;     /* DGROUP 0x89cd */
extern void    *g_portrait_sprites[8]; /* DGROUP 0x89d1 */
extern void    *g_bottom_bar_sprite;   /* DGROUP 0x89f1 */
extern DatEntry *g_res_89f5[3];        /* DGROUP 0x89f5 */
extern void    *g_msg_box_sprite;      /* DGROUP 0x8a01 */
extern i8      *g_map_elev;            /* DGROUP 0x8a05 */
extern u16     *g_map_flags;           /* DGROUP 0x8a09 */
extern u16     *g_map_objs;            /* DGROUP 0x8a0d */
extern DatEntry *g_res_8a11;           /* DGROUP 0x8a11 */
extern void    *g_font_4;              /* DGROUP 0x8a19 */
extern void    *g_font_3;              /* DGROUP 0x8a1d */
extern void    *g_font_2;              /* DGROUP 0x8a21 */
extern void    *g_font;                /* DGROUP 0x8a25 */
extern DatEntry *g_ui_strip_8a29[32];  /* DGROUP 0x8a29 */
extern DatEntry *g_ui_strip_8aa9[24];  /* DGROUP 0x8aa9 */
extern DatEntry *g_ui_strip_8b09[23];  /* DGROUP 0x8b09 */
extern DatEntry *g_ui_strip_8b65[4];   /* DGROUP 0x8b65 */
extern DatEntry *g_ui_strip_8b75[4];   /* DGROUP 0x8b75 */
extern DatEntry *g_res_8b85;           /* DGROUP 0x8b85 */
extern i16      g_mouse_y;             /* DGROUP 0x8b8a */
extern i16      g_mouse_x;             /* DGROUP 0x8b8c */
extern u8      *g_cursor_sprites[4];   /* DGROUP 0x8b8e */
extern DatEntry *g_cursor_entries[4];  /* DGROUP 0x8b9e */
extern u8       g_mouse_mbtn_flag;     /* DGROUP 0x8bae */
extern u8       g_wait_aborted;        /* DGROUP 0x8baf */
extern u8       g_river_count;         /* DGROUP 0x8bb0 */
extern char     g_tmp_path_buf[116];   /* DGROUP 0x8bb1 */
extern char     g_cfg_irq_char;        /* DGROUP 0x8c25 */
extern char     g_cfg_midi_char;       /* DGROUP 0x8c26 */
extern char     g_cfg_dig_char;        /* DGROUP 0x8c27 */
extern char     g_sav_path[68];        /* DGROUP 0x8c28 */
extern char     g_sav_dir[68];         /* DGROUP 0x8c6c */
extern i16      g_proj_max_col[9];     /* DGROUP 0x8c01 */
extern i16      g_proj_min_col[9];     /* DGROUP 0x8c13 */
extern u16      g_mini_row_end[3];     /* DGROUP 0x8cc6 */
extern u16      g_mini_row_start[3];   /* DGROUP 0x8ccc */
extern i16      g_mini_y_top[3];       /* DGROUP 0x8cd2 */
extern i16      g_mini_y_bot[3];       /* DGROUP 0x8cd8 */
extern u16      g_mini_sq_side[36];    /* DGROUP 0x8cde */
extern i16      g_mini_sq_col[36];     /* DGROUP 0x8d26 */
extern i16      g_mini_sq_x2[36];      /* DGROUP 0x8d6e */
extern i16      g_mini_sq_x1[36];      /* DGROUP 0x8db6 */
extern i16      g_mini_sq_y2[36];      /* DGROUP 0x8dfe */
extern i16      g_mini_sq_y1[36];      /* DGROUP 0x8e8e */
extern u16      g_mini_sq_count;       /* DGROUP 0x8ed6 */
extern u16      g_proj_row_end[9];     /* DGROUP 0x8ed8 */
extern u16      g_proj_row_start[9];   /* DGROUP 0x8eea */
extern i16      g_proj_y_top[9];       /* DGROUP 0x8efc */
extern i16      g_proj_y_bot[9];       /* DGROUP 0x8f0e */
extern u16      g_proj_sq_count;       /* DGROUP 0x8f20 */
extern u16      g_tile_bldg_stage;     /* DGROUP 0x8f22 */
extern DatEntry *g_season_pals[9];     /* DGROUP 0x8f24 */
extern DatEntry *g_sky_banners[18];    /* DGROUP 0x8f48 */
extern u16      g_flat_fail_reason;    /* DGROUP 0x8f90 */
extern i16      g_dig_playing;         /* DGROUP 0x8f92 */
extern DatEntry *g_drv_cmidpak;        /* DGROUP 0x8f94 */
extern DatEntry *g_drv_midpak_ad;      /* DGROUP 0x8f98 */
extern DatEntry *g_midi_drv_entries[11]; /* DGROUP 0x8f9c */
extern DatEntry *g_dig_drv_entries[11];  /* DGROUP 0x8fc8 */
extern u8       g_battle_both_sides;   /* DGROUP 0x8ff4 */
extern u8       g_combat_dirty;        /* DGROUP 0x8ff5 */
extern u8       g_ent_anim_active;     /* DGROUP 0x8ff6 */
extern u8      *g_combat_msg_fb;       /* replaces g_combat_msg_seg (init g_screen_fb) */
extern void    *g_fli_buf;             /* DGROUP 0x8ff9 */
extern u8       g_ent_map_dirty;       /* DGROUP 0x8ffd */
extern u8       g_entity_count;        /* DGROUP 0x8ffe */
extern u8       g_sun_anim_frame;      /* DGROUP 0x9000 */
extern u32      g_pal_cycle_tick;      /* DGROUP 0x9001 */
extern u8       g_pal_cycle_toggle;    /* DGROUP 0x9005 */
extern u32      g_sun_anim_tick;       /* DGROUP 0x9006 */
extern i16      g_mini_2d_y;           /* DGROUP 0x900a */
extern i16      g_mini_2d_x;           /* DGROUP 0x900c */
extern i16      g_view_2d_y;           /* DGROUP 0x900e */
extern i16      g_view_2d_x;           /* DGROUP 0x9010 */
extern u16      g_focus_last_prio;     /* DGROUP 0x9012 */
extern u16      g_focus_max_prio;      /* DGROUP 0x9014 */
extern u8       g_bar_state_9016;      /* DGROUP 0x9016 */
extern DatEntry *g_res_9017;           /* DGROUP 0x9017 */
extern void    *g_ui_sprites_901b[6];  /* DGROUP 0x901b */
extern void    *g_ui_sprites_9033[12]; /* DGROUP 0x9033 */
extern u16      g_path_fail_cnt;       /* DGROUP 0x9063 */
extern u16      g_path_req_cnt;        /* DGROUP 0x9065 */
extern u16      g_world_state_9067;    /* DGROUP 0x9067 */
extern u32      g_world_state_9069;    /* DGROUP 0x9069..0x906c */
extern u8       g_world_state_906d;    /* DGROUP 0x906d */
extern u8       g_world_state_906e;    /* DGROUP 0x906e */
extern u8       g_world_state_906f;    /* DGROUP 0x906f */
extern u32      g_sim_last_tick;       /* DGROUP 0x9070 */
extern TileOrderRec g_cur_stance;      /* DGROUP 0x9074..0x9086 (19-byte tile order block) */
#define g_cur_stance_x   (g_cur_stance.x)
#define g_cur_stance_y   (g_cur_stance.y)
#define g_party_stance_x (g_cur_stance.stance_x)
#define g_party_stance_y (g_cur_stance.stance_y)
#define g_party_priority (g_cur_stance.priority)
extern u16       g_anim_table_count;   /* DGROUP 0x9088 */
extern AnimTable *g_anim_tables;       /* DGROUP 0x908a */
extern void     *g_units;              /* DGROUP 0x908e */
extern AnimTable *g_fx_anim_table;     /* DGROUP 0x9092 */
extern u8        g_world_flag_9096;    /* DGROUP 0x9096 */
extern u16       g_unit_count;         /* DGROUP 0x9097 */
extern u8        g_world_flag_909b;    /* DGROUP 0x909b */
extern u8        g_input_cancelled;    /* DGROUP 0x909c */
extern u8        g_difficulty;         /* DGROUP 0x909d */
extern u8        g_world_id;           /* DGROUP 0x909e */
extern void     *g_hud_frame_sprite;   /* DGROUP 0x909f */
extern void     *g_hud_overlay_sprite; /* DGROUP 0x90a3 */
extern DatEntry *g_res_90a8;           /* DGROUP 0x90a8 */
extern u8        g_overview_unlocked;  /* DGROUP 0x90ae */
extern DatEntry *g_demo_save_entry;    /* DGROUP 0x90b0 */
extern int       g_dat_out_fd;         /* DGROUP 0x90b4 */
extern u16       g_dat_count;          /* DGROUP 0x90b6 */
extern DatEntry *g_dat_cursor;         /* DGROUP 0x90b8 */
extern DatEntry *g_dat_entries;        /* DGROUP 0x90bc */
extern DatEntry *g_font_entry_3;       /* DGROUP 0x90c0 */
extern DatEntry *g_font_entry_2;       /* DGROUP 0x90c4 */
extern DatEntry *g_font_entry_1;       /* DGROUP 0x90c8 */
extern DatEntry *g_pal_hdr_entry;      /* DGROUP 0x90cc */
extern DatEntry *g_pal_entry;          /* DGROUP 0x90d0 */
extern i16       g_saved_map_x;        /* DGROUP 0x90d8 */
extern i16       g_saved_map_y;        /* DGROUP 0x90da */
extern i8        g_party_exists[5];    /* DGROUP 0x90de */
extern u8        g_world_flag_90e3;    /* DGROUP 0x90e3 */
extern u8        g_world_flag_90e4;    /* DGROUP 0x90e4 */
extern u8        g_world_flag_90e5;    /* DGROUP 0x90e5 */
extern u8        g_temp_alloc_count;   /* DGROUP 0x90e6 */
extern u8        g_has_xp_bldg;        /* DGROUP 0x90e8 */
extern u8        g_view_build_cont[4]; /* DGROUP 0x90ea */
extern DatEntry *g_ui_strip_90ee[5];   /* DGROUP 0x90ee */
extern DatEntry *g_ui_strip_9102[8];   /* DGROUP 0x9102 */
extern DatEntry *g_ui_strip_9122[7];   /* DGROUP 0x9122 */
extern DatEntry *g_ui_strip_913e[7];   /* DGROUP 0x913e */
extern DatEntry *g_ui_strip_915a[17];  /* DGROUP 0x915a */
extern DatEntry *g_ui_strip_919e[14];  /* DGROUP 0x919e */
extern u8        g_proj_active_91d6;   /* DGROUP 0x91d6 */
extern i16       g_view_build_slots[4];/* DGROUP 0x91d7 */
extern u16       g_world_flag_91df;    /* DGROUP 0x91df */
extern u16       g_world_state_91e2;   /* DGROUP 0x91e2 */
extern u16       g_world_state_91e4;   /* DGROUP 0x91e4 */
extern u16       g_world_state_91e6;   /* DGROUP 0x91e6 */
extern void     *g_map_extra;          /* DGROUP 0x91e8 */
extern DatEntry *g_ui_strip_91ec[4];   /* DGROUP 0x91ec */
extern u8        g_dialog_cancelled;   /* DGROUP 0x91fc */
extern u8        g_world_flag_9210;    /* DGROUP 0x9210 */
extern char      g_orig_cwd[80];       /* DGROUP 0x9212 */
extern u8        g_slot_frame[4];      /* DGROUP 0x91fe..0x9201 */
extern u8        g_anim_dirty;         /* DGROUP 0x9202 */
extern void    **g_anim_ptrs[3];       /* DGROUP 0x9203 */
extern void     *g_glyph_7f_sprite;    /* DGROUP 0x9268 */
extern DatEntry *g_res_926c[7];        /* DGROUP 0x926c */
extern DatEntry *g_res_929c[3];        /* DGROUP 0x929c */
extern u16       g_world_arr_92bc[5];  /* DGROUP 0x92bc */
extern u16       g_world_state_92c6;   /* DGROUP 0x92c6 */
extern u16       g_world_state_92c8;   /* DGROUP 0x92c8 */
extern u16       g_world_state_92ca;   /* DGROUP 0x92ca */
extern u8        g_world_state_92cc;   /* DGROUP 0x92cc */
extern u8        g_world_arr_92cd[2];  /* DGROUP 0x92cd */
extern DatEntry *g_scene_sprites[31];  /* DGROUP 0x92d0 */
extern DatEntry *g_res_9358[5];        /* DGROUP 0x9358 */
extern DatEntry *g_res_9374;           /* DGROUP 0x9374 */
extern DatEntry *g_res_937c[3];        /* DGROUP 0x937c */
extern i16       g_click_y;            /* DGROUP 0x938c */
extern i16       g_click_x;            /* DGROUP 0x938e */
extern DatEntry *g_help_entries[34];   /* DGROUP 0x9390 */

/* --- Former Far Data Arrays --- */
extern u8              g_noise_lut[256];              /* seg[6] */
extern u16             g_proj_sq_side[432];           /* seg[7] */
extern i16             g_proj_sq_col[432];            /* seg[7] */
extern i16             g_proj_sq_x2[432];             /* seg[7] */
extern i16             g_proj_sq_x1[432];             /* seg[7] */
extern i16             g_proj_sq_y2[432];             /* seg[7] */
extern i16             g_proj_sq_y1[432];             /* seg[7] */
extern u16             g_terrain_land[211];           /* seg[8] */
extern i16             g_terrain_slope[211];          /* seg[8] */
extern u16             g_terrain_y[211];              /* seg[8] */
extern void           *g_snd_entries[138];            /* seg[9] */
extern DisplayEntity   g_entities[24];                /* seg[10] */
extern u8              g_ent_grid_air[10][105];       /* seg[10] */
extern u8              g_ent_grid_gnd[10][105];       /* seg[10] */
extern u8              g_seg11_items[300][19];        /* seg[11] */
extern u8              g_bldg_hdr[270];               /* seg[12] */
extern BldgDef         g_bldg_defs[248];              /* seg[12] */
extern UnitDef         g_unit_defs[42];               /* seg[12] */
extern UnitRuntime     g_unit_rt[42];                 /* parallel runtime ptrs for g_unit_defs */
extern u8              g_bldg_anim_flags[248][3];     /* seg[12] */
extern void           *g_bldg_sprites_b[248][3];      /* seg[12] */
extern void           *g_bldg_sprites_a[248][3];      /* seg[12] */
extern char           *g_file_names[544];             /* seg[13] */
extern u8              g_file_flags[544];             /* seg[13] */
extern u32             g_file_sizes[544];             /* seg[13] */
extern u32             g_file_pos[544];               /* seg[13] */
extern u32             g_file_aux[544];               /* seg[13] */
extern int             g_file_handles[544];           /* seg[13] */
extern void           *g_temp_allocs[80];             /* seg[14] */
extern i16             g_snd_file_ids[138];           /* seg[15] */
extern i16             g_snd_is_voc[138];             /* seg[15] */
extern u32             g_xp_tables[7][37];            /* seg[16] */
extern BuildQueueEntry g_build_queue[50];             /* seg[17] */
extern SpellDef        g_spells[15];                  /* seg[18] */
extern u8              g_cursor_save_buf[289];        /* seg[19] (17x17) */

#endif /* STRONGHOLD_GLOBALS_H */
