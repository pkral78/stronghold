#pragma once

/*
 * HUD input, dialogs, menus, kingdom UI, unit cards, building menus,
 * high scores, advisor/help, title/demo & inspector prototypes.
 */

#include <memory>

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"

namespace stronghold {

/* Main input / viewport / party panel (src/hud_input.c) */
void hud_draw_party_btn(i16 party, u8 *fb);
void hud_set_priority(i16 level, u8 *fb);
i16  hud_mini_tri_x(i16 party);
i16  hud_mini_tri_y(i16 party);
void hud_calc_sparkle_pos(void);
u16  hud_x_to_pan(i16 x);
void hud_redraw_view(void);
void hud_tick_anim(void);
void hud_clear_sparkle(void);
void hud_step_build_queue(void);
void hud_step_anim_tick(void);
void hud_reset_idle_fx(void);
u16  input_wait_debug_key(void);
i16  input_poll_event(void);
void hud_update_party_slot(i16 party);
void hud_set_stance(i16 x, i16 y);
void hud_redraw_panel(void);
u8   hud_can_toggle_view(void);
void hud_clear_card_bg(void);
i16  hud_is_gold_pixel(u8 col);
void input_handle_click(void);
u8   input_check(void);

/* Dialog, text input, system menu & save/load UI (src/ui_dialog.cpp) */
u16   dialog_poll_input(void);
void  dialog_draw_sparkle(void);
u8    dialog_hit_test(const char *const *items, i16 count, i16 offset);
void  dialog_clear(void);
void  dialog_draw_input_line(void *bg, const char *text, u16 *cursor_x, i16 row);
void  dialog_draw_items(const char *const *items, i16 count);
u8    dialog_run_menu(const char *title, const char *const *items, i16 count, u8 init_sel);
char *dialog_prompt_text(const char *title, i16 row, char *initial_buf);
u8    dialog_run_menu_1(const char *title, const char *const *items, i16 count);
void  dialog_write_line(int fd, const char *str);
char *dialog_read_line(int fd);
i16   dialog_load_save_list(char **list);
void  dialog_write_save_list(const char *const *list, u16 count);
void  dialog_free_save_list(char **list, u16 count);
void  dialog_change_msg_delay(void);
void  ui_clear_msg_bar(void);
void  ui_draw_cancel_bar(void);
void  dialog_run_system_menu(void);
void  dialog_new_world(void);
i16   dialog_parse_digits(const char *str);
i16   dialog_prompt_num(const char *title, i16 row);

/* Kingdom overview, character creation, lord sheet & census (src/ui_kingdom.c) */
void  kingdom_reset_ui(void);
void  kingdom_enter_card_mode(void);
void  kingdom_clear_input_area(void);
u8    lord_roll_dice(i16 num, i16 sides);
void  lord_roll_stats(void *reg);
const char *kingdom_ordinal_suffix(u8 n);
u8    lord_capped_level(void *reg);
u8    lord_has_rank(void *reg);
char  lord_rank_letter(void *reg);
const char *lord_get_title(void *reg);
u16   kingdom_get_popularity(void);
void  kingdom_draw_rjust(const char *str, i16 right_x);
void  kingdom_draw_rjust_col(const char *str, i16 right_x, u8 color);
void  lord_draw_sheet(void *reg);
i16   lord_can_raise_stat(u8 stat_idx, void *reg);
i16   lord_adjust_stats_ui(void *reg);
i16   lord_pick_alignment_ui(void *reg);
i16   lord_pick_gender_ui(void *reg);
i8    lord_wisdom_save_mod(u8 stat_val);
void  lord_roll_hp(void *reg);
u8    lord_class_to_unit_type(u8 cls);
std::unique_ptr<Region> lord_create(void);
void  kingdom_click_lord_row(u8 reg_idx);
void  kingdom_overview(void);
u8    kingdom_find_player_region(void);
u8    kingdom_find_next_leader(u8 cur_reg);
void  kingdom_show_leader(u8 reg_idx);
char *kingdom_fmt_commas(char *buf, u32 val);
void  kingdom_count_units_band(char reg_idx, u8 min_lvl, u8 max_lvl, i16 *out_units, i16 *out_pop);
i16   kingdom_count_bldg_group(char reg_idx, u8 grp, i16 *l1, i16 *l2, i16 *l3, i16 *btot, i16 *bl1, i16 *bl2, i16 *bl3);
void  kingdom_show_property(u8 reg_idx);
void  kingdom_highlight_property(char reg_idx, i16 grp);
void  kingdom_show_census(u8 reg_idx);
void  kingdom_highlight_census(char reg_idx, i16 band, const char *label);

/* Menu / Pause / Controls (src/ui_menu.cpp) */
void menu_step_time(i16 steps);
void menu_clear_bar(void);
void menu_update_pause_btn(void);
void menu_toggle_view_btn(void);
void menu_draw_view_btn(void);
void menu_redraw_world(void);
void menu_toggle_pause(void);
void menu_draw_gold_box(u8 reg_idx);
void menu_flash_button(i16 x, i16 y, const char *label);
void menu_draw_sparkle(void);
u8   menu_hit_test(const char *const *items, i16 count);
u8   menu_run(const char *const *items, i16 count, const char *prompt, u8 flags);
u8   menu_run_paged(const char *const *items, i16 count, const char *prompt, u8 *page_ptr);
u8   menu_run_paged_0(const char *const *items, i16 count, const char *prompt);

/* Unit info / character sheet card & interactive inspection (src/ui_unit_card.c) */
char  unit_card_rank_letter(void *ent);
u8    unit_card_capped_level(void *ent);
void  unit_card_draw_bg(void);
u8    unit_card_has_rank_letter(void *ent);
void  unit_card_draw_portrait(const void *unit_def, u8 slot, u8 *pal_out);
char *unit_card_pick_csv_item(u8 idx, char *dst, const char *csv);
char *unit_card_format_weapon(char *dst, u8 unit_id, i8 bonus, u8 weapon_idx, void *ent);
char *unit_card_format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus);
i8    unit_card_calc_ac(void *unit);
char *unit_card_fmt_xp(char *dst, i32 val);
void  unit_card_draw(void *card, u8 *pal);
char *unit_card_format_ready_status(u8 ent_idx, char *dst);
void  unit_card_clear_region_ready(i8 reg_idx);
void  unit_card_toggle_ready(u8 ent_idx);
u8    unit_card_is_home(i16 unit_idx);
void  unit_card_set_home(u8 ent_idx);
void  unit_card_clear_home(u8 ent_idx);
u8    unit_card_next_entity(u8 ent_idx);
u8    unit_card_prev_entity(u8 ent_idx);
void  unit_card_split_entity(u8 ent_idx);
void  unit_card_open(i16 ent_idx);
void  unit_card_inspect_entity(u8 ent_idx);
u8    unit_card_click_entity(i16 x, i16 y);
void  unit_card_close(void);
void  unit_card_msg(const char *msg);

