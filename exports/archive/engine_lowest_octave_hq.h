/* OpenPocket Lowest Octave HQ — standalone C99, link with -lm
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Adapted from 49a26ee, engine/px_dsp and px_erb.
 * Keep one instance per stream. Normalized mono floats, 44100 or 48000 Hz.
 *   static op_lowest_octave_hq fx;
 *   op_lowest_octave_hq_init(&fx, 44100.0f);  // once, or to reset
 *   op_lowest_octave_hq_set(&fx, 50, 50, 50, 50);  // optional, defaults shown
 *   op_lowest_octave_hq_process(&fx, samples, count);  // in place
 * Controls are 0..100. Apply edits between blocks.
 * The down voice adds harmonics after selection. Dry and up remain independent.
 * Dry, octave down, octave up, range (0 disables the low voice cutoff).
 */
#ifndef OPENPOCKET_LOWEST_OCTAVE_HQ_H
#define OPENPOCKET_LOWEST_OCTAVE_HQ_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define opl_PI_F 3.14159265f
#define opl_ERB_GAIN_UP   0.631f                           /* v62: the 26-band bank at the 29-band one's wet level (loops) */
#define opl_ERB_GAIN_DOWN 1.451f
static inline float opl_f01(uint8_t v) { return (float)(v > 100 ? 100 : v) * 0.01f; }
#define opl_ERB_LOW   60.0f                                /* the first band's centre (Hz) */
#define opl_ERB_O_BANDS 26
#define opl_ERB_L_S0    30.0f
#define opl_ERB_L_SC    0.06f
#define opl_ERB_L_WIDTH 1.0f
#define opl_ERB_FULL  ((float)opl_ERB_O_BANDS)
#define opl_PHASE_BANDS 5  /* resolve overlapping low-string peaks up through the open G */
#define opl_LOW_MAKEUP 2.8f                                /* v73: +9 dB at RANGE 1 */
#define opl_PX_LOWEST_HQ_GAIN 1.4f                         /* Synth2: LOWEST OCTAVE HQ's own octave-down gain, on top of opl_LOW_MAKEUP (not shared with POLY OCTAVE HQ) */
#define opl_LOW_RANGE_BOOST 0.7f                           /* Synth2: LOWEST OCTAVE HQ extra make-up at RANGE 1 (x1.7, +4.6 dB) */
#define opl_LOW_ATTACK  0.06f                              /* v73: 1.5 ms at 11.025 kHz */
typedef struct { float r, i; } opl_px_erb_complex;
typedef struct { float b0; opl_px_erb_complex b1, b2, a1, a2; } opl_px_erb_band;
typedef struct {
    opl_px_erb_complex z1[opl_ERB_O_BANDS], z2[opl_ERB_O_BANDS];
    opl_px_erb_complex a[opl_ERB_O_BANDS], b[opl_ERB_O_BANDS];
    float input[32], up[32];                           /* 44.1 kHz in; 22.05 kHz out (its odd slots stay zero) */
    float in2[32], up2[32];                            /* v49: 22.05 kHz in; 11.025 kHz out (the voices, mixed) */
    uint8_t half_phase[opl_ERB_O_BANDS];
    float low_env[opl_ERB_O_BANDS];                       /* v73: each band's level, for the lowest-note selection */
    /* Band indices are stored plus one so a reset starts unlocked. */
    opl_px_erb_complex previous[opl_PHASE_BANDS];
    float drift[opl_PHASE_BANDS];
    int locked, pending, age, ticks;
    /* Three cascaded stages round both ends of each band fade. */
    float gate[opl_ERB_O_BANDS][3];
    unsigned pos, pos2, idle;
} op_low_state;

