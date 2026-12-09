#include <stdio.h>
#include <stdlib.h>
#include <dos.h>

extern void far ovr00_wait_key(void);
extern void far ovr00_set_video_mode(int mode);
extern void far ovr00_mouse_shutdown(void);
extern void far ovr00_sound_shutdown(void);
extern void far res_freemem(unsigned seg);
extern void far ovr17_close_file(int fd);
extern void far res_restore_1(void);
extern void far res_restore_2(void);
extern void far ovr09_cleanup(char far *path);

extern char *err_msgs[];
extern int g_sub_err;
extern int far g_mouse_active;
extern char far g_sound_active;
extern void far * far g_buf1;
extern void far * far g_buf2;
extern int far g_dat_fd;
extern char far g_sav_path[];

void fatal_error(int err)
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
        res_freemem(FP_SEG(g_buf1));
    }
    if (g_buf2) {
        res_freemem(FP_SEG(g_buf2));
    }
    if (g_dat_fd >= 0) {
        ovr17_close_file(g_dat_fd);
    }
    res_restore_1();
    res_restore_2();
    ovr09_cleanup(g_sav_path);
    if (err) {
        exit(0x80);
    } else {
        exit(0);
    }
}
