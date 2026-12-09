/*
 * src/ovr21.c - Overlay 21: Kingdom overview, character creation, lord sheet,
 *                           property summary, and census browser
 *
 * Reconstructed from STRONG.EXE OVR_21 (13,414 bytes, 34 functions).
 * Compiled with Borland C++ 3.1 (-ml -2 -Y -G).
 */

#include <string.h>
#include "strong.h"
#include "globals.h"

#define REG_PTR(idx)  ((byte far *)g_temp_allocs[(byte)(idx)])
#define TILE_PTR(idx) ((byte far *)g_tile_defs + (word)(idx) * 9U)
#define UNIT_PTR(idx) ((byte far *)g_units + (word)(idx) * 0x37U)
#define COMMON_FUND   (*(long far *)&g_state_8991)

typedef struct {
    byte      group_id;
    byte      has_levels;
    char far *label;
} PropGroupInfo;

static char far *s_align_names[3] = { "Lawful", "Neutral", "Chaotic" };
static char far *s_sex_names[2]   = { "Male", "Female" };
static char far *s_stat_names[6]  = { "STR", "INT", "WIS", "DEX", "CON", "CHA" };

static char far *s_class_titles[7][2] = {
    { "Lord ",         "Lady "         },
    { "Wizard ",       "Maga "         },
    { "Patriarch ",    "Matriarch "    },
    { "Master Thief ", "Master Thief " },
    { "Dwarf Lord ",   "Dwarf Lady "   },
    { "Lord Wizard ",  "Lady Maga "    },
    { "Sheriff ",      "Sheriff "      }
};

static byte        s_prime1[7]      = { 0, 1, 2, 3, 0, 0, 0 };
static signed char s_prime2[7]      = { -1, -1, -1, -1, -1, 1, 3 };
static byte        s_hd_by_class[7] = { 8, 4, 6, 4, 8, 6, 6 };

static char far *s_align_desc[3] = {
    "A LAWFUL leader must achieve the rank of EMPEROR.",
    "A NEUTRAL leader must destroy all enemies and achieve the rank of EMPEROR.",
    "A CHAOTIC leader must destroy all enemies."
};

static char far *s_align_win[3] = {
    "has achieved the rank of EMPEROR.  Congratulations!",
    "has destroyed all enemies and has achieved EMPEROR. Congratulations!",
    "has destroyed all enemies.  Congratulations!"
};

static char far *s_ok_try[2]     = { "OK", "Try Again" };
static char far *s_keep_disc[2]  = { "Keep", "Discard" };
static char far *s_place_cont[2] = { "Place", "Continue" };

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

static char far *s_prop_fixed[5] = {
    "Done", "Summary 1", "Summary 2", "Summary 3", "Damage"
};

static byte s_band_min[12] = { 0, 2, 3, 4, 5,  6, 11, 16, 20, 26, 31,  36 };
static byte s_band_max[12] = { 1, 2, 3, 4, 5, 10, 15, 20, 25, 30, 35, 255 };

static char far *s_std_bands[12] = {
    "level 1",      "level 2",      "level 3",      "level 4",
    "level 5",      "levels 6-10",  "levels 11-15", "levels 16-20",
    "levels 20-25", "levels 26-30", "levels 31-35", "level 36"
};

static char far *s_demi_bands[3][4] = {
    { "levels 6-10", "levels 11-12f", "levels 12g-12k", "levels 12l-12m" },
    { "levels 6-10c", "levels 10d-10h", "levels 10i- 10m", NULL },
    { "levels 6-8c",  "levels 8d-8h",   "levels 8i-8k",   NULL }
};

static byte s_band_counts[7] = { 12, 12, 12, 12, 9, 8, 8 };

/* -------------------------------------------------------------------------
 * ovr21_reset_kingdom_ui @ 4b98:0000 (thunk 09)
 * Rebuild the 5-slot active-party region mapping table g_party_exists[5].
 * ------------------------------------------------------------------------- */
