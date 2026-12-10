/*
 * src/ovr21.c - Overlay 21: Kingdom overview, character creation, lord sheet,
 *                           property summary, and census browser
 *
 * Portable flat C11 port of Stronghold (1993) OVR_21.
 */

#include <string.h>
#include "strong.h"
#include "globals.h"
#include "plat_video.h"
#include "plat_input.h"

#define COMMON_FUND   (g_state_8991)

typedef struct {
    u8    group_id;
    u8    has_levels;
    char *label;
} PropGroupInfo;

static char *s_align_names[3] = { "Lawful", "Neutral", "Chaotic" };
static char *s_sex_names[2]   = { "Male", "Female" };
static char *s_stat_names[6]  = { "STR", "INT", "WIS", "DEX", "CON", "CHA" };

static char *s_class_titles[7][2] = {
    { "Lord ",         "Lady "         },
    { "Wizard ",       "Maga "         },
    { "Patriarch ",    "Matriarch "    },
    { "Master Thief ", "Master Thief " },
    { "Dwarf Lord ",   "Dwarf Lady "   },
    { "Lord Wizard ",  "Lady Maga "    },
    { "Sheriff ",      "Sheriff "      }
};

static u8 s_prime1[7]      = { 0, 1, 2, 3, 0, 0, 0 };
static i8 s_prime2[7]      = { -1, -1, -1, -1, -1, 1, 3 };
static u8 s_hd_by_class[7] = { 8, 4, 6, 4, 8, 6, 6 };

static char *s_align_desc[3] = {
    "A LAWFUL leader must achieve the rank of EMPEROR.",
    "A NEUTRAL leader must destroy all enemies and achieve the rank of EMPEROR.",
    "A CHAOTIC leader must destroy all enemies."
};

static char *s_align_win[3] = {
    "has achieved the rank of EMPEROR.  Congratulations!",
    "has destroyed all enemies and has achieved EMPEROR. Congratulations!",
    "has destroyed all enemies.  Congratulations!"
};

static char *s_ok_try[2]     = { "OK", "Try Again" };
static char *s_keep_disc[2]  = { "Keep", "Discard" };
static char *s_place_cont[2] = { "Place", "Continue" };

static PropGroupInfo s_prop_groups[30] = {
    { 23, 0, "arenas"        },
    { 29, 1, "armories"      },
    { 25, 1, "bakeries"      },
    { 14, 1, "baths"         },
    { 22, 1, "bazaars"       },
    { 21, 0, "builder hall"  },
    {  8, 1, "castles"       },
    {  3, 1, "farms"         },
    { 13, 1, "fletchers"     },
    { 20, 0, "forester camp" },
    {  1, 1, "forges"        },
    { 26, 1, "gaming halls"  },
    { 12, 0, "gem mines"     },
    { 17, 0, "glassworks"    },
    { 11, 0, "gold mines"    },
    {  5, 1, "granaries"     },
    {  7, 1, "inns"          },
    { 10, 0, "iron mines"    },
    { 16, 1, "jewelers"      },
    { 28, 1, "magic mills"   },
    {  4, 0, "markets"       },
    { 15, 1, "mason's halls" },
    { 18, 0, "outposts"      },
    {  0, 1, "residences"    },
    { 27, 1, "scriberies"    },
    {  2, 1, "towers"        },
    { 24, 1, "toymakers"     },
    {  6, 1, "training"      },
    {  9, 1, "trees"         },
    { 19, 1, "vaults"        }
};

static char *s_prop_fixed[5] = {
    "Done", "Summary 1", "Summary 2", "Summary 3", "Damage"
};

static u8 s_band_min[12] = { 0, 2, 3, 4, 5,  6, 11, 16, 20, 26, 31,  36 };
static u8 s_band_max[12] = { 1, 2, 3, 4, 5, 10, 15, 20, 25, 30, 35, 255 };

static char *s_std_bands[12] = {
    "level 1",      "level 2",      "level 3",      "level 4",
    "level 5",      "levels 6-10",  "levels 11-15", "levels 16-20",
    "levels 20-25", "levels 26-30", "levels 31-35", "level 36"
};

static char *s_demi_bands[3][4] = {
    { "levels 6-10", "levels 11-12f", "levels 12g-12k", "levels 12l-12m" },
    { "levels 6-10c", "levels 10d-10h", "levels 10i- 10m", NULL },
    { "levels 6-8c",  "levels 8d-8h",   "levels 8i-8k",   NULL }
};

static u8 s_band_counts[7] = { 12, 12, 12, 12, 9, 8, 8 };

/* -------------------------------------------------------------------------
 * ovr21_reset_kingdom_ui
 * Rebuild the 5-slot active-party region mapping table g_party_exists[5].
 * ------------------------------------------------------------------------- */
