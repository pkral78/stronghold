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

/* Rectangle + target video segment descriptor (10 bytes, e.g. DGROUP 0x044a, 0x0468) */
typedef struct {
    int  x1;
    int  y1;
    int  x2;
    int  y2;
    word seg;
} RectSeg;

/* Loaded LBM image handle returned by OVR_03 */
typedef struct {
    byte  palette[768]; /* +0x000..+0x2ff (256 * 3) */
    byte far *pixels;   /* +0x300..+0x303 */
    void far *alloc;    /* +0x304..+0x307 */
} LbmImage;

/* Packed proportional bitmap font (96 glyphs: ASCII 0x20..0x7F) */
typedef struct {
    byte height;        /* +0x000 */
    word offsets[96];   /* +0x001..+0x0c0 */
    byte widths[96];    /* +0x0c1..+0x120 */
    byte pixels[1];     /* +0x121.. */
} FontData;

/* STRONG.DAT directory entry (21 bytes on disk / in LRU cache) */
typedef struct DatEntry {
    byte             flag;     /* +0x00 (0 = unloaded/cached DatEntry handle) */
    dword            offset;   /* +0x01..+0x04 offset in STRONG.DAT */
    dword            size;     /* +0x05..+0x08 payload size in bytes */
    struct DatEntry far *prev; /* +0x09..+0x0c LRU prev pointer */
    struct DatEntry far *next; /* +0x0d..+0x10 LRU next pointer */
    void far        *data;     /* +0x11..+0x14 cached conventional RAM payload */
} DatEntry;

/* Animation specification record (30 = 0x1e bytes, used by OVR_20) */
typedef struct {
    byte  slot;         /* +0x00 */
    byte  pad_01[0x1a]; /* +0x01..+0x1a */
    byte  num_frames;   /* +0x1b */
    byte  pad_1c[0x02]; /* +0x1c..+0x1d */
} AnimSpec;

/* Animation lookup table (176 = 0xb0 bytes: 22 spec ptrs + 22 frame ptrs) */
typedef struct {
    AnimSpec far *specs[22];  /* +0x00..+0x57 */
    DatEntry far *frames[22]; /* +0x58..+0xaf */
} AnimTable;

/* DIGPAK / MIDPAK sound resource header (13 = 0x0d bytes) */
typedef struct {
    byte      type;       /* +0x00: 3 = sound (.VOC / .XMI) */
    void far *sound;      /* +0x01..+0x04: pointer to PCM/XMI payload (+0x0d) */
    word      sndlen;     /* +0x05..+0x06: payload length in bytes */
    int far  *isplaying;  /* +0x07..+0x0a: pointer to playing flag (g_dig_playing) */
    word      frequency;  /* +0x0b..+0x0c: Hz sample rate (0 for XMI) */
} SoundHdr;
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

/* Building / terrain tile definition in seg[12] (39 = 0x27 bytes, 248 entries) */
typedef struct {
    char far *name;               /* +0x00 */
    char far *desc;               /* +0x04 */
    char far *action;             /* +0x08 */
    byte      field_0c;           /* +0x0c */
    byte      tile_class;         /* +0x0d */
    byte      props[25];          /* +0x0e..+0x26 */
} BldgDef;

/* Unit / monster definition in seg[12] (149 = 0x95 bytes, 42 entries) */
typedef struct {
    byte          stats[36];      /* +0x00..+0x23 */
    char far     *name;           /* +0x24 */
    AnimSpec far *anims;          /* +0x28 */
    byte          extra[100];     /* +0x2c..+0x8f */
    char far     *weapon;         /* +0x90 */
    byte          tail;           /* +0x94 */
} UnitDef;

/* Spell definition in seg[18] (33 = 0x21 bytes, 15 entries) */
typedef struct {
    char far *name;               /* +0x00 */
    char far *prep;               /* +0x04 */
    byte      props[25];          /* +0x08..+0x20 */
} SpellDef;

/* Construction / timed map-effect queue entry in seg[17] (18 = 0x12 bytes, 50 entries) */
typedef struct {
    word timer;                   /* +0x00 */
    int  x;                       /* +0x02 */
    int  y;                       /* +0x04 */
    byte max_frames;              /* +0x06 */
    byte pad_07;                  /* +0x07 */
    byte bldg_id;                 /* +0x08 */
    byte region_idx;              /* +0x09 */
    byte pad_0a[4];               /* +0x0a..+0x0d */
    byte state;                   /* +0x0e */
    byte pad_0f[2];               /* +0x0f..+0x10 */
    byte frame;                   /* +0x11 */
} BuildQueueEntry;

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
void far * far ovr00_norm_ptr(void far *ptr);                     /* thunk 01 @ 0000 */
void far ovr00_set_video_mode(int mode);                          /* thunk 03 @ 0016 */
word far ovr00_wait_key(void);                                    /* thunk 11 @ 0030 */
int  far ovr00_kbhit(void);                                       /* thunk 12 @ 0039 */
word far ovr00_mouse_buttons(void);                               /* thunk 00 @ 004a */
void far ovr00_vga_blit_rect(int x1, int y1, int x2, int y2, word src_seg, word dst_seg); /* thunk 07 @ 005d */
void far ovr00_planar_to_chunky(byte far *src, byte far *dst, word count, byte planes, word row_bytes); /* thunk 12 @ 00aa */
dword far ovr00_bswap32(dword val);                               /* thunk 10 @ 00eb */
word far ovr00_bswap16(word val);                                 /* thunk 09 @ 00fc */
byte far ovr00_fn_0107(byte e1, byte e2, byte e3);                /* thunk 06 @ 0107 (slope shade A) */
byte far ovr00_fn_014b(byte e1, byte e2, byte e3);                /* thunk 05 @ 014b (slope shade B) */
void far ovr00_mouse_shutdown(void);                              /* thunk 04 @ 017a */
word far ovr00_mouse_status(void);                                /* thunk 02 @ 0190 */
void far ovr00_mouse_set_pos(int raw_x, int raw_y);               /* thunk 08 @ 01a7 */
void far ovr00_fn_01bf(byte far *pal, int start, int count);      /* thunk 50 @ 01bf */
void far ovr00_set_palette(byte far *pal);                        /* thunk 51 @ 01df */
int  far ovr00_fn_0203(byte far *rle_src, byte far *row_buf, int width); /* thunk 55: rle_decode_row */
int  far ovr00_fn_0241(byte far *rle_src, byte far *vga_dst, int width); /* thunk 54: rle_blit_row */
void far ovr00_replace_color(byte far *pixels, byte old_c, byte new_c); /* thunk 47 @ 0292 */
void far ovr00_fn_02b5(byte far *vga_dst, byte far *row_buf, int skip, int src_w, int max_w, word mask); /* thunk 57: blit_scaled_row */
int  far ovr00_fn_032d(byte far *src, byte far *dst, int width);  /* thunk 49: rle_encode_row */
int  far ovr00_fn_03b6(byte far *rle_src, byte far *row_buf, int width); /* thunk 53: rle_decode_row_flip */
int  far ovr00_fn_03fc(byte far *rle_src, byte far *vga_dst, int width); /* thunk 48: rle_blit_row_flip */
void far ovr00_fn_044e(byte far *row_buf, int width, int color, int thresh, byte far *noise, int seed); /* thunk 56: dither_row */
void far ovr00_draw_line_raw(int x1, int y1, int x2, int y2, byte color, word dst_seg); /* thunk 45 @ 04b7 */
void far ovr00_fn_0a24(word far *flags, int x1, int y1, int x2, int y2, word mask);     /* thunk 22 @ 0a24 */
void far ovr00_fn_0a67(word far *flags, int x1, int y1, int x2, int y2, word mask);     /* thunk 23 @ 0a67 */
void far ovr00_fill_rect(int x1, int y1, int x2, int y2, int color, word dst_seg); /* thunk 42 @ 05e5 */
void far ovr00_fn_0652(int x, byte y, byte c1, byte c2, word seg); /* thunk 44 @ 0652 */
void far ovr00_fn_0687(int x, byte y, byte c1, byte c2, word seg); /* thunk 43 @ 0687 */
byte far ovr00_dig_status(void);                                  /* thunk 31 @ 06bf */
void far ovr00_dig_play(void far *snd_struc);                     /* thunk 37 @ 06d1 */
void far ovr00_dig_stop(void);                                    /* thunk 39 @ 06fb */
void far ovr00_dig_post_audio(void far *snd_struc);               /* thunk 36 @ 070d */
byte far ovr00_dig_installed(void);                               /* thunk 35 @ 071e */
void far ovr00_midi_play_seq(int seq);                            /* thunk 33 @ 075f */
byte far ovr00_midi_register_xmi(void far *xmi, word len, int flags); /* thunk 27 @ 078c */
void far ovr00_sound_shutdown(void);                              /* thunk 38 @ 07aa */
int  far ovr00_midi_status(void);                                 /* thunk 29 @ 07bc */
int  far ovr00_midi_installed(void);                              /* thunk 30 @ 07ce */
void far ovr00_midi_init_drv(void far *adv, void far *ad);        /* thunk 34 @ 07fb */
void far ovr00_dig_set_pan(word pan);                             /* thunk 41 @ 0819 */
void far ovr00_midi_set_vol(int vol, int ms);                     /* thunk 28 @ 082e */
void far ovr00_fill_tri_fast(int x1, int y1, int x2, int y2, int x3, int y3, word color, word dst_seg); /* thunk 26 @ 0846 */
void far ovr00_hline_clip(int x1, int x2, int y, word color, RectSeg far *clip); /* thunk 25 @ 09c9 */
byte far ovr00_detect_cpu_speed(void);                            /* thunk 24 @ 0a18 */
void far ovr00_fn_0aac(byte far *src, byte far *dst, int rows);   /* thunk 20 @ 0aac (FLI_BRUN) */
void far ovr00_fn_0af7(byte far *src, byte far *dst);             /* thunk 19 @ 0af7 (FLI_LC) */
void far ovr00_vga_wait_vsync(void);                              /* thunk 18 @ 0b8b */
void far * far ovr00_fn_0b94(void far *ptr);                      /* thunk 15 @ 0b94 (norm ptr) */
void far ovr00_fn_0bad(void far *src, void far *dst, word words); /* thunk 17 @ 0bad (FLI_COPY) */
void far ovr00_fn_0bc8(void far *dst, word words);                /* thunk 21 @ 0bc8 (FLI_BLACK) */
void far ovr00_fn_0bde(byte far *src, byte far *pal);             /* thunk 16 @ 0bde (FLI_COLOR) */

