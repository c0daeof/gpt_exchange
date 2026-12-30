#pragma once

#include <cstdint>
#include <climits>

using fixed = int32_t;

constexpr int FIXED_SHIFT = 16;
constexpr fixed FIXED_ONE = 1 << FIXED_SHIFT;
constexpr fixed FIXED_ZERO = 0;
constexpr fixed FIXED_MIN = INT32_MIN;
constexpr fixed FIXED_MAX = INT32_MAX;

inline constexpr fixed from_int(int32_t x) noexcept {
    return static_cast<fixed>(static_cast<int64_t>(x) * static_cast<int64_t>(FIXED_ONE));
}

// Arithmetic right shift: negative values round toward -infinity (implementation-defined in C++,
// arithmetic on x86 / MinGW / ESP32).
inline constexpr int32_t to_int(fixed x) noexcept {
    return x >> FIXED_SHIFT;
}

inline fixed fixed_from_u32_bits(uint32_t u) noexcept {
    if (u <= 0x7FFFFFFFu) return static_cast<fixed>(u);
    return static_cast<fixed>(static_cast<int32_t>(u - 0x80000000u) + INT32_MIN);
}

inline fixed add(fixed a, fixed b) noexcept {
    uint32_t u = static_cast<uint32_t>(a) + static_cast<uint32_t>(b);
    return fixed_from_u32_bits(u);
}

inline fixed sub(fixed a, fixed b) noexcept {
    uint32_t u = static_cast<uint32_t>(a) - static_cast<uint32_t>(b);
    return fixed_from_u32_bits(u);
}

inline fixed mul(fixed a, fixed b) noexcept {
    uint64_t ua = static_cast<uint64_t>(static_cast<int64_t>(a));
    uint64_t ub = static_cast<uint64_t>(static_cast<int64_t>(b));
    uint64_t up = ua * ub;
    uint32_t bits = static_cast<uint32_t>(up >> FIXED_SHIFT);
    return fixed_from_u32_bits(bits);
}

// Shift is applied after widening to int64_t. Caller must guarantee b != 0.
inline fixed div(fixed a, fixed b) noexcept {
    return static_cast<fixed>((static_cast<int64_t>(a) << FIXED_SHIFT) / static_cast<int64_t>(b));
}

inline fixed clamp_fixed(fixed x, fixed lo, fixed hi) noexcept {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

// Round to nearest integer, ties away from zero.
inline fixed round_fixed(fixed x) noexcept {
    return (x >= 0) ? static_cast<fixed>((x + FIXED_ONE / 2) & ~(FIXED_ONE - 1))
                    : static_cast<fixed>((x - FIXED_ONE / 2) & ~(FIXED_ONE - 1));
}

// Integer Newton sqrt. Returns sqrt(x) in fixed; x <= 0 -> 0.
inline fixed sqrt_fixed(fixed x) noexcept {
    if (x <= 0) return 0;
    uint64_t n = static_cast<uint64_t>(x) << FIXED_SHIFT;
    uint64_t r = 1ULL << ((64 - __builtin_clzll(n)) / 2 + 1);
    for (int i = 0; i < 6; ++i) r = (r + n / r) >> 1;
    return static_cast<fixed>(r);
}

// Padé [3/2] approximation: tanh(x) ~= x(27+x^2)/(27+9x^2).
// Clamp |x| > 4 to +-1; error < 0.02 for |x| <= 3.
// Not used in hot-path; applied in tanh experiment (unsuccessful; reverted).
inline fixed tanh_fixed(fixed x) noexcept {
    fixed xc = clamp_fixed(x, -from_int(4), from_int(4));
    fixed x2 = mul(xc, xc);
    fixed num = mul(xc, add(from_int(27), x2));
    fixed den = add(from_int(27), mul(from_int(9), x2));
    return clamp_fixed(div(num, den), -FIXED_ONE, FIXED_ONE);
}

inline constexpr fixed from_float(float f) noexcept;

constexpr int TRIG_TABLE_SIZE = 4096;
constexpr int TRIG_FRAC_BITS = 4;
constexpr int TRIG_FRAC_MASK = (1 << TRIG_FRAC_BITS) - 1;

// RENDER/TEST_ONLY init: call once before any sin_fixed/cos_fixed.
inline fixed g_sin_table[TRIG_TABLE_SIZE] = {};

inline void init_trig_table() noexcept {
    constexpr float PI = 3.14159265358979323846f;
    constexpr int HALF = TRIG_TABLE_SIZE / 4;
    for (int i = 0; i < HALF; ++i) {
        float angle = static_cast<float>(i) * 2.0f * PI / static_cast<float>(TRIG_TABLE_SIZE);
        float sv = __builtin_sinf(angle) * static_cast<float>(FIXED_ONE);
        float cv = __builtin_cosf(angle) * static_cast<float>(FIXED_ONE);
        fixed s0 = static_cast<fixed>(sv);
        fixed c0 = static_cast<fixed>(cv);
        fixed best_s = s0, best_c = c0;
        float best_err = 1e9f;
        for (int ds = 0; ds < 2; ++ds) {
            for (int dc = 0; dc < 2; ++dc) {
                fixed qs = s0 + ds;
                fixed qc = c0 + dc;
                float d = 2.0f * (sv * (static_cast<float>(qs) - sv) + cv * (static_cast<float>(qc) - cv))
                          / static_cast<float>(FIXED_ONE);
                float err = __builtin_fabsf(d - 1.0f);
                if (err < best_err) {
                    best_err = err;
                    best_s = qs;
                    best_c = qc;
                }
            }
        }
        g_sin_table[i] = best_s;
        g_sin_table[i + HALF] = best_c;
        g_sin_table[i + 2 * HALF] = -best_s;
        g_sin_table[i + 3 * HALF] = -best_c;
    }
}

// Angle in [0, FIXED_ONE) = [0, 2*pi), linear interpolation.
inline fixed sin_fixed(fixed angle) noexcept {
    int idx = static_cast<int>((angle >> TRIG_FRAC_BITS) & (TRIG_TABLE_SIZE - 1));
    int frac = static_cast<int>(angle & TRIG_FRAC_MASK);
    fixed v0 = g_sin_table[idx];
    fixed v1 = g_sin_table[(idx + 1) & (TRIG_TABLE_SIZE - 1)];
    fixed delta = sub(v1, v0);
    fixed interp = static_cast<fixed>((static_cast<int64_t>(delta) * frac +
                                       (1 << (TRIG_FRAC_BITS - 1))) >> TRIG_FRAC_BITS);
    return add(v0, interp);
}

inline fixed cos_fixed(fixed angle) noexcept {
    return sin_fixed(static_cast<fixed>((static_cast<uint32_t>(angle) + static_cast<uint32_t>(FIXED_ONE / 4)) & 0xFFFFu));
}

// NOTE: do NOT include the C standard library header <stdlib.h> in any file
// that includes fixed.h: it declares C ::div(int,int), conflicting with fixed div.
inline fixed abs_fixed(fixed x) noexcept {
    return x < 0 ? -x : x;
}

// TEST_ONLY (tests and rendering; forbidden in hot-path).
inline constexpr fixed from_float(float f) noexcept {
    return static_cast<fixed>(f * 65536.0f + (f >= 0.0f ? 0.5f : -0.5f));
}

// TEST_ONLY (tests and rendering; forbidden in hot-path).
inline float to_float(fixed x) noexcept {
    return static_cast<float>(x) / 65536.0f;
}
