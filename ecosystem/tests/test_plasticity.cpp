#include "test_runner.h"
#include "../src/plasticity.h"
#include "../src/brain.h"
#include "../src/evolution.h"

static fixed rand_fixed_unit(Rng& rng) {
    return sub(mul(rng.next_fixed(), from_int(2)), FIXED_ONE);
}

static void zero_genome(Genome& g) {
    for (int i = 0; i < IN * HID; ++i) g.w1[i] = 0;
    for (int i = 0; i < HID; ++i) g.b1[i] = 0;
    for (int i = 0; i < HID * OUT; ++i) g.w2[i] = 0;
    for (int i = 0; i < OUT; ++i) g.b2[i] = 0;
    g.eta = ETA_START;
    g.decay = DECAY_START;
}

int main() {
    init_trig_table();
    Rng rng;
    rng.seed(777);

    {
        Genome g;
        randomize_genome(g, rng);
        Organism o{};
        init_plasticity(o, g);
        bool w_ok = true;
        for (int i = 0; i < HID * OUT; ++i) if (o.w2_plastic[i] != g.w2[i]) w_ok = false;
        CHECK(w_ok);
        bool elig_ok = true;
        for (int i = 0; i < HID * OUT; ++i) if (o.elig[i] != 0) elig_ok = false;
        CHECK(elig_ok);
        CHECK_EQ(o.reward_ema, 0);
    }

    {
        Genome g;
        randomize_genome(g, rng);
        Organism o{};
        init_plasticity(o, g);
        fixed in[IN];
        for (int i = 0; i < IN; ++i) in[i] = rand_fixed_unit(rng);
        fixed out_p[OUT], out_f[OUT], h[HID];
        forward_plastic(o, g, in, out_p, h);
        forward(g, in, out_f);
        bool same = true;
        for (int k = 0; k < OUT; ++k) if (out_p[k] != out_f[k]) same = false;
        CHECK(same);
    }

    {
        Genome g{};
        g.eta = ETA_START;
        g.decay = DECAY_START;
        g.w1[0] = FIXED_ONE;
        Organism o{};
        init_plasticity(o, g);
        fixed in[IN] = {};
        in[0] = FIXED_ONE;
        fixed out[OUT], h[HID];
        forward_plastic(o, g, in, out, h);
        CHECK_EQ(h[0], FIXED_ONE);
        CHECK(h[1] == 0);
    }

    {
        Genome g{};
        zero_genome(g);
        Organism o{};
        init_plasticity(o, g);
        fixed h[HID], out[OUT];
        for (int j = 0; j < HID; ++j) h[j] = FIXED_ONE;
        for (int k = 0; k < OUT; ++k) out[k] = FIXED_ONE;
        update_plasticity(o, g, PLASTIC_REWARD_FOOD, h, out);
        bool changed = false;
        for (int i = 0; i < HID * OUT; ++i) if (o.w2_plastic[i] != 0) changed = true;
        CHECK(changed);
    }

    {
        // r == 0 (raw_reward == reward_ema): no reward-driven change and no decay;
        // nonzero weights must stay bit-exact.
        Genome g{};
        zero_genome(g);
        for (int i = 0; i < HID * OUT; ++i) g.w2[i] = from_float(0.05f) + i;
        Organism o{};
        init_plasticity(o, g);
        o.reward_ema = FIXED_ONE;
        fixed h[HID], out[OUT];
        for (int j = 0; j < HID; ++j) h[j] = FIXED_ONE;
        for (int k = 0; k < OUT; ++k) out[k] = FIXED_ONE;
        update_plasticity(o, g, FIXED_ONE, h, out);
        bool unchanged = true;
        for (int i = 0; i < HID * OUT; ++i) {
            if (o.w2_plastic[i] != g.w2[i]) unchanged = false;
        }
        CHECK(unchanged);
    }

    {
        Genome g{};
        zero_genome(g);
        Organism o{};
        init_plasticity(o, g);
        fixed h[HID] = {};
        fixed out[OUT] = {};
        for (int t = 0; t < 1000; ++t) {
            update_plasticity(o, g, PLASTIC_REWARD_FOOD, h, out);
        }
        fixed err = abs_fixed(sub(o.reward_ema, PLASTIC_REWARD_FOOD));
        CHECK(err <= from_float(0.05f));
        CHECK(o.w2_plastic[0] == 0);
    }

    {
        Genome g{};
        zero_genome(g);
        Organism o{};
        init_plasticity(o, g);
        fixed h[HID], out[OUT];
        for (int j = 0; j < HID; ++j) h[j] = from_float(0.2f);
        for (int k = 0; k < OUT; ++k) out[k] = from_float(0.2f);
        for (int t = 0; t < 200; ++t) update_plasticity(o, g, PLASTIC_REWARD_FOOD, h, out);
        fixed w_pos = o.w2_plastic[0];
        CHECK(w_pos > 0);
        for (int t = 0; t < 200; ++t) update_plasticity(o, g, -PLASTIC_REWARD_FOOD, h, out);
        fixed w_neg = o.w2_plastic[0];
        CHECK(w_neg < 0);
        fixed lim = add(mul(abs_fixed(w_pos), from_int(2)), FIXED_ONE / 100);
        CHECK(abs_fixed(w_neg) <= lim);
        CHECK(abs_fixed(w_neg) <= WEIGHT_CLIP);
        std::printf("centering: w_after_+200=%.4f w_after_-200=%.4f\n",
                    static_cast<double>(to_float(w_pos)), static_cast<double>(to_float(w_neg)));
    }

    {
        Genome g{};
        zero_genome(g);
        fixed h[HID] = {};
        fixed out[OUT] = {};
        int ns[3] = {10, 50, 100};
        bool all_ok = true;
        for (int ni = 0; ni < 3; ++ni) {
            int n = ns[ni];
            fixed expected = FIXED_ONE;
            for (int t = 0; t < n; ++t) expected = mul(g.decay, expected);
            for (int idx = 0; idx < HID * OUT; ++idx) {
                Organism o{};
                init_plasticity(o, g);
                o.elig[idx] = FIXED_ONE;
                for (int t = 0; t < n; ++t) update_plasticity(o, g, 0, h, out);
                fixed diff = abs_fixed(sub(o.elig[idx], expected));
                fixed tol = div(expected, from_int(100));
                if (tol < 2) tol = 2;
                if (diff > tol) all_ok = false;
            }
        }
        CHECK(all_ok);
    }

    {
        Genome g{};
        zero_genome(g);
        Organism o{};
        init_plasticity(o, g);
        fixed h[HID], out[OUT];
        for (int j = 0; j < HID; ++j) h[j] = FIXED_ONE;
        for (int k = 0; k < OUT; ++k) out[k] = FIXED_ONE;
        fixed huge = from_int(1000);
        bool bounded = true;
        for (int t = 0; t < 1000; ++t) {
            update_plasticity(o, g, huge, h, out);
            for (int i = 0; i < HID * OUT; ++i) {
                if (o.w2_plastic[i] < -WEIGHT_CLIP || o.w2_plastic[i] > WEIGHT_CLIP) bounded = false;
            }
        }
        CHECK(bounded);
    }

    {
        Genome genomes[POP];
        Organism orgs[POP];
        for (int i = 0; i < POP; ++i) {
            randomize_genome(genomes[i], rng);
            init_plasticity(orgs[i], genomes[i]);
            for (int j = 0; j < HID * OUT; ++j) {
                orgs[i].w2_plastic[j] = add(orgs[i].w2_plastic[j], from_int(i + 1));
            }
        }
        lamarckian_update(genomes, orgs);
        bool ok = true;
        for (int i = 0; i < POP; ++i) {
            for (int j = 0; j < HID * OUT; ++j) {
                if (genomes[i].w2[j] != orgs[i].w2_plastic[j]) ok = false;
            }
        }
        CHECK(ok);
    }

    {
        Genome genomes[POP];
        Organism orgs[POP];
        for (int i = 0; i < POP; ++i) {
            randomize_genome(genomes[i], rng);
            init_plasticity(orgs[i], genomes[i]);
            orgs[i].alive = true;
        }
        orgs[0].alive = false;
        for (int j = 0; j < HID * OUT; ++j) {
            orgs[0].w2_plastic[j] = add(orgs[0].w2_plastic[j], from_int(7));
        }
        Genome dead_before = genomes[0];
        lamarckian_update(genomes, orgs);
        bool ok = true;
        for (int j = 0; j < HID * OUT; ++j) {
            if (genomes[0].w2[j] != orgs[0].w2_plastic[j]) ok = false;
        }
        CHECK(ok);
        CHECK(genomes[0].w2[0] != dead_before.w2[0]);
    }

    {
        constexpr int TICKS = 200;
        constexpr int GENS = 200;
        Rng erng;
        erng.seed(20240607u);
        World w;
        Genome genomes[POP];
        Organism orgs[POP];
        for (int i = 0; i < POP; ++i) randomize_genome(genomes[i], erng);
        int first10_food = 0;
        int last10_food = 0;
        for (int gen = 0; gen < GENS; ++gen) {
            world_reset(w, 1234u + static_cast<uint32_t>(gen));
            for (int i = 0; i < POP; ++i) {
                organism_reset(orgs[i], w, erng, orgs, POP_MAX);
                init_plasticity(orgs[i], genomes[i]);
            }
            for (int t = 0; t < TICKS; ++t) {
                if (t % FOOD_SPAWN_PERIOD == 0) world_spawn_food(w);
                for (int i = 0; i < POP; ++i) {
                    if (!orgs[i].alive) continue;
                    fixed in[IN];
                    fixed out[OUT];
                    fixed h[HID];
                    organism_sense(orgs[i], w, in);
                    forward_plastic(orgs[i], genomes[i], in, out, h);
                    bool ate = organism_act(orgs[i], w, out, orgs, POP_MAX);
                    fixed reward = ate ? PLASTIC_REWARD_FOOD : PLASTIC_REWARD_TICK;
                    update_plasticity(orgs[i], genomes[i], reward, h, out);
                }
                w.tick++;
            }
            fixed fitness[POP];
            int gen_food = 0;
            for (int i = 0; i < POP; ++i) {
                fitness[i] = from_int(orgs[i].food_eaten);
                gen_food += orgs[i].food_eaten;
            }
            lamarckian_update(genomes, orgs);
            next_generation(genomes, fitness, erng);
            if (gen < 10) first10_food += gen_food;
            if (gen >= GENS - 10) last10_food += gen_food;
        }
        double first10 = static_cast<double>(first10_food) / (10.0 * POP);
        double last10 = static_cast<double>(last10_food) / (10.0 * POP);
        std::printf("plasticity evolution: first10_avg=%.4f last10_avg=%.4f\n", first10, last10);
        CHECK(last10 > first10);
    }

    {
        Genome g;
        randomize_genome(g, rng);
        Organism o{};
        init_plasticity(o, g);
        fixed h[HID], out[OUT];
        for (int j = 0; j < HID; ++j) h[j] = from_float(0.3f);
        for (int k = 0; k < OUT; ++k) out[k] = from_float(0.3f);
        fixed max_abs = 0;
        bool bounded = true;
        fixed cap = add(WEIGHT_CLIP, 1);
        for (int t = 0; t < 500; ++t) {
            fixed reward = (t % 50 == 0) ? PLASTIC_REWARD_FOOD : PLASTIC_REWARD_TICK;
            update_plasticity(o, g, reward, h, out);
            for (int i = 0; i < HID * OUT; ++i) {
                fixed a = abs_fixed(o.w2_plastic[i]);
                if (a > max_abs) max_abs = a;
                if (a > cap) bounded = false;
            }
        }
        std::printf("max |w2_plastic| over 500 ticks: %.5f (clip %.5f)\n",
                    static_cast<double>(to_float(max_abs)), static_cast<double>(to_float(WEIGHT_CLIP)));
        CHECK(bounded);
    }

    TEST_SUMMARY();
}
