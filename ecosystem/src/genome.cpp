#include "genome.h"

static inline fixed mutate_value(fixed v, fixed sigma, Rng& rng) {
    if (rng.next_fixed() < MUT_RATE) {
        return add(v, mul(rng.next_gauss_fixed(), sigma));
    }
    return v;
}

void randomize_genome(Genome& g, Rng& rng) {
    for (int i = 0; i < IN * HID; ++i) {
        g.w1[i] = mul(rng.next_gauss_fixed(), INIT_SIGMA);
    }
    for (int i = 0; i < HID; ++i) {
        g.b1[i] = mul(rng.next_gauss_fixed(), INIT_SIGMA);
    }
    for (int i = 0; i < HID * OUT; ++i) {
        g.w2[i] = mul(rng.next_gauss_fixed(), INIT_SIGMA);
    }
    for (int i = 0; i < OUT; ++i) {
        g.b2[i] = mul(rng.next_gauss_fixed(), INIT_SIGMA);
    }
    g.eta = ETA_START;
    g.decay = DECAY_START;
}

void mutate_genome(Genome& g, Rng& rng) {
    for (int i = 0; i < IN * HID; ++i) {
        g.w1[i] = mutate_value(g.w1[i], MUT_SIGMA, rng);
    }
    for (int i = 0; i < HID; ++i) {
        g.b1[i] = mutate_value(g.b1[i], MUT_SIGMA, rng);
    }
    for (int i = 0; i < HID * OUT; ++i) {
        g.w2[i] = mutate_value(g.w2[i], MUT_SIGMA, rng);
    }
    for (int i = 0; i < OUT; ++i) {
        g.b2[i] = mutate_value(g.b2[i], MUT_SIGMA, rng);
    }
    g.eta = clamp_fixed(mutate_value(g.eta, MUT_SIGMA_ETA, rng), ETA_MIN, ETA_MAX);
    g.decay = clamp_fixed(mutate_value(g.decay, MUT_SIGMA_ETA, rng), DECAY_MIN, DECAY_MAX);
}

Genome crossover_genome(const Genome& a, const Genome& b, Rng& rng) {
    Genome c{};
    for (int i = 0; i < IN * HID; ++i) {
        c.w1[i] = rng.next_int(2) ? b.w1[i] : a.w1[i];
    }
    for (int i = 0; i < HID; ++i) {
        c.b1[i] = rng.next_int(2) ? b.b1[i] : a.b1[i];
    }
    for (int i = 0; i < HID * OUT; ++i) {
        c.w2[i] = rng.next_int(2) ? b.w2[i] : a.w2[i];
    }
    for (int i = 0; i < OUT; ++i) {
        c.b2[i] = rng.next_int(2) ? b.b2[i] : a.b2[i];
    }
    c.eta = rng.next_int(2) ? b.eta : a.eta;
    c.decay = rng.next_int(2) ? b.decay : a.decay;
    return c;
}
