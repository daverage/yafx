/* SPDX-License-Identifier: GPL-3.0-only
 * The gate's level for the editor's bar under THRESH (engine/px_gate_meter.h): a tone that grows slowly opens each gate when the bar reaches THRESH, so
 * the bar is on THRESH's own scale; no gate, no level; reading it leaves the sound as it was. Run by tests/run_tests.sh. */
#include "../../engine/px_gate_meter.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad;
static px_engine *mk(int type, int thr, int on)
{
    px_engine *e = malloc(sizeof *e);
    px_preset_t p;
    px_engine_init(e, 44100.0f);
    px_preset_base(&p);
    memset(p.on, 0, sizeof p.on);
    p.on[PX_B_GATE] = (uint8_t)on; p.type[PX_B_GATE] = (uint8_t)type;
    px_type_defaults(PX_B_GATE, type, p.p[PX_B_GATE]);
    p.p[PX_B_GATE][0] = (uint8_t)thr;
    if (type == PX_GATE_SUPPRESSOR) p.p[PX_B_GATE][2] = p.p[PX_B_GATE][3] = 0;
    if (type == PX_GATE_TIGHT) p.p[PX_B_GATE][3] = 0;
    px_engine_set(e, &p);
    return e;
}
static float tone(unsigned at) { return exp2f((float)at / 44100.0f * 2.0f - 14.0f) * sinf(6.2831853f * 220.0f * (float)(at % 44100u) / 44100.0f); }   /* 12 dB a second, from -84 dB */
int main(void)
{
    static const int T[3] = {PX_GATE_NORMAL, PX_GATE_SUPPRESSOR, PX_GATE_TIGHT};
    static const char *const N[3] = {"NOISE GATE", "NOISE SUPPRESSOR", "TIGHT GATE"};
    static const int THR[3] = {30, 50, 80};
    float x[64], y[64], z[64];
    int open, same = 1;
    for (int t = 0; t < 3; t++)
        for (int q = 0; q < 3; q++) {
            px_engine *e = mk(T[t], THR[q], 1), *f = mk(T[t], THR[q], 1);
            float at_open = -1.0f;
            for (unsigned at = 0; at + 64 <= 44100u * 6u; at += 64) {
                for (int k = 0; k < 64; k++) x[k] = tone(at + (unsigned)k);
                px_engine_process(e, x, y, 64);
                const float l = px_gate_level(e, &open);
                if (open && at_open < 0.0f) at_open = 0.5f * (float)px_gate_units(T[t], l);
                px_engine_process(f, x, z, 64);        /* the same sound, never looked at */
                if (memcmp(y, z, sizeof y)) same = 0;
            }
            /* the suppressor adds the noise it has learned to THRESH: it opens a little over it */
            const float d = at_open - (float)THR[q], up = T[t] == PX_GATE_SUPPRESSOR ? 13.0f : 1.5f;
            const int ok = at_open >= 0.0f && d > -1.5f && d < up;
            printf("%-17s THRESH %d: opens with the bar at %.1f %s\n", N[t], THR[q], (double)at_open, ok ? "ok" : "FAIL");
            if (!ok) bad++;
            free(e); free(f);
        }
    px_engine *e = mk(PX_GATE_NORMAL, 50, 0);
    if (px_gate_level(e, &open) >= 0.0f || open) { printf("gate off: FAIL\n"); bad++; }
    if (px_gate_units(0, 0.0f) != 0 || px_gate_units(0, 8.0f) != 200 || px_gate_units(0, 0.1f) != 200 || px_gate_units(0, 0.01f) != 133) { printf("units: FAIL\n"); bad++; }
    if (!same) { printf("the sound differs: FAIL\n"); bad++; }
    printf(bad ? "gate meter: %d FAILED\n" : "gate meter: each gate opens where the bar reaches THRESH; the sound is untouched: ok\n", bad);
    return bad != 0;
}
