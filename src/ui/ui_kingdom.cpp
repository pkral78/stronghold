/*
 * ui_kingdom.cpp: KingdomScreen — kingdom overview, character creation,
 *                 lord sheet, property summary, and census browser.
 */
#include <cstdint>
#include <cstring>

#include "kingdom_screen.hpp"
#include "asset_store.hpp"
#include "audio.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

namespace {

struct PropGroupInfo {
    u8          group_id;
    u8          has_levels;
    const char *label;
};

constexpr const char *s_align_names[3] = { "Lawful", "Neutral", "Chaotic" };
constexpr const char *s_sex_names[2]   = { "Male", "Female" };
constexpr const char *s_stat_names[6]  = { "STR", "INT", "WIS", "DEX", "CON", "CHA" };

constexpr const char *s_class_titles[7][2] = {
    { "Lord ",         "Lady "         },
    { "Wizard ",       "Maga "         },
    { "Patriarch ",    "Matriarch "    },
    { "Master Thief ", "Master Thief " },
    { "Dwarf Lord ",   "Dwarf Lady "   },
    { "Lord Wizard ",  "Lady Maga "    },
    { "Sheriff ",      "Sheriff "      }
};

constexpr u8 s_prime1[7]      = { 0, 1, 2, 3, 0, 0, 0 };
constexpr i8 s_prime2[7]      = { -1, -1, -1, -1, -1, 1, 3 };
constexpr u8 s_hd_by_class[7] = { 8, 4, 6, 4, 8, 6, 6 };

constexpr const char *s_align_desc[3] = {
    "A LAWFUL leader must achieve the rank of EMPEROR.",
    "A NEUTRAL leader must destroy all enemies and achieve the rank of EMPEROR.",
    "A CHAOTIC leader must destroy all enemies."
};

constexpr const char *s_align_win[3] = {
    "has achieved the rank of EMPEROR.  Congratulations!",
    "has destroyed all enemies and has achieved EMPEROR. Congratulations!",
    "has destroyed all enemies.  Congratulations!"
};

constexpr const char *s_ok_try[2]     = { "OK", "Try Again" };
constexpr const char *s_keep_disc[2]  = { "Keep", "Discard" };
constexpr const char *s_place_cont[2] = { "Place", "Continue" };

constexpr PropGroupInfo s_prop_groups[30] = {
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

constexpr const char *s_prop_fixed[5] = {
    "Done", "Summary 1", "Summary 2", "Summary 3", "Damage"
};

constexpr u8 s_band_min[12] = { 0, 2, 3, 4, 5,  6, 11, 16, 20, 26, 31,  36 };
constexpr u8 s_band_max[12] = { 1, 2, 3, 4, 5, 10, 15, 20, 25, 30, 35, 255 };

constexpr const char *s_std_bands[12] = {
    "level 1",      "level 2",      "level 3",      "level 4",
    "level 5",      "levels 6-10",  "levels 11-15", "levels 16-20",
    "levels 20-25", "levels 26-30", "levels 31-35", "level 36"
};

constexpr const char *s_demi_bands[3][4] = {
    { "levels 6-10", "levels 11-12f", "levels 12g-12k", "levels 12l-12m" },
    { "levels 6-10c", "levels 10d-10h", "levels 10i- 10m", nullptr },
    { "levels 6-8c",  "levels 8d-8h",   "levels 8i-8k",   nullptr }
};

constexpr u8 s_band_counts[7] = { 12, 12, 12, 12, 9, 8, 8 };

} // namespace

/* Draw the parchment card backdrop and load its palette onto the VGA screen. */
void KingdomScreen::enter_card_mode()
{
    u8 pal[768];
    void *pal_src;

    ui_.plat().video.set_truecolor_rect(0, 0, 0, 0, false);
    ui_.hud().bottom_bar_mode = 0xFF;
    ui_.unit_card().card_mode = 1;
    pal_src = ui_.assets().load(ui_.assets().dialog_btns[6]);
    ui_.renderer().palette().unpack_season_palette(pal_src, pal);
    gfx_fill_rect(12, 7, 222, 150, 0xEC, ui_.screen_fb());
    ui_.plat().video.set_palette(pal);
    ui_.renderer().blitter().blit(ui_.assets().talkwin_bg, 0, 0, &ui_.hud().screen_rect, 16, 0);
    ui_.renderer().blitter().blit(ui_.assets().talkwin_parts[2], 0, 0, &ui_.hud().screen_rect, 16, 0);
    ui_.renderer().blitter().blit(ui_.assets().talkwin_parts[1], 0, 0, &ui_.hud().screen_rect, 16, 0);
    ui_.plat().video.present();
}

/* Redraw the lower parchment area for name input prompts. */
void KingdomScreen::clear_input_area()
{
    RectBuf clip;

    clip.x1 = 12;
    clip.y1 = 99;
    clip.x2 = 222;
    clip.y2 = 150;
    clip.fb = ui_.screen_fb();
    ui_.renderer().blitter().blit(ui_.assets().talkwin_bg, 0, 0, &clip, 16, 0);
    ui_.plat().video.present();
}

/* Return English ordinal suffix ("st", "nd", "rd", "th") for number n. */
const char *KingdomScreen::ordinal_suffix(u8 n) noexcept
{
    int v = static_cast<int>(n);
    int m = v % 10;

    if (m == 1 && v != 11) return "st";
    if (m == 2 && v != 12) return "nd";
    if (m == 3 && v != 13) return "rd";
    return "th";
}

/* Return lord's display level capped at demihuman maximums (D=12, E=10, H=8). */
u8 KingdomScreen::capped_level(const Region *r) noexcept
{
    u8 cls = static_cast<u8>(r->char_class);
    u8 lvl = r->level;

    if (cls == 4 && lvl > 12) return 12;
    if (cls == 5 && lvl > 10) return 10;
    if (cls == 6 && lvl > 8)  return 8;
    return lvl;
}

/* Return 1 if demihuman lord has reached attack-rank letters. */
u8 KingdomScreen::has_rank(const Region *r) noexcept
{
    u8 cls = static_cast<u8>(r->char_class);
    u8 lvl = r->level;

    if (cls == 4 && lvl >= 12) return 1;
    if (cls == 5 && lvl >= 10) return 1;
    if (cls == 6 && lvl >= 8)  return 1;
    return 0;
}

/* Return demihuman attack-rank letter ('C'..'M'), or '0' if not applicable. */
char KingdomScreen::rank_letter(const Region *r) noexcept
{
    u8 cls = static_cast<u8>(r->char_class);
    u8 lvl = r->level;

    if (cls == 4 && lvl >= 12) return static_cast<char>(lvl + '7');
    if (cls == 5 && lvl >= 10) return static_cast<char>(lvl + '9');
    if (cls == 6 && lvl >= 8)  return static_cast<char>(lvl + '9');
    return '0';
}

/* Return noble/class title prefix string for a lord record. */
const char *KingdomScreen::get_title(const Region *r) noexcept
{
    i8 cls = r->char_class;

    if (cls == -1) {
        return "";
    }
    if (r->castle_rank == 0) {
        if (r->level < 9 && (cls != 6 || r->level < 8)) {
            return "";
        }
        return s_class_titles[static_cast<u8>(cls)][r->gender];
    }
    return kCastleTitles[r->castle_rank][r->gender];
}

/* Draw right-justified text in color 0x50 at text_y ending at right_x. */
void KingdomScreen::draw_rjust(const char *str, i16 right_x)
{
    i16 w = FontRenderer::measure_str(str, ui_.assets().font_2);
    ui_.hud().text_x = static_cast<u16>(right_x - w);
    ui_.renderer().font().draw_clipped(str, ui_.assets().font_2, 222, 0x50);
}

/* Draw right-justified text in custom color at text_y ending at right_x. */
void KingdomScreen::draw_rjust_col(const char *str, i16 right_x, u8 color)
{
    i16 w = FontRenderer::measure_str(str, ui_.assets().font_2);
    ui_.hud().text_x = static_cast<u16>(right_x - w);
    ui_.renderer().font().draw_clipped(str, ui_.assets().font_2, 222, color);
}

/* Render full character ability scores, title, alignment, class, economy,
 * and promotion progress onto the parchment card. */
void KingdomScreen::draw_lord_sheet(Region *r)
{
    const WorldState &world = ui_.engine().world();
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
            ui_.hud().text_x = 0x15;
            ui_.hud().text_y = static_cast<u16>(y);
            ui_.renderer().font().draw_clipped(s_stat_names[i], ui_.assets().font_2, 222, 0xE0);
            draw_rjust(AssetStore::sprintf(buf1, "%d", static_cast<int>(r->abilities[i])), 0x33);
            y += 10;
        }
    }

    ui_.hud().text_y = 0x0C;
    if ((flags & to_raw(SheetFlag::Name)) != 0) {
        ui_.hud().text_x = 0x15;
        title_w = FontRenderer::measure_str(get_title(r), ui_.assets().font_2);
        ui_.renderer().font().draw_clipped(
            AssetStore::sprintf(buf2, "%s%s, ",
                                get_title(r),
                                BuildMenu::fit_text(buf1, r->name, ui_.assets().font_2, static_cast<i16>(125 - title_w), 3)),
            ui_.assets().font_2, 222, 0x50);
    }

    if ((flags & to_raw(SheetFlag::Align)) != 0) {
        ui_.renderer().font().draw_clipped(ui_.assets().fmt_temp("%s ", s_align_names[r->alignment]),
                                           ui_.assets().font_2, 222, 0x50);
    }

    if ((flags & to_raw(SheetFlag::Class)) != 0) {
        ui_.renderer().font().draw_clipped(ui_.assets().fmt_temp("%s", kClassNames[static_cast<u8>(r->char_class)]),
                                           ui_.assets().font_2, 222, 0x50);
    }

    ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
    if ((flags & to_raw(SheetFlag::Active)) != 0 || ui_.engine().config().debug_flag != 0) {
        i16 trade_amt;

        ui_.hud().text_x = 0x37;
        ui_.renderer().font().draw_clipped("Population", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(AssetStore::sprintf(buf1, "%d", static_cast<int>(static_cast<i16>(r->population))), 0x7D);

        ui_.hud().text_x = 0x82;
        ui_.engine().economy().init_region_ai(r->self_idx);
        ui_.renderer().font().draw_clipped("Food prod.", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf2, static_cast<u32>(r->food_prod)), 0xDC);

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
        ui_.hud().text_x = 0x82;
        ui_.renderer().font().draw_clipped("Food stored", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf2, static_cast<u32>(r->food_stored)), 0xDC);

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
        ui_.hud().text_x = 0x37;
        ui_.renderer().font().draw_clipped("Housing", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(AssetStore::sprintf(buf1, "%d", static_cast<int>(static_cast<i16>(r->housing))), 0x7D);

        ui_.hud().text_x = 0x82;
        ui_.renderer().font().draw_clipped("Food storage", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf2, r->granary_cap), 0xDC);

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 15U);
        if (r->max_trade != 0) {
            ui_.hud().text_x = 0x37;
            trade_amt = r->last_trade;
            if (trade_amt < 0) {
                ui_.renderer().font().draw_clipped("Food sold", ui_.assets().font_2, 222, 0xE0);
                draw_rjust(fmt_commas(buf2, static_cast<u32>(static_cast<i32>(-static_cast<int>(trade_amt)))), 0x7D);
            } else {
                ui_.renderer().font().draw_clipped("Food bought", ui_.assets().font_2, 222, 0xE0);
                draw_rjust(fmt_commas(buf2, static_cast<u32>(static_cast<i32>(trade_amt))), 0x7D);
            }
            ui_.hud().text_x = 0x82;
            ui_.renderer().font().draw_clipped("Max. trade", ui_.assets().font_2, 222, 0xE0);
            draw_rjust(fmt_commas(buf2, static_cast<u32>(static_cast<i32>(r->max_trade))), 0xDC);
        }

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 15U);
        ui_.hud().text_x = 0x37;
        ui_.renderer().font().draw_clipped("Income", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf1, static_cast<u32>(static_cast<i32>(r->income))), 0xDC);

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
        ui_.hud().text_x = 0x37;
        ui_.renderer().font().draw_clipped("Gold", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf1, static_cast<u32>(r->gold)), 0xDC);

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
        ui_.hud().text_x = 0x37;
        ui_.renderer().font().draw_clipped("Vault storage", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf1, r->vault_cap), 0xDC);

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
        ui_.hud().text_x = 0x37;
        ui_.renderer().font().draw_clipped("Fund Access", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf2, ui_.build_menu().get_region_fund(r->self_idx)), 0xDC);

        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
        ui_.hud().text_x = 0x37;
        ui_.renderer().font().draw_clipped("Common fund", ui_.assets().font_2, 222, 0xE0);
        draw_rjust(fmt_commas(buf2, static_cast<u32>(world.common_fund)), 0xDC);

        preg = ui_.engine().kingdom().find_player_region();
        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 15U);
        if (r->castle_rank != 0 && preg != 0xFF && world.regions[preg]->castle_rank < 9) {
            draw_rjust_col("popularity", 0x7D, 0xE0);
            draw_rjust_col("city blocks", 0xDC, 0xE0);

            ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
            ui_.hud().text_x = 0x11;
            ui_.renderer().font().draw_clipped("Current", ui_.assets().font_2, 222, 0xE0);
            draw_rjust(AssetStore::sprintf(buf1, "%d%%", static_cast<int>(ui_.engine().kingdom().get_popularity())), 0x7D);
            draw_rjust(AssetStore::sprintf(buf1, "%d", static_cast<int>(world.player_bldg_count)), 0xDC);

            ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 10U);
            ui_.hud().text_x = 0x11;
            ui_.renderer().font().draw_clipped("to promote", ui_.assets().font_2, 222, 0xE0);
            draw_rjust(AssetStore::sprintf(buf1, "%d%%", static_cast<int>(ui_.engine().seasons().needed_popularity())), 0x7D);
            draw_rjust(AssetStore::sprintf(buf1, "%d", static_cast<int>(ui_.engine().seasons().needed_buildings())), 0xDC);
        }
    }
    ui_.plat().video.present();
}

