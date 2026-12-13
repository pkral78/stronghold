#pragma once

/*
 * fli_player.hpp: Interactive Autodesk Animator (.FLI) video player & skip loop.
 */

#include "types.hpp"
#include "asset_types.hpp"
#include "asset_store.hpp"

namespace stronghold {

class UiController;

class FliPlayer {
public:
    explicit FliPlayer(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~FliPlayer() = default;

    FliPlayer(const FliPlayer &) = delete;
    FliPlayer &operator=(const FliPlayer &) = delete;
    FliPlayer(FliPlayer &&) = delete;
    FliPlayer &operator=(FliPlayer &&) = delete;

    void decode_frame(void *frame_hdr, u8 *chunk_ptr, u8 *pal_out);
    void read_frame(u8 *pal_out, i16 file_id, u8 *buf);
    u8   play_stream(i16 file_id, u8 *pal_out, u8 delay_ticks);
    u8   play(DatEntry *entry, u8 *pal, i16 delay_ticks);
    u8   play_intro(i16 res_id, u8 *pal);

    u8  *buf() const noexcept { return fli_buf_.get(); }
    void alloc_buf(u32 size);
    void clear_buf() noexcept { fli_buf_.reset(); }

private:
    UiController       &ui_;
    ScopedAssetPtr<u8>  fli_buf_{};
};

} // namespace stronghold
