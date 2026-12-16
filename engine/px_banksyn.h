/* SPDX-License-Identifier: GPL-3.0-only */
/* Waveform-following synths: nothing here estimates a note. Three families, all following the guitar sample by sample
 * (tests/experiments/organ_bank, docs/research/SQUARE-FOLLOWER-VOICES.md):
 *  - PADS (polyphonic): POLY OCTAVE HQ's 26-band bank. Each band holds the guitar near one partial as a complex signal
 *    z = |z| u; its harmonic k is |z| Re(u^k) (16' = the octave-down half phase). Drawbar weights mix them; the post
 *    stage gives the instrument its envelope, chorus, formants or filter.
 *  - LEADS (one note): the same bank; the lowest band holding real level is the note's fundamental, and the phase step
 *    of that band from one bank sample to the next is its frequency right now (no period count, no confirmation). That
 *    drives a band-limited saw / pulse and a resonant filter.
 *  - SQUARE family (one note): the original SFX SQUARE SYNTH's crossings (700 Hz low-pass, +-10 % of a 2/150 ms
 *    follower), square and sub, shaped after the fact.
 * Included by px_dsp.c (needs its bank, filters and helpers). */

static float opk(float sr, float hz) { float k = 2.0f * PI_F * hz / sr; return k > 0.9f ? 0.9f : k; }   /* one-pole */
static inline float bs_atan2(float y, float x)         /* |error| < 1e-5 rad (v75's pv_atan2) */
{
    const float ax = x < 0.0f ? -x : x, ay = y < 0.0f ? -y : y, mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
    if (mx < 1e-30f) return 0.0f;
    const float a = mn / mx, s = a * a;
    float r = ((((-0.0117212f * s + 0.05265332f) * s - 0.11643287f) * s + 0.19354346f) * s - 0.33262347f) * s + 0.99997726f;
    r *= a;
    if (ay > ax) r = 1.5707963f - r;
    if (x < 0.0f) r = 3.1415927f - r;
    return y < 0.0f ? -r : r;
}

#ifndef BS_FINE
#define BS_FINE 1                              /* v98 round 4: the pads on POG OCTAVE HQ's finer bank (36 bands): 3..6 dB less
                                                          chord intermodulation than the 26 (docs/research/POG-OCTAVE.md 4f); 0 = as v98 */
#endif
#ifndef BS_ARCADE_GAIN
#define BS_ARCADE_GAIN 0.69f                   /* (the first STRINGS' level on an A major chord, host) */
#endif
enum { BS_PAD, BS_BRASS, BS_CHIP, BS_SQUARE };   /* (BS_CHIP: v98 ARCADE, a pad) */
typedef struct {
    uint8_t family;           /* BS_* */
    uint8_t wave;             /* SQUARE: 0 brass, 1 bass, 2 flute */
    uint8_t formant;          /* PAD: the choir's vowel filters */
    float w[8];               /* PAD: 16' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' */
    float gain;               /* level at LEVEL 50, matched by ear-level measurement (host, fast-play DI) */
} bs_voice;

static const bs_voice BS_VOICES[] = {
    /* PX_SYN_SQ_BRASS   */ {BS_SQUARE, 0, 0, {0}, 0.195f},
    /* PX_SYN_SQ_BASS    */ {BS_SQUARE, 1, 0, {0}, 0.229f},
    /* PX_SYN_SQ_FLUTE   */ {BS_SQUARE, 2, 0, {0}, 0.398f},
};
static inline int bs_index(int t) { return t - PX_SYN_SQ_BRASS; }
/* v98 ARCADE: a polyphonic chip voice on the bank (nothing tracked): each partial's square / pulse made from its own
 * multiples, an octave-flip arpeggio, and a sample-rate and bit crush. WAVE's harmonic amplitudes (a_k, k = 1..6, 8) */
static const bs_voice BS_ARCADE_V = {BS_CHIP, 0, 0, {0}, BS_ARCADE_GAIN};
static const float BS_CHIP_A[3][7] = {
    {1.0f, 0, 0.333f, 0, 0.2f, 0, 0},                          /* square */
    {0.707f, 0.5f, 0.236f, 0, 0.141f, 0.167f, 0},              /* pulse 25 % */
    {0.383f, 0.354f, 0.308f, 0.25f, 0.185f, 0.118f, 0}};       /* pulse 12.5 % */
static inline int px_syn_bs(int t) { return (t >= PX_SYN_SQ_BRASS && t <= PX_SYN_SQ_FLUTE) || t == PX_SYN_BS_ARCADE || t == PX_SYN_ENSEMBLE || t == PX_SYN_CHOIR; }
/* ENSEMBLE's five voices, each with its own way to start, hold and shine: STRINGS a saw that swells in, behind a chorus; BRASS a drive and a filter that
 * bursts open on the pick and closes again; PIPE ranks that speak at once and stand still; MIXTURE the same organ with its
 * fifths and high ranks drawn; BAGPIPES a chanter of reed harmonics (a weak fundamental) over three drones that stay in A whatever is played. att: the shortest attack and what ATTACK adds (s) */
