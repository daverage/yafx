/* SPDX-License-Identifier: GPL-3.0-only
 * GATE NOISE GATE: a note that dies away closes it once (with 1 dB of hysteresis and no hold the ripple of a low string opened and closed it over and
 * over, a crackle), noise a little under THRESH does not keep it open, and it closes soon after a stopped string. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
#define FS 44100
#define N (FS * 5)
static px_engine e;
static float x[N], y[N];
static int bad;
#define CHECK(c, ...) do { if (!(c)) { ++bad; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static int run(int thr, int *closed)                   /* how often it opens; the sample it last closes at */
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_GATE] = 1; p.type[PX_B_GATE] = PX_GATE_NORMAL; p.p[PX_B_GATE][0] = (uint8_t)thr; p.p[PX_B_GATE][1] = 20;
    px_engine_init(&e, FS); px_engine_set(&e, &p);
    int was = 0, n = 0; *closed = -1;
    for (int i = 0; i < N; i++) { px_engine_process(&e, x + i, y + i, 1); if (e.gate_open && !was) n++; if (!e.gate_open && was) *closed = i; was = e.gate_open; }
    return n;
}
int main(void)
{
    static const float HZ[] = {30.9f, 41.2f, 55.0f, 82.4f, 110.0f, 196.0f, 659.0f}, BEAT[] = {0.0f, 1.3f, 7.0f};
    unsigned s = 1; int at, most = 0;
    for (unsigned h = 0; h < sizeof HZ / sizeof *HZ; h++) for (int b = 0; b < 3; b++) for (int thr = 30; thr <= 60; thr += 10) {
        for (int i = 0; i < N; i++) {
            const float t = (float)i / FS; s = s * 1664525u + 1013904223u;
            x[i] = 0.3f * expf(-2.5f * t) * (sinf(6.2831853f * fmodf(HZ[h] * t, 1.0f)) + 0.1f * sinf(6.2831853f * fmodf((HZ[h] + BEAT[b]) * t, 1.0f)) + 0.4f * sinf(6.2831853f * fmodf(2.0f * HZ[h] * t, 1.0f))) + 3e-5f * (float)(int)s / 2147483648.0f;
        }
        const int n = run(thr, &at); if (n > most) most = n;
        CHECK(n == 1 && at > 0, "%g Hz, beat %g Hz, THRESH %d: opened %d times", HZ[h], BEAT[b], thr, n);
    }
    const float th = powf(10.0f, (-80.0f + 24.0f) / 20.0f);                   /* THRESH 40 */
    for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; x[i] = i < FS ? 0.2f * sinf(6.2831853f * fmodf(110.0f * (float)i / FS, 1.0f)) : th * 0.66f * (float)(int)s / 2147483648.0f; }
    CHECK(run(40, &at) == 1 && at > FS && at < FS + FS / 2, "noise 3.6 dB under THRESH: it closes (%d)", at - FS);
    memset(x + FS, 0, sizeof(float) * (N - FS));
    CHECK(run(40, &at) == 1 && at < FS + FS / 2, "a stopped string: it closes in %d ms", (at - FS) / 44);
    printf("%s: opened at most %d time(s) in a dying note, closed %d ms after a stopped string\n", bad ? "NOISE GATE FAILED" : "NOISE GATE ok", most, (at - FS) / 44);
    return bad != 0;
}
