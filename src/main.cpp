/*
 * main.cpp: Thin composition root — GameApp::run() delegation,
 *           GameApp::fatal_error() RAII unwind, DOS32 crash/fatal logger
 *           with emergency AIL/32 shutdown, and DOS main().
 */
#include <cstdio>
#include <exception>
#include <memory>

#include "game_app.hpp"
#ifndef STRONGHOLD_HOST_DRIVER
#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <setjmp.h>
#include <sys/exceptn.h>
#include <unistd.h>
#include "dos/dos_platform.hpp"
#endif

namespace stronghold {

#ifndef STRONGHOLD_HOST_DRIVER
namespace {

DosVideo *g_dos_video = nullptr;
#ifndef STRONGHOLD_DOS32_NULL_AUDIO
Ail32Audio *g_dos_audio = nullptr;
#endif
GameApp *g_dos_app = nullptr;
volatile sig_atomic_t g_crash_entered = 0;

const char *crash_log_path() noexcept
{
    const char *env = std::getenv("STRONG_CRASH_LOG");
    if (env != nullptr && env[0] != '\0') {
        return env;
    }
    return "CRASH.LOG";
}

const char *signal_name(int sig) noexcept
{
    switch (sig) {
    case SIGSEGV: return "SIGSEGV";
    case SIGFPE:  return "SIGFPE";
    case SIGILL:  return "SIGILL";
    case SIGABRT: return "SIGABRT";
#ifdef SIGBUS
    case SIGBUS:  return "SIGBUS";
#endif
    default:      return "SIGNAL";
    }
}

void emergency_hw_cleanup() noexcept
{
#ifndef STRONGHOLD_DOS32_NULL_AUDIO
    if (g_dos_audio != nullptr) {
        g_dos_audio->emergency_shutdown();
    }
#endif
    if (g_dos_video != nullptr) {
        g_dos_video->set_mode(0x03U);
    }
}

void log_fatal_error_to_file(int err, u8 sub_err, const char *detail) noexcept
{
    if (err == 0) {
        return;
    }
    FILE *fp = std::fopen(crash_log_path(), "a");
    if (fp == nullptr) {
        return;
    }
    std::fprintf(fp, "FATAL_ERROR err=%d (0x%02X) sub_err=%u (0x%02X)",
                 err, static_cast<unsigned>(err & 0xFF),
                 static_cast<unsigned>(sub_err), static_cast<unsigned>(sub_err));
    if (detail != nullptr && detail[0] != '\0') {
        std::fprintf(fp, " msg=\"%s\"", detail);
    }
    std::fputc('\n', fp);
    std::fflush(fp);
    std::fclose(fp);
}

void log_exception_to_file(const char *kind, const char *what) noexcept
{
    FILE *fp = std::fopen(crash_log_path(), "a");
    if (fp == nullptr) {
        return;
    }
    const unsigned sub_err = (g_dos_app != nullptr)
        ? static_cast<unsigned>(g_dos_app->engine.config().sub_err)
        : 0U;
    std::fprintf(fp, "%s sub_err=%u (0x%02X) what=\"%s\"\n",
                 kind, sub_err, sub_err, (what != nullptr) ? what : "(unknown)");
    std::fflush(fp);
    std::fclose(fp);
}

void dos_atexit_cleanup()
{
    /* Fallback if anything calls std::exit() without unwinding main(). */
#ifndef STRONGHOLD_DOS32_NULL_AUDIO
    if (g_dos_audio != nullptr) {
        g_dos_audio->emergency_shutdown();
    }
#endif
}

[[noreturn]] void dos_terminate_handler()
{
    if (g_crash_entered != 0) {
        _exit(0x81);
    }
    g_crash_entered = 1;

    const char *what = "(no active exception)";
    if (auto ep = std::current_exception()) {
        try {
            std::rethrow_exception(ep);
        } catch (const std::exception &e) {
            what = e.what();
        } catch (...) {
            what = "(non-std::exception)";
        }
    }

    emergency_hw_cleanup();
    log_exception_to_file("STD_TERMINATE", what);
    std::fprintf(stderr, "Fatal terminate: %s (details written to %s)\n",
                 what, crash_log_path());
    std::fflush(stderr);
    _exit(0x81);
}

void dos_crash_signal_handler(int sig)
{
    if (g_crash_entered != 0) {
        _exit(128 + (sig & 0x7F));
    }
    g_crash_entered = 1;

    std::signal(SIGSEGV, SIG_DFL);
    std::signal(SIGFPE,  SIG_DFL);
    std::signal(SIGILL,  SIG_DFL);
    std::signal(SIGABRT, SIG_DFL);
#ifdef SIGBUS
    std::signal(SIGBUS,  SIG_DFL);
#endif

    /* Snapshot DJGPP exception state before calling into BIOS/DOS/AIL cleanup. */
    bool has_exc = false;
    std::__jmp_buf exc{};
    if (__djgpp_exception_state_ptr != nullptr) {
        std::memcpy(&exc, __djgpp_exception_state_ptr, sizeof(exc));
        has_exc = true;
    }

    /* Unhook AIL/32 IRQs/timers first so CWSDPMI teardown never faults DOSBox-X. */
    emergency_hw_cleanup();

    const unsigned sub_err = (g_dos_app != nullptr)
        ? static_cast<unsigned>(g_dos_app->engine.config().sub_err)
        : 0U;

    FILE *fp = std::fopen(crash_log_path(), "a");
    auto emit = [fp](const char *line) {
        std::fputs(line, stderr);
        if (fp != nullptr) {
            std::fputs(line, fp);
        }
    };

    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "CRASH signal=%s (%d) sub_err=%u (0x%02X)\n",
                  signal_name(sig), sig, sub_err, sub_err);
    emit(buf);

