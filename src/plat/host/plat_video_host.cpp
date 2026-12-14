#include "plat_host.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace stronghold {

namespace {

constexpr i16 kWidth  = 320;
constexpr i16 kHeight = 200;

bool write_blob(const char *path, const void *data, size_t len)
{
    FILE *fp = std::fopen(path, "wb");
    bool ok;

    if (fp == nullptr) {
        return false;
    }
    ok = (std::fwrite(data, 1, len, fp) == len);
    if (std::fclose(fp) != 0) {
        ok = false;
    }
    return ok;
}

bool clamp_rect(i16 &x1, i16 &y1, i16 &x2, i16 &y2) noexcept
{
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 >= kWidth) {
        x2 = kWidth - 1;
    }
    if (y2 >= kHeight) {
        y2 = kHeight - 1;
    }
    return x1 <= x2 && y1 <= y2;
}

u32 expand_vga6(u8 c) noexcept
{
    const u32 v = static_cast<u32>(c & 0x3FU);
    return (v << 2) | (v >> 4);
}

u32 scale_rgb32(u32 rgb, u8 scale) noexcept
{
    if (scale == 255U) {
        return rgb & 0x00FFFFFFU;
    }
    if (scale == 0U) {
        return 0U;
    }
    const u32 s = static_cast<u32>(scale);
    const u32 r = (((rgb >> 16) & 0xFFU) * s + 127U) / 255U;
    const u32 g = (((rgb >> 8)  & 0xFFU) * s + 127U) / 255U;
    const u32 b = ((rgb         & 0xFFU) * s + 127U) / 255U;
    return (r << 16) | (g << 8) | b;
}

u32 alpha_blend_rgb32(u32 src_rgb, u8 alpha, u32 dst_rgb) noexcept
{
    if (alpha == 0U) {
        return dst_rgb;
    }
    if (alpha == 255U) {
        return src_rgb & 0x00FFFFFFU;
    }
    const u32 a = static_cast<u32>(alpha);
    const u32 inv_a = 255U - a;
    const u32 r = (((src_rgb >> 16) & 0xFFU) * a + ((dst_rgb >> 16) & 0xFFU) * inv_a + 128U) >> 8;
    const u32 g = (((src_rgb >> 8)  & 0xFFU) * a + ((dst_rgb >> 8)  & 0xFFU) * inv_a + 128U) >> 8;
    const u32 b = ((src_rgb         & 0xFFU) * a + (dst_rgb         & 0xFFU) * inv_a + 128U) >> 8;
    return (r << 16) | (g << 8) | b;
}

} // namespace

HostVideo::HostVideo()
    : truecolor_back_(kScreenFbSize, 0U)
    , truecolor_front_(kScreenFbSize, 0U)
    , rgb32_fb_(kScreenFbSize, 0U)
{
}

void HostVideo::set_mode(u8 mode)
{
    if (mode == 0x13U) {
        screen_fb_.fill(0);
        std::fill(truecolor_back_.begin(), truecolor_back_.end(), 0U);
        std::fill(truecolor_front_.begin(), truecolor_front_.end(), 0U);
        std::fill(rgb32_fb_.begin(), rgb32_fb_.end(), 0U);
    }
    tc_active_ = false;
    tc_x1_ = 0;
    tc_y1_ = 0;
    tc_x2_ = 0;
    tc_y2_ = 0;
    fade_scale_ = 255U;
    cursor_ = RgbaCursorView{};
    cursor_pixels_.clear();
    cursor_dirty_ = false;
    prev_cursor_ = ScreenRect{};
}

void HostVideo::set_palette_range(const u8 *rgb, u8 start, u16 count)
{
    if (rgb == nullptr || count == 0U) {
        return;
    }
    for (u16 i = 0U; i < count; i++) {
        const u8 idx = static_cast<u8>((start + i) & 0xFFU);
        const u32 src = static_cast<u32>(i) * 3U;
        const u32 dst = static_cast<u32>(idx) * 3U;
        const u8 r6 = rgb[src + 0U];
        const u8 g6 = rgb[src + 1U];
        const u8 b6 = rgb[src + 2U];
        palette_[dst + 0U] = r6;
        palette_[dst + 1U] = g6;
        palette_[dst + 2U] = b6;
        palette_lut32_[idx] = (expand_vga6(r6) << 16) | (expand_vga6(g6) << 8) | expand_vga6(b6);
    }
    palette_gen_++;
}

void HostVideo::set_palette(const u8 *rgb768)
{
    if (rgb768 == nullptr) {
        return;
    }
    set_palette_range(rgb768, 0U, 256U);
    fade_scale_ = 255U;
}

void HostVideo::wait_vsync()
{
}

