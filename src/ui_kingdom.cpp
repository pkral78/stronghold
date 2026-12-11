/*
 * ui_kingdom.c: Kingdom overview, character creation, lord sheet,
 *               property summary, and census browser.
 */

#include <string.h>
#include "strong.hpp"
#include "plat_video.hpp"
#include "plat_input.hpp"

namespace stronghold {

#define COMMON_FUND   (app.world.common_fund)

typedef struct {
    u8          group_id;
    u8          has_levels;
    const char *label;
} PropGroupInfo;

static constexpr const char *s_align_names[3] = { "Lawful", "Neutral", "Chaotic" };
static constexpr const char *s_sex_names[2]   = { "Male", "Female" };
static constexpr const char *s_stat_names[6]  = { "STR", "INT", "WIS", "DEX", "CON", "CHA" };

static constexpr const char *s_class_titles[7][2] = {
    { "Lord ",         "Lady "         },
    { "Wizard ",       "Maga "         },
    { "Patriarch ",    "Matriarch "    },
    { "Master Thief ", "Master Thief " },
    { "Dwarf Lord ",   "Dwarf Lady "   },
    { "Lord Wizard ",  "Lady Maga "    },
    { "Sheriff ",      "Sheriff "      }
};

static constexpr u8 s_prime1[7]      = { 0, 1, 2, 3, 0, 0, 0 };
static constexpr i8 s_prime2[7]      = { -1, -1, -1, -1, -1, 1, 3 };
static constexpr u8 s_hd_by_class[7] = { 8, 4, 6, 4, 8, 6, 6 };

static constexpr const char *s_align_desc[3] = {
    "A LAWFUL leader must achieve the rank of EMPEROR.",
    "A NEUTRAL leader must destroy all enemies and achieve the rank of EMPEROR.",
    "A CHAOTIC leader must destroy all enemies."
};

static constexpr const char *s_align_win[3] = {
    "has achieved the rank of EMPEROR.  Congratulations!",
    "has destroyed all enemies and has achieved EMPEROR. Congratulations!",
    "has destroyed all enemies.  Congratulations!"
};

static constexpr const char *s_ok_try[2]     = { "OK", "Try Again" };
static constexpr const char *s_keep_disc[2]  = { "Keep", "Discard" };
static constexpr const char *s_place_cont[2] = { "Place", "Continue" };

static constexpr PropGroupInfo s_prop_groups[30] = {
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

static constexpr const char *s_prop_fixed[5] = {
    "Done", "Summary 1", "Summary 2", "Summary 3", "Damage"
};

static constexpr u8 s_band_min[12] = { 0, 2, 3, 4, 5,  6, 11, 16, 20, 26, 31,  36 };
static constexpr u8 s_band_max[12] = { 1, 2, 3, 4, 5, 10, 15, 20, 25, 30, 35, 255 };

static constexpr const char *s_std_bands[12] = {
    "level 1",      "level 2",      "level 3",      "level 4",
    "level 5",      "levels 6-10",  "levels 11-15", "levels 16-20",
    "levels 20-25", "levels 26-30", "levels 31-35", "level 36"
};

static constexpr const char *s_demi_bands[3][4] = {
    { "levels 6-10", "levels 11-12f", "levels 12g-12k", "levels 12l-12m" },
    { "levels 6-10c", "levels 10d-10h", "levels 10i- 10m", nullptr },
    { "levels 6-8c",  "levels 8d-8h",   "levels 8i-8k",   nullptr }
};

static constexpr u8 s_band_counts[7] = { 12, 12, 12, 12, 9, 8, 8 };

/* -------------------------------------------------------------------------
 * kingdom_reset_ui
 * Rebuild the 5-slot active-party region mapping table engine_ctx().world.party_exists[5].
 * ------------------------------------------------------------------------- */
void kingdom_reset_ui(GameApp &app)
{
    int i;
    Region *reg;

    for (i = 0; i < 5; i++) {
        app.world.party_exists[i] = -1;
    }
    for (i = 0; i < (int)app.world.region_count; i++) {
        reg = app.world.regions[i].get();
        if (reg->is_active != 0 && (i8)reg->party_idx != -1) {
            app.world.party_exists[reg->party_idx] = (i8)i;
        }
    }
}

/* -------------------------------------------------------------------------
 * kingdom_enter_card_mode
 * Draw the parchment card backdrop and load its palette onto the VGA screen.
 * ------------------------------------------------------------------------- */
void kingdom_enter_card_mode(GameApp &app)
{
    u8 pal[768];
    void *pal_src;

    app.hud.bottom_bar_mode = 0xFF;
    app.hud.card_mode = 1;
    pal_src = app.assets.load(app.assets.dialog_btns[6]);
    season_unpack_palette(app, pal_src, pal);
    gfx_fill_rect(12, 7, 222, 150, 0xEC, app.screen_fb());
    app.plat.video.set_palette(pal);
    sprite_blit(app, app.assets.talkwin_bg, 0, 0, &app.hud.screen_rect, 16, 0);
    sprite_blit(app, app.assets.talkwin_parts[2], 0, 0, &app.hud.screen_rect, 16, 0);
    sprite_blit(app, app.assets.talkwin_parts[1], 0, 0, &app.hud.screen_rect, 16, 0);
    app.plat.video.present();
}

/* -------------------------------------------------------------------------
 * kingdom_clear_input_area
 * Redraw the lower parchment area for name input prompts.
 * ------------------------------------------------------------------------- */
void kingdom_clear_input_area(GameApp &app)
{
    RectBuf clip;

    clip.x1 = 12;
    clip.y1 = 99;
    clip.x2 = 222;
    clip.y2 = 150;
    clip.fb = app.screen_fb();
    sprite_blit(app, app.assets.talkwin_bg, 0, 0, &clip, 16, 0);
    app.plat.video.present();
}

/* -------------------------------------------------------------------------
 * lord_roll_dice
 * Roll `num` dice each with `sides` faces (1..sides).
 * ------------------------------------------------------------------------- */
u8 lord_roll_dice(GameApp &app, i16 num, i16 sides)
{
    u8 total = 0;
    u8 n = (u8)num;

    while (n != 0) {
        total = (u8)(total + app.engine.rand_range((u16)(u8)sides) + 1U);
        n--;
    }
    return total;
}

/* -------------------------------------------------------------------------
 * lord_roll_stats
 * Roll 6 ability scores (3d6 + rand(4), clamped to 18) for a lord record.
 * ------------------------------------------------------------------------- */
void lord_roll_stats(GameApp &app, void *reg)
{
    Region *r = (Region *)reg;
    u8 i;
    u8 val;

    for (i = 0; i < 6; i++) {
        val = (u8)(lord_roll_dice(app, 3, 6) + (u8)app.engine.rand_range(4));
        if (val > 18) {
            val = 18;
        }
        r->abilities[i] = val;
    }
    r->sheet_flags |= to_raw(SheetFlag::Stats);
}

/* -------------------------------------------------------------------------
 * kingdom_ordinal_suffix
 * Return English ordinal suffix ("st", "nd", "rd", "th") for number n.
 * ------------------------------------------------------------------------- */
const char *kingdom_ordinal_suffix(u8 n)
{
    int v = (int)n;
    int m = v % 10;

    if (m == 1 && v != 11) return "st";
    if (m == 2 && v != 12) return "nd";
    if (m == 3 && v != 13) return "rd";
    return "th";
}

/* -------------------------------------------------------------------------
 * lord_capped_level
 * Return lord's display level capped at demihuman maximums (D=12, E=10, H=8).
 * ------------------------------------------------------------------------- */
u8 lord_capped_level(void *reg)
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
 * lord_has_rank
 * Return 1 if demihuman lord has reached attack-rank letters.
 * ------------------------------------------------------------------------- */
u8 lord_has_rank(void *reg)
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
 * lord_rank_letter
 * Return demihuman attack-rank letter ('C'..'M'), or '0' if not applicable.
 * ------------------------------------------------------------------------- */
char lord_rank_letter(void *reg)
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
 * lord_get_title
 * Return noble/class title prefix string for a lord record.
 * ------------------------------------------------------------------------- */
const char *lord_get_title(void *reg)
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
    return kCastleTitles[r->castle_rank][r->gender];
}

/* -------------------------------------------------------------------------
 * kingdom_get_popularity
 * Average popularity (reg->morale) across all active player regions.
 * ------------------------------------------------------------------------- */
u16 kingdom_get_popularity(GameApp &app)
{
    u16 sum = 0;
    u8 count = 0;
    int i;
    Region *r;

    for (i = 0; i < (int)app.world.region_count; i++) {
        r = app.world.regions[i].get();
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
 * kingdom_draw_rjust
 * Draw right-justified text in color 0x50 at g_text_y ending at right_x.
 * ------------------------------------------------------------------------- */
void kingdom_draw_rjust(GameApp &app, const char *str, i16 right_x)
{
    i16 w = font_measure_str(str, app.assets.font_2);
    app.hud.text_x = (u16)(right_x - w);
    font_draw_clipped(app, str, app.assets.font_2, 222, 0x50);
}

/* -------------------------------------------------------------------------
 * kingdom_draw_rjust_col
 * Draw right-justified text in custom color at g_text_y ending at right_x.
 * ------------------------------------------------------------------------- */
void kingdom_draw_rjust_col(GameApp &app, const char *str, i16 right_x, u8 color)
{
    i16 w = font_measure_str(str, app.assets.font_2);
    app.hud.text_x = (u16)(right_x - w);
    font_draw_clipped(app, str, app.assets.font_2, 222, color);
}

/* -------------------------------------------------------------------------
 * lord_draw_sheet
 * Render full character ability scores, title, alignment, class, economy,
 * and promotion progress onto the parchment card.
 * ------------------------------------------------------------------------- */
void lord_draw_sheet(GameApp &app, void *reg)
{
    Region *r = (Region *)reg;
    char buf2[120];
    char buf1[120];
    u8 flags = r->sheet_flags;
    u8 preg;
    i16 title_w;
    int i;
    int y;

    if ((flags & to_raw(SheetFlag::Stats)) != 0) {
        y = 0x1B;
        for (i = 0; i < 6; i++) {
            app.hud.text_x = 0x15;
            app.hud.text_y = (u16)y;
            font_draw_clipped(app, s_stat_names[i], app.assets.font_2, 222, 0xE0);
            kingdom_draw_rjust(app, AssetStore::sprintf(buf1, "%d", (int)r->abilities[i]), 0x33);
            y += 10;
        }
    }

    app.hud.text_y = 0x0C;
    if ((flags & to_raw(SheetFlag::Name)) != 0) {
        app.hud.text_x = 0x15;
        title_w = font_measure_str(lord_get_title(r), app.assets.font_2);
        font_draw_clipped(app, 
            AssetStore::sprintf(buf2, "%s%s, ",
                               lord_get_title(r),
                               build_menu_fit_text(buf1, r->name, app.assets.font_2, (i16)(125 - title_w), 3)),
            app.assets.font_2, 222, 0x50);
    }

    if ((flags & to_raw(SheetFlag::Align)) != 0) {
        font_draw_clipped(app, app.assets.fmt_temp("%s ", s_align_names[r->alignment]),
                           app.assets.font_2, 222, 0x50);
    }

    if ((flags & to_raw(SheetFlag::Class)) != 0) {
        font_draw_clipped(app, app.assets.fmt_temp("%s", kClassNames[(u8)r->char_class]),
                           app.assets.font_2, 222, 0x50);
    }

    app.hud.text_y = (u16)(app.hud.text_y + 10U);
    if ((flags & to_raw(SheetFlag::Active)) != 0 || app.config.debug_flag != 0) {
        i16 trade_amt;

        app.hud.text_x = 0x37;
        font_draw_clipped(app, "Population", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, AssetStore::sprintf(buf1, "%d", (int)(i16)r->population), 0x7D);

        app.hud.text_x = 0x82;
        region_init_ai(app, r->self_idx);
        font_draw_clipped(app, "Food prod.", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, (u32)r->food_prod), 0xDC);

        app.hud.text_y = (u16)(app.hud.text_y + 10U);
        app.hud.text_x = 0x82;
        font_draw_clipped(app, "Food stored", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, (u32)r->food_stored), 0xDC);

        app.hud.text_y = (u16)(app.hud.text_y + 10U);
        app.hud.text_x = 0x37;
        font_draw_clipped(app, "Housing", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, AssetStore::sprintf(buf1, "%d", (int)(i16)r->housing), 0x7D);

        app.hud.text_x = 0x82;
        font_draw_clipped(app, "Food storage", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, r->granary_cap), 0xDC);

        app.hud.text_y = (u16)(app.hud.text_y + 15U);
        if (r->max_trade != 0) {
            app.hud.text_x = 0x37;
            trade_amt = r->last_trade;
            if (trade_amt < 0) {
                font_draw_clipped(app, "Food sold", app.assets.font_2, 222, 0xE0);
                kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, (u32)(i32)(-(int)trade_amt)), 0x7D);
            } else {
                font_draw_clipped(app, "Food bought", app.assets.font_2, 222, 0xE0);
                kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, (u32)(i32)trade_amt), 0x7D);
            }
            app.hud.text_x = 0x82;
            font_draw_clipped(app, "Max. trade", app.assets.font_2, 222, 0xE0);
            kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, (u32)(i32)r->max_trade), 0xDC);
        }

        app.hud.text_y = (u16)(app.hud.text_y + 15U);
        app.hud.text_x = 0x37;
        font_draw_clipped(app, "Income", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf1, (u32)(i32)r->income), 0xDC);

        app.hud.text_y = (u16)(app.hud.text_y + 10U);
        app.hud.text_x = 0x37;
        font_draw_clipped(app, "Gold", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf1, (u32)r->gold), 0xDC);

        app.hud.text_y = (u16)(app.hud.text_y + 10U);
        app.hud.text_x = 0x37;
        font_draw_clipped(app, "Vault storage", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf1, r->vault_cap), 0xDC);

        app.hud.text_y = (u16)(app.hud.text_y + 10U);
        app.hud.text_x = 0x37;
        font_draw_clipped(app, "Fund Access", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, build_menu_get_region_fund(app, r->self_idx)), 0xDC);

        app.hud.text_y = (u16)(app.hud.text_y + 10U);
        app.hud.text_x = 0x37;
        font_draw_clipped(app, "Common fund", app.assets.font_2, 222, 0xE0);
        kingdom_draw_rjust(app, kingdom_fmt_commas(buf2, (u32)COMMON_FUND), 0xDC);

        preg = kingdom_find_player_region(app);
        app.hud.text_y = (u16)(app.hud.text_y + 15U);
        if (r->castle_rank != 0 && preg != 0xFF && app.world.regions[preg]->castle_rank < 9) {
            kingdom_draw_rjust_col(app, "popularity", 0x7D, 0xE0);
            kingdom_draw_rjust_col(app, "city blocks", 0xDC, 0xE0);

            app.hud.text_y = (u16)(app.hud.text_y + 10U);
            app.hud.text_x = 0x11;
            font_draw_clipped(app, "Current", app.assets.font_2, 222, 0xE0);
            kingdom_draw_rjust(app, AssetStore::sprintf(buf1, "%d%%", (int)kingdom_get_popularity(app)), 0x7D);
            kingdom_draw_rjust(app, AssetStore::sprintf(buf1, "%d", (int)app.world.player_bldg_count), 0xDC);

            app.hud.text_y = (u16)(app.hud.text_y + 10U);
            app.hud.text_x = 0x11;
            font_draw_clipped(app, "to promote", app.assets.font_2, 222, 0xE0);
            kingdom_draw_rjust(app, AssetStore::sprintf(buf1, "%d%%", (int)victory_needed_popularity(app)), 0x7D);
            kingdom_draw_rjust(app, AssetStore::sprintf(buf1, "%d", (int)victory_needed_buildings(app)), 0xDC);
        }
    }
    app.plat.video.present();
}

