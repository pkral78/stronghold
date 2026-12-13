/*
 * construction.cpp: Headless construction queue, walls, bridges, flooding &
 *                   visible scaffold timer wrap.
 */
#include <cstdio>
#include <cstring>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

u8 ConstructionSim::left_is_wide(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    u8 b = world.tile_defs[world.map.obj(static_cast<i16>(x - 1), y)].bldg_id;
    return (kBldgDefs[b].width_tiles >= 2) ? 1 : 0;
}

void ConstructionSim::mark_view_ents_dirty(i16 x, i16 y)
{
    const WorldState &world = engine_.world();
    if (world.map_seed_x == y && x >= world.map_seed_y - 2 && x <= world.map_seed_y + 1) {
        engine_.battle_mut().clear_ents_on_draw = 1;
    }
}

u8 ConstructionSim::edge_has_gate(i16 x, i16 y, u8 dir) const
{
    const WorldState &world = engine_.world();
    u8 b;

    if (!engine_.orders().tile_passable(static_cast<i16>(x + static_cast<i16>(kDirDx[dir])),
                           static_cast<i16>(y + static_cast<i16>(kDirDy[dir])))) {
        return 0;
    }
    switch (dir) {
    case 0:
        b = world.tile_defs[world.map.obj(x, static_cast<i16>(y - 1))].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    case 1:
        b = world.tile_defs[world.map.obj(static_cast<i16>(x + 1), y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    case 2:
        b = world.tile_defs[world.map.obj(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    case 3:
        b = world.tile_defs[world.map.obj(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0 &&
            (kBldgDefs[b].wall_flags & 0x20U) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

void ConstructionSim::flood_tile(i16 x, i16 y)
{
    WorldState &world = engine_.world_mut();
    char name_buf[80];
    char msg_buf[80];

    world.map.flags_mut(x, static_cast<i16>(y + 1)) |= 3U;
    for (i16 i = static_cast<i16>(static_cast<i16>(world.unit_count) - 1); i >= 0; i--) {
        Unit *u = &world.units[static_cast<u16>(i)];
        if (u->x == x && u->y == y) {
            i16 dry_x = tile_region_owner(x, y);
            if (dry_x < 0) {
                u8 uid = u->unit_type;
                if (kUnitDefs[uid].side == 0) {
                    (void)std::snprintf(msg_buf, sizeof(msg_buf),
                                        "%s unit drowns.  (%d, %d)",
                                        UnitManager::format_lord_name(name_buf, kUnitDefs[uid].name),
                                        static_cast<int>(x), static_cast<int>(y));
                    engine_.events().on_message(MsgTarget::ModalBanner, msg_buf, false);
                }
                engine_.units().remove(static_cast<u16>(i));
            } else {
                u->x = dry_x;
            }
        }
    }
}

u8 ConstructionSim::calc_time(u8 base_time, u8 reg_idx, i16 qidx)
{
    WorldState &world = engine_.world_mut();
    u8 res = base_time;
    u8 tiers[3];

    if (reg_idx == 0xFFU) {
        return res;
    }

    std::memset(tiers, 0, 3);
    for (u16 i = 0; i < world.build_queue_count; i++) {
        const BuildQueueEntry *q = &world.build_queue[i];
        if (q->region_idx == reg_idx) {
            if ((q->flags & to_raw(BuildQueueFlag::Tier1)) != 0) tiers[0]++;
            if ((q->flags & to_raw(BuildQueueFlag::Tier2)) != 0) tiers[1]++;
            if ((q->flags & to_raw(BuildQueueFlag::Tier3)) != 0) tiers[2]++;
        }
    }

    BuildQueueEntry *q = &world.build_queue[qidx];
    if (tiers[2] < world.regions[reg_idx]->build_tier_cap[2]) {
        res = static_cast<u8>((static_cast<i32>(base_time) * 7L) / 10L);
        q->flags |= to_raw(BuildQueueFlag::Tier3);
    } else if (tiers[1] < world.regions[reg_idx]->build_tier_cap[1]) {
        /* Authentic 1993 quirk: (base_time * 8) / 100 instead of / 10 */
        res = static_cast<u8>((static_cast<u16>(base_time) << 3) / 100U);
        q->flags |= to_raw(BuildQueueFlag::Tier2);
    } else if (tiers[0] < world.regions[reg_idx]->build_tier_cap[0]) {
        res = static_cast<u8>((static_cast<i32>(base_time) * 9L) / 10L);
        q->flags |= to_raw(BuildQueueFlag::Tier1);
    }
    return res;
}

void ConstructionSim::check_site_enemy(i16 qidx)
{
    WorldState &world = engine_.world_mut();
    BuildQueueEntry *q = &world.build_queue[qidx];
    u8 reg_idx = q->region_idx;

    if (reg_idx == 0xFFU || world.regions[reg_idx]->side != 0) {
        return;
    }
    i16 sx = BattleSim::tile_to_map_x(q->x);
    i16 sy = q->y;
    u8 side = world.regions[reg_idx]->side;
    u16 mask = 0;
    for (u8 k = 0; k < 4; k++) {
        mask |= (world.map.flags(static_cast<i16>(sx + static_cast<i16>(k) - 2), sy) & 0x3000U);
    }

    if ((q->flags & (to_raw(BuildQueueFlag::Started) | to_raw(BuildQueueFlag::Replace))) == to_raw(BuildQueueFlag::Started) &&
        mask == static_cast<u16>(0x1000U << (side ^ 1U)) &&
        !engine_.battle_sim().has_defenders_in_view(sx, sy, side)) {
        if (tile_in_view(sx, sy)) {
            engine_.events().on_message(MsgTarget::CombatBar, "Construction abandoned.");
        }
        if (static_cast<u16>(qidx + 1) < world.build_queue_count) {
            std::memmove(&world.build_queue[qidx],
                         &world.build_queue[qidx + 1],
                         static_cast<size_t>(world.build_queue_count - static_cast<u16>(qidx) - 1U) *
                             sizeof(BuildQueueEntry));
        }
        world.build_queue_count--;
        engine_.events().on_hud_dirty(kHudDirtyBuildSprites);
    } else if ((q->flags & to_raw(BuildQueueFlag::Started)) == 0 &&
               (mask & static_cast<u16>(0x1000U << side)) != 0) {
        q->flags |= to_raw(BuildQueueFlag::Started);
    }
}

/* Wrap visible construction-site animation timers cleanly inside core before read-only render sync */
void ConstructionSim::sync_visible_timers()
{
    WorldState &world = engine_.world_mut();
    for (u16 qidx = 0; qidx < world.build_queue_count; qidx++) {
        BuildQueueEntry *q = &world.build_queue[qidx];
        if (q->y == world.map_seed_x && (q->flags & to_raw(BuildQueueFlag::Started)) != 0) {
            u8 w = q->width_tiles;
            i16 rel = static_cast<i16>(q->x - (world.map_seed_y - 2));
            if (rel + static_cast<i16>(w) > 0 && rel < 4) {
                if (q->timer > 20000U) {
                    q->timer = 3;
                }
            }
        }
    }
}

u8 ConstructionSim::advance_at(i16 x, i16 y, u8 side)
{
    WorldState &world = engine_.world_mut();
    i16 sx = BattleSim::tile_to_map_x(x);
    u8 found = 0;

    for (u16 i = 0; i < world.build_queue_count; i++) {
        BuildQueueEntry *q = &world.build_queue[i];
        if (q->y == y &&
            static_cast<u16>(q->x) <= static_cast<u16>(sx + 1) &&
            static_cast<u16>(sx - 2) <= static_cast<u16>(q->x + static_cast<i16>(q->width_tiles) - 1)) {
            if (q->region_idx != 0xFFU && world.regions[q->region_idx]->side == side) {
                q->last_work_day = world.game_day;
                if (q->work_rem != 0) {
                    q->work_rem--;
                }
                if (q->work_rem == 0) {
                    q->state = 1;
                }
                found = 1;
            }
        }
    }
    return found;
}

u8 ConstructionSim::tile_in_view(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    if (BattleSim::tile_to_map_x(x) == BattleSim::tile_to_map_x(world.map_seed_y) &&
        world.map_seed_x == y) {
        return 1;
    }
    return 0;
}

u8 ConstructionSim::edge_steep(i16 x, i16 y, u8 dir) const
{
    const WorldState &world = engine_.world();
    u8 b;

    if (!engine_.orders().tile_passable(static_cast<i16>(x + static_cast<i16>(kDirDx[dir])),
                           static_cast<i16>(y + static_cast<i16>(kDirDy[dir])))) {
        return 1;
    }
    switch (dir) {
    case 0:
        b = world.tile_defs[world.map.obj(x, static_cast<i16>(y - 1))].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0) {
            return 1;
        }
        break;
    case 1:
        b = world.tile_defs[world.map.obj(static_cast<i16>(x + 1), y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0) {
            return 1;
        }
        break;
    case 2:
        b = world.tile_defs[world.map.obj(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 1U) != 0) {
            return 1;
        }
        break;
    case 3:
        b = world.tile_defs[world.map.obj(x, y)].bldg_id;
        if (b < 0xF8U && (kBldgDefs[b].wall_flags & 2U) != 0) {
            return 1;
        }
        break;
    }
    return 0;
}

void ConstructionSim::update_wall_tile(i16 x, i16 y)
{
    WorldState &world = engine_.world_mut();

    if (!world.map.in_bounds(x, y)) {
        return;
    }
    world.map.flags_mut(x, y) &= 0xFF0FU;
    for (u8 d = 0; d < 4; d++) {
        if (edge_steep(x, y, d)) {
            world.map.flags_mut(x, y) |= static_cast<u16>(0x0010U << d);
        }
        if (edge_has_gate(x, y, d)) {
            world.map.flags_mut(x, y) |= static_cast<u16>(0x0100U << d);
        }
    }
}

void ConstructionSim::finish_build(i16 x, i16 y, u8 bldg_id, u8 reg_idx)
{
    WorldState &world = engine_.world_mut();
    u16 old_obj = world.map.obj(x, y);
    u8 old_bldg = world.tile_defs[old_obj].bldg_id;

    if ((kBldgDefs[old_bldg].flags & to_raw(BldgFlag::Stronghold)) != 0) {
        world.events_dirty = 1;
    }
    u16 new_obj = place_bldg(x, y, bldg_id, reg_idx);

    if ((kBldgDefs[bldg_id].wall_flags & 2U) == 2U) {
        mark_view_ents_dirty(x, y);
    }
    if ((kBldgDefs[bldg_id].wall_flags & 0x0FU) != 0 ||
        (kBldgDefs[old_bldg].wall_flags & 0x0FU) != 0) {
        update_wall_tile(x, y);
    }
    if ((kBldgDefs[old_bldg].wall_flags & 1U) != 0 ||
        (kBldgDefs[bldg_id].wall_flags & 1U) != 0) {
        update_wall_tile(x, static_cast<i16>(y + 1));
    }
    if ((kBldgDefs[bldg_id].wall_flags & 2U) != 0 ||
        (kBldgDefs[old_bldg].wall_flags & 2U) != 0) {
        update_wall_tile(static_cast<i16>(x - 1), y);
    }
    if ((kBldgDefs[bldg_id].wall_flags & 3U) == 3U ||
        (kBldgDefs[old_bldg].wall_flags & 3U) == 3U) {
        update_wall_tile(static_cast<i16>(x + 1), y);
        update_wall_tile(x, static_cast<i16>(y + 1));
    }

    /* Placing a bridge clears water bits on spanned tiles and records flags in active_flags */
    if (kBldgDefs[bldg_id].bldg_kind == 2) {
        if (world.map.water_mask(x, static_cast<i16>(y + 1)) != 0U) {
            world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_CENTER;
            world.map.flags_mut(x, static_cast<i16>(y + 1)) &= 0xFFFCU;
        }
        if ((kBldgDefs[bldg_id].wall_flags & 4U) != 0) {
            if (world.map.water_mask(static_cast<i16>(x - 1), static_cast<i16>(y + 1)) != 0U) {
                world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_A;
                world.map.flags_mut(static_cast<i16>(x - 1), static_cast<i16>(y + 1)) &= 0xFFFCU;
                update_wall_tile(static_cast<i16>(x - 2), y);
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y - 1));
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y + 1));
            }
            if (world.map.water_mask(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) != 0U) {
                world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_B;
                world.map.flags_mut(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) &= 0xFFFCU;
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y - 1));
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y + 1));
                update_wall_tile(static_cast<i16>(x + 2), y);
            }
        }
        if ((kBldgDefs[bldg_id].wall_flags & 8U) != 0) {
            if (world.map.water_mask(x, y) != 0U) {
                world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_A;
                world.map.flags_mut(x, y) &= 0xFFFCU;
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y - 1));
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y - 1));
                update_wall_tile(x, static_cast<i16>(y - 2));
            }
            if (world.map.water_mask(x, static_cast<i16>(y + 2)) != 0U) {
                world.tile_defs[new_obj].active_flags |= TILE_ACT_BRIDGE_SIDE_B;
                world.map.flags_mut(x, static_cast<i16>(y + 2)) &= 0xFFFCU;
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y + 1));
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y + 1));
                update_wall_tile(x, static_cast<i16>(y + 2));
            }
        }
        update_wall_tile(x, y);
        update_wall_tile(static_cast<i16>(x + 1), y);
        update_wall_tile(static_cast<i16>(x - 1), y);
        update_wall_tile(x, static_cast<i16>(y - 1));
        update_wall_tile(x, static_cast<i16>(y + 1));
    }

    /* Removing a bridge re-floods spanned tiles */
    if (kBldgDefs[old_bldg].bldg_kind == 2) {
        mark_view_ents_dirty(x, y);
        if ((world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_CENTER) != 0) {
            flood_tile(x, y);
        }
        if (kBldgDefs[old_bldg].wall_flags == 4) {
            if (engine_.kingdom().tile_bldg(static_cast<i16>(x - 1), y) == 0 &&
                (world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_A) != 0) {
                mark_view_ents_dirty(static_cast<i16>(x - 1), y);
                flood_tile(static_cast<i16>(x - 1), y);
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y - 1));
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y + 1));
                update_wall_tile(static_cast<i16>(x - 2), y);
            }
            if (engine_.kingdom().tile_bldg(static_cast<i16>(x + 1), y) == 0 &&
                (world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_B) != 0) {
                mark_view_ents_dirty(static_cast<i16>(x + 1), y);
                flood_tile(static_cast<i16>(x + 1), y);
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y - 1));
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y + 1));
                update_wall_tile(static_cast<i16>(x + 2), y);
            }
        } else if (kBldgDefs[old_bldg].wall_flags == 8) {
            if (engine_.kingdom().tile_bldg(x, static_cast<i16>(y - 1)) == 0 &&
                (world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_A) != 0) {
                mark_view_ents_dirty(x, static_cast<i16>(y - 1));
                flood_tile(x, static_cast<i16>(y - 1));
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y - 1));
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y - 1));
                update_wall_tile(x, static_cast<i16>(y - 2));
            }
            if (engine_.kingdom().tile_bldg(x, static_cast<i16>(y + 1)) == 0 &&
                (world.tile_defs[old_obj].active_flags & TILE_ACT_BRIDGE_SIDE_B) != 0) {
                mark_view_ents_dirty(x, static_cast<i16>(y + 1));
                flood_tile(x, static_cast<i16>(y + 1));
                update_wall_tile(static_cast<i16>(x - 1), static_cast<i16>(y + 1));
                update_wall_tile(static_cast<i16>(x + 1), static_cast<i16>(y + 1));
                update_wall_tile(x, static_cast<i16>(y + 2));
            }
        }
        update_wall_tile(x, y);
        update_wall_tile(static_cast<i16>(x + 1), y);
        update_wall_tile(static_cast<i16>(x - 1), y);
        update_wall_tile(x, static_cast<i16>(y - 1));
        update_wall_tile(x, static_cast<i16>(y + 1));
    }

    if (kBldgDefs[bldg_id].group_id == 0x12 && world.outpost_count < 5U) {
        world.outpost_objs[world.outpost_count] = new_obj;
        world.outpost_count++;
    }
    if (kBldgDefs[bldg_id].sight_radius != 0 ||
        kBldgDefs[old_bldg].sight_radius != 0) {
        engine_.orders().clear_mode();
    }
}

