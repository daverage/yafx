/* OpenPocket virtual bass — C99, link -lm. Keep both companion headers nearby.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Choose one prefix: op_bass_erb (compact) or op_bass_sola (string attack).
 *   static op_bass_erb player;
 *   op_bass_erb_init(&player, 44100.0f);
 *   op_bass_erb_set(&player, 0, 100, 50, 50, 50);
 *   op_bass_erb_process(&player, samples, count);
 * Fully wet, normalized mono floats. Controls match op_bass_sim. Use one
 * instance per stream. These are low-string selectors, not source separation:
 * close intervals, inversions and weak fundamentals can fool either one.
 */
#ifndef OPENPOCKET_VIRTUAL_BASS_H
#define OPENPOCKET_VIRTUAL_BASS_H
#include "bass_sim.h"
#include "lowest_octave_hq.h"

enum { OPV_BANDS = 12 };

typedef struct {
    float fast, slow, bite, dc, attack, kfast, kslow, decay, kdc;
} opv_pick;

static inline void opv_pick_init(opv_pick *p, float sr)
{
    p->kfast = opb_onepole_k(sr, 0.002f);
    p->kslow = opb_onepole_k(sr, 0.035f);
    p->decay = 1.0f - opb_onepole_k(sr, 0.055f);
    p->kdc = opb_onepole_k(sr, 1.0f / (2.0f * opl_PI_F * 12.0f));
}

/* The unfiltered pick controls brightness but never enters the bass mix. */
static inline float opv_shape(opv_pick *p, float input, float sub, float amount)
{
    p->fast += p->kfast * (fabsf(input) - p->fast);
    p->slow += p->kslow * (p->fast - p->slow);
    float rise = opb_bg_clip01((p->fast - 1.6f * p->slow) / (p->fast + 0.002f));
    p->bite *= p->decay;
    if (rise > p->bite) p->bite = rise;
    float drive = (0.6f + p->bite * p->attack) / (0.025f + p->slow);
    return opl_excite(sub, drive, amount, p->kdc, &p->dc);
}

/* The compact path has no SOLA history. The selected octave already has
 * gentle saturation, then the pick drives a second stage at full rate. */
typedef struct {
    op_lowest_octave_hq low;
    opb_px_bg voice;
    opv_pick pick;
    float sr;
} op_bass_erb;

static inline void op_bass_erb_set(op_bass_erb *s, uint8_t model, uint8_t tone,
                                   uint8_t attack, uint8_t sustain, uint8_t level)
{
    const uint8_t q[] = {model, tone, attack, sustain, level};
    s->pick.attack = 3.0f * opb_f01(attack);
    opb_bg_set(&s->voice, s->sr, q);
}

static inline void op_bass_erb_init(op_bass_erb *s, float sr)
{
    memset(s, 0, sizeof *s);
    s->sr = sr;
    opv_pick_init(&s->pick, sr);
    op_lowest_octave_hq_init(&s->low, sr);
    s->low.count = OPV_BANDS;
    s->low.lead_recovery = 1;
    op_lowest_octave_hq_set(&s->low, 0, 55, 0, 0);
    op_bass_erb_set(s, 0, 100, 50, 50, 50);
}

static inline void op_bass_erb_process(op_bass_erb *s, float *samples, int count)
{
    for (int i = 0; i < count; ++i) {
        float x = samples[i];
        samples[i] = opv_shape(&s->pick, x, opl_erb_octaves(&s->low, x), 0.55f);
    }
    opb_bg_run(&s->voice, samples, count, 1.0f);
}

/* The SOLA path uses the bank only as a sidechain. Two state-variable
 * sections form a fourth-order Butterworth low-pass before the shifter. */
typedef struct {
    op_bass_sim sim;
    op_lowest_octave_hq detector;
    opv_pick pick;
    float z[4], cutoff, target, slew;
    unsigned ticks;
} op_bass_sola;

static inline void op_bass_sola_set(op_bass_sola *s, uint8_t model, uint8_t tone,
                                    uint8_t attack, uint8_t sustain, uint8_t level)
{
    s->pick.attack = 2.0f * opb_f01(attack);
    op_bass_sim_set(&s->sim, model, tone, attack, sustain, level);
}

static inline void op_bass_sola_init(op_bass_sola *s, float sr)
{
    memset(s, 0, sizeof *s);
    op_bass_sim_init(&s->sim, sr);
    op_lowest_octave_hq_init(&s->detector, sr);
    opv_pick_init(&s->pick, sr);
    s->pick.attack = 1.0f;
    s->cutoff = s->target = 120.0f;
    s->slew = opb_onepole_k(sr, 0.008f);
}

static inline void opv_detect(op_bass_sola *s, float x)
{
    op_low_state *d = &s->detector.state;
    const float *hb = s->detector.hb;
    unsigned p = d->pos;
    d->input[p] = x;
    d->pos = (p + 1) & 31;
    if (p & 1) return;
    unsigned p2 = d->pos2;
    d->in2[p2] = opl_erb_halfband(d->input, p, hb);
    d->pos2 = (p2 + 1) & 31;
    if (p2 & 1) return;
    float y = opl_erb_halfband(d->in2, p2, hb);
    float peak = 0;
    float *env = d->low_env;
    for (int i = 0; i < OPV_BANDS; ++i) {
        opl_px_erb_complex z = opl_filter(d, &s->detector.bands[i], i, y);
        float power = z.r*z.r + z.i*z.i;
        env[i] += (power - env[i]) * (power > env[i] ? 0.03f : 0.004f);
        if (env[i] > peak) peak = env[i];
    }
    /* Ignore skirts. Interpolate the first substantial local peak. */
    if ((++s->ticks & 15) || peak < 1e-8f) return;
    float hz = opl_ERB_LOW;
    for (int i = 0; i < OPV_BANDS; ++i) {
        float left = i ? env[i-1] : 0;
        float right = i+1 < OPV_BANDS ? env[i+1] : 0;
        float spacing = opl_ERB_L_S0 + opl_ERB_L_SC * hz;
        if (env[i] >= 0.04f * peak && env[i] >= left && env[i] >= right) {
            float offset = 0.5f * (right - left) / (2*env[i] - left - right + 1e-15f);
            float fc = 1.35f * (hz + spacing * offset);
            s->target = fc < 110 ? 110 : fc > 420 ? 420 : fc;
            return;
        }
        hz += spacing;
    }
}

static inline float opv_lp(float *z, float x, float g, float damping)
{
    float band = (z[0] + g*(x - z[1])) / (1 + g*(g + damping));
    float low = z[1] + g*band;
    z[0] = 2*band - z[0];
    z[1] = 2*low - z[1];
    return low;
}

static inline void op_bass_sola_process(op_bass_sola *s, float *samples, int count)
{
    for (int i = 0; i < count; ++i) {
        float x = samples[i];
        opv_detect(s, x);
        s->cutoff += s->slew * (s->target - s->cutoff);
        /* tan(pi*fc/sr) differs by <0.04% in this range. */
        float g = opl_PI_F * s->cutoff / s->sim.sr;
        float lo = opv_lp(s->z, x, g, 1.847759f);
        lo = opv_lp(s->z+2, lo, g, 0.765367f);
        samples[i] = opv_shape(&s->pick, x, opb_td_sample(&s->sim.shift, lo), 0.32f);
    }
    opb_bg_run(&s->sim.bass, samples, count, 1.0f);
}
#endif
