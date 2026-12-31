#pragma once
#include "config.h"
#include "world.h"
#include "organism.h"
#include "genome.h"

void ms_init(const char* run_id, const char* variant, uint32_t divisor,
             uint32_t world_seed, uint32_t pop_seed, uint32_t total_ticks, int logging);
void ms_register_initial(const Organism* orgs, int pop_max);
void ms_after_act(int slot, const Organism& o, const fixed in[IN], const fixed out[OUT],
                  fixed energy_before, uint32_t tick_no);
void ms_after_store_prev(int slot, const Organism& o, const fixed out[OUT], uint32_t tick_no);
void ms_on_death(int slot, const Organism& o, uint32_t tick_no);
void ms_on_reproduce(int slot, uint16_t id, uint32_t tick_no);
void ms_after_tick(uint32_t tick_no, const Organism* orgs, int pop_max, int seed_adds);
void ms_flush_period(int period, uint32_t tick_no);
void ms_finish(uint32_t tick_no);

extern bool g_ms_enabled;
extern uint64_t g_ms_hidden_evals, g_ms_hidden_mul_ov, g_ms_hidden_add_ov, g_ms_hidden_evals_ov;
extern uint64_t g_ms_output_evals, g_ms_output_mul_ov, g_ms_output_add_ov, g_ms_output_evals_ov;
