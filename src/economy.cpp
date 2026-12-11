/*
 * economy.c: Region economy, food/income formulas, morale, training, AI expansion & visibility.
 */

#include <stdio.h>
#include <string.h>
#include "strong.hpp"
#include "plat_video.hpp"

namespace stronghold {

#define COMMON_FUND    (app.world.common_fund)

#define MAP_FLAGS_AT(x, y) (app.world.map_flags[(y) * 148 + (x)])
#define MAP_ELEV_AT(x, y)  (app.world.map_elev[(y) * 148 + (x)])
#define MAP_OBJ_AT(x, y)   (app.world.map_objs[(x) * 60 + (y)])

static u8   econ_tile_flat_dry(GameApp &app, int x, int y);
static u16  econ_halve_for_dwarf(GameApp &app, u8 reg_idx, u16 val);
static i16  econ_scale_farm(GameApp &app, u8 reg_idx, i16 val);
static u8   econ_calc_unit_cap(GameApp &app, u8 reg_idx);
static u8   econ_try_recruit(GameApp &app, int unit_idx);
static void econ_demolish_obj(GameApp &app, int obj_idx, u8 *dirty_out, u8 reg_idx);
static u32  econ_base_train_xp(GameApp &app, Unit *u);
static void econ_try_equip_weapon(GameApp &app, int unit_idx);
static void econ_try_equip_armor(GameApp &app, int unit_idx);
static void econ_try_equip_shield(GameApp &app, int unit_idx);
static u32  econ_scale_xp(u32 xp, int bonus_pct);
static u8   econ_can_build_tile(GameApp &app, int x, int y);
static u8   econ_tile_owned_safe(GameApp &app, int x, int y, u8 reg_idx, u16 mask);
static u16  econ_find_monster_upgrade(GameApp &app, int x, int y);
static u16  econ_find_forest_upgrade(GameApp &app, int x, int y, u8 reg_idx);
static u8   econ_tile_flat_safe(GameApp &app, int x, int y, u16 mask);
static u8   econ_dry_line_between(GameApp &app, u8 is_monster, int x1, int y1, int x2, int y2);
static u8   econ_find_active_build(GameApp &app, int *px, int *py, u8 reg_idx, u16 mask);
static u8   econ_pick_expand_tile(GameApp &app, int *px, int *py, u8 reg_idx, u8 mode, u8 low_gold);
static u16  econ_pick_ai_bldg(GameApp &app, u8 reg_idx, int x, int y);
static u8   econ_tile_in_close_view(GameApp &app, u8 x, u8 y);

static u8 econ_tile_flat_dry(GameApp &app, int x, int y)
{
    int e0, e1, mn, mx;

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        app.world.flat_fail_reason = 2;
        return 0;
    }
    if ((MAP_FLAGS_AT(x, y) & 3U) != 0 || (MAP_FLAGS_AT(x, y + 1) & 3U) != 0) {
        app.world.flat_fail_reason = 1;
        return 0;
    }
    e0 = (int)MAP_ELEV_AT(x, y + 1);
    e1 = (int)MAP_ELEV_AT(x + 1, y + 1);
    mn = e0;
    mx = e0;
    if (e1 < mn) mn = e1;
    if (e1 > mx) mx = e1;
    if (mx - mn < 9) {
        app.world.flat_fail_reason = 3;
        return 1;
    }
    return 0;
}

const char *region_get_class_name(GameApp &app, u8 reg_idx)
{
    u8 cls = (u8)app.world.regions[reg_idx]->char_class;
    if (cls < 7) {
        return kClassSingular[cls];
    }
    return "monster";
}

static u16 econ_halve_for_dwarf(GameApp &app, u8 reg_idx, u16 val)
{
    if (app.world.regions[reg_idx]->char_class == 4) {
        val >>= 1;
    }
    return val;
}

static i16 econ_scale_farm(GameApp &app, u8 reg_idx, i16 val)
{
    Region *reg = app.world.regions[reg_idx].get();
    u16 bonus = reg->fund_share;

    if (bonus >= 10U) {
        val = (i16)((u16)val << 1);
    } else if (bonus != 0) {
        val = (i16)(((u32)(u16)val * (u32)(bonus + 10U)) / 10U);
    }
    if (reg->char_class == 6) {
        val = (i16)(((u32)(u16)val * 150U) / 100U);
    }
    return val;
}

i16 econ_calc_bldg_food(GameApp &app, u8 bldg_id, u8 reg_idx, i16 x, i16 y)
{
    u16 val;

    if (kBldgDefs[bldg_id].group_id == 0x16) {
        return 0;
    }
    if (kBldgDefs[bldg_id].food_or_trade == 0) {
        return 0;
    }

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0) {
        val = econ_halve_for_dwarf(app, reg_idx, (u16)kBldgDefs[bldg_id].food_or_trade);
    } else if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) != 0) {
        val = (u16)econ_scale_farm(app, reg_idx, (i16)kBldgDefs[bldg_id].food_or_trade);
    } else {
        val = (u16)kBldgDefs[bldg_id].food_or_trade;
    }

    if (val == 0) {
        return 0;
    }

    if (kBldgDefs[bldg_id].group_id == 0x19) {
        if (app.world.cur_season == 0) {
            if (app.world.season_day < 15U) {
                val >>= 2;
            } else {
                val >>= 1;
            }
        } else if (app.world.cur_season == 2) {
            val = (u16)(val + (val >> 2));
        }
        return (i16)val;
    }

    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) != 0) {
        switch (render3d_tile_slope_class(app, x, y)) {
        case 1:
            val = (u16)(val << 1);
            break;
        case 2:
            val = (u16)((val * 3U) >> 1);
            break;
        case 3:
            val = (u16)((val * 3U) >> 2);
            break;
        case 4:
            val = (u16)((val * 3U) >> 3);
            break;
        }
    }

    if (app.world.cur_season == 1) {
        val = (u16)(val + (val >> 2));
    } else if (app.world.cur_season == 2) {
        val >>= 2;
    }
    return (i16)val;
}

i16 econ_calc_bldg_income(GameApp &app, u8 bldg_id, u8 reg_idx, i16 x, i16 y)
{
    i16 val;
    (void)x;
    (void)y;

    val = kBldgDefs[bldg_id].income;
    if (val == 0) {
        return 0;
    }
    if (kBldgDefs[bldg_id].group_id == 0x19) {
        if (app.world.cur_season == 0) {
            if (app.world.season_day < 15U) {
                val = (i16)((u16)val >> 2);
            } else {
                val = (i16)((u16)val >> 1);
            }
        } else if (app.world.cur_season == 2) {
            val = (i16)((u16)val + ((u16)val >> 2));
        }
        return val;
    }
    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0) {
        return (i16)econ_halve_for_dwarf(app, reg_idx, (u16)val);
    }
    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) != 0) {
        val = econ_scale_farm(app, reg_idx, val);
        if (app.world.cur_season == 1) {
            val = (i16)(val + (val / 4));
        } else if (app.world.cur_season == 2) {
            val = (i16)(val / 4);
        }
        return val;
    }
    return val;
}

