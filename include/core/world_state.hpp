#pragma once

/*
 * Encapsulated persistent world, map, unit, region, order, economy, and
 * construction-queue state with RAII storage for map grids and Regions.
 */

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

class WorldState {
public:
    static constexpr i16    kMapWidth         = 148; /* 0x94 */
    static constexpr i16    kMapHeight        = 60;  /* 0x3C */
    static constexpr size_t kMapSize          = static_cast<size_t>(kMapWidth) * static_cast<size_t>(kMapHeight); /* 8880 */
    static constexpr size_t kMaxTileDefs      = 1200U; /* 0x4B0 */
    static constexpr size_t kMaxUnits         = 600U;
    static constexpr size_t kMaxRegions       = 80U;
    static constexpr size_t kMaxTileOrders    = 300U;
    static constexpr size_t kMaxBuildQueue    = 50U;
    static constexpr size_t kPathfindGridSize = 0x6541U;

    /* Enemy-spawn & difficulty parameter table (indices 7, 15, 23, 31 serialized in SAVE.000) */
    static constexpr std::array<u8, 44> kDefaultSpawnParams = {
        5, 7, 7, 0, 2, 3, 5, 5, 1, 3, 4, 0, 1, 2, 4, 3,
        0, 2, 2, 0, 0, 1, 2, 2, 0, 1, 2, 0, 1, 3, 4, 4,
        3, 5, 7, 7, 0, 5, 9, 0, 4, 8, 255, 255
    };

    WorldState()
    {
        alloc();
    }

    ~WorldState() = default;

    WorldState(const WorldState &) = delete;
    WorldState &operator=(const WorldState &) = delete;
    WorldState(WorldState &&) = delete;
    WorldState &operator=(WorldState &&) = delete;

    void init_tile_defs() noexcept
    {
        for (size_t i = 0; i < 0xF8U && i < tile_defs.size(); i++) {
            tile_defs[i].bldg_id    = static_cast<u8>(i);
            tile_defs[i].condition  = 0xFFU;
            tile_defs[i].region_idx = 0xFFU;
        }
    }

    void alloc()
    {
        tile_defs.assign(kMaxTileDefs, TileDef{});
        init_tile_defs();
        tile_def_count = 0xF8U;

        map_objs.assign(kMapSize, 0U);
        map_flags.assign(kMapSize, 0U);
        map_elev.assign(kMapSize, 0);
        units.assign(kMaxUnits, Unit{});
        pathfind_grid.assign(kPathfindGridSize, 0U);

        reset_session();
        game_unsaved = 0U;
    }

    void clear_units() noexcept
    {
        unit_count = 0U;
    }

    /* RAII cleanup of session-allocated Region records */
    void reset_session() noexcept
    {
        for (auto &r : regions) {
            r.reset();
        }
        region_count = 0U;
    }

    Region *region(size_t idx) const noexcept
    {
        return regions[idx].get();
    }

    u8 get_elev(i16 x, i16 y) const noexcept
    {
        if (x >= 0 && x < kMapWidth && y >= 0 && y < kMapHeight) {
            return static_cast<u8>(map_elev[static_cast<size_t>(y) * static_cast<size_t>(kMapWidth) + static_cast<size_t>(x)]);
        }
        return 0U;
    }

    void set_elev(i16 x, i16 y, u8 val) noexcept
    {
        if (x >= 0 && x < kMapWidth && y >= 0 && y < kMapHeight) {
            map_elev[static_cast<size_t>(y) * static_cast<size_t>(kMapWidth) + static_cast<size_t>(x)] = static_cast<i8>(val);
        }
    }

    u8 get_water_mask(i16 x, i16 y) const noexcept
    {
        if (x >= 0 && x < kMapWidth && y >= 0 && y < kMapHeight) {
            return static_cast<u8>(map_flags[static_cast<size_t>(y) * static_cast<size_t>(kMapWidth) + static_cast<size_t>(x)] & 3U);
        }
        return 0U;
    }

