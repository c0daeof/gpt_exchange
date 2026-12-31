#include "organism.h"
#include "genome.h"
#include "plasticity.h"

#ifndef MEMORY_WRITE_DIVISOR
#define MEMORY_WRITE_DIVISOR 1
#endif

static inline void snap_heading8(fixed dir_x, fixed dir_y, int& dx8, int& dy8) noexcept {
    dx8 = 0; dy8 = 0;
    if (dir_x > DIR_SNAP_THRESH) dx8 = 1;
    else if (dir_x < -DIR_SNAP_THRESH) dx8 = -1;
    if (dir_y > DIR_SNAP_THRESH) dy8 = 1;
    else if (dir_y < -DIR_SNAP_THRESH) dy8 = -1;
    if (dx8 == 0 && dy8 == 0) {
        if (abs_fixed(dir_x) > abs_fixed(dir_y)) dx8 = (dir_x > 0) ? 1 : -1;
        else dy8 = (dir_y > 0) ? 1 : -1;
    }
}

// Read-only approximation of the plant stage covering a cell, using existing
// plant disks (world stores no per-cell owner). Used only for sensor inputs.
static uint8_t plant_state_at_cell(const World& w, int cx, int cy) noexcept {
    for (int i = 0; i < MAX_PLANTS; ++i) {
        const Plant& p = w.plants[i];
        if (p.max_radius == 0) continue;
        int dx = cx - static_cast<int>(p.center_x);
        int dy = cy - static_cast<int>(p.center_y);
        int r = static_cast<int>(p.max_radius);
        if (dx * dx + dy * dy > r * r) continue;
        if (p.state == PLANT_GROWING || p.state == PLANT_MATURE || p.state == PLANT_DEPLETED) {
            return p.state;
        }
    }
    return PLANT_SEED; // 0 = none / unknown
}

static inline fixed recent_timer_value(uint8_t timer) noexcept {
    if (timer > RECENT_EVENT_WINDOW) timer = RECENT_EVENT_WINDOW;
    return mul(from_int(static_cast<int32_t>(timer)), RECENT_NORM_STEP);
}

void organism_reset(Organism& o, World& w, Rng& rng,
                     const Organism* all_orgs, int n_orgs) noexcept {
    int cx = GRID_W / 2;
    int cy = GRID_H / 2;
    for (int attempt = 0; attempt < 500; ++attempt) {
        int tx = rng.next_int(GRID_W);
        int ty = rng.next_int(GRID_H);
        int idx = ty * GRID_W + tx;
        if (w.walls[idx] || w.food[idx] > 0) continue;
        bool occupied = false;
        if (all_orgs != nullptr) {
            for (int i = 0; i < n_orgs; ++i) {
                if (&all_orgs[i] == &o) continue;
                if (all_orgs[i].alive && to_int(all_orgs[i].x) == tx && to_int(all_orgs[i].y) == ty) {
                    occupied = true;
                    break;
                }
            }
        }
        if (occupied) continue;
        cx = tx;
        cy = ty;
        break;
    }
    o.heading = rng.next_fixed();
    o.x = add(from_int(cx), FIXED_ONE / 2);
    o.y = add(from_int(cy), FIXED_ONE / 2);
    o.energy = ENERGY_START;
    o.food_eaten = 0;
    o.death_food_eaten = 0;
    o.alive = true;
    for (int i = 0; i < VISITED_HISTORY; ++i) {
        o.history_x[i] = 0;
        o.history_y[i] = 0;
    }
    o.history_head = 0;
    o.history_count = 0;
    o.food_mem_x = 0;
    o.food_mem_y = 0;
    o.food_mem_valid = 0;
    o.death_tick = 0;
    o.id = world_alloc_organism_id(w);
    o.age = 0;
    for (int i = 0; i < ACTION_OUT; ++i) o.prev_out[i] = 0;
    for (int i = 0; i < MEMORY_CHANNELS; ++i) o.memory[i] = 0;
    o.material = 0;
    o.stuck = 0;
    o.ticks_since_new_cell = 0;
    o.exploration_events = 0;
    for (int i = 0; i < ACTION_COUNT; ++i) {
        o.last_action_result[i] = 0;
        o.last_action_reason[i] = 0;
    }
    o.recent_food_timer = 0;
    o.recent_fail_timer = 0;
}

