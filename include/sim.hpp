#pragma once

/*
 * GameApp-layer simulation, boot, projection, and Part B prototypes.
 * Pure headless core (GameEngine&) prototypes live in include/core/sim.hpp.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "core/sim.hpp"

namespace stronghold {

class GameApp;

/* App boot, config, directories, manual check & demo save (src/app_boot.cpp) */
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

/* Isometric projection tables, remap LUT, backdrop & seasonal palette (src/projection.cpp) */
void      app_draw_backdrop(GameApp &app);
void      world_build_proj_tables(GameApp &app);
void      world_build_remap_lut(GameApp &app);
DatEntry *season_unpack_palette(GameApp &app, void *src, u8 *pal_out);

/* 3D construction overlays & viewport build-slot sync (src/render_bldg.cpp) */
void build_refresh_sprites(GameApp &app);
void build_draw_3d_overlays(GameApp &app, RectBuf *clip);

/* Stronghold action button / nav prompt bar (src/hud_input.cpp) */
void stronghold_draw_action_btn(GameApp &app);
void stronghold_draw_msg_frame(GameApp &app);
void stronghold_update_nav_nodes(GameApp &app);

/* Entity animation, targeting, depth-sorting & stat helpers (src/entity_anim.cpp — Task 3) */
u8    ent_any_anim_active(GameApp &app);
u16   ent_get_terrain_y(GameApp &app, i16 x);
u8    ent_is_blocked(GameApp &app, void *ent);
u8    ent_target_nonzero(u8 *p);
u8    ent_find_attack_target(GameApp &app, void *ent, u8 *out_id);
u8    ent_find_heal_target(GameApp &app, void *ent, u8 *out_id, char self_idx);
u8    ent_find_nearest_enemy(GameApp &app, void *ent, i16 *dx_s, i16 *dy_s, u16 *dist);
void  ent_clear_state(GameApp &app, void *ent);
const char *ent_format_unit_title(void *ent, char *dst);
i8    ent_get_weapon_bonus(void *ent);
i8    ent_get_armor_bonus(void *ent);
u8    ent_can_act(void *ent);
u8    ent_facing_other(void *other, void *ent);
void  ent_step_projectile(GameApp &app, void *ent, const AnimSpec *spec, void *frame);
void  ent_draw_fx(GameApp &app, u8 ent_idx, RectBuf *clip);
void  ent_refresh_fx(void *ent);
void  ent_reorder_grid(GameApp &app, i16 old_idx, i16 new_idx);
u8    ent_sort_depth(GameApp &app, i16 ent_idx);
void  ent_notify_unit_moved(GameApp &app, void *unit);
void  ent_draw_all(GameApp &app);
void  ent_step_all(GameApp &app);
u8    ent_cleric_turn_rank(u8 level);
u8    ent_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv);
u8    ent_find_turn_target(GameApp &app, void *ent, u8 *out_id);
void  ent_draw_sparkle(GameApp &app);
u8    ent_weapon_hits_target(void *atk, void *def);

/* Tile passability, unit orders, sim tick & status bar (src/sim_orders.cpp — Task 3) */
u8            sim_tile_has_water(GameApp &app, i16 x, i16 y);
u8            sim_tile_blocked_fly(GameApp &app, i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly);
u16           orders_get_max_priority(GameApp &app, u8 party);
i16           orders_px_to_priority(GameApp &app, i16 px, u8 party);
void          orders_load_cur_tile(GameApp &app);
void          orders_flush_cur_tile(GameApp &app);
u32           sim_elapsed_ticks(GameApp &app, u32 start_tick);
void          sim_dec_byte(u8 *p);
i16           sim_missing_view_ents(GameApp &app, i16 unit_idx);
void          sim_tick_units(GameApp &app);
void          orders_focus_party(GameApp &app, u8 party, i16 flag);
void          orders_apply_to_tile(GameApp &app, TileOrderRec *order_rec);
u8            orders_get_priority_px(GameApp &app, u8 party);
void          orders_get_stance_pcts(GameApp &app, u8 party, u8 *build, u8 *train, u8 *recruit);
void          sim_tick(GameApp &app);
void          sim_on_entity_stoned(GameApp &app);
void          sim_refresh_bottom_bar(GameApp &app);

/* Unit animation table loader & unit/entity manager (src/unit_mgr.cpp — Task 3) */
AnimTable *unit_slice_anim_table(GameApp &app, u8 *pixels, const AnimSpec *specs, u16 count);
AnimTable *unit_load_anim_table(GameApp &app, i16 lbm_id, const AnimSpec *specs, u8 count, char pack_mode);
void       unit_alloc_anim_tables(GameApp &app);
void       unit_load_anims(GameApp &app, char pack_mode);
void       unit_clear_entities(GameApp &app);
void       unit_block_ent_col(GameApp &app, u16 col2);
void       unit_unmark_entities(GameApp &app);
void       unit_sync_view_entities(GameApp &app);
void       unit_promote(GameApp &app, i16 unit_idx, u8 new_type, char region_idx);
void       unit_split(GameApp &app, i16 unit_idx);
void       unit_pack_anim_table(GameApp &app, AnimTable *tbl, const AnimSpec *specs, i16 count);
void       unit_update_sel_pos(GameApp &app);
u8         unit_select_leftmost_ent(GameApp &app);
u8         unit_select_rightmost_ent(GameApp &app);
u8         unit_select_next_ent(GameApp &app);
u8         unit_select_prev_ent(GameApp &app);

