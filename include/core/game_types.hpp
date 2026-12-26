#pragma once

/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * Shared constants, strong enum class bitmasks, binary-format packed
 * structures, and runtime game types.
 */

#include <type_traits>

#include "types.hpp"

namespace stronghold {

/* Exception thrown by GameApp::fatal_error() for clean RAII stack unwinding */
struct GameExit {
    int err_code;
};

/* Minimal fatal-error callback interface implemented by GameApp */
class IFatalHandler {
public:
    virtual ~IFatalHandler() = default;
    [[noreturn]] virtual void fatal_error(int err) = 0;
};

/* Screen / UI geometry (VGA Mode 13h: 320x200x256) */
#define SCREEN_W            320
#define SCREEN_H            200
#define CURSOR_SIZE         17

/* Main isometric viewport bounds */
#define VIEW_X_MIN          12
#define VIEW_X_MAX          222
#define VIEW_Y_MIN          7
#define VIEW_Y_MAX          150

/* Minimap viewport bounds */
#define MINI_X_MIN          239
#define MINI_X_MAX          308
#define MINI_Y_MIN          7
#define MINI_Y_MAX          54

/* STRONG.DAT binary directory format constants */
#define DAT_DISK_RECORD_SIZE 21U
#define DAT_MAX_ENTRIES      0x0D93U /* 3,475 directory slots */

/* Packed proportional bitmap font (96 glyphs: ASCII 0x20..0x7F) */
typedef struct PACKED {
    u8  height;      /* +0x000 */
    u16 offsets[96]; /* +0x001..+0x0c0 */
    u8  widths[96];  /* +0x0c1..+0x120 */
    u8  pixels[1];   /* +0x121.. */
} FontData;
STATIC_ASSERT(offsetof(FontData, offsets) == 1 &&
              offsetof(FontData, widths) == 0xc1 &&
              offsetof(FontData, pixels) == 0x121,
              "FontData binary layout mismatch");

/* Animation specification record (139 unit entries + 9 FX entries in data_defs.cpp) */
typedef struct {
    u8  slot;        /* animation slot index in AnimTable (0..21) */
    u16 src_x1;      /* sprite sheet crop left X */
    i16 src_y1;      /* sprite sheet crop top Y */
    i16 src_x2;      /* sprite sheet crop right X */
    u16 src_y2;      /* sprite sheet crop bottom Y */
    u8  step_x;      /* per-frame horizontal sheet advance (px) */
    u8  step_y;      /* per-frame vertical sheet advance (px) */
    u16 anchor_x;    /* sprite hot-spot X offset */
    i16 anchor_y;    /* sprite hot-spot Y offset */
    i16 move_dx;     /* world subtile X step per frame */
    i16 move_dy;     /* world depth row Y step per frame */
    i16 proj_off_x;  /* projectile spawn X offset from anchor */
    i16 proj_off_y;  /* projectile spawn Y offset from anchor */
    i16 half_width;  /* entity horizontal collision half-width */
    u8  hit_frame;   /* frame index triggering melee/ranged hit (0xFF = none) */
    i8  loop_frame;  /* restart frame on completion (-1 = one-shot) */
    u8  num_frames;  /* total frames in sequence */
    u8  flags;       /* bitmask: 0x01=walk cycle, 0x02=projectile, 0x04=directional */
    u8  sfx_id;      /* sound effect ID played on hit/trigger (0xFF = none) */
} AnimSpec;

/* AnimSpec::flags bitmask */
#define ANIM_FLAG_WALK        0x01U
#define ANIM_FLAG_PROJECTILE  0x02U
#define ANIM_FLAG_DIRECTIONAL 0x04U

/* DIGPAK / MIDPAK sound resource header (13 = 0x0d bytes on disk in STRONG.DAT) */
typedef struct PACKED {
    u8  type;          /* +0x00: 3 = sound (.VOC / .XMI) */
    u32 reserved_ptr;  /* +0x01..+0x04: 16-bit DIGPAK payload ptr slot */
    u16 sndlen;        /* +0x05..+0x06: payload length in bytes */
    u32 reserved_flag; /* +0x07..+0x0a: 16-bit isplaying ptr slot */
    u16 frequency;     /* +0x0b..+0x0c: Hz sample rate (0 for XMI) */
} SoundHdr;
STATIC_ASSERT(sizeof(SoundHdr) == 13, "SoundHdr must be 13 bytes");

/* BldgDef::flags strong enum class bitmask */
enum class BldgFlag : u16 {
    None        = 0x0000U,
    Training    = 0x0001U, /* training hall / guild / shrine / mage school */
    Rock        = 0x0002U, /* natural rock formation (excavatable) */
    Stronghold  = 0x0004U, /* player keep/fortress/castle or monster lair */
    BridgeEW    = 0x0008U, /* east-west bridge */
    BridgeNS    = 0x0010U, /* north-south bridge */
    Tree        = 0x0020U, /* forest tree tile */
    Mine        = 0x0040U, /* iron, gold, or gem mine */
    Farm        = 0x0080U, /* plot, farm, or plantation */
    CureDisease = 0x0100U, /* shrine/church/temple that cures disease */
    Market      = 0x0200U, /* marketplace */
    Swamp       = 0x0400U, /* swamp tile (fillable) */
    GroundLayer = 0x0800U, /* flat ground overlay rendered in pass 0 */
    BuildOver   = 0x1000U  /* tile can be built over by AI placement */
};
ENABLE_BITMASK_OPS(BldgFlag);

/* Building / terrain tile definition (248 entries in data_defs.cpp) */
struct BldgDef {
    const char *name;        /* display name (lowercase) */
    const char *desc;        /* advisor/build-menu description format string */
    const char *action;      /* verb phrase used in status messages */
    u8    bldg_kind;         /* category (0=terrain, 1=player bldg, 2=outpost/keep, 3+=monster/special) */
    u8    width_tiles;       /* footprint width in map tiles (1..3) */
    u8    build_height;      /* construction scaffold height class */
    u8    demolish_height;   /* rubble/demolition height class */
    u8    wall_flags;        /* wall/road/plot orientation and placement flags */
    u8    class_mask;        /* bitmask of character classes allowed to construct */
    u8    build_time;        /* base construction work days */
    u16   flags;             /* building attribute bitmask (BldgFlag) */
    i16   income;            /* seasonal tax/production gold delta */
    u16   cost;              /* construction cost in gold pieces */
    u8    housing;           /* population housing capacity added */
    u8    food_or_trade;     /* seasonal food output or trade bonus */
    u8    craft_prod;        /* weapon/armor/mirror seasonal production points */
    u16   storage_cap;       /* granary or vault storage capacity added */
    u8    upgrade_delta;     /* building ID offset to next upgraded tier (0 = max) */
    u8    is_upgraded_tier;  /* non-zero if built by upgrading an earlier tier */
    i16   sight_radius;      /* fog-of-war reveal radius around tile */
    u8    durability;        /* max structural hit points / condition */
    u8    tier;              /* building tier (1..3) */
    i8    ambient_snd;       /* ambient sound ID (< 0 = inverted/conditional, 0 = none) */
    u8    group_id;          /* build-menu category group (0xFF = non-buildable) */
    u8    req_rank_or_level; /* minimum castle rank or lord level required */