void organism_store_prev_out(Organism& o, const fixed out[OUT]) noexcept {
    for (int k = 0; k < ACTION_OUT; ++k) {
        o.prev_out[k] = clamp_fixed(out[k], -FIXED_ONE, FIXED_ONE);
    }
}

void organism_sense(Organism& o, const World& w, fixed in[IN],
                    const Organism* all_orgs, int n_orgs) noexcept {
    in[0] = sub(mul(div(o.x, from_int(GRID_W)), from_int(2)), FIXED_ONE);
    in[1] = sub(mul(div(o.y, from_int(GRID_H)), from_int(2)), FIXED_ONE);
    in[2] = div(o.energy, ENERGY_START);

    const fixed half = FIXED_ONE / 2;
    int ocx = to_int(o.x);
    int ocy = to_int(o.y);
    fixed head_sin = sin_fixed(o.heading);
    fixed head_cos = cos_fixed(o.heading);

    // Local 5x5 vision window, row-major: top-left (dx=-2,dy=-2) at in[9],
    // center at in[21], bottom-right at in[33]. Out-of-bounds = wall.
    // Detect nearest visible food inside the window only; no global search.
    bool found = false;
    fixed best_dxf = 0;
    fixed best_dyf = 0;
    int best_fx = 0;
    int best_fy = 0;
    fixed best_dist2 = FIXED_MAX;
    for (int dy = -WINDOW_HALF; dy <= WINDOW_HALF; ++dy) {
        for (int dx = -WINDOW_HALF; dx <= WINDOW_HALF; ++dx) {
            int idx = 9 + (dy + WINDOW_HALF) * WINDOW_SIZE + (dx + WINDOW_HALF);
            int cx = ocx + dx;
            int cy = ocy + dy;
            if (cx < 0 || cx >= GRID_W || cy < 0 || cy >= GRID_H) {
                in[idx] = CELL_WALL;
            } else if (w.walls[cy * GRID_W + cx]) {
                in[idx] = w.buried[cy * GRID_W + cx] ? CELL_BURIED : CELL_WALL;
            } else if (w.food[cy * GRID_W + cx] > 0) {
                in[idx] = CELL_FOOD;
                fixed dxf = sub(add(from_int(cx), half), o.x);
                fixed dyf = sub(add(from_int(cy), half), o.y);
                fixed dist2 = add(mul(dxf, dxf), mul(dyf, dyf));
                if (!found || dist2 < best_dist2) {
                    best_dist2 = dist2;
                    best_dxf = dxf;
                    best_dyf = dyf;
                    best_fx = cx;
                    best_fy = cy;
                    found = true;
                }
            } else {
                in[idx] = CELL_EMPTY;
            }
        }
    }

    if (found) {
        in[3] = div(best_dxf, from_int(WINDOW_SIZE));
        in[4] = div(best_dyf, from_int(WINDOW_SIZE));
        fixed dist = sqrt_fixed(best_dist2);
        in[5] = div(FIXED_ONE, add(FIXED_ONE, dist));
        o.food_mem_x = static_cast<int16_t>(best_fx);
        o.food_mem_y = static_cast<int16_t>(best_fy);
        o.food_mem_valid = 1;
    } else {
        in[3] = 0;
        in[4] = 0;
        in[5] = 0;
        if (o.food_mem_valid) {
            int mdx = static_cast<int>(o.food_mem_x) - ocx;
            int mdy = static_cast<int>(o.food_mem_y) - ocy;
            if (mdx >= -WINDOW_HALF && mdx <= WINDOW_HALF &&
                mdy >= -WINDOW_HALF && mdy <= WINDOW_HALF) {
                // Remembered cell is locally observable and has no food now.
                o.food_mem_valid = 0;
                o.food_mem_x = 0;
                o.food_mem_y = 0;
            }
        }
    }

    in[6] = div(from_int(o.age), from_int(MAX_AGE));
    if (o.food_mem_valid) {
        fixed mdxf = sub(add(from_int(static_cast<int>(o.food_mem_x)), half), o.x);
        fixed mdyf = sub(add(from_int(static_cast<int>(o.food_mem_y)), half), o.y);
        in[7] = div(mdxf, from_int(GRID_W));
        in[8] = div(mdyf, from_int(GRID_H));
    } else {
        in[7] = 0;
        in[8] = 0;
    }

    in[34] = o.prev_out[0];
    in[35] = o.prev_out[1];
    in[36] = o.prev_out[2];
    in[37] = o.prev_out[3];
    in[38] = o.prev_out[4];
    in[39] = div(o.material, from_int(MAX_MATERIAL));
    in[40] = head_sin;
    in[41] = head_cos;

    // Relative bearing to nearest food currently inside the 5x5 window.
    // in[42] = sin(theta_food - heading), in[43] = cos(...); zero if none.
    fixed rel_sin = 0;
    fixed rel_cos = 0;
    if (found) {
        fixed food_dist = sqrt_fixed(best_dist2);
        if (food_dist > 0) {
            fixed food_dx_unit = div(best_dxf, food_dist);
            fixed food_dy_unit = div(best_dyf, food_dist);
            rel_sin = sub(mul(head_cos, food_dy_unit), mul(head_sin, food_dx_unit));
            rel_cos = add(mul(head_cos, food_dx_unit), mul(head_sin, food_dy_unit));
        }
    }
    in[42] = rel_sin;
    in[43] = rel_cos;
    in[44] = o.stuck ? FIXED_ONE : 0;
    uint8_t stagn = o.ticks_since_new_cell > 64 ? 64 : o.ticks_since_new_cell;
    in[45] = div(from_int(stagn), from_int(64));

    // ---- Task 11.1: rich sensory inputs (indices defined in config.h) ----
    bool food_under = false;
    uint8_t under_stage = 0;
    if (ocx >= 0 && ocx < GRID_W && ocy >= 0 && ocy < GRID_H) {
        int cur_idx = ocy * GRID_W + ocx;
        food_under = (w.food[cur_idx] > 0);
        if (food_under) {
            under_stage = plant_state_at_cell(w, ocx, ocy);
        } else if (plant_state_at_cell(w, ocx, ocy) == PLANT_DEPLETED) {
            under_stage = PLANT_DEPLETED; // depleted plant disk covers cell
        }
    }
    fixed under_res = 0;
    if (food_under && ocx >= 0 && ocx < GRID_W && ocy >= 0 && ocy < GRID_H) {
        int cur_idx = ocy * GRID_W + ocx;
        under_res = div(from_int(w.food[cur_idx]), from_int(RESOURCE_MAX));
    }
    fixed near_res = 0;
    uint8_t near_stage = PLANT_SEED;
    if (found) {
        int nidx = best_fy * GRID_W + best_fx;
        near_res = div(from_int(w.food[nidx]), from_int(RESOURCE_MAX));
        near_stage = plant_state_at_cell(w, best_fx, best_fy);
    }
    in[IN_FOOD_UNDER] = food_under ? FIXED_ONE : 0;
    in[IN_FOOD_UNDER_RESOURCE] = under_res;
    in[IN_FOOD_UNDER_STAGE] = STAGE_NORM[under_stage & 3u];
    in[IN_FOOD_NEAR_RESOURCE] = near_res;
    in[IN_FOOD_NEAR_STAGE] = STAGE_NORM[near_stage & 3u];

    int dx8 = 0, dy8 = 0;
    snap_heading8(head_cos, head_sin, dx8, dy8);
    int tx = ocx + dx8;
    int ty = ocy + dy8;
    bool in_bounds = (tx >= 0 && tx < GRID_W && ty >= 0 && ty < GRID_H);
    bool target_wall = in_bounds && w.walls[ty * GRID_W + tx] != 0;
    bool target_food = in_bounds && w.food[ty * GRID_W + tx] > 0;
    bool target_other = false;
    bool other_nearby = false;
    fixed other_d2 = FIXED_MAX;
    fixed other_dx = 0, other_dy = 0;
    if (all_orgs != nullptr) {
        for (int k = 0; k < n_orgs; ++k) {
            if (&all_orgs[k] == &o || !all_orgs[k].alive) continue;
            const Organism& oth = all_orgs[k];
            int ocx_oth = to_int(oth.x);
            int ocy_oth = to_int(oth.y);
            if (in_bounds && ocx_oth == tx && ocy_oth == ty) {
                target_other = true;
            }
            int dcx = ocx_oth - ocx;
            int dcy = ocy_oth - ocy;
            if (dcx >= -WINDOW_HALF && dcx <= WINDOW_HALF &&
                dcy >= -WINDOW_HALF && dcy <= WINDOW_HALF) {
                fixed ddx = sub(oth.x, o.x);
                fixed ddy = sub(oth.y, o.y);
                fixed d2 = add(mul(ddx, ddx), mul(ddy, ddy));
                if (!other_nearby || d2 < other_d2) {
                    other_nearby = true;
                    other_d2 = d2;
                    other_dx = ddx;
                    other_dy = ddy;
                }
            }
        }
    }
    bool target_empty = in_bounds && !target_wall && !target_food && !target_other;
    in[IN_AHEAD_FREE] = (in_bounds && !target_wall && !target_other) ? FIXED_ONE : 0;
    in[IN_AHEAD_WALL] = (!in_bounds || target_wall) ? FIXED_ONE : 0;
    in[IN_AHEAD_OTHER_ORG] = target_other ? FIXED_ONE : 0;
    in[IN_CAN_DIG] = (target_wall && o.material < from_int(MAX_MATERIAL)) ? FIXED_ONE : 0;
    in[IN_CAN_BUILD] = (target_empty && o.material > 0 && w.wall_count < max_walls()) ? FIXED_ONE : 0;

    fixed other_rel_sin = 0, other_rel_cos = 0;
    if (other_nearby && other_d2 > 0) {
        fixed od = sqrt_fixed(other_d2);
        if (od > 0) {
            fixed ux = div(other_dx, od);
            fixed uy = div(other_dy, od);
            other_rel_sin = sub(mul(head_cos, uy), mul(head_sin, ux));
            other_rel_cos = add(mul(head_cos, ux), mul(head_sin, uy));
        }
    }
    in[IN_OTHER_NEARBY] = other_nearby ? FIXED_ONE : 0;
    in[IN_OTHER_BEARING_SIN] = other_rel_sin;
    in[IN_OTHER_BEARING_COS] = other_rel_cos;

    fixed energy_norm = div(o.energy, REPRO_THRESHOLD);
    in[IN_ENERGY_NORM] = clamp_fixed(energy_norm, 0, FIXED_ONE);
    in[IN_RECENT_FOOD] = recent_timer_value(o.recent_food_timer);
    in[IN_RECENT_FAIL] = recent_timer_value(o.recent_fail_timer);
    for (int a = 0; a < ACTION_COUNT; ++a) {
        in[IN_ACTION_MOVE_RESULT + a] = from_int(static_cast<int32_t>(o.last_action_result[a]));
        uint8_t rc = o.last_action_reason[a];
        if (rc > ACTION_REASON_MAX) rc = ACTION_REASON_MAX;
        in[IN_ACTION_MOVE_REASON + a] = ACTION_REASON_NORM[rc];
    }
    for (int m = 0; m < MEMORY_CHANNELS; ++m) {
        in[IN_MEMORY_BASE + m] = clamp_fixed(o.memory[m], -FIXED_ONE, FIXED_ONE);
    }
}

