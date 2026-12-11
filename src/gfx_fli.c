#include "gfx.h"

#include <string.h>

#define FB_W 320

static u16 read_le16(const u8 *p)
{
    return (u16)p[0] | (u16)((u16)p[1] << 8);
}

void ovr00_fn_0aac(const u8 *src, u8 *dst, i16 rows)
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

void ovr00_fn_0af7(const u8 *src, u8 *dst)
{
    u16 skip_lines;
    u16 change_lines;
    u32 row_off;
    u16 line;

    if (src == NULL || dst == NULL) {
        return;
    }

    skip_lines = read_le16(src);
    src += 2;
    change_lines = read_le16(src);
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

void ovr00_fn_0bad(const void *src, void *dst, u16 words)
{
    if (src == NULL || dst == NULL || words == 0U) {
        return;
    }
    memmove(dst, src, (size_t)words * 2U);
}

void ovr00_fn_0bc8(void *dst, u16 words)
{
    if (dst == NULL || words == 0U) {
        return;
    }
    memset(dst, 0, (size_t)words * 2U);
}

void ovr00_fn_0bde(const u8 *src, u8 *pal)
{
    u16 packets;
    u16 idx = 0U;
    u16 p;

    if (src == NULL || pal == NULL) {
        return;
    }

    packets = read_le16(src);
    src += 2;

    for (p = 0; p < packets; p++) {
        u8 skip = *src++;
        u8 raw_cnt = *src++;
        u16 cnt = (raw_cnt == 0U) ? 256U : (u16)raw_cnt;
        u16 i;

        idx = (u16)(idx + skip);
        for (i = 0; i < cnt; i++) {
            if ((u16)(idx + i) < 256U) {
                u32 off = (u32)(idx + i) * 3U;
                pal[off + 0U] = src[0];
                pal[off + 1U] = src[1];
                pal[off + 2U] = src[2];
            }
            src += 3;
        }
        idx = (u16)(idx + cnt);
    }
}
