#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif

#include "dos_platform.hpp"

#include <cstring>
#include <dpmi.h>
#include <go32.h>
#include <pc.h>

namespace stronghold {

void DosVideo::set_mode(u8 mode)
{
    __dpmi_regs r;

    std::memset(&r, 0, sizeof(r));
    r.x.ax = (u16)mode;
    __dpmi_int(0x10, &r);
    if (mode == 0x13U) {
        screen_fb_.fill(0);
    }
}

void DosVideo::set_palette_range(const u8 *rgb, u8 start, u16 count)
{
    if (rgb == nullptr || count == 0U) {
        return;
    }
    outportb(0x3C8U, start);
    for (u16 i = 0; i < count; i++) {
        u32 base = (u32)i * 3U;
        outportb(0x3C9U, rgb[base + 0U]);
        outportb(0x3C9U, rgb[base + 1U]);
        outportb(0x3C9U, rgb[base + 2U]);
    }
}

void DosVideo::set_palette(const u8 *rgb768)
{
    set_palette_range(rgb768, 0, 256);
}

void DosVideo::wait_vsync()
{
    while ((inportb(0x3DAU) & 0x08U) != 0U) {
    }
    while ((inportb(0x3DAU) & 0x08U) == 0U) {
    }
}

void DosVideo::present()
{
    dosmemput(screen_fb_.data(), screen_fb_.size(), 0xA0000UL);
}

void DosVideo::present_rect(i16 x1, i16 y1, i16 x2, i16 y2)
{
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
        dosmemput(screen_fb_.data() + off, bytes, 0xA0000UL + off);
        return;
    }

    for (i16 y = y1; y <= y2; y++) {
        u32 off = (u32)y * 320U + (u32)x1;
        u32 width = (u32)(x2 - x1 + 1);
        dosmemput(screen_fb_.data() + off, width, 0xA0000UL + off);
    }
}

} // namespace stronghold
