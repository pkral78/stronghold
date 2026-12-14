#pragma once

/*
 * RgbaSprite: Tier-2 32-bit straight-alpha RGBA sprite (0xAARRGGBB)
 *             with zero-dependency 32-bit BGRA TGA loader and paletted converter.
 */

#include <vector>

#include "types.hpp"
#include "i_file_system.hpp"

namespace stronghold {

struct RgbaSprite {
    u16              width    = 0U;
    u16              height   = 0U;
    i16              anchor_x = 0;
    i16              anchor_y = 0;
    std::vector<u32> pixels{}; /* 0xAARRGGBB (straight alpha, A=0 transparent, A=255 opaque) */

    [[nodiscard]] bool empty() const noexcept
    {
        return width == 0U || height == 0U || pixels.empty();
    }

    static bool load_tga(IFileSystem &fs, const char *path, RgbaSprite &out);
    static RgbaSprite from_paletted_rect(const u8 *src, u16 w, u16 h, const u32 *pal_lut32,
                                         bool add_drop_shadow = false,
                                         i16 anchor_x = 0, i16 anchor_y = 0);
};

} // namespace stronghold
