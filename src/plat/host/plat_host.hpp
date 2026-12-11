#pragma once

#include "types.hpp"

namespace stronghold {

typedef enum {
    PLAT_HOST_EVT_TICKS = 0,
    PLAT_HOST_EVT_KBHIT,
    PLAT_HOST_EVT_GETKEY,
    PLAT_HOST_EVT_MOUSE_POLL
} PlatHostEvent;

typedef void (*PlatHostHook)(PlatHostEvent evt);

void plat_host_set_hook(PlatHostHook hook);
void plat_host_push_key(u16 key);
void plat_host_set_mouse(i16 x, i16 y, u16 buttons);
void plat_host_advance_ticks(u32 delta);
void plat_host_get_palette(u8 *out768);
bool plat_host_dump_frame(const char *vga_path, const char *pal_path);


} // namespace stronghold
