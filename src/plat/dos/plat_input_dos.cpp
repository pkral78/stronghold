#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif

#include "../plat_input.hpp"

#include <dpmi.h>
#include <go32.h>
#include <string.h>
#include <sys/farptr.h>

namespace stronghold {

static bool s_mouse_present = false;

static i16 clamp_i16(i16 val, i16 lo, i16 hi)
{
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

bool plat_kbhit(void)
{
    __dpmi_regs r;

    memset(&r, 0, sizeof(r));
    r.h.ah = 0x01;
    __dpmi_int(0x16, &r);
    return (r.x.flags & 0x0040U) == 0U;
}

u16 plat_getkey(void)
{
    __dpmi_regs r;

    memset(&r, 0, sizeof(r));
    r.h.ah = 0x00;
    __dpmi_int(0x16, &r);
    return (u16)r.x.ax;
}

bool plat_mouse_init(void)
{
    __dpmi_regs r;

    memset(&r, 0, sizeof(r));
    r.x.ax = 0x0000;
    __dpmi_int(0x33, &r);
    if (r.x.ax == 0U) {
        s_mouse_present = false;
        return false;
    }

    memset(&r, 0, sizeof(r));
    r.x.ax = 0x0007;
    r.x.cx = 0;
    r.x.dx = 639;
    __dpmi_int(0x33, &r);

    memset(&r, 0, sizeof(r));
    r.x.ax = 0x0008;
    r.x.cx = 0;
    r.x.dx = 199;
    __dpmi_int(0x33, &r);

    memset(&r, 0, sizeof(r));
    r.x.ax = 0x000F;
    r.x.cx = 12;
    r.x.dx = 22;
    __dpmi_int(0x33, &r);

    s_mouse_present = true;
    return true;
}

void plat_mouse_shutdown(void)
{
    __dpmi_regs r;

    if (!s_mouse_present) {
        return;
    }
    memset(&r, 0, sizeof(r));
    r.x.ax = 0x000C;
    r.x.cx = 0;
    __dpmi_int(0x33, &r);
    s_mouse_present = false;
}

u16 plat_mouse_poll(i16 *out_x, i16 *out_y)
{
    __dpmi_regs r;
    i16 x;
    i16 y;

    if (!s_mouse_present) {
        if (out_x != NULL) {
            *out_x = 0;
        }
        if (out_y != NULL) {
            *out_y = 0;
        }
        return 0U;
    }

    memset(&r, 0, sizeof(r));
    r.x.ax = 0x0003;
    __dpmi_int(0x33, &r);

    x = clamp_i16((i16)(r.x.cx >> 1), 0, 319);
    y = clamp_i16((i16)r.x.dx, 0, 199);

    if (out_x != NULL) {
        *out_x = x;
    }
    if (out_y != NULL) {
        *out_y = y;
    }
    return (u16)(r.x.bx & 0x0007U);
}

void plat_mouse_set_pos(i16 x, i16 y)
{
    __dpmi_regs r;

    if (!s_mouse_present) {
        return;
    }
    x = clamp_i16(x, 0, 319);
    y = clamp_i16(y, 0, 199);

    memset(&r, 0, sizeof(r));
    r.x.ax = 0x0004;
    r.x.cx = (u16)((u16)x << 1);
    r.x.dx = (u16)y;
    __dpmi_int(0x33, &r);
}

u32 plat_ticks(void)
{
    return (u32)_farpeekl(_dos_ds, 0x046CUL);
}

void plat_idle(void)
{
}

} // namespace stronghold
