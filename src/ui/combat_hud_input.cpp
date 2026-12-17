/*
 * combat_hud_input.cpp: ViewInputController — interactive HUD/panel orchestration,
 *                       camera scrolling & 2D map clicks, cursor-safe double-buffered
 *                       redraws, wall-column / audio sync, and debug hotkeys.
 */
#include <cstdio>
#include <cstring>

#include "view_input_controller.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

namespace {

constexpr u8 s_nav_right_init[12] = { 1, 2, 3, 3, 0, 5, 4, 7, 7, 8, 9, 0 };
constexpr u8 s_nav_left_init[12]  = { 4, 0, 1, 2, 6, 4, 6, 8, 9, 10, 10, 6 };
constexpr u8 s_nav_down_init[12]  = { 9, 8, 8, 7, 11, 7, 10, 7, 8, 9, 10, 10 };
constexpr u8 s_nav_up_init[12]    = { 0, 1, 2, 3, 4, 3, 6, 3, 2, 0, 6, 4 };

} // namespace

/* Sync visible build queue timers (core), refresh scaffold slots (render),
 * and apply computed ambient audio loop track (audio). */
void ViewInputController::build_refresh_sprites()
{
    ui_.engine().construction().sync_visible_timers();
    const i8 dig_track = ui_.renderer().terrain().refresh_build_sprites();
    ui_.audio().set_dig_loop_track(dig_track);
}

/* Cycles alert palette entries (0xEF, 0xEE, 0xEB) and animates the sun icon. */
void ViewInputController::tick_fx()
{
    RectBuf sun_rect = { 0x00D3, 0x00AF, 0x00DF, 0x00B2, ui_.screen_fb() };

    if (ui_.engine().orders().elapsed_ticks(ui_.hud().pal_cycle_tick) >= 9UL) {
        ui_.renderer().map2d().apply_alert_palette_cycle(ui_.plat().input.ticks());
    }

    if (ui_.hud_input().sun_anim_suppress == 0U && ui_.engine().world().paused == 0U && ui_.hud().bottom_bar_mode == 1U &&
        ui_.engine().orders().elapsed_ticks(ui_.hud().sun_anim_tick) >= 4UL) {
        ui_.cursor().hide(&sun_rect);
        ui_.renderer().map2d().step_sun_anim(ui_.plat().input.ticks());
        ui_.cursor().show(&sun_rect);
    }
}

void ViewInputController::click_overview(i16 x, i16 y, i16 btn)
{
    i16 nx = static_cast<i16>((ui_.hud().view_2d_x + x + 2) & ~3);
    i16 ny = static_cast<i16>((y - 2) / 3 + ui_.hud().view_2d_y);

    if (ny < 0) ny = 0;
    if (nx < 4) nx = 4;
    if (nx + 3 > 147) nx = 144;
    if (ny > 57) ny = 57;

    if (btn != 0 || ui_.engine().world().map_seed_y != nx || ui_.engine().world().map_seed_x != ny) {
        ui_.renderer().blitter().blit_rle(ui_.assets().msg_box_sprite, 0xC31DU, ui_.screen_fb());
        ui_.plat().video.present_rect(0x1D, 0x9C, 0xCF, 199);
        ui_.engine().orders().flush_cur_tile();
        ui_.engine().battle_mut().view_ents_synced = 0U;
        ui_.engine().set_camera_tile(nx, ny);
        rebuild_screen(1);
    }
}

void ViewInputController::minimap_click(i16 x, i16 y, i16 btn)
{
    i16 nx = static_cast<i16>((ui_.hud().mini_2d_x + x + 2) & ~3);
    i16 ny = static_cast<i16>((y - 2) / 3 + ui_.hud().mini_2d_y);

    if (ny < 0) ny = 0;
    if (nx < 4) nx = 4;
    if (nx + 3 > 147) nx = 144;
    if (ny > 57) ny = 57;

    if (btn != 0 || ui_.engine().world().map_seed_y != nx || ui_.engine().world().map_seed_x != ny) {
        ui_.renderer().blitter().blit_rle(ui_.assets().msg_box_sprite, 0xC31DU, ui_.screen_fb());
        ui_.plat().video.present_rect(0x1D, 0x9C, 0xCF, 199);
        ui_.engine().orders().flush_cur_tile();
        ui_.engine().battle_mut().view_ents_synced = 0U;
        ui_.engine().set_camera_tile(nx, ny);
        rebuild_screen(1);
    }
}

