/* SPDX-License-Identifier: GPL-3.0-only
 * The PA output's processing (engine/px_pa.h). Included by px_dsp.c once, after px_engine and PI_F. */
#pragma once
#include "px_pa_ir.h"
typedef char pa_ir_n_check[PA_IR_N == PA_IR_N_MAX ? 1 : -1];
typedef char pa_m_check[PA_M == 128 ? 1 : -1];                /* px_hw_rfft128 / px_hw_irfft128 are 128-point */
static void pa_ir_init(pa_ir_t *s);
#ifdef PA_PROF                                          /* (a diagnostic build: the cab's three steps timed, px_engine.pf after PX_PF_IO) */
static uint32_t *pa_pf;
#define PA_T0() const uint32_t pa_t0 = px_clock ? px_clock() : 0u; uint32_t pa_t1 = pa_t0
#define PA_T(i) do { if (px_clock && pa_pf) { const uint32_t t = px_clock(); pa_pf[i] += t - pa_t1; pa_t1 = t; } } while (0)
#else
#define PA_T0() do { } while (0)
#define PA_T(i) do { } while (0)
#endif
static void pa_set(px_engine *e, const px_global_t *q, int ir_was, int rv_was)
{
    const float sr = e->sr;
#ifdef PA_PROF
    pa_pf = &e->pf[PX_PF_IO + 1];
#endif
    if (q->ir && !ir_was) pa_ir_init(&e->pa_ir);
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
/* an in-place complex FFT of PA_H = PA_M / 2 points (radix 2; twiddles from the PA_M-point table); inv: the inverse, unscaled */
#define PA_H (PA_M / 2)
#define PA_UNROLL _Pragma("clang loop unroll(full)")
PX_HOT static void pa_fft(const pa_ir_t *s, float *re, float *im, int inv)
{
    for (int i = 0; i < PA_H; i++) { const int j = s->rev[i]; if (j > i) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
    for (int len = 2; len <= PA_H; len <<= 1) {
        const int h = len >> 1, step = PA_M / len;
        for (int k = 0; k < h; k++) {
            const float c = s->tw_c[k * step], sn = inv ? s->tw_s[k * step] : -s->tw_s[k * step];
            for (int a = k; a < PA_H; a += len) {
                const int b = a + h;
                const float tr = re[b] * c - im[b] * sn, ti = re[b] * sn + im[b] * c;
                re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
            }
        }
    }
}
/* the spectrum X[0 .. PA_H] of PA_M real samples, by one PA_H-point FFT of the even / odd samples as re / im */
PX_HOT static void pa_rfft(pa_ir_t *s, const float *x, float *xr, float *xi)
{
    float *re = s->fr, *im = s->fi;
    for (int i = 0; i < PA_H; i++) { re[i] = x[2 * i]; im[i] = x[2 * i + 1]; }
    pa_fft(s, re, im, 0);
    xr[0] = re[0] + im[0]; xi[0] = 0.0f; xr[PA_H] = re[0] - im[0]; xi[PA_H] = 0.0f;
    for (int k = 1; k < PA_H; k++) {
        const float er = 0.5f * (re[k] + re[PA_H - k]), ei = 0.5f * (im[k] - im[PA_H - k]);    /* E: the even samples' spectrum */
        const float or_ = 0.5f * (im[k] + im[PA_H - k]), oi = -0.5f * (re[k] - re[PA_H - k]);  /* O: the odd samples' */
        const float c = s->tw_c[k], sn = -s->tw_s[k];   /* W^k = e^(-2 pi i k / PA_M) */
        xr[k] = er + or_ * c - oi * sn; xi[k] = ei + or_ * sn + oi * c;
    }
}
/* back: PA_M real samples from X[0 .. PA_H] (unscaled: x times PA_H) */
PX_HOT static void pa_irfft(pa_ir_t *s, const float *xr, const float *xi, float *x)
{
    float *re = s->fr, *im = s->fi;
    for (int k = 0; k < PA_H; k++) {
        const float ar = xr[k], ai = xi[k], br = xr[PA_H - k], bi = -xi[PA_H - k];   /* X[k], X[k + PA_H] = conj X[PA_H - k] */
        const float er = ar + br, ei = ai + bi;          /* 2 E[k] */
        const float dr = ar - br, di = ai - bi, c = s->tw_c[k], sn = s->tw_s[k];   /* 2 O[k] = (X[k] - X[k + PA_H]) W^-k */
        const float or_ = dr * c - di * sn, oi = dr * sn + di * c;
        re[k] = er - oi; im[k] = ei + or_;               /* 2 (E + i O) */
    }
    pa_fft(s, re, im, 1);
    for (int i = 0; i < PA_H; i++) { x[2 * i] = re[i]; x[2 * i + 1] = im[i]; }
}
static void pa_ir_init(pa_ir_t *s)
{
    memset(s, 0, sizeof *s);
    for (int k = 0; k < PA_M / 2; k++) { s->tw_c[k] = cosf(2.0f * PI_F * (float)k / (float)PA_M); s->tw_s[k] = sinf(2.0f * PI_F * (float)k / (float)PA_M); }
    for (int i = 0; i < PA_H; i++) { int r = 0; for (int b = 1, v = i; b < PA_H; b <<= 1, v >>= 1) r = (r << 1) | (v & 1); s->rev[i] = (uint8_t)r; }
    float *x = s->y;
    for (int p = 0; p < PA_K; p++) {                    /* each partition, zero-padded to PA_M, scaled for the unscaled inverse (x 2 PA_H) */
        for (int i = 0; i < PA_M; i++) x[i] = i < PA_B ? PA_IR[p * PA_B + i] * (1.0f / (float)PA_M) : 0.0f;
        pa_rfft(s, x, s->hr[p], s->hi[p]);
    }
}
/* one block: the spectrum of the last two input blocks, times each partition against the input PA_K blocks back, summed, back
 * to time; the second half is the output (overlap-save) */
PX_HOT static void pa_ir_block(pa_ir_t *s)
{
    PA_T0();
    if (px_hw_cab128 && s->hw != 2) {                  /* 0.11.0: the whole block on the chip's FFT unit */
        if (!s->hw) s->hw = px_hw_cab_load && !px_hw_cab_load(&s->hr[0][0], &s->hi[0][0], PA_K) ? 1 : 2;
        if (s->hw == 1) {
            if (!px_hw_cab128(s->in, s->out)) {
                for (int i = 0; i < PA_B; i++) s->in[i] = s->in[PA_B + i];
                PA_T(0);
                return;
            }
            /* the unit ran the blocks since the software spectra were last written: they are old audio, so they start empty (the
             * convolution's tail rebuilds within PA_K blocks; no replay of an expired sound) */
            memset(s->xr, 0, sizeof s->xr); memset(s->xi, 0, sizeof s->xi);
        }
        s->hw = 2;                                     /* refused or failed: the engine's FFT (its ring restarts) */
    }
    s->xk = s->xk ? s->xk - 1 : PA_K - 1;
    if (!px_hw_rfft128 || px_hw_rfft128(s->in, s->xr[s->xk], s->xi[s->xk]))   /* the chip's FFT unit, else C */
        pa_rfft(s, s->in, s->xr[s->xk], s->xi[s->xk]);
    PA_T(0);
    float *yr = s->yr, *yi = s->yi, *y = s->y;
    const float *ar[PA_K], *ai[PA_K];
    for (int p = 0, x = s->xk; p < PA_K; p++, x = x + 1 < PA_K ? x + 1 : 0) { ar[p] = s->xr[x]; ai[p] = s->xi[x]; }
    for (int i = 0; i < PA_NB; i++) {                   /* bins outer, partitions inner: the sums stay in registers, same order */
        float sr = 0.0f, si = 0.0f;
        PA_UNROLL for (int p = 0; p < PA_K; p++) {
            const float a = ar[p][i], b = ai[p][i], c = s->hr[p][i], d = s->hi[p][i];
            sr += a * c - b * d; si += a * d + b * c;
        }
        yr[i] = sr; yi[i] = si;
    }
    PA_T(1);
    if (!px_hw_irfft128 || px_hw_irfft128(yr, yi, y))
        pa_irfft(s, yr, yi, y);
    for (int i = 0; i < PA_B; i++) s->out[i] = y[PA_B + i];
    for (int i = 0; i < PA_B; i++) s->in[i] = s->in[PA_B + i];
    PA_T(2);
}
PX_HOT static void pa_ir_run(pa_ir_t *s, float *xb, int n)
{
    for (int k = 0; k < n; k++) {
        s->in[PA_B + s->fill] = xb[k];
        xb[k] = s->out[s->fill];
        if (++s->fill == PA_B) { s->fill = 0; pa_ir_block(s); }
    }
}
PX_HOT static void pa_rv_run(pa_rv_t *r, float *xb, int n)
{
    if (r->wet == 0.0f) {                               /* v0.18: nothing of the room is heard; after sustained silence it is emptied and left alone (a tail that reopens is the decayed one) */
        float m = 0.0f;
        for (int k = 0; k < n; k++) { const float a = xb[k] < 0.0f ? -xb[k] : xb[k]; if (a > m) m = a; }
        if (m < 1e-5f) {
            if (r->quiet >= PA_RV_IDLE) return;
            r->quiet += n;
            if (r->quiet >= PA_RV_IDLE) {
                float g[8], damp = r->damp; for (int i = 0; i < 8; i++) g[i] = r->g[i];
                memset(r, 0, sizeof *r);
                for (int i = 0; i < 8; i++) r->g[i] = g[i];
                r->damp = damp; r->quiet = PA_RV_IDLE;
                return;
            }
        } else r->quiet = 0;
    } else r->quiet = 0;
    for (int k = 0; k < n; k++) {
        float u = xb[k] * 0.5f;
        float *ap = r->ap;
        PA_UNROLL for (int j = 0; j < 4; j++) {                   /* diffusion: all-passes, g 0.6 */
            float *b = ap + r->apos[j];
            const float v = *b, w = u + 0.6f * v;
            *b = w; u = v - 0.6f * w;
            if (++r->apos[j] >= PA_AP_LEN[j]) r->apos[j] = 0;
            ap += PA_AP_LEN[j];
        }
        float s[8];
        float *d = r->d;
        float *at[8];
        PA_UNROLL for (int i = 0; i < 8; i++) {                   /* the lines' outputs, damped */
            at[i] = d + r->pos[i];
            const float y = *at[i];
            r->lp[i] += (y - r->lp[i]) * r->damp;
            s[i] = r->lp[i];
            d += PA_RV_LEN[i];
        }
        const float out = ((s[0] + s[1]) + (s[2] + s[3])) + ((s[4] + s[5]) + (s[6] + s[7]));
        /* Hadamard 8, / sqrt 8 */
        float a[8];
        PA_UNROLL for (int i = 0; i < 8; i += 2) { a[i] = s[i] + s[i + 1]; a[i + 1] = s[i] - s[i + 1]; }
        PA_UNROLL for (int i = 0; i < 8; i += 4) { float t0 = a[i], t1 = a[i + 1]; a[i] = t0 + a[i + 2]; a[i + 1] = t1 + a[i + 3]; a[i + 2] = t0 - a[i + 2]; a[i + 3] = t1 - a[i + 3]; }
        PA_UNROLL for (int i = 0; i < 4; i++) { float t = a[i]; a[i] = t + a[i + 4]; a[i + 4] = t - a[i + 4]; }
        PA_UNROLL for (int i = 0; i < 8; i++) {
            *at[i] = (a[i] * 0.35355339f + ((i & 1) ? -u : u)) * r->g[i];   /* the input with alternating signs */
            if (++r->pos[i] >= PA_RV_LEN[i]) r->pos[i] = 0;
        }
        xb[k] += out * r->wet;
    }
}