    constexpr bool has_flag(BldgFlag f) const noexcept
    {
        return (flags & to_raw(f)) != 0U;
    }
};

/* Unit / monster definition (42 entries in data_defs.cpp) */
typedef struct {
    u8        side;               /* 0=player/humanoid, 1=enemy monster */
    u8        unit_id;            /* canonical unit type ID (0..41) */
    u8        anim_count;         /* number of AnimSpec entries in anims[] */
    i8        melee_min_x;        /* melee attack minimum X range */
    i8        melee_max_x;        /* melee attack maximum X range */
    i8        melee_max_y;        /* melee attack maximum depth row range */
    i8        ranged_min_x;       /* ranged/spell attack minimum X range */
    i8        ranged_max_x;       /* ranged/spell attack maximum X range */
    i8        ranged_max_y;       /* ranged/spell attack maximum depth row range */
    i8        breath_min_x;       /* special/breath attack minimum X range */
    i8        breath_max_x;       /* special/breath attack maximum X range */
    i8        breath_max_y;       /* special/breath attack maximum depth row range */
    const char     *name;             /* unit or monster display name */
    const AnimSpec *anims;            /* pointer into kAnimSpecs[] */
    i16       anim_lbm_base[3];   /* LBM file IDs for base animation sheets (-1 = none) */
    i16       anim_lbm_var[3];    /* LBM file IDs for variant/female sheets (-1 = none) */
    u8        dmg_dice_num;       /* attack damage dice count */
    u8        dmg_dice_sides;     /* attack damage die sides */
    u8        dmg_bonus;          /* flat attack damage bonus */
    u8        base_hp;            /* hit points per level/HD */
    u16       flags1;             /* primary ability/combat bitmask */
    u16       flags2;             /* secondary immunity/spell bitmask */
    u16       flags3;             /* tertiary special-trait bitmask */
    u8        undead_hd;          /* undead hit dice for Cleric turning (0 = living) */
    u8        base_level;         /* starting level / hit dice */
    u8        power_bonus;        /* THAC0 / combat power bonus */
    u8        alignment;          /* 0=Lawful, 1=Neutral, 2=Chaotic */
    i8        char_class;         /* 0..6 for player classes, -1 for monsters */
    i8        base_ac;            /* D&D base Armor Class (lower is better) */
    u16       xp_value;           /* XP awarded on defeat */
    u8        reserved_1e[3];     /* unused padding in static table */
    u8        stronghold_bldg_id; /* player stronghold building ID */
    u8        lair_bldg_base;     /* enemy lair building ID base */
    u8        reserved_23;        /* unused byte in static table */
    u8        attack_snd;         /* primary attack sound effect ID */
    i8        death_snd;          /* death sound effect ID (-1 = none) */
    i8        fly_y_offset;       /* vertical flight hover offset in pixels */
    u8        monster_tier;       /* threat tier for enemy wave spawning */
    i16       port_lbm_ids[6];    /* portrait LBM file IDs (-1 = unused) */
    const char *weapon;           /* weapon/attack description string */
    u8        spawn_chance;       /* relative monster spawn weight */
} UnitDef;

/* UnitDef::flags1 bitmask */
#define UDEF1_CLERIC            0x0001U /* cleric / evil cleric */
#define UDEF1_MAGE              0x0002U /* mage / elf / evil mage / Mindark */
#define UDEF1_HUMANOID          0x0004U /* humanoid (valid for charm/hold/gaze) */
#define UDEF1_NO_MELEE_WPN      0x0008U /* mage-type without melee weapon bonus */
#define UDEF1_DRAGON            0x0010U /* dragon */
#define UDEF1_UNDEAD            0x0020U /* undead (turnable, immune to normal healing) */
#define UDEF1_PARALYZE_TOUCH    0x0040U /* melee hit inflicts paralysis (carrion crawler) */
#define UDEF1_WILD_MONSTER      0x0080U /* wild monster (no housing cap / road bias) */
#define UDEF1_NO_FOOD_NEED      0x0100U /* skips food consumption / starvation */
#define UDEF1_MULTI_STRIKE      0x0200U /* multi-attack monster */
#define UDEF1_SPELLCASTER       0x0400U /* capable of casting combat spells */
#define UDEF1_CHARM_CASTER      0x0800U /* innate charm caster (harpy, vampire) */
#define UDEF1_PREFER_BOW        0x1000U /* 50% chance to prefer bow over spell (elf/archer) */
#define UDEF1_METAL_WEAPONS     0x2000U /* weapons susceptible to rust degradation */
#define UDEF1_HOWL              0x4000U /* dire wolf howl animation/SFX */
#define UDEF1_METAL_CLASH       0x8000U /* armed melee unit (metal weapon clash SFX) */

/* UnitDef::flags2 bitmask */
#define UDEF2_RANGED_ATTACK     0x0001U /* ranged missile attack (atk_mode 2) */
#define UDEF2_POISON            0x0002U /* melee poison kill (scorpions) */
#define UDEF2_DISEASE           0x0004U /* blast spore disease infection */
#define UDEF2_REQ_MAGIC_WPN     0x0008U /* immune to non-magical (+0) weapons */
#define UDEF2_MISSILE_IMMUNE    0x0010U /* immune to missile attacks & magic missile */
#define UDEF2_RANGED_NO_WPN_BON 0x0020U /* excluded from off-screen best_wpn check */
#define UDEF2_SWALLOW_SMALL     0x0040U /* swallow attack on small humanoids (giant toad) */
#define UDEF2_SMALL_SIZE        0x0080U /* small humanoid vulnerable to swallow */
#define UDEF2_PETRIFY_GAZE      0x0100U /* petrifying gaze attack (medusa) */
#define UDEF2_FIRE_BREATH       0x0200U /* fire breath & half damage from fire (red dragon) */
#define UDEF2_DRAIN_1_LVL       0x0400U /* single level energy drain (wight) */
#define UDEF2_DRAIN_2_LVL       0x0800U /* double level energy drain (vampire) */
#define UDEF2_MALE_ONLY         0x1000U /* never spawns with female sprite variant */
#define UDEF2_FEMALE_ONLY       0x2000U /* always spawns with female sprite variant */
#define UDEF2_FLYING            0x4000U /* flying unit */
#define UDEF2_SPAWN_UNDEAD      0x8000U /* spawns undead minions alongside stronghold */

/* UnitDef::flags3 bitmask */
#define UDEF3_LIGHTNING_BREATH  0x0001U /* lightning breath & half lightning damage (blue dragon) */
#define UDEF3_BURROWER          0x0002U /* custom stun anim, immune to web/petrify (purple worm) */
#define UDEF3_HOLD_ATTACK_ANIM  0x0004U /* keeps attack anim until last frame */
#define UDEF3_STR_DMG_BONUS     0x0008U /* adds lord STR modifier to damage / humanoid theme */
#define UDEF3_KITE_RANGED       0x0010U /* retreats to keep ranged distance in battle */
#define UDEF3_FIRE_IMMUNE       0x0020U /* completely immune to fire (fire giant, phoenix) */
#define UDEF3_REQ_PLUS2_WPN     0x0040U /* immune to weapons < +2 (lesser phoenix) */
#define UDEF3_MIND_IMMUNE       0x0080U /* immune to charm/hold/sleep spells */
#define UDEF3_PETRIFY_TOUCH     0x0100U /* melee hit petrifies (cockatrice) */
#define UDEF3_REGENERATE        0x0200U /* regenerates 3 HP in battle (troll, vampire) */
#define UDEF3_RARE_RANGED       0x0400U /* 1-in-20 throttle on ranged/breath attacks */
#define UDEF3_BOSS_MINDARK      0x0800U /* unique boss Mindark stronghold/spawn behavior */
#define UDEF3_SPAWN_MINIONS     0x1000U /* spawns extra escort monsters on wave spawn */
#define UDEF3_STRONG_WEB_BREAK  0x2000U /* faster escape from web spells */
#define UDEF3_SHORT_SWORD_LABEL 0x4000U /* displays "short sword" on fighter unit card */
#define UDEF3_CONSTRUCT         0x8000U /* construct (immune to death/petrify spells) */

/* Pure AnimSpec lookup over immutable UnitDef::anims (zero AssetStore dependency) */
inline const AnimSpec *unit_anim_spec(const UnitDef *def, u8 slot) noexcept
{
    if (def == nullptr || def->anims == nullptr) {
        return nullptr;
    }
    for (u8 i = 0U; i < def->anim_count; i++) {
        if (def->anims[i].num_frames == 0U) {
            break;
        }
        if (def->anims[i].slot == slot) {
            return &def->anims[i];
        }
    }
    return nullptr;
}

/* Unit::status_flags strong enum class bitmask */
enum class UnitStatus : u16 {
    None     = 0x0000U,
    Diseased = 0x0001U,
    Mirror   = 0x0002U
};
ENABLE_BITMASK_OPS(UnitStatus);

/* Unit::trait_flags strong enum class bitmask */
enum class UnitTrait : u16 {
    None   = 0x0000U,
    Female = 0x0001U
};
ENABLE_BITMASK_OPS(UnitTrait);

/* Unit::order_flags strong enum class bitmask */
enum class UnitOrder : u8 {
    None     = 0x00U,
    Ready    = 0x01U,
    Home     = 0x02U,
    Rally    = 0x04U,
    RaidBusy = 0x08U
};
ENABLE_BITMASK_OPS(UnitOrder);

/* Runtime unit record (55 = 0x37 bytes on disk in SAVE.000) */
struct PACKED Unit {
    i16 x;               /* +0x00: current map tile X */
    i16 y;               /* +0x02: current map tile Y */
    i16 home_x;          /* +0x04: home stronghold / lair tile X */
    i16 home_y;          /* +0x06: home stronghold / lair tile Y */
    i16 dest_x;          /* +0x08: movement destination tile X */
    i16 dest_y;          /* +0x0A: movement destination tile Y */
    u8  move_dir;        /* +0x0C: last movement step direction (0..7) */
    u8  unit_type;       /* +0x0D: index into kUnitDefs[42] */
    u8  count;           /* +0x0E: number of troops/creatures in squad */
    u8  level;           /* +0x0F: current unit experience level */
    u32 xp;              /* +0x10: accumulated experience points */
    u16 status_flags;    /* +0x14: UnitStatus bitmask */
    u16 trait_flags;     /* +0x16: UnitTrait bitmask */
    u8  in_combat;       /* +0x18: non-zero when engaged in battle */
    u8  battle_done;     /* +0x19: battle resolution flag for current tick */
    u8  region_idx;      /* +0x1A: owning region index in WorldState::regions[] */
    u8  path_steps[20];  /* +0x1B..+0x2E: cached A* step directions */
    u8  path_idx;        /* +0x2F: current index within path_steps[] */
    u8  path_len;        /* +0x30: total valid steps in path_steps[] */
    u8  cur_hp;          /* +0x31: current hit points */
    u8  max_hp;          /* +0x32: maximum hit points */
    u8  order_flags;     /* +0x33: UnitOrder bitmask */
    u16 path_fail_day;   /* +0x34: WorldState::game_day of last pathfinding failure */
    u8  equip_packed;    /* +0x36: packed weapon_tier + 6 * armor_tier */

