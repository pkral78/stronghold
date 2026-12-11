#pragma once

/*
 * Game loop, world generation, simulation, AI, pathfinding, economy & combat prototypes.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"

namespace stronghold {

/* Main entry point & fatal error handler (src/main.c) */
int  stronghold_main(int argc, char **argv);
void fatal_error(int err);

/* Startup, world/terrain generation & cleanup (src/world_gen.c) */
void  app_draw_backdrop(void);
char *app_replace_fname(char *path, const char *fname);
char *app_strip_slash(char *path);
char *app_add_slash(char *path);
void  app_cleanup(char *path);
void  app_setup_dirs(void);
void  app_enable_mouse(void);
void  app_load_config(void);
void  app_init(void);
void  world_mark_water_tris(void);
void  world_gen_map(void);
void  world_init_tile_defs(void);
void  world_alloc(void);
void  world_build_proj_tables(void);
u8    world_tile_is_land(i16 x, i16 y);
void  world_clear_units(void);
void  world_free_temp_buffers(void);
void  world_reset_session(void);
void  world_new_game(void);
u8    world_get_elev(i16 x, i16 y);
void  world_set_elev(i16 x, i16 y, u8 val);
u8    world_get_water_mask(i16 x, i16 y);
i16   world_quad_elev_sum(i16 x, i16 y);
i16   world_river_dir_clear(i16 x, i16 y, u8 dir);
u8    world_pick_river_dir(i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt);
void  world_mark_water_cell(i16 x, i16 y);
void  world_carve_rivers(void);
void  world_mark_slopes(void);
void  world_build_remap_lut(void);
void  app_normalize_answer(char *str);
void  app_check_manual(void);

/* Entity animation, targeting, depth-sorting & stat helpers (src/entity_anim.c) */
u8    ent_any_anim_active(void);
u16   ent_get_terrain_y(i16 x);
i16   ent_clamp_x(i16 x);
u8    ent_is_blocked(void *ent);
u8    ent_target_nonzero(u8 *p);
u8    ent_find_attack_target(void *ent, u8 *out_id);
u8    ent_find_heal_target(void *ent, u8 *out_id, char self_idx);
u8    ent_find_nearest_enemy(void *ent, i16 *dx_s, i16 *dy_s, u16 *dist);
void  ent_reset_anim(void *ent);
void  ent_clear_state(void *ent);
void  ent_end_attack(void *ent);
const char *ent_format_unit_title(void *ent, char *dst);
i8    ent_get_stat_mod(u8 reg_idx, u8 stat_id);
i8    ent_get_unit_weapon_bonus(void *unit);
i8    ent_get_weapon_bonus(void *ent);
i8    ent_get_ac_bonus(void *unit);
i8    ent_get_armor_bonus(void *ent);
u8    ent_can_act(void *ent);
u8    ent_facing_other(void *other, void *ent);
void  ent_step_projectile(void *ent, const AnimSpec *spec, void *frame);
void  ent_draw_fx(u8 ent_idx, RectBuf *clip);
void  ent_refresh_fx(void *ent);
void  ent_reorder_grid(i16 old_idx, i16 new_idx);
void  ent_clear_from_grid(i16 ent_id);
void  ent_shift_grid(i16 min_id);
u8    ent_sort_depth(i16 ent_idx);
void  ent_notify_unit_moved(void *unit);
void  ent_draw_all(void);
void  ent_step_all(void);
u8    ent_cleric_turn_rank(u8 level);
u8    ent_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv);
u8    ent_find_turn_target(void *ent, u8 *out_id);
void  ent_draw_sparkle(void);
u8    ent_weapon_hits_target(void *atk, void *def);

