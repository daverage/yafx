/* OpenPocket — guitar sound engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * px_sharm.h — PITCH SMART HARMONY: an intelligent (diatonic) harmonizer. Included by px_dsp.c.
 *   It follows the note you play (MONO SYNTH's tracker, px_mono.h) and picks the interval that stays in KEY and SCALE, so a +3RD is major
 *   on one note and minor on the next, as a second guitarist would play it. INTERVAL reaches 3rds, 4ths, 5ths, 6ths, 7ths and the octave,
 *   up and down. The added note comes from PITCH SHIFT's time-domain voice (engine/wp10/px_tdshift.h), which follows bends and vibrato.
 *   At a pick the added note waits (at most ~30 ms) for the new pitch, so a wrong interval is not heard while the tracker catches up.
 *   A note outside the scale takes the shift of the scale note below it (a passing note moves in parallel). Play single notes.
 */
#define SH_NSCALE 5
#define SH_NIVL 12
static const uint8_t SH_SCALE[SH_NSCALE][7] = {
    {0, 2, 4, 5, 7, 9, 11},                            /* MAJOR */
    {0, 2, 3, 5, 7, 8, 10},                            /* MINOR (natural) */
    {0, 2, 3, 5, 7, 9, 10},                            /* DORIAN */
    {0, 2, 4, 5, 7, 9, 10},                            /* MIXOLYDIAN */
    {0, 2, 3, 5, 7, 8, 11},                            /* HARMONIC MINOR */
};
static const int8_t SH_STEP[SH_NIVL] = {-7, -6, -5, -4, -3, -2, 2, 3, 4, 5, 6, 7};   /* scale steps */
/* (the value texts: px_dsp.c, SH_SCALE_TXT_ and SH_IVL_TXT_) */
static inline int sh_key(int v) { return (v > 100 ? 100 : v) * 12 / 101; }
static inline int sh_scale(int v) { return (v > 100 ? 100 : v) * SH_NSCALE / 101; }
static inline int sh_ivl(int v) { return (v > 100 ? 100 : v) * SH_NIVL / 101; }
/* the shift in semitones for a played note (MIDI number), in key and scale, steps scale degrees away */
static int sh_shift(int note, int key, int scale, int steps)
{
    const uint8_t *s = SH_SCALE[scale];
    const int pc = ((note - key) % 12 + 12) % 12;
    int d = 0;
    for (int i = 0; i < 7; i++) if (s[i] <= pc) d = i;  /* the scale note at or below */
    const int t = d + steps, oct = t >= 0 ? t / 7 : -((-t + 6) / 7), di = t - 7 * oct;
    return (int)s[di] + 12 * oct - (int)s[d];
}
static void sh_set(px_sharm *h, float sr, const uint8_t *q)   /* KEY, SCALE, INTERVAL, MIX, GLIDE */
{
    const int steps = SH_STEP[sh_ivl(q[2])];
    if (h->init && (steps < 0) != (h->steps < 0)) h->duck = 200;   /* from above to below or back: out and in again (4.5 ms), as the shifter's filter is switched there; it clicked */
    h->key = (uint8_t)sh_key(q[0]); h->scale = (uint8_t)sh_scale(q[1]); h->steps = (int8_t)steps;
    h->mix = f01(q[3]) * 1.1f;
    h->glk = onepole_k(sr, 0.0015f + f01(q[4]) * f01(q[4]) * 0.15f);
    h->sr = sr;
    if (!h->init) {                                    /* from silence */
        px_mono *m = &h->m;
        bq_lowpass(&m->dl[0], sr, 1500.0f, 0.5412f); bq_lowpass(&m->dl[1], sr, 1500.0f, 1.3066f); bq_highpass(&m->hp, sr, 55.0f, 0.7071f);
        m->since = 1 << 20; m->lag = MO_LMAX + 1; h->note = -1; h->g = 0.0f; h->rt = 1.0f; h->init = 1;
    }
    if (h->note >= 0) h->rt = expf((float)sh_shift(h->note, h->key, h->scale, h->steps) * 0.05776227f);
}
/* the tracker and the note: called for every sample; returns the added note's gain target (0 while a new note is not known yet) */
static inline void sh_note(px_sharm *h, const float T0)   /* after a kept sample's tracker step: the note it names (T0: the period before the step) */
{
    px_mono *m = &h->m;
    {
        if (m->ok && m->T > 0.0f && (m->T != T0 || h->note < 0 || h->pend)) {
            const float midi = 69.0f + 17.3123405f * logf(h->sr / (4.0f * m->T * 440.0f));   /* 12 / ln 2 */
            const int n = (int)(midi + 0.5f);
            if (h->note < 0 || px_abs(midi - (float)h->note) > 0.65f || (h->pend && m->T != h->T0)) {   /* hysteresis: a bend does not flip the note */
                if (n != h->note) { h->note = n; h->rt = expf((float)sh_shift(n, h->key, h->scale, h->steps) * 0.05776227f); }
            }
            if (h->pend && m->T != h->T0) h->pend = 0;
        }
    }
}
/* the envelopes, the pick and the gate of one sample (a is |x|) */
static inline float sh_env(px_sharm *h, const float a)
{
    px_mono *m = &h->m;
    m->fast += (a - m->fast) * 0.0224f;                /* the pick (as MONO SYNTH's) */
    m->peak = m->fast > m->peak ? m->fast : m->peak * 0.99995f;
    m->pk = a > m->pk ? a : m->pk * 0.9995f;
    m->slow += (m->pk - m->slow) * 0.0011f;
    if (m->pk < 1.3f * m->slow || m->pk < 1e-3f) m->arm = 1;
    if (m->arm && m->pk > 1.8f * m->slow && m->pk > 2e-3f && m->since > 2646) { m->since = 1; m->arm = 0; h->pend = 1; h->T0 = m->T; h->wait = 0; }
    if (m->since < (1 << 20)) m->since++;
    const int open = m->fast > 1.5e-3f && m->fast > 0.08f * m->peak;
    if (!open) { if (m->rest < (1 << 20)) m->rest++; if (m->rest > 882 && m->ok) { m->ok = 0; m->cnt = 0; m->cand = 0.0f; } }
    else if (m->ok) m->rest = 0;
    if (h->pend && ++h->wait > 1400) h->pend = 0;     /* ~30 ms: the same note picked again */
    if (h->duck) { h->duck--; return 0.0f; }
    return h->pend || h->note < 0 ? 0.0f : 1.0f;
}
static inline float sh_track(px_sharm *h, float x)
{
    px_mono *m = &h->m;
    const float d = bq_run(&m->dl[1], bq_run(&m->dl[0], bq_run(&m->hp, x)));
    if (++m->dec >= 4) {
        m->dec = 0; const float T0 = m->T; mo_track(m, d, 1);  /* Same hybrid corrections as MONO SYNTH. */
        sh_note(h, T0);
    }
    return sh_env(h, px_abs(x));
}
/* one block: the guitar at full level plus the added note at MIX */
static __attribute__((noinline)) void sh_run(px_engine *e, float *xb, int n, float strim)
{
    px_sharm *h = &e->sh; PX_BASE(h); td_t *dt = &e->dt; PX_BASE(dt); float r = e->ps_r;
    if (r <= 0.0f) r = h->rt;
    {   /* the anti-alias low-pass for the higher of the ratio and its target (as td_aa_track, which only the runs build has) */
        const float rm = r > h->rt ? r : h->rt;
        if (rm > 1.0f) { if (px_abs(rm - e->dt_rm) > 0.004f * rm) { td_lowpass(dt, 0.45f / rm); e->dt_rm = rm; } }
        else if (e->dt_rm > 1.0f) { for (int k = 0; k < 5; ++k) dt->aab[k] = 0.0f; dt->aaz[0] = dt->aaz[1] = 0.0f; e->dt_rm = 1.0f; }
    }
#if PX_WP4_ERB
    mo_pctx px; const mo_plan *pl = n >= 16 ? mo_par_begin(&h->m, xb, n, &px) : 0;   /* 0.19.9: the tracker's lags on two cores (px_mono.h) */
#endif
    for (int k = 0; k < n; ++k) {
        const float x = xb[k];
        float gt;
#if PX_WP4_ERB
        if (pl) {
            if (((pl->dec0 + k + 1) & 3) == 0) {
                const float T0 = h->m.T;
                if (k == pl->judge_k) mo_par_judge(&h->m, pl, &px, 1);
                sh_note(h, T0);
            }
            gt = sh_env(h, px_abs(x));
        } else
#endif
        gt = sh_track(h, x);
        h->g += (gt - h->g) * (gt > h->g ? 0.01f : 0.03f);   /* in over ~2 ms, out over ~0.7 ms */
        r += (h->rt - r) * (h->g < 0.05f ? 1.0f : h->glk);   /* while it is silent the voice jumps to the new interval */
        td_set_ratio(dt, r);
        const float wet = td_sample(dt, x);
        xb[k] = (x + wet * h->mix * h->g) * strim;
    }
    e->ps_r = r; e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f;
}
