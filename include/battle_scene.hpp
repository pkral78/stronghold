#pragma once

/*
 * Encapsulated real-time 3D viewport battle scene state: DisplayEntity pool,
 * air/ground spatial collision grids, combat/sync dirty flags, and selection.
 */

#include <array>
#include <cstddef>

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

class BattleScene {
public:
    static constexpr size_t kMaxEntities = 24U;
    static constexpr size_t kGridRows    = 10U;
    static constexpr size_t kGridCols    = 105U;

    BattleScene() = default;
    ~BattleScene() = default;

    BattleScene(const BattleScene &) = delete;
    BattleScene &operator=(const BattleScene &) = delete;
    BattleScene(BattleScene &&) = delete;
    BattleScene &operator=(BattleScene &&) = delete;

    void clear_grids() noexcept
    {
        for (auto &row : ent_grid_air) {
            row.fill(0U);
        }
        for (auto &row : ent_grid_gnd) {
            row.fill(0U);
        }
    }

    void reset() noexcept
    {
        entities.fill(DisplayEntity{});
        entity_count = 0U;
        clear_grids();
        entities_dirty     = 0U;
        ent_map_dirty      = 0U;
        ent_anim_active    = 0U;
        ent_step_flag      = 0U;
        ent_frame_skip     = 0U;
        view_ents_synced   = 0U;
        clear_ents_on_draw = 0U;
        battle_both_sides  = 0U;
        combat_dirty       = 0U;
        sel_slot           = 0U;
        sel_entity         = 0U;
        sel_ent_x          = 0;
        sel_ent_y          = 0;
    }

    std::array<DisplayEntity, kMaxEntities>          entities{};
    u8                                               entity_count = 0U;
    std::array<std::array<u8, kGridCols>, kGridRows> ent_grid_air{};
    std::array<std::array<u8, kGridCols>, kGridRows> ent_grid_gnd{};
    u8                                               entities_dirty     = 0U;
    u8                                               ent_map_dirty      = 0U;
    u8                                               ent_anim_active    = 0U;
    u8                                               ent_step_flag      = 0U;
    u8                                               ent_frame_skip     = 0U;
    u8                                               view_ents_synced   = 0U;
    u8                                               clear_ents_on_draw = 0U;
    u8                                               battle_both_sides  = 0U;
    u8                                               combat_dirty       = 0U;
    u8                                               sel_slot           = 0U;
    u8                                               sel_entity         = 0U;
    i16                                              sel_ent_x          = 0;
    i16                                              sel_ent_y          = 0;
};

} // namespace stronghold
