#ifndef STRONG_UI_H
#define STRONG_UI_H

/*
 * HUD input, dialogs, menus, kingdom UI, unit cards, building menus,
 * high scores, advisor/help, title/demo & inspector prototypes.
 */

#include "types.h"
#include "plat_video.h"
#include "game_types.h"

/* Main input / viewport / party panel (src/hud_input.c) */
void ovr01_draw_party_btn(i16 party, u8 *fb);
void ovr01_set_priority(i16 level, u8 *fb);
i16  ovr01_mini_tri_x(i16 party);
i16  ovr01_mini_tri_y(i16 party);
void ovr01_calc_sparkle_pos(void);
u16  ovr01_x_to_pan(i16 x);
void ovr01_redraw_view(void);
void ovr01_tick_anim(void);
void ovr01_clear_sparkle(void);
void ovr01_step_build_queue(void);
void ovr01_step_anim_tick(void);
void ovr01_reset_idle_fx(void);
u16  ovr01_wait_debug_key(void);
i16  ovr01_poll_event(void);
void ovr01_update_party_slot(i16 party);
void ovr01_set_stance(i16 x, i16 y);
void ovr01_redraw_panel(void);
u8   ovr01_can_toggle_view(void);
void ovr01_clear_card_bg(void);
i16  ovr01_is_gold_pixel(u8 col);
void ovr01_handle_click(void);
u8   ovr01_check_input(void);

/* Dialog, text input, system menu & save/load UI (src/ui_dialog.c) */
u16   ovr16_poll_input(void);
void  ovr16_draw_dialog_sparkle(void);
u8    ovr16_hit_test_dialog(char **items, i16 count, i16 offset);
void  ovr16_clear_dialog(void);
void  ovr16_draw_input_line(void *bg, char *text, u16 *cursor_x, i16 row);
void  ovr16_draw_dialog_items(char **items, i16 count);
u8    ovr16_run_dialog_menu(char *title, char **items, i16 count, u8 init_sel);
char *ovr16_prompt_text(char *title, i16 row, char *initial_buf);
u8    ovr16_run_dialog_menu_1(char *title, char **items, i16 count);
void  ovr16_write_line(int fd, char *str);
char *ovr16_read_line(int fd);
i16   ovr16_load_save_list(char **list);
void  ovr16_write_save_list(char **list, u16 count);
void  ovr16_free_save_list(char **list, u16 count);
void  ovr16_change_msg_delay(void);
void  ovr16_clear_msg_bar(void);
void  ovr16_draw_cancel_bar(void);
void  ovr16_run_menu_dialog(void);
void  ovr16_new_world_dialog(void);
i16   ovr16_parse_digits(char *str);
i16   ovr16_prompt_num(char *title, i16 row);

/* Kingdom overview, character creation, lord sheet & census (src/ui_kingdom.c) */
void  ovr21_reset_kingdom_ui(void);
void  ovr21_enter_card_mode(void);
void  ovr21_clear_input_area(void);
u8    ovr21_roll_dice(i16 num, i16 sides);
void  ovr21_roll_lord_stats(void *reg);
char *ovr21_ordinal_suffix(u8 n);
u8    ovr21_capped_lord_lvl(void *reg);
u8    ovr21_lord_has_rank(void *reg);
char  ovr21_lord_rank_letter(void *reg);
char *ovr21_get_lord_title(void *reg);
u16   ovr21_get_popularity(void);
void  ovr21_draw_rjust(char *str, i16 right_x);
void  ovr21_draw_rjust_col(char *str, i16 right_x, u8 color);
void  ovr21_draw_lord_sheet(void *reg);
i16   ovr21_can_raise_stat(u8 stat_idx, void *reg);
i16   ovr21_adjust_stats_ui(void *reg);
i16   ovr21_pick_alignment_ui(void *reg);
i16   ovr21_pick_gender_ui(void *reg);
i8    ovr21_wisdom_save_mod(u8 stat_val);
void  ovr21_roll_lord_hp(void *reg);
u8    ovr21_class_to_unit_type(u8 cls);
void *ovr21_create_lord(void);
void  ovr21_click_lord_row(u8 reg_idx);
void  ovr21_overview(void);
u8    ovr21_find_player_region(void);
u8    ovr21_find_next_leader(u8 cur_reg);
void  ovr21_show_leader(u8 reg_idx);
char *ovr21_fmt_commas(char *buf, u32 val);
void  ovr21_count_units_band(char reg_idx, u8 min_lvl, u8 max_lvl, i16 *out_units, i16 *out_pop);
i16   ovr21_count_bldg_group(char reg_idx, u8 grp, i16 *l1, i16 *l2, i16 *l3, i16 *btot, i16 *bl1, i16 *bl2, i16 *bl3);
void  ovr21_show_property(u8 reg_idx);
void  ovr21_highlight_property(char reg_idx, i16 grp);
void  ovr21_show_census(u8 reg_idx);
void  ovr21_highlight_census(char reg_idx, i16 band, char *label);