/* OVR_01: Main input / viewport / party panel */
void far ovr01_draw_party_btn(int party, word vga_seg);           /* thunk 08 @ 0000 */
void far ovr01_set_priority(int level, word vga_seg);             /* thunk 07 @ 0098 */
int  far ovr01_mini_tri_x(int party);                             /* thunk 14 @ 018a */
int  far ovr01_mini_tri_y(int party);                             /* thunk 15 @ 01eb */
void far ovr01_calc_sparkle_pos(void);                            /* thunk 16 @ 0217 */
word far ovr01_x_to_pan(int x);                                   /* thunk 02 @ 0245 */
void far ovr01_redraw_view(void);                                 /* thunk 13 @ 025a */
void far ovr01_tick_anim(void);                                   /* thunk 00 @ 046b */
void far ovr01_clear_sparkle(void);                               /* thunk 01 @ 0573 */
void far ovr01_step_build_queue(void);                            /* thunk 09 @ 05e9 */
void far ovr01_step_anim_tick(void);                              /* thunk 06 @ 0938 */
void far ovr01_reset_idle_fx(void);                               /* thunk 17 @ 0ad1 */
word far ovr01_wait_debug_key(void);                              /* thunk 18 @ 0adf */
int  far ovr01_poll_event(void);                                  /* thunk 10 @ 0d35 */
void far ovr01_update_party_slot(int party);                      /* thunk 19 @ 0efd */
void far ovr01_set_stance(int x, int y);                          /* thunk 20 @ 10c7 */
void far ovr01_redraw_panel(void);                                /* thunk 12 @ 130a */
byte far ovr01_can_toggle_view(void);                             /* thunk 03 @ 15d6 */
void far ovr01_clear_card_bg(void);                               /* thunk 05 @ 1662 */
int  far ovr01_is_gold_pixel(byte col);                           /* thunk 21 @ 1759 */
void far ovr01_handle_click(void);                                /* thunk 11 @ 17b3 */
byte far ovr01_check_input(void);                                 /* thunk 04 @ 1d7c */

/* OVR_02: Font loader, proportional text & message bar */
byte far * far ovr02_font_parse(byte far *lbm_pixels);            /* @ 0035 */
byte far * far ovr02_font_load(int res_id);                       /* @ 021a */
void far       ovr02_draw_char(char ch, byte far *font, byte color); /* @ 028c */
byte far       ovr02_char_width(byte far *font, byte ch);         /* @ 04eb */
word far       ovr02_draw_line(char *text, void far *font, int max_x, byte color); /* @ 050a */
word far       ovr02_draw_clipped(char *text, void far *font, int max_x, byte color); /* @ 0634 */
int  far       ovr02_measure_str(char *text, byte far *font);     /* @ 06ea */
byte far       ovr02_wait_ticks(dword ticks);                     /* @ 072b */
byte far       ovr02_wait_sound(byte fallback_ticks);             /* @ 080b */
void far       ovr02_show_msg(char *msg, word vga_seg);           /* @ 08ef */
void far       ovr02_show_msg_delayed(char *msg, word vga_seg);   /* @ 09f5 */
void far       ovr02_show_msg_vga(char *msg);                     /* @ 0a1b */
void far       ovr02_reset_msg_timer(void);                       /* @ 0a30 */
void far       ovr02_show_msg_modal(char *msg, word vga_seg);     /* @ 0a41 */

/* OVR_03: LBM / resource image loader */
void far * far     ovr03_align_seg(void far *ptr);                /* thunk 01 @ 0000 */
LbmImage far * far ovr03_load_lbm(int res_id, int a, int b);      /* thunk 00 @ 0321 */

/* OVR_04: Fatal error handler */
void far fatal_error(int err);

/* OVR_06: Sprite / RLE / isometric perspective blitter */
byte far * far ovr06_compress_rect(byte far *src, int x1, int y1, int x2, int y2, word hdr_len); /* @ 0000 */
byte far * far ovr06_capture_rle(byte far *src, int x1, int y1, int x2, int y2); /* @ 0148 */
byte far * far ovr06_capture_anchored(byte far *src, int x1, int y1, int x2, int y2, int ax, int ay); /* @ 0168 */
void far ovr06_blit_rle(void far *sprite, word dst_off, word dst_seg); /* thunk 02 @ 01b2 */
void far ovr06_blit_rle_dir(void far *sprite, word dst_off, word dst_seg, char flip); /* @ 0239 */
void far ovr06_blit_clipped(void far *sprite, int x, int y, RectSeg far *clip, char flip); /* @ 02a9 */
void far ovr06_blit_opaque(void far *sprite, int x, int y, RectSeg far *clip); /* @ 04c2 */
void far ovr06_blit_scaled(void far *sprite, int x, int y, RectSeg far *clip, byte scale, char flip); /* @ 06bc */
void far ovr06_dissolve_row(byte far *row, int count, byte color, byte thresh); /* @ 0879 */
void far ovr06_remap_row(byte far *row, int count);               /* @ 08ba */
void far ovr06_blit_tinted(void far *sprite, int x, int y, RectSeg far *clip, byte scale, char flip, byte color, byte thresh, byte seed); /* @ 08ed */
void far ovr06_blit(void far *sprite, int x, int y, RectSeg far *clip, byte scale, char flip); /* @ 0bf2 */
void far ovr06_blit_column(void far *sprite, int x, int y1, byte s1, int y2, byte s2, RectSeg far *clip); /* @ 0db7 */
void far ovr06_blit_slanted(void far *sprite, int x1, int y1, byte s1, int x2, int y2, byte s2, RectSeg far *clip, char flip); /* @ 0f7d */
void far ovr06_init_noise(void);                                  /* @ 11f0 */
void far ovr06_blit_foliage_line(void far *spr1, void far *spr2, int x1, int y1, byte s1, int x2, int y2, byte s2, RectSeg far *clip, byte ratio); /* @ 1240 */

/* OVR_07: Geometry, triangles, rectangles & Cohen-Sutherland clipped lines */
void far ovr07_swap(int far *a, int far *b);                      /* @ 0000 */
int  far ovr07_sign(int val);                                     /* thunk 03 @ 0026 */
void far ovr07_fill_triangle(int x1, int y1, int x2, int y2, int x3, int y3, word color, RectSeg far *clip); /* @ 0044 */
void far ovr07_fill_rect(int x1, int y1, int x2, int y2, word color, RectSeg far *clip); /* @ 03c4 */
void far ovr07_draw_line(int x1, int y1, int x2, int y2, byte color, RectSeg far *clip); /* thunk 02 @ 0466 */

/* OVR_08: Mouse cursor hide/show, save-under sync & input polling */
void far ovr08_hide_cursor(RectSeg far *rect);                    /* thunk 00 @ 0000 */
void far ovr08_update_save_under(word cx, word cy, RectSeg far *rect); /* @ 00fe */
void far ovr08_flush_cursor(void);                                /* thunk 07 @ 0225 */
void far ovr08_show_cursor(RectSeg far *rect);                    /* thunk 01 @ 0256 */
void far ovr08_init_mouse(void);                                  /* @ 034a */
byte far ovr08_poll_mouse(int far *out_x, int far *out_y);        /* @ 0388 */
void far ovr08_clear_mouse_buttons(void);                         /* @ 0401 */
word far ovr08_read_mouse_buttons(void);                          /* @ 0415 */
void far ovr08_reset_cursor_drawn(void);                          /* @ 043e */

/* OVR_09: Startup, config (game.cfg), world/terrain generation & cleanup */
void far       ovr09_draw_backdrop(void);                         /* @ 0000 */
char far * far ovr09_replace_fname(char far *path, char far *fname); /* @ 009a */
char far * far ovr09_strip_slash(char far *path);                 /* @ 00fe */
char far * far ovr09_add_slash(char far *path);                   /* @ 0132 */
void far       ovr09_cleanup(char far *path);                     /* thunk 05 @ 016c */
void far       ovr09_setup_dirs(void);                            /* @ 01c8 */
void far       ovr09_enable_mouse(void);                          /* @ 023c */
void far       ovr09_load_config(void);                           /* @ 024d */
void far       ovr09_init(void);                                  /* thunk 01 @ 0579 */
void far       ovr09_mark_water_tris(void);                       /* @ 0693 */
void far       ovr09_gen_map(void);                               /* @ 08dc */
void far       ovr09_init_tile_defs(void);                        /* @ 1697 */
void far       ovr09_alloc_world(void);                           /* @ 16ef */
void far       ovr09_build_proj_tables(void);                     /* @ 17e8 */
byte far       ovr09_tile_is_land(int x, int y);                  /* @ 1f1d */
void far       ovr09_clear_units(void);                           /* @ 1fa9 */
void far       ovr09_free_temp_buffers(void);                     /* @ 1fba */
void far       ovr09_reset_session(void);                         /* @ 20ee */
void far       ovr09_new_game_world(void);                        /* @ 2101 */
byte far       ovr09_get_elev(int x, int y);                      /* @ 233e */
void far       ovr09_set_elev(int x, int y, byte val);            /* @ 237a */
byte far       ovr09_get_water_mask(int x, int y);                /* @ 23b5 */
int  far       ovr09_quad_elev_sum(int x, int y);                 /* @ 23f9 */
int  far       ovr09_river_dir_clear(int x, int y, byte dir);     /* @ 2452 */
byte far       ovr09_pick_river_dir(int x, int y, char prev_dir, byte far *turn_dir, byte far *turn_cnt); /* @ 24c3 */
void far       ovr09_mark_water_cell(int x, int y);               /* @ 2651 */
void far       ovr09_carve_rivers(void);                          /* @ 2883 */
void far       ovr09_mark_slopes(void);                           /* @ 2d36 */
void far       ovr09_build_remap_lut(void);                       /* @ 2d9e */
void far       ovr09_normalize_answer(char far *str);             /* @ 2e9a */
void far       ovr09_check_manual(void);                          /* @ 2ee2 */

