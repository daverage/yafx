/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the DSP load safeguard, in stages (v75). One judgement per audio block, from the block's load:
 *   over the limit for SHED_AT blocks in a row  ->  the heaviest block is switched off (px_engine_shed: a fade, the preset unchanged); up to SHED_MAX
 *                                                   blocks per preset, then SHED_WAIT blocks in which the load is not judged (the fade, then it settles)
 *   still over for 8 blocks in a row (or nothing left to shed)  ->  BYPASS, the dry guitar (what the safeguard always did)
 * Host-testable: tests/shedsim.c runs it against simulated loads. px_audio.h calls px_shed_judge from dsp_load. */
#pragma once
#include <stdint.h>
#include <string.h>
#include "px_dsp.h"

#define SHED_AT   4u                                    /* blocks over the limit in a row before a block is shed */
#define SHED_MAX  3u                                    /* blocks shed per preset before the BYPASS */
#define SHED_WAIT 12u                                   /* blocks to wait after a shed (the fade is 16 ticks = 8 blocks) */
#define SHED_BYP  8u                                    /* blocks over the limit in a row before the BYPASS */
#define SHED_BACK_LIM    70u                            /* D4: a shed block comes back when the load plus its cost would still be this % or less ... */
#define SHED_BACK_BLOCKS 700u                           /* ... for this many blocks in a row (about 2 s) */
#define SHED_WATCH       3500u                          /* a block shed again within this many blocks (about 10 s) of coming back stays off until the preset changes */
#define SHED_LATE_N      3u                             /* 0.19.1: late calls (one 64-frame call over its own time: a click) within the window below before a block is shed ... */
#define SHED_LATE_WIN    350u                           /* ... about 1 s of judged pairs: the average of a pair hides a single call over the limit, which is what clicks */
typedef struct { uint8_t over, grace, npre, ln; uint32_t total, lfirst; uint16_t calm, locked; uint32_t clk, back_at[PX_NBLK]; uint8_t cost[PX_NBLK]; } px_shed_t;
enum { PX_SHED_NONE, PX_SHED_DID, PX_SHED_BYPASS, PX_SHED_BACK };

static void px_shed_reset(px_shed_t *s) { s->ln = 0; s->lfirst = 0; s->over = 0; s->grace = 0; s->npre = 0; s->calm = 0; s->locked = 0; s->clk = 0; memset(s->back_at, 0, sizeof s->back_at); memset(s->cost, 0, sizeof s->cost); }
/* D4: what shedding block b saves, in per cent of the block time: the load it was shed at, shared out by the blocks' own timings (an over-estimate,
 * as the firmware's own work is in the load too, which is the safe way round for deciding to bring it back) */
static uint8_t px_shed_cost(const px_engine *e, int b, uint32_t pct)
{
    float sum = 0.0f;
    for (int k = 0; k < PX_NBLK; k++) if (k != PX_B_GATE && e->run.on[k] && !(e->shed >> k & 1)) sum += e->pfs[k];
    const float c = sum > 0.0f ? (float)pct * e->pfs[b] / sum : (float)pct;
    return (uint8_t)(c < 1.0f ? 1.0f : c > 100.0f ? 100.0f : c);
}
/* the heaviest block off, its cost remembered (the player's lock on one that came back and went again soon); 1 if one was shed */
static int px_shed_one(px_shed_t *s, px_engine *e, uint32_t pct)
{
    const int b = px_engine_heaviest(e);
    if (b < 0) return 0;
    s->cost[b] = px_shed_cost(e, b, pct);
    if (s->back_at[b] && s->clk - s->back_at[b] < SHED_WATCH) s->locked |= (uint16_t)(1u << b);
    px_engine_shed(e, b); s->total++; s->npre++; s->grace = (uint8_t)SHED_WAIT; s->over = 0; s->ln = 0;
    return 1;
}
/* pct: this block's load in per cent of its time; lim: the limit (85). Returns what was done.
 * D4: a block shed for the load comes back by itself after about 2 s in which the load plus its cost stays at 70 % or less (the cheapest first); one that
 * is shed again within about 10 s of coming back stays off (until the preset changes or the player brings it back), so it cannot flap. */
static int px_shed_judge(px_shed_t *s, px_engine *e, uint32_t pct, uint32_t lim)
{
    s->clk++;
    if (s->grace) { s->grace--; s->over = 0; return PX_SHED_NONE; }
    if (pct <= lim) {
        s->over = 0;
        if (!e->shed) { s->calm = 0; return PX_SHED_NONE; }
        int c = -1;
        for (int b = 0; b < PX_NBLK; b++) if ((e->shed >> b & 1) && !(s->locked >> b & 1) && (c < 0 || s->cost[b] < s->cost[c])) c = b;
        if (c < 0 || pct + s->cost[c] > SHED_BACK_LIM) { s->calm = 0; return PX_SHED_NONE; }
        if (++s->calm < SHED_BACK_BLOCKS) return PX_SHED_NONE;
        px_engine_unshed1(e, c); s->calm = 0; s->back_at[c] = s->clk; if (s->npre) s->npre--;
        s->grace = (uint8_t)SHED_WAIT;
        return PX_SHED_BACK;
    }
    s->calm = 0;
    s->over++;
    if (s->over >= SHED_AT && s->npre < SHED_MAX && px_shed_one(s, e, pct)) return PX_SHED_DID;
    return s->over >= SHED_BYP ? PX_SHED_BYPASS : PX_SHED_NONE;
}
/* 0.19.1: one call that ran over its own time (a click). SHED_LATE_N of them within about 1 s shed the heaviest block at once: the judge above
 * works on the average of a pair of calls and wants 4 pairs in a row over the limit, so a preset whose heavy calls come in lumps (Bass Sim beside Mono Synth)
 * clicked 7 to 24 times before it was shed. load: the smoothed load now, for the cost to remember. Not in the grace after a shed. */
static int px_shed_late(px_shed_t *s, px_engine *e, uint32_t load)
{
    if (s->grace) return PX_SHED_NONE;
    if (!s->ln || s->clk - s->lfirst > SHED_LATE_WIN) { s->lfirst = s->clk; s->ln = 0; }
    if (++s->ln < SHED_LATE_N || s->npre >= SHED_MAX) return PX_SHED_NONE;
    s->ln = 0;
    return px_shed_one(s, e, load < 85u ? 85u : load) ? PX_SHED_DID : PX_SHED_NONE;
}
