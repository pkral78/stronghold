/*
 * rng.cpp: 6-byte additive lagged-Fibonacci PRNG (bit-exact vs res00.asm).
 */
#include "rng.hpp"
#include "engine_context.hpp"
#include "gfx.hpp"

namespace stronghold {

void Rng::reset()
{
    state_.fill(0U);
}

u8 Rng::next_byte()
{
    /* Exact 8-bit stc; adc rng_state[1], rng_state[4]; adc rng_state[5] semantics. */
    u16 sum1 = static_cast<u16>(state_[1]) + static_cast<u16>(state_[4]) + 1U;
    u16 cf1  = (sum1 > 0xFFU) ? 1U : 0U;
    u16 sum2 = (sum1 & 0xFFU) + static_cast<u16>(state_[5]) + cf1;
    u8  next = static_cast<u8>(sum2 & 0xFFU);

    state_[0] = next;
    state_[5] = state_[4];
    state_[4] = state_[3];
    state_[3] = state_[2];
    state_[2] = state_[1];
    state_[1] = state_[0];
    return next;
}

void Rng::seed(u32 s)
{
    state_[0] = 0U;
    state_[1] = static_cast<u8>((s & 0xFFU) ^ 0x55U);
    state_[2] = static_cast<u8>(((s >> 8) & 0xFFU) ^ 0x55U);
    state_[3] = static_cast<u8>(((s >> 16) & 0xFFU) ^ 0x55U);
    state_[4] = static_cast<u8>(((s >> 24) & 0xFFU) ^ 0x55U);
    state_[5] = 0U;

    for (int i = 0; i < 200; i++) {
        (void)next_byte();
    }
}

u16 Rng::range(u16 max)
{
    return static_cast<u16>((static_cast<u16>(next_byte()) * max) >> 8);
}

/* Transitional Wave 3-4 forwarding wrappers (removed in Task 5) */
u8 rng_next_byte(void)
{
    return engine_ctx().rng.next_byte();
}

void rng_seed(u32 seed)
{
    engine_ctx().rng.seed(seed);
}

} // namespace stronghold
