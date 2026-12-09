typedef unsigned char byte;

extern byte g_anim_counts[];
extern byte g_slot_frame[];
extern byte g_anim_dirty;
extern void far * far * far g_anim_ptrs[];

extern void far * far ovr17_alloc(unsigned long size);
extern void far ovr06_blit(void far *sprite, int a3, int a4, int a5, int a6, int a7, int a8);

void ovr29_init(void)
{
    int i;

    for (i = 0; i < 3; i++) {
        g_anim_ptrs[i] = (void far * far *)ovr17_alloc((unsigned long)((unsigned)g_anim_counts[i] * 4));
    }
}

void ovr29_draw(int slot, byte anim_type, int a3, int a4, int a5, int a6)
{
    byte frame;

    frame = g_slot_frame[slot];
    if (frame >= g_anim_counts[anim_type - 1]) {
        frame = 0;
    }
    ovr06_blit(g_anim_ptrs[anim_type - 1][frame], a3, a4, a5, a6, 16, 0);
    frame++;
    g_slot_frame[slot] = frame;
    g_anim_dirty = 1;
}
