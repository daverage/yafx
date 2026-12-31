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
#define MO_LMIN 7
#define MO_LMAX 184
#define MO_WIN 120
#define MO_MACS 460                                    /* products for each sample kept (four of the engine's) */
/* Decay, attack, level trim and octave mix at the listening-room defaults. */
typedef struct { float decay, attack, gain, sub; } mo_voice;
static const mo_voice MO_V[5] = {
    {0.210f, 0.0090f, 0.795f, 0.000f},  /* LEAD */
    {0.115f, 0.0025f, 0.727f, 0.150f},  /* SQUARE */
    {0.280f, 0.0150f, 0.613f, 0.085f},  /* PULSE */
    {0.100f, 0.0025f, 0.547f, 0.000f},  /* BASS */
    {0.085f, 0.0025f, 0.435f, 0.000f},  /* FLUTE */
};
static void mo_set(px_mono *m, px_classic *c, float sr, const uint8_t *q)   /* VOICE, TONE, SUB, GLIDE, LEVEL */
{
    const float k1 = f01(q[1]), k3 = f01(q[3]), k4 = f01(q[4]);
    const int prior = m->voice;
    m->voice = (uint8_t)((q[0] > 100 ? 100 : q[0]) * 5 / 101);
    const mo_voice *v = &MO_V[m->voice];
    if (!m->since || prior != m->voice) {
        /* Invalidate the delay without clearing a whole buffer on a live edit. */
        memset(c, 0, offsetof(px_classic, chorus));
        c->decay = expf(-1.0f / sr / v->decay);
        c->attack_k = 1.0f - expf(-1.0f / sr / v->attack);
#if PX_MO_PHASOR
        px_sincosf(2 * PI_F * 5.3f / sr, &c->rot[0][0], &c->rot[0][1]);
        px_sincosf(2 * PI_F * 0.38f / sr, &c->rot[1][0], &c->rot[1][1]);
        px_sincosf(2 * PI_F * (0.38f*15 + 5.3f) / sr, &c->rot[2][0], &c->rot[2][1]);
        c->scoop_k = expf(-1.0f / sr / 0.022f);
#endif
    }
    m->cut = powf(130.0f, k1 - 0.55f);
    /* SUB 20 preserves each patch. Above it, fade in the lower octave. */
    m->sub = q[2] <= 20 ? v->sub * (float)q[2] * 0.05f
                        : v->sub + (0.65f - v->sub) * (f01(q[2]) - 0.2f) * 1.25f;
    m->glk = onepole_k(sr, 0.0025f + 0.14f * k3 * k3);
    m->lvl_t = k4 < 0.5f ? 4.0f * k4 * k4 : db2lin(12.0f * (k4 - 0.5f));
    if (m->since == 0) {                               /* from silence */
        bq_lowpass(&m->dl[0], sr, 1500.0f, 0.5412f); bq_lowpass(&m->dl[1], sr, 1500.0f, 1.3066f); bq_highpass(&m->hp, sr, 55.0f, 0.7071f);
        m->inc = m->inct = 110.0f / sr; m->lvl = m->lvl_t; m->since = 1 << 20; m->noise = 1; m->lag = MO_LMAX + 1;
        m->krel = onepole_k(sr, 0.12f);
    }
}
#include "px_period.h"
/* Goertzel bin power from the existing correlation snapshot. */
#define MO_MAJOR_THIRD 5   /* hy_pick flag to recheck the shared 4:5 period */
static float mo_energy(const float *x, int n, float w)
{
    const float k = 2.0f * cosf(w);
    float a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        const float y = x[i] + k * a - b;
        b = a; a = y;
    }
    return a * a + b * b - k * a * b;
}

/* Three bins in one pass over the window (each chain is exactly mo_energy's, so the results are bit-identical): x is read once and the
 * three independent recurrences overlap in the FPU's pipeline. Used where the judge needs several bins at once (a burst, once a sweep). */
static void mo_energy3(const float *x, int n, float w0, float w1, float w2, float *e)
{
    const float k0 = 2.0f * cosf(w0), k1 = 2.0f * cosf(w1), k2 = 2.0f * cosf(w2);
    float a0 = 0, b0 = 0, a1 = 0, b1 = 0, a2 = 0, b2 = 0;
    for (int i = 0; i < n; i++) {
        const float v = x[i];
        const float y0 = v + k0 * a0 - b0, y1 = v + k1 * a1 - b1, y2 = v + k2 * a2 - b2;
        b0 = a0; a0 = y0; b1 = a1; a1 = y1; b2 = a2; a2 = y2;
    }
    e[0] = a0 * a0 + b0 * b0 - k0 * a0 * b0;
    e[1] = a1 * a1 + b1 * b1 - k1 * a1 * b1;
    e[2] = a2 * a2 + b2 * b2 - k2 * a2 * b2;
}