bool organism_act(Organism& o, World& w, const fixed out[OUT],
                  const Organism* all_orgs, int n_orgs) noexcept {
    if (!o.alive) return false;
    fixed old_x = o.x;
    fixed old_y = o.y;

    fixed turn = clamp_fixed(mul(out[0], TURN_SCALE),
                             -MAX_TURN_PER_TICK, MAX_TURN_PER_TICK);
    o.heading = static_cast<fixed>((static_cast<uint32_t>(o.heading) + static_cast<uint32_t>(turn)) & 0xFFFFu);

    fixed speed = clamp_fixed(add(out[1], SPEED_BIAS), 0, FIXED_ONE);

    fixed dir_x = cos_fixed(o.heading);
    fixed dir_y = sin_fixed(o.heading);
    fixed vx = mul(speed, dir_x);
    fixed vy = mul(speed, dir_y);

    int dx8 = 0, dy8 = 0;
    snap_heading8(dir_x, dir_y, dx8, dy8);

    bool eat = out[2] > EAT_THRESHOLD;
    bool dig = out[3] > (FIXED_ONE / 2);
    bool build = out[4] > (FIXED_ONE / 2);

    int cx = to_int(o.x);
    int cy = to_int(o.y);
    int tx = cx + dx8;
    int ty = cy + dy8;
    bool in_bounds = (tx >= 0 && tx < GRID_W && ty >= 0 && ty < GRID_H);
    bool target_wall = in_bounds && w.walls[ty * GRID_W + tx] != 0;
    bool target_food = in_bounds && w.food[ty * GRID_W + tx] > 0;
    bool target_org = false;
    if (in_bounds && all_orgs != nullptr) {
        for (int k = 0; k < n_orgs; ++k) {
            if (&all_orgs[k] == &o) continue;
            if (all_orgs[k].alive &&
                to_int(all_orgs[k].x) == tx && to_int(all_orgs[k].y) == ty) {
                target_org = true;
                break;
            }
        }
    }
    bool target_empty = in_bounds && !target_wall && !target_food && !target_org;

    bool ate_this_tick = false;
    bool eat_consumed = false;
    bool did_dig = false;
    bool did_build = false;
    bool blocked = false;
    bool moved_this_tick = false;

    if (target_wall && dig && o.material < from_int(MAX_MATERIAL)) {
        int widx = ty * GRID_W + tx;
        w.walls[widx] = 0;
        if (w.wall_count > 0) w.wall_count--;
        if (w.buried[widx]) {
            w.buried[widx] = 0;
            o.food_eaten++;
            o.energy = add(o.energy, ENERGY_PER_FOOD);
            ate_this_tick = true;
        }
        o.material = add(o.material, FIXED_ONE);
        o.energy = sub(o.energy, DIG_COST);
        did_dig = true;
    } else if (target_empty && build && o.material > 0 && w.wall_count < max_walls()) {
        int widx = ty * GRID_W + tx;
        w.walls[widx] = 1;
        w.wall_count++;
        o.material = sub(o.material, FIXED_ONE);
        o.energy = sub(o.energy, BUILD_COST);
        did_build = true;
    } else if (speed > 0 && !target_org) {
        fixed new_x = add(o.x, mul(vx, SPEED));
        fixed new_y = add(o.y, mul(vy, SPEED));
        fixed max_x = sub(from_int(GRID_W), 1);
        fixed max_y = sub(from_int(GRID_H), 1);
        if (new_x < 0) new_x = 0;
        if (new_x > max_x) new_x = max_x;
        if (new_y < 0) new_y = 0;
        if (new_y > max_y) new_y = max_y;

        int cx2 = to_int(new_x);
        int cy2 = to_int(new_y);
        bool cx_crossed = (cx2 != cx);
        bool cy_crossed = (cy2 != cy);

        if (cx_crossed && cy_crossed) {
            if (w.walls[cy2 * GRID_W + cx2] ||
                w.walls[cy * GRID_W + cx2] ||
                w.walls[cy2 * GRID_W + cx]) {
                blocked = true;
            }
        } else if (cx_crossed || cy_crossed) {
            if (w.walls[cy2 * GRID_W + cx2]) {
                blocked = true;
            }
        }

        if (blocked) {
            bool moved = false;
            if (cx_crossed && !w.walls[cy * GRID_W + cx2]) {
                o.x = new_x;
                moved = true;
            }
            if (!moved && cy_crossed && !w.walls[cy2 * GRID_W + cx]) {
                o.y = new_y;
                moved = true;
            }
            moved_this_tick = moved;
        } else {
            o.x = new_x;
            o.y = new_y;
            moved_this_tick = true;
        }
    }
    o.stuck = (blocked && !moved_this_tick) ? 1 : 0;

    if (eat) {
        int ex = to_int(o.x);
        int ey = to_int(o.y);
        int idx = ey * GRID_W + ex;
        if (w.food[idx] > 0) {
            w.food[idx]--;
            if (w.food_units > 0) w.food_units--;
            w.food_units_consumed++;
            o.energy = add(o.energy, ENERGY_PER_FOOD);
            o.food_eaten++;
            ate_this_tick = true;
            eat_consumed = true;
            if (w.food[idx] == 0) {
                w.food_count--;
                world_food_cell_depleted(w, ex, ey);
            }
        }
    }

    // Task 11.1: explicit last-action feedback (actual effects, not just output).
    bool moved_actual = (o.x != old_x) || (o.y != old_y);
    int8_t res[ACTION_COUNT] = {0, 0, 0, 0};
    uint8_t rsn[ACTION_COUNT] = {0, 0, 0, 0};

    bool move_att = (speed > 0) && !did_dig && !did_build;
    if (move_att) {
        if (moved_actual) {
            res[ACTION_MOVE] = 1;
        } else {
            res[ACTION_MOVE] = -1;
            if (target_org) rsn[ACTION_MOVE] = MOVE_FAIL_ORGANISM;
            else if (!in_bounds) rsn[ACTION_MOVE] = MOVE_FAIL_BOUNDS;
            else if (blocked) rsn[ACTION_MOVE] = MOVE_FAIL_WALL;
            else rsn[ACTION_MOVE] = MOVE_FAIL_OTHER;
        }
    }
    if (eat) {
        if (eat_consumed) {
            res[ACTION_EAT] = 1;
        } else {
            res[ACTION_EAT] = -1;
            rsn[ACTION_EAT] = EAT_FAIL_NO_FOOD;
        }
    } else {
        rsn[ACTION_EAT] = EAT_FAIL_NONE;
    }
    if (dig) {
        if (did_dig) {
            res[ACTION_DIG] = 1;
        } else {
            res[ACTION_DIG] = -1;
            if (!in_bounds) rsn[ACTION_DIG] = DIG_FAIL_BOUNDS;
            else if (!target_wall) rsn[ACTION_DIG] = DIG_FAIL_NO_WALL;
            else if (o.material >= from_int(MAX_MATERIAL)) rsn[ACTION_DIG] = DIG_FAIL_MATERIAL_FULL;
            else rsn[ACTION_DIG] = DIG_FAIL_OTHER;
        }
    }
    if (build) {
        if (did_build) {
            res[ACTION_BUILD] = 1;
        } else {
            res[ACTION_BUILD] = -1;
            if (!in_bounds) rsn[ACTION_BUILD] = BUILD_FAIL_BOUNDS;
            else if (target_wall) rsn[ACTION_BUILD] = BUILD_FAIL_TARGET_WALL;
            else if (target_food) rsn[ACTION_BUILD] = BUILD_FAIL_TARGET_FOOD;
            else if (target_org) rsn[ACTION_BUILD] = BUILD_FAIL_TARGET_ORGANISM;
            else if (o.material <= 0) rsn[ACTION_BUILD] = BUILD_FAIL_NO_MATERIAL;
            else if (w.wall_count >= max_walls()) rsn[ACTION_BUILD] = BUILD_FAIL_WALL_LIMIT;
        }
    }
    bool any_fail = false;
    for (int a = 0; a < ACTION_COUNT; ++a) {
        o.last_action_result[a] = res[a];
        o.last_action_reason[a] = rsn[a];
        if (res[a] < 0) any_fail = true;
    }
    if (o.recent_food_timer > 0) o.recent_food_timer--;
    if (o.recent_fail_timer > 0) o.recent_fail_timer--;
    if (ate_this_tick) o.recent_food_timer = RECENT_EVENT_WINDOW;
    if (any_fail) o.recent_fail_timer = RECENT_EVENT_WINDOW;

    // Task 11.2: memory write outputs (out[5..12]) are stored after actions,
    // available to the network on the next tick; no direct action influence.
    for (int m = 0; m < MEMORY_CHANNELS; ++m) {
        fixed scaled = div(out[OUT_MEMORY_BASE + m], from_int(MEMORY_WRITE_DIVISOR));
        o.memory[m] = clamp_fixed(scaled, -FIXED_ONE, FIXED_ONE);
    }

    o.energy = sub(o.energy, ENERGY_PER_TICK);
    if (speed > 0 && !did_dig && !did_build) {
        o.energy = sub(o.energy, mul(ENERGY_PER_MOVE, speed));
    }

    if (o.energy <= 0) {
        o.alive = false;
        o.death_tick = w.tick;
        o.death_food_eaten = o.food_eaten;
    }
    return ate_this_tick;
}

