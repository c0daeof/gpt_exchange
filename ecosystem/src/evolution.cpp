#include "evolution.h"

int tournament_select(const fixed fitness[POP], int k, Rng& rng) noexcept {
    int best = rng.next_int(POP);
    fixed best_fit = fitness[best];
    for (int i = 1; i < k; ++i) {
        int idx = rng.next_int(POP);
        if (fitness[idx] > best_fit) {
            best_fit = fitness[idx];
            best = idx;
        }
    }
    return best;
}

void next_generation(Genome genomes[POP], const fixed fitness[POP], Rng& rng) noexcept {
    int idx[POP];
    for (int i = 0; i < POP; ++i) idx[i] = i;
    for (int i = 1; i < POP; ++i) {
        int key = idx[i];
        int j = i - 1;
        while (j >= 0 && fitness[idx[j]] < fitness[key]) {
            idx[j + 1] = idx[j];
            --j;
        }
        idx[j + 1] = key;
    }

    Genome next[POP];
    for (int i = 0; i < ELITE_COUNT; ++i) {
        next[i] = genomes[idx[i]];
    }
    for (int i = ELITE_COUNT; i < POP; ++i) {
        int p1 = tournament_select(fitness, TOURNAMENT_K, rng);
        int p2 = tournament_select(fitness, TOURNAMENT_K, rng);
        Genome child = crossover_genome(genomes[p1], genomes[p2], rng);
        mutate_genome(child, rng);
        next[i] = child;
    }
    for (int i = 0; i < POP; ++i) {
        genomes[i] = next[i];
    }
}
