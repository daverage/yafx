/* OpenPocket mono synth — standalone C99, link with -lm
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Snapshot of fe936ec, engine/px_{dsp,pedals,period,mono}. No firmware required.
 *
 * Keep one instance per stream. Use 44100 or 48000 Hz and normalized mono floats.
 *   static op_mono synth;
 *   op_mono_init(&synth, 44100.0f);                  // once, or to reset
 *   op_mono_set(&synth, 50, 55, 20, 15, 50);       // optional, Pulse
 *   op_mono_process(&synth, samples, count);        // each block, fully wet
 *   float hz = op_mono_pitch(&synth);              // latest tracker estimate
 * Controls are 0..100. Voice centres are Lead 10, Square 30, Pulse 50,
 * Bass 70 and Flute 90. Apply edits between blocks. Level 50 is unity.
 */
#ifndef OPENPOCKET_MONO_SYNTH_H
#define OPENPOCKET_MONO_SYNTH_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } opm_px_bq;   /* the engine's biquad (px_dsp.c: opm_bq_run, opm_bq_block, opm_bq_block2) */
#define opm_PX_MO_RING 512
typedef struct {                                      /* MONO SYNTH (engine/px_mono.h) */
    uint8_t voice, half, attack_pending, hy_pick, harm;   /* harm (0.19): the tracker met an overtone of the note after the pick: the voice is closed until the next pick */
    float hy_T, hy_a, hy_b;                            /* candidate period and smoothed third/fourth harmonic group energies */
    float cut, sub, glk, lvl, lvl_t, krel;
    opm_px_bq hp, dl[2];
    float fast, peak, pk, slow, hit, env, inc, inct, p1, p2, lfo, pwm; uint32_t noise;
    int since, arm, rest, ok, played, dec;
    float T, cand; int cnt, w, lag, credit, looked;    /* the tracker: the period, the next one, looks that agree; the correlation in progress */
    float ring[opm_PX_MO_RING], s[368], e[369], nc[186];
} opm_px_mono;

/* Only the synth needs these voice states. Smart Harmony just uses the tracker. */
#define opm_PX_MO_CHORUS 640                              /* 12.8 ms at up to 48 kHz */
typedef struct {
    float z[4], contour, rise, age, slow, hiss, air, amp, timbre, dc;
    float decay, attack_k;
    int prev, active, write, valid;
    float chorus[opm_PX_MO_CHORUS];
} opm_px_classic;
#define opm_PI_F 3.14159265f
static inline float opm_px_abs(float x) { return x < 0.0f ? -x : x; }
static inline float opm_f01(uint8_t v) { return (float)(v > 100 ? 100 : v) * 0.01f; }
static inline float opm_db2lin(float db) { return powf(10.0f, db / 20.0f); }
static float opm_onepole_k(float sr, float sec) { return 1.0f - expf(-1.0f / (sec * sr)); }
static inline float opm_bq_run(opm_px_bq *b, float x)
{
    float y = b->b0 * x + b->z1;
    b->z1 = b->b1 * x - b->a1 * y + b->z2;
    b->z2 = b->b2 * x - b->a2 * y;
    return y;
}
static void opm_bq_set(opm_px_bq *b, float b0, float b1, float b2, float a0, float a1, float a2)
{
    float z1 = b->z1, z2 = b->z2;                      /* keep state: no click on change */
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0; b->a1 = a1 / a0; b->a2 = a2 / a0;
    b->z1 = z1; b->z2 = z2;
}
static float opm_clampf_hz(float fs, float f) { if (f > fs * 0.45f) f = fs * 0.45f; if (f < 5.0f) f = 5.0f; return f; }
static void opm_bq_lowpass(opm_px_bq *b, float fs, float f, float q)
{
    f = opm_clampf_hz(fs, f);
    float w = 2.0f * opm_PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    opm_bq_set(b, (1 - c) * 0.5f, 1 - c, (1 - c) * 0.5f, 1 + al, -2 * c, 1 - al);
}
static void opm_bq_highpass(opm_px_bq *b, float fs, float f, float q)
{
    f = opm_clampf_hz(fs, f);
    float w = 2.0f * opm_PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    opm_bq_set(b, (1 + c) * 0.5f, -(1 + c), (1 + c) * 0.5f, 1 + al, -2 * c, 1 - al);
}
/* OpenPocket — guitar sound engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * px_mono.h — SYNTH MONO SYNTH: one-note synthesizer that plays the guitar's note with oscillators of its own (it replaces SQ BRASS, SQ BASS, SQ FLUTE and
 * SQUARE SYNTH, whose wave was the string's own flips). Included by px_dsp.c.
 *   TRACKER   the guitar low-passed and kept at a quarter of the rate; every ~5 ms the normalised correlation (McLeod) of the last 11 ms or a period with the
 *             history at every lag of 7 .. 184 samples (1.5 kHz .. 60 Hz); the first peak near the highest is the period, read again at its multiples for a finer
 *             value. The work is spread evenly: a fixed number of products a sample. A new pitch is taken when two looks agree, large jumps without a pick
 *             need longer confirmation; what does not look like one note (a chord, a scrape) leaves the pitch where it was. From a rest the voice waits for its pitch
 *   VOICE     LEAD two detuned saws, SQUARE a square and divider, PULSE a moving width and chorus, BASS a saw and a square an octave down, FLUTE sines, a breath
 *             and a vibrato that comes in late; then SUB (an octave below) and a resonant four-pole low-pass that follows the note and that the pick plucks open
 */
