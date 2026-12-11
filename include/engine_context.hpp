#pragma once

/*
 * Transitional Wave 3-4 subsystem bundle owning Rng, AssetStore, WorldState,
 * BattleScene, AudioEngine, and MouseCursor in strict safe RAII destruction
 * order (cursor -> audio -> battle -> world -> assets -> rng, all before
 * Platform). Upgraded to GameApp in Task 5.
 */

#include <cassert>

#include "platform.hpp"
#include "rng.hpp"
#include "asset_store.hpp"
#include "world_state.hpp"
#include "battle_scene.hpp"
#include "audio.hpp"
#include "mouse_cursor.hpp"

namespace stronghold {

struct EngineContext {
    Rng         rng;
    AssetStore  assets;
    WorldState  world;  /* destroyed AFTER battle, BEFORE assets */
    BattleScene battle; /* destroyed BEFORE world (drops Unit* refs first) */
    AudioEngine audio;  /* destroyed BEFORE battle/world/assets */
    MouseCursor cursor; /* destroyed FIRST (BEFORE audio, battle, and Platform) */

    explicit EngineContext(Platform &plat)
        : rng()
        , assets(plat.video, plat.fs, rng)
        , world()
        , battle()
        , audio(plat.audio, assets, &plat.input, &rng)
        , cursor(plat.video, plat.input, &audio, &battle)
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
