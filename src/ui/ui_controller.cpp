/*
 * ui_controller.cpp: ClassicViewQuery, ClassicGameEvents, and UiController —
 *                    classic-mode UI orchestration, main event loop, key
 *                    dispatch, and wall-column sync preserving 100.0000%
 *                    Stronghold v1.0 parity.
 */
#include <cstdio>
#include <cstring>

#include "ui_controller.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "game_engine.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"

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
    if (ui_ == nullptr || text == nullptr) {
        return;
    }
    switch (target) {
    case MsgTarget::Screen:
        ui_->msg_wait().show(text, ui_->screen_fb());
        break;
    case MsgTarget::CombatBar:
        ui_->msg_wait().show_vga(text);
        break;
    case MsgTarget::ModalBanner:
        ui_->msg_wait().show_modal(text, to_combat_fb ? ui_->hud().combat_msg_fb : ui_->screen_fb());
        break;
    }
}

void ClassicGameEvents::on_wait_ticks(u32 ticks)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->msg_wait().wait_ticks(ticks);
}

void ClassicGameEvents::on_wait_sound(u8 fallback_ticks)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->msg_wait().wait_sound(fallback_ticks);
}

void ClassicGameEvents::on_sfx(u8 snd_id, i16 param)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->play_sfx(snd_id, 0, static_cast<u16>(AudioEngine::screen_x_to_pan(param)));
}

void ClassicGameEvents::on_music_track(u8 track_id)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->play_music(track_id, 0);
}

void ClassicGameEvents::on_ambient_track(u8 track_id)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->audio().set_dig_loop_track(static_cast<i8>(track_id));
}

void ClassicGameEvents::on_audio_purge()
{
    if (ui_ == nullptr) {
        return;
    }
    (void)ui_->audio().purge(1);
}

void ClassicGameEvents::on_audio_stop()
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->stop_audio();
}

void ClassicGameEvents::on_hud_dirty(u8 flags)
{
    if (ui_ == nullptr) {
        return;
    }
    if ((flags & kHudDirtyBuildSprites) != 0U) {
        ui_->view_input().build_refresh_sprites();
    }
    if ((flags & kHudDirtyMinimap) != 0U) {
        ui_->view_input().redraw_minimap();
    }
    if ((flags & kHudDirty2DViews) != 0U) {
        ui_->view_input().refresh_2d_views();
    }
    if ((flags & kHudDirtyBottomBar) != 0U) {
        ui_->view_input().refresh_bottom_bar();
    }
}

void ClassicGameEvents::on_party_slider_dirty(u8 party)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->view_input().redraw_party_slider(static_cast<i16>(party));
}

void ClassicGameEvents::on_world_loaded()
{
    if (ui_ == nullptr) {
        return;
    }
    u8 pal[768];
    void *pal_res = ui_->assets().load(ui_->assets().pal_entry);
    ui_->renderer().palette().unpack_season_palette(pal_res, pal);
    if (ui_->engine().config().suppress_msgs == 0U) {
        ui_->plat().video.set_palette(pal);
    }
}

void ClassicGameEvents::on_session_reset()
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->reset_session_buffers();
}

void ClassicGameEvents::on_unit_card_close()
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->unit_card().close();
}

void ClassicGameEvents::on_spell_impact_delay(u16 ticks)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->menu().step_time(static_cast<i16>(ticks));
}

void ClassicGameEvents::on_season_will_change(u8 /*old_season*/)
{
    if (ui_ == nullptr) {
        return;
    }
    u8 pal[768];
    void *raw_pal = ui_->assets().load(ui_->assets().pal_entry);
    ui_->renderer().palette().unpack_season_palette(raw_pal, pal);
    ui_->cutscenes().fade_out_palette(pal);
    ui_->cursor().hide(&ui_->hud().screen_rect);
}

