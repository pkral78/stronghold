#pragma once

/*
 * Pure headless core simulation, world generation, economy, AI, construction,
 * pathfinding, seasons/victory, and save/load APIs (compiled with CORE_CPPFLAGS
 * only: -Iinclude/core -Isrc/plat/fs).
 */

#include <cstddef>

#include "types.hpp"
#include "game_types.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"

namespace stronghold {

/* Terrain & map-flag math helpers (src/core/terrain_query.cpp) */
i16  geom_sign_i16(i16 val);
u8   gfx_slope_shade_b(u8 e1, u8 e2, u8 e3);
void gfx_map_flags_or_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask);
void gfx_map_flags_and_rect(u16 *flags, i16 x1, i16 y1, i16 x2, i16 y2, u16 mask);
u8   render3d_tile_flat(GameEngine &engine, i16 x, i16 y);
u8   render3d_tile_slope_class(GameEngine &engine, i16 x, i16 y);

/* Pure domain helpers (src/core/core_helpers.cpp) */
i16  offscreen_tile_to_map_x(i16 x);
u8   lord_roll_dice(GameEngine &engine, i16 num, i16 sides);
void lord_roll_stats(GameEngine &engine, void *reg);
i8   lord_wisdom_save_mod(u8 stat_val);
u8   kingdom_find_player_region(GameEngine &engine);
u16  kingdom_get_popularity(GameEngine &engine);
void kingdom_reset_ui(GameEngine &engine);
u8   build_menu_get_tile_bldg(GameEngine &engine, i16 x, i16 y);
u16  build_menu_get_tile_obj(GameEngine &engine, i16 x, i16 y);
u8   build_menu_is_clear_land(GameEngine &engine, i16 x, i16 y);
u8   build_select_region_class(GameEngine &engine, u8 reg_idx);
u8   build_select_group_first_bldg(u8 group_id);
u8   build_select_group_rand_bldg(GameEngine &engine, u8 group_id);
u8   hud_can_toggle_view(GameEngine &engine);

/* World / terrain generation & session lifecycle (src/core/world_gen.cpp) */
void world_mark_water_tris(GameEngine &engine);
void world_gen_map(GameEngine &engine);
void world_init_tile_defs(GameEngine &engine);
u8   world_tile_is_land(GameEngine &engine, i16 x, i16 y);
void world_clear_units(GameEngine &engine);
void world_reset_session(GameEngine &engine);
void world_new_game(GameEngine &engine);
u8   world_get_elev(GameEngine &engine, i16 x, i16 y);
void world_set_elev(GameEngine &engine, i16 x, i16 y, u8 val);
u8   world_get_water_mask(GameEngine &engine, i16 x, i16 y);
i16  world_quad_elev_sum(GameEngine &engine, i16 x, i16 y);
i16  world_river_dir_clear(GameEngine &engine, i16 x, i16 y, u8 dir);
u8   world_pick_river_dir(GameEngine &engine, i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt);
void world_mark_water_cell(GameEngine &engine, i16 x, i16 y);
void world_carve_rivers(GameEngine &engine);
void world_mark_slopes(GameEngine &engine);
void app_normalize_answer(char *str);

/* Construction queue, walls, bridges & flooding (src/core/construction.cpp) */
void build_sync_visible_timers(GameEngine &engine);
u8   build_advance_at(GameEngine &engine, i16 x, i16 y, u8 side);
u8   build_tile_in_view(GameEngine &engine, i16 x, i16 y);
u8   build_edge_steep(GameEngine &engine, i16 x, i16 y, u8 dir);
void build_update_wall_tile(GameEngine &engine, i16 x, i16 y);
void build_finish(GameEngine &engine, i16 x, i16 y, u8 bldg_id, u8 reg_idx);
void build_cancel(GameEngine &engine, i16 queue_idx);
void build_start(GameEngine &engine, u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx, char flag, u8 build_time_override = 0);
void build_queue(GameEngine &engine, u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx);
i16  build_find_at(GameEngine &engine, i16 x, i16 y);
void build_update_state(GameEngine &engine);
u8   build_check_special(GameEngine &engine, i16 x, i16 y, u8 bldg_id, u8 reg_idx);
i16  build_tile_region_owner(GameEngine &engine, i16 x, i16 y);
i16  build_wrap_map_x(GameEngine &engine, i16 x, i16 y);

