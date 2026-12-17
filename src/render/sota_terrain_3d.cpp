/*
 * sota_terrain_3d.cpp: Tier-2 SOTA 320x200 True-Color triangulated 3D terrain,
 * 32-bit Z-buffer, optical sea/inland-river water, and Z-buffered sprite engine.
 *
 * Strictly Tier-2 (RENDER_CPPFLAGS): zero ui/ or platform-backend headers.
 */
#include "sota_terrain_3d.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>

#include "data_tables.hpp"
#include "endian.hpp"
#include "gfx.hpp"

namespace stronghold {

namespace {

constexpr i16   kFbWidth     = 320;
constexpr i16   kFbHeight    = 200;
constexpr float kTwoPi       = 6.28318530717958647692f;
constexpr float kNearPlaneZ  = 0.08f;
constexpr float kSunRawX     = -0.68f;
constexpr float kSunRawY     = 0.52f;
constexpr float kSunRawZ     = 0.50f;
constexpr float kSunInvLen   = 1.0043475f; /* 1 / sqrt(0.68^2 + 0.52^2 + 0.50^2) */
constexpr float kSunDirX     = kSunRawX * kSunInvLen;
constexpr float kSunDirY     = kSunRawY * kSunInvLen;
constexpr float kSunDirZ     = kSunRawZ * kSunInvLen;

constexpr i16   kHalfGridW   = static_cast<i16>(WorldMap::kWidth * 2 - 1);  /* 295 (0.5-tile step) */
constexpr i16   kHalfGridH   = static_cast<i16>(WorldMap::kHeight * 2 - 1); /* 119 (0.5-tile step) */

struct Color3f {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

struct MeshVert {
    float cam_x  = 0.0f;
    float cam_y  = 0.0f;
    float cam_z  = 0.0f;
    float wx     = 0.0f;
    float wy     = 0.0f;
    float wz     = 0.0f;
    float r      = 0.0f;
    float g      = 0.0f;
    float b      = 0.0f;
    float shadow = 1.0f;
};

struct SpanVert {
    float sx     = 0.0f;
    float sy     = 0.0f;
    float cz     = 1.0f;
    float wy     = 0.0f;
    float r      = 0.0f;
    float g      = 0.0f;
    float b      = 0.0f;
    float u      = 0.0f;
    float v      = 0.0f;
    float shadow = 1.0f;
};

struct SeasonPalette {
    Color3f grass_low;
    Color3f grass_mid;
    Color3f clover;
    Color3f upland;
    Color3f rock_dark;
    Color3f rock_mid;
    Color3f rock_light;
    Color3f snow;
    Color3f fog;
    Color3f sky_top;
    Color3f sky_horizon;
    Color3f sky_reflect;
    Color3f water_deep_sea;
    Color3f water_deep_river;
};

inline float clampf(float v, float lo, float hi) noexcept
{
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float lerpf(float a, float b, float t) noexcept
{
    return a + (b - a) * t;
}

inline i32 fast_floor_i32(float x) noexcept
{
    const i32 i = static_cast<i32>(x);
    return (x < static_cast<float>(i)) ? (i - 1) : i;
}

inline i32 fast_ceil_i32(float x) noexcept
{
    const i32 i = static_cast<i32>(x);
    return (x > static_cast<float>(i)) ? (i + 1) : i;
}

inline i32 fast_round_i32(float x) noexcept
{
    return static_cast<i32>((x >= 0.0f) ? (x + 0.5f) : (x - 0.5f));
}

inline Color3f lerp_col(const Color3f &a, const Color3f &b, float t) noexcept
{
    return { lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t) };
}

inline u32 pack_rgb32(float r, float g, float b) noexcept
{
    const i32 ri = static_cast<i32>(clampf(r, 0.0f, 255.0f) + 0.5f);
    const i32 gi = static_cast<i32>(clampf(g, 0.0f, 255.0f) + 0.5f);
    const i32 bi = static_cast<i32>(clampf(b, 0.0f, 255.0f) + 0.5f);
    return (static_cast<u32>(ri) << 16) | (static_cast<u32>(gi) << 8) | static_cast<u32>(bi);
}

inline const std::array<float, 257> &sin_lut() noexcept
{
    static const std::array<float, 257> kLut = []() {
        std::array<float, 257> t{};
        for (size_t i = 0U; i < 257U; i++) {
            t[i] = std::sin(static_cast<float>(i) * (kTwoPi / 256.0f));
        }
        return t;
    }();
    return kLut;
}

inline float fast_sin_lut(float rad) noexcept
{
    /* Fast branchless integer-indexed sine LUT (avoids x87 FLDCW std::floor stall) */
    const float scaled = rad * (256.0f / kTwoPi) + 65536.0f;
    const i32 i = static_cast<i32>(scaled);
    const float frac = scaled - static_cast<float>(i);
    const u32 idx = static_cast<u32>(i) & 255U;
    const auto &lut = sin_lut();
    return lut[idx] + (lut[idx + 1U] - lut[idx]) * frac;
}

inline const std::array<i8, 4096> &grain_lut() noexcept
{
    static const std::array<i8, 4096> kGrain = []() {
        std::array<i8, 4096> t{};
        for (int z = 0; z < 64; z++) {
            for (int x = 0; x < 64; x++) {
                u32 h = static_cast<u32>(x) * 0x9E3779B1U ^ static_cast<u32>(z) * 0x85EBCA6BU;
                h = (h ^ (h >> 15)) * 0x27D4EB2FU;
                h ^= h >> 16;
                const i32 v = static_cast<i32>(h & 15U) - 7;
                t[static_cast<size_t>((z << 6) | x)] = static_cast<i8>(v);
            }
        }
        return t;
    }();
    return kGrain;
}

inline float fast_exp_neg(float x) noexcept
{
    const float cx = clampf(x, 0.0f, 16.0f);
    const float x2 = cx * cx;
    const float denom = 1.0f + cx + 0.5f * x2 + 0.16666667f * x2 * cx;
    return 1.0f / denom;
}

inline float fast_inv_sqrt(float x) noexcept
{
    if (x <= 1e-12f) {
        return 0.0f;
    }
    const u32 bits = std::bit_cast<u32>(x);
    float y = std::bit_cast<float>(0x5F3759DFU - (bits >> 1));
    y = y * (1.5f - 0.5f * x * y * y);
    return y;
}

inline float fast_pow4(float t) noexcept
{
    const float t2 = t * t;
    return t2 * t2;
}

inline float hash2d_01(i32 ix, i32 iz) noexcept
{
    u32 h = static_cast<u32>(ix) * 0x9E3779B1U;
    h ^= static_cast<u32>(iz) * 0x85EBCA6BU;
    h = (h ^ (h >> 15)) * 0x27D4EB2FU;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFU) * (1.0f / 65535.0f);
}

inline float value_noise(float x, float z) noexcept
{
    const i32 ix = fast_floor_i32(x);
    const i32 iz = fast_floor_i32(z);
    const float tx = x - static_cast<float>(ix);
    const float tz = z - static_cast<float>(iz);
    const float sx = tx * tx * (3.0f - 2.0f * tx);
    const float sz = tz * tz * (3.0f - 2.0f * tz);

    const float v00 = hash2d_01(ix,     iz);
    const float v10 = hash2d_01(ix + 1, iz);
    const float v01 = hash2d_01(ix,     iz + 1);
    const float v11 = hash2d_01(ix + 1, iz + 1);

    const float a = v00 + (v10 - v00) * sx;
    const float b = v01 + (v11 - v01) * sx;
    return a + (b - a) * sz;
}

inline float catmull_rom(float p0, float p1, float p2, float p3, float t) noexcept
{
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

SeasonPalette make_season_palette(u8 season) noexcept
{
    if (season == 1U) {
        return {
            { 138.0f, 134.0f,  66.0f }, /* grass_low */
            { 166.0f, 122.0f,  58.0f }, /* grass_mid */
            { 104.0f, 118.0f,  56.0f }, /* clover */
            { 148.0f,  94.0f,  52.0f }, /* upland */
            {  92.0f,  74.0f,  60.0f }, /* rock_dark */
            { 126.0f, 100.0f,  78.0f }, /* rock_mid */
            { 152.0f, 124.0f,  98.0f }, /* rock_light */
            { 222.0f, 224.0f, 232.0f }, /* snow */
            { 188.0f, 174.0f, 158.0f }, /* fog */
            {  72.0f, 108.0f, 175.0f }, /* sky_top */
            { 204.0f, 186.0f, 162.0f }, /* sky_horizon */
            { 174.0f, 164.0f, 154.0f }, /* sky_reflect */
            {  16.0f,  60.0f,  90.0f }, /* water_deep_sea */
            {  24.0f,  76.0f, 106.0f }  /* water_deep_river */
        };
    }
    if (season == 2U) {
        return {
            { 208.0f, 214.0f, 230.0f }, /* grass_low (snow) */
            { 226.0f, 230.0f, 242.0f }, /* grass_mid (sunlit snow) */
            { 186.0f, 198.0f, 220.0f }, /* clover (blue snow shadow) */
            { 142.0f, 134.0f, 132.0f }, /* upland (tundra) */
            {  88.0f,  92.0f, 106.0f }, /* rock_dark (alpine slate, never crushed black) */
            { 118.0f, 120.0f, 134.0f }, /* rock_mid */
            { 152.0f, 156.0f, 168.0f }, /* rock_light */
            { 236.0f, 240.0f, 250.0f }, /* snow */
            { 196.0f, 206.0f, 222.0f }, /* fog */
            {  92.0f, 114.0f, 148.0f }, /* sky_top */
            { 206.0f, 214.0f, 228.0f }, /* sky_horizon */
            { 182.0f, 196.0f, 216.0f }, /* sky_reflect */
            {  24.0f,  58.0f,  88.0f }, /* water_deep_sea */
            {  30.0f,  74.0f, 104.0f }  /* water_deep_river */
        };
    }
    return {
        {  64.0f, 128.0f,  46.0f }, /* grass_low */
        {  94.0f, 148.0f,  54.0f }, /* grass_mid */
        {  50.0f, 108.0f,  42.0f }, /* clover */
        { 126.0f, 136.0f,  68.0f }, /* upland */
        {  92.0f,  78.0f,  66.0f }, /* rock_dark */
        { 128.0f, 108.0f,  86.0f }, /* rock_mid */
        { 150.0f, 132.0f, 106.0f }, /* rock_light */
        { 234.0f, 240.0f, 248.0f }, /* snow */
        { 162.0f, 194.0f, 224.0f }, /* fog */
        {  58.0f, 118.0f, 205.0f }, /* sky_top */
        { 178.0f, 212.0f, 238.0f }, /* sky_horizon */
        { 144.0f, 186.0f, 228.0f }, /* sky_reflect */
        {  14.0f,  58.0f,  94.0f }, /* water_deep_sea */
        {  22.0f,  80.0f, 112.0f }  /* water_deep_river */
    };
}

inline RectBuf clamp_clip_rect(const RectBuf &clip) noexcept
{
    RectBuf out = clip;
    if (out.x1 < 0) out.x1 = 0;
    if (out.y1 < 0) out.y1 = 0;
    if (out.x2 >= kFbWidth)  out.x2 = static_cast<i16>(kFbWidth - 1);
    if (out.y2 >= kFbHeight) out.y2 = static_cast<i16>(kFbHeight - 1);
    return out;
}

inline MeshVert lerp_mesh_vert(const MeshVert &a, const MeshVert &b, float t) noexcept
{
    MeshVert v;
    v.cam_x  = lerpf(a.cam_x,  b.cam_x,  t);
    v.cam_y  = lerpf(a.cam_y,  b.cam_y,  t);
    v.cam_z  = lerpf(a.cam_z,  b.cam_z,  t);
    v.wx     = lerpf(a.wx,     b.wx,     t);
    v.wy     = lerpf(a.wy,     b.wy,     t);
    v.wz     = lerpf(a.wz,     b.wz,     t);
    v.r      = lerpf(a.r,      b.r,      t);
    v.g      = lerpf(a.g,      b.g,      t);
    v.b      = lerpf(a.b,      b.b,      t);
    v.shadow = lerpf(a.shadow, b.shadow, t);
    return v;
}

int clip_tri_near(const MeshVert &v0, const MeshVert &v1, const MeshVert &v2,
                  std::array<MeshVert, 4> &out_poly) noexcept
{
    if (v0.cam_z < kNearPlaneZ && v1.cam_z < kNearPlaneZ && v2.cam_z < kNearPlaneZ) {
        return 0;
    }
    if (v0.cam_z >= kNearPlaneZ && v1.cam_z >= kNearPlaneZ && v2.cam_z >= kNearPlaneZ) {
        out_poly[0] = v0;
        out_poly[1] = v1;
        out_poly[2] = v2;
        return 3;
    }

    const MeshVert *in[3] = { &v0, &v1, &v2 };
    int out_cnt = 0;

    for (int i = 0; i < 3; i++) {
        const MeshVert &cur  = *in[i];
        const MeshVert &prev = *in[(i + 2) % 3];
        const bool cur_in  = (cur.cam_z  >= kNearPlaneZ);
        const bool prev_in = (prev.cam_z >= kNearPlaneZ);

        if (cur_in != prev_in) {
            const float denom = cur.cam_z - prev.cam_z;
            const float t = (std::fabs(denom) > 1e-6f)
                ? clampf((kNearPlaneZ - prev.cam_z) / denom, 0.0f, 1.0f)
                : 0.5f;
            if (out_cnt < 4) {
                out_poly[static_cast<size_t>(out_cnt++)] = lerp_mesh_vert(prev, cur, t);
            }
        }
        if (cur_in && out_cnt < 4) {
            out_poly[static_cast<size_t>(out_cnt++)] = cur;
        }
    }
    return out_cnt;
}

inline Color3f apply_aerial_fog(Color3f col, const Color3f &fog, float wy, float cz) noexcept
{
    const float fog_dist = std::max(0.0f, cz - 3.6f);
    if (fog_dist > 0.0f) {
        const float h_atten = fast_exp_neg(std::max(0.0f, wy) * 0.22f);
        const float fog_k = 0.056f * (0.45f + 0.55f * h_atten);
        const float fog_t = clampf(1.0f - fast_exp_neg(fog_dist * fog_k), 0.0f, 0.78f);
        return lerp_col(col, fog, fog_t);
    }
    return col;
}

inline float sample_grid_bilinear(const std::vector<float> &grid, float fallback,
                                  float wx, float wz) noexcept
{
    if (grid.empty()) {
        return fallback;
    }
    const float cwx = clampf(wx, 0.0f, static_cast<float>(WorldMap::kWidth - 1));
    const float cwz = clampf(wz, 0.0f, static_cast<float>(WorldMap::kHeight - 1));
    const i16 ix = static_cast<i16>(cwx);
    const i16 iz = static_cast<i16>(cwz);
    const i16 ix1 = std::min<i16>(static_cast<i16>(ix + 1), static_cast<i16>(WorldMap::kWidth - 1));
    const i16 iz1 = std::min<i16>(static_cast<i16>(iz + 1), static_cast<i16>(WorldMap::kHeight - 1));
    const float tx = cwx - static_cast<float>(ix);
    const float tz = cwz - static_cast<float>(iz);

    constexpr size_t kW = static_cast<size_t>(WorldMap::kWidth);
    const float v00 = grid[static_cast<size_t>(iz)  * kW + static_cast<size_t>(ix)];
    const float v10 = grid[static_cast<size_t>(iz)  * kW + static_cast<size_t>(ix1)];
    const float v01 = grid[static_cast<size_t>(iz1) * kW + static_cast<size_t>(ix)];
    const float v11 = grid[static_cast<size_t>(iz1) * kW + static_cast<size_t>(ix1)];
    return lerpf(lerpf(v00, v10, tx), lerpf(v01, v11, tx), tz);
}

inline SpanVert lerp_span_vert(const SpanVert &a, const SpanVert &b, float t) noexcept
{
    SpanVert o;
    o.sx     = a.sx     + (b.sx     - a.sx)     * t;
    o.sy     = a.sy     + (b.sy     - a.sy)     * t;
    o.cz     = a.cz     + (b.cz     - a.cz)     * t;
    o.wy     = a.wy     + (b.wy     - a.wy)     * t;
    o.r      = a.r      + (b.r      - a.r)      * t;
    o.g      = a.g      + (b.g      - a.g)      * t;
    o.b      = a.b      + (b.b      - a.b)      * t;
    o.u      = a.u      + (b.u      - a.u)      * t;
    o.v      = a.v      + (b.v      - a.v)      * t;
    o.shadow = a.shadow + (b.shadow - a.shadow) * t;
    return o;
}

/* Front-facing signed screen area (> 0 for top-side CW/screen-space terrain triangles) */
inline float tri_screen_area(const SpanVert &a, const SpanVert &b, const SpanVert &c) noexcept
{
    return (b.sx - a.sx) * (c.sy - a.sy) - (b.sy - a.sy) * (c.sx - a.sx);
}

/* Fast edge-stepped scanline-span Gouraud + micro-grain terrain triangle rasterizer:
 * constant per-triangle horizontal gradients (zero per-scanline division, zero libm ceil/floor). */
void rasterize_terrain_span_tri(const SpanVert &v0, const SpanVert &v1, const SpanVert &v2,
                                const RectBuf &clip, i16 vw,
                                u32 *rgb_fb, float *zbuf, float *ybuf,
                                bool cull_backface) noexcept
{
    const float area = tri_screen_area(v0, v1, v2);
    if (cull_backface) {
        if (area <= 0.05f) {
            return;
        }
    } else if (std::fabs(area) <= 0.05f) {
        return;
    }

    const float min_sx = std::min({ v0.sx, v1.sx, v2.sx });
    const float max_sx = std::max({ v0.sx, v1.sx, v2.sx });
    if (max_sx < static_cast<float>(clip.x1) || min_sx > static_cast<float>(clip.x2 + 1)) {
        return;
    }

    SpanVert top = v0, mid = v1, bot = v2;
    if (mid.sy < top.sy) std::swap(top, mid);
    if (bot.sy < top.sy) std::swap(top, bot);
    if (bot.sy < mid.sy) std::swap(mid, bot);

    const float total_dy = bot.sy - top.sy;
    if (total_dy < 0.01f) {
        return;
    }

    const i16 y_start = static_cast<i16>(std::max<i32>(clip.y1, fast_ceil_i32(top.sy - 0.5f)));
    const i16 y_end   = static_cast<i16>(std::min<i32>(clip.y2, fast_floor_i32(bot.sy - 0.5f)));
    if (y_start > y_end) {
        return;
    }

    /* Constant horizontal gradients computed ONCE per triangle (zero per-scanline FDIV) */
    const float tri_area_sorted = (mid.sx - top.sx) * (bot.sy - top.sy) - (bot.sx - top.sx) * (mid.sy - top.sy);
    if (std::fabs(tri_area_sorted) <= 1e-4f) {
        return;
    }
    const float inv_area = 1.0f / tri_area_sorted;
    const float dy_bt = bot.sy - top.sy;
    const float dy_mt = mid.sy - top.sy;

    auto grad_x = [&](float a_top, float a_mid, float a_bot) noexcept -> float {
        return ((a_mid - a_top) * dy_bt - (a_bot - a_top) * dy_mt) * inv_area;
    };

    const float dcz_dx = grad_x(top.cz, mid.cz, bot.cz);
    const float dwy_dx = grad_x(top.wy, mid.wy, bot.wy);
    const i32 dr_dx_q16 = static_cast<i32>(grad_x(top.r, mid.r, bot.r) * 65536.0f);
    const i32 dg_dx_q16 = static_cast<i32>(grad_x(top.g, mid.g, bot.g) * 65536.0f);
    const i32 db_dx_q16 = static_cast<i32>(grad_x(top.b, mid.b, bot.b) * 65536.0f);
    const i32 du_dx_q16 = static_cast<i32>(grad_x(top.u, mid.u, bot.u) * 65536.0f);
    const i32 dv_dx_q16 = static_cast<i32>(grad_x(top.v, mid.v, bot.v) * 65536.0f);

    const float inv_total_dy = 1.0f / total_dy;
    const float upper_dy = mid.sy - top.sy;
    const float lower_dy = bot.sy - mid.sy;
    const bool long_is_left = (tri_area_sorted > 0.0f);
    const auto &grain = grain_lut();

    struct EdgeState {
        float x, dx;
        float cz, dcz;
        float wy, dwy;
        float r, dr;
        float g, dg;
        float b, db;
        float u, du;
        float v, dv;
    };

    auto make_edge = [](const SpanVert &a, const SpanVert &b, float inv_dy, float start_fy) noexcept -> EdgeState {
        const float pre = start_fy - a.sy;
        EdgeState e;
        e.dx  = (b.sx - a.sx) * inv_dy; e.x  = a.sx + e.dx  * pre;
        e.dcz = (b.cz - a.cz) * inv_dy; e.cz = a.cz + e.dcz * pre;
        e.dwy = (b.wy - a.wy) * inv_dy; e.wy = a.wy + e.dwy * pre;
        e.dr  = (b.r  - a.r)  * inv_dy; e.r  = a.r  + e.dr  * pre;
        e.dg  = (b.g  - a.g)  * inv_dy; e.g  = a.g  + e.dg  * pre;
        e.db  = (b.b  - a.b)  * inv_dy; e.b  = a.b  + e.db  * pre;
        e.du  = (b.u  - a.u)  * inv_dy; e.u  = a.u  + e.du  * pre;
        e.dv  = (b.v  - a.v)  * inv_dy; e.v  = a.v  + e.dv  * pre;
        return e;
    };

    auto step_edge = [](EdgeState &e) noexcept {
        e.x  += e.dx;
        e.cz += e.dcz;
        e.wy += e.dwy;
        e.r  += e.dr;
        e.g  += e.dg;
        e.b  += e.db;
        e.u  += e.du;
        e.v  += e.dv;
    };

    auto draw_span = [&](i16 py, const EdgeState &left, float right_x) noexcept {
        const i16 x_start = static_cast<i16>(std::max<i32>(clip.x1, fast_ceil_i32(left.x - 0.5f)));
        const i16 x_end   = static_cast<i16>(std::min<i32>(clip.x2, fast_floor_i32(right_x - 0.5f)));
        if (x_start > x_end) {
            return;
        }
        const float sub_x = (static_cast<float>(x_start) + 0.5f) - left.x;
        float cz = left.cz + dcz_dx * sub_x;
        float wy = left.wy + dwy_dx * sub_x;

        i32 r_q16 = static_cast<i32>(left.r * 65536.0f) + static_cast<i32>(static_cast<float>(dr_dx_q16) * sub_x);
        i32 g_q16 = static_cast<i32>(left.g * 65536.0f) + static_cast<i32>(static_cast<float>(dg_dx_q16) * sub_x);
        i32 b_q16 = static_cast<i32>(left.b * 65536.0f) + static_cast<i32>(static_cast<float>(db_dx_q16) * sub_x);
        i32 u_q16 = static_cast<i32>(left.u * 65536.0f) + static_cast<i32>(static_cast<float>(du_dx_q16) * sub_x);
        i32 v_q16 = static_cast<i32>(left.v * 65536.0f) + static_cast<i32>(static_cast<float>(dv_dx_q16) * sub_x);

        u32   *fb_row = rgb_fb + static_cast<size_t>(py) * static_cast<size_t>(kFbWidth);
        float *z_row  = zbuf   + static_cast<size_t>(py - clip.y1) * static_cast<size_t>(vw);
        float *y_row  = ybuf   + static_cast<size_t>(py - clip.y1) * static_cast<size_t>(vw);

        if (cz < 13.0f) {
            for (i16 px = x_start; px <= x_end; px++) {
                const size_t xi = static_cast<size_t>(px - clip.x1);
                if (cz < z_row[xi]) {
                    z_row[xi] = cz;
                    y_row[xi] = wy;
                    const i32 goff = static_cast<i32>(
                        grain[static_cast<size_t>(((u_q16 >> 16) & 63) | (((v_q16 >> 16) & 63) << 6))]);
                    i32 ri = (r_q16 >> 16) + goff;
                    i32 gi = (g_q16 >> 16) + goff;
                    i32 bi = (b_q16 >> 16) + goff;
                    if (ri < 0) ri = 0; else if (ri > 255) ri = 255;
                    if (gi < 0) gi = 0; else if (gi > 255) gi = 255;
                    if (bi < 0) bi = 0; else if (bi > 255) bi = 255;
                    fb_row[px] = (static_cast<u32>(ri) << 16) | (static_cast<u32>(gi) << 8) | static_cast<u32>(bi);
                }
                cz += dcz_dx;
                wy += dwy_dx;
                r_q16 += dr_dx_q16;
                g_q16 += dg_dx_q16;
                b_q16 += db_dx_q16;
                u_q16 += du_dx_q16;
                v_q16 += dv_dx_q16;
            }
        } else {
            for (i16 px = x_start; px <= x_end; px++) {
                const size_t xi = static_cast<size_t>(px - clip.x1);
                if (cz < z_row[xi]) {
                    z_row[xi] = cz;
                    y_row[xi] = wy;
                    i32 ri = r_q16 >> 16;
                    i32 gi = g_q16 >> 16;
                    i32 bi = b_q16 >> 16;
                    if (ri < 0) ri = 0; else if (ri > 255) ri = 255;
                    if (gi < 0) gi = 0; else if (gi > 255) gi = 255;
                    if (bi < 0) bi = 0; else if (bi > 255) bi = 255;
                    fb_row[px] = (static_cast<u32>(ri) << 16) | (static_cast<u32>(gi) << 8) | static_cast<u32>(bi);
                }
                cz += dcz_dx;
                wy += dwy_dx;
                r_q16 += dr_dx_q16;
                g_q16 += dg_dx_q16;
                b_q16 += db_dx_q16;
            }
        }
    };

    const i16 y_mid_end = static_cast<i16>(std::min<i32>(y_end, fast_floor_i32(mid.sy - 0.5f)));
    EdgeState e_long = make_edge(top, bot, inv_total_dy, static_cast<float>(y_start) + 0.5f);

    if (y_start <= y_mid_end && upper_dy > 1e-4f) {
        const float inv_upper_dy = 1.0f / upper_dy;
        if (long_is_left) {
            const float dx_r = (mid.sx - top.sx) * inv_upper_dy;
            float rx = top.sx + dx_r * (static_cast<float>(y_start) + 0.5f - top.sy);
            for (i16 py = y_start; py <= y_mid_end; py++) {
                draw_span(py, e_long, rx);
                step_edge(e_long);
                rx += dx_r;
            }
        } else {
            EdgeState e_short = make_edge(top, mid, inv_upper_dy, static_cast<float>(y_start) + 0.5f);
            float rx = e_long.x;
            for (i16 py = y_start; py <= y_mid_end; py++) {
                draw_span(py, e_short, rx);
                step_edge(e_short);
                rx += e_long.dx;
            }
        }
    }

    const i16 y_bot_start = static_cast<i16>(std::max<i32>(y_start, y_mid_end + 1));
    if (y_bot_start <= y_end && lower_dy > 1e-4f) {
        const float inv_lower_dy = 1.0f / lower_dy;
        if (long_is_left) {
            if (!(y_start <= y_mid_end && upper_dy > 1e-4f)) {
                e_long = make_edge(top, bot, inv_total_dy, static_cast<float>(y_bot_start) + 0.5f);
            }
            const float dx_r = (bot.sx - mid.sx) * inv_lower_dy;
            float rx = mid.sx + dx_r * (static_cast<float>(y_bot_start) + 0.5f - mid.sy);
            for (i16 py = y_bot_start; py <= y_end; py++) {
                draw_span(py, e_long, rx);
                step_edge(e_long);
                rx += dx_r;
            }
        } else {
            const float dx_r = (bot.sx - top.sx) * inv_total_dy;
            float rx = top.sx + dx_r * (static_cast<float>(y_bot_start) + 0.5f - top.sy);
            EdgeState e_short = make_edge(mid, bot, inv_lower_dy, static_cast<float>(y_bot_start) + 0.5f);
            for (i16 py = y_bot_start; py <= y_end; py++) {
                draw_span(py, e_short, rx);
                step_edge(e_short);
                rx += dx_r;
            }
        }
    }
}

inline float sample_river_trough(const std::vector<i8> &raw_elev,
                                 const std::vector<float> &bed_elev,
                                 float wx, float wz) noexcept
{
    if (raw_elev.empty() || bed_elev.empty()) {
        return 0.0f;
    }
    const float cwx = clampf(wx, 0.0f, static_cast<float>(WorldMap::kWidth - 1));
    const float cwz = clampf(wz, 0.0f, static_cast<float>(WorldMap::kHeight - 1));
    const i16 ix = static_cast<i16>(cwx);
    const i16 iz = static_cast<i16>(cwz);
    const i16 ix1 = std::min<i16>(static_cast<i16>(ix + 1), static_cast<i16>(WorldMap::kWidth - 1));
    const i16 iz1 = std::min<i16>(static_cast<i16>(iz + 1), static_cast<i16>(WorldMap::kHeight - 1));
    const float tx = cwx - static_cast<float>(ix);
    const float tz = cwz - static_cast<float>(iz);

    constexpr size_t kW = static_cast<size_t>(WorldMap::kWidth);
    auto corner_trough = [&](i16 x, i16 z) -> float {
        const size_t idx = static_cast<size_t>(z) * kW + static_cast<size_t>(x);
        const float r = static_cast<float>(raw_elev[idx]);
        if (r <= 0.0f) {
            return 0.0f;
        }
        return std::max(0.0f, r - bed_elev[idx]);
    };
    const float t00 = corner_trough(ix,  iz);
    const float t10 = corner_trough(ix1, iz);
    const float t01 = corner_trough(ix,  iz1);
    const float t11 = corner_trough(ix1, iz1);
    return lerpf(lerpf(t00, t10, tx), lerpf(t01, t11, tx), tz);
}

Color3f shade_terrain_fragment(const SeasonPalette &pal, u8 season,
                               float wx, float wy, float wz,
                               float nx, float ny, float nz,
                               float shadow, float ao, float raw_e, float trough,
                               float cz) noexcept
{
    const float dist_fade = clampf(1.0f - (cz - 2.0f) * 0.06f, 0.0f, 1.0f);
    const float n1 = value_noise(wx * 3.7f, wz * 3.7f);
    const float n2 = value_noise(wx * 9.1f + 17.3f, wz * 9.1f + 5.1f);
    const float grain = (n1 * 0.65f + n2 * 0.35f - 0.5f) * dist_fade;

    /* Perturb normal slightly for tactile micro-surface detail */
    const float bump_s = 0.22f * dist_fade;
    float pnx = nx + (n1 - 0.5f) * bump_s;
    float pny = ny;
    float pnz = nz + (n2 - 0.5f) * bump_s;
    const float inv_nl = fast_inv_sqrt(pnx * pnx + pny * pny + pnz * pnz);
    if (inv_nl > 0.0f) {
        pnx *= inv_nl;
        pny *= inv_nl;
        pnz *= inv_nl;
    }

    const float slope = 1.0f - clampf(ny, 0.0f, 1.0f);

    /* Base meadow / upland blend */
    Color3f base = lerp_col(pal.grass_low, pal.grass_mid, clampf(n1 + grain * 0.35f, 0.0f, 1.0f));
    const float clover_w = clampf((n2 - 0.52f) * 2.4f, 0.0f, 1.0f);
    base = lerp_col(base, pal.clover, clover_w * 0.65f);

    if (raw_e > 26.0f) {
        const float up_t = clampf((raw_e - 26.0f) / 36.0f, 0.0f, 1.0f);
        base = lerp_col(base, pal.upland, up_t * 0.72f);
    }

    /* Stratified rock / cliff blending on steeper slopes */
    if (slope > 0.14f) {
        const float rock_t = clampf((slope - 0.14f) / 0.24f, 0.0f, 1.0f);
        const float strata = value_noise(wx * 1.3f, wy * 8.5f) * 0.65f +
                             value_noise(wz * 1.5f, wy * 16.0f) * 0.35f;
        Color3f rock = lerp_col(pal.rock_dark, pal.rock_mid, clampf(strata * 1.2f, 0.0f, 1.0f));
        if (strata > 0.62f) {
            rock = lerp_col(rock, pal.rock_light, (strata - 0.62f) * 2.2f);
        }
        base = lerp_col(base, rock, rock_t);
    }

    /* Slope-aware snow: winter snow cover & summer/autumn alpine snowcaps */
    if (season == 2U) {
        if (slope < 0.40f) {
            const float snow_keep = clampf((0.40f - slope) / 0.16f, 0.0f, 1.0f);
            base = lerp_col(base, pal.snow, snow_keep * 0.55f);
        }
    } else {
        const float snow_alt = (season == 0U) ? 74.0f : 82.0f;
        const float snow_lvl = snow_alt + (n1 - 0.5f) * 8.0f;
        if (raw_e > snow_lvl && slope < 0.42f) {
            const float alt_t = clampf((raw_e - snow_lvl) / 14.0f, 0.0f, 1.0f);
            const float slp_t = clampf((0.42f - slope) / 0.16f, 0.0f, 1.0f);
            base = lerp_col(base, pal.snow, alt_t * slp_t * 0.92f);
        }
    }

    /* Wet sandy shoreline & submerged seabed/riverbed darkening */
    if (trough > 0.45f) {
        /* Inside carved inland riverbed trough */
        const float riv_t = clampf((trough - 0.45f) / 2.0f, 0.0f, 1.0f);
        const Color3f pebble = { 92.0f + grain * 18.0f, 84.0f + grain * 14.0f, 66.0f + grain * 10.0f };
        base = lerp_col(base, pebble, riv_t * 0.85f);
    } else if (wy < SotaTerrain3D::kWaterLevel + 0.028f) {
        const Color3f beach = { 164.0f + grain * 22.0f, 146.0f + grain * 18.0f, 112.0f + grain * 12.0f };
        const Color3f wet_bed = { 94.0f + grain * 14.0f, 86.0f + grain * 12.0f, 68.0f + grain * 8.0f };
        if (wy < SotaTerrain3D::kWaterLevel) {
            const float sub_t = clampf((SotaTerrain3D::kWaterLevel - wy) / 0.16f, 0.0f, 1.0f);
            base = lerp_col(beach, wet_bed, sub_t);
        } else {
            const float shore_t = clampf(1.0f - (wy - SotaTerrain3D::kWaterLevel) / 0.028f, 0.0f, 1.0f);
            base = lerp_col(base, beach, shore_t * 0.82f);
        }
    }

    const float grain_mul = 1.0f + grain * 0.18f;
    base.r *= grain_mul;
    base.g *= grain_mul;
    base.b *= grain_mul;

    /* Hemisphere ambient + directional sunlight + cast shadow + 8-dir AO + backlit rim */
    /* Realistic outdoor sky-bounce floor (brighter snow-bounce in Winter; never crushed pitch-black) */
    const float ndotl = std::max(0.0f, pnx * kSunDirX + pny * kSunDirY + pnz * kSunDirZ);
    const float direct = ndotl * shadow;
    const float hemi = 0.5f + 0.5f * pny;
    const float ao_soft = (season == 2U) ? (0.70f + 0.30f * ao) : (0.62f + 0.38f * ao);

    const float amb_r = ((season == 2U) ? (0.34f * hemi + 0.22f) : (0.30f * hemi + 0.16f)) * ao_soft;
    const float amb_g = ((season == 2U) ? (0.38f * hemi + 0.24f) : (0.34f * hemi + 0.16f)) * ao_soft;
    const float amb_b = ((season == 2U) ? (0.46f * hemi + 0.28f) : (0.42f * hemi + 0.17f)) * ao_soft;

    const float rim = (1.0f - clampf(pny, 0.0f, 1.0f)) * (0.35f + 0.65f * shadow) * 0.12f;

    const Color3f lit = {
        clampf(base.r * (amb_r + 0.96f * direct + rim), 0.0f, 255.0f),
        clampf(base.g * (amb_g + 0.90f * direct + rim), 0.0f, 255.0f),
        clampf(base.b * (amb_b + 0.82f * direct + rim * 1.15f), 0.0f, 255.0f)
    };
    return (cz > 0.0f) ? apply_aerial_fog(lit, pal.fog, wy, cz) : lit;
}

Color3f shade_water_fragment(const SeasonPalette &pal, u32 bg_rgb,
                             float eye_x, float eye_y, float eye_z,
                             float wx, float wy, float wz,
                             float bed_wy, float shadow, float cz,
                             float flow_vx, float flow_vz, float time_s,
                             bool is_river_water) noexcept
{
    const float depth = wy - bed_wy;

    /* Beer-Lambert optical absorption over rendered riverbed */
    const float bed_r = static_cast<float>((bg_rgb >> 16) & 0xFFU);
    const float bed_g = static_cast<float>((bg_rgb >> 8)  & 0xFFU);
    const float bed_b = static_cast<float>(bg_rgb & 0xFFU);

    const float tr = fast_exp_neg(depth * 4.5f);
    const float tg = fast_exp_neg(depth * 1.75f);
    const float tb = fast_exp_neg(depth * 0.75f);

    const Color3f &deep = is_river_water ? pal.water_deep_river : pal.water_deep_sea;
    const float deep_sh = 0.55f + 0.45f * shadow;
    Color3f water = {
        bed_r * tr + deep.r * deep_sh * (1.0f - tr),
        bed_g * tg + deep.g * deep_sh * (1.0f - tg),
        bed_b * tb + deep.b * deep_sh * (1.0f - tb)
    };

    /* Animated surface ripple normal (advected along river flow when inland) */
    const float u = wx - flow_vx * time_s;
    const float v = wz - flow_vz * time_s;
    const float w1 = fast_sin_lut(u * 7.8f + v * 4.2f - time_s * 2.1f);
    const float w2 = fast_sin_lut(u * 5.1f - v * 8.3f + time_s * 1.7f);
    const float amp = is_river_water ? 0.11f : 0.08f;
    float nx = (w1 * 0.7f + w2 * 0.5f) * amp;
    float ny = 1.0f;
    float nz = (w1 * 0.5f - w2 * 0.7f) * amp;
    const float inv_n = fast_inv_sqrt(nx * nx + ny * ny + nz * nz);
    nx *= inv_n;
    ny *= inv_n;
    nz *= inv_n;

    /* View vector */
    float vx = eye_x - wx;
    float vy = eye_y - wy;
    float vz = eye_z - wz;
    const float inv_v = fast_inv_sqrt(vx * vx + vy * vy + vz * vz);
    vx *= inv_v;
    vy *= inv_v;
    vz *= inv_v;

    /* Schlick Fresnel sky reflection */
    const float ndotv = clampf(nx * vx + ny * vy + nz * vz, 0.0f, 1.0f);
    const float fresnel = clampf(0.05f + 0.85f * fast_pow4(1.0f - ndotv), 0.0f, 0.68f);
    const float sky_sh = 0.62f + 0.38f * shadow;
    water.r = lerpf(water.r, pal.sky_reflect.r * sky_sh, fresnel);
    water.g = lerpf(water.g, pal.sky_reflect.g * sky_sh, fresnel);
    water.b = lerpf(water.b, pal.sky_reflect.b * sky_sh, fresnel);

    /* Blinn-Phong sun specular glint */
    float hx = kSunDirX + vx;
    float hy = kSunDirY + vy;
    float hz = kSunDirZ + vz;
    const float inv_h = fast_inv_sqrt(hx * hx + hy * hy + hz * hz);
    hx *= inv_h;
    hy *= inv_h;
    hz *= inv_h;
    const float ndoth = std::max(0.0f, nx * hx + ny * hy + nz * hz);
    const float p4 = fast_pow4(ndoth);
    const float spec = p4 * p4 * p4 * p4 * 0.80f * shadow;
    water.r += 255.0f * spec;
    water.g += 245.0f * spec;
    water.b += 215.0f * spec;

    /* Lacy shoreline foam where depth < 0.085 */
    if (depth < 0.085f) {
        const float foam_band = 1.0f - depth * (1.0f / 0.085f);
        const float lace_n = value_noise(u * 10.5f + time_s * 0.35f, v * 10.5f);
        const float foam = clampf((foam_band * 1.15f - (1.0f - lace_n) * 0.65f) * 1.35f, 0.0f, 0.78f);
        const float f_sh = 0.65f + 0.35f * shadow;
        water.r = lerpf(water.r, 232.0f * f_sh, foam);
        water.g = lerpf(water.g, 242.0f * f_sh, foam);
        water.b = lerpf(water.b, 248.0f * f_sh, foam);
    }

    return apply_aerial_fog(water, pal.fog, wy, cz);
}

void *resolve_ptr(void *preferred, void *fallback) noexcept
{
    return (preferred != nullptr) ? preferred : fallback;
}

} // namespace

void SotaTerrain3D::Camera3D::init(float cam_x, float cam_h, float cam_z,
                                   const RectBuf &clip, bool is_mini) noexcept
{
    eye_x = cam_x;
    eye_y = cam_h;
    eye_z = cam_z + 3.55f;

    const float tgt_x = cam_x;
    const float tgt_y = cam_h - 1.30f;
    const float tgt_z = cam_z - 6.50f;

    const float dfx = tgt_x - eye_x;
    const float dfy = tgt_y - eye_y;
    const float dfz = tgt_z - eye_z;
    const float inv_fl = fast_inv_sqrt(dfx * dfx + dfy * dfy + dfz * dfz);
    fx = dfx * inv_fl;
    fy = dfy * inv_fl;
    fz = dfz * inv_fl;

    /* World up = (0, 1, 0); right = normalize(cross(forward, up)) */
    const float drx = -fz;
    const float drz = fx;
    const float inv_rl = fast_inv_sqrt(drx * drx + drz * drz);
    rx = drx * inv_rl;
    ry = 0.0f;
    rz = drz * inv_rl;

    /* Camera up = cross(right, forward) */
    ux = ry * fz - rz * fy;
    uy = rz * fx - rx * fz;
    uz = rx * fy - ry * fx;

    const float vh_f = static_cast<float>(clip.y2 - clip.y1 + 1);
    constexpr float kTanHalfVfov = 0.55430905f; /* tan(58 deg / 2 = 29 deg) */
    fy_px     = (vh_f * 0.5f) / kTanHalfVfov;
    fx_px     = fy_px;
    cx_screen = is_mini ? 273.0f : 117.0f;
    cy_screen = static_cast<float>(clip.y1) + vh_f * 0.5f;
    valid     = true;
}

void SotaTerrain3D::Camera3D::world_to_cam(float wx, float wy, float wz,
                                           float &out_cx, float &out_cy, float &out_cz) const noexcept
{
    const float dx = wx - eye_x;
    const float dy = wy - eye_y;
    const float dz = wz - eye_z;
    out_cx = dx * rx + dy * ry + dz * rz;
    out_cy = dx * ux + dy * uy + dz * uz;
    out_cz = dx * fx + dy * fy + dz * fz;
}

bool SotaTerrain3D::Camera3D::cam_to_screen(float cx, float cy, float cz,
                                            float &out_sx, float &out_sy) const noexcept
{
    if (cz <= 0.05f) {
        return false;
    }
    const float inv_z = 1.0f / cz;
    out_sx = cx_screen + (cx * inv_z) * fx_px;
    out_sy = cy_screen - (cy * inv_z) * fy_px;
    return true;
}

bool SotaTerrain3D::Camera3D::project(float wx, float wy, float wz,
                                      float &out_sx, float &out_sy, float &out_cz) const noexcept
{
    if (!valid) {
        return false;
    }
    float cx = 0.0f;
    float cy = 0.0f;
    float cz = 0.0f;
    world_to_cam(wx, wy, wz, cx, cy, cz);
    if (!cam_to_screen(cx, cy, cz, out_sx, out_sy)) {
        return false;
    }
    out_cz = cz;
    return true;
}

void SotaTerrain3D::ensure_lighting_cache(const WorldState &world)
{
    const u32 gen = world.map.terrain_generation();
    if (gen == baked_generation_ && bed_elev_.size() == WorldMap::kSize) {
        return;
    }

    bed_elev_.resize(WorldMap::kSize);
    river_surf_.resize(WorldMap::kSize);
    is_river_.resize(WorldMap::kSize);
    shadow_.resize(WorldMap::kSize);
    ao_.resize(WorldMap::kSize);
    dist_scratch_.resize(WorldMap::kSize);
    cached_raw_elev_.resize(WorldMap::kSize);

    const WorldMap &map = world.map;
    constexpr i16 kW = WorldMap::kWidth;
    constexpr i16 kH = WorldMap::kHeight;

    /* Step 1: 2-pass Chamfer distance-to-shore for sea/lake bathymetry (elev == 0) */
    for (i16 y = 0; y < kH; y++) {
        for (i16 x = 0; x < kW; x++) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(kW) + static_cast<size_t>(x);
            const i8 e = map.elev(x, y);
            cached_raw_elev_[idx] = e;
            dist_scratch_[idx] = (e > 0) ? 0.0f : 100.0f;
            river_surf_[idx]   = 0.0f;
            is_river_[idx]     = 0U;
        }
    }

