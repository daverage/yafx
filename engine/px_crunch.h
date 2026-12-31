/* SPDX-License-Identifier: AGPL-3.0-only
 * DRIVE BRIT CRUNCH: a Marshall style crunch in a box, of the Guv'nor / MI Audio Crunch Box family. Ported to C from Timbrex's Cruncher,
 * https://github.com/victorcosta/timbrex (Source/dsp/Cruncher.cpp, commit ba72088a), Copyright (C) Victor Costa, AGPL-3.0. This file keeps that licence.
 * The circuit's equations (trapezoidal capacitors in a nodal network) and values are the original's, from the Madbean Turnabout's schematic:
 *   1. input 22 nF, 1k, 1 nF, 1M;   2. an op-amp stage, gain 2 to 102 over 723 Hz, 100 pF;   3. the rest of the DRIVE pot and 10k into an inverting stage, 1M and
 *      100 pF, gain 9 to 100: both stop at the rails;   4. 2.2 uF and 470R into a diode pair: Schottky (25 W), LED (50 W) or none (100 W);
 *   5. TONE (10k, 22 nF) and AIR (25k, 22 nF).
 * Changed for the pedal: the op-amps are ideal up to their rails (the original's 15 MHz and 7 V/us do not act at audio rates), the diodes are solved with
 * px_omega.h instead of Newton's method, the input filter runs at the base rate, single precision.
 * Checked against the original: tests/engine/crunch_test.c. Part of px_dsp.c. */
