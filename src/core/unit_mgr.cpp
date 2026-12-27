/*
 * unit_mgr.cpp: UnitManager headless unit/display-entity lifecycle, spatial
 *               occupancy grid, selection cycling, AD&D HP/XP/AC rules.
 */
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

/* Clear active display entity list and occupancy grids if view uninitialized */
void UnitManager::clear_entities()
{
    BattleScene &battle = engine_.battle_mut();
    if (battle.view_ents_synced == 0U) {
        battle.entity_count = 0U;
        battle.clear_grids();
    }
    battle.entities_dirty = 1U;
}

/* Mark an entire ground occupancy column as blocked (0xFF) */
void UnitManager::block_ent_col(u16 col2)
{
    BattleScene &battle = engine_.battle_mut();
    const u16 col = static_cast<u16>(col2 >> 1);
    if (col < 105U) {
        for (i16 row = 0; row < 10; row++) {
            battle.ent_grid_gnd.at(static_cast<i16>(col), row) = 0xFFU;
        }
    }
}

/* Clear live-sync mark on all display entities */
void UnitManager::unmark_entities()
{
    BattleScene &battle = engine_.battle_mut();
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        battle.entities[i].sync_mark = 0U;
    }
}

/* Synchronize visible display entities with active units in viewport */
void UnitManager::sync_view_entities()
{
    const WorldState &world = engine_.world();
    BattleScene &battle = engine_.battle_mut();
    u16 visible[600];
    i16 vis_count = 0;

    unmark_entities();
    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (static_cast<u16>(u->x) >= static_cast<u16>(world.map_seed_y - 2) &&
            static_cast<u16>(u->x) <= static_cast<u16>(world.map_seed_y + 1) &&
            u->y == world.map_seed_x) {
            visible[vis_count++] = i;
        }
    }

    i16 idx_a = 0;
    i16 idx_b = 0;
    while (idx_b < vis_count || idx_a < vis_count) {
        while (idx_a < vis_count) {
            const Unit *u = &world.units[visible[idx_a]];
            if (kUnitDefs[u->unit_type].side == 1U) {
                break;
            }
            idx_a++;
        }
        while (idx_b < vis_count) {
            const Unit *u = &world.units[visible[idx_b]];
            if (kUnitDefs[u->unit_type].side == 0U) {
                break;
            }
            idx_b++;
        }

        u16 cnt_a = (idx_a < vis_count)
                        ? static_cast<u16>((static_cast<u16>(world.units[visible[idx_a]].count) + 15U) / 16U)
                        : 0U;
        u16 cnt_b = (idx_b < vis_count)
                        ? static_cast<u16>((static_cast<u16>(world.units[visible[idx_b]].count) + 15U) / 16U)
                        : 0U;

        while (cnt_a != 0U || cnt_b != 0U) {
            if (cnt_a != 0U) {
                (void)add_display_entity(static_cast<i16>(visible[idx_a]), 0,
                                         static_cast<u8>(battle.view_ents_synced == 0U));
                cnt_a--;
            }
            if (cnt_b != 0U) {
                (void)add_display_entity(static_cast<i16>(visible[idx_b]), 0,
                                         static_cast<u8>(battle.view_ents_synced == 0U));
                cnt_b--;
            }
        }

        if (idx_a < vis_count) idx_a++;
        if (idx_b < vis_count) idx_b++;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        if (battle.entities[i].sync_mark == 0U) {
            engine_.battle_sim().remove_entity(i, 0);
            i--;
        }
    }

    battle.view_ents_synced = 1U;
}

