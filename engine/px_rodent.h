/* SPDX-License-Identifier: GPL-3.0-or-later
 * DRIVE RODENT: a ProCo RAT style distortion. Ported to C from Rodent, https://github.com/accraze/rodent (src/lib.rs, version 0.2.0),
 * Copyright (C) accraze, GPL-3.0-or-later. The circuit's maths and values are the original's:
 *   1. the LM308 stage: gain 1 + Rdist / Zground, the ground leg 47R + 2.2 uF beside 560R + 4.7 uF (two high-passes, about 1.5 kHz and 60 Hz), its
 *      bandwidth falling as the gain rises (100 pF, 1 MHz gain-bandwidth), clipping at the rails and limited to 0.3 V/us;
 *   2. a diode pair to ground: 1N914, LEDs or 1N34A;   3. FILTER: 1.5k + 100k into 3.3 nF, darker as it is turned up;   4. the volume.
 * Changed for the pedal: the oversampling is the engine's half-bands (px_drive_os.h) instead of two 8th-order Butterworths, x2 in front of a NAM amp; px_tanh
 * instead of tanh; settings glide over the blocks; LEVEL is the other drives' (50 = about the guitar's loudness at the settings it starts with).
 * Checked against the original: tests/engine/rodent_test.c. Part of px_dsp.c. */
#pragma once
#define ROD_RAIL 4.5f
#define ROD_OUT 0.5f                                   /* engine units a volt at LEVEL 50, before the type's trim (px_trim.h) */
static inline float rod_g(float fc, float fs) { const float m = fs * 0.45f, w = PI_F * (fc < m ? fc : m) / fs, g = sinf(w) / cosf(w); return g / (1.0f + g); }
/* DIST, FILTER, LEVEL, DIODES */
static void rod_set(px_rodent *r, float sr, int os, const uint8_t *q)
{
    const float osr = sr * (float)os, rd = 100e3f * (powf(10.0f, 2.0f * f01(q[0])) - 1.0f) / 99.0f;     /* the audio taper pot */
    const float ng = 1.0f + rd * (1.0f / 47.0f + 1.0f / 560.0f), f1 = 1.0f / (2.0f * PI_F * (rd > 1.0f ? rd : 1.0f) * 100e-12f), f2 = 1e6f / ng;
    r->t[0] = rd;
    r->t[1] = rod_g(f1 < f2 ? f1 : f2, osr);
    r->t[2] = rod_g(1.0f / (2.0f * PI_F * (1.5e3f + 100e3f * f01(q[1])) * 3.3e-9f), sr);
    r->t[3] = q[3] < 34 ? 0.6f : q[3] < 67 ? 1.7f : 0.3f;                                              /* the diodes' forward voltage */
    r->t[4] = 2.0f * f01(q[2]) * ROD_OUT;
    r->khi = rod_g(1.0f / (2.0f * PI_F * 47.0f * 2.2e-6f), osr);
    r->klo = rod_g(1.0f / (2.0f * PI_F * 560.0f * 4.7e-6f), osr);
    r->step = 0.3e6f / osr;
    if (!r->on) for (int k = 0; k < 5; k++) r->c[k] = r->t[k];                                          /* from silence: at the settings, not gliding to them */
    r->on = 1;
}
/* the original's one-pole (topology-preserving), K = g / (1 + g): the low-pass; the state S moves on */
#define ROD_LP(y, S, x, K) do { const float v_ = ((x) - S) * (K); y = v_ + S; S = y + v_; } while (0)
static __attribute__((noinline)) void rod_run(px_rodent *r, px_hb *hb, float *xb, int n, int os, float strim)
{
    const float rd0 = r->c[0], lv0 = r->c[4] * strim;
    for (int k = 0; k < 5; k++) { const float d = r->t[k] - r->c[k], m = 1e-4f * px_abs(r->t[k]); r->c[k] = px_abs(d) <= m ? r->t[k] : r->c[k] + 0.15f * d; }
    for (int i = 0; i < n; i++) xb[i] = xb[i] * PXP_EMF_PER_UNIT + ((i & 1) ? 1e-15f : -1e-15f);
    float *const u = px_os_u;
    os_up(hb, xb, u, n, os, px_os_m, px_os_d);
    {
        const int m = os * n;
        const float khi = r->khi, klo = r->klo, kbw = r->c[1], st = r->step, dv = r->c[3], idv = 1.0f / dv, drd = (r->c[0] - rd0) / (float)m;
        float hi = r->hi, lo = r->lo, bw = r->bw, op = r->op, rd = rd0;
        for (int i = 0; i < m; i++) {
            const float x = u[i]; float a, b, g;
            ROD_LP(a, hi, x, khi);
            ROD_LP(b, lo, x, klo);
            rd += drd;
            const float ig = rd * ((x - a) * (1.0f / 47.0f) + (x - b) * (1.0f / 560.0f));
            ROD_LP(g, bw, ig, kbw);
            float d = ROD_RAIL * px_tanh((x + g) * (1.0f / ROD_RAIL)) - op;
            d = d > st ? st : d; d = d < -st ? -st : d;
            op += d;
            u[i] = dv * px_tanh(op * idv);
        }
        r->hi = hi; r->lo = lo; r->bw = bw; r->op = op;
    }
    os_down(hb, u, xb, n, os, px_os_m, px_os_d);
    float s = r->tone, v = lv0; const float kt = r->c[2], dv = (r->c[4] * strim - lv0) / (float)n;
    for (int i = 0; i < n; i++) { float y; ROD_LP(y, s, xb[i], kt); v += dv; xb[i] = y * v; }
    r->tone = s;
}
