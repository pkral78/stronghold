#ifndef STRONGHOLD_H
#define STRONGHOLD_H

/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * Shared flat 32/64-bit portable types, constants, and cross-module prototypes.
 */

#include "types.h"
#include "plat_video.h"
#include "gfx.h"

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

/* Loaded LBM image handle returned by OVR_03 */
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

/* Animation specification record (139 unit entries + 9 FX entries in dat12.c) */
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

/* Building / terrain tile definition (248 entries in dat12.c) */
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

/* Unit / monster definition (42 entries in dat12.c) */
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
    i16 x;            /* +0x00 (DGROUP 0x9074) */
    i16 y;            /* +0x02 (DGROUP 0x9076) */
    i8  stance_x[5];  /* +0x04 (DGROUP 0x9078) */
    i8  stance_y[5];  /* +0x09 (DGROUP 0x907d) */
    u8  priority[5];  /* +0x0e (DGROUP 0x9082) */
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

/* Spell definition (15 entries in dat18.c) */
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

/* Main entry point (src/main.c; host_driver.c calls stronghold_main directly) */
int stronghold_main(int argc, char **argv);

/* -------------------------------------------------------------------------
 * Resident Software mouse cursor & hit testing (src/res03.c)
 * ------------------------------------------------------------------------- */
u8   mouse_in_terrain_bounds(i16 x, i16 y);
i16  mouse_hit_entity(i16 x, i16 y);
u8   mouse_select_cursor(void);
void mouse_save_under(u8 *fb, i16 x, i16 y);
void mouse_draw_cursor(u8 *fb, u8 *sprite, i16 x, i16 y);
void mouse_isr_update(i16 raw_x, i16 raw_y, u8 buttons);

/* -------------------------------------------------------------------------
 * Overlay prototypes (selected shared entry points; expanded per module)
 * ------------------------------------------------------------------------- */
/* OVR_01: Main input / viewport / party panel */
void ovr01_draw_party_btn(i16 party, u8 *fb);
void ovr01_set_priority(i16 level, u8 *fb);
i16  ovr01_mini_tri_x(i16 party);
i16  ovr01_mini_tri_y(i16 party);
void ovr01_calc_sparkle_pos(void);
u16  ovr01_x_to_pan(i16 x);
void ovr01_redraw_view(void);
void ovr01_tick_anim(void);
void ovr01_clear_sparkle(void);
void ovr01_step_build_queue(void);
void ovr01_step_anim_tick(void);
void ovr01_reset_idle_fx(void);
u16  ovr01_wait_debug_key(void);
i16  ovr01_poll_event(void);
void ovr01_update_party_slot(i16 party);
void ovr01_set_stance(i16 x, i16 y);
void ovr01_redraw_panel(void);
u8   ovr01_can_toggle_view(void);
void ovr01_clear_card_bg(void);
i16  ovr01_is_gold_pixel(u8 col);
void ovr01_handle_click(void);
u8   ovr01_check_input(void);

/* OVR_02: Font loader, proportional text & message bar */
u8  *ovr02_font_parse(u8 *lbm_pixels);
u8  *ovr02_font_load(i16 res_id);
void ovr02_draw_char(char ch, u8 *font, u8 color);
u8   ovr02_char_width(u8 *font, u8 ch);
u16  ovr02_draw_line(char *text, void *font, i16 max_x, u8 color);
u16  ovr02_draw_clipped(char *text, void *font, i16 max_x, u8 color);
i16  ovr02_measure_str(char *text, u8 *font);
u8   ovr02_wait_ticks(u32 ticks);
u8   ovr02_wait_sound(u8 fallback_ticks);
void ovr02_show_msg(char *msg, u8 *fb);
void ovr02_show_msg_delayed(char *msg, u8 *fb);
void ovr02_show_msg_vga(char *msg);
void ovr02_reset_msg_timer(void);
void ovr02_show_msg_modal(char *msg, u8 *fb);

/* OVR_03: LBM / resource image loader */
LbmImage *ovr03_load_lbm(i16 res_id, i16 a, i16 b);

/* OVR_04: Fatal error handler */
void fatal_error(int err);

