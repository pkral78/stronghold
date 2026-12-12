/*
 * economy.cpp: Region economy, food/income formulas, morale, training, AI expansion & visibility.
 */
#include <cstdio>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

namespace {

inline u16 &map_flags_at(WorldState &world, int x, int y)
{
    return world.map_flags[y * 148 + x];
}

inline i8 &map_elev_at(WorldState &world, int x, int y)
{
    return world.map_elev[y * 148 + x];
}

inline u16 &map_obj_at(WorldState &world, int x, int y)
{
    return world.map_objs[x * 60 + y];
}

u8 econ_tile_flat_dry(GameEngine &engine, int x, int y)
{
    WorldState &world = engine.world_mut();
    int e0, e1, mn, mx;

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        world.flat_fail_reason = 2;
        return 0;
    }
    if ((map_flags_at(world, x, y) & 3U) != 0 || (map_flags_at(world, x, y + 1) & 3U) != 0) {
        world.flat_fail_reason = 1;
        return 0;
    }
    e0 = static_cast<int>(map_elev_at(world, x, y + 1));
    e1 = static_cast<int>(map_elev_at(world, x + 1, y + 1));
    mn = e0;
    mx = e0;
    if (e1 < mn) mn = e1;
    if (e1 > mx) mx = e1;
    if (mx - mn < 9) {
        world.flat_fail_reason = 3;
        return 1;
    }
    return 0;
}

u16 econ_halve_for_dwarf(GameEngine &engine, u8 reg_idx, u16 val)
{
    if (engine.world().regions[reg_idx]->char_class == 4) {
        val >>= 1;
    }
    return val;
}

i16 econ_scale_farm(GameEngine &engine, u8 reg_idx, i16 val)
{
    const Region *reg = engine.world().regions[reg_idx].get();
    u16 bonus = reg->fund_share;

    if (bonus >= 10U) {
        val = static_cast<i16>(static_cast<u16>(val) << 1);
    } else if (bonus != 0) {
        val = static_cast<i16>((static_cast<u32>(static_cast<u16>(val)) * static_cast<u32>(bonus + 10U)) / 10U);
    }
    if (reg->char_class == 6) {
        val = static_cast<i16>((static_cast<u32>(static_cast<u16>(val)) * 150U) / 100U);
    }
    return val;
}

u8 econ_calc_unit_cap(GameEngine &engine, u8 reg_idx)
{
    WorldState &world = engine.world_mut();
    Region *reg = world.regions[reg_idx].get();
    u8 cap;

    if (reg->side == 0) {
        u8 base = static_cast<u8>(reg->total_units / 10U);
        cap = static_cast<u8>(base + 2U);
        if (reg->food_prod >= static_cast<u16>((reg->population * 3U) >> 1)) {
            cap = static_cast<u8>(base + 4U);
        }
    } else {
        cap = static_cast<u8>(world.monster_threat / 2U + 1U);
    }
    if (cap > 10) {
        cap = 10;
    }
    reg->unit_size_cap = cap;
    return cap;
}

u8 econ_try_recruit(GameEngine &engine, int unit_idx)
{
    WorldState &world = engine.world_mut();
    Unit *u = &world.units[unit_idx];
    u8 reg_idx = u->region_idx;

    if (reg_idx == 0xFF) {
        return 0;
    }
    if ((kUnitDefs[u->unit_type].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        return 0;
    }
    const Region *reg = world.regions[reg_idx].get();
    if (reg->side == 0 && reg->housing < reg->population) {
        return 0;
    }
    u8 tier = 3;
    while (tier != 0 && reg->recruit_avail[tier - 1] == 0) {
        tier--;
    }
    if (u->count < static_cast<u8>(reg->unit_size_cap + tier)) {
        u->count++;
        return 1;
    }
    return 0;
}

void econ_demolish_obj(GameEngine &engine, int obj_idx, u8 *dirty_out, u8 reg_idx)
{
    WorldState &world = engine.world_mut();
    const TileDef *td = &world.tile_defs[obj_idx];
    i16 ox = td->x;
    i16 oy = td->y;

    for (u16 i = 0; i < world.build_queue_count; i++) {
        if (world.build_queue[i].x == ox && world.build_queue[i].y == oy) {
            return;
        }
    }
    u8 bldg_id = td->bldg_id;
    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) != 0) {
        return;
    }
    if (region_reveal_tile(engine, static_cast<u8>(ox), static_cast<u8>(oy))) {
        *dirty_out = 1;
    }
    build_queue(engine, 0, ox, oy, dirty_out, reg_idx);
    if (kBldgDefs[bldg_id].width_tiles > 1) {
        build_queue(engine, 0, static_cast<i16>(ox + 1), oy, dirty_out, reg_idx);
        if (kBldgDefs[bldg_id].width_tiles > 3) {
            build_queue(engine, 0, static_cast<i16>(ox + 2), oy, dirty_out, reg_idx);
            build_queue(engine, 0, static_cast<i16>(ox + 3), oy, dirty_out, reg_idx);
        }
    }
}

u32 econ_base_train_xp(GameEngine &engine, Unit *u)
{
    const Region *reg = engine.world().regions[u->region_idx].get();
    u16 lvl = static_cast<u16>(static_cast<u16>(reg->train_speed) + 1U);

    if (static_cast<u16>(u->level) < lvl) {
        lvl = static_cast<u16>(u->level);
    }
    if (lvl > 0x24U) {
        lvl = 0x24U;
    }
    u8 cls = static_cast<u8>(reg->char_class);
    if (cls == 0xFF) {
        cls = 0;
    }
    while (kXpTables[cls][lvl] == 0 && lvl != 0) {
        lvl--;
    }
    return kXpTables[cls][lvl] / 30U;
}

void econ_try_equip_weapon(GameEngine &engine, int unit_idx)
{
    WorldState &world = engine.world_mut();
    Unit *u = &world.units[unit_idx];
    u8 reg_idx = u->region_idx;

    if (reg_idx == 0xFF) {
        return;
    }
    i8 cur = ent_get_unit_weapon_bonus(u);
    Region *reg = world.regions[reg_idx].get();
    for (i8 tier = 0; tier < 3; tier++) {
        i16 pool = reg->weap_avail[tier];
        if (pool != 0 && cur < tier) {
            reg->weap_avail[tier] = static_cast<i16>(pool - 1);
            u->equip_packed = static_cast<u8>(u->equip_packed - (u->equip_packed % 6) + static_cast<u8>(econ_wrap_mod6(tier)));
            return;
        }
    }
}

void econ_try_equip_armor(GameEngine &engine, int unit_idx)
{
    WorldState &world = engine.world_mut();
    Unit *u = &world.units[unit_idx];
    u8 reg_idx = u->region_idx;

    if (reg_idx == 0xFF) {
        return;
    }
    i8 cur = ent_get_ac_bonus(u);
    Region *reg = world.regions[reg_idx].get();
    for (i8 tier = 0; tier < 4; tier++) {
        i16 pool = reg->arm_avail[tier];
        if (pool != 0 && static_cast<int>(cur) < static_cast<int>(tier) + 1) {
            i8 best = tier;
            reg->arm_avail[tier] = static_cast<i16>(pool - 1);
            u->equip_packed = static_cast<u8>(u->equip_packed - ((u->equip_packed / 6) % 6) * 6);
            u8 uid = u->unit_type;
            if (kUnitDefs[uid].char_class == 3 && tier > 1) {
                best = 1;
            }
            if (kUnitDefs[uid].char_class == 1 && best > 2) {
                best = 2;
            }
            u->equip_packed = static_cast<u8>(u->equip_packed + static_cast<u8>(econ_wrap_mod6(static_cast<i8>(best + 1))) * 6);
            return;
        }
    }
}

