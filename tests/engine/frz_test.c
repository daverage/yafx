/* SPDX-License-Identifier: GPL-3.0-only
 * A frozen amp (AMP type FROZEN, engine/px_rig.h rc_frz) against the fitter's own rendering of the same numbers (tests/fit/freezelib.c fz_amp): the same
 * sound; GAIN as the guitar's volume; networks and frozen amps in turn; numbers out of range; the chain's end on the second core. */
#define PX_NAM_SLOTS 1
#include <stdio.h>
#include "../fit/freezelib.c"
enum { N = 64 * 700 };
static const float FIT[2][PX_FRZ_NW] = {      /* NAM 6505 in 3 stages, RANGE MASTER + Valve + NAM SUPER 59 in 4 (tools/freeze) */
    {3, 59.0947896f, 59.0947896f, 0.771839963f, 1.05149007f, -0.0224637842f, 0.529636339f, 0.5976f, 0.481700003f, 4339.26655f, 3030.21981f, 6392.33747f, 10220.0f, 63.4958272f, 258.975275f, 115.316328f, 140.199997f, 53.1679614f, 610.807598f, 16.5344729f, 168.989817f, -5.89727405f, 1117.16007f, 0.335670641f, -6.24332054f, 848.846498f, 1.80350363f, 5136.06129f, 8.78800186f, 117.640185f, 9.71844829f, 3837.40442f, 2.88908559f, 85.2702638f, 3.70302503f, -8.89445722f},
    {4, 2.02507346f, 1.60883538f, 11.0340373f, 1.34622412f, -0.0524524162f, 0.00459389986f, 0.375072261f, -0.434789759f, 3726.81112f, 17898.6341f, 3981.03728f, 20872.5186f, 14.5240822f, 53.6364729f, 480.230169f, 9.90994555f, 142.456264f, 817.170451f, 12.9050919f, 312.073996f, 0.334945797f, 900.728431f, 1.41846035f, -2.95579953f, 1910.54055f, -0.548990109f, 1953.21521f, 1.06566753f, 41.4363386f, -0.614648377f, 8938.9862f, 3.26339227f, 0.4f, 0.682417632f, -7.36947701f},
};
static const float WIDE[PX_FRZ_NW] =       /* EP BOOST + KLON + EQ + NAM SHIRLEY in 4 stages: a voice peak far below 300 Hz */
    {4, 3.11278603f, 10.521789f, 19.8692715f, 6.67698688f, 0.102595352f, 0.439760274f, -0.5976f, 0.00347371899f, 7464.33445f, 20137.5171f, 20872.5186f, 7857.42965f, 361.690931f, 8.35730807f, 5.05101019f, 426.195159f, 10.0822231f, 729.276071f, 6.27906997f, 227.372179f, -6.35190613f, 564.910486f, 0.418674303f, -7.09199225f, 8954.14701f, -10.3765167f, 9319.22026f, -2.91277489f, 214.277623f, -1.99761628f, 112.661473f, 17.5817133f, 0.4f, 1.27355437f, -20.0284436f};