/*
 * region_init_ai
 * Recomputes all regional economic, storage, training, equipment, and morale totals.
 */
void region_init_ai(GameApp &app, u8 reg_idx)
{
    Region *reg;
    u16 pop = 0;
    u16 food_prod = 10;
    i16 income = 0;
    u16 housing = 0;
    u16 max_train = 0;
    u16 weap_prod[3];
    u16 arm_prod[3];
    u16 cap_bonus[3];
    u16 zero_82 = 0;
    u32 vault_cap;
    u32 granary_cap = 0;
    u16 farm_bonus = 0;
    u16 train_bldgs[4];
    u16 i, obj;
    u16 side_mask, mask_here, mask_south;
    u8 uid, is_mage, is_f_or_e, bldg_id, k, thieves;
    int sx, sy, tier, steal_pct;

    if (reg_idx == 0xFF) {
        return;
    }
    reg = app.world.regions[reg_idx].get();

    memset(weap_prod, 0, sizeof(weap_prod));
    memset(arm_prod, 0, sizeof(arm_prod));
    memset(reg->build_tier_cap, 0, sizeof(reg->build_tier_cap));
    memset(cap_bonus, 0, sizeof(cap_bonus));

    if (app.world.difficulty == 1) {
        vault_cap = 4000U;
    } else if (app.world.difficulty == 2) {
        vault_cap = 3000U;
    } else {
        vault_cap = 2000U;
    }
    memset(train_bldgs, 0, sizeof(train_bldgs));

    for (i = 0xF8U; i < app.world.tile_def_count; i++) {
        app.world.tile_defs[i].active_flags &= (u8)~TILE_ACT_VISITED;
    }

    side_mask = (u16)(0x1000U << reg->side);
    reg->thief_count = 0;
    memset(reg->thief_tiers, 0, sizeof(reg->thief_tiers));
    if (reg->side != 0) {
        reg->flags &= (u8)~(to_raw(RegionFlag::AutoBuild) | to_raw(RegionFlag::AutoExpand));
    } else {
        reg->flags |= to_raw(RegionFlag::AutoExpand);
    }
    reg->flags &= (u8)~to_raw(RegionFlag::Observatory);
    reg->max_trade = 0;
    reg->mirror_prod = 0;
    reg->mason_count = 0;
    reg->masterwork_pct = 0;

    uid = reg->unit_type;
    is_mage = (kUnitDefs[uid].char_class == 1) ? 1 : 0;
    is_f_or_e = (kUnitDefs[uid].char_class == 0 || kUnitDefs[uid].char_class == 5) ? 1 : 0;
    reg->border_bldgs = 0;
    app.world.has_xp_bldg = 0;

    for (obj = 0xF8U; obj < app.world.tile_def_count; obj++) {
        TileDef *td = &app.world.tile_defs[obj];
        if (td->region_idx != reg_idx) {
            continue;
        }
        bldg_id = td->bldg_id;
        sx = (int)offscreen_tile_to_map_x(td->x);
        sy = (int)td->y;

        mask_here = 0;
        for (k = 0; k < 4; k++) {
            mask_here |= (MAP_FLAGS_AT(sx + (int)k - 2, sy) & 0x3000U);
        }
        mask_south = 0;
        if ((kBldgDefs[bldg_id].wall_flags & 3) == 1) {
            for (k = 0; k < 4; k++) {
                mask_south |= (MAP_FLAGS_AT(sx + (int)k - 2, sy + 1) & 0x3000U);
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
                (u16)(cap_bonus[kBldgDefs[bldg_id].tier - 1] + 5U);
            break;
        case 0x0F:
            reg->build_tier_cap[kBldgDefs[bldg_id].tier - 1] =
                (u8)(reg->build_tier_cap[kBldgDefs[bldg_id].tier - 1] + 3U);
            break;
        case 0x11:
            reg->mirror_prod++;
            reg->flags |= to_raw(RegionFlag::Observatory);
            break;
        case 0x12:
            reg->border_bldgs++;
            break;
        case 0x14:
            reg->flags &= (u8)~to_raw(RegionFlag::AutoExpand);
            break;
        case 0x15:
            reg->mason_count++;
            break;
        case 0x16:
            reg->max_trade = (i16)((u16)reg->max_trade + (u16)kBldgDefs[bldg_id].food_or_trade);
            break;
        case 0x17:
            if (reg->side == 0) {
                app.world.has_xp_bldg = 1;
            }
            break;
        case 0x1A:
            reg->thief_tiers[kBldgDefs[bldg_id].tier - 1]++;
            break;
        case 0x1C:
            reg->masterwork_pct = (u8)(reg->masterwork_pct + kBldgDefs[bldg_id].tier * 3U);
            if (reg->masterwork_pct > 100) {
                reg->masterwork_pct = 100;
            }
            break;
        }

        if (kBldgDefs[bldg_id].group_id == 0x13) {
            vault_cap += (u32)kBldgDefs[bldg_id].storage_cap;
        } else {
            granary_cap += (u32)kBldgDefs[bldg_id].storage_cap;
        }

        if (kBldgDefs[bldg_id].group_id == 0x1D) {
            if (!is_mage) {
                arm_prod[kBldgDefs[bldg_id].tier - 1] =
                    (u16)(arm_prod[kBldgDefs[bldg_id].tier - 1] + (u16)kBldgDefs[bldg_id].craft_prod);
            }
        } else if (kBldgDefs[bldg_id].group_id == 0x10) {
            if (is_mage) {
                arm_prod[kBldgDefs[bldg_id].tier - 1] =
                    (u16)(arm_prod[kBldgDefs[bldg_id].tier - 1] + (u16)kBldgDefs[bldg_id].craft_prod);
            }
        } else if (kBldgDefs[bldg_id].craft_prod != 0) {
            if (kBldgDefs[bldg_id].group_id == 0x0D) {
                if (is_f_or_e) {
                    weap_prod[kBldgDefs[bldg_id].tier - 1] =
                        (u16)(weap_prod[kBldgDefs[bldg_id].tier - 1] + (u16)kBldgDefs[bldg_id].craft_prod);
                }
            } else {
                weap_prod[kBldgDefs[bldg_id].tier - 1] =
                    (u16)(weap_prod[kBldgDefs[bldg_id].tier - 1] + (u16)kBldgDefs[bldg_id].craft_prod);
            }
        }

        housing = (u16)(housing + (u16)kBldgDefs[bldg_id].housing);
        if (obj >= 0xF8U) {
            food_prod = (u16)(food_prod + (u16)econ_calc_bldg_food(app, bldg_id, reg_idx, td->x, td->y));
            income = (i16)(income + econ_calc_bldg_income(app, bldg_id, reg_idx, td->x, td->y));
        }

        if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Training)) != 0 &&
            (reg->char_class == -1 || ((u16)kBldgDefs[bldg_id].class_mask & (1U << (u8)reg->char_class)) != 0) &&
            kBldgDefs[bldg_id].tier <= 3) {
            train_bldgs[kBldgDefs[bldg_id].tier]++;
        }

        if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Market)) != 0) {
            farm_bonus = (u16)(farm_bonus + (u16)kBldgDefs[bldg_id].tier);
        }
    }

    for (i = 0; i < app.world.unit_count; i++) {
        if (app.world.units[i].region_idx == reg_idx) {
            pop = (u16)(pop + (u16)app.world.units[i].count);
        }
    }

    thieves = reg->thief_count;
    for (tier = 2; tier >= 0; tier--) {
        if (reg->thief_tiers[tier] > thieves) {
            reg->thief_tiers[tier] = thieves;
            thieves = 0;
        } else {
            thieves = (u8)(thieves - reg->thief_tiers[tier]);
        }
    }
    steal_pct = 0;
    for (tier = 0; tier < 3; tier++) {
        steal_pct += (int)reg->thief_tiers[tier] * (tier + 1) * 3;
    }
    reg->thief_tiers[0] = (steal_pct >= 50) ? 50 : (u8)steal_pct;

    reg->recruit_cap[0] = cap_bonus[0];
    reg->recruit_cap[1] = cap_bonus[1];
    reg->recruit_cap[2] = cap_bonus[2];

    max_train = (train_bldgs[1] > 5U) ? 5U : train_bldgs[1];
    if (max_train + train_bldgs[2] > 10U) {
        max_train = 10U;
    } else {
        max_train = (u16)(max_train + train_bldgs[2]);
    }
    max_train = (u16)(max_train + train_bldgs[3]);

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
    if ((i32)granary_cap > 0xFFFF) {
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
    reg->train_speed = (max_train <= 0xFFU) ? (u8)max_train : 0xFF;

    reg->morale = region_calc_morale(app, reg_idx);
    econ_calc_unit_cap(app, reg_idx);
}