void ViewInputController::minimap_refresh_2d()
{
    const u8 cursor_free = static_cast<u8>(ui_.cursor().busy == 0U);

    ui_.hud().mini_rect.fb = ui_.hud().combat_msg_fb;
    if (cursor_free != 0U) {
        ui_.cursor().hide(&ui_.hud().mini_rect);
    }
    ui_.renderer().map2d().draw_minimap();
    if (cursor_free != 0U) {
        ui_.cursor().show(&ui_.hud().mini_rect);
    }
    ui_.renderer().terrain().copy_rect(&ui_.hud().mini_rect);
    if (cursor_free != 0U) {
        ui_.cursor().flush();
    }
    ui_.hud().mini_rect.fb = ui_.screen_fb();
}

/* Redraw whichever 2D map panel is currently active plus the bottom status bar. */
void ViewInputController::draw_2d_views()
{
    if (!ui_.hud().map_overlay_mode) {
        ui_.renderer().map2d().draw_minimap();
    } else {
        ui_.renderer().map2d().draw_overview_map();
    }
    refresh_bottom_bar();
}

/* Capture a rectangle from screen_fb into rect->fb while protecting cursor. */
void ViewInputController::capture_rect(RectBuf *rect)
{
    u8 *dst_fb = rect->fb;

    rect->fb = ui_.screen_fb();
    ui_.cursor().hide(rect);
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, ui_.screen_fb(), dst_fb);
    ui_.cursor().show(rect);
    rect->fb = dst_fb;
}

/* Offscreen-render and sync the 2D overview and/or minimap panels. */
void ViewInputController::refresh_2d_views()
{
    auto fb = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);

    if (ui_.hud().map_overlay_mode) {
        ui_.hud().view_rect.fb = fb.get();
        ui_.cursor().hide(&ui_.hud().view_rect);
        ui_.renderer().map2d().draw_overview_map();
        ui_.cursor().show(&ui_.hud().view_rect);
        ui_.renderer().terrain().copy_rect(&ui_.hud().view_rect);
        ui_.cursor().flush();
        ui_.hud().view_rect.fb = ui_.screen_fb();
    }

    if (!ui_.hud().map_overlay_mode || !ui_.engine().kingdom().can_toggle_view(ui_.engine().config())) {
        ui_.hud().mini_rect.fb = fb.get();
        ui_.cursor().hide(&ui_.hud().mini_rect);
        ui_.renderer().map2d().draw_minimap();
        ui_.cursor().show(&ui_.hud().mini_rect);
        ui_.renderer().terrain().copy_rect(&ui_.hud().mini_rect);
        ui_.cursor().flush();
        ui_.hud().mini_rect.fb = ui_.screen_fb();
    }

    fb.reset();
    refresh_bottom_bar();
}

void ViewInputController::render_mini_3d()
{
    ui_.renderer().terrain().render_mini_3d(
        ui_.engine().kingdom().can_toggle_view(ui_.engine().config()) != 0U,
        ui_.renderer().map2d());
}

/* Full 3D isometric scene orchestration: minimap, camera elev, build slots,
 * pure 3D terrain render, wall-column push to engine, entities, bottom bar. */
