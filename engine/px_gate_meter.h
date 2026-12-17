/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX engine: what the GATE block hears, for the bar the web editor draws under THRESH (firmware/px_editor.h LEVEL). It only reads the engine:
 * nothing here changes its state, its size or the sound. The level is the one the running gate compares with THRESH, on THRESH's own scale. */
#pragma once
#include "px_dsp.h"
#include <math.h>

/* the gate's level now (linear, full scale 1), or -1 while no gate runs; *open: it lets the sound through */
static inline float px_gate_level(const px_engine *e, int *open)
{
    const int t = e->cur.type[PX_B_GATE];
    *open = 0;
    if (!e->cur.on[PX_B_GATE] || t == PX_GATE_X_NR || t == PX_GATE_X_SUPPRESSOR) return -1.0f;
    if (t == PX_GATE_SUPPRESSOR) { *open = e->suppressor.open || e->suppressor.disabled; return e->suppressor.peak; }
    if (t == PX_GATE_TIGHT) {
        float l = e->tg.p0 > e->tg.p1 ? e->tg.p0 : e->tg.p1;
        if (e->tg.p2 > l) l = e->tg.p2;
        *open = e->tg.open || e->tg.off;
        return l;
    }
    *open = e->gate_open;
    return e->gate_env;
}
/* a level as a THRESH setting of gate type t, in half steps: 0..200 (THRESH 0..100). The scales are rc_dyn's and tg_setup's: -80 dB + 60 or 52 dB */
static inline uint32_t px_gate_units(int t, float level)
{
    if (!(level > 1.0e-4f)) return 0;                  /* (-80 dB, and a NaN) */
    const float v = (8.685889638f * logf(level) + 80.0f) * (200.0f / (t == PX_GATE_NORMAL ? 60.0f : 52.0f)) + 0.5f;
    return v > 200.0f ? 200u : (uint32_t)v;
}
