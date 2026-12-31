#include "stability_diag.h"
#include "fixed.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <climits>

bool g_sd_enabled = false;
uint64_t g_sd_hidden_evals = 0, g_sd_hidden_evals_ov = 0, g_sd_hidden_mul_ov = 0, g_sd_hidden_add_ov = 0;
uint64_t g_sd_output_evals = 0, g_sd_output_evals_ov = 0, g_sd_output_mul_ov = 0, g_sd_output_add_ov = 0;
uint64_t g_sd_out_evals[OUT] = {};
uint64_t g_sd_out_evals_ov[OUT] = {};
uint64_t g_sd_out_mul_ov[OUT] = {};
uint64_t g_sd_out_add_ov[OUT] = {};

static constexpr uint32_t DIVERSITY_SAMPLE_PERIOD = 500u;
static constexpr double NEAR_DUP_LINF = 0.01;

static inline double fx(int32_t v) { return static_cast<double>(v) / 65536.0; }
static inline double frac_u(uint64_t a, uint64_t n) { return n ? static_cast<double>(a) / static_cast<double>(n) : 0.0; }

struct RawAcc {
    uint64_t n, gt01, gt05, gt1, gt10, gt100, near_min, near_max;
    int64_t sum;
    double abs_sum, sq_sum;
    int32_t minv, maxv;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(int32_t v) {
        if (n == 0) { minv = maxv = v; }
        else { if (v < minv) minv = v; if (v > maxv) maxv = v; }
        n++;
        sum += static_cast<int64_t>(v);
        int64_t av = v < 0 ? -static_cast<int64_t>(v) : static_cast<int64_t>(v);
        abs_sum += static_cast<double>(av);
        double vd = static_cast<double>(v);
        sq_sum += vd * vd;
        if (av > 6554LL) gt01++;
        if (av > 32768LL) gt05++;
        if (av > 65536LL) gt1++;
        if (av > 655360LL) gt10++;
        if (av > 6553600LL) gt100++;
        if (v <= INT32_MIN + 65536) near_min++;
        if (v >= INT32_MAX - 65536) near_max++;
    }
    double mean() const { return n ? static_cast<double>(sum) / static_cast<double>(n) / 65536.0 : 0.0; }
    double mean_abs() const { return n ? abs_sum / static_cast<double>(n) / 65536.0 : 0.0; }
    double rms() const { return n ? __builtin_sqrt(sq_sum / static_cast<double>(n)) / 65536.0 : 0.0; }
    double frac_gt(uint64_t c) const { return frac_u(c, n); }
};

struct MemAcc {
    uint64_t n, gt01, gt05, gt09, gt099, pos, neg, zero;
    int64_t sum;
    double abs_sum, sq_sum;
    int32_t minv, maxv;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(int32_t v) {
        if (n == 0) { minv = maxv = v; }
        else { if (v < minv) minv = v; if (v > maxv) maxv = v; }
        n++;
        sum += static_cast<int64_t>(v);
        int64_t av = v < 0 ? -static_cast<int64_t>(v) : static_cast<int64_t>(v);
        abs_sum += static_cast<double>(av);
        double vd = static_cast<double>(v);
        sq_sum += vd * vd;
        if (av > 6554LL) gt01++;
        if (av > 32768LL) gt05++;
        if (av > 58982LL) gt09++;
        if (av > 64881LL) gt099++;
        if (v > 0) pos++;
        else if (v < 0) neg++;
        else zero++;
    }
    double mean() const { return n ? static_cast<double>(sum) / static_cast<double>(n) / 65536.0 : 0.0; }
    double mean_abs() const { return n ? abs_sum / static_cast<double>(n) / 65536.0 : 0.0; }
    double rms() const { return n ? __builtin_sqrt(sq_sum / static_cast<double>(n)) / 65536.0 : 0.0; }
    double stdv() const {
        if (!n) return 0.0;
        double m = mean();
        double v = sq_sum / static_cast<double>(n) / (65536.0 * 65536.0) - m * m;
        return __builtin_sqrt(v > 0.0 ? v : 0.0);
    }
    double minf() const { return n ? fx(minv) : 0.0; }
    double maxf() const { return n ? fx(maxv) : 0.0; }
};