    constexpr float kDiag = 1.41421356f;
    for (i16 y = 0; y < kH; y++) {
        for (i16 x = 0; x < kW; x++) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(kW) + static_cast<size_t>(x);
            float d = dist_scratch_[idx];
            if (d == 0.0f) {
                continue;
            }
            if (x > 0)            d = std::min(d, dist_scratch_[idx - 1U] + 1.0f);
            if (y > 0)            d = std::min(d, dist_scratch_[idx - static_cast<size_t>(kW)] + 1.0f);
            if (x > 0 && y > 0)   d = std::min(d, dist_scratch_[idx - static_cast<size_t>(kW) - 1U] + kDiag);
            if (x + 1 < kW && y > 0) {
                d = std::min(d, dist_scratch_[idx - static_cast<size_t>(kW) + 1U] + kDiag);
            }
            dist_scratch_[idx] = d;
        }
    }
    for (i16 y = static_cast<i16>(kH - 1); y >= 0; y--) {
        for (i16 x = static_cast<i16>(kW - 1); x >= 0; x--) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(kW) + static_cast<size_t>(x);
            float d = dist_scratch_[idx];
            if (d == 0.0f) {
                continue;
            }
            if (x + 1 < kW)               d = std::min(d, dist_scratch_[idx + 1U] + 1.0f);
            if (y + 1 < kH)               d = std::min(d, dist_scratch_[idx + static_cast<size_t>(kW)] + 1.0f);
            if (x + 1 < kW && y + 1 < kH) d = std::min(d, dist_scratch_[idx + static_cast<size_t>(kW) + 1U] + kDiag);
            if (x > 0 && y + 1 < kH)      d = std::min(d, dist_scratch_[idx + static_cast<size_t>(kW) - 1U] + kDiag);
            dist_scratch_[idx] = d;
        }
    }

    for (size_t idx = 0U; idx < WorldMap::kSize; idx++) {
        const i8 e = cached_raw_elev_[idx];
        if (e == 0) {
            bed_elev_[idx] = -std::min(12.0f, dist_scratch_[idx] * 2.8f + 0.8f);
        } else {
            bed_elev_[idx] = static_cast<float>(e);
        }
    }

    /* Step 2: Carve troughs for elevated inland rivers (water_mask != 0 && elev > 0) */
    for (i16 y = 0; y < kH; y++) {
        for (i16 x = 0; x < kW; x++) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(kW) + static_cast<size_t>(x);
            const i8 e = cached_raw_elev_[idx];
            if (e > 0 && map.water_mask(x, y) != 0U) {
                is_river_[idx]   = 1U;
                river_surf_[idx] = static_cast<float>(e);
                bed_elev_[idx]   = static_cast<float>(e) - kRiverTroughDepth;
            }
        }
    }
    /* Symmetrically carve opposite bank vertices of pure elevated inland river triangles */
    for (i16 y = 0; y < kH - 1; y++) {
        for (i16 x = 0; x < kW - 1; x++) {
            const u16 fl = map.flags(x, y);
            const u8 wm = static_cast<u8>(fl & 3U);
            if (wm == 0U) {
                continue;
            }
            const bool diag = (fl & 4U) != 0U;
            auto carve_tri = [&](i16 x0, i16 y0, i16 x1, i16 y1, i16 x2, i16 y2) {
                const i8 e0 = map.elev(x0, y0);
                const i8 e1 = map.elev(x1, y1);
                const i8 e2 = map.elev(x2, y2);
                const i8 min_tri_e = std::min({ e0, e1, e2 });
                if (min_tri_e > 0) {
                    const i16 vx[3] = { x0, x1, x2 };
                    const i16 vy[3] = { y0, y1, y2 };
                    for (int k = 0; k < 3; k++) {
                        const size_t vi = static_cast<size_t>(vy[k]) * static_cast<size_t>(kW) +
                                          static_cast<size_t>(vx[k]);
                        const i8 raw_v = cached_raw_elev_[vi];
                        if (raw_v <= min_tri_e + 6) {
                            const float fe = static_cast<float>(raw_v);
                            bed_elev_[vi] = fe - kRiverTroughDepth;
                            if (river_surf_[vi] <= 0.0f) {
                                river_surf_[vi] = fe;
                            }
                        }
                    }
                }
            };
            if (!diag) {
                if ((wm & 1U) != 0U) carve_tri(x, y, static_cast<i16>(x + 1), static_cast<i16>(y + 1), x, static_cast<i16>(y + 1));
                if ((wm & 2U) != 0U) carve_tri(x, y, static_cast<i16>(x + 1), static_cast<i16>(y + 1), static_cast<i16>(x + 1), y);
            } else {
                if ((wm & 1U) != 0U) carve_tri(x, static_cast<i16>(y + 1), static_cast<i16>(x + 1), y, x, y);
                if ((wm & 2U) != 0U) carve_tri(x, static_cast<i16>(y + 1), static_cast<i16>(x + 1), y, static_cast<i16>(x + 1), static_cast<i16>(y + 1));
            }
        }
    }

    /* Step 3: Ray-marched mountain cast shadows toward SW sun (24-tile reach with max-height early-out) */
    float max_bed_y = 0.0f;
    for (size_t i = 0; i < bed_elev_.size(); i++) {
        const float h = bed_elev_[i] * kHeightScale;
        if (h > max_bed_y) {
            max_bed_y = h;
        }
    }

    for (i16 y = 0; y < kH; y++) {
        for (i16 x = 0; x < kW; x++) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(kW) + static_cast<size_t>(x);
            const float base_y = bed_elev_[idx] * kHeightScale;
            float max_pen = 0.0f;

            for (int step = 1; step <= 24; step++) {
                const float t  = static_cast<float>(step);
                const float ray_y = base_y + kSunDirY * t;
                if (ray_y > max_bed_y) {
                    break;
                }
                const float rx = static_cast<float>(x) + kSunDirX * t;
                const float rz = static_cast<float>(y) + kSunDirZ * t;
                if (rx < -0.5f || rx > static_cast<float>(kW - 1) + 0.5f ||
                    rz < -0.5f || rz > static_cast<float>(kH - 1) + 0.5f) {
                    break;
                }
                const float h_y = sample_bed_bilinear(rx, rz) * kHeightScale;
                if (h_y > ray_y) {
                    const float pen = clampf((h_y - ray_y) / (0.10f + 0.035f * t), 0.0f, 1.0f);
                    if (pen > max_pen) {
                        max_pen = pen;
                        if (max_pen >= 0.99f) {
                            break;
                        }
                    }
                }
            }
            shadow_[idx] = clampf(1.0f - 0.82f * max_pen, 0.0f, 1.0f);
        }
    }

    /* Step 4: 8-direction horizon ambient occlusion (r = 1..4) in [0.42..1.0] */
    static constexpr i16 kAoDx[8] = {  1, -1,  0,  0,  1, -1,  1, -1 };
    static constexpr i16 kAoDy[8] = {  0,  0,  1, -1,  1,  1, -1, -1 };

    for (i16 y = 0; y < kH; y++) {
        for (i16 x = 0; x < kW; x++) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(kW) + static_cast<size_t>(x);
            const float center_y = bed_elev_[idx] * kHeightScale;
            float sum_sin = 0.0f;

            for (int d = 0; d < 8; d++) {
                const float step_len = (kAoDx[d] != 0 && kAoDy[d] != 0) ? kDiag : 1.0f;
                float best_sin = 0.0f;
                for (i16 r = 1; r <= 4; r++) {
                    const i16 nx = WorldMap::clamp_x(static_cast<i16>(x + kAoDx[d] * r));
                    const i16 ny = WorldMap::clamp_y(static_cast<i16>(y + kAoDy[d] * r));
                    const size_t nidx = static_cast<size_t>(ny) * static_cast<size_t>(kW) + static_cast<size_t>(nx);
                    const float dh = bed_elev_[nidx] * kHeightScale - center_y;
                    if (dh > 0.0f) {
                        const float dist = static_cast<float>(r) * step_len;
                        const float s = dh * fast_inv_sqrt(dh * dh + dist * dist);
                        if (s > best_sin) {
                            best_sin = s;
                        }
                    }
                }
                sum_sin += best_sin;
            }
            const float occ = sum_sin * 0.125f;
            ao_[idx] = clampf(1.0f - occ * 1.15f, 0.42f, 1.0f);
        }
    }

    baked_generation_ = gen;
    baked_season_ = 0xFFU; /* force seasonal vertex shade rebuild */
}