/* Remove a unit record from world.units and fix up display entity indices */
void UnitManager::remove(u16 unit_idx)
{
    WorldState &world = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();

    if (battle.view_ents_synced != 0U) {
        for (u16 i = 0U; i < static_cast<u16>(battle.entity_count); i++) {
            DisplayEntity *ent = &battle.entities[i];
            if (static_cast<u16>(ent->unit_idx) == unit_idx && ent->state != 2U) {
                ent->state = 2U;
                ent->frame_num = 0U;
            }
        }
    }

    Unit *u = &world.units[unit_idx];
    const i16 tx = u->dest_x;
    const i16 ty = u->dest_y;
    const u8 is_monster = kUnitDefs[u->unit_type].side;
    const u8 reg_idx = u->region_idx;

    if (unit_idx < world.unit_count - 1U) {
        std::memmove(&world.units[unit_idx],
                     &world.units[unit_idx + 1U],
                     static_cast<size_t>(world.unit_count - 1U - unit_idx) * sizeof(Unit));
    }

    if (battle.view_ents_synced != 0U) {
        for (u16 i = 0U; i < static_cast<u16>(battle.entity_count); i++) {
            DisplayEntity *ent = &battle.entities[i];
            if (static_cast<u16>(ent->unit_idx) > unit_idx) {
                ent->unit_idx--;
                ent->unit = &world.units[static_cast<u16>(ent->unit_idx)];
            }
        }
    }

    world.unit_count--;
    if (is_monster == 0U && (tx != 0 || ty != 0)) {
        engine_.orders().update_region_unit(tx, ty, reg_idx, nullptr);
    }
    engine_.orders().recount_units();
}

/* Return 1 if a friendly garrisoned guard unit already occupies (x, y) */
u8 UnitManager::has_friendly_guard(i16 x, i16 y) const
{
    const WorldState &world = engine_.world();
    const i16 mx = BattleSim::tile_to_map_x(x);

    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if ((u->order_flags & to_raw(UnitOrder::Home)) != 0U &&
            u->home_y == y &&
            BattleSim::tile_to_map_x(u->home_x) == mx &&
            static_cast<i8>(u->region_idx) != -1 &&
            world.regions[u->region_idx]->side == 0U) {
            return 1U;
        }
    }
    return 0U;
}

/* Spawn a new unit record in world.units and optionally create its display entity */
Unit *UnitManager::spawn(i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx)
{
    WorldState &world = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();

    if (world.unit_count > 600U) {
        engine_.fatal_error(0x26);
    }

    world.units_dirty = 1U;
    if (world.enemy_wave < 2U) {
        if (world.unit_count > 0x21BU) {
            remove(pick_cull_unit());
            world.unit_count--;
        }
    } else if (world.unit_count > 599U) {
        remove(pick_cull_unit());
        world.unit_count--;
    }

    Unit *u = &world.units[world.unit_count];
    std::memset(u, 0, sizeof(Unit));

    u->home_x = tx;
    u->home_y = ty;
    if (tx == x && ty == y) {
        u->dest_x = 0;
        u->dest_y = 0;
    } else {
        u->dest_x = tx;
        u->dest_y = ty;
    }
    u->x = x;
    u->y = y;
    u->move_dir = 0xFFU;
    u->unit_type = unit_type;
    u->xp = 100UL;
    u->status_flags = 0U;
    u->count = count;
    u->region_idx = region_idx;
    u->cur_hp = kUnitDefs[unit_type].base_hp;
    u->max_hp = kUnitDefs[unit_type].base_hp;

    if (world.regions[region_idx]->char_class != -1) {
        i16 hp = static_cast<i16>(static_cast<i16>(kUnitDefs[unit_type].base_hp) +
                                  static_cast<i16>(engine_.battle_sim().get_stat_mod(region_idx, 4U)));
        if (hp < 1) {
            hp = 1;
        }
        u->cur_hp = static_cast<u8>(hp);
        u->max_hp = static_cast<u8>(hp);
    }

    if (kUnitDefs[unit_type].side == 0U) {
        if (has_friendly_guard(tx, ty) == 0U) {
            u->order_flags = to_raw(UnitOrder::Home);
        }
    } else if (tx == x && ty == y) {
        u->order_flags = to_raw(UnitOrder::Home);
    }

    const u16 flags2 = kUnitDefs[unit_type].flags2;
    if ((flags2 & UDEF2_MALE_ONLY) == 0U) {
        if ((flags2 & UDEF2_FEMALE_ONLY) == 0U) {
            if (std::rand() <= (RAND_MAX / 2)) {
                u->trait_flags |= to_raw(UnitTrait::Female);
            }
        } else {
            u->trait_flags |= to_raw(UnitTrait::Female);
        }
    }

    u->level = kUnitDefs[unit_type].base_level;
    if ((world.regions[region_idx]->flags & to_raw(RegionFlag::StartLv5)) != 0U &&
        kUnitDefs[unit_type].base_level < 5U &&
        kUnitDefs[unit_type].char_class != -1) {
        while (u->level < 5U) {
            const u8 hp_gain = roll_level_hp(u);
            u->cur_hp = static_cast<u8>(u->cur_hp + hp_gain);
            u->max_hp = static_cast<u8>(u->max_hp + hp_gain);
            u->level++;
        }
    }

    const u8 cls = static_cast<u8>(kUnitDefs[unit_type].char_class);
    u32 xp = (static_cast<i8>(cls) == -1) ? kXpTables[0][u->level - 1U] : kXpTables[cls][u->level - 1U];
    if (xp == 0UL) {
        xp = 100UL;
    }
    u->xp = xp;

    const u16 idx = world.unit_count;
    world.unit_count++;
    engine_.orders().recount_units();

    if (battle.view_ents_synced != 0U) {
        if (static_cast<u16>(u->x) >= static_cast<u16>(world.map_seed_y - 2) &&
            static_cast<u16>(u->x) <= static_cast<u16>(world.map_seed_y + 1) &&
            u->y == world.map_seed_x) {
            (void)add_display_entity(static_cast<i16>(idx), 0, 0U);
        }
    }

    return &world.units[idx];
}

