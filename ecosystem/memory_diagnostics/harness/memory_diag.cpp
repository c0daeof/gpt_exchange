#include "memory_diag.h"
#include "brain.h"
#include "fixed.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <climits>

static constexpr int SNAP_COUNT = 6;
static const uint32_t SNAP_TICKS[SNAP_COUNT] = {0u, 1000u, 10000u, 100000u, 500000u, 1000000u};
static constexpr int EARLY_WINDOWS = 100;
static constexpr uint32_t EARLY_WINDOW_LEN = 100u;
static constexpr int PLAST_PHASES = 4;
static const uint32_t PLAST_PHASE_START[PLAST_PHASES] = {1u, 10001u, 100001u, 500001u};
static const uint32_t PLAST_PHASE_END[PLAST_PHASES] = {10000u, 100000u, 500000u, 1000000u};
static constexpr uint32_t PLAST_SAMPLE_PERIOD = 500u;
static constexpr uint32_t EARLY_PLAST_SAMPLE_PERIOD = 100u;
static constexpr fixed MEM_FIXED_HALF = from_float(0.5f);
static constexpr double NEAR_ZERO_W = 0.01;

bool g_md_plastic_sample = false;
static uint32_t g_md_tick = 0u;
static bool g_log = false;
static char g_run_id[80];
static uint32_t g_world_seed = 0u;
static uint32_t g_pop_seed = 0u;

static FILE* g_f_raw = nullptr;
static FILE* g_f_clamped = nullptr;
static FILE* g_f_weights = nullptr;
static FILE* g_f_plast = nullptr;
static FILE* g_f_temporal = nullptr;
static FILE* g_f_sens = nullptr;
static FILE* g_f_config = nullptr;

struct ChanAcc {
    uint64_t n;
    uint64_t transitions;
    uint64_t flips;
    uint64_t gt[5];
    uint64_t pos, neg, zero;
    double sum, abs_sum, sq_sum;
    double minv, maxv;
    bool has;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    void add(double v) {
        if (!has) { minv = maxv = v; has = true; }
        else { if (v < minv) minv = v; if (v > maxv) maxv = v; }
        n++;
        sum += v;
        double av = v < 0 ? -v : v;
        abs_sum += av;
        sq_sum += v * v;
        if (av > 0.1) gt[0]++;
        if (av > 0.5) gt[1]++;
        if (av > 1.0) gt[2]++;
        if (av > 2.0) gt[3]++;
        if (av > 4.0) gt[4]++;
        if (v > 0) pos++;
        else if (v < 0) neg++;
        else zero++;
    }
    double mean() const { return n ? sum / static_cast<double>(n) : 0.0; }
    double mean_abs() const { return n ? abs_sum / static_cast<double>(n) : 0.0; }
    double rms() const { return n ? __builtin_sqrt(sq_sum / static_cast<double>(n)) : 0.0; }
    double stddev() const {
        if (n < 2) return 0.0;
        double m = mean();
        double v = sq_sum / static_cast<double>(n) - m * m;
        return __builtin_sqrt(v > 0.0 ? v : 0.0);
    }
};

static ChanAcc g_raw_tot[MEMORY_CHANNELS];
static ChanAcc g_clamped_tot[MEMORY_CHANNELS];
static ChanAcc g_ew_raw[EARLY_WINDOWS][MEMORY_CHANNELS];
static ChanAcc g_ew_clamped[EARLY_WINDOWS][MEMORY_CHANNELS];

static int8_t g_prev_raw_sign[POP_MAX][MEMORY_CHANNELS];
static int8_t g_prev_clamped_sign[POP_MAX][MEMORY_CHANNELS];
static uint16_t g_prev_sign_id[POP_MAX];
static uint32_t g_prev_sign_tick[POP_MAX];
static bool g_prev_sign_valid[POP_MAX];

struct PlastAcc {
    uint64_t org_ticks;
    uint64_t updates;
    uint64_t changed;
    double delta_abs_sum;
    double elig_sum;
    double elig_abs_sum;
    double elig_max_abs;
    void reset() { std::memset(this, 0, sizeof(*this)); }
};
static PlastAcc g_plast[PLAST_PHASES][OUT];