void SotaTerrain3D::ensure_baked_verts(const WorldState &world)
{
    const u8 season = (world.cur_season < 3U) ? world.cur_season : 0U;
    const size_t total = static_cast<size_t>(kHalfGridW) * static_cast<size_t>(kHalfGridH);
    if (baked_season_ == season && baked_verts_.size() == total) {
        return;
    }

    baked_verts_.resize(total);
    const SeasonPalette pal = make_season_palette(season);
    const WorldMap &map = world.map;

    /* Pass A: precompute Catmull-Rom smooth wy + micro-relief at every 0.5-tile grid vertex */
    for (i16 hz = 0; hz < kHalfGridH; hz++) {
        const float wz = static_cast<float>(hz) * 0.5f;
        const i16 bmz = WorldMap::clamp_y(static_cast<i16>(hz >> 1));
        const size_t row_off = static_cast<size_t>(hz) * static_cast<size_t>(kHalfGridW);
        for (i16 hx = 0; hx < kHalfGridW; hx++) {
            const float wx = static_cast<float>(hx) * 0.5f;
            const i16 bmx = WorldMap::clamp_x(static_cast<i16>(hx >> 1));
            const float bed = sample_bed_bicubic(wx, wz);
            float relief = 0.0f;
            if (bed > 2.5f && bed_elev_at(bmx, bmz) > 2.5f && (map.flags(bmx, bmz) & 3U) == 0U) {
                relief = (value_noise(wx * 2.1f, wz * 2.1f) - 0.5f) * 0.03f;
            }
            baked_verts_[row_off + static_cast<size_t>(hx)].wy = bed * kHeightScale + relief;
        }
    }

    /* Pass B: precompute central-difference normals & full un-fogged seasonal lighting once per map/season */
    for (i16 hz = 0; hz < kHalfGridH; hz++) {
        const float wz = static_cast<float>(hz) * 0.5f;
        const i16 hzd = (hz > 0) ? static_cast<i16>(hz - 1) : 0;
        const i16 hzu = (hz + 1 < kHalfGridH) ? static_cast<i16>(hz + 1) : static_cast<i16>(kHalfGridH - 1);
        const float dz_span = static_cast<float>(hzu - hzd) * 0.5f;
        const size_t row_off = static_cast<size_t>(hz) * static_cast<size_t>(kHalfGridW);
        const size_t d_off   = static_cast<size_t>(hzd) * static_cast<size_t>(kHalfGridW);
        const size_t u_off   = static_cast<size_t>(hzu) * static_cast<size_t>(kHalfGridW);

        for (i16 hx = 0; hx < kHalfGridW; hx++) {
            const float wx = static_cast<float>(hx) * 0.5f;
            const i16 hxl = (hx > 0) ? static_cast<i16>(hx - 1) : 0;
            const i16 hxr = (hx + 1 < kHalfGridW) ? static_cast<i16>(hx + 1) : static_cast<i16>(kHalfGridW - 1);
            const float dx_span = static_cast<float>(hxr - hxl) * 0.5f;

            const float wy = baked_verts_[row_off + static_cast<size_t>(hx)].wy;
            const float hL = baked_verts_[row_off + static_cast<size_t>(hxl)].wy;
            const float hR = baked_verts_[row_off + static_cast<size_t>(hxr)].wy;
            const float hD = baked_verts_[d_off + static_cast<size_t>(hx)].wy;
            const float hU = baked_verts_[u_off + static_cast<size_t>(hx)].wy;

            const float nx_raw = (hL - hR) / dx_span;
            const float ny_raw = 1.0f;
            const float nz_raw = (hD - hU) / dz_span;
            const float inv_n = fast_inv_sqrt(nx_raw * nx_raw + ny_raw * ny_raw + nz_raw * nz_raw);
            const float nx = nx_raw * inv_n;
            const float ny = ny_raw * inv_n;
            const float nz = nz_raw * inv_n;

            const float sh = sample_shadow(wx, wz);
            const float ao = sample_ao(wx, wz);
            const float re = sample_elev_bilinear(map, wx, wz);
            const float tr = sample_river_trough(cached_raw_elev_, bed_elev_, wx, wz);

            /* cz = 0.0f disables aerial fog here; fog is applied per projected vertex in render_terrain_pass */
            const Color3f lit = shade_terrain_fragment(pal, season, wx, wy, wz, nx, ny, nz, sh, ao, re, tr, 0.0f);
            BakedVert &bv = baked_verts_[row_off + static_cast<size_t>(hx)];
            bv.r = lit.r;
            bv.g = lit.g;
            bv.b = lit.b;
        }
    }

    baked_season_ = season;
}

