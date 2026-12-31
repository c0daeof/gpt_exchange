#include "memory_scale_diag.h"
#include "fixed.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <climits>

bool g_ms_enabled = false;
uint64_t g_ms_hidden_evals = 0, g_ms_hidden_mul_ov = 0, g_ms_hidden_add_ov = 0, g_ms_hidden_evals_ov = 0;
uint64_t g_ms_output_evals = 0, g_ms_output_mul_ov = 0, g_ms_output_add_ov = 0, g_ms_output_evals_ov = 0;

static constexpr int RING = 32;
static constexpr int NLAG = 5;
static const int LAGS[NLAG] = {1, 2, 4, 8, 16};
static constexpr uint32_t DIVERSITY_SAMPLE_INTERVAL = 500u;
static constexpr uint32_t BEHAVIOR_INTERVAL = 10000u;
static constexpr uint32_t BEHAVIOR_SAMPLE_INTERVAL = 100u;
static constexpr double NEAR_DUP_EPS = 0.01;
static constexpr int TARGET_SAME = 0;
static constexpr int TARGET_NEXT = 1;

static inline double fx(int32_t v) { return static_cast<double>(v) / 65536.0; }
static inline int64_t abs64(int64_t v) { return v < 0 ? -v : v; }
static inline double dabs(double v) { return v < 0.0 ? -v : v; }
static inline double frac_u(uint64_t a, uint64_t n) { return n ? static_cast<double>(a) / static_cast<double>(n) : 0.0; }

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
        double c = (dn * sxy - sx * sy) / __builtin_sqrt(vx * vy);
        if (c > 1.0) c = 1.0;
        if (c < -1.0) c = -1.0;
        return c;
    }
};

struct MemStats {
    uint64_t n;
    double sum, abs_sum, sq_sum;
    int32_t minv, maxv;
    uint64_t gt01, gt05, gt09, pos, neg, zero;
    uint64_t sign_trans, sign_flips;
    double delta_abs_sum;
    uint64_t delta_n;
    PairStat lag[NLAG];
    void reset() {
        std::memset(this, 0, sizeof(*this));
        for (int i = 0; i < NLAG; ++i) lag[i].reset();
    }
    void add_value(int32_t v) {
        if (n == 0) { minv = maxv = v; }
        else { if (v < minv) minv = v; if (v > maxv) maxv = v; }
        n++;
        double d = fx(v);
        sum += d;
        double ad = dabs(d);
        abs_sum += ad;
        sq_sum += d * d;
        if (ad > 0.1) gt01++;
        if (ad > 0.5) gt05++;
        if (ad > 0.9) gt09++;
        if (v > 0) pos++;
        else if (v < 0) neg++;
        else zero++;
    }
    void add_delta_sign(int32_t prev, int32_t cur) {
        double pr = fx(prev), cu = fx(cur);
        delta_abs_sum += dabs(cu - pr);
        delta_n++;
        int sp = prev > 0 ? 1 : (prev < 0 ? -1 : 0);
        int sc = cur > 0 ? 1 : (cur < 0 ? -1 : 0);
        sign_trans++;
        if (sp != sc) sign_flips++;
    }
    double mean() const { return n ? sum / static_cast<double>(n) : 0.0; }
    double mean_abs() const { return n ? abs_sum / static_cast<double>(n) : 0.0; }
    double rms() const { return n ? __builtin_sqrt(sq_sum / static_cast<double>(n)) : 0.0; }
    double stdv() const {
        if (!n) return 0.0;
        double m = mean();
        double v = sq_sum / static_cast<double>(n) - m * m;
        return __builtin_sqrt(v > 0.0 ? v : 0.0);
    }
    double mean_abs_delta() const { return delta_n ? delta_abs_sum / static_cast<double>(delta_n) : 0.0; }
    double sign_flip_rate() const { return frac_u(sign_flips, sign_trans); }
    double minf() const { return n ? fx(minv) : 0.0; }
    double maxf() const { return n ? fx(maxv) : 0.0; }
};

struct RawOutStats {
    uint64_t n, clamp_count, limit_count;
    double raw_sum, raw_abs_sum, raw_sq_sum;
    int32_t raw_min, raw_max;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(int32_t raw, int32_t stored, uint32_t divisor) {
        if (n == 0) { raw_min = raw_max = raw; }
        else { if (raw < raw_min) raw_min = raw; if (raw > raw_max) raw_max = raw; }
        n++;
        double r = fx(raw);
        raw_sum += r;
        double ar = dabs(r);
        raw_abs_sum += ar;
        raw_sq_sum += r * r;
        if (abs64(raw) > static_cast<int64_t>(divisor) * FIXED_ONE) clamp_count++;
        if (abs64(stored) == FIXED_ONE) limit_count++;
    }
    double raw_mean() const { return n ? raw_sum / static_cast<double>(n) : 0.0; }
    double raw_mean_abs() const { return n ? raw_abs_sum / static_cast<double>(n) : 0.0; }
    double raw_rms() const { return n ? __builtin_sqrt(raw_sq_sum / static_cast<double>(n)) : 0.0; }
    double raw_minf() const { return n ? fx(raw_min) : 0.0; }
    double raw_maxf() const { return n ? fx(raw_max) : 0.0; }
    double clamp_frac() const { return frac_u(clamp_count, n); }
    double limit_frac() const { return frac_u(limit_count, n); }
};

struct PrevOutStats {
    uint64_t n, at_limit, violations, raw_gt1;
    double abs_sum;
    int32_t max_abs;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(int32_t prev, int32_t raw) {
        n++;
        int64_t ap = abs64(prev);
        abs_sum += static_cast<double>(ap) / 65536.0;
        if (ap > max_abs) max_abs = static_cast<int32_t>(ap);
        if (ap == FIXED_ONE) at_limit++;
        if (ap > FIXED_ONE) violations++;
        if (abs64(raw) > FIXED_ONE) raw_gt1++;
    }
    double mean_abs() const { return n ? abs_sum / static_cast<double>(n) : 0.0; }
    double max_absf() const { return fx(max_abs); }
    double at_limit_frac() const { return frac_u(at_limit, n); }
    double raw_gt1_frac() const { return frac_u(raw_gt1, n); }
};