static int sign_of(double v) {
    if (v > 0.0) return 1;
    if (v < 0.0) return -1;
    return 0;
}
static uint32_t period_for_tick(uint32_t tick) {
    return tick == 0u ? 0u : (tick - 1u) / static_cast<uint32_t>(GENERATION_PERIOD);
}
static const char* out_kind(int idx) { return idx < ACTION_OUT ? "action" : "memory"; }

static void write_temporal_row(const char* scope, uint32_t tick, uint32_t period, int window,
                               uint16_t organism_id, uint32_t age, int channel,
                               const ChanAcc& raw, const ChanAcc& cl) {
    if (!g_f_temporal) return;
    uint64_t n = raw.n ? raw.n : 1;
    double dn = n ? static_cast<double>(n) : 1.0;
    double rstd = raw.stddev();
    double cstd = cl.stddev();
    double rflip = raw.transitions ? static_cast<double>(raw.flips) / static_cast<double>(raw.transitions) : 0.0;
    double cflip = cl.transitions ? static_cast<double>(cl.flips) / static_cast<double>(cl.transitions) : 0.0;
    std::fprintf(g_f_temporal,
        "%s,%u,%u,%s,%u,%u,%d,%u,%u,%d,%llu,"
        "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
        "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
        g_run_id, g_pop_seed, g_world_seed, scope, tick, period, window, organism_id, age, channel,
        static_cast<unsigned long long>(raw.n),
        raw.mean(), raw.mean_abs(), raw.rms(), raw.has ? raw.minv : 0.0, raw.has ? raw.maxv : 0.0,
        rstd, raw.n ? static_cast<double>(raw.gt[0]) / dn : 0.0,
        raw.n ? static_cast<double>(raw.gt[1]) / dn : 0.0,
        raw.n ? static_cast<double>(raw.gt[2]) / dn : 0.0,
        raw.n ? static_cast<double>(raw.gt[3]) / dn : 0.0,
        raw.n ? static_cast<double>(raw.gt[4]) / dn : 0.0,
        raw.n ? static_cast<double>(raw.pos) / dn : 0.0,
        raw.n ? static_cast<double>(raw.neg) / dn : 0.0,
        raw.n ? static_cast<double>(raw.zero) / dn : 0.0,
        rflip,
        cl.mean(), cl.mean_abs(), cl.rms(), cl.has ? cl.minv : 0.0, cl.has ? cl.maxv : 0.0,
        cstd, cl.n ? static_cast<double>(cl.gt[0]) / dn : 0.0,
        cl.n ? static_cast<double>(cl.gt[1]) / dn : 0.0,
        cl.n ? static_cast<double>(cl.gt[2]) / dn : 0.0,
        cl.n ? static_cast<double>(cl.gt[3]) / dn : 0.0,
        cl.n ? static_cast<double>(cl.gt[4]) / dn : 0.0,
        cl.n ? static_cast<double>(cl.pos) / dn : 0.0,
        cl.n ? static_cast<double>(cl.neg) / dn : 0.0,
        cl.n ? static_cast<double>(cl.zero) / dn : 0.0,
        cflip);
}