void HostVideo::set_truecolor_enabled(bool enabled) noexcept
{
    tc_enabled_ = enabled;
    if (!enabled) {
        tc_active_ = false;
    }
}

void HostVideo::commit_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const size_t row_elems = static_cast<size_t>(x2 - x1 + 1);
    for (i16 y = y1; y <= y2; y++) {
        const size_t off = static_cast<size_t>(y) * static_cast<size_t>(kWidth) + static_cast<size_t>(x1);
        std::memcpy(truecolor_front_.data() + off, truecolor_back_.data() + off, row_elems * sizeof(u32));
    }
}

void HostVideo::set_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2, bool active) noexcept
{
    if (!active || !clamp_rect(x1, y1, x2, y2)) {
        tc_active_ = false;
        tc_x1_ = 0;
        tc_y1_ = 0;
        tc_x2_ = 0;
        tc_y2_ = 0;
        return;
    }
    tc_x1_ = x1;
    tc_y1_ = y1;
    tc_x2_ = x2;
    tc_y2_ = y2;
    tc_active_ = true;
}

void HostVideo::clear_truecolor_if_overlaps(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!tc_active_ || x1 > x2 || y1 > y2) {
        return;
    }
    const bool overlaps = !(x2 < tc_x1_ || x1 > tc_x2_ || y2 < tc_y1_ || y1 > tc_y2_);
    if (overlaps) {
        tc_active_ = false;
        tc_x1_ = 0;
        tc_y1_ = 0;
        tc_x2_ = 0;
        tc_y2_ = 0;
    }
}

void HostVideo::set_rgba_cursor(const RgbaCursorView &cursor) noexcept
{
    cursor_ = cursor;
    cursor_dirty_ = true;
    if (!cursor.visible || cursor.pixels == nullptr || cursor.width <= 0 || cursor.height <= 0) {
        cursor_.visible = false;
        cursor_.pixels = nullptr;
        cursor_pixels_.clear();
        return;
    }
    const size_t count = static_cast<size_t>(cursor.width) * static_cast<size_t>(cursor.height);
    cursor_pixels_.assign(cursor.pixels, cursor.pixels + count);
    cursor_.pixels = cursor_pixels_.data();
}

HostVideo::ScreenRect HostVideo::current_cursor_bounds() const noexcept
{
    ScreenRect r;
    if (!cursor_.visible || cursor_.pixels == nullptr || cursor_.width <= 0 || cursor_.height <= 0) {
        return r;
    }
    const i32 dx = static_cast<i32>(cursor_.x) - static_cast<i32>(cursor_.hot_x);
    const i32 dy = static_cast<i32>(cursor_.y) - static_cast<i32>(cursor_.hot_y);
    const i32 rx1 = (dx < 0) ? 0 : dx;
    const i32 ry1 = (dy < 0) ? 0 : dy;
    const i32 rx2_raw = dx + static_cast<i32>(cursor_.width) - 1;
    const i32 ry2_raw = dy + static_cast<i32>(cursor_.height) - 1;
    const i32 rx2 = (rx2_raw >= kWidth) ? (kWidth - 1) : rx2_raw;
    const i32 ry2 = (ry2_raw >= kHeight) ? (kHeight - 1) : ry2_raw;
    if (rx1 > rx2 || ry1 > ry2) {
        return r;
    }
    r.x1 = static_cast<i16>(rx1);
    r.y1 = static_cast<i16>(ry1);
    r.x2 = static_cast<i16>(rx2);
    r.y2 = static_cast<i16>(ry2);
    r.valid = true;
    return r;
}

void HostVideo::composite_bg_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const bool tc_on = tc_enabled_ && tc_active_;
    for (i16 y = y1; y <= y2; y++) {
        const bool y_in_tc = tc_on && (y >= tc_y1_ && y <= tc_y2_);
        const size_t row_base = static_cast<size_t>(y) * static_cast<size_t>(kWidth);
        for (i16 x = x1; x <= x2; x++) {
            const size_t off = row_base + static_cast<size_t>(x);
            const u8 idx = screen_fb_[off];
            if (y_in_tc && x >= tc_x1_ && x <= tc_x2_ && idx == kTrueColorSentinel) {
                rgb32_fb_[off] = scale_rgb32(truecolor_front_[off], fade_scale_);
            } else {
                rgb32_fb_[off] = palette_lut32_[idx];
            }
        }
    }
}

