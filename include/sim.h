#ifndef STRONG_SIM_H
#define STRONG_SIM_H

/*
 * Game loop, world generation, simulation, AI, pathfinding, economy & combat prototypes.
 */

#include "types.h"
#include "plat_video.h"
#include "game_types.h"

/* Main entry point & fatal error handler (src/main.c) */
int  stronghold_main(int argc, char **argv);
void fatal_error(int err);

/* Startup, world/terrain generation & cleanup (src/world_gen.c) */
void  ovr09_draw_backdrop(void);
char *ovr09_replace_fname(char *path, char *fname);
char *ovr09_strip_slash(char *path);
char *ovr09_add_slash(char *path);
void  ovr09_cleanup(char *path);
void  ovr09_setup_dirs(void);
void  ovr09_enable_mouse(void);
void  ovr09_load_config(void);
void  ovr09_init(void);
void  ovr09_mark_water_tris(void);
void  ovr09_gen_map(void);
void  ovr09_init_tile_defs(void);
void  ovr09_alloc_world(void);
void  ovr09_build_proj_tables(void);
u8    ovr09_tile_is_land(i16 x, i16 y);
void  ovr09_clear_units(void);
void  ovr09_free_temp_buffers(void);
void  ovr09_reset_session(void);
void  ovr09_new_game_world(void);
u8    ovr09_get_elev(i16 x, i16 y);
void  ovr09_set_elev(i16 x, i16 y, u8 val);
u8    ovr09_get_water_mask(i16 x, i16 y);
i16   ovr09_quad_elev_sum(i16 x, i16 y);
i16   ovr09_river_dir_clear(i16 x, i16 y, u8 dir);
u8    ovr09_pick_river_dir(i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt);
void  ovr09_mark_water_cell(i16 x, i16 y);
void  ovr09_carve_rivers(void);
void  ovr09_mark_slopes(void);
void  ovr09_build_remap_lut(void);
void  ovr09_normalize_answer(char *str);
void  ovr09_check_manual(void);

/* Entity animation, targeting, depth-sorting & stat helpers (src/entity_anim.c) */
u8    ovr12_any_anim_active(void);
u16   ovr12_get_terrain_y(i16 x);
i16   ovr12_clamp_ent_x(i16 x);
u8    ovr12_ent_blocked(void *ent);
u8    ovr12_target_nonzero(u8 *p);
u8    ovr12_find_attack_target(void *ent, u8 *out_id);
u8    ovr12_find_heal_target(void *ent, u8 *out_id, char self_idx);
u8    ovr12_find_nearest_enemy(void *ent, i16 *dx_s, i16 *dy_s, u16 *dist);
void  ovr12_reset_ent_anim(void *ent);
void  ovr12_clear_ent_state(void *ent);
void  ovr12_end_ent_attack(void *ent);
char *ovr12_format_unit_title(void *ent, char *dst);
i8    ovr12_get_stat_mod(u8 reg_idx, u8 stat_id);
i8    ovr12_get_unit_weapon_bonus(void *unit);
i8    ovr12_get_weapon_bonus(void *ent);
i8    ovr12_get_ac_bonus(void *unit);
i8    ovr12_get_armor_bonus(void *ent);
u8    ovr12_ent_can_act(void *ent);
u8    ovr12_ent_facing_other(void *other, void *ent);
void  ovr12_step_projectile(void *ent, AnimSpec *spec, void *frame);
void  ovr12_draw_ent_fx(u8 ent_idx, RectBuf *clip);
void  ovr12_refresh_ent_fx(void *ent);
void  ovr12_reorder_ent_grid(i16 old_idx, i16 new_idx);
void  ovr12_clear_ent_from_grid(i16 ent_id);
void  ovr12_shift_ent_grid(i16 min_id);
u8    ovr12_sort_ent_depth(i16 ent_idx);
void  ovr12_notify_unit_moved(void *unit);
void  ovr12_draw_entities(void);
void  ovr12_step_entities(void);
u8    ovr12_cleric_turn_rank(u8 level);
u8    ovr12_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv);
u8    ovr12_find_turn_target(void *ent, u8 *out_id);
void  ovr12_draw_sparkle(void);
u8    ovr12_weapon_hits_target(void *atk, void *def);

