/*
 * main.cpp: Thin composition root — GameApp::run() delegation,
 *           GameApp::fatal_error() RAII unwind, and DOS main().
 */
#include <cstdio>
#include <exception>
#include <memory>

#include "strong.hpp"
#ifndef STRONGHOLD_HOST_DRIVER
#include "dos/dos_platform.hpp"
#endif

namespace stronghold {

int GameApp::run(int argc, char **argv)
{
    return ui.run(*this, argc, argv);
}

[[noreturn]] void GameApp::fatal_error(int err)
{
    if (err != 0 && err < 0x80) {
        std::printf("\n\rError %d\n", err);
        (void)plat.input.getkey();
    }
    plat.video.set_mode(0x03);
    if (err >= 0x80 && err < 0x85) {
        std::printf("%s\n", HudState::kErrMsgs[static_cast<size_t>(err - 0x80)]);
    } else if (err != 0) {
        std::printf("Error %d %d.  (Give Cathryn BOTH numbers.)\n",
                    static_cast<int>(engine.config().sub_err), err);
    }
    ui.boot().cleanup(engine.config_mut().sav_path.data());
    throw GameExit{ err };
}

} // namespace stronghold

#ifndef STRONGHOLD_HOST_DRIVER
int main(int argc, char **argv)
{
    auto video = std::make_unique<stronghold::DosVideo>();
    stronghold::DosInput input;
    stronghold::DosFileSystem fs;
#ifdef STRONGHOLD_DOS32_NULL_AUDIO
    stronghold::NullAudio audio;
#else
    stronghold::Ail32Audio audio;
#endif
    stronghold::Platform plat{ *video, input, fs, audio };
    auto app = std::make_unique<stronghold::GameApp>(plat);

    try {
        return app->run(argc, argv);
    } catch (const stronghold::GameExit &e) {
        return e.err_code != 0 ? 0x80 : 0;
    } catch (const std::exception &e) {
        plat.video.set_mode(0x03);
        std::fprintf(stderr, "Fatal error: %s\n", e.what());
        return 0x80;
    }
}
#endif
