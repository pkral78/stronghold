#pragma once

/*
 * Graphics, rendering, font, cursor, sprite, cutscene & FLI video prototypes.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "platform_bridge.hpp"
#include "game_types.hpp"

namespace stronghold {

/* PRNG (src/rng.c) */
void rng_seed(u32 seed);
u8   rng_next_byte(void);

/* Primitives, blitters, byte swaps, and slope shaders (src/gfx_prim.c) */
void gfx_blit_rect(i16 x1, i16 y1, i16 x2, i16 y2, const u8 *src_fb, u8 *dst_fb);
void gfx_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb);
void gfx_hline_clip(i16 x1, i16 x2, i16 y, u16 color, const RectBuf *clip);
void gfx_draw_line_raw(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb);
void gfx_fill_tri_fast(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u8 color, u8 *dst_fb);
void gfx_planar_to_chunky(const u8 *src, u8 *dst, u16 count, u8 nplanes, u16 row_bytes);
u16  gfx_bswap16(u16 val);
u32  gfx_bswap32(u32 val);
u8   gfx_slope_shade_a(u8 e1, u8 e2, u8 e3);
u8   gfx_slope_shade_b(u8 e1, u8 e2, u8 e3);
void gfx_blit_transparent_row(u8 *dst, const u8 *src, u16 count);
void gfx_hline(i16 x1, i16 x2, i16 y, u8 color, u8 *dst_fb);

/* RLE sprites, dither, map tile markers, map flags, palette range (src/gfx_rle.c) */
i16  rle_decode_row(const u8 *rle, u8 *row_buf, i16 width);
i16  rle_decode_row_transparent(const u8 *rle, u8 *dst, i16 width);
void gfx_replace_color(u8 *fb, u8 from_col, u8 to_col);
void gfx_blit_scaled_row(u8 *dst, const u8 *row, i16 skip, i16 w, i16 draw_w, u16 scale_mask);
i16  rle_count_run(const u8 *src, u16 max1, u16 max2);
i16  rle_encode_row(const u8 *src, u8 *rle_dst, i16 width);
i16  rle_decode_row_flipped(const u8 *rle, u8 *row_buf, i16 width);
i16  rle_decode_row_flipped_transparent(const u8 *rle, u8 *dst, i16 width);
void gfx_dither_row(u8 *row_buf, i16 width, i16 color, i16 thresh, const u8 *noise, i16 seed);
void gfx_draw_map_slash(i16 x, u8 y, u8 c1, u8 c2, u8 *dst_fb);
void gfx_draw_map_backslash(i16 x, u8 y, u8 c1, u8 c2, u8 *dst_fb);
void gfx_map_flags_or_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask);
void gfx_map_flags_and_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask);
void gfx_set_palette_range(const u8 *pal, i16 start, i16 count);

/* FLI video decoders (src/gfx_fli.c) */
void fli_decode_brun(const u8 *src, u8 *dst, i16 rows);
void fli_decode_lc(const u8 *src, u8 *dst);
void fli_copy_words(const void *src, void *dst, u16 words);
void fli_clear_words(void *dst, u16 words);
void fli_decode_color(const u8 *src, u8 *pal);

/* Software mouse cursor, hit testing & save-under sync (src/mouse_cursor.c) */
u8   mouse_in_terrain_bounds(i16 x, i16 y);
i16  mouse_hit_entity(i16 x, i16 y);
u8   mouse_select_cursor(void);
void mouse_save_under(u8 *fb, i16 x, i16 y);
void mouse_draw_cursor(u8 *fb, u8 *sprite, i16 x, i16 y);
void mouse_isr_update(i16 raw_x, i16 raw_y, u8 buttons);
void cursor_hide(RectBuf *rect);
void cursor_update_save_under(u16 cx, u16 cy, RectBuf *rect);
void cursor_flush(void);
void cursor_show(RectBuf *rect);
void cursor_init(void);
u8   cursor_poll(i16 *out_x, i16 *out_y);
void mouse_clear_buttons(void);
u16  mouse_read_buttons(void);
void cursor_reset_drawn(void);

/* Font loader, proportional text & message bar (src/font_msg.c) */
u8  *font_parse(u8 *lbm_pixels);
u8  *font_load(i16 res_id);
void font_draw_char(char ch, u8 *font, u8 color);
u8   font_char_width(u8 *font, u8 ch);
u16  font_draw_line(const char *text, void *font, i16 max_x, u8 color);
u16  font_draw_clipped(const char *text, void *font, i16 max_x, u8 color);
i16  font_measure_str(const char *text, void *font);
u8   wait_ticks(u32 ticks);
u8   wait_sound(u8 fallback_ticks);
void msg_show(const char *msg, u8 *fb);
void msg_show_delayed(const char *msg, u8 *fb);
void msg_show_vga(const char *msg);
void msg_reset_timer(void);
void msg_show_modal(const char *msg, u8 *fb);

/* DeluxePaint LBM / PBM image loader (src/lbm_loader.c) */
LbmImage *lbm_load(i16 res_id, i16 a, i16 b);

