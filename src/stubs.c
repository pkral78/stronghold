/*
 * STUBS: Temporary link-time placeholders for overlays not yet reconstructed.
 * Entries are deleted as each overlay is reconstructed until this file is empty.
 */
#include <stdio.h>
#include "strong.h"

/* OVR_01 */
void far ovr01_tick_anim(void) {}
byte far ovr01_check_input(void) { return 0; }
void far ovr01_clear_card_bg(void) {}
void far ovr01_step_anim_tick(void) {}
void far ovr01_set_priority(int level, word vga_seg) { (void)level; (void)vga_seg; }
void far ovr01_draw_party_btn(int party, word vga_seg) { (void)party; (void)vga_seg; }
word far ovr01_wait_debug_key(void) { return 0; }
void far ovr01_update_party_slot(int party) { (void)party; }
int  far ovr01_poll_event(void) { return 0; }
void far ovr01_handle_click(void) {}
void far ovr01_redraw_panel(void) {}
void far ovr01_redraw_view(void) {}
void far ovr01_set_stance(int a, int b) { (void)a; (void)b; }

/* OVR_10 */
byte far ovr10_tile_flat(int x, int y) { (void)x; (void)y; return 0; }
void far ovr10_copy_rect(RectSeg far *rect) { (void)rect; }
byte far ovr10_tile_slope_class(int x, int y) { (void)x; (void)y; return 0; }

/* OVR_12 */
int         far ovr12_clamp_ent_x(int x) { return x; }
char far *  far ovr12_format_unit_title(void far *ent, char far *dst) { (void)ent; dst[0] = '\0'; return dst; }
signed char far ovr12_get_stat_mod(byte reg_idx, byte stat_id) { (void)reg_idx; (void)stat_id; return 0; }
signed char far ovr12_get_weapon_bonus(void far *ent) { (void)ent; return 0; }
signed char far ovr12_get_armor_bonus(void far *ent) { (void)ent; return 0; }
signed char far ovr12_get_ac_bonus(void far *unit) { (void)unit; return 0; }
void        far ovr12_shift_ent_grid(int min_id) { (void)min_id; }
void        far ovr12_step_entities(void) {}

/* OVR_14 */
void  far ovr14_init_regions(void) {}
void  far ovr14_main_menu(void) {}
dword far ovr14_elapsed_ticks(dword start_tick) { (void)start_tick; return 0; }
void  far ovr14_update_region_unit(int x, int y, byte reg_idx, byte a, byte b)
{ (void)x; (void)y; (void)reg_idx; (void)a; (void)b; }
void  far ovr14_update_unit_order(int unit_idx, int a, int b, void far *tmp)
{ (void)unit_idx; (void)a; (void)b; (void)tmp; }
void  far ovr14_recount_units(void) {}
void  far ovr14_focus_party(byte party, int flag) { (void)party; (void)flag; }
void  far ovr14_refresh_bottom_bar(void) {}

/* OVR_16 */
void far       ovr16_clear_dialog(void) {}
char far * far ovr16_prompt_text(int a, int b, int max_len, char far *hint)
{ (void)a; (void)b; (void)max_len; (void)hint; return NULL; }

/* OVR_18 */
void far ovr18_place_bldg(int x, int y, byte bldg_id, byte region_idx)
{ (void)x; (void)y; (void)bldg_id; (void)region_idx; }

/* OVR_19 */
void far ovr19_load_save(int slot) { (void)slot; }
void far ovr19_auto_save(int slot) { (void)slot; }

/* OVR_21 */
void far       ovr21_reset_kingdom_ui(void) {}
void far       ovr21_enter_card_mode(void) {}
byte far       ovr21_roll_dice(int num, int sides) { (void)num; (void)sides; return 1; }
char far * far ovr21_ordinal_suffix(byte n) { (void)n; return "th"; }
word far       ovr21_get_popularity(void) { return 0; }
void far       ovr21_overview(void) {}
byte far       ovr21_find_player_region(void) { return 0xFF; }
void far       ovr21_show_leader(byte reg_idx) { (void)reg_idx; }
char far * far ovr21_fmt_commas(char far *buf, dword val) { (void)val; return buf; }
void far       ovr21_clear_help(void) {}

/* OVR_23 */
byte far ovr23_tile_in_view(int x, int y) { (void)x; (void)y; return 0; }
byte far ovr23_edge_steep(int x, int y, byte dir) { (void)x; (void)y; (void)dir; return 0; }
int  far ovr23_wrap_map_x(int x, int y) { (void)y; return x; }

/* OVR_24 */
int  far ovr24_tile_to_map_x(int x) { return x; }
void far ovr24_reset_world_sim(void) {}

/* OVR_28 */
byte far ovr28_run_menu(void *items, int count, int a, int b, int c)
{ (void)items; (void)count; (void)a; (void)b; (void)c; return 0; }
void far ovr28_toggle_pause(void) {}
void far ovr28_step_time(int steps) { (void)steps; }
void far ovr28_update_pause_btn(void) {}
void far ovr28_redraw_world(void) {}

/* OVR_30 */
byte far ovr30_get_enemy_slot(byte monster_id) { (void)monster_id; return 0xFF; }
byte far ovr30_create_lord(byte unit_id, byte flag1, byte flag2, int gold)
{ (void)unit_id; (void)flag1; (void)flag2; (void)gold; return 0; }

/* OVR_34 */
void far ovr34_command_region(byte party) { (void)party; }

/* OVR_38 */
void far ovr38_leave_victory(void) {}
void far ovr38_enter_victory(void) {}

/* OVR_39 */
void far ovr39_draw_banner_crest(byte reg_idx) { (void)reg_idx; }

/* OVR_41 */
char far * far ovr41_plural_s(int count) { return (count == 1) ? "" : "s"; }
void far ovr41_level_up_unit(void far *unit) { (void)unit; }
void far ovr41_remove_entity(int ent_idx, int flag) { (void)ent_idx; (void)flag; }
void far ovr41_update_party_ui(byte party) { (void)party; }
void far ovr41_draw_sky(int flag) { (void)flag; }
void far ovr41_scroll_map(int dir, int fast) { (void)dir; (void)fast; }
void far ovr41_toggle_view(void) {}
void far ovr41_redraw_all(void) {}
void far ovr41_refresh_hud(void) {}
dword far ovr41_get_monster_xp(void far *unit) { (void)unit; return 0; }

/* OVR_45 */
char far * far ovr45_fit_text(char far *dst, char far *src, void far *font, int max_w, int mode)
{ (void)font; (void)max_w; (void)mode; (void)src; return dst; }

/* OVR_47 */
void far ovr47_open_tab(int tab) { (void)tab; }

/* OVR_49 */
byte far ovr49_ent_collides(void far *ent) { (void)ent; return 0; }
byte far ovr49_col_blocked(int col) { (void)col; return 0; }
void far ovr49_mark_ent_grid(byte ent_id, void far *ent) { (void)ent_id; (void)ent; }
void far ovr49_update_ent_screen(void far *ent) { (void)ent; }
