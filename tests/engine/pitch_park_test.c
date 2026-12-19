/* SPDX-License-Identifier: GPL-3.0-only */
/* v0.18: a pitch voice whose wet level is zero does not search (td_park). Checks that raising the wet level afterwards gives the sound at once (no onset delay)
 * and the level a never-parked engine has, that zero stays the dry, and prints the time saved. */
#include <math.h>
#include <stdio.h>
#include <time.h>
#include "px_dsp.h"

enum { RATE = 44100, BLOCK = 64 };
static float sig(int n) { const float t = (float)n / RATE; return 0.2f * sinf(6.2831853f * 196.0f * t) + 0.08f * sinf(6.2831853f * 392.0f * t + 1.0f) * (0.6f + 0.4f * sinf(6.2831853f * 3.0f * t)); }
static void setup(px_engine *e, px_preset_t *p, int type, int mixp, int mix)
{
    const int shift = type == PX_PIT_PROPITCH;
    px_order_default(p->order); p->patch_volume = 50; p->type[PX_B_PITCH] = type;
    px_type_defaults(PX_B_PITCH, type, p->p[PX_B_PITCH]);
    p->on[PX_B_PITCH] = 1; p->p[PX_B_PITCH][mixp] = mix; if (shift) p->p[PX_B_PITCH][0] = 79;   /* +7 semitones: the default is unison */
    px_engine_init(e, RATE); px_engine_set(e, p);
}
static float rms(const float *x, int n) { double s = 0; for (int i = 0; i < n; i++) s += x[i] * x[i]; return (float)sqrt(s / n); }
static int check(const char *name, int type, int mixp, int wet)
{
    static px_engine a, b, dry; px_preset_t pa = {0}, pb = {0}, pd = {0};
    setup(&a, &pa, type, mixp, 0); setup(&b, &pb, type, mixp, wet);
    pd.on[PX_B_PITCH] = 0; setup(&dry, &pd, type, mixp, 0); pd.on[PX_B_PITCH] = 0; px_engine_set(&dry, &pd);
    float in[BLOCK], oa[BLOCK], ob[BLOCK], od[BLOCK], dmax = 0, early = 0; int n = 0;
    float la[RATE / 4 / BLOCK * BLOCK], lb[RATE / 4 / BLOCK * BLOCK]; int nl = 0;
    const int park_blocks = RATE / BLOCK, run_blocks = RATE / BLOCK;      /* 1 s at zero, 1 s with the wet level up */
    for (int blk = 0; blk < park_blocks + run_blocks; blk++) {
        if (blk == park_blocks) { pa.p[PX_B_PITCH][mixp] = wet; px_engine_knobs(&a, &pa); }
        for (int k = 0; k < BLOCK; k++) in[k] = sig(n++);
        px_engine_process(&a, in, oa, BLOCK); px_engine_process(&b, in, ob, BLOCK); px_engine_process(&dry, in, od, BLOCK);
        if (blk < park_blocks && blk > 4) for (int k = 0; k < BLOCK; k++) { float d = fabsf(oa[k] - od[k]); if (d > dmax) dmax = d; }
        if (blk >= park_blocks && blk < park_blocks + 16) for (int k = 0; k < BLOCK; k++) { float d = fabsf(oa[k] - od[k]); if (d > early) early = d; }
        if (blk >= park_blocks + run_blocks - (int)(sizeof la / sizeof *la / BLOCK)) for (int k = 0; k < BLOCK && nl < (int)(sizeof la / sizeof *la); k++, nl++) { la[nl] = oa[k]; lb[nl] = ob[k]; }
    }
    const float ra = rms(la, nl), rb = rms(lb, nl);
    const int ok = dmax < 1e-6f && early > 0.01f && fabsf(ra / rb - 1.0f) < 0.15f;
    printf("%s: zero-wet vs bypass %.2e, change in the first 16 blocks (23 ms) %.3f, steady level vs unparked %.3f %s\n", name, dmax, early, ra / rb, ok ? "ok" : "FAIL");
    return !ok;
}
static double bench(int type, int mixp, int mix)
{
    static px_engine e; px_preset_t p = {0}; setup(&e, &p, type, mixp, mix);
    float in[BLOCK], out[BLOCK]; int n = 0; clock_t t0 = clock();
    for (int blk = 0; blk < 40000; blk++) { for (int k = 0; k < BLOCK; k++) in[k] = sig(n++); px_engine_process(&e, in, out, BLOCK); }
    return (double)(clock() - t0) / CLOCKS_PER_SEC;
}
int main(void)
{
    int f = 0;
    f += check("DETUNE", PX_PIT_DETUNE, 1, 50);
    f += check("HARMONIZER", PX_PIT_HARMONY2, 1, 60);
    f += check("PITCH SHIFT", PX_PIT_PROPITCH, 2, 70);
    printf("time for 40000 blocks: Detune mix 0 %.3f s, mix 50 %.3f s; Pitch Shift mix 0 %.3f s, mix 70 %.3f s\n", bench(PX_PIT_DETUNE, 1, 0), bench(PX_PIT_DETUNE, 1, 50), bench(PX_PIT_PROPITCH, 2, 0), bench(PX_PIT_PROPITCH, 2, 70));
    return f != 0;
}