void SotaTerrain3D::setup_camera(const WorldState &world, const RectBuf &clip, bool is_mini) noexcept
{
    cam_x_ = world.map_seed_y;
    cam_z_ = world.map_seed_x;

    const i16 fy = static_cast<i16>(cam_z_ + 1);
    i16 min_e = static_cast<i16>(world.map.elev(static_cast<i16>(cam_x_ - 1), fy));
    i16 max_e = min_e;

    for (i16 col = -2; col <= 2; col++) {
        const i16 e = static_cast<i16>(world.map.elev(static_cast<i16>(cam_x_ + col), fy));
        if (e < min_e) min_e = e;
        if (col >= -1 && col <= 1 && e > max_e) max_e = e;
    }
    if (max_e - min_e > 30) {
        min_e = static_cast<i16>(max_e - 30);
    }
    cam_base_elev_ = min_e;

    const float cam_h = std::max(static_cast<float>(cam_base_elev_) * kHeightScale, kWaterLevel) + 1.50f;
    camera_.init(static_cast<float>(cam_x_), cam_h, static_cast<float>(cam_z_), clip, is_mini);
}

const u32 *SotaTerrain3D::resolve_season_pal_lut(const WorldState &world, AssetStore &assets,
                                                 const IVideo &video)
{
    /* Un-faded seasonal palette from STRONG.DAT (immune to hardware VGA fade-out during season transitions!) */
    const u8 season = (world.cur_season < 3U) ? world.cur_season : 0U;
    const u16 s_slot = static_cast<u16>(world.season_idx) + static_cast<u16>(season);
    if (assets.is_loaded() && assets.pal_entry != nullptr && s_slot < 9U &&
        assets.season_pals[s_slot] != nullptr) {
        if (!season_pal_valid_ || season_pal_season_ != season || season_pal_idx_ != world.season_idx) {
            const u8 *base_pal   = static_cast<const u8 *>(assets.load(assets.pal_entry));
            const u8 *season_pal = static_cast<const u8 *>(assets.load(assets.season_pals[s_slot]));
            if (base_pal != nullptr && season_pal != nullptr) {
                static constexpr u8 kTints[3][45] = {
                    {
                         67, 139,  39,  63, 127,  47,  67, 115,  55,  67, 103,  59,  67,  95,  63,
                        223, 163, 111, 207, 155, 111, 195, 151, 107, 179, 147, 103, 167, 139, 103,
                        195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
                    },
                    {
                        163, 179, 111, 147, 167, 111, 135, 155, 111, 127, 143, 111, 119, 131, 111,
                        223, 195, 171, 207, 179, 155, 195, 167, 143, 179, 155, 131, 167, 143, 119,
                        195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
                    },
                    {
                        223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
                        223, 215, 231, 203, 191, 219, 183, 171, 207, 167, 151, 195, 147, 135, 187,
                        195, 127,  99, 175, 107,  79, 155,  95,  59, 135,  79,  43, 115,  67,  31
                    }
                };
                u8 raw_pal[768];
                std::memcpy(raw_pal, base_pal, 768U);
                std::memcpy(raw_pal + 0x1E0, season_pal, 0x90U);
                for (size_t i = 0U; i < 45U; i++) {
                    raw_pal[0x2D0U + i] = static_cast<u8>(kTints[season][i] >> 2);
                }
                auto expand6 = [](u8 v6) noexcept -> u32 {
                    const u32 c = static_cast<u32>(v6 & 0x3FU);
                    return (c << 2) | (c >> 4);
                };
                for (size_t i = 0U; i < 256U; i++) {
                    const u32 r8 = expand6(raw_pal[i * 3U + 0U]);
                    const u32 g8 = expand6(raw_pal[i * 3U + 1U]);
                    const u32 b8 = expand6(raw_pal[i * 3U + 2U]);
                    season_pal_lut_[i] = (r8 << 16) | (g8 << 8) | b8;
                }
                season_pal_valid_  = true;
                season_pal_season_ = season;
                season_pal_idx_    = world.season_idx;
            }
        }
        if (season_pal_valid_) {
            return season_pal_lut_.data();
        }
    }

    /* Fallback (synthetic unit tests without STRONG.DAT): use video.palette_lut32(),
     * preserving the last non-black palette if the hardware DAC is temporarily faded out. */
    const u32 *v_lut = video.palette_lut32();
    if (v_lut == nullptr) {
        return season_pal_valid_ ? season_pal_lut_.data() : nullptr;
    }
    bool any_nonzero = false;
    for (size_t i = 1U; i < 256U; i++) {
        if ((v_lut[i] & 0x00FFFFFFU) != 0U) {
            any_nonzero = true;
            break;
        }
    }
    if (any_nonzero) {
        std::memcpy(season_pal_lut_.data(), v_lut, 256U * sizeof(u32));
        season_pal_valid_  = true;
        season_pal_season_ = 0xFFU;
        return season_pal_lut_.data();
    }
    return season_pal_valid_ ? season_pal_lut_.data() : v_lut;
}

