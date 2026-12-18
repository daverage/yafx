/* SPDX-License-Identifier: GPL-3.0-or-later
 * Exercise all fixed intervals and both Detune voices through the preset path. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "px_dsp.c"

static px_engine e;
enum { N = 132300 };
static float in[N], out[N];

static double power(double hz)
{
    double re = 0, im = 0;
    for (int i = 44100; i < N; i++) {
        double w = 1 - cos(2 * M_PI * (i - 44100) / (N - 44100));
        double phase = 2 * M_PI * hz * i / 44100;
        re += w * out[i] * cos(phase);
        im += w * out[i] * sin(phase);
    }
    return re * re + im * im;
}

static int check(int type, int knob, double cents)
{
    px_preset_t p;
    px_preset_base(&p);
    memset(p.on, 0, sizeof p.on);
    p.valve_on = 0;
    p.on[PX_B_PITCH] = 1;
    p.type[PX_B_PITCH] = type;
    p.p[PX_B_PITCH][0] = knob;
    p.p[PX_B_PITCH][1] = 50;
    px_engine_init(&e, 44100);
    px_engine_set(&e, &p);
    for (int i = 0; i < N; i += 32)
        px_engine_process(&e, in + i, out + i, N - i < 32 ? N - i : 32);
    const double dry = power(440), ratio = pow(2, cents / 1200);
    if (!(dry > 1 && power(440 * ratio) > dry * 0.025 &&
          (type != PX_PIT_DETUNE || power(440 / ratio) > dry * 0.025))) {
        printf("Missing pitch for type %d at %d (%.2f cents)\n", type, knob, cents);
        return 1;
    }
    return 0;
}

int main(void)
{
    int bad = 0;
    for (int i = 0; i < N; i++) in[i] = 0.1 * sin(2 * M_PI * 440 * i / 44100);
    for (int j = 0; j < HARM_N; j++)
        bad += check(PX_PIT_HARMONY2, (2*j + 1) * 101 / (2*HARM_N), 100 * HARM_ST[j]);
    for (int k = 0; k <= 100; k += 25)
        bad += check(PX_PIT_DETUNE, k, 3.0 + 0.27 * k);
    printf("fixed_pitch_test: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
