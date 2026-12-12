/*
 * combat_hud_input.cpp: Interactive HUD/panel orchestration, camera scrolling &
 *                       2D map clicks, cursor-safe double-buffered redraws,
 *                       wall-column / audio sync, and debug hotkeys.
 */
#include <cstdio>
#include <cstring>

#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"

namespace stronghold {

namespace {

constexpr u8 s_nav_right_init[12] = { 1, 2, 3, 3, 0, 5, 4, 7, 7, 8, 9, 0 };
constexpr u8 s_nav_left_init[12]  = { 4, 0, 1, 2, 6, 4, 6, 8, 9, 10, 10, 6 };
constexpr u8 s_nav_down_init[12]  = { 9, 8, 8, 7, 11, 7, 10, 7, 8, 9, 10, 10 };
constexpr u8 s_nav_up_init[12]    = { 0, 1, 2, 3, 4, 3, 6, 3, 2, 0, 6, 4 };

void push_wall_block_columns(GameApp &app)
{
    app.ui.push_wall_block_columns();
}

} // namespace

/* Sync visible build queue timers (core), refresh scaffold slots (render),
 * and apply computed ambient audio loop track (audio). */
void build_refresh_sprites(GameApp &app)
{
    build_sync_visible_timers(app.engine);
    const i8 dig_track = app.renderer.terrain().refresh_build_sprites();
    app.audio.set_dig_loop_track(dig_track);
}

/* Cycles alert palette entries (0xEF, 0xEE, 0xEB) and animates the sun icon. */
void render2d_tick_fx(GameApp &app)
{
    RectBuf sun_rect = { 0x00D3, 0x00AF, 0x00DF, 0x00B2, app.screen_fb() };

    if (sim_elapsed_ticks(app.engine, app.hud.pal_cycle_tick) >= 9UL) {
        app.renderer.map2d().apply_alert_palette_cycle(app.plat.input.ticks());
    }

    if (app.hud.sun_anim_suppress == 0U && app.engine.world_mut().paused == 0U && app.hud.bottom_bar_mode == 1U &&
        sim_elapsed_ticks(app.engine, app.hud.sun_anim_tick) >= 4UL) {
        app.cursor.hide(&sun_rect);
        app.renderer.map2d().step_sun_anim(app.plat.input.ticks());
        app.cursor.show(&sun_rect);
    }
}

void render2d_click_overview(GameApp &app, i16 x, i16 y, i16 btn)
{
    i16 nx = static_cast<i16>((app.hud.view_2d_x + x + 2) & ~3);
    i16 ny = static_cast<i16>((y - 2) / 3 + app.hud.view_2d_y);

    if (ny < 0) ny = 0;
    if (nx < 4) nx = 4;
    if (nx + 3 > 147) nx = 144;
    if (ny > 57) ny = 57;

    if (btn != 0 || app.engine.world_mut().map_seed_y != nx || app.engine.world_mut().map_seed_x != ny) {
        sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
        app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
        orders_flush_cur_tile(app.engine);
        app.engine.battle_mut().view_ents_synced = 0U;
        app.engine.set_camera_tile(nx, ny);
        view_rebuild_screen(app, 1);
    }
}

void minimap_click(GameApp &app, i16 x, i16 y, i16 btn)
{
    i16 nx = static_cast<i16>((app.hud.mini_2d_x + x + 2) & ~3);
    i16 ny = static_cast<i16>((y - 2) / 3 + app.hud.mini_2d_y);

    if (ny < 0) ny = 0;
    if (nx < 4) nx = 4;
    if (nx + 3 > 147) nx = 144;
    if (ny > 57) ny = 57;

    if (btn != 0 || app.engine.world_mut().map_seed_y != nx || app.engine.world_mut().map_seed_x != ny) {
        sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
        app.plat.video.present_rect(0x1D, 0x9C, 0xCF, 199);
        orders_flush_cur_tile(app.engine);
        app.engine.battle_mut().view_ents_synced = 0U;
        app.engine.set_camera_tile(nx, ny);
        view_rebuild_screen(app, 1);
    }
}

void minimap_refresh_2d(GameApp &app)
{
    const u8 cursor_free = static_cast<u8>(app.cursor.busy == 0U);

    app.hud.mini_rect.fb = app.hud.combat_msg_fb;
    if (cursor_free != 0U) {
        app.cursor.hide(&app.hud.mini_rect);
    }
    app.renderer.map2d().draw_minimap();
    if (cursor_free != 0U) {
        app.cursor.show(&app.hud.mini_rect);
    }
    app.renderer.terrain().copy_rect(&app.hud.mini_rect);
    if (cursor_free != 0U) {
        app.cursor.flush();
    }
    app.hud.mini_rect.fb = app.screen_fb();
}

/* Redraw whichever 2D map panel is currently active plus the bottom status bar. */
void render3d_draw_2d_views(GameApp &app)
{
    if (!app.hud.map_overlay_mode) {
        app.renderer.map2d().draw_minimap();
    } else {
        app.renderer.map2d().draw_overview_map();
    }
    sim_refresh_bottom_bar(app);
}

/* Capture a rectangle from screen_fb into rect->fb while protecting cursor. */
void render3d_capture_rect(GameApp &app, RectBuf *rect)
{
    u8 *dst_fb = rect->fb;

    rect->fb = app.screen_fb();
    app.cursor.hide(rect);
    gfx_blit_rect(rect->x1, rect->y1, rect->x2, rect->y2, app.screen_fb(), dst_fb);
    app.cursor.show(rect);
    rect->fb = dst_fb;
}

/* Offscreen-render and sync the 2D overview and/or minimap panels. */
void render3d_refresh_2d_views(GameApp &app)
{
    u8 *fb = static_cast<u8 *>(app.assets.alloc(0xFA0FUL));

    if (app.hud.map_overlay_mode) {
        app.hud.view_rect.fb = fb;
        app.cursor.hide(&app.hud.view_rect);
        app.renderer.map2d().draw_overview_map();
        app.cursor.show(&app.hud.view_rect);
        app.renderer.terrain().copy_rect(&app.hud.view_rect);
        app.cursor.flush();
        app.hud.view_rect.fb = app.screen_fb();
    }

    if (!app.hud.map_overlay_mode || !hud_can_toggle_view(app.engine)) {
        app.hud.mini_rect.fb = fb;
        app.cursor.hide(&app.hud.mini_rect);
        app.renderer.map2d().draw_minimap();
        app.cursor.show(&app.hud.mini_rect);
        app.renderer.terrain().copy_rect(&app.hud.mini_rect);
        app.cursor.flush();
        app.hud.mini_rect.fb = app.screen_fb();
    }

    app.assets.free(fb);
    sim_refresh_bottom_bar(app);
}

void render3d_render_mini_3d(GameApp &app)
{
    app.renderer.terrain().render_mini_3d(hud_can_toggle_view(app.engine) != 0U, app.renderer.map2d());
}

/* Full 3D isometric scene orchestration: minimap, camera elev, build slots,
 * pure 3D terrain render, wall-column push to engine, entities, bottom bar. */
void render3d_render_scene(GameApp &app)
{
    if (app.hud.map_overlay_mode) {
        render3d_render_mini_3d(app);
        app.renderer.map2d().draw_overview_map();
        sim_refresh_bottom_bar(app);
        return;
    }

    app.renderer.map2d().draw_minimap();
    app.renderer.terrain().calc_cam_elev();
    build_refresh_sprites(app);

    app.engine.config_mut().sub_err = 0x24U;
    if (app.engine.config_mut().debug_flag != 0U) {
        std::printf("%d \r", 0x24);
    }

    app.renderer.terrain().render_terrain_and_horizon();
    (void)app.engine.consume_clear_ents_on_draw();
    push_wall_block_columns(app);

    app.engine.config_mut().sub_err = 0x26U;
    if (app.engine.config_mut().debug_flag != 0U) {
        std::printf("%d \r", 0x26);
    }

    ent_draw_all(app);

    app.engine.config_mut().sub_err = 0x27U;
    if (app.engine.config_mut().debug_flag != 0U) {
        std::printf("x:%d y:%d  %x %x %x %x   %x %x %x %x    \r",
                    static_cast<int>(app.engine.world_mut().map_seed_y), static_cast<int>(app.engine.world_mut().map_seed_x),
                    static_cast<unsigned>((app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x) * 148 + app.engine.world_mut().map_seed_y - 2] >> 4) & 0xFU),
                    static_cast<unsigned>((app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x) * 148 + app.engine.world_mut().map_seed_y - 1] >> 4) & 0xFU),
                    static_cast<unsigned>((app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x) * 148 + app.engine.world_mut().map_seed_y + 0] >> 4) & 0xFU),
                    static_cast<unsigned>((app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x) * 148 + app.engine.world_mut().map_seed_y + 1] >> 4) & 0xFU),
                    static_cast<unsigned>(app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x + 1) * 148 + app.engine.world_mut().map_seed_y - 2] & 3U),
                    static_cast<unsigned>(app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x + 1) * 148 + app.engine.world_mut().map_seed_y - 1] & 3U),
                    static_cast<unsigned>(app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x + 1) * 148 + app.engine.world_mut().map_seed_y + 0] & 3U),
                    static_cast<unsigned>(app.engine.world_mut().map_flags[static_cast<i32>(app.engine.world_mut().map_seed_x + 1) * 148 + app.engine.world_mut().map_seed_y + 1] & 3U));
    }

    sim_refresh_bottom_bar(app);
}

