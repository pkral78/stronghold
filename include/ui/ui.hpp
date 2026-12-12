#pragma once

/*
 * Layer 3 (src/ui/) prototypes: application boot/config, interactive message/
 * cutscene/FLI playback, HUD/view orchestration, dialogs, menus, kingdom UI,
 * unit cards, building menus, high scores, advisor/help, title/demo, inspector,
 * and inline GameApp& forwarding shims to pure src/render/ APIs.
 *
 * Never included by src/core/ or src/render/.
 */

#include <memory>

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "core/sim.hpp"
#include "gfx.hpp"
#include "game_app.hpp"

namespace stronghold {

/* App boot, config, directories, manual check, asset bootstrap & demo save (src/ui/app_boot.cpp) */
char *app_replace_fname(GameApp &app, char *path, const char *fname);
char *app_strip_slash(char *path);
char *app_add_slash(char *path);
void  app_cleanup(char *path);
void  app_setup_dirs(GameApp &app);
void  app_enable_mouse(GameApp &app);
void  app_load_config(GameApp &app);
void  app_init(GameApp &app);
void  world_alloc(GameApp &app);
void  world_free_temp_buffers(GameApp &app);
void  app_check_manual(GameApp &app);
u8    save_load_demo_world(GameApp &app);
void  assets_init_gfx(GameApp &app);

/* Setup / config (src/ui/config.cpp) */
int  cfg_file_create(GameApp &app, const char *path);
int  cfg_file_open(GameApp &app, const char *path);
u8   cfg_file_exists(GameApp &app, const char *path);
u8   cfg_write(GameApp &app, char dig_ch, char midi_ch, char irq_ch);
char cfg_read_char(GameApp &app, int fd);
u8   cfg_valid_path_char(char *buf, char ch);
void cfg_read_path_line(GameApp &app, char *buf);
u8   cfg_find_or_prompt(GameApp &app);
void cfg_detect_env(GameApp &app);
void cfg_check_memory(void);

/* Interactive wait loops & message banners (src/ui/msg_wait.cpp) */
u8   wait_ticks(GameApp &app, u32 ticks);
u8   wait_sound(GameApp &app, u8 fallback_ticks);
void msg_show(GameApp &app, const char *msg, u8 *fb);
void msg_show_delayed(GameApp &app, const char *msg, u8 *fb);
void msg_show_vga(GameApp &app, const char *msg);
void msg_reset_timer(GameApp &app);
void msg_show_modal(GameApp &app, const char *msg, u8 *fb);

/* Interactive palette fades & parallax cutscene/promotion player (src/ui/cutscene_player.cpp) */
void cutscene_draw_banner_line(GameApp &app, const char *text, const char *short_text, u8 line, u8 color);
void fade_out_palette(GameApp &app, u8 *pal);
void fade_in_palette(GameApp &app, u8 *pal);
u8  *cutscene_load_scene_pal(GameApp &app, u8 scene);
void fade_game_palette(GameApp &app, i16 dir);
void cutscene_draw_parallax(GameApp &app, u8 scene, i16 scroll_x, RectBuf *rect);
void cutscene_flush_input(GameApp &app);
u8   cutscene_show_promotion(GameApp &app, i16 scene, const char *lord_name, const char *title, u8 mode);

/* Interactive FLI video player (src/ui/fli_player.cpp) */
void video_fli_decode_frame(GameApp &app, void *frame_hdr, u8 *chunk_ptr, u8 *pal_out);
void video_fli_read_frame(GameApp &app, u8 *pal_out, i16 file_id, u8 *buf);
u8   video_fli_play_stream(GameApp &app, i16 file_id, u8 *pal_out, u8 delay_ticks);
u8   video_fli_play(GameApp &app, DatEntry *entry, u8 *pal, i16 delay_ticks);
u8   video_fli_play_intro(GameApp &app, i16 res_id, u8 *pal);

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

/* Dialog, text input, system menu & save/load UI (src/ui/ui_dialog.cpp) */
u16   dialog_poll_input(GameApp &app);
void  dialog_draw_sparkle(GameApp &app);
u8    dialog_hit_test(GameApp &app, const char *const *items, i16 count, i16 offset);
void  dialog_clear(GameApp &app);
void  dialog_draw_input_line(GameApp &app, void *bg, const char *text, u16 *cursor_x, i16 row);
void  dialog_draw_items(GameApp &app, const char *const *items, i16 count);
u8    dialog_run_menu(GameApp &app, const char *title, const char *const *items, i16 count, u8 init_sel);
char *dialog_prompt_text(GameApp &app, const char *title, i16 row, char *initial_buf);
u8    dialog_run_menu_1(GameApp &app, const char *title, const char *const *items, i16 count);
void  dialog_write_line(GameApp &app, int fd, const char *str);
char *dialog_read_line(GameApp &app, int fd);
i16   dialog_load_save_list(GameApp &app, char **list);
void  dialog_write_save_list(GameApp &app, const char *const *list, u16 count);
void  dialog_free_save_list(GameApp &app, char **list, u16 count);
void  dialog_change_msg_delay(GameApp &app);
void  ui_clear_msg_bar(GameApp &app);
void  ui_draw_cancel_bar(GameApp &app);
void  dialog_run_system_menu(GameApp &app);
void  dialog_new_world(GameApp &app);
i16   dialog_parse_digits(const char *str);
i16   dialog_prompt_num(GameApp &app, const char *title, i16 row);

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

/* Unit info / character sheet card & interactive inspection (src/ui/ui_unit_card.cpp) */
char  unit_card_rank_letter(void *ent);
u8    unit_card_capped_level(void *ent);
void  unit_card_draw_bg(GameApp &app);
u8    unit_card_has_rank_letter(void *ent);
void  unit_card_draw_portrait(GameApp &app, const void *unit_def, u8 slot, u8 *pal_out);
char *unit_card_pick_csv_item(u8 idx, char *dst, const char *csv);
char *unit_card_format_weapon(char *dst, u8 unit_id, i8 bonus, u8 weapon_idx, void *ent);
char *unit_card_format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus);
i8    unit_card_calc_ac(GameApp &app, void *unit);
char *unit_card_fmt_xp(char *dst, i32 val);
void  unit_card_draw(GameApp &app, void *card, u8 *pal);
char *unit_card_format_ready_status(GameApp &app, u8 ent_idx, char *dst);
void  unit_card_clear_region_ready(GameApp &app, i8 reg_idx);
void  unit_card_toggle_ready(GameApp &app, u8 ent_idx);
u8    unit_card_is_home(GameApp &app, i16 unit_idx);
void  unit_card_set_home(GameApp &app, u8 ent_idx);
void  unit_card_clear_home(GameApp &app, u8 ent_idx);
u8    unit_card_next_entity(GameApp &app, u8 ent_idx);
u8    unit_card_prev_entity(GameApp &app, u8 ent_idx);
void  unit_card_split_entity(GameApp &app, u8 ent_idx);
void  unit_card_open(GameApp &app, i16 ent_idx);
void  unit_card_inspect_entity(GameApp &app, u8 ent_idx);
u8    unit_card_click_entity(GameApp &app, i16 x, i16 y);
void  unit_card_close(GameApp &app);
void  unit_card_msg(GameApp &app, const char *msg);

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

