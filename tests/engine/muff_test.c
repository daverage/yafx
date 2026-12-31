/* DRIVE MUFF (engine/px_muff.h) against the module it was ported from: mf_* below is BYOD's BigMuffDrive and BigMuffTone (github.com/Chowdhury-DSP/BYOD, commit
 * 1cf22b6a, Copyright (C) Jatin Chowdhury, GPL-3.0) in C, its Newton's method in its high quality (8 rounds) and in double precision, everything at the
 * oversampled rate as BYOD runs it, through the engine's own resampler (the original has none of its own: its host oversamples). Then its use in the engine. */
#include <stdio.h>
#include <stdlib.h>
#include "../../engine/px_dsp.c"
#define SR 44100.0f
typedef struct { double b[3], a[3], z1, z2; } mf_iir;  /* b, a in z^-1 */
typedef struct { mf_iir lp, hp[2], tone, dc; double y[2], c[2], G, sus; } mf;
static double mf_run(mf_iir *f, double x) { const double y = f->b[0] * x + f->z1; f->z1 = f->b[1] * x - f->a[1] * y + f->z2; f->z2 = f->b[2] * x - f->a[2] * y; return y; }
static void mf_bil(mf_iir *f, double b2, double b1, double b0, double a2, double a1, double a0, double K)
{
    const double n = a2 * K * K + a1 * K + a0;
    f->b[0] = (b2 * K * K + b1 * K + b0) / n; f->b[1] = 2 * (b0 - b2 * K * K) / n; f->b[2] = (b2 * K * K - b1 * K + b0) / n;
    f->a[0] = 1; f->a[1] = 2 * (a0 - a2 * K * K) / n; f->a[2] = (a2 * K * K - a1 * K + a0) / n; f->z1 = f->z2 = 0;
}
static double mf_k(double hz, double fs) { const double w = 6.283185307179586 * hz; return w / tan(w / (2 * fs)); }
static void mf_init(mf *r, double fs, double sustain, double tone, double mids, int m)
{
    static const double HARM[3] = {0.57, 0.88, 0.88}, SMO[3] = {0.155, 0.455, -0.205}, P[3][4] = {{22e3, 10e-9, 4e-9, 22e3}, {33e3, 10e-9, 4e-9, 33e3}, {20e3, 10e-9, 3.9e-9, 22e3}};
    const double cut = 500 + 21500 * pow(HARM[m], log(700.0 / 21500) / log(0.5)), wl = 6.283185307179586 * cut, wh = 6.283185307179586 * 16;
    memset(r, 0, sizeof *r);
    mf_bil(&r->lp, 0, 0, 1, 0, 1 / wl, 1, mf_k(cut, fs));
    mf_bil(&r->dc, 0, 1 / wh, 0, 0, 1 / wh, 1, mf_k(16, fs));
    for (int k = 0; k < 2; k++) mf_bil(&r->hp[k], 0, 100e-9 * 100e3, 0, 0, 100e-9 * 110e3, 1, 2 * fs);
    const double *c = P[m], R8 = c[0], C8 = c[1], C9 = c[2], R51 = 0.35 * c[3], R52 = 2 * (c[3] - R51), RT = 100e3, R5 = R51 + mids * R52, Za = tone * RT, Zb = (1 - tone) * RT, phi = C8 * C9 * R5 * R8;
    const double b1 = C9 * R5 * (R8 + RT), fL = 1 / (6.283185307179586 * R8 * C8), fH = 1 / (6.283185307179586 * R5 * C9);
    mf_bil(&r->tone, phi * Za, b1, R5 + Zb, phi * (Za + Zb), C8 * R8 * (R5 + RT) + b1, R5 + R8 + RT, mf_k(sqrt(fL * fH), fs));
    r->G = 2 * (470e-12 + SMO[m] * 200e-12) * fs;
    r->sus = 0.4 + 9.6 * pow(sustain, log(0.6 / 1.6) / log(0.5));   /* (the module: 1.6 for 9.6; the port adds the gain of the pedal's first stage) */
}
static double mf_stage(mf *r, int k, double x)
{
    const double Vt = 25.85e-3, Is2 = 2 * 2.52e-9, A = -10000.0 / 150.0, R20 = 100e3, G17 = 1 / 470e3, bias = 0.7;
    x = mf_run(&r->hp[k], x);
    double y = r->y[k];
    for (int i = 0; i < 40; i++) {                     /* (its 8 rounds and on until it stands still: how the original means it) */
        const double v = y - bias, F = A * (x + R20 * (Is2 * sinh(v / Vt) + v * G17 + v * r->G - r->c[k])) - y, dF = A * R20 * (Is2 / Vt * cosh(v / Vt) + G17 + r->G) - 1, d = F / dF;
        y -= d; if (fabs(d) < 1e-9) break;
    }
    r->c[k] = 2 * (y - bias) * r->G - r->c[k]; r->y[k] = y;
    return y;
}
static double mf_tick(mf *r, double x) { x = mf_run(&r->lp, x) * r->sus; for (int k = 0; k < 2; k++) x = mf_stage(r, k, x); return mf_run(&r->tone, mf_run(&r->dc, x)); }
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
static void port(int sustain, int tone, int mids, int model, int os, int step)
{
    static px_muff r; static px_hb hb[4]; const uint8_t q[5] = {(uint8_t)sustain, (uint8_t)tone, 50, (uint8_t)mids, (uint8_t)model};
    memset(&r, 0, sizeof r); memset(hb, 0, sizeof hb); muff_set(&r, SR, os, q);
    for (int i = 0; i < N; i++) b[i] = in[i] / PXP_EMF_PER_UNIT;
    for (int i = 0; i < N; i += step) muff_run(&r, hb, b + i, step, os, 1.0f);
}
static void ref(int sustain, int tone, int mids, int model)
{
    static mf r; static px_hb hb[4]; memset(hb, 0, sizeof hb); mf_init(&r, SR * 4.0, sustain * 0.01, tone * 0.01, mids * 0.01, model / 50);
    for (int i = 0; i < N; i += 64) { os_up(hb, in + i, px_os_u, 64, 4, px_os_m, px_os_d); for (int j = 0; j < 256; j++) px_os_u[j] = (float)mf_tick(&r, px_os_u[j]); os_down(hb, px_os_u, a + i, 64, 4, px_os_m, px_os_d); }
}
static px_engine e;
int main(void)
{
    static const int S[][4] = {{50, 50, 50, 0}, {50, 50, 50, 50}, {50, 50, 50, 100}, {100, 20, 50, 50}, {0, 80, 50, 100}, {80, 100, 0, 0}, {80, 0, 100, 50}, {100, 50, 100, 100}};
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
                if (fabsf(d) > fabsf(*w)) { *w = d; if (getenv("V")) printf("  x%d sustain %d tone %d mids %d model %d, %g Hz at %g V: harmonic %d %+.2f dB\n", os, S[s][0], S[s][1], S[s][2], S[s][3], HZ[h], LV[l], k, d); }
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
    p.valve_on = 0; p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = PX_DRV_MUFF; px_type_defaults(PX_B_DRIVE, PX_DRV_MUFF, p.p[PX_B_DRIVE]);
    char t[16]; const char *want[3] = {"TRIANGL", "RAMS HD", "RUSSIAN"}; int ok = 1;
    for (int k = 0; k < 3; k++) { memset(t, 0, sizeof t); px_param_text(PX_B_DRIVE, PX_DRV_MUFF, 4, k * 50, t); ok &= !strcmp(t, want[k]); }
    CHECK(ok && px_nparams(PX_B_DRIVE, PX_DRV_MUFF) == 5 && p.p[PX_B_DRIVE][4] == 50, "five controls, Ram's Head to start with, the models named");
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
    printf("%s\n", fails ? "MUFF FAILED" : "MUFF ok");
    return fails != 0;
}