struct PairAcc {
    uint64_t n;
    double sx, sy, sxx, syy, sxy;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(double x, double y) {
        n++; sx += x; sy += y; sxx += x * x; syy += y * y; sxy += x * y;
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

struct DivAcc {
    uint64_t samples;
    double sum_pair_dist, sum_channel_std, sum_near_org, sum_near_pair, sum_abs_range;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(double pair_dist, double channel_std, double near_org, double near_pair, double abs_range) {
        samples++;
        sum_pair_dist += pair_dist;
        sum_channel_std += channel_std;
        sum_near_org += near_org;
        sum_near_pair += near_pair;
        sum_abs_range += abs_range;
    }
    double pair_dist() const { return samples ? sum_pair_dist / static_cast<double>(samples) : 0.0; }
    double channel_std() const { return samples ? sum_channel_std / static_cast<double>(samples) : 0.0; }
    double near_org() const { return samples ? sum_near_org / static_cast<double>(samples) : 0.0; }
    double near_pair() const { return samples ? sum_near_pair / static_cast<double>(samples) : 0.0; }
    double abs_range() const { return samples ? sum_abs_range / static_cast<double>(samples) : 0.0; }
};

static char g_run_id[64], g_variant[16];
static uint32_t g_world_seed = 0, g_pop_seed = 0, g_total_ticks = 0;
static int g_logging = 0;
static FILE* g_f_raw = nullptr;
static FILE* g_f_neural = nullptr;
static FILE* g_f_mem = nullptr;
static FILE* g_f_cfg = nullptr;
static FILE* g_f_summary = nullptr;

static RawAcc g_raw_per[OUT], g_raw_global[OUT];
static MemAcc g_mem_ch_per[MEMORY_CHANNELS], g_mem_ch_global[MEMORY_CHANNELS];
static MemAcc g_mem_all_per, g_mem_all_global;
static PairAcc g_adj_per[MEMORY_CHANNELS], g_adj_global[MEMORY_CHANNELS];
static PairAcc g_adj_all_per, g_adj_all_global;
static PairAcc g_ts_per[MEMORY_CHANNELS], g_ts_global[MEMORY_CHANNELS];
static PairAcc g_ts_all_per, g_ts_all_global;
static DivAcc g_div_per, g_div_global;

static bool g_prev_valid[POP_MAX];
static uint16_t g_prev_id[POP_MAX];
static uint32_t g_prev_tick[POP_MAX];
static fixed g_prev_mem[POP_MAX][MEMORY_CHANNELS];
static bool g_prev_mean_valid = false;
static double g_prev_mean[MEMORY_CHANNELS];

static uint64_t g_ticks_observed = 0;
static uint64_t g_ticks_period = 0;

static uint64_t g_last_hidden_evals = 0, g_last_hidden_evals_ov = 0, g_last_hidden_mul_ov = 0, g_last_hidden_add_ov = 0;
static uint64_t g_last_output_evals = 0, g_last_output_evals_ov = 0, g_last_output_mul_ov = 0, g_last_output_add_ov = 0;
static uint64_t g_last_out_evals[OUT] = {}, g_last_out_evals_ov[OUT] = {}, g_last_out_mul_ov[OUT] = {}, g_last_out_add_ov[OUT] = {};

static void reset_period() {
    for (int k = 0; k < OUT; ++k) g_raw_per[k].reset();
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        g_mem_ch_per[k].reset();
        g_adj_per[k].reset();
        g_ts_per[k].reset();
    }
    g_mem_all_per.reset();
    g_adj_all_per.reset();
    g_ts_all_per.reset();
    g_div_per.reset();
    g_ticks_period = 0;
}

static void sample_diversity(const Organism* orgs, int pop_max) {
    static double vals[POP_MAX][MEMORY_CHANNELS];
    int n = 0;
    for (int i = 0; i < pop_max && n < POP_MAX; ++i) {
        if (!orgs[i].alive) continue;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) vals[n][k] = fx(orgs[i].memory[k]);
        n++;
    }
    if (n == 0) return;
    double ch_mean[MEMORY_CHANNELS] = {};
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < MEMORY_CHANNELS; ++k) ch_mean[k] += vals[i][k];
    for (int k = 0; k < MEMORY_CHANNELS; ++k) ch_mean[k] /= static_cast<double>(n);
    double ch_abs[MEMORY_CHANNELS] = {};
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < MEMORY_CHANNELS; ++k)
            ch_abs[k] += vals[i][k] < 0 ? -vals[i][k] : vals[i][k];
    for (int k = 0; k < MEMORY_CHANNELS; ++k) ch_abs[k] /= static_cast<double>(n);
    double amin = ch_abs[0], amax = ch_abs[0];
    for (int k = 1; k < MEMORY_CHANNELS; ++k) {
        if (ch_abs[k] < amin) amin = ch_abs[k];
        if (ch_abs[k] > amax) amax = ch_abs[k];
    }
    double std_sum = 0.0;
    for (int i = 0; i < n; ++i) {
        double m = 0.0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) m += vals[i][k];
        m /= static_cast<double>(MEMORY_CHANNELS);
        double v = 0.0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            double d = vals[i][k] - m;
            v += d * d;
        }
        std_sum += __builtin_sqrt(v / static_cast<double>(MEMORY_CHANNELS));
    }
    double channel_std = n ? std_sum / static_cast<double>(n) : 0.0;
    if (n < 2) {
        g_div_per.add(0.0, channel_std, 0.0, 0.0, amax - amin);
        g_div_global.add(0.0, channel_std, 0.0, 0.0, amax - amin);
        return;
    }
    uint64_t pairs = 0, near_pairs = 0;
    double dist_sum = 0.0;
    for (int i = 0; i < n; ++i) {
        bool near_any = false;
        for (int j = i + 1; j < n; ++j) {
            double d2 = 0.0, linf = 0.0;
            for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                double d = vals[i][k] - vals[j][k];
                d2 += d * d;
                double ad = d < 0 ? -d : d;
                if (ad > linf) linf = ad;
            }
            pairs++;
            dist_sum += __builtin_sqrt(d2);
            if (linf <= NEAR_DUP_LINF) { near_pairs++; near_any = true; }
        }
        (void)near_any;
    }
    double near_org_count = 0.0;
    for (int i = 0; i < n; ++i) {
        bool has_near = false;
        for (int j = 0; j < n && !has_near; ++j) {
            if (i == j) continue;
            double linf = 0.0;
            for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                double d = vals[i][k] - vals[j][k];
                double ad = d < 0 ? -d : d;
                if (ad > linf) linf = ad;
            }
            if (linf <= NEAR_DUP_LINF) has_near = true;
        }
        if (has_near) near_org_count += 1.0;
    }
    double pair_dist = pairs ? dist_sum / static_cast<double>(pairs) : 0.0;
    double near_pair = pairs ? static_cast<double>(near_pairs) / static_cast<double>(pairs) : 0.0;
    double near_org = near_org_count / static_cast<double>(n);
    g_div_per.add(pair_dist, channel_std, near_org, near_pair, amax - amin);
    g_div_global.add(pair_dist, channel_std, near_org, near_pair, amax - amin);
}

