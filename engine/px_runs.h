/* SPDX-License-Identifier: GPL-3.0-only
 * Effects over the block: one loop per type, decided once a block, the state in locals (included by px_dsp.c).
 *
 * Until 0.14.0 these types ran sample by sample inside px_engine_part, which chose the block and the type again at every sample. That cost more than most
 * of the effects: a taken branch is about 6 cycles and a call 90 (docs/HARDWARE-HANDBOOK.md), and in so large a function nearly every value went back to
 * memory. Biquads in a row go through bq_block2, two at a time, as the EQ's and the cabinet's do. The arithmetic of each sample, and its order, is
 * unchanged: the output is bit for bit the same (tests/equiv.sh). */
#define RUN_LOOP(EXPR) do { for (int k = 0; k < n; k++) { const float x = xb[k]; xb[k] = (EXPR) * strim; } } while (0)

/* ---- PRE / BOOST ---- */
static __attribute__((noinline)) void ap_block(px_ap *a, float *restrict xb, int n, float *restrict tr, float *restrict dyn)   /* ACOUSTIC PRE (tr, dyn: n floats of scratch) */
{
    const int dq = a->amt > 0.01f;                     /* the attack follows the fast level over the slow one; noise under -60 dB does not count */
    {
        float ef = a->ef, es = a->es, t = a->tr;
        const float kef = a->kef, kes = a->kes, kta = a->kta, ktr = a->ktr;
        for (int k = 0; k < n; k++) {
            const float ax = px_abs(xb[k]);
            ef += (ax - ef) * kef; es += (ax - es) * kes;
            if (!dq) continue;
            const float want = ef > 0.001f ? (ef / (es + 1e-4f) - 1.3f) * (1.0f / 1.5f) : 0.0f, w = want < 0.0f ? 0.0f : want > 1.0f ? 1.0f : want;
            t += (w - t) * (w > t ? kta : ktr);
            tr[k] = t;
        }
        a->ef = ef; a->es = es; a->tr = t;
    }
    bq_block2(&a->hp, &a->dq1, xb, n);
    bq_block(&a->dq2, xb, n);
    if (dq) {
        for (int k = 0; k < n; k++) dyn[k] = xb[k];
        bq_block(&a->dyn, dyn, n);
        for (int k = 0; k < n; k++) xb[k] += tr[k] * (dyn[k] - xb[k]);
    }
    bq_block2(&a->b1, &a->b2, xb, n);
    if (a->notch) bq_block(&a->nt, xb, n);
    float lvl = a->lvl;
    const float lvl_t = a->lvl_t, kl = a->kl;
    for (int k = 0; k < n; k++) { lvl += (lvl_t - lvl) * kl; xb[k] *= lvl; }
    a->lvl = lvl;
}
static __attribute__((noinline)) void signature_block(px_signature *s, float *restrict xb, int n)
{
    bq_block2(&s->low, &s->mid, xb, n);
    bq_block(&s->body, xb, n);
    float lp0 = s->color_lp[0], lp1 = s->color_lp[1], env = s->env, post = s->post, dc = s->color_dc, rich = s->richness, fast = s->fast, slow = s->slow, punch = s->punch;
    const float color_k = s->color_k, env_k = s->env_k, post_k = s->post_k, dc_k = s->dc_k, glide_k = s->glide_k, fast_k = s->fast_k, slow_k = s->slow_k;
    const float rich_t = s->richness_target, punch_t = s->punch_target;
    const float *const ep = s->ep;
    for (int k = 0; k < n; k++) {
        float y = xb[k];
        /* v99: the EP Booster V2's JFET stage, driven at a reference playing level: the drive follows the playing level (v98) so the stage sees a solid pick
         * (0.3 V peak of pickup EMF, mean |x| 0.0955 engine units at 2 V per unit) at any level; a pick above the running level goes further into the curve */
        lp0 += color_k * (y - lp0);
        lp1 += color_k * (lp0 - lp1);
        /* v99: the floor 0.003 -> 0.0006 and the cap 12 -> 1000: a re-amp at about -55 dBFS RMS (engine units) got 15 % of the colour on the pedal
         * (docs/SIGNATURE.md); now the same from -20 to about -65 dBFS */
        const float ay = px_abs(y);
        env += env_k * (ay - env);
        float gn = 0.0955f / (env + 0.0003f); if (gn > 1000.0f) gn = 1000.0f; if (gn < 1.0f) gn = 1.0f;
        const float vg = lp1 * gn * 2.0f;              /* gate volts (2 V of pickup EMF per engine unit, PXP_EMF_PER_UNIT) */
        float t = (vg + SIG_EP_VMAX) * ((float)(PX_SIG_EP_N - 1) / (2.0f * SIG_EP_VMAX));
        if (t < 0.0f) t = 0.0f;
        if (t > (float)(PX_SIG_EP_N - 1) - 0.001f) t = (float)(PX_SIG_EP_N - 1) - 0.001f;
        const int i = (int)t; const float fr = t - (float)i;
        const float drain = ep[i] + fr * (ep[i + 1] - ep[i]);   /* beyond +-2 V: the clipped drain stays where it is */
        const float color = (drain - vg) * (0.5f / gn);    /* what the stage adds, back in engine units at the playing level */
        post += post_k * (color - post);
        dc += dc_k * (post - dc);
        rich += glide_k * (rich_t - rich);
        y += rich * (post - dc);
        /* Lift the pick on a rising envelope. The floor suppresses gain
         * modulation on very quiet inputs and the slow envelope catches up on sustain. */
        const float magnitude = px_abs(y);
        fast += fast_k * (magnitude - fast);
        slow += slow_k * (magnitude - slow);
        const float rise = fast - 1.15f * slow;
        const float attack = rise > 0.0f ? rise / (fast + 0.001f) : 0.0f;   /* v99: floor 0.004 -> 0.001: +3.4 dB at -54 dBFS RMS (was about +2); on -80 dBFS hiss under 0.7 dB of flutter */
        punch += glide_k * (punch_t - punch);
        xb[k] = y * (1.0f + punch * attack);
    }
    s->color_lp[0] = lp0; s->color_lp[1] = lp1; s->env = env; s->post = post; s->color_dc = dc; s->richness = rich; s->fast = fast; s->slow = slow; s->punch = punch;
    bq_block(&s->definition, xb, n);
    float level = s->level;
    const float level_t = s->level_target;
    for (int k = 0; k < n; k++) { level += glide_k * (level_t - level); xb[k] = level * xb[k]; }
    s->level = level;
}
static __attribute__((noinline)) void ep_block(px_ep *r, float *restrict xb, int n)
{
    px_ep s = *r;
    for (int k = 0; k < n; k++) xb[k] = pxp_ep_tick(&s, xb[k]);
    *r = s;
}
static __attribute__((noinline)) void rm_block(px_range_master *r, float *restrict xb, int n)
{
    px_range_master s = *r;
    for (int k = 0; k < n; k++) xb[k] = pxrm_tick(&s, xb[k]);
    *r = s;
}
/* MAXIMIZER (px_pedals.h): the bands' filters over the block (w: 3 x n floats of scratch), then the delays and the gains */
static __attribute__((noinline)) void bbe_block(px_bbe *b, float *restrict xb, int n, float *restrict w)
{
    int at = 0;
    for (; at < n && b->mix_t < 1e-6f && b->gl_t == 1.0f; at++) {   /* both knobs at 0: gliding to the plain bypass, or there */
        pxp_bbe_glide(b);
        if (!pxp_bbe_bypassed(b)) break;
        xb[at] *= b->mk;
    }
    const int glided = at < n && b->mix_t < 1e-6f && b->gl_t == 1.0f;   /* (the loop's last sample has its glide already) */
    if (at >= n) return;
    const int one = b->mix_t < 1e-6f && b->gl_t == 1.0f;   /* on the way to the bypass: it can start at any sample */
    const int m = one ? 1 : n - at;
    float *low = w, *high = w + m, *mid = w + 2 * m, *x = xb + at;
    for (int k = 0; k < m; k++) low[k] = high[k] = x[k];
    bq_block2(&b->lp1[0], &b->lp1[1], low, m);
    bq_block2(&b->hp1[0], &b->hp1[1], high, m);        /* the rest over 258 Hz */
    for (int k = 0; k < m; k++) mid[k] = high[k];
    bq_block2(&b->lp2[0], &b->lp2[1], mid, m);
    bq_block2(&b->hp2[0], &b->hp2[1], high, m);
    for (int k = 0; k < m; k++) {
        if (!glided) pxp_bbe_glide(b);
        b->il++; b->dl[b->il & 127] = low[k]; b->im++; b->dm[b->im & 63] = mid[k];
        const float dlow = b->dl[(b->il - (unsigned)b->nl) & 127], dmid = b->dm[(b->im - (unsigned)b->nm) & 63];
        const float proc = b->gl * dlow + b->gm * dmid + b->gh * high[k];
        x[k] = (x[k] + b->mix * (proc - x[k])) * b->mk;
    }
    if (one && at + 1 < n) bbe_block(b, xb + at + 1, n - at - 1, w);
}
static __attribute__((noinline)) void bst_run(px_engine *e, int type, float *restrict xb, int n, float strim)
{
    PX_NEAR(e, bst_fade);
    float *const w = px_os_u, *const old = px_os_t;    /* (the oversampling's buffers: no boost oversamples) */
    int at = 0;
    if (e->bst_fade) {                                 /* a new voicing: the circuit before the edit fades into the one after it (bst_edit) */
        at = (int)e->bst_fade < n ? (int)e->bst_fade : n;
        for (int k = 0; k < at; k++) old[k] = xb[k];
        switch (type) {
        case PX_BST_EPBOOST: ep_block(&e->bst_previous.ep, old, at); ep_block(&e->ep, xb, at); break;
        case PX_BST_ACOUSTIC: ap_block(&e->bst_previous.ap, old, at, w, w + PX_MAX_BLOCK); ap_block(&e->ap, xb, at, w, w + PX_MAX_BLOCK); break;
        default: signature_block(&e->bst_previous.signature, old, at); signature_block(&e->signature, xb, at); break;   /* SIGNATURE */
        }
        for (int k = 0; k < at; k++) {
            const float mix = 1.0f - (float)e->bst_fade * e->bst_fade_step;
            --e->bst_fade;
            xb[k] = old[k] + mix * (xb[k] - old[k]);
        }
    }
    float *const x = xb + at;
    const int m = n - at;
    if (m > 0) switch (type) {
    case PX_BST_RANGEMASTER:
    case PX_BST_RANGEMASTER_LEGACY: rm_block(&e->range_master, x, m); break;
    case PX_BST_BMBOOST: {
        px_bmboost s = e->bmboost;
        for (int k = 0; k < m; k++) x[k] = px6_tick(&s, x[k]);
        e->bmboost = s;
    } break;
    case PX_BST_EPBOOST: ep_block(&e->ep, x, m); break;
    case PX_BST_MAXIMIZER: bbe_block(&e->bbe, x, m, w); break;
    case PX_BST_ENHANCE: {
        px_enhance s = e->enh;
        for (int k = 0; k < m; k++) x[k] = pxe_tick(&s, x[k]);
        e->enh = s;
    } break;
    case PX_BST_ACOUSTIC: ap_block(&e->ap, x, m, w, w + PX_MAX_BLOCK); break;
    case PX_BST_SIGNATURE: signature_block(&e->signature, x, m); break;
    default: break;
    }
    for (int k = 0; k < n; k++) xb[k] *= strim;
}