struct DivStats {
    uint64_t samples;
    double pair_dist_sum, near_org_sum, near_pair_sum;
    double ch_std_sum[MEMORY_CHANNELS];
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(double pair_dist, double near_org, double near_pair, const double ch_std[MEMORY_CHANNELS]) {
        samples++;
        pair_dist_sum += pair_dist;
        near_org_sum += near_org;
        near_pair_sum += near_pair;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) ch_std_sum[k] += ch_std[k];
    }
    double pair_dist() const { return samples ? pair_dist_sum / static_cast<double>(samples) : 0.0; }
    double near_org() const { return samples ? near_org_sum / static_cast<double>(samples) : 0.0; }
    double near_pair() const { return samples ? near_pair_sum / static_cast<double>(samples) : 0.0; }
    double channel_std() const {
        if (!samples) return 0.0;
        double s = 0.0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) s += ch_std_sum[k] / static_cast<double>(samples);
        return s / static_cast<double>(MEMORY_CHANNELS);
    }
};

struct OrgTrack {
    bool active;
    uint16_t id;
    bool reproduced;
    uint64_t mem_samples;
    double mem_abs_sum[MEMORY_CHANNELS];
    void reset() { std::memset(this, 0, sizeof(*this)); }
};

struct PendingBehavior {
    bool valid;
    uint16_t id;
    uint32_t tick;
    double mem[MEMORY_CHANNELS];
    double sensors[4];
    void reset() { std::memset(this, 0, sizeof(*this)); }
};

static char g_run_id[80], g_variant[16];
static uint32_t g_divisor = 1;
static uint32_t g_world_seed = 0, g_pop_seed = 0, g_total_ticks = 0;
static int g_logging = 0;

static FILE* g_f_metrics = nullptr;
static FILE* g_f_channels = nullptr;
static FILE* g_f_behavior = nullptr;
static FILE* g_f_population = nullptr;
static FILE* g_f_raw = nullptr;
static FILE* g_f_config = nullptr;
static FILE* g_f_summary = nullptr;

static MemStats g_ch_per[MEMORY_CHANNELS], g_ch_global[MEMORY_CHANNELS];
static MemStats g_all_per, g_all_global;
static RawOutStats g_raw_ch_per[MEMORY_CHANNELS], g_raw_ch_global[MEMORY_CHANNELS];
static RawOutStats g_raw_all_per, g_raw_all_global;
static PrevOutStats g_prev_per, g_prev_global;
static DivStats g_div_per, g_div_global;

static fixed g_hist[POP_MAX][RING][MEMORY_CHANNELS];
static uint32_t g_hist_head[POP_MAX], g_hist_valid[POP_MAX];
static uint16_t g_hist_id[POP_MAX];
static uint32_t g_hist_tick[POP_MAX];

static PairStat g_b_mem_out[MEMORY_CHANNELS][ACTION_OUT], g_b_mem_out_all[ACTION_OUT];
static PairStat g_b_mem_out_next[MEMORY_CHANNELS][ACTION_OUT], g_b_mem_out_next_all[ACTION_OUT];
static PairStat g_b_mem_succ_next[MEMORY_CHANNELS][ACTION_COUNT], g_b_mem_succ_next_all[ACTION_COUNT];
static PairStat g_b_mem_denergy_same[MEMORY_CHANNELS], g_b_mem_denergy_same_all;
static PairStat g_b_mem_denergy_next[MEMORY_CHANNELS], g_b_mem_denergy_next_all;
static PairStat g_b_sen_out[4][ACTION_OUT], g_b_sen_out_next[4][ACTION_OUT];
static PendingBehavior g_pending[POP_MAX];
static OrgTrack g_track[POP_MAX];
static PairStat g_life_corr[MEMORY_CHANNELS], g_life_corr_all;
static uint64_t g_behavior_interval_index = 0;

static uint64_t g_period_org_ticks = 0;
static uint64_t g_period_seed_adds = 0;
static double g_pop_period_ticks = 0.0;
static double g_pop_alive_sum = 0.0;
static double g_pop_energy_sum = 0.0;
static uint64_t g_pop_alive_obs = 0;
static uint64_t g_pop_alive_end = 0;
static uint64_t g_period_births = 0;
static uint64_t g_period_deaths = 0;

static uint64_t g_births_total = 0, g_deaths_total = 0, g_seed_adds_total = 0, g_reproducers_total = 0;
static uint64_t g_dead_count = 0;
static double g_lifespan_sum = 0.0;
static uint32_t g_max_lifespan = 0, g_max_age_seen = 0;
static uint64_t g_final_alive = 0;
static double g_total_alive_sum = 0.0, g_total_energy_sum = 0.0;
static uint64_t g_total_ticks_obs = 0, g_total_alive_obs = 0;

static uint64_t g_last_hidden_evals = 0, g_last_hidden_mul_ov = 0, g_last_hidden_add_ov = 0, g_last_hidden_evals_ov = 0;
static uint64_t g_last_output_evals = 0, g_last_output_mul_ov = 0, g_last_output_add_ov = 0, g_last_output_evals_ov = 0;

static const char* out_names[ACTION_OUT] = {"out0_turn", "out1_speed", "out2_eat", "out3_dig", "out4_build"};
static const char* succ_names[ACTION_COUNT] = {"move_ok", "eat_ok", "dig_ok", "build_ok"};

static void reset_period() {
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        g_ch_per[k].reset();
        g_raw_ch_per[k].reset();
    }
    g_all_per.reset();
    g_raw_all_per.reset();
    g_prev_per.reset();
    g_div_per.reset();
    g_period_org_ticks = 0;
    g_period_seed_adds = 0;
    g_pop_period_ticks = 0.0;
    g_pop_alive_sum = 0.0;
    g_pop_energy_sum = 0.0;
    g_pop_alive_obs = 0;
    g_pop_alive_end = 0;
    g_period_births = 0;
    g_period_deaths = 0;
}

static void reset_behavior() {
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        for (int a = 0; a < ACTION_OUT; ++a) {
            g_b_mem_out[k][a].reset();
            g_b_mem_out_next[k][a].reset();
        }
        for (int a = 0; a < ACTION_COUNT; ++a) g_b_mem_succ_next[k][a].reset();
        g_b_mem_denergy_same[k].reset();
        g_b_mem_denergy_next[k].reset();
    }
    for (int a = 0; a < ACTION_OUT; ++a) {
        g_b_mem_out_all[a].reset();
        g_b_mem_out_next_all[a].reset();
    }
    for (int a = 0; a < ACTION_COUNT; ++a) g_b_mem_succ_next_all[a].reset();
    g_b_mem_denergy_same_all.reset();
    g_b_mem_denergy_next_all.reset();
    for (int f = 0; f < 4; ++f)
        for (int a = 0; a < ACTION_OUT; ++a) {
            g_b_sen_out[f][a].reset();
            g_b_sen_out_next[f][a].reset();
        }
}

