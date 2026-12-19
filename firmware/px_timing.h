/* SPDX-License-Identifier: GPL-3.0-only
 * RANKED-UPDATES 26: a bounded record of how long the DSP block takes, per audio block, in % of its interval (A_BUDGET): a histogram in
 * 5 % bins (the last bin is 120 % and over), a count and the largest value. One increment per block in the audio path; the percentiles
 * are read outside it. Covers the DSP block (a_commit, the engine, dsp_out) on whichever core runs it: the interrupt entry, the
 * hand-over to the second core and the join wait are not in it yet (board work). */
#pragma once
#include <stdint.h>
#define PT_BINS 25u
static uint32_t pt_bin[PT_BINS], pt_n, pt_max;
static inline void pt_add(uint32_t pct)
{
    const uint32_t b = pct / 5u;
    pt_bin[b < PT_BINS ? b : PT_BINS - 1u]++;
    pt_n++;
    if (pct > pt_max) pt_max = pct;
}
static uint32_t pt_pctl(uint32_t permille)             /* the load (%) the block time stayed at or under for permille / 1000 of the blocks (the bin's upper edge) */
{
    if (!pt_n) return 0;
    const uint32_t need = (uint32_t)(((uint64_t)pt_n * permille + 999u) / 1000u);
    uint32_t acc = 0;
    for (uint32_t b = 0; b < PT_BINS; b++) { acc += pt_bin[b]; if (acc >= need) return b + 1 < PT_BINS ? (b + 1u) * 5u : pt_max; }
    return pt_max;
}
static void pt_reset(void) { for (uint32_t b = 0; b < PT_BINS; b++) pt_bin[b] = 0; pt_n = pt_max = 0; }
