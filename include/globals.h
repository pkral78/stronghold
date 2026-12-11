#ifndef STRONGHOLD_GLOBALS_H
#define STRONGHOLD_GLOBALS_H

#include "strong.h"

/*
 * Shared global variables in DGROUP (seg[80], 1410:0000) and far data segments
 * (seg[6..19]). Offsets in comments refer to the original STRONG.EXE layout.
 */

/* --- DGROUP (seg[80], 1410:0000) --- */
/* Current 19-byte tile-order record (must remain contiguous in memory) */
typedef struct {
    int         x;                /* +0x00 (DGROUP 0x9074) */
    int         y;                /* +0x02 (DGROUP 0x9076) */
    signed char stance_x[5];      /* +0x04 (DGROUP 0x9078) */
    signed char stance_y[5];      /* +0x09 (DGROUP 0x907d) */
    byte        priority[5];      /* +0x0e (DGROUP 0x9082) */
} TileOrderRec;

extern byte far       g_compass_dir;         /* DGROUP 0x00d8 */
extern byte far       g_msg_active;          /* DGROUP 0x00d9 */
extern int  far       g_party_bar_y[5];      /* DGROUP 0x00da */
extern word far       g_mouse_view_x;        /* DGROUP 0x00e4 */
extern word far       g_mouse_view_y;        /* DGROUP 0x00e6 */
extern int  far       g_mouse_drag;          /* DGROUP 0x00e8 */
extern byte far       g_mouse_pixel;         /* DGROUP 0x00ea */
extern char far * far g_class_names[7];      /* DGROUP 0x00eb */
extern char far * far g_class_plural[7];     /* DGROUP 0x0107 */
extern char far * far g_class_singular[7];   /* DGROUP 0x0123 */
extern char far * far g_class_unit_names[7]; /* DGROUP 0x013f */
extern dword far * far g_bios_ticks;         /* DGROUP 0x015b -> 0040:006c */
extern byte far       g_sparkle_frame;       /* DGROUP 0x015f */
extern byte far       g_in_tick_anim;        /* DGROUP 0x0160 */
extern byte far       g_pass_time_flag;      /* DGROUP 0x0161 */
extern byte far       g_debug_level_up;      /* DGROUP 0x0163 */
extern byte far       g_debug_flag_164;      /* DGROUP 0x0164 */
extern byte far       g_debug_flag_165;      /* DGROUP 0x0165 */
extern byte far       g_force_season_flag;   /* DGROUP 0x0166 */
extern int  far       g_promo_reentry;       /* DGROUP 0x0167 */
extern byte far       g_font_mode;           /* DGROUP 0x02f2 */
extern byte far       g_msg_delay;           /* DGROUP 0x02f3 */
extern byte far       g_msg_flag_2f4;        /* DGROUP 0x02f4 */
extern char          *err_msgs[5];           /* DGROUP 0x033e (5 far ptrs) */
extern word far       g_text_x;              /* DGROUP 0x042c */
extern word far       g_text_y;              /* DGROUP 0x042e */
extern word far       g_vga_seg;             /* DGROUP 0x0430 (init 0xA000) */
extern int  far       g_mouse_active;        /* DGROUP 0x0432 */
extern void far * far g_temp_buf_434;        /* DGROUP 0x0434 */
extern byte far       g_debug_flag;          /* DGROUP 0x0438 */
extern byte far       g_paused;              /* DGROUP 0x0439 */
extern byte far       g_anim_enabled;        /* DGROUP 0x043a */
extern RectSeg far    g_view_rect;           /* DGROUP 0x0440 */
extern RectSeg far    g_screen_rect;         /* DGROUP 0x044a */
extern RectSeg far    g_mini_rect;           /* DGROUP 0x045e */
extern RectSeg far    g_msg_rect;            /* DGROUP 0x0468 */
extern word           g_scale_masks[17];     /* DGROUP 0x0470 (indexed by scale 1..16) */
extern int  far       g_cursor_dirty;        /* DGROUP 0x04b8 */
extern int  far       g_cursor_w[4];         /* DGROUP 0x04be */
extern int  far       g_cursor_h[4];         /* DGROUP 0x04c6 */
extern int  far       g_cursor_hot_x[4];     /* DGROUP 0x04ce */
extern int  far       g_cursor_hot_y[4];     /* DGROUP 0x04d6 */
extern word far       g_cursor_shape;        /* DGROUP 0x04de */
extern byte far       g_cursor_enabled;      /* DGROUP 0x04e0 */
extern int  far       g_dat_fd;              /* DGROUP 0x04e4 */
extern word far       g_crlf_word;           /* DGROUP 0x04e6 ("\r\n") */
extern byte far * far g_remap_lut;           /* DGROUP 0x050a */
extern byte far       g_cp_passed;           /* DGROUP 0x0519 */
extern byte far       g_cp_pages[25];        /* DGROUP 0x051a */
extern byte far       g_cp_lines[25];        /* DGROUP 0x0533 */
extern char far * far g_cp_words[25];        /* DGROUP 0x054c */
extern byte far       g_proj_y_tbl[10];      /* DGROUP 0x0728 */
extern byte far       g_elev_scale[10];      /* DGROUP 0x0732 */
extern byte far       g_bldg_y_bias[6];      /* DGROUP 0x073c */
extern int  far       g_cam_base_elev;       /* DGROUP 0x0742 */
extern byte far       g_season_idx;          /* DGROUP 0x0744 */
extern byte far       g_row_scales[6];       /* DGROUP 0x0745 */
extern byte far       g_mini_y_tbl[10];      /* DGROUP 0x074b */
extern void far * far g_snd_buf_1;           /* DGROUP 0x079e (DIGPAK PCM buf) */
extern void far * far g_snd_buf_2;           /* DGROUP 0x07a2 (MIDPAK XMI buf) */
extern signed char far g_midi_loop_track;    /* DGROUP 0x07a6 */
extern signed char far g_dig_loop_track;     /* DGROUP 0x07a7 */
extern byte far       g_dig_busy_lock;       /* DGROUP 0x07a8 */
extern byte far       g_midi_busy_lock;      /* DGROUP 0x07a9 */
extern byte far       g_snd_flag_1;          /* DGROUP 0x07aa (SFX enabled) */
extern byte far       g_snd_flag_2;          /* DGROUP 0x07ab (Music enabled) */
extern char far       g_sound_active;        /* DGROUP 0x07ac (MIDPAK active) */
extern char far       g_dig_active;          /* DGROUP 0x07ad (DIGPAK active) */
extern dword far      g_ambient_tick;        /* DGROUP 0x07ae */
extern word far       g_ambient_delay;       /* DGROUP 0x07b2 */
extern byte far       g_last_dig_id;         /* DGROUP 0x07b4 */
extern byte far       g_last_midi_id;        /* DGROUP 0x07b5 */
extern void far * far g_dig_drv_raw;         /* DGROUP 0x07b6 */
extern void far * far g_buf2;                /* DGROUP 0x07ba (aligned DIGPAK drv) */
extern void far * far g_cmidpak_raw;         /* DGROUP 0x07be */
extern void far * far g_buf1;                /* DGROUP 0x07c2 (aligned CMIDPAK drv) */
extern void far * far g_midi_adv_raw;        /* DGROUP 0x07c6 */
extern void far * far g_midi_adv_aligned;    /* DGROUP 0x07ca */
extern void far * far g_midpak_ad_buf;       /* DGROUP 0x07ce */
extern byte far       g_ent_step_flag;       /* DGROUP 0x07e2 */
extern void far * far g_temp_buf_7e3;        /* DGROUP 0x07e3 */
extern void far * far g_temp_buf_7e7;        /* DGROUP 0x07e7 */
extern byte far       g_entities_dirty;      /* DGROUP 0x07eb */
extern byte far       g_ent_frame_skip;      /* DGROUP 0x07f6 */
extern byte far       g_in_menu;             /* DGROUP 0x0844 */
extern byte far       g_fx_suppress_845;     /* DGROUP 0x0845 */
extern signed char far g_bldg_filter_type;   /* DGROUP 0x0862 */
extern signed char far g_bldg_filter_reg;    /* DGROUP 0x0863 */
extern byte far       g_default_stance[19];  /* DGROUP 0x086e */
extern word far       g_seg11_count;         /* DGROUP 0x0881 */
extern word far       g_seg11_cur_idx;       /* DGROUP 0x0883 */
extern signed char far g_dir_dx[4];          /* DGROUP 0x0885 */
extern signed char far g_dir_dy[4];          /* DGROUP 0x0889 */
extern void far * far g_temp_buf_1d05;       /* DGROUP 0x1d05 */
extern byte far       g_card_mode;           /* DGROUP 0x26a8 */
extern dword far      g_world_seed;          /* DGROUP 0x26df */
extern byte far       g_allow_oom_null;      /* DGROUP 0x2a4e */
extern dword far      g_xms_bytes;           /* DGROUP 0x2a4f */
extern dword far      g_ems_bytes;           /* DGROUP 0x2a53 */
extern void far * far g_scratch_64k;         /* DGROUP 0x2a57 */
extern char far *     g_temp_strs[8];        /* DGROUP 0x2a5b */
extern byte           g_temp_str_idx;        /* DGROUP 0x2a7b */
extern byte far       g_suppress_nav_msg;    /* DGROUP 0x45b8 */
extern byte far       g_game_in_progress;    /* DGROUP 0x4756 */
extern byte far       g_loading_flag;        /* DGROUP 0x4757 */
extern DatEntry far * far g_lru_head;        /* DGROUP 0x47f6 */
extern DatEntry far * far g_lru_tail;        /* DGROUP 0x47fa */
extern dword far          g_dat_write_pos;   /* DGROUP 0x47fe */
extern byte far           g_force_exit_card; /* DGROUP 0x4926 */
extern char far * far     g_align_names[3];  /* DGROUP 0x4927 */
extern char far * far g_castle_titles[10][2]; /* DGROUP 0x4955 */
extern dword far      g_state_4a12;          /* DGROUP 0x4a12..0x4a15 */
extern byte far       g_unit_lvl_min[12];    /* DGROUP 0x4aee */
extern byte far       g_unit_lvl_max[12];    /* DGROUP 0x4afa */
extern signed char far g_unit_filter_mode;   /* DGROUP 0x4b6d */
extern signed char far g_unit_filter_reg;    /* DGROUP 0x4b6e */
extern word far       g_econ_unit_cursor;    /* DGROUP 0x55d6 */
extern byte far       g_clear_ents_on_draw;  /* DGROUP 0x564c */
extern byte far       g_unit_card_hotkeys;   /* DGROUP 0x5ce4 */
extern RectSeg far    g_side_panel_rect;     /* DGROUP 0x5ce5 */
extern byte far       g_menu_gold_reg;       /* DGROUP 0x5cef */
extern byte far       g_menu_allow_map_click;/* DGROUP 0x5cf0 */
extern byte far       g_menu_open_snd;       /* DGROUP 0x5cf1 */
extern byte           g_anim_counts[44];     /* DGROUP 0x5dc8 */
extern int  far       g_spawn_y;             /* DGROUP 0x5df4 */
extern int  far       g_spawn_x;             /* DGROUP 0x5df6 */
extern byte far       g_use_custom_heap;     /* DGROUP 0x61b0 */
extern byte far       g_units_dirty;         /* DGROUP 0x648e */
extern byte           g_cur_season;          /* DGROUP 0x693a */
extern word far       g_state_6a86;          /* DGROUP 0x6a86 */
extern word far       g_state_6a88;          /* DGROUP 0x6a88 */
extern byte far       g_suppress_msgs;       /* DGROUP 0x7144 */
extern byte far       g_last_build_reg;      /* DGROUP 0x74ac */
extern byte           g_cursor_drawn;        /* DGROUP 0x78e0 */
extern byte           g_cursor_busy;         /* DGROUP 0x78e1 */
extern byte           g_mouse_clicked;       /* DGROUP 0x78e2 */
extern dword far      g_build_last_tick;     /* DGROUP 0x8934 */
extern DatEntry far * far g_res_8938;        /* DGROUP 0x8938 */
extern byte far       g_nav_up[12];          /* DGROUP 0x893c */
extern byte far       g_nav_down[12];        /* DGROUP 0x8948 */
extern byte far       g_nav_left[12];        /* DGROUP 0x8954 */
extern byte far       g_nav_right[12];       /* DGROUP 0x8960 */
extern byte far       g_sparkle_suppress;    /* DGROUP 0x896c */
extern byte far       g_sel_slot;            /* DGROUP 0x896d */
extern byte far       g_sel_entity;          /* DGROUP 0x896e */
extern byte far       g_party_mode;          /* DGROUP 0x896f */
extern byte far       g_saved_party_mode;    /* DGROUP 0x8970 */
extern byte far       g_saved_active_party;  /* DGROUP 0x8971 */
extern char far * far g_argv1;               /* DGROUP 0x8972 */
extern char far * far g_argv0;               /* DGROUP 0x8976 */
extern byte far       g_game_started;        /* DGROUP 0x897a */
extern byte far       g_sparkle_tick;        /* DGROUP 0x897b */
extern int  far       g_sel_ent_y;           /* DGROUP 0x897c */
extern int  far       g_sel_ent_x;           /* DGROUP 0x897e */
extern byte far       g_active_party;        /* DGROUP 0x8980 */
extern dword far      g_last_font_size;      /* DGROUP 0x8982 */
extern dword far      g_last_anim_tick;      /* DGROUP 0x8986 */
extern dword far      g_msg_start_tick;      /* DGROUP 0x898a */
extern int            g_sub_err;             /* DGROUP 0x898e */
extern byte far       g_hud_dirty;           /* DGROUP 0x8990 */
extern long far       g_state_8991;          /* DGROUP 0x8991..0x8994 (common fund) */
extern byte far * far g_tile_defs;           /* DGROUP 0x8995 (DAT_2ca3_0065) */
extern word far       g_tile_def_count;      /* DGROUP 0x8999 (DAT_2ca3_0069) */
extern int  far       g_map_seed_x;          /* DGROUP 0x899d */
extern int  far       g_map_seed_y;          /* DGROUP 0x899f */
extern byte far       g_pal_hdr[8];          /* DGROUP 0x89a1 */
extern DatEntry far * far g_res_89a9[9];     /* DGROUP 0x89a9 */
extern byte far       g_party_flag_9b;       /* DGROUP 0x899b */
extern byte far       g_map_overlay_mode;    /* DGROUP 0x899c */
extern void far * far g_backdrop_sprite;     /* DGROUP 0x89cd (DAT_2ca3_009d) */
extern void far * far g_portrait_sprites[8]; /* DGROUP 0x89d1 (-0x762f) */
extern void far * far g_bottom_bar_sprite;   /* DGROUP 0x89f1 (DAT_2ca3_00c1) */
extern DatEntry far * far g_res_89f5[3];     /* DGROUP 0x89f5 */
extern void far * far g_msg_box_sprite;      /* DGROUP 0x8a01 */
extern signed char far * far g_map_elev;     /* DGROUP 0x8a05 (DAT_2ca3_00d5) */
extern word far * far g_map_flags;           /* DGROUP 0x8a09 (DAT_2ca3_00d9) */
extern word far * far g_map_objs;            /* DGROUP 0x8a0d (DAT_2ca3_00dd) */
extern DatEntry far * far g_res_8a11;        /* DGROUP 0x8a11 */
extern void far * far g_font_4;              /* DGROUP 0x8a19 */
extern void far * far g_font_3;              /* DGROUP 0x8a1d */
extern void far * far g_font_2;              /* DGROUP 0x8a21 */
extern void far * far g_font;                /* DGROUP 0x8a25 */
extern DatEntry far * far g_ui_strip_8a29[32]; /* DGROUP 0x8a29 */
extern DatEntry far * far g_ui_strip_8aa9[24]; /* DGROUP 0x8aa9 */
extern DatEntry far * far g_ui_strip_8b09[23]; /* DGROUP 0x8b09 */
extern DatEntry far * far g_ui_strip_8b65[4];  /* DGROUP 0x8b65 */
extern DatEntry far * far g_ui_strip_8b75[4];  /* DGROUP 0x8b75 */
extern DatEntry far * far g_res_8b85;        /* DGROUP 0x8b85 */
extern int  far       g_mouse_y;             /* DGROUP 0x8b8a */
extern int  far       g_mouse_x;             /* DGROUP 0x8b8c */
extern byte far * far g_cursor_sprites[4];   /* DGROUP 0x8b8e */
extern DatEntry far * far g_cursor_entries[4]; /* DGROUP 0x8b9e */
extern byte far       g_mouse_mbtn_flag;     /* DGROUP 0x8bae (DAT_2ca3_027e) */
extern byte far       g_wait_aborted;        /* DGROUP 0x8baf (DAT_2ca3_027f) */
extern byte far       g_river_count;         /* DGROUP 0x8bb0 (DAT_2ca3_0280) */
extern char far       g_tmp_path_buf[116];   /* DGROUP 0x8bb1 */
extern char far       g_cfg_irq_char;        /* DGROUP 0x8c25 (DAT_2ca3_02f5) */
extern char far       g_cfg_midi_char;       /* DGROUP 0x8c26 (DAT_2ca3_02f6) */
extern char far       g_cfg_dig_char;        /* DGROUP 0x8c27 (DAT_2ca3_02f7) */
extern char far       g_sav_path[68];        /* DGROUP 0x8c28 */
extern char far       g_sav_dir[68];         /* DGROUP 0x8c6c */
extern int  far       g_proj_max_col[9];     /* DGROUP 0x8c01 (-0x73ff) */
extern int  far       g_proj_min_col[9];     /* DGROUP 0x8c13 (-0x73ed) */
extern word far       g_mini_row_end[3];     /* DGROUP 0x8cc6 (DAT_2ca3_0396) */
extern word far       g_mini_row_start[3];   /* DGROUP 0x8ccc (DAT_2ca3_039c) */
extern int  far       g_mini_y_top[3];       /* DGROUP 0x8cd2 (DAT_2ca3_03a2) */
extern int  far       g_mini_y_bot[3];       /* DGROUP 0x8cd8 (-0x7328) */
extern word far       g_mini_sq_side[36];    /* DGROUP 0x8cde (DAT_2ca3_03ae) */
extern int  far       g_mini_sq_col[36];     /* DGROUP 0x8d26 (DAT_2ca3_03f6) */
extern int  far       g_mini_sq_x2[36];      /* DGROUP 0x8d6e (DAT_2ca3_043e) */
extern int  far       g_mini_sq_x1[36];      /* DGROUP 0x8db6 (DAT_2ca3_0486) */
extern int  far       g_mini_sq_y2[36];      /* DGROUP 0x8dfe (DAT_2ca3_04ce) */
extern int  far       g_mini_sq_y1[36];      /* DGROUP 0x8e8e (DAT_2ca3_055e) */
extern word far       g_mini_sq_count;       /* DGROUP 0x8ed6 (DAT_2ca3_05a6) */
extern word far       g_proj_row_end[9];     /* DGROUP 0x8ed8 (DAT_2ca3_05a8) */
extern word far       g_proj_row_start[9];   /* DGROUP 0x8eea (DAT_2ca3_05ba) */
extern int  far       g_proj_y_top[9];       /* DGROUP 0x8efc (DAT_2ca3_05cc) */
extern int  far       g_proj_y_bot[9];       /* DGROUP 0x8f0e (-0x70f2) */
extern word far       g_proj_sq_count;       /* DGROUP 0x8f20 (DAT_2ca3_05f0) */
extern word far       g_tile_bldg_stage;     /* DGROUP 0x8f22 (DAT_2ca3_05f2) */
extern DatEntry far * far g_season_pals[9];  /* DGROUP 0x8f24 */
extern DatEntry far * far g_sky_banners[18]; /* DGROUP 0x8f48 */
extern word far       g_flat_fail_reason;    /* DGROUP 0x8f90 (DAT_2ca3_0660) */
extern int  far       g_dig_playing;         /* DGROUP 0x8f92 */
extern DatEntry far * far g_drv_cmidpak;     /* DGROUP 0x8f94 */
extern DatEntry far * far g_drv_midpak_ad;   /* DGROUP 0x8f98 */
extern DatEntry far * far g_midi_drv_entries[11]; /* DGROUP 0x8f9c */
extern DatEntry far * far g_dig_drv_entries[11];  /* DGROUP 0x8fc8 */
extern byte far       g_battle_both_sides;   /* DGROUP 0x8ff4 (DAT_2ca3_06c4) */
extern byte far       g_combat_dirty;        /* DGROUP 0x8ff5 (DAT_2ca3_06c5) */
extern byte far       g_ent_anim_active;     /* DGROUP 0x8ff6 (DAT_2ca3_06c6) */
extern word far       g_combat_msg_seg;      /* DGROUP 0x8ff7 (DAT_2ca3_06c7) */
extern void far * far g_fli_buf;             /* DGROUP 0x8ff9 */
extern byte far       g_ent_map_dirty;       /* DGROUP 0x8ffd (DAT_2ca3_06cd) */
extern byte far       g_entity_count;        /* DGROUP 0x8ffe */
extern byte far       g_sun_anim_frame;      /* DGROUP 0x9000 (DAT_2ca3_06d0) */
extern dword far      g_pal_cycle_tick;      /* DGROUP 0x9001 (DAT_2ca3_06d1) */
extern byte far       g_pal_cycle_toggle;    /* DGROUP 0x9005 (DAT_2ca3_06d5) */
extern dword far      g_sun_anim_tick;       /* DGROUP 0x9006 (DAT_2ca3_06d6) */
extern int  far       g_mini_2d_y;           /* DGROUP 0x900a (DAT_2ca3_06da) */
extern int  far       g_mini_2d_x;           /* DGROUP 0x900c (DAT_2ca3_06dc) */
extern int  far       g_view_2d_y;           /* DGROUP 0x900e (DAT_2ca3_06de) */
extern int  far       g_view_2d_x;           /* DGROUP 0x9010 (DAT_2ca3_06e0) */
extern word far       g_focus_last_prio;     /* DGROUP 0x9012 (DAT_2ca3_06e2) */
extern word far       g_focus_max_prio;      /* DGROUP 0x9014 (DAT_2ca3_06e4) */
extern byte far       g_bar_state_9016;      /* DGROUP 0x9016 (DAT_2ca3_06e6) */
extern DatEntry far * far g_res_9017;        /* DGROUP 0x9017 */
extern void far * far g_ui_sprites_901b[6];  /* DGROUP 0x901b (-0x6fe5) */
extern void far * far g_ui_sprites_9033[12]; /* DGROUP 0x9033 (-0x6fcd) */
extern word far       g_path_fail_cnt;       /* DGROUP 0x9063 (DAT_2ca3_0733) */
extern word far       g_path_req_cnt;        /* DGROUP 0x9065 (DAT_2ca3_0735) */
extern word far       g_world_state_9067;    /* DGROUP 0x9067 (DAT_2ca3_0737) */
extern dword far      g_world_state_9069;    /* DGROUP 0x9069..0x906c (DAT_2ca3_0739) */
extern byte far       g_world_state_906d;    /* DGROUP 0x906d (DAT_2ca3_073d) */
extern byte far       g_world_state_906e;    /* DGROUP 0x906e (DAT_2ca3_073e) */
extern byte far       g_world_state_906f;    /* DGROUP 0x906f (DAT_2ca3_073f) */
extern dword far      g_sim_last_tick;       /* DGROUP 0x9070 (DAT_2ca3_0740) */
extern TileOrderRec far g_cur_stance;        /* DGROUP 0x9074..0x9086 (19-byte tile order block) */
#define g_cur_stance_x   (g_cur_stance.x)
#define g_cur_stance_y   (g_cur_stance.y)
#define g_party_stance_x (g_cur_stance.stance_x)
#define g_party_stance_y (g_cur_stance.stance_y)
#define g_party_priority (g_cur_stance.priority)
extern word far       g_anim_table_count;    /* DGROUP 0x9088 */
extern AnimTable far * far g_anim_tables;    /* DGROUP 0x908a */
extern void far * far g_units;               /* DGROUP 0x908e (DAT_2ca3_075e) */
extern AnimTable far * far g_fx_anim_table;  /* DGROUP 0x9092 (DAT_2ca3_0762) */
extern byte far       g_world_flag_9096;     /* DGROUP 0x9096 (DAT_2ca3_0766) */
extern word far       g_unit_count;          /* DGROUP 0x9097 (DAT_2ca3_0767) */
extern byte far       g_world_flag_909b;     /* DGROUP 0x909b (DAT_2ca3_076b) */
extern byte far       g_input_cancelled;     /* DGROUP 0x909c (DAT_2ca3_076c) */
extern byte far       g_difficulty;          /* DGROUP 0x909d (DAT_2ca3_076d) */
extern byte far       g_world_id;            /* DGROUP 0x909e (DAT_2ca3_076e) */
extern void far * far g_hud_frame_sprite;    /* DGROUP 0x909f (DAT_2ca3_076f) */
extern void far * far g_hud_overlay_sprite;  /* DGROUP 0x90a3 (DAT_2ca3_0773) */
extern DatEntry far * far g_res_90a8;        /* DGROUP 0x90a8 */
extern byte far       g_overview_unlocked;   /* DGROUP 0x90ae */
extern DatEntry far * far g_demo_save_entry; /* DGROUP 0x90b0 */
extern int  far       g_dat_out_fd;          /* DGROUP 0x90b4 */
extern word far       g_dat_count;           /* DGROUP 0x90b6 */
extern DatEntry far * far g_dat_cursor;      /* DGROUP 0x90b8 */
extern DatEntry far * far g_dat_entries;     /* DGROUP 0x90bc */
extern DatEntry far * far g_font_entry_3;    /* DGROUP 0x90c0 */
extern DatEntry far * far g_font_entry_2;    /* DGROUP 0x90c4 */
extern DatEntry far * far g_font_entry_1;    /* DGROUP 0x90c8 */
extern DatEntry far * far g_pal_hdr_entry;   /* DGROUP 0x90cc */
extern DatEntry far * far g_pal_entry;       /* DGROUP 0x90d0 */
extern int far        g_saved_map_x;         /* DGROUP 0x90d8 (DAT_2ca3_07a8) */
extern int far        g_saved_map_y;         /* DGROUP 0x90da (DAT_2ca3_07aa) */
extern signed char far g_party_exists[5];    /* DGROUP 0x90de */
extern byte far       g_world_flag_90e3;     /* DGROUP 0x90e3 (DAT_2ca3_07b3) */
extern byte far       g_world_flag_90e4;     /* DGROUP 0x90e4 (DAT_2ca3_07b4) */
extern byte far       g_world_flag_90e5;     /* DGROUP 0x90e5 (DAT_2ca3_07b5) */
extern byte far       g_temp_alloc_count;    /* DGROUP 0x90e6 (DAT_2ca3_07b6) */
extern byte far       g_has_xp_bldg;         /* DGROUP 0x90e8 (DAT_2ca3_07b8) */
extern byte far       g_view_build_cont[4];  /* DGROUP 0x90ea (-0x6f16) */
extern DatEntry far * far g_ui_strip_90ee[5];  /* DGROUP 0x90ee */
extern DatEntry far * far g_ui_strip_9102[8];  /* DGROUP 0x9102 */
extern DatEntry far * far g_ui_strip_9122[7];  /* DGROUP 0x9122 */
extern DatEntry far * far g_ui_strip_913e[7];  /* DGROUP 0x913e */
extern DatEntry far * far g_ui_strip_915a[17]; /* DGROUP 0x915a */
extern DatEntry far * far g_ui_strip_919e[14]; /* DGROUP 0x919e */
extern byte far       g_proj_active_91d6;    /* DGROUP 0x91d6 (DAT_2ca3_08a6) */
extern int far        g_view_build_slots[4]; /* DGROUP 0x91d7 (-0x6e29) */
extern word far       g_world_flag_91df;     /* DGROUP 0x91df (DAT_2ca3_08af) */
extern word far       g_world_state_91e2;    /* DGROUP 0x91e2 (DAT_2ca3_08b2) */
extern word far       g_world_state_91e4;    /* DGROUP 0x91e4 (DAT_2ca3_08b4) */
extern word far       g_world_state_91e6;    /* DGROUP 0x91e6 (DAT_2ca3_08b6) */
extern void far * far g_map_extra;           /* DGROUP 0x91e8 (DAT_2ca3_08b8) */
extern DatEntry far * far g_ui_strip_91ec[4];  /* DGROUP 0x91ec */
extern byte far       g_dialog_cancelled;    /* DGROUP 0x91fc (DAT_2ca3_08cc) */
extern byte far       g_world_flag_9210;     /* DGROUP 0x9210 (DAT_2ca3_08e0) */
extern char far       g_orig_cwd[80];        /* DGROUP 0x9212 */
extern byte           g_slot_frame[4];       /* DGROUP 0x91fe..0x9201 (indexed by col+2 for col=-2..+1) */
extern byte           g_anim_dirty;          /* DGROUP 0x9202 */
extern void far * far * far g_anim_ptrs[3];  /* DGROUP 0x9203 */
extern word far       g_heap_end;            /* DGROUP 0x9262 (DAT_2ca3_0932) */
extern word far       g_heap_start;          /* DGROUP 0x9264 (DAT_2ca3_0934) */
extern word far       g_lru_min_seg;         /* DGROUP 0x9266 (DAT_2ca3_0936) */
extern void far * far g_glyph_7f_sprite;     /* DGROUP 0x9268 */
extern DatEntry far * far g_res_926c[7];     /* DGROUP 0x926c */
extern DatEntry far * far g_res_929c[3];     /* DGROUP 0x929c */
extern word far       g_world_arr_92bc[5];   /* DGROUP 0x92bc */
extern word far       g_world_state_92c6;    /* DGROUP 0x92c6 (DAT_2ca3_0996) */
extern word far       g_world_state_92c8;    /* DGROUP 0x92c8 (DAT_2ca3_0998) */
extern word far       g_world_state_92ca;    /* DGROUP 0x92ca (DAT_2ca3_099a) */
extern byte far       g_world_state_92cc;    /* DGROUP 0x92cc (DAT_2ca3_099c) */
extern byte far       g_world_arr_92cd[2];   /* DGROUP 0x92cd */
extern DatEntry far * far g_scene_sprites[31]; /* DGROUP 0x92d0 */
extern DatEntry far * far g_res_9358[5];     /* DGROUP 0x9358 */
extern DatEntry far * far g_res_9374;        /* DGROUP 0x9374 */
extern DatEntry far * far g_res_937c[3];     /* DGROUP 0x937c */
extern int            g_click_y;             /* DGROUP 0x938c */
extern int            g_click_x;             /* DGROUP 0x938e */
extern DatEntry far * far g_help_entries[34]; /* DGROUP 0x9390 */