typedef struct {
    opl_px_erb_band bands[opl_ERB_O_BANDS];
    opl_px_erb_band focus[opl_ERB_O_BANDS];
    float edge[opl_PHASE_BANDS];
    float hb[8], dry, down, up, range;
    int raw_down;     /* skip harmonic enhancement for the pedal's isolated octave */
    int lead_recovery;  /* compact bank can follow upper notes without a long onset wait */
    float env_k;
    int period;
    float open_k, close_k, dc_k, dc;
    int count;   /* active bands, limited to the low register in virtual_bass.h */
    op_low_state state;
} op_lowest_octave_hq;

static int opl_erb_range_note(int value) { return 35 + (value - 1) * 42 / 100; } /* B1–E5 */
static float opl_erb_range_band(int value, float spacing, float growth)
{
    if (value == 0) return opl_ERB_FULL;
    const float hz = 440.0f * powf(2.0f, ((float)opl_erb_range_note(value) + 0.5f - 69.0f) / 12.0f);
    /* v49: the band position of hz in the bank (fractional, between its centres) */
    float c = opl_ERB_LOW, i = 0.0f;
    while (i < opl_ERB_FULL - 1.0f) {
        const float next = c + spacing + growth * c;
        if (hz < next) return i + (hz - c) / (next - c);
        c = next;
        i += 1.0f;
    }
    return i;
}
static inline float opl_erb_halfband(const float *samples, unsigned pos, const float *coeff)
{
    float y = 0.5f * samples[(pos - 15) & 31];
    for (unsigned i = 0; i < 8; ++i) {
        const unsigned offset = 2 * i + 1;
        y += coeff[i] * (samples[(pos - 15 + offset) & 31] + samples[(pos - 15 - offset) & 31]);
    }
    return y;
}
static inline float opl_erb_inverse_root(float power)
{
    union { float f; uint32_t u; } root = { .f = power };
    root.u = 0x5f3759dfu - (root.u >> 1);
    float inv = root.f;
    inv *= 1.5f - (0.5f * power * inv) * inv;
    inv *= 1.5f - (0.5f * power * inv) * inv;
    return inv;
}

static inline opl_px_erb_complex opl_filter(op_low_state *state, const opl_px_erb_band *b,
                                             int i, float x)
{
    const float real = b->b0 * x + state->z1[i].r;
    const float imag = state->z1[i].i;
    state->z1[i].r = b->b1.r * x - (b->a1.r * real - b->a1.i * imag) + state->z2[i].r;
    state->z1[i].i = b->b1.i * x - (b->a1.r * imag + b->a1.i * real) + state->z2[i].i;
    state->z2[i].r = b->b2.r * x - (b->a2.r * real - b->a2.i * imag);
    state->z2[i].i = b->b2.i * x - (b->a2.r * imag + b->a2.i * real);
    return (opl_px_erb_complex){real, imag};
}

/* Bounded asymmetric soft clip. Block only the DC of the nonlinear
 * component so a quiet fundamental keeps its original phase. */
static inline float opl_excite(float x, float drive, float amount, float k, float *dc)
{
    float z = x * drive;
    float soft = z / sqrtf(1.0f + z*z);
    float delta = (soft + 0.32f * soft * soft) / drive - x;
    *dc += k * (delta - *dc);
    return x + amount * (delta - *dc);
}

/* Choose one low peak, never the sum of several open gates. Compare with
 * the strongest band inside RANGE. A held note gets a lower threshold so
 * a louder upper string cannot steal it during a short amplitude dip. */
