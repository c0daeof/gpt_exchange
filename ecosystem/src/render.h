#pragma once
#include <cstdint>

#include "layout.h"
#include "input_layout.h"

constexpr int VIEW_GRID_W = GRID_W;
constexpr int VIEW_GRID_H = GRID_H;
constexpr int VIEW_POP = 128;
constexpr int VIEW_IN = IN;
constexpr int VIEW_HID = 32;
constexpr int VIEW_ACTION_OUT = ACTION_OUT;
constexpr int VIEW_OUT = OUT;
constexpr int VIEW_MEMORY = MEMORY_CHANNELS;
constexpr int VIEW_TRAIL_LEN = 50;
constexpr int VIEW_SEL_TRAIL_LEN = 50;
constexpr int VIEW_PANEL_HIST = 10;
constexpr int VIEW_VISITED = 16;
constexpr int VIEW_PLANTS = 40;

constexpr uint8_t ACT_MOVED = 1 << 0;
constexpr uint8_t ACT_BLOCKED = 1 << 1;
constexpr uint8_t ACT_ATE = 1 << 2;
constexpr uint8_t ACT_DUG = 1 << 3;
constexpr uint8_t ACT_BUILT = 1 << 4;

struct RenderOrg {
    float x;
    float y;
    float heading;
    bool alive;
    float energy;
    float hue;
};

struct RenderPlant {
    float cx;
    float cy;
    float radius;
    float max_radius;
    uint8_t state;
    bool active;
};

struct RenderView {
    uint8_t food[VIEW_GRID_W * VIEW_GRID_H];
    uint8_t walls[VIEW_GRID_W * VIEW_GRID_H];
    uint8_t buried[VIEW_GRID_W * VIEW_GRID_H];
    int food_count;
    int food_total;
    float wall_pct;
    RenderPlant plants[VIEW_PLANTS];
    int plant_seedlings;
    int plant_growing;
    int plant_mature;
    int plant_depleted;
    int best_idx;
    int alive_count;
    RenderOrg orgs[VIEW_POP];
    float trail_x[VIEW_TRAIL_LEN];
    float trail_y[VIEW_TRAIL_LEN];
    int trail_count;
    int trail_head;
    int period;
    int pop;
    int births;
    int deaths;
    float hist_avg[VIEW_PANEL_HIST];
    float hist_max[VIEW_PANEL_HIST];
    int hist_count;
    float avg_eta;
    float avg_decay;
    float plastic_delta;

    uint32_t world_tick;
    float last_avg_fit;
    float last_avg_material;
    float last_avg_builds;
    int selected_idx;
    int brain_idx;
    int brain_id;
    int best_id;
    int brain_age;
    float brain_energy;
    int brain_food;
    float brain_hue;
    float brain_eta;
    float brain_decay;
    int brain_ticks_since_new_cell;
    float brain_stagnation;
    int brain_exploration_events;
    uint8_t brain_action_flags;
    int8_t last_action_result[ACTION_COUNT];   // -1 fail, 0 none, +1 success
    uint8_t last_action_reason[ACTION_COUNT];  // per-action failure reason code
    uint8_t recent_food_timer;
    uint8_t recent_fail_timer;
    float memory[VIEW_MEMORY];   // current Organism.memory[0..7]
    bool brain_snapshot_valid;
    uint32_t brain_snapshot_tick;
    int brain_food_mem_x;
    int brain_food_mem_y;
    bool brain_food_mem_valid;
    float w1[VIEW_IN * VIEW_HID];
    float w2[VIEW_HID * VIEW_OUT];
    float w2_genome[VIEW_HID * VIEW_OUT];
    float act_in[VIEW_IN];
    float act_h[VIEW_HID];
    float act_out[VIEW_OUT];
    float sel_trail_x[VIEW_SEL_TRAIL_LEN];
    float sel_trail_y[VIEW_SEL_TRAIL_LEN];
    int sel_trail_count;
    int sel_trail_head;
    float sel_hist_x[VIEW_VISITED];
    float sel_hist_y[VIEW_VISITED];
    int sel_hist_count;
    int sel_hist_head;
};

struct PanelActions {
    bool toggle_pause;
    bool step_tick;
    bool set_speed;
    float speed_value;
    bool shuffle;
    bool clear_selection;
};

const RenderView& render_view();
void render_map_update_input();
bool render_map_screen_to_cell(float mx, float my, int& cx, int& cy);
void render_map_set_zoom(float zoom);
void render_set_initial_tab(int tab);
void render_world();
void render_panel(bool paused, float speed_mult, uint32_t seed, PanelActions& actions);

void sim_init(uint32_t seed);
void sim_advance_tick();
void sim_shuffle(uint32_t seed);
int sim_generation();
void sim_select_cell(int cx, int cy);
void sim_select_clear();
