#include "world.h"
#include "organism.h"

#include <cstring>

static void generate_walls(World& w) noexcept {
    const int cells = GRID_W * GRID_H;
    for (int i = 0; i < cells; ++i) {
        w.walls[i] = (w.rng.next_int(100) < CA_FILL_PERCENT) ? 1 : 0;
    }
    for (int y = 0; y < GRID_H; ++y) {
        for (int x = 0; x < GRID_W; ++x) {
            if (x < CA_BORDER || x >= GRID_W - CA_BORDER ||
                y < CA_BORDER || y >= GRID_H - CA_BORDER) {
                w.walls[y * GRID_W + x] = 1;
            }
        }
    }

    static uint8_t next_walls[GRID_W * GRID_H];
    for (int it = 0; it < CA_ITERATIONS; ++it) {
        for (int y = 0; y < GRID_H; ++y) {
            for (int x = 0; x < GRID_W; ++x) {
                int idx = y * GRID_W + x;
                int wall_neighbors = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dx == 0 && dy == 0) continue;
                        int nx = x + dx, ny = y + dy;
                        if (nx < 0 || nx >= GRID_W || ny < 0 || ny >= GRID_H) {
                            wall_neighbors++;
                        } else {
                            wall_neighbors += w.walls[ny * GRID_W + nx];
                        }
                    }
                }
                if (wall_neighbors >= 5) next_walls[idx] = 1;
                else if (wall_neighbors <= 3) next_walls[idx] = 0;
                else next_walls[idx] = w.walls[idx];
            }
        }
        std::memcpy(w.walls, next_walls, static_cast<size_t>(GRID_W * GRID_H));
        for (int y = 0; y < GRID_H; ++y) {
            for (int x = 0; x < GRID_W; ++x) {
                if (x < CA_BORDER || x >= GRID_W - CA_BORDER ||
                    y < CA_BORDER || y >= GRID_H - CA_BORDER) {
                    w.walls[y * GRID_W + x] = 1;
                }
            }
        }
    }

    // Remove small isolated empty regions (< CA_MIN_REGION) via BFS.
    static uint8_t visited[GRID_W * GRID_H];
    static int queue[GRID_W * GRID_H];
    std::memset(visited, 0, sizeof(visited));
    for (int i = 0; i < cells; ++i) {
        if (visited[i] || w.walls[i]) continue;
        int head = 0, tail = 0;
        queue[tail++] = i;
        visited[i] = 1;
        while (head < tail) {
            int cur = queue[head++];
            int cx = cur % GRID_W;
            int cy = cur / GRID_W;
            static const int dxs[4] = {-1, 1, 0, 0};
            static const int dys[4] = {0, 0, -1, 1};
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dxs[k];
                int ny = cy + dys[k];
                if (nx < 0 || nx >= GRID_W || ny < 0 || ny >= GRID_H) continue;
                int ni = ny * GRID_W + nx;
                if (visited[ni] || w.walls[ni]) continue;
                visited[ni] = 1;
                queue[tail++] = ni;
            }
        }
        if (tail < CA_MIN_REGION) {
            for (int k = 0; k < tail; ++k) w.walls[queue[k]] = 1;
        }
    }

    // Fallback: ensure there is a large open region.
    int open_cells = 0;
    for (int i = 0; i < cells; ++i) if (!w.walls[i]) open_cells++;
    if (open_cells < 100) {
        std::memset(w.walls, 1, static_cast<size_t>(cells));
        int x0 = GRID_W / 2 - 16;
        int y0 = GRID_H / 2 - 16;
        for (int y = y0; y < y0 + 32; ++y) {
            for (int x = x0; x < x0 + 32; ++x) {
                w.walls[y * GRID_W + x] = 0;
            }
        }
    }
}

int world_count_walls(const World& w) noexcept {
    int count = 0;
    for (int i = 0; i < GRID_W * GRID_H; ++i) count += w.walls[i];
    return count;
}

static void generate_buried_food(World& w) noexcept {
    for (int i = 0; i < GRID_W * GRID_H; ++i) {
        if (w.walls[i] && w.rng.next_int(100) < BURIED_FOOD_PERCENT) {
            w.buried[i] = 1;
        }
    }
}