void far ovr21_reset_kingdom_ui(void)
{
    int i;
    byte far *reg;

    for (i = 0; i < 5; i++) {
        g_party_exists[i] = -1;
    }
    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] != 0 && (signed char)reg[0x89] != -1) {
            g_party_exists[reg[0x89]] = (signed char)i;
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_enter_card_mode @ 4b98:0081 (thunk 08)
 * Draw the parchment card backdrop and load its palette onto the VGA screen.
 * ------------------------------------------------------------------------- */
void far ovr21_enter_card_mode(void)
{
    byte pal[768];
    void far *pal_src;

    g_bar_state_9016 = 0xFF;
    g_card_mode = 1;
    pal_src = ovr17_load_res(g_res_926c[6]);
    ovr37_unpack_palette(pal_src, pal);
    ovr00_fill_rect(12, 7, 222, 150, 0xEC, VGA_SEG);
    ovr00_set_palette(pal);
    ovr06_blit(g_res_8b85, 0, 0, &g_screen_rect, 16, 0);
    ovr06_blit(g_res_929c[2], 0, 0, &g_screen_rect, 16, 0);
    ovr06_blit(g_res_929c[1], 0, 0, &g_screen_rect, 16, 0);
}

/* -------------------------------------------------------------------------
 * ovr21_clear_input_area @ 4b98:0166
 * Redraw the lower parchment area for name input prompts.
 * ------------------------------------------------------------------------- */
void far ovr21_clear_input_area(void)
{
    RectSeg clip;

    clip.x1 = 12;
    clip.y1 = 99;
    clip.x2 = 222;
    clip.y2 = 150;
    clip.seg = VGA_SEG;
    ovr06_blit(g_res_8b85, 0, 0, &clip, 16, 0);
}

/* -------------------------------------------------------------------------
 * ovr21_roll_dice @ 4b98:01a3 (thunk 11)
 * Roll `num` dice each with `sides` faces (1..sides).
 * ------------------------------------------------------------------------- */
byte far ovr21_roll_dice(int num, int sides)
{
    byte total = 0;
    byte n = (byte)num;

    while (n != 0) {
        total = (byte)(total + ovr17_rand_range((word)(byte)sides) + 1);
        n--;
    }
    return total;
}

/* -------------------------------------------------------------------------
 * ovr21_roll_lord_stats @ 4b98:01d4 (thunk 01)
 * Roll 6 ability scores (3d6 + rand(4), clamped to 18) for a lord record.
 * ------------------------------------------------------------------------- */
void far ovr21_roll_lord_stats(void far *reg)
{
    byte far *r = (byte far *)reg;
    byte i;
    byte val;

    for (i = 0; i < 6; i++) {
        val = (byte)(ovr21_roll_dice(3, 6) + (byte)ovr17_rand_range(4));
        if (val > 18) {
            val = 18;
        }
        r[0x29 + i] = val;
    }
    r[0x28] |= 0x20;
}

/* -------------------------------------------------------------------------
 * ovr21_ordinal_suffix @ 4b98:023a (thunk 02)
 * Return English ordinal suffix ("st", "nd", "rd", "th") for number n.
 * ------------------------------------------------------------------------- */
char far * far ovr21_ordinal_suffix(byte n)
{
    int v = (int)n;
    int m = v % 10;

    if (m == 1 && v != 11) return "st";
    if (m == 2 && v != 12) return "nd";
    if (m == 3 && v != 13) return "rd";
    return "th";
}

/* -------------------------------------------------------------------------
 * ovr21_capped_lord_lvl @ 4b98:029d
 * Return lord's display level capped at demihuman maximums (D=12, E=10, H=8).
 * ------------------------------------------------------------------------- */
byte far ovr21_capped_lord_lvl(void far *reg)
{
    byte far *r = (byte far *)reg;
    byte cls = r[0x2F];
    byte lvl = r[0x30];

    if (cls == 4 && lvl > 12) return 12;
    if (cls == 5 && lvl > 10) return 10;
    if (cls == 6 && lvl > 8)  return 8;
    return lvl;
}

/* -------------------------------------------------------------------------
 * ovr21_lord_has_rank @ 4b98:02f1
 * Return 1 if demihuman lord has reached attack-rank letters.
 * ------------------------------------------------------------------------- */
byte far ovr21_lord_has_rank(void far *reg)
{
    byte far *r = (byte far *)reg;
    byte cls = r[0x2F];
    byte lvl = r[0x30];

    if (cls == 4 && lvl >= 12) return 1;
    if (cls == 5 && lvl >= 10) return 1;
    if (cls == 6 && lvl >= 8)  return 1;
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr21_lord_rank_letter @ 4b98:0340
 * Return demihuman attack-rank letter ('C'..'M'), or '0' if not applicable.
 * ------------------------------------------------------------------------- */
char far ovr21_lord_rank_letter(void far *reg)
{
    byte far *r = (byte far *)reg;
    byte cls = r[0x2F];
    byte lvl = r[0x30];

    if (cls == 4 && lvl >= 12) return (char)(lvl + '7');
    if (cls == 5 && lvl >= 10) return (char)(lvl + '9');
    if (cls == 6 && lvl >= 8)  return (char)(lvl + '9');
    return '0';
}

/* -------------------------------------------------------------------------
 * ovr21_get_lord_title @ 4b98:03a4 (thunk 05)
 * Return noble/class title prefix string for a lord record.
 * ------------------------------------------------------------------------- */
char far * far ovr21_get_lord_title(void far *reg)
{
    byte far *r = (byte far *)reg;
    signed char cls = (signed char)r[0x2F];

    if (cls == -1) {
        return "";
    }
    if (r[0x86] == 0) {
        if (r[0x30] < 9 && (cls != 6 || r[0x30] < 8)) {
            return "";
        }
        return s_class_titles[(byte)cls][r[0x34]];
    }
    return g_castle_titles[r[0x86]][r[0x34]];
}

/* -------------------------------------------------------------------------
 * ovr21_get_popularity @ 4b98:044e (thunk 06)
 * Average popularity (reg+0x84) across all active player regions.
 * ------------------------------------------------------------------------- */
word far ovr21_get_popularity(void)
{
    word sum = 0;
    byte count = 0;
    int i;
    byte far *r;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        r = REG_PTR(i);
        if (r[0x3D] != 0 && r[0x3F] == 0) {
            sum += (word)r[0x84];
            count++;
        }
    }
    if (count != 0) {
        sum /= (word)count;
    }
    return sum;
}

/* -------------------------------------------------------------------------
 * ovr21_draw_rjust @ 4b98:04c6
 * Draw right-justified text in color 0x50 at g_text_y ending at right_x.
 * ------------------------------------------------------------------------- */
void far ovr21_draw_rjust(char far *str, int right_x)
{
    int w = ovr02_measure_str(str, g_font_2);
    g_text_x = (word)(right_x - w);
    ovr02_draw_clipped(str, g_font_2, 222, 0x50);
}

/* -------------------------------------------------------------------------
 * ovr21_draw_rjust_col @ 4b98:0519
 * Draw right-justified text in custom color at g_text_y ending at right_x.
 * ------------------------------------------------------------------------- */
void far ovr21_draw_rjust_col(char far *str, int right_x, byte color)
{
    int w = ovr02_measure_str(str, g_font_2);
    g_text_x = (word)(right_x - w);
    ovr02_draw_clipped(str, g_font_2, 222, color);
}

/* -------------------------------------------------------------------------
 * ovr21_draw_lord_sheet @ 4b98:056e
 * Render full character ability scores, title, alignment, class, economy,
 * and promotion progress onto the parchment card.
 * ------------------------------------------------------------------------- */
void far ovr21_draw_lord_sheet(void far *reg)
{
    byte far *r = (byte far *)reg;
    char buf2[120];
    char buf1[120];
    byte flags = r[0x28];
    byte preg;
    int title_w;
    int i;
    int y;

    if ((flags & 0x20) != 0) {
        y = 0x1B;
        for (i = 0; i < 6; i++) {
            g_text_x = 0x15;
            g_text_y = (word)y;
            ovr02_draw_clipped(s_stat_names[i], g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", (int)r[0x29 + i]), 0x33);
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
                               ovr45_fit_text(buf1, (char far *)r, g_font_2, 125 - title_w, 3)),
            g_font_2, 222, 0x50);
    }

    if ((flags & 4) != 0) {
        ovr02_draw_clipped(ovr17_fmt_temp("%s ", s_align_names[r[0x33]]),
                           g_font_2, 222, 0x50);
    }

    if ((flags & 1) != 0) {
        ovr02_draw_clipped(ovr17_fmt_temp("%s", g_class_names[r[0x2F]]),
                           g_font_2, 222, 0x50);
    }

    g_text_y += 10;
    if ((flags & 0x40) != 0 || g_debug_flag != 0) {
        int trade_amt;

        g_text_x = 0x37;
        ovr02_draw_clipped("Population", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", *(int far *)(r + 0x4D)), 0x7D);

        g_text_x = 0x82;
        ovr22_init_region_ai(r[0x51]);
        ovr02_draw_clipped("Food prod.", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, (dword)*(word far *)(r + 0x4F)), 0xDC);

        g_text_y += 10;
        g_text_x = 0x82;
        ovr02_draw_clipped("Food stored", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, *(dword far *)(r + 0x60)), 0xDC);

        g_text_y += 10;
        g_text_x = 0x37;
        ovr02_draw_clipped("Housing", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", *(int far *)(r + 0x5B)), 0x7D);

        g_text_x = 0x82;
        ovr02_draw_clipped("Food storage", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, *(dword far *)(r + 0x7E)), 0xDC);

        g_text_y += 15;
        if (*(int far *)(r + 0xA0) != 0) {
            g_text_x = 0x37;
            trade_amt = *(int far *)(r + 0xA2);
            if (trade_amt < 0) {
                ovr02_draw_clipped("Food sold", g_font_2, 222, 0xE0);
                ovr21_draw_rjust(ovr21_fmt_commas(buf2, (dword)(long)(-trade_amt)), 0x7D);
            } else {
                ovr02_draw_clipped("Food bought", g_font_2, 222, 0xE0);
                ovr21_draw_rjust(ovr21_fmt_commas(buf2, (dword)(long)trade_amt), 0x7D);
            }
            g_text_x = 0x82;
            ovr02_draw_clipped("Max. trade", g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr21_fmt_commas(buf2, (dword)(long)*(int far *)(r + 0xA0)), 0xDC);
        }

        g_text_y += 15;
        g_text_x = 0x37;
        ovr02_draw_clipped("Income", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf1, (dword)(long)*(int far *)(r + 0x54)), 0xDC);

        g_text_y += 10;
        g_text_x = 0x37;
        ovr02_draw_clipped("Gold", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf1, *(dword far *)(r + 0x56)), 0xDC);

        g_text_y += 10;
        g_text_x = 0x37;
        ovr02_draw_clipped("Vault storage", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf1, *(dword far *)(r + 0x8A)), 0xDC);

        g_text_y += 10;
        g_text_x = 0x37;
        ovr02_draw_clipped("Fund Access", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, ovr45_get_region_fund(r[0x51])), 0xDC);

        g_text_y += 10;
        g_text_x = 0x37;
        ovr02_draw_clipped("Common fund", g_font_2, 222, 0xE0);
        ovr21_draw_rjust(ovr21_fmt_commas(buf2, (dword)COMMON_FUND), 0xDC);

        preg = ovr21_find_player_region();
        g_text_y += 15;
        if (r[0x86] != 0 && preg != 0xFF && REG_PTR(preg)[0x86] < 9) {
            ovr21_draw_rjust_col("popularity", 0x7D, 0xE0);
            ovr21_draw_rjust_col("city blocks", 0xDC, 0xE0);

            g_text_y += 10;
            g_text_x = 0x11;
            ovr02_draw_clipped("Current", g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d%%", ovr21_get_popularity()), 0x7D);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", g_world_state_92ca), 0xDC);

            g_text_y += 10;
            g_text_x = 0x11;
            ovr02_draw_clipped("to promote", g_font_2, 222, 0xE0);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d%%", (word)ovr37_needed_popularity()), 0x7D);
            ovr21_draw_rjust(ovr17_vsprintf_ret(buf1, "%d", ovr37_needed_buildings()), 0xDC);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_can_raise_stat @ 4b98:0d7b
 * Return 1 if stat_idx (< 18) can be raised by lowering STR/INT/WIS (> 10).
 * ------------------------------------------------------------------------- */
