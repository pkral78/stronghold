#pragma once

/*
 * UnitManager: Headless unit & display-entity lifecycle, spatial occupancy
 * grid, selection cycling, and AD&D HP/XP/AC rules owned by GameEngine.
 */

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

class GameEngine;

class UnitManager {
public:
    explicit UnitManager(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    UnitManager(const UnitManager &) = delete;
    UnitManager &operator=(const UnitManager &) = delete;
    UnitManager(UnitManager &&) = delete;
    UnitManager &operator=(UnitManager &&) = delete;

    void  clear_entities();
    void  block_ent_col(u16 col2);
    void  unmark_entities();
    void  sync_view_entities();
    void  remove(u16 unit_idx);
    u8    has_friendly_guard(i16 x, i16 y) const;
    Unit *spawn(i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx);
    void  promote(i16 unit_idx, u8 new_type, char region_idx);
    void  split(i16 unit_idx);
    char *capitalize_temp(const char *src);
    static char *format_lord_name(char *dst, const char *lord);
    u8    ent_grid_valid(u8 ent_idx) const;
    i16   calc_ent_y(const DisplayEntity *ent) const;
    u8    place_entity(DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y);
    u8    add_display_entity(i16 unit_idx, i16 dir, u8 random_y);
    u8    roll_level_hp(const Unit *unit);
    u32   apply_prime_req_xp(const Unit *unit, u32 xp) const;
    u8    battle_active() const;
    void  update_sel_pos();
    u8    select_leftmost_ent();
    u8    select_rightmost_ent();
    u8    select_next_ent();
    u8    select_prev_ent();
    u16   pick_cull_unit();
    i8    calc_ac(const Unit *unit) const;

private:
    GameEngine &engine_;
};

} // namespace stronghold
