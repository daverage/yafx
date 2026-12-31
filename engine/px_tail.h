/* SPDX-License-Identifier: GPL-3.0-only
 * The end of the chain on the second core, one audio block late (part of px_dsp.c, included once, before px_engine_part).
 *
 * A chain with an octave or a synth whose bank the two cores share runs on CPU0. Its last blocks, as far back as they are AMP
 * (not a NAM network), CAB, DELAY, REVERB, MOD or EQ, are handed over: CPU0 runs what comes before them, swaps its samples with the
 * block before, finished meanwhile, and plays that (64 frames, 1.45 ms). The second core still takes the banks' shares,
 * between two blocks of the tail (pxn_lp_poll). A chain without such a bank does the same when it is too much for one core
 * (tail_heavy: mostly a high-gain amp with drives, delay and reverb). With NAM the network is what is shared (px_rig.h nam_pipe), not this.
 *
 * - The numbers are the one-core ones, bit for bit (tests/engine/tail_test.c).
 * - The settings change only while no tail runs (tail_join: px_engine_knobs, px_engine_globals, a glide). What a fade
 *   moves on every block goes over with the samples.
 * - Parallel paths: the end of each path, the merge and what follows it go over together (path A's samples in tp_a). A merge is an
 *   item of its own (TAIL_MERGE).
 * - Coming and going (a block switched on or off) is a crossfade over one block between the sound and the same sound a block
 *   later: no jump. */
