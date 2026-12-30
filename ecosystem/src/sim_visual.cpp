#include "sim_visual.h"
#include "render.h"
#include "brain.h"
#include "plasticity.h"

#include <cstring>

static SimState g_sim;

SimState& sim_state() {
    return g_sim;
}

static void clear_brain_snapshot(int slot) {
    if (slot < 0 || slot >= POP_MAX) return;
    std::memset(&g_sim.brain_snaps[slot], 0, sizeof(BrainSnapshot));
}

static void reset_best_trail() {
    g_sim.trail_best_count = 0;
    g_sim.trail_best_head = 0;
}

static void reset_sel_trail() {
    g_sim.trail_sel_count = 0;
    g_sim.trail_sel_head = 0;
}

static void push_best_trail() {
    int b = g_sim.best_idx;
    if (b < 0 || b >= POP_MAX || !g_sim.orgs[b].alive) return;
    g_sim.trail_best_x[g_sim.trail_best_head] = static_cast<int16_t>(to_int(g_sim.orgs[b].x));
    g_sim.trail_best_y[g_sim.trail_best_head] = static_cast<int16_t>(to_int(g_sim.orgs[b].y));
    g_sim.trail_best_head = (g_sim.trail_best_head + 1) % TRAIL_LEN;
    if (g_sim.trail_best_count < TRAIL_LEN) g_sim.trail_best_count++;
}

static void push_sel_trail() {
    int s = g_sim.selected_idx;
    if (s < 0 || s >= POP_MAX || !g_sim.orgs[s].alive) return;
    g_sim.trail_sel_x[g_sim.trail_sel_head] = static_cast<int16_t>(to_int(g_sim.orgs[s].x));
    g_sim.trail_sel_y[g_sim.trail_sel_head] = static_cast<int16_t>(to_int(g_sim.orgs[s].y));
    g_sim.trail_sel_head = (g_sim.trail_sel_head + 1) % TRAIL_LEN;
    if (g_sim.trail_sel_count < TRAIL_LEN) g_sim.trail_sel_count++;
}

static void update_best() {
    int cand = -1;
    int cand_food = -1;
    for (int i = 0; i < POP_MAX; ++i) {
        if (!g_sim.orgs[i].alive) continue;
        if (cand < 0 || g_sim.orgs[i].food_eaten > cand_food) {
            cand = i;
            cand_food = g_sim.orgs[i].food_eaten;
        }
    }
    if (g_sim.best_idx >= 0 && g_sim.best_idx < POP_MAX && g_sim.orgs[g_sim.best_idx].alive) {
        int old_food = g_sim.orgs[g_sim.best_idx].food_eaten;
        if (old_food < cand_food) {
            g_sim.best_idx = cand;
            reset_best_trail();
        }
    } else if (cand >= 0) {
        g_sim.best_idx = cand;
        reset_best_trail();
    } else {
        g_sim.best_idx = -1;
    }
}

static void clear_activation_view() {
    for (int i = 0; i < IN; ++i) g_sim.last_in[i] = 0;
    for (int i = 0; i < HID; ++i) g_sim.last_h[i] = 0;
    for (int i = 0; i < OUT; ++i) g_sim.last_out[i] = 0;
    g_sim.last_act_idx = -1;
    g_sim.last_act_tick = 0;
    g_sim.last_act_valid = 0;
}

// Read-only: loads the snapshot saved during the last decision. Never calls
// organism_sense()/forward* and never mutates organisms or world.
static void update_activations() {
    int idx = g_sim.selected_idx >= 0 ? g_sim.selected_idx : g_sim.best_idx;
    if (idx < 0 || idx >= POP_MAX || !g_sim.orgs[idx].alive) {
        clear_activation_view();
        return;
    }
    const BrainSnapshot& snap = g_sim.brain_snaps[idx];
    if (!snap.valid || snap.organism_id != g_sim.orgs[idx].id) {
        clear_activation_view();
        return;
    }
    for (int i = 0; i < IN; ++i) g_sim.last_in[i] = snap.input[i];
    for (int i = 0; i < HID; ++i) g_sim.last_h[i] = snap.hidden[i];
    for (int i = 0; i < OUT; ++i) g_sim.last_out[i] = snap.output[i];
    g_sim.last_act_idx = idx;
    g_sim.last_act_tick = snap.tick;
    g_sim.last_act_valid = 1;
}

