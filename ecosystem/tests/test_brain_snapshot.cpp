#include "test_runner.h"
#include "../src/sim_visual.h"
#include "../src/render.h"
#include "../src/brain.h"
#include "../src/plasticity.h"

#include <cstring>

template <typename T>
static bool arrays_zero(const T* a, int n) {
    for (int i = 0; i < n; ++i) if (a[i] != 0) return false;
    return true;
}

static bool same_snapshot_view(const RenderView& v, const BrainSnapshot& s) {
    for (int i = 0; i < VIEW_IN; ++i) {
        if (v.act_in[i] != to_float(s.input[i])) return false;
    }
    for (int i = 0; i < VIEW_HID; ++i) {
        if (v.act_h[i] != to_float(s.hidden[i])) return false;
    }
    for (int i = 0; i < VIEW_OUT; ++i) {
        if (v.act_out[i] != to_float(s.output[i])) return false;
    }
    for (int i = 0; i < VIEW_HID * VIEW_OUT; ++i) {
        if (v.w2[i] != to_float(s.w2_plastic[i])) return false;
    }
    return true;
}

static void setup_single_org(uint32_t seed) {
    sim_init(seed);
    SimState& s = sim_state();
    std::memset(s.orgs, 0, sizeof(s.orgs));
    std::memset(s.genomes, 0, sizeof(s.genomes));
    std::memset(s.brain_snaps, 0, sizeof(s.brain_snaps));
    std::memset(s.world.plants, 0, sizeof(s.world.plants));
    for (int i = 0; i < GRID_W * GRID_H; ++i) {
        s.world.food[i] = 0;
        s.world.walls[i] = 0;
        s.world.buried[i] = 0;
    }
    s.world.food_count = 0;
    s.world.food_units = 0;
    s.world.wall_count = 0;
    s.world.pop_count = 1;
    s.world.tick = 0;
    s.world.food_cells_grown = 0;
    s.world.food_units_consumed = 0;
    s.world.plant_reseeds = 0;
    s.selected_idx = -1;
    s.best_idx = -1;
    s.ticks = 0;
    s.last_act_idx = -1;
    s.last_act_tick = 0;
    s.last_act_valid = 0;

    Rng rng;
    rng.seed(seed ^ 0x55AAu);
    Organism& o = s.orgs[0];
    organism_reset(o, s.world, rng, nullptr, 0);
    randomize_genome(s.genomes[0], rng);
    s.genomes[0].eta = ETA_MAX;
    init_plasticity(o, s.genomes[0]);
    o.id = 42;
    o.alive = true;
    o.x = add(from_int(10), FIXED_ONE / 2);
    o.y = add(from_int(10), FIXED_ONE / 2);
    o.heading = from_float(0.125f);
    o.energy = from_int(80);
    o.age = 7;
    o.food_eaten = 2;
    // Local food to make the sensor snapshot non-trivial.
    s.world.food[10 * GRID_W + 12] = 5;
    s.world.food_count = 1;
    s.world.food_units = 5;
}

