#pragma once

/*
 * Enhanced Autonomous Combat Ability definitions, status buff flags,
 * VFX identifiers, and unit-to-ability lookup tables. Pure Tier-1 core data.
 */

#include "types.hpp"

namespace stronghold {

enum class AbilityId : u8 {
    None              = 0,
    ShieldCharge      = 1,
    WhirlwindCleave   = 2,
    FrostNova         = 3,
    ArcaneBlink       = 4,
    RadiantSmite      = 5,
    SanctuaryWard     = 6,
    NimbleEvade       = 7,
    SmokeStepBackstab = 8,
    VenomBlade        = 9,
    SplitVolley       = 10,
    PinningShot       = 11,
    AcrobaticVault    = 12,
    StarfallBarrage   = 13,
    ShieldWallBrace   = 14,
    HammerShockwave   = 15,
    TumbleDodge       = 16,
    DazzlingStone     = 17,
    ScamperLeap       = 18,
    BerserkRush       = 19,
    BoneReassemble    = 20,
    BullCharge        = 21,
    BoulderSlam       = 22,
    BatSwarmBlink     = 23,
    WingGust          = 24,
    SwoopInferno      = 25,
    DarkRiftTeleport  = 26,
    VoidNova          = 27,
    PikeImpale        = 28,
    CaltropToss       = 29,
    PhalanxMarch      = 30,
    ShadowBolt        = 31,
    UnholyBlight      = 32,
    ShadowAmbush      = 33,
    TentacleLash      = 34,
    AcidSpit          = 35,
    SirenScreech      = 36,
    PackPounce        = 37,
    SonicDive         = 38,
    TongueSnatch      = 39,
    VenomVolley       = 40,
    StingerImpale     = 41,
    TalonDive         = 42,
    FeatherFlurry     = 43,
    SporeBurst        = 44,
    ObsidianJuggernaut = 45,
    RootSnare         = 46,
    SerpentVolley     = 47,
    SoulChill         = 48,
    StormBuffet       = 49,
    ThunderSwoop      = 50,
    BurrowAmbush      = 51,
    QuakeHurl         = 52,
    MagmaCleave       = 53,
    SolarDive         = 54,
    RebirthFlare      = 55,
    Count             = 56
};

enum class BuffFlag : u8 {
    None        = 0x00U,
    Braced      = 0x01U,
    Sanctuary   = 0x02U,
    Chilled     = 0x04U,
    Rooted      = 0x08U,
    Poisoned    = 0x10U,
    Reassembled = 0x20U,
    Reviving    = 0x40U
};
ENABLE_BITMASK_OPS(BuffFlag);

enum class AbilityVfxKind : u8 {
    None           = 0,
    FrostNova      = 1,
    RadiantSmite   = 2,
    SanctuaryDome  = 3,
    ChainFork      = 4,
    SmokePuff      = 5,
    MultiArrows    = 6,
    StarfallArrows = 7,
    Shockwave      = 8,
    RicochetArc    = 9,
    WingGust       = 10,
    FireCone       = 11,
    DarkRift       = 12,
    VoidNova       = 13,
    RegenPulse     = 14,
    ShieldBashArc  = 15,
    WhirlwindArc   = 16,
    RageTrail      = 17,
    AcidSplash     = 18,
    SonicRing      = 19,
    TongueWhip     = 20,
    RootTendrils   = 21,
    SoulChillSlash = 22,
    LightningCone  = 23,
    SolarNova      = 24,
    ShadowLance    = 25,
    Count          = 26
};

inline constexpr u8 ABILITY_FLAG_NONE            = 0x00U;
inline constexpr u8 ABILITY_FLAG_DASH            = 0x01U;
inline constexpr u8 ABILITY_FLAG_BLINK           = 0x02U;
inline constexpr u8 ABILITY_FLAG_AOE             = 0x04U;
inline constexpr u8 ABILITY_FLAG_DEFENSIVE       = 0x08U;
inline constexpr u8 ABILITY_FLAG_ON_DEATH        = 0x10U;
inline constexpr u8 ABILITY_FLAG_ON_INCOMING_HIT = 0x20U;
inline constexpr u8 ABILITY_FLAG_AIR             = 0x40U;
inline constexpr u8 ABILITY_FLAG_T3_UPGRADE      = 0x80U;

struct AbilityDef {
    AbilityId   id;
    u8          unit_type;
    u8          min_level;
    u8          cooldown_ticks;
    u8          duration_frames;
    u8          impact_frame;
    u8          range_min;
    u8          range_max;
    u8          flags;
    u8          vfx_kind;
    const char *name;
};

struct UnitAbilitySlots {
    AbilityId slots[3];
    u8        count;
};

inline constexpr AbilityDef kAbilityDefs[56] = {
    { AbilityId::None,              0xFFU,  0U,   0U, 0U, 0U,  0U,   0U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::None),           "" },
    { AbilityId::ShieldCharge,         0U,  2U,  28U, 4U, 2U, 14U,  48U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::ShieldBashArc),  "shield charge" },
    { AbilityId::WhirlwindCleave,      0U, 10U,  32U, 4U, 2U,  0U,  24U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::WhirlwindArc),   "whirlwind cleave" },
    { AbilityId::FrostNova,            1U,  2U,  30U, 4U, 2U,  0U,  24U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::FrostNova),      "frost nova" },
    { AbilityId::ArcaneBlink,          1U, 10U,  36U, 4U, 1U,  0U,  18U, ABILITY_FLAG_BLINK | ABILITY_FLAG_DEFENSIVE,                 static_cast<u8>(AbilityVfxKind::ChainFork),      "arcane blink" },
    { AbilityId::RadiantSmite,         2U,  2U,  28U, 4U, 2U,  0U,  64U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::RadiantSmite),   "radiant smite" },
    { AbilityId::SanctuaryWard,        2U, 10U,  40U, 4U, 2U,  0U,  48U, ABILITY_FLAG_AOE | ABILITY_FLAG_DEFENSIVE,                   static_cast<u8>(AbilityVfxKind::SanctuaryDome),  "sanctuary ward" },
    { AbilityId::NimbleEvade,          3U,  1U,  18U, 4U, 1U,  0U,   0U, ABILITY_FLAG_ON_INCOMING_HIT | ABILITY_FLAG_DEFENSIVE,       static_cast<u8>(AbilityVfxKind::SmokePuff),      "nimble evade" },
    { AbilityId::SmokeStepBackstab,    3U,  2U,  32U, 4U, 2U,  0U,  56U, ABILITY_FLAG_BLINK,                                        static_cast<u8>(AbilityVfxKind::SmokePuff),      "smoke-step backstab" },
    { AbilityId::VenomBlade,           3U, 10U,  26U, 4U, 2U,  0U,  14U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::None),           "venom blade" },
    { AbilityId::SplitVolley,          5U,  2U,  24U, 4U, 2U, 32U, 120U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::MultiArrows),    "split volley" },
    { AbilityId::PinningShot,          5U, 10U,  30U, 4U, 2U, 24U, 110U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::MultiArrows),    "pinning shot" },
    { AbilityId::AcrobaticVault,       8U,  2U,  26U, 4U, 2U,  0U,  22U, ABILITY_FLAG_BLINK | ABILITY_FLAG_DEFENSIVE,                 static_cast<u8>(AbilityVfxKind::MultiArrows),    "acrobatic vault" },
    { AbilityId::StarfallBarrage,      8U, 10U,  34U, 4U, 2U, 36U, 120U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::StarfallArrows), "starfall barrage" },
    { AbilityId::ShieldWallBrace,     10U,  2U,  30U, 4U, 1U,  0U,  16U, ABILITY_FLAG_DEFENSIVE,                                    static_cast<u8>(AbilityVfxKind::ShieldBashArc),  "shield-wall brace" },
    { AbilityId::HammerShockwave,     10U, 10U,  34U, 4U, 2U,  0U,  26U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::Shockwave),      "hammer shockwave" },
    { AbilityId::TumbleDodge,         11U,  1U,  18U, 4U, 1U,  0U,   0U, ABILITY_FLAG_ON_INCOMING_HIT | ABILITY_FLAG_DEFENSIVE,       static_cast<u8>(AbilityVfxKind::SmokePuff),      "tumble dodge" },
    { AbilityId::DazzlingStone,       11U,  2U,  26U, 4U, 2U, 28U, 100U, ABILITY_FLAG_T3_UPGRADE,                                   static_cast<u8>(AbilityVfxKind::RicochetArc),    "dazzling stone" },
    { AbilityId::ScamperLeap,         22U,  1U,  64U, 4U, 2U, 16U,  44U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::None),           "scamper leap" },
    { AbilityId::BerserkRush,          7U,  1U,  72U, 4U, 2U, 16U,  52U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::RageTrail),      "berserk rush" },
    { AbilityId::BoneReassemble,       6U,  1U,   0U, 4U, 3U,  0U,   0U, ABILITY_FLAG_ON_DEATH | ABILITY_FLAG_DEFENSIVE,              static_cast<u8>(AbilityVfxKind::None),           "bone reassemble" },
    { AbilityId::BullCharge,          38U,  1U,  84U, 4U, 2U, 20U,  64U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::Shockwave),      "bull charge" },
    { AbilityId::BoulderSlam,         35U,  1U,  84U, 4U, 2U,  0U,  26U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::Shockwave),      "boulder slam" },
    { AbilityId::BatSwarmBlink,       40U,  1U,  88U, 4U, 2U, 30U,  90U, ABILITY_FLAG_BLINK,                                        static_cast<u8>(AbilityVfxKind::SmokePuff),      "bat-swarm blink" },
    { AbilityId::WingGust,             4U,  1U,  88U, 4U, 2U,  0U,  60U, ABILITY_FLAG_AOE | ABILITY_FLAG_AIR,                         static_cast<u8>(AbilityVfxKind::WingGust),       "wing gust" },
    { AbilityId::SwoopInferno,         4U,  1U, 100U, 4U, 2U, 24U,  80U, ABILITY_FLAG_AOE | ABILITY_FLAG_AIR,                         static_cast<u8>(AbilityVfxKind::FireCone),       "swoop inferno" },
    { AbilityId::DarkRiftTeleport,    41U,  1U,  80U, 4U, 1U,  0U,  26U, ABILITY_FLAG_BLINK | ABILITY_FLAG_DEFENSIVE | ABILITY_FLAG_AOE, static_cast<u8>(AbilityVfxKind::DarkRift),    "dark rift teleport" },
    { AbilityId::VoidNova,            41U,  1U,  96U, 4U, 2U,  0U,  44U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::VoidNova),       "void nova" },
    /* Wave 2: 28..55 */
    { AbilityId::PikeImpale,           9U,  1U,  72U, 4U, 2U, 12U,  34U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::ShieldBashArc),  "pike impale" },
    { AbilityId::CaltropToss,         18U,  1U,  68U, 4U, 2U, 18U,  60U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::Shockwave),      "caltrop toss" },
    { AbilityId::PhalanxMarch,        21U,  1U,  76U, 4U, 2U, 12U,  36U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::ShieldBashArc),  "phalanx march" },
    { AbilityId::ShadowBolt,          26U,  1U,  76U, 4U, 2U, 28U, 110U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::ShadowLance),    "shadow bolt" },
    { AbilityId::UnholyBlight,        28U,  1U,  76U, 4U, 2U, 20U,  68U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::VoidNova),       "unholy blight" },
    { AbilityId::ShadowAmbush,        29U,  1U,  84U, 4U, 2U, 20U,  56U, ABILITY_FLAG_BLINK,                                        static_cast<u8>(AbilityVfxKind::SmokePuff),      "shadow ambush" },
    { AbilityId::TentacleLash,        12U,  1U,  76U, 4U, 2U,  0U,  26U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::AcidSplash),     "tentacle lash" },
    { AbilityId::AcidSpit,            13U,  1U,  72U, 4U, 2U, 18U,  64U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::AcidSplash),     "acid spit" },
    { AbilityId::SirenScreech,        14U,  1U,  80U, 4U, 2U,  0U,  56U, ABILITY_FLAG_AOE | ABILITY_FLAG_AIR,                         static_cast<u8>(AbilityVfxKind::SonicRing),      "siren screech" },
    { AbilityId::PackPounce,          15U,  1U,  72U, 4U, 2U, 18U,  56U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::RageTrail),      "pack pounce" },
    { AbilityId::SonicDive,           16U,  1U,  72U, 4U, 2U, 16U,  64U, ABILITY_FLAG_AIR | ABILITY_FLAG_DASH,                      static_cast<u8>(AbilityVfxKind::SonicRing),      "sonic dive" },
    { AbilityId::TongueSnatch,        20U,  1U,  76U, 4U, 2U, 18U,  54U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::TongueWhip),     "tongue snatch" },
    { AbilityId::VenomVolley,         23U,  1U,  76U, 4U, 2U, 26U, 110U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::MultiArrows),    "venom volley" },
    { AbilityId::StingerImpale,       24U,  1U,  76U, 4U, 2U,  0U,  24U, ABILITY_FLAG_NONE,                                         static_cast<u8>(AbilityVfxKind::AcidSplash),     "stinger impale" },
    { AbilityId::TalonDive,           33U,  1U,  80U, 4U, 2U, 20U,  72U, ABILITY_FLAG_AIR | ABILITY_FLAG_DASH,                      static_cast<u8>(AbilityVfxKind::WingGust),       "talon dive" },
    { AbilityId::FeatherFlurry,       39U,  1U,  84U, 4U, 2U, 16U,  52U, ABILITY_FLAG_AIR | ABILITY_FLAG_DASH,                      static_cast<u8>(AbilityVfxKind::SonicRing),      "feather flurry" },
    { AbilityId::SporeBurst,          17U,  1U,  72U, 4U, 2U,  0U,  34U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::AcidSplash),     "spore burst" },
    { AbilityId::ObsidianJuggernaut,  19U,  1U,  80U, 4U, 2U,  0U,  28U, ABILITY_FLAG_DEFENSIVE,                                    static_cast<u8>(AbilityVfxKind::Shockwave),      "obsidian juggernaut" },
    { AbilityId::RootSnare,           25U,  1U,  76U, 4U, 2U, 12U,  42U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::RootTendrils),   "root snare" },
    { AbilityId::SerpentVolley,       27U,  1U,  76U, 4U, 2U, 24U,  96U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::MultiArrows),    "serpent volley" },
    { AbilityId::SoulChill,           30U,  1U,  76U, 4U, 2U, 12U,  42U, ABILITY_FLAG_DASH,                                         static_cast<u8>(AbilityVfxKind::SoulChillSlash), "soul chill" },
    { AbilityId::StormBuffet,         31U,  1U,  88U, 4U, 2U,  0U,  60U, ABILITY_FLAG_AOE | ABILITY_FLAG_AIR,                         static_cast<u8>(AbilityVfxKind::WingGust),       "storm buffet" },
    { AbilityId::ThunderSwoop,        31U,  1U, 100U, 4U, 2U, 24U,  80U, ABILITY_FLAG_AOE | ABILITY_FLAG_AIR,                         static_cast<u8>(AbilityVfxKind::LightningCone),  "thunder swoop" },
    { AbilityId::BurrowAmbush,        32U,  1U,  88U, 4U, 2U, 20U,  76U, ABILITY_FLAG_BLINK,                                        static_cast<u8>(AbilityVfxKind::Shockwave),      "burrow ambush" },
    { AbilityId::QuakeHurl,           34U,  1U,  84U, 4U, 2U, 26U, 104U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::Shockwave),      "quake hurl" },
    { AbilityId::MagmaCleave,         36U,  1U,  84U, 4U, 2U,  0U,  32U, ABILITY_FLAG_AOE,                                          static_cast<u8>(AbilityVfxKind::FireCone),       "magma cleave" },
    { AbilityId::SolarDive,           37U,  1U,  96U, 4U, 2U, 20U,  80U, ABILITY_FLAG_AOE | ABILITY_FLAG_AIR,                         static_cast<u8>(AbilityVfxKind::SolarNova),      "solar dive" },
    { AbilityId::RebirthFlare,        37U,  1U,   0U, 4U, 2U,  0U,   0U, ABILITY_FLAG_ON_DEATH | ABILITY_FLAG_DEFENSIVE | ABILITY_FLAG_AOE, static_cast<u8>(AbilityVfxKind::SolarNova), "rebirth flare" }
};

