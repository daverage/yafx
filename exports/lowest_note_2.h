/* OpenPocket Lowest Note 2 — standalone C99, link with -lm
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Hybrid lowest-note-only octave-down tracker:
 *   - 44.1 / 48 kHz fast dry envelope + onset path (feels instant under the fingers)
 *   - 8:1 decimated (5.5125 / 6.0 kHz) 16-band complex analysis bank (52–672 Hz)
 *   - Single-winner lowest-note selection with phase-coherence gating,
 *     single-note vs chord mode, asymmetric lock, and chord-decay protection
 *   - Continuous atan2(cross, dot) pitch refinement on credible candidates
 *   - Phase-continuous harmonic-rich oscillator at f0/2 (0 dB chord bleed,
 *     Chebyshev 2nd/3rd harmonics modulated by pick brightness so it isn't muffled)
 *
 * Usage:
 *   static op_lowest2 fx;
 *   op_lowest2_init(&fx, 44100.0f);              // once, or to reset
 *   op_lowest2_set(&fx, 100, 65, 75, 65, 50);    // dry, oct-1, range, lock, sens (0..100)
 *   op_lowest2_process(&fx, samples, count);     // normalized mono float, in place
 *   float hz   = op_lowest2_pitch(&fx);          // tracked input fundamental (Hz), 0 if idle
 *   float conf = op_lowest2_confidence(&fx);     // 0..1 tracker confidence
 *
 * All state lives per instance. Zero heap allocation, zero globals.
 */
#ifndef OPENPOCKET_LOWEST_NOTE_2_H
#define OPENPOCKET_LOWEST_NOTE_2_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define LN2_PI   3.14159265358979323846f
#define LN2_TAU  6.28318530717958647692f
#define LN2_BANDS 16
#define LN2_DECIM 8
#define LN2_F_MIN 52.0f
#define LN2_RATIO 1.186f   /* ~2.95 st spacing: 16 bands cover 52..672 Hz */

typedef struct { float r, i; } ln2_cpx;
typedef struct { float b0; ln2_cpx b1, b2, a1, a2; } ln2_band;
typedef struct { float b0, b1, b2, a1, a2, z1, z2; } ln2_bq;

enum {
    LN2_IDLE = 0,
    LN2_ACQUIRING = 1,
    LN2_LOCKED = 2,
    LN2_HOLD = 3,
    LN2_RELEASE = 4
};

typedef struct {
    /* Sample rates & timing */
    float sr;
    float fs_a;
    int dec_pos;
    int ctrl_period;
    int ctrl_ticks;

    /* Controls (0..100 mapped) */
    float dry;
    float wet;
    float range_hz;
    float lock_amt;      /* 0..1 */
    float sens_amt;      /* 0..1 */

    /* Input conditioning (full rate) */
    ln2_bq in_hpf;       /* 35 Hz 2-pole Butterworth */
    ln2_bq aa_lp1;       /* 4th-order Butterworth anti-alias before 8:1 decimation */
    ln2_bq aa_lp2;
    ln2_bq thump_lp;     /* ~180 Hz LPF for subtle instant pick thump */
    ln2_bq out_hpf;      /* 32 Hz 2-pole Butterworth output tightener */

    /* Fast full-rate envelopes & onset detector */
    float env_fast, env_slow, env_drive, env_bright;
    float k_fast_a, k_fast_r;
    float k_slow_a, k_slow_r;
    float k_drv_a, k_drv_r;
    float k_brt_a, k_brt_r;
    float onset_prev_fast;
    int onset_refractory;
    int onset_active;    /* countdown in ms-like control ticks */
    int onset_age;       /* ms since last pick onset (for skipping transient chaos) */
    float thump_env;
    float k_thump_r;

    /* Analysis filter bank (at fs_a = sr / 8) */
    ln2_band bands[LN2_BANDS];
    float fc[LN2_BANDS];
    float bw[LN2_BANDS];
    ln2_cpx z1[LN2_BANDS], z2[LN2_BANDS];
    ln2_cpx prev[LN2_BANDS];
    float cross_s[LN2_BANDS], dot_s[LN2_BANDS], pwr_s[LN2_BANDS];
    float band_env[LN2_BANDS];
    float k_ba, k_br, k_cd;

    /* Tracker state machine (control rate ~1 ms) */
    int state;
    int locked_band;     /* -1 if none */
    int pending_band;    /* -1 if none */
    float pending_hz;
    int pending_age;
    int hold_age;
    uint32_t chord_mask; /* bands active at lock for chord-decay protection */
    uint32_t suppress_mask; /* decaying chord bands blocked briefly after release */
    int suppress_age;    /* countdown in ms so suppression can NEVER deadlock */
    int active_peaks;

    float target_hz;
    float cur_hz;
    float old_hz;
    float conf;          /* 0..1 */
    float conf_smooth;
    float k_conf_a, k_conf_r;
    float k_pitch;       /* continuous bend/vibrato smoothing */

    /* Dual-oscillator crossfade on distinct jumps (>2.5 st) */
    float ph;            /* active oscillator phase [0, 1) */
    float ph_old;        /* outgoing oscillator phase [0, 1) */
    float xfade;         /* 0 = done, >0 fading from ph_old to ph */
    float xfade_step;
    float out_gain;      /* smooth note-level envelope */
    float k_out_a, k_out_r;
    float env_noise;     /* adaptive noise floor estimate */
    float k_nf_a, k_nf_r;

    /* DC blocker on harmonic-shaped output */
    float dc_x, dc_y, dc_r;
} op_lowest2;

