/* SPDX-License-Identifier: GPL-3.0-only
 * The PA output's processing (engine/px_pa.h). Included by px_dsp.c once, after px_engine and PI_F. */
#pragma once
#include "px_pa_ir.h"
typedef char pa_ir_n_check[PA_IR_N == PA_IR_N_MAX ? 1 : -1];
static void pa_set(px_engine *e, const px_global_t *q, int ir_was, int rv_was)
{
    const float sr = e->sr;
    if (q->ir && !ir_was) { memset(&e->pa_ir, 0, sizeof e->pa_ir); memcpy(e->pa_ir.h, PA_IR, sizeof PA_IR); }
    if (q->rv) {
        pa_rv_t *r = &e->pa_rv;
        if (!rv_was) { memset(r, 0, sizeof *r); }
        const float rt = 0.25f * powf(10.0f, (float)q->rv_dec * 0.01f);           /* 0 .. 100: 0.25 .. 2.5 s */
        for (int i = 0; i < 8; i++) r->g[i] = powf(10.0f, -3.0f * (float)PA_RV_LEN[i] / (rt * sr));
        const float fc = 1500.0f * powf(6.0f, (float)q->rv_tone * 0.01f);           /* 0 .. 100: 1.5 .. 9 kHz */
        r->damp = 1.0f - expf(-2.0f * PI_F * fc / sr);
        r->wet = 0.6f * (float)q->rv_mix * 0.01f * 0.35355339f;                    /* the eight lines' sum, / sqrt 8 */
    }
}
PX_HOT static void pa_ir_run(pa_ir_t *s, float *xb, int n)
{
    for (int k = 0; k < n; k++) {
        int p = s->p - 1; if (p < 0) p += PA_IR_N;
        s->p = p;
        s->x[p] = s->x[p + PA_IR_N] = xb[k];
        const float *x = &s->x[p], *h = s->h;
        float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        for (int i = 0; i < PA_IR_N; i += 4) {
            a0 += h[i] * x[i]; a1 += h[i + 1] * x[i + 1];
            a2 += h[i + 2] * x[i + 2]; a3 += h[i + 3] * x[i + 3];
        }
        xb[k] = (a0 + a1) + (a2 + a3);
    }
}
PX_HOT static void pa_rv_run(pa_rv_t *r, float *xb, int n)
{
    for (int k = 0; k < n; k++) {
        float u = xb[k] * 0.5f;
        float *ap = r->ap;
        for (int j = 0; j < 4; j++) {                   /* diffusion: all-passes, g 0.6 */
            float *b = ap + r->apos[j];
            const float v = *b, w = u + 0.6f * v;
            *b = w; u = v - 0.6f * w;
            if (++r->apos[j] >= PA_AP_LEN[j]) r->apos[j] = 0;
            ap += PA_AP_LEN[j];
        }
        float s[8];
        float *d = r->d;
        float *at[8];
        for (int i = 0; i < 8; i++) {                   /* the lines' outputs, damped */
            at[i] = d + r->pos[i];
            const float y = *at[i];
            r->lp[i] += (y - r->lp[i]) * r->damp;
            s[i] = r->lp[i];
            d += PA_RV_LEN[i];
        }
        const float out = ((s[0] + s[1]) + (s[2] + s[3])) + ((s[4] + s[5]) + (s[6] + s[7]));
        /* Hadamard 8, / sqrt 8 */
        float a[8];
        for (int i = 0; i < 8; i += 2) { a[i] = s[i] + s[i + 1]; a[i + 1] = s[i] - s[i + 1]; }
        for (int i = 0; i < 8; i += 4) { float t0 = a[i], t1 = a[i + 1]; a[i] = t0 + a[i + 2]; a[i + 1] = t1 + a[i + 3]; a[i + 2] = t0 - a[i + 2]; a[i + 3] = t1 - a[i + 3]; }
        for (int i = 0; i < 4; i++) { float t = a[i]; a[i] = t + a[i + 4]; a[i + 4] = t - a[i + 4]; }
        for (int i = 0; i < 8; i++) {
            *at[i] = (a[i] * 0.35355339f + ((i & 1) ? -u : u)) * r->g[i];   /* the input with alternating signs */
            if (++r->pos[i] >= PA_RV_LEN[i]) r->pos[i] = 0;
        }
        xb[k] += out * r->wet;
    }
}
