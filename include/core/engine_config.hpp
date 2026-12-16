#pragma once

/*
 * Non-UI engine diagnostics, save paths, and serialized SAVE.000 timing/dirty flags.
 */

#include <array>
#include "types.hpp"

namespace stronghold {

struct EngineConfig {
    u16                   sub_err           = 0U;
    u8                    debug_flag        = 0U;
    u8                    msg_delay         = 3U;  /* exact u8 — serialized in SAVE.000 */
    u8                    victory_msg_delay = 15U; /* exact u8 — serialized in SAVE.000 */
    u8                    hud_dirty         = 0U;  /* exact u8 — serialized in SAVE.000 */
    u8                    suppress_msgs     = 0U;
    u8                    suppress_nav_msg  = 0U;
    u8                    debug_kill_enemy  = 0U;
    u8                    debug_kill_player = 0U;
    u8                    sota_terrain_3d   = 1U;  /* non-serialized: 1 = SOTA 3D, 0 = Classic */
    u8                    enhanced_combat   = 1U;  /* non-serialized: 1 = Wave-1 Abilities, 0 = Classic */
    std::array<char, 80>  sav_dir{};
    std::array<char, 80>  sav_path{};
    std::array<char, 160> tmp_path_buf{};
    std::array<char, 64>  capitalize_buf{};
};

static_assert(sizeof(EngineConfig::msg_delay) == 1, "msg_delay must be 1 byte for SAVE.000");
static_assert(sizeof(EngineConfig::victory_msg_delay) == 1, "victory_msg_delay must be 1 byte for SAVE.000");
static_assert(sizeof(EngineConfig::hud_dirty) == 1, "hud_dirty must be 1 byte for SAVE.000");

} // namespace stronghold