void ovr21_reset_kingdom_ui(void)
{
    int i;
    Region *reg;

    for (i = 0; i < 5; i++) {
        g_party_exists[i] = -1;
    }
    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        reg = g_temp_allocs[i];
        if (reg->is_active != 0 && (i8)reg->party_idx != -1) {
            g_party_exists[reg->party_idx] = (i8)i;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_enter_card_mode
 * Draw the parchment card backdrop and load its palette onto the VGA screen.
 * ------------------------------------------------------------------------- */
void ovr21_enter_card_mode(void)
{
    u8 pal[768];
    void *pal_src;

    g_bar_state_9016 = 0xFF;
    g_card_mode = 1;
    pal_src = ovr17_load_res(g_res_926c[6]);
    ovr37_unpack_palette(pal_src, pal);
    ovr00_fill_rect(12, 7, 222, 150, 0xEC, g_screen_fb);
    plat_video_set_palette(pal);
    ovr06_blit(g_res_8b85, 0, 0, &g_screen_rect, 16, 0);
    ovr06_blit(g_res_929c[2], 0, 0, &g_screen_rect, 16, 0);
    ovr06_blit(g_res_929c[1], 0, 0, &g_screen_rect, 16, 0);
    plat_video_present();
}

/* -------------------------------------------------------------------------
 * ovr21_clear_input_area
 * Redraw the lower parchment area for name input prompts.
 * ------------------------------------------------------------------------- */
void ovr21_clear_input_area(void)
{
    RectBuf clip;

    clip.x1 = 12;
    clip.y1 = 99;
    clip.x2 = 222;
    clip.y2 = 150;
    clip.fb = g_screen_fb;
    ovr06_blit(g_res_8b85, 0, 0, &clip, 16, 0);
    plat_video_present();
}

/* -------------------------------------------------------------------------
 * ovr21_roll_dice
 * Roll `num` dice each with `sides` faces (1..sides).
 * ------------------------------------------------------------------------- */
u8 ovr21_roll_dice(i16 num, i16 sides)
{
    u8 total = 0;
    u8 n = (u8)num;

    while (n != 0) {
        total = (u8)(total + ovr17_rand_range((u16)(u8)sides) + 1U);
        n--;
    }
    return total;
}

/* -------------------------------------------------------------------------
 * ovr21_roll_lord_stats
 * Roll 6 ability scores (3d6 + rand(4), clamped to 18) for a lord record.
 * ------------------------------------------------------------------------- */
void ovr21_roll_lord_stats(void *reg)
{
    Region *r = (Region *)reg;
    u8 i;
    u8 val;

    for (i = 0; i < 6; i++) {
        val = (u8)(ovr21_roll_dice(3, 6) + (u8)ovr17_rand_range(4));
        if (val > 18) {
            val = 18;
        }
        r->abilities[i] = val;
    }
    r->sheet_flags |= 0x20;
}

/* -------------------------------------------------------------------------
 * ovr21_ordinal_suffix
 * Return English ordinal suffix ("st", "nd", "rd", "th") for number n.
 * ------------------------------------------------------------------------- */
char *ovr21_ordinal_suffix(u8 n)
{
    int v = (int)n;
    int m = v % 10;

    if (m == 1 && v != 11) return "st";
    if (m == 2 && v != 12) return "nd";
    if (m == 3 && v != 13) return "rd";
    return "th";
}

/* -------------------------------------------------------------------------
 * ovr21_capped_lord_lvl
 * Return lord's display level capped at demihuman maximums (D=12, E=10, H=8).
 * ------------------------------------------------------------------------- */
u8 ovr21_capped_lord_lvl(void *reg)
{
    Region *r = (Region *)reg;
    u8 cls = (u8)r->char_class;
    u8 lvl = r->level;

    if (cls == 4 && lvl > 12) return 12;
    if (cls == 5 && lvl > 10) return 10;
    if (cls == 6 && lvl > 8)  return 8;
    return lvl;
}

/* -------------------------------------------------------------------------
 * ovr21_lord_has_rank
 * Return 1 if demihuman lord has reached attack-rank letters.
 * ------------------------------------------------------------------------- */
u8 ovr21_lord_has_rank(void *reg)
{
    Region *r = (Region *)reg;
    u8 cls = (u8)r->char_class;
    u8 lvl = r->level;

    if (cls == 4 && lvl >= 12) return 1;
    if (cls == 5 && lvl >= 10) return 1;
    if (cls == 6 && lvl >= 8)  return 1;
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr21_lord_rank_letter
 * Return demihuman attack-rank letter ('C'..'M'), or '0' if not applicable.
 * ------------------------------------------------------------------------- */
char ovr21_lord_rank_letter(void *reg)
{
    Region *r = (Region *)reg;
    u8 cls = (u8)r->char_class;
    u8 lvl = r->level;

    if (cls == 4 && lvl >= 12) return (char)(lvl + '7');
    if (cls == 5 && lvl >= 10) return (char)(lvl + '9');
    if (cls == 6 && lvl >= 8)  return (char)(lvl + '9');
    return '0';
}

/* -------------------------------------------------------------------------
 * ovr21_get_lord_title
 * Return noble/class title prefix string for a lord record.
 * ------------------------------------------------------------------------- */
char *ovr21_get_lord_title(void *reg)
{
    Region *r = (Region *)reg;
    i8 cls = r->char_class;

    if (cls == -1) {
        return "";
    }
    if (r->castle_rank == 0) {
        if (r->level < 9 && (cls != 6 || r->level < 8)) {
            return "";
        }
        return s_class_titles[(u8)cls][r->gender];
    }
    return g_castle_titles[r->castle_rank][r->gender];
}

/* -------------------------------------------------------------------------
 * ovr21_get_popularity
 * Average popularity (reg->morale) across all active player regions.
 * ------------------------------------------------------------------------- */
u16 ovr21_get_popularity(void)
{
    u16 sum = 0;
    u8 count = 0;
    int i;
    Region *r;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        r = g_temp_allocs[i];
        if (r->is_active != 0 && r->side == 0) {
            sum = (u16)(sum + (u16)r->morale);
            count++;
        }
    }
    if (count != 0) {
        sum = (u16)(sum / (u16)count);
    }
    return sum;
}

/* -------------------------------------------------------------------------
 * ovr21_draw_rjust
 * Draw right-justified text in color 0x50 at g_text_y ending at right_x.
 * ------------------------------------------------------------------------- */
void ovr21_draw_rjust(char *str, i16 right_x)
{
    i16 w = ovr02_measure_str(str, g_font_2);
    g_text_x = (u16)(right_x - w);
    ovr02_draw_clipped(str, g_font_2, 222, 0x50);
}

/* -------------------------------------------------------------------------
 * ovr21_draw_rjust_col
 * Draw right-justified text in custom color at g_text_y ending at right_x.
 * ------------------------------------------------------------------------- */
void ovr21_draw_rjust_col(char *str, i16 right_x, u8 color)
{
    i16 w = ovr02_measure_str(str, g_font_2);
    g_text_x = (u16)(right_x - w);
    ovr02_draw_clipped(str, g_font_2, 222, color);
}

/* -------------------------------------------------------------------------
 * ovr21_draw_lord_sheet
 * Render full character ability scores, title, alignment, class, economy,
 * and promotion progress onto the parchment card.
 * ------------------------------------------------------------------------- */
void ovr21_draw_lord_sheet(void *reg)
{
    Region *r = (Region *)reg;
    char buf2[120];
    char buf1[120];
    u8 flags = r->sheet_flags;
    u8 preg;
    i16 title_w;
    int i;
    int y;

    if ((flags & 0x20) != 0) {
        y = 0x1B;
        for (i = 0; i < 6; i++) {
            g_text_x = 0x15;
            g_text_y = (u16)y;
            ovr02_draw_clipped(s_stat_names[i], g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", (int)r->abilities[i]), 0x33);
            y += 10;
        }
    }

    g_text_y = 0x0C;
    if ((flags & 2) != 0) {
        g_text_x = 0x15;
        title_w = ovr02_measure_str(ovr21_get_lord_title(r), g_font_2);
        ovr02_draw_clipped(
            ovr17_vsprintf_ret(buf2, "%s%s, ",
                               ovr21_get_lord_title(r),
                               ovr45_fit_text(buf1, r->name, g_font_2, (i16)(125 - title_w), 3)),
            g_font_2, 222, 0x50);
    }

    if ((flags & 4) != 0) {
        ovr02_draw_clipped(ovr17_fmt_temp("%s ", s_align_names[r->alignment]),
                           g_font_2, 222, 0x50);
    }

    if ((flags & 1) != 0) {
        ovr02_draw_clipped(ovr17_fmt_temp("%s", g_class_names[(u8)r->char_class]),
                           g_font_2, 222, 0x50);
    }

    g_text_y = (u16)(g_text_y + 10U);
    if ((flags & 0x40) != 0 || g_debug_flag != 0) {
        i16 trade_amt;

        g_text_x = 0x37;
        ovr02_draw_clipped("Population", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", (int)(i16)r->population), 0x7D);

        g_text_x = 0x82;
        ovr22_init_region_ai(r->self_idx);
        ovr02_draw_clipped("Food prod.", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, (u32)r->food_prod), 0xDC);

        g_text_y = (u16)(g_text_y + 10U);
        g_text_x = 0x82;
        ovr02_draw_clipped("Food stored", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, (u32)r->food_stored), 0xDC);

        g_text_y = (u16)(g_text_y + 10U);
        g_text_x = 0x37;
        ovr02_draw_clipped("Housing", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", (int)(i16)r->housing), 0x7D);

        g_text_x = 0x82;
        ovr02_draw_clipped("Food storage", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, r->granary_cap), 0xDC);

        g_text_y = (u16)(g_text_y + 15U);
        if (r->max_trade != 0) {
            g_text_x = 0x37;
            trade_amt = r->last_trade;
            if (trade_amt < 0) {
                ovr02_draw_clipped("Food sold", g_font_2, 222, 0xE0);
                ovr21_draw_rjust(ovr21_fmt_commas(buf2, (u32)(i32)(-(int)trade_amt)), 0x7D);
            } else {
                ovr02_draw_clipped("Food bought", g_font_2, 222, 0xE0);
                ovr21_draw_rjust(ovr21_fmt_commas(buf2, (u32)(i32)trade_amt), 0x7D);
            }
            g_text_x = 0x82;
            ovr02_draw_clipped("Max. trade", g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr21_fmt_commas(buf2, (u32)(i32)r->max_trade), 0xDC);
        }

        g_text_y = (u16)(g_text_y + 15U);
        g_text_x = 0x37;
        ovr02_draw_clipped("Income", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf1, (u32)(i32)r->income), 0xDC);

        g_text_y = (u16)(g_text_y + 10U);
        g_text_x = 0x37;
        ovr02_draw_clipped("Gold", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf1, (u32)r->gold), 0xDC);

        g_text_y = (u16)(g_text_y + 10U);
        g_text_x = 0x37;
        ovr02_draw_clipped("Vault storage", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf1, r->vault_cap), 0xDC);

        g_text_y = (u16)(g_text_y + 10U);
        g_text_x = 0x37;
        ovr02_draw_clipped("Fund Access", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, ovr45_get_region_fund(r->self_idx)), 0xDC);

        g_text_y = (u16)(g_text_y + 10U);
        g_text_x = 0x37;
        ovr02_draw_clipped("Common fund", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, (u32)COMMON_FUND), 0xDC);

        preg = ovr21_find_player_region();
        g_text_y = (u16)(g_text_y + 15U);
        if (r->castle_rank != 0 && preg != 0xFF && g_temp_allocs[preg]->castle_rank < 9) {
            ovr21_draw_rjust_col("popularity", 0x7D, 0xE0);
            ovr21_draw_rjust_col("city blocks", 0xDC, 0xE0);

            g_text_y = (u16)(g_text_y + 10U);
            g_text_x = 0x11;
            ovr02_draw_clipped("Current", g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d%%", (int)ovr21_get_popularity()), 0x7D);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", (int)g_world_state_92ca), 0xDC);

            g_text_y = (u16)(g_text_y + 10U);
            g_text_x = 0x11;
            ovr02_draw_clipped("to promote", g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d%%", (int)ovr37_needed_popularity()), 0x7D);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", (int)ovr37_needed_buildings()), 0xDC);
        }
    }
    plat_video_present();
}