/* Offscreen-render and sync both main viewport and minimap with cursor safety. */
void render3d_redraw_minimap(GameApp &app)
{
    u8 *fb = static_cast<u8 *>(app.assets.alloc(0xFA0FUL));
    app.hud.view_rect.fb = fb;
    app.hud.mini_rect.fb = fb;

    app.cursor.hide(&app.hud.view_rect);
    app.cursor.hide(&app.hud.mini_rect);
    render3d_render_scene(app);
    app.cursor.show(&app.hud.view_rect);
    app.renderer.terrain().copy_rect(&app.hud.view_rect);
    app.cursor.flush();
    app.cursor.show(&app.hud.mini_rect);
    app.renderer.terrain().copy_rect(&app.hud.mini_rect);

    app.hud.mini_rect.fb = app.screen_fb();
    app.hud.view_rect.fb = app.screen_fb();
    app.assets.free(fb);
}

/* Offscreen-render and sync only the 3D minimap preview box. */
void render3d_redraw_mini_3d(GameApp &app)
{
    u8 *fb = static_cast<u8 *>(app.assets.alloc(0xFA0FUL));
    app.hud.mini_rect.fb = fb;

    app.cursor.hide(&app.hud.mini_rect);
    render3d_render_mini_3d(app);
    app.cursor.show(&app.hud.mini_rect);
    app.renderer.terrain().copy_rect(&app.hud.mini_rect);
    app.cursor.flush();

    app.hud.mini_rect.fb = app.screen_fb();
    app.assets.free(fb);
}