/* ---- Helpers ---- */

static inline float ln2_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float ln2_f01(uint8_t v)
{
    return (float)(v > 100 ? 100 : v) * 0.01f;
}

static inline float ln2_bq_run(ln2_bq *q, float x)
{
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static inline ln2_bq ln2_bq_lpf(float sr, float freq, float Q)
{
    const float w0 = LN2_TAU * ln2_clampf(freq, 10.0f, sr * 0.45f) / sr;
    const float c = cosf(w0), s = sinf(w0);
    const float alpha = s / (2.0f * Q);
    const float a0 = 1.0f / (1.0f + alpha);
    ln2_bq q = {0};
    q.b0 = (0.5f * (1.0f - c)) * a0;
    q.b1 = (1.0f - c) * a0;
    q.b2 = q.b0;
    q.a1 = (-2.0f * c) * a0;
    q.a2 = (1.0f - alpha) * a0;
    return q;
}

static inline ln2_bq ln2_bq_hpf(float sr, float freq, float Q)
{
    const float w0 = LN2_TAU * ln2_clampf(freq, 10.0f, sr * 0.45f) / sr;
    const float c = cosf(w0), s = sinf(w0);
    const float alpha = s / (2.0f * Q);
    const float a0 = 1.0f / (1.0f + alpha);
    ln2_bq q = {0};
    q.b0 = (0.5f * (1.0f + c)) * a0;
    q.b1 = -(1.0f + c) * a0;
    q.b2 = q.b0;
    q.a1 = (-2.0f * c) * a0;
    q.a2 = (1.0f - alpha) * a0;
    return q;
}

/* Noga/Thuillier rotated 2nd-order complex bandpass (same topology as px_erb.h) */
static inline ln2_band ln2_make_band(float center, float bandwidth, float rate)
{
    const float omega = LN2_PI * bandwidth / rate;
    const float a0 = 1.0f / (1.0f + 0.70710678f * sinf(omega));
    const float half_sine = sinf(0.5f * omega);
    const float b0 = a0 * half_sine * half_sine;
    const float a1 = -2.0f * cosf(omega) * a0;
    const float a2 = 2.0f * a0 - 1.0f;
    const float phase = LN2_TAU * center / rate;
    const float c = cosf(phase), s = sinf(phase);
    const float c2 = c * c - s * s, s2 = 2.0f * c * s;
    ln2_band b;
    b.b0 = b0;
    b.b1.r = 2.0f * b0 * c; b.b1.i = 2.0f * b0 * s;
    b.b2.r = b0 * c2;       b.b2.i = b0 * s2;
    b.a1.r = a1 * c;        b.a1.i = a1 * s;
    b.a2.r = a2 * c2;       b.a2.i = a2 * s2;
    return b;
}

static inline float ln2_tc(float sr, float ms)
{
    return 1.0f - expf(-1000.0f / (sr * (ms > 0.05f ? ms : 0.05f)));
}

/* Harmonic-rich, non-muffled sub waveform from phase in [0, 1).
 * Fundamental (f0/2) + Chebyshev 2nd (f0, reinforces guitar body) + 3rd (1.5*f0, definition). */
static inline float ln2_osc_sample(float ph, float bright)
{
    const float ang = LN2_TAU * ph;
    const float s1 = sinf(ang);
    const float c1 = cosf(ang);
    const float s2 = 2.0f * s1 * c1;
    const float s3 = s1 * (3.0f - 4.0f * s1 * s1);
    const float h2 = 0.24f + 0.18f * bright;
    const float h3 = 0.08f + 0.16f * bright;
    const float norm = 1.0f / (1.0f + 0.45f * h2 + 0.35f * h3);
    return (s1 + h2 * s2 + h3 * s3) * norm;
}

/* Fast, libm-free atan2f approximation (max error ~0.001 rad, safe on PI32v2 without double promotion) */
static inline float ln2_atan2f(float y, float x)
{
    const float ay = y < 0.0f ? -y : y;
    const float ax = x < 0.0f ? -x : x;
    const float mn = ay < ax ? ay : ax;
    const float mx = ay > ax ? ay : ax;
    if (mx < 1e-20f) return 0.0f;
    const float a = mn / mx;
    const float s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = 1.57079632679f - r;
    if (x < 0.0f) r = LN2_PI - r;
    return (y < 0.0f) ? -r : r;
}

/* Estimate frequency & coherence of band i from smoothed cross/dot products */
static inline float ln2_band_freq(const op_lowest2 *e, int i, float *out_coh)
{
    const float c = e->cross_s[i];
    const float d = e->dot_s[i];
    const float mag = sqrtf(c * c + d * d);
    const float pwr = e->pwr_s[i] + 1e-18f;
    if (out_coh) *out_coh = ln2_clampf(mag / pwr, 0.0f, 1.0f);
    if (mag < 1e-15f) return 0.0f;
    const float dphi = ln2_atan2f(c, d);
    if (dphi <= 0.0f) return 0.0f;
    return dphi * (e->fs_a / LN2_TAU);
}

/* ---- Control-rate tracker (~1 ms) ---- */

static inline void ln2_begin_note(op_lowest2 *e, int band, float hz, uint32_t active_mask)
{
    if (e->state == LN2_LOCKED || e->state == LN2_HOLD) {
        /* Distinct jump (> ~2.5 semitones): crossfade old & new oscillators */
        const float ratio = (e->cur_hz > 20.0f) ? (hz / e->cur_hz) : 1.0f;
        if (ratio < 0.86f || ratio > 1.16f) {
            e->old_hz = e->cur_hz;
            e->ph_old = e->ph;
            e->xfade = 1.0f;
        }
    } else {
        e->xfade = 0.0f;
    }
    e->locked_band = band;
    e->cur_hz = hz;
    e->target_hz = hz;
    e->chord_mask = active_mask;
    e->hold_age = 0;
    e->state = LN2_LOCKED;
}

static inline void ln2_control(op_lowest2 *e)
{
    if (e->onset_active > 0) e->onset_active--;
    if (e->onset_age < 1000) e->onset_age++;
    if (e->suppress_age > 0) {
        if (--e->suppress_age == 0) e->suppress_mask = 0;
    }

    /* Noise floor scaled by SENS (0=strict, 100=sensitive).
     * Only track env_noise during genuine quiet moments so playing never raises the gate. */
    const float abs_min = 0.00025f + (1.0f - e->sens_amt) * 0.0018f;
    const float noise_gate = e->env_noise * (2.0f - 0.6f * e->sens_amt);
    const float floor_thr = abs_min > noise_gate ? abs_min : noise_gate;

    /* Find peak active band inside RANGE */
    float peak = 0.0f;
    for (int i = 0; i < LN2_BANDS; ++i) {
        if (e->fc[i] > e->range_hz * 1.15f) break;
        if (e->band_env[i] > peak) peak = e->band_env[i];
    }

    if (e->env_fast < 0.006f) {
        e->env_noise += (e->env_fast - e->env_noise) *
                        (e->env_fast < e->env_noise ? e->k_nf_a : e->k_nf_r);
    }

    if (peak < floor_thr) {
        /* Silence / below threshold: clear any chord-decay suppression */
        e->suppress_mask = 0;
        e->suppress_age = 0;
        if (e->state == LN2_LOCKED) {
            e->state = LN2_HOLD;
            e->hold_age = 0;
        } else if (e->state == LN2_HOLD) {
            if (++e->hold_age >= 24) {
                e->state = LN2_RELEASE;
                e->locked_band = -1;
                e->pending_band = -1;
                e->pending_age = 0;
            }
        } else if (e->state == LN2_ACQUIRING || e->state == LN2_RELEASE) {
            e->state = LN2_IDLE;
            e->locked_band = -1;
            e->pending_band = -1;
            e->pending_age = 0;
            e->conf = 0.0f;
        }
        return;
    }

    /* Identify credible local peaks (low to high) */
    const float new_rel = 0.095f + 0.025f * e->lock_amt;
    const float lock_rel = 0.055f - 0.020f * e->lock_amt;
    uint32_t active_mask = 0;
    int peaks = 0;
    int lowest_cand = -1;
    float lowest_hz = 0.0f;
    float lowest_coh = 0.0f;

    int locked_valid = 0;
    float locked_hz = 0.0f;
    float locked_coh = 0.0f;

    /* A fresh pick onset always clears decaying-chord suppression */
    if (e->onset_active > 0) { e->suppress_mask = 0; e->suppress_age = 0; }

    for (int i = 0; i < LN2_BANDS; ++i) {
        const float ev = e->band_env[i];
        if (ev < floor_thr) continue;

        const float prev_ev = (i > 0) ? e->band_env[i - 1] : 0.0f;
        const float next_ev = (i + 1 < LN2_BANDS) ? e->band_env[i + 1] : 0.0f;
        const int is_peak = (ev >= prev_ev * 0.98f) && (ev >= next_ev * 0.98f);
        const int is_locked = (i == e->locked_band);
        const int suppressed = (e->suppress_mask & (1u << i)) != 0;

        if (ev >= peak * 0.16f && is_peak) {
            active_mask |= (1u << i);
            peaks++;
        }

        if (is_locked && ev >= floor_thr * 0.5f && ev >= peak * lock_rel) {
            float coh = 0.0f;
            float hz = ln2_band_freq(e, i, &coh);
            if (hz >= 42.0f && hz <= e->range_hz &&
                hz >= e->fc[i] * 0.72f && hz <= e->fc[i] * 1.38f &&
                coh >= 0.25f) {
                locked_valid = 1;
                locked_hz = hz;
                locked_coh = coh;
            }
        }

        /* Bottom 2 bands (<72 Hz) ring slightly on chord strums: slightly higher bar, never deadlocking */
        const float cand_rel = (e->fc[i] < 72.0f) ? (new_rel > 0.22f ? new_rel : 0.22f) : new_rel;
        if (lowest_cand < 0 && !suppressed && is_peak && ev >= peak * cand_rel && e->fc[i] <= e->range_hz * 1.15f) {
            float coh = 0.0f;
            float hz = ln2_band_freq(e, i, &coh);
            /* Tolerate real beating guitar chords (coh drops when partials share a band) */
            const float min_coh = (e->fc[i] < 75.0f) ? 0.50f : 0.36f;
            if (hz >= 48.0f && hz <= e->range_hz &&
                hz >= e->fc[i] * 0.72f && hz <= e->fc[i] * 1.38f &&
                coh >= min_coh) {
                lowest_cand = i;
                lowest_hz = hz;
                lowest_coh = coh;
            }
        }
    }
    e->active_peaks = peaks;
    const int single_note = (peaks <= 1);

    /* Update confidence for locked note */
    if (locked_valid) {
        const float strength = ln2_clampf(e->band_env[e->locked_band] / (peak + 1e-9f), 0.0f, 1.0f);
        e->conf = ln2_clampf(0.55f * locked_coh + 0.45f * sqrtf(strength), 0.0f, 1.0f);
    }

    /* Decide state transitions */
    if (e->state == LN2_IDLE || e->state == LN2_RELEASE) {
        if (lowest_cand >= 0) {
            e->state = LN2_ACQUIRING;
            e->pending_band = lowest_cand;
            e->pending_hz = lowest_hz;
            e->pending_age = 1;
            e->conf = ln2_clampf(0.6f * lowest_coh, 0.0f, 1.0f);
        }
        return;
    }

    if (e->state == LN2_ACQUIRING) {
        if (lowest_cand < 0) {
            e->state = LN2_IDLE;
            e->pending_band = -1;
            e->pending_age = 0;
            e->conf = 0.0f;
            return;
        }
        /* Lower note arrived mid-acquisition (upstroke!): switch immediately */
        if (lowest_cand < e->pending_band) {
            e->pending_band = lowest_cand;
            e->pending_hz = lowest_hz;
            e->pending_age = 1;
        } else if (lowest_cand == e->pending_band) {
            /* Tolerate real beating chords (±10%) while still resetting wild transient swings */
            const float r = (e->pending_hz > 20.0f) ? (lowest_hz / e->pending_hz) : 1.0f;
            if (r < 0.90f || r > 1.10f) {
                e->pending_hz = lowest_hz;
                e->pending_age = 1;
            } else {
                e->pending_hz += 0.35f * (lowest_hz - e->pending_hz);
                e->pending_age++;
            }
        } else {
            e->pending_age++;
        }
        int need = single_note ? 6 : (int)(8.0f + 5.0f * e->lock_amt);
        /* Bottom 2 bands (<75 Hz) can ring on pick transients; wait a bit longer to confirm */
        if (e->fc[e->pending_band] < 75.0f && need < 14) need = 14;
        /* Brief transient wait on chord attacks without starving continuous strumming */
        const int transient_wait = (!single_note && e->onset_age < 8) ? 1 : 0;
        if (!transient_wait && e->pending_age >= need) {
            ln2_begin_note(e, e->pending_band, e->pending_hz, active_mask);
            e->conf = ln2_clampf(0.65f * lowest_coh + 0.35f, 0.0f, 1.0f);
            e->pending_band = -1;
            e->pending_age = 0;
        }
        return;
    }

    /* LOCKED or HOLD */
    if (e->state == LN2_HOLD && locked_valid) {
        e->state = LN2_LOCKED;
        e->hold_age = 0;
    }

    /* 1. Continuous tracking on the locked band (bends, vibrato, micro-slides) */
    if (locked_valid) {
        e->target_hz = locked_hz;
        /* Keep chord mask updated with any newly appearing upper strings while bass is held */
        e->chord_mask |= (active_mask & ~((1u << (e->locked_band + 1)) - 1u));
    }

    /* 2. Check for a compelling new lower candidate */
    if (lowest_cand >= 0 && lowest_cand < e->locked_band) {
        /* Guard against adjacent-band chatter during a slide/bend */
        const int adjacent = (e->locked_band - lowest_cand) == 1;
        const int really_lower = !adjacent ||
            (locked_valid ? (lowest_hz < locked_hz * 0.90f) : 1);
        if (really_lower) {
            if (e->pending_band != lowest_cand) {
                e->pending_band = lowest_cand;
                e->pending_hz = lowest_hz;
                e->pending_age = 1;
            } else {
                const float r = (e->pending_hz > 20.0f) ? (lowest_hz / e->pending_hz) : 1.0f;
                if (r < 0.90f || r > 1.10f) {
                    e->pending_hz = lowest_hz;
                    e->pending_age = 1;
                } else {
                    e->pending_hz += 0.35f * (lowest_hz - e->pending_hz);
                    e->pending_age++;
                }
            }
            /* Filter ringing on bands 0-1 (<75 Hz) is self-coherent: require longer persistence */
            int need_down = single_note ? 5 : (int)(6.0f + 4.0f * e->lock_amt);
            if (e->fc[lowest_cand] < 75.0f && need_down < 12) need_down = 12;
            const int transient_wait = (!single_note && e->onset_age < 8) ? 1 : 0;
            if (!transient_wait && e->pending_age >= need_down) {
                ln2_begin_note(e, lowest_cand, e->pending_hz, active_mask);
                e->pending_band = -1;
                e->pending_age = 0;
            }
            return;
        }
    }

    /* 3. Single-note upward switch: smooth adjacent bend/slide or legato.
     * Never switch up to a band that was already ringing in the chord without a fresh pick. */
    if (lowest_cand > e->locked_band) {
        const int was_in_chord = (e->chord_mask & (1u << lowest_cand)) != 0;
        const int fresh_pick = (e->onset_active > 0);
        const int allow_up =
            (!was_in_chord && single_note) ||
            fresh_pick ||
            (!was_in_chord && !locked_valid);

        if (allow_up) {
            if (e->pending_band != lowest_cand) {
                e->pending_band = lowest_cand;
                e->pending_hz = lowest_hz;
                e->pending_age = 1;
            } else {
                const float r = (e->pending_hz > 20.0f) ? (lowest_hz / e->pending_hz) : 1.0f;
                if (r < 0.90f || r > 1.10f) {
                    e->pending_hz = lowest_hz;
                    e->pending_age = 1;
                } else {
                    e->pending_hz += 0.35f * (lowest_hz - e->pending_hz);
                    e->pending_age++;
                }
            }
            int need_up;
            if (single_note && !fresh_pick) need_up = 6;
            else if (fresh_pick) need_up = (int)(7.0f + 6.0f * e->lock_amt);
            else need_up = (int)(22.0f + 24.0f * e->lock_amt);
            /* If the locked bass note has completely vanished and this is a fresh note, switch faster */
            if (!locked_valid && fresh_pick && need_up > 9) need_up = 9;
            const int transient_wait = (!single_note && e->onset_age < 8) ? 1 : 0;

            if (!transient_wait && e->pending_age >= need_up) {
                ln2_begin_note(e, lowest_cand, e->pending_hz, active_mask);
                e->pending_band = -1;
                e->pending_age = 0;
            }
            return;
        }
    }

    /* Reset pending if no switch is in progress */
    e->pending_band = -1;
    e->pending_age = 0;

    /* 4. Handle loss of the locked bass string (chord-decay protection!) */
    if (!locked_valid) {
        e->conf *= 0.90f;
        if (e->state == LN2_LOCKED) {
            e->state = LN2_HOLD;
            e->hold_age = 0;
        } else if (e->state == LN2_HOLD) {
            const int max_hold = (int)(20.0f + 25.0f * e->lock_amt);
            if (++e->hold_age >= max_hold) {
                /* Suppress upper strings that were already ringing in this chord
                 * until a fresh pick onset or silence arrives. */
                if (e->locked_band >= 0) {
                    e->suppress_mask = e->chord_mask & ~((1u << (e->locked_band + 1)) - 1u);
                    e->suppress_age = 120; /* max 120 ms protection — never deadlock */
                }
                e->state = LN2_RELEASE;
                e->locked_band = -1;
                e->conf = 0.0f;
            }
        }
    }
}

/* ---- Analysis sample step (at fs_a = sr / 8) ---- */

static inline void ln2_analysis_step(op_lowest2 *e, float x)
{
    for (int i = 0; i < LN2_BANDS; ++i) {
        const ln2_band *b = &e->bands[i];
        const float real = b->b0 * x + e->z1[i].r;
        const float imag = e->z1[i].i;
        e->z1[i].r = b->b1.r * x - (b->a1.r * real - b->a1.i * imag) + e->z2[i].r;
        e->z1[i].i = b->b1.i * x - (b->a1.r * imag + b->a1.i * real) + e->z2[i].i;
        e->z2[i].r = b->b2.r * x - (b->a2.r * real - b->a2.i * imag);
        e->z2[i].i = b->b2.i * x - (b->a2.r * imag + b->a2.i * real);

        const float pwr = real * real + imag * imag;
        const float mag = sqrtf(pwr + 1e-24f);
        e->band_env[i] += (mag - e->band_env[i]) * (mag > e->band_env[i] ? e->k_ba : e->k_br);

        const float pr = e->prev[i].r, pi = e->prev[i].i;
        const float c = pr * imag - pi * real;
        const float d = pr * real + pi * imag;
        e->cross_s[i] += e->k_cd * (c - e->cross_s[i]);
        e->dot_s[i]   += e->k_cd * (d - e->dot_s[i]);
        e->pwr_s[i]   += e->k_cd * (pwr - e->pwr_s[i]);
        e->prev[i].r = real;
        e->prev[i].i = imag;
    }

    if (++e->ctrl_ticks >= e->ctrl_period) {
        e->ctrl_ticks = 0;
        ln2_control(e);
    }
}

/* ---- Public API ---- */

static inline void op_lowest2_set(op_lowest2 *e, uint8_t dry, uint8_t oct_down,
                                  uint8_t range, uint8_t lock, uint8_t sens)
{
    e->dry = ln2_f01(dry);
    /* Calibrated so oct_down=60..70 sits solidly under dry=100 */
    e->wet = ln2_f01(oct_down) * 1.45f;
    e->lock_amt = ln2_f01(lock);
    e->sens_amt = ln2_f01(sens);

    const int r = range > 100 ? 100 : range;
    if (r == 0) {
        e->range_hz = 660.0f;
    } else {
        /* Matches OpenPocket RANGE note map: B1 (MIDI 35) .. E5 (MIDI 76) */
        const float midi = 35.0f + (float)(r - 1) * (41.0f / 99.0f);
        e->range_hz = 440.0f * powf(2.0f, (midi + 0.5f - 69.0f) / 12.0f);
    }
}

static inline void op_lowest2_init(op_lowest2 *e, float sample_rate)
{
    memset(e, 0, sizeof *e);
    e->sr = (sample_rate > 1000.0f) ? sample_rate : 44100.0f;
    e->fs_a = e->sr / (float)LN2_DECIM;
    e->ctrl_period = (int)(e->fs_a * 0.001f + 0.5f);
    if (e->ctrl_period < 1) e->ctrl_period = 1;

    e->in_hpf   = ln2_bq_hpf(e->sr, 35.0f, 0.7071f);
    e->aa_lp1   = ln2_bq_lpf(e->sr, 1500.0f, 0.5412f);
    e->aa_lp2   = ln2_bq_lpf(e->sr, 1500.0f, 1.3066f);
    e->thump_lp = ln2_bq_lpf(e->sr, 180.0f, 0.7071f);
    e->out_hpf  = ln2_bq_hpf(e->sr, 32.0f, 0.7071f);

    e->k_fast_a = ln2_tc(e->sr, 1.5f);
    e->k_fast_r = ln2_tc(e->sr, 12.0f);
    e->k_slow_a = ln2_tc(e->sr, 30.0f);
    e->k_slow_r = ln2_tc(e->sr, 60.0f);
    e->k_drv_a  = ln2_tc(e->sr, 1.5f);
    e->k_drv_r  = ln2_tc(e->sr, 28.0f);
    e->k_brt_a  = ln2_tc(e->sr, 1.2f);
    e->k_brt_r  = ln2_tc(e->sr, 35.0f);
    e->k_thump_r = ln2_tc(e->sr, 14.0f);

    e->k_ba = ln2_tc(e->fs_a, 2.5f);
    e->k_br = ln2_tc(e->fs_a, 18.0f);
    e->k_cd = ln2_tc(e->fs_a, 3.0f);

    e->k_conf_a = ln2_tc(e->sr, 6.0f);
    e->k_conf_r = ln2_tc(e->sr, 22.0f);
    e->k_pitch  = ln2_tc(e->sr, 3.5f);
    e->k_out_a  = ln2_tc(e->sr, 4.5f);
    e->k_out_r  = ln2_tc(e->sr, 28.0f);
    e->k_nf_a   = ln2_tc(e->fs_a, 50.0f);
    e->k_nf_r   = ln2_tc(e->fs_a, 600.0f);
    e->xfade_step = 1000.0f / (e->sr * 5.0f); /* 5 ms note-jump crossfade */
    e->dc_r = 1.0f - (LN2_TAU * 15.0f / e->sr);

    e->locked_band = -1;
    e->pending_band = -1;
    e->state = LN2_IDLE;
    e->env_noise = 0.0005f;

    float c = LN2_F_MIN;
    for (int i = 0; i < LN2_BANDS; ++i, c *= LN2_RATIO) {
        e->fc[i] = c;
        /* Keep low bands >= 14 Hz wide for fast low-E acquisition while rejecting adjacent fifths */
        const float bw = c * 0.18f;
        e->bw[i] = bw > 14.0f ? bw : 14.0f;
        e->bands[i] = ln2_make_band(e->fc[i], e->bw[i], e->fs_a);
    }

    op_lowest2_set(e, 100, 65, 75, 65, 50);
}

static inline float op_lowest2_tick(op_lowest2 *e, float input)
{
    const float x = ln2_bq_run(&e->in_hpf, input);
    const float ax = x < 0.0f ? -x : x;

    /* Fast full-rate envelopes */
    e->env_fast   += (ax - e->env_fast)   * (ax > e->env_fast   ? e->k_fast_a : e->k_fast_r);
    e->env_slow   += (ax - e->env_slow)   * (ax > e->env_slow   ? e->k_slow_a : e->k_slow_r);
    e->env_drive  += (ax - e->env_drive)  * (ax > e->env_drive  ? e->k_drv_a  : e->k_drv_r);
    e->env_bright += (ax - e->env_bright) * (ax > e->env_bright ? e->k_brt_a  : e->k_brt_r);

    /* Pick onset detector (with 25 ms refractory lockout) */
    if (e->onset_refractory > 0) e->onset_refractory--;
    const float onset_floor = 0.004f + (1.0f - e->sens_amt) * 0.008f;
    if (e->onset_refractory == 0 && e->env_fast > onset_floor &&
        e->env_fast > 1.75f * e->env_slow && e->env_fast > e->onset_prev_fast) {
        e->onset_active = 35; /* ~35 ms window */
        e->onset_age = 0;
        e->onset_refractory = (int)(e->sr * 0.025f);
        e->thump_env = 1.0f;
    }
    e->onset_prev_fast = e->env_fast;
    e->thump_env *= (1.0f - e->k_thump_r);

    /* Anti-alias filter & 8:1 decimation into analysis bank */
    const float aa = ln2_bq_run(&e->aa_lp2, ln2_bq_run(&e->aa_lp1, x));
    if (++e->dec_pos >= LN2_DECIM) {
        e->dec_pos = 0;
        ln2_analysis_step(e, aa);
    }

    /* Smooth continuous pitch (bends / vibrato) */
    if (e->cur_hz > 20.0f && e->target_hz > 20.0f) {
        const float ratio = e->target_hz / e->cur_hz;
        if (ratio > 0.86f && ratio < 1.16f)
            e->cur_hz += e->k_pitch * (e->target_hz - e->cur_hz);
    }

    /* Confidence & note gate: stay silent during ACQUIRING so old/transient pitch never blips */
    const float target_conf = (e->state == LN2_LOCKED) ? e->conf
                            : (e->state == LN2_HOLD)   ? e->conf * 0.75f
                            : 0.0f;
    e->conf_smooth += (target_conf - e->conf_smooth) *
                      (target_conf > e->conf_smooth ? e->k_conf_a : e->k_conf_r);

    /* Fast dry envelope scaled by confidence -> tight attack without false-pitch blips */
    const float target_gain = e->env_drive * e->conf_smooth;
    e->out_gain += (target_gain - e->out_gain) *
                   (target_gain > e->out_gain ? e->k_out_a : e->k_out_r);

    /* Harmonic-rich sub oscillator at f0 / 2 */
    float sub = 0.0f;
    const float bright = ln2_clampf(e->env_bright * 6.0f, 0.0f, 1.0f);
    if (e->out_gain > 1e-6f && e->cur_hz > 20.0f) {
        e->ph += 0.5f * e->cur_hz / e->sr;
        while (e->ph >= 1.0f) e->ph -= 1.0f;
        const float osc_new = ln2_osc_sample(e->ph, bright);

        if (e->xfade > 0.0f && e->old_hz > 20.0f) {
            e->ph_old += 0.5f * e->old_hz / e->sr;
            while (e->ph_old >= 1.0f) e->ph_old -= 1.0f;
            const float osc_old = ln2_osc_sample(e->ph_old, bright);
            sub = osc_old * e->xfade + osc_new * (1.0f - e->xfade);
            e->xfade -= e->xfade_step;
            if (e->xfade < 0.0f) e->xfade = 0.0f;
        } else {
            sub = osc_new;
        }
        sub *= e->out_gain * 2.2f;
    }

    /* No unpitched pick-thump burst — avoids attack blops on chords and high lead notes */
    float wet = sub;

    /* DC blocker + 32 Hz HPF + soft ceiling */
    const float dc_y = wet - e->dc_x + e->dc_r * e->dc_y;
    e->dc_x = wet;
    e->dc_y = dc_y;
    wet = ln2_bq_run(&e->out_hpf, dc_y);
    wet = wet / (1.0f + 0.12f * (wet < 0.0f ? -wet : wet)); /* gentle limiter */

    return input * e->dry + wet * e->wet;
}

static inline void op_lowest2_process(op_lowest2 *e, float *samples, int count)
{
    for (int i = 0; i < count; ++i)
        samples[i] = op_lowest2_tick(e, samples[i]);
}

static inline float op_lowest2_pitch(const op_lowest2 *e)
{
    return (e->state == LN2_LOCKED || e->state == LN2_HOLD) ? e->cur_hz : 0.0f;
}

static inline float op_lowest2_confidence(const op_lowest2 *e)
{
    return e->conf_smooth;
}

#endif /* OPENPOCKET_LOWEST_NOTE_2_H */