void ConstructionSim::cancel_build(i16 queue_idx)
{
    WorldState &world = engine_.world_mut();
    if (static_cast<u16>(queue_idx + 1) < world.build_queue_count) {
        std::memmove(&world.build_queue[queue_idx],
                     &world.build_queue[queue_idx + 1],
                     static_cast<size_t>(world.build_queue_count - static_cast<u16>(queue_idx) - 1U) *
                         sizeof(BuildQueueEntry));
    }
    world.build_queue_count--;
    engine_.events().on_hud_dirty(kHudDirtyBuildSprites);
}

void ConstructionSim::start_build(u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx, char flag, u8 build_time_override)
{
    WorldState &world = engine_.world_mut();
    u8 *dirty = static_cast<u8 *>(dirty_ptr);

    for (u16 i = 0; i < static_cast<u16>(kBldgDefs[bldg_id].width_tiles); i++) {
        i16 existing = find_at(static_cast<i16>(x + static_cast<i16>(i)), y);
        if (existing >= 0) {
            cancel_build(existing);
        }
    }

    if (left_is_wide(x, y)) {
        finish_build(static_cast<i16>(x - 1), y, 0, reg_idx);
        if (engine_.economy().reveal_tile(static_cast<u8>(x - 1), static_cast<u8>(y))) {
            *dirty = 1;
        }
    }

    for (u16 i = 1; i < static_cast<u16>(kBldgDefs[bldg_id].width_tiles); i++) {
        finish_build(static_cast<i16>(x + static_cast<i16>(i)), y, 0, reg_idx);
        if (engine_.economy().reveal_tile(static_cast<u8>(x + static_cast<i16>(i)), static_cast<u8>(y))) {
            *dirty = 1;
        }
    }

    if (reg_idx != 0xFFU && world.regions[reg_idx]->side != 0) {
        finish_build(x, y, bldg_id, reg_idx);
        if (engine_.economy().reveal_tile(static_cast<u8>(x), static_cast<u8>(y))) {
            *dirty = 1;
        }
        return;
    }

    if (world.build_queue_count >= 50U) {
        u16 oldest_age = 0;
        u16 evict_idx = 0xFFFFU;
        for (u16 i = 0; i < world.build_queue_count; i++) {
            const BuildQueueEntry *q = &world.build_queue[i];
            if (!engine_.economy().reveal_tile(static_cast<u8>(q->x), static_cast<u8>(q->y)) &&
                static_cast<u16>(world.game_day - q->last_work_day) >= oldest_age) {
                oldest_age = static_cast<u16>(world.game_day - q->last_work_day);
                evict_idx = i;
            }
        }
        if (evict_idx == 0xFFFFU) {
            for (u16 i = 0; i < world.build_queue_count; i++) {
                const BuildQueueEntry *q = &world.build_queue[i];
                if (static_cast<u16>(world.game_day - q->last_work_day) >= oldest_age) {
                    oldest_age = static_cast<u16>(world.game_day - q->last_work_day);
                    evict_idx = i;
                }
            }
        }
        if (evict_idx == 0xFFFFU) {
            return;
        }
        if (evict_idx + 1U < world.build_queue_count) {
            std::memmove(&world.build_queue[evict_idx],
                         &world.build_queue[evict_idx + 1U],
                         static_cast<size_t>(world.build_queue_count - evict_idx - 1U) *
                             sizeof(BuildQueueEntry));
        }
        world.build_queue_count--;
    }

    BuildQueueEntry *q = &world.build_queue[world.build_queue_count];
    std::memset(q, 0, sizeof(BuildQueueEntry));
    q->bldg_id = bldg_id;
    q->x = x;
    q->y = y;
    q->region_idx = reg_idx;

    u8 old_bldg;
    if (!left_is_wide(x, y)) {
        old_bldg = world.tile_defs[world.map.obj(x, y)].bldg_id;
    } else {
        old_bldg = world.tile_defs[world.map.obj(static_cast<i16>(x - 1), y)].bldg_id;
    }
    u8 old_h = kBldgDefs[old_bldg].demolish_height;
    u8 old_w = kBldgDefs[old_bldg].width_tiles;
    if (old_h == 0) {
        old_h = 1;
    }
    if (old_h < kBldgDefs[bldg_id].build_height) {
        q->max_frames = kBldgDefs[bldg_id].build_height;
    } else {
        q->max_frames = old_h;
    }

    q->last_work_day = world.game_day;
    q->timer = 0;
    {
        u8 base_time = (build_time_override != 0U) ? build_time_override : kBldgDefs[bldg_id].build_time;
        q->work_total = calc_time(base_time, reg_idx, static_cast<i16>(world.build_queue_count));
    }
    if (q->work_total == 0) {
        q->work_total = 1;
    }

    if (bldg_id == 0) {
        if (left_is_wide(x, y)) {
            q->x--;
        }
        q->width_tiles = old_w;
        if (flag == 1) {
            q->state = 1;
        } else {
            q->work_total = static_cast<u8>(flag);
            q->state = 0;
        }
        q->flags |= (to_raw(BuildQueueFlag::Started) | to_raw(BuildQueueFlag::Replace));
    } else {
        q->width_tiles = kBldgDefs[bldg_id].width_tiles;
        if (flag != 0) {
            finish_build(x, y, 0, reg_idx);
            if (engine_.economy().reveal_tile(static_cast<u8>(x), static_cast<u8>(y))) {
                *dirty = 1;
            }
        }
        q->state = 0;
    }

    q->frame = 0;
    q->work_rem = q->work_total;
    u16 new_idx = world.build_queue_count;
    world.build_queue_count++;
    check_site_enemy(static_cast<i16>(new_idx));
    engine_.events().on_hud_dirty(kHudDirtyBuildSprites);
}