void ms_init(const char* run_id, const char* variant, uint32_t divisor,
             uint32_t world_seed, uint32_t pop_seed, uint32_t total_ticks, int logging) {
    std::memset(g_run_id, 0, sizeof(g_run_id));
    std::memset(g_variant, 0, sizeof(g_variant));
    if (run_id) std::strncpy(g_run_id, run_id, sizeof(g_run_id) - 1);
    if (variant) std::strncpy(g_variant, variant, sizeof(g_variant) - 1);
    g_divisor = divisor;
    g_world_seed = world_seed;
    g_pop_seed = pop_seed;
    g_total_ticks = total_ticks;
    g_logging = logging;
    g_ms_enabled = (logging != 0);
    g_ms_hidden_evals = g_ms_hidden_mul_ov = g_ms_hidden_add_ov = g_ms_hidden_evals_ov = 0;
    g_ms_output_evals = g_ms_output_mul_ov = g_ms_output_add_ov = g_ms_output_evals_ov = 0;
    g_last_hidden_evals = g_last_hidden_mul_ov = g_last_hidden_add_ov = g_last_hidden_evals_ov = 0;
    g_last_output_evals = g_last_output_mul_ov = g_last_output_add_ov = g_last_output_evals_ov = 0;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        g_ch_per[k].reset(); g_ch_global[k].reset();
        g_raw_ch_per[k].reset(); g_raw_ch_global[k].reset();
        g_life_corr[k].reset();
    }
    g_all_per.reset(); g_all_global.reset();
    g_raw_all_per.reset(); g_raw_all_global.reset();
    g_prev_per.reset(); g_prev_global.reset();
    g_div_per.reset(); g_div_global.reset();
    g_life_corr_all.reset();
    for (int i = 0; i < POP_MAX; ++i) {
        g_hist_head[i] = 0; g_hist_valid[i] = 0; g_hist_id[i] = 0; g_hist_tick[i] = 0;
        g_track[i].reset();
        g_pending[i].reset();
        for (int r = 0; r < RING; ++r)
            for (int k = 0; k < MEMORY_CHANNELS; ++k) g_hist[i][r][k] = 0;
    }
    reset_period();
    reset_behavior();
    g_behavior_interval_index = 0;
    g_births_total = g_deaths_total = g_seed_adds_total = g_reproducers_total = 0;
    g_dead_count = 0;
    g_lifespan_sum = 0.0;
    g_max_lifespan = g_max_age_seen = 0;
    g_final_alive = 0;
    g_total_alive_sum = g_total_energy_sum = 0.0;
    g_total_ticks_obs = g_total_alive_obs = 0;
    if (!g_ms_enabled) return;

    g_f_metrics = std::fopen("memory_metrics.csv", "w");
    g_f_channels = std::fopen("memory_channels.csv", "w");
    g_f_behavior = std::fopen("memory_behavior.csv", "w");
    g_f_population = std::fopen("population.csv", "w");
    g_f_raw = std::fopen("raw_outputs.csv", "w");
    g_f_config = std::fopen("experiment_config.csv", "w");
    g_f_summary = std::fopen("summary_metrics.csv", "w");
    const char* meta = "run_id,variant,divisor,world_seed,population_seed";
    if (g_f_metrics) {
        std::fprintf(g_f_metrics, "%s,period,start_tick,end_tick,org_ticks,values,"
                     "mean,mean_abs,rms,std,min,max,frac_gt_0_1,frac_gt_0_5,frac_gt_0_9,"
                     "sign_flip_rate,mean_abs_delta,adjacent_corr,corr_lag2,corr_lag4,"
                     "corr_lag8,corr_lag16,diversity_samples,mean_pairwise_dist,"
                     "mean_channel_std,near_dup_org_frac,near_dup_pair_frac,"
                     "channel_mean_abs_range,channel_mean_abs_std\n", meta);
    }
    if (g_f_channels) {
        std::fprintf(g_f_channels, "%s,period,channel,values,mean,mean_abs,rms,std,min,max,"
                     "frac_gt_0_1,frac_gt_0_5,frac_gt_0_9,sign_flip_rate,mean_abs_delta,"
                     "adjacent_corr,corr_lag2,corr_lag4,corr_lag8,corr_lag16,"
                     "diversity_std_across_orgs\n", meta);
    }
    if (g_f_behavior) {
        std::fprintf(g_f_behavior, "%s,scope,interval,start_tick,end_tick,channel,target,"
                     "corr,n_pairs\n", meta);
    }
    if (g_f_population) {
        std::fprintf(g_f_population, "%s,scope,period,tick,metric,value\n", meta);
    }
    if (g_f_raw) {
        std::fprintf(g_f_raw, "%s,period,start_tick,end_tick,org_ticks,"
                     "raw_mean,raw_mean_abs,raw_rms,raw_min,raw_max,"
                     "stored_mean_abs,stored_rms,stored_min,stored_max,clamp_frac,"
                     "stored_at_limit_frac", meta);
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            std::fprintf(g_f_raw, ",raw%d_mean_abs,raw%d_rms,raw%d_min,raw%d_max,"
                         "stored%d_mean_abs,stored%d_rms,stored%d_min,stored%d_max,"
                         "clamp%d_frac,stored%d_at_limit_frac",
                         k, k, k, k, k, k, k, k, k, k);
        }
        std::fputs(",hidden_evals,hidden_mul_ov,hidden_add_ov,hidden_eval_ov,"
                   "hidden_eval_ov_frac,output_evals,output_mul_ov,output_add_ov,"
                   "output_eval_ov,output_eval_ov_frac,total_overflow_events,"
                   "prev_values,prev_mean_abs,prev_max_abs,prev_at_limit_frac,"
                   "prev_violation_count,prev_raw_gt1_frac\n", g_f_raw);
    }
    if (g_f_config) {
        std::fputs("run_id,variant,divisor,world_seed,population_seed,total_ticks,IN,HID,OUT,"
                   "ACTION_OUT,MEMORY_CHANNELS,POP_MAX,logging,diversity_sample_interval,"
                   "behavior_interval,behavior_sample_interval,memory_write_formula,"
                   "memory_clamp_min,memory_clamp_max,prev_out_clamp_min,prev_out_clamp_max,"
                   "near_dup_eps\n", g_f_config);
        std::fprintf(g_f_config, "%s,%s,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,"
                     "clamp_fixed_div_out5_12_by_divisor,-1.0,1.0,-1.0,1.0,%.6f\n",
                     g_run_id, g_variant, g_divisor, g_world_seed, g_pop_seed, g_total_ticks,
                     IN, HID, OUT, ACTION_OUT, MEMORY_CHANNELS, POP_MAX, g_logging,
                     DIVERSITY_SAMPLE_INTERVAL, BEHAVIOR_INTERVAL, BEHAVIOR_SAMPLE_INTERVAL,
                     NEAR_DUP_EPS);
    }
    if (g_f_summary) {
        std::fprintf(g_f_summary, "%s,total_ticks,org_ticks,"
                     "mean,mean_abs,rms,std,min,max,frac_gt_0_1,frac_gt_0_5,frac_gt_0_9,"
                     "sign_flip_rate,mean_abs_delta,adjacent_corr,corr_lag2,corr_lag4,"
                     "corr_lag8,corr_lag16,diversity_samples,mean_pairwise_dist,"
                     "mean_channel_std,near_dup_org_frac,near_dup_pair_frac,"
                     "channel_mean_abs_range,channel_mean_abs_std,"
                     "raw_mean,raw_mean_abs,raw_rms,raw_min,raw_max,stored_mean_abs,"
                     "stored_rms,clamp_frac,stored_at_limit_frac,"
                     "hidden_evals,hidden_mul_ov,hidden_add_ov,hidden_eval_ov,"
                     "hidden_eval_ov_frac,output_evals,output_mul_ov,output_add_ov,"
                     "output_eval_ov,output_eval_ov_frac,total_overflow_events,"
                     "prev_values,prev_mean_abs,prev_max_abs,prev_at_limit_frac,"
                     "prev_violation_count,prev_raw_gt1_frac", meta);
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            std::fprintf(g_f_summary, ",ch%d_mean,ch%d_mean_abs,ch%d_rms,ch%d_std,ch%d_min,"
                         "ch%d_max,ch%d_frac_gt_0_1,ch%d_frac_gt_0_5,ch%d_frac_gt_0_9,"
                         "ch%d_sign_flip_rate,ch%d_mean_abs_delta,ch%d_adjacent_corr,"
                         "ch%d_corr_lag2,ch%d_corr_lag4,ch%d_corr_lag8,ch%d_corr_lag16,"
                         "ch%d_raw_mean_abs,ch%d_raw_rms,ch%d_clamp_frac,ch%d_stored_at_limit_frac",
                         k,k,k,k,k,k,k,k,k,k,k,k,k,k,k,k,k,k,k,k);
        }
        std::fputc('\n', g_f_summary);
    }
}