/* -------------------------------------------------------------------------
 * ovr21_can_raise_stat
 * Return 1 if stat_idx (< 18) can be raised by lowering STR/INT/WIS (> 10).
 * ------------------------------------------------------------------------- */
i16 ovr21_can_raise_stat(u8 stat_idx, void *reg)
{
    Region *r = (Region *)reg;
    u8 i;

    if (r->abilities[stat_idx] < 18) {
        for (i = 0; i < 3; i++) {
            if (r->abilities[i] > 10 && stat_idx != i) {
                return 1;
            }
        }
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr21_adjust_stats_ui
 * Interactive D&D prime-requisite ability score adjustment (2-for-1 trade).
 * ------------------------------------------------------------------------- */
i16 ovr21_adjust_stats_ui(void *reg)
{
    Region *r = (Region *)reg;
    char *items[4];
    u8 choice;
    u8 nitems;
    u8 stat_map[4];
    u8 chosen_up;
    u8 i;
    u8 cls = (u8)r->char_class;

    for (;;) {
        memset(items, 0, sizeof(items));
        items[0] = "Accept";
        nitems = 1;

        if (ovr21_can_raise_stat(s_prime1[cls], r)) {
            stat_map[nitems] = s_prime1[cls];
            items[nitems] = s_stat_names[s_prime1[cls]];
            nitems++;
        }
        if (s_prime2[cls] != -1 && ovr21_can_raise_stat((u8)s_prime2[cls], r)) {
            stat_map[nitems] = (u8)s_prime2[cls];
            items[nitems] = s_stat_names[(u8)s_prime2[cls]];
            nitems++;
        }
        if (nitems == 1) {
            return 1;
        }

        ovr33_card_msg("You may raise a primary ability by trading two points of another ability. Select ability to increase.");
        choice = ovr28_run_menu(items, (i16)nitems, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        if (choice == 1) {
            return 1;
        }

        chosen_up = stat_map[choice - 1];
        ovr33_card_msg("Select ability to adjust downwards by two points.");
        memset(items, 0, sizeof(items));
        items[0] = "Cancel";
        nitems = 1;
        for (i = 0; i < 3; i++) {
            if (r->abilities[i] > 10 && chosen_up != i) {
                stat_map[nitems] = i;
                items[nitems] = s_stat_names[i];
                nitems++;
            }
        }
        choice = ovr28_run_menu(items, (i16)nitems, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        if (choice != 1) {
            r->abilities[chosen_up]++;
            r->abilities[stat_map[choice - 1]] = (u8)(r->abilities[stat_map[choice - 1]] - 2U);
            ovr21_enter_card_mode();
            ovr21_draw_lord_sheet(r);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_pick_alignment_ui
 * Let the player pick Lawful / Neutral / Chaotic alignment.
 * ------------------------------------------------------------------------- */
i16 ovr21_pick_alignment_ui(void *reg)
{
    Region *r = (Region *)reg;
    u8 choice;
    u8 confirm;

    do {
        ovr33_card_msg("Select an alignment.");
        choice = ovr28_run_menu(s_align_names, 3, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        r->alignment = (u8)(choice - 1);
        r->sheet_flags |= 4;
        if (g_world_flag_90e5 != 0) {
            return 1;
        }
        ovr33_card_msg(s_align_desc[choice - 1]);
        confirm = ovr28_run_menu(s_ok_try, 2, NULL, 0);
        if (confirm == 0) {
            return 0;
        }
    } while (confirm != 1);
    return 1;
}

/* -------------------------------------------------------------------------
 * ovr21_pick_gender_ui
 * Let the player pick Male or Female gender.
 * ------------------------------------------------------------------------- */
i16 ovr21_pick_gender_ui(void *reg)
{
    Region *r = (Region *)reg;
    u8 choice;

    ovr33_card_msg("Male or female?");
    choice = ovr28_run_menu(s_sex_names, 2, NULL, 0);
    if (choice != 0) {
        r->gender = (u8)(choice - 1);
    }
    return (choice != 0) ? 1 : 0;
}

/* -------------------------------------------------------------------------
 * ovr21_wisdom_save_mod
 * Standard D&D Rules Cyclopedia ability modifier table (-3..+3).
 * ------------------------------------------------------------------------- */
i8 ovr21_wisdom_save_mod(u8 stat_val)
{
    if (stat_val < 4)  return -3;
    if (stat_val < 6)  return -2;
    if (stat_val < 9)  return -1;
    if (stat_val < 13) return  0;
    if (stat_val < 16) return  1;
    if (stat_val < 18) return  2;
    return 3;
}

/* -------------------------------------------------------------------------
 * ovr21_roll_lord_hp
 * Roll hit points for a lord (level dice + CON modifier, min 1 per level).
 * ------------------------------------------------------------------------- */
void ovr21_roll_lord_hp(void *reg)
{
    Region *r = (Region *)reg;
    int total = 0;
    int i;
    int roll;

    for (i = 0; i < (int)r->level; i++) {
        roll = (int)ovr17_rand_range((u16)s_hd_by_class[(u8)r->char_class]) +
               (int)ovr21_wisdom_save_mod(r->abilities[4]) + 1;
        if (roll < 1) {
            roll = 1;
        }
        total += roll;
    }
    r->cur_hp = (u8)total;
    r->max_hp = (u8)total;
    r->sheet_flags |= 0x10;
}

/* -------------------------------------------------------------------------
 * ovr21_class_to_unit_type
 * Map player class (0..6) to base UnitDef index.
 * ------------------------------------------------------------------------- */
u8 ovr21_class_to_unit_type(u8 cls)
{
    switch (cls) {
    case 0:
    case 1:
    case 2:
    case 3:
        return cls;
    case 4:
        return 0x0A;
    case 5:
        return 0x08;
    case 6:
        return 0x0B;
    default:
        return 0;
    }
}

/* -------------------------------------------------------------------------
 * ovr21_create_lord
 * Full interactive character creation wizard: roll stats, pick class,
 * adjust prime requisites, alignment, gender, name, confirm.
 * ------------------------------------------------------------------------- */
void *ovr21_create_lord(void)
{
    u8 codes[12];
    char *items[11];
    char msg_buf[80];
    Region *reg;
    int i;
    int nitems;
    u16 choice;
    char *name_in;

    ovr11_purge_sound(1);
    ovr13_refresh_minimap_2d();
    reg = (Region *)ovr17_alloc(sizeof(Region));

    do {
        for (;;) {
            memset(reg, 0, sizeof(Region));
            reg->self_idx = 0xFF;

            for (;;) {
                if (g_state_4a12 == 0U) {
                    g_state_4a12 = plat_ticks();
                }
                rng_seed(g_state_4a12);
                ovr21_enter_card_mode();
                ovr21_roll_lord_stats(reg);
                ovr21_draw_lord_sheet(reg);

                codes[0] = 1;
                items[0] = "Reroll";
                codes[1] = 0;
                items[1] = NULL;
                nitems = 2;

                for (i = 0; i < 4; i++) {
                    codes[nitems] = (u8)(i + 2);
                    items[nitems] = g_class_names[i];
                    nitems++;
                }

                codes[nitems] = 6;
                items[nitems] = (reg->abilities[4] >= 9) ? g_class_names[4] : NULL;
                nitems++;

                codes[nitems] = 7;
                items[nitems] = (reg->abilities[1] >= 9) ? g_class_names[5] : NULL;
                nitems++;

                codes[nitems] = 8;
                items[nitems] = (reg->abilities[4] >= 9 && reg->abilities[3] >= 9) ? g_class_names[6] : NULL;
                nitems++;

                ovr33_card_msg("Reroll ability scores, or select the character's class.");
                choice = (u16)ovr28_run_menu(items, (i16)nitems, NULL, 0);
                if (choice != 0) {
                    choice = (u16)codes[choice - 1];
                }
                if (choice == 0) {
                    ovr17_free(reg);
                    return NULL;
                }
                if (choice != 1) {
                    break;
                }
                g_state_4a12 = 0U;
            }

            choice--;
            if (g_difficulty < 2) {
                reg->flags |= 4;
            } else {
                reg->flags |= 6;
            }

            reg->char_class = (i8)(choice - 1);
            reg->unit_type = ovr21_class_to_unit_type((u8)reg->char_class);
            reg->level = 6;
            reg->xp = g_xp_tables[(u8)reg->char_class][reg->level - 1];
            reg->sheet_flags |= 8;
            reg->sheet_flags |= 1;

            if (g_difficulty == 1) {
                reg->gold = 500;
            } else if (g_difficulty == 2) {
                reg->gold = 300;
            } else {
                reg->gold = 100;
            }
            reg->ai_build_grp = 7;
            reg->party_idx = 0xFF;

            ovr21_draw_lord_sheet(reg);
            if (!ovr21_adjust_stats_ui(reg)) {
                break;
            }
            ovr21_roll_lord_hp(reg);

            for (;;) {
                ovr21_draw_lord_sheet(reg);
                if (!ovr21_pick_alignment_ui(reg)) {
                    break;
                }

            pick_gender:
                ovr21_enter_card_mode();
                ovr21_draw_lord_sheet(reg);
                if (ovr21_pick_gender_ui(reg)) {
                    do {
                        ovr21_clear_input_area();
                        ovr33_card_msg("Select the character's name.");
                        while ((name_in = ovr16_prompt_text(NULL, 6, NULL)) == NULL) {
                            if (g_input_cancelled != 0) {
                                if (g_dialog_cancelled == 0) {
                                    goto pick_gender;
                                }
                                ovr17_free(reg);
                                return NULL;
                            }
                            ovr21_clear_input_area();
                            ovr33_card_msg("Please type your character's name. Esc go back.");
                        }

                        ovr33_card_msg("");
                        strncpy(reg->name, name_in, 0x27);
                        reg->name[0x27] = '\0';
                        ovr17_free(name_in);

                        ovr33_card_msg(ovr17_vsprintf_ret(msg_buf, "Keep %s.", reg->name));
                        choice = (u16)ovr28_run_menu(s_keep_disc, 2, NULL, 0);
                        if (choice != 0) {
                            if (choice != 2) {
                                reg->sheet_flags |= 2;
                                ovr21_enter_card_mode();
                                ovr21_draw_lord_sheet(reg);
                                g_state_4a12 = 0U;
                                return reg;
                            }
                            break;
                        }
                    } while (g_dialog_cancelled == 0);
                    ovr17_free(reg);
                    return NULL;
                }
                if (g_dialog_cancelled != 0) {
                    ovr17_free(reg);
                    return NULL;
                }
            }
            if (g_dialog_cancelled != 0) {
                ovr17_free(reg);
                return NULL;
            }
        }
    } while (g_dialog_cancelled == 0);

    ovr17_free(reg);
    return NULL;
}

/* -------------------------------------------------------------------------
 * ovr21_click_lord_row
 * Open the leader status screen when clicking a lord slot in the sidebar.
 * ------------------------------------------------------------------------- */
void ovr21_click_lord_row(u8 reg_idx)
{
    ovr14_main_menu();
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_midi_loop_track = -1;
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;
    g_vga_fb = g_screen_fb;
    ovr21_show_leader(reg_idx);
    if (g_force_exit_card == 0) {
        ovr33_close_card();
        ovr41_redraw_all();
    }
}

/* -------------------------------------------------------------------------
 * ovr21_overview
 * Handle clicking the Stronghold / Kingdom button: inspect lord at cursor
 * or create/place a new stronghold leader.
 * ------------------------------------------------------------------------- */
void ovr21_overview(void)
{
    int i;
    Region *reg;
    u16 choice;

    ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, g_screen_fb);
    ovr14_main_menu();
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_midi_loop_track = -1;
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;
    g_vga_fb = g_screen_fb;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        reg = g_temp_allocs[i];
        if (reg->is_active != 0 &&
            reg->castle_x == g_map_seed_y &&
            reg->castle_y == g_map_seed_x) {
            if (g_debug_level_up != 0) {
                reg->gold = (i32)((u32)reg->gold + 10000U);
                g_debug_level_up = 0;
            }
            ovr21_show_leader((u8)i);
            ovr33_close_card();
            ovr41_redraw_all();
            return;
        }
    }

    ovr33_draw_card_bg();
    if (g_world_flag_90e4 == 0) {
        if (g_world_flag_90e5 >= g_world_flag_90e3) {
            ovr41_redraw_all();
            return;
        }
        reg = (Region *)ovr21_create_lord();
        if (reg == NULL) {
            ovr33_close_card();
            ovr41_redraw_all();
            return;
        }
        i = 0;
        while (i < (int)g_temp_alloc_count && g_temp_allocs[i]->sheet_flags != 0) {
            i++;
        }
        if (i < (int)g_temp_alloc_count) {
            g_world_flag_90e4 = (u8)(i + 1);
            ovr17_free(g_temp_allocs[g_world_flag_90e4 - 1]);
        } else {
            if (g_temp_alloc_count >= 80) {
                fatal_error(0x1D);
            }
            g_world_flag_90e4 = (u8)(g_temp_alloc_count + 1);
            g_temp_alloc_count = g_world_flag_90e4;
        }
        reg->sheet_flags |= 0x40;
        reg->self_idx = (u8)(g_world_flag_90e4 - 1);
        g_temp_allocs[g_world_flag_90e4 - 1] = reg;
        if (g_world_flag_90e5 == 0) {
            reg->castle_rank = 1;
        }
        g_world_flag_90e5++;
    } else {
        ovr21_enter_card_mode();
        reg = g_temp_allocs[g_world_flag_90e4 - 1];
        ovr21_draw_lord_sheet(reg);
    }

    ovr33_card_msg(ovr17_fmt_temp("Place %s here.", reg->name));
    choice = (u16)ovr28_run_menu(s_place_cont, 2, NULL, 0);
    if (choice == 1) {
        if (g_world_flag_90e5 == 1) {
            ovr18_place_stronghold(2);
        } else {
            ovr18_place_stronghold(1);
        }
        ovr41_redraw_all();
    } else {
        ovr33_close_card();
        ovr41_redraw_all();
    }
}

/* -------------------------------------------------------------------------
 * ovr21_find_player_region
 * Return region index of the primary player stronghold (reg->castle_rank != 0),
 * or 0xFF if none exists.
 * ------------------------------------------------------------------------- */
u8 ovr21_find_player_region(void)
{
    u8 i;

    for (i = 0; i < g_temp_alloc_count; i++) {
        if (g_temp_allocs[i]->castle_rank != 0) {
            return i;
        }
    }
    return 0xFF;
}

/* -------------------------------------------------------------------------
 * ovr21_find_next_leader
 * Find the next active non-capital leader of the same side after cur_reg.
 * ------------------------------------------------------------------------- */
u8 ovr21_find_next_leader(u8 cur_reg)
{
    u8 preg = ovr21_find_player_region();
    u8 side = g_temp_allocs[cur_reg]->side;
    u8 i = cur_reg;

    do {
        if (i < g_temp_alloc_count && i != preg && i != cur_reg &&
            g_temp_allocs[i]->is_active != 0 && g_temp_allocs[i]->side == side) {
            return i;
        }
        i++;
        if (i >= g_temp_alloc_count) {
            i = 0;
        }
    } while (i != cur_reg);
    return 0xFF;
}

/* -------------------------------------------------------------------------
 * ovr21_show_leader
 * Interactive leader status screen: Next Leader, Auto-build toggle,
 * Census, Property, Total Census, All Property, Help, Done.
 * ------------------------------------------------------------------------- */
void ovr21_show_leader(u8 reg_idx)
{
    char *items[10];
    char prompt_buf[400];
    char name_buf[100];
    u8 played_snd;
    u8 stay;
    u8 choice;
    u8 codes[10];
    Region *reg;
    u8 custom_prompt;
    u8 preg;
    u16 pop;
    int nitems;

    ovr13_refresh_minimap_2d();
    pop = ovr21_get_popularity();
    ovr33_draw_card_bg();
    g_saved_map_y = g_map_seed_y;
    g_saved_map_x = g_map_seed_x;
    played_snd = 0;
    g_force_exit_card = 0;
    custom_prompt = 0;

    do {
        ovr21_enter_card_mode();
        reg = g_temp_allocs[reg_idx];
        if (reg->side == 0) {
            g_map_seed_y = reg->castle_x;
            g_map_seed_x = reg->castle_y;
        } else {
            g_map_seed_y = g_saved_map_y;
            g_map_seed_x = g_saved_map_x;
        }

        g_unit_filter_reg = (i8)reg_idx;
        g_unit_filter_mode = (i8)0xFE;
        ovr13_refresh_minimap_2d();
        g_unit_filter_reg = -1;
        g_unit_filter_mode = -1;

        ovr21_draw_lord_sheet(reg);
        preg = ovr21_find_player_region();

        if (custom_prompt == 0) {
            if (preg == reg_idx) {
                if ((u8)g_state_6a88 == 0) {
                    ovr17_vsprintf_ret(prompt_buf, "Year %d. %s",
                                       (int)(g_world_state_91e4 + 1),
                                       s_align_desc[reg->alignment]);
                } else {
                    ovr17_vsprintf_ret(prompt_buf, "Year %d. This leader %s",
                                       (int)(g_world_state_91e4 + 1),
                                       s_align_win[reg->alignment]);
                }
            } else {
                prompt_buf[0] = '\0';
            }
        }

        nitems = 0;
        if (reg->side == 0 && preg != 0xFF && preg != reg_idx) {
            items[nitems] = g_castle_titles[g_temp_allocs[preg]->castle_rank][g_temp_allocs[preg]->gender];
        } else {
            items[nitems] = NULL;
        }
        codes[nitems++] = 2;

        if (reg->side == 0 && ovr21_find_next_leader(reg_idx) != 0xFF) {
            items[nitems] = "Next Leader";
        } else {
            items[nitems] = NULL;
        }
        codes[nitems++] = 3;

        if (reg->side == 0) {
            if ((reg->flags & 2) == 0) {
                items[nitems] = "Auto-build    \x7f";
            } else {
                items[nitems] = "Auto-build";
            }
            codes[nitems++] = 8;

            items[nitems] = "Census";
            codes[nitems++] = 4;

            items[nitems] = "Property";
            codes[nitems++] = 5;
        }

        if (reg->side == 0 && preg == reg_idx) {
            items[nitems] = "Total Census";
            codes[nitems++] = 6;

            items[nitems] = "All Property";
            codes[nitems++] = 7;
        }

        items[nitems] = "Help";
        codes[nitems++] = 10;

        items[nitems] = "Done";
        codes[nitems++] = 1;

        if (reg->side == 0 && played_snd == 0) {
            if ((int)ovr37_needed_popularity() <= (int)pop) {
                g_menu_open_snd = 0x41;
            } else if ((int)pop <= 30) {
                g_menu_open_snd = 0x5B;
            } else {
                g_menu_open_snd = 0x3C;
            }
            g_dig_loop_track = 0x3C;
            played_snd = 1;
        }

        choice = ovr28_run_menu(items, (i16)nitems, prompt_buf, 0);
        if (choice != 0) {
            choice = codes[choice - 1];
        }

        stay = 0;
        custom_prompt = 0;

        switch (choice) {
        case 2:
            reg_idx = preg;
            stay = 1;
            break;

        case 3:
            reg_idx = ovr21_find_next_leader(reg_idx);
            stay = 1;
            break;

        case 4:
            ovr21_show_census(reg_idx);
            if (g_force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 5:
            ovr21_show_property(reg_idx);
            if (g_force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 6:
            ovr21_show_census(0xFF);
            if (g_force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 7:
            ovr21_show_property(0xFF);
            if (g_force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 8:
            reg->flags ^= 2;
            if ((reg->flags & 2) == 0) {
                ovr17_vsprintf_ret(prompt_buf, "%s will now build homes automatically.",
                                   ovr15_format_lord_name(name_buf, reg));
            } else {
                ovr17_vsprintf_ret(prompt_buf, "%s will no longer build houses automatically.",
                                   ovr15_format_lord_name(name_buf, reg));
            }
            custom_prompt = 1;
            stay = 1;
            break;

        case 10:
            ovr50_help_menu();
            stay = 1;
            break;

        default:
            break;
        }
    } while (stay != 0);

    if (g_force_exit_card == 0) {
        g_map_seed_y = g_saved_map_y;
        g_map_seed_x = g_saved_map_x;
        ovr13_refresh_minimap_2d();
        ovr11_stop_all();
    }
}

/* -------------------------------------------------------------------------
 * ovr21_fmt_commas
 * Format signed 32-bit integer into buf with thousands commas.
 * ------------------------------------------------------------------------- */
char *ovr21_fmt_commas(char *buf, u32 val)
{
    i32 sv = (i32)val;
    u32 mag;
    int neg;
    size_t len;

    if (sv < 0) {
        neg = 1;
        mag = (u32)(-(int64_t)sv);
    } else {
        neg = 0;
        mag = (u32)sv;
    }

    buf[0] = (char)((mag % 10U) + '0');
    buf[1] = '\0';

    while ((mag / 10U) != 0U) {
        len = strlen(buf);
        if ((len & 3U) == 3U) {
            memmove(buf + 1, buf, len + 1);
            buf[0] = ',';
            len++;
        }
        memmove(buf + 1, buf, len + 1);
        mag /= 10U;
        buf[0] = (char)((mag % 10U) + '0');
    }

    if (neg) {
        len = strlen(buf);
        memmove(buf + 1, buf, len + 1);
        buf[0] = '-';
    }
    return buf;
}

/* -------------------------------------------------------------------------
 * ovr21_count_units_band
 * Count units and total headcount in [min_lvl..max_lvl] for reg_idx (or -1).
 * ------------------------------------------------------------------------- */
void ovr21_count_units_band(char reg_idx, u8 min_lvl, u8 max_lvl,
                            i16 *out_units, i16 *out_pop)
{
    u16 i;
    Unit *u;

    *out_units = 0;
    *out_pop = 0;

    for (i = 0; i < g_unit_count; i++) {
        u = &g_units[i];
        if ((i8)reg_idx == -1) {
            if (g_unit_defs[u->unit_type].stats[0] == 0 &&
                u->level >= min_lvl && u->level <= max_lvl) {
                (*out_units)++;
                *out_pop = (i16)(*out_pop + (i16)u->count);
            }
        } else {
            if (u->region_idx == (u8)reg_idx &&
                u->level >= min_lvl && u->level <= max_lvl) {
                (*out_units)++;
                *out_pop = (i16)(*out_pop + (i16)u->count);
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_count_bldg_group
 * Count completed and under-construction buildings by group and tier (1..3).
 * ------------------------------------------------------------------------- */
i16 ovr21_count_bldg_group(char reg_idx, u8 grp,
                           i16 *l1, i16 *l2, i16 *l3,
                           i16 *btot, i16 *bl1, i16 *bl2, i16 *bl3)
{
    i16 total = 0;
    u16 i;
    TileDef *td;
    u8 bid;
    u8 tier;

    *l1 = 0;
    *l2 = 0;
    *l3 = 0;
    *btot = 0;
    *bl1 = 0;
    *bl2 = 0;
    *bl3 = 0;

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        td = &g_tile_defs[i];
        if ((i8)reg_idx == -1) {
            if (td->region_idx != 0xFF && g_temp_allocs[td->region_idx]->side == 0) {
                bid = td->bldg_id;
                if (g_bldg_defs[bid].props[23] == grp) {
                    total++;
                    tier = g_bldg_defs[bid].props[21];
                    if (tier == 1)      (*l1)++;
                    else if (tier == 2) (*l2)++;
                    else if (tier == 3) (*l3)++;
                }
            }
        } else {
            if (td->region_idx == (u8)reg_idx) {
                bid = td->bldg_id;
                if (g_bldg_defs[bid].props[23] == grp) {
                    total++;
                    tier = g_bldg_defs[bid].props[21];
                    if (tier == 1)      (*l1)++;
                    else if (tier == 2) (*l2)++;
                    else if (tier == 3) (*l3)++;
                }
            }
        }
    }

    for (i = 0; i < g_world_flag_91df; i++) {
        if (g_build_queue[i].region_idx == (u8)reg_idx) {
            bid = g_build_queue[i].bldg_id;
            if (g_bldg_defs[bid].props[23] == grp) {
                (*btot)++;
                tier = g_bldg_defs[bid].props[21];
                if (tier == 1)      (*bl1)++;
                else if (tier == 2) (*bl2)++;
                else if (tier == 3) (*bl3)++;
            }
        }
    }

    *l1 = (i16)(*l1 - *bl2);
    *l2 = (i16)(*l2 - *bl3);
    return (i16)(total - (*bl2 + *bl3));
}

/* -------------------------------------------------------------------------
 * ovr21_show_property
 * Display 3-page property summary and interactive building-type highlight.
 * ------------------------------------------------------------------------- */
void ovr21_show_property(u8 reg_idx)
{
    char *items[35];
    char hdr_buf[80];
    char num_buf[80];
    u8 page;
    u8 choice;
    i16 total;
    i16 c1, c2, c3;
    i16 btot, b1, b2, b3;
    int base;
    int i;
    Region *reg;

    for (i = 0; i < 5; i++) {
        items[i] = s_prop_fixed[i];
    }
    for (i = 0; i < 30; i++) {
        items[5 + i] = s_prop_groups[i].label;
    }

    choice = 2;
    ovr21_enter_card_mode();
    page = 0;

    do {
        if (choice == 2 || choice == 3 || choice == 4) {
            if (g_card_mode == 0) {
                ovr21_enter_card_mode();
            } else {
                ovr06_blit(g_res_8b85, 0, 0, &g_screen_rect, 16, 0);
            }

            g_text_y = 0x0C;
            g_text_x = 0x11;
            if (reg_idx == 0xFF) {
                ovr02_draw_clipped("All property.", g_font_2, 222, 0x50);
            } else {
                reg = g_temp_allocs[reg_idx];
                ovr02_draw_clipped(
                    ovr17_vsprintf_ret(hdr_buf, "Buildings belonging to %s%s",
                                       ovr21_get_lord_title(reg),
                                       ovr45_fit_text(num_buf, reg->name, g_font_2, 105, 3)),
                    g_font_2, 222, 0x50);
            }

            g_text_y = (u16)(g_text_y + 12U);
            g_text_x = 0x11;
            ovr02_draw_clipped("Buildings", g_font_2, 222, 0xE0);
            ovr21_draw_rjust_col("Total",   100, 0xE0);
            ovr21_draw_rjust_col("Level 1", 140, 0xE0);
            ovr21_draw_rjust_col("Level 2", 180, 0xE0);
            ovr21_draw_rjust_col("Level 3", 220, 0xE0);
            g_text_y = (u16)(g_text_y + 12U);

            if (choice == 4)      base = 26;
            else if (choice == 3) base = 13;
            else                  base = 0;

            for (i = 0; i < 13; i++) {
                if (base + i < 30) {
                    g_text_x = 0x11;
                    ovr02_draw_clipped(s_prop_groups[base + i].label, g_font_2, 222, 0xE0);
                    total = ovr21_count_bldg_group((char)reg_idx,
                                                   s_prop_groups[base + i].group_id,
                                                   &c1, &c2, &c3, &btot, &b1, &b2, &b3);
                    if (btot == 0) {
                        ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (u32)(i32)total), 100);
                    } else {
                        ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", (int)total, (int)btot), 100);
                    }
                    if (s_prop_groups[base + i].has_levels != 0) {
                        if (b1 == 0) {
                            ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (u32)(i32)c1), 140);
                        } else {
                            ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", (int)c1, (int)b1), 140);
                        }
                        if (b2 == 0) {
                            ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (u32)(i32)c2), 180);
                        } else {
                            ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", (int)c2, (int)b2), 180);
                        }
                        if (b3 == 0) {
                            ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (u32)(i32)c3), 220);
                        } else {
                            ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", (int)c3, (int)b3), 220);
                        }
                    }
                    g_text_y = (u16)(g_text_y + 12U);
                }
            }
            plat_video_present();
        } else if (choice == 5) {
            ovr21_highlight_property((char)reg_idx, 0xFE);
            g_menu_allow_map_click = 1;
        } else {
            ovr21_highlight_property((char)reg_idx, (i16)s_prop_groups[choice - 6].group_id);
            g_menu_allow_map_click = 1;
        }

        g_dig_loop_track = 0x3C;
        choice = ovr28_run_paged_menu(items, 35, NULL, &page);
        g_menu_allow_map_click = 0;
    } while (choice != 0 && choice != 1 && choice != 0xFE);

    if (g_card_mode == 0 && choice != 0xFE) {
        ovr21_enter_card_mode();
    }
    if (choice == 0xFE) {
        g_force_exit_card = 1;
    }
}

/* -------------------------------------------------------------------------
 * ovr21_highlight_property
 * Highlight buildings of group `grp` (or 0xFE = damaged) on the overview map.
 * ------------------------------------------------------------------------- */
void ovr21_highlight_property(char reg_idx, i16 grp)
{
    char msg_buf[256];
    i16 saved_x;
    i16 saved_y;
    int i;

    g_bldg_filter_type = (i8)grp;
    g_bldg_filter_reg = (i8)reg_idx;
    if (g_card_mode != 0) {
        ovr33_close_card();
    }

    saved_y = g_map_seed_y;
    saved_x = g_map_seed_x;
    g_map_seed_y = g_saved_map_y;
    g_map_seed_x = g_saved_map_x;
    ovr13_draw_overview_map();
    g_map_seed_y = saved_y;
    g_map_seed_x = saved_x;

    g_bldg_filter_type = -1;
    g_bldg_filter_reg = -1;

    if (grp == 0xFE) {
        if ((i8)reg_idx == -1) {
            ovr02_show_msg_vga("The damaged structures belonging to all leaders are highlighted in red.");
        } else {
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(msg_buf,
                                   "The damaged structures belonging to %s the %s are highlighted in red.",
                                   g_temp_allocs[(u8)reg_idx]->name,
                                   ovr22_get_region_class_name((u8)reg_idx)));
        }
    } else {
        i = 0;
        while (i < 30 && (int)s_prop_groups[i].group_id != (int)grp) {
            i++;
        }
        if (i != 30) {
            if ((i8)reg_idx == -1) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(msg_buf,
                                       "The %s belonging to all leaders are highlighted in red.",
                                       s_prop_groups[i].label));
            } else {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(msg_buf,
                                       "The %s belonging to %s the %s are highlighted in red.",
                                       s_prop_groups[i].label,
                                       g_temp_allocs[(u8)reg_idx]->name,
                                       ovr22_get_region_class_name((u8)reg_idx)));
            }
        }
    }
    plat_video_present();
}

/* -------------------------------------------------------------------------
 * ovr21_show_census
 * Display level-band census summary and interactive unit map filter.
 * ------------------------------------------------------------------------- */
void ovr21_show_census(u8 reg_idx)
{
    char fit_buf[120];
    char line_buf[120];
    char *items[16];
    u8 page;
    u8 choice;
    u8 is_demi;
    u8 nbands;
    int nitems;
    int i;
    i16 u_cnt;
    i16 pop_cnt;
    i16 w;
    Region *reg;
    char *band_lbl;

    is_demi = 0;
    if (reg_idx == 0xFF) {
        nbands = 12;
    } else if (g_temp_allocs[reg_idx]->char_class == -1) {
        nbands = 12;
    } else {
        u8 cls = (u8)g_temp_allocs[reg_idx]->char_class;
        nbands = s_band_counts[cls];
        if (cls > 3) {
            is_demi = 1;
        }
    }

    items[0] = "Done";
    items[1] = "Summary";
    items[2] = "All levels";
    nitems = 3;
    for (i = 0; i < (int)nbands; i++) {
        if (i < 5 || is_demi == 0) {
            items[nitems] = s_std_bands[i];
        } else {
            u8 cls = (u8)g_temp_allocs[reg_idx]->char_class;
            items[nitems] = s_demi_bands[cls - 4][i - 5];
        }
        nitems++;
    }

    choice = 2;
    ovr21_enter_card_mode();
    page = 0;

    do {
        if (choice == 2) {
            if (g_card_mode == 0) {
                ovr21_enter_card_mode();
            }
            g_text_y = 0x0C;
            g_text_x = 0x11;
            if (reg_idx == 0xFF) {
                ovr02_draw_clipped("Total population.", g_font_2, 222, 0x50);
            } else {
                reg = g_temp_allocs[reg_idx];
                ovr02_draw_clipped(
                    ovr17_vsprintf_ret(line_buf, "%s population, loyal to %s%s",
                                       g_class_names[(u8)reg->char_class],
                                       ovr21_get_lord_title(reg),
                                       ovr45_fit_text(fit_buf, reg->name, g_font_2, 75, 3)),
                    g_font_2, 222, 0x50);
            }

            g_text_y = (u16)(g_text_y + 12U);
            w = ovr02_measure_str("UNITS", g_font_2);
            g_text_x = (u16)(0x89 - w);
            ovr02_draw_clipped("UNITS", g_font_2, 222, 0xE0);
            w = ovr02_measure_str("POPULATION", g_font_2);
            g_text_x = (u16)(0xD4 - w);
            ovr02_draw_clipped("POPULATION", g_font_2, 222, 0xE0);
            g_text_y = (u16)(g_text_y + 12U);

            for (i = 0; i < (int)nbands; i++) {
                g_text_x = 0x11;
                if (i < 5 || is_demi == 0) {
                    band_lbl = s_std_bands[i];
                } else {
                    u8 cls = (u8)g_temp_allocs[reg_idx]->char_class;
                    band_lbl = s_demi_bands[cls - 4][i - 5];
                }
                ovr02_draw_clipped(band_lbl, g_font_2, 319, 0xE0);

                ovr21_count_units_band((char)reg_idx, s_band_min[i], s_band_max[i],
                                       &u_cnt, &pop_cnt);
                ovr17_vsprintf_ret(line_buf, "%d", (int)u_cnt);
                w = ovr02_measure_str(line_buf, g_font_2);
                g_text_x = (u16)(0x89 - w);
                ovr02_draw_clipped(line_buf, g_font_2, 222, 0x50);

                ovr17_vsprintf_ret(line_buf, "%d", (int)pop_cnt);
                w = ovr02_measure_str(line_buf, g_font_2);
                g_text_x = (u16)(0xD4 - w);
                ovr02_draw_clipped(line_buf, g_font_2, 222, 0x50);

                g_text_y = (u16)(g_text_y + 12U);
            }
            plat_video_present();
        } else if (choice == 3) {
            g_menu_allow_map_click = 1;
            ovr21_highlight_census((char)reg_idx, 0xFE, items[choice - 1]);
        } else {
            g_menu_allow_map_click = 1;
            ovr21_highlight_census((char)reg_idx, (i16)((int)choice - 4), items[choice - 1]);
        }

        g_dig_loop_track = 0x3C;
        choice = ovr28_run_paged_menu(items, (i16)nitems, NULL, &page);
        g_menu_allow_map_click = 0;
    } while (choice != 0 && choice != 1 && choice != 0xFE);

    if (choice == 0xFE) {
        g_force_exit_card = 1;
    }
}

/* -------------------------------------------------------------------------
 * ovr21_highlight_census
 * Filter and display units matching band (0xFE = all) on the overview map.
 * ------------------------------------------------------------------------- */
void ovr21_highlight_census(char reg_idx, i16 band, char *label)
{
    char msg_buf[256];
    i16 saved_x;
    i16 saved_y;

    g_unit_filter_mode = (i8)band;
    g_unit_filter_reg = (i8)reg_idx;
    if (g_card_mode != 0) {
        ovr33_close_card();
    }

    saved_y = g_map_seed_y;
    saved_x = g_map_seed_x;
    g_map_seed_y = g_saved_map_y;
    g_map_seed_x = g_saved_map_x;
    ovr13_draw_overview_map();
    g_map_seed_y = saved_y;
    g_map_seed_x = saved_x;

    g_unit_filter_mode = -1;
    g_unit_filter_reg = -1;

    if (band == 0xFE) {
        if ((i8)reg_idx == -1) {
            ovr02_show_msg_vga("All units are displayed.");
        } else {
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(msg_buf,
                                   "All units loyal to %s the %s are displayed.",
                                   g_temp_allocs[(u8)reg_idx]->name,
                                   ovr22_get_region_class_name((u8)reg_idx)));
        }
    } else if ((i8)reg_idx == -1) {
        ovr02_show_msg_vga(
            ovr17_vsprintf_ret(msg_buf, "Only units of %s are displayed.", label));
    } else {
        ovr02_show_msg_vga(
            ovr17_vsprintf_ret(msg_buf,
                               "Only units of %s loyal to %s the %s are displayed.",
                               label,
                               g_temp_allocs[(u8)reg_idx]->name,
                               ovr22_get_region_class_name((u8)reg_idx)));
    }
    plat_video_present();
}
