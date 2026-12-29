#include "brain.h"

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
    for (int j = 0; j < HID; ++j) {
        fixed s = g.b1[j];
        for (int i = 0; i < IN; ++i) {
            s = add(s, mul(in[i], g.w1[i * HID + j]));
        }
        h_out[j] = (s > 0) ? s : 0;
    }
    for (int k = 0; k < OUT; ++k) {
        fixed s = g.b2[k];
        for (int j = 0; j < HID; ++j) {
            s = add(s, mul(h_out[j], o.w2_plastic[j * OUT + k]));
        }
        out[k] = s;
    }
}
