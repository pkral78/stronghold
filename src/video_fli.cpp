/*
 * video_fli.c: Autodesk Animator (.FLI) video player.
 */
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
#include "endian.hpp"

namespace stronghold {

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

/* Decode all sub-chunks in a single FLI frame into g_screen_fb and update pal_out. */
void video_fli_decode_frame(GameApp &app, void *frame_hdr, u8 *chunk_ptr, u8 *pal_out)
{
    FliFrameHdr fhdr;
    u8 *data;
    u8 tmp_pal[768];
    i16 i;

    memcpy(&fhdr, frame_hdr, sizeof(fhdr));
    app.hud.vga_fb = app.screen_fb();
    for (i = 0; i < (i16)fhdr.chunks; i++) {
        u32 chunk_size = rd_u32_le(chunk_ptr);
        u16 chunk_type = rd_u16_le(chunk_ptr + 4);
        data = chunk_ptr + 6;
        switch (chunk_type) {
        case 11: /* FLI_COLOR */
            fli_decode_color(data, tmp_pal);
            app.plat.video.wait_vsync();
            memcpy(pal_out, tmp_pal, 0x300);
            gfx_set_palette_range(app.plat.video, pal_out, 0, 0x100);
            break;
        case 12: /* FLI_LC (line delta compression) */
            fli_decode_lc(data, app.hud.vga_fb);
            break;
        case 13: /* FLI_BLACK */
            fli_clear_words(app.hud.vga_fb, 0x7D00U);
            break;
        case 15: /* FLI_BRUN (byte-wise RLE full frame) */
            fli_decode_brun(data, app.hud.vga_fb, 200);
            break;
        case 16: /* FLI_COPY (uncompressed 64000-byte frame) */
            fli_copy_words(data, app.hud.vga_fb, 0x7D00U);
            break;
        default:
            break;
        }
        chunk_ptr += chunk_size;
    }
    app.plat.video.present();
}

/* Read one FLI frame header + chunk payload from file_id into buf and decode it. */
void video_fli_read_frame(GameApp &app, u8 *pal_out, i16 file_id, u8 *buf)
{
    FliFrameHdr frame_hdr;

    app.assets.read_file(file_id, &frame_hdr, 16UL);
    if (frame_hdr.magic != 0xF1FAU) {
        app.fatal_error(0x46);
    }
    frame_hdr.size -= 16UL;
    if (frame_hdr.size != 0UL) {
        app.assets.read_file(file_id, buf, frame_hdr.size);
        video_fli_decode_frame(app, &frame_hdr, buf, pal_out);
    }
}

/* Play a complete FLI stream from an open file handle at delay_ticks per frame.
 * Returns 0 if finished, 1 on Enter/mouse click, 2 on Esc or cursor.wait_aborted. */
u8 video_fli_play_stream(GameApp &app, i16 file_id, u8 *pal_out, u8 delay_ticks)
{
    u32 start_tick;
    u8 aborted;
    FliHeader hdr;
    u16 key;
    u16 frame;

    app.assets.read_file(file_id, &hdr, 128UL);
    if (hdr.magic != 0xAF11U) {
        app.fatal_error(0x47);
    }
    app.hud.fli_buf = app.assets.alloc(0x10400UL);
    video_fli_read_frame(app, pal_out, file_id, (u8 *)app.hud.fli_buf);

    app.cursor.clear_buttons();
    start_tick = app.plat.input.ticks();
    aborted = 0;

    for (frame = 0; frame < (u16)(hdr.frames - 1U); frame++) {
        for (;;) {
            if (app.plat.input.kbhit()) {
                key = input_wait_debug_key(app);
                if (to_key(key) == Key::Esc) {
                    aborted = 2;
                }
                if (to_key(key) == Key::Enter) {
                    aborted = 1;
                }
            }
            if (app.cursor.read_buttons() || app.cursor.wait_aborted) {
                aborted = 1;
                if (app.cursor.wait_aborted) {
                    aborted = 2;
                }
            }
            if (aborted >= 1U) {
                break;
            }
            if (sim_elapsed_ticks(app.engine, start_tick) >= (u32)delay_ticks) {
                start_tick = app.plat.input.ticks();
                break;
            }
            app.plat.input.idle();
        }
        if (aborted >= 1U) {
            break;
        }
        video_fli_read_frame(app, pal_out, file_id, (u8 *)app.hud.fli_buf);
    }

    app.hud.vga_fb = app.screen_fb();
    app.assets.free(app.hud.fli_buf);
    app.hud.fli_buf = NULL;
    return aborted;
}

/* Seek into STRONG.DAT to an embedded FLI resource and play it. */
u8 video_fli_play(GameApp &app, DatEntry *entry, u8 *pal, i16 delay_ticks)
{
    const i16 dat_fd = static_cast<i16>(app.assets.dat_fd());
    app.assets.seek_file(dat_fd, entry->offset);
    return video_fli_play_stream(app, dat_fd, pal, (u8)delay_ticks);
}

/* Open an external intro FLI file by resource ID and play it at 4 ticks/frame. */
u8 video_fli_play_intro(GameApp &app, i16 res_id, u8 *pal)
{
    int fid;
    u8 ret;

    fid = app.assets.open_file(res_id);
    if (fid < 0 || app.assets.file_handles[static_cast<size_t>(fid)] < 0) {
        return 1;
    }
    ret = video_fli_play_stream(app, (i16)fid, pal, 4);
    app.assets.close_file((i16)fid);
    return ret;
}

} // namespace stronghold
