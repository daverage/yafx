/* OpenPocket — guitar sound engine v3 (see px_dsp.h)
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Engine rules (learned on the pedal):
 *  - single precision everywhere (AC791N float FPU), never double;
 *  - coefficients are computed in px_engine_set (outside real time); processing is only + and x;
 *  - no modulo in hot loops; anti-denormal offset at the input;
 *  - ALWAYS verify with firmware/px_math.c (the pedal's libm), never the PC libm.
 *
 * Voicing sources (circuit analyses, datasheets, manuals): ElectroSmash (TS808, RAT, DS-1, Big Muff, Fuzz Face,
 * Klon, Distortion+, Bluesbreaker), Electric Druid, R.G. Keen / GEOFEX, Rob Robinette & Duncan's TSC (amp tone
 * stacks), Celestion / Jensen / EV / JBL speaker curves, Roland/Boss/Ampeg/Electro-Harmonix manuals.
 */
#include "px_dsp.h"
#include "px_triode_table.h"
#ifndef PXN_LEAN
#define PXN_LEAN 1                                     /* (without the hand routines only the bench used) */
#endif
#ifndef PXN_VEC
#define PXN_VEC 0                                      /* (nor the vector unit's ways of running it: never the fastest) */
#endif
#include "px_nam.c"                                    /* NAM A2-Lite (one translation unit: every build gets it) */
/* v40: on the pedal the audio path runs from RAM, as the stock firmware's does: firmware/build.sh compiles this file with
 * -ffunction-sections and tools/ramcode.py moves the per-block functions (px_engine_part, the delay and reverb loops,
 * the NAM network, the oversampling, the IR...) and the hand-written routines into the RAM code window, which sits
 * within call range of the flash (firmware/app.ld). Nothing to mark here: the code is the compiler's, unchanged. */
#define PX_HOT
#define PX_INL
#define PX_AINL __attribute__((always_inline))
#ifndef PX_RUNS
#define PX_RUNS 1                                      /* v40.4: 0 = every block sample by sample, as before ("blocks over a run of
                                                          samples", below): the Bluetooth test image, whose flash is full
                                                          (firmware/build.sh). The same output, more DSP time */
#endif
#include <math.h>
void px_sincosf(float x, float *s, float *c);           /* firmware/px_math.c: sinf and cosf of one angle, the same bits */
#include <stddef.h>
#include <string.h>
#ifdef __PI32V2__   /* on the pedal: a buffer out of the 96 KB RAM. v40.4: in the 24 KB below it (firmware/app.ld .bss_lo); it was in
                     * the free end of the RAM code window (.bss_hi), which the audio path's code now needs */
#define PX_LO(name) __attribute__((section(".bss.lo." #name)))
#define PX_POOL_TAIL(name) __attribute__((section(".pool.tail." #name)))   /* after the pool's own buffers (app.ld) */
#else
#define PX_LO(name)
#define PX_POOL_TAIL(name)
#endif

#define PI_F 3.14159265f
/* v49: the octave voices kept at v48's level (the mean over the bundled chords, lead and riff loops, through POLY
 * OCTAVE HQ: tools/sim/px_engine.wasm of v48 against v49) */
#define ERB_GAIN_UP   0.631f                           /* v62: the 26-band bank at the 29-band one's wet level (loops) */
#define ERB_GAIN_DOWN 1.451f
#ifndef PX_SUB2_LEVEL
#define PX_SUB2_LEVEL 1.79f                            /* v64: OCT -2 at OCT -1's wet level, same setting (loops) */
#endif
#ifndef ERB_GAIN_DOWN2
#define ERB_GAIN_DOWN2 1.0f                            /* v64: the -24 voice (calibrated in rc_pitch's level) */
#endif
#ifndef ERB_GAIN_UP2
#define ERB_GAIN_UP2  0.46f                            /* v49: the 2' at CHURCH ORGAN's level (its shifter's, -6.7 dB) */
#endif

