/*
 * OVR_22: Region economy, food/income formulas, training, AI expansion & visibility
 * Original overlay: OVR_22 (20,957 bytes, 30 functions, 2 CS switches)
 */
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define UNIT_PTR(i)    ((byte far *)g_units + (word)(i) * 0x37U)
#define REG_PTR(r)     ((byte far *)g_temp_allocs[r])
#define COMMON_FUND    (*(long far *)&g_state_8991)

#define MAP_FLAGS_AT(x, y) (g_map_flags[(y) * 148 + (x)])
#define MAP_ELEV_AT(x, y)  (g_map_elev[(y) * 148 + (x)])
#define MAP_OBJ_AT(x, y)   (g_map_objs[(x) * 60 + (y)])
#define BLDG_FLAGS(b)      (*(word far *)(g_bldg_defs[b].props + 5))
#define BLDG_INCOME(b)     (*(int far *)(g_bldg_defs[b].props + 7))
#define BLDG_COST(b)       (*(word far *)(g_bldg_defs[b].props + 9))
#define BLDG_CAP(b)        (*(word far *)(g_bldg_defs[b].props + 14))
#define UDEF_W3C(uid)      (*(word far *)(g_unit_defs[uid].extra + 0x10))
#define UDEF_W40(uid)      (*(word far *)(g_unit_defs[uid].extra + 0x14))
#define UDEF_CLS(uid)      ((signed char)g_unit_defs[uid].extra[0x1a])

static byte  far ovr22_tile_flat_dry(int x, int y);
static word  far ovr22_halve_for_dwarf(byte reg_idx, word val);
static int   far ovr22_scale_farm(byte reg_idx, int val);
static byte  far ovr22_calc_unit_cap(byte reg_idx);
static byte  far ovr22_try_recruit(int unit_idx);
static void  far ovr22_demolish_obj(int obj_idx, byte far *dirty_out, byte reg_idx);
static dword far ovr22_base_train_xp(byte far *u);
static void  far ovr22_try_equip_weapon(int unit_idx);
static void  far ovr22_try_equip_armor(int unit_idx);
static void  far ovr22_try_equip_shield(int unit_idx);
static dword far ovr22_scale_xp(dword xp, int bonus_pct);
static byte  far ovr22_can_build_tile(int x, int y);
static byte  far ovr22_tile_owned_safe(int x, int y, byte reg_idx, word mask);
static word  far ovr22_find_monster_upgrade(int x, int y);
static word  far ovr22_find_forest_upgrade(int x, int y, byte reg_idx);
static word  far ovr22_find_forest_tile(int x, int y);
static byte  far ovr22_tile_flat_safe(int x, int y, word mask);
static byte  far ovr22_dry_line_between(byte is_monster, int x1, int y1, int x2, int y2);
static byte  far ovr22_find_active_build(int far *px, int far *py, byte reg_idx, word mask);
static byte  far ovr22_pick_expand_tile(int far *px, int far *py, byte reg_idx, byte mode, byte low_gold);
static word  far ovr22_pick_ai_bldg(byte reg_idx, int x, int y);
static byte  far ovr22_tile_in_close_view(byte x, byte y);

/*
 * ovr22_tile_flat_dry @ 4edf:0000 (thunk 07)
 */