/* Off-screen battle resolver, stronghold capture, rusting & disease (src/battle_offscreen.cpp — Task 3) */
i8   offscreen_unit_combat_rating(GameApp &app, i16 unit_idx);
void battle_offscreen_resolve_tile(GameApp &app, u16 first_idx);
void battle_offscreen_tick(GameApp &app, u8 *dirty_out);
u8   offscreen_stronghold_vulnerable(GameApp &app, u8 reg_idx);
void battle_offscreen_tick_events(GameApp &app);
void offscreen_try_rust_weapon(GameApp &app, i16 unit_idx);
void offscreen_on_stronghold_fallen(GameApp &app, u8 reg_idx);
void offscreen_tick_unit_disease(GameApp &app, i16 unit_idx);

/* Spell casting, lightning/beam FX, saving throws & level drain (src/spells.cpp — Task 3) */
void  spell_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
void  spell_draw_web_beam(GameApp &app, i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
u8    spell_can_cast_at(GameApp &app, void *caster, i16 target_idx);
u8    spell_roll_cast_stat(GameApp &app, void *ent, u8 stat_idx);
u8    spell_is_valid(GameApp &app, void *caster, const SpellDef *sp, i16 target_idx);
u8    spell_level_cast_check(GameApp &app, u8 level, u8 min_lvl);
u8    spell_should_cast(GameApp &app, void *caster, i16 target_idx);
u8    spell_pick(GameApp &app, void *caster);
u8    spell_begin_cast(GameApp &app, i16 caster_idx);
void  spell_step_beam(GameApp &app, i16 caster_idx, RectBuf *clip);
u8    spell_save_vs_spell_half(GameApp &app, void *ent);
u8    spell_save_vs_breath(GameApp &app, void *ent);
void  spell_resolve_hit(GameApp &app, void *atk, i16 def_idx);
void *spell_find_mass_target(GameApp &app, void *caster, u8 spell_idx, u8 max_hd, i16 *cursor);
u8    spell_saving_throw(GameApp &app, void *ent, i16 save_type);
u8    spell_unit_saving_throw(GameApp &app, void *unit, u8 save_type);
u8    spell_drain_unit_levels(GameApp &app, void *unit, u8 levels);
u8    spell_drain_levels(GameApp &app, void *atk, void *def, i16 levels);

/* Region unit command mode (src/visibility_cmd.cpp — Task 3) */
u8   cmd_handle_region_key(GameApp &app, i16 *x, i16 *y, u8 *action);
void cmd_command_region(GameApp &app, u8 party);
void cmd_set_tile_stance(GameApp &app, u8 party, i16 x, i16 y);
void cmd_apply_unit(GameApp &app, char cmd, i16 unit_idx, char *dirty_parties);

/* Combat resolution, XP/leveling, map scroll, view toggle & HUD refresh (src/combat_hud.cpp — Task 3) */
const char *combat_plural_s_alt(i16 count);
void  combat_award_kill_xp(GameApp &app, void *victim, u8 count, void *killer);
void  combat_dec_unit_count(GameApp &app, void *ent);
void  combat_dec_if_active(GameApp &app, void *ent);
void  combat_inc_unit_count(void *ent);
const char *combat_party_class_name(GameApp &app, u8 party, i16 singular);
const char *combat_is_or_are(i16 count);
void  view_update_party_ui(GameApp &app, u8 party);
void  combat_debug_draw_grids(GameApp &app);
u8    combat_kill_entity(GameApp &app, void *killer, void *victim);
void  combat_debug_petrify(GameApp &app);
void  combat_blast_spore_aoe(GameApp &app, i16 ent_idx);
void  combat_position_lunge(GameApp &app, i16 ent_idx);
u8    combat_turn_undead_target(u8 undead_hd, u8 cleric_lv);
u8    combat_turn_undead_roll(GameApp &app, u8 undead_hd, u8 cleric_lv);
u8    combat_turn_undead_destroys(u8 undead_hd, u8 cleric_lv);
u8    combat_try_turn_undead(GameApp &app, void *ent);
void  combat_debug_add_gold(GameApp &app, i16 mult);
void  combat_debug_spawn_all(GameApp &app);
void  view_rebuild_screen(GameApp &app, i16 flag);
void  view_refresh_panels(GameApp &app);
void  view_scroll_map(GameApp &app, i16 dir, i16 fast);
void  view_toggle(GameApp &app);
void  view_redraw_all(GameApp &app);
void  view_refresh_hud(GameApp &app);
void  view_init_nav_graph(GameApp &app);
void  view_disable_nav_node(GameApp &app, i16 node);
void  view_redraw_party_slider(GameApp &app, i16 party);
u8    combat_apply_damage(GameApp &app, void *atk, void *def, i16 dmg);
void  combat_cast_cure_spell(GameApp &app, void *caster, i16 target_idx);
void  combat_resolve_attack(GameApp &app, void *atk, i16 target_idx);
void  combat_finish_attack(GameApp &app, void *atk, i16 target_idx);
void  view_debug_reveal_map(GameApp &app);
u32   combat_get_monster_xp(void *unit);

/* Entity AI & battle renderer (src/battle_ai.cpp — Task 3) */
void battle_render_entities(GameApp &app);

} // namespace stronghold
