#pragma once
#include "genome.h"
#include "organism.h"

void forward(const Genome& g, const fixed in[IN], fixed out[OUT]) noexcept;
void forward_plastic(const Organism& o, const Genome& g,
                     const fixed in[IN], fixed out[OUT],
                     fixed h_out[HID]) noexcept;
