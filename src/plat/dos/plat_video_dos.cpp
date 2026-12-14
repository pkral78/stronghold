#include "dos_platform.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif

#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <sys/farptr.h>
#include <sys/movedata.h>

namespace stronghold {

struct DosVideo::Buffers {
    std::vector<u32> truecolor_back_;
    std::vector<u32> truecolor_front_;
    std::vector<u32> lfb_staging_;
    std::vector<u8>  prev_screen_fb_;
    std::vector<u32> cursor_pixels_;
};

namespace {

constexpr i16 kWidth  = 320;
constexpr i16 kHeight = 200;

struct PACKED VbeInfoBlock {
    char sig[4];
    u16  version;
    u32  oem_string_ptr;
    u8   capabilities[4];
    u32  video_mode_ptr;
    u16  total_memory;
    u8   reserved[492];
};
STATIC_ASSERT(sizeof(VbeInfoBlock) == 512U, "VbeInfoBlock must be 512 bytes");
STATIC_ASSERT(offsetof(VbeInfoBlock, video_mode_ptr) == 14U, "VbeInfoBlock video_mode_ptr offset");

struct PACKED VbeModeInfo {
    u16 mode_attr;
    u8  win_a_attr;
    u8  win_b_attr;
    u16 win_granularity;
    u16 win_size;
    u16 win_a_seg;
    u16 win_b_seg;
    u32 win_func_ptr;
    u16 bytes_per_scan_line;
    u16 x_resolution;
    u16 y_resolution;
    u8  x_char_size;
    u8  y_char_size;
    u8  number_of_planes;
    u8  bits_per_pixel;
    u8  number_of_banks;
    u8  memory_model;
    u8  bank_size;
    u8  number_of_image_pages;
    u8  reserved_page;
    u8  red_mask_size;
    u8  red_field_pos;
    u8  green_mask_size;
    u8  green_field_pos;
    u8  blue_mask_size;
    u8  blue_field_pos;
    u8  rsvd_mask_size;
    u8  rsvd_field_pos;
    u8  direct_color_mode_info;
    u32 phys_base_ptr;
    u32 offscreen_mem_offset;
    u16 offscreen_mem_size;
    u8  reserved[206];
};
STATIC_ASSERT(sizeof(VbeModeInfo) == 256U, "VbeModeInfo must be 256 bytes");
STATIC_ASSERT(offsetof(VbeModeInfo, bytes_per_scan_line) == 0x10U, "VbeModeInfo pitch offset");
STATIC_ASSERT(offsetof(VbeModeInfo, x_resolution) == 0x12U, "VbeModeInfo x_res offset");
STATIC_ASSERT(offsetof(VbeModeInfo, bits_per_pixel) == 0x19U, "VbeModeInfo bpp offset");
STATIC_ASSERT(offsetof(VbeModeInfo, red_field_pos) == 0x20U, "VbeModeInfo red_field_pos offset");
STATIC_ASSERT(offsetof(VbeModeInfo, phys_base_ptr) == 0x28U, "VbeModeInfo phys_base_ptr offset");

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

void sync_prev_fb_rect(std::vector<u8> &prev, const std::array<u8, kScreenFbSize> &cur,
                       i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (prev.size() < kScreenFbSize || !clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const size_t row_len = static_cast<size_t>(x2 - x1 + 1);
    for (i16 y = y1; y <= y2; y++) {
        const size_t off = static_cast<size_t>(y) * static_cast<size_t>(kWidth) + static_cast<size_t>(x1);
        std::memcpy(prev.data() + off, cur.data() + off, row_len);
    }
}

bool query_vbe_mode(u16 mode, VbeModeInfo &out) noexcept
{
    VbeModeInfo mi{};
    dosmemput(&mi, sizeof(mi), __tb);

    __dpmi_regs r;
    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x4F01U;
    r.x.cx = mode;
    r.x.es = static_cast<u16>(__tb >> 4);
    r.x.di = static_cast<u16>(__tb & 0x0FUL);
    __dpmi_int(0x10, &r);
    if (r.x.ax != 0x004FU) {
        return false;
    }
    dosmemget(__tb, sizeof(mi), &mi);
    out = mi;
    return true;
}

bool is_suitable_lfb_mode(const VbeModeInfo &mi) noexcept
{
    return (mi.mode_attr & 0x80U) != 0U &&
           (mi.mode_attr & 0x19U) == 0x19U &&
           mi.x_resolution == 320U &&
           mi.y_resolution == 200U &&
           mi.bits_per_pixel == 32U &&
           mi.bytes_per_scan_line >= 1280U &&
           mi.red_mask_size == 8U &&
           mi.green_mask_size == 8U &&
           mi.blue_mask_size == 8U &&
           mi.red_field_pos <= 24U &&
           mi.green_field_pos <= 24U &&
           mi.blue_field_pos <= 24U &&
           mi.phys_base_ptr != 0U;
}

} // namespace

DosVideo::~DosVideo()
{
    if (vbe_active_) {
        set_mode(0x03U);
    } else {
        release_lfb();
    }
    delete bufs_;
    bufs_ = nullptr;
}

void DosVideo::release_lfb() noexcept
{
    if (lfb_selector_ >= 0) {
        __dpmi_free_ldt_descriptor(lfb_selector_);
        lfb_selector_ = -1;
    }
    if (lfb_mapped_) {
        __dpmi_meminfo mem{};
        mem.handle  = lfb_map_handle_;
        mem.size    = lfb_map_size_;
        mem.address = lfb_lin_addr_;
        __dpmi_free_physical_address_mapping(&mem);
        lfb_mapped_     = false;
        lfb_map_handle_ = 0U;
        lfb_lin_addr_   = 0U;
        lfb_map_size_   = 0U;
    }
    lfb_mode_   = 0U;
    vbe_active_ = false;
}

bool DosVideo::init_vbe_lfb()
{
    if (lfb_selector_ >= 0 && lfb_mapped_ && lfb_mode_ != 0U) {
        __dpmi_regs r;
        std::memset(&r, 0, sizeof(r));
        r.x.ax = 0x4F02U;
        r.x.bx = static_cast<u16>(lfb_mode_ | 0x4000U);
        __dpmi_int(0x10, &r);
        if (r.x.ax == 0x004FU) {
            vbe_active_ = true;
            return true;
        }
        release_lfb();
    } else if (lfb_selector_ >= 0 || lfb_mapped_) {
        release_lfb();
    }

    if (__tb_size < sizeof(VbeInfoBlock)) {
        return false;
    }

    VbeInfoBlock vbe{};
    std::memcpy(vbe.sig, "VBE2", 4U);
    dosmemput(&vbe, sizeof(vbe), __tb);

    __dpmi_regs r;
    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x4F00U;
    r.x.es = static_cast<u16>(__tb >> 4);
    r.x.di = static_cast<u16>(__tb & 0x0FUL);
    __dpmi_int(0x10, &r);
    if (r.x.ax != 0x004FU) {
        return false;
    }
    dosmemget(__tb, sizeof(vbe), &vbe);
    if (std::memcmp(vbe.sig, "VESA", 4U) != 0 || vbe.version < 0x0200U) {
        return false;
    }

    /* Copy the mode list out of real-mode memory before reusing __tb for AX=4F01h. */
    std::vector<u16> modes;
    if (vbe.video_mode_ptr != 0U) {
        const u32 mode_off = vbe.video_mode_ptr & 0xFFFFUL;
        const u32 mode_seg = vbe.video_mode_ptr >> 16;
        const u32 mode_lin = (mode_seg << 4) + mode_off;
        if (mode_lin >= 0x500UL && mode_lin < 0x100000UL) {
            for (u32 i = 0U; i < 256U; i++) {
                const u16 m = _farpeekw(_dos_ds, mode_lin + i * 2UL);
                if (m == 0xFFFFU) {
                    break;
                }
                modes.push_back(m);
            }
        }
    }

    u16 chosen_mode = 0U;
    VbeModeInfo chosen_mi{};
    for (u16 m : modes) {
        VbeModeInfo mi{};
        if (!query_vbe_mode(m, mi) || !is_suitable_lfb_mode(mi)) {
            continue;
        }
        if (m == 0x010FU) {
            chosen_mode = m;
            chosen_mi = mi;
            break;
        }
        if (chosen_mode == 0U) {
            chosen_mode = m;
            chosen_mi = mi;
        }
    }
    if (chosen_mode == 0U) {
        VbeModeInfo mi{};
        if (query_vbe_mode(0x010FU, mi) && is_suitable_lfb_mode(mi)) {
            chosen_mode = 0x010FU;
            chosen_mi = mi;
        }
    }
    if (chosen_mode == 0U) {
        return false;
    }

    const u32 lfb_bytes = static_cast<u32>(chosen_mi.bytes_per_scan_line) * static_cast<u32>(kHeight);
    const u32 map_size  = (lfb_bytes + 4095UL) & ~4095UL;

    __dpmi_meminfo mem{};
    mem.address = chosen_mi.phys_base_ptr;
    mem.size    = map_size;
    if (__dpmi_physical_address_mapping(&mem) != 0) {
        return false;
    }
    lfb_mapped_     = true;
    lfb_map_handle_ = static_cast<u32>(mem.handle);
    lfb_lin_addr_   = static_cast<u32>(mem.address);
    lfb_map_size_   = map_size;

    const int sel = __dpmi_allocate_ldt_descriptors(1);
    if (sel < 0) {
        release_lfb();
        return false;
    }
    lfb_selector_ = sel;

    if (__dpmi_set_segment_base_address(lfb_selector_, lfb_lin_addr_) != 0 ||
        __dpmi_set_segment_limit(lfb_selector_, lfb_map_size_ - 1UL) != 0) {
        release_lfb();
        return false;
    }

    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x4F02U;
    r.x.bx = static_cast<u16>(chosen_mode | 0x4000U);
    __dpmi_int(0x10, &r);
    if (r.x.ax != 0x004FU) {
        release_lfb();
        return false;
    }

    lfb_mode_    = chosen_mode;
    lfb_pitch_   = static_cast<u32>(chosen_mi.bytes_per_scan_line);
    r_shift_     = chosen_mi.red_field_pos;
    g_shift_     = chosen_mi.green_field_pos;
    b_shift_     = chosen_mi.blue_field_pos;
    fast_bgra32_ = (r_shift_ == 16U && g_shift_ == 8U && b_shift_ == 0U);
    vbe_active_  = true;

    if (bufs_ == nullptr) {
        bufs_ = new Buffers();
    }
    bufs_->truecolor_back_.assign(kScreenFbSize, 0U);
    bufs_->truecolor_front_.assign(kScreenFbSize, 0U);
    bufs_->lfb_staging_.assign(kScreenFbSize, 0U);
    bufs_->prev_screen_fb_.assign(kScreenFbSize, 0U);
    return true;
}

u32 DosVideo::pack_rgb32(u32 rgb) const noexcept
{
    if (fast_bgra32_) {
        return rgb & 0x00FFFFFFU;
    }
    const u32 r = (rgb >> 16) & 0xFFU;
    const u32 g = (rgb >> 8)  & 0xFFU;
    const u32 b = rgb         & 0xFFU;
    return (r << r_shift_) | (g << g_shift_) | (b << b_shift_);
}

u32 DosVideo::unpack_rgb32(u32 packed) const noexcept
{
    if (fast_bgra32_) {
        return packed & 0x00FFFFFFU;
    }
    const u32 r = (packed >> r_shift_) & 0xFFU;
    const u32 g = (packed >> g_shift_) & 0xFFU;
    const u32 b = (packed >> b_shift_) & 0xFFU;
    return (r << 16) | (g << 8) | b;
}

void DosVideo::sync_palette_lfb() noexcept
{
    if (fast_bgra32_) {
        std::memcpy(palette_lfb_.data(), palette_lut32_.data(), sizeof(palette_lfb_));
        return;
    }
    for (size_t i = 0U; i < 256U; i++) {
        palette_lfb_[i] = pack_rgb32(palette_lut32_[i]);
    }
}

void DosVideo::set_mode(u8 mode)
{
    tc_active_     = false;
    tc_x1_         = 0;
    tc_y1_         = 0;
    tc_x2_         = 0;
    tc_y2_         = 0;
    fade_scale_    = 255U;
    cursor_        = RgbaCursorView{};
    if (bufs_ != nullptr) {
        bufs_->cursor_pixels_.clear();
    }
    cursor_dirty_  = false;
    prev_cursor_   = ScreenRect{};
    tc_dirty_rect_ = ScreenRect{};
    palette_dirty_ = false;
    full_dirty_    = false;

    if (mode == 0x13U) {
        screen_fb_.fill(0);
        if (tc_enabled_ && init_vbe_lfb()) {
            std::fill(bufs_->truecolor_back_.begin(), bufs_->truecolor_back_.end(), 0U);
            std::fill(bufs_->truecolor_front_.begin(), bufs_->truecolor_front_.end(), 0U);
            std::fill(bufs_->lfb_staging_.begin(), bufs_->lfb_staging_.end(), 0U);
            std::fill(bufs_->prev_screen_fb_.begin(), bufs_->prev_screen_fb_.end(), 0U);
            sync_palette_lfb();
            palette_dirty_ = (palette_lfb_[0] != 0U);
            return;
        }
    }

    release_lfb();

    __dpmi_regs r;
    std::memset(&r, 0, sizeof(r));
    r.x.ax = static_cast<u16>(mode);
    __dpmi_int(0x10, &r);
    if (mode == 0x13U) {
        screen_fb_.fill(0);
    }
}

void DosVideo::set_palette_range(const u8 *rgb, u8 start, u16 count)
{
    if (rgb == nullptr || count == 0U) {
        return;
    }
    if (!vbe_active_) {
        outportb(0x3C8U, start);
        for (u16 i = 0U; i < count; i++) {
            const u32 base = static_cast<u32>(i) * 3U;
            outportb(0x3C9U, rgb[base + 0U]);
            outportb(0x3C9U, rgb[base + 1U]);
            outportb(0x3C9U, rgb[base + 2U]);
        }
    }
    for (u16 i = 0U; i < count; i++) {
        const u8  idx   = static_cast<u8>((start + i) & 0xFFU);
        const u32 src   = static_cast<u32>(i) * 3U;
        const u32 r8    = expand_vga6(rgb[src + 0U]);
        const u32 g8    = expand_vga6(rgb[src + 1U]);
        const u32 b8    = expand_vga6(rgb[src + 2U]);
        const u32 rgb32 = (r8 << 16) | (g8 << 8) | b8;
        palette_lut32_[idx] = rgb32;
        palette_lfb_[idx]   = pack_rgb32(rgb32);
    }
    palette_gen_++;
    palette_dirty_ = true;
}

void DosVideo::set_palette(const u8 *rgb768)
{
    if (rgb768 == nullptr) {
        return;
    }
    set_palette_range(rgb768, 0U, 256U);
    fade_scale_ = 255U;
}

void DosVideo::wait_vsync()
{
    while ((inportb(0x3DAU) & 0x08U) != 0U) {
    }
    while ((inportb(0x3DAU) & 0x08U) == 0U) {
    }
}

void DosVideo::set_truecolor_enabled(bool enabled) noexcept
{
    if (tc_enabled_ != enabled) {
        tc_enabled_ = enabled;
        if (!enabled) {
            tc_active_ = false;
        }
        full_dirty_ = true;
    }
}

u32 *DosVideo::truecolor_back_fb() noexcept
{
    if (bufs_ == nullptr || bufs_->truecolor_back_.empty()) {
        return nullptr;
    }
    return bufs_->truecolor_back_.data();
}

void DosVideo::expand_tc_dirty(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    if (!tc_dirty_rect_.valid) {
        tc_dirty_rect_.x1    = x1;
        tc_dirty_rect_.y1    = y1;
        tc_dirty_rect_.x2    = x2;
        tc_dirty_rect_.y2    = y2;
        tc_dirty_rect_.valid = true;
        return;
    }
    if (x1 < tc_dirty_rect_.x1) tc_dirty_rect_.x1 = x1;
    if (y1 < tc_dirty_rect_.y1) tc_dirty_rect_.y1 = y1;
    if (x2 > tc_dirty_rect_.x2) tc_dirty_rect_.x2 = x2;
    if (y2 > tc_dirty_rect_.y2) tc_dirty_rect_.y2 = y2;
}

void DosVideo::commit_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (bufs_ == nullptr || bufs_->truecolor_front_.empty() || bufs_->truecolor_back_.empty() ||
        !clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const size_t row_elems = static_cast<size_t>(x2 - x1 + 1);
    for (i16 y = y1; y <= y2; y++) {
        const size_t off = static_cast<size_t>(y) * static_cast<size_t>(kWidth) + static_cast<size_t>(x1);
        std::memcpy(bufs_->truecolor_front_.data() + off, bufs_->truecolor_back_.data() + off,
                    row_elems * sizeof(u32));
    }
    expand_tc_dirty(x1, y1, x2, y2);
}

void DosVideo::set_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2, bool active) noexcept
{
    if (!active || !clamp_rect(x1, y1, x2, y2)) {
        if (tc_active_) {
            expand_tc_dirty(tc_x1_, tc_y1_, tc_x2_, tc_y2_);
        }
        tc_active_ = false;
        tc_x1_     = 0;
        tc_y1_     = 0;
        tc_x2_     = 0;
        tc_y2_     = 0;
        return;
    }
    if (!tc_active_) {
        expand_tc_dirty(x1, y1, x2, y2);
    } else if (tc_x1_ != x1 || tc_y1_ != y1 || tc_x2_ != x2 || tc_y2_ != y2) {
        expand_tc_dirty(tc_x1_, tc_y1_, tc_x2_, tc_y2_);
        expand_tc_dirty(x1, y1, x2, y2);
    }
    tc_x1_     = x1;
    tc_y1_     = y1;
    tc_x2_     = x2;
    tc_y2_     = y2;
    tc_active_ = true;
}

void DosVideo::clear_truecolor_if_overlaps(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!tc_active_ || x1 > x2 || y1 > y2) {
        return;
    }
    const bool overlaps = !(x2 < tc_x1_ || x1 > tc_x2_ || y2 < tc_y1_ || y1 > tc_y2_);
    if (overlaps) {
        expand_tc_dirty(tc_x1_, tc_y1_, tc_x2_, tc_y2_);
        tc_active_ = false;
        tc_x1_     = 0;
        tc_y1_     = 0;
        tc_x2_     = 0;
        tc_y2_     = 0;
    }
}

