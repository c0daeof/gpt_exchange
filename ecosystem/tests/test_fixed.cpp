#include "../src/fixed.h"
#include "test_runner.h"

static double dabs(double x) { return x < 0.0 ? -x : x; }
static float fabsf_(float x) { return x < 0.0f ? -x : x; }

static uint32_t rng_state = 0x12345678u;

static uint32_t xorshift32() {
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static float rand_unit() {
    return static_cast<float>(xorshift32() >> 8) * (1.0f / 16777216.0f);
}

static float rand_range(float lo, float hi) {
    return lo + (hi - lo) * rand_unit();
}

int main() {
    init_trig_table();
    CHECK_EQ(sizeof(fixed), 4u);

    CHECK_EQ(from_int(5), 5 * 65536);
    CHECK_EQ(from_int(-5), -5 * 65536);
    CHECK_EQ(to_int(from_int(7)), 7);
    CHECK_EQ(to_int(from_int(-7)), -7);

    CHECK_EQ(mul(from_int(2), from_int(3)), from_int(6));
    CHECK_EQ(mul(from_int(-2), from_int(3)), from_int(-6));
    CHECK_EQ(mul(FIXED_ONE, FIXED_ONE), FIXED_ONE);

    CHECK_EQ(div(from_int(6), from_int(2)), from_int(3));
    CHECK_EQ(div(from_int(-6), from_int(2)), from_int(-3));

    CHECK_EQ(add(from_int(1), from_int(2)), from_int(3));
    CHECK_EQ(sub(from_int(1), from_int(3)), from_int(-2));

    CHECK_EQ(clamp_fixed(from_int(5), from_int(0), from_int(3)), from_int(3));
    CHECK_EQ(clamp_fixed(from_int(-5), from_int(0), from_int(3)), from_int(0));
    CHECK_EQ(clamp_fixed(from_int(2), from_int(0), from_int(3)), from_int(2));

    double worst_mul = 0.0;
    double worst_div = 0.0;
    for (int i = 0; i < 10000; ++i) {
        float fa = rand_range(-100.0f, 100.0f);
        float fb = rand_range(-100.0f, 100.0f);
        fixed a = from_float(fa);
        fixed b = from_float(fb);
        double ta = static_cast<double>(to_float(a));
        double tb = static_cast<double>(to_float(b));

        double mul_err = dabs(static_cast<double>(to_float(mul(a, b))) - ta * tb);
        if (mul_err > worst_mul) worst_mul = mul_err;
        CHECK(mul_err <= 0.01);

        if (fabsf_(to_float(b)) > 0.01f) {
            double div_err = dabs(static_cast<double>(to_float(div(a, b))) - ta / tb);
            if (div_err > worst_div) worst_div = div_err;
            CHECK(div_err <= 0.01);
        }
    }
    std::printf("worst-case mul error: %.9f\n", worst_mul);
    std::printf("worst-case div error: %.9f\n", worst_div);
    CHECK(worst_mul <= 0.01);
    CHECK(worst_div <= 0.01);

    // Overflow in the int64_t intermediate: deterministic, no UB; narrowing to int32_t is
    // implementation-defined.
    fixed ov1 = mul(from_int(30000), from_int(30000));
    fixed ov2 = mul(from_int(30000), from_int(30000));
    CHECK_EQ(ov1, ov2);

    float worst_roundtrip = 0.0f;
    for (int i = 0; i < 1000; ++i) {
        float x = rand_range(-100.0f, 100.0f);
        float y = to_float(from_float(x));
        float err = fabsf_(y - x);
        if (err > worst_roundtrip) worst_roundtrip = err;
        CHECK(err <= 1.0f / 65536.0f);
    }
    std::printf("worst-case from_float/to_float error: %.9f\n", static_cast<double>(worst_roundtrip));

    CHECK_EQ(sqrt_fixed(0), 0);
    CHECK_EQ(sqrt_fixed(-1), 0);
    CHECK_EQ(sqrt_fixed(FIXED_ONE), FIXED_ONE);
    CHECK(abs_fixed(sub(sqrt_fixed(from_int(4)), from_int(2))) <= 1);
    CHECK(abs_fixed(sub(sqrt_fixed(from_int(100)), from_int(10))) <= 1);

    int worst_sqrt_lsb = 0;
    bool sqrt_ok = true;
    for (int i = 0; i < 1000; ++i) {
        float val = rand_range(0.0f, 100.0f);
        fixed fx = from_float(val);
        fixed ref = from_float(__builtin_sqrtf(to_float(fx)));
        int diff = static_cast<int>(abs_fixed(sub(sqrt_fixed(fx), ref)));
        if (diff > worst_sqrt_lsb) worst_sqrt_lsb = diff;
        if (diff > 1) sqrt_ok = false;
    }
    std::printf("worst-case sqrt_fixed error: %d LSB\n", worst_sqrt_lsb);
    CHECK(sqrt_ok);

    CHECK_EQ(tanh_fixed(0), 0);
    {
        fixed t1 = tanh_fixed(FIXED_ONE);
        CHECK(t1 >= from_float(0.72f) && t1 <= from_float(0.80f));
        fixed tn1 = tanh_fixed(-FIXED_ONE);
        CHECK(tn1 >= -from_float(0.80f) && tn1 <= -from_float(0.72f));
    }
    {
        fixed t3 = tanh_fixed(from_int(3));
        CHECK(t3 >= from_float(0.98f) && t3 <= FIXED_ONE);
        fixed tn3 = tanh_fixed(-from_int(3));
        CHECK(tn3 >= -FIXED_ONE && tn3 <= -from_float(0.98f));
    }
    CHECK_EQ(tanh_fixed(from_int(10)), FIXED_ONE);
    CHECK_EQ(tanh_fixed(-from_int(10)), -FIXED_ONE);

    {
        bool sym_ok = true;
        for (int i = -6; i <= 6; ++i) {
            fixed x = from_float(static_cast<float>(i) * 0.5f);
            fixed a = tanh_fixed(x);
            fixed b = tanh_fixed(-x);
            if (abs_fixed(sub(a, -b)) > 1) sym_ok = false;
        }
        CHECK(sym_ok);
    }
    {
        bool mono_ok = true;
        fixed prev = tanh_fixed(from_int(-3));
        for (int i = 1; i <= 12; ++i) {
            fixed x = from_float(static_cast<float>(-3) + static_cast<float>(i) * 0.5f);
            fixed cur = tanh_fixed(x);
            if (!(cur > prev)) mono_ok = false;
            prev = cur;
        }
        CHECK(mono_ok);
    }
    {
        bool range_ok = true;
        for (int i = -100; i <= 100; ++i) {
            fixed v = tanh_fixed(from_float(static_cast<float>(i) * 0.1f));
            if (v < -FIXED_ONE || v > FIXED_ONE) range_ok = false;
        }
        CHECK(range_ok);
    }

    CHECK(abs_fixed(sin_fixed(0)) <= 1);
    CHECK(abs_fixed(sub(sin_fixed(FIXED_ONE / 4), FIXED_ONE)) <= 2);
    CHECK(abs_fixed(sin_fixed(FIXED_ONE / 2)) <= 2);
    CHECK(abs_fixed(sub(sin_fixed(FIXED_ONE * 3 / 4), -FIXED_ONE)) <= 2);
    CHECK(abs_fixed(sub(cos_fixed(0), FIXED_ONE)) <= 2);
    CHECK(abs_fixed(cos_fixed(FIXED_ONE / 4)) <= 2);
    {
        bool norm_ok = true;
        uint32_t st = 0x12345678u;
        for (int i = 0; i < 100; ++i) {
            st ^= st << 13; st ^= st >> 17; st ^= st << 5;
            fixed ang = static_cast<fixed>(st & 0xFFFFu);
            fixed sn = sin_fixed(ang);
            fixed cs = cos_fixed(ang);
            fixed n2 = add(mul(sn, sn), mul(cs, cs));
            if (n2 < sub(FIXED_ONE, 2) || n2 > add(FIXED_ONE, 2)) norm_ok = false;
        }
        CHECK(norm_ok);
    }
    {
        bool mono_ok = true;
        fixed prev = sin_fixed(0);
        for (int i = 1; i <= 8; ++i) {
            fixed ang = static_cast<fixed>((FIXED_ONE / 4) * i / 8);
            fixed cur = sin_fixed(ang);
            if (!(cur > prev)) mono_ok = false;
            prev = cur;
        }
        CHECK(mono_ok);
    }

    TEST_SUMMARY();
}
