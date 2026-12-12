#pragma once

/*
 * 6-byte additive lagged-Fibonacci PRNG (bit-exact vs Stronghold v1.0 res00.asm).
 */

#include <array>
#include "types.hpp"

namespace stronghold {

class Rng {
public:
    Rng() = default;

    void seed(u32 s);
    u8   next_byte();
    u16  range(u16 max);
    void reset();

private:
    std::array<u8, 6> state_{};
};

} // namespace stronghold