void econ_try_equip_shield(GameEngine &engine, int unit_idx)
{
    WorldState &world = engine.world_mut();
    Unit *u = &world.units[unit_idx];
    u8 reg_idx = u->region_idx;

    if (reg_idx != 0xFF && (u->status_flags & to_raw(UnitStatus::Mirror)) == 0) {
        Region *reg = world.regions[reg_idx].get();
        if (reg->mirror_avail != 0) {
            reg->mirror_avail--;
            u->status_flags |= to_raw(UnitStatus::Mirror);
        }
    }
}

u32 econ_scale_xp(u32 xp, int bonus_pct)
{
    if (bonus_pct != 0) {
        xp = (xp * static_cast<u32>(bonus_pct + 100)) / 100U;
    }
    return xp;
}

u8 econ_tile_in_close_view(GameEngine &engine, u8 x, u8 y)
{
    return engine.view().is_tile_in_view(static_cast<i16>(x), static_cast<i16>(y), 2U) ? 1U : 0U;
}

u8 econ_can_build_tile(GameEngine &engine, int x, int y)
{
    WorldState &world = engine.world_mut();

    if (!econ_tile_flat_dry(engine, x, y)) {
        return 0;
    }
    u8 b = world.tile_defs[map_obj_at(world, x, y)].bldg_id;
    if (b != 0 && (kBldgDefs[b].flags & to_raw(BldgFlag::BuildOver)) == 0) {
        return 0;
    }
    if (x < 4) {
        return 0;
    }
    if (kBldgDefs[world.tile_defs[map_obj_at(world, x - 1, y)].bldg_id].width_tiles >= 2) return 0;
    if (kBldgDefs[world.tile_defs[map_obj_at(world, x - 2, y)].bldg_id].width_tiles >= 3) return 0;
    if (kBldgDefs[world.tile_defs[map_obj_at(world, x - 3, y)].bldg_id].width_tiles >= 4) return 0;

    for (u16 i = 0; i < world.build_queue_count; i++) {
        if (world.build_queue[i].y == y &&
            x >= world.build_queue[i].x &&
            x < world.build_queue[i].x + static_cast<int>(kBldgDefs[world.build_queue[i].bldg_id].width_tiles)) {
            return 0;
        }
    }
    return 1;
}

u8 econ_tile_owned_safe(GameEngine &engine, int x, int y, u8 reg_idx, u16 mask)
{
    WorldState &world = engine.world_mut();
    if (world.tile_defs[map_obj_at(world, x, y)].region_idx != reg_idx) {
        return 0;
    }
    int sx = static_cast<int>(offscreen_tile_to_map_x(static_cast<i16>(x)));
    u16 m = 0;
    for (int k = -2; k < 2; k++) {
        m |= map_flags_at(world, sx + k, y);
    }
    return ((m & mask) == 0) ? 1 : 0;
}

u16 econ_find_monster_upgrade(GameEngine &engine, int x, int y)
{
    WorldState &world = engine.world_mut();
    u16 obj = map_obj_at(world, x, y);

    if (obj >= 0xF8U || build_find_at(engine, static_cast<i16>(x), static_cast<i16>(y)) != -1) {
        return 0;
    }
    u8 b = world.tile_defs[obj].bldg_id;
    if ((kBldgDefs[b].flags & to_raw(BldgFlag::Rock)) == 0 && (kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) == 0) {
        return 0;
    }
    return static_cast<u16>(b);
}

u16 econ_find_forest_upgrade(GameEngine &engine, int x, int y, u8 reg_idx)
{
    WorldState &world = engine.world_mut();
    if ((world.regions[reg_idx]->flags & to_raw(RegionFlag::AutoExpand)) != 0) {
        return 0;
    }
    u16 obj = map_obj_at(world, x, y);
    if (obj >= 0xF8U || build_find_at(engine, static_cast<i16>(x), static_cast<i16>(y)) != -1) {
        return 0;
    }
    u8 b = world.tile_defs[obj].bldg_id;
    if ((kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) == 0) {
        return 0;
    }
    if (kBldgDefs[b].tier == 0) {
        if (world.regions[reg_idx]->char_class == 5) {
            return static_cast<u16>(static_cast<u16>(b) + 0x18U);
        }
        return static_cast<u16>(static_cast<u16>(b) + 6U);
    }
    return static_cast<u16>(b);
}

u8 econ_tile_flat_safe(GameEngine &engine, int x, int y, u16 mask)
{
    WorldState &world = engine.world_mut();
    if (!econ_tile_flat_dry(engine, x, y)) {
        return 0;
    }
    return ((map_flags_at(world, x, y) & mask) == 0) ? 1 : 0;
}

u8 econ_dry_line_between(GameEngine &engine, u8 is_monster, int x1, int y1, int x2, int y2)
{
    WorldState &world = engine.world_mut();
    u8 toggle = 0;

    if (is_monster != 0) {
        return 1;
    }
    int sx = static_cast<int>(geom_sign_i16(static_cast<i16>(x2 - x1)));
    int sy = static_cast<int>(geom_sign_i16(static_cast<i16>(y2 - y1)));
    if (sx == 0 && sy == 0) {
        return 1;
    }

    for (;;) {
        int step_x = sx;
        int step_y = sy;
        if (sx != 0 && (map_flags_at(world, x1 + sx, y1) & 3U) != 0) {
            step_x = 0;
        }
        if (sy != 0 && (map_flags_at(world, x1, y1 + sy) & 3U) != 0) {
            step_y = 0;
        }
        if (step_x == 0 && step_y == 0) {
            return 0;
        }
        if (step_y == 0 || (step_x != 0 && toggle != 0)) {
            x1 += step_x;
            if (x1 == x2) {
                if (y1 == y2) return 1;
                sx = 0;
            }
        } else {
            y1 += step_y;
            if (y1 == y2) {
                if (x1 == x2) return 1;
                sy = 0;
            }
        }
        toggle = (toggle == 0) ? 1 : 0;
    }
}

u8 econ_find_active_build(GameEngine &engine, int *px, int *py, u8 reg_idx, u16 mask)
{
    WorldState &world = engine.world_mut();
    for (u16 i = 0; i < world.build_queue_count; i++) {
        if (world.build_queue[i].region_idx == reg_idx) {
            int sx = static_cast<int>(offscreen_tile_to_map_x(world.build_queue[i].x));
            int sy = static_cast<int>(world.build_queue[i].y);
            u16 m = 0;
            for (int k = -2; k < 2; k++) {
                m |= map_flags_at(world, sx + k, sy);
            }
            if ((m & mask) == 0) {
                *px = sx;
                *py = sy;
                return 1;
            }
        }
    }
    return 0;
}