/* Convert/promote an existing unit to a new unit type & region */
void UnitManager::promote(i16 unit_idx, u8 new_type, char region_idx)
{
    WorldState &world = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();

    if (static_cast<u8>(region_idx) == 0xFFU) {
        return;
    }

    world.units_dirty = 1U;
    Unit *u = &world.units[static_cast<u16>(unit_idx)];
    u->move_dir = 0xFFU;
    u->unit_type = new_type;
    u->level = kUnitDefs[new_type].base_level;
    u->xp = 100UL;
    u->status_flags = 0U;
    u->trait_flags = 0U;
    u->region_idx = static_cast<u8>(region_idx);
    u->cur_hp = kUnitDefs[new_type].base_hp;
    u->max_hp = kUnitDefs[new_type].base_hp;

    if (std::rand() <= (RAND_MAX / 2)) {
        u->trait_flags |= to_raw(UnitTrait::Female);
    }

    engine_.orders().recount_units();

    if (battle.view_ents_synced != 0U &&
        static_cast<u16>(u->x) >= static_cast<u16>(world.map_seed_y - 2) &&
        static_cast<u16>(u->x) <= static_cast<u16>(world.map_seed_y + 1) &&
        u->y == world.map_seed_x) {
        for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
            DisplayEntity *ent = &battle.entities[i];
            if (ent->unit_idx == unit_idx) {
                ent->target_idx = 0xFFU;
                ent->unit_def = &kUnitDefs[u->unit_type];
                ent->cur_hp = u->cur_hp;
                ent->max_hp = u->max_hp;
                const u8 is_fem = ((u->trait_flags & to_raw(UnitTrait::Female)) != 0U) ? 1U : 0U;
                const u8 tier = (u->level < 4U) ? 0U : ((u->level < 10U) ? 1U : 2U);
                ent->anim_variant = static_cast<u8>(tier + (is_fem != 0U ? 3U : 0U));
                ent->proj_frame = 0xFFU;
                ent->side = ent->unit_def->side;
                if (unit_anim_spec(ent->unit_def, 4U) == nullptr || unit_anim_spec(ent->unit_def, 0U) == nullptr) {
                    ent->is_flying = (unit_anim_spec(ent->unit_def, 4U) == nullptr) ? 0U : 1U;
                } else {
                    ent->is_flying = static_cast<u8>(engine_.rand_range(2));
                }
                engine_.events().on_sfx(0x1BU, ent->x);
            }
        }
    }
}

/* Split a unit stack in half into a new world.units slot */
void UnitManager::split(i16 unit_idx)
{
    WorldState &world = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();

    if (world.unit_count > 600U) {
        engine_.fatal_error(0x26);
    }
    if (world.unit_count == 600U) {
        return;
    }

    Unit *src = &world.units[static_cast<u16>(unit_idx)];
    Unit *dst = &world.units[world.unit_count];
    *dst = *src;
    dst->count = static_cast<u8>(src->count >> 1);
    src->count = static_cast<u8>(src->count - dst->count);

    const u16 new_idx = world.unit_count;
    u16 moved = static_cast<u16>(dst->count);
    world.unit_count++;
    engine_.orders().recount_units();

    if (battle.view_ents_synced != 0U) {
        u8 toggle = 0U;
        for (i16 i = 0; i < static_cast<i16>(battle.entity_count) && moved != 0U; i++) {
            DisplayEntity *ent = &battle.entities[i];
            if (ent->unit_idx == unit_idx) {
                if (toggle == 0U) {
                    ent->unit_idx = static_cast<i16>(new_idx);
                    ent->unit = &world.units[new_idx];
                    moved--;
                }
                toggle = (toggle == 0U) ? 1U : 0U;
            }
        }
    }
}

