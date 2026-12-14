#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif

#include "dos_platform.hpp"

#include <cstring>
#include <dpmi.h>
#include <go32.h>
#include <sys/farptr.h>

namespace stronghold {

namespace {

i16 clamp_i16(i16 val, i16 lo, i16 hi)
{
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

} // namespace

bool DosInput::kbhit()
{
    __dpmi_regs r;

    std::memset(&r, 0, sizeof(r));
    r.h.ah = 0x01;
    __dpmi_int(0x16, &r);
    return (r.x.flags & 0x0040U) == 0U;
}

u16 DosInput::getkey()
{
    __dpmi_regs r;

    std::memset(&r, 0, sizeof(r));
    r.h.ah = 0x00;
    __dpmi_int(0x16, &r);
    return (u16)r.x.ax;
}

bool DosInput::mouse_init()
{
    __dpmi_regs r;

    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x0000;
    __dpmi_int(0x33, &r);
    if (r.x.ax == 0U) {
        mouse_present_ = false;
        return false;
    }

    mouse_present_ = true;
    mouse_reapply_bounds();
    return true;
}

void DosInput::mouse_reapply_bounds()
{
    __dpmi_regs r;

    if (!mouse_present_) {
        return;
    }

    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x0007;
    r.x.cx = 0;
    r.x.dx = 639;
    __dpmi_int(0x33, &r);

    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x0008;
    r.x.cx = 0;
    r.x.dx = 199;
    __dpmi_int(0x33, &r);

    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x000F;
    r.x.cx = 12;
    r.x.dx = 22;
    __dpmi_int(0x33, &r);
}

void DosInput::mouse_shutdown()
{
    __dpmi_regs r;

    if (!mouse_present_) {
        return;
    }
    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x000C;
    r.x.cx = 0;
    __dpmi_int(0x33, &r);
    mouse_present_ = false;
}

u16 DosInput::mouse_poll(i16 &out_x, i16 &out_y)
{
    __dpmi_regs r;

    if (!mouse_present_) {
        out_x = 0;
        out_y = 0;
        return 0U;
    }

    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x0003;
    __dpmi_int(0x33, &r);

    out_x = clamp_i16((i16)(r.x.cx >> 1), 0, 319);
    out_y = clamp_i16((i16)r.x.dx, 0, 199);
    return (u16)(r.x.bx & 0x0007U);
}

void DosInput::mouse_set_pos(i16 x, i16 y)
{
    __dpmi_regs r;

    if (!mouse_present_) {
        return;
    }
    x = clamp_i16(x, 0, 319);
    y = clamp_i16(y, 0, 199);

    std::memset(&r, 0, sizeof(r));
    r.x.ax = 0x0004;
    r.x.cx = (u16)((u16)x << 1);
    r.x.dx = (u16)y;
    __dpmi_int(0x33, &r);
}

u32 DosInput::ticks()
{
    return (u32)_farpeekl(_dos_ds, 0x046CUL);
}

void DosInput::idle()
{
}

} // namespace stronghold
