/*
 * src/ovr22.c - Overlay 22: Region economy, food/income formulas, training,
 *                           AI expansion & visibility
 *
 * Portable flat C11 port of Stronghold (1993) OVR_22.
 */

#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"
#include "plat_video.h"

#define UNIT_PTR(i)    ((u8 *)g_units + (u32)(i) * 0x37U)
#define REG_PTR(r)     ((u8 *)g_temp_allocs[(u8)(r)])
#define COMMON_FUND    (g_state_8991)

#define MAP_FLAGS_AT(x, y) (g_map_flags[(y) * 148 + (x)])
#define MAP_ELEV_AT(x, y)  (g_map_elev[(y) * 148 + (x)])
#define MAP_OBJ_AT(x, y)   (g_map_objs[(x) * 60 + (y)])

static i16 rd_i16(const u8 *p)
{
    u16 v = (u16)((u16)p[0] | ((u16)p[1] << 8));
    return (i16)v;
}

static u16 rd_u16(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i32 rd_i32(const u8 *p)
{
    u32 v = (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
    return (i32)v;
}

static u32 rd_u32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void wr_i16(u8 *p, i16 v)
{
    u16 uv = (u16)v;
    p[0] = (u8)(uv & 0xFFU);
    p[1] = (u8)((uv >> 8) & 0xFFU);
}

static void wr_u16(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
}

static void wr_i32(u8 *p, i32 v)
{
    u32 uv = (u32)v;
    p[0] = (u8)(uv & 0xFFU);
    p[1] = (u8)((uv >> 8) & 0xFFU);
    p[2] = (u8)((uv >> 16) & 0xFFU);
    p[3] = (u8)((uv >> 24) & 0xFFU);
}

static void wr_u32(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

#define BLDG_FLAGS(b)  rd_u16(g_bldg_defs[b].props + 5)
#define BLDG_INCOME(b) rd_i16(g_bldg_defs[b].props + 7)
#define BLDG_COST(b)   rd_u16(g_bldg_defs[b].props + 9)
#define BLDG_CAP(b)    rd_u16(g_bldg_defs[b].props + 14)
#define UDEF_W3C(uid)  rd_u16(g_unit_defs[uid].extra + 0x10)
#define UDEF_W40(uid)  rd_u16(g_unit_defs[uid].extra + 0x14)
#define UDEF_CLS(uid)  ((i8)g_unit_defs[uid].extra[0x1A])

static u8   ovr22_tile_flat_dry(int x, int y);
static u16  ovr22_halve_for_dwarf(u8 reg_idx, u16 val);
static i16  ovr22_scale_farm(u8 reg_idx, i16 val);
static u8   ovr22_calc_unit_cap(u8 reg_idx);
static u8   ovr22_try_recruit(int unit_idx);
static void ovr22_demolish_obj(int obj_idx, u8 *dirty_out, u8 reg_idx);
static u32  ovr22_base_train_xp(u8 *u);
static void ovr22_try_equip_weapon(int unit_idx);
static void ovr22_try_equip_armor(int unit_idx);
static void ovr22_try_equip_shield(int unit_idx);
static u32  ovr22_scale_xp(u32 xp, int bonus_pct);
static u8   ovr22_can_build_tile(int x, int y);
static u8   ovr22_tile_owned_safe(int x, int y, u8 reg_idx, u16 mask);
static u16  ovr22_find_monster_upgrade(int x, int y);
static u16  ovr22_find_forest_upgrade(int x, int y, u8 reg_idx);
static u8   ovr22_tile_flat_safe(int x, int y, u16 mask);
static u8   ovr22_dry_line_between(u8 is_monster, int x1, int y1, int x2, int y2);
static u8   ovr22_find_active_build(int *px, int *py, u8 reg_idx, u16 mask);
static u8   ovr22_pick_expand_tile(int *px, int *py, u8 reg_idx, u8 mode, u8 low_gold);
static u16  ovr22_pick_ai_bldg(u8 reg_idx, int x, int y);
static u8   ovr22_tile_in_close_view(u8 x, u8 y);

static u8 ovr22_tile_flat_dry(int x, int y)
{
    int e0, e1, mn, mx;

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3B) {
        g_flat_fail_reason = 2;
        return 0;
    }
    if ((MAP_FLAGS_AT(x, y) & 3U) != 0 || (MAP_FLAGS_AT(x, y + 1) & 3U) != 0) {
        g_flat_fail_reason = 1;
        return 0;
    }
    e0 = (int)MAP_ELEV_AT(x, y + 1);
    e1 = (int)MAP_ELEV_AT(x + 1, y + 1);
    mn = e0;
    mx = e0;
    if (e1 < mn) mn = e1;
    if (e1 > mx) mx = e1;
    if (mx - mn < 9) {
        g_flat_fail_reason = 3;
        return 1;
    }
    return 0;
}

char *ovr22_get_region_class_name(u8 reg_idx)
{
    u8 cls = REG_PTR(reg_idx)[0x2F];
    if (cls < 7) {
        return g_class_singular[cls];
    }
    return "monster";
}

static u16 ovr22_halve_for_dwarf(u8 reg_idx, u16 val)
{
    if (REG_PTR(reg_idx)[0x2F] == 4) {
        val >>= 1;
    }
    return val;
}

static i16 ovr22_scale_farm(u8 reg_idx, i16 val)
{
    u16 bonus = rd_u16(REG_PTR(reg_idx) + 0x87);

    if (bonus >= 10U) {
        val = (i16)((u16)val << 1);
    } else if (bonus != 0) {
        val = (i16)(((u32)(u16)val * (u32)(bonus + 10U)) / 10U);
    }
    if (REG_PTR(reg_idx)[0x2F] == 6) {
        val = (i16)(((u32)(u16)val * 150U) / 100U);
    }
    return val;
}

i16 ovr22_calc_bldg_food(u8 bldg_id, u8 reg_idx, i16 x, i16 y)
{
    u16 val;

    if (g_bldg_defs[bldg_id].props[23] == 0x16) {
        return 0;
    }
    if (g_bldg_defs[bldg_id].props[12] == 0) {
        return 0;
    }

    if ((BLDG_FLAGS(bldg_id) & 0x20U) != 0) {
        val = ovr22_halve_for_dwarf(reg_idx, (u16)g_bldg_defs[bldg_id].props[12]);
    } else if ((BLDG_FLAGS(bldg_id) & 0x80U) != 0) {
        val = (u16)ovr22_scale_farm(reg_idx, (i16)g_bldg_defs[bldg_id].props[12]);
    } else {
        val = (u16)g_bldg_defs[bldg_id].props[12];
    }

    if (val == 0) {
        return 0;
    }

    if (g_bldg_defs[bldg_id].props[23] == 0x19) {
        if (g_cur_season == 0) {
            if (g_world_state_92c8 < 15U) {
                val >>= 2;
            } else {
                val >>= 1;
            }
        } else if (g_cur_season == 2) {
            val = (u16)(val + (val >> 2));
        }
        return (i16)val;
    }

    if ((BLDG_FLAGS(bldg_id) & 0x80U) != 0) {
        switch (ovr10_tile_slope_class(x, y)) {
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

    if (g_cur_season == 1) {
        val = (u16)(val + (val >> 2));
    } else if (g_cur_season == 2) {
        val >>= 2;
    }
    return (i16)val;
}

i16 ovr22_calc_bldg_income(u8 bldg_id, u8 reg_idx, i16 x, i16 y)
{
    i16 val;
    (void)x;
    (void)y;

    val = BLDG_INCOME(bldg_id);
    if (val == 0) {
        return 0;
    }
    if (g_bldg_defs[bldg_id].props[23] == 0x19) {
        if (g_cur_season == 0) {
            if (g_world_state_92c8 < 15U) {
                val = (i16)((u16)val >> 2);
            } else {
                val = (i16)((u16)val >> 1);
            }
        } else if (g_cur_season == 2) {
            val = (i16)((u16)val + ((u16)val >> 2));
        }
        return val;
    }
    if ((BLDG_FLAGS(bldg_id) & 0x20U) != 0) {
        return (i16)ovr22_halve_for_dwarf(reg_idx, (u16)val);
    }
    if ((BLDG_FLAGS(bldg_id) & 0x80U) != 0) {
        val = ovr22_scale_farm(reg_idx, val);
        if (g_cur_season == 1) {
            val = (i16)(val + (val / 4));
        } else if (g_cur_season == 2) {
            val = (i16)(val / 4);
        }
        return val;
    }
    return val;
}

/*
 * ovr22_init_region_ai
 * Recomputes all regional economic, storage, training, equipment, and morale totals.
 */
void ovr22_init_region_ai(u8 reg_idx)
{
    u8 *reg;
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
    reg = REG_PTR(reg_idx);

    memset(weap_prod, 0, sizeof(weap_prod));
    memset(arm_prod, 0, sizeof(arm_prod));
    memset(reg + 0x9A, 0, 3);
    memset(cap_bonus, 0, sizeof(cap_bonus));

    if (g_difficulty == 1) {
        vault_cap = 4000U;
    } else if (g_difficulty == 2) {
        vault_cap = 3000U;
    } else {
        vault_cap = 2000U;
    }
    memset(train_bldgs, 0, sizeof(train_bldgs));

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        g_tile_defs[i * 9 + 3] &= 0xFD;
    }

    side_mask = (u16)(0x1000U << reg[0x3F]);
    reg[0xAD] = 0;
    memset(reg + 0xAA, 0, 3);
    if (reg[0x3F] != 0) {
        reg[0x5D] &= 0xF9;
    } else {
        reg[0x5D] |= 4;
    }
    reg[0x5D] &= 0xF7;
    wr_u16(reg + 0xA0, 0);
    reg[0xA6] = 0;
    reg[0xA5] = 0;
    reg[0xA9] = 0;

    uid = reg[0x3E];
    is_mage = (UDEF_CLS(uid) == 1) ? 1 : 0;
    is_f_or_e = (UDEF_CLS(uid) == 0 || UDEF_CLS(uid) == 5) ? 1 : 0;
    reg[0xA8] = 0;
    g_has_xp_bldg = 0;

    for (obj = 0xF8U; obj < g_tile_def_count; obj++) {
        if (g_tile_defs[obj * 9 + 2] != reg_idx) {
            continue;
        }
        bldg_id = g_tile_defs[obj * 9];
        sx = (int)ovr24_tile_to_map_x(rd_i16(&g_tile_defs[obj * 9 + 4]));
        sy = (int)rd_i16(&g_tile_defs[obj * 9 + 6]);

        mask_here = 0;
        for (k = 0; k < 4; k++) {
            mask_here |= (MAP_FLAGS_AT(sx + (int)k - 2, sy) & 0x3000U);
        }
        mask_south = 0;
        if ((g_bldg_defs[bldg_id].props[2] & 3) == 1) {
            for (k = 0; k < 4; k++) {
                mask_south |= (MAP_FLAGS_AT(sx + (int)k - 2, sy + 1) & 0x3000U);
            }
        }
        if ((mask_here & side_mask) == 0 && (mask_south & side_mask) == 0) {
            continue;
        }

        g_tile_defs[obj * 9 + 3] |= 3;

        switch (g_bldg_defs[bldg_id].props[23]) {
        case 0x07:
            reg[0xAD]++;
            break;
        case 0x0E:
            cap_bonus[g_bldg_defs[bldg_id].props[21] - 1] =
                (u16)(cap_bonus[g_bldg_defs[bldg_id].props[21] - 1] + 5U);
            break;
        case 0x0F:
            reg[0x99 + g_bldg_defs[bldg_id].props[21]] =
                (u8)(reg[0x99 + g_bldg_defs[bldg_id].props[21]] + 3U);
            break;
        case 0x11:
            reg[0xA6]++;
            reg[0x5D] |= 8;
            break;
        case 0x12:
            reg[0xA8]++;
            break;
        case 0x14:
            reg[0x5D] &= 0xFB;
            break;
        case 0x15:
            reg[0xA5]++;
            break;
        case 0x16:
            wr_u16(reg + 0xA0, (u16)(rd_u16(reg + 0xA0) + (u16)g_bldg_defs[bldg_id].props[12]));
            break;
        case 0x17:
            if (reg[0x3F] == 0) {
                g_has_xp_bldg = 1;
            }
            break;
        case 0x1A:
            reg[0xA9 + g_bldg_defs[bldg_id].props[21]]++;
            break;
        case 0x1C:
            reg[0xA9] = (u8)(reg[0xA9] + g_bldg_defs[bldg_id].props[21] * 3U);
            if (reg[0xA9] > 100) {
                reg[0xA9] = 100;
            }
            break;
        }

        if (g_bldg_defs[bldg_id].props[23] == 0x13) {
            vault_cap += (u32)BLDG_CAP(bldg_id);
        } else {
            granary_cap += (u32)BLDG_CAP(bldg_id);
        }

        if (g_bldg_defs[bldg_id].props[23] == 0x1D) {
            if (!is_mage) {
                arm_prod[g_bldg_defs[bldg_id].props[21] - 1] =
                    (u16)(arm_prod[g_bldg_defs[bldg_id].props[21] - 1] + (u16)g_bldg_defs[bldg_id].props[13]);
            }
        } else if (g_bldg_defs[bldg_id].props[23] == 0x10) {
            if (is_mage) {
                arm_prod[g_bldg_defs[bldg_id].props[21] - 1] =
                    (u16)(arm_prod[g_bldg_defs[bldg_id].props[21] - 1] + (u16)g_bldg_defs[bldg_id].props[13]);
            }
        } else if (g_bldg_defs[bldg_id].props[13] != 0) {
            if (g_bldg_defs[bldg_id].props[23] == 0x0D) {
                if (is_f_or_e) {
                    weap_prod[g_bldg_defs[bldg_id].props[21] - 1] =
                        (u16)(weap_prod[g_bldg_defs[bldg_id].props[21] - 1] + (u16)g_bldg_defs[bldg_id].props[13]);
                }
            } else {
                weap_prod[g_bldg_defs[bldg_id].props[21] - 1] =
                    (u16)(weap_prod[g_bldg_defs[bldg_id].props[21] - 1] + (u16)g_bldg_defs[bldg_id].props[13]);
            }
        }

        housing = (u16)(housing + (u16)g_bldg_defs[bldg_id].props[11]);
        if (obj >= 0xF8U) {
            food_prod = (u16)(food_prod + (u16)ovr22_calc_bldg_food(bldg_id, reg_idx,
                                                                    rd_i16(&g_tile_defs[obj * 9 + 4]),
                                                                    rd_i16(&g_tile_defs[obj * 9 + 6])));
            income = (i16)(income + ovr22_calc_bldg_income(bldg_id, reg_idx,
                                                           rd_i16(&g_tile_defs[obj * 9 + 4]),
                                                           rd_i16(&g_tile_defs[obj * 9 + 6])));
        }

        if ((BLDG_FLAGS(bldg_id) & 1U) != 0 &&
            (reg[0x2F] == 0xFF || ((u16)g_bldg_defs[bldg_id].props[3] & (1U << reg[0x2F])) != 0) &&
            g_bldg_defs[bldg_id].props[21] <= 3) {
            train_bldgs[g_bldg_defs[bldg_id].props[21]]++;
        }

        if ((BLDG_FLAGS(bldg_id) & 0x0200U) != 0) {
            farm_bonus = (u16)(farm_bonus + (u16)g_bldg_defs[bldg_id].props[21]);
        }
    }

    for (i = 0; i < g_unit_count; i++) {
        if (UNIT_PTR(i)[0x1A] == reg_idx) {
            pop = (u16)(pop + (u16)UNIT_PTR(i)[0x0E]);
        }
    }

    thieves = reg[0xAD];
    for (tier = 2; tier >= 0; tier--) {
        if (reg[0xAA + tier] > thieves) {
            reg[0xAA + tier] = thieves;
            thieves = 0;
        } else {
            thieves = (u8)(thieves - reg[0xAA + tier]);
        }
    }
    steal_pct = 0;
    for (tier = 0; tier < 3; tier++) {
        steal_pct += (int)reg[0xAA + tier] * (tier + 1) * 3;
    }
    reg[0xAA] = (steal_pct >= 50) ? 50 : (u8)steal_pct;

    wr_u16(reg + 0x94, cap_bonus[0]);
    wr_u16(reg + 0x96, cap_bonus[1]);
    wr_u16(reg + 0x98, cap_bonus[2]);

    max_train = (train_bldgs[1] > 5U) ? 5U : train_bldgs[1];
    if (max_train + train_bldgs[2] > 10U) {
        max_train = 10U;
    } else {
        max_train = (u16)(max_train + train_bldgs[2]);
    }
    max_train = (u16)(max_train + train_bldgs[3]);

    if (train_bldgs[3] > 0) {
        reg[0x53] = 0xFF;
    } else if (train_bldgs[2] > 0) {
        reg[0x53] = 12;
    } else if (train_bldgs[1] > 0) {
        reg[0x53] = 8;
    } else {
        reg[0x53] = 4;
    }

    wr_u16(reg + 0x82, zero_82);
    if ((i32)granary_cap > 0xFFFF) {
        wr_u32(reg + 0x7E, 0xFFFFU);
    } else {
        wr_u32(reg + 0x7E, granary_cap);
    }

    wr_u16(reg + 0x5B, housing);
    wr_u16(reg + 0x4D, pop);
    wr_u16(reg + 0x4F, food_prod);
    wr_i16(reg + 0x54, income);
    wr_u32(reg + 0x8A, vault_cap);
    wr_u16(reg + 0x64, weap_prod[0]);
    wr_u16(reg + 0x66, weap_prod[1]);
    wr_u16(reg + 0x68, weap_prod[2]);
    wr_u16(reg + 0x70, arm_prod[0]);
    wr_u16(reg + 0x72, arm_prod[1]);
    wr_u16(reg + 0x74, arm_prod[2]);
    wr_u16(reg + 0x87, farm_bonus);
    reg[0x52] = (max_train <= 0xFFU) ? (u8)max_train : 0xFF;

    reg[0x84] = ovr36_calc_region_morale(reg_idx);
    ovr22_calc_unit_cap(reg_idx);
}

static u8 ovr22_calc_unit_cap(u8 reg_idx)
{
    u8 *reg = REG_PTR(reg_idx);
    u8 cap;

    if (reg[0x3F] == 0) {
        u8 base = (u8)(rd_u16(reg + 0x45) / 10U);
        cap = (u8)(base + 2U);
        if (rd_u16(reg + 0x4F) >= (u16)((rd_u16(reg + 0x4D) * 3U) >> 1)) {
            cap = (u8)(base + 4U);
        }
    } else {
        cap = (u8)(g_world_state_91e6 / 2U + 1U);
    }
    if (cap > 10) {
        cap = 10;
    }
    reg[0xA4] = cap;
    return cap;
}

static u8 ovr22_try_recruit(int unit_idx)
{
    u8 *u = UNIT_PTR(unit_idx);
    u8 reg_idx = u[0x1A];
    u8 *reg;
    u8 tier;

    if (reg_idx == 0xFF) {
        return 0;
    }
    if ((UDEF_W40(u[0x0D]) & 0x0800U) != 0) {
        return 0;
    }
    reg = REG_PTR(reg_idx);
    if (reg[0x3F] == 0 && rd_u16(reg + 0x5B) < rd_u16(reg + 0x4D)) {
        return 0;
    }
    tier = 3;
    while (tier != 0 && rd_i16(reg + (u32)tier * 2U + 0x8C) == 0) {
        tier--;
    }
    if (u[0x0E] < (u8)(reg[0xA4] + tier)) {
        u[0x0E]++;
        return 1;
    }
    return 0;
}

static void ovr22_demolish_obj(int obj_idx, u8 *dirty_out, u8 reg_idx)
{
    u16 i;
    i16 ox = rd_i16(&g_tile_defs[obj_idx * 9 + 4]);
    i16 oy = rd_i16(&g_tile_defs[obj_idx * 9 + 6]);
    u8 bldg_id;

    for (i = 0; i < g_world_flag_91df; i++) {
        if (g_build_queue[i].x == ox && g_build_queue[i].y == oy) {
            return;
        }
    }
    bldg_id = g_tile_defs[obj_idx * 9];
    if ((BLDG_FLAGS(bldg_id) & 4U) != 0) {
        return;
    }
    if (ovr22_reveal_tile((u8)ox, (u8)oy)) {
        *dirty_out = 1;
    }
    ovr23_queue_build(0, ox, oy, dirty_out, reg_idx);
    if (g_bldg_defs[bldg_id].tile_class > 1) {
        ovr23_queue_build(0, (i16)(ox + 1), oy, dirty_out, reg_idx);
        if (g_bldg_defs[bldg_id].tile_class > 3) {
            ovr23_queue_build(0, (i16)(ox + 2), oy, dirty_out, reg_idx);
            ovr23_queue_build(0, (i16)(ox + 3), oy, dirty_out, reg_idx);
        }
    }
}

static u32 ovr22_base_train_xp(u8 *u)
{
    u8 *reg = REG_PTR(u[0x1A]);
    u16 lvl = (u16)((u16)reg[0x52] + 1U);
    u8 cls;

    if ((u16)u[0x0F] < lvl) {
        lvl = (u16)u[0x0F];
    }
    if (lvl > 0x24U) {
        lvl = 0x24U;
    }
    cls = reg[0x2F];
    if (cls == 0xFF) {
        cls = 0;
    }
    while (g_xp_tables[cls][lvl] == 0 && lvl != 0) {
        lvl--;
    }
    return g_xp_tables[cls][lvl] / 30U;
}

i8 ovr22_wrap_mod6(i8 val)
{
    if (val < 0) {
        val = (i8)(val + 6);
    }
    return val;
}

static void ovr22_try_equip_weapon(int unit_idx)
{
    u8 *u = UNIT_PTR(unit_idx);
    u8 reg_idx = u[0x1A];
    u8 *reg;
    i8 cur, tier;

    if (reg_idx == 0xFF) {
        return;
    }
    cur = ovr12_get_unit_weapon_bonus(u);
    reg = REG_PTR(reg_idx);
    for (tier = 0; tier < 3; tier++) {
        i16 pool = rd_i16(reg + (int)tier * 2 + 0x6A);
        if (pool != 0 && cur < tier) {
            wr_i16(reg + (int)tier * 2 + 0x6A, (i16)(pool - 1));
            u[0x36] = (u8)(u[0x36] - (u[0x36] % 6) + (u8)ovr22_wrap_mod6(tier));
            return;
        }
    }
}

static void ovr22_try_equip_armor(int unit_idx)
{
    u8 *u = UNIT_PTR(unit_idx);
    u8 reg_idx = u[0x1A];
    u8 *reg;
    i8 cur, tier, best;
    u8 uid;

    if (reg_idx == 0xFF) {
        return;
    }
    cur = ovr12_get_ac_bonus(u);
    reg = REG_PTR(reg_idx);
    for (tier = 0; tier < 4; tier++) {
        i16 pool = rd_i16(reg + (int)tier * 2 + 0x76);
        if (pool != 0 && (int)cur < (int)tier + 1) {
            best = tier;
            wr_i16(reg + (int)tier * 2 + 0x76, (i16)(pool - 1));
            u[0x36] = (u8)(u[0x36] - ((u[0x36] / 6) % 6) * 6);
            uid = u[0x0D];
            if (UDEF_CLS(uid) == 3 && tier > 1) {
                best = 1;
            }
            if (UDEF_CLS(uid) == 1 && best > 2) {
                best = 2;
            }
            u[0x36] = (u8)(u[0x36] + (u8)ovr22_wrap_mod6((i8)(best + 1)) * 6);
            return;
        }
    }
}

static void ovr22_try_equip_shield(int unit_idx)
{
    u8 *u = UNIT_PTR(unit_idx);
    u8 reg_idx = u[0x1A];
    u8 *reg;

    if (reg_idx != 0xFF && (rd_u16(u + 0x14) & 2U) == 0) {
        reg = REG_PTR(reg_idx);
        if (reg[0xA7] != 0) {
            reg[0xA7]--;
            wr_u16(u + 0x14, (u16)(rd_u16(u + 0x14) | 2U));
        }
    }
}

static u32 ovr22_scale_xp(u32 xp, int bonus_pct)
{
    if (bonus_pct != 0) {
        xp = (xp * (u32)(bonus_pct + 100)) / 100U;
    }
    return xp;
}

void ovr22_economy_tick(void)
{
    u8 any_starved = 0;
    u8 redraw_mini = 0;
    u16 i, j, deficit, draw_amt, trade_amt, tax;
    u8 bldg_id, owner, is_enemy, p_reg, uid, party;
    u8 pct_build, pct_train, pct_recruit, roll;
    u8 do_recruit, do_train, do_build, starving;
    int xp_bonus, processed, sx, sy, excess, max_roll;
    i32 steal;
    u8 *reg;
    u8 *other;
    u8 *u;

    if (g_suppress_msgs != 0) {
        return;
    }

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        g_tile_defs[i * 9 + 3] &= 0xFC;
    }

    for (i = 0; i < (u16)g_temp_alloc_count; i++) {
        if (REG_PTR(i)[0x3D] != 0) {
            ovr22_init_region_ai((u8)i);
        }
    }

    g_sub_err = 0x3E;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    /* Unoccupied building decay */
    for (j = 0xF8U; j < g_tile_def_count; j++) {
        if ((g_tile_defs[j * 9 + 3] & 3) == 0) {
            owner = g_tile_defs[j * 9 + 2];
            max_roll = (owner == 0xFF || REG_PTR(owner)[0x3F] == 0) ? 150 : 1500;
            if (g_tile_defs[j * 9 + 1] != 0) {
                if ((int)ovr17_rand_range((u16)max_roll) <
                    (int)(100 - g_bldg_defs[g_tile_defs[j * 9]].props[20])) {
                    bldg_id = g_tile_defs[j * 9];
                    g_tile_defs[j * 9 + 1]--;
                    if ((BLDG_FLAGS(bldg_id) & 4U) == 0 &&
                        (g_tile_defs[j * 9 + 1] == 0 || (BLDG_FLAGS(bldg_id) & 0x0200U) != 0)) {
                        ovr22_demolish_obj((int)j, &redraw_mini, g_tile_defs[j * 9 + 2]);
                    } else if ((g_bldg_sprites_b[bldg_id][1] != NULL ||
                                g_bldg_defs[bldg_id].props[2] == 0x10) &&
                               ovr22_tile_in_close_view(g_tile_defs[j * 9 + 4], g_tile_defs[j * 9 + 6])) {
                        redraw_mini = 1;
                    }
                }
            }
        }
    }

    g_sub_err = 0x43;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    /* Per-region treasury, food, housing, equipment production & theft */
    for (i = 0; i < (u16)g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] == 0) {
            continue;
        }
        wr_u16(reg + 0xA2, 0);
        is_enemy = reg[0x3F];
        starving = (is_enemy == 0 &&
                    rd_u16(reg + 0x4F) < (rd_u16(reg + 0x4D) >> 1)) ? 1 : 0;

        if (rd_i32(reg + 0x56) + (i32)rd_i16(reg + 0x54) < 0) {
            for (j = 0xF8U; j < g_tile_def_count; j++) {
                bldg_id = g_tile_defs[j * 9];
                if (g_tile_defs[j * 9 + 2] == (u8)i && BLDG_INCOME(bldg_id) < 0) {
                    if (rd_i32(reg + 0x56) + (i32)BLDG_INCOME(bldg_id) < 0) {
                        if (is_enemy == 0 && g_tile_defs[j * 9 + 1] != 0) {
                            if ((u8)ovr17_rand_range(100) >= g_bldg_defs[bldg_id].props[20]) {
                                if (g_tile_defs[j * 9 + 1] != 0) {
                                    g_tile_defs[j * 9 + 1]--;
                                }
                                if ((BLDG_FLAGS(bldg_id) & 4U) == 0 &&
                                    (g_tile_defs[j * 9 + 1] == 0 || (BLDG_FLAGS(bldg_id) & 0x0200U) != 0)) {
                                    ovr22_demolish_obj((int)j, &redraw_mini, (u8)i);
                                } else if ((g_bldg_sprites_b[bldg_id][1] != NULL ||
                                            g_bldg_defs[bldg_id].props[2] == 0x10) &&
                                           ovr22_tile_in_close_view(g_tile_defs[j * 9 + 4], g_tile_defs[j * 9 + 6])) {
                                    redraw_mini = 1;
                                }
                            }
                        }
                    } else {
                        wr_i32(reg + 0x56, rd_i32(reg + 0x56) + (i32)BLDG_INCOME(bldg_id));
                    }
                }
            }
            wr_i32(reg + 0x56, 0);
        } else {
            if (is_enemy == 0 && rd_i16(reg + 0x54) > 0) {
                tax = (u16)(rd_i16(reg + 0x54) / 10);
            } else {
                tax = 0;
            }
            COMMON_FUND += (i32)(i16)tax;
            wr_i32(reg + 0x56, rd_i32(reg + 0x56) + (i32)((int)rd_i16(reg + 0x54) - (int)(i16)tax));
        }

        /* Food consumption / granary / market / starvation */
        if ((UDEF_W3C(reg[0x3E]) & 0x0100U) == 0) {
            if (rd_u16(reg + 0x4F) < rd_u16(reg + 0x4D)) {
                deficit = (u16)(rd_u16(reg + 0x4D) - rd_u16(reg + 0x4F));
                if (rd_i32(reg + 0x60) > 0) {
                    if (rd_i32(reg + 0x60) > (i32)deficit) {
                        draw_amt = deficit;
                    } else {
                        draw_amt = (u16)rd_i32(reg + 0x60);
                    }
                    deficit = (u16)(deficit - draw_amt);
                    wr_i32(reg + 0x60, rd_i32(reg + 0x60) - (i32)draw_amt);
                }
                if (deficit != 0) {
                    trade_amt = deficit;
                    if (trade_amt > rd_u16(reg + 0xA0)) {
                        trade_amt = rd_u16(reg + 0xA0);
                    }
                    if (rd_i32(reg + 0x56) < (i32)trade_amt) {
                        trade_amt = (u16)rd_i32(reg + 0x56);
                    }
                    wr_i32(reg + 0x56, rd_i32(reg + 0x56) - (i32)trade_amt);
                    deficit = (u16)(deficit - trade_amt);
                    wr_u16(reg + 0xA2, trade_amt);
                }
                if (is_enemy == 0) {
                    for (j = 0; deficit != 0 && j < (u16)g_temp_alloc_count; j++) {
                        other = REG_PTR(j);
                        if (other[0x3D] != 0 && other[0x3F] == 0 &&
                            rd_i32(other + 0x60) != 0) {
                            if (rd_i32(other + 0x60) > (i32)deficit) {
                                draw_amt = deficit;
                            } else {
                                draw_amt = (u16)rd_i32(other + 0x60);
                            }
                            deficit = (u16)(deficit - draw_amt);
                            wr_i32(other + 0x60, rd_i32(other + 0x60) - (i32)draw_amt);
                        }
                    }
                }
                for (j = 0; j < g_unit_count && deficit != 0; j++) {
                    u = UNIT_PTR(j);
                    if (u[0x18] == 0 && u[0x1A] == (u8)i && (starving || u[0x0E] > 1)) {
                        if (u[0x0E] != 0) {
                            if (g_debug_flag != 0) {
                                printf("kill 3\r");
                            }
                            u[0x0E]--;
                            if (u[0x0E] == 0) {
                                any_starved = 1;
                            }
                        }
                        deficit--;
                    }
                }
            } else {
                wr_i32(reg + 0x60, rd_i32(reg + 0x60) + (i32)(rd_u16(reg + 0x4F) - rd_u16(reg + 0x4D)));
            }
        }

        /* Sell surplus granary food above capacity */
        if (rd_i32(reg + 0x60) > rd_i32(reg + 0x7E)) {
            if (rd_i32(reg + 0x60) - rd_i32(reg + 0x7E) <= (i32)rd_u16(reg + 0xA0)) {
                trade_amt = (u16)(rd_i32(reg + 0x60) - rd_i32(reg + 0x7E));
            } else {
                trade_amt = rd_u16(reg + 0xA0);
            }
            wr_i16(reg + 0xA2, (i16)(-(int)trade_amt));
            wr_i32(reg + 0x56, rd_i32(reg + 0x56) + (i32)trade_amt);
            wr_i32(reg + 0x60, rd_i32(reg + 0x7E));
        }

        /* Overcrowding attrition */
        if (rd_u16(reg + 0x5B) < rd_u16(reg + 0x4D) &&
            (UDEF_W3C(reg[0x3E]) & 0x0080U) == 0) {
            deficit = (u16)(rd_u16(reg + 0x4D) - rd_u16(reg + 0x5B));
            for (j = 0; j < g_unit_count && deficit != 0; j++) {
                u = UNIT_PTR(j);
                if (u[0x1A] == (u8)i && u[0x18] == 0 &&
                    rd_i16(u + 8) == 0 && rd_i16(u + 10) == 0 &&
                    u[0x0E] > 3) {
                    if (g_debug_flag != 0) {
                        printf("kill 2 \r");
                    }
                    u[0x0E]--;
                    deficit--;
                }
            }
        }

        ovr25_tick_war_timer((i16)i);

        /* Refresh available weapon/armor/shield craft pools */
        memset(reg + 0x6A, 0, 6);
        memset(reg + 0x76, 0, 6);

        if ((u8)ovr17_rand_range(100) < reg[0xA9]) {
            wr_u16(reg + 0x6C, rd_u16(reg + 0x64));
        } else {
            wr_u16(reg + 0x6A, rd_u16(reg + 0x64));
        }
        if ((u8)ovr17_rand_range(100) < reg[0xA9]) {
            wr_u16(reg + 0x6E, rd_u16(reg + 0x66));
        } else {
            wr_u16(reg + 0x6C, (u16)(rd_u16(reg + 0x6C) + rd_u16(reg + 0x66)));
        }
        wr_u16(reg + 0x6E, (u16)(rd_u16(reg + 0x6E) + rd_u16(reg + 0x68)));

        if ((u8)ovr17_rand_range(100) < reg[0xA9]) {
            wr_u16(reg + 0x78, rd_u16(reg + 0x70));
        } else {
            wr_u16(reg + 0x76, rd_u16(reg + 0x70));
        }
        if ((u8)ovr17_rand_range(100) < reg[0xA9]) {
            wr_u16(reg + 0x7A, rd_u16(reg + 0x72));
        } else {
            wr_u16(reg + 0x78, (u16)(rd_u16(reg + 0x78) + rd_u16(reg + 0x72)));
        }
        if ((u8)ovr17_rand_range(100) < reg[0xA9]) {
            wr_u16(reg + 0x7C, rd_u16(reg + 0x74));
        } else {
            wr_u16(reg + 0x7A, (u16)(rd_u16(reg + 0x7A) + rd_u16(reg + 0x74)));
        }
        reg[0xA7] = reg[0xA6];

        if (reg[0x3F] != 0 && rd_i32(reg + 0x56) <= 0) {
            wr_i32(reg + 0x56, 50);
        }

        /* Thief guild skimming from allied player regions */
        if (reg[0xAA] != 0) {
            u16 pct = reg[0xAA];
            for (j = 0; j < (u16)g_temp_alloc_count; j++) {
                if (rd_i32(reg + 0x56) >= rd_i32(reg + 0x8A)) {
                    break;
                }
                other = REG_PTR(j);
                if (other[0x3D] != 0 && rd_i16(other + 0x54) > 0 &&
                    other[0x3F] == 0 && j != i) {
                    steal = (i32)(((u32)(u16)rd_i16(other + 0x54) * (u32)pct) / 100U);
                    if (rd_i32(reg + 0x8A) - rd_i32(reg + 0x56) < steal) {
                        steal = rd_i32(reg + 0x8A) - rd_i32(reg + 0x56);
                    }
                    if (rd_i32(other + 0x56) < steal) {
                        steal = rd_i32(other + 0x56);
                    }
                    wr_i32(reg + 0x56, rd_i32(reg + 0x56) + steal);
                    wr_i32(other + 0x56, rd_i32(other + 0x56) - steal);
                }
            }
        }

        if (rd_i32(reg + 0x56) < 0) {
            wr_i32(reg + 0x56, 0);
        }
        if (rd_i32(reg + 0x56) > rd_i32(reg + 0x8A)) {
            wr_i32(reg + 0x56, rd_i32(reg + 0x8A));
        }
    }

    g_sub_err = 0x40;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    /* Mine depletion */
    for (j = 0xF8U; j < g_tile_def_count; j++) {
        if ((BLDG_FLAGS(g_tile_defs[j * 9]) & 0x40U) != 0) {
            if (g_tile_defs[j * 9 + 8] != 0) {
                g_tile_defs[j * 9 + 8]--;
            }
            if (g_tile_defs[j * 9 + 8] == 0) {
                u8 mine_owner = g_tile_defs[j * 9 + 2];
                if (mine_owner != 0xFF && REG_PTR(mine_owner)[0x3F] == 0) {
                    ovr11_play_music(0x51, 0);
                    ovr02_show_msg_vga(
                        ovr17_fmt_temp("Mine exhausted at (%d, %d).",
                            (int)ovr24_tile_to_map_x(rd_i16(&g_tile_defs[j * 9 + 4])),
                            (int)rd_i16(&g_tile_defs[j * 9 + 6])));
                    ovr02_wait_ticks((u32)g_msg_delay * 2U + 0x24U);
                }
                ovr22_demolish_obj((int)j, &redraw_mini, mine_owner);
            }
        }
    }

    g_sub_err = 0x42;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    /* Mark tiles that have custom stance records */
    ovr00_fn_0a67(g_map_flags, 0, 0, 0x93, 0x3B, 0xFFF7U);
    for (i = 0; i < g_seg11_count; i++) {
        MAP_FLAGS_AT(rd_i16(&g_seg11_items[i][0]), rd_i16(&g_seg11_items[i][2])) |= 8U;
    }

    if (g_econ_unit_cursor >= g_unit_count) {
        g_econ_unit_cursor = 0;
        for (i = 0; i < (u16)g_temp_alloc_count; i++) {
            reg = REG_PTR(i);
            if (reg[0x3D] != 0) {
                memcpy(reg + 0x8E, reg + 0x94, 6);
            }
        }
    }

    processed = 0;
    p_reg = ovr21_find_player_region();
    if (p_reg == 0xFF || g_has_xp_bldg == 0) {
        xp_bonus = 0;
    } else if (REG_PTR(p_reg)[0x86] < 5) {
        xp_bonus = 40;
    } else {
        xp_bonus = (int)REG_PTR(p_reg)[0x86] * 4 + 20;
    }

    /* Process up to 200 idle units per economy tick (build / train / recruit) */
    for (i = g_econ_unit_cursor; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x18] == 0 && rd_i16(u + 8) == 0 && rd_i16(u + 10) == 0) {
            uid = u[0x0D];
            is_enemy = g_unit_defs[uid].stats[0];
            owner = u[0x1A];
            do_recruit = 0;
            do_train = 0;
            do_build = 0;
            pct_build = 0;
            pct_train = 0;
            pct_recruit = 0;

            if (UDEF_CLS(uid) == -1 || owner == 0xFF) {
                do_recruit = 1;
            } else {
                party = REG_PTR(owner)[0x89];
                if (party < 5) {
                    sy = (int)rd_i16(u + 2);
                    sx = (int)ovr24_tile_to_map_x(rd_i16(u + 0));
                    if ((MAP_FLAGS_AT(sx, sy) & 8U) == 0) {
                        pct_recruit = 0x22;
                        pct_train = 0x21;
                        pct_build = 0x22;
                    } else {
                        ovr14_calc_stance_pcts(ovr14_find_tile_orders((i16)sx, (i16)sy), party,
                                               &pct_build, &pct_train, &pct_recruit);
                    }
                } else {
                    pct_recruit = 0x22;
                    pct_train = 0x21;
                    pct_build = 0x22;
                }
                roll = (u8)ovr17_rand_range(100);
                if (roll < pct_recruit) {
                    do_recruit = 1;
                } else if ((u16)roll < (u16)((u16)pct_train + (u16)pct_recruit)) {
                    do_train = 1;
                } else {
                    do_build = 1;
                }
            }

            if (do_build && !ovr23_advance_build_at(rd_i16(u + 0), rd_i16(u + 2), is_enemy)) {
                if (pct_train == 0 && pct_recruit == 0) {
                    if (ovr17_rand_range(2) == 0) do_recruit = 1;
                    else do_train = 1;
                } else {
                    if ((u8)ovr17_rand_range((u16)((int)pct_train + (int)pct_recruit)) < pct_recruit) {
                        do_recruit = 1;
                    } else {
                        do_train = 1;
                    }
                }
            }

            if (do_recruit && !ovr22_try_recruit((int)i)) {
                do_train = 1;
            }

            if (do_train) {
                if (UDEF_CLS(uid) != -1 && owner != 0xFF) {
                    reg = REG_PTR(owner);
                    if (reg[0x3F] != 0 || u[0x0F] < reg[0x53]) {
                        u32 xp = ovr22_scale_xp(
                            ovr15_apply_prime_req_xp(u, (ovr22_base_train_xp(u) * 3U) >> 1),
                            xp_bonus);
                        wr_u32(u + 0x10, rd_u32(u + 0x10) + xp);
                        ovr41_level_up_unit(u);
                    }
                }
                ovr22_try_equip_weapon((int)i);
                ovr22_try_equip_armor((int)i);
                ovr22_try_equip_shield((int)i);
            }

            if (owner != 0xFF) {
                reg = REG_PTR(owner);
                excess = (int)u[0x0E] - (int)reg[0xA4];
                if (excess > 0) {
                    if (excess > 3) excess = 3;
                    if (excess == 3) {
                        i16 v = rd_i16(reg + 0x92);
                        if (v == 0) excess = 2;
                        else wr_i16(reg + 0x92, (i16)(v - 1));
                    }
                    if (excess == 2) {
                        i16 v = rd_i16(reg + 0x90);
                        if (v == 0) excess = 1;
                        else wr_i16(reg + 0x90, (i16)(v - 1));
                    }
                    if (excess == 1) {
                        i16 v = rd_i16(reg + 0x8E);
                        if (v == 0) excess = 0;
                        else wr_i16(reg + 0x8E, (i16)(v - 1));
                    }
                    u[0x0E] = (u8)(reg[0xA4] + (u8)excess);
                }
            }

            processed++;
            if (processed >= 200) {
                break;
            }
        }
    }

    g_econ_unit_cursor = i;
    g_units_dirty = 1;
    ovr34_clear_command_mode();

    g_sub_err = 0x44;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    if (any_starved != 0) {
        for (j = g_unit_count; j-- > 0; ) {
            u = UNIT_PTR(j);
            if (u[0x0E] == 0) {
                if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                    ovr02_show_msg_modal(
                        ovr17_fmt_temp("Intelligence reports %s unit died of starvation. (%d, %d)",
                            g_unit_defs[u[0x0D]].name,
                            (int)ovr24_tile_to_map_x(rd_i16(u + 0)),
                            (int)rd_i16(u + 2)),
                        g_screen_fb);
                }
                ovr15_remove_unit((i16)j);
            }
        }
    }

    if (redraw_mini != 0) {
        ovr10_redraw_minimap();
    }
}

