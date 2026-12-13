#pragma once

/*
 * Pure stateless pixel, RLE, FLI frame decoder, and 2D geometry primitives
 * (compiled with RENDER_CPPFLAGS: zero stateful free functions, zero ui/).
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "asset_types.hpp"

namespace stronghold {
inline namespace gfx {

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

} // namespace gfx
} // namespace stronghold