void sd_init(const char* run_id, const char* variant, uint32_t world_seed,
             uint32_t pop_seed, uint32_t total_ticks, int logging) {
    std::memset(g_run_id, 0, sizeof(g_run_id));
    std::memset(g_variant, 0, sizeof(g_variant));
    if (run_id) std::strncpy(g_run_id, run_id, sizeof(g_run_id) - 1);
    if (variant) std::strncpy(g_variant, variant, sizeof(g_variant) - 1);
    g_world_seed = world_seed;
    g_pop_seed = pop_seed;
    g_total_ticks = total_ticks;
    g_logging = logging;
    g_sd_enabled = (logging != 0);
    g_sd_hidden_evals = g_sd_hidden_evals_ov = g_sd_hidden_mul_ov = g_sd_hidden_add_ov = 0;
    g_sd_output_evals = g_sd_output_evals_ov = g_sd_output_mul_ov = g_sd_output_add_ov = 0;
    for (int k = 0; k < OUT; ++k) {
        g_sd_out_evals[k] = g_sd_out_evals_ov[k] = g_sd_out_mul_ov[k] = g_sd_out_add_ov[k] = 0;
        g_raw_per[k].reset(); g_raw_global[k].reset();
        g_last_out_evals[k] = g_last_out_evals_ov[k] = g_last_out_mul_ov[k] = g_last_out_add_ov[k] = 0;
    }
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        g_mem_ch_per[k].reset(); g_mem_ch_global[k].reset();
        g_adj_per[k].reset(); g_adj_global[k].reset();
        g_ts_per[k].reset(); g_ts_global[k].reset();
        g_prev_mean[k] = 0.0;
    }
    g_mem_all_per.reset(); g_mem_all_global.reset();
    g_adj_all_per.reset(); g_adj_all_global.reset();
    g_ts_all_per.reset(); g_ts_all_global.reset();
    g_div_per.reset(); g_div_global.reset();
    g_prev_mean_valid = false;
    g_ticks_observed = 0; g_ticks_period = 0;
    g_last_hidden_evals = g_last_hidden_evals_ov = g_last_hidden_mul_ov = g_last_hidden_add_ov = 0;
    g_last_output_evals = g_last_output_evals_ov = g_last_output_mul_ov = g_last_output_add_ov = 0;
    for (int i = 0; i < POP_MAX; ++i) {
        g_prev_valid[i] = false; g_prev_id[i] = 0; g_prev_tick[i] = 0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) g_prev_mem[i][k] = 0;
    }
    if (!g_sd_enabled) return;
    g_f_raw = std::fopen("raw_outputs.csv", "w");
    g_f_neural = std::fopen("neural_metrics.csv", "w");
    g_f_mem = std::fopen("memory_metrics.csv", "w");
    g_f_cfg = std::fopen("diagnostic_config.csv", "w");
    g_f_summary = std::fopen("summary_metrics.csv", "w");
    if (g_f_raw) {
        std::fprintf(g_f_raw, "run_id,variant,seed,world_seed,tick,period,alive,n");
        for (int k = 0; k < OUT; ++k) {
            std::fprintf(g_f_raw,
                ",out%d_mean,out%d_mean_abs,out%d_rms,out%d_min,out%d_max,"
                "out%d_frac_gt_0_1,out%d_frac_gt_0_5,out%d_frac_gt_1,"
                "out%d_frac_gt_10,out%d_frac_gt_100,out%d_near_min_frac,out%d_near_max_frac",
                k, k, k, k, k, k, k, k, k, k, k, k);
        }
        std::fputc('\n', g_f_raw);
    }
    if (g_f_neural) {
        std::fputs("run_id,variant,seed,world_seed,tick,period,alive,"
                   "hidden_evals,hidden_mul_ov,hidden_add_ov,hidden_eval_ov,hidden_eval_ov_frac,"
                   "output_evals,output_mul_ov,output_add_ov,output_eval_ov,output_eval_ov_frac", g_f_neural);
        for (int k = 0; k < OUT; ++k) {
            std::fprintf(g_f_neural, ",out%d_evals,out%d_mul_ov,out%d_add_ov,out%d_eval_ov,out%d_eval_ov_frac",
                         k, k, k, k, k);
        }
        std::fputc('\n', g_f_neural);
    }
    if (g_f_mem) {
        std::fputs("run_id,variant,seed,world_seed,tick,period,alive,ticks_period,org_ticks,"
                   "mem_mean,mem_mean_abs,mem_rms,mem_min,mem_max,"
                   "mem_frac_gt_0_1,mem_frac_gt_0_5,mem_frac_gt_0_9,mem_frac_gt_0_99,"
                   "mem_pos_frac,mem_neg_frac,mem_zero_frac,adj_corr_org_all,lag1_mean_corr_all", g_f_mem);
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            std::fprintf(g_f_mem, ",mem%d_mean_abs,mem%d_rms,mem%d_frac_gt_0_5,mem%d_frac_gt_0_99,"
                         "mem%d_mean,mem%d_std,adj_corr_org%d,lag1_mean_corr%d",
                         k, k, k, k, k, k, k, k);
        }
        std::fputs(",div_samples,div_pairwise_l2,div_channel_std,div_near_dup_org_frac,"
                   "div_near_dup_pair_frac,div_channel_abs_range\n", g_f_mem);
    }
    if (g_f_cfg) {
        std::fputs("run_id,variant,seed,world_seed,total_ticks,IN,HID,OUT,ACTION_OUT,MEMORY_CHANNELS,"
                   "POP_MAX,logging,diversity_sample_period\n", g_f_cfg);
        std::fprintf(g_f_cfg, "%s,%s,%u,%u,%u,%d,%d,%d,%d,%d,%d,%d,%u\n",
                     g_run_id, g_variant, g_pop_seed, g_world_seed, g_total_ticks,
                     IN, HID, OUT, ACTION_OUT, MEMORY_CHANNELS, POP_MAX, g_logging,
                     DIVERSITY_SAMPLE_PERIOD);
    }
    if (g_f_summary) {
        std::fputs("run_id,variant,seed,world_seed,total_ticks,ticks_observed,org_ticks", g_f_summary);
        for (int k = 0; k < OUT; ++k) {
            std::fprintf(g_f_summary, ",out%d_mean_abs,out%d_rms,out%d_frac_gt_0_5,out%d_frac_gt_1,"
                         "out%d_frac_gt_10,out%d_near_min_frac,out%d_near_max_frac,out%d_eval_ov_frac",
                         k, k, k, k, k, k, k, k);
        }
        std::fputs(",hidden_evals,hidden_mul_ov,hidden_add_ov,hidden_eval_ov,hidden_eval_ov_frac,"
                   "output_evals,output_mul_ov,output_add_ov,output_eval_ov,output_eval_ov_frac,"
                   "mem_mean_abs,mem_rms,mem_mean,mem_frac_gt_0_1,mem_frac_gt_0_5,mem_frac_gt_0_9,"
                   "mem_frac_gt_0_99,mem_pos_frac,mem_neg_frac,adj_corr_org_all,lag1_mean_corr_all,"
                   "div_samples,div_pairwise_l2,div_channel_std,div_near_dup_org_frac,"
                   "div_near_dup_pair_frac,div_channel_abs_range", g_f_summary);
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            std::fprintf(g_f_summary, ",mem%d_mean_abs,mem%d_rms,mem%d_frac_gt_0_5,"
                         "mem%d_frac_gt_0_99,mem%d_mean,mem%d_std,adj_corr_org%d,lag1_mean_corr%d",
                         k, k, k, k, k, k, k, k);
        }
        std::fputc('\n', g_f_summary);
    }
}

