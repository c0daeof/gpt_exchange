#include "test_runner.h"
#include "../src/world.h"
#include "../src/organism.h"
#include "../src/genome.h"
#include "../src/brain.h"
#include "../src/plasticity.h"
#include "../src/rng.h"

#include <cstring>

static void clean_world(World& w) {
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
    w.wall_count = 0;
    w.tick = 0;
    w.pop_count = 0;
    w.next_id = 1;
}

static int count_alive(const Organism* orgs) {
    int n = 0;
    for (int i = 0; i < POP_MAX; ++i) if (orgs[i].alive) n++;
    return n;
}

int main() {
    init_trig_table();
    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(11);
        randomize_genome(genomes[0], rng);
        Genome parent_genome = genomes[0];
        Organism& parent = orgs[0];
        std::memset(&parent, 0, sizeof(parent));
        parent.alive = true;
        parent.id = w.next_id++;
        parent.x = add(from_int(5), FIXED_ONE / 2);
        parent.y = add(from_int(5), FIXED_ONE / 2);
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        parent.hue = from_float(0.375f);
        parent.material = from_int(3);
        w.pop_count = 1;

        bool ok = organism_try_reproduce(parent, w, rng, parent_genome, orgs, genomes);
        CHECK(ok);
        CHECK_EQ(w.pop_count, 2);
        CHECK_EQ(parent.energy, sub(add(REPRO_THRESHOLD, from_int(10)), REPRO_COST));
        int child_slot = -1;
        for (int i = 0; i < POP_MAX; ++i) {
            if (i != 0 && orgs[i].alive) child_slot = i;
        }
        CHECK(child_slot >= 0);
        if (child_slot >= 0) {
            const Organism& child = orgs[child_slot];
            CHECK_EQ(child.age, 0u);
            CHECK_EQ(child.energy, REPRO_CHILD_ENERGY);
            CHECK_EQ(child.hue, parent.hue);
            CHECK_EQ(child.material, 0);
            CHECK(child.alive);
            int dx = to_int(child.x) - to_int(parent.x);
            int dy = to_int(child.y) - to_int(parent.y);
            CHECK(dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 && (dx != 0 || dy != 0));
        }
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(12);
        randomize_genome(genomes[0], rng);
        Organism parent{};
        parent.alive = true;
        parent.id = w.next_id++;
        parent.x = add(from_int(5), FIXED_ONE / 2);
        parent.y = add(from_int(5), FIXED_ONE / 2);
        parent.energy = sub(REPRO_THRESHOLD, from_int(1));
        orgs[0] = parent;
        w.pop_count = 1;
        fixed before = parent.energy;
        bool ok = organism_try_reproduce(orgs[0], w, rng, genomes[0], orgs, genomes);
        CHECK(!ok);
        CHECK_EQ(orgs[0].energy, before);
        CHECK_EQ(w.pop_count, 1);
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(13);
        randomize_genome(genomes[0], rng);
        Organism parent{};
        parent.alive = true;
        parent.id = w.next_id++;
        parent.x = add(from_int(5), FIXED_ONE / 2);
        parent.y = add(from_int(5), FIXED_ONE / 2);
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        orgs[0] = parent;
        w.pop_count = POP_MAX;
        bool ok = organism_try_reproduce(orgs[0], w, rng, genomes[0], orgs, genomes);
        CHECK(!ok);
        CHECK_EQ(w.pop_count, POP_MAX);
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(14);
        randomize_genome(genomes[0], rng);
        Organism parent{};
        parent.alive = true;
        parent.id = w.next_id++;
        parent.x = add(from_int(5), FIXED_ONE / 2);
        parent.y = add(from_int(5), FIXED_ONE / 2);
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        orgs[0] = parent;
        w.pop_count = 1;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                w.walls[(5 + dy) * GRID_W + (5 + dx)] = 1;
            }
        }
        fixed before = parent.energy;
        bool ok = organism_try_reproduce(orgs[0], w, rng, genomes[0], orgs, genomes);
        CHECK(!ok);
        CHECK_EQ(orgs[0].energy, before);
        CHECK_EQ(w.pop_count, 1);
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(15);
        randomize_genome(genomes[0], rng);
        Genome parent_genome = genomes[0];
        Organism parent{};
        parent.alive = true;
        parent.id = w.next_id++;
        parent.x = add(from_int(5), FIXED_ONE / 2);
        parent.y = add(from_int(5), FIXED_ONE / 2);
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        orgs[0] = parent;
        w.pop_count = 1;
        bool ok = organism_try_reproduce(orgs[0], w, rng, parent_genome, orgs, genomes);
        CHECK(ok);
        int slot = -1;
        for (int i = 0; i < POP_MAX; ++i) if (i != 0 && orgs[i].alive) slot = i;
        CHECK(slot >= 0);
        if (slot >= 0) {
            int diffs = 0;
            for (int j = 0; j < IN * HID; ++j) if (genomes[slot].w1[j] != parent_genome.w1[j]) diffs++;
            for (int j = 0; j < HID; ++j) if (genomes[slot].b1[j] != parent_genome.b1[j]) diffs++;
            for (int j = 0; j < HID * OUT; ++j) if (genomes[slot].w2[j] != parent_genome.w2[j]) diffs++;
            for (int j = 0; j < OUT; ++j) if (genomes[slot].b2[j] != parent_genome.b2[j]) diffs++;
            CHECK(diffs > 0);
            const int mutable_genes = IN * HID + HID + HID * OUT + OUT;
            CHECK(diffs < mutable_genes / 5);
        }
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        orgs[0].alive = true; orgs[0].id = w.next_id++;
        orgs[1].alive = false; orgs[1].id = 2;
        w.pop_count = 2;
        world_reap_dead(w, orgs, POP_MAX);
        CHECK_EQ(w.pop_count, 1);
        CHECK_EQ(orgs[1].id, 0);
        CHECK_EQ(orgs[0].id, 1);
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(16);
        w.pop_count = 0;
        world_seed_minimum(w, orgs, genomes, rng, POP_MAX);
        CHECK_EQ(w.pop_count, POP_MIN);
        CHECK_EQ(count_alive(orgs), POP_MIN);
        for (int i = 0; i < POP_MAX; ++i) {
            if (!orgs[i].alive) continue;
            CHECK(orgs[i].hue >= 0 && orgs[i].hue < FIXED_ONE);
        }
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(17);
        Organism o{};
        o.x = add(from_int(5), FIXED_ONE / 2);
        o.y = add(from_int(5), FIXED_ONE / 2);
        o.age = MAX_AGE / 2;
        o.energy = ENERGY_START;
        o.alive = true;
        o.prev_out[0] = FIXED_ONE;
        o.prev_out[1] = 0;
        o.prev_out[2] = -FIXED_ONE;
        o.prev_out[3] = from_float(0.25f);
        o.prev_out[4] = from_float(-0.75f);
        o.material = from_int(MAX_MATERIAL);
        fixed in[IN];
        organism_sense(o, w, in);
        fixed half = div(from_int(MAX_AGE / 2), from_int(MAX_AGE));
        CHECK(abs_fixed(sub(in[6], half)) <= 2);
        CHECK_EQ(in[34], FIXED_ONE);
        CHECK_EQ(in[35], 0);
        CHECK_EQ(in[36], -FIXED_ONE);
        CHECK_EQ(in[37], from_float(0.25f));
        CHECK_EQ(in[38], from_float(-0.75f));
        CHECK_EQ(in[39], FIXED_ONE);
    }

    {
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        Rng rng; rng.seed(161);
        world_seed_population(w, orgs, genomes, rng, POP_MAX, POP_INITIAL);
        CHECK_EQ(w.pop_count, POP_INITIAL);
        bool hues_ok = true;
        for (int i = 0; i < POP_INITIAL; ++i) {
            fixed expect = div(from_int(i), from_int(POP_INITIAL));
            if (abs_fixed(sub(orgs[i].hue, expect)) > 1) hues_ok = false;
        }
        CHECK(hues_ok);
        for (int i = 0; i < POP_INITIAL; ++i) {
            for (int j = i + 1; j < POP_INITIAL; ++j) {
                if (orgs[i].hue == orgs[j].hue) hues_ok = false;
            }
        }
        CHECK(hues_ok);
    }

    {
        constexpr int TICKS = 100000;
        constexpr int PERIODS = TICKS / GENERATION_PERIOD;
        Rng rng;
        rng.seed(987654321u);
        static Genome genomes[POP_MAX];
        static Organism orgs[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        World w;
        world_reset(w, 1000u);
        world_seed_population(w, orgs, genomes, rng, POP_MAX, POP_INITIAL);

        int min_pop = POP_MAX, max_pop = 0;
        int total_births = 0;
        int zero_birth_periods = 0;
        double first10_fit = 0, last10_fit = 0;
        int first_n = 0, last_n = 0;
        double avg_age_sum = 0;
        int age_samples = 0;
        unsigned char has_child[65536];
        std::memset(has_child, 0, sizeof(has_child));
        int period_births = 0;
        int period_builds = 0;
        double material_last10 = 0.0;
        int material_n = 0;
        double builds_last10 = 0.0;
        int builds_n = 0;
        double pop_last20 = 0.0;
        int pop_n = 0;

        for (uint32_t tick = 0; tick < TICKS; ++tick) {
            w.tick++;
            world_update_plants(w);
            int births = 0;
            for (int i = 0; i < POP_MAX; ++i) {
                if (!orgs[i].alive) continue;
                fixed in[IN], out[OUT], h[HID];
                organism_sense(orgs[i], w, in);
                forward_plastic(orgs[i], genomes[i], in, out, h);
                fixed mat_before = orgs[i].material;
                bool ate = organism_act(orgs[i], w, out, orgs, POP_MAX);
                if (orgs[i].material < mat_before) period_builds++;
                update_plasticity(orgs[i], genomes[i], step_reward(orgs[i], ate), h, out);
                if (!orgs[i].alive) continue;
                orgs[i].age++;
                if (ENABLE_AGE_DEATH && orgs[i].age >= MAX_AGE) {
                    orgs[i].alive = false;
                    orgs[i].death_tick = w.tick;
                    continue;
                }
                uint16_t pid = orgs[i].id;
                int before = w.pop_count;
                if (organism_try_reproduce(orgs[i], w, rng, genomes[i], orgs, genomes)) {
                    births++;
                    has_child[pid] = 1;
                    (void)before;
                }
            }
            world_reap_dead(w, orgs, POP_MAX);
            world_seed_minimum(w, orgs, genomes, rng, POP_MAX);
            period_births += births;
            if ((tick + 1) % GENERATION_PERIOD == 0) {
                int pop = w.pop_count;
                if (pop < min_pop) min_pop = pop;
                if (pop > max_pop) max_pop = pop;
                {
                    int pidx_period = static_cast<int>((tick + 1) / GENERATION_PERIOD) - 1;
                    if (pidx_period >= PERIODS - 20) { pop_last20 += pop; pop_n++; }
                }
                int period = static_cast<int>((tick + 1) / GENERATION_PERIOD) - 1;
                total_births += period_births;
                if (period_births == 0) zero_birth_periods++;
                period_births = 0;
                double sum_fit = 0, sum_age = 0, sum_mat = 0;
                int n = 0;
                for (int i = 0; i < POP_MAX; ++i) if (orgs[i].alive) {
                    sum_fit += orgs[i].food_eaten;
                    sum_age += orgs[i].age;
                    sum_mat += static_cast<double>(to_float(orgs[i].material));
                    n++;
                }
                if (n > 0) { sum_fit /= n; sum_age /= n; sum_mat /= n; }
                if (n > 0) { avg_age_sum += sum_age; age_samples++; }
                if (period >= PERIODS - 10) {
                    material_last10 += sum_mat; material_n++;
                    double avg_b = pop > 0 ? static_cast<double>(period_builds) / static_cast<double>(pop) : 0.0;
                    builds_last10 += avg_b; builds_n++;
                }
                period_builds = 0;
                if (period < 10) { first10_fit += sum_fit; first_n++; }
                if (period >= PERIODS - 10) { last10_fit += sum_fit; last_n++; }
            }
        }
        double f10 = first10_fit / (first_n > 0 ? first_n : 1);
        double l10 = last10_fit / (last_n > 0 ? last_n : 1);
        int reproducers = 0;
        for (int i = 0; i < 65536; ++i) if (has_child[i]) reproducers++;
        int created = static_cast<int>(w.next_id) - 1;
        double repro_frac = created > 0 ? static_cast<double>(reproducers) / created : 0.0;
        double mean_age = age_samples > 0 ? avg_age_sum / age_samples : 0.0;
        double mat10 = material_n > 0 ? material_last10 / material_n : 0.0;
        double bld10 = builds_n > 0 ? builds_last10 / builds_n : 0.0;
        double pop20 = pop_n > 0 ? pop_last20 / pop_n : 0.0;
        std::printf("model C 100k: pop min=%d max=%d avg_L20=%.1f births=%d zero_periods=%d/%d first10_fit=%.3f last10_fit=%.3f reproducers=%d/%d (%.1f%%) avg_age=%.1f avg_material_L10=%.3f avg_builds_L10=%.3f\n",
                    min_pop, max_pop, pop20, total_births, zero_birth_periods, PERIODS,
                    f10, l10, reproducers, created, 100.0 * repro_frac, mean_age, mat10, bld10);
        CHECK(min_pop > 0);
        CHECK(max_pop <= POP_MAX);
        CHECK(total_births > 0);
        CHECK(zero_birth_periods * 2 < PERIODS);
        CHECK(l10 > 0.0);
        CHECK(mean_age > 0.0);
        CHECK(mean_age < static_cast<double>(MAX_AGE));
        CHECK(repro_frac > 0.05);
        CHECK_EQ(w.pop_count, world_count_pop(orgs, POP_MAX));
        CHECK(repro_frac < 0.50);
    }


    {
        // Organism id allocation must skip zero at uint16_t wrap so that
        // world.pop_count stays consistent with the actual alive count.
        World w{};
        clean_world(w);
        static Organism orgs[POP_MAX];
        static Genome genomes[POP_MAX];
        std::memset(orgs, 0, sizeof(orgs));
        std::memset(genomes, 0, sizeof(genomes));
        Rng rng;
        rng.seed(777u);
        w.next_id = 65535;
        world_seed_minimum(w, orgs, genomes, rng, POP_MAX);
        CHECK_EQ(w.pop_count, POP_MIN);
        CHECK_EQ(w.pop_count, world_count_pop(orgs, POP_MAX));
        bool ids_ok = true;
        int victim = -1;
        for (int i = 0; i < POP_MAX; ++i) {
            if (!orgs[i].alive) continue;
            if (orgs[i].id == 0) ids_ok = false;
            if (victim < 0) victim = i;
        }
        CHECK(ids_ok);
        CHECK(victim >= 0);
        if (victim >= 0) {
            orgs[victim].alive = false;
            world_reap_dead(w, orgs, POP_MAX);
            CHECK_EQ(w.pop_count, world_count_pop(orgs, POP_MAX));
            CHECK_EQ(w.pop_count, POP_MIN - 1);
            w.next_id = 65535;
            world_seed_minimum(w, orgs, genomes, rng, POP_MAX);
            CHECK_EQ(w.pop_count, world_count_pop(orgs, POP_MAX));
            CHECK_EQ(w.pop_count, POP_MIN);
            for (int i = 0; i < POP_MAX; ++i) {
                if (orgs[i].alive && orgs[i].id == 0) ids_ok = false;
            }
            CHECK(ids_ok);
        }

        // Reproduction path at id wrap too.
        World w2{};
        clean_world(w2);
        std::memset(orgs, 0, sizeof(orgs));
        std::memset(genomes, 0, sizeof(genomes));
        rng.seed(778u);
        Genome parent_genome;
        randomize_genome(parent_genome, rng);
        Organism parent{};
        parent.alive = true;
        parent.id = 1;
        parent.x = add(from_int(5), FIXED_ONE / 2);
        parent.y = add(from_int(5), FIXED_ONE / 2);
        parent.energy = add(REPRO_THRESHOLD, from_int(10));
        orgs[0] = parent;
        w2.pop_count = 1;
        w2.next_id = 65535;
        bool ok = organism_try_reproduce(orgs[0], w2, rng, parent_genome, orgs, genomes);
        CHECK(ok);
        CHECK_EQ(w2.pop_count, 2);
        CHECK_EQ(w2.pop_count, world_count_pop(orgs, POP_MAX));
        int child = -1;
        for (int i = 1; i < POP_MAX; ++i) if (orgs[i].alive) { child = i; break; }
        CHECK(child >= 0);
        if (child >= 0) CHECK(orgs[child].id != 0);
    }

    TEST_SUMMARY();
}
