#pragma once

/*
 * ui_controller.hpp: Classic-mode UI controller, event observer, and viewport
 *                    query bridge connecting GameEngine, GameRenderer,
 *                    AssetStore, HudState, AudioEngine, and MouseCursor.
 */

#include "types.hpp"
#include "keys.hpp"
#include "game_events.hpp"
#include "view_query.hpp"
#include "config_manager.hpp"
#include "app_bootstrap.hpp"
#include "message_waiter.hpp"
#include "fli_player.hpp"
#include "cutscene_player.hpp"
#include "dialog_system.hpp"
#include "highscores_view.hpp"
#include "advisor_help.hpp"
#include "inspector_panel.hpp"
#include "unit_card_panel.hpp"
#include "build_menu.hpp"
#include "kingdom_screen.hpp"
#include "main_menu.hpp"
#include "command_controller.hpp"
#include "view_input_controller.hpp"
#include "hud_input_controller.hpp"
#include "title_demo.hpp"

namespace stronghold {

class AssetStore;
class AudioEngine;
class GameEngine;
class GameRenderer;
class HudState;
class IFatalHandler;
class IInput;
class MouseCursor;
struct Platform;
class UiController;
class WorldState;

/*
 * Classic-mode read-only viewport, clock, terrain-surface, and STRONG.DAT
 * animation-stride query bridge for GameEngine.
 */
class ClassicViewQuery final : public IViewQuery {
public:
    ClassicViewQuery(const HudState &hud, IInput &input, AssetStore &assets) noexcept
        : hud_(hud)
        , input_(input)
        , assets_(assets)
    {
    }

    ~ClassicViewQuery() override = default;

    ClassicViewQuery(const ClassicViewQuery &) = delete;
    ClassicViewQuery &operator=(const ClassicViewQuery &) = delete;
    ClassicViewQuery(ClassicViewQuery &&) = delete;
    ClassicViewQuery &operator=(ClassicViewQuery &&) = delete;

    void bind_world(const WorldState *world) noexcept { world_ = world; }
    void unbind() noexcept { world_ = nullptr; }
    bool is_bound() const noexcept { return world_ != nullptr; }

    u32  current_ticks() const override;
    bool is_tile_in_view(i16 x, i16 y, u8 max_rows = 0U) const override;
    u16  terrain_y_at(i16 col) const override;
    bool terrain_land_at(i16 col) const override;
    i8   terrain_slope_at(i16 col) const override;
    bool any_visual_anim_active() const override;
    i8   anim_frame_dx(u8 unit_type, u8 anim_variant, u8 slot, u8 frame_num, i8 fallback_dx) const override;
    i8   fx_frame_dx(u8 fx_slot, u8 frame_num, i8 fallback_dx) const override;
    bool is_2d_map_view() const override;
    i16  camera_x() const override;
    i16  camera_y() const override;

private:
    const HudState   &hud_;
    IInput           &input_;
    AssetStore       &assets_;
    const WorldState *world_ = nullptr;
};

/*
 * Classic-mode semantic event observer dispatching GameEngine events to
 * UiController, AudioEngine, MouseCursor, GameRenderer, cutscenes, banners,
 * and UI dialogs.
 */
class ClassicGameEvents final : public IGameEvents {
public:
    ClassicGameEvents() = default;
    ~ClassicGameEvents() override = default;

    ClassicGameEvents(const ClassicGameEvents &) = delete;
    ClassicGameEvents &operator=(const ClassicGameEvents &) = delete;
    ClassicGameEvents(ClassicGameEvents &&) = delete;
    ClassicGameEvents &operator=(ClassicGameEvents &&) = delete;

    void bind(UiController *ui) noexcept { ui_ = ui; }
    void unbind() noexcept { ui_ = nullptr; }
    bool is_bound() const noexcept { return ui_ != nullptr; }

