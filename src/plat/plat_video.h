#ifndef PLAT_VIDEO_H
#define PLAT_VIDEO_H

#include "types.h"

/* Screen/target rectangle + flat framebuffer pointer (replaces 16-bit RectSeg) */
typedef struct {
    i16 x1;
    i16 y1;
    i16 x2;
    i16 y2;
    u8 *fb;
} RectBuf;

extern u8 g_screen_fb[64000];
extern u8 g_scratch_fb[64000];

void plat_video_set_mode(u8 mode);
void plat_video_set_palette(const u8 *rgb768);
void plat_video_set_palette_range(const u8 *rgb, u8 start, u16 count);
void plat_video_wait_vsync(void);
void plat_video_present(void);
void plat_video_present_rect(i16 x1, i16 y1, i16 x2, i16 y2);

#endif /* PLAT_VIDEO_H */
