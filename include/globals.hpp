#pragma once

#include "game_types.hpp"

namespace stronghold {

/*
 * Remaining HUD, UI, camera, projection, input, menu, config & debug globals.
 * WorldState, BattleScene, and immutable data tables have been migrated out;
 * these remaining HUD/UI/App globals are scheduled for Task 5 (HudState + GameApp).
 */

/* =========================================================================
 * 1. Video, Framebuffers & 3D/2D Projection
 * ========================================================================= */

/* Active framebuffers and clipping rectangles */
extern u8      *g_vga_fb;              /* active 320x200 target framebuffer (default g_screen_fb) */
extern u8      *g_combat_msg_fb;       /* framebuffer for combat status banner */
extern RectBuf  g_view_rect;           /* main isometric viewport clip rect (12,7)-(222,150) */
extern RectBuf  g_screen_rect;         /* full-screen clip rect (0,0)-(319,199) */
extern RectBuf  g_mini_rect;           /* minimap clip rect (239,7)-(308,54) */
extern RectBuf  g_msg_rect;            /* bottom message box clip rect (29,156)-(207,199) */
extern RectBuf  g_side_panel_rect;     /* right side panel clip rect (230,57)-(319,199) */
void            init_view_rects(u8 *screen_fb);
extern void    *g_view_save_top;       /* saved viewport top half for entity erase/redraw */
extern void    *g_view_save_bot;       /* saved viewport bottom half for entity erase/redraw */
extern void    *g_fli_buf;             /* scratch buffer for FLI cutscene decoding */

/* Palette, scaling masks & dithering */
extern u16      g_scale_masks[17];     /* horizontal bitmasks for sprite scaling 1..16 */
extern u8      *g_remap_lut;           /* active 256-byte color remap table */
extern u8       g_pal_hdr[8];          /* header bytes of active palette resource */
extern u32      g_pal_cycle_tick;      /* last tick for water/fire palette cycling */
extern u8       g_pal_cycle_toggle;    /* current palette cycle phase */
extern u8       g_noise_lut[256];      /* terrain dithering noise lookup table */

/* 3D isometric & minimap projection tables */
extern u8       g_proj_y_tbl[10];      /* base screen Y per depth row */
extern u8       g_elev_scale[10];      /* elevation pixel scale per depth row */
extern u8       g_bldg_y_bias[6];      /* building vertical anchor bias per row */
extern i16      g_cam_base_elev;       /* camera reference tile elevation */
extern u8       g_row_scales[6];       /* sprite scale factor per depth row */
extern u8       g_mini_y_tbl[10];      /* minimap elevation Y table */
extern i16      g_proj_max_col[9];     /* rightmost visible tile column per row */
extern i16      g_proj_min_col[9];     /* leftmost visible tile column per row */
extern u16      g_proj_row_end[9];     /* end index in g_proj_sq_* per row */
extern u16      g_proj_row_start[9];   /* start index in g_proj_sq_* per row */
extern i16      g_proj_y_top[9];       /* row bounding top Y */
extern i16      g_proj_y_bot[9];       /* row bounding bottom Y */
extern u16      g_proj_sq_count;       /* active projected tiles in main viewport */
extern u16      g_proj_sq_side[432];   /* projected tile hit-test side info */
extern i16      g_proj_sq_col[432];    /* projected tile column index */
extern i16      g_proj_sq_x1[432];     /* projected tile left X */
extern i16      g_proj_sq_x2[432];     /* projected tile right X */
extern i16      g_proj_sq_y1[432];     /* projected tile top Y */
extern i16      g_proj_sq_y2[432];     /* projected tile bottom Y */
extern u16      g_mini_row_end[3];     /* minimap row end indices */
extern u16      g_mini_row_start[3];   /* minimap row start indices */
extern i16      g_mini_y_top[3];       /* minimap row top Y bounds */
extern i16      g_mini_y_bot[3];       /* minimap row bottom Y bounds */
extern u16      g_mini_sq_side[36];    /* minimap projected tile side info */
extern i16      g_mini_sq_col[36];     /* minimap projected tile column index */
extern i16      g_mini_sq_x1[36];      /* minimap projected tile left X */
extern i16      g_mini_sq_x2[36];      /* minimap projected tile right X */
extern i16      g_mini_sq_y1[36];      /* minimap projected tile top Y */
extern i16      g_mini_sq_y2[36];      /* minimap projected tile bottom Y */
extern u16      g_mini_sq_count;       /* active projected tiles in minimap */
extern u16      g_terrain_land[211];   /* horizon occlusion buffer: land flags */
extern i16      g_terrain_slope[211];  /* horizon occlusion buffer: slope values */
extern u16      g_terrain_y[211];      /* horizon occlusion buffer: screen Y */

/* Camera, view mode & ambient HUD animations */
extern u8       g_compass_dir;         /* camera facing (0=N, 1=E, 2=S, 3=W) */
extern u8       g_view_2d_pref;        /* non-zero when player prefers 2D map view */
extern u8       g_map_overlay_mode;    /* active 2D map overlay mode */
extern i16      g_mini_2d_x;           /* 2D minimap center tile X */
extern i16      g_mini_2d_y;           /* 2D minimap center tile Y */
extern i16      g_view_2d_x;           /* 2D main map center tile X */
extern i16      g_view_2d_y;           /* 2D main map center tile Y */
extern i16      g_saved_map_x;         /* saved camera X before modal view */
extern i16      g_saved_map_y;         /* saved camera Y before modal view */
extern u8       g_overview_unlocked;   /* non-zero once world overview is available */
extern u8       g_anim_enabled;        /* global animation enable flag */
extern u8       g_anim_dirty;          /* non-zero when animated tiles need redraw */
extern u8       g_in_tick_anim;        /* re-entrancy guard for tick animations */
extern u32      g_last_anim_tick;      /* timer tick of last animation step */
extern u8       g_sun_anim_suppress;   /* suppress sun/season icon animation */
extern u8       g_sun_anim_frame;      /* current sun/hourglass animation frame */
extern u32      g_sun_anim_tick;       /* timer tick of last sun animation frame */
extern u8       g_sparkle_frame;       /* current UI selection sparkle frame */
extern u8       g_sparkle_tick;        /* sparkle frame delay counter */
extern u8       g_sparkle_suppress;    /* suppress sparkle overlay while drawing */
extern void    *g_sparkle_save_buf;    /* saved background behind selection sparkle */

/* Viewport scaffolding animation slots */
extern u8       g_scaffold_anim_active;/* non-zero while construction workers animate */
extern i16      g_view_build_slots[4]; /* build-queue indices visible in viewport */
extern u8       g_view_build_cont[4];  /* continuation flags for visible build slots */
extern u8       g_slot_frame[4];       /* animation frame counters for 4 build slots */

/* =========================================================================
 * 2. Dialog / HUD Keyboard Focus, Party UI & Modal Input
 * ========================================================================= */

extern u8       g_input_cancelled;     /* set when modal input is cancelled */
extern u8       g_active_party;        /* currently selected player party (0..4, 5=none) */
extern u8       g_party_mode;          /* active party command/order mode */
extern u8       g_saved_party_mode;    /* saved party mode across dialogs */
extern u8       g_saved_active_party;  /* saved active party across dialogs */

/* Dialog / HUD keyboard focus links */
extern u8       g_nav_up[12];          /* up-arrow button transition table */
extern u8       g_nav_down[12];        /* down-arrow button transition table */
extern u8       g_nav_left[12];        /* left-arrow button transition table */
extern u8       g_nav_right[12];       /* right-arrow button transition table */

/* =========================================================================
 * 3. GAME.CFG Audio Selectors
 * ========================================================================= */

extern char     g_cfg_irq_char;        /* GAME.CFG sound IRQ selector char */
extern char     g_cfg_midi_char;       /* GAME.CFG music card selector char */
extern char     g_cfg_dig_char;        /* GAME.CFG digital card selector char */

/* =========================================================================
 * 4. UI, Dialogs, Paths & Debug
 * ========================================================================= */

/* Text rendering, message ticker & HUD/menu state */
extern u16      g_text_x;              /* current text cursor X */
extern u16      g_text_y;              /* current text cursor Y */
extern u8       g_font_mode;           /* active font style index */
extern u8       g_msg_active;          /* non-zero while status message is displayed */
extern u8       g_msg_delay;           /* default message display duration (seconds) */
extern u8       g_victory_msg_delay;   /* victory message display duration */
extern u32      g_msg_start_tick;      /* timer tick when current message appeared */
extern u8       g_suppress_msgs;       /* suppress transient status messages */
extern u8       g_suppress_nav_msg;    /* suppress navigation hint messages */
extern u8       g_hud_dirty;           /* non-zero when HUD chrome needs redraw */
extern u8       g_bottom_bar_mode;     /* bottom bar display mode */
extern i16      g_party_bar_y[5];      /* Y positions of the 5 party buttons */
extern u8       g_in_menu;             /* non-zero while inside a modal menu */
extern u8       g_dialog_cancelled;    /* non-zero if user dismissed modal dialog */
extern u8       g_card_mode;           /* active side-panel card mode */
extern u8       g_force_exit_card;     /* signal to exit unit/region card loop */
extern u8       g_unit_card_hotkeys;   /* enable unit-card shortcut keys */
extern u8       g_menu_gold_reg;       /* region index for menu gold display (0xFF=none) */
extern u8       g_menu_allow_map_click;/* allow map clicks to dismiss/target menu */
extern u8       g_menu_open_snd;       /* sound effect played when opening menu */
extern i8       g_bldg_filter_type;    /* building inspector category filter (-1=all) */
extern i8       g_bldg_filter_reg;     /* building inspector region filter (-1=all) */
extern i8       g_unit_filter_mode;    /* unit inspector class/level filter (-1=all) */
extern i8       g_unit_filter_reg;     /* unit inspector region filter (-1=all) */
extern void    *g_capitalize_buf;      /* scratch buffer for capitalized strings */
extern u16      g_crlf_word;           /* little-endian "\r\n" line terminator */
extern const char *g_err_msgs[5];      /* startup/config error message strings */

/* Manual copy-protection lookup tables */
extern u8          g_cp_passed;        /* non-zero once copy-protection check passed */
extern u8          g_cp_pages[25];     /* manual page numbers */
extern u8          g_cp_lines[25];     /* manual line numbers */
extern const char *g_cp_words[25];     /* expected verification words */

/* Paths, CLI arguments & debug flags */
extern const char *g_argv0;            /* program executable path (argv[0]) */
extern const char *g_argv1;            /* optional first CLI argument (argv[1]) */
extern char     g_orig_cwd[80];        /* initial working directory on launch */
extern char     g_sav_dir[68];         /* STRONG.SAV directory path */
extern char     g_sav_path[68];        /* current save-slot file path */
extern char     g_tmp_path_buf[116];   /* scratch buffer for assembling file paths */
extern u8       g_debug_flag;          /* non-zero when debug mode is enabled */
extern u8       g_debug_level_up;      /* debug hotkey flag: level up selected unit */
extern u8       g_debug_kill_enemy;    /* debug hotkey flag: destroy enemy unit */
extern u8       g_debug_kill_player;   /* debug hotkey flag: destroy player unit */
extern i16      g_sub_err;             /* last subsystem diagnostic checkpoint code */

} // namespace stronghold
