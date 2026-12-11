/*
 * OVR_39: Neighborhood citizen/advisor speech and context-sensitive help.
 * Original overlay 39 (seg 0x65c3, 2,834 bytes, 4 functions).
 */
#include <string.h>
#include "strong.h"
#include "globals.h"

static char far *s_all_well_fmt =
    "My %s, we in this neighborhood are doing well. "
    "We thank you for all you have done to help your people.";

/* ------------------------------------------------------------------ *
 * 0000: ovr39_load_help_text  (thunk 01)                             *
 * Loads and NUL-terminates help/speech text `idx` from STRONG.DAT.   *
 * ------------------------------------------------------------------ */
char far * far ovr39_load_help_text(byte idx)
{
    void far *src;
    char far *dst;
    dword sz;

    if (idx < 0x22) {
        src = ovr17_load_res(g_help_entries[idx]);
        sz = g_help_entries[idx]->size;
        if (sz == 0UL) {
            sz = 1UL;
        }
        dst = (char far *)ovr17_alloc(sz);
        memcpy(dst, src, (size_t)sz);
    } else {
        dst = (char far *)ovr17_alloc(1UL);
        sz = 1UL;
    }
    dst[(word)sz - 1] = '\0';
    return dst;
}

/* ------------------------------------------------------------------ *
 * 00d1: ovr39_lord_title  (thunk 02)                                 *
 * Returns "lord" or "lady" according to the player's gender.         *
 * ------------------------------------------------------------------ */
char far * far ovr39_lord_title(void)
{
    byte reg_idx;

    reg_idx = ovr21_find_player_region();
    if (reg_idx == 0xFF || ((byte far *)g_temp_allocs[reg_idx])[0x34] == 0) {
        return "lord";
    }
    return "lady";
}

/* ------------------------------------------------------------------ *
 * 0111: ovr39_find_tile_bldg  (thunk 03)                             *
 * Scans up to 4 tiles left to locate a multi-tile building object.   *
 * ------------------------------------------------------------------ */
word far ovr39_find_tile_bldg(int x, int y)
{
    byte off;
    byte bldg_id;

    for (off = 0; off <= 3; off++) {
        bldg_id = ovr45_get_tile_bldg(x - (int)off, y);
        if (bldg_id != 0 && off < g_bldg_defs[bldg_id].tile_class) {
            return ovr45_get_tile_obj(x - (int)off, y);
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ *
 * 0180: ovr39_draw_banner_crest  (thunk 00)                          *
 * Evaluates local neighborhood tiles and region housing/food/jobs/   *
 * gold deficits to display a citizen feedback message on the card.   *
 * ------------------------------------------------------------------ */
void far ovr39_draw_banner_crest(byte reg_idx)
{
    char msg[701];
    char far *fmt;
    byte far *reg;
    byte far *td;
    int map_x;
    int dx;
    word obj;
    byte pass;
    byte bldg_id;
    byte owner;
    byte housing_need;
    byte food_need;
    byte jobs_need;
    byte gold_need;
    word pop;
    word housing;
    word jobs;
    int  food;
    long gold;

    if (reg_idx == 0xFF || ((byte far *)g_temp_allocs[reg_idx])[0x3F] != 0) {
        return;
    }

    map_x = ovr24_tile_to_map_x(g_map_seed_y);
    for (pass = 0; pass < 4; pass++) {
        for (dx = -2; dx < 2; dx++) {
            if (ovr23_find_build_at(map_x + dx, g_map_seed_x) == -1) {
                obj = ovr39_find_tile_bldg(map_x + dx, g_map_seed_x);
                td = g_tile_defs + obj * 9;
                bldg_id = td[0];
                owner = td[2];

                if (pass == 0 &&
                    ((byte far *)g_temp_allocs[owner])[0x3F] == 0 &&
                    obj > 0xF7 && td[1] < 8) {
                    if ((*(word far *)(&g_bldg_defs[bldg_id].props[5]) & 0x80) == 0) {
                        fmt = ovr39_load_help_text(8);
                    } else {
                        fmt = ovr39_load_help_text(9);
                    }
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 1 && obj < 0xF8 &&
                    (*(word far *)(&g_bldg_defs[bldg_id].props[5]) & 0x02) != 0) {
                    fmt = ovr39_load_help_text(10);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 2 && obj < 0xF8 &&
                    (*(word far *)(&g_bldg_defs[bldg_id].props[5]) & 0x20) != 0) {
                    fmt = ovr39_load_help_text(11);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 3 && ovr45_is_clear_land(map_x + dx, g_map_seed_x)) {
                    fmt = ovr39_load_help_text(12);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 4 && obj < 0xF8 &&
                    (*(word far *)(&g_bldg_defs[bldg_id].props[5]) & 0x400) != 0) {
                    fmt = ovr39_load_help_text(13);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
            }
        }
    }

    reg = (byte far *)g_temp_allocs[reg_idx];
    pop = *(word far *)(reg + 0x4D);
    housing = *(word far *)(reg + 0x4F);

    if (housing < (word)((pop * 3) >> 1)) {
        if (housing < pop) {
            if (housing < (word)((pop * 3) >> 2)) {
                if (housing < (pop >> 1)) {
                    if (housing < (pop >> 2)) {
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

    gold = *(long far *)(reg + 0x60);
    if (gold < (long)(word)(pop * 40)) {
        if (gold < (long)(word)(pop * 20)) {
            if (gold < (long)((word)(pop * 60) >> 2)) {
                if (gold < (long)((word)(pop * 20) >> 1)) {
                    if (gold < (long)((word)(pop * 20) >> 2)) {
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

    jobs = *(word far *)(reg + 0x5B);
    if (jobs < (word)((pop * 3) >> 1)) {
        if (jobs < pop) {
            if (jobs < (word)((pop * 3) >> 2)) {
                if (jobs < (pop >> 1)) {
                    if (jobs < (pop >> 2)) {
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

    food = *(int far *)(reg + 0x54);
    if (food < (int)(pop << 1)) {
        if (food < (int)pop) {
            if (food < (int)(pop >> 1)) {
                if (food < 0) {
                    if (food < -(int)pop) {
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
        fmt = ovr39_load_help_text((byte)(housing_need + 18));
        ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
        ovr17_free(fmt);
    } else if (jobs_need != 0 && jobs_need >= food_need) {
        fmt = ovr39_load_help_text((byte)(jobs_need + 13));
        ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
        ovr17_free(fmt);
    } else if (food_need != 0) {
        fmt = ovr39_load_help_text((byte)(food_need + 23));
        ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
        ovr17_free(fmt);
    } else {
        ovr33_card_msg(ovr17_vsprintf_ret(msg, s_all_well_fmt, ovr39_lord_title()));
    }
}
