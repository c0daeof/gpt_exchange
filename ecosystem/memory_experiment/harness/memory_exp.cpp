#include "memory_exp.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <climits>

static constexpr int BEHAVIOR_INTERVAL = 10000;
static constexpr int BEHAVIOR_SAMPLE_INTERVAL = 100;
static constexpr int DIVERSITY_SAMPLE_INTERVAL = 500;
static constexpr double NEAR_DUP_EPS = 0.01;

struct PairStat {
    uint64_t n;
    double sx, sy, sxx, syy, sxy;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(double x, double y) {
        n++; sx += x; sy += y; sxx += x * x; syy += y * y; sxy += x * y;
    }
    void add_sums(const PairStat& o) {
        n += o.n; sx += o.sx; sy += o.sy; sxx += o.sxx; syy += o.syy; sxy += o.sxy;
    }
    double corr() const {
        if (n < 3) return 0.0;
        double dn = static_cast<double>(n);
        double vx = dn * sxx - sx * sx;
        double vy = dn * syy - sy * sy;
        if (vx <= 1e-12 || vy <= 1e-12) return 0.0;
        return (dn * sxy - sx * sy) / __builtin_sqrt(vx * vy);
    }
};

struct ChStats {
    uint64_t n;
    double sum, abs_sum, sq_sum;
    uint64_t gt01, gt05;
    double change_abs_sum;
    uint64_t change_n;
    PairStat adj;
    void reset() { std::memset(this, 0, sizeof(*this)); adj.reset(); }
};

struct OrgTrack {
    bool active;
    uint16_t id;
    bool reproduced;
    uint64_t mem_samples;
    double mem_abs_sum[MEMORY_CHANNELS];
    void reset() { std::memset(this, 0, sizeof(*this)); }
};

static FILE* g_f_metrics = nullptr;
static FILE* g_f_channels = nullptr;
static FILE* g_f_behavior = nullptr;
static FILE* g_f_population = nullptr;
static FILE* g_f_config = nullptr;
static bool g_log = false;
static char g_run_id[80];
static char g_variant = 'A';
static uint32_t g_world_seed = 0;
static uint32_t g_pop_seed = 0;

static ChStats g_ch[MEMORY_CHANNELS];
static double g_div_pair_dist_sum = 0.0;
static double g_div_near_pair_frac_sum = 0.0;
static double g_div_near_org_frac_sum = 0.0;
static double g_div_std_sum[MEMORY_CHANNELS];
static uint64_t g_div_samples = 0;
static uint64_t g_period_org_ticks = 0;

static fixed g_prev_mem[POP_MAX][MEMORY_CHANNELS];
static uint16_t g_prev_mem_id[POP_MAX];
static bool g_prev_mem_valid[POP_MAX];

static PairStat g_b_mem_out[MEMORY_CHANNELS][ACTION_OUT];
static PairStat g_b_mem_succ[MEMORY_CHANNELS][ACTION_COUNT];
static PairStat g_b_mem_denergy[MEMORY_CHANNELS];
static PairStat g_b_mem_sensor[MEMORY_CHANNELS][4];
static PairStat g_b_sen_out[4][ACTION_OUT];
static uint64_t g_behavior_interval_index = 0;
static uint64_t g_behavior_samples = 0;

static OrgTrack g_track[POP_MAX];
static PairStat g_life_corr[MEMORY_CHANNELS];

static uint64_t g_pop_period_ticks = 0;
static double g_pop_alive_sum = 0.0;
static double g_pop_energy_sum = 0.0;
static uint64_t g_pop_alive_obs = 0;
static uint64_t g_pop_alive_end = 0;
static uint64_t g_period_births = 0;
static uint64_t g_period_deaths = 0;
static uint64_t g_period_seed_adds = 0;

static uint64_t g_births_total = 0;
static uint64_t g_deaths_total = 0;
static uint64_t g_seed_adds_total = 0;
static uint64_t g_new_ids_total = 0;
static uint64_t g_reproducers_total = 0;
static uint64_t g_dead_count = 0;
static double g_lifespan_sum = 0.0;
static uint32_t g_max_lifespan = 0;
static uint32_t g_max_age_seen = 0;
static uint64_t g_final_alive = 0;

