/* SPDX-License-Identifier: GPL-3.0-only
 * The restored blocks' processing (px_rig.h: their setup): part of px_dsp.c, included once, after the oversampling and the
 * interpolators. */
#pragma once
PX_INL static inline float amp_stage(px_engine *e, int i, float x, int upd)
{
    x = op_run(&e->amp_hp[i], x);
    float u = x * e->amp_g[i] + e->amp_bias[i] - e->amp_env[i];
    if (upd) e->amp_env[i] += (u > 0.0f ? u : 0.0f) * e->amp_bk - e->amp_env[i] * e->amp_envk;   /* grid current charges the */
    x = amp_triode(u) - e->amp_boff[i] + e->rig_dn;        /* coupling cap: the bias shifts with playing, then recovers */
    return op_run(&e->amp_lp[i], x);               /* (the bias swallows tiny signals: re-inject the offset) */
}
static float px_cab_h[64 + 2 * PX_MAX_BLOCK] PX_LO(px_cab_h);   /* the last 64 inputs and the run's in a row; the run's output */
/* the cabinet's fine structure (cab_detail) over n samples: the taps one after the other over the run, on the last 64
 * inputs laid out in a row (each tap then reads straight on), then the breakup resonators, two at a time */
static __attribute__((noinline)) void cab_detail_run(px_engine *e, float *xb, int n, float strim)
{
    PX_NEAR(e, cab_rb);
    const px_cabd *c = &e->cd;
    float *const h = px_cab_h, *const y = px_cab_h + 64 + PX_MAX_BLOCK;
    float *rb = e->cab_rb;
    const int w0 = e->cab_rw;                          /* rb[(w0 + d) & 63]: the input d samples before the last one */
    for (int d = 0; d < 64; d++) h[63 - d] = rb[(w0 + d) & 63];
    for (int k = 0; k < n; k++) { const float x = xb[k]; h[64 + k] = x; rb[(w0 - 1 - k) & 63] = x; y[k] = 0.0f; }
    e->cab_rw = (w0 - n) & 63;
    int t = 0;
    for (; t + 3 < c->nt; t += 4) {                    /* (four taps a pass, each sample's sum in the taps' order) */
        const float g0 = c->tg[t], g1 = c->tg[t + 1], g2 = c->tg[t + 2], g3 = c->tg[t + 3];
        const float *q0 = h + 64 - (c->ti[t] & 63), *q1 = h + 64 - (c->ti[t + 1] & 63), *q2 = h + 64 - (c->ti[t + 2] & 63),
                    *q3 = h + 64 - (c->ti[t + 3] & 63);
        for (int k = 0; k < n; k++) y[k] = y[k] + g0 * q0[k] + g1 * q1[k] + g2 * q2[k] + g3 * q3[k];
    }
    for (; t < c->nt; t++) {
        const float g = c->tg[t], *q = h + 64 - (c->ti[t] & 63);
        for (int k = 0; k < n; k++) y[k] += g * q[k];
    }
    const float *xp = h + 63;                          /* x[n-1] */
    for (int m = 0; m + 1 < PX_CABM; m += 2) {
        const float a0 = c->m[m][0], a1 = c->m[m][1], a2 = c->m[m][2], b0 = c->m[m + 1][0], b1 = c->m[m + 1][1], b2 = c->m[m + 1][2];
        float s0 = e->cab_ms[m][0], s1 = e->cab_ms[m][1], t0 = e->cab_ms[m + 1][0], t1 = e->cab_ms[m + 1][1];
        for (int k = 0; k < n; k++) {
            const float x1 = xp[k], ya = a0 * s0 + a1 * s1 + a2 * x1, yb = b0 * t0 + b1 * t1 + b2 * x1;
            s1 = s0; s0 = ya; t1 = t0; t0 = yb;
            y[k] = y[k] + ya + yb;
        }
        e->cab_ms[m][0] = s0; e->cab_ms[m][1] = s1; e->cab_ms[m + 1][0] = t0; e->cab_ms[m + 1][1] = t1;
    }
    const float dg = c->dg, cg = e->cab_g;
    for (int k = 0; k < n; k++) xb[k] = y[k] * dg * cg * strim;
}
typedef char px_cabm_even[(PX_CABM & 1) ? -1 : 1];     /* (the resonators run in pairs) */
static inline float rd_frac(const int16_t *buf, int mask, float pos)   /* pos in [0, mask+1) */
{
    int i = (int)pos; float fr = pos - (float)i;
    const float a = (float)buf[i];
    return (a + ((float)buf[(i + 1) & mask] - a) * fr) * (1.0f / PX_RG_Q);
}
/* 16-bit memories: values are rounded (exact decay times); once a tail is down near the last bits, they are cut
 * towards zero instead, so the loop dies out instead of holding a tiny pattern for ever (limit cycle) */
