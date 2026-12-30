/* SPDX-License-Identifier: GPL-3.0-only
 * FUZZ FACE: the circuit (px_pedals.h pxp_ff_*, which solves it sample by sample) as a fitted model, about half the cost and with less
 * aliasing. Chosen by the owner by ear against the circuit, 2026-12-30.
 * The solved circuit is linear until Q2 runs out of swing, and then clips quite hard: the pickup's inductance against the pedal's low input
 * impedance is a low-pass BEFORE the clipping, C2 with the FUZZ pot a high-pass whose capacitor follows the CLIPPED signal, and the two limits are
 * the supply's (Q2 off: its whole standing current; Q2 full on: what the collector resistor, BIAS, leaves). So:
 *     low-pass (base rate) -> [ minus the capacitor -> two-sided clip -> capacitor follows ] oversampled -> C3 (as the circuit's) -> VOLUME
 * It cleans up with the guitar's volume because the circuit does: below the limits it is linear. Gain and the two corners were fitted to the circuit
 * solved at 8 x 44.1 kHz, on guitar at three levels, for nine FUZZ settings of each transistor. Part of px_dsp.c. */
#pragma once
#ifndef PX_FL_OS
#define PX_FL_OS 4                                     /* the clipper's oversampling (2 or 4) */
#endif
static const float FL_DB[2][9] = {{3.19f, 6.37f, 10.21f, 14.52f, 19.33f, 24.14f, 28.44f, 31.52f, 32.15f}, {3.57f, 6.82f, 10.79f, 15.31f, 20.42f, 25.77f, 30.74f, 34.52f, 35.93f}},              /* FUZZ 0, 12.5 .. 100: the gain, dB (germanium, silicon) */
                   FL_HP[2][9] = {{8.9f, 18.7f, 25.7f, 37.2f, 58.4f, 96.0f, 154.5f, 227.7f, 247.2f}, {8.8f, 18.9f, 26.3f, 39.0f, 63.0f, 110.0f, 191.7f, 309.5f, 371.4f}},              /* the capacitor's corner, Hz */
                   FL_LP[2][9] = {{304.5f, 312.5f, 312.5f, 321.3f, 341.0f, 405.2f, 522.9f, 587.4f, 593.2f}, {304.3f, 311.8f, 310.6f, 316.2f, 343.3f, 426.3f, 669.2f, 1020.9f, 1065.6f}};              /* the pickup's corner, Hz */
static void fl_set(px_fflite *r, float sr, const uint8_t *q)
{
    const int first = r->hk == 0.0f;                   /* cleared: start at the settings, not gliding to them */
    const float f = f01(q[0]) * 8.0f, b = f01(q[3]); const int i = f >= 8.0f ? 7 : (int)f, t = q[4] > 50;
    const float w = f - (float)i, v = (float)q[1], vdb = v >= 50.0f ? (v - 50.0f) * 0.24f : (v - 50.0f) * 0.8f;
#define FL_AT(T) (T[t][i] + (T[t][i + 1] - T[t][i]) * w)
    r->t[0] = -PXP_FF_IN * 4.0f * db2lin(FL_AT(FL_DB));                                             /* (the circuit turns the signal over; fitted at 0.25 V per unit) */
    r->t[1] = 1.0f - expf(-2.0f * PI_F * FL_AT(FL_LP) / sr);
    r->t[2] = 1.0f - expf(-2.0f * PI_F * FL_AT(FL_HP) / (sr * (float)PX_FL_OS));
#undef FL_AT
    const float rc = 8200.0f * expf(0.5f - b - (t ? 0.33f : 0.0f)) + 470.0f;                        /* BIAS: the collector resistor, as pxp_ff_params */
    r->t[3] = t ? 0.334f : 0.243f;
    r->t[4] = 470.0f * (t ? 8.33f - 0.28f * b : 8.52f - 0.24f * b) / rc - r->t[3];
    r->t[5] = v < 1.0f ? 0.0f : powf(10.0f, (vdb + pxp_ff_makeup_db(f01(q[0]))) * 0.05f) * PXP_FF_OUT;
    r->hk = 1.0f - expf(-2.0f * PI_F * 31.8f / sr);                                                 /* C3 and the volume pot */
    if (first) for (int k = 0; k < 6; k++) r->c[k] = r->t[k];
}
