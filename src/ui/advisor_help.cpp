/*
 * advisor_help.c: Neighborhood citizen/advisor speech and in-game help/manual viewer.
 */
#include <string.h>
#include "strong.hpp"
namespace stronghold {

static const char *s_all_well_fmt =
    "My %s, we in this neighborhood are doing well. "
    "We thank you for all you have done to help your people.";

/* Loads and NUL-terminates help/speech text `idx` from STRONG.DAT. */
char *advisor_load_text(GameApp &app, u8 idx)
{
    void *src;
    char *dst;
    u32 sz;

    if (idx < 0x22U) {
        src = app.assets.load(app.assets.help_entries[idx]);
        sz = app.assets.help_entries[idx]->size;
        if (sz == 0UL) {
            sz = 1UL;
        }
        dst = (char *)app.assets.alloc(sz);
        memcpy(dst, src, (size_t)sz);
    } else {
        dst = (char *)app.assets.alloc(1UL);
        sz = 1UL;
    }
    dst[sz - 1UL] = '\0';
    return dst;
}

/* Returns "lord" or "lady" according to the player's gender. */
const char *advisor_lord_title(GameApp &app)
{
    u8 reg_idx;

    reg_idx = kingdom_find_player_region(app.engine);
    if (reg_idx == 0xFFU || app.engine.world_mut().regions[reg_idx]->gender == 0) {
        return "lord";
    }
    return "lady";
}

/* Scans up to 4 tiles left to locate a multi-tile building object. */
u16 advisor_find_tile_bldg(GameApp &app, i16 x, i16 y)
{
    u8 off;
    u8 bldg_id;

    for (off = 0; off <= 3U; off++) {
        bldg_id = build_menu_get_tile_bldg(app.engine, (i16)(x - (i16)off), y);
        if (bldg_id != 0 && off < kBldgDefs[bldg_id].width_tiles) {
            return build_menu_get_tile_obj(app.engine, (i16)(x - (i16)off), y);
        }
    }
    return 0;
}

/* Evaluates local neighborhood tiles and region housing/food/jobs/
 * gold deficits to display a citizen feedback message on the card. */
void advisor_speak_neighborhood(GameApp &app, u8 reg_idx)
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

    if (reg_idx == 0xFFU || app.engine.world_mut().regions[reg_idx]->side != 0) {
        return;
    }

    map_x = offscreen_tile_to_map_x(app.engine.world_mut().map_seed_y);
    for (pass = 0; pass < 4U; pass++) {
        for (dx = -2; dx < 2; dx++) {
            if (build_find_at(app.engine, (i16)(map_x + dx), app.engine.world_mut().map_seed_x) == -1) {
                obj = advisor_find_tile_bldg(app, (i16)(map_x + dx), app.engine.world_mut().map_seed_x);
                td = &app.engine.world_mut().tile_defs[obj];
                bldg_id = td->bldg_id;
                owner = td->region_idx;

                if (pass == 0 &&
                    obj > 0xF7U &&
                    owner < app.engine.world_mut().region_count &&
                    app.engine.world_mut().regions[owner]->side == 0 &&
                    td->condition < 8) {
                    if ((kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Farm)) == 0) {
                        fmt = advisor_load_text(app, 8);
                    } else {
                        fmt = advisor_load_text(app, 9);
                    }
                    unit_card_msg(app, AssetStore::sprintf(msg, fmt, advisor_lord_title(app)));
                    app.assets.free(fmt);
                    return;
                }
                if (pass == 1 && obj < 0xF8U &&
                    (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Rock)) != 0) {
                    fmt = advisor_load_text(app, 10);
                    unit_card_msg(app, AssetStore::sprintf(msg, fmt, advisor_lord_title(app)));
                    app.assets.free(fmt);
                    return;
                }
                if (pass == 2 && obj < 0xF8U &&
                    (kBldgDefs[bldg_id].flags & to_raw(BldgFlag::Tree)) != 0) {
                    fmt = advisor_load_text(app, 11);
                    unit_card_msg(app, AssetStore::sprintf(msg, fmt, advisor_lord_title(app)));
                    app.assets.free(fmt);
                    return;
                }
                if (pass == 3 && build_menu_is_clear_land(app.engine, (i16)(map_x + dx), app.engine.world_mut().map_seed_x)) {
                    fmt = advisor_load_text(app, 12);
                    unit_card_msg(app, AssetStore::sprintf(msg, fmt, advisor_lord_title(app)));
                    app.assets.free(fmt);
                    return;
                }
            }
        }
    }

    reg = app.engine.world_mut().regions[reg_idx].get();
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
        fmt = advisor_load_text(app, (u8)(housing_need + 18));
        unit_card_msg(app, AssetStore::sprintf(msg, fmt, advisor_lord_title(app)));
        app.assets.free(fmt);
    } else if (jobs_need != 0 && jobs_need >= food_need) {
        fmt = advisor_load_text(app, (u8)(jobs_need + 13));
        unit_card_msg(app, AssetStore::sprintf(msg, fmt, advisor_lord_title(app)));
        app.assets.free(fmt);
    } else if (food_need != 0) {
        fmt = advisor_load_text(app, (u8)(food_need + 23));
        unit_card_msg(app, AssetStore::sprintf(msg, fmt, advisor_lord_title(app)));
        app.assets.free(fmt);
    } else {
        unit_card_msg(app, AssetStore::sprintf(msg, s_all_well_fmt, advisor_lord_title(app)));
    }
}

/* --- In-game help / manual viewer --- */

void help_print_text(GameApp &app, const char *text)
{
    u16 n;

    app.hud.vga_fb = app.screen_fb();
    app.hud.text_x = 19;
    app.hud.text_y = 12;
    while (app.hud.text_y + 9U <= 199U) {
        n = app.renderer.font().draw_line(text, app.assets.font, 215, 237);
        if (strlen(text) <= (size_t)n) {
            break;
        }
        text += n;
        app.hud.text_x = 19;
        app.hud.text_y = (u16)(app.hud.text_y + 11U);
    }
    app.plat.video.present();
}

void help_show_page(GameApp &app, u8 page)
{
    char *text;
    void *raw;
    u32 len;

    raw = app.assets.load(app.assets.help_entries[page]);
    len = app.assets.help_entries[page]->size;
    text = (char *)raw;
    if (len != 0U) {
        text[len - 1U] = '\0';
        help_print_text(app, text);
    }
}

void help_run_menu(GameApp &app)
{
    u8 choice;
    u8 done;
    u8 page;
    char *items[9] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

    page = 0;
    do {
        kingdom_enter_card_mode(app);
        help_show_page(app, page);
        choice = menu_run(app, items, 9, NULL, 0);
        if (choice == 9 || choice == 0) {
            done = 1;
        } else {
            done = 0;
            page = (u8)(choice - 1);
        }
    } while (!done);
}

} // namespace stronghold
