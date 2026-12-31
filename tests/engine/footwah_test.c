/* SPDX-License-Identifier: GPL-3.0-only
 * FILTER FOOT WAH (engine/px_footwah.h) through the whole engine, moved as a footswitch moves it (px_engine_knobs): dry until it is pressed, up to the toe
 * in GLIDE, back when let go, dry again after AUTO OFF; the same wah as FIXED WAH when it stands still; no clicks. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
#define FS 44100
#define N (FS * 4 / 64 * 64)
static px_engine e, f;
static float x[N], y[N], dry[N], z[N];
static int bad, at;
#define CHECK(c, ...) do { if (!(c)) { ++bad; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static px_preset_t pat(int type, int on, int p0, int p1, int p2, int p3, int p4)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_FILTER] = (uint8_t)on; p.type[PX_B_FILTER] = (uint8_t)type;
    const uint8_t q[5] = {(uint8_t)p0, (uint8_t)p1, (uint8_t)p2, (uint8_t)p3, (uint8_t)p4}; memcpy(p.p[PX_B_FILTER], q, 5);
    return p;
}
static void go(float ms) { const int to = at + (int)(ms * 44.1f) / 64 * 64; for (; at < to && at + 64 <= N; at += 64) px_engine_process(&e, x + at, y + at, 64); }
static void start(const px_preset_t *p) { px_engine_init(&e, FS); px_engine_set(&e, p); at = 0; }
static int same(int a, int b) { for (int i = a; i < b; i++) if (fabsf(y[i] - dry[i]) > 1e-6f) return 0; return 1; }
int main(void)
{
    char t[16]; uint8_t d[PX_NPAR]; const int F = PX_FLT_FOOTWAH;
    px_type_defaults(PX_B_FILTER, F, d);
    CHECK(px_nparams(PX_B_FILTER, F) == 5 && !strcmp(px_type_name(PX_B_FILTER, F), "FOOT WAH") && d[0] == 0 && d[1] == 50 && d[3] == 0 && d[4] == 50, "the catalogue and the defaults");
    static const struct { int k, v; const char *s; } TX[] = {{0, 0, "HEEL"}, {0, 100, "TOE"}, {1, 50, "300 MS"}, {1, 0, "OFF"}, {3, 100, "+12"}, {4, 50, "500 MS"}, {4, 0, "OFF"}, {4, 100, "2000 MS"}};
    for (unsigned i = 0; i < sizeof TX / sizeof *TX; i++) { memset(t, 0, sizeof t); px_param_text(PX_B_FILTER, F, TX[i].k, TX[i].v, t); CHECK(!strcmp(t, TX[i].s), "setting %d at %d reads %s, not %s", TX[i].k, TX[i].v, t, TX[i].s); }

    for (int i = 0; i < N; i++) { float s = 0; for (int h = 1; h < 30; h++) s += sinf(6.2831853f * fmodf(110.0f * (float)h * (float)i / FS, 1.0f)) / (float)h; x[i] = 0.05f * s; }
    px_preset_t heel = pat(F, 1, 0, 50, 50, 0, 50), toe = pat(F, 1, 100, 50, 50, 0, 50), none = pat(F, 0, 0, 50, 50, 0, 50);
    px_engine_init(&f, FS); px_engine_set(&f, &none); for (int i = 0; i + 64 <= N; i += 64) px_engine_process(&f, x + i, dry + i, 64);

    start(&heel); go(500); CHECK(same(0, at) && e.fw.mix == 0.0f, "not pressed: the dry guitar");
    int a = at; px_engine_knobs(&e, &toe); go(150); const float mid = e.fw.w.pos; go(135); const float near = e.fw.w.pos; go(65);
    CHECK(mid > 0.4f && mid < 0.6f && near > 0.88f && near < 1.0f && e.fw.w.pos == 1.0f && e.fw.mix == 1.0f, "pressed: %.2f at 150 ms, %.2f at 285 ms, then the toe (%.3f)", mid, near, e.fw.w.pos);
    go(600); CHECK(e.fw.w.pos == 1.0f && e.fw.mix == 1.0f && !same(at - 6400, at), "held: it stays at the toe");
    { px_preset_t fx = pat(PX_FLT_VOXWAH, 1, 100, 50, 0, 50, 50); px_engine_init(&f, FS); px_engine_set(&f, &fx); for (int i = 0; i + 64 <= at; i += 64) px_engine_process(&f, x + i, z + i, 64);
      float w = 0; for (int i = at - 6400; i < at; i++) w = fmaxf(w, fabsf(z[i] - y[i])); CHECK(w < 1e-4f, "at the toe it is FIXED WAH at 100 (%.6f)", w); }
    px_engine_knobs(&e, &heel); go(350); CHECK(e.fw.w.pos == 0.0f && e.fw.mix == 1.0f, "let go: back at the heel, still on");
    go(400); CHECK(e.fw.mix == 1.0f, "and on for a while"); go(150); CHECK(e.fw.mix == 0.0f, "then off (%.2f)", e.fw.mix);
    const int b = at; go(300); CHECK(same(b, at), "off: the dry guitar again");
    px_engine_knobs(&e, &toe); go(150); const float half = e.fw.w.pos; px_engine_knobs(&e, &heel); go(20); const float turn = e.fw.w.pos; go(230); CHECK(half > 0.4f && turn < half && turn > half - 0.15f && e.fw.w.pos == 0.0f, "let go half way: it turns round there (%.2f, %.2f)", half, turn);
    go(200); px_engine_knobs(&e, &toe); go(100); CHECK(e.fw.mix == 1.0f && e.fw.w.pos > 0.2f, "pressed again before it goes off: on from the heel");
    { float sa = 0, w = 0; for (int i = a - 4410; i < a; i++) sa = fmaxf(sa, fabsf(y[i] - y[i - 1])); for (int i = 0; i < at - 1; i++) if (i > 0) w = fmaxf(w, fabsf(y[i] - y[i - 1]));
      float tw = 0; for (int i = N / 8; i < at && i < N; i++) tw = fmaxf(tw, fabsf(z[i] - z[i - 1])); CHECK(w < 1.6f * fmaxf(sa, tw), "no click, all the way through (largest step %.4f; dry %.4f, parked at the toe %.4f)", w, sa, tw); }

    /* AUTO OFF 0: never; other settings turned while it is off do not wake it; a preset loaded with PEDAL up is there at once; the block switched on starts dry */
    px_preset_t never = pat(F, 1, 0, 50, 50, 0, 0); start(&never); go(1500); CHECK(e.fw.mix == 1.0f, "AUTO OFF at OFF: the wah stays on");
    start(&heel); go(100); px_preset_t pk = pat(F, 1, 0, 60, 90, 20, 50); px_engine_knobs(&e, &pk); go(300); CHECK(same(0, at), "its settings turned while it is off: still dry");
    start(&toe); go(5); CHECK(e.fw.w.pos == 1.0f && e.fw.mix == 1.0f, "loaded at the toe: there at once");
    start(&none); go(100); px_engine_knobs(&e, &heel); go(400); CHECK(same(0, at), "the block switched on: dry until it is pressed");
    px_preset_t q0 = pat(F, 1, 0, 0, 50, 0, 1), q1 = pat(F, 1, 100, 0, 50, 0, 1); start(&q0); go(50); px_engine_knobs(&e, &q1); go(60); CHECK(e.fw.w.pos == 1.0f, "GLIDE 0: at once"); px_engine_knobs(&e, &q0); go(80); CHECK(e.fw.mix == 0.0f, "the shortest AUTO OFF");
    for (int i = 0; i < N; i++) x[i] = (i / 50 & 1) ? 1.0f : -1.0f;
    px_preset_t l0 = pat(F, 1, 0, 30, 100, 100, 20), l1 = pat(F, 1, 100, 30, 100, 100, 20); start(&l0); float pkv = 0; for (int i = 0; i < 40; i++) { px_engine_knobs(&e, i & 1 ? &l0 : &l1); go(70); } for (int i = 0; i < at; i++) pkv = fmaxf(pkv, isfinite(y[i]) ? fabsf(y[i]) : 99.0f);
    CHECK(pkv < 8.0f, "a full-scale square, pumped: bounded (%.2f)", pkv);
    printf("%s\n", bad ? "FOOT WAH FAILED" : "FOOT WAH ok");
    return bad != 0;
}