void HostVideo::blend_cursor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!cursor_.visible || cursor_.pixels == nullptr || !clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const i32 origin_x = static_cast<i32>(cursor_.x) - static_cast<i32>(cursor_.hot_x);
    const i32 origin_y = static_cast<i32>(cursor_.y) - static_cast<i32>(cursor_.hot_y);
    const i32 stride = static_cast<i32>(cursor_.width);
    for (i16 y = y1; y <= y2; y++) {
        const i32 sy = static_cast<i32>(y) - origin_y;
        if (sy < 0 || sy >= static_cast<i32>(cursor_.height)) {
            continue;
        }
        const size_t dst_row = static_cast<size_t>(y) * static_cast<size_t>(kWidth);
        const size_t src_row = static_cast<size_t>(sy) * static_cast<size_t>(stride);
        for (i16 x = x1; x <= x2; x++) {
            const i32 sx = static_cast<i32>(x) - origin_x;
            if (sx < 0 || sx >= stride) {
                continue;
            }
            const u32 argb = cursor_.pixels[src_row + static_cast<size_t>(sx)];
            const u8 alpha = static_cast<u8>((argb >> 24) & 0xFFU);
            if (alpha == 0U) {
                continue;
            }
            const u32 faded_src = scale_rgb32(argb, fade_scale_);
            const size_t off = dst_row + static_cast<size_t>(x);
            rgb32_fb_[off] = alpha_blend_rgb32(faded_src, alpha, rgb32_fb_[off]);
        }
    }
}

void HostVideo::present()
{
    present_count_++;
    composite_bg_rect(0, 0, kWidth - 1, kHeight - 1);
    const ScreenRect cur = current_cursor_bounds();
    if (cur.valid) {
        blend_cursor_rect(cur.x1, cur.y1, cur.x2, cur.y2);
    }
    prev_cursor_ = cur;
    cursor_dirty_ = false;
}

void HostVideo::present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
    present_count_++;
    const bool rect_valid = clamp_rect(x1, y1, x2, y2);
    if (rect_valid) {
        composite_bg_rect(x1, y1, x2, y2);
    }
    const ScreenRect cur = current_cursor_bounds();
    if (cursor_dirty_) {
        if (prev_cursor_.valid) {
            composite_bg_rect(prev_cursor_.x1, prev_cursor_.y1, prev_cursor_.x2, prev_cursor_.y2);
        }
        if (cur.valid) {
            composite_bg_rect(cur.x1, cur.y1, cur.x2, cur.y2);
            blend_cursor_rect(cur.x1, cur.y1, cur.x2, cur.y2);
        }
        prev_cursor_ = cur;
        cursor_dirty_ = false;
    } else if (cur.valid && rect_valid) {
        const i16 ix1 = (x1 > cur.x1) ? x1 : cur.x1;
        const i16 iy1 = (y1 > cur.y1) ? y1 : cur.y1;
        const i16 ix2 = (x2 < cur.x2) ? x2 : cur.x2;
        const i16 iy2 = (y2 < cur.y2) ? y2 : cur.y2;
        if (ix1 <= ix2 && iy1 <= iy2) {
            blend_cursor_rect(ix1, iy1, ix2, iy2);
        }
    }
}

void HostVideo::get_palette(u8 *out768) const
{
    if (out768 != nullptr) {
        std::memcpy(out768, palette_.data(), palette_.size());
    }
}

bool HostVideo::dump_frame(const char *vga_path, const char *pal_path) const
{
    if (vga_path != nullptr && !write_blob(vga_path, screen_fb_.data(), screen_fb_.size())) {
        return false;
    }
    if (pal_path != nullptr && !write_blob(pal_path, palette_.data(), palette_.size())) {
        return false;
    }
    return true;
}

bool HostVideo::dump_ppm(const char *ppm_path) const
{
    if (ppm_path == nullptr) {
        return false;
    }
    FILE *fp = std::fopen(ppm_path, "wb");
    if (fp == nullptr) {
        return false;
    }
    static constexpr char kHeader[] = "P6\n320 200\n255\n";
    bool ok = (std::fwrite(kHeader, 1U, sizeof(kHeader) - 1U, fp) == sizeof(kHeader) - 1U);
    if (ok) {
        std::vector<u8> rgb(static_cast<size_t>(kScreenFbSize) * 3U);
        for (size_t i = 0U; i < static_cast<size_t>(kScreenFbSize); i++) {
            const u32 px = rgb32_fb_[i];
            rgb[i * 3U + 0U] = static_cast<u8>((px >> 16) & 0xFFU);
            rgb[i * 3U + 1U] = static_cast<u8>((px >> 8)  & 0xFFU);
            rgb[i * 3U + 2U] = static_cast<u8>(px         & 0xFFU);
        }
        ok = (std::fwrite(rgb.data(), 1U, rgb.size(), fp) == rgb.size());
    }
    if (std::fclose(fp) != 0) {
        ok = false;
    }
    return ok;
}

} // namespace stronghold