void DosVideo::set_fade_scale(u8 scale_255) noexcept
{
    if (fade_scale_ != scale_255) {
        fade_scale_ = scale_255;
        full_dirty_ = true;
    }
}

void DosVideo::set_rgba_cursor(const RgbaCursorView &cursor) noexcept
{
    cursor_       = cursor;
    cursor_dirty_ = true;
    if (bufs_ == nullptr || !cursor.visible || cursor.pixels == nullptr ||
        cursor.width <= 0 || cursor.height <= 0) {
        cursor_.visible = false;
        cursor_.pixels  = nullptr;
        if (bufs_ != nullptr) {
            bufs_->cursor_pixels_.clear();
        }
        return;
    }
    const size_t count = static_cast<size_t>(cursor.width) * static_cast<size_t>(cursor.height);
    bufs_->cursor_pixels_.assign(cursor.pixels, cursor.pixels + count);
    cursor_.pixels = bufs_->cursor_pixels_.data();
}

DosVideo::ScreenRect DosVideo::current_cursor_bounds() const noexcept
{
    ScreenRect r;
    if (!cursor_.visible || cursor_.pixels == nullptr || cursor_.width <= 0 || cursor_.height <= 0) {
        return r;
    }
    const i32 dx      = static_cast<i32>(cursor_.x) - static_cast<i32>(cursor_.hot_x);
    const i32 dy      = static_cast<i32>(cursor_.y) - static_cast<i32>(cursor_.hot_y);
    const i32 rx1     = (dx < 0) ? 0 : dx;
    const i32 ry1     = (dy < 0) ? 0 : dy;
    const i32 rx2_raw = dx + static_cast<i32>(cursor_.width) - 1;
    const i32 ry2_raw = dy + static_cast<i32>(cursor_.height) - 1;
    const i32 rx2     = (rx2_raw >= kWidth)  ? (kWidth - 1)  : rx2_raw;
    const i32 ry2     = (ry2_raw >= kHeight) ? (kHeight - 1) : ry2_raw;
    if (rx1 > rx2 || ry1 > ry2) {
        return r;
    }
    r.x1    = static_cast<i16>(rx1);
    r.y1    = static_cast<i16>(ry1);
    r.x2    = static_cast<i16>(rx2);
    r.y2    = static_cast<i16>(ry2);
    r.valid = true;
    return r;
}