/* Offscreen-render and blit both viewports without cursor hide/show wrapper. */
void render3d_redraw_scene_raw(GameApp &app)
{
    u8 *fb = static_cast<u8 *>(app.assets.alloc(0xFA0FUL));
    app.hud.view_rect.fb = fb;
    app.hud.mini_rect.fb = fb;

    app.engine.config_mut().sub_err = 0x22U;
    render3d_render_scene(app);
    app.engine.config_mut().sub_err = 0x23U;

    app.renderer.terrain().copy_rect(&app.hud.view_rect);
    app.renderer.terrain().copy_rect(&app.hud.mini_rect);

    app.hud.mini_rect.fb = app.screen_fb();
    app.hud.view_rect.fb = app.screen_fb();
    app.assets.free(fb);
}

void entity_renderer_draw_battle(GameApp &app, const BattleFrameSnapshot &snap)
{
    app.engine.config_mut().sub_err = 0x2BU;
    if (app.engine.config_mut().debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(app.engine.config_mut().sub_err));
    }
    app.renderer.entities().draw_battle(snap, app.renderer.terrain());
    push_wall_block_columns(app);
    app.engine.config_mut().sub_err = 0x3AU;
}

void battle_render_entities(GameApp &app)
{
    battle_step_entities(app.engine);
    entity_renderer_draw_battle(app, app.engine.last_battle_snapshot());
}

