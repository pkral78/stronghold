/*
 * OVR_43: Autodesk Animator (.FLI) Video Player
 */
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

/* FLI file header (128 bytes) */
typedef struct PACKED {
    u32 size;
    u16 magic;      /* 0xAF11 */
    u16 frames;
    u16 width;
    u16 height;
    u16 depth;
    u16 flags;
    u16 speed;
    u8  reserved[110];
} FliHeader;
STATIC_ASSERT(sizeof(FliHeader) == 128, "FliHeader must be 128 bytes");

/* FLI frame header (16 bytes) */
typedef struct PACKED {
    u32 size;
    u16 magic;      /* 0xF1FA */
    u16 chunks;
    u8  reserved[8];
} FliFrameHdr;
STATIC_ASSERT(sizeof(FliFrameHdr) == 16, "FliFrameHdr must be 16 bytes");

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static u32 read_u32_le(const u8 *p)
{
    return (u32)p[0] |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

/* Decode all sub-chunks in a single FLI frame into g_screen_fb and update pal_out. */
void ovr43_decode_frame(void *frame_hdr, u8 *chunk_ptr, u8 *pal_out)
{
    FliFrameHdr fhdr;
    u8 *data;
    u8 tmp_pal[768];
    i16 i;

    memcpy(&fhdr, frame_hdr, sizeof(fhdr));
    g_vga_fb = g_screen_fb;
    for (i = 0; i < (i16)fhdr.chunks; i++) {
        u32 chunk_size = read_u32_le(chunk_ptr);
        u16 chunk_type = read_u16_le(chunk_ptr + 4);
        data = chunk_ptr + 6;
        switch (chunk_type) {
        case 11: /* FLI_COLOR */
            ovr00_fn_0bde(data, tmp_pal);
            plat_video_wait_vsync();
            memcpy(pal_out, tmp_pal, 0x300);
            ovr00_fn_01bf(pal_out, 0, 0x100);
            break;
        case 12: /* FLI_LC (line delta compression) */
            ovr00_fn_0af7(data, g_vga_fb);
            break;
        case 13: /* FLI_BLACK */
            ovr00_fn_0bc8(g_vga_fb, 0x7D00U);
            break;
        case 15: /* FLI_BRUN (byte-wise RLE full frame) */
            ovr00_fn_0aac(data, g_vga_fb, 200);
            break;
        case 16: /* FLI_COPY (uncompressed 64000-byte frame) */
            ovr00_fn_0bad(data, g_vga_fb, 0x7D00U);
            break;
        default:
            break;
        }
        chunk_ptr += chunk_size;
    }
    plat_video_present();
}

/* Read one FLI frame header + chunk payload from file_id into buf and decode it. */
void ovr43_read_frame(u8 *pal_out, i16 file_id, u8 *buf)
{
    FliFrameHdr frame_hdr;

    ovr17_read_file(file_id, &frame_hdr, 16UL);
    if (frame_hdr.magic != 0xF1FAU) {
        fatal_error(0x46);
    }
    frame_hdr.size -= 16UL;
    if (frame_hdr.size != 0UL) {
        ovr17_read_file(file_id, buf, frame_hdr.size);
        ovr43_decode_frame(&frame_hdr, buf, pal_out);
    }
}

/* Play a complete FLI stream from an open file handle at delay_ticks per frame.
 * Returns 0 if finished, 1 on Enter/mouse click, 2 on Esc or g_wait_aborted. */
u8 ovr43_play_stream(i16 file_id, u8 *pal_out, u8 delay_ticks)
{
    u32 start_tick;
    u8 aborted;
    FliHeader hdr;
    u16 key;
    u16 frame;

    ovr17_read_file(file_id, &hdr, 128UL);
    if (hdr.magic != 0xAF11U) {
        fatal_error(0x47);
    }
    g_fli_buf = ovr17_alloc(0x10400UL);
    ovr43_read_frame(pal_out, file_id, (u8 *)g_fli_buf);

    ovr08_clear_mouse_buttons();
    start_tick = plat_ticks();
    aborted = 0;

    for (frame = 0; frame < (u16)(hdr.frames - 1U); frame++) {
        for (;;) {
            if (plat_kbhit()) {
                key = ovr01_wait_debug_key();
                if (key == 0x011BU) {
                    aborted = 2;
                }
                if (key == 0x1C0DU) {
                    aborted = 1;
                }
            }
            if (ovr08_read_mouse_buttons() || g_wait_aborted) {
                aborted = 1;
                if (g_wait_aborted) {
                    aborted = 2;
                }
            }
            if (aborted >= 1U) {
                break;
            }
            if (ovr14_elapsed_ticks(start_tick) >= (u32)delay_ticks) {
                start_tick = plat_ticks();
                break;
            }
        }
        if (aborted >= 1U) {
            break;
        }
        ovr43_read_frame(pal_out, file_id, (u8 *)g_fli_buf);
    }

    g_vga_fb = g_screen_fb;
    ovr17_free(g_fli_buf);
    g_fli_buf = NULL;
    return aborted;
}

/* Seek into STRONG.DAT to an embedded FLI resource and play it. */
u8 ovr43_play_fli(DatEntry *entry, u8 *pal, i16 delay_ticks)
{
    ovr17_seek_file((i16)g_dat_fd, entry->offset);
    return ovr43_play_stream((i16)g_dat_fd, pal, (u8)delay_ticks);
}

/* Open an external intro FLI file by resource ID and play it at 4 ticks/frame. */
u8 ovr43_play_intro_anim(i16 res_id, u8 *pal)
{
    int fid;
    u8 ret;

    fid = ovr17_open_file(res_id);
    if (fid < 0 || g_file_handles[fid] < 0) {
        return 1;
    }
    ret = ovr43_play_stream((i16)fid, pal, 4);
    ovr17_close_file((i16)fid);
    return ret;
}
