#include <cassert>
#include <cstdio>
#include <cstring>
#include <unistd.h>

#include "types.hpp"
#include "plat_video.hpp"
#include "plat_input.hpp"
#include "plat_fs.hpp"
#include "plat_audio.hpp"
#include "host/plat_host.hpp"

using namespace stronghold;

typedef struct PACKED {
    u8  a;
    u32 b;
} TestPacked5;

STATIC_ASSERT(sizeof(u8) == 1, "u8 must be 1 byte");
STATIC_ASSERT(sizeof(i8) == 1, "i8 must be 1 byte");
STATIC_ASSERT(sizeof(u16) == 2, "u16 must be 2 bytes");
STATIC_ASSERT(sizeof(i16) == 2, "i16 must be 2 bytes");
STATIC_ASSERT(sizeof(u32) == 4, "u32 must be 4 bytes");
STATIC_ASSERT(sizeof(i32) == 4, "i32 must be 4 bytes");
STATIC_ASSERT(sizeof(TestPacked5) == 5, "TestPacked5 must be 5 bytes");

static void test_types_sizes(void)
{
    RectBuf rect = { 0, 0, 319, 199, g_screen_fb };

    assert(sizeof(u8) == 1);
    assert(sizeof(i8) == 1);
    assert(sizeof(i16) == 2);
    assert(sizeof(u16) == 2);
    assert(sizeof(i32) == 4);
    assert(sizeof(u32) == 4);
    assert(sizeof(TestPacked5) == 5);
    assert(rect.x2 == 319 && rect.y2 == 199 && rect.fb == g_screen_fb);
}

static void test_fs_case_and_backslash(void)
{
    int fd;
    i32 sz;
    u8 hdr[4];
    u32 magic;
    char cfg_byte = 0;
    char cwd[512];

    assert(plat_fs_getcwd(cwd, sizeof(cwd)));
    assert(cwd[0] != '\0');

    plat_fs_set_root("original");

    fd = plat_fs_open_read("strong.sav\\game.cfg");
    assert(fd >= 0);
    sz = plat_fs_size(fd);
    assert(sz > 0);
    assert(plat_fs_read(fd, &cfg_byte, 1) == 1);
    assert(cfg_byte >= '0' && cfg_byte <= '9');
    plat_fs_close(fd);

    fd = plat_fs_open_read("strong.dat");
    assert(fd >= 0);
    sz = plat_fs_size(fd);
    assert(sz > 4);
    assert(plat_fs_read(fd, hdr, 4) == 4);
    magic = (u32)hdr[0] | ((u32)hdr[1] << 8) | ((u32)hdr[2] << 16) | ((u32)hdr[3] << 24);
    assert(magic == 0x004F24AEU);
    assert(plat_fs_size(fd) == sz);
    assert(plat_fs_seek(fd, 0, SEEK_CUR) == 4);
    plat_fs_close(fd);

    assert(plat_fs_open_read("strong.sav\\does_not_exist.bin") < 0);

    plat_fs_set_root(NULL);
}

static void test_fs_root_getcwd_and_mkdir(void)
{
    char cwd[512];
    char small[4];
    int fd;

    plat_fs_set_root(NULL);
    assert(plat_fs_getcwd(cwd, sizeof(cwd)));
    assert(cwd[0] == '/');

    plat_fs_set_root("/tmp");
    assert(plat_fs_getcwd(cwd, sizeof(cwd)));
    assert(strcmp(cwd, "/tmp") == 0);
    assert(!plat_fs_getcwd(small, sizeof(small)));

    (void)plat_fs_remove("plat_mkdir_test\\sub.bin");
    (void)rmdir("/tmp/plat_mkdir_test");

    assert(plat_fs_mkdir("plat_mkdir_test"));
    assert(plat_fs_mkdir("plat_mkdir_test")); /* EEXIST succeeds */

    fd = plat_fs_open_write("plat_mkdir_test\\sub.bin");
    assert(fd >= 0);
    assert(plat_fs_write(fd, "ok", 2) == 2);
    plat_fs_close(fd);

    assert(plat_fs_remove("plat_mkdir_test\\sub.bin"));
    assert(rmdir("/tmp/plat_mkdir_test") == 0);

    plat_fs_set_root(NULL);
}

