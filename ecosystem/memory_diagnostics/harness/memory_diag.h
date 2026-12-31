#pragma once
#include "config.h"
#include "world.h"
#include "organism.h"
#include "genome.h"

void md_init(const char* run_id, uint32_t world_seed, uint32_t pop_seed, int logging);
void md_begin_tick(uint32_t tick_no);
void md_initial(const World& w, const Organism* orgs, const Genome* genomes, int pop_max);
void md_after_act(int slot, const Organism& o, const Genome& g,
                  const fixed in[IN], const fixed out[OUT], uint32_t tick_no);
void md_finish(uint32_t tick_no);

extern bool g_md_plastic_sample;
void md_plastic_sample_after(const Organism& o, const fixed old_w[HID * OUT], uint32_t tick_no);