u8 econ_pick_expand_tile(GameEngine &engine, int *px, int *py, u8 reg_idx, u8 mode, u8 low_gold)
{
    WorldState &world = engine.world_mut();
    int ox = *px;
    int oy = *py;
    u8 is_monster = world.regions[reg_idx]->side;
    u16 side_mask = static_cast<u16>(0x1000U << is_monster);

    if (econ_tile_owned_safe(engine, ox, oy, reg_idx, side_mask)) {
        return 0;
    }
    if (econ_find_active_build(engine, px, py, reg_idx, side_mask)) {
        return 0;
    }

    for (int r = 1; r < 0x94; r++) {
        for (int d = 0; d <= r; d++) {
            for (i8 sx = -1; sx < 2; sx = static_cast<i8>(sx + 2)) {
                for (i8 sy = -1; sy < 2; sy = static_cast<i8>(sy + 2)) {
                    *px = ox + static_cast<int>(sx) * d;
                    if (sx < 0) (*px)--;
                    *py = oy + static_cast<int>(sy) * r;
                    if (*px > 3 && *px < 0x90 && *py != 0 && *py < 0x3B) {
                        if (econ_tile_owned_safe(engine, *px, *py, reg_idx, side_mask)) return 0;
                        if (is_monster != 0 && econ_find_monster_upgrade(engine, *px, *py) != 0) return 1;
                        if (mode == 3 &&
                            econ_tile_flat_safe(engine, *px, *py, side_mask) &&
                            econ_dry_line_between(engine, is_monster, ox, oy, *px, *py)) return 0;
                        if ((mode & 1) == 0 && low_gold == 0 &&
                            econ_can_build_tile(engine, *px, *py) &&
                            econ_dry_line_between(engine, is_monster, ox, oy, *px, *py)) return 1;
                        if ((mode & 2) == 0 &&
                            econ_find_forest_upgrade(engine, *px, *py, reg_idx) != 0 &&
                            econ_dry_line_between(engine, is_monster, ox, oy, *px, *py)) return 1;
                    }

                    *px = ox + static_cast<int>(sx) * r;
                    if (sx < 0) (*px)--;
                    *py = oy + static_cast<int>(sy) * d;
                    if (*px > 3 && *px < 0x90 && *py != 0 && *py < 0x3B) {
                        if (econ_tile_owned_safe(engine, *px, *py, reg_idx, side_mask)) return 0;
                        if (is_monster != 0 && econ_find_monster_upgrade(engine, *px, *py) != 0) return 1;
                        if ((mode & 3) == 3 &&
                            econ_tile_flat_safe(engine, *px, *py, side_mask) &&
                            econ_dry_line_between(engine, is_monster, ox, oy, *px, *py)) return 0;
                        if ((mode & 1) == 0 && low_gold == 0 &&
                            econ_can_build_tile(engine, *px, *py) &&
                            econ_dry_line_between(engine, is_monster, ox, oy, *px, *py)) return 1;
                        if ((mode & 2) == 0 &&
                            econ_find_forest_upgrade(engine, *px, *py, reg_idx) != 0 &&
                            econ_dry_line_between(engine, is_monster, ox, oy, *px, *py)) return 1;
                    }
                }
            }
        }
    }

    if ((mode & 1) == 0) {
        world.regions[reg_idx]->flags |= to_raw(RegionFlag::AutoBuild);
    }
    *px = ox;
    *py = oy;
    return 0;
}

u16 econ_pick_ai_bldg(GameEngine &engine, u8 reg_idx, int x, int y)
{
    const Region *reg = engine.world().regions[reg_idx].get();
    u16 b;

    if ((reg->flags & to_raw(RegionFlag::AutoBuild)) != 0 && (reg->flags & to_raw(RegionFlag::AutoExpand)) != 0) {
        return 0;
    }

    if (reg->side == 0) {
        b = econ_find_forest_upgrade(engine, x, y, reg_idx);
        if ((kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) != 0) {
            return b;
        }
        if ((reg->flags & to_raw(RegionFlag::AutoBuild)) != 0) {
            return 0;
        }
        if (reg->gold == 0) {
            return 0;
        }
        if (reg->food_prod < static_cast<u16>((reg->population * 3U) >> 2)) {
            return 0;
        }
        b = static_cast<u16>(build_select_group_rand_bldg(engine, build_select_region_class(engine, reg_idx)));
        if (reg->gold < static_cast<i32>(kBldgDefs[b].cost)) {
            return 0;
        }
        return b;
    }

    b = econ_find_monster_upgrade(engine, x, y);
    if ((kBldgDefs[b].flags & to_raw(BldgFlag::Rock)) != 0) {
        if (engine.rand_range(0x14) == 0) return 0x72;
        if (engine.rand_range(4) == 0) return 0x71;
        return 0x70;
    }
    if (engine.rand_range(2) == 0 && (kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) != 0) {
        if (kBldgDefs[b].tier == 0) {
            b = static_cast<u16>(b + 6U);
        }
        return b;
    }
    if (engine.rand_range(8) == 0 ||
        (engine.rand_range(3) == 0 && reg->food_prod < reg->population)) {
        return static_cast<u16>(engine.rand_range(3) + 1U);
    }
    if (engine.rand_range(0x0C) == 0) {
        b = static_cast<u16>(engine.rand_range(3) + 0x2BU);
        if (reg->gold >= static_cast<i32>(kBldgDefs[b].cost)) {
            return b;
        }
    }
    if (engine.rand_range(0x0C) == 0) {
        b = static_cast<u16>(engine.rand_range(3) + 0xECU);
        if (reg->gold >= static_cast<i32>(kBldgDefs[b].cost)) {
            return b;
        }
    }
    {
        u8 base = kUnitDefs[reg->unit_type].lair_bldg_base;
        b = static_cast<u16>(static_cast<u16>(base) + engine.rand_range(3));
        if (reg->gold < static_cast<i32>(kBldgDefs[b].cost)) {
            return static_cast<u16>(base);
        }
        return b;
    }
}

} // namespace

const char *region_get_class_name(GameEngine &engine, u8 reg_idx)
{
    u8 cls = static_cast<u8>(engine.world().regions[reg_idx]->char_class);
    if (cls < 7) {
        return kClassSingular[cls];
    }
    return "monster";
}

i16 econ_calc_bldg_food(GameEngine &engine, u8 bldg_id, u8 reg_idx, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    u16 val;

    if (kBldgDefs[bldg_id].group_id == 0x16) {
        return 0;
    }
    if (kBldgDefs[bldg_id].food_or_trade == 0) {
        return 0;
    }

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0) {
        val = econ_halve_for_dwarf(engine, reg_idx, static_cast<u16>(kBldgDefs[bldg_id].food_or_trade));
    } else if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) != 0) {
        val = static_cast<u16>(econ_scale_farm(engine, reg_idx, static_cast<i16>(kBldgDefs[bldg_id].food_or_trade)));
    } else {
        val = static_cast<u16>(kBldgDefs[bldg_id].food_or_trade);
    }

    if (val == 0) {
        return 0;
    }

    if (kBldgDefs[bldg_id].group_id == 0x19) {
        if (world.cur_season == 0) {
            if (world.season_day < 15U) {
                val >>= 2;
            } else {
                val >>= 1;
            }
        } else if (world.cur_season == 2) {
            val = static_cast<u16>(val + (val >> 2));
        }
        return static_cast<i16>(val);
    }

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) != 0) {
        switch (render3d_tile_slope_class(engine, x, y)) {
        case 1:
            val = static_cast<u16>(val << 1);
            break;
        case 2:
            val = static_cast<u16>((val * 3U) >> 1);
            break;
        case 3:
            val = static_cast<u16>((val * 3U) >> 2);
            break;
        case 4:
            val = static_cast<u16>((val * 3U) >> 3);
            break;
        }
    }

    if (world.cur_season == 1) {
        val = static_cast<u16>(val + (val >> 2));
    } else if (world.cur_season == 2) {
        val >>= 2;
    }
    return static_cast<i16>(val);
}