void ViewInputController::render_scene()
{
    if (ui_.hud().map_overlay_mode) {
        render_mini_3d();
        ui_.renderer().map2d().draw_overview_map();
        refresh_bottom_bar();
        return;
    }

    ui_.renderer().map2d().draw_minimap();
    ui_.renderer().terrain().calc_cam_elev();
    build_refresh_sprites();

    ui_.engine().config_mut().sub_err = 0x24U;
    if (ui_.engine().config().debug_flag != 0U) {
        std::printf("%d \r", 0x24);
    }

    ui_.renderer().terrain().render_terrain_and_horizon();
    (void)ui_.engine().consume_clear_ents_on_draw();
    ui_.push_wall_block_columns();

    ui_.engine().config_mut().sub_err = 0x26U;
    if (ui_.engine().config().debug_flag != 0U) {
        std::printf("%d \r", 0x26);
    }

    ent_draw_all();

    ui_.engine().config_mut().sub_err = 0x27U;
    if (ui_.engine().config().debug_flag != 0U) {
        const WorldState &w = ui_.engine().world();
        std::printf("x:%d y:%d  %x %x %x %x   %x %x %x %x    \r",
                    static_cast<int>(w.map_seed_y), static_cast<int>(w.map_seed_x),
                    static_cast<unsigned>((w.map.flags(static_cast<i16>(w.map_seed_y - 2), w.map_seed_x) >> 4) & 0xFU),
                    static_cast<unsigned>((w.map.flags(static_cast<i16>(w.map_seed_y - 1), w.map_seed_x) >> 4) & 0xFU),
                    static_cast<unsigned>((w.map.flags(w.map_seed_y,                       w.map_seed_x) >> 4) & 0xFU),
                    static_cast<unsigned>((w.map.flags(static_cast<i16>(w.map_seed_y + 1), w.map_seed_x) >> 4) & 0xFU),
                    static_cast<unsigned>(w.map.water_mask(static_cast<i16>(w.map_seed_y - 2), static_cast<i16>(w.map_seed_x + 1))),
                    static_cast<unsigned>(w.map.water_mask(static_cast<i16>(w.map_seed_y - 1), static_cast<i16>(w.map_seed_x + 1))),
                    static_cast<unsigned>(w.map.water_mask(w.map_seed_y,                       static_cast<i16>(w.map_seed_x + 1))),
                    static_cast<unsigned>(w.map.water_mask(static_cast<i16>(w.map_seed_y + 1), static_cast<i16>(w.map_seed_x + 1))));
    }

    refresh_bottom_bar();
}

/* Offscreen-render and sync both main viewport and minimap with cursor safety. */
void ViewInputController::redraw_minimap()
{
    auto fb = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
    ui_.hud().view_rect.fb = fb.get();
    ui_.hud().mini_rect.fb = fb.get();

    ui_.cursor().hide(&ui_.hud().view_rect);
    ui_.cursor().hide(&ui_.hud().mini_rect);
    render_scene();
    ui_.cursor().show(&ui_.hud().view_rect);
    ui_.renderer().terrain().copy_rect(&ui_.hud().view_rect);
    ui_.cursor().flush();
    ui_.cursor().show(&ui_.hud().mini_rect);
    ui_.renderer().terrain().copy_rect(&ui_.hud().mini_rect);

    ui_.hud().mini_rect.fb = ui_.screen_fb();
    ui_.hud().view_rect.fb = ui_.screen_fb();
}

/* Offscreen-render and sync only the 3D minimap preview box. */
void ViewInputController::redraw_mini_3d()
{
    auto fb = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
    ui_.hud().mini_rect.fb = fb.get();

    ui_.cursor().hide(&ui_.hud().mini_rect);
    render_mini_3d();
    ui_.cursor().show(&ui_.hud().mini_rect);
    ui_.renderer().terrain().copy_rect(&ui_.hud().mini_rect);
    ui_.cursor().flush();

    ui_.hud().mini_rect.fb = ui_.screen_fb();
}

