#pragma once

/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * Shared constants, binary-format packed structures, and runtime game types.
 */

#include <type_traits>

#include "types.hpp"
#include "plat_video.hpp"

namespace stronghold {

/* Exception thrown by fatal_error() for clean RAII stack unwinding (Task 5) */
struct GameExit {
    int err_code;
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

/* Loaded LBM image handle returned by lbm_loader.c */
typedef struct {
    u8    palette[768]; /* 256 * 3 */
    u8   *pixels;
    void *alloc;
} LbmImage;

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

/* In-RAM STRONG.DAT resource directory entry (parsed from 21-byte disk records) */
typedef struct DatEntry {
    u8    flag;   /* 0 = DatEntry handle in g_dat_entries, != 0 = raw resource ptr */
    u32   offset; /* byte offset in STRONG.DAT */
    u32   size;   /* payload size in bytes */
    void *data;   /* cached/in-image RAM payload pointer */
} DatEntry;

/* Animation specification record (139 unit entries + 9 FX entries in data_defs.c) */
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

/* Animation lookup table (22 spec ptrs + 22 frame ptrs) */
typedef struct {
    const AnimSpec *specs[22];  /* animation specifications indexed by slot */
    DatEntry       *frames[22]; /* packed frame sprite lists indexed by slot */
} AnimTable;

/* DIGPAK / MIDPAK sound resource header (13 = 0x0d bytes on disk in STRONG.DAT) */
typedef struct PACKED {
    u8  type;          /* +0x00: 3 = sound (.VOC / .XMI) */
    u32 reserved_ptr;  /* +0x01..+0x04: 16-bit DIGPAK payload ptr slot */
    u16 sndlen;        /* +0x05..+0x06: payload length in bytes */
    u32 reserved_flag; /* +0x07..+0x0a: 16-bit isplaying ptr slot */
    u16 frequency;     /* +0x0b..+0x0c: Hz sample rate (0 for XMI) */
} SoundHdr;
STATIC_ASSERT(sizeof(SoundHdr) == 13, "SoundHdr must be 13 bytes");

/* Building / terrain tile definition (248 entries in data_defs.cpp) */
typedef struct {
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
    u16   flags;             /* building attribute bitmask (farm, vault, tower, etc.) */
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
} BldgDef;

/* BldgDef::flags bitmask */
#define BLDG_FLAG_TRAINING     0x0001U /* training hall / guild / shrine / mage school */
#define BLDG_FLAG_ROCK         0x0002U /* natural rock formation (excavatable) */
#define BLDG_FLAG_STRONGHOLD   0x0004U /* player keep/fortress/castle or monster lair */
#define BLDG_FLAG_BRIDGE_EW    0x0008U /* east-west bridge */
#define BLDG_FLAG_BRIDGE_NS    0x0010U /* north-south bridge */
#define BLDG_FLAG_TREE         0x0020U /* forest tree tile */
#define BLDG_FLAG_MINE         0x0040U /* iron, gold, or gem mine */
#define BLDG_FLAG_FARM         0x0080U /* plot, farm, or plantation */
#define BLDG_FLAG_CURE_DISEASE 0x0100U /* shrine/church/temple that cures disease */
#define BLDG_FLAG_MARKET       0x0200U /* marketplace */
#define BLDG_FLAG_SWAMP        0x0400U /* swamp tile (fillable) */
#define BLDG_FLAG_GROUND_LAYER 0x0800U /* flat ground overlay rendered in pass 0 */
#define BLDG_FLAG_BUILD_OVER   0x1000U /* tile can be built over by AI placement */

/* Unit / monster definition (42 entries in data_defs.c) */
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

/* Runtime pointer arrays separated from g_unit_defs[42] for 32/64-bit portability */
typedef struct {
    AnimTable *anim_base[3]; /* base animation tables (up to 3 variants) */
    AnimTable *anim_var[5];  /* alternate/female animation tables */
    DatEntry  *port_spr[6];  /* loaded portrait sprite handles */
    DatEntry  *port_pal[6];  /* loaded portrait palette handles */
} UnitRuntime;

/* Unit::status_flags bitmask */
#define UNIT_STATUS_DISEASED 0x0001U
#define UNIT_STATUS_MIRROR   0x0002U

/* Unit::trait_flags bitmask */
#define UNIT_TRAIT_FEMALE    0x0001U

/* Unit::order_flags bitmask */
#define UNIT_ORDER_READY     0x01U
#define UNIT_ORDER_HOME      0x02U
#define UNIT_ORDER_RALLY     0x04U
#define UNIT_ORDER_RAID_BUSY 0x08U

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
    u16 status_flags;    /* +0x14: 0x0001=diseased, 0x0002=mirrored shield */
    u16 trait_flags;     /* +0x16: 0x0001=female/alternate sprite variant */
    u8  in_combat;       /* +0x18: non-zero when engaged in battle */
    u8  battle_done;     /* +0x19: battle resolution flag for current tick */
    u8  region_idx;      /* +0x1A: owning region index in WorldState::regions[] */
    u8  path_steps[20];  /* +0x1B..+0x2E: cached A* step directions */
    u8  path_idx;        /* +0x2F: current index within path_steps[] */
    u8  path_len;        /* +0x30: total valid steps in path_steps[] */
    u8  cur_hp;          /* +0x31: current hit points */
    u8  max_hp;          /* +0x32: maximum hit points */
    u8  order_flags;     /* +0x33: 0x01=ready, 0x02=home/guard, 0x04=rally, 0x08=raid busy */
    u16 path_fail_day;   /* +0x34: WorldState::game_day of last pathfinding failure */
    u8  equip_packed;    /* +0x36: packed weapon_tier + 6 * armor_tier */

