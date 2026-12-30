/* OpenPocket — guitar sound engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * px_feedback.h — SFX FEEDBACK v2: amp-and-guitar feedback as a regenerative loop on the string's own partials (research: docs/research/FEEDBACK-HOW-OTHERS-WORK.md).
 *   Four narrow resonators sit on the 1st..4th harmonic of the played note (the tracker's pitch). They are fed by the guitar and by their own clipped sum
 *   (the amplifier in the loop), so the partial that is sounding is the string's own, boosted, never a generated tone. The loop gain climbs over BLOOM;
 *   the clipper's compression makes the partials compete: the one with the most coupling takes over and holds, and the couplings drift slowly (the guitar
 *   moving in front of the amp), so in AUTO (natural) the sound hops now and then to another partial, as real feedback does. ROOT/2ND/3RD/4TH pin one.
 *   TOLERANCE is the resonators' width: tight follows the string exactly and loses a bend, wide forgives bends and vibrato. A new note drops the gain and re-tunes.
 *   With LEVEL 0 (the momentary stomp not held) nothing runs, not even the tracker.
 */
#define FBK_G1 1.12f                                   /* the loop gain: above 1 from the first moment, so the partial is already in the loop (hidden) when the swell starts */
#define FBK_R0 0.01f                                   /* the swell starts at -40 dB and rises in dB steadily (linear in dB sounds like a natural swell) */
#define FBK_IN 0.35f                                   /* the guitar's drive into the loop */
#define FBK_K 2.0f                                     /* the output tap's scale */
static void fbk_set(px_engine *e, float sr, const uint8_t *q)   /* LEVEL, BLOOM, HARMONIC, TOLERANCE, RELEASE */
{
    px_fbk *f = &e->fbk;
    f->sr = sr;
    f->level = f01(q[0]) * 0.75f;
    f->ru = expf(4.6051702f / (sr * (0.05f + 3.95f * f01(q[1]) * f01(q[1]))));   /* per sample: -40 dB to 0 dB over BLOOM, 50 ms to 4 s */
    f->rd = expf(-4.6051702f / (sr * 0.7f));           /* the swell out: 40 dB in 0.7 s */
    f->rdf = expf(-4.6051702f / (sr * 0.04f));         /* a new note: the old feedback leaves in 40 ms */
    f->mode = (q[2] > 100 ? 100 : q[2] + 12) / 25;     /* AUTO (natural), ROOT, 2ND, 3RD, 4TH */
    f->tone = 40.0f - 32.0f * f01(q[3]);               /* the resonators' Q: 40 tight .. 8 forgiving */
    f->hold_s = (0.3f + 5.7f * f01(q[4])) * sr;        /* how long the loop keeps going after the string is gone */
    if (!f->init) {
        px_mono *m = &f->m;
        bq_lowpass(&m->dl[0], sr, 1500.0f, 0.5412f); bq_lowpass(&m->dl[1], sr, 1500.0f, 1.3066f); bq_highpass(&m->hp, sr, 55.0f, 0.7071f);
        m->since = 1 << 20; m->lag = MO_LMAX + 1; f->rng = 0x1234567u; f->init = 1;
    }
}
/* the resonators' coefficients for the harmonic h (1..4) of f0 (0 weight outside the range or the pinned mode) */
static __attribute__((noinline)) void fbk_tune(px_fbk *f)
{
    for (int c = 0; c < 4; ++c) {
        const float fc = f->f0s * (float)(c + 1);
        if (fc > 2600.0f || (f->mode && c != f->mode - 1)) { f->wt[c] = 0.0f; f->on[c] = 0; continue; }
        f->on[c] = 1;
        if (px_abs(fc - f->fa[c]) > 0.0004f * fc) {
            f->fa[c] = fc;
            const float w = 6.2831853f * fc / f->sr, al = sinf(w) / (2.0f * f->tone), n = 1.0f / (1.0f + al);
            f->b0[c] = al * n; f->a1[c] = -2.0f * cosf(w) * n; f->a2[c] = (1.0f - al) * n;
        }
        float w = 1.15f;
        if (!f->mode) {
            const float r = fc * (1.0f / 700.0f), lr = logf(r);                       /* the amp and the room favour the partials around 700 Hz */
            const float d = f->dr[c];
            w = (1.0f / (1.0f + 0.25f * lr * lr)) * (1.0f + d + 0.5f * d * d) * 1.35f;
        }
        f->wt[c] = w;
    }
}
static __attribute__((noinline)) void fbk_run(px_engine *e, float *xb, int n, float strim)
{
    px_fbk *f = &e->fbk; PX_BASE(f); px_mono *m = &f->m; PX_BASE(m);
    if (f->level <= 0.0f) { f->G = 0.0f; f->hold = 0.0f; f->ctr = 0; return; }   /* the stomp not held, or LEVEL 0: no work, the guitar passes */
#if PX_WP4_ERB
    /* 0.19.9: the tracker's lags on two cores (px_mono.h) in a block where its gate (below) is open at every kept sample: since only falls (to 1, at a pick) or grows by one a sample */
    mo_pctx px; const mo_plan *pl = n >= 16 && m->since + (unsigned)n + 1u < 22050u ? mo_par_begin(m, xb, n, &px) : 0;
#endif
    for (int k = 0; k < n; ++k) {
        const float x = xb[k], a = px_abs(x);
        {   /* the tracker, as sh_track's (without the note) */
#if PX_WP4_ERB
            if (pl) { if (((pl->dec0 + k + 1) & 3) == 0 && k == pl->judge_k) mo_par_judge(m, pl, &px, 1); }
            else
#endif
            {
            const float d = bq_run(&m->dl[1], bq_run(&m->dl[0], bq_run(&m->hp, x)));
            if (++m->dec >= 4) { m->dec = 0; if (!m->ok || m->since < 22050) mo_track(m, d, 1); }
            }   /* once locked, the tracker sleeps from 0.5 s after the note: the loop holds its note, as the FB-2 does (a new pick wakes it) */
            m->fast += (a - m->fast) * 0.0224f;
            m->peak = m->fast > m->peak ? m->fast : m->peak * 0.99995f;
            m->pk = a > m->pk ? a : m->pk * 0.9995f;
            m->slow += (m->pk - m->slow) * 0.0011f;
            if (m->pk < 1.3f * m->slow || m->pk < 1e-3f) m->arm = 1;
            if (m->arm && m->pk > 1.8f * m->slow && m->pk > 2e-3f && m->since > 2646) { m->since = 1; m->arm = 0; f->T0 = m->T; f->snap = 1; f->dn = 1; }   /* a new note: the old feedback leaves, the new one swells */
            if (m->since < (1 << 20)) m->since++;
            const int open = m->fast > 1.5e-3f && m->fast > 0.08f * m->peak;
            if (!open) { if (m->rest < (1 << 20)) m->rest++; if (m->rest > 882 && m->ok) { m->ok = 0; m->cnt = 0; m->cand = 0.0f; } }
            else if (m->ok) m->rest = 0;
        }
        if (m->ok && m->T > 0.0f && !m->rest) {
            const float f0 = f->sr / (4.0f * m->T);
            if (f->f0s <= 0.0f || (f->snap && (m->T != f->T0 || m->since > 1400))) { f->f0s = f0; f->snap = 0; }
            else f->f0s += (f0 - f->f0s) * 0.01f;
        }
        if (m->fast > 2e-3f) f->hold = f->hold_s; else if (f->hold > 0.0f) f->hold -= 1.0f;
        const int active = f->f0s > 0.0f && f->hold > 0.0f;
        if (m->since == 1500) f->lref = m->peak;      /* how hard the note was played (its attack is over): the feedback's top level follows it */
        if (f->dn && f->rp <= FBK_R0) f->dn = 0;
        if (active && !f->dn) { f->rp = f->rp < FBK_R0 ? FBK_R0 : f->rp * f->ru; if (f->rp > 1.0f) f->rp = 1.0f; }
        else { f->rp *= f->dn ? f->rdf : f->rd; if (f->rp < 0.002f) f->rp = 0.0f; }
        f->G = f->rp > 0.0f || active ? FBK_G1 : 0.0f;
        if (f->f0s <= 0.0f || f->G <= 0.0f) { f->s = 0.0f; f->rp = 0.0f; for (int c = 0; c < 4; ++c) f->z1[c] = f->z2[c] = 0.0f; continue; }
        if (f->ctr-- <= 0) {                           /* control rate: the couplings drift, the resonators follow the pitch */
            f->ctr = 15;
            for (int c = 0; c < 4; ++c) {
                f->rng = f->rng * 1664525u + 1013904223u;
                const float r = (float)(int)(f->rng >> 16) * (1.0f / 32768.0f) - 1.0f;      /* -1..1 */
                f->dr[c] += 0.0085f * r - 0.0003f * f->dr[c];
            }
            fbk_tune(f);
        }
        float u = FBK_IN * x + f->G * f->s;
        u = u > 1.0f ? 1.0f : u < -1.0f ? -1.0f : u;
        u = u - u * u * u * 0.33333334f;               /* the amplifier: a cubic soft clip */
        float s = 0.0f;
        for (int c = 0; c < 4; ++c) {
            if (!f->on[c]) continue;
            const float y = f->b0[c] * u + f->z1[c];
            f->z1[c] = f->z2[c] - f->a1[c] * y;
            f->z2[c] = -f->b0[c] * u - f->a2[c] * y;
            s += f->wt[c] * y;
        }
        f->s = s;
        xb[k] = (x + f->level * FBK_K * f->lref * f->rp * s) * strim;
    }
}
