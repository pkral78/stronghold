#pragma once

/*
 * ClassicGameEvents & ClassicViewQuery: Concrete classic-mode implementations
 * of IGameEvents and IViewQuery wired into GameApp.
 */

#include "types.hpp"
#include "game_events.hpp"
#include "view_query.hpp"

namespace stronghold {

class AssetStore;
class GameApp;
class HudState;
class IInput;
class WorldState;

class ClassicViewQuery final : public IViewQuery {
public:
    ClassicViewQuery(const HudState &hud, IInput &input, AssetStore &assets) noexcept
        : hud_(hud)
        , input_(input)
        , assets_(assets)
    {
    }

    ~ClassicViewQuery() override = default;

    void bind_world(const WorldState *world) noexcept { world_ = world; }
    void unbind() noexcept { world_ = nullptr; }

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

class ClassicGameEvents final : public IGameEvents {
public:
    ClassicGameEvents() = default;
    ~ClassicGameEvents() override = default;

    void bind(GameApp *app) noexcept { app_ = app; }
    void unbind() noexcept { app_ = nullptr; }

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
    GameApp *app_ = nullptr;
};

} // namespace stronghold