/* Return 1 if stat_idx (< 18) can be raised by lowering STR/INT/WIS (> 10). */
i16 KingdomScreen::can_raise_stat(u8 stat_idx, const Region *r) noexcept
{
    if (r->abilities[stat_idx] < 18) {
        for (u8 i = 0; i < 3; i++) {
            if (r->abilities[i] > 10 && stat_idx != i) {
                return 1;
            }
        }
    }
    return 0;
}

/* Interactive D&D prime-requisite ability score adjustment (2-for-1 trade). */
i16 KingdomScreen::adjust_stats_ui(Region *r)
{
    const char *items[4];
    u8 choice;
    u8 nitems;
    u8 stat_map[4];
    u8 chosen_up;
    u8 i;
    u8 cls = static_cast<u8>(r->char_class);

    for (;;) {
        std::memset(items, 0, sizeof(items));
        items[0] = "Accept";
        nitems = 1;

        if (can_raise_stat(s_prime1[cls], r)) {
            stat_map[nitems] = s_prime1[cls];
            items[nitems] = s_stat_names[s_prime1[cls]];
            nitems++;
        }
        if (s_prime2[cls] != -1 && can_raise_stat(static_cast<u8>(s_prime2[cls]), r)) {
            stat_map[nitems] = static_cast<u8>(s_prime2[cls]);
            items[nitems] = s_stat_names[static_cast<u8>(s_prime2[cls])];
            nitems++;
        }
        if (nitems == 1) {
            return 1;
        }

        ui_.unit_card().msg("You may raise a primary ability by trading two points of another ability. Select ability to increase.");
        choice = ui_.menu().run(items, static_cast<i16>(nitems), nullptr, 0);
        if (choice == 0) {
            return 0;
        }
        if (choice == 1) {
            return 1;
        }

        chosen_up = stat_map[choice - 1];
        ui_.unit_card().msg("Select ability to adjust downwards by two points.");
        std::memset(items, 0, sizeof(items));
        items[0] = "Cancel";
        nitems = 1;
        for (i = 0; i < 3; i++) {
            if (r->abilities[i] > 10 && chosen_up != i) {
                stat_map[nitems] = i;
                items[nitems] = s_stat_names[i];
                nitems++;
            }
        }
        choice = ui_.menu().run(items, static_cast<i16>(nitems), nullptr, 0);
        if (choice == 0) {
            return 0;
        }
        if (choice != 1) {
            r->abilities[chosen_up]++;
            r->abilities[stat_map[choice - 1]] = static_cast<u8>(r->abilities[stat_map[choice - 1]] - 2U);
            enter_card_mode();
            draw_lord_sheet(r);
        }
    }
}

