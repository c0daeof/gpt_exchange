#include "brain.h"
#include "stability_diag.h"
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
    const bool dbg = g_sd_enabled;
    uint64_t hm = 0, ha = 0, ho = 0;
    uint64_t omk[OUT] = {}, oak[OUT] = {}, ook[OUT] = {};
    if (dbg) {
        g_sd_hidden_evals += HID;
        g_sd_output_evals += OUT;
        for (int k = 0; k < OUT; ++k) g_sd_out_evals[k]++;
    }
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
    for (int k = 0; k < OUT; ++k) {
        fixed s = g.b2[k];
        bool ov = false;
        for (int j = 0; j < HID; ++j) {
            fixed term = mul(h_out[j], o.w2_plastic[j * OUT + k]);
            if (dbg) {
                int64_t em = (static_cast<int64_t>(h_out[j]) * static_cast<int64_t>(o.w2_plastic[j * OUT + k])) >> 16;
                if (em < INT32_MIN || em > INT32_MAX) { om++; omk[k]++; ov = true; }
                int64_t ea = static_cast<int64_t>(s) + static_cast<int64_t>(term);
                if (ea < INT32_MIN || ea > INT32_MAX) { oa++; oak[k]++; ov = true; }
            }
            s = add(s, term);
        }
        if (ov) { oo++; ook[k]++; }
        out[k] = s;
    }
    if (dbg) {
        g_sd_hidden_mul_ov += hm;
        g_sd_hidden_add_ov += ha;
        g_sd_hidden_evals_ov += ho;
        g_sd_output_mul_ov += om;
        g_sd_output_add_ov += oa;
        g_sd_output_evals_ov += oo;
        for (int k = 0; k < OUT; ++k) {
            g_sd_out_mul_ov[k] += omk[k];
            g_sd_out_add_ov[k] += oak[k];
            g_sd_out_evals_ov[k] += ook[k];
        }
    }
}
