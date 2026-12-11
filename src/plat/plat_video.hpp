#pragma once

#include "types.hpp"

namespace stronghold {

constexpr u32 kScreenFbSize = 64000U;

/* Screen/target rectangle + flat framebuffer pointer (replaces 16-bit RectSeg) */
struct RectBuf {
    i16 x1;
    i16 y1;
    i16 x2;
    i16 y2;
    u8 *fb;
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
};

} // namespace stronghold