/* Tile passability, unit orders, sim tick & status bar (src/sim_orders.c) */
u8            sim_tile_has_water(i16 x, i16 y);
u8            sim_tile_dry_south(i16 x, i16 y);
u8            sim_tile_slope_ok(i16 x, i16 y);
u8            sim_tile_passable(i16 x, i16 y);
u8            sim_tile_blocked(i16 x, i16 y, u8 dir, u8 flags);
u8            sim_tile_blocked_fly(i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly);
u16           orders_get_max_priority(u8 party);
i16           orders_px_to_priority(i16 px, u8 party);
void          orders_clear_all(void);
TileOrderRec *orders_find_for_tile(i16 x, i16 y);
void          orders_load_cur_tile(void);
void          orders_flush_cur_tile(void);
u32           sim_elapsed_ticks(u32 start_tick);
void          sim_dec_byte(u8 *p);
i16           sim_missing_view_ents(i16 unit_idx);
void          sim_update_region_unit(i16 x, i16 y, u8 reg_idx, u8 *dirty_arr);
void          sim_update_unit_order(i16 unit_idx, i16 tx, i16 ty, void *dirty_arr);
void          sim_recount_units(void);
void          sim_tick_units(void);
void          orders_focus_party(u8 party, i16 flag);
void          orders_apply_to_tile(TileOrderRec *order_rec);
u8            orders_get_priority_px(u8 party);
void          orders_get_stance_pcts(u8 party, u8 *build, u8 *train, u8 *recruit);
void          orders_calc_stance_pcts(TileOrderRec *order_rec, u8 party, u8 *build, u8 *train, u8 *recruit);
void          sim_on_unit_exit_view(void *unit, u8 flag);
void          sim_tick(void);
void          sim_on_entity_stoned(void);
void          sim_refresh_bottom_bar(void);

/* Unit animation table loader, unit/entity manager & D&D level/XP rules (src/unit_mgr.cpp) */
AnimTable *unit_slice_anim_table(u8 *pixels, const AnimSpec *specs, u16 count);
AnimTable *unit_load_anim_table(i16 lbm_id, const AnimSpec *specs, u8 count, char pack_mode);
void       unit_alloc_anim_tables(void);
void       unit_load_anims(char pack_mode);
void       unit_clear_entities(void);
void       unit_block_ent_col(u16 col2);
void       unit_unmark_entities(void);
void       unit_sync_view_entities(void);
void       unit_remove(u16 unit_idx);
u8         unit_has_friendly_guard(i16 x, i16 y);
Unit      *unit_spawn(i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx);
void       unit_promote(i16 unit_idx, u8 new_type, char region_idx);
void       unit_split(i16 unit_idx);
char      *unit_capitalize_temp(const char *src);
char      *unit_format_lord_name(char *dst, const void *lord);
void       unit_pack_anim_table(AnimTable *tbl, const AnimSpec *specs, i16 count);
u8         unit_ent_grid_valid(u8 ent_idx);
i16        unit_calc_ent_y(DisplayEntity *ent);
u8         unit_place_entity(DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y);
u8         unit_add_display_entity(i16 unit_idx, i16 dir, u8 random_y);
u8         unit_roll_level_hp(Unit *unit);
u32        unit_apply_prime_req_xp(Unit *unit, u32 xp);
u8         unit_battle_active(void);
void       unit_update_sel_pos(void);
u8         unit_select_leftmost_ent(void);
u8         unit_select_rightmost_ent(void);
u8         unit_select_next_ent(void);
u8         unit_select_prev_ent(void);
u16        unit_pick_cull_unit(void);

/* Stronghold placement, building slots & nav/action prompts (src/stronghold_place.c) */
void stronghold_draw_action_btn(void);
void stronghold_draw_msg_frame(void);
void stronghold_update_nav_nodes(void);
void stronghold_spawn_undead_minion(i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode);
void stronghold_spawn_wave_unit(u8 reg_idx, i16 tx, i16 ty, i16 mode);
void place_stronghold(char mode);
u16  place_bldg(i16 x, i16 y, u8 bldg_id, u8 region_idx);
u8   place_tile_occupied(i16 x, i16 y);
u8   stronghold_can_place(void);

/* Region economy, morale, visibility & seasonal tick (src/economy.cpp) */
const char *region_get_class_name(u8 reg_idx);
i16   econ_calc_bldg_food(u8 bldg_id, u8 reg_idx, i16 x, i16 y);
i16   econ_calc_bldg_income(u8 bldg_id, u8 reg_idx, i16 x, i16 y);
void  region_init_ai(u8 reg_idx);
i8    econ_wrap_mod6(i8 val);
void  econ_tick(void);
void  region_expand_border(u8 reg_idx, u8 *flag_ptr);
void  econ_season_tick(void);
u8    region_reveal_tile(u8 x, u8 y);
u8    region_calc_morale(u8 reg_idx);