void SotaTerrain3D::render_sky_and_horizon(const WorldState &world, AssetStore &assets,
                                           const u32 *pal_lut, u32 *rgb_fb,
                                           const RectBuf &clip, bool is_mini) const
{
    const SeasonPalette pal = make_season_palette(world.cur_season);
    const i16 horizon_y = std::min<i16>(clip.y2, is_mini ? 25 : 64);
    const float sky_span = std::max(1.0f, static_cast<float>(horizon_y - clip.y1));

    /* Fill sky gradient first as crisp fallback (and base behind transparent sky pixels) */
    for (i16 y = clip.y1; y <= horizon_y; y++) {
        const float t = clampf(static_cast<float>(y - clip.y1) / sky_span, 0.0f, 1.0f);
        const Color3f c = lerp_col(pal.sky_top, pal.sky_horizon, t);
        const u32 rgb = pack_rgb32(c.r, c.g, c.b);
        u32 *row_ptr = rgb_fb + static_cast<size_t>(y) * static_cast<size_t>(kFbWidth);
        for (i16 x = clip.x1; x <= clip.x2; x++) {
            row_ptr[x] = rgb;
        }
    }

    /* Blit STRONG.DAT parallax sky banners via un-faded seasonal palette LUT when loaded */
    const i16 sky_idx = static_cast<i16>((static_cast<i16>(world.season_idx) + static_cast<i16>(world.cur_season)) * 2);
    if (pal_lut != nullptr && sky_idx >= 0 && sky_idx + 1 < 18) {
        auto blit_sky_banner = [&](DatEntry *entry, i16 bx, i16 by, u8 scale_16) {
            if (entry == nullptr || (entry->flag == 0U && !assets.is_loaded())) {
                return;
            }
            const u8 *spr = static_cast<const u8 *>(assets.load(entry));
            if (spr == nullptr || spr[0] != 1U) {
                return;
            }
            const u16 w = rd_u16_le(spr + 5);
            const u16 h = rd_u16_le(spr + 7);
            if (w == 0U || h == 0U) {
                return;
            }
            std::array<u8, 320> stack_row{};
            std::vector<u8> dyn_row;
            u8 *row_buf = stack_row.data();
            if (w > 320U) {
                dyn_row.resize(w);
                row_buf = dyn_row.data();
            }

            const u16 mask = HudState::kScaleMasks[(scale_16 > 16U) ? 16U : scale_16];
            const u8 *rle = spr + 9;
            i16 cur_y = by;
            u16 row_bit = 1U;
            const bool winter = (world.cur_season == 2U);

            for (u16 row = 0U; row < h && cur_y <= clip.y2; row++) {
                const i16 n = rle_decode_row(rle, row_buf, static_cast<i16>(w));
                rle += n;
                if ((mask & row_bit) != 0U) {
                    if (cur_y >= clip.y1) {
                        u32 *dst_row = rgb_fb + static_cast<size_t>(cur_y) * static_cast<size_t>(kFbWidth);
                        u16 col_mask = mask;
                        i16 dst_x = bx;
                        for (u16 sx_i = 0U; sx_i < w && dst_x <= clip.x2; sx_i++) {
                            if ((col_mask & 1U) != 0U) {
                                if (dst_x >= clip.x1) {
                                    const u8 px = row_buf[sx_i];
                                    if (px != 0U) {
                                        u32 c = pal_lut[px];
                                        if (winter) {
                                            const float r = static_cast<float>((c >> 16) & 0xFFU) * 0.90f;
                                            const float g = static_cast<float>((c >> 8)  & 0xFFU) * 0.95f;
                                            const float b = std::min(255.0f, static_cast<float>(c & 0xFFU) * 1.07f);
                                            c = pack_rgb32(r, g, b);
                                        }
                                        dst_row[dst_x] = c;
                                    }
                                }
                                dst_x++;
                            }
                            col_mask = static_cast<u16>((col_mask >> 1) | ((col_mask & 1U) << 15));
                        }
                    }
                    cur_y++;
                }
                row_bit = (row_bit == 0x8000U) ? 1U : static_cast<u16>(row_bit << 1);
            }
        };

        if (!is_mini) {
            const i16 sky_off = static_cast<i16>(world.map_seed_y >> 2);
            if (0x14B - sky_off > 11) {
                blit_sky_banner(assets.sky_banners[sky_idx], static_cast<i16>(12 - sky_off), 7, 16U);
            }
            if (0x14C - sky_off < 223) {
                blit_sky_banner(assets.sky_banners[sky_idx + 1], static_cast<i16>(0x14C - sky_off), 7, 16U);
            }
        } else {
            const i16 sky_off = static_cast<i16>((world.map_seed_y * 6) >> 6);
            if (0x166 - sky_off > 0xEE) {
                blit_sky_banner(assets.sky_banners[sky_idx], static_cast<i16>(0xEF - sky_off), 7, 6U);
            }
            if (0x167 - sky_off < 0x135) {
                blit_sky_banner(assets.sky_banners[sky_idx + 1], static_cast<i16>(0x22F - sky_off), 7, 6U);
            }
        }
    }

    /* Smooth horizontally-averaged horizon row fading gently into seasonal mist below */
    Color3f avg_h = pal.fog;
    if (horizon_y >= clip.y1 && horizon_y <= clip.y2) {
        const u32 *h_row = rgb_fb + static_cast<size_t>(horizon_y) * static_cast<size_t>(kFbWidth);
        u64 sr = 0U, sg = 0U, sb = 0U;
        const i16 cnt = static_cast<i16>(clip.x2 - clip.x1 + 1);
        for (i16 x = clip.x1; x <= clip.x2; x++) {
            const u32 c = h_row[x];
            sr += (c >> 16) & 0xFFU;
            sg += (c >> 8)  & 0xFFU;
            sb += c & 0xFFU;
        }
        const float inv_cnt = 1.0f / static_cast<float>(cnt);
        avg_h = lerp_col({ static_cast<float>(sr) * inv_cnt,
                           static_cast<float>(sg) * inv_cnt,
                           static_cast<float>(sb) * inv_cnt },
                         pal.fog, 0.45f);
    }

    const i16 blend_top = std::max<i16>(clip.y1, static_cast<i16>(horizon_y - 3));
    for (i16 y = blend_top; y <= horizon_y; y++) {
        const float t = static_cast<float>(y - blend_top + 1) / static_cast<float>(horizon_y - blend_top + 1);
        u32 *dst_row = rgb_fb + static_cast<size_t>(y) * static_cast<size_t>(kFbWidth);
        for (i16 x = clip.x1; x <= clip.x2; x++) {
            const u32 c = dst_row[x];
            const float r = lerpf(static_cast<float>((c >> 16) & 0xFFU), avg_h.r, t * 0.85f);
            const float g = lerpf(static_cast<float>((c >> 8)  & 0xFFU), avg_h.g, t * 0.85f);
            const float b = lerpf(static_cast<float>(c & 0xFFU),         avg_h.b, t * 0.85f);
            dst_row[x] = pack_rgb32(r, g, b);
        }
    }

    const i16 mist_span = is_mini ? 8 : 18;
    for (i16 y = static_cast<i16>(horizon_y + 1); y <= clip.y2; y++) {
        const float t = clampf(static_cast<float>(y - horizon_y) / static_cast<float>(mist_span), 0.0f, 1.0f);
        const Color3f c = lerp_col(avg_h, pal.fog, t);
        const u32 rgb = pack_rgb32(c.r, c.g, c.b);
        u32 *dst_row = rgb_fb + static_cast<size_t>(y) * static_cast<size_t>(kFbWidth);
        for (i16 x = clip.x1; x <= clip.x2; x++) {
            dst_row[x] = rgb;
        }
    }
}

float SotaTerrain3D::sample_bed_bilinear(float wx, float wz) const noexcept
{
    return sample_grid_bilinear(bed_elev_, 0.0f, wx, wz);
}

float SotaTerrain3D::sample_bed_bicubic(float wx, float wz) const noexcept
{
    if (bed_elev_.empty()) {
        return 0.0f;
    }
    const float cwx = clampf(wx, 0.0f, static_cast<float>(WorldMap::kWidth - 1));
    const float cwz = clampf(wz, 0.0f, static_cast<float>(WorldMap::kHeight - 1));
    const i16 ix = static_cast<i16>(cwx);
    const i16 iz = static_cast<i16>(cwz);
    const float tx = cwx - static_cast<float>(ix);
    const float tz = cwz - static_cast<float>(iz);

    constexpr size_t kW = static_cast<size_t>(WorldMap::kWidth);
    auto at = [&](i16 x, i16 z) -> float {
        const i16 cx = WorldMap::clamp_x(x);
        const i16 cz = WorldMap::clamp_y(z);
        return bed_elev_[static_cast<size_t>(cz) * kW + static_cast<size_t>(cx)];
    };

    /* Exact separable fast paths for integer & 0.5-tile half-grid samples */
    if (tx == 0.0f && tz == 0.0f) {
        return at(ix, iz);
    }
    float val = 0.0f;
    if (tz == 0.0f) {
        val = catmull_rom(at(static_cast<i16>(ix - 1), iz), at(ix, iz),
                          at(static_cast<i16>(ix + 1), iz), at(static_cast<i16>(ix + 2), iz), tx);
    } else if (tx == 0.0f) {
        val = catmull_rom(at(ix, static_cast<i16>(iz - 1)), at(ix, iz),
                          at(ix, static_cast<i16>(iz + 1)), at(ix, static_cast<i16>(iz + 2)), tz);
    } else {
        float rows[4];
        for (int j = 0; j < 4; j++) {
            const i16 z = static_cast<i16>(iz + j - 1);
            rows[j] = catmull_rom(at(static_cast<i16>(ix - 1), z),
                                  at(ix, z),
                                  at(static_cast<i16>(ix + 1), z),
                                  at(static_cast<i16>(ix + 2), z), tx);
        }
        val = catmull_rom(rows[0], rows[1], rows[2], rows[3], tz);
    }

    /* Guard against ringing spikes on sharp vertical cliffs */
    const float c00 = at(ix, iz);
    const float c10 = at(static_cast<i16>(ix + 1), iz);
    const float c01 = at(ix, static_cast<i16>(iz + 1));
    const float c11 = at(static_cast<i16>(ix + 1), static_cast<i16>(iz + 1));
    const float lo = std::min({ c00, c10, c01, c11 }) - 1.5f;
    const float hi = std::max({ c00, c10, c01, c11 }) + 1.5f;
    return clampf(val, lo, hi);
}

float SotaTerrain3D::sample_elev_bilinear(const WorldMap &map, float wx, float wz) const noexcept
{
    const float cwx = clampf(wx, 0.0f, static_cast<float>(WorldMap::kWidth - 1));
    const float cwz = clampf(wz, 0.0f, static_cast<float>(WorldMap::kHeight - 1));
    const i16 ix = static_cast<i16>(cwx);
    const i16 iz = static_cast<i16>(cwz);
    const i16 ix1 = std::min<i16>(static_cast<i16>(ix + 1), static_cast<i16>(WorldMap::kWidth - 1));
    const i16 iz1 = std::min<i16>(static_cast<i16>(iz + 1), static_cast<i16>(WorldMap::kHeight - 1));
    const float tx = cwx - static_cast<float>(ix);
    const float tz = cwz - static_cast<float>(iz);

    const float e00 = static_cast<float>(map.elev(ix,  iz));
    const float e10 = static_cast<float>(map.elev(ix1, iz));
    const float e01 = static_cast<float>(map.elev(ix,  iz1));
    const float e11 = static_cast<float>(map.elev(ix1, iz1));
    return lerpf(lerpf(e00, e10, tx), lerpf(e01, e11, tx), tz);
}

float SotaTerrain3D::sample_shadow(float wx, float wz) const noexcept
{
    return sample_grid_bilinear(shadow_, 1.0f, wx, wz);
}

u8 SotaTerrain3D::row0_sun_vis(i16 sx) const noexcept
{
    const i32 clamped = std::clamp<i32>(static_cast<i32>(sx), 12, 222);
    return row0_sun_vis_[static_cast<size_t>(clamped - 12)];
}

const u32 *SotaTerrain3D::active_pal_lut() const noexcept
{
    return active_pal_lut_;
}

float SotaTerrain3D::sample_ao(float wx, float wz) const noexcept
{
    return sample_grid_bilinear(ao_, 1.0f, wx, wz);
}

float SotaTerrain3D::sample_world_y(float wx, float wz) const noexcept
{
    return sample_bed_bicubic(wx, wz) * kHeightScale;
}

float SotaTerrain3D::bed_elev_at(i16 mx, i16 my) const noexcept
{
    if (bed_elev_.empty() || !WorldMap::in_bounds(mx, my)) {
        return 0.0f;
    }
    return bed_elev_[static_cast<size_t>(my) * static_cast<size_t>(WorldMap::kWidth) + static_cast<size_t>(mx)];
}

float SotaTerrain3D::river_surf_at(i16 mx, i16 my) const noexcept
{
    if (river_surf_.empty() || !WorldMap::in_bounds(mx, my)) {
        return 0.0f;
    }
    return river_surf_[static_cast<size_t>(my) * static_cast<size_t>(WorldMap::kWidth) + static_cast<size_t>(mx)];
}

bool SotaTerrain3D::is_river_at(i16 mx, i16 my) const noexcept
{
    if (is_river_.empty() || !WorldMap::in_bounds(mx, my)) {
        return false;
    }
    return is_river_[static_cast<size_t>(my) * static_cast<size_t>(WorldMap::kWidth) + static_cast<size_t>(mx)] != 0U;
}

float SotaTerrain3D::shadow_at(i16 mx, i16 my) const noexcept
{
    if (shadow_.empty() || !WorldMap::in_bounds(mx, my)) {
        return 1.0f;
    }
    return shadow_[static_cast<size_t>(my) * static_cast<size_t>(WorldMap::kWidth) + static_cast<size_t>(mx)];
}

float SotaTerrain3D::ao_at(i16 mx, i16 my) const noexcept
{
    if (ao_.empty() || !WorldMap::in_bounds(mx, my)) {
        return 1.0f;
    }
    return ao_[static_cast<size_t>(my) * static_cast<size_t>(WorldMap::kWidth) + static_cast<size_t>(mx)];
}

bool SotaTerrain3D::project_world(float wx, float wy, float wz,
                                  float &out_sx, float &out_sy, float &out_cz) const noexcept
{
    return camera_.project(wx, wy, wz, out_sx, out_sy, out_cz);
}

bool SotaTerrain3D::project_row0_slot(i16 rel_col, i16 width_tiles,
                                      i16 &out_sx, i16 &out_ground_sy,
                                      u8 &out_scale_16, float &out_cz) const noexcept
{
    if (!camera_.valid || cached_raw_elev_.empty()) {
        return false;
    }
    const i16 mx = static_cast<i16>(cam_x_ + rel_col);
    const i16 my = cam_z_;
    const i16 x_a = (width_tiles >= 3) ? static_cast<i16>(mx + 1) : mx;
    const i16 x_b = (width_tiles >= 2) ? static_cast<i16>(x_a + 1) : static_cast<i16>(mx + 1);

    auto raw_e = [&](i16 x, i16 y) -> float {
        const i16 cx = WorldMap::clamp_x(x);
        const i16 cy = WorldMap::clamp_y(y);
        return static_cast<float>(cached_raw_elev_[static_cast<size_t>(cy) * static_cast<size_t>(WorldMap::kWidth) +
                                                   static_cast<size_t>(cx)]);
    };

    const float avg_e = 0.25f * (raw_e(x_a, my) + raw_e(x_b, my) +
                                 raw_e(x_a, static_cast<i16>(my + 1)) +
                                 raw_e(x_b, static_cast<i16>(my + 1)));
    const float ground_y = std::max(avg_e * kHeightScale, kWaterLevel);
    const float wz = static_cast<float>(my) + 1.0f;

    float sx1 = 0.0f, sy1 = 0.0f, cz1 = 0.0f;
    float sx2 = 0.0f, sy2 = 0.0f, cz2 = 0.0f;
    if (!camera_.project(static_cast<float>(mx), ground_y, wz, sx1, sy1, cz1) ||
        !camera_.project(static_cast<float>(mx + 1), ground_y, wz, sx2, sy2, cz2)) {
        return false;
    }

    const float tile_px_w = sx2 - sx1;
    const i32 s16 = std::clamp<i32>(fast_round_i32(tile_px_w * 16.0f / 48.0f), 2, 16);
    out_sx        = static_cast<i16>(fast_round_i32(sx1));
    out_ground_sy = static_cast<i16>(fast_round_i32(sy1));
    out_scale_16  = static_cast<u8>(s16);
    out_cz        = cz1;
    return true;
}