static u8 ovr22_can_build_tile(int x, int y)
{
    u8 b;
    u16 i;

    if (!ovr22_tile_flat_dry(x, y)) {
        return 0;
    }
    b = g_tile_defs[MAP_OBJ_AT(x, y) * 9];
    if (b != 0 && (BLDG_FLAGS(b) & 0x1000U) == 0) {
        return 0;
    }
    if (x < 4) {
        return 0;
    }
    if (g_bldg_defs[g_tile_defs[MAP_OBJ_AT(x - 1, y) * 9]].tile_class >= 2) return 0;
    if (g_bldg_defs[g_tile_defs[MAP_OBJ_AT(x - 2, y) * 9]].tile_class >= 3) return 0;
    if (g_bldg_defs[g_tile_defs[MAP_OBJ_AT(x - 3, y) * 9]].tile_class >= 4) return 0;

    for (i = 0; i < g_world_flag_91df; i++) {
        if (g_build_queue[i].y == y &&
            x >= g_build_queue[i].x &&
            x < g_build_queue[i].x + (int)g_bldg_defs[g_build_queue[i].bldg_id].tile_class) {
            return 0;
        }
    }
    return 1;
}

static u8 ovr22_tile_owned_safe(int x, int y, u8 reg_idx, u16 mask)
{
    int sx, k;
    u16 m = 0;

    if (g_tile_defs[MAP_OBJ_AT(x, y) * 9 + 2] != reg_idx) {
        return 0;
    }
    sx = (int)ovr24_tile_to_map_x((i16)x);
    for (k = -2; k < 2; k++) {
        m |= MAP_FLAGS_AT(sx + k, y);
    }
    return ((m & mask) == 0) ? 1 : 0;
}