static bool plant_is_active_state(const Plant& p) noexcept {
    return p.max_radius != 0 && p.state != PLANT_DEPLETED;
}

static void plant_randomize_traits(World& w, Plant& p) noexcept {
    bool big = w.rng.next_int(100) < 70;
    p.max_radius = static_cast<uint8_t>(big ? 6 : 5);
    if (big) {
        p.max_cells = static_cast<uint8_t>(52 + w.rng.next_int(13));   // 52..64
    } else {
        p.max_cells = static_cast<uint8_t>(38 + w.rng.next_int(11));   // 38..48
    }
    p.grow_interval = static_cast<uint8_t>(
        PLANT_GROW_INTERVAL_MIN + w.rng.next_int(PLANT_GROW_INTERVAL_MAX - PLANT_GROW_INTERVAL_MIN + 1));
}

static bool plant_region_allowed(const World& w, int x, int y, int radius,
                                 int skip_index, int old_x, int old_y) noexcept {
    if (x < radius || x >= GRID_W - radius || y < radius || y >= GRID_H - radius) return false;
    if (w.walls[y * GRID_W + x]) return false;
    if (old_x >= 0) {
        int dx = x - old_x, dy = y - old_y;
        if (dx * dx + dy * dy < PLANT_RESEED_MIN_DISTANCE * PLANT_RESEED_MIN_DISTANCE) return false;
    }
    for (int j = 0; j < MAX_PLANTS; ++j) {
        if (j == skip_index) continue;
        const Plant& o = w.plants[j];
        if (!plant_is_active_state(o)) continue;
        int dx = x - static_cast<int>(o.center_x);
        int dy = y - static_cast<int>(o.center_y);
        int sumr = radius + static_cast<int>(o.max_radius);
        if (dx * dx + dy * dy <= sumr * sumr) return false;
    }
    return true;
}

static bool plant_add_food_cell(World& w, Plant& p, int x, int y) noexcept {
    if (x < 0 || x >= GRID_W || y < 0 || y >= GRID_H) return false;
    int idx = y * GRID_W + x;
    if (w.walls[idx] || w.food[idx] != 0) return false;
    if (w.food_count >= FOOD_MAX) return false;
    int res = 1 + w.rng.next_int(RESOURCE_MAX);
    w.food[idx] = static_cast<uint8_t>(res);
    w.food_count++;
    w.food_units += res;
    w.food_cells_grown++;
    p.cells_created++;
    p.cells_left++;
    int dx = x - static_cast<int>(p.center_x);
    int dy = y - static_cast<int>(p.center_y);
    int d2 = dx * dx + dy * dy;
    int rad = 0;
    while ((rad + 1) * (rad + 1) <= d2) ++rad;
    if (rad * rad < d2) ++rad;
    if (d2 == 0 && rad == 0) rad = 1;
    if (rad > static_cast<int>(p.radius)) p.radius = static_cast<uint8_t>(rad);
    return true;
}

static bool plant_grow_one_cell(World& w, Plant& p) noexcept {
    if (p.cells_created >= p.max_cells) return false;
    if (w.food_count >= FOOD_MAX) return false;
    int R = static_cast<int>(p.max_radius);
    int cx0 = static_cast<int>(p.center_x);
    int cy0 = static_cast<int>(p.center_y);
    int chosen_x = -1, chosen_y = -1, candidate_count = 0;
    for (int y = cy0 - R; y <= cy0 + R; ++y) {
        for (int x = cx0 - R; x <= cx0 + R; ++x) {
            int dx = x - cx0, dy = y - cy0;
            if (dx * dx + dy * dy > R * R) continue;
            if (x < 0 || x >= GRID_W || y < 0 || y >= GRID_H) continue;
            int idx = y * GRID_W + x;
            if (w.walls[idx] || w.food[idx] != 0) continue;
            bool adjacent = false;
            for (int ddy = -1; ddy <= 1 && !adjacent; ++ddy) {
                for (int ddx = -1; ddx <= 1; ++ddx) {
                    if (ddx == 0 && ddy == 0) continue;
                    int nx = x + ddx, ny = y + ddy;
                    if (nx < 0 || nx >= GRID_W || ny < 0 || ny >= GRID_H) continue;
                    int ndx = nx - cx0, ndy = ny - cy0;
                    if (ndx * ndx + ndy * ndy > R * R) continue;
                    if (w.food[ny * GRID_W + nx] > 0) { adjacent = true; break; }
                }
            }
            if (!adjacent) continue;
            candidate_count++;
            if (w.rng.next_int(candidate_count) == 0) {
                chosen_x = x;
                chosen_y = y;
            }
        }
    }
    if (chosen_x < 0) return false;
    return plant_add_food_cell(w, p, chosen_x, chosen_y);
}