/* Tile passability, unit orders, sim tick & status bar (src/sim_orders.c) */
u8            ovr14_tile_has_water(i16 x, i16 y);
u8            ovr14_tile_dry_south(i16 x, i16 y);
u8            ovr14_tile_slope_ok(i16 x, i16 y);
u8            ovr14_tile_passable(i16 x, i16 y);
u8            ovr14_tile_blocked(i16 x, i16 y, u8 dir, u8 flags);
u8            ovr14_tile_blocked_fly(i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly);
u16           ovr14_get_max_priority(u8 party);
i16           ovr14_px_to_priority(i16 px, u8 party);
void          ovr14_init_regions(void);
TileOrderRec *ovr14_find_tile_orders(i16 x, i16 y);
void          ovr14_draw_party_names(void);
void          ovr14_main_menu(void);
u32           ovr14_elapsed_ticks(u32 start_tick);
void          ovr14_dec_byte(u8 *p);
i16           ovr14_missing_view_ents(i16 unit_idx);
void          ovr14_update_region_unit(i16 x, i16 y, u8 reg_idx, u8 *dirty_arr);
void          ovr14_update_unit_order(i16 unit_idx, i16 tx, i16 ty, void *dirty_arr);
void          ovr14_recount_units(void);
void          ovr14_tick_units(void);
void          ovr14_focus_party(u8 party, i16 flag);
void          ovr14_apply_tile_orders(TileOrderRec *order_rec);
u8            ovr14_get_priority_px(u8 party);
void          ovr14_get_stance_pcts(u8 party, u8 *build, u8 *train, u8 *recruit);
void          ovr14_calc_stance_pcts(TileOrderRec *order_rec, u8 party, u8 *build, u8 *train, u8 *recruit);
void          ovr14_on_unit_exit_view(void *unit, u8 flag);
void          ovr14_sim_tick(void);
void          ovr14_on_entity_stoned(void);
void          ovr14_refresh_bottom_bar(void);

/* Unit animation table loader, unit/entity manager & D&D level/XP rules (src/unit_mgr.c) */
AnimTable *ovr15_slice_anim_table(u8 *pixels, AnimSpec *specs, u16 count);
AnimTable *ovr15_load_anim_table(i16 lbm_id, AnimSpec *specs, u8 count, char pack_mode);
void       ovr15_alloc_anim_tables(void);
void       ovr15_load_unit_anims(char pack_mode);
void       ovr15_clear_entities(void);
void       ovr15_block_ent_col(u16 col2);
void       ovr15_unmark_entities(void);
void       ovr15_sync_view_entities(void);
void       ovr15_remove_unit(u16 unit_idx);
u8         ovr15_has_friendly_guard(i16 x, i16 y);
Unit      *ovr15_spawn_unit(i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx);
void       ovr15_promote_unit(i16 unit_idx, u8 new_type, char region_idx);
void       ovr15_split_unit(i16 unit_idx);
char      *ovr15_capitalize_temp(char *src);
char      *ovr15_format_lord_name(char *dst, void *lord);
void       ovr15_pack_anim_table(AnimTable *tbl, AnimSpec *specs, i16 count);
u8         ovr15_ent_grid_valid(u8 ent_idx);
i16        ovr15_calc_ent_y(DisplayEntity *ent);
u8         ovr15_place_entity(DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y);
u8         ovr15_add_display_entity(i16 unit_idx, i16 dir, u8 random_y);
u8         ovr15_roll_level_hp(Unit *unit);
u32        ovr15_apply_prime_req_xp(Unit *unit, u32 xp);
u8         ovr15_battle_active(void);
void       ovr15_update_sel_pos(void);
u8         ovr15_select_leftmost_ent(void);
u8         ovr15_select_rightmost_ent(void);
u8         ovr15_select_next_ent(void);
u8         ovr15_select_prev_ent(void);
u16        ovr15_pick_cull_unit(void);

/* Stronghold placement, building slots & nav/action prompts (src/stronghold_place.c) */
void ovr18_draw_action_btn(void);
void ovr18_draw_msg_frame(void);
void ovr18_update_nav_nodes(void);
void ovr18_spawn_undead_minion(i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode);
void ovr18_spawn_wave_unit(u8 reg_idx, i16 tx, i16 ty, i16 mode);
void ovr18_place_stronghold(char mode);
u16  ovr18_place_bldg(i16 x, i16 y, u8 bldg_id, u8 region_idx);
u8   ovr18_tile_occupied(i16 x, i16 y);
u8   ovr18_can_place_stronghold(void);

/* Region economy, morale, visibility & seasonal tick (src/economy.c) */
char *ovr22_get_region_class_name(u8 reg_idx);
i16   ovr22_calc_bldg_food(u8 bldg_id, u8 reg_idx, i16 x, i16 y);
i16   ovr22_calc_bldg_income(u8 bldg_id, u8 reg_idx, i16 x, i16 y);
void  ovr22_init_region_ai(u8 reg_idx);
i8    ovr22_wrap_mod6(i8 val);
void  ovr22_economy_tick(void);
void  ovr22_expand_border(u8 reg_idx, u8 *flag_ptr);
void  ovr22_season_tick(void);
u8    ovr22_reveal_tile(u8 x, u8 y);
u8    ovr36_calc_region_morale(u8 reg_idx);

