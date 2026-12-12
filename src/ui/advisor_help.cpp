/*
 * advisor_help.cpp: AdvisorHelp — neighborhood citizen/advisor speech and
 *                   in-game help/manual viewer.
 */
#include <cstring>

#include "advisor_help.hpp"
#include "asset_store.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "hud_state.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui.hpp"
#include "ui_controller.hpp"

namespace stronghold {

static constexpr const char *s_all_well_fmt =
    "My %s, we in this neighborhood are doing well. "
    "We thank you for all you have done to help your people.";

/* Loads and NUL-terminates help/speech text `idx` from STRONG.DAT. */
char *AdvisorHelp::load_text(u8 idx)
{
    void *src;
    char *dst;
    u32 sz;

    if (idx < 0x22U) {
        src = ui_.assets().load(ui_.assets().help_entries[idx]);
        sz = ui_.assets().help_entries[idx]->size;
        if (sz == 0UL) {
            sz = 1UL;
        }
        dst = static_cast<char *>(ui_.assets().alloc(sz));
        std::memcpy(dst, src, static_cast<size_t>(sz));
    } else {
        dst = static_cast<char *>(ui_.assets().alloc(1UL));
        sz = 1UL;
    }
    dst[sz - 1UL] = '\0';
    return dst;
}

/* Returns "lord" or "lady" according to the player's gender. */
const char *AdvisorHelp::lord_title()
{
    u8 reg_idx = ui_.engine().kingdom().find_player_region();
    if (reg_idx == 0xFFU || ui_.engine().world().regions[reg_idx]->gender == 0) {
        return "lord";
    }
    return "lady";
}

/* Scans up to 4 tiles left to locate a multi-tile building object. */
u16 AdvisorHelp::find_tile_bldg(i16 x, i16 y)
{
    for (u8 off = 0; off <= 3U; off++) {
        u8 bldg_id = ui_.engine().kingdom().tile_bldg(static_cast<i16>(x - static_cast<i16>(off)), y);
        if (bldg_id != 0 && off < kBldgDefs[bldg_id].width_tiles) {
            return ui_.engine().kingdom().tile_obj(static_cast<i16>(x - static_cast<i16>(off)), y);
        }
    }
    return 0;
}

/* Evaluates local neighborhood tiles and region housing/food/jobs/
 * gold deficits to display a citizen feedback message on the card. */
void AdvisorHelp::speak_neighborhood(u8 reg_idx)
{
    char msg[701];
    char *fmt;
    const Region *reg;
    const TileDef *td;
    i16 map_x;
    u16 obj;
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

    const WorldState &world = ui_.engine().world();
    if (reg_idx == 0xFFU || world.regions[reg_idx]->side != 0) {
        return;
    }

    map_x = BattleSim::tile_to_map_x(world.map_seed_y);
    for (u8 pass = 0; pass < 4U; pass++) {
        for (i16 dx = -2; dx < 2; dx++) {
            if (ui_.engine().construction().find_at(static_cast<i16>(map_x + dx), world.map_seed_x) == -1) {
                obj = find_tile_bldg(static_cast<i16>(map_x + dx), world.map_seed_x);
                td = &world.tile_defs[obj];
                bldg_id = td->bldg_id;
                owner = td->region_idx;

                if (pass == 0 &&
                    obj > 0xF7U &&
                    owner < world.region_count &&
                    world.regions[owner]->side == 0 &&
                    td->condition < 8) {
                    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) == 0) {
                        fmt = load_text(8);
                    } else {
                        fmt = load_text(9);
                    }
                    ScopedAssetPtr<char> fmt_guard{ ui_.assets(), fmt };
                    ui_.unit_card().msg(AssetStore::sprintf(msg, fmt_guard.get(), lord_title()));
                    return;
                }
                if (pass == 1 && obj < 0xF8U &&
                    (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Rock)) != 0) {
                    ScopedAssetPtr<char> fmt_guard{ ui_.assets(), load_text(10) };
                    ui_.unit_card().msg(AssetStore::sprintf(msg, fmt_guard.get(), lord_title()));
                    return;
                }
                if (pass == 2 && obj < 0xF8U &&
                    (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0) {
                    ScopedAssetPtr<char> fmt_guard{ ui_.assets(), load_text(11) };
                    ui_.unit_card().msg(AssetStore::sprintf(msg, fmt_guard.get(), lord_title()));
                    return;
                }
                if (pass == 3 && ui_.engine().kingdom().is_clear_land(static_cast<i16>(map_x + dx), world.map_seed_x)) {
                    ScopedAssetPtr<char> fmt_guard{ ui_.assets(), load_text(12) };
                    ui_.unit_card().msg(AssetStore::sprintf(msg, fmt_guard.get(), lord_title()));
                    return;
                }
            }
        }
    }

    reg = world.regions[reg_idx].get();
    pop = reg->population;
    housing = reg->food_prod;

    if (housing < static_cast<u16>((pop * 3U) >> 1)) {
        if (housing < pop) {
            if (housing < static_cast<u16>((pop * 3U) >> 2)) {
                if (housing < static_cast<u16>(pop >> 1)) {
                    if (housing < static_cast<u16>(pop >> 2)) {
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
    if (gold < static_cast<i32>(static_cast<u16>(pop * 40U))) {
        if (gold < static_cast<i32>(static_cast<u16>(pop * 20U))) {
            if (gold < static_cast<i32>(static_cast<u16>(pop * 60U) >> 2)) {
                if (gold < static_cast<i32>(static_cast<u16>(pop * 20U) >> 1)) {
                    if (gold < static_cast<i32>(static_cast<u16>(pop * 20U) >> 2)) {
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
    if (jobs < static_cast<u16>((pop * 3U) >> 1)) {
        if (jobs < pop) {
            if (jobs < static_cast<u16>((pop * 3U) >> 2)) {
                if (jobs < static_cast<u16>(pop >> 1)) {
                    if (jobs < static_cast<u16>(pop >> 2)) {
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
    if (food < static_cast<i16>(pop << 1)) {
        if (food < static_cast<i16>(pop)) {
            if (food < static_cast<i16>(pop >> 1)) {
                if (food < 0) {
                    if (food < -static_cast<i16>(pop)) {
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
        ScopedAssetPtr<char> fmt_guard{ ui_.assets(), load_text(static_cast<u8>(housing_need + 18)) };
        ui_.unit_card().msg(AssetStore::sprintf(msg, fmt_guard.get(), lord_title()));
    } else if (jobs_need != 0 && jobs_need >= food_need) {
        ScopedAssetPtr<char> fmt_guard{ ui_.assets(), load_text(static_cast<u8>(jobs_need + 13)) };
        ui_.unit_card().msg(AssetStore::sprintf(msg, fmt_guard.get(), lord_title()));
    } else if (food_need != 0) {
        ScopedAssetPtr<char> fmt_guard{ ui_.assets(), load_text(static_cast<u8>(food_need + 23)) };
        ui_.unit_card().msg(AssetStore::sprintf(msg, fmt_guard.get(), lord_title()));
    } else {
        ui_.unit_card().msg(AssetStore::sprintf(msg, s_all_well_fmt, lord_title()));
    }
}

/* --- In-game help / manual viewer --- */

void AdvisorHelp::print_text(const char *text)
{
    u16 n;

    ui_.hud().vga_fb = ui_.screen_fb();
    ui_.hud().text_x = 19;
    ui_.hud().text_y = 12;
    while (ui_.hud().text_y + 9U <= 199U) {
        n = ui_.renderer().font().draw_line(text, ui_.assets().font, 215, 237);
        if (std::strlen(text) <= static_cast<size_t>(n)) {
            break;
        }
        text += n;
        ui_.hud().text_x = 19;
        ui_.hud().text_y = static_cast<u16>(ui_.hud().text_y + 11U);
    }
    ui_.plat().video.present();
}

void AdvisorHelp::show_page(u8 page)
{
    void *raw = ui_.assets().load(ui_.assets().help_entries[page]);
    u32 len = ui_.assets().help_entries[page]->size;
    char *text = static_cast<char *>(raw);
    if (len != 0U) {
        text[len - 1U] = '\0';
        print_text(text);
    }
}

void AdvisorHelp::run_menu()
{
    u8 choice;
    u8 done;
    u8 page = 0;
    const char *items[9] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };

    do {
        kingdom_enter_card_mode(ui_.legacy_app());
        show_page(page);
        choice = menu_run(ui_.legacy_app(), items, 9, nullptr, 0);
        if (choice == 9 || choice == 0) {
            done = 1;
        } else {
            done = 0;
            page = static_cast<u8>(choice - 1);
        }
    } while (!done);
}

} // namespace stronghold
