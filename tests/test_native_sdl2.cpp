/*
 * test_native_sdl2.cpp: Unit tests for the native SDL2 backend
 * (SdlFileSystem, SdlVideo compositing, SdlInput key mapping, SdlAudio).
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "keys.hpp"
#include "plat_sdl2.hpp"

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            std::abort();                                                        \
        }                                                                        \
    } while (0)

namespace fs = std::filesystem;
using namespace stronghold;

namespace {

void test_sdl_filesystem()
{
    const fs::path tmp = fs::temp_directory_path() / "stronghold_test_sdl_fs";
    std::error_code ec;
    fs::remove_all(tmp, ec);

    const fs::path root_data = tmp / "user_data";
    const fs::path root_res  = tmp / "bundle_res";
    const fs::path save_root = tmp / "user_saves" / "strong.sav";

    fs::create_directories(root_data);
    fs::create_directories(root_res / "PORTRAIT");
    fs::create_directories(root_res / "ANIM");

    {
        std::ofstream f(root_data / "Strong.Dat", std::ios::binary);
        f << "STRONG_DAT_PAYLOAD";
    }
    {
        std::ofstream f(root_res / "PORTRAIT" / "PORT06.TGA", std::ios::binary);
        f << "TGA06";
    }

    SdlFileSystem sfs;
    sfs.configure({ root_data, root_res }, save_root);

    /* Case-insensitive STRONG.DAT detection */
    fs::path found;
    CHECK(sfs.has_strong_dat(&found));
    CHECK(fs::equivalent(found, root_data / "Strong.Dat"));

    /* Multi-root read: STRONG.DAT from root_data, PORTRAIT from root_res */
    int fd_dat = sfs.open_read("strong.dat");
    CHECK(fd_dat >= 0);
    CHECK(sfs.size(fd_dat) == 18);
    char buf[32]{};
    CHECK(sfs.read(fd_dat, buf, 18U) == 18);
    CHECK(std::memcmp(buf, "STRONG_DAT_PAYLOAD", 18U) == 0);
    CHECK(sfs.seek(fd_dat, 7, 0) == 7);
    CHECK(sfs.read(fd_dat, buf, 3U) == 3);
    CHECK(std::memcmp(buf, "DAT", 3U) == 0);
    sfs.close(fd_dat);

    int fd_port = sfs.open_read("portrait\\port06.tga");
    CHECK(fd_port >= 0);
    CHECK(sfs.read(fd_port, buf, 5U) == 5);
    CHECK(std::memcmp(buf, "TGA06", 5U) == 0);
    sfs.close(fd_port);

    /* Writable strong.sav routing with DOS backslash & leading .\ */
    CHECK(sfs.mkdir("strong.sav"));
    int fd_w = sfs.open_write(".\\strong.sav\\SAVE.001");
    CHECK(fd_w >= 0);
    CHECK(sfs.write(fd_w, "HELLO_SAVE", 10U) == 10);
    sfs.close(fd_w);

    CHECK(fs::exists(save_root / "SAVE.001"));
    CHECK(!fs::exists(root_data / "strong.sav" / "SAVE.001"));

    int fd_r = sfs.open_read("strong.sav/save.001");
    CHECK(fd_r >= 0);
    CHECK(sfs.read(fd_r, buf, 10U) == 10);
    CHECK(std::memcmp(buf, "HELLO_SAVE", 10U) == 0);
    sfs.close(fd_r);

    CHECK(sfs.remove("strong.sav\\save.001"));
    CHECK(!fs::exists(save_root / "SAVE.001"));

    /* getcwd virtual root stays tiny for fixed 80/128-byte EngineConfig buffers */
    char cwd[16]{};
    CHECK(sfs.getcwd(cwd, static_cast<u32>(sizeof(cwd))));
    CHECK(std::strcmp(cwd, ".") == 0);

    /* Standard GOG / Steam search list must be populated and non-empty */
    const auto std_dirs = SdlFileSystem::standard_install_dirs();
    CHECK(!std_dirs.empty());
    bool has_gog_candidate = false;
    for (const fs::path &d : std_dirs) {
        if (d.string().find("GOG") != std::string::npos ||
            d.string().find("Stronghold") != std::string::npos) {
            has_gog_candidate = true;
            break;
        }
    }
    CHECK(has_gog_candidate);

    fs::remove_all(tmp, ec);
    std::printf("PASS: test_sdl_filesystem\n");
}