/* Construction queue, 3D scaffolding, walls, bridges & flooding (src/construction.c) */
void ovr23_refresh_build_sprites(void);
u8   ovr23_advance_build_at(i16 x, i16 y, u8 side);
u8   ovr23_tile_in_view(i16 x, i16 y);
void ovr23_draw_3d_overlays(RectBuf *clip);
u8   ovr23_edge_steep(i16 x, i16 y, u8 dir);
void ovr23_update_wall_tile(i16 x, i16 y);
void ovr23_finish_build(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
void ovr23_cancel_build(i16 queue_idx);
void ovr23_start_build(u8 bldg_id, i16 x, i16 y, void *a, u8 reg_idx, char flag);
void ovr23_queue_build(u8 bldg_id, i16 x, i16 y, void *a, u8 reg_idx);
i16  ovr23_find_build_at(i16 x, i16 y);
void ovr23_update_build_state(void);
u8   ovr23_check_build_special(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
i16  ovr23_tile_region_owner(i16 x, i16 y);
i16  ovr23_wrap_map_x(i16 x, i16 y);

/* Off-screen battle resolver, stronghold capture, rusting & disease (src/battle_offscreen.c) */
i16  ovr24_tile_to_map_x(i16 x);
void ovr24_reset_world_sim(void);
i8   ovr24_unit_combat_rating(i16 unit_idx);
void ovr24_resolve_tile_battle(u16 first_idx);
void ovr24_tick_battles(u8 *dirty_out);
u8   ovr24_stronghold_vulnerable(u8 reg_idx);
void ovr24_tick_events(void);
void ovr24_try_rust_weapon(i16 unit_idx);
void ovr24_on_stronghold_fallen(u8 reg_idx);
void ovr24_tick_unit_disease(i16 unit_idx);
u8   ovr24_has_defenders_in_view(i16 x, i16 y, u8 side);

/* AI strategic commander, raid dispatch, dispersion & war declarations (src/ai_strategy.c) */
i16  ovr25_find_raid_unit(u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty);
i16  ovr25_dispatch_raid(u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy);
u8   ovr25_find_nearest_unit(u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty);
void ovr25_dispatch_units(u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy);
void ovr25_add_waypoint(u8 reg_idx, u8 kind, i16 x, i16 y);
u8   ovr25_find_passable_near(i16 *x, i16 *y);
void ovr25_clear_busy_flags(u8 reg_idx);
void ovr25_ai_strategic_tick(void);
u8   ovr25_tile_has_bldg(i16 x, i16 y);
i16  ovr25_count_tile_units(i16 x, i16 y, char is_enemy, u8 *has_home);
void ovr25_disperse_crowds(void);
void ovr25_on_unit_casualty(u8 reg_idx);
i16  ovr25_monster_power(u8 unit_type);
void ovr25_check_war_trigger(u8 reg_idx);
void ovr25_tick_war_timer(i16 reg_idx);

/* BFS pathfinding & wall/bridge breaching (src/pathfind.c) */
void ovr26_flood_fill(i16 start_x, i16 start_y, u8 flags);
u8   ovr26_find_path(i16 unit_idx);
u8   ovr26_try_breach_wall(i16 unit_idx, void *a, void *b);

/* Spell casting, lightning/beam FX, saving throws & level drain (src/spells.c) */
void  ovr27_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
void  ovr27_draw_web_beam(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
u8    ovr27_can_cast_at(void *caster, i16 target_idx);
u8    ovr27_roll_cast_stat(void *ent, u8 stat_idx);
u8    ovr27_spell_valid(void *caster, SpellDef *sp, i16 target_idx);
u8    ovr27_level_cast_check(u8 level, u8 min_lvl);
u8    ovr27_should_cast_spell(void *caster, i16 target_idx);
u8    ovr27_pick_spell(void *caster);
u8    ovr27_begin_spell_cast(i16 caster_idx);
void  ovr27_step_spell_beam(i16 caster_idx, RectBuf *clip);
u8    ovr27_save_vs_spell_half(void *ent);
u8    ovr27_save_vs_breath(void *ent);
void  ovr27_resolve_spell_hit(void *atk, i16 def_idx);
void *ovr27_find_mass_target(void *caster, u8 spell_idx, u8 max_hd, i16 *cursor);
u8    ovr27_saving_throw(void *ent, i16 save_type);
u8    ovr27_unit_saving_throw(void *unit, u8 save_type);
u8    ovr27_drain_unit_levels(void *unit, u8 levels);
u8    ovr27_drain_levels(void *atk, void *def, i16 levels);

/* Enemy wave spawner & lord creation (src/enemy_spawn.c) */
u16  ovr30_wave2_unit_count(void);
void ovr30_spawn_enemy_wave(u8 flags);
u8   ovr30_pick_monster_type(u8 tier);
u8   ovr30_get_enemy_slot(u8 monster_id);
u8   ovr30_init_enemy_region(u8 monster_id, i16 x, i16 y);
u8   ovr30_create_lord(u8 unit_id, i16 count, char mode, u8 scatter_pct);
void ovr30_debug_spawn(i16 x, i16 y);

/* Visibility grid & region unit command mode (src/visibility_cmd.c) */
i16  ovr34_bldg_sight_radius(i16 tile_def_idx);
void ovr34_clear_command_mode(void);
u8   ovr34_handle_region_key(i16 *x, i16 *y, u8 *action);
void ovr34_command_region(u8 party);
void ovr34_set_tile_stance(u8 party, i16 x, i16 y);
void ovr34_apply_unit_cmd(char cmd, i16 unit_idx, char *dirty_parties);

/* Castle promotion, victory check, seasonal palette & repairs (src/seasons_victory.c) */
u8        ovr37_all_enemies_defeated(void);
u8        ovr37_promote_castle(u8 is_growth);
u8        ovr37_on_enemy_defeated(u8 region_idx);
void      ovr37_count_player_buildings(void);
void      ovr37_check_castle_growth(void);
u16       ovr37_needed_buildings(void);
u8        ovr37_needed_popularity(void);
DatEntry *ovr37_unpack_palette(void *src, u8 *pal_out);
void      ovr37_advance_season(void);
u8        ovr37_tile_owned_by(i16 tile_idx, u8 region_idx);
void      ovr37_repair_buildings(u8 season_4);

/* Combat resolution, XP/leveling, map scroll, view toggle & HUD refresh (src/combat_hud.c) */
char *ovr41_plural_s(i16 count);
char *ovr41_plural_s_alt(i16 count);
void  ovr41_level_up_unit(void *unit);
void  ovr41_award_kill_xp(void *victim, u8 count, void *killer);
void  ovr41_dec_unit_count(void *ent);
void  ovr41_dec_if_active(void *ent);
void  ovr41_inc_unit_count(void *ent);
void  ovr41_remove_entity(i16 ent_idx, i16 flag);
char *ovr41_party_class_name(u8 party, i16 singular);
char *ovr41_is_or_are(i16 count);
void  ovr41_update_party_ui(u8 party);
void  ovr41_debug_draw_grids(void);
u8    ovr41_kill_entity(void *killer, void *victim);
void  ovr41_debug_win(void);
void  ovr41_blast_spore_aoe(i16 ent_idx);
void  ovr41_position_lunge(i16 ent_idx);
u8    ovr41_turn_undead_target(u8 undead_hd, u8 cleric_lv);
u8    ovr41_turn_undead_roll(u8 undead_hd, u8 cleric_lv);
u8    ovr41_turn_undead_destroys(u8 undead_hd, u8 cleric_lv);
u8    ovr41_try_turn_undead(void *ent);
void  ovr41_debug_add_gold(i16 mult);
void  ovr41_debug_spawn_all(void);
void  ovr41_draw_sky(i16 flag);
void  ovr41_refresh_panels(void);
void  ovr41_scroll_map(i16 dir, i16 fast);
void  ovr41_toggle_view(void);
void  ovr41_redraw_all(void);
void  ovr41_refresh_hud(void);
void  ovr41_init_nav_graph(void);
void  ovr41_disable_nav_node(i16 node);
void  ovr41_redraw_party_slider(i16 party);
u8    ovr41_apply_damage(void *atk, void *def, i16 dmg);
void  ovr41_cast_cure_spell(void *caster, i16 target_idx);
void  ovr41_resolve_attack(void *atk, i16 target_idx);
void  ovr41_finish_attack(void *atk, i16 target_idx);
void  ovr41_debug_reveal_map(void);
u32   ovr41_get_monster_xp(void *unit);

/* Entity AI, collision grid, animation selection & battle renderer (src/battle_ai.c) */
u8   ovr49_ent_collides(void *ent);
u8   ovr49_col_blocked(i16 col);
void ovr49_mark_ent_grid(u8 ent_id, void *ent);
u8   ovr49_update_ent_screen(void *ent);
void ovr49_render_entities(void);

#endif /* STRONG_SIM_H */
