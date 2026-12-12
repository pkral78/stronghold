#pragma once

/*
 * Read-only query interface bridging viewport metrics, clock ticks, and
 * STRONG.DAT walk-frame strides without pulling HudState, IInput, or
 * AssetStore into core/.
 */

#include "types.hpp"

namespace stronghold {

class IViewQuery {
public:
    virtual ~IViewQuery() = default;

    /* Current sim/wall tick counter (classic: plat.input.ticks(); headless: synthetic clock) */
    virtual u32 current_ticks() const { return 0U; }

    /* Tile visibility inside 3D viewport (max_rows == 0 uses default full depth) */
    virtual bool is_tile_in_view(i16 x, i16 y, u8 max_rows = 0U) const
    {
        (void)x;
        (void)y;
        (void)max_rows;
        return false;
    }

    /* Battle terrain surface queries for ground entity movement */
    virtual u16  terrain_y_at(i16 col) const
    {
        (void)col;
        return 100U;
    }
    virtual bool terrain_land_at(i16 col) const
    {
        (void)col;
        return true;
    }
    virtual i8   terrain_slope_at(i16 col) const
    {
        (void)col;
        return 0;
    }

    /* Whether UI/render scaffold or sprite animations are actively playing */
    virtual bool any_visual_anim_active() const { return false; }

    /* Classic per-frame walk stride (frame[5] in STRONG.DAT); headless falls back to fallback_dx */
    virtual i8 anim_frame_dx(u8 unit_type, u8 anim_variant, u8 slot, u8 frame_num, i8 fallback_dx) const
    {
        (void)unit_type;
        (void)anim_variant;
        (void)slot;
        (void)frame_num;
        return fallback_dx;
    }

    /* Classic FX frame stride (fx_anim_table frame[5]); headless falls back to fallback_dx */
    virtual i8 fx_frame_dx(u8 fx_slot, u8 frame_num, i8 fallback_dx) const
    {
        (void)fx_slot;
        (void)frame_num;
        return fallback_dx;
    }

    /* Read-only view mode & camera anchor */
    virtual bool is_2d_map_view() const { return false; }
    virtual i16  camera_x() const { return 0; }
    virtual i16  camera_y() const { return 0; }
};

class HeadlessViewQuery : public IViewQuery {
public:
    u32 tick = 0U;
    u32 current_ticks() const override { return tick; }
};

} // namespace stronghold