static inline void opl_select(const op_lowest_octave_hq *e, op_low_state *s)
{
    const float *v = s->low_env;
    float peak = 0;
    int n = 0;
    while (n < e->count && n < e->range + 0.5f) {
        if (v[n] > peak) peak = v[n];
        ++n;
    }
    int next = 0;
    const int old = s->locked - 1;
    if (peak > 0.0004f) {
        for (int i = 0; i < n; ++i) {
            if (v[i] < peak * 0.105f || v[i] < 0.0004f) continue;
            if (i && v[i] < v[i-1]) continue;
            if (i+1 < e->count && v[i] < v[i+1] && (i >= opl_PHASE_BANDS || s->drift[i] > 0)) continue;
            next = i+1;
            break;
        }
        if (old >= 0 && old < n && next) {
            int delta = next - s->locked;
            const int lower_string = delta < 0 && next <= opl_PHASE_BANDS && s->drift[next-1] <= 0;
            if ((delta == 1 || delta == -1) && !lower_string && v[old] > 0.75f * v[next-1])
                next = s->locked;
            if (delta > 1 && v[old] > 0.065f * peak && v[old] > 0.00035f &&
                (!old || v[old] >= v[old-1]) && v[old] >= v[old+1])
                next = s->locked;
        }
    }
    /* A ringing upper string can outlast the root. Keep the original
     * voice until it has actually decayed or a new upper attack dominates. */
    if (old >= 0 && old < n && next > s->locked + 1 && v[old] > 0.00025f &&
        v[old] > peak * 0.04f && old < opl_PHASE_BANDS && s->drift[old] <= 0)
        next = s->locked;
    if (next != s->pending) { s->pending = next; s->age = 0; }
    if (next == s->locked) return;
    /* Each decision spans about 1 ms. Give low fundamentals time to
     * establish on a pick, and wait longer before following an upper note. */
    int wait;
    if (!next) wait = 6;
    else if (!s->locked) wait = (!e->lead_recovery && next > 12) ? 15 : 7;
    else if (next == s->locked + 1 && next <= opl_PHASE_BANDS &&
             v[next-1] > 3.0f*v[old]) wait = 8; /* lower string has stopped */
    else if (next > s->locked) wait = 24;
    else wait = 7;
    if (++s->age >= wait) s->locked = next;
}

