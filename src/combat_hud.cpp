/*
 * combat_hud.cpp: HUD/panel refresh, map scrolling, view toggle, bottom power/sun
 *                 bar, party focus slider feedback & debug hotkeys.
 */
#include <cstdio>
#include <cstdlib>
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

void sim_draw_sun_dial(GameApp &app)
{
    u16 idx;

    app.hud.bottom_bar_mode = 1U;
    if (app.world.season_day < 15U) {
        idx = app.world.season_day;
    } else {
        idx = static_cast<u16>(app.world.season_day - 15U);
    }
    if (idx > 14U) {
        idx = 14U;
    }
    sprite_blit_rle(app, app.assets.hourglass_frames[(idx * 12U) / 15U], 0xC510U, app.screen_fb());
    render2d_step_sun_anim(app);
}

} // namespace

/* Display party stance allocation summary in the bottom message bar. */
void view_update_party_ui(GameApp &app, u8 party)
{
    char msg[120];
    u8 recruit;
    u8 train;
    u8 build;
    i16 count = 0;

    const i8 reg_id = app.world.party_exists[party];
    if (reg_id == -1) {
        return;
    }

    for (i16 i = 0; i < static_cast<i16>(app.battle.entity_count); i++) {
        if (static_cast<i8>(app.battle.entities[i].unit->region_idx) == reg_id) {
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
            app.world.regions[static_cast<u8>(reg_id)]->name,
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
    u16 val = static_cast<u16>(app.world.cur_stance.priority[party]);
    if (force == 0 && app.world.focus_last_prio == val) {
        return;
    }
    app.world.focus_last_prio = val;
    msg_reset_timer(app);
    const i8 reg_idx = app.world.party_exists[party];
    if (reg_idx == -1) {
        return;
    }
    if (build_tile_region_owner(app.engine, app.world.map_seed_y, app.world.map_seed_x) < 0) {
        msg_show(app, "You cannot attract units to this location.", app.screen_fb());
        app.world.cur_stance.priority[party] = 0U;
        return;
    }
    app.world.focus_max_prio = orders_get_max_priority(app.engine, party);
    if (val > app.world.focus_max_prio) {
        val = app.world.focus_max_prio;
        app.world.cur_stance.priority[party] = static_cast<u8>(val);
    }
    const i8 cls = app.world.regions[static_cast<u8>(reg_idx)]->char_class;
    if (cls != -1) {
        msg_show(app,
            AssetStore::sprintf(buf,
                "Attracting %u of a possible %u %s%s to this location.",
                static_cast<unsigned>(val), static_cast<unsigned>(app.world.focus_max_prio),
                kClassUnitNames[static_cast<u8>(cls)],
                combat_plural_s(static_cast<i16>(val))),
            app.screen_fb());
    }
}

/* Draw bottom sun/hourglass dial or real-time battle balance meter. */
void sim_refresh_bottom_bar(GameApp &app)
{
    RectBuf bar_rect  = { 0x00DF, 0x009F, 0x00E2, 0x00C4, app.screen_fb() };
    RectBuf full_rect = { 0x00D0, 0x009D, 0x00E2, 0x00C4, app.screen_fb() };
    u32 friendly = 0U, enemy = 0U;

    if (app.config.suppress_msgs != 0U) {
        return;
    }
    const u8 hide_cur = (app.cursor.busy == 0U) ? 1U : 0U;

    if (hud_can_toggle_view(app.engine) == 0U) {
        if (hide_cur != 0U) app.cursor.hide(&full_rect);
        sim_draw_sun_dial(app);
        if (hide_cur != 0U) app.cursor.show(&full_rect);
        return;
    }

    sim_sum_view_power(app.engine, &friendly, &enemy);
    if (friendly == 0U || enemy == 0U) {
        if (hide_cur != 0U) app.cursor.hide(&full_rect);
        sim_draw_sun_dial(app);
        if (hide_cur != 0U) app.cursor.show(&full_rect);
        return;
    }

    if (app.hud.bottom_bar_mode != 0U) {
        if (hide_cur != 0U) app.cursor.hide(&full_rect);
        sprite_blit_rle(app, app.assets.powerbar_bg, 0xC510U, app.screen_fb());
        sprite_blit_rle(app, app.assets.bottom_bar_sprite, 0xC51DU, app.screen_fb());
        if (hide_cur != 0U) app.cursor.show(&full_rect);
    }

    if (hide_cur != 0U) app.cursor.hide(&bar_rect);
    app.hud.bottom_bar_mode = 0U;

    u16 h1;
    if (friendly == 0U && enemy != 0U) {
        h1 = 0U;
    } else if (friendly != 0U && enemy == 0U) {
        h1 = 0x26U;
    } else {
        h1 = static_cast<u16>((friendly * 36UL) / (friendly + enemy) + 1UL);
    }

    if (app.battle.view_ents_synced != 0U) {
        sim_sum_ent_hp(app.engine, &friendly, &enemy);
        if (friendly != 0U || enemy != 0U) {
            u16 h2;
            if (friendly == 0U && enemy != 0U) {
                h2 = 0U;
            } else if (friendly != 0U && enemy == 0U) {
                h2 = 0x26U;
            } else {
                h2 = static_cast<u16>((friendly * 36UL) / (friendly + enemy) + 1UL);
            }
            h1 = static_cast<u16>((h1 + h2) >> 1);
        }
    }

    if (static_cast<i16>(0xC4 - h1) >= 0x9F) {
        gfx_fill_rect(0xDF, 0x9F, 0xE2, static_cast<i16>(0xC4 - h1), 0x24U, app.screen_fb());
    }
    if (h1 != 0U) {
        gfx_fill_rect(0xDF, static_cast<i16>(0xC5 - h1), 0xE2, 0xC4, 7U, app.screen_fb());
    }

    if (hide_cur != 0U) app.cursor.show(&bar_rect);
}

/* Debug overlay: draw ground and air entity collision grids into bottom lines. */
void combat_debug_draw_grids(GameApp &app)
{
    if (app.config.debug_flag == 0U) {
        return;
    }
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            app.screen_fb()[0xED80U + static_cast<u32>(r) * 320U + static_cast<u32>(c)] =
                static_cast<u8>(app.battle.ent_grid_gnd[r][c] + 0x40U);
        }
    }
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            app.screen_fb()[0xEDF3U + static_cast<u32>(r) * 320U + static_cast<u32>(c)] =
                static_cast<u8>(app.battle.ent_grid_air[r][c] + 0x40U);
        }
    }
    app.plat.video.present();
}