static float slot[4][PX_FRZ_NW];                       /* ids 0, 1: the fits; 2: rubbish; 3: none */
int px_ir_user(int s, char *n, float *h) { (void)s; (void)n; (void)h; return 0; }
int px_nam_user(int s, char *name, float *lv, int *timing, float *w) { (void)s; (void)name; (void)lv; (void)timing; (void)w; return 0; }
static int reads;
int px_frz_user(int id, float *w)
{
    reads++;
    if (id < 0 || id > 2) return 0;
    memcpy(w, slot[id], sizeof slot[id]);
    return 1;
}
static float in[N], soft[N], a[N], b[N], c[N];
static int bad;
static void ok(int good, const char *what) { printf("%-86s %s\n", what, good ? "ok" : "FAIL"); bad += !good; }
#define F(id) (PX_NAM_N + (id))                        /* a frozen amp among the models below: its id */
static void nam(px_preset_t *p, int model, int gain)
{
    const int id = model - PX_NAM_N;
    fz_blank(p); p->on[PX_B_AMP] = 1; p->type[PX_B_AMP] = id >= 0 ? PX_AMP_FROZEN : PX_AMP_NAM;
    for (int k = 0; k < PX_NPAR; k++) p->p[PX_B_AMP][k] = 50;
    if (id >= 0) { p->p[PX_B_AMP][0] = (uint8_t)gain; p->p[PX_B_AMP][PX_FRZ_K] = (uint8_t)id; }
    else { p->p[PX_B_AMP][0] = (uint8_t)px_nam_knob(model); p->p[PX_B_AMP][1] = (uint8_t)gain; }
}
static void play(int model, int gain, const float *x, float *y)
{
    px_preset_t p; nam(&p, model, gain);
    px_engine_init(&fz, 44100.0f); px_engine_set(&fz, &p); fz_play(x, y, N);
}
static double err_db(const float *x, const float *y) { double e = 0, s = 1e-30; for (int i = 0; i < N; i++) { const double d = (double)x[i] - y[i]; e += d * d; s += (double)y[i] * y[i]; } return 10.0 * log10(e / s + 1e-30); }
static double level(const float *x) { double s = 0; for (int i = 0; i < N; i++) s += (double)x[i] * x[i]; return sqrt(s / N); }
int main(void)
{
    const float half = powf(10.0f, -0.3f);             /* GAIN 25: -6 dB */
    char msg[120];
    for (int s = 0; s < 2; s++) fz_slot(FIT[s] + 1, (int)FIT[s][0], slot[s]);
    for (int i = 0; i < PX_FRZ_NW; i++) slot[2][i] = i % 4 == 0 ? NAN : i % 4 == 1 ? 1e30f : i % 4 == 2 ? -1e30f : INFINITY;
    for (int i = 0; i < N; i++) { const float t = (float)(i % 11025) / 11025.0f; in[i] = 0.2f * (1.0f - t) * (1.0f - t) * (sinf((float)i * 0.0157f) + 0.6f * sinf((float)i * 0.0471f)); soft[i] = in[i] * half; }
    for (int s = 0; s < 2; s++) {
        const int n = (int)FIT[s][0];
        fz_amp(FIT[s] + 1, n, in, a, N); play(F(s), 50, in, b);
        const double f = err_db(b, a); snprintf(msg, sizeof msg, "%d stages: FROZEN plays the fit (difference %.0f dB, level %.3f)", n, f, level(b)); ok(f < -100.0 && level(b) > 1e-3, msg);
        play(F(s), 25, in, b); play(F(s), 50, soft, c);
        const double d = err_db(b, c); snprintf(msg, sizeof msg, "%d stages: GAIN 25 is the guitar 6 dB down (difference %.0f dB)", n, d); ok(d < -60.0, msg);
    }
    {
        fz_slot(WIDE + 1, 4, slot[0]); fz_amp(WIDE + 1, 4, in, a, N); play(F(0), 50, in, b); fz_slot(FIT[0] + 1, (int)FIT[0][0], slot[0]);
        const double f = err_db(b, a); snprintf(msg, sizeof msg, "a fit that uses the wider limits plays as fitted (difference %.0f dB)", f); ok(f < -100.0 && level(b) > 1e-3, msg);
    }
    {   /* one engine, the slots in turn */
        px_preset_t p; int same = 1;
        static const int SEQ[] = {0, F(0), 4, F(1), F(0), 0};   /* (0 TWIN, 4 JCM900: built in) */
        px_engine_init(&fz, 44100.0f);
        for (unsigned k = 0; k < sizeof SEQ / sizeof SEQ[0]; k++) {
            nam(&p, SEQ[k], 50); px_engine_set(&fz, &p); fz_play(in, a, N);
            const int is = px_frz_n ? 1 : 0, want = SEQ[k] > PX_NAM_N - 1;
            if (is != want || is == px_nam_m.ready || fz.amp_n != (want ? (int)FIT[SEQ[k] - PX_NAM_N][0] : 0)) same = 0;
            memcpy(c, a, sizeof c);
            const px_engine keep = fz; play(SEQ[k], 50, in, b); fz = keep;   /* (the shared weights are loaded again: the same) */
            for (int i = 0; i < N / 2; i++) c[i] = b[i];           /* (what the sound before left in the filters dies away, as with the other amps) */
            if (err_db(c, b) > -60.0) { same = 0; printf("  step %u: %.0f dB\n", k, err_db(c, b)); }
        }
        ok(same, "networks and frozen amps in turn: each as when it is alone");
    }
    play(F(2), 100, in, a);
    { int fin = 1; for (int i = 0; i < N; i++) fin &= a[i] == a[i] && px_abs(a[i]) < 4.0f; ok(fin, "numbers out of range: the sound stays finite"); }
    play(F(3), 50, in, a);
    ok(px_frz_n == 0 && fz.amp_n == 0 && level(a) > 1e-3, "an id without numbers passes the guitar through");
    play(F(PX_FRZ_NONE), 50, in, a);
    ok(px_frz_n == 0 && fz.amp_n == 0 && level(a) > 1e-3, "and so does a patch with none");
    {   /* which changes load numbers */
        px_preset_t p, q; nam(&p, F(0), 50); px_engine_init(&fz, 44100.0f); px_engine_set(&fz, &p);
        const int was = reads;
        q = p; q.p[PX_B_AMP][0] = 60; int good = px_engine_change(&fz, &q) == PX_CH_KNOBS;
        px_engine_knobs(&fz, &q); good &= reads == was && fz.amp_n == (int)FIT[0][0];
        q.p[PX_B_AMP][PX_FRZ_K] = 1; good &= px_engine_change(&fz, &q) == PX_CH_FULL;
        px_engine_set(&fz, &q); good &= reads == was + 1 && fz.amp_n == (int)FIT[1][0];
        ok(good, "a knob keeps the numbers, another id is a full change and loads its own");
        uint8_t d[PX_NPAR]; px_type_defaults(PX_B_AMP, PX_AMP_FROZEN, d);
        ok(d[PX_FRZ_K] == PX_FRZ_NONE && px_nparams(PX_B_AMP, PX_AMP_FROZEN) == PX_FRZ_K && px_nlive(PX_B_AMP) == PX_AMP_COUNT - 1, "FROZEN shows four settings and is not among the types to choose");
    }
    {   /* a heavy chain: its end on the second core, one block late */
        px_preset_t p; int late = 1, wants = 0;
        for (int split = 0; split < 2; split++) {
            nam(&p, F(1), 50);
            p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = PX_DRV_TS9; p.on[PX_B_CAB] = p.on[PX_B_REVERB] = p.on[PX_B_DELAY] = 1;
            for (int k = 0; k < PX_NPAR; k++) p.p[PX_B_DRIVE][k] = p.p[PX_B_CAB][k] = p.p[PX_B_REVERB][k] = p.p[PX_B_DELAY][k] = 50;
            px_engine_init(&fz, 44100.0f); px_engine_set(&fz, &p);
            for (int i = 0; i < N; i += 64) {
                const int w = px_engine_tail_wants(&fz); wants += w;
                px_tail_on = split && w ? 2 : 0;
                px_engine_process(&fz, in + i, (split ? b : a) + i, 64);
            }
            px_tail_on = 0;
        }
        for (int i = 64 * 40; i < N - 64; i++) late &= b[i + 64] == a[i];
        ok(wants == 2 * (N / 64) && late && !px_engine_lp_wants(&fz), "a heavy chain with a frozen amp: its end on the second core, bit for bit, a block later");
    }
    return bad != 0;
}
