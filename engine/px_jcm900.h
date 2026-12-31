/* SPDX-License-Identifier: GPL-3.0-only
 * AMP JCM900 B: the lead channel of the Marshall JCM900 Dual Reverb 4500, from the component values on Marshall's drawings (CD0189 issue 2; where the
 * model had to choose, tools/jcm900_ref.c says so). Unlike the fitted amps (px_rig.h AV) each part is the circuit's:
 *     V1a, its 0.68 uF cathode capacitor a state -> 10 nF -> GAIN, half of it a divider -> the op-amp, its gain GAIN's other half -> its rails, the two
 *     LEDs and V1b, one curve -> the tone controls -> PRESENCE, in V2a's cathode -> V2a -> V2b -> the master (fixed) -> the power amp
 * The valves are curves solved offline (px_jcm900_tab.h; processing in px_jcm900_run.h). All of it at four times the rate, in the fitted amps' buffers. Its state is theirs too: one
 * amp plays at a time, and a change of type starts from rest. Settings glide as theirs do (rig_edit): the op-amp is amp_bright, the tone controls
 * ts_low and ts_mid, PRESENCE amp_pres, GAIN's divider amp_g[0], V1a's load amp_g[1]; V1a's cathode is amp_env[0], as its distance from rest. Part of px_dsp.c. */
#pragma once
#define JB_HARD 2                                      /* amp_hard: this amp, not a fitted one */
#define JB_MASTER 0.1f
/* (n1 s + n0) or a second-order pair, polynomials in s, onto a biquad at fs (bilinear) */
static void jb_bil(px_bq *b, float fs, float n0, float n1, float n2, float d0, float d1, float d2)
{
    const float k = 2.0f * fs, k2 = k * k;
    bq_set(b, n0 + n1 * k + n2 * k2, 2.0f * (n0 - n2 * k2), n0 - n1 * k + n2 * k2, d0 + d1 * k + d2 * k2, 2.0f * (d0 - d2 * k2), d0 - d1 * k + d2 * k2);
}
/* the tone controls: treble 220k with 220 pF, bass 1M (audio), mid 22k, 56k and two 22 nF (D. Yeh's formula for this network), time in 0.1 ms. Its third
 * order is split at the slowest pole: a high-pass, and a biquad */