int main() {
    init_trig_table();

    {
        // 1-3: snapshot created after sense+forward, matches exact data,
        // with correct organism_id and tick.
        setup_single_org(12345u);
        SimState& s = sim_state();
        static Organism pre_o;
        static Genome pre_g;
        static World pre_w;
        pre_o = s.orgs[0];
        pre_g = s.genomes[0];
        pre_w = s.world;

        sim_advance_tick();
        const BrainSnapshot& snap = s.brain_snaps[0];
        CHECK_EQ(snap.valid, 1);
        CHECK_EQ(snap.organism_id, 42);
        CHECK_EQ(snap.tick, 1u);
        CHECK_EQ(s.world.tick, 1);
        CHECK_EQ(snap.tick, static_cast<uint32_t>(s.world.tick));

        Organism calc = pre_o;
        fixed exp_in[IN], exp_out[OUT], exp_h[HID];
        organism_sense(calc, pre_w, exp_in);
        forward_plastic(calc, pre_g, exp_in, exp_out, exp_h);
        bool in_ok = true, h_ok = true, out_ok = true;
        for (int i = 0; i < IN; ++i) if (snap.input[i] != exp_in[i]) in_ok = false;
        for (int i = 0; i < HID; ++i) if (snap.hidden[i] != exp_h[i]) h_ok = false;
        for (int i = 0; i < OUT; ++i) if (snap.output[i] != exp_out[i]) out_ok = false;
        CHECK(in_ok);
        CHECK(h_ok);
        CHECK(out_ok);
        // 10.2: snapshot weights equal weights used by forward_plastic
        // (pre-act/pre-update_plasticity), while current weights changed.
        bool snap_w_ok = true;
        for (int i = 0; i < HID * OUT; ++i) {
            if (snap.w2_plastic[i] != pre_o.w2_plastic[i]) snap_w_ok = false;
        }
        CHECK(snap_w_ok);
        bool current_changed = false;
        for (int i = 0; i < HID * OUT; ++i) {
            if (s.orgs[0].w2_plastic[i] != snap.w2_plastic[i]) current_changed = true;
        }
        CHECK(current_changed);
        const RenderView& v0 = render_view();
        if (s.selected_idx >= 0 || s.best_idx == 0) {
            if (v0.brain_snapshot_valid) CHECK(same_snapshot_view(v0, snap));
        }
    }

    {
        // 4: selection loads the organism's last snapshot, switching
        // organisms immediately loads their own latest snapshot.
        sim_init(777u);
        SimState& s = sim_state();
        sim_advance_tick();
        sim_advance_tick();
        int a = -1, b = -1;
        for (int i = 0; i < POP_MAX; ++i) {
            if (!s.orgs[i].alive) continue;
            if (!s.brain_snaps[i].valid || s.brain_snaps[i].organism_id != s.orgs[i].id) continue;
            if (a < 0) a = i;
            else if (b < 0) {
                int ax = to_int(s.orgs[a].x), ay = to_int(s.orgs[a].y);
                int bx = to_int(s.orgs[i].x), by = to_int(s.orgs[i].y);
                if (ax != bx || ay != by) { b = i; break; }
            }
        }
        CHECK(a >= 0);
        CHECK(b >= 0);
        if (a >= 0 && b >= 0) {
            sim_select_cell(to_int(s.orgs[a].x), to_int(s.orgs[a].y));
            CHECK_EQ(s.selected_idx, a);
            CHECK_EQ(s.last_act_idx, a);
            CHECK_EQ(s.last_act_valid, 1);
            CHECK_EQ(s.last_act_tick, s.brain_snaps[a].tick);
            bool match_a = true;
            for (int i = 0; i < IN; ++i) if (s.last_in[i] != s.brain_snaps[a].input[i]) match_a = false;
            for (int i = 0; i < HID; ++i) if (s.last_h[i] != s.brain_snaps[a].hidden[i]) match_a = false;
            for (int i = 0; i < OUT; ++i) if (s.last_out[i] != s.brain_snaps[a].output[i]) match_a = false;
            CHECK(match_a);
            const RenderView& va = render_view();
            CHECK(va.brain_snapshot_valid);
            CHECK_EQ(va.brain_snapshot_tick, s.brain_snaps[a].tick);
            CHECK(same_snapshot_view(va, s.brain_snaps[a]));

            // Switch without advancing simulation.
            sim_select_cell(to_int(s.orgs[b].x), to_int(s.orgs[b].y));
            CHECK_EQ(s.selected_idx, b);
            CHECK_EQ(s.last_act_idx, b);
            CHECK_EQ(s.last_act_valid, 1);
            bool match_b = true;
            for (int i = 0; i < IN; ++i) if (s.last_in[i] != s.brain_snaps[b].input[i]) match_b = false;
            for (int i = 0; i < HID; ++i) if (s.last_h[i] != s.brain_snaps[b].hidden[i]) match_b = false;
            for (int i = 0; i < OUT; ++i) if (s.last_out[i] != s.brain_snaps[b].output[i]) match_b = false;
            CHECK(match_b);
            const RenderView& vb = render_view();
            CHECK(vb.brain_snapshot_valid);
            CHECK(same_snapshot_view(vb, s.brain_snaps[b]));

            // Clearing selection falls back to best snapshot if available/valid.
            sim_select_clear();
            CHECK_EQ(s.selected_idx, -1);
            if (s.best_idx >= 0 && s.orgs[s.best_idx].alive &&
                s.brain_snaps[s.best_idx].valid &&
                s.brain_snaps[s.best_idx].organism_id == s.orgs[s.best_idx].id) {
                CHECK_EQ(s.last_act_idx, s.best_idx);
                CHECK_EQ(s.last_act_valid, 1);
            } else {
                CHECK_EQ(s.last_act_valid, 0);
            }
        }
    }

    {
        // 5: old snapshot in a reused slot must not be shown for new organism.
        sim_init(321u);
        SimState& s = sim_state();
        std::memset(s.orgs, 0, sizeof(s.orgs));
        std::memset(s.genomes, 0, sizeof(s.genomes));
        s.selected_idx = -1;
        s.best_idx = -1;
        s.last_act_idx = -1;
        s.last_act_valid = 0;
        BrainSnapshot& old = s.brain_snaps[0];
        old.valid = 1;
        old.organism_id = 111;
        old.tick = 9;
        for (int i = 0; i < IN; ++i) old.input[i] = from_int(5);
        for (int i = 0; i < HID; ++i) old.hidden[i] = from_int(5);
        for (int i = 0; i < OUT; ++i) old.output[i] = from_int(5);

        Organism& fresh = s.orgs[0];
        fresh.alive = true;
        fresh.id = 222;
        fresh.x = add(from_int(10), FIXED_ONE / 2);
        fresh.y = add(from_int(10), FIXED_ONE / 2);
        fresh.energy = from_int(100);
        sim_select_cell(10, 10);
        CHECK_EQ(s.selected_idx, 0);
        CHECK_EQ(s.last_act_idx, -1);
        CHECK_EQ(s.last_act_valid, 0);
        CHECK(arrays_zero(s.last_in, IN));
        CHECK(arrays_zero(s.last_h, HID));
        CHECK(arrays_zero(s.last_out, OUT));
        const RenderView& v = render_view();
        CHECK_EQ(v.brain_id, 222);
        CHECK(!v.brain_snapshot_valid);
        CHECK_EQ(v.brain_snapshot_tick, 0u);
        CHECK(arrays_zero(v.act_in, VIEW_IN));
        CHECK(arrays_zero(v.act_h, VIEW_HID));
        CHECK(arrays_zero(v.act_out, VIEW_OUT));
    }

    {
        // 6: no snapshot yet (before first decision) -> Brain cleared.
        sim_init(555u);
        SimState& s = sim_state();
        int first = -1;
        for (int i = 0; i < POP_MAX; ++i) {
            if (s.orgs[i].alive) { first = i; break; }
        }
        CHECK(first >= 0);
        if (first >= 0) {
            for (int i = 0; i < POP_MAX; ++i) {
                CHECK_EQ(s.brain_snaps[i].valid, 0);
            }
            sim_select_cell(to_int(s.orgs[first].x), to_int(s.orgs[first].y));
            CHECK_EQ(s.selected_idx, first);
            CHECK_EQ(s.last_act_valid, 0);
            CHECK_EQ(s.last_act_idx, -1);
            CHECK(arrays_zero(s.last_in, IN));
            CHECK(arrays_zero(s.last_h, HID));
            CHECK(arrays_zero(s.last_out, OUT));
            const RenderView& v = render_view();
            CHECK(!v.brain_snapshot_valid);
            CHECK(arrays_zero(v.act_in, VIEW_IN));
            CHECK(arrays_zero(v.act_h, VIEW_HID));
            CHECK(arrays_zero(v.act_out, VIEW_OUT));
        }
    }

    {
        // 7: repeated RenderView/snapshot reads do not mutate simulation state.
        sim_init(888u);
        SimState& s = sim_state();
        for (int t = 0; t < 20; ++t) sim_advance_tick();
        static SimState before;
        std::memcpy(&before, &s, sizeof(SimState));
        for (int r = 0; r < 10; ++r) {
            const RenderView& v = render_view();
            volatile float sink = 0.0f;
            for (int i = 0; i < VIEW_IN; ++i) sink += v.act_in[i];
            for (int i = 0; i < VIEW_HID; ++i) sink += v.act_h[i];
            for (int i = 0; i < VIEW_OUT; ++i) sink += v.act_out[i];
            (void)sink;
        }
        CHECK(std::memcmp(&before, &s, sizeof(SimState)) == 0);
    }

    {
        // 8: selection change/read does not recompute sensors or network:
        // world, organisms (incl. food memory), genomes, snapshots, RNG,
        // ticks remain byte-identical; only view selection fields change.
        sim_init(999u);
        SimState& s = sim_state();
        for (int t = 0; t < 12; ++t) sim_advance_tick();
        static World w_before;
        static Organism orgs_before[POP_MAX];
        static Genome genomes_before[POP_MAX];
        static BrainSnapshot snaps_before[POP_MAX];
        static Rng rng_before;
        w_before = s.world;
        std::memcpy(orgs_before, s.orgs, sizeof(orgs_before));
        std::memcpy(genomes_before, s.genomes, sizeof(genomes_before));
        std::memcpy(snaps_before, s.brain_snaps, sizeof(snaps_before));
        rng_before = s.rng;
        uint32_t ticks_before = s.ticks;

        // Select a different living organism if possible.
        int target = -1;
        for (int i = 0; i < POP_MAX; ++i) {
            if (s.orgs[i].alive && i != s.selected_idx) { target = i; break; }
        }
        if (target >= 0) {
            sim_select_cell(to_int(s.orgs[target].x), to_int(s.orgs[target].y));
        }
        (void)render_view();
        (void)render_view();
        sim_select_clear();
        (void)render_view();

        CHECK(std::memcmp(&w_before, &s.world, sizeof(World)) == 0);
        CHECK(std::memcmp(orgs_before, s.orgs, sizeof(orgs_before)) == 0);
        CHECK(std::memcmp(genomes_before, s.genomes, sizeof(genomes_before)) == 0);
        CHECK(std::memcmp(snaps_before, s.brain_snaps, sizeof(snaps_before)) == 0);
        CHECK(std::memcmp(&rng_before, &s.rng, sizeof(Rng)) == 0);
        CHECK_EQ(s.ticks, ticks_before);

        // Also inspect eaten food memory of selected organism is unchanged.
        for (int i = 0; i < POP_MAX; ++i) {
            CHECK_EQ(s.orgs[i].food_mem_valid, orgs_before[i].food_mem_valid);
            CHECK_EQ(s.orgs[i].food_mem_x, orgs_before[i].food_mem_x);
            CHECK_EQ(s.orgs[i].food_mem_y, orgs_before[i].food_mem_y);
        }
    }

    {
        // Same seed/action sequence yields identical snapshots.
        sim_init(2026u);
        for (int t = 0; t < 5; ++t) sim_advance_tick();
        static BrainSnapshot snaps_a[POP_MAX];
        std::memcpy(snaps_a, sim_state().brain_snaps, sizeof(snaps_a));
        sim_init(2026u);
        for (int t = 0; t < 5; ++t) sim_advance_tick();
        CHECK(std::memcmp(snaps_a, sim_state().brain_snaps, sizeof(snaps_a)) == 0);
    }

    {
        // 10.2: death invalidates snapshot; a seeded organism in the same
        // slot has no snapshot until its first decision.
        setup_single_org(4242u);
        SimState& s = sim_state();
        s.orgs[0].energy = from_float(0.001f); // dies during act
        sim_advance_tick();
        CHECK(!s.brain_snaps[0].valid);
        int seeded = -1;
        for (int i = 0; i < POP_MAX; ++i) {
            if (s.orgs[i].alive) { seeded = i; break; }
        }
        CHECK(seeded >= 0);
        if (seeded >= 0) {
            CHECK(!s.brain_snaps[seeded].valid);
            sim_select_cell(to_int(s.orgs[seeded].x), to_int(s.orgs[seeded].y));
            if (s.selected_idx == seeded) {
                CHECK_EQ(s.last_act_valid, 0);
                const RenderView& v = render_view();
                CHECK(!v.brain_snapshot_valid);
                CHECK(arrays_zero(v.act_in, VIEW_IN));
            }
        }
    }

    {
        // 10.3 experiment: MAX_AGE no longer kills; age keeps growing and
        // snapshot stays valid while energy is sufficient.
        setup_single_org(4343u);
        SimState& s = sim_state();
        s.orgs[0].age = MAX_AGE - 1;
        s.orgs[0].energy = from_int(80);
        sim_advance_tick();
        CHECK(s.orgs[0].alive);
        CHECK(s.orgs[0].age >= MAX_AGE);
        CHECK(s.brain_snaps[0].valid);
        CHECK_EQ(s.brain_snaps[0].organism_id, 42);
        CHECK_EQ(s.brain_snaps[0].tick, 1u);
    }

    {
        // 10.2: reproduction into a reused slot clears old snapshot; child
        // in a lower slot has no decision this tick -> no snapshot.
        sim_init(4321u);
        SimState& s = sim_state();
        std::memset(s.orgs, 0, sizeof(s.orgs));
        std::memset(s.genomes, 0, sizeof(s.genomes));
        std::memset(s.brain_snaps, 0, sizeof(s.brain_snaps));
        std::memset(s.world.plants, 0, sizeof(s.world.plants));
        for (int i = 0; i < GRID_W * GRID_H; ++i) {
            s.world.food[i] = 0;
            s.world.walls[i] = 0;
            s.world.buried[i] = 0;
        }
        s.world.food_count = 0;
        s.world.food_units = 0;
        s.world.wall_count = 0;
        s.world.tick = 0;
        s.world.next_id = 500;
        s.world.pop_count = 1;
        s.ticks = 0;
        s.selected_idx = -1;
        s.best_idx = -1;
        s.last_act_valid = 0;
        s.last_act_idx = -1;
        BrainSnapshot& old = s.brain_snaps[0];
        old.valid = 1;
        old.organism_id = 111;
        old.tick = 9;
        for (int i = 0; i < IN; ++i) old.input[i] = from_int(7);
        for (int i = 0; i < HID; ++i) old.hidden[i] = from_int(7);
        for (int i = 0; i < OUT; ++i) old.output[i] = from_int(7);
        for (int i = 0; i < HID * OUT; ++i) old.w2_plastic[i] = from_int(7);

        Rng rng;
        rng.seed(555u);
        Organism parent{};
        parent.alive = true;
        parent.id = 222;
        parent.x = add(from_int(20), FIXED_ONE / 2);
        parent.y = add(from_int(20), FIXED_ONE / 2);
        parent.energy = add(REPRO_THRESHOLD, from_int(40));
        parent.heading = 0;
        randomize_genome(s.genomes[5], rng);
        init_plasticity(parent, s.genomes[5]);
        s.orgs[5] = parent;

        sim_advance_tick();
        CHECK(s.orgs[0].alive);
        if (s.orgs[0].alive) CHECK(s.orgs[0].id != 111);
        // Old snapshot must be gone (not merely id-mismatched).
        CHECK(!s.brain_snaps[0].valid);
        bool old_bytes_cleared = true;
        for (int i = 0; i < IN; ++i) if (s.brain_snaps[0].input[i] != 0) old_bytes_cleared = false;
        for (int i = 0; i < HID * OUT; ++i) if (s.brain_snaps[0].w2_plastic[i] != 0) old_bytes_cleared = false;
        CHECK(old_bytes_cleared);
        if (s.orgs[0].alive) {
            sim_select_cell(to_int(s.orgs[0].x), to_int(s.orgs[0].y));
            if (s.selected_idx == 0) {
                CHECK_EQ(s.last_act_valid, 0);
                CHECK_EQ(s.last_act_idx, -1);
                const RenderView& v = render_view();
                CHECK(!v.brain_snapshot_valid);
                CHECK(arrays_zero(v.act_in, VIEW_IN));
                CHECK(arrays_zero(v.w2, VIEW_HID * VIEW_OUT));
            }
        }
    }

    TEST_SUMMARY();
}
