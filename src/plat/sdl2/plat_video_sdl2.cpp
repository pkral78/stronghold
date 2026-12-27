/*
 * plat_video_sdl2.cpp: Native SDL2 IVideo backend with 320x200x32 true-color
 *                      compositing, VGA 6-bit palette expansion, RGBA32 cursor
 *                      blending, 4:3 CRT aspect scaling, and fullscreen toggle.
 */
#include "plat_sdl2.hpp"

#include <algorithm>
#include <cstring>

namespace stronghold {

namespace {

constexpr i16 kWidth  = 320;
constexpr i16 kHeight = 200;

bool clamp_rect(i16 &x1, i16 &y1, i16 &x2, i16 &y2) noexcept
{
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 >= kWidth)  x2 = kWidth - 1;
    if (y2 >= kHeight) y2 = kHeight - 1;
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

SdlVideo::SdlVideo(SdlWindowState &state) noexcept
    : state_(state)
    , truecolor_back_(kScreenFbSize, 0U)
    , truecolor_front_(kScreenFbSize, 0U)
    , rgb32_fb_(kScreenFbSize, 0xFF000000U)
{
}

SdlVideo::~SdlVideo()
{
    shutdown_window();
}

bool SdlVideo::init_window(bool start_fullscreen)
{
    if (state_.window != nullptr) {
        return true;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");

    Uint32 win_flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (start_fullscreen) {
        win_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    state_.window = SDL_CreateWindow(
        "Stronghold (1993)",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        960,
        720,
        win_flags);
    if (state_.window == nullptr) {
        return false;
    }
    state_.fullscreen = start_fullscreen;

    state_.renderer = SDL_CreateRenderer(
        state_.window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (state_.renderer != nullptr) {
        vsync_active_ = true;
    } else {
        state_.renderer = SDL_CreateRenderer(state_.window, -1, SDL_RENDERER_SOFTWARE);
        vsync_active_ = false;
    }
    if (state_.renderer == nullptr) {
        SDL_DestroyWindow(state_.window);
        state_.window = nullptr;
        return false;
    }

    texture_ = SDL_CreateTexture(
        state_.renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        kWidth,
        kHeight);
    if (texture_ == nullptr) {
        shutdown_window();
        return false;
    }

    recompute_viewport();
    return true;
}

void SdlVideo::shutdown_window()
{
    if (texture_ != nullptr) {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
    }
    if (state_.renderer != nullptr) {
        SDL_DestroyRenderer(state_.renderer);
        state_.renderer = nullptr;
    }
    if (state_.window != nullptr) {
        SDL_DestroyWindow(state_.window);
        state_.window = nullptr;
    }
    vsync_active_ = false;
}

void SdlVideo::toggle_fullscreen()
{
    if (state_.window == nullptr) {
        return;
    }
    state_.fullscreen = !state_.fullscreen;
    (void)SDL_SetWindowFullscreen(
        state_.window,
        state_.fullscreen ? static_cast<Uint32>(SDL_WINDOW_FULLSCREEN_DESKTOP) : 0U);
    recompute_viewport();
    render_present();
}

void SdlVideo::recompute_viewport() noexcept
{
    if (state_.renderer == nullptr || state_.window == nullptr) {
        state_.dst_rect = SDL_Rect{ 0, 0, 960, 720 };
        return;
    }
    int out_w = 960;
    int out_h = 720;
    if (SDL_GetRendererOutputSize(state_.renderer, &out_w, &out_h) != 0 || out_w <= 0 || out_h <= 0) {
        SDL_GetWindowSize(state_.window, &out_w, &out_h);
    }

    /* Authentic 4:3 CRT aspect ratio for 320x200 non-square pixels */
    int dst_w = out_w;
    int dst_h = (out_w * 3) / 4;
    if (dst_h > out_h) {
        dst_h = out_h;
        dst_w = (out_h * 4) / 3;
    }
    if (dst_w < 1) dst_w = 1;
    if (dst_h < 1) dst_h = 1;

    state_.dst_rect.w = dst_w;
    state_.dst_rect.h = dst_h;
    state_.dst_rect.x = (out_w - dst_w) / 2;
    state_.dst_rect.y = (out_h - dst_h) / 2;
}

void SdlVideo::set_mode(u8 mode)
{
    tc_active_ = false;
    tc_x1_ = 0;
    tc_y1_ = 0;
    tc_x2_ = 0;
    tc_y2_ = 0;
    fade_scale_ = 255U;
    palette_dirty_ = false;
    cursor_ = RgbaCursorView{};
    cursor_pixels_.clear();

    if (mode == 0x13U) {
        state_.in_gfx_mode = true;
        screen_fb_.fill(0U);
        std::fill(truecolor_back_.begin(), truecolor_back_.end(), 0U);
        std::fill(truecolor_front_.begin(), truecolor_front_.end(), 0U);
        std::fill(rgb32_fb_.begin(), rgb32_fb_.end(), 0xFF000000U);
        if (state_.window == nullptr && !state_.headless) {
            (void)init_window(state_.fullscreen);
        }
        render_present();
    } else {
        state_.in_gfx_mode = false;
    }
}

void SdlVideo::set_palette_range(const u8 *rgb, u8 start, u16 count)
{
    if (rgb == nullptr || count == 0U) {
        return;
    }
    for (u16 i = 0U; i < count; i++) {
        const u8 idx = static_cast<u8>((start + i) & 0xFFU);
        const u32 src = static_cast<u32>(i) * 3U;
        const u32 r8 = expand_vga6(rgb[src + 0U]);
        const u32 g8 = expand_vga6(rgb[src + 1U]);
        const u32 b8 = expand_vga6(rgb[src + 2U]);
        palette_lut32_[idx] = (r8 << 16) | (g8 << 8) | b8;
    }
    palette_gen_++;
    /* Defer compositing/present until explicit present() (or idle flush for
     * alert palette cycling), matching DosVideo. Immediately presenting inside
     * set_palette()/set_palette_range() flashes an un-faded or half-drawn frame
     * during PaletteFader::apply_fade_step() and screen transitions. */
    palette_dirty_ = true;
}

void SdlVideo::set_palette(const u8 *rgb768)
{
    if (rgb768 == nullptr) {
        return;
    }
    set_palette_range(rgb768, 0U, 256U);
    fade_scale_ = 255U;
}

void SdlVideo::wait_vsync()
{
    if (state_.headless) {
        return;
    }
    /* VGA Mode 13h vertical refresh runs at ~70 Hz (~14.3 ms) */
    const u64 now = SDL_GetTicks64();
    if (last_vsync_ms_ != 0ULL && now - last_vsync_ms_ < 14ULL) {
        SDL_Delay(static_cast<Uint32>(14ULL - (now - last_vsync_ms_)));
    }
    last_vsync_ms_ = SDL_GetTicks64();
}

void SdlVideo::set_truecolor_enabled(bool enabled) noexcept
{
    tc_enabled_ = enabled;
    if (!enabled) {
        tc_active_ = false;
    }
}

void SdlVideo::commit_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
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

void SdlVideo::set_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2, bool active) noexcept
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

void SdlVideo::clear_truecolor_if_overlaps(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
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

void SdlVideo::set_fade_scale(u8 scale_255) noexcept
{
    fade_scale_ = scale_255;
}

void SdlVideo::set_rgba_cursor(const RgbaCursorView &cursor) noexcept
{
    cursor_ = cursor;
    if (!cursor.visible || cursor.pixels == nullptr || cursor.width <= 0 || cursor.height <= 0) {
        cursor_.visible = false;
        cursor_.pixels  = nullptr;
        cursor_pixels_.clear();
        return;
    }
    const size_t count = static_cast<size_t>(cursor.width) * static_cast<size_t>(cursor.height);
    cursor_pixels_.assign(cursor.pixels, cursor.pixels + count);
    cursor_.pixels = cursor_pixels_.data();
}

void SdlVideo::composite_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!clamp_rect(x1, y1, x2, y2)) {
        return;
    }
    const bool tc_on = tc_enabled_ && tc_active_;
    for (i16 y = y1; y <= y2; y++) {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(kWidth);
        const bool y_in_tc = tc_on && (y >= tc_y1_ && y <= tc_y2_);
        for (i16 x = x1; x <= x2; x++) {
            const size_t off = row + static_cast<size_t>(x);
            const u8 idx = screen_fb_[off];
            u32 rgb;
            if (y_in_tc && x >= tc_x1_ && x <= tc_x2_ && idx == kTrueColorSentinel) {
                rgb = scale_rgb32(truecolor_front_[off], fade_scale_);
            } else {
                rgb = palette_lut32_[idx];
            }
            rgb32_fb_[off] = 0xFF000000U | (rgb & 0x00FFFFFFU);
        }
    }
}

void SdlVideo::blend_cursor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept
{
    if (!cursor_.visible || cursor_.pixels == nullptr || !clamp_rect(x1, y1, x2, y2)) {
        return;
    }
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
            const u32 blended = alpha_blend_rgb32(faded_src, alpha, rgb32_fb_[off] & 0x00FFFFFFU);
            rgb32_fb_[off] = 0xFF000000U | blended;
        }
    }
}

void SdlVideo::render_present()
{
    state_.needs_present = false;
    if (state_.renderer == nullptr || texture_ == nullptr) {
        return;
    }
    recompute_viewport();
    (void)SDL_UpdateTexture(texture_, nullptr, rgb32_fb_.data(), kWidth * static_cast<int>(sizeof(u32)));
    (void)SDL_SetRenderDrawColor(state_.renderer, 0, 0, 0, 255);
    (void)SDL_RenderClear(state_.renderer);
    (void)SDL_RenderCopy(state_.renderer, texture_, nullptr, &state_.dst_rect);
    SDL_RenderPresent(state_.renderer);
}

void SdlVideo::present()
{
    palette_dirty_ = false;
    composite_rect(0, 0, kWidth - 1, kHeight - 1);
    if (cursor_.visible) {
        blend_cursor_rect(0, 0, kWidth - 1, kHeight - 1);
    }
    render_present();
}

void SdlVideo::present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
    (void)x1;
    (void)y1;
    (void)x2;
    (void)y2;
    /* Compositing the entire 320x200 frame (64K pixels) takes <0.1 ms on native CPUs
     * and guarantees cursor trail cleanup across partial UI/menu updates. */
    present();
}

} // namespace stronghold