static inline float opl_erb_bank(op_lowest_octave_hq *e, op_low_state *state, float x)
{
    const float range = e->range;
    const opl_px_erb_band *bands = e->bands;
    float raised = 0, lowered = 0;
    if (++state->ticks >= e->period) { state->ticks = 0; opl_select(e, state); }
    for (int i = 0; i < e->count; ++i) {
        const opl_px_erb_band *b = &bands[i];
        const opl_px_erb_complex z = opl_filter(state, b, i, x);
        if (e->up != 0.0f) {
            float rr = z.r*z.r, ii = z.i*z.i;
            raised += (rr - ii) * opl_erb_inverse_root(rr + ii + 1e-24f);
        }
        /* A second complex section on the down path attenuates neighbours
         * before phase halving. The octave-up voice keeps its original filter. */
        b = &e->focus[i];
        const float real = b->b0*z.r + state->a[i].r;
        const float imag = b->b0*z.i + state->a[i].i;
        state->a[i].r = b->b1.r*z.r - b->b1.i*z.i - (b->a1.r*real - b->a1.i*imag) + state->b[i].r;
        state->a[i].i = b->b1.i*z.r + b->b1.r*z.i - (b->a1.r*imag + b->a1.i*real) + state->b[i].i;
        state->b[i].r = b->b2.r*z.r - b->b2.i*z.i - (b->a2.r*real - b->a2.i*imag);
        state->b[i].i = b->b2.i*z.r + b->b2.r*z.i - (b->a2.r*imag + b->a2.i*real);

        /* Phase doubling is Re(z² / |z|). For phase halving, track the
         * square root's sign across each crossing of the negative real axis. */
        const float rr = real * real, ii = imag * imag, power = rr + ii + 1e-24f;
        /* A weak low string may be a shoulder rather than a local peak.
         * Compare its phase advance with the upper edge of this band. A
         * higher string leaking through the filter rotates too quickly. */
        if (i < opl_PHASE_BANDS) {
            const opl_px_erb_complex prev = state->previous[i];
            float cross = prev.r*imag - prev.i*real;
            float dot = prev.r*real + prev.i*imag;
            state->drift[i] += 0.018f * (cross - e->edge[i]*dot - state->drift[i]);
            state->previous[i] = (opl_px_erb_complex){real,imag};
        }
        const float inv = opl_erb_inverse_root(power);
        float *env = &state->low_env[i];
        const float level = power * inv;
        *env += (level - *env) * (level > *env ? opl_LOW_ATTACK : e->env_k);
        const float g = state->locked == i+1 ? 1.0f : 0.0f;
        float *gate = state->gate[i];
        /* Preserve the fade trajectory even if a second selection interrupts
         * the first. Stage 0 handles attack/release, the following stages
         * keep the output slope smooth when the target changes. */
        if (g || gate[2] > 1e-8f || gate[0] > 0.0f) {
            gate[0] += (g - gate[0]) * (g ? e->open_k : e->close_k);
            gate[1] += (gate[0] - gate[1]) * e->close_k;
            gate[2] += (gate[1] - gate[2]) * e->close_k;
            if (!g && gate[2] < 1e-8f)
                gate[0] = gate[1] = gate[2] = 0.0f;
        }

        const unsigned negative = imag < 0.0f;
        unsigned phase = state->half_phase[i];
        if (real < 0.0f && (phase & 1) != negative) phase ^= 2;
        state->half_phase[i] = (uint8_t)((phase & 2) | negative);
        /* Taper the octave-down band mix around the selected input pitch.
         * Keep phase history for every band while the dial moves. */
        float weight = range + 0.5f - (float)i;
        if (weight > 1.0f) weight = 1.0f;
        weight *= gate[2];
        if (e->down != 0.0f && weight > 1e-6f) {
            /* |z| cos(arg(z)/2), evaluated without a per-band division. */
            const float half_cosine_squared = 0.5f + 0.5f * real * inv;
            const float squared = half_cosine_squared > 0.0f ? power * half_cosine_squared + 1e-30f : 1e-30f;
            float sample = squared * opl_erb_inverse_root(squared);
            if (weight < 1.0f) sample *= weight;
            lowered += (phase & 2) ? -sample : sample;
        }
    }
    /* Shape the selected low voice only, before the output level control. */
    float sub = lowered * opl_ERB_GAIN_DOWN;
    if (!e->raw_down && e->down != 0.0f) sub = opl_excite(sub, 32.0f, 0.36f, e->dc_k, &e->dc);
    else e->dc = 0;
    return e->up * raised * opl_ERB_GAIN_UP + e->down * sub;
}

static inline float opl_erb_octaves(op_lowest_octave_hq *e, float input)
{
    op_low_state *state = &e->state;
    if (e->up == 0 && e->down == 0) {
        e->dc = 0;
        if (state->idle >= 64) return 0.0f;
        if (++state->idle == 64) { memset(state, 0, sizeof *state); state->idle = 64; return 0.0f; }
    } else state->idle = 0;
    const unsigned pos = state->pos;
    state->input[pos] = input;
    if ((pos & 1) == 0) {                              /* 22.05 kHz */
        const unsigned p2 = state->pos2;
        state->in2[p2] = opl_erb_halfband(state->input, pos, e->hb);
        if ((p2 & 1) == 0)                             /* 11.025 kHz: the bank */
            state->up2[p2] = opl_erb_bank(e, state, opl_erb_halfband(state->in2, p2, e->hb));
        /* back up to 22.05 kHz (the odd slots of up2 stay zero: their centre tap alone) */
        state->up[pos] = (p2 & 1) ? state->up2[(p2 - 15) & 31] : 2.0f * opl_erb_halfband(state->up2, p2, e->hb);
        state->pos2 = (p2 + 1) & 31;
    }
    state->pos = (pos + 1) & 31;
    /* The upsampler's odd samples need only the centre tap. Its even samples
     * use the surrounding taps. The odd history slots stay zero. */
    if (pos & 1) return state->up[(pos - 15) & 31];
    return 2.0f * opl_erb_halfband(state->up, pos, e->hb);
}

