#pragma once

/*
 * Compile-time layout-parameterized 2D grids:
 *  - HeapGrid2D<T, W, H, Layout>: vector-backed 2D grid with compile-time
 *    RowMajor (y * W + x) or ColMajor (x * H + y) indexing and concept-constrained
 *    rectangle bitmask operations.
 *  - FixedGrid2D<T, W, H>: inline fixed-size 2D grid (std::array<std::array<T, W>, H>).
 */

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <span>
#include <vector>

#include "types.hpp"

namespace stronghold {

enum class GridLayout : u8 {
    RowMajor,
    ColMajor
};

template <typename T, i16 W, i16 H, GridLayout Layout = GridLayout::RowMajor>
class HeapGrid2D {
    static_assert(W > 0 && H > 0, "HeapGrid2D dimensions must be positive");

public:
    static constexpr i16        kWidth  = W;
    static constexpr i16        kHeight = H;
    static constexpr size_t     kSize   = static_cast<size_t>(W) * static_cast<size_t>(H);
    static constexpr GridLayout kLayout = Layout;

    HeapGrid2D() = default;

    void allocate(T init_val = T{})
    {
        data_.assign(kSize, init_val);
    }

    void fill(T val) noexcept
    {
        std::fill(data_.begin(), data_.end(), val);
    }

    void clear() noexcept
    {
        data_.clear();
    }

    [[nodiscard]] bool allocated() const noexcept
    {
        return data_.size() == kSize;
    }

    [[nodiscard]] static constexpr bool in_bounds(i16 x, i16 y) noexcept
    {
        return x >= 0 && x < W && y >= 0 && y < H;
    }

    [[nodiscard]] static constexpr i16 clamp_x(i16 x) noexcept
    {
        return (x < 0) ? 0 : ((x >= W) ? static_cast<i16>(W - 1) : x);
    }

    [[nodiscard]] static constexpr i16 clamp_y(i16 y) noexcept
    {
        return (y < 0) ? 0 : ((y >= H) ? static_cast<i16>(H - 1) : y);
    }

    [[nodiscard]] static constexpr size_t index_of(i16 x, i16 y) noexcept
    {
        if constexpr (Layout == GridLayout::RowMajor) {
            return static_cast<size_t>(y) * static_cast<size_t>(W) + static_cast<size_t>(x);
        } else {
            return static_cast<size_t>(x) * static_cast<size_t>(H) + static_cast<size_t>(y);
        }
    }

    [[nodiscard]] T &at(i16 x, i16 y) noexcept
    {
        return data_[index_of(x, y)];
    }

    [[nodiscard]] const T &at(i16 x, i16 y) const noexcept
    {
        return data_[index_of(x, y)];
    }

    [[nodiscard]] T &operator[](size_t idx) noexcept
    {
        return data_[idx];
    }

    [[nodiscard]] const T &operator[](size_t idx) const noexcept
    {
        return data_[idx];
    }

    [[nodiscard]] T *data() noexcept
    {
        return data_.data();
    }

    [[nodiscard]] const T *data() const noexcept
    {
        return data_.data();
    }

    [[nodiscard]] std::span<T> span() noexcept
    {
        return std::span<T>(data_);
    }

    [[nodiscard]] std::span<const T> span() const noexcept
    {
        return std::span<const T>(data_);
    }

    [[nodiscard]] static constexpr size_t size_bytes() noexcept
    {
        return kSize * sizeof(T);
    }

    void or_rect(i16 x1, i16 y1, i16 x2, i16 y2, T mask) noexcept
        requires (std::unsigned_integral<T> && Layout == GridLayout::RowMajor)
    {
        if (!allocated() || x2 < x1 || y2 < y1) {
            return;
        }
        if (x2 < 0 || x1 >= W || y2 < 0 || y1 >= H) {
            return;
        }
        if (x1 < 0) {
            x1 = 0;
        }
        if (y1 < 0) {
            y1 = 0;
        }
        if (x2 >= W) {
            x2 = static_cast<i16>(W - 1);
        }
        if (y2 >= H) {
            y2 = static_cast<i16>(H - 1);
        }

        for (i16 y = y1; y <= y2; y++) {
            T *row_ptr = data_.data() + static_cast<size_t>(y) * static_cast<size_t>(W);
            for (i16 x = x1; x <= x2; x++) {
                row_ptr[x] |= mask;
            }
        }
    }

    void and_rect(i16 x1, i16 y1, i16 x2, i16 y2, T mask) noexcept
        requires (std::unsigned_integral<T> && Layout == GridLayout::RowMajor)
    {
        if (!allocated() || x2 < x1 || y2 < y1) {
            return;
        }
        if (x2 < 0 || x1 >= W || y2 < 0 || y1 >= H) {
            return;
        }
        if (x1 < 0) {
            x1 = 0;
        }
        if (y1 < 0) {
            y1 = 0;
        }
        if (x2 >= W) {
            x2 = static_cast<i16>(W - 1);
        }
        if (y2 >= H) {
            y2 = static_cast<i16>(H - 1);
        }

        for (i16 y = y1; y <= y2; y++) {
            T *row_ptr = data_.data() + static_cast<size_t>(y) * static_cast<size_t>(W);
            for (i16 x = x1; x <= x2; x++) {
                row_ptr[x] &= mask;
            }
        }
    }

    bool operator==(const HeapGrid2D &other) const noexcept = default;

private:
    std::vector<T> data_;
};

template <typename T, size_t W, size_t H>
class FixedGrid2D {
    static_assert(W > 0U && H > 0U, "FixedGrid2D dimensions must be positive");

public:
    static constexpr size_t kWidth  = W;
    static constexpr size_t kHeight = H;

    FixedGrid2D() = default;

    void fill(T val) noexcept
    {
        for (auto &r : rows_) {
            r.fill(val);
        }
    }

    [[nodiscard]] static constexpr bool in_bounds(i16 x, i16 y) noexcept
    {
        return x >= 0 && static_cast<size_t>(x) < W &&
               y >= 0 && static_cast<size_t>(y) < H;
    }

    [[nodiscard]] T &at(i16 x, i16 y) noexcept
    {
        return rows_[static_cast<size_t>(y)][static_cast<size_t>(x)];
    }

    [[nodiscard]] const T &at(i16 x, i16 y) const noexcept
    {
        return rows_[static_cast<size_t>(y)][static_cast<size_t>(x)];
    }

    [[nodiscard]] std::span<T, W> row(size_t y) noexcept
    {
        return std::span<T, W>(rows_[y]);
    }

    [[nodiscard]] std::span<const T, W> row(size_t y) const noexcept
    {
        return std::span<const T, W>(rows_[y]);
    }

    [[nodiscard]] std::array<T, W> &operator[](size_t y) noexcept
    {
        return rows_[y];
    }

    [[nodiscard]] const std::array<T, W> &operator[](size_t y) const noexcept
    {
        return rows_[y];
    }

    [[nodiscard]] T *data() noexcept
    {
        return rows_[0].data();
    }

    [[nodiscard]] const T *data() const noexcept
    {
        return rows_[0].data();
    }

    bool operator==(const FixedGrid2D &other) const noexcept = default;

private:
    std::array<std::array<T, W>, H> rows_{};
};

} // namespace stronghold