i16 econ_calc_bldg_income(GameEngine &engine, u8 bldg_id, u8 reg_idx, i16 x, i16 y)
{
    const WorldState &world = engine.world();
    (void)x;
    (void)y;

    i16 val = kBldgDefs[bldg_id].income;
    if (val == 0) {
        return 0;
    }
    if (kBldgDefs[bldg_id].group_id == 0x19) {
        if (world.cur_season == 0) {
            if (world.season_day < 15U) {
                val = static_cast<i16>(static_cast<u16>(val) >> 2);
            } else {
                val = static_cast<i16>(static_cast<u16>(val) >> 1);
            }
        } else if (world.cur_season == 2) {
            val = static_cast<i16>(static_cast<u16>(val) + (static_cast<u16>(val) >> 2));
        }
        return val;
    }
    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0) {
        return static_cast<i16>(econ_halve_for_dwarf(engine, reg_idx, static_cast<u16>(val)));
    }
    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) != 0) {
        val = econ_scale_farm(engine, reg_idx, val);
        if (world.cur_season == 1) {
            val = static_cast<i16>(val + (val / 4));
        } else if (world.cur_season == 2) {
            val = static_cast<i16>(val / 4);
        }
        return val;
    }
    return val;
}

/* Recomputes all regional economic, storage, training, equipment, and morale totals. */
void region_init_ai(GameEngine &engine, u8 reg_idx)
{
    WorldState &world = engine.world_mut();
    u16 pop = 0;
    u16 food_prod = 10;
    i16 income = 0;
    u16 housing = 0;
    u16 weap_prod[3];
    u16 arm_prod[3];
    u16 cap_bonus[3];
    u16 zero_82 = 0;
    u32 vault_cap;
    u32 granary_cap = 0;
    u16 farm_bonus = 0;
    u16 train_bldgs[4];

    if (reg_idx == 0xFF) {
        return;
    }
    Region *reg = world.regions[reg_idx].get();

    std::memset(weap_prod, 0, sizeof(weap_prod));
    std::memset(arm_prod, 0, sizeof(arm_prod));
    std::memset(reg->build_tier_cap, 0, sizeof(reg->build_tier_cap));
    std::memset(cap_bonus, 0, sizeof(cap_bonus));

    if (world.difficulty == 1) {
        vault_cap = 4000U;
    } else if (world.difficulty == 2) {
        vault_cap = 3000U;
    } else {
        vault_cap = 2000U;
    }
    std::memset(train_bldgs, 0, sizeof(train_bldgs));

    for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
        world.tile_defs[i].active_flags &= static_cast<u8>(~TILE_ACT_VISITED);
    }

    u16 side_mask = static_cast<u16>(0x1000U << reg->side);
    reg->thief_count = 0;
    std::memset(reg->thief_tiers, 0, sizeof(reg->thief_tiers));
    if (reg->side != 0) {
        reg->flags &= static_cast<u8>(~(to_raw(RegionFlag::AutoBuild) | to_raw(RegionFlag::AutoExpand)));
    } else {
        reg->flags |= to_raw(RegionFlag::AutoExpand);
    }
    reg->flags &= static_cast<u8>(~to_raw(RegionFlag::Observatory));
    reg->max_trade = 0;
    reg->mirror_prod = 0;
    reg->mason_count = 0;
    reg->masterwork_pct = 0;

    u8 uid = reg->unit_type;
    u8 is_mage = (kUnitDefs[uid].char_class == 1) ? 1 : 0;
    u8 is_f_or_e = (kUnitDefs[uid].char_class == 0 || kUnitDefs[uid].char_class == 5) ? 1 : 0;
    reg->border_bldgs = 0;
    world.has_xp_bldg = 0;

    for (u16 obj = 0xF8U; obj < world.tile_def_count; obj++) {
        TileDef *td = &world.tile_defs[obj];
        if (td->region_idx != reg_idx) {
            continue;
        }
        u8 bldg_id = td->bldg_id;
        int sx = static_cast<int>(offscreen_tile_to_map_x(td->x));
        int sy = static_cast<int>(td->y);

        u16 mask_here = 0;
        for (u8 k = 0; k < 4; k++) {
            mask_here |= (map_flags_at(world, sx + static_cast<int>(k) - 2, sy) & 0x3000U);
        }
        u16 mask_south = 0;
        if ((kBldgDefs[bldg_id].wall_flags & 3) == 1) {
            for (u8 k = 0; k < 4; k++) {
                mask_south |= (map_flags_at(world, sx + static_cast<int>(k) - 2, sy + 1) & 0x3000U);
            }
        }
        if ((mask_here & side_mask) == 0 && (mask_south & side_mask) == 0) {
            continue;
        }

        td->active_flags |= (TILE_ACT_STAFFED | TILE_ACT_VISITED);

        switch (kBldgDefs[bldg_id].group_id) {
        case 0x07:
            reg->thief_count++;
            break;
        case 0x0E:
            cap_bonus[kBldgDefs[bldg_id].tier - 1] =
                static_cast<u16>(cap_bonus[kBldgDefs[bldg_id].tier - 1] + 5U);
            break;
        case 0x0F:
            reg->build_tier_cap[kBldgDefs[bldg_id].tier - 1] =
                static_cast<u8>(reg->build_tier_cap[kBldgDefs[bldg_id].tier - 1] + 3U);
            break;
        case 0x11:
            reg->mirror_prod++;
            reg->flags |= to_raw(RegionFlag::Observatory);
            break;
        case 0x12:
            reg->border_bldgs++;
            break;
        case 0x14:
            reg->flags &= static_cast<u8>(~to_raw(RegionFlag::AutoExpand));
            break;
        case 0x15:
            reg->mason_count++;
            break;
        case 0x16:
            reg->max_trade = static_cast<i16>(static_cast<u16>(reg->max_trade) + static_cast<u16>(kBldgDefs[bldg_id].food_or_trade));
            break;
        case 0x17:
            if (reg->side == 0) {
                world.has_xp_bldg = 1;
            }
            break;
        case 0x1A:
            reg->thief_tiers[kBldgDefs[bldg_id].tier - 1]++;
            break;
        case 0x1C:
            reg->masterwork_pct = static_cast<u8>(reg->masterwork_pct + kBldgDefs[bldg_id].tier * 3U);
            if (reg->masterwork_pct > 100) {
                reg->masterwork_pct = 100;
            }
            break;
        }

        if (kBldgDefs[bldg_id].group_id == 0x13) {
            vault_cap += static_cast<u32>(kBldgDefs[bldg_id].storage_cap);
        } else {
            granary_cap += static_cast<u32>(kBldgDefs[bldg_id].storage_cap);
        }

        if (kBldgDefs[bldg_id].group_id == 0x1D) {
            if (!is_mage) {
                arm_prod[kBldgDefs[bldg_id].tier - 1] =
                    static_cast<u16>(arm_prod[kBldgDefs[bldg_id].tier - 1] + static_cast<u16>(kBldgDefs[bldg_id].craft_prod));
            }
        } else if (kBldgDefs[bldg_id].group_id == 0x10) {
            if (is_mage) {
                arm_prod[kBldgDefs[bldg_id].tier - 1] =
                    static_cast<u16>(arm_prod[kBldgDefs[bldg_id].tier - 1] + static_cast<u16>(kBldgDefs[bldg_id].craft_prod));
            }
        } else if (kBldgDefs[bldg_id].craft_prod != 0) {
            if (kBldgDefs[bldg_id].group_id == 0x0D) {
                if (is_f_or_e) {
                    weap_prod[kBldgDefs[bldg_id].tier - 1] =
                        static_cast<u16>(weap_prod[kBldgDefs[bldg_id].tier - 1] + static_cast<u16>(kBldgDefs[bldg_id].craft_prod));
                }
            } else {
                weap_prod[kBldgDefs[bldg_id].tier - 1] =
                    static_cast<u16>(weap_prod[kBldgDefs[bldg_id].tier - 1] + static_cast<u16>(kBldgDefs[bldg_id].craft_prod));
            }
        }

        housing = static_cast<u16>(housing + static_cast<u16>(kBldgDefs[bldg_id].housing));
        if (obj >= 0xF8U) {
            food_prod = static_cast<u16>(food_prod + static_cast<u16>(econ_calc_bldg_food(engine, bldg_id, reg_idx, td->x, td->y)));
            income = static_cast<i16>(income + econ_calc_bldg_income(engine, bldg_id, reg_idx, td->x, td->y));
        }

        if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Training)) != 0 &&
            (reg->char_class == -1 || (static_cast<u16>(kBldgDefs[bldg_id].class_mask) & (1U << static_cast<u8>(reg->char_class))) != 0) &&
            kBldgDefs[bldg_id].tier <= 3) {
            train_bldgs[kBldgDefs[bldg_id].tier]++;
        }

        if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Market)) != 0) {
            farm_bonus = static_cast<u16>(farm_bonus + static_cast<u16>(kBldgDefs[bldg_id].tier));
        }
    }

    for (u16 i = 0; i < world.unit_count; i++) {
        if (world.units[i].region_idx == reg_idx) {
            pop = static_cast<u16>(pop + static_cast<u16>(world.units[i].count));
        }
    }

    u8 thieves = reg->thief_count;
    for (int tier = 2; tier >= 0; tier--) {
        if (reg->thief_tiers[tier] > thieves) {
            reg->thief_tiers[tier] = thieves;
            thieves = 0;
        } else {
            thieves = static_cast<u8>(thieves - reg->thief_tiers[tier]);
        }
    }
    int steal_pct = 0;
    for (int tier = 0; tier < 3; tier++) {
        steal_pct += static_cast<int>(reg->thief_tiers[tier]) * (tier + 1) * 3;
    }
    reg->thief_tiers[0] = (steal_pct >= 50) ? 50 : static_cast<u8>(steal_pct);

    reg->recruit_cap[0] = cap_bonus[0];
    reg->recruit_cap[1] = cap_bonus[1];
    reg->recruit_cap[2] = cap_bonus[2];

    u16 max_train = (train_bldgs[1] > 5U) ? 5U : train_bldgs[1];
    if (max_train + train_bldgs[2] > 10U) {
        max_train = 10U;
    } else {
        max_train = static_cast<u16>(max_train + train_bldgs[2]);
    }
    max_train = static_cast<u16>(max_train + train_bldgs[3]);

    if (train_bldgs[3] > 0) {
        reg->max_train_lvl = 0xFF;
    } else if (train_bldgs[2] > 0) {
        reg->max_train_lvl = 12;
    } else if (train_bldgs[1] > 0) {
        reg->max_train_lvl = 8;
    } else {
        reg->max_train_lvl = 4;
    }

    reg->unused_82 = zero_82;
    if (static_cast<i32>(granary_cap) > 0xFFFF) {
        reg->granary_cap = 0xFFFFU;
    } else {
        reg->granary_cap = granary_cap;
    }

    reg->housing = housing;
    reg->population = pop;
    reg->food_prod = food_prod;
    reg->income = income;
    reg->vault_cap = vault_cap;
    reg->weap_prod[0] = weap_prod[0];
    reg->weap_prod[1] = weap_prod[1];
    reg->weap_prod[2] = weap_prod[2];
    reg->arm_prod[0] = arm_prod[0];
    reg->arm_prod[1] = arm_prod[1];
    reg->arm_prod[2] = arm_prod[2];
    reg->fund_share = farm_bonus;
    reg->train_speed = (max_train <= 0xFFU) ? static_cast<u8>(max_train) : 0xFF;

    reg->morale = region_calc_morale(engine, reg_idx);
    econ_calc_unit_cap(engine, reg_idx);
}