/* -------------------------------------------------------------------------
 * lord_can_raise_stat
 * Return 1 if stat_idx (< 18) can be raised by lowering STR/INT/WIS (> 10).
 * ------------------------------------------------------------------------- */
i16 lord_can_raise_stat(u8 stat_idx, void *reg)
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
 * lord_adjust_stats_ui
 * Interactive D&D prime-requisite ability score adjustment (2-for-1 trade).
 * ------------------------------------------------------------------------- */
i16 lord_adjust_stats_ui(GameApp &app, void *reg)
{
    Region *r = (Region *)reg;
    const char *items[4];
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

        if (lord_can_raise_stat(s_prime1[cls], r)) {
            stat_map[nitems] = s_prime1[cls];
            items[nitems] = s_stat_names[s_prime1[cls]];
            nitems++;
        }
        if (s_prime2[cls] != -1 && lord_can_raise_stat((u8)s_prime2[cls], r)) {
            stat_map[nitems] = (u8)s_prime2[cls];
            items[nitems] = s_stat_names[(u8)s_prime2[cls]];
            nitems++;
        }
        if (nitems == 1) {
            return 1;
        }

        unit_card_msg(app, "You may raise a primary ability by trading two points of another ability. Select ability to increase.");
        choice = menu_run(app, items, (i16)nitems, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        if (choice == 1) {
            return 1;
        }

        chosen_up = stat_map[choice - 1];
        unit_card_msg(app, "Select ability to adjust downwards by two points.");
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
        choice = menu_run(app, items, (i16)nitems, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        if (choice != 1) {
            r->abilities[chosen_up]++;
            r->abilities[stat_map[choice - 1]] = (u8)(r->abilities[stat_map[choice - 1]] - 2U);
            kingdom_enter_card_mode(app);
            lord_draw_sheet(app, r);
        }
    }
}

/* -------------------------------------------------------------------------
 * lord_pick_alignment_ui
 * Let the player pick Lawful / Neutral / Chaotic alignment.
 * ------------------------------------------------------------------------- */
i16 lord_pick_alignment_ui(GameApp &app, void *reg)
{
    Region *r = (Region *)reg;
    u8 choice;
    u8 confirm;

    do {
        unit_card_msg(app, "Select an alignment.");
        choice = menu_run(app, s_align_names, 3, NULL, 0);
        if (choice == 0) {
            return 0;
        }
        r->alignment = (u8)(choice - 1);
        r->sheet_flags |= to_raw(SheetFlag::Align);
        if (app.world.player_party_count != 0) {
            return 1;
        }
        unit_card_msg(app, s_align_desc[choice - 1]);
        confirm = menu_run(app, s_ok_try, 2, NULL, 0);
        if (confirm == 0) {
            return 0;
        }
    } while (confirm != 1);
    return 1;
}

/* -------------------------------------------------------------------------
 * lord_pick_gender_ui
 * Let the player pick Male or Female gender.
 * ------------------------------------------------------------------------- */
i16 lord_pick_gender_ui(GameApp &app, void *reg)
{
    Region *r = (Region *)reg;
    u8 choice;

    unit_card_msg(app, "Male or female?");
    choice = menu_run(app, s_sex_names, 2, NULL, 0);
    if (choice != 0) {
        r->gender = (u8)(choice - 1);
    }
    return (choice != 0) ? 1 : 0;
}

/* -------------------------------------------------------------------------
 * lord_wisdom_save_mod
 * Standard D&D Rules Cyclopedia ability modifier table (-3..+3).
 * ------------------------------------------------------------------------- */
i8 lord_wisdom_save_mod(u8 stat_val)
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
 * lord_roll_hp
 * Roll hit points for a lord (level dice + CON modifier, min 1 per level).
 * ------------------------------------------------------------------------- */
void lord_roll_hp(GameApp &app, void *reg)
{
    Region *r = (Region *)reg;
    int total = 0;
    int i;
    int roll;

    for (i = 0; i < (int)r->level; i++) {
        roll = (int)app.engine.rand_range((u16)s_hd_by_class[(u8)r->char_class]) +
               (int)lord_wisdom_save_mod(r->abilities[4]) + 1;
        if (roll < 1) {
            roll = 1;
        }
        total += roll;
    }
    r->cur_hp = (u8)total;
    r->max_hp = (u8)total;
    r->sheet_flags |= to_raw(SheetFlag::Hp);
}

/* -------------------------------------------------------------------------
 * lord_class_to_unit_type
 * Map player class (0..6) to base UnitDef index.
 * ------------------------------------------------------------------------- */
u8 lord_class_to_unit_type(u8 cls)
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
 * lord_create
 * Full interactive character creation wizard: roll stats, pick class,
 * adjust prime requisites, alignment, gender, name, confirm.
 * ------------------------------------------------------------------------- */
std::unique_ptr<Region> lord_create(GameApp &app)
{
    u8 codes[12];
    const char *items[11];
    char msg_buf[80];
    int i;
    int nitems;
    u16 choice;
    char *name_in;

    app.audio.purge(1);
    minimap_refresh_2d(app);
    auto reg_owner = std::make_unique<Region>();
    Region *reg = reg_owner.get();

    do {
        for (;;) {
            memset(reg, 0, sizeof(Region));
            reg->self_idx = 0xFF;

            for (;;) {
                if (app.world.lord_roll_seed == 0U) {
                    app.world.lord_roll_seed = app.plat.input.ticks();
                }
                app.rng.seed(app.world.lord_roll_seed);
                kingdom_enter_card_mode(app);
                lord_roll_stats(app, reg);
                lord_draw_sheet(app, reg);

                codes[0] = 1;
                items[0] = "Reroll";
                codes[1] = 0;
                items[1] = NULL;
                nitems = 2;

                for (i = 0; i < 4; i++) {
                    codes[nitems] = (u8)(i + 2);
                    items[nitems] = kClassNames[i];
                    nitems++;
                }

                codes[nitems] = 6;
                items[nitems] = (reg->abilities[4] >= 9) ? kClassNames[4] : NULL;
                nitems++;

                codes[nitems] = 7;
                items[nitems] = (reg->abilities[1] >= 9) ? kClassNames[5] : NULL;
                nitems++;

                codes[nitems] = 8;
                items[nitems] = (reg->abilities[4] >= 9 && reg->abilities[3] >= 9) ? kClassNames[6] : NULL;
                nitems++;

                unit_card_msg(app, "Reroll ability scores, or select the character's class.");
                choice = (u16)menu_run(app, items, (i16)nitems, NULL, 0);
                if (choice != 0) {
                    choice = (u16)codes[choice - 1];
                }
                if (choice == 0) {
                    return nullptr;
                }
                if (choice != 1) {
                    break;
                }
                app.world.lord_roll_seed = 0U;
            }

            choice--;
            if (app.world.difficulty < 2) {
                reg->flags |= to_raw(RegionFlag::AutoExpand);
            } else {
                reg->flags |= (to_raw(RegionFlag::AutoBuild) | to_raw(RegionFlag::AutoExpand));
            }

            reg->char_class = (i8)(choice - 1);
            reg->unit_type = lord_class_to_unit_type((u8)reg->char_class);
            reg->level = 6;
            reg->xp = kXpTables[(u8)reg->char_class][reg->level - 1];
            reg->sheet_flags |= to_raw(SheetFlag::Xp);
            reg->sheet_flags |= to_raw(SheetFlag::Class);

            if (app.world.difficulty == 1) {
                reg->gold = 500;
            } else if (app.world.difficulty == 2) {
                reg->gold = 300;
            } else {
                reg->gold = 100;
            }
            reg->ai_build_grp = 7;
            reg->party_idx = 0xFF;

            lord_draw_sheet(app, reg);
            if (!lord_adjust_stats_ui(app, reg)) {
                break;
            }
            lord_roll_hp(app, reg);

            for (;;) {
                lord_draw_sheet(app, reg);
                if (!lord_pick_alignment_ui(app, reg)) {
                    break;
                }

            pick_gender:
                kingdom_enter_card_mode(app);
                lord_draw_sheet(app, reg);
                if (lord_pick_gender_ui(app, reg)) {
                    do {
                        kingdom_clear_input_area(app);
                        unit_card_msg(app, "Select the character's name.");
                        while ((name_in = dialog_prompt_text(app, NULL, 6, NULL)) == NULL) {
                            if (app.hud.input_cancelled != 0) {
                                if (app.hud.dialog_cancelled == 0) {
                                    goto pick_gender;
                                }
                                return nullptr;
                            }
                            kingdom_clear_input_area(app);
                            unit_card_msg(app, "Please type your character's name. Esc go back.");
                        }

                        unit_card_msg(app, "");
                        strncpy(reg->name, name_in, 0x27);
                        reg->name[0x27] = '\0';
                        app.assets.free(name_in);

                        unit_card_msg(app, AssetStore::sprintf(msg_buf, "Keep %s.", reg->name));
                        choice = (u16)menu_run(app, s_keep_disc, 2, NULL, 0);
                        if (choice != 0) {
                            if (choice != 2) {
                                reg->sheet_flags |= to_raw(SheetFlag::Name);
                                kingdom_enter_card_mode(app);
                                lord_draw_sheet(app, reg);
                                app.world.lord_roll_seed = 0U;
                                return reg_owner;
                            }
                            break;
                        }
                    } while (app.hud.dialog_cancelled == 0);
                    return nullptr;
                }
                if (app.hud.dialog_cancelled != 0) {
                    return nullptr;
                }
            }
            if (app.hud.dialog_cancelled != 0) {
                return nullptr;
            }
        }
    } while (app.hud.dialog_cancelled == 0);

    return nullptr;
}

/* -------------------------------------------------------------------------
 * kingdom_click_lord_row
 * Open the leader status screen when clicking a lord slot in the sidebar.
 * ------------------------------------------------------------------------- */
void kingdom_click_lord_row(GameApp &app, u8 reg_idx)
{
    orders_flush_cur_tile(app);
    hud_clear_card_bg(app);
    app.stop_audio();
    app.audio.set_midi_loop_track(-1);
    app.hud.saved_active_party = app.hud.active_party;
    app.hud.saved_party_mode = app.hud.party_mode;
    app.hud.vga_fb = app.screen_fb();
    kingdom_show_leader(app, reg_idx);
    if (app.hud.force_exit_card == 0) {
        unit_card_close(app);
        view_redraw_all(app);
    }
}

/* -------------------------------------------------------------------------
 * kingdom_overview
 * Handle clicking the Stronghold / Kingdom button: inspect lord at cursor
 * or create/place a new stronghold leader.
 * ------------------------------------------------------------------------- */
void kingdom_overview(GameApp &app)
{
    int i;
    Region *reg;
    u16 choice;

    sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());
    orders_flush_cur_tile(app);
    hud_clear_card_bg(app);
    app.stop_audio();
    app.audio.set_midi_loop_track(-1);
    app.hud.saved_active_party = app.hud.active_party;
    app.hud.saved_party_mode = app.hud.party_mode;
    app.hud.vga_fb = app.screen_fb();

    for (i = 0; i < (int)app.world.region_count; i++) {
        reg = app.world.regions[i].get();
        if (reg->is_active != 0 &&
            reg->castle_x == app.world.map_seed_y &&
            reg->castle_y == app.world.map_seed_x) {
            if (app.hud.debug_level_up != 0) {
                reg->gold = (i32)((u32)reg->gold + 10000U);
                app.hud.debug_level_up = 0;
            }
            kingdom_show_leader(app, (u8)i);
            unit_card_close(app);
            view_redraw_all(app);
            return;
        }
    }

    unit_card_draw_bg(app);
    if (app.world.pending_place_reg == 0) {
        if (app.world.player_party_count >= app.world.max_party_members) {
            view_redraw_all(app);
            return;
        }
        auto reg_owner = lord_create(app);
        if (!reg_owner) {
            unit_card_close(app);
            view_redraw_all(app);
            return;
        }
        i = 0;
        while (i < (int)app.world.region_count && app.world.regions[i]->sheet_flags != 0) {
            i++;
        }
        if (i < (int)app.world.region_count) {
            app.world.pending_place_reg = (u8)(i + 1);
        } else {
            if (app.world.region_count >= 80) {
                app.fatal_error(0x1D);
            }
            app.world.pending_place_reg = (u8)(app.world.region_count + 1);
            app.world.region_count = app.world.pending_place_reg;
        }
        reg_owner->sheet_flags |= to_raw(SheetFlag::Active);
        reg_owner->self_idx = (u8)(app.world.pending_place_reg - 1);
        app.world.regions[app.world.pending_place_reg - 1] = std::move(reg_owner);
        reg = app.world.regions[app.world.pending_place_reg - 1].get();
        if (app.world.player_party_count == 0) {
            reg->castle_rank = 1;
        }
        app.world.player_party_count++;
    } else {
        kingdom_enter_card_mode(app);
        reg = app.world.regions[app.world.pending_place_reg - 1].get();
        lord_draw_sheet(app, reg);
    }

    unit_card_msg(app, app.assets.fmt_temp("Place %s here.", reg->name));
    choice = (u16)menu_run(app, s_place_cont, 2, NULL, 0);
    if (choice == 1) {
        if (app.world.player_party_count == 1) {
            place_stronghold(app, 2);
        } else {
            place_stronghold(app, 1);
        }
        view_redraw_all(app);
    } else {
        unit_card_close(app);
        view_redraw_all(app);
    }
}