    if (has_exc) {
        std::snprintf(buf, sizeof(buf),
                      "EIP=0x%08lX ESP=0x%08lX EBP=0x%08lX EFLAGS=0x%08lX signum=%lu\n",
                      exc.__eip, exc.__esp, exc.__ebp, exc.__eflags, exc.__signum);
        emit(buf);
        std::snprintf(buf, sizeof(buf),
                      "EAX=0x%08lX EBX=0x%08lX ECX=0x%08lX EDX=0x%08lX ESI=0x%08lX EDI=0x%08lX\n",
                      exc.__eax, exc.__ebx, exc.__ecx, exc.__edx, exc.__esi, exc.__edi);
        emit(buf);
        std::snprintf(buf, sizeof(buf),
                      "CS=0x%04X DS=0x%04X ES=0x%04X FS=0x%04X GS=0x%04X SS=0x%04X\n",
                      static_cast<unsigned>(exc.__cs), static_cast<unsigned>(exc.__ds),
                      static_cast<unsigned>(exc.__es), static_cast<unsigned>(exc.__fs),
                      static_cast<unsigned>(exc.__gs), static_cast<unsigned>(exc.__ss));
        emit(buf);

        /* Walk EBP frame chain defensively (stack grows down, stay within 1 MB window). */
        uintptr_t ebp = static_cast<uintptr_t>(exc.__ebp);
        const uintptr_t esp = static_cast<uintptr_t>(exc.__esp);
        const uintptr_t stack_limit = (esp <= UINTPTR_MAX - 0x100000U) ? (esp + 0x100000U) : UINTPTR_MAX;
        for (int depth = 0; depth < 16; depth++) {
            if (ebp < 0x1000U || ebp < esp || ebp >= stack_limit || (ebp & 3U) != 0U) {
                break;
            }
            const auto *frame = reinterpret_cast<const unsigned long *>(ebp);
            const uintptr_t next_ebp = static_cast<uintptr_t>(frame[0]);
            const unsigned long ret_ip = frame[1];
            if (ret_ip == 0UL) {
                break;
            }
            std::snprintf(buf, sizeof(buf), "frame[%d]: 0x%08lX\n", depth, ret_ip);
            emit(buf);
            if (next_ebp <= ebp || next_ebp >= stack_limit) {
                break;
            }
            ebp = next_ebp;
        }
    }

    if (fp != nullptr) {
        std::fflush(fp);
        std::fclose(fp);
    }
    std::fflush(stderr);
    _exit(128 + (sig & 0x7F));
}

void install_dos_crash_handlers() noexcept
{
    std::atexit(dos_atexit_cleanup);
    std::set_terminate(dos_terminate_handler);
    std::signal(SIGSEGV, dos_crash_signal_handler);
    std::signal(SIGFPE,  dos_crash_signal_handler);
    std::signal(SIGILL,  dos_crash_signal_handler);
    std::signal(SIGABRT, dos_crash_signal_handler);
#ifdef SIGBUS
    std::signal(SIGBUS,  dos_crash_signal_handler);
#endif
}

} // namespace
#endif

int GameApp::run(int argc, char **argv)
{
    return ui.run(argc, argv);
}

[[noreturn]] void GameApp::fatal_error(int err)
{
    /* Switch out of VBE 0x010F / Mode 13h BEFORE printing so DOS text output
     * never triggers INT10:PutPixel in 32-bit LFB mode and errors are readable. */
    plat.video.set_mode(0x03);

    const char *err_msg = nullptr;
    if (err >= 0x80 && err < 0x85) {
        err_msg = HudState::kErrMsgs[static_cast<size_t>(err - 0x80)];
    }

#ifndef STRONGHOLD_HOST_DRIVER
    log_fatal_error_to_file(err, engine.config().sub_err, err_msg);
#endif

    if (err != 0 && err < 0x80) {
        std::printf("\n\rError %d\n", err);
        std::printf("Error %d %d.  (Give Cathryn BOTH numbers.)\n",
                    static_cast<int>(engine.config().sub_err), err);
#ifndef STRONGHOLD_NATIVE_SDL2
        (void)plat.input.getkey();
#endif
    } else if (err_msg != nullptr) {
        std::printf("%s\n", err_msg);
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

    stronghold::g_dos_video = video.get();
#ifndef STRONGHOLD_DOS32_NULL_AUDIO
    stronghold::g_dos_audio = &audio;
#endif
    stronghold::g_dos_app = app.get();
    stronghold::install_dos_crash_handlers();

    int exit_code = 0;
    try {
        exit_code = app->run(argc, argv);
    } catch (const stronghold::GameExit &e) {
        exit_code = (e.err_code != 0) ? 0x80 : 0;
    } catch (const std::exception &e) {
        plat.video.set_mode(0x03);
        stronghold::log_exception_to_file("STD_EXCEPTION", e.what());
        std::fprintf(stderr, "Fatal error: %s\n", e.what());
        exit_code = 0x80;
    }

    /* Shut down GameApp + audio cleanly before clearing crash-handler pointers. */
    app.reset();
    audio.shutdown();
    stronghold::g_dos_app   = nullptr;
#ifndef STRONGHOLD_DOS32_NULL_AUDIO
    stronghold::g_dos_audio = nullptr;
#endif
    stronghold::g_dos_video = nullptr;
    return exit_code;
}
#endif
