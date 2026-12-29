#include "organism.h"
#include "genome.h"
#include "plasticity.h"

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
    o.last_food_dx = 0;
    o.last_food_dy = 0;
    o.death_tick = 0;
    o.id = w.next_id++;
    o.age = 0;
    for (int i = 0; i < OUT; ++i) o.prev_out[i] = 0;
    o.material = 0;
    o.stuck = 0;
    o.ticks_since_new_cell = 0;
    o.exploration_events = 0;
}

void organism_sense(Organism& o, const World& w, fixed in[IN]) noexcept {
    in[0] = sub(mul(div(o.x, from_int(GRID_W)), from_int(2)), FIXED_ONE);
    in[1] = sub(mul(div(o.y, from_int(GRID_H)), from_int(2)), FIXED_ONE);
    in[2] = div(o.energy, ENERGY_START);

    bool found = false;
    fixed best_dxf = 0;
    fixed best_dyf = 0;
    int best_d2 = 0x7FFFFFFF;
    fixed best_dist2 = FIXED_MAX;
    const fixed half = FIXED_ONE / 2;
    int ocx = to_int(o.x);
    int ocy = to_int(o.y);
    int cx_margin = ocx > GRID_W - 1 - ocx ? ocx : GRID_W - 1 - ocx;
    int cy_margin = ocy > GRID_H - 1 - ocy ? ocy : GRID_H - 1 - ocy;
    int max_r = cx_margin > cy_margin ? cx_margin : cy_margin;
    for (int r = 0; r <= max_r; ++r) {
        if (found) {
            fixed min_off = sub(from_int(r), half);
            fixed lb = mul(min_off, min_off);
            if (lb > best_dist2) break;
        }
        for (int dx = -r; dx <= r; ++dx) {
            for (int pass = 0; pass < 2; ++pass) {
                int dy = pass == 0 ? -r : r;
                if (r == 0 && pass == 1) break;
                int fx = ocx + dx;
                int fy = ocy + dy;
                if (fx < 0 || fx >= GRID_W || fy < 0 || fy >= GRID_H) continue;
                if (!w.food[fy * GRID_W + fx]) continue;
                fixed dxf = sub(add(from_int(fx), half), o.x);
                fixed dyf = sub(add(from_int(fy), half), o.y);
                fixed dist2 = add(mul(dxf, dxf), mul(dyf, dyf));
                if (!found || dist2 < best_dist2) {
                    best_dist2 = dist2;
                    best_d2 = to_int(dxf) * to_int(dxf) + to_int(dyf) * to_int(dyf);
                    best_dxf = dxf;
                    best_dyf = dyf;
                    found = true;
                }
            }
        }
        if (r > 0) {
            for (int dy = -r + 1; dy <= r - 1; ++dy) {
                for (int side = 0; side < 2; ++side) {
                    int dx = side == 0 ? -r : r;
                    int fx = ocx + dx;
                    int fy = ocy + dy;
                    if (fx < 0 || fx >= GRID_W || fy < 0 || fy >= GRID_H) continue;
                    if (!w.food[fy * GRID_W + fx]) continue;
                    fixed dxf = sub(add(from_int(fx), half), o.x);
                    fixed dyf = sub(add(from_int(fy), half), o.y);
                    fixed dist2 = add(mul(dxf, dxf), mul(dyf, dyf));
                    if (!found || dist2 < best_dist2) {
                        best_dist2 = dist2;
                        best_d2 = to_int(dxf) * to_int(dxf) + to_int(dyf) * to_int(dyf);
                        best_dxf = dxf;
                        best_dyf = dyf;
                        found = true;
                    }
                }
            }
        }
    }

    if (found) {
        in[3] = div(best_dxf, from_int(GRID_W));
        in[4] = div(best_dyf, from_int(GRID_H));
        fixed dist = sqrt_fixed(from_int(best_d2));
        in[5] = div(FIXED_ONE, add(FIXED_ONE, dist));
        if (best_d2 <= 25) {
            o.last_food_dx = div(best_dxf, from_int(GRID_W));
            o.last_food_dy = div(best_dyf, from_int(GRID_H));
        }
    } else {
        in[3] = 0;
        in[4] = 0;
        in[5] = 0;
    }

    in[6] = div(from_int(o.age), from_int(MAX_AGE));
    in[7] = o.last_food_dx;
    in[8] = o.last_food_dy;

    // 5x5 window, row-major: top-left (dx=-2,dy=-2) at in[9], center at in[21],
    // bottom-right (dx=+2,dy=+2) at in[33]. Out-of-bounds is treated as wall.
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
            } else {
                in[idx] = CELL_EMPTY;
            }
        }
    }

    in[34] = o.prev_out[0];
    in[35] = o.prev_out[1];
    in[36] = o.prev_out[2];
    in[37] = o.prev_out[3];
    in[38] = o.prev_out[4];
    in[39] = div(o.material, from_int(MAX_MATERIAL));
    in[40] = sin_fixed(o.heading);
    in[41] = cos_fixed(o.heading);

    // Relative bearing sensors: in[42] = sin(theta_food - heading),
    // in[43] = cos(theta_food - heading). Zero when no food is visible.
    fixed rel_sin = 0;
    fixed rel_cos = 0;
    fixed food_dist2 = add(mul(best_dxf, best_dxf), mul(best_dyf, best_dyf));
    if (food_dist2 > 0) {
        fixed food_dist = sqrt_fixed(food_dist2);
        if (food_dist > 0) {
            fixed food_dx_unit = div(best_dxf, food_dist);
            fixed food_dy_unit = div(best_dyf, food_dist);
            fixed head_dx = cos_fixed(o.heading);
            fixed head_dy = sin_fixed(o.heading);
            rel_sin = sub(mul(head_dx, food_dy_unit), mul(head_dy, food_dx_unit));
            rel_cos = add(mul(head_dx, food_dx_unit), mul(head_dy, food_dy_unit));
        }
    }
    in[42] = rel_sin;
    in[43] = rel_cos;
    in[44] = o.stuck ? FIXED_ONE : 0;
    uint8_t stagn = o.ticks_since_new_cell > 64 ? 64 : o.ticks_since_new_cell;
    in[45] = div(from_int(stagn), from_int(64));
}

