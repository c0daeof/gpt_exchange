#pragma once
#include "fixed.h"

#include "layout.h"
constexpr int POP = 32;
constexpr int EPISODE_TICKS = 500;  // model A only; not used in model C

// 5x5 local vision window
constexpr int WINDOW_HALF = 2;
constexpr int WINDOW_SIZE = 2 * WINDOW_HALF + 1;
constexpr int WINDOW_CELLS = WINDOW_SIZE * WINDOW_SIZE;
constexpr fixed CELL_EMPTY = 0;
constexpr fixed CELL_WALL = -FIXED_ONE;
constexpr fixed CELL_FOOD = FIXED_ONE;
constexpr fixed CELL_BURIED = from_float(-0.5f);

// Inventory limit
constexpr int MAX_MATERIAL = 2;

// OUT: dx, dy, eat, dig, build
constexpr int OUT = 5;
static_assert(OUT == 5, "OUT must be 5");

// IN = 9 base + 25 window + OUT prev_out + 1 material + 2 (sin/cos heading)
//      + 2 relative bearing (sin/cos food-heading) + 1 stuck + 1 exploration
constexpr int IN = 9 + WINDOW_CELLS + OUT + 1 + 2 + 2 + 1 + 1;
static_assert(IN == 46, "IN must be 46");

constexpr fixed MAX_TURN_PER_TICK = from_float(0.05f);
constexpr fixed DIR_SNAP_THRESH = from_float(0.383f);

// Digging / building
constexpr fixed DIG_COST = from_float(0.1f);
constexpr fixed BUILD_COST = from_float(0.05f);
constexpr fixed EAT_THRESHOLD = from_float(0.3f);
constexpr fixed TURN_SCALE = from_float(0.1f);
constexpr fixed SPEED_BIAS = from_float(0.5f);
constexpr int BURIED_FOOD_PERCENT = 70;
constexpr int HID = 32;

constexpr int ELITE_COUNT = 4;  // model A only; not used in model C
constexpr int TOURNAMENT_K = 3;  // model A only; not used in model C

constexpr fixed MUT_SIGMA = from_float(0.2f);
constexpr fixed MUT_RATE = from_float(0.10f);
constexpr fixed ETA_START = from_float(0.01f);
constexpr fixed DECAY_START = from_float(0.95f);
constexpr fixed WEIGHT_CLIP = from_float(3.0f);
// Not used in hot-path (task 2-fix). Kept for experiments.
constexpr fixed WEIGHT_DECAY = from_float(0.999f);

constexpr int FOOD_START = 2000;
constexpr int FOOD_MAX = 4000;
constexpr int RESOURCE_MAX = 10;
constexpr int FOOD_SPAWN_PERIOD = 10;  // UNUSED: plants replace instant respawn

// Living plant ecology
constexpr int MAX_PLANTS = 40;
constexpr int PLANT_MAX_CELLS = 64;
constexpr int PLANT_MAX_RADIUS = 6;
constexpr int PLANT_GROW_INTERVAL_MIN = 8;
constexpr int PLANT_GROW_INTERVAL_MAX = 20;
constexpr int PLANT_GERMINATION_MIN = 20;
constexpr int PLANT_GERMINATION_MAX = 60;
constexpr int PLANT_RESPAWN_MIN = 100;
constexpr int PLANT_RESPAWN_MAX = 500;
constexpr int PLANT_RESEED_MIN_DISTANCE = 20;
constexpr int PLANT_PLACE_ATTEMPTS = 80;

constexpr fixed INIT_SIGMA = from_float(0.1f);
constexpr fixed MUT_SIGMA_ETA = from_float(0.05f);
constexpr fixed ENERGY_COST = from_float(0.1f);
constexpr fixed ENERGY_START = from_int(100);
constexpr fixed ENERGY_PER_TICK = from_float(0.05f);
constexpr fixed ENERGY_PER_MOVE = from_float(0.01f);
constexpr fixed ENERGY_PER_FOOD = from_int(10);
constexpr fixed SPEED = from_float(1.0f);
constexpr fixed ETA_MIN = from_float(0.002f);
constexpr fixed ETA_MAX = from_float(0.05f);
constexpr fixed DECAY_MIN = from_float(0.85f);
constexpr fixed DECAY_MAX = from_float(0.995f);

constexpr int SHOWCASE_TRAIN_GENS = 5;    // UNUSED: showcase removed
constexpr int TRAIL_LEN = 50;
constexpr int PANEL_HIST = 10;
constexpr int NUM_SPEEDS = 4;

constexpr fixed PLASTIC_REWARD_FOOD = from_int(1);
constexpr fixed PLASTIC_REWARD_TICK = from_float(-0.01f);
constexpr fixed REWARD_EMA_ALPHA = from_float(0.01f);

constexpr int WALL_COUNT_MIN = 3;
constexpr int WALL_COUNT_MAX = 6;
constexpr fixed WALL_AREA_MAX = from_float(0.20f);

// Cellular automata caves
constexpr int CA_FILL_PERCENT = 45;
constexpr int CA_ITERATIONS = 5;
constexpr int CA_BORDER = 2;
constexpr int CA_MIN_REGION = 15;
constexpr int MAX_WALL_PERCENT = 65;

// UNUSED: caves/patches removed (CA generator + random food instead)
constexpr int CAVE_GRID = 3;              // UNUSED
constexpr int CAVE_SIZE = 8;              // UNUSED
constexpr int CAVE_WALL = 3;              // UNUSED
constexpr int CAVE_MARGIN = 1;            // UNUSED
constexpr int NUM_PATCHES = 9;            // UNUSED: patches removed
constexpr int PATCH_RADIUS_MIN = 2;       // UNUSED
constexpr int PATCH_RADIUS_MAX = 2;       // UNUSED
constexpr int PATCH_CAP = 8;              // UNUSED
constexpr int PATCH_REGEN_PERIOD = 150;   // UNUSED
constexpr int VISITED_HISTORY = 16;
constexpr fixed REWARD_NEW_CELL = from_float(0.05f);
constexpr int WALL_RAY_LEN_LEGACY = 3;  // legacy, not used (replaced by 5x5 window)

// Model C (continuous reproduction)
constexpr int POP_MAX = 128;
constexpr int POP_MIN = 8;
constexpr int POP_INITIAL = 64;
// Task 10.5 age-mortality experiment switch:
// 0 = original age death (MAX_AGE=5000), 1 = disabled (energy-only),
// 2 = extended age death (MAX_AGE=20000). Change this one value + rebuild.
constexpr int AGE_DEATH_MODE = 1;
constexpr int MAX_AGE = (AGE_DEATH_MODE == 2) ? 20000 : 5000;
constexpr bool ENABLE_AGE_DEATH = (AGE_DEATH_MODE != 1);
constexpr int INIT_MUTATIONS = 5;  // founder diversity bootstrap (model C)
constexpr int GENERATION_PERIOD = 2000;
constexpr int SHOWCASE_DURATION = 500;    // UNUSED: showcase removed
constexpr int TOTAL_TICKS = 1000000;  // 500 periods of GENERATION_PERIOD
constexpr fixed REPRO_THRESHOLD = from_int(114);
constexpr fixed REPRO_COST = from_int(15);
constexpr fixed REPRO_CHILD_ENERGY = from_int(60);