/* -------------------------------------------------------------------------
 * kingdom_find_player_region
 * Return region index of the primary player stronghold (reg->castle_rank != 0),
 * or 0xFF if none exists.
 * ------------------------------------------------------------------------- */
u8 kingdom_find_player_region(GameApp &app)
{
    u8 i;

    for (i = 0; i < app.world.region_count; i++) {
        if (app.world.regions[i]->castle_rank != 0) {
            return i;
        }
    }
    return 0xFF;
}

/* -------------------------------------------------------------------------
 * kingdom_find_next_leader
 * Find the next active non-capital leader of the same side after cur_reg.
 * ------------------------------------------------------------------------- */
u8 kingdom_find_next_leader(GameApp &app, u8 cur_reg)
{
    u8 preg = kingdom_find_player_region(app);
    u8 side = app.world.regions[cur_reg]->side;
    u8 i = cur_reg;

    do {
        if (i < app.world.region_count && i != preg && i != cur_reg &&
            app.world.regions[i]->is_active != 0 && app.world.regions[i]->side == side) {
            return i;
        }
        i++;
        if (i >= app.world.region_count) {
            i = 0;
        }
    } while (i != cur_reg);
    return 0xFF;
}

/* -------------------------------------------------------------------------
 * kingdom_show_leader
 * Interactive leader status screen: Next Leader, Auto-build toggle,
 * Census, Property, Total Census, All Property, Help, Done.
 * ------------------------------------------------------------------------- */