#define BS_ENS_N 5
#define BS_BAGPIPES 4
static const struct { bs_voice v; float att0, att1, tone, chorus; } BS_ENS[BS_ENS_N] = {
    {{BS_PAD, 0, 0, {0.15f, 1.0f, 0.95f, 0.75f, 0.62f, 0.54f, 0.46f, 0.36f}, 1.0f}, 0.06f, 1.2f, 6500.0f, 0.85f},
    {{BS_BRASS, 0, 0, {0.12f, 1.0f, 1.10f, 0.95f, 0.75f, 0.55f, 0.40f, 0.20f}, 0.60f}, 0.004f, 0.25f, 7000.0f, 0.0f},
    {{BS_PAD, 0, 0, {0.75f, 0.80f, 1.00f, 0.0f, 0.95f, 0.0f, 0.0f, 0.70f}, 0.62f}, 0.003f, 0.5f, 5000.0f, 0.0f},
    {{BS_PAD, 0, 0, {0.50f, 0.70f, 0.60f, 0.50f, 0.60f, 0.40f, 0.30f, 0.45f}, 0.62f}, 0.003f, 0.5f, 7000.0f, 0.0f},
    {{BS_PAD, 0, 0, {0.0f, 0.45f, 1.00f, 1.50f, 1.60f, 1.40f, 1.00f, 0.80f}, 0.56f}, 0.002f, 0.25f, 7000.0f, 0.0f},
};
static const bs_voice BS_CHOIR_V = {BS_PAD, 0, 1, {0.12f, 1.0f, 1.30f, 1.30f, 1.30f, 1.30f, 1.30f, 1.30f}, 0.52f};
/* CHOIR's vowels, dark to bright, so that VOWEL moves through them as a mouth does: the first three formants (Hz, an adult's), and their levels */
static const float BS_VOWEL2[5][6] = {
    {320, 800, 2300, 1.0f, 0.11f, 0.03f},    /* OO */
    {480, 850, 2500, 1.0f, 0.80f, 0.05f},    /* OH */
    {740, 1150, 2600, 1.0f, 1.00f, 0.25f},   /* AH */
    {530, 1850, 2600, 1.0f, 1.40f, 0.80f},   /* EH */
    {290, 2250, 3000, 1.0f, 1.80f, 1.50f},   /* EE */
};

/* the bank at 11.025 kHz: PADS mix the drawbars; LEADS pick the lowest band and measure its phase step */
#if BS_FINE
#define BS_NB ERB_P_BANDS
#define BS_BAND erb_pband
#define BS_FC erb_pfc
#else
#define BS_NB ERB_O_BANDS
#define BS_BAND erb_oband
#define BS_FC erb_ofc
#endif
/* v106 efficiency: each band's last harmonic (k fc under 4600 Hz, the test the loop made with a division per band per step), once per
 * rate; and the voice's last harmonic with a weight. The loop stops at the lower of the two: the steps it skips added nothing (their
 * weight is 0, or the band's limit stopped them), so the output is bit-identical (tests/equiv.sh). */
static uint8_t bs_kband[BS_NB];
static float bs_kband_rate;
static void bs_kband_set(void)
{
    if (bs_kband_rate == erb_rate) return;
    for (int i = 0; i < BS_NB; ++i) {
        const float lim = 4600.0f / BS_FC[i];
        int k = 1; while (k < 8 && (float)(k + 1) < lim) ++k;
        bs_kband[i] = (uint8_t)k;
    }
    bs_kband_rate = erb_rate;
}
/* A band's harmonics as one polynomial. Harmonic k is |z| Re(u^k) = |z| T_k(Re u) (Chebyshev), so a weighted sum of harmonics is |z| P(Re u): one multiply and
 * one add a harmonic, where stepping u^k took a complex multiply and two more. P is built here, when the weights change, for every possible last harmonic.
 * (k 7 has no weight: k 8 reads w[7].) */
