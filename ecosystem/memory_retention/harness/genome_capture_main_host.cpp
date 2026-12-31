#include "config.h"
#include "world.h"
#include "organism.h"
#include "genome.h"
#include "brain.h"
#include "plasticity.h"
#include "rng.h"
#include "memory_scale_diag.h"

#include <cstdio>
#include <cstring>

static uint32_t ms_parse_u32(const char* s, uint32_t def) {
    if (!s || !*s) return def;
    uint32_t v = 0;
    while (*s) {
        if (*s < '0' || *s > '9') return def;
        v = v * 10u + static_cast<uint32_t>(*s - '0');
        ++s;
    }
    return v;
}

#include <cstdio>
static void capture_genomes_at_checkpoint(const Organism* orgs, const Genome* genomes, int pop_max,
                                          uint32_t pop_seed, uint32_t divisor,
                                          uint32_t tick, const char* variant) {
    FILE* fb = std::fopen("genome_capture.bin", "wb");
    FILE* fm = std::fopen("genome_capture_meta.csv", "w");
    if (!fb || !fm) return;
    uint32_t count = 0;
    for (int i = 0; i < pop_max; ++i) if (orgs[i].alive) count++;
    std::fwrite(&count, sizeof(uint32_t), 1, fb);
    std::fputs("population_seed,variant,divisor,tick,slot,organism_id,age,energy,food_eaten,material,hue,heading,alive\n", fm);
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        const Organism& o = orgs[i];
        const Genome& g = genomes[i];
        std::fwrite(&pop_seed, sizeof(uint32_t), 1, fb);
        std::fwrite(&divisor, sizeof(uint32_t), 1, fb);
        uint32_t oid = o.id, age = o.age, slot = static_cast<uint32_t>(i);
        std::fwrite(&slot, sizeof(uint32_t), 1, fb);
        std::fwrite(&oid, sizeof(uint32_t), 1, fb);
        std::fwrite(&age, sizeof(uint32_t), 1, fb);
        int32_t energy = o.energy, food = o.food_eaten, material = o.material;
        int32_t hue = o.hue, heading = o.heading;
        std::fwrite(&energy, sizeof(int32_t), 1, fb);
        std::fwrite(&food, sizeof(int32_t), 1, fb);
        std::fwrite(&material, sizeof(int32_t), 1, fb);
        std::fwrite(&hue, sizeof(int32_t), 1, fb);
        std::fwrite(&heading, sizeof(int32_t), 1, fb);
        std::fwrite(g.w1, sizeof(int32_t), IN * HID, fb);
        std::fwrite(g.b1, sizeof(int32_t), HID, fb);
        std::fwrite(g.w2, sizeof(int32_t), HID * OUT, fb);
        std::fwrite(g.b2, sizeof(int32_t), OUT, fb);
        std::fwrite(&g.eta, sizeof(int32_t), 1, fb);
        std::fwrite(&g.decay, sizeof(int32_t), 1, fb);
        std::fprintf(fm, "%u,%s,%u,%u,%u,%u,%u,%.6f,%d,%d,%.6f,%.6f,1\n",
                     pop_seed, variant, divisor, tick, i, static_cast<unsigned>(o.id), o.age,
                     static_cast<double>(o.energy) / 65536.0, o.food_eaten,
                     static_cast<int32_t>(o.material), static_cast<double>(o.hue) / 65536.0,
                     static_cast<double>(o.heading) / 65536.0);
    }
    std::fclose(fb); std::fclose(fm);
}

