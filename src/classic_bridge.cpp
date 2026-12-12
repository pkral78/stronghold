/*
 * classic_bridge.cpp: ClassicViewQuery & ClassicGameEvents implementations
 *                     preserving 100.0000% classic Stronghold v1.0 fidelity.
 */
#include "strong.hpp"

namespace stronghold {

/* --- ClassicViewQuery --- */

u32 ClassicViewQuery::current_ticks() const
{
    return input_.ticks();
}

bool ClassicViewQuery::is_tile_in_view(i16 x, i16 y, u8 max_rows) const
{
    if (world_ == nullptr) {
        return false;
    }

    int depth;
    if (max_rows == 0U) {
        depth = (hud_.map_overlay_mode == 0U) ? 4 : 2;
    } else {
        depth = (hud_.map_overlay_mode == 0U)
                    ? static_cast<int>(max_rows)
                    : static_cast<int>(max_rows >> 1);
        if (depth < 1) {
            depth = 1;
        }
    }

    const int iy = static_cast<int>(y);
    const int seed_x = static_cast<int>(world_->map_seed_x);
    if (iy < seed_x - depth || iy > seed_x) {
        return false;
    }

    const int dy = seed_x - iy;
    if (dy < 0 || dy >= static_cast<int>(hud_.proj_min_col.size())) {
        return false;
    }

    const int ix = static_cast<int>(x);
    const int seed_y = static_cast<int>(world_->map_seed_y);
    if (ix < seed_y + static_cast<int>(hud_.proj_min_col[dy]) ||
        ix > seed_y + static_cast<int>(hud_.proj_max_col[dy])) {
        return false;
    }
    return true;
}

u16 ClassicViewQuery::terrain_y_at(i16 col) const
{
    if (col < 0) {
        col = 0;
    } else if (col > 0xD2) {
        col = 0xD2;
    }
    return hud_.terrain_y[static_cast<size_t>(col)];
}

bool ClassicViewQuery::terrain_land_at(i16 col) const
{
    if (col < 0 || col > 0xD2) {
        return true;
    }
    return hud_.terrain_land[static_cast<size_t>(col)] != 0U;
}

i8 ClassicViewQuery::terrain_slope_at(i16 col) const
{
    if (col < 0) {
        col = 0;
    } else if (col > 0xD2) {
        col = 0xD2;
    }
    return static_cast<i8>(hud_.terrain_slope[static_cast<size_t>(col)]);
}

bool ClassicViewQuery::any_visual_anim_active() const
{
    return hud_.scaffold_anim_active != 0U || hud_.anim_dirty != 0U;
}

i8 ClassicViewQuery::anim_frame_dx(u8 unit_type, u8 anim_variant, u8 slot, u8 frame_num, i8 fallback_dx) const
{
    AnimTable *tbl = assets_.resolve_anim_table(unit_type, anim_variant);
    if (tbl == nullptr || slot >= 22U || tbl->frames[slot] == nullptr ||
        tbl->specs[slot] == nullptr || frame_num >= tbl->specs[slot]->num_frames) {
        return fallback_dx;
    }
    const u8 *frame = static_cast<const u8 *>(assets_.get_frame(tbl->frames[slot], frame_num));
    if (frame == nullptr) {
        return fallback_dx;
    }
    return static_cast<i8>(frame[5]);
}

i8 ClassicViewQuery::fx_frame_dx(u8 fx_slot, u8 frame_num, i8 fallback_dx) const
{
    if (assets_.fx_anim_table == nullptr || fx_slot >= 22U ||
        assets_.fx_anim_table->frames[fx_slot] == nullptr ||
        assets_.fx_anim_table->specs[fx_slot] == nullptr ||
        frame_num >= assets_.fx_anim_table->specs[fx_slot]->num_frames) {
        return fallback_dx;
    }
    const u8 *frame = static_cast<const u8 *>(assets_.get_frame(assets_.fx_anim_table->frames[fx_slot], frame_num));
    if (frame == nullptr) {
        return fallback_dx;
    }
    return static_cast<i8>(frame[5]);
}

bool ClassicViewQuery::is_2d_map_view() const
{
    return hud_.map_overlay_mode != 0U;
}

i16 ClassicViewQuery::camera_x() const
{
    return (world_ != nullptr) ? world_->map_seed_y : 0;
}

i16 ClassicViewQuery::camera_y() const
{
    return (world_ != nullptr) ? world_->map_seed_x : 0;
}

/* --- ClassicGameEvents --- */

void ClassicGameEvents::on_message(MsgTarget target, const char *text, bool to_combat_fb)
{
    if (app_ == nullptr || text == nullptr) {
        return;
    }
    switch (target) {
    case MsgTarget::Screen:
        msg_show(*app_, text, app_->screen_fb());
        break;
    case MsgTarget::CombatBar:
        msg_show_vga(*app_, text);
        break;
    case MsgTarget::ModalBanner:
        msg_show_modal(*app_, text, to_combat_fb ? app_->hud.combat_msg_fb : app_->screen_fb());
        break;
    }
}

void ClassicGameEvents::on_wait_ticks(u32 ticks)
{
    if (app_ == nullptr) {
        return;
    }
    wait_ticks(*app_, ticks);
}

void ClassicGameEvents::on_wait_sound(u8 fallback_ticks)
{
    if (app_ == nullptr) {
        return;
    }
    wait_sound(*app_, fallback_ticks);
}

void ClassicGameEvents::on_sfx(u8 snd_id, i16 param)
{
    if (app_ == nullptr) {
        return;
    }
    app_->play_sfx(snd_id, 0, static_cast<u16>(AudioEngine::screen_x_to_pan(param)));
}

void ClassicGameEvents::on_music_track(u8 track_id)
{
    if (app_ == nullptr) {
        return;
    }
    app_->play_music(track_id, 0);
}

void ClassicGameEvents::on_ambient_track(u8 track_id)
{
    if (app_ == nullptr) {
        return;
    }
    app_->audio.set_dig_loop_track(static_cast<i8>(track_id));
}

void ClassicGameEvents::on_audio_purge()
{
    if (app_ == nullptr) {
        return;
    }
    (void)app_->audio.purge(1);
}

void ClassicGameEvents::on_audio_stop()
{
    if (app_ == nullptr) {
        return;
    }
    app_->stop_audio();
}

void ClassicGameEvents::on_hud_dirty(u8 flags)
{
    if (app_ == nullptr) {
        return;
    }
    if ((flags & kHudDirtyBuildSprites) != 0U) {
        build_refresh_sprites(*app_);
    }
    if ((flags & kHudDirtyMinimap) != 0U) {
        render3d_redraw_minimap(*app_);
    }
    if ((flags & kHudDirty2DViews) != 0U) {
        render3d_refresh_2d_views(*app_);
    }
    if ((flags & kHudDirtyBottomBar) != 0U) {
        sim_refresh_bottom_bar(*app_);
    }
}

void ClassicGameEvents::on_party_slider_dirty(u8 party)
{
    if (app_ == nullptr) {
        return;
    }
    view_redraw_party_slider(*app_, static_cast<i16>(party));
}

void ClassicGameEvents::on_world_loaded()
{
    if (app_ == nullptr) {
        return;
    }
    u8 pal[768];
    void *pal_res = app_->assets.load(app_->assets.pal_entry);
    season_unpack_palette(*app_, pal_res, pal);
    if (app_->config.suppress_msgs == 0U) {
        app_->plat.video.set_palette(pal);
    }
}

void ClassicGameEvents::on_session_reset()
{
    if (app_ == nullptr) {
        return;
    }
    if (app_->hud.view_save_top != nullptr) {
        app_->assets.free(app_->hud.view_save_top);
        app_->hud.view_save_top = nullptr;
    }
    if (app_->hud.view_save_bot != nullptr) {
        app_->assets.free(app_->hud.view_save_bot);
        app_->hud.view_save_bot = nullptr;
    }
    app_->assets.flush_temp_strings();
    if (app_->hud.sparkle_save_buf != nullptr) {
        app_->assets.free(app_->hud.sparkle_save_buf);
        app_->hud.sparkle_save_buf = nullptr;
    }
    app_->cursor.reset_drawn();
}

void ClassicGameEvents::on_unit_card_close()
{
    if (app_ == nullptr) {
        return;
    }
    unit_card_close(*app_);
}

void ClassicGameEvents::on_spell_impact_delay(u16 ticks)
{
    if (app_ == nullptr) {
        return;
    }
    menu_step_time(*app_, static_cast<i16>(ticks));
}

void ClassicGameEvents::on_season_will_change(u8 /*old_season*/)
{
    if (app_ == nullptr) {
        return;
    }
    u8 pal[768];
    void *raw_pal = app_->assets.load(app_->assets.pal_entry);
    season_unpack_palette(*app_, raw_pal, pal);
    fade_out_palette(*app_, pal);
    app_->cursor.hide(&app_->hud.screen_rect);
}

void ClassicGameEvents::on_season_changed(u8 new_season, bool is_summer)
{
    if (app_ == nullptr) {
        return;
    }
    static constexpr const char *season_names[3] = { "spring", "fall", "winter" };
    u8 pal[768];
    char msg_buf[80];

    view_rebuild_screen(*app_, 0);
    app_->cursor.show(&app_->hud.screen_rect);

    if (is_summer) {
        msg_show_modal(*app_, "The season has changed to summer.", app_->screen_fb());
    } else {
        msg_show_modal(*app_,
                       AssetStore::sprintf(msg_buf, "The season has changed to %s.",
                                           season_names[new_season < 3U ? new_season : 0U]),
                       app_->screen_fb());
    }

    void *raw_pal = app_->assets.load(app_->assets.pal_entry);
    season_unpack_palette(*app_, raw_pal, pal);
    fade_in_palette(*app_, pal);
}

void ClassicGameEvents::on_promotion(u8 mode, const char *lord_name, const char *title, u8 is_growth)
{
    if (app_ == nullptr) {
        return;
    }
    cutscene_show_promotion(*app_, mode, lord_name, title, is_growth);
}

void ClassicGameEvents::on_stronghold_fallen(u8 mode, const char *unit_name, u8 cutscene_id, bool /*is_player*/)
{
    if (app_ == nullptr) {
        return;
    }
    cutscene_show_promotion(*app_, static_cast<i16>(cutscene_id), unit_name, nullptr, mode);
}

void ClassicGameEvents::on_campaign_victory(const char * /*lord_name*/, const char * /*title*/)
{
    if (app_ == nullptr) {
        return;
    }
    app_->stop_audio();
    app_->audio.set_midi_loop_track(0x54);
    app_->play_music(0x54, 0);
    highscores_record(*app_);
    app_->cursor.hide(&app_->hud.screen_rect);
    unit_card_draw_bg(*app_);
    msg_show_vga(*app_, "Your may continue playing, but your score will not be recorded.");
    highscores_show(*app_);
    menu_redraw_world(*app_);
    view_redraw_all(*app_);
    app_->cursor.show(&app_->hud.screen_rect);
    app_->stop_audio();
    app_->audio.set_midi_loop_track(-1);
}

void ClassicGameEvents::on_campaign_defeat(const char * /*unit_name*/)
{
    if (app_ == nullptr) {
        return;
    }
    app_->play_music(0x44, 0);
    app_->audio.set_midi_loop_track(0x44);
    msg_show_modal(*app_, "Your main stronghold has been destroyed. Game over.", app_->screen_fb());
    highscores_record(*app_);
    app_->cursor.hide(&app_->hud.screen_rect);
    unit_card_draw_bg(*app_);
    highscores_show(*app_);
    app_->cursor.reset_drawn();
    app_->cursor.show(&app_->hud.screen_rect);
    app_->stop_audio();
    app_->audio.set_midi_loop_track(-1);
}

void ClassicGameEvents::on_all_enemies_defeated(bool won_game)
{
    if (app_ == nullptr) {
        return;
    }
    app_->stop_audio();
    app_->audio.set_midi_loop_track(0x54);
    app_->play_music(0x54, 0);
    msg_show_modal(*app_, "You have defeated all enemies.", app_->screen_fb());
    wait_sound(*app_, 0x5A);
    if (!won_game) {
        wait_ticks(*app_, static_cast<u32>(app_->config.victory_msg_delay) << 4);
    } else {
        highscores_record(*app_);
        app_->cursor.hide(&app_->hud.screen_rect);
        unit_card_draw_bg(*app_);
        msg_show_modal(*app_,
                       "You may continue playing, but your score will not be recorded.",
                       app_->screen_fb());
        highscores_show(*app_);
        app_->cursor.reset_drawn();
        menu_redraw_world(*app_);
        view_redraw_all(*app_);
        app_->cursor.show(&app_->hud.screen_rect);
    }
    app_->audio.set_midi_loop_track(-1);
    app_->stop_audio();
}

} // namespace stronghold
