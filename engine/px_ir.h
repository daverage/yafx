/* SPDX-License-Identifier: GPL-3.0-only
 * USER IR: a cabinet's impulse response, the user's own (CAB type PX_CAB_IR). Part of px_dsp.c, included by px_rig.h after the arena.
 *
 * Uniform partitioned convolution (OpenPocket v38's, a radix-4 FFT now): the PX_IR_LEN taps in IR_P partitions of IR_B, the engine's 64-frame
 * block. Each partition's spectrum is kept (a real FFT of 128: the partition, then 64 zeros). Every block, the last two blocks of input are
 * transformed (overlap-save), the spectra of the last IR_P input blocks are multiplied with the partitions' and summed, and the last 64 samples of
 * the inverse transform are the output: no latency. In plain C, about 8 % of a core at 396 MHz: the chip's FFT unit
 * (firmware/px_hwfft.h) would take about 3, but needs 13 KB of its own.
 *
 * MEMORY (px_rig.h rig_layout). One IR at a time. Without NAM it lies in the network's rings, which nothing else uses then but the amps'
 * oversampling (AMP_OS_U): the delay keeps its length. With NAM the work area comes out of the delay line, and the spectra take SHIMMER's buffer, or
 * more of the delay when the reverb is SHIMMER.
 * A new slot is a full change (px_engine_set): the flash is never read on the audio side. */
#pragma once
#define IR_B 64
#define IR_F 128
#define IR_P (PX_IR_LEN / IR_B)
typedef float ir_spec[IR_F];                           /* packed: [0] DC, [1] Nyquist, then re, im of bins 1 .. 63 */
typedef struct {
    ir_spec X[IR_P];                                   /* the last IR_P input blocks' spectra: a ring, the newest at e->ir_pos */
    float Y[IR_F], prev[IR_B];                         /* the sum of the products; the last input block */
    float w[96], c[32], s[32];                         /* e^(-2 pi i m / 64), m = 0 .. 47; cos, sin of 2 pi k / 128 */
    uint8_t rev[64];                                   /* base-4 digits reversed */
} ir_work;
#define IR_H_BYTES (IR_P * IR_F * 4u)
#define IR_W_BYTES ((sizeof(ir_work) + 7u) / 8u * 8u)
typedef char ir_scratch_check[PX_IR_LEN + IR_F <= IR_P * IR_F ? 1 : -1];   /* (the taps, and the start-up's scratch, fit in X) */

