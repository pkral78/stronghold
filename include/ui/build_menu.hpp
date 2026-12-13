#pragma once

/*
 * build_menu.hpp: Building placement menus, type selector, region gold/funds,
 *                 bridge/wall terrain queries, and text fitting.
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class BuildMenu {
public:
    explicit BuildMenu(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~BuildMenu() = default;

    BuildMenu(const BuildMenu &) = delete;
    BuildMenu &operator=(const BuildMenu &) = delete;
    BuildMenu(BuildMenu &&) = delete;
    BuildMenu &operator=(BuildMenu &&) = delete;

    /* Building type selector & buildability checks (src/ui/build_select.cpp) */
    u8   can_build_type(u8 bldg_id, u8 reg_idx);
    void sort_menu(i16 *ids, char **labels, i16 count, u8 reg_idx);
    u8   check_bldg_owner(u8 group_id, u8 reg_idx);
    void run_select_menu(u8 reg_idx);

    /* Building placement menus, region gold/funds & terrain queries (src/ui/build_menu.cpp) */
    u8   elev_blocked(i16 x, i16 y);
    i16  next_party_on_tile(i16 min_reg, i16 xm, i16 y, u16 *out_unit);
    u8   find_builder_party(i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg);
    u8   choose_party(i16 x, i16 y, u16 *unit_ptr);
    u8   tile_is_water_or_bridge(i16 x, i16 y);
    u8   tile_is_deep_water(i16 x, i16 y);
    u8   tile_has_any_water(i16 x, i16 y);
    u8   check_bridge_placement(u8 bldg_id, i16 x, i16 y);
    u32  get_region_fund(u8 reg_idx);
    i16  get_fund_pct(u8 reg_idx);
    i32  get_avail_gold(u8 reg_idx);
    void spend_gold(u8 reg_idx, u32 amount);
    u8   next_outpost_rank();
    u8   arena_exists(u8 bldg_id);
    void open(i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi);
    u8   roll_excavate(i16 unit_idx);
    void excavate(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
    void forest(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
    u8   find_bldg_origin(i16 *x_ptr);
    u8   tile_water_class(i16 x, i16 y);
    u8   click_viewport(i16 x, i16 y);
    u8   is_player_region(u8 reg_idx);
    u8   wall_water_blocked(u8 mode, i16 x, i16 y);

    static u8          is_plural_people(i16 count) noexcept;
    static u8          scale_eighth(u8 a, u8 b) noexcept;
    static const char *income_label(i16 val) noexcept;
    static const char *fit_text(char *dst, const char *src, void *font, i16 max_w, i16 mode);

private:
    UiController &ui_;
};

} // namespace stronghold