/* ---- DRIVE: ACOUSTIC DRIVE ---- the clipper at x2 between the pedals' half-band filters (px_pedals.h, PXP_G), over straight buffers: the last samples, then the block */
static __attribute__((noinline)) void ad_run(px_ad *d, float *restrict xb, int n, float strim)
{
    enum { UP = 19, DOWN = 38 };                       /* samples of history: the x2 up filter's, the x2 down filter's (at the double rate) */
    float *const up = px_os_u, *const dry = px_os_u + UP + PX_MAX_BLOCK, *const v = px_os_t;
    for (int k = 0; k < UP; k++) { up[k] = d->up[k]; dry[k] = d->dry[k]; }
    for (int k = 0; k < DOWN; k++) v[k] = d->down[k];
    for (int k = 0; k < n; k++) dry[UP + k] = xb[k];   /* the dry waits as long as the half-band filters take (18.5 samples) */
    bq_block2(&d->hp, &d->lp, xb, n);
    bq_block(&d->dip, xb, n);
    for (int k = 0; k < n; k++) up[UP + k] = xb[k];
    const px_ad c = *d;                                /* (the clipper's settings) */
    for (int k = 0; k < n; k++) {
        const float *const u = up + k;                 /* u[19] the newest */
        float s = 0.0f;
        for (int j = 0; j < 10; j++) s += PXP_G[j] * (u[10 + j] + u[9 - j]);
        v[DOWN + 2 * k] = ad_clip(&c, 2.0f * s);
        v[DOWN + 2 * k + 1] = ad_clip(&c, 2.0f * PXP_H0 * u[10]);
    }
    float dc = d->dc;
    const float wet_n = d->wet_n, kdc = d->kdc;
    for (int k = 0; k < n; k++) {
        const float *const u = v + 2 * k + 1;          /* u[38] the newest */
        float w = PXP_H0 * u[19];
        for (int j = 0; j < 10; j++) w += PXP_G[j] * (u[20 + 2 * j] + u[18 - 2 * j]);
        w *= wet_n;
        dc += (w - dc) * kdc;
        xb[k] = w - dc;
    }
    d->dc = dc;
    bq_block(&d->tone, xb, n);
    float lvl = d->lvl, blend = d->blend;
    const float lvl_t = d->lvl_t, kl = d->kl, blend_t = d->blend_t, step = d->blend_step;
    for (int k = 0; k < n; k++) {
        const float dr = 0.5f * (dry[k] + dry[k + 1]);   /* the delays 19 and 18 */
        lvl += (lvl_t - lvl) * kl;
        const float delta = blend_t - blend;
        blend = delta > step ? blend + step : delta < -step ? blend - step : blend_t;
        xb[k] = (dr + (xb[k] - dr) * blend) * lvl * strim;
    }
    d->lvl = lvl; d->blend = blend;
    for (int k = 0; k < UP; k++) { d->up[k] = up[n + k]; d->dry[k] = dry[n + k]; }
    for (int k = 0; k < DOWN; k++) d->down[k] = v[2 * n + k];
}