static void ir_tables(ir_work *t)
{
    for (int m = 0; m < 48; m++) { const float a = 2.0f * PI_F * (float)m / 64.0f; t->w[2 * m] = cosf(a); t->w[2 * m + 1] = -sinf(a); }
    for (int k = 0; k < 32; k++) { const float a = 2.0f * PI_F * (float)k / 128.0f; t->c[k] = cosf(a); t->s[k] = sinf(a); }
    for (int i = 0; i < 64; i++) t->rev[i] = (uint8_t)((i & 3) << 4 | (i & 12) | i >> 4);
}
/* 64 complex points in place, re[0], im[0], re[2], im[2] ...; forward. With re and im exchanged: the inverse, times 64 */
PX_HOT static __attribute__((noinline)) void ir_fft64(const ir_work *t, float *re, float *im)
{
    for (int i = 0; i < 64; i++) {
        const int r = t->rev[i];
        if (r > i) { float v = re[2 * i]; re[2 * i] = re[2 * r]; re[2 * r] = v; v = im[2 * i]; im[2 * i] = im[2 * r]; im[2 * r] = v; }
    }
    for (int q = 1, tw = 32; q < 64; q <<= 2, tw >>= 2) {   /* q: a quarter of the length; tw: the twiddles' step, in floats */
        const int d = 2 * q;
        for (int j = 0; j < q; j++) {
            const float *w = t->w;
            const float w1r = w[j * tw], w1i = w[j * tw + 1], w2r = w[2 * j * tw], w2i = w[2 * j * tw + 1], w3r = w[3 * j * tw], w3i = w[3 * j * tw + 1];
            for (int i = 2 * j; i < 128; i += 4 * d) {
                float *a = re + i, *b = im + i;
                float r1 = a[d], i1 = b[d], r2 = a[2 * d], i2 = b[2 * d], r3 = a[3 * d], i3 = b[3 * d];
                if (j) {
                    float v = r1 * w1r - i1 * w1i; i1 = r1 * w1i + i1 * w1r; r1 = v;
                    v = r2 * w2r - i2 * w2i; i2 = r2 * w2i + i2 * w2r; r2 = v;
                    v = r3 * w3r - i3 * w3i; i3 = r3 * w3i + i3 * w3r; r3 = v;
                }
                const float r0 = a[0], i0 = b[0];
                const float sr = r0 + r2, si = i0 + i2, dr = r0 - r2, di = i0 - i2, tr = r1 + r3, ti = i1 + i3, ur = r1 - r3, ui = i1 - i3;
                a[0] = sr + tr; b[0] = si + ti; a[2 * d] = sr - tr; b[2 * d] = si - ti;
                a[d] = dr + ui; b[d] = di - ur; a[3 * d] = dr - ui; b[3 * d] = di + ur;
            }
        }
    }
}
/* a real FFT of 128 in place: x[0..127] -> packed */
PX_HOT static void ir_rfft(const ir_work *t, float *x)
{
    ir_fft64(t, x, x + 1);                             /* Z, the FFT of x[2n] + i x[2n+1] */
    const float z0r = x[0], z0i = x[1];
    for (int k = 1; k < 32; k++) {
        float *p = x + 2 * k, *q = x + 2 * (64 - k);
        const float ar = p[0], ai = p[1], br = q[0], bi = q[1], c = t->c[k], s = t->s[k];
        const float er = 0.5f * (ar + br), ei = 0.5f * (ai - bi);       /* E = (Z[k] + conj Z[64-k]) / 2 */
        const float hr = 0.5f * (ai + bi), hi = -0.5f * (ar - br);      /* O = (Z[k] - conj Z[64-k]) / 2i */
        const float tr = hr * c + hi * s, ti = hi * c - hr * s;         /* O e^(-2 pi i k / 128) */
        p[0] = er + tr; p[1] = ei + ti;
        q[0] = er - tr; q[1] = ti - ei;
    }
    x[65] = -x[65];
    x[0] = z0r + z0i; x[1] = z0r - z0i;
}
/* its inverse, times 128 (the factor is in the partitions' spectra) */
PX_HOT static void ir_irfft(const ir_work *t, float *x)
{
    const float x0 = x[0], x64 = x[1];
    for (int k = 1; k < 32; k++) {
        float *p = x + 2 * k, *q = x + 2 * (64 - k);
        const float ar = p[0], ai = p[1], br = q[0], bi = q[1], c = t->c[k], s = t->s[k];
        const float er = ar + br, ei = ai - bi, dr = ar - br, di = ai + bi;
        const float hr = dr * c - di * s, hi = dr * s + di * c;
        p[0] = er - hi; p[1] = ei + hr;
        q[0] = er + hi; q[1] = hr - ei;
    }
    x[64] = 2.0f * x[64]; x[65] = -2.0f * x[65];
    x[0] = x0 + x64; x[1] = x0 - x64;
    ir_fft64(t, x + 1, x);
}
/* the taps h (they may lie in t->X from its start) into the partitions' spectra, as loud as the modelled cabinets behind an amp: their energy after a
 * shelf that falls by 14 dB from 210 Hz up, IR_LOUD fitted with 101 cabinets' IRs behind the 8 amps and 4 NAM models (BS.1770, the five loops: 0.2 dB
 * rms, at most 0.55; equal energy alone was 4.7 dB too loud and spread over 5.5). So CAB_DB has 0 here, and an empty slot is left as it is */