/* Let the player pick Lawful / Neutral / Chaotic alignment. */
i16 KingdomScreen::pick_alignment_ui(Region *r)
{
    u8 choice;
    u8 confirm;

    do {
        ui_.unit_card().msg("Select an alignment.");
        choice = ui_.menu().run(s_align_names, 3, nullptr, 0);
        if (choice == 0) {
            return 0;
        }
        r->alignment = static_cast<u8>(choice - 1);
        r->sheet_flags |= to_raw(SheetFlag::Align);
        if (ui_.engine().world().player_party_count != 0) {
            return 1;
        }
        ui_.unit_card().msg(s_align_desc[choice - 1]);
        confirm = ui_.menu().run(s_ok_try, 2, nullptr, 0);
        if (confirm == 0) {
            return 0;
        }
    } while (confirm != 1);
    return 1;
}

/* Let the player pick Male or Female gender. */
i16 KingdomScreen::pick_gender_ui(Region *r)
{
    u8 choice;

    ui_.unit_card().msg("Male or female?");
    choice = ui_.menu().run(s_sex_names, 2, nullptr, 0);
    if (choice != 0) {
        r->gender = static_cast<u8>(choice - 1);
    }
    return (choice != 0) ? 1 : 0;
}

/* Roll hit points for a lord (level dice + CON modifier, min 1 per level). */
void KingdomScreen::roll_hp(Region *r)
{
    int total = 0;
    int i;
    int roll;

    for (i = 0; i < static_cast<int>(r->level); i++) {
        roll = static_cast<int>(ui_.engine().rand_range(static_cast<u16>(s_hd_by_class[static_cast<u8>(r->char_class)]))) +
               static_cast<int>(KingdomRules::wisdom_save_mod(r->abilities[4])) + 1;
        if (roll < 1) {
            roll = 1;
        }
        total += roll;
    }
    r->cur_hp = static_cast<u8>(total);
    r->max_hp = static_cast<u8>(total);
    r->sheet_flags |= to_raw(SheetFlag::Hp);
}

/* Map player class (0..6) to base UnitDef index. */
u8 KingdomScreen::class_to_unit_type(u8 cls) noexcept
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

