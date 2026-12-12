/*
 * terrain_query.cpp: Pure headless terrain slope/flatness queries, sign helper,
 *                    and map-flag rectangle bitmask operations.
 */
#include "sim.hpp"

namespace stronghold {

namespace {

constexpr i16 kMapW = 148;
constexpr i16 kMapH = 60;

void map_flags_rect_op(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask, bool is_or)
{
    if (flags == nullptr || x2 < x1 || y2 < y1) {
        return;
    }
    if (x2 < 0 || x1 >= kMapW || y2 < 0 || y1 >= kMapH) {
        return;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 >= kMapW) {
        x2 = kMapW - 1;
    }
    if (y2 >= kMapH) {
        y2 = kMapH - 1;
    }

    for (i16 y = y1; y <= y2; y++) {
        u16 *row = flags + static_cast<i32>(y) * kMapW;
        if (is_or) {
            for (i16 x = x1; x <= x2; x++) {
                row[x] |= mask;
            }
        } else {
            for (i16 x = x1; x <= x2; x++) {
                row[x] &= mask;
            }
        }
    }
}

} // namespace

i16 geom_sign_i16(i16 val)
{
    if (val < 0) {
        return -1;
    }
    if (val == 0) {
        return 0;
    }
    return 1;
}

u8 gfx_slope_shade_b(u8 e1, u8 e2, u8 e3)
{
    /* Wrap (e3 + e1) to 8 bits before adding e2 so the shade band matches original arithmetic. */
    u8 sum_lo = static_cast<u8>(e3 + e1);
    u16 sum   = static_cast<u16>(sum_lo) + static_cast<u16>(e2);
    u8 band   = static_cast<u8>(sum >> 7);

    if (band > 2U) {
        band = 2U;
    }
    return static_cast<u8>(static_cast<u8>(band * 5U) + 0xF2U);
}

void gfx_map_flags_or_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask)
{
    map_flags_rect_op(flags, x1, y1, x2, y2, mask, true);
}

void gfx_map_flags_and_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask)
{
    map_flags_rect_op(flags, x1, y1, x2, y2, mask, false);
}

/*
 * Pure read-only check: return 1 if tile (x, y) is dry land with front-edge elevation difference < 9.
 * Optionally writes the classic flat_fail_reason code (1=water, 2=oob, 3=flat) to *out_reason.
 */
u8 terrain_tile_is_flat(const WorldState &world, i16 x, i16 y, u16 *out_reason)
{
    i16 e1, e2;
    i16 lo, hi;

    if (x < 0 || y < 0 || x + 1 > 147 || y + 1 > 59) {
        if (out_reason != nullptr) {
            *out_reason = 2U;
        }
        return 0;
    }

    if ((world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)] & 3U) == 0 &&
        (world.map_flags[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)] & 3U) == 0) {
        e1 = static_cast<i16>(world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)]);
        e2 = static_cast<i16>(world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x) + 1]);
        lo = (e2 < e1) ? e2 : e1;
        hi = (e2 > e1) ? e2 : e1;
        if (hi - lo < 9) {
            if (out_reason != nullptr) {
                *out_reason = 3U;
            }
            return 1;
        }
        return 0;
    }

    if (out_reason != nullptr) {
        *out_reason = 1U;
    }
    return 0;
}

/*
 * Return 1 if tile (x, y) is dry land with front-edge elevation difference < 9.
 */
u8 render3d_tile_flat(GameEngine &engine, i16 x, i16 y)
{
    return terrain_tile_is_flat(engine.world(), x, y, &engine.world_mut().flat_fail_reason);
}

/*
 * Classify tile (x, y) terrain slope/water type:
 * 0 = water, 1 = shoreline (adjacent to water), 2 = mountain/steep, 3 = hill, 4 = flat plains.
 */
u8 terrain_tile_slope_class(const WorldState &world, i16 x, i16 y)
{
    u16 f = world.map_flags[static_cast<i32>(y) * 148 + static_cast<i32>(x)];
    u8 e_bl, e_br, e_tl, e_tr;
    u8 s1, s2;

    if (f & 3U) {
        return 0;
    }

    if ((world.map_flags[static_cast<i32>(y - 1) * 148 + static_cast<i32>(x) - 1] |
         world.map_flags[static_cast<i32>(y - 1) * 148 + static_cast<i32>(x)    ] |
         world.map_flags[static_cast<i32>(y - 1) * 148 + static_cast<i32>(x) + 1] |
         world.map_flags[static_cast<i32>(y)     * 148 + static_cast<i32>(x) - 1] |
         world.map_flags[static_cast<i32>(y)     * 148 + static_cast<i32>(x) + 1] |
         world.map_flags[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x) - 1] |
         world.map_flags[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)    ] |
         world.map_flags[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x) + 1]) & 3U) {
        return 1;
    }

    e_bl = static_cast<u8>(world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x)]);
    e_br = static_cast<u8>(world.map_elev[static_cast<i32>(y + 1) * 148 + static_cast<i32>(x) + 1]);
    e_tl = static_cast<u8>(world.map_elev[static_cast<i32>(y)     * 148 + static_cast<i32>(x)]);
    e_tr = static_cast<u8>(world.map_elev[static_cast<i32>(y)     * 148 + static_cast<i32>(x) + 1]);

    if ((f & 4U) == 0) {
        s1 = gfx_slope_shade_b(e_tl, e_tr, e_br);
        s2 = gfx_slope_shade_b(e_bl, e_br, e_tl);
    } else {
        s1 = gfx_slope_shade_b(e_tl, e_tr, e_bl);
        s2 = gfx_slope_shade_b(e_bl, e_br, e_tr);
    }

    if (s1 < 0xFA && s2 < 0xFA) {
        if (s1 < 0xF5 && s2 < 0xF5) {
            return 2;
        }
        return 3;
    }
    return 4;
}

u8 render3d_tile_slope_class(const GameEngine &engine, i16 x, i16 y)
{
    return terrain_tile_slope_class(engine.world(), x, y);
}

} // namespace stronghold
