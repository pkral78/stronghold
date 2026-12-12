#pragma once

/*
 * SpellSystem: Headless spell validation, casting, beam state stepping,
 * D&D saving throws, and undead level drain owned by GameEngine.
 */

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

class GameEngine;
struct BattleEntityDrawCmd;

class SpellSystem {
public:
    explicit SpellSystem(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    SpellSystem(const SpellSystem &) = delete;
    SpellSystem &operator=(const SpellSystem &) = delete;
    SpellSystem(SpellSystem &&) = delete;
    SpellSystem &operator=(SpellSystem &&) = delete;

    u8             can_cast_at(const DisplayEntity *caster, i16 target_idx) const;
    u8             roll_cast_stat(const DisplayEntity *ent, u8 stat_idx);
    u8             is_valid(const DisplayEntity *caster, const SpellDef *sp, i16 target_idx);
    u8             level_cast_check(u8 level, u8 min_lvl);
    u8             should_cast(const DisplayEntity *caster, i16 target_idx);
    u8             pick(const DisplayEntity *caster);
    u8             begin_cast(i16 caster_idx);
    void           step_beam(i16 caster_idx, BattleEntityDrawCmd *cmd);
    u8             save_vs_spell_half(const DisplayEntity *ent);
    u8             save_vs_breath(const DisplayEntity *ent);
    void           resolve_hit(DisplayEntity *atk, i16 def_idx);
    DisplayEntity *find_mass_target(const DisplayEntity *caster, u8 spell_idx, u8 max_hd, i16 *cursor);
    u8             saving_throw(const DisplayEntity *ent, i16 save_type);
    u8             unit_saving_throw(const Unit *unit, u8 save_type);
    u8             drain_unit_levels(Unit *unit, u8 levels);
    u8             drain_levels(DisplayEntity *atk, DisplayEntity *def, i16 levels);

private:
    GameEngine &engine_;
};

} // namespace stronghold