static u8 econ_calc_unit_cap(GameApp &app, u8 reg_idx)
{
    Region *reg = app.world.regions[reg_idx].get();
    u8 cap;

    if (reg->side == 0) {
        u8 base = (u8)(reg->total_units / 10U);
        cap = (u8)(base + 2U);
        if (reg->food_prod >= (u16)((reg->population * 3U) >> 1)) {
            cap = (u8)(base + 4U);
        }
    } else {
        cap = (u8)(app.world.monster_threat / 2U + 1U);
    }
    if (cap > 10) {
        cap = 10;
    }
    reg->unit_size_cap = cap;
    return cap;
}

static u8 econ_try_recruit(GameApp &app, int unit_idx)
{
    Unit *u = &app.world.units[unit_idx];
    u8 reg_idx = u->region_idx;
    Region *reg;
    u8 tier;

    if (reg_idx == 0xFF) {
        return 0;
    }
    if ((kUnitDefs[u->unit_type].flags3 & UDEF3_BOSS_MINDARK) != 0) {
        return 0;
    }
    reg = app.world.regions[reg_idx].get();
    if (reg->side == 0 && reg->housing < reg->population) {
        return 0;
    }
    tier = 3;
    while (tier != 0 && reg->recruit_avail[tier - 1] == 0) {
        tier--;
    }
    if (u->count < (u8)(reg->unit_size_cap + tier)) {
        u->count++;
        return 1;
    }
    return 0;
}

static void econ_demolish_obj(GameApp &app, int obj_idx, u8 *dirty_out, u8 reg_idx)
{
    u16 i;
    TileDef *td = &app.world.tile_defs[obj_idx];
    i16 ox = td->x;
    i16 oy = td->y;
    u8 bldg_id;

    for (i = 0; i < app.world.build_queue_count; i++) {
        if (app.world.build_queue[i].x == ox && app.world.build_queue[i].y == oy) {
            return;
        }
    }
    bldg_id = td->bldg_id;
    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) != 0) {
        return;
    }
    if (region_reveal_tile(app, (u8)ox, (u8)oy)) {
        *dirty_out = 1;
    }
    build_queue(app, 0, ox, oy, dirty_out, reg_idx);
    if (kBldgDefs[bldg_id].width_tiles > 1) {
        build_queue(app, 0, (i16)(ox + 1), oy, dirty_out, reg_idx);
        if (kBldgDefs[bldg_id].width_tiles > 3) {
            build_queue(app, 0, (i16)(ox + 2), oy, dirty_out, reg_idx);
            build_queue(app, 0, (i16)(ox + 3), oy, dirty_out, reg_idx);
        }
    }
}

static u32 econ_base_train_xp(GameApp &app, Unit *u)
{
    Region *reg = app.world.regions[u->region_idx].get();
    u16 lvl = (u16)((u16)reg->train_speed + 1U);
    u8 cls;

    if ((u16)u->level < lvl) {
        lvl = (u16)u->level;
    }
    if (lvl > 0x24U) {
        lvl = 0x24U;
    }
    cls = (u8)reg->char_class;
    if (cls == 0xFF) {
        cls = 0;
    }
    while (kXpTables[cls][lvl] == 0 && lvl != 0) {
        lvl--;
    }
    return kXpTables[cls][lvl] / 30U;
}

i8 econ_wrap_mod6(i8 val)
{
    if (val < 0) {
        val = (i8)(val + 6);
    }
    return val;
}

static void econ_try_equip_weapon(GameApp &app, int unit_idx)
{
    Unit *u = &app.world.units[unit_idx];
    u8 reg_idx = u->region_idx;
    Region *reg;
    i8 cur, tier;

    if (reg_idx == 0xFF) {
        return;
    }
    cur = ent_get_unit_weapon_bonus(u);
    reg = app.world.regions[reg_idx].get();
    for (tier = 0; tier < 3; tier++) {
        i16 pool = reg->weap_avail[tier];
        if (pool != 0 && cur < tier) {
            reg->weap_avail[tier] = (i16)(pool - 1);
            u->equip_packed = (u8)(u->equip_packed - (u->equip_packed % 6) + (u8)econ_wrap_mod6(tier));
            return;
        }
    }
}

static void econ_try_equip_armor(GameApp &app, int unit_idx)
{
    Unit *u = &app.world.units[unit_idx];
    u8 reg_idx = u->region_idx;
    Region *reg;
    i8 cur, tier, best;
    u8 uid;

    if (reg_idx == 0xFF) {
        return;
    }
    cur = ent_get_ac_bonus(u);
    reg = app.world.regions[reg_idx].get();
    for (tier = 0; tier < 4; tier++) {
        i16 pool = reg->arm_avail[tier];
        if (pool != 0 && (int)cur < (int)tier + 1) {
            best = tier;
            reg->arm_avail[tier] = (i16)(pool - 1);
            u->equip_packed = (u8)(u->equip_packed - ((u->equip_packed / 6) % 6) * 6);
            uid = u->unit_type;
            if (kUnitDefs[uid].char_class == 3 && tier > 1) {
                best = 1;
            }
            if (kUnitDefs[uid].char_class == 1 && best > 2) {
                best = 2;
            }
            u->equip_packed = (u8)(u->equip_packed + (u8)econ_wrap_mod6((i8)(best + 1)) * 6);
            return;
        }
    }
}

