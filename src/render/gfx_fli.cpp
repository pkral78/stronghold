#include "gfx.hpp"
#include "endian.hpp"

#include <string.h>

namespace stronghold {
inline namespace gfx {

#define FB_W 320

void fli_decode_brun(const u8 *src, u8 *dst, i16 rows)
{
    i16 r;

    if (src == NULL || dst == NULL || rows <= 0) {
        return;
    }

    for (r = 0; r < rows; r++) {
        u8 *row_dst = dst + (i32)r * FB_W;
        u8 packets = *src++;
        u8 p;

        for (p = 0; p < packets; p++) {
            i8 cmd = (i8)(*src++);
            if (cmd >= 0) {
                u16 cnt = (u16)(u8)cmd;
                u8 val = *src++;
                if (cnt > 0U) {
                    memset(row_dst, val, cnt);
                    row_dst += cnt;
                }
            } else {
                u16 cnt = (u16)(u8)(-(int)cmd);
                memcpy(row_dst, src, cnt);
                src += cnt;
                row_dst += cnt;
            }
        }
    }
}

void fli_decode_lc(const u8 *src, u8 *dst)
{
    u16 skip_lines;
    u16 change_lines;
    u32 row_off;
    u16 line;

    if (src == NULL || dst == NULL) {
        return;
    }

    skip_lines = rd_u16_le(src);
    src += 2;
    change_lines = rd_u16_le(src);
    src += 2;
    row_off = (u32)skip_lines * FB_W;

    for (line = 0; line < change_lines; line++) {
        u8 *row_dst = dst + row_off;
        u8 packets = *src++;
        u8 p;

        for (p = 0; p < packets; p++) {
            u8 skip = *src++;
            i8 cmd;

            row_dst += skip;
            cmd = (i8)(*src++);
            if (cmd >= 0) {
                u16 cnt = (u16)(u8)cmd;
                if (cnt > 0U) {
                    memcpy(row_dst, src, cnt);
                    src += cnt;
                    row_dst += cnt;
                }
            } else {
                u16 cnt = (u16)(u8)(-(int)cmd);
                u8 val = *src++;
                memset(row_dst, val, cnt);
                row_dst += cnt;
            }
        }
        row_off += FB_W;
    }
}

void fli_copy_words(const void *src, void *dst, u16 words)
{
    if (src == NULL || dst == NULL || words == 0U) {
        return;
    }
    memmove(dst, src, (size_t)words * 2U);
}

void fli_clear_words(void *dst, u16 words)
{
    if (dst == NULL || words == 0U) {
        return;
    }
    memset(dst, 0, (size_t)words * 2U);
}

void fli_decode_color(const u8 *src, u8 *pal)
{
    u16 packets;
    u32 idx = 0U;
    u16 p;

    if (src == NULL || pal == NULL) {
        return;
    }

    packets = rd_u16_le(src);
    src += 2;

    for (p = 0; p < packets; p++) {
        u8 skip = *src++;
        u8 raw_cnt = *src++;
        u32 cnt = (raw_cnt == 0U) ? 256U : (u32)raw_cnt;
        u32 i;

        idx += (u32)skip;
        for (i = 0U; i < cnt; i++) {
            if (idx + i < 256U) {
                u32 off = (idx + i) * 3U;
                pal[off + 0U] = src[0];
                pal[off + 1U] = src[1];
                pal[off + 2U] = src[2];
            }
            src += 3;
        }
        idx += cnt;
    }
}

void fli_decode_frame_chunks(IVideo &video, u8 *dst_fb, u16 chunk_count, const u8 *chunk_ptr, u8 *pal_out)
{
    u8 tmp_pal[768];

    if (dst_fb == nullptr || chunk_ptr == nullptr) {
        return;
    }

    for (i16 i = 0; i < static_cast<i16>(chunk_count); i++) {
        const u32 chunk_size = rd_u32_le(chunk_ptr);
        const u16 chunk_type = rd_u16_le(chunk_ptr + 4);
        const u8 *data = chunk_ptr + 6;
        switch (chunk_type) {
        case 11: /* FLI_COLOR */
            fli_decode_color(data, tmp_pal);
            video.wait_vsync();
            memcpy(pal_out, tmp_pal, 0x300);
            gfx_set_palette_range(video, pal_out, 0, 0x100);
            break;
        case 12: /* FLI_LC (line delta compression) */
            fli_decode_lc(data, dst_fb);
            break;
        case 13: /* FLI_BLACK */
            fli_clear_words(dst_fb, 0x7D00U);
            break;
        case 15: /* FLI_BRUN (byte-wise RLE full frame) */
            fli_decode_brun(data, dst_fb, 200);
            break;
        case 16: /* FLI_COPY (uncompressed 64000-byte frame) */
            fli_copy_words(data, dst_fb, 0x7D00U);
            break;
        default:
            break;
        }
        chunk_ptr += chunk_size;
    }
    video.present();
}

} // namespace gfx
} // namespace stronghold
