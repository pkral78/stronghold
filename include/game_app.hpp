#pragma once

/*
 * GameApp: Composition root owning all Stronghold subsystems in strict acyclic
 * RAII construction order:
 *   plat -> assets -> hud -> audio -> view_query -> events -> engine -> cursor -> renderer -> ui
 *
 * Reverse teardown unwinds:
 *   ui -> renderer -> cursor -> engine -> events -> view_query -> audio -> hud -> assets -> (Platform&)
 * cleanly on normal return, GameExit, and DriverExit.
 */

#include "platform.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "audio.hpp"
#include "ui_controller.hpp"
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
        , ui(p, engine, renderer, assets, hud, audio, cursor, *this)
    {
        view_query.bind_world(&engine.world());
        events.bind(this);
        ui.bind_legacy_app(this);
    }

    ~GameApp() override
    {
        ui.unbind_legacy_app();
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

    void poll_audio() { audio.poll(engine.config().suppress_msgs != 0U); }
    void stop_audio()
    {
        if (engine.config().suppress_msgs == 0U) {
            audio.stop_all();
        }
    }
    void play_sfx(u8 snd_id, i16 mode = 0, u16 pan = 0x40U)
    {
        if (engine.config().suppress_msgs == 0U && snd_id != 0xFFU) {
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
    UiController       ui;
};

} // namespace stronghold
