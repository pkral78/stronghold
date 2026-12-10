#ifndef STRONG_TYPES_H
#define STRONG_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef uint8_t  u8;
typedef int8_t   i8;
typedef uint16_t u16;
typedef int16_t  i16;
typedef uint32_t u32;
typedef int32_t  i32;

#if defined(__GNUC__) || defined(__clang__)
#define PACKED __attribute__((packed))
#else
#error "PACKED macro requires GCC or Clang"
#endif

#define STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)

#endif /* STRONG_TYPES_H */