static byte far ovr22_tile_flat_dry(int x, int y)
{
    int e0, e1, mn, mx;

    if (x < 0 || y < 0 || x + 1 > 0x93 || y + 1 > 0x3b) {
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

/*
 * ovr22_get_region_class_name @ 4edf:0119 (thunk 06)
 */
char far * far ovr22_get_region_class_name(byte reg_idx)
{
    byte cls = REG_PTR(reg_idx)[0x2f];
    if (cls < 7) {
        return g_class_singular[cls];
    }
    return "monster";
}

/*
 * ovr22_halve_for_dwarf @ 4edf:015c (thunk 08)
 */
static word far ovr22_halve_for_dwarf(byte reg_idx, word val)
{
    if (REG_PTR(reg_idx)[0x2f] == 4) {
        val >>= 1;
    }
    return val;
}

/*
 * ovr22_scale_farm @ 4edf:018f (thunk 09)
 */
static int far ovr22_scale_farm(byte reg_idx, int val)
{
    word bonus = *(word far *)(REG_PTR(reg_idx) + 0x87);

    if (bonus >= 10U) {
        val <<= 1;
    } else if (bonus != 0) {
        val = (int)(((word)val * (bonus + 10U)) / 10U);
    }
    if (REG_PTR(reg_idx)[0x2f] == 6) {
        val = (int)(((word)val * 150U) / 100U);
    }
    return val;
}

/*
 * ovr22_calc_bldg_food @ 4edf:0234 (thunk 11)
 */
int far ovr22_calc_bldg_food(byte bldg_id, byte reg_idx, int x, int y)
{
    word val;

    if (g_bldg_defs[bldg_id].props[23] == 0x16) {
        return 0;
    }
    if (g_bldg_defs[bldg_id].props[12] == 0) {
        return 0;
    }

    if ((BLDG_FLAGS(bldg_id) & 0x20U) != 0) {
        val = ovr22_halve_for_dwarf(reg_idx, (word)g_bldg_defs[bldg_id].props[12]);
    } else if ((BLDG_FLAGS(bldg_id) & 0x80U) != 0) {
        val = (word)ovr22_scale_farm(reg_idx, (int)g_bldg_defs[bldg_id].props[12]);
    } else {
        val = (word)g_bldg_defs[bldg_id].props[12];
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
            val += (val >> 2);
        }
        return (int)val;
    }

    if ((BLDG_FLAGS(bldg_id) & 0x80U) != 0) {
        switch (ovr10_tile_slope_class(x, y)) {
        case 1:
            val <<= 1;
            break;
        case 2:
            val = (word)((val * 3U) >> 1);
            break;
        case 3:
            val = (word)((val * 3U) >> 2);
            break;
        case 4:
            val = (word)((val * 3U) >> 3);
            break;
        }
    }

    if (g_cur_season == 1) {
        val += (val >> 2);
    } else if (g_cur_season == 2) {
        val >>= 2;
    }
    return (int)val;
}

/*
 * ovr22_calc_bldg_income @ 4edf:0411 (thunk 12)
 */
int far ovr22_calc_bldg_income(byte bldg_id, byte reg_idx, int x, int y)
{
    int val;
    (void)x;
    (void)y;

    val = BLDG_INCOME(bldg_id);
    if (val == 0) {
        return 0;
    }
    if (g_bldg_defs[bldg_id].props[23] == 0x19) {
        if (g_cur_season == 0) {
            if (g_world_state_92c8 < 15U) {
                val = (int)((word)val >> 2);
            } else {
                val = (int)((word)val >> 1);
            }
        } else if (g_cur_season == 2) {
            val = (int)((word)val + ((word)val >> 2));
        }
        return val;
    }
    if ((BLDG_FLAGS(bldg_id) & 0x20U) != 0) {
        return (int)ovr22_halve_for_dwarf(reg_idx, (word)val);
    }
    if ((BLDG_FLAGS(bldg_id) & 0x80U) != 0) {
        val = ovr22_scale_farm(reg_idx, val);
        if (g_cur_season == 1) {
            val += (val >> 2);
        } else if (g_cur_season == 2) {
            val >>= 2;
        }
        return val;
    }
    return val;
}

/*
 * ovr22_init_region_ai @ 4edf:056e (thunk 03)
 * Recomputes all regional economic, storage, training, equipment, and morale totals.
 */
void far ovr22_init_region_ai(byte reg_idx)
{
    byte far *reg;
    word pop = 0;
    word food_prod = 10;
    int  income = 0;
    word housing = 0;
    word max_train = 0;
    word weap_prod[3];
    word arm_prod[3];
    word cap_bonus[3];
    word zero_82 = 0;
    dword vault_cap;
    dword granary_cap = 0;
    word farm_bonus = 0;
    word train_bldgs[4];
    word i, obj;
    word side_mask, mask_here, mask_south;
    byte uid, is_mage, is_f_or_e, bldg_id, k, thieves;
    int sx, sy, tier, steal_pct;

    if (reg_idx == 0xff) {
        return;
    }
    reg = REG_PTR(reg_idx);

    memset(weap_prod, 0, sizeof(weap_prod));
    memset(arm_prod, 0, sizeof(arm_prod));
    memset(reg + 0x9a, 0, 3);
    memset(cap_bonus, 0, sizeof(cap_bonus));

    if (g_difficulty == 1) {
        vault_cap = 4000UL;
    } else if (g_difficulty == 2) {
        vault_cap = 3000UL;
    } else {
        vault_cap = 2000UL;
    }
    memset(train_bldgs, 0, sizeof(train_bldgs));

    for (i = 0xf8; i < g_tile_def_count; i++) {
        g_tile_defs[i * 9 + 3] &= 0xfd;
    }

    side_mask = (word)(0x1000U << reg[0x3f]);
    reg[0xad] = 0;
    memset(reg + 0xaa, 0, 3);
    if (reg[0x3f] != 0) {
        reg[0x5d] &= 0xf9;
    } else {
        reg[0x5d] |= 4;
    }
    reg[0x5d] &= 0xf7;
    *(word far *)(reg + 0xa0) = 0;
    reg[0xa6] = 0;
    reg[0xa5] = 0;
    reg[0xa9] = 0;

    uid = reg[0x3e];
    is_mage = (UDEF_CLS(uid) == 1) ? 1 : 0;
    is_f_or_e = (UDEF_CLS(uid) == 0 || UDEF_CLS(uid) == 5) ? 1 : 0;
    reg[0xa8] = 0;
    g_has_xp_bldg = 0;

    for (obj = 0xf8; obj < g_tile_def_count; obj++) {
        if (g_tile_defs[obj * 9 + 2] != reg_idx) {
            continue;
        }
        bldg_id = g_tile_defs[obj * 9];
        sx = ovr24_tile_to_map_x(*(int far *)&g_tile_defs[obj * 9 + 4]);
        sy = *(int far *)&g_tile_defs[obj * 9 + 6];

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
            reg[0xad]++;
            break;
        case 0x0e:
            cap_bonus[g_bldg_defs[bldg_id].props[21] - 1] += 5;
            break;
        case 0x0f:
            reg[0x99 + g_bldg_defs[bldg_id].props[21]] += 3;
            break;
        case 0x11:
            reg[0xa6]++;
            reg[0x5d] |= 8;
            break;
        case 0x12:
            reg[0xa8]++;
            break;
        case 0x14:
            reg[0x5d] &= 0xfb;
            break;
        case 0x15:
            reg[0xa5]++;
            break;
        case 0x16:
            *(word far *)(reg + 0xa0) += (word)g_bldg_defs[bldg_id].props[12];
            break;
        case 0x17:
            if (reg[0x3f] == 0) {
                g_has_xp_bldg = 1;
            }
            break;
        case 0x1a:
            reg[0xa9 + g_bldg_defs[bldg_id].props[21]]++;
            break;
        case 0x1c:
            reg[0xa9] = (byte)(reg[0xa9] + g_bldg_defs[bldg_id].props[21] * 3);
            if (reg[0xa9] > 100) {
                reg[0xa9] = 100;
            }
            break;
        }

        if (g_bldg_defs[bldg_id].props[23] == 0x13) {
            vault_cap += (dword)BLDG_CAP(bldg_id);
        } else {
            granary_cap += (dword)BLDG_CAP(bldg_id);
        }

        if (g_bldg_defs[bldg_id].props[23] == 0x1d) {
            if (!is_mage) {
                arm_prod[g_bldg_defs[bldg_id].props[21] - 1] += (word)g_bldg_defs[bldg_id].props[13];
            }
        } else if (g_bldg_defs[bldg_id].props[23] == 0x10) {
            if (is_mage) {
                arm_prod[g_bldg_defs[bldg_id].props[21] - 1] += (word)g_bldg_defs[bldg_id].props[13];
            }
        } else if (g_bldg_defs[bldg_id].props[13] != 0) {
            if (g_bldg_defs[bldg_id].props[23] == 0x0d) {
                if (is_f_or_e) {
                    weap_prod[g_bldg_defs[bldg_id].props[21] - 1] += (word)g_bldg_defs[bldg_id].props[13];
                }
            } else {
                weap_prod[g_bldg_defs[bldg_id].props[21] - 1] += (word)g_bldg_defs[bldg_id].props[13];
            }
        }

        housing += (word)g_bldg_defs[bldg_id].props[11];
        if (obj >= 0xf8U) {
            food_prod += (word)ovr22_calc_bldg_food(bldg_id, reg_idx,
                                                    *(int far *)&g_tile_defs[obj * 9 + 4],
                                                    *(int far *)&g_tile_defs[obj * 9 + 6]);
            income += ovr22_calc_bldg_income(bldg_id, reg_idx,
                                             *(int far *)&g_tile_defs[obj * 9 + 4],
                                             *(int far *)&g_tile_defs[obj * 9 + 6]);
        }

        if ((BLDG_FLAGS(bldg_id) & 1U) != 0 &&
            (reg[0x2f] == 0xff || ((word)g_bldg_defs[bldg_id].props[3] & (1U << reg[0x2f])) != 0) &&
            g_bldg_defs[bldg_id].props[21] <= 3) {
            train_bldgs[g_bldg_defs[bldg_id].props[21]]++;
        }

        if ((BLDG_FLAGS(bldg_id) & 0x0200U) != 0) {
            farm_bonus += (word)g_bldg_defs[bldg_id].props[21];
        }
    }

    for (i = 0; i < g_unit_count; i++) {
        if (UNIT_PTR(i)[0x1a] == reg_idx) {
            pop += (word)UNIT_PTR(i)[0x0e];
        }
    }

    thieves = reg[0xad];
    for (tier = 2; tier >= 0; tier--) {
        if (reg[0xaa + tier] > thieves) {
            reg[0xaa + tier] = thieves;
            thieves = 0;
        } else {
            thieves -= reg[0xaa + tier];
        }
    }
    steal_pct = 0;
    for (tier = 0; tier < 3; tier++) {
        steal_pct += (int)reg[0xaa + tier] * (tier + 1) * 3;
    }
    reg[0xaa] = (steal_pct >= 50) ? 50 : (byte)steal_pct;

    *(word far *)(reg + 0x94) = cap_bonus[0];
    *(word far *)(reg + 0x96) = cap_bonus[1];
    *(word far *)(reg + 0x98) = cap_bonus[2];

    max_train = (train_bldgs[1] > 5U) ? 5U : train_bldgs[1];
    if (max_train + train_bldgs[2] > 10U) {
        max_train = 10U;
    } else {
        max_train += train_bldgs[2];
    }
    max_train += train_bldgs[3];

    if (train_bldgs[3] > 0) {
        reg[0x53] = 0xff;
    } else if (train_bldgs[2] > 0) {
        reg[0x53] = 12;
    } else if (train_bldgs[1] > 0) {
        reg[0x53] = 8;
    } else {
        reg[0x53] = 4;
    }

    *(word far *)(reg + 0x82) = zero_82;
    if ((long)granary_cap > 0xffffL) {
        *(dword far *)(reg + 0x7e) = 0xffffUL;
    } else {
        *(dword far *)(reg + 0x7e) = granary_cap;
    }

    *(word far *)(reg + 0x5b) = housing;
    *(word far *)(reg + 0x4d) = pop;
    *(word far *)(reg + 0x4f) = food_prod;
    *(int far *)(reg + 0x54) = income;
    *(dword far *)(reg + 0x8a) = vault_cap;
    *(word far *)(reg + 0x64) = weap_prod[0];
    *(word far *)(reg + 0x66) = weap_prod[1];
    *(word far *)(reg + 0x68) = weap_prod[2];
    *(word far *)(reg + 0x70) = arm_prod[0];
    *(word far *)(reg + 0x72) = arm_prod[1];
    *(word far *)(reg + 0x74) = arm_prod[2];
    *(word far *)(reg + 0x87) = farm_bonus;
    reg[0x52] = (max_train <= 0xffU) ? (byte)max_train : 0xff;

    reg[0x84] = ovr36_calc_region_morale(reg_idx);
    ovr22_calc_unit_cap(reg_idx);
}

