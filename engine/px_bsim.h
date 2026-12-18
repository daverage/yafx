/* OpenPocket — guitar sound engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * px_bsim.h — PITCH BASS SIM: a guitar as an electric bass. Included by px_dsp.c after px_acsim.h (as_log2, as_exp2, as_pick3).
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
typedef struct { float g, f1, q1, db1, f2, q2, db2, fs, dbs; } bg_model;
static const bg_model BG_MODEL[3] = {
    {-0.52f, 767.0f, 1.05f,  4.31f, 3690.0f, 0.72f, 10.00f, 2038.0f, 11.13f},   /* JAZZ */
    {-5.84f, 546.0f, 0.40f, 12.00f, 1401.0f, 1.80f, -3.18f,  900.0f,  5.41f},   /* VINTAGE */
    { 3.32f, 913.0f, 0.40f, -12.0f, 2285.0f, 0.78f, -12.0f,  900.0f, -8.78f},   /* FLATS */
};
#define BG_CR 32                                        /* samples between two looks at the levels */
#define BG_GL 8                                         /* and between two steps of a filter that glides */
#define BG_PK_MIN -9.0f                                 /* log2: a note's peak is never taken as under -54 dBFS */

#define BG_NF_MIN -16.0f                                /* log2: the noise over 2 kHz is never taken as under this, nor over: */
#define BG_NF_MAX -12.0f

static inline float bg_clip01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
static void bg_set(px_bg *b, float sr, const uint8_t *q)
{
    const bg_model *m = &BG_MODEL[as_pick3(f01(q[0]))];
    const float a = 2.0f * f01(q[2]) - 1.0f;
    bq_peak(&b->eq_t[0], sr, m->f1, m->q1, m->db1);
    bq_peak(&b->eq_t[1], sr, m->f2, m->q2, m->db2);
    bq_highshelf(&b->eq_t[2], sr, m->fs, m->dbs);
    bq_lowpass(&b->eq_t[3], sr, 300.0f * powf(40.0f, f01(q[1])), 0.7071f);
    b->atk = a < 0.0f ? 0.7f * a : 2.5f * a;
    b->cut_max = 0.645f * bg_clip01((f01(q[1]) - 0.5f) * 2.0f);  /* up to -9 dB at fully open TONE */
    b->sus = 0.8f * f01(q[3]);
    b->lvl_t = db2lin((f01(q[4]) - 0.5f) * 24.0f + m->g);
    if (b->lvl == 0.0f) {                              /* from silence */
        const float cr = sr / (float)BG_CR;
        for (int i = 0; i < 4; i++) b->eq[i] = b->eq_t[i];
        bq_lowpass(&b->lo, sr, 1000.0f, 0.7071f);
        bq_highpass(&b->hp, sr, 2000.0f, 0.7071f);
        /* Bilinear one-pole. At full cut the pole sits at sqrt(0.355) times the shelf midpoint.
         * Small-angle approximation for tan(pi*f/sr), only used at setup. */
        const float pole = 3.141593f * 0.596f * 1500.0f / sr;
        b->shelf_k = b->shelf_min = pole / (1.0f + pole);
        b->shelf_max = (2.0f * pole) / (1.0f + 2.0f * pole);
        b->nf = BG_NF_MIN; b->knf = onepole_k(cr, 0.3f); b->kho = onepole_k(cr, 0.001f); b->khc = onepole_k(cr, 0.040f);
        b->kef = onepole_k(sr, 0.008f); b->klt = onepole_k(cr, 0.008f);
        b->ktu = onepole_k(cr, 0.001f); b->ktd = onepole_k(cr, 0.025f);
        b->ksu = onepole_k(cr, 0.120f); b->ksd = onepole_k(cr, 0.005f);
        b->khd = onepole_k(cr, 0.020f); b->kl = onepole_k(cr, 0.010f);
        b->pd = 0.3322f / cr;                          /* the peak falls by 2 dB/s */
        b->glide = (int)(0.030f * sr / (float)BG_GL + 0.5f);
        b->lt = -23.0f; b->pk = BG_PK_MIN;
        b->lvl = b->gl = b->gh = b->lvl_t;
    } else b->left = b->glide;
}
/* Keep the control-rate shelf calculation outside the limited RAM code window. */
static __attribute__((noinline)) void bg_shelf_tick(px_bg *b, float lf, float lh)
{
    /* From -36 to -12 dB of relative treble, move the midpoint from 1.5 to 3 kHz.
     * Discount the noise floor on quiet tails. Open quickly for picks, settle over 40 ms. */
    const float bright = bg_clip01((lh - lf + 6.0f) * 0.25f) * bg_clip01(lh - b->nf - 1.5f);
    const float target = b->shelf_min + bright * (b->shelf_max - b->shelf_min);
    b->shelf_k += (target - b->shelf_k) * b->khc;
    const float cut = b->cut_max * (1.0f - b->tr) * bg_clip01(lf + 11.0f);
    b->dcut = (cut - b->cut) * (cut < b->cut ? (b->tr > 0.1f ? b->kho : b->kl) : b->khc) * (1.0f / BG_CR);
}

