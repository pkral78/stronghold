#pragma once

#include <array>
#include <string>

#include "../plat_audio.hpp"
#include "../plat_fs.hpp"
#include "../plat_input.hpp"
#include "../plat_video.hpp"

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
    void set_mode(u8 mode) override;
    void set_palette(const u8 *rgb768) override;
    void set_palette_range(const u8 *rgb, u8 start, u16 count) override;
    void wait_vsync() override;
    void present() override;
    void present_rect(i16 x1, i16 y1, i16 x2, i16 y2) override;
    u8  *screen_fb() override { return screen_fb_.data(); }
    u8  *scratch_fb() override { return scratch_fb_.data(); }

    const std::array<u8, 768> &palette() const noexcept { return palette_; }
    void get_palette(u8 *out768) const;
    bool dump_frame(const char *vga_path, const char *pal_path) const;

private:
    std::array<u8, kScreenFbSize> screen_fb_{};
    std::array<u8, kScreenFbSize> scratch_fb_{};
    std::array<u8, 768>           palette_{};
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

class HostFileSystem final : public IFileSystem {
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

    void set_root(const char *dir);

private:
    bool resolve_host_path(const char *in_path, char *out, size_t out_cap) const;

    std::string root_dir_;
};

} // namespace stronghold
