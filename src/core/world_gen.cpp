/*
 * world_gen.cpp: Procedural world/terrain generator, river carving, elevation,
 *                slope passability, and new-game/session reset.
 */
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

namespace {

constexpr i16 kMapW   = 148; /* 0x94 */
constexpr i16 kMapH   = 60;  /* 0x3C */
constexpr i32 kQ12One = 4096;

/* Finalize/mix a 32-bit seed using SplitMix32-style avalanche constants. */
[[nodiscard]] u32 mix_u32(u32 x) noexcept
{
    x ^= x >> 16;
    x *= 0x7FEB352DU;
    x ^= x >> 15;
    x *= 0x846CA68BU;
    x ^= x >> 16;
    return x;
}

/* Deterministic 2D integer lattice hash returning 32 well-mixed bits. */
[[nodiscard]] u32 hash2d_u32(i32 x, i32 y, u32 seed) noexcept
{
    u32 h = seed;
    h ^= static_cast<u32>(x) * 0x9E3779B1U;
    h = (h ^ (h >> 16)) * 0x85EBCA6BU;
    h ^= static_cast<u32>(y) * 0xC2B2AE35U;
    h = (h ^ (h >> 15)) * 0x27D4EB2FU;
    h ^= h >> 16;
    return h;
}

/* Q12 (4096 = 1.0) Hermite smoothstep using 64-bit intermediates to avoid overflow. */
[[nodiscard]] i32 smoothstep_q12(i32 t) noexcept
{
    const i64 t64 = static_cast<i64>(std::clamp<i32>(t, 0, kQ12One));
    return static_cast<i32>((t64 * t64 * (3 * static_cast<i64>(kQ12One) - 2 * t64)) >> 24);
}

/* Q12 2D value noise evaluated at fixed-point coordinates (x_q12, y_q12). */
[[nodiscard]] i32 value_noise_q12(i32 x_q12, i32 y_q12, u32 seed) noexcept
{
    const i32 xi = x_q12 >> 12;
    const i32 yi = y_q12 >> 12;
    const i32 tx = x_q12 & (kQ12One - 1);
    const i32 ty = y_q12 & (kQ12One - 1);

    const i32 v00 = static_cast<i32>((hash2d_u32(xi,     yi,     seed) >> 16) & 4095U);
    const i32 v10 = static_cast<i32>((hash2d_u32(xi + 1, yi,     seed) >> 16) & 4095U);
    const i32 v01 = static_cast<i32>((hash2d_u32(xi,     yi + 1, seed) >> 16) & 4095U);
    const i32 v11 = static_cast<i32>((hash2d_u32(xi + 1, yi + 1, seed) >> 16) & 4095U);

    const i64 sx  = static_cast<i64>(smoothstep_q12(tx));
    const i64 sy  = static_cast<i64>(smoothstep_q12(ty));
    const i64 isx = static_cast<i64>(kQ12One) - sx;
    const i64 isy = static_cast<i64>(kQ12One) - sy;

    const i64 ix0 = (static_cast<i64>(v00) * isx + static_cast<i64>(v10) * sx) >> 12;
    const i64 ix1 = (static_cast<i64>(v01) * isx + static_cast<i64>(v11) * sx) >> 12;
    return static_cast<i32>((ix0 * isy + ix1 * sy) >> 12);
}

/* 4-octave Q12 fractional Brownian motion (fBm) in [0..4095]. */
[[nodiscard]] i32 fbm_q12(i32 x_q12, i32 y_q12, u32 seed) noexcept
{
    i64 sum  = 0;
    i64 norm = 0;
    i32 freq = 1;
    i32 amp  = 2048;

    for (u32 oct = 0U; oct < 4U; oct++) {
        const i32 sample = value_noise_q12(x_q12 * freq, y_q12 * freq,
                                           seed ^ (oct * 0x9E3779B9U));
        sum  += static_cast<i64>(sample) * static_cast<i64>(amp);
        norm += static_cast<i64>(amp);
        freq <<= 1;
        amp  >>= 1;
    }
    return static_cast<i32>(sum / norm);
}

/* Q12 ridged multifractal transform accentuating narrow mountain crests. */
[[nodiscard]] i32 ridge_q12(i32 x_q12, i32 y_q12, u32 seed) noexcept
{
    const i32 f = fbm_q12(x_q12, y_q12, seed);
    i32 diff = 2 * f - kQ12One;
    if (diff < 0) {
        diff = -diff;
    }
    const i64 r = static_cast<i64>(kQ12One - diff);
    return static_cast<i32>((r * r) >> 12);
}

/* Blend a smooth dry plateau around (cx, cy) supporting 4-tile-aligned strongholds. */
void stamp_soft_terrace(std::vector<i32> &hmap, i16 cx, i16 cy) noexcept
{
    i32 sum = 0;
    i32 cnt = 0;
    const i16 px0 = std::max<i16>(0, static_cast<i16>(cx - 2));
    const i16 px1 = std::min<i16>(static_cast<i16>(kMapW - 1), static_cast<i16>(cx + 5));
    const i16 py0 = std::max<i16>(0, cy);
    const i16 py1 = std::min<i16>(static_cast<i16>(kMapH - 1), static_cast<i16>(cy + 1));

    for (i16 y = py0; y <= py1; y++) {
        for (i16 x = px0; x <= px1; x++) {
            sum += hmap[static_cast<size_t>(y) * kMapW + static_cast<size_t>(x)];
            cnt++;
        }
    }
    const i32 target_h = std::clamp<i32>((cnt > 0) ? (sum / cnt) : 16, 12, 42);

    const i16 wx0 = std::max<i16>(0, static_cast<i16>(px0 - 5));
    const i16 wx1 = std::min<i16>(static_cast<i16>(kMapW - 1), static_cast<i16>(px1 + 5));
    const i16 wy0 = std::max<i16>(0, static_cast<i16>(py0 - 5));
    const i16 wy1 = std::min<i16>(static_cast<i16>(kMapH - 1), static_cast<i16>(py1 + 5));

    for (i16 y = wy0; y <= wy1; y++) {
        const i32 dy = (y < py0) ? (py0 - y) : ((y > py1) ? (y - py1) : 0);
        for (i16 x = wx0; x <= wx1; x++) {
            const i32 dx = (x < px0) ? (px0 - x) : ((x > px1) ? (x - px1) : 0);
            const i32 d2 = dx * dx + dy * dy;
            if (d2 >= 25) {
                continue;
            }
            const size_t idx = static_cast<size_t>(y) * kMapW + static_cast<size_t>(x);
            const i32 t = ((25 - d2) * kQ12One) / 25;
            const i64 w = static_cast<i64>(smoothstep_q12(t));
            const i64 cur = static_cast<i64>(hmap[idx]);
            hmap[idx] = static_cast<i32>(cur + (((static_cast<i64>(target_h) - cur) * w) >> 12));
        }
    }
}

/* Pick the driest, gentlest candidate site in a quadrant band and terrace it. */
void stamp_best_terrace(std::vector<i32> &hmap, i16 x_base, i16 x_steps,
                        i16 y_base, i16 y_span, u32 salt, u32 seed) noexcept
{
    i16 best_x = x_base;
    i16 best_y = y_base;
    i32 best_score = -1000000;

    for (i16 k = 0; k < 6; k++) {
        const i16 cx = static_cast<i16>(
            x_base + static_cast<i16>((hash2d_u32(k, 0, seed ^ salt) % static_cast<u32>(x_steps)) * 4U));
        const i16 cy = static_cast<i16>(
            y_base + static_cast<i16>(hash2d_u32(k, 1, seed ^ salt) % static_cast<u32>(y_span)));

        i32 sum = 0;
        i32 dry = 0;
        i32 cnt = 0;
        for (i16 y = cy; y <= cy + 1 && y < kMapH; y++) {
            for (i16 x = static_cast<i16>(std::max<i16>(0, cx - 2)); x <= cx + 5 && x < kMapW; x++) {
                const i32 h = hmap[static_cast<size_t>(y) * kMapW + static_cast<size_t>(x)];
                sum += h;
                if (h > 0) {
                    dry++;
                }
                cnt++;
            }
        }
        const i32 avg = (cnt > 0) ? (sum / cnt) : 0;
        const i32 peak_pen = (avg > 48) ? ((avg - 48) * 10) : 0;
        const i32 score = dry * 100 - peak_pen - ((avg < 8) ? 200 : 0);
        if (score > best_score) {
            best_score = score;
            best_x = cx;
            best_y = cy;
        }
    }
    stamp_soft_terrace(hmap, best_x, best_y);
}

/* Populate WorldMap elevations using pure-integer Q12 fractal noise and ridges. */
void generate_fractal_heightfield(WorldMap &map, u32 seed)
{
    constexpr size_t kTotal = static_cast<size_t>(kMapW) * static_cast<size_t>(kMapH);
    std::vector<i32> raw(kTotal, 0);

    for (i16 y = 0; y < kMapH; y++) {
        for (i16 x = 0; x < kMapW; x++) {
            const i32 continent = fbm_q12(x * 112, y * 112, seed);
            const i32 base      = fbm_q12(x * 192 + 11731, y * 192 + 23497, seed ^ 0x517CC1B7U);
            const i32 ridge     = ridge_q12(x * 128 + 31091, y * 128 + 17443, seed ^ 0xA5A55A5AU);

            i32 ridge_sharp = static_cast<i32>(std::clamp<i64>(
                (static_cast<i64>(ridge - 1350) * static_cast<i64>(kQ12One)) / 2746,
                0, kQ12One));
            ridge_sharp = static_cast<i32>((static_cast<i64>(ridge_sharp) * ridge_sharp) >> 12);

            const i32 belt_src = continent + ((base - 2048) / 3);
            const i32 belt_w   = std::clamp<i32>((belt_src - 1900) * 3, 0, kQ12One);
            const i32 mountain = static_cast<i32>((static_cast<i64>(ridge_sharp) * belt_w) >> 12);

            const i32 c_off = continent - 2048;
            const i32 b_off = base - 2048;
            raw[static_cast<size_t>(y) * kMapW + static_cast<size_t>(x)] =
                2048 + c_off * 2 + b_off + mountain * 2;
        }
    }

    /* Calibrate sea level to ~17% pre-river and 97th percentile uplands to ~84 (peaks up to ~115) */
    std::vector<i32> sorted = raw;
    const size_t sea_idx = (kTotal * 17U) / 100U;
    const size_t p97_idx = (kTotal * 97U) / 100U;
    std::nth_element(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(sea_idx), sorted.end());
    const i32 sea_q12 = sorted[sea_idx];
    std::nth_element(sorted.begin() + static_cast<std::ptrdiff_t>(sea_idx) + 1,
                     sorted.begin() + static_cast<std::ptrdiff_t>(p97_idx), sorted.end());
    const i32 p97_q12 = sorted[p97_idx];
    const i64 span    = std::max<i64>(static_cast<i64>(p97_q12) - static_cast<i64>(sea_q12), 2048);

    std::vector<i32> hmap(kTotal, 0);
    for (size_t i = 0U; i < kTotal; i++) {
        if (raw[i] <= sea_q12) {
            hmap[i] = 0;
            continue;
        }
        i32 h = 1 + static_cast<i32>((static_cast<i64>(raw[i] - sea_q12) * 83) / span);
        if (h > 88) {
            h = 88 + ((h - 88) >> 1);
        }
        /* Gentle continuous terrace compression across low meadows (6..28 -> 6..20) */
        if (h > 6 && h <= 28) {
            h = 6 + (((h - 6) * 2) / 3);
        } else if (h > 28 && h <= 46) {
            h = 20 + (((h - 28) * 13) / 9);
        }
        hmap[i] = std::clamp<i32>(h, 0, 127);
    }

    /* Smooth dry-land floor around initial camera spawn (72, 30) */
    for (i16 y = 18; y <= 42; y++) {
        const i32 dy = y - 30;
        for (i16 x = 60; x <= 84; x++) {
            const i32 dx = x - 72;
            const i32 d2 = dx * dx + dy * dy;
            if (d2 >= 144) {
                continue;
            }
            const size_t idx = static_cast<size_t>(y) * kMapW + static_cast<size_t>(x);
            const i32 floor_h = ((144 - d2) * 20) / 144;
            if (hmap[idx] < floor_h) {
                hmap[idx] = floor_h;
            }
            if (d2 <= 36 && hmap[idx] > 36) {
                hmap[idx] = 36 + ((hmap[idx] - 36) * d2) / 36;
            }
        }
    }
    stamp_soft_terrace(hmap, 72, 30);

    /* Organic 4-tile-aligned buildable terraces across all 4 quadrants (inner + outer) */
    for (i32 q = 0; q < 4; q++) {
        const i16 ox_base = ((q & 1) != 0) ? 116 : 12;
        const i16 oy_base = ((q & 2) != 0) ? 40 : 6;
        stamp_best_terrace(hmap, ox_base, 6, oy_base, 10, static_cast<u32>(q) * 0x10101U + 1U, seed);

        const i16 ix_base = ((q & 1) != 0) ? 84 : 40;
        const i16 iy_base = ((q & 2) != 0) ? 34 : 14;
        stamp_best_terrace(hmap, ix_base, 6, iy_base, 10, static_cast<u32>(q) * 0x10101U + 2U, seed);
    }

    for (i16 y = 0; y < kMapH; y++) {
        for (i16 x = 0; x < kMapW; x++) {
            const i32 h = std::clamp<i32>(hmap[static_cast<size_t>(y) * kMapW + static_cast<size_t>(x)], 0, 127);
            map.set_elev(x, y, static_cast<i8>(h));
        }
    }
}

} // namespace