void ms_register_initial(const Organism* orgs, int pop_max) {
    if (!g_ms_enabled) return;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        g_track[i].reset();
        g_track[i].active = true;
        g_track[i].id = orgs[i].id;
    }
}

static void sample_diversity(const Organism* orgs, int pop_max) {
    static double vec[POP_MAX][MEMORY_CHANNELS];
    int n = 0;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) vec[n][k] = fx(orgs[i].memory[k]);
        n++;
    }
    if (n < 2) return;
    static bool near_org[POP_MAX];
    for (int i = 0; i < n; ++i) near_org[i] = false;
    double pair_sum = 0.0;
    uint64_t near_pairs = 0, pairs = 0;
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
    double ch_std[MEMORY_CHANNELS];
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
        ch_std[k] = __builtin_sqrt(var > 0.0 ? var : 0.0);
    }
    double pair_dist = pairs ? pair_sum / static_cast<double>(pairs) : 0.0;
    double near_pair = pairs ? static_cast<double>(near_pairs) / static_cast<double>(pairs) : 0.0;
    double near_org_f = static_cast<double>(near_org_count) / static_cast<double>(n);
    g_div_per.add(pair_dist, near_org_f, near_pair, ch_std);
    g_div_global.add(pair_dist, near_org_f, near_pair, ch_std);
}