/* ---- SPECIAL FX, FILTER, SQUARE SYNTH ---- */
static __attribute__((noinline)) void fx_run(px_fxs *state, float sr, int ty, float *restrict xb, int n, float strim)
{
    px_fxs s = *state;
    switch (ty) {
    case PX_SFX_AUTOWAH: RUN_LOOP(fx_tick(&s, sr, PX_SFX_AUTOWAH, x)); break;
    case PX_SFX_LFOWAH: RUN_LOOP(fx_tick(&s, sr, PX_SFX_LFOWAH, x)); break;
    case PX_SFX_RING: RUN_LOOP(fx_tick(&s, sr, PX_SFX_RING, x)); break;
    case PX_SFX_SLICER: RUN_LOOP(fx_tick(&s, sr, PX_SFX_SLICER, x)); break;
    case PX_SFX_LOFI: RUN_LOOP(fx_tick(&s, sr, PX_SFX_LOFI, x)); break;
    default: break;                                    /* a retired SFX type: not run */
    }
    *state = s;
}
static __attribute__((noinline)) void sfx_run(px_engine *e, int type, float *restrict xb, int n, float strim)
{
    if (type == PX_SFX_CRUSH) {
        const float q = e->crush_q, mix = e->sfx.mix;
        const int every = e->crush_k;
        float held = e->crush_v;
        int c = e->crush_n;
        for (int k = 0; k < n; k++) {
            const float x = xb[k];
            if (++c >= every) {
                const float v = x * q;
                held = (float)(int)(v + (v >= 0.0f ? 0.5f : -0.5f)) / q;
                c = 0;
            }
            xb[k] = (x + (held - x) * mix) * strim;
        }
        e->crush_v = held; e->crush_n = c;
    } else if (type == PX_SFX_FEEDBACK) {
        fbk_run(e, xb, n, strim);
    } else if (type == PX_SFX_ACSIM) {
        as_block(&e->as, xb, n, px_os_u, px_os_t);
        for (int k = 0; k < n; k++) xb[k] *= strim;
    } else fx_run(&e->sfx, e->sr, type, xb, n, strim);
}
static __attribute__((noinline)) void flt_run(px_engine *e, int type, float *restrict xb, int n, float strim)
{
    PX_NEAR(e, vw);
    if (type == PX_FLT_FOOTWAH) { fw_run(&e->fw, xb, n, strim); return; }
    if (type == PX_FLT_TALKBOX) { tb_run(&e->tb, xb, n, strim); return; }
    if (type != PX_FLT_VOXWAH) { fx_run(&e->flt, e->sr, type == PX_FLT_ENVWAH ? PX_SFX_AUTOWAH : PX_SFX_LFOWAH, xb, n, strim); return; }
    int at = 0;
    for (; at < n && e->vw.dirty; at++) xb[at] = pxp_vw_tick(&e->vw, xb[at]) * strim;   /* POSITION moving: a new curve every 16 samples */
    px_vw s = e->vw;
    for (; at < n; at++) xb[at] = pxp_vw_filter(&s, xb[at]) * strim;
    e->vw = s;
}

