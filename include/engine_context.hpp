#pragma once

/*
 * Transitional Wave 3-4 subsystem bundle owning Rng, AssetStore, AudioEngine,
 * and MouseCursor in strict safe RAII destruction order. Upgraded to GameApp
 * in Task 5.
 */

#include <cassert>

#include "platform.hpp"
#include "rng.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "mouse_cursor.hpp"

namespace stronghold {

struct EngineContext {
    Rng         rng;
    AssetStore  assets;
    AudioEngine audio;  /* destroyed BEFORE assets (stops playback before dat_image_ freed) */
    MouseCursor cursor; /* destroyed BEFORE audio and Platform */

    explicit EngineContext(Platform &plat)
        : rng()
        , assets(plat.video, plat.fs, rng)
        , audio(plat.audio, assets, &plat.input, &rng)
        , cursor(plat.video, plat.input, &audio)
    {
    }
};

inline EngineContext *g_engine_ctx = nullptr;

inline EngineContext &engine_ctx()
{
    assert(g_engine_ctx != nullptr);
    return *g_engine_ctx;
}

class ScopedEngineContext {
public:
    explicit ScopedEngineContext(EngineContext &ctx) noexcept
        : prev_(g_engine_ctx)
    {
        g_engine_ctx = &ctx;
    }

    ~ScopedEngineContext() noexcept
    {
        g_engine_ctx = prev_;
    }

    ScopedEngineContext(const ScopedEngineContext &) = delete;
    ScopedEngineContext &operator=(const ScopedEngineContext &) = delete;

private:
    EngineContext *prev_;
};

} // namespace stronghold
