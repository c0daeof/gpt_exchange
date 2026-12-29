// next_gauss_fixed использует __builtin_sqrtf/logf/cosf (GCC/Clang).
// Не переносимо на MSVC. Для MSVC — заменить на таблицу/полином или
// разрешить <cmath> с обходом конфликта ::div через #define.

#pragma once
#include <cstdint>
#include "fixed.h"

struct Rng {
    uint32_t state;

    void seed(uint32_t s) noexcept {
        state = s ? s : 1u;
    }

    uint32_t next_u32() noexcept {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    fixed next_fixed() noexcept {
        return static_cast<fixed>(next_u32() >> 16);
    }

    // RNG_ONLY: transcendental math is permitted only here, not in the per-tick hot-path.
    // __builtin_* is used instead of <cmath> because <cmath> pulls <cstdlib> (::div conflict).
    fixed next_gauss_fixed() noexcept {
        fixed u1 = next_fixed() + 1;
        fixed u2 = next_fixed();
        float u1_f = to_float(u1);
        float u2_f = to_float(u2);
        constexpr float PI = 3.14159265358979323846f;
        float z = __builtin_sqrtf(-2.0f * __builtin_logf(u1_f)) * __builtin_cosf(2.0f * PI * u2_f);
        return from_float(z);
    }

    int next_int(int bound) noexcept {
        if (bound <= 1) return 0;
        uint32_t ub = static_cast<uint32_t>(bound);
        uint32_t limit = UINT32_MAX - (UINT32_MAX % ub);
        uint32_t r;
        do {
            r = next_u32();
        } while (r >= limit);
        return static_cast<int>(r % ub);
    }
};
