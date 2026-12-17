/* FILTER TALK BOX (engine/px_talkbox.h), through the whole engine, both paths (PX_RUNS 1 and 0).
 *  - the defaults and the WORD names
 *  - the playing opens the mouth: a hard pick goes further through the word than a soft one, and it closes again as the note falls; SENS, SPEED
 *  - the vowels are heard: WOW on a hard pick has AH's first formant, on a soft one OO's; TALK says another vowel with each pick, and one only
 *  - BUZZ gives the vowels harmonics to shape; a hiss comes out far below its level; silence stays silent
 *  - no latency; LEVEL is +-12 dB; the same output in any block size; finite and bounded at every control's 0 / 50 / 100 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static px_engine e;
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define N 88200
#define ON 4410
static float in[N], out[N], ref[N];
static float top_pos, end_pos;
static void render(const uint8_t *q, int block)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_FILTER] = 1; p.type[PX_B_FILTER] = PX_FLT_TALKBOX; memcpy(p.p[PX_B_FILTER], q, 5);
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p); top_pos = 0;
    for (int at = 0; at < N; at += block) { px_engine_process(&e, in + at, out + at, N - at < block ? N - at : block); if (e.tb.pos > top_pos) top_pos = e.tb.pos; }
    end_pos = e.tb.pos;
}
static void chord(double peak)                                  /* A2 E3 A3, picked once, falling */
{
    for (int i = 0; i < N; i++) {
        const double t = (i - ON) / 44100.0; double s = 0;
        if (t >= 0) for (int v = 0; v < 3; v++) { static const double F[3] = {110, 164.8, 220}; for (int h = 1; h < 25; h++) s += sin(M_PI * h * 0.14) / h * exp(-t * (1.2 + 0.25 * h)) * sin(2 * M_PI * F[v] * h * t + h * h + v); }
        in[i] = (float)(peak * 0.7 * s * (1 - exp(-t / 0.001)) * (t >= 0));
    }
}
static double band(int from, int n, double a, double b)         /* the output's level between a and b Hz, dB */
{
    double s = 1e-20;
    for (double hz = a; hz < b; hz += 44100.0 / n) { double re = 0, im = 0; for (int i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n); re += w * out[from + i] * cos(2 * M_PI * hz * i / 44100.0); im += w * out[from + i] * sin(2 * M_PI * hz * i / 44100.0); } s += re * re + im * im; }
    return 10 * log10(s);
}
static double rms_db(int a, int b) { double s = 1e-20; for (int i = a; i < b; i++) s += (double)out[i] * out[i]; return 10 * log10(s / (b - a)); }
int main(void)
{
    uint8_t d[PX_NPAR] = {0}, q[5]; px_type_defaults(PX_B_FILTER, PX_FLT_TALKBOX, d);
    CHECK(d[0] == 10 && d[1] == 50 && d[2] == 50 && d[3] == 50 && d[4] == 50, "defaults (got %d %d %d %d %d)", d[0], d[1], d[2], d[3], d[4]);
    { static const char *const W[5] = {"WOW", "YEAH", "YOU", "WHY", "TALK"}; char t[16];
      for (int i = 0; i < 5; i++) { px_param_text(PX_B_FILTER, PX_FLT_TALKBOX, 0, 10 + 20 * i, t); CHECK(!strcmp(t, W[i]), "WORD %d reads %s", 10 + 20 * i, t); } }
    float pos[2], sens[2]; double open[2];
    for (int k = 0; k < 2; k++) { chord(k ? 0.2 : 0.025); render(d, 64); pos[k] = top_pos; open[k] = band(ON + 8000, 4096, 600, 900) - band(ON + 8000, 4096, 250, 420); CHECK(end_pos < 0.7f * top_pos, "the mouth closes as the note falls (%.2f, %.2f)", top_pos, end_pos); }
    printf("a soft pick opens it to %.2f, a hard one to %.2f; AH over OO %+.1f, %+.1f dB\n", pos[0], pos[1], open[0], open[1]);
    CHECK(pos[0] < 0.45f && pos[1] > 0.8f, "the pick opens the mouth"); CHECK(open[1] > open[0] + 10, "OO becomes AH");
    chord(0.05); for (int k = 0; k < 2; k++) { memcpy(q, d, 5); q[1] = (uint8_t)(k * 100); render(q, 64); sens[k] = top_pos; } CHECK(sens[1] > sens[0] + 0.3f, "SENS (%.2f, %.2f)", sens[0], sens[1]);
    { int at[2]; chord(0.1); for (int k = 0; k < 2; k++) { memcpy(q, d, 5); q[2] = (uint8_t)(k * 100); render(q, 64); const float half = 0.5f * top_pos; px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0; p.on[PX_B_FILTER] = 1; p.type[PX_B_FILTER] = PX_FLT_TALKBOX; memcpy(p.p[PX_B_FILTER], q, 5); px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
        at[k] = -1; for (int i = 0; i < N && at[k] < 0; i += 16) { px_engine_process(&e, in + i, out + i, 16); if (e.tb.pos > half) at[k] = i - ON; } }
      printf("half open after %.0f ms, %.0f with SPEED 100\n", at[0] / 44.1, at[1] / 44.1); CHECK(at[1] > 0 && at[0] > 2 * at[1], "SPEED"); }
    {   /* five picks: AH, EE, OH, EH and round again (the first pick says EE) */
        for (int i = 0; i < N; i++) { const double t = (i % 17640) / 44100.0; double s = 0; for (int h = 1; h < 25; h++) s += sin(M_PI * h * 0.14) / h * sin(2 * M_PI * 110 * h * t + h * h); in[i] = (float)(0.12 * s * exp(-t * 9) * (1 - exp(-t / 0.001))); }
        memcpy(q, d, 5); q[0] = 90; q[1] = 80; render(q, 64); CHECK(e.tb.say == 1, "TALK: five picks are five words (%d)", e.tb.say);
        double v[5], lo = 1e9, hi = -1e9; for (int k = 0; k < 5; k++) { v[k] = band(17640 * k + 5000, 4096, 1900, 2600) - band(17640 * k + 5000, 4096, 600, 1200); if (v[k] < lo) lo = v[k]; if (v[k] > hi) hi = v[k]; }
        printf("TALK: the second formant up high against low, pick by pick: %.0f %.0f %.0f %.0f %.0f dB\n", v[0], v[1], v[2], v[3], v[4]); CHECK(hi - lo > 20 && v[0] > v[1] + 10 && v[2] > v[1] + 10 && v[2] > v[3] + 10 && fabs(v[4] - v[0]) < 6, "EE, OH, EH, AH, EE");
    }
    double bz[2]; chord(0.1); for (int k = 0; k < 2; k++) { memcpy(q, d, 5); q[3] = (uint8_t)(k * 100); render(q, 64); bz[k] = band(ON + 20000, 4096, 2000, 3500) - band(ON + 20000, 4096, 100, 900); }
    printf("BUZZ 0 -> 100: the top %+.1f dB\n", bz[1] - bz[0]); CHECK(bz[1] > bz[0] + 6, "BUZZ adds harmonics");
    int io = -1, oo = -1; render(d, 64); for (int i = 0; i < N; i++) { if (io < 0 && fabsf(in[i]) > 0.01f) io = i; if (oo < 0 && fabsf(out[i]) > 0.01f) oo = i; } CHECK(oo > 0 && oo - io < 220, "no latency (%d samples)", oo - io);
    memcpy(ref, out, sizeof ref); { static const int BS[3] = {48, 17, 1}; for (int b = 0; b < 3; b++) { render(d, BS[b]); int at = -1; for (int i = N - 1; i >= 0; i--) if (fabsf(ref[i] - out[i]) > 1e-7f) at = i;   /* (the engine's own 1e-16 against denormals turns over with each block) */ CHECK(at < 0, "block size %d gives the same sound (%d: %g, %g)", BS[b], at, ref[at < 0 ? 0 : at], out[at < 0 ? 0 : at]); } }
    double lv[2]; for (int k = 0; k < 2; k++) { memcpy(q, d, 5); q[4] = (uint8_t)(k * 100); render(q, 64); lv[k] = rms_db(ON, N); } CHECK(fabs(lv[1] - lv[0] - 24) < 0.5, "LEVEL spans 24 dB (%.2f)", lv[1] - lv[0]);
    { unsigned s = 1; double a = 0; for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; in[i] = 3e-5f * ((float)(s >> 9) / 4194304.0f - 1.0f); if (i >= 44100) a += in[i] * in[i]; } render(d, 64); a = rms_db(44100, N) - 10 * log10(a / (N - 44100)); printf("a hiss comes out at %+.0f dB\n", a); CHECK(a < -15, "a hiss is let go"); }
    memset(in, 0, sizeof in); render(d, 64); CHECK(rms_db(0, N) < -120, "silence stays silent");
    for (int k = 0; k < 5; k++) for (int x = 0; x < 3; x++) {
        memcpy(q, d, 5); q[k] = (uint8_t)(x * 50);
        for (int i = 0; i < N; i++) in[i] = (i / 5000) % 2 ? 0.0f : 0.6f * sinf(i * 0.05f + 3.0f * sinf(i * 0.0007f)) * sinf(i * 0.0011f);
        render(q, 64); float mx = 0; int nan = 0; for (int i = 0; i < N; i++) { nan += !isfinite(out[i]); if (fabsf(out[i]) > mx) mx = fabsf(out[i]); }
        CHECK(!nan && mx < 4.0f, "control %d = %d: bounded (%.2f)", k, x * 50, mx);
    }
    printf(bad ? "talkbox_test: %d FAILED\n" : "talkbox_test: ok\n", bad);
    return bad != 0;
}
