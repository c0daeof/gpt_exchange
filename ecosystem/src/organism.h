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
    uint16_t age;
    fixed hue;   // [0, FIXED_ONE) lineage color, inherited
    fixed heading;  // [0, FIXED_ONE) = [0, 2*pi)
    fixed prev_out[OUT];  // previous tick's output (recurrent memory)
    fixed material;       // inventory, accumulated by digging
    uint8_t stuck;        // 1 if blocked move left organism unmoved last tick
    uint8_t ticks_since_new_cell;  // saturates at 255
    uint16_t exploration_events;   // visits of cells absent from ring history
};

void organism_reset(Organism& o, World& w, Rng& rng,
                     const Organism* all_orgs, int n_orgs) noexcept;
void organism_sense(Organism& o, const World& w, fixed in[IN]) noexcept;
bool organism_act(Organism& o, World& w, const fixed out[OUT],
                  const Organism* all_orgs, int n_orgs) noexcept;
fixed step_reward(Organism& o, bool ate) noexcept;
void organism_drop_material(Organism& o, World& w,
                            const Organism* all_orgs, int n_orgs) noexcept;
bool organism_try_reproduce(Organism& parent, World& w, Rng& rng,
                            const Genome& parent_genome,
                            Organism orgs[POP_MAX],
                            Genome genomes[POP_MAX]) noexcept;
