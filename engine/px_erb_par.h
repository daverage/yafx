/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket WP4 design B: the ERB bank of POLY OCTAVE (the preset "POLY OCTAVES": POLY OCTAVE's bank, erb_bank_t with SPLIT = 1)
 * run by two cores. Research flag PX_WP4_ERB, default 0: nothing here is compiled into the release; included by px_erb.h.
 * Design and measurements: docs/research/WP4-IMPLEMENTATION.md.
 *
 * What is independent, and what is not (erb_bank_t, the 36-band layout, 16 bank steps per 64-sample call):
 *   - A, the input half-bands (44.1 -> 11.025 kHz) and C, the output half-bands, read and write disjoint rings and the bank never feeds
 *     back into its own input within a call (the voices' levels change only in px_tick), so a call can run A over all its samples, the
 *     bank over all its steps, then C. Same operations, same operands, another interleaving. Serial, on the master.
 *   - Every band owns its filter state, smoothed level and phase. Neighbouring bands share their previous levels with pog_weights.
 *   The bank runs in two parallel passes, each split by bands:
 *     B1  filter the input and store each band's real, imaginary, power, inverse root and smoothed level.
 *     B2  refresh pg1/pg2 from the history, then render the octave terms. RANGE tapers each band's -1 contribution.
 *     --  master: the helper's terms added to the sums in band order, then the closing expression and the voicing filters (pog_bq).
 *   Every float operation is the single-core bank's, on the same operands, so the output is bit-identical for every split m
 *   (tests/engine/wp4_erb_test.c). The helper's range works on private copies of the byte state (half_phase, quarter: two cores never
 *   write one 32-bit word) and writes each band back when the band is finished, so a helper that dies leaves whole bands only and the
 *   master finishes from the first unfinished band.
 * Supported: POLY OCTAVE / POLYOCT HQ, and (after v0.11.0) POG OCTAVE HQ with its upper voices (the 2', 2 2/3' and 8' shares and OCT +2: B2's
 * XV = 1; its onset path is pitch_run's own, outside the bank). XV's three more terms per band go in planes a POG call leaves free: an extra history plane, the -24 terms,
 * and the power's, which XV's B2 works out again from real and imag (so a range can be done twice).
 * No lowest-note selection here (LOWEST OCTAVE HQ has its own pair of passes, lw_octaves_par below). Anything else takes the single-core path.
 */
#pragma once
#if !PX_WP4_ERB
#error "px_erb_par.h is the WP4 flag's"
#endif
#if defined(ERB_HOST_EXPERIMENTS) || defined(PX_LOWEST_HOST) || defined(PX_LOWSIG_HOST) || ERB_UP_GEO
#error "PX_WP4_ERB supports the pedal's bank only (no host experiment hooks, no ERB_UP_GEO)"
#endif

#define ERB_L_STEPS 17                                  /* a 64-sample call has 16 bank steps */
#define ERB_L_NB ERB_P_BANDS                            /* 36 */
_Static_assert(ERB_P_BANDS == PX_WP4_BANDS, "px_dsp.h PX_WP4_BANDS");
_Static_assert(ERB_L_NB % 6 == 0, "a band's refresh comes round every ERB_L_NB / 6 steps");
#ifndef PX_WP4_M
#define PX_WP4_M 14u                                    /* the first band of the helper's range at the start (the firmware adapts it) */
#endif
enum { ERB_H_R, ERB_H_I, ERB_H_PW, ERB_H_IV, ERB_H_UE, ERB_H_UP2, ERB_H_N };       /* the history: real, imag, power, 1/|z| factor, up_env, scratch for the +2 term */
enum { ERB_T_R1 = ERB_H_N, ERB_T_R2, ERB_T_L, ERB_T_L2, ERB_H_ROWS };              /* the helper's terms: the +1's two adds, the -1, the -24 */
#define ERB_BS_NT 9                                     /* v107: the bank synth's terms per band and step (px_banksyn.h) */
_Static_assert(ERB_BS_NT <= ERB_H_ROWS, "the bank synth's terms fit the history's room");

typedef struct {
    px_erb_octave *st;
    float range, up, down, down2, dsq;
    float up2, up3, mid8;                               /* POG OCTAVE HQ: the levels of the 4th, 3rd and 1st multiples */
    uint32_t xv;                                        /* any of them plays */
    uint32_t nsteps, use_down, use_down2, pk0, phase;
    float bx[ERB_L_STEPS], bout[ERB_L_STEPS];
    float acc[6][ERB_L_STEPS];                          /* the sums: raised, lowered, lowered2; XV: raised2, raised3, mid8 */
    float ue0[ERB_L_NB];                                /* up_env at the call's start (the first refresh reads it) */
    union {                                             /* v107: one block's scratch, shared with the bank synths' split (px_banksyn.h): one bank runs at a time */
        float h[ERB_L_NB][ERB_H_ROWS][ERB_L_STEPS];     /* the history and the helper's terms, a band's rows side by side: within reach of one pointer's short offsets */
        float bst[ERB_BS_NT][ERB_L_NB][ERB_L_STEPS];    /* a term, a band, a step: the octaver and LOWEST OCTAVE HQ (and MONO SYNTH's scratch) */
        float bsq[ERB_L_NB][2][ERB_L_STEPS];            /* the bank synths' terms, a band's two rows side by side (px_banksyn.h) */
    };
    uint32_t hp[ERB_L_NB], qt[ERB_L_NB];                /* the helper's byte state, widened */
    volatile uint32_t lo, hi, done;                     /* the helper's range, and how many of its bands are finished (in this pass) */
    volatile uint32_t tb0, tb1;                         /* the helper's clock at the start and end of its pass (px_clock; 0 on the host) */
} erb_l_job;
static erb_l_job px_wp4_job PX_POOL_TAIL(wp4job);
px_wp4_stat_t px_wp4_stat;

/* the firmware's hands: post a function to the second core (1 = taken) and wait for it (0 = done, < 0 = it failed). Both none on the host:
 * the master then runs both ranges itself, one after the other (the same code, so the host tests cover it) */
int (*px_wp4_fork)(void (*fn)(uint32_t), uint32_t arg);
int (*px_wp4_join)(void);
uint32_t px_wp4_m = PX_WP4_M;
#ifndef PX_WP4_ON_DEFAULT
#define PX_WP4_ON_DEFAULT 0                              /* (a host build can run every harness in the two-range mode: -DPX_WP4_ON_DEFAULT=1) */
#endif
int px_wp4_on = PX_WP4_ON_DEFAULT;                       /* set by the caller that runs the engine as the master (the firmware, a block at a time; the host test) */
#include "px_par.h"                                     /* 0.19.9: the shared two-core band loop (fork, join, fallback, split adaptation) */

#define ERB_ROW(r) ((r) * ERB_L_STEPS)                  /* a row of a band, from the pointer to its step in row 0 */
/* B1: bands [lo, hi) over all the call's steps. helper = 1: the second core's (counts its finished bands in j->done) */
static __attribute__((noinline)) void erb_l_b1(erb_l_job *j, unsigned lo, unsigned hi, const int helper)
{
    px_erb_octave *const s = j->st;
    const int n = (int)j->nsteps;
    for (unsigned i = lo; i < hi; ++i) {
        const px_erb_band *const b = &erb_pband[i];
        float z1r = s->z1[i].r, z1i = s->z1[i].i, z2r = s->z2[i].r, z2i = s->z2[i].i, ue = s->up_env[i];
        float (*const q)[ERB_L_STEPS] = j->h[i];
        for (int k = 0; k < n; ++k) {
            const float x = j->bx[k];
            const float real = b->b0 * x + z1r;
            const float imag = z1i;
            z1r = b->b1.r * x - (b->a1.r * real - b->a1.i * imag) + z2r;
            z1i = b->b1.i * x - (b->a1.r * imag + b->a1.i * real) + z2i;
            z2r = b->b2.r * x - (b->a2.r * real - b->a2.i * imag);
            z2i = b->b2.i * x - (b->a2.r * imag + b->a2.i * real);
            const float rr = real * real, ii = imag * imag, power = rr + ii + 1e-24f;
            const float inv = erb_inverse_root(power);
            const float lvl = power * inv, prev = ue;
            ue += (lvl - prev) * (lvl > prev ? ERB_UP_ATTACK : ERB_UP_RELEASE);
            q[ERB_H_R][k] = real; q[ERB_H_I][k] = imag; q[ERB_H_PW][k] = power; q[ERB_H_IV][k] = inv;
            q[ERB_H_UE][k] = ue;
        }
        s->z1[i].r = z1r; s->z1[i].i = z1i; s->z2[i].r = z2r; s->z2[i].i = z2i; s->up_env[i] = ue;
        if (helper) j->done = i + 1u - j->lo;
    }
}

/* B2: bands [lo, hi) over all the call's steps. store = 1: the second core's range (its terms stored, byte state private) */
PX_AINL static inline void erb_l_b2_t(erb_l_job *j, unsigned lo, unsigned hi, const int store, const int XV)
{
    px_erb_octave *const s = j->st;
    const int n = (int)j->nsteps, use_down = (int)j->use_down, use_down2 = XV ? 0 : (int)j->use_down2;
    const int use_up2 = XV && j->up2 != 0.0f, use_up3 = XV && j->up3 != 0.0f;
    const float dsq = j->dsq;
    for (unsigned i = lo; i < hi; ++i) {
        const float floor2 = erb_p_floor2[i], weight = j->range + 0.5f - (float)i;
        const int up2 = use_up2 && (int)i < erb_p_up2_n, up3 = use_up3 && (int)i < erb_p_up3_n, has2 = use_down2 && floor2 > 0.0f, hasl = use_down && weight > 0.0f;
        float pg1 = s->pg1[i], pg2 = s->pg2[i];
        unsigned phase = store ? j->hp[i] : s->half_phase[i], quarter = store ? j->qt[i] : s->quarter[i];
        /* pog_weights refreshes six bands a step, from pk0 on: this band's turn is every sixth step, and the loop below runs from one to the next */
        int turn = (int)((i >= j->pk0 ? i - j->pk0 : i + ERB_L_NB - j->pk0) / 6u);   /* (pk0 < ERB_L_NB: no modulo) */
        float *q = j->h[i][0];
        for (int k = 0; k < n;) {
            if (k == turn) {                                    /* from its and its neighbours' up_env of the step before */
                const float l = i > 0 ? (k ? j->h[i - 1][ERB_H_UE][k - 1] : j->ue0[i - 1]) : 0.0f;
                const float r = i + 1 < ERB_L_NB ? (k ? j->h[i + 1][ERB_H_UE][k - 1] : j->ue0[i + 1]) : 0.0f;
                const float nbv = l > r ? l : r, u = k ? j->h[i][ERB_H_UE][k - 1] : j->ue0[i];
                float gp = 1.0f;
                if (nbv > 1e-6f && u < POG_PK_HI * nbv)
                    gp = u <= POG_PK_LO * nbv ? 0.0f : (u - POG_PK_LO * nbv) * erb_inverse_root(nbv * nbv) * (1.0f / (POG_PK_HI - POG_PK_LO));
                pg1 = gp * erb_p_w1[i]; pg2 = gp * erb_p_w2[i];
                turn += ERB_L_NB / 6;
            }
            const int end = turn < n ? turn : n;
          for (; k < end; ++k, ++q) {
            const float real = q[ERB_ROW(ERB_H_R)], imag = q[ERB_ROW(ERB_H_I)], inv = q[ERB_ROW(ERB_H_IV)];
            const float rr = real * real, ii = imag * imag;
            const float power = XV ? rr + ii + 1e-24f : q[ERB_ROW(ERB_H_PW)];   /* (B1's expression) */
            const float lvl = power * inv;
            float w = q[ERB_ROW(ERB_H_UE)] * ERB_UP_TRIM;
            if (w > ERB_UP_CAP * lvl) w = ERB_UP_CAP * lvl;
            const float c2 = (rr - ii) * inv * inv;
            const float t1 = w * c2;
            const float t2 = w * c2 * (pg1 - 1.0f);
            float tu2 = 0.0f, tu3 = 0.0f, tm8 = 0.0f;
            if (XV) {                                           /* erb_bank_t's POG voices */
                tm8 = w * real * inv;
                if (up2) tu2 = pg2 * w * (2.0f * c2 * c2 - 1.0f);
                if (up3) tu3 = tm8 * (2.0f * c2 - 1.0f);
            }
            const unsigned negative = imag < 0.0f;
            if (real < 0.0f && (phase & 1) != negative) quarter = (quarter + (negative ? 1 : 3)) & 3;
            float tl2 = 0.0f;
            if (has2) {
                const unsigned kq = quarter;
                const float hc = 0.5f + 0.5f * real * inv;
                const float hh = hc > 0.0f ? hc * erb_inverse_root(hc + 1e-30f) : 0.0f;
                const float qc = 0.5f + 0.5f * ((kq & 1) ? -hh : hh);
                const float qa = qc > 0.0f ? qc * erb_inverse_root(qc + 1e-30f) : 0.0f;
                const float sign = kq == 0 ? 1.0f : kq == 2 ? -1.0f : ((kq == 1) == (negative != 0) ? 1.0f : -1.0f);
                tl2 = power * inv * sign * qa * floor2;
            }
            if (real < 0.0f && (phase & 1) != negative) phase ^= 2;
            phase = (phase & 2) | negative;
            float tl = 0.0f;
            if (hasl) {
                const float half_cosine_squared = 0.5f + 0.5f * real * inv;
                const float squared = half_cosine_squared > 0.0f ? power * half_cosine_squared + 1e-30f : 1e-30f;
                float sample = squared * erb_inverse_root(squared);
                sample *= 1.0f + dsq * (1.0f - half_cosine_squared);
                if (weight < 1.0f) sample *= weight;
                tl = (phase & 2) ? -sample : sample;
            }
            if (store) {
                q[ERB_ROW(ERB_T_R1)] = t1; q[ERB_ROW(ERB_T_R2)] = t2; q[ERB_ROW(ERB_T_L)] = tl;
                if (XV) { q[ERB_ROW(ERB_H_UP2)] = tu2; q[ERB_ROW(ERB_T_L2)] = tu3; q[ERB_ROW(ERB_H_PW)] = tm8; }
                else q[ERB_ROW(ERB_T_L2)] = tl2;
            } else {
                j->acc[0][k] = j->acc[0][k] + t1 + t2;
                if (hasl) j->acc[1][k] += tl;
                if (has2) j->acc[2][k] += tl2;
                if (XV) { j->acc[3][k] += tu2; j->acc[4][k] += tu3; j->acc[5][k] += tm8; }
            }
          }
        }
        s->pg1[i] = pg1; s->pg2[i] = pg2;
        if (store) { j->hp[i] = phase; j->qt[i] = quarter; j->done = i + 1u - j->lo; }
        else { s->half_phase[i] = (uint8_t)phase; s->quarter[i] = (uint8_t)quarter; }
    }
}
static __attribute__((noinline)) void erb_l_b2(erb_l_job *j, unsigned lo, unsigned hi, const int store) { erb_l_b2_t(j, lo, hi, store, 0); }
static __attribute__((noinline)) void erb_l_b2x(erb_l_job *j, unsigned lo, unsigned hi, const int store) { erb_l_b2_t(j, lo, hi, store, 1); }
static void erb_l_helper(uint32_t arg)                  /* on the second core: its range of bands, in the pass the job names (px_wp4_lane_b) */
{
    (void)arg;
    erb_l_job *const j = &px_wp4_job;                    /* (the one job: a 32-bit argument cannot carry a host pointer) */
    j->tb0 = px_clock ? px_clock() : 0u;
    if (j->phase == 0) erb_l_b1(j, j->lo, j->hi, 1); else if (j->xv) erb_l_b2x(j, j->lo, j->hi, 1); else erb_l_b2(j, j->lo, j->hi, 1);
    j->tb1 = px_clock ? px_clock() : 0u;
}
void px_wp4_lane_b(uint32_t arg) { erb_l_helper(arg); }

/* one pass: the master's range [0, m) and the helper's [m, nb), the join; the master finishes whatever the helper did not */
static __attribute__((noinline)) void erb_l_pass(erb_l_job *j, unsigned m, const int phase)
{
    const unsigned nb = ERB_L_NB;
    j->phase = (uint32_t)phase;
    j->tb0 = j->tb1 = 0u;
    px_wp4_stat.a0[phase] = px_clock ? px_clock() : 0u;
    int forked = 0;
    if (m < nb) {
        if (phase) for (unsigned i = m; i < nb; ++i) { j->hp[i] = j->st->half_phase[i]; j->qt[i] = j->st->quarter[i]; }
        j->lo = m; j->hi = nb; j->done = 0;
        if (px_wp4_fork && px_wp4_fork(px_wp4_lane_b, 0u)) { forked = 1; px_wp4_stat.posted++; }
    }
    if (!phase) erb_l_b1(j, 0, m, 0); else if (j->xv) erb_l_b2x(j, 0, m, 0); else erb_l_b2(j, 0, m, 0);
    px_wp4_stat.a1[phase] = px_clock ? px_clock() : 0u;
    unsigned fin = 0;
    if (m < nb) {
        if (forked) fin = px_wp4_join() < 0 ? j->done : nb - m;
        px_wp4_stat.j1[phase] = px_clock ? px_clock() : 0u;
        if (fin < nb - m) {
            px_wp4_stat.fell++;
            if (!phase) erb_l_b1(j, m + fin, nb, 0); else if (j->xv) erb_l_b2x(j, m + fin, nb, 1); else erb_l_b2(j, m + fin, nb, 1);
        }
    } else px_wp4_stat.j1[phase] = px_wp4_stat.a1[phase];
    px_wp4_stat.b0[phase] = j->tb0; px_wp4_stat.b1[phase] = j->tb1;
}

/* the voices this path carries, and the bank not at rest: the same conditions, in one place, for the engine's pitch_run and the firmware */
static int erb_l_eligible(const px_engine *e, const px_erb_octave *s, float up, float down)
{
    if (!e->pog.on || s != &e->erb_pitch || !e->up_stab || s->low_sel != 0.0f) return 0;
    if (e->pog.h3 * up != 0.0f || e->pog.h1 * up != 0.0f || e->pog.h4 * up + e->pog.o2 != 0.0f) {            /* the 2', 2 2/3', 8': POG OCTAVE HQ's, */
        if (e->pog.ranged || s->down2 != 0.0f) return 0;                                                     /* with no RANGE gate and no -24 (XV uses their room) */
    } else if (e->pog.ranged && (s->up3 != 0.0f || s->mid8 != 0.0f)) return 0;                                /* (the bank's idle test reads them) */
    return up != 0.0f || down != 0.0f || s->down2 != 0.0f || s->pog_o2 != 0.0f;                              /* (else erb_octaves2's idle path) */
}

/* the whole call, or 0 when the single-core path must take it */
static __attribute__((noinline)) int erb_octaves_par(const px_engine *e, px_erb_octave *s, const float *in, float *out, int n, float up, float down, float range_in)
{
    if (n <= 0 || n > PX_MAX_BLOCK || !erb_l_eligible(e, s, up, down)) return 0;
    erb_l_job *const j = &px_wp4_job;
    const unsigned pos0 = s->pos, pos20 = s->pos2;
    const float rng = e->pog.ranged ? range_in : (float)ERB_P_BANDS;
    j->st = s; j->range = rng; j->up = up; j->down = down; j->down2 = s->down2; j->dsq = e->pog.dsq;
    j->use_down = down != 0.0f; j->use_down2 = s->down2 != 0.0f;
    j->up2 = e->pog.h4 * up + e->pog.o2; j->up3 = e->pog.h3 * up; j->mid8 = e->pog.h1 * up;
    j->xv = j->up2 != 0.0f || j->up3 != 0.0f || j->mid8 != 0.0f;
    s->idle = 0;
    s->up3 = e->pog.h3 * up; s->mid8 = e->pog.h1 * up; s->pog_dsq = e->pog.dsq;     /* (what erb_bank sets before each step) */
    /* A: the input half-bands over all samples; the bank's inputs */
    {
        unsigned pos = s->pos, pos2 = s->pos2;
        uint32_t st = 0;
        for (int k = 0; k < n; ++k) {
            s->input[pos] = in[k];
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                s->in2[p2] = erb_halfband(s->input, pos, erb_hb);
                if ((p2 & 1) == 0) j->bx[st++] = erb_halfband(s->in2, p2, erb_hb);
                pos2 = (p2 + 1) & 31;
            }
            pos = (pos + 1) & 31;
        }
        s->pos = pos; s->pos2 = pos2;
        j->nsteps = st;
        px_wp4_stat.ns = st;
    }
    const uint32_t ns = j->nsteps;
    uint32_t m = px_wp4_m;
    if (m > ERB_L_NB) m = ERB_L_NB;
    px_wp4_stat.calls++;
    j->pk0 = s->pk_i;
    for (unsigned i = 0; i < ERB_L_NB; ++i) j->ue0[i] = s->up_env[i];
    for (int k = 0; k < 6; ++k) for (uint32_t t = 0; t < ns; ++t) j->acc[k][t] = 0.0f;
    erb_l_pass(j, m, 0);
    /* B2, then the sums: the helper's terms in band order after the master's range, the closing expression, the voicing */
    erb_l_pass(j, m, 1);
    if (m < ERB_L_NB) {
        for (unsigned i = m; i < ERB_L_NB; ++i) { s->half_phase[i] = (uint8_t)j->hp[i]; s->quarter[i] = (uint8_t)j->qt[i]; }
        for (unsigned i = m; i < ERB_L_NB; ++i)
            for (uint32_t k = 0; k < ns; ++k) {
                j->acc[0][k] += j->h[i][ERB_T_R1][k];
                j->acc[0][k] += j->h[i][ERB_T_R2][k];
                if (j->use_down) j->acc[1][k] += j->h[i][ERB_T_L][k];
                if (j->xv) { j->acc[3][k] += j->h[i][ERB_H_UP2][k]; j->acc[4][k] += j->h[i][ERB_T_L2][k]; j->acc[5][k] += j->h[i][ERB_H_PW][k]; }
                else if (j->use_down2) j->acc[2][k] += j->h[i][ERB_T_L2][k];
            }
    }
    s->pk_i = (uint8_t)((j->pk0 + 6u * ns) % ERB_L_NB);
    {
        const float up2 = j->up2, up3 = j->up3, mid8w = j->mid8, down2 = j->down2;
        for (uint32_t k = 0; k < ns; ++k) {
            const float raised = j->acc[0][k], lowered = j->acc[1][k], lowered2 = j->acc[2][k], raised2 = j->acc[3][k], raised3 = j->acc[4][k], mid8 = j->acc[5][k];
            float upo = up * raised * ERB_GAIN_UP + up2 * raised2 * ERB_GAIN_UP2 + up3 * raised3 * 0.55f + mid8w * mid8;
            const float dn = down * lowered * ERB_GAIN_DOWN + down2 * lowered2 * ERB_GAIN_DOWN2;
            upo = pog_bq(e->pog.eq[2], s->pog_z[2], pog_bq(e->pog.eq[1], s->pog_z[1], pog_bq(e->pog.eq[0], s->pog_z[0], upo)));
            const float lo = pog_bq(e->pog.eq[4], s->pog_z[4], pog_bq(e->pog.eq[3], s->pog_z[3], dn)) * e->pog.dtrim;
            j->bout[k] = (upo + lo) * e->pog.trim;
        }
    }
    px_wp4_stat.end = px_clock ? px_clock() : 0u;
    /* C: the output half-bands over all samples */
    {
        unsigned pos = pos0, pos2 = pos20;
        uint32_t st = 0;
        for (int k = 0; k < n; ++k) {
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                if ((p2 & 1) == 0) s->up2[p2] = j->bout[st++];
                s->up[pos] = (p2 & 1) ? s->up2[(p2 - 15) & 31] : 2.0f * erb_halfband(s->up2, p2, erb_hb);
                pos2 = (p2 + 1) & 31;
            }
            out[k] = (pos & 1) ? s->up[(pos - 15) & 31] : 2.0f * erb_halfband(s->up, pos, erb_hb);
            pos = (pos + 1) & 31;
        }
    }
    return 1;
}