void ms_after_act(int slot, const Organism& o, const fixed in[IN], const fixed out[OUT],
                  fixed energy_before, uint32_t tick_no) {
    if (!g_ms_enabled) return;
    if (!o.alive || slot < 0 || slot >= POP_MAX) return;
    OrgTrack& tr = g_track[slot];
    if (!tr.active || tr.id != o.id) {
        tr.reset();
        tr.active = true;
        tr.id = o.id;
    }
    bool consecutive = g_hist_id[slot] == o.id && g_hist_tick[slot] + 1u == tick_no && g_hist_valid[slot] > 0;
    if (!consecutive) { g_hist_valid[slot] = 0; g_hist_head[slot] = 0; }
    uint32_t head = g_hist_head[slot];
    uint32_t valid = g_hist_valid[slot];
    double mv[MEMORY_CHANNELS];
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        int32_t memv = o.memory[k];
        int32_t rawv = out[OUT_MEMORY_BASE + k];
        mv[k] = fx(memv);
        MemStats& c = g_ch_per[k];
        c.add_value(memv);
        g_ch_global[k].add_value(memv);
        g_all_per.add_value(memv);
        g_all_global.add_value(memv);
        if (consecutive && valid >= 1) {
            int32_t prev = g_hist[slot][(head - 1u + RING) % RING][k];
            c.add_delta_sign(prev, memv);
            g_ch_global[k].add_delta_sign(prev, memv);
            g_all_per.add_delta_sign(prev, memv);
            g_all_global.add_delta_sign(prev, memv);
        }
        for (int li = 0; li < NLAG; ++li) {
            if (consecutive && valid >= static_cast<uint32_t>(LAGS[li])) {
                int32_t pv = g_hist[slot][(head - static_cast<uint32_t>(LAGS[li]) + RING) % RING][k];
                double x = fx(pv), y = mv[k];
                c.lag[li].add(x, y);
                g_ch_global[k].lag[li].add(x, y);
                g_all_per.lag[li].add(x, y);
                g_all_global.lag[li].add(x, y);
            }
        }
        g_raw_ch_per[k].add(rawv, memv, g_divisor);
        g_raw_ch_global[k].add(rawv, memv, g_divisor);
        g_raw_all_per.add(rawv, memv, g_divisor);
        g_raw_all_global.add(rawv, memv, g_divisor);
        tr.mem_abs_sum[k] += dabs(mv[k]);
    }
    tr.mem_samples++;
    g_period_org_ticks++;
    head = (head + 1u) % RING;
    valid = valid < RING ? valid + 1u : RING;
    g_hist_head[slot] = head;
    g_hist_valid[slot] = valid;
    g_hist_id[slot] = o.id;
    g_hist_tick[slot] = tick_no;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) g_hist[slot][(head + RING - 1u) % RING][k] = o.memory[k];

    double memread[MEMORY_CHANNELS];
    for (int k = 0; k < MEMORY_CHANNELS; ++k) memread[k] = fx(in[IN_MEMORY_BASE + k]);
    double outv[ACTION_OUT];
    for (int a = 0; a < ACTION_OUT; ++a) outv[a] = fx(out[a]);
    double succ[ACTION_COUNT];
    for (int a = 0; a < ACTION_COUNT; ++a) succ[a] = (o.last_action_result[a] == 1) ? 1.0 : 0.0;
    double dE = static_cast<double>(static_cast<int64_t>(o.energy) - static_cast<int64_t>(energy_before)) / 65536.0;
    double sensors[4] = {
        fx(in[2]), fx(in[5]), fx(in[IN_FOOD_UNDER]), fx(in[39])
    };

    PendingBehavior& pb = g_pending[slot];
    if (pb.valid) {
        if (pb.id == o.id && pb.tick + 1u == tick_no) {
            for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                for (int a = 0; a < ACTION_OUT; ++a) {
                    g_b_mem_out_next[k][a].add(pb.mem[k], outv[a]);
                    g_b_mem_out_next_all[a].add(pb.mem[k], outv[a]);
                }
                for (int a = 0; a < ACTION_COUNT; ++a) {
                    g_b_mem_succ_next[k][a].add(pb.mem[k], succ[a]);
                    g_b_mem_succ_next_all[a].add(pb.mem[k], succ[a]);
                }
                g_b_mem_denergy_next[k].add(pb.mem[k], dE);
                g_b_mem_denergy_next_all.add(pb.mem[k], dE);
            }
            for (int f = 0; f < 4; ++f)
                for (int a = 0; a < ACTION_OUT; ++a)
                    g_b_sen_out_next[f][a].add(pb.sensors[f], outv[a]);
            pb.valid = false;
        } else if (pb.id != o.id || pb.tick + 1u < tick_no) {
            pb.valid = false;
        }
    }
    if ((tick_no % BEHAVIOR_SAMPLE_INTERVAL) == 0u) {
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            for (int a = 0; a < ACTION_OUT; ++a) {
                g_b_mem_out[k][a].add(memread[k], outv[a]);
                g_b_mem_out_all[a].add(memread[k], outv[a]);
            }
            g_b_mem_denergy_same[k].add(memread[k], dE);
            g_b_mem_denergy_same_all.add(memread[k], dE);
        }
        for (int f = 0; f < 4; ++f)
            for (int a = 0; a < ACTION_OUT; ++a) g_b_sen_out[f][a].add(sensors[f], outv[a]);
        pb.valid = true;
        pb.id = o.id;
        pb.tick = tick_no;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) pb.mem[k] = memread[k];
        for (int f = 0; f < 4; ++f) pb.sensors[f] = sensors[f];
    }
}

void ms_after_store_prev(int slot, const Organism& o, const fixed out[OUT], uint32_t tick_no) {
    (void)slot; (void)tick_no;
    if (!g_ms_enabled) return;
    for (int k = 0; k < ACTION_OUT; ++k) {
        g_prev_per.add(o.prev_out[k], out[k]);
        g_prev_global.add(o.prev_out[k], out[k]);
    }
}

void ms_on_death(int slot, const Organism& o, uint32_t tick_no) {
    (void)tick_no;
    if (!g_ms_enabled) return;
    g_deaths_total++;
    g_period_deaths++;
    if (o.age > g_max_age_seen) g_max_age_seen = o.age;
    if (slot >= 0 && slot < POP_MAX) {
        g_pending[slot].reset();
        OrgTrack& tr = g_track[slot];
        if (tr.active && tr.id == o.id) {
            uint32_t lifespan = o.age;
            g_dead_count++;
            g_lifespan_sum += static_cast<double>(lifespan);
            if (lifespan > g_max_lifespan) g_max_lifespan = lifespan;
            double all_abs = 0.0;
            for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                double avg_abs = tr.mem_samples > 0
                    ? tr.mem_abs_sum[k] / static_cast<double>(tr.mem_samples) : 0.0;
                g_life_corr[k].add(avg_abs, static_cast<double>(lifespan));
                all_abs += avg_abs;
            }
            all_abs /= static_cast<double>(MEMORY_CHANNELS);
            g_life_corr_all.add(all_abs, static_cast<double>(lifespan));
            tr.active = false;
        }
    }
}

void ms_on_reproduce(int slot, uint16_t id, uint32_t tick_no) {
    (void)tick_no;
    if (!g_ms_enabled) return;
    g_births_total++;
    g_period_births++;
    if (slot >= 0 && slot < POP_MAX) {
        OrgTrack& tr = g_track[slot];
        if (!tr.active || tr.id != id) {
            tr.reset();
            tr.active = true;
            tr.id = id;
        }
        if (!tr.reproduced) {
            tr.reproduced = true;
            g_reproducers_total++;
        }
    }
}

void ms_after_tick(uint32_t tick_no, const Organism* orgs, int pop_max, int seed_adds) {
    if (!g_ms_enabled) return;
    int alive = 0;
    double esum = 0.0;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        alive++;
        esum += fx(orgs[i].energy);
        if (orgs[i].age > g_max_age_seen) g_max_age_seen = orgs[i].age;
        OrgTrack& tr = g_track[i];
        if (!tr.active || tr.id != orgs[i].id) {
            tr.reset();
            tr.active = true;
            tr.id = orgs[i].id;
        }
    }
    g_total_ticks_obs++;
    g_total_alive_sum += static_cast<double>(alive);
    g_total_alive_obs += static_cast<uint64_t>(alive);
    g_total_energy_sum += esum;
    g_pop_period_ticks += 1.0;
    g_pop_alive_sum += static_cast<double>(alive);
    g_pop_energy_sum += esum;
    g_pop_alive_obs += static_cast<uint64_t>(alive);
    g_pop_alive_end = static_cast<uint64_t>(alive);
    g_final_alive = static_cast<uint64_t>(alive);
    g_period_seed_adds += static_cast<uint64_t>(seed_adds);
    g_seed_adds_total += static_cast<uint64_t>(seed_adds);
    if ((tick_no % DIVERSITY_SAMPLE_INTERVAL) == 0u) sample_diversity(orgs, pop_max);
}