    /* Zero-overhead by-value helpers (never bind/return references to packed fields) */
    bool has_order(UnitOrder f) const noexcept { return (order_flags & to_raw(f)) != 0U; }
    void set_order(UnitOrder f) noexcept { order_flags = static_cast<u8>(order_flags | to_raw(f)); }
    void clear_order(UnitOrder f) noexcept { order_flags = static_cast<u8>(order_flags & static_cast<u8>(~to_raw(f))); }

    bool has_status(UnitStatus f) const noexcept { return (status_flags & to_raw(f)) != 0U; }
    void set_status(UnitStatus f) noexcept { status_flags = static_cast<u16>(status_flags | to_raw(f)); }
    void clear_status(UnitStatus f) noexcept { status_flags = static_cast<u16>(status_flags & static_cast<u16>(~to_raw(f))); }

    bool has_trait(UnitTrait f) const noexcept { return (trait_flags & to_raw(f)) != 0U; }
    void set_trait(UnitTrait f) noexcept { trait_flags = static_cast<u16>(trait_flags | to_raw(f)); }
    void clear_trait(UnitTrait f) noexcept { trait_flags = static_cast<u16>(trait_flags & static_cast<u16>(~to_raw(f))); }

    bool is_ready() const noexcept { return has_order(UnitOrder::Ready); }
    bool is_home() const noexcept { return has_order(UnitOrder::Home); }
    bool is_rallied() const noexcept { return has_order(UnitOrder::Rally); }
    bool is_raid_busy() const noexcept { return has_order(UnitOrder::RaidBusy); }
    bool is_diseased() const noexcept { return has_status(UnitStatus::Diseased); }
    bool has_mirror() const noexcept { return has_status(UnitStatus::Mirror); }
    bool is_female() const noexcept { return has_trait(UnitTrait::Female); }