i8 econ_wrap_mod6(i8 val)
{
    if (val < 0) {
        val = static_cast<i8>(val + 6);
    }
    return val;
}

void econ_tick(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    EngineConfig &cfg = engine.config_mut();
    u8 any_starved = 0;
    u8 redraw_mini = 0;
    u16 i, j, deficit, draw_amt, trade_amt, tax;
    u8 bldg_id, owner, is_enemy, p_reg, uid, party;
    u8 pct_build, pct_train, pct_recruit, roll;
    u8 do_recruit, do_train, do_build, starving;
    int xp_bonus, processed, sx, sy, excess, max_roll;
    i32 steal;
    Region *reg;
    Region *other;
    Unit *u;

    if (cfg.suppress_msgs != 0) {
        return;
    }

    for (i = 0xF8U; i < world.tile_def_count; i++) {
        world.tile_defs[i].active_flags &= static_cast<u8>(~(TILE_ACT_STAFFED | TILE_ACT_VISITED));
    }

    for (i = 0; i < static_cast<u16>(world.region_count); i++) {
        if (world.regions[i]->is_active != 0) {
            region_init_ai(engine, static_cast<u8>(i));
        }
    }

    cfg.sub_err = 0x3E;
    if (cfg.debug_flag != 0) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    /* Unoccupied building decay */
    for (j = 0xF8U; j < world.tile_def_count; j++) {
        TileDef *td = &world.tile_defs[j];
        if ((td->active_flags & (TILE_ACT_STAFFED | TILE_ACT_VISITED)) == 0) {
            owner = td->region_idx;
            max_roll = (owner == 0xFF || world.regions[owner]->side == 0) ? 150 : 1500;
            if (td->condition != 0) {
                if (static_cast<int>(engine.rand_range(static_cast<i16>(max_roll))) <
                    static_cast<int>(100 - kBldgDefs[td->bldg_id].durability)) {
                    bldg_id = td->bldg_id;
                    td->condition--;
                    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) == 0 &&
                        (td->condition == 0 || (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Market)) != 0)) {
                        econ_demolish_obj(engine, static_cast<int>(j), &redraw_mini, td->region_idx);
                    } else if ((kBldgHasVariant[bldg_id] ||
                                kBldgDefs[bldg_id].wall_flags == 0x10) &&
                               econ_tile_in_close_view(engine, static_cast<u8>(td->x), static_cast<u8>(td->y))) {
                        redraw_mini = 1;
                    }
                }
            }
        }
    }

    cfg.sub_err = 0x43;
    if (cfg.debug_flag != 0) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    /* Per-region treasury, food, housing, equipment production & theft */
    for (i = 0; i < static_cast<u16>(world.region_count); i++) {
        reg = world.regions[i].get();
        if (reg->is_active == 0) {
            continue;
        }
        reg->last_trade = 0;
        is_enemy = reg->side;
        starving = (is_enemy == 0 &&
                    reg->food_prod < (reg->population >> 1)) ? 1 : 0;

        if (reg->gold + static_cast<i32>(reg->income) < 0) {
            for (j = 0xF8U; j < world.tile_def_count; j++) {
                TileDef *td = &world.tile_defs[j];
                bldg_id = td->bldg_id;
                if (td->region_idx == static_cast<u8>(i) && kBldgDefs[bldg_id].income < 0) {
                    if (reg->gold + static_cast<i32>(kBldgDefs[bldg_id].income) < 0) {
                        if (is_enemy == 0 && td->condition != 0) {
                            if (static_cast<u8>(engine.rand_range(100)) >= kBldgDefs[bldg_id].durability) {
                                if (td->condition != 0) {
                                    td->condition--;
                                }
                                if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) == 0 &&
                                    (td->condition == 0 || (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Market)) != 0)) {
                                    econ_demolish_obj(engine, static_cast<int>(j), &redraw_mini, static_cast<u8>(i));
                                } else if ((kBldgHasVariant[bldg_id] ||
                                            kBldgDefs[bldg_id].wall_flags == 0x10) &&
                                           econ_tile_in_close_view(engine, static_cast<u8>(td->x), static_cast<u8>(td->y))) {
                                    redraw_mini = 1;
                                }
                            }
                        }
                    } else {
                        reg->gold += static_cast<i32>(kBldgDefs[bldg_id].income);
                    }
                }
            }
            reg->gold = 0;
        } else {
            if (is_enemy == 0 && reg->income > 0) {
                tax = static_cast<u16>(reg->income / 10);
            } else {
                tax = 0;
            }
            world.common_fund += static_cast<i32>(static_cast<i16>(tax));
            reg->gold += static_cast<i32>(static_cast<int>(reg->income) - static_cast<int>(static_cast<i16>(tax)));
        }

        /* Food consumption / granary / market / starvation */
        if ((kUnitDefs[reg->unit_type].flags1 & UDEF1_NO_FOOD_NEED) == 0) {
            if (reg->food_prod < reg->population) {
                deficit = static_cast<u16>(reg->population - reg->food_prod);
                if (reg->food_stored > 0) {
                    if (reg->food_stored > static_cast<i32>(deficit)) {
                        draw_amt = deficit;
                    } else {
                        draw_amt = static_cast<u16>(reg->food_stored);
                    }
                    deficit = static_cast<u16>(deficit - draw_amt);
                    reg->food_stored -= static_cast<i32>(draw_amt);
                }
                if (deficit != 0) {
                    trade_amt = deficit;
                    if (trade_amt > static_cast<u16>(reg->max_trade)) {
                        trade_amt = static_cast<u16>(reg->max_trade);
                    }
                    if (reg->gold < static_cast<i32>(trade_amt)) {
                        trade_amt = static_cast<u16>(reg->gold);
                    }
                    reg->gold -= static_cast<i32>(trade_amt);
                    deficit = static_cast<u16>(deficit - trade_amt);
                    reg->last_trade = static_cast<i16>(trade_amt);
                }
                if (is_enemy == 0) {
                    for (j = 0; deficit != 0 && j < static_cast<u16>(world.region_count); j++) {
                        other = world.regions[j].get();
                        if (other->is_active != 0 && other->side == 0 &&
                            other->food_stored != 0) {
                            if (other->food_stored > static_cast<i32>(deficit)) {
                                draw_amt = deficit;
                            } else {
                                draw_amt = static_cast<u16>(other->food_stored);
                            }
                            deficit = static_cast<u16>(deficit - draw_amt);
                            other->food_stored -= static_cast<i32>(draw_amt);
                        }
                    }
                }
                for (j = 0; j < world.unit_count && deficit != 0; j++) {
                    u = &world.units[j];
                    if (u->in_combat == 0 && u->region_idx == static_cast<u8>(i) && (starving || u->count > 1)) {
                        if (u->count != 0) {
                            if (cfg.debug_flag != 0) {
                                std::printf("kill 3\r");
                            }
                            u->count--;
                            if (u->count == 0) {
                                any_starved = 1;
                            }
                        }
                        deficit--;
                    }
                }
            } else {
                reg->food_stored += static_cast<i32>(reg->food_prod - reg->population);
            }
        }

        /* Sell surplus granary food above capacity */
        if (reg->food_stored > static_cast<i32>(reg->granary_cap)) {
            if (reg->food_stored - static_cast<i32>(reg->granary_cap) <= static_cast<i32>(static_cast<u16>(reg->max_trade))) {
                trade_amt = static_cast<u16>(reg->food_stored - static_cast<i32>(reg->granary_cap));
            } else {
                trade_amt = static_cast<u16>(reg->max_trade);
            }
            reg->last_trade = static_cast<i16>(-static_cast<int>(trade_amt));
            reg->gold += static_cast<i32>(trade_amt);
            reg->food_stored = static_cast<i32>(reg->granary_cap);
        }

        /* Overcrowding attrition */
        if (reg->housing < reg->population &&
            (kUnitDefs[reg->unit_type].flags1 & UDEF1_WILD_MONSTER) == 0) {
            deficit = static_cast<u16>(reg->population - reg->housing);
            for (j = 0; j < world.unit_count && deficit != 0; j++) {
                u = &world.units[j];
                if (u->region_idx == static_cast<u8>(i) && u->in_combat == 0 &&
                    u->dest_x == 0 && u->dest_y == 0 &&
                    u->count > 3) {
                    if (cfg.debug_flag != 0) {
                        std::printf("kill 2 \r");
                    }
                    u->count--;
                    deficit--;
                }
            }
        }

        ai_tick_war_timer(engine, static_cast<i16>(i));

        /* Refresh available weapon/armor/shield craft pools */
        reg->weap_avail[0] = 0;
        reg->weap_avail[1] = 0;
        reg->weap_avail[2] = 0;
        reg->arm_avail[0] = 0;
        reg->arm_avail[1] = 0;
        reg->arm_avail[2] = 0;

        if (static_cast<u8>(engine.rand_range(100)) < reg->masterwork_pct) {
            reg->weap_avail[1] = static_cast<i16>(reg->weap_prod[0]);
        } else {
            reg->weap_avail[0] = static_cast<i16>(reg->weap_prod[0]);
        }
        if (static_cast<u8>(engine.rand_range(100)) < reg->masterwork_pct) {
            reg->weap_avail[2] = static_cast<i16>(reg->weap_prod[1]);
        } else {
            reg->weap_avail[1] = static_cast<i16>(static_cast<u16>(reg->weap_avail[1]) + reg->weap_prod[1]);
        }
        reg->weap_avail[2] = static_cast<i16>(static_cast<u16>(reg->weap_avail[2]) + reg->weap_prod[2]);

        if (static_cast<u8>(engine.rand_range(100)) < reg->masterwork_pct) {
            reg->arm_avail[1] = static_cast<i16>(reg->arm_prod[0]);
        } else {
            reg->arm_avail[0] = static_cast<i16>(reg->arm_prod[0]);
        }
        if (static_cast<u8>(engine.rand_range(100)) < reg->masterwork_pct) {
            reg->arm_avail[2] = static_cast<i16>(reg->arm_prod[1]);
        } else {
            reg->arm_avail[1] = static_cast<i16>(static_cast<u16>(reg->arm_avail[1]) + reg->arm_prod[1]);
        }
        if (static_cast<u8>(engine.rand_range(100)) < reg->masterwork_pct) {
            reg->arm_avail[3] = static_cast<i16>(reg->arm_prod[2]);
        } else {
            reg->arm_avail[2] = static_cast<i16>(static_cast<u16>(reg->arm_avail[2]) + reg->arm_prod[2]);
        }
        reg->mirror_avail = reg->mirror_prod;

        if (reg->side != 0 && reg->gold <= 0) {
            reg->gold = 50;
        }

        /* Thief guild skimming from allied player regions */
        if (reg->thief_tiers[0] != 0) {
            u16 pct = reg->thief_tiers[0];
            for (j = 0; j < static_cast<u16>(world.region_count); j++) {
                if (reg->gold >= static_cast<i32>(reg->vault_cap)) {
                    break;
                }
                other = world.regions[j].get();
                if (other->is_active != 0 && other->income > 0 &&
                    other->side == 0 && j != i) {
                    steal = static_cast<i32>((static_cast<u32>(static_cast<u16>(other->income)) * static_cast<u32>(pct)) / 100U);
                    if (static_cast<i32>(reg->vault_cap) - reg->gold < steal) {
                        steal = static_cast<i32>(reg->vault_cap) - reg->gold;
                    }
                    if (other->gold < steal) {
                        steal = other->gold;
                    }
                    reg->gold += steal;
                    other->gold -= steal;
                }
            }
        }

        if (reg->gold < 0) {
            reg->gold = 0;
        }
        if (reg->gold > static_cast<i32>(reg->vault_cap)) {
            reg->gold = static_cast<i32>(reg->vault_cap);
        }
    }

    cfg.sub_err = 0x40;
    if (cfg.debug_flag != 0) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    /* Mine depletion */
    for (j = 0xF8U; j < world.tile_def_count; j++) {
        TileDef *td = &world.tile_defs[j];
        if ((kBldgDefs[td->bldg_id].flags & to_raw(BldgFlag::Mine)) != 0) {
            if (td->mine_timer != 0) {
                td->mine_timer--;
            }
            if (td->mine_timer == 0) {
                u8 mine_owner = td->region_idx;
                if (mine_owner != 0xFF && world.regions[mine_owner]->side == 0) {
                    engine.events().on_music_track(0x51);
                    engine.events().on_message(
                        MsgTarget::CombatBar,
                        engine.fmt_temp("Mine exhausted at (%d, %d).",
                                        static_cast<int>(offscreen_tile_to_map_x(td->x)),
                                        static_cast<int>(td->y))
                    );
                    engine.events().on_wait_ticks(static_cast<u32>(cfg.msg_delay) * 2U + 0x24U);
                }
                econ_demolish_obj(engine, static_cast<int>(j), &redraw_mini, mine_owner);
            }
        }
    }

    cfg.sub_err = 0x42;
    if (cfg.debug_flag != 0) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    /* Mark tiles that have custom stance records */
    gfx_map_flags_and_rect(world.map_flags.data(), 0, 0, 0x93, 0x3B, 0xFFF7U);
    for (i = 0; i < world.tile_order_count; i++) {
        map_flags_at(world, world.tile_orders[i].x, world.tile_orders[i].y) |= 8U;
    }

    if (world.econ_unit_cursor >= world.unit_count) {
        world.econ_unit_cursor = 0;
        for (i = 0; i < static_cast<u16>(world.region_count); i++) {
            reg = world.regions[i].get();
            if (reg->is_active != 0) {
                reg->recruit_avail[0] = static_cast<i16>(reg->recruit_cap[0]);
                reg->recruit_avail[1] = static_cast<i16>(reg->recruit_cap[1]);
                reg->recruit_avail[2] = static_cast<i16>(reg->recruit_cap[2]);
            }
        }
    }

    processed = 0;
    p_reg = kingdom_find_player_region(engine);
    if (p_reg == 0xFF || world.has_xp_bldg == 0) {
        xp_bonus = 0;
    } else if (world.regions[p_reg]->castle_rank < 5) {
        xp_bonus = 40;
    } else {
        xp_bonus = static_cast<int>(world.regions[p_reg]->castle_rank) * 4 + 20;
    }

    /* Process up to 200 idle units per economy tick (build / train / recruit) */
    for (i = world.econ_unit_cursor; i < world.unit_count; i++) {
        u = &world.units[i];
        if (u->in_combat == 0 && u->dest_x == 0 && u->dest_y == 0) {
            uid = u->unit_type;
            is_enemy = kUnitDefs[uid].side;
            owner = u->region_idx;
            do_recruit = 0;
            do_train = 0;
            do_build = 0;
            pct_build = 0;
            pct_train = 0;
            pct_recruit = 0;

            if (kUnitDefs[uid].char_class == -1 || owner == 0xFF) {
                do_recruit = 1;
            } else {
                party = world.regions[owner]->party_idx;
                if (party < 5) {
                    sy = static_cast<int>(u->y);
                    sx = static_cast<int>(offscreen_tile_to_map_x(u->x));
                    if ((map_flags_at(world, sx, sy) & 8U) == 0) {
                        pct_recruit = 0x22;
                        pct_train = 0x21;
                        pct_build = 0x22;
                    } else {
                        orders_calc_stance_pcts(orders_find_for_tile(engine, static_cast<i16>(sx), static_cast<i16>(sy)),
                                                party, &pct_build, &pct_train, &pct_recruit);
                    }
                } else {
                    pct_recruit = 0x22;
                    pct_train = 0x21;
                    pct_build = 0x22;
                }
                roll = static_cast<u8>(engine.rand_range(100));
                if (roll < pct_recruit) {
                    do_recruit = 1;
                } else if (static_cast<u16>(roll) < static_cast<u16>(static_cast<u16>(pct_train) + static_cast<u16>(pct_recruit))) {
                    do_train = 1;
                } else {
                    do_build = 1;
                }
            }

            if (do_build && !build_advance_at(engine, u->x, u->y, is_enemy)) {
                if (pct_train == 0 && pct_recruit == 0) {
                    if (engine.rand_range(2) == 0) do_recruit = 1;
                    else do_train = 1;
                } else {
                    if (static_cast<u8>(engine.rand_range(static_cast<i16>(static_cast<int>(pct_train) + static_cast<int>(pct_recruit)))) < pct_recruit) {
                        do_recruit = 1;
                    } else {
                        do_train = 1;
                    }
                }
            }

            if (do_recruit && !econ_try_recruit(engine, static_cast<int>(i))) {
                do_train = 1;
            }

            if (do_train) {
                if (kUnitDefs[uid].char_class != -1 && owner != 0xFF) {
                    reg = world.regions[owner].get();
                    if (reg->side != 0 || u->level < reg->max_train_lvl) {
                        u32 xp = econ_scale_xp(
                            unit_apply_prime_req_xp(engine, u, (econ_base_train_xp(engine, u) * 3U) >> 1),
                            xp_bonus);
                        u->xp += xp;
                        combat_level_up_unit(engine, u);
                    }
                }
                econ_try_equip_weapon(engine, static_cast<int>(i));
                econ_try_equip_armor(engine, static_cast<int>(i));
                econ_try_equip_shield(engine, static_cast<int>(i));
            }

            if (owner != 0xFF) {
                reg = world.regions[owner].get();
                excess = static_cast<int>(u->count) - static_cast<int>(reg->unit_size_cap);
                if (excess > 0) {
                    if (excess > 3) excess = 3;
                    if (excess == 3) {
                        i16 v = reg->recruit_avail[2];
                        if (v == 0) excess = 2;
                        else reg->recruit_avail[2] = static_cast<i16>(v - 1);
                    }
                    if (excess == 2) {
                        i16 v = reg->recruit_avail[1];
                        if (v == 0) excess = 1;
                        else reg->recruit_avail[1] = static_cast<i16>(v - 1);
                    }
                    if (excess == 1) {
                        i16 v = reg->recruit_avail[0];
                        if (v == 0) excess = 0;
                        else reg->recruit_avail[0] = static_cast<i16>(v - 1);
                    }
                    u->count = static_cast<u8>(reg->unit_size_cap + static_cast<u8>(excess));
                }
            }

            processed++;
            if (processed >= 200) {
                break;
            }
        }
    }

    world.econ_unit_cursor = i;
    world.units_dirty = 1;
    cmd_clear_mode(engine);

    cfg.sub_err = 0x44;
    if (cfg.debug_flag != 0) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    if (any_starved != 0) {
        for (j = world.unit_count; j-- > 0; ) {
            u = &world.units[j];
            if (u->count == 0) {
                if (kUnitDefs[u->unit_type].side == 0) {
                    engine.events().on_message(
                        MsgTarget::ModalBanner,
                        engine.fmt_temp("Intelligence reports %s unit died of starvation. (%d, %d)",
                                        kUnitDefs[u->unit_type].name,
                                        static_cast<int>(offscreen_tile_to_map_x(u->x)),
                                        static_cast<int>(u->y)),
                        false
                    );
                }
                unit_remove(engine, j);
            }
        }
    }

    if (redraw_mini != 0) {
        engine.events().on_hud_dirty(kHudDirtyMinimap);
    }
}