/* Great Achievements / High Scores (src/ui/highscores.cpp) */
void highscores_load(GameApp &app, char **list);
void highscores_save(GameApp &app, char **list);
void highscores_free(GameApp &app, char **list);
void highscores_show(GameApp &app);
u8   highscores_compare(GameApp &app, u8 *a, u8 *b);
void highscores_record(GameApp &app);

/* Citizen / neighborhood advisor speech & in-game help viewer (src/ui/advisor_help.cpp) */
char *advisor_load_text(GameApp &app, u8 idx);
const char *advisor_lord_title(GameApp &app);
u16   advisor_find_tile_bldg(GameApp &app, i16 x, i16 y);
void  advisor_speak_neighborhood(GameApp &app, u8 reg_idx);
void  help_print_text(GameApp &app, const char *text);
void  help_show_page(GameApp &app, u8 page);
void  help_run_menu(GameApp &app);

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

/* Inspector tabs (F5..F8) & building inspection (src/ui/ui_inspector.cpp) */
void inspector_debug_expand_all(GameApp &app);
void inspector_open_tab(GameApp &app, i16 tab);
i16  inspector_arena_bonus_pct(GameApp &app);
void inspector_inspect_bldg(GameApp &app, u8 slot, u8 *dirty_ptr, i16 unit_idx, i16 map_x, i16 map_y, u8 multi);
void inspector_loot_stronghold(GameApp &app, u8 fallen_reg, i16 unit_idx);
u8   inspector_bldg_needs_guard(GameApp &app, i16 tile_idx);

/* --- Layer 3 inline forwarding shims to pure src/render/ APIs --- */

