#pragma once

#include "types.hpp"

namespace stronghold {

constexpr u32 kScreenFbSize = 64000U;
/* Verified empirically: 0 occurrences across all 3,196 sprites in original/STRONG.DAT,
 * absent from hud_.remap_lut, MouseCursor, fonts, dialogs, entities, and src/. */
constexpr u8 kTrueColorSentinel = 0xF9U;

struct RgbaCursorView {
    const u32 *pixels  = nullptr; /* 0xAARRGGBB (straight alpha) */
    i16        width   = 0;
    i16        height  = 0;
    i16        hot_x   = 0;
    i16        hot_y   = 0;
    i16        x       = 0;
    i16        y       = 0;
    bool       visible = false;
};

class IVideo {
public:
    virtual ~IVideo() = default;
    virtual void set_mode(u8 mode) = 0;
    virtual void set_palette(const u8 *rgb768) = 0;
    virtual void set_palette_range(const u8 *rgb, u8 start, u16 count) = 0;
    virtual void wait_vsync() = 0;
    virtual void present() = 0;
    virtual void present_rect(i16 x1, i16 y1, i16 x2, i16 y2) = 0;
    virtual u8  *screen_fb() = 0;
    virtual u8  *scratch_fb() = 0;

    /* True-Color 320x200 (0x00RRGGBB) viewport overlay contract */
    virtual void set_truecolor_enabled(bool enabled) noexcept { (void)enabled; }
    virtual bool supports_truecolor() const noexcept { return false; }
    virtual u32 *truecolor_back_fb() noexcept { return nullptr; }
    virtual void commit_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept {
        (void)x1; (void)y1; (void)x2; (void)y2;
    }
    virtual void set_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2, bool active) noexcept {
        (void)x1; (void)y1; (void)x2; (void)y2; (void)active;
    }
    virtual void clear_truecolor_if_overlaps(i16 x1, i16 y1, i16 x2, i16 y2) noexcept {
        (void)x1; (void)y1; (void)x2; (void)y2;
    }
    virtual void set_fade_scale(u8 scale_255) noexcept { (void)scale_255; }
    virtual const u32 *palette_lut32() const noexcept { return nullptr; }
    virtual u32 palette_generation() const noexcept { return 0U; }

    /* Hardware-style RGBA32 overlay cursor (composited onto 32-bit staging buffer in present()) */
    virtual void set_rgba_cursor(const RgbaCursorView &cursor) noexcept { (void)cursor; }
};

} // namespace stronghold
