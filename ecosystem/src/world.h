#pragma once
#include "config.h"
#include "rng.h"

struct World {
    uint8_t food[GRID_W * GRID_H];    // 0 = none, 1..RESOURCE_MAX = resource
    uint8_t walls[GRID_W * GRID_H];
    uint8_t buried[GRID_W * GRID_H];
    int food_count;
    uint16_t tick;
    Rng rng;
    int pop_count;
    uint16_t next_id;
    int wall_count;
};

inline int max_walls() noexcept {
    return (MAX_WALL_PERCENT * GRID_W * GRID_H) / 100;
}

void world_reset(World& w, uint32_t seed) noexcept;
void world_spawn_food(World& w) noexcept;
int world_count_walls(const World& w) noexcept;
bool world_find_free_cell(World& w, int& out_x, int& out_y) noexcept;

struct Organism;
struct Genome;
int world_find_free_slot(const Organism* orgs, int pop_max) noexcept;
int world_count_pop(const Organism* orgs, int pop_max) noexcept;
void world_reap_dead(World& w, Organism* orgs, int pop_max) noexcept;
void world_seed_minimum(World& w, Organism* orgs, Genome* genomes, Rng& rng, int pop_max) noexcept;
void world_seed_population(World& w, Organism* orgs, Genome* genomes, Rng& rng, int pop_max, int target) noexcept;
