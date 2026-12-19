/* Host micro-benchmark for the "waste" tickets (docs/RANKED-UPDATES.md 02..06): median microseconds per 64-frame block of the
 * engine in a few settings. Host time with the firmware's math, serial engine, no hardware FFT: it compares two trees, it is not a
 * pedal load (the pedal's figures come from PING / tools/dsp.mjs). Interleaved repetitions, the median is printed.
 *   cc -O2 -fno-builtin -ffp-contract=off -Iengine tests/engine/bench_idle.c firmware/px_math.c -lm -o build/bench_idle && build/bench_idle [name ...]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "px_dsp.c"
#define FS 44100.0f
#define BLOCKS 3000
#define REPS 9
static float in[64 * 64];
static double now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e6 + t.tv_nsec * 1e-3; }
typedef struct { const char *name; void (*set)(px_preset_t *, px_global_t *); } scen;
static void flat(px_preset_t *p) { px_preset_base(p); for (int k = 0; k < PX_NBLK; k++) p->on[k] = 0; }
static void s_bypass(px_preset_t *p, px_global_t *g) { (void)g; flat(p); }
static void eq_on(px_preset_t *p, int type) { p->on[PX_B_EQ] = 1; p->type[PX_B_EQ] = (uint8_t)type; for (int k = 0; k < 5; k++) p->p[PX_B_EQ][k] = 50; }
static void s_eq5_flat(px_preset_t *p, px_global_t *g) { (void)g; flat(p); eq_on(p, PX_EQ_5BAND); }
static void s_eq5_one(px_preset_t *p, px_global_t *g) { (void)g; flat(p); eq_on(p, PX_EQ_5BAND); p->p[PX_B_EQ][2] = 62; }
static void s_geq_flat(px_preset_t *p, px_global_t *g) { (void)g; flat(p); eq_on(p, PX_EQ_GEQ); }
static void s_par_flat(px_preset_t *p, px_global_t *g) { (void)g; flat(p); eq_on(p, PX_EQ_PARAM); }
static void s_geq_global_none(px_preset_t *p, px_global_t *g) { flat(p); px_global_default(g); }
static void s_global_one(px_preset_t *p, px_global_t *g) { flat(p); px_global_default(g); g->eq[2] = 30; }
static void s_global_five(px_preset_t *p, px_global_t *g) { flat(p); px_global_default(g); for (int i = 0; i < 5; i++) g->eq[i] = 30; }
static const scen S[] = { {"bypass", s_bypass}, {"eq5_flat", s_eq5_flat}, {"eq5_one_band", s_eq5_one}, {"geq_flat", s_geq_flat}, {"param_flat", s_par_flat},
  {"global_off", s_geq_global_none}, {"global_one_band", s_global_one}, {"global_five_bands", s_global_five} };
static int cmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static double once(const scen *s)
{
    static px_engine e; px_preset_t p; px_global_t g; float out[64];
    px_global_default(&g); s->set(&p, &g);
    px_engine_init(&e, FS); px_engine_set(&e, &p); px_engine_globals(&e, &g);
    for (int b = 0; b < 600; b++) px_engine_process(&e, in + (b % 64) * 64, out, 64);          /* settle: fades, glides */
    const double t0 = now_us();
    for (int b = 0; b < BLOCKS; b++) px_engine_process(&e, in + (b % 64) * 64, out, 64);
    return (now_us() - t0) / BLOCKS;
}
int main(int argc, char **argv)
{
    unsigned r = 7u; for (int i = 0; i < 64 * 64; i++) { r = r * 1664525u + 1013904223u; in[i] = 0.2f * ((float)(r >> 9) / 8388608.0f - 1.0f) + 0.1f * sinf(0.05f * (float)i); }
    const int n = (int)(sizeof S / sizeof S[0]);
    double t[16][REPS];
    for (int rep = 0; rep < REPS; rep++) for (int i = 0; i < n; i++) t[i][rep] = once(&S[i]);
    for (int i = 0; i < n; i++) {
        int want = argc < 2; for (int a = 1; a < argc; a++) if (!strcmp(argv[a], S[i].name)) want = 1;
        if (!want) continue;
        qsort(t[i], REPS, sizeof(double), cmp);
        printf("%-20s %8.3f us/block (min %.3f max %.3f)\n", S[i].name, t[i][REPS / 2], t[i][0], t[i][REPS - 1]);
    }
    return 0;
}