/* Offscreen-render and blit both viewports without cursor hide/show wrapper. */
void ViewInputController::redraw_scene_raw()
{
    auto fb = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
    ui_.hud().view_rect.fb = fb.get();
    ui_.hud().mini_rect.fb = fb.get();

    ui_.engine().config_mut().sub_err = 0x22U;
    render_scene();
    ui_.engine().config_mut().sub_err = 0x23U;

    ui_.renderer().terrain().copy_rect(&ui_.hud().view_rect);
    ui_.renderer().terrain().copy_rect(&ui_.hud().mini_rect);

    ui_.hud().mini_rect.fb = ui_.screen_fb();
    ui_.hud().view_rect.fb = ui_.screen_fb();
}

void ViewInputController::draw_battle(const BattleFrameSnapshot &snap)
{
    ui_.engine().config_mut().sub_err = 0x2BU;
    if (ui_.engine().config().debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(ui_.engine().config().sub_err));
    }
    ui_.renderer().entities().draw_battle(snap, ui_.renderer().terrain());
    ui_.push_wall_block_columns();
    ui_.engine().config_mut().sub_err = 0x3AU;
}

void ViewInputController::battle_render_entities()
{
    ui_.engine().battle_sim().step_entities();
    draw_battle(ui_.engine().last_battle_snapshot());
}

void ViewInputController::ent_draw_all()
{
    ui_.engine().config_mut().sub_err = 0x28U;
    ui_.audio().purge(static_cast<char>(ui_.engine().config().suppress_msgs == 0U));

    ui_.renderer().entities().capture_view_backdrop();
    ui_.engine().config_mut().sub_err = 0x2AU;

    ui_.engine().sync_and_step_battle();
    draw_battle(ui_.engine().last_battle_snapshot());
}

void ViewInputController::ent_draw_sparkle()
{
    ui_.renderer().entities().draw_sparkle(ui_.engine().last_battle_snapshot());
}

void ViewInputController::ent_step_all()
{
    RectBuf view_clip = { 12, 7, 222, 150, ui_.screen_fb() };

    ui_.engine().battle_mut().ent_map_dirty = 0U;
    if (ui_.engine().battle_sim().any_anim_active() != 0U) {
        ui_.engine().battle_mut().ent_anim_active = 1U;
    }

    if (ui_.engine().battle().ent_anim_active != 0U && ui_.hud().map_overlay_mode == 0U) {
        ui_.engine().battle_mut().ent_frame_skip++;
        if (ui_.engine().battle().ent_frame_skip >= 3U) {
            auto combat_buf = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);
            ui_.hud().combat_msg_fb = combat_buf.get();
            view_clip.fb = ui_.hud().combat_msg_fb;

            if (ui_.engine().battle_sim().any_anim_active() == 0U) {
                ui_.engine().battle_mut().ent_anim_active = 0U;
            }
            battle_render_entities();
            ui_.engine().battle_mut().ent_frame_skip = 0U;
            ent_draw_sparkle();

            ui_.cursor().show(&view_clip);
            gfx_blit_rect(12, 7, 222, 150, ui_.hud().combat_msg_fb, ui_.screen_fb());
            ui_.plat().video.commit_truecolor_rect(12, 7, 222, 150);
            ui_.plat().video.present_rect(12, 7, 222, 150);
            ui_.cursor().flush();
            combat_buf.reset();

            if (ui_.engine().battle().ent_map_dirty != 0U) {
                refresh_2d_views();
            }
        }
    }
}

/* Display party stance allocation summary in the bottom message bar. */
void ViewInputController::update_party_ui(u8 party)
{
    const WorldState &world = ui_.engine().world();
    const BattleScene &battle = ui_.engine().battle();
    char msg[120];
    u8 recruit;
    u8 train;
    u8 build;
    i16 count = 0;

    const i8 reg_id = world.party_exists[party];
    if (reg_id == -1) {
        return;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        if (static_cast<i8>(battle.entities[i].unit->region_idx) == reg_id) {
            count++;
        }
    }

    ui_.engine().orders().get_stance_pcts(party, &build, &train, &recruit);
    ui_.msg_wait().show(
        AssetStore::sprintf(
            msg,
            "The %d unit%s loyal to %s %s %d%% recruiting, %d%% training, and %d%% building.",
            static_cast<int>(count),
            BattleSim::plural_s(count),
            world.regions[static_cast<u8>(reg_id)]->name,
            BattleSim::is_or_are(count),
            static_cast<int>(recruit), static_cast<int>(train), static_cast<int>(build)),
        ui_.screen_fb());
}