void ent_draw_all(GameApp &app)
{
    app.engine.config_mut().sub_err = 0x28U;
    app.audio.purge(static_cast<char>(app.engine.config_mut().suppress_msgs == 0U));

    app.renderer.entities().capture_view_backdrop();
    app.engine.config_mut().sub_err = 0x2AU;

    app.engine.sync_and_step_battle();
    entity_renderer_draw_battle(app, app.engine.last_battle_snapshot());
}

void ent_draw_sparkle(GameApp &app)
{
    app.renderer.entities().draw_sparkle(app.engine.last_battle_snapshot());
}

void ent_step_all(GameApp &app)
{
    RectBuf view_clip = { 12, 7, 222, 150, app.screen_fb() };

    app.engine.battle_mut().ent_map_dirty = 0U;
    if (ent_any_anim_active(app.engine) != 0U) {
        app.engine.battle_mut().ent_anim_active = 1U;
    }

    if (app.engine.battle_mut().ent_anim_active != 0U && app.hud.map_overlay_mode == 0U) {
        app.engine.battle_mut().ent_frame_skip++;
        if (app.engine.battle_mut().ent_frame_skip >= 3U) {
            app.hud.fli_buf = app.assets.alloc(0xFA0FUL);
            app.hud.combat_msg_fb = static_cast<u8 *>(app.hud.fli_buf);
            view_clip.fb = app.hud.combat_msg_fb;

            if (ent_any_anim_active(app.engine) == 0U) {
                app.engine.battle_mut().ent_anim_active = 0U;
            }
            battle_render_entities(app);
            app.engine.battle_mut().ent_frame_skip = 0U;
            ent_draw_sparkle(app);

            app.cursor.show(&view_clip);
            gfx_blit_rect(12, 7, 222, 150, app.hud.combat_msg_fb, app.screen_fb());
            app.plat.video.present_rect(12, 7, 222, 150);
            app.cursor.flush();
            app.assets.free(app.hud.fli_buf);
            app.hud.fli_buf = nullptr;

            if (app.engine.battle_mut().ent_map_dirty != 0U) {
                render3d_refresh_2d_views(app);
            }
        }
    }
}

/* Display party stance allocation summary in the bottom message bar. */
void view_update_party_ui(GameApp &app, u8 party)
{
    char msg[120];
    u8 recruit;
    u8 train;
    u8 build;
    i16 count = 0;

    const i8 reg_id = app.engine.world_mut().party_exists[party];
    if (reg_id == -1) {
        return;
    }

    for (i16 i = 0; i < static_cast<i16>(app.engine.battle_mut().entity_count); i++) {
        if (static_cast<i8>(app.engine.battle_mut().entities[i].unit->region_idx) == reg_id) {
            count++;
        }
    }

    orders_get_stance_pcts(app.engine, party, &build, &train, &recruit);
    msg_show(app,
        AssetStore::sprintf(
            msg,
            "The %d unit%s loyal to %s %s %d%% recruiting, %d%% training, and %d%% building.",
            static_cast<int>(count),
            combat_plural_s(count),
            app.engine.world_mut().regions[static_cast<u8>(reg_id)]->name,
            combat_is_or_are(count),
            static_cast<int>(recruit), static_cast<int>(train), static_cast<int>(build)),
        app.screen_fb());
}