static u16 ovr22_find_monster_upgrade(int x, int y)
{
    u16 obj = MAP_OBJ_AT(x, y);
    u8 b;

    if (obj >= 0xF8U || ovr23_find_build_at((i16)x, (i16)y) != -1) {
        return 0;
    }
    b = g_tile_defs[obj * 9];
    if ((BLDG_FLAGS(b) & 2U) == 0 && (BLDG_FLAGS(b) & 0x20U) == 0) {
        return 0;
    }
    return (u16)b;
}

static u16 ovr22_find_forest_upgrade(int x, int y, u8 reg_idx)
{
    u16 obj;
    u8 b;

    if ((REG_PTR(reg_idx)[0x5D] & 4) != 0) {
        return 0;
    }
    obj = MAP_OBJ_AT(x, y);
    if (obj >= 0xF8U || ovr23_find_build_at((i16)x, (i16)y) != -1) {
        return 0;
    }
    b = g_tile_defs[obj * 9];
    if ((BLDG_FLAGS(b) & 0x20U) == 0) {
        return 0;
    }
    if (g_bldg_defs[b].props[21] == 0) {
        if (REG_PTR(reg_idx)[0x2F] == 5) {
            return (u16)((u16)b + 0x18U);
        }
        return (u16)((u16)b + 6U);
    }
    return (u16)b;
}