static void reset_period_memory() {
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        g_ch[k].reset();
        g_div_std_sum[k] = 0.0;
    }
    g_div_pair_dist_sum = 0.0;
    g_div_near_pair_frac_sum = 0.0;
    g_div_near_org_frac_sum = 0.0;
    g_div_samples = 0;
    g_period_org_ticks = 0;
}
static void reset_behavior() {
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        for (int a = 0; a < ACTION_OUT; ++a) g_b_mem_out[k][a].reset();
        for (int a = 0; a < ACTION_COUNT; ++a) g_b_mem_succ[k][a].reset();
        g_b_mem_denergy[k].reset();
        for (int f = 0; f < 4; ++f) g_b_mem_sensor[k][f].reset();
    }
    for (int f = 0; f < 4; ++f)
        for (int a = 0; a < ACTION_OUT; ++a) g_b_sen_out[f][a].reset();
    g_behavior_samples = 0;
}
static void reset_period_population() {
    g_pop_period_ticks = 0;
    g_pop_alive_sum = 0.0;
    g_pop_energy_sum = 0.0;
    g_pop_alive_obs = 0;
    g_pop_alive_end = 0;
    g_period_births = 0;
    g_period_deaths = 0;
    g_period_seed_adds = 0;
}

void exp_init(const char* run_id, char variant, uint32_t world_seed, uint32_t rng_seed, int logging) {
    std::memset(g_run_id, 0, sizeof(g_run_id));
    if (run_id) std::strncpy(g_run_id, run_id, sizeof(g_run_id) - 1);
    g_variant = (variant == 'B') ? 'B' : 'A';
    g_world_seed = world_seed;
    g_pop_seed = rng_seed;
    g_log = (logging != 0);
    reset_period_memory();
    reset_behavior();
    reset_period_population();
    for (int i = 0; i < POP_MAX; ++i) {
        g_track[i].reset();
        g_prev_mem_id[i] = 0;
        g_prev_mem_valid[i] = false;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) g_prev_mem[i][k] = 0;
    }
    for (int k = 0; k < MEMORY_CHANNELS; ++k) g_life_corr[k].reset();
    g_births_total = g_deaths_total = g_seed_adds_total = g_new_ids_total = 0;
    g_reproducers_total = g_dead_count = 0;
    g_lifespan_sum = 0.0;
    g_max_lifespan = g_max_age_seen = 0;
    g_final_alive = 0;
    g_behavior_interval_index = 0;
    if (!g_log) return;

    g_f_metrics = std::fopen("memory_metrics.csv", "w");
    g_f_channels = std::fopen("memory_channels.csv", "w");
    g_f_behavior = std::fopen("memory_behavior.csv", "w");
    g_f_population = std::fopen("population.csv", "w");
    g_f_config = std::fopen("experiment_config.csv", "w");

    if (g_f_metrics)
        std::fputs("run_id,variant,world_seed,pop_seed,period,start_tick,end_tick,org_ticks,"
                   "mem_values,mean_abs,rms,frac_gt_0_1,frac_gt_0_5,mean_abs_change,"
                   "adjacent_corr,diversity_samples,mean_pairwise_dist,near_dup_org_frac,"
                   "near_dup_pair_frac\n", g_f_metrics);
    if (g_f_channels)
        std::fputs("run_id,variant,world_seed,pop_seed,period,channel,values,mean,mean_abs,"
                   "rms,std_across_orgs,frac_gt_0_1,frac_gt_0_5,mean_abs_change,adjacent_corr\n",
                   g_f_channels);
    if (g_f_behavior)
        std::fputs("run_id,variant,world_seed,pop_seed,scope,interval,start_tick,end_tick,"
                   "channel,target,corr,n_pairs\n", g_f_behavior);
    if (g_f_population)
        std::fputs("run_id,variant,world_seed,pop_seed,scope,period,tick,metric,value\n",
                   g_f_population);
    if (g_f_config) {
        std::fputs("run_id,variant,world_seed,pop_seed,total_ticks,generation_period,"
                   "age_death_mode,initial_pop,pop_max,pop_min,IN,HID,OUT,ACTION_OUT,"
                   "MEMORY_CHANNELS,memory_clamp_min,memory_clamp_max,init_mutations,"
                   "init_sigma,mut_rate,mut_sigma,mut_sigma_eta,repro_threshold,repro_cost,"
                   "repro_child_energy,energy_start,energy_per_food,plastic_reward_food,"
                   "plastic_reward_tick,reward_new_cell,logging_period,behavior_interval,"
                   "behavior_sample_interval,diversity_sample_interval,near_dup_eps,"
                   "forced_zero_memory\n", g_f_config);
        std::fprintf(g_f_config,
            "%s,%c,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.6f,%.6f,%d,%.6f,%.6f,%.6f,"
            "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%.6f,%d\n",
            g_run_id, g_variant, g_world_seed, g_pop_seed, TOTAL_TICKS, GENERATION_PERIOD,
            AGE_DEATH_MODE, POP_INITIAL, POP_MAX, POP_MIN, IN, HID, OUT, ACTION_OUT,
            MEMORY_CHANNELS, -1.0, 1.0, INIT_MUTATIONS, to_float(INIT_SIGMA),
            to_float(MUT_RATE), to_float(MUT_SIGMA), to_float(MUT_SIGMA_ETA),
            to_float(REPRO_THRESHOLD), to_float(REPRO_COST), to_float(REPRO_CHILD_ENERGY),
            to_float(ENERGY_START), to_float(ENERGY_PER_FOOD), to_float(PLASTIC_REWARD_FOOD),
            to_float(PLASTIC_REWARD_TICK), to_float(REWARD_NEW_CELL), GENERATION_PERIOD,
            BEHAVIOR_INTERVAL, BEHAVIOR_SAMPLE_INTERVAL, DIVERSITY_SAMPLE_INTERVAL,
            NEAR_DUP_EPS, g_variant == 'B' ? 1 : 0);
    }
}

