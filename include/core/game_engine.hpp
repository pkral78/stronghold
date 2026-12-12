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
    SaveSerializer      &saves() noexcept { return saves_; }
    const SaveSerializer &saves() const noexcept { return saves_; }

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
    SaveSerializer      saves_{*this};

    std::array<std::string, kTempStrSlots> temp_strings_{};
    u8                                     temp_str_idx_ = 0U;
};

} // namespace stronghold
