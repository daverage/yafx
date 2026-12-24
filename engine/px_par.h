/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: one way to run a band loop on two cores (0.19.9). Included by px_erb_par.h (PX_WP4_ERB), after the fork and join hooks.
 *
 * An effect whose work is a set of independent items (bands, lags, voices) writes one function per pass, "do item i", and calls px_par_pass:
 *   - the master runs items [0, m), the second core [m, nb), at the same time (px_wp4_fork / px_wp4_join: the firmware's mailbox; none on the host, where the
 *     master runs both ranges itself, so the host tests cover the same code);
 *   - if the helper is lost, the master finishes the items it had not finished (the helper counts each one it completes); an item is run whole or not at all,
 *     so it must keep its result in its own state and write it back last;
 *   - helper = 1 tells the item it runs in the second core's range (also when the master finishes it): work on a private copy of any state two cores could
 *     both write (a byte of a packed array: two cores never write one 32-bit word), copied in before the pass and back after it;
 *   - the split point m is adapted every 16 blocks from the two cores' times (the rule of px_audio.h wp4_after).
 * What an effect keeps for itself: the order its sums are added in (so the output stays bit for bit the single-core loop's), any serial step between two passes
 * (a prefix over the items), and its scratch. One job at a time (one mailbox). Tests: tests/engine/bs_par_test.c.
 *
 *   unsigned m = px_par_split(&ad, nb);
 *   px_par_pass(item_a, ctx, nb, m, &ad);       // ... a serial step ...
 *   px_par_pass(item_b, ctx, nb, m, &ad);
 *   px_par_adapt(&ad, nb, m);                   // once a block
 */
#pragma once
typedef void (*px_par_item_fn)(void *ctx, unsigned lo, unsigned hi, int helper, volatile uint32_t *done);   /* a range of items: see PX_PAR_RANGE */
/* An effect writes its item function as `static inline __attribute__((always_inline)) void item(void *ctx, unsigned i, int helper)` and makes the range function
 * the passes call with PX_PAR_RANGE(name, item): the loop over the items is then in one function and the per-item call is gone (0.19.10; it cost 0.3 to 0.8 points).
 * done (the helper's count of finished items, relative to lo) is 0 on the master. */
#define PX_PAR_RANGE(name, item) \
    static void name(void *ctx, unsigned lo, unsigned hi, int helper, volatile uint32_t *done) \
    { for (unsigned i = lo; i < hi; ++i) { item(ctx, i, helper); if (done) *done = i + 1u - lo; } }
typedef struct { uint32_t m, dsum, csum, nblk; } px_par_ad_t;   /* the split point, and what the last blocks' timings add up to */
#define PX_PAR_AD(m0) { (m0), 0u, 0u, 0u }
static struct {
    px_par_item_fn fn; void *ctx;
    volatile uint32_t lo, hi, done, tb1;                /* the helper's range, how many of its items are finished, its clock at the end (px_clock; 0 on the host) */
} px_par_job;
void px_par_lane(uint32_t arg)                          /* on the second core */
{
    (void)arg;
    px_par_job.fn(px_par_job.ctx, px_par_job.lo, px_par_job.hi, 1, &px_par_job.done);
    px_par_job.tb1 = px_clock ? px_clock() : 0u;
}
static inline unsigned px_par_split(const px_par_ad_t *ad, unsigned nb) { return ad->m > nb ? nb : ad->m; }
static __attribute__((noinline)) void px_par_pass(px_par_item_fn fn, void *ctx, unsigned nb, unsigned m, px_par_ad_t *ad)
{
    px_par_job.fn = fn; px_par_job.ctx = ctx;
    const uint32_t a0 = px_clock ? px_clock() : 0u;
    int forked = 0;
    if (m < nb) {
        px_par_job.lo = m; px_par_job.hi = nb; px_par_job.done = 0; px_par_job.tb1 = 0;
        if (px_wp4_fork && px_wp4_fork(px_par_lane, 0u)) forked = 1;
    }
    fn(ctx, 0u, m, 0, 0);
    const uint32_t a1 = px_clock ? px_clock() : 0u;
    if (m < nb) {
        unsigned fin = 0;
        if (forked) fin = px_wp4_join() < 0 ? px_par_job.done : nb - m;
        fn(ctx, m + fin, nb, 1, 0);
        if (forked && fin == nb - m && px_clock && px_par_job.tb1) {
            const uint32_t tm = a1 - a0, th = px_par_job.tb1 - a0;
            ad->dsum += th - tm;
            ad->csum += tm / (m ? m : 1u) + th / (nb - m);
        }
    }
}
static void px_par_adapt(px_par_ad_t *ad, unsigned nb, unsigned m)
{
    if (m >= nb || ++ad->nblk < 16u) return;
    int32_t step = (int32_t)ad->dsum / (int32_t)(ad->csum ? ad->csum : 1u);
    if (step > 3) step = 3; else if (step < -3) step = -3;
    int32_t nm = (int32_t)m + step;
    if (nm < 2) nm = 2; else if (nm > (int32_t)nb - 2) nm = (int32_t)nb - 2;
    ad->m = (uint32_t)nm; ad->dsum = ad->csum = ad->nblk = 0;
}