/*
 * ovr22_calc_unit_cap @ 4edf:1470 (thunk 13)
 */
static byte far ovr22_calc_unit_cap(byte reg_idx)
{
    byte far *reg = REG_PTR(reg_idx);
    byte cap;

    if (reg[0x3f] == 0) {
        byte base = (byte)(*(word far *)(reg + 0x45) / 10U);
        cap = (byte)(base + 2);
        if (*(word far *)(reg + 0x4f) >= (word)((*(word far *)(reg + 0x4d) * 3U) >> 1)) {
            cap = (byte)(base + 4);
        }
    } else {
        cap = (byte)(g_world_state_91e6 / 2U + 1U);
    }
    if (cap > 10) {
        cap = 10;
    }
    reg[0xa4] = cap;
    return cap;
}

/*
 * ovr22_try_recruit @ 4edf:1532 (thunk 14)
 */
static byte far ovr22_try_recruit(int unit_idx)
{
    byte far *u = UNIT_PTR(unit_idx);
    byte reg_idx = u[0x1a];
    byte far *reg;
    byte tier;

    if (reg_idx == 0xff) {
        return 0;
    }
    if ((UDEF_W40(u[0x0d]) & 0x0800U) != 0) {
        return 0;
    }
    reg = REG_PTR(reg_idx);
    if (reg[0x3f] == 0 && *(word far *)(reg + 0x5b) < *(word far *)(reg + 0x4d)) {
        return 0;
    }
    tier = 3;
    while (tier != 0 && *(int far *)(reg + (word)tier * 2U + 0x8c) == 0) {
        tier--;
    }
    if (u[0x0e] < (byte)(reg[0xa4] + tier)) {
        u[0x0e]++;
        return 1;
    }
    return 0;
}

/*
 * ovr22_demolish_obj @ 4edf:1674 (thunk 15)
 */
static void far ovr22_demolish_obj(int obj_idx, byte far *dirty_out, byte reg_idx)
{
    word i;
    int ox = *(int far *)&g_tile_defs[obj_idx * 9 + 4];
    int oy = *(int far *)&g_tile_defs[obj_idx * 9 + 6];
    byte bldg_id;

    for (i = 0; i < g_world_flag_91df; i++) {
        if (g_build_queue[i].x == ox && g_build_queue[i].y == oy) {
            return;
        }
    }
    bldg_id = g_tile_defs[obj_idx * 9];
    if ((BLDG_FLAGS(bldg_id) & 4U) != 0) {
        return;
    }
    if (ovr22_reveal_tile((byte)ox, (byte)oy)) {
        *dirty_out = 1;
    }
    ovr23_queue_build(0, ox, oy, dirty_out, reg_idx);
    if (g_bldg_defs[bldg_id].tile_class > 1) {
        ovr23_queue_build(0, ox + 1, oy, dirty_out, reg_idx);
        if (g_bldg_defs[bldg_id].tile_class > 3) {
            ovr23_queue_build(0, ox + 2, oy, dirty_out, reg_idx);
            ovr23_queue_build(0, ox + 3, oy, dirty_out, reg_idx);
        }
    }
}

/*
 * ovr22_base_train_xp @ 4edf:18b6 (thunk 16)
 */
static dword far ovr22_base_train_xp(byte far *u)
{
    byte far *reg = REG_PTR(u[0x1a]);
    word lvl = (word)reg[0x52] + 1U;
    byte cls;

    if ((word)u[0x0f] < lvl) {
        lvl = (word)u[0x0f];
    }
    if (lvl > 0x24U) {
        lvl = 0x24U;
    }
    cls = reg[0x2f];
    if (cls == 0xff) {
        cls = 0;
    }
    while (g_xp_tables[cls][lvl] == 0 && lvl != 0) {
        lvl--;
    }
    return g_xp_tables[cls][lvl] / 30UL;
}

