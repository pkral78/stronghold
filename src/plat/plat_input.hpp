#pragma once

#include "types.hpp"

namespace stronghold {

class IInput {
public:
    virtual ~IInput() = default;
    virtual bool kbhit() = 0;
    virtual u16  getkey() = 0;
    virtual bool mouse_init() = 0;
    virtual void mouse_shutdown() = 0;
    virtual u16  mouse_poll(i16 &out_x, i16 &out_y) = 0;
    virtual void mouse_set_pos(i16 x, i16 y) = 0;
    virtual u32  ticks() = 0;
    /* Called inside polling/wait loops to yield CPU time and pump OS/window events
     * on native backends (no-op on DOS and headless host). */
    virtual void idle() = 0;
    /* Re-applies mouse coordinate bounds after video mode changes (e.g., VBE INT 10h 4F02h). */
    virtual void mouse_reapply_bounds() {}
};

} // namespace stronghold
