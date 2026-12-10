#ifndef STRONG_GFX_H
#define STRONG_GFX_H

/*
 * Graphics, rendering, font, cursor, sprite, cutscene & FLI video prototypes.
 */

#include "types.h"
#include "plat_video.h"
#include "game_types.h"

/* PRNG (src/rng.c) */
void rng_seed(u32 seed);
u8   rng_next_byte(void);

/* Primitives, blitters, byte swaps, and slope shaders (src/gfx_prim.c) */
void ovr00_vga_blit_rect(i16 x1, i16 y1, i16 x2, i16 y2, const u8 *src_fb, u8 *dst_fb);
void ovr00_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb);
void ovr00_hline_clip(i16 x1, i16 x2, i16 y, u16 color, const RectBuf *clip);
void ovr00_draw_line_raw(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb);
void ovr00_fill_tri_fast(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u8 color, u8 *dst_fb);
void ovr00_planar_to_chunky(const u8 *src, u8 *dst, u16 count, u8 nplanes, u16 row_bytes);
u16  ovr00_bswap16(u16 val);
u32  ovr00_bswap32(u32 val);
u8   ovr00_fn_0107(u8 e1, u8 e2, u8 e3);
u8   ovr00_fn_014b(u8 e1, u8 e2, u8 e3);
void blit_transparent_row(u8 *dst, const u8 *src, u16 count);
void ovr00_fn_05a9(i16 x1, i16 x2, i16 y, u8 color, u8 *dst_fb);

/* RLE sprites, dither, map tile markers, map flags, palette range (src/gfx_rle.c) */
i16  ovr00_fn_0203(const u8 *rle, u8 *row_buf, i16 width);
i16  ovr00_fn_0241(const u8 *rle, u8 *dst, i16 width);
void ovr00_replace_color(u8 *fb, u8 from_col, u8 to_col);
void ovr00_fn_02b5(u8 *dst, const u8 *row, i16 skip, i16 w, i16 draw_w, u16 scale_mask);
i16  ovr00_fn_02fe(const u8 *src, u16 max1, u16 max2);
i16  ovr00_fn_032d(const u8 *src, u8 *rle_dst, i16 width);
i16  ovr00_fn_03b6(const u8 *rle, u8 *row_buf, i16 width);
i16  ovr00_fn_03fc(const u8 *rle, u8 *dst, i16 width);
void ovr00_fn_044e(u8 *row_buf, i16 width, i16 color, i16 thresh, const u8 *noise, i16 seed);
void ovr00_fn_0652(i16 x, u8 y, u8 c1, u8 c2, u8 *dst_fb);
void ovr00_fn_0687(i16 x, u8 y, u8 c1, u8 c2, u8 *dst_fb);
void ovr00_fn_0a24(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask);
void ovr00_fn_0a67(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask);
void ovr00_fn_01bf(const u8 *pal, i16 start, i16 count);

/* FLI video decoders (src/gfx_fli.c) */
void ovr00_fn_0aac(const u8 *src, u8 *dst, i16 rows);
void ovr00_fn_0af7(const u8 *src, u8 *dst);
void ovr00_fn_0bad(const void *src, void *dst, u16 words);
void ovr00_fn_0bc8(void *dst, u16 words);
void ovr00_fn_0bde(const u8 *src, u8 *pal);

/* Software mouse cursor, hit testing & save-under sync (src/mouse_cursor.c) */
u8   mouse_in_terrain_bounds(i16 x, i16 y);
i16  mouse_hit_entity(i16 x, i16 y);
u8   mouse_select_cursor(void);
void mouse_save_under(u8 *fb, i16 x, i16 y);
void mouse_draw_cursor(u8 *fb, u8 *sprite, i16 x, i16 y);
void mouse_isr_update(i16 raw_x, i16 raw_y, u8 buttons);
void ovr08_hide_cursor(RectBuf *rect);
void ovr08_update_save_under(u16 cx, u16 cy, RectBuf *rect);
void ovr08_flush_cursor(void);
void ovr08_show_cursor(RectBuf *rect);
void ovr08_init_mouse(void);
u8   ovr08_poll_mouse(i16 *out_x, i16 *out_y);
void ovr08_clear_mouse_buttons(void);
u16  ovr08_read_mouse_buttons(void);
void ovr08_reset_cursor_drawn(void);

/* Font loader, proportional text & message bar (src/font_msg.c) */
u8  *ovr02_font_parse(u8 *lbm_pixels);
u8  *ovr02_font_load(i16 res_id);
void ovr02_draw_char(char ch, u8 *font, u8 color);
u8   ovr02_char_width(u8 *font, u8 ch);
u16  ovr02_draw_line(char *text, void *font, i16 max_x, u8 color);
u16  ovr02_draw_clipped(char *text, void *font, i16 max_x, u8 color);
i16  ovr02_measure_str(char *text, u8 *font);
u8   ovr02_wait_ticks(u32 ticks);
u8   ovr02_wait_sound(u8 fallback_ticks);
void ovr02_show_msg(char *msg, u8 *fb);
void ovr02_show_msg_delayed(char *msg, u8 *fb);
void ovr02_show_msg_vga(char *msg);
void ovr02_reset_msg_timer(void);
void ovr02_show_msg_modal(char *msg, u8 *fb);