static u8 ovr22_tile_flat_safe(int x, int y, u16 mask)
{
    if (!ovr22_tile_flat_dry(x, y)) {
        return 0;
    }
    return ((MAP_FLAGS_AT(x, y) & mask) == 0) ? 1 : 0;
}

static u8 ovr22_dry_line_between(u8 is_monster, int x1, int y1, int x2, int y2)
{
    int sx, sy, step_x, step_y;
    u8 toggle = 0;

    if (is_monster != 0) {
        return 1;
    }
    sx = (int)ovr07_sign((i16)(x2 - x1));
    sy = (int)ovr07_sign((i16)(y2 - y1));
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

static u8 ovr22_find_active_build(int *px, int *py, u8 reg_idx, u16 mask)
{
    u16 i, m;
    int sx, sy, k;

    for (i = 0; i < g_world_flag_91df; i++) {
        if (g_build_queue[i].region_idx == reg_idx) {
            sx = (int)ovr24_tile_to_map_x(g_build_queue[i].x);
            sy = (int)g_build_queue[i].y;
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

static u8 ovr22_pick_expand_tile(int *px, int *py, u8 reg_idx, u8 mode, u8 low_gold)
{
    int ox = *px;
    int oy = *py;
    u8 is_monster = REG_PTR(reg_idx)[0x3F];
    u16 side_mask = (u16)(0x1000U << is_monster);
    int r, d;
    i8 sx, sy;

    if (ovr22_tile_owned_safe(ox, oy, reg_idx, side_mask)) {
        return 0;
    }
    if (ovr22_find_active_build(px, py, reg_idx, side_mask)) {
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
                        if (ovr22_tile_owned_safe(*px, *py, reg_idx, side_mask)) return 0;
                        if (is_monster != 0 && ovr22_find_monster_upgrade(*px, *py) != 0) return 1;
                        if (mode == 3 &&
                            ovr22_tile_flat_safe(*px, *py, side_mask) &&
                            ovr22_dry_line_between(is_monster, ox, oy, *px, *py)) return 0;
                        if ((mode & 1) == 0 && low_gold == 0 &&
                            ovr22_can_build_tile(*px, *py) &&
                            ovr22_dry_line_between(is_monster, ox, oy, *px, *py)) return 1;
                        if ((mode & 2) == 0 &&
                            ovr22_find_forest_upgrade(*px, *py, reg_idx) != 0 &&
                            ovr22_dry_line_between(is_monster, ox, oy, *px, *py)) return 1;
                    }

                    *px = ox + (int)sx * r;
                    if (sx < 0) (*px)--;
                    *py = oy + (int)sy * d;
                    if (*px > 3 && *px < 0x90 && *py != 0 && *py < 0x3B) {
                        if (ovr22_tile_owned_safe(*px, *py, reg_idx, side_mask)) return 0;
                        if (is_monster != 0 && ovr22_find_monster_upgrade(*px, *py) != 0) return 1;
                        if ((mode & 3) == 3 &&
                            ovr22_tile_flat_safe(*px, *py, side_mask) &&
                            ovr22_dry_line_between(is_monster, ox, oy, *px, *py)) return 0;
                        if ((mode & 1) == 0 && low_gold == 0 &&
                            ovr22_can_build_tile(*px, *py) &&
                            ovr22_dry_line_between(is_monster, ox, oy, *px, *py)) return 1;
                        if ((mode & 2) == 0 &&
                            ovr22_find_forest_upgrade(*px, *py, reg_idx) != 0 &&
                            ovr22_dry_line_between(is_monster, ox, oy, *px, *py)) return 1;
                    }
                }
            }
        }
    }

    if ((mode & 1) == 0) {
        REG_PTR(reg_idx)[0x5D] |= 2;
    }
    *px = ox;
    *py = oy;
    return 0;
}