static int bs_poly(const float *w, float (*p)[9])
{
    float t0[9] = {1.0f}, t1[9] = {0.0f, 1.0f};         /* T_(k-1), T_k */
    int top = 1;
    memset(p, 0, 9 * sizeof *p);
    for (int k = 1; k <= 8; ++k) {
        const float c = k == 1 ? w[1] : 0.6f * (k <= 6 ? w[k] : k == 8 ? w[7] : 0.0f);
        if (c != 0.0f) top = k;
        for (int d = 0; d <= k; ++d) p[k][d] = p[k - 1][d] + c * t1[d];
        for (int d = k + 1 < 8 ? k + 1 : 8; d >= 0; --d) { const float t = (d ? 2.0f * t1[d - 1] : 0.0f) - t0[d]; t0[d] = t1[d]; t1[d] = t; }
    }
    return top;
}
enum { BS_ARP = 1, BS_PERC };
/* after every change of the weights; add: what px_bsyn.am fades in (ARCADE's octave step less its base step, HAMMOND's percussion), or 0 */
static void bs_weights(px_bsyn *b, const float *add, int two)
{
    int top = bs_poly(b->w, b->poly);
    if (add) { const int tb = bs_poly(add, b->polyb); if (tb > top) top = tb; } else b->am = 0.0f;
    b->two = (uint8_t)(add ? two : 0);
    b->ktop = (uint8_t)top;
}
/* the polynomial's degree for a band: the voice's last harmonic or the band's, rounded up to one of the four loops (the coefficients above it are 0) */
static inline int bs_degree(const px_bsyn *b, int i, int *row) { const int k = bs_kband[i] < b->ktop ? bs_kband[i] : b->ktop; *row = k; return k <= 2 ? 2 : k <= 4 ? 4 : k <= 6 ? 6 : 8; }
#define BS_INL static inline __attribute__((always_inline))
BS_INL float bs_horner(const float *p, float u, const int deg)
{
    float a;
    if (deg == 8) { a = p[8] * u + p[7]; a = a * u + p[6]; a = a * u + p[5]; a = a * u + p[4]; a = a * u + p[3]; a = a * u + p[2]; }
    else if (deg == 6) { a = p[6] * u + p[5]; a = a * u + p[4]; a = a * u + p[3]; a = a * u + p[2]; }
    else if (deg == 4) { a = p[4] * u + p[3]; a = a * u + p[2]; }
    else a = p[2];
    a = a * u + p[1];
    return a * u + p[0];
}
/* one band over n bank steps: its terms into t0 and t1 (one float a step): t0 the whole band, t1 what am fades in (polyb). Both paths (one core, two cores) run this code: their sums are bit-identical. */
BS_INL void bs_band_run(const px_bsyn *b, const px_erb_band *f, px_erb_complex *s1, px_erb_complex *s2, unsigned *ph, const float *x, float *t0, float *t1,
                        int n, const float *p, const float *pb, const int deg)
{
    float z1r = s1->r, z1i = s1->i, z2r = s2->r, z2i = s2->i;
    unsigned phase = *ph;
    const float w0 = b->w[0] * 1.45f;
    const int arp = pb != 0, low = w0 != 0.0f;
    for (int k = 0; k < n; ++k) {
        const float xk = x[k];
        const float real = f->b0 * xk + z1r, imag = z1i;
        z1r = f->b1.r * xk - (f->a1.r * real - f->a1.i * imag) + z2r;
        z1i = f->b1.i * xk - (f->a1.r * imag + f->a1.i * real) + z2i;
        z2r = f->b2.r * xk - (f->a2.r * real - f->a2.i * imag);
        z2i = f->b2.i * xk - (f->a2.r * imag + f->a2.i * real);
        const float power = real * real + imag * imag + 1e-24f, inv = erb_inverse_root(power), mag = power * inv, ur = real * inv;
        /* 16': |z| cos(arg z / 2) with the sign kept across the negative real axis (erb_bank's octave down) */
        const unsigned negative = imag < 0.0f;
        if (real < 0.0f && (phase & 1) != negative) phase ^= 2;
        phase = (phase & 2) | negative;
        float y = mag * bs_horner(p, ur, deg), sub = 0.0f;
        if (low) {
            const float hc = 0.5f + 0.5f * ur, sq = hc > 0.0f ? power * hc + 1e-30f : 1e-30f;
            sub = w0 * (sq * erb_inverse_root(sq));
            if (phase & 2) sub = -sub;
        }
        t0[k] = y + sub;
        if (arp) t1[k] = mag * bs_horner(pb, ur, deg);
    }
    s1->r = z1r; s1->i = z1i; s2->r = z2r; s2->i = z2i;
    *ph = phase;
}
static PX_HOT void bs_band(const px_bsyn *b, int i, px_erb_octave *s, unsigned *ph, const float *x, float *t0, float *t1, int n)
{
    int row; const int deg = bs_degree(b, i, &row);
    const float *p = b->poly[row], *pb = b->two ? b->polyb[row] : 0;
    const px_erb_band *f = &BS_BAND[i];
    if (deg == 8) bs_band_run(b, f, &s->z1[i], &s->z2[i], ph, x, t0, t1, n, p, pb, 8);
    else if (deg == 6) bs_band_run(b, f, &s->z1[i], &s->z2[i], ph, x, t0, t1, n, p, pb, 6);
    else if (deg == 4) bs_band_run(b, f, &s->z1[i], &s->z2[i], ph, x, t0, t1, n, p, pb, 4);
    else bs_band_run(b, f, &s->z1[i], &s->z2[i], ph, x, t0, t1, n, p, pb, 2);
}
/* the bands' sums of one bank step into the bank's output; am: how much of polyb (ARCADE: 0 the base step .. 1 the octave; HAMMOND: the percussion) */
static PX_HOT float bs_mix(px_bsyn *b, float s0, float s1, float am)
{
    if (b->formant)                                     /* CHOIR: the whole choir sings one vowel */
        return b->plain * s0 + bq_run(&b->cf[0], s0) * b->cfg[0] + bq_run(&b->cf[1], s0) * b->cfg[1] + bq_run(&b->cf[2], s0) * b->cfg[2];
    return s0 + s1 * am;
}
static PX_HOT float bs_bank(px_engine *e, float x)
{
    px_erb_octave *s = &e->erb_syn;
    px_bsyn *b = &e->bs;
    float s0 = 0.0f, s1 = 0.0f;
    bs_kband_set();
    for (int i = 0; i < BS_NB; ++i) {
        float t0 = 0.0f, t1 = 0.0f; unsigned ph = s->half_phase[i];
        bs_band(b, i, s, &ph, &x, &t0, &t1, 1);
        s->half_phase[i] = (uint8_t)ph;
        s0 += t0; s1 += t1;
    }
    return bs_mix(b, s0, s1, b->am);
}
/* HAMMOND's percussion, or ARCADE's arpeggio, one sample: the octave flip, crossfaded over 8 ms (v0.11.1: the hard swap of the weights clicked, heard as distortion) */
static void organ_pick(px_engine *e, float x);
static inline void bs_tick(px_engine *e, px_bsyn *b, float x)   /* what moves am, before the sample's bank step */
{
    if (b->two == BS_PERC) { organ_pick(e, x); b->am = e->org_perc_lvl * e->org_perc; return; }
    if (b->two != BS_ARP) return;
    b->lfo += b->arp_inc;
    if (b->lfo >= 1.0f) { b->lfo -= 1.0f; b->subff = b->subff > 0.0f ? -1.0f : 1.0f; b->xf = 1.0f; }
    if (b->xf > 0.0f) {
        b->xf -= b->xf_inc; if (b->xf < 0.0f) b->xf = 0.0f;
        b->am = b->subff > 0.0f ? 1.0f - b->xf : b->xf;
    }
}