/* Display party priority focus summary in the bottom message bar. */
void orders_focus_party(GameApp &app, u8 party, i16 force)
{
    char buf[80];

    if (static_cast<i16>(party) >= 5) {
        return;
    }
    u16 val = static_cast<u16>(app.engine.world_mut().cur_stance.priority[party]);
    if (force == 0 && app.engine.world_mut().focus_last_prio == val) {
        return;
    }
    app.engine.world_mut().focus_last_prio = val;
    msg_reset_timer(app);
    const i8 reg_idx = app.engine.world_mut().party_exists[party];
    if (reg_idx == -1) {
        return;
    }
    if (build_tile_region_owner(app.engine, app.engine.world_mut().map_seed_y, app.engine.world_mut().map_seed_x) < 0) {
        msg_show(app, "You cannot attract units to this location.", app.screen_fb());
        app.engine.world_mut().cur_stance.priority[party] = 0U;
        return;
    }
    app.engine.world_mut().focus_max_prio = orders_get_max_priority(app.engine, party);
    if (val > app.engine.world_mut().focus_max_prio) {
        val = app.engine.world_mut().focus_max_prio;
        app.engine.world_mut().cur_stance.priority[party] = static_cast<u8>(val);
    }
    const i8 cls = app.engine.world_mut().regions[static_cast<u8>(reg_idx)]->char_class;
    if (cls != -1) {
        msg_show(app,
            AssetStore::sprintf(buf,
                "Attracting %u of a possible %u %s%s to this location.",
                static_cast<unsigned>(val), static_cast<unsigned>(app.engine.world_mut().focus_max_prio),
                kClassUnitNames[static_cast<u8>(cls)],
                combat_plural_s(static_cast<i16>(val))),
            app.screen_fb());
    }
}

/* Draw bottom sun/hourglass dial or real-time battle balance meter with cursor safety. */
void sim_refresh_bottom_bar(GameApp &app)
{
    RectBuf bar_rect  = { 0x00DF, 0x009F, 0x00E2, 0x00C4, app.screen_fb() };
    RectBuf full_rect = { 0x00D0, 0x009D, 0x00E2, 0x00C4, app.screen_fb() };
    u32 friendly = 0U, enemy = 0U;

    if (app.engine.config_mut().suppress_msgs != 0U) {
        return;
    }
    const u8 hide_cur = (app.cursor.busy == 0U) ? 1U : 0U;

    if (hud_can_toggle_view(app.engine) == 0U) {
        if (hide_cur != 0U) app.cursor.hide(&full_rect);
        app.renderer.hud_renderer().draw_sun_dial(app.renderer.map2d(), app.plat.input.ticks());
        if (hide_cur != 0U) app.cursor.show(&full_rect);
        return;
    }

    sim_sum_view_power(app.engine, &friendly, &enemy);
    if (friendly == 0U || enemy == 0U) {
        if (hide_cur != 0U) app.cursor.hide(&full_rect);
        app.renderer.hud_renderer().draw_sun_dial(app.renderer.map2d(), app.plat.input.ticks());
        if (hide_cur != 0U) app.cursor.show(&full_rect);
        return;
    }

    if (app.hud.bottom_bar_mode != 0U) {
        if (hide_cur != 0U) app.cursor.hide(&full_rect);
        app.renderer.hud_renderer().draw_power_bar_chrome();
        if (hide_cur != 0U) app.cursor.show(&full_rect);
    }

    if (hide_cur != 0U) app.cursor.hide(&bar_rect);
    const u16 h1 = app.renderer.hud_renderer().compute_power_bar_height(friendly, enemy);
    app.renderer.hud_renderer().draw_power_bar_fill(h1);
    if (hide_cur != 0U) app.cursor.show(&bar_rect);
}

void combat_debug_draw_grids(GameApp &app)
{
    app.renderer.hud_renderer().draw_debug_grids();
}

