#pragma once
#include "genome.h"

int tournament_select(const fixed fitness[POP], int k, Rng& rng) noexcept;
void next_generation(Genome genomes[POP], const fixed fitness[POP], Rng& rng) noexcept;
