/* Load shedding (v75: px_engine_heaviest / px_engine_shed / px_engine_unshed; the firmware's policy is tested in tests/shedsim.c):
 *  - a shed block plays as if it were off (after its fade), but at the level it had; the preset is unchanged, no click on the way out or back in
 *  - the safety BYPASS (px_engine_bypass) is the guitar at the preset's level
 *  - switching the block, or changing its type, makes it the user's again; moving a knob does not; a new preset clears it; unshed brings it back
 *  - px_engine_heaviest: the most expensive running block, never the gate, never one already shed, and not the delay / reverb while the wet lanes run */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define FS 44100.0f
enum { N = 64 * 1378 };                                /* 2 s; it and every mark below in whole blocks (else a run skips samples, or leaves old ones at its end) */
static float x[N], a[N], b[N];
static void chain(px_preset_t *p, int wah, int eq)
{
    px_preset_base(p); for (int k = 0; k < PX_NBLK; k++) p->on[k] = 0;
    p->on[PX_B_FILTER] = (uint8_t)wah; p->type[PX_B_FILTER] = PX_FLT_VOXWAH; p->p[PX_B_FILTER][0] = 70; p->p[PX_B_FILTER][1] = 80; p->p[PX_B_FILTER][2] = 40;
    p->on[PX_B_EQ] = (uint8_t)eq; p->type[PX_B_EQ] = PX_EQ_5BAND; p->p[PX_B_EQ][1] = 80;
}
static void run(px_engine *e, int from, int to) { for (int at = from; at + 64 <= to; at += 64) px_engine_process(e, x + at, a + at, 64); }
static float rms(const float *s, int i0, int i1) { double q = 0; for (int i = i0; i < i1; i++) q += (double)s[i] * s[i]; return (float)sqrt(q / (i1 - i0)); }
static float diff(const float *s, const float *t, int i0, int i1) { double q = 0; for (int i = i0; i < i1; i++) q += (double)(s[i] - t[i]) * (s[i] - t[i]); return (float)sqrt(q / (i1 - i0)); }
int main(void)
{
    static px_engine e, ref;
    px_preset_t on, off;
    chain(&on, 1, 1); chain(&off, 0, 1);
    unsigned s = 7u; for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; x[i] = 0.1f * sinf(6.2831853f * 330.0f * (float)i / FS) + 0.05f * ((float)(s >> 9) / 8388608.0f - 1.0f); }

    px_engine_init(&e, FS); px_engine_set(&e, &on);
    run(&e, 0, 22016);
    CHECK(px_engine_heaviest(&e) == -1, "no clock, no costs: nothing to shed (%d)", px_engine_heaviest(&e));
    e.pfs[PX_B_FILTER] = 90.0f; e.pfs[PX_B_EQ] = 30.0f; e.pfs[PX_B_GATE] = 500.0f; e.pfs[PX_B_MOD] = 900.0f;
    CHECK(px_engine_heaviest(&e) == PX_B_FILTER, "the heaviest running block: FILTER (the gate and a block that is off do not count; got %d)", px_engine_heaviest(&e));

    /* shed it: after the fade the sound is the chain without it */
    const px_preset_t before = e.cur;
    px_engine_shed(&e, PX_B_FILTER);
    CHECK(e.shed == (1u << PX_B_FILTER) && !memcmp(&before, &e.cur, sizeof before), "shed: marked, the preset untouched");
    CHECK(px_engine_heaviest(&e) == PX_B_EQ, "the next heaviest once FILTER is shed: EQ (%d)", px_engine_heaviest(&e));
    float worst = 0, steady = 0;
    run(&e, 22016, 44032); for (int i = 22017; i < 44032; i++) { const float d = fabsf(a[i] - a[i - 1]); if (d > worst) worst = d; }
    px_engine_init(&ref, FS); px_engine_set(&ref, &off);
    for (int at = 0; at + 64 <= N; at += 64) px_engine_process(&ref, x + at, b + at, 64);
    run(&e, 44032, N);
    const float kept = e.sgn[PX_B_FILTER];             /* the level FILTER gave the sound stays */
    CHECK(kept > 0.3f && kept < 3.0f && kept != 1.0f, "the gain in FILTER's place (%.3f)", kept);
    for (int i = 0; i < N; i++) b[i] *= kept;
    for (int i = 44032; i < N; i++) { const float d = fabsf(b[i] - b[i - 1]); if (d > steady) steady = d; }
    CHECK(diff(a, b, 66048, N) < 0.02f * rms(b, 66048, N), "shed FILTER sounds like FILTER off (difference %.5f of %.5f)", diff(a, b, 66048, N), rms(b, 66048, N));
    CHECK(worst < 4.0f * steady + 0.01f, "no click while it fades out (largest step %.4f, steady %.4f)", worst, steady);

    /* a knob does not bring it back; switching or retyping does */
    { px_preset_t q = e.cur; q.p[PX_B_FILTER][0] = 20; px_engine_knobs(&e, &q);
      CHECK(e.shed == (1u << PX_B_FILTER), "a knob move keeps it shed"); q.p[PX_B_FILTER][0] = 70; px_engine_knobs(&e, &q); }
    { px_preset_t q = e.cur; q.on[PX_B_FILTER] = 0; px_engine_knobs(&e, &q); CHECK(e.shed == 0, "switching the block off clears the shed"); q.on[PX_B_FILTER] = 1; px_engine_knobs(&e, &q); }
    px_engine_shed(&e, PX_B_FILTER);
    { px_preset_t q = e.cur; q.type[PX_B_FILTER] = PX_FLT_ENVWAH; px_engine_knobs(&e, &q); CHECK(e.shed == 0 && e.cur.type[PX_B_FILTER] == PX_FLT_ENVWAH, "another type clears the shed"); }
    { px_preset_t q = e.cur; q.type[PX_B_FILTER] = PX_FLT_VOXWAH; px_engine_knobs(&e, &q); }

    /* unshed: it fades back in, from rest, with no click, and plays again */
    px_engine_shed(&e, PX_B_FILTER); run(&e, 0, 22016);
    px_engine_unshed(&e);
    CHECK(e.shed == 0, "unshed clears the set");
    worst = 0; run(&e, 22016, N); for (int i = 22017; i < N; i++) { const float d = fabsf(a[i] - a[i - 1]); if (d > worst) worst = d; }
    { static px_engine on_e; static float c[N]; px_engine_init(&on_e, FS); px_engine_set(&on_e, &on); for (int at = 0; at + 64 <= N; at += 64) px_engine_process(&on_e, x + at, c + at, 64);
      CHECK(diff(a, c, 66048, N) < 0.03f * rms(c, 66048, N), "after unshed the block plays as it did (difference %.5f of %.5f)", diff(a, c, 66048, N), rms(c, 66048, N)); }
    CHECK(worst < 4.0f * steady + 0.05f, "no click while it fades back in (largest step %.4f)", worst);

    /* a new preset clears it; the gate cannot be shed */
    px_engine_shed(&e, PX_B_FILTER); px_engine_shed(&e, PX_B_GATE);
    CHECK(e.shed == (1u << PX_B_FILTER), "the gate is never shed");
    px_engine_set(&e, &on); CHECK(e.shed == 0, "a new preset clears the shed set");

    /* a boost of some 20 dB is shed: the level stays, comes back with it, and is the player's when he switches it off */
    { px_preset_t p; chain(&p, 0, 0); p.on[PX_B_BST] = 1; p.type[PX_B_BST] = PX_BST_BMBOOST; px_type_defaults(PX_B_BST, PX_BST_BMBOOST, p.p[PX_B_BST]); p.p[PX_B_BST][0] = 100; p.patch_volume = 30;
      static float q[N]; memcpy(q, x, sizeof q); for (int i = 0; i < N; i++) x[i] *= 0.05f;
      px_engine_init(&e, FS); px_engine_set(&e, &p); run(&e, 0, N); run(&e, 0, N);
      const float full = rms(a, 44032, N), pv = e.patch_g, dry = rms(x, 44032, N) * pv;
      CHECK(full > 1.5f * dry, "the boost boosts (%.4f, dry %.4f)", full, dry);
      px_engine_bypass(&e, x, b, N); CHECK(fabsf(rms(b, 44032, N) / full - 1.0f) < 0.1f, "BYPASS keeps the preset's level (%.4f of %.4f)", rms(b, 44032, N), full);
      px_engine_shed(&e, PX_B_BST); run(&e, 0, N); CHECK(fabsf(rms(a, 44032, N) / full - 1.0f) < 0.1f, "the boost shed: the level stays (%.4f of %.4f)", rms(a, 44032, N), full);
      px_engine_unshed1(&e, PX_B_BST); run(&e, 0, N); CHECK(fabsf(rms(a, 44032, N) / full - 1.0f) < 0.02f && e.sgn[PX_B_BST] == 1.0f && e.sgl[PX_B_BST] == 1.0f, "the boost back: as before (%.4f of %.4f)", rms(a, 44032, N), full);
      px_engine_shed(&e, PX_B_BST); run(&e, 0, 22016); { px_preset_t o = e.cur; o.on[PX_B_BST] = 0; px_engine_knobs(&e, &o); } run(&e, 0, N);
      { px_preset_t o = p; o.on[PX_B_BST] = 0; px_engine_init(&ref, FS); px_engine_set(&ref, &o); for (int k = 0; k < 2; k++) for (int at = 0; at + 64 <= N; at += 64) px_engine_process(&ref, x + at, b + at, 64); }   /* never had it on */
      CHECK(diff(a, b, 66048, N) < 0.001f * rms(b, 66048, N), "switched off by the player: really off (difference %.7f of %.5f)", diff(a, b, 66048, N), rms(b, 66048, N));
      px_engine_set(&e, &p); px_engine_shed(&e, PX_B_BST); CHECK(e.sgn[PX_B_BST] == 1.0f, "shed before anything was played: no gain"); memcpy(x, q, sizeof q); }

    if (bad) { printf("%d problems\n", bad); return 1; }
    printf("LOAD SHEDDING (engine) ok: 0 problems\n"); return 0;
}
