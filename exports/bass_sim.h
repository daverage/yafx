/* OpenPocket Bass Sim — standalone C99, link with -lm
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Snapshot of 49a26ee, engine/px_dsp and px_bsim, px_acsim, wp10/px_tdshift.
 * Keep one instance per stream. Normalized mono floats, 44100 or 48000 Hz.
 *   static op_bass_sim fx;
 *   op_bass_sim_init(&fx, 44100.0f);  // once, or to reset
 *   op_bass_sim_set(&fx, 0, 100, 50, 50, 50);  // optional, defaults shown
 *   op_bass_sim_process(&fx, samples, count);  // in place
 * Controls are 0..100. Apply edits between blocks.
 * Model (Jazz 0, Vintage 50, Flats 100), tone, attack, sustain, level.
 */
#ifndef OPENPOCKET_BASS_SIM_H
#define OPENPOCKET_BASS_SIM_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define opb_PI_F 3.14159265f
static inline float opb_px_abs(float x) { return x < 0.0f ? -x : x; }
static inline float opb_f01(uint8_t v) { return (float)(v > 100 ? 100 : v) * 0.01f; }
static inline float opb_db2lin(float db) { return powf(10.0f, db / 20.0f); }
static float opb_onepole_k(float sr, float sec) { return 1.0f - expf(-1.0f / (sec * sr)); }
typedef struct { float b0, b1, b2, a1, a2, z1, z2; } opb_px_bq;
/* BASS SIM (PITCH, engine/opb_px_bsim.h): the bass's EQ and tone control, the pick's top, sustain */
typedef struct {
    opb_px_bq eq[4], eq_t[4], lo, hp;                        /* the MODEL's three filters and TONE, where they glide to; the split for the top */
    float lvl, lvl_t, atk, sus;
    float ef, lt, tr, pk, su, hd;                      /* the level and its slow copy (log2), the pick, the note's peak, sustain's gain, the top's loss */
    float gl, gh, dl, dh;                              /* the lows' and the top's gain, and their steps */
    float kef, klt, ktu, ktd, ksu, ksd, khd, kl, pd;
    float eh, nf, ho, knf, kho, khc;                   /* over 2 kHz before the EQ: its level, the noise's (log2), how far the top is closed */
    float shelf_z, shelf_k, shelf_min, shelf_max;       /* one-pole shelf state and frequency range */
    float cut_max, cut, dcut;                          /* fraction of highs removed and its per-sample step */
    int cr, left, glide;
} opb_px_bg;
static inline float opb_bq_run(opb_px_bq *b, float x)
{
    float y = b->b0 * x + b->z1;
    b->z1 = b->b1 * x - b->a1 * y + b->z2;
    b->z2 = b->b2 * x - b->a2 * y;
    return y;
}
static void opb_bq_block2(opb_px_bq *p, opb_px_bq *q, float *b, int n)
{
    if (n <= 0) return;
    const float pb0 = p->b0, pb1 = p->b1, pb2 = p->b2, pa1 = p->a1, pa2 = p->a2;
    const float qb0 = q->b0, qb1 = q->b1, qb2 = q->b2, qa1 = q->a1, qa2 = q->a2;
    float pz1 = p->z1, pz2 = p->z2, qz1 = q->z1, qz2 = q->z2;
    float x = b[0], pend = pb0 * x + pz1;
    pz1 = pb1 * x - pa1 * pend + pz2;
    pz2 = pb2 * x - pa2 * pend;
    for (int k = 1; k < n; k++) {
        const float xp = b[k], yp = pb0 * xp + pz1;
        pz1 = pb1 * xp - pa1 * yp + pz2;
        pz2 = pb2 * xp - pa2 * yp;
        const float u = pend, yq = qb0 * u + qz1;
        qz1 = qb1 * u - qa1 * yq + qz2;
        qz2 = qb2 * u - qa2 * yq;
        b[k - 1] = yq;
        pend = yp;
    }
    {
        const float u = pend, yq = qb0 * u + qz1;
        qz1 = qb1 * u - qa1 * yq + qz2;
        qz2 = qb2 * u - qa2 * yq;
        b[n - 1] = yq;
    }
    p->z1 = pz1; p->z2 = pz2; q->z1 = qz1; q->z2 = qz2;
}
static void opb_bq_set(opb_px_bq *b, float b0, float b1, float b2, float a0, float a1, float a2)
{
    float z1 = b->z1, z2 = b->z2;                      /* keep state: no click on change */
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0; b->a1 = a1 / a0; b->a2 = a2 / a0;
    b->z1 = z1; b->z2 = z2;
}
/* Normalized biquad denominators have a convex stability region. Keep
 * the filter memories while moving their coefficients along this line. */
