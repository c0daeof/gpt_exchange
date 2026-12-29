#include "test_runner.h"
#include "../src/rng.h"

int main() {
    init_trig_table();
    Rng a, b;
    a.seed(42);
    b.seed(42);
    bool same = true;
    for (int i = 0; i < 100; ++i) {
        if (a.next_u32() != b.next_u32()) {
            same = false;
            break;
        }
    }
    CHECK(same);

    Rng z;
    z.seed(0);
    CHECK_EQ(z.state, 1u);
    {
        Rng z2;
        z2.seed(0);
        uint32_t prev = z2.next_u32();
        CHECK(prev != 0);
        bool distinct = true;
        for (int i = 0; i < 9; ++i) {
            uint32_t v = z2.next_u32();
            if (v == 0 || v == prev) distinct = false;
            prev = v;
        }
        CHECK(distinct);
    }

    Rng r;
    r.seed(12345);

    bool in_range = true;
    int64_t sum_fixed = 0;
    for (int i = 0; i < 10000; ++i) {
        fixed v = r.next_fixed();
        if (v < 0 || v >= FIXED_ONE) in_range = false;
        sum_fixed += v;
    }
    CHECK(in_range);
    double mean_fixed = static_cast<double>(sum_fixed) / 10000.0;
    CHECK(mean_fixed >= 0.45 * FIXED_ONE && mean_fixed <= 0.55 * FIXED_ONE);

    double g_sum = 0.0;
    double g_sumsq = 0.0;
    for (int i = 0; i < 10000; ++i) {
        double x = static_cast<double>(to_float(r.next_gauss_fixed()));
        g_sum += x;
        g_sumsq += x * x;
    }
    double g_mean = g_sum / 10000.0;
    double g_var = g_sumsq / 10000.0 - g_mean * g_mean;
    std::printf("gauss mean: %.6f, variance: %.6f\n", g_mean, g_var);
    CHECK(g_mean >= -0.1 && g_mean <= 0.1);
    CHECK(g_var >= 0.85 && g_var <= 1.15);

    bool small_ok = true;
    int counts[10] = {0};
    for (int i = 0; i < 1000; ++i) {
        int v = r.next_int(10);
        if (v < 0 || v >= 10) small_ok = false;
        else counts[v]++;
    }
    CHECK(small_ok);
    bool all_seen = true;
    for (int i = 0; i < 10; ++i) {
        if (counts[i] == 0) all_seen = false;
    }
    CHECK(all_seen);

    bool one_ok = true;
    for (int i = 0; i < 1000; ++i) {
        if (r.next_int(1) != 0) one_ok = false;
    }
    CHECK(one_ok);

    bool big_ok = true;
    for (int i = 0; i < 1000; ++i) {
        int v = r.next_int(1000000);
        if (v < 0 || v >= 1000000) big_ok = false;
    }
    CHECK(big_ok);

    TEST_SUMMARY();
}
