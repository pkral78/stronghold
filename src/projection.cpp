/*
 * projection.cpp: Isometric 3D & minimap projection LUTs, monochrome remap LUT,
 *                 seasonal palette unpacker, and main backdrop draw.
 */
#include <cstdio>
#include <cstring>

#include "strong.hpp"

namespace stronghold {

/* Draw main screen backdrop, HUD frame, overlay and bottom bar */
void app_draw_backdrop(GameApp &app)
{
    sprite_blit_rle(app, app.assets.backdrop_sprite, 0, app.screen_fb());
    sprite_blit_rle(app, app.assets.hud_frame_sprite, 0x09AFU, app.screen_fb());
    sprite_blit(app, app.assets.hud_overlay_sprite, 0, 0, &app.hud.screen_rect, 16, 0);
    if (app.config.suppress_msgs == 0) {
        sprite_blit_rle(app, app.assets.bottom_bar_sprite, 0xC51DU, app.screen_fb());
        app.hud.bottom_bar_mode = 0;
    }
    app.plat.video.present();
}

/* Precompute isometric viewport (432 squares) & minimap (36 squares) LUTs */
void world_build_proj_tables(GameApp &app)
{
    static constexpr u8 scales[10] = { 16, 12, 6, 4, 2, 1, 1, 1, 1, 1 };
    i16 row;
    u16 w_top, w_bot, half_top, half_bot;
    i16 xl, xr, yl, yr, col_l, col_r;

    app.hud.proj_sq_count = 0;
    for (row = 8; row >= 0; row--) {
        app.hud.proj_row_start[row] = app.hud.proj_sq_count;

        w_top = static_cast<u16>((static_cast<u16>(scales[row]) * 0x30U) / 16U);
        w_bot = static_cast<u16>((static_cast<u16>(scales[row + 1]) * 0x30U) / 16U);

        app.hud.proj_y_bot[row] = static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row + 1]) +
                                                   static_cast<i16>((static_cast<u16>(scales[row + 1]) * 0x38U) / 16U));
        app.hud.proj_y_top[row] = static_cast<i16>(static_cast<i16>(HudState::kProjYTbl[row]) +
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
        app.hud.proj_min_col[row] = col_l;

        xr    = static_cast<i16>(0x75 - static_cast<i16>(half_top));
        col_r = 0;
        for (yr = static_cast<i16>(0x75 - static_cast<i16>(half_bot));
             static_cast<i16>(w_bot) + yr + static_cast<i16>(half_bot) < 223;
             yr = static_cast<i16>(yr + static_cast<i16>(w_bot))) {
            xr = static_cast<i16>(xr + static_cast<i16>(w_top));
            col_r++;
        }
        app.hud.proj_max_col[row] = col_r;

        while (col_l < 0 || col_r >= 0) {
            if (col_l < 0) {
                if (app.hud.proj_sq_count > 0x1AFU) {
                    app.fatal_error(7);
                }
                app.hud.proj_sq_y1[app.hud.proj_sq_count]   = static_cast<i16>(yl + static_cast<i16>(half_bot));
                app.hud.proj_sq_y2[app.hud.proj_sq_count]   = static_cast<i16>(app.hud.proj_sq_y1[app.hud.proj_sq_count] + static_cast<i16>(w_bot));
                app.hud.proj_sq_x1[app.hud.proj_sq_count]   = static_cast<i16>(xl + static_cast<i16>(half_top));
                app.hud.proj_sq_x2[app.hud.proj_sq_count]   = static_cast<i16>(app.hud.proj_sq_x1[app.hud.proj_sq_count] + static_cast<i16>(w_top));
                app.hud.proj_sq_col[app.hud.proj_sq_count]  = col_l;
                app.hud.proj_sq_side[app.hud.proj_sq_count] = (col_l < -1) ? 0U : 1U;
                app.hud.proj_sq_count++;
                xl = static_cast<i16>(xl + static_cast<i16>(w_top));
                yl = static_cast<i16>(yl + static_cast<i16>(w_bot));
                col_l++;
            }
            if (col_r >= 0) {
                if (app.hud.proj_sq_count > 0x1AFU) {
                    app.fatal_error(7);
                }
                app.hud.proj_sq_y1[app.hud.proj_sq_count]   = static_cast<i16>(yr + static_cast<i16>(half_bot));
                app.hud.proj_sq_y2[app.hud.proj_sq_count]   = static_cast<i16>(app.hud.proj_sq_y1[app.hud.proj_sq_count] + static_cast<i16>(w_bot));
                app.hud.proj_sq_x1[app.hud.proj_sq_count]   = static_cast<i16>(xr + static_cast<i16>(half_top));
                app.hud.proj_sq_x2[app.hud.proj_sq_count]   = static_cast<i16>(app.hud.proj_sq_x1[app.hud.proj_sq_count] + static_cast<i16>(w_top));
                app.hud.proj_sq_col[app.hud.proj_sq_count]  = col_r;
                app.hud.proj_sq_side[app.hud.proj_sq_count] = (col_r < 1) ? 1U : 2U;
                app.hud.proj_sq_count++;
                xr = static_cast<i16>(xr - static_cast<i16>(w_top));
                yr = static_cast<i16>(yr - static_cast<i16>(w_bot));
                col_r--;
            }
        }
        app.hud.proj_row_end[row] = app.hud.proj_sq_count;
    }

    if (app.hud.proj_sq_count != 0x1B0U) {
        std::printf("NEW MAXSQUARE %u \r", static_cast<unsigned>(app.hud.proj_sq_count));
        input_wait_debug_key(app);
    }

    /* Minimap 3-row perspective projection table (36 squares) */
    app.hud.mini_sq_count = 0;
    for (row = 2; row >= 0; row--) {
        app.hud.mini_row_start[row] = app.hud.mini_sq_count;

        w_top = static_cast<u16>((static_cast<u16>(scales[row])     * 0x30U) / 0x30U);
        w_bot = static_cast<u16>((static_cast<u16>(scales[row + 1]) * 0x30U) / 0x30U);

        app.hud.mini_y_bot[row] = static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row + 1]) +
                                                   static_cast<i16>((static_cast<u16>(scales[row + 1]) * 0x3CU) / 0x30U));
        app.hud.mini_y_top[row] = static_cast<i16>(static_cast<i16>(HudState::kMiniYTbl[row]) +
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
            if (app.hud.mini_sq_count > 0x23U) {
                app.fatal_error(8);
            }
            app.hud.mini_sq_y1[app.hud.mini_sq_count]   = static_cast<i16>(yr + static_cast<i16>(half_bot));
            app.hud.mini_sq_y2[app.hud.mini_sq_count]   = static_cast<i16>(app.hud.mini_sq_y1[app.hud.mini_sq_count] + static_cast<i16>(w_bot));
            app.hud.mini_sq_x1[app.hud.mini_sq_count]   = static_cast<i16>(xr + static_cast<i16>(half_top));
            app.hud.mini_sq_x2[app.hud.mini_sq_count]   = static_cast<i16>(app.hud.mini_sq_x1[app.hud.mini_sq_count] + static_cast<i16>(w_top));
            app.hud.mini_sq_col[app.hud.mini_sq_count]  = col_l;
            app.hud.mini_sq_side[app.hud.mini_sq_count] = (col_l < -1) ? 0U : 1U;
            app.hud.mini_sq_count++;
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
            if (app.hud.mini_sq_count > 0x23U) {
                app.fatal_error(8);
            }
            app.hud.mini_sq_y1[app.hud.mini_sq_count]   = static_cast<i16>(yr + static_cast<i16>(half_bot));
            app.hud.mini_sq_y2[app.hud.mini_sq_count]   = static_cast<i16>(app.hud.mini_sq_y1[app.hud.mini_sq_count] + static_cast<i16>(w_bot));
            app.hud.mini_sq_x1[app.hud.mini_sq_count]   = static_cast<i16>(xr + static_cast<i16>(half_top));
            app.hud.mini_sq_x2[app.hud.mini_sq_count]   = static_cast<i16>(app.hud.mini_sq_x1[app.hud.mini_sq_count] + static_cast<i16>(w_top));
            app.hud.mini_sq_col[app.hud.mini_sq_count]  = col_r;
            app.hud.mini_sq_side[app.hud.mini_sq_count] = (col_r < 1) ? 1U : 2U;
            app.hud.mini_sq_count++;
            xr = static_cast<i16>(xr - static_cast<i16>(w_top));
            yr = static_cast<i16>(yr - static_cast<i16>(w_bot));
        }
        app.hud.mini_row_end[row] = app.hud.mini_sq_count;
    }

    if (app.hud.mini_sq_count != 0x24U) {
        std::printf("NEW SMAXSQUARE %u \r", static_cast<unsigned>(app.hud.mini_sq_count));
        input_wait_debug_key(app);
    }
}

