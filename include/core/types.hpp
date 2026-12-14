#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace stronghold {

using u8  = std::uint8_t;
using i8  = std::int8_t;
using u16 = std::uint16_t;
using i16 = std::int16_t;
using u32 = std::uint32_t;
using i32 = std::int32_t;
using u64 = std::uint64_t;
using i64 = std::int64_t;

/* Opt-in constexpr bitwise operator trait for strong enum class bitmasks */
template <typename E>
struct EnableBitmaskOps : std::false_type {};

template <typename E>
inline constexpr bool kEnableBitmaskOps = EnableBitmaskOps<E>::value;

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr E operator|(E a, E b) noexcept
{
    using U = std::underlying_type_t<E>;
    return static_cast<E>(static_cast<U>(a) | static_cast<U>(b));
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr E operator&(E a, E b) noexcept
{
    using U = std::underlying_type_t<E>;
    return static_cast<E>(static_cast<U>(a) & static_cast<U>(b));
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr E operator^(E a, E b) noexcept
{
    using U = std::underlying_type_t<E>;
    return static_cast<E>(static_cast<U>(a) ^ static_cast<U>(b));
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr E operator~(E a) noexcept
{
    using U = std::underlying_type_t<E>;
    return static_cast<E>(~static_cast<U>(a));
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr E &operator|=(E &a, E b) noexcept
{
    a = a | b;
    return a;
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr E &operator&=(E &a, E b) noexcept
{
    a = a & b;
    return a;
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr E &operator^=(E &a, E b) noexcept
{
    a = a ^ b;
    return a;
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr bool any(E v) noexcept
{
    using U = std::underlying_type_t<E>;
    return static_cast<U>(v) != static_cast<U>(0);
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr bool has_flag(E mask, E flag) noexcept
{
    return any(mask & flag);
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr bool has_all(E mask, E flags) noexcept
{
    return (mask & flags) == flags;
}

template <typename E>
    requires kEnableBitmaskOps<E>
constexpr std::underlying_type_t<E> to_raw(E v) noexcept
{
    return static_cast<std::underlying_type_t<E>>(v);
}

} // namespace stronghold

#define ENABLE_BITMASK_OPS(EnumType) \
    template <> struct EnableBitmaskOps<EnumType> : std::true_type {}

#if defined(__GNUC__) || defined(__clang__)
#define PACKED __attribute__((packed))
#else
#error "PACKED macro requires GCC or Clang"
#endif

#define STATIC_ASSERT(cond, msg) static_assert((cond), msg)