inline constexpr UnitAbilitySlots kUnitAbilities[42] = {
    { { AbilityId::ShieldCharge,       AbilityId::WhirlwindCleave,   AbilityId::None       }, 2U }, /*  0: fighter */
    { { AbilityId::FrostNova,          AbilityId::ArcaneBlink,       AbilityId::None       }, 2U }, /*  1: mage */
    { { AbilityId::RadiantSmite,       AbilityId::SanctuaryWard,     AbilityId::None       }, 2U }, /*  2: cleric */
    { { AbilityId::NimbleEvade,        AbilityId::SmokeStepBackstab, AbilityId::VenomBlade }, 3U }, /*  3: thief */
    { { AbilityId::WingGust,           AbilityId::SwoopInferno,      AbilityId::None       }, 2U }, /*  4: red dragon */
    { { AbilityId::SplitVolley,        AbilityId::PinningShot,       AbilityId::None       }, 2U }, /*  5: archer */
    { { AbilityId::BoneReassemble,     AbilityId::None,              AbilityId::None       }, 1U }, /*  6: skeleton */
    { { AbilityId::BerserkRush,        AbilityId::None,              AbilityId::None       }, 1U }, /*  7: orc */
    { { AbilityId::AcrobaticVault,     AbilityId::StarfallBarrage,   AbilityId::None       }, 2U }, /*  8: elf */
    { { AbilityId::PikeImpale,         AbilityId::None,              AbilityId::None       }, 1U }, /*  9: evil fighter */
    { { AbilityId::ShieldWallBrace,    AbilityId::HammerShockwave,   AbilityId::None       }, 2U }, /* 10: dwarf */
    { { AbilityId::TumbleDodge,        AbilityId::DazzlingStone,     AbilityId::None       }, 2U }, /* 11: halfling */
    { { AbilityId::TentacleLash,       AbilityId::None,              AbilityId::None       }, 1U }, /* 12: carrion crawler */
    { { AbilityId::AcidSpit,           AbilityId::None,              AbilityId::None       }, 1U }, /* 13: giant ant */
    { { AbilityId::SirenScreech,       AbilityId::None,              AbilityId::None       }, 1U }, /* 14: harpy */
    { { AbilityId::PackPounce,         AbilityId::None,              AbilityId::None       }, 1U }, /* 15: dire wolf */
    { { AbilityId::SonicDive,          AbilityId::None,              AbilityId::None       }, 1U }, /* 16: giant bat */
    { { AbilityId::SporeBurst,         AbilityId::None,              AbilityId::None       }, 1U }, /* 17: blast spore */
    { { AbilityId::CaltropToss,        AbilityId::None,              AbilityId::None       }, 1U }, /* 18: kobold */
    { { AbilityId::ObsidianJuggernaut, AbilityId::None,              AbilityId::None       }, 1U }, /* 19: obsidian statue */
    { { AbilityId::TongueSnatch,       AbilityId::None,              AbilityId::None       }, 1U }, /* 20: giant toad */
    { { AbilityId::PhalanxMarch,       AbilityId::None,              AbilityId::None       }, 1U }, /* 21: hobgoblin */
    { { AbilityId::ScamperLeap,        AbilityId::None,              AbilityId::None       }, 1U }, /* 22: goblin */
    { { AbilityId::VenomVolley,        AbilityId::None,              AbilityId::None       }, 1U }, /* 23: manscorpion */
    { { AbilityId::StingerImpale,      AbilityId::None,              AbilityId::None       }, 1U }, /* 24: giant scorpion */
    { { AbilityId::RootSnare,          AbilityId::None,              AbilityId::None       }, 1U }, /* 25: wood golem */
    { { AbilityId::ShadowBolt,         AbilityId::None,              AbilityId::None       }, 1U }, /* 26: evil mage */
    { { AbilityId::SerpentVolley,      AbilityId::None,              AbilityId::None       }, 1U }, /* 27: medusa */
    { { AbilityId::UnholyBlight,       AbilityId::None,              AbilityId::None       }, 1U }, /* 28: evil cleric */
    { { AbilityId::ShadowAmbush,       AbilityId::None,              AbilityId::None       }, 1U }, /* 29: evil thief */
    { { AbilityId::SoulChill,          AbilityId::None,              AbilityId::None       }, 1U }, /* 30: wight */
    { { AbilityId::StormBuffet,        AbilityId::ThunderSwoop,      AbilityId::None       }, 2U }, /* 31: blue dragon */
    { { AbilityId::BurrowAmbush,       AbilityId::None,              AbilityId::None       }, 1U }, /* 32: purple worm */
    { { AbilityId::TalonDive,          AbilityId::None,              AbilityId::None       }, 1U }, /* 33: griffon */
    { { AbilityId::QuakeHurl,          AbilityId::None,              AbilityId::None       }, 1U }, /* 34: stone giant */
    { { AbilityId::BoulderSlam,        AbilityId::None,              AbilityId::None       }, 1U }, /* 35: troll */
    { { AbilityId::MagmaCleave,        AbilityId::None,              AbilityId::None       }, 1U }, /* 36: fire giant */
    { { AbilityId::SolarDive,          AbilityId::RebirthFlare,      AbilityId::None       }, 2U }, /* 37: lesser phoenix */
    { { AbilityId::BullCharge,         AbilityId::None,              AbilityId::None       }, 1U }, /* 38: minotaur */
    { { AbilityId::FeatherFlurry,      AbilityId::None,              AbilityId::None       }, 1U }, /* 39: cockatrice */
    { { AbilityId::BatSwarmBlink,      AbilityId::None,              AbilityId::None       }, 1U }, /* 40: vampire */
    { { AbilityId::DarkRiftTeleport,   AbilityId::VoidNova,          AbilityId::None       }, 2U }  /* 41: Mindark */
};

inline const AbilityDef *ability_def(AbilityId id) noexcept
{
    const u8 idx = static_cast<u8>(id);
    if (idx == 0U || idx >= static_cast<u8>(AbilityId::Count)) {
        return nullptr;
    }
    return &kAbilityDefs[idx];
}

} // namespace stronghold