/* Mark water triangle bits (1 and 2) in world.map across full map */
void WorldGenerator::mark_water_tris()
{
    WorldMap &map = engine_.world_mut().map;

    for (i16 y = 0; y < kMapH - 1; y++) {
        for (i16 x = 0; x < kMapW - 1; x++) {
            u16 &flag = map.flags_mut(x, y);
            const i8 e00 = map.elev(x, y);
            const i8 e10 = map.elev(static_cast<i16>(x + 1), y);
            const i8 e01 = map.elev(x, static_cast<i16>(y + 1));
            const i8 e11 = map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1));

            if ((flag & 4U) == 0U) {
                if (e00 == 0 && e11 == 0 && e01 == 0) {
                    flag |= 1U;
                }
                if (e00 == 0 && e11 == 0 && e10 == 0) {
                    flag |= 2U;
                }
            } else {
                if (e01 == 0 && e10 == 0 && e00 == 0) {
                    flag |= 1U;
                }
                if (e01 == 0 && e10 == 0 && e11 == 0) {
                    flag |= 2U;
                }
            }
        }
    }
}

/* Procedural heightmap, river carving, forest & rock placement */
void WorldGenerator::generate_map()
{
    WorldState &world = engine_.world_mut();
    WorldMap &map = world.map;
    i16 x, y, elev, r;
    i16 d1, d2;
    u16 obj_id;
    u8 tile_type;

    map.clear_flags_and_objs();

    if (engine_.config().sota_terrain_3d != 0U && engine_.config().suppress_msgs == 0U) {
        const u32 s_hi = static_cast<u32>(engine_.rand_range(0x7FFF));
        const u32 s_lo = static_cast<u32>(engine_.rand_range(0x7FFF));
        const u32 seed = mix_u32((s_hi << 16) ^ s_lo ^ 0x9E3779B9U);
        generate_fractal_heightfield(map, seed);
    } else {
        i8 drift[kMapW];
        i8 cur_drift = 0;
        i16 slope, jitter;

        for (x = 0; x < kMapW; x++) {
            if (engine_.rand_range(10) == 0) {
                cur_drift = static_cast<i8>(cur_drift + static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                if (cur_drift < -1) cur_drift = -1;
                if (cur_drift >  1) cur_drift =  1;
            }
            if (x == 0 || x == kMapW - 1) {
                cur_drift = 0;
            }
            drift[x] = cur_drift;
        }

        elev  = 0;
        slope = 0;

        for (y = 0; y < kMapH; y++) {
            if ((y & 1) == 0) {
                for (x = 0; x < kMapW; x++) {
                    elev = 0;
                    if (x != 0) {
                        elev = map.elev(static_cast<i16>(x - 1), y);
                    }
                    if (y != 0) {
                        /* Preserve classic 1993 linear-row wrap when drift[0] == -1 or drift[kMapW-1] == +1 */
                        const i32 lin = static_cast<i32>(y - 1) * kMapW + x + drift[x];
                        elev = static_cast<i16>(elev + map.elev(static_cast<i16>(lin % kMapW),
                                                                static_cast<i16>(lin / kMapW)));
                    }
                    elev >>= 1;

                    if (x != 0 && drift[x - 1] != drift[x]) {
                        r = static_cast<i16>(engine_.rand_range(8));
                        if (r == 1) drift[x] = drift[x - 1];
                        else if (r == 2) drift[x - 1] = drift[x];
                    }

                    if (engine_.rand_range(16) == 0) {
                        if (x != 0) {
                            cur_drift = static_cast<i8>(drift[x - 1] + static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                            if (cur_drift < -1) cur_drift = -1;
                            if (cur_drift >  1) cur_drift =  1;
                            drift[x] = cur_drift;
                        }
                        if      (elev <  1) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(9))  - 2);
                        else if (elev < 22) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(8))  - 5);
                        else if (elev < 43) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(16)) - 8);
                        else if (elev < 65) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(11)) - 5);
                        else if (elev < 86) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(8))  - 4);
                        else                slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(17)) - 8);
                    }

                    if      (elev <  1) jitter = 11;
                    else if (elev < 22) jitter = 5;
                    else if (elev < 43) jitter = 15;
                    else if (elev < 65) jitter = 5;
                    else if (elev < 86) jitter = 19;
                    else                jitter = 9;

                    elev = static_cast<i16>(slope + elev + (static_cast<i16>(engine_.rand_range(jitter)) - (jitter >> 1)) + 1);
                    if (elev < -35) {
                        elev  = -35;
                        slope = static_cast<i16>(std::abs(slope));
                    }
                    if (elev > 127) {
                        elev  = 127;
                        slope = static_cast<i16>(-std::abs(slope));
                    }
                    map.set_elev(x, y, static_cast<i8>(elev));
                }
            } else {
                for (x = kMapW - 1; x >= 0; x--) {
                    elev = 0;
                    if (x != kMapW - 1) {
                        elev = map.elev(static_cast<i16>(x + 1), y);
                    }
                    if (y != 0) {
                        /* Preserve classic 1993 linear-row wrap when drift[0] == -1 or drift[kMapW-1] == +1 */
                        const i32 lin = static_cast<i32>(y - 1) * kMapW + x + drift[x];
                        elev = static_cast<i16>(elev + map.elev(static_cast<i16>(lin % kMapW),
                                                                static_cast<i16>(lin / kMapW)));
                    }
                    elev >>= 1;

                    if (x != kMapW - 1 && drift[x + 1] != drift[x]) {
                        r = static_cast<i16>(engine_.rand_range(16));
                        if (r == 1) drift[x] = drift[x + 1];
                        else if (r == 2) drift[x + 1] = drift[x];
                    }

                    if (engine_.rand_range(16) == 0) {
                        if (x != kMapW - 1) {
                            cur_drift = static_cast<i8>(drift[x + 1] + static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                            if (cur_drift < -1) cur_drift = -1;
                            if (cur_drift >  1) cur_drift =  1;
                            drift[x] = cur_drift;
                        }
                        if      (elev <  1) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(9))  - 2);
                        else if (elev < 22) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(8))  - 5);
                        else if (elev < 43) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(16)) - 8);
                        else if (elev < 65) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(11)) - 5);
                        else if (elev < 86) slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(8))  - 4);
                        else                slope = static_cast<i16>(static_cast<i16>(engine_.rand_range(17)) - 8);
                    }

                    if      (elev <  1) jitter = 11;
                    else if (elev < 22) jitter = 5;
                    else if (elev < 43) jitter = 15;
                    else if (elev < 65) jitter = 5;
                    else if (elev < 86) jitter = 19;
                    else                jitter = 9;

                    elev = static_cast<i16>(slope + elev + (static_cast<i16>(engine_.rand_range(jitter)) - (jitter >> 1)) + 1);
                    if (elev < -127) {
                        elev  = -127;
                        slope = static_cast<i16>(std::abs(slope));
                    }
                    if (elev > 127) {
                        elev  = 127;
                        slope = static_cast<i16>(-std::abs(slope));
                    }
                    map.set_elev(x, y, static_cast<i8>(elev));
                }
            }
        }
    }

    /* Clamp negatives to sea level (0) and choose triangle split diagonal */
    for (y = 0; y < kMapH; y++) {
        for (x = 0; x < kMapW; x++) {
            if (map.elev(x, y) < 0) {
                map.set_elev(x, y, 0);
            }
            if (x != kMapW - 1 && y != kMapH - 1) {
                d1 = static_cast<i16>(std::abs(static_cast<int>(map.elev(x, static_cast<i16>(y + 1))) -
                                               static_cast<int>(map.elev(static_cast<i16>(x + 1), y))));
                d2 = static_cast<i16>(std::abs(static_cast<int>(map.elev(x, y)) -
                                               static_cast<int>(map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)))));
                if (d1 < d2) {
                    map.flags_mut(x, y) |= 4U;
                }
            }
        }
    }

    mark_water_tris();
    carve_rivers();
    mark_water_tris();

    /* Scatter trees (0x3d..0x42) and rocks/features (0x67..0x6f) by elevation */
    for (y = 0; y < kMapH - 1; y++) {
        for (x = 0; x < kMapW - 1; x++) {
            if (map.elev(x, y) != 0 &&
                map.elev(static_cast<i16>(x + 1), y) != 0 &&
                map.elev(x, static_cast<i16>(y + 1)) != 0 &&
                map.water_mask(x, y) == 0U) {
                elev = map.elev(x, y);
                if (elev > 0x6A) {
                    r = static_cast<i16>(engine_.rand_range(4));
                    if ((r == 2 || r == 3) && map.is_flat(x, y, &world.flat_fail_reason)) {
                        map.set_obj(x, y, static_cast<u16>(engine_.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x55) {
                    r = static_cast<i16>(engine_.rand_range(4));
                    if (r == 1 && map.is_flat(x, y, &world.flat_fail_reason)) {
                        if (engine_.rand_range(2) == 0) {
                            map.set_obj(x, y, static_cast<u16>(engine_.rand_range(6) + 0x3D));
                        } else {
                            map.set_obj(x, y, static_cast<u16>(engine_.rand_range(9) + 0x67));
                        }
                    } else if (r == 3 && map.is_flat(x, y, &world.flat_fail_reason)) {
                        map.set_obj(x, y, static_cast<u16>(engine_.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x3F) {
                    if (engine_.rand_range(4) == 3 && map.is_flat(x, y, &world.flat_fail_reason) &&
                        engine_.rand_range(2) != 0) {
                        map.set_obj(x, y, static_cast<u16>(engine_.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x2A) {
                    r = static_cast<i16>(engine_.rand_range(4));
                    if (r == 1) {
                        map.set_obj(x, y, static_cast<u16>(engine_.rand_range(6) + 0x3D));
                    } else if (r == 3 && map.is_flat(x, y, &world.flat_fail_reason)) {
                        map.set_obj(x, y, static_cast<u16>(engine_.rand_range(9) + 0x67));
                    }
                } else if (elev > 0x15) {
                    switch (engine_.rand_range(4)) {
                        case 0:
                        case 1:
                        case 2:
                        case 3:
                            map.set_obj(x, y, static_cast<u16>(engine_.rand_range(6) + 0x3D));
                            break;
                    }
                } else {
                    r = static_cast<i16>(engine_.rand_range(4));
                    if (r == 2) {
                        map.set_obj(x, y, static_cast<u16>(engine_.rand_range(6) + 0x3D));
                    } else if (r == 3 && map.is_flat(x, y, &world.flat_fail_reason) && engine_.rand_range(2) == 0) {
                        map.set_obj(x, y, static_cast<u16>(engine_.rand_range(9) + 0x67));
                    }
                }
            }
        }
    }

    /* Place 2-tile ridge/cliff formations (0x92..0x96) */
    for (y = 1; y < kMapH - 2; y++) {
        for (x = 1; x < kMapW - 2; x++) {
            const i8 e_cur = map.elev(x, y);
            const i8 e_r   = map.elev(static_cast<i16>(x + 1), y);
            if (engine_.rand_range(2) == 0 &&
                map.elev(static_cast<i16>(x - 1), y) != 0 &&
                map.elev(static_cast<i16>(x - 1), static_cast<i16>(y + 1)) != 0 &&
                e_cur != 0 &&
                map.elev(x, static_cast<i16>(y + 1)) != 0 &&
                e_r != 0 &&
                map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) != 0 &&
                e_cur <= e_r &&
                e_cur <= map.elev(static_cast<i16>(x - 1), y) &&
                e_cur <= map.elev(x, static_cast<i16>(y - 1)) &&
                e_r <= map.elev(static_cast<i16>(x + 1), static_cast<i16>(y - 1)) &&
                e_cur <= map.elev(x, static_cast<i16>(y + 1)) &&
                e_r <= map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) &&
                map.water_mask(x, y) == 0U &&
                map.water_mask(static_cast<i16>(x - 1), y) == 0U &&
                map.tile_slope_class(x, y) == 2U) {
                obj_id = (x >= 2) ? map.obj(static_cast<i16>(x - 2), y) : 0U;
                tile_type = world.tile_defs[obj_id].bldg_id;
                if (kBldgDefs[tile_type].width_tiles < 2 &&
                    map.tile_slope_class(x, y) < 3U) {
                    map.set_obj(static_cast<i16>(x - 1), y, static_cast<u16>(engine_.rand_range(5) + 0x92));
                    map.set_obj(x, y, 0U);
                }
            }
        }
    }

    mark_slopes();
    map.bump_terrain_generation();
}

/* Initialize first 248 (0xf8) base tile definitions (9 bytes each) */
void WorldGenerator::init_tile_defs()
{
    engine_.world_mut().init_tile_defs();
}

/* Reset active unit count to 0 */
void WorldGenerator::clear_units()
{
    engine_.world_mut().clear_units();
}

/* Purge audio, reset session world state, and notify UI/render to free temp buffers */
void WorldGenerator::reset_session()
{
    engine_.events().on_audio_purge();
    engine_.world_mut().reset_session();
    engine_.config_mut().capitalize_buf[0] = '\0';
    engine_.flush_temp_strings();
    engine_.events().on_session_reset();
}

/* Reset all kingdom/world state and generate a new map */
void WorldGenerator::new_game()
{
    WorldState &world   = engine_.world_mut();
    BattleScene &battle = engine_.battle_mut();
    EngineConfig &cfg   = engine_.config_mut();

    world.tile_def_count = 0xF8;
    init_tile_defs();
    battle.view_ents_synced = 0;
    reset_session();

    world.region_count       = 0;
    world.player_party_count = 0;
    world.max_party_members  = 5;
    world.pending_place_reg  = 0;
    world.build_queue_count  = 0;
    world.ai_tick_timer      = 0;
    world.season_tick_timer  = 0;
    world.econ_tick_timer    = 0;
    world.sim_tick_count     = 0UL;
    world.enemy_wave         = 0;

    world.season_idx = static_cast<u8>(engine_.rand_range(4) * 3);
    if (cfg.suppress_msgs == 0) {
        world.river_count = static_cast<u8>(engine_.rand_range(40));
    } else {
        world.season_idx  = 0;
        world.river_count = 20;
    }

    generate_map();
    engine_.orders().clear_all();
    clear_units();
    engine_.battle_sim().reset_world_sim();

    world.map_seed_y        = 0x48;
    world.map_seed_x        = 0x1E;
    world.game_in_progress  = 1;
    world.lord_roll_seed    = 0UL;
    world.game_day          = 0;
    std::memset(world.enemy_tier_defeated.data(), 0, 2);
    world.growth_promotions = 0;
    world.enemies_defeated  = 0;
    world.victory_recorded  = 0;
    world.player_bldg_count = 0;
    world.common_fund       = 0L;
    cfg.hud_dirty           = 0;
    world.cur_season        = 0;
    world.season_day        = 0;

    if (world.difficulty > 2) {
        world.monster_threat = 2;
    }
    world.game_year     = 0;
    world.outpost_count = 0;
    world.events_dirty  = 0;

    engine_.kingdom().reset_party_flags();
    engine_.events().on_world_loaded();
}

/* Check if stepping into (x, y) from dir avoids touching existing water */
i16 WorldGenerator::river_dir_clear(i16 x, i16 y, u8 dir) const
{
    const WorldMap &map = engine_.world().map;
    for (u8 d = 0; d < 4; d++) {
        if (d != static_cast<u8>(dir ^ 2U) &&
            map.water_mask(static_cast<i16>(x + kDirDx[d]), static_cast<i16>(y + kDirDy[d])) != 0U) {
            return 0;
        }
    }
    return 1;
}

/* Choose next downhill direction for river carving */
u8 WorldGenerator::pick_river_dir(i16 x, i16 y, char prev_dir, u8 *turn_dir, u8 *turn_cnt)
{
    const WorldMap &map = engine_.world().map;
    u16 best_clean_elev, best_any_elev, cand_elev;
    u8 best_clean = 0xFF, best_any = 0xFF, any_clean = 0xFF, fallback = 0xFF;
    u8 start_dir, d, turn;

    best_clean_elev = static_cast<u16>(map.quad_elev_sum(x, y) + 20);
    best_any_elev   = best_clean_elev;
    start_dir       = static_cast<u8>(engine_.rand_range(4));
    d               = start_dir;

    do {
        turn = static_cast<u8>((d - static_cast<u8>(prev_dir)) & 3U);
        if (turn != 2 && (*turn_cnt < 2 || *turn_dir != turn)) {
            fallback  = d;
            cand_elev = static_cast<u16>(map.quad_elev_sum(static_cast<i16>(x + kDirDx[d]),
                                                           static_cast<i16>(y + kDirDy[d])));
            if (cand_elev <= best_any_elev) {
                best_any      = d;
                best_any_elev = cand_elev;
            }
            if (river_dir_clear(static_cast<i16>(x + kDirDx[d]), static_cast<i16>(y + kDirDy[d]), d)) {
                any_clean = d;
                if (cand_elev <= best_clean_elev) {
                    best_clean      = d;
                    best_clean_elev = cand_elev;
                }
            }
        }
        d = static_cast<u8>((d + 1U) & 3U);
    } while (d != start_dir);

    if      (best_clean != 0xFF) d = best_clean;
    else if (any_clean  != 0xFF) d = any_clean;
    else if (best_any   != 0xFF) d = best_any;
    else                         d = fallback;

    turn = static_cast<u8>((d - static_cast<u8>(prev_dir)) & 3U);
    if (turn != 0) {
        if (*turn_dir == turn) {
            (*turn_cnt)++;
        } else {
            *turn_cnt = 0;
            *turn_dir = turn;
        }
    }
    return d;
}

/* Mark water triangle flags for a single tile (x, y) */
void WorldGenerator::mark_water_cell(i16 x, i16 y)
{
    WorldMap &map = engine_.world_mut().map;

    if (x < 0 || x >= kMapW - 1 || y < 0 || y >= kMapH - 1) {
        return;
    }

    u16 &flag = map.flags_mut(x, y);
    const i8 e00 = map.elev(x, y);
    const i8 e10 = map.elev(static_cast<i16>(x + 1), y);
    const i8 e01 = map.elev(x, static_cast<i16>(y + 1));
    const i8 e11 = map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1));

    if ((flag & 4U) == 0U) {
        if (e00 == 0 && e11 == 0 && e01 == 0) {
            flag |= 1U;
        }
        if (e00 == 0 && e11 == 0 && e10 == 0) {
            flag |= 2U;
        }
    } else {
        if (e01 == 0 && e10 == 0 && e00 == 0) {
            flag |= 1U;
        }
        if (e01 == 0 && e10 == 0 && e11 == 0) {
            flag |= 2U;
        }
    }
}

/* Carve world.river_count rivers downhill toward the sea */
void WorldGenerator::carve_rivers()
{
    static constexpr u8 river_bits[16] = { 3, 6, 0, 1, 5, 3, 1, 0, 0, 2, 3, 5, 2, 0, 6, 3 };
    static constexpr u8 corner_lut[8]  = { 0, 1, 1, 2, 2, 3, 3, 0 };
    WorldState &world = engine_.world_mut();
    WorldMap &map = world.map;

    for (i16 r = 0; r < static_cast<i16>(world.river_count); r++) {
        i16 x = static_cast<i16>(engine_.rand_range(kMapW - 1));
        i16 y = static_cast<i16>(engine_.rand_range(kMapH - 1));

        u8 min_e = 100;
        u8 e1;
        e1 = map.elev_u8(x, y);                                                   if (e1 < min_e) min_e = e1;
        e1 = map.elev_u8(static_cast<i16>(x + 1), y);                             if (e1 < min_e) min_e = e1;
        e1 = map.elev_u8(x, static_cast<i16>(y + 1));                             if (e1 < min_e) min_e = e1;
        e1 = map.elev_u8(static_cast<i16>(x + 1), static_cast<i16>(y + 1));       if (e1 < min_e) min_e = e1;

        map.set_elev(x, y, static_cast<i8>(min_e));
        map.set_elev(static_cast<i16>(x + 1), y, static_cast<i8>(min_e));
        map.set_elev(x, static_cast<i16>(y + 1), static_cast<i8>(min_e));
        map.set_elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1), static_cast<i8>(min_e));

        if (min_e == 0) {
            mark_water_cell(x, y);
            mark_water_cell(static_cast<i16>(x - 1), y);
            mark_water_cell(static_cast<i16>(x + 1), y);
            mark_water_cell(x, static_cast<i16>(y - 1));
            mark_water_cell(x, static_cast<i16>(y + 1));
        }

        u8 turn_dir = 0;
        u8 turn_cnt = 0;
        u8 cur_dir  = static_cast<u8>(engine_.rand_range(4));

        while (x >= 0 && x < kMapW - 1 && y >= 0 && y < kMapH - 1) {
            if (map.elev(x, y) == 0 &&
                map.elev(static_cast<i16>(x + 1), y) == 0 &&
                map.elev(x, static_cast<i16>(y + 1)) == 0 &&
                map.elev(static_cast<i16>(x + 1), static_cast<i16>(y + 1)) == 0) {
                break;
            }
            if ((map.flags(x, y) & 3U) == 3U) {
                break;
            }
            if ((map.flags(x, y) & 3U) != 0U) {
                map.flags_mut(x, y) |= 3U;
            }

            u8 next_dir = pick_river_dir(x, y, static_cast<char>(cur_dir), &turn_dir, &turn_cnt);
            if (next_dir == 0xFF || cur_dir == static_cast<u8>(next_dir ^ 2U) ||
                river_bits[static_cast<u16>(cur_dir) * 4U + static_cast<u16>(next_dir)] == 0) {
                break;
            }

            map.flags_mut(x, y) &= 0xFFFBU;
            map.flags_mut(x, y) |=
                static_cast<u16>(river_bits[static_cast<u16>(cur_dir) * 4U + static_cast<u16>(next_dir)]);

            e1 = map.elev_u8(static_cast<i16>(x + (corner_lut[cur_dir * 2] & 1U)),
                             static_cast<i16>(y + (corner_lut[cur_dir * 2] >> 1)));
            u8 e2 = map.elev_u8(static_cast<i16>(x + (corner_lut[cur_dir * 2 + 1] & 1U)),
                                static_cast<i16>(y + (corner_lut[cur_dir * 2 + 1] >> 1)));
            if (e1 < min_e) min_e = e1;
            if (e2 < min_e) min_e = e2;

            map.set_elev(static_cast<i16>(x + (corner_lut[next_dir * 2] & 1U)),
                         static_cast<i16>(y + (corner_lut[next_dir * 2] >> 1)), static_cast<i8>(min_e));
            map.set_elev(static_cast<i16>(x + (corner_lut[next_dir * 2 + 1] & 1U)),
                         static_cast<i16>(y + (corner_lut[next_dir * 2 + 1] >> 1)), static_cast<i8>(min_e));

            if (min_e == 0) {
                mark_water_cell(x, y);
                mark_water_cell(static_cast<i16>(x - 1), y);
                mark_water_cell(static_cast<i16>(x + 1), y);
                mark_water_cell(x, static_cast<i16>(y - 1));
                mark_water_cell(x, static_cast<i16>(y + 1));
            }

            x = static_cast<i16>(x + kDirDx[next_dir]);
            y = static_cast<i16>(y + kDirDy[next_dir]);
            cur_dir = next_dir;
        }
    }
}

/* Precompute steep-slope impassability bits (bits 4..7) in world.map */
void WorldGenerator::mark_slopes()
{
    WorldMap &map = engine_.world_mut().map;

    for (i16 x = 0; x < kMapW; x++) {
        for (i16 y = 0; y < kMapH; y++) {
            for (u8 d = 0; d < 4; d++) {
                if (engine_.construction().edge_steep(x, y, d) != 0) {
                    map.flags_mut(x, y) |= static_cast<u16>(0x10U << d);
                }
            }
        }
    }
}

/* Strip spaces and lowercase answer string in-place */
void WorldGenerator::normalize_answer(char *str) noexcept
{
    if (str == nullptr) {
        return;
    }
    i16 w = 0;
    for (i16 r = 0; str[r] != '\0'; r++) {
        if (str[r] != ' ') {
            str[w++] = static_cast<char>(std::tolower(static_cast<unsigned char>(str[r])));
        }
    }
    str[w] = '\0';
}

} // namespace stronghold