/* Menu / Pause / Controls (src/ui_menu.c) */
void ovr28_step_time(i16 steps);
void ovr28_clear_menu_bar(void);
void ovr28_update_pause_btn(void);
void ovr28_toggle_view_btn(void);
void ovr28_draw_view_btn(void);
void ovr28_redraw_world(void);
void ovr28_toggle_pause(void);
void ovr28_draw_gold_box(u8 reg_idx);
void ovr28_flash_button(i16 x, i16 y, char *label);
void ovr28_draw_menu_sparkle(void);
u8   ovr28_hit_test_menu(char **items, i16 count);
u8   ovr28_run_menu(char **items, i16 count, char *prompt, u8 flags);
u8   ovr28_run_paged_menu(char **items, i16 count, char *prompt, u8 *page_ptr);
u8   ovr28_run_paged_menu_0(char **items, i16 count, char *prompt);

/* Unit info / character sheet card & interactive inspection (src/ui_unit_card.c) */
char  ovr33_rank_letter(void *ent);
u8    ovr33_capped_level(void *ent);
void  ovr33_draw_card_bg(void);
u8    ovr33_has_rank_letter(void *ent);
void  ovr33_draw_portrait(void *unit_def, u8 slot, u8 *pal_out);
char *ovr33_pick_csv_item(u8 idx, char *dst, char *csv);
char *ovr33_format_weapon(char *dst, u8 unit_id, i8 bonus, u8 weapon_idx, void *ent);
char *ovr33_format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus);
i8    ovr33_calc_ac(void *unit);
char *ovr33_fmt_xp(char *dst, i32 val);
void  ovr33_draw_unit_card(void *card, u8 *pal);
char *ovr33_format_ready_status(u8 ent_idx, char *dst);
void  ovr33_clear_region_ready(i8 reg_idx);
void  ovr33_toggle_ready(u8 ent_idx);
u8    ovr33_is_home(i16 unit_idx);
void  ovr33_set_home(u8 ent_idx);
void  ovr33_clear_home(u8 ent_idx);
u8    ovr33_next_entity(u8 ent_idx);
u8    ovr33_prev_entity(u8 ent_idx);
void  ovr33_split_entity(u8 ent_idx);
void  ovr33_open_card_view(i16 ent_idx);
void  ovr33_inspect_entity(u8 ent_idx);
u8    ovr33_click_entity(i16 x, i16 y);
void  ovr33_close_card(void);
void  ovr33_card_msg(char *msg);

/* Building type selector & category lookup (src/build_select.c) */
u8   ovr35_region_class(u8 reg_idx);
u8   ovr35_can_build_type(u8 bldg_id, u8 reg_idx);
void ovr35_sort_build_menu(i16 *ids, char **labels, i16 count, u8 reg_idx);
u8   ovr35_check_bldg_owner(u8 group_id, u8 reg_idx);
void ovr35_select_bldg_menu(u8 reg_idx);
u8   ovr35_group_first_bldg(u8 group_id);
u8   ovr35_group_rand_bldg(u8 group_id);

