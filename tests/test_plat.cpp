#include <cassert>
#include <cstdio>
#include <cstring>
#include <unistd.h>

#include "types.hpp"
#include "game_types.hpp"
#include "platform.hpp"
#include "host/plat_host.hpp"

using namespace stronghold;

struct PACKED TestPacked5 {
    u8  a;
    u32 b;
};

STATIC_ASSERT(sizeof(u8) == 1, "u8 must be 1 byte");
STATIC_ASSERT(sizeof(i8) == 1, "i8 must be 1 byte");
STATIC_ASSERT(sizeof(u16) == 2, "u16 must be 2 bytes");
STATIC_ASSERT(sizeof(i16) == 2, "i16 must be 2 bytes");
STATIC_ASSERT(sizeof(u32) == 4, "u32 must be 4 bytes");
STATIC_ASSERT(sizeof(i32) == 4, "i32 must be 4 bytes");
STATIC_ASSERT(sizeof(TestPacked5) == 5, "TestPacked5 must be 5 bytes");

static void test_types_sizes()
{
    HostVideo video;
    RectBuf rect = { 0, 0, 319, 199, video.screen_fb() };

    assert(sizeof(u8) == 1);
    assert(sizeof(i8) == 1);
    assert(sizeof(i16) == 2);
    assert(sizeof(u16) == 2);
    assert(sizeof(i32) == 4);
    assert(sizeof(u32) == 4);
    assert(sizeof(TestPacked5) == 5);
    assert(rect.x2 == 319 && rect.y2 == 199 && rect.fb == video.screen_fb());
    assert(video.screen_fb() != nullptr);
    assert(video.scratch_fb() != nullptr);
    assert(video.screen_fb() != video.scratch_fb());
}

static void test_fs_case_and_backslash()
{
    HostFileSystem host_fs;
    IFileSystem &fs = host_fs;
    int fd;
    i32 sz;
    u8 hdr[4];
    u32 magic;
    char cfg_byte = 0;
    char cwd[512];

    assert(fs.getcwd(cwd, sizeof(cwd)));
    assert(cwd[0] != '\0');

    host_fs.set_root("original");

    fd = fs.open_read("strong.sav\\game.cfg");
    assert(fd >= 0);
    sz = fs.size(fd);
    assert(sz > 0);
    assert(fs.read(fd, &cfg_byte, 1) == 1);
    assert(cfg_byte >= '0' && cfg_byte <= '9');
    fs.close(fd);

    fd = fs.open_read("strong.dat");
    assert(fd >= 0);
    sz = fs.size(fd);
    assert(sz > 4);
    assert(fs.read(fd, hdr, 4) == 4);
    magic = (u32)hdr[0] | ((u32)hdr[1] << 8) | ((u32)hdr[2] << 16) | ((u32)hdr[3] << 24);
    assert(magic == 0x004F24AEU);
    assert(fs.size(fd) == sz);
    assert(fs.seek(fd, 0, SEEK_CUR) == 4);
    fs.close(fd);

    assert(fs.open_read("strong.sav\\does_not_exist.bin") < 0);

    host_fs.set_root(nullptr);
}

static void test_fs_root_getcwd_and_mkdir()
{
    HostFileSystem host_fs;
    HostFileSystem other_fs;
    IFileSystem &fs = host_fs;
    char cwd[512];
    char other_cwd[512];
    char small[4];
    int fd;

    host_fs.set_root(nullptr);
    assert(fs.getcwd(cwd, sizeof(cwd)));
    assert(cwd[0] == '/');

    /* Verify per-instance root isolation (no shared global root) */
    host_fs.set_root("/tmp");
    assert(fs.getcwd(cwd, sizeof(cwd)));
    assert(strcmp(cwd, "/tmp") == 0);
    assert(other_fs.getcwd(other_cwd, sizeof(other_cwd)));
    assert(strcmp(other_cwd, "/tmp") != 0);
    assert(!fs.getcwd(small, sizeof(small)));

    (void)fs.remove("plat_mkdir_test\\sub.bin");
    (void)rmdir("/tmp/plat_mkdir_test");

    assert(fs.mkdir("plat_mkdir_test"));
    assert(fs.mkdir("plat_mkdir_test")); /* EEXIST succeeds */

    fd = fs.open_write("plat_mkdir_test\\sub.bin");
    assert(fd >= 0);
    assert(fs.write(fd, "ok", 2) == 2);
    fs.close(fd);

    assert(fs.remove("plat_mkdir_test\\sub.bin"));
    assert(rmdir("/tmp/plat_mkdir_test") == 0);

    host_fs.set_root(nullptr);
}

