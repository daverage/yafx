/* FUZZ FACE and POLY OCT FUZZ against the guitar's volume (RANKED-UPDATES 37): with the input scaled to 100, 70, 40, 20 and 10 % each pedal must clean up
 * (less harmonic content) and the output must fall. Prints a table: output level, harmonics 2..8 against the fundamental, and the brightness (the share of
 * the energy above 2 kHz). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static px_engine e; static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define N 88200
static float in[N], out[N];
static void make(double f0, double scale)
{
    for (int i = 0; i < N; i++) {
        const double t = i / 44100.0; double s = 0;
        for (int h = 1; h <= 20 && h * f0 < 9000; h++) s += sin(M_PI * h * 0.14) / h * sin(2 * M_PI * f0 * h * t + 0.7 * h * h);
        in[i] = (float)(scale * 0.035 * s);                          /* steady: the guitar's level, a held note */
    }
}
static double gz(const float *x, int n, double hz) { double re = 0, im = 0; for (int i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n); re += w * x[i] * cos(2 * M_PI * hz * i / 44100.0); im += w * x[i] * sin(2 * M_PI * hz * i / 44100.0); } return re * re + im * im; }
static void measure(int type, const uint8_t *q, double scale, double f0, double *lvl, double *thd, double *bright)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = type; memcpy(p.p[PX_B_DRIVE], q, 5);
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
    make(f0, scale);
    for (int at = 0; at < N; at += 64) px_engine_process(&e, in + at, out + at, N - at < 64 ? N - at : 64);
    const float *x = out + 30000; const int n = 32768;
    double tot = 0, hi = 0; for (int i = 0; i < n; i++) tot += x[i] * (double)x[i];
    const double fund = gz(x, n, f0); double h = 0; for (int k = 2; k <= 8; k++) h += gz(x, n, f0 * k);
    /* the share above 2 kHz: a one-pole high-pass */
    double z = 0; for (int i = 0; i < n; i++) { z += 0.22 * (x[i] - z); const double y = x[i] - z; hi += y * y; }
    *lvl = 10 * log10(tot / n + 1e-20); *thd = 10 * log10(h / (fund + 1e-20) + 1e-20); *bright = hi / (tot + 1e-20);
}
int main(void)
{
    static const double S[] = {1.0, 0.7, 0.4, 0.2, 0.1};
    struct { const char *name; int type; uint8_t q[5]; } C[] = {
        {"FUZZ FACE   (FUZZ 65)", PX_DRV_FUZZFACE, {65, 50, 50, 50, 0}},
        {"FUZZ FACE   (FUZZ 100)", PX_DRV_FUZZFACE, {100, 50, 50, 50, 0}},
        {"POLY OCT FUZZ (octaves 0, FUZZ 65)", PX_DRV_OCTFUZZ, {0, 0, 65, 50, 50}},
        {"POLY OCT FUZZ (octaves 0, FUZZ 100)", PX_DRV_OCTFUZZ, {0, 0, 100, 50, 50}},
    };
    for (int c = 0; c < 4; c++) {
        printf("%s\n  input   output dB   harmonics 2..8 vs fundamental dB   share above 2 kHz\n", C[c].name);
        double thd0 = 0, lvl0 = 0, thdprev = 1e9, lvlprev = 1e9;
        for (int s = 0; s < 5; s++) {
            double lvl, thd, br; measure(C[c].type, C[c].q, S[s], 196.0, &lvl, &thd, &br);
            printf("  %4.0f %%   %8.1f   %8.1f   %8.3f\n", S[s] * 100, lvl, thd, br);
            if (s == 0) { thd0 = thd; lvl0 = lvl; }
            CHECK(lvl < lvlprev + 0.2, "%s: the output rises with a lower input at %.0f %%", C[c].name, S[s] * 100);
            lvlprev = lvl; (void)thdprev; thdprev = thd;
            if (s == 4) { CHECK(thd < thd0 + 0.5, "%s: at 10 %% the harmonics (%.1f dB) are above those at 100 %% (%.1f dB)", C[c].name, thd, thd0); CHECK(lvl < lvl0 - 6.0, "%s: at 10 %% the output is only %.1f dB below the output at 100 %%", C[c].name, lvl0 - lvl); }
        }
            }
    /* TONE and hiss (RANKED-UPDATES 36): a quiet noisy input (-52 dBFS rms, a guitar's noise floor), fuzz at 100: the energy above 4 kHz at TONE 0, 50 and 100.
     * TONE 50 is the pedal as it is; below it takes treble off, above it adds a little (+3 dB at most). Rising order is all that is required. */
    for (int c = 0; c < 2; c++) {
        const int ty = c ? PX_DRV_OCTFUZZ : PX_DRV_FUZZFACE; double hf[3];
        for (int k = 0; k < 3; k++) {
            uint8_t q[5] = {100, 50, 50, 50, 0}; if (c) { q[0] = 0; q[1] = 0; q[2] = 100; q[3] = (uint8_t)(k * 50); q[4] = 50; } else q[2] = (uint8_t)(k * 50);
            px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0; p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = ty; memcpy(p.p[PX_B_DRIVE], q, 5);
            px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
            unsigned r = 12345; for (int i = 0; i < N; i++) { r = r * 1664525u + 1013904223u; in[i] = (float)(0.0025 * ((int)r / 2147483648.0)); }
            for (int at = 0; at < N; at += 64) px_engine_process(&e, in + at, out + at, N - at < 64 ? N - at : 64);
            double z = 0, h = 0; for (int i = 30000; i < 30000 + 32768; i++) { z += 0.45 * (out[i] - z); const double y = out[i] - z; h += y * y; }   /* above about 4 kHz */
            hf[k] = 10 * log10(h / 32768 + 1e-20);
        }
        printf("%s hiss above 4 kHz at FUZZ 100 (noise in at about -52 dBFS): TONE 0 %.1f dB, 50 %.1f dB, 100 %.1f dB\n", c ? "POLY OCT FUZZ" : "FUZZ FACE", hf[0], hf[1], hf[2]);
        CHECK(hf[0] < hf[1] && hf[1] < hf[2] + 0.01, "%s: TONE does not take the hiss down toward 0 (%.1f, %.1f, %.1f dB)", c ? "POLY OCT FUZZ" : "FUZZ FACE", hf[0], hf[1], hf[2]);
    }
    if (bad) { printf("%d problems\n", bad); return 1; }
    printf("fuzz volume test ok\n"); return 0;
}