bool organism_act(Organism& o, World& w, const fixed out[OUT],
                  const Organism* all_orgs, int n_orgs) noexcept {
    if (!o.alive) return false;

    fixed turn = clamp_fixed(mul(out[0], TURN_SCALE),
                             -MAX_TURN_PER_TICK, MAX_TURN_PER_TICK);
    o.heading = static_cast<fixed>((static_cast<uint32_t>(o.heading) + static_cast<uint32_t>(turn)) & 0xFFFFu);

    fixed speed = clamp_fixed(add(out[1], SPEED_BIAS), 0, FIXED_ONE);

    fixed dir_x = cos_fixed(o.heading);
    fixed dir_y = sin_fixed(o.heading);
    fixed vx = mul(speed, dir_x);
    fixed vy = mul(speed, dir_y);

    int dx8 = 0, dy8 = 0;
    if (dir_x > DIR_SNAP_THRESH) dx8 = 1;
    else if (dir_x < -DIR_SNAP_THRESH) dx8 = -1;
    if (dir_y > DIR_SNAP_THRESH) dy8 = 1;
    else if (dir_y < -DIR_SNAP_THRESH) dy8 = -1;
    if (dx8 == 0 && dy8 == 0) {
        if (abs_fixed(dir_x) > abs_fixed(dir_y)) dx8 = (dir_x > 0) ? 1 : -1;
        else dy8 = (dir_y > 0) ? 1 : -1;
    }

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
    if (in_bounds && !target_wall && !target_food && all_orgs != nullptr) {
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
            o.energy = add(o.energy, ENERGY_PER_FOOD);
            o.food_eaten++;
            ate_this_tick = true;
            if (w.food[idx] == 0) {
                w.food_count--;
                world_spawn_food(w);
            }
        }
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
    child.id = w.next_id++;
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
    child.last_food_dx = 0;
    child.last_food_dy = 0;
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
    child.id = w.next_id++;
    child.age = 0;
    child.death_tick = 0;
    child.hue = hue;
    child.material = 0;
    child.heading = rng.next_fixed();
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