#define DL_Q 16384.0f                                  /* delay memory: 16 bits, +-2.0 */
static inline int16_t dl_q(float v, float rq)
{
    v = v * DL_Q + (v >= 0.0f ? rq : -rq);
    if (v > 32767.0f) v = 32767.0f; else if (v < -32767.0f) v = -32767.0f;
    return (int16_t)v;
}
static inline float dly_read(const int16_t *buf, int i, float f)   /* between i and i + 1 (i in 0..N-1) */
{   /* v98: buf[i .. i + 3] are line samples i - 1 .. i + 2, the guard samples taking the place of the wrap */
    return hermite((float)buf[i], (float)buf[i + 1], (float)buf[i + 2], (float)buf[i + 3], f) * (1.0f / DL_Q);
}
static inline void dly_write(int16_t *buf, int N, int w, int16_t v)
{
    buf[w + 1] = v;
    if (w == N - 1) buf[0] = v;
    else if (w < 2) buf[N + 1 + w] = v;
}
/* ---- reverb (v35) ----
 * One 16-bit ring for every line: the write pointer turns once per tick, unit u writes at (ptr + base u) and what it
 * wrote k ticks ago is at (ptr + base u + k). The tank works in the ring's units (x RV_Q): no scaling per access. */
#define RV_Q 16384.0f                                  /* reverb memory: 16 bits, +-2.0 */
#define RV_MASK (PX_RV_M - 1)
#define RV_RD(u, k) ((float)m[(p + b[u] + (k)) & RV_MASK])
static inline int16_t rv_q(float v, float rq)          /* rq: 0.5 = rounded, 0 = cut towards zero */
{
    union { float f; uint32_t u; } a, r;
    a.f = v; r.f = rq; r.u |= a.u & 0x80000000u;        /* rq with v's sign */
    v += r.f;
    v = v > 32767.0f ? 32767.0f : v;
    v = v < -32767.0f ? -32767.0f : v;
    return (int16_t)v;
}
#define RV_WR(u, v) (m[(p + b[u]) & RV_MASK] = rv_q((v), rq))
static inline float rv_lin(const int16_t *m, int at, float k)      /* fractional read, k ticks back from `at` */
{
    int ki = (int)k; float f = k - (float)ki;
    float a = (float)m[(at + ki) & RV_MASK];
    return a + ((float)m[(at + ki + 1) & RV_MASK] - a) * f;
}
/* pre-delay, early reflections, Dattorro's 4 input diffusers */
PX_AINL static inline float rv_front(px_engine *e, int16_t *m, int p, const int *b, float rq, float in, float *er)
{
    RV_WR(0, in);
    float r = 0.0f;
    for (int j = 0; j < e->rv_ner; j++) r += e->rv_erg[j] * RV_RD(0, e->rv_ert[j]);
    *er = r;
    float d = RV_RD(0, e->rv_pd);
    if (e->rv_alg) { e->rv_s[0] += e->rv_bw * (d - e->rv_s[0]); d = e->rv_s[0]; }
    float t, w;                                        /* gains 0.75, 0.75, 0.625, 0.625 */
    t = RV_RD(1, e->rv_n[1]); w = d - 0.75f * t;  RV_WR(1, w); d = t + 0.75f * w;
    t = RV_RD(2, e->rv_n[2]); w = d - 0.75f * t;  RV_WR(2, w); d = t + 0.75f * w;
    t = RV_RD(3, e->rv_n[3]); w = d - 0.625f * t; RV_WR(3, w); d = t + 0.625f * w;
    t = RV_RD(4, e->rv_n[4]); w = d - 0.625f * t; RV_WR(4, w); d = t + 0.625f * w;
    return d;
}
PX_INL static inline float rv_fdn(px_engine *e, float in)
{
    PX_NEAR(e, rv_b);
    int16_t *m = e->rv_m; const int p = e->rv_ptr, *b = e->rv_b; const float rq = e->rv_rq;
    float er, d = rv_front(e, m, p, b, rq, in * RV_Q, &er), y[8];
    e->rv_ph1 = wrap1(e->rv_ph1 + e->rv_inc1);
    e->rv_ph2 = wrap1(e->rv_ph2 + e->rv_inc2);
    float md = e->rv_mdep;
    y[0] = rv_lin(m, p + b[5], e->rv_d[5] + md * (1.0f + lfo_sin(e->rv_ph1)));
    y[1] = rv_lin(m, p + b[6], e->rv_d[6] + md * (1.0f + lfo_sin(wrap1(e->rv_ph1 + 0.25f))));
    y[2] = rv_lin(m, p + b[7], e->rv_d[7] + md * (1.0f + lfo_sin(e->rv_ph2)));
    y[3] = rv_lin(m, p + b[8], e->rv_d[8] + md * (1.0f + lfo_sin(wrap1(e->rv_ph2 + 0.25f))));
    y[4] = RV_RD(9, e->rv_n[9]); y[5] = RV_RD(10, e->rv_n[10]); y[6] = RV_RD(11, e->rv_n[11]); y[7] = RV_RD(12, e->rv_n[12]);
    float o = (y[0] - y[1] + y[2] - y[3] + y[4] - y[5] + y[6] - y[7]) * 0.35355339f;
    float *s = e->rv_s;
    for (int i = 0; i < 8; i++) s[i] = e->rv_g[i] * y[i] + e->rv_p[i] * s[i];   /* decay + damping per line */
    float a0 = s[0] + s[1], a1 = s[0] - s[1], a2 = s[2] + s[3], a3 = s[2] - s[3];    /* Hadamard 8 */
    float a4 = s[4] + s[5], a5 = s[4] - s[5], a6 = s[6] + s[7], a7 = s[6] - s[7];
    float b0 = a0 + a2, b1 = a1 + a3, b2 = a0 - a2, b3 = a1 - a3;
    float b4 = a4 + a6, b5 = a5 + a7, b6 = a4 - a6, b7 = a5 - a7;
    const float h = 0.35355339f;
    RV_WR(5, (b0 + b4) * h + d);  RV_WR(6, (b1 + b5) * h - d);
    RV_WR(7, (b2 + b6) * h + d);  RV_WR(8, (b3 + b7) * h - d);
    RV_WR(9, (b0 - b4) * h + d);  RV_WR(10, (b1 - b5) * h - d);
    RV_WR(11, (b2 - b6) * h + d); RV_WR(12, (b3 - b7) * h - d);
    return (o + er) * (1.0f / RV_Q);
}
PX_INL static inline float rv_plate(px_engine *e, float in)
{
    PX_NEAR(e, rv_b);
    int16_t *m = e->rv_m; const int p = e->rv_ptr, *b = e->rv_b; const float rq = e->rv_rq;
    float er, d = rv_front(e, m, p, b, rq, in * RV_Q, &er);
    e->rv_ph1 = wrap1(e->rv_ph1 + e->rv_inc1);
    float md = e->rv_mdep, dec = e->rv_dec, dm = e->rv_damp, g2 = e->rv_dd2, t, w;
    /* left half of the tank: modulated all-pass (-0.7), delay, damping, decay, all-pass, delay, decay */
    t = rv_lin(m, p + b[5], e->rv_d[5] + md * (1.0f + lfo_sin(e->rv_ph1)));
    w = d + e->rv_fr + 0.7f * t; RV_WR(5, w);
    float l = t - 0.7f * w;
    t = RV_RD(6, e->rv_n[6]); RV_WR(6, l);
    e->rv_s[1] = t + (e->rv_s[1] - t) * dm;
    t = RV_RD(7, e->rv_n[7]); w = e->rv_s[1] * dec - g2 * t; RV_WR(7, w);
    l = t + g2 * w;
    t = RV_RD(8, e->rv_n[8]); RV_WR(8, l);
    float lend = t * dec;
    /* right half */
    t = rv_lin(m, p + b[9], e->rv_d[9] + md * (1.0f + lfo_sin(wrap1(e->rv_ph1 + 0.25f))));
    w = d + e->rv_fl + 0.7f * t; RV_WR(9, w);
    float r = t - 0.7f * w;
    t = RV_RD(10, e->rv_n[10]); RV_WR(10, r);
    e->rv_s[2] = t + (e->rv_s[2] - t) * dm;
    t = RV_RD(11, e->rv_n[11]); w = e->rv_s[2] * dec - g2 * t; RV_WR(11, w);
    r = t + g2 * w;
    t = RV_RD(12, e->rv_n[12]); RV_WR(12, r);
    e->rv_fl = lend; e->rv_fr = t * dec;
    /* output: Dattorro's left and right taps, summed */
    const int *tp = e->rv_tap;
    float o = RV_RD(10, tp[0]) + RV_RD(10, tp[1]) - RV_RD(11, tp[2]) + RV_RD(12, tp[3]) - RV_RD(6, tp[4]) - RV_RD(7, tp[5]) - RV_RD(8, tp[6])
            + RV_RD(6, tp[7]) + RV_RD(6, tp[8]) - RV_RD(7, tp[9]) + RV_RD(8, tp[10]) - RV_RD(10, tp[11]) - RV_RD(11, tp[12]) - RV_RD(12, tp[13]);
    return o * (0.3f / RV_Q);
}
static inline float ps_voice(const int16_t *buf, int w, float *ph, float inc, float W)
{                                                      /* plain 2-tap shifter (shimmer: smeared anyway) */
    float a = *ph + inc;
    a = wrap1(a);
    *ph = a;
    float b = a + 0.5f; if (b >= 1.0f) b -= 1.0f;
    float pa = (float)w - (3.0f + a * W); if (pa < 0.0f) pa += (float)PX_PS_N;
    float pb = (float)w - (3.0f + b * W); if (pb < 0.0f) pb += (float)PX_PS_N;
    float s = lfo_sin(a * 0.5f), g = s * s;            /* sin^2 / cos^2 crossfade: sums to 1 */
    return rd_frac(buf, PX_PS_N - 1, pa) * g + rd_frac(buf, PX_PS_N - 1, pb) * (1.0f - g);
}
/* ---- v38: the delay and the reverb over a block, each type's branches decided once for the block (on the pedal a taken
 * branch costs about 8 cycles: the per-sample code had 6 to 10 of them). Each call with constants is its own copy of
 * the loop; the operations and their order are the per-sample code's, so the output is the same, bit for bit. */
