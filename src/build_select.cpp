/*
 * build_select.c: Building type selector, buildability checks & group tables.
 */
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* Building variant lists (length-prefixed byte arrays) */
static u8 s_grp_inn[]         = { 1, 4 };
static u8 s_grp_house0[]      = { 1, 22 };
static u8 s_grp_house1[]      = { 1, 7 };
static u8 s_grp_house2[]      = { 1, 37 };
static u8 s_grp_house3[]      = { 1, 34 };
static u8 s_grp_house4[]      = { 1, 52 };
static u8 s_grp_house5[]      = { 1, 19 };
static u8 s_grp_house6[]      = { 1, 40 };
static u8 s_grp_farmland[]    = { 1, 1 };
static u8 s_grp_temple[]      = { 1, 10 };
static u8 s_grp_forge[]       = { 1, 55 };
static u8 s_grp_university[]  = { 1, 25 };
static u8 s_grp_thief_den[]   = { 1, 13 };
static u8 s_grp_social[]      = { 1, 58 };
static u8 s_grp_tower[]       = { 1, 28 };
static u8 s_grp_granary[]     = { 1, 31 };
static u8 s_grp_guard[]       = { 1, 43 };
static u8 s_grp_elf_garden[]  = { 1, 168 };
static u8 s_grp_tree[]        = { 9, 85, 86, 87, 88, 89, 90, 91, 92, 93 };
static u8 s_grp_ew_wall[]     = { 1, 151 };
static u8 s_grp_ns_wall[]     = { 1, 152 };
static u8 s_grp_ew_bridge[]   = { 1, 160 };
static u8 s_grp_ns_bridge[]   = { 1, 161 };
static u8 s_grp_market[]      = { 6, 46, 47, 48, 49, 50, 51 };
static u8 s_grp_ew_gate[]     = { 1, 162 };
static u8 s_grp_ns_gate[]     = { 1, 163 };
static u8 s_grp_fletcher[]    = { 1, 171 };
static u8 s_grp_bath[]        = { 1, 174 };
static u8 s_grp_mason[]       = { 1, 177 };
static u8 s_grp_jeweler[]     = { 1, 180 };
static u8 s_grp_glass[]       = { 1, 183 };
static u8 s_grp_outpost0[]    = { 1, 184 };
static u8 s_grp_outpost1[]    = { 1, 185 };
static u8 s_grp_outpost2[]    = { 1, 186 };
static u8 s_grp_outpost3[]    = { 1, 187 };
static u8 s_grp_outpost4[]    = { 1, 188 };
static u8 s_grp_outpost5[]    = { 1, 189 };
static u8 s_grp_outpost6[]    = { 1, 190 };
static u8 s_grp_vault[]       = { 1, 191 };
static u8 s_grp_forester[]    = { 1, 194 };
static u8 s_grp_builder[]     = { 1, 195 };
static u8 s_grp_bazaar[]      = { 1, 196 };
static u8 s_grp_arena[]       = { 1, 199 };
static u8 s_grp_toymaker[]    = { 1, 200 };
static u8 s_grp_bakery[]      = { 1, 203 };
static u8 s_grp_gaming[]      = { 1, 206 };
static u8 s_grp_scribery[]    = { 1, 209 };
static u8 s_grp_magic_mill[]  = { 1, 212 };
static u8 s_grp_armory[]      = { 1, 215 };