/* Display party priority focus summary in the bottom message bar. */
void ViewInputController::focus_party(u8 party, i16 force)
{
    WorldState &world = ui_.engine().world_mut();
    char buf[80];

    if (static_cast<i16>(party) >= 5) {
        return;
    }
    u16 val = static_cast<u16>(world.cur_stance.priority[party]);
    if (force == 0 && world.focus_last_prio == val) {
        return;
    }
    world.focus_last_prio = val;
    ui_.msg_wait().reset_timer();
    const i8 reg_idx = world.party_exists[party];
    if (reg_idx == -1) {
        return;
    }
    if (ui_.engine().construction().tile_region_owner(world.map_seed_y, world.map_seed_x) < 0) {
        ui_.msg_wait().show("You cannot attract units to this location.", ui_.screen_fb());
        world.cur_stance.priority[party] = 0U;
        return;
    }
    world.focus_max_prio = ui_.engine().orders().get_max_priority(party);
    if (val > world.focus_max_prio) {
        val = world.focus_max_prio;
        world.cur_stance.priority[party] = static_cast<u8>(val);
    }
    const i8 cls = world.regions[static_cast<u8>(reg_idx)]->char_class;
    if (cls != -1) {
        ui_.msg_wait().show(
            AssetStore::sprintf(buf,
                "Attracting %u of a possible %u %s%s to this location.",
                static_cast<unsigned>(val), static_cast<unsigned>(world.focus_max_prio),
                kClassUnitNames[static_cast<u8>(cls)],
                BattleSim::plural_s(static_cast<i16>(val))),
            ui_.screen_fb());
    }
}

/* Draw bottom sun/hourglass dial or real-time battle balance meter with cursor safety. */
void ViewInputController::refresh_bottom_bar()
{
    RectBuf bar_rect  = { 0x00DF, 0x009F, 0x00E2, 0x00C4, ui_.screen_fb() };
    RectBuf full_rect = { 0x00D0, 0x009D, 0x00E2, 0x00C4, ui_.screen_fb() };
    u64 friendly = 0ULL, enemy = 0ULL;

    if (ui_.engine().config().suppress_msgs != 0U) {
        return;
    }

    if (ui_.engine().kingdom().can_toggle_view(ui_.engine().config()) == 0U) {
        ScopedCursorHide guard(ui_.cursor(), full_rect);
        ui_.renderer().hud_renderer().draw_sun_dial(ui_.renderer().map2d(), ui_.plat().input.ticks());
        return;
    }

    ui_.engine().orders().sum_view_power(&friendly, &enemy);
    if (friendly == 0ULL || enemy == 0ULL) {
        ScopedCursorHide guard(ui_.cursor(), full_rect);
        ui_.renderer().hud_renderer().draw_sun_dial(ui_.renderer().map2d(), ui_.plat().input.ticks());
        return;
    }

    if (ui_.hud().bottom_bar_mode != 0U) {
        ScopedCursorHide guard(ui_.cursor(), full_rect);
        ui_.renderer().hud_renderer().draw_power_bar_chrome();
    }

    {
        ScopedCursorHide guard(ui_.cursor(), bar_rect);
        const u16 h1 = ui_.renderer().hud_renderer().compute_power_bar_height(friendly, enemy);
        ui_.renderer().hud_renderer().draw_power_bar_fill(h1);
    }
}

void ViewInputController::debug_draw_grids()
{
    ui_.renderer().hud_renderer().draw_debug_grids();
}