void region_expand_border(GameEngine &engine, u8 reg_idx, u8 *flag_ptr)
{
    WorldState &world = engine.world_mut();
    Region *reg = world.regions[reg_idx].get();
    u8 out_idx = static_cast<u8>(world.outpost_count);

    if (reg->border_bldgs != 0 &&
        engine.rand_range(100) < (static_cast<u16>(reg->border_bldgs) * 100U) / (static_cast<u16>(reg->border_bldgs) + 1U)) {
        u8 pick = static_cast<u8>(engine.rand_range(reg->border_bldgs));
        u8 seen = 0;
        for (out_idx = 0; out_idx < static_cast<u8>(world.outpost_count); out_idx++) {
            u16 obj = world.outpost_objs[out_idx];
            if (kBldgDefs[world.tile_defs[obj].bldg_id].group_id == 0x12 &&
                world.tile_defs[obj].region_idx == reg_idx) {
                if (seen == pick) break;
                seen++;
            }
        }
    }

    int tx, ty;
    if (out_idx < static_cast<u8>(world.outpost_count)) {
        u16 obj = world.outpost_objs[out_idx];
        tx = static_cast<int>(world.tile_defs[obj].x);
        ty = static_cast<int>(world.tile_defs[obj].y);
    } else {
        tx = static_cast<int>(reg->castle_x);
        ty = static_cast<int>(reg->castle_y);
    }

    u8 low_gold = (reg->gold < 10) ? 1 : 0;
    u8 mode = ((kUnitDefs[reg->unit_type].flags1 & UDEF1_WILD_MONSTER) != 0) ? 3 : 0;
    if ((reg->flags & to_raw(RegionFlag::AutoBuild)) != 0) mode |= 1;
    if ((reg->flags & to_raw(RegionFlag::AutoExpand)) != 0) mode |= 2;

    u8 res = econ_pick_expand_tile(engine, &tx, &ty, reg_idx, mode, low_gold);
    if (res != 0) {
        if (res != 1) {
            return;
        }
        u16 b = econ_pick_ai_bldg(engine, reg_idx, tx, ty);
        if (b == 0) {
            tx = static_cast<int>(reg->castle_x);
            ty = static_cast<int>(reg->castle_y);
        } else {
            if ((kBldgDefs[b].flags & (to_raw(BldgFlag::Tree) | to_raw(BldgFlag::Mine))) == 0) {
                if (reg->gold < static_cast<i32>(kBldgDefs[b].cost)) {
                    reg->gold = 0;
                } else {
                    reg->gold -= static_cast<i32>(kBldgDefs[b].cost);
                }
            }
            build_queue(engine, static_cast<u8>(b), static_cast<i16>(tx), static_cast<i16>(ty), flag_ptr, reg_idx);
        }
    }

    if (reg->side == 0) {
        if (reg->housing < reg->population) {
            stronghold_spawn_wave_unit(engine, reg_idx, static_cast<i16>(tx), static_cast<i16>(ty), 1);
        } else {
            stronghold_spawn_wave_unit(engine, reg_idx, static_cast<i16>(tx), static_cast<i16>(ty), 0);
        }
    } else {
        stronghold_spawn_wave_unit(engine, reg_idx, 0, 0, 0);
    }
}