/* Full interactive character creation wizard: roll stats, pick class,
 * adjust prime requisites, alignment, gender, name, confirm. */
std::unique_ptr<Region> KingdomScreen::create_lord()
{
    WorldState &world = ui_.engine().world_mut();
    u8 codes[12];
    const char *items[11];
    char msg_buf[80];
    int i;
    int nitems;
    u16 choice;
    char *name_in;

    ui_.audio().purge(1);
    ui_.view_input().minimap_refresh_2d();
    auto reg_owner = std::make_unique<Region>();
    Region *reg = reg_owner.get();

    do {
        for (;;) {
            std::memset(reg, 0, sizeof(Region));
            reg->self_idx = 0xFF;

            for (;;) {
                if (world.lord_roll_seed == 0U) {
                    world.lord_roll_seed = ui_.plat().input.ticks();
                }
                ui_.engine().rng().seed(world.lord_roll_seed);
                enter_card_mode();
                ui_.engine().kingdom().roll_stats(reg);
                draw_lord_sheet(reg);

                codes[0] = 1;
                items[0] = "Reroll";
                codes[1] = 0;
                items[1] = nullptr;
                nitems = 2;

                for (i = 0; i < 4; i++) {
                    codes[nitems] = static_cast<u8>(i + 2);
                    items[nitems] = kClassNames[i];
                    nitems++;
                }

                codes[nitems] = 6;
                items[nitems] = (reg->abilities[4] >= 9) ? kClassNames[4] : nullptr;
                nitems++;

                codes[nitems] = 7;
                items[nitems] = (reg->abilities[1] >= 9) ? kClassNames[5] : nullptr;
                nitems++;

                codes[nitems] = 8;
                items[nitems] = (reg->abilities[4] >= 9 && reg->abilities[3] >= 9) ? kClassNames[6] : nullptr;
                nitems++;

                ui_.unit_card().msg("Reroll ability scores, or select the character's class.");
                choice = static_cast<u16>(ui_.menu().run(items, static_cast<i16>(nitems), nullptr, 0));
                if (choice != 0) {
                    choice = static_cast<u16>(codes[choice - 1]);
                }
                if (choice == 0) {
                    return nullptr;
                }
                if (choice != 1) {
                    break;
                }
                world.lord_roll_seed = 0U;
            }

            choice--;
            if (world.difficulty < 2) {
                reg->flags |= to_raw(RegionFlag::AutoExpand);
            } else {
                reg->flags |= (to_raw(RegionFlag::AutoBuild) | to_raw(RegionFlag::AutoExpand));
            }

            reg->char_class = static_cast<i8>(choice - 1);
            reg->unit_type = class_to_unit_type(static_cast<u8>(reg->char_class));
            reg->level = 6;
            reg->xp = kXpTables[static_cast<u8>(reg->char_class)][reg->level - 1];
            reg->sheet_flags |= to_raw(SheetFlag::Xp);
            reg->sheet_flags |= to_raw(SheetFlag::Class);

            if (world.difficulty == 1) {
                reg->gold = 500;
            } else if (world.difficulty == 2) {
                reg->gold = 300;
            } else {
                reg->gold = 100;
            }
            reg->ai_build_grp = 7;
            reg->party_idx = 0xFF;

            draw_lord_sheet(reg);
            if (!adjust_stats_ui(reg)) {
                break;
            }
            roll_hp(reg);

            for (;;) {
                draw_lord_sheet(reg);
                if (!pick_alignment_ui(reg)) {
                    break;
                }

            pick_gender:
                enter_card_mode();
                draw_lord_sheet(reg);
                if (pick_gender_ui(reg)) {
                    do {
                        clear_input_area();
                        ui_.unit_card().msg("Select the character's name.");
                        while ((name_in = ui_.dialogs().prompt_text(nullptr, 6, nullptr)) == nullptr) {
                            if (ui_.hud_input().input_cancelled != 0) {
                                if (ui_.dialogs().dialog_cancelled == 0) {
                                    goto pick_gender;
                                }
                                return nullptr;
                            }
                            clear_input_area();
                            ui_.unit_card().msg("Please type your character's name. Esc go back.");
                        }

                        ui_.unit_card().msg("");
                        std::strncpy(reg->name, name_in, 0x27);
                        reg->name[0x27] = '\0';
                        ui_.assets().free(name_in);

                        ui_.unit_card().msg(AssetStore::sprintf(msg_buf, "Keep %s.", reg->name));
                        choice = static_cast<u16>(ui_.menu().run(s_keep_disc, 2, nullptr, 0));
                        if (choice != 0) {
                            if (choice != 2) {
                                reg->sheet_flags |= to_raw(SheetFlag::Name);
                                enter_card_mode();
                                draw_lord_sheet(reg);
                                world.lord_roll_seed = 0U;
                                return reg_owner;
                            }
                            break;
                        }
                    } while (ui_.dialogs().dialog_cancelled == 0);
                    return nullptr;
                }
                if (ui_.dialogs().dialog_cancelled != 0) {
                    return nullptr;
                }
            }
            if (ui_.dialogs().dialog_cancelled != 0) {
                return nullptr;
            }
        }
    } while (ui_.dialogs().dialog_cancelled == 0);

    return nullptr;
}

/* Open the leader status screen when clicking a lord slot in the sidebar. */
void KingdomScreen::click_lord_row(u8 reg_idx)
{
    ui_.engine().orders().flush_cur_tile();
    ui_.hud_input().clear_card_bg();
    ui_.stop_audio();
    ui_.audio().set_midi_loop_track(-1);
    ui_.hud_input().saved_active_party = ui_.hud_input().active_party;
    ui_.hud_input().saved_party_mode = ui_.hud_input().party_mode;
    ui_.hud().vga_fb = ui_.screen_fb();
    show_leader(reg_idx);
    if (ui_.unit_card().force_exit_card == 0) {
        ui_.unit_card().close();
        ui_.view_input().redraw_all();
    }
}

/* Handle clicking the Stronghold / Kingdom button: inspect lord at cursor
 * or create/place a new stronghold leader. */