void DosVideo::composite_bg_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (bufs_ == nullptr || bufs_->lfb_staging_.size() < kScreenFbSize || !clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const bool tc_on = tc_enabled_ && tc_active_ && bufs_->truecolor_front_.size() >= kScreenFbSize;
    u32 *staging     = bufs_->lfb_staging_.data();
    const u32 *tc_fb = bufs_->truecolor_front_.data();

    for (i16 y = y1; y <= y2; y++) {
        const size_t row_base = static_cast<size_t>(y) * static_cast<size_t>(kWidth);
        const bool y_in_tc = tc_on && (y >= tc_y1_ && y <= tc_y2_);
        if (!y_in_tc) {
            for (i16 x = x1; x <= x2; x++) {
                const size_t off = row_base + static_cast<size_t>(x);
                staging[off] = palette_lfb_[screen_fb_[off]];
            }
            continue;
        }
        for (i16 x = x1; x <= x2; x++) {
            const size_t off = row_base + static_cast<size_t>(x);
            const u8 idx = screen_fb_[off];
            if (x >= tc_x1_ && x <= tc_x2_ && idx == kTrueColorSentinel) {
                if (fade_scale_ == 255U && fast_bgra32_) {
                    staging[off] = tc_fb[off] & 0x00FFFFFFU;
                } else {
                    staging[off] = pack_rgb32(scale_rgb32(tc_fb[off], fade_scale_));
                }
            } else {
                staging[off] = palette_lfb_[idx];
            }
        }
    }
}