inline u8 *font_parse(GameApp &app, u8 *lbm_pixels)
{
    return font_parse(app.assets, lbm_pixels);
}
inline u8 *font_load(GameApp &app, i16 res_id)
{
    return font_load(app.assets, res_id, app.engine.config().debug_flag);
}
inline void font_draw_char(GameApp &app, char ch, u8 *font, u8 color)
{
    font_draw_char(app.assets, app.hud, ch, font, color);
}
inline u16 font_draw_line(GameApp &app, const char *text, void *font, i16 max_x, u8 color)
{
    return font_draw_line(app.assets, app.hud, text, font, max_x, color);
}
inline u16 font_draw_clipped(GameApp &app, const char *text, void *font, i16 max_x, u8 color)
{
    return font_draw_clipped(app.assets, app.hud, text, font, max_x, color);
}

inline LbmImage *lbm_load(GameApp &app, i16 res_id, i16 a, i16 b)
{
    return lbm_load(app.assets, res_id, a, b, app.engine.config().debug_flag);
}

inline u8 *sprite_compress_rect(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len)
{
    return sprite_compress_rect(app.assets, src, x1, y1, x2, y2, hdr_len);
}
inline u8 *sprite_capture_rle(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2)
{
    return sprite_capture_rle(app.assets, src, x1, y1, x2, y2);
}
inline u8 *sprite_capture_anchored(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay)
{
    return sprite_capture_anchored(app.assets, src, x1, y1, x2, y2, ax, ay);
}
inline void sprite_blit_rle(GameApp &app, void *sprite, u16 dst_off, u8 *dst_fb)
{
    sprite_blit_rle(app.assets, sprite, dst_off, dst_fb);
}
inline void sprite_blit_rle_dir(GameApp &app, void *sprite, u16 dst_off, u8 *dst_fb, char flip)
{
    sprite_blit_rle_dir(app.assets, sprite, dst_off, dst_fb, flip);
}
inline void sprite_blit_clipped(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, char flip)
{
    sprite_blit_clipped(app.assets, sprite, x, y, clip, flip);
}
inline void sprite_blit_opaque(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip)
{
    sprite_blit_opaque(app.assets, sprite, x, y, clip);
}
inline void sprite_blit_scaled(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    sprite_blit_scaled(app.assets, sprite, x, y, clip, scale, flip);
}
inline void sprite_dissolve_row(GameApp &app, u8 *row, i16 count, u8 color, u8 thresh)
{
    sprite_dissolve_row(app.renderer.visual_rng(), row, count, color, thresh);
}
inline void sprite_remap_row(GameApp &app, u8 *row, i16 count)
{
    sprite_remap_row(app.hud, row, count);
}
inline void sprite_blit_tinted(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip,
                               u8 scale, char flip, u8 color, u8 thresh, u8 seed)
{
    sprite_blit_tinted(app.assets, app.hud, sprite, x, y, clip, scale, flip, color, thresh, seed);
}
inline void sprite_blit(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    sprite_blit(app.assets, sprite, x, y, clip, scale, flip);
}
inline void sprite_init_noise(GameApp &app)
{
    app.renderer.init_noise();
}

inline void app_draw_backdrop(GameApp &app)
{
    app.renderer.hud_renderer().draw_backdrop();
}
inline void world_build_proj_tables(GameApp &app)
{
    app.renderer.build_proj_tables();
}
inline void world_build_remap_lut(GameApp &app)
{
    app.renderer.build_remap_lut();
}
inline DatEntry *season_unpack_palette(GameApp &app, void *src, u8 *pal_out)
{
    return app.renderer.unpack_season_palette(src, pal_out);
}
inline void stronghold_draw_action_btn(GameApp &app)
{
    app.renderer.hud_renderer().draw_action_btn();
}
inline void stronghold_draw_msg_frame(GameApp &app)
{
    app.renderer.hud_renderer().draw_msg_frame();
}
inline void render3d_copy_rect(GameApp &app, RectBuf *rect)
{
    app.renderer.terrain().copy_rect(rect);
}
inline void render2d_step_sun_anim(GameApp &app)
{
    app.renderer.map2d().step_sun_anim(app.plat.input.ticks());
}
inline void minimap_draw_2d(GameApp &app)
{
    app.renderer.map2d().draw_minimap();
}
inline void render2d_draw_overview_map(GameApp &app)
{
    app.renderer.map2d().draw_overview_map();
}
inline u16 ent_get_terrain_y(GameApp &app, i16 x)
{
    return app.renderer.entities().terrain_y(x);
}
inline void assets_unload_entry(GameApp &app, DatEntry *entry)
{
    assets_unload_entry(app.assets, entry);
}
inline void manifest_init_dat(GameApp &app, char pack_mode)
{
    manifest_init_dat(app.assets, app.hud, pack_mode, app.engine.config().debug_flag);
}

} // namespace stronghold
