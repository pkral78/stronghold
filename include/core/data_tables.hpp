#pragma once

/*
 * Immutable static game data tables (const / constexpr).
 * Storage for large tables lives in src/data_defs.cpp, src/data_rules.cpp,
 * and src/data_files.cpp.
 */

#include <array>

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

/* Unit & FX animation specs, building & unit definitions (src/data_defs.cpp) */
extern const AnimSpec        kAnimSpecs[139];
extern const AnimSpec        kFxAnims[9];
extern const BldgDef         kBldgDefs[248];
extern const UnitDef         kUnitDefs[42];

/* AD&D XP tables and spell definitions (src/data_rules.cpp) */
extern const u32             kXpTables[7][37];
extern const SpellDef        kSpells[15];

/* Asset filename registry (src/data_files.cpp) */
extern const char *const     kFileNames[544];

/* Pure FX AnimSpec lookup over immutable kFxAnims[9] */
inline const AnimSpec *fx_anim_spec(u8 slot) noexcept
{
    for (u8 i = 0U; i < 9U; i++) {
        if (kFxAnims[i].slot == slot) {
            return &kFxAnims[i];
        }
    }
    return nullptr;
}

/*
 * Immutable variant-sprite presence table mirroring AssetStore::bldg_sprites_b[id][1] != nullptr
 * populated by manifest_core.cpp, manifest_bldg.cpp, and manifest_ui.cpp for all 248 buildings.
 * True ranges: 1..45, 52..60, 115..145, 168..238 (156 true, 92 false).
 */
inline constexpr std::array<bool, 248> kBldgHasVariant = []() consteval {
    std::array<bool, 248> a{};
    auto set_range = [&](size_t lo, size_t hi) {
        for (size_t i = lo; i <= hi; i++) {
            a[i] = true;
        }
    };
    set_range(  1U,  45U);
    set_range( 52U,  60U);
    set_range(115U, 145U);
    set_range(168U, 238U);
    return a;
}();

/* Cardinal direction deltas (N, E, S, W) */
inline constexpr i8 kDirDx[4] = {  0,  1,  0, -1 };
inline constexpr i8 kDirDy[4] = { -1,  0,  1,  0 };

/* Unit level filter brackets */
inline constexpr u8 kUnitLvlMin[12] = {
    0, 2, 3, 4, 5, 6, 11, 16, 20, 26, 31, 36
};
inline constexpr u8 kUnitLvlMax[12] = {
    1, 2, 3, 4, 5, 10, 15, 20, 25, 30, 35, 255
};

/* Class, alignment & noble rank title strings */
inline constexpr const char *kClassNames[7] = {
    "Fighter", "Mage", "Cleric", "Thief", "Dwarf", "Elf", "Halfling"
};
inline constexpr const char *kClassPlural[7] = {
    "fighters", "mages", "clerics", "thieves", "dwarves", "elves", "halflings"
};
inline constexpr const char *kClassSingular[7] = {
    "fighter", "mage", "cleric", "thief", "dwarf", "elf", "halfling"
};
inline constexpr const char *kClassUnitNames[7] = {
    "fighter unit", "mage unit", "clerical unit", "thief unit",
    "dwarf unit", "elf unit", "halfling unit"
};
inline constexpr const char *kAlignNames[3] = {
    "Lawful", "Neutral", "Chaotic"
};
inline constexpr const char *kCastleTitles[10][2] = {
    { "CON",       "CHA"          },
    { "Baron ",    "Baroness "    },
    { "Viscount ", "Viscountess " },
    { "Count ",    "Countess "    },
    { "Marquis ",  "Marquise "    },
    { "Duke ",     "Duchess "     },
    { "Archduke ", "Archduchess " },
    { "Prince ",   "Princess "    },
    { "King ",     "Queen "       },
    { "Emperor ",  "Emperess "    }
};

} // namespace stronghold
