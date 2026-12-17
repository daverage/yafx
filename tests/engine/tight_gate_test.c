/* GATE TIGHT GATE (engine/px_tg.h): the catalogue, THRESH 0 and RANGE 0 untouched, a ringing note kept (low E1 up), a stopped string
 * closed sooner than NOISE GATE and NOISE SUPPRESSOR close it, no chatter, RANGE's depth, the pick let through at once. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
#define FS 44100
static px_engine e;
static int bad;
#define CHECK(c, ...) do { if (!(c)) { ++bad; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
enum { N = FS * 5 };
static float in[N], out[N];
static void preset(px_preset_t *p, int type, int rel)
{
    px_preset_base(p); memset(p->on, 0, sizeof p->on); p->valve_on = 0;
    p->on[PX_B_GATE] = 1; p->type[PX_B_GATE] = (uint8_t)type;
    uint8_t *q = p->p[PX_B_GATE]; memset(q, 0, 5);
    if (type == PX_GATE_NORMAL) { q[0] = 43; q[1] = (uint8_t)rel; }          /* the same -54 dBFS threshold */
    else if (type == PX_GATE_SUPPRESSOR) { q[0] = 50; q[1] = (uint8_t)rel; }
    else { q[0] = 50; q[1] = 100; q[2] = (uint8_t)rel; }
}
static void run(const px_preset_t *p)
{
    px_engine_init(&e, FS); px_engine_set(&e, p);
    for (int i = 0; i + 64 <= N; i += 64) px_engine_process(&e, in + i, out + i, 64);
}
static unsigned rs = 1;
static float wn(void) { rs = rs * 1664525u + 1013904223u; return ((float)(rs >> 8) / 16777216.0f) * 2.0f - 1.0f; }
/* a note (amplitude a, decay tau s) stopped at 'stop' s (a hand: 6 ms), over hiss of peak nz */
static void note(float f, float a, float tau, float stop, float nz)
{
    for (int i = 0; i < N; i++) {
        const float t = (float)i / FS, env = a * expf(-t / tau) * (t > stop ? expf(-(t - stop) / 0.006f) : 1.0f);
        in[i] = env * (sinf(6.2831853f * f * t) + 0.5f * sinf(12.566371f * f * t)) / 1.5f + nz * wn();
    }
}
static float closed_ms(float stop)                     /* ms after the stop until the output stays under -80 dBFS */
{
    int last = (int)(stop * FS);
    for (int i = last; i < N - 64; i++) if (fabsf(out[i]) > 1e-4f) last = i;
    return 1000.0f * ((float)last / FS - stop);
}
int main(void)
{
    px_preset_t p, q;
    CHECK(px_nparams(PX_B_GATE, PX_GATE_TIGHT) == 3, "three controls");
    {   /* NOISE REDUCER (id 2) is reserved: not in the menus, a saved one becomes NOISE SUPPRESSOR with its RELEASE, still on */
        px_preset_t r; px_preset_base(&r); r.on[PX_B_GATE] = 1; r.type[PX_B_GATE] = 2;
        static const uint8_t was[PX_NPAR] = {50, 60, 20, 80, 0}, now[PX_NPAR] = {40, 20, 0, 0, 0};
        memcpy(r.p[PX_B_GATE], was, PX_NPAR); px_preset_canonical(&r); px_preset_canonical(&r);
        CHECK(px_type_retired(PX_B_GATE, 2) && px_nlive(PX_B_GATE) == 3 && PX_GATE_TIGHT == 3, "NOISE REDUCER is reserved, three live gates");
        CHECK(r.on[PX_B_GATE] && r.type[PX_B_GATE] == PX_GATE_SUPPRESSOR && !memcmp(r.p[PX_B_GATE], now, PX_NPAR), "a saved NOISE REDUCER loads as NOISE SUPPRESSOR");
        static const uint8_t old[PX_NPAR] = {67, 20, 100, 35, 0}, moved[PX_NPAR] = {67, 20, 35, 0, 0};   /* (up to 0.15.0: THRESH, RELEASE, HUM, HUSH) */
        r.type[PX_B_GATE] = PX_GATE_X_SUPPRESSOR; memcpy(r.p[PX_B_GATE], old, PX_NPAR); px_preset_canonical(&r); px_preset_canonical(&r);
        CHECK(px_type_retired(PX_B_GATE, 1) && r.on[PX_B_GATE] && r.type[PX_B_GATE] == PX_GATE_SUPPRESSOR && !memcmp(r.p[PX_B_GATE], moved, PX_NPAR), "a saved NOISE SUPPRESSOR with HUM keeps THRESH, RELEASE and HUSH");
    }
    for (int z = 0; z < 2; z++) {                      /* THRESH 0, RANGE 0: the gate off, bit for bit */
        static float ref[N];
        note(110, 0.1f, 1.0f, 2.0f, 0.0005f);
        preset(&p, PX_GATE_TIGHT, 50); q = p; q.on[PX_B_GATE] = 0; run(&q); memcpy(ref, out, sizeof ref);
        p.p[PX_B_GATE][z] = 0; run(&p);
        CHECK(!memcmp(ref, out, sizeof ref), "%s 0 is transparent", z ? "RANGE" : "THRESH");
    }
    static const float F[] = {41.2f, 61.7f, 82.4f, 110, 196, 659};
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) {   /* ringing down: open until the note is under THRESH - 6 dB, one closing */
        preset(&p, PX_GATE_TIGHT, 50);
        note(F[i], 0.2f, 0.6f, 99.0f, 0.0f);
        px_engine_init(&e, FS); px_engine_set(&e, &p);
        int tr = 0, was = 0, tclose = 0; float ming = 1.0f;
        for (int k = 0; k < N; k++) {
            px_engine_process(&e, in + k, out + k, 1);
            if (e.tg.open != was) { tr++; was = e.tg.open; if (!was) tclose = k; }
            if (was && k > 400 && e.tg.g < ming) ming = e.tg.g;
        }
        const float lv = 20.0f * log10f(0.2f) - 8.686f * ((float)tclose / FS) / 0.6f;
        printf("  %5.1f Hz: %d transitions, closes with the note at %.1f dBFS\n", F[i], tr, lv);
        CHECK(tr == 2, "%.0f Hz: no chatter (%d)", F[i], tr);
        CHECK(ming > 0.999f, "%.0f Hz: the note untouched while open", F[i]);
        CHECK(lv < -57.0f, "%.0f Hz: kept to about 6 dB under THRESH (%.1f)", F[i], lv);
        CHECK(!e.tg.tight, "%.0f Hz: a ringing note is not a stopped one", F[i]);
    }
    for (int rel = 20; rel <= 80; rel += 30) {         /* stopped at full level over -66 dBFS hiss, RELEASE short to long */
        float ms[3]; static const int T[3] = {PX_GATE_NORMAL, PX_GATE_SUPPRESSOR, PX_GATE_TIGHT};
        for (int i = 0; i < 3; i++) { rs = 1; note(82.4f, 0.2f, 1.5f, 1.0f, 0.0005f); preset(&p, T[i], rel); run(&p); ms[i] = closed_ms(1.0f); }
        printf("  palm mute, RELEASE %d: silent after NOISE GATE %.0f ms, SUPPRESSOR %.0f ms, TIGHT GATE %.0f ms\n", rel, ms[0], ms[1], ms[2]);
        CHECK(ms[2] < 80.0f && ms[2] < ms[0] && ms[2] < ms[1], "closes first when the string is stopped");
    }
    preset(&p, PX_GATE_TIGHT, 20); p.p[PX_B_GATE][1] = 25; note(110, 0.2f, 1.0f, 0.5f, 0.0f); run(&p);
    CHECK(fabsf(20.0f * log10f(e.tg.g) + 20.0f) < 0.1f, "RANGE 25 is -20 dB (%.2f)", 20.0f * log10f(e.tg.g));
    float sg[64], x[64]; for (int k = 0; k < 64; k++) x[k] = 0.05f;
    tg_detect(&e, x, 64, sg); CHECK(sg[40] > 0.99f, "a pick opens it within 1 ms (%.3f)", sg[40]);
    /* a pitch block before the gate: its late voice is let out */
    p.order[0] = PX_B_PITCH; p.order[1] = PX_B_GATE; for (int i = 2, b2 = 0; b2 < PX_NBLK; b2++) if (b2 != PX_B_PITCH && b2 != PX_B_GATE) p.order[i++] = (uint8_t)b2;
    p.on[PX_B_PITCH] = 1; px_engine_set(&e, &p); CHECK(e.tg.late > 4000u, "the gate waits for a pitch block before it (%u)", e.tg.late);
    printf("tight gate: %d problems\n", bad);
    return bad != 0;
}