/* Building placement menus, region gold/funds, terrain queries & text fit (src/build_menu.c) */
u8    ovr45_elev_blocked(i16 x, i16 y);
u8    ovr45_get_tile_bldg(i16 x, i16 y);
u16   ovr45_get_tile_obj(i16 x, i16 y);
i16   ovr45_next_party_on_tile(i16 min_reg, i16 xm, i16 y, u16 *out_unit);
u8    ovr45_find_builder_party(i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg);
u8    ovr45_choose_build_party(i16 x, i16 y, u16 *unit_ptr);
u8    ovr45_tile_is_water_or_bridge(i16 x, i16 y);
u8    ovr45_tile_is_deep_water(i16 x, i16 y);
u8    ovr45_tile_has_any_water(i16 x, i16 y);
u8    ovr45_check_bridge_placement(u8 bldg_id, i16 x, i16 y);
u32   ovr45_get_region_fund(u8 reg_idx);
i16   ovr45_get_fund_pct(u8 reg_idx);
i32   ovr45_get_avail_gold(u8 reg_idx);
void  ovr45_spend_gold(u8 reg_idx, u32 amount);
u8    ovr45_is_clear_land(i16 x, i16 y);
u8    ovr45_next_outpost_rank(void);
u8    ovr45_arena_exists(u8 bldg_id);
void  ovr45_build_menu(i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi);
u8    ovr45_roll_excavate(i16 unit_idx);
void  ovr45_excavate_menu(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    ovr45_is_plural_people(i16 count);
void  ovr45_forest_menu(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    ovr45_find_bldg_origin(i16 *x_ptr);
u8    ovr45_tile_water_class(i16 x, i16 y);
u8    ovr45_scale_eighth(u8 a, u8 b);
u8    ovr45_click_viewport(i16 x, i16 y);
u8    ovr45_is_player_region(u8 reg_idx);
char *ovr45_income_label(i16 val);
char *ovr45_fit_text(char *dst, char *src, void *font, i16 max_w, i16 mode);
u8    ovr45_wall_water_blocked(u8 mode, i16 x, i16 y);

/* Great Achievements / High Scores (src/highscores.c) */
void ovr38_load_highscores(char **list);
void ovr38_save_highscores(char **list);
void ovr38_free_highscores(char **list);
void ovr38_leave_victory(void);
u8   ovr38_compare_score(u8 *a, u8 *b);
void ovr38_enter_victory(void);

/* Citizen / neighborhood advisor speech & in-game help viewer (src/advisor_help.c) */
char *ovr39_load_help_text(u8 idx);
char *ovr39_lord_title(void);
u16   ovr39_find_tile_bldg(i16 x, i16 y);
void  ovr39_draw_banner_crest(u8 reg_idx);
void  ovr50_print_help(char *text);
void  ovr50_show_page(u8 page);
void  ovr50_help_menu(void);

/* Title screen / Demo / Intro showcase (src/title_demo.c) */
u8   ovr42_wait_abort(u32 ticks);
u8   ovr42_demo_wait(u8 ticks);
void ovr42_end_demo(char mode, u8 *pal);
void ovr42_reset_demo_units(void);
void ovr42_show_unit_card(u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level);
void ovr42_populate_demo_city(u8 reg_idx);
void ovr42_grow_demo_city(void);
void ovr42_remap_intro_pal(u8 *pal);
void ovr42_draw_subtitle(char *text, u8 line);
void ovr42_draw_subtitle_alt(char *text, u8 line);
u8   ovr42_title_screen(void);
void ovr42_position_demo_entities(void);

/* Inspector tabs (F5..F8) & building inspection (src/ui_inspector.c) */
void ovr47_debug_info(void);
void ovr47_open_tab(i16 tab);
i16  ovr47_arena_bonus_pct(void);
void ovr47_inspect_bldg(u8 slot, u8 *dirty_ptr, i16 unit_idx, i16 map_x, i16 map_y, u8 multi);
void ovr47_loot_stronghold(u8 fallen_reg, i16 unit_idx);
u8   ovr47_bldg_needs_guard(i16 tile_idx);

#endif /* STRONG_UI_H */