static void flush_period() {
    int pop = g_sim.world.pop_count;
    fixed sum_fit = 0, sum_mat = 0, sum_eta = 0, sum_decay = 0;
    int max_fit = 0;
    int n = 0;
    for (int i = 0; i < POP_MAX; ++i) {
        if (!g_sim.orgs[i].alive) continue;
        sum_fit = add(sum_fit, from_int(g_sim.orgs[i].food_eaten));
        if (g_sim.orgs[i].food_eaten > max_fit) max_fit = g_sim.orgs[i].food_eaten;
        sum_mat = add(sum_mat, g_sim.orgs[i].material);
        sum_eta = add(sum_eta, g_sim.genomes[i].eta);
        sum_decay = add(sum_decay, g_sim.genomes[i].decay);
        n++;
    }
    fixed avg_fit = n > 0 ? div(sum_fit, from_int(n)) : 0;
    fixed avg_mat = n > 0 ? div(sum_mat, from_int(n)) : 0;
    fixed avg_eta = n > 0 ? div(sum_eta, from_int(n)) : 0;
    fixed avg_decay = n > 0 ? div(sum_decay, from_int(n)) : 0;
    fixed avg_builds = div(from_int(g_sim.period_builds), from_int(pop > 0 ? pop : 1));
    fixed avg_lifetime_fit = g_sim.period_lifetime_deaths > 0
        ? div(g_sim.period_lifetime_sum, from_int(g_sim.period_lifetime_deaths))
        : 0;
    fixed sat_turn_pct = g_sim.period_ticks > 0
        ? mul(div(from_int(g_sim.period_turn_sat), from_int(g_sim.period_ticks)), from_int(100))
        : 0;
    fixed speed_zero_pct = g_sim.period_ticks > 0
        ? mul(div(from_int(g_sim.period_speed_zero), from_int(g_sim.period_ticks)), from_int(100))
        : 0;
    fixed eat_trig_pct = g_sim.period_ticks > 0
        ? mul(div(from_int(g_sim.period_eat_trig), from_int(g_sim.period_ticks)), from_int(100))
        : 0;
    fixed at_food_pct = g_sim.period_ticks > 0
        ? mul(div(from_int(g_sim.period_at_food), from_int(g_sim.period_ticks)), from_int(100))
        : 0;
    fixed avg_age_death = g_sim.period_lifetime_deaths > 0
        ? div(from_int(g_sim.period_age_death_sum), from_int(g_sim.period_lifetime_deaths))
        : 0;
    fixed stuck_pct = g_sim.period_ticks > 0
        ? mul(div(from_int(g_sim.period_stuck), from_int(g_sim.period_ticks)), from_int(100))
        : 0;
    g_sim.hist_avg_fit[g_sim.hist_idx] = avg_fit;
    g_sim.hist_max_fit[g_sim.hist_idx] = from_int(max_fit);
    g_sim.hist_idx = (g_sim.hist_idx + 1) % PANEL_HIST;
    g_sim.avg_eta = avg_eta;
    g_sim.avg_decay = avg_decay;
    g_sim.last_avg_fit = avg_fit;
    g_sim.last_avg_material = avg_mat;
    g_sim.last_avg_builds = avg_builds;
    g_sim.last_avg_lifetime_fit = avg_lifetime_fit;
    g_sim.last_sat_turn_pct = sat_turn_pct;
    g_sim.last_speed_zero_pct = speed_zero_pct;
    g_sim.last_eat_trig_pct = eat_trig_pct;
    g_sim.last_at_food_pct = at_food_pct;
    g_sim.last_avg_age_death = avg_age_death;
    g_sim.last_stuck_pct = stuck_pct;
    g_sim.last_births = g_sim.period_births;
    g_sim.last_deaths = g_sim.period_deaths;
    g_sim.period++;
    g_sim.period_births = 0;
    g_sim.period_deaths = 0;
    g_sim.period_builds = 0;
    g_sim.period_lifetime_sum = 0;
    g_sim.period_lifetime_deaths = 0;
    g_sim.period_ticks = 0;
    g_sim.period_turn_sat = 0;
    g_sim.period_speed_zero = 0;
    g_sim.period_eat_trig = 0;
    g_sim.period_at_food = 0;
    g_sim.period_age_death_sum = 0;
    g_sim.period_stuck = 0;
}