static u8 *s_bldg_groups[49] = {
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

/* Menu labels (first char is mutated in-place between '@' and '%') */
static char s_lbl_housing[]     = "@Housing";
static char s_lbl_farmland[]    = "@Farmland";
static char s_lbl_inn[]         = "@Inn";
static char s_lbl_temple[]      = "@Temple";
static char s_lbl_forge[]       = "@Forge";
static char s_lbl_university[]  = "@University";
static char s_lbl_tower[]       = "@Tower";
static char s_lbl_granary[]     = "@Granary";
static char s_lbl_market[]      = "@Marketplace";
static char s_lbl_tree[]        = "@Tree";
static char s_lbl_ew_wall[]     = "@E/W wall";
static char s_lbl_ns_wall[]     = "@N/S wall";
static char s_lbl_ew_bridge[]   = "@E/W bridge";
static char s_lbl_ns_bridge[]   = "@N/S bridge";
static char s_lbl_guard[]       = "@Guard house";
static char s_lbl_thief_den[]   = "@Thieve's Den";
static char s_lbl_social[]      = "@Social hall";
static char s_lbl_ew_gate[]     = "@E/W gate";
static char s_lbl_ns_gate[]     = "@N/S gate";
static char s_lbl_elf_garden[]  = "@Elf Gardens";
static char s_lbl_fletcher[]    = "@Fletcher";
static char s_lbl_bath[]        = "@public bath";
static char s_lbl_mason[]       = "@mason's hall";
static char s_lbl_jeweler[]     = "@jeweler";
static char s_lbl_glass[]       = "@glassworks";
static char s_lbl_outpost[]     = "@outpost";
static char s_lbl_vault[]       = "@vault";
static char s_lbl_forester[]    = "@Forester's camp";
static char s_lbl_builder[]     = "@Builder's hall";
static char s_lbl_bazaar[]      = "@bazaar";
static char s_lbl_arena[]       = "@arena";
static char s_lbl_toymaker[]    = "@toymaker";
static char s_lbl_bakery[]      = "@bakery";
static char s_lbl_gaming[]      = "@gaming hall";
static char s_lbl_scribery[]    = "@scribery";
static char s_lbl_magic_mill[]  = "@magic mill";
static char s_lbl_armory[]      = "@armory";

static char *s_group_names[49] = {
    s_lbl_housing, s_lbl_housing, s_lbl_housing, s_lbl_housing,
    s_lbl_housing, s_lbl_housing, s_lbl_housing, s_lbl_farmland,
    s_lbl_inn, s_lbl_temple, s_lbl_forge, s_lbl_university,
    s_lbl_tower, s_lbl_granary, s_lbl_market, s_lbl_tree,
    s_lbl_ew_wall, s_lbl_ns_wall, s_lbl_ew_bridge, s_lbl_ns_bridge,
    s_lbl_guard, s_lbl_thief_den, s_lbl_social, s_lbl_ew_gate,
    s_lbl_ns_gate, s_lbl_elf_garden, s_lbl_fletcher, s_lbl_bath,
    s_lbl_mason, s_lbl_jeweler, s_lbl_glass, s_lbl_outpost,
    s_lbl_outpost, s_lbl_outpost, s_lbl_outpost, s_lbl_outpost,
    s_lbl_outpost, s_lbl_outpost, s_lbl_vault, s_lbl_forester,
    s_lbl_builder, s_lbl_bazaar, s_lbl_arena, s_lbl_toymaker,
    s_lbl_bakery, s_lbl_gaming, s_lbl_scribery, s_lbl_magic_mill,
    s_lbl_armory
};

/* Returns the lord's class index (0..6), or 0 if unassigned (-1). */
u8 build_select_region_class(u8 reg_idx)
{
    i8 cls;

    cls = engine_ctx().world.regions[reg_idx]->char_class;
    if (cls == -1) {
        return 0;
    }
    return (u8)cls;
}

/* Checks whether `reg_idx` meets level/castle/guild-cap requirements
 * to construct building `bldg_id`. */
u8 build_select_can_build_type(u8 bldg_id, u8 reg_idx)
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
        for (i = 0; i < engine_ctx().world.unit_count; i++) {
            u = &engine_ctx().world.units[i];
            if (u->region_idx == reg_idx && u->level >= req) {
                return 1;
            }
        }
        return 0;
    }

    player_reg = kingdom_find_player_region();
    if (player_reg == 0xFFU) {
        return 0;
    }
    if (engine_ctx().world.regions[player_reg]->castle_rank < req) {
        return 0;
    }
    if (kBldgDefs[bldg_id].group_id == 0x12) {
        guild_cnt = (u8)engine_ctx().world.outpost_count;
        for (i = 0; i < engine_ctx().world.build_queue_count; i++) {
            if (kBldgDefs[engine_ctx().world.build_queue[i].bldg_id].group_id == 0x12) {
                guild_cnt++;
            }
        }
        if (guild_cnt >= 5) {
            return 0;
        }
        if (engine_ctx().world.regions[player_reg]->castle_rank < (u8)(guild_cnt + 4U)) {
            return 0;
        }
        return 1;
    }
    return 1;
}

/* Sorts building options by gold cost and prefixes each label with
 * '@' (available) or '%' (unaffordable or locked). */
void build_select_sort_menu(i16 *ids, char **labels, i16 count, u8 reg_idx)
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
        if ((i32)cost_i > build_menu_get_avail_gold(reg_idx)) {
            tmp_lbl[0] = '%';
        } else if (build_select_can_build_type(build_select_group_first_bldg((u8)ids[i]), reg_idx)) {
            tmp_lbl[0] = '@';
        } else {
            tmp_lbl[0] = '%';
        }
    }
}

/* Returns 1 if building group is allowed in `reg_idx` (category 0x17
 * is restricted to the player's capital region). */
u8 build_select_check_bldg_owner(u8 group_id, u8 reg_idx)
{
    if (kBldgDefs[build_select_group_first_bldg(group_id)].group_id == 0x17) {
        if (kingdom_find_player_region() == reg_idx) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* Populates, sorts, and displays the building-type menu for `reg_idx`. */
void build_select_run_menu(u8 reg_idx)
{
    i16 ids[49];
    char *labels[49];
    char prompt[200];
    i16 count;
    i16 g;
    u8 sel;
    u8 class_bit;
    u8 unit_type;
    u8 bldg_id;

    unit_type = engine_ctx().world.regions[reg_idx]->unit_type;
    class_bit = (u8)(1U << ((u8)kUnitDefs[unit_type].char_class & 0x1FU));

    ids[0] = (i16)build_select_region_class(reg_idx);
    labels[0] = s_group_names[ids[0]];
    count = 1;

    for (g = 7; g <= 48; g++) {
        bldg_id = build_select_group_first_bldg((u8)g);
        if ((kBldgDefs[bldg_id].class_mask & class_bit) != 0 &&
            kBldgDefs[bldg_id].is_upgraded_tier == 0 &&
            build_select_check_bldg_owner((u8)g, reg_idx)) {
            ids[count] = g;
            labels[count] = s_group_names[g];
            count++;
        }
    }

    build_select_sort_menu(ids, labels, count, reg_idx);

    bldg_id = build_select_group_first_bldg(engine_ctx().world.regions[reg_idx]->ai_build_grp);
    res_sprintf(
        prompt,
        "Building is now %s.  Select type of building.",
        kBldgDefs[bldg_id].name
    );

    sel = menu_run_paged_0(labels, count, prompt);
    if (sel != 0) {
        engine_ctx().world.regions[reg_idx]->ai_build_grp = (u8)ids[sel - 1];
    }
}

/* Returns the primary building ID for building group `group_id`. */
u8 build_select_group_first_bldg(u8 group_id)
{
    return s_bldg_groups[group_id][1];
}

/* Returns a randomly selected variant building ID for `group_id`. */
u8 build_select_group_rand_bldg(u8 group_id)
{
    u8 *grp = s_bldg_groups[group_id];
    return grp[1 + (u8)res_rand_range((i16)grp[0])];
}

} // namespace stronghold