/* DeluxePaint LBM / PBM image loader (src/lbm_loader.c) */
LbmImage *ovr03_load_lbm(i16 res_id, i16 a, i16 b);

/* Sprite / RLE / isometric perspective blitter & animation helpers (src/sprite_blit.c) */
u8  *ovr06_compress_rect(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len);
u8  *ovr06_capture_rle(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2);
u8  *ovr06_capture_anchored(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay);
void ovr06_blit_rle(void *sprite, u16 dst_off, u8 *dst_fb);
void ovr06_blit_rle_dir(void *sprite, u16 dst_off, u8 *dst_fb, char flip);
void ovr06_blit_clipped(void *sprite, i16 x, i16 y, RectBuf *clip, char flip);
void ovr06_blit_opaque(void *sprite, i16 x, i16 y, RectBuf *clip);
void ovr06_blit_scaled(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void ovr06_dissolve_row(u8 *row, i16 count, u8 color, u8 thresh);
void ovr06_remap_row(u8 *row, i16 count);
void ovr06_blit_tinted(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip, u8 color, u8 thresh, u8 seed);
void ovr06_blit(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void ovr06_blit_column(void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip);
void ovr06_blit_slanted(void *sprite, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip);
void ovr06_init_noise(void);
void ovr06_blit_foliage_line(void *spr1, void *spr2, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio);
void ovr29_init(void);
void ovr29_draw(i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip);

/* Geometry, triangles, rectangles & Cohen-Sutherland clipped lines (src/gfx_geom.c) */
void ovr07_swap(i16 *a, i16 *b);
i16  ovr07_sign(i16 val);
void ovr07_fill_triangle(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u16 color, RectBuf *clip);
void ovr07_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u16 color, RectBuf *clip);
void ovr07_draw_line(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, RectBuf *clip);

/* Isometric 3D terrain / building / minimap renderer & slope queries (src/render_3d.c) */
i16  ovr10_rel_elev(i16 dx, i16 dy);
u8   ovr10_rel_flags(i16 dx, i16 dy);
i16  ovr10_proj_elev(i16 dx, i16 dy, i16 *raw_elev);
u8   ovr10_rel_bldg(i16 dx, i16 dy);
void ovr10_calc_cam_elev(void);
void ovr10_draw_2d_views(void);
void ovr10_copy_rect(RectBuf *rect);
void ovr10_capture_rect(RectBuf *rect);
void ovr10_refresh_2d_views(void);
u8   ovr10_shade_tri(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
u8   ovr10_shade_cliff(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
void ovr10_draw_foreground(RectBuf *clip);
void ovr10_draw_front_walls(RectBuf *clip);
void ovr10_render_scene(void);
void ovr10_redraw_minimap(void);
void ovr10_redraw_mini_3d(void);
void ovr10_redraw_scene_raw(void);
void ovr10_render_mini_3d(void);
u8   ovr10_tile_flat(i16 x, i16 y);
u8   ovr10_tile_slope_class(i16 x, i16 y);

/* 2D overview/minimap renderer, palette cycling & map click handlers (src/render_2d.c) */
void ovr13_step_sun_anim(void);
void ovr13_tick_fx(void);
u8   ovr13_get_pixel(i16 x, i16 y, RectBuf *rect);
i16  ovr13_get_2d_elev(i16 dx, i16 dy);
u16  ovr13_get_2d_flags(i16 dx, i16 dy);
void ovr13_draw_minimap_units_filt(void);
void ovr13_draw_minimap_units(void);
void ovr13_draw_minimap_castles(void);
void ovr13_draw_2d_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb);
void ovr13_draw_minimap_2d(void);
void ovr13_draw_overview_tile(i16 dx, i16 dy);
void ovr13_draw_overview_units(void);
u8   ovr13_unit_matches_filter(i16 unit_idx);
void ovr13_draw_overview_units_filt(void);
void ovr13_draw_overview_castles(void);
void ovr13_draw_overview_map(void);
void ovr13_click_overview(i16 x, i16 y, i16 btn);
void ovr13_click_minimap(i16 x, i16 y, i16 btn);
void ovr13_refresh_minimap_2d(void);
void ovr13_draw_overview_bldgs(void);

/* Palette fades & parallax cutscene/promotion banner (src/cutscene_fade.c) */
void ovr40_draw_banner_line(char *text, char *short_text, u8 line, u8 color);
void ovr40_fade_out(u8 *pal);
void ovr40_fade_in(u8 *pal);
u8  *ovr40_load_scene_pal(u8 scene);
void ovr40_fade_game(i16 dir);
void ovr40_draw_parallax(u8 scene, i16 scroll_x, RectBuf *rect);
void ovr40_flush_input(void);
u8   ovr40_show_promotion(i16 scene, char *lord_name, char *title, u8 mode);

/* FLI video player (src/video_fli.c) */
void ovr43_decode_frame(void *frame_hdr, u8 *chunk_ptr, u8 *pal_out);
void ovr43_read_frame(u8 *pal_out, i16 file_id, u8 *buf);
u8   ovr43_play_stream(i16 file_id, u8 *pal_out, u8 delay_ticks);
u8   ovr43_play_fli(DatEntry *entry, u8 *pal, i16 delay_ticks);
u8   ovr43_play_intro_anim(i16 res_id, u8 *pal);

#endif /* STRONG_GFX_H */