/* Debug key (Alt+Y): petrify the first active on-screen entity. */
void combat_debug_petrify(GameApp &app)
{
    if (app.battle.view_ents_synced == 0U) {
        return;
    }
    for (i16 i = 0; i < static_cast<i16>(app.battle.entity_count); i++) {
        DisplayEntity *e = &app.battle.entities[i];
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

    for (u16 i = 0U; i < app.world.unit_count; i++) {
        Unit *u = &app.world.units[i];
        if (static_cast<u16>(u->x) >= static_cast<u16>(app.world.map_seed_y - 2) &&
            static_cast<u16>(u->x) <= static_cast<u16>(app.world.map_seed_y + 1) &&
            u->y == app.world.map_seed_x) {
            u->unit_type++;
            if (u->unit_type > 41U) {
                u->unit_type = 0U;
            }
            msg_show_vga(app,
                AssetStore::sprintf(buf, "Enemy %s.", kUnitDefs[u->unit_type].name));
        }
    }
    app.hud.msg_active = 0U;
    app.battle.view_ents_synced = 0U;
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
    sprite_init_noise(app);

    app.config.sub_err = 9U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 9);
    msg_reset_timer(app);

    app.config.sub_err = 10U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 10);
    unit_clear_entities(app.engine);

    app.config.sub_err = 11U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 11);
    render3d_redraw_scene_raw(app);

    app.config.sub_err = 12U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 12);
    orders_load_cur_tile(app.engine);

    app.config.sub_err = 13U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 13);
    app.hud.vga_fb = app.screen_fb();

    if (app.config.suppress_msgs == 0U) {
        for (i16 i = 0; i < 5; i++) {
            hud_update_party_slot(app, i);
            hud_draw_party_btn(app, i, app.screen_fb());
        }
        app.config.sub_err = 14U;
        if (app.config.debug_flag != 0U) std::printf("%d \r", 14);
    }

    app.config.sub_err = 15U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 15);
    stronghold_update_nav_nodes(app);

    app.config.sub_err = 16U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 16);
    view_init_nav_graph(app);

    app.config.sub_err = 17U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 17);
    if (app.hud.overview_unlocked == 0U) {
        view_disable_nav_node(app, 8);
    }

    app.config.sub_err = 18U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 18);
    app.config.sub_err = 19U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 19);
    hud_redraw_panel(app);

    app.config.sub_err = 20U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 20);
    if (app.world.paused != 0U && app.hud.map_overlay_mode == 0U) {
        menu_update_pause_btn(app);
    }
    app.plat.video.present();
}