void KingdomScreen::overview()
{
    WorldState &world = ui_.engine().world_mut();
    int i;
    Region *reg;
    u16 choice;

    ui_.renderer().blitter().blit_rle(ui_.assets().msg_box_sprite, 0xC31DU, ui_.screen_fb());
    ui_.engine().orders().flush_cur_tile();
    ui_.hud_input().clear_card_bg();
    ui_.stop_audio();
    ui_.audio().set_midi_loop_track(-1);
    ui_.hud_input().saved_active_party = ui_.hud_input().active_party;
    ui_.hud_input().saved_party_mode = ui_.hud_input().party_mode;
    ui_.hud().vga_fb = ui_.screen_fb();

    for (i = 0; i < static_cast<int>(world.region_count); i++) {
        reg = world.regions[i].get();
        if (reg->is_active != 0 &&
            reg->castle_x == world.map_seed_y &&
            reg->castle_y == world.map_seed_x) {
            if (ui_.unit_card().debug_level_up != 0) {
                reg->gold = static_cast<i32>(static_cast<u32>(reg->gold) + 10000U);
                ui_.unit_card().debug_level_up = 0;
            }
            show_leader(static_cast<u8>(i));
            ui_.unit_card().close();
            ui_.view_input().redraw_all();
            return;
        }
    }

    ui_.unit_card().draw_bg();
    if (world.pending_place_reg == 0) {
        if (world.player_party_count >= world.max_party_members) {
            ui_.view_input().redraw_all();
            return;
        }
        auto reg_owner = create_lord();
        if (!reg_owner) {
            ui_.unit_card().close();
            ui_.view_input().redraw_all();
            return;
        }
        i = 0;
        while (i < static_cast<int>(world.region_count) && world.regions[i]->sheet_flags != 0) {
            i++;
        }
        if (i < static_cast<int>(world.region_count)) {
            world.pending_place_reg = static_cast<u8>(i + 1);
        } else {
            if (world.region_count >= 80) {
                ui_.fatal_error(0x1D);
            }
            world.pending_place_reg = static_cast<u8>(world.region_count + 1);
            world.region_count = world.pending_place_reg;
        }
        reg_owner->sheet_flags |= to_raw(SheetFlag::Active);
        reg_owner->self_idx = static_cast<u8>(world.pending_place_reg - 1);
        world.regions[world.pending_place_reg - 1] = std::move(reg_owner);
        reg = world.regions[world.pending_place_reg - 1].get();
        if (world.player_party_count == 0) {
            reg->castle_rank = 1;
        }
        world.player_party_count++;
    } else {
        enter_card_mode();
        reg = world.regions[world.pending_place_reg - 1].get();
        draw_lord_sheet(reg);
    }

    ui_.unit_card().msg(ui_.assets().fmt_temp("Place %s here.", reg->name));
    choice = static_cast<u16>(ui_.menu().run(s_place_cont, 2, nullptr, 0));
    if (choice == 1) {
        if (world.player_party_count == 1) {
            ui_.engine().construction().place_stronghold(2);
        } else {
            ui_.engine().construction().place_stronghold(1);
        }
        ui_.view_input().redraw_all();
    } else {
        ui_.unit_card().close();
        ui_.view_input().redraw_all();
    }
}

/* Find the next active non-capital leader of the same side after cur_reg. */
u8 KingdomScreen::find_next_leader(u8 cur_reg)
{
    const WorldState &world = ui_.engine().world();
    u8 preg = ui_.engine().kingdom().find_player_region();
    u8 side = world.regions[cur_reg]->side;
    u8 i = cur_reg;

    do {
        if (i < world.region_count && i != preg && i != cur_reg &&
            world.regions[i]->is_active != 0 && world.regions[i]->side == side) {
            return i;
        }
        i++;
        if (i >= world.region_count) {
            i = 0;
        }
    } while (i != cur_reg);
    return 0xFF;
}

/* Interactive leader status screen: Next Leader, Auto-build toggle,
 * Census, Property, Total Census, All Property, Help, Done. */
