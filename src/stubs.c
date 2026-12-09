/*
 * STUBS: Temporary link-time placeholders for overlays not yet reconstructed.
 * Entries are deleted as each overlay is reconstructed until this file is empty.
 */
#include <stdio.h>
#include "strong.h"

/* OVR_12 */
int         far ovr12_clamp_ent_x(int x) { return x; }
void        far ovr12_reset_ent_anim(void far *ent) { (void)ent; }
void        far ovr12_end_ent_attack(void far *ent) { (void)ent; }
char far *  far ovr12_format_unit_title(void far *ent, char far *dst) { (void)ent; dst[0] = '\0'; return dst; }
signed char far ovr12_get_stat_mod(byte reg_idx, byte stat_id) { (void)reg_idx; (void)stat_id; return 0; }
signed char far ovr12_get_weapon_bonus(void far *ent) { (void)ent; return 0; }
signed char far ovr12_get_armor_bonus(void far *ent) { (void)ent; return 0; }
signed char far ovr12_get_ac_bonus(void far *unit) { (void)unit; return 0; }
void        far ovr12_clear_ent_from_grid(int ent_id) { (void)ent_id; }
void        far ovr12_shift_ent_grid(int min_id) { (void)min_id; }
void        far ovr12_draw_entities(void) {}
void        far ovr12_step_entities(void) {}
byte        far ovr12_cleric_turn_rank(byte level) { return level; }

/* OVR_13 */
void far ovr13_tick_fx(void) {}
void far ovr13_draw_minimap_2d(void) {}
void far ovr13_draw_overview_map(void) {}
void far ovr13_click_overview(int x, int y, int btn) { (void)x; (void)y; (void)btn; }
void far ovr13_click_minimap(int x, int y, int btn) { (void)x; (void)y; (void)btn; }

/* OVR_14 */
word  far ovr14_get_max_priority(byte party) { (void)party; return 0; }
int   far ovr14_px_to_priority(int px, byte party) { (void)px; (void)party; return 0; }
void  far ovr14_init_regions(void) {}
void  far ovr14_draw_party_names(void) {}
void  far ovr14_main_menu(void) {}
dword far ovr14_elapsed_ticks(dword start_tick) { (void)start_tick; return 0; }
void  far ovr14_update_region_unit(int x, int y, byte reg_idx, byte a, byte b)
{ (void)x; (void)y; (void)reg_idx; (void)a; (void)b; }
void  far ovr14_update_unit_order(int unit_idx, int a, int b, void far *tmp)
{ (void)unit_idx; (void)a; (void)b; (void)tmp; }
void  far ovr14_recount_units(void) {}
void  far ovr14_focus_party(byte party, int flag) { (void)party; (void)flag; }
byte  far ovr14_get_priority_px(byte party) { (void)party; return 0; }
void  far ovr14_get_stance_pcts(byte party, byte far *build, byte far *train, byte far *recruit)
{ (void)party; *build = 0; *train = 0; *recruit = 0; }
void  far ovr14_on_unit_exit_view(void far *unit, byte flag) { (void)unit; (void)flag; }
void  far ovr14_sim_tick(void) {}
void  far ovr14_on_entity_stoned(void) {}
void  far ovr14_refresh_bottom_bar(void) {}
byte  far ovr14_tile_blocked(int x, int y, byte dir, byte flags)
{ (void)x; (void)y; (void)dir; (void)flags; return 0; }

/* OVR_18 */
void far ovr18_draw_msg_frame(void) {}
void far ovr18_update_nav_nodes(void) {}
void far ovr18_spawn_wave_unit(byte reg_idx, int x, int y, int type)
{ (void)reg_idx; (void)x; (void)y; (void)type; }
void far ovr18_place_bldg(int x, int y, byte bldg_id, byte region_idx)
{ (void)x; (void)y; (void)bldg_id; (void)region_idx; }
byte far ovr18_tile_occupied(int x, int y) { (void)x; (void)y; return 0; }

