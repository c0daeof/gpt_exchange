#include "test_runner.h"
#include "../src/brain.h"

int main() {
    init_trig_table();
    std::printf("sizeof(Genome) = %u\n", static_cast<unsigned>(sizeof(Genome)));
    CHECK(sizeof(Genome) == 11836);

    {
        Genome g{};
        fixed in[IN] = {};
        fixed out[OUT] = {};
        forward(g, in, out);
        CHECK_EQ(out[0], 0);
        CHECK_EQ(out[1], 0);
        CHECK_EQ(out[2], 0);
    }

    Rng rng;
    rng.seed(2024);
    {
        Genome g;
        randomize_genome(g, rng);
        fixed limit = from_int(100);
        bool bounded = true;
        for (int t = 0; t < 100; ++t) {
            fixed in[IN];
            for (int i = 0; i < IN; ++i) {
                in[i] = sub(mul(rng.next_fixed(), from_int(2)), FIXED_ONE);
            }
            fixed out[OUT];
            forward(g, in, out);
            for (int k = 0; k < OUT; ++k) {
                if (out[k] < -limit || out[k] > limit) bounded = false;
            }
        }
        CHECK(bounded);
    }

    {
        Genome neg{};
        neg.b1[0] = -FIXED_ONE;
        neg.w2[0 * OUT + 0] = FIXED_ONE;
        neg.w2[0 * OUT + 1] = FIXED_ONE;
        neg.w2[0 * OUT + 2] = FIXED_ONE;
        fixed in[IN] = {};
        fixed out_neg[OUT] = {};
        forward(neg, in, out_neg);
        CHECK_EQ(out_neg[0], 0);
        CHECK_EQ(out_neg[1], 0);
        CHECK_EQ(out_neg[2], 0);

        Genome pos = neg;
        pos.b1[0] = FIXED_ONE;
        fixed out_pos[OUT] = {};
        forward(pos, in, out_pos);
        CHECK_EQ(out_pos[0], FIXED_ONE);
        CHECK_EQ(out_pos[1], FIXED_ONE);
        CHECK_EQ(out_pos[2], FIXED_ONE);
    }

    {
        Genome a;
        randomize_genome(a, rng);
        Genome b = a;
        mutate_genome(b, rng);
        bool weight_changed = false;
        for (int i = 0; i < IN * HID; ++i) if (a.w1[i] != b.w1[i]) weight_changed = true;
        for (int i = 0; i < HID; ++i) if (a.b1[i] != b.b1[i]) weight_changed = true;
        for (int i = 0; i < HID * OUT; ++i) if (a.w2[i] != b.w2[i]) weight_changed = true;
        for (int i = 0; i < OUT; ++i) if (a.b2[i] != b.b2[i]) weight_changed = true;
        CHECK(weight_changed);
    }

    {
        Genome a, b;
        randomize_genome(a, rng);
        randomize_genome(b, rng);
        Genome c = crossover_genome(a, b, rng);
        bool valid = true;
        for (int i = 0; i < IN * HID; ++i) {
            if (c.w1[i] != a.w1[i] && c.w1[i] != b.w1[i]) valid = false;
        }
        for (int i = 0; i < HID; ++i) {
            if (c.b1[i] != a.b1[i] && c.b1[i] != b.b1[i]) valid = false;
        }
        for (int i = 0; i < HID * OUT; ++i) {
            if (c.w2[i] != a.w2[i] && c.w2[i] != b.w2[i]) valid = false;
        }
        for (int i = 0; i < OUT; ++i) {
            if (c.b2[i] != a.b2[i] && c.b2[i] != b.b2[i]) valid = false;
        }
        if (c.eta != a.eta && c.eta != b.eta) valid = false;
        if (c.decay != a.decay && c.decay != b.decay) valid = false;
        CHECK(valid);
    }

    {
        Genome base;
        randomize_genome(base, rng);
        bool ep_changed = false;
        for (int t = 0; t < 100; ++t) {
            Genome m = base;
            mutate_genome(m, rng);
            if (m.eta != base.eta || m.decay != base.decay) {
                ep_changed = true;
                break;
            }
        }
        CHECK(ep_changed);
    }

    TEST_SUMMARY();
}