    void on_message(MsgTarget target, const char *text, bool to_combat_fb = false) override;
    void on_wait_ticks(u32 ticks) override;
    void on_wait_sound(u8 fallback_ticks) override;
    void on_sfx(u8 snd_id, i16 param = 105) override;
    void on_music_track(u8 track_id) override;
    void on_ambient_track(u8 track_id) override;
    void on_audio_purge() override;
    void on_audio_stop() override;
    void on_hud_dirty(u8 flags) override;
    void on_party_slider_dirty(u8 party) override;
    void on_world_loaded() override;
    void on_session_reset() override;
    void on_unit_card_close() override;
    void on_spell_impact_delay(u16 ticks) override;
    void on_season_will_change(u8 old_season) override;
    void on_season_changed(u8 new_season, bool is_summer) override;
    void on_promotion(u8 mode, const char *lord_name, const char *title, u8 is_growth) override;
    void on_stronghold_fallen(u8 mode, const char *unit_name, u8 cutscene_id, bool is_player) override;
    void on_campaign_victory(const char *lord_name, const char *title) override;
    void on_campaign_defeat(const char *unit_name) override;
    void on_all_enemies_defeated(bool won_game) override;

private:
    UiController *ui_ = nullptr;
};

/*
 * Interactive UI & main-loop controller (Layer 3).
 * Constructed LAST in GameApp and destroyed FIRST so all referenced subsystems
 * remain live throughout UiController's entire lifetime.
 */
class UiController final {
public:
    UiController(Platform &plat, GameEngine &engine, GameRenderer &renderer,
                 AssetStore &assets, HudState &hud, AudioEngine &audio,
                 MouseCursor &cursor, IFatalHandler &fatal) noexcept;

    ~UiController() = default;

    UiController(const UiController &) = delete;
    UiController &operator=(const UiController &) = delete;
    UiController(UiController &&) = delete;
    UiController &operator=(UiController &&) = delete;

    /* Run interactive title screen, initial save load, and main event loop */
    int  run(int argc, char **argv);

    /* Dispatch a single decoded BIOS keycode in the main gameplay loop */
    void handle_key(Key key);

    /* Push projected 3D foreground wall columns from HudState into GameEngine */
    void push_wall_block_columns();

    /* Initialize framebuffer pointers on HudState and UI sub-controllers */
    void init_view_rects() noexcept;

    /* Release per-session scratch & sparkle buffers and reset cursor draw state */
    void reset_session_buffers() noexcept;

    /* Convenience wrappers so Layer 3 UI classes never need GameApp& */
    [[noreturn]] void fatal_error(int err);
    void play_sfx(u8 snd_id, i16 mode = 0, u16 pan = 0x40U);
    void play_music(u8 track, i16 loop_flag = 0);
    void stop_audio();
    void poll_audio();
    u8  *screen_fb() const noexcept;
    u8  *scratch_fb() const noexcept;

    Platform     &plat() noexcept { return plat_; }
    GameEngine   &engine() noexcept { return engine_; }
    GameRenderer &renderer() noexcept { return renderer_; }
    AssetStore   &assets() noexcept { return assets_; }
    HudState     &hud() noexcept { return hud_; }
    AudioEngine  &audio() noexcept { return audio_; }
    MouseCursor  &cursor() noexcept { return cursor_; }

    ConfigManager       &config() noexcept { return config_; }
    AppBootstrap        &boot() noexcept { return boot_; }
    MessageWaiter       &msg_wait() noexcept { return msg_wait_; }
    FliPlayer           &fli() noexcept { return fli_; }
    CutscenePlayer      &cutscenes() noexcept { return cutscenes_; }
    DialogSystem        &dialogs() noexcept { return dialogs_; }
    HighScoresView      &highscores() noexcept { return highscores_; }
    AdvisorHelp         &advisor() noexcept { return advisor_; }
    InspectorPanel      &inspector() noexcept { return inspector_; }
    UnitCardPanel       &unit_card() noexcept { return unit_card_; }
    BuildMenu           &build_menu() noexcept { return build_menu_; }
    KingdomScreen       &kingdom() noexcept { return kingdom_; }
    MainMenu            &menu() noexcept { return menu_; }
    CommandController   &commands() noexcept { return commands_; }
    ViewInputController &view_input() noexcept { return view_input_; }
    HudInputController  &hud_input() noexcept { return hud_input_; }
    const HudInputController &hud_input() const noexcept { return hud_input_; }
    TitleDemo           &title_demo() noexcept { return title_demo_; }

private:
    Platform      &plat_;
    GameEngine    &engine_;
    GameRenderer  &renderer_;
    AssetStore    &assets_;
    HudState      &hud_;
    AudioEngine   &audio_;
    MouseCursor   &cursor_;
    IFatalHandler &fatal_;

    /* Value-owned UI services (constructed after core refs, destroyed before AssetStore) */
    ConfigManager       config_;
    AppBootstrap        boot_;
    MessageWaiter       msg_wait_;
    FliPlayer           fli_;
    CutscenePlayer      cutscenes_;
    DialogSystem        dialogs_;
    HighScoresView      highscores_;
    AdvisorHelp         advisor_;
    InspectorPanel      inspector_;
    UnitCardPanel       unit_card_;
    BuildMenu           build_menu_;
    KingdomScreen       kingdom_;
    MainMenu            menu_;
    CommandController   commands_;
    ViewInputController view_input_;
    HudInputController  hud_input_;
    TitleDemo           title_demo_;
};

} // namespace stronghold