/* Debug key (Alt+Y): petrify the first active on-screen entity. */
void ViewInputController::debug_petrify()
{
    BattleScene &battle = ui_.engine().battle_mut();
    if (battle.view_ents_synced == 0U) {
        return;
    }
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *e = &battle.entities[i];
        if ((e->status_flags & to_raw(EntStatus::Stoned)) == 0U) {
            ui_.engine().battle_sim().dec_if_active(e);
            e->status_flags |= to_raw(EntStatus::Stoned);
            ui_.play_sfx(0x1BU, 0, static_cast<u16>(AudioEngine::screen_x_to_pan(e->x)));
            ui_.engine().orders().on_entity_stoned();
            return;
        }
    }
}

/* Debug key (Alt+B / Alt+F): cycle building ID on the current tile by step. */
void ViewInputController::debug_add_gold(i16 step)
{
    char buf[81];
    const u8 bldg = ui_.engine().set_tile_bldg_debug(step);
    if (bldg != 0xFFU) {
        redraw_minimap();
        ui_.msg_wait().show_vga(
            AssetStore::sprintf(buf, "Building %d %s.", static_cast<int>(bldg), kBldgDefs[bldg].name));
    }
}

/* Debug key (Alt+C): cycle unit/monster type IDs for units at the current tile. */
void ViewInputController::debug_spawn_all()
{
    WorldState &world = ui_.engine().world_mut();
    char buf[80];

    for (u16 i = 0U; i < world.unit_count; i++) {
        Unit *u = &world.units[i];
        if (static_cast<u16>(u->x) >= static_cast<u16>(world.map_seed_y - 2) &&
            static_cast<u16>(u->x) <= static_cast<u16>(world.map_seed_y + 1) &&
            u->y == world.map_seed_x) {
            u->unit_type++;
            if (u->unit_type > 41U) {
                u->unit_type = 0U;
            }
            ui_.msg_wait().show_vga(
                AssetStore::sprintf(buf, "Enemy %s.", kUnitDefs[u->unit_type].name));
        }
    }
    ui_.hud().msg_active = 0U;
    ui_.engine().battle_mut().view_ents_synced = 0U;
    rebuild_screen(1);
}

/* Full main-screen rebuild: stop music, reset noise/entities, render 3D/2D
 * viewports, redraw party names/slots/nav graph/right panel/pause button. */
void ViewInputController::rebuild_screen(i16 play_sfx)
{
    EngineConfig &cfg = ui_.engine().config_mut();

    ui_.hud_input().clear_card_bg();
    ui_.stop_audio();
    if (play_sfx != 0 && ui_.config().cfg_dig_char != '1' && ui_.config().cfg_dig_char != '4') {
        ui_.play_music(6U, 0);
    }

    ui_.engine().orders().clear_mode();
    ui_.hud().map_overlay_mode = view_2d_pref;
    if (view_2d_pref == 0U && ui_.engine().kingdom().can_toggle_view(ui_.engine().config()) == 0U) {
        ui_.hud().map_overlay_mode = 1U;
    }

    ui_.menu().draw_view_btn();
    /* Preserve classic v1.0 camera-tile entry RNG anchor while keeping pure rendering/dissolve/beam/inspector refreshes 100% isolated on visual_rng. */
    ui_.engine().sync_camera_rng();
    ui_.renderer().init_noise();

    cfg.sub_err = 9U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 9);
    ui_.msg_wait().reset_timer();

    cfg.sub_err = 10U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 10);
    ui_.engine().units().clear_entities();

    cfg.sub_err = 11U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 11);
    redraw_scene_raw();

    cfg.sub_err = 12U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 12);
    ui_.engine().orders().load_cur_tile();

    cfg.sub_err = 13U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 13);
    ui_.hud().vga_fb = ui_.screen_fb();

    if (cfg.suppress_msgs == 0U) {
        for (i16 i = 0; i < 5; i++) {
            ui_.hud_input().update_party_slot(i);
            ui_.hud_input().draw_party_btn(i, ui_.screen_fb());
        }
        cfg.sub_err = 14U;
        if (cfg.debug_flag != 0U) std::printf("%d \r", 14);
    }

    cfg.sub_err = 15U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 15);
    ui_.hud_input().update_nav_nodes();

    cfg.sub_err = 16U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 16);
    init_nav_graph();

    cfg.sub_err = 17U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 17);
    if (ui_.hud().overview_unlocked == 0U) {
        disable_nav_node(8);
    }

    cfg.sub_err = 18U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 18);
    cfg.sub_err = 19U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 19);
    ui_.hud_input().redraw_panel();

    cfg.sub_err = 20U;
    if (cfg.debug_flag != 0U) std::printf("%d \r", 20);
    if (ui_.engine().world().paused != 0U && ui_.hud().map_overlay_mode == 0U) {
        ui_.menu().update_pause_btn();
    }
    ui_.plat().video.present();
}

