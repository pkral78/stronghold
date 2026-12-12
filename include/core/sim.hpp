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

/* Tile passability, unit orders & simulation tick (src/core/sim_orders.cpp) */
u8            sim_tile_has_water(GameEngine &engine, i16 x, i16 y);
u8            sim_tile_dry_south(GameEngine &engine, i16 x, i16 y);
u8            sim_tile_slope_ok(GameEngine &engine, i16 x, i16 y);
u8            sim_tile_passable(GameEngine &engine, i16 x, i16 y);
u8            sim_tile_blocked(GameEngine &engine, i16 x, i16 y, u8 dir, u8 is_enemy);
u8            sim_tile_blocked_fly(GameEngine &engine, i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly);
u16           orders_get_max_priority(GameEngine &engine, u8 party);
i16           orders_px_to_priority(GameEngine &engine, i16 px, u8 party);
void          orders_clear_all(GameEngine &engine);
TileOrderRec *orders_find_for_tile(GameEngine &engine, i16 x, i16 y);
void          orders_load_cur_tile(GameEngine &engine);
void          orders_flush_cur_tile(GameEngine &engine);
u32           sim_elapsed_ticks(GameEngine &engine, u32 start_tick);
void          sim_dec_byte(u8 *p);
i16           sim_missing_view_ents(GameEngine &engine, i16 unit_idx);
void          sim_update_region_unit(GameEngine &engine, i16 x, i16 y, u8 reg_idx, u8 *dirty_arr);
void          sim_update_unit_order(GameEngine &engine, i16 unit_idx, i16 tx, i16 ty, void *dirty_arr);
void          sim_recount_units(GameEngine &engine);
void          sim_tick_units(GameEngine &engine);
void          orders_apply_to_tile(GameEngine &engine, TileOrderRec *order_rec);
u8            orders_get_priority_px(GameEngine &engine, u8 party);
void          orders_get_stance_pcts(GameEngine &engine, u8 party, u8 *build, u8 *train, u8 *recruit);
void          orders_calc_stance_pcts(TileOrderRec *order_rec, u8 party, u8 *build, u8 *train, u8 *recruit);
void          sim_on_unit_exit_view(GameEngine &engine, void *unit, u8 dir);
void          sim_tick(GameEngine &engine);
void          sim_on_entity_stoned(GameEngine &engine);
void          sim_sum_view_power(const GameEngine &engine, u32 *friendly_out, u32 *enemy_out);
void          sim_sum_ent_hp(const GameEngine &engine, u32 *friendly_out, u32 *enemy_out);

/* Off-screen battle resolver, stronghold capture, rusting & disease (src/core/battle_offscreen.cpp) */
i16  offscreen_tile_to_map_x(i16 x);
void offscreen_reset_world_sim(GameEngine &engine);
i8   offscreen_unit_combat_rating(GameEngine &engine, i16 unit_idx);
void battle_offscreen_resolve_tile(GameEngine &engine, u16 first_idx);
void battle_offscreen_tick(GameEngine &engine, u8 *dirty_out);
u8   offscreen_stronghold_vulnerable(GameEngine &engine, u8 reg_idx);
void battle_offscreen_tick_events(GameEngine &engine);
void offscreen_try_rust_weapon(GameEngine &engine, i16 unit_idx);
void offscreen_on_stronghold_fallen(GameEngine &engine, u8 reg_idx);
void offscreen_tick_unit_disease(GameEngine &engine, i16 unit_idx);
u8   offscreen_has_defenders_in_view(GameEngine &engine, i16 x, i16 y, u8 side);

/* Visibility & batch unit commands (src/core/unit_commands.cpp) */
i16  vis_bldg_sight_radius(GameEngine &engine, i16 tile_def_idx);
void cmd_clear_mode(GameEngine &engine);
void cmd_set_tile_stance(GameEngine &engine, u8 party, i16 x, i16 y);
void cmd_apply_unit(GameEngine &engine, char cmd, i16 unit_idx, char *dirty_parties);

