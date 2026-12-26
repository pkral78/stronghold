#pragma once

/*
 * BattleSim: Headless real-time battle AI, entity targeting/collision/depth
 * sort, D&D combat rules (turn undead, cure spells, XP/leveling), and
 * off-screen battle/stronghold-capture simulation owned by GameEngine.
 */

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

class GameEngine;

class BattleSim {
public:
    explicit BattleSim(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    BattleSim(const BattleSim &) = delete;
    BattleSim &operator=(const BattleSim &) = delete;
    BattleSim(BattleSim &&) = delete;
    BattleSim &operator=(BattleSim &&) = delete;

    /* Real-time battle AI, collision & BattleFrameSnapshot capture */
    u8   ent_collides(const DisplayEntity *ent) const;
    u8   col_blocked(i16 col) const;
    void mark_ent_grid(u8 ent_id, const DisplayEntity *ent);
    u8   update_ent_screen(DisplayEntity *ent);
    void step_entities();

    /* Battle entity targeting, movement, collision grid & depth sort */
    u8   any_anim_active() const;
    static constexpr i16 clamp_x(i16 x) noexcept
    {
        if (x < 0) return 0;
        if (x > 210) return 210;
        return x;
    }
    u8   ent_is_blocked(const DisplayEntity *ent) const;
    static u8 target_nonzero(const u8 *p) noexcept;
    u8   find_attack_target(const DisplayEntity *ent, u8 *out_id) const;
    u8   find_heal_target(const DisplayEntity *ent, u8 *out_id, char self_idx) const;
    u8   find_nearest_enemy(const DisplayEntity *ent, i16 *dx_s, i16 *dy_s, u16 *dist) const;
    void reset_anim(DisplayEntity *ent);
    void clear_state(DisplayEntity *ent);
    void end_attack(DisplayEntity *ent);
    static const char *format_unit_title(const DisplayEntity *ent, char *dst);
    i8   get_stat_mod(u8 reg_idx, u8 stat_id) const;
    static i8 get_unit_weapon_bonus(const Unit *unit) noexcept;
    static i8 get_weapon_bonus(const DisplayEntity *ent) noexcept;
    static i8 get_ac_bonus(const Unit *unit) noexcept;
    static i8 get_armor_bonus(const DisplayEntity *ent) noexcept;
    static u8 can_act(const DisplayEntity *ent) noexcept;
    static u8 facing_other(const DisplayEntity *other, const DisplayEntity *ent) noexcept;
    bool move_entity_clamped(DisplayEntity *e, u8 ent_idx, i16 target_x, bool can_pass_units);
    void step_projectile(DisplayEntity *ent, const AnimSpec *spec, i8 frame_dx);
    static void step_fx(DisplayEntity *ent);
    static void refresh_fx(DisplayEntity *ent) noexcept;
    void reorder_grid(i16 old_idx, i16 new_idx);
    void clear_from_grid(i16 ent_id);
    void shift_grid(i16 min_id);
    u8   sort_depth(i16 ent_idx);
    void notify_unit_moved(const Unit *unit);
    static u8 cleric_turn_rank(u8 level) noexcept;
    static u8 can_turn_undead_hd(u8 undead_hd, u8 cleric_lv) noexcept;
    u8   find_turn_target(DisplayEntity *ent, u8 *out_id);
    static u8 weapon_hits_target(const DisplayEntity *atk, const DisplayEntity *def) noexcept;

    /* D&D combat rules, turn undead, cure spells, XP & leveling */
    static const char *plural_s(i16 count) noexcept;
    static const char *plural_s_alt(i16 count) noexcept;
    static const char *is_or_are(i16 count) noexcept;
    const char *party_class_name(u8 party, i16 singular) const;
    void level_up_unit(Unit *unit);
    void award_kill_xp(const Unit *victim, u8 count, Unit *killer);
    void dec_unit_count(DisplayEntity *ent);
    void dec_if_active(DisplayEntity *ent);
    static void inc_unit_count(DisplayEntity *ent) noexcept;
    void remove_entity(i16 ent_idx, i16 flag);
    u8   kill_entity(DisplayEntity *killer, DisplayEntity *victim);
    void blast_spore_aoe(i16 ent_idx);
    void position_lunge(i16 ent_idx);
    static u8 turn_undead_target(u8 undead_hd, u8 cleric_lv) noexcept;
    u8   turn_undead_roll(u8 undead_hd, u8 cleric_lv);
    static u8 turn_undead_destroys(u8 undead_hd, u8 cleric_lv) noexcept;
    u8   try_turn_undead(DisplayEntity *ent);
    u8   apply_damage(DisplayEntity *atk, DisplayEntity *def, i16 dmg, bool is_instant_kill = false);
    void cast_cure_spell(DisplayEntity *caster, i16 target_idx);
    void resolve_attack(DisplayEntity *atk, i16 target_idx);
    void finish_attack(DisplayEntity *atk, i16 target_idx);
    static u32 get_monster_xp(const Unit *unit) noexcept;

    /* Off-screen battle resolver, stronghold capture, rusting & disease */
    static constexpr i16 tile_to_map_x(i16 x) noexcept
    {
        return static_cast<i16>((x + 2) & ~3);
    }
    void reset_world_sim();
    i8   unit_combat_rating(i16 unit_idx) const;
    void resolve_offscreen_tile(u16 first_idx);
    void offscreen_tick(u8 *dirty_out);
    u8   stronghold_vulnerable(u8 reg_idx) const;
    void offscreen_tick_events();
    void try_rust_weapon(i16 unit_idx);
    void on_stronghold_fallen(u8 reg_idx);
    void tick_unit_disease(i16 unit_idx);
    u8   has_defenders_in_view(i16 x, i16 y, u8 side) const;

private:
    void check_morale_on_loss(u8 victim_side, DisplayEntity *victim,
                              bool trigger_first_loss = true,
                              bool exclude_victim = false);
    void resolve_single_weapon_attack(DisplayEntity *atk, i16 target_idx,
                                      i32 dmg_pct, bool allow_followup);
    u8   is_fleeing(const DisplayEntity *e) const;
    u8   find_spell_target(const DisplayEntity *e, u8 *out_id) const;
    u8   find_melee_target(const DisplayEntity *e, u8 *out_id) const;
    void think_entity(DisplayEntity *e, u8 ent_idx);

    GameEngine &engine_;
};

} // namespace stronghold
