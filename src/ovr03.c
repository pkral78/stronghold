/*
 * OVR_03: DeluxePaint IFF LBM / PBM image loader & paragraph segment aligner
 * Original STRONG.EXE overlay 3 (seg[32], 1,972 bytes, 3 functions).
 */
#include <dos.h>
#include <mem.h>
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* Standard IFF BMHD (20 bytes, big-endian) */
typedef struct {
    word width;        /* +0x00 */
    word height;       /* +0x02 */
    int  x_orig;       /* +0x04 */
    int  y_orig;       /* +0x06 */
    byte nplanes;      /* +0x08 */
    byte masking;      /* +0x09 */
    byte compression;  /* +0x0a */
    byte pad1;         /* +0x0b */
    word trans_color;  /* +0x0c */
    byte x_aspect;     /* +0x0e */
    byte y_aspect;     /* +0x0f */
    int  page_width;   /* +0x10 */
    int  page_height;  /* +0x12 */
} BmhdChunk;

/* 0x0000: Align a far pointer up to a 16-byte paragraph boundary (offset 0) */
void far * far ovr03_align_seg(void far *ptr)
{
    word seg = FP_SEG(ptr);
    word off = FP_OFF(ptr);

    if (off & 0x0f) {
        seg++;
        off &= 0xfff0U;
    }
    seg += (off >> 4);
    return MK_FP(seg, 0);
}

/* 0x0024: Decode PBM or planar ILBM body into 320x200 pixel buffer */
static void far ovr03_decode_lbm(
    byte is_ilbm, byte comp, byte nplanes, byte masking,
    byte far *body, LbmImage far *img,
    int off_x, int off_y, word width, word height)
{
    byte far *dst;
    byte far *src;
    byte far *row_buf;
    byte far *planar_buf;
    word row_bytes;
    word line_bytes;
    word copy_w;
    int  src_x;
    word y;
    word consumed;
    dword body_off;

    img->alloc = ovr17_alloc(0xfa0fUL);
    img->pixels = (byte far *)ovr03_align_seg(img->alloc);
    memset(img->pixels, 0, 64000U);
    dst = img->pixels;

    if (comp != 0 && is_ilbm == 0 && off_x == 0 && off_y == 0 &&
        width <= 320U && nplanes == 8) {
        src = body;
        if (height > 200U) {
            height = 200U;
        }
        for (y = 0; y < height; y++) {
            consumed = (word)ovr00_fn_0203(src, dst, 320);
            src = (byte far *)ovr00_norm_ptr(src + consumed);
            dst += 320;
        }
        return;
    }

    if (is_ilbm == 0) {
        row_bytes = width;
        line_bytes = width;
    } else {
        row_bytes = ((width + 15U) >> 4) * 2U;
        line_bytes = (word)((dword)row_bytes * (dword)nplanes);
        if (masking & 1) {
            line_bytes += row_bytes;
        }
    }

    row_buf    = (byte far *)ovr17_alloc((dword)(line_bytes + 0x80U));
    planar_buf = (byte far *)ovr17_alloc((dword)(line_bytes + 0x80U));

    if (g_debug_flag != 0) {
        printf("N %d W %u s %u \r", (int)is_ilbm, row_bytes, line_bytes);
        ovr00_wait_key();
    }

    if (off_x < 0) {
        dst -= off_x;
        copy_w = (word)(320 + off_x);
        src_x = 0;
    } else {
        copy_w = 320;
        src_x = off_x;
    }

    if ((word)(copy_w + src_x) > width) {
        copy_w = width - src_x;
    }

    if (copy_w != 0) {
        body_off = 0UL;
        for (y = 0; y < height && (int)(y - off_y) < 200; y++) {
            src = body + body_off;
            if (comp == 0) {
                memmove(row_buf, src, line_bytes);
                consumed = line_bytes;
            } else {
                consumed = (word)ovr00_fn_0203(src, row_buf, (int)line_bytes);
            }
            body_off += consumed;

            if ((int)y >= off_y) {
                if (is_ilbm == 0) {
                    memmove(dst, row_buf + src_x, copy_w);
                } else if (src_x == 0) {
                    ovr00_planar_to_chunky(row_buf, dst, copy_w, nplanes, row_bytes);
                } else {
                    ovr00_planar_to_chunky(row_buf, planar_buf, width, nplanes, row_bytes);
                    memmove(dst, planar_buf + src_x, copy_w);
                }
                dst += 320;
            }
        }
        ovr17_free(row_buf);
        ovr17_free(planar_buf);
    }
}

