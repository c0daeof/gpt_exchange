#include "test_runner.h"
#include "../src/world.h"
#include "../src/organism.h"

#include <cstring>

static int wall_area(const World& w) {
    int n = 0;
    for (int i = 0; i < GRID_W * GRID_H; ++i) if (w.walls[i]) n++;
    return n;
}

static int food_cells_actual(const World& w) {
    int n = 0;
    for (int i = 0; i < GRID_W * GRID_H; ++i) if (w.food[i] > 0) n++;
    return n;
}

static int food_units_actual(const World& w) {
    int n = 0;
    for (int i = 0; i < GRID_W * GRID_H; ++i) n += w.food[i];
    return n;
}

static int plant_owner(const World& w, int x, int y) {
    for (int i = 0; i < MAX_PLANTS; ++i) {
        const Plant& p = w.plants[i];
        if (p.max_radius == 0) continue;
        if (p.state != PLANT_GROWING && p.state != PLANT_MATURE) continue;
        int dx = x - p.center_x, dy = y - p.center_y;
        if (dx * dx + dy * dy <= static_cast<int>(p.max_radius) * static_cast<int>(p.max_radius)) return i;
    }
    return -1;
}

static bool plants_equal(const World& a, const World& b) {
    if (std::memcmp(a.food, b.food, sizeof(a.food)) != 0) return false;
    if (a.food_count != b.food_count || a.food_units != b.food_units) return false;
    for (int i = 0; i < MAX_PLANTS; ++i) {
        const Plant& p = a.plants[i];
        const Plant& q = b.plants[i];
        if (p.center_x != q.center_x || p.center_y != q.center_y) return false;
        if (p.age != q.age || p.growth_timer != q.growth_timer || p.state_timer != q.state_timer) return false;
        if (p.state != q.state || p.radius != q.radius || p.max_radius != q.max_radius) return false;
        if (p.max_cells != q.max_cells || p.cells_created != q.cells_created) return false;
        if (p.cells_left != q.cells_left || p.grow_interval != q.grow_interval) return false;
    }
    return true;
}

static bool plant_area_nonoverlap(const World& w) {
    for (int i = 0; i < MAX_PLANTS; ++i) {
        const Plant& a = w.plants[i];
        if (!(a.max_radius != 0 && a.state != PLANT_DEPLETED)) continue;
        for (int j = i + 1; j < MAX_PLANTS; ++j) {
            const Plant& b = w.plants[j];
            if (!(b.max_radius != 0 && b.state != PLANT_DEPLETED)) continue;
            int dx = a.center_x - b.center_x, dy = a.center_y - b.center_y;
            int sum = static_cast<int>(a.max_radius) + static_cast<int>(b.max_radius);
            if (dx * dx + dy * dy <= sum * sum) return false;
        }
    }
    return true;
}

static bool plant_cluster_connected(const World& w, int pi) {
    static int stamp[GRID_W * GRID_H];
    static int cur_stamp = 0;
    static int queue[GRID_W * GRID_H];
    const Plant& p = w.plants[pi];
    int R = static_cast<int>(p.max_radius);
    int cells[PLANT_MAX_CELLS * 2];
    int n = 0;
    for (int y = p.center_y - R; y <= p.center_y + R; ++y) {
        for (int x = p.center_x - R; x <= p.center_x + R; ++x) {
            if (x < 0 || x >= GRID_W || y < 0 || y >= GRID_H) continue;
            int idx = y * GRID_W + x;
            if (w.food[idx] == 0) continue;
            if (plant_owner(w, x, y) != pi) continue;
            if (n < PLANT_MAX_CELLS * 2) cells[n++] = idx;
        }
    }
    if (n == 0) return true;
    ++cur_stamp;
    int head = 0, tail = 0;
    queue[tail++] = cells[0];
    stamp[cells[0]] = cur_stamp;
    while (head < tail) {
        int cur = queue[head++];
        int cx = cur % GRID_W, cy = cur / GRID_W;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                int nx = cx + dx, ny = cy + dy;
                if (nx < 0 || nx >= GRID_W || ny < 0 || ny >= GRID_H) continue;
                int ni = ny * GRID_W + nx;
                if (stamp[ni] == cur_stamp || w.food[ni] == 0) continue;
                if (plant_owner(w, nx, ny) != pi) continue;
                stamp[ni] = cur_stamp;
                queue[tail++] = ni;
            }
        }
    }
    return tail == n;
}

