#pragma once
#include "config.h"
#include "world.h"
#include "organism.h"
#include "genome.h"
#include "rng.h"

// Read-only brain snapshot captured once per organism decision in the visual
// runtime. Captured immediately after sense+forward, before act.
struct BrainSnapshot {
    fixed input[IN];
    fixed hidden[HID];
    fixed output[OUT];
    fixed w2_plastic[HID * OUT];
    uint16_t organism_id;
    uint32_t tick;
    uint8_t valid;
};

// Model C visualization state: one continuously running main world.
struct SimState {
    World world;
    Organism orgs[POP_MAX];
    Genome genomes[POP_MAX];
    Rng rng;
    uint32_t seed;
    uint32_t ticks;

    int period;
    int period_births;
    int period_deaths;
    int period_builds;
    fixed period_lifetime_sum;
    int period_lifetime_deaths;
    fixed last_avg_lifetime_fit;
    int period_ticks;
    int period_turn_sat;
    int period_speed_zero;
    int period_eat_trig;
    int period_at_food;
    int period_age_death_sum;
    int period_stuck;
    fixed last_sat_turn_pct;
    fixed last_speed_zero_pct;
    fixed last_eat_trig_pct;
    fixed last_at_food_pct;
    fixed last_avg_age_death;
    fixed last_stuck_pct;
    int last_births;
    int last_deaths;
    fixed last_avg_fit;
    fixed last_avg_material;
    fixed last_avg_builds;

    fixed hist_avg_fit[PANEL_HIST];
    fixed hist_max_fit[PANEL_HIST];
    int hist_idx;
    fixed avg_eta;
    fixed avg_decay;

    int selected_idx;
    int best_idx;

    int16_t trail_best_x[TRAIL_LEN];
    int16_t trail_best_y[TRAIL_LEN];
    int trail_best_count;
    int trail_best_head;

    int16_t trail_sel_x[TRAIL_LEN];
    int16_t trail_sel_y[TRAIL_LEN];
    int trail_sel_count;
    int trail_sel_head;

    int last_act_idx;
    uint32_t last_act_tick;
    uint8_t last_act_valid;
    fixed last_in[IN];
    fixed last_h[HID];
    fixed last_out[OUT];
    BrainSnapshot brain_snaps[POP_MAX];
    uint8_t last_action_flags[POP_MAX];
};

SimState& sim_state();