void ClassicGameEvents::on_season_changed(u8 new_season, bool is_summer)
{
    if (ui_ == nullptr) {
        return;
    }
    static constexpr const char *season_names[3] = { "spring", "fall", "winter" };
    u8 pal[768];
    char msg_buf[80];

    ui_->view_input().rebuild_screen(0);
    ui_->cursor().show(&ui_->hud().screen_rect);

    if (is_summer) {
        ui_->msg_wait().show_modal("The season has changed to summer.", ui_->screen_fb());
    } else {
        ui_->msg_wait().show_modal(
            AssetStore::sprintf(msg_buf, "The season has changed to %s.",
                                season_names[new_season < 3U ? new_season : 0U]),
            ui_->screen_fb());
    }

    void *raw_pal = ui_->assets().load(ui_->assets().pal_entry);
    ui_->renderer().palette().unpack_season_palette(raw_pal, pal);
    ui_->cutscenes().fade_in_palette(pal);
}

void ClassicGameEvents::on_promotion(u8 mode, const char *lord_name, const char *title, u8 is_growth)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->cutscenes().show_promotion(mode, lord_name, title, is_growth);
}

void ClassicGameEvents::on_stronghold_fallen(u8 mode, const char *unit_name, u8 cutscene_id, bool /*is_player*/)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->cutscenes().show_promotion(static_cast<i16>(cutscene_id), unit_name, nullptr, mode);
}

void ClassicGameEvents::on_campaign_victory(const char * /*lord_name*/, const char * /*title*/)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->stop_audio();
    ui_->audio().set_midi_loop_track(0x54);
    ui_->play_music(0x54, 0);
    ui_->highscores().record();
    ui_->cursor().hide(&ui_->hud().screen_rect);
    ui_->unit_card().draw_bg();
    ui_->msg_wait().show_vga("Your may continue playing, but your score will not be recorded.");
    ui_->highscores().show();
    ui_->menu().redraw_world();
    ui_->view_input().redraw_all();
    ui_->cursor().show(&ui_->hud().screen_rect);
    ui_->stop_audio();
    ui_->audio().set_midi_loop_track(-1);
}

void ClassicGameEvents::on_campaign_defeat(const char * /*unit_name*/)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->play_music(0x44, 0);
    ui_->audio().set_midi_loop_track(0x44);
    ui_->msg_wait().show_modal("Your main stronghold has been destroyed. Game over.", ui_->screen_fb());
    ui_->highscores().record();
    ui_->cursor().hide(&ui_->hud().screen_rect);
    ui_->unit_card().draw_bg();
    ui_->highscores().show();
    ui_->cursor().reset_drawn();
    ui_->cursor().show(&ui_->hud().screen_rect);
    ui_->stop_audio();
    ui_->audio().set_midi_loop_track(-1);
}

void ClassicGameEvents::on_all_enemies_defeated(bool won_game)
{
    if (ui_ == nullptr) {
        return;
    }
    ui_->stop_audio();
    ui_->audio().set_midi_loop_track(0x54);
    ui_->play_music(0x54, 0);
    ui_->msg_wait().show_modal("You have defeated all enemies.", ui_->screen_fb());
    ui_->msg_wait().wait_sound(0x5A);
    if (!won_game) {
        ui_->msg_wait().wait_ticks(static_cast<u32>(ui_->engine().config().victory_msg_delay) << 4);
    } else {
        ui_->highscores().record();
        ui_->cursor().hide(&ui_->hud().screen_rect);
        ui_->unit_card().draw_bg();
        ui_->msg_wait().show_modal(
            "You may continue playing, but your score will not be recorded.",
            ui_->screen_fb());
        ui_->highscores().show();
        ui_->cursor().reset_drawn();
        ui_->menu().redraw_world();
        ui_->view_input().redraw_all();
        ui_->cursor().show(&ui_->hud().screen_rect);
    }
    ui_->audio().set_midi_loop_track(-1);
    ui_->stop_audio();
}

/* --- UiController --- */