#pragma once
static inline int tail_kind(int b) { return b >= PX_B_AMP || b == PX_B_MOD || b == PX_B_EQ; }
#define TAIL_N 7                                       /* the kinds there are, and the merge */
#define TAIL_MERGE 0xF2                                /* (its mark in px_engine_part's list) */
typedef struct { uint8_t b, type, fading, a; float trim, fa, fz, sg, pa, pz; } tail_item;   /* fading: 2 = in, from rest (px_dsp.c FRESH_K); sg: the gain of the signal without it; pa, pz: the gain after it (shed blocks: px_dsp.c sg_gain) */
/* a: on path A (xs). The merge: sg, trim the levels of A and B it glides to, from fa, fz */
static __attribute__((noinline)) void rt_mix(const px_engine *e, const tail_item *t, float *xb, const float *xs, int n)
{
    const float kr = 1.0f / (0.004f * e->sr + 1.0f);   /* a branch coming or going (its last block switched, or a level) takes about 4 ms: no step */
    const float ta = t->sg, tb = t->trim;
    float ga = t->fa, gb = t->fz;
    for (int k = 0; k < n; k++) { ga += (ta - ga) * kr; gb += (tb - gb) * kr; xb[k] = xs[k] * ga + xb[k] * gb; }
    if (t->pa != 1.0f || t->pz != 1.0f) sg_ramp(xb, n, t->pa, t->pz);
}
/* one block of the tail over n samples: its sound, its fade, its time */
static __attribute__((noinline)) void tail_one(px_engine *e, const tail_item *t, float *xb, int n)
{
    const uint32_t t0 = px_clock ? px_clock() : 0u;
    float dryb[PX_MAX_BLOCK];
    if (t->fading) for (int k = 0; k < n; k++) dryb[k] = xb[k] * t->sg;
    if (t->fading == 2) sg_ramp(xb, n, FRESH_K * t->fa, FRESH_K * t->fz);
    const float se = sg_en(xb, n);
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
    } else sg_put(e->sge[t->b], se, sg_en(xb, n), n);
    if (t->pa != 1.0f || t->pz != 1.0f) sg_ramp(xb, n, t->pa, t->pz);
    if (px_clock) { const uint32_t d = px_clock() - t0; e->pf[t->b] += d; e->pfs[t->b] += ((float)d - e->pfs[t->b]) * 0.0625f; }
}
static void tail_item_run(px_engine *e, const tail_item *t, float *xb, float *xs, int n)
{
    if (t->b == TAIL_MERGE) rt_mix(e, t, xb, xs, n); else tail_one(e, t, t->a ? xs : xb, n);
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
static float tp_a[PX_MAX_BLOCK] PX_LO(tp_a);           /* path A's, to the second core. With NAM (never both): the path beside it, a block late (px_engine_part) */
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
        tail_item_run(tp.e, &tp.it[i], tp_b, tp_a, PX_MAX_BLOCK);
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
static __attribute__((noinline)) void tail_run(px_engine *e, const tail_item *it, int nt, float *xb, float *xs, int n, int want)
{
    if (tp.st == TP_NEW) tp.st = want ? TP_ON : TP_OFF;
    if (tp.st != TP_OFF) tail_join();
    if (want && tp.st == TP_ON) {
        tp.stick = 1;
        for (int k = 0; k < n; k++) { const float x = xb[k]; xb[k] = tp_b[k]; tp_b[k] = x; }
        if (px_tail_fail) return;
        tp.e = e; tp.n = nt; tp.mask = 0;
        for (int i = 0; i < nt; i++) {
            tp.it[i] = it[i];
            if (it[i].b == TAIL_MERGE) memcpy(tp_a, xs, sizeof tp_a); else tp.mask |= 1u << it[i].b;
        }
        const uint32_t q = tp.req + 1u;
        tp.check = TP_CHECK(q, nt);
        PXN_SYNC();
        tp.req = q;
        PXN_SYNC();
        return;
    }
    for (int i = 0; i < nt; i++) tail_item_run(e, &it[i], xb, xs, n);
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
/* What each type costs at its default settings, in thousands of cycles a block of 64 (575 is all of a core at 396 MHz, 522 at 360): estimated from
 * the simulated chip with the build's compiler (docs/research/OPTIMISATION-PLAN.md); it agrees with the pedal's own figures to a point or two. 0: a
 * retired type, or one with a bank (tail_bank). AMP 8, NAM: a frozen amp. Fixed figures, not the time measured while playing: a preset has the same latency every time */
#define TAIL_BASE 10                                   /* the chain with nothing on */
#define TAIL_VALVE 30
#define TAIL_HEAVY 280                                 /* over this (about half a core) the chain is shared... */
#define TAIL_WORTH 40                                  /* ...when at least this much can go over */
static const uint8_t TAIL_COST[PX_NBLK][23] = {
    [PX_B_GATE] = {[0] = 1, [3] = 5, [4] = 8},
    [PX_B_COMP] = {[0] = 3, [1] = 3, [2] = 3, [3] = 4},
    [PX_B_PITCH] = {[0] = 15, [1] = 44, [11] = 112, [12] = 61, [14] = 113},
    [PX_B_SFX] = {[2] = 7, [3] = 1, [4] = 3, [5] = 8, [21] = 84},
    [PX_B_EQ] = {[0] = 1, [1] = 1, [2] = 1},
    [PX_B_MOD] = {[0] = 11, [1] = 16, [2] = 10, [3] = 20, [4] = 6, [5] = 12, [6] = 3, [7] = 6, [8] = 5, [9] = 20, [10] = 9},
    [PX_B_DRIVE] = {[0] = 72, [2] = 31, [5] = 48, [6] = 50, [7] = 50, [8] = 60, [9] = 56, [10] = 66, [11] = 81, [12] = 92},
    [PX_B_FILTER] = {[0] = 4, [1] = 4, [2] = 5, [3] = 23, [4] = 5},
    [PX_B_BST] = {[1] = 24, [2] = 26, [4] = 7, [6] = 18, [7] = 21, [8] = 57, [9] = 8},
    [PX_B_AMP] = {[0] = 82, [1] = 127, [2] = 130, [3] = 147, [4] = 146, [5] = 126, [6] = 150, [7] = 145, [8] = 145, [9] = 145, [10] = 130},
    [PX_B_CAB] = {[0] = 31, [1] = 31, [2] = 28, [3] = 28, [4] = 30, [5] = 28, [6] = 3, [7] = 47},
    [PX_B_DELAY] = {[0] = 17, [1] = 21, [2] = 21, [3] = 22, [4] = 27, [5] = 19, [6] = 23, [7] = 23},
    [PX_B_REVERB] = {[0] = 51, [1] = 51, [2] = 51, [3] = 41, [4] = 55, [5] = 64, [6] = 57, [7] = 49},
};
static inline int tail_cost(const px_preset_t *p, int b) { return p->type[b] < 23 ? TAIL_COST[b][p->type[b]] : 0; }
static int tail_bank(const px_preset_t *p)             /* an octave or a synth the two cores share */
{
    const int st = p->type[PX_B_SYN], pt = p->type[PX_B_PITCH] % PX_PIT_COUNT;
    return (p->on[PX_B_SYN] && (px_syn_bs(st) || st == PX_SYN_HAMMOND2 || st == PX_SYN_MONO)) ||
           (p->on[PX_B_DRIVE] && p->type[PX_B_DRIVE] % PX_DRV_COUNT == PX_DRV_OCTFUZZ) ||
           (p->on[PX_B_SFX] && p->type[PX_B_SFX] == PX_SFX_FEEDBACK) ||
           (p->on[PX_B_PITCH] && (pt == PX_PIT_POLYOCT_HQ || pt == PX_PIT_POG_HQ || pt == PX_PIT_LOWEST_HQ || pt == PX_PIT_SMARTHARM || pt == PX_PIT_DETUNE));
}
static int tail_heavy(const px_engine *e)              /* too much for one core, and enough of it at the chain's end */
{
    const px_preset_t *p = &e->run;
    const int rt = p->rt_split && px_routing_ok(p, e->ord), sp = rt ? p->rt_split : 0, lo = rt ? p->rt_merge : 0;
    int all = TAIL_BASE + (p->valve_on ? TAIL_VALVE : 0), end = 0, in[2] = {1, 1};   /* (path A, or no paths; path B) */
    for (int i = PX_NBLK - 1; i >= 0; i--) {
        const int b = e->ord[i];
        if (b != PX_B_GATE && !p->on[b]) continue;
        const int pb = i < lo && i >= sp && px_rt_branch_b(p, b);
        if (i < sp || (i >= lo && !tail_kind(b))) in[0] = in[1] = 0;   /* (before the split; or after the merge: it holds both paths here) */
        else if (!tail_kind(b)) in[pb] = 0;
        const int c = tail_cost(p, b);
        all += c; if (in[pb]) end += c;
    }
    return all >= TAIL_HEAVY && end >= TAIL_WORTH;
}
/* does this preset's chain gain from it: a bank or a heavy chain, and one of the restored blocks after it, NAM not chosen.
 * Once it has, it stays for this preset: an octave on a footswitch then costs no crossfade, and the latency stays the same */
int px_engine_tail_wants(const px_engine *e)
{
    const px_preset_t *p = &e->run;
    if (p->type[PX_B_AMP] == PX_AMP_NAM) return 0;     /* (its rings and its queue are in the way, also with the AMP off) */
    if (!(p->on[PX_B_AMP] | p->on[PX_B_CAB] | p->on[PX_B_DELAY] | p->on[PX_B_REVERB])) return 0;
    if (tp.stick) return 1;
    return tail_bank(p) || tail_heavy(e);
}
#else
static inline void tail_join(void) { }
#endif
