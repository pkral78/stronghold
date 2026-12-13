#pragma once

/*
 * view_input_controller.hpp: Interactive HUD/panel orchestration, camera scroll
 *                            & 2D map clicks, cursor-safe double-buffered redraws,
 *                            nav-graph setup, and debug hotkeys.
 */

#include "types.hpp"
#include "asset_types.hpp"

namespace stronghold {

struct BattleFrameSnapshot;
class UiController;

class ViewInputController {
public:
    explicit ViewInputController(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~ViewInputController() = default;

    ViewInputController(const ViewInputController &) = delete;
    ViewInputController &operator=(const ViewInputController &) = delete;
    ViewInputController(ViewInputController &&) = delete;
    ViewInputController &operator=(ViewInputController &&) = delete;

    void build_refresh_sprites();
    void tick_fx();
    void click_overview(i16 x, i16 y, i16 btn);
    void minimap_click(i16 x, i16 y, i16 btn);
    void minimap_refresh_2d();
    void draw_2d_views();
    void capture_rect(RectBuf *rect);
    void refresh_2d_views();
    void render_scene();
    void redraw_minimap();
    void redraw_mini_3d();
    void redraw_scene_raw();
    void render_mini_3d();
    void draw_battle(const BattleFrameSnapshot &snap);
    void battle_render_entities();
    void ent_draw_all();
    void ent_step_all();
    void ent_draw_sparkle();
    void update_party_ui(u8 party);
    void focus_party(u8 party, i16 force);
    void refresh_bottom_bar();
    void debug_draw_grids();
    void debug_petrify();
    void debug_add_gold(i16 step);
    void debug_spawn_all();
    void rebuild_screen(i16 play_sfx);
    void refresh_panels();
    void scroll_map(i16 dir, i16 fast);
    void toggle_view();
    void redraw_all();
    void refresh_hud();
    void init_nav_graph();
    void disable_nav_node(i16 node);
    void redraw_party_slider(i16 party);
    void debug_reveal_map();

    /* UI-only view/camera state moved out of HudState */
    u8  compass_dir  = 0U;
    u8  view_2d_pref = 0U;
    i16 saved_map_x  = 0;
    i16 saved_map_y  = 0;

private:
    UiController &ui_;
};

} // namespace stronghold
