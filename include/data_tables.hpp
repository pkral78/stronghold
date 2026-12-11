#pragma once

/*
 * Immutable static game data tables (const / constexpr).
 * Storage for large tables lives in src/data_defs.cpp, src/data_rules.cpp,
 * and src/data_files.cpp.
 */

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