int main(int argc, char** argv) {
    uint32_t pop_seed = 12345u;
    uint32_t world_seed = 1000u;
    uint32_t tick_limit = TOTAL_TICKS;
    uint32_t divisor = 1u;
    int diag_log = 0;
    const char* run_id = "run";
    const char* variant = "A";
    for (int ai = 1; ai < argc; ++ai) {
        const char* a = argv[ai];
        if (std::strncmp(a, "--seed=", 7) == 0) pop_seed = ms_parse_u32(a + 7, 12345u);
        else if (std::strncmp(a, "--world-seed=", 13) == 0) world_seed = ms_parse_u32(a + 13, 1000u);
        else if (std::strncmp(a, "--ticks=", 8) == 0) tick_limit = ms_parse_u32(a + 8, TOTAL_TICKS);
        else if (std::strncmp(a, "--divisor=", 10) == 0) divisor = ms_parse_u32(a + 10, 1u);
        else if (std::strncmp(a, "--log=", 6) == 0) diag_log = static_cast<int>(ms_parse_u32(a + 6, 0u));
        else if (std::strncmp(a, "--run-id=", 9) == 0) run_id = a + 9;
        else if (std::strncmp(a, "--variant=", 10) == 0) variant = a + 10;
    }
    init_trig_table();
    Rng rng;
    rng.seed(pop_seed);

    static Genome genomes[POP_MAX];
    static Organism orgs[POP_MAX];
    std::memset(orgs, 0, sizeof(orgs));

    World w;
    world_reset(w, world_seed);
    world_seed_population(w, orgs, genomes, rng, POP_MAX, POP_INITIAL);
    ms_init(run_id, variant, divisor, world_seed, pop_seed, tick_limit, diag_log);
    ms_register_initial(orgs, POP_MAX);

    std::printf("period,tick,pop,avg_energy,avg_age,births,deaths,avg_fit,avg_eta,avg_decay,seed_adds,sat_pct,sat_out0_pct,sat_out1_pct,sat_out2_pct,sat_out3_pct,sat_out4_pct,avg_material,avg_builds,avg_lifetime_fit,sat_turn_pct,speed_zero_pct,eat_trig_pct,at_food_pct,avg_age_death,stuck_pct,plant_seedlings,plant_growing,plant_mature,plant_depleted,food_cells,food_units,plant_reseeds,food_cells_grown,food_units_consumed\n");

    int period = 0;
    int period_births = 0;
    int period_deaths = 0;
    int period_seeds = 0;
    int period_sat_hits[ACTION_OUT] = {0, 0, 0, 0, 0};
    int period_sat_total = 0;
    int period_builds = 0;
    int period_lifetime_sum = 0;
    int period_lifetime_n = 0;
    int period_ticks = 0;
    int period_turn_sat = 0;
    int period_speed_zero = 0;
    int period_eat_trig = 0;
    int period_at_food = 0;
    int period_age_death_sum = 0;
    int period_stuck = 0;
    const fixed sat_threshold = div(mul(FIXED_ONE, from_int(4)), from_int(5));

    for (uint32_t tick_global = 0; tick_global < tick_limit; ++tick_global) {
        uint32_t tick_no = tick_global + 1u;
        w.tick++;
        world_update_plants(w);

        int births = 0;
        int deaths = 0;
        for (int i = 0; i < POP_MAX; ++i) {
            if (!orgs[i].alive) continue;

            fixed in[IN];
            fixed out[OUT];
            fixed h[HID];
            organism_sense(orgs[i], w, in, orgs, POP_MAX);
            forward_plastic(orgs[i], genomes[i], in, out, h);
            fixed mat_before = orgs[i].material;
            period_sat_total++;
            period_ticks++;
            for (int k = 0; k < ACTION_OUT; ++k) {
                if (abs_fixed(out[k]) > sat_threshold) period_sat_hits[k]++;
            }
            {
                fixed turn = clamp_fixed(mul(out[0], TURN_SCALE),
                                         -MAX_TURN_PER_TICK, MAX_TURN_PER_TICK);
                if (abs_fixed(turn) >= MAX_TURN_PER_TICK) period_turn_sat++;
                fixed speed = clamp_fixed(add(out[1], SPEED_BIAS), 0, FIXED_ONE);
                if (speed == 0) period_speed_zero++;
                if (out[2] > EAT_THRESHOLD) period_eat_trig++;
                int ocx = to_int(orgs[i].x);
                int ocy = to_int(orgs[i].y);
                if (ocx >= 0 && ocx < GRID_W && ocy >= 0 && ocy < GRID_H) {
                    if (w.food[ocy * GRID_W + ocx] > 0) period_at_food++;
                }
            }
            fixed energy_before = orgs[i].energy;
            bool ate = organism_act(orgs[i], w, out, orgs, POP_MAX);
            ms_after_act(i, orgs[i], in, out, energy_before, tick_no);
            if (orgs[i].stuck) period_stuck++;
            if (orgs[i].material < mat_before) period_builds++;
            fixed reward = step_reward(orgs[i], ate);
            update_plasticity(orgs[i], genomes[i], reward, h, out);
            organism_store_prev_out(orgs[i], out);
            ms_after_store_prev(i, orgs[i], out, tick_no);

            if (!orgs[i].alive) {
                ms_on_death(i, orgs[i], tick_no);
                deaths++;
                period_lifetime_sum += orgs[i].death_food_eaten;
                period_lifetime_n++;
                period_age_death_sum += orgs[i].age;
                continue;
            }
            orgs[i].age++;
            if (ENABLE_AGE_DEATH && orgs[i].age >= MAX_AGE) {
                orgs[i].alive = false;
                orgs[i].death_tick = w.tick;
                orgs[i].death_food_eaten = orgs[i].food_eaten;
                ms_on_death(i, orgs[i], tick_no);
                deaths++;
                period_lifetime_sum += orgs[i].death_food_eaten;
                period_lifetime_n++;
                period_age_death_sum += orgs[i].age;
                continue;
            }
            if (organism_try_reproduce(orgs[i], w, rng, genomes[i], orgs, genomes)) {
                ms_on_reproduce(i, orgs[i].id, tick_no);
                births++;
            }
        }

        for (int i = 0; i < POP_MAX; ++i) {
            if (!orgs[i].alive && orgs[i].material > 0) {
                organism_drop_material(orgs[i], w, orgs, POP_MAX);
            }
        }
        world_reap_dead(w, orgs, POP_MAX);
        int pop_before_seed = w.pop_count;
        world_seed_minimum(w, orgs, genomes, rng, POP_MAX);
        int seed_adds_tick = w.pop_count - pop_before_seed;
        period_seeds += seed_adds_tick;
        period_births += births;
        period_deaths += deaths;
        ms_after_tick(tick_no, orgs, POP_MAX, seed_adds_tick);
        if (tick_no == 100000u) {
            capture_genomes_at_checkpoint(orgs, genomes, POP_MAX, pop_seed, divisor,
                                          tick_no, variant);
        }

        if ((tick_global + 1) % GENERATION_PERIOD == 0) {
            int pop = w.pop_count;
            double sum_e = 0, sum_age = 0, sum_fit = 0, sum_eta = 0, sum_decay = 0;
            double sum_material = 0;
            int n = 0;
            for (int i = 0; i < POP_MAX; ++i) {
                if (!orgs[i].alive) continue;
                sum_e += to_float(orgs[i].energy);
                sum_age += orgs[i].age;
                sum_fit += orgs[i].food_eaten;
                sum_eta += to_float(genomes[i].eta);
                sum_decay += to_float(genomes[i].decay);
                sum_material += to_float(orgs[i].material);
                n++;
            }
            if (n > 0) {
                sum_e /= n; sum_age /= n; sum_fit /= n; sum_eta /= n; sum_decay /= n;
                sum_material /= n;
            }
            double sat_out_pct[ACTION_OUT];
            double sat_pct = 0.0;
            for (int k = 0; k < ACTION_OUT; ++k) {
                sat_out_pct[k] = period_sat_total > 0
                    ? 100.0 * static_cast<double>(period_sat_hits[k]) / static_cast<double>(period_sat_total)
                    : 0.0;
                if (sat_out_pct[k] > sat_pct) sat_pct = sat_out_pct[k];
            }
            double avg_builds = pop > 0 ? static_cast<double>(period_builds) / static_cast<double>(pop) : 0.0;
            double avg_lifetime_fit = period_lifetime_n > 0
                ? static_cast<double>(period_lifetime_sum) / static_cast<double>(period_lifetime_n)
                : 0.0;
            double sat_turn_pct = period_ticks > 0 ? 100.0 * static_cast<double>(period_turn_sat) / static_cast<double>(period_ticks) : 0.0;
            double speed_zero_pct = period_ticks > 0 ? 100.0 * static_cast<double>(period_speed_zero) / static_cast<double>(period_ticks) : 0.0;
            double eat_trig_pct = period_ticks > 0 ? 100.0 * static_cast<double>(period_eat_trig) / static_cast<double>(period_ticks) : 0.0;
            double at_food_pct = period_ticks > 0 ? 100.0 * static_cast<double>(period_at_food) / static_cast<double>(period_ticks) : 0.0;
            double avg_age_death = period_lifetime_n > 0
                ? static_cast<double>(period_age_death_sum) / static_cast<double>(period_lifetime_n)
                : 0.0;
            double stuck_pct = period_ticks > 0 ? 100.0 * static_cast<double>(period_stuck) / static_cast<double>(period_ticks) : 0.0;
            int plant_seedlings = 0, plant_growing = 0, plant_mature = 0, plant_depleted = 0;
            for (int pi = 0; pi < MAX_PLANTS; ++pi) {
                const Plant& pl = w.plants[pi];
                if (pl.max_radius == 0) continue;
                if (pl.state == PLANT_SEED) plant_seedlings++;
                else if (pl.state == PLANT_GROWING) plant_growing++;
                else if (pl.state == PLANT_MATURE) plant_mature++;
                else if (pl.state == PLANT_DEPLETED) plant_depleted++;
            }
            std::printf("%d,%u,%d,%.5f,%.5f,%d,%d,%.5f,%.5f,%.5f,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.3f,%.2f,%.2f,%.2f,%.2f,%.1f,%.2f,%d,%d,%d,%d,%d,%d,%u,%u,%u\n",
                        period, tick_global + 1, pop,
                        sum_e, sum_age, period_births, period_deaths,
                        sum_fit, sum_eta, sum_decay, period_seeds, sat_pct,
                        sat_out_pct[0], sat_out_pct[1], sat_out_pct[2], sat_out_pct[3], sat_out_pct[4],
                        sum_material, avg_builds, avg_lifetime_fit,
                        sat_turn_pct, speed_zero_pct, eat_trig_pct, at_food_pct, avg_age_death,
                        stuck_pct,
                        plant_seedlings, plant_growing, plant_mature, plant_depleted,
                        w.food_count, w.food_units,
                        static_cast<unsigned>(w.plant_reseeds),
                        static_cast<unsigned>(w.food_cells_grown),
                        static_cast<unsigned>(w.food_units_consumed));
            ms_flush_period(period, tick_no);
            w.plant_reseeds = 0;
            w.food_cells_grown = 0;
            w.food_units_consumed = 0;
            period++;
            period_births = 0;
            period_deaths = 0;
            period_seeds = 0;
            for (int k = 0; k < ACTION_OUT; ++k) period_sat_hits[k] = 0;
            period_sat_total = 0;
            period_builds = 0;
            period_lifetime_sum = 0;
            period_lifetime_n = 0;
            period_ticks = 0;
            period_turn_sat = 0;
            period_speed_zero = 0;
            period_eat_trig = 0;
            period_at_food = 0;
            period_age_death_sum = 0;
            period_stuck = 0;
        }
    }
    ms_finish(tick_limit);
    return 0;
}