/* OVR_10: Isometric 3D terrain / building / minimap renderer & slope queries */
int  far ovr10_rel_elev(int dx, int dy);                          /* thunk 01 @ 0000 */
byte far ovr10_rel_flags(int dx, int dy);                         /* thunk 15 @ 0080 */
int  far ovr10_proj_elev(int dx, int dy, int far *raw_elev);      /* thunk 16 @ 0101 */
byte far ovr10_rel_bldg(int dx, int dy);                          /* thunk 17 @ 0159 */
void far ovr10_calc_cam_elev(void);                               /* thunk 18 @ 023c */
void far ovr10_draw_2d_views(void);                               /* thunk 03 @ 02f0 */
void far ovr10_copy_rect(RectSeg far *rect);                      /* thunk 06 @ 0313 */
void far ovr10_capture_rect(RectSeg far *rect);                   /* thunk 07 @ 0345 */
void far ovr10_refresh_2d_views(void);                            /* thunk 04 @ 03a6 */
byte far ovr10_shade_tri(byte e1, byte e2, byte e3, byte flags, byte mask); /* thunk 11 @ 049f */
byte far ovr10_shade_cliff(byte e1, byte e2, byte e3, byte flags, byte mask); /* thunk 19 @ 04c4 */
void far ovr10_draw_foreground(RectSeg far *clip);                /* thunk 09 @ 04e9 */
void far ovr10_draw_front_walls(RectSeg far *clip);               /* thunk 12 @ 08ee */
void far ovr10_render_scene(void);                                /* thunk 00 @ 0995 */
void far ovr10_redraw_minimap(void);                              /* thunk 05 @ 1db4 */
void far ovr10_redraw_mini_3d(void);                              /* thunk 10 @ 1e76 */
void far ovr10_redraw_scene_raw(void);                            /* thunk 08 @ 1efc */
void far ovr10_render_mini_3d(void);                              /* thunk 14 @ 1f99 */
byte far ovr10_tile_flat(int x, int y);                           /* thunk 02 @ 306b */
byte far ovr10_tile_slope_class(int x, int y);                    /* thunk 13 @ 3172 */

/* OVR_11: DIGPAK / MIDPAK audio & music driver manager */
void far ovr11_poll_sound(void);                                  /* thunk 06 @ 0000 */
byte far ovr11_purge_sound(char force);                           /* thunk 05 @ 026f */
void far ovr11_stop_all(void);                                    /* @ 032e */
int  far ovr11_any_playing(void);                                 /* @ 034e */
byte far ovr11_sound_playing(void);                               /* thunk 07 @ 037e */
void far ovr11_play_sound_pan(byte snd_id, int mode, word pan);   /* @ 039a */
void far ovr11_play_music(byte track, int loop_flag);             /* thunk 00 @ 0633 */
void far ovr11_play_midi(byte snd_id, int mode);                  /* @ 0648 */
void far * far ovr11_align_copy(void far *ptr, dword size);       /* @ 0761 */
void far ovr11_patch_irq(byte far *drv, char irq_hex);            /* @ 07c2 */
void far ovr11_init_digpak(void);                                 /* thunk 01 @ 081e */
void far ovr11_init_midpak(void);                                 /* thunk 12 @ 0956 */
int  far ovr11_screen_x_to_pan(int far *screen_x);                /* @ 0afd */

/* OVR_12: Entity animation, targeting, depth-sorting & stat helpers */
byte        far ovr12_any_anim_active(void);                      /* thunk 22 @ 0000 */
word        far ovr12_get_terrain_y(int x);                       /* thunk 20 @ 0032 */
int         far ovr12_clamp_ent_x(int x);                         /* thunk 05 @ 005e */
byte        far ovr12_ent_blocked(void far *ent);                 /* thunk 19 @ 0079 */
byte        far ovr12_target_nonzero(byte far *p);                /* thunk 18 @ 00b7 */
byte        far ovr12_find_attack_target(void far *ent, byte far *out_id); /* thunk 17 @ 00ce */
byte        far ovr12_find_heal_target(void far *ent, byte far *out_id, char self_idx); /* thunk 16 @ 0426 */
byte        far ovr12_find_nearest_enemy(void far *ent, int far *dx_s, int far *dy_s, word far *dist); /* thunk 23 @ 093e */
void        far ovr12_reset_ent_anim(void far *ent);              /* thunk 04 @ 0a53 */
void        far ovr12_clear_ent_state(void far *ent);             /* thunk 24 @ 0a8d */
void        far ovr12_end_ent_attack(void far *ent);              /* thunk 25 @ 0a9f */
char far *  far ovr12_format_unit_title(void far *ent, char far *dst); /* thunk 03 @ 0ac0 */
signed char far ovr12_get_stat_mod(byte reg_idx, byte stat_id);   /* thunk 06 @ 0c1e */
signed char far ovr12_get_unit_weapon_bonus(void far *unit);      /* thunk 08 @ 0c7c */
signed char far ovr12_get_weapon_bonus(void far *ent);            /* thunk 07 @ 0c9f */
signed char far ovr12_get_ac_bonus(void far *unit);               /* thunk 11 @ 0cc6 */
signed char far ovr12_get_armor_bonus(void far *ent);             /* thunk 10 @ 0cef */
byte        far ovr12_ent_can_act(void far *ent);                 /* thunk 26 @ 0d1c */
byte        far ovr12_ent_facing_other(void far *other, void far *ent); /* thunk 27 @ 0d4d */
void        far ovr12_step_projectile(void far *ent, void far *spec, void far *frame); /* thunk 28 @ 0d82 */
void        far ovr12_draw_ent_fx(byte ent_idx, RectSeg far *clip); /* thunk 29 @ 1035 */
void        far ovr12_refresh_ent_fx(void far *ent);              /* thunk 14 @ 11c1 */
void        far ovr12_reorder_ent_grid(int old_idx, int new_idx); /* thunk 30 @ 120b */
void        far ovr12_clear_ent_from_grid(int ent_id);            /* thunk 31 @ 15bd */
void        far ovr12_shift_ent_grid(int min_id);                 /* thunk 33 @ 16cd */
byte        far ovr12_sort_ent_depth(int ent_idx);                /* thunk 21 @ 177f */
void        far ovr12_notify_unit_moved(void far *unit);          /* thunk 02 @ 196b */
void        far ovr12_draw_entities(void);                        /* thunk 01 @ 19e0 */
void        far ovr12_step_entities(void);                        /* thunk 00 @ 1ad8 */
byte        far ovr12_cleric_turn_rank(byte level);               /* thunk 09 @ 1bc1 */
byte        far ovr12_can_turn_undead_hd(byte undead_hd, byte cleric_lv); /* thunk 32 @ 1bf5 */
byte        far ovr12_find_turn_target(void far *ent, byte far *out_id); /* thunk 13 @ 1c26 */
void        far ovr12_draw_sparkle(void);                         /* thunk 12 @ 1d0c */
byte        far ovr12_weapon_hits_target(void far *atk, void far *def); /* thunk 15 @ 1da5 */

/* OVR_13: 2D overview/minimap renderer, palette cycling & map click handlers */
void far ovr13_step_sun_anim(void);                               /* thunk 05 @ 0000 */
void far ovr13_tick_fx(void);                                     /* thunk 09 @ 005b */
byte far ovr13_get_pixel(int x, int y, RectSeg far *rect);        /* thunk 10 @ 0186 */
int  far ovr13_get_2d_elev(int dx, int dy);                       /* thunk 11 @ 01a4 */
word far ovr13_get_2d_flags(int dx, int dy);                      /* thunk 12 @ 01fb */
void far ovr13_draw_minimap_units_filt(void);                     /* thunk 13 @ 0255 */
void far ovr13_draw_minimap_units(void);                          /* thunk 14 @ 0472 */
void far ovr13_draw_minimap_castles(void);                        /* thunk 15 @ 06a2 */
void far ovr13_draw_2d_wall(int x, int y, byte f_above, byte f_here, word seg); /* thunk 16 @ 0883 */
void far ovr13_draw_minimap_2d(void);                             /* thunk 01 @ 08ee */
void far ovr13_draw_overview_tile(int dx, int dy);                /* thunk 17 @ 0c22 */
void far ovr13_draw_overview_units(void);                         /* thunk 18 @ 0e03 */
byte far ovr13_unit_matches_filter(int unit_idx);                 /* thunk 06 @ 1045 */
void far ovr13_draw_overview_units_filt(void);                    /* thunk 08 @ 113d */
void far ovr13_draw_overview_castles(void);                       /* thunk 19 @ 135d */
void far ovr13_draw_overview_map(void);                           /* thunk 00 @ 1558 */
void far ovr13_click_overview(int x, int y, int btn);             /* thunk 02 @ 1945 */
void far ovr13_click_minimap(int x, int y, int btn);              /* thunk 03 @ 1a01 */
void far ovr13_refresh_minimap_2d(void);                          /* thunk 04 @ 1abd */
void far ovr13_draw_overview_bldgs(void);                         /* thunk 07 @ 1b3b */