static inline void opb_bq_glide(opb_px_bq *b, const opb_px_bq *target, float k)
{
    if (k == 1.0f) {
        opb_bq_set(b, target->b0, target->b1, target->b2, 1.0f, target->a1, target->a2);
        return;
    }
    b->b0 += (target->b0 - b->b0) * k;
    b->b1 += (target->b1 - b->b1) * k;
    b->b2 += (target->b2 - b->b2) * k;
    b->a1 += (target->a1 - b->a1) * k;
    b->a2 += (target->a2 - b->a2) * k;
}
static float opb_clampf_hz(float fs, float f) { if (f > fs * 0.45f) f = fs * 0.45f; if (f < 5.0f) f = 5.0f; return f; }
static void opb_bq_lowpass(opb_px_bq *b, float fs, float f, float q)
{
    f = opb_clampf_hz(fs, f);
    float w = 2.0f * opb_PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    opb_bq_set(b, (1 - c) * 0.5f, 1 - c, (1 - c) * 0.5f, 1 + al, -2 * c, 1 - al);
}
static void opb_bq_highpass(opb_px_bq *b, float fs, float f, float q)
{
    f = opb_clampf_hz(fs, f);
    float w = 2.0f * opb_PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    opb_bq_set(b, (1 + c) * 0.5f, -(1 + c), (1 + c) * 0.5f, 1 + al, -2 * c, 1 - al);
}
static void opb_bq_peak(opb_px_bq *b, float fs, float f, float q, float db)
{
    f = opb_clampf_hz(fs, f);
    float A = powf(10.0f, db / 40.0f);
    float w = 2.0f * opb_PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    opb_bq_set(b, 1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
static void opb_bq_highshelf(opb_px_bq *b, float fs, float f, float db)
{
    f = opb_clampf_hz(fs, f);
    float A = powf(10.0f, db / 40.0f);
    float w = 2.0f * opb_PI_F * f / fs, c = cosf(w), s = sinf(w);
    float al = s / 2.0f * 1.4142135f, ap = A + 1, am = A - 1, tsa = 2.0f * sqrtf(A) * al;
    opb_bq_set(b, A * (ap + am * c + tsa), -2 * A * (am + ap * c), A * (ap + am * c - tsa),
           ap - am * c + tsa, 2 * (am - ap * c), ap - am * c - tsa);
}
static inline int opb_as_pick3(float v) { return v < 0.335f ? 0 : v < 0.665f ? 1 : 2; }   /* a 0..1 setting as one of three (as the RANGEMASTER's PICKUP) */

/* log2 and 2^x, cheap (no division, no libm): a few hundredths of a dB, plenty for the envelopes */
static inline float opb_as_log2(float x)
{
    union { float f; uint32_t u; } v = { .f = x };
    const float e = (float)((int)(v.u >> 23) - 127);
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;
    const float m = v.f - 1.0f;
    return e + m * (1.3465553f - 0.3465553f * m);
}
static inline float opb_as_exp2(float y)                   /* y in -126..0 */
{
    int i = (int)y; if ((float)i > y) i--;
    const float f = y - (float)i;
    union { float f; uint32_t u; } v = { .f = 1.0f + f * (0.6565f + 0.3435f * f) };
    v.u += (uint32_t)i << 23;
    return v.f;
}
/* OpenPocket — guitar sound engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * opb_px_bsim.h — PITCH BASS SIM: a guitar as an electric bass. Included by opb_px_dsp.c after opb_px_acsim.h (opb_as_log2, opb_as_exp2, opb_as_pick3).
 * PITCH SHIFT's time-domain shifter takes the whole signal an octave down (chords too, the attack not delayed), then:
 *
 *   1 EQ       what is left between an octave-down guitar and a real bass: two peaks and a high shelf per MODEL, fitted (about 1 dB rms,
 *              80 Hz .. 5 kHz, third octaves) to public-domain recordings of single notes against the bundled guitar loops an octave down:
 *              JAZZ a Squier Jazz with roundwounds, VINTAGE the neck pickup of an older bass, FLATS one note of a bass with flatwounds (a voicing
 *              more than a measurement). JAZZ's top is capped at +20 dB: the recordings wanted more, but a guitar has only hiss to give up there
 *   2 TONE     the bass's tone control: a low-pass, 100 fully open .. 0 at 300 Hz
 *   3 ATTACK   the top (over 1 kHz) at the moment of the pick: 50 as played, 0 soft fingers, 100 a hard pick
 *   4 SUSTAIN  gives back part of what the note has lost since it was struck, up to 12 dB, slowly; a new note starts afresh, and a string that is
 *              stopped (20 dB down and falling) or too quiet to be playing gets nothing, so it does not pump the noise up
 *              (the gains below are the fit's, moved so that the three models are as loud as the guitar on the bundled loops, all at their defaults)
 *   5 HISS     the models lift the top by up to 20 dB, which after the pick is mostly the guitar's hiss: SUSTAIN leaves the top alone, and the top is
 *              closed (up to 24 dB) once what is over 2 kHz before the EQ comes down to the noise. The noise is learnt while nothing is played, and
 *              never taken as under -96 dBFS (a gate in front hides it between notes)
 *              While harmonics keep that gate open, a gentle shelf follows the proportion of highs in the shifted
 *              signal, easing off for the pick. No pitch estimate, lookahead or assumption about tuning.
 *              The top dies away a little sooner than the rest, as a bass string's does, and closes when the string is silent.
 */
typedef struct { float g, f1, q1, db1, f2, q2, db2, fs, dbs; } opb_bg_model;
static const opb_bg_model opb_BG_MODEL[3] = {
    {-0.52f, 767.0f, 1.05f,  4.31f, 3690.0f, 0.72f, 10.00f, 2038.0f, 11.13f},   /* JAZZ */
    {-5.84f, 546.0f, 0.40f, 12.00f, 1401.0f, 1.80f, -3.18f,  900.0f,  5.41f},   /* VINTAGE */
    { 3.32f, 913.0f, 0.40f, -12.0f, 2285.0f, 0.78f, -12.0f,  900.0f, -8.78f},   /* FLATS */
};
#define opb_BG_CR 32                                        /* samples between two looks at the levels */
#define opb_BG_GL 8                                         /* and between two steps of a filter that glides */
#define opb_BG_PK_MIN -9.0f                                 /* log2: a note's peak is never taken as under -54 dBFS */

#define opb_BG_NF_MIN -16.0f                                /* log2: the noise over 2 kHz is never taken as under this, nor over: */
#define opb_BG_NF_MAX -12.0f

static inline float opb_bg_clip01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
static void opb_bg_set(opb_px_bg *b, float sr, const uint8_t *q)
{
    const opb_bg_model *m = &opb_BG_MODEL[opb_as_pick3(opb_f01(q[0]))];
    const float a = 2.0f * opb_f01(q[2]) - 1.0f;
    opb_bq_peak(&b->eq_t[0], sr, m->f1, m->q1, m->db1);
    opb_bq_peak(&b->eq_t[1], sr, m->f2, m->q2, m->db2);
    opb_bq_highshelf(&b->eq_t[2], sr, m->fs, m->dbs);
    opb_bq_lowpass(&b->eq_t[3], sr, 300.0f * powf(40.0f, opb_f01(q[1])), 0.7071f);
    b->atk = a < 0.0f ? 0.7f * a : 2.5f * a;
    b->cut_max = 0.645f * opb_bg_clip01((opb_f01(q[1]) - 0.5f) * 2.0f);  /* up to -9 dB at fully open TONE */
    b->sus = 0.8f * opb_f01(q[3]);
    b->lvl_t = opb_db2lin((opb_f01(q[4]) - 0.5f) * 24.0f + m->g);
    if (b->lvl == 0.0f) {                              /* from silence */
        const float cr = sr / (float)opb_BG_CR;
        for (int i = 0; i < 4; i++) b->eq[i] = b->eq_t[i];
        opb_bq_lowpass(&b->lo, sr, 1000.0f, 0.7071f);
        opb_bq_highpass(&b->hp, sr, 2000.0f, 0.7071f);
        /* Bilinear one-pole. At full cut the pole sits at sqrt(0.355) times the shelf midpoint.
         * Small-angle approximation for tan(pi*f/sr), only used at setup. */
        const float pole = 3.141593f * 0.596f * 1500.0f / sr;
        b->shelf_k = b->shelf_min = pole / (1.0f + pole);
        b->shelf_max = (2.0f * pole) / (1.0f + 2.0f * pole);
        b->nf = opb_BG_NF_MIN; b->knf = opb_onepole_k(cr, 0.3f); b->kho = opb_onepole_k(cr, 0.001f); b->khc = opb_onepole_k(cr, 0.040f);
        b->kef = opb_onepole_k(sr, 0.008f); b->klt = opb_onepole_k(cr, 0.008f);
        b->ktu = opb_onepole_k(cr, 0.001f); b->ktd = opb_onepole_k(cr, 0.025f);
        b->ksu = opb_onepole_k(cr, 0.120f); b->ksd = opb_onepole_k(cr, 0.005f);
        b->khd = opb_onepole_k(cr, 0.020f); b->kl = opb_onepole_k(cr, 0.010f);
        b->pd = 0.3322f / cr;                          /* the peak falls by 2 dB/s */
        b->glide = (int)(0.030f * sr / (float)opb_BG_GL + 0.5f);
        b->lt = -23.0f; b->pk = opb_BG_PK_MIN;
        b->lvl = b->gl = b->gh = b->lvl_t;
    } else b->left = b->glide;
}
/* Keep the control-rate shelf calculation outside the limited RAM code window. */
static void opb_bg_shelf_tick(opb_px_bg *b, float lf, float lh)
{
    /* From -36 to -12 dB of relative treble, move the midpoint from 1.5 to 3 kHz.
     * Discount the noise floor on quiet tails. Open quickly for picks, settle over 40 ms. */
    const float bright = opb_bg_clip01((lh - lf + 6.0f) * 0.25f) * opb_bg_clip01(lh - b->nf - 1.5f);
    const float target = b->shelf_min + bright * (b->shelf_max - b->shelf_min);
    b->shelf_k += (target - b->shelf_k) * b->khc;
    const float cut = b->cut_max * (1.0f - b->tr) * opb_bg_clip01(lf + 11.0f);
    b->dcut = (cut - b->cut) * (cut < b->cut ? (b->tr > 0.1f ? b->kho : b->kl) : b->khc) * (1.0f / opb_BG_CR);
}

static void opb_bg_tick(opb_px_bg *b)                          /* the gains for the next opb_BG_CR samples */
{
    const float lf = opb_as_log2(b->ef + 1e-7f);
    b->lt += (lf - b->lt) * b->klt;
    const float w = lf > -10.3f ? opb_bg_clip01(lf - b->lt - 0.3f) : 0.0f;   /* how fast the level rises: 1 = a pick */
    b->tr += (w - b->tr) * (w > b->tr ? b->ktu : b->ktd);
    b->pk -= b->pd;
    if (w > 0.3f) b->pk += (lf - b->pk) * 0.2f;         /* a new note, softer than the last: its own peak */
    if (lf > b->pk) b->pk = lf;
    if (b->pk < opb_BG_PK_MIN) b->pk = opb_BG_PK_MIN;
    const float fall = b->pk - lf;
    float up = b->sus * fall;
    if (up > 2.0f) up = 2.0f;
    up *= opb_bg_clip01((5.8f - fall) * 0.4f) * opb_bg_clip01((lf + 11.0f) * 0.67f);   /* 20 dB down it lets go, at 35 dB it is gone; nothing under -66 dBFS */
    b->su += (up - b->su) * (up > b->su ? b->ksu : b->ksd);
    float hd = 0.25f * fall + (lf < -10.5f ? -10.5f - lf : 0.0f);
    if (hd > 3.5f) hd = 3.5f;
    b->hd += (hd - b->hd) * b->khd;
    const float lh = opb_as_log2(b->eh + 1e-7f);
    if (lf < -10.5f) {                                 /* nothing is played: this is the noise */
        b->nf += (lh - b->nf) * b->knf;
        b->nf = b->nf < opb_BG_NF_MIN ? opb_BG_NF_MIN : b->nf > opb_BG_NF_MAX ? opb_BG_NF_MAX : b->nf;
    }
    float ho = 2.0f * (b->nf + 1.5f - lh);             /* 9 dB over the noise the top begins to close, 2 dB more for each dB */
    ho = ho < 0.0f ? 0.0f : ho > 4.0f ? 4.0f : ho;
    b->ho += (ho - b->ho) * (ho < b->ho ? b->kho : b->khc);
    opb_bg_shelf_tick(b, lf, lh);
    b->lvl += (b->lvl_t - b->lvl) * b->kl;
    const float gl = opb_as_exp2(b->su) * b->lvl, gh = b->lvl * opb_as_exp2(-b->hd - b->ho) * (1.0f + b->tr * b->atk);
    b->dl = (gl - b->gl) * (1.0f / opb_BG_CR); b->dh = (gh - b->gh) * (1.0f / opb_BG_CR);
}
static void opb_bg_run(opb_px_bg *b, float *restrict x, int n, float strim)
{
    for (int at = 0; at < n;) {
        if (b->cr <= 0) { b->cr = opb_BG_CR; opb_bg_tick(b); }
        int m = b->cr < n - at ? b->cr : n - at;
        if (b->left > 0) {                             /* a turned MODEL or TONE: small steps (a whole opb_BG_CR was heard as a tick on a low note) */
            const float g = 1.0f / (float)b->left--;
            for (int i = 0; i < 4; i++) opb_bq_glide(&b->eq[i], &b->eq_t[i], g);
            if (m > opb_BG_GL) m = opb_BG_GL;
        }
        float *y = x + at, ef = b->ef, eh = b->eh, gl = b->gl, gh = b->gh;
        const float kef = b->kef, dl = b->dl, dh = b->dh;
        for (int k = 0; k < m; k++) { ef += (opb_px_abs(y[k]) - ef) * kef; const float t = opb_bq_run(&b->hp, y[k]); eh += (opb_px_abs(t) - eh) * kef; }   /* the level before the EQ: the same for every MODEL */
        opb_bq_block2(&b->eq[0], &b->eq[1], y, m);
        opb_bq_block2(&b->eq[2], &b->eq[3], y, m);
        for (int k = 0; k < m; k++) {
            const float l = opb_bq_run(&b->lo, y[k]);       /* (a low-pass, the top the rest: the top's gain then reaches all of the top) */
            gl += dl; gh += dh;
            const float sample = l * gl + (y[k] - l) * gh;
            const float delta = (sample - b->shelf_z) * b->shelf_k;
            const float low = b->shelf_z + delta;
            b->shelf_z = low + delta;
            b->cut += b->dcut;
            y[k] = (sample + b->cut * (low - sample)) * strim;
        }
        b->ef = ef; b->eh = eh; b->gl = gl; b->gh = gh;
        b->cr -= m; at += m;
    }
}
/* WP10 time-domain pitch-shift engine (prototype; original code, standard techniques: a delay line read at a different rate, overlap-add of the
 * voices with raised-cosine crossfades, waveform-similarity (SOLA) alignment of each new voice by normalised correlation, cubic interpolation).
 * Everything that is a design choice is an option so that it can be measured one at a time (tools/research/wp10/ps_bench.py).
 *
 * Model: voices read the input history `buf` at a total delay D (samples). Reading at ratio r changes D by (1 - r) a sample. A voice lives while D stays
 * inside [d0, d0 + W]; before it leaves, a new voice starts at the other end and the two crossfade over L samples (raised cosine, gains sum to 1).
 * The new voice's start is moved by an offset o (o in [omin, omax]) to the place where the history before it is most like the history before the
 * voice it replaces (correlation over cl samples, coarse stride then stride 1 then a parabolic fraction), so the splice is in phase.
 * Onset reset (option): at a detected attack every voice is faded out in L_on samples and a new voice starts at the minimum delay d0: the attack
 * is not delayed by the voice's wandering delay (the limitation of every delay-line shifter without it).
 * Up-shifts (r > 1): the input is low-passed to 0.45 fs / r first (option aa) so that nothing folds back. */
#define opb_TD_N 4096                      /* history ring, power of two */
#define opb_TD_NV 4
typedef struct {
    int W, L, Lon, Dr, hold, lead, bud, trk, jsc, leadgeo, d0, omin, omax, cl, js, cs, herm, refine, onset, aa, mode;
    int ucl, ujs, ucs, uomax, ulead, uleadmax, uL;   /* the synchronous search of an up-shift (modes 0, 1 and every upward voice change): 0 = as cl, js, cs, omax; the search is spread over ulead samples, or up to uleadmax where the voice lasts that long. A smaller one bounds the worst block (WP10: pedal measurement) */
    int dsoft, rehold, lmin;                     /* similarity-triggered early splice (down-shifts, mode 2; 0 = off): look for a splice as soon as the delay passes dsoft samples, take it if the best match correlates at least cthr, else try again after rehold samples; the splice at the end of the window is forced as before */
    float onth, onfloor, pen, cthr;
} opb_td_opt_t;
typedef struct { float D, g0, g1, x, dx; int on; } opb_td_voice_t;
typedef struct {            /* a spread-out alignment search for the next voice (mode 2) */
    int active, remain, stage, ref, R0, nc, omx, cur, best, fin, full_, nmac, nsync, nfull, bud, lo, hi, st;
    float Dpred, Dref0, bc, bq, oprev, cv[3], refen, bs, qfull; int credit;
} opb_td_job_t;
typedef struct {            /* the up-shift's alignment search, spread over the lead before the voice is needed (mode 2) */
    int active, remain, ref, stage, o, best, b2, fin, w0, ref0, cl, js, cs, om, credit, budget;
    int jf, bfast;                   /* the fine stage's stride; the budget once the voice is needed sooner than planned */
    float bs, bc, e0, cm, cp, Dref0, Dbase, lam;
} opb_td_ujob_t;
typedef struct { int pos[4], n[4], js, cl, cost; float en[4], pk[4]; } opb_td_en_t;   /* opb_td_corr's running window energies, one per phase of the stride */
typedef struct {
    opb_td_opt_t o; float buf[opb_TD_N]; opb_td_ujob_t uj; int w; float ratio, inc;
    opb_td_voice_t v[opb_TD_NV];
    opb_td_job_t job; opb_td_en_t we; int lead_eff, macs_blk, macs_max, macs_cnt, hold2;
    float ef, es, hold, xprev;                 /* onset detector */
    float aab[5], aaz[2];                /* low-pass biquad: b0 b1 b2 a1 a2 and state */
    int ev_resets, ev_spawns, ev_skips;
    int parked;                          /* v0.18: the history is fed but no voice runs (wet level zero); the first opb_td_sample after it restarts one at d0 */
} opb_td_t;
/* the raised cosine 0.5 - 0.5 cos(pi x), x in [0, 1], as a polynomial (Hastings, error below 1e-7): it runs for every sample of a crossfade */
static inline float opb_td_f(float x)
{
    const float z = 2.0f * x - 1.0f, q = z * z;
    return 0.5f + 0.5f * z * (1.57079632f + q * (-0.64596371f + q * (0.07968968f + q * (-0.00467377f + q * 0.00015148f))));
}
static inline float opb_td_herm(float y0, float y1, float y2, float y3, float f)
{
    float c1 = 0.5f * (y2 - y0), c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2), c2 = y0 - y1 + c1 - c3;
    return ((c3 * f + c2) * f + c1) * f + y1;
}
static inline float opb_td_read(const opb_td_t *t, float D)       /* D >= 3 */
{
    float pos = (float)t->w - D; int i = (int)floorf(pos); float f = pos - (float)i; const int m = opb_TD_N - 1;
    if (!t->o.herm) return t->buf[i & m] + (t->buf[(i + 1) & m] - t->buf[i & m]) * f;
    return opb_td_herm(t->buf[(i - 1) & m], t->buf[i & m], t->buf[(i + 1) & m], t->buf[(i + 2) & m], f);
}
/* v115: keep the write counter small. opb_td_read turns w into a float, which has no fractional bits left past 2^24
 * (6.3 min at 44.1 kHz): the read then stepped 2, 4, 8 samples and the shift turned harsh. Every buffer index is
 * masked, so moving w and the job positions stored from it back by opb_TD_N together changes nothing else. */
static inline void opb_td_rebase(opb_td_t *t)
{
    if (t->w < 2 * opb_TD_N) return;
    t->w -= opb_TD_N; t->job.R0 -= opb_TD_N; t->uj.w0 -= opb_TD_N; t->uj.ref0 -= opb_TD_N;
}
static void opb_td_defaults(opb_td_opt_t *o)
{
    o->W = 1024; o->L = 512; o->Lon = 48; o->d0 = 4; o->omin = 0; o->omax = 512; o->cl = 64; o->js = 4; o->cs = 8; o->herm = 0; o->refine = 0; o->onset = 0; o->aa = 0; o->mode = 0; o->ucl = o->ujs = o->ucs = o->uomax = 0; o->ulead = 256; o->uleadmax = 0; o->uL = 0;
    o->dsoft = 0; o->rehold = 256; o->lmin = 0; o->cthr = 0.9f; o->pen = 0.15f; o->onth = 12.0f; o->onfloor = 2e-6f; o->Dr = 48; o->hold = 1100; o->lead = 1024; o->bud = 16; o->trk = 16; o->jsc = 8; o->leadgeo = 100;
}
static void opb_td_lowpass(opb_td_t *t, float fc_over_fs)             /* RBJ 2nd-order Butterworth low-pass */
{
    const float w0 = 6.2831853f * fc_over_fs, c = cosf(w0), al = sinf(w0) / 1.41421356f, a0 = 1.0f + al;
    t->aab[0] = (1.0f - c) * 0.5f / a0; t->aab[1] = (1.0f - c) / a0; t->aab[2] = t->aab[0]; t->aab[3] = -2.0f * c / a0; t->aab[4] = (1.0f - al) / a0;
}
static void opb_td_set_ratio(opb_td_t *t, float r) { t->ratio = r; t->inc = 1.0f - r; }     /* a turned control: the voices follow at once (the callers glide r) */
static void opb_td_init(opb_td_t *t, double st, const opb_td_opt_t *o)
{
    memset(t, 0, sizeof *t); t->o = *o; t->ratio = expf((float)st * 0.057762265f); t->inc = 1.0f - t->ratio;
    t->w = 8; t->v[0].on = 1; t->v[0].D = (float)o->d0; t->v[0].g0 = t->v[0].g1 = 1.0f; t->v[0].x = 1.0f;
    if (o->aa && t->ratio > 1.0f) opb_td_lowpass(t, 0.45f / t->ratio);
}
/* normalised correlation (in [-1, 1]) of the history before ref0 with the history before c0, cl samples at stride js; refen is the reference window's energy */
static float opb_td_ncorr(const float *b, int ref0, int c0, int cl, int js, float refen)
{
    float acc = 0.0f, en = 1e-9f; const int m = opb_TD_N - 1;
    int i = ref0 & m, k = c0 & m, n = (cl + js - 1) / js;
    while (n > 0) {                                                  /* runs up to where either window wraps in the ring: no masking per tap (the same sums in the same order) */
        int r = (i < k ? i : k) / js + 1; if (r > n) r = n;
        const float *p = b + i, *q = b + k;
        n -= r; i = (i - r * js) & m; k = (k - r * js) & m;
        do { const float x = *p, y = *q; p -= js; q -= js; acc += x * y; en += y * y; } while (--r);
    }
    return acc / sqrtf(en * refen + 1e-12f);
}
/* opb_td_ncorr for a search that walks back through the history in small steps: the candidate window's energy is carried from one candidate to the next (the taps
 * that leave are subtracted, the ones that enter are added), so a tap costs one multiply-add instead of two. The candidates of a stride-1 walk fall on
 * interleaved tap grids: each grid has its own energy (c0 & 3). Summed afresh every 32 candidates, and never below 4e-6 of the largest energy since then: what
 * rounding leaves behind when a loud note slides out of the window must not pass for the energy of the silence before it. */
#define opb_TD_CAND 12                       /* a candidate's set-up and square root, in taps */
static float opb_td_corr(opb_td_t *t, int ref0, int c0, int cl, int js, float refen)
{
    const float *b = t->buf; const int m = opb_TD_N - 1, g = c0 & 3, n0 = (cl + js - 1) / js; opb_td_en_t *s = &t->we;
    s->cost = 0;                                                     /* what this call costs (the callers take it off their budget) */
    if (s->js != js || s->cl != cl) { s->js = js; s->cl = cl; s->n[0] = s->n[1] = s->n[2] = s->n[3] = 0; }
    const int d = (s->pos[g] - c0) & m; int q = d / js; float en = s->en[g], pk = s->pk[g];
    if (s->n[g] > 0 && q <= 4 && q * js == d) {
        int in = c0 - (n0 - 1) * js + (q - 1) * js, out = c0 + d;
        s->n[g]--;
        for (; q > 0; q--, in -= js, out -= js) { const float x = b[in & m], y = b[out & m]; en += x * x - y * y; }
    } else {
        int k = c0 & m, n = n0; en = 0.0f; pk = 0.0f; s->n[g] = 32;
        while (n > 0) {
            int r = k / js + 1; if (r > n) r = n;
            const float *p = b + k; n -= r; k = (k - r * js) & m;
            do { const float y = *p; p -= js; en += y * y; } while (--r);
        }
        s->cost += n0;
    }
    if (en > pk) pk = en;
    s->pos[g] = c0; s->en[g] = en; s->pk[g] = pk;
    if (en < 4e-6f * pk) en = 4e-6f * pk;
    float acc = 0.0f; int i = ref0 & m, k = c0 & m, n = n0;
    while (n > 0) {                                                  /* runs up to where either window wraps in the ring, as in opb_td_ncorr */
        int r = (i < k ? i : k) / js + 1; if (r > n) r = n;
        const float *p = b + i, *u = b + k;
        n -= r; i = (i - r * js) & m; k = (k - r * js) & m;
        for (; r >= 4; r -= 4) {
            acc += *p * *u; p -= js; u -= js; acc += *p * *u; p -= js; u -= js;
            acc += *p * *u; p -= js; u -= js; acc += *p * *u; p -= js; u -= js;
        }
        for (; r > 0; r--) { acc += *p * *u; p -= js; u -= js; }
    }
    s->cost += n0 + opb_TD_CAND;
    return acc / sqrtf((en + 1e-9f) * refen + 1e-12f);
}
/* the offset (a float) for a voice that starts at Dbase + o, to be in phase with a voice at total delay Dref (immediate search: modes 0 and 1) */
static float opb_td_align(const opb_td_t *t, float Dref, float Dbase, int cl, int js, int cs, int omax)
{
    const opb_td_opt_t *o = &t->o; const int w = t->w; const int ref0 = w - (int)Dref;
    float e0 = 1e-9f; for (int j = 0; j < cl; j += (js < 1 ? 1 : js)) { const float x = t->buf[(ref0 - j) & (opb_TD_N - 1)]; e0 += x * x; }
    int best = 0; float bs = -1e30f;
    for (int o_ = o->omin; o_ <= omax; o_ += cs) {
        const float c = opb_td_ncorr(t->buf, ref0, w - (int)(Dbase + (float)o_), cl, js, e0), sc = c - o->pen * (float)o_ / (float)omax;
        if (sc > bs) { bs = sc; best = o_; }
    }
    const int lo = best - cs, hi = best + cs; int b2 = best; bs = -1e30f; float bc = 0.0f;
    for (int o_ = lo; o_ <= hi; o_++) {
        if (o_ < o->omin || Dbase + (float)o_ < 4.0f) continue;
        const float c = opb_td_ncorr(t->buf, ref0, w - (int)(Dbase + (float)o_), cl, js > 2 ? 2 : js, e0), sc = c - o->pen * (float)o_ / (float)omax;
        if (sc > bs) { bs = sc; bc = c; b2 = o_; }
    }
    float frac = 0.0f;
    if (o->refine) {
        const float cm = opb_td_ncorr(t->buf, ref0, w - (int)(Dbase + (float)(b2 - 1)), cl, 2, e0), cp = opb_td_ncorr(t->buf, ref0, w - (int)(Dbase + (float)(b2 + 1)), cl, 2, e0);
        const float den = cm - 2.0f * bc + cp; if (den < -1e-12f) { frac = 0.5f * (cm - cp) / den; if (frac > 1.0f) frac = 1.0f; if (frac < -1.0f) frac = -1.0f; }
    }
    return (float)b2 + frac;
}
static int opb_td_main(const opb_td_t *t)       /* the newest voice that is fading in or holding */
{
    int k = -1; for (int i = 0; i < opb_TD_NV; i++) if (t->v[i].on && t->v[i].g1 > 0.5f) k = i; return k;
}
static int opb_td_free(const opb_td_t *t) { for (int i = 0; i < opb_TD_NV; i++) if (!t->v[i].on) return i; return 0; }
static void opb_td_start(opb_td_t *t, float D, int len, int reset)
{
    const int k = opb_td_free(t); opb_td_voice_t *n = &t->v[k];
    for (int i = 0; i < opb_TD_NV; i++) if (t->v[i].on && i != k) { opb_td_voice_t *v = &t->v[i]; v->g0 = v->g0 + (v->g1 - v->g0) * opb_td_f(v->x); v->g1 = 0.0f; v->x = 0.0f; v->dx = 1.0f / (float)len; }
    n->on = 1; n->D = D; n->g0 = 0.0f; n->g1 = 1.0f; n->x = 0.0f; n->dx = 1.0f / (float)len;
    if (reset) t->ev_resets++; else t->ev_spawns++;
}
/* lambda (the lag from the reference read position to the new voice's) for an offset o, and the correlation there, all as of the job's start */
static float opb_td_job_eval(opb_td_t *t, int o_, int js)
{
    opb_td_job_t *j = &t->job; const opb_td_opt_t *o = &t->o;
    const int lam = (int)(j->Dpred - (float)o->d0 - (float)o_);
    j->nmac += o->cl / (js < 1 ? 1 : js);
    return opb_td_corr(t, j->R0, j->R0 + lam, o->cl, js, j->refen * (float)o->js / (float)(js < 1 ? 1 : js));
}
/* one step: evaluate candidates until the sample's MAC budget is spent; returns 1 when the job is complete */
static int opb_td_job_run(opb_td_t *t, int budget)
{
    opb_td_job_t *j = &t->job; const opb_td_opt_t *o = &t->o; const int per = o->cl / (o->js < 1 ? 1 : o->js);
    while (budget > 0 && !j->fin) {
        if (j->stage == 0) {                                         /* around the last good offset */
            if (j->cur == 0) { j->lo = (int)j->oprev - o->trk; j->hi = (int)j->oprev + o->trk; if (j->lo < j->nc) j->lo = j->nc; if (j->hi > j->omx) j->hi = j->omx; j->cur = j->lo; j->bc = -1e30f; j->bs = -1e30f; j->st = 4; }
            if (j->cur > j->hi) { if (j->best > j->lo && j->best <= j->hi - j->st && j->bc >= (j->qfull - 0.1f > 0.4f ? j->qfull - 0.1f : 0.4f)) { j->stage = 2; j->cur = 0; }   /* tracked: the peak is inside the window (a peak on its edge may be beyond it) */ else { j->stage = 1; j->cur = 0; j->nfull++; j->full_ = 1; } continue; }
            const float c = opb_td_job_eval(t, j->cur, o->js); budget -= t->we.cost; { const float sc = c - o->pen * (float)j->cur / (float)o->omax; if (sc > j->bs) { j->bs = sc; j->bc = c; j->best = j->cur; } } j->cur += j->st;
        } else if (j->stage == 1) {                                   /* the whole range, coarse */
            if (j->cur == 0) { j->lo = j->nc; j->hi = j->omx; j->cur = j->lo; j->bc = -1e30f; j->bs = -1e30f; j->st = o->cs; }
            if (j->cur > j->hi) { j->stage = 2; j->cur = 0; continue; }
            const float c = opb_td_job_eval(t, j->cur, o->jsc); budget -= t->we.cost; { const float sc = c - o->pen * (float)j->cur / (float)o->omax; if (sc > j->bs) { j->bs = sc; j->bc = c; j->best = j->cur; } } j->cur += j->st;
        } else {                                                       /* fine, stride 1, then the parabola */
            if (j->cur == 0) { j->lo = j->best - (j->st > 1 ? j->st : 4); j->hi = j->best + (j->st > 1 ? j->st : 4); if (j->lo < j->nc) j->lo = j->nc; j->cur = j->lo; j->bc = -1e30f; j->bs = -1e30f; }
            if (j->cur > j->hi) {
                float frac = 0.0f;
                if (o->refine && j->best > j->nc) {
                    const float cm = opb_td_job_eval(t, j->best - 1, o->js), cp = opb_td_job_eval(t, j->best + 1, o->js), c0 = j->bc, den = cm - 2.0f * c0 + cp; budget -= 2 * (per + opb_TD_CAND);
                    if (den < -1e-12f) { frac = 0.5f * (cm - cp) / den; if (frac > 1.0f) frac = 1.0f; if (frac < -1.0f) frac = -1.0f; }
                }
                if (j->full_) j->qfull = j->bc; j->oprev = (float)j->best; j->cv[0] = frac; j->fin = 1; break;
            }
            const float c = opb_td_job_eval(t, j->cur, o->js); budget -= t->we.cost; { const float sc = c - o->pen * (float)j->cur / (float)o->omax; if (sc > j->bs) { j->bs = sc; j->bc = c; j->best = j->cur; } } j->cur += 1;
        }
    }
    j->credit = budget; return j->fin;
}
/* half the taps in both stages, for a search that has little time; the reference energy follows, so scores from before and after the switch compare */
static inline void opb_td_ujob_light(opb_td_ujob_t *u) { if (u->js == 4 && u->cs == 8 && u->jf == 2) { u->js = 8; u->jf = 4; u->e0 *= 0.5f; } }
/* the up-shift's search, one candidate at a time (the same three stages as opb_td_align: coarse, fine, parabolic refine), against the history at the job's start (w0); returns 1 when finished */
static int opb_td_ujob_run(opb_td_t *t, int budget)
{
    opb_td_ujob_t *u = &t->uj; const opb_td_opt_t *o = &t->o;
    while (budget > 0 && !u->fin) {
        if (u->stage == 0) {                                          /* coarse */
            if (u->o > u->om) { u->stage = 1; u->o = u->best - u->cs; u->bs = -1e30f; u->b2 = u->best; continue; }
            const float c = opb_td_corr(t, u->ref0, u->w0 - (int)(u->Dbase + (float)u->o), u->cl, u->js, u->e0), sc = c - o->pen * (float)u->o / (float)u->om;
            if (sc > u->bs) { u->bs = sc; u->best = u->o; }
            u->o += u->cs; budget -= t->we.cost;
        } else if (u->stage == 1) {                                   /* fine */
            if (u->o > u->best + u->cs) { u->stage = 2; continue; }
            if (u->o >= o->omin && u->Dbase + (float)u->o >= 4.0f) {
                const int js2 = u->jf;
                const float c = opb_td_corr(t, u->ref0, u->w0 - (int)(u->Dbase + (float)u->o), u->cl, js2, u->e0), sc = c - o->pen * (float)u->o / (float)u->om;
                if (sc > u->bs) { u->bs = sc; u->bc = c; u->b2 = u->o; }
                budget -= t->we.cost;
            }
            u->o++;
        } else {                                                      /* refine */
            float frac = 0.0f;
            if (o->refine) {
                u->cm = opb_td_corr(t, u->ref0, u->w0 - (int)(u->Dbase + (float)(u->b2 - 1)), u->cl, u->jf, u->e0); u->cp = opb_td_corr(t, u->ref0, u->w0 - (int)(u->Dbase + (float)(u->b2 + 1)), u->cl, u->jf, u->e0);
                const float den = u->cm - 2.0f * u->bc + u->cp; if (den < -1e-12f) { frac = 0.5f * (u->cm - u->cp) / den; if (frac > 1.0f) frac = 1.0f; if (frac < -1.0f) frac = -1.0f; }
                budget -= 2 * (u->cl / u->jf + opb_TD_CAND);
            }
            u->lam = (u->Dbase + (float)u->b2 + frac) - u->Dref0;      /* the new voice's delay minus the reference voice's, both as at the job's start: constant while both run */
            u->fin = 1;
        }
    }
    u->credit = budget; return u->fin;
}
static float opb_td_sample(opb_td_t *t, float xin)
{
    const opb_td_opt_t *o = &t->o; const int m = opb_TD_N - 1;
    if (t->parked) { t->parked = 0; t->v[0].on = 1; t->v[0].D = (float)o->d0; t->v[0].g0 = t->v[0].g1 = 1.0f; t->v[0].x = 1.0f; }
    if (t->aaz[0] != 0.0f || t->aab[0] != 0.0f) {         /* transposed direct form II */
        const float y = t->aab[0] * xin + t->aaz[0]; t->aaz[0] = t->aab[1] * xin - t->aab[3] * y + t->aaz[1]; t->aaz[1] = t->aab[2] * xin - t->aab[4] * y; xin = y;
    }
    t->buf[t->w & m] = xin; t->w++; opb_td_rebase(t);
    float y = 0.0f, fx = -1.0f, ff = 0.0f;                           /* the crossfade's last position and gain: the voices that fade together share them */
    for (int i = 0; i < opb_TD_NV; i++) {
        opb_td_voice_t *v = &t->v[i]; if (!v->on) continue;
        v->D += t->inc;
        if (v->x < 1.0f) { v->x += v->dx; if (v->x >= 1.0f) { v->x = 1.0f; if (v->g1 <= 0.0f) { v->on = 0; continue; } v->g0 = v->g1; } }
        float g = v->g0;
        if (v->g1 != g) { if (v->x != fx) { fx = v->x; ff = opb_td_f(fx); } g = g + (v->g1 - g) * ff; }
        if (g != 0.0f) y += g * opb_td_read(t, v->D < 3.0f ? 3.0f : v->D);
    }
    /* onset detector and reset: the power of the first difference (the attack of a plucked string is broadband; the low harmonics of a sustained chord are not),
     * a fast follower (about 0.4 ms) against a slow one (40 ms); the new voice starts Dr samples back so that it begins with the attack, not after it */
    if (o->onset) {
        const float d = xin - t->xprev; t->xprev = xin; const float p = d * d;
        t->ef += (p - t->ef) * 0.055f; t->es += (p - t->es) * 0.00057f;
        if (t->hold > 0.0f) t->hold -= 1.0f;
        else if (t->ef > o->onth * t->es + o->onfloor) {
            const int k = opb_td_main(t);
            if (k >= 0 && t->v[k].D > (float)o->Dr + 64.0f) { opb_td_start(t, (float)o->Dr, o->Lon, 1); t->hold = (float)o->hold; if (o->mode == 2) t->uj.active = 0; }   /* (an up-shift's search for the voice that ends here is void) */
        }
    }
    /* regular spawn */
    opb_td_job_t *jb = &t->job;
    if (o->mode == 2 && jb->active) {                         /* a search in progress: spend this sample's budget, spawn when the lead has run out */
        if (!jb->fin) { jb->nmac = 0; jb->credit += jb->bud; if (jb->credit > 0) opb_td_job_run(t, jb->credit); t->macs_blk += jb->nmac; }
        if (--jb->remain <= 0) {
            if (!jb->fin) { jb->nmac = 0; opb_td_job_run(t, 1 << 30); t->macs_blk += jb->nmac; jb->nsync++; }
            if (o->dsoft > 0 && jb->bc < o->cthr && t->v[jb->ref].D < (float)(o->d0 + o->W) - (float)o->L * t->inc - 8.0f) { jb->active = 0; t->hold2 = o->rehold; t->ev_skips++; }   /* an early look: no good match, keep the voice */
            else {
            const opb_td_voice_t *rv = &t->v[jb->ref]; const float lam = jb->Dpred - (float)o->d0 - (float)jb->best - jb->cv[0];
            float Dn = rv->D + t->inc * 0.0f - lam; if (Dn < (float)o->d0) Dn = (float)o->d0;
            opb_td_start(t, Dn, o->L, 0); jb->active = 0;
            }
        }
    }
    opb_td_ujob_t *uj = &t->uj;
    if (o->mode == 2 && uj->active) {                         /* an up-shift's search in progress: this sample's share, spawn when the lead has run out */
        const opb_td_voice_t *rv = &t->v[uj->ref];
        const int late = rv->D + t->inc * (float)(uj->remain + (o->uL ? o->uL : o->L)) < (float)o->d0 - 64.0f;   /* the voice runs out before the planned end (the attack's short voice; a WHAMMY sweep that speeds up): go light and fast, and splice as soon as the search is done */
        if (late && o->uleadmax > 0) opb_td_ujob_light(uj);
        if (!uj->fin) {                                          /* the overspend of one sample is paid back by the next ones: the work is even over the lead (it was done in its first two thirds) */
            uj->credit = (uj->ref0 < t->w ? uj->credit : 0) + (late ? uj->bfast : uj->budget);   /* (after a fast attack the voice can be ahead of the input: until the input has filled the reference window, when a candidate is tried matters, so the old pace is kept) */
            if (uj->credit > 0) opb_td_ujob_run(t, uj->credit);
        }
        if (--uj->remain <= 0 || (late && uj->fin)) {
            if (!uj->fin) { opb_td_ujob_run(t, 1 << 30); t->job.nsync++; }
            if (rv->on) { float Dn = rv->D + uj->lam; if (Dn < (float)o->d0) Dn = (float)o->d0; if (Dn > (float)(opb_TD_N - 8)) Dn = (float)(opb_TD_N - 8); opb_td_start(t, Dn, o->uL ? o->uL : o->L, 0); }
            uj->active = 0;
        }
    }
    const int k = opb_td_main(t);
    if (k >= 0 && (t->v[k].x >= 1.0f || (o->mode == 2 && t->inc < -1e-7f)) && !(o->mode == 2 && (jb->active || uj->active))) {
        const opb_td_voice_t *mv = &t->v[k]; const float dmax = (float)(o->d0 + o->W);
        if (t->inc > 1e-7f && o->mode == 2) {
            int lead = o->lead; { const int lg = (int)((float)o->leadgeo / t->inc); if (lg < lead) lead = lg; if (lead < 64) lead = 64; }
            const float dforce = dmax - (float)o->L * t->inc - (float)lead * t->inc;
            if (t->hold2 > 0) t->hold2--;
            if (mv->D >= dforce || (o->dsoft > 0 && t->hold2 <= 0 && mv->D >= (float)o->dsoft)) {
                const float oprev = jb->oprev, qfull = jb->qfull; const int nsync = jb->nsync, nfull = jb->nfull; memset(jb, 0, sizeof *jb); jb->oprev = oprev; jb->qfull = qfull; jb->nsync = nsync; jb->nfull = nfull;
                t->we.js = 0;                                    /* the ring has moved on since the last search: no energy carries over */
                jb->active = 1; jb->remain = lead; t->lead_eff = lead;
                { const int est = (o->omax / (o->cs < 1 ? 1 : o->cs) + 6) * (o->cl / (o->jsc < 1 ? 1 : o->jsc) + opb_TD_CAND) + 28 * (o->cl / (o->js < 1 ? 1 : o->js) + opb_TD_CAND); const int bud = (est * 9 / 8) / lead; jb->bud = bud < o->bud ? o->bud : bud; }   /* the search's share of a sample */
                jb->refen = 1e-9f; for (int q = 0; q < o->cl; q += (o->js < 1 ? 1 : o->js)) { const float xv = t->buf[(t->w - (int)mv->D - q) & (opb_TD_N - 1)]; jb->refen += xv * xv; } jb->ref = k; jb->R0 = t->w - (int)mv->D; jb->Dref0 = mv->D; jb->Dpred = mv->D + t->inc * (float)lead;
                jb->nc = 0; /* smallest o that keeps the candidate inside the history: lambda <= Dref0 - 3 */
                { const int need = (int)(jb->Dpred - (float)o->d0 - (mv->D - 3.0f)) + 1; jb->nc = need > o->omin ? need : o->omin; if (jb->nc < 0) jb->nc = 0; }
                jb->omx = o->omax; if (o->dsoft > 0 && o->lmin > 0) { const int cap = (int)(jb->Dpred - (float)o->d0 - (float)o->lmin); if (cap < jb->omx) jb->omx = cap; }   /* an early splice must move the voice back by at least lmin samples (else the best match is the voice itself) */
                if (jb->nc > jb->omx) jb->nc = jb->omx;
                if (jb->oprev < (float)jb->nc) jb->oprev = (float)jb->nc;
            }
        } else if (t->inc > 1e-7f && mv->D >= dmax - (float)o->L * t->inc) {
            const float Dn = (float)o->d0; const float of = opb_td_align(t, mv->D, Dn, o->cl, o->js, o->cs, o->omax); opb_td_start(t, Dn + of, o->L, 0);
        } else if (t->inc < -1e-7f && o->mode == 2) {                       /* up-shift: start the search early enough that it can be spread over o->ulead samples */
            /* the samples left until the voice must start to fade. A long lead makes every block's share of the search small, so the search may start while the voice is
             * still fading in; only a voice that began at an attack (Dr samples back) has less than o->ulead left: it gets the light search, in no fewer than o->ulead samples */
            const float room = (mv->D - (float)o->d0) / -t->inc - (float)(o->uL ? o->uL : o->L);
            const int lmax = o->uleadmax > o->ulead ? o->uleadmax : o->ulead, light = room < 400.0f, lead = room < (float)o->ulead ? (o->ulead > 32 ? o->ulead : 32) : room < (float)lmax ? (int)room : lmax;
            if (room <= (float)lmax && (mv->x >= 1.0f || !light)) {
                const int m = opb_TD_N - 1, ucl = o->ucl ? o->ucl : o->cl, ujs = o->ujs ? o->ujs : o->js, ucs = o->ucs ? o->ucs : o->cs, uom = o->uomax ? o->uomax : o->omax;
                memset(uj, 0, sizeof *uj); t->we.js = 0; uj->active = 1; uj->ref = k; uj->w0 = t->w; uj->Dref0 = mv->D; uj->ref0 = t->w - (int)mv->D;
                uj->cl = ucl; uj->js = ujs < 1 ? 1 : ujs; uj->cs = ucs < 1 ? 1 : ucs; uj->om = uom; uj->remain = lead; uj->jf = uj->js > 2 ? 2 : uj->js;
                uj->Dbase = (dmax - (float)uom) + (-t->inc) * (float)lead;     /* the new voice then starts at delay Dc - lead * |inc|, between dmax - uom and dmax */
                uj->e0 = 1e-9f; for (int q = 0; q < uj->cl; q += uj->js) { const float xv = t->buf[(uj->ref0 - q) & m]; uj->e0 += xv * xv; }
                if (light && o->uleadmax > 0) opb_td_ujob_light(uj);
                uj->o = o->omin; uj->bs = -1e30f; uj->best = o->omin; uj->bc = 0.0f;
                { const int est = ((uom - o->omin) / uj->cs + 6) * (uj->cl / uj->js + opb_TD_CAND) + (2 * uj->cs + 1 + 2 + uj->jf) * (uj->cl / uj->jf + opb_TD_CAND); uj->budget = est / lead + 1; uj->bfast = (o->uleadmax > 0 && uj->jf == 2 ? est * 5 / 8 : est) / (o->ulead > 32 ? o->ulead : 32) + 1; }   /* (the fast pace goes with the light search: 5/8 of a full one) */
            }
        } else if (t->inc < -1e-7f && mv->D <= (float)o->d0 + (float)o->L * (-t->inc)) {
            const float Dn = dmax; const int ucl = o->ucl ? o->ucl : o->cl, ujs = o->ujs ? o->ujs : o->js, ucs = o->ucs ? o->ucs : o->cs, uom = o->uomax ? o->uomax : o->omax;
            const float of = opb_td_align(t, mv->D, Dn - (float)uom, ucl, ujs, ucs, uom); opb_td_start(t, Dn - (float)uom + of, o->L, 0);
        }
    }
    if ((t->macs_cnt++ & 63) == 63) { if (t->macs_blk > t->macs_max) t->macs_max = t->macs_blk; t->macs_blk = 0; }
    return y;
}

typedef struct {
    float sr;
    opb_td_t shift;
    opb_px_bg bass;
} op_bass_sim;

static inline void op_bass_sim_set(op_bass_sim *s, uint8_t model, uint8_t tone,
                                   uint8_t attack, uint8_t sustain, uint8_t level)
{
    const uint8_t controls[] = {model, tone, attack, sustain, level};
    opb_bg_set(&s->bass, s->sr, controls);
}

static inline void op_bass_sim_init(op_bass_sim *s, float sample_rate)
{
    memset(s, 0, sizeof *s);
    s->sr = sample_rate;
    opb_td_opt_t o;
    opb_td_defaults(&o);
    o.W = 2048; o.L = 768; o.cl = 512; o.js = 4; o.omax = 1200; o.herm = 1; o.refine = 1; o.onset = 1; o.onth = 20.0f; o.mode = 2; o.aa = 1;
    o.dsoft = 700; o.lmin = 250; o.cthr = 0.85f; o.rehold = 128;
    o.ucl = 512; o.ujs = 4; o.ucs = 8; o.uomax = 1200; o.ulead = 256; o.uleadmax = 600; o.uL = 384;
    opb_td_init(&s->shift, 0.0, &o);
    opb_td_set_ratio(&s->shift, expf(-12.0f * 0.05776227f));
    op_bass_sim_set(s, 0, 100, 50, 50, 50);
}

static inline void op_bass_sim_process(op_bass_sim *s, float *samples, int count)
{
    for (int i = 0; i < count; ++i) samples[i] = opb_td_sample(&s->shift, samples[i]);
    opb_bg_run(&s->bass, samples, count, 1.0f);
}

#endif