/* Sprite / RLE / isometric perspective blitter & animation helpers (src/sprite_blit.c) */
u8  *sprite_compress_rect(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len);
u8  *sprite_capture_rle(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2);
u8  *sprite_capture_anchored(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay);
void sprite_blit_rle(void *sprite, u16 dst_off, u8 *dst_fb);
void sprite_blit_rle_dir(void *sprite, u16 dst_off, u8 *dst_fb, char flip);
void sprite_blit_clipped(void *sprite, i16 x, i16 y, RectBuf *clip, char flip);
void sprite_blit_opaque(void *sprite, i16 x, i16 y, RectBuf *clip);
void sprite_blit_scaled(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void sprite_dissolve_row(u8 *row, i16 count, u8 color, u8 thresh);
void sprite_remap_row(u8 *row, i16 count);
void sprite_blit_tinted(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip, u8 color, u8 thresh, u8 seed);
void sprite_blit(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void sprite_blit_column(void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip);
void sprite_blit_slanted(void *sprite, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip);
void sprite_init_noise(void);
void sprite_blit_foliage_line(void *spr1, void *spr2, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio);
void sprite_anim_init(void);
void sprite_anim_draw(i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip);

/* Geometry, triangles, rectangles & Cohen-Sutherland clipped lines (src/gfx_geom.c) */
void geom_swap_i16(i16 *a, i16 *b);
i16  geom_sign_i16(i16 val);
void geom_fill_triangle(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u16 color, RectBuf *clip);
void geom_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u16 color, RectBuf *clip);
void geom_draw_line(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, RectBuf *clip);

/* Isometric 3D terrain / building / minimap renderer & slope queries (src/render_3d.c) */
i16  render3d_rel_elev(i16 dx, i16 dy);
u8   render3d_rel_flags(i16 dx, i16 dy);
i16  render3d_proj_elev(i16 dx, i16 dy, i16 *raw_elev);
u8   render3d_rel_bldg(i16 dx, i16 dy);
void render3d_calc_cam_elev(void);
void render3d_draw_2d_views(void);
void render3d_copy_rect(RectBuf *rect);
void render3d_capture_rect(RectBuf *rect);
void render3d_refresh_2d_views(void);
u8   render3d_shade_tri(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
u8   render3d_shade_cliff(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
void render3d_draw_foreground(RectBuf *clip);
void render3d_draw_front_walls(RectBuf *clip);
void render3d_render_scene(void);
void render3d_redraw_minimap(void);
void render3d_redraw_mini_3d(void);
void render3d_redraw_scene_raw(void);
void render3d_render_mini_3d(void);
u8   render3d_tile_flat(i16 x, i16 y);
u8   render3d_tile_slope_class(i16 x, i16 y);

/* 2D overview/minimap renderer, palette cycling & map click handlers (src/render_2d.c) */
void render2d_step_sun_anim(void);
void render2d_tick_fx(void);
u8   render2d_get_pixel(i16 x, i16 y, RectBuf *rect);
i16  render2d_get_elev(i16 dx, i16 dy);
u16  render2d_get_flags(i16 dx, i16 dy);
void minimap_draw_units_filtered(void);
void minimap_draw_units(void);
void minimap_draw_castles(void);
void render2d_draw_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb);
void minimap_draw_2d(void);
void render2d_draw_overview_tile(i16 dx, i16 dy);
void render2d_draw_overview_units(void);
u8   render2d_unit_matches_filter(i16 unit_idx);
void render2d_draw_overview_units_filtered(void);
void render2d_draw_overview_castles(void);
void render2d_draw_overview_map(void);
void render2d_click_overview(i16 x, i16 y, i16 btn);
void minimap_click(i16 x, i16 y, i16 btn);
void minimap_refresh_2d(void);
void render2d_draw_overview_bldgs(void);

/* Palette fades & parallax cutscene/promotion banner (src/cutscene_fade.cpp) */
void cutscene_draw_banner_line(const char *text, const char *short_text, u8 line, u8 color);
void fade_out_palette(u8 *pal);
void fade_in_palette(u8 *pal);
u8  *cutscene_load_scene_pal(u8 scene);
void fade_game_palette(i16 dir);
void cutscene_draw_parallax(u8 scene, i16 scroll_x, RectBuf *rect);
void cutscene_flush_input(void);
u8   cutscene_show_promotion(i16 scene, const char *lord_name, const char *title, u8 mode);

/* FLI video player (src/video_fli.c) */
void video_fli_decode_frame(void *frame_hdr, u8 *chunk_ptr, u8 *pal_out);
void video_fli_read_frame(u8 *pal_out, i16 file_id, u8 *buf);
u8   video_fli_play_stream(i16 file_id, u8 *pal_out, u8 delay_ticks);
u8   video_fli_play(DatEntry *entry, u8 *pal, i16 delay_ticks);
u8   video_fli_play_intro(i16 res_id, u8 *pal);


} // namespace stronghold