/* the rate chain around bs_bank (erb_octaves2's): 44.1 -> 11.025 kHz and back */
static PX_HOT float bs_chain(px_engine *e, float input)
{
    px_erb_octave *s = &e->erb_syn;
    const unsigned pos = s->pos;
    s->input[pos] = input;
    if ((pos & 1) == 0) {
        const unsigned p2 = s->pos2;
        s->in2[p2] = erb_halfband(s->input, pos, erb_hb);
        if ((p2 & 1) == 0) s->up2[p2] = bs_bank(e, erb_halfband(s->in2, p2, erb_hb));
        s->up[pos] = (p2 & 1) ? s->up2[(p2 - 15) & 31] : 2.0f * erb_halfband(s->up2, p2, erb_hb);
        s->pos2 = (p2 + 1) & 31;
    }
    s->pos = (pos + 1) & 31;
    if (pos & 1) return s->up[(pos - 15) & 31];
    return 2.0f * erb_halfband(s->up, pos, erb_hb);
}

#if PX_WP4_ERB
/* v107: the bank on two cores (WP4's design B for POLY OCTAVE, px_erb_par.h, applied to bs_bank). The bands of bs_bank are independent:
 * each owns its filter state and its half phase, and they meet only in the three sums (yl, ym, y), float additions in band order. So
 * a call runs A (the input half-bands over all samples, the bank's inputs), B (each band over all the call's steps, its terms stored;
 * bands [0, m) on this core, [m, 36) on the second), the sums replayed in the original's order, then C (the output half-bands).
 * Every float operation is bs_bank's on the same operands: the output is bit-identical (tests/engine/bs_par_test.c). The helper's half
 * phases are widened private copies (two cores never write one 32-bit word); a helper that fails leaves whole bands only, and the master
 * finishes from the first one it did not. The scratch is POLY OCTAVE's (px_wp4_job.bst): one bank runs at a time. */
_Static_assert(BS_NB == ERB_L_NB, "the bank synths' split needs the fine bank");
typedef struct {
    px_engine *e;
    int nsteps;
    float bx[ERB_L_STEPS], bout[ERB_L_STEPS], am[ERB_L_STEPS];
    uint32_t hp[BS_NB];
    volatile uint32_t lo, hi, done, tb1;
} bs_l_job;
static bs_l_job px_bs_job;
#ifndef PX_BS_M
#define PX_BS_M 18u
#endif
uint32_t px_bs_m = PX_BS_M;                              /* the first band of the helper's range (adapted below from the clocks) */
static uint32_t bs_l_dsum, bs_l_csum, bs_l_nblk;