void sd_after_forward(const fixed out[OUT], uint32_t tick_no) {
    (void)tick_no;
    if (!g_sd_enabled) return;
    for (int k = 0; k < OUT; ++k) {
        g_raw_per[k].add(out[k]);
        g_raw_global[k].add(out[k]);
    }
}

void sd_after_tick(const Organism* orgs, int pop_max, uint32_t tick_no) {
    if (!g_sd_enabled) return;
    g_ticks_period++;
    g_ticks_observed++;
    double cur_sum[MEMORY_CHANNELS] = {};
    int alive = 0;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) { g_prev_valid[i] = false; continue; }
        alive++;
        const Organism& o = orgs[i];
        bool pair_ok = g_prev_valid[i] && g_prev_id[i] == o.id && g_prev_tick[i] + 1u == tick_no;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            int32_t v = o.memory[k];
            g_mem_ch_per[k].add(v);
            g_mem_ch_global[k].add(v);
            g_mem_all_per.add(v);
            g_mem_all_global.add(v);
            if (pair_ok) {
                double x = fx(g_prev_mem[i][k]);
                double y = fx(v);
                g_adj_per[k].add(x, y);
                g_adj_global[k].add(x, y);
                g_adj_all_per.add(x, y);
                g_adj_all_global.add(x, y);
            }
            cur_sum[k] += fx(v);
            g_prev_mem[i][k] = v;
        }
        g_prev_valid[i] = true;
        g_prev_id[i] = o.id;
        g_prev_tick[i] = tick_no;
    }
    if (alive > 0) {
        double cur_mean[MEMORY_CHANNELS];
        double avg_all = 0.0, prev_avg = 0.0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            cur_mean[k] = cur_sum[k] / static_cast<double>(alive);
            avg_all += cur_mean[k];
            prev_avg += g_prev_mean[k];
        }
        avg_all /= static_cast<double>(MEMORY_CHANNELS);
        prev_avg /= static_cast<double>(MEMORY_CHANNELS);
        if (g_prev_mean_valid) {
            for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                g_ts_per[k].add(g_prev_mean[k], cur_mean[k]);
                g_ts_global[k].add(g_prev_mean[k], cur_mean[k]);
            }
            g_ts_all_per.add(prev_avg, avg_all);
            g_ts_all_global.add(prev_avg, avg_all);
        }
        for (int k = 0; k < MEMORY_CHANNELS; ++k) g_prev_mean[k] = cur_mean[k];
        g_prev_mean_valid = true;
    } else {
        g_prev_mean_valid = false;
    }
    if (tick_no % DIVERSITY_SAMPLE_PERIOD == 0u) sample_diversity(orgs, pop_max);
}

