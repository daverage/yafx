/* SPDX-License-Identifier: GPL-3.0-only */
/* RANKED-UPDATES 02: a band of the block EQ or of the global EQ at 0 dB is left out of the chain. The output must be what it was with every band
 * running (eq_skip = 0): through edits to flat, edits away from flat, and long flat runs; and a flat EQ must be the bypass. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "px_dsp.c"

enum { RATE = 44100, BLOCK = 64 };
static px_engine A, B, R;                      /* A: bands left out; B: every band runs; R: the EQ block off */
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static float noise(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 9) / 8388608.0f - 1.0f; }

static void set_p(px_engine *e, px_preset_t *p, int skip) { eq_skip = skip; px_engine_knobs(e, p); }

static void run_type(int type)
{
    px_preset_t flat, boost, one, off;
    px_preset_base(&flat);
    for (int k = 0; k < PX_NBLK; k++) flat.on[k] = 0;
    flat.on[PX_B_EQ] = 1; flat.type[PX_B_EQ] = (uint8_t)type;
    for (int k = 0; k < PX_NPAR; k++) flat.p[PX_B_EQ][k] = 50;
    boost = flat; for (int k = 0; k < PX_NPAR; k++) boost.p[PX_B_EQ][k] = (k & 1) ? 90 : 12;
    one = flat; one.p[PX_B_EQ][2] = 75;
    off = flat; off.on[PX_B_EQ] = 0;
    memset(&A, 0, sizeof A); memset(&B, 0, sizeof B); memset(&R, 0, sizeof R);
    px_engine_init(&A, RATE); px_engine_init(&B, RATE); px_engine_init(&R, RATE);
    eq_skip = 1; px_engine_set(&A, &flat); eq_skip = 0; px_engine_set(&B, &flat); px_engine_set(&R, &off);
    const px_preset_t *script[] = { &flat, &boost, &flat, &one, &flat, &boost, &one, &flat };
    const int blocks[] = { 100, 300, 700, 300, 100, 400, 200, 800 };    /* the flat runs outlast the hold (16384 samples = 256 blocks) */
    unsigned s = 11u; float worst = 0, worst_null = 0, floor_b = 0; long t = 0;
    for (int st = 0; st < 8; st++) {
        set_p(&A, (px_preset_t *)script[st], 1); set_p(&B, (px_preset_t *)script[st], 0);
        for (int b = 0; b < blocks[st]; b++) {
            float in[BLOCK], a[BLOCK], bb[BLOCK], r[BLOCK];
            for (int k = 0; k < BLOCK; k++, t++) in[k] = 0.15f * noise(&s) + 0.2f * sinf(6.2831853f * 220.0f * (float)t / RATE);
            px_engine_process(&A, in, a, BLOCK); px_engine_process(&B, in, bb, BLOCK); px_engine_process(&R, in, r, BLOCK);
            for (int k = 0; k < BLOCK; k++) {
                worst = fmaxf(worst, fabsf(a[k] - bb[k]));
                if (script[st] == &flat && st == 7 && b > 300) { worst_null = fmaxf(worst_null, fabsf(a[k] - r[k])); floor_b = fmaxf(floor_b, fabsf(bb[k] - r[k])); }
            }
        }
    }
    int idle = 1; for (int i = 0; i < A.eq_n; i++) idle &= A.eq_hold[i] == 0;
    CHECK(worst < 5e-5f, "type %d: bands left out differ from all bands running by %.9f", type, worst);   /* (all bands running is itself only as exact as its own rounding: see floor) */
    CHECK(idle, "type %d: after a long flat run every band is out", type);
    CHECK(worst_null < 2e-6f, "type %d: flat EQ against the block off: %.9f", type, worst_null);
    printf("EQ type %d: largest difference to all-bands-running %.3g, flat against bypass %.3g (all bands running: its own rounding %.3g)\n", type, worst, worst_null, floor_b);
}

static void run_global(void)
{
    px_global_t g[5]; px_global_default(&g[0]);
    for (int i = 0; i < 5; i++) g[i] = g[0];
    g[1].eq[2] = 40; g[2].eq[0] = 10; g[2].eq[4] = 44; g[2].eq[2] = 30; g[3].eq[3] = 20;      /* g[0], g[4]: flat */
    px_preset_t p; px_preset_base(&p); for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
    memset(&A, 0, sizeof A); memset(&B, 0, sizeof B);
    px_engine_init(&A, RATE); px_engine_init(&B, RATE); px_engine_set(&A, &p); px_engine_set(&B, &p);
    const int order[] = { 1, 2, 0, 3, 1, 4, 3, 4 }, blocks[] = { 300, 300, 100, 200, 100, 700, 200, 800 };
    unsigned s = 5u; float worst = 0; long t = 0;
    for (int st = 0; st < 8; st++) {
        eq_skip = 1; px_engine_globals(&A, &g[order[st]]); eq_skip = 0; px_engine_globals(&B, &g[order[st]]);
        for (int b = 0; b < blocks[st]; b++) {
            float in[BLOCK], a[BLOCK], bb[BLOCK];
            for (int k = 0; k < BLOCK; k++, t++) in[k] = 0.15f * noise(&s) + 0.2f * sinf(6.2831853f * 220.0f * (float)t / RATE);
            px_engine_process(&A, in, a, BLOCK); px_engine_process(&B, in, bb, BLOCK);
            for (int k = 0; k < BLOCK; k++) worst = fmaxf(worst, fabsf(a[k] - bb[k]));
        }
    }
    CHECK(worst < 5e-5f, "global EQ: bands left out differ from all bands running by %.9f", worst);
    printf("global EQ: largest difference to all-bands-running %.3g\n", worst);
}

int main(void)
{
    for (int t = 0; t < PX_EQ_COUNT; t++) run_type(t);
    run_global();
    printf("%s\n", bad ? "eq_skip: FAILED" : "eq_skip: ok");
    return bad != 0;
}