/* Refresh right-hand party panels, nav graph, and active party selection. */
void view_refresh_panels(GameApp &app)
{
    sprite_init_noise(app);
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
    u8 d = static_cast<u8>(dir);

    sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());

    if (fast != 0) {
        switch (d) {
        case 0:
            if (app.world.map_seed_x > 8) {
                app.hud.compass_dir = 0U;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app.engine);
                app.world.map_seed_x = static_cast<i16>(app.world.map_seed_x - 8);
                d = 0xFFU;
            }
            break;
        case 1:
            if (app.world.map_seed_y + 17 < 148) {
                app.hud.compass_dir = 2U;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app.engine);
                app.world.map_seed_y = static_cast<i16>(app.world.map_seed_y + 16);
                d = 0xFFU;
            }
            break;
        case 2:
            if (app.world.map_seed_x + 8 <= 57) {
                app.hud.compass_dir = 4U;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app.engine);
                app.world.map_seed_x = static_cast<i16>(app.world.map_seed_x + 8);
                d = 0xFFU;
            }
            break;
        case 3:
            if (app.world.map_seed_y - 17 >= 0) {
                app.hud.compass_dir = 6U;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app.engine);
                app.world.map_seed_y = static_cast<i16>(app.world.map_seed_y - 16);
                d = 0xFFU;
            }
            break;
        }
    }

    switch (d) {
    case 0:
        if (app.world.map_seed_x <= 1) return;
        app.hud.compass_dir = 0U;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app.engine);
        app.world.map_seed_x--;
        break;
    case 1:
        if (app.world.map_seed_y + 5 >= 148) return;
        app.hud.compass_dir = 2U;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app.engine);
        app.world.map_seed_y = static_cast<i16>(app.world.map_seed_y + 4);
        break;
    case 2:
        if (app.world.map_seed_x + 1 > 57) return;
        app.hud.compass_dir = 4U;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app.engine);
        app.world.map_seed_x++;
        break;
    case 3:
        if (app.world.map_seed_y - 6 < 0) return;
        app.hud.compass_dir = 6U;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app.engine);
        app.world.map_seed_y = static_cast<i16>(app.world.map_seed_y - 4);
        break;
    }

    if (app.hud.msg_active != 0U) {
        msg_show_vga(app, "");
    }
    app.hud.msg_active = 0U;
    app.battle.view_ents_synced = 0U;

    app.config.sub_err = 0x33U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 0x33);
    view_rebuild_screen(app, 1);

    app.config.sub_err = 0x35U;
    if (app.config.debug_flag != 0U) std::printf("%d \r", 0x35);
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
    while (app.hud.active_party != 5U && app.world.party_exists[app.hud.active_party] == -1) {
        if (app.hud.active_party == 0U) {
            app.hud.active_party = 5U;
        } else {
            app.hud.active_party--;
        }
    }

    if (app.config.suppress_msgs == 0U) {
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
        hud_set_priority(app, static_cast<i16>(app.world.cur_stance.priority[app.hud.active_party]), app.screen_fb());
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
    for (i16 i = 0; i < static_cast<i16>(app.battle.entity_count); i++) {
        if (app.battle.entities[i].side != 0U) {
            combat_kill_entity(app.engine, nullptr, &app.battle.entities[i]);
        }
    }
}

} // namespace stronghold