#define opm_MO_LMIN 7
#define opm_MO_LMAX 184
#define opm_MO_WIN 120
#define opm_MO_MACS 460                                    /* products for each sample kept (four of the engine's) */
/* Decay, attack, level trim and octave mix at the listening-room defaults. */
typedef struct { float decay, attack, gain, sub; } opm_mo_voice;
static const opm_mo_voice opm_MO_V[5] = {
    {0.210f, 0.0090f, 0.795f, 0.000f},  /* LEAD */
    {0.115f, 0.0025f, 0.727f, 0.150f},  /* SQUARE */
    {0.280f, 0.0150f, 0.613f, 0.085f},  /* PULSE */
    {0.100f, 0.0025f, 0.547f, 0.000f},  /* BASS */
    {0.085f, 0.0025f, 0.435f, 0.000f},  /* FLUTE */
};
static void opm_mo_set(opm_px_mono *m, opm_px_classic *c, float sr, const uint8_t *q)   /* VOICE, TONE, SUB, GLIDE, LEVEL */
{
    const float k1 = opm_f01(q[1]), k3 = opm_f01(q[3]), k4 = opm_f01(q[4]);
    const int prior = m->voice;
    m->voice = (uint8_t)((q[0] > 100 ? 100 : q[0]) * 5 / 101);
    const opm_mo_voice *v = &opm_MO_V[m->voice];
    if (!m->since || prior != m->voice) {
        /* Invalidate the delay without clearing a whole buffer on a live edit. */
        memset(c, 0, offsetof(opm_px_classic, chorus));
        c->decay = expf(-1.0f / sr / v->decay);
        c->attack_k = 1.0f - expf(-1.0f / sr / v->attack);
    }
    m->cut = powf(130.0f, k1 - 0.55f);
    /* SUB 20 preserves each patch. Above it, fade in the lower octave. */
    m->sub = q[2] <= 20 ? v->sub * (float)q[2] * 0.05f
                        : v->sub + (0.65f - v->sub) * (opm_f01(q[2]) - 0.2f) * 1.25f;
    m->glk = opm_onepole_k(sr, 0.0025f + 0.14f * k3 * k3);
    m->lvl_t = k4 < 0.5f ? 4.0f * k4 * k4 : opm_db2lin(12.0f * (k4 - 0.5f));
    if (m->since == 0) {                               /* from silence */
        opm_bq_lowpass(&m->dl[0], sr, 1500.0f, 0.5412f); opm_bq_lowpass(&m->dl[1], sr, 1500.0f, 1.3066f); opm_bq_highpass(&m->hp, sr, 55.0f, 0.7071f);
        m->inc = m->inct = 110.0f / sr; m->lvl = m->lvl_t; m->since = 1 << 20; m->noise = 1; m->lag = opm_MO_LMAX + 1;
        m->krel = opm_onepole_k(sr, 0.12f);
    }
}
/* OpenPocket — monophonic period estimation (McLeod and Wyvill, 2005).
 * SPDX-License-Identifier: GPL-3.0-or-later */


/* Normalised square difference function, given the sum of both energies. */
static inline float opm_px_nsdf(float dot, float energy)
{
    return energy > 1e-7f ? 2.0f * dot / energy : 0.0f;
}