void exp_register_initial(const Organism* orgs, int pop_max) {
    if (!g_log) return;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        g_track[i].reset();
        g_track[i].active = true;
        g_track[i].id = orgs[i].id;
    }
}

static inline double dabs(double v) { return v < 0.0 ? -v : v; }

void exp_after_act(int slot, const Organism& o, const fixed in[IN], const fixed out[OUT],
                   fixed energy_before, bool ate, uint32_t tick_no) {
    (void)ate;
    if (!g_log) return;
    if (!o.alive) return;
    if (slot < 0 || slot >= POP_MAX) return;

    OrgTrack& tr = g_track[slot];
    if (!tr.active || tr.id != o.id) {
        tr.reset();
        tr.active = true;
        tr.id = o.id;
    }
    double mv[MEMORY_CHANNELS];
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        double v = static_cast<double>(o.memory[k]) / 65536.0;
        mv[k] = v;
        ChStats& c = g_ch[k];
        c.n++;
        c.sum += v;
        double av = dabs(v);
        c.abs_sum += av;
        c.sq_sum += v * v;
        if (av > 0.1) c.gt01++;
        if (av > 0.5) c.gt05++;
        if (g_prev_mem_valid[slot] && g_prev_mem_id[slot] == o.id) {
            double pv = static_cast<double>(g_prev_mem[slot][k]) / 65536.0;
            c.change_abs_sum += dabs(v - pv);
            c.change_n++;
            c.adj.add(pv, v);
        }
        g_prev_mem[slot][k] = o.memory[k];
        tr.mem_abs_sum[k] += av;
    }
    g_prev_mem_valid[slot] = true;
    g_prev_mem_id[slot] = o.id;
    tr.mem_samples++;
    g_period_org_ticks++;

    if ((tick_no % BEHAVIOR_SAMPLE_INTERVAL) == 0u) {
        g_behavior_samples++;
        double memread[MEMORY_CHANNELS];
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            memread[k] = static_cast<double>(in[IN_MEMORY_BASE + k]) / 65536.0;
        }
        double outv[ACTION_OUT];
        for (int a = 0; a < ACTION_OUT; ++a) outv[a] = static_cast<double>(out[a]) / 65536.0;
        double succ[ACTION_COUNT];
        for (int a = 0; a < ACTION_COUNT; ++a) {
            succ[a] = (o.last_action_result[a] == 1) ? 1.0 : 0.0;
        }
        double dE = static_cast<double>(o.energy) / 65536.0 - static_cast<double>(energy_before) / 65536.0;
        double sensors[4] = {
            static_cast<double>(in[2]) / 65536.0,
            static_cast<double>(in[5]) / 65536.0,
            static_cast<double>(in[IN_FOOD_UNDER]) / 65536.0,
            static_cast<double>(in[39]) / 65536.0
        };
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            for (int a = 0; a < ACTION_OUT; ++a) g_b_mem_out[k][a].add(memread[k], outv[a]);
            for (int a = 0; a < ACTION_COUNT; ++a) g_b_mem_succ[k][a].add(memread[k], succ[a]);
            g_b_mem_denergy[k].add(memread[k], dE);
            for (int f = 0; f < 4; ++f) g_b_mem_sensor[k][f].add(memread[k], sensors[f]);
        }
        for (int f = 0; f < 4; ++f)
            for (int a = 0; a < ACTION_OUT; ++a) g_b_sen_out[f][a].add(sensors[f], outv[a]);
    }
}