static void jb_tone(px_engine *e, float fs, float t, float m, float l)
{
    const float r1 = 2.2f, r2 = 10.0f, r3 = 0.22f, r4 = 0.56f, c1 = 0.22f, c2 = 22.0f, c3 = 22.0f;   /* 100k, nF: products in 0.1 ms */
    const float m1 = m * (1.0f - m), c12 = c1 * c2, c13 = c1 * c3, c23 = c2 * c3, c123 = c12 * c3;
    const float b1 = t * c1 * r1 + m * c3 * r3 + l * (c1 + c2) * r2 + (c1 + c2) * r3;
    const float b2 = t * (c12 + c13) * r1 * r4 - m * m * (c13 + c23) * r3 * r3 + m * (c13 * r1 * r3 + (c13 + c23) * r3 * r3)
                   + l * (c12 * r1 * r2 + (c12 + c13) * r2 * r4) + l * m * (c13 + c23) * r2 * r3 + c12 * r1 * r3 + (c12 + c13) * r3 * r4;
    const float b3 = c123 * (l * m * r2 * r3 * (r1 + r4) + m1 * r3 * r3 * (r1 + r4) + t * (1.0f - m) * r1 * r3 * r4 + t * l * r1 * r2 * r4);
    const float a1 = c1 * (r1 + r3) + c2 * (r3 + r4) + c3 * r4 + m * c3 * r3 + l * (c1 + c2) * r2;
    const float a2 = m * (c13 * r1 * r3 - c23 * r3 * r4 + (c13 + c23) * r3 * r3) + l * m * (c13 + c23) * r2 * r3 - m * m * (c13 + c23) * r3 * r3
                   + l * ((c12 + c13 + c23) * r2 * r4 + c12 * r1 * r2) + (c12 + c13) * r1 * r4 + (c12 + c13 + c23) * r3 * r4 + c12 * r1 * r3;
    const float a3 = c123 * (l * m * r2 * r3 * (r1 + r4) + m1 * r3 * r3 * (r1 + r4) + (1.0f - m) * r1 * r3 * r4 + l * r1 * r2 * r4);
    float x = a1;                                      /* the time constants are the roots of x^3 - a1 x^2 + a2 x - a3, all real: Newton from above */
    for (int i = 0; i < 24; i++) x -= (((x - a1) * x + a2) * x - a3) / ((3.0f * x - 2.0f * a1) * x + a2);
    const float f = fs * 1e-4f;
    jb_bil(&e->ts_mid, f, 0.0f, x, 0.0f, 1.0f, x, 0.0f);
    jb_bil(&e->ts_low, f, b1 / x, b2 / x, b3 / x, 1.0f, a1 - x, a3 / x);
}
/* GAIN, a linear 220k pot with its slider at earth: one side of it is the divider in front of the op-amp, the other its gain resistor */
static inline float jb_pot(float g) { return 0.03f + 0.97f * g; }   /* (the real one is silent at 0; the pedal's amps are not) */
static void jb_gain(px_engine *e, float g)
{
    static const float LVL[11] = {-23.81f, -30.92f, -32.23f, -32.80f, -33.15f, -33.40f, -33.61f, -33.77f, -33.96f, -34.16f, -34.46f};                  /* the level at each tenth of GAIN, as AMP_LVL */
    const float rl = jb_pot(g) * 220e3f, ln = 1.0f / (1.0f / (220e3f + rl) + 1.0f / 110e3f);   /* ln: what V1a's coupling capacitor sees, GAIN's side beside channel A's network (its curve has 80k) */
    float gi = g * 10.0f; int i = (int)gi; if (i > 9) i = 9;
    e->amp_pos = g;
    e->amp_g[0] = ln / (ln + 10e3f) * rl / (220e3f + rl);
    e->amp_g[1] = 1.0f / 100e3f + 1.0f / (10e3f + ln);
    op_hp(&e->amp_hp[0], e->sr * PX_OVERSAMPLE, 1.0f / (6.2831853f * 10e-9f * (48e3f + ln)));   /* 10 nF with V1a's 38k, 10k and ln */
    e->amp_out = db2lin(LVL[i] + (LVL[i + 1] - LVL[i]) * (gi - (float)i));
}
static void rc_jb(px_engine *e, const uint8_t *q)
{
    const float fs = e->sr * PX_OVERSAMPLE, g = f01(q[0]), p = 1.0f - f01(q[4]);
    e->amp_n = 1; e->amp_hard = JB_HARD; e->amp_pw = 0.0f;
    {   /* the op-amp, 1 + (470k || 220 pF) / (rw + 22k || (12k + 0.1 uF)): time in 0.1 ms, resistance in k */
        const float rw = (1.0f - jb_pot(g)) * 220.0f + 0.001f, tf = 1.034f, t3 = 34.0f, t1 = 12.0f, n0 = rw + 22.0f, n1 = rw * t3 + 22.0f * t1;
        jb_bil(&e->amp_bright, fs * 1e-4f, n0 + 470.0f, n1 + n0 * tf + 470.0f * t3, n1 * tf, n0, n1 + n0 * tf, n1 * tf);
    }
    jb_tone(e, fs, f01(q[3]), f01(q[2]), (powf(81.0f, f01(q[1])) - 1.0f) / 80.0f);
    {   /* V2a's cathode: 1k beside 0.22 uF and the 10k PRESENCE pot; the anode's 142k over it */
        const float rx = p * 10.0f + 0.05f, d = 142.0f, c = 2.2f;   /* k, 0.1 ms per k */
        jb_bil(&e->amp_pres, fs * 1e-4f, d + 101.0f, (d + 101.0f) * c * (rx + 1.0f), 0.0f, d + 101.0f, d * c * (rx + 1.0f) + 101.0f * c * rx, 0.0f);
    }
    op_hp(&e->amp_hp[1], fs, 12.2f); op_hp(&e->amp_hp[2], fs, 8.5f); op_hp(&e->amp_hp[3], fs, 10.0f);
    e->amp_envk = 1.0f / (0.68e-6f * fs);
    jb_gain(e, g);
}