/* Copy string into EngineConfig::capitalize_buf and capitalize first letter */
char *UnitManager::capitalize_temp(const char *src)
{
    auto &buf = engine_.config_mut().capitalize_buf;
    (void)std::snprintf(buf.data(), buf.size(), "%s", src);
    buf[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(buf[0])));
    return buf.data();
}

/* Copy lord name into dst and capitalize first letter */
char *UnitManager::format_lord_name(char *dst, const char *lord)
{
    std::strcpy(dst, lord);
    dst[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(dst[0])));
    return dst;
}

/* Verify that a display entity's occupancy grid footprint matches its ID */
u8 UnitManager::ent_grid_valid(u8 ent_idx) const
{
    const BattleScene &battle = engine_.battle();
    const DisplayEntity *ent = &battle.entities[ent_idx];
    const i16 ex = ent->x;
    const i16 ey = ent->y;

    if ((ey < 20 || ent->flee_state == 1U) && ex < 0xD3 && ex >= 0) {
        const AnimSpec *spr = ent->anim_spec();
        i16 row = static_cast<i16>(ey >> 1);
        if (row < 0) row = 0;
        if (row > 8) row = 8;

        i16 x1 = static_cast<i16>((ex - spr->half_width) >> 1);
        i16 x2 = static_cast<i16>((ex + spr->half_width) >> 1);
        if (x1 < 0) x1 = 0;
        if (x2 < 0) x2 = 0;
        if (x1 > 0x68) x1 = 0x68;
        if (x2 > 0x68) x2 = 0x68;
        if (x2 < x1) {
            engine_.fatal_error(0x25);
        }
        if (ent->is_flying == 0U) {
            for (i16 x = x1; x <= x2; x++) {
                if (battle.ent_grid_gnd.at(x, row) != static_cast<u8>(ent_idx + 1U)) {
                    return 0U;
                }
            }
            for (i16 x = x1; x <= x2; x++) {
                if (battle.ent_grid_gnd.at(x, static_cast<i16>(row + 1)) != static_cast<u8>(ent_idx + 1U)) {
                    return 0U;
                }
            }
        } else {
            for (i16 x = x1; x <= x2; x++) {
                if (battle.ent_grid_air.at(x, row) != static_cast<u8>(ent_idx + 1U)) {
                    return 0U;
                }
            }
            for (i16 x = x1; x <= x2; x++) {
                if (battle.ent_grid_air.at(x, static_cast<i16>(row + 1)) != static_cast<u8>(ent_idx + 1U)) {
                    return 0U;
                }
            }
        }
    }
    return 1U;
}

/* Compute default vertical screen Y coordinate for a display entity */
i16 UnitManager::calc_ent_y(const DisplayEntity *ent) const
{
    const i16 col = BattleSim::clamp_x(ent->x);
    if (ent->is_flying == 0U) {
        const AnimSpec *spr = unit_anim_spec(ent->unit_def, 0U);
        return static_cast<i16>(spr->anchor_y - static_cast<i16>(engine_.view().terrain_y_at(col)) + 0x93);
    }
    const AnimSpec *spr = unit_anim_spec(ent->unit_def, 4U);
    return static_cast<i16>(spr->anchor_y - static_cast<i16>(engine_.view().terrain_y_at(col)) + 0xAC);
}