/* B: bands [lo, hi) over all the call's steps; helper = 1: the half phases are the private copies, and finished bands are counted */
static __attribute__((noinline)) void bs_l_bands(bs_l_job *j, unsigned lo, unsigned hi, const int helper)
{
    px_engine *const e = j->e;
    px_erb_octave *const s = &e->erb_syn;
    float (*const t)[ERB_L_NB][ERB_L_STEPS] = px_wp4_job.bst;
    for (unsigned i = lo; i < hi; ++i) {
        unsigned phase = helper ? j->hp[i] : s->half_phase[i];
        bs_band(&e->bs, (int)i, s, &phase, j->bx, t[0][i], t[1][i], j->nsteps);
        if (helper) { j->hp[i] = phase; j->done = i + 1u - j->lo; } else s->half_phase[i] = (uint8_t)phase;
    }
}
void px_bs_lane_b(uint32_t arg)                          /* on the second core: its range */
{
    (void)arg;
    bs_l_job *const j = &px_bs_job;
    bs_l_bands(j, j->lo, j->hi, 1);
    j->tb1 = px_clock ? px_clock() : 0u;
}
/* the call this path takes: a PAD, BRASS or CHIP voice */
static int bs_l_eligible(const px_engine *e)
{
    return e->bs.family <= BS_CHIP;
}
/* the whole call: wo[k] = bs_chain(e, in[k]) for k < n, or 0 when the single-core path must take it */
static __attribute__((noinline)) int bs_chain_par(px_engine *e, const float *in, float *wo, int n)
{
    if (!px_wp4_on || n <= 0 || n > PX_MAX_BLOCK || !bs_l_eligible(e)) return 0;
    bs_l_job *const j = &px_bs_job;
    px_erb_octave *const s = &e->erb_syn;
    px_bsyn *const b = &e->bs;
    const unsigned pos0 = s->pos, pos20 = s->pos2;
    bs_kband_set();
    j->e = e;
    {                                                     /* A: the input half-bands */
        unsigned pos = s->pos, pos2 = s->pos2;
        int st = 0;
        for (int k = 0; k < n; ++k) {
            bs_tick(e, b, in[k]);                         /* (the callers leave it to this path) */
            s->input[pos] = in[k];
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                s->in2[p2] = erb_halfband(s->input, pos, erb_hb);
                if ((p2 & 1) == 0) { j->am[st] = b->am; j->bx[st++] = erb_halfband(s->in2, p2, erb_hb); }
                pos2 = (p2 + 1) & 31;
            }
            pos = (pos + 1) & 31;
        }
        s->pos = pos; s->pos2 = pos2;
        j->nsteps = st;
    }
    /* B: the bands on both cores */
    uint32_t m = px_bs_m;
    if (m > BS_NB) m = BS_NB;
    const uint32_t a0 = px_clock ? px_clock() : 0u;
    int forked = 0;
    if (m < BS_NB) {
        for (unsigned i = m; i < BS_NB; ++i) j->hp[i] = s->half_phase[i];
        j->lo = m; j->hi = BS_NB; j->done = 0; j->tb1 = 0;
        if (px_wp4_fork && px_wp4_fork(px_bs_lane_b, 0u)) forked = 1;
    }
    bs_l_bands(j, 0, m, 0);
    const uint32_t a1 = px_clock ? px_clock() : 0u;
    if (m < BS_NB) {
        unsigned fin = 0;
        if (forked) fin = px_wp4_join() < 0 ? j->done : BS_NB - m;
        if (fin < BS_NB - m) bs_l_bands(j, m + fin, BS_NB, 1);
        for (unsigned i = m; i < BS_NB; ++i) s->half_phase[i] = (uint8_t)j->hp[i];
        if (forked && fin == BS_NB - m && px_clock && j->tb1) {   /* the split's adaptation (px_audio.h wp4_after's rule): the later core gives a band away */
            const uint32_t tm = a1 - a0, th = j->tb1 - a0;
            bs_l_dsum += th - tm;
            bs_l_csum += tm / (m ? m : 1u) + th / (BS_NB - m);
            if (++bs_l_nblk >= 16u) {
                int32_t step = (int32_t)bs_l_dsum / (int32_t)(bs_l_csum ? bs_l_csum : 1u);
                if (step > 3) step = 3; else if (step < -3) step = -3;
                int32_t nm = (int32_t)m + step;
                if (nm < 2) nm = 2; else if (nm > (int32_t)BS_NB - 2) nm = (int32_t)BS_NB - 2;
                px_bs_m = (uint32_t)nm;
                bs_l_dsum = bs_l_csum = bs_l_nblk = 0;
            }
        }
    }
    {                                                     /* the sums, band by band as in bs_bank */
        const float (*const t)[ERB_L_NB][ERB_L_STEPS] = (const float (*)[ERB_L_NB][ERB_L_STEPS])px_wp4_job.bst;
        const int ns = j->nsteps, ng = b->two ? 2 : 1;
        float acc[2][ERB_L_STEPS];
        for (int g = 0; g < 2; ++g) {
            float *const a = acc[g];
            for (int k = 0; k < ns; ++k) a[k] = 0.0f;
            if (g < ng) for (int i = 0; i < BS_NB; ++i) { const float *const v = t[g][i]; for (int k = 0; k < ns; ++k) a[k] += v[k]; }
        }
        for (int k = 0; k < ns; ++k) j->bout[k] = bs_mix(b, acc[0][k], acc[1][k], j->am[k]);
    }
    {                                                     /* C: the output half-bands */
        unsigned pos = pos0, pos2 = pos20;
        int st = 0;
        for (int k = 0; k < n; ++k) {
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                if ((p2 & 1) == 0) s->up2[p2] = j->bout[st++];
                s->up[pos] = (p2 & 1) ? s->up2[(p2 - 15) & 31] : 2.0f * erb_halfband(s->up2, p2, erb_hb);
                pos2 = (p2 + 1) & 31;
            }
            wo[k] = (pos & 1) ? s->up[(pos - 15) & 31] : 2.0f * erb_halfband(s->up, pos, erb_hb);
            pos = (pos + 1) & 31;
        }
    }
    return 1;
}
#endif