/* Refresh right-hand party panels, nav graph, and active party selection. */
void ViewInputController::refresh_panels()
{
    ui_.renderer().init_noise();
    ui_.msg_wait().reset_timer();
    ui_.engine().units().clear_entities();
    ui_.engine().orders().load_cur_tile();
    ui_.hud().vga_fb = ui_.screen_fb();

    for (i16 i = 0; i < 5; i++) {
        ui_.hud_input().update_party_slot(i);
        ui_.hud_input().draw_party_btn(i, ui_.screen_fb());
    }

    ui_.hud_input().update_nav_nodes();
    init_nav_graph();
    if (ui_.hud().overview_unlocked == 0U) {
        disable_nav_node(8);
    }
    ui_.hud_input().active_party = ui_.hud_input().saved_active_party;
    ui_.hud_input().redraw_panel();
    ui_.plat().video.present();
}

/* Scroll camera North(0)/East(1)/South(2)/West(3) by normal or fast step. */
void ViewInputController::scroll_map(i16 dir, i16 fast)
{
    const u8 compass_for_dir[4] = { 0U, 2U, 4U, 6U };

    ui_.renderer().blitter().blit_rle(ui_.assets().msg_box_sprite, 0xC31DU, ui_.screen_fb());

    if (dir < 0 || dir > 3) {
        return;
    }

    /* Update compass visual before pan_camera mutates world_ (matches classic ordering) */
    const u8 prev_compass = compass_dir;
    compass_dir = compass_for_dir[dir];
    if (!ui_.engine().pan_camera(dir, fast != 0)) {
        compass_dir = prev_compass;
        return;
    }
    ui_.hud_input().redraw_panel();

    if (ui_.hud().msg_active != 0U) {
        ui_.msg_wait().show_vga("");
    }
    ui_.hud().msg_active = 0U;

    ui_.engine().config_mut().sub_err = 0x33U;
    if (ui_.engine().config().debug_flag != 0U) std::printf("%d \r", 0x33);
    rebuild_screen(1);

    ui_.engine().config_mut().sub_err = 0x35U;
    if (ui_.engine().config().debug_flag != 0U) std::printf("%d \r", 0x35);
}

/* Toggle between 3D isometric terrain view and 2D strategic map view. */
void ViewInputController::toggle_view()
{
    view_2d_pref = (view_2d_pref == 0U) ? 1U : 0U;
    ui_.hud().map_overlay_mode = view_2d_pref;
    ui_.menu().toggle_view_btn();

    if (ui_.engine().kingdom().can_toggle_view(ui_.engine().config()) == 0U) {
        ui_.hud().map_overlay_mode = 1U;
        ui_.msg_wait().show_vga("You cannot see the terrain here.");
        ui_.stop_audio();
    } else {
        ui_.engine().units().clear_entities();
        redraw_scene_raw();
        if (ui_.hud().map_overlay_mode != 0U) {
            ui_.stop_audio();
        }
        ui_.menu().update_pause_btn();
    }
    ui_.plat().video.present();
}

