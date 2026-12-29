#include "plasticity.h"

void init_plasticity(Organism& o, const Genome& g) noexcept {
    for (int i = 0; i < HID * OUT; ++i) {
        o.w2_plastic[i] = g.w2[i];
        o.elig[i] = 0;
    }
    o.reward_ema = 0;
}

void update_plasticity(Organism& o, const Genome& g, fixed raw_reward,
                       const fixed h[HID], const fixed out[OUT]) noexcept {
    fixed r = sub(raw_reward, o.reward_ema);
    o.reward_ema = add(o.reward_ema, mul(REWARD_EMA_ALPHA, r));

    for (int j = 0; j < HID; ++j) {
        for (int k = 0; k < OUT; ++k) {
            int idx = j * OUT + k;
            fixed contrib = mul(h[j], out[k]);
            o.elig[idx] = add(mul(g.decay, o.elig[idx]), contrib);
            fixed delta = mul(mul(g.eta, r), o.elig[idx]);
            o.w2_plastic[idx] = add(o.w2_plastic[idx], delta);
            o.w2_plastic[idx] = clamp_fixed(o.w2_plastic[idx], -WEIGHT_CLIP, WEIGHT_CLIP);
            // Weight decay is not applied in the hot-path (task 2-fix): clip prevents
            // blow-up, and per-tick decay combined with Lamarckian inheritance corrupts
            // the genome.
        }
    }
}

// currently not called from training loop; kept for future experiments
void lamarckian_update(Genome genomes[POP], const Organism orgs[POP]) noexcept {
    for (int i = 0; i < POP; ++i) {
        for (int j = 0; j < HID * OUT; ++j) {
            genomes[i].w2[j] = orgs[i].w2_plastic[j];
        }
    }
}
