#pragma once

/*
 * ConstructionSim: Headless construction queue, walls, bridges, flooding,
 * visible scaffold timer sync, stronghold placement & building-slot allocator
 * owned by GameEngine.
 */

#include "types.hpp"

namespace stronghold {

class GameEngine;

class ConstructionSim {
public:
    explicit ConstructionSim(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    ConstructionSim(const ConstructionSim &) = delete;
    ConstructionSim &operator=(const ConstructionSim &) = delete;
    ConstructionSim(ConstructionSim &&) = delete;
    ConstructionSim &operator=(ConstructionSim &&) = delete;

    /* Construction queue, walls, bridges & flooding */
    void sync_visible_timers();
    u8   advance_at(i16 x, i16 y, u8 side);
    u8   tile_in_view(i16 x, i16 y) const;
    u8   edge_steep(i16 x, i16 y, u8 dir) const;
    void update_wall_tile(i16 x, i16 y);
    void finish_build(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
    void cancel_build(i16 queue_idx);
    void start_build(u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx, char flag, u8 build_time_override = 0);
    void queue_build(u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx);
    i16  find_at(i16 x, i16 y) const;
    void update_state();
    u8   check_special(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
    i16  tile_region_owner(i16 x, i16 y) const;
    i16  wrap_map_x(i16 x, i16 y) const;

    /* Stronghold placement, building slots & wave spawning */
    void spawn_undead_minion(i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode);
    void spawn_wave_unit(u8 reg_idx, i16 tx, i16 ty, i16 mode);
    void place_stronghold(char mode);
    u16  place_bldg(i16 x, i16 y, u8 bldg_id, u8 region_idx);
    u8   tile_occupied(i16 x, i16 y) const;
    u8   can_place_stronghold();

private:
    u8   left_is_wide(i16 x, i16 y) const;
    void mark_view_ents_dirty(i16 x, i16 y);
    u8   edge_has_gate(i16 x, i16 y, u8 dir) const;
    void flood_tile(i16 x, i16 y);
    u8   calc_time(u8 base_time, u8 reg_idx, i16 qidx);
    void check_site_enemy(i16 qidx);

    GameEngine &engine_;
};

} // namespace stronghold
