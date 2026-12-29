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

bool world_find_free_cell(World& w, int& out_x, int& out_y) noexcept {
    for (int attempt = 0; attempt < 200; ++attempt) {
        int x = w.rng.next_int(GRID_W);
        int y = w.rng.next_int(GRID_H);
        int idx = y * GRID_W + x;
        if (!w.walls[idx] && w.food[idx] == 0) {
            out_x = x;
            out_y = y;
            return true;
        }
    }
    return false;
}

void world_spawn_food(World& w) noexcept {
    if (w.food_count >= FOOD_MAX) return;
    int x = 0, y = 0;
    if (!world_find_free_cell(w, x, y)) return;
    int idx = y * GRID_W + x;
    w.food[idx] = static_cast<uint8_t>(1 + w.rng.next_int(RESOURCE_MAX));
    w.food_count++;
}

void world_reset(World& w, uint32_t seed) noexcept {
    for (int i = 0; i < GRID_W * GRID_H; ++i) {
        w.food[i] = 0;
        w.walls[i] = 0;
        w.buried[i] = 0;
    }
    w.food_count = 0;
    w.tick = 0;
    w.pop_count = 0;
    w.next_id = 1;
    w.rng.seed(seed);
    generate_walls(w);
    w.wall_count = world_count_walls(w);
    generate_buried_food(w);

    int guard = 0;
    while (w.food_count < FOOD_START && guard < FOOD_START * 20) {
        guard++;
        world_spawn_food(w);
    }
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