/* v107: OCT FUZZ's bank (DRIVE, e->ofz.erb: erb_octaves on the 26-band layout, no gate, no POG, no 2' / -24 / 2 2/3' / 8') on two cores, as above.
 * Its bands are independent; they meet only in the sums (raised, lowered, mid8), float additions in band order. One pass: each band over
 * all the call's steps, its three terms stored; the sums replayed in order; the closing expression as erb_bank_t's. Bit for bit the
 * single-core erb_octaves (tests/engine/ofz_par_test.c). Its scratch is the bank synths' and POLY OCTAVE's (px_wp4_job.bst): one bank at a time. */
_Static_assert(ERB_O_BANDS <= ERB_L_NB, "OCT FUZZ's bank fits the scratch");
enum { EO_T_UP, EO_T_DN, EO_T_M8 };
typedef struct {
    px_erb_octave *st;
    int nsteps, use_down;
    float range, bx[ERB_L_STEPS], bout[ERB_L_STEPS];
    uint32_t hp[ERB_O_BANDS], qt[ERB_O_BANDS];
} eo_l_job;
static eo_l_job px_eo_job;
#ifndef PX_EO_M
#define PX_EO_M 13u
#endif
px_par_ad_t px_eo_ad = PX_PAR_AD(PX_EO_M);
static inline __attribute__((always_inline)) void eo_l_band(void *ctx, unsigned i, int helper)
{
    eo_l_job *const j = ctx;
    px_erb_octave *const s = j->st;
    float (*const t)[ERB_L_NB][ERB_L_STEPS] = px_wp4_job.bst;
    const int n = j->nsteps, use_down = j->use_down;
    const px_erb_band *b = &erb_oband[i];
    float z1r = s->z1[i].r, z1i = s->z1[i].i, z2r = s->z2[i].r, z2i = s->z2[i].i;
    unsigned phase = helper ? j->hp[i] : s->half_phase[i], quarter = helper ? j->qt[i] : s->quarter[i];
    const float weight = j->range + 0.5f - (float)i;
    for (int k = 0; k < n; ++k) {
        const float x = j->bx[k];
        const float real = b->b0 * x + z1r;
        const float imag = z1i;
        z1r = b->b1.r * x - (b->a1.r * real - b->a1.i * imag) + z2r;
        z1i = b->b1.i * x - (b->a1.r * imag + b->a1.i * real) + z2i;
        z2r = b->b2.r * x - (b->a2.r * real - b->a2.i * imag);
        z2i = b->b2.i * x - (b->a2.r * imag + b->a2.i * real);
        const float rr = real * real, ii = imag * imag, power = rr + ii + 1e-24f;
        const float inv = erb_inverse_root(power);
        t[EO_T_UP][i][k] = (rr - ii) * inv;
        t[EO_T_M8][i][k] = real;
        const unsigned negative = imag < 0.0f;
        if (real < 0.0f && (phase & 1) != negative) quarter = (quarter + (negative ? 1 : 3)) & 3;
        if (real < 0.0f && (phase & 1) != negative) phase ^= 2;
        phase = (phase & 2) | negative;
        if (use_down && weight > 0.0f) {
            const float half_cosine_squared = 0.5f + 0.5f * real * inv;
            const float squared = half_cosine_squared > 0.0f ? power * half_cosine_squared + 1e-30f : 1e-30f;
            float sample = squared * erb_inverse_root(squared);
            if (weight < 1.0f) sample *= weight;
            t[EO_T_DN][i][k] = (phase & 2) ? -sample : sample;
        }
    }
    s->z1[i].r = z1r; s->z1[i].i = z1i; s->z2[i].r = z2r; s->z2[i].i = z2i;
    if (helper) { j->hp[i] = phase; j->qt[i] = quarter; }
    else { s->half_phase[i] = (uint8_t)phase; s->quarter[i] = (uint8_t)quarter; }
}
PX_PAR_RANGE(eo_range, eo_l_band)
static int eo_l_eligible(const px_erb_octave *s, float up, float down)
{
    if (s->low_sel != 0.0f || s->up3 != 0.0f || s->down2 != 0.0f || s->mid8 != 0.0f || s->pog_o2 != 0.0f) return 0;
    return up != 0.0f || down != 0.0f;                   /* (else erb_octaves2's idle path) */
}
/* out[k] = erb_octaves(e, s, in[k], up, down, range) for k < n (s: a bank erb_bank sends down the plain path), or 0 for the single-core path */
static __attribute__((noinline)) int eo_octaves_par(px_erb_octave *s, const float *in, float *out, int n, float up, float down, float range)
{
    if (!px_wp4_on || n <= 0 || n > PX_MAX_BLOCK || !eo_l_eligible(s, up, down)) return 0;
    eo_l_job *const j = &px_eo_job;
    const unsigned pos0 = s->pos, pos20 = s->pos2;
    s->idle = 0;
    j->st = s; j->range = range; j->use_down = down != 0.0f;
    {
        unsigned pos = s->pos, pos2 = s->pos2;
        int st = 0;
        for (int k = 0; k < n; ++k) {
            s->input[pos] = in[k];
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                s->in2[p2] = erb_halfband(s->input, pos, erb_hb);
                if ((p2 & 1) == 0) j->bx[st++] = erb_halfband(s->in2, p2, erb_hb);
                pos2 = (p2 + 1) & 31;
            }
            pos = (pos + 1) & 31;
        }
        s->pos = pos; s->pos2 = pos2;
        j->nsteps = st;
    }
    const unsigned nb = ERB_O_BANDS, m = px_par_split(&px_eo_ad, nb);
    for (unsigned i = m; i < nb; ++i) { j->hp[i] = s->half_phase[i]; j->qt[i] = s->quarter[i]; }
    px_par_pass(eo_range, j, nb, m, &px_eo_ad);
    for (unsigned i = m; i < nb; ++i) { s->half_phase[i] = (uint8_t)j->hp[i]; s->quarter[i] = (uint8_t)j->qt[i]; }
    px_par_adapt(&px_eo_ad, nb, m);
    {                                                     /* the sums in erb_bank_t's order, then its closing expression (FULL = 0) */
        const float (*const t)[ERB_L_NB][ERB_L_STEPS] = (const float (*)[ERB_L_NB][ERB_L_STEPS])px_wp4_job.bst;
        const float up2 = 0.0f, raised2 = 0.0f, lowered2 = 0.0f, raised3 = 0.0f, down2 = s->down2, up3 = s->up3, mid8w = s->mid8;
        for (int k = 0; k < j->nsteps; ++k) {
            float raised = 0.0f, lowered = 0.0f, mid8 = 0.0f;
            for (unsigned i = 0; i < nb; ++i) {
                raised += t[EO_T_UP][i][k];
                mid8 += t[EO_T_M8][i][k];
                if (j->use_down && range + 0.5f - (float)i > 0.0f) lowered += t[EO_T_DN][i][k];
            }
            j->bout[k] = up * raised * ERB_GAIN_UP + down * lowered * ERB_GAIN_DOWN + up2 * raised2 * ERB_GAIN_UP2
                       + down2 * lowered2 * ERB_GAIN_DOWN2 + up3 * raised3 * 0.55f + mid8w * mid8;
        }
    }
    {
        unsigned pos = pos0, pos2 = pos20;
        int st = 0;
        for (int k = 0; k < n; ++k) {
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                if ((p2 & 1) == 0) s->up2[p2] = j->bout[st++];
                s->up[pos] = (p2 & 1) ? s->up2[(p2 - 15) & 31] : 2.0f * erb_halfband(s->up2, p2, erb_hb);
                pos2 = (p2 + 1) & 31;
            }
            out[k] = (pos & 1) ? s->up[(pos - 15) & 31] : 2.0f * erb_halfband(s->up, pos, erb_hb);
            pos = (pos + 1) & 31;
        }
    }
    return 1;
}

