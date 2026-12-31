#include "config.h"
#include "input_layout.h"
#include "fixed.h"
#include "organism.h"
#include "genome.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <climits>

static constexpr int TOTAL_GENES = IN * HID + HID + HID * OUT + OUT + 2;
static constexpr int PHASE_A = 100;
static constexpr int PHASE_B = 10;
static constexpr int PHASE_C = 100;
static constexpr int PHASE_D = 10;
static constexpr int TICKS = PHASE_A + PHASE_B + PHASE_C + PHASE_D;

struct GenomeRec {
    uint32_t pop_seed, source_divisor, slot, organism_id, age;
    int32_t energy, food_eaten, material, hue, heading;
    Genome g;
};

struct OverflowCounters {
    uint64_t hidden_evals, hidden_mul_ov, hidden_add_ov, hidden_eval_ov;
    uint64_t output_evals, output_mul_ov, output_add_ov, output_eval_ov;
    void reset() { std::memset(this, 0, sizeof(*this)); }
    uint64_t total_events() const {
        return hidden_mul_ov + hidden_add_ov + output_mul_ov + output_add_ov;
    }
};

static void forward_plastic_checked(const Organism& o, const Genome& g,
                                    const fixed in[IN], fixed out[OUT],
                                    fixed h_out[HID], OverflowCounters& oc) noexcept {
    uint64_t hm = 0, ha = 0, ho = 0;
    oc.hidden_evals += HID;
    for (int j = 0; j < HID; ++j) {
        fixed s = g.b1[j];
        bool ov = false;
        for (int i = 0; i < IN; ++i) {
            fixed term = mul(in[i], g.w1[i * HID + j]);
            int64_t em = (static_cast<int64_t>(in[i]) * static_cast<int64_t>(g.w1[i * HID + j])) >> 16;
            if (em < INT32_MIN || em > INT32_MAX) { hm++; ov = true; }
            int64_t ea = static_cast<int64_t>(s) + static_cast<int64_t>(term);
            if (ea < INT32_MIN || ea > INT32_MAX) { ha++; ov = true; }
            s = add(s, term);
        }
        if (ov) ho++;
        h_out[j] = (s > 0) ? s : 0;
    }
    uint64_t om = 0, oa = 0, oo = 0;
    oc.output_evals += OUT;
    for (int k = 0; k < OUT; ++k) {
        fixed s = g.b2[k];
        bool ov = false;
        for (int j = 0; j < HID; ++j) {
            fixed term = mul(h_out[j], o.w2_plastic[j * OUT + k]);
            int64_t em = (static_cast<int64_t>(h_out[j]) * static_cast<int64_t>(o.w2_plastic[j * OUT + k])) >> 16;
            if (em < INT32_MIN || em > INT32_MAX) { om++; ov = true; }
            int64_t ea = static_cast<int64_t>(s) + static_cast<int64_t>(term);
            if (ea < INT32_MIN || ea > INT32_MAX) { oa++; ov = true; }
            s = add(s, term);
        }
        if (ov) oo++;
        out[k] = s;
    }
    oc.hidden_mul_ov += hm; oc.hidden_add_ov += ha; oc.hidden_eval_ov += ho;
    oc.output_mul_ov += om; oc.output_add_ov += oa; oc.output_eval_ov += oo;
}