/* OVR_14: Tile passability, unit orders, sim tick & status bar */
byte  far ovr14_tile_has_water(int x, int y);                     /* thunk 13 @ 0000 */
byte  far ovr14_tile_dry_south(int x, int y);                     /* thunk 14 @ 007e */
byte  far ovr14_tile_slope_ok(int x, int y);                      /* thunk 22 @ 00d8 */
byte  far ovr14_tile_passable(int x, int y);                      /* thunk 15 @ 01ec */
byte  far ovr14_tile_blocked(int x, int y, byte dir, byte flags); /* thunk 20 @ 027d */
byte  far ovr14_tile_blocked_fly(int x, int y, byte dir, byte is_enemy, byte can_fly); /* thunk 23 @ 0362 */
word  far ovr14_get_max_priority(byte party);                     /* thunk 08 @ 0451 */
int   far ovr14_px_to_priority(int px, byte party);               /* thunk 07 @ 0540 */
void  far ovr14_init_regions(void);                               /* thunk 02 @ 057a */
byte far * far ovr14_find_tile_orders(int x, int y);              /* thunk 12 @ 0585 */
void  far ovr14_draw_party_names(void);                           /* thunk 01 @ 05df */
void  far ovr14_main_menu(void);                                  /* thunk 00 @ 0685 */
dword far ovr14_elapsed_ticks(dword start_tick);                  /* thunk 04 @ 082f */
void  far ovr14_dec_byte(byte far *p);                            /* thunk 24 @ 0880 */
int   far ovr14_missing_view_ents(int unit_idx);                  /* thunk 25 @ 0894 */
void  far ovr14_update_region_unit(int x, int y, byte reg_idx, byte far *dirty_arr); /* thunk 26 @ 0941 */
void  far ovr14_update_unit_order(int unit_idx, int tx, int ty, void far *dirty_arr); /* thunk 18 @ 0ade */
void  far ovr14_recount_units(void);                              /* thunk 19 @ 0c2a */
void  far ovr14_tick_units(void);                                 /* thunk 27 @ 1082 */
void  far ovr14_focus_party(byte party, int flag);                /* thunk 05 @ 18fe */
void  far ovr14_apply_tile_orders(byte far *order_rec);           /* thunk 21 @ 1db1 */
byte  far ovr14_get_priority_px(byte party);                      /* thunk 06 @ 21ef */
void  far ovr14_get_stance_pcts(byte party, byte far *build, byte far *train, byte far *recruit); /* thunk 09 @ 2252 */
void  far ovr14_calc_stance_pcts(byte far *order_rec, byte party, byte far *build, byte far *train, byte far *recruit); /* thunk 10 @ 2303 */
void  far ovr14_on_unit_exit_view(void far *unit, byte flag);     /* thunk 11 @ 2430 */
void  far ovr14_sim_tick(void);                                   /* thunk 03 @ 251d */
void  far ovr14_on_entity_stoned(void);                           /* thunk 16 @ 26bd */
void  far ovr14_refresh_bottom_bar(void);                         /* thunk 17 @ 2a09 */

/* OVR_15: Unit animation table loader, unit/entity manager & D&D level/XP rules */
AnimTable far * far ovr15_slice_anim_table(byte far *pixels, AnimSpec far *specs, word count); /* thunk 19 @ 0000 */
AnimTable far * far ovr15_load_anim_table(int lbm_id, AnimSpec far *specs, byte count, char pack_mode); /* thunk 22 @ 03ac */
void far            ovr15_alloc_anim_tables(void);                /* thunk 08 @ 0462 */
void far            ovr15_load_unit_anims(char pack_mode);        /* thunk 03 @ 047b */
void far            ovr15_clear_entities(void);                   /* thunk 23 @ 0b05 */
void far            ovr15_block_ent_col(word col2);               /* thunk 05 @ 0b55 */
void far            ovr15_unmark_entities(void);                  /* thunk 07 @ 0b88 */
void far            ovr15_sync_view_entities(void);               /* thunk 24 @ 0bb7 */
void far            ovr15_remove_unit(word unit_idx);             /* thunk 04 @ 0e17 */
byte far            ovr15_has_friendly_guard(int x, int y);       /* thunk 25 @ 0ff0 */
byte far * far      ovr15_spawn_unit(int x, int y, int tx, int ty, byte unit_type, byte count, byte region_idx); /* thunk 00 @ 10a3 */
void far            ovr15_promote_unit(int unit_idx, byte new_type, char region_idx); /* thunk 18 @ 16a5 */
void far            ovr15_split_unit(int unit_idx);               /* thunk 17 @ 1aae */
char far * far      ovr15_capitalize_temp(char far *src);         /* thunk 01 @ 1c16 */
char far * far      ovr15_format_lord_name(char far *dst, void far *lord); /* thunk 02 @ 1c79 */
void far            ovr15_pack_anim_table(AnimTable far *tbl, AnimSpec far *specs, int count); /* thunk 20 @ 1cae */
byte far            ovr15_ent_grid_valid(byte ent_idx);           /* thunk 26 @ 1d87 */
int  far            ovr15_calc_ent_y(byte far *ent);              /* thunk 27 @ 1f5b */
byte far            ovr15_place_entity(byte far *ent, int dir, byte keep_pos, byte random_y); /* thunk 28 @ 1ffe */
byte far            ovr15_add_display_entity(int unit_idx, int dir, byte random_y); /* thunk 06 @ 2301 */
byte far            ovr15_roll_level_hp(byte far *unit);          /* thunk 09 @ 25dd */
dword far           ovr15_apply_prime_req_xp(byte far *unit, dword xp); /* thunk 10 @ 26bc */
byte far            ovr15_battle_active(void);                    /* thunk 11 @ 288b */
void far            ovr15_update_sel_pos(void);                   /* thunk 12 @ 28fa */
byte far            ovr15_select_leftmost_ent(void);              /* thunk 13 @ 2961 */
byte far            ovr15_select_rightmost_ent(void);             /* thunk 14 @ 2a0e */
byte far            ovr15_select_next_ent(void);                  /* thunk 15 @ 2ab9 */
byte far            ovr15_select_prev_ent(void);                  /* thunk 16 @ 2c18 */
word far            ovr15_pick_cull_unit(void);                   /* thunk 21 @ 2d75 */

/* OVR_16: Dialog, text input, system menu & save/load UI */
word far       ovr16_poll_input(void);                            /* thunk 07 @ 0000 */
void far       ovr16_draw_dialog_sparkle(void);                   /* thunk 08 @ 01b2 */
byte far       ovr16_hit_test_dialog(char far * far *items, int count, int offset); /* thunk 09 @ 0404 */
void far       ovr16_clear_dialog(void);                          /* thunk 01 @ 0533 */
void far       ovr16_draw_input_line(void far *bg, char far *text, word far *cursor_x, int row); /* thunk 10 @ 055b */
void far       ovr16_draw_dialog_items(char far * far *items, int count); /* thunk 11 @ 0664 */
byte far       ovr16_run_dialog_menu(char far *title, char far * far *items, int count, byte init_sel); /* thunk 12 @ 0706 */
char far * far ovr16_prompt_text(char far *title, int row, char far *initial_buf); /* thunk 03 @ 0c98 */
byte far       ovr16_run_dialog_menu_1(char far *title, char far * far *items, int count); /* thunk 02 @ 10a8 */
void far       ovr16_write_line(int fd, char far *str);           /* thunk 05 @ 10c5 */
char far * far ovr16_read_line(int fd);                           /* thunk 04 @ 1104 */
int  far       ovr16_load_save_list(char far * far *list);        /* thunk 13 @ 1175 */
void far       ovr16_write_save_list(char far * far *list, word count); /* thunk 14 @ 120d */
void far       ovr16_free_save_list(char far * far *list, word count);  /* thunk 15 @ 1288 */
void far       ovr16_change_msg_delay(void);                      /* thunk 16 @ 1303 */
void far       ovr16_clear_msg_bar(void);                         /* thunk 17 @ 144e */
void far       ovr16_draw_cancel_bar(void);                       /* thunk 18 @ 1470 */
void far       ovr16_run_menu_dialog(void);                       /* thunk 00 @ 14b1 */
void far       ovr16_new_world_dialog(void);                      /* thunk 06 @ 1ae8 */
int  far       ovr16_parse_digits(char far *str);                 /* thunk 20 @ 1d0f */
int  far       ovr16_prompt_num(char far *title, int row);        /* thunk 19 @ 1d55 */

/* OVR_17: File I/O, XMS/EMS backing store, LRU cache & allocator */
int  far       ovr17_open_file(int file_id);                      /* @ 0000 */
void far       ovr17_close_file(int file_id);                     /* @ 004e */
dword far      ovr17_read_file(int file_id, void far *buf, dword count); /* @ 008f */
void far       ovr17_init_files(void);                            /* @ 0470 */
void far       ovr17_seek_file(int file_id, dword pos);           /* @ 067b */
dword far      ovr17_tell_file(int file_id);                      /* @ 06fe */
void far       ovr17_free(void far *ptr);                         /* @ 0718 */
void far * far ovr17_alloc(dword size);                           /* @ 075a */
void far * far ovr17_realloc(void far *ptr, dword new_size);      /* @ 0822 */
void far * far ovr17_alloc_cache(dword size);                     /* @ 08d1 */
char far * far ovr17_fmt_temp(char far *fmt, ...);                /* @ 0953 */
char far * far ovr17_vsprintf_ret(char far *dst, char far *fmt, ...); /* @ 09df */
void far       ovr17_flush_msg(void);                             /* @ 0a10 */
void far       ovr17_reset_file_sizes(void);                      /* @ 0a6a */
dword far      ovr17_get_file_size(int file_id);                  /* @ 0aa7 */
word far       ovr17_rand_range(int max_val);                     /* @ 0b26 */
int  far       ovr17_dos_creat(char far *path);                   /* @ 0b38 */
int  far       ovr17_dos_open(char far *path);                    /* @ 0b70 */
void far       ovr17_preload_mem(char far *path, dword start_off, char use_ems, dword max_bytes); /* @ 0ba8 */
void far * far ovr17_load_res(DatEntry far *entry);               /* @ 0cf8 */
void far * far ovr17_load_res_copy(DatEntry far *entry);          /* @ 0e9b */
void far * far ovr17_get_frame(void far *entry_or_list, byte idx);/* @ 10ac */
void far       ovr17_recompute_min_seg(void);                     /* @ 1133 */
byte far       ovr17_evict_one(void);                             /* @ 1196 */
void far       ovr17_evict_all(void);                             /* @ 1254 */
byte far       ovr17_evict_for_size(dword size);                  /* @ 12dc */