/* LOWEST OCTAVE HQ's bank (0.19.9): the 26-band layout with the lowest-note selection (erb_bank_t, SPLIT = 0, low_sel > 0, no 2' / -24 / 2 2/3' / 8')
 * on two cores. The selection is the only thing that crosses bands, and it crosses them only in the -1's weight: g(i) comes from the smoothed levels
 * (low_env) of the bands under band i at the same step, summed in band order. Each band's level follows that band alone, so the bank runs in two
 * parallel passes with one short serial step between them:
 *   P1  (bands split)  filter; store real, imag, power, inverse root, low_env and the +1's term; the band's state is written back when it is finished.
 *   --  (master)       g(i, k) from the stored levels, in erb_bank_t's order (below, neighbour), written over them.
 *   P2  (bands split)  phase and quarter, the -1's term with weight min(RANGE taper, g). The helper works on private copies of the byte state.
 *   --  (master)       the sums in band order, then erb_bank_t's closing expression. A skipped term is +0.0f here: the sums start at +0.0f, so adding
 *                      it changes no bit.
 * Bit for bit the single-core erb_octaves (tests/engine/bs_par_test.c). Its scratch is the bank synths' and POLY OCTAVE's (px_wp4_job.bst). */
enum { LW_R, LW_I, LW_PW, LW_IV, LW_G, LW_UP, LW_DN };
_Static_assert(LW_DN < ERB_BS_NT, "LOWEST OCTAVE HQ's planes fit the scratch");
typedef struct {
    px_erb_octave *st;
    int nsteps, use_down, stab;
    float range, sel, bx[ERB_L_STEPS], bout[ERB_L_STEPS];
    uint32_t hp[ERB_O_BANDS], qt[ERB_O_BANDS];
} lw_l_job;
static lw_l_job px_lw_job;
#ifndef PX_LW_M
#define PX_LW_M 13u
#endif
px_par_ad_t px_lw_ad = PX_PAR_AD(PX_LW_M);
static inline __attribute__((always_inline)) void lw_b1(void *ctx, unsigned i, int helper)
{
    (void)helper;
    lw_l_job *const j = ctx;
    px_erb_octave *const s = j->st;
    float (*const t)[ERB_L_NB][ERB_L_STEPS] = px_wp4_job.bst;
    const int n = j->nsteps, stab = j->stab;
    const px_erb_band *b = &erb_lband[i];
    float z1r = s->z1[i].r, z1i = s->z1[i].i, z2r = s->z2[i].r, z2i = s->z2[i].i, env = s->low_env[i], ue = s->up_env[i];
    for (int k = 0; k < n; ++k) {
        const float x = j->bx[k];
        const float real = b->b0 * x + z1r;
        const float imag = z1i;
        z1r = b->b1.r * x - (b->a1.r * real - b->a1.i * imag) + z2r;
        z1i = b->b1.i * x - (b->a1.r * imag + b->a1.i * real) + z2i;
        z2r = b->b2.r * x - (b->a2.r * real - b->a2.i * imag);
        z2i = b->b2.i * x - (b->a2.r * imag + b->a2.i * real);
        const float rr = real * real, ii = imag * imag, power = rr + ii + 1e-24f;
        const float inv = erb_inverse_root(power);
        const float lvl = power * inv;
        env += (lvl - env) * (lvl > env ? LOW_ATTACK : LOW_RELEASE);
        float tu;
        if (stab) {
            const float prev = ue;
            ue += (lvl - prev) * (lvl > prev ? ERB_UP_ATTACK : ERB_UP_RELEASE);
            float w = ue * ERB_UP_TRIM;
            if (w > ERB_UP_CAP * lvl) w = ERB_UP_CAP * lvl;
            const float c2 = (rr - ii) * inv * inv;
            tu = w * c2;
        } else tu = (rr - ii) * inv;
        t[LW_R][i][k] = real; t[LW_I][i][k] = imag; t[LW_PW][i][k] = power; t[LW_IV][i][k] = inv; t[LW_G][i][k] = env; t[LW_UP][i][k] = tu;
    }
    s->z1[i].r = z1r; s->z1[i].i = z1i; s->z2[i].r = z2r; s->z2[i].i = z2i; s->low_env[i] = env; s->up_env[i] = ue;
}
PX_PAR_RANGE(lw_r1, lw_b1)
static __attribute__((noinline)) void lw_prefix(lw_l_job *j)
{
    float (*const t)[ERB_L_NB][ERB_L_STEPS] = px_wp4_job.bst;
    const float sel = j->sel;
    for (int k = 0; k < j->nsteps; ++k) {
        float below = 0.0f, neighbour = 0.0f;
        for (unsigned i = 0; i < ERB_O_BANDS; ++i) {
            const float env = t[LW_G][i][k];
            const float den = env + 1e-12f, se = sel * den;
            const float lower = below + 0.25f * neighbour;
            float g;
            if (lower < 0.5f * se) g = 1.0f;
            else if (lower > 4.0f * se) g = 0.0f;
            else {
                const float r = lower / den;
                g = r < sel ? 1.0f : (r > 2.0f * sel ? 0.0f : 2.0f - r / sel);
            }
            below += neighbour; neighbour = env;
            t[LW_G][i][k] = g;
        }
    }
}
static inline __attribute__((always_inline)) void lw_b2(void *ctx, unsigned i, int helper)
{
    lw_l_job *const j = ctx;
    px_erb_octave *const s = j->st;
    float (*const t)[ERB_L_NB][ERB_L_STEPS] = px_wp4_job.bst;
    const int n = j->nsteps, use_down = j->use_down;
    const float weight0 = j->range + 0.5f - (float)i;
    unsigned phase = helper ? j->hp[i] : s->half_phase[i], quarter = helper ? j->qt[i] : s->quarter[i];
    for (int k = 0; k < n; ++k) {
        const float real = t[LW_R][i][k];
        const unsigned negative = t[LW_I][i][k] < 0.0f;
        if (real < 0.0f && (phase & 1) != negative) { quarter = (quarter + (negative ? 1 : 3)) & 3; phase ^= 2; }
        phase = (phase & 2) | negative;
        if (use_down) {
            float weight = weight0;
            const float g = t[LW_G][i][k];
            if (g < 1.0f) weight = weight < g ? weight : g;
            float d = 0.0f;
            if (weight > 0.0f) {
                const float inv = t[LW_IV][i][k];
                const float half_cosine_squared = 0.5f + 0.5f * real * inv;
                const float squared = half_cosine_squared > 0.0f ? t[LW_PW][i][k] * half_cosine_squared + 1e-30f : 1e-30f;
                float sample = squared * erb_inverse_root(squared);
                if (weight < 1.0f) sample *= weight;
                d = (phase & 2) ? -sample : sample;
            }
            t[LW_DN][i][k] = d;
        }
    }
    if (helper) { j->hp[i] = phase; j->qt[i] = quarter; }
    else { s->half_phase[i] = (uint8_t)phase; s->quarter[i] = (uint8_t)quarter; }
}
PX_PAR_RANGE(lw_r2, lw_b2)
static int lw_l_eligible(const px_engine *e, const px_erb_octave *s, float up, float down)
{
    if (e->pog.on || s != &e->erb_pitch || s->low_sel <= 0.0f || s->up3 != 0.0f || s->down2 != 0.0f || s->mid8 != 0.0f || s->pog_o2 != 0.0f) return 0;
    return up != 0.0f || down != 0.0f;                   /* (else erb_octaves2's idle path) */
}
/* out[k] = erb_octaves(e, s, in[k], up, down, range) for k < n (s: e->erb_pitch with the lowest-note selection), or 0 for the single-core path */
static __attribute__((noinline)) int lw_octaves_par(const px_engine *e, px_erb_octave *s, const float *in, float *out, int n, float up, float down, float range)
{
    if (!px_wp4_on || n <= 0 || n > PX_MAX_BLOCK || !lw_l_eligible(e, s, up, down)) return 0;
    lw_l_job *const j = &px_lw_job;
    const unsigned pos0 = s->pos, pos20 = s->pos2;
    s->idle = 0;
    j->st = s; j->range = range; j->use_down = down != 0.0f; j->sel = s->low_sel;
    j->stab = up != 0.0f ? (int)e->up_stab : 0;
    {
        unsigned pos = s->pos, pos2 = s->pos2;
        int st = 0;
        for (int k = 0; k < n; ++k) {
            s->input[pos] = in[k];
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                s->in2[p2] = erb_halfband(s->input, pos, erb_hb);
                if ((p2 & 1) == 0) j->bx[st++] = erb_halfband(s->in2, p2, erb_hb);
                pos2 = (p2 + 1) & 31;
            }
            pos = (pos + 1) & 31;
        }
        s->pos = pos; s->pos2 = pos2;
        j->nsteps = st;
    }
    const unsigned nb = ERB_O_BANDS, m = px_par_split(&px_lw_ad, nb);
    px_par_pass(lw_r1, j, nb, m, &px_lw_ad);
    lw_prefix(j);
    for (unsigned i = m; i < nb; ++i) { j->hp[i] = s->half_phase[i]; j->qt[i] = s->quarter[i]; }
    px_par_pass(lw_r2, j, nb, m, &px_lw_ad);
    for (unsigned i = m; i < nb; ++i) { s->half_phase[i] = (uint8_t)j->hp[i]; s->quarter[i] = (uint8_t)j->qt[i]; }
    px_par_adapt(&px_lw_ad, nb, m);
    {                                                     /* the sums in erb_bank_t's order, then its closing expression (FULL = 0) */
        const float (*const t)[ERB_L_NB][ERB_L_STEPS] = (const float (*)[ERB_L_NB][ERB_L_STEPS])px_wp4_job.bst;
        const float up2 = 0.0f, raised2 = 0.0f, lowered2 = 0.0f, raised3 = 0.0f, down2 = s->down2, up3 = s->up3, mid8w = s->mid8;
        for (int k = 0; k < j->nsteps; ++k) {
            float raised = 0.0f, lowered = 0.0f, mid8 = 0.0f;
            for (unsigned i = 0; i < nb; ++i) {
                raised += t[LW_UP][i][k];
                mid8 += t[LW_R][i][k];
                if (j->use_down) lowered += t[LW_DN][i][k];
            }
            j->bout[k] = up * raised * ERB_GAIN_UP + down * lowered * ERB_GAIN_DOWN + up2 * raised2 * ERB_GAIN_UP2
                       + down2 * lowered2 * ERB_GAIN_DOWN2 + up3 * raised3 * 0.55f + mid8w * mid8;
        }
    }
    {
        unsigned pos = pos0, pos2 = pos20;
        int st = 0;
        for (int k = 0; k < n; ++k) {
            if ((pos & 1) == 0) {
                const unsigned p2 = pos2;
                if ((p2 & 1) == 0) s->up2[p2] = j->bout[st++];
                s->up[pos] = (p2 & 1) ? s->up2[(p2 - 15) & 31] : 2.0f * erb_halfband(s->up2, p2, erb_hb);
                pos2 = (p2 + 1) & 31;
            }
            out[k] = (pos & 1) ? s->up[(pos - 15) & 31] : 2.0f * erb_halfband(s->up, pos, erb_hb);
            pos = (pos + 1) & 31;
        }
    }
    return 1;
}
