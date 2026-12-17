#pragma once

/*
 * GameEngine: Single OOP facade and root owner for headless core simulation
 * (isolated Rng, EngineConfig, WorldState, BattleScene, BattleFrameSnapshot,
 * and rotating temp string ring).
 */

#include <array>
#include <cstdarg>
#include <cstddef>
#include <string>

#include "types.hpp"
#include "i_file_system.hpp"
#include "game_types.hpp"
#include "rng.hpp"
#include "engine_config.hpp"
#include "game_events.hpp"
#include "view_query.hpp"
#include "world_state.hpp"
#include "battle_scene.hpp"
#include "save_serializer.hpp"
#include "kingdom_rules.hpp"
#include "world_generator.hpp"
#include "pathfinder.hpp"
#include "unit_manager.hpp"
#include "construction_sim.hpp"
#include "economy_sim.hpp"
#include "kingdom_ai.hpp"
#include "spell_system.hpp"
#include "battle_sim.hpp"
#include "ability_system.hpp"
#include "order_system.hpp"
#include "season_victory_sim.hpp"

namespace stronghold {

class GameEngine {
public:
    static constexpr size_t kTempStrSlots = 8U;

    GameEngine(IFileSystem &fs, IFatalHandler &fatal,
               IGameEvents &events, const IViewQuery &view);
    ~GameEngine() = default;

    GameEngine(const GameEngine &) = delete;
    GameEngine &operator=(const GameEngine &) = delete;
    GameEngine(GameEngine &&) = delete;
    GameEngine &operator=(GameEngine &&) = delete;

    /* Read-only accessors for renderers and observers */
    const WorldState          &world() const noexcept { return world_; }
    const BattleScene         &battle() const noexcept { return battle_; }
    const EngineConfig        &config() const noexcept { return config_; }
    const BattleFrameSnapshot &last_battle_snapshot() const noexcept { return last_battle_snapshot_; }

    /* Mutable accessors for core services */
    WorldState          &world_mut() noexcept { return world_; }
    BattleScene         &battle_mut() noexcept { return battle_; }
    EngineConfig        &config_mut() noexcept { return config_; }
    BattleFrameSnapshot &battle_snapshot_mut() noexcept { return last_battle_snapshot_; }
    Rng                 &rng() noexcept { return rng_; }
    SaveSerializer        &saves() noexcept { return saves_; }
    const SaveSerializer  &saves() const noexcept { return saves_; }
    KingdomRules          &kingdom() noexcept { return kingdom_; }
    const KingdomRules    &kingdom() const noexcept { return kingdom_; }
    WorldGenerator        &world_gen() noexcept { return world_gen_; }
    const WorldGenerator  &world_gen() const noexcept { return world_gen_; }
    Pathfinder            &pathfinder() noexcept { return pathfinder_; }
    const Pathfinder      &pathfinder() const noexcept { return pathfinder_; }
    UnitManager           &units() noexcept { return units_; }
    const UnitManager     &units() const noexcept { return units_; }
    ConstructionSim       &construction() noexcept { return construction_; }
    const ConstructionSim &construction() const noexcept { return construction_; }
    EconomySim            &economy() noexcept { return economy_; }
    const EconomySim      &economy() const noexcept { return economy_; }
    KingdomAI             &ai() noexcept { return ai_; }
    const KingdomAI       &ai() const noexcept { return ai_; }
    SpellSystem           &spells() noexcept { return spells_; }
    const SpellSystem     &spells() const noexcept { return spells_; }
    BattleSim             &battle_sim() noexcept { return battle_sim_; }
    const BattleSim       &battle_sim() const noexcept { return battle_sim_; }
    AbilitySystem         &abilities() noexcept { return abilities_; }
    const AbilitySystem   &abilities() const noexcept { return abilities_; }
    OrderSystem           &orders() noexcept { return orders_; }
    const OrderSystem     &orders() const noexcept { return orders_; }
    SeasonVictorySim      &seasons() noexcept { return seasons_; }
    const SeasonVictorySim &seasons() const noexcept { return seasons_; }

    /* Injected platform/observer interfaces */
    IFileSystem      &fs() noexcept { return fs_; }
    IFatalHandler    &fatal() noexcept { return fatal_; }
    IGameEvents      &events() noexcept { return events_; }
    const IViewQuery &view() const noexcept { return view_; }

    [[noreturn]] void fatal_error(int err);

    /* Core PRNG & rotating temp string ring */
    u16   rand_range(i16 max_val);
    void  sync_camera_rng();
#if defined(__GNUC__) || defined(__clang__)
    [[gnu::format(printf, 2, 3)]]
#endif
    char *fmt_temp(const char *fmt, ...);
    char *vfmt_temp(const char *fmt, va_list ap);
    void  flush_temp_strings();

    /* High-level simulation, session, battle, and camera commands */
    void new_game();
    void new_game(u32 seed);
    void reset_session();
    void step_simulation();
    void sync_and_step_battle();
    void set_blocked_wall_columns(const i16 *cols, u8 count);
    void compute_default_wall_columns();
    void set_camera_tile(i16 map_x, i16 map_y);
    bool pan_camera(i16 dir, bool fast);
    void sync_sim_clock();
    void dismiss_battle_entity(i16 ent_idx, i16 flag = 0);
    u8   set_tile_bldg_debug(i16 step);
    bool consume_clear_ents_on_draw();

private:
    IFileSystem        &fs_;
    IFatalHandler      &fatal_;
    IGameEvents        &events_;
    const IViewQuery   &view_;

    Rng                 rng_{};
    EngineConfig        config_{};
    WorldState          world_{};
    BattleScene         battle_{};
    BattleFrameSnapshot last_battle_snapshot_{};
    std::array<std::string, kTempStrSlots> temp_strings_{};
    u8                                     temp_str_idx_ = 0U;

    SaveSerializer      saves_{*this};
    KingdomRules        kingdom_{world_, rng_};
    WorldGenerator      world_gen_{*this};
    Pathfinder          pathfinder_{*this};
    UnitManager         units_{*this};
    ConstructionSim     construction_{*this};
    EconomySim          economy_{*this};
    KingdomAI           ai_{*this};
    SpellSystem         spells_{*this};
    BattleSim           battle_sim_{*this};
    AbilitySystem       abilities_{*this};
    OrderSystem         orders_{*this};
    SeasonVictorySim    seasons_{*this};
};

} // namespace stronghold
