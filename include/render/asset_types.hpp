#pragma once

/*
 * Rendering and STRONG.DAT asset types separated from headless core types
 * so src/core/ never includes IVideo, RectBuf, DatEntry, or AnimTable.
 */

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

/* Screen/target rectangle + flat framebuffer pointer (replaces 16-bit RectSeg) */
struct RectBuf {
    i16 x1;
    i16 y1;
    i16 x2;
    i16 y2;
    u8 *fb;
};

/* Loaded LBM image handle returned by lbm_loader.cpp */
struct LbmImage {
    u8    palette[768]; /* 256 * 3 */
    u8   *pixels;
    void *alloc;
};

/* In-RAM STRONG.DAT resource directory entry (parsed from 21-byte disk records) */
struct DatEntry {
    u8    flag;   /* 0 = DatEntry handle in AssetStore, != 0 = raw resource ptr */
    u32   offset; /* byte offset in STRONG.DAT */
    u32   size;   /* payload size in bytes */
    void *data;   /* cached/in-image RAM payload pointer */
};

/* Animation lookup table (22 spec ptrs + 22 frame ptrs) */
struct AnimTable {
    const AnimSpec *specs[22];  /* animation specifications indexed by slot */
    DatEntry       *frames[22]; /* packed frame sprite lists indexed by slot */
};

/* Runtime pointer arrays separated from kUnitDefs[42] for 32/64-bit portability */
struct UnitRuntime {
    AnimTable *anim_base[3]; /* base animation tables (up to 3 variants) */
    AnimTable *anim_var[5];  /* alternate/female animation tables */
    DatEntry  *port_spr[6];  /* loaded portrait sprite handles */
    DatEntry  *port_pal[6];  /* loaded portrait palette handles */
};

/* Temporary linked-list node used while packing LBM animation frames */
struct PackFrameNode {
    u8            *buf;
    PackFrameNode *next;
};

} // namespace stronghold