static void test_fs_write_read_remove()
{
    HostFileSystem host_fs;
    IFileSystem &fs = host_fs;
    const char *path = "/tmp/plat_test.bin";
    u8 wbuf[16];
    u8 rbuf[4];
    int fd;

    fs.remove(path);

    for (u32 i = 0; i < 16; i++) {
        wbuf[i] = (u8)(0x10U + i);
    }

    fd = fs.open_write(path);
    assert(fd >= 0);
    assert(fs.write(fd, wbuf, 16) == 16);
    assert(fs.size(fd) == 16);
    assert(fs.seek(fd, 4, SEEK_SET) == 4);
    assert(fs.read(fd, rbuf, 4) == 4);
    assert(rbuf[0] == 0x14 && rbuf[1] == 0x15 && rbuf[2] == 0x16 && rbuf[3] == 0x17);
    fs.close(fd);

    fd = fs.open_read(path);
    assert(fd >= 0);
    assert(fs.seek(fd, -4, SEEK_END) == 12);
    assert(fs.read(fd, rbuf, 4) == 4);
    assert(rbuf[0] == 0x1C && rbuf[1] == 0x1D && rbuf[2] == 0x1E && rbuf[3] == 0x1F);
    fs.close(fd);

    assert(fs.remove(path));
    assert(fs.open_read(path) < 0);
    assert(!fs.remove(path));

    host_fs.set_root("/tmp");
    fs.remove("plat_case_test.bin");
    fd = fs.open_write("plat_case_test.bin");
    assert(fd >= 0);
    assert(fs.write(fd, wbuf, 4) == 4);
    fs.close(fd);
    fd = fs.open_read("PLAT_CASE_TEST.BIN");
    assert(fd >= 0);
    assert(fs.read(fd, rbuf, 4) == 4);
    assert(memcmp(rbuf, wbuf, 4) == 0);
    fs.close(fd);
    assert(fs.remove("PLAT_CASE_TEST.BIN"));
    host_fs.set_root(nullptr);
}

class RecordingHook final : public IHostHook {
public:
    explicit RecordingHook(HostInput &input) : input_(input) {}

    void on_host_event(HostEvent evt) override
    {
        if (evt == HostEvent::Ticks) {
            ticks_calls++;
        } else if (evt == HostEvent::KbHit) {
            kbhit_calls++;
        } else if (evt == HostEvent::GetKey) {
            getkey_calls++;
            input_.push_key(0x3920);
        } else if (evt == HostEvent::MousePoll) {
            mouse_calls++;
        }
    }

    int ticks_calls  = 0;
    int kbhit_calls  = 0;
    int getkey_calls = 0;
    int mouse_calls  = 0;

private:
    HostInput &input_;
};

