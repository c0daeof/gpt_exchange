#pragma once
#include "config.h"
#include "world.h"
#include "organism.h"
#include "genome.h"

void sd_init(const char* run_id, const char* variant, uint32_t world_seed,
             uint32_t pop_seed, uint32_t total_ticks, int logging);
void sd_after_forward(const fixed out[OUT], uint32_t tick_no);
void sd_after_tick(const Organism* orgs, int pop_max, uint32_t tick_no);
void sd_period_flush(uint32_t tick_no, int period, int alive);
void sd_finish(uint32_t tick_no);

extern bool g_sd_enabled;
extern uint64_t g_sd_hidden_evals, g_sd_hidden_evals_ov, g_sd_hidden_mul_ov, g_sd_hidden_add_ov;
extern uint64_t g_sd_output_evals, g_sd_output_evals_ov, g_sd_output_mul_ov, g_sd_output_add_ov;
extern uint64_t g_sd_out_evals[OUT], g_sd_out_evals_ov[OUT], g_sd_out_mul_ov[OUT], g_sd_out_add_ov[OUT];
