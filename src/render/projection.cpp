/*
 * projection.cpp: Terrain3DRenderer isometric 3D & minimap projection LUTs
 *                 and monochrome color remap LUT builders.
 */
#include <cstdio>

#include "renderer.hpp"

namespace stronghold {

/* Precompute isometric viewport (432 squares) & minimap (36 squares) LUTs */
void Terrain3DRenderer::build_proj_tables()
{
    static constexpr u8 scales[10] = { 16, 12, 6, 4, 2, 1, 1, 1, 1, 1 };
    i16 row;
    u16 w_top, w_bot, half_top, half_bot;
    i16 xl, xr, yl, yr, col_l, col_r;

    hud_.proj_sq_count = 0U;
    for (row = 8; row >= 0; row--) {
        hud_.proj_row_start[row] = hud_.proj_sq_count;

        w_top = static_cast<u16>((static_cast<u16>(scales[row]) * 0x30U) / 16U);
        w_bot = static_cast<u16>((static_cast<u16>(scales[row + 1]) * 0x30U) / 16U);

        hud_.proj_y_bot[row] = static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row + 1]) +
                                                static_cast<i16>((static_cast<u16>(scales[row + 1]) * 0x38U) / 16U));
        hud_.proj_y_top[row] = static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) +
                                                static_cast<i16>((static_cast<u16>(scales[row]) * 0x38U) / 16U));

        half_top = static_cast<u16>((static_cast<u16>(scales[row]) * 0x27U) / 16U);
        half_bot = static_cast<u16>((static_cast<u16>(scales[row + 1]) * 0x27U) / 16U);

        xl    = static_cast<i16>(0x75 - static_cast<i16>(half_top));
        col_l = 0;
        for (yl = static_cast<i16>(0x75 - static_cast<i16>(half_bot));
             (yl - static_cast<i16>(w_bot)) + static_cast<i16>(half_bot) + static_cast<i16>(w_bot) > 11;
             yl = static_cast<i16>(yl - static_cast<i16>(w_bot))) {
            xl = static_cast<i16>(xl - static_cast<i16>(w_top));
            col_l--;
        }
        hud_.proj_min_col[row] = col_l;

        xr    = static_cast<i16>(0x75 - static_cast<i16>(half_top));
        col_r = 0;
        for (yr = static_cast<i16>(0x75 - static_cast<i16>(half_bot));
             static_cast<i16>(w_bot) + yr + static_cast<i16>(half_bot) < 223;
             yr = static_cast<i16>(yr + static_cast<i16>(w_bot))) {
            xr = static_cast<i16>(xr + static_cast<i16>(w_top));
            col_r++;
        }
        hud_.proj_max_col[row] = col_r;

        while (col_l < 0 || col_r >= 0) {
            if (col_l < 0) {
                if (hud_.proj_sq_count > 0x1AFU) {
                    assets_.fatal_error(7);
                }
                hud_.proj_sq_y1[hud_.proj_sq_count]   = static_cast<i16>(yl + static_cast<i16>(half_bot));
                hud_.proj_sq_y2[hud_.proj_sq_count]   = static_cast<i16>(hud_.proj_sq_y1[hud_.proj_sq_count] + static_cast<i16>(w_bot));
                hud_.proj_sq_x1[hud_.proj_sq_count]   = static_cast<i16>(xl + static_cast<i16>(half_top));
                hud_.proj_sq_x2[hud_.proj_sq_count]   = static_cast<i16>(hud_.proj_sq_x1[hud_.proj_sq_count] + static_cast<i16>(w_top));
                hud_.proj_sq_col[hud_.proj_sq_count]  = col_l;
                hud_.proj_sq_side[hud_.proj_sq_count] = (col_l < -1) ? 0U : 1U;
                hud_.proj_sq_count++;
                xl = static_cast<i16>(xl + static_cast<i16>(w_top));
                yl = static_cast<i16>(yl + static_cast<i16>(w_bot));
                col_l++;
            }
            if (col_r >= 0) {
                if (hud_.proj_sq_count > 0x1AFU) {
                    assets_.fatal_error(7);
                }
                hud_.proj_sq_y1[hud_.proj_sq_count]   = static_cast<i16>(yr + static_cast<i16>(half_bot));
                hud_.proj_sq_y2[hud_.proj_sq_count]   = static_cast<i16>(hud_.proj_sq_y1[hud_.proj_sq_count] + static_cast<i16>(w_bot));
                hud_.proj_sq_x1[hud_.proj_sq_count]   = static_cast<i16>(xr + static_cast<i16>(half_top));
                hud_.proj_sq_x2[hud_.proj_sq_count]   = static_cast<i16>(hud_.proj_sq_x1[hud_.proj_sq_count] + static_cast<i16>(w_top));
                hud_.proj_sq_col[hud_.proj_sq_count]  = col_r;
                hud_.proj_sq_side[hud_.proj_sq_count] = (col_r < 1) ? 1U : 2U;
                hud_.proj_sq_count++;
                xr = static_cast<i16>(xr - static_cast<i16>(w_top));
                yr = static_cast<i16>(yr - static_cast<i16>(w_bot));
                col_r--;
            }
        }
        hud_.proj_row_end[row] = hud_.proj_sq_count;
    }

    if (hud_.proj_sq_count != 0x1B0U) {
        std::printf("NEW MAXSQUARE %u \r", static_cast<unsigned>(hud_.proj_sq_count));
    }

    /* Minimap 3-row perspective projection table (36 squares) */
    hud_.mini_sq_count = 0U;
    for (row = 2; row >= 0; row--) {
        hud_.mini_row_start[row] = hud_.mini_sq_count;

        w_top = static_cast<u16>((static_cast<u16>(scales[row])     * 0x30U) / 0x30U);
        w_bot = static_cast<u16>((static_cast<u16>(scales[row + 1]) * 0x30U) / 0x30U);

        hud_.mini_y_bot[row] = static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row + 1]) +
                                                static_cast<i16>((static_cast<u16>(scales[row + 1]) * 0x3CU) / 0x30U));
        hud_.mini_y_top[row] = static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) +
                                                static_cast<i16>((static_cast<u16>(scales[row]) * 0x3CU) / 0x30U));

        half_top = static_cast<u16>((static_cast<u16>(scales[row])     * 0x27U) / 0x30U);
        half_bot = static_cast<u16>((static_cast<u16>(scales[row + 1]) * 0x27U) / 0x30U);

        xr    = static_cast<i16>(0x111 - static_cast<i16>(half_top));
        col_l = 0;
        for (yr = static_cast<i16>(0x111 - static_cast<i16>(half_bot));
             (yr - static_cast<i16>(w_bot)) + static_cast<i16>(half_bot) + static_cast<i16>(w_bot) > 0xEE;
             yr = static_cast<i16>(yr - static_cast<i16>(w_bot))) {
            xr = static_cast<i16>(xr - static_cast<i16>(w_top));
            col_l--;
        }
        for (; col_l < 0; col_l++) {
            if (hud_.mini_sq_count > 0x23U) {
                assets_.fatal_error(8);
            }
            hud_.mini_sq_y1[hud_.mini_sq_count]   = static_cast<i16>(yr + static_cast<i16>(half_bot));
            hud_.mini_sq_y2[hud_.mini_sq_count]   = static_cast<i16>(hud_.mini_sq_y1[hud_.mini_sq_count] + static_cast<i16>(w_bot));
            hud_.mini_sq_x1[hud_.mini_sq_count]   = static_cast<i16>(xr + static_cast<i16>(half_top));
            hud_.mini_sq_x2[hud_.mini_sq_count]   = static_cast<i16>(hud_.mini_sq_x1[hud_.mini_sq_count] + static_cast<i16>(w_top));
            hud_.mini_sq_col[hud_.mini_sq_count]  = col_l;
            hud_.mini_sq_side[hud_.mini_sq_count] = (col_l < -1) ? 0U : 1U;
            hud_.mini_sq_count++;
            xr = static_cast<i16>(xr + static_cast<i16>(w_top));
            yr = static_cast<i16>(yr + static_cast<i16>(w_bot));
        }

        xr    = static_cast<i16>(0x111 - static_cast<i16>(half_top));
        col_r = 0;
        for (yr = static_cast<i16>(0x111 - static_cast<i16>(half_bot));
             static_cast<i16>(w_bot) + yr + static_cast<i16>(half_bot) < 0x135;
             yr = static_cast<i16>(yr + static_cast<i16>(w_bot))) {
            xr = static_cast<i16>(xr + static_cast<i16>(w_top));
            col_r++;
        }
        for (; col_r >= 0; col_r--) {
            if (hud_.mini_sq_count > 0x23U) {
                assets_.fatal_error(8);
            }
            hud_.mini_sq_y1[hud_.mini_sq_count]   = static_cast<i16>(yr + static_cast<i16>(half_bot));
            hud_.mini_sq_y2[hud_.mini_sq_count]   = static_cast<i16>(hud_.mini_sq_y1[hud_.mini_sq_count] + static_cast<i16>(w_bot));
            hud_.mini_sq_x1[hud_.mini_sq_count]   = static_cast<i16>(xr + static_cast<i16>(half_top));
            hud_.mini_sq_x2[hud_.mini_sq_count]   = static_cast<i16>(hud_.mini_sq_x1[hud_.mini_sq_count] + static_cast<i16>(w_top));
            hud_.mini_sq_col[hud_.mini_sq_count]  = col_r;
            hud_.mini_sq_side[hud_.mini_sq_count] = (col_r < 1) ? 1U : 2U;
            hud_.mini_sq_count++;
            xr = static_cast<i16>(xr - static_cast<i16>(w_top));
            yr = static_cast<i16>(yr - static_cast<i16>(w_bot));
        }
        hud_.mini_row_end[row] = hud_.mini_sq_count;
    }

    if (hud_.mini_sq_count != 0x24U) {
        std::printf("NEW SMAXSQUARE %u \r", static_cast<unsigned>(hud_.mini_sq_count));
    }
}

/* Build 256-byte monochrome/shading color remap table from palette */
void Terrain3DRenderer::build_remap_lut()
{
    static constexpr u8 ramp[12] = { 1, 223, 222, 221, 2, 3, 4, 5, 6, 7, 8, 0 };

    if (!hud_.remap_lut) {
        hud_.remap_lut.reset(assets_, static_cast<u8 *>(assets_.alloc(256UL)));
    }

    u8 *pal = static_cast<u8 *>(assets_.load(assets_.pal_entry));
    hud_.remap_lut[0] = 0U;

    for (i16 i = 1; i < 256; i++) {
        u16 max_c = pal[i * 3];
        if (pal[i * 3 + 1] > max_c) max_c = pal[i * 3 + 1];
        if (pal[i * 3 + 2] > max_c) max_c = pal[i * 3 + 2];
        hud_.remap_lut[static_cast<size_t>(i)] = ramp[(max_c * 11U) >> 6];
    }
}

} // namespace stronghold