static void write_behavior_pair(const char* scope, long long interval, uint32_t start_tick,
                                uint32_t end_tick, int channel, const char* target, const PairStat& ps) {
    if (!g_f_behavior) return;
    std::fprintf(g_f_behavior, "%s,%s,%u,%u,%u,%s,%lld,%u,%u,%d,%s,%.6f,%llu\n",
                 g_run_id, g_variant, g_divisor, g_world_seed, g_pop_seed,
                 scope, interval, start_tick, end_tick, channel, target, ps.corr(),
                 static_cast<unsigned long long>(ps.n));
}

static void write_population_row(const char* scope, long long period, uint32_t tick,
                                 const char* metric, double value) {
    if (!g_f_population) return;
    std::fprintf(g_f_population, "%s,%s,%u,%u,%u,%s,%lld,%u,%s,%.6f\n",
                 g_run_id, g_variant, g_divisor, g_world_seed, g_pop_seed,
                 scope, period, tick, metric, value);
}

void ms_flush_period(int period, uint32_t tick_no) {
    if (!g_ms_enabled) return;
    uint32_t start_tick = tick_no >= static_cast<uint32_t>(GENERATION_PERIOD)
        ? tick_no - static_cast<uint32_t>(GENERATION_PERIOD) + 1u : 1u;
    uint64_t values = g_all_per.n;
    uint64_t org_ticks = values / MEMORY_CHANNELS;
    double ch_mean_abs_min = 0.0, ch_mean_abs_max = 0.0, ch_mean_abs_sum = 0.0;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        double ma = g_ch_per[k].mean_abs();
        if (k == 0) { ch_mean_abs_min = ch_mean_abs_max = ma; }
        else { if (ma < ch_mean_abs_min) ch_mean_abs_min = ma; if (ma > ch_mean_abs_max) ch_mean_abs_max = ma; }
        ch_mean_abs_sum += ma;
    }
    double ch_mean_abs_avg = ch_mean_abs_sum / static_cast<double>(MEMORY_CHANNELS);
    double ch_mean_abs_var = 0.0;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        double d = g_ch_per[k].mean_abs() - ch_mean_abs_avg;
        ch_mean_abs_var += d * d;
    }
    double ch_mean_abs_std = __builtin_sqrt(ch_mean_abs_var / static_cast<double>(MEMORY_CHANNELS));
    double ch_range = ch_mean_abs_max - ch_mean_abs_min;
    if (g_f_metrics) {
        std::fprintf(g_f_metrics, "%s,%s,%u,%u,%u,%d,%u,%u,%llu,%llu,"
                     "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                     "%.6f,%.6f,%.6f,%.6f,%.6f,%llu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                     g_run_id, g_variant, g_divisor, g_world_seed, g_pop_seed,
                     period, start_tick, tick_no,
                     static_cast<unsigned long long>(org_ticks), static_cast<unsigned long long>(values),
                     g_all_per.mean(), g_all_per.mean_abs(), g_all_per.rms(), g_all_per.stdv(),
                     g_all_per.minf(), g_all_per.maxf(),
                     frac_u(g_all_per.gt01, g_all_per.n), frac_u(g_all_per.gt05, g_all_per.n),
                     frac_u(g_all_per.gt09, g_all_per.n), g_all_per.sign_flip_rate(),
                     g_all_per.mean_abs_delta(), g_all_per.lag[0].corr(),
                     g_all_per.lag[1].corr(), g_all_per.lag[2].corr(),
                     g_all_per.lag[3].corr(), g_all_per.lag[4].corr(),
                     static_cast<unsigned long long>(g_div_per.samples),
                     g_div_per.pair_dist(), g_div_per.channel_std(),
                     g_div_per.near_org(), g_div_per.near_pair(), ch_range, ch_mean_abs_std);
    }
    if (g_f_channels) {
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            const MemStats& c = g_ch_per[k];
            std::fprintf(g_f_channels, "%s,%s,%u,%u,%u,%d,%d,%llu,"
                         "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                         "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                         g_run_id, g_variant, g_divisor, g_world_seed, g_pop_seed,
                         period, k, static_cast<unsigned long long>(c.n),
                         c.mean(), c.mean_abs(), c.rms(), c.stdv(), c.minf(), c.maxf(),
                         frac_u(c.gt01, c.n), frac_u(c.gt05, c.n), frac_u(c.gt09, c.n),
                         c.sign_flip_rate(), c.mean_abs_delta(), c.lag[0].corr(),
                         c.lag[1].corr(), c.lag[2].corr(), c.lag[3].corr(), c.lag[4].corr(),
                         g_div_per.samples ? g_div_per.ch_std_sum[k] / static_cast<double>(g_div_per.samples) : 0.0);
        }
    }
    if (g_f_raw) {
        uint64_t he = g_ms_hidden_evals - g_last_hidden_evals;
        uint64_t hmo = g_ms_hidden_mul_ov - g_last_hidden_mul_ov;
        uint64_t hao = g_ms_hidden_add_ov - g_last_hidden_add_ov;
        uint64_t heo = g_ms_hidden_evals_ov - g_last_hidden_evals_ov;
        uint64_t oe = g_ms_output_evals - g_last_output_evals;
        uint64_t omo = g_ms_output_mul_ov - g_last_output_mul_ov;
        uint64_t oao = g_ms_output_add_ov - g_last_output_add_ov;
        uint64_t oeo = g_ms_output_evals_ov - g_last_output_evals_ov;
        std::fprintf(g_f_raw, "%s,%s,%u,%u,%u,%d,%u,%u,%llu,"
                     "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                     g_run_id, g_variant, g_divisor, g_world_seed, g_pop_seed,
                     period, start_tick, tick_no,
                     static_cast<unsigned long long>(org_ticks),
                     g_raw_all_per.raw_mean(), g_raw_all_per.raw_mean_abs(), g_raw_all_per.raw_rms(),
                     g_raw_all_per.raw_minf(), g_raw_all_per.raw_maxf(),
                     g_all_per.mean_abs(), g_all_per.rms(), g_all_per.minf(), g_all_per.maxf(),
                     g_raw_all_per.clamp_frac(), g_raw_all_per.limit_frac());
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            const RawOutStats& r = g_raw_ch_per[k];
            const MemStats& c = g_ch_per[k];
            std::fprintf(g_f_raw, ",%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                         r.raw_mean_abs(), r.raw_rms(), r.raw_minf(), r.raw_maxf(),
                         c.mean_abs(), c.rms(), c.minf(), c.maxf(),
                         r.clamp_frac(), r.limit_frac());
        }
        std::fprintf(g_f_raw, ",%llu,%llu,%llu,%llu,%.8f,%llu,%llu,%llu,%llu,%.8f,%llu,"
                     "%llu,%.6f,%.6f,%.6f,%llu,%.6f\n",
                     static_cast<unsigned long long>(he), static_cast<unsigned long long>(hmo),
                     static_cast<unsigned long long>(hao), static_cast<unsigned long long>(heo),
                     frac_u(heo, he),
                     static_cast<unsigned long long>(oe), static_cast<unsigned long long>(omo),
                     static_cast<unsigned long long>(oao), static_cast<unsigned long long>(oeo),
                     frac_u(oeo, oe),
                     static_cast<unsigned long long>(hmo + hao + omo + oao),
                     static_cast<unsigned long long>(g_prev_per.n), g_prev_per.mean_abs(),
                     g_prev_per.max_absf(), g_prev_per.at_limit_frac(),
                     static_cast<unsigned long long>(g_prev_per.violations),
                     g_prev_per.raw_gt1_frac());
        g_last_hidden_evals = g_ms_hidden_evals; g_last_hidden_mul_ov = g_ms_hidden_mul_ov;
        g_last_hidden_add_ov = g_ms_hidden_add_ov; g_last_hidden_evals_ov = g_ms_hidden_evals_ov;
        g_last_output_evals = g_ms_output_evals; g_last_output_mul_ov = g_ms_output_mul_ov;
        g_last_output_add_ov = g_ms_output_add_ov; g_last_output_evals_ov = g_ms_output_evals_ov;
    }
    double avg_alive = g_pop_period_ticks > 0.0 ? g_pop_alive_sum / g_pop_period_ticks : 0.0;
    double avg_energy = g_pop_alive_obs ? g_pop_energy_sum / static_cast<double>(g_pop_alive_obs) : 0.0;
    write_population_row("period", period, tick_no, "avg_alive", avg_alive);
    write_population_row("period", period, tick_no, "alive_end", static_cast<double>(g_pop_alive_end));
    write_population_row("period", period, tick_no, "births", static_cast<double>(g_period_births));
    write_population_row("period", period, tick_no, "deaths", static_cast<double>(g_period_deaths));
    write_population_row("period", period, tick_no, "seed_adds", static_cast<double>(g_period_seed_adds));
    write_population_row("period", period, tick_no, "avg_energy", avg_energy);
    if ((tick_no % BEHAVIOR_INTERVAL) == 0u) {
        uint32_t start = tick_no - BEHAVIOR_INTERVAL + 1u;
        long long interval_id = static_cast<long long>(g_behavior_interval_index);
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            for (int a = 0; a < ACTION_OUT; ++a) {
                char nm[64];
                std::snprintf(nm, sizeof(nm), "%s_same", out_names[a]);
                write_behavior_pair("interval", interval_id, start, tick_no, k, nm, g_b_mem_out[k][a]);
                std::snprintf(nm, sizeof(nm), "%s_next", out_names[a]);
                write_behavior_pair("interval", interval_id, start, tick_no, k, nm, g_b_mem_out_next[k][a]);
            }
            for (int a = 0; a < ACTION_COUNT; ++a) {
                char nm[64];
                std::snprintf(nm, sizeof(nm), "%s_next", succ_names[a]);
                write_behavior_pair("interval", interval_id, start, tick_no, k, nm, g_b_mem_succ_next[k][a]);
            }
            write_behavior_pair("interval", interval_id, start, tick_no, k, "delta_energy_same", g_b_mem_denergy_same[k]);
            write_behavior_pair("interval", interval_id, start, tick_no, k, "delta_energy_next", g_b_mem_denergy_next[k]);
        }
        for (int a = 0; a < ACTION_OUT; ++a) {
            char nm[64];
            std::snprintf(nm, sizeof(nm), "%s_same", out_names[a]);
            write_behavior_pair("interval", interval_id, start, tick_no, -2, nm, g_b_mem_out_all[a]);
            std::snprintf(nm, sizeof(nm), "%s_next", out_names[a]);
            write_behavior_pair("interval", interval_id, start, tick_no, -2, nm, g_b_mem_out_next_all[a]);
        }
        for (int a = 0; a < ACTION_COUNT; ++a) {
            char nm[64];
            std::snprintf(nm, sizeof(nm), "%s_next", succ_names[a]);
            write_behavior_pair("interval", interval_id, start, tick_no, -2, nm, g_b_mem_succ_next_all[a]);
        }
        write_behavior_pair("interval", interval_id, start, tick_no, -2, "delta_energy_same", g_b_mem_denergy_same_all);
        write_behavior_pair("interval", interval_id, start, tick_no, -2, "delta_energy_next", g_b_mem_denergy_next_all);
        for (int f = 0; f < 4; ++f) {
            for (int a = 0; a < ACTION_OUT; ++a) {
                char nm[80];
                std::snprintf(nm, sizeof(nm), "sensor_out%d_%s_same", a + 1, out_names[a] + 4);
                write_behavior_pair("interval", interval_id, start, tick_no, -1, nm, g_b_sen_out[f][a]);
                std::snprintf(nm, sizeof(nm), "sensor%d_out%d_%s_next", f, a + 1, out_names[a] + 4);
                write_behavior_pair("interval", interval_id, start, tick_no, -1, nm, g_b_sen_out_next[f][a]);
            }
        }
        g_behavior_interval_index++;
        reset_behavior();
    }
    reset_period();
}

