/* 0.27: AMP JCM900 B (engine/px_jcm900.h) against its offline reference (tools/jcm900_ref.c), without the reference's files:
 *   ref    the same decaying chord, at 176.4 kHz through both: the engine's code without its oversampling filters. argv[1]: the reference's program, argv[2]: a folder
 *   even   24 dB more guitar at GAIN 50 is at most 2 dB louder: the amp clips, it does not fade
 *   still  silence after loud playing is silence, every setting at each end, nothing not finite
 *   glide  a knob from end to end under a tone: no step */
#include <stdio.h>
#include <stdlib.h>
#include "px_dsp.c"
#define N (64 * 1024)
static px_engine e; static float x[N], y[N]; static int bad;
static void ok(int c, const char *t, double v) { printf("%-70s %8.2f %s\n", t, v, c ? "ok" : "FAIL"); bad += !c; }
static void amp(px_preset_t *p, int g, int b, int m, int t, int pr)
{
    memset(p, 0, sizeof *p); px_order_default(p->order); p->patch_volume = 50;
    p->on[PX_B_AMP] = 1; p->type[PX_B_AMP] = PX_AMP_JCM900B;
    const int v[5] = {g, b, m, t, pr}; for (int k = 0; k < 5; k++) p->p[PX_B_AMP][k] = (uint8_t)v[k];
}
static void run(const float *in, float *out, int n) { for (int i = 0; i + 64 <= n; i += 64) px_engine_process(&e, in + i, out + i, 64); }
static double rms(const float *a, int n) { double s = 0; for (int i = 0; i < n; i++) s += a[i] * a[i]; return sqrt(s / n); }
static float peak(const float *a, int n) { float m = 0; for (int i = 0; i < n; i++) { if (!(fabsf(a[i]) <= 100.0f)) return 1e9f; if (fabsf(a[i]) > m) m = fabsf(a[i]); } return m; }
static float bend(const float *a, int n) { float m = 0; for (int i = 2; i < n; i++) { const float d = fabsf(a[i] - 2 * a[i - 1] + a[i - 2]); if (d > m) m = d; } return m; }
/* jb_run's middle, at its own rate */
#undef AMP_OS_U
static float *uu;
#define AMP_OS_U uu
#define os_up(...) (void)xb
#define os_down(...) return
#define jb_run jb_bare
#define jb_at jb_at_bare
#include "jcm900_bare.h"                               /* made by run_tests.sh: px_jcm900_run.h without its "#pragma once" and its curves */
int main(int argc, char **argv)
{
    px_preset_t p, q;
    if (argc > 2) {
        enum { M = 4 * N }; float *a = malloc(M * 4), *r = malloc(M * 4), z[64] = {0}; char in[256], out[256], cmd[900];
        snprintf(in, sizeof in, "%s/jcm900_in.f32", argv[2]); snprintf(out, sizeof out, "%s/jcm900_out.f32", argv[2]);
        for (int k = 0; k < 2; k++) {
            const int g = k ? 80 : 50; const double t0 = 176400.0;
            for (int i = 0; i < M; i++) { const double t = i / t0; a[i] = (float)(0.8 * exp(-1.5 * t) * (sin(6.28318530718 * 110 * t) + .7 * sin(6.28318530718 * 165 * t) + .4 * sin(6.28318530718 * 330 * t))); }
            FILE *f = fopen(in, "wb"); if (!f) return 1; fwrite(a, 4, M, f); fclose(f);
            snprintf(cmd, sizeof cmd, "%s %s %s 176400 %g 60 40 55 50 .1", argv[1], in, out, 3 + 0.97 * g);   /* (jb_pot) */
            if (system(cmd) || !(f = fopen(out, "rb")) || fread(r, 4, M, f) != M) { puts("FAIL no reference"); return 1; }
            fclose(f);
            amp(&p, g, 60, 40, 55, 50); px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
            for (int i = 0; i < M; i += 256) { uu = a + i; jb_bare(&e, z, 64, 1.0f); }
            double d = 0, s = 0; for (int i = N; i < M; i++) { const double v = a[i] - 0.02 - r[i]; d += v * v; s += r[i] * r[i]; }
            ok(10 * log10(d / s) < -24, k ? "GAIN 80: difference from the reference, dB" : "GAIN 50: difference from the reference, dB", 10 * log10(d / s));
        }
        free(a); free(r); remove(in); remove(out);
    }
    double lv[2];
    for (int k = 0; k < 2; k++) {
        const float a = k ? 0.4f : 0.4f / 15.85f;
        for (int i = 0; i < N; i++) x[i] = a * sinf(6.2831853f * fmodf(196.0f * (float)i / 44100.0f, 1.0f));
        amp(&p, 50, 50, 50, 50, 50); px_engine_init(&e, 44100.0f); px_engine_set(&e, &p); run(x, y, N); lv[k] = 20 * log10(rms(y + N / 2, N / 2));
    }
    ok(lv[1] - lv[0] > -1 && lv[1] - lv[0] < 2, "24 dB more guitar at GAIN 50: louder by, dB", lv[1] - lv[0]);
    float worst = 0, loud = 0;
    for (int c = 0; c < 32; c++) {
        for (int i = 0; i < N; i++) x[i] = i < N / 4 ? 0.8f * sinf(6.2831853f * fmodf(82.4f * (float)i / 44100.0f, 1.0f)) : 0.0f;
        amp(&p, c & 1 ? 100 : 0, c & 2 ? 100 : 0, c & 4 ? 100 : 0, c & 8 ? 100 : 0, c & 16 ? 100 : 0); px_engine_init(&e, 44100.0f); px_engine_set(&e, &p); run(x, y, N);
        loud = fmaxf(loud, peak(y, N)); worst = fmaxf(worst, peak(y + 3 * N / 4, N / 4));
    }
    ok(loud < 100, "every setting at its ends: the highest peak", loud);
    ok(worst < 1e-5f, "and 0.7 s after loud playing nothing is left", worst);
    for (int i = 0; i < N; i++) x[i] = 0.1f * sinf(6.2831853f * fmodf(196.0f * (float)i / 44100.0f, 1.0f));
    worst = 0;
    for (int k = 0; k < 10; k++) {
        amp(&p, 50, 50, 50, 50, 50); q = p; p.p[PX_B_AMP][k / 2] = k & 1 ? 100 : 0; q.p[PX_B_AMP][k / 2] = k & 1 ? 0 : 100;
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &p); run(x, y, N / 2); px_engine_knobs(&e, &q); run(x + N / 2, y + N / 2, N / 2);
        worst = fmaxf(worst, bend(y + N / 2 - 64, N / 4) / fmaxf(bend(y + N / 4, N / 4 - 64), bend(y + 3 * N / 4, N / 4)));
    }
    ok(worst < 1.6f, "a knob from end to end: the largest bend over the steady sound's", worst);
    printf("jcm900_test: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
