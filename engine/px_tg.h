/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX engine: GATE TIGHT GATE, a gate that tells a stopped string from a ringing one. The signal's level is read on the
 * clean input (after HUM, before the Valve and PRE / BOOST), as NOISE SUPPRESSOR's, and the gain is applied where the block sits.
 *  - The level is the highest peak of the last 16 to 24 ms (three 8 ms slots): no ripple on a low string, and it lets go at
 *    once when the string stops (an RC follower takes 70 ms to fall 34 dB).
 *  - A slower follower (120 ms) keeps where the level has just been. A note that rings down, even a short one, stays close
 *    under it; a string that is muted falls 12 dB below it: then the gate skips HOLD and RELEASE and closes in a few ms.
 *  - Opens over THRESH, stays open down to 6 dB under it, and holds 30 ms; RANGE is how far it turns down (0 = not at all).
 * No latency is added. */

#define TG_FALL 0.25f                                  /* 12 dB under the recent level: the string was stopped */

/* THRESH, RANGE, RELEASE (0..100); latency: samples the sound is late where the gate sits (a pitch block before it) */
static void tg_setup(px_engine *e, const uint8_t *q, unsigned latency)
{
    px_tg *t = &e->tg;
    const float sr = e->sr;
    t->off = q[0] == 0 || q[1] == 0;
    t->thr = db2lin(-80.0f + 52.0f * f01(q[0]));       /* as the suppressor's THRESH */
    t->close = t->thr * 0.5f;
    t->floor = db2lin(-80.0f * f01(q[1]));
    t->krel = onepole_k(sr, 0.010f * db2lin(40.0f * f01(q[2])));   /* RELEASE: 10 ms .. 1 s (100 ms at 50) */
    t->kfast = onepole_k(sr, 0.005f);
    t->katt = onepole_k(sr, 0.00015f);
    t->krec = expf(-1.0f / (0.120f * sr));
    t->slot = (unsigned)(0.008f * sr);
    t->late = latency;
    t->hold = (unsigned)(0.030f * sr) + latency;
}
/* the clean input -> this block's gain per sample */
static __attribute__((noinline)) void tg_detect(px_engine *e, const float *x, int n, float *sg)
{
    px_tg s = e->tg;                                   /* (the state in a local copy over the block) */
    for (int k = 0; k < n; ++k) {
        const float a = px_abs(x[k]);
        if (++s.cnt >= s.slot) { s.cnt = 0; s.p2 = s.p1; s.p1 = s.p0; s.p0 = a; }
        else if (a > s.p0) s.p0 = a;
        float lvl = s.p0 > s.p1 ? s.p0 : s.p1;
        if (s.p2 > lvl) lvl = s.p2;
        s.rec *= s.krec;
        if (lvl > s.rec) s.rec = lvl;
        const int falling = lvl < TG_FALL * s.rec;
        if (lvl > s.thr) { s.open = 1; s.tight = 0; s.rem = s.hold; }
        else if (falling) {
            s.tight = 1;
            if (s.rem > s.late) s.rem = s.late;        /* (a late pitch voice still comes out) */
            if (s.rem) --s.rem; else s.open = 0;
        }
        else if (s.open && lvl > s.close) s.rem = s.hold;
        else if (s.rem) --s.rem;
        else s.open = 0;
        const float to = s.open || s.off ? 1.0f : s.floor;
        s.g += (to - s.g) * (to > s.g ? s.katt : s.tight ? s.kfast : s.krel);
        sg[k] = s.g;
    }
    e->tg = s;
}