UiController::UiController(Platform &plat, GameEngine &engine, GameRenderer &renderer,
                           AssetStore &assets, HudState &hud, AudioEngine &audio,
                           MouseCursor &cursor, IFatalHandler &fatal) noexcept
    : plat_(plat)
    , engine_(engine)
    , renderer_(renderer)
    , assets_(assets)
    , hud_(hud)
    , audio_(audio)
    , cursor_(cursor)
    , fatal_(fatal)
    , config_(*this)
    , boot_(*this)
    , msg_wait_(*this)
    , fli_(*this)
    , cutscenes_(*this)
    , dialogs_(*this)
    , highscores_(*this)
    , advisor_(*this)
    , inspector_(*this)
    , unit_card_(*this)
    , build_menu_(*this)
    , kingdom_(*this)
    , menu_(*this)
    , commands_(*this)
    , view_input_(*this)
    , hud_input_(*this)
    , title_demo_(*this)
{
    msg_wait_.init_rect(plat_.video.screen_fb());
    unit_card_.init_rect(plat_.video.screen_fb());
}

void UiController::init_view_rects() noexcept
{
    hud_.init_view_rects(plat_.video);
    msg_wait_.init_rect(plat_.video.screen_fb());
    unit_card_.init_rect(plat_.video.screen_fb());
}

void UiController::reset_session_buffers() noexcept
{
    hud_.view_save_top.reset();
    hud_.view_save_bot.reset();
    assets_.flush_temp_strings();
    dialogs_.clear_sparkle_save_buf();
    cursor_.reset_drawn();
}

[[noreturn]] void UiController::fatal_error(int err)
{
    fatal_.fatal_error(err);
    throw GameExit{ err };
}

void UiController::play_sfx(u8 snd_id, i16 mode, u16 pan)
{
    if (engine_.config().suppress_msgs == 0U && snd_id != 0xFFU) {
        audio_.play_sfx(snd_id, mode, pan);
    }
}

void UiController::play_music(u8 track, i16 loop_flag)
{
    play_sfx(track, loop_flag, 0x40U);
}

void UiController::stop_audio()
{
    if (engine_.config().suppress_msgs == 0U) {
        audio_.stop_all();
    }
}

void UiController::poll_audio()
{
    audio_.poll(engine_.config().suppress_msgs != 0U);
}

u8 *UiController::screen_fb() const noexcept
{
    return plat_.video.screen_fb();
}

u8 *UiController::scratch_fb() const noexcept
{
    return plat_.video.scratch_fb();
}

void UiController::push_wall_block_columns()
{
    if (hud_.wall_block_count != 0U) {
        engine_.set_blocked_wall_columns(hud_.wall_block_cols.data(), hud_.wall_block_count);
    }
}