static __attribute__((noinline)) float mo_hybrid(px_mono *m, float T)
{
    /* On a sustained high bend, a ringing string can double the period.
     * Require the upper note and its third harmonic before correcting it. */
    if (m->ok && m->T < 20 && T > 1.82f * m->T && T < 2.18f * m->T && m->since > 2000) {
        const float w = 2 * PI_F / T;
        const float low = mo_energy(m->s, MO_WIN, w), high = mo_energy(m->s, MO_WIN, 2 * w);
        if (low < 2 * high && mo_energy(m->s, MO_WIN, 6 * w) > 0.003f * high) return T * 0.5f;
    }
    /* A major third on the upper strings can look like a bass note.
     * Require both strings and little energy in the three lower bins. */
    if (T > 90 && T < 120 && (!m->ok || T > 2.55f * m->T)) {
        const int n = (int)(2 * T + 0.5f);
        const float w = 2 * PI_F / T;
        const float a = mo_energy(m->s, n, 4 * w), b = mo_energy(m->s, n, 5 * w);
        if (a > 0.08f * b && b > 0.08f * a &&
            mo_energy(m->s, n, w) + mo_energy(m->s, n, 2 * w) + mo_energy(m->s, n, 3 * w) < 0.07f * (a + b)) {
            /* Favour the current string, then refine its frequency with adjacent bins. */
            const float ratio = m->ok ? T / m->T : 0;
            const float left = ratio > 3.7f && ratio < 4.3f ? 2 * a : a;
            const float right = ratio > 4.6f && ratio < 5.4f ? 2 * b : b;
            const float h = left > right ? 4 : 5, mid = left > right ? a : b;
            const float l = mo_energy(m->s, n, (h - 0.25f) * w), r = mo_energy(m->s, n, (h + 0.25f) * w);
            m->hy_pick = MO_MAJOR_THIRD;
            return T / (h + 0.25f * (r - l) / (r + l + mid));
        }
    }
    if (T < 48 || !m->ok || T < 2.55f * m->T) {
        if (T > 0 || !m->ok) m->hy_T = 0;
        return T;
    }
    const int n = (int)(2 * T + 0.5f);
    const float w = 2 * PI_F / T;
    float p[9], q[3];
    mo_energy3(m->s, n, w * 1, w * 2, w * 3, q); p[1] = q[0]; p[2] = q[1]; p[3] = q[2];
    mo_energy3(m->s, n, w * 4, w * 6, w * 8, q); p[4] = q[0]; p[6] = q[1]; p[8] = q[2];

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
    if (m->hy_T > 0 && px_abs(T / m->hy_T - 1) < 0.035f) {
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

/* When two strings mask each other, verify a short correlation peak
 * against its fundamental and second harmonic before starting a note. */
static float mo_overlap(const px_mono *m)
{
    const int n = 2 * MO_LMAX;
    /* Bound the search to two peaks. Above ~735 Hz the second harmonic
     * is already near the tracking low-pass cutoff at 44.1 kHz. */
    const float power = m->e[n] * n;
    for (int l = 15, bins = 0; l < MO_LMAX && bins < 2; l++) {
        const float a = m->nc[l - 1], b = m->nc[l], c = m->nc[l + 1];
        if (b < 0.24f || b < a || b <= c) continue;
        const float T = l + 0.5f * (c - a) / (2.0f * b - a - c);
        const float w = 2 * PI_F / T;
        bins++;
        if (mo_energy(m->s, n, w) > 0.035f * power &&
            mo_energy(m->s, n, 2 * w) > 0.009f * power) return T;
    }
    return 0;
}

enum { MO_SYNTH_TRACK = 2 }; /* Hybrid tracking with synth octave recovery. */
/* 0.25.0 SYNTH NOISE (px_global_t.nf): the guitar's own noise as m->fast reads it, 0 = not learned: everything as it was. MONO SYNTH's note starts MO_START
 * times over it and ends at MO_END times it, so steady noise neither plays a note nor holds one. The guitar's sound itself is not touched.
 * 0.27: compared at the input, where it was learned (mo_in, px_dsp.c), so a compressor or a boost in front does not lift the noise over it. Behind an effect
 * that plays on by itself (mo_late: DELAY, REVERB, FEEDBACK) it is compared with the synth's own input, as before */
#define MO_START 1.5f
#define MO_END 1.15f
static float mo_floor, mo_in;
static uint8_t mo_late;
static void mo_judge(px_mono *m, int hybrid)
{
    if (hybrid == MO_SYNTH_TRACK && !m->ok && (mo_late ? m->fast : mo_in) < MO_START * mo_floor) { m->cnt = 0; return; }
    /* One update per completed sweep. Keep a ~300 ms peak of the
     * filtered signal so gradual damping is visible across sweeps. */
    if (hybrid == MO_SYNTH_TRACK) {
        m->energy_hold *= 0.985f;
        if (m->e[160] > m->energy_hold) m->energy_hold = m->e[160];
    }
    /* The correlation in flight at the pick still describes the previous note.
     * Allow a fresh window before accepting a new synth attack. */
    if (m->attack_pending && m->since < 620) return;
    /* Recheck the common period without bias towards one of its partials. */
    const int pair = hybrid && m->hy_pick == MO_MAJOR_THIRD;
    if (pair) m->hy_pick = 0;
    float T = px_period(m->nc, MO_LMIN + 1, MO_LMAX, m->ok && m->since > 1544 && !pair ? m->T : 0.0f);
    if (hybrid) T = mo_hybrid(m, T);
    /* Give the ordinary tracker 25 ms before trying a weaker peak.
     * Also check a new bass candidate for a missing fundamental. Two
     * strings a fifth apart can otherwise sound an octave below both. */
    const int synth = hybrid == MO_SYNTH_TRACK && m->fast > 0.002f;
    const int overlap = synth && !m->ok && T <= 0 && m->since > 1102;
    if (overlap) T = mo_overlap(m);
    else if (synth && T > 60 && (!m->ok || T > 1.8f * m->T)) {
        const int n = (int)(2 * T + 0.5f);
        if (mo_energy(m->s, n, 2 * PI_F / T) < 0.004f * n * m->e[n]) {
            const float alt = mo_overlap(m);
            if (alt > 0 && alt < 0.6f * T) T = alt;
        }
    }
    if (T <= 0.0f) { m->cnt = 0; return; }
    const float r = m->T > 0.0f ? T / m->T : 0.0f;
    if (m->ok && r > 0.965f && r < 1.036f) {
        m->T += (T - m->T) * 0.6f; m->cnt = 0;
    } else {
        const float d = m->cand > 0.0f ? T / m->cand : 0.0f;
        m->cnt = d > 0.97f && d < 1.03f ? m->cnt + 1 : 1; m->cand = T;
        /* RANKED-UPDATES 40: a string touched over a node, or muted a little, can leave only an overtone of the note (2x to 5x its pitch) ringing, with no
         * new pick. That is no new note: following it played a beep. Hold the pitch while the overtone rings. */
        if (m->ok && m->since > 3528 && T < m->T) {
            const float k = m->T / T, ki = (float)(int)(k + 0.5f);
            if (ki >= 2.0f && ki <= 5.0f && px_abs(k - ki) < 0.04f * ki) {
                /* Require all five octave confirmations to stay strong. */
                if (hybrid != MO_SYNTH_TRACK || ki != 2 || m->harm || m->e[160] < 0.45f * m->energy_hold) {
                    m->harm = 1; m->cnt = 0; return;
                }
            }
        }
        /* Brief bursts of fret noise or a ringing open string can cross
         * several octaves without a pick. Keep picked changes responsive. */
        int need = overlap ? 3 : 2;
        if (m->ok && m->since > 3528) {
            if (r > 3.5f || r < 0.286f) need = 16;
            else if (r > 1.85f || r < 0.54f) need = 5;
        }
        if (m->cnt < need) return;
        m->T = T; m->cnt = 0;
    }
    /* Only a confirmed pitch can reopen the synth after a harmonic veto. */
    if (hybrid == MO_SYNTH_TRACK) m->harm = 0;
    m->inct = 0.25f / m->T;                            /* cycles a sample of the engine's */
    if (m->attack_pending) {
        m->attack_pending = 0;
        m->hit = 1.0f;
        if (m->glk > 0.003f) m->inc = m->inct;
    }
    if (!m->ok) { m->ok = 1; if (m->rest > 6615 || !m->played) m->inc = m->inct; m->played = 1; m->rest = 0; }
}
#if PX_MO_BITS
/* The tracker's lags, chosen on the signs alone (the idea of Cycfi Q's bitstream autocorrelation, MIT, Joel de Guzman; written for this tracker). Two stretches
 * of signs are compared 32 at a time; only the lags at and beside a peak of that score get the real correlation, the others read 0. The schedule does not know:
 * a skipped lag takes the credit it always took, so a sweep ends at the same sample. mo_chosen also computes what is missing round each real peak, so that a peak and its two neighbours, which is what px_period and mo_overlap read, are always the true values. */
#ifndef MO_BIT_MIN
#define MO_BIT_MIN (-0.10f)                            /* the lowest score, -1 .. 1, that counts as a peak */
#endif
#define MO_MARKED(m, l) ((m)->mark[(l) >> 5] >> ((l) & 31) & 1u)
#define MO_MARK(m, l) ((m)->mark[(l) >> 5] |= 1u << ((l) & 31))
/* The scores are spread over the sweep: a lag is chosen or not once the scores up to two lags above it are known, so mo_bits only keeps two lags ahead. (Scoring
 * all of them where the sweep starts cost the same but fell in one block: 5 to 10 points more at the peak on the pedal.) */
static inline __attribute__((always_inline)) void mo_bits(px_mono *m, int upto)
{
    const uint32_t *const b = m->bits;
    float p1 = m->bp1, p0 = m->bp0;                    /* the scores of the lags l - 1 and l - 2 */
    int l = m->bl;
    if (upto > MO_LMAX) upto = MO_LMAX;
    for (; l <= upto; l++) {
        const int win = l > MO_WIN ? l : MO_WIN, sh = l & 31;
        const uint32_t *q = b + (l >> 5);
        uint32_t sum = 0;                              /* four counts of a byte each: at most 6 words of 8, no overflow */
        for (int j = 0, left = win; left > 0; j++, left -= 32) {
            uint32_t v = q[j] >> sh;
            if (sh) v |= q[j + 1] << (32 - sh);
            v ^= b[j];
            if (left < 32) v &= (1u << left) - 1u;
            v -= (v >> 1) & 0x55555555u;               /* the bits set, summed in place (the core has no instruction for it) */
            v = (v & 0x33333333u) + ((v >> 2) & 0x33333333u);
            sum += (v + (v >> 4)) & 0x0F0F0F0Fu;
        }
        const uint32_t cnt = (sum * 0x01010101u) >> 24;
        /* a lag is a peak when neither neighbour differs in fewer places (as a share of its own window) */
        const float c = 1.0f - (float)(2u * cnt) * (win == MO_WIN ? 1.0f / MO_WIN : 1.0f / (float)win);
        if (p1 >= p0 && p1 >= c && p1 > MO_BIT_MIN) {
            if (l - 2 >= MO_LMIN) MO_MARK(m, l - 2);
            MO_MARK(m, l - 1); MO_MARK(m, l);
        }
        p0 = p1; p1 = c;
        if (l == MO_LMAX && p1 >= p0 && p1 > MO_BIT_MIN) { MO_MARK(m, MO_LMAX - 1); MO_MARK(m, MO_LMAX); }
    }
    m->bp1 = p1; m->bp0 = p0; m->bl = l;
}
#endif
static inline __attribute__((always_inline)) float mo_corr(const px_mono *m, int l)   /* the normalised correlation at the lag l */
{
    const int win = l > MO_WIN ? l : MO_WIN;
    const float *const a = m->s, *const b = m->s + l; float c = 0.0f;
    int i = 0;
    for (; i + 4 <= win; i += 4) c += a[i] * b[i] + a[i + 1] * b[i + 1] + a[i + 2] * b[i + 2] + a[i + 3] * b[i + 3];
    for (; i < win; i++) c += a[i] * b[i];
    return px_nsdf(c, m->e[win] + m->e[l + win] - m->e[l]);
}
#if PX_MO_BITS
#ifdef MO_BIT_STAT
static unsigned long mo_bit_lags, mo_bit_follow, mo_bit_sweeps;   /* (host measurements) */
#define MO_STAT(x) (x)++
#else
#define MO_STAT(x) ((void)0)
#endif
/* a chosen lag: its correlation; and while the last computed lag of a run is its highest, the run goes on, upwards with the next lag, downwards at once */
static inline __attribute__((always_inline)) void mo_chosen(px_mono *m, int l)
{
    m->nc[l] = mo_corr(m, l); MO_STAT(mo_bit_lags);
    if (l < MO_LMAX && !MO_MARKED(m, l + 1) && m->nc[l] > 0.2f && m->nc[l] >= m->nc[l - 1]) MO_MARK(m, l + 1);
    for (int j = l < MO_LMAX || MO_MARKED(m, l - 1) ? l - 1 : l;
         j > MO_LMIN && MO_MARKED(m, j) && !MO_MARKED(m, j - 1) && m->nc[j] > 0.2f && (j == MO_LMAX || m->nc[j] >= m->nc[j + 1]); j--) {
        m->nc[j - 1] = mo_corr(m, j - 1); MO_MARK(m, j - 1); MO_STAT(mo_bit_follow);
    }
}
#endif
/* one kept sample: the correlation goes on by MO_MACS products */
static __attribute__((noinline)) void mo_track(px_mono *m, float x, int hybrid)
{
    m->ring[m->w] = x; m->w = (m->w + 1) & (PX_MO_RING - 1);
    m->credit += MO_MACS;
    while (m->credit > 0) {
        if (m->lag > MO_LMAX) {                        /* a new look: the history, newest first, and its running energy */
            if (m->lag == MO_LMAX + 1 && m->e[1] >= 0.0f && m->looked) {
                mo_judge(m, hybrid);
            }
            float p = 0.0f; m->e[0] = 0.0f;
#if PX_MO_BITS
            for (int j = 0; j < 12; j++) {             /* and the signs: bit i of word j, sample 32 j + i is above zero */
                uint32_t b = 0;
                const int n = j < 11 ? 32 : 2 * MO_LMAX - 352;
                for (int i = 0; i < n; i++) {
                    const float v = m->ring[(m->w - 1 - 32 * j - i) & (PX_MO_RING - 1)];
                    m->s[32 * j + i] = v; p += v * v; m->e[32 * j + i + 1] = p; b |= (uint32_t)(v > 0.0f) << i;
                }
                m->bits[j] = b;
            }
            m->bits[12] = 0;
            for (int j = 0; j < 6; j++) m->mark[j] = 0;
            m->bl = MO_LMIN; m->bp0 = m->bp1 = -1.0f; MO_STAT(mo_bit_sweeps);
#else
            for (int i = 0; i < 2 * MO_LMAX; i++) { const float v = m->ring[(m->w - 1 - i) & (PX_MO_RING - 1)]; m->s[i] = v; p += v * v; m->e[i + 1] = p; }
#endif
            m->lag = MO_LMIN; m->looked = 1; m->credit -= 2 * MO_LMAX;
        }
        const int l = m->lag++;
#if PX_MO_BITS
        mo_bits(m, l + 2);
        if (MO_MARKED(m, l)) mo_chosen(m, l); else m->nc[l] = 0.0f;
#else
        m->nc[l] = mo_corr(m, l);
#endif
        m->credit -= l > MO_WIN ? l : MO_WIN;
    }
}
#if PX_WP4_ERB
/* 0.19.9: the tracker on two cores. Each lag's correlation reads the sweep's snapshot of the input (m->s, m->e) and writes its own m->nc[l], so a block's lags are
 * independent items (px_par.h); what the pick, the envelopes and the voice see of the tracker is mo_judge, called at the kept sample a sweep ends, and that stays
 * in the sample loop where it was. Per block, in the master: the filters and the ring, and the credit's schedule (which lag is worked on at which kept sample, and
 * where a new sweep starts: the plan); then the lags on both cores; then mo_run's loop, which takes the judge (and the new snapshot, kept apart until then:
 * the judge reads the old one) where mo_track used to be. Bit for bit the single-core loop (tests/engine/bs_par_test.c). A block with two sweep ends, or more
 * lags than the plan holds, takes the single-core loop. */
#define MO_PAR_ITEMS 128
typedef struct {
    int judge_k;                                       /* the sample a new sweep starts at, or -1 */
    int do_judge;                                      /* the sweep that ends there was a whole one */
    int nitems;
    int dec0;                                          /* m->dec when the block began: the kept samples are the k with (dec0 + k + 1) % 4 == 0 */
    uint8_t lag[MO_PAR_ITEMS], fresh[MO_PAR_ITEMS];    /* the lag, and 1: on the new sweep's snapshot */
} mo_plan;
typedef struct { const mo_plan *pl; float *s, *e, *nc, *s2, *e2, *nc2; } mo_pctx;
px_par_ad_t px_mo_ad = PX_PAR_AD(24u);
uint32_t px_mo_par_blocks;
static inline __attribute__((always_inline)) void mo_item(void *ctx, unsigned i, int helper)
{
    (void)helper;
    const mo_pctx *const x = ctx;
    const int l = x->pl->lag[i], win = l > MO_WIN ? l : MO_WIN, fresh = x->pl->fresh[i];
    const float *const s = fresh ? x->s2 : x->s, *const e = fresh ? x->e2 : x->e;
    float *const nc = fresh ? x->nc2 : x->nc;
    const float *const a = s, *const b = s + l; float c = 0.0f;
    int k = 0;
    for (; k + 4 <= win; k += 4) c += a[k] * b[k] + a[k + 1] * b[k + 1] + a[k + 2] * b[k + 2] + a[k + 3] * b[k + 3];
    for (; k < win; k++) c += a[k] * b[k];
    const float en = e[win] + e[l + win] - e[l];
    nc[l] = px_nsdf(c, en);
}
PX_PAR_RANGE(mo_range, mo_item)
/* at the kept sample a sweep ends: the judge, and the new sweep's snapshot and correlations in (what mo_track does there) */
static inline void mo_par_judge(px_mono *m, const mo_plan *pl, const mo_pctx *px, int hybrid)
{
    if (pl->do_judge) mo_judge(m, hybrid);
    memcpy(m->s, px->s2, sizeof m->s); memcpy(m->e, px->e2, sizeof m->e);
    for (int i = 0; i < pl->nitems; i++) if (pl->fresh[i]) m->nc[pl->lag[i]] = px->nc2[pl->lag[i]];
}
#endif
static inline float mo_saw(float p, float inc)         /* 1 .. -1 falling, its step rounded (polyBLEP) */
{
    float v = 1.0f - 2.0f * p;
    if (p < inc) { const float u = p / inc; v += u + u - u * u - 1.0f; }
    else if (p > 1.0f - inc) { const float u = (p - 1.0f) / inc; v += u * u + u + u + 1.0f; }
    return v;
}
static inline float mo_sq(float p, float inc, float width)   /* the difference of two saws: no DC */
{
    float q = p + width; if (q >= 1.0f) q -= 1.0f;
    return mo_saw(p, inc) - mo_saw(q, inc);
}
/* Trapezoidal four-pole low-pass, solving the resonance loop at this sample.
 * Continued fraction for tan(x) on the bounded cutoff range. */
static inline float mo_filter(float *z, float input, float fc, float res, float isr)
{
    const float x = PI_F * (fc < 9500.0f ? fc : 9500.0f) * isr, xx = x * x;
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
static inline float mo_soft(float x)
{
    const float t = x*x;
    return x * (135135 + t*(17325 + t*(378 + t))) / (135135 + t*(62370 + t*(3150 + 28*t)));
}

#if PX_WP4_ERB
#define MO_PLAN_ARG , const mo_plan *pl, mo_pctx *px
#else
#define MO_PLAN_ARG
#endif
static __attribute__((noinline)) void mo_run_t(px_mono *m, px_classic *c, float sr, float *restrict xb, int n, float strim MO_PLAN_ARG)
{
    const mo_voice *const v = &MO_V[m->voice];
    const float isr = 1.0f / sr, least = mo_late ? MO_END * mo_floor : mo_floor > 0.0f && mo_in <= MO_END * mo_floor ? 1e9f : 0.0f, shut = least > 1.5e-3f ? least : 1.5e-3f;
#if PX_MO_PHASOR
#define MO_TURN(i) { const float s_ = c->ph[i][0], c_ = c->ph[i][1]; c->ph[i][0] = s_*c->rot[i][1] + c_*c->rot[i][0]; c->ph[i][1] = c_*c->rot[i][1] - s_*c->rot[i][0]; }
#endif
    for (int k = 0; k < n; k++) {
        const float x = xb[k], a = px_abs(x);
#if PX_WP4_ERB
        if (pl) {                                      /* the tracker's lags are done (mo_run_par): only the judge and the new snapshot are left to do here */
            if (k == pl->judge_k) mo_par_judge(m, pl, px, MO_SYNTH_TRACK);
        } else
#endif
        {
        const float d = bq_run(&m->dl[1], bq_run(&m->dl[0], bq_run(&m->hp, x)));
        if (++m->dec >= 4) { m->dec = 0; mo_track(m, d, MO_SYNTH_TRACK); }
        }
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
        const int open = m->fast > shut && m->fast > 0.08f * m->peak;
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
#if PX_MO_PHASOR
            c->scoop = 1;
#endif
        }
        if (m->env < 0.0003f) c->active = 0;
        c->prev = m->hit > 0.985f;
        if (c->age < 1.0f) c->age += isr;
        c->rise *= c->decay;
        c->contour += (c->rise - c->contour) * c->attack_k;
        c->slow += 0.38f * isr;
        if (c->slow >= 1) c->slow -= 1;
#if PX_MO_PHASOR
        /* a rotation a sample in place of a sine; exact every 128 samples of the voice's own count, so the caller's block size does not change the sound */
        if (!c->turns) {
            if (m->voice != 2 && m->voice != 3) px_sincosf(2 * PI_F * m->lfo, &c->ph[0][0], &c->ph[0][1]);
            if (m->voice == 2 || m->voice == 4) px_sincosf(2 * PI_F * c->slow, &c->ph[1][0], &c->ph[1][1]);
            if (m->voice == 4) px_sincosf(2 * PI_F * (c->slow*15 + m->lfo), &c->ph[2][0], &c->ph[2][1]);
            if (c->scoop < 1e-9f) c->scoop = 0;
        }
        else if (m->voice < 2) MO_TURN(0)
        else if (m->voice == 2) MO_TURN(1)
        else if (m->voice == 4) { MO_TURN(0) MO_TURN(1) MO_TURN(2) }
        c->turns = (c->turns + 1) & 127;
        c->scoop *= c->scoop_k;
#define MO_VIB   c->ph[0][0]
#define MO_SLOW  c->ph[1][0]
#define MO_SLOW3 (c->ph[1][0]*(3 - 4*c->ph[1][0]*c->ph[1][0]))  /* sin 3a */
#define MO_FAST  c->ph[2][0]
#define MO_SCOOP c->scoop
#else
#define MO_VIB   sinf(turn*m->lfo)
#define MO_SLOW  sinf(turn*c->slow)
#define MO_SLOW3 sinf(turn*c->slow*3)
#define MO_FAST  sinf(turn*(c->slow*15 + m->lfo))
#define MO_SCOOP expf(-c->age/0.022f)
#endif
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
        const float hz = m->inc * sr, turn = 2 * PI_F;
        const float late = c->age < 0.14f ? 0 : c->age > 0.39f ? 1 : (c->age - 0.14f) * 4;
        const int voice = m->voice;
        const float vibr = voice == 2 || voice == 3 || late == 0 ? 0 : MO_VIB * late;   /* (no sine while its depth is 0: the first 140 ms) */
        float pitch = m->inc;
        if (voice == 4) {
            pitch *= 1 + 0.0048f*vibr + 0.0015f*MO_SLOW
                     + 0.00065f*MO_FAST - 0.008f*MO_SCOOP;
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
            o = mo_soft(1.4f * (0.79f*mo_saw(p, pitch) + 0.52f*mo_saw(m->p2, inc2)));
            fc = (560 + 2.4f*hz) * expf(ln2*(0.35f*vel + 1.65f*c->contour));
            res = 1.13f;
        } else if (voice == 1) {                     /* SQUARE: one oscillator and a quiet divider */
            o = 0.72f * mo_sq(p, pitch, 0.5f);
            fc = (410 + 1.9f*hz) * expf(ln2*(0.4f*vel + 2.15f*c->contour));
            res = 1.55f;
        } else if (voice == 2) {                     /* PULSE: triangular width sweep */
            const float width = 0.155f + 0.295f*(1 - px_abs(2*m->pwm - 1));
            o = 0.80f * mo_sq(p, pitch, width);
            fc = (850 + 2.7f*hz) * expf(ln2*(0.27f*vel + 1.1f*c->contour));
            res = 0.76f;
        } else if (voice == 3) {                     /* BASS: locked saw and square */
            o = mo_soft(1.85f * (0.72f*mo_saw(p, pitch) + 0.46f*mo_sq(p, pitch, 0.5f)));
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
            float s1, c1; px_sincosf(theta, &s1, &c1);
            const float s2 = 2*s1*c1, c2 = c1*c1 - s1*s1;
            const float s3 = s2*c1 + c2*s1, c3 = c2*c1 - s2*s1;
            const float s4 = 2*s2*c2, c4 = c2*c2 - s2*s2;
            const float s5 = s4*c1 + c4*s1;
            o = 0.83f*s1 + (0.12f + 0.14f*c->timbre)*(s2*0.961055438f + c2*0.276355649f)
              + (0.085f + 0.08f*c->rise)*(s3*0.904751663f + c3*-0.425939465f) + 0.052f*(s4*0.955336489f + c4*0.295520207f)
              + 0.023f*s5 + (m->cut > 1.0f ? 1.0f / (1.0f + 0.1f*(m->cut - 1.0f)) : 1.0f) * (0.095f + 0.37f*c->rise)*(c->hiss - c->air);   /* 0.19: the breath eases off as TONE opens the filter (-6 dB at TONE 100): it was overpowering there */            o *= 1 + 0.021f*vibr + 0.013f*MO_SLOW3;
            fc = 2450 + 2*hz + 1050*c->rise;
            res = 0.18f;
        }
        if (m->sub > 0) o += m->sub * mo_sq(sub, pitch*0.5f, 0.5f);
        float y = mo_filter(c->z, o, fc*m->cut, res, isr);
        if (voice == 2) {
            const float dry = y;
            const float lag = sr*(0.011f + 0.0018f*MO_SLOW);
            const int dly = (int)lag;
            if (c->valid > dly) {
                int tap = c->write - dly;
                if (tap < 0) tap += PX_MO_CHORUS;
                const int prev = tap ? tap-1 : PX_MO_CHORUS-1;
                const float wet = c->chorus[tap] + (lag-dly)*(c->chorus[prev]-c->chorus[tap]);
                y = 0.84f*y + 0.16f*wet;
            } else y *= 0.84f;
            c->chorus[c->write] = dry;
            if (++c->write == PX_MO_CHORUS) c->write = 0;
            if (c->valid < PX_MO_CHORUS) c->valid++;
        }
        c->dc += 0.001f*(y - c->dc);
        c->amp += (m->env - c->amp) * (voice == 4 ? (c->amp < m->env ? 0.003f : 0.0016f) : 0.09f);
        m->lvl += (m->lvl_t - m->lvl)*0.003f;
        xb[k] = (y - c->dc)*c->amp*v->gain*m->lvl*strim;
    }
}

#if PX_WP4_ERB
/* the plan and the lags of one block (the filters and the ring included: the caller's loop does not run them); 0 if the single-core loop must take it (nothing is
 * touched then). The caller's loop then does, at the kept samples, mo_par_judge at pl->judge_k where it called mo_track. */
static __attribute__((noinline)) const mo_plan *mo_par_begin(px_mono *m, float *restrict xb, int n, mo_pctx *pxo)
{
    if (PX_MO_BITS || !px_wp4_on || n <= 0 || n > PX_MAX_BLOCK) return 0;   /* (what the one-bit choice leaves is too little to share) */
    {                                                  /* a dry run of the schedule: at most one new sweep, and the lags fit */
        int lag = m->lag, credit = m->credit, dec = m->dec, bounds = 0, items = 0;
        for (int k = 0; k < n; k++) {
            if (++dec < 4) continue;
            dec = 0; credit += MO_MACS;
            while (credit > 0) {
                if (lag > MO_LMAX) { bounds++; lag = MO_LMIN; credit -= 2 * MO_LMAX; }
                const int l = lag++;
                credit -= l > MO_WIN ? l : MO_WIN; items++;
            }
        }
        if (bounds > 1 || items > MO_PAR_ITEMS) return 0;
    }
    static mo_plan pl;
    float *const sc = &px_wp4_job.bst[0][0][0];        /* the new sweep's snapshot and correlations, until the judge has read the old ones */
    mo_pctx px = { &pl, m->s, m->e, m->nc, sc, sc + 368, sc + 368 + 369 };
    *pxo = px;
    pl.dec0 = m->dec; pl.judge_k = -1; pl.do_judge = 0; pl.nitems = 0;
    for (int k = 0; k < n; k++) {
        const float d = bq_run(&m->dl[1], bq_run(&m->dl[0], bq_run(&m->hp, xb[k])));
        if (++m->dec < 4) continue;
        m->dec = 0;
        m->ring[m->w] = d; m->w = (m->w + 1) & (PX_MO_RING - 1);
        m->credit += MO_MACS;
        while (m->credit > 0) {
            if (m->lag > MO_LMAX) {                    /* a new look: the history, newest first, and its running energy */
                pl.do_judge = m->lag == MO_LMAX + 1 && m->e[1] >= 0.0f && m->looked;
                pl.judge_k = k;
                float p = 0.0f; px.e2[0] = 0.0f;
                for (int i = 0; i < 2 * MO_LMAX; i++) { const float v = m->ring[(m->w - 1 - i) & (PX_MO_RING - 1)]; px.s2[i] = v; p += v * v; px.e2[i + 1] = p; }
                m->lag = MO_LMIN; m->looked = 1; m->credit -= 2 * MO_LMAX;
            }
            const int l = m->lag++, win = l > MO_WIN ? l : MO_WIN;
            pl.lag[pl.nitems] = (uint8_t)l; pl.fresh[pl.nitems] = pl.judge_k >= 0; pl.nitems++;
            m->credit -= win;
        }
    }
    const unsigned nb = (unsigned)pl.nitems, mm = px_par_split(&px_mo_ad, nb);
    px_par_pass(mo_range, &px, nb, mm, &px_mo_ad);
    px_par_adapt(&px_mo_ad, nb, mm);
    px_mo_par_blocks++;
    return &pl;
}
static inline int mo_run_par(px_mono *m, px_classic *c, float sr, float *restrict xb, int n, float strim)
{
    mo_pctx px; const mo_plan *pl = mo_par_begin(m, xb, n, &px);
    if (!pl) return 0;
    mo_run_t(m, c, sr, xb, n, strim, pl, &px);
    return 1;
}
static inline void mo_run(px_mono *m, px_classic *c, float sr, float *restrict xb, int n, float strim)
{
    if (mo_run_par(m, c, sr, xb, n, strim)) return;
    mo_run_t(m, c, sr, xb, n, strim, 0, 0);
}
#else
static inline void mo_run(px_mono *m, px_classic *c, float sr, float *restrict xb, int n, float strim) { mo_run_t(m, c, sr, xb, n, strim); }
#endif
