#pragma once

/*
 * KingdomAI: AI strategic commander, raid dispatch, crowd dispersion, war
 * declarations, enemy wave spawner, and enemy lord/lair creation owned by
 * GameEngine.
 */

#include "types.hpp"

namespace stronghold {

class GameEngine;

class KingdomAI {
public:
    explicit KingdomAI(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    KingdomAI(const KingdomAI &) = delete;
    KingdomAI &operator=(const KingdomAI &) = delete;
    KingdomAI(KingdomAI &&) = delete;
    KingdomAI &operator=(KingdomAI &&) = delete;

    /* Strategic AI, raids, dispersion & war declarations */
    i16  find_raid_unit(u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty) const;
    i16  dispatch_raid(u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy);
    u8   find_nearest_unit(u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty) const;
    void dispatch_units(u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy);
    void add_waypoint(u8 reg_idx, u8 kind, i16 x, i16 y);
    u8   find_passable_near(i16 *x, i16 *y);
    void clear_busy_flags(u8 reg_idx);
    void strategic_tick();
    i16  count_tile_units(i16 x, i16 y, char is_enemy, u8 *has_home) const;
    void disperse_crowds();
    void on_unit_casualty(u8 reg_idx);
    static i16 monster_power(u8 unit_type) noexcept;
    void check_war_trigger(u8 reg_idx);
    void tick_war_timer(i16 reg_idx);

    /* Enemy wave spawner & lord/lair creation */
    u16  wave2_unit_count() const;
    void spawn_wave(u8 flags);
    u8   pick_monster_type(u8 tier);
    static u8 get_tier_slot(u8 monster_id) noexcept;
    u8   init_enemy_region(u8 monster_id, i16 x, i16 y);
    u8   create_enemy_lord(u8 unit_id, i16 count, char mode, u8 scatter_pct);
    void debug_spawn(i16 x, i16 y);

private:
    GameEngine &engine_;
};

} // namespace stronghold
