#ifndef STRONGHOLD_GLOBALS_H
#define STRONGHOLD_GLOBALS_H

#include "strong.h"

/*
 * Shared global variables in DGROUP (seg[80], 1410:0000) and far data segments
 * (seg[6..19]). Offsets in comments refer to the original STRONG.EXE layout.
 */

/* --- DGROUP (seg[80], 1410:0000) --- */
extern word far       g_mouse_view_x;        /* DGROUP 0x00e4 */
extern word far       g_mouse_view_y;        /* DGROUP 0x00e6 */
extern byte far       g_pass_time_flag;      /* DGROUP 0x0161 */
extern char          *err_msgs[];            /* DGROUP 0x033e (5 far ptrs) */
extern word far       g_text_x;              /* DGROUP 0x042c */
extern word far       g_text_y;              /* DGROUP 0x042e */
extern word far       g_vga_seg;             /* DGROUP 0x0430 (init 0xA000) */
extern int  far       g_mouse_active;        /* DGROUP 0x0432 */
extern byte far       g_debug_flag;          /* DGROUP 0x0438 */
extern byte far       g_paused;              /* DGROUP 0x0439 */
extern int  far       g_cursor_dirty;        /* DGROUP 0x04b8 */
extern int  far       g_cursor_hot_x[4];     /* DGROUP 0x04ce */
extern int  far       g_cursor_hot_y[4];     /* DGROUP 0x04d6 */
extern word far       g_cursor_shape;        /* DGROUP 0x04de */
extern byte far       g_cursor_enabled;      /* DGROUP 0x04e0 */
extern int  far       g_dat_fd;              /* DGROUP 0x04e4 */
extern char far       g_sound_active;        /* DGROUP 0x07ac */
extern void far * far g_buf2;                /* DGROUP 0x07ba */
extern void far * far g_buf1;                /* DGROUP 0x07c2 */
extern byte far       g_loading_flag;        /* DGROUP 0x4757 */
extern byte           g_anim_counts[];       /* DGROUP 0x5dc8 */
extern byte           g_cursor_drawn;        /* DGROUP 0x78e0 */
extern byte           g_cursor_busy;         /* DGROUP 0x78e1 */
extern byte           g_mouse_clicked;       /* DGROUP 0x78e2 */
extern byte far       g_party_mode;          /* DGROUP 0x896f */
extern char far * far g_argv1;               /* DGROUP 0x8972 */
extern char far * far g_argv0;               /* DGROUP 0x8976 */
extern byte far       g_game_started;        /* DGROUP 0x897a */
extern byte far       g_active_party;        /* DGROUP 0x8980 */
extern int            g_sub_err;             /* DGROUP 0x898e */
extern byte far       g_hud_dirty;           /* DGROUP 0x8990 */
extern byte far       g_party_flag_9b;       /* DGROUP 0x899b */
extern byte far       g_map_overlay_mode;    /* DGROUP 0x899c */
extern void far * far g_font;                /* DGROUP 0x8a25 */
extern int  far       g_mouse_y;             /* DGROUP 0x8b8a */
extern int  far       g_mouse_x;             /* DGROUP 0x8b8c */
extern byte far * far g_cursor_sprites[4];   /* DGROUP 0x8b8e */
extern char far       g_sav_path[];          /* DGROUP 0x8c28 */
extern byte far       g_entity_count;        /* DGROUP 0x8ffe */
extern byte far       g_party_priority[5];   /* DGROUP 0x9082 */
extern byte far       g_overview_unlocked;   /* DGROUP 0x90ae */
extern signed char far g_party_exists[5];    /* DGROUP 0x90de */
extern byte           g_slot_frame[];        /* DGROUP 0x9200 */
extern byte           g_anim_dirty;          /* DGROUP 0x9202 */
extern void far * far * far g_anim_ptrs[];   /* DGROUP 0x9203 */
extern int            g_click_y;             /* DGROUP 0x938c */
extern int            g_click_x;             /* DGROUP 0x938e */
extern DatEntry far * far g_help_entries[];  /* DGROUP 0x9390 */

/* --- Far Data Segments (seg[6..19]) --- */
extern word far          g_terrain_y[];                 /* seg[8]  06b3:034c */
extern DisplayEntity far g_entities[];                  /* seg[10] 0726:0000 */
extern byte far          g_cursor_save_buf[289];        /* seg[19] 124a:0000 (17x17) */

#endif /* STRONGHOLD_GLOBALS_H */