/* Find non-colliding X/Y slot and insert display entity sorted by Y into battle.entities */
u8 UnitManager::place_entity(DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y)
{
    const WorldState &world = engine_.world();
    BattleScene &battle = engine_.battle_mut();
    static constexpr i16 start_x_tbl[4] = { 33, 81, 129, 177 };

    if (keep_pos == 0U) {
        if (dir < 0) {
            ent->x = 0;
            ent->y = static_cast<i16>(engine_.rand_range(20));
        } else if (dir == 0) {
            i16 slot = static_cast<i16>(ent->unit->x - world.map_seed_y + 2);
            if (slot < 0) slot = 0;
            if (slot > 3) slot = 3;
            ent->x = start_x_tbl[slot];
            ent->y = (random_y == 0U) ? static_cast<i16>(0x20) : static_cast<i16>(engine_.rand_range(20));
        } else {
            ent->x = 0xD2;
            ent->y = static_cast<i16>(engine_.rand_range(20));
        }
    }

    const i16 init_x = ent->x;
    const i16 step = (init_x < 0x6A) ? 1 : -1;
    engine_.battle_sim().update_ent_screen(ent);

    for (;;) {
        if ((ent->is_flying != 0U || engine_.battle_sim().col_blocked(ent->x) == 0U) &&
            engine_.battle_sim().ent_collides(ent) == 0U) {
            if (ent->y == 0x20) {
                ent->y = calc_ent_y(ent);
            }
            i16 ins_idx = 0;
            while (ins_idx < static_cast<i16>(battle.entity_count) &&
                   battle.entities[ins_idx].y < ent->y) {
                ins_idx++;
            }
            if (ins_idx < static_cast<i16>(battle.entity_count)) {
                std::memmove(&battle.entities[ins_idx + 1], &battle.entities[ins_idx],
                             static_cast<size_t>(static_cast<i16>(battle.entity_count) - ins_idx) * sizeof(DisplayEntity));
            }
            ent->sync_mark = 1U;
            std::memcpy(&battle.entities[ins_idx], ent, sizeof(DisplayEntity));
            battle.entities[ins_idx].vfx_uid = battle.alloc_vfx_uid();
            if (keep_pos == 0U || battle.entities[ins_idx].start_count == 0U) {
                battle.entities[ins_idx].start_count =
                    (ent->unit != nullptr) ? ent->unit->count : 1U;
            }
            if (engine_.config().enhanced_combat != 0U) {
                AbilitySystem::init_entity_cooldowns(&battle.entities[ins_idx], battle.entity_count);
            }
            engine_.battle_sim().shift_grid(static_cast<i16>(ins_idx + 1));
            engine_.battle_sim().mark_ent_grid(static_cast<u8>(ins_idx + 1), &battle.entities[ins_idx]);
            battle.entity_count++;

            for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
                DisplayEntity *other = &battle.entities[i];
                if (static_cast<i8>(other->target_idx) != -1 &&
                    static_cast<i16>(other->target_idx) >= ins_idx) {
                    other->target_idx++;
                }
            }
            return 1U;
        }

        if (step < 0) {
            ent->x = (ent->x == 0) ? static_cast<i16>(0xD2) : static_cast<i16>(ent->x - 1);
        } else {
            ent->x = (ent->x == 0xD2) ? static_cast<i16>(0) : static_cast<i16>(ent->x + 1);
        }

        if (ent->x == init_x) {
            return 0U;
        }

        if (dir == 0 && random_y == 0U) {
            ent->y = 0x20;
        } else {
            ent->y = static_cast<i16>(engine_.rand_range(20));
        }
        engine_.battle_sim().update_ent_screen(ent);
    }
}