/* Build 256-byte monochrome/shading color remap table from palette */
void world_build_remap_lut(GameApp &app)
{
    static constexpr u8 ramp[12] = { 1, 223, 222, 221, 2, 3, 4, 5, 6, 7, 8, 0 };

    if (app.hud.remap_lut == nullptr) {
        app.hud.remap_lut = static_cast<u8 *>(app.assets.alloc(256UL));
    }

    u8 *pal = static_cast<u8 *>(app.assets.load(app.assets.pal_entry));
    app.hud.remap_lut[0] = 0;

    for (i16 i = 1; i < 256; i++) {
        u16 max_c = pal[i * 3];
        if (pal[i * 3 + 1] > max_c) max_c = pal[i * 3 + 1];
        if (pal[i * 3 + 2] > max_c) max_c = pal[i * 3 + 2];
        app.hud.remap_lut[i] = ramp[(max_c * 11U) >> 6];
    }
}

/* Composite base 768-byte palette with seasonal sky & terrain tints */
DatEntry *season_unpack_palette(GameApp &app, void *src, u8 *pal_out)
{
    static constexpr u8 tints[3][45] = {
        {
             67, 139,  39,  63, 127,  47,  67, 115,  55,  67, 103,  59,  67,  95,  63,
            223, 163, 111, 207, 155, 111, 195, 151, 107, 179, 147, 103, 167, 139, 103,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        },
        {
            163, 179, 111, 147, 167, 111, 135, 155, 111, 127, 143, 111, 119, 131, 111,
            223, 195, 171, 207, 179, 155, 195, 167, 143, 179, 155, 131, 167, 143, 119,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        },
        {
            223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
            223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
            195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
        }
    };
    static constexpr u8 col_a[3] = { 34, 36, 63 };
    static constexpr u8 col_b[3] = { 41, 44, 63 };
    static constexpr u8 col_c[3] = { 63,  0,  0 };

    std::memmove(pal_out, src, 0x300);
    DatEntry *pal_entry = app.assets.season_pals[static_cast<u16>(app.world.season_idx) +
                                                 static_cast<u16>(app.world.cur_season)];
    void *season_pal = app.assets.load(pal_entry);
    std::memmove(pal_out + 0x1E0, season_pal, 0x90);
    std::memmove(pal_out + 0x2D0, tints[app.world.cur_season], 0x2D);
    if (!app.config.suppress_msgs) {
        std::memmove(pal_out + 0x2AC, col_a, 3);
        std::memmove(pal_out + 0x2AF, col_a, 3);
        std::memmove(pal_out + 0x2B2, col_b, 3);
        std::memmove(pal_out + 0x2B5, col_b, 3);
        std::memmove(pal_out + 0x2BE, col_c, 3);
    }
    for (u8 i = 0; i < 0x2DU; i++) {
        pal_out[0x2D0 + i] = static_cast<u8>(pal_out[0x2D0 + i] >> 2);
    }
    return pal_entry;
}

} // namespace stronghold
