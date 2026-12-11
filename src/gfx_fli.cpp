#include "gfx.hpp"
#include "endian.hpp"

#include <string.h>

namespace stronghold {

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

} // namespace stronghold
