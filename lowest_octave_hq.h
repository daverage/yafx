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
#define opl_LOW_SEL_MIN 0.2f
#define opl_LOW_MAKEUP 2.8f                                /* v73: +9 dB at RANGE 1 */
#define opl_PX_LOWEST_HQ_GAIN 1.4f                         /* Synth2: LOWEST OCTAVE HQ's own octave-down gain, on top of opl_LOW_MAKEUP (not shared with POLY OCTAVE HQ) */
#define opl_LOW_RANGE_BOOST 0.7f                           /* Synth2: LOWEST OCTAVE HQ extra make-up at RANGE 1 (x1.7, +4.6 dB) */
#define opl_LOW_ATTACK  0.06f                              /* v73: 1.5 ms at 11.025 kHz */
#define opl_LOW_RELEASE 0.0018f                            /* v73: 50 ms */
typedef struct { float r, i; } opl_px_erb_complex;
typedef struct { float b0; opl_px_erb_complex b1, b2, a1, a2; } opl_px_erb_band;
typedef struct {
    opl_px_erb_complex z1[opl_ERB_O_BANDS], z2[opl_ERB_O_BANDS];
    float input[32], up[32];                           /* 44.1 kHz in; 22.05 kHz out (its odd slots stay zero) */
    float in2[32], up2[32];                            /* v49: 22.05 kHz in; 11.025 kHz out (the voices, mixed) */
    uint8_t half_phase[opl_ERB_O_BANDS];
    float low_env[opl_ERB_O_BANDS];                       /* v73: each band's level, for the lowest-note selection */
    float gate[opl_ERB_O_BANDS];
    unsigned pos, pos2, idle;
} op_low_state;

typedef struct {
    opl_px_erb_band bands[opl_ERB_O_BANDS];
    float hb[8], dry, down, up, range;
    int lead_recovery;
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

static inline float opl_erb_bank(op_lowest_octave_hq *e, op_low_state *state, float x)
{
    const float range = e->range;
    const opl_px_erb_band *bands = e->bands;
    float raised = 0, lowered = 0;
    float below = 0.0f, strongest = 0.0f, neighbour = 0.0f;              /* v73: the level of the bands under this one (bar the next) */
    for (int i = 0; i < e->count; ++i) {
        const opl_px_erb_band *b = &bands[i];
        const opl_px_erb_complex z = opl_filter(state, b, i, x);
        const float real = z.r, imag = z.i;

        /* Phase doubling is Re(z² / |z|). For phase halving, track the
         * square root's sign across each crossing of the negative real axis. */
        const float rr = real * real, ii = imag * imag, power = rr + ii + 1e-24f;
        const float inv = opl_erb_inverse_root(power);
        float g = 1.0f;
        {   /* Compare lower bands (see EP3929910B1), weighting the neighbour at 25%. */
            float *env = &state->low_env[i];
            const float lvl = power * inv;             /* |z| */
            *env += (lvl - *env) * (lvl > *env ? opl_LOW_ATTACK : opl_LOW_RELEASE);
            /* In the lead register, a low string ringing sympathetically and
             * filter skirts can add up to a false bass note. A single strong
             * lower band still wins. Keep the tight original gate on low strings. */
            const int lead = e->lead_recovery && i >= 6;
            const float sel = lead ? 0.28f : opl_LOW_SEL_MIN;
            const float den = *env + 1e-12f, se = sel * den;
            const float adjacent = 0.25f * neighbour;
            const float lower = lead ? (strongest > adjacent ? strongest : adjacent)
                                     : below + adjacent;
            if (lvl < 1e-8f) g = 0.0f;
            else if (lower < 0.5f * se) g = 1.0f;          /* Skip the division well outside the ramp. */
            else if (lower > 4.0f * se) g = 0.0f;
            else {
                const float r = lower / den;
                g = r < sel ? 1.0f : (r > 2.0f * sel ? 0.0f : 2.0f - r / sel);
            }
            if (neighbour > strongest) strongest = neighbour;
            below += neighbour; neighbour = *env;
        }
        /* Don't pre-open on silence. Close promptly when a lower string rings. */
        float *gate = &state->gate[i];
        *gate += (g - *gate) * (g > *gate ? e->open_k : e->close_k);
        if (e->up != 0.0f) raised += (rr - ii) * inv;
        const unsigned negative = imag < 0.0f;
        unsigned phase = state->half_phase[i];
        if (real < 0.0f && (phase & 1) != negative) phase ^= 2;
        state->half_phase[i] = (uint8_t)((phase & 2) | negative);
        /* Taper the octave-down band mix around the selected input pitch.
         * Keep phase history for every band while the dial moves. */
        float weight = range + 0.5f - (float)i;
        if (weight > 1.0f) weight = 1.0f;
        weight *= *gate;
        if (e->down != 0.0f && weight > 0.0f) {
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
    if (e->down != 0.0f) sub = opl_excite(sub, 32.0f, 0.36f, e->dc_k, &e->dc);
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

static inline void op_lowest_octave_hq_init(op_lowest_octave_hq *s, float sample_rate)
{
    memset(s, 0, sizeof *s);
    const float rate = sample_rate * 0.25f;
    s->count = opl_ERB_O_BANDS;
    s->open_k = 1.0f - expf(-1.0f / (rate * 0.007f));
    s->close_k = 1.0f - expf(-1.0f / (rate * 0.002f));
    s->dc_k = 1.0f - expf(-2.0f * opl_PI_F * 12.0f / rate);
    const float s0 = opl_ERB_L_S0, sc = opl_ERB_L_SC, width = opl_ERB_L_WIDTH;
    float center = opl_ERB_LOW;
    for (int i = 0; i < opl_ERB_O_BANDS; ++i, center += s0 + sc * center) {
        const float omega = opl_PI_F * width * (s0 + sc * center) / rate;
        const float a0 = 1.0f / (1.0f + 0.70710678f * sinf(omega));
        const float half_sine = sinf(0.5f * omega);
        const float b0 = a0 * half_sine * half_sine;
        const float a1 = -2.0f * cosf(omega) * a0, a2 = 2.0f * a0 - 1.0f;
        const float phase = 2.0f * opl_PI_F * center / rate;
        const float c = cosf(phase), sn = sinf(phase);
        const float c2 = c * c - sn * sn, s2 = 2.0f * c * sn;
        s->bands[i] = (opl_px_erb_band){ b0, {2.0f * b0 * c, 2.0f * b0 * sn},
                                 {b0 * c2, b0 * s2}, {a1 * c, a1 * sn}, {a2 * c2, a2 * s2} };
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