/* --- Far Data Segments (seg[6..19]) --- */
extern byte far          g_noise_lut[256];              /* seg[6]  0529:0000 */
extern word far          g_proj_sq_side[432];           /* seg[7]  0539:0000 */
extern int  far          g_proj_sq_col[432];            /* seg[7]  0539:0360 */
extern int  far          g_proj_sq_x2[432];             /* seg[7]  0539:06c0 */
extern int  far          g_proj_sq_x1[432];             /* seg[7]  0539:0a20 */
extern int  far          g_proj_sq_y2[432];             /* seg[7]  0539:0d80 */
extern int  far          g_proj_sq_y1[432];             /* seg[7]  0539:1440 */
extern word far          g_terrain_land[211];           /* seg[8]  06b3:0000 */
extern int  far          g_terrain_slope[211];          /* seg[8]  06b3:01a6 */
extern word far          g_terrain_y[211];              /* seg[8]  06b3:034c */
extern void far * far    g_snd_entries[138];            /* seg[9]  0703:0000 */
extern DisplayEntity far g_entities[24];                /* seg[10] 0726:0000 */
extern byte far          g_ent_grid_air[10][105];       /* seg[10] 0726:04e0 */
extern byte far          g_ent_grid_gnd[10][105];       /* seg[10] 0726:08fa */
extern byte far          g_seg11_items[300][19];        /* seg[11] 07f8:0000 */
extern byte far          g_bldg_hdr[270];               /* seg[12] 095d:0000 */
extern BldgDef far       g_bldg_defs[248];              /* seg[12] 095d:010e */
extern UnitDef far       g_unit_defs[42];               /* seg[12] 095d:26d6 */
extern byte far          g_bldg_anim_flags[248][3];     /* seg[12] 095d:3f48 (0x2e8 bytes) */
extern void far * far    g_bldg_sprites_b[248][3];      /* seg[12] 095d:4230 */
extern void far * far    g_bldg_sprites_a[248][3];      /* seg[12] 095d:4dd0 */
extern char far * far    g_file_names[544];             /* seg[13] 0ef4:0000 */
extern byte far          g_file_flags[544];             /* seg[13] 0ef4:0880 */
extern dword far         g_file_sizes[544];             /* seg[13] 0ef4:0aa0 */
extern dword far         g_file_pos[544];               /* seg[13] 0ef4:1320 */
extern dword far         g_file_aux[544];               /* seg[13] 0ef4:1ba0 */
extern int  far          g_file_handles[544];           /* seg[13] 0ef4:2420 */
extern void far * far    g_temp_allocs[80];             /* seg[14] 117a:0000 */
extern int  far          g_snd_file_ids[138];           /* seg[15] 118e:0000 */
extern int  far          g_snd_is_voc[138];             /* seg[15] 118e:0114 */
extern dword far         g_xp_tables[7][37];            /* seg[16] 11b1:0000 */
extern BuildQueueEntry far g_build_queue[50];           /* seg[17] 11f2:0000 */
extern SpellDef far      g_spells[15];                  /* seg[18] 122b:0000 */
extern byte far          g_cursor_save_buf[289];        /* seg[19] 124a:0000 (17x17) */

#endif /* STRONGHOLD_GLOBALS_H */