/* v98: the loop's state lives in locals through the block and goes back to the engine at the end (xb and wo are float *,
 * so with e-> fields the compiler had to load and store every one at every sample); same operations, same order */
static inline float dly_tap_at(const int16_t *buf, int N, int w, float d)
{
    int di = (int)d;                                   /* whole samples apart from the fraction: no float wrap */
    float f = d - (float)di;
    int i = w - di - 1;                                /* d = di + f behind the write: between i and i + 1, 1 - f */
    if (i < 0) i += N;
    return dly_read(buf, i, 1.0f - f);
}
PX_AINL static inline void dly_loop(px_engine *e, float *xb, int n, const float strim, const int T, const int M, const int FL,
                                    const int Q, const int S)
{
    /* v39: in a wet lane its output is heard lg frames late: the taps heard read lg frames less far back, the ones fed
     * back keep the delay time (the repeats keep their spacing). v40: the line runs at half rate, as the stock delays
     * (one tick every two samples), so lg is in ticks there */
    const float lg = 0.0f;                             /* (the wet lanes are gone: no lag) */
    const int N = e->dly_n;
    int16_t *const buf = e->dly_buf;
    const float mix = e->dly_mix, tgt = e->dly_tgt, inc = e->dly_inc, inc2 = e->dly_inc2, wow = e->dly_wow + e->dly_mod;
    const float flut = e->dly_flut, rev_xf = e->rev_xf, hn = e->dly_hn, hf = e->dly_hf, q = e->dly_q, fb = e->dly_fb;
    const float sat = e->dly_sat, satn = e->dly_satn, qi = Q ? 1.0f / e->dly_q : 0.0f;   /* v98: LOFI's step, a multiply */
    const int heads = e->dly_heads;
    int tick = e->dly_tick, w = e->dly_w, rev_cnt = e->rev_cnt, rev_start = e->rev_start;
    float xa = e->dly_xa, y0 = e->dly_y0, y1 = e->dly_y1, len = e->dly_len, ph = e->dly_ph, ph2 = e->dly_ph2;
    float env = e->dly_env, rq = e->dly_rq, dp = e->dly_dp;
    px_bq lp = e->dly_lp, hp = e->dly_hp;
#if PX_HALF_HB
    px_hb hbd = e->dly_hbd, hbu = e->dly_hbu;
#endif
    for (int k = 0; k < n; k++) {
        float x = xb[k];
        if (!tick) {                                   /* v40: the first sample of a pair: kept, the last output held */
#if PX_HALF_HB
            xa = hb1_tick(&hbd, 1, x); tick = 1;       /* (y1: the up filter's odd output, made at the last tick) */
#else
            xa = x; tick = 1;
#endif
            xb[k] = (xb[k] + y1 * mix) * strim;
            continue;
        }
#if PX_HALF_HB
        x = 0.5f * (hb1_tick(&hbd, 0, x) + xa);
#else
        x = 0.5f * (xa + x);                           /* the tick's input: the pair averaged (a zero at 22.05 kHz) */
#endif
        len += (tgt - len) * 0.0008f;                  /* time glides (no click); 0.0004 a sample before */
        float rd = len, d, fsrc;
        if (M) {
            ph = wrap1(ph + inc);
            rd += wow * (1.0f + lfo_sin(ph));
            if (FL) { ph2 = wrap1(ph2 + inc2); rd += flut * (1.0f + lfo_sin(ph2)); }
        }
        if (T == PX_DLY_REVERSE) {
            int G = (int)len;
            if (rev_cnt >= G) { rev_cnt = 0; rev_start = w; }
            int rp = rev_start - 1 - rev_cnt; if (rp < 0) rp += N;
            float c = (float)rev_cnt, wg = c * rev_xf, w2 = (float)(G - rev_cnt) * rev_xf;
            if (wg > w2) wg = w2;
            if (wg > 1.0f) wg = 1.0f;
            d = (float)buf[rp + 1] * (1.0f / DL_Q) * wg;
            rev_cnt++;
            fsrc = d;
        } else if (T == PX_DLY_SPACE) {
            float s = 0.0f;
            if (heads & 1) s += dly_tap_at(buf, N, w, rd * 0.33333f);
            if (heads & 2) s += dly_tap_at(buf, N, w, rd * 0.66667f);
            if (heads & 4) s += dly_tap_at(buf, N, w, rd);
            d = s * hn; fsrc = s * hf;                 /* loop gain stays <= FDBK whatever the heads */
            if (lg > 0.0f) {
                s = 0.0f;
                if (heads & 1) s += dly_tap_at(buf, N, w, rd * 0.33333f - lg);
                if (heads & 2) s += dly_tap_at(buf, N, w, rd * 0.66667f - lg);
                if (heads & 4) s += dly_tap_at(buf, N, w, rd - lg);
                d = s * hn;
            }
        } else if (T == PX_DLY_DUAL) {
            float a = dly_tap_at(buf, N, w, rd), b = dly_tap_at(buf, N, w, rd * 0.75f);
            fsrc = a;
            if (lg > 0.0f) { a = dly_tap_at(buf, N, w, rd - lg); b = dly_tap_at(buf, N, w, rd * 0.75f - lg); }
            d = 0.6f * (a + 0.8f * b);
        } else {
            d = dly_tap_at(buf, N, w, rd); fsrc = d;
            if (lg > 0.0f) d = dly_tap_at(buf, N, w, rd - lg);
        }
        if (Q) {
            float v = fsrc * q;
            fsrc = (float)(int)(v + (v >= 0.0f ? 0.5f : -0.5f)) * qi;
            if (lg > 0.0f) { v = d * q; d = (float)(int)(v + (v >= 0.0f ? 0.5f : -0.5f)) * qi; }
            else d = fsrc;
        }
        float fbk = bq_run(&hp, bq_run(&lp, fsrc)) * fb;
        if (S) fbk = px_tanh(fbk * sat) * satn;        /* unity for small signals */
        float wv = x + fbk, av = px_abs(wv);
        env = av > env ? av : env * 0.9999f;           /* (0.99995 a sample before) */
        rq = env < 2e-4f ? 0.0f : 0.5f;
        dly_write(buf, N, w, dl_q(wv, rq));
        if (++w >= N) w = 0;
#if PX_HALF_HB
        y0 = hb1_tick(&hbu, 0, d); y1 = hb1_tick(&hbu, 1, d); tick = 0;
        xb[k] = (xb[k] + y0 * mix) * strim;
#else
        {   /* v40: a gentle lift of the top (+1 dB at 5 kHz), for what the pair's average and the interpolation take off */
            const float dl = 1.15f * d - 0.15f * dp;
            dp = d; d = dl;
        }
        y0 = y1; y1 = d; tick = 0;
        xb[k] = (xb[k] + 0.5f * (y0 + d) * mix) * strim;
#endif
    }
#if PX_HALF_HB
    e->dly_hbd = hbd; e->dly_hbu = hbu;
#endif
    e->dly_tick = tick; e->dly_w = w; e->rev_cnt = rev_cnt; e->rev_start = rev_start;
    e->dly_xa = xa; e->dly_y0 = y0; e->dly_y1 = y1; e->dly_len = len; e->dly_ph = ph; e->dly_ph2 = ph2;
    e->dly_env = env; e->dly_rq = rq; e->dly_dp = dp;
    e->dly_lp.z1 = lp.z1; e->dly_lp.z2 = lp.z2; e->dly_hp.z1 = hp.z1; e->dly_hp.z2 = hp.z2;   /* (the state only: a knob may set the coefficients meanwhile, on the other core) */
}
static __attribute__((noinline)) void dly_block(px_engine *e, float *xb, int n, int t, float strim)
{
    /* v98: the types that read one plain tap share a copy (T only picks REVERSE, SPACE and DUAL, so DIGITAL, ANALOG, MEMORY, TAPE and LOFI were the same
     * code). Three copies here, five in the original (code space): plain, plain with modulation and saturation (flutter decided per sample), and the
     * general loop for the rest. The same operations in the same order in each: the sound does not depend on which one runs */
    PX_NEAR(e, dly_w);
    const int m = e->dly_wow > 0.0f || e->dly_mod > 0.0f, fl = e->dly_flut > 0.0f, q = e->dly_q > 0.0f, s = e->dly_sat > 0.0f;
    const int plain = t != PX_DLY_REVERSE && t != PX_DLY_SPACE && t != PX_DLY_DUAL;
    if (plain && !q) {
        if (!m && !fl && !s) { dly_loop(e, xb, n, strim, PX_DLY_DIGITAL, 0, 0, 0, 0); return; }
        if (m && s) { dly_loop(e, xb, n, strim, PX_DLY_DIGITAL, 1, fl, 0, 1); return; }
    }
    dly_loop(e, xb, n, strim, t, m, fl, q, s);                /* (anything else: decided per sample) */
}
PX_AINL static inline void rv_loop(px_engine *e, float *xb, int n, const float strim, const int ALG, const int SP, const int SH,
                                   const int GT)
{   /* v98: the loop's own state in locals (the tank, rv_plate / rv_fdn, keeps reading rv_ptr, rv_rq and dn from e) */
    const float rv_in = e->rv_in, rv_out = e->rv_out, mix = e->rv_mix, sp_a = e->sp_a, shim = e->rv_shim;
    const float dg = 1.0f - 0.4f * mix;                /* the dry part */
    const float sh_k = e->sh_k, sh_hk = e->sh_hk, hold = e->rv_hold, gate_rel = e->rv_gate_rel;
    int tick = e->rv_tick, sh_w = e->sh_w, hold_n = e->rv_hold_n;
    float xa = e->rv_xa, y0 = e->rv_y0, y1 = e->rv_y1, env = e->rv_env, fade = e->rv_fade, sh_out = e->sh_out;
    float sh_ph = e->sh_ph, sh_lp = e->sh_lp, sh_hp = e->sh_hp, genv = e->rv_genv, gg = e->rv_gg;
    float sp_z[6];
    for (int i = 0; i < 6; i++) sp_z[i] = e->sp_z[i];
    px_bq hp = e->rv_hp, tone = e->rv_tone;
    int16_t *const sh_buf = e->sh_buf;
    for (int k = 0; k < n; k++) {
        const float dn = (k & 1) ? 1e-15f : -1e-15f;   /* (not in e->rig_dn: the AMP's, maybe on the other core) */
        float x = xb[k];
        float inr = x * rv_in + sh_out + dn;
        if (SP) {                                      /* spring dispersion: chirpy all-pass chain */
            for (int i = 0; i < 6; i++) { float y = -sp_a * inr + sp_z[i]; sp_z[i] = inr + sp_a * y; inr = y; }
        }
        float acc;
#if PX_HALF_HB
        if (!tick) { xa = hb1_tick(&e->rv_hbd, 1, inr); tick = 1; acc = y1; }
        else {
            float in2 = 0.5f * (hb1_tick(&e->rv_hbd, 0, inr) + xa);
#else
        if (!tick) { xa = inr; tick = 1; acc = y1; }
        else {                                         /* one tick of the tank every 2 samples */
            float in2 = 0.5f * (xa + inr);
#endif
            float y = ALG ? rv_plate(e, in2) : rv_fdn(e, in2), aa = px_abs(y) + px_abs(in2);
            e->rv_ptr = (e->rv_ptr - 1) & RV_MASK;
            env = aa > env ? aa : env * 0.9999f;
            /* the last bits of a tail: fade it out over ~0.5 s, then let the ring empty itself (cut towards zero) */
            if (env < 5e-4f) fade *= 0.9997f; else fade = 1.0f;
            e->rv_rq = fade < 0.03f ? 0.0f : 0.5f;
            y = bq_run(&hp, y * fade * rv_out);        /* v40: the low cut at the tank's rate, as the stock */
#if PX_HALF_HB
            acc = hb1_tick(&e->rv_hbu, 0, y); y1 = hb1_tick(&e->rv_hbu, 1, y); tick = 0;
#else
            y0 = y1; y1 = y; tick = 0;
            acc = 0.5f * (y0 + y);
#endif
        }
        acc = bq_run(&tone, acc);                      /* (TONE at the full rate: it also takes the half rate's images down) */
        if (SH) {                                      /* octave-up shifter in the feedback loop */
            sh_buf[sh_w] = rg_q(acc);
            float s = ps_voice(sh_buf, sh_w, &sh_ph, -1.0f / 1024.0f, 1024.0f);
            if (++sh_w >= PX_PS_N) sh_w = 0;
            sh_lp += (s - sh_lp) * sh_k;
            sh_hp += (sh_lp - sh_hp) * sh_hk;          /* v35: only the upper octave goes round again */
            sh_out = (sh_lp - sh_hp) * shim;
        } else sh_out = 0.0f;
        if (GT) {
            float a = px_abs(x);
            genv = a > genv ? a : a + (genv - a) * 0.999f;
            if (genv > 0.01f) hold_n = (int)hold;
            float tg = 0.0f;
            if (hold_n > 0) { hold_n--; tg = 1.0f; }
            gg += (tg - gg) * (tg > gg ? 0.05f : gate_rel);
            if (gg < 1e-6f) gg = 0.0f;
            acc *= gg;
        }
        xb[k] = (x * dg + acc * mix * 1.4f) * strim;
    }
    e->rv_tick = tick; e->sh_w = sh_w; e->rv_hold_n = hold_n;
    e->rv_xa = xa; e->rv_y0 = y0; e->rv_y1 = y1; e->rv_env = env; e->rv_fade = fade; e->sh_out = sh_out;
    e->sh_ph = sh_ph; e->sh_lp = sh_lp; e->sh_hp = sh_hp; e->rv_genv = genv; e->rv_gg = gg;
    for (int i = 0; i < 6; i++) e->sp_z[i] = sp_z[i];
    e->rv_hp.z1 = hp.z1; e->rv_hp.z2 = hp.z2; e->rv_tone.z1 = tone.z1; e->rv_tone.z2 = tone.z2;   /* (the state only, as above) */
}
static __attribute__((noinline)) void rv_block(px_engine *e, float *xb, int n, float strim)
{
    PX_NEAR(e, rv_b);
    const int alg = e->rv_alg != 0, sp = e->sp_on != 0, sh = e->rv_shim > 0.0f, gt = e->rv_gate != 0;
    if (!alg && !sp && !sh && !gt) rv_loop(e, xb, n, strim, 0, 0, 0, 0);          /* room, hall, cathedral, ambient */
    else if (alg && !sp && !sh && !gt) rv_loop(e, xb, n, strim, 1, 0, 0, 0);      /* plate */
    else rv_loop(e, xb, n, strim, alg, sp, sh, gt);                                 /* spring, shimmer, gated (v98: spring's own copy went, RAM code space) */
}

static float px_os_p[PX_MAX_BLOCK] PX_LO(px_os_p);
/* The fitted amps' oversampling buffers: a piece of the network's rings, which nothing uses while the AMP type is not NAM
 * (rig_layout loads the model again when it is). Not the drives' (px_os_*): with the chain's end on the second core
 * (px_tail_*) an amp there and a drive here run at the same time. */
#define AMP_OS_U ((float *)(void *)px_nam_r1)
#define AMP_OS_M (AMP_OS_U + PX_OVERSAMPLE * PX_MAX_BLOCK)
#define AMP_OS_D (AMP_OS_M + 2 * PX_MAX_BLOCK)
typedef char px_amp_os_room[(PX_OVERSAMPLE + 6) * PX_MAX_BLOCK * 4u <= RIG_R1_BYTES ? 1 : -1];
static __attribute__((noinline)) void amp_run(px_engine *e, float *xb, int n, float strim)   /* a fitted amp */
{
    PX_NEAR(e, amp_n);
    /* supply sag: slow (~11 ms), its two divisions once a block */
    const float sag_pa = 1.0f / (1.0f + e->amp_sag * e->amp_sagk), sag_pre = 1.0f / (1.0f + e->amp_sag * e->amp_sagk * 0.3f);
    float *const ub = AMP_OS_U, *const pre = px_os_p;
    for (int k = 0; k < n; k++) pre[k] = bq_run(&e->amp_bright, bq_run(&e->amp_tight, xb[k])) * sag_pre;
    os_up(e->os_amp, pre, ub, n, PX_OVERSAMPLE, AMP_OS_M, AMP_OS_D);
    for (int j = 0; j < PX_OVERSAMPLE * n; j++) {
        e->rig_dn = ((j >> 2) & 1) ? 1e-15f : -1e-15f;
        float u = ub[j];
        for (int i = 0; i < e->amp_n; i++) u = amp_stage(e, i, u, (j & 3) == 0);
        ub[j] = u;
    }
    os_down(e->os_amp, ub, xb, n, PX_OVERSAMPLE, AMP_OS_M, AMP_OS_D);
    bq_block2(&e->ts_low, &e->ts_mid, xb, n);
    bq_block2(&e->ts_high, &e->amp_voice, xb, n);
    bq_block2(&e->amp_res, &e->amp_pres, xb, n);
    for (int k = 0; k < n; k++) xb[k] = op_run(&e->amp_cc, xb[k]);   /* 0.27: the last stage's shifted bias is an offset several times the power amp's range: without the cap it held the power amp shut, and the notes dropped out at high GAIN */
    float sag = e->amp_sag;
    const float pw = e->amp_pw, g = e->amp_pwn * sag_pa, out = e->amp_out;
    if (pw > 4.0f && !e->amp_nam) {                    /* 0.27 JCM900: its power amp clips so hard that at the base rate its harmonics folded back (GAIN over 70): at x2 */
        float *const u = AMP_OS_U;
        for (int k = 0; k < n; k++) { sag += (px_abs(xb[k]) - sag) * 0.002f; xb[k] *= pw; }
        hb1_up(&e->os_pa[0], xb, u, n, AMP_OS_D);
        for (int k = 0; k < 2 * n; k++) u[k] = px_tanh(u[k]);
        hb1_down(&e->os_pa[1], u, xb, n, AMP_OS_D);
        for (int k = 0; k < n; k++) xb[k] = (xb[k] * g * out + ((k & 1) ? 1e-15f : -1e-15f)) * strim;
        e->amp_sag = sag;
        return;
    }
    for (int k = 0; k < n; k++) {
        const float x = xb[k], dn = (k & 1) ? 1e-15f : -1e-15f;
        sag += (px_abs(x) - sag) * 0.002f;             /* power amp + supply sag */
        xb[k] = (px_tanh(x * pw) * g * out + dn) * strim;
    }
    e->amp_sag = sag;
}
#include "px_jcm900_run.h"
static __attribute__((noinline)) void rig_run(px_engine *e, int b, float *xb, int n, float strim)
{
    const px_preset_t *p = &e->run;
    int *const left = b == PX_B_AMP ? &e->amp_left : &e->cab_left;
    if (*left > 0 && (b == PX_B_AMP || b == PX_B_CAB)) {   /* the filters are on their way (rig_edit) */
        const int from = b == PX_B_AMP ? 0 : 5, to = b == PX_B_AMP ? 5 : 5 + e->cab_n;
        while (n > 0 && *left > 0) {
            const int m = n < RIG_GLIDE_N ? n : RIG_GLIDE_N, l = *left;
            for (int i = from; i < to; i++) bq_glide(rig_filter(e, i), &e->rig_t[i], 1.0f / (float)l);
            if (b == PX_B_AMP && e->amp_pos != e->amp_pos_t) {   /* GAIN itself moves: its stages and its level are far from a straight line apart (JCM900: 39 dB) */
                const float was = e->amp_g[0];
                amp_gain(e, p->type[PX_B_AMP], l == 1 ? e->amp_pos_t : e->amp_pos + (e->amp_pos_t - e->amp_pos) / (float)l);
                const float r = e->amp_g[0] / was;
                if (r < 1.0f && e->amp_hard != JB_HARD) for (float c = r, *v = e->amp_env; v < e->amp_env + e->amp_n; v++, c *= r) *v *= c;   /* turned down: the caps' charge with what reaches each stage, else the bias is wrong for 0.1 s and the level lifts it */
            }
            *left = 0; rig_run(e, b, xb, m, strim); *left = l - 1;
            xb += m; n -= m;
        }
        if (!n) return;
    }
    switch (b) {
    case PX_B_DRIVE: drive_buffer(&e->drive, e->os_drv, xb, n, e->drv_os); break;
    case PX_B_AMP:
        if (e->amp_hard == JB_HARD && !e->amp_nam) { jb_run(e, xb, n, strim); return; }
        if (!e->amp_nam) { if (e->amp_n > 0) { amp_run(e, xb, n, strim); return; } break; }
        if (e->amp_n > 0) {                            /* a frozen amp (px_rig.h rc_frz) */
            for (int k = 0; k < n; k++) xb[k] *= e->nam_in_g;
            amp_run(e, xb, n, strim);
            return;
        }
        if (px_nam_m.ready) { nam_run(e, xb, n, strim); return; }
        break;                                         /* (NAM without its model, FROZEN without its numbers: passes through) */
    case PX_B_CAB:
        if (!e->cab_n) break;                          /* DI */
        bq_chain(e->cab, e->cab_n, xb, n);
        cab_detail_run(e, xb, n, strim);
        return;
    case PX_B_DELAY:
        dly_block(e, xb, n, p->type[PX_B_DELAY] % PX_DLY_COUNT, strim);   /* (it and the reverb share no buffer: they may be on different cores, px_tail.h) */
        return;
    default:
        rv_block(e, xb, n, strim);
        return;
    }
    for (int k = 0; k < n; k++) xb[k] *= strim;
}