static bool plant_try_reseed(World& w, int i) noexcept {
    Plant& p = w.plants[i];
    int old_x = static_cast<int>(p.center_x);
    int old_y = static_cast<int>(p.center_y);
    Plant traits = p;
    plant_randomize_traits(w, traits);
    int r = static_cast<int>(traits.max_radius);
    for (int attempt = 0; attempt < PLANT_PLACE_ATTEMPTS; ++attempt) {
        int x = w.rng.next_int(GRID_W);
        int y = w.rng.next_int(GRID_H);
        if (!plant_region_allowed(w, x, y, r, i, old_x, old_y)) continue;
        p.center_x = static_cast<int16_t>(x);
        p.center_y = static_cast<int16_t>(y);
        p.age = 0;
        p.growth_timer = 0;
        p.state = PLANT_SEED;
        p.radius = 0;
        p.max_radius = traits.max_radius;
        p.max_cells = traits.max_cells;
        p.cells_created = 0;
        p.cells_left = 0;
        p.grow_interval = traits.grow_interval;
        p.state_timer = static_cast<uint16_t>(
            PLANT_GERMINATION_MIN + w.rng.next_int(PLANT_GERMINATION_MAX - PLANT_GERMINATION_MIN + 1));
        return true;
    }
    return false;
}

static void world_init_plants(World& w) noexcept {
    for (int i = 0; i < MAX_PLANTS; ++i) {
        w.plants[i] = Plant{};
        w.plants[i].state = PLANT_DEPLETED;
        w.plants[i].max_radius = 0;
    }
    const int SECT_X = 8;
    const int SECT_Y = 5;
    for (int i = 0; i < MAX_PLANTS; ++i) {
        Plant& p = w.plants[i];
        plant_randomize_traits(w, p);
        int sx = i % SECT_X;
        int sy = i / SECT_X;
        if (sy >= SECT_Y) sy = SECT_Y - 1;
        int x0 = (sx * GRID_W) / SECT_X;
        int x1 = ((sx + 1) * GRID_W) / SECT_X;
        int y0 = (sy * GRID_H) / SECT_Y;
        int y1 = ((sy + 1) * GRID_H) / SECT_Y;
        int px = -1, py = -1;
        int r = static_cast<int>(p.max_radius);
        for (int attempt = 0; attempt < PLANT_PLACE_ATTEMPTS; ++attempt) {
            int x = x0 + w.rng.next_int(x1 - x0);
            int y = y0 + w.rng.next_int(y1 - y0);
            if (!plant_region_allowed(w, x, y, r, i, -1, -1)) continue;
            px = x; py = y;
            break;
        }
        if (px < 0) {
            for (int attempt = 0; attempt < PLANT_PLACE_ATTEMPTS * 2; ++attempt) {
                int x = w.rng.next_int(GRID_W);
                int y = w.rng.next_int(GRID_H);
                if (!plant_region_allowed(w, x, y, r, i, -1, -1)) continue;
                px = x; py = y;
                break;
            }
        }
        if (px < 0) {
            p.state = PLANT_DEPLETED;
            p.max_radius = 0;
            p.state_timer = 20 + w.rng.next_int(41);
            continue;
        }
        p.center_x = static_cast<int16_t>(px);
        p.center_y = static_cast<int16_t>(py);
        p.age = 0;
        p.state = PLANT_GROWING;
        p.radius = 0;
        p.cells_created = 0;
        p.cells_left = 0;
        p.growth_timer = static_cast<uint16_t>(1 + w.rng.next_int(p.grow_interval));
        p.state_timer = 0;
        if (!plant_add_food_cell(w, p, px, py)) {
            p.state = PLANT_DEPLETED;
            p.max_radius = 0;
            continue;
        }
        int target = (FOOD_START / MAX_PLANTS) + w.rng.next_int(13) - 6; // around 44..56
        if (target < 1) target = 1;
        if (target > static_cast<int>(p.max_cells)) target = p.max_cells;
        for (int k = 1; k < target; ++k) {
            if (!plant_grow_one_cell(w, p)) break;
        }
        if (p.cells_created >= p.max_cells) p.state = PLANT_MATURE;
    }
}

