#include "test_runner.h"
#include "../src/world.h"

static int wall_area(const World& w) {
    int n = 0;
    for (int i = 0; i < GRID_W * GRID_H; ++i) if (w.walls[i]) n++;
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
        CHECK_EQ(w.food_count, FOOD_START);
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
        bool resource_ok = true;
        bool has_gt1 = false;
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
            if (w.food[i] > RESOURCE_MAX) resource_ok = false;
            if (w.food[i] > 1) has_gt1 = true;
        }
        CHECK(resource_ok);
        CHECK(has_gt1);

        // All empty-cell connected components must be >= CA_MIN_REGION.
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
        World w;
        world_reset(w, 7);
        int before = w.food_count;
        for (int i = 0; i < 200; ++i) world_spawn_food(w);
        CHECK(w.food_count > before);
        CHECK(w.food_count <= FOOD_MAX);
        bool resource_ok = true;
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
            if (w.food[i] > RESOURCE_MAX) resource_ok = false;
        }
        CHECK(resource_ok);
    }

    {
        bool all_ok = true;
        for (uint32_t seed = 0; seed < 10; ++seed) {
            World w;
            world_reset(w, seed);
            if (w.food_count != FOOD_START) all_ok = false;
            if (w.walls[0] != 1) all_ok = false;
            if (wall_area(w) <= 0 || wall_area(w) >= GRID_W * GRID_H) all_ok = false;
        }
        CHECK(all_ok);
    }

    TEST_SUMMARY();
}
