#pragma once

/*
 * Encapsulated real-time 3D viewport battle scene state: DisplayEntity pool,
 * air/ground spatial collision grids, combat/sync dirty flags, and selection.
 */

#include <array>
#include <cstddef>

#include "types.hpp"
#include "game_types.hpp"
#include "grid2d.hpp"

namespace stronghold {

/* Pre-mutation per-entity draw record captured during BattleSim::step() */
struct BattleEntityDrawCmd {
    u8  unit_type       = 0U;
    u8  anim_variant    = 0U;
    u8  frame_idx       = 0U;
    u16 frame_num       = 0U;
    i16 screen_x        = 0;
    i16 screen_y        = 0;
    u8  facing          = 0U;
    u8  is_flying       = 0U;
    u8  state           = 0U;
    u8  flee_state      = 0U;
    u8  action_timer    = 0U;
    u16 status_flags    = 0U;
    u8  fx_id           = 0U;
    u8  fx_frame        = 0U;
    u8  fx_flip         = 0U;
    u8  spell_id        = 0U;
    u8  proj_frame      = 0xFFU;
    i16 proj_x          = 0;
    u8  proj_y          = 0U;
    u8  proj_facing     = 0U;
    u8  beam_flip       = 0U;
    u8  target_idx      = 0xFFU;
    i16 target_screen_x = 0;
    i16 target_screen_y = 0;
    i16 target_anchor_y = 0;
    u8  hit_flash       = 0U;
    u8  clash_spark     = 0U;
    i16 clash_x         = 0;
    i16 clash_y         = 0;
    u8  fx_spell_id       = 0U;
    u8  heal_glow         = 0U;
    u8  ability_id        = 0U;
    u8  ability_frame     = 0U;
    u8  buff_flags        = 0U;
    u8  ability_vfx       = 0U;
    u8  ability_vfx_timer = 0U;
    u8  ability_vfx_count = 0U;
    i16 ability_vfx_x[3]  = { 0, 0, 0 };
    i16 ability_vfx_y[3]  = { 0, 0, 0 };
    u16 vfx_uid           = 0U;
    u8  combat_cue        = 0U;
    u8  combat_cue_timer  = 0U;
};

inline constexpr size_t kMaxBattleEntities = 48U;

/* Read-only battle frame snapshot consumed by EntityRenderer::draw() */
struct BattleFrameSnapshot {
    std::array<BattleEntityDrawCmd, kMaxBattleEntities> cmds{};
    u8   count          = 0U;
    bool sparkle_active = false;
    i16  sparkle_x      = 0;
    i16  sparkle_y      = 0;
};

class BattleScene {
public:
    static constexpr size_t kMaxEntities = kMaxBattleEntities;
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
        ent_grid_air.fill(0U);
        ent_grid_gnd.fill(0U);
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
        enemy_ability_global_cd = 0U;
        next_vfx_uid            = 1U;
        morale_first_loss[0]    = 0U;
        morale_first_loss[1]    = 0U;
    }

    u16 alloc_vfx_uid() noexcept
    {
        const u16 uid = (next_vfx_uid == 0U) ? 1U : next_vfx_uid;
        next_vfx_uid = static_cast<u16>(uid + 1U);
        if (next_vfx_uid == 0U) {
            next_vfx_uid = 1U;
        }
        return uid;
    }

    std::array<DisplayEntity, kMaxEntities>     entities{};
    u8                                          entity_count = 0U;
    FixedGrid2D<u8, kGridCols, kGridRows>       ent_grid_air{};
    FixedGrid2D<u8, kGridCols, kGridRows>       ent_grid_gnd{};
    u8                                               entities_dirty     = 0U;
    u8                                               ent_map_dirty      = 0U;
    u8                                               ent_anim_active    = 0U;
    u8                                               ent_step_flag      = 0U;
    u8                                               ent_frame_skip     = 0U;
    u8                                               view_ents_synced   = 0U;
    u8                                               enemy_ability_global_cd = 0U;
    u8                                               morale_first_loss[2]    = { 0U, 0U };
    u16                                              next_vfx_uid       = 1U;
    u8                                               clear_ents_on_draw = 0U;
    u8                                               battle_both_sides  = 0U;
    u8                                               combat_dirty       = 0U;
    u8                                               sel_slot           = 0U;
    u8                                               sel_entity         = 0U;
    i16                                              sel_ent_x          = 0;
    i16                                              sel_ent_y          = 0;
};

} // namespace stronghold
