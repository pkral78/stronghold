/*
 * game_engine.cpp: GameEngine facade — isolated simulation PRNG, rotating
 *                  temp string ring, fatal-error forwarding, and high-level
 *                  headless simulation/battle/camera command entrypoints.
 */
#include <cstdarg>
#include <cstdio>
#include <iterator>

#include "sim.hpp"

namespace stronghold {

GameEngine::GameEngine(IFileSystem &fs, IFatalHandler &fatal,
                       IGameEvents &events, const IViewQuery &view)
    : fs_(fs)
    , fatal_(fatal)
    , events_(events)
    , view_(view)
{
}

[[noreturn]] void GameEngine::fatal_error(int err)
{
    fatal_.fatal_error(err);
    throw GameExit{ err };
}

u16 GameEngine::rand_range(i16 max_val)
{
    return rng_.range(static_cast<u16>(max_val));
}

void GameEngine::sync_camera_rng()
{
    rng_.seed(static_cast<u32>(static_cast<i32>(world_.map_seed_x) +
                               static_cast<i32>(world_.map_seed_y) * 256));
    for (int i = 0; i < 256; i++) {
        (void)rng_.next_byte();
    }
}

char *GameEngine::vfmt_temp(const char *fmt, va_list ap)
{
    char buf[256];
    buf[0] = '\0';
    temp_str_idx_ = static_cast<u8>((temp_str_idx_ + 1U) & 7U);
    (void)std::vsnprintf(buf, sizeof(buf), fmt, ap);
    temp_strings_[temp_str_idx_] = buf;
    return temp_strings_[temp_str_idx_].data();
}

char *GameEngine::fmt_temp(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *slot = vfmt_temp(fmt, ap);
    va_end(ap);
    return slot;
}

void GameEngine::flush_temp_strings()
{
    for (auto &s : temp_strings_) {
        s.clear();
    }
}

void GameEngine::new_game()
{
    world_new_game(*this);
}

void GameEngine::new_game(u32 seed)
{
    world_.world_seed = seed;
    rng_.seed(seed);
    world_new_game(*this);
}

void GameEngine::reset_session()
{
    world_reset_session(*this);
}

void GameEngine::step_simulation()
{
    sim_tick(*this);
}

void GameEngine::sync_and_step_battle()
{
    if (battle_.entities_dirty != 0U) {
        unit_sync_view_entities(*this);
        battle_.entities_dirty = 0U;
    }
    battle_step_entities(*this);
    if (ent_any_anim_active(*this) != 0U) {
        battle_.ent_anim_active = 1U;
    }
}

void GameEngine::set_blocked_wall_columns(const i16 *cols, u8 count)
{
    if (cols == nullptr) {
        return;
    }
    for (u8 i = 0U; i < count; i++) {
        if (cols[i] >= 0) {
            unit_block_ent_col(*this, static_cast<u16>(cols[i]));
        }
    }
}

void GameEngine::compute_default_wall_columns()
{
    i16 cols[8];
    u8 count = 0U;

    /* Row 0 classic isometric columns (-2..+2) project to x1 - 12 = 105 + col * 48 */
    for (i16 col = -2; col <= 2; col++) {
        const i16 mx = static_cast<i16>(world_.map_seed_y + col);
        const i16 my = world_.map_seed_x;
        if (mx < 0 || mx >= WorldState::kMapWidth ||
            my < 0 || my >= WorldState::kMapHeight) {
            continue;
        }
        const u16 tile_idx = world_.map_objs[static_cast<size_t>(mx) * 60U + static_cast<size_t>(my)];
        if (tile_idx < world_.tile_defs.size()) {
            const u8 bldg = world_.tile_defs[tile_idx].bldg_id;
            if (bldg < std::size(kBldgDefs) && (kBldgDefs[bldg].wall_flags & 2U) != 0U) {
                const i16 col2 = static_cast<i16>(105 + col * 48);
                if (col2 >= 0 && count < 8U) {
                    cols[count++] = col2;
                }
            }
        }
    }
    set_blocked_wall_columns(cols, count);
}

void GameEngine::set_camera_tile(i16 map_x, i16 map_y)
{
    if (map_x < 0) {
        map_x = 0;
    } else if (map_x >= WorldState::kMapWidth) {
        map_x = static_cast<i16>(WorldState::kMapWidth - 1);
    }
    if (map_y < 0) {
        map_y = 0;
    } else if (map_y >= WorldState::kMapHeight) {
        map_y = static_cast<i16>(WorldState::kMapHeight - 1);
    }
    world_.map_seed_y = map_x;
    world_.map_seed_x = map_y;
}

bool GameEngine::pan_camera(i16 dir, bool fast)
{
    u8 d = static_cast<u8>(dir);
    if (fast) {
        switch (d) {
        case 0:
            if (world_.map_seed_x > 8) {
                orders_flush_cur_tile(*this);
                world_.map_seed_x = static_cast<i16>(world_.map_seed_x - 8);
                battle_.view_ents_synced = 0U;
                return true;
            }
            break;
        case 1:
            if (world_.map_seed_y + 17 < 148) {
                orders_flush_cur_tile(*this);
                world_.map_seed_y = static_cast<i16>(world_.map_seed_y + 16);
                battle_.view_ents_synced = 0U;
                return true;
            }
            break;
        case 2:
            if (world_.map_seed_x + 8 <= 57) {
                orders_flush_cur_tile(*this);
                world_.map_seed_x = static_cast<i16>(world_.map_seed_x + 8);
                battle_.view_ents_synced = 0U;
                return true;
            }
            break;
        case 3:
            if (world_.map_seed_y - 17 >= 0) {
                orders_flush_cur_tile(*this);
                world_.map_seed_y = static_cast<i16>(world_.map_seed_y - 16);
                battle_.view_ents_synced = 0U;
                return true;
            }
            break;
        }
    }

    switch (d) {
    case 0:
        if (world_.map_seed_x <= 1) return false;
        orders_flush_cur_tile(*this);
        world_.map_seed_x--;
        battle_.view_ents_synced = 0U;
        return true;
    case 1:
        if (world_.map_seed_y + 5 >= 148) return false;
        orders_flush_cur_tile(*this);
        world_.map_seed_y = static_cast<i16>(world_.map_seed_y + 4);
        battle_.view_ents_synced = 0U;
        return true;
    case 2:
        if (world_.map_seed_x + 1 > 57) return false;
        orders_flush_cur_tile(*this);
        world_.map_seed_x++;
        battle_.view_ents_synced = 0U;
        return true;
    case 3:
        if (world_.map_seed_y - 6 < 0) return false;
        orders_flush_cur_tile(*this);
        world_.map_seed_y = static_cast<i16>(world_.map_seed_y - 4);
        battle_.view_ents_synced = 0U;
        return true;
    default:
        return false;
    }
}

void GameEngine::sync_sim_clock()
{
    world_.sim_last_tick = view_.current_ticks();
}

void GameEngine::dismiss_battle_entity(i16 ent_idx, i16 flag)
{
    if (ent_idx >= 0 && ent_idx < static_cast<i16>(battle_.entity_count)) {
        combat_remove_entity(*this, ent_idx, flag);
    }
}

u8 GameEngine::set_tile_bldg_debug(i16 step)
{
    const i16 tx = static_cast<i16>(world_.map_seed_y - 1);
    const i16 ty = world_.map_seed_x;
    if (tx < 0 || tx >= WorldState::kMapWidth || ty < 0 || ty >= WorldState::kMapHeight) {
        return 0xFFU;
    }
    const u16 tile_idx = world_.map_objs[static_cast<size_t>(tx) * 60U + static_cast<size_t>(ty)];
    if (tile_idx <= 247U || tile_idx >= world_.tile_defs.size()) {
        return 0xFFU;
    }
    u8 bldg = static_cast<u8>(world_.tile_defs[tile_idx].bldg_id + static_cast<u8>(step));
    if (bldg > 247U) {
        bldg = 0U;
    }
    world_.tile_defs[tile_idx].bldg_id = bldg;
    return bldg;
}

bool GameEngine::consume_clear_ents_on_draw()
{
    if (battle_.clear_ents_on_draw != 0U) {
        unit_clear_entities(*this);
        battle_.clear_ents_on_draw = 0U;
        return true;
    }
    return false;
}

} // namespace stronghold