/* a state-variable low-pass (Chamberlin, twice per sample for stability up to ~8 kHz) */
static inline float bs_svf(px_bsyn *b, float x, float hz, float damp)
{
    const float w = PI_F * hz * (1.0f / 88200.0f);
    float f = 2.0f * w * (1.0f - w * w * (1.0f / 6.0f)); if (f > 0.9f) f = 0.9f;   /* 2 sin(w), w small */
    for (int r = 0; r < 2; ++r) {
        const float hp = x - b->lo - damp * b->bp;
        b->bp += f * hp; b->lo += f * b->bp;
    }
    return b->lo;
}

/* BAGPIPES' drones, one sample: three saws (their step rounded, polyBLEP) through a one-pole; the bag fills when the guitar sounds and empties slowly */
BS_INL float bs_drones(px_bsyn *b, int open)
{
    static const float lvl[3] = {0.50f, 0.35f, 0.35f};
    const float target = open ? b->drone : 0.0f;
    b->denv += (target - b->denv) * (target > b->denv ? b->datt : b->drel);
    float s = 0.0f;
    for (int j = 0; j < 3; ++j) {
        float p = b->dph[j] + b->dinc[j]; if (p >= 1.0f) p -= 1.0f;
        b->dph[j] = p;
        float v = 2.0f * p - 1.0f;
        if (p < b->dinc[j]) { const float u = p * b->dinv[j]; v -= u + u - u * u - 1.0f; }
        else if (p > 1.0f - b->dinc[j]) { const float u = (p - 1.0f) * b->dinv[j]; v -= u * u + u + u + 1.0f; }
        s += lvl[j] * v;
    }
    b->dlp += (s - b->dlp) * b->dlpk;
    return b->dlp * b->denv;
}

