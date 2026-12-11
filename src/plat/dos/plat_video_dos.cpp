#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif

#include "../plat_video.hpp"

#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <string.h>

namespace stronghold {

u8 g_screen_fb[64000];
u8 g_scratch_fb[64000];

void plat_video_set_mode(u8 mode)
{
    __dpmi_regs r;

    memset(&r, 0, sizeof(r));
    r.x.ax = (u16)mode;
    __dpmi_int(0x10, &r);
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
    outportb(0x3C8U, start);
    for (i = 0; i < count; i++) {
        u32 base = (u32)i * 3U;
        outportb(0x3C9U, rgb[base + 0U]);
        outportb(0x3C9U, rgb[base + 1U]);
        outportb(0x3C9U, rgb[base + 2U]);
    }
}

void plat_video_set_palette(const u8 *rgb768)
{
    plat_video_set_palette_range(rgb768, 0, 256);
}

void plat_video_wait_vsync(void)
{
    while ((inportb(0x3DAU) & 0x08U) != 0U) {
    }
    while ((inportb(0x3DAU) & 0x08U) == 0U) {
    }
}

void plat_video_present(void)
{
    dosmemput(g_screen_fb, sizeof(g_screen_fb), 0xA0000UL);
}

void plat_video_present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
    i16 y;

    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 > 319) {
        x2 = 319;
    }
    if (y2 > 199) {
        y2 = 199;
    }
    if (x1 > x2 || y1 > y2) {
        return;
    }

    if (x1 == 0 && x2 == 319) {
        u32 off = (u32)y1 * 320U;
        u32 bytes = (u32)(y2 - y1 + 1) * 320U;
        dosmemput(g_screen_fb + off, bytes, 0xA0000UL + off);
        return;
    }

    for (y = y1; y <= y2; y++) {
        u32 off = (u32)y * 320U + (u32)x1;
        u32 width = (u32)(x2 - x1 + 1);
        dosmemput(g_screen_fb + off, width, 0xA0000UL + off);
    }
}

} // namespace stronghold
