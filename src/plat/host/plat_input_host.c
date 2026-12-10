#include "../plat_input.h"
#include "plat_host.h"

#define HOST_KEY_QUEUE_CAP 256U

static u16 s_key_queue[HOST_KEY_QUEUE_CAP];
static u16 s_key_head = 0;
static u16 s_key_tail = 0;
static u16 s_key_count = 0;

static i16 s_mouse_x = 0;
static i16 s_mouse_y = 0;
static u16 s_mouse_buttons = 0;
static bool s_mouse_active = false;

static u32 s_ticks = 0;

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

void plat_host_push_key(u16 key)
{
    if (s_key_count >= HOST_KEY_QUEUE_CAP) {
        return;
    }
    s_key_queue[s_key_tail] = key;
    s_key_tail = (u16)((s_key_tail + 1U) % HOST_KEY_QUEUE_CAP);
    s_key_count++;
}

bool plat_kbhit(void)
{
    return s_key_count > 0U;
}

u16 plat_getkey(void)
{
    u16 key;

    if (s_key_count == 0U) {
        return 0U;
    }
    key = s_key_queue[s_key_head];
    s_key_head = (u16)((s_key_head + 1U) % HOST_KEY_QUEUE_CAP);
    s_key_count--;
    return key;
}

bool plat_mouse_init(void)
{
    s_mouse_active = true;
    s_mouse_x = 0;
    s_mouse_y = 0;
    s_mouse_buttons = 0;
    return true;
}

void plat_mouse_shutdown(void)
{
    s_mouse_active = false;
}

u16 plat_mouse_poll(i16 *out_x, i16 *out_y)
{
    if (!s_mouse_active) {
        if (out_x != NULL) {
            *out_x = 0;
        }
        if (out_y != NULL) {
            *out_y = 0;
        }
        return 0U;
    }
    if (out_x != NULL) {
        *out_x = s_mouse_x;
    }
    if (out_y != NULL) {
        *out_y = s_mouse_y;
    }
    return (u16)(s_mouse_buttons & 0x0007U);
}

void plat_mouse_set_pos(i16 x, i16 y)
{
    s_mouse_x = clamp_i16(x, 0, 319);
    s_mouse_y = clamp_i16(y, 0, 199);
}

void plat_host_set_mouse(i16 x, i16 y, u16 buttons)
{
    s_mouse_x = clamp_i16(x, 0, 319);
    s_mouse_y = clamp_i16(y, 0, 199);
    s_mouse_buttons = (u16)(buttons & 0x0007U);
}

u32 plat_ticks(void)
{
    return s_ticks;
}

void plat_host_advance_ticks(u32 delta)
{
    s_ticks += delta;
}
