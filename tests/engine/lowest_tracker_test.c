/* SPDX-License-Identifier: GPL-3.0-or-later
 * cc -std=c99 -O2 tests/engine/lowest_tracker_test.c -lm -o build/lowest_tracker_test
 * Measure just the octave down. No shifter, bass EQ, dry or octave up. */
#include "../../exports/lowest_octave_hq.h"
#include <assert.h>
#include <stdio.h>

static float out[48000];
static const double tau = 6.283185307179586;

static double level(int sr, double hz, int first, int last)
{
    double re = 0, im = 0;
    for (int i = first; i < last; ++i) {
        double w = 1.0 - cos(tau*(i-first)/(last-first));
        re += w*out[i]*cos(tau*hz*i/sr);
        im += w*out[i]*sin(tau*hz*i/sr);
    }
    return 2*hypot(re,im)/(last-first);
}

static void check(int sr, double low, double high, int compact)
{
    op_lowest_octave_hq fx;
    op_lowest_octave_hq_init(&fx, sr);
    op_lowest_octave_hq_set(&fx, 0, 55, 0, 0);
    if (compact) { fx.count = 12; fx.lead_recovery = 1; }
    /* Root 10 dB below the other string, fades a further 6 dB, then
     * stops. The surviving string should become audible after release. */
    for (int i = 0; i < sr; ++i) {
        double t = (double)i/sr;
        double gain = t < 0.3 ? 0.032 : t < 0.7 ? 0.016 : 0;
        out[i] = (float)(gain*sin(tau*low*t) + 0.1*sin(tau*high*t+0.7));
    }
    op_lowest_octave_hq_process(&fx, out, sr);
    for (int i = 0; i < sr; ++i) assert(isfinite(out[i]));
    double root = level(sr, low/2, sr/3, 2*sr/3);
    double leak = level(sr, high/2, sr/3, 2*sr/3);
    double next = level(sr, high/2, 4*sr/5, sr);
    printf("%d Hz, %d bands, %.1f + %.1f Hz: root %.4f, upper %.1f dBc, after release %.4f\n",
           sr, fx.count, low, high, root, 20*log10((leak+1e-12)/(root+1e-12)), next);
    assert(root > 0.004 && leak < 0.1*root && next > 0.02);
}

/* Force a handoff while two steady tones are ringing. Check the slope
 * change at the bank rate, before interpolation can hide a sharp attack. */
static void check_handoff(int sr)
{
    op_lowest_octave_hq fx;
    op_lowest_octave_hq_init(&fx, sr);
    op_lowest_octave_hq_set(&fx, 0, 55, 0, 0);
    const int rate = sr/4;
    double worst = 0, peak = 0;
    for (int i = 0; i < rate; ++i) {
        double t = (double)i/rate;
        float x = (float)(0.06*sin(tau*110*t) + 0.08*sin(tau*220*t));
        /* Keep the automatic selector from overriding this stress sequence. */
        fx.state.ticks = 0;
        fx.state.locked = (i/317)%2 ? 2 : 5;
        out[i] = opl_erb_bank(&fx, &fx.state, x);
        if (i < rate/10) continue;
        double d = fabs(out[i] - 2.0*out[i-1] + out[i-2]);
        if (d > worst) worst = d;
        if (fabs(out[i]) > peak) peak = fabs(out[i]);
    }
    printf("%d Hz handoff: peak second difference %.5f of peak output\n", sr, worst/peak);
    assert(peak > 0.01 && worst/peak < 0.01);
}

int main(void)
{
    for (int sr = 44100; sr <= 48000; sr += 3900) {
        check_handoff(sr);
        for (int compact = 0; compact <= 1; ++compact) {
            check(sr, 82.41, 123.47, compact);
            check(sr, 110, 164.81, compact);
            check(sr, 110, 293.66, compact);
            check(sr, 196, 293.66, compact);
        }
    }
    return 0;
}
