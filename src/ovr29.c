/*
 * OVR_29: Animation frame helper
 */
#include "globals.h"

void ovr29_init(void)
{
    i16 i;

    for (i = 0; i < 3; i++) {
        g_anim_ptrs[i] = (void **)ovr17_alloc((u32)g_anim_counts[i] * (u32)sizeof(void *));
    }
}

void ovr29_draw(i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip)
{
    u8 frame;

    frame = g_slot_frame[slot + 2];
    if (frame >= g_anim_counts[anim_type - 1]) {
        frame = 0;
    }
    ovr06_blit(g_anim_ptrs[anim_type - 1][frame], x, y, clip, 16, 0);
    frame++;
    g_slot_frame[slot + 2] = frame;
    g_anim_dirty = 1;
}
