#ifndef STRONGHOLD_GLOBALS_H
#define STRONGHOLD_GLOBALS_H

#include "strong.h"

/*
 * Shared global variables in DGROUP (seg[80], 1410:0000) and far data segments
 * (seg[6..19]). Offsets in comments refer to the original STRONG.EXE layout.
 */

/* --- DGROUP (seg[80], 1410:0000) --- */
extern byte far       g_msg_active;          /* DGROUP 0x00d9 */
extern word far       g_mouse_view_x;        /* DGROUP 0x00e4 */
extern word far       g_mouse_view_y;        /* DGROUP 0x00e6 */
extern dword far * far g_bios_ticks;         /* DGROUP 0x015b -> 0040:006c */
extern byte far       g_pass_time_flag;      /* DGROUP 0x0161 */
extern byte far       g_font_mode;           /* DGROUP 0x02f2 */
extern byte far       g_msg_delay;           /* DGROUP 0x02f3 */
extern char          *err_msgs[];            /* DGROUP 0x033e (5 far ptrs) */
extern word far       g_text_x;              /* DGROUP 0x042c */
extern word far       g_text_y;              /* DGROUP 0x042e */
extern word far       g_vga_seg;             /* DGROUP 0x0430 (init 0xA000) */
extern int  far       g_mouse_active;        /* DGROUP 0x0432 */
extern byte far       g_debug_flag;          /* DGROUP 0x0438 */
extern byte far       g_paused;              /* DGROUP 0x0439 */
extern byte far       g_anim_enabled;        /* DGROUP 0x043a */
extern RectSeg far    g_screen_rect;         /* DGROUP 0x044a */
extern RectSeg far    g_msg_rect;            /* DGROUP 0x0468 */
extern word far       g_draw_seg;            /* DGROUP 0x0470 */
extern word           g_scale_masks[17];     /* DGROUP 0x0470 (indexed by scale 1..16) */
extern int  far       g_cursor_dirty;        /* DGROUP 0x04b8 */
extern int  far       g_cursor_hot_x[4];     /* DGROUP 0x04ce */
extern int  far       g_cursor_hot_y[4];     /* DGROUP 0x04d6 */
extern word far       g_cursor_shape;        /* DGROUP 0x04de */
extern byte far       g_cursor_enabled;      /* DGROUP 0x04e0 */
extern int  far       g_dat_fd;              /* DGROUP 0x04e4 */
extern byte far * far g_remap_lut;           /* DGROUP 0x050a */
extern void far * far g_snd_buf_1;           /* DGROUP 0x079e */
extern void far * far g_snd_buf_2;           /* DGROUP 0x07a2 */
extern byte far       g_snd_flag_1;          /* DGROUP 0x07aa */
extern byte far       g_snd_flag_2;          /* DGROUP 0x07ab */
extern char far       g_sound_active;        /* DGROUP 0x07ac */
extern void far * far g_buf2;                /* DGROUP 0x07ba */
extern void far * far g_buf1;                /* DGROUP 0x07c2 */
extern byte far       g_allow_oom_null;      /* DGROUP 0x2a4e */
extern dword far      g_xms_bytes;           /* DGROUP 0x2a4f */
extern dword far      g_ems_bytes;           /* DGROUP 0x2a53 */
extern void far * far g_scratch_64k;         /* DGROUP 0x2a57 */
extern char far *     g_temp_strs[8];        /* DGROUP 0x2a5b */
extern byte           g_temp_str_idx;        /* DGROUP 0x2a7b */
extern byte far       g_loading_flag;        /* DGROUP 0x4757 */
extern DatEntry far * far g_lru_head;        /* DGROUP 0x47f6 */
extern DatEntry far * far g_lru_tail;        /* DGROUP 0x47fa */
extern dword far          g_dat_write_pos;   /* DGROUP 0x47fe */
extern byte           g_anim_counts[];       /* DGROUP 0x5dc8 */
extern byte far       g_use_custom_heap;     /* DGROUP 0x61b0 */
extern byte far       g_suppress_msgs;       /* DGROUP 0x7144 */
extern byte           g_cursor_drawn;        /* DGROUP 0x78e0 */
extern byte           g_cursor_busy;         /* DGROUP 0x78e1 */
extern byte           g_mouse_clicked;       /* DGROUP 0x78e2 */
extern byte far       g_party_mode;          /* DGROUP 0x896f */
extern char far * far g_argv1;               /* DGROUP 0x8972 */
extern char far * far g_argv0;               /* DGROUP 0x8976 */
extern byte far       g_game_started;        /* DGROUP 0x897a */
extern byte far       g_active_party;        /* DGROUP 0x8980 */
extern dword far      g_last_font_size;      /* DGROUP 0x8982 */
extern dword far      g_last_anim_tick;      /* DGROUP 0x8986 */
extern dword far      g_msg_start_tick;      /* DGROUP 0x898a */
extern int            g_sub_err;             /* DGROUP 0x898e */
extern byte far       g_hud_dirty;           /* DGROUP 0x8990 */
extern int  far       g_map_seed_x;          /* DGROUP 0x899d */
extern int  far       g_map_seed_y;          /* DGROUP 0x899f */
extern byte far       g_pal_hdr[8];          /* DGROUP 0x89a1 */
extern byte far       g_party_flag_9b;       /* DGROUP 0x899b */
extern byte far       g_map_overlay_mode;    /* DGROUP 0x899c */
extern void far * far g_msg_box_sprite;      /* DGROUP 0x8a01 */
extern void far * far g_font_4;              /* DGROUP 0x8a19 */
extern void far * far g_font_3;              /* DGROUP 0x8a1d */
extern void far * far g_font_2;              /* DGROUP 0x8a21 */
extern void far * far g_font;                /* DGROUP 0x8a25 */
extern int  far       g_mouse_y;             /* DGROUP 0x8b8a */
extern int  far       g_mouse_x;             /* DGROUP 0x8b8c */
extern byte far * far g_cursor_sprites[4];   /* DGROUP 0x8b8e */
extern DatEntry far * far g_cursor_entries[4]; /* DGROUP 0x8b9e */
extern byte far       g_wait_aborted;        /* DGROUP 0x8baf */
extern char far       g_sav_path[];          /* DGROUP 0x8c28 */
extern DatEntry far * far g_drv_cmidpak;     /* DGROUP 0x8f94 */
extern DatEntry far * far g_drv_midpak_ad;   /* DGROUP 0x8f98 */
extern DatEntry far * far g_midi_drv_entries[11]; /* DGROUP 0x8f9c */
extern DatEntry far * far g_dig_drv_entries[11];  /* DGROUP 0x8fc8 */
extern byte far       g_entity_count;        /* DGROUP 0x8ffe */
extern byte far       g_party_priority[5];   /* DGROUP 0x9082 */
extern word far       g_anim_table_count;    /* DGROUP 0x9088 */
extern AnimTable far * far g_anim_tables;    /* DGROUP 0x908a */
extern byte far       g_overview_unlocked;   /* DGROUP 0x90ae */
extern int  far       g_dat_out_fd;          /* DGROUP 0x90b4 */
extern word far       g_dat_count;           /* DGROUP 0x90b6 */
extern DatEntry far * far g_dat_entries;     /* DGROUP 0x90bc */
extern DatEntry far * far g_font_entry_3;    /* DGROUP 0x90c0 */
extern DatEntry far * far g_font_entry_2;    /* DGROUP 0x90c4 */
extern DatEntry far * far g_font_entry_1;    /* DGROUP 0x90c8 */
extern DatEntry far * far g_pal_hdr_entry;   /* DGROUP 0x90cc */
extern DatEntry far * far g_pal_entry;       /* DGROUP 0x90d0 */
extern signed char far g_party_exists[5];    /* DGROUP 0x90de */
extern byte           g_slot_frame[];        /* DGROUP 0x9200 */
extern byte           g_anim_dirty;          /* DGROUP 0x9202 */
extern void far * far * far g_anim_ptrs[];   /* DGROUP 0x9203 */
extern word far       g_lru_min_seg;         /* DGROUP 0x9266 (DAT_2ca3_0936) */
extern void far * far g_glyph_7f_sprite;     /* DGROUP 0x9268 */
extern int            g_click_y;             /* DGROUP 0x938c */
extern int            g_click_x;             /* DGROUP 0x938e */
extern DatEntry far * far g_help_entries[];  /* DGROUP 0x9390 */

