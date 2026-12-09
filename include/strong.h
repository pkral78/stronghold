#ifndef STRONGHOLD_H
#define STRONGHOLD_H

/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * Shared types, constants, and cross-module prototypes for Borland C++ 3.0/3.1
 * Large memory model (-ml -2 -Y -G).
 */

typedef unsigned char  byte;
typedef unsigned short word;
typedef unsigned long  dword;

/* Screen / UI geometry (VGA Mode 13h: 320x200x256) */
#define SCREEN_W            320
#define SCREEN_H            200
#define CURSOR_SIZE         17
#define VGA_SEG             0xA000U

/* Main isometric viewport bounds */
#define VIEW_X_MIN          12
#define VIEW_X_MAX          222
#define VIEW_Y_MIN          7
#define VIEW_Y_MAX          150

/* Minimap viewport bounds */
#define MINI_X_MIN          239
#define MINI_X_MAX          308
#define MINI_Y_MIN          7
#define MINI_Y_MAX          54

/* STRONG.DAT directory entry (21 bytes on disk / in cache) */
typedef struct {
    byte  flag;         /* +0x00 */
    dword offset;       /* +0x01 */
    int   size;         /* +0x05 (low 16 bits of size used by text/small loaders) */
    word  size_hi;      /* +0x07 */
    byte  cache[12];    /* +0x09..+0x14 runtime cache metadata / pointers */
} DatEntry;

/* Sprite descriptor referenced by mouse hit-testing (seg[3]) */
typedef struct {
    byte  pad_00[0x0d];
    int   height;       /* +0x0d */
    byte  pad_0f[0x08];
    int   half_width;   /* +0x17 */
} SpriteDesc;

/* Renderable entity / building entry in seg[3] hit-test table (0x34 = 52 bytes) */
typedef struct {
    byte            pad_00[0x12];
    byte            frame_idx;    /* +0x12 */
    SpriteDesc far * far *frames; /* +0x13..+0x16 */
    byte            pad_17[0x0f];
    int             screen_x;     /* +0x26 */
    int             screen_y;     /* +0x28 */
    byte            pad_2a[0x0a];
} DisplayEntity;

/* -------------------------------------------------------------------------
 * Resident seg[0] hardware drivers (0000:0264..0802, src/res00.asm)
 * ------------------------------------------------------------------------- */
int   far snd_drv_init(word drv_seg);                             /* 0000:026c */
void  far snd_drv_free(word drv_seg);                             /* 0000:0295 */

dword far xms_init(void);                                         /* 0000:02c9 */
void  far xms_copy_from(void far *dst, dword xms_off, dword len); /* 0000:032f */
void  far xms_copy_to(dword xms_off, void far *src, dword len);   /* 0000:03c2 */
void  far xms_free(void);                                         /* 0000:044f */
void  far xms_resize(dword new_size);                             /* 0000:0472 */

dword far ems_init(void);                                         /* 0000:04b3 */
dword far ems_init_alt(void);                                     /* 0000:0532 */
void  far ems_copy_from(void far *dst, dword ems_off, dword len); /* 0000:05c5 */
void  far ems_copy_to(dword ems_off, void far *src, dword len);   /* 0000:0632 */
void  far ems_free(void);                                         /* 0000:069f */
void  far ems_resize(dword new_size);                             /* 0000:06c4 */

byte  far rng_next_byte(void);                                    /* 0000:06f8 */
void  far rng_seed(dword seed);                                   /* 0000:0730 */

void  far criterr_init(void);                                     /* 0000:0776 */
word  far criterr_restore(void);                                  /* 0000:07e7 */

/* -------------------------------------------------------------------------
 * Resident seg[2] Mouse ISR & transparent row blit (038e:0002..01ca, src/res02.asm)
 * ------------------------------------------------------------------------- */
int  far mouse_init(void);                                        /* 038e:014b */
void far blit_transparent_row(byte far *dst, byte far *src, word count); /* 038e:01a6 */

/* -------------------------------------------------------------------------
 * Resident seg[3] Software mouse cursor & hit testing (03aa:000b..0591, src/res03.c)
 * ------------------------------------------------------------------------- */
byte far mouse_in_terrain_bounds(int x, int y);                   /* 03aa:000b */
int  far mouse_hit_entity(int x, int y);                          /* 03aa:005b */
byte far mouse_select_cursor(void);                               /* 03aa:0165 */
void far mouse_save_under(word vga_seg, int x, int y);            /* 03aa:0266 */
void far mouse_draw_cursor(word vga_seg, byte far *sprite, int x, int y); /* 03aa:02ec */
void far mouse_isr_update(int raw_x, int raw_y, byte buttons);    /* 03aa:0372 */

