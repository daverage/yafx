/* D3: parallel routing. Branch A empty = the dry signal, branch B = a boost; the merge is A * ga + B * gb.
 * Checks: the sum, each branch alone, the levels (80 = unity, 100 = +6 dB), an unusable routing (the GATE after the split,
 * split >= merge) = the serial chain, and px_routing_ok. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.h"
#define N 24000
static px_engine e;
static float in[N], out[N];
static int fails;
static void check(int ok, const char *what) { if (!ok) { printf("FAIL: %s\n", what); fails++; } }
static void run(const px_preset_t *p, float *y)
{
    px_engine_init(&e, 48000.0f);
    px_engine_set(&e, p);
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
    static float yd[N], yx[N], yp[N];
    for (int i = 0; i < N; i++) in[i] = 0.05f * sinf(6.2831853f * 440.0f * (float)i / 48000.0f) + 0.02f * sinf(6.2831853f * 1230.0f * (float)i / 48000.0f);
    px_preset_t p;
    px_preset_base(&p);
    memset(p.on, 0, sizeof p.on); p.on[PX_B_GATE] = 1;
    run(&p, yd);                                       /* the gate alone: the dry signal */
    p.on[PX_B_BST] = 1; p.p[PX_B_BST][0] = 70; p.p[PX_B_BST][1] = 70;
    run(&p, yx);                                       /* serial: the boost too */
    check(err(yd, yx) > 0.05f, "the boost changes the sound (test premise)");
    int gi = 0; while (p.order[gi] != PX_B_GATE) gi++;
    p.rt_split = (uint8_t)(gi + 1); p.rt_merge = PX_NBLK; p.rt_ga = 80; p.rt_gb = 80;
    p.rt_b0 = (uint8_t)((1u << PX_B_BST) & 127u); p.rt_b1 = (uint8_t)((1u << PX_B_BST) >> 7);
    check(px_routing_ok(&p, p.order), "px_routing_ok: gate before the split");
    run(&p, yp);
    { float s[N]; for (int i = 0; i < N; i++) s[i] = yd[i] + yx[i]; check(err(s, yp) < 2e-3f, "A + B = dry + boosted"); }
    p.rt_ga = 0; run(&p, yp); check(err(yx, yp) < 2e-3f, "A at 0: the boost branch alone");
    p.rt_ga = 80; p.rt_gb = 0; run(&p, yp); check(err(yd, yp) < 2e-3f, "B at 0: the dry branch alone");
    p.rt_ga = 100; p.rt_gb = 0; run(&p, yp);
    { float s[N]; for (int i = 0; i < N; i++) s[i] = 2.0f * yd[i]; check(err(s, yp) < 2e-3f, "level 100 is +6 dB"); }
    p.rt_ga = 0; p.rt_gb = 100; run(&p, yp);
    { float s[N]; for (int i = 0; i < N; i++) s[i] = 2.0f * yx[i]; check(err(s, yp) < 2e-3f, "level 100 is +6 dB on B"); }
    /* B holding every block that is on: the branch A is dry, so B at unity + A at 0 equals the serial boost */
    { uint8_t o[PX_NBLK]; memcpy(o, p.order, sizeof o); o[0] = o[3]; o[3] = PX_B_GATE;   /* the GATE after the split: unusable */
      p.rt_split = 2; check(!px_routing_ok(&p, o), "px_routing_ok: gate after the split is refused"); }
    p.rt_split = 5; p.rt_merge = 5; check(!px_routing_ok(&p, p.order), "split >= merge is refused");
    p.rt_ga = 80; p.rt_gb = 80; run(&p, yp); check(err(yx, yp) < 1e-6f, "an unusable routing plays the serial chain");
    p.rt_split = 0; run(&p, yp); check(err(yx, yp) < 1e-6f, "no split: serial");
    printf(fails ? "routing_test: %d FAILED\n" : "routing_test: ok\n", fails);
    return fails != 0;
}