/* Reuse or allocate a DisplayEntity for unit_idx in the current viewport */
u8 UnitManager::add_display_entity(i16 unit_idx, i16 dir, u8 random_y)
{
    WorldState &world = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();
    DisplayEntity ent;

    if (battle.view_ents_synced != 0U) {
        for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
            DisplayEntity *cur = &battle.entities[i];
            if (cur->sync_mark == 0U &&
                cur->unit_idx == unit_idx &&
                (cur->status_flags & to_raw(EntStatus::Incapacitated)) == 0U) {
                cur->sync_mark = 1U;
                if ((cur->is_flying == 0U && engine_.battle_sim().col_blocked(cur->x) != 0U) ||
                    ent_grid_valid(static_cast<u8>(i)) == 0U) {
                    std::memcpy(&ent, cur, sizeof(ent));
                    ent.target_idx = 0xFFU;
                    engine_.battle_sim().remove_entity(i, 0);
                    return place_entity(&ent, dir, 1U, random_y);
                }
                return 1U;
            }
        }
    }

    if (battle.entity_count >= BattleScene::kMaxEntities) {
        return 0U;
    }

    Unit *u = &world.units[static_cast<u16>(unit_idx)];
    std::memset(&ent, 0, sizeof(ent));
    ent.target_idx = 0xFFU;
    ent.unit = u;
    ent.unit_idx = unit_idx;
    ent.unit_def = &kUnitDefs[u->unit_type];

    if (battle_active() == 0U) {
        u->cur_hp = u->max_hp;
    }
    ent.max_hp = u->max_hp;
    ent.cur_hp = u->cur_hp;

    const u8 is_fem = ((u->trait_flags & to_raw(UnitTrait::Female)) != 0U) ? 1U : 0U;
    const u8 tier = (u->level < 4U) ? 0U : ((u->level < 10U) ? 1U : 2U);
    ent.anim_variant = static_cast<u8>(tier + (is_fem != 0U ? 3U : 0U));
    ent.proj_frame = 0xFFU;
    ent.side = ent.unit_def->side;

    if (unit_anim_spec(ent.unit_def, 4U) == nullptr || unit_anim_spec(ent.unit_def, 0U) == nullptr) {
        if (unit_anim_spec(ent.unit_def, 4U) != nullptr) {
            ent.is_flying = 1U;
        }
    } else {
        ent.is_flying = static_cast<u8>(engine_.rand_range(2));
    }

    const i8 vel_x = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
    ent.dx = vel_x;
    if (vel_x > 0) {
        ent.facing = 0U;
    } else if (vel_x < 0) {
        ent.facing = 1U;
    } else {
        ent.facing = static_cast<u8>(engine_.rand_range(2));
    }

    return place_entity(&ent, dir, 0U, random_y);
}

/* Roll AD&D hit-point gain on level-up (1d4/1d6/1d8 + CON mod, or post-9 flat) */
u8 UnitManager::roll_level_hp(const Unit *unit)
{
    u8 cls = static_cast<u8>(kUnitDefs[unit->unit_type].char_class);
    if (cls == 0xFFU) {
        cls = 0U;
    }

    u8 die;
    u8 post9;
    switch (cls) {
    case 1:  die = 4U; post9 = 1U; break;
    case 2:  die = 6U; post9 = 1U; break;
    case 3:  die = 4U; post9 = 2U; break;
    case 4:  die = 8U; post9 = 3U; break;
    case 5:  die = 6U; post9 = 1U; break;
    case 6:  die = 6U; post9 = 1U; break;
    default: die = 8U; post9 = 2U; break;
    }

    i16 hp = (unit->level <= 9U)
                 ? static_cast<i16>(static_cast<i16>(engine_.kingdom().roll_dice(1, static_cast<i16>(die))) +
                                    static_cast<i16>(engine_.battle_sim().get_stat_mod(unit->region_idx, 4U)))
                 : static_cast<i16>(post9);
    if (hp < 1) {
        hp = 1;
    }
    return static_cast<u8>(hp);
}

/* Apply AD&D Prime Requisite +5% / +10% experience point bonus */
u32 UnitManager::apply_prime_req_xp(const Unit *unit, u32 xp) const
{
    const WorldState &world = engine_.world();
    if (unit == nullptr || unit->region_idx >= world.regions.size() ||
        world.regions[unit->region_idx] == nullptr) {
        return xp;
    }
    const Region *reg = world.regions[unit->region_idx].get();
    u8 cls = static_cast<u8>(kUnitDefs[unit->unit_type].char_class);
    if (cls == 0xFFU) {
        cls = 0U;
    }

    i16 bonus = 0;
    switch (cls) {
    case 0: /* Fighter: STR */
        if (reg->abilities[0] >= 16U)      bonus = 10;
        else if (reg->abilities[0] >= 13U) bonus = 5;
        break;
    case 1: /* Mage: INT */
        if (reg->abilities[1] >= 16U)      bonus = 10;
        else if (reg->abilities[1] >= 13U) bonus = 5;
        break;
    case 2: /* Cleric: WIS */
        if (reg->abilities[2] >= 16U)      bonus = 10;
        else if (reg->abilities[2] >= 13U) bonus = 5;
        break;
    case 3: /* Thief: DEX */
        if (reg->abilities[3] >= 16U)      bonus = 10;
        else if (reg->abilities[3] >= 13U) bonus = 5;
        break;
    case 4: /* Dwarf: STR */
        if (reg->abilities[0] >= 16U)      bonus = 10;
        else if (reg->abilities[0] >= 13U) bonus = 5;
        break;
    case 5: /* Elf: STR & INT */
        if (reg->abilities[0] >= 13U && reg->abilities[1] >= 16U)      bonus = 10;
        else if (reg->abilities[0] >= 13U && reg->abilities[1] >= 13U) bonus = 5;
        break;
    case 6: /* Halfling: STR & DEX */
        if (reg->abilities[0] >= 13U && reg->abilities[3] >= 13U)      bonus = 10;
        else if (reg->abilities[0] >= 13U || reg->abilities[3] >= 13U) bonus = 5;
        break;
    }

    if (xp != 0UL) {
        xp = (xp * static_cast<u32>(bonus + 100)) / 100UL;
    }
    return xp;
}

