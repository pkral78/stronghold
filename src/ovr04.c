#include <stdio.h>
#include <stdlib.h>
#include "plat_audio.h"
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

void fatal_error(int err)
{
    if (err && err < 0x80) {
        printf("\n\rError %d\n", err);
        (void)plat_getkey();
    }
    plat_video_set_mode(0x03);
    if (err >= 0x80) {
        printf("%s\n", err_msgs[err - 0x80]);
    } else if (err) {
        printf("Error %d %d.  (Give Cathryn BOTH numbers.)\n", (int)g_sub_err, err);
    }
    if (g_mouse_active) {
        plat_mouse_shutdown();
    }
    plat_audio_shutdown();
    if (g_dat_fd >= 0) {
        ovr17_close_file((i16)g_dat_fd);
    }
    ovr17_shutdown();
    ovr09_cleanup(g_sav_path);
    if (err) {
        exit(0x80);
    } else {
        exit(0);
    }
}