void sd_period_flush(uint32_t tick_no, int period, int alive) {
    if (!g_sd_enabled) return;
    if (g_f_raw) {
        uint64_t n = g_raw_per[0].n;
        std::fprintf(g_f_raw, "%s,%s,%u,%u,%u,%d,%d,%llu",
                     g_run_id, g_variant, g_pop_seed, g_world_seed, tick_no, period, alive,
                     static_cast<unsigned long long>(n));
        for (int k = 0; k < OUT; ++k) {
            const RawAcc& a = g_raw_per[k];
            std::fprintf(g_f_raw, ",%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                         a.mean(), a.mean_abs(), a.rms(), fx(a.n ? a.minv : 0), fx(a.n ? a.maxv : 0),
                         a.frac_gt(a.gt01), a.frac_gt(a.gt05), a.frac_gt(a.gt1),
                         a.frac_gt(a.gt10), a.frac_gt(a.gt100),
                         a.frac_gt(a.near_min), a.frac_gt(a.near_max));
        }
        std::fputc('\n', g_f_raw);
    }
    if (g_f_neural) {
        uint64_t he = g_sd_hidden_evals - g_last_hidden_evals;
        uint64_t heo = g_sd_hidden_evals_ov - g_last_hidden_evals_ov;
        uint64_t hmo = g_sd_hidden_mul_ov - g_last_hidden_mul_ov;
        uint64_t hao = g_sd_hidden_add_ov - g_last_hidden_add_ov;
        uint64_t oe = g_sd_output_evals - g_last_output_evals;
        uint64_t oeo = g_sd_output_evals_ov - g_last_output_evals_ov;
        uint64_t omo = g_sd_output_mul_ov - g_last_output_mul_ov;
        uint64_t oao = g_sd_output_add_ov - g_last_output_add_ov;
        std::fprintf(g_f_neural, "%s,%s,%u,%u,%u,%d,%d,%llu,%llu,%llu,%llu,%.8f,"
                     "%llu,%llu,%llu,%llu,%.8f",
                     g_run_id, g_variant, g_pop_seed, g_world_seed, tick_no, period, alive,
                     static_cast<unsigned long long>(he), static_cast<unsigned long long>(hmo),
                     static_cast<unsigned long long>(hao), static_cast<unsigned long long>(heo),
                     frac_u(heo, he),
                     static_cast<unsigned long long>(oe), static_cast<unsigned long long>(omo),
                     static_cast<unsigned long long>(oao), static_cast<unsigned long long>(oeo),
                     frac_u(oeo, oe));
        for (int k = 0; k < OUT; ++k) {
            uint64_t ev = g_sd_out_evals[k] - g_last_out_evals[k];
            uint64_t mo = g_sd_out_mul_ov[k] - g_last_out_mul_ov[k];
            uint64_t ao = g_sd_out_add_ov[k] - g_last_out_add_ov[k];
            uint64_t eo = g_sd_out_evals_ov[k] - g_last_out_evals_ov[k];
            std::fprintf(g_f_neural, ",%llu,%llu,%llu,%llu,%.8f",
                         static_cast<unsigned long long>(ev), static_cast<unsigned long long>(mo),
                         static_cast<unsigned long long>(ao), static_cast<unsigned long long>(eo),
                         frac_u(eo, ev));
        }
        std::fputc('\n', g_f_neural);
        g_last_hidden_evals = g_sd_hidden_evals; g_last_hidden_evals_ov = g_sd_hidden_evals_ov;
        g_last_hidden_mul_ov = g_sd_hidden_mul_ov; g_last_hidden_add_ov = g_sd_hidden_add_ov;
        g_last_output_evals = g_sd_output_evals; g_last_output_evals_ov = g_sd_output_evals_ov;
        g_last_output_mul_ov = g_sd_output_mul_ov; g_last_output_add_ov = g_sd_output_add_ov;
        for (int k = 0; k < OUT; ++k) {
            g_last_out_evals[k] = g_sd_out_evals[k];
            g_last_out_evals_ov[k] = g_sd_out_evals_ov[k];
            g_last_out_mul_ov[k] = g_sd_out_mul_ov[k];
            g_last_out_add_ov[k] = g_sd_out_add_ov[k];
        }
    }
    if (g_f_mem) {
        uint64_t org_ticks = g_mem_all_per.n / MEMORY_CHANNELS;
        std::fprintf(g_f_mem, "%s,%s,%u,%u,%u,%d,%d,%llu,%llu,"
                     "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                     g_run_id, g_variant, g_pop_seed, g_world_seed, tick_no, period, alive,
                     static_cast<unsigned long long>(g_ticks_period),
                     static_cast<unsigned long long>(org_ticks),
                     g_mem_all_per.mean(), g_mem_all_per.mean_abs(), g_mem_all_per.rms(),
                     g_mem_all_per.minf(), g_mem_all_per.maxf(),
                     frac_u(g_mem_all_per.gt01, g_mem_all_per.n),
                     frac_u(g_mem_all_per.gt05, g_mem_all_per.n),
                     frac_u(g_mem_all_per.gt09, g_mem_all_per.n),
                     frac_u(g_mem_all_per.gt099, g_mem_all_per.n),
                     frac_u(g_mem_all_per.pos, g_mem_all_per.n),
                     frac_u(g_mem_all_per.neg, g_mem_all_per.n),
                     frac_u(g_mem_all_per.zero, g_mem_all_per.n),
                     g_adj_all_per.corr(), g_ts_all_per.corr());
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            const MemAcc& a = g_mem_ch_per[k];
            std::fprintf(g_f_mem, ",%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                         a.mean_abs(), a.rms(), frac_u(a.gt05, a.n), frac_u(a.gt099, a.n),
                         a.mean(), a.stdv(), g_adj_per[k].corr(), g_ts_per[k].corr());
        }
        std::fprintf(g_f_mem, ",%llu,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                     static_cast<unsigned long long>(g_div_per.samples),
                     g_div_per.pair_dist(), g_div_per.channel_std(), g_div_per.near_org(),
                     g_div_per.near_pair(), g_div_per.abs_range());
    }
    reset_period();
}