int far ovr21_can_raise_stat(byte stat_idx, void far *reg)
{
    byte far *r = (byte far *)reg;
    byte i;

    if (r[0x29 + stat_idx] < 18) {
        for (i = 0; i < 3; i++) {
            if (r[0x29 + i] > 10 && stat_idx != i) {
                return 1;
            }
        }
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * ovr21_adjust_stats_ui @ 4b98:0dbe
 * Interactive D&D prime-requisite ability score adjustment (2-for-1 trade).
 * ------------------------------------------------------------------------- */
int far ovr21_adjust_stats_ui(void far *reg)
{
    byte far *r = (byte far *)reg;
    char far *items[4];
    byte choice;
    byte nitems;
    byte stat_map[4];
    byte chosen_up;
    byte i;
    byte cls = r[0x2F];

    for (;;) {
        memset(items, 0, sizeof(items));
        items[0] = "Accept";
        nitems = 1;

        if (ovr21_can_raise_stat(s_prime1[cls], r)) {
            stat_map[nitems] = s_prime1[cls];
            items[nitems] = s_stat_names[s_prime1[cls]];
            nitems++;
        }
        if (s_prime2[cls] != -1 && ovr21_can_raise_stat((byte)s_prime2[cls], r)) {
            stat_map[nitems] = (byte)s_prime2[cls];
            items[nitems] = s_stat_names[(byte)s_prime2[cls]];
            nitems++;
        }
        if (nitems == 1) {
            return 1;
        }

        ovr33_card_msg("You may raise a primary ability by trading two points of another ability. Select ability to increase.");
        choice = ovr28_run_menu(items, (int)nitems, NULL, 0);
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
            if (r[0x29 + i] > 10 && chosen_up != i) {
                stat_map[nitems] = i;
                items[nitems] = s_stat_names[i];
                nitems++;
            }
        }
        choice = ovr28_run_menu(items, (int)nitems, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        if (choice != 1) {
            r[0x29 + chosen_up]++;
            r[0x29 + stat_map[choice - 1]] -= 2;
            ovr21_enter_card_mode();
            ovr21_draw_lord_sheet(r);
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_pick_alignment_ui @ 4b98:1095
 * Let the player pick Lawful / Neutral / Chaotic alignment.
 * ------------------------------------------------------------------------- */
int far ovr21_pick_alignment_ui(void far *reg)
{
    byte far *r = (byte far *)reg;
    byte choice;
    byte confirm;

    do {
        ovr33_card_msg("Select an alignment.");
        choice = ovr28_run_menu(s_align_names, 3, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        r[0x33] = (byte)(choice - 1);
        r[0x28] |= 4;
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
 * ovr21_pick_gender_ui @ 4b98:1146
 * Let the player pick Male or Female gender.
 * ------------------------------------------------------------------------- */
int far ovr21_pick_gender_ui(void far *reg)
{
    byte far *r = (byte far *)reg;
    byte choice;

    ovr33_card_msg("Male or female?");
    choice = ovr28_run_menu(s_sex_names, 2, NULL, 0);
    if (choice != 0) {
        r[0x34] = (byte)(choice - 1);
    }
    return (choice != 0);
}

/* -------------------------------------------------------------------------
 * ovr21_wisdom_save_mod @ 4b98:118b (thunk 12)
 * Standard D&D Rules Cyclopedia ability modifier table (-3..+3).
 * ------------------------------------------------------------------------- */
signed char far ovr21_wisdom_save_mod(byte stat_val)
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
 * ovr21_roll_lord_hp @ 4b98:11cb
 * Roll hit points for a lord (level dice + CON modifier, min 1 per level).
 * ------------------------------------------------------------------------- */
void far ovr21_roll_lord_hp(void far *reg)
{
    byte far *r = (byte far *)reg;
    int total = 0;
    int i;
    int roll;

    for (i = 0; i < (int)r[0x30]; i++) {
        roll = (int)ovr17_rand_range((word)s_hd_by_class[r[0x2F]]) +
               (int)ovr21_wisdom_save_mod(r[0x2D]) + 1;
        if (roll < 1) {
            roll = 1;
        }
        total += roll;
    }
    r[0x31] = (byte)total;
    r[0x32] = (byte)total;
    r[0x28] |= 0x10;
}

/* -------------------------------------------------------------------------
 * ovr21_class_to_unit_type @ 4b98:125c
 * Map player class (0..6) to base UnitDef index.
 * ------------------------------------------------------------------------- */
byte far ovr21_class_to_unit_type(byte cls)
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
 * ovr21_create_lord @ 4b98:1296
 * Full interactive character creation wizard: roll stats, pick class,
 * adjust prime requisites, alignment, gender, name, confirm.
 * ------------------------------------------------------------------------- */
void far * far ovr21_create_lord(void)
{
    byte codes[12];
    char far *items[11];
    char msg_buf[80];
    byte far *reg;
    int i;
    int nitems;
    word choice;
    char far *name_in;

    ovr11_purge_sound(1);
    ovr13_refresh_minimap_2d();
    reg = (byte far *)ovr17_alloc(0xAEUL);

    do {
        for (;;) {
            memset(reg, 0, 0xAE);
            reg[0x51] = 0xFF;

            for (;;) {
                if (g_state_4a12 == 0UL) {
                    g_state_4a12 = *g_bios_ticks;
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
                    codes[nitems] = (byte)(i + 2);
                    items[nitems] = g_class_names[i];
                    nitems++;
                }

                codes[nitems] = 6;
                items[nitems] = (reg[0x2D] >= 9) ? g_class_names[4] : NULL;
                nitems++;

                codes[nitems] = 7;
                items[nitems] = (reg[0x2A] >= 9) ? g_class_names[5] : NULL;
                nitems++;

                codes[nitems] = 8;
                items[nitems] = (reg[0x2D] >= 9 && reg[0x2C] >= 9) ? g_class_names[6] : NULL;
                nitems++;

                ovr33_card_msg("Reroll ability scores, or select the character's class.");
                choice = (word)ovr28_run_menu(items, nitems, NULL, 0);
                if (choice != 0) {
                    choice = (word)codes[choice - 1];
                }
                if (choice == 0) {
                    ovr17_free(reg);
                    return NULL;
                }
                if (choice != 1) {
                    break;
                }
                g_state_4a12 = 0UL;
            }

            choice--;
            if (g_difficulty < 2) {
                reg[0x5D] |= 4;
            } else {
                reg[0x5D] |= 6;
            }

            reg[0x2F] = (byte)(choice - 1);
            reg[0x3E] = ovr21_class_to_unit_type(reg[0x2F]);
            reg[0x30] = 6;
            *(dword far *)(reg + 0x35) = g_xp_tables[reg[0x2F]][reg[0x30] - 1];
            reg[0x28] |= 8;
            reg[0x28] |= 1;

            if (g_difficulty == 1) {
                *(dword far *)(reg + 0x56) = 500UL;
            } else if (g_difficulty == 2) {
                *(dword far *)(reg + 0x56) = 300UL;
            } else {
                *(dword far *)(reg + 0x56) = 100UL;
            }
            reg[0x85] = 7;
            reg[0x89] = 0xFF;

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
                        strncpy((char far *)reg, name_in, 0x27);
                        ovr17_free(name_in);

                        ovr33_card_msg(ovr17_vsprintf_ret(msg_buf, "Keep %s.", (char far *)reg));
                        choice = (word)ovr28_run_menu(s_keep_disc, 2, NULL, 0);
                        if (choice != 0) {
                            if (choice != 2) {
                                reg[0x28] |= 2;
                                ovr21_enter_card_mode();
                                ovr21_draw_lord_sheet(reg);
                                g_state_4a12 = 0UL;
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
 * ovr21_click_lord_row @ 4b98:17c7 (thunk 10)
 * Open the leader status screen when clicking a lord slot in the sidebar.
 * ------------------------------------------------------------------------- */
void far ovr21_click_lord_row(byte reg_idx)
{
    ovr14_main_menu();
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_midi_loop_track = -1;
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;
    g_vga_seg = VGA_SEG;
    ovr21_show_leader(reg_idx);
    if (g_force_exit_card == 0) {
        ovr33_close_card();
        ovr41_redraw_all();
    }
}

/* -------------------------------------------------------------------------
 * ovr21_overview @ 4b98:1835 (thunk 00)
 * Handle clicking the Stronghold / Kingdom button: inspect lord at cursor
 * or create/place a new stronghold leader.
 * ------------------------------------------------------------------------- */
void far ovr21_overview(void)
{
    int i;
    byte far *reg;
    word choice;

    ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, VGA_SEG);
    ovr14_main_menu();
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_midi_loop_track = -1;
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;
    g_vga_seg = VGA_SEG;

    for (i = 0; i < (int)g_temp_alloc_count; i++) {
        reg = REG_PTR(i);
        if (reg[0x3D] != 0 &&
            *(int far *)(reg + 0x39) == g_map_seed_y &&
            *(int far *)(reg + 0x3B) == g_map_seed_x) {
            if (g_debug_level_up != 0) {
                *(dword far *)(reg + 0x56) += 10000UL;
                g_debug_level_up = 0;
            }
            ovr21_show_leader((byte)i);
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
        reg = (byte far *)ovr21_create_lord();
        if (reg == NULL) {
            ovr33_close_card();
            ovr41_redraw_all();
            return;
        }
        i = 0;
        while (i < (int)g_temp_alloc_count && REG_PTR(i)[0x28] != 0) {
            i++;
        }
        if (i < (int)g_temp_alloc_count) {
            g_world_flag_90e4 = (byte)(i + 1);
            ovr17_free(g_temp_allocs[g_world_flag_90e4 - 1]);
        } else {
            if (g_temp_alloc_count >= 80) {
                fatal_error(0x1D);
            }
            g_world_flag_90e4 = (byte)(g_temp_alloc_count + 1);
            g_temp_alloc_count = g_world_flag_90e4;
        }
        reg[0x28] |= 0x40;
        reg[0x51] = (byte)(g_world_flag_90e4 - 1);
        g_temp_allocs[g_world_flag_90e4 - 1] = reg;
        if (g_world_flag_90e5 == 0) {
            reg[0x86] = 1;
        }
        g_world_flag_90e5++;
    } else {
        ovr21_enter_card_mode();
        reg = REG_PTR(g_world_flag_90e4 - 1);
        ovr21_draw_lord_sheet(reg);
    }

    ovr33_card_msg(ovr17_fmt_temp("Place %s here.", (char far *)reg));
    choice = (word)ovr28_run_menu(s_place_cont, 2, NULL, 0);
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
 * ovr21_find_player_region @ 4b98:1b1d (thunk 04)
 * Return region index of the primary player stronghold (reg+0x86 != 0),
 * or 0xFF if none exists.
 * ------------------------------------------------------------------------- */
byte far ovr21_find_player_region(void)
{
    byte i;

    for (i = 0; i < g_temp_alloc_count; i++) {
        if (REG_PTR(i)[0x86] != 0) {
            return i;
        }
    }
    return 0xFF;
}

/* -------------------------------------------------------------------------
 * ovr21_find_next_leader @ 4b98:1b51
 * Find the next active non-capital leader of the same side after cur_reg.
 * ------------------------------------------------------------------------- */
byte far ovr21_find_next_leader(byte cur_reg)
{
    byte preg = ovr21_find_player_region();
    byte side = REG_PTR(cur_reg)[0x3F];
    byte i = cur_reg;

    do {
        if (i < g_temp_alloc_count && i != preg && i != cur_reg &&
            REG_PTR(i)[0x3D] != 0 && REG_PTR(i)[0x3F] == side) {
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
 * ovr21_show_leader @ 4b98:1bee (thunk 03)
 * Interactive leader status screen: Next Leader, Auto-build toggle,
 * Census, Property, Total Census, All Property, Help, Done.
 * ------------------------------------------------------------------------- */
void far ovr21_show_leader(byte reg_idx)
{
    char far *items[10];
    char prompt_buf[400];
    char name_buf[100];
    byte played_snd;
    byte stay;
    byte choice;
    byte codes[10];
    byte far *reg;
    byte custom_prompt;
    byte preg;
    word pop;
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
        reg = REG_PTR(reg_idx);
        if (reg[0x3F] == 0) {
            g_map_seed_y = *(int far *)(reg + 0x39);
            g_map_seed_x = *(int far *)(reg + 0x3B);
        } else {
            g_map_seed_y = g_saved_map_y;
            g_map_seed_x = g_saved_map_x;
        }

        g_unit_filter_reg = (signed char)reg_idx;
        g_unit_filter_mode = (signed char)0xFE;
        ovr13_refresh_minimap_2d();
        g_unit_filter_reg = -1;
        g_unit_filter_mode = -1;

        ovr21_draw_lord_sheet(reg);
        preg = ovr21_find_player_region();

        if (custom_prompt == 0) {
            if (preg == reg_idx) {
                if ((byte)g_state_6a88 == 0) {
                    ovr17_vsprintf_ret(prompt_buf, "Year %d. %s",
                                       (int)(g_world_state_91e4 + 1),
                                       s_align_desc[reg[0x33]]);
                } else {
                    ovr17_vsprintf_ret(prompt_buf, "Year %d. This leader %s",
                                       (int)(g_world_state_91e4 + 1),
                                       s_align_win[reg[0x33]]);
                }
            } else {
                prompt_buf[0] = '\0';
            }
        }

        nitems = 0;
        if (reg[0x3F] == 0 && preg != 0xFF && preg != reg_idx) {
            items[nitems] = g_castle_titles[REG_PTR(preg)[0x86]][REG_PTR(preg)[0x34]];
        } else {
            items[nitems] = NULL;
        }
        codes[nitems++] = 2;

        if (reg[0x3F] == 0 && ovr21_find_next_leader(reg_idx) != 0xFF) {
            items[nitems] = "Next Leader";
        } else {
            items[nitems] = NULL;
        }
        codes[nitems++] = 3;

        if (reg[0x3F] == 0) {
            if ((reg[0x5D] & 2) == 0) {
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

        if (reg[0x3F] == 0 && preg == reg_idx) {
            items[nitems] = "Total Census";
            codes[nitems++] = 6;

            items[nitems] = "All Property";
            codes[nitems++] = 7;
        }

        items[nitems] = "Help";
        codes[nitems++] = 10;

        items[nitems] = "Done";
        codes[nitems++] = 1;

        if (reg[0x3F] == 0 && played_snd == 0) {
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

        choice = ovr28_run_menu(items, nitems, prompt_buf, 0);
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
            reg[0x5D] ^= 2;
            if ((reg[0x5D] & 2) == 0) {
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
 * ovr21_fmt_commas @ 4b98:217a (thunk 07)
 * Format signed 32-bit integer into buf with thousands commas.
 * ------------------------------------------------------------------------- */
char far * far ovr21_fmt_commas(char far *buf, dword val)
{
    long v = (long)val;
    int neg;
    size_t len;

    if (v < 0L) {
        neg = 1;
        v = -v;
    } else {
        neg = 0;
    }

    buf[0] = (char)((v % 10L) + '0');
    buf[1] = '\0';

    while ((v / 10L) != 0L) {
        len = strlen(buf);
        if ((len & 3U) == 3U) {
            memmove(buf + 1, buf, len + 1);
            buf[0] = ',';
            len++;
        }
        memmove(buf + 1, buf, len + 1);
        v /= 10L;
        buf[0] = (char)((v % 10L) + '0');
    }

    if (neg) {
        len = strlen(buf);
        memmove(buf + 1, buf, len + 1);
        buf[0] = '-';
    }
    return buf;
}

/* -------------------------------------------------------------------------
 * ovr21_count_units_band @ 4b98:22b3
 * Count units and total headcount in [min_lvl..max_lvl] for reg_idx (or -1).
 * ------------------------------------------------------------------------- */
void far ovr21_count_units_band(char reg_idx, byte min_lvl, byte max_lvl,
                                int far *out_units, int far *out_pop)
{
    word i;
    byte far *u;

    *out_units = 0;
    *out_pop = 0;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (reg_idx == -1) {
            if (g_unit_defs[u[0x0D]].stats[0] == 0 &&
                u[0x0F] >= min_lvl && u[0x0F] <= max_lvl) {
                (*out_units)++;
                *out_pop += (int)u[0x0E];
            }
        } else {
            if ((char)u[0x1A] == reg_idx &&
                u[0x0F] >= min_lvl && u[0x0F] <= max_lvl) {
                (*out_units)++;
                *out_pop += (int)u[0x0E];
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_count_bldg_group @ 4b98:23fc
 * Count completed and under-construction buildings by group and tier (1..3).
 * ------------------------------------------------------------------------- */
int far ovr21_count_bldg_group(char reg_idx, byte grp,
                               int far *l1, int far *l2, int far *l3,
                               int far *btot, int far *bl1, int far *bl2, int far *bl3)
{
    int total = 0;
    word i;
    byte far *td;
    byte bid;
    byte tier;

    *l1 = 0;
    *l2 = 0;
    *l3 = 0;
    *btot = 0;
    *bl1 = 0;
    *bl2 = 0;
    *bl3 = 0;

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        td = TILE_PTR(i);
        if (reg_idx == -1) {
            if (td[2] != 0xFF && REG_PTR(td[2])[0x3F] == 0) {
                bid = td[0];
                if (g_bldg_defs[bid].props[23] == grp) {
                    total++;
                    tier = g_bldg_defs[bid].props[21];
                    if (tier == 1)      (*l1)++;
                    else if (tier == 2) (*l2)++;
                    else if (tier == 3) (*l3)++;
                }
            }
        } else {
            if ((char)td[2] == reg_idx) {
                bid = td[0];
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
        if ((char)g_build_queue[i].region_idx == reg_idx) {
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

    *l1 -= *bl2;
    *l2 -= *bl3;
    return total - (*bl2 + *bl3);
}

/* -------------------------------------------------------------------------
 * ovr21_show_property @ 4b98:26f6
 * Display 3-page property summary and interactive building-type highlight.
 * ------------------------------------------------------------------------- */
void far ovr21_show_property(byte reg_idx)
{
    char far *items[35];
    char hdr_buf[80];
    char num_buf[80];
    byte page;
    byte choice;
    int total;
    int c1, c2, c3;
    int btot, b1, b2, b3;
    int base;
    int i;
    byte far *reg;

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
                reg = REG_PTR(reg_idx);
                ovr02_draw_clipped(
                    ovr17_vsprintf_ret(hdr_buf, "Buildings belonging to %s%s",
                                       ovr21_get_lord_title(reg),
                                       ovr45_fit_text(num_buf, (char far *)reg, g_font_2, 105, 3)),
                    g_font_2, 222, 0x50);
            }

            g_text_y += 12;
            g_text_x = 0x11;
            ovr02_draw_clipped("Buildings", g_font_2, 222, 0xE0);
            ovr21_draw_rjust_col("Total",   100, 0xE0);
            ovr21_draw_rjust_col("Level 1", 140, 0xE0);
            ovr21_draw_rjust_col("Level 2", 180, 0xE0);
            ovr21_draw_rjust_col("Level 3", 220, 0xE0);
            g_text_y += 12;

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
                        ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (dword)(word)total), 100);
                    } else {
                        ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", total, btot), 100);
                    }
                    if (s_prop_groups[base + i].has_levels != 0) {
                        if (b1 == 0) {
                            ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (dword)(word)c1), 140);
                        } else {
                            ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", c1, b1), 140);
                        }
                        if (b2 == 0) {
                            ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (dword)(word)c2), 180);
                        } else {
                            ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", c2, b2), 180);
                        }
                        if (b3 == 0) {
                            ovr21_draw_rjust(ovr21_fmt_commas(num_buf, (dword)(word)c3), 220);
                        } else {
                            ovr21_draw_rjust(ovr17_vsprintf_ret(hdr_buf, "%d (%d)", c3, b3), 220);
                        }
                    }
                    g_text_y += 12;
                }
            }
        } else if (choice == 5) {
            ovr21_highlight_property((char)reg_idx, 0xFE);
            g_menu_allow_map_click = 1;
        } else {
            ovr21_highlight_property((char)reg_idx, (int)s_prop_groups[choice - 6].group_id);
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
 * ovr21_highlight_property @ 4b98:2bc4
 * Highlight buildings of group `grp` (or 0xFE = damaged) on the overview map.
 * ------------------------------------------------------------------------- */
void far ovr21_highlight_property(char reg_idx, int grp)
{
    char msg_buf[256];
    int saved_x;
    int saved_y;
    int i;

    g_bldg_filter_type = (signed char)grp;
    g_bldg_filter_reg = (signed char)reg_idx;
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
        if (reg_idx == -1) {
            ovr02_show_msg_vga("The damaged structures belonging to all leaders are highlighted in red.");
        } else {
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(msg_buf,
                                   "The damaged structures belonging to %s the %s are highlighted in red.",
                                   (char far *)REG_PTR((byte)reg_idx),
                                   ovr22_get_region_class_name((byte)reg_idx)));
        }
    } else {
        i = 0;
        while (i < 30 && (int)s_prop_groups[i].group_id != grp) {
            i++;
        }
        if (i != 30) {
            if (reg_idx == -1) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(msg_buf,
                                       "The %s belonging to all leaders are highlighted in red.",
                                       s_prop_groups[i].label));
            } else {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(msg_buf,
                                       "The %s belonging to %s the %s are highlighted in red.",
                                       s_prop_groups[i].label,
                                       (char far *)REG_PTR((byte)reg_idx),
                                       ovr22_get_region_class_name((byte)reg_idx)));
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * ovr21_show_census @ 4b98:2d79
 * Display level-band census summary and interactive unit map filter.
 * ------------------------------------------------------------------------- */
void far ovr21_show_census(byte reg_idx)
{
    char fit_buf[120];
    char line_buf[120];
    char far *items[16];
    byte page;
    byte choice;
    byte is_demi;
    byte nbands;
    int nitems;
    int i;
    int u_cnt;
    int pop_cnt;
    int w;
    byte far *reg;
    char far *band_lbl;

    is_demi = 0;
    if (reg_idx == 0xFF) {
        nbands = 12;
    } else if ((signed char)REG_PTR(reg_idx)[0x2F] == -1) {
        nbands = 12;
    } else {
        byte cls = REG_PTR(reg_idx)[0x2F];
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
            byte cls = REG_PTR(reg_idx)[0x2F];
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
                reg = REG_PTR(reg_idx);
                ovr02_draw_clipped(
                    ovr17_vsprintf_ret(line_buf, "%s population, loyal to %s%s",
                                       g_class_names[reg[0x2F]],
                                       ovr21_get_lord_title(reg),
                                       ovr45_fit_text(fit_buf, (char far *)reg, g_font_2, 75, 3)),
                    g_font_2, 222, 0x50);
            }

            g_text_y += 12;
            w = ovr02_measure_str("UNITS", g_font_2);
            g_text_x = (word)(0x89 - w);
            ovr02_draw_clipped("UNITS", g_font_2, 222, 0xE0);
            w = ovr02_measure_str("POPULATION", g_font_2);
            g_text_x = (word)(0xD4 - w);
            ovr02_draw_clipped("POPULATION", g_font_2, 222, 0xE0);
            g_text_y += 12;

            for (i = 0; i < (int)nbands; i++) {
                g_text_x = 0x11;
                if (i < 5 || is_demi == 0) {
                    band_lbl = s_std_bands[i];
                } else {
                    byte cls = REG_PTR(reg_idx)[0x2F];
                    band_lbl = s_demi_bands[cls - 4][i - 5];
                }
                ovr02_draw_clipped(band_lbl, g_font_2, 319, 0xE0);

                ovr21_count_units_band((char)reg_idx, s_band_min[i], s_band_max[i],
                                       &u_cnt, &pop_cnt);
                ovr17_vsprintf_ret(line_buf, "%d", u_cnt);
                w = ovr02_measure_str(line_buf, g_font_2);
                g_text_x = (word)(0x89 - w);
                ovr02_draw_clipped(line_buf, g_font_2, 222, 0x50);

                ovr17_vsprintf_ret(line_buf, "%d", pop_cnt);
                w = ovr02_measure_str(line_buf, g_font_2);
                g_text_x = (word)(0xD4 - w);
                ovr02_draw_clipped(line_buf, g_font_2, 222, 0x50);

                g_text_y += 12;
            }
        } else if (choice == 3) {
            g_menu_allow_map_click = 1;
            ovr21_highlight_census((char)reg_idx, 0xFE, items[choice - 1]);
        } else {
            g_menu_allow_map_click = 1;
            ovr21_highlight_census((char)reg_idx, (int)choice - 4, items[choice - 1]);
        }

        g_dig_loop_track = 0x3C;
        choice = ovr28_run_paged_menu(items, nitems, NULL, &page);
        g_menu_allow_map_click = 0;
    } while (choice != 0 && choice != 1 && choice != 0xFE);

    if (choice == 0xFE) {
        g_force_exit_card = 1;
    }
}

/* -------------------------------------------------------------------------
 * ovr21_highlight_census @ 4b98:330c
 * Filter and display units matching band (0xFE = all) on the overview map.
 * ------------------------------------------------------------------------- */
void far ovr21_highlight_census(char reg_idx, int band, char far *label)
{
    char msg_buf[256];
    int saved_x;
    int saved_y;

    g_unit_filter_mode = (signed char)band;
    g_unit_filter_reg = (signed char)reg_idx;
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
        if (reg_idx == -1) {
            ovr02_show_msg_vga("All units are displayed.");
        } else {
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(msg_buf,
                                   "All units loyal to %s the %s are displayed.",
                                   (char far *)REG_PTR((byte)reg_idx),
                                   ovr22_get_region_class_name((byte)reg_idx)));
        }
    } else if (reg_idx == -1) {
        ovr02_show_msg_vga(
            ovr17_vsprintf_ret(msg_buf, "Only units of %s are displayed.", label));
    } else {
        ovr02_show_msg_vga(
            ovr17_vsprintf_ret(msg_buf,
                               "Only units of %s loyal to %s the %s are displayed.",
                               label,
                               (char far *)REG_PTR((byte)reg_idx),
                               ovr22_get_region_class_name((byte)reg_idx)));
    }
}