void ms_finish(uint32_t tick_no) {
    if (!g_ms_enabled) return;
    if (g_f_behavior) {
        for (int k = 0; k < MEMORY_CHANNELS; ++k)
            write_behavior_pair("run", -1, 1u, tick_no, k, "lifespan_corr", g_life_corr[k]);
        write_behavior_pair("run", -1, 1u, tick_no, -2, "lifespan_corr", g_life_corr_all);
    }
    double avg_alive = g_total_ticks_obs ? g_total_alive_sum / static_cast<double>(g_total_ticks_obs) : 0.0;
    double avg_energy = g_total_alive_obs ? g_total_energy_sum / static_cast<double>(g_total_alive_obs) : 0.0;
    double mean_lifespan = g_dead_count ? g_lifespan_sum / static_cast<double>(g_dead_count) : 0.0;
    write_population_row("run", -1, tick_no, "avg_alive", avg_alive);
    write_population_row("run", -1, tick_no, "final_alive", static_cast<double>(g_final_alive));
    write_population_row("run", -1, tick_no, "births", static_cast<double>(g_births_total));
    write_population_row("run", -1, tick_no, "deaths", static_cast<double>(g_deaths_total));
    write_population_row("run", -1, tick_no, "seed_adds", static_cast<double>(g_seed_adds_total));
    write_population_row("run", -1, tick_no, "reproducers_total", static_cast<double>(g_reproducers_total));
    write_population_row("run", -1, tick_no, "mean_lifespan_dead", mean_lifespan);
    write_population_row("run", -1, tick_no, "max_lifespan", static_cast<double>(g_max_lifespan));
    write_population_row("run", -1, tick_no, "max_age_seen", static_cast<double>(g_max_age_seen));
    write_population_row("run", -1, tick_no, "avg_energy", avg_energy);

    if (g_f_summary) {
        uint64_t org_ticks = g_all_global.n / MEMORY_CHANNELS;
        double ch_ma_min = 0.0, ch_ma_max = 0.0, ch_ma_sum = 0.0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            double ma = g_ch_global[k].mean_abs();
            if (k == 0) { ch_ma_min = ch_ma_max = ma; }
            else { if (ma < ch_ma_min) ch_ma_min = ma; if (ma > ch_ma_max) ch_ma_max = ma; }
            ch_ma_sum += ma;
        }
        double ch_avg = ch_ma_sum / static_cast<double>(MEMORY_CHANNELS);
        double ch_var = 0.0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            double d = g_ch_global[k].mean_abs() - ch_avg;
            ch_var += d * d;
        }
        double ch_std = __builtin_sqrt(ch_var / static_cast<double>(MEMORY_CHANNELS));
        std::fprintf(g_f_summary, "%s,%s,%u,%u,%u,%u,%llu,"
                     "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                     "%llu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                     "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                     "%llu,%llu,%llu,%llu,%.8f,%llu,%llu,%llu,%llu,%.8f,%llu,"
                     "%llu,%.6f,%.6f,%.6f,%llu,%.6f",
                     g_run_id, g_variant, g_divisor, g_world_seed, g_pop_seed,
                     tick_no, static_cast<unsigned long long>(org_ticks),
                     g_all_global.mean(), g_all_global.mean_abs(), g_all_global.rms(), g_all_global.stdv(),
                     g_all_global.minf(), g_all_global.maxf(),
                     frac_u(g_all_global.gt01, g_all_global.n),
                     frac_u(g_all_global.gt05, g_all_global.n),
                     frac_u(g_all_global.gt09, g_all_global.n),
                     g_all_global.sign_flip_rate(), g_all_global.mean_abs_delta(),
                     g_all_global.lag[0].corr(), g_all_global.lag[1].corr(),
                     g_all_global.lag[2].corr(), g_all_global.lag[3].corr(), g_all_global.lag[4].corr(),
                     static_cast<unsigned long long>(g_div_global.samples),
                     g_div_global.pair_dist(), g_div_global.channel_std(),
                     g_div_global.near_org(), g_div_global.near_pair(),
                     ch_ma_max - ch_ma_min, ch_std,
                     g_raw_all_global.raw_mean(), g_raw_all_global.raw_mean_abs(),
                     g_raw_all_global.raw_rms(), g_raw_all_global.raw_minf(),
                     g_raw_all_global.raw_maxf(),
                     g_all_global.mean_abs(), g_all_global.rms(),
                     g_raw_all_global.clamp_frac(), g_raw_all_global.limit_frac(),
                     static_cast<unsigned long long>(g_ms_hidden_evals),
                     static_cast<unsigned long long>(g_ms_hidden_mul_ov),
                     static_cast<unsigned long long>(g_ms_hidden_add_ov),
                     static_cast<unsigned long long>(g_ms_hidden_evals_ov),
                     frac_u(g_ms_hidden_evals_ov, g_ms_hidden_evals),
                     static_cast<unsigned long long>(g_ms_output_evals),
                     static_cast<unsigned long long>(g_ms_output_mul_ov),
                     static_cast<unsigned long long>(g_ms_output_add_ov),
                     static_cast<unsigned long long>(g_ms_output_evals_ov),
                     frac_u(g_ms_output_evals_ov, g_ms_output_evals),
                     static_cast<unsigned long long>(g_ms_hidden_mul_ov + g_ms_hidden_add_ov +
                                                     g_ms_output_mul_ov + g_ms_output_add_ov),
                     static_cast<unsigned long long>(g_prev_global.n),
                     g_prev_global.mean_abs(), g_prev_global.max_absf(),
                     g_prev_global.at_limit_frac(),
                     static_cast<unsigned long long>(g_prev_global.violations),
                     g_prev_global.raw_gt1_frac());
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            const MemStats& c = g_ch_global[k];
            const RawOutStats& r = g_raw_ch_global[k];
            std::fprintf(g_f_summary, ",%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                         "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                         c.mean(), c.mean_abs(), c.rms(), c.stdv(), c.minf(), c.maxf(),
                         frac_u(c.gt01, c.n), frac_u(c.gt05, c.n), frac_u(c.gt09, c.n),
                         c.sign_flip_rate(), c.mean_abs_delta(), c.lag[0].corr(),
                         c.lag[1].corr(), c.lag[2].corr(), c.lag[3].corr(), c.lag[4].corr(),
                         r.raw_mean_abs(), r.raw_rms(), r.clamp_frac(), r.limit_frac());
        }
        std::fputc('\n', g_f_summary);
    }
    if (g_f_metrics) { std::fclose(g_f_metrics); g_f_metrics = nullptr; }
    if (g_f_channels) { std::fclose(g_f_channels); g_f_channels = nullptr; }
    if (g_f_behavior) { std::fclose(g_f_behavior); g_f_behavior = nullptr; }
    if (g_f_population) { std::fclose(g_f_population); g_f_population = nullptr; }
    if (g_f_raw) { std::fclose(g_f_raw); g_f_raw = nullptr; }
    if (g_f_config) { std::fclose(g_f_config); g_f_config = nullptr; }
    if (g_f_summary) { std::fclose(g_f_summary); g_f_summary = nullptr; }
    g_ms_enabled = false;
}
