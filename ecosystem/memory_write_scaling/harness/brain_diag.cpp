#include "brain.h"
#include "memory_scale_diag.h"
#include <climits>
#include <cstdint>

void forward(const Genome& g, const fixed in[IN], fixed out[OUT]) noexcept {
    fixed h[HID];
    for (int j = 0; j < HID; ++j) {
        fixed s = g.b1[j];
        for (int i = 0; i < IN; ++i) {
            s = add(s, mul(in[i], g.w1[i * HID + j]));
        }
        h[j] = (s > 0) ? s : 0;
    }
    for (int k = 0; k < OUT; ++k) {
        fixed s = g.b2[k];
        for (int j = 0; j < HID; ++j) {
            s = add(s, mul(h[j], g.w2[j * OUT + k]));
        }
        out[k] = s;
    }
}

void forward_plastic(const Organism& o, const Genome& g,
                     const fixed in[IN], fixed out[OUT],
                     fixed h_out[HID]) noexcept {
    const bool dbg = g_ms_enabled;
    uint64_t hm = 0, ha = 0, ho = 0;
    if (dbg) g_ms_hidden_evals += HID;
    for (int j = 0; j < HID; ++j) {
        fixed s = g.b1[j];
        bool ov = false;
        for (int i = 0; i < IN; ++i) {
            fixed term = mul(in[i], g.w1[i * HID + j]);
            if (dbg) {
                int64_t em = (static_cast<int64_t>(in[i]) * static_cast<int64_t>(g.w1[i * HID + j])) >> 16;
                if (em < INT32_MIN || em > INT32_MAX) { hm++; ov = true; }
                int64_t ea = static_cast<int64_t>(s) + static_cast<int64_t>(term);
                if (ea < INT32_MIN || ea > INT32_MAX) { ha++; ov = true; }
            }
            s = add(s, term);
        }
        if (ov) ho++;
        h_out[j] = (s > 0) ? s : 0;
    }
    uint64_t om = 0, oa = 0, oo = 0;
    if (dbg) g_ms_output_evals += OUT;
    for (int k = 0; k < OUT; ++k) {
        fixed s = g.b2[k];
        bool ov = false;
        for (int j = 0; j < HID; ++j) {
            fixed term = mul(h_out[j], o.w2_plastic[j * OUT + k]);
            if (dbg) {
                int64_t em = (static_cast<int64_t>(h_out[j]) * static_cast<int64_t>(o.w2_plastic[j * OUT + k])) >> 16;
                if (em < INT32_MIN || em > INT32_MAX) { om++; ov = true; }
                int64_t ea = static_cast<int64_t>(s) + static_cast<int64_t>(term);
                if (ea < INT32_MIN || ea > INT32_MAX) { oa++; ov = true; }
            }
            s = add(s, term);
        }
        if (ov) oo++;
        out[k] = s;
    }
    if (dbg) {
        g_ms_hidden_mul_ov += hm;
        g_ms_hidden_add_ov += ha;
        g_ms_hidden_evals_ov += ho;
        g_ms_output_mul_ov += om;
        g_ms_output_add_ov += oa;
        g_ms_output_evals_ov += oo;
    }
}