    i8 weapon_bonus() const noexcept
    {
        i8 v = static_cast<i8>(equip_packed % 6U);
        if (v > 3) {
            v = static_cast<i8>(v - 6);
        }
        return v;
    }

    i8 armor_bonus() const noexcept
    {
        i8 v = static_cast<i8>((equip_packed / 6U) % 6U);
        if (v > 4) {
            v = static_cast<i8>(v - 6);
        }
        return v;
    }

    void clear_path() noexcept
    {
        path_idx = 0U;
        path_len = 0U;
    }
};
STATIC_ASSERT(sizeof(Unit) == 55, "Unit must be 55 bytes");
static_assert(std::is_trivially_copyable_v<Unit>, "Unit must stay trivially copyable");

/* Region::sheet_flags strong enum class bitmask */
enum class SheetFlag : u8 {
    None   = 0x00U,
    Class  = 0x01U,
    Name   = 0x02U,
    Align  = 0x04U,
    Xp     = 0x08U,
    Hp     = 0x10U,
    Stats  = 0x20U,
    Active = 0x40U
};
ENABLE_BITMASK_OPS(SheetFlag);

/* Region::flags strong enum class bitmask */
enum class RegionFlag : u8 {
    None        = 0x00U,
    AtWar       = 0x01U,
    AutoBuild   = 0x02U,
    AutoExpand  = 0x04U,
    Observatory = 0x08U,
    StartLv5    = 0x10U
};
ENABLE_BITMASK_OPS(RegionFlag);

/* Runtime region / lord record (174 = 0xAE bytes on disk in SAVE.000) */
struct PACKED Region {
    char name[40];          /* +0x00: lord or monster lair name */
    u8   sheet_flags;       /* +0x28: SheetFlag bitmask */
    u8   abilities[6];      /* +0x29: D&D ability scores (STR, INT, WIS, DEX, CON, CHA) */
    i8   char_class;        /* +0x2F: class index (0..6) or -1 for monster region */
    u8   level;             /* +0x30: lord experience level */
    u8   cur_hp;            /* +0x31: lord current hit points */
    u8   max_hp;            /* +0x32: lord maximum hit points */
    u8   alignment;         /* +0x33: 0=Lawful, 1=Neutral, 2=Chaotic */
    u8   gender;            /* +0x34: 0=male, 1=female */
    u32  xp;                /* +0x35: lord experience points */
    i16  castle_x;          /* +0x39: stronghold / lair tile X */
    i16  castle_y;          /* +0x3B: stronghold / lair tile Y */
    u8   is_active;         /* +0x3D: non-zero if region exists on map */
    u8   unit_type;         /* +0x3E: primary unit type index in kUnitDefs[] */
    u8   side;              /* +0x3F: 0=player, 1=enemy */
    u8   ai_enabled;        /* +0x40: non-zero when AI manages region */
    u16  near_own_units;    /* +0x41: friendly units counted near castle */
    u16  near_enemies;      /* +0x43: hostile units counted near castle */
    u16  total_units;       /* +0x45: total units owned by this region */
    u16  home_units;        /* +0x47: units currently stationed at home */
    u8   target_region;     /* +0x49: AI target region index (0xFF = none) */
    u8   ai_state;          /* +0x4A: AI strategic posture state */
    i16  target_unit;       /* +0x4B: AI target unit index (-1 = none) */
    u16  population;        /* +0x4D: region civilian population */
    u16  food_prod;         /* +0x4F: seasonal food production */
    u8   self_idx;          /* +0x51: this region's index in WorldState::regions[] */
    u8   train_speed;       /* +0x52: unit training speed bonus */
    u8   max_train_lvl;     /* +0x53: maximum trainable unit level */
    i16  income;            /* +0x54: net seasonal gold income */
    i32  gold;              /* +0x56: region treasury gold */
    u8   place_mode;        /* +0x5A: stronghold placement state */
    u16  housing;           /* +0x5B: total housing capacity */
    u8   flags;             /* +0x5D: RegionFlag bitmask */
    i16  war_timer;         /* +0x5E: cooldown / hostility timer */
    i32  food_stored;       /* +0x60: stored grain/food reserves */
    u16  weap_prod[3];      /* +0x64: seasonal weapon production by tier */
    i16  weap_avail[3];     /* +0x6A: stockpiled weapons by tier */
    u16  arm_prod[3];       /* +0x70: seasonal armor production by tier */
    i16  arm_avail[4];      /* +0x76: stockpiled armor by tier */
    u32  granary_cap;       /* +0x7E: maximum food storage capacity */
    u16  unused_82;         /* +0x82: reserved save-format field */
    u8   morale;            /* +0x84: citizen morale (0..100) */
    u8   ai_build_grp;      /* +0x85: AI current construction focus group */
    u8   castle_rank;       /* +0x86: lord title rank (0..9, indexes kCastleTitles) */
    u16  fund_share;        /* +0x87: share contributed to WorldState::common_fund */
    u8   party_idx;         /* +0x89: player party slot index (0..4) */
    u32  vault_cap;         /* +0x8A: maximum treasury gold capacity */
    i16  recruit_avail[3];  /* +0x8E: available recruits by tier */
    u16  recruit_cap[3];    /* +0x94: recruit pool cap by tier */
    u8   build_tier_cap[3]; /* +0x9A: unlocked building tier caps */
    u8   pad_9d[3];         /* +0x9D: reserved save-format padding */
    i16  max_trade;         /* +0xA0: seasonal trade capacity */
    i16  last_trade;        /* +0xA2: gold earned from last trade */
    u8   unit_size_cap;     /* +0xA4: maximum troops per unit squad */
    u8   mason_count;       /* +0xA5: active masons / repair workers */
    u8   mirror_prod;       /* +0xA6: seasonal mirrored-shield production */
    u8   mirror_avail;      /* +0xA7: stockpiled mirrored shields */
    u8   border_bldgs;      /* +0xA8: border fortifications count */
    u8   masterwork_pct;    /* +0xA9: masterwork equipment bonus chance (%) */
    u8   thief_tiers[3];    /* +0xAA: thief guild tier counts */
    u8   thief_count;       /* +0xAD: total thief guild buildings */