void KingdomScreen::show_leader(u8 reg_idx)
{
    WorldState &world = ui_.engine().world_mut();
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

    ui_.view_input().minimap_refresh_2d();
    pop = ui_.engine().kingdom().get_popularity();
    ui_.unit_card().draw_bg();
    ui_.view_input().saved_map_y = world.map_seed_y;
    ui_.view_input().saved_map_x = world.map_seed_x;
    played_snd = 0;
    ui_.unit_card().force_exit_card = 0;
    custom_prompt = 0;

    do {
        enter_card_mode();
        reg = world.regions[reg_idx].get();
        if (reg->side == 0) {
            world.map_seed_y = reg->castle_x;
            world.map_seed_x = reg->castle_y;
        } else {
            world.map_seed_y = ui_.view_input().saved_map_y;
            world.map_seed_x = ui_.view_input().saved_map_x;
        }

        ui_.hud().unit_filter_reg = static_cast<i8>(reg_idx);
        ui_.hud().unit_filter_mode = static_cast<i8>(0xFE);
        ui_.view_input().minimap_refresh_2d();
        ui_.hud().unit_filter_reg = -1;
        ui_.hud().unit_filter_mode = -1;

        draw_lord_sheet(reg);
        preg = ui_.engine().kingdom().find_player_region();

        if (custom_prompt == 0) {
            if (preg == reg_idx) {
                if (static_cast<u8>(world.victory_recorded) == 0) {
                    AssetStore::sprintf(prompt_buf, "Year %d. %s",
                                        static_cast<int>(world.game_year + 1),
                                        s_align_desc[reg->alignment]);
                } else {
                    AssetStore::sprintf(prompt_buf, "Year %d. This leader %s",
                                        static_cast<int>(world.game_year + 1),
                                        s_align_win[reg->alignment]);
                }
            } else {
                prompt_buf[0] = '\0';
            }
        }

        nitems = 0;
        if (reg->side == 0 && preg != 0xFF && preg != reg_idx) {
            items[nitems] = kCastleTitles[world.regions[preg]->castle_rank][world.regions[preg]->gender];
        } else {
            items[nitems] = nullptr;
        }
        codes[nitems++] = 2;

        if (reg->side == 0 && find_next_leader(reg_idx) != 0xFF) {
            items[nitems] = "Next Leader";
        } else {
            items[nitems] = nullptr;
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
            if (static_cast<int>(ui_.engine().seasons().needed_popularity()) <= static_cast<int>(pop)) {
                ui_.menu().menu_open_snd = 0x41;
            } else if (static_cast<int>(pop) <= 30) {
                ui_.menu().menu_open_snd = 0x5B;
            } else {
                ui_.menu().menu_open_snd = 0x3C;
            }
            ui_.audio().set_dig_loop_track(0x3C);
            played_snd = 1;
        }

        choice = ui_.menu().run(items, static_cast<i16>(nitems), prompt_buf, 0);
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
            reg_idx = find_next_leader(reg_idx);
            stay = 1;
            break;

        case 4:
            show_census(reg_idx);
            if (ui_.unit_card().force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 5:
            show_property(reg_idx);
            if (ui_.unit_card().force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 6:
            show_census(0xFF);
            if (ui_.unit_card().force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 7:
            show_property(0xFF);
            if (ui_.unit_card().force_exit_card == 0) {
                stay = 1;
            }
            break;

        case 8:
            reg->flags ^= to_raw(RegionFlag::AutoBuild);
            if ((reg->flags & to_raw(RegionFlag::AutoBuild)) == 0) {
                AssetStore::sprintf(prompt_buf, "%s will now build homes automatically.",
                                    UnitManager::format_lord_name(name_buf, reg->name));
            } else {
                AssetStore::sprintf(prompt_buf, "%s will no longer build houses automatically.",
                                    UnitManager::format_lord_name(name_buf, reg->name));
            }
            custom_prompt = 1;
            stay = 1;
            break;

        case 10:
            ui_.advisor().run_menu();
            stay = 1;
            break;

        default:
            break;
        }
    } while (stay != 0);

    if (ui_.unit_card().force_exit_card == 0) {
        world.map_seed_y = ui_.view_input().saved_map_y;
        world.map_seed_x = ui_.view_input().saved_map_x;
        ui_.view_input().minimap_refresh_2d();
        ui_.stop_audio();
    }
}

/* Format signed 32-bit integer into buf with thousands commas. */
char *KingdomScreen::fmt_commas(char *buf, u32 val)
{
    i32 sv = static_cast<i32>(val);
    u32 mag;
    int neg;
    size_t len;

    if (sv < 0) {
        neg = 1;
        mag = static_cast<u32>(-static_cast<int64_t>(sv));
    } else {
        neg = 0;
        mag = static_cast<u32>(sv);
    }

    buf[0] = static_cast<char>((mag % 10U) + '0');
    buf[1] = '\0';

    while ((mag / 10U) != 0U) {
        len = std::strlen(buf);
        if ((len & 3U) == 3U) {
            std::memmove(buf + 1, buf, len + 1);
            buf[0] = ',';
            len++;
        }
        std::memmove(buf + 1, buf, len + 1);
        mag /= 10U;
        buf[0] = static_cast<char>((mag % 10U) + '0');
    }

    if (neg) {
        len = std::strlen(buf);
        std::memmove(buf + 1, buf, len + 1);
        buf[0] = '-';
    }
    return buf;
}

/* Count units and total headcount in [min_lvl..max_lvl] for reg_idx (or -1). */
void KingdomScreen::count_units_band(char reg_idx, u8 min_lvl, u8 max_lvl,
                                     i16 *out_units, i16 *out_pop)
{
    const WorldState &world = ui_.engine().world();

    *out_units = 0;
    *out_pop = 0;

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        if (static_cast<i8>(reg_idx) == -1) {
            if (kUnitDefs[u->unit_type].side == 0 &&
                u->level >= min_lvl && u->level <= max_lvl) {
                (*out_units)++;
                *out_pop = static_cast<i16>(*out_pop + static_cast<i16>(u->count));
            }
        } else {
            if (u->region_idx == static_cast<u8>(reg_idx) &&
                u->level >= min_lvl && u->level <= max_lvl) {
                (*out_units)++;
                *out_pop = static_cast<i16>(*out_pop + static_cast<i16>(u->count));
            }
        }
    }
}

/* Count completed and under-construction buildings by group and tier (1..3). */
i16 KingdomScreen::count_bldg_group(char reg_idx, u8 grp,
                                    i16 *l1, i16 *l2, i16 *l3,
                                    i16 *btot, i16 *bl1, i16 *bl2, i16 *bl3)
{
    const WorldState &world = ui_.engine().world();
    i16 total = 0;
    u16 i;
    u8 bid;
    u8 tier;

    *l1 = 0;
    *l2 = 0;
    *l3 = 0;
    *btot = 0;
    *bl1 = 0;
    *bl2 = 0;
    *bl3 = 0;

    for (i = 0xF8U; i < world.tile_def_count; i++) {
        const TileDef *td = &world.tile_defs[i];
        if (static_cast<i8>(reg_idx) == -1) {
            if (td->region_idx != 0xFF && world.regions[td->region_idx]->side == 0) {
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
            if (td->region_idx == static_cast<u8>(reg_idx)) {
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

    for (i = 0; i < world.build_queue_count; i++) {
        if (world.build_queue[i].region_idx == static_cast<u8>(reg_idx)) {
            bid = world.build_queue[i].bldg_id;
            if (kBldgDefs[bid].group_id == grp) {
                (*btot)++;
                tier = kBldgDefs[bid].tier;
                if (tier == 1)      (*bl1)++;
                else if (tier == 2) (*bl2)++;
                else if (tier == 3) (*bl3)++;
            }
        }
    }

    *l1 = static_cast<i16>(*l1 - *bl2);
    *l2 = static_cast<i16>(*l2 - *bl3);
    return static_cast<i16>(total - (*bl2 + *bl3));
}

/* Display 3-page property summary and interactive building-type highlight. */
void KingdomScreen::show_property(u8 reg_idx)
{
    const WorldState &world = ui_.engine().world();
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
    const Region *reg;

    for (i = 0; i < 5; i++) {
        items[i] = s_prop_fixed[i];
    }
    for (i = 0; i < 30; i++) {
        items[5 + i] = s_prop_groups[i].label;
    }

    choice = 2;
    enter_card_mode();
    page = 0;

    do {
        if (choice == 2 || choice == 3 || choice == 4) {
            if (ui_.unit_card().card_mode == 0) {
                enter_card_mode();
            } else {
                ui_.renderer().blitter().blit(ui_.assets().talkwin_bg, 0, 0, &ui_.hud().screen_rect, 16, 0);
            }

            ui_.hud().text_y = 0x0C;
            ui_.hud().text_x = 0x11;
            if (reg_idx == 0xFF) {
                ui_.renderer().font().draw_clipped("All property.", ui_.assets().font_2, 222, 0x50);
            } else {
                reg = world.regions[reg_idx].get();
                ui_.renderer().font().draw_clipped(
                    AssetStore::sprintf(hdr_buf, "Buildings belonging to %s%s",
                                        get_title(reg),
                                        BuildMenu::fit_text(num_buf, reg->name, ui_.assets().font_2, 105, 3)),
                    ui_.assets().font_2, 222, 0x50);
            }

            ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 12U);
            ui_.hud().text_x = 0x11;
            ui_.renderer().font().draw_clipped("Buildings", ui_.assets().font_2, 222, 0xE0);
            draw_rjust_col("Total",   100, 0xE0);
            draw_rjust_col("Level 1", 140, 0xE0);
            draw_rjust_col("Level 2", 180, 0xE0);
            draw_rjust_col("Level 3", 220, 0xE0);
            ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 12U);

            if (choice == 4)      base = 26;
            else if (choice == 3) base = 13;
            else                  base = 0;

            for (i = 0; i < 13; i++) {
                if (base + i < 30) {
                    ui_.hud().text_x = 0x11;
                    ui_.renderer().font().draw_clipped(s_prop_groups[base + i].label, ui_.assets().font_2, 222, 0xE0);
                    total = count_bldg_group(static_cast<char>(reg_idx),
                                             s_prop_groups[base + i].group_id,
                                             &c1, &c2, &c3, &btot, &b1, &b2, &b3);
                    if (btot == 0) {
                        draw_rjust(fmt_commas(num_buf, static_cast<u32>(static_cast<i32>(total))), 100);
                    } else {
                        draw_rjust(AssetStore::sprintf(hdr_buf, "%d (%d)", static_cast<int>(total), static_cast<int>(btot)), 100);
                    }
                    if (s_prop_groups[base + i].has_levels != 0) {
                        if (b1 == 0) {
                            draw_rjust(fmt_commas(num_buf, static_cast<u32>(static_cast<i32>(c1))), 140);
                        } else {
                            draw_rjust(AssetStore::sprintf(hdr_buf, "%d (%d)", static_cast<int>(c1), static_cast<int>(b1)), 140);
                        }
                        if (b2 == 0) {
                            draw_rjust(fmt_commas(num_buf, static_cast<u32>(static_cast<i32>(c2))), 180);
                        } else {
                            draw_rjust(AssetStore::sprintf(hdr_buf, "%d (%d)", static_cast<int>(c2), static_cast<int>(b2)), 180);
                        }
                        if (b3 == 0) {
                            draw_rjust(fmt_commas(num_buf, static_cast<u32>(static_cast<i32>(c3))), 220);
                        } else {
                            draw_rjust(AssetStore::sprintf(hdr_buf, "%d (%d)", static_cast<int>(c3), static_cast<int>(b3)), 220);
                        }
                    }
                    ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 12U);
                }
            }
            ui_.plat().video.present();
        } else if (choice == 5) {
            highlight_property(static_cast<char>(reg_idx), 0xFE);
            ui_.menu().menu_allow_map_click = 1;
        } else {
            highlight_property(static_cast<char>(reg_idx), static_cast<i16>(s_prop_groups[choice - 6].group_id));
            ui_.menu().menu_allow_map_click = 1;
        }

        ui_.audio().set_dig_loop_track(0x3C);
        choice = ui_.menu().run_paged(items, 35, nullptr, &page);
        ui_.menu().menu_allow_map_click = 0;
    } while (choice != 0 && choice != 1 && choice != 0xFE);

    if (ui_.unit_card().card_mode == 0 && choice != 0xFE) {
        enter_card_mode();
    }
    if (choice == 0xFE) {
        ui_.unit_card().force_exit_card = 1;
    }
}

/* Highlight buildings of group `grp` (or 0xFE = damaged) on the overview map. */
void KingdomScreen::highlight_property(char reg_idx, i16 grp)
{
    WorldState &world = ui_.engine().world_mut();
    char msg_buf[256];
    i16 saved_x;
    i16 saved_y;
    int i;

    ui_.hud().bldg_filter_type = static_cast<i8>(grp);
    ui_.hud().bldg_filter_reg = static_cast<i8>(reg_idx);
    if (ui_.unit_card().card_mode != 0) {
        ui_.unit_card().close();
    }

    saved_y = world.map_seed_y;
    saved_x = world.map_seed_x;
    world.map_seed_y = ui_.view_input().saved_map_y;
    world.map_seed_x = ui_.view_input().saved_map_x;
    ui_.renderer().map2d().draw_overview_map();
    world.map_seed_y = saved_y;
    world.map_seed_x = saved_x;

    ui_.hud().bldg_filter_type = -1;
    ui_.hud().bldg_filter_reg = -1;

    if (grp == 0xFE) {
        if (static_cast<i8>(reg_idx) == -1) {
            ui_.msg_wait().show_vga("The damaged structures belonging to all leaders are highlighted in red.");
        } else {
            ui_.msg_wait().show_vga(
                AssetStore::sprintf(msg_buf,
                                    "The damaged structures belonging to %s the %s are highlighted in red.",
                                    world.regions[static_cast<u8>(reg_idx)]->name,
                                    ui_.engine().economy().region_class_name(static_cast<u8>(reg_idx))));
        }
    } else {
        i = 0;
        while (i < 30 && static_cast<int>(s_prop_groups[i].group_id) != static_cast<int>(grp)) {
            i++;
        }
        if (i != 30) {
            if (static_cast<i8>(reg_idx) == -1) {
                ui_.msg_wait().show_vga(
                    AssetStore::sprintf(msg_buf,
                                        "The %s belonging to all leaders are highlighted in red.",
                                        s_prop_groups[i].label));
            } else {
                ui_.msg_wait().show_vga(
                    AssetStore::sprintf(msg_buf,
                                        "The %s belonging to %s the %s are highlighted in red.",
                                        s_prop_groups[i].label,
                                        world.regions[static_cast<u8>(reg_idx)]->name,
                                        ui_.engine().economy().region_class_name(static_cast<u8>(reg_idx))));
            }
        }
    }
    ui_.plat().video.present();
}

/* Display level-band census summary and interactive unit map filter. */
void KingdomScreen::show_census(u8 reg_idx)
{
    const WorldState &world = ui_.engine().world();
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
    const Region *reg;
    const char *band_lbl;

    is_demi = 0;
    if (reg_idx == 0xFF) {
        nbands = 12;
    } else if (world.regions[reg_idx]->char_class == -1) {
        nbands = 12;
    } else {
        u8 cls = static_cast<u8>(world.regions[reg_idx]->char_class);
        nbands = s_band_counts[cls];
        if (cls > 3) {
            is_demi = 1;
        }
    }

    items[0] = "Done";
    items[1] = "Summary";
    items[2] = "All levels";
    nitems = 3;
    for (i = 0; i < static_cast<int>(nbands); i++) {
        if (i < 5 || is_demi == 0) {
            items[nitems] = s_std_bands[i];
        } else {
            u8 cls = static_cast<u8>(world.regions[reg_idx]->char_class);
            items[nitems] = s_demi_bands[cls - 4][i - 5];
        }
        nitems++;
    }

    choice = 2;
    enter_card_mode();
    page = 0;

    do {
        if (choice == 2) {
            if (ui_.unit_card().card_mode == 0) {
                enter_card_mode();
            }
            ui_.hud().text_y = 0x0C;
            ui_.hud().text_x = 0x11;
            if (reg_idx == 0xFF) {
                ui_.renderer().font().draw_clipped("Total population.", ui_.assets().font_2, 222, 0x50);
            } else {
                reg = world.regions[reg_idx].get();
                ui_.renderer().font().draw_clipped(
                    AssetStore::sprintf(line_buf, "%s population, loyal to %s%s",
                                        kClassNames[static_cast<u8>(reg->char_class)],
                                        get_title(reg),
                                        BuildMenu::fit_text(fit_buf, reg->name, ui_.assets().font_2, 75, 3)),
                    ui_.assets().font_2, 222, 0x50);
            }

            ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 12U);
            w = FontRenderer::measure_str("UNITS", ui_.assets().font_2);
            ui_.hud().text_x = static_cast<u16>(0x89 - w);
            ui_.renderer().font().draw_clipped("UNITS", ui_.assets().font_2, 222, 0xE0);
            w = FontRenderer::measure_str("POPULATION", ui_.assets().font_2);
            ui_.hud().text_x = static_cast<u16>(0xD4 - w);
            ui_.renderer().font().draw_clipped("POPULATION", ui_.assets().font_2, 222, 0xE0);
            ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 12U);

            for (i = 0; i < static_cast<int>(nbands); i++) {
                ui_.hud().text_x = 0x11;
                if (i < 5 || is_demi == 0) {
                    band_lbl = s_std_bands[i];
                } else {
                    u8 cls = static_cast<u8>(world.regions[reg_idx]->char_class);
                    band_lbl = s_demi_bands[cls - 4][i - 5];
                }
                ui_.renderer().font().draw_clipped(band_lbl, ui_.assets().font_2, 319, 0xE0);

                count_units_band(static_cast<char>(reg_idx), s_band_min[i], s_band_max[i],
                                 &u_cnt, &pop_cnt);
                AssetStore::sprintf(line_buf, "%d", static_cast<int>(u_cnt));
                w = FontRenderer::measure_str(line_buf, ui_.assets().font_2);
                ui_.hud().text_x = static_cast<u16>(0x89 - w);
                ui_.renderer().font().draw_clipped(line_buf, ui_.assets().font_2, 222, 0x50);

                AssetStore::sprintf(line_buf, "%d", static_cast<int>(pop_cnt));
                w = FontRenderer::measure_str(line_buf, ui_.assets().font_2);
                ui_.hud().text_x = static_cast<u16>(0xD4 - w);
                ui_.renderer().font().draw_clipped(line_buf, ui_.assets().font_2, 222, 0x50);

                ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 12U);
            }
            ui_.plat().video.present();
        } else if (choice == 3) {
            ui_.menu().menu_allow_map_click = 1;
            highlight_census(static_cast<char>(reg_idx), 0xFE, items[choice - 1]);
        } else {
            ui_.menu().menu_allow_map_click = 1;
            highlight_census(static_cast<char>(reg_idx), static_cast<i16>(static_cast<int>(choice) - 4), items[choice - 1]);
        }

        ui_.audio().set_dig_loop_track(0x3C);
        choice = ui_.menu().run_paged(items, static_cast<i16>(nitems), nullptr, &page);
        ui_.menu().menu_allow_map_click = 0;
    } while (choice != 0 && choice != 1 && choice != 0xFE);

    if (choice == 0xFE) {
        ui_.unit_card().force_exit_card = 1;
    }
}

