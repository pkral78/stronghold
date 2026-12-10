#ifndef STRONG_ENDIAN_H
#define STRONG_ENDIAN_H

#include "types.h"

static inline u16 rd_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static inline i16 rd_i16_le(const u8 *p)
{
    return (i16)rd_u16_le(p);
}

static inline u32 rd_u32_le(const u8 *p)
{
    return (u32)p[0] |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

static inline i32 rd_i32_le(const u8 *p)
{
    return (i32)rd_u32_le(p);
}

static inline void wr_u16_le(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)(v >> 8);
}

static inline void wr_i16_le(u8 *p, i16 v)
{
    wr_u16_le(p, (u16)v);
}

static inline void wr_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

static inline void wr_i32_le(u8 *p, i32 v)
{
    wr_u32_le(p, (u32)v);
}

#endif /* STRONG_ENDIAN_H */