    /* Zero-overhead by-value helpers */
    bool is_player() const noexcept { return side == 0U; }
    bool is_enemy() const noexcept { return side != 0U; }
    bool is_standing() const noexcept { return is_active != 0U; }
    bool has_flag(RegionFlag f) const noexcept { return (flags & to_raw(f)) != 0U; }
    void set_flag(RegionFlag f) noexcept { flags = static_cast<u8>(flags | to_raw(f)); }
    void clear_flag(RegionFlag f) noexcept { flags = static_cast<u8>(flags & static_cast<u8>(~to_raw(f))); }
    bool has_sheet(SheetFlag f) const noexcept { return (sheet_flags & to_raw(f)) != 0U; }
    void set_sheet(SheetFlag f) noexcept { sheet_flags = static_cast<u8>(sheet_flags | to_raw(f)); }
    void clear_sheet(SheetFlag f) noexcept { sheet_flags = static_cast<u8>(sheet_flags & static_cast<u8>(~to_raw(f))); }
};
STATIC_ASSERT(sizeof(Region) == 174, "Region must be 174 bytes");
static_assert(std::is_trivially_copyable_v<Region>, "Region must stay trivially copyable");

/* TileDef::active_flags bitmask */
#define TILE_ACT_STAFFED       0x01U
#define TILE_ACT_VISITED       0x02U
#define TILE_ACT_BRIDGE_CENTER 0x04U /* bridge cleared water on center tile */
#define TILE_ACT_BRIDGE_SIDE_A 0x08U /* bridge cleared water on west/north tile */
#define TILE_ACT_BRIDGE_SIDE_B 0x10U /* bridge cleared water on east/south tile */

/* Runtime tile building / terrain instance (9 bytes on disk in SAVE.000) */
struct PACKED TileDef {
    u8  bldg_id;      /* +0x00: building/terrain ID in kBldgDefs[248] */
    u8  condition;    /* +0x01: remaining structural durability */
    u8  region_idx;   /* +0x02: owning region index (0xFF = neutral) */
    u8  active_flags; /* +0x03: tile status/visibility/activity bitmask */
    i16 x;            /* +0x04: map tile X coordinate */
    i16 y;            /* +0x06: map tile Y coordinate */
    u8  mine_timer;   /* +0x08: mine depletion or special tile timer */

