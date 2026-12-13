#pragma once

/*
 * EconomySim: Region economy, food/income formulas, morale, training,
 * AI expansion & tile visibility owned by GameEngine.
 */

#include "types.hpp"

namespace stronghold {

class GameEngine;
struct Unit;

class EconomySim {
public:
    explicit EconomySim(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    EconomySim(const EconomySim &) = delete;
    EconomySim &operator=(const EconomySim &) = delete;
    EconomySim(EconomySim &&) = delete;
    EconomySim &operator=(EconomySim &&) = delete;

    const char *region_class_name(u8 reg_idx) const;
    i16         calc_bldg_food(u8 bldg_id, u8 reg_idx, i16 x, i16 y) const;
    i16         calc_bldg_income(u8 bldg_id, u8 reg_idx, i16 x, i16 y) const;
    void        init_region_ai(u8 reg_idx);
    static i8   wrap_mod6(i8 val) noexcept;
    void        tick();
    void        expand_border(u8 reg_idx, u8 *flag_ptr);
    void        season_tick();
    u8          reveal_tile(u8 x, u8 y) const;
    u8          calc_morale(u8 reg_idx) const;

private:
    u16  halve_for_dwarf(u8 reg_idx, u16 val) const;
    i16  scale_farm(u8 reg_idx, i16 val) const;
    u8   calc_unit_cap(u8 reg_idx);
    u8   try_recruit(int unit_idx);
    void demolish_obj(int obj_idx, u8 *dirty_out, u8 reg_idx);
    u32  base_train_xp(const Unit *u) const;
    void try_equip_weapon(int unit_idx);
    void try_equip_armor(int unit_idx);
    void try_equip_shield(int unit_idx);
    static u32 scale_xp(u32 xp, int bonus_pct) noexcept;
    u8   tile_in_close_view(u8 x, u8 y) const;
    u8   can_build_tile(int x, int y);
    u8   tile_owned_safe(int x, int y, u8 reg_idx, u16 mask) const;
    u16  find_monster_upgrade(int x, int y) const;
    u16  find_forest_upgrade(int x, int y, u8 reg_idx) const;
    u8   tile_flat_safe(int x, int y, u16 mask);
    u8   dry_line_between(u8 is_monster, int x1, int y1, int x2, int y2) const;
    u8   find_active_build(int *px, int *py, u8 reg_idx, u16 mask) const;
    u8   pick_expand_tile(int *px, int *py, u8 reg_idx, u8 mode, u8 low_gold);
    u16  pick_ai_bldg(u8 reg_idx, int x, int y);

    GameEngine &engine_;
};

} // namespace stronghold