static float opm_px_peak(const float *c, int i)
{
    const float d = c[i - 1] - c[i + 1], curvature = 2.0f * c[i] - c[i - 1] - c[i + 1];
    return curvature > 1e-9f ? c[i] + 0.125f * d * d / curvature : c[i];
}

/* the period from the finished correlation, in kept samples; 0: not one note */
static float opm_px_period(const float *c, int lo, int hi, float was)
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
        first = opm_px_peak(c, l);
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

/* Goertzel bin power from the existing correlation snapshot. */
#define opm_MO_MAJOR_THIRD 5   /* hy_pick flag to recheck the shared 4:5 period */
static float opm_mo_energy(const float *x, int n, float w)
{
    const float k = 2.0f * cosf(w);
    float a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        const float y = x[i] + k * a - b;
        b = a; a = y;
    }
    return a * a + b * b - k * a * b;
}

static __attribute__((noinline)) float opm_mo_hybrid(opm_px_mono *m, float T)
{
    /* On a sustained high bend, a ringing string can double the period.
     * Require the upper note and its third harmonic before correcting it. */
    if (m->ok && m->T < 20 && T > 1.82f * m->T && T < 2.18f * m->T && m->since > 2000) {
        const float w = 2 * opm_PI_F / T;
        const float low = opm_mo_energy(m->s, opm_MO_WIN, w), high = opm_mo_energy(m->s, opm_MO_WIN, 2 * w);
        if (low < 2 * high && opm_mo_energy(m->s, opm_MO_WIN, 6 * w) > 0.003f * high) return T * 0.5f;
    }
    /* A major third on the upper strings can look like a bass note.
     * Require both strings and little energy in the three lower bins. */
    if (T > 90 && T < 120 && (!m->ok || T > 2.55f * m->T)) {
        const int n = (int)(2 * T + 0.5f);
        const float w = 2 * opm_PI_F / T;
        const float a = opm_mo_energy(m->s, n, 4 * w), b = opm_mo_energy(m->s, n, 5 * w);
        if (a > 0.08f * b && b > 0.08f * a &&
            opm_mo_energy(m->s, n, w) + opm_mo_energy(m->s, n, 2 * w) + opm_mo_energy(m->s, n, 3 * w) < 0.07f * (a + b)) {
            /* Favour the current string, then refine its frequency with adjacent bins. */
            const float ratio = m->ok ? T / m->T : 0;
            const float left = ratio > 3.7f && ratio < 4.3f ? 2 * a : a;
            const float right = ratio > 4.6f && ratio < 5.4f ? 2 * b : b;
            const float h = left > right ? 4 : 5, mid = left > right ? a : b;
            const float l = opm_mo_energy(m->s, n, (h - 0.25f) * w), r = opm_mo_energy(m->s, n, (h + 0.25f) * w);
            m->hy_pick = opm_MO_MAJOR_THIRD;
            return T / (h + 0.25f * (r - l) / (r + l + mid));
        }
    }
    if (T < 48 || !m->ok || T < 2.55f * m->T) {
        if (T > 0 || !m->ok) m->hy_T = 0;
        return T;
    }
    const int n = (int)(2 * T + 0.5f);
    const float w = 2 * opm_PI_F / T;
    float p[9];
    for (int h = 1; h <= 8; h++)
        if (h != 5 && h != 7) p[h] = opm_mo_energy(m->s, n, w * h);

    /* Keep real bass notes, including those with a strong second harmonic.
     * Require evidence for both upper notes before overriding the period. */
    const float lower = p[1] + p[2], top = p[3] > p[4] ? p[3] : p[4];
    float a = p[3] + p[6], b = p[4] + p[8];
    if (top < 1e-8f || lower > 0.09f * top || a + b < 1.1f * top || a < 0.04f * b || b < 0.04f * a) {
        m->hy_T = 0;
        return T;
    }
    /* Prefer a newly rising string, then hold it as both strings decay. */
    const float ratio = T / m->T;
    if (m->hy_T > 0 && opm_px_abs(T / m->hy_T - 1) < 0.035f) {
        if (a > 1.6f * m->hy_a && a > 0.40f * b) m->hy_pick = 3;
        if (b > 1.6f * m->hy_b && b > 0.40f * a) m->hy_pick = 4;
        m->hy_a += 0.2f * (a - m->hy_a);
        m->hy_b += 0.2f * (b - m->hy_b);
    } else {
        m->hy_a = a; m->hy_b = b; m->hy_pick = 0;
        if (ratio > 2.8f && ratio < 3.2f && b > 0.6f * a) m->hy_pick = 4;
        if (ratio > 3.75f && ratio < 4.25f && a > 0.6f * b) m->hy_pick = 3;
    }
    m->hy_T = T;
    if (m->hy_pick == 3 && a > 0.35f * b) return T / 3;
    if (m->hy_pick == 4 && b > 0.35f * a) return T / 4;
    m->hy_pick = 0;
    if (ratio > 2.8f && ratio < 3.2f) a *= 1.35f;
    if (ratio > 3.75f && ratio < 4.25f) b *= 1.35f;
    return T / (a > b ? 3.0f : 4.0f);
}