static void write_weights_snapshot(const Organism& o, const Genome& g, uint32_t tick) {
    if (!g_f_weights) return;
    uint32_t period = period_for_tick(tick);
    for (int idx = 0; idx < OUT; ++idx) {
        for (int src = 0; src < 2; ++src) {
            const char* source = src == 0 ? "genome_w2" : "plastic_w2";
            double sum = 0.0, abs_sum = 0.0, sq_sum = 0.0;
            double minv = 0.0, maxv = 0.0;
            bool has = false;
            int pos = 0, neg = 0, zero = 0, near_zero = 0;
            for (int j = 0; j < HID; ++j) {
                int wi = j * OUT + idx;
                double w = static_cast<double>(src == 0 ? g.w2[wi] : o.w2_plastic[wi]) / 65536.0;
                if (!has) { minv = maxv = w; has = true; }
                else { if (w < minv) minv = w; if (w > maxv) maxv = w; }
                sum += w;
                double aw = w < 0 ? -w : w;
                abs_sum += aw;
                sq_sum += w * w;
                if (w > 0) pos++;
                else if (w < 0) neg++;
                else zero++;
                if (aw <= NEAR_ZERO_W) near_zero++;
            }
            double dn = static_cast<double>(HID);
            double mean = sum / dn;
            double var = sq_sum / dn - mean * mean;
            double stdv = __builtin_sqrt(var > 0.0 ? var : 0.0);
            double bias = static_cast<double>(g.b2[idx]) / 65536.0;
            std::fprintf(g_f_weights,
                "%s,%u,%u,%u,%u,%u,%u,%d,%s,%s,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                g_run_id, g_pop_seed, g_world_seed, tick, period, static_cast<unsigned>(o.id),
                static_cast<unsigned>(o.age), idx, out_kind(idx), source, HID,
                mean, abs_sum / dn, stdv, minv, maxv,
                static_cast<double>(zero) / dn, static_cast<double>(near_zero) / dn,
                static_cast<double>(pos) / dn, static_cast<double>(neg) / dn, bias);
        }
    }
}

static void run_sensitivity_and_write(const Organism& o, const Genome& g,
                                      const fixed in[IN], uint32_t tick) {
    if (!g_f_sens) return;
    fixed in_test[IN];
    fixed outA[OUT], outB[OUT], outC[OUT], outD[OUT], outEn[OUT], outEp[OUT];
    fixed h[HID];
    std::memcpy(in_test, in, sizeof(in_test));
    forward(g, in_test, outA);
    Organism tmp = o;
    forward_plastic(tmp, g, in_test, outB, h);
    for (int k = 0; k < MEMORY_CHANNELS; ++k) in_test[IN_MEMORY_BASE + k] = 0;
    forward_plastic(tmp, g, in_test, outC, h);
    for (int k = 0; k < MEMORY_CHANNELS; ++k) in_test[IN_MEMORY_BASE + k] = MEM_FIXED_HALF;
    forward_plastic(tmp, g, in_test, outD, h);
    for (int k = 0; k < MEMORY_CHANNELS; ++k) in_test[IN_MEMORY_BASE + k] = -FIXED_ONE;
    forward_plastic(tmp, g, in_test, outEn, h);
    for (int k = 0; k < MEMORY_CHANNELS; ++k) in_test[IN_MEMORY_BASE + k] = FIXED_ONE;
    forward_plastic(tmp, g, in_test, outEp, h);
    uint32_t period = period_for_tick(tick);
    for (int m = 0; m < MEMORY_CHANNELS; ++m) {
        int oi = OUT_MEMORY_BASE + m;
        double A = static_cast<double>(outA[oi]) / 65536.0;
        double B = static_cast<double>(outB[oi]) / 65536.0;
        double C = static_cast<double>(outC[oi]) / 65536.0;
        double D = static_cast<double>(outD[oi]) / 65536.0;
        double En = static_cast<double>(outEn[oi]) / 65536.0;
        double Ep = static_cast<double>(outEp[oi]) / 65536.0;
        double mem_in = static_cast<double>(in[IN_MEMORY_BASE + m]) / 65536.0;
        std::fprintf(g_f_sens,
            "%s,%u,%u,%u,%u,%u,%u,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
            g_run_id, g_pop_seed, g_world_seed, tick, period, static_cast<unsigned>(o.id),
            static_cast<unsigned>(o.age), m, mem_in, A, B, C, D, En, Ep,
            B - A, C - B, D - B, Ep - En, Ep - En < 0 ? -(Ep - En) : (Ep - En));
    }
}

static void write_snapshot_organism(const Organism& o, const Genome& g,
                                    const fixed in[IN], const fixed out[OUT], uint32_t tick) {
    uint32_t period = period_for_tick(tick);
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        ChanAcc raw; raw.reset();
        ChanAcc cl; cl.reset();
        raw.add(static_cast<double>(out[OUT_MEMORY_BASE + k]) / 65536.0);
        cl.add(static_cast<double>(o.memory[k]) / 65536.0);
        write_temporal_row("snapshot_org", tick, period, -1, o.id, o.age, k, raw, cl);
    }
    write_weights_snapshot(o, g, tick);
    run_sensitivity_and_write(o, g, in, tick);
}

