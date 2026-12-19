/* SPDX-License-Identifier: GPL-3.0-only
 * The PA output (global settings: px_global_t ir, rv, rv_mix, rv_dec, rv_tone): for playing straight into a PA or a desk.
 * After the chain and the leveller's measurement, before the global EQ and the limiters:
 *   CAB IR   one cabinet impulse response (engine/px_pa_ir.h, tools/mk_pa_ir.py), PA_IR_N taps by FFT convolution, PA_B samples late
 *   ROOM     a small room: four series all-passes, then an 8-line feedback delay network (Hadamard), a one-pole
 *            damping filter in each line; Dry stays at full level, the
 *            room is added on top (MIX). DECAY sets the RT60 (0.25 .. 2.5 s), TONE the damping (1.5 .. 9 kHz).
 * Both off: nothing runs (the engine as it was). The state types here (px_dsp.h), the processing in px_pa_run.h (px_dsp.c). */
#pragma once
#include <stdint.h>
#define PA_IR_N_MAX 512                                 /* the IR's taps (engine/px_pa_ir.h's PA_IR_N, checked there) */

#define PA_RV_TOT 7248                                  /* the eight lines' lengths, summed */
#define PA_AP_TOT 858                                   /* the four all-passes' */
static const int16_t PA_RV_LEN[8] = {601, 691, 773, 863, 947, 1031, 1129, 1213};   /* 13.6 .. 27.5 ms at 44.1 kHz */
static const int16_t PA_AP_LEN[4] = {113, 167, 241, 337};

/* the IR by uniformly partitioned FFT convolution (overlap-save): blocks of PA_B samples, PA_K partitions, a complex FFT of
 * PA_M points; the output is PA_B samples late (1.45 ms) */
#define PA_B 64
#define PA_M 128
#define PA_K (PA_IR_N_MAX / PA_B)
#define PA_NB (PA_M / 2 + 1)                            /* the bins kept (the input is real) */
typedef struct {
    float hr[PA_K][PA_NB], hi[PA_K][PA_NB];             /* each partition's spectrum */
    float xr[PA_K][PA_NB], xi[PA_K][PA_NB];             /* the last PA_K input blocks' spectra (a ring, xk the newest) */
    float tw_c[PA_M / 2], tw_s[PA_M / 2];
    uint8_t rev[PA_M / 2];
    float in[PA_M];                                     /* the previous block and the one being filled */
    float out[PA_B];                                    /* the block being played */
    /* scratch for one block, here and not on the stack (the second core's is about 2.8 KB) */
    float fr[PA_M / 2], fi[PA_M / 2], yr[PA_NB], yi[PA_NB], y[PA_M];
    int fill, xk;
    int hw;                                             /* 0.11.0: the whole block on the chip's FFT unit (px_hw_cab128): 0 its IR
                                                         * not loaded yet, 1 in use, 2 refused (the FFT hooks or C run) */
} pa_ir_t;
typedef struct {
    float d[PA_RV_TOT];
    float ap[PA_AP_TOT];
    int pos[8], apos[4];
    float g[8], lp[8], damp, wet;
    int quiet;                                          /* v0.18: samples of silence at MIX 0 (the room is emptied, then not run, after PA_RV_IDLE) */
} pa_rv_t;
#define PA_RV_IDLE 192000                               /* 4 s: the longest decay (2.5 s for -60 dB) is then below -96 dB */