/* Building type selector & category lookup (src/build_select.c) */
u8   build_select_region_class(u8 reg_idx);
u8   build_select_can_build_type(u8 bldg_id, u8 reg_idx);
void build_select_sort_menu(i16 *ids, char **labels, i16 count, u8 reg_idx);
u8   build_select_check_bldg_owner(u8 group_id, u8 reg_idx);
void build_select_run_menu(u8 reg_idx);
u8   build_select_group_first_bldg(u8 group_id);
u8   build_select_group_rand_bldg(u8 group_id);

/* Building placement menus, region gold/funds, terrain queries & text fit (src/build_menu.c) */
u8    build_menu_elev_blocked(i16 x, i16 y);
u8    build_menu_get_tile_bldg(i16 x, i16 y);
u16   build_menu_get_tile_obj(i16 x, i16 y);
i16   build_menu_next_party_on_tile(i16 min_reg, i16 xm, i16 y, u16 *out_unit);
u8    build_menu_find_builder_party(i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg);
u8    build_menu_choose_party(i16 x, i16 y, u16 *unit_ptr);
u8    build_menu_tile_is_water_or_bridge(i16 x, i16 y);
u8    build_menu_tile_is_deep_water(i16 x, i16 y);
u8    build_menu_tile_has_any_water(i16 x, i16 y);
u8    build_menu_check_bridge_placement(u8 bldg_id, i16 x, i16 y);
u32   build_menu_get_region_fund(u8 reg_idx);
i16   build_menu_get_fund_pct(u8 reg_idx);
i32   build_menu_get_avail_gold(u8 reg_idx);
void  build_menu_spend_gold(u8 reg_idx, u32 amount);
u8    build_menu_is_clear_land(i16 x, i16 y);
u8    build_menu_next_outpost_rank(void);
u8    build_menu_arena_exists(u8 bldg_id);
void  build_menu_open(i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi);
u8    build_menu_roll_excavate(i16 unit_idx);
void  build_menu_excavate(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    build_menu_is_plural_people(i16 count);
void  build_menu_forest(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    build_menu_find_bldg_origin(i16 *x_ptr);
u8    build_menu_tile_water_class(i16 x, i16 y);
u8    build_menu_scale_eighth(u8 a, u8 b);
u8    build_menu_click_viewport(i16 x, i16 y);
u8    build_menu_is_player_region(u8 reg_idx);
const char *build_menu_income_label(i16 val);
const char *build_menu_fit_text(char *dst, const char *src, void *font, i16 max_w, i16 mode);
u8    build_menu_wall_water_blocked(u8 mode, i16 x, i16 y);

/* Great Achievements / High Scores (src/highscores.c) */
void highscores_load(char **list);
void highscores_save(char **list);
void highscores_free(char **list);
void highscores_show(void);
u8   highscores_compare(u8 *a, u8 *b);
void highscores_record(void);

/* Citizen / neighborhood advisor speech & in-game help viewer (src/advisor_help.c) */
char *advisor_load_text(u8 idx);
const char *advisor_lord_title(void);
u16   advisor_find_tile_bldg(i16 x, i16 y);
void  advisor_speak_neighborhood(u8 reg_idx);
void  help_print_text(const char *text);
void  help_show_page(u8 page);
void  help_run_menu(void);

/* Title screen / Demo / Intro showcase (src/title_demo.c) */
u8   demo_wait_abort(u32 ticks);
u8   demo_wait_ticks(u8 ticks);
void demo_end(char mode, u8 *pal);
void demo_reset_units(void);
void demo_show_unit_card(u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level);
void demo_populate_city(u8 reg_idx);
void demo_grow_city(void);
void intro_remap_palette(u8 *pal);
void intro_draw_subtitle(const char *text, u8 line);
void intro_draw_subtitle_alt(const char *text, u8 line);
u8   title_run_screen(void);
void demo_position_entities(void);

/* Inspector tabs (F5..F8) & building inspection (src/ui_inspector.c) */
void inspector_debug_expand_all(void);
void inspector_open_tab(i16 tab);
i16  inspector_arena_bonus_pct(void);
void inspector_inspect_bldg(u8 slot, u8 *dirty_ptr, i16 unit_idx, i16 map_x, i16 map_y, u8 multi);
void inspector_loot_stronghold(u8 fallen_reg, i16 unit_idx);
u8   inspector_bldg_needs_guard(i16 tile_idx);


} // namespace stronghold