/* -------------------------------------------------------------------------
 * Overlay prototypes (selected shared entry points; expanded per module)
 * ------------------------------------------------------------------------- */
/* OVR_00: VGA / BIOS / Mouse / LBM assembly primitives */
void far ovr00_set_video_mode(int mode);                          /* thunk 03 @ 0016 */
void far ovr00_wait_key(void);                                    /* thunk 11 @ 0030 */
int  far ovr00_kbhit(void);                                       /* thunk 12 @ 0039 */
word far ovr00_mouse_buttons(void);                               /* thunk 00 @ 004a */
void far ovr00_mouse_shutdown(void);                              /* thunk 04 @ 017a */
void far ovr00_sound_shutdown(void);                              /* thunk 38 @ 07aa */

/* OVR_01: Main input / viewport / party panel */
void far ovr01_set_priority(int level, word vga_seg);             /* thunk 07 @ 0098 */
int  far ovr01_poll_event(void);                                  /* thunk 10 @ 0d35 */
void far ovr01_handle_click(void);                                /* thunk 11 @ 17b3 */
void far ovr01_redraw_panel(void);                                /* thunk 12 @ 130a */
void far ovr01_redraw_view(void);                                 /* thunk 13 @ 025a */
void far ovr01_set_stance(int a, int b);                          /* thunk 20 @ 10c7 */

/* OVR_02: Text / UI helpers */
word far ovr02_draw_line(char *text, void far *font, int w, int color);
void far ovr02_show_msg(char *msg, word vga_seg);                 /* thunk 12 @ 08ef */

/* OVR_04: Fatal error handler */
void far fatal_error(int err);

/* OVR_06: Sprite blitter */
void far ovr06_blit(void far *sprite, int a3, int a4, int a5, int a6, int a7, int a8);

/* OVR_09: Startup / Config / Cleanup */
void far ovr09_init(void);                                        /* thunk 01 @ 0579 */
void far ovr09_cleanup(char far *path);                           /* thunk 05 @ 016c */

/* OVR_11: MIDI / Sound */
void far ovr11_play_music(int track, int loop_flag);              /* thunk 00 @ 0633 */

/* OVR_14: Main menu & unit focus */
void far ovr14_main_menu(void);                                   /* thunk 00 @ 0685 */
void far ovr14_focus_party(byte party, int flag);                 /* thunk 05 @ 18fe */

/* OVR_15: Combat checks */
byte far ovr15_battle_active(void);                               /* thunk 11 @ 288b */

/* OVR_17: File I/O & STRONG.DAT reader */
void far * far ovr17_load_res(DatEntry far *entry);
void far       ovr17_close_file(int fd);
void far * far ovr17_alloc(dword size);

/* OVR_19: Save / Load */
void far ovr19_load_save(int slot);                               /* thunk 00 @ 081e */

/* OVR_21: Kingdom UI */
void far ovr21_overview(void);                                    /* thunk 00 @ 1835 */
void far ovr21_clear_help(void);

/* OVR_28: Menu / Pause / Controls */
byte far ovr28_run_menu(void *items, int count, int a, int b, int c);
void far ovr28_toggle_pause(void);                                /* thunk 03 @ 03d3 */
void far ovr28_step_time(int steps);                              /* thunk 08 @ 0000 */
void far ovr28_update_pause_btn(void);                            /* thunk 10 @ 007e */

/* OVR_29: Animation frame helper */
void far ovr29_init(void);
void far ovr29_draw(int slot, byte anim_type, int a3, int a4, int a5, int a6);

/* OVR_34: Region command UI */
void far ovr34_command_region(byte party);                        /* thunk 01 @ 0689 */

/* OVR_41: Map scroll, view toggle & HUD refresh */
void far ovr41_update_party_ui(byte party);                       /* thunk 12 @ 04c0 */
void far ovr41_scroll_map(int dir, int fast);                     /* thunk 19 @ 15a0 */
void far ovr41_toggle_view(void);                                 /* thunk 20 @ 1847 */
void far ovr41_refresh_hud(void);                                 /* thunk 22 @ 199c */

/* OVR_42: Title screen / Demo / Tutorial */
byte far ovr42_title_screen(void);                                /* thunk 00 @ 08df */

/* OVR_47: Inspector tabs (F5..F8) */
void far ovr47_open_tab(int tab);                                 /* thunk 00 @ 004b */

/* OVR_50: In-game help / manual viewer */
void far ovr50_print_help(char *text);
void far ovr50_show_page(byte page);
void far ovr50_help_menu(void);

#endif /* STRONGHOLD_H */
