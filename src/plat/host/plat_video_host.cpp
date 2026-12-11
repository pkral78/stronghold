#include "../plat_video.hpp"
#include "plat_host.hpp"

#include <stdio.h>
#include <string.h>

namespace stronghold {

u8 g_screen_fb[64000];
u8 g_scratch_fb[64000];

static u8 s_palette[768];

static bool write_blob(const char *path, const void *data, size_t len)
{
    FILE *fp = fopen(path, "wb");
    bool ok;

    if (fp == NULL) {
        return false;
    }
    ok = (fwrite(data, 1, len, fp) == len);
    if (fclose(fp) != 0) {
        ok = false;
    }
    return ok;
}

void plat_video_set_mode(u8 mode)
{
    if (mode == 0x13U) {
        memset(g_screen_fb, 0, sizeof(g_screen_fb));
    }
}

void plat_video_set_palette_range(const u8 *rgb, u8 start, u16 count)
{
    u16 i;

    if (rgb == NULL || count == 0U) {
        return;
    }
    for (i = 0; i < count; i++) {
        u8 idx = (u8)((start + i) & 0xFFU);
        u32 src = (u32)i * 3U;
        u32 dst = (u32)idx * 3U;
        s_palette[dst + 0U] = rgb[src + 0U];
        s_palette[dst + 1U] = rgb[src + 1U];
        s_palette[dst + 2U] = rgb[src + 2U];
    }
}

void plat_video_set_palette(const u8 *rgb768)
{
    plat_video_set_palette_range(rgb768, 0, 256);
}

void plat_video_wait_vsync(void)
{
}

void plat_video_present(void)
{
}

void plat_video_present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
    (void)x1;
    (void)y1;
    (void)x2;
    (void)y2;
}

void plat_host_get_palette(u8 *out768)
{
    if (out768 != NULL) {
        memcpy(out768, s_palette, sizeof(s_palette));
    }
}

bool plat_host_dump_frame(const char *vga_path, const char *pal_path)
{
    if (vga_path != NULL && !write_blob(vga_path, g_screen_fb, sizeof(g_screen_fb))) {
        return false;
    }
    if (pal_path != NULL && !write_blob(pal_path, s_palette, sizeof(s_palette))) {
        return false;
    }
    return true;
}

} // namespace stronghold
