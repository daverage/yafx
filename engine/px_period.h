/* OpenPocket — monophonic period estimation (McLeod and Wyvill, 2005).
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

/* Normalised square difference function, given the sum of both energies. */
static inline float px_nsdf(float dot, float energy)
{
    return energy > 1e-7f ? 2.0f * dot / energy : 0.0f;
}

static float px_peak(const float *c, int i)
{
    const float d = c[i - 1] - c[i + 1], curvature = 2.0f * c[i] - c[i - 1] - c[i + 1];
    return curvature > 1e-9f ? c[i] + 0.125f * d * d / curvature : c[i];
}

/* the period from the finished correlation, in kept samples; 0: not one note */
static float px_period(const float *c, int lo, int hi, float was)
{
    float top = 0.0f;
    for (int l = lo; l < hi; l++) if (c[l] > top) top = c[l];
    if (top < 0.80f) return 0.0f;
    int at = 0;
    float first = 0.0f;
    int nearby = 0;
    for (int l = lo; l < hi; l++) {
        if (!(c[l] >= c[l - 1] && c[l] > c[l + 1])) continue;
        /* During a sustain, two ringing strings can correlate best at a
         * much longer common period. Prefer a credible nearby partial. */
        const float d = (float)l - was;
        nearby = d * d < 0.045f * was * was;
        first = px_peak(c, l);
        if (first >= (nearby ? 0.71f : 0.93f) * top) { at = l; break; }
    }
    if (!at) return 0.0f;
    /* A loud second harmonic can clear the first-peak threshold. Compare
     * the interpolated first peak with the best nearby sample at twice its lag.
     * Require both an absolute gain and a substantial reduction in mismatch.
     * Below 22 samples (~500 Hz and up), sparse sampling of upper partials
     * can cause false octave drops even after interpolation. */
    int twice = 2 * at;
    if (!nearby && at >= 22 && twice + 1 < hi) {
        if (c[twice - 1] > c[twice]) twice--;
        else if (c[twice + 1] > c[twice]) twice++;
        const float second = c[twice];
        if (second > first + 0.008f && 1.0f - second < 0.4f * (1.0f - first)) at = twice;
    }
    float T = 0.0f;
    for (int k = 1; k <= 16; k++) {                    /* the same peak k periods back: k times finer */
        const float want = k == 1 ? (float)at : T * (float)k;
        int l = (int)(want + 0.5f);
        if (l >= hi - 1) break;
        if (k > 1) { if (c[l + 1] > c[l]) l++; else if (c[l - 1] > c[l]) l--; }
        const float y0 = c[l - 1], y1 = c[l], y2 = c[l + 1], den = y0 - 2.0f * y1 + y2;
        if (y1 < 0.9f * c[at] || y1 < y0 || y1 < y2 || den > -1e-9f) break;
        T = ((float)l + 0.5f * (y0 - y2) / den) / (float)k;
    }
    return T > 0.0f ? T : (float)at;
}