static bool read_genomes(const char* path, GenomeRec* recs, int max_n, int& n) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    uint32_t count = 0;
    if (std::fread(&count, sizeof(uint32_t), 1, f) != 1) { std::fclose(f); return false; }
    if (count > static_cast<uint32_t>(max_n)) { std::fclose(f); return false; }
    n = static_cast<int>(count);
    for (int i = 0; i < n; ++i) {
        GenomeRec& r = recs[i];
        std::memset(&r, 0, sizeof(r));
        if (std::fread(&r.pop_seed, sizeof(uint32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.source_divisor, sizeof(uint32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.slot, sizeof(uint32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.organism_id, sizeof(uint32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.age, sizeof(uint32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.energy, sizeof(int32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.food_eaten, sizeof(int32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.material, sizeof(int32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.hue, sizeof(int32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.heading, sizeof(int32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(r.g.w1, sizeof(int32_t), IN * HID, f) != IN * HID) { std::fclose(f); return false; }
        if (std::fread(r.g.b1, sizeof(int32_t), HID, f) != HID) { std::fclose(f); return false; }
        if (std::fread(r.g.w2, sizeof(int32_t), HID * OUT, f) != HID * OUT) { std::fclose(f); return false; }
        if (std::fread(r.g.b2, sizeof(int32_t), OUT, f) != OUT) { std::fclose(f); return false; }
        if (std::fread(&r.g.eta, sizeof(int32_t), 1, f) != 1) { std::fclose(f); return false; }
        if (std::fread(&r.g.decay, sizeof(int32_t), 1, f) != 1) { std::fclose(f); return false; }
    }
    std::fclose(f);
    return true;
}

static uint64_t fnv1a(uint64_t h, uint64_t val) {
    for (int i = 0; i < 8; ++i) {
        h ^= (val >> (i * 8)) & 0xFFu;
        h *= 1099511628211ULL;
    }
    return h;
}

struct SignalDef {
    const char* name;
    int input_index;
    fixed value;
};
static const SignalDef SIGNALS[4] = {
    {"control", -1, 0},
    {"type1_env_food_near_resource", IN_FOOD_NEAR_RESOURCE, from_float(0.8f)},
    {"type2_internal_energy_norm", IN_ENERGY_NORM, from_float(0.8f)},
    {"type3_action_move_result", IN_ACTION_MOVE_RESULT, FIXED_ONE}
};

static const char* phase_for_tick(int tick) {
    if (tick <= PHASE_A) return "A";
    if (tick <= PHASE_A + PHASE_B) return "B";
    if (tick <= PHASE_A + PHASE_B + PHASE_C) return "C";
    return "D";
}

int main(int argc, char** argv) {
    const char* genome_path = "/workspaces/the_colony/ecosystem/memory_retention/harness/genomes_selected.bin";
    int logging = 1;
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "--genomes=", 10) == 0) genome_path = argv[i] + 10;
        else if (std::strncmp(argv[i], "--log=", 6) == 0) logging = (argv[i][6] == '1') ? 1 : 0;
    }
    static GenomeRec recs[256];
    int n_recs = 0;
    if (!read_genomes(genome_path, recs, 256, n_recs)) {
        std::fprintf(stderr, "failed to read genomes: %s\n", genome_path);
        return 1;
    }
    FILE* f_mem = nullptr;
    FILE* f_act = nullptr;
    FILE* f_trials = nullptr;
    FILE* f_cfg = nullptr;
    if (logging) {
        f_mem = std::fopen("memory_timeseries.csv", "w");
        f_act = std::fopen("action_timeseries.csv", "w");
        f_trials = std::fopen("signal_trials.csv", "w");
        f_cfg = std::fopen("experiment_config.csv", "w");
        if (!f_mem || !f_act || !f_trials || !f_cfg) {
            std::fprintf(stderr, "failed to open output CSV files\n");
            return 1;
        }
        std::fputs("population_seed,organism_id,genome_id,divisor,memory_mode,signal_type,"
                   "trial_id,tick,phase,m0,m1,m2,m3,m4,m5,m6,m7\n", f_mem);
        std::fputs("population_seed,organism_id,genome_id,divisor,memory_mode,signal_type,"
                   "trial_id,tick,phase,out0,out1,out2,out3,out4\n", f_act);
        std::fputs("population_seed,organism_id,genome_id,divisor,memory_mode,signal_type,"
                   "trial_id,tick,phase,signal_input_index,signal_baseline_value,signal_value,"
                   "genome_source_divisor,genome_age,genome_food_eaten,genome_energy,"
                   "phase_a_ticks,phase_b_ticks,phase_c_ticks,phase_d_ticks,"
                   "hidden_evals,hidden_mul_ov,hidden_add_ov,hidden_eval_ov,"
                   "output_evals,output_mul_ov,output_add_ov,output_eval_ov,"
                   "total_overflow_events,memory_read_zero_ticks\n", f_trials);
        std::fputs("population_seed,organism_id,genome_id,divisor,memory_mode,signal_type,"
                   "trial_id,tick,phase,total_ticks,IN,HID,OUT,ACTION_OUT,MEMORY_CHANNELS,"
                   "phase_a_ticks,phase_b_ticks,phase_c_ticks,phase_d_ticks,"
                   "signal_type_name,signal_input_index,signal_baseline_value,signal_value,"
                   "plasticity_update,evolution,checkpoint_tick,logging\n", f_cfg);
    }
    uint64_t hash = 1469598103934665603ULL;
    uint64_t total_overflow = 0;
    const uint32_t divisors[2] = {16u, 32u};
    for (int gi = 0; gi < n_recs; ++gi) {
        const GenomeRec& rec = recs[gi];
        char genome_id[64];
        std::snprintf(genome_id, sizeof(genome_id), "g%u_%u_%u",
                      rec.pop_seed, rec.source_divisor, rec.organism_id);
        for (int di = 0; di < 2; ++di) {
            uint32_t divisor = divisors[di];
            for (int mode_idx = 0; mode_idx < 2; ++mode_idx) {
                int zero_memory = mode_idx;
                const char* mode_name = zero_memory ? "zero" : "normal";
                for (int sig = 0; sig < 4; ++sig) {
                    int trial_id = sig + 1;
                    const SignalDef& sd = SIGNALS[sig];
                    Organism o;
                    std::memset(&o, 0, sizeof(o));
                    o.alive = true;
                    o.id = static_cast<uint16_t>(rec.organism_id);
                    for (int i = 0; i < HID * OUT; ++i) o.w2_plastic[i] = rec.g.w2[i];
                    for (int k = 0; k < MEMORY_CHANNELS; ++k) o.memory[k] = 0;
                    for (int k = 0; k < ACTION_OUT; ++k) o.prev_out[k] = 0;
                    OverflowCounters oc; oc.reset();
                    int memory_read_zero_ticks = 0;
                    for (int tick = 1; tick <= TICKS; ++tick) {
                        const char* phase = phase_for_tick(tick);
                        fixed in[IN];
                        for (int i = 0; i < IN; ++i) in[i] = 0;
                        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                            in[IN_MEMORY_BASE + k] = clamp_fixed(o.memory[k], -FIXED_ONE, FIXED_ONE);
                        }
                        bool signal_active = (sig > 0) && (phase[0] == 'B' || phase[0] == 'D');
                        if (signal_active) in[sd.input_index] = sd.value;
                        bool mem_zero_before = true;
                        for (int k = 0; k < MEMORY_CHANNELS; ++k) if (in[IN_MEMORY_BASE + k] != 0) mem_zero_before = false;
                        if (zero_memory && mem_zero_before) memory_read_zero_ticks++;
                        fixed out[OUT], h[HID];
                        forward_plastic_checked(o, rec.g, in, out, h, oc);
                        double outv[ACTION_OUT];
                        for (int k = 0; k < ACTION_OUT; ++k) outv[k] = static_cast<double>(out[k]) / 65536.0;
                        for (int k = 0; k < MEMORY_CHANNELS; ++k) {
                            fixed scaled = div(out[OUT_MEMORY_BASE + k], from_int(divisor));
                            fixed m = clamp_fixed(scaled, -FIXED_ONE, FIXED_ONE);
                            if (zero_memory) m = 0;
                            o.memory[k] = m;
                        }
                        for (int k = 0; k < MEMORY_CHANNELS; ++k) hash = fnv1a(hash, static_cast<uint32_t>(o.memory[k]));
                        for (int k = 0; k < ACTION_OUT; ++k) hash = fnv1a(hash, static_cast<uint32_t>(out[k]));
                        if (logging) {
                            std::fprintf(f_mem, "%u,%u,%s,%u,%s,%d,%d,%d,%s",
                                         rec.pop_seed, rec.organism_id, genome_id, divisor,
                                         mode_name, sig, trial_id, tick, phase);
                            for (int k = 0; k < MEMORY_CHANNELS; ++k)
                                std::fprintf(f_mem, ",%.8f", static_cast<double>(o.memory[k]) / 65536.0);
                            std::fputc('\n', f_mem);
                            std::fprintf(f_act, "%u,%u,%s,%u,%s,%d,%d,%d,%s",
                                         rec.pop_seed, rec.organism_id, genome_id, divisor,
                                         mode_name, sig, trial_id, tick, phase);
                            for (int k = 0; k < ACTION_OUT; ++k) std::fprintf(f_act, ",%.8f", outv[k]);
                            std::fputc('\n', f_act);
                        }
                    }
                    uint64_t ov = oc.total_events();
                    total_overflow += ov;
                    if (logging) {
                        std::fprintf(f_trials,
                                     "%u,%u,%s,%u,%s,%d,%d,%d,%s,%d,0,%.6f,%u,%u,%d,%.6f,%d,%d,%d,%d,"
                                     "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%d\n",
                                     rec.pop_seed, rec.organism_id, genome_id, divisor, mode_name,
                                     sig, trial_id, TICKS, "trial", sd.input_index,
                                     static_cast<double>(sd.value) / 65536.0,
                                     rec.source_divisor, rec.age, rec.food_eaten,
                                     static_cast<double>(rec.energy) / 65536.0,
                                     PHASE_A, PHASE_B, PHASE_C, PHASE_D,
                                     static_cast<unsigned long long>(oc.hidden_evals),
                                     static_cast<unsigned long long>(oc.hidden_mul_ov),
                                     static_cast<unsigned long long>(oc.hidden_add_ov),
                                     static_cast<unsigned long long>(oc.hidden_eval_ov),
                                     static_cast<unsigned long long>(oc.output_evals),
                                     static_cast<unsigned long long>(oc.output_mul_ov),
                                     static_cast<unsigned long long>(oc.output_add_ov),
                                     static_cast<unsigned long long>(oc.output_eval_ov),
                                     static_cast<unsigned long long>(ov),
                                     memory_read_zero_ticks);
                        std::fprintf(f_cfg,
                                     "%u,%u,%s,%u,%s,%d,%d,0,config,"
                                     "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,"
                                     "%s,%d,0,%.6f,0,0,100000,%d\n",
                                     rec.pop_seed, rec.organism_id, genome_id, divisor, mode_name,
                                     sig, trial_id, TICKS, IN, HID, OUT, ACTION_OUT,
                                     MEMORY_CHANNELS, PHASE_A, PHASE_B, PHASE_C, PHASE_D,
                                     sd.name, sd.input_index, static_cast<double>(sd.value) / 65536.0,
                                     logging);
                    }
                }
            }
        }
    }
    if (logging) {
        std::fclose(f_mem); std::fclose(f_act); std::fclose(f_trials); std::fclose(f_cfg);
    }
    std::printf("genomes=%d hash=%016llx total_overflow=%llu logging=%d\n",
                n_recs, static_cast<unsigned long long>(hash),
                static_cast<unsigned long long>(total_overflow), logging);
    return 0;
}
