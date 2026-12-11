#include "gfx.hpp"

namespace stronghold {

/* 6-byte additive lagged-Fibonacci shift register matching res00.asm. */
static u8 s_rng_state[6];

u8 rng_next_byte(void)
{
    /* Exact 8-bit stc; adc rng_state[1], rng_state[4]; adc rng_state[5] semantics. */
    u16 sum1 = (u16)s_rng_state[1] + (u16)s_rng_state[4] + 1U;
    u16 cf1 = (sum1 > 0xFFU) ? 1U : 0U;
    u16 sum2 = (sum1 & 0xFFU) + (u16)s_rng_state[5] + cf1;
    u8 next = (u8)(sum2 & 0xFFU);

    s_rng_state[0] = next;
    s_rng_state[5] = s_rng_state[4];
    s_rng_state[4] = s_rng_state[3];
    s_rng_state[3] = s_rng_state[2];
    s_rng_state[2] = s_rng_state[1];
    s_rng_state[1] = s_rng_state[0];
    return next;
}

void rng_seed(u32 seed)
{
    int i;

    s_rng_state[0] = 0U;
    s_rng_state[1] = (u8)((seed & 0xFFU) ^ 0x55U);
    s_rng_state[2] = (u8)(((seed >> 8) & 0xFFU) ^ 0x55U);
    s_rng_state[3] = (u8)(((seed >> 16) & 0xFFU) ^ 0x55U);
    s_rng_state[4] = (u8)(((seed >> 24) & 0xFFU) ^ 0x55U);
    s_rng_state[5] = 0U;

    for (i = 0; i < 200; i++) {
        (void)rng_next_byte();
    }
}

} // namespace stronghold
