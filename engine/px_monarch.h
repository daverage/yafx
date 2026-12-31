/* SPDX-License-Identifier: AGPL-3.0-only
 * DRIVE MONARCH: an AnalogMan King of Tone style overdrive (one channel). Ported to C from Monarch of Tone,
 * https://github.com/tehguitarist/Monarch-of-Tone (src/dsp, commit b312b7de), Copyright (C) tehguitarist, AGPL-3.0. This file keeps that licence.
 * The circuit's values, and the corrections its author fitted to recordings of the pedal, are the original's:
 *   1. input 22 nF and 1M; an op-amp stage, gain 1 + (1k + DRIVE, beside 100 pF) / (10 nF, then 27k beside 33k + 10 nF);
 *   2. its rails (+3.9 V, -2.7 V), more gain past DRIVE 50, a bass shelf, a low-mid cut at low DRIVE and a treble trim;
 *   3. an inverting stage, gain 22 over 159 Hz. MODE: rails only (boost); soft diodes in its feedback, up to 1.6 V (overdrive); a hard diode pair behind it (distortion);
 *   4. the pedal's even harmonics, which a symmetric circuit has not; in overdrive some low mids back when it clips hard;
 *   5. TONE (25k, 10 nF) and PRESENCE (50k, 10 nF).
 * Changed for the pedal: the filters under 200 Hz of steps 2 and 3 run at the base rate, their output a straight line between its samples; no antiderivative antialiasing (the oversampling is the engine's half-bands); step 4 runs at the base rate; the diodes are solved with
 * px_omega.h, px_tanh instead of tanh; the output's 0.16 Hz high-pass is left out; single precision; LEVEL is the other drives'.
 * Checked against the original's equations: tests/engine/monarch_test.c. Part of px_dsp.c. */