static void bs_setup(px_engine *e, int t, const uint8_t *q)
{
    px_bsyn *b = &e->bs;
    const int ens = q[0] * BS_ENS_N / 101;       /* ENSEMBLE's VOICE */
    const bs_voice *v = t == PX_SYN_BS_ARCADE ? &BS_ARCADE_V : t == PX_SYN_ENSEMBLE ? &BS_ENS[ens].v : t == PX_SYN_CHOIR ? &BS_CHOIR_V : &BS_VOICES[bs_index(t)];
    float wadd[8]; int two = 0;
    const float k0 = f01(q[0]), k1 = f01(q[1]), k2 = f01(q[2]), k3 = f01(q[3]), k4 = f01(q[4]);
    b->family = v->family; b->wave = v->wave; b->formant = v->formant;
    memcpy(b->w, v->w, sizeof b->w);
    const float sr = e->sr;
    b->lvl = v->gain * 2.0f * (k4 < 0.5f ? 4.0f * k4 * k4 : db2lin(12.0f * (k4 - 0.5f)));
    b->tone_hz = 600.0f + 7000.0f * k0 * k0;
    b->att = onepole_k(sr, 0.004f + 0.9f * k1 * k1);           /* ATTACK 4 ms .. 0.9 s */
    b->rel = onepole_k(sr, 0.03f + 2.5f * k2 * k2);            /* RELEASE 30 ms .. 2.5 s */
    b->chorus = 0.0f;
    b->drone = 0.0f;
    if (t == PX_SYN_ENSEMBLE || t == PX_SYN_CHOIR) {           /* VOICE or VOWEL, ATTACK, RELEASE, OCTAVE, LEVEL */
        b->w[0] *= 4.0f * k3 * k3 + (k3 < 0.5f ? 0.0f : 4.0f * (k3 - 0.5f));   /* OCTAVE: the octaves under and over, none .. the voice's own at 50 .. heavy */
        if (t != PX_SYN_ENSEMBLE || ens != BS_BAGPIPES) b->w[2] *= 0.5f + k3;
        if (t == PX_SYN_ENSEMBLE) {
            b->att = onepole_k(sr, BS_ENS[ens].att0 + BS_ENS[ens].att1 * k1 * k1);
            b->tone_hz = BS_ENS[ens].tone; b->chorus = BS_ENS[ens].chorus;
            if (ens == BS_BAGPIPES) {                          /* OCTAVE: the drones, a bass at A2 and two tenors at A3 that beat slowly */
                static const float hz[3] = {110.0f, 219.8f, 220.4f};
                b->drone = 0.34f * k3;
                for (int j = 0; j < 3; ++j) { b->dinc[j] = hz[j] / sr; b->dinv[j] = sr / hz[j]; }
                b->datt = onepole_k(sr, 0.12f); b->drel = onepole_k(sr, 0.35f); b->dlpk = opk(sr, 1800.0f);
            }
            b->hitk = 0.99985f; b->cut0 = 250.0f; b->cut1 = 350.0f; b->cut2 = 8.0f;
        } else {
            const float vp = 4.0f * k0; const int vi = vp >= 3.999f ? 3 : (int)vp; const float vf = vp - (float)vi;
            erb_prepare(e);
            for (int j = 0; j < 3; ++j) {
                static const float Q[3] = {5.0f, 9.0f, 11.0f};
                const float *a = BS_VOWEL2[vi], *z = BS_VOWEL2[vi + 1];
                bq_bandpass(&b->cf[j], erb_rate, a[j] + (z[j] - a[j]) * vf, Q[j]);
                b->cfg[j] = a[3 + j] + (z[3 + j] - a[3 + j]) * vf;
            }
            b->plain = 0.03f; b->tone_hz = 7000.0f; b->chorus = 0.6f;
        }
    }
    if (v->family == BS_CHIP) {                                /* WAVE, ARP, CRUSH, RELEASE, LEVEL */
        const float *a = BS_CHIP_A[q[0] * 3 / 101];
        /* w: 8' = a1, the k-th (k = 2..6, 8) = a_k / 0.6 (bs_bank's harmonic scale); the arpeggio's upper step: k -> 2k */
        float wa[8] = {0, a[0], a[1] / 0.6f, a[2] / 0.6f, a[3] / 0.6f, a[4] / 0.6f, a[5] / 0.6f, 0};
        float wb[8] = {0, 0, a[0] / 0.6f, 0, a[1] / 0.6f, 0, a[2] / 0.6f, a[3] / 0.6f};
        memcpy(b->w, wa, sizeof wa);
        for (int i = 0; i < 8; ++i) wadd[i] = wb[i] - wa[i];
        two = q[1] ? BS_ARP : 0;
        b->arp = q[1] == 0 ? 0.0f : 2.0f * (6.0f + 18.0f * k1);   /* ARP: an octave flip 6..24 times a second (0: off) */
        b->crush_hz = 22050.0f * powf(0.18f, k2);              /* CRUSH: 22 kHz, 16 steps .. 4 kHz, 3 bits */
        b->crush_q = k2 < 0.02f ? 0.0f : powf(2.0f, 7.0f - 5.0f * k2);
        b->att = onepole_k(sr, 0.003f);
        b->rel = onepole_k(sr, 0.02f + 1.2f * k3 * k3);        /* RELEASE 20 ms .. 1.2 s */
        b->tone_hz = 12000.0f; b->chorus = 0.0f;
        b->lvl = v->gain * 2.0f * (k4 < 0.5f ? 4.0f * k4 * k4 : db2lin(12.0f * (k4 - 0.5f)));
    }
    if (v->family == BS_SQUARE) {                              /* CUTOFF, RESONANCE, ENVELOPE, SUB, LEVEL */
        b->cut = 120.0f + 5000.0f * k0 * k0;
        b->damp = 1.6f - 1.45f * k1;
        b->envamt = k2;
        b->sub = k3;
        b->att = onepole_k(sr, 0.0015f);
        b->rel = onepole_k(sr, 0.15f);
        bq_lowpass(&b->sqlp, sr, 700.0f, 0.7f);
    }
    b->lpk = v->family <= BS_CHIP ? opk(sr, b->tone_hz) : 1.0f;
    for (int j = 0; j < 3; ++j) b->cinc[j] = (0.23f + 0.17f * (float)j) / sr;
    b->arp_inc = b->arp / sr; b->xf_inc = (b->arp > 41.7f ? 3.0f * b->arp : 125.0f) / sr;   /* (8 ms, or a third of a step at the fastest) */
    b->crush_inc = b->crush_hz / sr;
    bs_weights(b, two ? wadd : 0, two);
    erb_prepare(e);
}

static void bs_reset(px_engine *e)
{
    memset(&e->erb_syn, 0, sizeof e->erb_syn);
    const float lvl = e->bs.lvl;
    memset(&e->bs, 0, sizeof e->bs);
    e->bs.lvl = lvl; e->bs.since = 1 << 20;   /* (the first pick counts) */ e->bs.sqprev = -1.0f; e->bs.sqff = 1.0f;
}

