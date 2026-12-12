#pragma once

/*
 * Layer 3 (src/ui/) temporary Part B prototypes (remaining until Task 6).
 * All Part A classes and all render forwarding shims have been removed.
 *
 * Never included by src/core/ or src/render/.
 */

#include <memory>

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "game_app.hpp"

namespace stronghold {

/* Interactive 2D region unit command mode (src/ui/cmd_controller.cpp) */
u8   cmd_handle_region_key(GameApp &app, i16 *x, i16 *y, u8 *action);
void cmd_command_region(GameApp &app, u8 party);

/* Interactive HUD/view orchestration, map scroll/click, cursor-safe redraws & debug (src/ui/combat_hud_input.cpp) */
void build_refresh_sprites(GameApp &app);
void render2d_tick_fx(GameApp &app);
void render2d_click_overview(GameApp &app, i16 x, i16 y, i16 btn);
void minimap_click(GameApp &app, i16 x, i16 y, i16 btn);
void minimap_refresh_2d(GameApp &app);
void render3d_draw_2d_views(GameApp &app);
void render3d_capture_rect(GameApp &app, RectBuf *rect);
void render3d_refresh_2d_views(GameApp &app);
void render3d_render_scene(GameApp &app);
void render3d_redraw_minimap(GameApp &app);
void render3d_redraw_mini_3d(GameApp &app);
void render3d_redraw_scene_raw(GameApp &app);
void render3d_render_mini_3d(GameApp &app);
void entity_renderer_draw_battle(GameApp &app, const BattleFrameSnapshot &snap);
void battle_render_entities(GameApp &app);
void ent_draw_all(GameApp &app);
void ent_step_all(GameApp &app);
void ent_draw_sparkle(GameApp &app);
void view_update_party_ui(GameApp &app, u8 party);
void orders_focus_party(GameApp &app, u8 party, i16 force);
void sim_refresh_bottom_bar(GameApp &app);
void combat_debug_draw_grids(GameApp &app);
void combat_debug_petrify(GameApp &app);
void combat_debug_add_gold(GameApp &app, i16 mult);
void combat_debug_spawn_all(GameApp &app);
void view_rebuild_screen(GameApp &app, i16 flag);
void view_refresh_panels(GameApp &app);
void view_scroll_map(GameApp &app, i16 dir, i16 fast);
void view_toggle(GameApp &app);
void view_redraw_all(GameApp &app);
void view_refresh_hud(GameApp &app);
void view_init_nav_graph(GameApp &app);
void view_disable_nav_node(GameApp &app, i16 node);
void view_redraw_party_slider(GameApp &app, i16 party);
void view_debug_reveal_map(GameApp &app);

/* Main input / viewport / party panel & nav prompt bar (src/ui/hud_input.cpp) */
void packer_dump_lru_lists(GameApp &app);
void stronghold_update_nav_nodes(GameApp &app);
void hud_draw_party_btn(GameApp &app, i16 party, u8 *fb);
void hud_set_priority(GameApp &app, i16 level, u8 *fb);
i16  hud_mini_tri_x(GameApp &app, i16 party);
i16  hud_mini_tri_y(GameApp &app, i16 party);
void hud_calc_sparkle_pos(GameApp &app);
u16  hud_x_to_pan(i16 x);
void hud_redraw_view(GameApp &app);
void hud_tick_anim(GameApp &app);
void hud_clear_sparkle(GameApp &app);
void hud_step_build_queue(GameApp &app);
void hud_step_anim_tick(GameApp &app);
void hud_reset_idle_fx(GameApp &app);
u16  input_wait_debug_key(GameApp &app);
i16  input_poll_event(GameApp &app);
void hud_update_party_slot(GameApp &app, i16 party);
void hud_set_stance(GameApp &app, i16 x, i16 y);
void hud_redraw_panel(GameApp &app);
void hud_clear_card_bg(GameApp &app);
i16  hud_is_gold_pixel(u8 col);
void input_handle_click(GameApp &app);
u8   input_check(GameApp &app);

/* Kingdom overview, character creation, lord sheet & census (src/ui/ui_kingdom.cpp) */
void  kingdom_enter_card_mode(GameApp &app);
void  kingdom_clear_input_area(GameApp &app);
const char *kingdom_ordinal_suffix(u8 n);
u8    lord_capped_level(void *reg);
u8    lord_has_rank(void *reg);
char  lord_rank_letter(void *reg);
const char *lord_get_title(void *reg);
void  kingdom_draw_rjust(GameApp &app, const char *str, i16 right_x);
void  kingdom_draw_rjust_col(GameApp &app, const char *str, i16 right_x, u8 color);
void  lord_draw_sheet(GameApp &app, void *reg);
i16   lord_can_raise_stat(u8 stat_idx, void *reg);
i16   lord_adjust_stats_ui(GameApp &app, void *reg);
i16   lord_pick_alignment_ui(GameApp &app, void *reg);
i16   lord_pick_gender_ui(GameApp &app, void *reg);
void  lord_roll_hp(GameApp &app, void *reg);
u8    lord_class_to_unit_type(u8 cls);
std::unique_ptr<Region> lord_create(GameApp &app);
void  kingdom_click_lord_row(GameApp &app, u8 reg_idx);
void  kingdom_overview(GameApp &app);
u8    kingdom_find_next_leader(GameApp &app, u8 cur_reg);
void  kingdom_show_leader(GameApp &app, u8 reg_idx);
char *kingdom_fmt_commas(char *buf, u32 val);
void  kingdom_count_units_band(GameApp &app, char reg_idx, u8 min_lvl, u8 max_lvl, i16 *out_units, i16 *out_pop);
i16   kingdom_count_bldg_group(GameApp &app, char reg_idx, u8 grp, i16 *l1, i16 *l2, i16 *l3, i16 *btot, i16 *bl1, i16 *bl2, i16 *bl3);
void  kingdom_show_property(GameApp &app, u8 reg_idx);
void  kingdom_highlight_property(GameApp &app, char reg_idx, i16 grp);
void  kingdom_show_census(GameApp &app, u8 reg_idx);
void  kingdom_highlight_census(GameApp &app, char reg_idx, i16 band, const char *label);

/* Menu / Pause / Controls (src/ui/ui_menu.cpp) */
void menu_step_time(GameApp &app, i16 steps);
void menu_clear_bar(GameApp &app);
void menu_update_pause_btn(GameApp &app);
void menu_toggle_view_btn(GameApp &app);
void menu_draw_view_btn(GameApp &app);
void menu_redraw_world(GameApp &app);
void menu_toggle_pause(GameApp &app);
void menu_draw_gold_box(GameApp &app, u8 reg_idx);
void menu_flash_button(GameApp &app, i16 x, i16 y, const char *label);
void menu_draw_sparkle(GameApp &app);
u8   menu_hit_test(GameApp &app, const char *const *items, i16 count);
u8   menu_run(GameApp &app, const char *const *items, i16 count, const char *prompt, u8 flags);
u8   menu_run_paged(GameApp &app, const char *const *items, i16 count, const char *prompt, u8 *page_ptr);
u8   menu_run_paged_0(GameApp &app, const char *const *items, i16 count, const char *prompt);

/* Building type selector & category lookup (src/ui/build_select.cpp) */
u8   build_select_can_build_type(GameApp &app, u8 bldg_id, u8 reg_idx);
void build_select_sort_menu(GameApp &app, i16 *ids, char **labels, i16 count, u8 reg_idx);
u8   build_select_check_bldg_owner(GameApp &app, u8 group_id, u8 reg_idx);
void build_select_run_menu(GameApp &app, u8 reg_idx);

/* Building placement menus, region gold/funds, terrain queries & text fit (src/ui/build_menu.cpp) */
u8    build_menu_elev_blocked(GameApp &app, i16 x, i16 y);
i16   build_menu_next_party_on_tile(GameApp &app, i16 min_reg, i16 xm, i16 y, u16 *out_unit);
u8    build_menu_find_builder_party(GameApp &app, i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg);
u8    build_menu_choose_party(GameApp &app, i16 x, i16 y, u16 *unit_ptr);
u8    build_menu_tile_is_water_or_bridge(GameApp &app, i16 x, i16 y);
u8    build_menu_tile_is_deep_water(GameApp &app, i16 x, i16 y);
u8    build_menu_tile_has_any_water(GameApp &app, i16 x, i16 y);
u8    build_menu_check_bridge_placement(GameApp &app, u8 bldg_id, i16 x, i16 y);
u32   build_menu_get_region_fund(GameApp &app, u8 reg_idx);
i16   build_menu_get_fund_pct(GameApp &app, u8 reg_idx);
i32   build_menu_get_avail_gold(GameApp &app, u8 reg_idx);
void  build_menu_spend_gold(GameApp &app, u8 reg_idx, u32 amount);
u8    build_menu_next_outpost_rank(GameApp &app);
u8    build_menu_arena_exists(GameApp &app, u8 bldg_id);
void  build_menu_open(GameApp &app, i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi);
u8    build_menu_roll_excavate(GameApp &app, i16 unit_idx);
void  build_menu_excavate(GameApp &app, u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    build_menu_is_plural_people(i16 count);
void  build_menu_forest(GameApp &app, u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    build_menu_find_bldg_origin(GameApp &app, i16 *x_ptr);
u8    build_menu_tile_water_class(GameApp &app, i16 x, i16 y);
u8    build_menu_scale_eighth(u8 a, u8 b);
u8    build_menu_click_viewport(GameApp &app, i16 x, i16 y);
u8    build_menu_is_player_region(GameApp &app, u8 reg_idx);
const char *build_menu_income_label(i16 val);
const char *build_menu_fit_text(char *dst, const char *src, void *font, i16 max_w, i16 mode);
u8    build_menu_wall_water_blocked(GameApp &app, u8 mode, i16 x, i16 y);

/* Title screen / Demo / Intro showcase (src/ui/title_demo.cpp) */
u8   demo_wait_abort(GameApp &app, u32 ticks);
u8   demo_wait_ticks(GameApp &app, u8 ticks);
void demo_end(GameApp &app, char mode, u8 *pal);
void demo_reset_units(GameApp &app);
void demo_show_unit_card(GameApp &app, u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level);
void demo_populate_city(GameApp &app, u8 reg_idx);
void demo_grow_city(GameApp &app);
void intro_remap_palette(GameApp &app, u8 *pal);
void intro_draw_subtitle(GameApp &app, const char *text, u8 line);
void intro_draw_subtitle_alt(GameApp &app, const char *text, u8 line);
u8   title_run_screen(GameApp &app);
void demo_position_entities(GameApp &app);

} // namespace stronghold
