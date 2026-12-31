/* SPDX-License-Identifier: GPL-3.0-only
 * The level training (engine/px_train.h) as the pedal's page and the web editor run it: who started it, what it switches on when it is done, the
 * baseline into the global settings. Needs st_cfg.g and audio_globals. */
#pragma once
enum { LT_NOBODY, LT_PEDAL, LT_EDITOR };
static uint8_t lt_by, lt_want;                         /* who runs it (LT_*); PX_TRN_*: what to switch on at the end */

#define LT_NOISE 4u                                    /* lt_want: this is SYNTH NOISE's (0.25.0), not the level training */
static void lt_noise(uint8_t by) { lt_by = by; lt_want = LT_NOISE; px_train_start(2); }
static void lt_start(uint8_t by, uint8_t want) { lt_by = by; lt_want = want & (PX_TRN_LVL | PX_TRN_LIM); px_train_start(1); }
static void lt_stop(void) { if (lt_by) px_train_start(0); lt_by = LT_NOBODY; }
/* the settings agree with each other: TRAINED needs a baseline and its control on; the trained limiter keeps the -0.5 dB ceiling over its own */
static void lt_fix(void)
{
    px_global_t *g = &st_cfg.g;
    g->trn &= PX_TRN_LVL | PX_TRN_LIM;
    if (!px_trained(g)) g->trn = g->nl = g->np = g->lp = 0;
    px_lvl_fix(g);
    if (!g->lvl) g->trn &= (uint8_t)~PX_TRN_LVL;
    if (g->lim != 1u) g->trn &= (uint8_t)~PX_TRN_LIM;
}
/* where it is (the page and the editor ask); at the end, once: the baseline kept, what was asked for on, the corrections learned at the old one forgotten.
 * 1: the settings changed just now */
static int lt_service(px_train_t *t)
{
    px_train_get(t);
    if (!lt_by || (t->state != PX_TRAIN_DONE && t->state != PX_TRAIN_LEARNED)) return 0;
    px_global_t *g = &st_cfg.g;
    lt_by = LT_NOBODY;
    if (t->state == PX_TRAIN_LEARNED) { g->nf = t->nl; audio_globals(g); return 1; }
    g->nl = t->nl; g->np = t->np; g->lp = t->lp;
    if ((lt_want & PX_TRN_LVL) && !g->lvl) g->lvl = 1;
    if (lt_want & PX_TRN_LIM) g->lim = 1;
    g->trn |= lt_want;
    lt_fix();
    px_learn_clear();
    audio_globals(g);
    return 1;
}