void DosVideo::blend_cursor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (bufs_ == nullptr || !cursor_.visible || cursor_.pixels == nullptr ||
        bufs_->lfb_staging_.size() < kScreenFbSize || !clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    u32 *staging       = bufs_->lfb_staging_.data();
    const i32 origin_x = static_cast<i32>(cursor_.x) - static_cast<i32>(cursor_.hot_x);
    const i32 origin_y = static_cast<i32>(cursor_.y) - static_cast<i32>(cursor_.hot_y);
    const i32 stride   = static_cast<i32>(cursor_.width);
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
            const u32 argb  = cursor_.pixels[src_row + static_cast<size_t>(sx)];
            const u8  alpha = static_cast<u8>((argb >> 24) & 0xFFU);
            if (alpha == 0U) {
                continue;
            }
            const u32 faded_src = scale_rgb32(argb, fade_scale_);
            const size_t off = dst_row + static_cast<size_t>(x);
            if (fast_bgra32_) {
                staging[off] = alpha_blend_rgb32(faded_src, alpha, staging[off]);
            } else {
                const u32 dst_rgb = unpack_rgb32(staging[off]);
                staging[off] = pack_rgb32(alpha_blend_rgb32(faded_src, alpha, dst_rgb));
            }
        }
    }
}

void DosVideo::upload_lfb_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (bufs_ == nullptr || !vbe_active_ || lfb_selector_ < 0 ||
        bufs_->lfb_staging_.size() < kScreenFbSize || !clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const unsigned ds_sel  = static_cast<unsigned>(_my_ds());
    const unsigned lfb_sel = static_cast<unsigned>(lfb_selector_);
    const u32 *staging     = bufs_->lfb_staging_.data();

    if (x1 == 0 && x2 == kWidth - 1 && lfb_pitch_ == static_cast<u32>(kWidth) * 4U) {
        const u32 src_idx    = static_cast<u32>(y1) * static_cast<u32>(kWidth);
        const u32 dst_off    = static_cast<u32>(y1) * 1280U;
        const size_t bytes   = static_cast<size_t>(y2 - y1 + 1) * 1280U;
        const unsigned src_off = static_cast<unsigned>(reinterpret_cast<uintptr_t>(staging + src_idx));
        movedata(ds_sel, src_off, lfb_sel, dst_off, bytes);
        return;
    }

    const size_t row_bytes = static_cast<size_t>(x2 - x1 + 1) * sizeof(u32);
    for (i16 y = y1; y <= y2; y++) {
        const u32 src_idx    = static_cast<u32>(y) * static_cast<u32>(kWidth) + static_cast<u32>(x1);
        const u32 dst_off    = static_cast<u32>(y) * lfb_pitch_ + static_cast<u32>(x1) * 4U;
        const unsigned src_off = static_cast<unsigned>(reinterpret_cast<uintptr_t>(staging + src_idx));
        movedata(ds_sel, src_off, lfb_sel, dst_off, row_bytes);
    }
}