void kingdom_show_leader(GameApp &app, u8 reg_idx)
{
    const char *items[10];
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

    minimap_refresh_2d(app);
    pop = kingdom_get_popularity(app);
    unit_card_draw_bg(app);
    app.hud.saved_map_y = app.world.map_seed_y;
    app.hud.saved_map_x = app.world.map_seed_x;
    played_snd = 0;
    app.hud.force_exit_card = 0;
    custom_prompt = 0;

    do {
        kingdom_enter_card_mode(app);
        reg = app.world.regions[reg_idx].get();
        if (reg->side == 0) {
            app.world.map_seed_y = reg->castle_x;
            app.world.map_seed_x = reg->castle_y;
        } else {
            app.world.map_seed_y = app.hud.saved_map_y;
            app.world.map_seed_x = app.hud.saved_map_x;
        }

        app.hud.unit_filter_reg = (i8)reg_idx;
        app.hud.unit_filter_mode = (i8)0xFE;
        minimap_refresh_2d(app);
        app.hud.unit_filter_reg = -1;
        app.hud.unit_filter_mode = -1;

        lord_draw_sheet(app, reg);
        preg = kingdom_find_player_region(app);

        if (custom_prompt == 0) {
            if (preg == reg_idx) {
                if ((u8)app.world.victory_recorded == 0) {
                    AssetStore::sprintf(prompt_buf, "Year %d. %s",
                                       (int)(app.world.game_year + 1),
                                       s_align_desc[reg->alignment]);
                } else {
                    AssetStore::sprintf(prompt_buf, "Year %d. This leader %s",
                                       (int)(app.world.game_year + 1),
                                       s_align_win[reg->alignment]);
                }
            } else {
                prompt_buf[0] = '\0';
            }
        }

        nitems = 0;
        if (reg->side == 0 && preg != 0xFF && preg != reg_idx) {
            items[nitems] = kCastleTitles[app.world.regions[preg]->castle_rank][app.world.regions[preg]->gender];
        } else {
            items[nitems] = NULL;
        }
        codes[nitems++] = 2;

        if (reg->side == 0 && kingdom_find_next_leader(app, reg_idx) != 0xFF) {
            items[nitems] = "Next Leader";
        } else {
            items[nitems] = NULL;
        }
        codes[nitems++] = 3;

        if (reg->side == 0) {
            if ((reg->flags & to_raw(RegionFlag::AutoBuild)) == 0) {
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
            if ((int)victory_needed_popularity(app) <= (int)pop) {
                app.hud.menu_open_snd = 0x41;
            } else if ((int)pop <= 30) {
                app.hud.menu_open_snd = 0x5B;
            } else {
                app.hud.menu_open_snd = 0x3C;
            }
            app.audio.set_dig_loop_track(0x3C);
            played_snd = 1;
        }

        choice = menu_run(app, items, (i16)nitems, prompt_buf, 0);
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
            reg_idx = kingdom_find_next_leader(app, reg_idx);
            stay = 1;
            break;

        case 4:
            kingdom_show_census(app, reg_idx);
            if (app.hud.force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 5:
            kingdom_show_property(app, reg_idx);
            if (app.hud.force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 6:
            kingdom_show_census(app, 0xFF);
            if (app.hud.force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 7:
            kingdom_show_property(app, 0xFF);
            if (app.hud.force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 8:
            reg->flags ^= to_raw(RegionFlag::AutoBuild);
            if ((reg->flags & to_raw(RegionFlag::AutoBuild)) == 0) {
                AssetStore::sprintf(prompt_buf, "%s will now build homes automatically.",
                                   unit_format_lord_name(name_buf, reg));
            } else {
                AssetStore::sprintf(prompt_buf, "%s will no longer build houses automatically.",
                                   unit_format_lord_name(name_buf, reg));
            }
            custom_prompt = 1;
            stay = 1;
            break;

        case 10:
            help_run_menu(app);
            stay = 1;
            break;

        default:
            break;
        }
    } while (stay != 0);

    if (app.hud.force_exit_card == 0) {
        app.world.map_seed_y = app.hud.saved_map_y;
        app.world.map_seed_x = app.hud.saved_map_x;
        minimap_refresh_2d(app);
        app.stop_audio();
    }
}

/* -------------------------------------------------------------------------
 * kingdom_fmt_commas
 * Format signed 32-bit integer into buf with thousands commas.
 * ------------------------------------------------------------------------- */
char *kingdom_fmt_commas(char *buf, u32 val)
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
 * kingdom_count_units_band
 * Count units and total headcount in [min_lvl..max_lvl] for reg_idx (or -1).
 * ------------------------------------------------------------------------- */
void kingdom_count_units_band(GameApp &app, char reg_idx, u8 min_lvl, u8 max_lvl,
                            i16 *out_units, i16 *out_pop)
{
    u16 i;
    Unit *u;

    *out_units = 0;
    *out_pop = 0;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if ((i8)reg_idx == -1) {
            if (kUnitDefs[u->unit_type].side == 0 &&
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
 * kingdom_count_bldg_group
 * Count completed and under-construction buildings by group and tier (1..3).
 * ------------------------------------------------------------------------- */
i16 kingdom_count_bldg_group(GameApp &app, char reg_idx, u8 grp,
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

    for (i = 0xF8U; i < app.world.tile_def_count; i++) {
        td = &app.world.tile_defs[i];
        if ((i8)reg_idx == -1) {
            if (td->region_idx != 0xFF && app.world.regions[td->region_idx]->side == 0) {
                bid = td->bldg_id;
                if (kBldgDefs[bid].group_id == grp) {
                    total++;
                    tier = kBldgDefs[bid].tier;
                    if (tier == 1)      (*l1)++;
                    else if (tier == 2) (*l2)++;
                    else if (tier == 3) (*l3)++;
                }
            }
        } else {
            if (td->region_idx == (u8)reg_idx) {
                bid = td->bldg_id;
                if (kBldgDefs[bid].group_id == grp) {
                    total++;
                    tier = kBldgDefs[bid].tier;
                    if (tier == 1)      (*l1)++;
                    else if (tier == 2) (*l2)++;
                    else if (tier == 3) (*l3)++;
                }
            }
        }
    }

    for (i = 0; i < app.world.build_queue_count; i++) {
        if (app.world.build_queue[i].region_idx == (u8)reg_idx) {
            bid = app.world.build_queue[i].bldg_id;
            if (kBldgDefs[bid].group_id == grp) {
                (*btot)++;
                tier = kBldgDefs[bid].tier;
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
 * kingdom_show_property
 * Display 3-page property summary and interactive building-type highlight.
 * ------------------------------------------------------------------------- */
void kingdom_show_property(GameApp &app, u8 reg_idx)
{
    const char *items[35];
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
    kingdom_enter_card_mode(app);
    page = 0;

    do {
        if (choice == 2 || choice == 3 || choice == 4) {
            if (app.hud.card_mode == 0) {
                kingdom_enter_card_mode(app);
            } else {
                sprite_blit(app, app.assets.talkwin_bg, 0, 0, &app.hud.screen_rect, 16, 0);
            }

            app.hud.text_y = 0x0C;
            app.hud.text_x = 0x11;
            if (reg_idx == 0xFF) {
                font_draw_clipped(app, "All property.", app.assets.font_2, 222, 0x50);
            } else {
                reg = app.world.regions[reg_idx].get();
                font_draw_clipped(app, 
                    AssetStore::sprintf(hdr_buf, "Buildings belonging to %s%s",
                                       lord_get_title(reg),
                                       build_menu_fit_text(num_buf, reg->name, app.assets.font_2, 105, 3)),
                    app.assets.font_2, 222, 0x50);
            }

            app.hud.text_y = (u16)(app.hud.text_y + 12U);
            app.hud.text_x = 0x11;
            font_draw_clipped(app, "Buildings", app.assets.font_2, 222, 0xE0);
            kingdom_draw_rjust_col(app, "Total",   100, 0xE0);
            kingdom_draw_rjust_col(app, "Level 1", 140, 0xE0);
            kingdom_draw_rjust_col(app, "Level 2", 180, 0xE0);
            kingdom_draw_rjust_col(app, "Level 3", 220, 0xE0);
            app.hud.text_y = (u16)(app.hud.text_y + 12U);

            if (choice == 4)      base = 26;
            else if (choice == 3) base = 13;
            else                  base = 0;

            for (i = 0; i < 13; i++) {
                if (base + i < 30) {
                    app.hud.text_x = 0x11;
                    font_draw_clipped(app, s_prop_groups[base + i].label, app.assets.font_2, 222, 0xE0);
                    total = kingdom_count_bldg_group(app, (char)reg_idx,
                                                   s_prop_groups[base + i].group_id,
                                                   &c1, &c2, &c3, &btot, &b1, &b2, &b3);
                    if (btot == 0) {
                        kingdom_draw_rjust(app, kingdom_fmt_commas(num_buf, (u32)(i32)total), 100);
                    } else {
                        kingdom_draw_rjust(app, AssetStore::sprintf(hdr_buf, "%d (%d)", (int)total, (int)btot), 100);
                    }
                    if (s_prop_groups[base + i].has_levels != 0) {
                        if (b1 == 0) {
                            kingdom_draw_rjust(app, kingdom_fmt_commas(num_buf, (u32)(i32)c1), 140);
                        } else {
                            kingdom_draw_rjust(app, AssetStore::sprintf(hdr_buf, "%d (%d)", (int)c1, (int)b1), 140);
                        }
                        if (b2 == 0) {
                            kingdom_draw_rjust(app, kingdom_fmt_commas(num_buf, (u32)(i32)c2), 180);
                        } else {
                            kingdom_draw_rjust(app, AssetStore::sprintf(hdr_buf, "%d (%d)", (int)c2, (int)b2), 180);
                        }
                        if (b3 == 0) {
                            kingdom_draw_rjust(app, kingdom_fmt_commas(num_buf, (u32)(i32)c3), 220);
                        } else {
                            kingdom_draw_rjust(app, AssetStore::sprintf(hdr_buf, "%d (%d)", (int)c3, (int)b3), 220);
                        }
                    }
                    app.hud.text_y = (u16)(app.hud.text_y + 12U);
                }
            }
            app.plat.video.present();
        } else if (choice == 5) {
            kingdom_highlight_property(app, (char)reg_idx, 0xFE);
            app.hud.menu_allow_map_click = 1;
        } else {
            kingdom_highlight_property(app, (char)reg_idx, (i16)s_prop_groups[choice - 6].group_id);
            app.hud.menu_allow_map_click = 1;
        }

        app.audio.set_dig_loop_track(0x3C);
        choice = menu_run_paged(app, items, 35, NULL, &page);
        app.hud.menu_allow_map_click = 0;
    } while (choice != 0 && choice != 1 && choice != 0xFE);

    if (app.hud.card_mode == 0 && choice != 0xFE) {
        kingdom_enter_card_mode(app);
    }
    if (choice == 0xFE) {
        app.hud.force_exit_card = 1;
    }
}

/* -------------------------------------------------------------------------
 * kingdom_highlight_property
 * Highlight buildings of group `grp` (or 0xFE = damaged) on the overview map.
 * ------------------------------------------------------------------------- */
void kingdom_highlight_property(GameApp &app, char reg_idx, i16 grp)
{
    char msg_buf[256];
    i16 saved_x;
    i16 saved_y;
    int i;

    app.hud.bldg_filter_type = (i8)grp;
    app.hud.bldg_filter_reg = (i8)reg_idx;
    if (app.hud.card_mode != 0) {
        unit_card_close(app);
    }

    saved_y = app.world.map_seed_y;
    saved_x = app.world.map_seed_x;
    app.world.map_seed_y = app.hud.saved_map_y;
    app.world.map_seed_x = app.hud.saved_map_x;
    render2d_draw_overview_map(app);
    app.world.map_seed_y = saved_y;
    app.world.map_seed_x = saved_x;

    app.hud.bldg_filter_type = -1;
    app.hud.bldg_filter_reg = -1;

    if (grp == 0xFE) {
        if ((i8)reg_idx == -1) {
            msg_show_vga(app, "The damaged structures belonging to all leaders are highlighted in red.");
        } else {
            msg_show_vga(app, 
                AssetStore::sprintf(msg_buf,
                                   "The damaged structures belonging to %s the %s are highlighted in red.",
                                   app.world.regions[(u8)reg_idx]->name,
                                   region_get_class_name(app, (u8)reg_idx)));
        }
    } else {
        i = 0;
        while (i < 30 && (int)s_prop_groups[i].group_id != (int)grp) {
            i++;
        }
        if (i != 30) {
            if ((i8)reg_idx == -1) {
                msg_show_vga(app, 
                    AssetStore::sprintf(msg_buf,
                                       "The %s belonging to all leaders are highlighted in red.",
                                       s_prop_groups[i].label));
            } else {
                msg_show_vga(app, 
                    AssetStore::sprintf(msg_buf,
                                       "The %s belonging to %s the %s are highlighted in red.",
                                       s_prop_groups[i].label,
                                       app.world.regions[(u8)reg_idx]->name,
                                       region_get_class_name(app, (u8)reg_idx)));
            }
        }
    }
    app.plat.video.present();
}

/* -------------------------------------------------------------------------
 * kingdom_show_census
 * Display level-band census summary and interactive unit map filter.
 * ------------------------------------------------------------------------- */
void kingdom_show_census(GameApp &app, u8 reg_idx)
{
    char fit_buf[120];
    char line_buf[120];
    const char *items[16];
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
    const char *band_lbl;

    is_demi = 0;
    if (reg_idx == 0xFF) {
        nbands = 12;
    } else if (app.world.regions[reg_idx]->char_class == -1) {
        nbands = 12;
    } else {
        u8 cls = (u8)app.world.regions[reg_idx]->char_class;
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
            u8 cls = (u8)app.world.regions[reg_idx]->char_class;
            items[nitems] = s_demi_bands[cls - 4][i - 5];
        }
        nitems++;
    }

    choice = 2;
    kingdom_enter_card_mode(app);
    page = 0;

    do {
        if (choice == 2) {
            if (app.hud.card_mode == 0) {
                kingdom_enter_card_mode(app);
            }
            app.hud.text_y = 0x0C;
            app.hud.text_x = 0x11;
            if (reg_idx == 0xFF) {
                font_draw_clipped(app, "Total population.", app.assets.font_2, 222, 0x50);
            } else {
                reg = app.world.regions[reg_idx].get();
                font_draw_clipped(app, 
                    AssetStore::sprintf(line_buf, "%s population, loyal to %s%s",
                                       kClassNames[(u8)reg->char_class],
                                       lord_get_title(reg),
                                       build_menu_fit_text(fit_buf, reg->name, app.assets.font_2, 75, 3)),
                    app.assets.font_2, 222, 0x50);
            }

            app.hud.text_y = (u16)(app.hud.text_y + 12U);
            w = font_measure_str("UNITS", app.assets.font_2);
            app.hud.text_x = (u16)(0x89 - w);
            font_draw_clipped(app, "UNITS", app.assets.font_2, 222, 0xE0);
            w = font_measure_str("POPULATION", app.assets.font_2);
            app.hud.text_x = (u16)(0xD4 - w);
            font_draw_clipped(app, "POPULATION", app.assets.font_2, 222, 0xE0);
            app.hud.text_y = (u16)(app.hud.text_y + 12U);

            for (i = 0; i < (int)nbands; i++) {
                app.hud.text_x = 0x11;
                if (i < 5 || is_demi == 0) {
                    band_lbl = s_std_bands[i];
                } else {
                    u8 cls = (u8)app.world.regions[reg_idx]->char_class;
                    band_lbl = s_demi_bands[cls - 4][i - 5];
                }
                font_draw_clipped(app, band_lbl, app.assets.font_2, 319, 0xE0);

                kingdom_count_units_band(app, (char)reg_idx, s_band_min[i], s_band_max[i],
                                       &u_cnt, &pop_cnt);
                AssetStore::sprintf(line_buf, "%d", (int)u_cnt);
                w = font_measure_str(line_buf, app.assets.font_2);
                app.hud.text_x = (u16)(0x89 - w);
                font_draw_clipped(app, line_buf, app.assets.font_2, 222, 0x50);

                AssetStore::sprintf(line_buf, "%d", (int)pop_cnt);
                w = font_measure_str(line_buf, app.assets.font_2);
                app.hud.text_x = (u16)(0xD4 - w);
                font_draw_clipped(app, line_buf, app.assets.font_2, 222, 0x50);

                app.hud.text_y = (u16)(app.hud.text_y + 12U);
            }
            app.plat.video.present();
        } else if (choice == 3) {
            app.hud.menu_allow_map_click = 1;
            kingdom_highlight_census(app, (char)reg_idx, 0xFE, items[choice - 1]);
        } else {
            app.hud.menu_allow_map_click = 1;
            kingdom_highlight_census(app, (char)reg_idx, (i16)((int)choice - 4), items[choice - 1]);
        }

        app.audio.set_dig_loop_track(0x3C);
        choice = menu_run_paged(app, items, (i16)nitems, NULL, &page);
        app.hud.menu_allow_map_click = 0;
    } while (choice != 0 && choice != 1 && choice != 0xFE);

    if (choice == 0xFE) {
        app.hud.force_exit_card = 1;
    }
}

/* -------------------------------------------------------------------------
 * kingdom_highlight_census
 * Filter and display units matching band (0xFE = all) on the overview map.
 * ------------------------------------------------------------------------- */
void kingdom_highlight_census(GameApp &app, char reg_idx, i16 band, const char *label)
{
    char msg_buf[256];
    i16 saved_x;
    i16 saved_y;

    app.hud.unit_filter_mode = (i8)band;
    app.hud.unit_filter_reg = (i8)reg_idx;
    if (app.hud.card_mode != 0) {
        unit_card_close(app);
    }

    saved_y = app.world.map_seed_y;
    saved_x = app.world.map_seed_x;
    app.world.map_seed_y = app.hud.saved_map_y;
    app.world.map_seed_x = app.hud.saved_map_x;
    render2d_draw_overview_map(app);
    app.world.map_seed_y = saved_y;
    app.world.map_seed_x = saved_x;

    app.hud.unit_filter_mode = -1;
    app.hud.unit_filter_reg = -1;

    if (band == 0xFE) {
        if ((i8)reg_idx == -1) {
            msg_show_vga(app, "All units are displayed.");
        } else {
            msg_show_vga(app, 
                AssetStore::sprintf(msg_buf,
                                   "All units loyal to %s the %s are displayed.",
                                   app.world.regions[(u8)reg_idx]->name,
                                   region_get_class_name(app, (u8)reg_idx)));
        }
    } else if ((i8)reg_idx == -1) {
        msg_show_vga(app, 
            AssetStore::sprintf(msg_buf, "Only units of %s are displayed.", label));
    } else {
        msg_show_vga(app, 
            AssetStore::sprintf(msg_buf,
                               "Only units of %s loyal to %s the %s are displayed.",
                               label,
                               app.world.regions[(u8)reg_idx]->name,
                               region_get_class_name(app, (u8)reg_idx)));
    }
    app.plat.video.present();
}

} // namespace stronghold