/* Return 1 if both friendly (0x1000) and enemy (0x2000) forces occupy current view */
u8 UnitManager::battle_active() const
{
    const WorldState &world = engine_.world();
    u16 flags = 0U;
    const i16 mx = BattleSim::tile_to_map_x(world.map_seed_y);

    for (u8 i = 0U; i < 4U; i++) {
        flags |= world.map.flags(static_cast<i16>(mx + static_cast<i16>(i) - 2), world.map_seed_x) & 0x3000U;
    }
    return (flags == 0x3000U) ? 1U : 0U;
}

/* Update cursor target coordinates from currently selected display entity */
void UnitManager::update_sel_pos()
{
    BattleScene &battle = engine_.battle_mut();
    if (battle.sel_entity < battle.entity_count) {
        battle.sel_ent_x = battle.entities[battle.sel_entity].screen_x;
        battle.sel_ent_y = static_cast<i16>(battle.entities[battle.sel_entity].screen_y - 16);
    }
}

/* Select the leftmost (lowest screen_x, then screen_y) display entity */
u8 UnitManager::select_leftmost_ent()
{
    BattleScene &battle = engine_.battle_mut();
    i8 best = -1;
    u16 best_x = 0x7FFFU;
    u16 best_y = 0x7FFFU;

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        if (static_cast<u16>(battle.entities[i].screen_x) < best_x ||
            (static_cast<u16>(battle.entities[i].screen_x) == best_x &&
             static_cast<u16>(battle.entities[i].screen_y) < best_y)) {
            best = static_cast<i8>(i);
            best_x = static_cast<u16>(battle.entities[i].screen_x);
            best_y = static_cast<u16>(battle.entities[i].screen_y);
        }
    }
    if (best == -1) {
        return 0U;
    }
    battle.sel_entity = static_cast<u8>(best);
    return 1U;
}

/* Select the rightmost (highest screen_x, then screen_y) display entity */
u8 UnitManager::select_rightmost_ent()
{
    BattleScene &battle = engine_.battle_mut();
    i8 best = -1;
    u16 best_x = 0U;
    u16 best_y = 0U;

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        if (static_cast<u16>(battle.entities[i].screen_x) > best_x ||
            (static_cast<u16>(battle.entities[i].screen_x) == best_x &&
             static_cast<u16>(battle.entities[i].screen_y) > best_y)) {
            best = static_cast<i8>(i);
            best_x = static_cast<u16>(battle.entities[i].screen_x);
            best_y = static_cast<u16>(battle.entities[i].screen_y);
        }
    }
    if (best == -1) {
        return 0U;
    }
    battle.sel_entity = static_cast<u8>(best);
    return 1U;
}

/* Advance selection to next display entity to the right */
u8 UnitManager::select_next_ent()
{
    BattleScene &battle = engine_.battle_mut();
    u8 best = 0xFFU;
    u16 best_x = 0x7FFFU;
    u16 best_y = 0x7FFFU;

    for (u16 i = 0U; static_cast<i16>(i) < static_cast<i16>(battle.entity_count); i++) {
        if (i != static_cast<u16>(battle.sel_entity) &&
            (static_cast<u16>(battle.entities[i].screen_x) > static_cast<u16>(battle.entities[battle.sel_entity].screen_x) ||
             (battle.entities[i].screen_x == battle.entities[battle.sel_entity].screen_x &&
              static_cast<u16>(battle.entities[i].screen_y) > static_cast<u16>(battle.entities[battle.sel_entity].screen_y))) &&
            (static_cast<u16>(battle.entities[i].screen_x) < best_x ||
             (static_cast<u16>(battle.entities[i].screen_x) == best_x &&
              static_cast<u16>(battle.entities[i].screen_y) < best_y))) {
            best = static_cast<u8>(i);
            best_x = static_cast<u16>(battle.entities[i].screen_x);
            best_y = static_cast<u16>(battle.entities[i].screen_y);
        }
    }
    if (best == 0xFFU) {
        return 0U;
    }
    battle.sel_entity = best;
    return 1U;
}