static u16 ovr22_pick_ai_bldg(u8 reg_idx, int x, int y)
{
    u8 *reg = REG_PTR(reg_idx);
    u16 b;

    if ((reg[0x5D] & 2) != 0 && (reg[0x5D] & 4) != 0) {
        return 0;
    }

    if (reg[0x3F] == 0) {
        b = ovr22_find_forest_upgrade(x, y, reg_idx);
        if ((BLDG_FLAGS(b) & 0x20U) != 0) {
            return b;
        }
        if ((reg[0x5D] & 2) != 0) {
            return 0;
        }
        if (rd_i32(reg + 0x56) == 0) {
            return 0;
        }
        if (rd_u16(reg + 0x4F) < (u16)((rd_u16(reg + 0x4D) * 3U) >> 2)) {
            return 0;
        }
        b = (u16)ovr35_group_rand_bldg(ovr35_region_class(reg_idx));
        if (rd_i32(reg + 0x56) < (i32)BLDG_COST(b)) {
            return 0;
        }
        return b;
    }

    b = ovr22_find_monster_upgrade(x, y);
    if ((BLDG_FLAGS(b) & 2U) != 0) {
        if (ovr17_rand_range(0x14) == 0) return 0x72;
        if (ovr17_rand_range(4) == 0) return 0x71;
        return 0x70;
    }
    if (ovr17_rand_range(2) == 0 && (BLDG_FLAGS(b) & 0x20U) != 0) {
        if (g_bldg_defs[b].props[21] == 0) {
            b = (u16)(b + 6U);
        }
        return b;
    }
    if (ovr17_rand_range(8) == 0 ||
        (ovr17_rand_range(3) == 0 && rd_u16(reg + 0x4F) < rd_u16(reg + 0x4D))) {
        return (u16)(ovr17_rand_range(3) + 1U);
    }
    if (ovr17_rand_range(0x0C) == 0) {
        b = (u16)(ovr17_rand_range(3) + 0x2BU);
        if (rd_i32(reg + 0x56) >= (i32)BLDG_COST(b)) {
            return b;
        }
    }
    if (ovr17_rand_range(0x0C) == 0) {
        b = (u16)(ovr17_rand_range(3) + 0xECU);
        if (rd_i32(reg + 0x56) >= (i32)BLDG_COST(b)) {
            return b;
        }
    }
    {
        u8 base = g_unit_defs[reg[0x3E]].extra[0x22];
        b = (u16)((u16)base + ovr17_rand_range(3));
        if (rd_i32(reg + 0x56) < (i32)BLDG_COST(b)) {
            return (u16)base;
        }
        return b;
    }
}

