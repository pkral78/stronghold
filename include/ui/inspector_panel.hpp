#pragma once

/*
 * inspector_panel.hpp: 3D viewport tile/building inspector, F5..F8 tabs & stronghold looting.
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class InspectorPanel {
public:
    explicit InspectorPanel(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~InspectorPanel() = default;

    InspectorPanel(const InspectorPanel &) = delete;
    InspectorPanel &operator=(const InspectorPanel &) = delete;
    InspectorPanel(InspectorPanel &&) = delete;
    InspectorPanel &operator=(InspectorPanel &&) = delete;

    void debug_expand_all();
    void open_tab(i16 tab);
    i16  arena_bonus_pct();
    void inspect_bldg(u8 slot, u8 *dirty_ptr, i16 unit_idx, i16 map_x, i16 map_y, u8 multi);
    void loot_stronghold(u8 fallen_reg, i16 unit_idx);
    u8   bldg_needs_guard(i16 tile_idx);

private:
    UiController &ui_;
};

} // namespace stronghold
