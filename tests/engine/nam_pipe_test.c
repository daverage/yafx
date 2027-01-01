/* SPDX-License-Identifier: GPL-3.0-only
 * The NAM network split between the cores by layers (engine/px_rig.h nam_pipe, px_nam.c pxn_lp_*) against one core: every
 * factory model with the split moved at random and the second core's blocks run at random moments, then whole chains with
 * a synth or an octave before the amp and the cab, delay and reverb after it. The output must be the one-core output bit
 * for bit, one audio block (64 frames) later, also when the split is switched off and on again in between (the blocks
 * left are finished first). Built with the sanitizers by tests/run_tests.sh. */
#include <stdio.h>
#include <stdlib.h>
#include "px_dsp.c"
enum { FR = PX_MAX_BLOCK, AB = 400 };
static float sig[FR * AB], ref[FR * AB], got[FR * AB];
static int hrun(void (*fn)(uint32_t), uint32_t arg) { (void)fn; (void)arg; return 0; }
static int hwait(void) { return 0; }
static unsigned r = 12345u;
static unsigned rnd(void) { r = r * 1103515245u + 12345u; return r >> 8; }
static px_engine e;
static void run(const px_preset_t *p, float *out, int split)
{
    px_engine_init(&e, 44100.0f);
    px_engine_set(&e, p);
    e.rt_g[0] = e.rt_g[1] = -1.0f;                     /* the paths' levels there at once: they rise over the first block, which the split plays as silence */
    for (int b = 0; b < AB; b++) {
        pxn_mode_v = split ? 5 : 0;
        px_nam_lp_on = split && px_engine_lp_wants(&e) ? 2 : 0;
        if (split && !px_nam_lp_on) { printf("nam_pipe_test: the split does not run\n"); exit(1); }
        if (split) {
            if (rnd() % 4u == 0) pxn_lp_split((int)(rnd() % PXN_NL));
            for (unsigned k = rnd() % 3u; k; k--) pxn_lp_b(&px_nam_m);
        }
        px_engine_process(&e, sig + FR * b, out + FR * b, FR);
    }
    px_nam_lp_on = 0;
    if (px_nam_lp_fail) { printf("nam_pipe_test: gave up\n"); exit(1); }
}
int main(void)
{
    static const struct { const char *n; int b, t; } PRE[] = {
        {"none", -1, 0}, {"POLY OCTAVE", PX_B_PITCH, PX_PIT_POLYOCT_HQ}, {"POG OCTAVE HQ", PX_B_PITCH, PX_PIT_POG_HQ}, {"MONO SYNTH", PX_B_SYN, PX_SYN_MONO}};
    int bad = 0;
    for (int i = 0; i < FR * AB; i++) sig[i] = 0.3f * sinf((float)i * 0.0157f) * (float)(i % 9000 < 5000) + 0.01f * ((float)(rnd() & 0xFFFFu) / 32768.0f - 1.0f);
    pxn_set_helper(hrun, hwait);
    {   /* NAM as it is picked: a built-in model, never a slot that may be empty */
        uint8_t d[PX_NPAR]; px_type_defaults(PX_B_AMP, PX_AMP_NAM, d);
        if (px_nam_at(px_nam_model(d[0])) < 0) { printf("FAIL: NAM starts on a user slot (MODEL %d)\n", d[0]); return 1; }
    }
    for (int c = 0; c < 4; c++)
        for (int m = 0; m < (c ? 1 : PX_NAM_N); m++) {
            if (px_nam_at(m) < 0) continue;            /* (a slot for a capture) */
            px_preset_t p;
            px_preset_factory(&p, 0);
            for (int b = 0; b < PX_NBLK; b++) p.on[b] = 0;
            p.valve_on = 0; p.rt_split = 0;
            p.on[PX_B_AMP] = 1; p.type[PX_B_AMP] = PX_AMP_NAM;
            for (int k = 0; k < 5; k++) p.p[PX_B_AMP][k] = 50;
            p.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(m);
            if (c) { p.on[PRE[c].b] = 1; p.type[PRE[c].b] = (uint8_t)PRE[c].t; for (int k = 0; k < 5; k++) p.p[PRE[c].b][k] = 50; }
            p.on[PX_B_CAB] = 1; p.type[PX_B_CAB] = 1;
            run(&p, ref, 0);
            run(&p, got, 1);
            /* (settled: the first blocks fade in and the network starts from its silence a block apart) */
            int d = 0; double err = 0, sum = 0; float mx = 0;
            for (int i = FR * 40; i < FR * (AB - 1); i++) { const float x = got[i + FR] - ref[i]; d += x != 0.0f; err += (double)x * x; sum += (double)ref[i] * ref[i]; if (px_abs(x) > mx) mx = px_abs(x); }
            const double db = err > 0 ? 10.0 * log10(err / (sum + 1e-30)) : -999.0;
            printf("%-14s model %2d: %d samples differ, error %.0f dB, max %g, level %.4f\n", PRE[c].n, m, d, db, (double)mx, sqrt(sum / (FR * (AB - 41))));
            if (d || sum < 1e-6) bad++;
        }
    /* parallel paths: the NAM on A or on B, the path beside it as late, and before the split or after the merge */
    for (int c = 0; c < 4; c++) {
        px_preset_t p; px_preset_factory(&p, 0); px_order_default(p.order); p.valve_on = 0;
        for (int b = 0; b < PX_NBLK; b++) { p.on[b] = 0; if (b != PX_B_GATE) for (int k = 0; k < 5; k++) p.p[b][k] = 50; }
        p.on[PX_B_AMP] = p.on[PX_B_CAB] = p.on[PX_B_DRIVE] = 1; p.type[PX_B_AMP] = PX_AMP_NAM; p.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(0);
        p.type[PX_B_DRIVE] = PX_DRV_TS9; p.type[PX_B_CAB] = 1;
        int gi = 0, m = PX_NBLK; while (p.order[gi] != PX_B_GATE) gi++;
        if (c == 3) { m = 0; while (p.order[m] != PX_B_AMP) m++; }
        const unsigned mb = c == 0 ? 0u : c == 2 ? 1u << PX_B_AMP | 1u << PX_B_CAB : 1u << PX_B_DRIVE;
        p.rt_split = (uint8_t)(gi + 1); p.rt_merge = (uint8_t)m; p.rt_ga = p.rt_gb = 80; p.rt_b0 = mb & 127u; p.rt_b1 = (uint8_t)(mb >> 7);
        run(&p, ref, 0); run(&p, got, 1);
        int d = 0; double sum = 0;
        for (int i = FR * 40; i < FR * (AB - 1); i++) { d += got[i + FR] != ref[i]; sum += (double)ref[i] * ref[i]; }
        printf("paths, %s: %d samples differ, level %.4f\n", c == 0 ? "NAM on A, B empty" : c == 1 ? "NAM on A, a drive on B" : c == 2 ? "NAM on B, a drive on A" : "NAM after the merge", d, sqrt(sum / (FR * (AB - 41))));
        if (d || !(sum > 1e-6) || !px_routing_ok(&p, p.order)) bad++;
    }
    printf("nam_pipe_test: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
