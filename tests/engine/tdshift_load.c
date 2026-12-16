/* PITCH SHIFT / WHAMMY's time-domain shifter: the work of its splice search in one 64-frame block. The pedal loses audio when one block is late, so the
 * worst block counts, not the average (once the search of a +12 shift took 8192 taps of two multiply-adds each in its worst block, about 30 % of the CPU).
 * Work = taps, with TD_CAND more for each candidate (its set-up and square root). A plucked two-note line at 11 shifts, and a WHAMMY sweep. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#define TD_WORK
#include "wp10/px_tdshift.h"
#define LIMIT 6300
static td_t t;
int main(void)
{
    static const float SH[] = {-12, -7, -5, -2, -1, 1, 2, 5, 7, 12, 12.5f, 99};
    static const float HZ[8] = {82.4f, 110.0f, 146.8f, 196.0f, 246.9f, 329.6f, 196.0f, 110.0f};
    int bad = 0;
    for (int s = 0; s < (int)(sizeof SH / sizeof SH[0]); s++) {
        td_opt_t o; td_defaults(&o);       /* PITCH SHIFT's configuration (px_dsp.c) */
        o.W = 2048; o.L = 768; o.cl = 512; o.js = 4; o.omax = 1200; o.herm = 1; o.refine = 1; o.onset = 1; o.onth = 20.0f; o.mode = 2; o.aa = 1;
        o.dsoft = 700; o.lmin = 250; o.cthr = 0.85f; o.rehold = 128; o.ucl = 512; o.ujs = 4; o.ucs = 8; o.uomax = 1200; o.ulead = 256; o.uleadmax = 600; o.uL = 384;
        const int sweep = SH[s] == 99; td_init(&t, sweep ? 0.0 : SH[s], &o);
        float ph[2] = {0}, env = 0.25f; unsigned n = 0, k = 0; double sum = 0, worst = 0; const int B = 44100 * 16 / 64;
        for (int b = 0; b < B; b++) {
            td_work = 0;
            if (sweep) td_set_ratio(&t, powf(2.0f, sinf((float)b * 0.03f)));
            for (int i = 0; i < 64; i++, n++) {
                if (n >= 17640) { n = 0; k = (k + 1) & 7; env = 0.25f; }
                for (int v = 0; v < 2; v++) { ph[v] += HZ[k] * (v ? 1.4983f : 1.0f) / 44100.0f; if (ph[v] >= 1.0f) ph[v] -= 1.0f; }
                const float y = td_sample(&t, env * ((2 * ph[0] - 1) + 0.6f * (2 * ph[1] - 1))); env *= 0.99995f;
                if (!isfinite(y) || fabsf(y) > 2.0f) bad = 1;
            }
            const double w = (double)td_work; sum += w; if (w > worst) worst = w;
        }
        printf("%s%+5.1f st: search work a block: mean %5.0f, worst %5.0f; splices %d resets %d unfinished %d\n", sweep ? "sweep " : "", sweep ? 12.0 : SH[s], sum / B, worst, t.ev_spawns, t.ev_resets, t.job.nsync);
        if (worst > LIMIT || t.job.nsync) bad = 1;   /* "unfinished": a search that did not end in its lead and ran to the end at once */
    }
    printf(bad ? "tdshift_load: FAILED (over %d, a search unfinished, or not finite)\n" : "tdshift_load: ok\n", LIMIT);
    return bad;
}