float SotaTerrain3D::slot_ground_y(const WorldMap &map, i16 mx, i16 my, i16 width_tiles) const noexcept
{
    const i16 x_a = (width_tiles >= 3) ? static_cast<i16>(mx + 1) : mx;
    const i16 x_b = (width_tiles >= 2) ? static_cast<i16>(x_a + 1) : static_cast<i16>(mx + 1);
    const float e0 = static_cast<float>(map.elev(WorldMap::clamp_x(x_a), WorldMap::clamp_y(my)));
    const float e1 = static_cast<float>(map.elev(WorldMap::clamp_x(x_b), WorldMap::clamp_y(my)));
    const float e2 = static_cast<float>(map.elev(WorldMap::clamp_x(x_a), WorldMap::clamp_y(static_cast<i16>(my + 1))));
    const float e3 = static_cast<float>(map.elev(WorldMap::clamp_x(x_b), WorldMap::clamp_y(static_cast<i16>(my + 1))));
    const float avg_e = 0.25f * (e0 + e1 + e2 + e3);
    return std::max(avg_e * kHeightScale, kWaterLevel);
}

void SotaTerrain3D::render_terrain_pass(const WorldState &world, u32 *rgb_fb,
                                        const RectBuf &clip, i16 vw, bool is_mini)
{
    const SeasonPalette pal = make_season_palette(world.cur_season);
    const WorldMap &map = world.map;
    const i16 max_row = is_mini ? 12 : 24;
    const float half_fov_x = (is_mini ? 38.0f : 120.0f) / camera_.fx_px;

    auto fetch_mesh_vert = [&](i16 hx, i16 hz) -> MeshVert {
        const i16 chx = static_cast<i16>(std::clamp<i32>(hx, 0, kHalfGridW - 1));
        const i16 chz = static_cast<i16>(std::clamp<i32>(hz, 0, kHalfGridH - 1));
        const BakedVert &bv = baked_verts_[static_cast<size_t>(chz) * static_cast<size_t>(kHalfGridW) +
                                           static_cast<size_t>(chx)];
        MeshVert v;
        v.wx = static_cast<float>(hx) * 0.5f;
        v.wy = bv.wy;
        v.wz = static_cast<float>(hz) * 0.5f;
        v.r  = bv.r;
        v.g  = bv.g;
        v.b  = bv.b;
        camera_.world_to_cam(v.wx, v.wy, v.wz, v.cam_x, v.cam_y, v.cam_z);
        return v;
    };

    auto to_span_vert = [&](const MeshVert &mv) -> SpanVert {
        SpanVert sv;
        camera_.cam_to_screen(mv.cam_x, mv.cam_y, mv.cam_z, sv.sx, sv.sy);
        sv.cz = mv.cam_z;
        sv.wy = mv.wy;
        const Color3f fogged = apply_aerial_fog({ mv.r, mv.g, mv.b }, pal.fog, mv.wy, mv.cam_z);
        sv.r  = fogged.r;
        sv.g  = fogged.g;
        sv.b  = fogged.b;
        sv.u  = mv.wx * 8.0f;
        sv.v  = mv.wz * 8.0f;
        return sv;
    };

    auto emit_terrain_tri_pre = [&](const MeshVert &mv0, const SpanVert &sv0,
                                    const MeshVert &mv1, const SpanVert &sv1,
                                    const MeshVert &mv2, const SpanVert &sv2,
                                    bool cull_bf) {
        if (mv0.cam_z >= kNearPlaneZ && mv1.cam_z >= kNearPlaneZ && mv2.cam_z >= kNearPlaneZ) {
            rasterize_terrain_span_tri(sv0, sv1, sv2,
                                       clip, vw, rgb_fb, zbuf_.data(), ybuf_.data(), cull_bf);
            return;
        }
        std::array<MeshVert, 4> poly;
        const int cnt = clip_tri_near(mv0, mv1, mv2, poly);
        for (int ti = 1; ti + 1 < cnt; ti++) {
            rasterize_terrain_span_tri(to_span_vert(poly[0]),
                                       to_span_vert(poly[static_cast<size_t>(ti)]),
                                       to_span_vert(poly[static_cast<size_t>(ti + 1)]),
                                       clip, vw, rgb_fb, zbuf_.data(), ybuf_.data(), cull_bf);
        }
    };

    /* Smooth sunlit 3D foreground apron below row-0 edge:
     * - On flat/valley ground, continues seamlessly with exact row-0 color and perspective grain (zero seam).
     * - When standing next to a mountain crest immediately south (bot higher than top), clamps apron height
     *   to row-0's back edge and shades the south-facing slope in warm sunlit snow/rock (never a dark vertical wall). */
    const u8 season = (world.cur_season < 3U) ? world.cur_season : 0U;
    const Color3f apron_sun_col = (season == 2U)
        ? Color3f{ 196.0f, 206.0f, 224.0f }
        : ((season == 1U) ? Color3f{ 148.0f, 128.0f, 82.0f } : Color3f{ 96.0f, 134.0f, 64.0f });

    auto emit_foreground_apron = [&](const std::vector<MeshVert> &s_top,
                                     const std::vector<MeshVert> &s_bot,
                                     size_t nv) {
        auto make_apron_pair = [&](size_t idx, MeshVert &out_near, MeshVert &out_far) -> bool {
            const MeshVert &b = s_bot[idx];
            const MeshVert &t = s_top[idx];
            const bool climbing_south = (b.wy > t.wy + 0.08f);
            out_near = climbing_south ? t : b;
            if (out_near.cam_z < kNearPlaneZ) {
                return false;
            }
            if (climbing_south) {
                const float lum = 0.30f * out_near.r + 0.59f * out_near.g + 0.11f * out_near.b;
                if (lum < 145.0f) {
                    out_near.r = lerpf(out_near.r, apron_sun_col.r, 0.72f);
                    out_near.g = lerpf(out_near.g, apron_sun_col.g, 0.72f);
                    out_near.b = lerpf(out_near.b, apron_sun_col.b, 0.72f);
                }
            }
            out_far = out_near;
            out_far.wz = std::min(out_near.wz + 2.15f, camera_.eye_z - 0.55f);
            out_far.wy = std::min(out_near.wy - 0.12f, camera_.eye_y - 2.65f);
            camera_.world_to_cam(out_far.wx, out_far.wy, out_far.wz,
                                 out_far.cam_x, out_far.cam_y, out_far.cam_z);
            return out_far.cam_z >= kNearPlaneZ;
        };

        for (size_t i = 0; i + 1 < nv; i++) {
            MeshVert na, fa, nb, fb;
            if (!make_apron_pair(i, na, fa) || !make_apron_pair(i + 1, nb, fb)) {
                continue;
            }
            const SpanVert sna = to_span_vert(na);
            const SpanVert snb = to_span_vert(nb);
            if (sna.sy >= static_cast<float>(clip.y2 + 1) && snb.sy >= static_cast<float>(clip.y2 + 1)) {
                continue;
            }
            const SpanVert sfa = to_span_vert(fa);
            const SpanVert sfb = to_span_vert(fb);
            rasterize_terrain_span_tri(sna, snb, sfb, clip, vw, rgb_fb, zbuf_.data(), ybuf_.data(), false);
            rasterize_terrain_span_tri(sna, sfb, sfa, clip, vw, rgb_fb, zbuf_.data(), ybuf_.data(), false);
        }
    };

    /* Reusable shared row-strip buffers (pre-project SpanVert ONCE per vertex, never 6x per quad) */
    std::vector<MeshVert> strip_bot, strip_mid, strip_top;
    std::vector<SpanVert> span_bot,  span_mid,  span_top;

    /* Start strictly at row = 0 (wz <= cam_z + 1.0f): mountains behind the player never block the lens! */
    for (i16 row = 0; row <= max_row; row++) {
        const i16 my = static_cast<i16>(cam_z_ - row);
        if (my < 0 || my >= WorldMap::kHeight - 1) {
            continue;
        }
        const int sub = is_mini ? 1 : ((row <= 6) ? 2 : 1);
        const float approx_cz = std::max(1.5f, static_cast<float>(row) + 3.2f);
        const i16 half_cols = static_cast<i16>(fast_ceil_i32(approx_cz * half_fov_x)) + 3;
        const i16 min_col = static_cast<i16>(-half_cols);
        const i16 max_col = half_cols;

        const i16 mx_start = static_cast<i16>(cam_x_ + min_col);
        const i16 mx_end   = static_cast<i16>(cam_x_ + max_col);
        const i16 num_cols = static_cast<i16>(mx_end - mx_start + 1);
        if (num_cols <= 0) {
            continue;
        }

        if (sub == 2) {
            const size_t nv = static_cast<size_t>(num_cols) * 2U + 1U;
            strip_bot.resize(nv); strip_mid.resize(nv); strip_top.resize(nv);
            span_bot.resize(nv);  span_mid.resize(nv);  span_top.resize(nv);

            const i16 hz_top = static_cast<i16>(my * 2);
            const i16 hz_mid = static_cast<i16>(my * 2 + 1);
            const i16 hz_bot = static_cast<i16>(my * 2 + 2);

            for (size_t i = 0; i < nv; i++) {
                const i16 hx = static_cast<i16>(mx_start * 2 + static_cast<i16>(i));
                strip_top[i] = fetch_mesh_vert(hx, hz_top);
                strip_mid[i] = fetch_mesh_vert(hx, hz_mid);
                strip_bot[i] = fetch_mesh_vert(hx, hz_bot);
            }

            /* Watertight LOD stitching along back edge of row 6 (meeting row 7 sub=1) */
            if (!is_mini && row == 6) {
                for (size_t i = 1; i + 1 < nv; i += 2) {
                    strip_top[i] = lerp_mesh_vert(strip_top[i - 1], strip_top[i + 1], 0.5f);
                }
            }

            for (size_t i = 0; i < nv; i++) {
                if (strip_top[i].cam_z >= kNearPlaneZ) span_top[i] = to_span_vert(strip_top[i]);
                if (strip_mid[i].cam_z >= kNearPlaneZ) span_mid[i] = to_span_vert(strip_mid[i]);
                if (strip_bot[i].cam_z >= kNearPlaneZ) span_bot[i] = to_span_vert(strip_bot[i]);
            }

            if (row == 0) {
                emit_foreground_apron(strip_top, strip_bot, nv);
            }

            /* Emit front-facing (positive screen area) triangles for 2x2 sub-quads */
            for (i16 ci = 0; ci < num_cols; ci++) {
                const i16 mx = static_cast<i16>(mx_start + ci);
                if (mx < 0 || mx >= WorldMap::kWidth - 1) {
                    continue;
                }
                const size_t base_i = static_cast<size_t>(ci) * 2U;
                for (int sx = 0; sx < 2; sx++) {
                    const size_t idx = base_i + static_cast<size_t>(sx);
                    /* Front half-row (sz = 1: mid -> bot) */
                    {
                        const MeshVert &v00 = strip_mid[idx],     &v10 = strip_mid[idx + 1];
                        const MeshVert &v01 = strip_bot[idx],     &v11 = strip_bot[idx + 1];
                        const SpanVert &s00 = span_mid[idx],      &s10 = span_mid[idx + 1];
                        const SpanVert &s01 = span_bot[idx],      &s11 = span_bot[idx + 1];
                        if (((sx + 1) & 1) == 0) {
                            emit_terrain_tri_pre(v00, s00, v11, s11, v01, s01, true);
                            emit_terrain_tri_pre(v00, s00, v10, s10, v11, s11, true);
                        } else {
                            emit_terrain_tri_pre(v00, s00, v10, s10, v01, s01, true);
                            emit_terrain_tri_pre(v10, s10, v11, s11, v01, s01, true);
                        }
                    }
                    /* Back half-row (sz = 0: top -> mid) */
                    {
                        const MeshVert &v00 = strip_top[idx],     &v10 = strip_top[idx + 1];
                        const MeshVert &v01 = strip_mid[idx],     &v11 = strip_mid[idx + 1];
                        const SpanVert &s00 = span_top[idx],      &s10 = span_top[idx + 1];
                        const SpanVert &s01 = span_mid[idx],      &s11 = span_mid[idx + 1];
                        if ((sx & 1) == 0) {
                            emit_terrain_tri_pre(v00, s00, v11, s11, v01, s01, true);
                            emit_terrain_tri_pre(v00, s00, v10, s10, v11, s11, true);
                        } else {
                            emit_terrain_tri_pre(v00, s00, v10, s10, v01, s01, true);
                            emit_terrain_tri_pre(v10, s10, v11, s11, v01, s01, true);
                        }
                    }
                }
            }
        } else {
            const size_t nv = static_cast<size_t>(num_cols) + 1U;
            strip_top.resize(nv); strip_bot.resize(nv);
            span_top.resize(nv);  span_bot.resize(nv);
            const i16 hz_top = static_cast<i16>(my * 2);
            const i16 hz_bot = static_cast<i16>(my * 2 + 2);

            for (size_t i = 0; i < nv; i++) {
                const i16 hx = static_cast<i16>((mx_start + static_cast<i16>(i)) * 2);
                strip_top[i] = fetch_mesh_vert(hx, hz_top);
                strip_bot[i] = fetch_mesh_vert(hx, hz_bot);
                if (strip_top[i].cam_z >= kNearPlaneZ) span_top[i] = to_span_vert(strip_top[i]);
                if (strip_bot[i].cam_z >= kNearPlaneZ) span_bot[i] = to_span_vert(strip_bot[i]);
            }

            if (row == 0) {
                emit_foreground_apron(strip_top, strip_bot, nv);
            }

            for (i16 ci = 0; ci < num_cols; ci++) {
                const i16 mx = static_cast<i16>(mx_start + ci);
                if (mx < 0 || mx >= WorldMap::kWidth - 1) {
                    continue;
                }
                const size_t idx = static_cast<size_t>(ci);
                const bool diag = (map.flags(mx, my) & 4U) != 0U;
                const MeshVert &v00 = strip_top[idx], &v10 = strip_top[idx + 1];
                const MeshVert &v01 = strip_bot[idx], &v11 = strip_bot[idx + 1];
                const SpanVert &s00 = span_top[idx],  &s10 = span_top[idx + 1];
                const SpanVert &s01 = span_bot[idx],  &s11 = span_bot[idx + 1];
                if (!diag) {
                    emit_terrain_tri_pre(v00, s00, v11, s11, v01, s01, true);
                    emit_terrain_tri_pre(v00, s00, v10, s10, v11, s11, true);
                } else {
                    emit_terrain_tri_pre(v00, s00, v10, s10, v01, s01, true);
                    emit_terrain_tri_pre(v10, s10, v11, s11, v01, s01, true);
                }
            }
        }
    }
}