    /* Zero-overhead by-value helpers */
    bool is_static_terrain() const noexcept { return condition == 0xFFU && region_idx == 0xFFU; }
    bool is_empty() const noexcept { return bldg_id == 0U; }
    bool is_ruined() const noexcept { return condition == 0U; }
    bool is_repairable() const noexcept { return bldg_id != 0U && region_idx != 0xFFU && condition < 8U; }
};
STATIC_ASSERT(sizeof(TileDef) == 9, "TileDef must be 9 bytes");
static_assert(std::is_trivially_copyable_v<TileDef>, "TileDef must stay trivially copyable");

/* Current 19-byte tile-order record (must remain packed/contiguous for SAVE.000) */
struct PACKED TileOrderRec {
    i16 x;            /* +0x00: target map tile X */
    i16 y;            /* +0x02: target map tile Y */
    i8  stance_x[5];  /* +0x04: per-party tactical stance X slider (0..56) */
    i8  stance_y[5];  /* +0x09: per-party tactical stance Y slider (0..28) */
    u8  priority[5];  /* +0x0E: per-party tile priority level (0..4) */
};
STATIC_ASSERT(sizeof(TileOrderRec) == 19, "TileOrderRec must be 19 bytes");
static_assert(std::is_trivially_copyable_v<TileOrderRec>, "TileOrderRec must stay trivially copyable");

/* DisplayEntity::status_flags strong enum class bitmask */
enum class EntStatus : u16 {
    None          = 0x0000U,
    TurnTried     = 0x0001U, /* cleric already attempted turn undead */
    TurnPending   = 0x0002U, /* cleric turn undead action pending */
    Turned        = 0x0004U,
    Healing       = 0x0008U,
    HealLock      = 0x0010U,
    Charmed       = 0x0020U,
    Held          = 0x0040U,
    Asleep        = 0x0080U,
    Webbed        = 0x0100U,
    Paralyzed     = 0x0200U,
    CharmImmune   = 0x0400U,
    Stoned        = 0x0800U,
    Incapacitated = Turned | Charmed | Held | Asleep | Paralyzed | Stoned,
    Immobilized   = Held | Asleep | Webbed | Paralyzed | Stoned,
    MindAffected  = Charmed | Held | Asleep | Webbed | Paralyzed
};
ENABLE_BITMASK_OPS(EntStatus);

/* Renderable entity / building entry in BattleScene::entities[24] (runtime-only, flat pointers) */
struct DisplayEntity {
    i16            x;            /* world subtile X */
    i16            y;            /* world depth row Y */
    i8             dx;           /* horizontal velocity step */
    i8             dy;           /* vertical velocity step */
    u16            frame_num;    /* current animation frame step */
    i16            proj_x;       /* active projectile screen X */
    u8             proj_y;       /* active projectile screen Y */
    u8             proj_facing;  /* active projectile horizontal flip */
    u8             target_idx;   /* target entity index (0xFF = none) */
    u8             atk_mode;     /* 0=melee, 1=spell, 2/4=ranged, 3=gaze, 5=beam, 6=special */
    u8             proj_frame;   /* projectile frame index (0xFF = inactive, 0xF5 = beam) */
    u8             facing;       /* 0=right, 1=left */
    u8             action_state; /* current combat/action mode */
    u8             is_flying;    /* 0=ground grid, 1=air grid */
    u8             frame_idx;    /* active animation slot (0..21) */
    u8             anim_variant; /* 0..2 = anim_base[0..2], 3..5 = anim_var[0..2] */
    Unit          *unit;         /* backing unit record in WorldState::units */
    i16            unit_idx;     /* backing unit index in WorldState::units */
    const UnitDef *unit_def;     /* immutable static unit/monster definition */
    u8             cur_hp;       /* current HP */
    u8             max_hp;       /* maximum HP */
    u8             action_timer; /* hurt/stun/death/fx countdown */
    u8             state;        /* 0=active, 1=stunned/hit, 2=dying */
    u8             flee_state;   /* 0=normal, 1=fleeing, 2=removed */
    i16            screen_x;     /* cached screen anchor X */
    i16            screen_y;     /* cached screen anchor Y */
    u8             flee_mode;    /* disengage/flee sub-mode */
    u16            status_flags; /* EntStatus bitmask */
    u8             sync_mark;    /* in-view entity sync marker */
    u8             spell_id;     /* 1-based active spell ID (0 = none) */
    u8             side;         /* 0=player/defender, 1=enemy/attacker */
    u8             fx_id;        /* active status/spell FX anim slot */
    u8             fx_frame;     /* active FX animation frame */
    u8             beam_flip;    /* beam rendering flip flag */
    u8             fx_flip;      /* status FX flip flag */
    u8             hit_flash;    /* visual-only hit flash countdown (0..3) */
    u8             clash_spark;  /* visual-only melee clash spark countdown (0..2) */
    i16            clash_x;      /* visual-only melee clash midpoint screen X */
    i16            clash_y;      /* visual-only melee clash midpoint screen Y */
    u8             fx_spell_id;  /* visual-only hitting spell_id for fx_id==11 color */
    u8             heal_glow;    /* visual-only SOTA heal aura countdown (0..4) */
    u8             ability_id;        /* active AbilityId (0 = none, 1..55) */
    u8             ability_frame;     /* 0..3 animation frame inside 4-frame strip */
    u8             ability_subtick;   /* 0..1 tick counter per ability frame */
    u8             ability_cd[3];     /* per-slot cooldown ticks remaining */
    u8             buff_flags;        /* BuffFlag bitmask */
    u8             brace_timer;       /* Braced ticks remaining */
    u8             sanctuary_timer;   /* Sanctuary ticks remaining */
    u8             chill_timer;       /* Chilled ticks remaining */
    u8             root_timer;        /* Rooted ticks remaining */
    u8             poison_ticks;      /* remaining Poisoned damage ticks */
    u8             poison_subtick;    /* ticks until next Poisoned pulse */
    u8             ability_vfx;       /* active AbilityVfxKind (0 = none) */
    u8             ability_vfx_timer; /* ability VFX countdown ticks */
    u8             ability_vfx_count; /* active multi-target VFX endpoints (0..3) */
    i16            ability_vfx_x[3];  /* target screen X coordinates for VFX */
    i16            ability_vfx_y[3];  /* target screen Y coordinates for VFX */
    u16            vfx_uid;           /* runtime monotonic entity ID (0 = unassigned) */
    u8             morale_flags;      /* bit 0: first-casualty checked, bit 1: half-str/low-HP checked */
    u8             start_count;       /* snapshot of unit->count on battle entry */
    u8             combat_cue;        /* adnd::CombatCue (0=None, 1=Miss, 2=Block, 3=Crit, 4=MoraleBreak) */
    u8             combat_cue_timer;  /* countdown ticks (0..4) for visual combat cue */

