/*
 * lbm_loader.c: DeluxePaint IFF LBM / PBM image loader.
 */
#include <stdio.h>
#include <string.h>
#include "plat_input.hpp"
#include "strong.hpp"
namespace stronghold {

#define MAKE_IFF_TAG(a, b, c, d) \
    ((u32)(u8)(a) | ((u32)(u8)(b) << 8) | ((u32)(u8)(c) << 16) | ((u32)(u8)(d) << 24))

/* Standard IFF BMHD (20 bytes, big-endian) */
typedef struct PACKED {
    u16 width;        /* +0x00 */
    u16 height;       /* +0x02 */
    i16 x_orig;       /* +0x04 */
    i16 y_orig;       /* +0x06 */
    u8  nplanes;      /* +0x08 */
    u8  masking;      /* +0x09 */
    u8  compression;  /* +0x0a */
    u8  pad1;         /* +0x0b */
    u16 trans_color;  /* +0x0c */
    u8  x_aspect;     /* +0x0e */
    u8  y_aspect;     /* +0x0f */
    i16 page_width;   /* +0x10 */
    i16 page_height;  /* +0x12 */
} BmhdChunk;
STATIC_ASSERT(sizeof(BmhdChunk) == 20, "BmhdChunk must be 20 bytes");

/* Decode PBM or planar ILBM body into 320x200 pixel buffer */
static void lbm_decode(GameApp &app, 
    u8 is_ilbm, u8 comp, u8 nplanes, u8 masking,
    u8 *body, LbmImage *img,
    i16 off_x, i16 off_y, u16 width, u16 height)
{
    u8 *dst;
    u8 *src;
    u8 *row_buf;
    u8 *planar_buf;
    u16 row_bytes;
    u16 line_bytes;
    u16 copy_w;
    i16 src_x;
    u16 y;
    u16 consumed;
    u32 body_off;

    img->alloc = app.assets.alloc(0xFA0FUL);
    img->pixels = (u8 *)img->alloc;
    memset(img->pixels, 0, 64000U);
    dst = img->pixels;

    if (comp != 0 && is_ilbm == 0 && off_x == 0 && off_y == 0 &&
        width <= 320U && nplanes == 8) {
        src = body;
        if (height > 200U) {
            height = 200U;
        }
        for (y = 0; y < height; y++) {
            consumed = (u16)rle_decode_row(src, dst, 320);
            src += consumed;
            dst += 320;
        }
        return;
    }

    if (is_ilbm == 0) {
        row_bytes = width;
        line_bytes = width;
    } else {
        row_bytes = (u16)(((width + 15U) >> 4) * 2U);
        line_bytes = (u16)((u32)row_bytes * (u32)nplanes);
        if (masking & 1U) {
            line_bytes = (u16)(line_bytes + row_bytes);
        }
    }

    row_buf    = (u8 *)app.assets.alloc((u32)(line_bytes + 0x80U));
    planar_buf = (u8 *)app.assets.alloc((u32)(line_bytes + 0x80U));

    if (app.config.debug_flag != 0) {
        printf("N %d W %u s %u \r", (int)is_ilbm, (unsigned)row_bytes, (unsigned)line_bytes);
        (void)app.plat.input.getkey();
    }

    if (off_x < 0) {
        dst -= off_x;
        copy_w = (u16)(320 + off_x);
        src_x = 0;
    } else {
        copy_w = 320;
        src_x = off_x;
    }

    if ((u16)(copy_w + (u16)src_x) > width) {
        copy_w = (u16)(width - (u16)src_x);
    }

    if (copy_w != 0) {
        body_off = 0UL;
        for (y = 0; y < height && (i16)((i16)y - off_y) < 200; y++) {
            src = body + body_off;
            if (comp == 0) {
                memmove(row_buf, src, line_bytes);
                consumed = line_bytes;
            } else {
                consumed = (u16)rle_decode_row(src, row_buf, (i16)line_bytes);
            }
            body_off += consumed;

            if ((i16)y >= off_y) {
                if (is_ilbm == 0) {
                    memmove(dst, row_buf + src_x, copy_w);
                } else if (src_x == 0) {
                    gfx_planar_to_chunky(row_buf, dst, copy_w, nplanes, row_bytes);
                } else {
                    gfx_planar_to_chunky(row_buf, planar_buf, width, nplanes, row_bytes);
                    memmove(dst, planar_buf + src_x, copy_w);
                }
                dst += 320;
            }
        }
        app.assets.free(row_buf);
        app.assets.free(planar_buf);
    }
}

/* Open and decode an IFF FORM/PBM/ILBM image file into an LbmImage */
LbmImage *lbm_load(GameApp &app, i16 file_id, i16 off_x, i16 off_y)
{
    u32 tag_form = MAKE_IFF_TAG('F', 'O', 'R', 'M');
    u32 tag_ilbm = MAKE_IFF_TAG('I', 'L', 'B', 'M');
    u32 tag_bmhd = MAKE_IFF_TAG('B', 'M', 'H', 'D');
    u32 tag_body = MAKE_IFF_TAG('B', 'O', 'D', 'Y');
    u32 tag_cmap = MAKE_IFF_TAG('C', 'M', 'A', 'P');
    u32 tag_pbm  = MAKE_IFF_TAG('P', 'B', 'M', ' ');
    i16 fh;
    LbmImage *img;
    u32 tag;
    u32 chunk_len;
    u32 padded_len;
    u8  is_ilbm;
    char has_bmhd;
    BmhdChunk bmhd;
    u16 width = 0, height = 0;
    u8  cmap_buf[768];
    u16 i, ncolors;
    u8 *body_buf;

    fh = (i16)app.assets.open_file(file_id);
    if (fh < 0) {
        app.fatal_error(0x16);
    }

    img = (LbmImage *)app.assets.alloc((u32)sizeof(LbmImage));
    memset(img, 0, sizeof(LbmImage));
    memset(&bmhd, 0, sizeof(bmhd));

    if (app.assets.read_file(fh, &tag, 4UL) == 0 && tag == tag_form) {
        has_bmhd = 0;
        app.assets.read_file(fh, &padded_len, 4UL);
        app.assets.read_file(fh, &tag, 4UL);

        if (tag == tag_pbm) {
            is_ilbm = 0;
        } else if (tag == tag_ilbm) {
            is_ilbm = 1;
        } else {
            goto fail;
        }

        while (app.assets.read_file(fh, &tag, 4UL) == 0) {
            if (tag == tag_bmhd) {
                has_bmhd = 1;
                if (app.assets.read_file(fh, &chunk_len, 4UL) != 0) {
                    break;
                }
                chunk_len = gfx_bswap32(chunk_len);
                if (chunk_len != 20UL) {
                    break;
                }
                if (app.assets.read_file(fh, &bmhd, 20UL) != 0) {
                    break;
                }
                width  = gfx_bswap16(bmhd.width);
                height = gfx_bswap16(bmhd.height);
            } else if (tag == tag_cmap) {
                app.assets.read_file(fh, &chunk_len, 4UL);
                chunk_len = gfx_bswap32(chunk_len);
                padded_len = chunk_len;
                if (chunk_len & 1UL) {
                    padded_len++;
                }
                if (padded_len >= 768UL) {
                    app.assets.read_file(fh, cmap_buf, 768UL);
                    if (padded_len > 768UL) {
                        app.assets.seek_file(fh, app.assets.tell_file(fh) + (padded_len - 768UL));
                    }
                } else if (padded_len > 0UL) {
                    app.assets.read_file(fh, cmap_buf, padded_len);
                }
                ncolors = (chunk_len > 768UL) ? 768U : (u16)chunk_len;
                for (i = 0; i < ncolors; i++) {
                    img->palette[i] = (u8)(cmap_buf[i] >> 2);
                }
            } else if (tag == tag_body) {
                if (!has_bmhd) {
                    break;
                }
                app.assets.read_file(fh, &chunk_len, 4UL);
                chunk_len = gfx_bswap32(chunk_len);
                padded_len = chunk_len;
                if (chunk_len & 1UL) {
                    padded_len++;
                }
                body_buf = (u8 *)app.assets.alloc(padded_len);
                app.assets.read_file(fh, body_buf, padded_len);
                app.assets.close_file(fh);
                lbm_decode(app, is_ilbm, bmhd.compression, bmhd.nplanes,
                                 bmhd.masking, body_buf, img,
                                 off_x, off_y, width, height);
                app.assets.free(body_buf);
                return img;
            } else {
                app.assets.read_file(fh, &padded_len, 4UL);
                padded_len = gfx_bswap32(padded_len);
                if (padded_len & 1UL) {
                    padded_len++;
                }
                app.assets.seek_file(fh, app.assets.tell_file(fh) + padded_len);
            }
        }
    }

fail:
    if (img->alloc != NULL) {
        app.assets.free(img->alloc);
    }
    app.assets.close_file(fh);
    app.assets.free(img);
    printf("Filename %d %s  \r", (int)file_id, kFileNames[file_id]);
    (void)app.plat.input.getkey();
    app.fatal_error(0x0D);
    return NULL;
}

} // namespace stronghold
