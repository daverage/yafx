/* The PA output (global settings: engine/px_pa.h): the cabinet IR and the room reverb.
 *  - both off (the defaults): the output is bit for bit the engine without globals
 *  - CAB IR alone: the output is the chain's convolved with PA_IR, PA_B samples late (FFT convolution)
 *  - the cabinet's level: 0 dB on average over 100 Hz .. 4 kHz (within 1 dB), highs above 8 kHz cut
 *  - ROOM: MIX 0 is the dry signal; a click leaves a tail that grows longer with DECAY and dies away
 *  - the room at its extremes (MIX, DECAY 100, a loud input): finite and bounded
 *  - stored settings out of range are clamped */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define FS 44100.0f
enum { N = 44100 * 4 };
static float x[N], y[N], z[N];
static px_engine e1, e0;
static void flat(px_preset_t *p) { px_preset_base(p); for (int k = 0; k < PX_NBLK; k++) p->on[k] = 0; }
static void run(px_engine *e, const px_global_t *g, const float *in, float *out)
{
    px_preset_t p; flat(&p); px_engine_init(e, FS); px_engine_set(e, &p); if (g) px_engine_globals(e, g);
    for (int at = 0; at + 64 <= N; at += 64) px_engine_process(e, in + at, out + at, 64);
}
static double energy(const float *s, int a, int b) { double t = 0; for (int i = a; i < b; i++) t += (double)s[i] * s[i]; return t; }
static float tail_db(int dec)                          /* the room's tail 0.5 .. 1 s after a click, against its first 0.1 s */
{
    px_global_t g; px_global_default(&g); g.rv = 1; g.rv_mix = 100; g.rv_dec = (uint8_t)dec;
    memset(x, 0, sizeof x); x[4410] = 0.5f;
    run(&e1, &g, x, y); run(&e0, 0, x, z);
    for (int i = 0; i < N; i++) y[i] -= z[i];            /* the room alone */
    return 10.0f * (float)log10(energy(y, 4410 + 22050, 4410 + 44100) / 5.0 / (energy(y, 4410, 4410 + 4410) + 1e-30) + 1e-30);
}
int mock_ok;
static int mock_load(const float *hr, const float *hi, int k) { (void)hr; (void)hi; (void)k; return 0; }
static int mock_cab(const float *in, float *out) { (void)in; if (mock_ok <= 0) return 1; mock_ok--; memset(out, 0, PA_B * sizeof(float)); return 0; }
int main(void)
{
    px_global_t g;
    unsigned s = 7u;
    for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; x[i] = 0.3f * ((float)(s >> 9) / 8388608.0f - 1.0f); }
    px_global_default(&g); run(&e1, &g, x, y); run(&e0, 0, x, z);
    CHECK(!memcmp(y, z, sizeof y) && !e1.glob.ir && !e1.glob.rv, "defaults: the PA output off, the output bit for bit the same");

    /* the IR: an impulse through a quiet chain (no blocks on) comes back as PA_IR, as the chain passes it */
    memset(x, 0, sizeof x); x[1000] = 0.25f;
    run(&e0, 0, x, z);
    px_global_default(&g); g.ir = 1; run(&e1, &g, x, y);
    { double err = 0, ref = 0;                          /* y = z convolved with PA_IR */
      for (int i = 900; i < 1000 + 2 * PA_IR_N; i++) { double c = 0; for (int j = 0; j < PA_IR_N && j <= i; j++) c += (double)PA_IR[j] * z[i - j]; err += (c - y[i + PA_B]) * (c - y[i + PA_B]); ref += c * c; }
      CHECK(err < 1e-8 * ref, "CAB IR: the chain convolved with PA_IR, PA_B samples late (error %.2e of %.2e)", err, ref);
      for (int i = 0; i < 1000 + PA_B; i++) if (fabsf(y[i]) > 1e-6f) { CHECK(0, "CAB IR: nothing before the impulse's block"); break; } }
    { int lo_n = 0; double lo = 0, hi = 0;               /* the IR's own response */
      for (int j = 0; j < 40; j++) { const double w = 6.283185307179586 * 100.0 * pow(40.0, j / 39.0) / FS; double re = 0, im = 0;
        for (int k = 0; k < PA_IR_N; k++) { re += PA_IR[k] * cos(w * k); im += PA_IR[k] * sin(w * k); } lo += re * re + im * im; lo_n++; }
      for (int j = 0; j < 10; j++) { const double w = 6.283185307179586 * (9000.0 + 1000.0 * j) / FS; double re = 0, im = 0;
        for (int k = 0; k < PA_IR_N; k++) { re += PA_IR[k] * cos(w * k); im += PA_IR[k] * sin(w * k); } hi += (re * re + im * im) / 10.0; }
      const double ldb = 10 * log10(lo / lo_n), hdb = 10 * log10(hi);
      CHECK(fabs(ldb) < 1.0 && hdb < ldb - 12.0, "CAB IR level: 100 Hz .. 4 kHz %.2f dB, 9 .. 18 kHz %.1f dB", ldb, hdb); }

    /* the room */
    for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; x[i] = 0.3f * ((float)(s >> 9) / 8388608.0f - 1.0f); }
    px_global_default(&g); g.rv = 1; g.rv_mix = 0; run(&e1, &g, x, y); run(&e0, 0, x, z);
    CHECK(!memcmp(y, z, sizeof y), "ROOM, MIX 0: the dry signal");
    { const float a = tail_db(0), b = tail_db(35), c = tail_db(100);
      CHECK(a < b - 6.0f && b < c - 6.0f && c < -10.0f, "ROOM tail 0.5 .. 1 s after a click: DECAY 0 %.1f dB, 35 %.1f dB, 100 %.1f dB", a, b, c); }
    { px_global_default(&g); g.rv = 1; g.rv_mix = 100; g.rv_dec = 100;   /* a long room: it still dies away */
      memset(x, 0, sizeof x); x[4410] = 0.5f; run(&e1, &g, x, y); run(&e0, 0, x, z);
      for (int i = 0; i < N; i++) y[i] -= z[i];
      const double a = energy(y, 4410, 4410 + 4410), b = energy(y, N - 44100, N) / 10.0;
      CHECK(b < a * 1e-4, "ROOM DECAY 100: 3 .. 4 s after a click %.1f dB under the start", 10 * log10(a / (b + 1e-30))); }
    { px_global_default(&g); g.ir = 1; g.rv = 1; g.rv_mix = 100; g.rv_dec = 100; g.rv_tone = 100;   /* extremes, a loud input */
      for (int i = 0; i < N; i++) x[i] = (i / 2000) & 1 ? 0.95f : -0.95f;
      run(&e1, &g, x, y); int fin = 1; float pk = 0;
      for (int i = 0; i < N; i++) { if (!isfinite(y[i])) fin = 0; if (fabsf(y[i]) > pk) pk = fabsf(y[i]); }
      CHECK(fin && pk <= 1.2f, "IR + ROOM at their extremes, a loud square: finite, peak %.3f", pk); }
    g.rv_mix = 200; g.rv_dec = 101; g.rv_tone = 255; g.ir = 7; g.rv = 9; px_engine_globals(&e1, &g);
    CHECK(e1.glob.rv_mix == 100 && e1.glob.rv_dec == 100 && e1.glob.rv_tone == 100 && e1.glob.ir == 1 && e1.glob.rv == 1, "out of range: clamped");

    /* 0.18.x: a fallback from the chip's block to the engine's FFT must not replay the audio the software spectra held before */
    { static pa_ir_t ir; static float blk[PA_B]; extern int mock_ok;
      pa_ir_init(&ir); px_hw_cab_load = mock_load; px_hw_cab128 = mock_cab; mock_ok = 1000;
      memset(blk, 0, sizeof blk); blk[0] = 0.5f;
      mock_ok = 0; px_hw_cab128 = 0;                    /* software only: the impulse enters the spectra */
      pa_ir_run(&ir, blk, PA_B); memset(blk, 0, sizeof blk);
      for (int b = 0; b < 3; b++) pa_ir_run(&ir, blk, PA_B);
      px_hw_cab128 = mock_cab; px_hw_cab_load = mock_load; mock_ok = 16; ir.hw = 0;
      for (int b = 0; b < 16; b++) pa_ir_run(&ir, blk, PA_B);                 /* silence on the unit */
      CHECK(ir.hw == 1, "fallback test: the unit ran");
      float pk = 0; for (int b = 0; b < 4; b++) { pa_ir_run(&ir, blk, PA_B); for (int i = 0; i < PA_B; i++) if (fabsf(blk[i]) > pk) pk = fabsf(blk[i]); memset(blk, 0, sizeof blk); }
      CHECK(ir.hw == 2 && pk < 1e-6f, "fallback after the unit: no expired impulse (peak %.5f)", pk);
      px_hw_cab128 = 0; px_hw_cab_load = 0; }
    /* v0.18: at MIX 0 the room is emptied after 4 s of silence and not run; what reopens is a room that had decayed, and a short gap keeps its tail */
    { static px_engine ea, eb, fa, fb; static float in[64], oa[64], ob[64], pa_[64], pb_[64]; px_preset_t p; flat(&p);
      int same_long = 1, differs_short = 0;
      for (int gap = 0; gap < 2; gap++) {
          px_global_t gl; px_global_default(&gl); gl.rv = 1; gl.rv_mix = 0; gl.rv_dec = 100;
          px_engine_init(&ea, FS); px_engine_set(&ea, &p); px_engine_globals(&ea, &gl);
          px_engine_init(&eb, FS); px_engine_set(&eb, &p); px_engine_globals(&eb, &gl);
          { px_global_t g0; px_global_default(&g0); px_engine_init(&fa, FS); px_engine_set(&fa, &p); px_engine_globals(&fa, &g0); px_engine_init(&fb, FS); px_engine_set(&fb, &p); px_engine_globals(&fb, &g0); }   /* the chain without the room: subtracted, so only the room is compared */
          const int gap_blocks = (gap ? 1 : 7) * 44100 / 64, burst = 44100 / 64;
          unsigned r = 11u;
          for (int b = 0; b < burst + gap_blocks + 700; b++) {
              for (int k = 0; k < 64; k++) { r = r * 1664525u + 1013904223u; in[k] = b < burst ? 0.3f * ((float)(r >> 9) / 8388608.0f - 1.0f) : (b == burst + gap_blocks + 3 && k == 0 ? 0.3f : 0.0f); }
              if (b == burst + gap_blocks) { gl.rv_mix = 100; px_engine_globals(&ea, &gl); px_engine_globals(&eb, &gl); }
              px_engine_process(&ea, in, oa, 64); px_engine_process(&fa, in, pa_, 64);
              if (b < burst) memset(in, 0, sizeof in);            /* the reference never heard the burst */
              px_engine_process(&eb, in, ob, 64); px_engine_process(&fb, in, pb_, 64);
              for (int k = 0; k < 64; k++) { oa[k] -= pa_[k]; ob[k] -= pb_[k]; }
              if (b >= burst + gap_blocks) for (int k = 0; k < 64; k++) { if (oa[k] != ob[k]) { if (gap) differs_short = 1; else same_long = 0; } }
          }
      }
      CHECK(same_long, "ROOM MIX 0, 7 s of silence: reopening gives the room of one that was never fed");
      CHECK(differs_short, "ROOM MIX 0, 1 s of silence: the tail is kept"); }
    printf("%s pa_test (%d failures)\n", bad ? "FAIL" : "OK", bad);
    return bad != 0;
}