void SotaTerrain3D::render_water_pass(const WorldState &world, u32 *rgb_fb,
                                      const RectBuf &clip, i16 vw, bool is_mini)
{
    const SeasonPalette pal = make_season_palette(world.cur_season);
    const WorldMap &map = world.map;
    const i16 max_row = is_mini ? 12 : 24;
    const float half_fov_x = (is_mini ? 38.0f : 120.0f) / camera_.fx_px;
    const float time_s = static_cast<float>(world.sim_tick_count & 0xFFFFFU) * 0.14f;

    auto make_water_vert = [&](float wx, float wy, float wz, float sh) -> MeshVert {
        MeshVert v;
        v.wx     = wx;
        v.wy     = wy;
        v.wz     = wz;
        v.shadow = sh;
        camera_.world_to_cam(wx, wy, wz, v.cam_x, v.cam_y, v.cam_z);
        return v;
    };

    auto to_span_water = [&](const MeshVert &mv) -> SpanVert {
        SpanVert sv;
        camera_.cam_to_screen(mv.cam_x, mv.cam_y, mv.cam_z, sv.sx, sv.sy);
        sv.cz     = mv.cam_z;
        sv.wy     = mv.wy;
        sv.u      = mv.wx;
        sv.v      = mv.wz;
        sv.shadow = mv.shadow;
        return sv;
    };

    auto rasterize_water_span = [&](const SpanVert &v0, const SpanVert &v1, const SpanVert &v2,
                                    float flow_vx, float flow_vz, bool is_river_water,
                                    bool uncarved_live_flood) {
        if (std::fabs(tri_screen_area(v0, v1, v2)) <= 0.05f) {
            return;
        }
        SpanVert top = v0, mid = v1, bot = v2;
        if (mid.sy < top.sy) std::swap(top, mid);
        if (bot.sy < top.sy) std::swap(top, bot);
        if (bot.sy < mid.sy) std::swap(mid, bot);

        const float total_dy = bot.sy - top.sy;
        if (total_dy < 0.01f) {
            return;
        }
        const i16 y_start = std::max<i16>(clip.y1, static_cast<i16>(std::ceil(top.sy - 0.5f)));
        const i16 y_end   = std::min<i16>(clip.y2, static_cast<i16>(std::floor(bot.sy - 0.5f)));
        if (y_start > y_end) {
            return;
        }

        const float inv_total_dy = 1.0f / total_dy;
        const float upper_dy = mid.sy - top.sy;
        const float lower_dy = bot.sy - mid.sy;
        const float inv_upper_dy = (upper_dy > 1e-4f) ? (1.0f / upper_dy) : 0.0f;
        const float inv_lower_dy = (lower_dy > 1e-4f) ? (1.0f / lower_dy) : 0.0f;

        for (i16 py = y_start; py <= y_end; py++) {
            const float fy = static_cast<float>(py) + 0.5f;
            SpanVert left = lerp_span_vert(top, bot, clampf((fy - top.sy) * inv_total_dy, 0.0f, 1.0f));
            SpanVert right;
            if (fy < mid.sy && inv_upper_dy > 0.0f) {
                right = lerp_span_vert(top, mid, clampf((fy - top.sy) * inv_upper_dy, 0.0f, 1.0f));
            } else if (inv_lower_dy > 0.0f) {
                right = lerp_span_vert(mid, bot, clampf((fy - mid.sy) * inv_lower_dy, 0.0f, 1.0f));
            } else {
                right = mid;
            }
            if (left.sx > right.sx) {
                std::swap(left, right);
            }

            const i16 x_start = std::max<i16>(clip.x1, static_cast<i16>(std::ceil(left.sx - 0.5f)));
            const i16 x_end   = std::min<i16>(clip.x2, static_cast<i16>(std::floor(right.sx - 0.5f)));
            if (x_start > x_end) {
                continue;
            }

            const float span_x = right.sx - left.sx;
            const float inv_sx = (span_x > 1e-4f) ? (1.0f / span_x) : 0.0f;
            const float pre = (static_cast<float>(x_start) + 0.5f - left.sx) * inv_sx;

            float cz = left.cz + (right.cz - left.cz) * pre;
            float wy = left.wy + (right.wy - left.wy) * pre;
            float wx = left.u  + (right.u  - left.u)  * pre;
            float wz = left.v  + (right.v  - left.v)  * pre;
            float sh = left.shadow + (right.shadow - left.shadow) * pre;
            const float dcz = (right.cz - left.cz) * inv_sx;
            const float dwy = (right.wy - left.wy) * inv_sx;
            const float dwx = (right.u  - left.u)  * inv_sx;
            const float dwz = (right.v  - left.v)  * inv_sx;
            const float dsh = (right.shadow - left.shadow) * inv_sx;

            u32   *fb_row = rgb_fb      + static_cast<size_t>(py) * static_cast<size_t>(kFbWidth);
            float *z_row  = zbuf_.data() + static_cast<size_t>(py - clip.y1) * static_cast<size_t>(vw);
            float *y_row  = ybuf_.data() + static_cast<size_t>(py - clip.y1) * static_cast<size_t>(vw);

            for (i16 px = x_start; px <= x_end; px++) {
                const size_t xi = static_cast<size_t>(px - clip.x1);
                if (cz <= z_row[xi] + 0.002f) {
                    float bed_wy = y_row[xi];
                    if (uncarved_live_flood && bed_wy > wy - 0.04f) {
                        bed_wy = wy - 0.16f;
                    }
                    if (wy - bed_wy > 0.001f) {
                        const Color3f col = shade_water_fragment(
                            pal, fb_row[px],
                            camera_.eye_x, camera_.eye_y, camera_.eye_z,
                            wx, wy, wz, bed_wy, clampf(sh, 0.0f, 1.0f), cz,
                            flow_vx, flow_vz, time_s, is_river_water);
                        fb_row[px] = pack_rgb32(col.r, col.g, col.b);
                        z_row[xi]  = cz;
                    }
                }
                cz += dcz;
                wy += dwy;
                wx += dwx;
                wz += dwz;
                sh += dsh;
            }
        }
    };

    auto rasterize_water_tri = [&](const MeshVert &mv0, const MeshVert &mv1, const MeshVert &mv2,
                                   float flow_vx, float flow_vz, bool is_river_water,
                                   bool uncarved_live_flood) {
        if (mv0.cam_z >= kNearPlaneZ && mv1.cam_z >= kNearPlaneZ && mv2.cam_z >= kNearPlaneZ) {
            rasterize_water_span(to_span_water(mv0), to_span_water(mv1), to_span_water(mv2),
                                 flow_vx, flow_vz, is_river_water, uncarved_live_flood);
            return;
        }
        std::array<MeshVert, 4> poly;
        const int cnt = clip_tri_near(mv0, mv1, mv2, poly);
        for (int ti = 1; ti + 1 < cnt; ti++) {
            rasterize_water_span(to_span_water(poly[0]),
                                 to_span_water(poly[static_cast<size_t>(ti)]),
                                 to_span_water(poly[static_cast<size_t>(ti + 1)]),
                                 flow_vx, flow_vz, is_river_water, uncarved_live_flood);
        }
    };

    for (i16 row = 0; row <= max_row; row++) {
        const i16 my = static_cast<i16>(cam_z_ - row);
        const bool in_y = (my >= 0 && my < WorldMap::kHeight - 1);
        const float approx_cz = std::max(1.5f, static_cast<float>(row) + 3.2f);
        const i16 half_cols = static_cast<i16>(std::ceil(approx_cz * half_fov_x)) + 5;
        const i16 min_col = static_cast<i16>(-half_cols);
        const i16 max_col = half_cols;

        for (i16 col = min_col; col <= max_col; col++) {
            const i16 mx = static_cast<i16>(cam_x_ + col);
            const bool in_x = (mx >= 0 && mx < WorldMap::kWidth - 1);
            const bool in_map_tile = in_x && in_y;

            const i16 cmx = WorldMap::clamp_x(mx);
            const i16 cmy = WorldMap::clamp_y(my);
            const i8 e00 = in_map_tile ? map.elev(mx, my) : map.elev(cmx, cmy);
            const i8 e10 = in_map_tile ? map.elev(static_cast<i16>(mx + 1), my) : e00;
            const i8 e01 = in_map_tile ? map.elev(mx, static_cast<i16>(my + 1)) : e00;
            const i8 e11 = in_map_tile ? map.elev(static_cast<i16>(mx + 1), static_cast<i16>(my + 1)) : e00;

            if (!in_map_tile && e00 > 0) {
                continue;
            }

            /* Early-out dry tiles before fetching 4 shadows */
            const i8 min_e = std::min({ e00, e10, e01, e11 });
            const bool touches_sea = (min_e == 0);
            const u16 fl = in_map_tile ? map.flags(mx, my) : 0U;
            const u8 wm = static_cast<u8>(fl & 3U);
            if (!touches_sea && wm == 0U) {
                continue;
            }

            const float sh00 = shadow_at(in_map_tile ? mx : cmx, in_map_tile ? my : cmy);
            const float sh10 = in_map_tile ? shadow_at(static_cast<i16>(mx + 1), my) : sh00;
            const float sh01 = in_map_tile ? shadow_at(mx, static_cast<i16>(my + 1)) : sh00;
            const float sh11 = in_map_tile ? shadow_at(static_cast<i16>(mx + 1), static_cast<i16>(my + 1)) : sh00;

            /* Pass 2A: Flat sea/lake plane at kWaterLevel over tiles touching sea (elev == 0) */
            if (touches_sea) {
                const float wx0 = static_cast<float>(mx);
                const float wx1 = static_cast<float>(mx + 1);
                const float wz0 = static_cast<float>(my);
                const float wz1 = static_cast<float>(my + 1);
                const MeshVert v00 = make_water_vert(wx0, kWaterLevel, wz0, sh00);
                const MeshVert v10 = make_water_vert(wx1, kWaterLevel, wz0, sh10);
                const MeshVert v01 = make_water_vert(wx0, kWaterLevel, wz1, sh01);
                const MeshVert v11 = make_water_vert(wx1, kWaterLevel, wz1, sh11);
                rasterize_water_tri(v00, v11, v01, 0.0f, 0.0f, false, false);
                rasterize_water_tri(v00, v10, v11, 0.0f, 0.0f, false, false);
            }

            if (!in_map_tile || wm == 0U) {
                continue;
            }

            /* Pass 2B: Live sloped inland river triangles (reads live world.map.water_mask directly per frame) */
            const bool diag = (fl & 4U) != 0U;

            const bool uncarved_live = !is_river_at(mx, my);
            const float live_lift = uncarved_live ? 0.022f : 0.0f;
            auto surf_y = [&](i8 e) -> float {
                if (e == 0) {
                    return kWaterLevel;
                }
                return std::max(kWaterLevel, static_cast<float>(e) * kHeightScale) + live_lift;
            };
            const float wx0 = static_cast<float>(mx);
            const float wx1 = static_cast<float>(mx + 1);
            const float wz0 = static_cast<float>(my);
            const float wz1 = static_cast<float>(my + 1);

            const float wy00 = surf_y(e00);
            const float wy10 = surf_y(e10);
            const float wy01 = surf_y(e01);
            const float wy11 = surf_y(e11);
            float fvx = (static_cast<float>(e00 + e01) - static_cast<float>(e10 + e11)) * 0.25f;
            float fvz = (static_cast<float>(e00 + e10) - static_cast<float>(e01 + e11)) * 0.25f;
            const float flen2 = fvx * fvx + fvz * fvz;
            if (flen2 > 0.01f) {
                const float inv_fl = fast_inv_sqrt(flen2);
                fvx *= inv_fl * 1.4f;
                fvz *= inv_fl * 1.4f;
            } else {
                fvx = 0.0f;
                fvz = 1.0f;
            }

            auto emit_river_tri = [&](i8 ea, i8 eb, i8 ec,
                                      float wxa, float wya, float wza, float sha,
                                      float wxb, float wyb, float wzb, float shb,
                                      float wxc, float wyc, float wzc, float shc) {
                /* Pure sea-level (0,0,0) triangles already shaded by Pass 2A */
                if (ea == 0 && eb == 0 && ec == 0 && touches_sea) {
                    return;
                }
                /* Keep river surface flat when a high dry bank corner meets a river bend */
                const i8 min_tri_e = std::min({ ea, eb, ec });
                const i8 max_tri_e = std::max({ ea, eb, ec });
                if (max_tri_e - min_tri_e > 8) {
                    const float cap_y = surf_y(min_tri_e);
                    wya = std::min(wya, cap_y);
                    wyb = std::min(wyb, cap_y);
                    wyc = std::min(wyc, cap_y);
                }
                const MeshVert va = make_water_vert(wxa, wya, wza, sha);
                const MeshVert vb = make_water_vert(wxb, wyb, wzb, shb);
                const MeshVert vc = make_water_vert(wxc, wyc, wzc, shc);
                rasterize_water_tri(va, vb, vc, fvx, fvz, true, uncarved_live);
            };

            if (!diag) {
                if ((wm & 1U) != 0U) {
                    emit_river_tri(e00, e11, e01,
                                   wx0, wy00, wz0, sh00,
                                   wx1, wy11, wz1, sh11,
                                   wx0, wy01, wz1, sh01);
                }
                if ((wm & 2U) != 0U) {
                    emit_river_tri(e00, e11, e10,
                                   wx0, wy00, wz0, sh00,
                                   wx1, wy11, wz1, sh11,
                                   wx1, wy10, wz0, sh10);
                }
            } else {
                if ((wm & 1U) != 0U) {
                    emit_river_tri(e01, e10, e00,
                                   wx0, wy01, wz1, sh01,
                                   wx1, wy10, wz0, sh10,
                                   wx0, wy00, wz0, sh00);
                }
                if ((wm & 2U) != 0U) {
                    emit_river_tri(e01, e10, e11,
                                   wx0, wy01, wz1, sh01,
                                   wx1, wy10, wz0, sh10,
                                   wx1, wy11, wz1, sh11);
                }
            }
        }
    }
}

