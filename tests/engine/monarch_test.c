/* DRIVE MONARCH (engine/px_monarch.h) against the pedal it was ported from: kf_* below is Monarch of Tone's MonarchChannel (github.com/tehguitarist/Monarch-of-Tone,
 * commit b312b7de, Copyright (C) tehguitarist) in C: its filters' own coefficients, its antiderivative antialiasing, its wave digital networks as the same
 * trapezoidal nodal equations, the diode pairs by bisection, double precision, step for step at the rates it uses, through the engine's resampler.
 * Then its use in the engine. SPDX-License-Identifier: AGPL-3.0-only */
#include <stdio.h>
#include <stdlib.h>
#include "../../engine/px_dsp.c"
#define SR 44100.0f
#define kf_PI 3.14159265358979323846
typedef struct { double b0, b1, b2, a1, a2, x1, x2, y1, y2; } kf_iir;
typedef struct { double kp, rp, kn, rn, x, F; } kf_sat;
typedef struct { double T, os, R, mk, vCin, v3, v4, v2, v7, v8, v9, ra, rb, rt; int m; kf_iir warp, bass, bell, trim, low; kf_sat s1, s2, ceil;
                 double ca, cm, cl, ch, mean, env, msq, gx, gy, xl, ml, gl, le; } kf;