#pragma once
#include "px_omega.h"
#define CR_RAIL 2.85f
static float cr_taper(float x) { return (powf(81.0f, x) - 1.0f) / 80.0f; }
static float cr_min1(float r) { return r < 1.0f ? 1.0f : r; }
/* the networks' numbers for the settings of the moment, c[] = DRIVE, TONE's and AIR's resistors */
static void cr_net(px_crunch *r)
{
    const float fs = r->osr, d = r->c[0];
    r->g3 = 2.0f * 100e-12f * fs; r->r4 = 1.0f / (2.0f * 220e-9f * fs);
    r->gg = 1.0f / (1e3f + r->r4);
    const float gf = 1.0f / (1e3f + 100e3f * d), s1 = gf + r->g3 + r->gg;
    r->i1 = 1.0f / s1; r->b1 = (gf + r->g3) / s1; r->ib1 = s1 / (gf + r->g3);
    r->r5 = 1.0f / (2.0f * 100e-9f * fs);
    r->gin = 1.0f / (10e3f + 100e3f * (1.0f - d) + r->r5);
    r->g6 = 2.0f * 100e-12f * fs;
    const float s2 = r->gin + 1e-6f + r->g6;
    r->i2 = 1.0f / s2; r->b2 = (1e-6f + r->g6) / s2; r->ib2 = s2 / (1e-6f + r->g6);
    r->r7 = 1.0f / (2.0f * 2.2e-6f * fs); r->g1 = 1.0f / (470.0f + r->r7);
    /* TONE and AIR with LEVEL's 100k: node A (C8 to ground), node W (AIR's wiper), C9 under AIR */
    const float gt = 1.0f / r->c[1], ga = 1.0f / r->c[2], r9 = 1.0f / (2.0f * 22e-9f * fs), gb = 1.0f / (r->c[3] + r9), sw = ga + 1e-5f + gb;
    r->g8 = 2.0f * 22e-9f * fs;
    const float rest = r->g8 + ga * (1e-5f + gb) / sw, da = 1.0f / (gt + rest);
    r->ka = gt * da; r->kq = da; r->kh = da * ga * gb / sw; r->wa = ga / sw; r->wh = gb / sw; r->k9 = 2.0f * r9 * gb;
    r->gt = gt;
    const float g = r->g1 + gt * rest * da;
    r->ig = 1.0f / g;
    r->nv = r->m ? 2.0f * 0.02585f : 1.05f * 0.02585f; r->inv = 1.0f / r->nv;
    r->l = logf((r->m ? 5.2e-18f : 4.0e-10f) * 1e12f * r->ig * r->inv) - 27.6310211f;                  /* (5.2e-18 / (g nVt), kept clear of the smallest numbers) */
}
/* DRIVE, TONE, LEVEL, AIR, POWER */
static void cr_set(px_crunch *r, float sr, int os, const uint8_t *q)
{
    const float a = f01(q[3]);
    r->osr = sr * (float)os;
    r->m = q[4] < 34 ? 0 : q[4] < 67 ? 1 : 2;
    r->khp = rod_g(1.0f / (2.0f * PI_F * 1e6f * 23e-9f), sr);
    r->t[0] = f01(q[0]);
    r->t[1] = cr_min1(10e3f * cr_taper(1.0f - f01(q[1])));
    r->t[2] = cr_min1(25e3f * (1.0f - a)); r->t[3] = cr_min1(25e3f * a);
    r->t[4] = 2.0f * f01(q[2]);
    if (!r->on) for (int k = 0; k < 5; k++) r->c[k] = r->t[k];                                          /* from silence: at the settings, not gliding to them */
    r->on = 1; r->net = 1;
}
static __attribute__((noinline)) void cr_run(px_crunch *r, px_hb *hb, float *xb, int n, int os, float strim)
{
    float lv = r->c[4] * strim;
    for (int k = 0; k < 5; k++) if (r->c[k] != r->t[k]) {
        const float d = r->t[k] - r->c[k], m = 1e-4f * px_abs(r->t[k]) + 1e-5f;
        r->c[k] = px_abs(d) <= m ? r->t[k] : r->c[k] + 0.15f * d; r->net |= k < 4;
    }
    if (r->net) { cr_net(r); r->net = 0; }
    const float dl = (r->c[4] * strim - lv) / (float)n;
    { float h = r->hp; const float kh = r->khp, gi = PXP_EMF_PER_UNIT * 22.0f / 23.0f; for (int i = 0; i < n; i++) { float l; ROD_LP(l, h, xb[i], kh); xb[i] = (xb[i] - l) * gi + ((i & 1) ? 1e-15f : -1e-15f); } r->hp = h; }
    float *const u = px_os_u;
    os_up(hb, xb, u, n, os, px_os_m, px_os_d);
    {
        const px_crunch c = *r;                        /* (the loop only reads the numbers) */
        const int diodes = c.m < 2;
        float q3 = c.q3, h4 = c.h4, h5 = c.h5, q6 = c.q6, h7 = c.h7, q8 = c.q8, h9 = c.h9;
        const float r42 = 2.0f * c.r4 * c.gg, r52 = 2.0f * c.r5 * c.gin, r72 = 2.0f * c.r7 * c.g1, g32 = 2.0f * c.g3, g62 = 2.0f * c.g6, g82 = 2.0f * c.g8, wg = c.ig * c.inv;
        for (int i = 0; i < os * n; i++) {
            /* the first stage: V- = b1 vo + e1, and V- = V+ until the output meets a rail */
            const float e1 = (c.gg * h4 - q3) * c.i1;
            float vo = (u[i] - e1) * c.ib1;
            vo = vo > CR_RAIL ? CR_RAIL : vo; vo = vo < -CR_RAIL ? -CR_RAIL : vo;
            const float vm = c.b1 * vo + e1;
            q3 = g32 * (vo - vm) - q3;
            h4 += r42 * (vm - h4);
            /* the second, inverting: V+ = 0 */
            const float e2 = (c.gin * (vo - h5) - q6) * c.i2;
            float v2 = -e2 * c.ib2;
            v2 = v2 > CR_RAIL ? CR_RAIL : v2; v2 = v2 < -CR_RAIL ? -CR_RAIL : v2;
            const float vn = c.b2 * v2 + e2;
            q6 = g62 * (v2 - vn) - q6;
            h5 += r52 * (vo - vn - h5);
            /* the diodes' node, loaded by TONE and AIR */
            const float ah = c.kq * q8 + c.kh * h9, in = (v2 - h7) * c.g1 + c.gt * ah,
                        v = diodes ? c.nv * px_diodes(in * wg, c.l) : in * c.ig;
            h7 += r72 * (v2 - v - h7);
            const float va = c.ka * v + ah, vw = c.wa * va + c.wh * h9;
            q8 = g82 * va - q8;
            h9 += c.k9 * (vw - h9);
            u[i] = vw;
        }
        r->q3 = q3; r->h4 = h4; r->h5 = h5; r->q6 = q6; r->h7 = h7; r->q8 = q8; r->h9 = h9;
    }
    os_down(hb, u, xb, n, os, px_os_m, px_os_d);
    for (int i = 0; i < n; i++) { lv += dl; xb[i] *= lv; }
}
