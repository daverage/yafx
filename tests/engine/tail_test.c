/* SPDX-License-Identifier: GPL-3.0-only
 * The end of the chain on the second core (engine/px_tail.h) against one core: chains with an octave or a synth before the
 * amp, cab, delay and reverb, and heavy chains without one, the second core's work done at random moments, the settings turned and blocks switched while
 * playing. The output must be the one-core output bit for bit, one audio block (64 frames) later. Then the hand-over itself
 * coming and going (its last block switched off and on): no step in the sound. Built with the sanitizers by
 * tests/run_tests.sh. */
#include <stdio.h>
#include <stdlib.h>
#include "px_dsp.c"
enum { FR = PX_MAX_BLOCK, AB = 700 };
static float sig[FR * AB], ref[FR * AB], got[FR * AB];
static unsigned r = 12345u;
static unsigned rnd(void) { r = r * 1103515245u + 12345u; return r >> 8; }
static px_engine e;
static int handed;
static float cabg;
/* act: 0 nothing; 1 knobs and blocks of the tail and before it; 2 the SFX block between CAB and DELAY on and off (the AMP and the CAB change
 * core); 3 the only block of the tail off and on; 4 the CAB shed for the load and back */
static void run(const px_preset_t *p0, float *out, int split, int act)
{
    px_preset_t p = *p0;
    px_engine_init(&e, 44100.0f);
    px_engine_set(&e, &p);
    handed = 0;
    for (int b = 0; b < AB; b++) {
        int ch = 1;
        if (act == 1 && b == 150) p.p[PX_B_AMP][0] = 90;
        else if (act == 1 && b == 155) { p.p[PX_B_DELAY][2] = 90; p.p[PX_B_REVERB][2] = 10; }
        else if (act == 1 && b == 200) p.on[PX_B_CAB] = 0;
        else if (act == 1 && b == 207) p.on[PX_B_CAB] = 1;
        else if (act == 1 && b == 260) p.on[PX_B_REVERB] = 0;
        else if (act == 1 && b == 300) p.on[PX_B_REVERB] = 1;
        else if (act == 1 && b == 340) { p.on[PX_B_EQ] = 1; p.on[PX_B_MOD] = 1; }
        else if (act == 1 && b == 400) p.p[PX_B_EQ][1] = 95;
        else if (act == 2 && (b == 200 || b == 420)) p.on[PX_B_SFX] = 1;
        else if (act == 2 && (b == 300 || b == 425)) p.on[PX_B_SFX] = 0;
        else if (act == 3 && b == 300) p.on[PX_B_REVERB] = 0;
        else if (act == 3 && b == 450) p.on[PX_B_REVERB] = 1;
        else if (act == 5 && b == 200) p.rt_ga = 60;
        else if (act == 5 && b == 250) p.rt_gb = 95;
        else if (act == 5 && (b == 300 || b == 360)) e.rt_mute ^= 2u;
        else if (act == 5 && (b == 420 || b == 480)) p.on[PX_B_SFX] = (uint8_t)(b == 420);
        else ch = 0;
        if (act == 4 && b == 300) { px_engine_shed(&e, PX_B_CAB); cabg = e.sgn[PX_B_CAB]; }
        if (act == 4 && b == 500) px_engine_unshed1(&e, PX_B_CAB);
        px_tail_on = split && px_engine_tail_wants(&e) ? 2 : 0;
        if (split && rnd() % 2u) px_tail_serve();
        if (ch) { px_engine_prepare(&e, &p); px_engine_knobs(&e, &p); }
        const uint32_t q = tp.req;
        px_engine_process(&e, sig + FR * b, out + FR * b, FR);
        handed += tp.req != q;
    }
    px_tail_on = 0;
    if (px_tail_fail) { printf("tail_test: gave up\n"); exit(1); }
}
static float step(const float *x, int from, int to) { float m = 0; for (int i = from; i < to; i++) { const float d = px_abs(x[i] - x[i - 1]); if (d > m) m = d; } return m; }
int main(void)
{
    static const struct { const char *n; int b, t; } PRE[] = {{"POLY OCTAVE", PX_B_PITCH, PX_PIT_POLYOCT_HQ}, {"POG OCTAVE HQ", PX_B_PITCH, PX_PIT_POG_HQ},
        {"MONO SYNTH", PX_B_SYN, PX_SYN_MONO}, {"POLY OCT FUZZ", PX_B_DRIVE, PX_DRV_OCTFUZZ}, {"FEEDBACK", PX_B_SFX, PX_SFX_FEEDBACK},
        {"TS9", PX_B_DRIVE, PX_DRV_TS9}, {"FUZZ FACE", PX_B_DRIVE, PX_DRV_FUZZFACE}};   /* (the last two: no bank, handed over for the chain's cost) */
    int bad = 0;
    for (int i = 0; i < FR * AB; i++) sig[i] = 0.3f * sinf((float)i * 0.0157f) * (float)(i % 9000 < 5000) + 0.01f * ((float)(rnd() & 0xFFFFu) / 32768.0f - 1.0f);
    /* every reverb, delay, amp and cabinet at least once, the octaves and synths in turn; then the live changes */
    for (int c = 0; c < 20; c++) {
        px_preset_t p;
        px_preset_factory(&p, 0);
        for (int b = 0; b < PX_NBLK; b++) p.on[b] = 0;
        p.valve_on = c & 1; p.rt_split = 0; px_order_default(p.order);
        const int k0 = c < 12 ? c % 5 : 5 + (c & 1), act = c < 8 ? 0 : c < 10 ? 1 : c < 12 ? c - 8 : c < 18 ? 0 : c - 17;
        p.on[PRE[k0].b] = 1; p.type[PRE[k0].b] = (uint8_t)PRE[k0].t;
        p.on[PX_B_AMP] = p.on[PX_B_CAB] = p.on[PX_B_DELAY] = p.on[PX_B_REVERB] = 1;
        p.type[PX_B_AMP] = (uint8_t)(c < 12 ? c % PX_AMP_NAM : PX_AMP_JCM2000 + (c - 12) % 5);   /* (12 on: the high-gain amps) */
        p.type[PX_B_CAB] = (uint8_t)(c % (c < 12 ? PX_CAB_COUNT : PX_CAB_DI));
        p.type[PX_B_DELAY] = (uint8_t)(c % PX_DLY_COUNT); p.type[PX_B_REVERB] = (uint8_t)(c % PX_REV_COUNT);
        for (int b = 0; b < PX_NBLK; b++) if (b != PX_B_GATE) for (int k = 0; k < 5; k++) p.p[b][k] = 50;
        p.p[PX_B_DELAY][0] = 20;
        if (act == 2) {                                /* the ring modulator after the cabinet */
            p.type[PX_B_SFX] = PX_SFX_RING; int n = 0; uint8_t o[PX_NBLK];
            for (int i = 0; i < PX_NBLK; i++) if (p.order[i] != PX_B_SFX) { o[n++] = p.order[i]; if (p.order[i] == PX_B_CAB) o[n++] = PX_B_SFX; }
            memcpy(p.order, o, sizeof o);
        }
        if (act == 3) p.on[PX_B_AMP] = p.on[PX_B_CAB] = p.on[PX_B_DELAY] = 0;
        run(&p, ref, 0, act);
        run(&p, got, 1, act);
        int d = 0; double sum = 0;
        if (act == 3) {                                /* the sound a block late, then not, then again: no step larger than the sound's own
                                                        * (not bit for bit after a crossfade: the output's high-pass has heard it, an offset that dies away: by 1/e in 16 blocks) */
            const float a = step(ref, FR * 100, FR * AB), b = step(got, FR * 100, FR * AB);
            int at0 = 0, at1 = 0;
            for (int i = FR * 370; i < FR * 440; i++) at0 += px_abs(got[i] - ref[i]) > 2e-4f;
            for (int i = FR * 500; i < FR * (AB - 1); i++) at1 += px_abs(got[i + FR] - ref[i]) > 2e-4f;
            for (int i = 0; i < FR * AB; i++) sum += (double)ref[i] * ref[i];
            d = b > 1.15f * a || at0 || at1 || handed < 400 || handed > 620;
            printf("%-14s the reverb off and on: largest step %.4f (one core %.4f), %d and %d samples more than -74 dBFS apart, %d blocks handed over\n", PRE[k0].n, (double)b, (double)a, at0, at1, handed);
        } else {
            for (int i = 0; i < FR * (AB - 1); i++) { d += got[i + FR] != ref[i]; sum += (double)ref[i] * ref[i]; }
            printf("%-14s chain %2d%s: %d samples differ, %d blocks handed over, level %.4f\n", PRE[k0].n, c, act ? ", settings and blocks moving" : "", d, handed, sqrt(sum / (FR * AB)));
            if (handed != AB) d++;
        }
        if (d || sum < 1e-6 || sum != sum) bad++;
    }
    /* parallel paths: the end of each path, the merge and what follows it go over; levels, a mute and blocks changing while playing */
    for (int c = 0; c < 7; c++) {
        static const char *const W[] = {"all on A", "all on B", "octave and reverb on B, merge before DELAY", "amp and cab on B, the rest on A", "the amp's path beside a drive's", "nothing on B, blocks moving", "a ring modulator after the merge"};
        px_preset_t p; px_preset_factory(&p, 0); px_order_default(p.order); p.valve_on = 0;
        for (int b = 0; b < PX_NBLK; b++) { p.on[b] = 0; if (b != PX_B_GATE) for (int k = 0; k < 5; k++) p.p[b][k] = 50; }
        p.on[PX_B_DRIVE] = p.on[PX_B_AMP] = p.on[PX_B_CAB] = p.on[PX_B_DELAY] = p.on[PX_B_REVERB] = 1;
        p.type[PX_B_DRIVE] = PX_DRV_TS9; p.type[PX_B_AMP] = PX_AMP_5150; p.type[PX_B_CAB] = p.type[PX_B_DELAY] = 0; p.type[PX_B_REVERB] = 1; p.type[PX_B_SFX] = PX_SFX_RING;
        p.p[PX_B_DELAY][0] = 20;
        int gi = 0, m = PX_NBLK; while (p.order[gi] != PX_B_GATE) gi++;
        unsigned mb = 0;
        if (c == 1) mb = (1u << PX_NBLK) - 1u;
        if (c == 2) { p.on[PX_B_PITCH] = 1; p.type[PX_B_PITCH] = PX_PIT_POLYOCT_HQ; mb = 1u << PX_B_PITCH | 1u << PX_B_MOD; p.on[PX_B_MOD] = 1; m = 0; while (p.order[m] != PX_B_DELAY) m++; }
        if (c == 3) mb = 1u << PX_B_AMP | 1u << PX_B_CAB;
        if (c == 4) mb = 1u << PX_B_DRIVE | 1u << PX_B_SFX;
        if (c == 6) {                                  /* only what follows it goes over, not the amp */
            uint8_t o[PX_NBLK]; int k = 0; p.on[PX_B_SFX] = 1;
            for (int i = 0; i < PX_NBLK; i++) if (p.order[i] != PX_B_SFX) { if (p.order[i] == PX_B_CAB) { m = k; o[k++] = PX_B_SFX; } o[k++] = p.order[i]; }
            memcpy(p.order, o, sizeof o); mb = 1u << PX_B_DRIVE;
        }
        p.rt_split = (uint8_t)(gi + 1); p.rt_merge = (uint8_t)m; p.rt_ga = p.rt_gb = 80; p.rt_b0 = mb & 127u; p.rt_b1 = (uint8_t)(mb >> 7);
        const int act = c == 5 ? 1 : c == 4 || c == 3 ? 5 : 0, ok = px_routing_ok(&p, p.order);
        run(&p, ref, 0, act); run(&p, got, 1, act);
        int amp = 0; for (int i = 0; i < tp.st * TAIL_N && i < TAIL_N; i++) amp |= tp.it[i].b == PX_B_AMP;
        int d = 0; double sum = 0;
        for (int i = 0; i < FR * (AB - 1); i++) { d += got[i + FR] != ref[i]; sum += (double)ref[i] * ref[i]; }
        printf("paths, %s: %d samples differ, %d blocks handed over, the amp among them %d, level %.4f\n", W[c], d, handed, amp, sqrt(sum / (FR * AB)));
        if (!ok || d || handed != AB || amp != (c != 6) || !(sum > 1e-6)) bad++;
    }
    {                                                  /* the CAB shed in the middle of the tail: its gain goes with the AMP, on the second core. (Not bit for bit: the gain is read a block apart) */
        px_preset_t p; px_preset_factory(&p, 0); px_order_default(p.order); p.rt_split = 0; p.valve_on = 0;
        for (int b = 0; b < PX_NBLK; b++) { p.on[b] = 0; if (b != PX_B_GATE) for (int k = 0; k < 5; k++) p.p[b][k] = 50; }
        p.on[PX_B_DRIVE] = p.on[PX_B_AMP] = p.on[PX_B_CAB] = p.on[PX_B_DELAY] = p.on[PX_B_REVERB] = 1;
        p.type[PX_B_DRIVE] = PX_DRV_TS9; p.type[PX_B_AMP] = PX_AMP_5150; p.type[PX_B_CAB] = p.type[PX_B_DELAY] = 0; p.type[PX_B_REVERB] = 1;
        run(&p, ref, 0, 4); run(&p, got, 1, 4);
        double d = 0, s = 0; for (int i = 0; i < FR * (AB - 1); i++) { const double q = got[i + FR] - ref[i]; d += q * q; s += (double)ref[i] * ref[i]; }
        const double db = 10.0 * log10(d / s);
        printf("the CAB shed and back: %.1f dB from one core, gain %.3f, %d blocks handed over\n", db, (double)cabg, handed);
        if (!(db < -40.0) || handed != AB || cabg == 1.0f) bad++;
    }
    {                                                  /* NAM's blocks left in its queue when an amp takes its place: never run (their memory is the delay's) */
        px_preset_t p; px_preset_factory(&p, 0);
        p.on[PX_B_AMP] = 1; p.type[PX_B_AMP] = PX_AMP_NAM; p.p[PX_B_AMP][0] = 0; p.rt_split = 0;
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
        pxn_mode_v = 5; pxn_lp_split(5); px_nam_lp_on = 2;
        for (int b = 0; b < 8; b++) px_engine_process(&e, sig + FR * b, got, FR);
        const int left = pxn_lp_in != pxn_lp_out;
        px_nam_lp_on = 0; p.type[PX_B_AMP] = PX_AMP_5150; px_engine_set(&e, &p);
        const int ran = px_nam_lp_serve();
        printf("NAM's blocks left (%d) and another amp chosen: %s\n", left, ran || pxn_lp_in != pxn_lp_out ? "still there, FAILED" : "gone");
        if (!left || ran || pxn_lp_in != pxn_lp_out) bad++;
    }
    {                                                  /* the rule: a heavy chain goes over, a light one stays (no more latency than it needs), and every type has a cost */
        px_preset_t p; px_preset_factory(&p, 0); px_order_default(p.order); p.rt_split = 0; p.valve_on = 0;
        for (int b = 0; b < PX_NBLK; b++) { p.on[b] = 0; p.type[b] = 0; }
        p.on[PX_B_AMP] = p.on[PX_B_CAB] = p.on[PX_B_DELAY] = p.on[PX_B_REVERB] = 1;
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &p); const int twin = px_engine_tail_wants(&e);
        p.type[PX_B_AMP] = PX_AMP_5150; p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = PX_DRV_TS9;
        px_engine_set(&e, &p); const int high = px_engine_tail_wants(&e);
        p.type[PX_B_AMP] = PX_AMP_NAM; px_engine_set(&e, &p); const int nam = px_engine_tail_wants(&e);
        int none = 0;
        for (int b = 0; b < PX_NBLK; b++) for (int t = 0; t < px_ntypes(b); t++) {
            if (px_type_retired(b, t) || (b == PX_B_AMP && t == PX_AMP_NAM) || (b == PX_B_CAB && t == PX_CAB_IR)) continue;
            px_preset_t q = p; for (int i = 0; i < PX_NBLK; i++) q.on[i] = 0;
            q.on[b] = 1; q.type[b] = (uint8_t)t;
            if (!tail_cost(&q, b) && !tail_bank(&q)) { none++; printf("no cost for block %d type %d (engine/px_tail.h TAIL_COST)\n", b, t); }
        }
        printf("TWIN with cab, delay, reverb: %d (0), 5150 with a drive before it: %d (1), NAM: %d (0), types without a cost: %d\n", twin, high, nam, none);
        if (twin || !high || nam || none) bad++;
    }
    printf("tail_test: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