static void test_fs_write_read_remove(void)
{
    const char *path = "/tmp/plat_test.bin";
    u8 wbuf[16];
    u8 rbuf[4];
    int fd;
    u32 i;

    plat_fs_remove(path);

    for (i = 0; i < 16; i++) {
        wbuf[i] = (u8)(0x10U + i);
    }

    fd = plat_fs_open_write(path);
    assert(fd >= 0);
    assert(plat_fs_write(fd, wbuf, 16) == 16);
    assert(plat_fs_size(fd) == 16);
    assert(plat_fs_seek(fd, 4, SEEK_SET) == 4);
    assert(plat_fs_read(fd, rbuf, 4) == 4);
    assert(rbuf[0] == 0x14 && rbuf[1] == 0x15 && rbuf[2] == 0x16 && rbuf[3] == 0x17);
    plat_fs_close(fd);

    fd = plat_fs_open_read(path);
    assert(fd >= 0);
    assert(plat_fs_seek(fd, -4, SEEK_END) == 12);
    assert(plat_fs_read(fd, rbuf, 4) == 4);
    assert(rbuf[0] == 0x1C && rbuf[1] == 0x1D && rbuf[2] == 0x1E && rbuf[3] == 0x1F);
    plat_fs_close(fd);

    assert(plat_fs_remove(path));
    assert(plat_fs_open_read(path) < 0);
    assert(!plat_fs_remove(path));

    plat_fs_set_root("/tmp");
    plat_fs_remove("plat_case_test.bin");
    fd = plat_fs_open_write("plat_case_test.bin");
    assert(fd >= 0);
    assert(plat_fs_write(fd, wbuf, 4) == 4);
    plat_fs_close(fd);
    fd = plat_fs_open_read("PLAT_CASE_TEST.BIN");
    assert(fd >= 0);
    assert(plat_fs_read(fd, rbuf, 4) == 4);
    assert(memcmp(rbuf, wbuf, 4) == 0);
    plat_fs_close(fd);
    assert(plat_fs_remove("PLAT_CASE_TEST.BIN"));
    plat_fs_set_root(NULL);
}

static void test_video_and_input_host(void)
{
    const char *vga_dump = "/tmp/plat_test_frame.vga";
    const char *pal_dump = "/tmp/plat_test_frame.pal";
    u8 pal_ef[3] = { 12, 34, 56 };
    u8 full_pal[768];
    u8 out_pal[768];
    i16 mx = -1, my = -1;
    u16 btn;
    u32 t0;
    int fd;

    plat_video_set_mode(0x13);
    memset(full_pal, 0, sizeof(full_pal));
    plat_video_set_palette(full_pal);
    plat_video_set_palette_range(pal_ef, 0xEF, 1);

    plat_host_get_palette(out_pal);
    assert(out_pal[0xEF * 3 + 0] == 12);
    assert(out_pal[0xEF * 3 + 1] == 34);
    assert(out_pal[0xEF * 3 + 2] == 56);

    g_screen_fb[0] = 0xEF;
    g_screen_fb[63999] = 0x55;
    g_scratch_fb[0] = 0x11;
    plat_video_wait_vsync();
    plat_video_present();
    plat_video_present_rect(0, 0, 15, 15);

    plat_fs_remove(vga_dump);
    plat_fs_remove(pal_dump);
    assert(plat_host_dump_frame(vga_dump, pal_dump));
    fd = plat_fs_open_read(vga_dump);
    assert(fd >= 0 && plat_fs_size(fd) == 64000);
    plat_fs_close(fd);
    fd = plat_fs_open_read(pal_dump);
    assert(fd >= 0 && plat_fs_size(fd) == 768);
    plat_fs_close(fd);
    plat_fs_remove(vga_dump);
    plat_fs_remove(pal_dump);

    assert(!plat_kbhit());
    plat_host_push_key(0x4800);
    plat_host_push_key(0x1C0D);
    assert(plat_kbhit());
    assert(plat_getkey() == 0x4800);
    assert(plat_kbhit());
    assert(plat_getkey() == 0x1C0D);
    assert(!plat_kbhit());

    assert(plat_mouse_init());
    plat_host_set_mouse(230, 70, 1);
    btn = plat_mouse_poll(&mx, &my);
    assert(btn == 1 && mx == 230 && my == 70);

    plat_mouse_set_pos(100, 50);
    btn = plat_mouse_poll(&mx, &my);
    assert(mx == 100 && my == 50);

    plat_host_set_mouse(400, -5, 7);
    btn = plat_mouse_poll(&mx, &my);
    assert(btn == 7 && mx == 319 && my == 0);
    plat_mouse_shutdown();

    t0 = plat_ticks();
    plat_host_advance_ticks(18);
    assert(plat_ticks() == t0 + 18U);
    plat_idle();
}

static void test_audio_null(void)
{
    const u8 dummy[4] = { 1, 2, 3, 4 };
    PlatAudioConfig cfg = { true, true };

    assert(plat_audio_init(&cfg));
    assert(!plat_audio_has_dig());
    assert(!plat_audio_has_midi());
    assert(!plat_audio_dig_playing());
    assert(!plat_audio_midi_playing());
    plat_audio_play_pcm(dummy, sizeof(dummy), 11025, 0x40);
    plat_audio_set_pan(0x20);
    plat_audio_stop_dig();
    plat_audio_play_xmi(dummy, sizeof(dummy), 100);
    plat_audio_set_midi_vol(80);
    plat_audio_stop_midi();
    plat_audio_shutdown();
}

int main(void)
{
    test_types_sizes();
    test_fs_case_and_backslash();
    test_fs_root_getcwd_and_mkdir();
    test_fs_write_read_remove();
    test_video_and_input_host();
    test_audio_null();
    printf("PASS\n");
    return 0;
}