/* ---- OCTAVE: OCTAVER ---- */
static __attribute__((noinline)) void octaver_run(px_engine *e, float *restrict xb, int n, float strim)
{
    float *const s1 = px_os_u, *const s2 = px_os_u + PX_MAX_BLOCK, *const u = px_os_u + 2 * PX_MAX_BLOCK;
    for (int k = 0; k < n; k++) s1[k] = u[k] = xb[k];
    bq_block2(&e->oct_lp, &e->oct_lp2, s1, n);
    float env = e->oct_env, prev = e->oct_prev, ff = e->oct_ff, ff2 = e->oct_ff2;
    for (int k = 0; k < n; k++) {
        const float b = s1[k], a = px_abs(b);
        env = a + (env - a) * 0.995f;
        if (prev <= 0.0f && b > 0.0f && env > 0.002f) {
            ff = -ff;
            if (ff > 0.0f) ff2 = -ff2;
        }
        prev = b;
        s1[k] = ff * env; s2[k] = ff2 * env;
    }
    e->oct_env = env; e->oct_prev = prev; e->oct_ff = ff; e->oct_ff2 = ff2;
    bq_block(&e->oct_sublp, s1, n);
    bq_block(&e->oct_sublp2, s2, n);
    bq_block(&e->oct_bp, u, n);
    for (int k = 0; k < n; k++) u[k] = px_abs(u[k]);
    bq_block(&e->oct_uphp, u, n);
    const float dry = e->oct_dry, l1 = e->oct_s1, l2 = e->oct_s2, lu = e->oct_up;
    for (int k = 0; k < n; k++) xb[k] = (xb[k] * dry + s1[k] * l1 + s2[k] * l2 + u[k] * lu) * strim;
}

