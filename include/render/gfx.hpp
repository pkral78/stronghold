#pragma once

/*
 * Pure rendering, graphics primitives, RLE sprites, FLI frame decoder,
 * LBM loader, proportional fonts, palette steps, and STRONG.DAT asset
 * manifest/packer prototypes (compiled with RENDER_CPPFLAGS: zero ui/).
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "rng.hpp"
#include "world_state.hpp"
#include "engine_config.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"

namespace stronghold {

/* Primitives, blitters, byte swaps, and slope shaders (src/render/gfx_prim.cpp) */
void gfx_blit_rect(i16 x1, i16 y1, i16 x2, i16 y2, const u8 *src_fb, u8 *dst_fb);
void gfx_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb);
void gfx_hline_clip(i16 x1, i16 x2, i16 y, u16 color, const RectBuf *clip);
void gfx_draw_line_raw(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, u8 *dst_fb);
void gfx_fill_tri_fast(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u8 color, u8 *dst_fb);
void gfx_planar_to_chunky(const u8 *src, u8 *dst, u16 count, u8 nplanes, u16 row_bytes);
u16  gfx_bswap16(u16 val);
u32  gfx_bswap32(u32 val);
u8   gfx_slope_shade_a(u8 e1, u8 e2, u8 e3);
void gfx_blit_transparent_row(u8 *dst, const u8 *src, u16 count);
void gfx_hline(i16 x1, i16 x2, i16 y, u8 color, u8 *dst_fb);

/* RLE sprites, dither, map tile markers, palette range (src/render/gfx_rle.cpp) */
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
void gfx_set_palette_range(IVideo &video, const u8 *pal, i16 start, i16 count);

/* FLI video decoders & pure frame-chunk blit helper (src/render/gfx_fli.cpp) */
void fli_decode_brun(const u8 *src, u8 *dst, i16 rows);
void fli_decode_lc(const u8 *src, u8 *dst);
void fli_copy_words(const void *src, void *dst, u16 words);
void fli_clear_words(void *dst, u16 words);
void fli_decode_color(const u8 *src, u8 *pal);
void fli_decode_frame_chunks(IVideo &video, u8 *dst_fb, u16 chunk_count, const u8 *chunk_ptr, u8 *pal_out);

/* Geometry, triangles, rectangles & Cohen-Sutherland clipped lines (src/render/gfx_geom.cpp) */
void geom_swap_i16(i16 *a, i16 *b);
void geom_fill_triangle(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u16 color, RectBuf *clip);
void geom_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u16 color, RectBuf *clip);
void geom_draw_line(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, RectBuf *clip);

/* DeluxePaint LBM / PBM image loader (src/render/lbm_loader.cpp) */
LbmImage *lbm_load(AssetStore &assets, i16 res_id, i16 a, i16 b, u8 debug_flag = 0U);

/* Pure proportional bitmap font & message box rendering (src/render/font_render.cpp) */
u8  *font_parse(AssetStore &assets, u8 *lbm_pixels);
u8  *font_load(AssetStore &assets, i16 res_id, u8 debug_flag = 0U);
void font_draw_char(AssetStore &assets, HudState &hud, char ch, u8 *font, u8 color);
u8   font_char_width(u8 *font, u8 ch);
u16  font_draw_line(AssetStore &assets, HudState &hud, const char *text, void *font, i16 max_x, u8 color);
u16  font_draw_clipped(AssetStore &assets, HudState &hud, const char *text, void *font, i16 max_x, u8 color);
i16  font_measure_str(const char *text, void *font);
void msg_render_box(AssetStore &assets, HudState &hud, IVideo &video, const EngineConfig &config, const char *msg, u8 *fb);

/* Pure palette interpolation, scene palette merge & parallax blit (src/render/palette_fade.cpp) */
void palette_scale_step(const u8 *src_pal, u8 *dst_pal, u16 step, u16 max_steps = 10U);
void palette_apply_fade_step(IVideo &video, const u8 *pal, u16 step, u16 max_steps = 10U);
u8  *cutscene_load_scene_pal(AssetStore &assets, u8 scene);
void cutscene_render_parallax(AssetStore &assets, IVideo &video, u8 scene, i16 scroll_x, RectBuf *rect);