/* OVR_32: Paragraph-aligned split-direction custom heap manager */
byte far       ovr32_check_ptr(void far *ptr);                    /* @ 0000 */
void far       ovr32_memcpy_huge(void far *dst, void far *src, dword len); /* @ 0039 */
void far       ovr32_init_heap(void);                             /* thunk 00 @ 00b1 */
word far       ovr32_next_block(word seg);                        /* @ 0121 */
void far       ovr32_fixup_next_prev(word seg);                   /* @ 01b9 */
void far * far ovr32_malloc(dword size);                          /* thunk 01 @ 01ed */
void far * far ovr32_realloc(void far *ptr, dword size);          /* thunk 03 @ 02a4 */
void far * far ovr32_malloc_high(dword size);                     /* thunk 02 @ 04ec */
void far       ovr32_dump_free(void);                             /* @ 05aa */
void far       ovr32_free(void far *ptr);                         /* thunk 05 @ 0600 */

/* OVR_18: Stronghold placement, building slots & nav/action prompts */
void far ovr18_draw_action_btn(void);                             /* thunk 06 @ 0000 */
void far ovr18_draw_msg_frame(void);                              /* thunk 07 @ 0027 */
void far ovr18_update_nav_nodes(void);                            /* thunk 00 @ 0051 */
void far ovr18_spawn_undead_minion(int sx, int sy, int tx, int ty, byte level, byte reg_idx, byte mode); /* thunk 08 @ 0251 */
void far ovr18_spawn_wave_unit(byte reg_idx, int tx, int ty, int mode); /* thunk 02 @ 0382 */
void far ovr18_place_stronghold(char mode);                       /* thunk 01 @ 05f2 */
word far ovr18_place_bldg(int x, int y, byte bldg_id, byte region_idx); /* thunk 04 @ 0bf4 */
byte far ovr18_tile_occupied(int x, int y);                       /* thunk 03 @ 1022 */
byte far ovr18_can_place_stronghold(void);                        /* thunk 05 @ 1092 */

/* OVR_19: Save / Load */
byte far ovr19_read_exact(int fd, void far *buf, word len);       /* thunk 04 @ 0000 */
void far ovr19_post_load_fixup(void);                             /* thunk 05 @ 0035 */
byte far ovr19_load_from_fd(int fd);                              /* thunk 06 @ 01da */
byte far ovr19_load_save(byte slot);                              /* thunk 00 @ 081e */
byte far ovr19_load_demo_world(void);                             /* thunk 03 @ 0863 */
byte far ovr19_write_exact(int fd, void far *buf, word len);      /* thunk 07 @ 08da */
byte far ovr19_auto_save(byte slot);                              /* thunk 01 @ 090f */
void far ovr19_delete_save(byte slot);                            /* thunk 02 @ 0f26 */

/* OVR_20: Asset packer, STRONG.DAT builder & runtime asset bootstrap */
void far            ovr20_remap_lbm_palette(LbmImage far *lbm);   /* @ 0000 */
void far            ovr20_dump_lru_lists(void);                   /* @ 010c */
LbmImage far * far  ovr20_load_sprite_lbm(int res_id);            /* @ 01f8 */
void far            ovr20_free_lbm(LbmImage far *lbm);            /* @ 024e */
void far            ovr20_copy_bldg_3x3(int src_row, int dst_row);/* @ 0276 */
void far            ovr20_copy_bldg_row(int src_row, int dst_row);/* @ 032c */
void far            ovr20_mirror_bldg_row(int row);               /* @ 03cd */
void far            ovr20_mirror_bldg_3x3(int row);               /* @ 04a7 */
void far            ovr20_write_large(int fd, void far *buf, dword len); /* @ 0721 */
void far            ovr20_read_large(int fd, void far *buf, dword len);  /* @ 077a */
AnimTable far * far ovr20_build_anim_table(AnimSpec far *specs, word count); /* @ 07d3 */
DatEntry far * far  ovr20_pack_raw(void far *buf, dword size);    /* @ 08ee */
DatEntry far * far  ovr20_pack_typed(void far *buf);              /* @ 09ce */
word far            ovr20_voc_sample_rate(byte sr_byte);          /* @ 0b75 */
void far            ovr20_load_sounds(char pack_mode);            /* @ 0b9c */
DatEntry far * far  ovr20_alloc_dat_entry(dword size);            /* @ 0eda */
DatEntry far * far  ovr20_write_dat_blob(void far *buf, dword size); /* @ 0f95 */
DatEntry far * far  ovr20_pack_file(char far *path, char pad_para);  /* @ 0fd0 */
void far            ovr20_unload_entry(DatEntry far *entry);      /* @ 010ea */
void far            ovr20_detach_entry(DatEntry far *entry);      /* @ 0112d */
void far            ovr20_init_gfx_assets(void);                  /* @ 01150 */
void far            ovr20_load_sound_drivers(char pack_mode);     /* @ 013d3 */
void far            ovr20_pack_bldg_pair(int lbm1_id, int lbm2_id, int base_row); /* @ 01820 */

/* OVR_37: Castle promotion, victory check, seasonal palette & repairs */
byte far            ovr37_all_enemies_defeated(void);             /* thunk 07 @ 0000 */
byte far            ovr37_promote_castle(byte is_growth);         /* thunk 01 @ 004d */
byte far            ovr37_on_enemy_defeated(byte region_idx);     /* thunk 00 @ 026a */
void far            ovr37_count_player_buildings(void);           /* thunk 04 @ 030a */
void far            ovr37_check_castle_growth(void);              /* thunk 08 @ 042b */
word far            ovr37_needed_buildings(void);                 /* thunk 02 @ 048f */
byte far            ovr37_needed_popularity(void);                /* thunk 05 @ 04e5 */
DatEntry far * far  ovr37_unpack_palette(void far *src, byte far *pal_out); /* thunk 03 @ 058d */
void far            ovr37_advance_season(void);                   /* thunk 09 @ 073e */
byte far            ovr37_tile_owned_by(int tile_idx, byte region_idx); /* thunk 10 @ 09b9 */
void far            ovr37_repair_buildings(byte season_4);        /* thunk 06 @ 0a5c */

/* OVR_44: STRONG.DAT sequential directory cursor & master asset manifest */
DatEntry far * far  ovr44_next_dat_entry(void);                   /* thunk 00 @ 0000 */
void far            ovr44_load_bldg_a(int base_row);              /* thunk 03 @ 009b */
void far            ovr44_load_bldg_ab(int base_row);             /* thunk 02 @ 01c5 */
void far            ovr44_init_dat(char pack_mode);               /* thunk 01 @ 02f7 */
void far            ovr44_init_lru_list(void);                    /* thunk 04 @ 733c */

/* OVR_46: Building sprite asset manifest (part 2) */
void far            ovr46_load_buildings(char pack_mode);         /* thunk 00 @ 0000 */

/* OVR_48: Help text, UI, terrain & audio asset manifest (part 3) */
void far            ovr48_load_help_texts(char pack_mode);        /* thunk 03 @ 0000 */
void far            ovr48_load_assets(char pack_mode);            /* thunk 00 @ 0086 */
void far            ovr48_pack_bldg_col1(int base_row, int lbm1, int lbm2); /* thunk 01 @ 3e84 */
void far            ovr48_load_bldg_col1(int base_row);           /* thunk 02 @ 43f1 */

/* OVR_21: Kingdom UI */
void far        ovr21_reset_kingdom_ui(void);                      /* thunk 09 @ 0000 */
void far        ovr21_enter_card_mode(void);                       /* thunk 08 @ 0081 */
void far        ovr21_clear_input_area(void);                      /* @ 0166 */
byte far        ovr21_roll_dice(int num, int sides);               /* thunk 11 @ 01a3 */
void far        ovr21_roll_lord_stats(void far *reg);              /* thunk 01 @ 01d4 */
char far * far  ovr21_ordinal_suffix(byte n);                      /* thunk 02 @ 023a */
byte far        ovr21_capped_lord_lvl(void far *reg);              /* @ 029d */
byte far        ovr21_lord_has_rank(void far *reg);                /* @ 02f1 */
char far        ovr21_lord_rank_letter(void far *reg);             /* @ 0340 */
char far * far  ovr21_get_lord_title(void far *reg);               /* thunk 05 @ 03a4 */
word far        ovr21_get_popularity(void);                        /* thunk 06 @ 044e */
void far        ovr21_draw_rjust(char far *str, int right_x);      /* @ 04c6 */
void far        ovr21_draw_rjust_col(char far *str, int right_x, byte color); /* @ 0519 */
void far        ovr21_draw_lord_sheet(void far *reg);              /* @ 056e */
int  far        ovr21_can_raise_stat(byte stat_idx, void far *reg); /* @ 0d7b */
int  far        ovr21_adjust_stats_ui(void far *reg);              /* @ 0dbe */
int  far        ovr21_pick_alignment_ui(void far *reg);            /* @ 1095 */
int  far        ovr21_pick_gender_ui(void far *reg);               /* @ 1146 */
signed char far ovr21_wisdom_save_mod(byte stat_val);              /* thunk 12 @ 118b */
void far        ovr21_roll_lord_hp(void far *reg);                 /* @ 11cb */
byte far        ovr21_class_to_unit_type(byte cls);                /* @ 125c */
void far * far  ovr21_create_lord(void);                           /* @ 1296 */
void far        ovr21_click_lord_row(byte reg_idx);                /* thunk 10 @ 17c7 */
void far        ovr21_overview(void);                              /* thunk 00 @ 1835 */
byte far        ovr21_find_player_region(void);                    /* thunk 04 @ 1b1d */
byte far        ovr21_find_next_leader(byte cur_reg);              /* @ 1b51 */
void far        ovr21_show_leader(byte reg_idx);                   /* thunk 03 @ 1bee */
char far * far  ovr21_fmt_commas(char far *buf, dword val);        /* thunk 07 @ 217a */
void far        ovr21_count_units_band(char reg_idx, byte min_lvl, byte max_lvl, int far *out_units, int far *out_pop); /* @ 22b3 */
int  far        ovr21_count_bldg_group(char reg_idx, byte grp, int far *l1, int far *l2, int far *l3, int far *btot, int far *bl1, int far *bl2, int far *bl3); /* @ 23fc */
void far        ovr21_show_property(byte reg_idx);                 /* @ 26f6 */
void far        ovr21_highlight_property(char reg_idx, int grp);   /* @ 2bc4 */
void far        ovr21_show_census(byte reg_idx);                   /* @ 2d79 */
void far        ovr21_highlight_census(char reg_idx, int band, char far *label); /* @ 330c */

