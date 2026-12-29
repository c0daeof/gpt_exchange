#pragma once
#include "organism.h"
#include "genome.h"

void init_plasticity(Organism& o, const Genome& g) noexcept;
void update_plasticity(Organism& o, const Genome& g, fixed raw_reward,
                       const fixed h[HID], const fixed out[OUT]) noexcept;
void lamarckian_update(Genome genomes[POP], const Organism orgs[POP]) noexcept;
