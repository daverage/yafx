/* USER IR (CAB, engine/px_ir.h): the partitioned convolution against the plain one, the slots, and the memory it shares.
 *  - the FFT against a DFT and back; the convolution against a direct FIR; no latency
 *  - an empty slot passes the sound; another slot is a full change, the other settings are knobs and glide without a step
 *  - whatever amp, delay and reverb play beside it, on one core or two, the output is the one with memory of its own, bit for bit
 *  - the delay keeps its length without NAM; SHIMMER and NAM work again after it */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define PX_NAM_SLOTS 1
#include "px_dsp.c"
int px_nam_user(int s, char *n, float *l, int *t, float *w) { (void)s; (void)n; (void)l; (void)t; (void)w; return 0; }
int px_frz_user(int id, float *w) { (void)id; (void)w; return 0; }
static float IRS[2][PX_IR_LEN];
static int reads;
int px_ir_user(int slot, char *name12, float *h)       /* slots 0 and 1 hold IRs, the others are empty */
{
    if (slot < 0 || slot > 1) return 0;
    strcpy(name12, slot ? "TEST B" : "TEST A");
    if (h) { memcpy(h, IRS[slot], sizeof IRS[slot]); reads++; }
    return 1;
}
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static unsigned r = 99;
static float rnd(void) { r = r * 1664525u + 1013904223u; return (float)(r >> 8) / 16777216.0f - 0.5f; }
static px_engine E, E2;
static ir_work own; static ir_spec ownh[IR_P];
enum { N = 64 * 700, M = 64 * 300 };           /* M: beside other effects (0.4 s: the memory shared with NAM is written through in 0.2) */
static float x[N], y[N], z[N], quiet[64];
static int slot_knob(int s) { for (int v = 0; v <= 100; v++) if (px_ir_slot(v) == s) return v; return -1; }
static void ir_preset(px_preset_t *p, int slot)
{
    px_preset_factory(p, 0); px_order_default(p->order); p->rt_split = 0; p->valve_on = 0;
    for (int b = 0; b < PX_NBLK; b++) { p->on[b] = 0; if (b != PX_B_GATE) for (int k = 0; k < 5; k++) p->p[b][k] = 50; }
    p->on[PX_B_CAB] = 1; p->type[PX_B_CAB] = PX_CAB_IR; px_type_defaults(PX_B_CAB, PX_CAB_IR, p->p[PX_B_CAB]);
    p->p[PX_B_CAB][0] = (uint8_t)slot_knob(slot);
}
static void play(const px_preset_t *p, float *out, int priv, int two)   /* priv: USER IR in memory of its own */
{
    px_engine_init(&E, 44100.0f); px_engine_set(&E, p);
    if (priv) { own = *(ir_work *)E.ir_w; memcpy(ownh, E.ir_h, sizeof ownh); E.ir_w = &own; E.ir_h = ownh; }
    px_tail_on = two ? 2 : 0;
    for (int i = 0; i < M; i += 64) px_engine_process(&E, x + i, out + i, 64);
    px_tail_on = 0;
}
static double db(double a, double b) { return 10.0 * log10(a / (b + 1e-300) + 1e-300); }
int main(void)
{
    for (int s = 0; s < 2; s++) for (int i = 0; i < PX_IR_LEN; i++) IRS[s][i] = rnd() * expf(-(float)i / (s ? 60.0f : 200.0f)) * (i ? 1.0f : 4.0f);
    ir_tables(&own);
    {
        float a[IR_F], b[IR_F]; double e = 0, m = 0, ed = 0;
        for (int i = 0; i < IR_F; i++) a[i] = b[i] = rnd();
        ir_rfft(&own, b);
        for (int k = 0; k <= 64; k++) {
            double re = 0, im = 0;
            for (int n = 0; n < IR_F; n++) { re += a[n] * cos(2 * M_PI * k * n / 128.0); im -= a[n] * sin(2 * M_PI * k * n / 128.0); }
            const double gr = k == 0 ? b[0] : k == 64 ? b[1] : b[2 * k], gi = k == 0 || k == 64 ? 0.0 : b[2 * k + 1];
            ed += (gr - re) * (gr - re) + (gi - im) * (gi - im);
        }
        ir_irfft(&own, b);
        for (int i = 0; i < IR_F; i++) { const double d = b[i] / 128.0 - a[i]; e += d * d; m += a[i] * a[i]; }
        printf("FFT against the DFT %.1f dB, there and back %.1f dB\n", db(ed, m * 128), db(e, m));
        CHECK(db(ed, m * 128) < -120 && db(e, m) < -120, "the FFT");
    }
    for (int i = 0; i < N; i++) x[i] = 0.3f * sinf((float)i * 0.0157f) * (float)(i % 9000 < 5000) + 0.02f * rnd();
    {                                                  /* the player alone against the FIR, level and all */
        px_engine e = {0}; e.ir_w = &own; e.ir_h = ownh;
        ir_spectra(&own, IRS[0], ownh); ir_rest(&e);
        for (int i = 0; i < N; i++) y[i] = x[i];
        for (int i = 0; i < N; i += 64) ir_run(&e, y + i);
        double lp = 0, en = 0, er = 0, m = 0; for (int i = 0; i < PX_IR_LEN; i++) { lp += 0.03 * (IRS[0][i] - lp); en += pow(lp + 0.2 * IRS[0][i], 2); }   /* (IR_LOUD's shelf) */
        for (int n = 0; n < N; n++) { double c = 0; for (int k = 0; k < PX_IR_LEN && k <= n; k++) c += IRS[0][k] * x[n - k]; c *= IR_LOUD / sqrt(en); er += (y[n] - c) * (y[n] - c); m += c * c; }
        printf("the convolution against the direct one, at the same sample: %.1f dB\n", db(er, m));
        CHECK(db(er, m) < -110, "the convolution");
    }
    px_preset_t p, q; char nm[12];
    {
        ir_preset(&p, 1); px_engine_init(&E, 44100.0f); reads = 0; px_engine_set(&E, &p);
        CHECK(E.ir_ok && E.ir_slot == 1 && reads == 1, "slot 2 loaded, once");
        CHECK(E.dly_n == PX_DLY_N, "without NAM the delay keeps its length (%d)", E.dly_n);
        px_engine_set(&E, &p); CHECK(reads == 1, "the same IR is not read again");
        CHECK(px_ir_name(1, nm) && !strcmp(nm, "TEST B") && !px_ir_name(5, nm) && !strcmp(nm, "U6 EMPTY"), "names (%s)", nm);
        q = p; q.p[PX_B_CAB][0] = (uint8_t)slot_knob(0); CHECK(px_engine_change(&E, &q) == PX_CH_FULL, "another slot is a full change");
        q = p; q.p[PX_B_CAB][1] = 60; q.p[PX_B_CAB][2] = 60; q.p[PX_B_CAB][3] = 80;
        CHECK(px_engine_change(&E, &q) == PX_CH_KNOBS, "the cuts and LEVEL are knobs");
        for (int i = 0; i < N; i++) y[i] = 0.2f * sinf((float)i * 0.0157f);
        float was = 0, st = 0, st2 = 0;
        for (int b = 0; b < 700; b++) {
            if (b == 350) px_engine_knobs(&E, &q);
            px_engine_process(&E, y + 64 * b, z, 64);
            for (int i = 0; i < 64; i++) { const float d = fabsf(z[i] - was); was = z[i]; if (b > 300 && b < 350 && d > st) st = d; if (b >= 350 && d > st2) st2 = d; }
        }
        CHECK(E.ir_ok && reads == 1 && st2 < 6.0f * st, "LOW CUT, HIGH CUT and LEVEL moved at once: no step (%.4f, before %.4f)", (double)st2, (double)st);   /* (LEVEL is +7 dB) */
        ir_preset(&q, 4); px_engine_init(&E, 44100.0f); px_engine_set(&E, &q); CHECK(!E.ir_ok, "an empty slot");
        for (int i = 0; i < N; i += 64) px_engine_process(&E, x + i, y + i, 64);
        q.on[PX_B_CAB] = 0; px_engine_init(&E2, 44100.0f); px_engine_set(&E2, &q);
        double er = 0, m = 0; const double g = 1.0;
        for (int i = 0; i < N; i += 64) { px_engine_process(&E2, x + i, z + i, 64); for (int k = i; k < i + 64; k++) { er += pow(y[k] - g * z[k], 2); m += pow(g * z[k], 2); } }
        CHECK(db(er, m) < -60, "an empty slot passes the sound (%.1f dB)", db(er, m));
    }
    int cases = 0, differ = 0, dmin = 1 << 30;
    for (int amp = 0; amp < PX_AMP_COUNT; amp++) for (int rev = 0; rev < PX_REV_COUNT; rev++) for (int two = 0; two < 2; two++) {
        if (amp == PX_AMP_FROZEN || (amp != PX_AMP_NAM && (amp + rev) % 4)) continue;   /* every reverb with NAM, a quarter of the rest */
        ir_preset(&p, amp & 1); p.on[PX_B_AMP] = p.on[PX_B_DELAY] = p.on[PX_B_REVERB] = p.on[PX_B_DRIVE] = 1;
        p.type[PX_B_AMP] = (uint8_t)amp; p.type[PX_B_REVERB] = (uint8_t)rev; p.type[PX_B_DELAY] = (uint8_t)((amp + rev) % PX_DLY_COUNT); p.type[PX_B_DRIVE] = PX_DRV_TS9;
        p.p[PX_B_DELAY][0] = 90;                       /* long: all of its line is written */
        play(&p, y, 0, two); const int dn = E.dly_n; play(&p, z, 1, two);
        if (amp == PX_AMP_NAM && dn < dmin) dmin = dn;
        double m = 0; int d = 0; for (int i = 0; i < M; i++) { d += y[i] != z[i]; m += (double)y[i] * y[i]; }
        cases++; if (d || !(m > 1e-3) || m != m) { differ++; printf("amp %d reverb %d cores %d: %d samples differ, energy %g\n", amp, rev, two + 1, d, m); }
    }
    printf("%d chains beside other effects, %d not as with its own memory; the shortest delay line with NAM %.0f ms\n", cases, differ, (dmin - 600) / 22.05);
    CHECK(!differ && dmin > 2000, "the memory it shares");
    {                                                  /* and what shared with it works afterwards: as if it had never been there */
        static const int SEQ[][2] = {{PX_AMP_NAM, PX_REV_SHIMMER}, {PX_AMP_5150, PX_REV_SHIMMER}, {PX_AMP_NAM, PX_REV_HALL}};
        for (int c = 0; c < 3; c++) for (int before = 0; before < 2; before++) {
            ir_preset(&p, 0); p.on[PX_B_DELAY] = p.on[PX_B_REVERB] = 1; p.type[PX_B_AMP] = PX_AMP_NAM /* (off: a network at rest puts out a small constant) */; p.type[PX_B_REVERB] = before ? PX_REV_SHIMMER : PX_REV_HALL;
            q = p; q.on[PX_B_AMP] = 1; q.type[PX_B_AMP] = (uint8_t)SEQ[c][0]; q.type[PX_B_REVERB] = (uint8_t)SEQ[c][1]; q.type[PX_B_CAB] = 0; q.type[PX_B_DELAY] = 1;
            int dn = 0;
            for (int with = 0; with < 2; with++) {     /* (the reference: the same patches with a modelled cabinet first; the reverb's slow movement is then at the same place) */
                float *o = with ? z : y;
                p.type[PX_B_CAB] = with ? PX_CAB_IR : PX_CAB_412GB;
                px_engine_init(&E, 44100.0f); px_engine_set(&E, &p); for (int i = 0; i < N / 4; i += 64) px_engine_process(&E, quiet, o + i, 64);   /* (silent: no tail of the first patch, only what lies in the memory) */
                px_engine_set(&E, &q); for (int i = 0; i < N; i += 64) px_engine_process(&E, x + i, o + i, 64);
                if (!with) dn = E.dly_n;
            }
            double er = 0, m = 0; for (int i = N / 2; i < N; i++) { er += pow(y[i] - z[i], 2); m += pow(y[i], 2); }
            CHECK(E.dly_n == dn && db(er, m) < -60, "a patch after one with USER IR (%d, %d): %.1f dB apart, delay %d of %d", c, before, db(er, m), E.dly_n, dn);
        }
    }
    printf("%s ir_test (%d failures)\n", bad ? "FAIL" : "OK", bad);
    return bad != 0;
}