/* OVR_21 */
void far       ovr21_reset_kingdom_ui(void) {}
void far       ovr21_enter_card_mode(void) {}
byte far       ovr21_roll_dice(int num, int sides) { (void)num; (void)sides; return 1; }
void far       ovr21_roll_lord_stats(void far *reg) { (void)reg; }
char far * far ovr21_ordinal_suffix(byte n) { (void)n; return "th"; }
char far * far ovr21_get_lord_title(void far *reg) { (void)reg; return ""; }
word far       ovr21_get_popularity(void) { return 0; }
void far       ovr21_overview(void) {}
byte far       ovr21_find_player_region(void) { return 0xFF; }
void far       ovr21_show_leader(byte reg_idx) { (void)reg_idx; }
void far       ovr21_click_lord_row(byte reg_idx) { (void)reg_idx; }
char far * far ovr21_fmt_commas(char far *buf, dword val) { (void)val; return buf; }
void far       ovr21_clear_help(void) {}

/* OVR_22 */
void far ovr22_init_region_ai(byte reg_idx) { (void)reg_idx; }
byte far ovr22_reveal_tile(byte x, byte y) { (void)x; (void)y; return 0; }

/* OVR_23 */
void far ovr23_refresh_build_sprites(void) {}
byte far ovr23_tile_in_view(int x, int y) { (void)x; (void)y; return 0; }
byte far ovr23_edge_steep(int x, int y, byte dir) { (void)x; (void)y; (void)dir; return 0; }
void far ovr23_update_wall_tile(int x, int y) { (void)x; (void)y; }
void far ovr23_finish_build(int x, int y, byte bldg_id, byte reg_idx)
{ (void)x; (void)y; (void)bldg_id; (void)reg_idx; }
void far ovr23_queue_build(byte bldg_id, int x, int y, void far *a, byte reg_idx)
{ (void)bldg_id; (void)x; (void)y; (void)a; (void)reg_idx; }
int  far ovr23_find_build_at(int x, int y) { (void)x; (void)y; return -1; }
byte far ovr23_check_build_special(int x, int y, byte bldg_id, byte reg_idx)
{ (void)x; (void)y; (void)bldg_id; (void)reg_idx; return 0; }
int  far ovr23_tile_region_owner(int x, int y) { (void)x; (void)y; return -1; }
int  far ovr23_wrap_map_x(int x, int y) { (void)y; return x; }

/* OVR_24 */
int  far ovr24_tile_to_map_x(int x) { return x; }
void far ovr24_reset_world_sim(void) {}
void far ovr24_tick_events(void) {}

/* OVR_25 */
void far ovr25_add_waypoint(byte reg_idx, byte kind, int x, int y)
{ (void)reg_idx; (void)kind; (void)x; (void)y; }
void far ovr25_on_unit_casualty(byte reg_idx) { (void)reg_idx; }
int  far ovr25_monster_power(byte unit_type) { (void)unit_type; return 0; }

/* OVR_27 */
byte far ovr27_save_vs_breath(void far *ent) { (void)ent; return 0; }
void far ovr27_resolve_spell_hit(void far *atk, int def_idx) { (void)atk; (void)def_idx; }
byte far ovr27_saving_throw(void far *ent, int save_type) { (void)ent; (void)save_type; return 0; }
byte far ovr27_drain_levels(void far *atk, void far *def, int levels)
{ (void)atk; (void)def; (void)levels; return 0; }

/* OVR_34 */
void far ovr34_clear_command_mode(void) {}
void far ovr34_command_region(byte party) { (void)party; }

/* OVR_45 */
byte far       ovr45_get_tile_bldg(int x, int y) { (void)x; (void)y; return 0; }
word far       ovr45_get_tile_obj(int x, int y) { (void)x; (void)y; return 0; }
dword far      ovr45_get_region_fund(byte reg_idx) { (void)reg_idx; return 0UL; }
long far       ovr45_get_avail_gold(byte reg_idx) { (void)reg_idx; return 0L; }
byte far       ovr45_is_clear_land(int x, int y) { (void)x; (void)y; return 0; }
void far       ovr45_click_viewport(int x, int y) { (void)x; (void)y; }
char far * far ovr45_fit_text(char far *dst, char far *src, void far *font, int max_w, int mode)
{ (void)font; (void)max_w; (void)mode; (void)src; return dst; }

/* OVR_47 */
void far ovr47_debug_info(void) {}
void far ovr47_open_tab(int tab) { (void)tab; }

/* OVR_49 */
byte far ovr49_ent_collides(void far *ent) { (void)ent; return 0; }
byte far ovr49_col_blocked(int col) { (void)col; return 0; }
void far ovr49_mark_ent_grid(byte ent_id, void far *ent) { (void)ent_id; (void)ent; }
void far ovr49_update_ent_screen(void far *ent) { (void)ent; }