/* 0x0321: Open and decode an IFF FORM/PBM/ILBM image file into an LbmImage */
LbmImage far * far ovr03_load_lbm(int file_id, int off_x, int off_y)
{
    dword tag_form = *(dword *)"FORM";
    dword tag_ilbm = *(dword *)"ILBM";
    dword tag_bmhd = *(dword *)"BMHD";
    dword tag_body = *(dword *)"BODY";
    dword tag_cmap = *(dword *)"CMAP";
    dword tag_pbm  = *(dword *)"PBM ";
    int   fh;
    LbmImage far *img;
    dword tag;
    dword chunk_len;
    dword padded_len;
    byte  is_ilbm;
    char  has_bmhd;
    BmhdChunk bmhd;
    word  width, height;
    byte  cmap_buf[768];
    word  i, ncolors;
    byte far *body_buf;

    fh = ovr17_open_file(file_id);
    if (fh < 0) {
        fatal_error(0x16);
    }

    img = (LbmImage far *)ovr17_alloc((dword)sizeof(LbmImage));
    memset(img, 0, sizeof(LbmImage));

    if (ovr17_read_file(fh, &tag, 4UL) == 0 && tag == tag_form) {
        has_bmhd = 0;
        ovr17_read_file(fh, &padded_len, 4UL);
        ovr17_read_file(fh, &tag, 4UL);

        if (tag == tag_pbm) {
            is_ilbm = 0;
        } else if (tag == tag_ilbm) {
            is_ilbm = 1;
        } else {
            goto fail;
        }

        while (ovr17_read_file(fh, &tag, 4UL) == 0) {
            if (tag == tag_bmhd) {
                has_bmhd = 1;
                if (ovr17_read_file(fh, &chunk_len, 4UL) != 0) {
                    break;
                }
                chunk_len = ovr00_bswap32(chunk_len);
                if (chunk_len != 20UL) {
                    break;
                }
                if (ovr17_read_file(fh, &bmhd, 20UL) != 0) {
                    break;
                }
                width  = ovr00_bswap16(bmhd.width);
                height = ovr00_bswap16(bmhd.height);
            } else if (tag == tag_cmap) {
                ovr17_read_file(fh, &chunk_len, 4UL);
                chunk_len = ovr00_bswap32(chunk_len);
                padded_len = chunk_len;
                if (chunk_len & 1UL) {
                    padded_len++;
                }
                if (padded_len >= 768UL) {
                    ovr17_read_file(fh, cmap_buf, 768UL);
                    if (padded_len > 768UL) {
                        ovr17_seek_file(fh, ovr17_tell_file(fh) + (padded_len - 768UL));
                    }
                } else if (padded_len > 0UL) {
                    ovr17_read_file(fh, cmap_buf, padded_len);
                }
                ncolors = (chunk_len > 768UL) ? 768U : (word)chunk_len;
                for (i = 0; i < ncolors; i++) {
                    img->palette[i] = (byte)(cmap_buf[i] >> 2);
                }
            } else if (tag == tag_body) {
                if (!has_bmhd) {
                    break;
                }
                ovr17_read_file(fh, &chunk_len, 4UL);
                chunk_len = ovr00_bswap32(chunk_len);
                padded_len = chunk_len;
                if (chunk_len & 1UL) {
                    padded_len++;
                }
                body_buf = (byte far *)ovr17_alloc(padded_len);
                ovr17_read_file(fh, body_buf, padded_len);
                ovr17_close_file(fh);
                ovr03_decode_lbm(is_ilbm, bmhd.compression, bmhd.nplanes,
                                 bmhd.masking, body_buf, img,
                                 off_x, off_y, width, height);
                ovr17_free(body_buf);
                return img;
            } else {
                ovr17_read_file(fh, &padded_len, 4UL);
                padded_len = ovr00_bswap32(padded_len);
                if (padded_len & 1UL) {
                    padded_len++;
                }
                ovr17_seek_file(fh, ovr17_tell_file(fh) + padded_len);
            }
        }
    }

fail:
    if (img->alloc != NULL) {
        ovr17_free(img->alloc);
    }
    ovr17_close_file(fh);
    ovr17_free(img);
    printf("Filename %d %s  \r", file_id, g_file_names[file_id]);
    ovr00_wait_key();
    fatal_error(0x0d);
    return NULL;
}