void econ_season_tick(GameEngine &engine)
{
    WorldState &world = engine.world_mut();
    u8 redraw_mini = 0;

    for (int i = 0; i < static_cast<int>(world.region_count); i++) {
        Region *reg = world.regions[i].get();
        if (reg->is_active != 0 &&
            static_cast<u8>(engine.rand_range(kUnitDefs[reg->unit_type].spawn_chance)) < reg->abilities[5] &&
            (reg->side != 0 || reg->housing >= reg->population)) {
            if (world.unit_count < 540U) {
                region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
            } else if (reg->side == 0) {
                if (reg->total_units < 35U) {
                    region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
                } else if (reg->total_units < 75U) {
                    if (engine.rand_range(8) == 0) {
                        region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
                    }
                } else if (engine.rand_range(16) == 0) {
                    region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
                }
            } else if (static_cast<i16>(reg->home_units) == 0) {
                region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
            } else if (reg->total_units < 25U) {
                region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
            } else if (reg->total_units < 50U) {
                if (engine.rand_range(8) == 0) {
                    region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
                }
            } else if (engine.rand_range(16) == 0) {
                region_expand_border(engine, static_cast<u8>(i), &redraw_mini);
            }
        }
    }

    if (redraw_mini == 0) {
        engine.events().on_hud_dirty(kHudDirty2DViews);
    } else {
        engine.events().on_hud_dirty(kHudDirtyMinimap);
    }
}