static void flush_early_window(int w) {
    if (w < 0 || w >= EARLY_WINDOWS) return;
    if (g_ew_raw[w][0].n == 0) return;
    uint32_t end_tick = static_cast<uint32_t>(w + 1) * EARLY_WINDOW_LEN;
    uint32_t period = period_for_tick(end_tick);
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        write_temporal_row("early_window", end_tick, period, w, 0, 0, k,
                           g_ew_raw[w][k], g_ew_clamped[w][k]);
        g_ew_raw[w][k].reset();
        g_ew_clamped[w][k].reset();
    }
}

static void write_acc_rows(FILE* fp, const ChanAcc acc[MEMORY_CHANNELS]) {
    if (!fp) return;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        const ChanAcc& a = acc[k];
        double dn = a.n ? static_cast<double>(a.n) : 1.0;
        double flip = a.transitions ? static_cast<double>(a.flips) / static_cast<double>(a.transitions) : 0.0;
        std::fprintf(fp,
            "%s,%u,%u,%d,%llu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%llu\n",
            g_run_id, g_pop_seed, g_world_seed, k, static_cast<unsigned long long>(a.n),
            a.mean(), a.mean_abs(), a.rms(), a.has ? a.minv : 0.0, a.has ? a.maxv : 0.0,
            a.stddev(),
            a.n ? static_cast<double>(a.gt[0]) / dn : 0.0,
            a.n ? static_cast<double>(a.gt[1]) / dn : 0.0,
            a.n ? static_cast<double>(a.gt[2]) / dn : 0.0,
            a.n ? static_cast<double>(a.gt[3]) / dn : 0.0,
            a.n ? static_cast<double>(a.gt[4]) / dn : 0.0,
            a.n ? static_cast<double>(a.pos) / dn : 0.0,
            a.n ? static_cast<double>(a.neg) / dn : 0.0,
            a.n ? static_cast<double>(a.zero) / dn : 0.0,
            flip, static_cast<unsigned long long>(a.transitions));
    }
}