/* Unit & display-entity lifecycle, selection & AD&D stats (src/core/unit_mgr.cpp) */
void  unit_clear_entities(GameEngine &engine);
void  unit_block_ent_col(GameEngine &engine, u16 col2);
void  unit_unmark_entities(GameEngine &engine);
void  unit_sync_view_entities(GameEngine &engine);
void  unit_remove(GameEngine &engine, u16 unit_idx);
u8    unit_has_friendly_guard(GameEngine &engine, i16 x, i16 y);
Unit *unit_spawn(GameEngine &engine, i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx);
void  unit_promote(GameEngine &engine, i16 unit_idx, u8 new_type, char region_idx);
void  unit_split(GameEngine &engine, i16 unit_idx);
char *unit_capitalize_temp(GameEngine &engine, const char *src);
char *unit_format_lord_name(char *dst, const void *lord);
u8    unit_ent_grid_valid(GameEngine &engine, u8 ent_idx);
i16   unit_calc_ent_y(GameEngine &engine, DisplayEntity *ent);
u8    unit_place_entity(GameEngine &engine, DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y);
u8    unit_add_display_entity(GameEngine &engine, i16 unit_idx, i16 dir, u8 random_y);
u8    unit_roll_level_hp(GameEngine &engine, Unit *unit);
u32   unit_apply_prime_req_xp(GameEngine &engine, Unit *unit, u32 xp);
u8    unit_battle_active(GameEngine &engine);
void  unit_update_sel_pos(GameEngine &engine);
u8    unit_select_leftmost_ent(GameEngine &engine);
u8    unit_select_rightmost_ent(GameEngine &engine);
u8    unit_select_next_ent(GameEngine &engine);
u8    unit_select_prev_ent(GameEngine &engine);
u16   unit_pick_cull_unit(GameEngine &engine);
i8    unit_calc_ac(GameEngine &engine, void *unit);

/* Battle entity targeting, movement, collision grid & depth sort (src/core/battle_entities.cpp) */
u8          ent_any_anim_active(GameEngine &engine);
i16         ent_clamp_x(i16 x);
u8          ent_is_blocked(GameEngine &engine, void *ent);
u8          ent_target_nonzero(u8 *p);
u8          ent_find_attack_target(GameEngine &engine, void *ent, u8 *out_id);
u8          ent_find_heal_target(GameEngine &engine, void *ent, u8 *out_id, char self_idx);
u8          ent_find_nearest_enemy(GameEngine &engine, void *ent, i16 *dx_s, i16 *dy_s, u16 *dist);
void        ent_reset_anim(GameEngine &engine, void *ent);
void        ent_clear_state(GameEngine &engine, void *ent);
void        ent_end_attack(GameEngine &engine, void *ent);
const char *ent_format_unit_title(void *ent, char *dst);
i8          ent_get_stat_mod(GameEngine &engine, u8 reg_idx, u8 stat_id);
i8          ent_get_unit_weapon_bonus(void *unit);
i8          ent_get_weapon_bonus(void *ent);
i8          ent_get_ac_bonus(void *unit);
i8          ent_get_armor_bonus(void *ent);
u8          ent_can_act(void *ent);
u8          ent_facing_other(void *other, void *ent);
void        ent_step_projectile(GameEngine &engine, void *ent, const AnimSpec *spec, i8 frame_dx);
void        ent_step_fx(GameEngine &engine, void *ent);
void        ent_refresh_fx(void *ent);
void        ent_reorder_grid(GameEngine &engine, i16 old_idx, i16 new_idx);
void        ent_clear_from_grid(GameEngine &engine, i16 ent_id);
void        ent_shift_grid(GameEngine &engine, i16 min_id);
u8          ent_sort_depth(GameEngine &engine, i16 ent_idx);
void        ent_notify_unit_moved(GameEngine &engine, void *unit);
u8          ent_cleric_turn_rank(u8 level);
u8          ent_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv);
u8          ent_find_turn_target(GameEngine &engine, void *ent, u8 *out_id);
u8          ent_weapon_hits_target(void *atk, void *def);

