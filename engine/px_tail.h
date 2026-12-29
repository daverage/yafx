/* SPDX-License-Identifier: GPL-3.0-only
 * The end of the chain on the second core, one audio block late (part of px_dsp.c, included once, before px_engine_part).
 *
 * A chain with an octave or a synth whose bank the two cores share runs on CPU0. Its last blocks, as far back as they are AMP
 * (not NAM), CAB, DELAY, REVERB, MOD or EQ, are handed over: CPU0 runs what comes before them, swaps its samples with the
 * block before, finished meanwhile, and plays that (64 frames, 1.45 ms). The second core still takes the banks' shares,
 * between two blocks of the tail (pxn_lp_poll). With NAM the network is what is shared (px_rig.h nam_pipe), not this.
 *
 * - The numbers are the one-core ones, bit for bit (tests/engine/tail_test.c).
 * - The settings change only while no tail runs (tail_join: px_engine_knobs, px_engine_globals, a glide). What a fade
 *   moves on every block goes over with the samples.
 * - Coming and going (a block switched on or off) is a crossfade over one block between the sound and the same sound a block
 *   later: no jump. */
#pragma once
static inline int tail_kind(int b) { return b >= PX_B_AMP || b == PX_B_MOD || b == PX_B_EQ; }
#define TAIL_N 6                                       /* the kinds there are */
typedef struct { uint8_t b, type, fading; float trim, fa, fz; } tail_item;
/* one block of the tail over n samples: its sound, its fade, its time */
static __attribute__((noinline)) void tail_one(px_engine *e, const tail_item *t, float *xb, int n)
{
    const uint32_t t0 = px_clock ? px_clock() : 0u;
    float dryb[PX_MAX_BLOCK];
    if (t->fading) for (int k = 0; k < n; k++) dryb[k] = xb[k];
    if (t->b == PX_B_MOD) mod_run(e, t->type, xb, n, t->trim);
    else if (t->b == PX_B_EQ) {                        /* its filters one after the other over the block, as the cabinet's */
        int at = 0;
        while (at < n && e->eq_left > 0) {
            if (!e->eq_wait) eq_advance(e);
            const int count = e->eq_wait < n - at ? e->eq_wait : n - at;
            eq_run(e, xb + at, count);
            at += count;
            e->eq_wait -= count;
        }
        if (at < n) eq_run(e, xb + at, n - at);
        for (int k = 0; k < n; k++) xb[k] *= t->trim;
    } else rig_run(e, t->b, xb, n, t->trim);
    if (t->fading) {
        const float dg = (t->fz - t->fa) / (float)n;
        float g = t->fa;
        for (int k = 0; k < n; k++) { g += dg; xb[k] = dryb[k] + (xb[k] - dryb[k]) * g; }
    }
    if (px_clock) { const uint32_t d = px_clock() - t0; e->pf[t->b] += d; e->pfs[t->b] += ((float)d - e->pfs[t->b]) * 0.0625f; }
}
#if PX_WP4_ERB
enum { TP_OFF, TP_FIRST, TP_ON, TP_NEW };              /* FIRST: here, and tp_b holds the block before; NEW: a preset just set, silent: straight to ON, from silence */
int px_tail_on, px_tail_fail;
static struct {
    volatile uint32_t req, check;                      /* CPU0's words */
    px_engine *e;
    int n;
    uint32_t mask;                                     /* the blocks handed over last */
    tail_item it[TAIL_N];
    uint8_t st, stick;                                 /* stick: this preset has handed its tail over */
} tp;
static volatile uint32_t tp_done __attribute__((aligned(32)));   /* CPU1's */
static float tp_b[PX_MAX_BLOCK] PX_LO(tp_b);           /* to the second core, and back */
#define TP_CHECK(q, n) (((q) ^ 0x5A17C0DEu) + (uint32_t)(n))
int px_tail_serve(void)
{
    const uint32_t q = tp.req;
    if (q == tp_done) return 0;
    PXN_SYNC();
    const int n = tp.n;
    if (tp.check != TP_CHECK(q, n)) return 0;          /* (a misread: read again) */
    for (int i = 0; i < n; i++) {
        if (i && pxn_lp_poll) pxn_lp_poll();
        tail_one(tp.e, &tp.it[i], tp_b, PX_MAX_BLOCK);
    }
    PXN_SYNC();
    tp_done = q;
    PXN_SYNC();
    return 1;
}
static void tail_join(void)                            /* the tail handed over is finished (or the other core gave up: px_tail_fail) */
{
    if (tp_done == tp.req) return;
    const uint32_t t0 = px_clock ? px_clock() : 0u, l0 = pxn_lp_t0();
    while (tp_done != tp.req && !px_tail_fail) {
        PXN_SYNC();
        if (px_tail_on == 2) px_tail_serve();          /* (the host's tests: no second core) */
        else if (pxn_lp_late(l0)) px_tail_fail = 1;
    }
    if (px_clock) px_nam_lp_waited += px_clock() - t0;
}
static void tail_reset(void) { tp.req = tp_done; tp.st = TP_NEW; tp.stick = 0; tp.mask = 0; px_tail_fail = 0; memset(tp_b, 0, sizeof tp_b); }
void px_tail_recover(void) { px_tail_on = 0; tail_reset(); }
/* the tail it[0..nt) on xb, here or over there. want: hand it over from now on */
static __attribute__((noinline)) void tail_run(px_engine *e, const tail_item *it, int nt, float *xb, int n, int want)
{
    if (tp.st == TP_NEW) tp.st = want ? TP_ON : TP_OFF;
    if (tp.st != TP_OFF) tail_join();
    if (want && tp.st == TP_ON) {
        tp.stick = 1;
        for (int k = 0; k < n; k++) { const float x = xb[k]; xb[k] = tp_b[k]; tp_b[k] = x; }
        if (px_tail_fail) return;
        tp.e = e; tp.n = nt; tp.mask = 0;
        for (int i = 0; i < nt; i++) { tp.it[i] = it[i]; tp.mask |= 1u << it[i].b; }
        const uint32_t q = tp.req + 1u;
        tp.check = TP_CHECK(q, nt);
        PXN_SYNC();
        tp.req = q;
        PXN_SYNC();
        return;
    }
    for (int i = 0; i < nt; i++) tail_one(e, &it[i], xb, n);
    tp.mask = 0;
    const int st = tp.st;                              /* OFF: keep this block; FIRST: from now to a block late; ON: back */
    const float dg = 1.0f / (float)n;
    float g = 0.0f;
    for (int k = 0; k < n; k++) {
        const float now = xb[k], late = tp_b[k];
        g += dg;
        if (st == TP_FIRST) xb[k] = now + (late - now) * g;
        else if (st == TP_ON) xb[k] = late + (now - late) * g;
        tp_b[k] = now;
    }
    tp.st = st == TP_FIRST ? TP_ON : TP_FIRST;
}
/* does this preset's chain gain from it: an octave or a synth the two cores share, and one of the restored blocks after it, NAM not chosen.
 * Once it has, it stays for this preset: an octave on a footswitch then costs no crossfade, and the latency stays the same */