static void opm_mo_judge(opm_px_mono *m, int hybrid)
{
    /* The correlation in flight at the pick still describes the previous note.
     * Allow a fresh window before accepting a new synth attack. */
    if (m->attack_pending && m->since < 620) return;
    /* Recheck the common period without bias towards one of its partials. */
    const int pair = hybrid && m->hy_pick == opm_MO_MAJOR_THIRD;
    if (pair) m->hy_pick = 0;
    float T = opm_px_period(m->nc, opm_MO_LMIN + 1, opm_MO_LMAX, m->ok && m->since > 1544 && !pair ? m->T : 0.0f);
    if (hybrid) T = opm_mo_hybrid(m, T);
    if (T <= 0.0f) { m->cnt = 0; return; }
    const float r = m->T > 0.0f ? T / m->T : 0.0f;
    if (m->ok && r > 0.965f && r < 1.036f) { m->T += (T - m->T) * 0.6f; m->cnt = 0; }
    else {
        const float d = m->cand > 0.0f ? T / m->cand : 0.0f;
        m->cnt = d > 0.97f && d < 1.03f ? m->cnt + 1 : 1; m->cand = T;
        /* RANKED-UPDATES 40: a string touched over a node, or muted a little, can leave only an overtone of the note (2x to 5x its pitch) ringing, with no
         * new pick. That is no new note: following it played a beep. Hold the pitch and close the voice until the next pick. */
        if (m->ok && m->since > 3528 && T < m->T) {
            const float k = m->T / T, ki = (float)(int)(k + 0.5f);
            if (ki >= 2.0f && ki <= 5.0f && opm_px_abs(k - ki) < 0.04f * ki) { m->harm = 1; m->cnt = 0; return; }
        }
        /* Brief bursts of fret noise or a ringing open string can cross
         * several octaves without a pick. Keep picked changes responsive. */
        int need = 2;
        if (m->ok && m->since > 3528) {
            if (r > 3.5f || r < 0.286f) need = 16;
            else if (r > 1.85f || r < 0.54f) need = 5;
        }
        if (m->cnt < need) return;
        m->T = T; m->cnt = 0;
    }
    m->inct = 0.25f / m->T;                            /* cycles a sample of the engine's */
    if (m->attack_pending) {
        m->attack_pending = 0;
        m->hit = 1.0f;
        if (m->glk > 0.003f) m->inc = m->inct;
    }
    if (!m->ok) { m->ok = 1; if (m->rest > 6615 || !m->played) m->inc = m->inct; m->played = 1; m->rest = 0; }
}
/* one kept sample: the correlation goes on by opm_MO_MACS products */
static __attribute__((noinline)) void opm_mo_track(opm_px_mono *m, float x, int hybrid)
{
    m->ring[m->w] = x; m->w = (m->w + 1) & (opm_PX_MO_RING - 1);
    m->credit += opm_MO_MACS;
    while (m->credit > 0) {
        if (m->lag > opm_MO_LMAX) {                        /* a new look: the history, newest first, and its running energy */
            if (m->lag == opm_MO_LMAX + 1 && m->e[1] >= 0.0f && m->looked) opm_mo_judge(m, hybrid);
            float p = 0.0f; m->e[0] = 0.0f;
            for (int i = 0; i < 2 * opm_MO_LMAX; i++) { const float v = m->ring[(m->w - 1 - i) & (opm_PX_MO_RING - 1)]; m->s[i] = v; p += v * v; m->e[i + 1] = p; }
            m->lag = opm_MO_LMIN; m->looked = 1; m->credit -= 2 * opm_MO_LMAX;
        }
        const int l = m->lag++, win = l > opm_MO_WIN ? l : opm_MO_WIN;
        const float *const a = m->s, *const b = m->s + l; float c = 0.0f;
        int i = 0;
        for (; i + 4 <= win; i += 4) c += a[i] * b[i] + a[i + 1] * b[i + 1] + a[i + 2] * b[i + 2] + a[i + 3] * b[i + 3];
        for (; i < win; i++) c += a[i] * b[i];
        const float en = m->e[win] + m->e[l + win] - m->e[l];
        m->nc[l] = opm_px_nsdf(c, en);
        m->credit -= win;
    }
}
static inline float opm_mo_saw(float p, float inc)         /* 1 .. -1 falling, its step rounded (polyBLEP) */
{
    float v = 1.0f - 2.0f * p;
    if (p < inc) { const float u = p / inc; v += u + u - u * u - 1.0f; }
    else if (p > 1.0f - inc) { const float u = (p - 1.0f) / inc; v += u * u + u + u + 1.0f; }
    return v;
}
static inline float opm_mo_sq(float p, float inc, float width)   /* the difference of two saws: no DC */
{
    float q = p + width; if (q >= 1.0f) q -= 1.0f;
    return opm_mo_saw(p, inc) - opm_mo_saw(q, inc);
}
/* Trapezoidal four-pole low-pass, solving the resonance loop at this sample.
 * Continued fraction for tan(x) on the bounded cutoff range. */