/* Construction queue, 3D scaffolding, walls, bridges & flooding (src/construction.c) */
void build_refresh_sprites(void);
u8   build_advance_at(i16 x, i16 y, u8 side);
u8   build_tile_in_view(i16 x, i16 y);
void build_draw_3d_overlays(RectBuf *clip);
u8   build_edge_steep(i16 x, i16 y, u8 dir);
void build_update_wall_tile(i16 x, i16 y);
void build_finish(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
void build_cancel(i16 queue_idx);
void build_start(u8 bldg_id, i16 x, i16 y, void *a, u8 reg_idx, char flag, u8 build_time_override = 0);
void build_queue(u8 bldg_id, i16 x, i16 y, void *a, u8 reg_idx);
i16  build_find_at(i16 x, i16 y);
void build_update_state(void);
u8   build_check_special(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
i16  build_tile_region_owner(i16 x, i16 y);
i16  build_wrap_map_x(i16 x, i16 y);

/* Off-screen battle resolver, stronghold capture, rusting & disease (src/battle_offscreen.c) */
i16  offscreen_tile_to_map_x(i16 x);
void offscreen_reset_world_sim(void);
i8   offscreen_unit_combat_rating(i16 unit_idx);
void battle_offscreen_resolve_tile(u16 first_idx);
void battle_offscreen_tick(u8 *dirty_out);
u8   offscreen_stronghold_vulnerable(u8 reg_idx);
void battle_offscreen_tick_events(void);
void offscreen_try_rust_weapon(i16 unit_idx);
void offscreen_on_stronghold_fallen(u8 reg_idx);
void offscreen_tick_unit_disease(i16 unit_idx);
u8   offscreen_has_defenders_in_view(i16 x, i16 y, u8 side);

/* AI strategic commander, raid dispatch, dispersion & war declarations (src/ai_strategy.c) */
i16  ai_find_raid_unit(u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty);
i16  ai_dispatch_raid(u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy);
u8   ai_find_nearest_unit(u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty);
void ai_dispatch_units(u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy);
void ai_add_waypoint(u8 reg_idx, u8 kind, i16 x, i16 y);
u8   ai_find_passable_near(i16 *x, i16 *y);
void ai_clear_busy_flags(u8 reg_idx);
void ai_strategic_tick(void);
i16  ai_count_tile_units(i16 x, i16 y, char is_enemy, u8 *has_home);
void ai_disperse_crowds(void);
void ai_on_unit_casualty(u8 reg_idx);
i16  ai_monster_power(u8 unit_type);
void ai_check_war_trigger(u8 reg_idx);
void ai_tick_war_timer(i16 reg_idx);

/* BFS pathfinding & wall/bridge breaching (src/pathfind.c) */
void path_flood_fill(i16 start_x, i16 start_y, u8 flags);
u8   path_find(i16 unit_idx);
u8   path_try_breach_wall(i16 unit_idx, void *a, void *b);

/* Spell casting, lightning/beam FX, saving throws & level drain (src/spells.c) */
void  spell_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
void  spell_draw_web_beam(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
u8    spell_can_cast_at(void *caster, i16 target_idx);
u8    spell_roll_cast_stat(void *ent, u8 stat_idx);
u8    spell_is_valid(void *caster, const SpellDef *sp, i16 target_idx);
u8    spell_level_cast_check(u8 level, u8 min_lvl);
u8    spell_should_cast(void *caster, i16 target_idx);
u8    spell_pick(void *caster);
u8    spell_begin_cast(i16 caster_idx);
void  spell_step_beam(i16 caster_idx, RectBuf *clip);
u8    spell_save_vs_spell_half(void *ent);
u8    spell_save_vs_breath(void *ent);
void  spell_resolve_hit(void *atk, i16 def_idx);
void *spell_find_mass_target(void *caster, u8 spell_idx, u8 max_hd, i16 *cursor);
u8    spell_saving_throw(void *ent, i16 save_type);
u8    spell_unit_saving_throw(void *unit, u8 save_type);
u8    spell_drain_unit_levels(void *unit, u8 levels);
u8    spell_drain_levels(void *atk, void *def, i16 levels);

/* Enemy wave spawner & lord creation (src/enemy_spawn.c) */
u16  enemy_wave2_unit_count(void);
void enemy_spawn_wave(u8 flags);
u8   enemy_pick_monster_type(u8 tier);
u8   enemy_get_tier_slot(u8 monster_id);
u8   enemy_init_region(u8 monster_id, i16 x, i16 y);
u8   enemy_create_lord(u8 unit_id, i16 count, char mode, u8 scatter_pct);
void enemy_debug_spawn(i16 x, i16 y);

/* Visibility grid & region unit command mode (src/visibility_cmd.c) */
i16  vis_bldg_sight_radius(i16 tile_def_idx);
void cmd_clear_mode(void);
u8   cmd_handle_region_key(i16 *x, i16 *y, u8 *action);
void cmd_command_region(u8 party);
void cmd_set_tile_stance(u8 party, i16 x, i16 y);
void cmd_apply_unit(char cmd, i16 unit_idx, char *dirty_parties);

/* Castle promotion, victory check, seasonal palette & repairs (src/seasons_victory.c) */
u8        victory_all_enemies_defeated(void);
u8        victory_promote_castle(u8 is_growth);
u8        victory_on_enemy_defeated(u8 region_idx);
void      victory_count_player_buildings(void);
void      victory_check_castle_growth(void);
u16       victory_needed_buildings(void);
u8        victory_needed_popularity(void);
DatEntry *season_unpack_palette(void *src, u8 *pal_out);
void      season_advance(void);
u8        victory_tile_owned_by(i16 tile_idx, u8 region_idx);
void      season_repair_buildings(u8 season_4);

/* Combat resolution, XP/leveling, map scroll, view toggle & HUD refresh (src/combat_hud.cpp) */
const char *combat_plural_s(i16 count);
const char *combat_plural_s_alt(i16 count);
void  combat_level_up_unit(void *unit);
void  combat_award_kill_xp(void *victim, u8 count, void *killer);
void  combat_dec_unit_count(void *ent);
void  combat_dec_if_active(void *ent);
void  combat_inc_unit_count(void *ent);
void  combat_remove_entity(i16 ent_idx, i16 flag);
const char *combat_party_class_name(u8 party, i16 singular);
const char *combat_is_or_are(i16 count);
void  view_update_party_ui(u8 party);
void  combat_debug_draw_grids(void);
u8    combat_kill_entity(void *killer, void *victim);
void  combat_debug_petrify(void);
void  combat_blast_spore_aoe(i16 ent_idx);
void  combat_position_lunge(i16 ent_idx);
u8    combat_turn_undead_target(u8 undead_hd, u8 cleric_lv);
u8    combat_turn_undead_roll(u8 undead_hd, u8 cleric_lv);
u8    combat_turn_undead_destroys(u8 undead_hd, u8 cleric_lv);
u8    combat_try_turn_undead(void *ent);
void  combat_debug_add_gold(i16 mult);
void  combat_debug_spawn_all(void);
void  view_rebuild_screen(i16 flag);
void  view_refresh_panels(void);
void  view_scroll_map(i16 dir, i16 fast);
void  view_toggle(void);
void  view_redraw_all(void);
void  view_refresh_hud(void);
void  view_init_nav_graph(void);
void  view_disable_nav_node(i16 node);
void  view_redraw_party_slider(i16 party);
u8    combat_apply_damage(void *atk, void *def, i16 dmg);
void  combat_cast_cure_spell(void *caster, i16 target_idx);
void  combat_resolve_attack(void *atk, i16 target_idx);
void  combat_finish_attack(void *atk, i16 target_idx);
void  view_debug_reveal_map(void);
u32   combat_get_monster_xp(void *unit);

/* Entity AI, collision grid, animation selection & battle renderer (src/battle_ai.c) */
u8   battle_ent_collides(void *ent);
u8   battle_col_blocked(i16 col);
void battle_mark_ent_grid(u8 ent_id, void *ent);
u8   battle_update_ent_screen(void *ent);
void battle_render_entities(void);


} // namespace stronghold
