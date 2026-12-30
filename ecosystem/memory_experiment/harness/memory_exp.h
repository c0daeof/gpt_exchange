#pragma once
#include "config.h"
#include "world.h"
#include "organism.h"

void exp_init(const char* run_id, char variant, uint32_t world_seed, uint32_t rng_seed, int logging);
void exp_register_initial(const Organism* orgs, int pop_max);
void exp_after_act(int slot, const Organism& o, const fixed in[IN], const fixed out[OUT],
                   fixed energy_before, bool ate, uint32_t tick_no);
void exp_on_death(int slot, const Organism& o, uint32_t tick_no);
void exp_on_reproduce(int slot, uint16_t id, uint32_t tick_no);
void exp_after_tick(uint32_t tick_no, const World& w, const Organism* orgs, int pop_max, int seed_adds);
void exp_flush_period(int period, uint32_t tick_no);
void exp_finish(uint32_t tick_no);