void ovr22_expand_border(u8 reg_idx, u8 *flag_ptr)
{
    u8 *reg = REG_PTR(reg_idx);
    u8 out_idx = (u8)g_world_state_92c6;
    u8 pick, seen, mode, low_gold, res;
    int tx, ty;
    u16 b;

    if (reg[0xA8] != 0 &&
        ovr17_rand_range(100) < ((u16)reg[0xA8] * 100U) / ((u16)reg[0xA8] + 1U)) {
        pick = (u8)ovr17_rand_range(reg[0xA8]);
        seen = 0;
        for (out_idx = 0; out_idx < (u8)g_world_state_92c6; out_idx++) {
            u16 obj = g_world_arr_92bc[out_idx];
            if (g_bldg_defs[g_tile_defs[obj * 9]].props[23] == 0x12 &&
                g_tile_defs[obj * 9 + 2] == reg_idx) {
                if (seen == pick) break;
                seen++;
            }
        }
    }

    if (out_idx < (u8)g_world_state_92c6) {
        u16 obj = g_world_arr_92bc[out_idx];
        tx = (int)rd_i16(&g_tile_defs[obj * 9 + 4]);
        ty = (int)rd_i16(&g_tile_defs[obj * 9 + 6]);
    } else {
        tx = (int)rd_i16(reg + 0x39);
        ty = (int)rd_i16(reg + 0x3B);
    }

    low_gold = (rd_i32(reg + 0x56) < 10) ? 1 : 0;
    mode = ((UDEF_W3C(reg[0x3E]) & 0x0080U) != 0) ? 3 : 0;
    if ((reg[0x5D] & 2) != 0) mode |= 1;
    if ((reg[0x5D] & 4) != 0) mode |= 2;

    res = ovr22_pick_expand_tile(&tx, &ty, reg_idx, mode, low_gold);
    if (res != 0) {
        if (res != 1) {
            return;
        }
        b = ovr22_pick_ai_bldg(reg_idx, tx, ty);
        if (b == 0) {
            tx = (int)rd_i16(reg + 0x39);
            ty = (int)rd_i16(reg + 0x3B);
        } else {
            if ((BLDG_FLAGS(b) & 0x60U) == 0) {
                if (rd_i32(reg + 0x56) < (i32)BLDG_COST(b)) {
                    wr_i32(reg + 0x56, 0);
                } else {
                    wr_i32(reg + 0x56, rd_i32(reg + 0x56) - (i32)BLDG_COST(b));
                }
            }
            ovr23_queue_build((u8)b, (i16)tx, (i16)ty, flag_ptr, reg_idx);
        }
    }

    if (reg[0x3F] == 0) {
        if (rd_u16(reg + 0x5B) < rd_u16(reg + 0x4D)) {
            ovr18_spawn_wave_unit(reg_idx, (i16)tx, (i16)ty, 1);
        } else {
            ovr18_spawn_wave_unit(reg_idx, (i16)tx, (i16)ty, 0);
        }
    } else {
        ovr18_spawn_wave_unit(reg_idx, 0, 0, 0);
    }
}