/* Restore saved party selection, redraw screen/panel/sparkle, and reset sim timer. */
void ViewInputController::redraw_all()
{
    HudInputController &hi = ui_.hud_input();

    hi.clear_sparkle();
    hi.active_party = hi.saved_active_party;
    hi.party_mode = hi.saved_party_mode;
    rebuild_screen(0);

    if (hi.active_party > 5U) {
        hi.active_party = 5U;
    }
    while (hi.active_party != 5U && ui_.engine().world().party_exists[hi.active_party] == -1) {
        if (hi.active_party == 0U) {
            hi.active_party = 5U;
        } else {
            hi.active_party--;
        }
    }

    if (ui_.engine().config().suppress_msgs == 0U) {
        hi.redraw_panel();
    }
    hi.redraw_view();
    ui_.engine().sync_sim_clock();
}

/* Open the bottom-left main menu dialog with button press/release animation. */
void ViewInputController::refresh_hud()
{
    HudInputController &hi = ui_.hud_input();

    hi.clear_card_bg();
    ui_.stop_audio();
    hi.saved_active_party = hi.active_party;
    hi.saved_party_mode = hi.party_mode;

    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[4], 0xE249U, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[5], 0xE249U, ui_.screen_fb());
    ui_.plat().video.present();
    ui_.dialogs().run_system_menu();
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[4], 0xE249U, ui_.screen_fb());
    ui_.renderer().blitter().blit_rle(ui_.assets().hud_buttons[6], 0xE249U, ui_.screen_fb());
    ui_.plat().video.present();

    redraw_all();
}

/* Reset the 12-node keyboard focus navigation graph (right/left/down/up). */
void ViewInputController::init_nav_graph()
{
    HudInputController &hi = ui_.hud_input();

    std::memcpy(hi.nav_right.data(), s_nav_right_init, 12U);
    std::memcpy(hi.nav_left.data(),  s_nav_left_init,  12U);
    std::memcpy(hi.nav_down.data(),  s_nav_down_init,  12U);
    std::memcpy(hi.nav_up.data(),    s_nav_up_init,    12U);
}

/* Bypass a disabled UI node in the 12-node keyboard focus navigation graph. */
void ViewInputController::disable_nav_node(i16 node)
{
    HudInputController &hi = ui_.hud_input();

    for (i16 i = 0; i < 12; i++) {
        if (i == node) {
            continue;
        }
        if (hi.nav_right[i] == static_cast<u8>(node)) {
            hi.nav_right[i] = (hi.nav_right[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : hi.nav_right[node];
        }
        if (hi.nav_left[i] == static_cast<u8>(node)) {
            hi.nav_left[i] = (hi.nav_left[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : hi.nav_left[node];
        }
        if (hi.nav_down[i] == static_cast<u8>(node)) {
            hi.nav_down[i] = (hi.nav_down[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : hi.nav_down[node];
        }
        if (hi.nav_up[i] == static_cast<u8>(node)) {
            hi.nav_up[i] = (hi.nav_up[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : hi.nav_up[node];
        }
    }
}

/* Redraw a party's priority slider & mini bar while protecting the mouse cursor. */
void ViewInputController::redraw_party_slider(i16 party)
{
    {
        ScopedCursorHide guard(ui_.cursor(), ui_.hud().screen_rect);
        ui_.hud().vga_fb = ui_.screen_fb();
        if (static_cast<i16>(ui_.hud_input().active_party) == party) {
            ui_.hud_input().set_priority(
                static_cast<i16>(ui_.engine().world().cur_stance.priority[ui_.hud_input().active_party]),
                ui_.screen_fb());
        }
        ui_.hud_input().draw_party_btn(party, ui_.screen_fb());
    }
    ui_.plat().video.present();
}

/* Debug key (Alt+Z): kill all hostile (side != 0) entities on screen. */
void ViewInputController::debug_reveal_map()
{
    BattleScene &battle = ui_.engine().battle_mut();
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        if (battle.entities[i].side != 0U) {
            ui_.engine().battle_sim().kill_entity(nullptr, &battle.entities[i]);
        }
    }
}

} // namespace stronghold