int px_engine_tail_wants(const px_engine *e)
{
    const px_preset_t *p = &e->run;
    if (p->type[PX_B_AMP] == PX_AMP_NAM) return 0;     /* (its rings and its queue are in the way, also with the AMP off) */
    if (!(p->on[PX_B_AMP] | p->on[PX_B_CAB] | p->on[PX_B_DELAY] | p->on[PX_B_REVERB])) return 0;
    if (tp.stick) return 1;
    const int st = p->type[PX_B_SYN], pt = p->type[PX_B_PITCH] % PX_PIT_COUNT;
    return (p->on[PX_B_SYN] && (px_syn_bs(st) || st == PX_SYN_HAMMOND2 || st == PX_SYN_MONO)) ||
           (p->on[PX_B_DRIVE] && p->type[PX_B_DRIVE] % PX_DRV_COUNT == PX_DRV_OCTFUZZ) ||
           (p->on[PX_B_SFX] && p->type[PX_B_SFX] == PX_SFX_FEEDBACK) ||
           (p->on[PX_B_PITCH] && (pt == PX_PIT_POLYOCT_HQ || pt == PX_PIT_POG_HQ || pt == PX_PIT_LOWEST_HQ || pt == PX_PIT_SMARTHARM || pt == PX_PIT_DETUNE));
}
#else
static inline void tail_join(void) { }
#endif
