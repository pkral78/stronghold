#pragma once

/*
 * plat_sdl2.hpp: Native cross-platform SDL2 backend (macOS, Windows, Linux)
 *                implementing IVideo, IInput, IAudio, and IFileSystem.
 */

#include <array>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include <SDL.h>

#include "plat_audio.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "fs/i_file_system.hpp"

#ifdef STRONGHOLD_HAVE_ADLMIDI
struct ADL_MIDIPlayer;
#endif

namespace stronghold {

struct SdlWindowState {
    SDL_Window   *window         = nullptr;
    SDL_Renderer *renderer       = nullptr;
    SDL_Rect      dst_rect{ 0, 0, 960, 720 };
    bool          fullscreen     = false;
    bool          quit_requested = false;
    bool          in_gfx_mode    = false;
    bool          needs_present  = false;
    bool          headless       = false;
    u32           idle_sleep_ms  = 1U;
    u32           smoke_max_ticks = 0U;
    u64           start_ticks_ms = 0ULL;
};

/* Cross-platform case-insensitive filesystem with portable-first STRONG.DAT
 * lookup, bundled supplementary asset search (PORTRAIT/, ANIM/), and writable
 * save routing (portable folder if writable, else OS user-data directory). */
class SdlFileSystem final : public IFileSystem {
public:
    SdlFileSystem() = default;
    ~SdlFileSystem() override;

    SdlFileSystem(const SdlFileSystem &) = delete;
    SdlFileSystem &operator=(const SdlFileSystem &) = delete;

    void configure(std::vector<std::filesystem::path> read_roots,
                   std::filesystem::path save_root);

    bool find_file_in_roots(const std::string &rel_path,
                            std::filesystem::path &out_path) const;
    bool has_strong_dat(std::filesystem::path *out_path = nullptr) const;
    const std::filesystem::path &save_root() const noexcept { return save_root_; }
    const std::vector<std::filesystem::path> &read_roots() const noexcept { return read_roots_; }

    static bool is_directory_writable(const std::filesystem::path &dir);
    static std::filesystem::path resolve_case_insensitive(const std::filesystem::path &root,
                                                          const std::string &rel_norm);
    /* Standard GOG / Steam installation search paths for STRONG.DAT on this OS. */
    static std::vector<std::filesystem::path> standard_install_dirs();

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

private:
    static std::string normalize_rel_path(const char *in_path);
    static bool is_save_subpath(const std::string &norm, std::string &sub_rel);
    bool resolve_read_path(const char *path, std::filesystem::path &out) const;
    bool resolve_write_path(const char *path, std::filesystem::path &out) const;
    int  register_file(std::FILE *fp);

    std::vector<std::filesystem::path> read_roots_;
    std::filesystem::path              save_root_;
    std::vector<std::FILE *>           fds_;
};

class SdlVideo final : public IVideo {
public:
    explicit SdlVideo(SdlWindowState &state) noexcept;
    ~SdlVideo() override;

    SdlVideo(const SdlVideo &) = delete;
    SdlVideo &operator=(const SdlVideo &) = delete;

    bool init_window(bool start_fullscreen);
    void shutdown_window();
    void toggle_fullscreen();
    void render_present();
    bool has_pending_palette() const noexcept { return palette_dirty_; }
    const u32 *composited_rgb32() const noexcept { return rgb32_fb_.data(); }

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
    void       set_fade_scale(u8 scale_255) noexcept override;
    const u32 *palette_lut32() const noexcept override { return palette_lut32_.data(); }
    u32        palette_generation() const noexcept override { return palette_gen_; }
    void       set_rgba_cursor(const RgbaCursorView &cursor) noexcept override;

private:
    void composite_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;
    void blend_cursor_rect(i16 x1, i16 y1, i16 x2, i16 y2) noexcept;
    void recompute_viewport() noexcept;

    SdlWindowState               &state_;
    SDL_Texture                  *texture_        = nullptr;
    std::array<u8, kScreenFbSize> screen_fb_{};
    std::array<u8, kScreenFbSize> scratch_fb_{};
    std::array<u32, 256>          palette_lut32_{};
    std::vector<u32>              truecolor_back_;
    std::vector<u32>              truecolor_front_;
    std::vector<u32>              rgb32_fb_;
    std::vector<u32>              cursor_pixels_;
    RgbaCursorView                cursor_{};
    bool                          tc_enabled_     = true;
    bool                          tc_active_      = false;
    i16                           tc_x1_          = 0;
    i16                           tc_y1_          = 0;
    i16                           tc_x2_          = 0;
    i16                           tc_y2_          = 0;
    u8                            fade_scale_     = 255U;
    u32                           palette_gen_    = 1U;
    bool                          palette_dirty_  = false;
    bool                          vsync_active_   = false;
    u64                           last_vsync_ms_  = 0ULL;
};

class SdlInput final : public IInput {
public:
    SdlInput(SdlWindowState &state, SdlVideo *video = nullptr) noexcept;
    ~SdlInput() override = default;

    static u16 translate_sdl_key(SDL_Keycode sym, SDL_Scancode scancode, u16 mod) noexcept;

    void pump_events();
    void push_key(u16 dos_key) noexcept;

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
    static constexpr size_t kKeyQueueCap = 64U;

    void update_mouse_from_window(int wx, int wy) noexcept;

    SdlWindowState &state_;
    SdlVideo       *video_          = nullptr;
    u16             key_queue_[kKeyQueueCap]{};
    size_t          key_head_       = 0U;
    size_t          key_tail_       = 0U;
    i16             mouse_x_        = 160;
    i16             mouse_y_        = 100;
    u16             mouse_buttons_  = 0U;
    bool            mouse_present_  = false;
    bool            cursor_hidden_  = false;
};

class SdlAudio final : public IAudio {
public:
    SdlAudio() = default;
    ~SdlAudio() override;

    SdlAudio(const SdlAudio &) = delete;
    SdlAudio &operator=(const SdlAudio &) = delete;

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
    static void SDLCALL audio_callback(void *userdata, Uint8 *stream, int len);
    void mix_samples(i16 *out_stereo, size_t frames);

    SDL_AudioDeviceID dev_id_      = 0U;
    bool              initialized_ = false;
    bool              has_dig_     = false;
    bool              has_midi_    = false;

    mutable std::mutex mtx_;

    /* Active 8-bit unsigned mono PCM stream */
    std::vector<u8> pcm_data_;
    u64             pcm_pos_fp_  = 0ULL; /* 16.16 fixed-point source sample position */
    u64             pcm_step_fp_ = 0ULL; /* 16.16 fixed-point step per output frame */
    u8              pcm_pan_     = 64U;
    bool            pcm_active_  = false;

    /* Active OPL3 XMIDI synth (libADLMIDI) */
    struct ADL_MIDIPlayer *adl_   = nullptr;
    std::vector<i16>       midi_scratch_;
    u8                     midi_vol_    = 100U;
    bool                   midi_active_ = false;
};

} // namespace stronghold