static inline float opm_mo_filter(float *z, float input, float fc, float res, float isr)
{
    const float x = opm_PI_F * (fc < 9500.0f ? fc : 9500.0f) * isr, xx = x * x;
    const float g = x / (1 - xx / (3 - xx / (5 - xx / (7 - xx / 9))));
    const float G = g / (1 + g);
    const float state = (1-G) * (z[3] + G * (z[2] + G * (z[1] + G * z[0])));
    float y = (input - res * state) / (1 + res * G * G * G * G);
    for (int j = 0; j < 4; j++) {
        const float u = (y - z[j]) * G;
        y = z[j] + u;
        z[j] = y + u;
    }
    return y;
}

/* Mixer saturation for |x| <= 2.2 (rational approximation of tanh). */
static inline float opm_mo_soft(float x)
{
    const float t = x*x;
    return x * (135135 + t*(17325 + t*(378 + t))) / (135135 + t*(62370 + t*(3150 + 28*t)));
}

static __attribute__((noinline)) void opm_mo_run(opm_px_mono *m, opm_px_classic *c, float sr, float *restrict xb, int n, float strim)
{
    const opm_mo_voice *const v = &opm_MO_V[m->voice];
    const float isr = 1.0f / sr;
    for (int k = 0; k < n; k++) {
        const float x = xb[k], a = opm_px_abs(x);
        const float d = opm_bq_run(&m->dl[1], opm_bq_run(&m->dl[0], opm_bq_run(&m->hp, x)));
        if (++m->dec >= 4) { m->dec = 0; opm_mo_track(m, d, 1); }
        /* the guitar's envelopes and the pick (px_banksyn.h's) */
        m->fast += (a - m->fast) * 0.0224f;
        m->peak = m->fast > m->peak ? m->fast : m->peak * 0.99995f;
        m->pk = a > m->pk ? a : m->pk * 0.9995f;
        m->slow += (m->pk - m->slow) * 0.0011f;
        if (m->pk < 1.3f * m->slow || m->pk < 1e-3f) m->arm = 1;
        if (m->arm && m->pk > 1.8f * m->slow && m->pk > 2e-3f && m->since > 2646) {
            m->since = 1; m->attack_pending = 1; m->cnt = 0; m->arm = 0; m->harm = 0;
        }
        if (m->since < (1 << 20)) m->since++;
        const int open = m->fast > 1.5e-3f && m->fast > 0.08f * m->peak;
        if (!open) { if (m->rest < (1 << 20)) m->rest++; if (m->rest > 882 && m->ok) { m->ok = 0; m->cnt = 0; m->cand = 0.0f; m->harm = 0; } }
        else if (m->ok) m->rest = 0;
        /* Fade the old oscillator during acquisition. Bound the hold on a noisy pick. */
        if (m->attack_pending && m->since > 1764) m->attack_pending = 0;
        float lv = 6.0f * m->pk * 0.6f; lv = open && m->ok && !m->harm ? lv / (1.0f + lv) : 0.0f;
        if (m->attack_pending) m->env *= 0.998f;
        else m->env += (lv - m->env) * (lv > m->env ? 0.012f : lv > 0.0f ? 0.0025f : m->krel * 4.0f);
        m->hit *= 0.9997f;
        m->inc += (m->inct - m->inc) * m->glk;
        m->lfo += 5.3f * isr; if (m->lfo >= 1.0f) m->lfo -= 1.0f;
        m->pwm += 0.7f * isr; if (m->pwm >= 1.0f) m->pwm -= 1.0f;
        if ((m->hit > 0.985f && !c->prev) || (!c->active && m->env > 0.002f)) {
            c->rise = 1; c->age = 0; c->active = 1;
        }
        if (m->env < 0.0003f) c->active = 0;
        c->prev = m->hit > 0.985f;
        if (c->age < 1.0f) c->age += isr;
        c->rise *= c->decay;
        c->contour += (c->rise - c->contour) * c->attack_k;
        c->slow += 0.38f * isr;
        if (c->slow >= 1) c->slow -= 1;
        /* RANKED-UPDATES 03: at rest (the envelope and the output level both under 1e-7, no note ringing) the voice is not synthesised: the trackers,
         * the envelopes and the pick detector above keep running, the phase keeps moving at the tracked pitch, the output level follows its envelope as
         * before, and the output is the 1e-7 (-140 dB) it was, as zero. A note starts exactly when it did: the envelope is what wakes this. */
        if (m->env < 1e-7f && c->amp < 1e-7f && !c->active) {
            m->p1 += m->inc; if (m->p1 >= 1) { m->p1 -= 1; m->half ^= 1; }
            c->amp += (m->env - c->amp) * (m->voice == 4 ? (c->amp < m->env ? 0.003f : 0.0016f) : 0.09f);
            m->lvl += (m->lvl_t - m->lvl)*0.003f;
            xb[k] = 0.0f;
            continue;
        }
        const float vel = 7*m->env < 1 ? 7*m->env : 1;
        const float hz = m->inc * sr, turn = 2 * opm_PI_F;
        const float late = c->age < 0.14f ? 0 : c->age > 0.39f ? 1 : (c->age - 0.14f) * 4;
        const int voice = m->voice;
        const float vibr = voice == 2 || voice == 3 ? 0 : sinf(turn * m->lfo) * late;
        float pitch = m->inc;
        if (voice == 4) {
            pitch *= 1 + 0.0048f*vibr + 0.0015f*sinf(turn*c->slow)
                     + 0.00065f*sinf(turn*(c->slow*15 + m->lfo)) - 0.008f*expf(-c->age/0.022f);
        } else if (voice < 2) pitch *= 1 + 0.0021f*vibr;
        else if (voice == 3) pitch *= 0.5f;
        m->p1 += pitch;
        if (m->p1 >= 1) { m->p1 -= 1; m->half ^= 1; }
        const float p = m->p1, sub = (p + m->half) * 0.5f;
        const float ln2 = 0.69314718f;
        float o, fc, res;
        if (voice == 0) {                             /* LEAD: second saw five cents sharp */
            const float inc2 = pitch * 1.0028923f;
            m->p2 += inc2;
            if (m->p2 >= 1) m->p2 -= 1;
            o = opm_mo_soft(1.4f * (0.79f*opm_mo_saw(p, pitch) + 0.52f*opm_mo_saw(m->p2, inc2)));
            fc = (560 + 2.4f*hz) * expf(ln2*(0.35f*vel + 1.65f*c->contour));
            res = 1.13f;
        } else if (voice == 1) {                     /* SQUARE: one oscillator and a quiet divider */
            o = 0.72f * opm_mo_sq(p, pitch, 0.5f);
            fc = (410 + 1.9f*hz) * expf(ln2*(0.4f*vel + 2.15f*c->contour));
            res = 1.55f;
        } else if (voice == 2) {                     /* PULSE: triangular width sweep */
            const float width = 0.155f + 0.295f*(1 - opm_px_abs(2*m->pwm - 1));
            o = 0.80f * opm_mo_sq(p, pitch, width);
            fc = (850 + 2.7f*hz) * expf(ln2*(0.27f*vel + 1.1f*c->contour));
            res = 0.76f;
        } else if (voice == 3) {                     /* BASS: locked saw and square */
            o = opm_mo_soft(1.85f * (0.72f*opm_mo_saw(p, pitch) + 0.46f*opm_mo_sq(p, pitch, 0.5f)));
            fc = (95 + 0.93f*hz) * expf(ln2*(0.24f*vel + 2.85f*c->contour));
            res = 0.96f;
        } else {                                     /* FLUTE: partials, filtered breath and tape motion */
            const float theta = turn*p;
            m->noise = m->noise*1664525u + 1013904223u;
            const float noise = (int32_t)m->noise / 2147483648.0f;
            c->hiss += 0.53f*(noise - c->hiss);
            c->air += 0.12f*(c->hiss - c->air);
            c->timbre += (vel - c->timbre)*0.001f;
            /* one sine and one cosine of the fundamental; the harmonics (and their phase offsets +0.28, -0.44, +0.30 rad on 2, 3, 4) by angle addition */
            const float s1 = sinf(theta), c1 = cosf(theta);
            const float s2 = 2*s1*c1, c2 = c1*c1 - s1*s1;
            const float s3 = s2*c1 + c2*s1, c3 = c2*c1 - s2*s1;
            const float s4 = 2*s2*c2, c4 = c2*c2 - s2*s2;
            const float s5 = s4*c1 + c4*s1;
            o = 0.83f*s1 + (0.12f + 0.14f*c->timbre)*(s2*0.961055438f + c2*0.276355649f)
              + (0.085f + 0.08f*c->rise)*(s3*0.904751663f + c3*-0.425939465f) + 0.052f*(s4*0.955336489f + c4*0.295520207f)
              + 0.023f*s5 + (m->cut > 1.0f ? 1.0f / (1.0f + 0.1f*(m->cut - 1.0f)) : 1.0f) * (0.095f + 0.37f*c->rise)*(c->hiss - c->air);   /* 0.19: the breath eases off as TONE opens the filter (-6 dB at TONE 100): it was overpowering there */            o *= 1 + 0.021f*vibr + 0.013f*sinf(turn*c->slow*3);
            fc = 2450 + 2*hz + 1050*c->rise;
            res = 0.18f;
        }
        if (m->sub > 0) o += m->sub * opm_mo_sq(sub, pitch*0.5f, 0.5f);
        float y = opm_mo_filter(c->z, o, fc*m->cut, res, isr);
        if (voice == 2) {
            const float dry = y;
            const float lag = sr*(0.011f + 0.0018f*sinf(turn*c->slow));
            const int dly = (int)lag;
            if (c->valid > dly) {
                int tap = c->write - dly;
                if (tap < 0) tap += opm_PX_MO_CHORUS;
                const int prev = tap ? tap-1 : opm_PX_MO_CHORUS-1;
                const float wet = c->chorus[tap] + (lag-dly)*(c->chorus[prev]-c->chorus[tap]);
                y = 0.84f*y + 0.16f*wet;
            } else y *= 0.84f;
            c->chorus[c->write] = dry;
            if (++c->write == opm_PX_MO_CHORUS) c->write = 0;
            if (c->valid < opm_PX_MO_CHORUS) c->valid++;
        }
        c->dc += 0.001f*(y - c->dc);
        c->amp += (m->env - c->amp) * (voice == 4 ? (c->amp < m->env ? 0.003f : 0.0016f) : 0.09f);
        m->lvl += (m->lvl_t - m->lvl)*0.003f;
        xb[k] = (y - c->dc)*c->amp*v->gain*m->lvl*strim;
    }
}

typedef struct {
    opm_px_mono tracker;
    opm_px_classic voice;
    float sr;
} op_mono;

static inline void op_mono_set(op_mono *s, uint8_t voice, uint8_t tone,
                               uint8_t sub, uint8_t glide, uint8_t level)
{
    const uint8_t controls[] = {voice, tone, sub, glide, level};
    opm_mo_set(&s->tracker, &s->voice, s->sr, controls);
}

static inline void op_mono_init(op_mono *s, float sample_rate)
{
    memset(s, 0, sizeof *s);
    s->sr = sample_rate;
    op_mono_set(s, 10, 55, 20, 15, 50);
}

static inline void op_mono_process(op_mono *s, float *samples, int count)
{
    opm_mo_run(&s->tracker, &s->voice, s->sr, samples, count, 1.0f);
}

/* Input fundamental before glide or octave shifts. Zero without lock. */
static inline float op_mono_pitch(const op_mono *s)
{
    return s->tracker.ok ? s->sr * 0.25f / s->tracker.T : 0.0f;
}
#endif
