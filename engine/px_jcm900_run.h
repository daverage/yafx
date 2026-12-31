/* SPDX-License-Identifier: GPL-3.0-only
 * AMP JCM900 B: processing (px_jcm900.h has the setup and what it is). Part of px_dsp.c. */
#pragma once
#include "px_jcm900_tab.h"
/* a curve at x volts, lo .. -lo or hi over its 256 steps */
static inline float jb_at(const float *t, float x, float lo, float k)
{
    float p = (x - lo) * k; p = p < 0.0f ? 0.0f : p > (float)JB_N - 0.001f ? (float)JB_N - 0.001f : p;
    const int i = (int)p; const float a = t[i];
    return a + (t[i + 1] - a) * (p - (float)i);
}
static __attribute__((noinline)) void jb_run(px_engine *e, float *xb, int n, float strim)
{
    float *const u = AMP_OS_U; const int m = PX_OVERSAMPLE * n;
    for (int k = 0; k < n; k++) xb[k] = xb[k] * PXP_EMF_PER_UNIT + ((k & 1) ? 1e-15f : -1e-15f);
    os_up(e->os_amp, xb, u, n, PX_OVERSAMPLE, AMP_OS_M, AMP_OS_D);
    {
        px_op h = e->amp_hp[0]; float vk = e->amp_env[0]; const float ck = e->amp_envk, g = e->amp_g[0], go = e->amp_g[1];
        for (int j = 0; j < m; j++) {
            const float y = jb_at(JB_V1A, u[j] - JB_VK0 - vk, -9.0f, (float)JB_N / 15.0f);
            vk -= (y * go + vk * (1.0f / 2700.0f)) * ck;   /* the cathode's current beyond its rest, less what the 2k7 takes */
            u[j] = op_run(&h, y) * g;
        }
        e->amp_hp[0].z = h.z; e->amp_env[0] = vk;
    }
    bq_block(&e->amp_bright, u, m);
    { px_op h = e->amp_hp[1]; for (int j = 0; j < m; j++) u[j] = op_run(&h, jb_at(JB_V1B, u[j], -13.0f, (float)JB_N / 26.0f)); e->amp_hp[1].z = h.z; }
    bq_block2(&e->ts_mid, &e->ts_low, u, m);
    bq_block(&e->amp_pres, u, m);
    {
        px_op h = e->amp_hp[2], c = e->amp_hp[3];
        for (int j = 0; j < m; j++) {
            const float y = op_run(&h, jb_at(JB_V2A, u[j], -12.0f, (float)JB_N / 24.0f)) * 0.176f;   /* 2M2 into 470k */
            u[j] = px_tanh(op_run(&c, jb_at(JB_V2B, y, -26.0f, (float)JB_N / 52.0f)) * (JB_MASTER / 1.8f) + 0.02f);
        }
        e->amp_hp[2].z = h.z; e->amp_hp[3].z = c.z;
    }
    os_down(e->os_amp, u, xb, n, PX_OVERSAMPLE, AMP_OS_M, AMP_OS_D);
    const float out = e->amp_out * strim;
    for (int k = 0; k < n; k++) xb[k] = (xb[k] - 0.02f) * out;
}
