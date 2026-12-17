/* OpenPocket — guitar sound engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * px_mono.h — SYNTH MONO SYNTH: one-note synthesizer that plays the guitar's note with oscillators of its own (it replaces SQ BRASS, SQ BASS, SQ FLUTE and
 * SQUARE SYNTH, whose wave was the string's own flips). Included by px_dsp.c.
 *   TRACKER   the guitar low-passed and kept at a quarter of the rate; every ~5 ms the normalised correlation (McLeod) of the last 11 ms or a period with the
 *             history at every lag of 7 .. 184 samples (1.5 kHz .. 60 Hz); the first peak near the highest is the period, read again at its multiples for a finer
 *             value. The work is spread evenly: a fixed number of products a sample. A new pitch is taken when two looks agree, an octave jump without a pick
 *             only after four; what does not look like one note (a chord, a scrape) leaves the pitch where it was. From a rest the voice waits for its pitch
 *   VOICE     LEAD two detuned saws, SQUARE two detuned squares, PULSE one whose width moves, BASS a saw and a square an octave down, FLUTE sines, a breath
 *             and a vibrato that comes in late; then SUB (an octave below) and a resonant four-pole low-pass that follows the note and that the pick plucks open
 */
#define MO_LMIN 7
#define MO_LMAX 184
#define MO_WIN 120
#define MO_MACS 460                                    /* products for each sample kept (four of the engine's) */
typedef struct { float det, cut, damp, pluck, touch, vib, gain; } mo_voice;
static const mo_voice MO_V[5] = {
    {1.0052f, 1.0f, 0.75f, 5.0f, 2.5f, 0.0025f, 0.50f},   /* LEAD */
    {1.0035f, 1.0f, 0.85f, 5.0f, 3.0f, 0.0020f, 0.43f},   /* SQUARE */
    {1.0000f, 1.0f, 0.75f, 4.0f, 3.0f, 0.0020f, 0.35f},   /* PULSE */
    {0.5000f, 0.6f, 0.60f, 9.0f, 3.0f, 0.0f,    0.41f},   /* BASS */
    {1.0000f, 2.0f, 1.40f, 0.0f, 3.0f, 0.0050f, 0.37f},   /* FLUTE */
};
static void mo_set(px_mono *m, float sr, const uint8_t *q)   /* VOICE, TONE, SUB, GLIDE, LEVEL */
{
    const float k1 = f01(q[1]), k3 = f01(q[3]), k4 = f01(q[4]);
    m->voice = (uint8_t)((q[0] > 100 ? 100 : q[0]) * 5 / 101);
    m->cut = 60.0f * powf(130.0f, k1);
    m->sub = f01(q[2]);
    m->glk = onepole_k(sr, 0.0025f + 0.14f * k3 * k3);
    m->lvl_t = k4 < 0.5f ? 4.0f * k4 * k4 : db2lin(12.0f * (k4 - 0.5f));
    if (m->since == 0) {                               /* from silence */
        bq_lowpass(&m->dl[0], sr, 1500.0f, 0.5412f); bq_lowpass(&m->dl[1], sr, 1500.0f, 1.3066f); bq_highpass(&m->hp, sr, 55.0f, 0.7071f);
        m->inc = m->inct = 110.0f / sr; m->lvl = m->lvl_t; m->since = 1 << 20; m->noise = 1; m->lag = MO_LMAX + 1;
        m->krel = onepole_k(sr, 0.12f);
    }
}
/* the period from the finished correlation, in kept samples; 0: not one note */
static float mo_period(px_mono *m, float was)
{
    const float *c = m->nc;
    float top = 0.0f;
    for (int l = MO_LMIN + 1; l < MO_LMAX; l++) if (c[l] > top) top = c[l];
    if (top < 0.80f) return 0.0f;
    int at = 0;
    for (int l = MO_LMIN + 1; l < MO_LMAX; l++) {
        if (!(c[l] >= c[l - 1] && c[l] > c[l + 1])) continue;
        const float d = (float)l - was;                /* the note that sounds keeps its place a little more easily than another takes it */
        if (c[l] >= (d * d < 0.0016f * was * was + 1.0f ? 0.86f : 0.93f) * top) { at = l; break; }
    }
    if (!at) return 0.0f;
    float T = 0.0f;
    for (int k = 1; k <= 16; k++) {                    /* the same peak k periods back: k times finer */
        const float want = k == 1 ? (float)at : T * (float)k;
        int l = (int)(want + 0.5f);
        if (l >= MO_LMAX - 1) break;
        if (k > 1) { if (c[l + 1] > c[l]) l++; else if (c[l - 1] > c[l]) l--; }
        const float y0 = c[l - 1], y1 = c[l], y2 = c[l + 1], den = y0 - 2.0f * y1 + y2;
        if (y1 < 0.9f * c[at] || y1 < y0 || y1 < y2 || den > -1e-9f) break;
        T = ((float)l + 0.5f * (y0 - y2) / den) / (float)k;
    }
    return T > 0.0f ? T : (float)at;
}
static void mo_judge(px_mono *m)
{
    const float T = mo_period(m, m->T);
    if (T <= 0.0f) { m->cnt = 0; return; }
    const float r = m->T > 0.0f ? T / m->T : 0.0f;
    if (m->ok && r > 0.965f && r < 1.036f) { m->T += (T - m->T) * 0.6f; m->cnt = 0; }
    else {
        const float d = m->cand > 0.0f ? T / m->cand : 0.0f;
        m->cnt = d > 0.97f && d < 1.03f ? m->cnt + 1 : 1; m->cand = T;
        const int oct = (r > 1.9f && r < 2.1f) || (r > 0.48f && r < 0.52f) || (r > 2.9f && r < 3.1f) || (r > 0.32f && r < 0.35f);
        if (m->cnt < (m->ok && oct && m->since > 3528 ? 4 : 2)) return;
        m->T = T; m->cnt = 0;
    }
    m->inct = 0.25f / m->T;                            /* cycles a sample of the engine's */
    if (!m->ok) { m->ok = 1; if (m->rest > 6615 || !m->played) m->inc = m->inct; m->played = 1; m->rest = 0; }
}
/* one kept sample: the correlation goes on by MO_MACS products */
static __attribute__((noinline)) void mo_track(px_mono *m, float x)
{
    m->ring[m->w] = x; m->w = (m->w + 1) & (PX_MO_RING - 1);
    m->credit += MO_MACS;
    while (m->credit > 0) {
        if (m->lag > MO_LMAX) {                        /* a new look: the history, newest first, and its running energy */
            if (m->lag == MO_LMAX + 1 && m->e[1] >= 0.0f && m->looked) mo_judge(m);
            float p = 0.0f; m->e[0] = 0.0f;
            for (int i = 0; i < 2 * MO_LMAX; i++) { const float v = m->ring[(m->w - 1 - i) & (PX_MO_RING - 1)]; m->s[i] = v; p += v * v; m->e[i + 1] = p; }
            m->lag = MO_LMIN; m->looked = 1; m->credit -= 2 * MO_LMAX;
        }
        const int l = m->lag++, win = l > MO_WIN ? l : MO_WIN;
        const float *const a = m->s, *const b = m->s + l; float c = 0.0f;
        int i = 0;
        for (; i + 4 <= win; i += 4) c += a[i] * b[i] + a[i + 1] * b[i + 1] + a[i + 2] * b[i + 2] + a[i + 3] * b[i + 3];
        for (; i < win; i++) c += a[i] * b[i];
        const float en = m->e[win] + m->e[l + win] - m->e[l];
        m->nc[l] = en > 1e-7f ? 2.0f * c / en : 0.0f;
        m->credit -= win;
    }
}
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
static __attribute__((noinline)) void mo_run(px_mono *m, float sr, float *restrict xb, int n, float strim)
{
    const mo_voice *const v = &MO_V[m->voice];
    const float isr = 1.0f / sr;
    for (int k = 0; k < n; k++) {
        const float x = xb[k], a = px_abs(x);
        const float d = bq_run(&m->dl[1], bq_run(&m->dl[0], bq_run(&m->hp, x)));
        if (++m->dec >= 4) { m->dec = 0; mo_track(m, d); }
        /* the guitar's envelopes and the pick (px_banksyn.h's) */
        m->fast += (a - m->fast) * 0.0224f;
        m->peak = m->fast > m->peak ? m->fast : m->peak * 0.99995f;
        m->pk = a > m->pk ? a : m->pk * 0.9995f;
        m->slow += (m->pk - m->slow) * 0.0011f;
        if (m->pk < 1.3f * m->slow || m->pk < 1e-3f) m->arm = 1;
        if (m->arm && m->pk > 1.8f * m->slow && m->pk > 2e-3f && m->since > 2646) { m->since = 1; m->hit = 1.0f; m->arm = 0; }
        if (m->since < (1 << 20)) m->since++;
        const int open = m->fast > 1.5e-3f && m->fast > 0.08f * m->peak;
        if (!open) { if (m->rest < (1 << 20)) m->rest++; if (m->rest > 882 && m->ok) { m->ok = 0; m->cnt = 0; m->cand = 0.0f; } }
        else if (m->ok) m->rest = 0;
        float lv = 6.0f * m->pk * 0.6f; lv = open && m->ok ? lv / (1.0f + lv) : 0.0f;
        m->env += (lv - m->env) * (lv > m->env ? 0.012f : lv > 0.0f ? 0.0025f : m->krel * 4.0f);
        m->hit *= 0.9997f;
        m->inc += (m->inct - m->inc) * m->glk;
        m->lfo += 5.3f * isr; if (m->lfo >= 1.0f) m->lfo -= 1.0f;
        m->pwm += 0.7f * isr; if (m->pwm >= 1.0f) m->pwm -= 1.0f;
        const float late = m->since > 15000 ? (m->since > 37000 ? 1.0f : (float)(m->since - 15000) * (1.0f / 22000.0f)) : 0.0f;
        float inc = m->inc * (1.0f + v->vib * late * lfo_sin(m->lfo));
        if (m->voice == 3) inc *= 0.5f;                /* BASS: an octave down */
        const float inc2 = m->voice == 3 ? inc : inc * v->det;
        m->p1 += inc; if (m->p1 >= 1.0f) { m->p1 -= 1.0f; m->half ^= 1; }
        m->p2 += inc2; if (m->p2 >= 1.0f) m->p2 -= 1.0f;
        const float ph = 0.5f * (m->p1 + (float)m->half), hi = 0.5f * inc;   /* the octave below, locked to the first oscillator */
        float o, sub;
        if (m->voice == 4) {
            const float q2 = 2.0f * m->p1 - (float)(int)(2.0f * m->p1), q3 = 3.0f * m->p1 - (float)(int)(3.0f * m->p1);
            m->noise = m->noise * 1664525u + 1013904223u;
            m->nlp += ((float)(int32_t)m->noise * (1.0f / 2147483648.0f) - m->nlp) * 0.5f; m->nhp += (m->nlp - m->nhp) * 0.2f;
            o = 0.75f * lfo_sin(m->p1) + 0.30f * lfo_sin(q2) + 0.10f * lfo_sin(q3) + (m->nlp - m->nhp) * (0.015f + 0.10f * m->hit);
            sub = lfo_sin(ph);
        } else {
            o = m->voice == 0 ? 0.5f * (mo_saw(m->p1, inc) + mo_saw(m->p2, inc2))
              : m->voice == 1 ? 0.35f * (mo_sq(m->p1, inc, 0.5f) + mo_sq(m->p2, inc2, 0.5f))
              : m->voice == 2 ? 0.7f * mo_sq(m->p1, inc, 0.28f + 0.20f * lfo_sin(m->pwm))
              : 0.6f * mo_saw(m->p1, inc) + 0.25f * mo_sq(m->p1, inc, 0.5f);
            sub = m->sub > 0.0f ? 0.55f * mo_sq(ph, hi, 0.5f) : 0.0f;
        }
        o += m->sub * sub;
        /* the filter: TONE, with the note, plucked open and opened by the level */
        float c = (m->cut * v->cut + 0.6f * m->inc * sr) * (1.0f + v->pluck * m->hit + v->touch * m->env);
        if (c > 11000.0f) c = 11000.0f;
        const float w = PI_F * c * 0.5f * isr, f = 2.0f * w * (1.0f - w * w * (1.0f / 6.0f));
        for (int r = 0; r < 2; r++) { const float hp = o - m->lo - v->damp * m->bp; m->bp += f * hp; m->lo += f * m->bp;
                                      const float h2 = m->lo - m->lo2 - 1.3f * m->bp2; m->bp2 += f * h2; m->lo2 += f * m->bp2; }
        m->lvl += (m->lvl_t - m->lvl) * 0.003f;
        xb[k] = m->lo2 * m->env * m->lvl * v->gain * strim;
    }
}
