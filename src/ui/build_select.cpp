/*
 * build_select.cpp: BuildMenu — building type selector, buildability checks & group tables.
 */
#include <cstring>

#include "build_menu.hpp"
#include "asset_store.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/* Immutable menu label templates (copied into stack buffers before '@'/'%' prefixing) */
static constexpr const char *s_group_names[49] = {
    "@Housing", "@Housing", "@Housing", "@Housing",
    "@Housing", "@Housing", "@Housing", "@Farmland",
    "@Inn", "@Temple", "@Forge", "@University",
    "@Tower", "@Granary", "@Marketplace", "@Tree",
    "@E/W wall", "@N/S wall", "@E/W bridge", "@N/S bridge",
    "@Guard house", "@Thieve's Den", "@Social hall", "@E/W gate",
    "@N/S gate", "@Elf Gardens", "@Fletcher", "@public bath",
    "@mason's hall", "@jeweler", "@glassworks", "@outpost",
    "@outpost", "@outpost", "@outpost", "@outpost",
    "@outpost", "@outpost", "@vault", "@Forester's camp",
    "@Builder's hall", "@bazaar", "@arena", "@toymaker",
    "@bakery", "@gaming hall", "@scribery", "@magic mill",
    "@armory"
};

/* Checks whether `reg_idx` meets level/castle/guild-cap requirements
 * to construct building `bldg_id`. */
u8 BuildMenu::can_build_type(u8 bldg_id, u8 reg_idx)
{
    const WorldState &world = ui_.engine().world();
    u8 req;
    u8 player_reg;
    u8 guild_cnt;
    u16 i;

    req = kBldgDefs[bldg_id].req_rank_or_level;
    if (req == 1) {
        return 1;
    }
    req &= 0x7FU;
    if ((kBldgDefs[bldg_id].req_rank_or_level & 0x80U) == 0) {
        for (i = 0; i < world.unit_count; i++) {
            const Unit *u = &world.units[i];
            if (u->region_idx == reg_idx && u->level >= req) {
                return 1;
            }
        }
        return 0;
    }

    player_reg = ui_.engine().kingdom().find_player_region();
    if (player_reg == 0xFFU) {
        return 0;
    }
    if (world.regions[player_reg]->castle_rank < req) {
        return 0;
    }
    if (kBldgDefs[bldg_id].group_id == 0x12) {
        guild_cnt = static_cast<u8>(world.outpost_count);
        for (i = 0; i < world.build_queue_count; i++) {
            if (kBldgDefs[world.build_queue[i].bldg_id].group_id == 0x12) {
                guild_cnt++;
            }
        }
        if (guild_cnt >= 5) {
            return 0;
        }
        if (world.regions[player_reg]->castle_rank < static_cast<u8>(guild_cnt + 4U)) {
            return 0;
        }
        return 1;
    }
    return 1;
}

/* Sorts building options by gold cost and prefixes each label with
 * '@' (available) or '%' (unaffordable or locked). */
void BuildMenu::sort_menu(i16 *ids, char **labels, i16 count, u8 reg_idx)
{
    i16 i;
    i16 j;
    u16 cost_i;
    u16 cost_j;
    i16 tmp_id;
    char *tmp_lbl;

    for (i = 0; i < count - 1; i++) {
        cost_i = kBldgDefs[KingdomRules::group_first_bldg(static_cast<u8>(ids[i]))].cost;
        for (j = static_cast<i16>(i + 1); j < count; j++) {
            cost_j = kBldgDefs[KingdomRules::group_first_bldg(static_cast<u8>(ids[j]))].cost;
            if (cost_j < cost_i) {
                tmp_id = ids[j];
                ids[j] = ids[i];
                ids[i] = tmp_id;

                tmp_lbl = labels[j];
                labels[j] = labels[i];
                labels[i] = tmp_lbl;

                cost_i = kBldgDefs[KingdomRules::group_first_bldg(static_cast<u8>(ids[i]))].cost;
            }
        }
    }

    for (i = 0; i < count; i++) {
        cost_i = kBldgDefs[KingdomRules::group_first_bldg(static_cast<u8>(ids[i]))].cost;
        tmp_lbl = labels[i];
        if (static_cast<i32>(cost_i) > get_avail_gold(reg_idx)) {
            tmp_lbl[0] = '%';
        } else if (can_build_type(KingdomRules::group_first_bldg(static_cast<u8>(ids[i])), reg_idx)) {
            tmp_lbl[0] = '@';
        } else {
            tmp_lbl[0] = '%';
        }
    }
}

/* Returns 1 if building group is allowed in `reg_idx` (category 0x17
 * is restricted to the player's capital region). */
u8 BuildMenu::check_bldg_owner(u8 group_id, u8 reg_idx)
{
    if (kBldgDefs[KingdomRules::group_first_bldg(group_id)].group_id == 0x17) {
        if (ui_.engine().kingdom().find_player_region() == reg_idx) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* Populates, sorts, and displays the building-type menu for `reg_idx`. */
void BuildMenu::run_select_menu(u8 reg_idx)
{
    i16 ids[49];
    char label_bufs[49][24];
    char *labels[49];
    char prompt[200];
    i16 count;
    i16 g;
    u8 sel;
    u8 class_bit;
    u8 unit_type;
    u8 bldg_id;

    WorldState &world = ui_.engine().world_mut();
    unit_type = world.regions[reg_idx]->unit_type;
    class_bit = static_cast<u8>(1U << (static_cast<u8>(kUnitDefs[unit_type].char_class) & 0x1FU));

    ids[0] = static_cast<i16>(ui_.engine().kingdom().region_class(reg_idx));
    std::strcpy(label_bufs[0], s_group_names[ids[0]]);
    labels[0] = label_bufs[0];
    count = 1;

    for (g = 7; g <= 48; g++) {
        bldg_id = KingdomRules::group_first_bldg(static_cast<u8>(g));
        if ((kBldgDefs[bldg_id].class_mask & class_bit) != 0 &&
            kBldgDefs[bldg_id].is_upgraded_tier == 0 &&
            check_bldg_owner(static_cast<u8>(g), reg_idx)) {
            ids[count] = g;
            std::strcpy(label_bufs[count], s_group_names[g]);
            labels[count] = label_bufs[count];
            count++;
        }
    }

    sort_menu(ids, labels, count, reg_idx);

    bldg_id = KingdomRules::group_first_bldg(world.regions[reg_idx]->ai_build_grp);
    AssetStore::sprintf(
        prompt,
        "Building is now %s.  Select type of building.",
        kBldgDefs[bldg_id].name
    );

    sel = ui_.menu().run_paged_0(labels, count, prompt);
    if (sel != 0) {
        world.regions[reg_idx]->ai_build_grp = static_cast<u8>(ids[sel - 1]);
    }
}

} // namespace stronghold