static void open_world(World& w, uint32_t seed) {
    std::memset(&w, 0, sizeof(w));
    w.rng.seed(seed);
    w.next_id = 1;
}

static int count_plant_cells(const World& w, int pi) {
    const Plant& p = w.plants[pi];
    int R = static_cast<int>(p.max_radius);
    int n = 0;
    for (int y = p.center_y - R; y <= p.center_y + R; ++y) {
        for (int x = p.center_x - R; x <= p.center_x + R; ++x) {
            if (x < 0 || x >= GRID_W || y < 0 || y >= GRID_H) continue;
            if (w.food[y * GRID_W + x] > 0 && plant_owner(w, x, y) == pi) n++;
        }
    }
    return n;
}

int main() {
    init_trig_table();
    {
        World w;
        world_reset(w, 1);
        CHECK_EQ(GRID_W, 320);
        CHECK_EQ(GRID_H, 172);
        CHECK_EQ(max_walls(), 35776);
        CHECK_EQ(w.tick, 0);
        int walls = wall_area(w);
        CHECK_EQ(walls, w.wall_count);
        CHECK(walls > (GRID_W * GRID_H * 30) / 100);
        CHECK(walls < (GRID_W * GRID_H * 40) / 100);
        CHECK(walls < max_walls());
        CHECK_EQ(w.walls[0], 1);
        CHECK_EQ(w.walls[0 * GRID_W + (GRID_W - 1)], 1);
        CHECK_EQ(w.walls[(GRID_H - 1) * GRID_W + 0], 1);
        CHECK_EQ(w.walls[(GRID_H - 1) * GRID_W + (GRID_W - 1)], 1);

        // Initial living-plant ecology setup.
        CHECK(w.food_count > FOOD_START / 2);
        CHECK(w.food_count < FOOD_START * 5 / 4);
        CHECK(w.food_count <= FOOD_MAX);
        CHECK_EQ(w.food_count, food_cells_actual(w));
        CHECK_EQ(w.food_units, food_units_actual(w));
        CHECK(w.food_units > w.food_count);

        int active_plants = 0;
        int sectors[5][8];
        std::memset(sectors, 0, sizeof(sectors));
        for (int i = 0; i < MAX_PLANTS; ++i) {
            const Plant& p = w.plants[i];
            if (p.max_radius > 0) active_plants++;
            if (p.max_radius > 0 && p.state != PLANT_DEPLETED) {
                int sx = 0;
                while (sx < 7 && p.center_x >= ((sx + 1) * GRID_W) / 8) sx++;
                int sy = 0;
                while (sy < 4 && p.center_y >= ((sy + 1) * GRID_H) / 5) sy++;
                sectors[sy][sx]++;
            }
        }
        CHECK(active_plants == MAX_PLANTS);
        bool all_sectors = true;
        for (int sy = 0; sy < 5; ++sy)
            for (int sx = 0; sx < 8; ++sx)
                if (sectors[sy][sx] < 1) all_sectors = false;
        CHECK(all_sectors);
        CHECK(plant_area_nonoverlap(w));

        bool resource_ok = true;
        bool has_gt1 = false;
        bool ownership_ok = true;
        bool walls_ok = true;
        bool buried_ok = true;
        int owners_with_cells = 0;
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
            if (w.food[i] > RESOURCE_MAX) resource_ok = false;
            if (w.food[i] > 1) has_gt1 = true;
            if (w.food[i] > 0) {
                if (w.walls[i]) walls_ok = false;
                int x = i % GRID_W, y = i / GRID_W;
                if (plant_owner(w, x, y) < 0) ownership_ok = false;
            }
            if (w.buried[i] && (!w.walls[i] || w.food[i] != 0)) buried_ok = false;
        }
        CHECK(resource_ok);
        CHECK(has_gt1);
        CHECK(walls_ok);
        CHECK(ownership_ok);
        CHECK(buried_ok);

        bool plants_ok = true;
        bool variety_ok = false;
        uint8_t first_interval = w.plants[0].grow_interval;
        for (int i = 0; i < MAX_PLANTS; ++i) {
            const Plant& p = w.plants[i];
            if (p.max_radius == 0) continue;
            if (p.max_cells == 0 || p.max_cells > PLANT_MAX_CELLS) plants_ok = false;
            if (p.max_radius > PLANT_MAX_RADIUS) plants_ok = false;
            if (p.radius > p.max_radius) plants_ok = false;
            if (p.cells_created > p.max_cells) plants_ok = false;
            if (p.grow_interval < PLANT_GROW_INTERVAL_MIN ||
                p.grow_interval > PLANT_GROW_INTERVAL_MAX) plants_ok = false;
            if (p.grow_interval != first_interval) variety_ok = true;
            if (p.state != PLANT_GROWING && p.state != PLANT_MATURE) plants_ok = false;
            if (p.state == PLANT_MATURE && p.cells_created != p.max_cells) plants_ok = false;
            if (p.state == PLANT_GROWING && p.cells_created >= p.max_cells) plants_ok = false;
            int owned = count_plant_cells(w, i);
            if (owned <= 0) plants_ok = false;
            if (owned != p.cells_left || owned != p.cells_created) plants_ok = false;
            if (owned > 0) owners_with_cells++;
            if (!plant_cluster_connected(w, i)) plants_ok = false;
        }
        CHECK(plants_ok);
        CHECK(variety_ok);
        CHECK(owners_with_cells >= 30);
        CHECK(MAX_PLANTS * PLANT_MAX_CELLS <= FOOD_MAX);

        // CA regions remain >= CA_MIN_REGION.
        static uint8_t visited[GRID_W * GRID_H];
        static int queue[GRID_W * GRID_H];
        for (int i = 0; i < GRID_W * GRID_H; ++i) visited[i] = 0;
        bool regions_ok = true;
        int largest = 0;
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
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
            if (tail < CA_MIN_REGION) regions_ok = false;
            if (tail > largest) largest = tail;
        }
        CHECK(regions_ok);
        CHECK(largest >= CA_MIN_REGION);
    }

    {
        // Same seed creates identical plant placement and food layout.
        World a, b;
        world_reset(a, 12345u);
        world_reset(b, 12345u);
        CHECK(plants_equal(a, b));

        // Different seed creates different placement.
        World c;
        world_reset(c, 54321u);
        bool differs = false;
        for (int i = 0; i < MAX_PLANTS; ++i) {
            if (a.plants[i].center_x != c.plants[i].center_x ||
                a.plants[i].center_y != c.plants[i].center_y) differs = true;
        }
        CHECK(differs);
    }

    {
        // Controlled growth: SEED -> GROWING gradually adds adjacent cells ->
        // MATURE at individual max_cells, never on walls, resources bounded.
        World w;
        open_world(w, 99);
        Plant& p = w.plants[0];
        p.center_x = 100;
        p.center_y = 100;
        p.max_radius = 4;
        p.max_cells = 8;
        p.grow_interval = 5;
        p.state = PLANT_SEED;
        p.state_timer = 0;
        p.growth_timer = 0;
        p.radius = 0;
        p.cells_created = 0;
        p.cells_left = 0;
        p.age = 0;

        world_update_plants(w);
        CHECK_EQ(p.state, PLANT_GROWING);
        CHECK_EQ(p.cells_created, 1);
        CHECK_EQ(p.cells_left, 1);
        CHECK_EQ(w.food_count, 1);
        CHECK(w.food[p.center_y * GRID_W + p.center_x] > 0);
        CHECK(w.food[p.center_y * GRID_W + p.center_x] <= RESOURCE_MAX);
        CHECK_EQ(w.food_cells_grown, 1u);

        for (int t = 0; t < 4; ++t) world_update_plants(w);
        CHECK_EQ(p.cells_created, 1);
        world_update_plants(w);
        CHECK_EQ(p.cells_created, 2);
        CHECK(w.food_count == p.cells_left);

        for (int t = 0; t < 300 && p.state != PLANT_MATURE; ++t) world_update_plants(w);
        CHECK_EQ(p.state, PLANT_MATURE);
        CHECK_EQ(p.cells_created, 8);
        CHECK_EQ(p.cells_left, 8);
        CHECK(p.radius <= p.max_radius);
        CHECK(plant_cluster_connected(w, 0));
        CHECK_EQ(w.food_count, food_cells_actual(w));
        CHECK_EQ(w.food_units, food_units_actual(w));
        bool bounds_ok = true;
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
            if (w.food[i] > RESOURCE_MAX) bounds_ok = false;
            if (w.food[i] > 0) {
                if (w.walls[i]) bounds_ok = false;
                int x = i % GRID_W, y = i / GRID_W;
                int dx = x - p.center_x, dy = y - p.center_y;
                if (dx * dx + dy * dy > p.max_radius * p.max_radius) bounds_ok = false;
            }
        }
        CHECK(bounds_ok);

        int before = p.cells_created;
        for (int t = 0; t < 100; ++t) world_update_plants(w);
        CHECK_EQ(p.cells_created, before);
        CHECK_EQ(p.state, PLANT_MATURE);

        // Growth near walls never places food into a wall.
        World ww;
        open_world(ww, 100);
        for (int y = 0; y < GRID_H; ++y) {
            for (int x = 0; x < GRID_W; ++x) {
                if (((x / 3) + (y / 3)) % 2 == 0) ww.walls[y * GRID_W + x] = 1;
            }
        }
        Plant& wp = ww.plants[0];
        wp.center_x = 60;
        wp.center_y = 60;
        wp.max_radius = 4;
        wp.max_cells = 16;
        wp.grow_interval = 3;
        wp.state = PLANT_SEED;
        wp.state_timer = 0;
        // Center (60,60): ((20)+(20))%2=0 -> wall; choose open center (61,60)
        wp.center_x = 61;
        wp.center_y = 60;
        ww.walls[60 * GRID_W + 61] = 0;
        for (int t = 0; t < 200; ++t) world_update_plants(ww);
        bool no_wall_food = true;
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
            if (ww.food[i] > 0 && ww.walls[i]) no_wall_food = false;
        }
        CHECK(no_wall_food);
    }

    {
        // Eating last food unit clears cell, decrements plant cells and
        // eventually transitions the plant to DEPLETED without instant respawn.
        World w;
        open_world(w, 123);
        Plant& p = w.plants[0];
        p.center_x = 50;
        p.center_y = 50;
        p.max_radius = 4;
        p.max_cells = 2;
        p.grow_interval = 5;
        p.state = PLANT_SEED;
        p.state_timer = 0;
        world_update_plants(w);
        for (int t = 0; t < 200 && p.state != PLANT_MATURE; ++t) world_update_plants(w);
        CHECK_EQ(p.state, PLANT_MATURE);
        CHECK_EQ(p.cells_created, 2);
        CHECK_EQ(p.cells_left, 2);

        int cell_x[2], cell_y[2], nc = 0;
        for (int y = p.center_y - p.max_radius; y <= p.center_y + p.max_radius; ++y) {
            for (int x = p.center_x - p.max_radius; x <= p.center_x + p.max_radius; ++x) {
                if (x < 0 || x >= GRID_W || y < 0 || y >= GRID_H) continue;
                if (w.food[y * GRID_W + x] > 0) {
                    if (nc < 2) { cell_x[nc] = x; cell_y[nc] = y; }
                    nc++;
                }
            }
        }
        CHECK_EQ(nc, 2);

        Organism o{};
        o.alive = true;
        o.energy = from_int(100);
        o.heading = 0;
        fixed out[OUT] = {0, from_float(-0.5f), FIXED_ONE, 0, 0};

        int idx0 = cell_y[0] * GRID_W + cell_x[0];
        if (w.food[idx0] > 1) {
            w.food_units -= (w.food[idx0] - 1);
            w.food[idx0] = 1;
        }
        o.x = add(from_int(cell_x[0]), FIXED_ONE / 2);
        o.y = add(from_int(cell_y[0]), FIXED_ONE / 2);
        bool ate = organism_act(o, w, out, nullptr, 0);
        CHECK(ate);
        CHECK_EQ(w.food[idx0], 0);
        CHECK_EQ(w.food_count, 1);
        CHECK_EQ(p.cells_left, 1);
        CHECK_EQ(p.state, PLANT_MATURE);
        CHECK_EQ(w.food_units_consumed, 1u);

        int idx1 = cell_y[1] * GRID_W + cell_x[1];
        if (w.food[idx1] > 1) {
            w.food_units -= (w.food[idx1] - 1);
            w.food[idx1] = 1;
        }
        o.x = add(from_int(cell_x[1]), FIXED_ONE / 2);
        o.y = add(from_int(cell_y[1]), FIXED_ONE / 2);
        ate = organism_act(o, w, out, nullptr, 0);
        CHECK(ate);
        CHECK_EQ(w.food[idx1], 0);
        CHECK_EQ(w.food_count, 0);
        CHECK_EQ(p.cells_left, 0);
        CHECK_EQ(p.state, PLANT_DEPLETED);
        CHECK(p.state_timer >= PLANT_RESPAWN_MIN && p.state_timer <= PLANT_RESPAWN_MAX);
        CHECK_EQ(w.food_units, 0);
        CHECK_EQ(w.food_units_consumed, 2u);

        // No immediate respawn/new seed at same location.
        int old_x = p.center_x, old_y = p.center_y;
        uint16_t timer0 = p.state_timer;
        for (int t = 0; t < 10; ++t) world_update_plants(w);
        CHECK_EQ(p.state, PLANT_DEPLETED);
        CHECK_EQ(p.center_x, old_x);
        CHECK_EQ(p.center_y, old_y);
        CHECK_EQ(w.food_count, 0);
        CHECK(p.state_timer < timer0);

        // After delay new seed appears at another place, then germinates
        // and gradually grows a connected cluster.
        p.state_timer = 1;
        world_update_plants(w);
        CHECK_EQ(w.plant_reseeds, 1u);
        CHECK_EQ(p.state, PLANT_SEED);
        CHECK_EQ(p.cells_created, 0);
        CHECK_EQ(p.cells_left, 0);
        CHECK_EQ(p.radius, 0);
        CHECK(p.state_timer >= PLANT_GERMINATION_MIN && p.state_timer <= PLANT_GERMINATION_MAX);
        int dx = p.center_x - old_x, dy = p.center_y - old_y;
        CHECK(dx * dx + dy * dy >= PLANT_RESEED_MIN_DISTANCE * PLANT_RESEED_MIN_DISTANCE);
        CHECK(w.food_count == 0);

        int grow_ticks = 0;
        while (grow_ticks < 100 && p.state == PLANT_SEED) {
            world_update_plants(w);
            grow_ticks++;
        }
        CHECK_EQ(p.state, PLANT_GROWING);
        CHECK(p.cells_created >= 1);
        CHECK(w.food_count >= 1);
        int c1 = p.cells_created;
        int steps = 0;
        while (steps < 500 && p.cells_created < p.max_cells) {
            world_update_plants(w);
            steps++;
        }
        CHECK(p.cells_created > c1);
        CHECK(p.cells_created <= p.max_cells);
        CHECK(p.cells_created <= PLANT_MAX_CELLS);
        CHECK(p.radius <= p.max_radius);
        CHECK(plant_cluster_connected(w, 0));
        bool bounds_ok = true;
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
            if (w.food[i] > RESOURCE_MAX) bounds_ok = false;
            if (w.food[i] > 0 && w.walls[i]) bounds_ok = false;
        }
        CHECK(bounds_ok);
        CHECK(w.food_count <= FOOD_MAX);
    }

    {
        // Same seed + same sequence gives same growth and reseed evolution.
        World a, b;
        world_reset(a, 777u);
        world_reset(b, 777u);
        for (int t = 0; t < 600; ++t) {
            world_update_plants(a);
            world_update_plants(b);
        }
        CHECK(plants_equal(a, b));

        World c, d;
        open_world(c, 555u);
        open_world(d, 555u);
        Plant& pc = c.plants[0];
        Plant& q = d.plants[0];
        pc.center_x = 40; pc.center_y = 40; pc.max_radius = 4;
        pc.max_cells = 4; pc.grow_interval = 4; pc.state = PLANT_DEPLETED;
        pc.state_timer = 1; pc.cells_created = 4; pc.cells_left = 0;
        q.center_x = 40; q.center_y = 40; q.max_radius = 4;
        q.max_cells = 4; q.grow_interval = 4; q.state = PLANT_DEPLETED;
        q.state_timer = 1; q.cells_created = 4; q.cells_left = 0;
        for (int t = 0; t < 200; ++t) {
            world_update_plants(c);
            world_update_plants(d);
        }
        CHECK(plants_equal(c, d));
        CHECK_EQ(c.plant_reseeds, d.plant_reseeds);
        CHECK(c.plant_reseeds >= 1u);
    }

    TEST_SUMMARY();
}