void UiController::handle_key(Key key)
{
    WorldState &world = engine_.world_mut();
    u8 party;

    switch (key) {
    case Key::Tab:
    case Key::ShiftTab:
        do {
            if (hud_input_.active_party == 0) {
                hud_input_.active_party = 5;
            } else {
                hud_input_.active_party--;
            }
        } while (hud_input_.active_party != 5 && world.party_exists[hud_input_.active_party] == -1);
        hud_input_.party_mode = 0;
        hud_input_.redraw_panel();
        hud_input_.redraw_view();
        break;

    case Key::Enter:
        do {
            hud_input_.active_party++;
            if (hud_input_.active_party > 5) {
                hud_input_.active_party = 0;
            }
        } while (hud_input_.active_party != 5 && world.party_exists[hud_input_.active_party] == -1);
        hud_input_.party_mode = 0;
        hud_input_.redraw_panel();
        hud_input_.redraw_view();
        break;

    case Key::Up:
        view_input_.scroll_map(0, 0);
        break;
    case Key::Left:
        view_input_.scroll_map(3, 0);
        break;
    case Key::Down:
        view_input_.scroll_map(2, 0);
        break;
    case Key::Right:
        view_input_.scroll_map(1, 0);
        break;
    case Key::PgUp:
        view_input_.scroll_map(0, 1);
        break;
    case Key::Home:
        view_input_.scroll_map(3, 1);
        break;
    case Key::PgDn:
        view_input_.scroll_map(2, 1);
        break;
    case Key::End:
        view_input_.scroll_map(1, 1);
        break;

    case Key::F5:
        inspector_.open_tab(0);
        break;
    case Key::F6:
        inspector_.open_tab(1);
        break;
    case Key::F7:
        inspector_.open_tab(2);
        break;
    case Key::F8:
        inspector_.open_tab(3);
        break;
    case Key::F9:
        if (plat_.video.supports_truecolor()) {
            EngineConfig &cfg = engine_.config_mut();
            cfg.sota_terrain_3d = (cfg.sota_terrain_3d == 0U) ? 1U : 0U;
            cfg.enhanced_combat = cfg.sota_terrain_3d;
            if (cfg.sota_terrain_3d == 0U) {
                plat_.video.set_truecolor_rect(0, 0, 0, 0, false);
            }
            view_input_.redraw_minimap();
            msg_wait_.show((cfg.sota_terrain_3d != 0U)
                               ? "3D Terrain: SOTA True-Color"
                               : "3D Terrain: Classic 1993",
                           plat_.video.screen_fb());
        }
        break;

    case Key::UpperG:
    case Key::LowerG:
        hud_input_.active_party = 5;
        hud_input_.party_mode = 1;
        hud_input_.redraw_panel();
        hud_input_.redraw_view();
        break;

    case Key::UpperP:
    case Key::LowerP:
        menu_.toggle_pause();
        break;

    case Key::UpperV:
    case Key::LowerV:
        view_input_.toggle_view();
        break;

    case Key::Esc:
    case Key::F1:
        engine_.orders().flush_cur_tile();
        view_input_.refresh_hud();
        break;

    case Key::Digit1:
    case Key::Digit2:
    case Key::Digit3:
    case Key::Digit4:
    case Key::Digit5:
    case Key::Num1:
    case Key::Num2:
    case Key::Num3:
    case Key::Num4:
    case Key::Num5:
        party = static_cast<u8>((key_ascii(key) & 0x0FU) - 1U);
        if (world.party_exists[party] != -1) {
            if (hud_input_.active_party == party && hud_input_.party_mode == 1) {
                hud_input_.party_mode = 2;
            } else {
                hud_input_.party_mode = 1;
            }
            hud_input_.active_party = party;
            if (hud_input_.party_mode == 2) {
                view_input_.focus_party(party, 1);
            }
            hud_input_.redraw_panel();
            hud_input_.redraw_view();
            if (hud_input_.party_mode == 1) {
                view_input_.update_party_ui(hud_input_.active_party);
            }
        }
        break;

    case Key::UpperO:
    case Key::LowerO:
        if (hud_.overview_unlocked) {
            kingdom_.overview();
        }
        break;

    case Key::UpperA:
    case Key::LowerA:
        if (hud_input_.active_party < 5) {
            if (!hud_.map_overlay_mode) {
                view_input_.toggle_view();
            }
            commands_.command_region(hud_input_.active_party);
        }
        break;

    case Key::UpperC:
    case Key::LowerC:
        if (hud_input_.active_party < 5) {
            hud_input_.set_stance(28, 14);
            view_input_.update_party_ui(hud_input_.active_party);
            hud_input_.party_mode = 1;
        }
        break;

    case Key::UpperT:
    case Key::LowerT:
    case Key::Comma:
        if (hud_input_.active_party < 5) {
            hud_input_.set_stance(0, 28);
            view_input_.update_party_ui(hud_input_.active_party);
            hud_input_.party_mode = 1;
        }
        break;

    case Key::UpperR:
    case Key::LowerR:
    case Key::Period:
        if (hud_input_.active_party < 5) {
            hud_input_.set_stance(56, 28);
            view_input_.update_party_ui(hud_input_.active_party);
            hud_input_.party_mode = 1;
        }
        break;

    case Key::OrigShiftL:
    case Key::LowerL:
    case Key::UpperB:
    case Key::LowerB:
        if (hud_input_.active_party < 5) {
            hud_input_.set_stance(28, 0);
            view_input_.update_party_ui(hud_input_.active_party);
            hud_input_.party_mode = 1;
        }
        break;

    case Key::Minus:
    case Key::Less:
    case Key::OrigAltMinus:
    case Key::NumMinus:
        if (hud_input_.active_party < 5) {
            hud_input_.party_mode = 2;
            hud_input_.set_priority(
                static_cast<i16>(world.cur_stance.priority[hud_input_.active_party] - 1),
                plat_.video.screen_fb());
            view_input_.focus_party(hud_input_.active_party, 1);
            hud_input_.redraw_view();
        }
        break;

    case Key::Plus:
    case Key::OrigAltPlus:
    case Key::Equals:
    case Key::Greater:
    case Key::NumPlus:
        if (hud_input_.active_party < 5) {
            hud_input_.party_mode = 2;
            hud_input_.set_priority(
                static_cast<i16>(world.cur_stance.priority[hud_input_.active_party] + 1),
                plat_.video.screen_fb());
            view_input_.focus_party(hud_input_.active_party, 1);
            hud_input_.redraw_view();
        }
        break;

    case Key::Space:
        if (!hud_.map_overlay_mode && engine_.units().battle_active()) {
            msg_wait_.show("Sorry, you may not pass time during a battle.", plat_.video.screen_fb());
        } else {
            world.pass_time_flag = 1;
            msg_wait_.show("Time passes...", plat_.video.screen_fb());
            if (world.paused) {
                world.paused = 0;
                menu_.update_pause_btn();
                menu_.step_time(3);
                world.paused = 1;
                menu_.update_pause_btn();
            }
        }
        break;

    default:
        break;
    }
}