void ovr22_season_tick(void)
{
    u8 redraw_mini = 0;
    int i;
    u8 *reg;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] != 0 &&
            (u8)ovr17_rand_range(g_unit_defs[reg[0x3E]].tail) < reg[0x2E] &&
            (reg[0x3F] != 0 || rd_u16(reg + 0x5B) >= rd_u16(reg + 0x4D))) {
            if (g_unit_count < 540U) {
                ovr22_expand_border((u8)i, &redraw_mini);
            } else if (reg[0x3F] == 0) {
                if (rd_u16(reg + 0x45) < 35U) {
                    ovr22_expand_border((u8)i, &redraw_mini);
                } else if (rd_u16(reg + 0x45) < 75U) {
                    if (ovr17_rand_range(8) == 0) {
                        ovr22_expand_border((u8)i, &redraw_mini);
                    }
                } else if (ovr17_rand_range(16) == 0) {
                    ovr22_expand_border((u8)i, &redraw_mini);
                }
            } else if (rd_i16(reg + 0x47) == 0) {
                ovr22_expand_border((u8)i, &redraw_mini);
            } else if (rd_u16(reg + 0x45) < 25U) {
                ovr22_expand_border((u8)i, &redraw_mini);
            } else if (rd_u16(reg + 0x45) < 50U) {
                if (ovr17_rand_range(8) == 0) {
                    ovr22_expand_border((u8)i, &redraw_mini);
                }
            } else if (ovr17_rand_range(16) == 0) {
                ovr22_expand_border((u8)i, &redraw_mini);
            }
        }
    }

    if (redraw_mini == 0) {
        ovr10_refresh_2d_views();
    } else {
        ovr10_redraw_minimap();
    }
}

u8 ovr22_reveal_tile(u8 x, u8 y)
{
    int dy;

    if (g_map_overlay_mode == 0) {
        if ((int)y < g_map_seed_x - 4 || (int)y > g_map_seed_x) {
            return 0;
        }
    } else {
        if ((int)y < g_map_seed_x - 2 || (int)y > g_map_seed_x) {
            return 0;
        }
    }
    dy = g_map_seed_x - (int)y;
    if ((int)x < g_map_seed_y + g_proj_min_col[dy] ||
        (int)x > g_map_seed_y + g_proj_max_col[dy]) {
        return 0;
    }
    return 1;
}

static u8 ovr22_tile_in_close_view(u8 x, u8 y)
{
    int dy;

    if (g_map_overlay_mode == 0) {
        if ((int)y < g_map_seed_x - 2 || (int)y > g_map_seed_x) {
            return 0;
        }
    } else {
        if ((int)y < g_map_seed_x - 1 || (int)y > g_map_seed_x) {
            return 0;
        }
    }
    dy = g_map_seed_x - (int)y;
    if ((int)x < g_map_seed_y + g_proj_min_col[dy] ||
        (int)x > g_map_seed_y + g_proj_max_col[dy]) {
        return 0;
    }
    return 1;
}