/* OVR_22: Tile/map visibility updates, economy & seasonal tick */
char far * far ovr22_get_region_class_name(byte reg_idx);         /* thunk 06 @ 0119 */
int  far ovr22_calc_bldg_food(byte bldg_id, byte reg_idx, int x, int y); /* thunk 11 @ 0234 */
int  far ovr22_calc_bldg_income(byte bldg_id, byte reg_idx, int x, int y); /* thunk 12 @ 0411 */
void far ovr22_init_region_ai(byte reg_idx);                      /* thunk 03 @ 056e */
signed char far ovr22_wrap_mod6(signed char val);                 /* thunk 04 @ 197d */
void far ovr22_economy_tick(void);                                /* thunk 02 @ 1d7d */
void far ovr22_expand_border(byte reg_idx, byte far *flag_ptr);   /* thunk 05 @ 4975 */
void far ovr22_season_tick(void);                                 /* thunk 00 @ 4dd9 */
byte far ovr22_reveal_tile(byte x, byte y);                       /* thunk 01 @ 503d */

/* OVR_23: Construction queue, 3D scaffolding, walls, bridges & flooding */
void far ovr23_refresh_build_sprites(void);                       /* thunk 01 @ 0000 */
byte far ovr23_advance_build_at(int x, int y, byte side);         /* thunk 12 @ 0487 */
byte far ovr23_tile_in_view(int x, int y);                        /* thunk 04 @ 05db */
void far ovr23_draw_3d_overlays(RectSeg far *clip);               /* thunk 00 @ 0863 */
byte far ovr23_edge_steep(int x, int y, byte dir);                /* thunk 08 @ 0af5 */
void far ovr23_update_wall_tile(int x, int y);                    /* thunk 07 @ 0f39 */
void far ovr23_finish_build(int x, int y, byte bldg_id, byte reg_idx); /* thunk 10 @ 1005 */
void far ovr23_cancel_build(int queue_idx);                       /* thunk 03 @ 1803 */
void far ovr23_start_build(byte bldg_id, int x, int y, void far *a, byte reg_idx, char flag); /* thunk 06 @ 184e */
void far ovr23_queue_build(byte bldg_id, int x, int y, void far *a, byte reg_idx); /* thunk 02 @ 1e87 */
int  far ovr23_find_build_at(int x, int y);                       /* thunk 05 @ 2937 */
void far ovr23_update_build_state(void);                          /* thunk 09 @ 2b82 */
byte far ovr23_check_build_special(int x, int y, byte bldg_id, byte reg_idx); /* thunk 11 @ 2b9e */
int  far ovr23_tile_region_owner(int x, int y);                   /* thunk 13 @ 2da3 */
int  far ovr23_wrap_map_x(int x, int y);                          /* thunk 14 @ 2e2b */

/* OVR_24: Off-screen battle resolver, stronghold capture, rusting & disease */
int  far ovr24_tile_to_map_x(int x);                              /* thunk 07 @ 0000 */
void far ovr24_reset_world_sim(void);                             /* thunk 00 @ 000e */
signed char far ovr24_unit_combat_rating(int unit_idx);           /* thunk 08 @ 0196 */
void far ovr24_resolve_tile_battle(word first_idx);               /* thunk 09 @ 026e */
void far ovr24_tick_battles(byte far *dirty_out);                 /* thunk 01 @ 0d5a */
byte far ovr24_stronghold_vulnerable(byte reg_idx);               /* thunk 10 @ 1007 */
void far ovr24_tick_events(void);                                 /* thunk 02 @ 112e */
void far ovr24_try_rust_weapon(int unit_idx);                     /* thunk 05 @ 181d */
void far ovr24_on_stronghold_fallen(byte reg_idx);                /* thunk 06 @ 190b */
void far ovr24_tick_unit_disease(int unit_idx);                   /* thunk 04 @ 1bff */
byte far ovr24_has_defenders_in_view(int x, int y, byte side);    /* thunk 03 @ 1eeb */

/* OVR_25: AI strategic commander, raid dispatch, dispersion & war declarations */
int  far ovr25_find_raid_unit(byte reg_idx, int hx, int hy, int tx, int ty); /* thunk 07 @ 0000 */
int  far ovr25_dispatch_raid(byte reg_idx, byte count, int tx, int ty, int hx, int hy); /* thunk 08 @ 00ff */
byte far ovr25_find_nearest_unit(word far *out_idx, byte allow_busy, byte reg_idx, int tx, int ty); /* thunk 09 @ 028d */
void far ovr25_dispatch_units(byte reg_idx, byte count, int tx, int ty, byte mark_busy); /* thunk 10 @ 038d */
void far ovr25_add_waypoint(byte reg_idx, byte kind, int x, int y); /* thunk 00 @ 0530 */
byte far ovr25_find_passable_near(int far *x, int far *y);        /* thunk 11 @ 0722 */
void far ovr25_clear_busy_flags(byte reg_idx);                    /* thunk 12 @ 080f */
void far ovr25_ai_strategic_tick(void);                           /* thunk 01 @ 085d */
byte far ovr25_tile_has_bldg(int x, int y);                       /* thunk 13 @ 112d */
int  far ovr25_count_tile_units(int x, int y, char is_enemy, byte far *has_home); /* thunk 14 @ 11cb */
void far ovr25_disperse_crowds(void);                             /* thunk 06 @ 12de */
void far ovr25_on_unit_casualty(byte reg_idx);                    /* thunk 02 @ 173b */
int  far ovr25_monster_power(byte unit_type);                     /* thunk 04 @ 18cc */
void far ovr25_check_war_trigger(byte reg_idx);                   /* thunk 05 @ 1929 */
void far ovr25_tick_war_timer(int reg_idx);                       /* thunk 03 @ 1b48 */

/* OVR_26: BFS pathfinding & wall/bridge breaching */
void far ovr26_flood_fill(int start_x, int start_y, byte flags);  /* thunk 02 @ 0000 */
byte far ovr26_find_path(int unit_idx);                           /* thunk 00 @ 031f */
byte far ovr26_try_breach_wall(int unit_idx, void far *a, void far *b); /* thunk 01 @ 06f0 */

/* OVR_27: Spell casting, lightning/beam FX, saving throws & level drain */
void far ovr27_draw_lightning(int x1, int y1, int x2, int y2, RectSeg far *clip, byte phase); /* thunk 12 @ 0000 */
void far ovr27_draw_web_beam(int x1, int y1, int x2, int y2, RectSeg far *clip, byte phase); /* thunk 13 @ 01ac */
byte far ovr27_can_cast_at(void far *caster, int target_idx);     /* thunk 03 @ 0404 */
byte far ovr27_roll_cast_stat(void far *ent, byte stat_idx);      /* thunk 05 @ 04cd */
byte far ovr27_spell_valid(void far *caster, SpellDef far *sp, int target_idx); /* thunk 14 @ 052d */
byte far ovr27_level_cast_check(byte level, byte min_lvl);        /* thunk 15 @ 079d */
byte far ovr27_should_cast_spell(void far *caster, int target_idx); /* thunk 04 @ 07d0 */
byte far ovr27_pick_spell(void far *caster);                      /* thunk 16 @ 0960 */
byte far ovr27_begin_spell_cast(int caster_idx);                  /* thunk 00 @ 0a05 */
void far ovr27_step_spell_beam(int caster_idx, RectSeg far *clip);/* thunk 01 @ 0cc2 */
byte far ovr27_save_vs_spell_half(void far *ent);                 /* thunk 17 @ 0fd2 */
byte far ovr27_save_vs_breath(void far *ent);                     /* thunk 09 @ 105e */
void far ovr27_resolve_spell_hit(void far *atk, int def_idx);     /* thunk 02 @ 10ea */
void far * far ovr27_find_mass_target(void far *caster, byte spell_idx, byte max_hd, int far *cursor); /* thunk 11 @ 1beb */
byte far ovr27_saving_throw(void far *ent, int save_type);        /* thunk 06 @ 1c94 */
byte far ovr27_unit_saving_throw(void far *unit, byte save_type); /* thunk 07 @ 1d8e */
byte far ovr27_drain_unit_levels(void far *unit, byte levels);    /* thunk 10 @ 1eb7 */
byte far ovr27_drain_levels(void far *atk, void far *def, int levels); /* thunk 08 @ 1fe1 */

