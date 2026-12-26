#pragma once

#include <array>

#include "../plat_audio.hpp"
#include "../plat_fs.hpp"
#include "../plat_input.hpp"
#include "../plat_video.hpp"

namespace stronghold {

class DosVideo final : public IVideo {
public:
    DosVideo() = default;
    ~DosVideo() override;

    DosVideo(const DosVideo &) = delete;
    DosVideo &operator=(const DosVideo &) = delete;
    DosVideo(DosVideo &&) = delete;
    DosVideo &operator=(DosVideo &&) = delete;

    void set_mode(u8 mode) override;
    void set_palette(const u8 *rgb768) override;
    void set_palette_range(const u8 *rgb, u8 start, u16 count) override;
    void wait_vsync() override;
    void present() override;
    void present_rect(i16 x1, i16 y1, i16 x2, i16 y2) override;
    u8  *screen_fb() override { return screen_fb_.data(); }
    u8  *scratch_fb() override { return scratch_fb_.data(); }

    void       set_truecolor_enabled(bool enabled) noexcept override;
    bool       supports_truecolor() const noexcept override { return vbe_active_ && tc_enabled_; }
    u32       *truecolor_back_fb() noexcept override;
    void       commit_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept override;
    void       set_truecolor_rect(i16 x1, i16 y1, i16 x2, i16 y2, bool active) noexcept override;
    void       clear_truecolor_if_overlaps(i16 x1, i16 y1, i16 x2, i16 y2) noexcept override;
    void       set_fade_scale(u8 scale_255) noexcept override;
    const u32 *palette_lut32() const noexcept override { return palette_lut32_.data(); }
    u32        palette_generation() const noexcept override { return palette_gen_; }
    void       set_rgba_cursor(const RgbaCursorView &cursor) noexcept override;

private:
    struct Buffers;
    struct ScreenRect {
        i16  x1    = 0;
        i16  y1    = 0;
        i16  x2    = 0;
        i16  y2    = 0;
        bool valid = false;
    };

    bool       init_vbe_lfb();
    void       release_lfb() noexcept;
    void       sync_palette_lfb() noexcept;
    u32        pack_rgb32(u32 rgb) const noexcept;
    u32        unpack_rgb32(u32 packed) const noexcept;
    ScreenRect current_cursor_bounds() const noexcept;
    void       composite_bg_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;
    void       blend_cursor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;
    void       upload_lfb_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;
    void       upload_rect_pair(const ScreenRect &a, bool need_a,
                                const ScreenRect &b, bool need_b) noexcept;
    void       expand_tc_dirty(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;

    std::array<u8, kScreenFbSize> screen_fb_{};
    std::array<u8, kScreenFbSize> scratch_fb_{};
    std::array<u32, 256>          palette_lut32_{};
    std::array<u32, 256>          palette_lfb_{};

    Buffers       *bufs_          = nullptr;
    bool           vbe_active_    = false;
    bool           tc_enabled_    = true;
    bool           tc_active_     = false;
    i16            tc_x1_         = 0;
    i16            tc_y1_         = 0;
    i16            tc_x2_         = 0;
    i16            tc_y2_         = 0;
    u8             fade_scale_    = 255U;
    u32            palette_gen_   = 1U;
    bool           palette_dirty_ = false;
    bool           full_dirty_    = false;
    ScreenRect     tc_dirty_rect_{};

    RgbaCursorView cursor_{};
    bool           cursor_dirty_ = false;
    ScreenRect     prev_cursor_{};

    int            lfb_selector_   = -1;
    u32            lfb_map_handle_ = 0U;
    u32            lfb_lin_addr_   = 0U;
    u32            lfb_map_size_   = 0U;
    bool           lfb_mapped_     = false;
    u16            lfb_mode_       = 0U;
    u32            lfb_pitch_      = 1280U;
    u8             r_shift_        = 16U;
    u8             g_shift_        = 8U;
    u8             b_shift_        = 0U;
    bool           fast_bgra32_    = true;
};

class DosInput final : public IInput {
public:
    ~DosInput() override { mouse_shutdown(); }

    bool kbhit() override;
    u16  getkey() override;
    bool mouse_init() override;
    void mouse_shutdown() override;
    u16  mouse_poll(i16 &out_x, i16 &out_y) override;
    void mouse_set_pos(i16 x, i16 y) override;
    u32  ticks() override;
    void idle() override;
    void mouse_reapply_bounds() override;

private:
    bool mouse_present_ = false;
};

class DosFileSystem final : public IFileSystem {
public:
    int  open_read(const char *path) override;
    int  open_write(const char *path) override;
    i32  read(int fd, void *dst, u32 len) override;
    i32  write(int fd, const void *src, u32 len) override;
    i32  seek(int fd, i32 offset, int whence) override;
    i32  size(int fd) override;
    void close(int fd) override;
    bool remove(const char *path) override;
    bool mkdir(const char *path) override;
    bool getcwd(char *buf, u32 size) override;
};

class Ail32Audio final : public IAudio {
public:
    Ail32Audio() = default;
    ~Ail32Audio() override;

    Ail32Audio(const Ail32Audio &) = delete;
    Ail32Audio &operator=(const Ail32Audio &) = delete;

    bool init(const AudioConfig &cfg) override;
    void shutdown() override;
    /* Crash-safe IRQ/timer unhook without heap frees (safe from signal/terminate handlers). */
    void emergency_shutdown() noexcept;
    bool has_dig() const override;
    bool has_midi() const override;
    bool dig_playing() override;
    bool midi_playing() override;
    void play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan) override;
    void stop_dig() override;
    void set_pan(u8 pan) override;
    void play_xmi(const u8 *xmi, u32 len, u8 vol) override;
    void stop_midi() override;
    void set_midi_vol(u8 vol) override;

private:
    bool load_gtl_path(const char *path);
    const char *load_gtl_for_suffix(const char *suffix);
    void *find_gtl_timbre(u8 bank, u8 patch) const;
    bool alloc_dma_buffer();
    bool init_digital_driver();
    bool init_midi_driver();

    bool  initialized_       = false;
    bool  ail_started_       = false;

    bool  has_dig_           = false;
    int   dig_drvr_          = -1;
    void *dig_mem_           = nullptr;
    int   dma_seg_           = -1;
    int   dma_sel_           = -1;
    u32   dma_cap_           = 0U;

    bool  has_midi_          = false;
    int   midi_drvr_         = -1;
    void *midi_mem_          = nullptr;
    void *timbre_cache_      = nullptr;
    void *midi_state_        = nullptr;
    int   midi_seq_          = -1;

    u8   *gtl_data_          = nullptr;
    u32   gtl_len_           = 0U;

    u8   *xmi_buf_           = nullptr;
    u32   xmi_cap_           = 0U;

    u32   pcm_play_count_    = 0U;
    u32   xmi_play_count_    = 0U;
    u32   timbre_count_      = 0U;
    u32   dig_active_polls_  = 0U;
    u32   midi_active_polls_ = 0U;

    char  gtl_path_buf_[32]{};
};

} // namespace stronghold
