#pragma once
#include "config.h"
#include "rng.h"

struct Genome {
    fixed w1[IN * HID];
    fixed b1[HID];
    fixed w2[HID * OUT];
    fixed b2[OUT];
    fixed eta;
    fixed decay;
};

void randomize_genome(Genome& g, Rng& rng);
void mutate_genome(Genome& g, Rng& rng);
Genome crossover_genome(const Genome& a, const Genome& b, Rng& rng);
