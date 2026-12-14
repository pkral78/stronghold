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
constexpr float kPi          = 3.14159265358979323846f;
constexpr float kTwoPi       = 6.28318530717958647692f;
constexpr float kNearPlaneZ  = 0.08f;
constexpr float kSunRawX     = -0.68f;
constexpr float kSunRawY     = 0.52f;
constexpr float kSunRawZ     = 0.50f;
constexpr float kSunInvLen   = 1.0043475f; /* 1 / sqrt(0.68^2 + 0.52^2 + 0.50^2) */
constexpr float kSunDirX     = kSunRawX * kSunInvLen;
constexpr float kSunDirY     = kSunRawY * kSunInvLen;
constexpr float kSunDirZ     = kSunRawZ * kSunInvLen;

struct Vec3f {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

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
    float nx     = 0.0f;
    float ny     = 1.0f;
    float nz     = 0.0f;
    float shadow = 1.0f;
    float ao     = 1.0f;
    float raw_e  = 0.0f;
    float trough = 0.0f;
};

struct ScreenVert {
    float sx      = 0.0f;
    float sy      = 0.0f;
    float inv_z   = 1.0f;
    float wx_z    = 0.0f;
    float wy_z    = 0.0f;
    float wz_z    = 0.0f;
    float nx_z    = 0.0f;
    float ny_z    = 1.0f;
    float nz_z    = 0.0f;
    float sh_z    = 1.0f;
    float ao_z    = 1.0f;
    float re_z    = 0.0f;
    float tr_z    = 0.0f;
    i64   sx_q4   = 0;
    i64   sy_q4   = 0;
};

