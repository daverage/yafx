/* SPDX-License-Identifier: GPL-3.0-or-later
 * DRIVE MUFF: a Big Muff style fuzz. Ported to C from BYOD, https://github.com/Chowdhury-DSP/BYOD (src/processors/drive/big_muff and tone/BigMuffTone,
 * commit 1cf22b6a), Copyright (C) Jatin Chowdhury, GPL-3.0. The circuit's maths and values are the original's:
 *   1. a low-pass (its "harmonics") and SUSTAIN;
 *   2. two transistor stages in a row, each 100 nF into 10k + 100k, then a gain of -66.7 with 470k, a diode pair and a capacitor in its feedback;
 *   3. the tone control: a low and a high path mixed, whose gap is the mid scoop, with the original's MIDS; 4. a 16 Hz high-pass and LEVEL.
 * MODEL is its presets Triangle, Ram's Head and Russian: their low-pass, feedback capacitor and tone parts.
 * Changed for the pedal: the diode stage is not solved at every sample by Newton's method (4 or 8 rounds, an exponential each): written as
 * a v + b sinh(v / Vt) = w it is one fixed curve, kept in a table (tools/gen_muff.py). The tone and the last high-pass run at the base rate.
 * SUSTAIN goes up to 10, not 2: the original leaves out the pedal's first transistor stage, which gives the clipping stages about that much more.
 * Checked against the original: tests/engine/muff_test.c. Part of px_dsp.c. */
#pragma once
#include "px_muff_table.h"
#define MUFF_A (-10000.0f / 150.0f)                    /* a stage's gain, and its input resistor R20 */
#define MUFF_R20 100e3f
#define MUFF_K (100e3f / 110e3f)                       /* the coupling capacitor's divider */
static int muff_model(int v) { return v < 34 ? 0 : v < 67 ? 1 : 2; }
/* SUSTAIN, TONE, LEVEL, MIDS, MODEL */
static void muff_set(px_muff *r, float sr, int os, const uint8_t *q)
{
    static const float LP[3] = {1838.0f, 11932.0f, 11932.0f},                                          /* the presets' harmonics 0.57, 0.88, 0.88 */
                       PT[3][4] = {{22e3f, 10e-9f, 4e-9f, 22e3f}, {33e3f, 10e-9f, 4e-9f, 33e3f}, {20e3f, 10e-9f, 3.9e-9f, 22e3f}};   /* R8, C8, C9, R5 */
    const int m = muff_model(q[4]); const float osr = sr * (float)os;
    r->m = (uint8_t)m;
    r->t[0] = 0.4f + 9.6f * powf(f01(q[0]), 1.4150375f);                                               /* 0.4 to 10, 4 at noon (the original: 0.4 to 2, 1 at noon) */
    r->t[1] = 2.0f * f01(q[2]);
    r->klp = rod_g(LP[m], osr);
    r->khp = rod_g(1.0f / (2.0f * PI_F * 100e-9f * 110e3f), osr);
    r->kdc = rod_g(16.0f, sr);
    {
        const float *c = PT[m], R8 = c[0], C8 = c[1], C9 = c[2], R5 = c[3] * (0.35f + 1.3f * f01(q[3])), RT = 100e3f, za = f01(q[1]) * RT, zb = RT - za,
                    phi = C8 * C9 * R5 * R8, b2 = phi * za, b1 = C9 * R5 * (R8 + RT), b0 = R5 + zb, a2 = phi * RT, a1 = C8 * R8 * (R5 + RT) + b1, a0 = R5 + R8 + RT,
                    wc = 1.0f / sqrtf(R8 * C8 * R5 * C9), h = wc / (2.0f * sr), K = wc * cosf(h) / sinf(h), K2 = K * K, n = 1.0f / (a2 * K2 + a1 * K + a0);
        r->tone.b0 = (b2 * K2 + b1 * K + b0) * n; r->tone.b1 = 2.0f * (b0 - b2 * K2) * n; r->tone.b2 = (b2 * K2 - b1 * K + b0) * n;
        r->tone.a1 = 2.0f * (a0 - a2 * K2) * n;   r->tone.a2 = (a2 * K2 - a1 * K + a0) * n;
    }
    if (!r->on) {                                      /* from silence: at the settings, the stages at rest */
        r->c[0] = r->t[0]; r->c[1] = r->t[1];
        for (int k = 0; k < 2; k++) { r->hp[k] = k ? MUFF_REST : 0.0f; r->s[k] = MUFF_REST * MUFF_G[m][os == 4]; }
    }
    r->on = 1;
}
/* one stage: x in, v (its output less the bias, which the next capacitor takes off) */
#define MUFF_STAGE(x, hp, s) do {                                                                                       \
        float l_; ROD_LP(l_, hp, x, khp);                                                                               \
        const float w_ = MUFF_A * ((x - l_) * MUFF_K - MUFF_R20 * s) - 0.7f, a_ = px_abs(w_);                           \
        const float p_ = a_ * (float)MUFF_N / (a_ + MUFF_C); int i_ = (int)p_; if (!(i_ < MUFF_N)) i_ = MUFF_N - 1;     \
        float v_ = tb[i_] + (tb[i_ + 1] - tb[i_]) * (p_ - (float)i_); if (w_ < 0.0f) v_ = -v_;                          \
        s = 2.0f * v_ * g - s; x = v_;                                                                                  \
    } while (0)
static __attribute__((noinline)) void muff_run(px_muff *r, px_hb *hb, float *xb, int n, int os, float strim)
{
    float in = r->c[0] * PXP_EMF_PER_UNIT, lv = r->c[1] * strim;
    for (int k = 0; k < 2; k++) { const float d = r->t[k] - r->c[k], m = 1e-4f * px_abs(r->t[k]); r->c[k] = px_abs(d) <= m ? r->t[k] : r->c[k] + 0.15f * d; }
    const float ds = (r->c[0] * PXP_EMF_PER_UNIT - in) / (float)n, dl = (r->c[1] * strim - lv) / (float)n;
    for (int i = 0; i < n; i++) { in += ds; xb[i] = xb[i] * in + ((i & 1) ? 1e-15f : -1e-15f); }
    float *const u = px_os_u;
    os_up(hb, xb, u, n, os, px_os_m, px_os_d);
    {
        const float klp = r->klp, khp = r->khp, g = MUFF_G[r->m][os == 4], *const tb = MUFF_V[r->m][os == 4];
        float lp = r->lp, h0 = r->hp[0], h1 = r->hp[1], s0 = r->s[0], s1 = r->s[1];
        for (int i = 0; i < os * n; i++) {
            float x;
            ROD_LP(x, lp, u[i], klp);
            MUFF_STAGE(x, h0, s0);
            MUFF_STAGE(x, h1, s1);
            u[i] = x - MUFF_REST;                      /* (nothing at rest: no thump through the filters after) */
        }
        r->lp = lp; r->hp[0] = h0; r->hp[1] = h1; r->s[0] = s0; r->s[1] = s1;
    }
    os_down(hb, u, xb, n, os, px_os_m, px_os_d);
    bq_block(&r->tone, xb, n);
    float dc = r->dc; const float kdc = r->kdc;
    for (int i = 0; i < n; i++) { float l; ROD_LP(l, dc, xb[i], kdc); lv += dl; xb[i] = (xb[i] - l) * lv; }
    r->dc = dc;
}
