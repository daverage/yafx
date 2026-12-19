/* SPDX-License-Identifier: GPL-3.0-or-later
 * Detune: the two voices stay centred (up and down by the same cents) while DEPTH moves, both directions. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "px_dsp.c"
static px_engine e;
static float in[64], out[64];
static int bad;
static double worst(int from, int to, double *end_up, double *end_dn)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_PITCH] = 1; p.type[PX_B_PITCH] = PX_PIT_DETUNE; p.p[PX_B_PITCH][0] = from; p.p[PX_B_PITCH][1] = 50;
    px_engine_init(&e, 44100); px_engine_set(&e, &p);
    for (int i = 0; i < 64; i++) in[i] = 0.2f * sinf(0.05f * (float)i);
    for (int b = 0; b < 200; b++) px_engine_process(&e, in, out, 64);
    p.p[PX_B_PITCH][0] = to; px_engine_set(&e, &p);
    double w = 0;
    for (int b = 0; b < 400; b++) {
        px_engine_process(&e, in, out, 64);
        const double c = 600.0 * log2((double)e.ps_r * (double)e.detune_down_ratio);   /* the centre, in cents */
        if (fabs(c) > w) w = fabs(c);
    }
    *end_up = 1200.0 * log2((double)e.ps_r) - 1200.0 * log2((double)e.ps_rt); *end_dn = 1200.0 * log2((double)e.detune_down_ratio) + 1200.0 * log2((double)e.ps_rt);
    return w;
}
int main(void)
{
    double u, d;
    for (int dir = 0; dir < 2; dir++) {
        const double w = worst(dir ? 100 : 0, dir ? 0 : 100, &u, &d);
                if (!(w < 0.05) || fabs(u) > 0.06 || fabs(d) > 0.06) { bad++; printf("FAIL detune %s: worst centre %.4f cents, end %.3f / %.3f\n", dir ? "100 to 0" : "0 to 100", w, u, d); }
    }
    printf("%s detune_centre_test\n", bad ? "FAIL" : "OK");
    return bad != 0;
}