static void bg_tick(px_bg *b)                          /* the gains for the next BG_CR samples */
{
    const float lf = as_log2(b->ef + 1e-7f);
    b->lt += (lf - b->lt) * b->klt;
    const float w = lf > -10.3f ? bg_clip01(lf - b->lt - 0.3f) : 0.0f;   /* how fast the level rises: 1 = a pick */
    b->tr += (w - b->tr) * (w > b->tr ? b->ktu : b->ktd);
    b->pk -= b->pd;
    if (w > 0.3f) b->pk += (lf - b->pk) * 0.2f;         /* a new note, softer than the last: its own peak */
    if (lf > b->pk) b->pk = lf;
    if (b->pk < BG_PK_MIN) b->pk = BG_PK_MIN;
    const float fall = b->pk - lf;
    float up = b->sus * fall;
    if (up > 2.0f) up = 2.0f;
    up *= bg_clip01((5.8f - fall) * 0.4f) * bg_clip01((lf + 11.0f) * 0.67f);   /* 20 dB down it lets go, at 35 dB it is gone; nothing under -66 dBFS */
    b->su += (up - b->su) * (up > b->su ? b->ksu : b->ksd);
    float hd = 0.25f * fall + (lf < -10.5f ? -10.5f - lf : 0.0f);
    if (hd > 3.5f) hd = 3.5f;
    b->hd += (hd - b->hd) * b->khd;
    const float lh = as_log2(b->eh + 1e-7f);
    if (lf < -10.5f) {                                 /* nothing is played: this is the noise */
        b->nf += (lh - b->nf) * b->knf;
        b->nf = b->nf < BG_NF_MIN ? BG_NF_MIN : b->nf > BG_NF_MAX ? BG_NF_MAX : b->nf;
    }
    float ho = 2.0f * (b->nf + 1.5f - lh);             /* 9 dB over the noise the top begins to close, 2 dB more for each dB */
    ho = ho < 0.0f ? 0.0f : ho > 4.0f ? 4.0f : ho;
    b->ho += (ho - b->ho) * (ho < b->ho ? b->kho : b->khc);
    bg_shelf_tick(b, lf, lh);
    b->lvl += (b->lvl_t - b->lvl) * b->kl;
    const float gl = as_exp2(b->su) * b->lvl, gh = b->lvl * as_exp2(-b->hd - b->ho) * (1.0f + b->tr * b->atk);
    b->dl = (gl - b->gl) * (1.0f / BG_CR); b->dh = (gh - b->gh) * (1.0f / BG_CR);
}
static __attribute__((noinline)) void bg_run(px_bg *b, float *restrict x, int n, float strim)
{
    for (int at = 0; at < n;) {
        if (b->cr <= 0) { b->cr = BG_CR; bg_tick(b); }
        int m = b->cr < n - at ? b->cr : n - at;
        if (b->left > 0) {                             /* a turned MODEL or TONE: small steps (a whole BG_CR was heard as a tick on a low note) */
            const float g = 1.0f / (float)b->left--;
            for (int i = 0; i < 4; i++) bq_glide(&b->eq[i], &b->eq_t[i], g);
            if (m > BG_GL) m = BG_GL;
        }
        float *y = x + at, ef = b->ef, eh = b->eh, gl = b->gl, gh = b->gh;
        const float kef = b->kef, dl = b->dl, dh = b->dh;
        for (int k = 0; k < m; k++) { ef += (px_abs(y[k]) - ef) * kef; const float t = bq_run(&b->hp, y[k]); eh += (px_abs(t) - eh) * kef; }   /* the level before the EQ: the same for every MODEL */
        bq_block2(&b->eq[0], &b->eq[1], y, m);
        bq_block2(&b->eq[2], &b->eq[3], y, m);
        for (int k = 0; k < m; k++) {
            const float l = bq_run(&b->lo, y[k]);       /* (a low-pass, the top the rest: the top's gain then reaches all of the top) */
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