void world_update_plants(World& w) noexcept {
    for (int i = 0; i < MAX_PLANTS; ++i) {
        Plant& p = w.plants[i];
        if (p.max_radius == 0) continue;
        if (p.state == PLANT_DEPLETED) {
            if (p.state_timer > 0) {
                p.state_timer--;
                if (p.state_timer > 0) continue;
            }
            if (plant_try_reseed(w, i)) {
                w.plant_reseeds++;
            } else {
                p.state_timer = static_cast<uint16_t>(20 + w.rng.next_int(41));
            }
            continue;
        }
        if (p.state == PLANT_SEED) {
            if (p.state_timer > 0) {
                p.state_timer--;
                if (p.state_timer > 0) continue;
            }
            if (plant_add_food_cell(w, p, p.center_x, p.center_y)) {
                p.state = PLANT_GROWING;
                p.growth_timer = p.grow_interval;
            } else {
                p.state_timer = 4;
            }
            continue;
        }
        if (p.state == PLANT_GROWING) {
            p.age++;
            if (p.growth_timer > 0) p.growth_timer--;
            if (p.growth_timer == 0) {
                if (p.cells_created < p.max_cells) {
                    (void)plant_grow_one_cell(w, p);
                }
                if (p.cells_created >= p.max_cells) {
                    p.state = PLANT_MATURE;
                } else {
                    p.growth_timer = p.grow_interval;
                    if (p.growth_timer == 0) p.growth_timer = 1;
                }
            }
            continue;
        }
        if (p.state == PLANT_MATURE) {
            p.age++;
        }
    }
}

void world_food_cell_depleted(World& w, int x, int y) noexcept {
    for (int i = 0; i < MAX_PLANTS; ++i) {
        Plant& p = w.plants[i];
        if (p.state != PLANT_GROWING && p.state != PLANT_MATURE) continue;
        if (p.max_radius == 0) continue;
        int dx = x - static_cast<int>(p.center_x);
        int dy = y - static_cast<int>(p.center_y);
        if (dx * dx + dy * dy > static_cast<int>(p.max_radius) * static_cast<int>(p.max_radius)) continue;
        if (p.cells_left > 0) p.cells_left--;
        if (p.cells_left == 0) {
            p.state = PLANT_DEPLETED;
            p.growth_timer = 0;
            p.state_timer = static_cast<uint16_t>(
                PLANT_RESPAWN_MIN + w.rng.next_int(PLANT_RESPAWN_MAX - PLANT_RESPAWN_MIN + 1));
        }
        return;
    }
}

void world_reset(World& w, uint32_t seed) noexcept {
    for (int i = 0; i < GRID_W * GRID_H; ++i) {
        w.food[i] = 0;
        w.walls[i] = 0;
        w.buried[i] = 0;
    }
    w.food_count = 0;
    w.food_units = 0;
    w.tick = 0;
    w.pop_count = 0;
    w.next_id = 1;
    w.wall_count = 0;
    w.plant_reseeds = 0;
    w.food_cells_grown = 0;
    w.food_units_consumed = 0;
    w.rng.seed(seed);
    generate_walls(w);
    w.wall_count = world_count_walls(w);
    generate_buried_food(w);
    world_init_plants(w);
}

int world_find_free_slot(const Organism* orgs, int pop_max) noexcept {
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) return i;
    }
    return -1;
}

int world_count_pop(const Organism* orgs, int pop_max) noexcept {
    int n = 0;
    for (int i = 0; i < pop_max; ++i) {
        if (orgs[i].alive) ++n;
    }
    return n;
}

void world_reap_dead(World& w, Organism* orgs, int pop_max) noexcept {
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive && orgs[i].id != 0) {
            w.pop_count--;
            orgs[i].id = 0;
        }
    }
}
