/*
 * OVR_36: Region morale calculation.
 */
#include "strong.h"
#include "globals.h"

/* Computes region morale (0..100) from housing, jobs, and food
 * ratios relative to population, each capped at 200 and averaged /6. */
u8 ovr36_calc_region_morale(u8 reg_idx)
{
    const Region *reg = g_temp_allocs[reg_idx];
    u16 pop;
    u16 housing_pct;
    u16 jobs_pct;
    i16 food_pct;

    pop = reg->population;
    if (pop == 0) {
        return 0;
    }

    housing_pct = (u16)((u32)reg->food_prod * 100UL / (u32)pop);
    if (housing_pct > 200) {
        housing_pct = 200;
    }

    jobs_pct = (u16)((u32)reg->housing * 100UL / (u32)pop);
    if (jobs_pct > 200) {
        jobs_pct = 200;
    }

    food_pct = (i16)((i32)reg->income * 100L / (i32)pop);
    if (food_pct < 0) {
        food_pct = 0;
    }
    if (food_pct > 200) {
        food_pct = 200;
    }

    return (u8)((housing_pct + jobs_pct + (u16)food_pct) / 6U);
}
