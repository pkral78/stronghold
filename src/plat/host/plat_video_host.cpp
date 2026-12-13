#include "plat_host.hpp"

#include <cstdio>
#include <cstring>

namespace stronghold {

namespace {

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

} // namespace

void HostVideo::set_mode(u8 mode)
{
    if (mode == 0x13U) {
        screen_fb_.fill(0);
    }
}

void HostVideo::set_palette_range(const u8 *rgb, u8 start, u16 count)
{
    if (rgb == nullptr || count == 0U) {
        return;
    }
    for (u16 i = 0; i < count; i++) {
        u8 idx = (u8)((start + i) & 0xFFU);
        u32 src = (u32)i * 3U;
        u32 dst = (u32)idx * 3U;
        palette_[dst + 0U] = rgb[src + 0U];
        palette_[dst + 1U] = rgb[src + 1U];
        palette_[dst + 2U] = rgb[src + 2U];
    }
}

void HostVideo::set_palette(const u8 *rgb768)
{
    set_palette_range(rgb768, 0, 256);
}

void HostVideo::wait_vsync()
{
}

void HostVideo::present()
{
    present_count_++;
}

void HostVideo::present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
    (void)x1;
    (void)y1;
    (void)x2;
    (void)y2;
    present_count_++;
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

} // namespace stronghold
