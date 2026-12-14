/*
 * fli_player.cpp: FliPlayer — interactive Autodesk Animator (.FLI) video player
 *                 & key/mouse skip loop.
 */
#include <cstring>

#include "fli_player.hpp"
#include "asset_store.hpp"
#include "endian.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "scope_guard.hpp"
#include "ui_controller.hpp"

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

void FliPlayer::alloc_buf(u32 size)
{
    fli_buf_.reset(ui_.assets(), static_cast<u8 *>(ui_.assets().alloc(size)));
}

/* Decode all sub-chunks in a single FLI frame into screen_fb and update pal_out. */
void FliPlayer::decode_frame(void *frame_hdr, u8 *chunk_ptr, u8 *pal_out)
{
    FliFrameHdr fhdr;
    std::memcpy(&fhdr, frame_hdr, sizeof(fhdr));
    ui_.hud().vga_fb = ui_.screen_fb();
    fli_decode_frame_chunks(ui_.plat().video, ui_.hud().vga_fb, fhdr.chunks, chunk_ptr, pal_out);
}

/* Read one FLI frame header + chunk payload from file_id into buf and decode it. */
void FliPlayer::read_frame(u8 *pal_out, i16 file_id, u8 *buf)
{
    FliFrameHdr frame_hdr;

    ui_.assets().read_file(file_id, &frame_hdr, 16UL);
    if (frame_hdr.magic != 0xF1FAU) {
        ui_.fatal_error(0x46);
    }
    frame_hdr.size -= 16UL;
    if (frame_hdr.size != 0UL) {
        ui_.assets().read_file(file_id, buf, frame_hdr.size);
        decode_frame(&frame_hdr, buf, pal_out);
    }
}

/* Play a complete FLI stream from an open file handle at delay_ticks per frame.
 * Returns 0 if finished, 1 on Enter/mouse click, 2 on Esc or cursor.wait_aborted. */
u8 FliPlayer::play_stream(i16 file_id, u8 *pal_out, u8 delay_ticks)
{
    FliHeader hdr;

    ui_.plat().video.set_truecolor_rect(0, 0, 0, 0, false);
    ui_.assets().read_file(file_id, &hdr, 128UL);
    if (hdr.magic != 0xAF11U) {
        ui_.fatal_error(0x47);
    }
    alloc_buf(0x10400UL);
    auto release_buf = make_scope_exit([this]() noexcept {
        fli_buf_.reset();
    });

    read_frame(pal_out, file_id, fli_buf_.get());

    ui_.cursor().clear_buttons();
    u32 start_tick = ui_.plat().input.ticks();
    u8 aborted = 0U;

    for (u16 frame = 0U; frame < static_cast<u16>(hdr.frames - 1U); frame++) {
        for (;;) {
            if (ui_.plat().input.kbhit()) {
                const u16 key = ui_.hud_input().wait_debug_key();
                if (to_key(key) == Key::Esc) {
                    aborted = 2U;
                }
                if (to_key(key) == Key::Enter) {
                    aborted = 1U;
                }
            }
            if (ui_.cursor().read_buttons() || ui_.cursor().wait_aborted) {
                aborted = (ui_.cursor().wait_aborted != 0U) ? 2U : 1U;
            }
            if (aborted >= 1U) {
                break;
            }
            if (ui_.engine().orders().elapsed_ticks(start_tick) >= static_cast<u32>(delay_ticks)) {
                start_tick = ui_.plat().input.ticks();
                break;
            }
            ui_.plat().input.idle();
        }
        if (aborted >= 1U) {
            break;
        }
        read_frame(pal_out, file_id, fli_buf_.get());
    }

    ui_.hud().vga_fb = ui_.screen_fb();
    fli_buf_.reset();
    return aborted;
}

/* Seek into STRONG.DAT to an embedded FLI resource and play it. */
u8 FliPlayer::play(DatEntry *entry, u8 *pal, i16 delay_ticks)
{
    const i16 dat_fd = static_cast<i16>(ui_.assets().dat_fd());
    ui_.assets().seek_file(dat_fd, entry->offset);
    return play_stream(dat_fd, pal, static_cast<u8>(delay_ticks));
}

/* Open an external intro FLI file by resource ID and play it at 4 ticks/frame. */
u8 FliPlayer::play_intro(i16 res_id, u8 *pal)
{
    const int fid = ui_.assets().open_file(res_id);
    if (fid < 0 || ui_.assets().file_handles[static_cast<size_t>(fid)] < 0) {
        return 1U;
    }
    const u8 ret = play_stream(static_cast<i16>(fid), pal, 4U);
    ui_.assets().close_file(static_cast<i16>(fid));
    return ret;
}

} // namespace stronghold
