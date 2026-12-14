/* SPDX-License-Identifier: GPL-3.0-only
 * The PA output (global settings: px_global_t ir, rv, rv_mix, rv_dec, rv_tone): for playing straight into a PA or a desk.
 * After the chain and the leveller's measurement, before the global EQ and the limiters:
 *   CAB IR   one cabinet impulse response (engine/px_pa_ir.h, tools/mk_pa_ir.py), a direct FIR of PA_IR_N taps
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

typedef struct {
    float h[PA_IR_N_MAX];                               /* PA_IR copied to RAM when the IR is switched on (no flash reads in the audio path) */
    float x[2 * PA_IR_N_MAX];                               /* the IR's input, written twice so a run of PA_IR_N is always contiguous */
    int p;
} pa_ir_t;
typedef struct {
    float d[PA_RV_TOT];
    float ap[PA_AP_TOT];
    int pos[8], apos[4];
    float g[8], lp[8], damp, wet;
} pa_rv_t;

