#pragma once
#include "config.h"
#include "world.h"

struct Genome;

struct Organism {
    fixed x, y;
    fixed energy;
    int16_t food_eaten;
    int16_t death_food_eaten;
    bool alive;
    fixed w2_plastic[HID * OUT];
    fixed elig[HID * OUT];
    fixed reward_ema;
    int16_t history_x[VISITED_HISTORY];
    int16_t history_y[VISITED_HISTORY];
    uint8_t history_head;
    uint8_t history_count;
    int16_t food_mem_x;
    int16_t food_mem_y;
    uint8_t food_mem_valid;
    uint16_t death_tick;
    uint16_t id;
    uint32_t age;
    fixed hue;   // [0, FIXED_ONE) lineage color, inherited
    fixed heading;  // [0, FIXED_ONE) = [0, 2*pi)
    fixed prev_out[ACTION_OUT];  // previous tick's action outputs (recurrent inputs 34..38)
    fixed memory[MEMORY_CHANNELS]; // Task 11.2 working memory (not inherited)
    fixed material;       // inventory, accumulated by digging
    uint8_t stuck;        // 1 if blocked move left organism unmoved last tick
    uint8_t ticks_since_new_cell;  // saturates at 255
    uint16_t exploration_events;   // visits of cells absent from ring history
    // Task 11.1: explicit last-tick action feedback and recent-event timers.
    // result codes: -1 fail, 0 no attempt, +1 success (ACTION_COUNT actions).
    int8_t last_action_result[ACTION_COUNT];
    uint8_t last_action_reason[ACTION_COUNT]; // per-action failure code (0=none)
    uint8_t recent_food_timer;   // 0..RECENT_EVENT_WINDOW
    uint8_t recent_fail_timer;   // 0..RECENT_EVENT_WINDOW
};

void organism_reset(Organism& o, World& w, Rng& rng,
                     const Organism* all_orgs, int n_orgs) noexcept;
void organism_sense(Organism& o, const World& w, fixed in[IN],
                    const Organism* all_orgs = nullptr, int n_orgs = 0) noexcept;
bool organism_act(Organism& o, World& w, const fixed out[OUT],
                  const Organism* all_orgs, int n_orgs) noexcept;
void organism_store_prev_out(Organism& o, const fixed out[OUT]) noexcept;
fixed step_reward(Organism& o, bool ate) noexcept;
void organism_drop_material(Organism& o, World& w,
                            const Organism* all_orgs, int n_orgs) noexcept;
bool organism_try_reproduce(Organism& parent, World& w, Rng& rng,
                            const Genome& parent_genome,
                            Organism orgs[POP_MAX],
                            Genome genomes[POP_MAX]) noexcept;
