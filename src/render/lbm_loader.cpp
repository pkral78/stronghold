/*
 * lbm_loader.cpp: AssetPacker DeluxePaint IFF LBM / PBM image loader.
 */
#include <cstdio>
#include <cstring>

#include "data_tables.hpp"
#include "gfx.hpp"
#include "asset_packer.hpp"

namespace stronghold {

namespace {

constexpr u32 make_iff_tag(char a, char b, char c, char d) noexcept
{
    return static_cast<u32>(static_cast<u8>(a)) |
           (static_cast<u32>(static_cast<u8>(b)) << 8) |
           (static_cast<u32>(static_cast<u8>(c)) << 16) |
           (static_cast<u32>(static_cast<u8>(d)) << 24);
}

/* Standard IFF BMHD (20 bytes, big-endian) */
struct PACKED BmhdChunk {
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
};
STATIC_ASSERT(sizeof(BmhdChunk) == 20, "BmhdChunk must be 20 bytes");

/* Decode PBM or planar ILBM body into 320x200 pixel buffer */
void lbm_decode(AssetStore &assets,
                u8 is_ilbm, u8 comp, u8 nplanes, u8 masking,
                u8 *body, LbmImage *img,
                i16 off_x, i16 off_y, u16 width, u16 height, u8 debug_flag)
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

    img->alloc = assets.alloc(0xFA0FUL);
    img->pixels = static_cast<u8 *>(img->alloc);
    std::memset(img->pixels, 0, 64000U);
    dst = img->pixels;

    if (comp != 0 && is_ilbm == 0 && off_x == 0 && off_y == 0 &&
        width <= 320U && nplanes == 8) {
        src = body;
        if (height > 200U) {
            height = 200U;
        }
        for (y = 0; y < height; y++) {
            consumed = static_cast<u16>(rle_decode_row(src, dst, 320));
            src += consumed;
            dst += 320;
        }
        return;
    }

    if (is_ilbm == 0) {
        row_bytes = width;
        line_bytes = width;
    } else {
        row_bytes = static_cast<u16>(((width + 15U) >> 4) * 2U);
        line_bytes = static_cast<u16>(static_cast<u32>(row_bytes) * static_cast<u32>(nplanes));
        if (masking & 1U) {
            line_bytes = static_cast<u16>(line_bytes + row_bytes);
        }
    }

    row_buf    = static_cast<u8 *>(assets.alloc(static_cast<u32>(line_bytes + 0x80U)));
    planar_buf = static_cast<u8 *>(assets.alloc(static_cast<u32>(line_bytes + 0x80U)));

    if (debug_flag != 0U) {
        std::printf("N %d W %u s %u \r", static_cast<int>(is_ilbm),
                    static_cast<unsigned>(row_bytes), static_cast<unsigned>(line_bytes));
    }

    if (off_x < 0) {
        dst -= off_x;
        copy_w = static_cast<u16>(320 + off_x);
        src_x = 0;
    } else {
        copy_w = 320;
        src_x = off_x;
    }

    if (static_cast<u16>(copy_w + static_cast<u16>(src_x)) > width) {
        copy_w = static_cast<u16>(width - static_cast<u16>(src_x));
    }

    if (copy_w != 0) {
        body_off = 0UL;
        for (y = 0; y < height && static_cast<i16>(static_cast<i16>(y) - off_y) < 200; y++) {
            src = body + body_off;
            if (comp == 0) {
                std::memmove(row_buf, src, line_bytes);
                consumed = line_bytes;
            } else {
                consumed = static_cast<u16>(rle_decode_row(src, row_buf, static_cast<i16>(line_bytes)));
            }
            body_off += consumed;

            if (static_cast<i16>(y) >= off_y) {
                if (is_ilbm == 0) {
                    std::memmove(dst, row_buf + src_x, copy_w);
                } else if (src_x == 0) {
                    gfx_planar_to_chunky(row_buf, dst, copy_w, nplanes, row_bytes);
                } else {
                    gfx_planar_to_chunky(row_buf, planar_buf, width, nplanes, row_bytes);
                    std::memmove(dst, planar_buf + src_x, copy_w);
                }
                dst += 320;
            }
        }
        assets.free(row_buf);
        assets.free(planar_buf);
    }
}

} // namespace

LbmImage *AssetPacker::load_lbm(i16 file_id, i16 off_x, i16 off_y)
{
    return load_lbm(file_id, off_x, off_y, config_.debug_flag);
}

