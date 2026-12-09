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
void far * far ovr00_norm_ptr(void far *ptr);                     /* thunk 01 @ 0000 */
void far ovr00_set_video_mode(int mode);                          /* thunk 03 @ 0016 */
void far ovr00_wait_key(void);                                    /* thunk 11 @ 0030 */
int  far ovr00_kbhit(void);                                       /* thunk 12 @ 0039 */
word far ovr00_mouse_buttons(void);                               /* thunk 00 @ 004a */
void far ovr00_vga_blit_rect(int x1, int y1, int x2, int y2, word src_seg, word dst_seg); /* thunk 07 @ 005d */
void far ovr00_mouse_shutdown(void);                              /* thunk 04 @ 017a */
void far ovr00_set_palette(byte far *pal);                        /* thunk 51 @ 01df */
int  far ovr00_fn_0203(byte far *rle_src, byte far *row_buf, int width); /* thunk 55: rle_decode_row */
int  far ovr00_fn_0241(byte far *rle_src, byte far *vga_dst, int width); /* thunk 54: rle_blit_row */
void far ovr00_replace_color(byte far *pixels, byte old_c, byte new_c); /* thunk 47 @ 0292 */
void far ovr00_fn_02b5(byte far *vga_dst, byte far *row_buf, int skip, int src_w, int max_w, word mask); /* thunk 57: blit_scaled_row */
int  far ovr00_fn_032d(byte far *src, byte far *dst, int width);  /* thunk 49: rle_encode_row */
int  far ovr00_fn_03b6(byte far *rle_src, byte far *row_buf, int width); /* thunk 53: rle_decode_row_flip */
int  far ovr00_fn_03fc(byte far *rle_src, byte far *vga_dst, int width); /* thunk 48: rle_blit_row_flip */
void far ovr00_fn_044e(byte far *row_buf, int width, int color, int thresh, byte far *noise, int seed); /* thunk 56: dither_row */
void far ovr00_fill_rect(int x1, int y1, int x2, int y2, int color, word dst_seg); /* thunk 42 @ 05e5 */
void far ovr00_sound_shutdown(void);                              /* thunk 38 @ 07aa */

/* OVR_01: Main input / viewport / party panel */
void far ovr01_tick_anim(void);                                   /* thunk 00 @ 046b */
byte far ovr01_check_input(void);                                 /* thunk 04 @ 1d7c */
void far ovr01_set_priority(int level, word vga_seg);             /* thunk 07 @ 0098 */
void far ovr01_wait_debug_key(void);                              /* thunk 18 @ 0adf */
int  far ovr01_poll_event(void);                                  /* thunk 10 @ 0d35 */
void far ovr01_handle_click(void);                                /* thunk 11 @ 17b3 */
void far ovr01_redraw_panel(void);                                /* thunk 12 @ 130a */
void far ovr01_redraw_view(void);                                 /* thunk 13 @ 025a */
void far ovr01_set_stance(int a, int b);                          /* thunk 20 @ 10c7 */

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

/* OVR_07: Geometry & line helpers */
void far ovr07_draw_line(int x1, int y1, int x2, int y2, byte color, RectSeg far *clip); /* thunk 02 @ 0466 */
int  far ovr07_sign(int val);                                     /* thunk 03 @ 0026 */

/* OVR_08: Cursor hide/show / rect helpers */
void far ovr08_hide_cursor(RectSeg far *rect);                    /* thunk 00 @ 0000 */
void far ovr08_show_cursor(RectSeg far *rect);                    /* thunk 01 @ 0256 */
void far ovr08_flush_cursor(void);                                /* thunk 07 @ 0225 */

/* OVR_09: Startup / Config / Cleanup */
void far ovr09_init(void);                                        /* thunk 01 @ 0579 */
void far ovr09_cleanup(char far *path);                           /* thunk 05 @ 016c */

/* OVR_10: Map/screen sync */
void far ovr10_copy_rect(RectSeg far *rect);                      /* thunk 06 @ 0313 */

/* OVR_11: MIDI / Sound */
void far ovr11_play_music(int track, int loop_flag);              /* thunk 00 @ 0633 */
byte far ovr11_purge_sound(int force);                            /* thunk 05 @ 026f */
byte far ovr11_sound_playing(void);                               /* thunk 07 @ 037e */

/* OVR_14: Main menu, unit focus & timer diff */
void  far ovr14_main_menu(void);                                  /* thunk 00 @ 0685 */
dword far ovr14_elapsed_ticks(dword start_tick);                  /* thunk 04 @ 082f */
void  far ovr14_focus_party(byte party, int flag);                /* thunk 05 @ 18fe */

/* OVR_15: Combat checks */
byte far ovr15_battle_active(void);                               /* thunk 11 @ 288b */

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
char far * far ovr17_vsprintf_ret(char far *dst, char far *fmt, void far *ap); /* @ 09df */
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

/* OVR_32: Debug / custom heap manager */
void far * far ovr32_malloc(dword size);                          /* thunk 01 @ 01ed */
void far * far ovr32_malloc_high(dword size);                     /* thunk 02 @ 04ec */
void far * far ovr32_realloc(void far *ptr, dword size);          /* thunk 03 @ 02a4 */
void far       ovr32_free(void far *ptr);                         /* thunk 05 @ 0600 */

/* OVR_19: Save / Load */
void far ovr19_load_save(int slot);                               /* thunk 00 @ 081e */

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

/* OVR_37: Palette & stat helpers */
DatEntry far * far  ovr37_unpack_palette(void far *src, byte far *pal_out); /* thunk 03 @ 058d */

/* OVR_44: STRONG.DAT sequential directory cursor */
DatEntry far * far  ovr44_next_dat_entry(void);                   /* thunk 00 @ 0000 */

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
void far ovr29_draw(int slot, byte anim_type, int x, int y, RectSeg far *clip);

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