/* Debug key (Alt+Y): petrify the first active on-screen entity. */
void combat_debug_petrify(GameApp &app)
{
    if (app.engine.battle_mut().view_ents_synced == 0U) {
        return;
    }
    for (i16 i = 0; i < static_cast<i16>(app.engine.battle_mut().entity_count); i++) {
        DisplayEntity *e = &app.engine.battle_mut().entities[i];
        if ((e->status_flags & to_raw(EntStatus::Stoned)) == 0U) {
            combat_dec_if_active(app.engine, e);
            e->status_flags |= to_raw(EntStatus::Stoned);
            app.play_sfx(0x1BU, 0, static_cast<u16>(AudioEngine::screen_x_to_pan(e->x)));
            sim_on_entity_stoned(app.engine);
            return;
        }
    }
}

/* Debug key (Alt+B / Alt+F): cycle building ID on the current tile by step. */
void combat_debug_add_gold(GameApp &app, i16 step)
{
    char buf[81];
    const u8 bldg = app.engine.set_tile_bldg_debug(step);
    if (bldg != 0xFFU) {
        render3d_redraw_minimap(app);
        msg_show_vga(app,
            AssetStore::sprintf(buf, "Building %d %s.", static_cast<int>(bldg), kBldgDefs[bldg].name));
    }
}

/* Debug key (Alt+C): cycle unit/monster type IDs for units at the current tile. */
void combat_debug_spawn_all(GameApp &app)
{
    char buf[80];

    for (u16 i = 0U; i < app.engine.world_mut().unit_count; i++) {
        Unit *u = &app.engine.world_mut().units[i];
        if (static_cast<u16>(u->x) >= static_cast<u16>(app.engine.world_mut().map_seed_y - 2) &&
            static_cast<u16>(u->x) <= static_cast<u16>(app.engine.world_mut().map_seed_y + 1) &&
            u->y == app.engine.world_mut().map_seed_x) {
            u->unit_type++;
            if (u->unit_type > 41U) {
                u->unit_type = 0U;
            }
            msg_show_vga(app,
                AssetStore::sprintf(buf, "Enemy %s.", kUnitDefs[u->unit_type].name));
        }
    }
    app.hud.msg_active = 0U;
    app.engine.battle_mut().view_ents_synced = 0U;
    view_rebuild_screen(app, 1);
}

/* Full main-screen rebuild: stop music, reset noise/entities, render 3D/2D
 * viewports, redraw party names/slots/nav graph/right panel/pause button. */
void view_rebuild_screen(GameApp &app, i16 play_sfx)
{
    hud_clear_card_bg(app);
    app.stop_audio();
    if (play_sfx != 0 && app.hud.cfg_dig_char != '1' && app.hud.cfg_dig_char != '4') {
        app.play_music(6U, 0);
    }

    cmd_clear_mode(app.engine);
    app.hud.map_overlay_mode = app.hud.view_2d_pref;
    if (app.hud.view_2d_pref == 0U && hud_can_toggle_view(app.engine) == 0U) {
        app.hud.map_overlay_mode = 1U;
    }

    menu_draw_view_btn(app);
    /* Preserve classic v1.0 camera-tile entry RNG anchor while keeping pure rendering/dissolve/beam/inspector refreshes 100% isolated on visual_rng. */
    app.engine.sync_camera_rng();
    app.renderer.init_noise();

    app.engine.config_mut().sub_err = 9U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 9);
    msg_reset_timer(app);

    app.engine.config_mut().sub_err = 10U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 10);
    unit_clear_entities(app.engine);

    app.engine.config_mut().sub_err = 11U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 11);
    render3d_redraw_scene_raw(app);

    app.engine.config_mut().sub_err = 12U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 12);
    orders_load_cur_tile(app.engine);

    app.engine.config_mut().sub_err = 13U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 13);
    app.hud.vga_fb = app.screen_fb();

    if (app.engine.config_mut().suppress_msgs == 0U) {
        for (i16 i = 0; i < 5; i++) {
            hud_update_party_slot(app, i);
            hud_draw_party_btn(app, i, app.screen_fb());
        }
        app.engine.config_mut().sub_err = 14U;
        if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 14);
    }

    app.engine.config_mut().sub_err = 15U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 15);
    stronghold_update_nav_nodes(app);

    app.engine.config_mut().sub_err = 16U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 16);
    view_init_nav_graph(app);

    app.engine.config_mut().sub_err = 17U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 17);
    if (app.hud.overview_unlocked == 0U) {
        view_disable_nav_node(app, 8);
    }

    app.engine.config_mut().sub_err = 18U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 18);
    app.engine.config_mut().sub_err = 19U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 19);
    hud_redraw_panel(app);

    app.engine.config_mut().sub_err = 20U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 20);
    if (app.engine.world_mut().paused != 0U && app.hud.map_overlay_mode == 0U) {
        menu_update_pause_btn(app);
    }
    app.plat.video.present();
}