/* OVR_06: Sprite / RLE / isometric perspective blitter */
u8  *ovr06_compress_rect(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len);
u8  *ovr06_capture_rle(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2);
u8  *ovr06_capture_anchored(u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay);
void ovr06_blit_rle(void *sprite, u16 dst_off, u8 *dst_fb);
void ovr06_blit_rle_dir(void *sprite, u16 dst_off, u8 *dst_fb, char flip);
void ovr06_blit_clipped(void *sprite, i16 x, i16 y, RectBuf *clip, char flip);
void ovr06_blit_opaque(void *sprite, i16 x, i16 y, RectBuf *clip);
void ovr06_blit_scaled(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void ovr06_dissolve_row(u8 *row, i16 count, u8 color, u8 thresh);
void ovr06_remap_row(u8 *row, i16 count);
void ovr06_blit_tinted(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip, u8 color, u8 thresh, u8 seed);
void ovr06_blit(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip);
void ovr06_blit_column(void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip);
void ovr06_blit_slanted(void *sprite, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip);
void ovr06_init_noise(void);
void ovr06_blit_foliage_line(void *spr1, void *spr2, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio);

/* OVR_07: Geometry, triangles, rectangles & Cohen-Sutherland clipped lines */
void ovr07_swap(i16 *a, i16 *b);
i16  ovr07_sign(i16 val);
void ovr07_fill_triangle(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u16 color, RectBuf *clip);
void ovr07_fill_rect(i16 x1, i16 y1, i16 x2, i16 y2, u16 color, RectBuf *clip);
void ovr07_draw_line(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, RectBuf *clip);

/* OVR_08: Mouse cursor hide/show, save-under sync & input polling */
void ovr08_hide_cursor(RectBuf *rect);
void ovr08_update_save_under(u16 cx, u16 cy, RectBuf *rect);
void ovr08_flush_cursor(void);
void ovr08_show_cursor(RectBuf *rect);
void ovr08_init_mouse(void);
u8   ovr08_poll_mouse(i16 *out_x, i16 *out_y);
void ovr08_clear_mouse_buttons(void);
u16  ovr08_read_mouse_buttons(void);
void ovr08_reset_cursor_drawn(void);

/* OVR_09: Startup, config (game.cfg), world/terrain generation & cleanup */
void  ovr09_draw_backdrop(void);
char *ovr09_replace_fname(char *path, char *fname);
char *ovr09_strip_slash(char *path);
char *ovr09_add_slash(char *path);
void  ovr09_cleanup(char *path);
void  ovr09_setup_dirs(void);
void  ovr09_enable_mouse(void);
void  ovr09_load_config(void);
void  ovr09_init(void);
void  ovr09_mark_water_tris(void);
void  ovr09_gen_map(void);
void  ovr09_init_tile_defs(void);
void  ovr09_alloc_world(void);
void  ovr09_build_proj_tables(void);
u8    ovr09_tile_is_land(i16 x, i16 y);
void  ovr09_clear_units(void);
void  ovr09_free_temp_buffers(void);
void  ovr09_reset_session(void);
void  ovr09_new_game_world(void);
u8    ovr09_get_elev(i16 x, i16 y);
void  ovr09_set_elev(i16 x, i16 y, u8 val);
u8    ovr09_get_water_mask(i16 x, i16 y);
i16   ovr09_quad_elev_sum(i16 x, i16 y);
i16   ovr09_river_dir_clear(i16 x, i16 y, u8 dir);
u8    ovr09_pick_river_dir(i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt);
void  ovr09_mark_water_cell(i16 x, i16 y);
void  ovr09_carve_rivers(void);
void  ovr09_mark_slopes(void);
void  ovr09_build_remap_lut(void);
void  ovr09_normalize_answer(char *str);
void  ovr09_check_manual(void);

/* OVR_10: Isometric 3D terrain / building / minimap renderer & slope queries */
i16  ovr10_rel_elev(i16 dx, i16 dy);
u8   ovr10_rel_flags(i16 dx, i16 dy);
i16  ovr10_proj_elev(i16 dx, i16 dy, i16 *raw_elev);
u8   ovr10_rel_bldg(i16 dx, i16 dy);
void ovr10_calc_cam_elev(void);
void ovr10_draw_2d_views(void);
void ovr10_copy_rect(RectBuf *rect);
void ovr10_capture_rect(RectBuf *rect);
void ovr10_refresh_2d_views(void);
u8   ovr10_shade_tri(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
u8   ovr10_shade_cliff(u8 e1, u8 e2, u8 e3, u8 flags, u8 mask);
void ovr10_draw_foreground(RectBuf *clip);
void ovr10_draw_front_walls(RectBuf *clip);
void ovr10_render_scene(void);
void ovr10_redraw_minimap(void);
void ovr10_redraw_mini_3d(void);
void ovr10_redraw_scene_raw(void);
void ovr10_render_mini_3d(void);
u8   ovr10_tile_flat(i16 x, i16 y);
u8   ovr10_tile_slope_class(i16 x, i16 y);

/* OVR_11: Audio & music driver manager */
void  ovr11_poll_sound(void);
u8    ovr11_purge_sound(char force);
void  ovr11_stop_all(void);
i16   ovr11_any_playing(void);
u8    ovr11_sound_playing(void);
void  ovr11_play_sound_pan(u8 snd_id, i16 mode, u16 pan);
void  ovr11_play_music(u8 track, i16 loop_flag);
void  ovr11_play_midi(u8 snd_id, i16 mode);
void  ovr11_init_digpak(void);
void  ovr11_init_midpak(void);
i16   ovr11_screen_x_to_pan(i16 *screen_x);

/* OVR_12: Entity animation, targeting, depth-sorting & stat helpers */
u8    ovr12_any_anim_active(void);
u16   ovr12_get_terrain_y(i16 x);
i16   ovr12_clamp_ent_x(i16 x);
u8    ovr12_ent_blocked(void *ent);
u8    ovr12_target_nonzero(u8 *p);
u8    ovr12_find_attack_target(void *ent, u8 *out_id);
u8    ovr12_find_heal_target(void *ent, u8 *out_id, char self_idx);
u8    ovr12_find_nearest_enemy(void *ent, i16 *dx_s, i16 *dy_s, u16 *dist);
void  ovr12_reset_ent_anim(void *ent);
void  ovr12_clear_ent_state(void *ent);
void  ovr12_end_ent_attack(void *ent);
char *ovr12_format_unit_title(void *ent, char *dst);
i8    ovr12_get_stat_mod(u8 reg_idx, u8 stat_id);
i8    ovr12_get_unit_weapon_bonus(void *unit);
i8    ovr12_get_weapon_bonus(void *ent);
i8    ovr12_get_ac_bonus(void *unit);
i8    ovr12_get_armor_bonus(void *ent);
u8    ovr12_ent_can_act(void *ent);
u8    ovr12_ent_facing_other(void *other, void *ent);
void  ovr12_step_projectile(void *ent, AnimSpec *spec, void *frame);
void  ovr12_draw_ent_fx(u8 ent_idx, RectBuf *clip);
void  ovr12_refresh_ent_fx(void *ent);
void  ovr12_reorder_ent_grid(i16 old_idx, i16 new_idx);
void  ovr12_clear_ent_from_grid(i16 ent_id);
void  ovr12_shift_ent_grid(i16 min_id);
u8    ovr12_sort_ent_depth(i16 ent_idx);
void  ovr12_notify_unit_moved(void *unit);
void  ovr12_draw_entities(void);
void  ovr12_step_entities(void);
u8    ovr12_cleric_turn_rank(u8 level);
u8    ovr12_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv);
u8    ovr12_find_turn_target(void *ent, u8 *out_id);
void  ovr12_draw_sparkle(void);
u8    ovr12_weapon_hits_target(void *atk, void *def);

/* OVR_13: 2D overview/minimap renderer, palette cycling & map click handlers */
void ovr13_step_sun_anim(void);
void ovr13_tick_fx(void);
u8   ovr13_get_pixel(i16 x, i16 y, RectBuf *rect);
i16  ovr13_get_2d_elev(i16 dx, i16 dy);
u16  ovr13_get_2d_flags(i16 dx, i16 dy);
void ovr13_draw_minimap_units_filt(void);
void ovr13_draw_minimap_units(void);
void ovr13_draw_minimap_castles(void);
void ovr13_draw_2d_wall(i16 x, i16 y, u8 f_above, u8 f_here, u8 *fb);
void ovr13_draw_minimap_2d(void);
void ovr13_draw_overview_tile(i16 dx, i16 dy);
void ovr13_draw_overview_units(void);
u8   ovr13_unit_matches_filter(i16 unit_idx);
void ovr13_draw_overview_units_filt(void);
void ovr13_draw_overview_castles(void);
void ovr13_draw_overview_map(void);
void ovr13_click_overview(i16 x, i16 y, i16 btn);
void ovr13_click_minimap(i16 x, i16 y, i16 btn);
void ovr13_refresh_minimap_2d(void);
void ovr13_draw_overview_bldgs(void);

/* OVR_14: Tile passability, unit orders, sim tick & status bar */
u8   ovr14_tile_has_water(i16 x, i16 y);
u8   ovr14_tile_dry_south(i16 x, i16 y);
u8   ovr14_tile_slope_ok(i16 x, i16 y);
u8   ovr14_tile_passable(i16 x, i16 y);
u8   ovr14_tile_blocked(i16 x, i16 y, u8 dir, u8 flags);
u8   ovr14_tile_blocked_fly(i16 x, i16 y, u8 dir, u8 is_enemy, u8 can_fly);
u16  ovr14_get_max_priority(u8 party);
i16  ovr14_px_to_priority(i16 px, u8 party);
void ovr14_init_regions(void);
TileOrderRec *ovr14_find_tile_orders(i16 x, i16 y);
void ovr14_draw_party_names(void);
void ovr14_main_menu(void);
u32  ovr14_elapsed_ticks(u32 start_tick);
void ovr14_dec_byte(u8 *p);
i16  ovr14_missing_view_ents(i16 unit_idx);
void ovr14_update_region_unit(i16 x, i16 y, u8 reg_idx, u8 *dirty_arr);
void ovr14_update_unit_order(i16 unit_idx, i16 tx, i16 ty, void *dirty_arr);
void ovr14_recount_units(void);
void ovr14_tick_units(void);
void ovr14_focus_party(u8 party, i16 flag);
void ovr14_apply_tile_orders(TileOrderRec *order_rec);
u8   ovr14_get_priority_px(u8 party);
void ovr14_get_stance_pcts(u8 party, u8 *build, u8 *train, u8 *recruit);
void ovr14_calc_stance_pcts(TileOrderRec *order_rec, u8 party, u8 *build, u8 *train, u8 *recruit);
void ovr14_on_unit_exit_view(void *unit, u8 flag);
void ovr14_sim_tick(void);
void ovr14_on_entity_stoned(void);
void ovr14_refresh_bottom_bar(void);

/* OVR_15: Unit animation table loader, unit/entity manager & D&D level/XP rules */
AnimTable *ovr15_slice_anim_table(u8 *pixels, AnimSpec *specs, u16 count);
AnimTable *ovr15_load_anim_table(i16 lbm_id, AnimSpec *specs, u8 count, char pack_mode);
void       ovr15_alloc_anim_tables(void);
void       ovr15_load_unit_anims(char pack_mode);
void       ovr15_clear_entities(void);
void       ovr15_block_ent_col(u16 col2);
void       ovr15_unmark_entities(void);
void       ovr15_sync_view_entities(void);
void       ovr15_remove_unit(u16 unit_idx);
u8         ovr15_has_friendly_guard(i16 x, i16 y);
Unit      *ovr15_spawn_unit(i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx);
void       ovr15_promote_unit(i16 unit_idx, u8 new_type, char region_idx);
void       ovr15_split_unit(i16 unit_idx);
char      *ovr15_capitalize_temp(char *src);
char      *ovr15_format_lord_name(char *dst, void *lord);
void       ovr15_pack_anim_table(AnimTable *tbl, AnimSpec *specs, i16 count);
u8         ovr15_ent_grid_valid(u8 ent_idx);
i16        ovr15_calc_ent_y(DisplayEntity *ent);
u8         ovr15_place_entity(DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y);
u8         ovr15_add_display_entity(i16 unit_idx, i16 dir, u8 random_y);
u8         ovr15_roll_level_hp(Unit *unit);
u32        ovr15_apply_prime_req_xp(Unit *unit, u32 xp);
u8         ovr15_battle_active(void);
void       ovr15_update_sel_pos(void);
u8         ovr15_select_leftmost_ent(void);
u8         ovr15_select_rightmost_ent(void);
u8         ovr15_select_next_ent(void);
u8         ovr15_select_prev_ent(void);
u16        ovr15_pick_cull_unit(void);

/* OVR_16: Dialog, text input, system menu & save/load UI */
u16   ovr16_poll_input(void);
void  ovr16_draw_dialog_sparkle(void);
u8    ovr16_hit_test_dialog(char **items, i16 count, i16 offset);
void  ovr16_clear_dialog(void);
void  ovr16_draw_input_line(void *bg, char *text, u16 *cursor_x, i16 row);
void  ovr16_draw_dialog_items(char **items, i16 count);
u8    ovr16_run_dialog_menu(char *title, char **items, i16 count, u8 init_sel);
char *ovr16_prompt_text(char *title, i16 row, char *initial_buf);
u8    ovr16_run_dialog_menu_1(char *title, char **items, i16 count);
void  ovr16_write_line(int fd, char *str);
char *ovr16_read_line(int fd);
i16   ovr16_load_save_list(char **list);
void  ovr16_write_save_list(char **list, u16 count);
void  ovr16_free_save_list(char **list, u16 count);
void  ovr16_change_msg_delay(void);
void  ovr16_clear_msg_bar(void);
void  ovr16_draw_cancel_bar(void);
void  ovr16_run_menu_dialog(void);
void  ovr16_new_world_dialog(void);
i16   ovr16_parse_digits(char *str);
i16   ovr16_prompt_num(char *title, i16 row);

/* OVR_17: File I/O, in-RAM STRONG.DAT image, flat allocator & resource access */
int   ovr17_open_file(i16 file_id);
void  ovr17_close_file(i16 file_id);
u32   ovr17_read_file(i16 file_id, void *buf, u32 count);
void  ovr17_init_files(void);
u32   ovr17_load_dat_directory(void);
void  ovr17_shutdown(void);
void  ovr17_seek_file(i16 file_id, u32 pos);
u32   ovr17_tell_file(i16 file_id);
void  ovr17_free(void *ptr);
void *ovr17_alloc(u32 size);
void *ovr17_realloc(void *ptr, u32 new_size);
void *ovr17_alloc_cache(u32 size);
char *ovr17_fmt_temp(const char *fmt, ...);
char *ovr17_vsprintf_ret(char *dst, const char *fmt, ...);
void  ovr17_flush_msg(void);
void  ovr17_reset_file_sizes(void);
u32   ovr17_get_file_size(i16 file_id);
u16   ovr17_rand_range(i16 max_val);
void *ovr17_load_res(DatEntry *entry);
void *ovr17_load_res_copy(DatEntry *entry);
void *ovr17_get_frame(void *entry_or_list, u8 idx);
void  ovr17_evict_all(void);

/* OVR_18: Stronghold placement, building slots & nav/action prompts */
void ovr18_draw_action_btn(void);
void ovr18_draw_msg_frame(void);
void ovr18_update_nav_nodes(void);
void ovr18_spawn_undead_minion(i16 sx, i16 sy, i16 tx, i16 ty, u8 level, u8 reg_idx, u8 mode);
void ovr18_spawn_wave_unit(u8 reg_idx, i16 tx, i16 ty, i16 mode);
void ovr18_place_stronghold(char mode);
u16  ovr18_place_bldg(i16 x, i16 y, u8 bldg_id, u8 region_idx);
u8   ovr18_tile_occupied(i16 x, i16 y);
u8   ovr18_can_place_stronghold(void);

/* OVR_19: Save / Load */
u8   ovr19_read_exact(int fd, void *buf, u16 len);
void ovr19_post_load_fixup(void);
u8   ovr19_load_from_fd(int fd);
u8   ovr19_load_save(u8 slot);
u8   ovr19_load_demo_world(void);
u8   ovr19_write_exact(int fd, void *buf, u16 len);
u8   ovr19_auto_save(u8 slot);
void ovr19_delete_save(u8 slot);

/* OVR_20: Asset packer, STRONG.DAT builder & runtime asset bootstrap */
void       ovr20_remap_lbm_palette(LbmImage *lbm);
void       ovr20_dump_lru_lists(void);
LbmImage  *ovr20_load_sprite_lbm(i16 res_id);
void       ovr20_free_lbm(LbmImage *lbm);
void       ovr20_copy_bldg_3x3(i16 src_row, i16 dst_row);
void       ovr20_copy_bldg_row(i16 src_row, i16 dst_row);
void       ovr20_mirror_bldg_row(i16 row);
void       ovr20_mirror_bldg_3x3(i16 row);
void       ovr20_write_large(int fd, void *buf, u32 len);
void       ovr20_read_large(int fd, void *buf, u32 len);
AnimTable *ovr20_build_anim_table(AnimSpec *specs, u16 count);
DatEntry  *ovr20_pack_raw(void *buf, u32 size);
DatEntry  *ovr20_pack_typed(void *buf);
u16        ovr20_voc_sample_rate(u8 sr_byte);
void       ovr20_load_sounds(char pack_mode);
DatEntry  *ovr20_alloc_dat_entry(u32 size);
DatEntry  *ovr20_write_dat_blob(void *buf, u32 size);
DatEntry  *ovr20_pack_file(char *path, char pad_para);
void       ovr20_unload_entry(DatEntry *entry);
void       ovr20_detach_entry(DatEntry *entry);
void       ovr20_init_gfx_assets(void);
void       ovr20_load_sound_drivers(char pack_mode);
void       ovr20_pack_bldg_pair(i16 lbm1_id, i16 lbm2_id, i16 base_row);

/* OVR_37: Castle promotion, victory check, seasonal palette & repairs */
u8        ovr37_all_enemies_defeated(void);
u8        ovr37_promote_castle(u8 is_growth);
u8        ovr37_on_enemy_defeated(u8 region_idx);
void      ovr37_count_player_buildings(void);
void      ovr37_check_castle_growth(void);
u16       ovr37_needed_buildings(void);
u8        ovr37_needed_popularity(void);
DatEntry *ovr37_unpack_palette(void *src, u8 *pal_out);
void      ovr37_advance_season(void);
u8        ovr37_tile_owned_by(i16 tile_idx, u8 region_idx);
void      ovr37_repair_buildings(u8 season_4);

/* OVR_44: STRONG.DAT sequential directory cursor & master asset manifest */
DatEntry *ovr44_next_dat_entry(void);
void      ovr44_load_bldg_a(i16 base_row);
void      ovr44_load_bldg_ab(i16 base_row);
void      ovr44_init_dat(char pack_mode);

/* OVR_46: Building sprite asset manifest (part 2) */
void ovr46_load_buildings(char pack_mode);

/* OVR_48: Help text, UI, terrain & audio asset manifest (part 3) */
void ovr48_load_help_texts(char pack_mode);
void ovr48_load_assets(char pack_mode);
void ovr48_pack_bldg_col1(i16 base_row, i16 lbm1, i16 lbm2);
void ovr48_load_bldg_col1(i16 base_row);

/* OVR_21: Kingdom UI */
void  ovr21_reset_kingdom_ui(void);
void  ovr21_enter_card_mode(void);
void  ovr21_clear_input_area(void);
u8    ovr21_roll_dice(i16 num, i16 sides);
void  ovr21_roll_lord_stats(void *reg);
char *ovr21_ordinal_suffix(u8 n);
u8    ovr21_capped_lord_lvl(void *reg);
u8    ovr21_lord_has_rank(void *reg);
char  ovr21_lord_rank_letter(void *reg);
char *ovr21_get_lord_title(void *reg);
u16   ovr21_get_popularity(void);
void  ovr21_draw_rjust(char *str, i16 right_x);
void  ovr21_draw_rjust_col(char *str, i16 right_x, u8 color);
void  ovr21_draw_lord_sheet(void *reg);
i16   ovr21_can_raise_stat(u8 stat_idx, void *reg);
i16   ovr21_adjust_stats_ui(void *reg);
i16   ovr21_pick_alignment_ui(void *reg);
i16   ovr21_pick_gender_ui(void *reg);
i8    ovr21_wisdom_save_mod(u8 stat_val);
void  ovr21_roll_lord_hp(void *reg);
u8    ovr21_class_to_unit_type(u8 cls);
void *ovr21_create_lord(void);
void  ovr21_click_lord_row(u8 reg_idx);
void  ovr21_overview(void);
u8    ovr21_find_player_region(void);
u8    ovr21_find_next_leader(u8 cur_reg);
void  ovr21_show_leader(u8 reg_idx);
char *ovr21_fmt_commas(char *buf, u32 val);
void  ovr21_count_units_band(char reg_idx, u8 min_lvl, u8 max_lvl, i16 *out_units, i16 *out_pop);
i16   ovr21_count_bldg_group(char reg_idx, u8 grp, i16 *l1, i16 *l2, i16 *l3, i16 *btot, i16 *bl1, i16 *bl2, i16 *bl3);
void  ovr21_show_property(u8 reg_idx);
void  ovr21_highlight_property(char reg_idx, i16 grp);
void  ovr21_show_census(u8 reg_idx);
void  ovr21_highlight_census(char reg_idx, i16 band, char *label);

/* OVR_22: Tile/map visibility updates, economy & seasonal tick */
char *ovr22_get_region_class_name(u8 reg_idx);
i16   ovr22_calc_bldg_food(u8 bldg_id, u8 reg_idx, i16 x, i16 y);
i16   ovr22_calc_bldg_income(u8 bldg_id, u8 reg_idx, i16 x, i16 y);
void  ovr22_init_region_ai(u8 reg_idx);
i8    ovr22_wrap_mod6(i8 val);
void  ovr22_economy_tick(void);
void  ovr22_expand_border(u8 reg_idx, u8 *flag_ptr);
void  ovr22_season_tick(void);
u8    ovr22_reveal_tile(u8 x, u8 y);

/* OVR_23: Construction queue, 3D scaffolding, walls, bridges & flooding */
void ovr23_refresh_build_sprites(void);
u8   ovr23_advance_build_at(i16 x, i16 y, u8 side);
u8   ovr23_tile_in_view(i16 x, i16 y);
void ovr23_draw_3d_overlays(RectBuf *clip);
u8   ovr23_edge_steep(i16 x, i16 y, u8 dir);
void ovr23_update_wall_tile(i16 x, i16 y);
void ovr23_finish_build(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
void ovr23_cancel_build(i16 queue_idx);
void ovr23_start_build(u8 bldg_id, i16 x, i16 y, void *a, u8 reg_idx, char flag);
void ovr23_queue_build(u8 bldg_id, i16 x, i16 y, void *a, u8 reg_idx);
i16  ovr23_find_build_at(i16 x, i16 y);
void ovr23_update_build_state(void);
u8   ovr23_check_build_special(i16 x, i16 y, u8 bldg_id, u8 reg_idx);
i16  ovr23_tile_region_owner(i16 x, i16 y);
i16  ovr23_wrap_map_x(i16 x, i16 y);

/* OVR_24: Off-screen battle resolver, stronghold capture, rusting & disease */
i16  ovr24_tile_to_map_x(i16 x);
void ovr24_reset_world_sim(void);
i8   ovr24_unit_combat_rating(i16 unit_idx);
void ovr24_resolve_tile_battle(u16 first_idx);
void ovr24_tick_battles(u8 *dirty_out);
u8   ovr24_stronghold_vulnerable(u8 reg_idx);
void ovr24_tick_events(void);
void ovr24_try_rust_weapon(i16 unit_idx);
void ovr24_on_stronghold_fallen(u8 reg_idx);
void ovr24_tick_unit_disease(i16 unit_idx);
u8   ovr24_has_defenders_in_view(i16 x, i16 y, u8 side);

/* OVR_25: AI strategic commander, raid dispatch, dispersion & war declarations */
i16  ovr25_find_raid_unit(u8 reg_idx, i16 hx, i16 hy, i16 tx, i16 ty);
i16  ovr25_dispatch_raid(u8 reg_idx, u8 count, i16 tx, i16 ty, i16 hx, i16 hy);
u8   ovr25_find_nearest_unit(u16 *out_idx, u8 allow_busy, u8 reg_idx, i16 tx, i16 ty);
void ovr25_dispatch_units(u8 reg_idx, u8 count, i16 tx, i16 ty, u8 mark_busy);
void ovr25_add_waypoint(u8 reg_idx, u8 kind, i16 x, i16 y);
u8   ovr25_find_passable_near(i16 *x, i16 *y);
void ovr25_clear_busy_flags(u8 reg_idx);
void ovr25_ai_strategic_tick(void);
u8   ovr25_tile_has_bldg(i16 x, i16 y);
i16  ovr25_count_tile_units(i16 x, i16 y, char is_enemy, u8 *has_home);
void ovr25_disperse_crowds(void);
void ovr25_on_unit_casualty(u8 reg_idx);
i16  ovr25_monster_power(u8 unit_type);
void ovr25_check_war_trigger(u8 reg_idx);
void ovr25_tick_war_timer(i16 reg_idx);

/* OVR_26: BFS pathfinding & wall/bridge breaching */
void ovr26_flood_fill(i16 start_x, i16 start_y, u8 flags);
u8   ovr26_find_path(i16 unit_idx);
u8   ovr26_try_breach_wall(i16 unit_idx, void *a, void *b);

/* OVR_27: Spell casting, lightning/beam FX, saving throws & level drain */
void  ovr27_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
void  ovr27_draw_web_beam(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
u8    ovr27_can_cast_at(void *caster, i16 target_idx);
u8    ovr27_roll_cast_stat(void *ent, u8 stat_idx);
u8    ovr27_spell_valid(void *caster, SpellDef *sp, i16 target_idx);
u8    ovr27_level_cast_check(u8 level, u8 min_lvl);
u8    ovr27_should_cast_spell(void *caster, i16 target_idx);
u8    ovr27_pick_spell(void *caster);
u8    ovr27_begin_spell_cast(i16 caster_idx);
void  ovr27_step_spell_beam(i16 caster_idx, RectBuf *clip);
u8    ovr27_save_vs_spell_half(void *ent);
u8    ovr27_save_vs_breath(void *ent);
void  ovr27_resolve_spell_hit(void *atk, i16 def_idx);
void *ovr27_find_mass_target(void *caster, u8 spell_idx, u8 max_hd, i16 *cursor);
u8    ovr27_saving_throw(void *ent, i16 save_type);
u8    ovr27_unit_saving_throw(void *unit, u8 save_type);
u8    ovr27_drain_unit_levels(void *unit, u8 levels);
u8    ovr27_drain_levels(void *atk, void *def, i16 levels);

/* OVR_31: Setup / config (game.cfg) */
int  ovr31_dos_creat(char *path);
int  ovr31_dos_open(char *path);
u8   ovr31_file_exists(char *path);
u8   ovr31_write_cfg(char dig_ch, char midi_ch, char irq_ch);
char ovr31_read_cfg_char(int fd);
u8   ovr31_valid_path_char(char *buf, char ch);
void ovr31_read_path_line(char *buf);
u8   ovr31_find_or_prompt_cfg(void);
void ovr31_detect_env(void);
void ovr31_check_memory(void);

/* OVR_28: Menu / Pause / Controls */
void ovr28_step_time(i16 steps);
void ovr28_clear_menu_bar(void);
void ovr28_update_pause_btn(void);
void ovr28_toggle_view_btn(void);
void ovr28_draw_view_btn(void);
void ovr28_redraw_world(void);
void ovr28_toggle_pause(void);
void ovr28_draw_gold_box(u8 reg_idx);
void ovr28_flash_button(i16 x, i16 y, char *label);
void ovr28_draw_menu_sparkle(void);
u8   ovr28_hit_test_menu(char **items, i16 count);
u8   ovr28_run_menu(char **items, i16 count, char *prompt, u8 flags);
u8   ovr28_run_paged_menu(char **items, i16 count, char *prompt, u8 *page_ptr);
u8   ovr28_run_paged_menu_0(char **items, i16 count, char *prompt);

/* OVR_29: Animation frame helper */
void ovr29_init(void);
void ovr29_draw(i16 slot, u8 anim_type, i16 x, i16 y, RectBuf *clip);

/* OVR_30: Enemy wave spawner & lord creation */
u16  ovr30_wave2_unit_count(void);
void ovr30_spawn_enemy_wave(u8 flags);
u8   ovr30_pick_monster_type(u8 tier);
u8   ovr30_get_enemy_slot(u8 monster_id);
u8   ovr30_init_enemy_region(u8 monster_id, i16 x, i16 y);
u8   ovr30_create_lord(u8 unit_id, i16 count, char mode, u8 scatter_pct);
void ovr30_debug_spawn(i16 x, i16 y);

/* OVR_33: Unit info / character sheet card & interactive inspection */
char  ovr33_rank_letter(void *ent);
u8    ovr33_capped_level(void *ent);
void  ovr33_draw_card_bg(void);
u8    ovr33_has_rank_letter(void *ent);
void  ovr33_draw_portrait(void *unit_def, u8 slot, u8 *pal_out);
char *ovr33_pick_csv_item(u8 idx, char *dst, char *csv);
char *ovr33_format_weapon(char *dst, u8 unit_id, i8 bonus, u8 weapon_idx, void *ent);
char *ovr33_format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus);
i8    ovr33_calc_ac(void *unit);
char *ovr33_fmt_xp(char *dst, i32 val);
void  ovr33_draw_unit_card(void *card, u8 *pal);
char *ovr33_format_ready_status(u8 ent_idx, char *dst);
void  ovr33_clear_region_ready(i8 reg_idx);
void  ovr33_toggle_ready(u8 ent_idx);
u8    ovr33_is_home(i16 unit_idx);
void  ovr33_set_home(u8 ent_idx);
void  ovr33_clear_home(u8 ent_idx);
u8    ovr33_next_entity(u8 ent_idx);
u8    ovr33_prev_entity(u8 ent_idx);
void  ovr33_split_entity(u8 ent_idx);
void  ovr33_open_card_view(i16 ent_idx);
void  ovr33_inspect_entity(u8 ent_idx);
u8    ovr33_click_entity(i16 x, i16 y);
void  ovr33_close_card(void);
void  ovr33_card_msg(char *msg);

/* OVR_34: Visibility grid & region unit command mode */
i16  ovr34_bldg_sight_radius(i16 tile_def_idx);
void ovr34_clear_command_mode(void);
u8   ovr34_handle_region_key(i16 *x, i16 *y, u8 *action);
void ovr34_command_region(u8 party);
void ovr34_set_tile_stance(u8 party, i16 x, i16 y);
void ovr34_apply_unit_cmd(char cmd, i16 unit_idx, char *dirty_parties);

/* OVR_35: Building type selector & category lookup */
u8   ovr35_region_class(u8 reg_idx);
u8   ovr35_can_build_type(u8 bldg_id, u8 reg_idx);
void ovr35_sort_build_menu(i16 *ids, char **labels, i16 count, u8 reg_idx);
u8   ovr35_check_bldg_owner(u8 group_id, u8 reg_idx);
void ovr35_select_bldg_menu(u8 reg_idx);
u8   ovr35_group_first_bldg(u8 group_id);
u8   ovr35_group_rand_bldg(u8 group_id);

/* OVR_36: Region morale calculation */
u8 ovr36_calc_region_morale(u8 reg_idx);

/* OVR_38: Great Achievements / High Scores */
void ovr38_load_highscores(char **list);
void ovr38_save_highscores(char **list);
void ovr38_free_highscores(char **list);
void ovr38_leave_victory(void);
u8   ovr38_compare_score(u8 *a, u8 *b);
void ovr38_enter_victory(void);

/* OVR_39: Citizen / neighborhood advisor speech */
char *ovr39_load_help_text(u8 idx);
char *ovr39_lord_title(void);
u16   ovr39_find_tile_bldg(i16 x, i16 y);
void  ovr39_draw_banner_crest(u8 reg_idx);

/* OVR_40: Palette fades & parallax cutscene/promotion banner */
void ovr40_draw_banner_line(char *text, char *short_text, u8 line, u8 color);
void ovr40_fade_out(u8 *pal);
void ovr40_fade_in(u8 *pal);
u8  *ovr40_load_scene_pal(u8 scene);
void ovr40_fade_game(i16 dir);
void ovr40_draw_parallax(u8 scene, i16 scroll_x, RectBuf *rect);
void ovr40_flush_input(void);
u8   ovr40_show_promotion(i16 scene, char *lord_name, char *title, u8 mode);

/* OVR_41: Combat resolution, XP/leveling, map scroll, view toggle & HUD refresh */
char *ovr41_plural_s(i16 count);
char *ovr41_plural_s_alt(i16 count);
void  ovr41_level_up_unit(void *unit);
void  ovr41_award_kill_xp(void *victim, u8 count, void *killer);
void  ovr41_dec_unit_count(void *ent);
void  ovr41_dec_if_active(void *ent);
void  ovr41_inc_unit_count(void *ent);
void  ovr41_remove_entity(i16 ent_idx, i16 flag);
char *ovr41_party_class_name(u8 party, i16 singular);
char *ovr41_is_or_are(i16 count);
void  ovr41_update_party_ui(u8 party);
void  ovr41_debug_draw_grids(void);
u8    ovr41_kill_entity(void *killer, void *victim);
void  ovr41_debug_win(void);
void  ovr41_blast_spore_aoe(i16 ent_idx);
void  ovr41_position_lunge(i16 ent_idx);
u8    ovr41_turn_undead_target(u8 undead_hd, u8 cleric_lv);
u8    ovr41_turn_undead_roll(u8 undead_hd, u8 cleric_lv);
u8    ovr41_turn_undead_destroys(u8 undead_hd, u8 cleric_lv);
u8    ovr41_try_turn_undead(void *ent);
void  ovr41_debug_add_gold(i16 mult);
void  ovr41_debug_spawn_all(void);
void  ovr41_draw_sky(i16 flag);
void  ovr41_refresh_panels(void);
void  ovr41_scroll_map(i16 dir, i16 fast);
void  ovr41_toggle_view(void);
void  ovr41_redraw_all(void);
void  ovr41_refresh_hud(void);
void  ovr41_init_nav_graph(void);
void  ovr41_disable_nav_node(i16 node);
void  ovr41_redraw_party_slider(i16 party);
u8    ovr41_apply_damage(void *atk, void *def, i16 dmg);
void  ovr41_cast_cure_spell(void *caster, i16 target_idx);
void  ovr41_resolve_attack(void *atk, i16 target_idx);
void  ovr41_finish_attack(void *atk, i16 target_idx);
void  ovr41_debug_reveal_map(void);
u32   ovr41_get_monster_xp(void *unit);

/* OVR_42: Title screen / Demo / Intro showcase */
u8   ovr42_wait_abort(u32 ticks);
u8   ovr42_demo_wait(u8 ticks);
void ovr42_end_demo(char mode, u8 *pal);
void ovr42_reset_demo_units(void);
void ovr42_show_unit_card(u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level);
void ovr42_populate_demo_city(u8 reg_idx);
void ovr42_grow_demo_city(void);
void ovr42_remap_intro_pal(u8 *pal);
void ovr42_draw_subtitle(char *text, u8 line);
void ovr42_draw_subtitle_alt(char *text, u8 line);
u8   ovr42_title_screen(void);
void ovr42_position_demo_entities(void);

/* OVR_43: FLI video player */
void ovr43_decode_frame(void *frame_hdr, u8 *chunk_ptr, u8 *pal_out);
void ovr43_read_frame(u8 *pal_out, i16 file_id, u8 *buf);
u8   ovr43_play_stream(i16 file_id, u8 *pal_out, u8 delay_ticks);
u8   ovr43_play_fli(DatEntry *entry, u8 *pal, i16 delay_ticks);
u8   ovr43_play_intro_anim(i16 res_id, u8 *pal);

/* OVR_45: Building placement menus, region gold/funds, terrain queries & text fit */
u8    ovr45_elev_blocked(i16 x, i16 y);
u8    ovr45_get_tile_bldg(i16 x, i16 y);
u16   ovr45_get_tile_obj(i16 x, i16 y);
i16   ovr45_next_party_on_tile(i16 min_reg, i16 xm, i16 y, u16 *out_unit);
u8    ovr45_find_builder_party(i16 x, i16 y, u16 *out_unit, u8 *multi, char pref_reg);
u8    ovr45_choose_build_party(i16 x, i16 y, u16 *unit_ptr);
u8    ovr45_tile_is_water_or_bridge(i16 x, i16 y);
u8    ovr45_tile_is_deep_water(i16 x, i16 y);
u8    ovr45_tile_has_any_water(i16 x, i16 y);
u8    ovr45_check_bridge_placement(u8 bldg_id, i16 x, i16 y);
u32   ovr45_get_region_fund(u8 reg_idx);
i16   ovr45_get_fund_pct(u8 reg_idx);
i32   ovr45_get_avail_gold(u8 reg_idx);
void  ovr45_spend_gold(u8 reg_idx, u32 amount);
u8    ovr45_is_clear_land(i16 x, i16 y);
u8    ovr45_next_outpost_rank(void);
u8    ovr45_arena_exists(u8 bldg_id);
void  ovr45_build_menu(i16 x, i16 y, u16 unit_idx, char class_mask, u8 multi);
u8    ovr45_roll_excavate(i16 unit_idx);
void  ovr45_excavate_menu(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    ovr45_is_plural_people(i16 count);
void  ovr45_forest_menu(u8 multi, u8 bldg_id, i16 unit_idx, i16 x, u8 *flag_ptr);
u8    ovr45_find_bldg_origin(i16 *x_ptr);
u8    ovr45_tile_water_class(i16 x, i16 y);
u8    ovr45_scale_eighth(u8 a, u8 b);
u8    ovr45_click_viewport(i16 x, i16 y);
u8    ovr45_is_player_region(u8 reg_idx);
char *ovr45_income_label(i16 val);
char *ovr45_fit_text(char *dst, char *src, void *font, i16 max_w, i16 mode);
u8    ovr45_wall_water_blocked(u8 mode, i16 x, i16 y);

/* OVR_47: Inspector tabs (F5..F8) */
void ovr47_debug_info(void);
void ovr47_open_tab(i16 tab);
i16  ovr47_arena_bonus_pct(void);
void ovr47_inspect_bldg(u8 slot, u8 *dirty_ptr, i16 unit_idx, i16 map_x, i16 map_y, u8 multi);
void ovr47_loot_stronghold(u8 fallen_reg, i16 unit_idx);
u8   ovr47_bldg_needs_guard(i16 tile_idx);

/* OVR_49: Entity AI, collision grid, animation selection & battle renderer */
u8   ovr49_ent_collides(void *ent);
u8   ovr49_col_blocked(i16 col);
void ovr49_mark_ent_grid(u8 ent_id, void *ent);
u8   ovr49_update_ent_screen(void *ent);
void ovr49_render_entities(void);

/* OVR_50: In-game help / manual viewer */
void ovr50_print_help(char *text);
void ovr50_show_page(u8 page);
void ovr50_help_menu(void);

#endif /* STRONGHOLD_H */