    /* Map grids & generation state */
    u32                  world_seed     = 0U;
    u8                   world_id       = 0U;
    u8                   difficulty     = 0U;
    i16                  map_seed_x     = 0;
    i16                  map_seed_y     = 0;
    u8                   river_count    = 0U;
    std::vector<i8>      map_elev;       /* 148 * 60 = 8880 bytes (0x22B0) */
    std::vector<u16>     map_flags;      /* 148 * 60 = 8880 u16s (0x4560 bytes) */
    std::vector<u16>     map_objs;       /* 148 * 60 = 8880 u16s (0x4560 bytes) */
    std::vector<TileDef> tile_defs;      /* 1200 entries */
    u16                  tile_def_count = 0U;
    std::vector<u8>      pathfind_grid;  /* 0x6541 bytes */
    u16                  path_fail_cnt  = 0U;
    u16                  path_req_cnt   = 0U;

    /* Simulation clock, seasons & campaign state */
    u32                  sim_tick_count    = 0U;
    u32                  sim_last_tick     = 0U;
    u16                  game_day          = 0U;
    u16                  game_year         = 0U;
    u8                   cur_season        = 0U;
    u16                  season_day        = 0U;
    u8                   season_idx        = 0U;
    u8                   econ_tick_timer   = 0U;
    u8                   season_tick_timer = 0U;
    u8                   ai_tick_timer     = 0U;
    u8                   paused            = 0U;
    u8                   pass_time_flag    = 0U;
    u8                   force_season_flag = 0U;
    u8                   game_in_progress  = 0U;
    u8                   game_started      = 0U;
    u8                   game_unsaved      = 0U;
    u8                   loading_flag      = 0U;
    u16                  events_dirty      = 0U;
    u16                  monster_threat    = 0U;
    u8                   enemy_wave        = 0U;
    u16                  enemies_defeated  = 0U;
    u16                  victory_recorded  = 0U;
    std::array<u8, 2>    enemy_tier_defeated{};
    std::array<u8, 44>   spawn_params      = kDefaultSpawnParams;
    u8                   growth_promotions = 0U;
    i16                  promo_reentry     = 0;

    /* Units & lord rolling */
    std::vector<Unit>    units;          /* 600 entries */
    u16                  unit_count     = 0U;
    u8                   units_dirty    = 0U;
    u32                  lord_roll_seed = 0U;

    /* Regions & player parties */
    std::array<std::unique_ptr<Region>, kMaxRegions> regions{};
    u8                   region_count       = 0U;
    std::array<i8, 5>    party_exists{};
    u8                   max_party_members  = 0U;
    u8                   player_party_count = 0U;
    u8                   pending_place_reg  = 0U;
    i16                  spawn_x            = 0;
    i16                  spawn_y            = 0;

    /* Tile orders & tactical stances */
    TileOrderRec         default_stance{
        0, 0,
        { 28, 28, 28, 28, 28 },
        { 14, 14, 14, 14, 14 },
        {  0,  0,  0,  0,  0 }
    };
    TileOrderRec         cur_stance{};
    std::array<TileOrderRec, kMaxTileOrders> tile_orders{};
    u16                  tile_order_count   = 0U;
    u16                  tile_order_cur_idx = 0U;
    u16                  focus_last_prio    = 0U;
    u16                  focus_max_prio     = 0U;

    /* Economy, outposts & construction queue */
    i32                  common_fund       = 0;
    u16                  econ_unit_cursor  = 0U;
    u16                  player_bldg_count = 0U;
    std::array<u16, 5>   outpost_objs{};
    u16                  outpost_count     = 0U;
    u8                   has_xp_bldg       = 0U;

    std::array<BuildQueueEntry, kMaxBuildQueue> build_queue{};
    u16                  build_queue_count = 0U;
    u32                  build_last_tick   = 0U;
    u8                   last_build_reg    = 0xFFU;
    u16                  tile_bldg_stage   = 0U;
    u16                  flat_fail_reason  = 0U;
};

} // namespace stronghold
