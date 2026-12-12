/*
 * fli_player.cpp: Interactive Autodesk Animator (.FLI) video player &
 *                 key/mouse skip loop (split out of video_fli.cpp).
 */
#include <cstring>

#include "endian.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"

namespace stronghold {

namespace {

/* FLI file header (128 bytes) */
struct PACKED FliHeader {
    u32 size;
    u16 magic;      /* 0xAF11 */
    u16 frames;
    u16 width;
    u16 height;
    u16 depth;
    u16 flags;
    u16 speed;
    u8  reserved[110];
};
STATIC_ASSERT(sizeof(FliHeader) == 128, "FliHeader must be 128 bytes");

/* FLI frame header (16 bytes) */
struct PACKED FliFrameHdr {
    u32 size;
    u16 magic;      /* 0xF1FA */
    u16 chunks;
    u8  reserved[8];
};
STATIC_ASSERT(sizeof(FliFrameHdr) == 16, "FliFrameHdr must be 16 bytes");

} // namespace

/* Decode all sub-chunks in a single FLI frame into screen_fb and update pal_out. */
void video_fli_decode_frame(GameApp &app, void *frame_hdr, u8 *chunk_ptr, u8 *pal_out)
{
    FliFrameHdr fhdr;
    std::memcpy(&fhdr, frame_hdr, sizeof(fhdr));
    app.hud.vga_fb = app.screen_fb();
    fli_decode_frame_chunks(app.plat.video, app.hud.vga_fb, fhdr.chunks, chunk_ptr, pal_out);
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
    FliHeader hdr;

    app.assets.read_file(file_id, &hdr, 128UL);
    if (hdr.magic != 0xAF11U) {
        app.fatal_error(0x47);
    }
    app.hud.fli_buf = app.assets.alloc(0x10400UL);
    video_fli_read_frame(app, pal_out, file_id, static_cast<u8 *>(app.hud.fli_buf));

    app.cursor.clear_buttons();
    u32 start_tick = app.plat.input.ticks();
    u8 aborted = 0U;

    for (u16 frame = 0U; frame < static_cast<u16>(hdr.frames - 1U); frame++) {
        for (;;) {
            if (app.plat.input.kbhit()) {
                const u16 key = input_wait_debug_key(app);
                if (to_key(key) == Key::Esc) {
                    aborted = 2U;
                }
                if (to_key(key) == Key::Enter) {
                    aborted = 1U;
                }
            }
            if (app.cursor.read_buttons() || app.cursor.wait_aborted) {
                aborted = (app.cursor.wait_aborted != 0U) ? 2U : 1U;
            }
            if (aborted >= 1U) {
                break;
            }
            if (app.engine.orders().elapsed_ticks(start_tick) >= static_cast<u32>(delay_ticks)) {
                start_tick = app.plat.input.ticks();
                break;
            }
            app.plat.input.idle();
        }
        if (aborted >= 1U) {
            break;
        }
        video_fli_read_frame(app, pal_out, file_id, static_cast<u8 *>(app.hud.fli_buf));
    }

    app.hud.vga_fb = app.screen_fb();
    app.assets.free(app.hud.fli_buf);
    app.hud.fli_buf = nullptr;
    return aborted;
}

/* Seek into STRONG.DAT to an embedded FLI resource and play it. */
u8 video_fli_play(GameApp &app, DatEntry *entry, u8 *pal, i16 delay_ticks)
{
    const i16 dat_fd = static_cast<i16>(app.assets.dat_fd());
    app.assets.seek_file(dat_fd, entry->offset);
    return video_fli_play_stream(app, dat_fd, pal, static_cast<u8>(delay_ticks));
}

/* Open an external intro FLI file by resource ID and play it at 4 ticks/frame. */
u8 video_fli_play_intro(GameApp &app, i16 res_id, u8 *pal)
{
    const int fid = app.assets.open_file(res_id);
    if (fid < 0 || app.assets.file_handles[static_cast<size_t>(fid)] < 0) {
        return 1U;
    }
    const u8 ret = video_fli_play_stream(app, static_cast<i16>(fid), pal, 4U);
    app.assets.close_file(static_cast<i16>(fid));
    return ret;
}

} // namespace stronghold