    /* Zero-overhead by-value helpers (never bind/return references to packed fields) */
    bool is_ready() const noexcept { return (order_flags & UNIT_ORDER_READY) != 0U; }
    bool is_home() const noexcept { return (order_flags & UNIT_ORDER_HOME) != 0U; }
    bool is_rallied() const noexcept { return (order_flags & UNIT_ORDER_RALLY) != 0U; }
    bool is_raid_busy() const noexcept { return (order_flags & UNIT_ORDER_RAID_BUSY) != 0U; }
    bool is_diseased() const noexcept { return (status_flags & UNIT_STATUS_DISEASED) != 0U; }
    bool has_mirror() const noexcept { return (status_flags & UNIT_STATUS_MIRROR) != 0U; }
    bool is_female() const noexcept { return (trait_flags & UNIT_TRAIT_FEMALE) != 0U; }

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

    void set_order(u8 flag) noexcept
    {
        order_flags = static_cast<u8>(order_flags | flag);
    }

    void clear_order(u8 flag) noexcept
    {
        order_flags = static_cast<u8>(order_flags & static_cast<u8>(~flag));
    }

    void clear_path() noexcept
    {
        path_idx = 0U;
        path_len = 0U;
    }
};
STATIC_ASSERT(sizeof(Unit) == 55, "Unit must be 55 bytes");
static_assert(std::is_trivially_copyable_v<Unit>, "Unit must stay trivially copyable");

/* Region::sheet_flags bitmask */
#define SHEET_CLASS          0x01U
#define SHEET_NAME           0x02U
#define SHEET_ALIGN          0x04U
#define SHEET_XP             0x08U
#define SHEET_HP             0x10U
#define SHEET_STATS          0x20U
#define SHEET_ACTIVE         0x40U

/* Region::flags bitmask */
#define REG_FLAG_AT_WAR      0x01U
#define REG_FLAG_AUTO_BUILD  0x02U
#define REG_FLAG_AUTO_EXPAND 0x04U
#define REG_FLAG_OBSERVATORY 0x08U
#define REG_FLAG_START_LV5   0x10U

/* Runtime region / lord record (174 = 0xAE bytes on disk in SAVE.000) */
struct PACKED Region {
    char name[40];          /* +0x00: lord or monster lair name */
    u8   sheet_flags;       /* +0x28: lord sheet/setup status bitmask */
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
    u8   flags;             /* +0x5D: region status bitmask */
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
    bool has_flag(u8 mask) const noexcept { return (flags & mask) != 0U; }
    void set_flag(u8 mask) noexcept { flags = static_cast<u8>(flags | mask); }
    void clear_flag(u8 mask) noexcept { flags = static_cast<u8>(flags & static_cast<u8>(~mask)); }
    bool has_sheet(u8 mask) const noexcept { return (sheet_flags & mask) != 0U; }
    void set_sheet(u8 mask) noexcept { sheet_flags = static_cast<u8>(sheet_flags | mask); }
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
    u8             frame_idx;    /* active animation slot in anim_tbl->specs[] */
    AnimTable     *anim_tbl;     /* active unit/monster animation table */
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
    u16            status_flags; /* combat/spell bitmask */
    u8             sync_mark;    /* in-view entity sync marker */
    u8             spell_id;     /* 1-based active spell ID (0 = none) */
    u8             side;         /* 0=player/defender, 1=enemy/attacker */
    u8             fx_id;        /* active status/spell FX anim slot */
    u8             fx_frame;     /* active FX animation frame */
    u8             beam_flip;    /* beam rendering flip flag */
    u8             fx_flip;      /* status FX flip flag */