/* Move selection to previous display entity to the left */
u8 UnitManager::select_prev_ent()
{
    BattleScene &battle = engine_.battle_mut();
    u8 best = 0xFFU;
    u16 best_x = 0U;
    u16 best_y = 0U;

    for (u16 i = 0U; static_cast<i16>(i) < static_cast<i16>(battle.entity_count); i++) {
        if (i != static_cast<u16>(battle.sel_entity) &&
            (static_cast<u16>(battle.entities[i].screen_x) < static_cast<u16>(battle.entities[battle.sel_entity].screen_x) ||
             (battle.entities[i].screen_x == battle.entities[battle.sel_entity].screen_x &&
              static_cast<u16>(battle.entities[i].screen_y) < static_cast<u16>(battle.entities[battle.sel_entity].screen_y))) &&
            (static_cast<u16>(battle.entities[i].screen_x) > best_x ||
             (static_cast<u16>(battle.entities[i].screen_x) == best_x &&
              static_cast<u16>(battle.entities[i].screen_y) > best_y))) {
            best = static_cast<u8>(i);
            best_x = static_cast<u16>(battle.entities[i].screen_x);
            best_y = static_cast<u16>(battle.entities[i].screen_y);
        }
    }
    if (best == 0xFFU) {
        return 0U;
    }
    battle.sel_entity = best;
    return 1U;
}

/* Pick an off-screen unit to cull when world.units approaches the 600-unit cap */
u16 UnitManager::pick_cull_unit()
{
    const WorldState &world = engine_.world();
    u8 max_enemy_reg = 0xFFU;
    u8 max_friend_reg = 0xFFU;
    u16 max_enemy_cnt = 0U;
    u16 max_friend_cnt = 0U;

    for (u8 reg_idx = 0U; reg_idx < world.region_count; reg_idx++) {
        const Region *reg = world.regions[reg_idx].get();
        const u16 cnt = reg->total_units;
        if (reg->side == 0U && cnt > max_friend_cnt) {
            max_friend_reg = reg_idx;
            max_friend_cnt = cnt;
        }
        if (reg->side != 0U && cnt > max_enemy_cnt) {
            max_enemy_reg = reg_idx;
            max_enemy_cnt = cnt;
        }
    }

    if (max_enemy_reg != 0xFFU && max_enemy_cnt > 14U) {
        const u16 start_idx = engine_.rand_range(static_cast<i16>(world.unit_count));
        u16 i = start_idx;
        do {
            const Unit *u = &world.units[i];
            if (u->region_idx == max_enemy_reg && engine_.construction().tile_in_view(u->x, u->y) == 0U) {
                return i;
            }
            i++;
            if (i >= world.unit_count) i = 0U;
        } while (i != start_idx);
    }

    if (max_friend_reg != 0xFFU && max_friend_cnt > 29U) {
        const u16 start_idx = engine_.rand_range(static_cast<i16>(world.unit_count));
        u16 i = start_idx;
        do {
            const Unit *u = &world.units[i];
            if (u->region_idx == max_friend_reg &&
                engine_.construction().tile_in_view(u->x, u->y) == 0U &&
                (u->order_flags & (to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Home))) == 0U) {
                return i;
            }
            i++;
            if (i >= world.unit_count) i = 0U;
        } while (i != start_idx);
    }

    return engine_.rand_range(static_cast<i16>(world.unit_count));
}

/* Compute a unit's effective Armor Class (base AC - armor bonus - Dex mod). */
i8 UnitManager::calc_ac(const Unit *unit) const
{
    const UnitDef *def = &kUnitDefs[unit->unit_type];

    if (def->char_class == -1) {
        return def->base_ac;
    }
    return static_cast<i8>(def->base_ac - BattleSim::get_ac_bonus(unit) -
                           engine_.battle_sim().get_stat_mod(unit->region_idx, 3U));
}

} // namespace stronghold