void sim_init(uint32_t seed) {
    init_trig_table();
    std::memset(&g_sim, 0, sizeof(g_sim));
    g_sim.seed = seed;
    g_sim.rng.seed(seed);
    world_reset(g_sim.world, seed);
    world_seed_population(g_sim.world, g_sim.orgs, g_sim.genomes, g_sim.rng, POP_MAX, POP_INITIAL);
    g_sim.period = 0;
    g_sim.ticks = 0;
    g_sim.selected_idx = -1;
    g_sim.best_idx = -1;
    g_sim.last_act_idx = -1;
    reset_best_trail();
    reset_sel_trail();
}

void sim_advance_tick() {
    g_sim.world.tick++;
    world_update_plants(g_sim.world);

    int births = 0;
    int deaths = 0;
    int builds = 0;
    for (int i = 0; i < POP_MAX; ++i) {
        if (!g_sim.orgs[i].alive) continue;
        fixed in[IN], out[OUT], h[HID];
        organism_sense(g_sim.orgs[i], g_sim.world, in, g_sim.orgs, POP_MAX);
        forward_plastic(g_sim.orgs[i], g_sim.genomes[i], in, out, h);
        {
            BrainSnapshot& snap = g_sim.brain_snaps[i];
            for (int k = 0; k < IN; ++k) snap.input[k] = in[k];
            for (int k = 0; k < HID; ++k) snap.hidden[k] = h[k];
            for (int k = 0; k < OUT; ++k) snap.output[k] = out[k];
            for (int k = 0; k < HID * OUT; ++k) snap.w2_plastic[k] = g_sim.orgs[i].w2_plastic[k];
            snap.organism_id = g_sim.orgs[i].id;
            snap.tick = g_sim.world.tick;
            snap.valid = 1;
        }
        fixed mat_before = g_sim.orgs[i].material;
        fixed old_x = g_sim.orgs[i].x;
        fixed old_y = g_sim.orgs[i].y;
        g_sim.period_ticks++;
        {
            fixed turn = clamp_fixed(mul(out[0], TURN_SCALE),
                                     -MAX_TURN_PER_TICK, MAX_TURN_PER_TICK);
            if (abs_fixed(turn) >= MAX_TURN_PER_TICK) g_sim.period_turn_sat++;
            fixed speed = clamp_fixed(add(out[1], SPEED_BIAS), 0, FIXED_ONE);
            if (speed == 0) g_sim.period_speed_zero++;
            if (out[2] > EAT_THRESHOLD) g_sim.period_eat_trig++;
            int ocx = to_int(g_sim.orgs[i].x);
            int ocy = to_int(g_sim.orgs[i].y);
            if (ocx >= 0 && ocx < GRID_W && ocy >= 0 && ocy < GRID_H) {
                if (g_sim.world.food[ocy * GRID_W + ocx] > 0) g_sim.period_at_food++;
            }
        }
        bool ate = organism_act(g_sim.orgs[i], g_sim.world, out, g_sim.orgs, POP_MAX);
        uint8_t flags = 0;
        if (g_sim.orgs[i].x != old_x || g_sim.orgs[i].y != old_y) flags |= ACT_MOVED;
        if (g_sim.orgs[i].stuck) flags |= ACT_BLOCKED;
        if (ate) flags |= ACT_ATE;
        if (g_sim.orgs[i].material > mat_before) flags |= ACT_DUG;
        if (g_sim.orgs[i].material < mat_before) flags |= ACT_BUILT;
        g_sim.last_action_flags[i] = flags;
        if (g_sim.orgs[i].stuck) g_sim.period_stuck++;
        if (g_sim.orgs[i].material < mat_before) builds++;
        fixed reward = step_reward(g_sim.orgs[i], ate);
        update_plasticity(g_sim.orgs[i], g_sim.genomes[i], reward, h, out);
        for (int k = 0; k < ACTION_OUT; ++k) g_sim.orgs[i].prev_out[k] = out[k];
        if (!g_sim.orgs[i].alive) {
            clear_brain_snapshot(i);
            deaths++;
            g_sim.period_lifetime_sum = add(g_sim.period_lifetime_sum, from_int(g_sim.orgs[i].death_food_eaten));
            g_sim.period_lifetime_deaths++;
            g_sim.period_age_death_sum += g_sim.orgs[i].age;
            continue;
        }
        g_sim.orgs[i].age++;
        if (ENABLE_AGE_DEATH && g_sim.orgs[i].age >= MAX_AGE) {
            g_sim.orgs[i].alive = false;
            g_sim.orgs[i].death_tick = g_sim.world.tick;
            g_sim.orgs[i].death_food_eaten = g_sim.orgs[i].food_eaten;
            clear_brain_snapshot(i);
            deaths++;
            g_sim.period_lifetime_sum = add(g_sim.period_lifetime_sum, from_int(g_sim.orgs[i].death_food_eaten));
            g_sim.period_lifetime_deaths++;
            g_sim.period_age_death_sum += g_sim.orgs[i].age;
            continue;
        }
        int reuse_slot = world_find_free_slot(g_sim.orgs, POP_MAX);
        if (organism_try_reproduce(g_sim.orgs[i], g_sim.world, g_sim.rng,
                                   g_sim.genomes[i], g_sim.orgs, g_sim.genomes)) {
            births++;
            if (reuse_slot >= 0) clear_brain_snapshot(reuse_slot);
        }
    }
    for (int i = 0; i < POP_MAX; ++i) {
        if (!g_sim.orgs[i].alive) clear_brain_snapshot(i);
        if (!g_sim.orgs[i].alive && g_sim.orgs[i].material > 0) {
            organism_drop_material(g_sim.orgs[i], g_sim.world, g_sim.orgs, POP_MAX);
        }
    }
    world_reap_dead(g_sim.world, g_sim.orgs, POP_MAX);
    for (int i = 0; i < POP_MAX; ++i) {
        if (!g_sim.orgs[i].alive) clear_brain_snapshot(i);
    }
    world_seed_minimum(g_sim.world, g_sim.orgs, g_sim.genomes, g_sim.rng, POP_MAX);

    update_best();
    push_best_trail();
    if (g_sim.selected_idx >= 0) {
        if (g_sim.selected_idx >= POP_MAX || !g_sim.orgs[g_sim.selected_idx].alive) {
            g_sim.selected_idx = -1;
            reset_sel_trail();
        } else {
            push_sel_trail();
        }
    }
    update_activations();

    g_sim.ticks++;
    g_sim.period_births += births;
    g_sim.period_deaths += deaths;
    g_sim.period_builds += builds;
    if (g_sim.ticks % GENERATION_PERIOD == 0) flush_period();
}