static double kf_run(kf_iir *f, double x) { const double y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2; f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y; return y; }
static void kf_shelf(kf_iir *f, double glo, double ghi, double pivot, double rate)
{
    const double rt = sqrt(ghi / glo), K = 2 * rate, wz = K * tan(kf_PI * pivot / rt / rate), wp = K * tan(kf_PI * pivot * rt / rate), a0 = K + wp;
    memset(f, 0, sizeof *f); f->a1 = (wp - K) / a0; f->b0 = ghi * (K + wz) / a0; f->b1 = ghi * (wz - K) / a0;
}
static double kf_f(const kf_sat *s, double v) { const double a = fabs(v), k = v >= 0 ? s->kp : s->kn, r = v >= 0 ? s->rp : s->rn; return a <= k ? v : copysign(k + (r - k) * tanh((a - k) / (r - k)), v); }
static double kf_F(const kf_sat *s, double v)
{
    const double a = fabs(v), k = v >= 0 ? s->kp : s->kn, w = (v >= 0 ? s->rp : s->rn) - k, u = a - k, z = u / w;
    return a <= k ? 0.5 * a * a : 0.5 * k * k + k * u + w * w * (z + log1p(exp(-2 * z)) - 0.6931471805599453);
}
static int kf_plain;                                   /* 1: the curves themselves, without the antiderivative antialiasing */
static double kf_adaa(kf_sat *s, double x)
{
    double y; const double F = kf_F(s, x), dx = x - s->x;
    if (x <= s->kp && x >= -s->kn && s->x <= s->kp && s->x >= -s->kn) y = x; else y = fabs(dx) < 1e-6 ? kf_f(s, 0.5 * (x + s->x)) : (F - s->F) / dx;
    if (kf_plain) y = kf_f(s, x);
    s->x = x; s->F = F; return y;
}
static double kf_diode(double V, double R, double Is, double nVt)          /* (V - v) / R = 2 Is sinh(v / nVt) */
{
    double lo = -3, hi = 3, v = 0; for (int n = 0; n < 42; n++) { v = 0.5 * (lo + hi); if (v + R * 2 * Is * sinh(v / nVt) > V) hi = v; else lo = v; } return v;
}
static void kf_init(kf *r, double fs, int os, double d, double t, double p, int m)
{
    memset(r, 0, sizeof *r); const double ro = fs * os; r->T = 1 / fs; r->os = os; r->m = m; r->R = 100e3 * 1e3 / 101e3 + 100e3 * d;
    r->ra = fmax(1e-3, 25e3 * (1 - t)); r->rb = 25e3 * t; r->rt = 50e3 * p; r->mk = pow(10, fmin(6, fmax(0, 14 * (d - 0.5))) / 20);
    { const double fc = 1 / (2 * kf_PI * r->R * 100e-12), p0 = fmin(16000, 0.42 * fs), ft = fs / kf_PI * tan(kf_PI * p0 / fs), db = fmax(0, 0.4 * 10 * log10((1 + ft / fc * ft / fc) / (1 + p0 / fc * p0 / fc))), gh = pow(10, db / 20);
      kf_shelf(&r->warp, 1, gh, fmin(p0, 0.42 * fs / sqrt(gh)), fs); const double dc = (r->warp.b0 + r->warp.b1) / (1 + r->warp.a1); r->warp.b0 /= dc; r->warp.b1 /= dc; }
    kf_shelf(&r->bass, pow(10, fmax(0, 3 - 6 * fmax(0, 0.5 - d) - 2.5 * fmax(0, d - 0.5)) / 20), 1, 85, ro);
    { const double A = pow(10, -fmin(6, fmax(0, 10.909 * (0.55 - d))) / 40), w = 2 * kf_PI * 185 / ro, al = sin(w) / (2 * 0.5), a0 = 1 + al / A;
      r->bell.b0 = (1 + al * A) / a0; r->bell.b1 = r->bell.a1 = -2 * cos(w) / a0; r->bell.b2 = (1 - al * A) / a0; r->bell.a2 = (1 - al / A) / a0; }
    kf_shelf(&r->trim, 1, pow(10, -1.3 / 20), 4500, ro); kf_shelf(&r->low, pow(10, 2.0 / 20), 1, 520, ro);
    const double as = m == 2 ? 0 : 0.6; r->s1.rp = 3.3 + as; r->s1.rn = 3.3 - as; r->s1.kp = 3.0 + as; r->s1.kn = 3.0 - as; r->s2 = r->s1;
    r->ceil.kp = r->ceil.kn = 0.5; r->ceil.rp = r->ceil.rn = 1.6;
    r->ca = exp(-1 / (0.005 * ro)); r->cm = exp(-1 / (0.050 * ro)); r->cl = exp(-2 * kf_PI * 150 / ro); r->ch = exp(-2 * kf_PI * 400 / ro);
}
static double kf_first(kf *r, double x)               /* Stage1.h, at the base rate */
{
    const double T = r->T, rc = T / (2 * 22e-9), i = (x - r->vCin) / (1e6 + rc), vp = i * 1e6; r->vCin += 2 * rc * i;
    const double r4 = T / (2 * 10e-9), r3 = r4, g3 = 1 / (33e3 + r3), vx = ((vp - r->v4) / r4 + r->v3 * g3) / (1 / r4 + 1 / 27e3 + g3), il = (vp - r->v4 - vx) / r4;
    r->v4 += 2 * r4 * il; r->v3 += 2 * r3 * (vx - r->v3) * g3;
    const double g2 = 2 * 100e-12 / T, vu = (il + g2 * r->v2) / (1 / r->R + g2); r->v2 = 2 * vu - r->v2;                       /* (each v is the capacitor's wave: its voltage plus r times its current) */
    return kf_run(&r->warp, vp + vu);
}
static double kf_clip(kf *r, double g)                /* processPreOs, processClip */
{
    g = kf_run(&r->trim, kf_run(&r->bell, kf_run(&r->bass, r->mk * kf_adaa(&r->s1, g))));
    const double r7 = r->T / r->os / (2 * 100e-9), i = -(g - r->v7) / (10e3 + r7); r->v7 -= 2 * r7 * i;
    double v = i * 220e3;
    if (r->m == 1) { const double vd = kf_diode(v, 220e3 + 6.8e3, 2 * 7.74e-13, 2 * 1.512 * 25.85e-3); v = kf_adaa(&r->ceil, v - (v - vd) / 226.8e3 * 220e3); }
    v = kf_adaa(&r->s2, v); r->mean = r->cm * r->mean + (1 - r->cm) * v; v -= r->mean;
    if (r->m == 2) v = kf_diode(v, 1e3, 2.52e-9, 1.752 * 25.85e-3);
    r->env = r->ca * r->env + (1 - r->ca) * fmax(0, fabs(g) - 0.37);
    r->gy = r->ch * (r->gy + g - r->gx); r->gx = g;
    const double s = tanh(3.5 * r->gy); r->msq = r->cm * r->msq + (1 - r->cm) * s * s;
    double o = v + (r->m == 1 ? -0.267 : r->m == 2 ? -0.0706 : 0) * tanh(4 * r->env) * (s * s - r->msq);
    r->xl = r->cl * r->xl + (1 - r->cl) * v;
    const double q = tanh(4.9 * r->xl / (r->m == 1 ? 1.64 : r->m == 2 ? 0.584 : 3.3)); r->ml = r->cm * r->ml + (1 - r->cm) * q * q;
    r->gl = r->cl * r->gl + (1 - r->cl) * g; r->le = r->cm * r->le + (1 - r->cm) * fmax(0, fabs(r->gl) - 0.225);
    const double w = 7.4 * r->le; o += (r->m == 1 ? -0.0178 : r->m == 2 ? -0.0153 : -0.017) / (1 + w * w) * (q * q - r->ml);
    const double sh = kf_run(&r->low, o); return o + (r->m == 1 ? tanh(12 * r->env) : 0) * (sh - o);
}
static double kf_tone(kf *r, double x)                /* ToneStage.h, at the base rate: two nodes by elimination */
{
    const double r8 = r->T / (2 * 10e-9), ga = 1 / r->ra, gb = 1 / (r->rb + r8), g9 = 1 / (r->rt + r8), g13 = 1 / 6.8e3, a = ga + gb + g13, d = g13 + 1e-5 + g9,
                 p = ga * x + gb * r->v8, q = g9 * r->v9, D = a * d - g13 * g13, vw = (p * d + g13 * q) / D, vt = (a * q + g13 * p) / D;
    r->v8 += 2 * r8 * (vw - r->v8) * gb; r->v9 += 2 * r8 * (vt - r->v9) * g9; return vt;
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
static void port(int drive, int tone, int presence, int mode, int os, int step)
{
    static px_monarch r; static px_hb hb[4]; const uint8_t q[5] = {(uint8_t)drive, (uint8_t)tone, 50, (uint8_t)presence, (uint8_t)mode};
    memset(&r, 0, sizeof r); memset(hb, 0, sizeof hb); mon_set(&r, SR, os, q);
    for (int i = 0; i < N; i++) b[i] = in[i] / PXP_EMF_PER_UNIT;
    for (int i = 0; i < N; i += step) mon_run(&r, hb, b + i, step, os, 1.0f);
}
static void ref(int drive, int tone, int presence, int mode)
{
    static kf r; static px_hb hb[4]; memset(hb, 0, sizeof hb); kf_init(&r, SR, 4, drive * 0.01, tone * 0.01, presence * 0.01, mode / 50);
    for (int i = 0; i < N; i += 64) {
        for (int j = 0; j < 64; j++) a[i + j] = (float)kf_first(&r, in[i + j]);
        os_up(hb, a + i, px_os_u, 64, 4, px_os_m, px_os_d); for (int j = 0; j < 256; j++) px_os_u[j] = (float)kf_clip(&r, px_os_u[j]); os_down(hb, px_os_u, a + i, 64, 4, px_os_m, px_os_d);
        for (int j = 0; j < 64; j++) a[i + j] = (float)kf_tone(&r, a[i + j]);
    }
}
static px_engine e;
int main(void)
{
    static const int S[][4] = {{50, 50, 50, 50}, {50, 50, 50, 0}, {50, 50, 50, 100}, {100, 20, 50, 50}, {0, 80, 50, 100}, {80, 100, 0, 0}, {80, 0, 100, 50}, {100, 50, 100, 100}, {10, 60, 70, 0}};
    static const float HZ[] = {82.0f, 220.0f, 1000.0f}, LV[] = {0.003f, 0.03f, 0.3f};
    float bad[2][3]; int count = 0;
    for (kf_plain = 1; kf_plain >= 0; kf_plain--) {
    float worst = 0, wl = 0, w2 = 0; count = 0;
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
                if (fabsf(d) > fabsf(*w)) { *w = d; if (getenv("V")) printf("  %s x%d drive %d tone %d presence %d mode %d, %g Hz at %g V: harmonic %d %+.2f dB\n", kf_plain ? "plain" : "adaa ", os, S[s][0], S[s][1], S[s][2], S[s][3], HZ[h], LV[l], k, d); }
                count++;
            }
        }
    }
    bad[kf_plain][0] = worst; bad[kf_plain][1] = wl; bad[kf_plain][2] = w2;
    }
    CHECK(fabsf(bad[0][0]) < 1.0f && fabsf(bad[0][1]) < 0.3f, "the original's harmonics to 8 kHz, within 40 dB of the strongest: %+.2f dB at worst, loudness %+.3f dB (%d compared)", bad[0][0], bad[0][1], count);
    CHECK(fabsf(bad[1][0]) < 1.0f && fabsf(bad[1][1]) < 0.3f, "and without its antiderivative antialiasing: %+.2f dB at worst, loudness %+.3f dB", bad[1][0], bad[1][1]);
    CHECK(fabsf(bad[0][2]) < 1.5f && fabsf(bad[1][2]) < 1.5f, "x2, in front of a NAM amp: %+.2f and %+.2f dB at worst", bad[0][2], bad[1][2]);

    for (int i = 0; i < N; i++) in[i] = 0.3f * sinf(6.2831853f * fmodf(196.0f * (float)i / SR, 1.0f));
    static float c[N]; port(80, 40, 50, 50, 4, 64); memcpy(c, b, sizeof c); port(80, 40, 50, 50, 4, 32);
    CHECK(!memcmp(b, c, sizeof b), "blocks of 32 and 64: the same samples");
    float pk = 0; memset(in, 0, sizeof in); for (int m = 0; m <= 100; m += 50) { port(100, 50, 50, m, 4, 64); for (int i = 0; i < N; i++) pk = fmaxf(pk, fabsf(b[i])); }
    CHECK(pk < 1e-3f, "silence in, silence out, from the first sample (%g)", pk);

    /* in the engine */
    px_preset_t p; px_preset_factory(&p, 0); for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
    p.valve_on = 0; p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = PX_DRV_MONARCH; px_type_defaults(PX_B_DRIVE, PX_DRV_MONARCH, p.p[PX_B_DRIVE]);
    char t[16]; const char *want[3] = {"BOOST", "DRIVE", "DISTORT"}; int ok = 1;
    for (int k = 0; k < 3; k++) { memset(t, 0, sizeof t); px_param_text(PX_B_DRIVE, PX_DRV_MONARCH, 4, k * 50, t); ok &= !strcmp(t, want[k]); }
    CHECK(ok && px_nparams(PX_B_DRIVE, PX_DRV_MONARCH) == 5 && p.p[PX_B_DRIVE][4] == 50, "five controls, overdrive to start with, the modes named");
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
    printf("%s\n", fails ? "MONARCH FAILED" : "MONARCH ok");
    return fails != 0;
}
