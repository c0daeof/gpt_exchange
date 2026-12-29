#pragma once
#include <cstdint>

#include "layout.h"

constexpr int VIEW_GRID_W = GRID_W;
constexpr int VIEW_GRID_H = GRID_H;
constexpr int VIEW_POP = 128;
constexpr int VIEW_IN = 45;
constexpr int VIEW_HID = 32;
constexpr int VIEW_OUT = 5;
constexpr int VIEW_TRAIL_LEN = 50;
constexpr int VIEW_SEL_TRAIL_LEN = 50;
constexpr int VIEW_PANEL_HIST = 10;

struct RenderOrg {
    float x;
    float y;
    bool alive;
    float energy;
    float hue;
};

struct RenderView {
    uint8_t food[VIEW_GRID_W * VIEW_GRID_H];
    uint8_t walls[VIEW_GRID_W * VIEW_GRID_H];
    uint8_t buried[VIEW_GRID_W * VIEW_GRID_H];
    int food_count;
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
    float w1[VIEW_IN * VIEW_HID];
    float w2[VIEW_HID * VIEW_OUT];
    float act_in[VIEW_IN];
    float act_h[VIEW_HID];
    float act_out[VIEW_OUT];
    float sel_trail_x[VIEW_SEL_TRAIL_LEN];
    float sel_trail_y[VIEW_SEL_TRAIL_LEN];
    int sel_trail_count;
    int sel_trail_head;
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
void render_world();
void render_panel(bool paused, float speed_mult, uint32_t seed, PanelActions& actions);

void sim_init(uint32_t seed);
void sim_advance_tick();
void sim_shuffle(uint32_t seed);
int sim_generation();
void sim_select_cell(int cx, int cy);
void sim_select_clear();