/*
 * ovr22_wrap_mod6 @ 4edf:197d (thunk 04)
 */
signed char far ovr22_wrap_mod6(signed char val)
{
    if (val < 0) {
        val += 6;
    }
    return val;
}

/*
 * ovr22_try_equip_weapon @ 4edf:1991 (thunk 17)
 */
static void far ovr22_try_equip_weapon(int unit_idx)
{
    byte far *u = UNIT_PTR(unit_idx);
    byte reg_idx = u[0x1a];
    byte far *reg;
    signed char cur, tier;

    if (reg_idx == 0xff) {
        return;
    }
    cur = ovr12_get_unit_weapon_bonus(u);
    reg = REG_PTR(reg_idx);
    for (tier = 0; tier < 3; tier++) {
        if (*(int far *)(reg + (int)tier * 2 + 0x6a) != 0 && cur < tier) {
            (*(int far *)(reg + (int)tier * 2 + 0x6a))--;
            u[0x36] = (byte)(u[0x36] - (u[0x36] % 6) + (byte)ovr22_wrap_mod6(tier));
            return;
        }
    }
}

/*
 * ovr22_try_equip_armor @ 4edf:1ac1 (thunk 18)
 */
static void far ovr22_try_equip_armor(int unit_idx)
{
    byte far *u = UNIT_PTR(unit_idx);
    byte reg_idx = u[0x1a];
    byte far *reg;
    signed char cur, tier, best;
    byte uid;

    if (reg_idx == 0xff) {
        return;
    }
    cur = ovr12_get_ac_bonus(u);
    reg = REG_PTR(reg_idx);
    for (tier = 0; tier < 4; tier++) {
        if (*(int far *)(reg + (int)tier * 2 + 0x76) != 0 && (int)cur < (int)tier + 1) {
            best = tier;
            (*(int far *)(reg + (int)tier * 2 + 0x76))--;
            u[0x36] = (byte)(u[0x36] - ((u[0x36] / 6) % 6) * 6);
            uid = u[0x0d];
            if (UDEF_CLS(uid) == 3 && tier > 1) {
                best = 1;
            }
            if (UDEF_CLS(uid) == 1 && best > 2) {
                best = 2;
            }
            u[0x36] = (byte)(u[0x36] + (byte)ovr22_wrap_mod6((signed char)(best + 1)) * 6);
            return;
        }
    }
}

/*
 * ovr22_try_equip_shield @ 4edf:1ca4 (thunk 19)
 */
static void far ovr22_try_equip_shield(int unit_idx)
{
    byte far *u = UNIT_PTR(unit_idx);
    byte reg_idx = u[0x1a];
    byte far *reg;

    if (reg_idx != 0xff && (*(word far *)(u + 0x14) & 2U) == 0) {
        reg = REG_PTR(reg_idx);
        if (reg[0xa7] != 0) {
            reg[0xa7]--;
            *(word far *)(u + 0x14) |= 2U;
        }
    }
}

/*
 * ovr22_scale_xp @ 4edf:1d4a (thunk 20)
 */
static dword far ovr22_scale_xp(dword xp, int bonus_pct)
{
    if (bonus_pct != 0) {
        xp = (xp * (dword)(bonus_pct + 100)) / 100UL;
    }
    return xp;
}

/*
 * ovr22_economy_tick @ 4edf:1d7d (thunk 02)
 */