void md_init(const char* run_id, uint32_t world_seed, uint32_t pop_seed, int logging) {
    std::memset(g_run_id, 0, sizeof(g_run_id));
    if (run_id) std::strncpy(g_run_id, run_id, sizeof(g_run_id) - 1);
    g_world_seed = world_seed;
    g_pop_seed = pop_seed;
    g_log = (logging != 0);
    g_md_plastic_sample = false;
    g_md_tick = 0;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) { g_raw_tot[k].reset(); g_clamped_tot[k].reset(); }
    for (int w = 0; w < EARLY_WINDOWS; ++w)
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            g_ew_raw[w][k].reset(); g_ew_clamped[w][k].reset();
        }
    for (int i = 0; i < POP_MAX; ++i) {
        g_prev_sign_valid[i] = false; g_prev_sign_id[i] = 0; g_prev_sign_tick[i] = 0;
        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
            g_prev_raw_sign[i][k] = 0; g_prev_clamped_sign[i][k] = 0;
        }
    }
    for (int ph = 0; ph < PLAST_PHASES; ++ph)
        for (int k = 0; k < OUT; ++k) g_plast[ph][k].reset();
    if (!g_log) return;

    g_f_raw = std::fopen("raw_outputs.csv", "w");
    g_f_clamped = std::fopen("clamped_outputs.csv", "w");
    g_f_weights = std::fopen("output_weights.csv", "w");
    g_f_plast = std::fopen("plasticity.csv", "w");
    g_f_temporal = std::fopen("temporal_dynamics.csv", "w");
    g_f_sens = std::fopen("input_sensitivity.csv", "w");
    g_f_config = std::fopen("diagnostic_config.csv", "w");
    const char* channel_hdr = "run_id,seed,world_seed,channel,n,mean,mean_abs,rms,min,max,std,"
        "frac_gt_0_1,frac_gt_0_5,frac_gt_1,frac_gt_2,frac_gt_4,pos_frac,neg_frac,zero_frac,"
        "sign_flip_rate,transitions\n";
    if (g_f_raw) std::fputs(channel_hdr, g_f_raw);
    if (g_f_clamped) std::fputs(channel_hdr, g_f_clamped);
    if (g_f_weights)
        std::fputs("run_id,seed,world_seed,tick,period,organism_id,age,output_index,output_kind,"
                   "weight_source,n_weights,mean,mean_abs,rms,min,max,zero_frac,near_zero_frac,"
                   "pos_frac,neg_frac,bias\n", g_f_weights);
    if (g_f_plast)
        std::fputs("run_id,seed,world_seed,output_index,output_kind,phase,phase_start_tick,"
                   "phase_end_tick,org_ticks,weight_updates,changed_updates,changed_rate,"
                   "mean_abs_delta_per_weight,mean_abs_delta_per_output_tick,elig_mean,"
                   "elig_mean_abs,elig_max_abs,bias_changed_count\n", g_f_plast);
    if (g_f_temporal)
        std::fputs("run_id,seed,world_seed,scope,tick,period,window,organism_id,age,channel,n,"
                   "raw_mean,raw_mean_abs,raw_rms,raw_min,raw_max,raw_std,raw_frac_gt_0_1,"
                   "raw_frac_gt_0_5,raw_frac_gt_1,raw_frac_gt_2,raw_frac_gt_4,raw_pos_frac,"
                   "raw_neg_frac,raw_zero_frac,raw_sign_flip_rate,clamped_mean,clamped_mean_abs,"
                   "clamped_rms,clamped_min,clamped_max,clamped_std,clamped_frac_gt_0_1,"
                   "clamped_frac_gt_0_5,clamped_frac_gt_1,clamped_frac_gt_2,clamped_frac_gt_4,"
                   "clamped_pos_frac,clamped_neg_frac,clamped_zero_frac,"
                   "clamped_sign_flip_rate\n", g_f_temporal);
    if (g_f_sens)
        std::fputs("run_id,seed,world_seed,tick,period,organism_id,age,memory_channel,memory_in,"
                   "raw_A_genome,raw_B_plastic,raw_C_zero_mem,raw_D_fixed_half,raw_E_neg_one,"
                   "raw_E_pos_one,delta_B_minus_A,delta_C_minus_B,delta_D_minus_B,"
                   "delta_E_pos_minus_neg,abs_delta_E\n", g_f_sens);
    if (g_f_config) {
        std::fputs("run_id,seed,world_seed,total_ticks,IN,HID,OUT,ACTION_OUT,MEMORY_CHANNELS,"
                   "snapshot_ticks,early_window_len,plasticity_sample_period,"
                   "early_plasticity_sample_period,D_memory_input,E_neg_input,E_pos_input,"
                   "near_zero_weight_threshold,diagnostic_only,forced_zero_memory\n", g_f_config);
        std::fprintf(g_f_config,
            "%s,%u,%u,%d,%d,%d,%d,%d,%d,0;1000;10000;100000;500000;1000000,%u,%u,%u,"
            "%.3f,-1.0,1.0,%.3f,1,0\n",
            g_run_id, g_pop_seed, g_world_seed, TOTAL_TICKS, IN, HID, OUT, ACTION_OUT,
            MEMORY_CHANNELS, EARLY_WINDOW_LEN, PLAST_SAMPLE_PERIOD,
            EARLY_PLAST_SAMPLE_PERIOD, 0.5, NEAR_ZERO_W);
    }
}

void md_begin_tick(uint32_t tick_no) {
    g_md_tick = tick_no;
    if (!g_log) { g_md_plastic_sample = false; return; }
    g_md_plastic_sample = ((tick_no % PLAST_SAMPLE_PERIOD) == 0u) ||
                           (tick_no <= 10000u && (tick_no % EARLY_PLAST_SAMPLE_PERIOD) == 0u);
    if (tick_no >= 2u && tick_no <= 10001u && ((tick_no - 1u) % EARLY_WINDOW_LEN) == 0u) {
        int w = static_cast<int>((tick_no - 2u) / EARLY_WINDOW_LEN);
        flush_early_window(w);
    }
}

