/*
 * OVR_35: Building type selector, buildability checks & group tables.
 * Original overlay 35 (seg 0x643f, 1,534 bytes, 7 functions).
 */
#include "strong.h"
#include "globals.h"

/* Building variant lists (length-prefixed byte arrays, originally DGROUP 0x6592..0x6600) */
static byte s_grp_inn[]         = { 1, 4 };
static byte s_grp_house0[]      = { 1, 22 };
static byte s_grp_house1[]      = { 1, 7 };
static byte s_grp_house2[]      = { 1, 37 };
static byte s_grp_house3[]      = { 1, 34 };
static byte s_grp_house4[]      = { 1, 52 };
static byte s_grp_house5[]      = { 1, 19 };
static byte s_grp_house6[]      = { 1, 40 };
static byte s_grp_farmland[]    = { 1, 1 };
static byte s_grp_temple[]      = { 1, 10 };
static byte s_grp_forge[]       = { 1, 55 };
static byte s_grp_university[]  = { 1, 25 };
static byte s_grp_thief_den[]   = { 1, 13 };
static byte s_grp_social[]      = { 1, 58 };
static byte s_grp_tower[]       = { 1, 28 };
static byte s_grp_granary[]     = { 1, 31 };
static byte s_grp_guard[]       = { 1, 43 };
static byte s_grp_elf_garden[]  = { 1, 168 };
static byte s_grp_tree[]        = { 9, 85, 86, 87, 88, 89, 90, 91, 92, 93 };
static byte s_grp_ew_wall[]     = { 1, 151 };
static byte s_grp_ns_wall[]     = { 1, 152 };
static byte s_grp_ew_bridge[]   = { 1, 160 };
static byte s_grp_ns_bridge[]   = { 1, 161 };
static byte s_grp_market[]      = { 6, 46, 47, 48, 49, 50, 51 };
static byte s_grp_ew_gate[]     = { 1, 162 };
static byte s_grp_ns_gate[]     = { 1, 163 };
static byte s_grp_fletcher[]    = { 1, 171 };
static byte s_grp_bath[]        = { 1, 174 };
static byte s_grp_mason[]       = { 1, 177 };
static byte s_grp_jeweler[]     = { 1, 180 };
static byte s_grp_glass[]       = { 1, 183 };
static byte s_grp_outpost0[]    = { 1, 184 };
static byte s_grp_outpost1[]    = { 1, 185 };
static byte s_grp_outpost2[]    = { 1, 186 };
static byte s_grp_outpost3[]    = { 1, 187 };
static byte s_grp_outpost4[]    = { 1, 188 };
static byte s_grp_outpost5[]    = { 1, 189 };
static byte s_grp_outpost6[]    = { 1, 190 };
static byte s_grp_vault[]       = { 1, 191 };
static byte s_grp_forester[]    = { 1, 194 };
static byte s_grp_builder[]     = { 1, 195 };
static byte s_grp_bazaar[]      = { 1, 196 };
static byte s_grp_arena[]       = { 1, 199 };
static byte s_grp_toymaker[]    = { 1, 200 };
static byte s_grp_bakery[]      = { 1, 203 };
static byte s_grp_gaming[]      = { 1, 206 };
static byte s_grp_scribery[]    = { 1, 209 };
static byte s_grp_magic_mill[]  = { 1, 212 };
static byte s_grp_armory[]      = { 1, 215 };

