#ifndef STRONG_GAME_TYPES_H
#define STRONG_GAME_TYPES_H

/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * Shared constants, binary-format packed structures, and runtime game types.
 */

#include "types.h"
#include "plat_video.h"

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
    u8  slot;
    u16 src_x1;
    i16 src_y1;
    i16 src_x2;
    u16 src_y2;
    u8  step_x;
    u8  step_y;
    u16 anchor_x;
    i16 anchor_y;
    i16 move_dx;
    i16 move_dy;
    i16 proj_off_x;
    i16 proj_off_y;
    i16 half_width;
    u8  hit_frame;
    i8  loop_frame;
    u8  num_frames;
    u8  flags;
    u8  sfx_id;
} AnimSpec;

/* Animation lookup table (22 spec ptrs + 22 frame ptrs) */
typedef struct {
    AnimSpec *specs[22];
    DatEntry *frames[22];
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

/* Building / terrain tile definition (248 entries in data_defs.c) */
typedef struct {
    char *name;
    char *desc;
    char *action;
    u8    bldg_kind;
    u8    width_tiles;
    u8    build_height;
    u8    demolish_height;
    u8    wall_flags;
    u8    class_mask;
    u8    build_time;
    u16   flags;
    i16   income;
    u16   cost;
    u8    housing;
    u8    food_or_trade;
    u8    craft_prod;
    u16   storage_cap;
    u8    upgrade_delta;
    u8    is_upgraded_tier;
    i16   sight_radius;
    u8    durability;
    u8    tier;
    i8    ambient_snd;
    u8    group_id;
    u8    req_rank_or_level;
} BldgDef;

/* Unit / monster definition (42 entries in data_defs.c) */
typedef struct {
    u8        side;
    u8        unit_id;
    u8        anim_count;
    i8        melee_min_x;
    i8        melee_max_x;
    i8        melee_max_y;
    i8        ranged_min_x;
    i8        ranged_max_x;
    i8        ranged_max_y;
    i8        breath_min_x;
    i8        breath_max_x;
    i8        breath_max_y;
    char     *name;
    AnimSpec *anims;
    i16       anim_lbm_base[3];
    i16       anim_lbm_var[3];
    u8        dmg_dice_num;
    u8        dmg_dice_sides;
    u8        dmg_bonus;
    u8        base_hp;
    u16       flags1;
    u16       flags2;
    u16       flags3;
    u8        undead_hd;
    u8        base_level;
    u8        power_bonus;
    u8        alignment;
    i8        char_class;
    i8        base_ac;
    u16       xp_value;
    u8        reserved_1e[3];
    u8        stronghold_bldg_id;
    u8        lair_bldg_base;
    u8        reserved_23;
    u8        attack_snd;
    i8        death_snd;
    i8        fly_y_offset;
    u8        monster_tier;
    i16       port_lbm_ids[6];
    char     *weapon;
    u8        spawn_chance;
} UnitDef;

/* Runtime pointer arrays separated from g_unit_defs[42] for 32/64-bit portability */
typedef struct {
    AnimTable *anim_base[3];
    AnimTable *anim_var[5];
    DatEntry  *port_spr[6];
    DatEntry  *port_pal[6];
} UnitRuntime;

/* Runtime unit record (55 = 0x37 bytes on disk in SAVE.000) */
typedef struct PACKED {
    i16 x;               /* +0x00 */
    i16 y;               /* +0x02 */
    i16 home_x;          /* +0x04 */
    i16 home_y;          /* +0x06 */
    i16 dest_x;          /* +0x08 */
    i16 dest_y;          /* +0x0A */
    u8  move_dir;        /* +0x0C */
    u8  unit_type;       /* +0x0D */
    u8  count;           /* +0x0E */
    u8  level;           /* +0x0F */
    u32 xp;              /* +0x10 */
    u16 status_flags;    /* +0x14 (0x0001=diseased, 0x0002=mirrored shield) */
    u16 trait_flags;     /* +0x16 (0x0001=female/variant) */
    u8  in_combat;       /* +0x18 */
    u8  battle_done;     /* +0x19 */
    u8  region_idx;      /* +0x1A */
    u8  path_steps[20];  /* +0x1B..+0x2E */
    u8  path_idx;        /* +0x2F */
    u8  path_len;        /* +0x30 */
    u8  cur_hp;          /* +0x31 */
    u8  max_hp;          /* +0x32 */
    u8  order_flags;     /* +0x33 (0x01=ready, 0x02=home/guard, 0x04=rally, 0x08=raid busy) */
    u16 path_fail_day;   /* +0x34 */
    u8  equip_packed;    /* +0x36 */
} Unit;
STATIC_ASSERT(sizeof(Unit) == 55, "Unit must be 55 bytes");

/* Runtime region / lord record (174 = 0xAE bytes on disk in SAVE.000) */
typedef struct PACKED {
    char name[40];          /* +0x00 */
    u8   sheet_flags;       /* +0x28 */
    u8   abilities[6];      /* +0x29 (STR, INT, WIS, DEX, CON, CHA) */
    i8   char_class;        /* +0x2F */
    u8   level;             /* +0x30 */
    u8   cur_hp;            /* +0x31 */
    u8   max_hp;            /* +0x32 */
    u8   alignment;         /* +0x33 */
    u8   gender;            /* +0x34 */
    u32  xp;                /* +0x35 */
    i16  castle_x;          /* +0x39 */
    i16  castle_y;          /* +0x3B */
    u8   is_active;         /* +0x3D */
    u8   unit_type;         /* +0x3E */
    u8   side;              /* +0x3F */
    u8   ai_enabled;        /* +0x40 */
    u16  near_own_units;    /* +0x41 */
    u16  near_enemies;      /* +0x43 */
    u16  total_units;       /* +0x45 */
    u16  home_units;        /* +0x47 */
    u8   target_region;     /* +0x49 */
    u8   ai_state;          /* +0x4A */
    i16  target_unit;       /* +0x4B */
    u16  population;        /* +0x4D */
    u16  food_prod;         /* +0x4F */
    u8   self_idx;          /* +0x51 */
    u8   train_speed;       /* +0x52 */
    u8   max_train_lvl;     /* +0x53 */
    i16  income;            /* +0x54 */
    i32  gold;              /* +0x56 */
    u8   place_mode;        /* +0x5A */
    u16  housing;           /* +0x5B */
    u8   flags;             /* +0x5D */
    i16  war_timer;         /* +0x5E */
    i32  food_stored;       /* +0x60 */
    u16  weap_prod[3];      /* +0x64 */
    i16  weap_avail[3];     /* +0x6A */
    u16  arm_prod[3];       /* +0x70 */
    i16  arm_avail[4];      /* +0x76 */
    u32  granary_cap;       /* +0x7E */
    u16  unused_82;         /* +0x82 */
    u8   morale;            /* +0x84 */
    u8   ai_build_grp;      /* +0x85 */
    u8   castle_rank;       /* +0x86 */
    u16  fund_share;        /* +0x87 */
    u8   party_idx;         /* +0x89 */
    u32  vault_cap;         /* +0x8A */
    i16  recruit_avail[3];  /* +0x8E */
    u16  recruit_cap[3];    /* +0x94 */
    u8   build_tier_cap[3]; /* +0x9A */
    u8   pad_9d[3];         /* +0x9D */
    i16  max_trade;         /* +0xA0 */
    i16  last_trade;        /* +0xA2 */
    u8   unit_size_cap;     /* +0xA4 */
    u8   mason_count;       /* +0xA5 */
    u8   mirror_prod;       /* +0xA6 */
    u8   mirror_avail;      /* +0xA7 */
    u8   border_bldgs;      /* +0xA8 */
    u8   masterwork_pct;    /* +0xA9 */
    u8   thief_tiers[3];    /* +0xAA */
    u8   thief_count;       /* +0xAD */
} Region;
STATIC_ASSERT(sizeof(Region) == 174, "Region must be 174 bytes");

/* Runtime tile building / terrain instance (9 bytes on disk in SAVE.000) */
typedef struct PACKED {
    u8  bldg_id;      /* +0x00 */
    u8  condition;    /* +0x01 */
    u8  region_idx;   /* +0x02 */
    u8  active_flags; /* +0x03 */
    i16 x;            /* +0x04 */
    i16 y;            /* +0x06 */
    u8  mine_timer;   /* +0x08 */
} TileDef;
STATIC_ASSERT(sizeof(TileDef) == 9, "TileDef must be 9 bytes");

/* Current 19-byte tile-order record (must remain packed/contiguous for SAVE.000) */
typedef struct PACKED {
    i16 x;            /* +0x00 */
    i16 y;            /* +0x02 */
    i8  stance_x[5];  /* +0x04 */
    i8  stance_y[5];  /* +0x09 */
    u8  priority[5];  /* +0x0e */
} TileOrderRec;
STATIC_ASSERT(sizeof(TileOrderRec) == 19, "TileOrderRec must be 19 bytes");

/* Renderable entity / building entry in g_entities[24] (runtime-only, flat pointers) */
typedef struct {
    i16        x;            /* world subtile X */
    i16        y;            /* world depth row Y */
    i8         dx;           /* horizontal velocity step */
    i8         dy;           /* vertical velocity step */
    u16        frame_num;    /* current animation frame step */
    i16        proj_x;       /* active projectile screen X */
    u8         proj_y;       /* active projectile screen Y */
    u8         proj_facing;  /* active projectile horizontal flip */
    u8         target_idx;   /* target entity index (0xFF = none) */
    u8         atk_mode;     /* 0=melee, 1=spell, 2/4=ranged, 3=gaze, 5=beam, 6=special */
    u8         proj_frame;   /* projectile frame index (0xFF = inactive, 0xF5 = beam) */
    u8         facing;       /* 0=right, 1=left */
    u8         action_state; /* current combat/action mode */
    u8         is_flying;    /* 0=ground grid, 1=air grid */
    u8         frame_idx;    /* active animation slot in anim_tbl->specs[] */
    AnimTable *anim_tbl;     /* active unit/monster animation table */
    Unit      *unit;         /* backing unit record in g_units */
    i16        unit_idx;     /* backing unit index in g_units */
    UnitDef   *unit_def;     /* static unit/monster definition */
    u8         cur_hp;       /* current HP */
    u8         max_hp;       /* maximum HP */
    u8         action_timer; /* hurt/stun/death/fx countdown */
    u8         state;        /* 0=active, 1=stunned/hit, 2=dying */
    u8         flee_state;   /* 0=normal, 1=fleeing, 2=removed */
    i16        screen_x;     /* cached screen anchor X */
    i16        screen_y;     /* cached screen anchor Y */
    u8         flee_mode;    /* disengage/flee sub-mode */
    u16        status_flags; /* combat/spell bitmask */
    u8         sync_mark;    /* in-view entity sync marker */
    u8         spell_id;     /* 1-based active spell ID (0 = none) */
    u8         side;         /* 0=player/defender, 1=enemy/attacker */
    u8         fx_id;        /* active status/spell FX anim slot */
    u8         fx_frame;     /* active FX animation frame */
    u8         beam_flip;    /* beam rendering flip flag */
    u8         fx_flip;      /* status FX flip flag */
} DisplayEntity;

/* Spell definition (15 entries in data_rules.c) */
typedef struct {
    char *name;
    char *prep;
    u8    caster_type;
    u8    spell_level;
    u8    cast_sfx;
    u8    fx_anim;
    u8    ground_only;
    u8    cast_chance;
    u8    max_target_lvl;
    u16   forbid_ent_status;
    u16   req_ent_status;
    u8    forbid_unit_status;
    u8    req_unit_status;
    u16   forbid_flags1;
    u16   req_flags1;
    u16   forbid_flags2;
    u16   req_flags2;
    u16   forbid_flags3;
    u16   req_flags3;
} SpellDef;

/* Construction / timed map-effect queue entry (18 = 0x12 bytes on disk in SAVE.000, 50 entries) */
typedef struct PACKED {
    u16 timer;         /* +0x00 */
    i16 x;             /* +0x02 */
    i16 y;             /* +0x04 */
    u8  max_frames;    /* +0x06 */
    u8  width_tiles;   /* +0x07 */
    u8  bldg_id;       /* +0x08 */
    u8  region_idx;    /* +0x09 */
    u8  pad_0a;        /* +0x0a */
    u8  work_rem;      /* +0x0b */
    u8  work_total;    /* +0x0c */
    u8  flags;         /* +0x0d */
    u8  state;         /* +0x0e */
    u16 last_work_day; /* +0x0f..+0x10 */
    u8  frame;         /* +0x11 */
} BuildQueueEntry;
STATIC_ASSERT(sizeof(BuildQueueEntry) == 18, "BuildQueueEntry must be 18 bytes");

#endif /* STRONG_GAME_TYPES_H */
