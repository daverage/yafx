/* SPDX-License-Identifier: GPL-3.0-only
 * An antiparallel diode pair in a resistive network, solved without iterating: g v + 2 Is sinh(v / nVt) = i. Away from v = 0 one diode of the pair carries all of
 * the current, and then v = i / g - nVt omega(i / (g nVt) + ln(Is / (g nVt))), omega being Wright's function (from a table). The other diode is worth
 * Is / (g nVt) of nVt at most: nothing, for the networks here. Part of px_dsp.c. */
#pragma once
#include "px_omega_table.h"
static inline float px_omega(float u)
{
    const float p = (u + OMEGA_LO) * OMEGA_STEPS;
    if (!(p > 0.0f)) return 0.0f;
    if (p >= (float)OMEGA_N) return OMEGA[OMEGA_N] + (p - (float)OMEGA_N) * (0.99f / OMEGA_STEPS);
    const int i = (int)p;
    return OMEGA[i] + (OMEGA[i + 1] - OMEGA[i]) * (p - (float)i);
}
/* w = i / (g nVt), l = ln(Is / (g nVt)): v / nVt */
static inline float px_diodes(float w, float l) { return w < 0.0f ? w + px_omega(l - w) : w - px_omega(l + w); }