/* Stronghold placement, building slots & wave spawning (src/core/stronghold_place.cpp) */
void stronghold_spawn_undead_minion(GameEngine &engine, i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode);
void stronghold_spawn_wave_unit(GameEngine &engine, u8 reg_idx, i16 tx, i16 ty, i16 mode);
void place_stronghold(GameEngine &engine, char mode);
u16  place_bldg(GameEngine &engine, i16 x, i16 y, u8 bldg_id, u8 region_idx);
u8   place_tile_occupied(GameEngine &engine, i16 x, i16 y);
u8   stronghold_can_place(GameEngine &engine);

/* Region economy, morale, visibility & seasonal tick (src/core/economy.cpp) */
const char *region_get_class_name(GameEngine &engine, u8 reg_idx);
i16   econ_calc_bldg_food(GameEngine &engine, u8 bldg_id, u8 reg_idx, i16 x, i16 y);
i16   econ_calc_bldg_income(GameEngine &engine, u8 bldg_id, u8 reg_idx, i16 x, i16 y);
void  region_init_ai(GameEngine &engine, u8 reg_idx);
i8    econ_wrap_mod6(i8 val);
void  econ_tick(GameEngine &engine);
void  region_expand_border(GameEngine &engine, u8 reg_idx, u8 *flag_ptr);
void  econ_season_tick(GameEngine &engine);
u8    region_reveal_tile(GameEngine &engine, u8 x, u8 y);
u8    region_calc_morale(GameEngine &engine, u8 reg_idx);

/* AI strategic commander, raid dispatch, dispersion & war declarations (src/core/ai_strategy.cpp) */
i16  ai_find_raid_unit(GameEngine &engine, u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty);
i16  ai_dispatch_raid(GameEngine &engine, u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy);
u8   ai_find_nearest_unit(GameEngine &engine, u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty);
void ai_dispatch_units(GameEngine &engine, u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy);
void ai_add_waypoint(GameEngine &engine, u8 reg_idx, u8 kind, i16 x, i16 y);
u8   ai_find_passable_near(GameEngine &engine, i16 *x, i16 *y);
void ai_clear_busy_flags(GameEngine &engine, u8 reg_idx);
void ai_strategic_tick(GameEngine &engine);
i16  ai_count_tile_units(GameEngine &engine, i16 x, i16 y, char is_enemy, u8 *has_home);
void ai_disperse_crowds(GameEngine &engine);
void ai_on_unit_casualty(GameEngine &engine, u8 reg_idx);
i16  ai_monster_power(u8 unit_type);
void ai_check_war_trigger(GameEngine &engine, u8 reg_idx);
void ai_tick_war_timer(GameEngine &engine, i16 reg_idx);

/* BFS pathfinding & wall/bridge breaching (src/core/pathfind.cpp) */
void path_flood_fill(GameEngine &engine, i16 start_x, i16 start_y, u8 flags);
u8   path_find(GameEngine &engine, i16 unit_idx);
u8   path_try_breach_wall(GameEngine &engine, i16 unit_idx, void *a, void *b);

/* Enemy wave spawner & lord creation (src/core/enemy_spawn.cpp) */
u16  enemy_wave2_unit_count(GameEngine &engine);
void enemy_spawn_wave(GameEngine &engine, u8 flags);
u8   enemy_pick_monster_type(GameEngine &engine, u8 tier);
u8   enemy_get_tier_slot(u8 monster_id);
u8   enemy_init_region(GameEngine &engine, u8 monster_id, i16 x, i16 y);
u8   enemy_create_lord(GameEngine &engine, u8 unit_id, i16 count, char mode, u8 scatter_pct);
void enemy_debug_spawn(GameEngine &engine, i16 x, i16 y);

/* Castle promotion, victory checks & seasonal transitions (src/core/seasons_victory.cpp) */
u8   victory_all_enemies_defeated(GameEngine &engine);
u8   victory_promote_castle(GameEngine &engine, u8 is_growth);
u8   victory_on_enemy_defeated(GameEngine &engine, u8 region_idx);
void victory_count_player_buildings(GameEngine &engine);
void victory_check_castle_growth(GameEngine &engine);
u16  victory_needed_buildings(GameEngine &engine);
u8   victory_needed_popularity(GameEngine &engine);
void season_advance(GameEngine &engine);
u8   victory_tile_owned_by(GameEngine &engine, i16 tile_idx, u8 region_idx);
void season_repair_buildings(GameEngine &engine, u8 season_4);

