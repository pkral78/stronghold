/*
 * build_select.c: Building type selector, buildability checks & group tables.
 */
#include <cstring>
#include "strong.hpp"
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
u8 build_select_can_build_type(GameApp &app, u8 bldg_id, u8 reg_idx)
{
    u8 req;
    u8 player_reg;
    u8 guild_cnt;
    u16 i;
    Unit *u;

    req = kBldgDefs[bldg_id].req_rank_or_level;
    if (req == 1) {
        return 1;
    }
    req &= 0x7FU;
    if ((kBldgDefs[bldg_id].req_rank_or_level & 0x80U) == 0) {
        for (i = 0; i < app.engine.world_mut().unit_count; i++) {
            u = &app.engine.world_mut().units[i];
            if (u->region_idx == reg_idx && u->level >= req) {
                return 1;
            }
        }
        return 0;
    }

    player_reg = app.engine.kingdom().find_player_region();
    if (player_reg == 0xFFU) {
        return 0;
    }
    if (app.engine.world_mut().regions[player_reg]->castle_rank < req) {
        return 0;
    }
    if (kBldgDefs[bldg_id].group_id == 0x12) {
        guild_cnt = (u8)app.engine.world_mut().outpost_count;
        for (i = 0; i < app.engine.world_mut().build_queue_count; i++) {
            if (kBldgDefs[app.engine.world_mut().build_queue[i].bldg_id].group_id == 0x12) {
                guild_cnt++;
            }
        }
        if (guild_cnt >= 5) {
            return 0;
        }
        if (app.engine.world_mut().regions[player_reg]->castle_rank < (u8)(guild_cnt + 4U)) {
            return 0;
        }
        return 1;
    }
    return 1;
}

/* Sorts building options by gold cost and prefixes each label with
 * '@' (available) or '%' (unaffordable or locked). */
void build_select_sort_menu(GameApp &app, i16 *ids, char **labels, i16 count, u8 reg_idx)
{
    i16 i;
    i16 j;
    u16 cost_i;
    u16 cost_j;
    i16 tmp_id;
    char *tmp_lbl;

    for (i = 0; i < count - 1; i++) {
        cost_i = kBldgDefs[KingdomRules::group_first_bldg((u8)ids[i])].cost;
        for (j = (i16)(i + 1); j < count; j++) {
            cost_j = kBldgDefs[KingdomRules::group_first_bldg((u8)ids[j])].cost;
            if (cost_j < cost_i) {
                tmp_id = ids[j];
                ids[j] = ids[i];
                ids[i] = tmp_id;

                tmp_lbl = labels[j];
                labels[j] = labels[i];
                labels[i] = tmp_lbl;

                cost_i = kBldgDefs[KingdomRules::group_first_bldg((u8)ids[i])].cost;
            }
        }
    }

    for (i = 0; i < count; i++) {
        cost_i = kBldgDefs[KingdomRules::group_first_bldg((u8)ids[i])].cost;
        tmp_lbl = labels[i];
        if ((i32)cost_i > build_menu_get_avail_gold(app, reg_idx)) {
            tmp_lbl[0] = '%';
        } else if (build_select_can_build_type(app, KingdomRules::group_first_bldg((u8)ids[i]), reg_idx)) {
            tmp_lbl[0] = '@';
        } else {
            tmp_lbl[0] = '%';
        }
    }
}

/* Returns 1 if building group is allowed in `reg_idx` (category 0x17
 * is restricted to the player's capital region). */
u8 build_select_check_bldg_owner(GameApp &app, u8 group_id, u8 reg_idx)
{
    if (kBldgDefs[KingdomRules::group_first_bldg(group_id)].group_id == 0x17) {
        if (app.engine.kingdom().find_player_region() == reg_idx) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* Populates, sorts, and displays the building-type menu for `reg_idx`. */
void build_select_run_menu(GameApp &app, u8 reg_idx)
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

    unit_type = app.engine.world_mut().regions[reg_idx]->unit_type;
    class_bit = (u8)(1U << ((u8)kUnitDefs[unit_type].char_class & 0x1FU));

    ids[0] = (i16)app.engine.kingdom().region_class(reg_idx);
    std::strcpy(label_bufs[0], s_group_names[ids[0]]);
    labels[0] = label_bufs[0];
    count = 1;

    for (g = 7; g <= 48; g++) {
        bldg_id = KingdomRules::group_first_bldg((u8)g);
        if ((kBldgDefs[bldg_id].class_mask & class_bit) != 0 &&
            kBldgDefs[bldg_id].is_upgraded_tier == 0 &&
            build_select_check_bldg_owner(app, (u8)g, reg_idx)) {
            ids[count] = g;
            std::strcpy(label_bufs[count], s_group_names[g]);
            labels[count] = label_bufs[count];
            count++;
        }
    }

    build_select_sort_menu(app, ids, labels, count, reg_idx);

    bldg_id = KingdomRules::group_first_bldg(app.engine.world_mut().regions[reg_idx]->ai_build_grp);
    AssetStore::sprintf(
        prompt,
        "Building is now %s.  Select type of building.",
        kBldgDefs[bldg_id].name
    );

    sel = menu_run_paged_0(app, labels, count, prompt);
    if (sel != 0) {
        app.engine.world_mut().regions[reg_idx]->ai_build_grp = (u8)ids[sel - 1];
    }
}

} // namespace stronghold
