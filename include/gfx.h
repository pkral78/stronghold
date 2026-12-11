#ifndef STRONG_GFX_H
#define STRONG_GFX_H

#include "types.h"
#include "plat_video.h"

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

#endif /* STRONG_GFX_H */