u8 region_reveal_tile(GameEngine &engine, u8 x, u8 y)
{
    return engine.view().is_tile_in_view(static_cast<i16>(x), static_cast<i16>(y), 0U) ? 1U : 0U;
}

/* Computes region morale (0..100) from housing, jobs, and food
 * ratios relative to population, each capped at 200 and averaged /6. */
u8 region_calc_morale(GameEngine &engine, u8 reg_idx)
{
    const Region *reg = engine.world().regions[reg_idx].get();
    u16 pop = reg->population;

    if (pop == 0) {
        return 0;
    }

    u16 housing_pct = static_cast<u16>(static_cast<u32>(reg->food_prod) * 100UL / static_cast<u32>(pop));
    if (housing_pct > 200) {
        housing_pct = 200;
    }

    u16 jobs_pct = static_cast<u16>(static_cast<u32>(reg->housing) * 100UL / static_cast<u32>(pop));
    if (jobs_pct > 200) {
        jobs_pct = 200;
    }

    i16 food_pct = static_cast<i16>(static_cast<i32>(reg->income) * 100L / static_cast<i32>(pop));
    if (food_pct < 0) {
        food_pct = 0;
    }
    if (food_pct > 200) {
        food_pct = 200;
    }

    return static_cast<u8>((housing_pct + jobs_pct + static_cast<u16>(food_pct)) / 6U);
}

} // namespace stronghold
