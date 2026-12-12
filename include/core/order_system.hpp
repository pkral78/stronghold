#pragma once

/*
 * OrderSystem: Headless tile passability, per-tile unit orders, movement,
 * combat recount, main simulation tick, fog-of-war visibility, and batch
 * unit commands owned by GameEngine.
 */

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

class GameEngine;

class OrderSystem {
public:
    explicit OrderSystem(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    OrderSystem(const OrderSystem &) = delete;
    OrderSystem &operator=(const OrderSystem &) = delete;
    OrderSystem(OrderSystem &&) = delete;
    OrderSystem &operator=(OrderSystem &&) = delete;

    /* Tile passability, unit orders & simulation tick */
    u8            tile_has_water(i16 x, i16 y) const;
    u8            tile_dry_south(i16 x, i16 y) const;
    u8            tile_slope_ok(i16 x, i16 y) const;
    u8            tile_passable(i16 x, i16 y) const;
    u8            tile_blocked(i16 x, i16 y, u8 dir, u8 is_enemy) const;
    u8            tile_blocked_fly(i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly) const;
    u16           get_max_priority(u8 party) const;
    i16           px_to_priority(i16 px, u8 party);
    void          clear_all();
    TileOrderRec *find_for_tile(i16 x, i16 y);
    void          load_cur_tile();
    void          flush_cur_tile();
    u32           elapsed_ticks(u32 start_tick) const;
    static void   dec_byte(u8 *p) noexcept;
    i16           missing_view_ents(i16 unit_idx) const;
    void          update_region_unit(i16 x, i16 y, u8 reg_idx, u8 *dirty_arr);
    void          update_unit_order(i16 unit_idx, i16 tx, i16 ty, void *dirty_arr);
    void          recount_units();
    void          tick_units();
    void          apply_to_tile(TileOrderRec *order_rec);
    u8            get_priority_px(u8 party);
    void          get_stance_pcts(u8 party, u8 *build, u8 *train, u8 *recruit) const;
    static void   calc_stance_pcts(const TileOrderRec *order_rec, u8 party,
                                   u8 *build, u8 *train, u8 *recruit) noexcept;
    void          on_unit_exit_view(Unit *unit, u8 dir);
    void          tick();
    void          on_entity_stoned();
    void          sum_view_power(u32 *friendly_out, u32 *enemy_out) const;
    void          sum_ent_hp(u32 *friendly_out, u32 *enemy_out) const;

    /* Visibility & batch unit commands */
    i16           bldg_sight_radius(i16 tile_def_idx) const;
    void          clear_mode();
    void          set_tile_stance(u8 party, i16 x, i16 y);
    void          apply_unit(char cmd, i16 unit_idx, char *dirty_parties);

private:
    u8 find_nearest_unit(u16 *out_idx, i16 mode, char reg_idx, i16 tx, i16 ty) const;
    u8 find_furthest_assigned(u16 *out_idx, char reg_idx, i16 tx, i16 ty) const;
    u8 check_exit_dir(i16 *px, i16 y, u8 dir, u8 is_enemy) const;

    GameEngine &engine_;
};

} // namespace stronghold