void DosVideo::upload_rect_pair(const ScreenRect &a, bool need_a,
                                const ScreenRect &b, bool need_b) noexcept
{
    if (need_a && need_b) {
        const bool near = (a.x1 <= b.x2 + 4 && b.x1 <= a.x2 + 4 &&
                           a.y1 <= b.y2 + 4 && b.y1 <= a.y2 + 4);
        if (near) {
            upload_lfb_rect(std::min(a.x1, b.x1), std::min(a.y1, b.y1),
                            std::max(a.x2, b.x2), std::max(a.y2, b.y2));
            return;
        }
    }
    if (need_a) {
        upload_lfb_rect(a.x1, a.y1, a.x2, a.y2);
    }
    if (need_b) {
        upload_lfb_rect(b.x1, b.y1, b.x2, b.y2);
    }
}

void DosVideo::present()
{
    if (!vbe_active_ || bufs_ == nullptr) {
        dosmemput(screen_fb_.data(), screen_fb_.size(), 0xA0000UL);
        return;
    }

    const ScreenRect cur = current_cursor_bounds();

    if (palette_dirty_ || full_dirty_) {
        if (palette_dirty_) {
            sync_palette_lfb();
        }
        composite_bg_rect(0, 0, kWidth - 1, kHeight - 1);
        if (cur.valid) {
            blend_cursor_rect(cur.x1, cur.y1, cur.x2, cur.y2);
        }
        upload_lfb_rect(0, 0, kWidth - 1, kHeight - 1);
        std::memcpy(bufs_->prev_screen_fb_.data(), screen_fb_.data(), kScreenFbSize);
        prev_cursor_   = cur;
        palette_dirty_ = false;
        full_dirty_    = false;
        tc_dirty_rect_ = ScreenRect{};
        cursor_dirty_  = false;
        return;
    }

    const bool fb_same = (std::memcmp(screen_fb_.data(), bufs_->prev_screen_fb_.data(), kScreenFbSize) == 0);
    if (fb_same && !tc_dirty_rect_.valid && !cursor_dirty_) {
        return;
    }

    if (fb_same && !tc_dirty_rect_.valid && cursor_dirty_) {
        if (prev_cursor_.valid) {
            composite_bg_rect(prev_cursor_.x1, prev_cursor_.y1, prev_cursor_.x2, prev_cursor_.y2);
        }
        if (cur.valid) {
            composite_bg_rect(cur.x1, cur.y1, cur.x2, cur.y2);
            blend_cursor_rect(cur.x1, cur.y1, cur.x2, cur.y2);
        }
        upload_rect_pair(prev_cursor_, prev_cursor_.valid, cur, cur.valid);
        prev_cursor_  = cur;
        cursor_dirty_ = false;
        return;
    }

    bool bg_full_row[kHeight]{};
    bool upload_row[kHeight]{};

    for (i16 y = 0; y < kHeight; y++) {
        const size_t row_off = static_cast<size_t>(y) * static_cast<size_t>(kWidth);
        const bool tc_row = tc_dirty_rect_.valid && (y >= tc_dirty_rect_.y1 && y <= tc_dirty_rect_.y2);
        if (tc_row || std::memcmp(screen_fb_.data() + row_off, bufs_->prev_screen_fb_.data() + row_off, kWidth) != 0) {
            bg_full_row[y] = true;
            upload_row[y]  = true;
            composite_bg_rect(0, y, kWidth - 1, y);
            std::memcpy(bufs_->prev_screen_fb_.data() + row_off, screen_fb_.data() + row_off, kWidth);
        }
    }

    if (cursor_dirty_) {
        if (prev_cursor_.valid) {
            for (i16 y = prev_cursor_.y1; y <= prev_cursor_.y2; y++) {
                if (!bg_full_row[y]) {
                    composite_bg_rect(prev_cursor_.x1, y, prev_cursor_.x2, y);
                }
                upload_row[y] = true;
            }
        }
        if (cur.valid) {
            for (i16 y = cur.y1; y <= cur.y2; y++) {
                if (!bg_full_row[y]) {
                    composite_bg_rect(cur.x1, y, cur.x2, y);
                }
                upload_row[y] = true;
            }
            blend_cursor_rect(cur.x1, cur.y1, cur.x2, cur.y2);
        }
        prev_cursor_  = cur;
        cursor_dirty_ = false;
    } else if (cur.valid) {
        for (i16 y = cur.y1; y <= cur.y2; y++) {
            if (bg_full_row[y]) {
                blend_cursor_rect(cur.x1, y, cur.x2, y);
            }
        }
    }

    i16 y = 0;
    while (y < kHeight) {
        if (!upload_row[y]) {
            y++;
            continue;
        }
        const i16 y_start = y;
        while (y + 1 < kHeight && upload_row[y + 1]) {
            y++;
        }
        upload_lfb_rect(0, y_start, kWidth - 1, y);
        y++;
    }

    tc_dirty_rect_ = ScreenRect{};
}

