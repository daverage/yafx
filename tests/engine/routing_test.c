/* D3: parallel routing. A branch is only its own blocks (an empty one is silent; both empty: the dry signal); the merge is A * ga + B * gb.
 * Checks: the sum, each branch alone, the levels (80 = unity, 100 = +6 dB), an unusable routing (the GATE after the split,
 * split >= merge) = the serial chain, and px_routing_ok. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.h"
#define N 24000
static px_engine e;
static float in[N], out[N];
static int fails, mute;
static void check(int ok, const char *what) { if (!ok) { printf("FAIL: %s\n", what); fails++; } }
static void run(const px_preset_t *p, float *y)
{
    px_engine_init(&e, 48000.0f);
    px_engine_set(&e, p); e.rt_mute = (uint8_t)mute;
    for (int i = 0; i < N; i += 64) px_engine_process(&e, in + i, y + i, 64);
}
static float err(const float *a, const float *b)       /* peak difference over the second half, relative to a's peak */
{
    float d = 0.0f, m = 1e-9f;
    for (int i = N / 2; i < N; i++) { const float x = fabsf(a[i] - b[i]); if (x > d) d = x; if (fabsf(a[i]) > m) m = fabsf(a[i]); }
    return d / m;
}
int main(void)
{
    static float yd[N], yx[N], yz[N], yp[N], s[N];
    for (int i = 0; i < N; i++) in[i] = 0.05f * sinf(6.2831853f * 440.0f * (float)i / 48000.0f) + 0.02f * sinf(6.2831853f * 1230.0f * (float)i / 48000.0f);
    px_preset_t p;
    px_preset_base(&p);
    memset(p.on, 0, sizeof p.on); p.on[PX_B_GATE] = 1;
    run(&p, yd);                                       /* the gate alone: the dry signal */
    p.on[PX_B_BST] = 1; p.p[PX_B_BST][0] = 70; p.p[PX_B_BST][1] = 70;
    run(&p, yx);                                       /* serial: the boost */
    check(err(yd, yx) > 0.05f, "the boost changes the sound (test premise)");
    p.on[PX_B_BST] = 0; p.on[PX_B_FILTER] = 1; for (int k = 0; k < PX_NPAR; k++) p.p[PX_B_FILTER][k] = (uint8_t)(60 + 5 * k);
    run(&p, yz);                                       /* serial: the filter alone */
    check(err(yd, yz) > 0.05f, "the filter changes the sound (test premise)");
    p.on[PX_B_BST] = 1;
    int gi = 0; while (p.order[gi] != PX_B_GATE) gi++;
    p.rt_split = (uint8_t)(gi + 1); p.rt_merge = PX_NBLK; p.rt_ga = 80; p.rt_gb = 80;
    check(px_routing_ok(&p, p.order), "px_routing_ok: gate before the split");
    /* the boost on B, the filter on A: each branch is only its own block, added at its level */
    const unsigned mb = 1u << PX_B_BST;
    p.rt_b0 = (uint8_t)(mb & 127u); p.rt_b1 = (uint8_t)(mb >> 7);
    run(&p, yp); for (int i = 0; i < N; i++) s[i] = yz[i] + yx[i]; check(err(s, yp) < 2e-3f, "A (filter) + B (boost), each only its own block");
    p.rt_ga = 0; run(&p, yp); check(err(yx, yp) < 2e-3f, "A at 0: the boost branch alone");
    p.rt_ga = 80; p.rt_gb = 0; run(&p, yp); check(err(yz, yp) < 2e-3f, "B at 0: the filter branch alone");
    p.rt_ga = 100; p.rt_gb = 0; run(&p, yp); for (int i = 0; i < N; i++) s[i] = 2.0f * yz[i]; check(err(s, yp) < 2e-3f, "level 100 is +6 dB on A");
    p.rt_ga = 0; p.rt_gb = 100; run(&p, yp); for (int i = 0; i < N; i++) s[i] = 2.0f * yx[i]; check(err(s, yp) < 2e-3f, "level 100 is +6 dB on B");
    /* swapped: the boost on A, the filter on B: the same sum, the levels follow the branches */
    p.rt_b0 = (uint8_t)((1u << PX_B_FILTER) & 127u); p.rt_b1 = (uint8_t)((1u << PX_B_FILTER) >> 7);
    p.rt_ga = 80; p.rt_gb = 0; run(&p, yp); check(err(yx, yp) < 2e-3f, "swapped: A is now the boost");
    p.rt_ga = 0; p.rt_gb = 80; run(&p, yp); check(err(yz, yp) < 2e-3f, "swapped: B is now the filter");
    /* an empty branch is silent: everything on A (or on B) is the serial chain; nothing running at all is the dry signal */
    p.rt_b0 = p.rt_b1 = 0; p.rt_ga = 80; p.rt_gb = 80;
    run(&p, yp); { px_preset_t q = p; q.rt_split = 0; run(&q, s); } check(err(s, yp) < 1e-6f, "everything on A, B empty and at 0 dB: the same as routing off");
    p.rt_b0 = (uint8_t)(((1u << PX_B_BST) | (1u << PX_B_FILTER)) & 127u); p.rt_b1 = (uint8_t)(((1u << PX_B_BST) | (1u << PX_B_FILTER)) >> 7);
    run(&p, yp); check(err(s, yp) < 1e-6f, "everything on B, A empty and at 0 dB: the same as routing off");
    p.on[PX_B_BST] = p.on[PX_B_FILTER] = 0; run(&p, yp); check(err(yd, yp) < 1e-6f, "no block running on either branch: the dry signal");
    /* a footswitch mutes a path (rt_mute: bit 0 A, bit 1 B): the other path alone, at its own level */
    p.on[PX_B_BST] = p.on[PX_B_FILTER] = 1; p.rt_ga = p.rt_gb = 80;
    p.rt_b0 = (uint8_t)(mb & 127u); p.rt_b1 = (uint8_t)(mb >> 7);       /* the boost on B, the filter on A */
    mute = 1; run(&p, yp); check(err(yx, yp) < 2e-3f, "A muted: the boost (B) alone");
    mute = 2; run(&p, yp); check(err(yz, yp) < 2e-3f, "B muted: the filter (A) alone");
    mute = 3; run(&p, yp); { float m = 0; for (int i = N / 2; i < N; i++) if (fabsf(yp[i]) > m) m = fabsf(yp[i]); check(m < 1e-6f, "both muted: silence"); }
    mute = 0; run(&p, yp); for (int i = 0; i < N; i++) s[i] = yz[i] + yx[i]; check(err(s, yp) < 2e-3f, "nothing muted: the sum again");
    p.on[PX_B_BST] = p.on[PX_B_FILTER] = 1;
    /* A is A and B is B, for every block (the branch mask spans two bytes: ids 0..6 and 7..9) */
    for (int b = 0; b < PX_NBLK; b++) {
        static float ys[N];
        char msg[96];
        if (b == PX_B_GATE) continue;
        px_preset_t q; px_preset_base(&q); memset(q.on, 0, sizeof q.on); q.on[PX_B_GATE] = 1; q.on[b] = 1; q.patch_volume = 20;   /* (9 dB down: an amp is loud, and twice that would reach the output's soft knee) */
        for (int k = 0; k < PX_NPAR; k++) q.p[b][k] = (uint8_t)(55 + 7 * k);
        run(&q, ys);
        int g = 0; while (q.order[g] != PX_B_GATE) g++;
        q.rt_split = (uint8_t)(g + 1); q.rt_merge = PX_NBLK; q.rt_ga = 80; q.rt_gb = 80;
        int pos = 0; while (q.order[pos] != b) pos++;
        if (pos < q.rt_split) continue;
        for (int side = 0; side < 2; side++) {
            const unsigned m = side ? 1u << b : 0u;
            q.rt_b0 = (uint8_t)(m & 127u); q.rt_b1 = (uint8_t)(m >> 7);
            run(&q, yp);
            snprintf(msg, sizeof msg, "block %d on %c alone: the serial sound, whichever branch", b, "AB"[side]); check(err(ys, yp) < 2e-3f, msg);
            q.rt_ga = 100; q.rt_gb = 100; run(&q, yp); for (int i = 0; i < N; i++) s[i] = 2.0f * ys[i];
            snprintf(msg, sizeof msg, "block %d on %c: only its own branch's level counts (+6 dB each)", b, "AB"[side]); check(err(s, yp) < 2e-3f, msg);
            q.rt_ga = side ? 0 : 80; q.rt_gb = side ? 80 : 0; run(&q, yp);
            snprintf(msg, sizeof msg, "block %d on %c, its level up, the other down: the same", b, "AB"[side]); check(err(ys, yp) < 2e-3f, msg);
            q.rt_ga = side ? 80 : 0; q.rt_gb = side ? 0 : 80; run(&q, yp); for (int i = 0; i < N; i++) s[i] = 0.0f;
            snprintf(msg, sizeof msg, "block %d on %c, its own level at 0: silent", b, "AB"[side]); check(err(ys, yp) > 0.9f || err(s, yp) < 1e-6f, msg);
            q.rt_ga = q.rt_gb = 80;
        }
    }
    /* an unusable routing plays the serial chain */
    p.on[PX_B_FILTER] = 0; p.rt_b0 = (uint8_t)(mb & 127u); p.rt_b1 = (uint8_t)(mb >> 7);
    { uint8_t o[PX_NBLK]; memcpy(o, p.order, sizeof o); o[0] = o[3]; o[3] = PX_B_GATE;   /* the GATE after the split: unusable */
      p.rt_split = 2; check(!px_routing_ok(&p, o), "px_routing_ok: gate after the split is refused"); }
    p.rt_split = 5; p.rt_merge = 5; check(!px_routing_ok(&p, p.order), "split >= merge is refused");
    p.rt_ga = 80; p.rt_gb = 80; run(&p, yp); check(err(yx, yp) < 1e-6f, "an unusable routing plays the serial chain");
    p.rt_split = 0; run(&p, yp); check(err(yx, yp) < 1e-6f, "no split: serial");
    printf(fails ? "routing_test: %d FAILED\n" : "routing_test: ok\n", fails);
    return fails != 0;
}
