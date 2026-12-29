#pragma once
#include "config.h"
#include "rng.h"

enum PlantState : uint8_t {
    PLANT_SEED = 0,
    PLANT_GROWING = 1,
    PLANT_MATURE = 2,
    PLANT_DEPLETED = 3
};

struct Plant {
    int16_t center_x;
    int16_t center_y;
    uint32_t age;
    uint16_t growth_timer;
    uint16_t state_timer;
    uint8_t state;
    uint8_t radius;
    uint8_t max_radius;
    uint8_t max_cells;
    uint8_t cells_created;
    uint8_t cells_left;
    uint8_t grow_interval;
};

struct World {
    uint8_t food[GRID_W * GRID_H];    // 0 = none, 1..RESOURCE_MAX = resource
    uint8_t walls[GRID_W * GRID_H];
    uint8_t buried[GRID_W * GRID_H];
    int food_count;
    int food_units;
    uint16_t tick;
    Rng rng;
    int pop_count;
    uint16_t next_id;
    int wall_count;
    Plant plants[MAX_PLANTS];
    uint32_t plant_reseeds;       // period counter (reset by main_host)
    uint32_t food_cells_grown;    // period counter (reset by main_host)
    uint32_t food_units_consumed; // period counter (reset by main_host)
};

inline int max_walls() noexcept {
    return (MAX_WALL_PERCENT * GRID_W * GRID_H) / 100;
}

// Allocate a non-zero organism id. uint16_t wrap must never produce id 0,
// because 0 is the empty/reaped-slot sentinel used by pop_count accounting.
inline uint16_t world_alloc_organism_id(World& w) noexcept {
    if (w.next_id == 0) w.next_id = 1;
    uint16_t id = w.next_id++;
    if (w.next_id == 0) w.next_id = 1;
    return id;
}

void world_reset(World& w, uint32_t seed) noexcept;
int world_count_walls(const World& w) noexcept;
void world_update_plants(World& w) noexcept;
void world_food_cell_depleted(World& w, int x, int y) noexcept;

struct Organism;
struct Genome;
int world_find_free_slot(const Organism* orgs, int pop_max) noexcept;
int world_count_pop(const Organism* orgs, int pop_max) noexcept;
void world_reap_dead(World& w, Organism* orgs, int pop_max) noexcept;
void world_seed_minimum(World& w, Organism* orgs, Genome* genomes, Rng& rng, int pop_max) noexcept;
void world_seed_population(World& w, Organism* orgs, Genome* genomes, Rng& rng, int pop_max, int target) noexcept;