void SotaTerrain3D::render_objects_pass(const WorldState &world, HudState &hud,
                                        AssetStore &assets, SpriteBlitter &blitter,
                                        const u32 *pal_lut, u32 *rgb_fb,
                                        const RectBuf &clip, i16 vw, bool is_mini)
{
    const WorldMap &map = world.map;
    const i16 max_row = is_mini ? 4 : 10;
    const float half_fov_x = (is_mini ? 38.0f : 120.0f) / camera_.fx_px;

    if (!is_mini) {
        hud.wall_block_count = 0U;
    }

    auto project_point_s16 = [&](float wx, float wy, float wz,
                                 i16 &out_sx, i16 &out_sy, u8 &out_s16, float &out_cz,
                                 float &out_tile_px_w) -> bool {
        float sx1 = 0.0f, sy1 = 0.0f, cz1 = 0.0f;
        float sx2 = 0.0f, sy2 = 0.0f, cz2 = 0.0f;
        if (!camera_.project(wx, wy, wz, sx1, sy1, cz1) ||
            !camera_.project(wx + 1.0f, wy, wz, sx2, sy2, cz2)) {
            return false;
        }
        out_tile_px_w = sx2 - sx1;
        out_sx = static_cast<i16>(fast_round_i32(sx1));
        out_sy = static_cast<i16>(fast_round_i32(sy1));
        out_s16 = static_cast<u8>(std::clamp<i32>(fast_round_i32(out_tile_px_w * 16.0f / 48.0f), 2, 16));
        out_cz = cz1;
        return true;
    };

    auto draw_wall_edge = [&](u8 bldg, i16 ax, i16 ay, u8 as16,
                              i16 bx, i16 by, u8 bs16, float cz, float sun_vis) {
        if (std::abs(ax - bx) <= 1 && assets.bldg_sprites_a[bldg][1] != nullptr) {
            blitter.blit_column_rgb32_zbuf(
                assets.bldg_sprites_a[bldg][1], ax,
                static_cast<i16>(ay - ((56 * static_cast<i32>(as16)) >> 4)), as16,
                static_cast<i16>(by - ((56 * static_cast<i32>(bs16)) >> 4)), bs16,
                clip, rgb_fb, zbuf_.data(), vw, pal_lut, cz, sun_vis);
        } else if (assets.bldg_sprites_a[bldg][0] != nullptr) {
            blitter.blit_slanted_rgb32_zbuf(
                assets.bldg_sprites_a[bldg][0],
                ax, ay, as16, bx, by, bs16,
                clip, 0, rgb_fb, zbuf_.data(), vw, pal_lut, cz, sun_vis);
        }
    };

    for (i16 row = max_row; row >= 0; row--) {
        const i16 my = static_cast<i16>(cam_z_ - row);
        if (my < 0 || my >= WorldMap::kHeight - 1) {
            continue;
        }
        const float approx_cz = std::max(1.5f, static_cast<float>(row) + 3.2f);
        const i16 half_cols = static_cast<i16>(std::ceil(approx_cz * half_fov_x)) + 2;
        const i16 scan_min = static_cast<i16>(-half_cols - 3);
        const i16 scan_max = static_cast<i16>(half_cols + 1);

        if (pal_lut != nullptr) {
            for (u8 pass = 0U; pass < 2U; pass++) {
                for (i16 col = scan_min; col <= scan_max; col++) {
                    const i16 mx = static_cast<i16>(cam_x_ + col);
                    if (!map.in_bounds(mx, my)) {
                        continue;
                    }
                    const u16 tile_idx = map.obj(mx, my);
                    if (tile_idx >= world.tile_defs.size()) {
                        continue;
                    }
                    const u8 bldg = world.tile_defs[tile_idx].bldg_id;
                    const u16 bldg_stage = static_cast<u16>(world.tile_defs[tile_idx].condition);
                    if (bldg == 0U || bldg >= 248U) {
                        continue;
                    }
                    const bool is_ground_layer = (kBldgDefs[bldg].flags & to_raw(BldgFlag::GroundLayer)) != 0U;
                    if ((pass == 0U && !is_ground_layer) || (pass != 0U && is_ground_layer)) {
                        continue;
                    }

                    const i16 w_tiles = static_cast<i16>(kBldgDefs[bldg].width_tiles);
                    const float ground_y = slot_ground_y(map, mx, my, w_tiles);
                    const float sun_vis = sample_shadow(static_cast<float>(mx) + 0.5f * static_cast<float>(w_tiles),
                                                        static_cast<float>(my) + 0.5f);

                    if (kBldgDefs[bldg].wall_flags == 0U) {
                        i16 sx = 0, ground_sy = 0;
                        u8 scale_16 = 16U;
                        float cz = 0.0f, tile_px_w = 48.0f;
                        if (!project_point_s16(static_cast<float>(mx), ground_y, static_cast<float>(my) + 1.0f,
                                               sx, ground_sy, scale_16, cz, tile_px_w)) {
                            continue;
                        }

                        if (!is_ground_layer) {
                            const i16 shadow_cx = static_cast<i16>(fast_round_i32(
                                static_cast<float>(sx) + static_cast<float>(w_tiles) * tile_px_w * 0.5f));
                            const i16 shadow_cy = static_cast<i16>(ground_sy - 2);
                            const i16 rx = static_cast<i16>(std::max<i32>(3, fast_round_i32(
                                tile_px_w * static_cast<float>(w_tiles) * 0.42f)));
                            const i16 ry = static_cast<i16>(std::max<i32>(2, fast_round_i32(
                                tile_px_w * 0.16f)));
                            SpriteBlitter::draw_contact_shadow_zbuf(rgb_fb, zbuf_.data(), vw, clip,
                                                                    shadow_cx, shadow_cy, rx, ry,
                                                                    cz + 0.05f, sun_vis);
                        }

                        const i16 y_anchor = static_cast<i16>(ground_sy - ((56 * static_cast<i32>(scale_16)) >> 4));
                        if ((kBldgDefs[bldg].flags & to_raw(BldgFlag::Tree)) != 0U) {
                            const size_t s_idx = (world.cur_season < 3U) ? static_cast<size_t>(world.cur_season) : 0U;
                            void *spr = resolve_ptr(assets.bldg_sprites_a[bldg][s_idx], assets.bldg_sprites_a[bldg][1]);
                            if (spr != nullptr) {
                                blitter.blit_rgb32_zbuf(spr, sx, y_anchor, clip, scale_16, 0,
                                                        rgb_fb, zbuf_.data(), vw, pal_lut, cz, sun_vis);
                            }
                        } else {
                            const size_t side = (col < -1) ? 0U : ((col > 0) ? 2U : 1U);
                            void *spr_a = resolve_ptr(assets.bldg_sprites_a[bldg][side], assets.bldg_sprites_a[bldg][1]);
                            void *spr_b = resolve_ptr(assets.bldg_sprites_b[bldg][side], assets.bldg_sprites_b[bldg][1]);
                            if (spr_b == nullptr || row > 2 || bldg_stage > 7U) {
                                if (spr_a != nullptr) {
                                    blitter.blit_rgb32_zbuf(spr_a, sx, y_anchor, clip, scale_16, 0,
                                                            rgb_fb, zbuf_.data(), vw, pal_lut, cz, sun_vis);
                                }
                            } else {
                                blitter.blit_rgb32_zbuf(spr_b, sx, y_anchor, clip, scale_16, 0,
                                                        rgb_fb, zbuf_.data(), vw, pal_lut, cz, sun_vis);
                                if (bldg_stage > 1U && spr_a != nullptr) {
                                    blitter.blit_tinted_rgb32_zbuf(spr_a, sx, y_anchor, clip, scale_16, 0,
                                                                   0U, static_cast<u8>((bldg_stage * 255U) >> 3), 0U,
                                                                   rgb_fb, zbuf_.data(), vw, pal_lut, cz, sun_vis);
                                }
                            }
                        }
                    } else {
                        const float y_fl = std::max(static_cast<float>(map.elev(WorldMap::clamp_x(mx), WorldMap::clamp_y(static_cast<i16>(my + 1)))) * kHeightScale, kWaterLevel);
                        const float y_fr = std::max(static_cast<float>(map.elev(WorldMap::clamp_x(static_cast<i16>(mx + 1)), WorldMap::clamp_y(static_cast<i16>(my + 1)))) * kHeightScale, kWaterLevel);
                        const float y_bl = std::max(static_cast<float>(map.elev(WorldMap::clamp_x(mx), WorldMap::clamp_y(my))) * kHeightScale, kWaterLevel);
                        const float y_br = std::max(static_cast<float>(map.elev(WorldMap::clamp_x(static_cast<i16>(mx + 1)), WorldMap::clamp_y(my))) * kHeightScale, kWaterLevel);

                        i16 fl_x = 0, fl_y = 0, fr_x = 0, fr_y = 0, bl_x = 0, bl_y = 0, br_x = 0, br_y = 0;
                        u8  fl_s = 16, fr_s = 16, bl_s = 12, br_s = 12;
                        float fl_cz = 0.0f, fr_cz = 0.0f, bl_cz = 0.0f, br_cz = 0.0f;
                        float tw_dummy = 0.0f;

                        if (!project_point_s16(static_cast<float>(mx), y_fl, static_cast<float>(my) + 1.0f, fl_x, fl_y, fl_s, fl_cz, tw_dummy) ||
                            !project_point_s16(static_cast<float>(mx + 1), y_fr, static_cast<float>(my) + 1.0f, fr_x, fr_y, fr_s, fr_cz, tw_dummy) ||
                            !project_point_s16(static_cast<float>(mx), y_bl, static_cast<float>(my), bl_x, bl_y, bl_s, bl_cz, tw_dummy) ||
                            !project_point_s16(static_cast<float>(mx + 1), y_br, static_cast<float>(my), br_x, br_y, br_s, br_cz, tw_dummy)) {
                            continue;
                        }

                        if ((kBldgDefs[bldg].wall_flags & 0x10U) != 0U) {
                            void *spr_a = resolve_ptr(assets.bldg_sprites_a[bldg][1], assets.bldg_sprites_b[bldg][1]);
                            void *spr_b = resolve_ptr(assets.bldg_sprites_b[bldg][1], spr_a);
                            if (spr_a != nullptr) {
                                const i16 fy_l = static_cast<i16>(fl_y - ((56 * static_cast<i32>(fl_s)) >> 4));
                                const i16 fy_r = static_cast<i16>(fr_y - ((56 * static_cast<i32>(fr_s)) >> 4));
                                const i16 by_l = static_cast<i16>(bl_y - ((56 * static_cast<i32>(bl_s)) >> 4));
                                const i16 by_r = static_cast<i16>(br_y - ((56 * static_cast<i32>(br_s)) >> 4));
                                for (i16 k = 0; k < 6; k++) {
                                    blitter.blit_foliage_line_rgb32_zbuf(
                                        spr_a, spr_b,
                                        static_cast<i16>((fl_x * (5 - k)) / 5 + (fr_x * k) / 5),
                                        static_cast<i16>((fy_l * (5 - k)) / 5 + (fy_r * k) / 5),
                                        fl_s,
                                        static_cast<i16>((bl_x * (5 - k)) / 5 + (br_x * k) / 5),
                                        static_cast<i16>((by_l * (5 - k)) / 5 + (by_r * k) / 5),
                                        bl_s,
                                        clip, static_cast<u8>(bldg_stage),
                                        rgb_fb, zbuf_.data(), vw, pal_lut, fl_cz, sun_vis);
                                }
                            }
                        }

                        if ((kBldgDefs[bldg].wall_flags & 0x0AU) != 0U) {
                            draw_wall_edge(bldg, fl_x, fl_y, fl_s, bl_x, bl_y, bl_s, fl_cz, sun_vis);
                        }

                        if ((kBldgDefs[bldg].wall_flags & 0x08U) != 0U) {
                            draw_wall_edge(bldg, fr_x, fr_y, fr_s, br_x, br_y, br_s, fr_cz, sun_vis);
                        }

                        if (((kBldgDefs[bldg].wall_flags & 0x04U) != 0U ||
                             ((kBldgDefs[bldg].wall_flags & 0x01U) != 0U && row != 0)) &&
                            assets.bldg_sprites_a[bldg][0] != nullptr) {
                            blitter.blit_slanted_rgb32_zbuf(
                                assets.bldg_sprites_a[bldg][0],
                                fl_x, fl_y, fl_s, fr_x, fr_y, fr_s,
                                clip, 0, rgb_fb, zbuf_.data(), vw, pal_lut, fl_cz, sun_vis);
                        }
                    }
                }
            }
        }
    }

    /* Emit row-0 foreground wall_block_cols & posts (matching Terrain3DRenderer::draw_foreground) */
    if (!is_mini) {
        const i16 row0_y = cam_z_;
        for (i16 col = -3; col <= 3; col++) {
            const i16 mx = static_cast<i16>(cam_x_ + col);
            if (!map.in_bounds(mx, row0_y)) {
                continue;
            }
            const u16 tile_idx = map.obj(mx, row0_y);
            if (tile_idx >= world.tile_defs.size()) {
                continue;
            }
            const u8 bldg = world.tile_defs[tile_idx].bldg_id;
            if (bldg == 0U || bldg >= 248U || (kBldgDefs[bldg].wall_flags & 2U) == 0U) {
                continue;
            }
            const float fy = std::max(
                static_cast<float>(map.elev(WorldMap::clamp_x(mx), WorldMap::clamp_y(static_cast<i16>(row0_y + 1)))) * kHeightScale,
                kWaterLevel);
            i16 sx = 0, gsy = 0;
            u8 s16 = 16U;
            float cz = 0.0f, tw = 48.0f;
            if (project_point_s16(static_cast<float>(mx), fy, static_cast<float>(row0_y) + 1.0f,
                                  sx, gsy, s16, cz, tw)) {
                if (pal_lut != nullptr && assets.bldg_sprites_a[bldg][1] != nullptr) {
                    const float sun_vis = sample_shadow(static_cast<float>(mx), static_cast<float>(row0_y) + 1.0f);
                    const i16 y1 = static_cast<i16>(gsy - ((56 * static_cast<i32>(s16)) >> 4));
                    blitter.blit_column_rgb32_zbuf(assets.bldg_sprites_a[bldg][1],
                                                   sx, y1, s16, 99, s16,
                                                   clip, rgb_fb, zbuf_.data(), vw, pal_lut, cz, sun_vis);
                }
                if (hud.wall_block_count < hud.wall_block_cols.size()) {
                    hud.wall_block_cols[hud.wall_block_count++] = static_cast<i16>(sx - 12);
                }
            }
        }
        populate_row0_hud(world, hud);
    }
}

void SotaTerrain3D::populate_row0_hud(const WorldState &world, HudState &hud) noexcept
{
    const WorldMap &map = world.map;
    const float wz = static_cast<float>(cam_z_) + 1.0f;

    hud.terrain_y.fill(134U);
    hud.terrain_slope.fill(0);
    hud.terrain_land.fill(1U);
    row0_sun_vis_.fill(255U);

    for (i16 col = -4; col <= 4; col++) {
        const i16 mx = static_cast<i16>(cam_x_ + col);
        const i16 my = cam_z_;
        const float y_l = std::max(
            static_cast<float>(map.elev(WorldMap::clamp_x(mx), WorldMap::clamp_y(static_cast<i16>(my + 1)))) * kHeightScale,
            0.0f);
        const float y_r = std::max(
            static_cast<float>(map.elev(WorldMap::clamp_x(static_cast<i16>(mx + 1)), WorldMap::clamp_y(static_cast<i16>(my + 1)))) * kHeightScale,
            0.0f);

        float sx1 = 0.0f, sy1 = 0.0f, cz1 = 0.0f;
        float sx2 = 0.0f, sy2 = 0.0f, cz2 = 0.0f;
        if (!camera_.project(static_cast<float>(mx), y_l, wz, sx1, sy1, cz1) ||
            !camera_.project(static_cast<float>(mx + 1), y_r, wz, sx2, sy2, cz2)) {
            continue;
        }

        const i16 ix1 = static_cast<i16>(std::floor(sx1));
        const i16 ix2 = static_cast<i16>(std::ceil(sx2));
        const float span_x = std::max(1.0f, sx2 - sx1);
        const i16 slope_val = static_cast<i16>(std::clamp<i32>(fast_round_i32(sy1 - sy2), -127, 127));
        const u16 land_flag = (map.water_mask(WorldMap::clamp_x(mx), WorldMap::clamp_y(static_cast<i16>(my + 1))) == 0U)
            ? 1U : 0U;

        for (i16 sx = ix1; sx <= ix2; sx++) {
            if (sx >= 12 && sx <= 222) {
                const float t = clampf((static_cast<float>(sx) - sx1) / span_x, 0.0f, 1.0f);
                const i32 raw_sy = fast_round_i32(lerpf(sy1, sy2, t));
                const size_t hi = static_cast<size_t>(sx - 12);
                hud.terrain_y[hi]     = static_cast<u16>(std::clamp<i32>(raw_sy, 36, 148));
                hud.terrain_slope[hi] = slope_val;
                hud.terrain_land[hi]  = land_flag;
                const float sv = sample_shadow(static_cast<float>(mx) + t, wz);
                row0_sun_vis_[hi] = static_cast<u8>(std::clamp<i32>(fast_round_i32(sv * 255.0f), 0, 255));
            }
        }
    }
}

void SotaTerrain3D::render_viewport(const WorldState &world, HudState &hud, AssetStore &assets,
                                    SpriteBlitter &blitter, IVideo &video,
                                    const RectBuf &clip, bool is_mini)
{
    u32 *rgb_fb = video.truecolor_back_fb();
    if (rgb_fb == nullptr) {
        return;
    }

    const RectBuf vp = clamp_clip_rect(clip);
    if (vp.x1 > vp.x2 || vp.y1 > vp.y2) {
        return;
    }

    const i16 vw = static_cast<i16>(vp.x2 - vp.x1 + 1);
    const i16 vh = static_cast<i16>(vp.y2 - vp.y1 + 1);
    const size_t z_count = static_cast<size_t>(vw) * static_cast<size_t>(vh);
    if (zbuf_.size() < z_count) {
        zbuf_.resize(z_count);
        ybuf_.resize(z_count);
    }
    std::fill_n(zbuf_.data(), z_count, 1e9f);
    std::fill_n(ybuf_.data(), z_count, -99.0f);

    ensure_lighting_cache(world);
    ensure_baked_verts(world);
    setup_camera(world, vp, is_mini);

    const u32 *pal_lut = resolve_season_pal_lut(world, assets, video);
    active_pal_lut_ = pal_lut;

    render_sky_and_horizon(world, assets, pal_lut, rgb_fb, vp, is_mini);
    render_terrain_pass(world, rgb_fb, vp, vw, is_mini);
    render_water_pass(world, rgb_fb, vp, vw, is_mini);
    render_objects_pass(world, hud, assets, blitter, pal_lut, rgb_fb, vp, vw, is_mini);
}

} // namespace stronghold