/* Filter and display units matching band (0xFE = all) on the overview map. */
void KingdomScreen::highlight_census(char reg_idx, i16 band, const char *label)
{
    WorldState &world = ui_.engine().world_mut();
    char msg_buf[256];
    i16 saved_x;
    i16 saved_y;

    ui_.hud().unit_filter_mode = static_cast<i8>(band);
    ui_.hud().unit_filter_reg = static_cast<i8>(reg_idx);
    if (ui_.unit_card().card_mode != 0) {
        ui_.unit_card().close();
    }

    saved_y = world.map_seed_y;
    saved_x = world.map_seed_x;
    world.map_seed_y = ui_.view_input().saved_map_y;
    world.map_seed_x = ui_.view_input().saved_map_x;
    ui_.renderer().map2d().draw_overview_map();
    world.map_seed_y = saved_y;
    world.map_seed_x = saved_x;

    ui_.hud().unit_filter_mode = -1;
    ui_.hud().unit_filter_reg = -1;

    if (band == 0xFE) {
        if (static_cast<i8>(reg_idx) == -1) {
            ui_.msg_wait().show_vga("All units are displayed.");
        } else {
            ui_.msg_wait().show_vga(
                AssetStore::sprintf(msg_buf,
                                    "All units loyal to %s the %s are displayed.",
                                    world.regions[static_cast<u8>(reg_idx)]->name,
                                    ui_.engine().economy().region_class_name(static_cast<u8>(reg_idx))));
        }
    } else if (static_cast<i8>(reg_idx) == -1) {
        ui_.msg_wait().show_vga(
            AssetStore::sprintf(msg_buf, "Only units of %s are displayed.", label));
    } else {
        ui_.msg_wait().show_vga(
            AssetStore::sprintf(msg_buf,
                                "Only units of %s loyal to %s the %s are displayed.",
                                label,
                                world.regions[static_cast<u8>(reg_idx)]->name,
                                ui_.engine().economy().region_class_name(static_cast<u8>(reg_idx))));
    }
    ui_.plat().video.present();
}

} // namespace stronghold