void ConstructionSim::queue_build(u8 bldg_id, i16 x, i16 y, void *dirty_ptr, u8 reg_idx)
{
    start_build(bldg_id, x, y, dirty_ptr, reg_idx, 1);
}

i16 ConstructionSim::find_at(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();

    for (u16 i = 0; i < world.build_queue_count; i++) {
        const BuildQueueEntry *q = &world.build_queue[i];
        if (q->y == y && x >= q->x && x <= q->x + static_cast<i16>(q->width_tiles) - 1) {
            return static_cast<i16>(i);
        }
    }
    return -1;
}

void ConstructionSim::update_state()
{
    WorldState &world = engine_.world_mut();

    for (i16 i = static_cast<i16>(static_cast<i16>(world.build_queue_count) - 1); i >= 0; i--) {
        check_site_enemy(i);
    }
}

u8 ConstructionSim::check_special(i16 x, i16 y, u8 bldg_id, u8 reg_idx)
{
    u8 prop = kBldgDefs[bldg_id].wall_flags;
    u8 nb;

    if (prop == 0) {
        return 0;
    }
    if (prop == 1) {
        nb = engine_.kingdom().tile_bldg(x, static_cast<i16>(y - 1));
        if (kBldgDefs[nb].wall_flags == 2) {
            finish_build(x, y, static_cast<u8>(bldg_id + 2U), reg_idx);
        } else {
            finish_build(x, y, bldg_id, reg_idx);
        }
        nb = engine_.kingdom().tile_bldg(static_cast<i16>(x - 1), y);
        if (kBldgDefs[nb].wall_flags == 2) {
            finish_build(static_cast<i16>(x - 1), y, static_cast<u8>(nb + 1U), reg_idx);
        }
        return 1;
    }
    if (prop == 2) {
        nb = engine_.kingdom().tile_bldg(static_cast<i16>(x + 1), y);
        if (kBldgDefs[nb].wall_flags == 1) {
            finish_build(x, y, static_cast<u8>(bldg_id + 1U), reg_idx);
        } else {
            finish_build(x, y, bldg_id, reg_idx);
        }
        nb = engine_.kingdom().tile_bldg(x, static_cast<i16>(y + 1));
        if (kBldgDefs[nb].wall_flags == 1) {
            finish_build(x, static_cast<i16>(y + 1), static_cast<u8>(nb + 2U), reg_idx);
        }
        return 1;
    }
    if (prop == 0x21U) {
        nb = engine_.kingdom().tile_bldg(static_cast<i16>(x - 1), y);
        if (kBldgDefs[nb].wall_flags == 2) {
            finish_build(static_cast<i16>(x - 1), y, static_cast<u8>(nb + 1U), reg_idx);
        }
        return 0;
    }
    if (prop == 0x22U) {
        nb = engine_.kingdom().tile_bldg(x, static_cast<i16>(y + 1));
        if (kBldgDefs[nb].wall_flags == 1) {
            finish_build(x, static_cast<i16>(y + 1), static_cast<u8>(nb + 2U), reg_idx);
        }
        return 0;
    }
    return 0;
}

/* Finds a dry tile X in the 4-tile sector containing (x, y), or returns -1 if all water. */
i16 ConstructionSim::tile_region_owner(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();

    if (world.map.water_mask(x, static_cast<i16>(y + 1)) != 0U) {
        i16 sx = BattleSim::tile_to_map_x(x);
        for (i16 i = 0; i < 4; i++) {
            if (world.map.water_mask(static_cast<i16>(sx + i - 2), static_cast<i16>(y + 1)) == 0U) {
                return static_cast<i16>(sx + i - 2);
            }
        }
        return -1;
    }
    return x;
}

i16 ConstructionSim::wrap_map_x(i16 x, i16 y) const
{
    i16 dry_x = tile_region_owner(x, y);
    if (dry_x < 0) {
        return x;
    }
    return dry_x;
}

} // namespace stronghold