/* Refresh right-hand party panels, nav graph, and active party selection. */
void view_refresh_panels(GameApp &app)
{
    app.renderer.init_noise();
    msg_reset_timer(app);
    unit_clear_entities(app.engine);
    orders_load_cur_tile(app.engine);
    app.hud.vga_fb = app.screen_fb();

    for (i16 i = 0; i < 5; i++) {
        hud_update_party_slot(app, i);
        hud_draw_party_btn(app, i, app.screen_fb());
    }

    stronghold_update_nav_nodes(app);
    view_init_nav_graph(app);
    if (app.hud.overview_unlocked == 0U) {
        view_disable_nav_node(app, 8);
    }
    app.hud.active_party = app.hud.saved_active_party;
    hud_redraw_panel(app);
    app.plat.video.present();
}

/* Scroll camera North(0)/East(1)/South(2)/West(3) by normal or fast step. */
void view_scroll_map(GameApp &app, i16 dir, i16 fast)
{
    const u8 compass_for_dir[4] = { 0U, 2U, 4U, 6U };

    sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());

    if (dir < 0 || dir > 3) {
        return;
    }

    /* Update compass visual before pan_camera mutates world_ (matches classic ordering) */
    const u8 prev_compass = app.hud.compass_dir;
    app.hud.compass_dir = compass_for_dir[dir];
    if (!app.engine.pan_camera(dir, fast != 0)) {
        app.hud.compass_dir = prev_compass;
        return;
    }
    hud_redraw_panel(app);

    if (app.hud.msg_active != 0U) {
        msg_show_vga(app, "");
    }
    app.hud.msg_active = 0U;

    app.engine.config_mut().sub_err = 0x33U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 0x33);
    view_rebuild_screen(app, 1);

    app.engine.config_mut().sub_err = 0x35U;
    if (app.engine.config_mut().debug_flag != 0U) std::printf("%d \r", 0x35);
}

/* Toggle between 3D isometric terrain view and 2D strategic map view. */
void view_toggle(GameApp &app)
{
    app.hud.view_2d_pref = (app.hud.view_2d_pref == 0U) ? 1U : 0U;
    app.hud.map_overlay_mode = app.hud.view_2d_pref;
    menu_toggle_view_btn(app);

    if (hud_can_toggle_view(app.engine) == 0U) {
        app.hud.map_overlay_mode = 1U;
        msg_show_vga(app, "You cannot see the terrain here.");
        app.stop_audio();
    } else {
        unit_clear_entities(app.engine);
        render3d_redraw_scene_raw(app);
        if (app.hud.map_overlay_mode != 0U) {
            app.stop_audio();
        }
        menu_update_pause_btn(app);
    }
    app.plat.video.present();
}

/* Restore saved party selection, redraw screen/panel/sparkle, and reset sim timer. */
void view_redraw_all(GameApp &app)
{
    hud_clear_sparkle(app);
    app.hud.active_party = app.hud.saved_active_party;
    app.hud.party_mode = app.hud.saved_party_mode;
    view_rebuild_screen(app, 0);

    if (app.hud.active_party > 5U) {
        app.hud.active_party = 5U;
    }
    while (app.hud.active_party != 5U && app.engine.world_mut().party_exists[app.hud.active_party] == -1) {
        if (app.hud.active_party == 0U) {
            app.hud.active_party = 5U;
        } else {
            app.hud.active_party--;
        }
    }

    if (app.engine.config_mut().suppress_msgs == 0U) {
        hud_redraw_panel(app);
    }
    hud_redraw_view(app);
    app.engine.sync_sim_clock();
}

