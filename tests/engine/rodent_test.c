/* DRIVE RODENT (engine/px_rodent.h) against the plugin it was ported from: rf_* below is Rodent's own processing (github.com/accraze/rodent, src/lib.rs 0.2.0,
 * Copyright (C) accraze, GPL-3.0-or-later) line for line in C: its Butterworth resampling, tanhf, volts in and out. Then its use in the engine.
 *   rodent_test              the checks
 *   rodent_test ref IN OUT DIST FILTER DIODE   a raw float file (44.1 kHz, volts) through the reference, to compare with the original itself */
#include <stdio.h>
#include <stdlib.h>
#include "../../engine/px_dsp.c"
#define SR 44100.0f
typedef struct { float b0, b1, b2, a1, a2, z1, z2; } rf_bq;
typedef struct { rf_bq up[4], down[4]; float hi, lo, bw, out, tone, rd, ghi, glo, gop, step, gt, v; } rf;
static float rf_pre(float fc, float fs) { return tanf(PI_F * fminf(fc, fs * 0.45f) / fs); }
static float rf_lp(float *s, float x, float g) { const float v = (x - *s) * g / (1.0f + g), y = v + *s; *s = y + v; return y; }
static float rf_run4(rf_bq *b, float x)
{
    for (int i = 0; i < 4; i++) { rf_bq *q = b + i; const float y = q->b0 * x + q->z1; q->z1 = q->b1 * x - q->a1 * y + q->z2; q->z2 = q->b2 * x - q->a2 * y; x = y; }
    return x;
}
static void rf_init(rf *r, float dist, float filter, int diode)
{
    static const float Q[4] = {0.5098f, 0.6013f, 0.9000f, 2.5629f}, VF[3] = {0.6f, 1.7f, 0.3f};
    const float fs = SR * 4.0f, fc = fminf(SR * 0.45f, 20e3f);
    memset(r, 0, sizeof *r);
    for (int i = 0; i < 4; i++) {
        const float w = 2.0f * PI_F * fc / fs, c = cosf(w), al = sinf(w) / (2.0f * Q[i]), a0 = 1.0f + al;
        r->up[i] = r->down[i] = (rf_bq){(1.0f - c) / 2.0f / a0, (1.0f - c) / a0, (1.0f - c) / 2.0f / a0, -2.0f * c / a0, (1.0f - al) / a0, 0.0f, 0.0f};
    }
    r->rd = 100e3f * (powf(10.0f, 2.0f * dist) - 1.0f) / 99.0f;
    const float rg = 1.0f / (1.0f / 47.0f + 1.0f / 560.0f), ng = 1.0f + r->rd / rg;
    r->ghi = rf_pre(1.0f / (2.0f * PI_F * 47.0f * 2.2e-6f), fs); r->glo = rf_pre(1.0f / (2.0f * PI_F * 560.0f * 4.7e-6f), fs);
    r->gop = rf_pre(fminf(1.0f / (2.0f * PI_F * fmaxf(r->rd, 1.0f) * 100e-12f), 1e6f / ng), fs);
    r->step = 0.3e6f / fs; r->gt = rf_pre(1.0f / (2.0f * PI_F * (1.5e3f + 100e3f * filter) * 3.3e-9f), SR); r->v = VF[diode];
}
static float rf_tick(rf *r, float x)
{
    float out = 0.0f;
    for (int i = 0; i < 4; i++) {
        const float u = rf_run4(r->up, i ? 0.0f : x * 4.0f);
        const float ig = (u - rf_lp(&r->hi, u, r->ghi)) / 47.0f + (u - rf_lp(&r->lo, u, r->glo)) / 560.0f;
        const float gained = u + rf_lp(&r->bw, r->rd * ig, r->gop), target = 4.5f * tanhf(gained / 4.5f);
        r->out += fminf(fmaxf(target - r->out, -r->step), r->step);
        out = rf_run4(r->down, r->v * tanhf(r->out / r->v));
    }
    return rf_lp(&r->tone, out, r->gt);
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
static void port(int dist, int filter, int diodes, int os, int step)
{
    static px_rodent r; static px_hb hb[4]; const uint8_t q[5] = {(uint8_t)dist, (uint8_t)filter, 50, (uint8_t)diodes, 0};
    memset(&r, 0, sizeof r); memset(hb, 0, sizeof hb); rod_set(&r, SR, os, q);
    for (int i = 0; i < N; i++) b[i] = in[i] / PXP_EMF_PER_UNIT;
    for (int i = 0; i < N; i += step) rod_run(&r, hb, b + i, step, os, 1.0f / ROD_OUT);   /* volts out */
}
static px_engine e;
int main(int argc, char **argv)
{
    static rf r;
    if (argc == 7 && !strcmp(argv[1], "ref")) {
        FILE *f = fopen(argv[2], "rb"), *g = fopen(argv[3], "wb"); float x;
        if (!f || !g) return 2;
        rf_init(&r, (float)atof(argv[4]), (float)atof(argv[5]), atoi(argv[6]));
        while (fread(&x, 4, 1, f) == 1) { x = rf_tick(&r, x); fwrite(&x, 4, 1, g); }
        fclose(f); fclose(g); return 0;
    }
    static const int S[][3] = {{0, 0, 0}, {50, 30, 0}, {15, 10, 0}, {75, 25, 50}, {100, 15, 100}, {100, 70, 0}, {90, 0, 0}, {50, 100, 50}};   /* (the author's presets among them) */
    static const float HZ[] = {82.0f, 220.0f, 1000.0f}, LV[] = {0.01f, 0.1f, 0.3f};
    float worst = 0, wl = 0, w2 = 0; int count = 0;
    for (unsigned s = 0; s < sizeof S / sizeof *S; s++) for (int h = 0; h < 3; h++) for (int l = 0; l < 3; l++) {
        for (int i = 0; i < N; i++) in[i] = LV[l] * (sinf(6.2831853f * fmodf(HZ[h] * (float)i / SR, 1.0f)) + 0.3f * sinf(6.2831853f * fmodf(2.0f * HZ[h] * (float)i / SR, 1.0f)));
        rf_init(&r, S[s][0] * 0.01f, S[s][1] * 0.01f, S[s][2] / 50);
        for (int i = 0; i < N; i++) a[i] = rf_tick(&r, in[i]);
        for (int os = 4; os >= 2; os -= 2) {
            port(S[s][0], S[s][1], S[s][2], os, 64);
            const float ld = 20.0f * log10f(rms(b) / rms(a));
            if (os == 4 && fabsf(ld) > fabsf(wl)) wl = ld;
            float m = 0; for (int k = 1; k <= 20 && HZ[h] * k < 8000.0f; k++) { const float t = mag(a, HZ[h] * k); if (t > m) m = t; }
            for (int k = 1; k <= 20 && HZ[h] * k < 8000.0f; k++) {
                const float x = mag(a, HZ[h] * k), y = mag(b, HZ[h] * k);
                if (x < m * 0.01f) continue;           /* 40 dB under the strongest */
                const float d = 20.0f * log10f(y / x); float *w = os == 4 ? &worst : &w2;
                if (fabsf(d) > fabsf(*w)) { *w = d; if (getenv("V")) printf("  x%d dist %d filter %d diodes %d, %g Hz at %g V: harmonic %d %+.2f dB\n", os, S[s][0], S[s][1], S[s][2], HZ[h], LV[l], k, d); }
                count++;
            }
        }
    }
    /* (what is left is px_tanh, the engine's rational curve: with tanhf in the port the same check reads a few hundredths) */
    CHECK(fabsf(worst) < 1.0f && fabsf(wl) < 0.3f, "the original's harmonics to 8 kHz, within 40 dB of the strongest: %+.2f dB at worst, loudness %+.3f dB (%d compared)", worst, wl, count);
    CHECK(fabsf(w2) < 1.5f, "x2, in front of a NAM amp: %+.2f dB at worst", w2);

    for (int i = 0; i < N; i++) in[i] = 0.3f * sinf(6.2831853f * fmodf(196.0f * (float)i / SR, 1.0f));
    static float c[N]; port(80, 40, 0, 4, 64); memcpy(c, b, sizeof c); port(80, 40, 0, 4, 32);
    CHECK(!memcmp(b, c, sizeof b), "blocks of 32 and 64: the same samples");
    memset(in, 0, sizeof in); port(100, 0, 0, 4, 64);
    CHECK(rms(b) < 1e-6f, "silence in, silence out (%g)", rms(b));

    /* in the engine */
    px_preset_t p; px_preset_factory(&p, 0); for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
    p.valve_on = 0; p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = PX_DRV_RODENT; px_type_defaults(PX_B_DRIVE, PX_DRV_RODENT, p.p[PX_B_DRIVE]);
    char t[16]; const char *want[3] = {"SILICON", "LED", "GERMAN"}; int ok = 1;
    for (int k = 0; k < 3; k++) { memset(t, 0, sizeof t); p.p[PX_B_DRIVE][3] = (uint8_t)(k * 50); px_param_text(PX_B_DRIVE, PX_DRV_RODENT, 3, k * 50, t); ok &= !strcmp(t, want[k]); }
    p.p[PX_B_DRIVE][3] = 0;
    CHECK(ok && px_nparams(PX_B_DRIVE, PX_DRV_RODENT) == 4 && p.p[PX_B_DRIVE][0] == 50 && p.p[PX_B_DRIVE][1] == 30, "four controls, the author's Classic to start with, the diodes named");
    px_engine_init(&e, SR); px_engine_set(&e, &p);
    for (int i = 0; i < N; i++) in[i] = 0.08f * sinf(6.2831853f * fmodf(110.0f * (float)i / SR, 1.0f));
    for (int i = 0; i < N; i += 64) px_engine_process(&e, in + i, a + i, 64);
    float st = 0; for (int i = N / 2; i < N; i++) st = fmaxf(st, fabsf(a[i] - a[i - 1]));
    int fin = 1; float jump = 0;                       /* every knob end to end while it plays */
    for (int i = 0; i < N; i += 64) {
        if (i % 4096 == 0) { const int k = (i / 4096) % 4; p.p[PX_B_DRIVE][k] = p.p[PX_B_DRIVE][k] > 50 ? (uint8_t)(k == 2 ? 20 : 0) : 100; px_engine_knobs(&e, &p); }
        px_engine_process(&e, in + i, b + i, 64);
        for (int j = i ? 0 : 1; j < 64; j++) { fin &= isfinite(b[i + j]) != 0; jump = fmaxf(jump, fabsf(b[i + j] - b[i + j - 1])); }
    }
    CHECK(fin && rms(a) > 0.01f && jump < 1.0f, "in the chain: sounds (%.3f RMS), and stays finite with every knob thrown end to end (largest step %.3f, still %.3f)", rms(a), jump, st);
    printf("%s\n", fails ? "RODENT FAILED" : "RODENT ok");
    return fails != 0;
}
