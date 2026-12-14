#pragma once

/*
 * WorldMap: Encapsulated 148x60 world map owning strictly private elevation
 * (RowMajor), flags (RowMajor), and object-index (ColMajor) HeapGrid2D layers,
 * hiding layout stride math behind clean (x, y) accessors and terrain queries.
 * Also declares stateless terrain/geometry helpers geom_sign_i16 & gfx_slope_shade_b.
 */

#include <cstddef>
#include <span>

#include "types.hpp"
#include "grid2d.hpp"

namespace stronghold {

/* Stateless geometry & terrain slope-shading helpers (src/core/world_map.cpp) */
i16 geom_sign_i16(i16 val) noexcept;
u8  gfx_slope_shade_b(u8 e1, u8 e2, u8 e3) noexcept;

class WorldMap {
public:
    static constexpr i16    kWidth  = 148; /* 0x94 */
    static constexpr i16    kHeight = 60;  /* 0x3C */
    static constexpr size_t kSize   = static_cast<size_t>(kWidth) * static_cast<size_t>(kHeight); /* 8880 */

    WorldMap() = default;

    void allocate()
    {
        elev_.allocate(0);
        flags_.allocate(0U);
        objs_.allocate(0U);
        terrain_generation_++;
    }

    void clear_all() noexcept
    {
        elev_.fill(0);
        flags_.fill(0U);
        objs_.fill(0U);
        terrain_generation_++;
    }

    void clear_flags_and_objs() noexcept
    {
        flags_.fill(0U);
        objs_.fill(0U);
    }

    [[nodiscard]] bool allocated() const noexcept
    {
        return elev_.allocated() && flags_.allocated() && objs_.allocated();
    }

    [[nodiscard]] static constexpr bool in_bounds(i16 x, i16 y) noexcept
    {
        return x >= 0 && x < kWidth && y >= 0 && y < kHeight;
    }

    [[nodiscard]] static constexpr i16 clamp_x(i16 x) noexcept
    {
        return HeapGrid2D<i8, kWidth, kHeight, GridLayout::RowMajor>::clamp_x(x);
    }

    [[nodiscard]] static constexpr i16 clamp_y(i16 y) noexcept
    {
        return HeapGrid2D<i8, kWidth, kHeight, GridLayout::RowMajor>::clamp_y(y);
    }

    /* Elevation (bounds-checked) */
    [[nodiscard]] i8 elev(i16 x, i16 y) const noexcept
    {
        return in_bounds(x, y) ? elev_.at(x, y) : static_cast<i8>(0);
    }

    [[nodiscard]] u8 elev_u8(i16 x, i16 y) const noexcept
    {
        return static_cast<u8>(elev(x, y));
    }

    void set_elev(i16 x, i16 y, i8 val) noexcept
    {
        if (in_bounds(x, y)) {
            elev_.at(x, y) = val;
            terrain_generation_++;
        }
    }

    /* Map flags (bounds-checked read/write + unchecked mutable ref + rect bitmask ops) */
    [[nodiscard]] u16 flags(i16 x, i16 y) const noexcept
    {
        return in_bounds(x, y) ? flags_.at(x, y) : 0U;
    }

    void set_flags(i16 x, i16 y, u16 val) noexcept
    {
        if (in_bounds(x, y)) {
            flags_.at(x, y) = val;
        }
    }

    [[nodiscard]] u16 &flags_mut(i16 x, i16 y) noexcept
    {
        return flags_.at(x, y);
    }

    void and_flags_rect(i16 x1, i16 y1, i16 x2, i16 y2, u16 mask) noexcept
    {
        flags_.and_rect(x1, y1, x2, y2, mask);
    }

    void or_flags_rect(i16 x1, i16 y1, i16 x2, i16 y2, u16 mask) noexcept
    {
        flags_.or_rect(x1, y1, x2, y2, mask);
    }

    /* Tile object index (hides GridLayout::ColMajor storage) */
    [[nodiscard]] u16 obj(i16 x, i16 y) const noexcept
    {
        return in_bounds(x, y) ? objs_.at(x, y) : 0U;
    }

    void set_obj(i16 x, i16 y, u16 val) noexcept
    {
        if (in_bounds(x, y)) {
            objs_.at(x, y) = val;
        }
    }

    /* Pure terrain queries (implemented in src/core/world_map.cpp) */
    [[nodiscard]] u8   water_mask(i16 x, i16 y) const noexcept;
    [[nodiscard]] bool is_land(i16 x, i16 y) const noexcept;
    [[nodiscard]] i16  quad_elev_sum(i16 x, i16 y) const noexcept;
    [[nodiscard]] u8   tile_slope_class(i16 x, i16 y) const noexcept;
    [[nodiscard]] bool is_flat(i16 x, i16 y, u16 *out_fail_reason = nullptr) const noexcept;
    [[nodiscard]] bool check_flat_area(i16 x, i16 y, i16 width, u16 *out_fail_reason = nullptr) const noexcept;

    /* Read-only scanline pointers for hot 2D map rendering */
    [[nodiscard]] const i8 *elev_row_ptr(i16 y) const noexcept
    {
        return elev_.data() + static_cast<size_t>(y) * static_cast<size_t>(kWidth);
    }

    [[nodiscard]] const u16 *flags_row_ptr(i16 y) const noexcept
    {
        return flags_.data() + static_cast<size_t>(y) * static_cast<size_t>(kWidth);
    }

    /* Monotonic terrain generation counter (excluded from operator==) */
    [[nodiscard]] u32 terrain_generation() const noexcept
    {
        return terrain_generation_;
    }

    void bump_terrain_generation() noexcept
    {
        terrain_generation_++;
    }

    /* Raw binary spans strictly for SaveSerializer exact SAVE.000 I/O */
    [[nodiscard]] std::span<i8>        raw_elev_span() noexcept        { terrain_generation_++; return elev_.span(); }
    [[nodiscard]] std::span<const i8>  raw_elev_span() const noexcept  { return elev_.span(); }
    [[nodiscard]] std::span<u16>       raw_flags_span() noexcept       { terrain_generation_++; return flags_.span(); }
    [[nodiscard]] std::span<const u16> raw_flags_span() const noexcept { return flags_.span(); }
    [[nodiscard]] std::span<u16>       raw_objs_span() noexcept        { return objs_.span(); }
    [[nodiscard]] std::span<const u16> raw_objs_span() const noexcept  { return objs_.span(); }

    bool operator==(const WorldMap &other) const noexcept
    {
        return elev_ == other.elev_ &&
               flags_ == other.flags_ &&
               objs_ == other.objs_;
    }

private:
    HeapGrid2D<i8,  kWidth, kHeight, GridLayout::RowMajor> elev_{};
    HeapGrid2D<u16, kWidth, kHeight, GridLayout::RowMajor> flags_{};
    HeapGrid2D<u16, kWidth, kHeight, GridLayout::ColMajor> objs_{};
    u32 terrain_generation_ = 1U;
};

} // namespace stronghold