void md_initial(const World& w, const Organism* orgs, const Genome* genomes, int pop_max) {
    if (!g_log) return;
    for (int i = 0; i < pop_max; ++i) {
        if (!orgs[i].alive) continue;
        fixed in[IN];
        fixed out[OUT];
        fixed h[HID];
        Organism tmp = orgs[i];
        organism_sense(tmp, w, in, orgs, pop_max);
        forward_plastic(tmp, genomes[i], in, out, h);
        write_snapshot_organism(orgs[i], genomes[i], in, out, 0u);
    }
}

static bool is_snapshot_tick(uint32_t tick) {
    for (int i = 1; i < SNAP_COUNT; ++i)
        if (tick == SNAP_TICKS[i]) return true;
    return false;
}

void md_after_act(int slot, const Organism& o, const Genome& g,
                  const fixed in[IN], const fixed out[OUT], uint32_t tick_no) {
    if (!g_log || !o.alive || slot < 0 || slot >= POP_MAX) return;
    bool consecutive = g_prev_sign_valid[slot] && g_prev_sign_id[slot] == o.id &&
                       g_prev_sign_tick[slot] + 1u == tick_no;
    int w = tick_no >= 1u && tick_no <= 10000u
        ? static_cast<int>((tick_no - 1u) / EARLY_WINDOW_LEN) : -1;
    bool same_early_window = consecutive && w >= 0 &&
        ((g_prev_sign_tick[slot] - 1u) / EARLY_WINDOW_LEN) == static_cast<uint32_t>(w);
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        double rawv = static_cast<double>(out[OUT_MEMORY_BASE + k]) / 65536.0;
        double clv = static_cast<double>(o.memory[k]) / 65536.0;
        g_raw_tot[k].add(rawv);
        g_clamped_tot[k].add(clv);
        if (w >= 0) {
            g_ew_raw[w][k].add(rawv);
            g_ew_clamped[w][k].add(clv);
        }
        int rs = sign_of(rawv);
        int cs = sign_of(clv);
        if (consecutive) {
            g_raw_tot[k].transitions++;
            if (rs != g_prev_raw_sign[slot][k]) g_raw_tot[k].flips++;
            g_clamped_tot[k].transitions++;
            if (cs != g_prev_clamped_sign[slot][k]) g_clamped_tot[k].flips++;
        }
        if (same_early_window) {
            g_ew_raw[w][k].transitions++;
            if (rs != g_prev_raw_sign[slot][k]) g_ew_raw[w][k].flips++;
            g_ew_clamped[w][k].transitions++;
            if (cs != g_prev_clamped_sign[slot][k]) g_ew_clamped[w][k].flips++;
        }
    }
    g_prev_sign_valid[slot] = true;
    g_prev_sign_id[slot] = o.id;
    g_prev_sign_tick[slot] = tick_no;
    for (int k = 0; k < MEMORY_CHANNELS; ++k) {
        g_prev_raw_sign[slot][k] = static_cast<int8_t>(
            sign_of(static_cast<double>(out[OUT_MEMORY_BASE + k]) / 65536.0));
        g_prev_clamped_sign[slot][k] = static_cast<int8_t>(
            sign_of(static_cast<double>(o.memory[k]) / 65536.0));
    }
    if (is_snapshot_tick(tick_no)) {
        write_snapshot_organism(o, g, in, out, tick_no);
    }
}

void md_plastic_sample_after(const Organism& o, const fixed old_w[HID * OUT], uint32_t tick_no) {
    if (!g_log) return;
    int phase = 0;
    if (tick_no > 500000u) phase = 3;
    else if (tick_no > 100000u) phase = 2;
    else if (tick_no > 10000u) phase = 1;
    for (int k = 0; k < OUT; ++k) {
        PlastAcc& a = g_plast[phase][k];
        a.org_ticks++;
        for (int j = 0; j < HID; ++j) {
            int idx = j * OUT + k;
            fixed nw = o.w2_plastic[idx];
            fixed ow = old_w[idx];
            a.updates++;
            if (nw != ow) a.changed++;
            double delta = static_cast<double>(nw - ow) / 65536.0;
            if (delta < 0) delta = -delta;
            a.delta_abs_sum += delta;
            double e = static_cast<double>(o.elig[idx]) / 65536.0;
            a.elig_sum += e;
            double ae = e < 0 ? -e : e;
            a.elig_abs_sum += ae;
            if (ae > a.elig_max_abs) a.elig_max_abs = ae;
        }
    }
}

