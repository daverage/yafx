/* SPDX-License-Identifier: GPL-3.0-or-later
 * Exercise the firmware dispatch, not just the standalone tracker. */
#include "px_dsp.c"
#include <assert.h>
#include <stdio.h>

static px_engine e;
static op_lowest_octave_hq reference;
static float in[64], out[64], expected[64];

int main(void)
{
    px_preset_t p;
    px_preset_base(&p);
    memset(p.on, 0, sizeof p.on);
    p.on[PX_B_PITCH] = 1;
    p.valve_on = 0;
    px_engine_init(&e, 44100);
    for (int cycle = 0; cycle < 2; ++cycle) {
        p.type[PX_B_PITCH] = PX_PIT_LOWEST_HQ;
        memcpy(p.p[PX_B_PITCH], (uint8_t[]){0,55,0,0,0}, 5);
        px_engine_set(&e, &p);
        assert(!e.dt_on);
        op_lowest_octave_hq_init(&reference, 44100);
        op_lowest_octave_hq_set(&reference, 0, 55, 0, 0);
        reference.count = 12;
        reference.lead_recovery = reference.raw_down = 1;
        double energy = 0;
        for (int b = 0; b < 512; ++b) {
            for (int k = 0; k < 64; ++k) {
                float t = 2*PI_F*(64*b+k)/44100;
                in[k] = expected[k] = 0.025f*sinf(82.41f*t) + 0.10f*sinf(123.47f*t);
            }
            op_lowest_octave_hq_process(&reference, expected, 64);
            px_engine_process(&e, in, out, 64);
            for (int k = 0; k < 64; ++k) {
                assert(isfinite(out[k]));
                energy += out[k]*out[k];
            }
            /* The surrounding engine also applies preset gain and output filters. */
            assert(e.lowest.state.locked == reference.state.locked);
            assert(e.lowest.state.pos == reference.state.pos);
        }
        assert(energy > 0.1 && e.lowest.state.locked == 1);
        p.p[PX_B_PITCH][2] = 70;
        px_engine_knobs(&e,&p);
        for (int b = 0; b < 32; ++b) px_engine_process(&e,in,out,64);
        assert(e.erb_pitch.low_sel > 0 && e.lowest.state.locked == 1);
        p.type[PX_B_PITCH] = PX_PIT_DETUNE;
        px_engine_set(&e,&p);
        assert(e.dt_on && e.dt_type == PX_PIT_DETUNE);
        memset(in,0,sizeof in);
        for (int b=0; b<96; ++b) {
            px_engine_process(&e,in,out,64);
            for (int k=0; k<64; ++k) assert(isfinite(out[k]));
        }
    }
    printf("Lowest HQ dispatch, knob glide and Detune reuse passed (runs=%d, engine %zu bytes)\n", PX_RUNS, sizeof e);
    return 0;
}