void exp_on_death(int slot, const Organism& o, uint32_t tick_no) {
    (void)tick_no;
    if (!g_log) return;
    if (slot < 0 || slot >= POP_MAX) return;
    g_deaths_total++;
    g_period_deaths++;
    if (o.age > g_max_age_seen) g_max_age_seen = o.age;
    OrgTrack& tr = g_track[slot];
    if (tr.active && tr.id == o.id) {
        uint32_t lifespan = o.age;
        g_dead_count++;
        g_lifespan_sum += static_cast<double>(lifespan);
        if (lifespan > g_max_lifespan) g_max_lifespan = lifespan;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            double avg_abs = tr.mem_samples > 0
                ? tr.mem_abs_sum[k] / static_cast<double>(tr.mem_samples) : 0.0;
            g_life_corr[k].add(avg_abs, static_cast<double>(lifespan));
        }
        tr.active = false;
    }
}

void exp_on_reproduce(int slot, uint16_t id, uint32_t tick_no) {
    (void)tick_no;
    if (!g_log) return;
    g_births_total++;
    g_period_births++;
    if (slot >= 0 && slot < POP_MAX) {
        OrgTrack& tr = g_track[slot];
        if (tr.active && tr.id == id && !tr.reproduced) {
            tr.reproduced = true;
            g_reproducers_total++;
        }
    }
}

static void sample_diversity(const Organism* orgs, int pop_max) {
    static double vec[POP_MAX][MEMORY_CHANNELS];
    int n = 0;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            vec[n][k] = static_cast<double>(orgs[i].memory[k]) / 65536.0;
        }
        n++;
    }
    if (n < 2) return;
    static bool near_org[POP_MAX];
    for (int i = 0; i < n; ++i) near_org[i] = false;
    double pair_sum = 0.0;
    uint64_t near_pairs = 0;
    uint64_t pairs = 0;
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            double d2 = 0.0, maxd = 0.0;
            for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                double d = vec[i][k] - vec[j][k];
                d2 += d * d;
                double ad = dabs(d);
                if (ad > maxd) maxd = ad;
            }
            pair_sum += __builtin_sqrt(d2);
            pairs++;
            if (maxd <= NEAR_DUP_EPS) {
                near_pairs++;
                near_org[i] = true;
                near_org[j] = true;
            }
        }
    }
    int near_org_count = 0;
    for (int i = 0; i < n; ++i) if (near_org[i]) near_org_count++;
    g_div_pair_dist_sum += pair_sum / static_cast<double>(pairs);
    g_div_near_pair_frac_sum += static_cast<double>(near_pairs) / static_cast<double>(pairs);
    g_div_near_org_frac_sum += static_cast<double>(near_org_count) / static_cast<double>(n);
    g_div_samples++;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        double mean = 0.0;
        for (int i = 0; i < n; ++i) mean += vec[i][k];
        mean /= static_cast<double>(n);
        double var = 0.0;
        for (int i = 0; i < n; ++i) {
            double d = vec[i][k] - mean;
            var += d * d;
        }
        var /= static_cast<double>(n);
        g_div_std_sum[k] += __builtin_sqrt(var > 0.0 ? var : 0.0);
    }
}

void exp_after_tick(uint32_t tick_no, const World& w, const Organism* orgs, int pop_max, int seed_adds) {
    (void)w;
    if (!g_log) return;
    int alive = 0;
    double esum = 0.0;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        alive++;
        esum += static_cast<double>(orgs[i].energy) / 65536.0;
        if (orgs[i].age > g_max_age_seen) g_max_age_seen = orgs[i].age;
        OrgTrack& tr = g_track[i];
        if (!tr.active || tr.id != orgs[i].id) {
            tr.reset();
            tr.active = true;
            tr.id = orgs[i].id;
            g_new_ids_total++;
        }
    }
    g_pop_period_ticks++;
    g_pop_alive_sum += static_cast<double>(alive);
    g_pop_energy_sum += esum;
    g_pop_alive_obs += static_cast<uint64_t>(alive);
    g_pop_alive_end = static_cast<uint64_t>(alive);
    g_final_alive = static_cast<uint64_t>(alive);
    g_period_seed_adds += static_cast<uint64_t>(seed_adds);
    g_seed_adds_total += static_cast<uint64_t>(seed_adds);
    if ((tick_no % DIVERSITY_SAMPLE_INTERVAL) == 0u) {
        sample_diversity(orgs, pop_max);
    }
}

