/*
 * build_select.c: Building type selector, buildability checks & group tables.
 */
#include <cstring>
#include "strong.hpp"
namespace stronghold {

/* Building variant lists (length-prefixed byte arrays) */
static constexpr u8 s_grp_inn[]         = { 1, 4 };
static constexpr u8 s_grp_house0[]      = { 1, 22 };
static constexpr u8 s_grp_house1[]      = { 1, 7 };
static constexpr u8 s_grp_house2[]      = { 1, 37 };
static constexpr u8 s_grp_house3[]      = { 1, 34 };
static constexpr u8 s_grp_house4[]      = { 1, 52 };
static constexpr u8 s_grp_house5[]      = { 1, 19 };
static constexpr u8 s_grp_house6[]      = { 1, 40 };
static constexpr u8 s_grp_farmland[]    = { 1, 1 };
static constexpr u8 s_grp_temple[]      = { 1, 10 };
static constexpr u8 s_grp_forge[]       = { 1, 55 };
static constexpr u8 s_grp_university[]  = { 1, 25 };
static constexpr u8 s_grp_thief_den[]   = { 1, 13 };
static constexpr u8 s_grp_social[]      = { 1, 58 };
static constexpr u8 s_grp_tower[]       = { 1, 28 };
static constexpr u8 s_grp_granary[]     = { 1, 31 };
static constexpr u8 s_grp_guard[]       = { 1, 43 };
static constexpr u8 s_grp_elf_garden[]  = { 1, 168 };
static constexpr u8 s_grp_tree[]        = { 9, 85, 86, 87, 88, 89, 90, 91, 92, 93 };
static constexpr u8 s_grp_ew_wall[]     = { 1, 151 };
static constexpr u8 s_grp_ns_wall[]     = { 1, 152 };
static constexpr u8 s_grp_ew_bridge[]   = { 1, 160 };
static constexpr u8 s_grp_ns_bridge[]   = { 1, 161 };
static constexpr u8 s_grp_market[]      = { 6, 46, 47, 48, 49, 50, 51 };
static constexpr u8 s_grp_ew_gate[]     = { 1, 162 };
static constexpr u8 s_grp_ns_gate[]     = { 1, 163 };
static constexpr u8 s_grp_fletcher[]    = { 1, 171 };
static constexpr u8 s_grp_bath[]        = { 1, 174 };
static constexpr u8 s_grp_mason[]       = { 1, 177 };
static constexpr u8 s_grp_jeweler[]     = { 1, 180 };
static constexpr u8 s_grp_glass[]       = { 1, 183 };
static constexpr u8 s_grp_outpost0[]    = { 1, 184 };
static constexpr u8 s_grp_outpost1[]    = { 1, 185 };
static constexpr u8 s_grp_outpost2[]    = { 1, 186 };
static constexpr u8 s_grp_outpost3[]    = { 1, 187 };
static constexpr u8 s_grp_outpost4[]    = { 1, 188 };
static constexpr u8 s_grp_outpost5[]    = { 1, 189 };
static constexpr u8 s_grp_outpost6[]    = { 1, 190 };
static constexpr u8 s_grp_vault[]       = { 1, 191 };
static constexpr u8 s_grp_forester[]    = { 1, 194 };
static constexpr u8 s_grp_builder[]     = { 1, 195 };
static constexpr u8 s_grp_bazaar[]      = { 1, 196 };
static constexpr u8 s_grp_arena[]       = { 1, 199 };
static constexpr u8 s_grp_toymaker[]    = { 1, 200 };
static constexpr u8 s_grp_bakery[]      = { 1, 203 };
static constexpr u8 s_grp_gaming[]      = { 1, 206 };
static constexpr u8 s_grp_scribery[]    = { 1, 209 };
static constexpr u8 s_grp_magic_mill[]  = { 1, 212 };
static constexpr u8 s_grp_armory[]      = { 1, 215 };

static constexpr const u8 *s_bldg_groups[49] = {
    s_grp_house0, s_grp_house1, s_grp_house2, s_grp_house3,
    s_grp_house4, s_grp_house5, s_grp_house6, s_grp_farmland,
    s_grp_inn, s_grp_temple, s_grp_forge, s_grp_university,
    s_grp_tower, s_grp_granary, s_grp_market, s_grp_tree,
    s_grp_ew_wall, s_grp_ns_wall, s_grp_ew_bridge, s_grp_ns_bridge,
    s_grp_guard, s_grp_thief_den, s_grp_social, s_grp_ew_gate,
    s_grp_ns_gate, s_grp_elf_garden, s_grp_fletcher, s_grp_bath,
    s_grp_mason, s_grp_jeweler, s_grp_glass, s_grp_outpost0,
    s_grp_outpost1, s_grp_outpost2, s_grp_outpost3, s_grp_outpost4,
    s_grp_outpost5, s_grp_outpost6, s_grp_vault, s_grp_forester,
    s_grp_builder, s_grp_bazaar, s_grp_arena, s_grp_toymaker,
    s_grp_bakery, s_grp_gaming, s_grp_scribery, s_grp_magic_mill,
    s_grp_armory
};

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

/* Returns the lord's class index (0..6), or 0 if unassigned (-1). */
u8 build_select_region_class(GameApp &app, u8 reg_idx)
{
    i8 cls;

    cls = app.world.regions[reg_idx]->char_class;
    if (cls == -1) {
        return 0;
    }
    return (u8)cls;
}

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
        for (i = 0; i < app.world.unit_count; i++) {
            u = &app.world.units[i];
            if (u->region_idx == reg_idx && u->level >= req) {
                return 1;
            }
        }
        return 0;
    }

    player_reg = kingdom_find_player_region(app);
    if (player_reg == 0xFFU) {
        return 0;
    }
    if (app.world.regions[player_reg]->castle_rank < req) {
        return 0;
    }
    if (kBldgDefs[bldg_id].group_id == 0x12) {
        guild_cnt = (u8)app.world.outpost_count;
        for (i = 0; i < app.world.build_queue_count; i++) {
            if (kBldgDefs[app.world.build_queue[i].bldg_id].group_id == 0x12) {
                guild_cnt++;
            }
        }
        if (guild_cnt >= 5) {
            return 0;
        }
        if (app.world.regions[player_reg]->castle_rank < (u8)(guild_cnt + 4U)) {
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
        cost_i = kBldgDefs[build_select_group_first_bldg((u8)ids[i])].cost;
        for (j = (i16)(i + 1); j < count; j++) {
            cost_j = kBldgDefs[build_select_group_first_bldg((u8)ids[j])].cost;
            if (cost_j < cost_i) {
                tmp_id = ids[j];
                ids[j] = ids[i];
                ids[i] = tmp_id;

                tmp_lbl = labels[j];
                labels[j] = labels[i];
                labels[i] = tmp_lbl;

                cost_i = kBldgDefs[build_select_group_first_bldg((u8)ids[i])].cost;
            }
        }
    }

    for (i = 0; i < count; i++) {
        cost_i = kBldgDefs[build_select_group_first_bldg((u8)ids[i])].cost;
        tmp_lbl = labels[i];
        if ((i32)cost_i > build_menu_get_avail_gold(app, reg_idx)) {
            tmp_lbl[0] = '%';
        } else if (build_select_can_build_type(app, build_select_group_first_bldg((u8)ids[i]), reg_idx)) {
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
    if (kBldgDefs[build_select_group_first_bldg(group_id)].group_id == 0x17) {
        if (kingdom_find_player_region(app) == reg_idx) {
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

    unit_type = app.world.regions[reg_idx]->unit_type;
    class_bit = (u8)(1U << ((u8)kUnitDefs[unit_type].char_class & 0x1FU));

    ids[0] = (i16)build_select_region_class(app, reg_idx);
    std::strcpy(label_bufs[0], s_group_names[ids[0]]);
    labels[0] = label_bufs[0];
    count = 1;

    for (g = 7; g <= 48; g++) {
        bldg_id = build_select_group_first_bldg((u8)g);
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

    bldg_id = build_select_group_first_bldg(app.world.regions[reg_idx]->ai_build_grp);
    AssetStore::sprintf(
        prompt,
        "Building is now %s.  Select type of building.",
        kBldgDefs[bldg_id].name
    );

    sel = menu_run_paged_0(app, labels, count, prompt);
    if (sel != 0) {
        app.world.regions[reg_idx]->ai_build_grp = (u8)ids[sel - 1];
    }
}

/* Returns the primary building ID for building group `group_id`. */
u8 build_select_group_first_bldg(u8 group_id)
{
    return s_bldg_groups[group_id][1];
}

/* Returns a randomly selected variant building ID for `group_id`. */
u8 build_select_group_rand_bldg(GameApp &app, u8 group_id)
{
    const u8 *grp = s_bldg_groups[group_id];
    return grp[1 + (u8)app.assets.rand_range((i16)grp[0])];
}

} // namespace stronghold