void sd_finish(uint32_t tick_no) {
    if (!g_sd_enabled) return;
    if (g_f_summary) {
        uint64_t org_ticks = g_mem_all_global.n / MEMORY_CHANNELS;
        std::fprintf(g_f_summary, "%s,%s,%u,%u,%u,%llu,%llu",
                     g_run_id, g_variant, g_pop_seed, g_world_seed, tick_no,
                     static_cast<unsigned long long>(g_ticks_observed),
                     static_cast<unsigned long long>(org_ticks));
        for (int k = 0; k < OUT; ++k) {
            const RawAcc& a = g_raw_global[k];
            double ovf = frac_u(g_sd_out_evals_ov[k], g_sd_out_evals[k]);
            std::fprintf(g_f_summary, ",%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.8f",
                         a.mean_abs(), a.rms(), a.frac_gt(a.gt05), a.frac_gt(a.gt1),
                         a.frac_gt(a.gt10), a.frac_gt(a.near_min), a.frac_gt(a.near_max), ovf);
        }
        std::fprintf(g_f_summary, ",%llu,%llu,%llu,%llu,%.8f,%llu,%llu,%llu,%llu,%.8f,"
                     "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                     "%llu,%.6f,%.6f,%.6f,%.6f,%.6f",
                     static_cast<unsigned long long>(g_sd_hidden_evals),
                     static_cast<unsigned long long>(g_sd_hidden_mul_ov),
                     static_cast<unsigned long long>(g_sd_hidden_add_ov),
                     static_cast<unsigned long long>(g_sd_hidden_evals_ov),
                     frac_u(g_sd_hidden_evals_ov, g_sd_hidden_evals),
                     static_cast<unsigned long long>(g_sd_output_evals),
                     static_cast<unsigned long long>(g_sd_output_mul_ov),
                     static_cast<unsigned long long>(g_sd_output_add_ov),
                     static_cast<unsigned long long>(g_sd_output_evals_ov),
                     frac_u(g_sd_output_evals_ov, g_sd_output_evals),
                     g_mem_all_global.mean_abs(), g_mem_all_global.rms(), g_mem_all_global.mean(),
                     frac_u(g_mem_all_global.gt01, g_mem_all_global.n),
                     frac_u(g_mem_all_global.gt05, g_mem_all_global.n),
                     frac_u(g_mem_all_global.gt09, g_mem_all_global.n),
                     frac_u(g_mem_all_global.gt099, g_mem_all_global.n),
                     frac_u(g_mem_all_global.pos, g_mem_all_global.n),
                     frac_u(g_mem_all_global.neg, g_mem_all_global.n),
                     g_adj_all_global.corr(), g_ts_all_global.corr(),
                     static_cast<unsigned long long>(g_div_global.samples),
                     g_div_global.pair_dist(), g_div_global.channel_std(),
                     g_div_global.near_org(), g_div_global.near_pair(),
                     g_div_global.abs_range());
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            const MemAcc& a = g_mem_ch_global[k];
            std::fprintf(g_f_summary, ",%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                         a.mean_abs(), a.rms(), frac_u(a.gt05, a.n), frac_u(a.gt099, a.n),
                         a.mean(), a.stdv(), g_adj_global[k].corr(), g_ts_global[k].corr());
        }
        std::fputc('\n', g_f_summary);
    }
    if (g_f_raw) { std::fclose(g_f_raw); g_f_raw = nullptr; }
    if (g_f_neural) { std::fclose(g_f_neural); g_f_neural = nullptr; }
    if (g_f_mem) { std::fclose(g_f_mem); g_f_mem = nullptr; }
    if (g_f_cfg) { std::fclose(g_f_cfg); g_f_cfg = nullptr; }
    if (g_f_summary) { std::fclose(g_f_summary); g_f_summary = nullptr; }
}
