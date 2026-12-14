#pragma once

#include <array>
#include <string>
#include <vector>

#include "../plat_audio.hpp"
#include "../plat_fs.hpp"
#include "../plat_input.hpp"
#include "../plat_video.hpp"
#include "plat_fs_host.hpp"

namespace stronghold {

enum class HostEvent : u8 {
    Ticks = 0,
    KbHit,
    GetKey,
    MousePoll
};

class IHostHook {
public:
    virtual ~IHostHook() = default;
    virtual void on_host_event(HostEvent evt) = 0;
};

class HostVideo final : public IVideo {
public:
    HostVideo() = default;
    ~HostVideo() override = default;

    HostVideo(const HostVideo &) = delete;
    HostVideo &operator=(const HostVideo &) = delete;
    HostVideo(HostVideo &&) = delete;
    HostVideo &operator=(HostVideo &&) = delete;

    void set_mode(u8 mode) override;
    void set_palette(const u8 *rgb768) override;
    void set_palette_range(const u8 *rgb, u8 start, u16 count) override;
    void wait_vsync() override;
    void present() override;
    void present_rect(i16 x1, i16 y1, i16 x2, i16 y2) override;
    u8  *screen_fb() override { return screen_fb_.data(); }
    u8  *scratch_fb() override { return scratch_fb_.data(); }

    void       set_truecolor_enabled(bool enabled) noexcept override;
    bool       supports_truecolor() const noexcept override { return tc_enabled_; }
    u32       *truecolor_back_fb() noexcept override { return truecolor_back_.data(); }
    void       commit_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept override;
    void       set_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2, bool active) noexcept override;
    void       clear_truecolor_if_overlaps(i16 x1, i16 y1, i16 x2, i16 y2) noexcept override;
    void       set_fade_scale(u8 scale_255) noexcept override { fade_scale_ = scale_255; }
    const u32 *palette_lut32() const noexcept override { return palette_lut32_.data(); }
    u32        palette_generation() const noexcept override { return palette_gen_; }
    void       set_rgba_cursor(const RgbaCursorView &cursor) noexcept override;

    const std::array<u8, 768> &palette() const noexcept { return palette_; }
    void       get_palette(u8 *out768) const;
    bool       dump_frame(const char *vga_path, const char *pal_path) const;
    bool       dump_ppm(const char *ppm_path) const;
    u32        present_count() const noexcept { return present_count_; }
    const u32 *rgb32_fb() const noexcept { return rgb32_fb_.data(); }

private:
    struct ScreenRect {
        i16  x1    = 0;
        i16  y1    = 0;
        i16  x2    = 0;
        i16  y2    = 0;
        bool valid = false;
    };

    ScreenRect current_cursor_bounds() const noexcept;
    void       composite_bg_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;
    void       blend_cursor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;

    std::array<u8, kScreenFbSize> screen_fb_{};
    std::array<u8, kScreenFbSize> scratch_fb_{};
    std::array<u8, 768>           palette_{};
    u32                           present_count_ = 0U;

    std::vector<u32>              truecolor_back_  = std::vector<u32>(kScreenFbSize, 0U);
    std::vector<u32>              truecolor_front_ = std::vector<u32>(kScreenFbSize, 0U);
    std::vector<u32>              rgb32_fb_        = std::vector<u32>(kScreenFbSize, 0U);
    std::array<u32, 256>          palette_lut32_{};
    bool                          tc_enabled_    = true;
    bool                          tc_active_     = false;
    i16                           tc_x1_         = 0;
    i16                           tc_y1_         = 0;
    i16                           tc_x2_         = 0;
    i16                           tc_y2_         = 0;
    u8                            fade_scale_    = 255U;
    u32                           palette_gen_   = 1U;
    RgbaCursorView                cursor_{};
    std::vector<u32>              cursor_pixels_;
    bool                          cursor_dirty_  = false;
    ScreenRect                    prev_cursor_{};
};

class HostInput final : public IInput {
public:
    static constexpr u16 kKeyQueueCap = 256U;

    bool kbhit() override;
    u16  getkey() override;
    bool mouse_init() override;
    void mouse_shutdown() override;
    u16  mouse_poll(i16 &out_x, i16 &out_y) override;
    void mouse_set_pos(i16 x, i16 y) override;
    u32  ticks() override;
    void idle() override;

    void set_hook(IHostHook *hook);
    void push_key(u16 key);
    void set_mouse(i16 x, i16 y, u16 buttons);
    void advance_ticks(u32 delta);

private:
    void fire_hook(HostEvent evt);

    std::array<u16, kKeyQueueCap> key_queue_{};
    u16        key_head_      = 0U;
    u16        key_tail_      = 0U;
    u16        key_count_     = 0U;

    i16        mouse_x_       = 0;
    i16        mouse_y_       = 0;
    u16        mouse_buttons_ = 0U;
    bool       mouse_active_  = false;

    u32        ticks_         = 0U;

    IHostHook *hook_          = nullptr;
    bool       in_hook_       = false;
};

} // namespace stronghold
