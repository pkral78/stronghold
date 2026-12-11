#pragma once

/*
 * GameApp: Single root owner of all Stronghold subsystems in strict RAII
 * destruction order:
 *   cursor -> audio -> hud -> battle -> world -> assets -> rng -> (Platform&)
 */

#include "platform.hpp"
#include "rng.hpp"
#include "asset_store.hpp"
#include "world_state.hpp"
#include "battle_scene.hpp"
#include "hud_state.hpp"
#include "audio.hpp"
#include "mouse_cursor.hpp"

namespace stronghold {

class GameApp final : public IFatalHandler {
public:
    explicit GameApp(Platform &p)
        : plat(p)
        , rng()
        , assets(p.video, p.fs, rng, this)
        , world()
        , battle()
        , hud(&assets)
        , audio(p.audio, assets, &p.input, &rng, this)
        , cursor(p.video, p.input, &audio, &battle, &hud, this)
    {
    }

    ~GameApp() override = default;

    GameApp(const GameApp &) = delete;
    GameApp &operator=(const GameApp &) = delete;
    GameApp(GameApp &&) = delete;
    GameApp &operator=(GameApp &&) = delete;

    int run(int argc, char **argv);
    [[noreturn]] void fatal_error(int err) override;

    u8 *screen_fb() const noexcept { return plat.video.screen_fb(); }
    u8 *scratch_fb() const noexcept { return plat.video.scratch_fb(); }

    void poll_audio() { audio.poll(hud.suppress_msgs != 0U); }
    void stop_audio()
    {
        if (hud.suppress_msgs == 0U) {
            audio.stop_all();
        }
    }
    void play_sfx(u8 snd_id, i16 mode = 0, u16 pan = 0x40U)
    {
        if (hud.suppress_msgs == 0U && snd_id != 0xFFU) {
            audio.play_sfx(snd_id, mode, pan);
        }
    }
    void play_music(u8 track, i16 loop_flag = 0)
    {
        play_sfx(track, loop_flag, 0x40U);
    }

    /* Strict member declaration order defines reverse RAII destruction order */
    Platform   &plat;
    Rng         rng;
    AssetStore  assets;
    WorldState  world;
    BattleScene battle;
    HudState    hud;
    AudioEngine audio;
    MouseCursor cursor;
};

} // namespace stronghold