/* Pure RLE sprite compressor/blitter & building animation frames (src/render/sprite_blit.cpp) */
u8  *sprite_compress_rect(AssetStore &assets, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len);
u8  *sprite_capture_rle(AssetStore &assets, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2);
u8  *sprite_capture_anchored(AssetStore &assets, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay);
void sprite_blit_rle(AssetStore &assets, void *sprite, u16 dst_off, u8 *dst_fb);
void sprite_blit_rle_dir(AssetStore &assets, void *sprite, u16 dst_off, u8 *dst_fb, char flip);
void sprite_blit_clipped(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip, char flip);
void sprite_blit_opaque(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip);
void sprite_blit_scaled(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void sprite_dissolve_row(Rng &visual_rng, u8 *row, i16 count, u8 color, u8 thresh);
void sprite_remap_row(const HudState &hud, u8 *row, i16 count);
void sprite_blit_tinted(AssetStore &assets, const HudState &hud, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip, u8 color, u8 thresh, u8 seed);
void sprite_blit(AssetStore &assets, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void sprite_blit_column(AssetStore &assets, void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip);
void sprite_blit_slanted(AssetStore &assets, void *sprite, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip);
void sprite_init_noise(HudState &hud, Rng &visual_rng, const WorldState &world);
void sprite_blit_foliage_line(AssetStore &assets, const HudState &hud, void *spr1, void *spr2, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio);
void sprite_anim_init(AssetStore &assets);
void sprite_anim_draw(AssetStore &assets, HudState &hud, i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip);

/* Isometric projection tables, remap LUT & seasonal palette (src/render/projection.cpp) */
void      world_build_proj_tables(AssetStore &assets, HudState &hud);
void      world_build_remap_lut(AssetStore &assets, HudState &hud);
DatEntry *season_unpack_palette(AssetStore &assets, const WorldState &world, const EngineConfig &config, void *src, u8 *pal_out);

/* Pure asset packer, STRONG.DAT manifest & unit animations (src/render/asset_packer.cpp, manifest_*.cpp, unit_anims.cpp) */
void       packer_remap_lbm_palette(LbmImage *lbm);
LbmImage  *packer_load_sprite_lbm(AssetStore &assets, i16 res_id, u8 debug_flag = 0U);
void       packer_free_lbm(AssetStore &assets, LbmImage *lbm);
void       packer_copy_bldg_3x3(AssetStore &assets, i16 src_row, i16 dst_row);
void       packer_copy_bldg_row(AssetStore &assets, i16 src_row, i16 dst_row);
void       packer_mirror_bldg_row(AssetStore &assets, i16 row);
void       packer_mirror_bldg_3x3(AssetStore &assets, i16 row);
void       packer_write_large(AssetStore &assets, int fd, void *buf, u32 len);
void       packer_read_large(AssetStore &assets, int fd, void *buf, u32 len);
AnimTable *packer_build_anim_table(AssetStore &assets, const AnimSpec *specs, u16 count);
DatEntry  *packer_pack_raw(AssetStore &assets, void *buf, u32 size);
DatEntry  *packer_pack_typed(AssetStore &assets, void *buf, u8 debug_flag = 0U);
u16        packer_voc_sample_rate(u8 sr_byte);
void       assets_load_sounds(AssetStore &assets, char pack_mode, u8 debug_flag = 0U);
DatEntry  *packer_alloc_dat_entry(AssetStore &assets, u32 size);
DatEntry  *packer_write_dat_blob(AssetStore &assets, void *buf, u32 size);
DatEntry  *packer_pack_file(AssetStore &assets, const char *path, char pad_para);
void       assets_unload_entry(AssetStore &assets, DatEntry *entry);
void       assets_detach_entry(DatEntry *entry);
void       assets_init_fonts_and_pal(AssetStore &assets, HudState &hud, IVideo &video,
                                     const WorldState &world, const EngineConfig &config);
void       assets_load_sound_drivers(AssetStore &assets, char pack_mode);
void       packer_pack_bldg_pair(AssetStore &assets, i16 lbm1_id, i16 lbm2_id, i16 base_row, u8 debug_flag = 0U);

DatEntry *manifest_next_dat_entry(AssetStore &assets);
void      manifest_load_bldg_a(AssetStore &assets, i16 base_row);
void      manifest_load_bldg_ab(AssetStore &assets, i16 base_row);
void      manifest_init_dat(AssetStore &assets, HudState &hud, char pack_mode, u8 debug_flag = 0U);
void      manifest_load_buildings(AssetStore &assets, char pack_mode, u8 debug_flag = 0U);
void      manifest_load_help_texts(AssetStore &assets, char pack_mode);
void      manifest_load_assets(AssetStore &assets, HudState &hud, char pack_mode, u8 debug_flag = 0U);
void      manifest_pack_bldg_col1(AssetStore &assets, i16 base_row, i16 lbm1, i16 lbm2, u8 debug_flag = 0U);
void      manifest_load_bldg_col1(AssetStore &assets, i16 base_row);

AnimTable *unit_slice_anim_table(AssetStore &assets, u8 *pixels, const AnimSpec *specs, u16 count);
AnimTable *unit_load_anim_table(AssetStore &assets, i16 lbm_id, const AnimSpec *specs, u8 count, char pack_mode, u8 debug_flag = 0U);
void       unit_alloc_anim_tables(AssetStore &assets);
void       unit_load_anims(AssetStore &assets, char pack_mode, u8 debug_flag = 0U);
void       unit_pack_anim_table(AssetStore &assets, AnimTable *tbl, const AnimSpec *specs, i16 count, u8 debug_flag = 0U);

/* Pure terrain shading & 2D wall/lightning helpers */
u8   render3d_shade_tri(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
u8   render3d_shade_cliff(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
u8   render2d_get_pixel(i16 x, i16 y, const RectBuf *rect);
void render2d_draw_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb);
void spell_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);

} // namespace stronghold