static const char* out_target_names[ACTION_OUT] = {"out0_turn", "out1_speed", "out2_eat", "out3_dig", "out4_build"};
static const char* succ_target_names[ACTION_COUNT] = {"move_ok", "eat_ok", "dig_ok", "build_ok"};
static const char* sensor_names[4] = {"energy_input", "food_prox", "food_under", "material"};

static void write_behavior_pair(const char* scope, long long interval, uint32_t start_tick,
                                uint32_t end_tick, int channel, const char* target,
                                const PairStat& ps) {
    if (!g_f_behavior) return;
    std::fprintf(g_f_behavior, "%s,%c,%u,%u,%s,%lld,%u,%u,%d,%s,%.6f,%llu\n",
        g_run_id, g_variant, g_world_seed, g_pop_seed, scope, interval,
        start_tick, end_tick, channel, target, ps.corr(),
        static_cast<unsigned long long>(ps.n));
}
static void write_population_row(const char* scope, long long period, uint32_t tick,
                                 const char* metric, double value) {
    if (!g_f_population) return;
    std::fprintf(g_f_population, "%s,%c,%u,%u,%s,%lld,%u,%s,%.6f\n",
        g_run_id, g_variant, g_world_seed, g_pop_seed, scope, period, tick, metric, value);
}

void exp_flush_period(int period, uint32_t tick_no) {
    if (!g_log) return;
    uint64_t values = 0;
    double sum = 0.0, abs_sum = 0.0, sq_sum = 0.0;
    uint64_t gt01 = 0, gt05 = 0;
    double change_abs = 0.0;
    uint64_t change_n = 0;
    PairStat total_adj; total_adj.reset();
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        const ChStats& c = g_ch[k];
        values += c.n;
        sum += c.sum;
        abs_sum += c.abs_sum;
        sq_sum += c.sq_sum;
        gt01 += c.gt01;
        gt05 += c.gt05;
        change_abs += c.change_abs_sum;
        change_n += c.change_n;
        total_adj.add_sums(c.adj);
    }
    double vd = values ? static_cast<double>(values) : 1.0;
    double mean_abs = abs_sum / vd;
    double rms = __builtin_sqrt(sq_sum / vd);
    double frac01 = static_cast<double>(gt01) / vd;
    double frac05 = static_cast<double>(gt05) / vd;
    double mean_change = change_n ? change_abs / static_cast<double>(change_n) : 0.0;
    double adj_corr = total_adj.corr();
    uint64_t div_n = g_div_samples;
    double mean_pair_dist = div_n ? g_div_pair_dist_sum / static_cast<double>(div_n) : 0.0;
    double near_org_frac = div_n ? g_div_near_org_frac_sum / static_cast<double>(div_n) : 0.0;
    double near_pair_frac = div_n ? g_div_near_pair_frac_sum / static_cast<double>(div_n) : 0.0;
    uint32_t start_tick = tick_no >= static_cast<uint32_t>(GENERATION_PERIOD)
        ? tick_no - static_cast<uint32_t>(GENERATION_PERIOD) + 1u : 1u;
    if (g_f_metrics) {
        std::fprintf(g_f_metrics,
            "%s,%c,%u,%u,%d,%u,%u,%llu,%llu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%llu,%.6f,%.6f,%.6f\n",
            g_run_id, g_variant, g_world_seed, g_pop_seed, period, start_tick, tick_no,
            static_cast<unsigned long long>(g_period_org_ticks),
            static_cast<unsigned long long>(values), mean_abs, rms, frac01, frac05,
            mean_change, adj_corr, static_cast<unsigned long long>(div_n),
            mean_pair_dist, near_org_frac, near_pair_frac);
    }
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        const ChStats& c = g_ch[k];
        double cd = c.n ? static_cast<double>(c.n) : 1.0;
        double cmean = c.n ? c.sum / cd : 0.0;
        double cabs = c.n ? c.abs_sum / cd : 0.0;
        double crms = c.n ? __builtin_sqrt(c.sq_sum / cd) : 0.0;
        double cstd = div_n ? g_div_std_sum[k] / static_cast<double>(div_n) : 0.0;
        double cf01 = c.n ? static_cast<double>(c.gt01) / cd : 0.0;
        double cf05 = c.n ? static_cast<double>(c.gt05) / cd : 0.0;
        double cchg = c.change_n ? c.change_abs_sum / static_cast<double>(c.change_n) : 0.0;
        double cadj = c.adj.corr();
        if (g_f_channels) {
            std::fprintf(g_f_channels,
                "%s,%c,%u,%u,%d,%d,%llu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                g_run_id, g_variant, g_world_seed, g_pop_seed, period, k,
                static_cast<unsigned long long>(c.n), cmean, cabs, crms, cstd,
                cf01, cf05, cchg, cadj);
        }
    }
    // Population interval rows.
    double avg_alive = g_pop_period_ticks
        ? g_pop_alive_sum / static_cast<double>(g_pop_period_ticks) : 0.0;
    double avg_energy = g_pop_alive_obs
        ? g_pop_energy_sum / static_cast<double>(g_pop_alive_obs) : 0.0;
    write_population_row("period", period, tick_no, "alive_end", static_cast<double>(g_pop_alive_end));
    write_population_row("period", period, tick_no, "avg_alive", avg_alive);
    write_population_row("period", period, tick_no, "births_repro", static_cast<double>(g_period_births));
    write_population_row("period", period, tick_no, "deaths", static_cast<double>(g_period_deaths));
    write_population_row("period", period, tick_no, "seed_adds", static_cast<double>(g_period_seed_adds));
    write_population_row("period", period, tick_no, "avg_energy", avg_energy);

    reset_period_memory();
    reset_period_population();

    if ((tick_no % BEHAVIOR_INTERVAL) == 0u) {
        uint32_t start = tick_no - static_cast<uint32_t>(BEHAVIOR_INTERVAL) + 1u;
        long long interval_id = static_cast<long long>(g_behavior_interval_index);
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            for (int a = 0; a < ACTION_OUT; ++a)
                write_behavior_pair("interval", interval_id, start, tick_no, k, out_target_names[a], g_b_mem_out[k][a]);
            for (int a = 0; a < ACTION_COUNT; ++a)
                write_behavior_pair("interval", interval_id, start, tick_no, k, succ_target_names[a], g_b_mem_succ[k][a]);
            write_behavior_pair("interval", interval_id, start, tick_no, k, "delta_energy", g_b_mem_denergy[k]);
            for (int f = 0; f < 4; ++f)
                write_behavior_pair("interval", interval_id, start, tick_no, k, sensor_names[f], g_b_mem_sensor[k][f]);
        }
        for (int f = 0; f < 4; ++f) {
            for (int a = 0; a < ACTION_OUT; ++a) {
                char target[64];
                std::snprintf(target, sizeof(target), "%s_to_%s", sensor_names[f], out_target_names[a]);
                write_behavior_pair("interval", interval_id, start, tick_no, -1, target, g_b_sen_out[f][a]);
            }
        }
        g_behavior_interval_index++;
        reset_behavior();
    }
}