/* Open the bottom-left main menu dialog with button press/release animation. */
void view_refresh_hud(GameApp &app)
{
    hud_clear_card_bg(app);
    app.stop_audio();
    app.hud.saved_active_party = app.hud.active_party;
    app.hud.saved_party_mode = app.hud.party_mode;

    sprite_blit_rle(app, app.assets.hud_buttons[4], 0xE249U, app.screen_fb());
    sprite_blit_rle(app, app.assets.hud_buttons[5], 0xE249U, app.screen_fb());
    app.plat.video.present();
    dialog_run_system_menu(app);
    sprite_blit_rle(app, app.assets.hud_buttons[4], 0xE249U, app.screen_fb());
    sprite_blit_rle(app, app.assets.hud_buttons[6], 0xE249U, app.screen_fb());
    app.plat.video.present();

    view_redraw_all(app);
}

/* Reset the 12-node keyboard focus navigation graph (right/left/down/up). */
void view_init_nav_graph(GameApp &app)
{
    std::memcpy(app.hud.nav_right.data(), s_nav_right_init, 12U);
    std::memcpy(app.hud.nav_left.data(),  s_nav_left_init,  12U);
    std::memcpy(app.hud.nav_down.data(),  s_nav_down_init,  12U);
    std::memcpy(app.hud.nav_up.data(),    s_nav_up_init,    12U);
}

/* Bypass a disabled UI node in the 12-node keyboard focus navigation graph. */
void view_disable_nav_node(GameApp &app, i16 node)
{
    for (i16 i = 0; i < 12; i++) {
        if (i == node) {
            continue;
        }
        if (app.hud.nav_right[i] == static_cast<u8>(node)) {
            app.hud.nav_right[i] = (app.hud.nav_right[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : app.hud.nav_right[node];
        }
        if (app.hud.nav_left[i] == static_cast<u8>(node)) {
            app.hud.nav_left[i] = (app.hud.nav_left[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : app.hud.nav_left[node];
        }
        if (app.hud.nav_down[i] == static_cast<u8>(node)) {
            app.hud.nav_down[i] = (app.hud.nav_down[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : app.hud.nav_down[node];
        }
        if (app.hud.nav_up[i] == static_cast<u8>(node)) {
            app.hud.nav_up[i] = (app.hud.nav_up[node] == static_cast<u8>(node)) ? static_cast<u8>(i) : app.hud.nav_up[node];
        }
    }
}

/* Redraw a party's priority slider & mini bar while protecting the mouse cursor. */
void view_redraw_party_slider(GameApp &app, i16 party)
{
    const u8 need_hide = (app.cursor.busy == 0U) ? 1U : 0U;

    if (need_hide != 0U) {
        app.cursor.hide(&app.hud.screen_rect);
    }
    app.hud.vga_fb = app.screen_fb();
    if (static_cast<i16>(app.hud.active_party) == party) {
        hud_set_priority(app, static_cast<i16>(app.engine.world_mut().cur_stance.priority[app.hud.active_party]), app.screen_fb());
    }
    hud_draw_party_btn(app, party, app.screen_fb());
    if (need_hide != 0U) {
        app.cursor.show(&app.hud.screen_rect);
    }
    app.plat.video.present();
}

/* Debug key (Alt+Z): kill all hostile (side != 0) entities on screen. */
void view_debug_reveal_map(GameApp &app)
{
    for (i16 i = 0; i < static_cast<i16>(app.engine.battle_mut().entity_count); i++) {
        if (app.engine.battle_mut().entities[i].side != 0U) {
            combat_kill_entity(app.engine, nullptr, &app.engine.battle_mut().entities[i]);
        }
    }
}

} // namespace stronghold
