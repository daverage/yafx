/* DRIVE BRIT CRUNCH (engine/px_crunch.h) against the pedal it was ported from: cf_* below is Timbrex's Cruncher (github.com/victorcosta/timbrex, commit ba72088a,
 * Copyright (C) Victor Costa) in C, with its own solvers: the op-amps with their 15 MHz and 7 V/us, the diodes by Newton's method, double precision,
 * everything at the oversampled rate, through the engine's resampler. Then its use in the engine. SPDX-License-Identifier: AGPL-3.0-only */
#include <stdio.h>
#include <stdlib.h>
#include "../../engine/px_dsp.c"
#define SR 44100.0f
typedef struct { double b[3], a[3], x[2], y[2]; } cf_iir;
typedef struct { cf_iir in, load, out; double T, g3, r4, gg, i1, b1, r5, gin, g6, i2, b2, r7, g1, Is, nVt; int none;
                 double vo1, u1, vC3, i3, vC4, i4, vo2, u2, vC5, i5, vC6, i6, vC7, i7, v; } cf;
#define cf_SLEW 7.0e6
#define cf_IVL (6.283185307179586 * 15.0e6 / cf_SLEW)
static void cf_bil(cf_iir *f, const double *n, const double *d, double K)      /* n, d: s^0, s^1, s^2 */
{
    const double z = d[2] * K * K + d[1] * K + d[0]; memset(f, 0, sizeof *f);
    f->b[0] = (n[2] * K * K + n[1] * K + n[0]) / z; f->b[1] = 2 * (n[0] - n[2] * K * K) / z; f->b[2] = (n[2] * K * K - n[1] * K + n[0]) / z;
    f->a[1] = 2 * (d[0] - d[2] * K * K) / z; f->a[2] = (d[2] * K * K - d[1] * K + d[0]) / z;
}
static double cf_hist(const cf_iir *f) { return f->b[1] * f->x[0] + f->b[2] * f->x[1] - f->a[1] * f->y[0] - f->a[2] * f->y[1]; }
static void cf_push(cf_iir *f, double x, double y) { f->x[1] = f->x[0]; f->x[0] = x; f->y[1] = f->y[0]; f->y[0] = y; }
static double cf_run(cf_iir *f, double x) { const double y = f->b[0] * x + cf_hist(f); cf_push(f, x, y); return y; }
static double cf_opamp(double vp, double up, double vplus, double hist, double b0, double hT, double *t)   /* dv/dt = slew tanh(e / Vlin), trapezoidal: bisection, then as many Newton steps as it takes */
{
    double lo = vp + hT * (up - cf_SLEW), hi = vp + hT * (up + cf_SLEW), v = 0;
    for (int n = 0; n < 60; n++) { v = 0.5 * (lo + hi); if (v - vp - hT * (cf_SLEW * tanh((vplus - hist - b0 * v) * cf_IVL) + up) > 0) hi = v; else lo = v; }
    *t = tanh((vplus - hist - b0 * v) * cf_IVL);
    return v;
}
static void cf_init(cf *r, double fs, double d, double e, double a, int m)
{
    memset(r, 0, sizeof *r); const double T = r->T = 1 / fs, K = 2 * fs;
    { const double n[3] = {0, 22e-9 * 1e6, 0}, q[3] = {1, 22e-9 * 1e3 + 1e6 * 1e-9 + 22e-9 * 1e6, 22e-9 * 1e3 * 1e6 * 1e-9}; cf_bil(&r->in, n, q, K); }
    r->g3 = 2 * 100e-12 / T; r->r4 = T / (2 * 220e-9); r->gg = 1 / (1e3 + r->r4); r->r5 = T / (2 * 100e-9); r->g6 = 2 * 100e-12 / T; r->r7 = T / (2 * 2.2e-6); r->g1 = 1 / (470 + r->r7);
    const double gf = 1 / (1e3 + 100e3 * d); r->i1 = 1 / (gf + r->g3 + r->gg); r->b1 = (gf + r->g3) * r->i1;
    r->gin = 1 / (10e3 + 100e3 * (1 - d) + r->r5); r->i2 = 1 / (r->gin + 1e-6 + r->g6); r->b2 = (1e-6 + r->g6) * r->i2;
    const double gt = 1 / fmax(1, 10e3 * (pow(81, 1 - e) - 1) / 80), ga = 1 / fmax(1, (1 - a) * 25e3), t9 = fmax(1, a * 25e3) * 22e-9, gL = 1e-5, C8 = 22e-9, C9 = 22e-9;
    const double dS0 = ga + gL, dS1 = ga * t9 + gL * t9 + C9, nA[3] = {ga * gL, C8 * dS0 + ga * (gL * t9 + C9), C8 * dS1}, D[3] = {gt * dS0 + nA[0], gt * dS1 + nA[1], nA[2]},
                 l[3] = {gt * nA[0], gt * nA[1], gt * nA[2]}, o[3] = {gt * ga, gt * ga * t9, 0};
    cf_bil(&r->load, l, D, K); cf_bil(&r->out, o, D, K);
    r->none = m == 2; r->Is = m ? 5.2e-18 : 4.0e-10; r->nVt = m ? 2 * 0.02585 : 1.05 * 0.02585;
}
static double cf_rail(double v) { return v > 2.85 ? 2.85 : v < -2.85 ? -2.85 : v; }
static double cf_tick(cf *r, double x)
{
    const double vp = cf_run(&r->in, x), ih3 = r->g3 * r->vC3 + r->i3, h4 = r->vC4 + r->r4 * r->i4, hi1 = (r->gg * h4 - ih3) * r->i1; double t;
    const double f1 = cf_opamp(r->vo1, r->u1, vp, hi1, r->b1, 0.5 * r->T, &t), vo1 = cf_rail(f1);
    if (vo1 != f1) t = tanh((vp - hi1 - r->b1 * vo1) * cf_IVL);
    double u1 = cf_SLEW * t; if ((vo1 >= 2.85 && u1 > 0) || (vo1 <= -2.85 && u1 < 0)) u1 = 0;
    const double vm1 = r->b1 * vo1 + hi1; r->vC3 = vo1 - vm1; r->i3 = r->g3 * r->vC3 - ih3;
    const double i4 = r->gg * (vm1 - h4); r->vC4 += r->r4 * (i4 + r->i4); r->i4 = i4;
    const double ih6 = r->g6 * r->vC6 + r->i6, h5 = r->vC5 + r->r5 * r->i5, hi2 = (r->gin * (vo1 - h5) - ih6) * r->i2;
    const double f2 = cf_opamp(r->vo2, r->u2, 0, hi2, r->b2, 0.5 * r->T, &t), vo2 = cf_rail(f2);
    if (vo2 != f2) t = tanh((-hi2 - r->b2 * vo2) * cf_IVL);
    double u2 = cf_SLEW * t; if ((vo2 >= 2.85 && u2 > 0) || (vo2 <= -2.85 && u2 < 0)) u2 = 0;
    const double vm2 = r->b2 * vo2 + hi2; r->vC6 = vo2 - vm2; r->i6 = r->g6 * r->vC6 - ih6;
    const double i5 = r->gin * (vo1 - vm2 - h5); r->vC5 += r->r5 * (i5 + r->i5); r->i5 = i5;
    r->vo1 = vo1; r->u1 = u1; r->vo2 = vo2; r->u2 = u2;
    const double h1 = r->vC7 + r->r7 * r->i7, yH = cf_hist(&r->load), gl = r->load.b[0], io = (vo2 - h1) * r->g1 - yH, G = r->g1 + gl; double v = io / G;
    if (!r->none) { double lo = -3, hi = 3; for (int n = 0; n < 60; n++) { v = 0.5 * (lo + hi); if (G * v + 2 * r->Is * sinh(v / r->nVt) > io) hi = v; else lo = v; } }
    const double i7 = (vo2 - v - h1) * r->g1; r->vC7 += r->r7 * (i7 + r->i7); r->i7 = i7;
    cf_push(&r->load, v, gl * v + yH);
    return cf_run(&r->out, v);
}
static int fails;
#define CHECK(c, ...) do { const int ok_ = (c); if (!ok_) fails++; printf("%s ", ok_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); putchar('\n'); } while (0)
#define N 44032                                        /* whole blocks of 64; the last 22050 are measured */
static float in[N], a[N], b[N];
static float mag(const float *y, float hz)
{
    double re = 0, im = 0, w = 0;
    for (int i = 0; i < 22050; i++) { const double h = 0.5 - 0.5 * cos(6.283185307179586 * i / 22050), p = 6.283185307179586 * hz * i / SR; re += h * y[N - 22050 + i] * cos(p); im += h * y[N - 22050 + i] * sin(p); w += h; }
    return (float)(2.0 * sqrt(re * re + im * im) / w);
}
static float rms(const float *y) { double s = 0; for (int i = N - 22050; i < N; i++) s += (double)y[i] * y[i]; return (float)sqrt(s / 22050); }
static void port(int drive, int tone, int air, int power, int os, int step)
{
    static px_crunch r; static px_hb hb[4]; const uint8_t q[5] = {(uint8_t)drive, (uint8_t)tone, 50, (uint8_t)air, (uint8_t)power};
    memset(&r, 0, sizeof r); memset(hb, 0, sizeof hb); cr_set(&r, SR, os, q);
    for (int i = 0; i < N; i++) b[i] = in[i] / PXP_EMF_PER_UNIT;
    for (int i = 0; i < N; i += step) cr_run(&r, hb, b + i, step, os, 1.0f);
}
static void ref(int drive, int tone, int air, int power)
{
    static cf r; static px_hb hb[4]; memset(hb, 0, sizeof hb); cf_init(&r, SR * 4.0, drive * 0.01, tone * 0.01, air * 0.01, power / 50);
    for (int i = 0; i < N; i += 64) { os_up(hb, in + i, px_os_u, 64, 4, px_os_m, px_os_d); for (int j = 0; j < 256; j++) px_os_u[j] = (float)cf_tick(&r, px_os_u[j]); os_down(hb, px_os_u, a + i, 64, 4, px_os_m, px_os_d); }
}
static px_engine e;
int main(void)
{
    static const int S[][4] = {{50, 50, 50, 50}, {50, 50, 50, 0}, {50, 50, 50, 100}, {100, 20, 50, 50}, {0, 80, 50, 100}, {80, 100, 0, 0}, {80, 0, 100, 50}, {100, 50, 100, 100}, {10, 60, 70, 0}};
    static const float HZ[] = {82.0f, 220.0f, 1000.0f}, LV[] = {0.003f, 0.03f, 0.3f};
    float worst = 0, wl = 0, w2 = 0; int count = 0;
    for (unsigned s = 0; s < sizeof S / sizeof *S; s++) for (int h = 0; h < 3; h++) for (int l = 0; l < 3; l++) {
        for (int i = 0; i < N; i++) in[i] = LV[l] * (sinf(6.2831853f * fmodf(HZ[h] * (float)i / SR, 1.0f)) + 0.3f * sinf(6.2831853f * fmodf(2.0f * HZ[h] * (float)i / SR, 1.0f)));
        ref(S[s][0], S[s][1], S[s][2], S[s][3]);
        for (int os = 4; os >= 2; os -= 2) {
            port(S[s][0], S[s][1], S[s][2], S[s][3], os, 64);
            const float ld = 20.0f * log10f(rms(b) / rms(a));
            if (os == 4 && fabsf(ld) > fabsf(wl)) wl = ld;
            float m = 0; for (int k = 1; k <= 20 && HZ[h] * k < 8000.0f; k++) { const float t = mag(a, HZ[h] * k); if (t > m) m = t; }
            for (int k = 1; k <= 20 && HZ[h] * k < 8000.0f; k++) {
                const float x = mag(a, HZ[h] * k), y = mag(b, HZ[h] * k);
                if (x < m * 0.01f) continue;           /* 40 dB under the strongest */
                const float d = 20.0f * log10f(y / x); float *w = os == 4 ? &worst : &w2;
                if (fabsf(d) > fabsf(*w)) { *w = d; if (getenv("V")) printf("  x%d drive %d tone %d air %d power %d, %g Hz at %g V: harmonic %d %+.2f dB\n", os, S[s][0], S[s][1], S[s][2], S[s][3], HZ[h], LV[l], k, d); }
                count++;
            }
        }
    }
    CHECK(fabsf(worst) < 0.5f && fabsf(wl) < 0.1f, "the original's harmonics to 8 kHz, within 40 dB of the strongest: %+.2f dB at worst, loudness %+.3f dB (%d compared)", worst, wl, count);
    CHECK(fabsf(w2) < 1.5f, "x2, in front of a NAM amp: %+.2f dB at worst", w2);

    for (int i = 0; i < N; i++) in[i] = 0.3f * sinf(6.2831853f * fmodf(196.0f * (float)i / SR, 1.0f));
    static float c[N]; port(80, 40, 50, 50, 4, 64); memcpy(c, b, sizeof c); port(80, 40, 50, 50, 4, 32);
    CHECK(!memcmp(b, c, sizeof b), "blocks of 32 and 64: the same samples");
    float pk = 0; memset(in, 0, sizeof in); for (int m = 0; m <= 100; m += 50) { port(100, 50, 50, m, 4, 64); for (int i = 0; i < N; i++) pk = fmaxf(pk, fabsf(b[i])); }
    CHECK(pk < 1e-3f, "silence in, silence out, from the first sample (%g)", pk);

    /* in the engine */
    px_preset_t p; px_preset_factory(&p, 0); for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
    p.valve_on = 0; p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = PX_DRV_CRUNCH; px_type_defaults(PX_B_DRIVE, PX_DRV_CRUNCH, p.p[PX_B_DRIVE]);
    char t[16]; const char *want[3] = {"25W", "50W", "100W"}; int ok = 1;
    for (int k = 0; k < 3; k++) { memset(t, 0, sizeof t); px_param_text(PX_B_DRIVE, PX_DRV_CRUNCH, 4, k * 50, t); ok &= !strcmp(t, want[k]); }
    CHECK(ok && px_nparams(PX_B_DRIVE, PX_DRV_CRUNCH) == 5 && p.p[PX_B_DRIVE][4] == 50, "five controls, 50 W to start with, the powers named");
    px_engine_init(&e, SR); px_engine_set(&e, &p);
    for (int i = 0; i < N; i++) in[i] = 0.08f * sinf(6.2831853f * fmodf(110.0f * (float)i / SR, 1.0f));
    for (int i = 0; i < N; i += 64) px_engine_process(&e, in + i, a + i, 64);
    float st = 0; for (int i = N / 2; i < N; i++) st = fmaxf(st, fabsf(a[i] - a[i - 1]));
    int fin = 1; float jump = 0;                       /* every knob end to end while it plays */
    for (int i = 0; i < N; i += 64) {
        if (i % 4096 == 0) { const int k = (i / 4096) % 5; p.p[PX_B_DRIVE][k] = p.p[PX_B_DRIVE][k] > 50 ? (uint8_t)(k == 2 ? 20 : 0) : 100; px_engine_knobs(&e, &p); }
        px_engine_process(&e, in + i, b + i, 64);
        for (int j = i ? 0 : 1; j < 64; j++) { fin &= isfinite(b[i + j]) != 0; jump = fmaxf(jump, fabsf(b[i + j] - b[i + j - 1])); }
    }
    CHECK(fin && rms(a) > 0.01f && jump < 1.0f, "in the chain: sounds (%.3f RMS), and stays finite with every knob thrown end to end (largest step %.3f, still %.3f)", rms(a), jump, st);
    printf("%s\n", fails ? "BRIT CRUNCH FAILED" : "BRIT CRUNCH ok");
    return fails != 0;
}
