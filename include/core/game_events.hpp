#pragma once

/*
 * One-way semantic observer interface emitted by GameEngine to UI/audio/render.
 * Headless tests use NullGameEvents (or a RecordingGameEvents subclass).
 */

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

enum class MsgTarget : u8 {
    Screen,       /* msg_show(..., screen_fb) */
    CombatBar,    /* msg_show_vga / combat_msg_fb */
    ModalBanner   /* msg_show_modal(..., screen_fb or combat_msg_fb) */
};

/* Semantic dirty bitmask flags passed to IGameEvents::on_hud_dirty() */
inline constexpr u8 kHudDirty2DViews      = 0x01U; /* render3d_refresh_2d_views */
inline constexpr u8 kHudDirtyMinimap      = 0x02U; /* render3d_redraw_minimap */
inline constexpr u8 kHudDirtyBuildSprites = 0x04U; /* build_refresh_sprites */
inline constexpr u8 kHudDirtyBottomBar    = 0x08U; /* sim_refresh_bottom_bar */

class IGameEvents {
public:
    virtual ~IGameEvents() = default;

    /* Text & banner notifications */
    virtual void on_message(MsgTarget target, const char *text, bool to_combat_fb = false)
    {
        (void)target;
        (void)text;
        (void)to_combat_fb;
    }
    virtual void on_wait_ticks(u32 ticks) { (void)ticks; }
    virtual void on_wait_sound(u8 fallback_ticks) { (void)fallback_ticks; }

    /* Audio triggers (param = screen X 0..210 for stereo pan; default 105 = center 0x40) */
    virtual void on_sfx(u8 snd_id, i16 param = 105)
    {
        (void)snd_id;
        (void)param;
    }
    virtual void on_music_track(u8 track_id) { (void)track_id; }
    virtual void on_ambient_track(u8 track_id) { (void)track_id; }
    virtual void on_audio_purge() {}
    virtual void on_audio_stop() {}

    /* World / viewport invalidation */
    virtual void on_map_tile_changed(i16 x, i16 y)
    {
        (void)x;
        (void)y;
    }
    virtual void on_hud_dirty(u8 flags) { (void)flags; }
    virtual void on_party_slider_dirty(u8 party) { (void)party; }
    virtual void on_view_ents_dirty() {}
    virtual void on_world_loaded() {}
    virtual void on_session_reset() {}
    virtual void on_unit_card_close() {}
    virtual void on_unit_moved_visual(const Unit &u) { (void)u; }
    virtual void on_build_completed(i16 x, i16 y, u8 bldg_id)
    {
        (void)x;
        (void)y;
        (void)bldg_id;
    }
    virtual void on_spell_impact_delay(u16 ticks) { (void)ticks; }

    /* High-level semantic lifecycle events */
    virtual void on_season_will_change(u8 old_season) { (void)old_season; }
    virtual void on_season_changed(u8 new_season, bool is_summer)
    {
        (void)new_season;
        (void)is_summer;
    }
    virtual void on_promotion(u8 mode, const char *lord_name, const char *title, u8 is_growth)
    {
        (void)mode;
        (void)lord_name;
        (void)title;
        (void)is_growth;
    }
    virtual void on_stronghold_fallen(u8 mode, const char *unit_name, u8 cutscene_id, bool is_player)
    {
        (void)mode;
        (void)unit_name;
        (void)cutscene_id;
        (void)is_player;
    }
    virtual void on_campaign_victory(const char *lord_name, const char *title)
    {
        (void)lord_name;
        (void)title;
    }
    virtual void on_campaign_defeat(const char *unit_name) { (void)unit_name; }
    virtual void on_all_enemies_defeated(bool won_game) { (void)won_game; }
};

class NullGameEvents : public IGameEvents {};

} // namespace stronghold
