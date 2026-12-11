#pragma once

#include <array>

#include "../plat_audio.hpp"
#include "../plat_fs.hpp"
#include "../plat_input.hpp"
#include "../plat_video.hpp"

namespace stronghold {

class DosVideo final : public IVideo {
public:
    void set_mode(u8 mode) override;
    void set_palette(const u8 *rgb768) override;
    void set_palette_range(const u8 *rgb, u8 start, u16 count) override;
    void wait_vsync() override;
    void present() override;
    void present_rect(i16 x1, i16 y1, i16 x2, i16 y2) override;
    u8  *screen_fb() override { return screen_fb_.data(); }
    u8  *scratch_fb() override { return scratch_fb_.data(); }

private:
    std::array<u8, kScreenFbSize> screen_fb_{};
    std::array<u8, kScreenFbSize> scratch_fb_{};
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