void exp_finish(uint32_t tick_no) {
    if (!g_log) return;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        write_behavior_pair("run", -1, 1u, tick_no, k, "lifespan_corr", g_life_corr[k]);
    }
    double mean_lifespan = g_dead_count ? g_lifespan_sum / static_cast<double>(g_dead_count) : 0.0;
    write_population_row("run", -1, tick_no, "final_alive", static_cast<double>(g_final_alive));
    write_population_row("run", -1, tick_no, "total_births_repro", static_cast<double>(g_births_total));
    write_population_row("run", -1, tick_no, "total_deaths", static_cast<double>(g_deaths_total));
    write_population_row("run", -1, tick_no, "total_seed_adds", static_cast<double>(g_seed_adds_total));
    write_population_row("run", -1, tick_no, "mean_lifespan_dead", mean_lifespan);
    write_population_row("run", -1, tick_no, "max_lifespan_dead", static_cast<double>(g_max_lifespan));
    write_population_row("run", -1, tick_no, "max_age_seen", static_cast<double>(g_max_age_seen));
    write_population_row("run", -1, tick_no, "reproducers_total", static_cast<double>(g_reproducers_total));
    write_population_row("run", -1, tick_no, "total_new_ids", static_cast<double>(g_new_ids_total));
    if (g_f_metrics) { std::fclose(g_f_metrics); g_f_metrics = nullptr; }
    if (g_f_channels) { std::fclose(g_f_channels); g_f_channels = nullptr; }
    if (g_f_behavior) { std::fclose(g_f_behavior); g_f_behavior = nullptr; }
    if (g_f_population) { std::fclose(g_f_population); g_f_population = nullptr; }
    if (g_f_config) { std::fclose(g_f_config); g_f_config = nullptr; }
    g_log = false;
}