fixed step_reward(Organism& o, bool ate) noexcept {
    fixed raw = PLASTIC_REWARD_TICK;
    if (ate) raw = add(raw, PLASTIC_REWARD_FOOD);

    int cx = to_int(o.x);
    int cy = to_int(o.y);
    bool visited = false;
    for (uint8_t i = 0; i < o.history_count; ++i) {
        if (o.history_x[i] == cx && o.history_y[i] == cy) {
            visited = true;
            break;
        }
    }
    if (!visited) {
        raw = add(raw, REWARD_NEW_CELL);
        uint8_t slot = o.history_head;
        o.history_x[slot] = static_cast<int16_t>(cx);
        o.history_y[slot] = static_cast<int16_t>(cy);
        o.history_head = static_cast<uint8_t>((o.history_head + 1) % VISITED_HISTORY);
        if (o.history_count < VISITED_HISTORY) o.history_count++;
        o.ticks_since_new_cell = 0;
        if (o.exploration_events < 65535) o.exploration_events++;
    } else {
        if (o.ticks_since_new_cell < 255) o.ticks_since_new_cell++;
    }
    return raw;
}

bool organism_try_reproduce(Organism& parent, World& w, Rng& rng,
                            const Genome& parent_genome,
                            Organism orgs[POP_MAX],
                            Genome genomes[POP_MAX]) noexcept {
    if (!parent.alive || parent.energy < REPRO_THRESHOLD) return false;
    if (w.pop_count >= POP_MAX) return false;
    int slot = world_find_free_slot(orgs, POP_MAX);
    if (slot < 0) return false;

    static const int OFF[8][2] = {
        {-1, -1}, {0, -1}, {1, -1}, {-1, 0},
        {1, 0}, {-1, 1}, {0, 1}, {1, 1}
    };
    int start = rng.next_int(8);
    int pcx = to_int(parent.x);
    int pcy = to_int(parent.y);
    int nx = -1, ny = -1;
    for (int k = 0; k < 8; ++k) {
        int oi = (start + k) % 8;
        int cx = pcx + OFF[oi][0];
        int cy = pcy + OFF[oi][1];
        if (cx < 0 || cx >= GRID_W || cy < 0 || cy >= GRID_H) continue;
        if (w.walls[cy * GRID_W + cx]) continue;
        bool occupied = false;
        for (int i = 0; i < POP_MAX; ++i) {
            if (i == slot || !orgs[i].alive) continue;
            if (to_int(orgs[i].x) == cx && to_int(orgs[i].y) == cy) {
                occupied = true;
                break;
            }
        }
        if (!occupied) { nx = cx; ny = cy; break; }
    }
    if (nx < 0) return false;

    fixed child_heading = rng.next_fixed();
    Genome child_genome = parent_genome;
    mutate_genome(child_genome, rng);

    if (orgs[slot].id != 0) {
        // reuse of a dead, not-yet-reaped slot: account for that death first
        w.pop_count--;
    }
    Organism child{};
    child.x = add(from_int(nx), FIXED_ONE / 2);
    child.y = add(from_int(ny), FIXED_ONE / 2);
    child.energy = REPRO_CHILD_ENERGY;
    child.age = 0;
    child.food_eaten = 0;
    child.ticks_since_new_cell = 0;
    child.exploration_events = 0;
    child.alive = true;
    child.id = world_alloc_organism_id(w);
    child.death_tick = 0;
    child.reward_ema = 0;
    child.material = 0;
    child.hue = parent.hue;
    child.heading = child_heading;
    for (int i = 0; i < HID * OUT; ++i) {
        child.elig[i] = 0;
        child.w2_plastic[i] = child_genome.w2[i];
    }
    child.history_head = 0;
    child.history_count = 0;
    for (int i = 0; i < VISITED_HISTORY; ++i) {
        child.history_x[i] = 0;
        child.history_y[i] = 0;
    }
    child.food_mem_x = 0;
    child.food_mem_y = 0;
    child.food_mem_valid = 0;
    for (int m = 0; m < MEMORY_CHANNELS; ++m) child.memory[m] = 0;
    genomes[slot] = child_genome;
    orgs[slot] = child;

    parent.energy = sub(parent.energy, REPRO_COST);
    w.pop_count++;
    return true;
}