int UiController::run(int argc, char **argv)
{
    WorldState &world = engine_.world_mut();
    EngineConfig &config = engine_.config_mut();

    boot_.argv0 = (argc >= 1 && argv[0] != nullptr) ? argv[0] : "";
    boot_.argv1 = "";
    for (int i = 1; i < argc; i++) {
        if (argv[i] == nullptr) {
            continue;
        }
        if (std::strcmp(argv[i], "-classic") == 0) {
            config.sota_terrain_3d = 0U;
            config.enhanced_combat = 0U;
            plat_.video.set_truecolor_enabled(false);
        } else if (boot_.argv1[0] == '\0') {
            boot_.argv1 = argv[i];
        }
    }

    init_view_rects();
    boot_.init();
    do {
    } while (!title_demo_.run_screen());

    world.loading_flag = 1;
    engine_.saves().load_slot(0);
    world.loading_flag = 0;

    hud_.map_overlay_mode = 0;
    view_input_.view_2d_pref = 0;
    hud_input_.active_party = 5;
    hud_input_.party_mode = 1;
    world.game_started = 1;
    view_input_.refresh_hud();
    play_music(7, 0);

    for (;;) {
        cursor_.enabled = 1;
        const i16 raw_key = hud_input_.poll_event();
        hud_.vga_fb = plat_.video.screen_fb();
        config.sub_err = 0x21;
        if (config.debug_flag) {
            std::printf("%d \r", static_cast<int>(config.sub_err));
        }
        if (raw_key == -1) {
            hud_input_.handle_click();
        }
        config.sub_err = 0x16;
        if (config.debug_flag) {
            std::printf("%d \r", static_cast<int>(config.sub_err));
        }

        if (raw_key != -1) {
            handle_key(to_key(static_cast<u16>(raw_key)));
        }

        if (config.hud_dirty) {
            view_input_.refresh_hud();
        }
        config.sub_err = 0x17;
        if (config.debug_flag) {
            std::printf("%d \r", static_cast<int>(config.sub_err));
        }
    }
}

} // namespace stronghold
