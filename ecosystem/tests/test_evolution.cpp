#include "test_runner.h"
#include "../src/world.h"
#include "../src/organism.h"
#include "../src/genome.h"
#include "../src/brain.h"
#include "../src/evolution.h"

#include <cstring>

static void clear_world(World& w) {
    for (int i = 0; i < GRID_W * GRID_H; ++i) {
        w.food[i] = 0;
        w.walls[i] = 0;
        w.buried[i] = 0;
    }
    std::memset(w.plants, 0, sizeof(w.plants));
    w.food_count = 0;
    w.food_units = 0;
    w.plant_reseeds = 0;
    w.food_cells_grown = 0;
    w.food_units_consumed = 0;
    w.tick = 0;
    w.wall_count = 0;
    w.pop_count = 0;
    w.next_id = 1;
    w.rng.seed(12345u);
}

static int wall_area_count(const World& w) {
    int n = 0;
    for (int i = 0; i < GRID_W * GRID_H; ++i) if (w.walls[i]) n++;
    return n;
}

static bool genomes_equal(const Genome& a, const Genome& b) {
    for (int i = 0; i < IN * HID; ++i) if (a.w1[i] != b.w1[i]) return false;
    for (int i = 0; i < HID; ++i) if (a.b1[i] != b.b1[i]) return false;
    for (int i = 0; i < HID * OUT; ++i) if (a.w2[i] != b.w2[i]) return false;
    for (int i = 0; i < OUT; ++i) if (a.b2[i] != b.b2[i]) return false;
    if (a.eta != b.eta) return false;
    if (a.decay != b.decay) return false;
    return true;
}

static bool genome_valid(const Genome& g) {
    fixed lim = from_int(1000);
    for (int i = 0; i < IN * HID; ++i) if (abs_fixed(g.w1[i]) > lim) return false;
    for (int i = 0; i < HID; ++i) if (abs_fixed(g.b1[i]) > lim) return false;
    for (int i = 0; i < HID * OUT; ++i) if (abs_fixed(g.w2[i]) > lim) return false;
    for (int i = 0; i < OUT; ++i) if (abs_fixed(g.b2[i]) > lim) return false;
    return true;
}

static Organism make_org(int cx, int cy) {
    Organism o{};
    o.x = add(from_int(cx), FIXED_ONE / 2);
    o.y = add(from_int(cy), FIXED_ONE / 2);
    o.energy = from_int(100);
    o.alive = true;
    return o;
}

