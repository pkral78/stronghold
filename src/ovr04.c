#include <stdio.h>
#include <stdlib.h>
#include <dos.h>
#include "globals.h"

void far fatal_error(int err)
{
    if (err && err < 0x80) {
        printf("\n\rError %d\n", err);
        ovr00_wait_key();
    }
    ovr00_set_video_mode(3);
    if (err >= 0x80) {
        printf("%s\n", err_msgs[err - 0x80]);
    } else if (err) {
        printf("Error %d %d.  (Give Cathryn BOTH numbers.)\n", g_sub_err, err);
    }
    if (g_mouse_active) {
        ovr00_mouse_shutdown();
    }
    if (g_sound_active) {
        ovr00_sound_shutdown();
    }
    if (g_buf1) {
        snd_drv_free(FP_SEG(g_buf1));
    }
    if (g_buf2) {
        snd_drv_free(FP_SEG(g_buf2));
    }
    if (g_dat_fd >= 0) {
        ovr17_close_file(g_dat_fd);
    }
    xms_free();
    ems_free();
    ovr09_cleanup(g_sav_path);
    if (err) {
        exit(0x80);
    } else {
        exit(0);
    }
}