static bool seed_one_founder(World& w, Organism* orgs, Genome* genomes, Rng& rng, int pop_max, fixed hue) noexcept {
    int slot = world_find_free_slot(orgs, pop_max);
    if (slot < 0) return false;

    int cx = -1, cy = -1;
    for (int attempt = 0; attempt < 500; ++attempt) {
        int tx = rng.next_int(GRID_W);
        int ty = rng.next_int(GRID_H);
        int idx = ty * GRID_W + tx;
        if (w.walls[idx] || w.food[idx] > 0) continue;
        bool occupied = false;
        for (int i = 0; i < pop_max; ++i) {
            if (i == slot || !orgs[i].alive) continue;
            if (to_int(orgs[i].x) == tx && to_int(orgs[i].y) == ty) {
                occupied = true;
                break;
            }
        }
        if (!occupied) { cx = tx; cy = ty; break; }
    }
    if (cx < 0) return false;

    if (orgs[slot].id != 0) w.pop_count--;
    Organism child{};
    child.x = add(from_int(cx), FIXED_ONE / 2);
    child.y = add(from_int(cy), FIXED_ONE / 2);
    child.energy = ENERGY_START;
    child.food_eaten = 0;
    child.ticks_since_new_cell = 0;
    child.exploration_events = 0;
    child.alive = true;
    child.id = world_alloc_organism_id(w);
    child.age = 0;
    child.death_tick = 0;
    child.hue = hue;
    child.material = 0;
    child.heading = rng.next_fixed();
    child.food_mem_x = 0;
    child.food_mem_y = 0;
    child.food_mem_valid = 0;
    for (int m = 0; m < MEMORY_CHANNELS; ++m) child.memory[m] = 0;
    randomize_genome(genomes[slot], rng);
    for (int k = 0; k < INIT_MUTATIONS; ++k) {
        mutate_genome(genomes[slot], rng);
    }
    init_plasticity(child, genomes[slot]);
    orgs[slot] = child;
    w.pop_count++;
    return true;
}