void test_sdl_video_compositing()
{
    SdlWindowState state{};
    state.headless = true;
    SdlVideo video(state);

    video.set_mode(0x13U);
    u8 pal[768]{};
    /* Index 1 = full VGA red (63, 0, 0) -> 0xFF0000 */
    pal[3] = 63U;
    pal[4] = 0U;
    pal[5] = 0U;
    /* Index 2 = full VGA blue (0, 0, 63) -> 0x0000FF */
    pal[6] = 0U;
    pal[7] = 0U;
    pal[8] = 63U;
    video.set_palette(pal);

    u8 *fb = video.screen_fb();
    fb[0] = 1U;
    fb[1] = kTrueColorSentinel;
    fb[2] = 2U;

    u32 *tc = video.truecolor_back_fb();
    tc[1] = 0x00123456U;
    video.commit_truecolor_rect(0, 0, 10, 10);
    video.set_truecolor_rect(0, 0, 10, 10, true);

    /* Straight-alpha 50% white cursor pixel over index 2 (blue) at (2, 0) */
    const u32 cur_px[1] = { 0x80FFFFFFU };
    RgbaCursorView cur{};
    cur.pixels  = cur_px;
    cur.width   = 1;
    cur.height  = 1;
    cur.x       = 2;
    cur.y       = 0;
    cur.visible = true;
    video.set_rgba_cursor(cur);

    video.present();
    const u32 *out = video.composited_rgb32();
    CHECK(out[0] == 0xFFFF0000U);
    CHECK(out[1] == 0xFF123456U);
    /* 50% white blended over pure blue (0,0,255) -> roughly (128,128,255) */
    const u32 r2 = (out[2] >> 16) & 0xFFU;
    const u32 g2 = (out[2] >> 8)  & 0xFFU;
    const u32 b2 = out[2]         & 0xFFU;
    CHECK(r2 >= 120U && r2 <= 136U);
    CHECK(g2 >= 120U && g2 <= 136U);
    CHECK(b2 >= 250U);

    /* Fade attenuation affects true-color pixels */
    video.set_fade_scale(0U);
    video.present();
    CHECK(video.composited_rgb32()[1] == 0xFF000000U);
    CHECK(!video.has_pending_palette());

    /* Regression: set_palette() during a fade step (before set_fade_scale() + present())
     * must NOT immediately composite/present an un-faded bright frame (which blinks on fade). */
    u8 dim_pal[768]{};
    dim_pal[3] = 6U;
    video.set_palette(dim_pal);
    CHECK(video.has_pending_palette());
    /* Previous composited frame stays untouched until set_fade_scale() + present() */
    CHECK(video.composited_rgb32()[1] == 0xFF000000U);
    video.set_fade_scale(25U);
    video.present();
    CHECK(!video.has_pending_palette());
    /* True-color pixel 0x123456 scaled by 25/255 is very dark (not full brightness) */
    const u32 faded_tc = video.composited_rgb32()[1];
    CHECK(((faded_tc >> 16) & 0xFFU) < 8U);
    CHECK(((faded_tc >> 8) & 0xFFU) < 16U);
    CHECK((faded_tc & 0xFFU) < 20U);

    std::printf("PASS: test_sdl_video_compositing\n");
}

void test_sdl_input_key_translation()
{
    CHECK(SdlInput::translate_sdl_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, 0U) == key_raw(Key::Esc));
    CHECK(SdlInput::translate_sdl_key(SDLK_RETURN, SDL_SCANCODE_RETURN, 0U) == key_raw(Key::Enter));
    CHECK(SdlInput::translate_sdl_key(SDLK_F9, SDL_SCANCODE_F9, 0U) == key_raw(Key::F9));
    CHECK(SdlInput::translate_sdl_key(SDLK_UP, SDL_SCANCODE_UP, 0U) == key_raw(Key::Up));
    CHECK(SdlInput::translate_sdl_key(SDLK_TAB, SDL_SCANCODE_TAB, 0U) == key_raw(Key::Tab));
    CHECK(SdlInput::translate_sdl_key(SDLK_TAB, SDL_SCANCODE_TAB, KMOD_LSHIFT) == key_raw(Key::ShiftTab));
    CHECK(SdlInput::translate_sdl_key(SDLK_s, SDL_SCANCODE_S, KMOD_LCTRL) == key_raw(Key::CtrlS));
    CHECK(SdlInput::translate_sdl_key(SDLK_m, SDL_SCANCODE_M, KMOD_LCTRL) == key_raw(Key::CtrlM));
    CHECK(SdlInput::translate_sdl_key(SDLK_q, SDL_SCANCODE_Q, KMOD_LALT) == key_raw(Key::AltQ));
    CHECK(SdlInput::translate_sdl_key(SDLK_v, SDL_SCANCODE_V, 0U) == key_raw(Key::LowerV));
    CHECK(SdlInput::translate_sdl_key(SDLK_v, SDL_SCANCODE_V, KMOD_LSHIFT) == key_raw(Key::UpperV));
    CHECK(SdlInput::translate_sdl_key(SDLK_1, SDL_SCANCODE_1, 0U) == key_raw(Key::Digit1));
    CHECK(SdlInput::translate_sdl_key(SDLK_EQUALS, SDL_SCANCODE_EQUALS, KMOD_LSHIFT) == key_raw(Key::Plus));

    std::printf("PASS: test_sdl_input_key_translation\n");
}

void test_sdl_audio_disabled_and_lifecycle()
{
    SdlAudio audio;
    CHECK(audio.init(AudioConfig{ false, false }));
    CHECK(!audio.has_dig());
    CHECK(!audio.has_midi());
    CHECK(!audio.dig_playing());
    CHECK(!audio.midi_playing());
    const u8 dummy[16]{};
    audio.play_pcm(dummy, sizeof(dummy), 11025U, 64U);
    audio.play_xmi(dummy, sizeof(dummy), 100U);
    audio.shutdown();

    std::printf("PASS: test_sdl_audio_disabled_and_lifecycle\n");
}

} // namespace

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_sdl_filesystem();
    test_sdl_video_compositing();
    test_sdl_input_key_translation();
    test_sdl_audio_disabled_and_lifecycle();
    std::printf("ALL test_native_sdl2 tests passed.\n");
    return 0;
}
