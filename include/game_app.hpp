#pragma once

/*
 * GameApp: Single root owner of all Stronghold subsystems in strict RAII
 * destruction order:
 *   renderer -> cursor -> engine -> events -> view_query -> audio -> hud -> assets -> (Platform&)
 */

#include "platform.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "audio.hpp"
#include "classic_bridge.hpp"
#include "game_engine.hpp"
#include "mouse_cursor.hpp"
#include "renderer.hpp"

namespace stronghold {

class GameApp final : public IFatalHandler {
public:
    explicit GameApp(Platform &p)
        : plat(p)
        , assets(p.video, p.fs, this)
        , hud(&assets)
        , audio(p.audio, assets, &p.input, this)
        , view_query(hud, p.input, assets)
        , events()
        , engine(p.fs, *this, events, view_query)
        , cursor(p.video, p.input, &audio, &engine.battle(), &hud, this, &engine.config())
        , renderer(p.video, assets, hud, engine)
        , world(engine.world_mut())
        , battle(engine.battle_mut())
        , rng(engine.rng())
        , config(engine.config_mut())
    {
        view_query.bind_world(&engine.world());
        events.bind(this);
    }

    ~GameApp() override
    {
        events.unbind();
        view_query.unbind();
    }

    GameApp(const GameApp &) = delete;
    GameApp &operator=(const GameApp &) = delete;
    GameApp(GameApp &&) = delete;
    GameApp &operator=(GameApp &&) = delete;

    int run(int argc, char **argv);
    [[noreturn]] void fatal_error(int err) override;

    u8 *screen_fb() const noexcept { return plat.video.screen_fb(); }
    u8 *scratch_fb() const noexcept { return plat.video.scratch_fb(); }

    void poll_audio() { audio.poll(config.suppress_msgs != 0U); }
    void stop_audio()
    {
        if (config.suppress_msgs == 0U) {
            audio.stop_all();
        }
    }
    void play_sfx(u8 snd_id, i16 mode = 0, u16 pan = 0x40U)
    {
        if (config.suppress_msgs == 0U && snd_id != 0xFFU) {
            audio.play_sfx(snd_id, mode, pan);
        }
    }
    void play_music(u8 track, i16 loop_flag = 0)
    {
        play_sfx(track, loop_flag, 0x40U);
    }

    /* Strict member declaration order defines reverse RAII destruction order */
    Platform          &plat;
    AssetStore         assets;
    HudState           hud;
    AudioEngine        audio;
    ClassicViewQuery   view_query;
    ClassicGameEvents  events;
    GameEngine         engine;
    MouseCursor        cursor;
    GameRenderer       renderer;

    /* Transitional reference aliases to engine-owned state (removed in Task 5) */
    WorldState        &world;
    BattleScene       &battle;
    Rng               &rng;
    EngineConfig      &config;
};

} // namespace stronghold