/* OVR_31: DOS setup wizard, game.cfg I/O & conventional memory check */
int  far ovr31_dos_creat(char far *path);                         /* @ 0000 */
int  far ovr31_dos_open(char far *path);                          /* @ 003b */
byte far ovr31_file_exists(char far *path);                       /* @ 0077 */
byte far ovr31_write_cfg(char dig_ch, char midi_ch, char irq_ch); /* @ 009f */
char far ovr31_read_cfg_char(int fd);                             /* thunk 01 @ 01cc */
byte far ovr31_valid_path_char(char far *buf, char ch);           /* @ 021e */
void far ovr31_read_path_line(char far *buf);                     /* @ 029f */
byte far ovr31_find_or_prompt_cfg(void);                          /* @ 0345 */
void far ovr31_detect_env(void);                                  /* thunk 00 @ 046a */
void far ovr31_check_memory(void);                                /* thunk 02 @ 0a81 */

/* OVR_28: Menu / Pause / Controls */
void far ovr28_step_time(int steps);                              /* thunk 08 @ 0000 */
void far ovr28_clear_menu_bar(void);                              /* thunk 09 @ 0048 */
void far ovr28_update_pause_btn(void);                            /* thunk 10 @ 007e */
void far ovr28_toggle_view_btn(void);                             /* thunk 05 @ 0176 */
void far ovr28_draw_view_btn(void);                               /* thunk 04 @ 01af */
void far ovr28_redraw_world(void);                                /* thunk 11 @ 0251 */
void far ovr28_toggle_pause(void);                                /* thunk 03 @ 03d3 */
void far ovr28_draw_gold_box(byte reg_idx);                       /* thunk 07 @ 0634 */
void far ovr28_flash_button(int x, int y, char far *label);       /* thunk 02 @ 0813 */
void far ovr28_draw_menu_sparkle(void);                           /* thunk 12 @ 0aef */
byte far ovr28_hit_test_menu(char far * far *items, int count);   /* thunk 13 @ 0c76 */
byte far ovr28_run_menu(char far * far *items, int count, char far *prompt, byte flags); /* thunk 00 @ 0f29 */
byte far ovr28_run_paged_menu(char far * far *items, int count, char far *prompt, byte far *page_ptr); /* thunk 06 @ 1398 */
byte far ovr28_run_paged_menu_0(char far * far *items, int count, char far *prompt); /* thunk 01 @ 1527 */

/* OVR_29: Animation frame helper */
void far ovr29_init(void);
void far ovr29_draw(int slot, byte anim_type, int x, int y, RectSeg far *clip);

/* OVR_30: Enemy wave spawner & lord creation */
word far ovr30_wave2_unit_count(void);                            /* thunk 06 @ 0000 */
void far ovr30_spawn_enemy_wave(byte flags);                      /* thunk 00 @ 004e */
byte far ovr30_pick_monster_type(byte tier);                      /* thunk 05 @ 025d */
byte far ovr30_get_enemy_slot(byte monster_id);                   /* thunk 01 @ 031d */
byte far ovr30_init_enemy_region(byte monster_id, int x, int y);  /* thunk 03 @ 0339 */
byte far ovr30_create_lord(byte unit_id, int count, char mode, byte scatter_pct); /* thunk 02 @ 05a5 */
void far ovr30_debug_spawn(int x, int y);                         /* thunk 04 @ 0a5e */

/* OVR_33: Unit info / character sheet card & interactive inspection */
char far        ovr33_rank_letter(void far *ent);                 /* thunk 10 @ 0000 */
byte far        ovr33_capped_level(void far *ent);                /* thunk 11 @ 0088 */
void far        ovr33_draw_card_bg(void);                         /* thunk 04 @ 00f8 */
byte far        ovr33_has_rank_letter(void far *ent);             /* thunk 12 @ 013d */
void far        ovr33_draw_portrait(void far *unit_def, byte slot, byte far *pal_out); /* thunk 07 @ 01a4 */
char far * far  ovr33_pick_csv_item(byte idx, char far *dst, char far *csv); /* thunk 13 @ 02db */
char far * far  ovr33_format_weapon(char far *dst, byte unit_id, signed char bonus, byte weapon_idx, void far *ent); /* thunk 14 @ 0367 */
char far * far  ovr33_format_armor(char far *dst, byte unit_id, signed char base_ac, signed char ac_bonus); /* thunk 15 @ 0411 */
signed char far ovr33_calc_ac(void far *unit);                    /* thunk 08 @ 05d3 */
char far * far  ovr33_fmt_xp(char far *dst, long val);            /* thunk 16 @ 065c */
void far        ovr33_draw_unit_card(void far *card, byte far *pal); /* thunk 01 @ 06cd */
char far * far  ovr33_format_ready_status(byte ent_idx, char far *dst); /* thunk 17 @ 12b7 */
void far        ovr33_clear_region_ready(signed char reg_idx);    /* thunk 18 @ 1353 */
void far        ovr33_toggle_ready(byte ent_idx);                 /* thunk 19 @ 13a1 */
byte far        ovr33_is_home(int unit_idx);                      /* thunk 09 @ 1572 */
void far        ovr33_set_home(byte ent_idx);                     /* thunk 20 @ 16a2 */
void far        ovr33_clear_home(byte ent_idx);                   /* thunk 21 @ 1837 */
byte far        ovr33_next_entity(byte ent_idx);                  /* thunk 22 @ 1997 */
byte far        ovr33_prev_entity(byte ent_idx);                  /* thunk 23 @ 1a19 */
void far        ovr33_split_entity(byte ent_idx);                 /* thunk 24 @ 1a9b */
void far        ovr33_open_card_view(int ent_idx);                /* thunk 05 @ 1abe */
void far        ovr33_inspect_entity(byte ent_idx);               /* thunk 02 @ 1c9f */
byte far        ovr33_click_entity(int x, int y);                 /* thunk 00 @ 22fd */
void far        ovr33_close_card(void);                           /* thunk 06 @ 232d */
void far        ovr33_card_msg(char far *msg);                    /* thunk 03 @ 24c2 */

/* OVR_34: Visibility grid & region unit command mode */
int  far ovr34_bldg_sight_radius(int tile_def_idx);               /* thunk 02 @ 0000 */
void far ovr34_clear_command_mode(void);                          /* thunk 00 @ 00d8 */
byte far ovr34_handle_region_key(int far *x, int far *y, byte far *action); /* thunk 05 @ 03bd */
void far ovr34_command_region(byte party);                        /* thunk 01 @ 0689 */
void far ovr34_set_tile_stance(byte party, int x, int y);         /* thunk 04 @ 10d5 */
void far ovr34_apply_unit_cmd(char cmd, int unit_idx, char far *dirty_parties); /* thunk 03 @ 12ce */

/* OVR_38: Victory modal transition */
/* OVR_35: Building type selector & category lookup */
byte far ovr35_region_class(byte reg_idx);                        /* thunk 03 @ 0000 */
byte far ovr35_can_build_type(byte bldg_id, byte reg_idx);        /* thunk 04 @ 003d */
void far ovr35_sort_build_menu(int far *ids, char far * far *labels, int count, byte reg_idx); /* thunk 05 @ 01b0 */
byte far ovr35_check_bldg_owner(byte group_id, byte reg_idx);     /* thunk 06 @ 0393 */
void far ovr35_select_bldg_menu(byte reg_idx);                    /* thunk 00 @ 03dd */
byte far ovr35_group_first_bldg(byte group_id);                   /* thunk 01 @ 05ac */
byte far ovr35_group_rand_bldg(byte group_id);                    /* thunk 02 @ 05c3 */

/* OVR_36: Region morale calculation */
byte far ovr36_calc_region_morale(byte reg_idx);                  /* thunk 00 @ 0000 */

/* OVR_38: Great Achievements / High Scores */
void far ovr38_load_highscores(char far * far *list);             /* thunk 02 @ 0000 */
void far ovr38_save_highscores(char far * far *list);             /* thunk 03 @ 008a */
void far ovr38_free_highscores(char far * far *list);             /* thunk 04 @ 00fd */
void far ovr38_leave_victory(void);                               /* thunk 01 @ 0148 */
byte far ovr38_compare_score(byte far *a, byte far *b);           /* thunk 05 @ 0339 */
void far ovr38_enter_victory(void);                               /* thunk 00 @ 03fc */

/* OVR_39: Citizen / neighborhood advisor speech */
char far * far ovr39_load_help_text(byte idx);                    /* thunk 01 @ 0000 */
char far * far ovr39_lord_title(void);                            /* thunk 02 @ 00d1 */
word far       ovr39_find_tile_bldg(int x, int y);                /* thunk 03 @ 0111 */
void far       ovr39_draw_banner_crest(byte reg_idx);             /* thunk 00 @ 0180 */

/* OVR_40: Palette fades & parallax cutscene/promotion banner */
void far ovr40_draw_banner_line(char far *text, char far *short_text, byte line, byte color); /* thunk 05 @ 0000 */
void far ovr40_fade_out(byte far *pal);                           /* thunk 02 @ 011e */
void far ovr40_fade_in(byte far *pal);                            /* thunk 01 @ 01ac */
byte far * far ovr40_load_scene_pal(byte scene);                  /* thunk 06 @ 023a */
void far ovr40_fade_game(int dir);                                /* thunk 03 @ 0317 */
void far ovr40_draw_parallax(byte scene, int scroll_x, RectSeg far *rect); /* thunk 07 @ 0373 */
void far ovr40_flush_input(void);                                 /* thunk 04 @ 047f */
byte far ovr40_show_promotion(int scene, char far *lord_name, char far *title, byte mode); /* thunk 00 @ 04c6 */