static void econ_try_equip_shield(GameApp &app, int unit_idx)
{
    Unit *u = &app.world.units[unit_idx];
    u8 reg_idx = u->region_idx;
    Region *reg;

    if (reg_idx != 0xFF && (u->status_flags & to_raw(UnitStatus::Mirror)) == 0) {
        reg = app.world.regions[reg_idx].get();
        if (reg->mirror_avail != 0) {
            reg->mirror_avail--;
            u->status_flags |= to_raw(UnitStatus::Mirror);
        }
    }
}

static u32 econ_scale_xp(u32 xp, int bonus_pct)
{
    if (bonus_pct != 0) {
        xp = (xp * (u32)(bonus_pct + 100)) / 100U;
    }
    return xp;
}

void econ_tick(GameApp &app)
{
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

    if (app.config.suppress_msgs != 0) {
        return;
    }

    for (i = 0xF8U; i < app.world.tile_def_count; i++) {
        app.world.tile_defs[i].active_flags &= (u8)~(TILE_ACT_STAFFED | TILE_ACT_VISITED);
    }

    for (i = 0; i < (u16)app.world.region_count; i++) {
        if (app.world.regions[i]->is_active != 0) {
            region_init_ai(app, (u8)i);
        }
    }

    app.config.sub_err = 0x3E;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    /* Unoccupied building decay */
    for (j = 0xF8U; j < app.world.tile_def_count; j++) {
        TileDef *td = &app.world.tile_defs[j];
        if ((td->active_flags & (TILE_ACT_STAFFED | TILE_ACT_VISITED)) == 0) {
            owner = td->region_idx;
            max_roll = (owner == 0xFF || app.world.regions[owner]->side == 0) ? 150 : 1500;
            if (td->condition != 0) {
                if ((int)app.engine.rand_range((u16)max_roll) <
                    (int)(100 - kBldgDefs[td->bldg_id].durability)) {
                    bldg_id = td->bldg_id;
                    td->condition--;
                    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) == 0 &&
                        (td->condition == 0 || (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Market)) != 0)) {
                        econ_demolish_obj(app, (int)j, &redraw_mini, td->region_idx);
                    } else if ((kBldgHasVariant[bldg_id] ||
                                kBldgDefs[bldg_id].wall_flags == 0x10) &&
                               econ_tile_in_close_view(app, (u8)td->x, (u8)td->y)) {
                        redraw_mini = 1;
                    }
                }
            }
        }
    }

    app.config.sub_err = 0x43;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    /* Per-region treasury, food, housing, equipment production & theft */
    for (i = 0; i < (u16)app.world.region_count; i++) {
        reg = app.world.regions[i].get();
        if (reg->is_active == 0) {
            continue;
        }
        reg->last_trade = 0;
        is_enemy = reg->side;
        starving = (is_enemy == 0 &&
                    reg->food_prod < (reg->population >> 1)) ? 1 : 0;

        if (reg->gold + (i32)reg->income < 0) {
            for (j = 0xF8U; j < app.world.tile_def_count; j++) {
                TileDef *td = &app.world.tile_defs[j];
                bldg_id = td->bldg_id;
                if (td->region_idx == (u8)i && kBldgDefs[bldg_id].income < 0) {
                    if (reg->gold + (i32)kBldgDefs[bldg_id].income < 0) {
                        if (is_enemy == 0 && td->condition != 0) {
                            if ((u8)app.engine.rand_range(100) >= kBldgDefs[bldg_id].durability) {
                                if (td->condition != 0) {
                                    td->condition--;
                                }
                                if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Stronghold)) == 0 &&
                                    (td->condition == 0 || (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Market)) != 0)) {
                                    econ_demolish_obj(app, (int)j, &redraw_mini, (u8)i);
                                } else if ((kBldgHasVariant[bldg_id] ||
                                            kBldgDefs[bldg_id].wall_flags == 0x10) &&
                                           econ_tile_in_close_view(app, (u8)td->x, (u8)td->y)) {
                                    redraw_mini = 1;
                                }
                            }
                        }
                    } else {
                        reg->gold += (i32)kBldgDefs[bldg_id].income;
                    }
                }
            }
            reg->gold = 0;
        } else {
            if (is_enemy == 0 && reg->income > 0) {
                tax = (u16)(reg->income / 10);
            } else {
                tax = 0;
            }
            COMMON_FUND += (i32)(i16)tax;
            reg->gold += (i32)((int)reg->income - (int)(i16)tax);
        }

        /* Food consumption / granary / market / starvation */
        if ((kUnitDefs[reg->unit_type].flags1 & UDEF1_NO_FOOD_NEED) == 0) {
            if (reg->food_prod < reg->population) {
                deficit = (u16)(reg->population - reg->food_prod);
                if (reg->food_stored > 0) {
                    if (reg->food_stored > (i32)deficit) {
                        draw_amt = deficit;
                    } else {
                        draw_amt = (u16)reg->food_stored;
                    }
                    deficit = (u16)(deficit - draw_amt);
                    reg->food_stored -= (i32)draw_amt;
                }
                if (deficit != 0) {
                    trade_amt = deficit;
                    if (trade_amt > (u16)reg->max_trade) {
                        trade_amt = (u16)reg->max_trade;
                    }
                    if (reg->gold < (i32)trade_amt) {
                        trade_amt = (u16)reg->gold;
                    }
                    reg->gold -= (i32)trade_amt;
                    deficit = (u16)(deficit - trade_amt);
                    reg->last_trade = (i16)trade_amt;
                }
                if (is_enemy == 0) {
                    for (j = 0; deficit != 0 && j < (u16)app.world.region_count; j++) {
                        other = app.world.regions[j].get();
                        if (other->is_active != 0 && other->side == 0 &&
                            other->food_stored != 0) {
                            if (other->food_stored > (i32)deficit) {
                                draw_amt = deficit;
                            } else {
                                draw_amt = (u16)other->food_stored;
                            }
                            deficit = (u16)(deficit - draw_amt);
                            other->food_stored -= (i32)draw_amt;
                        }
                    }
                }
                for (j = 0; j < app.world.unit_count && deficit != 0; j++) {
                    u = &app.world.units[j];
                    if (u->in_combat == 0 && u->region_idx == (u8)i && (starving || u->count > 1)) {
                        if (u->count != 0) {
                            if (app.config.debug_flag != 0) {
                                printf("kill 3\r");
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
                reg->food_stored += (i32)(reg->food_prod - reg->population);
            }
        }

        /* Sell surplus granary food above capacity */
        if (reg->food_stored > (i32)reg->granary_cap) {
            if (reg->food_stored - (i32)reg->granary_cap <= (i32)(u16)reg->max_trade) {
                trade_amt = (u16)(reg->food_stored - (i32)reg->granary_cap);
            } else {
                trade_amt = (u16)reg->max_trade;
            }
            reg->last_trade = (i16)(-(int)trade_amt);
            reg->gold += (i32)trade_amt;
            reg->food_stored = (i32)reg->granary_cap;
        }

        /* Overcrowding attrition */
        if (reg->housing < reg->population &&
            (kUnitDefs[reg->unit_type].flags1 & UDEF1_WILD_MONSTER) == 0) {
            deficit = (u16)(reg->population - reg->housing);
            for (j = 0; j < app.world.unit_count && deficit != 0; j++) {
                u = &app.world.units[j];
                if (u->region_idx == (u8)i && u->in_combat == 0 &&
                    u->dest_x == 0 && u->dest_y == 0 &&
                    u->count > 3) {
                    if (app.config.debug_flag != 0) {
                        printf("kill 2 \r");
                    }
                    u->count--;
                    deficit--;
                }
            }
        }

        ai_tick_war_timer(app, (i16)i);

        /* Refresh available weapon/armor/shield craft pools */
        reg->weap_avail[0] = 0;
        reg->weap_avail[1] = 0;
        reg->weap_avail[2] = 0;
        reg->arm_avail[0] = 0;
        reg->arm_avail[1] = 0;
        reg->arm_avail[2] = 0;

        if ((u8)app.engine.rand_range(100) < reg->masterwork_pct) {
            reg->weap_avail[1] = (i16)reg->weap_prod[0];
        } else {
            reg->weap_avail[0] = (i16)reg->weap_prod[0];
        }
        if ((u8)app.engine.rand_range(100) < reg->masterwork_pct) {
            reg->weap_avail[2] = (i16)reg->weap_prod[1];
        } else {
            reg->weap_avail[1] = (i16)((u16)reg->weap_avail[1] + reg->weap_prod[1]);
        }
        reg->weap_avail[2] = (i16)((u16)reg->weap_avail[2] + reg->weap_prod[2]);

        if ((u8)app.engine.rand_range(100) < reg->masterwork_pct) {
            reg->arm_avail[1] = (i16)reg->arm_prod[0];
        } else {
            reg->arm_avail[0] = (i16)reg->arm_prod[0];
        }
        if ((u8)app.engine.rand_range(100) < reg->masterwork_pct) {
            reg->arm_avail[2] = (i16)reg->arm_prod[1];
        } else {
            reg->arm_avail[1] = (i16)((u16)reg->arm_avail[1] + reg->arm_prod[1]);
        }
        if ((u8)app.engine.rand_range(100) < reg->masterwork_pct) {
            reg->arm_avail[3] = (i16)reg->arm_prod[2];
        } else {
            reg->arm_avail[2] = (i16)((u16)reg->arm_avail[2] + reg->arm_prod[2]);
        }
        reg->mirror_avail = reg->mirror_prod;

        if (reg->side != 0 && reg->gold <= 0) {
            reg->gold = 50;
        }

        /* Thief guild skimming from allied player regions */
        if (reg->thief_tiers[0] != 0) {
            u16 pct = reg->thief_tiers[0];
            for (j = 0; j < (u16)app.world.region_count; j++) {
                if (reg->gold >= (i32)reg->vault_cap) {
                    break;
                }
                other = app.world.regions[j].get();
                if (other->is_active != 0 && other->income > 0 &&
                    other->side == 0 && j != i) {
                    steal = (i32)(((u32)(u16)other->income * (u32)pct) / 100U);
                    if ((i32)reg->vault_cap - reg->gold < steal) {
                        steal = (i32)reg->vault_cap - reg->gold;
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
        if (reg->gold > (i32)reg->vault_cap) {
            reg->gold = (i32)reg->vault_cap;
        }
    }

    app.config.sub_err = 0x40;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    /* Mine depletion */
    for (j = 0xF8U; j < app.world.tile_def_count; j++) {
        TileDef *td = &app.world.tile_defs[j];
        if ((kBldgDefs[td->bldg_id].flags & to_raw(BldgFlag::Mine)) != 0) {
            if (td->mine_timer != 0) {
                td->mine_timer--;
            }
            if (td->mine_timer == 0) {
                u8 mine_owner = td->region_idx;
                if (mine_owner != 0xFF && app.world.regions[mine_owner]->side == 0) {
                    app.play_music(0x51, 0);
                    msg_show_vga(app, 
                        app.assets.fmt_temp("Mine exhausted at (%d, %d).",
                            (int)offscreen_tile_to_map_x(td->x),
                            (int)td->y));
                    wait_ticks(app, (u32)app.config.msg_delay * 2U + 0x24U);
                }
                econ_demolish_obj(app, (int)j, &redraw_mini, mine_owner);
            }
        }
    }

    app.config.sub_err = 0x42;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    /* Mark tiles that have custom stance records */
    gfx_map_flags_and_rect(app.world.map_flags.data(), 0, 0, 0x93, 0x3B, 0xFFF7U);
    for (i = 0; i < app.world.tile_order_count; i++) {
        MAP_FLAGS_AT(app.world.tile_orders[i].x, app.world.tile_orders[i].y) |= 8U;
    }

    if (app.world.econ_unit_cursor >= app.world.unit_count) {
        app.world.econ_unit_cursor = 0;
        for (i = 0; i < (u16)app.world.region_count; i++) {
            reg = app.world.regions[i].get();
            if (reg->is_active != 0) {
                reg->recruit_avail[0] = (i16)reg->recruit_cap[0];
                reg->recruit_avail[1] = (i16)reg->recruit_cap[1];
                reg->recruit_avail[2] = (i16)reg->recruit_cap[2];
            }
        }
    }

    processed = 0;
    p_reg = kingdom_find_player_region(app);
    if (p_reg == 0xFF || app.world.has_xp_bldg == 0) {
        xp_bonus = 0;
    } else if (app.world.regions[p_reg]->castle_rank < 5) {
        xp_bonus = 40;
    } else {
        xp_bonus = (int)app.world.regions[p_reg]->castle_rank * 4 + 20;
    }

    /* Process up to 200 idle units per economy tick (build / train / recruit) */
    for (i = app.world.econ_unit_cursor; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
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
                party = app.world.regions[owner]->party_idx;
                if (party < 5) {
                    sy = (int)u->y;
                    sx = (int)offscreen_tile_to_map_x(u->x);
                    if ((MAP_FLAGS_AT(sx, sy) & 8U) == 0) {
                        pct_recruit = 0x22;
                        pct_train = 0x21;
                        pct_build = 0x22;
                    } else {
                        orders_calc_stance_pcts(orders_find_for_tile(app, (i16)sx, (i16)sy), party,
                                               &pct_build, &pct_train, &pct_recruit);
                    }
                } else {
                    pct_recruit = 0x22;
                    pct_train = 0x21;
                    pct_build = 0x22;
                }
                roll = (u8)app.engine.rand_range(100);
                if (roll < pct_recruit) {
                    do_recruit = 1;
                } else if ((u16)roll < (u16)((u16)pct_train + (u16)pct_recruit)) {
                    do_train = 1;
                } else {
                    do_build = 1;
                }
            }

            if (do_build && !build_advance_at(app, u->x, u->y, is_enemy)) {
                if (pct_train == 0 && pct_recruit == 0) {
                    if (app.engine.rand_range(2) == 0) do_recruit = 1;
                    else do_train = 1;
                } else {
                    if ((u8)app.engine.rand_range((u16)((int)pct_train + (int)pct_recruit)) < pct_recruit) {
                        do_recruit = 1;
                    } else {
                        do_train = 1;
                    }
                }
            }

            if (do_recruit && !econ_try_recruit(app, (int)i)) {
                do_train = 1;
            }

            if (do_train) {
                if (kUnitDefs[uid].char_class != -1 && owner != 0xFF) {
                    reg = app.world.regions[owner].get();
                    if (reg->side != 0 || u->level < reg->max_train_lvl) {
                        u32 xp = econ_scale_xp(
                            unit_apply_prime_req_xp(app, u, (econ_base_train_xp(app, u) * 3U) >> 1),
                            xp_bonus);
                        u->xp += xp;
                        combat_level_up_unit(app, u);
                    }
                }
                econ_try_equip_weapon(app, (int)i);
                econ_try_equip_armor(app, (int)i);
                econ_try_equip_shield(app, (int)i);
            }

            if (owner != 0xFF) {
                reg = app.world.regions[owner].get();
                excess = (int)u->count - (int)reg->unit_size_cap;
                if (excess > 0) {
                    if (excess > 3) excess = 3;
                    if (excess == 3) {
                        i16 v = reg->recruit_avail[2];
                        if (v == 0) excess = 2;
                        else reg->recruit_avail[2] = (i16)(v - 1);
                    }
                    if (excess == 2) {
                        i16 v = reg->recruit_avail[1];
                        if (v == 0) excess = 1;
                        else reg->recruit_avail[1] = (i16)(v - 1);
                    }
                    if (excess == 1) {
                        i16 v = reg->recruit_avail[0];
                        if (v == 0) excess = 0;
                        else reg->recruit_avail[0] = (i16)(v - 1);
                    }
                    u->count = (u8)(reg->unit_size_cap + (u8)excess);
                }
            }

            processed++;
            if (processed >= 200) {
                break;
            }
        }
    }

    app.world.econ_unit_cursor = i;
    app.world.units_dirty = 1;
    cmd_clear_mode(app);

    app.config.sub_err = 0x44;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    if (any_starved != 0) {
        for (j = app.world.unit_count; j-- > 0; ) {
            u = &app.world.units[j];
            if (u->count == 0) {
                if (kUnitDefs[u->unit_type].side == 0) {
                    msg_show_modal(app, 
                        app.assets.fmt_temp("Intelligence reports %s unit died of starvation. (%d, %d)",
                            kUnitDefs[u->unit_type].name,
                            (int)offscreen_tile_to_map_x(u->x),
                            (int)u->y),
                        app.screen_fb());
                }
                unit_remove(app, (i16)j);
            }
        }
    }

    if (redraw_mini != 0) {
        render3d_redraw_minimap(app);
    }
}

static u8 econ_can_build_tile(GameApp &app, int x, int y)
{
    u8 b;
    u16 i;

    if (!econ_tile_flat_dry(app, x, y)) {
        return 0;
    }
    b = app.world.tile_defs[MAP_OBJ_AT(x, y)].bldg_id;
    if (b != 0 && (kBldgDefs[b].flags & to_raw(BldgFlag::BuildOver)) == 0) {
        return 0;
    }
    if (x < 4) {
        return 0;
    }
    if (kBldgDefs[app.world.tile_defs[MAP_OBJ_AT(x - 1, y)].bldg_id].width_tiles >= 2) return 0;
    if (kBldgDefs[app.world.tile_defs[MAP_OBJ_AT(x - 2, y)].bldg_id].width_tiles >= 3) return 0;
    if (kBldgDefs[app.world.tile_defs[MAP_OBJ_AT(x - 3, y)].bldg_id].width_tiles >= 4) return 0;

    for (i = 0; i < app.world.build_queue_count; i++) {
        if (app.world.build_queue[i].y == y &&
            x >= app.world.build_queue[i].x &&
            x < app.world.build_queue[i].x + (int)kBldgDefs[app.world.build_queue[i].bldg_id].width_tiles) {
            return 0;
        }
    }
    return 1;
}

static u8 econ_tile_owned_safe(GameApp &app, int x, int y, u8 reg_idx, u16 mask)
{
    int sx, k;
    u16 m = 0;

    if (app.world.tile_defs[MAP_OBJ_AT(x, y)].region_idx != reg_idx) {
        return 0;
    }
    sx = (int)offscreen_tile_to_map_x((i16)x);
    for (k = -2; k < 2; k++) {
        m |= MAP_FLAGS_AT(sx + k, y);
    }
    return ((m & mask) == 0) ? 1 : 0;
}

static u16 econ_find_monster_upgrade(GameApp &app, int x, int y)
{
    u16 obj = MAP_OBJ_AT(x, y);
    u8 b;

    if (obj >= 0xF8U || build_find_at(app, (i16)x, (i16)y) != -1) {
        return 0;
    }
    b = app.world.tile_defs[obj].bldg_id;
    if ((kBldgDefs[b].flags & to_raw(BldgFlag::Rock)) == 0 && (kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) == 0) {
        return 0;
    }
    return (u16)b;
}

static u16 econ_find_forest_upgrade(GameApp &app, int x, int y, u8 reg_idx)
{
    u16 obj;
    u8 b;

    if ((app.world.regions[reg_idx]->flags & to_raw(RegionFlag::AutoExpand)) != 0) {
        return 0;
    }
    obj = MAP_OBJ_AT(x, y);
    if (obj >= 0xF8U || build_find_at(app, (i16)x, (i16)y) != -1) {
        return 0;
    }
    b = app.world.tile_defs[obj].bldg_id;
    if ((kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) == 0) {
        return 0;
    }
    if (kBldgDefs[b].tier == 0) {
        if (app.world.regions[reg_idx]->char_class == 5) {
            return (u16)((u16)b + 0x18U);
        }
        return (u16)((u16)b + 6U);
    }
    return (u16)b;
}

static u8 econ_tile_flat_safe(GameApp &app, int x, int y, u16 mask)
{
    if (!econ_tile_flat_dry(app, x, y)) {
        return 0;
    }
    return ((MAP_FLAGS_AT(x, y) & mask) == 0) ? 1 : 0;
}

static u8 econ_dry_line_between(GameApp &app, u8 is_monster, int x1, int y1, int x2, int y2)
{
    int sx, sy, step_x, step_y;
    u8 toggle = 0;

    if (is_monster != 0) {
        return 1;
    }
    sx = (int)geom_sign_i16((i16)(x2 - x1));
    sy = (int)geom_sign_i16((i16)(y2 - y1));
    if (sx == 0 && sy == 0) {
        return 1;
    }

    for (;;) {
        step_x = sx;
        step_y = sy;
        if (sx != 0 && (MAP_FLAGS_AT(x1 + sx, y1) & 3U) != 0) {
            step_x = 0;
        }
        if (sy != 0 && (MAP_FLAGS_AT(x1, y1 + sy) & 3U) != 0) {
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

static u8 econ_find_active_build(GameApp &app, int *px, int *py, u8 reg_idx, u16 mask)
{
    u16 i, m;
    int sx, sy, k;

    for (i = 0; i < app.world.build_queue_count; i++) {
        if (app.world.build_queue[i].region_idx == reg_idx) {
            sx = (int)offscreen_tile_to_map_x(app.world.build_queue[i].x);
            sy = (int)app.world.build_queue[i].y;
            m = 0;
            for (k = -2; k < 2; k++) {
                m |= MAP_FLAGS_AT(sx + k, sy);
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

static u8 econ_pick_expand_tile(GameApp &app, int *px, int *py, u8 reg_idx, u8 mode, u8 low_gold)
{
    int ox = *px;
    int oy = *py;
    u8 is_monster = app.world.regions[reg_idx]->side;
    u16 side_mask = (u16)(0x1000U << is_monster);
    int r, d;
    i8 sx, sy;

    if (econ_tile_owned_safe(app, ox, oy, reg_idx, side_mask)) {
        return 0;
    }
    if (econ_find_active_build(app, px, py, reg_idx, side_mask)) {
        return 0;
    }

    for (r = 1; r < 0x94; r++) {
        for (d = 0; d <= r; d++) {
            for (sx = -1; sx < 2; sx = (i8)(sx + 2)) {
                for (sy = -1; sy < 2; sy = (i8)(sy + 2)) {
                    *px = ox + (int)sx * d;
                    if (sx < 0) (*px)--;
                    *py = oy + (int)sy * r;
                    if (*px > 3 && *px < 0x90 && *py != 0 && *py < 0x3B) {
                        if (econ_tile_owned_safe(app, *px, *py, reg_idx, side_mask)) return 0;
                        if (is_monster != 0 && econ_find_monster_upgrade(app, *px, *py) != 0) return 1;
                        if (mode == 3 &&
                            econ_tile_flat_safe(app, *px, *py, side_mask) &&
                            econ_dry_line_between(app, is_monster, ox, oy, *px, *py)) return 0;
                        if ((mode & 1) == 0 && low_gold == 0 &&
                            econ_can_build_tile(app, *px, *py) &&
                            econ_dry_line_between(app, is_monster, ox, oy, *px, *py)) return 1;
                        if ((mode & 2) == 0 &&
                            econ_find_forest_upgrade(app, *px, *py, reg_idx) != 0 &&
                            econ_dry_line_between(app, is_monster, ox, oy, *px, *py)) return 1;
                    }

                    *px = ox + (int)sx * r;
                    if (sx < 0) (*px)--;
                    *py = oy + (int)sy * d;
                    if (*px > 3 && *px < 0x90 && *py != 0 && *py < 0x3B) {
                        if (econ_tile_owned_safe(app, *px, *py, reg_idx, side_mask)) return 0;
                        if (is_monster != 0 && econ_find_monster_upgrade(app, *px, *py) != 0) return 1;
                        if ((mode & 3) == 3 &&
                            econ_tile_flat_safe(app, *px, *py, side_mask) &&
                            econ_dry_line_between(app, is_monster, ox, oy, *px, *py)) return 0;
                        if ((mode & 1) == 0 && low_gold == 0 &&
                            econ_can_build_tile(app, *px, *py) &&
                            econ_dry_line_between(app, is_monster, ox, oy, *px, *py)) return 1;
                        if ((mode & 2) == 0 &&
                            econ_find_forest_upgrade(app, *px, *py, reg_idx) != 0 &&
                            econ_dry_line_between(app, is_monster, ox, oy, *px, *py)) return 1;
                    }
                }
            }
        }
    }

    if ((mode & 1) == 0) {
        app.world.regions[reg_idx]->flags |= to_raw(RegionFlag::AutoBuild);
    }
    *px = ox;
    *py = oy;
    return 0;
}

static u16 econ_pick_ai_bldg(GameApp &app, u8 reg_idx, int x, int y)
{
    Region *reg = app.world.regions[reg_idx].get();
    u16 b;

    if ((reg->flags & to_raw(RegionFlag::AutoBuild)) != 0 && (reg->flags & to_raw(RegionFlag::AutoExpand)) != 0) {
        return 0;
    }

    if (reg->side == 0) {
        b = econ_find_forest_upgrade(app, x, y, reg_idx);
        if ((kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) != 0) {
            return b;
        }
        if ((reg->flags & to_raw(RegionFlag::AutoBuild)) != 0) {
            return 0;
        }
        if (reg->gold == 0) {
            return 0;
        }
        if (reg->food_prod < (u16)((reg->population * 3U) >> 2)) {
            return 0;
        }
        b = (u16)build_select_group_rand_bldg(app, build_select_region_class(app, reg_idx));
        if (reg->gold < (i32)kBldgDefs[b].cost) {
            return 0;
        }
        return b;
    }

    b = econ_find_monster_upgrade(app, x, y);
    if ((kBldgDefs[b].flags & to_raw(BldgFlag::Rock)) != 0) {
        if (app.engine.rand_range(0x14) == 0) return 0x72;
        if (app.engine.rand_range(4) == 0) return 0x71;
        return 0x70;
    }
    if (app.engine.rand_range(2) == 0 && (kBldgDefs[b].flags & to_raw(BldgFlag::Tree)) != 0) {
        if (kBldgDefs[b].tier == 0) {
            b = (u16)(b + 6U);
        }
        return b;
    }
    if (app.engine.rand_range(8) == 0 ||
        (app.engine.rand_range(3) == 0 && reg->food_prod < reg->population)) {
        return (u16)(app.engine.rand_range(3) + 1U);
    }
    if (app.engine.rand_range(0x0C) == 0) {
        b = (u16)(app.engine.rand_range(3) + 0x2BU);
        if (reg->gold >= (i32)kBldgDefs[b].cost) {
            return b;
        }
    }
    if (app.engine.rand_range(0x0C) == 0) {
        b = (u16)(app.engine.rand_range(3) + 0xECU);
        if (reg->gold >= (i32)kBldgDefs[b].cost) {
            return b;
        }
    }
    {
        u8 base = kUnitDefs[reg->unit_type].lair_bldg_base;
        b = (u16)((u16)base + app.engine.rand_range(3));
        if (reg->gold < (i32)kBldgDefs[b].cost) {
            return (u16)base;
        }
        return b;
    }
}

void region_expand_border(GameApp &app, u8 reg_idx, u8 *flag_ptr)
{
    Region *reg = app.world.regions[reg_idx].get();
    u8 out_idx = (u8)app.world.outpost_count;
    u8 pick, seen, mode, low_gold, res;
    int tx, ty;
    u16 b;

    if (reg->border_bldgs != 0 &&
        app.engine.rand_range(100) < ((u16)reg->border_bldgs * 100U) / ((u16)reg->border_bldgs + 1U)) {
        pick = (u8)app.engine.rand_range(reg->border_bldgs);
        seen = 0;
        for (out_idx = 0; out_idx < (u8)app.world.outpost_count; out_idx++) {
            u16 obj = app.world.outpost_objs[out_idx];
            if (kBldgDefs[app.world.tile_defs[obj].bldg_id].group_id == 0x12 &&
                app.world.tile_defs[obj].region_idx == reg_idx) {
                if (seen == pick) break;
                seen++;
            }
        }
    }

    if (out_idx < (u8)app.world.outpost_count) {
        u16 obj = app.world.outpost_objs[out_idx];
        tx = (int)app.world.tile_defs[obj].x;
        ty = (int)app.world.tile_defs[obj].y;
    } else {
        tx = (int)reg->castle_x;
        ty = (int)reg->castle_y;
    }

    low_gold = (reg->gold < 10) ? 1 : 0;
    mode = ((kUnitDefs[reg->unit_type].flags1 & UDEF1_WILD_MONSTER) != 0) ? 3 : 0;
    if ((reg->flags & to_raw(RegionFlag::AutoBuild)) != 0) mode |= 1;
    if ((reg->flags & to_raw(RegionFlag::AutoExpand)) != 0) mode |= 2;

    res = econ_pick_expand_tile(app, &tx, &ty, reg_idx, mode, low_gold);
    if (res != 0) {
        if (res != 1) {
            return;
        }
        b = econ_pick_ai_bldg(app, reg_idx, tx, ty);
        if (b == 0) {
            tx = (int)reg->castle_x;
            ty = (int)reg->castle_y;
        } else {
            if ((kBldgDefs[b].flags & (to_raw(BldgFlag::Tree) | to_raw(BldgFlag::Mine))) == 0) {
                if (reg->gold < (i32)kBldgDefs[b].cost) {
                    reg->gold = 0;
                } else {
                    reg->gold -= (i32)kBldgDefs[b].cost;
                }
            }
            build_queue(app, (u8)b, (i16)tx, (i16)ty, flag_ptr, reg_idx);
        }
    }

    if (reg->side == 0) {
        if (reg->housing < reg->population) {
            stronghold_spawn_wave_unit(app, reg_idx, (i16)tx, (i16)ty, 1);
        } else {
            stronghold_spawn_wave_unit(app, reg_idx, (i16)tx, (i16)ty, 0);
        }
    } else {
        stronghold_spawn_wave_unit(app, reg_idx, 0, 0, 0);
    }
}

void econ_season_tick(GameApp &app)
{
    u8 redraw_mini = 0;
    int i;
    Region *reg;

    for (i = 0; i < (int)app.world.region_count; i++) {
        reg = app.world.regions[i].get();
        if (reg->is_active != 0 &&
            (u8)app.engine.rand_range(kUnitDefs[reg->unit_type].spawn_chance) < reg->abilities[5] &&
            (reg->side != 0 || reg->housing >= reg->population)) {
            if (app.world.unit_count < 540U) {
                region_expand_border(app, (u8)i, &redraw_mini);
            } else if (reg->side == 0) {
                if (reg->total_units < 35U) {
                    region_expand_border(app, (u8)i, &redraw_mini);
                } else if (reg->total_units < 75U) {
                    if (app.engine.rand_range(8) == 0) {
                        region_expand_border(app, (u8)i, &redraw_mini);
                    }
                } else if (app.engine.rand_range(16) == 0) {
                    region_expand_border(app, (u8)i, &redraw_mini);
                }
            } else if ((i16)reg->home_units == 0) {
                region_expand_border(app, (u8)i, &redraw_mini);
            } else if (reg->total_units < 25U) {
                region_expand_border(app, (u8)i, &redraw_mini);
            } else if (reg->total_units < 50U) {
                if (app.engine.rand_range(8) == 0) {
                    region_expand_border(app, (u8)i, &redraw_mini);
                }
            } else if (app.engine.rand_range(16) == 0) {
                region_expand_border(app, (u8)i, &redraw_mini);
            }
        }
    }

    if (redraw_mini == 0) {
        render3d_refresh_2d_views(app);
    } else {
        render3d_redraw_minimap(app);
    }
}

u8 region_reveal_tile(GameApp &app, u8 x, u8 y)
{
    int dy;

    if (app.hud.map_overlay_mode == 0) {
        if ((int)y < app.world.map_seed_x - 4 || (int)y > app.world.map_seed_x) {
            return 0;
        }
    } else {
        if ((int)y < app.world.map_seed_x - 2 || (int)y > app.world.map_seed_x) {
            return 0;
        }
    }
    dy = app.world.map_seed_x - (int)y;
    if ((int)x < app.world.map_seed_y + app.hud.proj_min_col[dy] ||
        (int)x > app.world.map_seed_y + app.hud.proj_max_col[dy]) {
        return 0;
    }
    return 1;
}

static u8 econ_tile_in_close_view(GameApp &app, u8 x, u8 y)
{
    int dy;

    if (app.hud.map_overlay_mode == 0) {
        if ((int)y < app.world.map_seed_x - 2 || (int)y > app.world.map_seed_x) {
            return 0;
        }
    } else {
        if ((int)y < app.world.map_seed_x - 1 || (int)y > app.world.map_seed_x) {
            return 0;
        }
    }
    dy = app.world.map_seed_x - (int)y;
    if ((int)x < app.world.map_seed_y + app.hud.proj_min_col[dy] ||
        (int)x > app.world.map_seed_y + app.hud.proj_max_col[dy]) {
        return 0;
    }
    return 1;
}

/* Computes region morale (0..100) from housing, jobs, and food
 * ratios relative to population, each capped at 200 and averaged /6. */
u8 region_calc_morale(GameApp &app, u8 reg_idx)
{
    const Region *reg = app.world.regions[reg_idx].get();
    u16 pop;
    u16 housing_pct;
    u16 jobs_pct;
    i16 food_pct;

    pop = reg->population;
    if (pop == 0) {
        return 0;
    }

    housing_pct = (u16)((u32)reg->food_prod * 100UL / (u32)pop);
    if (housing_pct > 200) {
        housing_pct = 200;
    }

    jobs_pct = (u16)((u32)reg->housing * 100UL / (u32)pop);
    if (jobs_pct > 200) {
        jobs_pct = 200;
    }

    food_pct = (i16)((i32)reg->income * 100L / (i32)pop);
    if (food_pct < 0) {
        food_pct = 0;
    }
    if (food_pct > 200) {
        food_pct = 200;
    }

    return (u8)((housing_pct + jobs_pct + (u16)food_pct) / 6U);
}

} // namespace stronghold