#define IR_LOUD 0.167f
static void ir_spectra(const ir_work *t, const float *h, ir_spec *H)
{
    float en = 0.0f, lp = 0.0f;
    for (int i = 0; i < PX_IR_LEN; i++) { lp += 0.03f * (h[i] - lp); const float v = lp + 0.2f * h[i]; en += v * v; }
    const float g = (en > 1e-12f ? IR_LOUD / sqrtf(en) : 0.0f) * (1.0f / 128.0f);
    for (int q = 0; q < IR_P; q++) {
        for (int i = 0; i < IR_B; i++) { H[q][i] = h[q * IR_B + i] * g; H[q][IR_B + i] = 0.0f; }
        ir_rfft(t, H[q]);
    }
}
static void ir_rest(px_engine *e)
{
    ir_work *t = e->ir_w;
    if (!t) return;
    memset(t->X, 0, sizeof t->X); memset(t->prev, 0, sizeof t->prev);
    e->ir_pos = 0;
}
/* one block of 64, in place */
PX_HOT static __attribute__((noinline)) void ir_run(px_engine *e, float *xb)
{
    ir_work *t = e->ir_w;
    const int pos = e->ir_pos;
    float *X = t->X[pos], *Y = t->Y;
    for (int i = 0; i < IR_B; i++) { X[i] = t->prev[i]; X[IR_B + i] = t->prev[i] = xb[i]; }
    ir_rfft(t, X);
    const float *xq[IR_P];                             /* partition q meets the input q blocks back */
    for (int q = 0, r = pos; q < IR_P; q++, r = r ? r - 1 : IR_P - 1) xq[q] = t->X[r];
    const float *H0 = (const float *)e->ir_h;
    float y0 = 0.0f, y1 = 0.0f;
    for (int q = 0; q < IR_P; q++) { y0 += xq[q][0] * H0[q * IR_F]; y1 += xq[q][1] * H0[q * IR_F + 1]; }   /* DC and Nyquist: real */
    Y[0] = y0; Y[1] = y1;
    for (int k = 2; k < IR_F; k++) Y[k] = 0.0f;
    for (int q = 0; q < IR_P; q += 2) {                /* two partitions a pass (four: 0.2 % of a core less for 392 bytes more of the RAM code) */
        const float *a = xq[q], *b = xq[q + 1], *g = H0 + q * IR_F, *h = g + IR_F;
        for (int k = 2; k < IR_F; k += 2) {
            const float ar = a[k], ai = a[k + 1], br = b[k], bi = b[k + 1], gr = g[k], gi = g[k + 1], hr = h[k], hi = h[k + 1];
            Y[k] = Y[k] + ar * gr - ai * gi + br * hr - bi * hi;
            Y[k + 1] = Y[k + 1] + ar * gi + ai * gr + br * hi + bi * hr;
        }
    }
    ir_irfft(t, Y);
    for (int i = 0; i < IR_B; i++) xb[i] = Y[IR_B + i];
    e->ir_pos = pos + 1 < IR_P ? pos + 1 : 0;
}
typedef char ir_pairs_check[IR_P & 1 ? -1 : 1];

/* ---- the slots: the firmware's (firmware/px_irs.h), or none ---- */
#ifndef PX_NAM_SLOTS                                   /* (never in the firmware's build, not even weak: px_rig.h px_nam_user says why) */
__attribute__((weak)) int px_ir_user(int slot, char *name12, float *h) { (void)slot; (void)name12; (void)h; return 0; }
#endif
int px_ir_slot(int v) { if (v < 0) v = 0; if (v > 100) v = 100; return v * PX_IR_N / 101; }
int px_ir_name(int s, char *buf)
{
    if (s >= 0 && s < PX_IR_N && px_ir_user(s, buf, 0)) { buf[11] = 0; return 1; }
    static const char E[] = " EMPTY";
    int n = 0;
    buf[n++] = 'U';
    if (s >= 9) buf[n++] = (char)('0' + (s + 1) / 10);
    buf[n++] = (char)('0' + (s + 1) % 10);
    for (unsigned i = 0; i < sizeof E; i++) buf[n++] = E[i];
    return 0;
}
/* (its two cuts are the cabinet's filters: they glide as the others', rig_edit) */
static void rc_cab_ir(px_engine *e)
{
    const uint8_t *q = e->cur.p[PX_B_CAB];
    const int s = px_ir_slot(q[0]);
    if (s != e->ir_slot && px_may_load && e->ir_w) {
        char nm[12];
        ir_work *t = e->ir_w;
        float *h = t->X[0];
        ir_tables(t);
        e->ir_ok = (uint8_t)px_ir_user(s, nm, h);
        if (e->ir_ok) ir_spectra(t, h, (ir_spec *)e->ir_h);
        ir_rest(e);
        e->ir_slot = s;
    }
    const float lo = f01(q[1]), hi = ir_hi_hz(f01(q[2]));
    px_bq f[2];
    if (q[1]) bq_highpass(&f[0], e->sr, ir_lo_hz(lo), 0.7071f); else bq_ident(&f[0]);
    if (hi < 0.44f * e->sr) bq_lowpass(&f[1], e->sr, hi, 0.7071f); else bq_ident(&f[1]);
    for (int k = 0; k < 2; k++) {
        if (e->cab_n == 2) { f[k].z1 = e->cab[k].z1; f[k].z2 = e->cab[k].z2; } else bq_reset(&f[k]);
        e->cab[k] = f[k];
    }
    e->ir_cut = q[1] || q[2];
    e->cab_n = 2; e->cab_firon = 0; e->cab_left = 0;
    e->cab_g = db2lin((f01(q[3]) - 0.5f) * 24.0f);
}