/* Open and decode an IFF FORM/PBM/ILBM image file into an LbmImage */
LbmImage *AssetPacker::load_lbm(i16 file_id, i16 off_x, i16 off_y, u8 debug_flag)
{
    constexpr u32 tag_form = make_iff_tag('F', 'O', 'R', 'M');
    constexpr u32 tag_ilbm = make_iff_tag('I', 'L', 'B', 'M');
    constexpr u32 tag_bmhd = make_iff_tag('B', 'M', 'H', 'D');
    constexpr u32 tag_body = make_iff_tag('B', 'O', 'D', 'Y');
    constexpr u32 tag_cmap = make_iff_tag('C', 'M', 'A', 'P');
    constexpr u32 tag_pbm  = make_iff_tag('P', 'B', 'M', ' ');

    const i16 fh = static_cast<i16>(assets_.open_file(file_id));
    if (fh < 0) {
        assets_.fatal_error(0x16);
    }

    LbmImage *img = static_cast<LbmImage *>(assets_.alloc(static_cast<u32>(sizeof(LbmImage))));
    std::memset(img, 0, sizeof(LbmImage));

    BmhdChunk bmhd{};
    u32 tag = 0U;
    u32 chunk_len = 0U;
    u32 padded_len = 0U;
    u8 is_ilbm = 0U;
    u16 width = 0U;
    u16 height = 0U;
    u8 cmap_buf[768];

    if (assets_.read_file(fh, &tag, 4UL) == 0U && tag == tag_form) {
        char has_bmhd = 0;
        assets_.read_file(fh, &padded_len, 4UL);
        assets_.read_file(fh, &tag, 4UL);

        if (tag == tag_pbm) {
            is_ilbm = 0U;
        } else if (tag == tag_ilbm) {
            is_ilbm = 1U;
        } else {
            goto fail;
        }

        while (assets_.read_file(fh, &tag, 4UL) == 0U) {
            if (tag == tag_bmhd) {
                has_bmhd = 1;
                if (assets_.read_file(fh, &chunk_len, 4UL) != 0U) {
                    break;
                }
                chunk_len = gfx_bswap32(chunk_len);
                if (chunk_len != 20UL) {
                    break;
                }
                if (assets_.read_file(fh, &bmhd, 20UL) != 0U) {
                    break;
                }
                width  = gfx_bswap16(bmhd.width);
                height = gfx_bswap16(bmhd.height);
            } else if (tag == tag_cmap) {
                assets_.read_file(fh, &chunk_len, 4UL);
                chunk_len = gfx_bswap32(chunk_len);
                padded_len = chunk_len;
                if (chunk_len & 1UL) {
                    padded_len++;
                }
                if (padded_len >= 768UL) {
                    assets_.read_file(fh, cmap_buf, 768UL);
                    if (padded_len > 768UL) {
                        assets_.seek_file(fh, assets_.tell_file(fh) + (padded_len - 768UL));
                    }
                } else if (padded_len > 0UL) {
                    assets_.read_file(fh, cmap_buf, padded_len);
                }
                const u16 ncolors = (chunk_len > 768UL) ? 768U : static_cast<u16>(chunk_len);
                for (u16 i = 0; i < ncolors; i++) {
                    img->palette[i] = static_cast<u8>(cmap_buf[i] >> 2);
                }
            } else if (tag == tag_body) {
                if (!has_bmhd) {
                    break;
                }
                assets_.read_file(fh, &chunk_len, 4UL);
                chunk_len = gfx_bswap32(chunk_len);
                padded_len = chunk_len;
                if (chunk_len & 1UL) {
                    padded_len++;
                }
                u8 *body_buf = static_cast<u8 *>(assets_.alloc(padded_len));
                assets_.read_file(fh, body_buf, padded_len);
                assets_.close_file(fh);
                lbm_decode(assets_, is_ilbm, bmhd.compression, bmhd.nplanes,
                           bmhd.masking, body_buf, img,
                           off_x, off_y, width, height, debug_flag);
                assets_.free(body_buf);
                return img;
            } else {
                assets_.read_file(fh, &padded_len, 4UL);
                padded_len = gfx_bswap32(padded_len);
                if (padded_len & 1UL) {
                    padded_len++;
                }
                assets_.seek_file(fh, assets_.tell_file(fh) + padded_len);
            }
        }
    }

fail:
    if (img->alloc != nullptr) {
        assets_.free(img->alloc);
    }
    assets_.close_file(fh);
    assets_.free(img);
    std::printf("Filename %d %s  \r", static_cast<int>(file_id), kFileNames[file_id]);
    assets_.fatal_error(0x0D);
}

} // namespace stronghold