    const AnimSpec *anim_spec() const noexcept
    {
        return (anim_tbl != nullptr) ? anim_tbl->specs[frame_idx] : nullptr;
    }

    bool is_alive() const noexcept { return state != 2U && flee_state != 2U; }
    bool is_player_side() const noexcept { return side == 0U; }
};

/* DisplayEntity::status_flags bitmask */
#define ENT_STATUS_TURN_TRIED    0x0001U /* cleric already attempted turn undead */
#define ENT_STATUS_TURN_PENDING  0x0002U /* cleric turn undead action pending */
#define ENT_STATUS_TURNED        0x0004U
#define ENT_STATUS_HEALING       0x0008U
#define ENT_STATUS_HEAL_LOCK     0x0010U
#define ENT_STATUS_CHARMED       0x0020U
#define ENT_STATUS_HELD          0x0040U
#define ENT_STATUS_ASLEEP        0x0080U
#define ENT_STATUS_WEBBED        0x0100U
#define ENT_STATUS_PARALYZED     0x0200U
#define ENT_STATUS_CHARM_IMMUNE  0x0400U
#define ENT_STATUS_STONED        0x0800U
#define ENT_STATUS_INCAPACITATED \
    (ENT_STATUS_TURNED | ENT_STATUS_CHARMED | ENT_STATUS_HELD | \
     ENT_STATUS_ASLEEP | ENT_STATUS_PARALYZED | ENT_STATUS_STONED)
#define ENT_STATUS_IMMOBILIZED \
    (ENT_STATUS_HELD | ENT_STATUS_ASLEEP | ENT_STATUS_WEBBED | \
     ENT_STATUS_PARALYZED | ENT_STATUS_STONED)
#define ENT_STATUS_MIND_AFFECTED \
    (ENT_STATUS_CHARMED | ENT_STATUS_HELD | ENT_STATUS_ASLEEP | \
     ENT_STATUS_WEBBED | ENT_STATUS_PARALYZED)

/* Spell definition (15 entries in data_rules.cpp) */
typedef struct {
    const char *name;         /* spell display name */
    const char *prep;         /* preposition used in combat log messages */
    u8    caster_type;        /* required caster unit/class type */
    u8    spell_level;        /* minimum caster level required */
    u8    cast_sfx;           /* sound effect ID played on cast */
    u8    fx_anim;            /* visual FX animation slot in g_fx_anims[] */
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

/* BuildQueueEntry::flags bitmask */
#define BQ_FLAG_STARTED 0x01U
#define BQ_FLAG_REPLACE 0x02U
#define BQ_FLAG_TIER1   0x04U
#define BQ_FLAG_TIER2   0x08U
#define BQ_FLAG_TIER3   0x10U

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
    u8  flags;         /* +0x0D: construction mode flags (upgrade/demolish/etc.) */
    u8  state;         /* +0x0E: entry state (0=empty, >0=active build/effect stage) */
    u16 last_work_day; /* +0x0F..+0x10: WorldState::game_day of last progress update */
    u8  frame;         /* +0x11: current construction animation frame */

    /* Zero-overhead by-value helpers */
    bool is_started() const noexcept { return (flags & BQ_FLAG_STARTED) != 0U; }
    bool is_replace() const noexcept { return (flags & BQ_FLAG_REPLACE) != 0U; }
    u8   tier_slot() const noexcept
    {
        if ((flags & BQ_FLAG_TIER3) != 0U) return 3U;
        if ((flags & BQ_FLAG_TIER2) != 0U) return 2U;
        if ((flags & BQ_FLAG_TIER1) != 0U) return 1U;
        return 0U;
    }
};
STATIC_ASSERT(sizeof(BuildQueueEntry) == 18, "BuildQueueEntry must be 18 bytes");
static_assert(std::is_trivially_copyable_v<BuildQueueEntry>, "BuildQueueEntry must stay trivially copyable");


} // namespace stronghold