static byte far *s_bldg_groups[49] = {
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

static char far *s_group_names[49] = {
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

/* ------------------------------------------------------------------ *
 * 0000: ovr35_region_class  (thunk 03)                               *
 * Returns the lord's class index (0..6), or 0 if unassigned (-1).    *
 * ------------------------------------------------------------------ */
byte far ovr35_region_class(byte reg_idx)
{
    signed char cls;

    cls = (signed char)((byte far *)g_temp_allocs[reg_idx])[0x2F];
    if (cls == -1) {
        return 0;
    }
    return (byte)cls;
}

/* ------------------------------------------------------------------ *
 * 003d: ovr35_can_build_type  (thunk 04)                             *
 * Checks whether `reg_idx` meets level/castle/guild-cap requirements *
 * to construct building `bldg_id`.                                   *
 * ------------------------------------------------------------------ */
byte far ovr35_can_build_type(byte bldg_id, byte reg_idx)
{
    byte req;
    byte player_reg;
    byte guild_cnt;
    word i;
    byte far *u;

    req = g_bldg_defs[bldg_id].props[24];
    if (req == 1) {
        return 1;
    }
    req &= 0x7F;
    if ((g_bldg_defs[bldg_id].props[24] & 0x80) == 0) {
        for (i = 0; i < g_unit_count; i++) {
            u = (byte far *)g_units + i * 0x37;
            if (u[0x1A] == reg_idx && u[0x0F] >= req) {
                return 1;
            }
        }
        return 0;
    }

    player_reg = ovr21_find_player_region();
    if (player_reg == 0xFF) {
        return 0;
    }
    if (((byte far *)g_temp_allocs[player_reg])[0x86] < req) {
        return 0;
    }
    if (g_bldg_defs[bldg_id].props[23] == 0x12) {
        guild_cnt = (byte)g_world_state_92c6;
        for (i = 0; i < g_world_flag_91df; i++) {
            if (g_bldg_defs[g_build_queue[i].bldg_id].props[23] == 0x12) {
                guild_cnt++;
            }
        }
        if (guild_cnt >= 5) {
            return 0;
        }
        if (((byte far *)g_temp_allocs[player_reg])[0x86] < guild_cnt + 4) {
            return 0;
        }
        return 1;
    }
    return 1;
}

/* ------------------------------------------------------------------ *
 * 01b0: ovr35_sort_build_menu  (thunk 05)                            *
 * Sorts building options by gold cost and prefixes each label with   *
 * '@' (available) or '%' (unaffordable or locked).                   *
 * ------------------------------------------------------------------ */
void far ovr35_sort_build_menu(int far *ids, char far * far *labels, int count, byte reg_idx)
{
    int i;
    int j;
    word cost_i;
    word cost_j;
    int tmp_id;
    char far *tmp_lbl;

    for (i = 0; i < count - 1; i++) {
        cost_i = *(word far *)(&g_bldg_defs[ovr35_group_first_bldg((byte)ids[i])].props[9]);
        for (j = i + 1; j < count; j++) {
            cost_j = *(word far *)(&g_bldg_defs[ovr35_group_first_bldg((byte)ids[j])].props[9]);
            if (cost_j < cost_i) {
                tmp_id = ids[j];
                ids[j] = ids[i];
                ids[i] = tmp_id;

                tmp_lbl = labels[j];
                labels[j] = labels[i];
                labels[i] = tmp_lbl;

                cost_i = *(word far *)(&g_bldg_defs[ovr35_group_first_bldg((byte)ids[i])].props[9]);
            }
        }
    }

    for (i = 0; i < count; i++) {
        cost_i = *(word far *)(&g_bldg_defs[ovr35_group_first_bldg((byte)ids[i])].props[9]);
        tmp_lbl = labels[i];
        if ((long)cost_i > ovr45_get_avail_gold(reg_idx)) {
            tmp_lbl[0] = '%';
        } else if (ovr35_can_build_type(ovr35_group_first_bldg((byte)ids[i]), reg_idx)) {
            tmp_lbl[0] = '@';
        } else {
            tmp_lbl[0] = '%';
        }
    }
}

/* ------------------------------------------------------------------ *
 * 0393: ovr35_check_bldg_owner  (thunk 06)                           *
 * Returns 1 if building group is allowed in `reg_idx` (category 0x17 *
 * is restricted to the player's capital region).                     *
 * ------------------------------------------------------------------ */
byte far ovr35_check_bldg_owner(byte group_id, byte reg_idx)
{
    if (g_bldg_defs[ovr35_group_first_bldg(group_id)].props[23] == 0x17) {
        if (ovr21_find_player_region() == reg_idx) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ *
 * 03dd: ovr35_select_bldg_menu  (thunk 00)                           *
 * Populates, sorts, and displays the building-type menu for `reg_idx`.*
 * ------------------------------------------------------------------ */
void far ovr35_select_bldg_menu(byte reg_idx)
{
    int ids[49];
    char far *labels[49];
    char prompt[200];
    int count;
    int g;
    byte sel;
    byte class_bit;
    byte unit_type;
    byte bldg_id;

    unit_type = ((byte far *)g_temp_allocs[reg_idx])[0x3E];
    class_bit = (byte)(1 << (g_unit_defs[unit_type].extra[0x1A] & 0x1F));

    ids[0] = (int)ovr35_region_class(reg_idx);
    labels[0] = s_group_names[ids[0]];
    count = 1;

    for (g = 7; g <= 48; g++) {
        bldg_id = ovr35_group_first_bldg((byte)g);
        if ((g_bldg_defs[bldg_id].props[3] & class_bit) != 0 &&
            g_bldg_defs[ovr35_group_first_bldg((byte)g)].props[17] == 0 &&
            ovr35_check_bldg_owner((byte)g, reg_idx)) {
            ids[count] = g;
            labels[count] = s_group_names[g];
            count++;
        }
    }

    ovr35_sort_build_menu(ids, labels, count, reg_idx);

    bldg_id = ovr35_group_first_bldg(((byte far *)g_temp_allocs[reg_idx])[0x85]);
    ovr17_vsprintf_ret(
        prompt,
        "Building is now %s.  Select type of building.",
        g_bldg_defs[bldg_id].name
    );

    sel = ovr28_run_paged_menu_0(labels, count, prompt);
    if (sel != 0) {
        ((byte far *)g_temp_allocs[reg_idx])[0x85] = (byte)ids[sel - 1];
    }
}

/* ------------------------------------------------------------------ *
 * 05ac: ovr35_group_first_bldg  (thunk 01)                           *
 * Returns the primary building ID for building group `group_id`.     *
 * ------------------------------------------------------------------ */
byte far ovr35_group_first_bldg(byte group_id)
{
    return s_bldg_groups[group_id][1];
}

/* ------------------------------------------------------------------ *
 * 05c3: ovr35_group_rand_bldg  (thunk 02)                            *
 * Returns a randomly selected variant building ID for `group_id`.    *
 * ------------------------------------------------------------------ */
byte far ovr35_group_rand_bldg(byte group_id)
{
    byte far *grp;

    grp = s_bldg_groups[group_id];
    return grp[1 + (byte)ovr17_rand_range(grp[0])];
}
