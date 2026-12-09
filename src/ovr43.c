/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * OVR_43 - Autodesk Animator (.FLI) Video Player
 *
 * Reconstructed C source for Borland C++ 3.1 (-ml -2 -Y -G).
 * Original overlay size: 938 bytes (5 functions, 2 thunks).
 */

#include <dos.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* FLI file header (128 bytes) */
typedef struct {
    dword size;
    word  magic;      /* 0xAF11 */
    word  frames;
    word  width;
    word  height;
    word  depth;
    word  flags;
    word  speed;
    byte  reserved[112];
} FliHeader;

/* FLI frame header (16 bytes) */
typedef struct {
    dword size;
    word  magic;      /* 0xF1FA */
    word  chunks;
    byte  reserved[8];
} FliFrameHdr;

/* FLI sub-chunk header (6 bytes) */
typedef struct {
    dword size;
    word  type;
} FliChunkHdr;

/*
 * Decode all sub-chunks in a single FLI frame directly into VGA Mode 13h
 * (0xA000:0000) and update pal_out on FLI_COLOR (11) chunks.
 *
 * Original address: OVR_43:0000
 */
void far ovr43_decode_frame(void far *frame_hdr, byte far *chunk_ptr, byte far *pal_out)
{
    FliChunkHdr far *hdr;
    byte far *data;
    byte tmp_pal[768];
    int i;

    g_vga_seg = VGA_SEG;
    for (i = 0; i < (int)((FliFrameHdr far *)frame_hdr)->chunks; i++) {
        hdr = (FliChunkHdr far *)chunk_ptr;
        data = chunk_ptr + 6;
        switch (hdr->type) {
            case 11: /* FLI_COLOR */
                ovr00_fn_0bde(data, tmp_pal);
                ovr00_vga_wait_vsync();
                memcpy(pal_out, tmp_pal, 0x300);
                ovr00_fn_01bf(pal_out, 0, 0x100);
                break;
            case 12: /* FLI_LC (line delta compression) */
                ovr00_fn_0af7(data, MK_FP(g_vga_seg, 0));
                break;
            case 13: /* FLI_BLACK */
                ovr00_fn_0bc8(MK_FP(g_vga_seg, 0), 0x7D00U);
                break;
            case 15: /* FLI_BRUN (byte-wise RLE full frame) */
                ovr00_fn_0aac(data, MK_FP(g_vga_seg, 0), 200);
                break;
            case 16: /* FLI_COPY (uncompressed 64000-byte frame) */
                ovr00_fn_0bad(data, MK_FP(g_vga_seg, 0), 0x7D00U);
                break;
        }
        chunk_ptr = (byte far *)ovr00_fn_0b94(chunk_ptr + (word)hdr->size);
    }
}

/*
 * Read one FLI frame header + chunk payload from file_id into buf and decode it.
 *
 * Original address: OVR_43:013a
 */
void far ovr43_read_frame(byte far *pal_out, int file_id, byte far *buf)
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

/*
 * Play a complete FLI stream from an open file handle at delay_ticks per frame.
 * Returns 0 if finished, 1 on Enter/mouse click, 2 on Esc or g_wait_aborted.
 *
 * Original address: OVR_43:01a9
 */
byte far ovr43_play_stream(int file_id, byte far *pal_out, byte delay_ticks)
{
    dword start_tick;
    byte aborted;
    FliHeader hdr;
    word key;
    word frame;

    ovr17_read_file(file_id, &hdr, 128UL);
    if (hdr.magic != 0xAF11U) {
        fatal_error(0x47);
    }
    g_fli_buf = ovr17_alloc(0xFA0FUL);
    ovr43_read_frame(pal_out, file_id, (byte far *)g_fli_buf);

    ovr08_clear_mouse_buttons();
    start_tick = *g_bios_ticks;
    aborted = 0;

    for (frame = 0; frame < (word)(hdr.frames - 1U); frame++) {
        for (;;) {
            if (ovr00_kbhit()) {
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
            if (aborted >= 1) {
                break;
            }
            if (ovr14_elapsed_ticks(start_tick) >= (dword)delay_ticks) {
                start_tick = *g_bios_ticks;
                break;
            }
        }
        if (aborted >= 1) {
            break;
        }
        ovr43_read_frame(pal_out, file_id, (byte far *)g_fli_buf);
    }

    g_vga_seg = VGA_SEG;
    ovr17_free(g_fli_buf);
    return aborted;
}

/*
 * Seek into STRONG.DAT to an embedded FLI resource and play it.
 *
 * Original address: OVR_43:0322 (thunk 00)
 */
byte far ovr43_play_fli(DatEntry far *entry, byte far *pal, int delay_ticks)
{
    ovr17_seek_file(g_dat_fd, entry->offset);
    return ovr43_play_stream(g_dat_fd, pal, (byte)delay_ticks);
}

/*
 * Open an external intro FLI file by resource ID and play it at 4 ticks/frame.
 *
 * Original address: OVR_43:035f (thunk 01)
 */
byte far ovr43_play_intro_anim(int res_id, byte far *pal)
{
    int fid;
    byte ret;

    fid = ovr17_open_file(res_id);
    if (g_file_handles[fid] < 0) {
        return 1;
    }
    ret = ovr43_play_stream(fid, pal, 4);
    ovr17_close_file(fid);
    return ret;
}