/* ---- MODULATION ---- */
PX_AINL static inline float mod_tick(px_engine *e, float sr, int mod_t, float x)
{
    e->mod_ph = wrap1(e->mod_ph + e->mod_inc);
    float l = lfo_sin(e->mod_ph);
    switch (mod_t) {
    case PX_MOD_CHORUS: case PX_MOD_DIMENSION: {
        float tri = lfo_tri(e->mod_ph), wet;
        e->mod_buf[e->mod_w] = rg_q(x);
        if (mod_t == PX_MOD_CHORUS) wet = mod_tap(e, e->mod_base + e->mod_sweep * (0.5f + 0.5f * tri));
        else wet = 0.5f * (mod_tap(e, e->mod_base + e->mod_sweep * tri) + mod_tap(e, e->mod_base - e->mod_sweep * tri));
        wet = bq_run(&e->mod_lp, wet);
        if (++e->mod_w >= 2048) e->mod_w = 0;
        x = x * (1.0f - 0.5f * e->mod_mix) + wet * 0.5f * e->mod_mix;
    } break;
    case PX_MOD_FLANGER: case PX_MOD_VIBRATO: {
        float d = e->mod_base + e->mod_sweep * (0.5f + 0.5f * (mod_t == PX_MOD_FLANGER ? lfo_tri(e->mod_ph) : l));
        float wet = mod_tap(e, d);
        e->mod_buf[e->mod_w] = rg_q(x + wet * e->mod_fb);
        if (++e->mod_w >= 2048) e->mod_w = 0;
        x = (mod_t == PX_MOD_VIBRATO) ? wet : x * (1.0f - 0.5f * e->mod_mix) + wet * 0.5f * e->mod_mix;
    } break;
    case PX_MOD_PHASE90: {
        /* The reference drive rises over 65% of the cycle. DEPTH 50 is ±0.15 V. */
        const float phase = e->mod_ph;
        const float ramp = phase < 0.65f ? phase * (2.0f / 0.65f) - 1.0f
                                         : (1.0f - phase) * (2.0f / 0.35f) - 1.0f;
        const float overdrive = e->mod_base + e->mod_sweep * ramp;
        const float in_step = (x - e->ph_in_z) * e->ph_in_k;
        const float in_low = e->ph_in_z + in_step;
        e->ph_in_z = in_low + in_step;
        /* Reference voltage scale: one engine unit corresponds to one volt. */
        const float dry = x - in_low;
        float s = dry;
        for (int i = 0; i < 4; i++) {
            float conductance = e->ph_lo;
            if (overdrive > 0.0f) {
                /* v115: the FET sees the drain voltage at a tenth of the engine level, and either polarity alike:
                 * the signed, full-scale Vds let picking strength move the notches and added 10 % 2nd and 3rd harmonics */
                const float vds = PH_VSCALE * px_abs(e->ph_vds[i]);
                const float slope = vds <= overdrive ? overdrive - 0.5f * vds
                    : 0.5f * overdrive * overdrive * (1.0f + 0.004f * vds) / vds;
                conductance += e->ph_hi * slope;
            }
            const float step = (s - e->ph_z[i]) * (conductance / (1.0f + conductance));
            const float low = e->ph_z[i] + step;
            e->ph_z[i] = low + step;
            e->ph_vds[i] = s - low;
            s -= 2.0f * low;
        }
        const float mix = 0.5f * (dry + s);
        const float out_step = (mix - e->ph_out_z) * e->ph_out_k;
        const float out_low = e->ph_out_z + out_step;
        e->ph_out_z = out_low + out_step;
        x = mix - out_low;
    } break;
    case PX_MOD_STONE: {
        float u = 0.5f + 0.5f * l;
        float fc = e->ph_lo + (e->ph_hi - e->ph_lo) * u * u;
        float w = PI_F * fc / sr, a = (1.0f - w) / (1.0f + w);
        float s = x + e->ph_fb * e->mod_fb;
        for (int i = 0; i < 4; i++) { float y = -a * s + e->ph_z[i]; e->ph_z[i] = s + a * y; s = y; }
        e->ph_fb = s;
        x = 0.5f * (x + s);
    } break;
    case PX_MOD_UNIVIBE: {
        float tg = 0.5f + 0.5f * l;
        e->uv_lamp += (tg - e->uv_lamp) * (tg > e->uv_lamp ? e->uv_up : e->uv_dn);
        float fc0 = 60.0f + e->uv_lamp * e->mod_depth * 1200.0f, s = x;
        for (int i = 0; i < 4; i++) {
            float fc = fc0 * e->uv_k[i]; if (fc > sr * 0.45f) fc = sr * 0.45f;
            float w = PI_F * fc / sr, a = (1.0f - w) / (1.0f + w);
            float y = -a * s + e->ph_z[i]; e->ph_z[i] = s + a * y; s = y;
        }
        x = x * (1.0f - e->mod_mix) + s * e->mod_mix;
    } break;
    case PX_MOD_OPTOTREM: {
        float tg = 1.0f - e->mod_depth * (0.5f + 0.5f * l);
        e->trem_g += (tg - e->trem_g) * (tg < e->trem_g ? e->trem_att : e->trem_rel);
        x *= e->trem_g;
    } break;
    case PX_MOD_BIASTREM: {
        /* Round the peaks at high SHAPE while keeping a continuous gain. */
        float sh = l + 0.5f * e->mod_shape * l * (1.0f - l * l);
        float g = 1.0f - e->mod_depth * (0.5f + 0.5f * sh);
        /* Less available swing as bias approaches cutoff. Keep the
         * same small-signal gain while varying the saturation knee. */
        float swing = 0.72f + 0.28f * g;
        x = px_tanh(x * (g / swing) * 1.2f) * (0.85f * swing);
    } break;
    case PX_MOD_HARMTREM: {
        float lo = bq_run(&e->mod_lp, x), hi = x - lo;
        float m = 0.5f + 0.5f * l;
        x = lo * (1.0f - e->mod_depth * m) + hi * (1.0f - e->mod_depth * (1.0f - m));
        x *= 1.0f + 0.5f * e->mod_depth;
    } break;
    case PX_MOD_ROTARY: {
        e->rot_hs += (e->rot_ht - e->rot_hs) * e->rot_hk;
        e->rot_ds += (e->rot_dt - e->rot_ds) * e->rot_dk;
        e->rot_h = wrap1(e->rot_h + e->rot_hs / sr);
        e->rot_d = wrap1(e->rot_d + e->rot_ds / sr);
        float lo = bq_run(&e->mod_lp, x), hi = x - lo;
        e->mod_buf[e->mod_w] = rg_q(hi);
        float hs = lfo_sin(e->rot_h);
        float horn = mod_tap(e, (0.001f + 0.00044f * e->mod_depth * hs) * sr);
        if (++e->mod_w >= 2048) e->mod_w = 0;
        float hc = lfo_sin(wrap1(e->rot_h + 0.25f));
        horn *= 1.0f - 0.35f * e->mod_depth * (0.5f + 0.5f * hc);
        lo *= 1.0f - 0.25f * e->mod_depth * (0.5f + 0.5f * lfo_sin(e->rot_d));
        x = lo * (1.5f - e->rot_bal) + horn * (0.5f + e->rot_bal);
    } break;
    default: break;
    }
    return x;
}

static __attribute__((noinline)) void mod_run(px_engine *e, int type, float *restrict xb, int n, float strim)
{
    const float sr = e->sr;
    PX_NEAR(e, mod_w);
#define MOD_CASE(T) case T: RUN_LOOP(mod_tick(e, sr, T, x)); break
    switch (type) {
    MOD_CASE(PX_MOD_CHORUS);
    MOD_CASE(PX_MOD_DIMENSION);
    MOD_CASE(PX_MOD_FLANGER);
    MOD_CASE(PX_MOD_PHASE90);
    MOD_CASE(PX_MOD_STONE);
    MOD_CASE(PX_MOD_UNIVIBE);
    MOD_CASE(PX_MOD_OPTOTREM);
    MOD_CASE(PX_MOD_BIASTREM);
    MOD_CASE(PX_MOD_HARMTREM);
    MOD_CASE(PX_MOD_ROTARY);
    MOD_CASE(PX_MOD_VIBRATO);
    default: for (int k = 0; k < n; k++) xb[k] *= strim; break;
    }
#undef MOD_CASE
}
#undef RUN_LOOP