static void test_platform_bundle_video_input_audio()
{
    HostVideo video;
    HostInput input;
    HostFileSystem fs;
    NullAudio audio;
    Platform plat{ video, input, fs, audio };

    const char *vga_dump = "/tmp/plat_test_frame.vga";
    const char *pal_dump = "/tmp/plat_test_frame.pal";
    u8 pal_ef[3] = { 12, 34, 56 };
    u8 full_pal[768];
    u8 out_pal[768];
    i16 mx = -1, my = -1;
    u16 btn;
    u32 t0;
    int fd;

    /* Video virtual interface via Platform */
    plat.video.screen_fb()[0] = 0xAA;
    plat.video.set_mode(0x13);
    assert(plat.video.screen_fb()[0] == 0x00);

    memset(full_pal, 0, sizeof(full_pal));
    plat.video.set_palette(full_pal);
    plat.video.set_palette_range(pal_ef, 0xEF, 1);

    video.get_palette(out_pal);
    assert(out_pal[0xEF * 3 + 0] == 12);
    assert(out_pal[0xEF * 3 + 1] == 34);
    assert(out_pal[0xEF * 3 + 2] == 56);
    assert(video.palette()[0xEF * 3 + 0] == 12);

    plat.video.screen_fb()[0] = 0xEF;
    plat.video.screen_fb()[63999] = 0x55;
    plat.video.scratch_fb()[0] = 0x11;
    plat.video.wait_vsync();
    plat.video.present();
    plat.video.present_rect(0, 0, 15, 15);

    plat.fs.remove(vga_dump);
    plat.fs.remove(pal_dump);
    assert(video.dump_frame(vga_dump, pal_dump));
    fd = plat.fs.open_read(vga_dump);
    assert(fd >= 0 && plat.fs.size(fd) == 64000);
    plat.fs.close(fd);
    fd = plat.fs.open_read(pal_dump);
    assert(fd >= 0 && plat.fs.size(fd) == 768);
    plat.fs.close(fd);
    plat.fs.remove(vga_dump);
    plat.fs.remove(pal_dump);

    /* Input virtual interface via Platform */
    assert(!plat.input.kbhit());
    input.push_key(0x4800);
    input.push_key(0x1C0D);
    assert(plat.input.kbhit());
    assert(plat.input.getkey() == 0x4800);
    assert(plat.input.kbhit());
    assert(plat.input.getkey() == 0x1C0D);
    assert(!plat.input.kbhit());

    assert(plat.input.mouse_init());
    input.set_mouse(230, 70, 1);
    btn = plat.input.mouse_poll(mx, my);
    assert(btn == 1 && mx == 230 && my == 70);

    plat.input.mouse_set_pos(100, 50);
    btn = plat.input.mouse_poll(mx, my);
    assert(mx == 100 && my == 50);

    input.set_mouse(400, -5, 7);
    btn = plat.input.mouse_poll(mx, my);
    assert(btn == 7 && mx == 319 && my == 0);
    plat.input.mouse_shutdown();

    t0 = plat.input.ticks();
    input.advance_ticks(18);
    assert(plat.input.ticks() == t0 + 18U);
    plat.input.idle();

    /* Hook interface on HostInput */
    RecordingHook hook(input);
    input.set_hook(&hook);
    assert(!plat.input.kbhit());
    assert(hook.kbhit_calls == 1);
    assert(plat.input.getkey() == 0x3920);
    assert(hook.getkey_calls == 1);
    (void)plat.input.ticks();
    assert(hook.ticks_calls == 1);
    (void)plat.input.mouse_poll(mx, my);
    assert(hook.mouse_calls == 1);
    input.set_hook(nullptr);

    /* NullAudio virtual interface via Platform */
    const u8 dummy[4] = { 1, 2, 3, 4 };
    AudioConfig cfg{ true, true };
    assert(plat.audio.init(cfg));
    assert(!plat.audio.has_dig());
    assert(!plat.audio.has_midi());
    assert(!plat.audio.dig_playing());
    assert(!plat.audio.midi_playing());
    plat.audio.play_pcm(dummy, sizeof(dummy), 11025, 0x40);
    plat.audio.set_pan(0x20);
    plat.audio.stop_dig();
    plat.audio.play_xmi(dummy, sizeof(dummy), 100);
    plat.audio.set_midi_vol(80);
    plat.audio.stop_midi();
    plat.audio.shutdown();
}

static void test_game_exit_raii_unwinding()
{
    int unwind_order[2] = { 0, 0 };
    int step = 0;

    struct Guard {
        int *slot;
        int *counter;
        ~Guard() { *slot = ++(*counter); }
    };

    bool caught = false;
    int caught_code = -1;

    try {
        Guard outer{ &unwind_order[1], &step };
        {
            Guard inner{ &unwind_order[0], &step };
            throw GameExit{ 42 };
        }
    } catch (const GameExit &e) {
        caught = true;
        caught_code = e.err_code;
    }

    assert(caught);
    assert(caught_code == 42);
    assert(unwind_order[0] == 1); /* inner destroyed first */
    assert(unwind_order[1] == 2); /* outer destroyed second */
}

int main()
{
    test_types_sizes();
    test_fs_case_and_backslash();
    test_fs_root_getcwd_and_mkdir();
    test_fs_write_read_remove();
    test_platform_bundle_video_input_audio();
    test_game_exit_raii_unwinding();
    printf("PASS\n");
    return 0;
}