void world_seed_minimum(World& w, Organism* orgs, Genome* genomes, Rng& rng, int pop_max) noexcept {
    while (w.pop_count < POP_MIN) {
        int hi = static_cast<int>(w.next_id % POP_INITIAL);
        fixed hue = div(from_int(hi), from_int(POP_INITIAL));
        if (!seed_one_founder(w, orgs, genomes, rng, pop_max, hue)) break;
    }
}

void world_seed_population(World& w, Organism* orgs, Genome* genomes, Rng& rng, int pop_max, int target) noexcept {
    int i = 0;
    while (w.pop_count < target) {
        fixed hue = div(from_int(i), from_int(POP_INITIAL));
        if (!seed_one_founder(w, orgs, genomes, rng, pop_max, hue)) break;
        i++;
    }
}

void organism_drop_material(Organism& o, World& w,
                            const Organism* all_orgs, int n_orgs) noexcept {
    int blocks = to_int(o.material);
    if (blocks <= 0) return;
    static const int dxs[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
    static const int dys[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    int cx = to_int(o.x);
    int cy = to_int(o.y);

    for (int b = 0; b < blocks; ++b) {
        bool placed = false;
        {
            int idx = cy * GRID_W + cx;
            if (!w.walls[idx] && w.food[idx] == 0) {
                bool occupied = false;
                if (all_orgs != nullptr) {
                    for (int k = 0; k < n_orgs; ++k) {
                        if (&all_orgs[k] == &o) continue;
                        if (all_orgs[k].alive && to_int(all_orgs[k].x) == cx && to_int(all_orgs[k].y) == cy) {
                            occupied = true;
                            break;
                        }
                    }
                }
                if (!occupied && w.wall_count < max_walls()) {
                    w.walls[idx] = 1;
                    w.buried[idx] = 0;
                    w.wall_count++;
                    placed = true;
                }
            }
        }
        if (!placed) {
            int start = w.rng.next_int(8);
            for (int k = 0; k < 8; ++k) {
                int dir = (start + k) % 8;
                int nx = cx + dxs[dir];
                int ny = cy + dys[dir];
                if (nx < 0 || nx >= GRID_W || ny < 0 || ny >= GRID_H) continue;
                int idx = ny * GRID_W + nx;
                if (w.walls[idx] || w.food[idx] > 0) continue;
                bool occupied = false;
                if (all_orgs != nullptr) {
                    for (int m = 0; m < n_orgs; ++m) {
                        if (&all_orgs[m] == &o) continue;
                        if (all_orgs[m].alive && to_int(all_orgs[m].x) == nx && to_int(all_orgs[m].y) == ny) {
                            occupied = true;
                            break;
                        }
                    }
                }
                if (!occupied && w.wall_count < max_walls()) {
                    w.walls[idx] = 1;
                    w.buried[idx] = 0;
                    w.wall_count++;
                    placed = true;
                    break;
                }
            }
        }
    }
    o.material = 0;
}