#pragma once
#include "px_omega.h"
enum { MON_BOOST, MON_OD, MON_DIST };
static inline float mon_db(float d) { return powf(10.0f, d * 0.05f); }
static inline float mon_tan(float x) { return sinf(x) / cosf(x); }
/* the original's first-order shelf, zero and pole prewarped, as hi x + lo lowpass(x) */
static void mon_shelf(float glo, float ghi, float pivot, float fs, float *k, float *hi, float *lo)
{
    const float rt = sqrtf(ghi / glo), wz = PI_F * pivot / rt / fs, wp = PI_F * pivot * rt / fs;
    *k = rod_g(pivot * rt, fs); *hi = ghi; *lo = ghi * (mon_tan(wz) / mon_tan(wp) - 1.0f);
}
/* the numbers for the settings of the moment, c[] = DRIVE, TONE, PRESENCE */
static void mon_net(px_monarch *r)
{
    const float fs = r->sr, os = r->osr, d = r->c[0], R = 990.099f + 100e3f * d;
    {   /* the first stage's ground leg and its feedback; the original's top-octave correction for the bilinear transform */
        const float g4 = 2.0f * 10e-9f * fs, r3 = 1.0f / g4, g33 = 1.0f / (33e3f + r3), s = 1.0f / (g4 + 1.0f / 27e3f + g33), g = 1.0f / (2.0f * fs * R * 100e-12f);
        r->xa = g4 * s; r->xb = g33 * s; r->k3 = 2.0f * r3 * g33; r->rg = R * g4; r->kz = g / (1.0f + g);
        const float top = 0.42f * fs, pv = top < 16000.0f ? top : 16000.0f, fc = 1.0f / (2.0f * PI_F * R * 100e-12f), a = fs / PI_F * mon_tan(PI_F * pv / fs) / fc, b = pv / fc;
        float gh = powf((1.0f + a * a) / (1.0f + b * b), 0.2f);                                        /* 0.4 of the lift, in dB */
        if (gh < 1.0f) gh = 1.0f;
        const float pg = top / sqrtf(gh);
        mon_shelf(1.0f, gh, pv < pg ? pv : pg, fs, &r->kw, &r->w0, &r->w1);
        const float n = 1.0f / (r->w0 + r->w1); r->w0 *= n; r->w1 *= n;
    }
    {
        float mk = 14.0f * (d - 0.5f), bb = 3.0f - (d < 0.5f ? 6.0f * (0.5f - d) : 2.5f * (d - 0.5f)), bc = 10.909f * (0.55f - d), hi;
        mk = mk < 0.0f ? 0.0f : mk > 6.0f ? 6.0f : mk; bb = bb < 0.0f ? 0.0f : bb; bc = bc < 0.0f ? 0.0f : bc > 6.0f ? 6.0f : bc;
        r->mk = mon_db(mk);
        mon_shelf(mon_db(bb), 1.0f, 85.0f, fs, &r->kb, &hi, &r->bl);
        const float A = powf(10.0f, -bc * 0.025f), g = mon_tan(PI_F * 185.0f / fs), k = 1.0f / (0.5f * A);
        r->a1 = 1.0f / (1.0f + g * (g + k)); r->a2 = g * r->a1; r->a3 = g * r->a2; r->m1 = k * (A * A - 1.0f);
        mon_shelf(1.0f, mon_db(-1.3f), 4500.0f, os, &r->kt, &r->th, &r->tl);
    }
    {   /* TONE's wiper W and the output T, loaded by the volume pot's 100k */
        const float t = r->c[1], ra = 25e3f * (1.0f - t), ga = 1.0f / (ra < 1.0f ? 1.0f : ra), r8 = 1.0f / (2.0f * 10e-9f * fs), gb = 1.0f / (25e3f * t + r8),
                    g9 = 1.0f / (50e3f * r->c[2] + r8), g13 = 1.0f / 6.8e3f, st = 1.0f / (g13 + 1e-5f + g9), dw = 1.0f / (ga + gb + g13 - g13 * g13 * st);
        r->tx = ga * dw; r->t8 = gb * dw; r->t9 = g13 * g9 * st * dw; r->ow = g13 * st; r->o9 = g9 * st; r->k8 = 2.0f * r8 * gb; r->k9 = 2.0f * r8 * g9;
    }
}
/* DRIVE, TONE, LEVEL, PRESENCE, MODE */
static void mon_set(px_monarch *r, float sr, int os, const uint8_t *q)
{
    r->sr = sr; r->osr = sr * (float)os;
    r->m = q[4] < 34 ? MON_BOOST : q[4] < 67 ? MON_OD : MON_DIST;
    r->khp = rod_g(1.0f / (2.0f * PI_F * 1e6f * 22e-9f), sr);
    r->k7 = rod_g(1.0f / (2.0f * PI_F * 10e3f * 100e-9f), sr);
    r->kdc = rod_g(3.183f, sr); r->kd7 = rod_g(3.183f, r->osr); r->ke = rod_g(31.83f, sr); r->km = rod_g(400.0f, sr); r->kl = rod_g(150.0f, sr);
    { float hi; mon_shelf(mon_db(2.0f), 1.0f, 520.0f, sr, &r->ko, &hi, &r->ol); }
    r->t[0] = f01(q[0]); r->t[1] = f01(q[1]); r->t[2] = f01(q[3]); r->t[3] = 2.0f * f01(q[2]);
    if (!r->on) for (int k = 0; k < 4; k++) r->c[k] = r->t[k];                                          /* from silence: at the settings, not gliding to them */
    r->on = 1; r->net = 1;
}
#define MON_KNEE 0.3f
static inline float mon_rail(float v, float kp, float kn)   /* straight to 0.3 V under a rail, then rounded into it */
{
    if (v > kp) return kp + MON_KNEE * px_tanh((v - kp) * (1.0f / MON_KNEE));
    if (v < -kn) return -kn + MON_KNEE * px_tanh((v + kn) * (1.0f / MON_KNEE));
    return v;
}
static __attribute__((noinline)) void mon_run(px_monarch *r, px_hb *hb, float *xb, int n, int os, float strim)
{
    float lv = r->c[3] * strim;
    for (int k = 0; k < 4; k++) if (r->c[k] != r->t[k]) {
        const float d = r->t[k] - r->c[k], m = 1e-4f * px_abs(r->t[k]) + 1e-5f;
        r->c[k] = px_abs(d) <= m ? r->t[k] : r->c[k] + 0.15f * d; r->net |= k < 3;
    }
    if (r->net) { mon_net(r); r->net = 0; }
    const float dl = (r->c[3] * strim - lv) / (float)n;
    const px_monarch c = *r;                           /* (the loops only read the numbers) */
    {   /* the first stage: linear, at the base rate */
        float h = c.hp, h3 = c.h3, h4 = c.h4, z = c.z, w = c.w;
        for (int i = 0; i < n; i++) {
            const float x = xb[i] * PXP_EMF_PER_UNIT + ((i & 1) ? 1e-15f : -1e-15f); float l, u;
            ROD_LP(l, h, x, c.khp);
            const float v = x - l, d4 = v - h4, vx = c.xa * d4 + c.xb * h3, dv = d4 - vx;
            h4 += 2.0f * dv; h3 += c.k3 * (vx - h3);
            ROD_LP(u, z, c.rg * dv, c.kz);
            u += v;
            ROD_LP(l, w, u, c.kw);
            xb[i] = c.w0 * u + c.w1 * l;
        }
        r->hp = h; r->h3 = h3; r->h4 = h4; r->z = z; r->w = w;
    }
    float *const u = px_os_u, *const gn = px_os_t;     /* gn: what the second stage gets, at the base rate */
    os_up(hb, xb, u, n, os, px_os_m, px_os_d);
    {
        const float asym = c.m == MON_DIST ? 0.0f : 0.6f, kp = 3.0f + asym, kn = 3.0f - asym;
        const float nv = c.m == MON_OD ? 3.024f * 0.02585f : 1.752f * 0.02585f, inv = 1.0f / nv, od = nv * (220.0f / 226.8f), odi = -22.0f * inv,
                    l = c.m == MON_OD ? -12.3133693f : -9.7965650f;                                         /* ln(Is R / nVt): 1.548 pA and 226.8k, 2.52 nA and 1k */
        float b = c.b, i1 = c.i1, i2 = c.i2, t = c.th1, h7 = c.h7, dc = c.dc7, lo = c.lo, *p = u;
        const float mk = c.mk, th = c.th, tl = c.tl, kt = c.kt, q = 1.0f / (float)os;
        for (int i = 0; i < n; i++) {
            /* everything under 200 Hz (the bass shelf, the low-mid cut, the second stage's 159 Hz) once a sample of the base rate, as what it adds to the signal; it is
             * a line between those points above it. lo: what it adds at the start of these os samples, ld a step */
            float x = 0.0f, y;
            for (int j = 0; j < os; j++) { float r_ = mon_rail(p[j], kp, kn) * mk; ROD_LP(y, t, r_, kt); p[j] = r_ = th * r_ + tl * y; x += r_; }
            x *= q;
            const float x0 = x;
            ROD_LP(y, b, x, c.kb); x += c.bl * y;
            const float v3 = x - i2, v1 = c.a1 * i1 + c.a2 * v3, v2 = i2 + c.a2 * i1 + c.a3 * v3;
            i1 = 2.0f * v1 - i1; i2 = 2.0f * v2 - i2; x += c.m1 * v1;
            gn[i] = p[0] + (x - x0);
            ROD_LP(y, h7, x, c.k7);
            const float to = x - y - x0, ld = (to - lo) * q;
            if (c.m == MON_OD) for (int j = 0; j < os; j++, p++) {
                lo += ld;
                float v = *p + lo;
                v = v * (-22.0f * 6.8f / 226.8f) + od * px_diodes(v * odi, l);
                if (v > 0.5f) v = 0.5f + 1.1f * px_tanh((v - 0.5f) * (1.0f / 1.1f)); else if (v < -0.5f) v = -0.5f + 1.1f * px_tanh((v + 0.5f) * (1.0f / 1.1f));
                *p = v;
            }
            else if (c.m == MON_BOOST) for (int j = 0; j < os; j++, p++) { lo += ld; *p = mon_rail(-22.0f * (*p + lo), kp, kn); }
            else for (int j = 0; j < os; j++, p++) {
                lo += ld;
                const float v = mon_rail(-22.0f * (*p + lo), kp, kn);
                ROD_LP(y, dc, v, c.kd7);               /* (the mean off first: it would shift the diodes' limits) */
                *p = nv * px_diodes((v - y) * inv, l);
            }
            lo = to;
        }
        r->b = b; r->i1 = i1; r->i2 = i2; r->th1 = t; r->h7 = h7; r->dc7 = dc; r->lo = lo;
    }
    os_down(hb, u, xb, n, os, px_os_m, px_os_d);
    {   /* the even harmonics, the low mids, TONE and PRESENCE */
        static const float MID[3] = {0.0f, -0.267f, -0.0706f}, LOW[3] = {-0.017f, -0.0178f, -0.0153f}, CLAMP[3] = {4.9f / 3.3f, 4.9f / 1.64f, 4.9f / 0.584f};
        const float mid = MID[c.m], low = LOW[c.m], kc = CLAMP[c.m], ol = c.m == MON_OD ? c.ol : 0.0f;
        float g1 = c.g1, dc = c.dc, ev = c.ev, gh = c.gh, m1 = c.ms, xl = c.xl, m2 = c.ml, gl = c.gl, le = c.le, os1 = c.os1, h8 = c.h8, h9 = c.h9;
        for (int i = 0; i < n; i++) {
            const float g = g1, ag = px_abs(g) - 0.37f; g1 = gn[i];   /* a sample late, as the signal is from the half-bands */
            float x = xb[i], y, a = 0.0f, q;
            if (c.m != MON_DIST) { ROD_LP(y, dc, x, c.kdc); x -= y; }
            float out = x;
            if (mid != 0.0f) {                         /* above 400 Hz: the squared drive, less its mean */
                ROD_LP(a, ev, ag > 0.0f ? ag : 0.0f, c.ke);
                ROD_LP(y, gh, g, c.km);
                q = px_tanh(3.5f * (g - y)); q *= q;
                ROD_LP(y, m1, q, c.kdc);
                out += mid * px_tanh(4.0f * a) * (q - y);
            }
            ROD_LP(y, xl, x, c.kl);                    /* below 150 Hz: the squared output, less as it is driven harder */
            q = px_tanh(kc * y); q *= q;
            ROD_LP(y, m2, q, c.kdc); q -= y;
            ROD_LP(y, gl, g, c.kl); y = px_abs(y) - 0.225f;
            ROD_LP(y, le, y > 0.0f ? y : 0.0f, c.kdc); y *= 7.4f;
            out += low * q / (1.0f + y * y);
            if (ol != 0.0f) { ROD_LP(y, os1, out, c.ko); out += px_tanh(12.0f * a) * ol * y; }
            const float vw = c.tx * out + c.t8 * h8 + c.t9 * h9, vt = c.ow * vw + c.o9 * h9;
            h8 += c.k8 * (vw - h8); h9 += c.k9 * (vt - h9);
            lv += dl; xb[i] = vt * lv;
        }
        r->g1 = g1; r->dc = dc; r->ev = ev; r->gh = gh; r->ms = m1; r->xl = xl; r->ml = m2; r->gl = gl; r->le = le; r->os1 = os1; r->h8 = h8; r->h9 = h9;
    }
}