#if PX_WP4_ERB
static float bs_wv[PX_MAX_BLOCK];                        /* v107: the bank's output for the whole call, from both cores (static: not on CPU1's 2.8 KB stack) */
#endif
/* over a block: the SYN input in, the synth out (no guitar unless the type mixes some in) */
static void bs_run(px_engine *e, int t, float *xb, int n, float strim)
{
    px_bsyn *b = &e->bs;
    const float sr = e->sr;
#if PX_WP4_ERB
    float *const wv = bs_wv;
    const int par = bs_chain_par(e, xb, wv, n);
#else
    const int par = 0; float *const wv = xb;
#endif
    for (int k = 0; k < n; ++k) {
        const float x = xb[k], a = x < 0.0f ? -x : x;
        /* the guitar's own envelopes: fast / slow (picks), the recent peak (the gate closes 22 dB under it) */
        b->fast += (a - b->fast) * 0.0224f; b->slow += (a - b->slow) * 0.0011f;
        b->peak = b->fast > b->peak ? b->fast : b->peak * 0.99995f;
        const int pick = b->fast > 1.8f * b->slow && b->fast > 2e-3f && b->since > 2646;
        if (pick) { b->since = 0; b->hit = 1.0f; }
        if (b->since < (1 << 30)) b->since++;
        const int open = b->fast > 1.5e-3f && b->fast > 0.08f * b->peak;
        float y = 0.0f;
        if (b->family <= BS_CHIP) {
            if (!par) bs_tick(e, b, x);
            float w = par ? wv[k] : bs_chain(e, x);
            /* hold: the wet levelled by a slow follower (an organ / bowed tone does not decay as a string does) */
            const float wa = w < 0.0f ? -w : w;
            b->agc += (wa - b->agc) * (wa > b->agc ? 0.004f : 0.0003f);
            float g = 0.12f / (b->agc + 0.02f); if (g > 6.0f) g = 6.0f;
            const float target = (open ? 1.0f : 0.0f);
            b->env += (target - b->env) * (target > b->env ? b->att : b->rel);
            if (b->family == BS_BRASS) {               /* the section speaks: brightness opens on the attack, then settles */
                b->hit *= b->hitk;
                const float c = (b->cut0 + b->cut1 * b->env) * (1.0f + b->cut2 * b->hit);
                w = bs_svf(b, px_tanh(w * g * 1.5f), c, 0.9f) * 0.8f; g = 1.0f;
            }
            y = w * g * b->env;
            if (b->drone > 0.0f) y += bs_drones(b, open);
            if (b->family == BS_CHIP) {
                if (b->crush_q > 0.0f) {               /* sample and hold, then the steps */
                    b->hph += b->crush_inc;
                    b->tagc += ((y < 0.0f ? -y : y) - b->tagc) * 0.0005f;   /* the steps sized to the voice's level (3 x its mean): 3 bits still sound */
                    if (b->hph >= 1.0f) {
                        b->hph -= 1.0f;
                        const float fs = 3.0f * b->tagc + 1e-4f, v = y / fs * b->crush_q;
                        b->hold = (float)(int)(v + (v >= 0.0f ? 0.5f : -0.5f)) / b->crush_q * fs;
                    }
                    y = b->hold;
                }
            }
        } else {                                         /* SQUARE family: the original Square's crossings */
            b->env += (a - b->env) * (a > b->env ? b->att : b->rel);
            const float s = bq_run(&b->sqlp, x), h = b->env * 0.1f;
            if (b->sqprev <= 0.0f && s > h) { b->sqprev = 1.0f; b->sqff = -b->sqff; }
            else if (b->sqprev > 0.0f && s < -h) b->sqprev = -1.0f;
            float osc = b->sqprev + b->sub * b->sqff;
            b->hit *= 0.9997f;
            float lvl = b->env * 6.0f; lvl = lvl / (1.0f + lvl);
            if (b->wave == 2) {                          /* flute: the square rounded by a leaky integrator, levelled, a breath */
                b->tri += (osc - b->tri) * 0.03f;
                b->tagc += (px_abs(b->tri) - b->tagc) * 0.001f;
                osc = b->tri / (b->tagc + 0.05f) * 0.5f;
                /* the breath: all of it on ENVELOPE (0 = a clean note), a soft puff on the pick and a little under the note,
                 * the noise darkened by a one-pole (~1.8 kHz) so it reads as air, not hiss */
                b->noise = b->noise * 1664525u + 1013904223u;
                b->nlp += (((float)(int32_t)b->noise * (1.0f / 2147483648.0f)) - b->nlp) * 0.25f;
                osc += b->nlp * 0.12f * b->envamt * (0.25f + 0.75f * b->hit * b->hit);
            }
            const float base = b->wave == 1 ? b->cut * 0.4f : b->cut;
            const float c = base * (1.0f + (b->wave == 1 ? 3.0f : 8.0f) * b->envamt * (b->wave == 0 ? b->hit + 0.3f * lvl : lvl));
            y = bs_svf(b, osc, c > 12000.0f ? 12000.0f : c, b->damp) * lvl * 0.5f;
            if (b->wave == 0) y += 0.15f * x;            /* a little guitar through, for the pick */
        }
        b->lp += (y - b->lp) * b->lpk;
        y = b->lp;
        /* CHORUS (pads): three moving taps 7..20 ms */
        if (b->chorus > 0.0f && b->family <= BS_BRASS) {
            b->cbuf[b->cw & (BS_CHORUS_N - 1)] = y;
            float acc = 0.0f;
            for (int j = 0; j < 3; ++j) {
                b->cph[j] += b->cinc[j]; if (b->cph[j] >= 1.0f) b->cph[j] -= 1.0f;
                const float d = (7.0f + 4.0f * (float)j + 4.0f * lfo_tri(b->cph[j])) * 0.001f * sr;
                const int di = (int)d; const float fr = d - (float)di;
                const float d0 = b->cbuf[(b->cw - di) & (BS_CHORUS_N - 1)], d1 = b->cbuf[(b->cw - di - 1) & (BS_CHORUS_N - 1)];
                acc += d0 + fr * (d1 - d0);
            }
            b->cw++;
            y = y * (1.0f - 0.5f * b->chorus) + acc * 0.33f * b->chorus;
        }
        xb[k] = y * b->lvl * strim;
    }
}