int main() {
    init_trig_table();
    {
        World w;
        world_reset(w, 42);
        CHECK(w.food_count > FOOD_START / 2);
        CHECK(w.food_count < FOOD_START * 5 / 4);
        CHECK(w.food_count <= FOOD_MAX);
        CHECK_EQ(w.tick, 0);
        CHECK(w.wall_count > 0);
        CHECK(w.wall_count < max_walls());
        bool plants_ok = false;
        for (int i = 0; i < MAX_PLANTS; ++i) {
            if (w.plants[i].max_radius > 0) plants_ok = true;
        }
        CHECK(plants_ok);
    }

    {
        World w;
        world_reset(w, 7);
        Rng rng;
        rng.seed(99);
        Organism o{};
        o.food_mem_valid = 1;
        o.food_mem_x = 11;
        o.food_mem_y = 12;
        o.ticks_since_new_cell = 7;
        o.exploration_events = 3;
        organism_reset(o, w, rng, nullptr, 0);
        CHECK(o.alive);
        CHECK_EQ(o.energy, from_int(100));
        CHECK_EQ(o.food_eaten, 0);
        CHECK_EQ(o.food_mem_valid, 0);
        CHECK_EQ(o.food_mem_x, 0);
        CHECK_EQ(o.food_mem_y, 0);
        CHECK_EQ(o.ticks_since_new_cell, 0);
        CHECK_EQ(o.exploration_events, 0);
        CHECK(to_int(o.x) >= 0 && to_int(o.x) < GRID_W);
        CHECK(to_int(o.y) >= 0 && to_int(o.y) < GRID_H);
        CHECK_EQ(w.walls[to_int(o.y) * GRID_W + to_int(o.x)], 0);
        CHECK(o.heading >= 0 && o.heading < FIXED_ONE);
    }

    {
        World w;
        clear_world(w);
        w.food[0 * GRID_W + 1] = 1;
        w.food_count = 1;
        Organism o = make_org(0, 0);
        o.heading = from_float(0.25f);
        fixed in[IN];
        organism_sense(o, w, in);
        fixed exp0 = sub(mul(div(o.x, from_int(GRID_W)), from_int(2)), FIXED_ONE);
        fixed exp1 = sub(mul(div(o.y, from_int(GRID_H)), from_int(2)), FIXED_ONE);
        CHECK_EQ(in[0], exp0);
        CHECK_EQ(in[1], exp1);
        CHECK(in[3] > 0);
        CHECK_EQ(in[4], 0);
        CHECK_EQ(in[40], sin_fixed(o.heading));
        CHECK_EQ(in[41], cos_fixed(o.heading));
    }

    {
        // 5x5 window + prev_out[0..4] + material.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 4] = 1;
        w.walls[4 * GRID_W + 5] = 1;
        w.food[6 * GRID_W + 5] = 1;
        w.food_count = 1;
        Organism o = make_org(5, 5);
        o.age = MAX_AGE / 2;
        o.prev_out[0] = FIXED_ONE;
        o.prev_out[1] = 0;
        o.prev_out[2] = -FIXED_ONE;
        o.prev_out[3] = from_float(0.25f);
        o.prev_out[4] = from_float(-0.75f);
        o.material = from_int(MAX_MATERIAL);
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(in[21], CELL_EMPTY);
        CHECK_EQ(in[20], CELL_WALL);
        CHECK_EQ(in[16], CELL_WALL);
        CHECK_EQ(in[26], CELL_FOOD);
        CHECK_EQ(in[34], FIXED_ONE);
        CHECK_EQ(in[35], 0);
        CHECK_EQ(in[36], -FIXED_ONE);
        CHECK_EQ(in[37], from_float(0.25f));
        CHECK_EQ(in[38], from_float(-0.75f));
        CHECK_EQ(in[39], FIXED_ONE);
        fixed half_age = div(from_int(MAX_AGE / 2), from_int(MAX_AGE));
        CHECK(abs_fixed(sub(in[6], half_age)) <= 1);

        w.buried[5 * GRID_W + 4] = 1;
        organism_sense(o, w, in);
        CHECK_EQ(in[20], CELL_BURIED);
    }

    {
        World w;
        clear_world(w);
        Organism o = make_org(0, 0);
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(in[9], CELL_WALL);
        CHECK_EQ(in[21], CELL_EMPTY);
    }

    {
        // Relative bearing sensors use local 5x5 food only.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 6] = 1;  // east of (5,5), inside 5x5
        w.food_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK(abs_fixed(in[42]) <= 2);
        CHECK(abs_fixed(sub(in[43], FIXED_ONE)) <= 2);

        // Heading north, local food north -> sin=0, cos=1.
        clear_world(w);
        w.food[6 * GRID_W + 5] = 1;  // north of (5,5)
        w.food_count = 1;
        Organism o2 = make_org(5, 5);
        o2.heading = FIXED_ONE / 4;
        organism_sense(o2, w, in);
        CHECK(abs_fixed(in[42]) <= 2);
        CHECK(abs_fixed(sub(in[43], FIXED_ONE)) <= 2);

        // Heading east, food north -> sin=+1, cos=0.
        Organism o3 = make_org(5, 5);
        o3.heading = 0;
        organism_sense(o3, w, in);
        CHECK(abs_fixed(sub(in[42], FIXED_ONE)) <= 2);
        CHECK(abs_fixed(in[43]) <= 2);

        // No local food -> both zero.
        clear_world(w);
        Organism o4 = make_org(5, 5);
        o4.heading = from_float(0.3f);
        organism_sense(o4, w, in);
        CHECK_EQ(in[42], 0);
        CHECK_EQ(in[43], 0);
    }

    {
        // Stuck sensor: in[44] reflects o.stuck.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        fixed in[IN];
        o.stuck = 0;
        organism_sense(o, w, in);
        CHECK_EQ(in[44], 0);
        o.stuck = 1;
        organism_sense(o, w, in);
        CHECK_EQ(in[44], FIXED_ONE);
    }

    {
        // Exploration stagnation sensor: min(ticks_since_new_cell, 64)/64.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        fixed in[IN];
        o.ticks_since_new_cell = 0;
        organism_sense(o, w, in);
        CHECK_EQ(in[45], 0);
        o.ticks_since_new_cell = 32;
        organism_sense(o, w, in);
        CHECK_EQ(in[45], FIXED_ONE / 2);
        o.ticks_since_new_cell = 64;
        organism_sense(o, w, in);
        CHECK_EQ(in[45], FIXED_ONE);
        o.ticks_since_new_cell = 65;
        organism_sense(o, w, in);
        CHECK_EQ(in[45], FIXED_ONE);
        o.ticks_since_new_cell = 255;
        organism_sense(o, w, in);
        CHECK_EQ(in[45], FIXED_ONE);
        CHECK(in[45] >= 0 && in[45] <= FIXED_ONE);
    }

    {
        // Basic move east: heading 0, speed 1.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(to_int(o.x), 6);
        CHECK_EQ(to_int(o.y), 5);
    }

    {
        // Speed bias: out[1]=0 -> speed 0.5; heading 0 -> moves half cell east.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {0, 0, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.x, add(add(from_int(5), FIXED_ONE / 2), FIXED_ONE / 2));
        CHECK_EQ(to_int(o.y), 5);
        CHECK_EQ(o.heading, 0);
    }

    {
        // Turn scaling: out[0]=1.0 -> 0.1 clamped to MAX_TURN; speed=0.5.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {FIXED_ONE, 0, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.heading, MAX_TURN_PER_TICK);
        CHECK(o.x > add(from_int(5), FIXED_ONE / 2));
        CHECK(o.x < add(from_int(6), FIXED_ONE / 2));
    }

    {
        // Turn scaling unsaturated: out[0]=0.3 -> turn=0.03; speed=0.5.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {from_float(0.3f), 0, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.heading, from_float(0.03f));
    }

    {
        // Speed bias clamp: out[1]=-0.5 -> speed 0; out[1]=+0.5 -> speed 1.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed old_x = o.x;
        fixed out_zero[OUT] = {0, from_float(-0.5f), 0, 0, 0};
        organism_act(o, w, out_zero, nullptr, 0);
        CHECK_EQ(o.x, old_x);
        Organism o2 = make_org(5, 5);
        o2.heading = 0;
        fixed out_full[OUT] = {0, from_float(0.5f), 0, 0, 0};
        organism_act(o2, w, out_full, nullptr, 0);
        CHECK_EQ(to_int(o2.x), 6);
    }

    {
        // Turn clamp / wrap tests.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {MAX_TURN_PER_TICK, from_float(-0.5f), 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.heading, mul(MAX_TURN_PER_TICK, TURN_SCALE));
        CHECK_EQ(o.x, add(from_int(5), FIXED_ONE / 2));

        Organism o2 = make_org(5, 5);
        o2.heading = 0;
        fixed out2[OUT] = {from_int(5), from_float(-0.5f), 0, 0, 0};
        organism_act(o2, w, out2, nullptr, 0);
        CHECK_EQ(o2.heading, MAX_TURN_PER_TICK);

        Organism o3 = make_org(5, 5);
        o3.heading = FIXED_ONE - 1;
        fixed out3[OUT] = {from_int(1), from_float(-0.5f), 0, 0, 0};
        organism_act(o3, w, out3, nullptr, 0);
        fixed expected = static_cast<fixed>((static_cast<uint32_t>(FIXED_ONE - 1) +
                                             static_cast<uint32_t>(MAX_TURN_PER_TICK)) & 0xFFFFu);
        CHECK_EQ(o3.heading, expected);
        CHECK(o3.heading >= 0 && o3.heading < MAX_TURN_PER_TICK);
    }

    {
        // Speed clamp: negative -> 0, >1 -> 1.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed old_x = o.x;
        fixed out_neg[OUT] = {0, from_int(-1), 0, 0, 0};
        organism_act(o, w, out_neg, nullptr, 0);
        CHECK_EQ(o.x, old_x);
        fixed out_big[OUT] = {0, from_int(2), 0, 0, 0};
        organism_act(o, w, out_big, nullptr, 0);
        CHECK_EQ(to_int(o.x), 6);
    }

    {
        // Slide east into wall: stays.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed old_x = o.x, old_y = o.y;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.x, old_x);
        CHECK_EQ(o.y, old_y);

        // Diagonal (45 deg) into wall at (6,6): slides along X.
        clear_world(w);
        w.walls[6 * GRID_W + 6] = 1;
        w.wall_count = 1;
        Organism o2 = make_org(5, 5);
        o2.heading = FIXED_ONE / 8;
        fixed old_x2 = o2.x, old_y2 = o2.y;
        fixed out2[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o2, w, out2, nullptr, 0);
        CHECK(o2.x > old_x2);
        CHECK_EQ(o2.y, old_y2);

        // Corner: both axis moves blocked -> stays.
        clear_world(w);
        w.walls[6 * GRID_W + 6] = 1;
        w.walls[5 * GRID_W + 6] = 1;
        w.walls[6 * GRID_W + 5] = 1;
        w.wall_count = 3;
        Organism o3 = make_org(5, 5);
        o3.heading = FIXED_ONE / 8;
        fixed old_x3 = o3.x, old_y3 = o3.y;
        fixed out3[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o3, w, out3, nullptr, 0);
        CHECK_EQ(o3.x, old_x3);
        CHECK_EQ(o3.y, old_y3);
    }

    {
        // Grid border: clamped inside the last cell.
        World w;
        clear_world(w);
        Organism o = make_org(GRID_W - 1, 5);
        o.heading = 0;
        fixed old_x = o.x;
        fixed max_x = sub(from_int(GRID_W), 1);
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK(o.x >= old_x);
        CHECK(o.x <= max_x);
        CHECK_EQ(to_int(o.x), GRID_W - 1);
    }

    {
        // Diagonal corner blocked: target free, both corners walls -> stay.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.walls[6 * GRID_W + 5] = 1;
        w.wall_count = 2;
        Organism o = make_org(5, 5);
        o.heading = FIXED_ONE / 8;
        fixed old_x = o.x, old_y = o.y;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.x, old_x);
        CHECK_EQ(o.y, old_y);
    }

    {
        // Diagonal slide Y: (6,5) wall, (5,6)/(6,6) free -> only Y moves.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        Organism o = make_org(5, 5);
        o.heading = FIXED_ONE / 8;
        fixed old_x = o.x, old_y = o.y;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.x, old_x);
        CHECK(o.y > old_y);
    }

    {
        // Diagonal slide X: (5,6) wall, (6,5)/(6,6) free -> only X moves.
        World w;
        clear_world(w);
        w.walls[6 * GRID_W + 5] = 1;
        w.wall_count = 1;
        Organism o = make_org(5, 5);
        o.heading = FIXED_ONE / 8;
        fixed old_x = o.x, old_y = o.y;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK(o.x > old_x);
        CHECK_EQ(o.y, old_y);
    }

    {
        // Diagonal clear: target and both corners free -> both axes move.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = FIXED_ONE / 8;
        fixed old_x = o.x, old_y = o.y;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK(o.x > old_x);
        CHECK(o.y > old_y);
    }

    {
        // Slow diagonal, no crossing: moves inside cell despite walls ahead.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.walls[6 * GRID_W + 6] = 1;
        w.wall_count = 2;
        Organism o = make_org(5, 5);
        o.heading = FIXED_ONE / 8;
        fixed old_x = o.x, old_y = o.y;
        fixed out[OUT] = {0, from_float(-0.4f), 0, 0, 0};
        fixed speed = add(out[1], SPEED_BIAS);
        fixed exp_x = add(old_x, mul(mul(speed, cos_fixed(o.heading)), SPEED));
        fixed exp_y = add(old_y, mul(mul(speed, sin_fixed(o.heading)), SPEED));
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(to_int(o.x), 5);
        CHECK_EQ(to_int(o.y), 5);
        CHECK(abs_fixed(sub(o.x, exp_x)) <= 1);
        CHECK(abs_fixed(sub(o.y, exp_y)) <= 1);
    }

    {
        // Orthogonal blocked: wall at (6,5) -> stays.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed old_x = o.x, old_y = o.y;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.x, old_x);
        CHECK_EQ(o.y, old_y);
    }

    {
        // Orthogonal free: no wall -> moves to next cell.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed old_x = o.x;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.x, add(old_x, FIXED_ONE));
        CHECK_EQ(to_int(o.x), 6);
    }

    {
        // Bounds clamp: cannot leave grid even when moving against border.
        World w;
        clear_world(w);
        Organism o = make_org(GRID_W - 2, 5);
        o.heading = 0;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(to_int(o.x), GRID_W - 1);
        CHECK(o.x < from_int(GRID_W));
        Organism o2 = make_org(GRID_W - 1, 5);
        o2.heading = 0;
        fixed out2[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o2, w, out2, nullptr, 0);
        CHECK_EQ(to_int(o2.x), GRID_W - 1);
        CHECK(o2.x <= sub(from_int(GRID_W), 1));
    }

    {
        // Stuck flag set on blocked move, cleared on normal move.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.stuck, 1);

        clear_world(w);
        Organism o2 = make_org(5, 5);
        o2.heading = 0;
        organism_act(o2, w, out, nullptr, 0);
        CHECK_EQ(o2.stuck, 0);
    }

    {
        // Exploration memory: reset on new cell, increment on revisit,
        // saturate at max uint8_t, count exploration events.
        Organism o{};
        o.x = add(from_int(3), FIXED_ONE / 2);
        o.y = add(from_int(3), FIXED_ONE / 2);
        o.alive = true;
        (void)step_reward(o, false);
        CHECK_EQ(o.ticks_since_new_cell, 0);
        CHECK_EQ(o.exploration_events, 1);
        (void)step_reward(o, false);
        CHECK_EQ(o.ticks_since_new_cell, 1);
        CHECK_EQ(o.exploration_events, 1);
        for (int i = 0; i < 300; ++i) (void)step_reward(o, false);
        CHECK_EQ(o.ticks_since_new_cell, 255);
        CHECK_EQ(o.exploration_events, 1);
        o.x = add(from_int(4), FIXED_ONE / 2);
        (void)step_reward(o, false);
        CHECK_EQ(o.ticks_since_new_cell, 0);
        CHECK_EQ(o.exploration_events, 2);
    }

    {
        // Visited history ring.
        Organism o{};
        o.x = add(from_int(0), FIXED_ONE / 2);
        o.y = add(from_int(0), FIXED_ONE / 2);
        o.alive = true;
        bool counts_ok = true;
        for (int i = 0; i < 20; ++i) {
            o.x = add(from_int(i), FIXED_ONE / 2);
            o.y = add(from_int(0), FIXED_ONE / 2);
            fixed r = step_reward(o, false);
            if (i == 0) CHECK_EQ(r, add(PLASTIC_REWARD_TICK, REWARD_NEW_CELL));
            int expect = (i + 1) < VISITED_HISTORY ? (i + 1) : VISITED_HISTORY;
            if (o.history_count != expect) counts_ok = false;
        }
        CHECK(counts_ok);
        CHECK_EQ(o.history_count, VISITED_HISTORY);
        fixed revisit = step_reward(o, false);
        CHECK_EQ(revisit, PLASTIC_REWARD_TICK);
        fixed ate_revisit = step_reward(o, true);
        CHECK_EQ(ate_revisit, add(PLASTIC_REWARD_TICK, PLASTIC_REWARD_FOOD));
    }

    {
        // Local food detection, direction/distance and memory update.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 6] = 1;  // east of (5,5)
        w.food_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed in[IN];
        organism_sense(o, w, in);
        fixed half = FIXED_ONE / 2;
        fixed dxf = sub(add(from_int(6), half), o.x);
        fixed dyf = sub(add(from_int(5), half), o.y);
        CHECK_EQ(in[3], div(dxf, from_int(WINDOW_SIZE)));
        CHECK_EQ(in[4], 0);
        fixed dist1 = sqrt_fixed(add(mul(dxf, dxf), mul(dyf, dyf)));
        CHECK(abs_fixed(sub(in[5], div(FIXED_ONE, add(FIXED_ONE, dist1)))) <= 1);
        CHECK_EQ(in[42], 0);
        CHECK(abs_fixed(sub(in[43], FIXED_ONE)) <= 2);
        CHECK_EQ(o.food_mem_valid, 1);
        CHECK_EQ(o.food_mem_x, 6);
        CHECK_EQ(o.food_mem_y, 5);
        CHECK_EQ(in[7], div(sub(add(from_int(6), half), o.x), from_int(GRID_W)));
        CHECK_EQ(in[8], div(sub(add(from_int(5), half), o.y), from_int(GRID_H)));

        // Local direction/distance for a non-axis target inside 5x5.
        clear_world(w);
        w.food[6 * GRID_W + 7] = 1;  // (7,6) from (5,5): dx=2, dy=1
        w.food_count = 1;
        Organism od = make_org(5, 5);
        od.heading = 0;
        organism_sense(od, w, in);
        CHECK_EQ(in[3], div(from_int(2), from_int(WINDOW_SIZE)));
        CHECK_EQ(in[4], div(from_int(1), from_int(WINDOW_SIZE)));
        fixed distd = sqrt_fixed(from_int(5));
        CHECK(abs_fixed(sub(in[5], div(FIXED_ONE, add(FIXED_ONE, distd)))) <= 1);
        fixed ux = div(from_int(2), distd);
        fixed uy = div(from_int(1), distd);
        CHECK(abs_fixed(sub(in[42], uy)) <= 2);
        CHECK(abs_fixed(sub(in[43], ux)) <= 2);
        CHECK_EQ(od.food_mem_x, 7);
        CHECK_EQ(od.food_mem_y, 6);
    }

    {
        // Food outside the 5x5 window is not detected and cannot set memory.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 8] = 1;  // 3 cells east of (5,5): outside window
        w.food_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(in[3], 0);
        CHECK_EQ(in[4], 0);
        CHECK_EQ(in[5], 0);
        CHECK_EQ(in[42], 0);
        CHECK_EQ(in[43], 0);
        CHECK_EQ(in[7], 0);
        CHECK_EQ(in[8], 0);
        CHECK_EQ(o.food_mem_valid, 0);
        CHECK_EQ(o.food_mem_x, 0);
        CHECK_EQ(o.food_mem_y, 0);
    }

    {
        // Memory persists out of view, vector updates with position, and
        // an unrelated far food cell cannot overwrite memory.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 6] = 1;
        w.food_count = 1;
        Organism o = make_org(5, 5);
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(o.food_mem_valid, 1);
        CHECK_EQ(o.food_mem_x, 6);
        CHECK_EQ(o.food_mem_y, 5);

        w.food[5 * GRID_W + 6] = 0;
        w.food_count = 0;
        w.food[30 * GRID_W + 30] = 1;  // far outside local window
        w.food_count = 1;
        fixed half = FIXED_ONE / 2;
        o.x = add(from_int(20), half);
        o.y = add(from_int(20), half);
        organism_sense(o, w, in);
        CHECK_EQ(o.food_mem_valid, 1);
        CHECK_EQ(o.food_mem_x, 6);
        CHECK_EQ(o.food_mem_y, 5);
        CHECK_EQ(in[3], 0);
        CHECK_EQ(in[4], 0);
        CHECK_EQ(in[5], 0);
        CHECK_EQ(in[42], 0);
        CHECK_EQ(in[43], 0);
        fixed exp7 = div(sub(add(from_int(6), half), o.x), from_int(GRID_W));
        fixed exp8 = div(sub(add(from_int(5), half), o.y), from_int(GRID_H));
        CHECK_EQ(in[7], exp7);
        CHECK_EQ(in[8], exp8);
        CHECK(in[7] < 0);
        CHECK(in[8] < 0);

        // Moving while target is out of view changes the memory vector.
        fixed old_in7 = in[7];
        o.x = add(from_int(22), half);
        o.y = add(from_int(22), half);
        organism_sense(o, w, in);
        CHECK_EQ(o.food_mem_valid, 1);
        CHECK_EQ(o.food_mem_x, 6);
        CHECK_EQ(o.food_mem_y, 5);
        CHECK_EQ(in[7], div(sub(add(from_int(6), half), o.x), from_int(GRID_W)));
        CHECK_EQ(in[8], div(sub(add(from_int(5), half), o.y), from_int(GRID_H)));
        CHECK(in[7] != old_in7);
    }

    {
        // Returning to an empty remembered cell clears memory.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 6] = 1;
        w.food_count = 1;
        Organism o = make_org(5, 5);
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(o.food_mem_valid, 1);
        CHECK_EQ(o.food_mem_x, 6);
        CHECK_EQ(o.food_mem_y, 5);

        w.food[5 * GRID_W + 6] = 0;
        w.food_count = 0;
        fixed half = FIXED_ONE / 2;
        o.x = add(from_int(6), half);
        o.y = add(from_int(5), half);
        organism_sense(o, w, in);
        CHECK_EQ(o.food_mem_valid, 0);
        CHECK_EQ(o.food_mem_x, 0);
        CHECK_EQ(o.food_mem_y, 0);
        CHECK_EQ(in[7], 0);
        CHECK_EQ(in[8], 0);
    }

    {
        // Discovering a different local food updates memory coordinates.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 6] = 1;
        w.food_count = 1;
        Organism o = make_org(5, 5);
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(o.food_mem_x, 6);
        w.food[5 * GRID_W + 6] = 0;
        w.food[5 * GRID_W + 4] = 1;  // west of (5,5), still in window
        w.food_count = 1;
        organism_sense(o, w, in);
        CHECK_EQ(o.food_mem_valid, 1);
        CHECK_EQ(o.food_mem_x, 4);
        CHECK_EQ(o.food_mem_y, 5);
        CHECK(in[3] < 0);
        CHECK(in[7] < 0);
    }

    {
        // No global leak: extra food far outside the 5x5 window must not
        // change any sensor (with identical local environment and memory).
        World w1, w2;
        clear_world(w1);
        w1.food[5 * GRID_W + 6] = 1;
        w2 = w1;
        w1.food[30 * GRID_W + 30] = 1;
        w1.food_count = 2;
        w2.food_count = 1;
        Organism a = make_org(5, 5);
        a.heading = from_float(0.23f);
        Organism b = a;
        fixed ina[IN], inb[IN];
        organism_sense(a, w1, ina);
        organism_sense(b, w2, inb);
        bool all_equal = true;
        for (int k = 0; k < IN; ++k) if (ina[k] != inb[k]) all_equal = false;
        CHECK(all_equal);
        CHECK_EQ(a.food_mem_valid, b.food_mem_valid);
        CHECK_EQ(a.food_mem_x, b.food_mem_x);
        CHECK_EQ(a.food_mem_y, b.food_mem_y);

        // Same without local food: far food cannot create/update memory.
        World w3, w4;
        clear_world(w3);
        w3.food[30 * GRID_W + 30] = 1;
        w3.food_count = 1;
        w4 = w3;
        w4.food[30 * GRID_W + 30] = 0;
        w4.food_count = 0;
        Organism c = make_org(5, 5);
        c.heading = from_float(0.41f);
        Organism d = c;
        organism_sense(c, w3, ina);
        organism_sense(d, w4, inb);
        all_equal = true;
        for (int k = 0; k < IN; ++k) if (ina[k] != inb[k]) all_equal = false;
        CHECK(all_equal);
        CHECK_EQ(c.food_mem_valid, 0);
        CHECK_EQ(d.food_mem_valid, 0);
    }

    {
        // Food memory is cleared at birth.
        World w;
        clear_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng;
        rng.seed(4321);
        Genome parent_genome;
        randomize_genome(parent_genome, rng);
        Organism parent = make_org(5, 5);
        parent.id = w.next_id++;
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        parent.food_mem_valid = 1;
        parent.food_mem_x = 9;
        parent.food_mem_y = 9;
        orgs[0] = parent;
        w.pop_count = 1;
        bool ok = organism_try_reproduce(orgs[0], w, rng, parent_genome, orgs, genomes);
        CHECK(ok);
        int child = -1;
        for (int i = 1; i < POP_MAX; ++i) if (orgs[i].alive) { child = i; break; }
        CHECK(child >= 0);
        if (child >= 0) {
            CHECK_EQ(orgs[child].food_mem_valid, 0);
            CHECK_EQ(orgs[child].food_mem_x, 0);
            CHECK_EQ(orgs[child].food_mem_y, 0);
        }
    }

    {
        // Dig success (buried) east.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        w.buried[5 * GRID_W + 6] = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed before = o.energy;
        fixed out[OUT] = {0, 0, 0, FIXED_ONE, 0};
        bool ate = organism_act(o, w, out, nullptr, 0);
        CHECK(ate);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(w.wall_count, 0);
        CHECK_EQ(w.food[5 * GRID_W + 6], 0);
        CHECK_EQ(w.buried[5 * GRID_W + 6], 0);
        CHECK_EQ(o.food_eaten, 1);
        CHECK_EQ(o.material, FIXED_ONE);
        CHECK_EQ(to_int(o.x), 5);
        CHECK_EQ(to_int(o.y), 5);
        CHECK_EQ(o.energy, sub(add(add(before, ENERGY_PER_FOOD), -DIG_COST), ENERGY_PER_TICK));
    }

    {
        // Dig wall without buried; and NE dig.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed before = o.energy;
        fixed out[OUT] = {0, 0, 0, FIXED_ONE, 0};
        bool ate = organism_act(o, w, out, nullptr, 0);
        CHECK(!ate);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(w.wall_count, 0);
        CHECK_EQ(o.food_eaten, 0);
        CHECK_EQ(o.material, FIXED_ONE);
        CHECK_EQ(o.energy, sub(sub(before, DIG_COST), ENERGY_PER_TICK));

        clear_world(w);
        w.walls[6 * GRID_W + 6] = 1;
        w.wall_count = 1;
        w.buried[6 * GRID_W + 6] = 1;
        Organism o2 = make_org(5, 5);
        o2.heading = FIXED_ONE / 8;
        fixed out2[OUT] = {0, 0, 0, FIXED_ONE, 0};
        bool ate2 = organism_act(o2, w, out2, nullptr, 0);
        CHECK(ate2);
        CHECK_EQ(w.walls[6 * GRID_W + 6], 0);
        CHECK_EQ(o2.material, FIXED_ONE);
    }

    {
        // Dig with no wall in front: speed moves the organism.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {0, FIXED_ONE, 0, FIXED_ONE, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(to_int(o.x), 6);
        CHECK_EQ(o.material, 0);
    }

    {
        // dig=false into wall: stays, no material.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        w.buried[5 * GRID_W + 6] = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 1);
        CHECK_EQ(o.material, 0);
        CHECK_EQ(to_int(o.x), 5);
    }

    {
        // Dig at border: no cell outside.
        World w;
        clear_world(w);
        Organism o = make_org(GRID_W - 1, 5);
        o.heading = 0;
        fixed out[OUT] = {0, 0, 0, FIXED_ONE, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.material, 0);
        CHECK_EQ(to_int(o.x), GRID_W - 1);
    }

    {
        // Dig with full inventory: no dig, slide attempt, material unchanged.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        w.buried[5 * GRID_W + 6] = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        o.material = from_int(MAX_MATERIAL);
        fixed out[OUT] = {0, FIXED_ONE, 0, FIXED_ONE, 0};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 1);
        CHECK_EQ(w.buried[5 * GRID_W + 6], 1);
        CHECK_EQ(o.food_eaten, 0);
        CHECK_EQ(o.material, from_int(MAX_MATERIAL));
        CHECK_EQ(to_int(o.x), 5);
    }

    {
        // Dig + build on wall: dig wins.
        World w;
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        w.buried[5 * GRID_W + 6] = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        o.material = FIXED_ONE;
        fixed out[OUT] = {0, 0, 0, FIXED_ONE, FIXED_ONE};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(w.buried[5 * GRID_W + 6], 0);
        CHECK_EQ(o.food_eaten, 1);
        CHECK_EQ(o.material, from_int(2));
        CHECK_EQ(to_int(o.x), 5);
    }

    {
        // Eat visible food on current cell.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 5] = 5;
        w.food_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed before = o.energy;
        fixed out[OUT] = {0, from_float(-0.5f), FIXED_ONE, 0, 0};
        bool ate = organism_act(o, w, out, nullptr, 0);
        CHECK(ate);
        CHECK_EQ(w.food[5 * GRID_W + 5], 4);
        CHECK_EQ(w.food_count, 1);
        CHECK_EQ(o.food_eaten, 1);
        CHECK(o.energy > before);
        for (int k = 0; k < 4; ++k) (void)organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(w.food[5 * GRID_W + 5], 0);
        CHECK_EQ(o.food_eaten, 5);
        CHECK_EQ(w.food_count, 0);  // no instant respawn; plants must regrow/reseed
    }

    {
        // Eat on empty cell does nothing.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        fixed out[OUT] = {0, from_float(-0.5f), FIXED_ONE, 0, 0};
        bool ate = organism_act(o, w, out, nullptr, 0);
        CHECK(!ate);
        CHECK_EQ(o.food_eaten, 0);
    }

    {
        // Build success: heading east, empty cell, material 1; build skips movement.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        o.material = FIXED_ONE;
        fixed before = o.energy;
        fixed out[OUT] = {0, 0, 0, 0, FIXED_ONE};
        bool ate = organism_act(o, w, out, nullptr, 0);
        CHECK(!ate);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 1);
        CHECK_EQ(w.wall_count, 1);
        CHECK_EQ(o.material, 0);
        CHECK_EQ(o.energy, sub(before, add(BUILD_COST, ENERGY_PER_TICK)));
        CHECK_EQ(to_int(o.x), 5);
        CHECK_EQ(to_int(o.y), 5);
    }

    {
        // Build with empty inventory: moves instead.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, FIXED_ONE};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(o.material, 0);
        CHECK_EQ(to_int(o.x), 6);
    }

    {
        // Build on food: build ignored, moves in.
        World w;
        clear_world(w);
        w.food[5 * GRID_W + 6] = 3;
        w.food_count = 1;
        Organism o = make_org(5, 5);
        o.heading = 0;
        o.material = FIXED_ONE;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, FIXED_ONE};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(to_int(o.x), 6);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(w.food[5 * GRID_W + 6], 3);
        CHECK_EQ(o.material, FIXED_ONE);
    }

    {
        // Build into a cell occupied by another organism: no build, no move.
        World w;
        clear_world(w);
        Organism orgs[2];
        std::memset(orgs, 0, sizeof(orgs));
        orgs[0] = make_org(5, 5);
        orgs[0].material = FIXED_ONE;
        orgs[1] = make_org(6, 5);
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, FIXED_ONE};
        organism_act(orgs[0], w, out, orgs, 2);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(to_int(orgs[0].x), 5);
        CHECK_EQ(orgs[0].material, FIXED_ONE);
    }

    {
        // Build blocked at max_walls: moves instead.
        World w;
        clear_world(w);
        w.wall_count = max_walls();
        Organism o = make_org(5, 5);
        o.heading = 0;
        o.material = FIXED_ONE;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, FIXED_ONE};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(o.material, FIXED_ONE);
        CHECK_EQ(to_int(o.x), 6);
    }

    {
        // Build at border: no build, stays.
        World w;
        clear_world(w);
        Organism o = make_org(GRID_W - 1, 5);
        o.heading = 0;
        o.material = FIXED_ONE;
        fixed out[OUT] = {0, FIXED_ONE, 0, 0, FIXED_ONE};
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.material, FIXED_ONE);
        CHECK_EQ(to_int(o.x), GRID_W - 1);
    }

    {
        // Drop material: one block into death cell, two blocks, blocked by food/org/limit.
        World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.alive = false;
        o.material = FIXED_ONE;
        organism_drop_material(o, w, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 5], 1);
        CHECK_EQ(o.material, 0);
        CHECK_EQ(w.wall_count, 1);

        clear_world(w);
        Organism o2 = make_org(5, 5);
        o2.alive = false;
        o2.material = from_int(2);
        organism_drop_material(o2, w, nullptr, 0);
        int walls = 0;
        for (int i = 0; i < GRID_W * GRID_H; ++i) if (w.walls[i]) walls++;
        CHECK_EQ(walls, 2);
        CHECK_EQ(w.wall_count, 2);

        clear_world(w);
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (dx != 0 || dy != 0) w.walls[(5 + dy) * GRID_W + (5 + dx)] = 1;
        w.food[5 * GRID_W + 5] = 1;
        w.food_count = 1;
        int walls_before = wall_area_count(w);
        Organism o3 = make_org(5, 5);
        o3.alive = false;
        o3.material = from_int(2);
        organism_drop_material(o3, w, nullptr, 0);
        CHECK_EQ(wall_area_count(w), walls_before);
        CHECK_EQ(o3.material, 0);

        clear_world(w);
        w.food[5 * GRID_W + 5] = 2;
        w.food_count = 1;
        Organism o4 = make_org(5, 5);
        o4.alive = false;
        o4.material = FIXED_ONE;
        organism_drop_material(o4, w, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 5], 0);
        CHECK_EQ(w.wall_count, 1);

        clear_world(w);
        Organism orgs[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        orgs[1] = make_org(5, 5);
        Organism o5 = make_org(5, 5);
        o5.alive = false;
        o5.material = FIXED_ONE;
        organism_drop_material(o5, w, orgs, 2);
        CHECK_EQ(w.walls[5 * GRID_W + 5], 0);
        CHECK_EQ(w.wall_count, 1);

        clear_world(w);
        w.wall_count = max_walls();
        Organism o6 = make_org(5, 5);
        o6.alive = false;
        o6.material = FIXED_ONE;
        organism_drop_material(o6, w, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 5], 0);
        CHECK_EQ(w.wall_count, max_walls());
        CHECK_EQ(o6.material, 0);
    }

    {
        Rng rng;
        rng.seed(31337);
        Genome g;
        randomize_genome(g, rng);
        for (int i = 0; i < 500; ++i) mutate_genome(g, rng);
        CHECK(g.eta >= ETA_MIN && g.eta <= ETA_MAX);
        CHECK(g.decay >= DECAY_MIN && g.decay <= DECAY_MAX);
    }

    {
        fixed fitness[POP];
        for (int i = 0; i < POP; ++i) fitness[i] = from_int(i);
        Rng rng;
        rng.seed(55);
        int64_t sum = 0;
        bool valid = true;
        for (int t = 0; t < 1000; ++t) {
            int idx = tournament_select(fitness, TOURNAMENT_K, rng);
            if (idx < 0 || idx >= POP) valid = false;
            else sum += to_int(fitness[idx]);
        }
        CHECK(valid);
        CHECK(sum > 1000 * 155 / 10);
    }

    {
        Rng rng;
        rng.seed(2025);
        Genome genomes[POP];
        for (int i = 0; i < POP; ++i) randomize_genome(genomes[i], rng);
        Genome old[POP];
        for (int i = 0; i < POP; ++i) old[i] = genomes[i];
        fixed fitness[POP];
        for (int i = 0; i < POP; ++i) fitness[i] = from_int((i * 17 + 3) % 29);
        next_generation(genomes, fitness, rng);
        int order[POP];
        for (int i = 0; i < POP; ++i) order[i] = i;
        for (int i = 1; i < POP; ++i) {
            int key = order[i];
            int j = i - 1;
            while (j >= 0 && fitness[order[j]] < fitness[key]) { order[j + 1] = order[j]; --j; }
            order[j + 1] = key;
        }
        bool elite_ok = true;
        for (int e = 0; e < ELITE_COUNT; ++e) {
            if (!genomes_equal(genomes[e], old[order[e]])) elite_ok = false;
        }
        CHECK(elite_ok);
        bool valid = true;
        for (int i = 0; i < POP; ++i) if (!genome_valid(genomes[i])) valid = false;
        CHECK(valid);
    }

    {
        constexpr int TICKS = 100;
        constexpr int GENS = 200;
        Rng rng;
        rng.seed(987654321u);
        World w;
        Genome genomes[POP];
        Organism orgs[POP];
        int first10 = 0, last10 = 0;
        for (int gen = 0; gen < GENS; ++gen) {
            world_reset(w, 1234u + static_cast<uint32_t>(gen));
            for (int i = 0; i < POP; ++i) {
                organism_reset(orgs[i], w, rng, orgs, POP);
                if (gen == 0) randomize_genome(genomes[i], rng);
            }
            for (int t = 0; t < TICKS; ++t) {
                for (int i = 0; i < POP; ++i) {
                    if (!orgs[i].alive) continue;
                    fixed in[IN], out[OUT];
                    organism_sense(orgs[i], w, in);
                    forward(genomes[i], in, out);
                    organism_act(orgs[i], w, out, orgs, POP);
                }
                w.tick++;
            }
            fixed fitness[POP];
            int gen_food = 0;
            for (int i = 0; i < POP; ++i) {
                fitness[i] = from_int(orgs[i].food_eaten);
                gen_food += orgs[i].food_eaten;
            }
            if (gen < 10) first10 += gen_food;
            if (gen >= GENS - 10) last10 += gen_food;
            next_generation(genomes, fitness, rng);
        }
        double f10 = static_cast<double>(first10) / (10.0 * POP);
        double l10 = static_cast<double>(last10) / (10.0 * POP);
        std::printf("evolution: first10_avg=%.4f last10_avg=%.4f\n", f10, l10);
        CHECK(l10 > f10);
    }

    {
        // Same seed gives the same exploration/behaviour trajectory.
        struct Snap { fixed x, y; int16_t food; uint16_t events; uint8_t ticks; };
        auto run = [](uint32_t seed) -> Snap {
            Rng rng;
            rng.seed(seed);
            World w;
            world_reset(w, seed);
            Organism o{};
            organism_reset(o, w, rng, nullptr, 0);
            Genome g;
            randomize_genome(g, rng);
            for (int t = 0; t < 120; ++t) {
                fixed in[IN], out[OUT];
                organism_sense(o, w, in);
                forward(g, in, out);
                bool ate = organism_act(o, w, out, nullptr, 0);
                (void)step_reward(o, ate);
                w.tick++;
                if (!o.alive) break;
            }
            return {o.x, o.y, o.food_eaten, o.exploration_events, o.ticks_since_new_cell};
        };
        Snap a = run(777);
        Snap b = run(777);
        CHECK_EQ(a.x, b.x);
        CHECK_EQ(a.y, b.y);
        CHECK_EQ(a.food, b.food);
        CHECK_EQ(a.events, b.events);
        CHECK_EQ(a.ticks, b.ticks);
    }

    TEST_SUMMARY();
}
