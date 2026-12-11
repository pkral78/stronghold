/*
 * game_engine.cpp: GameEngine facade — isolated simulation PRNG, rotating
 *                  temp string ring, and fatal-error forwarding.
 */
#include <cstdarg>
#include <cstdio>

#include "game_engine.hpp"

namespace stronghold {

GameEngine::GameEngine(IFileSystem &fs, IFatalHandler &fatal,
                       IGameEvents &events, const IViewQuery &view)
    : fs_(fs)
    , fatal_(fatal)
    , events_(events)
    , view_(view)
{
}

[[noreturn]] void GameEngine::fatal_error(int err)
{
    fatal_.fatal_error(err);
    throw GameExit{ err };
}

u16 GameEngine::rand_range(i16 max_val)
{
    return rng_.range(static_cast<u16>(max_val));
}

void GameEngine::sync_camera_rng()
{
    rng_.seed(static_cast<u32>(static_cast<i32>(world_.map_seed_x) +
                               static_cast<i32>(world_.map_seed_y) * 256));
    for (int i = 0; i < 256; i++) {
        (void)rng_.next_byte();
    }
}

char *GameEngine::vfmt_temp(const char *fmt, va_list ap)
{
    char buf[256];
    buf[0] = '\0';
    temp_str_idx_ = static_cast<u8>((temp_str_idx_ + 1U) & 7U);
    (void)std::vsnprintf(buf, sizeof(buf), fmt, ap);
    temp_strings_[temp_str_idx_] = buf;
    return temp_strings_[temp_str_idx_].data();
}

char *GameEngine::fmt_temp(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *slot = vfmt_temp(fmt, ap);
    va_end(ap);
    return slot;
}

void GameEngine::flush_temp_strings()
{
    for (auto &s : temp_strings_) {
        s.clear();
    }
}

} // namespace stronghold
