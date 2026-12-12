/*
 * core_helpers.cpp: Pure domain/rules helpers extracted from UI modules
 *                   (dice/stat rolls, kingdom lookups, building tile/group queries,
 *                   sector coordinate snapping, and view-toggle world check).
 */
#include "sim.hpp"

namespace stronghold {

namespace {

constexpr i16 kMapW = 148;

/* Building variant lists (length-prefixed byte arrays) */
constexpr u8 s_grp_inn[]         = { 1, 4 };
constexpr u8 s_grp_house0[]      = { 1, 22 };
constexpr u8 s_grp_house1[]      = { 1, 7 };
constexpr u8 s_grp_house2[]      = { 1, 37 };
constexpr u8 s_grp_house3[]      = { 1, 34 };
constexpr u8 s_grp_house4[]      = { 1, 52 };
constexpr u8 s_grp_house5[]      = { 1, 19 };
constexpr u8 s_grp_house6[]      = { 1, 40 };
constexpr u8 s_grp_farmland[]    = { 1, 1 };
constexpr u8 s_grp_temple[]      = { 1, 10 };
constexpr u8 s_grp_forge[]       = { 1, 55 };
constexpr u8 s_grp_university[]  = { 1, 25 };
constexpr u8 s_grp_thief_den[]   = { 1, 13 };
constexpr u8 s_grp_social[]      = { 1, 58 };
constexpr u8 s_grp_tower[]       = { 1, 28 };
constexpr u8 s_grp_granary[]     = { 1, 31 };
constexpr u8 s_grp_guard[]       = { 1, 43 };
constexpr u8 s_grp_elf_garden[]  = { 1, 168 };
constexpr u8 s_grp_tree[]        = { 9, 85, 86, 87, 88, 89, 90, 91, 92, 93 };
constexpr u8 s_grp_ew_wall[]     = { 1, 151 };
constexpr u8 s_grp_ns_wall[]     = { 1, 152 };
constexpr u8 s_grp_ew_bridge[]   = { 1, 160 };
constexpr u8 s_grp_ns_bridge[]   = { 1, 161 };
constexpr u8 s_grp_market[]      = { 6, 46, 47, 48, 49, 50, 51 };
constexpr u8 s_grp_ew_gate[]     = { 1, 162 };
constexpr u8 s_grp_ns_gate[]     = { 1, 163 };
constexpr u8 s_grp_fletcher[]    = { 1, 171 };
constexpr u8 s_grp_bath[]        = { 1, 174 };
constexpr u8 s_grp_mason[]       = { 1, 177 };
constexpr u8 s_grp_jeweler[]     = { 1, 180 };
constexpr u8 s_grp_glass[]       = { 1, 183 };
constexpr u8 s_grp_outpost0[]    = { 1, 184 };
constexpr u8 s_grp_outpost1[]    = { 1, 185 };
constexpr u8 s_grp_outpost2[]    = { 1, 186 };
constexpr u8 s_grp_outpost3[]    = { 1, 187 };
constexpr u8 s_grp_outpost4[]    = { 1, 188 };
constexpr u8 s_grp_outpost5[]    = { 1, 189 };
constexpr u8 s_grp_outpost6[]    = { 1, 190 };
constexpr u8 s_grp_vault[]       = { 1, 191 };
constexpr u8 s_grp_forester[]    = { 1, 194 };
constexpr u8 s_grp_builder[]     = { 1, 195 };
constexpr u8 s_grp_bazaar[]      = { 1, 196 };
constexpr u8 s_grp_arena[]       = { 1, 199 };
constexpr u8 s_grp_toymaker[]    = { 1, 200 };
constexpr u8 s_grp_bakery[]      = { 1, 203 };
constexpr u8 s_grp_gaming[]      = { 1, 206 };
constexpr u8 s_grp_scribery[]    = { 1, 209 };
constexpr u8 s_grp_magic_mill[]  = { 1, 212 };
constexpr u8 s_grp_armory[]      = { 1, 215 };

constexpr const u8 *s_bldg_groups[49] = {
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

} // namespace

/* Snaps tile X coordinate to its 4-tile sector center. */
i16 offscreen_tile_to_map_x(i16 x)
{
    return static_cast<i16>((x + 2) & ~3);
}

/* Roll `num` dice each with `sides` faces (1..sides). */
u8 lord_roll_dice(GameEngine &engine, i16 num, i16 sides)
{
    u8 total = 0;
    u8 n = static_cast<u8>(num);

    while (n != 0) {
        total = static_cast<u8>(total + engine.rand_range(static_cast<i16>(static_cast<u8>(sides))) + 1U);
        n--;
    }
    return total;
}

/* Roll 6 ability scores (3d6 + rand(4), clamped to 18) for a lord record. */
void lord_roll_stats(GameEngine &engine, void *reg)
{
    Region *r = static_cast<Region *>(reg);

    for (u8 i = 0; i < 6; i++) {
        u8 val = static_cast<u8>(lord_roll_dice(engine, 3, 6) + static_cast<u8>(engine.rand_range(4)));
        if (val > 18) {
            val = 18;
        }
        r->abilities[i] = val;
    }
    r->sheet_flags |= to_raw(SheetFlag::Stats);
}

/* Standard D&D Rules Cyclopedia ability modifier table (-3..+3). */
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

/* Return region index of the primary player stronghold (reg->castle_rank != 0), or 0xFF. */
u8 kingdom_find_player_region(const WorldState &world)
{
    for (u8 i = 0; i < world.region_count; i++) {
        if (world.regions[i]->castle_rank != 0) {
            return i;
        }
    }
    return 0xFF;
}

u8 kingdom_find_player_region(const GameEngine &engine)
{
    return kingdom_find_player_region(engine.world());
}

/* Average popularity (reg->morale) across all active player regions. */
u16 kingdom_get_popularity(GameEngine &engine)
{
    const WorldState &world = engine.world();
    u16 sum = 0;
    u8 count = 0;

    for (int i = 0; i < static_cast<int>(world.region_count); i++) {
        const Region *r = world.regions[i].get();
        if (r->is_active != 0 && r->side == 0) {
            sum = static_cast<u16>(sum + static_cast<u16>(r->morale));
            count++;
        }
    }
    if (count != 0) {
        sum = static_cast<u16>(sum / static_cast<u16>(count));
    }
    return sum;
}

/* Rebuild the 5-slot active-party region mapping table world.party_exists[5]. */
void kingdom_reset_ui(GameEngine &engine)
{
    WorldState &world = engine.world_mut();

    for (int i = 0; i < 5; i++) {
        world.party_exists[i] = -1;
    }
    for (int i = 0; i < static_cast<int>(world.region_count); i++) {
        const Region *reg = world.regions[i].get();
        if (reg->is_active != 0 && static_cast<i8>(reg->party_idx) != -1) {
            world.party_exists[reg->party_idx] = static_cast<i8>(i);
        }
    }
}

u8 build_menu_get_tile_bldg(const WorldState &world, i16 x, i16 y)
{
    if (x >= 0 && x < kMapW && y >= 0 && y < 60) {
        return world.tile_defs[world.map_objs[static_cast<int>(x) * 60 + static_cast<int>(y)]].bldg_id;
    }
    return 0;
}

u8 build_menu_get_tile_bldg(const GameEngine &engine, i16 x, i16 y)
{
    return build_menu_get_tile_bldg(engine.world(), x, y);
}

u16 build_menu_get_tile_obj(const WorldState &world, i16 x, i16 y)
{
    if (x >= 0 && x < kMapW && y >= 0 && y < 60) {
        return world.map_objs[static_cast<int>(x) * 60 + static_cast<int>(y)];
    }
    return 0;
}

u16 build_menu_get_tile_obj(const GameEngine &engine, i16 x, i16 y)
{
    return build_menu_get_tile_obj(engine.world(), x, y);
}

u8 build_menu_is_clear_land(GameEngine &engine, i16 x, i16 y)
{
    if (!render3d_tile_flat(engine, x, y)) {
        return 0;
    }
    if (build_find_at(engine, x, y) != -1) {
        return 0;
    }
    if (build_menu_get_tile_bldg(engine, x, y) != 0) {
        return 0;
    }
    if (kBldgDefs[build_menu_get_tile_bldg(engine, static_cast<i16>(x - 1), y)].width_tiles >= 2) {
        return 0;
    }
    if (kBldgDefs[build_menu_get_tile_bldg(engine, static_cast<i16>(x - 2), y)].width_tiles >= 3) {
        return 0;
    }
    if (kBldgDefs[build_menu_get_tile_bldg(engine, static_cast<i16>(x - 3), y)].width_tiles >= 4) {
        return 0;
    }
    return 1;
}

/* Returns the lord's class index (0..6), or 0 if unassigned (-1). */
u8 build_select_region_class(GameEngine &engine, u8 reg_idx)
{
    i8 cls = engine.world().regions[reg_idx]->char_class;
    if (cls == -1) {
        return 0;
    }
    return static_cast<u8>(cls);
}

/* Returns the primary building ID for building group `group_id`. */
u8 build_select_group_first_bldg(u8 group_id)
{
    return s_bldg_groups[group_id][1];
}

/* Returns a randomly selected variant building ID for `group_id`. */
u8 build_select_group_rand_bldg(GameEngine &engine, u8 group_id)
{
    const u8 *grp = s_bldg_groups[group_id];
    return grp[1 + static_cast<u8>(engine.rand_range(static_cast<i16>(grp[0])))];
}

/* Return 1 if toggling between isometric view and strategic map is permitted. */
u8 hud_can_toggle_view(const GameEngine &engine)
{
    const WorldState &world = engine.world();

    if (engine.config().debug_flag) {
        return 1;
    }
    if (world.player_party_count == 0) {
        return 1;
    }
    if (world.player_party_count == 1 && world.pending_place_reg != 0) {
        return 1;
    }
    for (i16 i = 0; i < 3; i++) {
        if (world.map_flags[static_cast<i32>(world.map_seed_x) * 148 + world.map_seed_y + i - 2] & 8U) {
            return 1;
        }
    }
    return 0;
}

} // namespace stronghold
