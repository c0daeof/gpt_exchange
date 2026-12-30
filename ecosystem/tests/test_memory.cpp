#include "test_runner.h"
#include "../src/world.h"
#include "../src/organism.h"
#include "../src/genome.h"
#include "../src/brain.h"
#include "../src/plasticity.h"
#include "../src/rng.h"

#include <cstring>

static void clear_world(World& w) {
    for (int i = 0; i < GRID_W * GRID_H; ++i) {
        w.food[i] = 0; w.walls[i] = 0; w.buried[i] = 0;
    }
    std::memset(w.plants, 0, sizeof(w.plants));
    w.food_count = 0; w.food_units = 0; w.wall_count = 0;
    w.tick = 0; w.pop_count = 0; w.next_id = 1;
    w.plant_reseeds = 0; w.food_cells_grown = 0; w.food_units_consumed = 0;
}
static Organism make_org(int cx, int cy) {
    Organism o{};
    o.x = add(from_int(cx), FIXED_ONE / 2);
    o.y = add(from_int(cy), FIXED_ONE / 2);
    o.alive = true;
    o.energy = from_int(100);
    o.heading = 0;
    o.id = 1;
    return o;
}

int main() {
    init_trig_table();
    CHECK(IN == 78);
    CHECK(OUT == 13);
    CHECK(ACTION_OUT == 5);
    CHECK(MEMORY_CHANNELS == 8);
    CHECK(sizeof(Genome) == 11836);

    // 1) Initially all memory channels are zero (founders / fresh organisms).
    {
        static World w;
        clear_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(101);
        world_seed_population(w, orgs, genomes, rng, POP_MAX, 8);
        CHECK_EQ(w.pop_count, 8);
        bool all_zero = true;
        for (int i = 0; i < POP_MAX; ++i) {
            if (!orgs[i].alive) continue;
            for (int m = 0; m < MEMORY_CHANNELS; ++m) {
                if (orgs[i].memory[m] != 0) all_zero = false;
            }
        }
        CHECK(all_zero);
    }

    // 2) Sense exposes memory in inputs 70..77; forward consumes those inputs.
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        for (int m = 0; m < MEMORY_CHANNELS; ++m) {
            o.memory[m] = from_float(0.25f + 0.0625f * static_cast<float>(m));
        }
        fixed in[IN];
        organism_sense(o, w, in);
        for (int m = 0; m < MEMORY_CHANNELS; ++m) {
            CHECK_EQ(in[IN_MEMORY_BASE + m], o.memory[m]);
        }
        // Consume memory input 70 through a real forward_plastic pass.
        Genome g{};
        g.w1[IN_MEMORY_BASE * HID + 0] = FIXED_ONE;
        g.w2[0 * OUT + OUT_MEMORY_BASE + 0] = FIXED_ONE;
        init_plasticity(o, g);
        fixed out[OUT], h[HID];
        forward_plastic(o, g, in, out, h);
        fixed expect = in[IN_MEMORY_BASE]; // hidden ReLU positive, input > 0
        CHECK(o.memory[0] > 0);
        CHECK_EQ(out[OUT_MEMORY_BASE], expect);
    }

    // 3/4) Outputs 5..12 update memory after forward; next tick reads new value.
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        Genome g{};
        g.b1[0] = FIXED_ONE; // h[0] = 1
        g.b2[1] = -FIXED_ONE; // action speed = 0
        g.w2[0 * OUT + OUT_MEMORY_BASE + 0] = from_float(0.75f);
        init_plasticity(o, g);
        o.memory[0] = from_float(0.25f);
        fixed in[IN], out[OUT], h[HID];
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_MEMORY_BASE], from_float(0.25f));
        forward_plastic(o, g, in, out, h);
        // During forward / before act memory still holds old value.
        CHECK_EQ(o.memory[0], from_float(0.25f));
        CHECK(abs_fixed(sub(out[OUT_MEMORY_BASE], from_float(0.75f))) <= 2);
        organism_act(o, w, out, nullptr, 0);
        CHECK(abs_fixed(sub(o.memory[0], from_float(0.75f))) <= 2);
        // Next tick sense carries the newly written value.
        organism_sense(o, w, in);
        CHECK(abs_fixed(sub(in[IN_MEMORY_BASE], from_float(0.75f))) <= 2);
    }

    // 5) Memory writes are clamped to [-1, +1].
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        fixed out[OUT] = {};
        for (int k = 0; k < ACTION_OUT; ++k) out[k] = (k == 1) ? -FIXED_ONE : 0;
        o.memory[0] = from_float(0.5f);
        out[OUT_MEMORY_BASE + 0] = from_int(5);
        out[OUT_MEMORY_BASE + 1] = -from_int(5);
        out[OUT_MEMORY_BASE + 2] = FIXED_ONE;
        out[OUT_MEMORY_BASE + 3] = -FIXED_ONE;
        organism_act(o, w, out, nullptr, 0);
        CHECK_EQ(o.memory[0], FIXED_ONE);
        CHECK_EQ(o.memory[1], -FIXED_ONE);
        CHECK_EQ(o.memory[2], FIXED_ONE);
        CHECK_EQ(o.memory[3], -FIXED_ONE);
        fixed in[IN];
        Organism tmp = o;
        organism_sense(tmp, w, in);
        for (int m = 0; m < MEMORY_CHANNELS; ++m) {
            CHECK(in[IN_MEMORY_BASE + m] >= -FIXED_ONE && in[IN_MEMORY_BASE + m] <= FIXED_ONE);
        }
    }

    // 6) Memory is independent per organism.
    {
        static World w;
        clear_world(w);
        static Organism orgs[2];
        orgs[0] = make_org(5, 5);
        orgs[1] = make_org(6, 5);
        orgs[0].memory[0] = from_float(0.2f);
        orgs[1].memory[0] = from_float(-0.4f);
        fixed in0[IN], in1[IN];
        organism_sense(orgs[0], w, in0, orgs, 2);
        organism_sense(orgs[1], w, in1, orgs, 2);
        CHECK_EQ(in0[IN_MEMORY_BASE], from_float(0.2f));
        CHECK_EQ(in1[IN_MEMORY_BASE], from_float(-0.4f));
        fixed out[OUT] = {};
        out[1] = -FIXED_ONE;
        out[OUT_MEMORY_BASE + 0] = from_float(0.6f);
        organism_act(orgs[0], w, out, orgs, 2);
        CHECK_EQ(orgs[0].memory[0], from_float(0.6f));
        CHECK_EQ(orgs[1].memory[0], from_float(-0.4f));
    }

    // 7) Child memory is reset at birth; parent memory is not inherited/changed.
    {
        static World w;
        clear_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(202);
        Genome parent_genome;
        randomize_genome(parent_genome, rng);
        Organism parent = make_org(5, 5);
        parent.id = w.next_id++;
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        for (int m = 0; m < MEMORY_CHANNELS; ++m) parent.memory[m] = from_float(0.1f * (m + 1));
        orgs[0] = parent;
        w.pop_count = 1;
        bool ok = organism_try_reproduce(orgs[0], w, rng, parent_genome, orgs, genomes);
        CHECK(ok);
        int child = -1;
        for (int i = 0; i < POP_MAX; ++i) {
            if (orgs[i].alive && orgs[i].id != parent.id) child = i;
        }
        CHECK(child >= 0);
        if (child >= 0) {
            for (int m = 0; m < MEMORY_CHANNELS; ++m) {
                CHECK_EQ(orgs[child].memory[m], 0);
            }
        }
        for (int m = 0; m < MEMORY_CHANNELS; ++m) {
            CHECK_EQ(orgs[0].memory[m], from_float(0.1f * (m + 1)));
        }
    }

    // 8) organism_reset clears all memory channels.
    {
        static World w;
        clear_world(w);
        Rng rng; rng.seed(303);
        Organism o = make_org(5, 5);
        for (int m = 0; m < MEMORY_CHANNELS; ++m) o.memory[m] = from_float(0.2f * (m + 1));
        organism_reset(o, w, rng, nullptr, 0);
        for (int m = 0; m < MEMORY_CHANNELS; ++m) CHECK_EQ(o.memory[m], 0);
    }

    // 9) Reusing a dead slot for a child clears old memory (no leak).
    {
        static World w;
        clear_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(404);
        Genome parent_genome;
        randomize_genome(parent_genome, rng);
        Organism parent = make_org(5, 5);
        parent.id = w.next_id++;
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        orgs[0] = parent;
        // Dead-but-not-yet-reaped slot with stale memory.
        orgs[1].alive = false;
        orgs[1].id = 777;
        for (int m = 0; m < MEMORY_CHANNELS; ++m) orgs[1].memory[m] = from_float(0.33f);
        w.pop_count = 1;
        bool ok = organism_try_reproduce(orgs[0], w, rng, parent_genome, orgs, genomes);
        CHECK(ok);
        CHECK_EQ(orgs[1].alive, true);
        CHECK(orgs[1].id != 777);
        for (int m = 0; m < MEMORY_CHANNELS; ++m) CHECK_EQ(orgs[1].memory[m], 0);
    }

    // 10) Memory write outputs 5..12 do not act as actions; first 5 outputs keep semantics.
    {
        static World w;
        clear_world(w);
        Organism a = make_org(5, 5);
        Organism b = make_org(5, 5);
        a.heading = 0; b.heading = 0;
        a.energy = from_int(100); b.energy = from_int(100);
        fixed out_a[OUT] = {0, FIXED_ONE, 0, 0, 0};
        fixed out_b[OUT] = {0, FIXED_ONE, 0, 0, 0};
        for (int m = 0; m < MEMORY_CHANNELS; ++m) {
            out_b[OUT_MEMORY_BASE + m] = (m & 1) ? -FIXED_ONE : FIXED_ONE;
        }
        organism_act(a, w, out_a, nullptr, 0);
        organism_act(b, w, out_b, nullptr, 0);
        CHECK_EQ(to_int(a.x), to_int(b.x));
        CHECK_EQ(to_int(a.y), to_int(b.y));
        CHECK_EQ(to_int(b.x), 6);
        CHECK_EQ(a.energy, b.energy);
        CHECK_EQ(a.material, b.material);
        CHECK_EQ(a.last_action_result[ACTION_MOVE], b.last_action_result[ACTION_MOVE]);
        CHECK_EQ(b.last_action_result[ACTION_MOVE], 1);
        for (int m = 0; m < MEMORY_CHANNELS; ++m) {
            CHECK_EQ(a.memory[m], 0);
            CHECK_EQ(b.memory[m], (m & 1) ? -FIXED_ONE : FIXED_ONE);
        }

        // Nonzero memory outputs alone must not trigger eat/dig/build/move.
        clear_world(w);
        Organism c = make_org(5, 5);
        c.heading = 0;
        fixed out_c[OUT] = {};
        out_c[1] = -FIXED_ONE; // speed 0
        for (int m = 0; m < MEMORY_CHANNELS; ++m) out_c[OUT_MEMORY_BASE + m] = FIXED_ONE;
        organism_act(c, w, out_c, nullptr, 0);
        CHECK_EQ(to_int(c.x), 5);
        CHECK_EQ(to_int(c.y), 5);
        for (int a_i = 0; a_i < ACTION_COUNT; ++a_i) {
            CHECK_EQ(c.last_action_result[a_i], 0);
            CHECK_EQ(c.last_action_reason[a_i], 0);
        }
    }

    TEST_SUMMARY();
}