static inline void op_lowest_octave_hq_set(op_lowest_octave_hq *s, uint8_t dry,
                                            uint8_t down, uint8_t up, uint8_t range)
{
    const int v = range > 100 ? 100 : range;
    const float boost = v == 0 ? 1.0f : 1.0f + opl_LOW_RANGE_BOOST * (1.0f - (float)(v - 1) / 99.0f);
    s->dry = opl_f01(dry);
    s->down = (opl_f01(down) * 1.2f) * 1.50f * (opl_LOW_MAKEUP * opl_PX_LOWEST_HQ_GAIN * boost);
    s->up = opl_f01(up) * 3.02f;
    s->range = opl_erb_range_band(v, opl_ERB_L_S0, opl_ERB_L_SC);
}

static inline opl_px_erb_band opl_band(float center, float bandwidth, float rate)
{
    const float omega = opl_PI_F * bandwidth / rate;
    const float a0 = 1.0f / (1.0f + 0.70710678f * sinf(omega));
    const float half_sine = sinf(0.5f * omega);
    const float b0 = a0 * half_sine * half_sine;
    const float a1 = -2.0f * cosf(omega) * a0, a2 = 2.0f * a0 - 1.0f;
    const float phase = 2.0f * opl_PI_F * center / rate;
    const float c = cosf(phase), sn = sinf(phase);
    const float c2 = c * c - sn * sn, s2 = 2.0f * c * sn;
    return (opl_px_erb_band){ b0, {2.0f * b0 * c, 2.0f * b0 * sn},
                             {b0 * c2, b0 * s2}, {a1 * c, a1 * sn}, {a2 * c2, a2 * s2} };
}

static inline void op_lowest_octave_hq_init(op_lowest_octave_hq *s, float sample_rate)
{
    memset(s, 0, sizeof *s);
    const float rate = sample_rate * 0.25f;
    s->count = opl_ERB_O_BANDS;
    s->period = (int)(rate * 0.001f + 0.5f);
    s->env_k = 1.0f - expf(-1.0f / (rate * 0.007f));
    s->open_k = 1.0f - expf(-1.0f / (rate * 0.0045f));
    s->close_k = 1.0f - expf(-1.0f / (rate * 0.0012f));
    s->dc_k = 1.0f - expf(-2.0f * opl_PI_F * 12.0f / rate);
    const float s0 = opl_ERB_L_S0, sc = opl_ERB_L_SC, width = opl_ERB_L_WIDTH;
    float center = opl_ERB_LOW;
    for (int i = 0; i < opl_ERB_O_BANDS; ++i, center += s0 + sc * center) {
        float spacing = s0 + sc * center;
        if (i < opl_PHASE_BANDS) {
            const float angle = 2.0f * opl_PI_F * (center + 0.75f*spacing) / rate;
            s->edge[i] = sinf(angle) / cosf(angle);  /* pedal libm has no tanf */
        }
        s->bands[i] = opl_band(center, width * spacing, rate);
        /* Offset the second pass toward the gap above each centre. This
         * avoids losing notes that land halfway between two filters. */
        s->focus[i] = opl_band(center + 0.405f * spacing, 0.78f * spacing, rate);
    }
    for (int i = 0; i < 8; ++i) {
        const float offset = (float)(2 * i + 1);
        const float window = 0.54f + 0.46f * cosf(2.0f * opl_PI_F * offset / 30.0f);
        s->hb[i] = (i & 1 ? -window : window) / (opl_PI_F * offset);
    }
    op_lowest_octave_hq_set(s, 50, 50, 50, 50);
}

static inline void op_lowest_octave_hq_process(op_lowest_octave_hq *s, float *samples, int count)
{
    for (int i = 0; i < count; ++i)
        samples[i] = samples[i] * s->dry + opl_erb_octaves(s, samples[i]);
}

#endif