/* OVR_41: Combat resolution, XP/leveling, map scroll, view toggle & HUD refresh */
char far * far ovr41_plural_s(int count);                         /* thunk 05 @ 0000 */
char far * far ovr41_plural_s_alt(int count);                     /* thunk 06 @ 0017 */
void far ovr41_level_up_unit(void far *unit);                     /* thunk 04 @ 002e */
void far ovr41_award_kill_xp(void far *victim, byte count, void far *killer); /* thunk 07 @ 016b */
void far ovr41_dec_unit_count(void far *ent);                     /* thunk 08 @ 01e7 */
void far ovr41_dec_if_active(void far *ent);                      /* thunk 33 @ 0229 */
void far ovr41_inc_unit_count(void far *ent);                     /* thunk 35 @ 0246 */
void far ovr41_remove_entity(int ent_idx, int flag);              /* thunk 09 @ 0256 */
char far * far ovr41_party_class_name(byte party, int singular);  /* thunk 10 @ 0422 */
char far * far ovr41_is_or_are(int count);                        /* thunk 11 @ 04a9 */
void far ovr41_update_party_ui(byte party);                       /* thunk 12 @ 04c0 */
void far ovr41_debug_draw_grids(void);                            /* thunk 13 @ 05ad */
byte far ovr41_kill_entity(void far *killer, void far *victim);   /* thunk 14 @ 063f */
void far ovr41_debug_win(void);                                   /* thunk 00 @ 076f */
void far ovr41_blast_spore_aoe(int ent_idx);                      /* thunk 01 @ 0807 */
void far ovr41_position_lunge(int ent_idx);                       /* thunk 02 @ 08c2 */
byte far ovr41_turn_undead_target(byte undead_hd, byte cleric_lv);/* thunk 29 @ 0a45 */
byte far ovr41_turn_undead_roll(byte undead_hd, byte cleric_lv);  /* thunk 30 @ 0aa7 */
byte far ovr41_turn_undead_destroys(byte undead_hd, byte cleric_lv); /* thunk 31 @ 0b0a */
byte far ovr41_try_turn_undead(void far *ent);                    /* thunk 15 @ 0b39 */
void far ovr41_debug_add_gold(int mult);                          /* thunk 23 @ 0fc1 */
void far ovr41_debug_spawn_all(void);                             /* thunk 16 @ 108a */
void far ovr41_draw_sky(int flag);                                /* thunk 17 @ 11d2 */
void far ovr41_refresh_panels(void);                              /* thunk 18 @ 1520 */
void far ovr41_scroll_map(int dir, int fast);                     /* thunk 19 @ 15a0 */
void far ovr41_toggle_view(void);                                 /* thunk 20 @ 1847 */
void far ovr41_redraw_all(void);                                  /* thunk 21 @ 18c6 */
void far ovr41_refresh_hud(void);                                 /* thunk 22 @ 199c */
void far ovr41_init_nav_graph(void);                              /* thunk 24 @ 1a4c */
void far ovr41_disable_nav_node(int node);                        /* thunk 25 @ 1aa1 */
void far ovr41_redraw_party_slider(int party);                    /* thunk 03 @ 1be0 */
byte far ovr41_apply_damage(void far *atk, void far *def, int dmg); /* thunk 26 @ 1c74 */
void far ovr41_cast_cure_spell(void far *caster, int target_idx); /* thunk 36 @ 2084 */
void far ovr41_resolve_attack(void far *atk, int target_idx);     /* thunk 28 @ 22cb */
void far ovr41_finish_attack(void far *atk, int target_idx);      /* thunk 27 @ 297d */
void far ovr41_debug_reveal_map(void);                            /* thunk 32 @ 29a0 */
dword far ovr41_get_monster_xp(void far *unit);                   /* thunk 34 @ 29ea */

/* OVR_42: Title screen / Demo / Intro showcase */
byte far ovr42_wait_abort(dword ticks);                           /* thunk 04 @ 0000 */
byte far ovr42_demo_wait(byte ticks);                             /* thunk 05 @ 009b */
void far ovr42_end_demo(char mode, byte far *pal);                /* thunk 06 @ 0190 */
void far ovr42_reset_demo_units(void);                            /* thunk 07 @ 02ab */
void far ovr42_show_unit_card(byte unit_id, byte reg_idx, byte is_female, byte far *pal, byte level); /* thunk 08 @ 033e */
void far ovr42_populate_demo_city(byte reg_idx);                  /* thunk 09 @ 04f2 */
void far ovr42_grow_demo_city(void);                              /* thunk 10 @ 0643 */
void far ovr42_remap_intro_pal(byte far *pal);                    /* thunk 11 @ 0736 */
void far ovr42_draw_subtitle(char far *text, byte line);          /* thunk 02 @ 078f */
void far ovr42_draw_subtitle_alt(char far *text, byte line);      /* thunk 01 @ 0850 */
byte far ovr42_title_screen(void);                                /* thunk 00 @ 08df */
void far ovr42_position_demo_entities(void);                      /* thunk 03 @ 1f25 */

/* OVR_43: FLI video player */
void far ovr43_decode_frame(void far *frame_hdr, byte far *chunk_ptr, byte far *pal_out); /* @ 0000 */
void far ovr43_read_frame(byte far *pal_out, int file_id, byte far *buf);                 /* @ 013a */
byte far ovr43_play_stream(int file_id, byte far *pal_out, byte delay_ticks);             /* @ 01a9 */
byte far ovr43_play_fli(DatEntry far *entry, byte far *pal, int delay_ticks);             /* thunk 00 @ 0322 */
byte far ovr43_play_intro_anim(int res_id, byte far *pal);                                /* thunk 01 @ 035f */

/* OVR_45: Building placement menus, region gold/funds, terrain queries & text fit */
byte far       ovr45_elev_blocked(int x, int y);                  /* thunk 06 @ 0000 */
byte far       ovr45_get_tile_bldg(int x, int y);                 /* thunk 01 @ 0121 */
word far       ovr45_get_tile_obj(int x, int y);                  /* thunk 00 @ 0179 */
int  far       ovr45_next_party_on_tile(int min_reg, int xm, int y, word far *out_unit); /* thunk 07 @ 01bb */
byte far       ovr45_find_builder_party(int x, int y, word far *out_unit, byte far *multi, char pref_reg); /* thunk 08 @ 02c1 */
byte far       ovr45_choose_build_party(int x, int y, word far *unit_ptr); /* thunk 09 @ 04d8 */
byte far       ovr45_tile_is_water_or_bridge(int x, int y);       /* thunk 10 @ 0683 */
byte far       ovr45_tile_is_deep_water(int x, int y);            /* thunk 11 @ 0708 */
byte far       ovr45_tile_has_any_water(int x, int y);            /* thunk 28 @ 0742 */
byte far       ovr45_check_bridge_placement(byte bldg_id, int x, int y); /* thunk 12 @ 0778 */
dword far      ovr45_get_region_fund(byte reg_idx);               /* thunk 04 @ 0904 */
int  far       ovr45_get_fund_pct(byte reg_idx);                  /* thunk 13 @ 0976 */
long far       ovr45_get_avail_gold(byte reg_idx);                /* thunk 03 @ 09c1 */
void far       ovr45_spend_gold(byte reg_idx, dword amount);      /* thunk 14 @ 0a02 */
byte far       ovr45_is_clear_land(int x, int y);                 /* thunk 15 @ 0aea */
byte far       ovr45_next_outpost_rank(void);                     /* thunk 16 @ 0bc1 */
byte far       ovr45_arena_exists(byte bldg_id);                  /* thunk 29 @ 0c36 */
void far       ovr45_build_menu(int x, int y, word unit_idx, char class_mask, byte multi); /* thunk 17 @ 0d61 */
byte far       ovr45_roll_excavate(int unit_idx);                 /* thunk 18 @ 16b2 */
void far       ovr45_excavate_menu(byte multi, byte bldg_id, int unit_idx, int x, byte far *flag_ptr); /* thunk 19 @ 1754 */
byte far       ovr45_is_plural_people(int count);                 /* thunk 20 @ 1ba2 */
void far       ovr45_forest_menu(byte multi, byte bldg_id, int unit_idx, int x, byte far *flag_ptr); /* thunk 21 @ 1bb3 */
byte far       ovr45_find_bldg_origin(int far *x_ptr);            /* thunk 22 @ 20e8 */
byte far       ovr45_tile_water_class(int x, int y);              /* thunk 23 @ 215a */
byte far       ovr45_scale_eighth(byte a, byte b);                /* thunk 24 @ 21d3 */
byte far       ovr45_click_viewport(int x, int y);                /* thunk 02 @ 21f1 */
byte far       ovr45_is_player_region(byte reg_idx);              /* thunk 25 @ 2226 */
char far * far ovr45_income_label(int val);                       /* thunk 26 @ 2257 */
char far * far ovr45_fit_text(char far *dst, char far *src, void far *font, int max_w, int mode); /* thunk 05 @ 226e */
byte far       ovr45_wall_water_blocked(byte mode, int x, int y); /* thunk 27 @ 234a */

/* OVR_47: Inspector tabs (F5..F8) */
void far ovr47_debug_info(void);                                  /* thunk 01 @ 0000 */
void far ovr47_open_tab(int tab);                                 /* thunk 00 @ 004b */
int  far ovr47_arena_bonus_pct(void);                             /* thunk 05 @ 0b40 */
void far ovr47_inspect_bldg(byte slot, byte far *dirty_ptr, int unit_idx, int map_x, int map_y, byte multi); /* thunk 02 @ 0b9c */
void far ovr47_loot_stronghold(byte fallen_reg, int unit_idx);    /* thunk 03 @ 2b4c */
byte far ovr47_bldg_needs_guard(int tile_idx);                    /* thunk 04 @ 2e8e */

/* OVR_49: Entity AI, collision grid, animation selection & battle renderer */
byte far ovr49_ent_collides(void far *ent);                       /* thunk 02 @ 06dc */
byte far ovr49_col_blocked(int col);                              /* thunk 03 @ 0849 */
void far ovr49_mark_ent_grid(byte ent_id, void far *ent);         /* thunk 00 @ 1753 */
byte far ovr49_update_ent_screen(void far *ent);                  /* thunk 01 @ 18c4 */
void far ovr49_render_entities(void);                             /* thunk 05 @ 1e09 */

/* OVR_50: In-game help / manual viewer */
void far ovr50_print_help(char *text);
void far ovr50_show_page(byte page);
void far ovr50_help_menu(void);

#endif /* STRONGHOLD_H */