struct TriRaster {
    i16   x1   = 0;
    i16   y1   = 0;
    i16   x2   = 0;
    i16   y2   = 0;
    i64   area = 0;
    float inv_area = 0.0f;
    i64   w0_row = 0;
    i64   w1_row = 0;
    i64   w2_row = 0;
    i64   dx0 = 0, dx1 = 0, dx2 = 0;
    i64   dy0 = 0, dy1 = 0, dy2 = 0;
    i64   b0  = 0, b1  = 0, b2  = 0;
    ScreenVert v0{};
    ScreenVert v1{};
    ScreenVert v2{};
    bool  valid = false;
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

inline i32 fast_round_i32(float x) noexcept
{
    return static_cast<i32>((x >= 0.0f) ? (x + 0.5f) : (x - 0.5f));
}

inline i64 fast_round_i64(float x) noexcept
{
    return static_cast<i64>((x >= 0.0f) ? (x + 0.5f) : (x - 0.5f));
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
    const float scaled = rad * (256.0f / kTwoPi);
    const float fl = std::floor(scaled);
    const float frac = scaled - fl;
    const u32 idx = static_cast<u32>(static_cast<i32>(fl)) & 255U;
    const auto &lut = sin_lut();
    return lut[idx] + (lut[idx + 1U] - lut[idx]) * frac;
}

[[maybe_unused]] inline float fast_cos_lut(float rad) noexcept
{
    return fast_sin_lut(rad + (kPi * 0.5f));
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
    const float fx = std::floor(x);
    const float fz = std::floor(z);
    const i32 ix = static_cast<i32>(fx);
    const i32 iz = static_cast<i32>(fz);
    const float tx = x - fx;
    const float tz = z - fz;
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
            {  78.0f,  80.0f,  92.0f }, /* rock_dark */
            { 106.0f, 106.0f, 118.0f }, /* rock_mid */
            { 144.0f, 146.0f, 158.0f }, /* rock_light */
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
    v.nx     = lerpf(a.nx,     b.nx,     t);
    v.ny     = lerpf(a.ny,     b.ny,     t);
    v.nz     = lerpf(a.nz,     b.nz,     t);
    v.shadow = lerpf(a.shadow, b.shadow, t);
    v.ao     = lerpf(a.ao,     b.ao,     t);
    v.raw_e  = lerpf(a.raw_e,  b.raw_e,  t);
    v.trough = lerpf(a.trough, b.trough, t);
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

inline i64 edge_fn_q4(const ScreenVert &a, const ScreenVert &b, i64 px_q4, i64 py_q4) noexcept
{
    return (b.sx_q4 - a.sx_q4) * (py_q4 - a.sy_q4) - (b.sy_q4 - a.sy_q4) * (px_q4 - a.sx_q4);
}

inline bool is_top_left_edge(const ScreenVert &a, const ScreenVert &b) noexcept
{
    return (b.sy_q4 == a.sy_q4 && b.sx_q4 > a.sx_q4) || (b.sy_q4 < a.sy_q4);
}

bool setup_tri_raster(const ScreenVert &sv0, const ScreenVert &sv1, const ScreenVert &sv2,
                      const RectBuf &clip, TriRaster &out) noexcept
{
    ScreenVert a = sv0;
    ScreenVert b = sv1;
    ScreenVert c = sv2;

    i64 area = edge_fn_q4(a, b, c.sx_q4, c.sy_q4);
    if (area == 0) {
        return false;
    }
    if (area < 0) {
        std::swap(b, c);
        area = -area;
    }

    const i64 min_qx = std::min({ a.sx_q4, b.sx_q4, c.sx_q4 });
    const i64 max_qx = std::max({ a.sx_q4, b.sx_q4, c.sx_q4 });
    const i64 min_qy = std::min({ a.sy_q4, b.sy_q4, c.sy_q4 });
    const i64 max_qy = std::max({ a.sy_q4, b.sy_q4, c.sy_q4 });

    const i64 ix1 = std::max<i64>(clip.x1, (min_qx - 8) >> 4);
    const i64 iy1 = std::max<i64>(clip.y1, (min_qy - 8) >> 4);
    const i64 ix2 = std::min<i64>(clip.x2, (max_qx + 15) >> 4);
    const i64 iy2 = std::min<i64>(clip.y2, (max_qy + 15) >> 4);
    if (ix1 > ix2 || iy1 > iy2) {
        return false;
    }

    out.x1       = static_cast<i16>(ix1);
    out.y1       = static_cast<i16>(iy1);
    out.x2       = static_cast<i16>(ix2);
    out.y2       = static_cast<i16>(iy2);
    out.area     = area;
    out.inv_area = 1.0f / static_cast<float>(area);
    out.v0       = a;
    out.v1       = b;
    out.v2       = c;

    out.b0 = is_top_left_edge(b, c) ? 0 : -1;
    out.b1 = is_top_left_edge(c, a) ? 0 : -1;
    out.b2 = is_top_left_edge(a, b) ? 0 : -1;

    const i64 px0 = ix1 * 16 + 8;
    const i64 py0 = iy1 * 16 + 8;
    out.w0_row = edge_fn_q4(b, c, px0, py0);
    out.w1_row = edge_fn_q4(c, a, px0, py0);
    out.w2_row = edge_fn_q4(a, b, px0, py0);

    out.dx0 = -(c.sy_q4 - b.sy_q4) * 16;
    out.dy0 =  (c.sx_q4 - b.sx_q4) * 16;
    out.dx1 = -(a.sy_q4 - c.sy_q4) * 16;
    out.dy1 =  (a.sx_q4 - c.sx_q4) * 16;
    out.dx2 = -(b.sy_q4 - a.sy_q4) * 16;
    out.dy2 =  (b.sx_q4 - a.sx_q4) * 16;
    out.valid = true;
    return true;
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
    } else if (wy < SotaTerrain3D::kWaterLevel + 0.12f) {
        const Color3f beach = { 164.0f + grain * 22.0f, 146.0f + grain * 18.0f, 112.0f + grain * 12.0f };
        const Color3f wet_bed = { 94.0f + grain * 14.0f, 86.0f + grain * 12.0f, 68.0f + grain * 8.0f };
        if (wy < SotaTerrain3D::kWaterLevel) {
            const float sub_t = clampf((SotaTerrain3D::kWaterLevel - wy) / 0.16f, 0.0f, 1.0f);
            base = lerp_col(beach, wet_bed, sub_t);
        } else {
            const float shore_t = clampf(1.0f - (wy - SotaTerrain3D::kWaterLevel) / 0.12f, 0.0f, 1.0f);
            base = lerp_col(base, beach, shore_t * 0.82f);
        }
    }

    const float grain_mul = 1.0f + grain * 0.18f;
    base.r *= grain_mul;
    base.g *= grain_mul;
    base.b *= grain_mul;

    /* Hemisphere ambient + directional sunlight + cast shadow + 8-dir AO + backlit rim */
    const float ndotl = std::max(0.0f, pnx * kSunDirX + pny * kSunDirY + pnz * kSunDirZ);
    const float direct = ndotl * shadow;
    const float hemi = 0.5f + 0.5f * pny;

    const float amb_r = (0.28f * hemi + 0.06f) * ao;
    const float amb_g = (0.33f * hemi + 0.05f) * ao;
    const float amb_b = (0.42f * hemi + 0.04f) * ao;

    const float rim = (1.0f - clampf(pny, 0.0f, 1.0f)) * (0.35f + 0.65f * shadow) * 0.12f;

    const Color3f lit = {
        base.r * (amb_r + 1.04f * direct + rim),
        base.g * (amb_g + 0.97f * direct + rim),
        base.b * (amb_b + 0.85f * direct + rim * 1.15f)
    };
    return apply_aerial_fog(lit, pal.fog, wy, cz);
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

    /* Step 3: Ray-marched mountain cast shadows toward SW sun (24-tile march) */
    for (i16 y = 0; y < kH; y++) {
        for (i16 x = 0; x < kW; x++) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(kW) + static_cast<size_t>(x);
            const float base_y = bed_elev_[idx] * kHeightScale;
            float max_pen = 0.0f;

            for (int step = 1; step <= 32; step++) {
                const float t  = static_cast<float>(step) * 0.75f;
                const float rx = static_cast<float>(x) + kSunDirX * t;
                const float rz = static_cast<float>(y) + kSunDirZ * t;
                if (rx < -0.5f || rx > static_cast<float>(kW - 1) + 0.5f ||
                    rz < -0.5f || rz > static_cast<float>(kH - 1) + 0.5f) {
                    break;
                }
                const float ray_y = base_y + kSunDirY * t;
                const float h_y   = sample_bed_bilinear(rx, rz) * kHeightScale;
                if (h_y > ray_y) {
                    const float pen = clampf((h_y - ray_y) / (0.10f + 0.035f * t), 0.0f, 1.0f);
                    if (pen > max_pen) {
                        max_pen = pen;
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

void SotaTerrain3D::render_sky_and_horizon(const WorldState &world, AssetStore &assets,
                                           const IVideo &video, u32 *rgb_fb,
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

    /* Blit STRONG.DAT parallax sky banners via palette_lut32 when loaded */
    const u32 *pal_lut = video.palette_lut32();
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
    const i16 ix = static_cast<i16>(std::floor(cwx));
    const i16 iz = static_cast<i16>(std::floor(cwz));
    const float tx = cwx - static_cast<float>(ix);
    const float tz = cwz - static_cast<float>(iz);

    constexpr size_t kW = static_cast<size_t>(WorldMap::kWidth);
    auto at = [&](i16 x, i16 z) -> float {
        const i16 cx = WorldMap::clamp_x(x);
        const i16 cz = WorldMap::clamp_y(z);
        return bed_elev_[static_cast<size_t>(cz) * kW + static_cast<size_t>(cx)];
    };

    float rows[4];
    for (int j = 0; j < 4; j++) {
        const i16 z = static_cast<i16>(iz + j - 1);
        rows[j] = catmull_rom(at(static_cast<i16>(ix - 1), z),
                              at(ix, z),
                              at(static_cast<i16>(ix + 1), z),
                              at(static_cast<i16>(ix + 2), z), tx);
    }
    const float val = catmull_rom(rows[0], rows[1], rows[2], rows[3], tz);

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
    const i16 max_row = is_mini ? 16 : 34;
    const float half_fov_x = (is_mini ? 38.0f : 120.0f) / camera_.fx_px;

    auto eval_mesh_vert = [&](float wx, float wz) -> MeshVert {
        MeshVert v;
        const float bed = sample_bed_bicubic(wx, wz);
        /* Gentle organic micro-relief on dry interior slopes (zero on shores/riverbeds/live flood) */
        float relief = 0.0f;
        const i16 bmx = WorldMap::clamp_x(static_cast<i16>(std::floor(wx)));
        const i16 bmz = WorldMap::clamp_y(static_cast<i16>(std::floor(wz)));
        if (bed > 2.5f && bed_elev_at(bmx, bmz) > 2.5f && (map.flags(bmx, bmz) & 3U) == 0U) {
            relief = (value_noise(wx * 2.1f, wz * 2.1f) - 0.5f) * 0.03f;
        }
        v.wx = wx;
        v.wy = bed * kHeightScale + relief;
        v.wz = wz;

        constexpr float kEps = 0.25f;
        const float hL = sample_bed_bicubic(wx - kEps, wz) * kHeightScale;
        const float hR = sample_bed_bicubic(wx + kEps, wz) * kHeightScale;
        const float hD = sample_bed_bicubic(wx, wz - kEps) * kHeightScale;
        const float hU = sample_bed_bicubic(wx, wz + kEps) * kHeightScale;
        float nx = hL - hR;
        float ny = 2.0f * kEps;
        float nz = hD - hU;
        const float inv_n = fast_inv_sqrt(nx * nx + ny * ny + nz * nz);
        v.nx = nx * inv_n;
        v.ny = ny * inv_n;
        v.nz = nz * inv_n;

        v.shadow = sample_shadow(wx, wz);
        v.ao     = sample_ao(wx, wz);
        v.raw_e  = sample_elev_bilinear(map, wx, wz);
        v.trough = sample_river_trough(cached_raw_elev_, bed_elev_, wx, wz);
        camera_.world_to_cam(v.wx, v.wy, v.wz, v.cam_x, v.cam_y, v.cam_z);
        return v;
    };

    auto to_screen_vert = [&](const MeshVert &mv) -> ScreenVert {
        ScreenVert sv;
        const float inv_z = 1.0f / mv.cam_z;
        camera_.cam_to_screen(mv.cam_x, mv.cam_y, mv.cam_z, sv.sx, sv.sy);
        sv.inv_z = inv_z;
        sv.wx_z  = mv.wx * inv_z;
        sv.wy_z  = mv.wy * inv_z;
        sv.wz_z  = mv.wz * inv_z;
        sv.nx_z  = mv.nx * inv_z;
        sv.ny_z  = mv.ny * inv_z;
        sv.nz_z  = mv.nz * inv_z;
        sv.sh_z  = mv.shadow * inv_z;
        sv.ao_z  = mv.ao * inv_z;
        sv.re_z  = mv.raw_e * inv_z;
        sv.tr_z  = mv.trough * inv_z;
        sv.sx_q4 = fast_round_i64(sv.sx * 16.0f);
        sv.sy_q4 = fast_round_i64(sv.sy * 16.0f);
        return sv;
    };

    auto rasterize_terrain_tri = [&](const MeshVert &mv0, const MeshVert &mv1, const MeshVert &mv2) {
        std::array<MeshVert, 4> poly;
        const int cnt = clip_tri_near(mv0, mv1, mv2, poly);

        for (int ti = 1; ti + 1 < cnt; ti++) {
            const ScreenVert sv0 = to_screen_vert(poly[0]);
            const ScreenVert sv1 = to_screen_vert(poly[static_cast<size_t>(ti)]);
            const ScreenVert sv2 = to_screen_vert(poly[static_cast<size_t>(ti + 1)]);
            TriRaster tr;
            if (!setup_tri_raster(sv0, sv1, sv2, clip, tr)) {
                continue;
            }

            i64 w0_row = tr.w0_row;
            i64 w1_row = tr.w1_row;
            i64 w2_row = tr.w2_row;
            const ScreenVert &a = tr.v0;
            const ScreenVert &b = tr.v1;
            const ScreenVert &c = tr.v2;

            for (i16 py = tr.y1; py <= tr.y2; py++) {
                i64 w0 = w0_row;
                i64 w1 = w1_row;
                i64 w2 = w2_row;
                const size_t fb_row = static_cast<size_t>(py) * static_cast<size_t>(kFbWidth);
                const size_t z_row  = static_cast<size_t>(py - clip.y1) * static_cast<size_t>(vw);

                for (i16 px = tr.x1; px <= tr.x2; px++) {
                    if (w0 + tr.b0 >= 0 && w1 + tr.b1 >= 0 && w2 + tr.b2 >= 0) {
                        const float l0 = static_cast<float>(w0) * tr.inv_area;
                        const float l1 = static_cast<float>(w1) * tr.inv_area;
                        const float l2 = 1.0f - l0 - l1;

                        const float inv_z = l0 * a.inv_z + l1 * b.inv_z + l2 * c.inv_z;
                        if (inv_z > 1e-6f) {
                            const float cz = 1.0f / inv_z;
                            const size_t zi = z_row + static_cast<size_t>(px - clip.x1);
                            if (cz < zbuf_[zi]) {
                                const float wy = (l0 * a.wy_z + l1 * b.wy_z + l2 * c.wy_z) * cz;
                                zbuf_[zi] = cz;
                                ybuf_[zi] = wy;

                                const float wx = (l0 * a.wx_z + l1 * b.wx_z + l2 * c.wx_z) * cz;
                                const float wz = (l0 * a.wz_z + l1 * b.wz_z + l2 * c.wz_z) * cz;
                                const float nx = (l0 * a.nx_z + l1 * b.nx_z + l2 * c.nx_z) * cz;
                                const float ny = (l0 * a.ny_z + l1 * b.ny_z + l2 * c.ny_z) * cz;
                                const float nz = (l0 * a.nz_z + l1 * b.nz_z + l2 * c.nz_z) * cz;
                                const float sh = clampf((l0 * a.sh_z + l1 * b.sh_z + l2 * c.sh_z) * cz, 0.0f, 1.0f);
                                const float ao = clampf((l0 * a.ao_z + l1 * b.ao_z + l2 * c.ao_z) * cz, 0.42f, 1.0f);
                                const float re = (l0 * a.re_z + l1 * b.re_z + l2 * c.re_z) * cz;
                                const float tr_depth = (l0 * a.tr_z + l1 * b.tr_z + l2 * c.tr_z) * cz;

                                const Color3f col = shade_terrain_fragment(pal, world.cur_season,
                                                                           wx, wy, wz, nx, ny, nz,
                                                                           sh, ao, re, tr_depth, cz);
                                rgb_fb[fb_row + static_cast<size_t>(px)] = pack_rgb32(col.r, col.g, col.b);
                            }
                        }
                    }
                    w0 += tr.dx0;
                    w1 += tr.dx1;
                    w2 += tr.dx2;
                }
                w0_row += tr.dy0;
                w1_row += tr.dy1;
                w2_row += tr.dy2;
            }
        }
    };

    std::array<MeshVert, 16> grid{}; /* up to 4x4 vertices for sub <= 3 */

    for (i16 row = -2; row <= max_row; row++) {
        const i16 my = static_cast<i16>(cam_z_ - row);
        const bool in_y = (my >= 0 && my < WorldMap::kHeight - 1);
        const bool front_skirt_y = (row < 0);
        if (!in_y && !front_skirt_y) {
            continue;
        }
        const int sub = is_mini ? 1 : ((row <= 3) ? 3 : ((row <= 9) ? 2 : 1));
        const int stride = sub + 1;

        const float approx_cz = std::max(1.5f, static_cast<float>(row) + 3.2f);
        const i16 half_cols = static_cast<i16>(std::ceil(approx_cz * half_fov_x)) + 5;
        const i16 min_col = static_cast<i16>(-half_cols);
        const i16 max_col = half_cols;

        for (i16 col = min_col; col <= max_col; col++) {
            const i16 mx = static_cast<i16>(cam_x_ + col);
            const bool in_x = (mx >= 0 && mx < WorldMap::kWidth - 1);
            if (!in_x && !front_skirt_y) {
                continue;
            }
            const bool diag = (in_x && in_y)
                ? ((map.flags(mx, my) & 4U) != 0U)
                : false;

            for (int sz = 0; sz <= sub; sz++) {
                const float fz = static_cast<float>(sz) / static_cast<float>(sub);
                const float wz = static_cast<float>(my) + fz;
                for (int sx = 0; sx <= sub; sx++) {
                    const float fx = static_cast<float>(sx) / static_cast<float>(sub);
                    const float wx = static_cast<float>(mx) + fx;
                    MeshVert mv = eval_mesh_vert(wx, wz);

                    /* Watertight LOD seam stitching along back edges (row 3 -> 4 and row 9 -> 10) */
                    if (!is_mini && sz == 0) {
                        if (row == 3) {
                            /* Row 3 back edge (wz = my, which meets Row 4 front edge sub=2) */
                            if (sx == 1 || sx == 2) {
                                const MeshVert e0 = eval_mesh_vert(static_cast<float>(mx), wz);
                                const MeshVert em = eval_mesh_vert(static_cast<float>(mx) + 0.5f, wz);
                                const MeshVert e1 = eval_mesh_vert(static_cast<float>(mx) + 1.0f, wz);
                                mv = (fx < 0.5f)
                                    ? lerp_mesh_vert(e0, em, fx * 2.0f)
                                    : lerp_mesh_vert(em, e1, (fx - 0.5f) * 2.0f);
                            }
                        } else if (row == 9 && sx == 1) {
                            /* Row 9 back edge (wz = my, which meets Row 10 front edge sub=1) */
                            const MeshVert e0 = eval_mesh_vert(static_cast<float>(mx), wz);
                            const MeshVert e1 = eval_mesh_vert(static_cast<float>(mx) + 1.0f, wz);
                            mv = lerp_mesh_vert(e0, e1, 0.5f);
                        }
                    }

                    grid[static_cast<size_t>(sz * stride + sx)] = mv;
                }
            }

            for (int sz = 0; sz < sub; sz++) {
                for (int sx = 0; sx < sub; sx++) {
                    const MeshVert &v00 = grid[static_cast<size_t>(sz * stride + sx)];
                    const MeshVert &v10 = grid[static_cast<size_t>(sz * stride + sx + 1)];
                    const MeshVert &v01 = grid[static_cast<size_t>((sz + 1) * stride + sx)];
                    const MeshVert &v11 = grid[static_cast<size_t>((sz + 1) * stride + sx + 1)];

                    const bool use_alt = (sub == 1) ? diag : (((sx + sz) & 1) != 0);
                    if (!use_alt) {
                        rasterize_terrain_tri(v00, v11, v01);
                        rasterize_terrain_tri(v00, v10, v11);
                    } else {
                        rasterize_terrain_tri(v01, v10, v00);
                        rasterize_terrain_tri(v01, v11, v10);
                    }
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
    const i16 max_row = is_mini ? 16 : 34;
    const float half_fov_x = (is_mini ? 38.0f : 120.0f) / camera_.fx_px;
    const float time_s = static_cast<float>(world.sim_tick_count) * 0.14f;

    auto make_water_vert = [&](float wx, float wy, float wz, float sh) -> MeshVert {
        MeshVert v;
        v.wx     = wx;
        v.wy     = wy;
        v.wz     = wz;
        v.shadow = sh;
        camera_.world_to_cam(wx, wy, wz, v.cam_x, v.cam_y, v.cam_z);
        return v;
    };

    auto to_screen_water = [&](const MeshVert &mv) -> ScreenVert {
        ScreenVert sv;
        const float inv_z = 1.0f / mv.cam_z;
        camera_.cam_to_screen(mv.cam_x, mv.cam_y, mv.cam_z, sv.sx, sv.sy);
        sv.inv_z = inv_z;
        sv.wx_z  = mv.wx * inv_z;
        sv.wy_z  = mv.wy * inv_z;
        sv.wz_z  = mv.wz * inv_z;
        sv.sh_z  = mv.shadow * inv_z;
        sv.sx_q4 = fast_round_i64(sv.sx * 16.0f);
        sv.sy_q4 = fast_round_i64(sv.sy * 16.0f);
        return sv;
    };

    auto rasterize_water_tri = [&](const MeshVert &mv0, const MeshVert &mv1, const MeshVert &mv2,
                                   float flow_vx, float flow_vz, bool is_river_water,
                                   bool uncarved_live_flood) {
        std::array<MeshVert, 4> poly;
        const int cnt = clip_tri_near(mv0, mv1, mv2, poly);

        for (int ti = 1; ti + 1 < cnt; ti++) {
            const ScreenVert sv0 = to_screen_water(poly[0]);
            const ScreenVert sv1 = to_screen_water(poly[static_cast<size_t>(ti)]);
            const ScreenVert sv2 = to_screen_water(poly[static_cast<size_t>(ti + 1)]);
            TriRaster tr;
            if (!setup_tri_raster(sv0, sv1, sv2, clip, tr)) {
                continue;
            }

            i64 w0_row = tr.w0_row;
            i64 w1_row = tr.w1_row;
            i64 w2_row = tr.w2_row;
            const ScreenVert &a = tr.v0;
            const ScreenVert &b = tr.v1;
            const ScreenVert &c = tr.v2;

            for (i16 py = tr.y1; py <= tr.y2; py++) {
                i64 w0 = w0_row;
                i64 w1 = w1_row;
                i64 w2 = w2_row;
                const size_t fb_row = static_cast<size_t>(py) * static_cast<size_t>(kFbWidth);
                const size_t z_row  = static_cast<size_t>(py - clip.y1) * static_cast<size_t>(vw);

                for (i16 px = tr.x1; px <= tr.x2; px++) {
                    if (w0 + tr.b0 >= 0 && w1 + tr.b1 >= 0 && w2 + tr.b2 >= 0) {
                        const float l0 = static_cast<float>(w0) * tr.inv_area;
                        const float l1 = static_cast<float>(w1) * tr.inv_area;
                        const float l2 = 1.0f - l0 - l1;

                        const float inv_z = l0 * a.inv_z + l1 * b.inv_z + l2 * c.inv_z;
                        if (inv_z > 1e-6f) {
                            const float cz = 1.0f / inv_z;
                            const size_t zi = z_row + static_cast<size_t>(px - clip.x1);
                            if (cz <= zbuf_[zi] + 0.002f) {
                                const float wy = (l0 * a.wy_z + l1 * b.wy_z + l2 * c.wy_z) * cz;
                                float bed_wy = ybuf_[zi];
                                if (uncarved_live_flood && bed_wy > wy - 0.04f) {
                                    bed_wy = wy - 0.16f;
                                }
                                if (wy - bed_wy > 0.001f) {
                                    const float wx = (l0 * a.wx_z + l1 * b.wx_z + l2 * c.wx_z) * cz;
                                    const float wz = (l0 * a.wz_z + l1 * b.wz_z + l2 * c.wz_z) * cz;
                                    const float sh = clampf((l0 * a.sh_z + l1 * b.sh_z + l2 * c.sh_z) * cz, 0.0f, 1.0f);

                                    const size_t fb_off = fb_row + static_cast<size_t>(px);
                                    const Color3f col = shade_water_fragment(
                                        pal, rgb_fb[fb_off],
                                        camera_.eye_x, camera_.eye_y, camera_.eye_z,
                                        wx, wy, wz, bed_wy, sh, cz,
                                        flow_vx, flow_vz, time_s, is_river_water);
                                    rgb_fb[fb_off] = pack_rgb32(col.r, col.g, col.b);
                                    zbuf_[zi] = cz;
                                }
                            }
                        }
                    }
                    w0 += tr.dx0;
                    w1 += tr.dx1;
                    w2 += tr.dx2;
                }
                w0_row += tr.dy0;
                w1_row += tr.dy1;
                w2_row += tr.dy2;
            }
        }
    };

    for (i16 row = -2; row <= max_row; row++) {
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

            const float sh00 = shadow_at(in_map_tile ? mx : cmx, in_map_tile ? my : cmy);
            const float sh10 = in_map_tile ? shadow_at(static_cast<i16>(mx + 1), my) : sh00;
            const float sh01 = in_map_tile ? shadow_at(mx, static_cast<i16>(my + 1)) : sh00;
            const float sh11 = in_map_tile ? shadow_at(static_cast<i16>(mx + 1), static_cast<i16>(my + 1)) : sh00;

            /* Pass 2A: Flat sea/lake plane at kWaterLevel over tiles touching sea (elev == 0, or elev <= 2 near sea) */
            const i8 min_e = std::min({ e00, e10, e01, e11 });
            bool touches_sea = (min_e == 0);
            if (!touches_sea && min_e <= 2 && in_map_tile) {
                const i16 sx0 = WorldMap::clamp_x(static_cast<i16>(mx - 1));
                const i16 sy0 = WorldMap::clamp_y(static_cast<i16>(my - 1));
                const i16 sx1 = WorldMap::clamp_x(static_cast<i16>(mx + 2));
                const i16 sy1 = WorldMap::clamp_y(static_cast<i16>(my + 2));
                for (i16 ny = sy0; ny <= sy1 && !touches_sea; ny++) {
                    for (i16 nx = sx0; nx <= sx1; nx++) {
                        if (map.elev(nx, ny) == 0) {
                            touches_sea = true;
                            break;
                        }
                    }
                }
            }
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

            if (!in_map_tile) {
                continue;
            }

            /* Pass 2B: Live sloped inland river triangles (reads live world.map.water_mask directly per frame) */
            const u16 fl = map.flags(mx, my);
            const u8 wm = static_cast<u8>(fl & 3U);
            if (wm == 0U) {
                continue;
            }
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
                                        const IVideo &video, u32 *rgb_fb,
                                        const RectBuf &clip, i16 vw, bool is_mini)
{
    const u32 *pal_lut = video.palette_lut32();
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

void SotaTerrain3D::populate_row0_hud(const WorldState &world, HudState &hud) const noexcept
{
    const WorldMap &map = world.map;
    const float wz = static_cast<float>(cam_z_) + 1.0f;

    hud.terrain_y.fill(134U);
    hud.terrain_slope.fill(0);
    hud.terrain_land.fill(1U);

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
    setup_camera(world, vp, is_mini);

    render_sky_and_horizon(world, assets, video, rgb_fb, vp, is_mini);
    render_terrain_pass(world, rgb_fb, vp, vw, is_mini);
    render_water_pass(world, rgb_fb, vp, vw, is_mini);
    render_objects_pass(world, hud, assets, blitter, video, rgb_fb, vp, vw, is_mini);
}

} // namespace stronghold
