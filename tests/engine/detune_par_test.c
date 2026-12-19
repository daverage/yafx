/* SPDX-License-Identifier: GPL-3.0-only
 * 0.18.0 (RANKED-UPDATES 28): DETUNE with its lower voice on the second core (detune_par) must be BIT FOR BIT the serial result:
 *   - one thread, two threads, a refused post: output equal to px_wp4_on = 0 on every sample, with CENTS and MIX moved mid-run (the glide's Newton step) and a stretch at MIX 0;
 *   - a helper lost part way (join < 0): finite, the first samples equal, the lower voice back within a second and its level near the serial one.
 * cc -O2 -fno-builtin -ffp-contract=off -DPX_WP4_ERB=1 -Iengine -pthread tests/engine/detune_par_test.c firmware/px_math.c -lm
 */
#include "../../engine/px_dsp.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
enum { NBLOCKS = 700 };
static float sig[NBLOCKS * 64], ref[NBLOCKS * 64], got[NBLOCKS * 64];
static int mode, kill_after;
static void (*volatile jobfn)(uint32_t); static volatile uint32_t jobarg;
static atomic_int req, ack, quit;
static void *helper(void *arg)
{
    (void)arg; int seen = 0;
    while (!atomic_load_explicit(&quit, memory_order_acquire))
        if (atomic_load_explicit(&req, memory_order_acquire) != seen) {
            seen = atomic_load_explicit(&req, memory_order_acquire);
            jobfn(jobarg);
            atomic_store_explicit(&ack, seen, memory_order_release);
        }
    return 0;
}
static int h_fork(void (*fn)(uint32_t), uint32_t arg)
{
    if (mode == 0) return 0;                              /* refused */
    if (mode == 1) { fn(arg); return 1; }                 /* run at once */
    if (mode == 3) { if (kill_after >= 0 && kill_after < dtj.n) dtj.n = kill_after; fn(arg); return 1; }   /* the helper dies after kill_after samples */
    jobfn = fn; jobarg = arg;
    atomic_store_explicit(&req, atomic_load(&req) + 1, memory_order_release);
    return 1;
}
static int h_join(void)
{
    if (mode == 3) { px_wp4_on = 0; return -1; }                  /* the second core is retired (a_c1_off): one core from the next block on */
    if (mode == 1) return 0;
    const int want = atomic_load(&req);
    while (atomic_load_explicit(&ack, memory_order_acquire) != want) { }
    return 0;
}
static void render(float *out, int on, int mode_, int kill)
{
    static px_engine e; px_preset_t p; px_preset_base(&p);
    mode = mode_; kill_after = kill; px_wp4_on = on; px_wp4_fork = h_fork; px_wp4_join = h_join;
    for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
    p.type[PX_B_PITCH] = PX_PIT_DETUNE; px_type_defaults(PX_B_PITCH, PX_PIT_DETUNE, p.p[PX_B_PITCH]);
    p.on[PX_B_PITCH] = 1; p.p[PX_B_PITCH][0] = 40; p.p[PX_B_PITCH][1] = 60;
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
    for (int b = 0; b < NBLOCKS; b++) {
        if (b == 150) { p.p[PX_B_PITCH][0] = 95; px_engine_knobs(&e, &p); }
        if (b == 260) { p.p[PX_B_PITCH][1] = 0; px_engine_knobs(&e, &p); }
        if (b == 360) { p.p[PX_B_PITCH][1] = 80; p.p[PX_B_PITCH][0] = 5; px_engine_knobs(&e, &p); }
        px_engine_process(&e, sig + b * 64, out + b * 64, 64);
    }
}
static double energy(const float *x, int a, int b) { double s = 0; for (int i = a; i < b; i++) s += (double)x[i] * x[i]; return s; }
int main(void)
{
    unsigned s = 5u;
    for (int i = 0; i < NBLOCKS * 64; i++) { s = s * 1664525u + 1013904223u; sig[i] = 0.12f * sinf(6.2831853f * 220.0f * i / 44100.0f) + 0.04f * sinf(6.2831853f * 331.0f * i / 44100.0f) + 0.01f * ((float)(s >> 9) / 8388608.0f - 1.0f); }
    pthread_t th; pthread_create(&th, 0, helper, 0);
    render(ref, 0, 0, 0);
    static const char *const N[3] = {"a refused post", "the helper run at once", "a second thread"};
    for (int m = 0; m < 3; m++) {
        render(got, 1, m, 0);
        int bad = 0; for (int i = 0; i < NBLOCKS * 64; i++) if (got[i] != ref[i]) bad++;
        CHECK(!bad, "%s: %d samples differ from the serial DETUNE", N[m], bad);
    }
    for (int kill = 0; kill <= 40; kill += 20) {
        render(got, 1, 3, kill);
        int fin = 1, early = 1; for (int i = 0; i < NBLOCKS * 64; i++) if (!isfinite(got[i])) fin = 0;
        for (int i = 0; i < kill && i < 64; i++) if (got[i] != ref[i]) early = 0;
        const double a = energy(got, (NBLOCKS - 100) * 64, NBLOCKS * 64), b = energy(ref, (NBLOCKS - 100) * 64, NBLOCKS * 64);
        CHECK(fin && early && sqrt(a / b) > 0.9 && sqrt(a / b) < 1.1, "helper lost after %d samples: finite %d, first samples equal %d, level %.2f", kill, fin, early, sqrt(a / b));
        printf("helper lost once after %d samples, the core retired: level %.2f of the serial\n", kill, sqrt(a / b));
    }
    atomic_store(&quit, 1); pthread_join(th, 0);
    printf("%s detune_par_test (%d failures)\n", fails ? "FAIL" : "OK", fails);
    return fails != 0;
}
