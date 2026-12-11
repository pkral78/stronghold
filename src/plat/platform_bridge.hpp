#pragma once

/*
 * Temporary Wave 2-4 bridge forwarding legacy plat_* calls and g_screen_fb /
 * g_scratch_fb to the active Platform instance. Deleted in Task 5 once GameApp
 * passes Platform& directly to every subsystem.
 */

#include <cassert>

#include "platform.hpp"

namespace stronghold {

inline Platform *g_plat_bridge = nullptr;

inline Platform &plat_bridge()
{
    assert(g_plat_bridge != nullptr);
    return *g_plat_bridge;
}

class ScopedPlatformBridge {
public:
    explicit ScopedPlatformBridge(Platform &plat) noexcept
        : prev_(g_plat_bridge)
    {
        g_plat_bridge = &plat;
    }

    ~ScopedPlatformBridge() noexcept
    {
        g_plat_bridge = prev_;
    }

    ScopedPlatformBridge(const ScopedPlatformBridge &) = delete;
    ScopedPlatformBridge &operator=(const ScopedPlatformBridge &) = delete;

private:
    Platform *prev_;
};

using PlatAudioConfig = AudioConfig;

/* Video forwarding */
inline void plat_video_set_mode(u8 mode)
{
    plat_bridge().video.set_mode(mode);
}

inline void plat_video_set_palette(const u8 *rgb768)
{
    plat_bridge().video.set_palette(rgb768);
}

inline void plat_video_set_palette_range(const u8 *rgb, u8 start, u16 count)
{
    plat_bridge().video.set_palette_range(rgb, start, count);
}

inline void plat_video_wait_vsync()
{
    plat_bridge().video.wait_vsync();
}

inline void plat_video_present()
{
    plat_bridge().video.present();
}

inline void plat_video_present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
    plat_bridge().video.present_rect(x1, y1, x2, y2);
}

/* Input forwarding */
inline bool plat_kbhit()
{
    return plat_bridge().input.kbhit();
}

inline u16 plat_getkey()
{
    return plat_bridge().input.getkey();
}

inline bool plat_mouse_init()
{
    return plat_bridge().input.mouse_init();
}

inline void plat_mouse_shutdown()
{
    plat_bridge().input.mouse_shutdown();
}

inline u16 plat_mouse_poll(i16 *out_x, i16 *out_y)
{
    i16 x = 0;
    i16 y = 0;
    u16 btn = plat_bridge().input.mouse_poll(x, y);
    if (out_x != nullptr) {
        *out_x = x;
    }
    if (out_y != nullptr) {
        *out_y = y;
    }
    return btn;
}

inline void plat_mouse_set_pos(i16 x, i16 y)
{
    plat_bridge().input.mouse_set_pos(x, y);
}

inline u32 plat_ticks()
{
    return plat_bridge().input.ticks();
}

inline void plat_idle()
{
    plat_bridge().input.idle();
}

/* FileSystem forwarding */
inline int plat_fs_open_read(const char *path)
{
    return plat_bridge().fs.open_read(path);
}

inline int plat_fs_open_write(const char *path)
{
    return plat_bridge().fs.open_write(path);
}

inline i32 plat_fs_read(int fd, void *buf, u32 len)
{
    return plat_bridge().fs.read(fd, buf, len);
}

inline i32 plat_fs_write(int fd, const void *buf, u32 len)
{
    return plat_bridge().fs.write(fd, buf, len);
}

inline i32 plat_fs_seek(int fd, i32 offset, int whence)
{
    return plat_bridge().fs.seek(fd, offset, whence);
}

inline i32 plat_fs_size(int fd)
{
    return plat_bridge().fs.size(fd);
}

inline void plat_fs_close(int fd)
{
    plat_bridge().fs.close(fd);
}

inline bool plat_fs_remove(const char *path)
{
    return plat_bridge().fs.remove(path);
}

inline bool plat_fs_mkdir(const char *path)
{
    return plat_bridge().fs.mkdir(path);
}

inline bool plat_fs_getcwd(char *buf, u32 size)
{
    return plat_bridge().fs.getcwd(buf, size);
}

/* Audio forwarding */
inline bool plat_audio_init(const AudioConfig *cfg)
{
    AudioConfig def{ true, true };
    return plat_bridge().audio.init(cfg != nullptr ? *cfg : def);
}

inline void plat_audio_shutdown()
{
    plat_bridge().audio.shutdown();
}

inline bool plat_audio_has_dig()
{
    return plat_bridge().audio.has_dig();
}

inline bool plat_audio_has_midi()
{
    return plat_bridge().audio.has_midi();
}

inline bool plat_audio_dig_playing()
{
    return plat_bridge().audio.dig_playing();
}

inline bool plat_audio_midi_playing()
{
    return plat_bridge().audio.midi_playing();
}

inline void plat_audio_play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan)
{
    plat_bridge().audio.play_pcm(pcm, len, rate_hz, pan);
}

inline void plat_audio_stop_dig()
{
    plat_bridge().audio.stop_dig();
}

inline void plat_audio_set_pan(u8 pan)
{
    plat_bridge().audio.set_pan(pan);
}

inline void plat_audio_play_xmi(const u8 *xmi, u32 len, u8 vol)
{
    plat_bridge().audio.play_xmi(xmi, len, vol);
}

inline void plat_audio_stop_midi()
{
    plat_bridge().audio.stop_midi();
}

inline void plat_audio_set_midi_vol(u8 vol)
{
    plat_bridge().audio.set_midi_vol(vol);
}

} // namespace stronghold

#define g_screen_fb  (::stronghold::plat_bridge().video.screen_fb())
#define g_scratch_fb (::stronghold::plat_bridge().video.scratch_fb())
