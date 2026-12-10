/*
 * advisor_help.c: Neighborhood citizen/advisor speech and in-game help/manual viewer.
 */
#include <string.h>
#include "strong.h"
#include "globals.h"

static const char *s_all_well_fmt =
    "My %s, we in this neighborhood are doing well. "
    "We thank you for all you have done to help your people.";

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
    if (reg_idx == 0xFFU || g_temp_allocs[reg_idx]->gender == 0) {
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
        if (bldg_id != 0 && off < g_bldg_defs[bldg_id].width_tiles) {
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
    Region *reg;
    TileDef *td;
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

    if (reg_idx == 0xFFU || g_temp_allocs[reg_idx]->side != 0) {
        return;
    }

    map_x = ovr24_tile_to_map_x(g_map_seed_y);
    for (pass = 0; pass < 4U; pass++) {
        for (dx = -2; dx < 2; dx++) {
            if (ovr23_find_build_at((i16)(map_x + dx), g_map_seed_x) == -1) {
                obj = ovr39_find_tile_bldg((i16)(map_x + dx), g_map_seed_x);
                td = &g_tile_defs[obj];
                bldg_id = td->bldg_id;
                owner = td->region_idx;

                if (pass == 0 &&
                    obj > 0xF7U &&
                    owner < g_temp_alloc_count &&
                    g_temp_allocs[owner]->side == 0 &&
                    td->condition < 8) {
                    if ((g_bldg_defs[bldg_id].flags & 0x80U) == 0) {
                        fmt = ovr39_load_help_text(8);
                    } else {
                        fmt = ovr39_load_help_text(9);
                    }
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 1 && obj < 0xF8U &&
                    (g_bldg_defs[bldg_id].flags & 0x02U) != 0) {
                    fmt = ovr39_load_help_text(10);
                    ovr33_card_msg(ovr17_vsprintf_ret(msg, fmt, ovr39_lord_title()));
                    ovr17_free(fmt);
                    return;
                }
                if (pass == 2 && obj < 0xF8U &&
                    (g_bldg_defs[bldg_id].flags & 0x20U) != 0) {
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

    reg = g_temp_allocs[reg_idx];
    pop = reg->population;
    housing = reg->food_prod;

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

    gold = reg->food_stored;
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

    jobs = reg->housing;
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

    food = reg->income;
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

/* --- In-game help / manual viewer --- */

void ovr50_print_help(char *text)
{
    u16 n;

    g_vga_fb = g_screen_fb;
    g_text_x = 19;
    g_text_y = 12;
    while (g_text_y + 9U <= 199U) {
        n = ovr02_draw_line(text, g_font, 215, 237);
        if (strlen(text) <= (size_t)n) {
            break;
        }
        text += n;
        g_text_x = 19;
        g_text_y = (u16)(g_text_y + 11U);
    }
    plat_video_present();
}

void ovr50_show_page(u8 page)
{
    char *text;
    void *raw;
    u32 len;

    raw = ovr17_load_res(g_help_entries[page]);
    len = g_help_entries[page]->size;
    text = (char *)raw;
    if (len != 0U) {
        text[len - 1U] = '\0';
        ovr50_print_help(text);
    }
}

void ovr50_help_menu(void)
{
    u8 choice;
    u8 done;
    u8 page;
    char *items[9] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

    page = 0;
    do {
        ovr21_enter_card_mode();
        ovr50_show_page(page);
        choice = ovr28_run_menu(items, 9, NULL, 0);
        if (choice == 9 || choice == 0) {
            done = 1;
        } else {
            done = 0;
            page = (u8)(choice - 1);
        }
    } while (!done);
}
