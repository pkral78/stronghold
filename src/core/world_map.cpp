/*
 * world_map.cpp: Pure headless terrain slope/flatness/water queries on WorldMap
 *                plus stateless geometry sign and slope-shade helpers.
 */
#include "world_map.hpp"

namespace stronghold {

i16 geom_sign_i16(i16 val) noexcept
{
    if (val < 0) {
        return -1;
    }
    if (val == 0) {
        return 0;
    }
    return 1;
}

u8 gfx_slope_shade_b(u8 e1, u8 e2, u8 e3) noexcept
{
    /* Wrap (e3 + e1) to 8 bits before adding e2 so the shade band matches original arithmetic. */
    const u8 sum_lo = static_cast<u8>(e3 + e1);
    const u16 sum   = static_cast<u16>(sum_lo) + static_cast<u16>(e2);
    u8 band         = static_cast<u8>(sum >> 7);

    if (band > 2U) {
        band = 2U;
    }
    return static_cast<u8>(static_cast<u8>(band * 5U) + 0xF2U);
}

u8 WorldMap::water_mask(i16 x, i16 y) const noexcept
{
    return static_cast<u8>(flags(x, y) & 3U);
}

bool WorldMap::is_land(i16 x, i16 y) const noexcept
{
    if (!in_bounds(x, y) ||
        !in_bounds(static_cast<i16>(x + 1), y) ||
        !in_bounds(x, static_cast<i16>(y + 1))) {
        return false;
    }
    return elev_.at(x, y) != 0 &&
           elev_.at(static_cast<i16>(x + 1), y) != 0 &&
           elev_.at(x, static_cast<i16>(y + 1)) != 0;
}

i16 WorldMap::quad_elev_sum(i16 x, i16 y) const noexcept
{
    return static_cast<i16>(
        static_cast<i16>(elev_u8(x, y)) +
        static_cast<i16>(elev_u8(static_cast<i16>(x + 1), y)) +
        static_cast<i16>(elev_u8(x, static_cast<i16>(y + 1))) +
        static_cast<i16>(elev_u8(static_cast<i16>(x + 1), static_cast<i16>(y + 1))));
}

/*
 * Return true if tile (x, y) is dry land with front-edge elevation difference < 9.
 * Optionally writes classic flat_fail_reason code (1=water, 2=oob, 3=flat) to *out_fail_reason.
 */
bool WorldMap::is_flat(i16 x, i16 y, u16 *out_fail_reason) const noexcept
{
    if (x < 0 || y < 0 || x + 1 > kWidth - 1 || y + 1 > kHeight - 1) {
        if (out_fail_reason != nullptr) {
            *out_fail_reason = 2U;
        }
        return false;
    }

    if ((flags_.at(x, y) & 3U) == 0U &&
        (flags_.at(x, static_cast<i16>(y + 1)) & 3U) == 0U) {
        const i16 e1 = static_cast<i16>(elev_.at(x, static_cast<i16>(y + 1)));
        const i16 e2 = static_cast<i16>(elev_.at(static_cast<i16>(x + 1), static_cast<i16>(y + 1)));
        const i16 lo = (e2 < e1) ? e2 : e1;
        const i16 hi = (e2 > e1) ? e2 : e1;
        if (hi - lo < 9) {
            if (out_fail_reason != nullptr) {
                *out_fail_reason = 3U;
            }
            return true;
        }
        return false;
    }

    if (out_fail_reason != nullptr) {
        *out_fail_reason = 1U;
    }
    return false;
}

bool WorldMap::check_flat_area(i16 x, i16 y, i16 width, u16 *out_fail_reason) const noexcept
{
    for (i16 i = 0; i < width; i++) {
        if (!is_flat(static_cast<i16>(x + i), y, out_fail_reason)) {
            return false;
        }
    }
    return true;
}

/*
 * Classify tile (x, y) terrain slope/water type:
 * 0 = water, 1 = shoreline (adjacent to water), 2 = mountain/steep, 3 = hill, 4 = flat plains.
 */
u8 WorldMap::tile_slope_class(i16 x, i16 y) const noexcept
{
    const u16 f = flags(x, y);

    if ((f & 3U) != 0U) {
        return 0U;
    }

    const u16 neigh = static_cast<u16>(
        flags(static_cast<i16>(x - 1), static_cast<i16>(y - 1)) |
        flags(x,                       static_cast<i16>(y - 1)) |
        flags(static_cast<i16>(x + 1), static_cast<i16>(y - 1)) |
        flags(static_cast<i16>(x - 1), y)                       |
        flags(static_cast<i16>(x + 1), y)                       |
        flags(static_cast<i16>(x - 1), static_cast<i16>(y + 1)) |
        flags(x,                       static_cast<i16>(y + 1)) |
        flags(static_cast<i16>(x + 1), static_cast<i16>(y + 1)));
    if ((neigh & 3U) != 0U) {
        return 1U;
    }

    const u8 e_bl = elev_u8(x,                       static_cast<i16>(y + 1));
    const u8 e_br = elev_u8(static_cast<i16>(x + 1), static_cast<i16>(y + 1));
    const u8 e_tl = elev_u8(x,                       y);
    const u8 e_tr = elev_u8(static_cast<i16>(x + 1), y);

    u8 s1;
    u8 s2;
    if ((f & 4U) == 0U) {
        s1 = gfx_slope_shade_b(e_tl, e_tr, e_br);
        s2 = gfx_slope_shade_b(e_bl, e_br, e_tl);
    } else {
        s1 = gfx_slope_shade_b(e_tl, e_tr, e_bl);
        s2 = gfx_slope_shade_b(e_bl, e_br, e_tr);
    }

    if (s1 < 0xFAU && s2 < 0xFAU) {
        if (s1 < 0xF5U && s2 < 0xF5U) {
            return 2U;
        }
        return 3U;
    }
    return 4U;
}

} // namespace stronghold
