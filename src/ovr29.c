#include "globals.h"

void far ovr29_init(void)
{
    int i;

    for (i = 0; i < 3; i++) {
        g_anim_ptrs[i] = (void far * far *)ovr17_alloc((dword)((word)g_anim_counts[i] * 4));
    }
}

void far ovr29_draw(int slot, byte anim_type, int x, int y, RectSeg far *clip)
{
    byte frame;

    frame = g_slot_frame[slot + 2];
    if (frame >= g_anim_counts[anim_type - 1]) {
        frame = 0;
    }
    ovr06_blit(g_anim_ptrs[anim_type - 1][frame], x, y, clip, 16, 0);
    frame++;
    g_slot_frame[slot + 2] = frame;
    g_anim_dirty = 1;
}