/* --- Far Data Segments (seg[6..19]) --- */
extern byte far          g_noise_lut[256];              /* seg[6]  0529:0000 */
extern word far          g_terrain_y[];                 /* seg[8]  06b3:034c */
extern void far * far    g_snd_entries[138];            /* seg[9]  06f4:0000 */
extern DisplayEntity far g_entities[];                  /* seg[10] 0726:0000 */
extern void far * far    g_bldg_sprites_b[][3];         /* seg[12] 095d:4230 */
extern void far * far    g_bldg_sprites_a[][3];         /* seg[12] 095d:4dd0 */
extern char far * far    g_file_names[544];             /* seg[13] 0ef4:0000 */
extern byte far          g_file_flags[544];             /* seg[13] 0ef4:0880 */
extern dword far         g_file_sizes[544];             /* seg[13] 0ef4:0aa0 */
extern dword far         g_file_pos[544];               /* seg[13] 0ef4:1320 */
extern int  far          g_file_handles[544];           /* seg[13] 0ef4:2420 */
extern int  far          g_snd_file_ids[138];           /* seg[15] 118e:0000 */
extern int  far          g_snd_is_voc[138];             /* seg[15] 118e:0114 */
extern byte far          g_cursor_save_buf[289];        /* seg[19] 124a:0000 (17x17) */

#endif /* STRONGHOLD_GLOBALS_H */