    const AnimSpec *anim_spec() const noexcept
    {
        return unit_anim_spec(unit_def, frame_idx);
    }

    bool is_alive() const noexcept { return state != 2U && flee_state != 2U; }
    bool is_player_side() const noexcept { return side == 0U; }
    bool has_status(EntStatus f) const noexcept { return (status_flags & to_raw(f)) != 0U; }
    void set_status(EntStatus f) noexcept { status_flags = static_cast<u16>(status_flags | to_raw(f)); }
    void clear_status(EntStatus f) noexcept { status_flags = static_cast<u16>(status_flags & static_cast<u16>(~to_raw(f))); }
};
static_assert(std::is_trivially_copyable_v<DisplayEntity>, "DisplayEntity must stay trivially copyable");

/* Spell definition (15 entries in data_rules.cpp) */
typedef struct {
    const char *name;         /* spell display name */
    const char *prep;         /* preposition used in combat log messages */
    u8    caster_type;        /* required caster unit/class type */
    u8    spell_level;        /* minimum caster level required */
    u8    cast_sfx;           /* sound effect ID played on cast */
    u8    fx_anim;            /* visual FX animation slot in kFxAnims[] */
    u8    ground_only;        /* non-zero if target must be grounded */
    u8    cast_chance;        /* base percentage chance to cast */
    u8    max_target_lvl;     /* maximum target level affected (0 = unlimited) */
    u16   forbid_ent_status;  /* target entity status flags that block casting */
    u16   req_ent_status;     /* target entity status flags required to cast */
    u8    forbid_unit_status; /* target unit status flags that block casting */
    u8    req_unit_status;    /* target unit status flags required to cast */
    u16   forbid_flags1;      /* forbidden UnitDef::flags1 bits on target */
    u16   req_flags1;         /* required UnitDef::flags1 bits on target */
    u16   forbid_flags2;      /* forbidden UnitDef::flags2 bits on target */
    u16   req_flags2;         /* required UnitDef::flags2 bits on target */
    u16   forbid_flags3;      /* forbidden UnitDef::flags3 bits on target */
    u16   req_flags3;         /* required UnitDef::flags3 bits on target */
} SpellDef;

/* BuildQueueEntry::flags strong enum class bitmask */
enum class BuildQueueFlag : u8 {
    None    = 0x00U,
    Started = 0x01U,
    Replace = 0x02U,
    Tier1   = 0x04U,
    Tier2   = 0x08U,
    Tier3   = 0x10U
};
ENABLE_BITMASK_OPS(BuildQueueFlag);

/* Construction / timed map-effect queue entry (18 = 0x12 bytes on disk in SAVE.000, 50 entries) */
struct PACKED BuildQueueEntry {
    u16 timer;         /* +0x00: animation/progress tick counter */
    i16 x;             /* +0x02: map tile X coordinate */
    i16 y;             /* +0x04: map tile Y coordinate */
    u8  max_frames;    /* +0x06: total animation frames for current stage */
    u8  width_tiles;   /* +0x07: footprint width in tiles */
    u8  bldg_id;       /* +0x08: target building ID in kBldgDefs[] */
    u8  region_idx;    /* +0x09: owning region index */
    u8  pad_0a;        /* +0x0A: reserved save-format byte */
    u8  work_rem;      /* +0x0B: remaining construction work days */
    u8  work_total;    /* +0x0C: total construction work days */
    u8  flags;         /* +0x0D: BuildQueueFlag bitmask */
    u8  state;         /* +0x0E: entry state (0=empty, >0=active build/effect stage) */
    u16 last_work_day; /* +0x0F..+0x10: WorldState::game_day of last progress update */
    u8  frame;         /* +0x11: current construction animation frame */

    /* Zero-overhead by-value helpers */
    bool has_flag(BuildQueueFlag f) const noexcept { return (flags & to_raw(f)) != 0U; }
    void set_flag(BuildQueueFlag f) noexcept { flags = static_cast<u8>(flags | to_raw(f)); }
    void clear_flag(BuildQueueFlag f) noexcept { flags = static_cast<u8>(flags & static_cast<u8>(~to_raw(f))); }
    bool is_started() const noexcept { return has_flag(BuildQueueFlag::Started); }
    bool is_replace() const noexcept { return has_flag(BuildQueueFlag::Replace); }
    u8   tier_slot() const noexcept
    {
        if (has_flag(BuildQueueFlag::Tier3)) return 3U;
        if (has_flag(BuildQueueFlag::Tier2)) return 2U;
        if (has_flag(BuildQueueFlag::Tier1)) return 1U;
        return 0U;
    }
};
STATIC_ASSERT(sizeof(BuildQueueEntry) == 18, "BuildQueueEntry must be 18 bytes");
static_assert(std::is_trivially_copyable_v<BuildQueueEntry>, "BuildQueueEntry must stay trivially copyable");

} // namespace stronghold
