/*
 * OVR_36: Region morale calculation.
 * Original overlay 36 (seg 0x649f, 311 bytes, 1 function).
 */
#include "strong.h"
#include "globals.h"

/* ------------------------------------------------------------------ *
 * 0000: ovr36_calc_region_morale  (thunk 00)                         *
 * Computes region morale (0..100) from housing, jobs, and food       *
 * ratios relative to population, each capped at 200 and averaged /6. *
 * ------------------------------------------------------------------ */
byte far ovr36_calc_region_morale(byte reg_idx)
{
    word pop;
    word housing_pct;
    word jobs_pct;
    int  food_pct;

    pop = *(word far *)((byte far *)g_temp_allocs[reg_idx] + 0x4D);
    if (pop == 0) {
        return 0;
    }

    housing_pct = (word)((dword)(*(word far *)((byte far *)g_temp_allocs[reg_idx] + 0x4F)) * 100UL / pop);
    if (housing_pct > 200) {
        housing_pct = 200;
    }

    jobs_pct = (word)((dword)(*(word far *)((byte far *)g_temp_allocs[reg_idx] + 0x5B)) * 100UL / pop);
    if (jobs_pct > 200) {
        jobs_pct = 200;
    }

    food_pct = (int)((long)(*(int far *)((byte far *)g_temp_allocs[reg_idx] + 0x54)) * 100L / (long)pop);
    if (food_pct < 0) {
        food_pct = 0;
    }
    if (food_pct > 200) {
        food_pct = 200;
    }

    return (byte)((housing_pct + jobs_pct + (word)food_pct) / 6);
}