void far ovr22_economy_tick(void)
{
    byte any_starved = 0;
    byte redraw_mini = 0;
    word i, j, deficit, draw_amt, trade_amt, tax;
    byte bldg_id, owner, is_enemy, p_reg, uid, party;
    byte pct_build, pct_train, pct_recruit, roll;
    byte do_recruit, do_train, do_build, starving;
    int xp_bonus, processed, sx, sy, excess, max_roll;
    long steal;
    byte far *reg;
    byte far *other;
    byte far *u;

    if (g_suppress_msgs != 0) {
        return;
    }

    for (i = 0xf8; i < g_tile_def_count; i++) {
        g_tile_defs[i * 9 + 3] &= 0xfc;
    }

    for (i = 0; i < (word)g_temp_alloc_count; i++) {
        if (REG_PTR(i)[0x3d] != 0) {
            ovr22_init_region_ai((byte)i);
        }
    }

    g_sub_err = 0x3e;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }

    /* Unoccupied building decay */
    for (j = 0xf8; j < g_tile_def_count; j++) {
        if ((g_tile_defs[j * 9 + 3] & 3) == 0) {
            owner = g_tile_defs[j * 9 + 2];
            max_roll = (owner == 0xff || REG_PTR(owner)[0x3f] == 0) ? 150 : 1500;
            if (g_tile_defs[j * 9 + 1] != 0) {
                if ((int)ovr17_rand_range(max_roll) <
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
        printf("%d \r", g_sub_err);
    }

    /* Per-region treasury, food, housing, equipment production & theft */
    for (i = 0; i < (word)g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3d] == 0) {
            continue;
        }
        *(word far *)(reg + 0xa2) = 0;
        is_enemy = reg[0x3f];
        starving = (is_enemy == 0 &&
                    *(word far *)(reg + 0x4f) < (*(word far *)(reg + 0x4d) >> 1)) ? 1 : 0;

        if (*(long far *)(reg + 0x56) + (long)(*(int far *)(reg + 0x54)) < 0L) {
            for (j = 0xf8; j < g_tile_def_count; j++) {
                bldg_id = g_tile_defs[j * 9];
                if (g_tile_defs[j * 9 + 2] == (byte)i && BLDG_INCOME(bldg_id) < 0) {
                    if (*(long far *)(reg + 0x56) + (long)BLDG_INCOME(bldg_id) < 0L) {
                        if (is_enemy == 0 && g_tile_defs[j * 9 + 1] != 0) {
                            if ((byte)ovr17_rand_range(100) >= g_bldg_defs[bldg_id].props[20]) {
                                if (g_tile_defs[j * 9 + 1] != 0) {
                                    g_tile_defs[j * 9 + 1]--;
                                }
                                if ((BLDG_FLAGS(bldg_id) & 4U) == 0 &&
                                    (g_tile_defs[j * 9 + 1] == 0 || (BLDG_FLAGS(bldg_id) & 0x0200U) != 0)) {
                                    ovr22_demolish_obj((int)j, &redraw_mini, (byte)i);
                                } else if ((g_bldg_sprites_b[bldg_id][1] != NULL ||
                                            g_bldg_defs[bldg_id].props[2] == 0x10) &&
                                           ovr22_tile_in_close_view(g_tile_defs[j * 9 + 4], g_tile_defs[j * 9 + 6])) {
                                    redraw_mini = 1;
                                }
                            }
                        }
                    } else {
                        *(long far *)(reg + 0x56) += (long)BLDG_INCOME(bldg_id);
                    }
                }
            }
            *(long far *)(reg + 0x56) = 0L;
        } else {
            if (is_enemy == 0 && *(int far *)(reg + 0x54) > 0) {
                tax = (word)(*(int far *)(reg + 0x54) / 10);
            } else {
                tax = 0;
            }
            COMMON_FUND += (long)(int)tax;
            *(long far *)(reg + 0x56) += (long)(*(int far *)(reg + 0x54) - (int)tax);
        }

        /* Food consumption / granary / market / starvation */
        if ((UDEF_W3C(reg[0x3e]) & 0x0100U) == 0) {
            if (*(word far *)(reg + 0x4f) < *(word far *)(reg + 0x4d)) {
                deficit = *(word far *)(reg + 0x4d) - *(word far *)(reg + 0x4f);
                if (*(long far *)(reg + 0x60) > 0L) {
                    if (*(long far *)(reg + 0x60) > (long)deficit) {
                        draw_amt = deficit;
                    } else {
                        draw_amt = (word)(*(long far *)(reg + 0x60));
                    }
                    deficit -= draw_amt;
                    *(long far *)(reg + 0x60) -= (long)draw_amt;
                }
                if (deficit != 0) {
                    trade_amt = deficit;
                    if (trade_amt > *(word far *)(reg + 0xa0)) {
                        trade_amt = *(word far *)(reg + 0xa0);
                    }
                    if (*(long far *)(reg + 0x56) < (long)trade_amt) {
                        trade_amt = (word)(*(long far *)(reg + 0x56));
                    }
                    *(long far *)(reg + 0x56) -= (long)trade_amt;
                    deficit -= trade_amt;
                    *(word far *)(reg + 0xa2) = trade_amt;
                }
                if (is_enemy == 0) {
                    for (j = 0; deficit != 0 && j < (word)g_temp_alloc_count; j++) {
                        other = REG_PTR(j);
                        if (other[0x3d] != 0 && other[0x3f] == 0 &&
                            *(long far *)(other + 0x60) != 0L) {
                            if (*(long far *)(other + 0x60) > (long)deficit) {
                                draw_amt = deficit;
                            } else {
                                draw_amt = (word)(*(long far *)(other + 0x60));
                            }
                            deficit -= draw_amt;
                            *(long far *)(other + 0x60) -= (long)draw_amt;
                        }
                    }
                }
                for (j = 0; j < g_unit_count && deficit != 0; j++) {
                    u = UNIT_PTR(j);
                    if (u[0x18] == 0 && u[0x1a] == (byte)i && (starving || u[0x0e] > 1)) {
                        if (u[0x0e] != 0) {
                            if (g_debug_flag != 0) {
                                printf("kill 3\r");
                            }
                            u[0x0e]--;
                            if (u[0x0e] == 0) {
                                any_starved = 1;
                            }
                        }
                        deficit--;
                    }
                }
            } else {
                *(long far *)(reg + 0x60) += (long)(*(word far *)(reg + 0x4f) - *(word far *)(reg + 0x4d));
            }
        }

        /* Sell surplus granary food above capacity */
        if (*(long far *)(reg + 0x60) > *(long far *)(reg + 0x7e)) {
            if (*(long far *)(reg + 0x60) - *(long far *)(reg + 0x7e) <= (long)(*(word far *)(reg + 0xa0))) {
                trade_amt = (word)(*(long far *)(reg + 0x60) - *(long far *)(reg + 0x7e));
            } else {
                trade_amt = *(word far *)(reg + 0xa0);
            }
            *(int far *)(reg + 0xa2) = -(int)trade_amt;
            *(long far *)(reg + 0x56) += (long)trade_amt;
            *(long far *)(reg + 0x60) = *(long far *)(reg + 0x7e);
        }

        /* Overcrowding attrition */
        if (*(word far *)(reg + 0x5b) < *(word far *)(reg + 0x4d) &&
            (UDEF_W3C(reg[0x3e]) & 0x0080U) == 0) {
            deficit = *(word far *)(reg + 0x4d) - *(word far *)(reg + 0x5b);
            for (j = 0; j < g_unit_count && deficit != 0; j++) {
                u = UNIT_PTR(j);
                if (u[0x1a] == (byte)i && u[0x18] == 0 &&
                    *(int far *)(u + 8) == 0 && *(int far *)(u + 10) == 0 &&
                    u[0x0e] > 3) {
                    if (g_debug_flag != 0) {
                        printf("kill 2 \r");
                    }
                    u[0x0e]--;
                    deficit--;
                }
            }
        }

        ovr25_tick_war_timer((int)i);

        /* Refresh available weapon/armor/shield craft pools */
        memset(reg + 0x6a, 0, 6);
        memset(reg + 0x76, 0, 6);

        if ((byte)ovr17_rand_range(100) < reg[0xa9]) {
            *(word far *)(reg + 0x6c) = *(word far *)(reg + 0x64);
        } else {
            *(word far *)(reg + 0x6a) = *(word far *)(reg + 0x64);
        }
        if ((byte)ovr17_rand_range(100) < reg[0xa9]) {
            *(word far *)(reg + 0x6e) = *(word far *)(reg + 0x66);
        } else {
            *(word far *)(reg + 0x6c) += *(word far *)(reg + 0x66);
        }
        *(word far *)(reg + 0x6e) += *(word far *)(reg + 0x68);

        if ((byte)ovr17_rand_range(100) < reg[0xa9]) {
            *(word far *)(reg + 0x78) = *(word far *)(reg + 0x70);
        } else {
            *(word far *)(reg + 0x76) = *(word far *)(reg + 0x70);
        }
        if ((byte)ovr17_rand_range(100) < reg[0xa9]) {
            *(word far *)(reg + 0x7a) = *(word far *)(reg + 0x72);
        } else {
            *(word far *)(reg + 0x78) += *(word far *)(reg + 0x72);
        }
        if ((byte)ovr17_rand_range(100) < reg[0xa9]) {
            *(word far *)(reg + 0x7c) = *(word far *)(reg + 0x74);
        } else {
            *(word far *)(reg + 0x7a) += *(word far *)(reg + 0x74);
        }
        reg[0xa7] = reg[0xa6];

        if (reg[0x3f] != 0 && *(long far *)(reg + 0x56) <= 0L) {
            *(long far *)(reg + 0x56) = 50L;
        }

        /* Thief guild skimming from allied player regions */
        if (reg[0xaa] != 0) {
            word pct = reg[0xaa];
            for (j = 0; j < (word)g_temp_alloc_count; j++) {
                if (*(long far *)(reg + 0x56) >= *(long far *)(reg + 0x8a)) {
                    break;
                }
                other = REG_PTR(j);
                if (other[0x3d] != 0 && *(int far *)(other + 0x54) > 0 &&
                    other[0x3f] == 0 && j != i) {
                    steal = (long)(((word)(*(int far *)(other + 0x54)) * pct) / 100U);
                    if (*(long far *)(reg + 0x8a) - *(long far *)(reg + 0x56) < steal) {
                        steal = *(long far *)(reg + 0x8a) - *(long far *)(reg + 0x56);
                    }
                    if (*(long far *)(other + 0x56) < steal) {
                        steal = *(long far *)(other + 0x56);
                    }
                    *(long far *)(reg + 0x56) += steal;
                    *(long far *)(other + 0x56) -= steal;
                }
            }
        }

        if (*(long far *)(reg + 0x56) < 0L) {
            *(long far *)(reg + 0x56) = 0L;
        }
        if (*(long far *)(reg + 0x56) > *(long far *)(reg + 0x8a)) {
            *(long far *)(reg + 0x56) = *(long far *)(reg + 0x8a);
        }
    }

    g_sub_err = 0x40;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }

    /* Mine depletion */
    for (j = 0xf8; j < g_tile_def_count; j++) {
        if ((BLDG_FLAGS(g_tile_defs[j * 9]) & 0x40U) != 0) {
            if (g_tile_defs[j * 9 + 8] != 0) {
                g_tile_defs[j * 9 + 8]--;
            }
            if (g_tile_defs[j * 9 + 8] == 0) {
                if (REG_PTR(g_tile_defs[j * 9 + 2])[0x3f] == 0) {
                    ovr11_play_music(0x51, 0);
                    ovr02_show_msg_vga(
                        ovr17_fmt_temp("Mine exhausted at (%d, %d).",
                            ovr24_tile_to_map_x(*(int far *)&g_tile_defs[j * 9 + 4]),
                            *(int far *)&g_tile_defs[j * 9 + 6]));
                    ovr02_wait_ticks((dword)g_msg_delay * 2UL + 0x24UL);
                }
                ovr22_demolish_obj((int)j, &redraw_mini, g_tile_defs[j * 9 + 2]);
            }
        }
    }

    g_sub_err = 0x42;
    if (g_debug_flag != 0) {
        printf("%d \r", g_sub_err);
    }

    /* Mark tiles that have custom stance records */
    ovr00_fn_0a67(g_map_flags, 0, 0, 0x93, 0x3b, 0xfff7U);
    for (i = 0; i < g_seg11_count; i++) {
        MAP_FLAGS_AT(*(int far *)&g_seg11_items[i][0], *(int far *)&g_seg11_items[i][2]) |= 8U;
    }

    if (g_econ_unit_cursor >= g_unit_count) {
        g_econ_unit_cursor = 0;
        for (i = 0; i < (word)g_temp_alloc_count; i++) {
            reg = REG_PTR(i);
            if (reg[0x3d] != 0) {
                memcpy(reg + 0x8e, reg + 0x94, 6);
            }
        }
    }

    processed = 0;
    p_reg = ovr21_find_player_region();
    if (p_reg == 0xff || g_has_xp_bldg == 0) {
        xp_bonus = 0;
    } else if (REG_PTR(p_reg)[0x86] < 5) {
        xp_bonus = 40;
    } else {
        xp_bonus = (int)REG_PTR(p_reg)[0x86] * 4 + 20;
    }

    /* Process up to 200 idle units per economy tick (build / train / recruit) */
    for (i = g_econ_unit_cursor; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (u[0x18] == 0 && *(int far *)(u + 8) == 0 && *(int far *)(u + 10) == 0) {
            uid = u[0x0d];
            is_enemy = g_unit_defs[uid].stats[0];
            owner = u[0x1a];
            do_recruit = 0;
            do_train = 0;
            do_build = 0;
            pct_build = 0;
            pct_train = 0;
            pct_recruit = 0;

            if (UDEF_CLS(uid) == -1) {
                do_recruit = 1;
            } else {
                party = REG_PTR(owner)[0x89];
                if (party < 5) {
                    sy = *(int far *)(u + 2);
                    sx = ovr24_tile_to_map_x(*(int far *)(u + 0));
                    if ((MAP_FLAGS_AT(sx, sy) & 8U) == 0) {
                        pct_recruit = 0x22;
                        pct_train = 0x21;
                        pct_build = 0x22;
                    } else {
                        ovr14_calc_stance_pcts(ovr14_find_tile_orders(sx, sy), party,
                                               &pct_build, &pct_train, &pct_recruit);
                    }
                } else {
                    pct_recruit = 0x22;
                    pct_train = 0x21;
                    pct_build = 0x22;
                }
                roll = (byte)ovr17_rand_range(100);
                if (roll < pct_recruit) {
                    do_recruit = 1;
                } else if ((word)roll < (word)pct_train + (word)pct_recruit) {
                    do_train = 1;
                } else {
                    do_build = 1;
                }
            }

            if (do_build && !ovr23_advance_build_at(*(int far *)(u + 0), *(int far *)(u + 2), is_enemy)) {
                if (pct_train == 0 && pct_recruit == 0) {
                    if (ovr17_rand_range(2) == 0) do_recruit = 1;
                    else do_train = 1;
                } else {
                    if ((byte)ovr17_rand_range((int)pct_train + (int)pct_recruit) < pct_recruit) {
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
                if (UDEF_CLS(uid) != -1 && owner != 0xff) {
                    reg = REG_PTR(owner);
                    if (reg[0x3f] != 0 || u[0x0f] < reg[0x53]) {
                        dword xp = ovr22_scale_xp(
                            ovr15_apply_prime_req_xp(u, (dword)((long)(ovr22_base_train_xp(u) * 3UL) >> 1)),
                            xp_bonus);
                        *(dword far *)(u + 0x10) += xp;
                        ovr41_level_up_unit(u);
                    }
                }
                ovr22_try_equip_weapon((int)i);
                ovr22_try_equip_armor((int)i);
                ovr22_try_equip_shield((int)i);
            }

            reg = REG_PTR(owner);
            excess = (int)u[0x0e] - (int)reg[0xa4];
            if (excess > 0) {
                if (excess > 3) excess = 3;
                if (excess == 3) {
                    if (*(int far *)(reg + 0x92) == 0) excess = 2;
                    else (*(int far *)(reg + 0x92))--;
                }
                if (excess == 2) {
                    if (*(int far *)(reg + 0x90) == 0) excess = 1;
                    else (*(int far *)(reg + 0x90))--;
                }
                if (excess == 1) {
                    if (*(int far *)(reg + 0x8e) == 0) excess = 0;
                    else (*(int far *)(reg + 0x8e))--;
                }
                u[0x0e] = (byte)(reg[0xa4] + (byte)excess);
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
        printf("%d \r", g_sub_err);
    }

    if (any_starved != 0) {
        for (j = g_unit_count; j-- > 0; ) {
            u = UNIT_PTR(j);
            if (u[0x0e] == 0) {
                if (g_unit_defs[u[0x0d]].stats[0] == 0) {
                    ovr02_show_msg_modal(
                        ovr17_fmt_temp("Intelligence reports %s unit died of starvation. (%d, %d)",
                            g_unit_defs[u[0x0d]].name,
                            ovr24_tile_to_map_x(*(int far *)(u + 0)),
                            *(int far *)(u + 2)),
                        VGA_SEG);
                }
                ovr15_remove_unit(j);
            }
        }
    }

    if (redraw_mini != 0) {
        ovr10_redraw_minimap();
    }
}

/*
 * ovr22_can_build_tile @ 4edf:3a6b (thunk 21)
 */
static byte far ovr22_can_build_tile(int x, int y)
{
    byte b;
    word i;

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

/*
 * ovr22_tile_owned_safe @ 4edf:3c93 (thunk 22)
 */
static byte far ovr22_tile_owned_safe(int x, int y, byte reg_idx, word mask)
{
    int sx, k;
    word m = 0;

    if (g_tile_defs[MAP_OBJ_AT(x, y) * 9 + 2] != reg_idx) {
        return 0;
    }
    sx = ovr24_tile_to_map_x(x);
    for (k = -2; k < 2; k++) {
        m |= MAP_FLAGS_AT(sx + k, y);
    }
    return ((m & mask) == 0) ? 1 : 0;
}

/*
 * ovr22_find_monster_upgrade @ 4edf:3d25 (thunk 23)
 */
static word far ovr22_find_monster_upgrade(int x, int y)
{
    word obj = MAP_OBJ_AT(x, y);
    byte b;

    if (obj >= 0xf8U || ovr23_find_build_at(x, y) != -1) {
        return 0;
    }
    b = g_tile_defs[obj * 9];
    if ((BLDG_FLAGS(b) & 2U) == 0 && (BLDG_FLAGS(b) & 0x20U) == 0) {
        return 0;
    }
    return (word)b;
}

/*
 * ovr22_find_forest_upgrade @ 4edf:3dc7 (thunk 24)
 */
static word far ovr22_find_forest_upgrade(int x, int y, byte reg_idx)
{
    word obj;
    byte b;

    if ((REG_PTR(reg_idx)[0x5d] & 4) != 0) {
        return 0;
    }
    obj = MAP_OBJ_AT(x, y);
    if (obj >= 0xf8U || ovr23_find_build_at(x, y) != -1) {
        return 0;
    }
    b = g_tile_defs[obj * 9];
    if ((BLDG_FLAGS(b) & 0x20U) == 0) {
        return 0;
    }
    if (g_bldg_defs[b].props[21] == 0) {
        if (REG_PTR(reg_idx)[0x2f] == 5) {
            return (word)b + 0x18U;
        }
        return (word)b + 6U;
    }
    return (word)b;
}

/*
 * ovr22_find_forest_tile @ 4edf:3eb1 (thunk 25)
 */
static word far ovr22_find_forest_tile(int x, int y)
{
    word obj = MAP_OBJ_AT(x, y);
    byte b;

    if (obj >= 0xf8U || ovr23_find_build_at(x, y) != -1) {
        return 0;
    }
    b = g_tile_defs[obj * 9];
    if ((BLDG_FLAGS(b) & 0x20U) == 0) {
        return 0;
    }
    return (word)b;
}

/*
 * ovr22_tile_flat_safe @ 4edf:3f3b (thunk 26)
 */
static byte far ovr22_tile_flat_safe(int x, int y, word mask)
{
    if (!ovr22_tile_flat_dry(x, y)) {
        return 0;
    }
    return ((MAP_FLAGS_AT(x, y) & mask) == 0) ? 1 : 0;
}

/*
 * ovr22_dry_line_between @ 4edf:3f8d (thunk 27)
 */
static byte far ovr22_dry_line_between(byte is_monster, int x1, int y1, int x2, int y2)
{
    int sx, sy, step_x, step_y;
    byte toggle = 0;

    if (is_monster != 0) {
        return 1;
    }
    sx = ovr07_sign(x2 - x1);
    sy = ovr07_sign(y2 - y1);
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

/*
 * ovr22_find_active_build @ 4edf:40ad (thunk 28)
 */
static byte far ovr22_find_active_build(int far *px, int far *py, byte reg_idx, word mask)
{
    word i, m;
    int sx, sy, k;

    for (i = 0; i < g_world_flag_91df; i++) {
        if (g_build_queue[i].region_idx == reg_idx) {
            sx = ovr24_tile_to_map_x(g_build_queue[i].x);
            sy = g_build_queue[i].y;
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

/*
 * ovr22_pick_expand_tile @ 4edf:416e (thunk 29)
 */
static byte far ovr22_pick_expand_tile(int far *px, int far *py, byte reg_idx, byte mode, byte low_gold)
{
    int ox = *px;
    int oy = *py;
    byte is_monster = REG_PTR(reg_idx)[0x3f];
    word side_mask = (word)(0x1000U << is_monster);
    int r, d;
    signed char sx, sy;

    if (ovr22_tile_owned_safe(ox, oy, reg_idx, side_mask)) {
        return 0;
    }
    if (ovr22_find_active_build(px, py, reg_idx, side_mask)) {
        return 0;
    }

    for (r = 1; r < 0x94; r++) {
        for (d = 0; d <= r; d++) {
            for (sx = -1; sx < 2; sx += 2) {
                for (sy = -1; sy < 2; sy += 2) {
                    *px = ox + (int)sx * d;
                    if (sx < 0) (*px)--;
                    *py = oy + (int)sy * r;
                    if (*px > 3 && *px < 0x90 && *py != 0 && *py < 0x3b) {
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
                    if (*px > 3 && *px < 0x90 && *py != 0 && *py < 0x3b) {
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
        REG_PTR(reg_idx)[0x5d] |= 2;
    }
    *px = ox;
    *py = oy;
    return 0;
}

/*
 * ovr22_pick_ai_bldg @ 4edf:4576 (thunk 30)
 */
static word far ovr22_pick_ai_bldg(byte reg_idx, int x, int y)
{
    byte far *reg = REG_PTR(reg_idx);
    word b;

    if ((reg[0x5d] & 2) != 0 && (reg[0x5d] & 4) != 0) {
        return 0;
    }

    if (reg[0x3f] == 0) {
        b = ovr22_find_forest_upgrade(x, y, reg_idx);
        if ((BLDG_FLAGS(b) & 0x20U) != 0) {
            return b;
        }
        if ((reg[0x5d] & 2) != 0) {
            return 0;
        }
        if (*(long far *)(reg + 0x56) == 0L) {
            return 0;
        }
        if (*(word far *)(reg + 0x4f) < (word)((*(word far *)(reg + 0x4d) * 3U) >> 2)) {
            return 0;
        }
        b = (word)ovr35_group_rand_bldg(ovr35_region_class(reg_idx));
        if (*(long far *)(reg + 0x56) < (long)BLDG_COST(b)) {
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
            b += 6;
        }
        return b;
    }
    if (ovr17_rand_range(8) == 0 ||
        (ovr17_rand_range(3) == 0 && *(word far *)(reg + 0x4f) < *(word far *)(reg + 0x4d))) {
        return (word)ovr17_rand_range(3) + 1U;
    }
    if (ovr17_rand_range(0x0c) == 0) {
        b = (word)ovr17_rand_range(3) + 0x2bU;
        if (*(long far *)(reg + 0x56) >= (long)BLDG_COST(b)) {
            return b;
        }
    }
    if (ovr17_rand_range(0x0c) == 0) {
        b = (word)ovr17_rand_range(3) + 0xecU;
        if (*(long far *)(reg + 0x56) >= (long)BLDG_COST(b)) {
            return b;
        }
    }
    {
        byte base = g_unit_defs[reg[0x3e]].extra[0x22];
        b = (word)base + (word)ovr17_rand_range(3);
        if (*(long far *)(reg + 0x56) < (long)BLDG_COST(b)) {
            return (word)base;
        }
        return b;
    }
}

/*
 * ovr22_expand_border @ 4edf:4975 (thunk 05)
 */
void far ovr22_expand_border(byte reg_idx, byte far *flag_ptr)
{
    byte far *reg = REG_PTR(reg_idx);
    byte out_idx = (byte)g_world_state_92c6;
    byte pick, seen, mode, low_gold, res;
    int tx, ty;
    word b;

    if (reg[0xa8] != 0 &&
        (word)ovr17_rand_range(100) < ((word)reg[0xa8] * 100U) / ((word)reg[0xa8] + 1U)) {
        pick = (byte)ovr17_rand_range(reg[0xa8]);
        seen = 0;
        for (out_idx = 0; out_idx < (byte)g_world_state_92c6; out_idx++) {
            word obj = g_world_arr_92bc[out_idx];
            if (g_bldg_defs[g_tile_defs[obj * 9]].props[23] == 0x12 &&
                g_tile_defs[obj * 9 + 2] == reg_idx) {
                if (seen == pick) break;
                seen++;
            }
        }
    }

    if (out_idx < (byte)g_world_state_92c6) {
        word obj = g_world_arr_92bc[out_idx];
        tx = *(int far *)&g_tile_defs[obj * 9 + 4];
        ty = *(int far *)&g_tile_defs[obj * 9 + 6];
    } else {
        tx = *(int far *)(reg + 0x39);
        ty = *(int far *)(reg + 0x3b);
    }

    low_gold = (*(long far *)(reg + 0x56) < 10L) ? 1 : 0;
    mode = ((UDEF_W3C(reg[0x3e]) & 0x0080U) != 0) ? 3 : 0;
    if ((reg[0x5d] & 2) != 0) mode |= 1;
    if ((reg[0x5d] & 4) != 0) mode |= 2;

    res = ovr22_pick_expand_tile(&tx, &ty, reg_idx, mode, low_gold);
    if (res != 0) {
        if (res != 1) {
            return;
        }
        b = ovr22_pick_ai_bldg(reg_idx, tx, ty);
        if (b == 0) {
            tx = *(int far *)(reg + 0x39);
            ty = *(int far *)(reg + 0x3b);
        } else {
            if ((BLDG_FLAGS(b) & 0x60U) == 0) {
                if (*(long far *)(reg + 0x56) < (long)BLDG_COST(b)) {
                    *(long far *)(reg + 0x56) = 0L;
                } else {
                    *(long far *)(reg + 0x56) -= (long)BLDG_COST(b);
                }
            }
            ovr23_queue_build((byte)b, tx, ty, flag_ptr, reg_idx);
        }
    }

    if (reg[0x3f] == 0) {
        if (*(word far *)(reg + 0x5b) < *(word far *)(reg + 0x4d)) {
            ovr18_spawn_wave_unit(reg_idx, tx, ty, 1);
        } else {
            ovr18_spawn_wave_unit(reg_idx, tx, ty, 0);
        }
    } else {
        ovr18_spawn_wave_unit(reg_idx, 0, 0, 0);
    }
    (void)ovr22_find_forest_tile;
}

/*
 * ovr22_season_tick @ 4edf:4dd9 (thunk 00)
 */
void far ovr22_season_tick(void)
{
    byte redraw_mini = 0;
    int i;
    byte far *reg;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3d] != 0 &&
            (byte)ovr17_rand_range(g_unit_defs[reg[0x3e]].tail) < reg[0x2e] &&
            (reg[0x3f] != 0 || *(word far *)(reg + 0x5b) >= *(word far *)(reg + 0x4d))) {
            if (g_unit_count < 540U) {
                ovr22_expand_border((byte)i, &redraw_mini);
            } else if (reg[0x3f] == 0) {
                if (*(word far *)(reg + 0x45) < 35U) {
                    ovr22_expand_border((byte)i, &redraw_mini);
                } else if (*(word far *)(reg + 0x45) < 75U) {
                    if (ovr17_rand_range(8) == 0) {
                        ovr22_expand_border((byte)i, &redraw_mini);
                    }
                } else if (ovr17_rand_range(16) == 0) {
                    ovr22_expand_border((byte)i, &redraw_mini);
                }
            } else if (*(int far *)(reg + 0x47) == 0) {
                ovr22_expand_border((byte)i, &redraw_mini);
            } else if (*(word far *)(reg + 0x45) < 25U) {
                ovr22_expand_border((byte)i, &redraw_mini);
            } else if (*(word far *)(reg + 0x45) < 50U) {
                if (ovr17_rand_range(8) == 0) {
                    ovr22_expand_border((byte)i, &redraw_mini);
                }
            } else if (ovr17_rand_range(16) == 0) {
                ovr22_expand_border((byte)i, &redraw_mini);
            }
        }
    }

    if (redraw_mini == 0) {
        ovr10_refresh_2d_views();
    } else {
        ovr10_redraw_minimap();
    }
}

/*
 * ovr22_reveal_tile @ 4edf:503d (thunk 01)
 */
byte far ovr22_reveal_tile(byte x, byte y)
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

/*
 * ovr22_tile_in_close_view @ 4edf:510e (thunk 31)
 */
static byte far ovr22_tile_in_close_view(byte x, byte y)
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
