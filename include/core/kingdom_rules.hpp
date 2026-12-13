#pragma once

/*
 * KingdomRules: Pure domain/rules leaf service holding only WorldState & and
 * Rng & (dice/stat rolls, kingdom lookups, building tile/group queries, and
 * view-toggle world rule).
 */

#include "types.hpp"

namespace stronghold {

struct EngineConfig;
struct Region;
class Rng;
class WorldState;

class KingdomRules {
public:
    KingdomRules(WorldState &world, Rng &rng) noexcept
        : world_(world)
        , rng_(rng)
    {
    }

    KingdomRules(const KingdomRules &) = delete;
    KingdomRules &operator=(const KingdomRules &) = delete;
    KingdomRules(KingdomRules &&) = delete;
    KingdomRules &operator=(KingdomRules &&) = delete;

    /* Stateful / RNG-backed domain methods */
    u8   roll_dice(i16 num, i16 sides) noexcept;
    void roll_stats(Region *reg) noexcept;
    void reset_party_flags() noexcept;
    u8   pick_group_bldg(u8 group_id) noexcept;

    /* Convenience instance wrappers forwarding to static pure helpers */
    u8   find_player_region() const noexcept { return find_player_region(world_); }
    u16  get_popularity() const noexcept { return get_popularity(world_); }
    u8   tile_bldg(i16 x, i16 y) const noexcept { return tile_bldg(world_, x, y); }
    u16  tile_obj(i16 x, i16 y) const noexcept { return tile_obj(world_, x, y); }
    u8   is_clear_land(i16 x, i16 y) noexcept { return is_clear_land(world_, x, y); }
    u8   region_class(u8 reg_idx) const noexcept { return region_class(world_, reg_idx); }
    u8   can_toggle_view(const EngineConfig &config) const noexcept { return can_toggle_view(world_, config); }

    /* Pure static domain helpers (usable directly from read-only renderers) */
    static i8  wisdom_save_mod(u8 stat_val) noexcept;
    static u8  find_player_region(const WorldState &world) noexcept;
    static u16 get_popularity(const WorldState &world) noexcept;
    static u8  tile_bldg(const WorldState &world, i16 x, i16 y) noexcept;
    static u16 tile_obj(const WorldState &world, i16 x, i16 y) noexcept;
    static u8  is_clear_land(WorldState &world, i16 x, i16 y) noexcept;
    static u8  region_class(const WorldState &world, u8 reg_idx) noexcept;
    static u8  group_first_bldg(u8 group_id) noexcept;
    static u8  can_toggle_view(const WorldState &world, const EngineConfig &config) noexcept;

private:
    WorldState &world_;
    Rng        &rng_;
};

} // namespace stronghold
