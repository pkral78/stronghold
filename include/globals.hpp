#pragma once

#include "game_types.hpp"

namespace stronghold {

/*
 * Shared global state across Stronghold's flat 32/64-bit subsystems,
 * organized by domain. Storage lives in src/globals.c unless noted otherwise.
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
extern u8       g_season_idx;          /* active seasonal terrain palette index */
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

/* =========================================================================
 * 2. Input & Cursor
 * ========================================================================= */

/* Mouse & input event state */
extern i16      g_mouse_active;        /* non-zero when mouse driver is active */
extern i16      g_mouse_x;             /* current mouse screen X (0..319) */
extern i16      g_mouse_y;             /* current mouse screen Y (0..199) */
extern u16      g_mouse_view_x;        /* hovered map tile X (0xFFFF = none) */
extern u16      g_mouse_view_y;        /* hovered map tile Y (0xFFFF = none) */
extern i16      g_mouse_drag;          /* non-zero while dragging slider/map */
extern u8       g_mouse_pixel;         /* saved pixel under mouse probe */
extern u8       g_mouse_clicked;       /* latched click event flag */
extern u8       g_mouse_mbtn_flag;     /* middle/secondary button state */
extern i16      g_click_x;             /* screen X of most recent click */
extern i16      g_click_y;             /* screen Y of most recent click */
extern u8       g_wait_aborted;        /* set if user skips timed wait/cutscene */
extern u8       g_input_cancelled;     /* set when modal input is cancelled */

/* Software cursor */
extern i16      g_cursor_dirty;        /* non-zero when cursor needs repaint */
extern u8       g_cursor_drawn;        /* non-zero while cursor sprite is on screen */
extern u8       g_cursor_busy;         /* lock flag preventing nested cursor redraw */
extern u8       g_cursor_enabled;      /* non-zero when cursor rendering is enabled */
extern u16      g_cursor_shape;        /* active cursor index (0..3) */
extern i16      g_cursor_w[4];         /* cursor widths in pixels */
extern i16      g_cursor_h[4];         /* cursor heights in pixels */
extern i16      g_cursor_hot_x[4];     /* cursor hot-spot X offsets */
extern i16      g_cursor_hot_y[4];     /* cursor hot-spot Y offsets */
extern u8      *g_cursor_sprites[4];   /* decoded cursor bitmap pointers */
extern DatEntry *g_cursor_entries[4];  /* STRONG.DAT entries for cursor sprites */
extern u8       g_cursor_save_buf[289];/* 17x17 saved pixels behind software cursor */

/* Dialog / HUD keyboard focus links */
extern u8       g_nav_up[12];          /* up-arrow button transition table */
extern u8       g_nav_down[12];        /* down-arrow button transition table */
extern u8       g_nav_left[12];        /* left-arrow button transition table */
extern u8       g_nav_right[12];       /* right-arrow button transition table */

/* =========================================================================
 * 3. World & Map State
 * ========================================================================= */

/* Map grids & generation state */
extern u32      g_world_seed;          /* PRNG seed for current world */
extern u8       g_world_id;            /* terrain/climate preset ID */
extern u8       g_difficulty;          /* campaign difficulty (0..4) */
extern i16      g_map_seed_x;          /* world generator focal X */
extern i16      g_map_seed_y;          /* world generator focal Y */
extern u8       g_river_count;         /* number of generated rivers */
extern i8      *g_map_elev;            /* per-tile elevation grid (signed) */
extern u16     *g_map_flags;           /* per-tile terrain, water, & fog-of-war flags */
extern u16     *g_map_objs;            /* per-tile index into g_tile_defs[] */
extern TileDef *g_tile_defs;           /* dynamic array of map building/tile records */
extern u16      g_tile_def_count;      /* number of allocated TileDef records */
extern i8       g_dir_dx[4];           /* cardinal X deltas (N, E, S, W) */
extern i8       g_dir_dy[4];           /* cardinal Y deltas (N, E, S, W) */
extern void    *g_pathfind_grid;       /* scratch grid for A* unit pathfinding */
extern u16      g_path_fail_cnt;       /* pathfinding failure counter */
extern u16      g_path_req_cnt;        /* pathfinding request counter */

/* Simulation clock, seasons & campaign state */
extern u32      g_sim_tick_count;      /* monotonic simulation tick counter */
extern u32      g_sim_last_tick;       /* wall-clock tick of last sim step */
extern u16      g_game_day;            /* elapsed campaign day count */
extern u16      g_game_year;           /* current campaign year */
extern u8       g_cur_season;          /* current season (0=Spring..3=Winter) */
extern u16      g_season_day;          /* day within current season */
extern u8       g_econ_tick_timer;     /* countdown to next economy pass */
extern u8       g_season_tick_timer;   /* countdown to next seasonal update */
extern u8       g_ai_tick_timer;       /* countdown to next AI strategy pass */
extern u8       g_paused;              /* non-zero when simulation is paused */
extern u8       g_pass_time_flag;      /* non-zero during fast-forward pass time */
extern u8       g_force_season_flag;   /* debug trigger to advance season */
extern u8       g_game_in_progress;    /* non-zero while a game session is active */
extern u8       g_game_started;        /* non-zero after first turn begins */
extern u8       g_game_unsaved;        /* non-zero if state changed since last save */
extern u8       g_loading_flag;        /* non-zero during save-file restoration */
extern u16      g_events_dirty;        /* pending kingdom event notification flags */
extern u16      g_monster_threat;      /* escalating enemy threat score */
extern u8       g_enemy_wave;          /* current monster invasion wave index */
extern u16      g_enemies_defeated;    /* total enemy lairs/forces defeated */
extern u16      g_victory_recorded;    /* non-zero once victory has been logged */
extern u8       g_enemy_tier_defeated[2]; /* defeated milestone flags per enemy tier */
extern u8       g_growth_promotions;   /* lord rank promotions earned from growth */
extern i16      g_promo_reentry;       /* re-entrancy guard for promotion dialogs */

/* =========================================================================
 * 4. Units, Entities, Regions & Battle
 * ========================================================================= */

/* Units, classes & lord tables */
extern Unit    *g_units;               /* dynamic array of active map units */
extern u16      g_unit_count;          /* number of unit slots in g_units */
extern u8       g_units_dirty;         /* non-zero when unit list/HUD needs refresh */
extern u8       g_unit_lvl_min[12];    /* minimum level per unit-filter bracket */
extern u8       g_unit_lvl_max[12];    /* maximum level per unit-filter bracket */
extern const char *g_class_names[7];      /* capitalized class names (Fighter..Halfling) */
extern const char *g_class_plural[7];     /* lowercase plural class names */
extern const char *g_class_singular[7];   /* lowercase singular class names */
extern const char *g_class_unit_names[7]; /* unit descriptor strings per class */
extern const char *g_align_names[3];      /* alignment names (Lawful/Neutral/Chaotic) */
extern const char *g_castle_titles[10][2];/* noble rank titles [rank][male/female] */
extern u32      g_lord_roll_seed;      /* PRNG seed for lord ability rolling */

/* Regions & player parties */
extern Region  *g_regions[80];         /* pointers to player and enemy Region records */
extern u8       g_region_count;        /* active region count */
extern i8       g_party_exists[5];     /* non-zero if player party slot 0..4 exists */
extern u8       g_max_party_members;   /* max player lords allowed */
extern u8       g_player_party_count;  /* number of active player parties */
extern u8       g_active_party;        /* currently selected player party (0..4) */
extern u8       g_party_mode;          /* active party command/order mode */
extern u8       g_saved_party_mode;    /* saved party mode across dialogs */
extern u8       g_saved_active_party;  /* saved active party across dialogs */
extern u8       g_pending_place_reg;   /* region awaiting stronghold placement */
extern i16      g_spawn_x;             /* last unit/building spawn tile X */
extern i16      g_spawn_y;             /* last unit/building spawn tile Y */

/* Tile orders & tactical stances */
extern TileOrderRec g_default_stance;  /* default neutral tactical stance record */
extern TileOrderRec g_cur_stance;      /* active tile's 19-byte order record */
#define g_cur_stance_x   (g_cur_stance.x)
#define g_cur_stance_y   (g_cur_stance.y)
#define g_party_stance_x (g_cur_stance.stance_x)
#define g_party_stance_y (g_cur_stance.stance_y)
#define g_party_priority (g_cur_stance.priority)
extern TileOrderRec g_tile_orders[300];/* persistent per-tile party stance orders */
extern u16      g_tile_order_count;    /* number of active entries in g_tile_orders */
extern u16      g_tile_order_cur_idx;  /* index of g_cur_stance in g_tile_orders */
extern u16      g_focus_last_prio;     /* last focus tile priority */
extern u16      g_focus_max_prio;      /* highest active tile priority */

/* On-screen entities & real-time battle state */
extern DisplayEntity g_entities[24];   /* active rendered entities in 3D viewport */
extern u8       g_entity_count;        /* count of active slots in g_entities */
extern u8       g_ent_grid_air[10][105]; /* air-layer occupancy grid */
extern u8       g_ent_grid_gnd[10][105]; /* ground-layer occupancy grid */
extern u8       g_entities_dirty;      /* non-zero when entity sprites need redraw */
extern u8       g_ent_map_dirty;       /* non-zero when entity map positions changed */
extern u8       g_ent_anim_active;     /* non-zero while viewport entities animate */
extern u8       g_ent_step_flag;       /* toggles per-frame entity movement step */
extern u8       g_ent_frame_skip;      /* frame-skip counter for entity animation */
extern u8       g_view_ents_synced;    /* non-zero once viewport entities match map */
extern u8       g_clear_ents_on_draw;  /* clear cached entities on next redraw */
extern u8       g_battle_both_sides;   /* non-zero if viewport has player & enemy */
extern u8       g_combat_dirty;        /* non-zero when combat HUD needs update */
extern u8       g_sel_slot;            /* selected party/unit slot index */
extern u8       g_sel_entity;          /* selected entity index in g_entities */
extern i16      g_sel_ent_x;           /* selected entity screen X */
extern i16      g_sel_ent_y;           /* selected entity screen Y */

/* Static unit/spell/XP definitions (data_defs.c & data_rules.c) */
extern UnitDef     g_unit_defs[42];    /* static unit & monster stats (data_defs.c) */
extern UnitRuntime g_unit_rt[42];      /* runtime animation/portrait ptrs (data_defs.c) */
extern AnimSpec    g_fx_anims[9];      /* shared combat/spell FX specs (data_defs.c) */
extern AnimTable  *g_anim_tables;      /* allocated unit animation tables */
extern AnimTable  *g_fx_anim_table;    /* allocated shared FX animation table */
extern u16         g_anim_table_count; /* count of entries in g_anim_tables */
extern u8          g_anim_counts[44];  /* animation counts per unit/FX sheet */
extern u32         g_xp_tables[7][37]; /* D&D XP thresholds [class][level] (data_rules.c) */
extern SpellDef    g_spells[15];       /* static spell definitions (data_rules.c) */

/* =========================================================================
 * 5. Economy & Construction
 * ========================================================================= */

/* Kingdom economy & totals */
extern i32      g_common_fund;         /* shared kingdom treasury gold pool */
extern u16      g_econ_unit_cursor;    /* rolling unit index for economy upkeep */
extern u16      g_player_bldg_count;   /* total player buildings constructed */
extern u16      g_outpost_objs[5];     /* tile-def indices of player outposts */
extern u16      g_outpost_count;       /* active player outpost count */
extern u8       g_has_xp_bldg;         /* non-zero if XP-granting building exists */

/* Construction queue & scaffolding animations */
extern BuildQueueEntry g_build_queue[50]; /* active construction & timed map effects */
extern u16      g_build_queue_count;   /* number of active entries in g_build_queue */
extern u32      g_build_last_tick;     /* timer tick of last build animation step */
extern u8       g_last_build_reg;      /* last region used in build menu (0xFF=none) */
extern u16      g_tile_bldg_stage;     /* current tile's construction stage */
extern u16      g_flat_fail_reason;    /* reason code when terrain fails flatness check */
extern u8       g_scaffold_anim_active;/* non-zero while construction workers animate */
extern i16      g_view_build_slots[4]; /* build-queue indices visible in viewport */
extern u8       g_view_build_cont[4];  /* continuation flags for visible build slots */
extern u8       g_slot_frame[4];       /* animation frame counters for 4 build slots */

/* Static building definitions & sprite pointer tables (data_defs.c) */
extern BldgDef  g_bldg_defs[248];         /* static building/tile defs (data_defs.c) */
extern u8       g_bldg_anim_flags[248][3];/* per-building animation flags (data_defs.c) */
extern void    *g_bldg_sprites_a[248][3]; /* primary building sprites (data_defs.c) */
extern void    *g_bldg_sprites_b[248][3]; /* alternate/lit building sprites (data_defs.c) */
extern void   **g_bldg_anim_frames[3];    /* active building animation frame lists */

/* =========================================================================
 * 6. Audio & Assets
 * ========================================================================= */

/* Audio playback state, config & driver buffers */
extern u8       g_sfx_enabled;         /* user sound-effects enable toggle */
extern u8       g_music_enabled;       /* user music enable toggle */
extern char     g_sound_active;        /* non-zero when MIDI/XMI backend initialized */
extern char     g_dig_active;          /* non-zero when digital PCM backend initialized */
extern i16      g_dig_playing;         /* non-zero while a PCM sample is playing */
extern u8       g_dig_busy_lock;       /* re-entrancy guard for digital audio */
extern u8       g_midi_busy_lock;      /* re-entrancy guard for MIDI audio */
extern i8       g_midi_loop_track;     /* looping music track ID (-1 = none) */
extern i8       g_dig_loop_track;      /* looping digital ambient ID (-1 = none) */
extern u8       g_last_dig_id;         /* most recently played PCM sound ID */
extern u8       g_last_midi_id;        /* most recently played XMI track ID */
extern u32      g_ambient_tick;        /* timer tick of last ambient SFX trigger */
extern u16      g_ambient_delay;       /* ticks until next ambient SFX trigger */
extern void    *g_dig_pcm_buf;         /* active digital PCM playback buffer */
extern void    *g_midi_xmi_buf;        /* active XMIDI sequence playback buffer */
extern void    *g_dig_drv_raw;         /* raw digital driver buffer (legacy slot) */
extern void    *g_digpak_drv_buf;      /* aligned digital driver buffer (legacy slot) */
extern void    *g_cmidpak_raw;         /* raw MIDI driver buffer (legacy slot) */
extern void    *g_midpak_drv_buf;      /* aligned MIDI driver buffer (legacy slot) */
extern void    *g_midi_adv_raw;        /* raw MIDI ADV buffer (legacy slot) */
extern void    *g_midi_adv_aligned;    /* aligned MIDI ADV buffer (legacy slot) */
extern void    *g_midpak_ad_buf;       /* MIDI timbre buffer (legacy slot) */
extern DatEntry *g_drv_cmidpak;        /* STRONG.DAT entry for MIDI driver */
extern DatEntry *g_drv_midpak_ad;      /* STRONG.DAT entry for AdLib timbre bank */
extern DatEntry *g_midi_drv_entries[11]; /* STRONG.DAT entries for MIDI drivers */
extern DatEntry *g_dig_drv_entries[11];  /* STRONG.DAT entries for digital drivers */
extern void    *g_snd_entries[138];    /* STRONG.DAT entries for all 138 sounds */
extern i16      g_snd_file_ids[138];   /* manifest file IDs for sounds (audio.c) */
extern i16      g_snd_is_voc[138];     /* 1 = PCM .VOC, 0 = XMIDI .XMI (audio.c) */
extern char     g_cfg_irq_char;        /* GAME.CFG sound IRQ selector char */
extern char     g_cfg_midi_char;       /* GAME.CFG music card selector char */
extern char     g_cfg_dig_char;        /* GAME.CFG digital card selector char */

/* STRONG.DAT archive & source file manifest (file arrays in data_files.c) */
extern int       g_dat_fd;             /* open file handle for STRONG.DAT (read) */
extern int       g_dat_out_fd;         /* open file handle for STRONG.DAT (packer write) */
extern u32       g_dat_write_pos;      /* current write offset during asset packing */
extern u8       *g_dat_image;          /* full in-RAM STRONG.DAT image */
extern u32       g_dat_image_size;     /* size of STRONG.DAT image in bytes */
extern u32       g_dat_entry_count;    /* number of parsed entries in STRONG.DAT */
extern u16       g_dat_count;          /* directory slot count */
extern DatEntry *g_dat_cursor;         /* next entry cursor during manifest registration */
extern DatEntry *g_dat_entries;        /* in-RAM STRONG.DAT directory table */
extern DatEntry *g_demo_save_entry;    /* STRONG.DAT entry for built-in demo save */
extern u8        g_allow_oom_null;     /* allow res_alloc to return NULL on OOM */
extern const char *g_file_names[544];    /* asset file names (data_files.cpp) */
extern u8        g_file_flags[544];    /* asset file open/pack flags (data_files.c) */
extern u32       g_file_sizes[544];    /* asset file sizes in bytes (data_files.c) */
extern u32       g_file_pos[544];      /* asset file stream offsets (data_files.c) */
extern u32       g_file_aux[544];      /* asset file auxiliary metadata (data_files.c) */
extern int       g_file_handles[544];  /* open OS file descriptors (data_files.c) */

/* Loaded fonts, palettes, UI & sprite resource handles */
extern void     *g_font;               /* primary bitmap font */
extern void     *g_font_2;             /* secondary bitmap font */
extern void     *g_font_3;             /* small/compact bitmap font */
extern void     *g_font_4;             /* alternate dialog bitmap font */
extern DatEntry *g_font_entry_1;       /* STRONG.DAT handle for primary font */
extern DatEntry *g_font_entry_2;       /* STRONG.DAT handle for secondary font */
extern DatEntry *g_font_entry_3;       /* STRONG.DAT handle for compact font */
extern u32       g_last_font_size;     /* byte size of most recently loaded font */
extern void     *g_glyph_7f_sprite;    /* sprite for special ASCII 0x7F glyph */
extern DatEntry *g_pal_hdr_entry;      /* STRONG.DAT handle for palette header */
extern DatEntry *g_pal_entry;          /* STRONG.DAT handle for base 256-color palette */
extern DatEntry *g_season_pals[9];     /* seasonal & climate palettes */
extern DatEntry *g_sky_banners[18];    /* sky backdrop strips per season/time */
extern void     *g_backdrop_sprite;    /* main screen wood/stone frame backdrop */
extern void     *g_hud_frame_sprite;   /* main HUD border sprite */
extern void     *g_hud_overlay_sprite; /* HUD panel overlay sprite */
extern void     *g_bottom_bar_sprite;  /* bottom status bar background */
extern void     *g_msg_box_sprite;     /* message ticker background */
extern void     *g_portrait_sprites[8];/* lord & advisor portrait bitmaps */
extern DatEntry *g_res_hud_buttons[9]; /* main HUD action button sprites */
extern DatEntry *g_res_panel_bgs[3];   /* side-panel background textures */
extern DatEntry *g_res_mini_tri_bg;    /* minimap stance triangle background */
extern DatEntry *g_res_tri_corner;     /* stance triangle corner graphic */
extern DatEntry *g_res_talkwin_bg;     /* advisor talk window background */
extern DatEntry *g_res_talkwin_parts[3]; /* advisor talk window frame pieces */
extern DatEntry *g_res_dialog_btns[7]; /* modal dialog button graphics */
extern DatEntry *g_res_powerbar_bg;    /* combat power-bar background */
extern DatEntry *g_res_msg_frame_icon; /* message frame decorative icon */
extern void     *g_res_sun_anim_frames[6];    /* season sun animation frames */
extern void     *g_res_hourglass_frames[12];  /* time hourglass animation frames */
extern DatEntry *g_res_combat_stars[4];       /* combat hit star sprites */
extern DatEntry *g_res_star_sparkle[4];       /* UI sparkle animation sprites */
extern DatEntry *g_res_spell_bolts[4];        /* spell projectile bolt sprites */
extern DatEntry *g_res_csite_crane[32];       /* tall crane construction site sprites */
extern DatEntry *g_res_csite_wide[24];        /* wide construction site sprites */
extern DatEntry *g_res_csite_small[23];       /* small construction site sprites */
extern DatEntry *g_res_worker_dig[5];         /* construction worker digging frames */
extern DatEntry *g_res_worker_carry[8];       /* construction worker carrying frames */
extern DatEntry *g_res_worker_climb[7];       /* construction worker climbing frames */
extern DatEntry *g_res_worker_saw[7];         /* construction worker sawing frames */
extern DatEntry *g_res_worker_hammer[17];     /* construction worker hammering frames */
extern DatEntry *g_res_worker_walk[14];       /* construction worker walking frames */
extern DatEntry *g_scene_sprites[31];         /* cutscene & victory/defeat sprites */
extern DatEntry *g_res_title_screens[5];      /* title sequence full-screen images */
extern DatEntry *g_res_ssi_logo;              /* SSI publisher logo resource */
extern DatEntry *g_res_intro_assets[3];       /* intro sequence assets */
extern DatEntry *g_help_entries[34];          /* advisor & encyclopedia help texts */

/* =========================================================================
 * 7. UI, Dialogs, Paths & Debug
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
extern char    *g_temp_strs[8];        /* ring buffer of temporary formatted strings */
extern u8       g_temp_str_idx;        /* next slot in g_temp_strs[] */
extern u16      g_crlf_word;           /* little-endian "\r\n" line terminator */
extern const char *g_err_msgs[5];         /* startup/config error message strings */

/* Manual copy-protection lookup tables */
extern u8          g_cp_passed;           /* non-zero once copy-protection check passed */
extern u8          g_cp_pages[25];        /* manual page numbers */
extern u8          g_cp_lines[25];        /* manual line numbers */
extern const char *g_cp_words[25];        /* expected verification words */

/* Paths, CLI arguments & debug flags */
extern const char *g_argv0;               /* program executable path (argv[0]) */
extern const char *g_argv1;               /* optional first CLI argument (argv[1]) */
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