void sim_shuffle(uint32_t seed) {
    sim_init(seed);
}

int sim_generation() {
    return g_sim.period;
}

void sim_select_cell(int cx, int cy) {
    int found = -1;
    for (int i = 0; i < POP_MAX; ++i) {
        if (!g_sim.orgs[i].alive) continue;
        if (to_int(g_sim.orgs[i].x) == cx && to_int(g_sim.orgs[i].y) == cy) {
            found = i;
            break;
        }
    }
    if (found != g_sim.selected_idx) {
        g_sim.selected_idx = found;
        reset_sel_trail();
        update_activations();
    }
}

void sim_select_clear() {
    if (g_sim.selected_idx != -1) {
        g_sim.selected_idx = -1;
        reset_sel_trail();
        update_activations();
    }
}

const RenderView& render_view() {
    static RenderView v;
    v.food_count = g_sim.world.food_count;
    int food_total = 0;
    int wall_count = 0;
    for (int i = 0; i < VIEW_GRID_W * VIEW_GRID_H; ++i) {
        v.food[i] = g_sim.world.food[i];
        v.walls[i] = g_sim.world.walls[i];
        v.buried[i] = g_sim.world.buried[i];
        food_total += g_sim.world.food[i];
        wall_count += g_sim.world.walls[i] != 0;
    }
    v.food_total = food_total;
    v.wall_pct = 100.0f * static_cast<float>(wall_count) /
                 static_cast<float>(VIEW_GRID_W * VIEW_GRID_H);
    {
        int ps = 0, pg = 0, pm = 0, pd = 0;
        for (int i = 0; i < VIEW_PLANTS; ++i) {
            const Plant& pl = g_sim.world.plants[i];
            v.plants[i].cx = static_cast<float>(pl.center_x);
            v.plants[i].cy = static_cast<float>(pl.center_y);
            v.plants[i].radius = static_cast<float>(pl.radius);
            v.plants[i].max_radius = static_cast<float>(pl.max_radius);
            v.plants[i].state = pl.state;
            v.plants[i].active = pl.max_radius != 0;
            if (pl.max_radius != 0) {
                if (pl.state == PLANT_SEED) ps++;
                else if (pl.state == PLANT_GROWING) pg++;
                else if (pl.state == PLANT_MATURE) pm++;
                else pd++;
            }
        }
        v.plant_seedlings = ps;
        v.plant_growing = pg;
        v.plant_mature = pm;
        v.plant_depleted = pd;
    }
    v.alive_count = 0;
    for (int i = 0; i < VIEW_POP; ++i) {
        v.orgs[i].x = to_float(g_sim.orgs[i].x);
        v.orgs[i].y = to_float(g_sim.orgs[i].y);
        v.orgs[i].alive = g_sim.orgs[i].alive;
        v.orgs[i].energy = to_float(g_sim.orgs[i].energy);
        v.orgs[i].hue = to_float(g_sim.orgs[i].hue);
        v.orgs[i].heading = to_float(g_sim.orgs[i].heading);
        if (g_sim.orgs[i].alive) v.alive_count++;
    }
    for (int i = 0; i < VIEW_TRAIL_LEN; ++i) {
        v.trail_x[i] = static_cast<float>(g_sim.trail_best_x[i]) + 0.5f;
        v.trail_y[i] = static_cast<float>(g_sim.trail_best_y[i]) + 0.5f;
        v.sel_trail_x[i] = static_cast<float>(g_sim.trail_sel_x[i]) + 0.5f;
        v.sel_trail_y[i] = static_cast<float>(g_sim.trail_sel_y[i]) + 0.5f;
    }
    v.trail_count = g_sim.trail_best_count;
    v.trail_head = g_sim.trail_best_head;
    v.sel_trail_count = g_sim.trail_sel_count;
    v.sel_trail_head = g_sim.trail_sel_head;
    v.sel_hist_count = 0;
    v.sel_hist_head = 0;
    if (g_sim.selected_idx >= 0 && g_sim.selected_idx < POP_MAX &&
        g_sim.orgs[g_sim.selected_idx].alive) {
        const Organism& so = g_sim.orgs[g_sim.selected_idx];
        v.sel_hist_count = so.history_count;
        v.sel_hist_head = so.history_head;
        for (int i = 0; i < VIEW_VISITED; ++i) {
            v.sel_hist_x[i] = static_cast<float>(so.history_x[i]) + 0.5f;
            v.sel_hist_y[i] = static_cast<float>(so.history_y[i]) + 0.5f;
        }
    } else {
        for (int i = 0; i < VIEW_VISITED; ++i) {
            v.sel_hist_x[i] = 0.0f;
            v.sel_hist_y[i] = 0.0f;
        }
    }

    v.period = g_sim.period;
    v.pop = g_sim.world.pop_count;
    v.births = g_sim.last_births;
    v.deaths = g_sim.last_deaths;
    v.world_tick = g_sim.ticks;
    v.last_avg_fit = to_float(g_sim.last_avg_fit);
    v.last_avg_material = to_float(g_sim.last_avg_material);
    v.last_avg_builds = to_float(g_sim.last_avg_builds);
    v.best_idx = g_sim.best_idx;
    v.hist_count = g_sim.period < VIEW_PANEL_HIST ? g_sim.period : VIEW_PANEL_HIST;
    for (int j = 0; j < v.hist_count; ++j) {
        int idx = (g_sim.hist_idx - v.hist_count + j + VIEW_PANEL_HIST) % VIEW_PANEL_HIST;
        v.hist_avg[j] = to_float(g_sim.hist_avg_fit[idx]);
        v.hist_max[j] = to_float(g_sim.hist_max_fit[idx]);
    }
    fixed eta_sum = 0, decay_sum = 0;
    int alive_n = 0;
    for (int i = 0; i < POP_MAX; ++i) {
        if (!g_sim.orgs[i].alive) continue;
        eta_sum = add(eta_sum, g_sim.genomes[i].eta);
        decay_sum = add(decay_sum, g_sim.genomes[i].decay);
        alive_n++;
    }
    if (alive_n > 0) {
        v.avg_eta = to_float(div(eta_sum, from_int(alive_n)));
        v.avg_decay = to_float(div(decay_sum, from_int(alive_n)));
    } else {
        v.avg_eta = to_float(g_sim.avg_eta);
        v.avg_decay = to_float(g_sim.avg_decay);
    }
    fixed dsum = 0;
    for (int i = 0; i < POP_MAX; ++i) {
        for (int j = 0; j < HID * OUT; ++j) {
            dsum = add(dsum, abs_fixed(sub(g_sim.orgs[i].w2_plastic[j], g_sim.genomes[i].w2[j])));
        }
    }
    v.plastic_delta = to_float(div(dsum, from_int(POP_MAX * HID * OUT)));

    v.selected_idx = g_sim.selected_idx;
    int bi = g_sim.selected_idx >= 0 ? g_sim.selected_idx : g_sim.best_idx;
    if (bi < 0 || bi >= POP_MAX) bi = -1;
    v.brain_idx = bi;
    int best_slot = g_sim.best_idx;
    if (best_slot < 0 || best_slot >= POP_MAX) best_slot = -1;
    v.best_id = best_slot >= 0 ? g_sim.orgs[best_slot].id : 0;
    if (bi >= 0) {
        v.brain_id = g_sim.orgs[bi].id;
        v.brain_age = g_sim.orgs[bi].age;
        v.brain_energy = to_float(g_sim.orgs[bi].energy);
        v.brain_food = g_sim.orgs[bi].food_eaten;
        v.brain_hue = to_float(g_sim.orgs[bi].hue);
        v.brain_eta = to_float(g_sim.genomes[bi].eta);
        v.brain_decay = to_float(g_sim.genomes[bi].decay);
        v.brain_ticks_since_new_cell = g_sim.orgs[bi].ticks_since_new_cell;
        uint8_t st = g_sim.orgs[bi].ticks_since_new_cell > 64 ? 64 : g_sim.orgs[bi].ticks_since_new_cell;
        v.brain_stagnation = static_cast<float>(st) / 64.0f;
        v.brain_exploration_events = g_sim.orgs[bi].exploration_events;
        v.brain_action_flags = g_sim.last_action_flags[bi];
        for (int a = 0; a < ACTION_COUNT; ++a) {
            v.last_action_result[a] = g_sim.orgs[bi].last_action_result[a];
            v.last_action_reason[a] = g_sim.orgs[bi].last_action_reason[a];
        }
        v.recent_food_timer = g_sim.orgs[bi].recent_food_timer;
        v.recent_fail_timer = g_sim.orgs[bi].recent_fail_timer;
        for (int m = 0; m < VIEW_MEMORY; ++m) {
            v.memory[m] = to_float(g_sim.orgs[bi].memory[m]);
        }
        v.brain_food_mem_x = g_sim.orgs[bi].food_mem_x;
        v.brain_food_mem_y = g_sim.orgs[bi].food_mem_y;
        v.brain_food_mem_valid = g_sim.orgs[bi].food_mem_valid != 0;
        for (int i = 0; i < VIEW_IN * VIEW_HID; ++i) {
            v.w1[i] = to_float(g_sim.genomes[bi].w1[i]);
        }
        const BrainSnapshot& bs = g_sim.brain_snaps[bi];
        bool snap_ok = bs.valid && bs.organism_id == g_sim.orgs[bi].id;
        for (int i = 0; i < VIEW_HID * VIEW_OUT; ++i) {
            v.w2[i] = snap_ok ? to_float(bs.w2_plastic[i]) : 0.0f;
            v.w2_genome[i] = to_float(g_sim.genomes[bi].w2[i]);
        }
    } else {
        v.brain_id = 0;
        v.brain_age = 0;
        v.brain_energy = 0;
        v.brain_food = 0;
        v.brain_hue = 0;
        v.brain_eta = 0;
        v.brain_decay = 0;
        v.brain_ticks_since_new_cell = 0;
        v.brain_stagnation = 0;
        v.brain_exploration_events = 0;
        v.brain_action_flags = 0;
        for (int a = 0; a < ACTION_COUNT; ++a) {
            v.last_action_result[a] = 0;
            v.last_action_reason[a] = 0;
        }
        v.recent_food_timer = 0;
        v.recent_fail_timer = 0;
        for (int m = 0; m < VIEW_MEMORY; ++m) v.memory[m] = 0.0f;
        v.brain_food_mem_x = 0;
        v.brain_food_mem_y = 0;
        v.brain_food_mem_valid = false;
        for (int i = 0; i < VIEW_IN * VIEW_HID; ++i) v.w1[i] = 0.0f;
        for (int i = 0; i < VIEW_HID * VIEW_OUT; ++i) {
            v.w2[i] = 0.0f;
            v.w2_genome[i] = 0.0f;
        }
    }
    if (bi >= 0 && g_sim.last_act_valid && g_sim.last_act_idx == bi) {
        v.brain_snapshot_valid = true;
        v.brain_snapshot_tick = g_sim.last_act_tick;
        for (int i = 0; i < VIEW_IN; ++i) v.act_in[i] = to_float(g_sim.last_in[i]);
        for (int i = 0; i < VIEW_HID; ++i) v.act_h[i] = to_float(g_sim.last_h[i]);
        for (int i = 0; i < VIEW_OUT; ++i) v.act_out[i] = to_float(g_sim.last_out[i]);
    } else {
        v.brain_snapshot_valid = false;
        v.brain_snapshot_tick = 0;
        for (int i = 0; i < VIEW_IN; ++i) v.act_in[i] = 0.0f;
        for (int i = 0; i < VIEW_HID; ++i) v.act_h[i] = 0.0f;
        for (int i = 0; i < VIEW_OUT; ++i) v.act_out[i] = 0.0f;
    }
    return v;
}
