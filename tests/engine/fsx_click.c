/* SPDX-License-Identifier: GPL-3.0-only
 * A footswitch can move any setting from end to end at once (firmware/px_fsx.h). Every setting of every type, Valve and the patch volume, and every block on / off,
 * switched there and back while a 110 Hz tone plays: the sharpest corner (the second difference) in the 58 ms after the switch against the steady sound's.
 * The limit is loose on purpose: a gain that moves in 23 ms, a filter that jumps or another waveform all have corners; a level that jumps has 50 and more.
 *   cc -O2 -Iengine tests/engine/fsx_click.c engine/px_dsp.c firmware/px_math.c -lm -o build/fsx_click && build/fsx_click */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "px_dsp.h"

static px_engine e;
static unsigned at;
static float h1, h2;
static float corner(int blocks)
{
    float x[64], y[64], m = 0.0f;
    for (int b = 0; b < blocks; b++) {
        for (int i = 0; i < 64; i++, at++) x[i] = 0.12f * sinf(2.0f * 3.14159265f * 110.0f * (float)(at % 44100u) / 44100.0f);
        px_engine_process(&e, x, y, 64);
        for (int i = 0; i < 64; i++) { const float d = fabsf(y[i] - 2.0f * h1 + h2); if (!(d <= m)) m = d; h2 = h1; h1 = y[i]; }
    }
    return m;
}
int main(void)
{
    int bad = 0, n = 0;
    for (int b = 0; b <= PX_NBLK; b++) for (int t = 0; t < (b < PX_NBLK ? px_ntypes(b) : 1); t++) {
        if (b < PX_NBLK && (px_type_retired(b, t) || !px_type_name(b, t)[0])) continue;
        const int np = b < PX_NBLK ? px_nparams(b, t) : 3;
        for (int k = 0; k <= np; k++) {
            px_preset_t p, q;
            px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = b == PX_NBLK && k < 3;
            if (b < PX_NBLK) { p.on[b] = 1; p.type[b] = (uint8_t)t; px_type_defaults(b, t, p.p[b]); }
            q = p;
            if (b == PX_NBLK) {
                if (k == 0) q.valve_on = 0;
                else if (k == 1) { p.valve_drive = 0; q.valve_drive = 100; }
                else if (k == 2) { p.valve_level = 0; q.valve_level = PX_VALVE_LEVEL_MAX; }
                else { p.patch_volume = 0; q.patch_volume = 100; }
            } else if (k == np) q.on[b] = 0;
            else { p.p[b][k] = 0; q.p[b][k] = 100; }
            px_engine_init(&e, 44100.0f); at = 0; h1 = h2 = 0.0f;
            px_engine_set(&e, &p);
            corner(900);
            const float s0 = corner(300);
            px_engine_knobs(&e, &q); const float c0 = corner(40);
            corner(700); const float s1 = corner(300);
            px_engine_knobs(&e, &p); const float c1 = corner(40);
            const float s = fmaxf(fmaxf(s0, s1), 0.002f), c = fmaxf(c0, c1);
            n++;
            if (!(c <= 50.0f * s)) { printf("FAIL %s %s setting %d: a corner of %.4f, %.0f x the steady sound's\n", b < PX_NBLK ? px_block_label(b) : "VALVE", b < PX_NBLK ? px_type_name(b, t) : "", k, c, c / s); bad++; }
        }
    }
    printf(bad ? "%d of %d switched settings click\n" : "any setting on a footswitch: %d of %d switched without a jump\n", bad ? bad : n, n);
    return bad != 0;
}