/* ================================================================ tools ===== */
static inline float px_tanh(float x)                   /* rational, err < 1e-3 on [-3,3] */
{
    if (x < -3.0f) return -1.0f;
    if (x >  3.0f) return  1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static inline float px_abs(float x) { return x < 0.0f ? -x : x; }
#ifndef PH_VSCALE
#define PH_VSCALE 0.05f                                 /* PHASE 90: engine units to the FET's drain volts (v115) */
#endif
static inline float lfo_sin(float ph)                  /* parabolic sine, ph in [0,1) -> -1..1 */
{
    if (ph < 0.5f) return 16.0f * ph * (0.5f - ph);
    ph -= 0.5f;
    return -16.0f * ph * (0.5f - ph);
}
static inline float sin_hq(float ph)                   /* refined parabola (0.1 % error): audio-rate carrier */
{
    float y = lfo_sin(ph);
    return 0.225f * (y * px_abs(y) - y) + y;
}
static inline float lfo_tri(float ph) { return 4.0f * px_abs(ph - 0.5f) - 1.0f; }
static inline float f01(uint8_t v) { return (float)(v > 100 ? 100 : v) * 0.01f; }
static float ir_lo_hz(float x) { return 20.0f * powf(20.0f, x); }          /* USER IR's LOW CUT: 20 .. 400 Hz */
static float ir_hi_hz(float x) { return 20000.0f * powf(0.1f, x); }        /* its HIGH CUT: 20 .. 2 kHz */
static inline float db2lin(float db) { return powf(10.0f, db / 20.0f); }
static inline float wrap1(float ph) { if (ph >= 1.0f) ph -= 1.0f; else if (ph < 0.0f) ph += 1.0f; return ph; }
static float onepole_k(float sr, float sec) { return 1.0f - expf(-1.0f / (sec * sr)); }

#include "px_erb.h"                          /* v98: the ERB octave bank (POLY OCTAVE HQ, OCT FUZZ, ORGAN) */
/* Match the HQ bank's voices to the delay-line Poly Octave at the same settings. */
static float octave_down_level(float level, int hq) { return (level * 1.2f) * (hq ? 1.50f : 1.0f); }
static float octave_up_level(float level, int hq) { return level * (hq ? 3.02f : 1.0f); }

static void bq_reset(px_bq *b) { b->z1 = b->z2 = 0.0f; }
static inline float bq_run(px_bq *b, float x)
{
    float y = b->b0 * x + b->z1;
    b->z1 = b->b1 * x - b->a1 * y + b->z2;
    b->z2 = b->b2 * x - b->a2 * y;
    return y;
}
/* PX_UNROLL(n) before a loop: n passes for each jump back, the same operations in the same order. The pedal's compiler (LLVM 23) leaves
 * the hot ones as they are, a jump back costs 7 to 10 cycles, and these are too long for the hardware loop (tools/reploops.py) */
#if defined(__PI32V2__) && __clang_major__ >= 20
#define PX_PRAGMA(x) _Pragma(#x)
#define PX_UNROLL(n) PX_PRAGMA(clang loop unroll_count(n))
/* PX_BASE(p): a struct deep in px_engine is addressed from its own start. Without it this compiler counts every field from the engine's start, out of a
 * load's reach, and keeps the fields' addresses on the stack: two loads and a wait for each. No code of its own */
#define PX_BASE(p) __asm__("" : "+r"(p))
/* PX_NEAR(e, f): the same for the engine's own fields: from here on they are reached from the field f, as if e pointed there */
#define PX_NEAR(e, f) do { char *b_ = (char *)(e) + offsetof(px_engine, f); PX_BASE(b_); (e) = (px_engine *)(void *)(b_ - offsetof(px_engine, f)); } while (0)
#else
#define PX_UNROLL(n)
#define PX_BASE(p) ((void)0)
#define PX_NEAR(e, f) ((void)0)
#endif
/* the same over a buffer, in place: the coefficients and state in registers through the loop (same operations, same
 * result as bq_run sample by sample) */
static void bq_block(px_bq *q, float *b, int n)
{
    const float b0 = q->b0, b1 = q->b1, b2 = q->b2, a1 = q->a1, a2 = q->a2;
    float z1 = q->z1, z2 = q->z2;
    PX_UNROLL(4)
    for (int k = 0; k < n; k++) {
        const float x = b[k], y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        b[k] = y;
    }
    q->z1 = z1;
    q->z2 = z2;
}
/* two filters in series over a buffer, interleaved: the first on sample k while the second does sample k-1, so that
 * their two feedback loops overlap in the FPU instead of waiting for each other (same operations per filter, same
 * result as bq_block twice) */
static void bq_block2(px_bq *p, px_bq *q, float *b, int n)
{
    if (n <= 0) return;
    const float pb0 = p->b0, pb1 = p->b1, pb2 = p->b2, pa1 = p->a1, pa2 = p->a2;
    const float qb0 = q->b0, qb1 = q->b1, qb2 = q->b2, qa1 = q->a1, qa2 = q->a2;
    float pz1 = p->z1, pz2 = p->z2, qz1 = q->z1, qz2 = q->z2;
    float x = b[0], pend = pb0 * x + pz1;
    pz1 = pb1 * x - pa1 * pend + pz2;
    pz2 = pb2 * x - pa2 * pend;
    for (int k = 1; k < n; k++) {
        const float xp = b[k], yp = pb0 * xp + pz1;
        pz1 = pb1 * xp - pa1 * yp + pz2;
        pz2 = pb2 * xp - pa2 * yp;
        const float u = pend, yq = qb0 * u + qz1;
        qz1 = qb1 * u - qa1 * yq + qz2;
        qz2 = qb2 * u - qa2 * yq;
        b[k - 1] = yq;
        pend = yp;
    }
    {
        const float u = pend, yq = qb0 * u + qz1;
        qz1 = qb1 * u - qa1 * yq + qz2;
        qz2 = qb2 * u - qa2 * yq;
        b[n - 1] = yq;
    }
    p->z1 = pz1; p->z2 = pz2; q->z1 = qz1; q->z2 = qz2;
}
uint32_t (*px_clock)(void);
int (*px_hw_rfft128)(const float *x, float *xr, float *xi);      /* 0.11.0: the cab's FFT on the chip's FFT unit, or none */
int (*px_hw_irfft128)(const float *xr, const float *xi, float *x);
int (*px_hw_cab_load)(const float *hr, const float *hi, int k);  /* 0.11.0: the cab's whole block on the unit, or none */
int (*px_hw_cab128)(const float *in, float *out);                            /* v38: a clock for the per-block times (px_engine.pf), or none */
/* a chain of filters over a buffer, two at a time */
static void bq_chain(px_bq *f, int nf, float *b, int n)
{
    int c = 0;
    for (; c + 1 < nf; c += 2) bq_block2(&f[c], &f[c + 1], b, n);
    if (c < nf) bq_block(&f[c], b, n);
}
/* the same over filters picked from a list (RANKED-UPDATES 02: the flat bands of an EQ are left out) */
static void bq_chainp(px_bq *const *f, int nf, float *b, int n)
{
    int c = 0;
    for (; c + 1 < nf; c += 2) bq_block2(f[c], f[c + 1], b, n);
    if (c < nf) bq_block(f[c], b, n);
}
/* RANKED-UPDATES 02: an EQ band at 0 dB is the identity, and a series of filters does not depend on their order, so it is simply left
 * out. hold[i]: -1 the band is in use; 0 it is out (flat, and quiet: nothing in its memory); >0 flat now, kept running for that many
 * samples so that what it held (the glide to flat, the ring of a boost that was just taken off) decays with it: no step when it goes. */
#define PX_EQ_HOLD 16384
static int eq_skip = 1;                                   /* 0: run every band as before (tests compare the two) */
static void eq_hold_set(int32_t *hold, int n, unsigned flat)
{
    for (int i = 0; i < n; i++) {
        if (!eq_skip || !((flat >> i) & 1u)) hold[i] = -1;
        else if (hold[i] < 0) hold[i] = PX_EQ_HOLD;
    }
}
/* the bands in use for a chunk of n samples (n: its length); after it the countdowns move and a band that has run out is put to rest */
static int eq_active(px_bq *f, int32_t *hold, int nb, px_bq **act)
{
    int na = 0;
    for (int i = 0; i < nb; i++) if (hold[i]) act[na++] = &f[i];
    return na;
}
static void eq_hold_tick(px_bq *f, int32_t *hold, int nb, int n)
{
    for (int i = 0; i < nb; i++)
        if (hold[i] > 0 && (hold[i] -= n) <= 0) { hold[i] = 0; f[i].z1 = f[i].z2 = 0.0f; }
}
static void bq_set(px_bq *b, float b0, float b1, float b2, float a0, float a1, float a2)
{
    float z1 = b->z1, z2 = b->z2;                      /* keep state: no click on change */
    b->b0 = b0 / a0; b->b1 = b1 / a0; b->b2 = b2 / a0; b->a1 = a1 / a0; b->a2 = a2 / a0;
    b->z1 = z1; b->z2 = z2;
}
/* Normalized biquad denominators have a convex stability region. Keep
 * the filter memories while moving their coefficients along this line. */
static inline void bq_glide(px_bq *b, const px_bq *target, float k)
{
    if (k == 1.0f) {
        bq_set(b, target->b0, target->b1, target->b2, 1.0f, target->a1, target->a2);
        return;
    }
    b->b0 += (target->b0 - b->b0) * k;
    b->b1 += (target->b1 - b->b1) * k;
    b->b2 += (target->b2 - b->b2) * k;
    b->a1 += (target->a1 - b->a1) * k;
    b->a2 += (target->a2 - b->a2) * k;
}
static float clampf_hz(float fs, float f) { if (f > fs * 0.45f) f = fs * 0.45f; if (f < 5.0f) f = 5.0f; return f; }
static void bq_lowpass(px_bq *b, float fs, float f, float q)
{
    f = clampf_hz(fs, f);
    float w = 2.0f * PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    bq_set(b, (1 - c) * 0.5f, 1 - c, (1 - c) * 0.5f, 1 + al, -2 * c, 1 - al);
}
static void bq_highpass(px_bq *b, float fs, float f, float q)
{
    f = clampf_hz(fs, f);
    float w = 2.0f * PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    bq_set(b, (1 + c) * 0.5f, -(1 + c), (1 + c) * 0.5f, 1 + al, -2 * c, 1 - al);
}
static void bq_bandpass(px_bq *b, float fs, float f, float q)
{
    f = clampf_hz(fs, f);
    float w = 2.0f * PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    bq_set(b, al, 0, -al, 1 + al, -2 * c, 1 - al);
}
/* a notch with its own width and depth: (s^2 + 2 zz s + 1) / (s^2 + 2 zp s + 1) at the notch frequency, by the bilinear transform with the frequency prewarped;
 * zp = width / (2 f) sets the -3 dB width in hertz (the skirts stay out of the notes next to the hum), zz = zp * 10^(-depth/20) the depth at the centre
 * (a peaking filter's skirts are as wide as its depth: a 27 dB cut of "4 Hz" took 3 dB off an A at 110 Hz against a 100 Hz notch) */
static void bq_notch(px_bq *b, float fs, float f, float width, float depth_db)
{
    const float w = PI_F * f / fs, K = sinf(w) / cosf(w), zp = 0.5f * width / f, zz = zp * db2lin(-depth_db), K2 = K * K;
    bq_set(b, 1.0f + 2.0f * zz * K + K2, 2.0f * K2 - 2.0f, 1.0f - 2.0f * zz * K + K2, 1.0f + 2.0f * zp * K + K2, 2.0f * K2 - 2.0f, 1.0f - 2.0f * zp * K + K2);
}
static void bq_peak(px_bq *b, float fs, float f, float q, float db)
{
    f = clampf_hz(fs, f);
    float A = powf(10.0f, db / 40.0f);
    float w = 2.0f * PI_F * f / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * q);
    bq_set(b, 1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
static void bq_lowshelf(px_bq *b, float fs, float f, float db)
{
    f = clampf_hz(fs, f);
    float A = powf(10.0f, db / 40.0f);
    float w = 2.0f * PI_F * f / fs, c = cosf(w), s = sinf(w);
    float al = s / 2.0f * 1.4142135f, ap = A + 1, am = A - 1, tsa = 2.0f * sqrtf(A) * al;
    bq_set(b, A * (ap - am * c + tsa), 2 * A * (am - ap * c), A * (ap - am * c - tsa),
           ap + am * c + tsa, -2 * (am + ap * c), ap + am * c - tsa);
}
static void bq_highshelf(px_bq *b, float fs, float f, float db)
{
    f = clampf_hz(fs, f);
    float A = powf(10.0f, db / 40.0f);
    float w = 2.0f * PI_F * f / fs, c = cosf(w), s = sinf(w);
    float al = s / 2.0f * 1.4142135f, ap = A + 1, am = A - 1, tsa = 2.0f * sqrtf(A) * al;
    bq_set(b, A * (ap + am * c + tsa), -2 * A * (am + ap * c), A * (ap + am * c - tsa),
           ap - am * c + tsa, 2 * (am - ap * c), ap - am * c - tsa);
}
static float tan_pi(float fs, float f) { float w = PI_F * clampf_hz(fs, f) / fs; return sinf(w) / cosf(w); }
static void bq_hp1(px_bq *b, float fs, float f)          /* first order (RC coupling, like the real circuits) */
{
    float K = tan_pi(fs, f);
    bq_set(b, 1.0f, -1.0f, 0.0f, 1.0f + K, K - 1.0f, 0.0f);
}

/* ============================================================ catalog ===== */
static const char *const BLK_LABEL[PX_NBLK] = {"GT", "DYN", "PIT", "SYN", "SFX", "EQ", "MOD", "DRV", "FLT", "BST", "AMP", "CAB", "DLY", "REV"};
static const char *const BLK_NAME[PX_NBLK] = {"NOISE GATE", "DYNAMICS", "PITCH", "SYNTH", "SPECIAL FX", "EQUALIZER",
                                              "MODULATION", "DRIVE / FUZZ", "FILTER", "BOOST / PREAMP", "AMP", "CABINET", "DELAY", "REVERB"};   /* (v99: DRV, FLT where DLY, REV were) */
/* default processing order (v29: each preset carries its own): the enum's, the signal order */
static const uint8_t ORDER_DEF[PX_NBLK] = {PX_B_GATE, PX_B_BST, PX_B_COMP, PX_B_PITCH, PX_B_SYN, PX_B_FILTER, PX_B_DRIVE, PX_B_SFX,
                                           PX_B_AMP, PX_B_CAB, PX_B_EQ, PX_B_MOD, PX_B_DELAY, PX_B_REVERB};   /* (v75: BST right after the gate; v99: the wahs, then the fuzz, after the clean-input pitch and synth blocks) */
void px_order_default(uint8_t *o) { for (int i = 0; i < PX_NBLK; i++) o[i] = ORDER_DEF[i]; }
int px_order_valid(const uint8_t *o)
{
    unsigned seen = 0;
    for (int i = 0; i < PX_NBLK; i++) { if (o[i] >= PX_NBLK || (seen >> o[i]) & 1u) return 0; seen |= 1u << o[i]; }
    return 1;
}
typedef struct { const char *name; uint8_t np; const char *const *pn; } tdef;

static const char *const PN_GATE[] = {"THRESH", "RELEASE"};
static const char *const PN_SUPPRESSOR[] = {"THRESH", "RELEASE", "HUSH"};
static const char *const PN_TG[] = {"THRESH", "RANGE", "RELEASE"};
static const tdef T_GATE[] = {{"NOISE GATE", 2, PN_GATE}, {"", 0, PN_GATE}, {"", 0, PN_GATE}, {"TIGHT GATE", 3, PN_TG}, {"NOISE SUPPRESSOR", 3, PN_SUPPRESSOR}};

static const char *const PN_CMP[] = {"SUSTAIN", "ATTACK", "LEVEL", "MIX"};
static const char *const PN_OPTO[] = {"COMPRESS", "LEVEL", "MIX"};
static const char *const PN_SWELL[] = {"RISE", "SENS", "LEVEL"};
static float valve_drive_db(float control) { return 24.0f * control * control; }  /* +6 dB at noon, +24 dB at full */
int px_valve_drive_db(int control) { return (int)(valve_drive_db((float)control * 0.01f) + 0.5f); }
static float valve_output_gain(uint8_t level)
{
    return 1.05074736f * db2lin(0.5f * ((int)level - (int)PX_VALVE_LEVEL_UNITY));  /* +0.43 dB calibration before Level */
}
static const tdef T_COMP[PX_CMP_COUNT] = {
    {"SQUASH", 3, PN_CMP}, {"STUDIO", 4, PN_CMP}, {"OPTO LA-2", 3, PN_OPTO}, {"SLOW SWELL", 3, PN_SWELL},
    {"", 0, 0}};   /* old VALVE type ID, migrated into the preset's input settings */
static int cmp_type(uint8_t t) { return t % PX_CMP_VALVE; }

static const char *const PN_OCT[] = {"DRY", "SUB -1", "SUB -2", "UP +1", "TONE"};
static const char *const PN_LOW_HQ[] = {"DRY", "OCT -1", "OCT +1", "RANGE", "SHAPE"};   /* 0.19.3: SHAPE 0 = off; up it takes the sub rumble out (high-pass 20 Hz .. 120 Hz, 4th order) and rounds the top (low-pass 2.5 kHz .. 300 Hz, 4th order) of the added octaves */
static const char *const PN_POLY_HQ[] = {"DRY", "OCT -1", "OCT +1", "RANGE", "OCT -2"};   /* v64: OCT -2 (PX_SUB2_TEST) */
static const char *const PN_WHAM[] = {"SHIFT", "MIX", "GLIDE"};
static const char *const PN_HARM[] = {"INTERVAL", "MIX"};
static const char *const PN_DET[] = {"CENTS", "MIX"};
static const char *const PN_PROP[] = {"SHIFT", "FINE", "MIX"};   /* WP10 PITCH SHIFT: SHIFT -12..+12 semitones, FINE -50..+50 cents, MIX (100 = fully wet) */
static const char *const PN_BASS[] = {"MODEL", "TONE", "ATTACK", "SUSTAIN", "LEVEL"};   /* BASS SIM */
static const char *const PN_POG[] = {"DRY", "OCT -1", "OCT +1", "OCT +2", "CHARACTER"};   /* v98 POG OCTAVE HQ */
static const char *const PN_SHARM[] = {"KEY", "SCALE", "INTERVAL", "MIX", "GLIDE"};   /* 0.17.1 SMART HARMONY */
static const tdef T_PITCH[PX_PIT_COUNT] = {
    {"OCTAVER", 5, PN_OCT},
    {"WHAMMY", 3, PN_WHAM}, {"", 0, 0},   /* 0.17.1: the 10-interval HARMONIZER, retired (the web app's conversion moves a saved one to HARMONIZER with 7ths, same interval) */
    {"DETUNE", 2, PN_DET}, {"POLY OCTAVE", 5, PN_POLY_HQ},   /* v105: type 4 now runs the POLY OCTAVE voicing (POG's +1/-1, RANGE taper, OCT -2); the v73..v104 POLY OCTAVE HQ is gone */
    {"LOWEST OCTAVE HQ", 5, PN_LOW_HQ},   /* 0.19.3: DRY, OCT -1, OCT +1, RANGE (the same note cut as POLY OCTAVE HQ), SHAPE */
    {"", 0, 0},                            /* POLY SHIFTER: retired in v106 (a saved one becomes PITCH SHIFT, same SHIFT, FINE, MIX: the web app's conversion) */
    {"", 0, 0},                          /* retired Drop Tune ID */
    {"POG OCTAVE HQ", 5, PN_POG},          /* v98: POLY OCTAVE HQ with a POG-inspired CHARACTER (0: POLY OCTAVE HQ itself) */
    {"", 0, 0},                            /* v104 POLY OCTAVE's own id: retired in v105 (the web app's conversion moves it to type 4, same controls) */
    {"", 0, 0},                            /* WP10 DOWN TUNE: retired in v106 (a saved one becomes PITCH SHIFT: the web app's conversion) */
    {"PITCH SHIFT", 3, PN_PROP},           /* v106: the whole signal -12..+12 st on the time-domain engine (WP10 PITCH SHIFT) */
    {"BASS SIM", 5, PN_BASS},              /* a guitar as an electric bass (engine/px_bsim.h) */
    {"SMART HARMONY", 5, PN_SHARM},        /* 0.17.1: the harmony in key (engine/px_sharm.h) */
    {"HARMONIZER", 2, PN_HARM},            /* 0.17.1: INTERVAL with 7ths (13 intervals) */
};

static const char *const PN_AWAH[] = {"SENS", "RESO", "RANGE", "DECAY"};
static const char *const PN_LWAH[] = {"RATE", "DEPTH", "RESO", "CENTER"};
static const char *const PN_RING[] = {"FREQ", "MIX", "WOBBLE"};
static const char *const PN_CRUSH[] = {"BITS", "SR DIV", "MIX"};
static const char *const PN_SLICE[] = {"RATE", "DEPTH", "PATTERN"};
static const char *const PN_LOFI[] = {"TONE", "DRIVE", "MIX"};
static const char *const PN_FW[] = {"PEDAL", "GLIDE", "PEAK", "LEVEL", "AUTO OFF"};   /* FOOT WAH */
static const char *const PN_TB[] = {"WORD", "SENS", "SPEED", "BUZZ", "LEVEL"};   /* TALK BOX */
static const char *const PN_RM[] = {"VOLUME", "PICKUP", "BODY", "GAIN"};
static const char *const PN_BMBOOST[] = {"VOLUME", "GAIN"};
static const char *const PN_EP[] = {"GAIN", "VOICE"};   /* EP BOOST: the 500k log volume pot; VOICE is the source bypass (EARLY .. LATE .. FAT): engine/px_pedals.h */
static const char *const PN_BBE[] = {"LO CONTOUR", "PROCESS"};   /* MAXIMIZER: the BBE process, fitted to the real unit: engine/px_pedals.h */
static const char *const PN_VW[] = {"POSITION", "PEAK", "LEVEL"};   /* BST VOX FIXED WAH: the parked pedal's position (heel .. toe, shown in Hz), the peak's Q and height (R7), the boost 0..+12 dB: engine/px_pedals.h */
static const char *const PN_FF[] = {"FUZZ", "VOLUME", "TONE", "BIAS", "TRANSISTOR"};   /* BST FUZZ FACE: the 1k fuzz pot, the 500k volume, TONE (0.19: was PICKUP; the source is now a fixed P90; TONE only takes treble off, 100 = the circuit as it was), the Q2 collector load (the bias trim), germanium or silicon */
static const char *const PN_AP[] = {"LOW CUT", "DEQUACK", "BODY", "NOTCH", "LEVEL"};   /* BST ACOUSTIC PREAMP (v76): the high-pass (Hz), the piezo de-quack (dip + shelf + attack dip), the body (below 50 cuts the box, above adds low and air), the feedback notch (0 = off, else Hz), -12..+12 dB */
static const char *const PN_SIGNATURE[] = {"BODY", "FOCUS", "RICHNESS", "PUNCH", "LEVEL"};
static const char *const PN_AD[] = {"DRIVE", "BLEND", "PIEZO", "TONE", "LEVEL"};   /* SFX ACOUSTIC DRIVE (v76): the clipper, the dry blend, the pre-clip shaping for a piezo (high-pass, low-pass, dip), the post low-pass, -12..+12 dB */
static const char *const PN_ENH[] = {"BETTER", "LOUDER"};
static const char *const PN_FBK[] = {"LEVEL", "BLOOM", "HARMONIC", "TOLERANCE", "RELEASE"};   /* 0.19.3 SFX FEEDBACK: the loop's level, the time it takes to build, which harmonic of the note (AUTO: natural, hopping), how wide the resonators are (tight .. forgiving of bends), how long it holds after the string is gone */
static const char *const PN_ASIM[] = {"BLEND", "MODEL", "BODY", "TOP", "LEVEL"};   /* v101 SFX ACOUSTIC SIM: PIEZO .. MIC, DREAD / ORCH / JUMBO, the body's share, attack and air, -12..+12 dB */   /* ENHANCE v4: amount (harmonics + compression), clean boost 0..+12 dB: engine/px_enhance.h */
static const tdef T_SFX[PX_SFX_COUNT] = {
    {"", 0, 0}, {"", 0, 0}, {"RING MOD", 3, PN_RING}, {"BITCRUSHER", 3, PN_CRUSH},   /* (v99: the wahs in FILTER) */
    {"SLICER", 3, PN_SLICE}, {"LO-FI RADIO", 3, PN_LOFI}, {"", 0, 0},              /* (v99: SQUARE SYNTH in SYNTH) */
    {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0},   /* (v99: ACOUSTIC DRIVE in DRIVE) */ {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0},   /* CROSS OSC: retired 2026-11-27 (the owner prefers SQUARE) */
    {"ACOUSTIC SIM", 5, PN_ASIM},   /* v101 */
    {"FEEDBACK", 5, PN_FBK}};        /* 0.19.3 */

/* SYNTH block (Synth2): POLY OCT FUZZ, and the tombstones of every retired v29..v73 type ("" name: the UI skips it, the
 * engine bypasses it, its stored settings are kept; px_dsp.h) */
static const char *const PN_OCT_FUZZ[] = {"DOWN", "UP", "FUZZ", "TONE", "LEVEL"};
static const char *const PN_BS_ARCADE[] = {"WAVE", "ARP", "CRUSH", "RELEASE", "LEVEL"};   /* v98 */
static const char *const PN_HAMMOND[] = {"REGISTER", "RELEASE", "DRIVE", "LESLIE", "LEVEL"};   /* v98; 0.19: PERC (each register carries its own percussion) became RELEASE */
static const char *const PN_BS_ENS[] = {"VOICE", "ATTACK", "RELEASE", "OCTAVE", "LEVEL"};
static const char *const PN_BS_CHOIR2[] = {"VOWEL", "ATTACK", "RELEASE", "OCTAVE", "LEVEL"};
static const char *const PN_MONO[] = {"VOICE", "TONE", "SUB", "GLIDE", "LEVEL"};   /* MONO SYNTH */
#define SYN_TOMB {"", 0, 0}
static const tdef T_SYN[PX_SYN_COUNT] = {
    SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB,
    SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB,
    SYN_TOMB,                                          /* POLY OCT FUZZ (v99: in DRIVE) */
    SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB,
    SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB,   /* ANALOG .. CHOIR (mono tracker): retired 2026-11-27 */
    SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB,   /* BANK ORGAN, STRINGS, CHOIR PAD, BRASS, PIPE ORGAN: retired in 0.14.0 (the web app's conversion makes them HAMMOND, ENSEMBLE, CHOIR) */
    SYN_TOMB, SYN_TOMB,                                /* 12-STRING, BELL PAD: retired 2026-11-28 */
    SYN_TOMB, SYN_TOMB, SYN_TOMB, SYN_TOMB,            /* SAW, PULSE, SUB BASS, ANALOG LEAD: retired 2026-11-28 */
    SYN_TOMB, SYN_TOMB, SYN_TOMB,                      /* SQ BRASS, SQ BASS, SQ FLUTE: MONO SYNTH now (the web app's conversion) */
    SYN_TOMB, SYN_TOMB,                                /* STRINGS OCTAVE, CHOIR OCTAVE: retired in 0.14.0 */
    {"ARCADE", 5, PN_BS_ARCADE}, SYN_TOMB,             /* (the first HAMMOND: retired in 0.14.0) */
    SYN_TOMB,                                          /* SQUARE SYNTH: MONO SYNTH now */
    {"ENSEMBLE", 5, PN_BS_ENS}, {"CHOIR", 5, PN_BS_CHOIR2}, {"HAMMOND", 5, PN_HAMMOND},
    {"MONO SYNTH", 5, PN_MONO},
};
static const tdef T_BST[PX_BST_COUNT] = {
    {"", 0, 0}, {"EP BOOST", 2, PN_EP}, {"MAXIMIZER", 2, PN_BBE}, {"", 0, 0}, {"ENHANCE", 2, PN_ENH},
    {"", 0, 0}, {"ACOUSTIC PRE", 5, PN_AP}, {"SIGNATURE", 5, PN_SIGNATURE},
    {"RANGE MASTER", 4, PN_RM}, {"BMBOOST", 2, PN_BMBOOST}
};
static const char *const PN_RDT[] = {"DRIVE", "TONE", "LEVEL"}, *const PN_RDTR[] = {"DRIVE", "TREBLE", "LEVEL"}, *const PN_RHM[] = {"DIST", "LOW", "HIGH", "LEVEL"}, *const PN_ROD[] = {"DIST", "FILTER", "LEVEL", "DIODES"}, *const PN_MUFF[] = {"SUSTAIN", "TONE", "LEVEL", "MIDS", "MODEL"}, *const PN_CRUNCH[] = {"DRIVE", "TONE", "LEVEL", "AIR", "POWER"}, *const PN_MONARCH[] = {"DRIVE", "TONE", "LEVEL", "PRESENCE", "MODE"};   /* (px_rig.h: RIG_DRV's roles, in order) */
static const char *const PN_AMP[] = {"GAIN", "BASS", "MID", "TREBLE", "PRESENCE"};
static const char *const PN_NAM[] = {"MODEL", "GAIN", "BASS", "MID", "TREBLE"};
static const char *const PN_CAB[] = {"BODY", "BRIGHT", "MIC"}, *const PN_IR[] = {"SLOT", "LOW CUT", "HIGH CUT", "LEVEL"};
static const tdef T_AMP[PX_AMP_COUNT] = {{"TWIN", 5, PN_AMP}, {"AC15 TB", 5, PN_AMP}, {"JCM900 A", 5, PN_AMP}, {"JCM2000", 5, PN_AMP}, {"MARK IV", 5, PN_AMP},
    {"SHIRLEY", 5, PN_AMP}, {"PRO MOD", 5, PN_AMP}, {"5150", 5, PN_AMP}, {"NAM", 5, PN_NAM}, {"FROZEN", 4, PN_AMP}, {"JCM900 B", 5, PN_AMP}};   /* (FROZEN: GAIN .. TREBLE) */
static const tdef T_CAB[PX_CAB_COUNT] = {{"1x12 US OPEN", 3, PN_CAB}, {"2x12 BLUE", 3, PN_CAB}, {"4x12 GREEN", 3, PN_CAB}, {"4x12 T75", 3, PN_CAB},
    {"4x12 V30", 3, PN_CAB}, {"1x12 CREAM", 3, PN_CAB}, {"DI (NO CAB)", 0, PN_CAB}, {"USER IR", 4, PN_IR}};
static const char *const PN_DT[] = {"TIME", "FDBK", "MIX", "TONE"};
static const char *const PN_DMM[] = {"TIME", "FDBK", "MIX", "RATE", "DEPTH"};
static const char *const PN_DTP[] = {"TIME", "FDBK", "MIX", "TONE", "WOW"};
static const char *const PN_DSP[] = {"TIME", "FDBK", "MIX", "HEADS", "WOW"};
static const char *const PN_DRV2[] = {"TIME", "FDBK", "MIX"};
static const char *const PN_DLF[] = {"TIME", "FDBK", "MIX", "GRIT"};
static const tdef T_DLY[PX_DLY_COUNT] = {
    {"DIGITAL", 4, PN_DT}, {"ANALOG BBD", 4, PN_DT}, {"MEMORY MAN", 5, PN_DMM}, {"TAPE EP-3", 5, PN_DTP},
    {"SPACE ECHO", 5, PN_DSP}, {"REVERSE", 3, PN_DRV2}, {"LO-FI", 4, PN_DLF}, {"DUAL TAP", 4, PN_DT}};

static const char *const PN_RV[] = {"DECAY", "TONE", "MIX"};
static const char *const PN_RSP[] = {"DECAY", "TONE", "MIX", "DRIP"};
static const char *const PN_RSH[] = {"DECAY", "TONE", "MIX", "SHIMMER"};
static const char *const PN_RGT[] = {"HOLD", "TONE", "MIX"};
static const tdef T_REV[PX_REV_COUNT] = {
    {"ROOM", 3, PN_RV}, {"HALL", 3, PN_RV}, {"CATHEDRAL", 3, PN_RV}, {"PLATE", 3, PN_RV}, {"SPRING", 4, PN_RSP},
    {"SHIMMER", 4, PN_RSH}, {"GATED", 3, PN_RGT}, {"AMBIENT", 3, PN_RV}};

static const tdef T_DRV[PX_DRV_COUNT] = {{"FUZZ FACE", 5, PN_FF}, {"POLY OCT FUZZ", 5, PN_OCT_FUZZ}, {"ACOUSTIC DRIVE", 5, PN_AD}, {"", 0, 0}, {"", 0, 0},
    {"TS9", 3, PN_RDT}, {"KLON", 3, PN_RDTR}, {"M77 OD", 3, PN_RDT}, {"SWEDE HM-2", 4, PN_RHM}, {"RODENT", 4, PN_ROD}, {"MUFF", 5, PN_MUFF},
    {"BRIT CRUNCH", 5, PN_CRUNCH}, {"MONARCH", 5, PN_MONARCH}};   /* v99; CONTINUUM and CONTINUUM 2 retired */
static const tdef T_FLT[PX_FLT_COUNT] = {{"FIXED WAH", 3, PN_VW}, {"ENVELOPE WAH", 4, PN_AWAH}, {"AUTO WAH", 4, PN_LWAH}, {"TALK BOX", 5, PN_TB}, {"FOOT WAH", 5, PN_FW}};   /* v99 */
/* a tombstone is a type id with no name: kept so saved presets keep their numbers, bypassed by the engine, skipped by the UI and MIDI */
int px_type_retired(int b, int t) { return t < 0 || t >= px_ntypes(b) || px_type_name(b, t)[0] == 0; }   /* (an id beyond the catalogue too) */
int px_nlive(int b) { int n = 0; for (int t = 0; t < px_ntypes(b); t++) n += !px_type_retired(b, t) && !px_type_made(b, t); return n; }
int px_live_type(int b, int i)
{
    for (int t = 0, n = 0; t < px_ntypes(b); t++) if (!px_type_retired(b, t) && !px_type_made(b, t) && n++ == i) return t;
    return 0;
}
int px_live_index(int b, int type)
{
    for (int t = 0, n = 0; t < px_ntypes(b); t++) { if (t == type) return n; n += !px_type_retired(b, t) && !px_type_made(b, t); }
    return 0;
}

/* ============================================================== drives ===== */
enum { CL_SOFT, CL_ASYM, CL_HARD, CL_GE, CL_FUZZ_FACE };
enum { TM_LP, TM_HM2 };
typedef struct {
    float hp, shelf, lp, mid, mid_db, mid_q10;                       /* pre-clip (base rate) */
    float g0, g1;                                                    /* gain range, dB */
    uint8_t clip, tm; float t0, t1;                                  /* clipper, post tone (oversampled) */
    float p2, p2db;                                                  /* fixed post filter (0 dB = low-pass) */
    float blend, bias, gate;                                         /* /100 */
} drv_v;          /* (floats: fitted to a capture in v34, the fitting tool since removed) */
/* the Fuzz Face voicing (v34 fit): POLY OCT FUZZ's clipper */
static const drv_v FUZZ_FACE = {28.0f, 0.0f, 7200.0f, 0.0f, 0.0f, 7.0f, 12.0f, 44.0f, CL_FUZZ_FACE, TM_LP, 6100.0f, 6100.0f,
                                0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

static float drive_gain(const drv_v *drive, float setting)
{
    return db2lin(drive->g0 + (drive->g1 - drive->g0) * setting);
}

/* ================================================================== EQ ===== */
static const char *const PN_EQ5[] = {"100 HZ", "400 HZ", "1 KHZ", "2.5 KHZ", "6 KHZ"};
static const char *const PN_GEQ[] = {"80 HZ", "240 HZ", "750 HZ", "2.2 KHZ", "6.6 KHZ"};
static const char *const PN_PEQ[] = {"LOW", "MID FREQ", "MID GAIN", "MID Q", "HIGH"};
static const tdef T_EQ[PX_EQ_COUNT] = {{"5 BAND", 5, PN_EQ5}, {"GRAPHIC 5", 5, PN_GEQ}, {"PARAMETRIC", 5, PN_PEQ}};

/* ========================================================== modulation ===== */
static const char *const PN_RDM[] = {"RATE", "DEPTH", "MIX"};
static const char *const PN_DIM[] = {"MODE", "MIX"};
static const char *const PN_FLG[] = {"RATE", "DEPTH", "MANUAL", "FDBK", "MIX"};
static const char *const PN_P90[] = {"SPEED", "DEPTH"};
static const char *const PN_STN[] = {"RATE", "COLOR", "DEPTH"};
static const char *const PN_UVB[] = {"SPEED", "INTENS", "MIX"};
static const char *const PN_RD[] = {"RATE", "DEPTH"};
static const char *const PN_BTR[] = {"RATE", "DEPTH", "SHAPE"};
static const char *const PN_HTR[] = {"RATE", "DEPTH", "TONE"};
static const char *const PN_ROT[] = {"SPEED", "DEPTH", "BALANCE"};
static const tdef T_MOD[PX_MOD_COUNT] = {
    {"CE CHORUS", 3, PN_RDM}, {"DIMENSION", 2, PN_DIM}, {"FLANGER", 5, PN_FLG}, {"PHASE 90", 2, PN_P90},
    {"SMALL STONE", 3, PN_STN}, {"UNI-VIBE", 3, PN_UVB}, {"OPTO TREMOLO", 2, PN_RD}, {"BIAS TREMOLO", 3, PN_BTR},
    {"HARMONIC TREM", 3, PN_HTR}, {"ROTARY", 3, PN_ROT}, {"VIBRATO", 2, PN_RD}};

/* ------------------------------------------------------------ catalog API --- */
const char *px_block_label(int b) { return (b >= 0 && b < PX_NBLK) ? BLK_LABEL[b] : "?"; }
const char *px_block_name(int b)  { return (b >= 0 && b < PX_NBLK) ? BLK_NAME[b] : "?"; }
int px_ntypes(int b)
{
    static const uint8_t N[PX_NBLK] = {PX_GATE_COUNT, PX_CMP_COUNT, PX_PIT_COUNT, PX_SYN_COUNT, PX_SFX_COUNT,
                                       PX_EQ_COUNT, PX_MOD_COUNT, PX_DRV_COUNT, PX_FLT_COUNT, PX_BST_COUNT,
                                       PX_AMP_COUNT, PX_CAB_COUNT, PX_DLY_COUNT, PX_REV_COUNT};
    return (b >= 0 && b < PX_NBLK) ? N[b] : 1;
}
/* F1: the pedal converts nothing. The web app converts presets when it updates the firmware (docs/pxedit.js), and only stores from 0.18.0 up are supported. This is
 * the bounds check that is left: a block whose type is a tombstone or beyond the catalogue (a store the app never converted, written by a tool that skipped it) is
 * switched off and given the first live type, its settings as they were. Idempotent. */
void px_preset_sanitize(px_preset_t *p)
{
    for (int b = 0; b < PX_NBLK; b++)
        if (px_type_retired(b, p->type[b]) || (b == PX_B_COMP && p->type[b] == PX_CMP_VALVE)) { p->on[b] = 0; p->type[b] = (uint8_t)px_live_type(b, 0); }
}
static const tdef *tdef_of(int b, int t)
{
    switch (b) {
    case PX_B_GATE: return &T_GATE[t];
    case PX_B_COMP: return &T_COMP[t];
    case PX_B_PITCH: return &T_PITCH[t];
    case PX_B_SFX: return &T_SFX[t];
    case PX_B_EQ: return &T_EQ[t];
    case PX_B_MOD: return &T_MOD[t];
    case PX_B_DRIVE: return &T_DRV[t];
    case PX_B_FILTER: return &T_FLT[t];
    case PX_B_SYN: return &T_SYN[t];
    case PX_B_BST: return &T_BST[t];
    case PX_B_AMP: return &T_AMP[t];
    case PX_B_CAB: return &T_CAB[t];
    case PX_B_DELAY: return &T_DLY[t];
    case PX_B_REVERB: return &T_REV[t];
    }
    return 0;
}
const char *px_type_name(int b, int t)
{
    if (t < 0 || t >= px_ntypes(b)) t = 0;
    const tdef *d = tdef_of(b, t);
    return d ? d->name : "-";
}
int px_nparams(int b, int t)
{
    if (t < 0 || t >= px_ntypes(b)) t = 0;
    const tdef *d = tdef_of(b, t);
    return d ? d->np : 0;
}
const char *px_param_name(int b, int t, int k)
{
    if (t < 0 || t >= px_ntypes(b)) t = 0;
    if (k < 0 || k >= px_nparams(b, t)) return "";
    return tdef_of(b, t)->pn[k];
}

/* value text for knobs where a number 0..100 says little (intervals, ms, bits...) */
#define HARM_N 13                                      /* 0.17.1: the 7ths added (-m7, +m7, +M7); the 10 intervals before are on the retired id */
static const int8_t HARM_ST[HARM_N] = {-12, -10, -7, -5, -4, -3, 3, 4, 5, 7, 10, 11, 12};
static const char *const HARM_TXT[HARM_N] = {"-OCT", "-m7", "-5TH", "-4TH", "-3RD", "-m3", "+m3", "+3RD", "+4TH", "+5TH", "+m7", "+M7", "+OCT"};
static const char *const SH_SCALE_TXT_[5] = {"MAJOR", "MINOR", "DORIAN", "MIXO", "HARM MIN"};   /* SMART HARMONY (engine/px_sharm.h's order) */
static const char *const SH_IVL_TXT_[12] = {"-OCT", "-7TH", "-6TH", "-5TH", "-4TH", "-3RD", "+3RD", "+4TH", "+5TH", "+6TH", "+7TH", "+OCT"};
static int harm_idx(int v) { int i = v * HARM_N / 101; return i < 0 ? 0 : (i > HARM_N - 1 ? HARM_N - 1 : i); }
static const char *const HEAD_TXT[7] = {"1", "2", "3", "1+2", "2+3", "1+3", "ALL"};
/* DELAY TIME: 20..1000 ms in steps of 12.25 ms up to 80, then to 2 s in steps of 50 ms; REVERSE: 250..1000 ms */
static float dly_ms(int t, int v)
{
    if (t == PX_DLY_REVERSE) return 250.0f + (float)v * 7.5f;
    return v <= 80 ? 20.0f + (float)v * 12.25f : 1000.0f + (float)(v - 80) * 50.0f;
}
static void put_int(char *b, int v, int plus)
{
    char t[8]; int n = 0, neg = v < 0;
    if (neg) v = -v;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 6);
    int i = 0;
    if (neg) b[i++] = '-'; else if (plus && n && !(n == 1 && t[0] == '0')) b[i++] = '+';
    while (n) b[i++] = t[--n];
    b[i] = 0;
}
static void put_str(char *b, const char *s) { int i = 0; while (s[i] && i < 7) { b[i] = s[i]; i++; } b[i] = 0; }
static const char *const NOTE_TXT[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* RANGE of POLY OCTAVE HQ, as the Boss OC-3's RANGE (restored from v72; v73 had replaced it): the octave-down is tapered out above the chosen note, B1..E5.
 * Zero preserves the full range in presets created before the control existed. */
static int erb_range_note(int value) { return 35 + (value - 1) * 42 / 100; } /* B1–E5 */

/* v104 POLY OCTAVE RANGE: the note cutoff in Hz. 0 is no cut; 1 is B1 and 50 is C4 (MIDI 35 + (v-1) * 25/49, so 50 is 60 exactly) */
/* v104 POLY OCTAVE: the band position of a cutoff on the POG layout (the band taper's RANGE, as erb_range_band on POLY OCTAVE HQ's layout) */
static float erb_range_pos_p(float hz)
{
    if (hz >= 1e8f) return ERB_P_BANDS;
    float c = ERB_LOW, i = 0.0f;
    while (i < ERB_P_BANDS - 1.0f) { const float next = c + ERB_P_S0 + ERB_P_SC * c; if (hz < next) return i + (hz - c) / (next - c); c = next; i += 1.0f; }
    return i;
}
static float erb_range_cut_hz(int value)
{
    if (value <= 0) return 1e9f;
    if (value > 100) value = 100;
    const float midi = 35.0f + (float)(value - 1) * 25.0f / 49.0f;
    return 440.0f * powf(2.0f, (midi - 69.0f) / 12.0f);
}
static float erb_range_band(int value, float spacing, float growth)
{
    if (value == 0) return ERB_FULL;
    const float hz = 440.0f * powf(2.0f, ((float)erb_range_note(value) + 0.5f - 69.0f) / 12.0f);
    /* v49: the band position of hz in the bank (fractional, between its centres) */
    float c = ERB_LOW, i = 0.0f;
    while (i < ERB_FULL - 1.0f) {
        const float next = c + spacing + growth * c;
        if (hz < next) return i + (hz - c) / (next - c);
        c = next;
        i += 1.0f;
    }
    return i;
}
#include "px_footwah.h"                                 /* FILTER FOOT WAH */

static float syn_fuzz_level_db(float level)
{
    return (level - 0.5f) * (level < 0.5f ? 24.0f : 12.0f);
}
int px_param_text(int b, int t, int k, int v, char *buf)
{
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    float x = (float)v * 0.01f;
    switch (b) {
    case PX_B_GATE:
        break;
    case PX_B_PITCH:
        if ((t == PX_PIT_POLYOCT_HQ || t == PX_PIT_LOWEST_HQ) && k == 3) {
            if (v == 0) put_str(buf, "FULL");
            else {
                const int note = t == PX_PIT_POLYOCT_HQ ? 35 + ((v > 100 ? 100 : v) - 1) * 25 / 49 : erb_range_note(v);   /* (POLY OCTAVE's RANGE reaches C#6, LOWEST OCTAVE HQ's E5) */
                const char *name = NOTE_TXT[note % 12];
                put_str(buf, name);
                put_int(buf + (name[1] ? 2 : 1), note / 12 - 1, 0);
            }
            return 1;
        }
        if (t == PX_PIT_PROPITCH && k == 0) { put_int(buf, (int)(x * 24.0f + 0.5f) - 12, 1); return 1; }
        if (t == PX_PIT_PROPITCH && k == 1) { put_int(buf, (int)((x - 0.5f) * 100.0f + (x >= 0.5f ? 0.5f : -0.5f)), 1); return 1; }
        if (t == PX_PIT_BASS && k == 0) { const int v2 = (int)(x * 100.0f + 0.5f); put_str(buf, v2 < 34 ? "JAZZ" : v2 < 67 ? "VINTAGE" : "FLATS"); return 1; }   /* MODEL */
        if (t == PX_PIT_BASS && k == 4) { put_int(buf, (int)((x - 0.5f) * 24.0f + (x >= 0.5f ? 0.5f : -0.5f)), 1); return 1; }   /* LEVEL in dB */
        if (t == PX_PIT_HARMONY2 && k == 0) { put_str(buf, HARM_TXT[harm_idx(v)]); return 1; }
        if (t == PX_PIT_SMARTHARM && k == 0) { put_str(buf, NOTE_TXT[(v > 100 ? 100 : v) * 12 / 101]); return 1; }    /* KEY */
        if (t == PX_PIT_SMARTHARM && k == 1) { put_str(buf, SH_SCALE_TXT_[(v > 100 ? 100 : v) * 5 / 101]); return 1; }   /* SCALE */
        if (t == PX_PIT_SMARTHARM && k == 2) { put_str(buf, SH_IVL_TXT_[(v > 100 ? 100 : v) * 12 / 101]); return 1; }   /* INTERVAL */
        if (t == PX_PIT_WHAMMY && k == 0) {
            float st = (x - 0.5f) * 24.0f;                  /* WP10: SHIFT -12..+12 st (the time-domain voice is good to +-12: beyond +14 it wobbles, a second stage made late blocks) */
            put_int(buf, (int)(st + (st >= 0 ? 0.5f : -0.5f)), 1); return 1; }
        if (t == PX_PIT_DETUNE && k == 0) { put_int(buf, (int)(3.0f + x * 27.0f + 0.5f), 0); return 1; }
        break;
    case PX_B_SFX:
        if (t == PX_SFX_CRUSH && k == 0) { put_int(buf, 16 - (int)(x * 14.0f + 0.5f), 0); return 1; }
        if (t == PX_SFX_CRUSH && k == 1) { put_int(buf, 1 + (int)(x * 39.0f + 0.5f), 0); return 1; }
        if (t == PX_SFX_RING && k == 0) { put_int(buf, (int)(20.0f * powf(100.0f, x) + 0.5f), 0); return 1; }
        if (t == PX_SFX_SLICER && k == 2) { buf[0] = 'P'; put_int(buf + 1, 1 + (int)(x * 7.99f), 0); return 1; }
        if (t == PX_SFX_FEEDBACK && k == 2) { static const char *const modes[] = {"AUTO", "ROOT", "2ND", "3RD", "4TH"}; put_str(buf, modes[(v > 100 ? 100 : v + 12) / 25]); return 1; }   /* HARMONIC */
        if (t == PX_SFX_ACSIM && k == 0) { const int v2 = (int)(x * 100.0f + 0.5f); if (v2 == 0 || v2 == 100) { put_str(buf, v2 ? "MIC" : "PIEZO"); return 1; } }   /* BLEND: the ends named, a number between */
        if (t == PX_SFX_ACSIM && k == 1) { const int v2 = (int)(x * 100.0f + 0.5f); put_str(buf, v2 < 34 ? "DREAD" : v2 < 67 ? "ORCH" : "JUMBO"); return 1; }   /* MODEL */
        if (t == PX_SFX_ACSIM && k == 4) { put_int(buf, (int)((x - 0.5f) * 24.0f + (x >= 0.5f ? 0.5f : -0.5f)), 1); return 1; }   /* LEVEL in dB */
        break;
    case PX_B_BST:
        if (t == PX_BST_EPBOOST && k == 1) { const int v = (int)(x * 100.0f + 0.5f); put_str(buf, v < 34 ? "EARLY" : v < 67 ? "LATE" : "FAT"); return 1; }   /* VOICE */
        if (t == PX_BST_ACOUSTIC && k == 0) { put_int(buf, (int)(20.0f * powf(10.0f, x) + 0.5f), 0); return 1; }   /* LOW CUT in Hz */
        if (t == PX_BST_ACOUSTIC && k == 3) { if (x < 0.005f) put_str(buf, "OFF"); else put_int(buf, (int)(80.0f * powf(50.0f, x) + 0.5f), 0); return 1; }   /* NOTCH in Hz */
        if ((t == PX_BST_ACOUSTIC || t == PX_BST_SIGNATURE) && k == 4) { put_int(buf, (int)((x - 0.5f) * 24.0f + (x >= 0.5f ? 0.5f : -0.5f)), 1); return 1; }   /* LEVEL in dB */
        if (t == PX_BST_RANGEMASTER && k == 2) { const int v = (int)(x * 100.0f + 0.5f); put_str(buf, v < 34 ? "TREBLE" : v < 67 ? "MID" : "FULL"); return 1; }   /* BODY */
        if (t == PX_BST_RANGEMASTER && k == 1) { const int v = (int)(x * 100.0f + 0.5f); put_str(buf, v < 34 ? "SINGLE" : v < 67 ? "P90" : "HUMBKR"); return 1; }   /* PICKUP */
        if (t == PX_BST_ENHANCE && k == 1) { put_int(buf, (int)(x * 12.0f + 0.5f), 1); return 1; }   /* LOUDER in dB */
        break;
    case PX_B_DRIVE:
        if (t == PX_DRV_FUZZFACE && k == 4) { const int v2 = (int)(x * 100.0f + 0.5f); put_str(buf, v2 > 50 ? "SILICON" : "GERMAN"); return 1; }   /* TRANSISTOR */
        if (t == PX_DRV_RODENT && k == 3) { const int v2 = (int)(x * 100.0f + 0.5f); put_str(buf, v2 < 34 ? "SILICON" : v2 < 67 ? "LED" : "GERMAN"); return 1; }   /* DIODES */
        if (t == PX_DRV_MUFF && k == 4) { const int v2 = (int)(x * 100.0f + 0.5f); put_str(buf, v2 < 34 ? "TRIANGL" : v2 < 67 ? "RAMS HD" : "RUSSIAN"); return 1; }   /* MODEL */
        if (t == PX_DRV_CRUNCH && k == 4) { const int v2 = (int)(x * 100.0f + 0.5f); put_str(buf, v2 < 34 ? "25W" : v2 < 67 ? "50W" : "100W"); return 1; }   /* POWER: the diodes */
        if (t == PX_DRV_MONARCH && k == 4) { const int v2 = (int)(x * 100.0f + 0.5f); put_str(buf, v2 < 34 ? "BOOST" : v2 < 67 ? "DRIVE" : "DISTORT"); return 1; }   /* MODE */
        if (t == PX_DRV_ACOUSTIC && k == 4) { put_int(buf, (int)((x - 0.5f) * 24.0f + (x >= 0.5f ? 0.5f : -0.5f)), 1); return 1; }   /* LEVEL in dB */
        break;
    case PX_B_FILTER:
        if (t == PX_FLT_VOXWAH && k == 0) { put_int(buf, (int)(pxp_vw_hz(x) + 0.5f), 0); return 1; }   /* POSITION: the peak's frequency in Hz */
        if (t == PX_FLT_TALKBOX && k == 0) { static const char *const r[] = {"WOW", "YEAH", "YOU", "WHY", "TALK"}; put_str(buf, r[v * 5 / 101]); return 1; }   /* WORD */
        if (t == PX_FLT_TALKBOX && k == 4) { put_int(buf, (int)((x - 0.5f) * 24.0f + (x >= 0.5f ? 0.5f : -0.5f)), 1); return 1; }   /* LEVEL in dB */
        if (t == PX_FLT_FOOTWAH) {
            const float ms = 1000.0f * (k == 1 ? fw_glide_s(x) : fw_off_s(x));
            if (k == 0 && (x < FW_HEEL || x > 0.995f)) { put_str(buf, x < 0.5f ? "HEEL" : "TOE"); return 1; }   /* PEDAL */
            if (k == 3) { put_int(buf, (int)(x * 12.0f + 0.5f), 1); return 1; }                                 /* LEVEL in dB */
            if (k == 1 || k == 4) { if (x < 0.005f) put_str(buf, "OFF"); else { put_int(buf, (int)(ms + 0.5f), 0); int n = 0; while (buf[n]) n++; put_str(buf + n, " MS"); } return 1; }
        }
        if (t == PX_FLT_VOXWAH && k == 2) { put_int(buf, (int)(x * 12.0f + 0.5f), 1); return 1; }   /* LEVEL in dB */
        break;
    case PX_B_EQ:
        if (t == PX_EQ_PARAM && k == 1) { put_int(buf, (int)(150.0f * powf(33.0f, x) + 0.5f), 0); return 1; }
        if (t == PX_EQ_PARAM && k == 3) { int q = (int)((0.4f + x * 5.6f) * 10.0f + 0.5f);
            buf[0] = (char)('0' + q / 10); buf[1] = '.'; buf[2] = (char)('0' + q % 10); buf[3] = 0; return 1; }
        { float db = (x - 0.5f) * 24.0f; put_int(buf, (int)(db + (db >= 0 ? 0.5f : -0.5f)), 1); return 1; }
    case PX_B_MOD:
        if (t == PX_MOD_DIMENSION && k == 0) { put_int(buf, 1 + (int)(x * 3.99f), 0); return 1; }
        if (t == PX_MOD_ROTARY && k == 0) { put_str(buf, v < 50 ? "SLOW" : "FAST"); return 1; }
        break;
    case PX_B_SYN:
        if (t == PX_SYN_HAMMOND2 && k == 0) { static const char *const r[] = {"JIMMY", "BLUES", "ROCK", "GOSPEL"}; put_str(buf, r[v >= 75 ? 3 : v >= 50 ? 2 : v >= 25 ? 1 : 0]); return 1; }
        if (t == PX_SYN_MONO && k == 0) { static const char *const r[] = {"LEAD", "SQUARE", "PULSE", "BASS", "FLUTE"}; put_str(buf, r[v * 5 / 101]); return 1; }
        if (t == PX_SYN_ENSEMBLE && k == 0) { static const char *const r[] = {"STRINGS", "BRASS", "PIPE", "MIXTURE", "BAGPIPES"}; put_str(buf, r[v * 5 / 101]); return 1; }
        if (t == PX_SYN_CHOIR && k == 0) { static const char *const r[] = {"OO", "OO-OH", "OH", "OH-AH", "AH", "AH-EH", "EH", "EH-EE", "EE"}; put_str(buf, r[(v * 8 + 50) / 100]); return 1; }
        break;
    case PX_B_AMP:
        if (t == PX_AMP_NAM && k == 0) { char nm[12]; px_nam_name(px_nam_model(v), nm); put_str(buf, nm); return 1; }   /* the model's name (7 letters: SHIRL CL and SUPER 59 are cut) */
        if (k == (t == PX_AMP_NAM ? 1 : t == PX_AMP_FROZEN ? 0 : -1)) { const float db = (x - 0.5f) * 24.0f; put_int(buf, (int)(db + (db >= 0 ? 0.5f : -0.5f)), 1); return 1; }
        break;
    case PX_B_CAB:
        if (t != PX_CAB_IR) break;
        if (k == 0) { char nm[12]; px_ir_name(px_ir_slot(v), nm); put_str(buf, nm); return 1; }
        if (k == 1 || k == 2) { if (!v) put_str(buf, "OFF"); else put_int(buf, (int)((k == 1 ? ir_lo_hz(x) : ir_hi_hz(x)) + 0.5f), 0); return 1; }
        if (k == 3) { const float db = (x - 0.5f) * 24.0f; put_int(buf, (int)(db + (db >= 0 ? 0.5f : -0.5f)), 1); return 1; }
        break;
    case PX_B_DELAY:
        if (k == 0) { put_int(buf, (int)(dly_ms(t, v) + 0.5f), 0); return 1; }
        if (t == PX_DLY_SPACE && k == 3) { put_str(buf, HEAD_TXT[(int)(x * 6.99f)]); return 1; }
        break;
    }
    return 0;
}

#include "px_trim.h"                                   /* each type's level at noon (calibrated on PC) */

/* ============================================================= presets ===== */
static void blk(px_preset_t *p, int b, int on, int type, int a, int c, int d, int e, int f)
{
    p->on[b] = (uint8_t)on; p->type[b] = (uint8_t)type;
    p->p[b][0] = (uint8_t)a; p->p[b][1] = (uint8_t)c; p->p[b][2] = (uint8_t)d; p->p[b][3] = (uint8_t)e; p->p[b][4] = (uint8_t)f;
}
static void base_preset(px_preset_t *p)
{
    memset(p, 0, sizeof(*p));
    p->patch_volume = 50;
    p->valve_drive = PX_VALVE_DEFAULT;
    p->valve_level = PX_VALVE_LEVEL_UNITY;
    blk(p, PX_B_GATE,   1, 0, 40, 20, 0, 0, 0);
    blk(p, PX_B_COMP,   0, PX_CMP_SQUASH, 50, 30, 50, 100, 0);
    blk(p, PX_B_PITCH,  0, PX_PIT_OCTAVER, 70, 50, 0, 0, 40);
    blk(p, PX_B_SFX,    0, PX_SFX_RING, 50, 50, 50, 50, 50);
    blk(p, PX_B_EQ,     0, PX_EQ_5BAND, 50, 50, 50, 50, 50);
    blk(p, PX_B_MOD,    0, PX_MOD_CHORUS, 30, 40, 40, 30, 50);
    blk(p, PX_B_DRIVE,  0, PX_DRV_FUZZFACE, 65, 50, 50, 50, 0);
    blk(p, PX_B_FILTER, 0, PX_FLT_VOXWAH, 50, 50, 0, 50, 50);
    blk(p, PX_B_SYN,    0, PX_SYN_HAMMOND2, 30, 5, 35, 30, 50);
    blk(p, PX_B_BST,    0, PX_BST_RANGEMASTER, 50, 0, 0, 50, 0);
    blk(p, PX_B_AMP,    0, PX_AMP_TWIN, 50, 50, 50, 50, 50);
    blk(p, PX_B_CAB,    0, PX_CAB_112JN, 50, 50, 50, 0, 0);
    blk(p, PX_B_DELAY,  0, PX_DLY_DIGITAL, 28, 30, 25, 50, 30);
    blk(p, PX_B_REVERB, 0, PX_REV_HALL, 50, 50, 20, 40, 0);
    px_order_default(p->order);
}
static void setname(px_preset_t *p, const char *s)
{
    int i = 0;
    for (; s[i] && i < (int)sizeof(p->name) - 1; i++) p->name[i] = s[i];
    p->name[i] = 0;
}
enum { NPRESETS = 52, NFACTORY = 31 };   /* the rest up to 52 are user slots, blank; D5: 27..29 are the parallel-routing presets; 30, 31: NAM */
int px_preset_count(void) { return NPRESETS; }
void px_preset_base(px_preset_t *p) { base_preset(p); }
/* Factory presets (v75: a bank in groups; tools/research/preset_levels.c matches their loudness). v99: 26 factory presets (31 now), one or two per common use
 * of each effect, and 26 user slots (27..52), blank (INIT NN: the gate only) until the player saves there. Each is the blank base (the gate on, everything else off)
 * with up to six blocks switched on; lvl is its PRESET LEVEL (the gate block's 3rd setting, 50 = 0 dB, 0.3 dB a step; 0 here means 50) as calibrated, so that every sound
 * plays as loud as the guitar alone at noon (the mean over the five bundled loops):
 *   01..05 clean, boost, amp and dynamics   06..08 drive and fuzz   09..11 wah and talk box   12..17 modulation, bass, acoustic   18..20 pitch   21..24 synths   25..26 special effects
 * After 0.20.0: 04, 05, 10, 12, 16, 18 and 26 are new (were EP PUSH, SLOW SWELL, LFO WAH, CE CHORUS, SURF TREM, POLY OCTAVES, NOISY ROOM); the others keep their slots.
 * 0.28.0: 02, 07, 17, 23, 25 and 28 are new (were STUDIO CLEAN, SILICON FUZZ, ROTARY, STRING PAD, SLICER, PARALLEL FUZZ): more of the amps, drives and synths */
typedef struct { const char *name; uint8_t lvl; struct { int8_t b1; uint8_t type, p[5]; } b[6]; uint8_t rt_ga, rt_gb; uint16_t rt_bmask; } fact_spec;   /* rt_ga != 0: parallel routing, split after the gate, merge at the end, rt_bmask = the blocks on branch B */   /* b1: the block + 1 (0: none) */
#define FB(blk, type, a, b, c, d, e) {(blk) + 1, type, {a, b, c, d, e}}
static const fact_spec FACT[] = {
    /* 01..05 clean, boost, amp and dynamics */
    {"CLEAN COMP",    51, {FB(PX_B_COMP, PX_CMP_SQUASH, 35, 40, 50, 100, 0)}},
    {"AC15 CHIME",    45, {FB(PX_B_COMP, PX_CMP_STUDIO, 35, 40, 50, 60, 0), FB(PX_B_AMP, PX_AMP_AC15, 40, 45, 50, 58, 50), FB(PX_B_CAB, PX_CAB_212BLUE, 50, 50, 50, 0, 0), FB(PX_B_REVERB, PX_REV_ROOM, 45, 50, 25, 0, 0)}},
    {"TREBLE BOOST",  43, {FB(PX_B_BST, PX_BST_RANGEMASTER, 58, 25, 10, 50, 0)}},
    {"SURF TWIN",      59, {FB(PX_B_COMP, PX_CMP_STUDIO, 30, 40, 15, 60, 0), FB(PX_B_AMP, PX_AMP_TWIN, 30, 45, 45, 60, 50), FB(PX_B_CAB, PX_CAB_112JN, 50, 55, 50, 0, 0), FB(PX_B_MOD, PX_MOD_BIASTREM, 42, 45, 50, 0, 0), FB(PX_B_REVERB, PX_REV_SPRING, 50, 55, 30, 50, 0)}},
    {"SHIMMER SWELL", 31, {FB(PX_B_COMP, PX_CMP_SWELL, 45, 50, 50, 0, 0), FB(PX_B_DELAY, PX_DLY_TAPE, 35, 40, 30, 45, 20), FB(PX_B_REVERB, PX_REV_SHIMMER, 65, 50, 40, 45, 0)}},
    /* 06..08 drive and fuzz */
    {"FUZZ FACE",     48, {FB(PX_B_DRIVE, PX_DRV_FUZZFACE, 65, 50, 50, 50, 0)}},
    {"METAL RHYTHM",  51, {FB(PX_B_GATE, PX_GATE_SUPPRESSOR, 50, 20, 0, 0, 0), FB(PX_B_DRIVE, PX_DRV_TS9, 15, 55, 60, 50, 50), FB(PX_B_AMP, PX_AMP_5150, 50, 50, 45, 52, 55), FB(PX_B_CAB, PX_CAB_412V30, 50, 50, 50, 0, 0)}},
    {"POLY FUZZ",     27, {FB(PX_B_DRIVE, PX_DRV_OCTFUZZ, 60, 50, 60, 50, 100)}},
    /* 09..11 wah and talk box */
    {"ENV WAH",       53, {FB(PX_B_COMP, PX_CMP_SQUASH, 40, 40, 50, 100, 0), FB(PX_B_FILTER, PX_FLT_ENVWAH, 60, 55, 60, 45, 0)}},
    {"TALK BOX",      50, {FB(PX_B_COMP, PX_CMP_SQUASH, 45, 40, 50, 100, 0), FB(PX_B_FILTER, PX_FLT_TALKBOX, 10, 50, 50, 50, 50)}},
    {"FUZZ + WAH",    50, {FB(PX_B_FILTER, PX_FLT_ENVWAH, 60, 55, 60, 45, 0), FB(PX_B_DRIVE, PX_DRV_FUZZFACE, 65, 50, 50, 50, 0)}},
    /* 12..17 modulation, bass guitar */
    {"80S CLEAN",     51, {FB(PX_B_COMP, PX_CMP_SQUASH, 40, 40, 50, 100, 0), FB(PX_B_MOD, PX_MOD_DIMENSION, 60, 60, 0, 0, 0), FB(PX_B_DELAY, PX_DLY_DIGITAL, 30, 30, 20, 50, 0), FB(PX_B_REVERB, PX_REV_PLATE, 45, 55, 22, 0, 0)}},
    {"JET FLANGER",   51, {FB(PX_B_MOD, PX_MOD_FLANGER, 30, 60, 50, 45, 55)}},
    {"PHASE 90",      51, {FB(PX_B_MOD, PX_MOD_PHASE90, 40, 50, 0, 0, 0)}},
    {"UNI-VIBE",      49, {FB(PX_B_MOD, PX_MOD_UNIVIBE, 45, 65, 70, 0, 0)}},
    {"BASS GUITAR",   50, {FB(PX_B_PITCH, PX_PIT_BASS, 0, 100, 50, 50, 50), FB(PX_B_COMP, PX_CMP_STUDIO, 40, 40, 50, 60, 0)}},
    {"ACOUSTIC ROOM", 47, {FB(PX_B_SFX, PX_SFX_ACSIM, 100, 0, 50, 50, 50), FB(PX_B_COMP, PX_CMP_STUDIO, 30, 40, 50, 60, 0), FB(PX_B_REVERB, PX_REV_ROOM, 45, 55, 22, 0, 0)}},
    /* 18..20 pitch */
    {"SMART THIRDS",  57, {FB(PX_B_PITCH, PX_PIT_SMARTHARM, 0, 0, 55, 60, 0), FB(PX_B_DRIVE, PX_DRV_TS9, 45, 50, 50, 0, 0), FB(PX_B_DELAY, PX_DLY_ANALOG, 28, 30, 20, 50, 0)}},
    {"WHAMMY +12",    48, {FB(PX_B_PITCH, PX_PIT_WHAMMY, 100, 50, 35, 0, 0)}},   /* (v106: on the time-domain voice, SHIFT -12..+12) */
    {"-1 STEP",       50, {FB(PX_B_PITCH, PX_PIT_PROPITCH, 42, 50, 100, 0, 0)}},   /* v106: PITCH SHIFT -2 semitones, fully wet (was DETUNE); 0.9.0: named -1 STEP (was DROP D) */
    /* 21..24 synths */
    {"MONO LEAD",     51, {FB(PX_B_SYN, PX_SYN_MONO, 10, 55, 20, 15, 50)}},
    {"JAZZ ORGAN",    62, {FB(PX_B_SYN, PX_SYN_HAMMOND2, 30, 5, 0, 0, 50), FB(PX_B_MOD, PX_MOD_ROTARY, 40, 60, 50, 0, 0)}},
    {"CHOIR HALL",    44, {FB(PX_B_SYN, PX_SYN_CHOIR, 50, 25, 45, 50, 50), FB(PX_B_REVERB, PX_REV_HALL, 60, 50, 30, 40, 0)}},
    {"SYNTH BASS",    51, {FB(PX_B_SYN, PX_SYN_MONO, 70, 50, 40, 0, 50)}},
    /* 25..26 special effects */
    {"SLICER ECHO",   52, {FB(PX_B_SFX, PX_SFX_SLICER, 50, 75, 30, 0, 0), FB(PX_B_DELAY, PX_DLY_DUAL, 35, 35, 28, 50, 0), FB(PX_B_REVERB, PX_REV_AMBIENT, 45, 50, 20, 0, 0)}},
    {"FEEDBACK LEAD", 51, {FB(PX_B_GATE, PX_GATE_SUPPRESSOR, 50, 20, 0, 0, 0), FB(PX_B_SFX, PX_SFX_FEEDBACK, 70, 45, 0, 40, 40), FB(PX_B_AMP, PX_AMP_SHIRLEY, 60, 50, 55, 50, 50), FB(PX_B_CAB, PX_CAB_412GB, 50, 50, 50, 0, 0), FB(PX_B_DELAY, PX_DLY_DIGITAL, 30, 30, 15, 45, 0)}},
    /* 27..29 parallel routing (D5): A = the guitar, B = a second sound under or beside it */
    {"PAD + CLEAN",   45, {FB(PX_B_COMP, PX_CMP_STUDIO, 40, 35, 50, 55, 0), FB(PX_B_SYN, PX_SYN_ENSEMBLE, 10, 30, 50, 50, 48)}, 80, 55, 1u << PX_B_SYN},
    {"CLEAN + MUFF",  38, {FB(PX_B_COMP, PX_CMP_SQUASH, 35, 40, 50, 100, 0), FB(PX_B_DRIVE, PX_DRV_MUFF, 50, 50, 50, 50, 50)}, 80, 55, 1u << PX_B_DRIVE},
    {"GUITAR + OCT",  37, {FB(PX_B_COMP, PX_CMP_SQUASH, 35, 40, 50, 100, 0), FB(PX_B_PITCH, PX_PIT_POLYOCT_HQ, 55, 60, 45, 100, 40)}, 80, 60, 1u << PX_B_PITCH},
    /* 30..31 a NAM amp with its cabinet (MODEL 2 = TWIN, 33 = MARK IV) */
    {"NAM CLEAN",         47, {FB(PX_B_AMP, PX_AMP_NAM, 2, 50, 50, 50, 50), FB(PX_B_CAB, PX_CAB_112JN, 50, 50, 50, 0, 0), FB(PX_B_REVERB, PX_REV_HALL, 50, 50, 20, 40, 0)}},
    {"NAM LEAD",      56, {FB(PX_B_AMP, PX_AMP_NAM, 33, 50, 50, 50, 50), FB(PX_B_CAB, PX_CAB_412V30, 50, 50, 50, 0, 0), FB(PX_B_DELAY, PX_DLY_DIGITAL, 21, 30, 20, 50, 30)}},
};
typedef char fact_count_check[sizeof FACT / sizeof FACT[0] == NFACTORY ? 1 : -1];   /* the table holds exactly the factory slots */
void px_preset_factory(px_preset_t *p, int idx)
{
    base_preset(p);
    if (idx < 0 || idx >= NPRESETS) idx = 0;
    if (idx < NFACTORY) {
        setname(p, FACT[idx].name);
        for (int j = 0; j < 6; j++) {
            if (!FACT[idx].b[j].b1) continue;
            const int b = FACT[idx].b[j].b1 - 1;
            if (b != PX_B_GATE) p->on[b] = 1;
            p->type[b] = FACT[idx].b[j].type; memcpy(p->p[b], FACT[idx].b[j].p, 5);
        }
        p->patch_volume = FACT[idx].lvl ? FACT[idx].lvl : 50;
        if (FACT[idx].rt_ga) {
            p->rt_split = 1; p->rt_merge = PX_NBLK; p->rt_ga = FACT[idx].rt_ga; p->rt_gb = FACT[idx].rt_gb;
            p->rt_b0 = (uint8_t)(FACT[idx].rt_bmask & 127u); p->rt_b1 = (uint8_t)((FACT[idx].rt_bmask >> 7) & 127u);
        }
        return;
    }
    char n[14] = "INIT ";
    n[5] = (char)('0' + (idx + 1) / 10); n[6] = (char)('0' + (idx + 1) % 10); n[7] = 0;
    setname(p, n);
}

/* ============================================================ recalc ======= */
static const uint16_t SLICE_PAT[8] = {0xAAAA, 0xCCCC, 0xF0F0, 0xB6B6, 0x9249, 0xEEEE, 0xDB6D, 0x8888};

static void triode_reset(px_engine *e)
{
    memset(&e->triode.up, 0, sizeof e->triode.up);
    memset(&e->triode.down, 0, sizeof e->triode.down);
    e->triode.cathode_v = PXT_BIAS;
    e->triode.output_dc = 0.0f;
    e->triode.cathode_step = onepole_k(2.0f * e->sr, 0.0022f * PXT_CATHODE_KOHM);
    e->triode.dc_step = onepole_k(2.0f * e->sr, 0.022f);
}

#include "px_tg.h"                                /* GATE TIGHT GATE: closes at once when the string is stopped */
static void rc_dyn(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    float sr = e->sr;
    const uint8_t *q = p->p[PX_B_GATE];
    e->gate_thr = db2lin(-80.0f + f01(q[0]) * 60.0f);
    e->gate_close = e->gate_thr * 0.70794578f;  /* 3 dB of hysteresis and a hold: with 1 dB and none a dying low note opened and closed the gate over and over, a crackle */
    e->gate_hold = (unsigned)(0.050f * sr);
    e->gate_open_step = 1.0f / (0.0005f * sr);
    e->gate_rel = expf(-1.0f / (0.001f * (5.0f + f01(q[1]) * 495.0f) * sr));

    const int active = p->type[PX_B_GATE] == PX_GATE_SUPPRESSOR;
    e->suppressor.active = active;
    e->suppressor.disabled = q[0] == 0;
    e->suppressor.hush = f01(q[2]);
    e->suppressor.peak_rel = expf(-1.0f / (0.018f * sr));
    e->suppressor.sustain_rel = expf(-1.0f / (0.080f * sr));
    e->suppressor.learn = onepole_k(sr, 8.0f);
    e->suppressor.fall = onepole_k(sr, 0.15f);
    e->suppressor.attack = onepole_k(sr, 0.00015f);
    e->suppressor.release = onepole_k(sr, 0.030f + 0.970f * f01(q[1]));
    e->suppressor.sensitivity = db2lin(-80.0f + 52.0f * f01(q[0]));
    if (e->suppressor.floor > e->suppressor.sensitivity * 0.5f) e->suppressor.floor = e->suppressor.sensitivity * 0.5f;
    e->suppressor.split_k = onepole_k(sr, 0.000053f); /* fixed 3 kHz complementary split */
    e->suppressor.hold = (unsigned)(0.035f * sr);
    /* Keep delayed pitch output alive without adding audio latency. */
    for (int i = 0; i < PX_NBLK; ++i) {
        if (p->order[i] == PX_B_GATE) break;
        if (p->order[i] == PX_B_PITCH && p->on[PX_B_PITCH]) e->suppressor.hold += (unsigned)(0.100f * sr);
    }
    e->tg.active = p->type[PX_B_GATE] == PX_GATE_TIGHT;
    if (e->tg.active) tg_setup(e, q, e->suppressor.hold - (unsigned)(0.035f * sr));   /* (what the loop above added for a pitch block before the gate) */

    q = p->p[PX_B_COMP];
    const int t = cmp_type(p->type[PX_B_COMP]);
    e->cmp_rel = expf(-1.0f / (0.15f * sr));
    e->cmp_mix = 1.0f;
    switch (t) {
    case PX_CMP_SQUASH:
        e->cmp_k = f01(q[0]) * 10.0f;
        e->cmp_att = expf(-1.0f / (0.001f * (1.0f + f01(q[1]) * 49.0f) * sr));
        e->cmp_make = db2lin(-6.0f + f01(q[2]) * 18.0f) * (1.0f + e->cmp_k * 0.15f);
        break;
    case PX_CMP_STUDIO:
        e->cmp_k = f01(q[0]) * 4.0f;
        e->cmp_att = expf(-1.0f / (0.001f * (1.0f + f01(q[1]) * 49.0f) * sr));
        e->cmp_rel = expf(-1.0f / (0.2f * sr));
        e->cmp_make = db2lin(-6.0f + f01(q[2]) * 18.0f) * (1.0f + e->cmp_k * 0.15f);
        e->cmp_mix = f01(q[3]);
        break;
    case PX_CMP_OPTO:                                  /* optical cell: 10 ms attack, slow program-like release */
        e->cmp_k = f01(q[0]) * 6.0f;
        e->cmp_att = expf(-1.0f / (0.010f * sr));
        e->cmp_rel = expf(-1.0f / (0.6f * sr));
        e->cmp_make = db2lin(-6.0f + f01(q[1]) * 18.0f) * (1.0f + e->cmp_k * 0.15f);
        e->cmp_mix = f01(q[2]);
        break;
    default:                                           /* slow gear: volume swell after each pick attack */
        e->cmp_rise = onepole_k(sr, 0.05f + f01(q[0]) * f01(q[0]) * 1.95f);
        e->cmp_thr = db2lin(-30.0f - f01(q[1]) * 30.0f);
        e->cmp_make = db2lin(-6.0f + f01(q[2]) * 18.0f);
        e->cmp_att = expf(-1.0f / (0.001f * sr));
        e->cmp_rel = expf(-1.0f / (0.05f * sr));
        e->cmp_slowk = onepole_k(sr, 0.03f);
        break;
    }
}

#define HAM2_W16 0.52f                                 /* HAMMOND 2's drawbars on the pads' bank (their weights as BANK ORGAN's) */
#define HAM2_W4 0.66f
#define HAM2_W3 0.94f
#define HAM2_W2 0.33f
#ifndef HAM_GAIN
#define HAM_GAIN 0.64f                                 /* (BANK ORGAN's level at the defaults, host) */
#endif
#include "px_banksyn.h"                                 /* the waveform-following synths */
#include "px_mono.h"                                    /* MONO SYNTH */
#include "px_sharm.h"                                   /* 0.17.1 PITCH SMART HARMONY (its tracker is MONO SYNTH's) */
#include "px_feedback.h"                                /* 0.19.3 SFX FEEDBACK (a loop; its own copy of the tracker) */
#include "px_talkbox.h"                                 /* FILTER TALK BOX */

#ifndef PX_UP_STAB_POLY
#define PX_UP_STAB_POLY 0                              /* v98 A/B build: POLY OCTAVE HQ (and POLY SHIFTER) with the plain +1; POG keeps PX_UP_STAB, so
                                                          POG at CHARACTER 0 is the steadied POLY OCTAVE HQ (which crackles? owner's test, 2026-11-29) */
#endif
/* v98 POG OCTAVE HQ (docs/research/POG-OCTAVE.md): the tuning at CHARACTER 100, and its setup; CHARACTER c in 0..1 scales each
 * part (the enrichment and the onset path by c, the voicing's dB and corner frequencies towards nothing), c = 0 is POLY OCTAVE HQ */
px_pog_tune_t px_pog_tune = {
    0.008f, 0.055f, 0.080f,                            /* h1, h3, h4: the 3rd and 4th ~25 dB under the octave, the 1st ~35 (sines 110..880 Hz) */
    0.35f, 2500.0f,                                    /* onset path */
    150.0f, 2600.0f, 3.0f,                             /* +1: low cut (4th order: the POGs' -50 dB under 90 Hz), presence */
    40.0f, 220.0f, 2.5f, 0.9f,                         /* -1: low cut, low-mid */
    0.5f,                                              /* -1: per-band shaping (500 Hz..2 kHz from -44 to about -24 dB of the voice) */
    1.0f,                                              /* top band's octave (8 kHz between the Micro POG's and the POG's) */
    -0.35f,                                            /* level per CHARACTER step (round 3: flat across CHARACTER with POG_BASE_DB) */
    -1.0f,                                             /* the -1's level per CHARACTER step (round 3: -2 dropped it 3 dB at 100) */
    2.5f,                                              /* CHARACTER 100: 2.5 times the measured POG */
    3.8f,                                              /* OCT +2: at 100 as loud as OCT +1 at 100 (round 3: 4.5 read 1.5 dB over once steadied and lifted) */
};
#ifndef POG_MIX_EXP
#define POG_MIX_EXP 0.4f
#endif
#ifndef POG_BASE_DB
#define POG_BASE_DB 1.5f
#endif
static void pog_coef(float *c, const px_bq *b) { c[0] = b->b0; c[1] = b->b1; c[2] = b->b2; c[3] = b->a1; c[4] = b->a2; }
static void pog_setup(px_engine *e, int is_pog, float c, float o2)
{
    const px_pog_tune_t *t = &px_pog_tune;
    e->pog.on = is_pog;                                /* v98 round 3: the 46 bands at every setting (CHARACTER 0 no longer switches
                                                          to POLY OCTAVE HQ's 26: no jump in tracking or level) */
    e->pog.o2 = o2 * t->o2_gain;
    e->erb_pitch.pog_o2 = e->pog.o2;
    if (!e->pog.on) return;
    /* CHARACTER: 0..50 brings the tuning (the POGs as measured) in, 50..100 takes it on to boost times it; the voicing's
     * dB follows, its corner frequencies stop at their values */
    const float m = c <= 0.5f ? 2.0f * c : 1.0f + (c - 0.5f) * 2.0f * (t->boost - 1.0f);
    const float mq = c <= 0.5f ? 2.0f * c : 1.0f + (c - 0.5f) * 2.0f * (t->boost - 1.0f) * 0.5f;   /* (the voicing's dB: half the boost) */
    c = c <= 0.5f ? 2.0f * c : 1.0f;                   /* (the corners) */
    const float rate = e->sr * 0.25f;                  /* the bank's rate */
    px_bq b;
    const float uf = 20.0f + c * (t->up_hp - 20.0f);  /* the +1's low cut: 4th order (Butterworth: Q 0.541, 1.307) */
    bq_highpass(&b, rate, uf, 0.5412f); pog_coef(e->pog.eq[0], &b);
    bq_highpass(&b, rate, uf, 1.3066f); pog_coef(e->pog.eq[1], &b);
    bq_peak(&b, rate, t->up_pres_f, 0.8f, mq * t->up_pres_db); pog_coef(e->pog.eq[2], &b);
    bq_highpass(&b, rate, 20.0f + c * (t->dn_hp - 20.0f), 0.7071f); pog_coef(e->pog.eq[3], &b);
    bq_peak(&b, rate, t->dn_peak_f, t->dn_peak_q, mq * t->dn_peak_db); pog_coef(e->pog.eq[4], &b);
    e->pog.hx = m * t->hx; e->pog.dsq = m * t->dn_sq;
    {   /* (the coefficients only: the state of a running filter is kept) */
        px_bq a = e->pog.hx_in, o = e->pog.hx_out;
        bq_lowpass(&e->pog.hx_in, e->sr, 5500.0f, 0.7071f); bq_lowpass(&e->pog.hx_out, e->sr, 12000.0f, 0.7071f);
        e->pog.hx_in.z1 = a.z1; e->pog.hx_in.z2 = a.z2; e->pog.hx_out.z1 = o.z1; e->pog.hx_out.z2 = o.z2;
    }
    e->pog.h1 = m * t->h1; e->pog.h3 = m * t->h3; e->pog.h4 = m * t->h4;
    e->pog.trim = powf(10.0f, (POG_BASE_DB + m * t->trim_db) * 0.05f);   /* v98 round 3: the 46 bands' +1 is 1.5 dB under POLY's */
    e->pog.dtrim = powf(10.0f, (-POG_BASE_DB + m * t->dn_trim_db) * 0.05f);   /* (the -1 where it was) */
    e->pog.tr = m * t->tr;
    e->pog.tr_k = 1.0f - expf(-2.0f * PI_F * t->tr_fc / e->sr);
}
#include "px_acsim.h"                                   /* v101 SFX ACOUSTIC SIM */
#include "px_bsim.h"                                    /* PITCH BASS SIM */
static void rc_pitch(px_engine *e)
{
    e->up_stab = 0;                                    /* (v98: set again below for POLY / LOWEST OCTAVE HQ) */
    const px_preset_t *p = &e->cur;
    float sr = e->sr;
    const uint8_t *q = p->p[PX_B_PITCH];
    const int poggy = p->type[PX_B_PITCH] % PX_PIT_COUNT == PX_PIT_POG_HQ;
    const int neu = (p->type[PX_B_PITCH] % PX_PIT_COUNT) == PX_PIT_POLYOCT_HQ;   /* POLY OCTAVE (type 4 since v105) */
    const int pog = poggy || neu;                      /* the POG voicing path */
    uint8_t pq[PX_NPAR];
    if (pog) {                                         /* v98 POG OCTAVE HQ: set up as POLY OCTAVE HQ (RANGE full, no OCT -2), then CHARACTER */
        for (int k = 0; k < PX_NPAR; ++k) pq[k] = q[k];
        if (poggy) { pq[3] = 100; pq[4] = 0; }        /* (POLY OCTAVE keeps its RANGE and OCT -2) */
        q = pq;
    }
    e->pog.ranged = (uint8_t)neu;
    e->pog.cut_hz = neu ? erb_range_cut_hz(q[3]) : 0.0f;   /* v104 POLY OCTAVE: RANGE's cutoff in Hz */
    const int raw = pog ? PX_PIT_POLYOCT_HQ : p->type[PX_B_PITCH] % PX_PIT_COUNT;
    int t = (raw);
    int hq = t == PX_PIT_POLYOCT_HQ;
    hq |= t == PX_PIT_LOWEST_HQ;
    if (hq && !e->erb_pitch_active) {
        erb_prepare(e);
        memset(&e->erb_pitch, 0, sizeof e->erb_pitch);
    }
    e->erb_pitch_active = hq;
    e->ps_glide = 1.0f;
    switch (t) {
    case PX_PIT_OCTAVER:                               /* analog: flip-flop divider (-1, -2) + rectifier (+1) */
        bq_lowpass(&e->oct_lp, sr, 500.0f, 0.7f);
        bq_lowpass(&e->oct_lp2, sr, 500.0f, 0.7f);
        bq_lowpass(&e->oct_sublp, sr, 150.0f + f01(q[4]) * 650.0f, 0.7f);
        bq_lowpass(&e->oct_sublp2, sr, 100.0f + f01(q[4]) * 400.0f, 0.7f);
        bq_bandpass(&e->oct_bp, sr, 900.0f, 0.7f);
        bq_highpass(&e->oct_uphp, sr, 60.0f, 0.7f);
        e->oct_dry = f01(q[0]); e->oct_s1 = f01(q[1]) * 2.5f; e->oct_s2 = f01(q[2]) * 2.5f; e->oct_up = f01(q[3]) * 2.0f;
        break;
    case PX_PIT_POLYOCT_HQ:
    case PX_PIT_LOWEST_HQ:
        e->ps_dry = f01(q[0]);
        e->ps_lvl[0] = octave_down_level(f01(q[1]), hq);
        e->ps_lvl[1] = octave_up_level(f01(q[2]), hq);
        e->up_stab = pog ? PX_UP_STAB : PX_UP_STAB_POLY;   /* v98: the +1 steadied (erb_bank); the -1 as it was. A/B build: POLY OCTAVE HQ without */
        e->erb_pitch.down2 = t == PX_PIT_POLYOCT_HQ && raw == t ? octave_down_level(f01(q[4]), 1) * PX_SUB2_LEVEL : 0.0f;
        /* RANGE sets a note cutoff for the octave-down voice. LOWEST OCTAVE HQ also favours the lowest sounding bands. */
        e->erb_pitch.low_sel = 0.0f;
        e->erb_pitch_range = ERB_FULL;
        if (t == PX_PIT_POLYOCT_HQ) e->erb_pitch_range = neu ? erb_range_pos_p(e->pog.cut_hz) : erb_range_band(raw != t || q[3] > 100 ? (raw != t ? 0 : 100) : q[3], ERB_O_S0, ERB_O_SC);
        else if (hq) {
            e->erb_pitch_range = erb_range_band(q[3] > 100 ? 100 : q[3], ERB_L_S0, ERB_L_SC);
            e->erb_pitch.low_sel = LOW_SEL_MIN;
            /* Offset the narrower cutoff with up to x1.7 gain at RANGE 1, tapering to x1 at RANGE 100. */
            const int v = q[3] > 100 ? 100 : q[3];
            const float rboost = v == 0 ? 1.0f : 1.0f + LOW_RANGE_BOOST * (1.0f - (float)(v - 1) / 99.0f);
            e->ps_lvl[0] *= LOW_MAKEUP * PX_LOWEST_HQ_GAIN * rboost; e->erb_pitch.down2 *= LOW_MAKEUP;
            const float sh_ = f01(q[4]), mk = 1.0f + 1.4f * sh_ * sh_;        /* the make-up for what the sub carried: +3.5 dB at 60, +7.6 dB at 100 */
            e->ps_lvl[0] *= mk; e->ps_lvl[1] *= mk;
            const float hpf = 20.0f * powf(6.0f, f01(q[4])), lpf = 2500.0f * powf(0.12f, f01(q[4]));   /* 0.19.3 SHAPE */
            bq_highpass(&e->lw_hp1, sr, hpf, 0.5411961f); bq_highpass(&e->lw_hp2, sr, hpf, 1.3065630f); bq_lowpass(&e->lw_lp1, sr, lpf, 0.5411961f); bq_lowpass(&e->lw_lp2, sr, lpf, 1.3065630f);
        }
        if (t == PX_PIT_POLYOCT_HQ && raw == t && q[3] >= 1 && q[3] < 100 && !neu) {   /* (POLY OCTAVE: no make-up or lift: they made its OCT -1 boom at RANGE 50..90) */
            /* RANGE engaged: the -1 gets (a) the make-up for what RANGE thins out, (100 / RANGE)^0.196 (a single low E was -7 dB at RANGE 1, -2.7 dB at 25; a chord -13 dB at 1), and (b) the volume LOWEST OCTAVE HQ
             * keeps (it is about 9 dB louder than this type on a single low note; owner: "still too quiet when RANGE is engaged"): + PX_POLY_RANGE_LIFT dB, reached by RANGE 90 and fading out to nothing at 100 (no jump) */
            const float fade = (float)(100 - q[3]) * 0.1f;
            e->ps_lvl[0] *= powf(100.0f / (float)q[3], PX_POLY_RANGE_MAKEUP) * powf(10.0f, PX_POLY_RANGE_LIFT * 0.05f * (fade > 1.0f ? 1.0f : fade));
        }
        break;
    case PX_PIT_DETUNE:
    case PX_PIT_HARMONY2:
    case PX_PIT_BASS:                                  /* PITCH SHIFT's voice an octave down, fully wet, then bg_run */
    case PX_PIT_PROPITCH: {                            /* WP10: SHIFT -12..+12 st, FINE +-50 cents; the same time-domain voice as DOWN TUNE (no latency), MIX scales it */
        const int fresh = !e->dt_on || e->dt_type != t;
        e->ps_glide = 0.002f;
        if (t == PX_PIT_DETUNE) {
            const float cents = 3.0f + 27.0f * f01(q[0]), mix = f01(q[1]);
            e->ps_rt = expf(cents * 0.000577623f);
            if (fresh || e->ps_r <= 0.0f) e->detune_down_ratio = expf(-cents * 0.000577623f);   /* else it follows the upper voice's glide (fixed_pitch_sample) */
            e->ps_dry = 1.0f - 0.5f * mix;
            e->ps_lvl[0] = e->ps_lvl[1] = 0.6f * mix;
        } else if (t == PX_PIT_HARMONY2) {
            e->ps_rt = expf((float)HARM_ST[harm_idx(q[0])] * 0.05776227f);
            e->ps_dry = 1.0f;
            e->ps_lvl[0] = f01(q[1]) * 1.1f;
        } else {
            const int st = (int)(f01(q[0]) * 24.0f + 0.5f) - 12;
            const float semis = t == PX_PIT_BASS ? -12.0f : (float)st + (f01(q[1]) - 0.5f);
            e->ps_dry = 0.0f; e->ps_lvl[0] = 1.0f;
            e->ps_rt = expf(semis * 0.05776227f);
            e->psh.mix = t == PX_PIT_BASS ? 1.0f : f01(q[2]);
        }
        if (fresh || e->ps_r <= 0.0f) e->ps_r = e->ps_rt;
        if (fresh) {
            if (t == PX_PIT_BASS) { memset(&e->bg, 0, sizeof e->bg); e->ps_r = e->ps_rt; }   /* from silence, at the octave at once */
            td_opt_t o; td_defaults(&o);               /* the Drop Tune configuration, plus the up-shift guard */
            o.W = 2048; o.L = 768; o.cl = 512; o.js = 4; o.omax = 1200; o.herm = 1; o.refine = 1; o.onset = 1; o.onth = 20.0f; o.mode = 2; o.aa = 1;
            o.dsoft = 700; o.lmin = 250; o.cthr = 0.85f; o.rehold = 128;   /* down-shifts splice early on a good match (mean delay 14 ms instead of 27); v106: from 700 samples (500 could not reach a low E's period: -16 cents at -2, -143 at -12) */
            o.ucl = 512; o.ujs = 4; o.ucs = 8; o.uomax = 1200; o.ulead = 256; o.uleadmax = 600; o.uL = 384;   /* the up-shift's search is spread over 256 samples (a synchronous full search made late blocks on the pedal, a light one made the upper registers wobble) and its crossfade is 384 */
            td_init(&e->dt, 0.0, &o); e->dt_on = 1; e->dt_type = t;
            /* Only the upper voice has an anti-alias filter, so their histories differ. */
            if (t == PX_PIT_DETUNE) td_init(&e->detune_down, 0.0, &o);
        }
        if (t == PX_PIT_BASS) bg_set(&e->bg, sr, q);
        {   /* nothing may fold back over fs/2 after an up-shift; v115: tuned for the higher of the current and target ratio, as WHAMMY does,
               and td_run keeps it so while the ratio glides down (it was dropped at once: ~11 ms of aliasing going from up to down) */
            const float rm = e->ps_r > e->ps_rt ? e->ps_r : e->ps_rt;
            if (rm > 1.0f) { td_lowpass(&e->dt, 0.45f / rm); e->dt_rm = rm; }
            else { for (int k = 0; k < 5; ++k) e->dt.aab[k] = 0.0f; e->dt.aaz[0] = e->dt.aaz[1] = 0.0f; e->dt_rm = 1.0f; }
        }
    } break;
    case PX_PIT_SMARTHARM: {                           /* 0.17.1: PITCH SHIFT's voice, its ratio set per note (engine/px_sharm.h) */
        e->ps_dry = 1.0f; e->ps_lvl[0] = f01(q[3]) * 1.1f;
        sh_set(&e->sh, sr, q);
        if (!e->dt_on || e->dt_type != t) {
            td_opt_t o; td_defaults(&o);               /* PITCH SHIFT's configuration */
            o.W = 2048; o.L = 768; o.cl = 512; o.js = 4; o.omax = 1200; o.herm = 1; o.refine = 1; o.onset = 1; o.onth = 20.0f; o.mode = 2; o.aa = 1;
            o.dsoft = 700; o.lmin = 250; o.cthr = 0.85f; o.rehold = 128;
            o.ucl = 512; o.ujs = 4; o.ucs = 8; o.uomax = 1200; o.ulead = 256; o.uleadmax = 600; o.uL = 384;
            td_init(&e->dt, 0.0, &o); e->dt_on = 1; e->dt_type = t; e->dt_rm = 1.0f; e->ps_r = e->sh.rt;
        }
    } break;
    case PX_PIT_WHAMMY: {
        float st = (f01(q[0]) - 0.5f) * 24.0f, m = f01(q[1]);
        e->ps_dry = 0.0f; e->ps_lvl[0] = m; e->psh.mix = m;   /* WP10: WHAMMY runs on PITCH SHIFT's time-domain voice (SHIFT -12..+12 st, MIX, GLIDE) */
        e->ps_rt = expf(st * 0.05776227f);
        if (e->ps_r <= 0.0f) e->ps_r = e->ps_rt;
        e->ps_glide = onepole_k(sr, 0.003f + f01(q[2]) * f01(q[2]) * 0.6f);
        if (!e->dt_on || e->dt_type != PX_PIT_WHAMMY) {
            td_opt_t o; td_defaults(&o);               /* PITCH SHIFT's configuration */
            o.W = 2048; o.L = 768; o.cl = 512; o.js = 4; o.omax = 1200; o.herm = 1; o.refine = 1; o.onset = 1; o.onth = 20.0f; o.mode = 2; o.aa = 1;
            o.dsoft = 700; o.lmin = 250; o.cthr = 0.85f; o.rehold = 128;
            o.ucl = 512; o.ujs = 4; o.ucs = 8; o.uomax = 1200; o.ulead = 256; o.uleadmax = 600; o.uL = 384;
            td_init(&e->dt, 0.0, &o); e->dt_on = 1; e->dt_type = PX_PIT_WHAMMY; e->dt_rm = 1.0f;
        }
        break;
    }
    default: break;
    }
    pog_setup(e, pog, poggy ? f01(p->p[PX_B_PITCH][4]) : 0.0f, poggy ? f01(p->p[PX_B_PITCH][3]) : 0.0f);   /* (POLY OCTAVE: CHARACTER 0, no OCT +2) */
    if (pog) {   /* v98 round 3: several voices up add up past full scale (DRY 50 and all octaves at 100 peaked 1.18 on a chord):
                    a fixed trim from the knobs, (sum of their squares)^-POG_MIX_EXP over 1, no level follower (dynamics kept) */
        const uint8_t *k = p->p[PX_B_PITCH];
        const float d = f01(k[0]), a = f01(k[1]), b = f01(k[2]), c = f01(neu ? k[4] : k[3]), sum = d * d + a * a + b * b + c * c;
        const float g = sum > 1.0f ? powf(sum, -POG_MIX_EXP) : 1.0f;
        e->ps_dry *= g; e->ps_lvl[0] *= g; e->ps_lvl[1] *= g; e->pog.o2 *= g; e->erb_pitch.pog_o2 = e->pog.o2;
    }
}

/* v76: the settings a type starts with when it is picked (the pedal's model knob, the editor, MIDI): every setting at the middle, so a mix and a level are never left at 0 from the
 * type before it, except the types where the middle is not the neutral setting (the boosts' unity points, the fuzz, the acoustic pair, the hum filter). The gate block keeps its
 * settings (its third one is the preset level). */
void px_type_defaults(int blk, int type, uint8_t *p)
{
    if (blk == PX_B_GATE) return;
    uint8_t d[PX_NPAR] = {50, 50, 50, 50, 50};
    if (blk == PX_B_BST) switch (type) {
    case PX_BST_RANGEMASTER: d[1] = 0; d[2] = 0; d[4] = 0; break;               /* SINGLE, TREBLE, Gain 50 */
    case PX_BST_EPBOOST: d[0] = 0; d[1] = 0; break;                            /* near unity on guitar loops, EARLY */
    case PX_BST_ENHANCE: d[1] = 0; break;                                      /* LOUDER 0 = unity */
    case PX_BST_ACOUSTIC: d[0] = 55; d[1] = 40; d[3] = 0; break;               /* LOW CUT about 70 Hz, DEQUACK 40, BODY flat, NOTCH off, LEVEL 0 dB */
    case PX_BST_SIGNATURE: d[0] = 60; d[1] = 55; d[2] = 25; d[3] = 30; break;  /* BODY, FOCUS, RICHNESS, PUNCH, LEVEL 0 dB */
    }
    if (blk == PX_B_PITCH && type == PX_PIT_PROPITCH) { d[0] = 100; d[1] = 50; d[2] = 100; }  /* +12 semitones (octave up), no fine, fully wet */
    if (blk == PX_B_PITCH && type == PX_PIT_BASS) { d[0] = 0; d[1] = 100; }
    if (blk == PX_B_PITCH && type == PX_PIT_LOWEST_HQ) { d[4] = 60; }   /* 0.19.3: SHAPE: high-pass about 58 Hz, low-pass about 700 Hz (both 4th order) */
    if (blk == PX_B_PITCH && type == PX_PIT_SMARTHARM) { d[0] = 0; d[1] = 0; d[2] = 55; d[3] = 70; d[4] = 0; }   /* C MAJOR, +3RD, MIX 70, no glide */
    if (blk == PX_B_SFX && type == PX_SFX_LOFI) d[2] = 25;                    /* keep the pick present at the stock mix */
    if (blk == PX_B_COMP && type == PX_CMP_SWELL) d[2] = 16;                   /* Allow headroom on sustained guitar. */
    if (blk == PX_B_FILTER && type == PX_FLT_ENVWAH) d[2] = 45;               /* keep the stock sweep grounded on low strings */
    if (blk == PX_B_FILTER && type == PX_FLT_TALKBOX) d[0] = 10;               /* WOW */
    if (blk == PX_B_FILTER && type == PX_FLT_FOOTWAH) d[0] = d[3] = 0;         /* at the heel, the guitar's loudness; 300 ms, off after 500 ms */
    if (blk == PX_B_FILTER && type == PX_FLT_VOXWAH) d[2] = 0;                 /* LEVEL 0 = the guitar's loudness */
    if (blk == PX_B_DRIVE && type == PX_DRV_FUZZFACE) { d[0] = 65; d[2] = 50; d[4] = 0; } /* FUZZ, VOLUME 50, TONE 50 (flat), BIAS 50, germanium */
    if (blk == PX_B_DRIVE && type == PX_DRV_OCTFUZZ) d[3] = 50;                     /* TONE 50: flat */
    if (blk == PX_B_DRIVE && type == PX_DRV_ACOUSTIC) d[0] = 60;               /* DRIVE: breaking up */
    if (blk == PX_B_DRIVE && type == PX_DRV_RODENT) { d[1] = 30; d[3] = 0; }        /* its author's Classic: DIST 50, FILTER 30, silicon */
    if (blk == PX_B_DRIVE && type == PX_DRV_MUFF) d[4] = 50;                        /* all as its author's preset, Ram's Head */
    if (blk == PX_B_DRIVE && type == PX_DRV_MONARCH) d[3] = 0;                      /* PRESENCE: off, as the pedal's trimmer; overdrive */
    if (blk == PX_B_SFX && type == PX_SFX_FEEDBACK) { d[0] = 70; d[1] = 45; d[2] = 0; d[3] = 40; d[4] = 40; }   /* 0.19.3: AUTO harmonic */
    if (blk == PX_B_SFX && type == PX_SFX_ACSIM) { d[0] = 100; d[1] = 0; }     /* v101: all MIC, DREADNOUGHT, BODY and TOP as designed, LEVEL 0 dB */
    if (blk == PX_B_SYN) switch (type) {                                       /* the waveform-following synths */
    case PX_SYN_MONO: d[0] = 10; d[1] = 55; d[2] = 20; d[3] = 15; break;       /* LEAD, a little sub and glide */
    case PX_SYN_ENSEMBLE: d[0] = 10; d[1] = 35; d[2] = 35; break;              /* STRINGS */
    case PX_SYN_CHOIR: d[1] = 25; d[2] = 40; break;                            /* AH */
    case PX_SYN_HAMMOND2: d[0] = 30; d[1] = 5; d[2] = 35; d[3] = 30; break;   /* BLUES, the percussion on, a little drive, Leslie slow */
    case PX_SYN_BS_ARCADE: d[0] = 40; d[1] = 50; d[2] = 35; d[3] = 20; break;   /* pulse 25 %, a mid arpeggio, a little crush */
    }
    if (blk == PX_B_AMP && type == PX_AMP_NAM) d[0] = 2;                       /* 0.28.0: MODEL on TWIN, built in (the middle is a user slot now, which may be empty) */
    if (blk == PX_B_CAB && type == PX_CAB_IR) d[0] = d[1] = d[2] = 0;         /* the first slot, no cuts, LEVEL 0 dB */
    if (px_type_made(blk, type)) d[PX_FRZ_K] = PX_FRZ_NONE;
    for (int k = 0; k < PX_NPAR; k++) p[k] = d[k];
}
/* ---- v76: ACOUSTIC PREAMP (BST) and ACOUSTIC DRIVE (SFX), for a piezo pickup into a PA or a recorder (docs/research/ACOUSTIC-BOOSTS-RESEARCH.md) ---- */
static void bq_ident(px_bq *b) { bq_set(b, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f); }
static void ap_set(px_ap *a, float sr, const uint8_t *q)
{
    const float lc = f01(q[0]), dq = f01(q[1]), body = f01(q[2]), nt = f01(q[3]);
    bq_highpass(&a->hp, sr, 20.0f * powf(10.0f, lc), 0.7071f);               /* LOW CUT 20 Hz .. 200 Hz */
    bq_peak(&a->dq1, sr, 2600.0f, 0.8f, -6.0f * dq);                          /* the quack dip */
    bq_highshelf(&a->dq2, sr, 6500.0f, -5.0f * dq);                           /* the brittle top */
    bq_peak(&a->dyn, sr, 2900.0f, 1.0f, -7.0f * dq);                          /* the extra dip on the pick attack (blended by the attack detector) */
    if (body < 0.5f) { bq_peak(&a->b1, sr, 300.0f, 0.9f, -16.0f * (0.5f - body)); bq_ident(&a->b2); }   /* BODY below noon: the box cut out of the lows-mids */
    else { bq_lowshelf(&a->b1, sr, 160.0f, 10.0f * (body - 0.5f)); bq_highshelf(&a->b2, sr, 8000.0f, 6.0f * (body - 0.5f)); }   /* above: low body and air */
    if (q[3] && !a->notch) a->nt.z1 = a->nt.z2 = 0.0f;   /* v115: only when the notch comes on; a reset on every knob step clicked */
    a->notch = q[3];
    if (a->notch) { const float f = 80.0f * powf(50.0f, nt); bq_notch(&a->nt, sr, f, f * 0.125f, 24.0f); }   /* the feedback notch, 80 Hz .. 4 kHz, Q 8, 24 dB */
    a->amt = dq;
    a->kef = onepole_k(sr, 0.003f); a->kes = onepole_k(sr, 0.06f); a->kta = onepole_k(sr, 0.002f); a->ktr = onepole_k(sr, 0.05f); a->kl = onepole_k(sr, 0.01f);
    a->lvl_t = db2lin((f01(q[4]) - 0.5f) * 24.0f + 0.8f);                    /* (+0.8 dB: the default dips cost that much loudness on the guitar loops) */
    if (a->lvl == 0.0f) a->lvl = a->lvl_t;
}
static void bq_lp1(px_bq *b, float fs, float f)     /* a one-pole low-pass: a gentle slope keeps the phase near the dry signal's, so the blend does not comb */
{
    const float w = PI_F * clampf_hz(fs, f) / fs, K = sinf(w) / cosf(w);
    bq_set(b, K, K, 0.0f, 1.0f + K, K - 1.0f, 0.0f);
}
static void ad_set(px_ad *d, float sr, const uint8_t *q)
{
    const float dr = f01(q[0]), pz = f01(q[2]), tn = f01(q[3]);
    bq_highpass(&d->hp, sr, 90.0f + 170.0f * pz, 0.7071f);                     /* the piezo's lows are taken off before the clipper (woofy bass) */
    bq_lp1(&d->lp, sr, 9000.0f - 5200.0f * pz);                                /* and its top (fizz) */
    bq_peak(&d->dip, sr, 2500.0f, 0.9f, -5.0f * pz);                           /* and a little of its quack */
    bq_lp1(&d->tone, sr, 2500.0f * powf(4.0f, tn));                            /* TONE after the clipper: 2.5 .. 10 kHz */
    d->g = 1.0f + 60.0f * dr * dr; d->bias = 0.2f; d->off = px_tanh(d->bias);
    d->wet_n = 1.3f / (1.0f + 0.6f * (d->g - 1.0f));
    d->blend_t = f01(q[1]);
    d->blend_step = 1.0f / (0.010f * sr);
    d->kdc = onepole_k(sr, 0.0057f); d->kl = onepole_k(sr, 0.01f);
    d->lvl_t = db2lin((f01(q[4]) - 0.5f) * 24.0f);
    if (d->lvl == 0.0f) {
        d->lvl = d->lvl_t;
        d->blend = d->blend_t;
    }
}
static inline float ad_clip(const px_ad *d, float u) { return px_tanh(d->g * u + d->bias) - d->off; }   /* a soft clipper, a little asymmetric (even harmonics) */
/* v99: SIGNATURE's colour core is the Xotic EP Booster V2's JFET stage (Aion FX trace, 2023: MMBF5457, VA about 8.4 V, drain 8k2, source 4k7 bypassed by
 * 10 uF through the 10k GAIN rheostat; 1k + 15k into 3n3 (3 kHz) after it). The JFET's numbers are not on the trace: IDSS 3 mA, Vp -1.5 V are typical MMBF5457
 * values (an assumption). In the audio band the 10 uF is a short, so the stage is memoryless with Rac = 4k7 || GAIN; its drain is solved per gate volt here
 * (outside the sample loop, only when RICHNESS changes) and the sample loop interpolates the table. RICHNESS 0..100 is the GAIN pot 10k .. 100 ohm (log). */
#define SIG_EP_VA 8.4f
#define SIG_EP_RD 8200.0f
#define SIG_EP_RS 4700.0f
#define SIG_EP_IDSS 3e-3f
#define SIG_EP_VP (-1.5f)
#define SIG_EP_VMAX 2.0f                                /* the table's gate range, volts (+-) */
static float sig_ep_id(float vgs, float vds)          /* square-law JFET, saturation and triode regions */
{
    const float beta = SIG_EP_IDSS / (SIG_EP_VP * SIG_EP_VP), vov = vgs - SIG_EP_VP;
    if (vov <= 0.0f) return 0.0f;
    if (vds < 0.0f) vds = 0.0f;
    return vds >= vov ? beta * vov * vov : beta * vds * (2.0f * vov - vds);
}
static float sig_ep_solve(float vg, float vs0, float id0, float rac)   /* monotonic drain-current solve, to about 1 nA */
{
    float lo = 0.0f, hi = (SIG_EP_VA - vs0 + id0 * rac) / (SIG_EP_RD + rac);
    for (int k = 0; k < 20; k++) {
        const float m = 0.5f * (lo + hi), vs = vs0 + (m - id0) * rac;
        if (m < sig_ep_id(vg - vs, SIG_EP_VA - m * SIG_EP_RD - vs)) lo = m; else hi = m;
    }
    return 0.5f * (lo + hi);
}
static void sig_ep_table(px_signature *s, int rich)
{
    float lo = 0.0f, hi = SIG_EP_IDSS;                 /* the bias: Id = f(Vgs = -Id Rs) */
    for (int k = 0; k < 20; k++) {
        const float m = 0.5f * (lo + hi);
        if (m < sig_ep_id(-m * SIG_EP_RS, SIG_EP_VA - m * (SIG_EP_RD + SIG_EP_RS))) lo = m; else hi = m;
    }
    const float id0 = 0.5f * (lo + hi), vs0 = id0 * SIG_EP_RS;
    const float rg = 10000.0f * powf(10.0f, -0.02f * (float)rich), rac = SIG_EP_RS * rg / (SIG_EP_RS + rg);
    const float gm = 2.0f * (SIG_EP_IDSS / (SIG_EP_VP * SIG_EP_VP)) * (-vs0 - SIG_EP_VP), a = SIG_EP_RD * gm / (1.0f + gm * rac);   /* the small-signal gain */
    for (int i = 0; i < PX_SIG_EP_N; i++) {
        const float vg = SIG_EP_VMAX * (2.0f * (float)i / (float)(PX_SIG_EP_N - 1) - 1.0f);
        s->ep[i] = (sig_ep_solve(vg, vs0, id0, rac) - id0) * SIG_EP_RD / a;   /* the drain's AC, un-inverted, at unity small-signal gain */
    }
    s->ep_gain = rich >= 10 ? 1.0f : 0.1f * (float)rich;
    s->ep_q = rich;
}
static void signature_set(px_signature *s, float sr, const uint8_t *q)
{
    const float body = f01(q[0]), focus = f01(q[1]);
    bq_lowshelf(&s->low, sr, 230.0f, -8.0f * focus);
    bq_peak(&s->mid, sr, 650.0f, 0.7f, 4.0f * focus);   /* v99: the Rangemaster's mid hump (our RANGEMASTER: +2 dB at 400-700 Hz re 1 kHz, the bass rolled off); FOCUS 100: -7.7 dB at 80 Hz, +3.9 at 700, +4.8 at 8 kHz */
    bq_peak(&s->body, sr, 350.0f, 0.65f, 8.0f * (body - 0.5f));
    bq_highshelf(&s->definition, sr, 2800.0f, 4.8f * focus);
    s->color_k = onepole_k(sr, 1.0f / (2.0f * PI_F * 6000.0f));   /* v99: anti-alias before the JFET curve (was 4 kHz) */
    s->post_k = onepole_k(sr, 1.0f / (2.0f * PI_F * 3000.0f));    /* v99: the V2's 16k / 3n3 RC (BRIGHT off) */
    s->dc_k = onepole_k(sr, 1.0f / (2.0f * PI_F * 20.0f));
    s->fast_k = onepole_k(sr, 0.003f);
    s->slow_k = onepole_k(sr, 0.070f);
    s->glide_k = onepole_k(sr, 0.010f);
    const int rich = q[2] > 100 ? 100 : (int)q[2];
    if (s->level == 0.0f) s->ep_q = -1;
    if (rich != s->ep_q) sig_ep_table(s, rich);
    s->richness_target = s->ep_gain;
    s->punch_target = 2.0f * f01(q[3]);                 /* v98: up to ~+8 dB on the pick (0.90: ~+5, heard as nothing) */
    s->env_k = onepole_k(sr, 0.030f);
    s->level_target = db2lin(24.0f * (f01(q[4]) - 0.5f));
    if (s->level == 0.0f) {
        s->richness = s->richness_target;
        s->punch = s->punch_target;
        s->level = s->level_target;
    }
}

static void rc_bst(px_engine *e)
{
    const uint8_t *q = e->cur.p[PX_B_BST];
    memcpy(e->bst_applied, q, sizeof e->bst_applied);
    switch (e->cur.type[PX_B_BST] % PX_BST_COUNT) {
    case PX_BST_MAXIMIZER: pxp_bbe_set(&e->bbe, (float)q[0], (float)q[1]); break;   /* LO CONTOUR, PROCESS */
    case PX_BST_EPBOOST: pxp_ep_set(&e->ep, (float)q[0], (float)q[1], e->sr); break;   /* GAIN, VOICE */
    case PX_BST_RANGEMASTER: pxrm_set(&e->range_master, e->sr, q, q[3]); break;
    case PX_BST_RANGEMASTER_LEGACY: pxrm_set(&e->range_master, e->sr, q, 50); break;
    case PX_BST_BMBOOST: px6_set(&e->bmboost, e->sr, q[0], q[1]); break;
    case PX_BST_ENHANCE: pxe_set(&e->enh, (float)q[0], (float)q[1]); break;   /* BETTER, LOUDER; the filter state is kept on a knob move (the mixes glide over 10 ms) */
    case PX_BST_ACOUSTIC: ap_set(&e->ap, e->sr, q); break;   /* LOW CUT, DEQUACK, BODY, NOTCH, LEVEL */
    case PX_BST_SIGNATURE: signature_set(&e->signature, e->sr, q); break;
    default: break;                                    /* reserved ids (v99: FIXED WAH in FILTER, FUZZ FACE in DRIVE) */
    }
}
/* Keep the previous filter/circuit alive during jumps in voicing. Queue the
 * latest edit during the ramp so fast MIDI updates never restart it abruptly. */
static void bst_edit(px_engine *e)
{
    if (e->bst_fade && e->run.on[PX_B_BST]) {
        e->bst_edit_pending = 1;
        return;
    }
    e->bst_edit_pending = 0;
    e->bst_fade = 0;
    const uint8_t *q = e->cur.p[PX_B_BST];
    if (e->run.on[PX_B_BST]) {
        switch (e->cur.type[PX_B_BST]) {
        case PX_BST_EPBOOST:
            if (q[1] != e->bst_applied[1]) {
                e->bst_previous.ep = e->ep;
                e->bst_fade = e->bst_fade_length;
            }
            break;
        case PX_BST_ACOUSTIC:
            if (memcmp(q, e->bst_applied, 4)) {         /* LEVEL already glides */
                e->bst_previous.ap = e->ap;
                e->bst_fade = e->bst_fade_length;
            }
            break;
        case PX_BST_SIGNATURE:
            if (memcmp(q, e->bst_applied, 3)) {         /* PUNCH and LEVEL already glide */
                e->bst_previous.signature = e->signature;
                e->bst_fade = e->bst_fade_length;
            }
            break;
        default: break;
        }
    }
    rc_bst(e);
}

/* the SPECIAL FX family's sounds, on a state of their own (v99: the SPECIAL FX block's, FILTER's wahs, SYNTH's SQUARE SYNTH). t: the SFX type id */
static void fx_set(px_fxs *s, float sr, int t, const uint8_t *q)
{
    switch (t) {
    case PX_SFX_AUTOWAH:                               /* envelope filter (Mu-Tron style) */
        s->c = 1.0f + f01(q[0]) * 15.0f;           /* sensitivity */
        s->qd = 1.0f - f01(q[1]) * 0.85f;
        s->d = 800.0f + f01(q[2]) * 2700.0f;       /* range */
        s->a = onepole_k(sr, 0.008f);
        s->b = onepole_k(sr, 0.05f + f01(q[3]) * 0.45f);
        break;
    case PX_SFX_LFOWAH:
        s->inc = (0.1f + f01(q[0]) * f01(q[0]) * 7.9f) / sr;
        s->c = f01(q[1]);
        s->qd = 1.0f - f01(q[2]) * 0.85f;
        s->d = f01(q[3]);
        break;
    case PX_SFX_RING:
        s->inc = 20.0f * powf(100.0f, f01(q[0])) / sr;
        s->mix = f01(q[1]);
        s->c = f01(q[2]) * 0.5f;
        s->d = 1.3f / sr;                          /* wobble LFO */
        break;
    case PX_SFX_SLICER:
        s->inc = (2.0f + f01(q[0]) * 14.0f) / (16.0f * sr);
        s->c = f01(q[1]);
        s->pat = SLICE_PAT[(int)(f01(q[2]) * 7.99f)];
        s->a = onepole_k(sr, 0.002f);
        break;
    case PX_SFX_LOFI:
        bq_highpass(&s->f1, sr, 350.0f + f01(q[0]) * 250.0f, 0.7f);
        bq_lowpass(&s->f2, sr, 1500.0f + f01(q[0]) * 2500.0f, 1.4f);
        s->c = 1.0f + f01(q[1]) * 8.0f;
        s->mix = f01(q[2]);
        break;
    default:                                           /* square synth: square + sub through a swept low-pass */
        bq_lowpass(&s->f1, sr, 700.0f, 0.7f);
        s->c = f01(q[0]);
        s->qd = 1.0f - f01(q[1]) * 0.85f;
        s->d = f01(q[2]);
        s->mix = f01(q[3]);
        s->a = onepole_k(sr, 0.002f);
        s->b = onepole_k(sr, 0.15f);
        if (s->ff == 0.0f) s->ff = 1.0f;
        break;
    }
}

static void rc_sfx(px_engine *e)
{
    const uint8_t *q = e->cur.p[PX_B_SFX];
    const int t = e->cur.type[PX_B_SFX] % PX_SFX_COUNT;
    if (t == PX_SFX_CRUSH) {
        int bits = 16 - (int)(f01(q[0]) * 14.0f + 0.5f);
        /* The lowest settings need a guitar-scale step. Join the original
         * quantizer at seven bits and retain a zero band for decaying notes. */
        const float exponent = bits < 7 ? 5.0f + 0.2f * (float)(bits - 2) : (float)(bits - 1);
        e->crush_q = powf(2.0f, exponent);
        e->crush_k = 1 + (int)(f01(q[1]) * 39.0f + 0.5f);
        e->sfx.mix = f01(q[2]);
    } else if (t == PX_SFX_ACSIM) as_set(&e->as, e->sr, q);
    else if (t == PX_SFX_FEEDBACK) fbk_set(e, e->sr, q);
    else if (!px_type_retired(PX_B_SFX, t)) fx_set(&e->sfx, e->sr, t, q);
}
/* v99 FILTER: FIXED WAH (the circuit, px_pedals.h), ENVELOPE WAH and AUTO WAH (the SFX wahs, on their own state) */
static void rc_flt(px_engine *e)
{
    const uint8_t *q = e->cur.p[PX_B_FILTER];
    switch (e->cur.type[PX_B_FILTER] % PX_FLT_COUNT) {
    case PX_FLT_ENVWAH: fx_set(&e->flt, e->sr, PX_SFX_AUTOWAH, q); break;
    case PX_FLT_TALKBOX: tb_set(&e->tb, e->sr, q); break;
    case PX_FLT_FOOTWAH: fw_set(&e->fw, e->sr, q); break;
    case PX_FLT_AUTOWAH: fx_set(&e->flt, e->sr, PX_SFX_LFOWAH, q); break;
    default: pxp_vw_set(&e->vw, (float)q[0], (float)q[1], (float)q[2]); break;   /* POSITION, PEAK, LEVEL */
    }
}
#ifndef PX_OFZ_OS
#define PX_OFZ_OS 2                       /* POLY OCT FUZZ's clipper's oversampling (YAFX: was PX_OVERSAMPLE, 4; judged by ear) */
#endif
/* POLY OCT FUZZ's clipper: the Fuzz Face voicing (FUZZ_FACE) with FUZZ 0..1, TONE and LEVEL at noon. The same
 * arithmetic as the v66 drive setup for that row, so the sound is unchanged. */
static void fuzz_setup(px_drive_state *state, float sr, int os, float fuzz)
{
    const drv_v *d = &FUZZ_FACE;
    const float osr = sr * (float)os, tone = 0.5f, level = 0.5f;
    state->gain = drive_gain(d, fuzz);
    bq_hp1(&state->hp, sr, (float)d->hp);
    state->pre = 0;
    bq_lowpass(&state->lp, sr, (float)d->lp, 0.7f); state->pre |= 2;
    state->clip = d->clip;
    state->bias = (float)d->bias * 0.01f;
    state->off = px_tanh(state->bias);
    state->dcb = 1;
    state->dck = 2.0f * PI_F * 12.0f / osr;
    state->np = 1;
    bq_lowpass(&state->t1, osr, (float)d->t0 * powf((float)d->t1 / (float)d->t0, tone), 0.7f);
    state->blend = 0.0f;
    state->level = 0.07f * 2.0f * level * powf(10.0f, -3.0f * 0.05f);   /* (v36 trim of the Fuzz Face row) */
}

static void lowest_pitch_reset(px_engine *e)
{
    const float sel = e->erb_pitch.low_sel, down2 = e->erb_pitch.down2;
    memset(&e->erb_pitch, 0, sizeof e->erb_pitch);
    e->erb_pitch.low_sel = sel; e->erb_pitch.down2 = down2;
}

static inline float lowest_shape(px_engine *e, float x, float w)
{
    return x * e->ps_dry + bq_run(&e->lw_lp2, bq_run(&e->lw_lp1, bq_run(&e->lw_hp2, bq_run(&e->lw_hp1, w))));   /* 0.19.3: LOW CUT and TOP CUT shape only the added octaves */
}

static inline float lowest_pitch_run(px_engine *e, float x)
{
    /* v73: the bank's octave-down of the lowest sounding band (was px_lowest_sub.h's tracked sub) */
    return lowest_shape(e, x, erb_octaves(e, &e->erb_pitch, x, e->ps_lvl[1], e->ps_lvl[0], e->erb_pitch_range));
}

/* v75 HUM FILTER (a global setting since the gates lost theirs), AUTO: which mains is in the signal. Six resonators (Goertzel: 50 / 100 / 150 Hz and 60 / 120 / 180 Hz) run over the block's input
 * (before the notches); at the end of each half-second window the 60 Hz family's power is compared with the 50 Hz family's. A guitar's own notes land on
 * both families about alike, a hum lands on one, so a ratio over 4 (about 6 dB) two windows running switches the mains (about one second), and the notches
 * are re-aimed. Costs 12 multiply-adds a sample while AUTO is chosen. */
static void rc_eq(px_engine *e);
static void hum_detect(px_engine *e, const float *x, int n)
{
    for (int r = 0; r < 6; r++) {
        float s1 = e->hum_s1[r], s2 = e->hum_s2[r]; const float c = e->hum_c[r];
        for (int k = 0; k < n; k++) { const float s0 = x[k] + c * s1 - s2; s2 = s1; s1 = s0; }
        e->hum_s1[r] = s1; e->hum_s2[r] = s2;
    }
    e->hum_n += n;
    if (e->hum_n < (int)(e->sr * 0.5f)) return;
    float p[6];
    for (int r = 0; r < 6; r++) { p[r] = e->hum_s1[r] * e->hum_s1[r] + e->hum_s2[r] * e->hum_s2[r] - e->hum_c[r] * e->hum_s1[r] * e->hum_s2[r]; e->hum_s1[r] = e->hum_s2[r] = 0.0f; }
    e->hum_n = 0;
    const float p50 = p[0] + p[1] + p[2] + 1e-12f, p60 = p[3] + p[4] + p[5] + 1e-12f;
    const int want = p60 > 4.0f * p50 && p[3] > 4*p[0] && p[4] > 4*p[1] && p[5] > 4*p[2] ? 60 : p50 > 4.0f * p60 && p[0] > 4*p[3] && p[1] > 4*p[4] && p[2] > 4*p[5] ? 50 : e->hum_hz;
    /* while the guitar may be sounding (the gate is open, or no gate says), a change of mains needs every harmonic 12 dB over the other's */
    const int quiet = e->cur.on[PX_B_GATE] && (e->tg.active ? !e->tg.open : e->suppressor.active && !e->suppressor.open);
    if (!quiet && e->hum_hz && want != e->hum_hz) {
        const int a = want == 60 ? 3 : 0, b = want == 60 ? 0 : 3;
        for (int i = 0; i < 3; ++i) if (p[a+i] < 16.0f * p[b+i]) { e->hum_vote = 0; return; }
    }
    if (want == e->hum_hz) { e->hum_vote = 0; return; }
    if (++e->hum_vote < 2) return;
    e->hum_vote = 0; e->hum_hz = want;
    /* The input stage crossfades to the newly selected bank. */
}

#define PX_EQ_GLIDE_STRIDE 4
static int eq_setup(const px_engine *e, px_bq *filters)
{
    const px_preset_t *p = &e->cur;
    float sr = e->sr;
    const uint8_t *q = p->p[PX_B_EQ];
    int t = p->type[PX_B_EQ] % PX_EQ_COUNT;
#define EQDB(k) ((f01(q[k]) - 0.5f) * 24.0f)
    if (t == PX_EQ_5BAND) {
        bq_lowshelf(&filters[0], sr, 100.0f, EQDB(0));
        bq_peak(&filters[1], sr, 400.0f, 1.0f, EQDB(1));
        bq_peak(&filters[2], sr, 1000.0f, 1.0f, EQDB(2));
        bq_peak(&filters[3], sr, 2500.0f, 1.0f, EQDB(3));
        bq_highshelf(&filters[4], sr, 6000.0f, EQDB(4));
        return 5;
    } else if (t == PX_EQ_GEQ) {                       /* the 5-band graphic of the Californian lead amps */
        bq_peak(&filters[0], sr, 80.0f, 1.4f, EQDB(0));
        bq_peak(&filters[1], sr, 240.0f, 1.4f, EQDB(1));
        bq_peak(&filters[2], sr, 750.0f, 1.4f, EQDB(2));
        bq_peak(&filters[3], sr, 2200.0f, 1.4f, EQDB(3));
        bq_peak(&filters[4], sr, 6600.0f, 1.4f, EQDB(4));
        return 5;
    } else {
        bq_lowshelf(&filters[0], sr, 100.0f, EQDB(0));
        bq_peak(&filters[1], sr, 150.0f * powf(33.0f, f01(q[1])), 0.4f + f01(q[3]) * 5.6f, EQDB(2));
        bq_highshelf(&filters[2], sr, 5000.0f, EQDB(4));
        return 3;
    }
#undef EQDB
}

/* which bands of the block EQ sit at 0 dB (bit i: band i of e->eq) */
static unsigned eq_flat_mask(const px_engine *e)
{
    const uint8_t *q = e->cur.p[PX_B_EQ];
    unsigned m = 0;
#define EQFLAT(k) ((f01(q[k]) - 0.5f) * 24.0f == 0.0f)   /* (the expression eq_setup turns into dB) */
    if (e->cur.type[PX_B_EQ] % PX_EQ_COUNT == PX_EQ_PARAM) { m = (EQFLAT(0) ? 1u : 0u) | (EQFLAT(2) ? 2u : 0u) | (EQFLAT(4) ? 4u : 0u); }
    else for (int k = 0; k < 5; k++) if (EQFLAT(k)) m |= 1u << k;
#undef EQFLAT
    return m;
}
static void eq_run(px_engine *e, float *b, int n)
{
    px_bq *act[5];
    const int na = eq_active(e->eq, e->eq_hold, e->eq_n, act);
    bq_chainp(act, na, b, n);
    eq_hold_tick(e->eq, e->eq_hold, e->eq_n, n);
}
static void rc_eq(px_engine *e)
{
    e->eq_n = eq_setup(e, e->eq);
    eq_hold_set(e->eq_hold, e->eq_n, eq_flat_mask(e));
    e->eq_left = e->eq_wait = 0;
}

static void eq_edit(px_engine *e)
{
    eq_setup(e, e->eq_target);
    eq_hold_set(e->eq_hold, e->eq_n, eq_flat_mask(e));
    e->eq_left = (int)(0.012f * e->sr / PX_EQ_GLIDE_STRIDE + 0.5f);
    e->eq_wait = 0;
}

static inline void eq_advance(px_engine *e)
{
    const float k = 1.0f / (float)e->eq_left--;
    for (int i = 0; i < e->eq_n; i++) bq_glide(&e->eq[i], &e->eq_target[i], k);
    e->eq_wait = PX_EQ_GLIDE_STRIDE;
}

static void rc_mod(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    float sr = e->sr;
    const uint8_t *q = p->p[PX_B_MOD];
    int t = p->type[PX_B_MOD] % PX_MOD_COUNT;
    float r = f01(q[0]);
    e->mod_fb = 0.0f; e->mod_mix = 1.0f;
    switch (t) {
    case PX_MOD_CHORUS:                                /* bucket-brigade chorus: triangle LFO, dark wet path */
        e->mod_inc = (0.1f + r * r * 6.0f) / sr;
        e->mod_base = 0.006f * sr; e->mod_sweep = (0.0005f + 0.0055f * f01(q[1])) * sr;
        e->mod_mix = f01(q[2]);
        bq_lowpass(&e->mod_lp, sr, 6600.0f, 0.7f);
        break;
    case PX_MOD_DIMENSION: {
        static const float RATE[4] = {0.25f, 0.25f, 0.5f, 0.5f}, DEP[4] = {0.0005f, 0.0009f, 0.0007f, 0.0012f};
        int m = (int)(r * 3.99f);
        e->mod_inc = RATE[m] / sr; e->mod_base = 0.006f * sr; e->mod_sweep = DEP[m] * sr;
        e->mod_mix = f01(q[1]);
        bq_lowpass(&e->mod_lp, sr, 8000.0f, 0.7f);
    } break;
    case PX_MOD_FLANGER:
        e->mod_inc = (0.05f + r * r * 4.95f) / sr;
        e->mod_sweep = f01(q[1]) * 0.008f * sr;
        e->mod_base = (0.0003f + f01(q[2]) * 0.0047f) * sr;
        e->mod_fb = f01(q[3]) * 0.92f;
        e->mod_mix = f01(q[4]);
        break;
    case PX_MOD_PHASE90: {
        e->mod_inc = (0.1f + r * r * 7.9f) / sr;
        /* Giampiccolo et al., DAFx 2024, Fig. 2, Eq. 11 and Table 1.
         * Normalize the conductances by the trapezoidal capacitor conductance. */
        const float cap = 2.0f * sr * 47e-9f;
        e->ph_lo = (1.0f / 24000.0f) / cap;
        e->ph_hi = (2.0f * 0.005367f / (2.021f * 2.021f)) / cap;
        e->mod_base = 3.25f - 5.1f + 2.021f;
        e->mod_sweep = 0.16f * f01(q[1]);   /* v115: was 0.30; above DEPTH 57 the overdrive went negative, the FETs cut off and the sweep stalled */
        const float input_pole = 1.0f / (2.0f * sr * 480000.0f * 10e-9f);
        const float output_pole = PI_F * 22.0f / sr;
        e->ph_in_k = input_pole / (1.0f + input_pole);
        e->ph_out_k = output_pole / (1.0f + output_pole);
        e->mod_fb = 0.0f;
        break;
    }
    case PX_MOD_STONE:
        e->mod_inc = (0.05f + r * r * 7.0f) / sr;
        e->mod_fb = f01(q[1]) * 0.7f;
        e->ph_lo = 100.0f; e->ph_hi = 400.0f + f01(q[2]) * 3100.0f;
        break;
    case PX_MOD_UNIVIBE:                               /* 4 stages with staggered caps, light-bulb LFO */
        e->mod_inc = (0.5f + r * r * 11.5f) / sr;
        e->mod_depth = f01(q[1]);
        e->mod_mix = f01(q[2]);
        e->uv_k[0] = 1.0f; e->uv_k[1] = 0.068f; e->uv_k[2] = 31.9f; e->uv_k[3] = 3.19f;
        e->uv_up = onepole_k(sr, 0.006f); e->uv_dn = onepole_k(sr, 0.03f);
        break;
    case PX_MOD_OPTOTREM: {
        float hz = 1.0f + r * r * 9.0f;
        e->mod_inc = hz / sr; e->mod_depth = f01(q[1]);
        e->trem_att = onepole_k(sr, 0.005f);
        e->trem_rel = onepole_k(sr, 0.2f - (hz - 1.0f) * 0.0167f);
    } break;
    case PX_MOD_BIASTREM:
        e->mod_inc = (1.0f + r * r * 11.0f) / sr; e->mod_depth = f01(q[1]); e->mod_shape = f01(q[2]);
        break;
    case PX_MOD_HARMTREM:
        e->mod_inc = (1.0f + r * r * 9.0f) / sr; e->mod_depth = f01(q[1]);
        bq_lowpass(&e->mod_lp, sr, 300.0f + f01(q[2]) * 900.0f, 0.6f);
        break;
    case PX_MOD_ROTARY:
        e->rot_ht = (q[0] < 50) ? 0.83f : 6.7f;
        e->rot_dt = (q[0] < 50) ? 0.67f : 5.7f;
        if (e->rot_hs <= 0.0f) { e->rot_hs = e->rot_ht; e->rot_ds = e->rot_dt; }
        e->rot_hk = onepole_k(sr, 1.0f); e->rot_dk = onepole_k(sr, 4.0f);
        e->mod_depth = f01(q[1]); e->rot_bal = f01(q[2]);
        bq_lowpass(&e->mod_lp, sr, 800.0f, 0.7f);
        break;
    default:                                           /* vibrato: wet only */
        e->mod_inc = (2.0f + r * r * 12.0f) / sr;
        e->mod_base = 0.005f * sr; e->mod_sweep = f01(q[1]) * 0.004f * sr;
        break;
    }
}

/* FUZZ FACE and POLY OCT FUZZ: TONE 0..100 as the gain of the treble above 1.5 kHz: 50 = flat (the circuit as it is), 0 = -0.6 (-8 dB), 100 = +0.4 (+3 dB) */
static float fuzz_tone_a(unsigned v)
{
    const float x = f01(v) * 2.0f - 1.0f;
    return x < 0.0f ? x * 0.6f : x * 0.4f;
}

/* ---- v99 DRIVE / FUZZ: FUZZ FACE (the circuit, px_pedals.h), POLY OCT FUZZ (the octave bank into the Fuzz Face clipper), ACOUSTIC DRIVE ---- */
/* RANKED-UPDATES 37: the guitar's volume control. A Fuzz Face loads the pickup, so rolling the guitar's volume off starves the pedal and it cleans up; the engine sees only the signal,
 * so the level stands in for the knob: a peak follower (instant attack, 1.5 s release); above FZ_KNEE (a normal playing level, the bundled loops' median is 0.044) nothing changes,
 * below it the input to the fuzz is scaled by (level / knee): a guitar at 20 % (a peak of 0.02) reads about -3.5 dB, at 10 % -9.5 dB, so the fuzz cleans up. Shared by FUZZ FACE and POLY OCT FUZZ. */
#define FZ_KNEE 0.03f
static __attribute__((noinline)) void fz_vol(px_engine *e, float *xb, int n)
{
    float pk = 0.0f; for (int k = 0; k < n; k++) { const float a = xb[k] < 0.0f ? -xb[k] : xb[k]; if (a > pk) pk = a; }
    if (e->fz_m <= 0.0f) { e->fz_m = 1.0f; e->fz_env = FZ_KNEE; }
    const float dec = expf(-(float)n / (e->sr * 1.5f)); const float held = e->fz_env * dec;
    e->fz_env = pk > held ? pk : held;
    float v = e->fz_env * (1.0f / FZ_KNEE); v = v > 1.0f ? 1.0f : v < 0.05f ? 0.05f : v;
    const float mt = v, m0 = e->fz_m, st = (mt - m0) / (float)n;
    if (mt == 1.0f && m0 == 1.0f) return;
    for (int k = 0; k < n; k++) xb[k] *= m0 + st * (float)(k + 1);
    e->fz_m = mt;
}
static void ofz_reset(px_engine *e)
{
    memset(&e->ofz.erb, 0, sizeof e->ofz.erb);
    memset(e->ofz.os, 0, sizeof e->ofz.os);
    bq_reset(&e->ofz.fuzz.hp);
    bq_reset(&e->ofz.fuzz.lp);
    bq_reset(&e->ofz.fuzz.t1);
    e->ofz.fuzz.dcs = e->ofz.lp = 0.0f;
}
#include "px_rig.h"                                    /* the original's drives, amps, NAM, cabinets, delays and reverbs: setup */
#include "px_fflite.h"                                 /* FUZZ FACE: setup */
static void rod_set(px_rodent *r, float sr, int os, const uint8_t *q);   /* px_rodent.h */
static void muff_set(px_muff *r, float sr, int os, const uint8_t *q);    /* px_muff.h */
static void cr_set(px_crunch *r, float sr, int os, const uint8_t *q);    /* px_crunch.h */
static void mon_set(px_monarch *r, float sr, int os, const uint8_t *q);  /* px_monarch.h */
static void rc_drv(px_engine *e)
{
    const uint8_t *q = e->cur.p[PX_B_DRIVE];
    const float sr = e->sr;
    const int t = (e->cur.type[PX_B_DRIVE] % PX_DRV_COUNT);
    if (t != e->ofz.type) { if (t == PX_DRV_OCTFUZZ) ofz_reset(e); if (rig_drive(t)) rig_drive_reset(e); if (t >= PX_DRV_RODENT) { memset(e->os_drv, 0, sizeof e->os_drv); e->drv_new = 1; } if (t == PX_DRV_FUZZFACE) e->fl.hk = 0.0f; e->ofz.type = t; }
    switch (t) {
    case PX_DRV_OCTFUZZ: {                             /* DOWN, UP, FUZZ, TONE, LEVEL */
        const float a = f01(q[0]), b = f01(q[1]), f = f01(q[4]);
        erb_prepare(e);
        fuzz_setup(&e->ofz.fuzz, sr, PX_OFZ_OS, f01(q[2]));   /* Fuzz Face at noon LEVEL */
        e->ofz.lvl[0] = octave_up_level(b, 1);
        e->ofz.lvl[1] = octave_down_level(a, 1);
        e->ofz.tone = fuzz_tone_a(q[3]);                 /* 0.19: TONE 50 is flat, 0 takes -8 dB off above 1.5 kHz, 100 adds a little (+3 dB) */
        e->ofz.lpk = onepole_k(sr, 1.0f / (2.0f * PI_F * 1500.0f));
        /* v66: LEVEL 0..100 as the owner asked: 0 silent, rising as the square to 0 dB at noon, then up to +6 dB */
        e->ofz.out = f < 0.5f ? 4.0f * f * f : db2lin(syn_fuzz_level_db(f));
    } break;
    case PX_DRV_ACOUSTIC: ad_set(&e->ad, sr, q); break;   /* v76: DRIVE, BLEND, PIEZO, TONE, LEVEL */
    case PX_DRV_TS9: case PX_DRV_KLON: case PX_DRV_M77: case PX_DRV_HM2: rc_rig_drive(e, t); break;
    case PX_DRV_RODENT:
    case PX_DRV_MUFF: case PX_DRV_CRUNCH: case PX_DRV_MONARCH: {
        const int os = rig_drive_os(e);
        if (e->drv_new) { memset(&e->ported, 0, sizeof e->ported); e->drv_new = 0; }                    /* from silence */
        if (t == PX_DRV_RODENT) rod_set(&e->ported.rod, sr, os, q); else if (t == PX_DRV_MUFF) muff_set(&e->ported.muff, sr, os, q); else if (t == PX_DRV_CRUNCH) cr_set(&e->ported.cr, sr, os, q); else mon_set(&e->ported.mon, sr, os, q);
    }
        break;
    default:                                           /* FUZZ, VOLUME, TONE, BIAS, TRANSISTOR */
        if (e->fl.hk == 0.0f) { memset(&e->fl, 0, sizeof e->fl); memset(e->os_drv, 0, sizeof e->os_drv); }   /* from silence */
        fl_set(&e->fl, sr, q);
        e->fft_a = fuzz_tone_a(q[2]); e->fft_k = onepole_k(sr, 1.0f / (2.0f * PI_F * 1500.0f));
        break;
    }
}

/* ---- SYN: the SYNTH block ---- */
static void rc_syn(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    float sr = e->sr;
    const uint8_t *q = p->p[PX_B_SYN];
    const int t = p->type[PX_B_SYN];
    const float b = f01(q[1]), f = f01(q[4]);
    if (t != e->syn_type) {                            /* new instrument: start from a quiet state */
        const int organ = t == PX_SYN_HAMMOND2;
        if (organ) { memset(&e->erb_syn, 0, sizeof e->erb_syn); e->syn_lp = 0.0f; }
        if (px_syn_bs(t) || organ) bs_reset(e);
        if (organ) e->org_since = 1 << 20;   /* (the first pick counts) */
        if (t == PX_SYN_MONO) memset(&e->mono, 0, sizeof e->mono);
        e->syn_type = t;
    }
    if (!px_syn_runs(t)) return;                       /* a tombstone: nothing to set up, the block is bypassed */
    if (px_syn_bs(t)) { bs_setup(e, t, q); return; }
    if (t == PX_SYN_HAMMOND2) {                        /* v98: REGISTER, RELEASE (was PERC), DRIVE, LESLIE, LEVEL */
        static const float R[4][5] = { {0.9f, 1.0f, 0.0f, 0.0f, 0.0f},      /* JIMMY: 88 8000 000, the percussion does the rest */
                                       {0.9f, 1.0f, 0.9f, 0.0f, 0.0f},      /* BLUES: 888 800 000 */
                                       {0.6f, 1.0f, 0.8f, 0.6f, 0.7f},      /* ROCK */
                                       {0.9f, 1.0f, 0.9f, 0.8f, 0.8f} };    /* GOSPEL: every bar out */
        const int r = q[0] >= 75 ? 3 : q[0] >= 50 ? 2 : q[0] >= 25 ? 1 : 0;
        memcpy(e->org_bar, R[r], sizeof e->org_bar);
        static const float PERC[4] = {1.6f, 1.0f, 0.4f, 0.0f};   /* the 2 2/3' struck on each pick, as the genre plays it: JIMMY (jazz) strong, BLUES medium, ROCK light, GOSPEL none (full bars, the Leslie does the work) */
        e->org_perc_lvl = PERC[r];
        e->org_rel = onepole_k(sr, 0.010f + 1.5f * b * b);   /* RELEASE 10 ms .. 1.5 s (the gate's fall after the last pick; was fixed at about 15 ms) */
        e->org_sus = 0.75f; e->org_swk = 0.05f;        /* a held tone, gated with the guitar */
        e->ham_drive = 1.0f + 7.0f * f01(q[2]) * f01(q[2]);
        e->ham_mk = 1.35f * powf(e->ham_drive, -0.75f);   /* (DRIVE's make-up: louder as it breaks up, not by 6 dB) */
        const int les = q[3] == 0 ? 0 : q[3] < 50 ? 1 : 2;   /* LESLIE: off, CHORALE (slow), TREMOLO (fast); the rotors ramp between */
        e->ham_les = les;
        e->ham_ht = les == 2 ? 6.7f : 0.83f; e->ham_dt = les == 2 ? 5.7f : 0.67f;
        if (!p->on[PX_B_SYN]) e->ham_hs = 0.0f;        /* switched on, the rotors are at their speed already */
        else if (e->ham_hs <= 0.0f) { e->ham_hs = e->ham_ht; e->ham_ds = e->ham_dt; }
        bq_lowpass(&e->ham_x, sr, 800.0f, 0.7f);
        erb_prepare(e);
        e->syn_lpk = onepole_k(sr, 1.0f / (2.0f * PI_F * 6000.0f));
        e->syn_out = HAM_GAIN * (f < 0.5f ? 4.0f * f * f : db2lin(12.0f * (f - 0.5f)));
        {                                              /* the drawbars on the pads' bank; the percussion is its second polynomial */
            static const float perc[8] = {0, 0, 0, 1.0f};
            const float *const r5 = e->org_bar;
            px_bsyn *const s = &e->bs;
            const float w[8] = {r5[0] * HAM2_W16, r5[1], r5[2] * HAM2_W4, r5[3] * HAM2_W3, r5[4] * HAM2_W2};
            memcpy(s->w, w, sizeof w); s->family = BS_PAD; s->formant = 0;
            e->org_perc_lvl *= HAM2_W3;
            bs_weights(s, perc, BS_PERC);
        }
        return;
    }
    if (t == PX_SYN_MONO) mo_set(&e->mono, &e->classic, sr, q);
}

/* HAMMOND over a block: the bank's drawbars (the percussion restarts the 2 2/3' on a pick), then the organ's hold: the
 * wet levelled by a slow follower (a guitar's decay becomes a held tone), gated with the guitar */
static PX_HOT void organ_pick(px_engine *e, float x)
{
    const float a = x < 0.0f ? -x : x;
    /* v99: the pick detector follows a peak envelope (~45 ms release) against its own slow average, and re-arms only when
     * the envelope has come back near that average. The fast follower it used before rode a real guitar's waveform peaks,
     * so it fired again every 60 ms through a held note: HAMMOND's key click (v99: removed) and the percussion restarting each time. */
    e->org_pk = a > e->org_pk ? a : e->org_pk * 0.9995f;
    e->org_slow += (e->org_pk - e->org_slow) * 0.0011f;
    if (e->org_pk < 1.3f * e->org_slow || e->org_pk < 1e-3f) e->org_arm = 1;
    if (e->org_arm && e->org_pk > 1.8f * e->org_slow && e->org_pk > 2e-3f && e->org_since > 2646) { e->org_perc = 1.0f; e->org_since = 0; e->org_arm = 0; }
    if (e->org_since < (1 << 30)) e->org_since++;
    e->org_perc *= 0.99985f;                       /* ~150 ms */
}
static void organ_run(px_engine *e, float *xb, int n, float strim)
{
#if PX_WP4_ERB
    const int par = bs_chain_par(e, xb, bs_wv, n); const float *const wv = bs_wv;   /* the pads' bank, from both cores when they are free */
#else
    const int par = 0; const float *const wv = xb;
#endif
    for (int k = 0; k < n; ++k) {
        const float x = xb[k], a = x < 0.0f ? -x : x;
        e->org_fast += (a - e->org_fast) * 0.0224f;   /* (the gate's follower) */
        if (!par) bs_tick(e, &e->bs, x);
        const float w = par ? wv[k] : bs_chain(e, x);
        const float wa = w < 0.0f ? -w : w;
        e->org_agc += (wa - e->org_agc) * (wa > e->org_agc ? 0.004f : 0.0003f);
        const float open = e->org_fast > 1.5e-3f ? 1.0f : 0.0f;
        e->org_gate += (open - e->org_gate) * (open > e->org_gate ? 0.02f : e->org_rel);
        e->org_swell += (e->org_gate - e->org_swell) * e->org_swk;
        float g = 0.12f / (e->org_agc + 0.02f); if (g > 6.0f) g = 6.0f;
        g = 1.0f + e->org_sus * (g - 1.0f);
        float y = w * g * e->org_swell * 1.3f;
        {
            /* (v99: the key click, a noise burst on each pick, removed: it was heard as a click, not as an organ) */
            const float v = y * e->ham_drive;          /* the valve: asymmetric, levelled back */
            y = (v / (1.0f + (v < 0.0f ? -v : v)) + 0.08f * v / (1.0f + v * v)) * e->ham_mk;
        }
        if (e->ham_les) {                 /* the Leslie: horn (doppler + amplitude) over 800 Hz, drum under */
            const float sr = e->sr;
            e->ham_hs += (e->ham_ht - e->ham_hs) * (1.0f / sr);          /* the horn ~1 s to change speed, */
            e->ham_ds += (e->ham_dt - e->ham_ds) * (0.25f / sr);         /* the drum ~4 s */
            e->ham_h = wrap1(e->ham_h + e->ham_hs / sr); e->ham_d = wrap1(e->ham_d + e->ham_ds / sr);
            const float lo = bq_run(&e->ham_x, y), hi = y - lo;
            e->ham_buf[e->ham_w & 511] = hi;
            const float dly = (0.0012f + 0.0005f * lfo_sin(e->ham_h)) * sr;
            const int di = (int)dly; const float fr = dly - (float)di;
            const float h0 = e->ham_buf[(e->ham_w - di) & 511], h1 = e->ham_buf[(e->ham_w - di - 1) & 511];
            e->ham_w++;
            const float horn = (h0 + fr * (h1 - h0)) * (1.0f - 0.4f * (0.5f + 0.5f * lfo_sin(wrap1(e->ham_h + 0.25f))));
            y = lo * (1.0f - 0.25f * (0.5f + 0.5f * lfo_sin(e->ham_d))) + horn * 1.2f;
        }
        e->syn_lp += e->syn_lpk * (y - e->syn_lp);
        xb[k] = e->syn_lp * e->syn_out * strim;
    }
}

static void px_recalc(px_engine *e)
{
    float sr = e->sr, osr = sr * PX_OVERSAMPLE;
    e->triode.drive = 4.0f * db2lin(valve_drive_db(f01(e->cur.valve_drive)));
    e->triode.level = valve_output_gain(e->cur.valve_level);
    rc_dyn(e);
    rc_pitch(e);
    rc_sfx(e);
    rc_bst(e);
    (void)osr;                                         /* (v38: the half-band filters have fixed coefficients) */
    rc_eq(e);
    rc_mod(e);
    rc_drv(e);
    rc_flt(e);
    rc_syn(e);
    rc_amp(e); rc_cab(e); rc_delay(e); rc_reverb(e);
    /* v36: each type's level at noon, measured (px_trim.h): switching a block on keeps the loudness */
    const px_preset_t *p = &e->cur;
    static const float *const DB[PX_NBLK] = {0, CMP_DB, PIT_DB, SYN_DB, SFX_DB, 0, MOD_DB, DRV_DB, FLT_DB, 0,
                                              AMP_DB, CAB_DB, DLY_DB, REV_DB};   /* (BST: the circuits set their own level) */
    static const uint8_t NT[PX_NBLK] = {1, PX_CMP_COUNT, PX_PIT_COUNT, PX_SYN_COUNT, PX_SFX_COUNT, 1,
                                        PX_MOD_COUNT, PX_DRV_COUNT, PX_FLT_COUNT, 1,
                                        PX_AMP_COUNT, PX_CAB_COUNT, PX_DLY_COUNT, PX_REV_COUNT};
    for (int b = 0; b < PX_NBLK; b++) {
        const int type = b == PX_B_COMP ? cmp_type(p->type[b]) : p->type[b] % NT[b];
        e->btr[b] = DB[b] ? powf(10.0f, DB[b][type] * 0.05f) : 1.0f;
    }
    /* preset LEVEL (v36): -15..+15 dB, 0.3 dB a step, kept in the gate block's spare 5th setting */
    e->patch_g = powf(10.0f, ((float)p->patch_volume - 50.0f) * 0.3f * 0.05f);
}

/* ---- v107: the leveller (px_global_t.lvl) ----
 * A few seconds of playing after a preset, a scene or a change: the K-weighted energy of the guitar going in and of the chain coming out (before the
 * global EQ, the patch volume and the limiters), over the blocks where the guitar plays near the player's normal level (px_train.h). Every half second the correction becomes what makes the
 * chain as loud as the guitar, times the player's own gain (lv_dl: the level controls' laws, engine/px_level_law.h, and Valve Level), times the target;
 * after three seconds it holds until the next change. */
#include "px_level_law.h"
#define LV_FIRST 0.4f                                  /* s of playing before the first correction */
#define LV_EVERY 0.5f                                  /* then every */
#define LV_HOLD 3.0f                                   /* held after */
#define LV_FLOOR 1e-6f                                 /* a block's K-weighted mean square under this (-60 dBFS) is not playing */
#define LV_MAX_DB 18.0f
#include "px_train.h"                                 /* the player's baseline, and what the TRAINED leveller remembers */
static float lv_law(int b, int t, int k, int v)
{
    for (unsigned i = 0; i < sizeof PX_LEVEL_LAW / sizeof PX_LEVEL_LAW[0]; i++) {
        const px_level_law *l = &PX_LEVEL_LAW[i];
        if (l->blk != b || l->type != t || l->k != k) continue;
        const float x = (float)(v > 100 ? 100 : v) * 0.04f; const int j = x >= 4.0f ? 3 : (int)x;
        return l->db[j] + (x - (float)j) * (l->db[j + 1] - l->db[j]);
    }
    return 0.0f;
}
/* the player's own gain: the level controls of the blocks that are on, and Valve Level. 0.27: only from the last amp or drive on: what drives one of those
 * makes it clip more, not play louder (SIGNATURE +12 dB into a high-gain amp: +0.2), and was added to the loudness in full */
static float lv_own_db(const px_engine *e)
{
    const px_preset_t *p = &e->cur;
    int from = -1;
    for (int i = 0; i < PX_NBLK; i++) if (p->on[e->ord[i]] && (e->ord[i] == PX_B_AMP || e->ord[i] == PX_B_DRIVE)) from = i;
    float db = p->valve_on && from < 0 ? 0.5f * ((float)p->valve_level - (float)PX_VALVE_LEVEL_UNITY) : 0.0f;
    for (int i = from < 0 ? 0 : from; i < PX_NBLK; i++) {
        const int b = e->ord[i];
        if (!p->on[b] || b == PX_B_GATE) continue;
        const int t = (p->type[b]);
        for (int k = 0; k < PX_NPAR; k++) db += lv_law(b, t, k, p->p[b][k]);
    }
    return db;
}
/* a change: measure again. full (a preset or a scene): start from what the trims promise (the chain as loud as the guitar), not from the last preset's correction */
static void lv_arm(px_engine *e, int full)
{
    if (!e->lv_ms) return;
    e->lv_dl = db2lin(lv_own_db(e));
    e->lv_ei = e->lv_eo = 0.0f; e->lv_n = 0; e->lv_held = 0;
    e->lv_next = (uint32_t)(LV_FIRST * e->sr);
    if (full) { e->lv_gt = e->lv_g = e->lv_dl * e->lv_tg; e->lv_meas = 0.0f; e->lv_crest = 1.0f; }
    e->lv_pi = e->lv_po = e->lv_wi = e->lv_wo = 0.0f; e->lv_wn = 0;
    e->lv_key = lm_key(e);                             /* a sound heard before has its correction now */
    const float g = lm_find(e->lv_key, &e->lv_crest);
    if (g == 0.0f) return;
    e->lv_meas = g; e->lv_held = 1; e->lv_gt = g * e->lv_dl * e->lv_tg;
    if (full) e->lv_g = e->lv_gt;
}
static void lv_measure(px_engine *e, const float *in, const float *out, int n)
{
    float si = 0.0f, so = 0.0f;
    for (int k = 0; k < n; k++) {
        const float a = bq_run(&e->lv_ki[1], bq_run(&e->lv_ki[0], in[k])), b = bq_run(&e->lv_ko[1], bq_run(&e->lv_ko[0], out[k]));
        si += a * a; so += b * b;
    }
    e->lv_env += (si / (float)n - e->lv_env) * (float)n / (0.15f * e->sr);
    if (e->lv_held || si < LV_FLOOR * (float)n) return;
    if (e->lv_env < e->lv_lo || e->lv_env > e->lv_hi) return;   /* only the playing near the normal level */
    e->lv_ei += si; e->lv_eo += so; e->lv_n += (uint32_t)n;
    for (int k = 0; k < n; k++) { const float a = px_abs(in[k]), b = px_abs(out[k]); if (a > e->lv_wi) e->lv_wi = a; if (b > e->lv_wo) e->lv_wo = b; }
    e->lv_wn += (uint32_t)n;
    if (e->lv_wn >= (uint32_t)(0.25f * e->sr)) { e->lv_pi += e->lv_wi; e->lv_po += e->lv_wo; e->lv_wi = e->lv_wo = 0.0f; e->lv_wn = 0; }
    if (e->lv_n < e->lv_next) return;
    e->lv_next += (uint32_t)(LV_EVERY * e->sr);
    if (e->lv_n >= (uint32_t)(LV_HOLD * e->sr)) e->lv_held = 1;
    float g = e->lv_eo > 1e-12f ? sqrtf(e->lv_ei / e->lv_eo) : 1.0f;
    const float lo = db2lin(-LV_MAX_DB), hi = db2lin(LV_MAX_DB);
    if (g < lo) g = lo; if (g > hi) g = hi;
    e->lv_gt = g * e->lv_dl * e->lv_tg;
    e->lv_meas = g;
    if (e->lv_pi > 0.0f) { const float c = g * e->lv_po / e->lv_pi; e->lv_crest = c < 1.0f ? 1.0f : c > 2.37f ? 2.37f : c; }
    if (e->lv_held && !e->shed) lm_put(e->lv_key, g, e->lv_crest);
}
float px_engine_leveller_db(const px_engine *e) { return e->lv_on ? 8.6858896f * logf(e->lv_gt) : 0.0f; }

/* ---- v75: the global settings ---- */
#if PX_PA
#include "px_pa_run.h"                               /* the PA output: cabinet IR and room */
#endif
void px_global_default(px_global_t *g)
{
    memset(g, 0, sizeof *g); for (int i = 0; i < 5; i++) g->eq[i] = 24;
    g->rv_mix = PX_PA_MIX_DEFAULT; g->rv_dec = PX_PA_DEC_DEFAULT; g->rv_tone = PX_PA_TONE_DEFAULT;
}
static void tail_join(void);
#if PX_WP4_ERB
static void tail_reset(void);
#endif
void px_engine_globals(px_engine *e, const px_global_t *g)
{
    tail_join();
    const float sr = e->sr;
    px_global_t q = *g;
    if (q.hpf && q.hpf < 20u) q.hpf = 20u;
    if (q.hpf > 140u) q.hpf = 140u;
    for (int i = 0; i < 5; i++) if (q.eq[i] > 48u) q.eq[i] = 48u;
    if (q.lim > 24u) q.lim = 24u;
    q.ir = q.ir != 0u; q.rv = q.rv != 0u;
    if (q.nf > 120u) q.nf = 0u;
    mo_floor = q.nf ? tr_lin(q.nf) : 0.0f;             /* 0.25.0 SYNTH NOISE (px_mono.h) */
    if (q.rv_mix > 100u) q.rv_mix = 100u;
    if (q.rv_dec > 100u) q.rv_dec = 100u;
    if (q.rv_tone > 100u) q.rv_tone = 100u;
    if (q.hum > 3u) q.hum = 0u;
    e->hum_mode = q.hum;
#if PX_PA
    const int ir_was = e->glob.ir, rv_was = e->glob.rv;
    e->glob = q;
    pa_set(e, &q, ir_was, rv_was);
#else
    q.ir = q.rv = 0;                                   /* (the PA output is not built: its memory is the delay's, the reverb's and NAM's) */
    e->glob = q;
#endif
    e->g_hp_on = q.hpf != 0;
    if (e->g_hp_on) bq_highpass(&e->g_hp, sr, (float)q.hpf, 0.70710678f);
    int any = 0;
    for (int i = 0; i < 5; i++) any |= q.eq[i] != 24u;
    if (any) {
        static const float F[5] = {80.0f, 250.0f, 1000.0f, 3500.0f, 9000.0f};
        const float db0 = ((float)q.eq[0] - 24.0f) * 0.5f, db4 = ((float)q.eq[4] - 24.0f) * 0.5f;
        bq_lowshelf(&e->g_eq[0], sr, F[0], db0);
        for (int i = 1; i < 4; i++) bq_peak(&e->g_eq[i], sr, F[i], 0.9f, ((float)q.eq[i] - 24.0f) * 0.5f);
        bq_highshelf(&e->g_eq[4], sr, F[4], db4);
    }
    e->g_eq_n = any ? 5 : 0;
    { unsigned flat = 0; for (int i = 0; i < 5; i++) if (q.eq[i] == 24u) flat |= 1u << i; eq_hold_set(e->g_eq_hold, 5, flat); }
    {   /* the limiter's gain is its memory of a loud passage: an edit elsewhere (room mix, EQ, the lights) must not drop it to
         * unity, which let a held loud note jump by the amount it was being limited (RANKED-UPDATES 15). A ceiling move while it
         * is limiting just lets the gain follow (it falls at once, comes back slowly); enabling and disabling start from unity. */
        const float lim_was = e->g_lim_c;
        e->g_lim_c = q.lim ? powf(10.0f, -0.5f * (float)q.lim * 0.05f) : 0.0f;
        if (lim_was <= 0.0f || e->g_lim_c <= 0.0f) e->g_lim_g = 1.0f;
    }
    if (q.lvl > 13u) q.lvl = 13u;
    e->glob.lvl = q.lvl;
    const int was = e->lv_ms, ok = px_trained(&q);
    e->lv_on = ok && q.lvl;                            /* (0.27: no baseline, no leveller. AUTO, which measured whatever was played, put a high-gain amp up to 11 dB off) */
    e->lm_tr = ok && q.lim && (q.trn & PX_TRN_LIM);
    e->lv_ms = e->lv_on || e->lm_tr;
    if (ok) {
        const float nl = tr_lin(q.nl), gap = ((float)q.np - (float)q.lp) / 6.0f;   /* a third of the gap, dB */
        e->lv_lo = nl * nl * 0.0316f; e->lv_hi = nl * nl * 7.94f;                  /* -15 .. +9 dB */
        e->lm_base = tr_lin(q.np) * db2lin(gap < 1.0f ? 1.0f : gap > 6.0f ? 6.0f : gap);
    }
    e->lm_ea = e->lm_eb = 0.0f; e->lm_n = 0;
    if (!any && !q.ir && !q.rv) e->lm_post = 1.0f;
    if (e->lv_ms) {
        e->lv_tg = q.lvl ? db2lin((float)(q.lvl - 1u)) : 1.0f;
        e->lv_k = 1.0f / (0.25f * sr);                 /* the correction glides over about a quarter of a second */
        if (!was) {
            bq_highshelf(&e->lv_ki[0], sr, 1681.97f, 4.0f);   /* BS.1770's K-weighting: the head's shelf, then the RLB high-pass; the same for the output */
            bq_highpass(&e->lv_ki[1], sr, 38.14f, 0.5f);
            e->lv_ko[0] = e->lv_ki[0]; e->lv_ko[1] = e->lv_ki[1];
            e->lv_g = 1.0f;
        }
        lv_arm(e, 1);
    }
}

/* Return the PRE / BOOST models to rest. */
static void bst_reset(px_engine *e)
{
    memset(&e->range_master, 0, sizeof e->range_master);
    memset(&e->bmboost, 0, sizeof e->bmboost);
    pxe_init(&e->enh, e->sr); pxp_ep_init(&e->ep, e->sr); pxp_bbe_init(&e->bbe, e->sr); memset(&e->ap, 0, sizeof e->ap);
    memset(&e->signature, 0, sizeof e->signature);
}
/* v99: DRIVE's and FILTER's circuits to rest */
static void drv_reset(px_engine *e) { e->fl.hk = 0.0f; e->drv_new = 1; memset(&e->ad, 0, sizeof e->ad); }
static void flt_reset(px_engine *e) { pxp_vw_init(&e->vw, e->sr); memset(&e->flt, 0, sizeof e->flt); }
void px_engine_init(px_engine *e, float sr)
{
    memset(e, 0, sizeof(*e));
    e->sr = sr;
    e->suppressor.gain = e->suppressor.hf_gain = e->tg.g = 1.0f; mo_in = 0.0f;
    e->hum_fade = 1.0f;
    { static const float f[6] = {50, 100, 150, 60, 120, 180};
      for (int i = 0; i < 6; ++i) e->hum_c[i] = 2.0f * cosf(2.0f * PI_F * f[i] / sr); }

    e->oct_ff = 1.0f; e->oct_ff2 = 1.0f;
    e->syn_type = -1; e->ofz.type = -1;
    px_global_default(&e->glob); e->g_lim_g = 1.0f; e->lm_post = e->lv_crest = 1.0f;
    bst_reset(e); drv_reset(e); flt_reset(e);
    px_preset_t p; px_preset_factory(&p, 0);
    px_engine_set(e, &p);
}
/* 0.27: does an effect that plays on without the guitar come before SYN? (px_mono.h mo_late) */
static void syn_late(const px_preset_t *p)
{
    uint8_t late = 0;
    for (int i = 0; i < PX_NBLK && p->order[i] != PX_B_SYN; i++) {
        const int b = p->order[i];
        if (b < PX_NBLK && p->on[b] && (b == PX_B_DELAY || b == PX_B_REVERB || (b == PX_B_SFX && p->type[b] == PX_SFX_FEEDBACK))) late = 1;
    }
    mo_late = late;
}
void px_engine_set(px_engine *e, const px_preset_t *p)
{
    e->shed = 0;                                       /* v75: a new preset: nothing shed */
    e->fresh = 0;
    memset(e->sge, 0, sizeof e->sge); e->sgb[0] = e->sgb[1] = 0.0f;
    for (int b = 0; b < PX_NBLK; b++) e->sgn[b] = e->sgl[b] = 1.0f;
#if PX_WP4_ERB
    tail_reset();                                      /* (the caller has stopped the other core) */
#endif
    memset(e->pfs, 0, sizeof e->pfs);
    if (p->valve_on && e->triode.mix == 0.0f) triode_reset(e);
    e->triode.mix = p->valve_on ? 1.0f : 0.0f;
    if (e->cur.type[PX_B_BST] != p->type[PX_B_BST] || e->cur.on[PX_B_BST] != p->on[PX_B_BST]) bst_reset(e);   /* a different pedal, or on/off: no old state */
    if (e->cur.type[PX_B_DRIVE] != p->type[PX_B_DRIVE] || e->cur.on[PX_B_DRIVE] != p->on[PX_B_DRIVE]) drv_reset(e);
    if (e->cur.type[PX_B_FILTER] != p->type[PX_B_FILTER] || e->cur.on[PX_B_FILTER] != p->on[PX_B_FILTER]) flt_reset(e);
    if (e->cur.type[PX_B_SFX] != p->type[PX_B_SFX] || e->cur.on[PX_B_SFX] != p->on[PX_B_SFX]) memset(&e->as, 0, sizeof e->as);   /* v101 (set again by px_recalc) */
    rig_layout(e, p);
    if (e->cur.type[PX_B_DELAY] != p->type[PX_B_DELAY] || e->cur.on[PX_B_DELAY] != p->on[PX_B_DELAY]) rig_dly_clear(e);
    if (e->cur.type[PX_B_REVERB] != p->type[PX_B_REVERB] || e->cur.on[PX_B_REVERB] != p->on[PX_B_REVERB]) rig_rv_clear(e);
    e->bst_fade = 0;
    e->bst_edit_pending = 0;
    e->bst_fade_length = 1u + (unsigned)(0.012f * e->sr);
    e->bst_fade_step = 1.0f / (float)e->bst_fade_length;
    e->cur = *p; syn_late(p);
    if (px_order_valid(p->order)) for (int i = 0; i < PX_NBLK; i++) e->ord[i] = p->order[i];
    else px_order_default(e->ord);
    px_recalc(e);
    if (p->type[PX_B_FILTER] == PX_FLT_FOOTWAH) fw_park(&e->fw);
    if (e->cur.on[PX_B_PITCH] && e->cur.type[PX_B_PITCH] == PX_PIT_LOWEST_HQ)
        lowest_pitch_reset(e);
    lv_arm(e, 1);                                      /* v107: the leveller measures the new preset */
    e->run = e->cur;                                   /* v38: nothing gliding, nothing fading */
    e->gl_left = 0;
    for (int b = 0; b < PX_NBLK; b++) { e->bf[b] = e->bfa[b] = e->run.on[b] ? 1.0f : 0.0f; e->bfd[b] = 0; }
}

/* ---- v38: changes without clicks (px_dsp.h) ---- */
#define PX_GLIDE_TICKS 16                              /* knobs: the new values in 16 blocks of 64 frames (23 ms) */
#define FRESH_K 4.0f                                   /* 0.27: a block that starts from rest gets its input faded in over the first quarter of its fade: a delay line has no edge */
#define PX_FADE_TICKS 16                               /* a block on / off: faded over the same time */
/* the settings that glide: gains, mixes, depths, delay times (each a plain float used as it is in the processing; the
 * filters' coefficients change at once, as they always did: a small step in a filter does not click) */
#define GLF_(f) (uint32_t)offsetof(px_engine, f)
static const uint32_t GL_F[] = {
    GLF_(cmp_make), GLF_(cmp_mix), GLF_(cmp_k), GLF_(triode.drive), GLF_(triode.level),
    GLF_(oct_dry), GLF_(oct_s1), GLF_(oct_s2), GLF_(oct_up), GLF_(ps_dry), GLF_(ps_lvl[0]), GLF_(ps_lvl[1]), GLF_(erb_pitch_range),
    GLF_(psh.mix),
    GLF_(sfx.mix), GLF_(sfx.c), GLF_(sfx.d), GLF_(flt.c), GLF_(flt.d),
    GLF_(bs.w[0]), GLF_(bs.w[2]),
    GLF_(syn_out), GLF_(ofz.out), GLF_(ofz.lvl[0]), GLF_(ofz.lvl[1]),
    GLF_(ofz.fuzz.gain), GLF_(ofz.tone),
    GLF_(mod_mix), GLF_(mod_depth), GLF_(mod_fb), GLF_(mod_base), GLF_(mod_sweep), GLF_(mod_shape), GLF_(ph_lo),
    GLF_(ph_hi), GLF_(rot_bal),
    GLF_(patch_g),
    GLF_(ad.g), GLF_(ad.wet_n), GLF_(sh.mix), GLF_(bs.lvl),
    GLF_(drive.gain), GLF_(drive.level), GLF_(drive.blend), GLF_(drive.shelf_lo),
    GLF_(nam_in_g), GLF_(cab_g), GLF_(dly_mix), GLF_(dly_fb), GLF_(rv_mix), GLF_(rv_out), GLF_(rv_shim),   /* a footswitch now moves any setting end to end (firmware/px_fsx.h): these jumped */
};
#undef GLF_
#define GL_N ((int)(sizeof GL_F / sizeof GL_F[0]))
typedef char px_gl_room[GL_N <= PX_GL_MAX ? 1 : -1];
#define GLP(e, i) ((float *)((char *)(e) + GL_F[i]))

int px_engine_change(const px_engine *e, const px_preset_t *p)
{
    const px_preset_t *c = &e->cur;
    uint8_t od[PX_NBLK];
    const uint8_t *o = p->order;
    if (!px_order_valid(o)) { px_order_default(od); o = od; }
    if (memcmp(o, e->ord, PX_NBLK)) return PX_CH_FULL;
    int k = c->valve_on != p->valve_on || c->valve_drive != p->valve_drive || c->valve_level != p->valve_level || c->patch_volume != p->patch_volume ||
            memcmp(&c->rt_split, &p->rt_split, 6);
    for (int b = 0; b < PX_NBLK; b++) {
        if (c->type[b] != p->type[b]) return PX_CH_FULL;
        if (b == PX_B_AMP && p->type[b] == PX_AMP_NAM && px_nam_model(c->p[b][0]) != px_nam_model(p->p[b][0])) return PX_CH_FULL;   /* another network */
        if (b == PX_B_CAB && p->type[b] == PX_CAB_IR && px_ir_slot(c->p[b][0]) != px_ir_slot(p->p[b][0])) return PX_CH_FULL;   /* another IR */
        if (px_type_made(b, p->type[b]) && c->p[b][PX_FRZ_K] != p->p[b][PX_FRZ_K]) return PX_CH_FULL;                                        /* another frozen amp */
        if (c->on[b] != p->on[b] || memcmp(c->p[b], p->p[b], PX_NPAR)) k = 1;
    }
    return k ? PX_CH_KNOBS : PX_CH_NONE;
}
void px_engine_prepare(const px_engine *e, const px_preset_t *p)
{
    rig_prepare(e, p);                                 /* the cabinet: its level is measured over 4608 samples */
}
/* 0.27: a block switched on starts from rest: what it held when it was switched off (delay lines, filters, envelopes) is not played. The types with a
 * bank or a tracker, the delay and the reverb are cleared in px_engine_knobs. MOD's LFOs keep their place; a NAM network keeps its state (20 KB). */
static void blk_rest(px_engine *e, int b)
{
    const int t = e->cur.type[b];
    switch (b) {
    case PX_B_COMP:
        e->cmp_env = e->cmp_slow = e->cmp_sw = 0.0f; e->cmp_closing = 0;
        memset(e->cmp_la, 0, sizeof e->cmp_la);
        break;
    case PX_B_PITCH:
        if (e->dt_on) { td_rest(&e->dt); if (t == PX_PIT_DETUNE) td_rest(&e->detune_down); }
        bq_reset(&e->oct_lp); bq_reset(&e->oct_lp2); bq_reset(&e->oct_sublp); bq_reset(&e->oct_sublp2); bq_reset(&e->oct_bp); bq_reset(&e->oct_uphp);
        e->oct_env = e->oct_prev = 0.0f;
        bq_reset(&e->lw_hp1); bq_reset(&e->lw_hp2); bq_reset(&e->lw_lp1); bq_reset(&e->lw_lp2);
        e->pog.tr_lp = e->pog.tr_fast = e->pog.tr_slow = e->pog.tr_g = e->pog.hx_lp = e->pog.hx_lp2 = 0.0f;
        bq_reset(&e->pog.hx_in); bq_reset(&e->pog.hx_out);
        break;
    case PX_B_SYN:
        memset(e->ham_buf, 0, sizeof e->ham_buf); bq_reset(&e->ham_x);
        break;
    case PX_B_SFX:
        memset(&e->sfx, 0, sizeof e->sfx); e->crush_v = 0.0f;
        if (t != PX_SFX_ACSIM && t != PX_SFX_FEEDBACK) rc_sfx(e);
        break;
    case PX_B_EQ: for (int i = 0; i < 5; i++) bq_reset(&e->eq[i]); break;
    case PX_B_MOD:
        memset(e->mod_buf, 0, sizeof e->mod_buf); bq_reset(&e->mod_lp);
        memset(e->ph_z, 0, sizeof e->ph_z); memset(e->ph_vds, 0, sizeof e->ph_vds);
        e->ph_in_z = e->ph_out_z = e->ph_fb = 0.0f;
        break;
    case PX_B_DRIVE:
        if (t != PX_DRV_OCTFUZZ) { rig_drive_reset(e); drv_reset(e); rc_drv(e); }
        break;
    case PX_B_FILTER:
        if (t != PX_FLT_TALKBOX && t != PX_FLT_FOOTWAH) { flt_reset(e); rc_flt(e); }
        break;
    case PX_B_BST: bst_reset(e); e->bst_fade = 0; e->bst_edit_pending = 0; rc_bst(e); break;
    case PX_B_AMP:
        for (int i = 0; i < 4; i++) { e->amp_hp[i].z = e->amp_lp[i].z = 0.0f; e->amp_env[i] = 0.0f; } e->amp_cc.z = 0.0f;
        memset(e->os_amp, 0, sizeof e->os_amp); memset(e->os_pa, 0, sizeof e->os_pa); e->amp_sag = 0.0f;
        bq_reset(&e->amp_tight); bq_reset(&e->amp_bright); bq_reset(&e->ts_low); bq_reset(&e->ts_mid); bq_reset(&e->ts_high);
        bq_reset(&e->amp_pres); bq_reset(&e->amp_res); bq_reset(&e->amp_voice);
        break;
    case PX_B_CAB:
        for (int i = 0; i < 8; i++) bq_reset(&e->cab[i]);
        memset(e->cab_rb, 0, sizeof e->cab_rb); memset(e->cab_ms, 0, sizeof e->cab_ms);
        ir_rest(e);
        break;
    default: break;
    }
}
void px_engine_knobs(px_engine *e, const px_preset_t *p)
{
    tail_join();                                       /* (px_tail.h: the other core reads these settings) */
    float was[GL_N];
    for (int i = 0; i < GL_N; i++) was[i] = *GLP(e, i);
    const px_preset_t old = e->cur;
    e->cur = *p;
    if (old.on[PX_B_GATE] != p->on[PX_B_GATE] || old.on[PX_B_PITCH] != p->on[PX_B_PITCH]) rc_dyn(e);
    if (p->valve_on && !old.valve_on && e->triode.mix == 0.0f) triode_reset(e);
    e->triode.drive = 4.0f * db2lin(valve_drive_db(f01(p->valve_drive)));
    e->triode.level = valve_output_gain(p->valve_level);
    if (px_order_valid(p->order)) for (int i = 0; i < PX_NBLK; i++) e->ord[i] = p->order[i];
    for (int b = 0; b < PX_NBLK; b++)                  /* v75: a shed block that is switched or given another type is the user's again */
        if (old.on[b] != p->on[b] || old.type[b] != p->type[b]) { e->shed &= (uint16_t)~(1u << b); e->sge[b][0] = e->sge[b][1] = 0.0f; }
    const int ff_enabled = p->on[PX_B_DRIVE] && !old.on[PX_B_DRIVE]
                        && p->type[PX_B_DRIVE] == PX_DRV_FUZZFACE;
    if (ff_enabled) {
        e->fl.hk = 0.0f;
        rc_drv(e);
    }
    px_may_load = 0;
    if (old.on[PX_B_AMP] != p->on[PX_B_AMP] && (rig_drive(p->type[PX_B_DRIVE]) || p->type[PX_B_DRIVE] >= PX_DRV_RODENT)) rc_drv(e);   /* (its oversampling follows the NAM amp) */
    for (int b = 0; b < PX_NBLK; b++) {
        if (!memcmp(old.p[b], p->p[b], PX_NPAR)) continue;
        switch (b) {
        case PX_B_GATE: case PX_B_COMP: rc_dyn(e); break;
        case PX_B_PITCH: rc_pitch(e); break;
        case PX_B_SFX: rc_sfx(e); break;
        case PX_B_BST: bst_edit(e); break;
        case PX_B_EQ: if (e->run.on[b]) eq_edit(e); else rc_eq(e); break;
        case PX_B_MOD: rc_mod(e); break;
        case PX_B_DRIVE: if (!ff_enabled) rc_drv(e); break;
        case PX_B_FILTER: rc_flt(e); break;
        case PX_B_AMP: case PX_B_CAB: rig_edit(e, b); break;
        case PX_B_DELAY: rc_delay(e); break;
        case PX_B_REVERB: rc_reverb(e); break;
        default: rc_syn(e); break;
        }
    }
    px_may_load = 1;
    e->patch_g = powf(10.0f, ((float)p->patch_volume - 50.0f) * 0.3f * 0.05f);
    int any = 0;
    for (int i = 0; i < GL_N; i++) {                   /* from where they were (mid-glide too) to the new values */
        float *v = GLP(e, i);
        e->gl_t[i] = *v;
        if (*v != was[i]) any = 1;
        *v = was[i];
    }
    e->gl_left = any ? PX_GLIDE_TICKS : 0;
    if (!any) for (int i = 0; i < GL_N; i++) *GLP(e, i) = e->gl_t[i];
    for (int b = 0; b < PX_NBLK; b++) {                /* blocks switched on or off (or shed): they fade */
        const int pon = (p->on[b] && !(e->shed >> b & 1));
        if (pon && (e->bfd[b] < 0 || !e->run.on[b] || e->bf[b] < 1.0f)) e->bfd[b] = 1;
        else if (!pon && e->run.on[b]) e->bfd[b] = -1;
    }
    for (int b = 0; b < PX_NBLK; b++) {                /* run: cur, the blocks still fading out kept on */
        uint8_t on = (uint8_t)((p->on[b] && !(e->shed >> b & 1)) || e->bfd[b] < 0);
        if (on && !e->run.on[b]) {
            e->bf[b] = e->bfa[b] = 0.0f;
            if (b == PX_B_FILTER && p->type[b] == PX_FLT_FOOTWAH) e->fresh &= (uint16_t)~(1u << b);   /* (dry until it is pressed: no dip) */
            else e->fresh |= (uint16_t)(1u << b);
            blk_rest(e, b);
            if (b == PX_B_PITCH && (p->type[b] == PX_PIT_POLYOCT_HQ || p->type[b] == PX_PIT_POG_HQ || p->type[b] == PX_PIT_POLY2_HQ))
                memset(&e->erb_pitch, 0, sizeof e->erb_pitch);
            if (b == PX_B_PITCH && p->type[b] == PX_PIT_LOWEST_HQ) lowest_pitch_reset(e);
            if (b == PX_B_PITCH && p->type[b] == PX_PIT_BASS) { memset(&e->bg, 0, sizeof e->bg); bg_set(&e->bg, e->sr, p->p[b]); }   /* from silence */
            if (b == PX_B_PITCH && p->type[b] == PX_PIT_SMARTHARM) { memset(&e->sh, 0, sizeof e->sh); sh_set(&e->sh, e->sr, p->p[b]); }   /* from silence */
            if (b == PX_B_SYN && p->type[b] == PX_SYN_HAMMOND2) { memset(&e->erb_syn, 0, sizeof e->erb_syn); e->syn_lp = 0.0f; }
            if (b == PX_B_DRIVE && p->type[b] == PX_DRV_OCTFUZZ) ofz_reset(e);
            if (b == PX_B_DELAY) { rig_dly_clear(e); rc_delay(e); }
            if (b == PX_B_REVERB) { rig_rv_clear(e); rc_reverb(e); }
            if (b == PX_B_SFX && p->type[b] == PX_SFX_FEEDBACK) { memset(&e->fbk, 0, sizeof e->fbk); fbk_set(e, e->sr, p->p[b]); }   /* 0.19.3: from silence */
            if (b == PX_B_SFX && p->type[b] == PX_SFX_ACSIM) { memset(&e->as, 0, sizeof e->as); as_set(&e->as, e->sr, p->p[b]); }   /* v101: from silence */
            if (b == PX_B_SYN && p->type[b] == PX_SYN_MONO) { memset(&e->mono, 0, sizeof e->mono); mo_set(&e->mono, &e->classic, e->sr, p->p[b]); }
            if (b == PX_B_FILTER && p->type[b] == PX_FLT_FOOTWAH) { fw_set(&e->fw, e->sr, p->p[b]); fw_park(&e->fw); }
            if (b == PX_B_FILTER && p->type[b] == PX_FLT_TALKBOX) { memset(&e->tb, 0, sizeof e->tb); tb_set(&e->tb, e->sr, p->p[b]); }
            if (b == PX_B_SYN && px_syn_bs(p->type[b])) {
                bs_reset(e);
                bs_setup(e, p->type[b], p->p[b]);
            }
        }
        e->run.on[b] = on;
    }
    memcpy(e->run.p, p->p, sizeof p->p);
    memcpy(e->run.type, p->type, sizeof p->type);
    memcpy(e->run.order, p->order, sizeof p->order); syn_late(p);
    e->run.valve_on = p->valve_on;
    e->run.valve_drive = p->valve_drive;
    e->run.valve_level = p->valve_level;
    e->run.patch_volume = p->patch_volume;
    memcpy(&e->run.rt_split, &p->rt_split, 6);         /* D3 */
    if (e->lv_ms && memcmp(old.on, p->on, PX_NBLK) | memcmp(old.p, p->p, sizeof p->p) | memcmp(old.order, p->order, PX_NBLK) |
        (old.valve_on != p->valve_on) | (old.valve_drive != p->valve_drive) | (old.valve_level != p->valve_level))
        lv_arm(e, 0);                                  /* v107: a change that is not the patch volume: the leveller measures again from where it is */
}
/* ---- v75: load shedding ---- */
/* What a shed block did to the level stays: without it a boost, an amp or a compressor that goes takes 10 to 20 dB with it. The energies in and out of
 * every running block (every 4th sample, over about half a second of playing; not while it fades) give the gain the signal gets in its place. */
static inline float sg_en(const float *x, int n) { float s = 0.0f; for (int k = 0; k < n; k += 4) s += x[k] * x[k]; return s; }
static inline void sg_put(float *q, float in, float out, int n)
{
    if (in < 0.25e-6f * (float)n) return;              /* under -60 dBFS: not playing */
    q[0] += (in - q[0]) * 0.003f; q[1] += (out - q[1]) * 0.003f;
}
static float sg_gain(const float *q, float none)       /* none: nothing was played yet */
{
    if (q[0] <= 0.0f) return none;
    const float g = sqrtf(q[1] / q[0]);
    return g < 0.03f ? 0.03f : g > 30.0f ? 30.0f : g;
}
static inline void sg_ramp(float *x, int n, float a, float z)
{
    const float d = (z - a) / (float)n;
    for (int k = 0; k < n; k++) { a += d; x[k] *= a; }
}
void px_engine_bypass(const px_engine *e, const float *in, float *out, int n)
{
    const float g = sg_gain(e->sgb, e->patch_g);
    for (int k = 0; k < n; k++) out[k] = in[k] * g;
}
/* D4: with parallel routing, a block that is the only one running on its branch is the branch's whole sound: shedding it silences the branch. It is
 * passed over for the heaviest block that leaves every branch sounding, unless that one saves less than half as much (then the load would stay over
 * and the BYPASS, which silences everything, would follow). */
static int sole_on_branch(const px_engine *e, int b)
{
    const px_preset_t *r = &e->run;
    if (!r->rt_split || r->rt_split >= r->rt_merge || r->rt_merge > PX_NBLK) return 0;
    int pos = -1, same = 0;
    const int bb = px_rt_branch_b(r, b);
    for (int i = (int)r->rt_split; i < (int)r->rt_merge; i++) {
        const int k = e->ord[i];
        if (k == b) pos = i;
        if (px_rt_branch_b(r, k) == bb && r->on[k] && !(e->shed >> k & 1)) same++;
    }
    return pos >= 0 && same == 1;
}
int px_engine_heaviest(const px_engine *e)
{
    int best = -1, alt = -1; float bv = 0.5f, av = 0.5f;
    for (int b = 0; b < PX_NBLK; b++) {
        if (b == PX_B_GATE || !e->run.on[b] || (e->shed >> b & 1) || e->bf[b] < 1.0f) continue;
        if (e->pfs[b] > bv) { bv = e->pfs[b]; best = b; }
        if (e->pfs[b] > av && !sole_on_branch(e, b)) { av = e->pfs[b]; alt = b; }
    }
    return (best >= 0 && alt >= 0 && alt != best && sole_on_branch(e, best) && av >= 0.5f * bv) ? alt : best;
}
void px_engine_unshed1(px_engine *e, int b)               /* D4: one block back (the judge's automatic restore) */
{
    if (b < 0 || b >= PX_NBLK || !(e->shed >> b & 1)) return;
    e->shed &= (uint16_t)~(1u << b);
    px_engine_knobs(e, &e->cur);
}
void px_engine_shed(px_engine *e, int b)
{
    if (b < 0 || b >= PX_NBLK || b == PX_B_GATE || (e->shed >> b & 1)) return;
    e->shed |= (uint16_t)(1u << b);
    e->sgn[b] = sg_gain(e->sge[b], 1.0f);
    px_engine_knobs(e, &e->cur);                       /* the same settings: the block fades out */
}
void px_engine_unshed(px_engine *e)
{
    if (!e->shed) return;
    e->shed = 0;
    px_engine_knobs(e, &e->cur);                       /* the blocks fade back in, from rest */
}
/* once per block, before it: the glides and the fades move on (called by the stage that runs first) */
static void px_tick(px_engine *e)
{
    if (!e->run.on[PX_B_BST]) e->bst_fade = 0;
    if (e->bst_edit_pending && !e->bst_fade) bst_edit(e);
    if (e->gl_left > 0) {
        const float k = 1.0f / (float)e->gl_left;
        for (int i = 0; i < GL_N; i++) { float *v = GLP(e, i); *v += (e->gl_t[i] - *v) * k; }
        if (--e->gl_left == 0) for (int i = 0; i < GL_N; i++) *GLP(e, i) = e->gl_t[i];
    }
    for (int b = 0; b < PX_NBLK; b++) {
        e->bfa[b] = e->bf[b];
        if (e->bf[b] * FRESH_K >= 1.0f) e->fresh &= (uint16_t)~(1u << b);
        if (!e->bfd[b]) { if (!(e->shed >> b & 1)) e->sgn[b] = 1.0f; continue; }   /* (back, or the player's again) */
        float f = e->bf[b] + (float)e->bfd[b] * (1.0f / (float)PX_FADE_TICKS);
        if (f >= 1.0f) { f = 1.0f; e->bfd[b] = 0; }
        else if (f <= 0.0f) { f = 0.0f; if (e->bfa[b] <= 0.0f) { e->bfd[b] = 0; e->run.on[b] = 0; } }   /* 0.27: the last ramp, to 0, is played first (it was dropped: a step of 1/16) */
        e->bf[b] = f;
    }
}

/* ========================================================== processing ===== */
#include "px_drive_os.h"                          /* v98: the clippers, the x2/x4 half-band oversampling and the 12AX7 triode stage */
static inline float hermite(float y0, float y1, float y2, float y3, float f)   /* 4-point cubic between y1 and y2 */
{
    float c1 = 0.5f * (y2 - y0), c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2), c2 = y0 - y1 + c1 - c3;
    return ((c3 * f + c2) * f + c1) * f + y1;
}
static inline float rd_herm(const int16_t *buf, int mask, float pos)
{
    int i = (int)pos; float f = pos - (float)i;
    return hermite((float)buf[(i - 1) & mask], (float)buf[i & mask], (float)buf[(i + 1) & mask], (float)buf[(i + 2) & mask], f)
         * (1.0f / PX_RG_Q);
}
static inline float mod_tap(const px_engine *e, float d)
{
    float pos = (float)e->mod_w - d;
    if (pos < 0.0f) pos += 2048.0f;
    return rd_herm(e->mod_buf, 2047, pos);
}
#include "px_rodent.h"                                 /* DRIVE RODENT */
#include "px_muff.h"                                   /* DRIVE MUFF */
#include "px_crunch.h"                                 /* DRIVE BRIT CRUNCH */
#include "px_monarch.h"                                /* DRIVE MONARCH */
#include "px_rig_run.h"                                /* the original's drives, amps, NAM, cabinets, delays and reverbs: processing */
/* Feather the delayed voice near unison. Slew the blend so even a fast
 * sweep across zero cannot abruptly switch between unrelated waveforms. */
static inline float whammy_blend(float blend, float ratio)
{
    const float near = (px_abs(ratio - 1.0f) - 0.001f) * 48.0f;
    const float target = near < 0.0f ? 0.0f : near > 1.0f ? 1.0f : near;
    const float step = 1.0f / 256.0f;
    const float delta = target - blend;
    if (delta > step) return blend + step;
    if (delta < -step) return blend - step;
    return target;
}
static inline float whammy_mix(float input, float shifted, float blend)
{
    return blend == 1.0f ? shifted : input + (shifted - input) * blend;
}
/* Clean-input control path. Peak release bridges low fundamentals; the sustain
 * follower and hold prevent rectifier ripple from modulating the audio gain.
 * Upward noise learning is capped below threshold and frozen throughout notes. */
typedef __typeof__(((px_engine *)0)->suppressor) px_sup_t;
static inline __attribute__((always_inline)) void suppressor_step(px_sup_t *S, float x, float *gain, float *hf)
{
    const float a = px_abs(x);
    S->peak = a > S->peak ? a : a + (S->peak - a) * S->peak_rel;
    const float pk = S->peak;
    S->mean += (a - S->mean) * (1.0f - S->peak_rel);
    float env = S->sustain;
    env += (pk - env) * (pk > env ? 0.02f : 1.0f - S->sustain_rel);
    S->sustain = env;
    const float minimum = S->sensitivity;
    float floor = S->floor;
    if (pk < floor) floor += (pk - floor) * S->fall;
    else if (!S->open && pk < minimum * 0.5f)
        floor += (pk - floor) * S->learn;
    S->floor = floor;
    const float threshold = minimum + 2.0f * floor;
    if (pk > threshold || (S->open && env > threshold * 0.45f)) {
        S->open = 1; S->remaining = S->hold;
    } else if (S->remaining) --S->remaining;
    else S->open = 0;
    float target = 1.0f;
    if (!S->disabled && !S->open) {
        float u = env / (threshold + 1e-12f);
        if (u > 1.0f) u = 1.0f;
        const float u2 = u * u, u4 = u2 * u2;
        target = u4 * u4;
        if (target < 0.0001f) target = 0.0001f;
    }
    S->gain += (target - S->gain) *
        (target > S->gain ? S->attack : S->release);
    *gain = S->gain;
    *hf = 1.0f;
    if (S->hush > 0.0f) {
        S->hf_split += S->split_k * (x - S->hf_split);
        const float high = px_abs(x - S->hf_split);
        S->hf_env += (high - S->hf_env) * (high > S->hf_env ? 0.04f : 0.0005f);
        float nf = S->hf_floor;
        const float he = S->hf_env;
        if (he < nf) nf += (he - nf) * S->fall;
        else if ((!S->open || (S->disabled && pk < 0.006f)) && he > pk * 0.12f && pk > S->mean * 1.85f)
            nf += (he - nf) * (S->fall * 0.3f);
        S->hf_floor = nf;
        const float noise = nf + 0.00001f;
        float u = (S->hf_env - noise) / (noise * 2.5f);
        if (u < 0.0f) u = 0.0f;
        if (u > 1.0f || pk > env * 1.4f) u = 1.0f;
        const float ht = 1.0f - S->hush * 0.85f * (1.0f - u);
        S->hf_gain += (ht - S->hf_gain) * (ht > S->hf_gain ? S->attack : S->release);
        *hf = S->hf_gain;
    } else if (S->hf_gain < 1.0f) {
        S->hf_gain += (1.0f - S->hf_gain) * S->attack;
        if (S->hf_gain > 0.99999f) S->hf_gain = 1.0f;
        *hf = S->hf_gain;
    }
}
static inline void suppressor_detect(px_engine *e, float x, float *gain, float *hf) { suppressor_step(&e->suppressor, x, gain, hf); }   /* (one sample: the tests) */
/* (the state in a local copy over the block: no reloads after each store through gain / hf; the same operations) */
static __attribute__((noinline)) void suppressor_detect_block(px_engine *e, const float *x, int n, float *sg, float *hf)
{
    px_sup_t s = e->suppressor;
    for (int k = 0; k < n; ++k) suppressor_step(&s, x[k], &sg[k], &hf[k]);
    e->suppressor = s;
}
static float suppressor_sample(px_engine *e, float x, float gain, float hf)
{
    if (e->suppressor.hush > 0.0f || hf < 1.0f) {
        e->suppressor.output_lp += e->suppressor.split_k * (x - e->suppressor.output_lp);
        x -= (1.0f - hf) * (x - e->suppressor.output_lp);
    }
    return x * gain;
}
/* Two independent banks avoid coefficient switching in a live recursive filter. */
static void hum_input(px_engine *e, float *x, int n)
{
    int want = e->hum_mode == 1 ? 50 : e->hum_mode == 2 ? 60 : e->hum_mode == 3 ? (e->hum_hz == 60 ? 60 : 50) : 0;
    if (!e->hum_mode && !e->hum_current && e->hum_fade >= 1.0f) return;
    if (e->hum_mode == 3) hum_detect(e, x, n);
    if (want != e->hum_current && e->hum_fade >= 1.0f) {
        memcpy(e->hum_old, e->hum, sizeof e->hum);
        e->hum_pending = e->hum_current;
        e->hum_current = want;
        memset(e->hum, 0, sizeof e->hum);
        for (int i = 0; i < 3; ++i) if (want) bq_notch(&e->hum[i], e->sr, (float)(want * (i + 1)), 2.0f, 25.0f);
        e->hum_fade = 0.0f;
    }
    for (int k = 0; k < n; ++k) {
        float a = x[k], b = x[k];
        if (e->hum_current) for (int i = 0; i < 3; ++i) a = bq_run(&e->hum[i], a);
        if (e->hum_fade < 1.0f) {
            if (e->hum_pending) for (int i = 0; i < 3; ++i) b = bq_run(&e->hum_old[i], b);
            x[k] = b + (a - b) * e->hum_fade;
            e->hum_fade += 1.0f / (0.020f * e->sr);
            if (e->hum_fade > 1.0f) e->hum_fade = 1.0f;
        } else x[k] = a;
    }
}
/* ---- v40.4: blocks over a run of samples, pass by pass ----
 * px_engine_part ran these blocks sample by sample inside its own loop: every sample went through the block switch and
 * the type switch, and the block's state was read from and written to the engine at each one (the function is too large
 * for the compiler to keep any of it in registers). Each routine below runs one block type over the run, its state in
 * locals; a block with several voices runs them one after the other over the run (a pass each), which leaves few
 * enough values alive for the registers. The operations on each sample, and their order, are the per-sample code's:
 * the output is the same, bit for bit (the engine's golden output). */
static inline float noise_gate_gain(float x, float *env, float gain, int *open, unsigned *rem, unsigned hold,
                                    float threshold, float close, float step, float release)
{
    const float a = px_abs(x);
    *env = a > *env ? a : a + (*env - a) * 0.9995f;
    if (*env > (*open ? close : threshold)) { *open = 1; *rem = hold; }
    else if (*rem) --*rem;
    else *open = 0;
    if (*open) {
        const float next = gain + step;
        return next < 1.0f ? next : 1.0f;
    }
    gain *= release;
    return gain < 1e-6f ? 0.0f : gain;
}

static inline float swell_gain(float sw, int *closing, int attack, float rise)
{
    /* Finish the fade even if the detector clears early. The delayed pick
     * reaches the output after 127 samples, leaving time to close in 64. */
    if (attack || *closing) {
        sw = sw > 1.0f / 64.0f ? sw - 1.0f / 64.0f : 0.0f;
        *closing = sw > 0.0f;
        return sw;
    }
    return sw + (1.0f - sw) * rise;
}

/* Standard Harmonizer and Detune keep an independent dry level. */
static inline float fixed_pitch_sample(px_engine *e, float x)
{
    e->ps_r += (e->ps_rt - e->ps_r) * e->ps_glide;
    td_set_ratio(&e->dt, e->ps_r);
    float y = x * e->ps_dry;
    if (e->ps_lvl[0] != 0.0f) y += td_sample(&e->dt, x) * e->ps_lvl[0]; else td_park(&e->dt, x);   /* v0.18: no search for a voice that is not heard */
    if (e->dt_type == PX_PIT_DETUNE) {
        if (e->ps_r != e->ps_rt) e->detune_down_ratio *= 2.0f - e->ps_r * e->detune_down_ratio;   /* 1 / ps_r by Newton: the pair stays centred while the depth glides (a settled pair is untouched) */
        td_set_ratio(&e->detune_down, e->detune_down_ratio);
        if (e->ps_lvl[1] != 0.0f) y += td_sample(&e->detune_down, x) * e->ps_lvl[1]; else td_park(&e->detune_down, x);
    }
    return y;
}
#if PX_RUNS && PX_WP4_ERB
/* 0.18.0 (RANKED-UPDATES 28): DETUNE on two cores. The master (CPU0, px_wp4_on) runs the upper voice; the second core runs the lower one over a copy of the
 * block, with the lower voice's ratios worked out beforehand (the same glide and Newton step as fixed_pitch_sample, so both are bit for bit the serial result):
 * the sum is made in the serial order, ((x * dry + up * l0) + down * l1) * strim. A refused post: the master runs the lower voice itself. A failed join (the
 * second core retired): the samples it had not finished get no lower voice (its history is fed, a voice restarts at the next wet sample). Never posts again from the helper. */
static struct { volatile uint32_t done; int n; td_t *t; float in[PX_MAX_BLOCK], out[PX_MAX_BLOCK], rd[PX_MAX_BLOCK], rr[PX_MAX_BLOCK]; } dtj;
static __attribute__((noinline)) void detune_lane_b(uint32_t from)
{
    for (uint32_t k = from; k < (uint32_t)dtj.n; ++k) {
        td_set_ratio(dtj.t, dtj.rd[k]);
        dtj.out[k] = td_sample(dtj.t, dtj.in[k]);
        dtj.done = k + 1u;
    }
}
static void detune_lane_post(uint32_t unused) { (void)unused; dtj.done = 0u; detune_lane_b(0u); }
static __attribute__((noinline)) void detune_par(px_engine *e, float *xb, int n0, float strim)
{
    const float l0 = e->ps_lvl[0], l1 = e->ps_lvl[1], dry = e->ps_dry;
    dtj.n = n0; dtj.t = &e->detune_down; dtj.done = 0u;
    for (int k = 0; k < n0; ++k) {                       /* the ratios: fixed_pitch_sample's, worked out for the whole block */
        e->ps_r += (e->ps_rt - e->ps_r) * e->ps_glide;
        dtj.rr[k] = e->ps_r;
        if (e->ps_r != e->ps_rt) e->detune_down_ratio *= 2.0f - e->ps_r * e->detune_down_ratio;
        dtj.rd[k] = e->detune_down_ratio;
        dtj.in[k] = xb[k];
    }
    const int forked = px_wp4_fork(detune_lane_post, 0u);
    for (int k = 0; k < n0; ++k) {
        const float x = xb[k];
        td_set_ratio(&e->dt, dtj.rr[k]);
        float y = x * dry;
        if (l0 != 0.0f) y += td_sample(&e->dt, x) * l0; else td_park(&e->dt, x);
        xb[k] = y;
    }
    uint32_t fin = 0u;
    if (forked) { fin = px_wp4_join() < 0 ? dtj.done : (uint32_t)n0; if (fin > (uint32_t)n0) fin = (uint32_t)n0; }
    else { detune_lane_b(0u); fin = (uint32_t)n0; }
    for (int k = (int)fin; k < n0; ++k) { td_park(&e->detune_down, dtj.in[k]); dtj.out[k] = 0.0f; }   /* (the helper was lost: no lower voice for these samples) */
    for (int k = 0; k < n0; ++k) xb[k] = (xb[k] + dtj.out[k] * l1) * strim;
    e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
}
#endif
#if PX_RUNS
/* WHAMMY on the time-domain voice: feathered to the dry near unison, the anti-alias filter follows the larger of the ratio and its target (its own function: td_run's frame stays small) */
static void td_aa_track(px_engine *e, float r, float rt)   /* the shifter's anti-alias low-pass, for the higher of the current and target ratio */
{
    const float rm = r > rt ? r : rt;
    if (rm > 1.0f) { if (px_abs(rm - e->dt_rm) > 0.004f * rm) { td_lowpass(&e->dt, 0.45f / rm); e->dt_rm = rm; } }
    else if (e->dt_rm > 1.0f) { for (int k = 0; k < 5; ++k) e->dt.aab[k] = 0.0f; e->dt.aaz[0] = e->dt.aaz[1] = 0.0f; e->dt_rm = 1.0f; }
}
static __attribute__((noinline)) void td_whammy_run(px_engine *e, float *xb, int n0, float strim)
{
    PX_NEAR(e, dt);
    const float mm = e->psh.mix, rt = e->ps_rt, gl = e->ps_glide; float r = e->ps_r;
    float blend = e->ps_whammy_blend;
    td_aa_track(e, r, rt);
    for (int k = 0; k < n0; ++k) {
        r += (rt - r) * gl; td_set_ratio(&e->dt, r);
        const float x = xb[k], wet = td_sample(&e->dt, x);
        blend = whammy_blend(blend, r);
        xb[k] = whammy_mix(x, ((1.0f - mm) * x + mm * wet) * strim, blend);
    }
    e->ps_r = r; e->ps_whammy_blend = blend; e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
}
static __attribute__((noinline)) void td_bass_run(px_engine *e, float *xb, int n0, float strim)   /* BASS SIM: an octave down, then the bass */
{
    PX_NEAR(e, dt);
    td_set_ratio(&e->dt, e->ps_rt);
    for (int k = 0; k < n0; ++k) xb[k] = td_sample(&e->dt, xb[k]);
    e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
    bg_run(&e->bg, xb, n0, strim);
}
static __attribute__((noinline)) void td_run(px_engine *e, float *xb, int n0, float strim)   /* WP10: time-domain voice per sample; the dry is mixed in only if MIX < 100 */
{
    PX_NEAR(e, dt);
    const float mm = e->psh.mix, rt = e->ps_rt, gl = e->ps_glide; float r = e->ps_r;
    if (e->dt_type == PX_PIT_WHAMMY) { td_whammy_run(e, xb, n0, strim); return; }
    if (e->dt_type == PX_PIT_BASS) { td_bass_run(e, xb, n0, strim); return; }
    if (e->dt_type == PX_PIT_SMARTHARM) { sh_run(e, xb, n0, strim); return; }
    td_aa_track(e, r, rt);                               /* v115 */
#if PX_WP4_ERB
    if (e->dt_type == PX_PIT_DETUNE && px_wp4_on && px_wp4_fork && e->ps_lvl[1] != 0.0f && n0 <= PX_MAX_BLOCK) { detune_par(e, xb, n0, strim); return; }
#endif
    if (e->dt_type == PX_PIT_HARMONY2 || e->dt_type == PX_PIT_DETUNE) {
        for (int k = 0; k < n0; ++k) xb[k] = fixed_pitch_sample(e, xb[k]) * strim;
        e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
        return;
    }
    for (int k = 0; k < n0; ++k) {
        r += (rt - r) * gl; td_set_ratio(&e->dt, r);
        const float x = xb[k];
        if (mm == 0.0f) { td_park(&e->dt, x); xb[k] = x * strim; continue; }   /* v0.18: MIX 0 is the dry; the search waits */
        const float wet = td_sample(&e->dt, x);
        xb[k] = (x + (wet - x) * mm) * strim;
    }
    e->ps_r = r; e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
}
static __attribute__((noinline)) void pitch_run(px_engine *e, int type, float *xb, int n0, float strim)
{
    PX_NEAR(e, pog);
    if ((1u << type) & ((1u << PX_PIT_HARMONY2) | (1u << PX_PIT_DETUNE) | (1u << PX_PIT_PROPITCH) | (1u << PX_PIT_WHAMMY) | (1u << PX_PIT_BASS) | (1u << PX_PIT_SMARTHARM)))   /* one mask test: a chain of compares grew this frame by 8 bytes */
        { td_run(e, xb, n0, strim); return; }          /* WP10 (its own function: pitch_run's frame stays the default build's, the second core's stack has no room on the POLY OCTAVE path) */
    if (type == PX_PIT_LOWEST_HQ) {
#if PX_WP4_ERB
        static float lo_[PX_MAX_BLOCK];                /* 0.19.9: the bank's bands on two cores (bit-identical to the loop below; static: not on CPU1's 2.8 KB stack) */
        if (lw_octaves_par(e, &e->erb_pitch, xb, lo_, n0, e->ps_lvl[1], e->ps_lvl[0], e->erb_pitch_range)) {
            for (int k = 0; k < n0; ++k) xb[k] = lowest_shape(e, xb[k], lo_[k]) * strim;
            e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
            return;
        }
#endif
        for (int k = 0; k < n0; ++k) xb[k] = lowest_pitch_run(e, xb[k]) * strim;
        e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
        return;
    }
    if (type == PX_PIT_POLYOCT_HQ || type == PX_PIT_POG_HQ || type == PX_PIT_POLY2_HQ) {
        e->erb_pitch.pog_o2 = e->pog.on ? e->pog.o2 : 0.0f;   /* (the bank's idle reset clears it) */
#if PX_WP4_ERB
        static float eo[PX_MAX_BLOCK];                 /* the bank's output from both cores (static: not on CPU1's 2.8 KB stack) */
#endif
        if (e->pog.on && (e->pog.tr > 0.0f || e->pog.hx > 0.0f)) {           /* v98 POG OCTAVE HQ's onset path: at a pick, the input's top (over tr_fc) joins the
                                                          +1 for a few ms, the attack the bank's octave takes the edge off (no delay) */
            float lp = e->pog.tr_lp, fast = e->pog.tr_fast, slow = e->pog.tr_slow, g = e->pog.tr_g;
            const float k_ = e->pog.tr_k, ul = e->ps_lvl[1] * (1.0f / 3.02f), tl = e->pog.tr * ul, hl = e->pog.hx * ul;
            float hlp = e->pog.hx_lp, hlp2 = e->pog.hx_lp2;
#if PX_WP4_ERB
            const int par = px_wp4_on && erb_octaves_par(e, &e->erb_pitch, xb, eo, n0, e->ps_lvl[1], e->ps_lvl[0], e->erb_pitch_range);
#else
            const int par = 0; const float *const eo = xb;
#endif
            for (int k = 0; k < n0; ++k) {
                const float x = xb[k], a = px_abs(x);
                fast += (a - fast) * 0.05f; slow += (a - slow) * 0.0015f;   /* ~0.5 ms, ~15 ms */
                if (fast > 2.5f * slow + 1e-4f) g += (1.0f - g) * 0.25f; else g *= 0.9975f;   /* (rises in a few samples, ~9 ms down) */
                if (g < 1e-6f) g = 0.0f;
                lp += k_ * (x - lp);
                const float top = x - lp;              /* the input over tr_fc */
                float hx = 0.0f;
                if (hl != 0.0f) {                      /* its octave: |top| (twice its frequencies), high-passed twice (the rectifier's DC
                                                          and difference tones out) */
                    const float r = px_abs(bq_run(&e->pog.hx_in, top));   /* (band-limited first: fewer of the rectifier's harmonics fold back) */
                    hlp += k_ * (r - hlp); const float r1 = r - hlp;
                    hlp2 += k_ * (r1 - hlp2); hx = bq_run(&e->pog.hx_out, r1 - hlp2) * hl;
                }
                xb[k] = (x * e->ps_dry + (par ? eo[k] : erb_octaves(e, &e->erb_pitch, x, e->ps_lvl[1], e->ps_lvl[0], e->erb_pitch_range))
                         + top * g * tl + hx) * strim;
            }
            e->pog.hx_lp = hlp; e->pog.hx_lp2 = hlp2;
            e->pog.tr_lp = lp; e->pog.tr_fast = fast; e->pog.tr_slow = slow; e->pog.tr_g = g;
            e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
            return;
        }
#if PX_WP4_ERB
        if ((type == PX_PIT_POLYOCT_HQ || type == PX_PIT_POG_HQ) && px_wp4_on) {      /* WP4 design B: the bank's bands on two cores (bit-identical to the loop below) */
            if (erb_octaves_par(e, &e->erb_pitch, xb, eo, n0, e->ps_lvl[1], e->ps_lvl[0], e->erb_pitch_range)) {
                for (int k = 0; k < n0; ++k) xb[k] = (xb[k] * e->ps_dry + eo[k]) * strim;
                e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
                return;
            }
        }
#endif
        for (int k = 0; k < n0; ++k) {
            const float x = xb[k];
            xb[k] = (x * e->ps_dry + erb_octaves(e, &e->erb_pitch, x, e->ps_lvl[1], e->ps_lvl[0], e->erb_pitch_range)) * strim;
        }
        e->dn = ((n0 - 1) & 1) ? 1e-15f : -1e-15f;
        return;
    }
}
/* GATE, COMP */
static __attribute__((noinline)) void gate_run(px_engine *e, int on, float *xb, int n, float strim, const float *sg, const float *hf)
{
    float env = e->gate_env, g = e->gate_g;
    const float thr = e->gate_thr, rel = e->gate_rel;
    const float close = e->gate_close, step = e->gate_open_step;
    int open = e->gate_open; unsigned rem = e->gate_rem; const unsigned hold = e->gate_hold;
    if (on && e->suppressor.active)                   /* v98: the mode chosen once for the block */
        for (int k = 0; k < n; k++) xb[k] = (suppressor_sample(e, xb[k], sg[k], hf[k]) + ((k & 1) ? 1e-15f : -1e-15f)) * strim;
    else if (on && e->tg.active)
        for (int k = 0; k < n; k++) xb[k] = (xb[k] * sg[k] + ((k & 1) ? 1e-15f : -1e-15f)) * strim;
    else if (on && !px_type_retired(PX_B_GATE, e->cur.type[PX_B_GATE]))   /* (a reserved type: bypassed) */
        for (int k = 0; k < n; k++) {
            float x = xb[k];
            g = noise_gate_gain(x, &env, g, &open, &rem, hold, thr, close, step, rel);
            x *= g;
            x += (k & 1) ? 1e-15f : -1e-15f;
            xb[k] = x * strim;
        }
    else for (int k = 0; k < n; k++) xb[k] = (xb[k] + ((k & 1) ? 1e-15f : -1e-15f)) * strim;
    e->gate_env = env; e->gate_g = g; e->gate_open = open; e->gate_rem = rem;
    if (n > 0) e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f;
}
static __attribute__((noinline)) void comp_run(px_engine *e, int swell, float *xb, int n, float strim)
{
    float env = e->cmp_env;
    const float att = e->cmp_att, rel = e->cmp_rel, make = e->cmp_make;
    if (swell) {
        float slow = e->cmp_slow, sw = e->cmp_sw;
        const float slowk = e->cmp_slowk, thr = e->cmp_thr, rise = e->cmp_rise;
        int lw = e->cmp_lw, closing = e->cmp_closing;
        for (int k = 0; k < n; k++) {
            const float x = xb[k], a = px_abs(x), c = (a > env) ? att : rel;
            env = a + (env - a) * c;
            slow += (env - slow) * slowk;
            sw = swell_gain(sw, &closing, env > 1.5f * slow + thr, rise);
            e->cmp_la[lw] = x;
            lw = (lw + 1) & 127;
            xb[k] = e->cmp_la[lw] * sw * sw * make * strim;
        }
        e->cmp_slow = slow; e->cmp_sw = sw; e->cmp_lw = lw; e->cmp_closing = closing;
    } else {
        const float ck = e->cmp_k, mix = e->cmp_mix;
        for (int k = 0; k < n; k++) {
            float x = xb[k];
            const float a = px_abs(x), c = (a > env) ? att : rel;
            env = a + (env - a) * c;
            const float den = 1.0f + ck * env * 4.0f;    /* v98: >= 1: 1 / den without a division (slow on the pedal) */
            union { float f; uint32_t u; } r0 = { .f = den };
            r0.u = 0x7EF311C7u - r0.u;
            float r = r0.f;
            r *= 2.0f - den * r; r *= 2.0f - den * r; r *= 2.0f - den * r;   /* (three Newton steps: 1e-7) */
            const float y = x * make * r;
            x = x + (y - x) * mix;
            xb[k] = x * strim;
        }
    }
    e->cmp_env = env;
    if (n > 0) e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f;
}
#endif

static inline float env_wah_center(const px_fxs *s)
{
    /* More travel on quiet picks, with a gradual approach to the
     * upper limit for hotter pickups. */
    const float drive = s->env * s->c;
    return 250.0f + s->d * (drive / (1.0f + drive));
}

/* one sample of the SPECIAL FX family's sound t (an SFX type id) on state s (v99: SPECIAL FX, FILTER's wahs, SYNTH's SQUARE SYNTH; not BITCRUSHER) */
PX_AINL static inline float fx_tick(px_fxs *s, float sr, int ty, float x)
{
    switch (ty) {
    case PX_SFX_AUTOWAH: case PX_SFX_LFOWAH: {
        float t;
        if (ty == PX_SFX_AUTOWAH) {
            float a = px_abs(x);
            s->env += (a - s->env) * (a > s->env ? s->a : s->b);
            t = env_wah_center(s);
        } else {
            s->ph = wrap1(s->ph + s->inc);
            t = s->d + s->c * 0.5f * lfo_sin(s->ph);
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            t = 350.0f + t * t * 1900.0f;
        }
        float f = 2.0f * PI_F * t / sr;
        float hp = x - s->lo - s->qd * s->bp;
        s->bp += f * hp; s->lo += f * s->bp;
        x = s->bp * 1.6f + s->lo * 0.15f;
    } break;
    case PX_SFX_RING: {
        s->ph2 = wrap1(s->ph2 + s->d);
        s->ph = wrap1(s->ph + s->inc * (1.0f + s->c * lfo_sin(s->ph2)));
        float c = sin_hq(s->ph);
        x = x * (1.0f - s->mix) + x * c * s->mix * 1.4f;
    } break;
    case PX_SFX_SLICER: {
        s->ph = wrap1(s->ph + s->inc);
        int step = (int)(s->ph * 16.0f) & 15;
        float tg = ((s->pat >> (15 - step)) & 1) ? 1.0f : 1.0f - s->c;
        s->g += (tg - s->g) * s->a;
        if (s->g < 1e-6f) s->g = 0.0f;
        /* Bound the residual attenuation as live DEPTH approaches zero. */
        const float floor = 1.0f - 2.0f * s->c;
        x *= s->g > floor ? s->g : floor;
    } break;
    case PX_SFX_LOFI: {
        float y = bq_run(&s->f2, bq_run(&s->f1, x));
        /* Tame the wet branch without changing the drive into the clipper. */
        y = px_tanh(y * s->c) * (0.65f / (1.0f + s->c * 0.2f));
        x = x + (y - x) * s->mix;
    } break;
    default: break;                            /* (the square synth that was here belonged to retired SFX types, which never run: px_engine_part bypasses them) */
    }
    return x;
}

#include "px_runs.h"                              /* the effects that run over the block, one loop per type */

#include "px_tail.h"                              /* the chain's end on the second core */

/* OpenPocket Synth: one pass over the chain, block by block (part: PX_PART_ALL only). */
PX_HOT void px_engine_part(px_engine *e, const float *in, float *out, int n, int part)
{
    const uint32_t pi0 = px_clock ? px_clock() : 0u;   /* 0.11.0: the input stage's time, pf[PX_PF_IN] */
    if (e->gl_left > 0) tail_join();                   /* (a glide moves settings the tail reads) */
    px_tick(e);                                        /* v38: glides and fades move on, once a block */
    const px_preset_t *p = &e->run;                    /* v38: with the blocks still fading out */
    const float sr = e->sr;
    const int cmp_t = cmp_type(p->type[PX_B_COMP]);
    const int pit_t = (p->type[PX_B_PITCH] % PX_PIT_COUNT);
    const int sfx_t = p->type[PX_B_SFX] % PX_SFX_COUNT;
    const int mod_t = p->type[PX_B_MOD] % PX_MOD_COUNT;
    const int bst_t = p->type[PX_B_BST] % PX_BST_COUNT;
    const int drv_t = (p->type[PX_B_DRIVE] % PX_DRV_COUNT);
    const int flt_t = p->type[PX_B_FILTER] % PX_FLT_COUNT;
    const int syn_t = p->type[PX_B_SYN];               /* (a retired or unknown type is not run: px_syn_runs) */
    /* the blocks to run, in this preset's order (GATE always: it carries the anti-denormal offset) */
    uint8_t st[PX_NBLK + 3];                           /* (D3: 0xF0 + n marks a split / swap / merge of the parallel routing; 0xE0: only a shed block's gain) */
    static float pa[PX_NBLK + 3], pz[PX_NBLK + 3];     /* the gain after each: the shed blocks' that followed it (static: CPU1's stack is small) */
    float tr[PX_NBLK + 3];                             /* each block's level trim */
    int ns = 0;
    const int rt = p->rt_split && px_routing_ok(p, e->ord) ? p->rt_split : 0;
    const int rt_m = p->rt_merge;
    if (!rt) e->rt_g[0] = e->rt_g[1] = -1.0f;
    const int sfx_gone = px_type_retired(PX_B_SFX, sfx_t);
    int rt_n[4] = {0, 0, 0, 0};                        /* the blocks that run in each part (a branch with none is silent: see the merge) */
    for (int pass = 0; pass < (rt ? 4 : 1); pass++) {
    if (pass) { pa[ns] = pz[ns] = 1.0f; st[ns++] = (uint8_t)(0xF0 + pass - 1); }
    for (int i = 0; i < PX_NBLK; i++) {
        int b = e->ord[i];
        if (rt) {                                      /* pass 0: before the split; 1: branch A; 2: branch B; 3: after the merge */
            const int seg = i < rt ? 0 : i < rt_m ? (px_rt_branch_b(p, b) ? 2 : 1) : 3;
            if (seg != pass) continue;
        }
        if (b != PX_B_GATE && !p->on[b]) {
            if (e->sgn[b] != 1.0f || e->sgl[b] != 1.0f) {   /* shed: its gain goes on the block before it (so the tail's cut, px_tail.h, stays where it is) */
                if (!ns || (st[ns - 1] >= 0xF0 && st[ns - 1] != TAIL_MERGE)) { st[ns] = 0xE0; tr[ns] = pa[ns] = pz[ns] = 1.0f; ns++; }
                pa[ns - 1] *= e->sgl[b]; pz[ns - 1] *= e->sgn[b]; e->sgl[b] = e->sgn[b];
            }
            continue;
        }
        if (b == PX_B_SYN && !px_syn_runs(syn_t)) continue;   /* Synth2: a retired SYNTH type is bypassed (docs/research/synth2/SYNTH2-PLAN.md) */
        if (b == PX_B_PITCH && pit_t == PX_PIT_DROP) continue;
        if (b == PX_B_DRIVE && px_type_retired(b, drv_t)) continue;   /* CONTINUUM: a stored one is bypassed */
        if (b == PX_B_SFX && sfx_gone) continue;   /* APPLAUSE was removed, and v75 moved three pedals to BST: a stored one is bypassed, its settings kept */
        tr[ns] = e->btr[b]; pa[ns] = pz[ns] = 1.0f; e->sgl[b] = e->sgn[b];
        if (b == PX_B_MOD && e->mod_mix < 0.5f &&
            (mod_t == PX_MOD_CHORUS || mod_t == PX_MOD_DIMENSION ||
             mod_t == PX_MOD_FLANGER || mod_t == PX_MOD_UNIVIBE))
            tr[ns] = 1.0f + 2.0f * e->mod_mix * (tr[ns] - 1.0f);
        /* Parallel compressors reach their calibrated trim at the stock MIX 50. */
        if (b == PX_B_COMP && (cmp_t == PX_CMP_STUDIO || cmp_t == PX_CMP_OPTO) && e->cmp_mix < 0.5f)
            tr[ns] = 1.0f + 2.0f * e->cmp_mix * (tr[ns] - 1.0f);
        if (b == PX_B_PITCH && pit_t == PX_PIT_WHAMMY && e->ps_lvl[0] < 0.5f)
            tr[ns] = 1.0f + 2.0f * e->ps_lvl[0] * (tr[ns] - 1.0f);
        if (b == PX_B_PITCH && (pit_t == PX_PIT_HARMONY2 || pit_t == PX_PIT_SMARTHARM) && e->ps_lvl[0] < 0.55f)
            tr[ns] = 1.0f + (e->ps_lvl[0] / 0.55f) * (tr[ns] - 1.0f);
        if (b == PX_B_PITCH && pit_t == PX_PIT_DETUNE && e->ps_lvl[0] < 0.30f)
            tr[ns] = 1.0f + (e->ps_lvl[0] / 0.30f) * (tr[ns] - 1.0f);
        if (b == PX_B_SFX) {
            const float wet = sfx_t == PX_SFX_SLICER ? e->sfx.c
                : (sfx_t == PX_SFX_RING || sfx_t == PX_SFX_CRUSH) ? e->sfx.mix : 1.0f;
            if (wet < 0.5f) tr[ns] = 1.0f + 2.0f * wet * (tr[ns] - 1.0f);
            if (sfx_t == PX_SFX_LOFI && e->sfx.mix < 0.25f)   /* v112: LO-FI reaches its trim at the stock MIX 25, and is exactly dry at 0 */
                tr[ns] = 1.0f + 4.0f * e->sfx.mix * (tr[ns] - 1.0f);
        }
        st[ns++] = (uint8_t)b;
        rt_n[pass]++;
    }
    }
    const float pg = e->patch_g;
    (void)part;
    {
    /* v37: block by block over the n samples (each block's state stays in registers through its loop; the order of
     * each sample's operations is unchanged, so the output is the same as sample by sample) */
    float xb[PX_MAX_BLOCK], sg[PX_MAX_BLOCK], hf[PX_MAX_BLOCK];
    {
    float dn = e->dn, x1 = e->dc_x1, y1 = e->dc_y1;
    for (int k = 0; k < n; k++) {
        dn = (k & 1) ? 1e-15f : -1e-15f;               /* anti-denormal (-300 dB): digital silence never decays */
        const float x = in[k] + dn, y = x - x1 + 0.9995f * y1;
        x1 = x; y1 = y; xb[k] = y;
    }
    e->dn = dn; e->dc_x1 = x1; e->dc_y1 = y1;
    }
    if (e->g_hp_on) bq_block(&e->g_hp, xb, n);         /* v75: the global input high-pass */
    hum_input(e, xb, n);
    static float lvin[PX_MAX_BLOCK];                   /* v107: the guitar as the leveller hears it (static: CPU1's stack is small) */
    if (e->lv_ms) for (int k = 0; k < n; k++) lvin[k] = xb[k];
    tr_block(e, xb, n);                                /* the training listens (nothing unless it runs) */
    if (mo_floor > 0.0f && p->on[PX_B_SYN] && syn_t == PX_SYN_MONO) { float f = mo_in; for (int k = 0; k < n; k++) f += (px_abs(xb[k]) - f) * 0.0224f; mo_in = f; }   /* 0.27 SYNTH NOISE (px_mono.h) */
    if (e->suppressor.active && p->on[PX_B_GATE]) suppressor_detect_block(e, xb, n, sg, hf);
    if (e->tg.active && p->on[PX_B_GATE]) tg_detect(e, xb, n, sg);
    if (p->valve_on || e->triode.mix > 0.0f) triode_block(e, xb, n);
    if (px_clock) e->pf[PX_PF_IN] += px_clock() - pi0;
    static float xs[PX_MAX_BLOCK];                     /* D3: the other branch (static: CPU1's stack is small) */
    uint32_t over = 0;                                 /* the steps the second core may take: the chain's end, each path's and the merge with it (px_tail.h) */
    int nt = 0;
    tail_item it[TAIL_N];
#if PX_WP4_ERB
    int rig = 0;
    for (int s = ns - 1, in = 1; s >= 0; s--) {
        if (st[s] == TAIL_MERGE) { if (!in) break; }   /* (then path B's end) */
        else if (st[s] == 0xF1) { in = 1; continue; }  /* (path A's) */
        else if (st[s] == 0xF0) break;
        else if (st[s] == 0xE0 || !tail_kind(st[s])) in = 0;
        else if (in) rig |= st[s] >= PX_B_AMP;
        if (in) over |= 1u << s;
    }
    const int want = px_tail_on && rig && n == PX_MAX_BLOCK;
    const int here = !want && tp.st != TP_ON;          /* the whole chain on this core */
    if (here) { over = 0; tp.st = TP_OFF; }
    for (int s = 0; s < ns; s++) if (!(over >> s & 1u) && st[s] < 0xE0 && (tp.mask >> st[s] & 1u)) { tail_join(); break; }   /* (it was the tail's until now) */
    /* a NAM on one path plays a block late (px_rig.h nam_pipe): the other path, one with blocks, as late */
    static uint8_t lagged;
    int lag = 0;
    if (rt && px_nam_lp_on && n == PX_MAX_BLOCK && p->on[PX_B_AMP] && e->amp_nam && rt_n[1] && rt_n[2])
        for (int i = rt; i < rt_m; i++) if (e->ord[i] == PX_B_AMP) lag = px_rt_branch_b(p, PX_B_AMP) ? 1 : 2;
    if (!lag) lagged = 0;
#endif
    int on_a = 0;
    for (int s = 0; s < ns; s++) {
        const int sblk = st[s];
        if (sblk == 0xE0) { sg_ramp(xb, n, pa[s], pz[s]); continue; }
        if (sblk < 0xE0 && tail_kind(sblk)) {
            const float fa = e->bfa[sblk], fz = e->bf[sblk];
            tail_item t = { (uint8_t)sblk, (uint8_t)(sblk == PX_B_MOD ? mod_t : 0), (uint8_t)(fa < 1.0f || fz < 1.0f ? 1 + (e->fresh >> sblk & 1) : 0), (uint8_t)on_a, tr[s], fa, fz, e->sgn[sblk], pa[s], pz[s] };
            if (over >> s & 1u) { it[nt++] = t; continue; }
            tail_one(e, &t, xb, n);
            e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f;
            continue;
        }
        if (sblk >= 0xF0) {                            /* the parallel routing */
            if (sblk == 0xF0) { on_a = 1; for (int k = 0; k < n; k++) xs[k] = xb[k]; }   /* split: branch A starts from the signal */
            else if (sblk == 0xF1) { on_a = 0; for (int k = 0; k < n; k++) { const float t = xb[k]; xb[k] = xs[k]; xs[k] = t; } }   /* A is parked; B starts from the signal */
            else {                                     /* merge: A and B, each at its level (ramped over the block) */
                /* an empty branch is silent, not the dry signal: with everything on A (or on B) the sound is the serial chain's. Both empty: the dry signal once, as without routing */
                const int none = rt_n[1] == 0 && rt_n[2] == 0;
                const float ta = none ? 1.0f : px_rt_gain(p->rt_ga) * (rt_n[1] == 0 || (e->rt_mute & 1u) ? 0.0f : 1.0f), tb = none ? 0.0f : px_rt_gain(p->rt_gb) * (rt_n[2] == 0 || (e->rt_mute & 2u) ? 0.0f : 1.0f);
                const float ga = e->rt_g[0] < 0.0f ? ta : e->rt_g[0], gb = e->rt_g[1] < 0.0f ? tb : e->rt_g[1];
                const tail_item m = { TAIL_MERGE, 0, 0, 0, tb, ga, gb, ta, pa[s], pz[s] };
#if PX_WP4_ERB
                if (lag) {
                    float *const o = lag == 1 ? xs : xb;
                    for (int k = 0; k < n; k++) { const float x = o[k]; o[k] = lagged ? tp_a[k] : 0.0f; tp_a[k] = x; }
                    lagged = 1;
                }
#endif
                if (over >> s & 1u) it[nt++] = m; else rt_mix(e, &m, xb, xs, n);
                e->rt_g[0] = ta; e->rt_g[1] = tb;
            }
            continue;
        }
        const float strim = tr[s];
        /* v38: a block fading in or out: its output mixed with its input, the mix ramped over the block */
        const uint32_t pt0 = px_clock ? px_clock() : 0u;   /* v38: each block's time (px_clock: the firmware's) */
        const float fa = e->bfa[sblk], fz = e->bf[sblk];
        const int fading = p->on[sblk] && (fa < 1.0f || fz < 1.0f);   /* (GATE runs off too: not a fade) */
        static float dryb[PX_MAX_BLOCK];               /* (static: CPU1's stack is small, and tail_one has one of its own) */
        if (fading) { const float dg = e->sgn[sblk]; for (int k = 0; k < n; k++) dryb[k] = xb[k] * dg; }
        if (fading && (e->fresh >> sblk & 1)) sg_ramp(xb, n, FRESH_K * fa, FRESH_K * fz);
        const float se = sg_en(xb, n);
        /* v40.4: the blocks that run over the block pass by pass (above); the others sample by sample, below */
        if (sblk == PX_B_SYN && syn_t == PX_SYN_HAMMOND2) { organ_run(e, xb, n, strim); goto faded; }
        if (sblk == PX_B_SYN && px_syn_bs(syn_t)) { bs_run(e, syn_t, xb, n, strim); goto faded; }
        if (sblk == PX_B_DRIVE && rig_drive(drv_t)) { rig_run(e, sblk, xb, n, strim); e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f; goto faded; }
        if (sblk == PX_B_DRIVE && drv_t >= PX_DRV_RODENT) {
            if (drv_t == PX_DRV_RODENT) rod_run(&e->ported.rod, e->os_drv, xb, n, e->drv_os, strim);
            else if (drv_t == PX_DRV_MUFF) muff_run(&e->ported.muff, e->os_drv, xb, n, e->drv_os, strim);
            else if (drv_t == PX_DRV_CRUNCH) cr_run(&e->ported.cr, e->os_drv, xb, n, e->drv_os, strim);
            else mon_run(&e->ported.mon, e->os_drv, xb, n, e->drv_os, strim);
            e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f; goto faded; }
        if (sblk == PX_B_DRIVE && drv_t == PX_DRV_FUZZFACE) {
            fz_vol(e, xb, n);
            fl_run(&e->fl, e->os_drv, xb, n, strim);
            if (e->fft_a != 0.0f) for (int k = 0; k < n; k++) { const float x = xb[k]; e->fft_lp += e->fft_k * (x - e->fft_lp); xb[k] = x + e->fft_a * (x - e->fft_lp); }   /* TONE: treble off, never on */
            e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f; goto faded; }   /* v107: over the block */
        if (sblk == PX_B_DRIVE && drv_t == PX_DRV_OCTFUZZ) {   /* v99 (was SYNTH): the octaves on its own bank, the Fuzz Face clipper, tone, level */
#if PX_WP4_ERB
            static float eo[PX_MAX_BLOCK];             /* v107: the bank's bands on two cores (bit-identical to the loop below; static: not on CPU1's 2.8 KB stack) */
            if (eo_octaves_par(&e->ofz.erb, xb, eo, n, e->ofz.lvl[0], e->ofz.lvl[1], ERB_FULL))
                for (int k = 0; k < n; ++k) xb[k] = xb[k] + eo[k];
            else
#endif
            for (int k = 0; k < n; ++k) {
                const float x = xb[k];
                xb[k] = x + erb_octaves(e, &e->ofz.erb, x, e->ofz.lvl[0], e->ofz.lvl[1], ERB_FULL);
            }
            fz_vol(e, xb, n);
            drive_buffer(&e->ofz.fuzz, e->ofz.os, xb, n, PX_OFZ_OS);
            for (int k = 0; k < n; ++k) {
                const float x = xb[k];
                e->ofz.lp += e->ofz.lpk * (x - e->ofz.lp);
                xb[k] = (x + e->ofz.tone * (x - e->ofz.lp)) * e->ofz.out * strim;
            }
            goto faded;
        }
#if PX_RUNS
        if (sblk == PX_B_PITCH && p->on[PX_B_PITCH] && pit_t != PX_PIT_OCTAVER) {
            pitch_run(e, pit_t, xb, n, strim);
            goto faded;
        }
        if (sblk == PX_B_GATE) { gate_run(e, p->on[PX_B_GATE], xb, n, strim, sg, hf); goto faded; }
        if (sblk == PX_B_COMP && p->on[PX_B_COMP]) { comp_run(e, cmp_t == PX_CMP_SWELL, xb, n, strim); goto faded; }
#endif
        e->dn = ((n - 1) & 1) ? 1e-15f : -1e-15f;
        switch (sblk) {                                /* one loop per type, decided once a block (engine/px_runs.h) */
        case PX_B_SFX: sfx_run(e, sfx_t, xb, n, strim); goto faded;
        case PX_B_FILTER: flt_run(e, flt_t, xb, n, strim); goto faded;   /* v99 */
        case PX_B_DRIVE: ad_run(&e->ad, xb, n, strim); goto faded;   /* v99 ACOUSTIC DRIVE (the other types: above) */
        case PX_B_SYN: mo_run(&e->mono, &e->classic, sr, xb, n, strim); goto faded;   /* MONO SYNTH (the other types: above) */
        case PX_B_BST: bst_run(e, bst_t, xb, n, strim); goto faded;
        case PX_B_PITCH: if (pit_t == PX_PIT_OCTAVER) { octaver_run(e, xb, n, strim); goto faded; } break;
        default: break;
        }
#if !PX_RUNS                                           /* (with the runs: gate_run, comp_run, pitch_run and the EQ over the block, above) */
        for (int k = 0; k < n; k++) {
        e->dn = (k & 1) ? 1e-15f : -1e-15f;
        float x = xb[k];
        switch (sblk) {
        case PX_B_GATE:
            /* ---- gate ---- */
            if (p->on[PX_B_GATE] && e->suppressor.active) x = suppressor_sample(e, x, sg[k], hf[k]);
            else if (p->on[PX_B_GATE] && e->tg.active) x *= sg[k];
            else if (p->on[PX_B_GATE]) {
                e->gate_g = noise_gate_gain(x, &e->gate_env, e->gate_g, &e->gate_open, &e->gate_rem, e->gate_hold,
                    e->gate_thr, e->gate_close, e->gate_open_step, e->gate_rel);
                x *= e->gate_g;
            }
            x += e->dn;
        break;
        case PX_B_COMP:
            /* ---- compressor ---- */
            if (p->on[PX_B_COMP]) {
                float a = px_abs(x);
                float c = (a > e->cmp_env) ? e->cmp_att : e->cmp_rel;
                e->cmp_env = a + (e->cmp_env - a) * c;
                if (cmp_t == PX_CMP_SWELL) {
                    e->cmp_slow += (e->cmp_env - e->cmp_slow) * e->cmp_slowk;
                    e->cmp_sw = swell_gain(e->cmp_sw, &e->cmp_closing,
                        e->cmp_env > 1.5f * e->cmp_slow + e->cmp_thr, e->cmp_rise);
                    /* v36: the gain acts 2.9 ms late (look-ahead): the attack is caught before it is heard */
                    e->cmp_la[e->cmp_lw] = x;
                    e->cmp_lw = (e->cmp_lw + 1) & 127;
                    x = e->cmp_la[e->cmp_lw] * e->cmp_sw * e->cmp_sw * e->cmp_make;
                } else {
                    float y = x * e->cmp_make / (1.0f + e->cmp_k * e->cmp_env * 4.0f);
                    x = x + (y - x) * e->cmp_mix;
                }
            }
        break;
        case PX_B_PITCH:
            /* ---- pitch ---- */
            if (p->on[PX_B_PITCH]) {
                if (pit_t == PX_PIT_LOWEST_HQ) {
                    x = lowest_pitch_run(e, x);
                    break;
                }
                if (pit_t == PX_PIT_POLYOCT_HQ || pit_t == PX_PIT_POG_HQ || pit_t == PX_PIT_POLY2_HQ) {
                    x = x * e->ps_dry + erb_octaves(e, &e->erb_pitch, x, e->ps_lvl[1], e->ps_lvl[0], e->erb_pitch_range);
                    break;
                }
                if (pit_t == PX_PIT_BASS) { td_set_ratio(&e->dt, e->ps_rt); xb[k] = td_sample(&e->dt, x); bg_run(&e->bg, xb + k, 1, strim); continue; }
                if (pit_t == PX_PIT_SMARTHARM) { xb[k] = x; sh_run(e, xb + k, 1, strim); continue; }
                if (pit_t == PX_PIT_PROPITCH || pit_t == PX_PIT_WHAMMY) {   /* WP10 (the Bluetooth image's sample path; the runs: pitch_run) */
                    e->ps_r += (e->ps_rt - e->ps_r) * e->ps_glide; td_set_ratio(&e->dt, e->ps_r);
                    if (pit_t == PX_PIT_WHAMMY) {
                        const float wet = td_sample(&e->dt, x), blend = whammy_blend(e->ps_whammy_blend, e->ps_r); e->ps_whammy_blend = blend;
                        x = whammy_mix(x, ((1.0f - e->psh.mix) * x + e->psh.mix * wet) * strim, blend);
                        xb[k] = x; continue;           /* (strim is applied: not again after the switch) */
                    }
                    if (e->psh.mix == 0.0f) td_park(&e->dt, x); else x = (x + (td_sample(&e->dt, x) - x) * e->psh.mix) * strim;
                    if (e->psh.mix == 0.0f) x *= strim;
                    xb[k] = x; continue;
                }
                if (pit_t == PX_PIT_HARMONY2 || pit_t == PX_PIT_DETUNE)
                    x = fixed_pitch_sample(e, x);
            }
        break;
        default: break;
        }
        xb[k] = x * strim;
        }
#endif
    faded:
        if (fading) {
            const float dg = (fz - fa) / (float)n;
            float g = fa;
            for (int k = 0; k < n; k++) { g += dg; xb[k] = dryb[k] + (xb[k] - dryb[k]) * g; }
        } else sg_put(e->sge[sblk], se, sg_en(xb, n), n);
        if (pa[s] != 1.0f || pz[s] != 1.0f) sg_ramp(xb, n, pa[s], pz[s]);
        if (px_clock) { const uint32_t d = px_clock() - pt0; e->pf[sblk] += d; e->pfs[sblk] += ((float)d - e->pfs[sblk]) * 0.0625f; }
    }
#if PX_WP4_ERB
    if (!here) tail_run(e, it, nt, xb, xs, n, want);
    else if (rig && n == PX_MAX_BLOCK) { memcpy(tp_b, xb, sizeof tp_b); tp.st = TP_FIRST; }   /* (kept: the hand-over can begin with the next block) */
#endif
    const uint32_t po0 = px_clock ? px_clock() : 0u;   /* 0.11.0: the output stage's time, pf[PX_PF_OUT] */
    if (e->lv_ms) lv_measure(e, lvin, xb, n);          /* v107: the leveller, before the global EQ (the room's, the player's) */
    const int lm_on = e->lm_tr && e->lm_n < (uint32_t)(LV_HOLD * e->sr) && (e->glob.ir || e->glob.rv || e->g_eq_n);
    float lm_a = 0.0f;
    if (lm_on) for (int k = 0; k < n; k++) lm_a += xb[k] * xb[k];
#if PX_PA
    if (e->glob.ir) pa_ir_run(&e->pa_ir, xb, n);       /* the PA output: the cabinet IR, then the room (engine/px_pa.h) */
    if (e->glob.rv) pa_rv_run(&e->pa_rv, xb, n);
#endif
    if (e->g_eq_n) {                                   /* v75: the global output EQ (the bands at 0 dB left out, RANKED-UPDATES 02) */
        px_bq *act[5];
        const int na = eq_active(e->g_eq, e->g_eq_hold, 5, act);
        bq_chainp(act, na, xb, n);
        eq_hold_tick(e->g_eq, e->g_eq_hold, 5, n);
    }
    if (lm_on && lm_a > LV_FLOOR * (float)n) {         /* the trained limiter: what the cab, the room and the EQ do to the level, over the first seconds of playing */
        e->lm_ea += lm_a; e->lm_n += (uint32_t)n;
        for (int k = 0; k < n; k++) e->lm_eb += xb[k] * xb[k];
        if (e->lm_n >= (uint32_t)(LV_FIRST * e->sr)) e->lm_post = sqrtf(e->lm_eb / e->lm_ea);
    }
    float lim_c = e->g_lim_c;
    if (e->lm_tr && e->lv_meas > 0.0f) {               /* TRAINED: the normal peak through this sound (the player's own gain and the patch volume with it), and the headroom */
        const float c = e->lm_base * e->lv_crest * pg * e->lm_post * (e->lv_on ? e->lv_gt : 1.0f) / e->lv_meas;
        if (c < lim_c) lim_c = c;
    }
    float x1 = e->odc_x1, y1 = e->odc_y1, lv_g = e->lv_g, lim_g = e->g_lim_g;   /* (in registers through the loop) */
    const float lv_gt = e->lv_gt, lv_k = e->lv_k; const int lv_on = e->lv_on;
    { const float g = lv_on ? pg * lv_g : pg; sg_put(e->sgb, sg_en(in, n), sg_en(xb, n) * g * g, n); }
    for (int k = 0; k < n; k++) {
        float x = xb[k];
        { float y = x - x1 + 0.9990f * y1; x1 = x; y1 = y; x = y; }
        x *= pg;
        if (lv_on) { lv_g += (lv_gt - lv_g) * lv_k; x *= lv_g; }   /* v107: the leveller's correction */
        if (lim_c > 0.0f) {                             /* v75: the global limiter: the gain falls to the ceiling at once (a third of the way a sample) and comes back with a time constant of ~57 ms at 44.1 kHz (0.0004 a sample; the old text said 2 ms) */
            const float a = px_abs(x), tg = a > lim_c ? lim_c / a : 1.0f;
            lim_g += (tg - lim_g) * (tg < lim_g ? 0.35f : 0.0004f);
            x *= lim_g;
        }
        {   /* v36: soft limiter instead of a hard clip: transparent up to 0.8, then rounds off smoothly to 1.2 (above full scale on purpose:
             * the firmware's soft knee, px_knee.h, takes the output the rest of the way and stays below 1.0; v115 review) */
            float a = px_abs(x);
            if (a > 0.8f) { float y = 0.8f + 0.4f * px_tanh((a - 0.8f) * 2.5f); x = x > 0.0f ? y : -y; }
        }
        out[k] = x;
    }
    e->odc_x1 = x1; e->odc_y1 = y1; e->lv_g = lv_g; e->g_lim_g = lim_g;
    if (px_clock) e->pf[PX_PF_OUT] += px_clock() - po0;
    }
}
void px_engine_process(px_engine *e, const float *in, float *out, int n) { px_engine_part(e, in, out, n, PX_PART_ALL); }
#if PX_WP4_ERB
/* WP4 design B: does this block's chain have a bank the two cores can share (POLY OCTAVE / POLYOCT HQ, playing, no ineligible voice)? The firmware then runs the engine on CPU0 */
int px_engine_wp4_wants(const px_engine *e)
{
    const px_preset_t *p = &e->run;
    if (p->on[PX_B_AMP] && e->amp_nam && px_nam_m.ready && pxn_dual()) return 1;   /* the network, frame by frame on both cores (px_nam.c) */
    if (p->on[PX_B_SYN] && (px_syn_bs(p->type[PX_B_SYN]) || p->type[PX_B_SYN] == PX_SYN_HAMMOND2) && bs_l_eligible(e)) return 1;   /* v107: a bank synth's bank (px_banksyn.h) */
    if (p->on[PX_B_DRIVE] && p->type[PX_B_DRIVE] % PX_DRV_COUNT == PX_DRV_OCTFUZZ && eo_l_eligible(&e->ofz.erb, e->ofz.lvl[0], e->ofz.lvl[1])) return 1;   /* v107: OCT FUZZ's bank */
    const int pt = (p->type[PX_B_PITCH] % PX_PIT_COUNT);
    if (PX_RUNS && p->on[PX_B_PITCH] && pt == PX_PIT_DETUNE && e->dt_on && e->dt_type == PX_PIT_DETUNE && e->ps_lvl[1] != 0.0f) return 1;   /* 0.18.0: DETUNE's lower voice on the second core (detune_par) */
    if (p->on[PX_B_PITCH] && pt == PX_PIT_SMARTHARM) return 1;   /* 0.19.9: SMART HARMONY's tracker (px_sharm.h, px_mono.h mo_par_begin) */
    if (p->on[PX_B_SFX] && p->type[PX_B_SFX] == PX_SFX_FEEDBACK) return 1;   /* 0.19.9: FEEDBACK's tracker (px_feedback.h) */
    if (p->on[PX_B_SYN] && p->type[PX_B_SYN] == PX_SYN_MONO) return 1;   /* 0.19.9: MONO SYNTH's tracker (px_mono.h mo_run_par) */
    if (p->on[PX_B_PITCH] && pt == PX_PIT_LOWEST_HQ) return lw_l_eligible(e, &e->erb_pitch, e->ps_lvl[1], e->ps_lvl[0]);   /* 0.19.9: LOWEST OCTAVE HQ's bank */
    if (!p->on[PX_B_PITCH] || (pt != PX_PIT_POLYOCT_HQ && pt != PX_PIT_POG_HQ)) return 0;   /* (POG OCTAVE HQ after v0.11.0) */
    return erb_l_eligible(e, &e->erb_pitch, e->ps_lvl[1], e->ps_lvl[0]);
}
#endif