/* Binary SAVE.000 serialization (src/core/save_load.cpp) */
u8   save_read_exact(GameEngine &engine, int fd, void *buf, u16 len);
void save_post_load_fixup(GameEngine &engine);
u8   save_load_from_fd(GameEngine &engine, int fd);
u8   save_load_from_buffer(GameEngine &engine, const u8 *data, size_t len);
u8   save_load_slot(GameEngine &engine, u8 slot);
u8   save_write_exact(GameEngine &engine, int fd, const void *buf, u16 len);
u8   save_write_slot(GameEngine &engine, u8 slot);
void save_delete_slot(GameEngine &engine, u8 slot);

/*
 * Part B Core declarations called by Part A (implementations move into src/core/ in Task 3).
 * Pre-Flight Ruling: strictly GameEngine& (never GameApp&).
 */
u8            sim_tile_dry_south(GameEngine &engine, i16 x, i16 y);
u8            sim_tile_slope_ok(GameEngine &engine, i16 x, i16 y);
u8            sim_tile_passable(GameEngine &engine, i16 x, i16 y);
u8            sim_tile_blocked(GameEngine &engine, i16 x, i16 y, u8 dir, u8 is_enemy);
void          orders_clear_all(GameEngine &engine);
TileOrderRec *orders_find_for_tile(GameEngine &engine, i16 x, i16 y);
void          orders_calc_stance_pcts(TileOrderRec *order_rec, u8 party, u8 *build, u8 *train, u8 *recruit);
void          sim_update_region_unit(GameEngine &engine, i16 x, i16 y, u8 reg_idx, u8 *dirty_arr);
void          sim_update_unit_order(GameEngine &engine, i16 unit_idx, i16 tx, i16 ty, void *dirty_arr);
void          sim_recount_units(GameEngine &engine);
void          sim_on_unit_exit_view(GameEngine &engine, void *unit, u8 dir);

void  offscreen_reset_world_sim(GameEngine &engine);
u8    offscreen_has_defenders_in_view(GameEngine &engine, i16 x, i16 y, u8 side);

i16   vis_bldg_sight_radius(GameEngine &engine, i16 tile_def_idx);
void  cmd_clear_mode(GameEngine &engine);

void  unit_remove(GameEngine &engine, u16 unit_idx);
u8    unit_has_friendly_guard(GameEngine &engine, i16 x, i16 y);
Unit *unit_spawn(GameEngine &engine, i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx);
char *unit_capitalize_temp(GameEngine &engine, const char *src);
char *unit_format_lord_name(char *dst, const void *lord);
u8    unit_ent_grid_valid(GameEngine &engine, u8 ent_idx);
i16   unit_calc_ent_y(GameEngine &engine, DisplayEntity *ent);
u8    unit_place_entity(GameEngine &engine, DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y);
u8    unit_add_display_entity(GameEngine &engine, i16 unit_idx, i16 dir, u8 random_y);
u8    unit_roll_level_hp(GameEngine &engine, Unit *unit);
u32   unit_apply_prime_req_xp(GameEngine &engine, Unit *unit, u32 xp);
u8    unit_battle_active(GameEngine &engine);
u16   unit_pick_cull_unit(GameEngine &engine);

i16   ent_clamp_x(i16 x);
void  ent_reset_anim(GameEngine &engine, void *ent);
void  ent_end_attack(GameEngine &engine, void *ent);
i8    ent_get_stat_mod(GameEngine &engine, u8 reg_idx, u8 stat_id);
i8    ent_get_unit_weapon_bonus(void *unit);
i8    ent_get_ac_bonus(void *unit);
void  ent_clear_from_grid(GameEngine &engine, i16 ent_id);
void  ent_shift_grid(GameEngine &engine, i16 min_id);

const char *combat_plural_s(i16 count);
void  combat_level_up_unit(GameEngine &engine, void *unit);
void  combat_remove_entity(GameEngine &engine, i16 ent_idx, i16 flag);

u8    battle_ent_collides(GameEngine &engine, void *ent);
u8    battle_col_blocked(GameEngine &engine, i16 col);
void  battle_mark_ent_grid(GameEngine &engine, u8 ent_id, void *ent);
u8    battle_update_ent_screen(GameEngine &engine, void *ent);

} // namespace stronghold
