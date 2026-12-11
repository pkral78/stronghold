/*
 * OVR_39: Neighborhood citizen/advisor speech and context-sensitive help.
 */
#include <string.h>
#include "strong.h"
#include "globals.h"

static const char *s_all_well_fmt =
    "My %s, we in this neighborhood are doing well. "
    "We thank you for all you have done to help your people.";

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static i32 read_i32_le(const u8 *p)
{
    u32 v = (u32)p[0] |
            ((u32)p[1] << 8) |
            ((u32)p[2] << 16) |
            ((u32)p[3] << 24);
    return (i32)v;
}

/* Loads and NUL-terminates help/speech text `idx` from STRONG.DAT. */
char *ovr39_load_help_text(u8 idx)
{
    void *src;
    char *dst;
    u32 sz;

    if (idx < 0x22U) {
        src = ovr17_load_res(g_help_entries[idx]);
        sz = g_help_entries[idx]->size;
        if (sz == 0UL) {
            sz = 1UL;
        }
        dst = (char *)ovr17_alloc(sz);
        memcpy(dst, src, (size_t)sz);
    } else {
        dst = (char *)ovr17_alloc(1UL);
        sz = 1UL;
    }
    dst[sz - 1UL] = '\0';
    return dst;
}

/* Returns "lord" or "lady" according to the player's gender. */
char *ovr39_lord_title(void)
{
    u8 reg_idx;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFFU || ((u8 *)g_temp_allocs[reg_idx])[0x34] == 0) {
        return "lord";
    }
    return "lady";
}

/* Scans up to 4 tiles left to locate a multi-tile building object. */
u16 ovr39_find_tile_bldg(i16 x, i16 y)
{
    u8 off;
    u8 bldg_id;

    for (off = 0; off <= 3U; off++) {
        bldg_id = ovr45_get_tile_bldg((i16)(x - (i16)off), y);
        if (bldg_id != 0 && off < g_bldg_defs[bldg_id].tile_class) {
            return ovr45_get_tile_obj((i16)(x - (i16)off), y);
        }
    }
    return 0;
}

/* Evaluates local neighborhood tiles and region housing/food/jobs/
 * gold deficits to display a citizen feedback message on the card. */
void ovr39_draw_banner_crest(u8 reg_idx)
{
    char msg[701];
    char *fmt;
    u8 *reg;
    u8 *td;
    i16 map_x;
    i16 dx;
    u16 obj;
    u8 pass;
    u8 bldg_id;
    u8 owner;
    u8 housing_need;
    u8 food_need;
    u8 jobs_need;
    u8 gold_need;
    u16 pop;
    u16 housing;
    u16 jobs;
    i16 food;
    i32 gold;

    if (reg_idx == 0xFFU || ((u8 *)g_temp_allocs[reg_idx])[0x3F] != 0) {
        return;
    }

    map_x = ovr24_tile_to_map_x(g_map_seed_y);
    for (pass = 0; pass < 4U; pass++) {
        for (dx = -2; dx < 2; dx++) {
            if (ovr23_find_build_at((i16)(map_x + dx), g_map_seed_x) == -1) {
                obj = ovr39_find_tile_bldg((i16)(map_x + dx), g_map_seed_x);
                td = g_tile_defs + (u32)obj * 9U;
                bldg_id = td[0];
                owner = td[2];

                if (pass == 0 &&
                    obj > 0xF7U &&
                    owner < g_temp_alloc_count &&
                    ((u8 *)g_temp_allocs[owner])[0x3F] == 0 &&
                    td[1] < 8) {
                    if ((read_u16_le(&g_bldg_defs[bldg_id].props[5]) & 0x80U) == 0) {
                        fmt = ovr39_load_help_text(8);
                    } else {
                        fmt = ovr39_load_help_text(9);
                    }
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 1 && obj < 0xF8U &&
                    (read_u16_le(&g_bldg_defs[bldg_id].props[5]) & 0x02U) != 0) {
                    fmt = ovr39_load_help_text(10);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 2 && obj < 0xF8U &&
                    (read_u16_le(&g_bldg_defs[bldg_id].props[5]) & 0x20U) != 0) {
                    fmt = ovr39_load_help_text(11);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 3 && ovr45_is_clear_land((i16)(map_x + dx), g_map_seed_x)) {
                    fmt = ovr39_load_help_text(12);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
            }
        }
    }

    reg = (u8 *)g_temp_allocs[reg_idx];
    pop = read_u16_le(reg + 0x4D);
    housing = read_u16_le(reg + 0x4F);

    if (housing < (u16)((pop * 3U) >> 1)) {
        if (housing < pop) {
            if (housing < (u16)((pop * 3U) >> 2)) {
                if (housing < (u16)(pop >> 1)) {
                    if (housing < (u16)(pop >> 2)) {
                        housing_need = 5;
                    } else {
                        housing_need = 4;
                    }
                } else {
                    housing_need = 3;
                }
            } else {
                housing_need = 2;
            }
        } else {
            housing_need = 1;
        }
    } else {
        housing_need = 0;
    }

    gold = read_i32_le(reg + 0x60);
    if (gold < (i32)(u16)(pop * 40U)) {
        if (gold < (i32)(u16)(pop * 20U)) {
            if (gold < (i32)((u16)(pop * 60U) >> 2)) {
                if (gold < (i32)((u16)(pop * 20U) >> 1)) {
                    if (gold < (i32)((u16)(pop * 20U) >> 2)) {
                        gold_need = 5;
                    } else {
                        gold_need = 4;
                    }
                } else {
                    gold_need = 3;
                }
            } else {
                gold_need = 2;
            }
        } else {
            gold_need = 1;
        }
    } else {
        gold_need = 0;
    }

    if (gold_need < housing_need) {
        housing_need = gold_need;
    }

    jobs = read_u16_le(reg + 0x5B);
    if (jobs < (u16)((pop * 3U) >> 1)) {
        if (jobs < pop) {
            if (jobs < (u16)((pop * 3U) >> 2)) {
                if (jobs < (u16)(pop >> 1)) {
                    if (jobs < (u16)(pop >> 2)) {
                        jobs_need = 5;
                    } else {
                        jobs_need = 4;
                    }
                } else {
                    jobs_need = 3;
                }
            } else {
                jobs_need = 2;
            }
        } else {
            jobs_need = 1;
        }
    } else {
        jobs_need = 0;
    }

    food = read_i16_le(reg + 0x54);
    if (food < (i16)(pop << 1)) {
        if (food < (i16)pop) {
            if (food < (i16)(pop >> 1)) {
                if (food < 0) {
                    if (food < -(i16)pop) {
                        food_need = 5;
                    } else {
                        food_need = 4;
                    }
                } else {
                    food_need = 3;
                }
            } else {
                food_need = 2;
            }
        } else {
            food_need = 1;
        }
    } else {
        food_need = 0;
    }

    if (housing_need != 0 && housing_need >= jobs_need && housing_need >= food_need) {
        fmt = ovr39_load_help_text((u8)(housing_need + 18));
        ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
        ovr17_free(fmt);
    } else if (jobs_need != 0 && jobs_need >= food_need) {
        fmt = ovr39_load_help_text((u8)(jobs_need + 13));
        ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
        ovr17_free(fmt);
    } else if (food_need != 0) {
        fmt = ovr39_load_help_text((u8)(food_need + 23));
        ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
        ovr17_free(fmt);
    } else {
        ovr33_card_msg(ovr17_vsprintf_ret(msg, s_all_well_fmt, ovr39_lord_title()));
    }
}