void DosVideo::present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
    const bool rect_valid = clamp_rect(x1, y1, x2, y2);

    if (!vbe_active_ || bufs_ == nullptr) {
        if (!rect_valid) {
            return;
        }
        if (x1 == 0 && x2 == kWidth - 1) {
            const u32 off   = static_cast<u32>(y1) * static_cast<u32>(kWidth);
            const u32 bytes = static_cast<u32>(y2 - y1 + 1) * static_cast<u32>(kWidth);
            dosmemput(screen_fb_.data() + off, bytes, 0xA0000UL + off);
            return;
        }
        for (i16 y = y1; y <= y2; y++) {
            const u32 off   = static_cast<u32>(y) * static_cast<u32>(kWidth) + static_cast<u32>(x1);
            const u32 width = static_cast<u32>(x2 - x1 + 1);
            dosmemput(screen_fb_.data() + off, width, 0xA0000UL + off);
        }
        return;
    }

    if (palette_dirty_ || full_dirty_) {
        present();
        return;
    }

    const ScreenRect cur = current_cursor_bounds();

    if (rect_valid) {
        composite_bg_rect(x1, y1, x2, y2);
        sync_prev_fb_rect(bufs_->prev_screen_fb_, screen_fb_, x1, y1, x2, y2);
        if (tc_dirty_rect_.valid &&
            x1 <= tc_dirty_rect_.x1 && y1 <= tc_dirty_rect_.y1 &&
            x2 >= tc_dirty_rect_.x2 && y2 >= tc_dirty_rect_.y2) {
            tc_dirty_rect_ = ScreenRect{};
        }
    }

    if (cursor_dirty_) {
        if (prev_cursor_.valid) {
            composite_bg_rect(prev_cursor_.x1, prev_cursor_.y1, prev_cursor_.x2, prev_cursor_.y2);
            sync_prev_fb_rect(bufs_->prev_screen_fb_, screen_fb_,
                              prev_cursor_.x1, prev_cursor_.y1, prev_cursor_.x2, prev_cursor_.y2);
        }
        if (cur.valid) {
            composite_bg_rect(cur.x1, cur.y1, cur.x2, cur.y2);
            sync_prev_fb_rect(bufs_->prev_screen_fb_, screen_fb_, cur.x1, cur.y1, cur.x2, cur.y2);
            blend_cursor_rect(cur.x1, cur.y1, cur.x2, cur.y2);
        }
    } else if (cur.valid && rect_valid) {
        const i16 ix1 = (x1 > cur.x1) ? x1 : cur.x1;
        const i16 iy1 = (y1 > cur.y1) ? y1 : cur.y1;
        const i16 ix2 = (x2 < cur.x2) ? x2 : cur.x2;
        const i16 iy2 = (y2 < cur.y2) ? y2 : cur.y2;
        if (ix1 <= ix2 && iy1 <= iy2) {
            blend_cursor_rect(ix1, iy1, ix2, iy2);
        }
    }

    if (rect_valid) {
        upload_lfb_rect(x1, y1, x2, y2);
    }

    if (cursor_dirty_) {
        auto inside_req = [rect_valid, x1, y1, x2, y2](const ScreenRect &r) noexcept {
            return rect_valid && r.x1 >= x1 && r.y1 >= y1 && r.x2 <= x2 && r.y2 <= y2;
        };
        const bool need_prev = prev_cursor_.valid && !inside_req(prev_cursor_);
        const bool need_cur  = cur.valid && !inside_req(cur);
        upload_rect_pair(prev_cursor_, need_prev, cur, need_cur);
        prev_cursor_  = cur;
        cursor_dirty_ = false;
    }
}

} // namespace stronghold
