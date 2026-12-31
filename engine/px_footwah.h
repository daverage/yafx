/* SPDX-License-Identifier: GPL-3.0-only
 * FILTER FOOT WAH: a wah for a momentary footswitch. The switch moves PEDAL (px_fsx.h): pressed it glides to the toe, let go it glides back to the
 * heel, and once it has stood at the heel for AUTO OFF the guitar is dry again, until the next press. A MIDI pedal on PEDAL works the same way.
 * The wah itself is FIXED WAH's circuit (px_pedals.h, pxp_vw_*). Part of px_dsp.c. */
#pragma once
#define FW_HEEL 0.02f                                  /* PEDAL under this is the heel (a MIDI pedal seldom reaches 0) */
static float fw_glide_s(float x) { return 2.4f * x * x * x; }      /* heel to toe: 0.3 s at 50, as a foot does it, up to 2.4 s */
static float fw_off_s(float x) { return 2.0f * x * x; }            /* 0.5 s at 50, up to 2 s; 0: never */
static int fw_idle(const px_footwah *f) { return f->off && f->w.tgt < FW_HEEL && f->w.pos < FW_HEEL && f->wait >= f->off; }
static float fw_gain(const px_footwah *f) { return powf(10.0f, (pxp_vw_makeup_db(f->w.pos, f->w.peak) + f->lvl) * 0.05f); }
/* PEDAL, GLIDE, PEAK, LEVEL, AUTO OFF */
static void fw_set(px_footwah *f, float sr, const uint8_t *q)
{
    const float g = f01(q[1]);
    if (f->w.sr != sr) pxp_vw_init(&f->w, sr);
    f->w.tgt = f01(q[0]); f->w.peak = f01(q[2]); f->lvl = f01(q[3]) * 12.0f;
    f->step = g > 0.0f ? 16.0f / (sr * fw_glide_s(g)) : 1.0f;
    f->off = q[4] ? 1u + (unsigned)(fw_off_s(f01(q[4])) * sr) : 0u;
    f->w.dirty = 1;
}
static void fw_park(px_footwah *f)                     /* a preset loaded, the block switched on: at PEDAL, at once; at the heel it is off */
{
    f->w.pos = f->aim = f->w.tgt; f->w.z1 = f->w.z2 = f->w.hx = f->w.hy = 0.0f;
    pxp_vw_design(&f->w); f->w.g = f->w.gt = fw_gain(f);
    f->wait = f->off; f->mix = fw_idle(f) ? 0.0f : 1.0f;
}
static __attribute__((noinline)) void fw_run(px_footwah *f, float *xb, int n, float strim)
{
    px_vw *const v = &f->w;
    const float fade = 1.0f / (0.010f * v->sr);
    for (int k = 0; k < n; k++) {
        const float x = xb[k];
        if (v->tgt >= FW_HEEL || v->pos >= FW_HEEL) f->wait = 0;
        else if (f->wait < f->off) f->wait++;
        const int idle = fw_idle(f);
        if (f->mix == 0.0f) {
            if (idle) { xb[k] = x * strim; continue; }
            v->z1 = v->z2 = v->hx = v->hy = 0.0f;      /* it comes in: from rest, its curve for the settings as they are now */
            pxp_vw_design(v); v->g = v->gt = fw_gain(f);
        }
        f->mix += idle ? -fade : fade;
        if (f->mix > 1.0f) f->mix = 1.0f; else if (f->mix < 0.0f) f->mix = 0.0f;
        if (v->dirty && (++v->n & 15u) == 0) {         /* a steady speed, its start and end rounded by the one-pole */
            const float d = v->tgt - f->aim;
            f->aim = d > f->step ? f->aim + f->step : d < -f->step ? f->aim - f->step : v->tgt;
            v->pos += (f->aim - v->pos) * 0.1f;
            if (f->aim == v->tgt && px_abs(v->tgt - v->pos) < 1e-4f) { v->pos = v->tgt; v->dirty = 0; }
            pxp_vw_design(v); v->gt = fw_gain(f);      /* (the loudness goes with it) */
        }
        const float y = pxp_vw_filter(v, x);
        xb[k] = (x + (y - x) * f->mix) * strim;
    }
}
