#ifndef PLAT_INPUT_H
#define PLAT_INPUT_H

#include "types.h"

bool plat_kbhit(void);
u16  plat_getkey(void);
bool plat_mouse_init(void);
void plat_mouse_shutdown(void);
u16  plat_mouse_poll(i16 *out_x, i16 *out_y);
void plat_mouse_set_pos(i16 x, i16 y);
u32  plat_ticks(void);

/* Called inside polling/wait loops to yield CPU time and pump OS/window events
 * on native backends (no-op on DOS and headless host). */
void plat_idle(void);

#endif /* PLAT_INPUT_H */