/* D&D combat rules, turn undead, cure spells, XP & leveling (src/core/combat_rules.cpp) */
const char *combat_plural_s(i16 count);
const char *combat_plural_s_alt(i16 count);
const char *combat_is_or_are(i16 count);
const char *combat_party_class_name(GameEngine &engine, u8 party, i16 singular);
void        combat_level_up_unit(GameEngine &engine, void *unit);
void        combat_award_kill_xp(GameEngine &engine, void *victim, u8 count, void *killer);
void        combat_dec_unit_count(GameEngine &engine, void *ent);
void        combat_dec_if_active(GameEngine &engine, void *ent);
void        combat_inc_unit_count(void *ent);
void        combat_remove_entity(GameEngine &engine, i16 ent_idx, i16 flag);
u8          combat_kill_entity(GameEngine &engine, void *killer, void *victim);
void        combat_blast_spore_aoe(GameEngine &engine, i16 ent_idx);
void        combat_position_lunge(GameEngine &engine, i16 ent_idx);
u8          combat_turn_undead_target(u8 undead_hd, u8 cleric_lv);
u8          combat_turn_undead_roll(GameEngine &engine, u8 undead_hd, u8 cleric_lv);
u8          combat_turn_undead_destroys(u8 undead_hd, u8 cleric_lv);
u8          combat_try_turn_undead(GameEngine &engine, void *ent);
u8          combat_apply_damage(GameEngine &engine, void *atk, void *def, i16 dmg);
void        combat_cast_cure_spell(GameEngine &engine, void *caster, i16 target_idx);
void        combat_resolve_attack(GameEngine &engine, void *atk, i16 target_idx);
void        combat_finish_attack(GameEngine &engine, void *atk, i16 target_idx);
u32         combat_get_monster_xp(void *unit);

/* Spell casting rules, saving throws & level drain (src/core/spells.cpp) */
u8    spell_can_cast_at(GameEngine &engine, void *caster, i16 target_idx);
u8    spell_roll_cast_stat(GameEngine &engine, void *ent, u8 stat_idx);
u8    spell_is_valid(GameEngine &engine, void *caster, const SpellDef *sp, i16 target_idx);
u8    spell_level_cast_check(GameEngine &engine, u8 level, u8 min_lvl);
u8    spell_should_cast(GameEngine &engine, void *caster, i16 target_idx);
u8    spell_pick(GameEngine &engine, void *caster);
u8    spell_begin_cast(GameEngine &engine, i16 caster_idx);
void  spell_step_beam(GameEngine &engine, i16 caster_idx, BattleEntityDrawCmd *cmd);
u8    spell_save_vs_spell_half(GameEngine &engine, void *ent);
u8    spell_save_vs_breath(GameEngine &engine, void *ent);
void  spell_resolve_hit(GameEngine &engine, void *atk, i16 def_idx);
void *spell_find_mass_target(GameEngine &engine, void *caster, u8 spell_idx, u8 max_hd, i16 *cursor);
u8    spell_saving_throw(GameEngine &engine, void *ent, i16 save_type);
u8    spell_unit_saving_throw(GameEngine &engine, void *unit, u8 save_type);
u8    spell_drain_unit_levels(GameEngine &engine, void *unit, u8 levels);
u8    spell_drain_levels(GameEngine &engine, void *atk, void *def, i16 levels);

/* Real-time battle AI, collision & BattleFrameSnapshot capture (src/core/battle_ai.cpp) */
u8   battle_ent_collides(GameEngine &engine, void *ent);
u8   battle_col_blocked(GameEngine &engine, i16 col);
void battle_mark_ent_grid(GameEngine &engine, u8 ent_id, void *ent);
u8   battle_update_ent_screen(GameEngine &engine, void *ent);
void battle_step_entities(GameEngine &engine);

} // namespace stronghold