static void write_plast_row(int k, int phase, uint32_t start_tick, uint32_t end_tick,
                            uint64_t org_ticks, uint64_t updates, uint64_t changed,
                            double delta_abs_sum, double elig_sum, double elig_abs_sum,
                            double elig_max_abs) {
    if (!g_f_plast) return;
    double du = updates ? static_cast<double>(updates) : 1.0;
    double dt = org_ticks ? static_cast<double>(org_ticks) : 1.0;
    std::fprintf(g_f_plast,
        "%s,%u,%u,%d,%s,%d,%u,%u,%llu,%llu,%llu,%.6f,%.8f,%.8f,%.8f,%.8f,%.6f,%d\n",
        g_run_id, g_pop_seed, g_world_seed, k, out_kind(k), phase, start_tick, end_tick,
        static_cast<unsigned long long>(org_ticks),
        static_cast<unsigned long long>(updates),
        static_cast<unsigned long long>(changed),
        updates ? static_cast<double>(changed) / du : 0.0,
        updates ? delta_abs_sum / du : 0.0,
        org_ticks ? delta_abs_sum / dt : 0.0,
        updates ? elig_sum / du : 0.0,
        updates ? elig_abs_sum / du : 0.0,
        elig_max_abs, 0);
}

void md_finish(uint32_t tick_no) {
    if (!g_log) return;
    for (int w = 0; w < EARLY_WINDOWS; ++w) flush_early_window(w);
    write_acc_rows(g_f_raw, g_raw_tot);
    write_acc_rows(g_f_clamped, g_clamped_tot);
    for (int ph = 0; ph < PLAST_PHASES; ++ph) {
        for (int k = 0; k < OUT; ++k) {
            const PlastAcc& a = g_plast[ph][k];
            write_plast_row(k, ph, PLAST_PHASE_START[ph], PLAST_PHASE_END[ph],
                            a.org_ticks, a.updates, a.changed, a.delta_abs_sum,
                            a.elig_sum, a.elig_abs_sum, a.elig_max_abs);
        }
    }
    for (int k = 0; k < OUT; ++k) {
        uint64_t org_ticks = 0, updates = 0, changed = 0;
        double delta_abs_sum = 0.0, elig_sum = 0.0, elig_abs_sum = 0.0, elig_max = 0.0;
        for (int ph = 0; ph < PLAST_PHASES; ++ph) {
            const PlastAcc& a = g_plast[ph][k];
            org_ticks += a.org_ticks;
            updates += a.updates;
            changed += a.changed;
            delta_abs_sum += a.delta_abs_sum;
            elig_sum += a.elig_sum;
            elig_abs_sum += a.elig_abs_sum;
            if (a.elig_max_abs > elig_max) elig_max = a.elig_max_abs;
        }
        write_plast_row(k, 99, 1u, tick_no, org_ticks, updates, changed, delta_abs_sum,
                        elig_sum, elig_abs_sum, elig_max);
    }
    if (g_f_raw) { std::fclose(g_f_raw); g_f_raw = nullptr; }
    if (g_f_clamped) { std::fclose(g_f_clamped); g_f_clamped = nullptr; }
    if (g_f_weights) { std::fclose(g_f_weights); g_f_weights = nullptr; }
    if (g_f_plast) { std::fclose(g_f_plast); g_f_plast = nullptr; }
    if (g_f_temporal) { std::fclose(g_f_temporal); g_f_temporal = nullptr; }
    if (g_f_sens) { std::fclose(g_f_sens); g_f_sens = nullptr; }
    if (g_f_config) { std::fclose(g_f_config); g_f_config = nullptr; }
}
