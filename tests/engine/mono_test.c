/* SYNTH MONO SYNTH (engine/px_mono.h), through the whole engine, both paths (PX_RUNS 1 and 0).
 *  - the defaults, the VOICE names, the four retired types that load as it
 *  - the tracker: a plucked note from B1 to E6 is found within 45 ms, within 8 cents, and never leaves for another (a weak fundamental and stretched partials too)
 *  - the next note, a semitone away and an octave away, is there within 60 ms; GLIDE 100 takes longer; a high note over a low rumble keeps its pitch
 *  - the sound: every voice at the note (BASS an octave down), within 5 dB of each other; TONE opens it, SUB adds the octave below; hiss and silence stay silent
 *  - the same output in any block size; finite and bounded at every control's 0 / 50 / 100 */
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
static void start(const uint8_t *q)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = PX_SYN_MONO; memcpy(p.p[PX_B_SYN], q, 5);
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
}
static void render(const uint8_t *q, int block)
{
    start(q);
    for (int at = 0; at < N; at += block) px_engine_process(&e, in + at, out + at, N - at < block ? N - at : block);
}
static double string_at(double f0, double t, double fund)      /* a plucked string, t seconds after the pick */
{
    double s = 0;
    for (int h = 1; h <= 30 && h * f0 < 9000; h++)
        s += (h == 1 ? fund : 1.0) * sin(M_PI * h * 0.14) / h * pow(10, -(6 + f0 / 100 + h * 1.5) * t / 20) * sin(2 * M_PI * f0 * h * sqrt(1 + 6e-5 * h * h) * t + 0.7 * h * h);
    return 0.12 * s * (1 - exp(-t / 0.0015));
}
static double cents(double want) { return 1200 * log2(e.mono.inct * 44100.0 / want); }
static double band(double hz)                                   /* the output's level at hz, dB */
{
    double re = 0, im = 0; const int n = 16384, at = 30000;
    for (int i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n); re += w * out[at + i] * cos(2 * M_PI * hz * i / 44100.0); im += w * out[at + i] * sin(2 * M_PI * hz * i / 44100.0); }
    return 10 * log10(re * re + im * im + 1e-20);
}
static double rms_db(int a, int b) { double s = 1e-20; for (int i = a; i < b; i++) s += (double)out[i] * out[i]; return 10 * log10(s / (b - a)); }
int main(void)
{
    uint8_t d[PX_NPAR] = {0}; px_type_defaults(PX_B_SYN, PX_SYN_MONO, d);
    CHECK(d[0] == 10 && d[1] == 55 && d[2] == 20 && d[3] == 15 && d[4] == 50, "defaults (got %d %d %d %d %d)", d[0], d[1], d[2], d[3], d[4]);
    { static const char *const V[5] = {"LEAD", "SQUARE", "PULSE", "BASS", "FLUTE"}; char t[16];
      for (int i = 0; i < 5; i++) { px_param_text(PX_B_SYN, PX_SYN_MONO, 0, 10 + 20 * i, t); CHECK(!strcmp(t, V[i]), "VOICE %d reads %s", 10 + 20 * i, t); } }
    { static const uint8_t OLD[4][2] = {{PX_SYN_SQ_BRASS, 1}, {PX_SYN_SQ_BASS, 0}, {PX_SYN_SQ_FLUTE, 4}, {PX_SYN_SQUARE, 1}};
      for (int i = 0; i < 4; i++) { uint8_t t = OLD[i][0], p[PX_NPAR] = {50, 40, 50, 30, 60}; px_block_canonical(PX_B_SYN, &t, p);
        CHECK(px_type_retired(PX_B_SYN, OLD[i][0]) && t == PX_SYN_MONO && p[0] * 5 / 101 == OLD[i][1] && p[2] > 0, "type %d loads as MONO SYNTH, its voice and its sub (%d, voice %d, sub %d)", OLD[i][0], t, p[0], p[2]); } }
    uint8_t q[5]; memcpy(q, d, 5); q[3] = 0;
    double late = 0, off = 0;
    for (int fund = 0; fund < 2; fund++) for (int m = 35; m <= 88; m++) {
        const double f0 = 440 * pow(2, (m - 69) / 12.0); int found = -1, left = 0, picks = 0;
        for (int i = 0; i < N; i++) in[i] = i < ON ? 0.0f : (float)string_at(f0, (i - ON) / 44100.0, fund ? 0.3 : 1.0);
        start(q);
        for (int at = 0; at + 32 <= N; at += 32) {
            const int was = e.mono.since; px_engine_process(&e, in + at, out + at, 32); picks += at > 0 && e.mono.since < was;
            if (!e.mono.ok) continue;
            const double c = fabs(cents(f0));
            if (c < 35) { if (found < 0) found = at + 32 - ON; } else if (found >= 0) left++;
            if (at > ON + 6615 && c > off) off = c;
        }
        if (found > late) late = found;
        CHECK(found >= 0 && found < 1985, "MIDI %d is found (%.0f ms)", m, found / 44.1);
        CHECK(!left, "MIDI %d holds its pitch (%d blocks elsewhere)", m, left);
        CHECK(picks == 1, "MIDI %d: one pick (%d)", m, picks);
    }
    printf("plucks B1 .. E6: found within %.0f ms, at most %.1f cents off\n", late / 44.1, off); CHECK(off < 8, "in tune");
    /* A sustained A2 loses most of its fundamental and recovers without a pick. */
    for (int i = 0; i < N; i++) {
        const double phase = 2 * M_PI * 110 * i / 44100;
        const double fund = 0.55 + 0.45 * cos(2 * M_PI * i / 44100);
        in[i] = 0.2 * (fund * sin(phase) + sin(2 * phase));
    }
    start(q);
    int jumps = 0;
    for (int at = 0; at + 32 <= N; at += 32) {
        px_engine_process(&e, in + at, out + at, 32);
        if (at > 4410 && (!e.mono.ok || fabs(cents(110)) > 35)) jumps++;
    }
    CHECK(!jumps, "A2 with changing second harmonic: %d bad blocks", jumps);
    /* A quiet A2 still has a lock when a louder C4 is picked. The old
     * oscillator must not swell with the new pick before C4 is identified. */
    start(d);
    float before = 0, burst = 0;
    int acquired = -1;
    for (int at = 0; at < 16384; at += 32) {
        for (int i = at; i < at + 32; i++)
            in[i] = i < 8192 ? 0.012 * sin(2 * M_PI * 110 * i / 44100)
                              : 0.14 * sin(2 * M_PI * 264 * (i - 8192) / 44100);
        px_engine_process(&e, in + at, out + at, 32);
        if (at == 8160) before = e.mono.env;
        if (at < 8192) continue;
        if (fabs(e.mono.inc * 44100 - 264) < 8 && e.mono.env > 0.02f && acquired < 0) acquired = at + 32 - 8192;
        if (acquired < 0 && e.mono.env > burst) burst = e.mono.env;
    }
    CHECK(before > 0 && burst < 1.5f * before, "old note attack %.3f from %.3f", burst, before);
    CHECK(acquired > 0 && acquired < 1323, "picked C4 in %.1f ms", acquired / 44.1);
    /* Correlation peaks from overlapping strings. The 330 and 394 Hz
     * notes share a strong 66 Hz period. A change from 264 to 297 Hz
     * also has a stronger peak at twice the new period. */
    {
        float peaks[MO_LMAX + 1] = {0};
        peaks[28] = 0.74f; peaks[167] = 0.97f;
        CHECK(fabsf(px_period(peaks, 8, MO_LMAX, 33.4f) - 28) < 1, "overlap fell to 66 Hz");
        memset(peaks, 0, sizeof peaks);
        peaks[37] = 0.89f; peaks[74] = 0.99f;
        CHECK(fabsf(px_period(peaks, 8, MO_LMAX, 41.8f) - 37) < 1, "297 Hz fell an octave");
    }
    {   /* Upper-string bend over a ringing lower note, then a true octave drop. */
        px_mono m = {0};
        m.ok = 1; m.since = 5000; m.T = 13;
        for (int i = 0; i < MO_WIN; i++) {
            const double w = 2 * M_PI * i / 26;
            m.s[i] = sin(w) + sin(2*w) + 0.4*sin(6*w);
        }
        CHECK(mo_hybrid(&m, 26) == 13, "high bend stays in its octave");
        for (int i = 0; i < MO_WIN; i++) m.s[i] = sin(2 * M_PI * i / 26);
        CHECK(mo_hybrid(&m, 26) == 26, "true octave drop preserved");
    }
    for (int upper = 0; upper <= 1; upper++) {
        for (int i = 0; i < N; i++) {
            const double w = 2 * M_PI * 98 * i / 44100;
            in[i] = (upper ? 0.06 : 0.1) * sin(4*w) + (upper ? 0.1 : 0.06) * sin(5*w);
        }
        render(d, 32);
        CHECK(e.mono.ok && fabs(cents(upper ? 490 : 392)) < 30, "major third follows stronger string %d", upper);
    }
    double slow[2];
    for (int g = 0; g < 2; g++) for (int k = 0; k < 4; k++) {                      /* A2 then another note, picked */
        static const int ST[4] = {1, -2, 12, -12}; const double f1 = 220, f2 = 220 * pow(2, ST[k] / 12.0); int at2 = -1; uint8_t p[5]; memcpy(p, q, 5); p[3] = (uint8_t)(g * 100);
        for (int i = 0; i < N; i++) in[i] = i < ON ? 0.0f : i < 44100 ? (float)string_at(f1, (i - ON) / 44100.0, 1) : (float)(string_at(f2, (i - 44100) / 44100.0, 1) + string_at(f1, (i - ON) / 44100.0, 1) * exp(-(i - 44100) / 400.0));
        start(p);
        for (int at = 0; at + 32 <= N; at += 32) { px_engine_process(&e, in + at, out + at, 32); if (at > 44100 && at2 < 0 && fabs(1200 * log2(e.mono.inc * 44100.0 / f2)) < 25) at2 = at + 32 - 44100; }
        if (k == 2) slow[g] = at2 / 44.1;
        if (!g) CHECK(at2 > 0 && at2 < 2646, "%+d semitones: there in %.0f ms", ST[k], at2 / 44.1);
    }
    printf("an octave up: %.0f ms, %.0f with GLIDE 100\n", slow[0], slow[1]); CHECK(slow[1] > slow[0] + 150, "GLIDE slides");
    for (int i = 0; i < N; i++) in[i] = 0.1f * sinf(6.2831853f * 523.25f * i / 44100.0f) + 0.01f * sinf(6.2831853f * 81.0f * i / 44100.0f);
    render(q, 64); CHECK(fabs(cents(523.25)) < 8, "a high note over rumble (%+.0f cents)", cents(523.25));
    double lv[5], lo = 1e9, hi = -1e9;
    for (int i = 0; i < N; i++) in[i] = i < ON ? 0.0f : (float)string_at(220, (i - ON) / 44100.0, 1);
    for (int v = 0; v < 5; v++) {
        uint8_t p[5]; memcpy(p, q, 5); p[0] = (uint8_t)(10 + 20 * v); p[2] = 0; render(p, 64);
        const double f = v == 3 ? 110 : 220; lv[v] = rms_db(ON, N); if (lv[v] < lo) lo = lv[v]; if (lv[v] > hi) hi = lv[v];
        CHECK(band(f) > band(f * 1.5) + 40 && band(f) > band(f * 0.5) + 40, "voice %d sounds at %.0f Hz (%.0f, %.0f, %.0f dB)", v, f, band(f), band(f * 1.5), band(f * 0.5));
        memcpy(ref, out, sizeof ref);
        static const int BS[3] = {48, 17, 1};
        for (int b = 0; b < 3; b++) { render(p, BS[b]); CHECK(!memcmp(ref, out, sizeof ref), "voice %d: block size %d gives the same sound", v, BS[b]); }
    }
    {   /* Classic Pulse must not replay delay samples after switching voices. */
        uint8_t p[5] = {50, 55, 20, 15, 50};
        render(p, 64);
        CHECK(e.classic.valid == PX_MO_CHORUS, "Pulse fills the chorus");
        const float inc = e.mono.inc;
        p[0] = 30; mo_set(&e.mono, &e.classic, 44100, p);
        CHECK(!e.classic.valid && e.mono.inc == inc, "Square resets chorus and keeps pitch");
        CHECK(fabsf(e.mono.sub - 0.15f) < 1e-6f, "Classic Square divider");
        p[0] = 50; mo_set(&e.mono, &e.classic, 44100, p);
        CHECK(!e.classic.valid && fabsf(e.mono.sub - 0.085f) < 1e-6f, "Classic Pulse starts fresh");
    }
    printf("the voices: %.1f %.1f %.1f %.1f %.1f dB\n", lv[0], lv[1], lv[2], lv[3], lv[4]); CHECK(hi - lo < 5, "the voices are about as loud");
    { uint8_t p[5]; memcpy(p, q, 5); p[2] = 0; p[1] = 0; render(p, 64); const double a = band(2640) - band(220); p[1] = 100; render(p, 64); const double b = band(2640) - band(220);
      printf("TONE 0 -> 100: the twelfth harmonic %+.1f dB\n", b - a); CHECK(b > a + 20, "TONE opens the filter");
      p[2] = 100; render(p, 64); CHECK(band(110) > band(220) - 12, "SUB adds the octave below (%.1f dB)", band(110) - band(220)); }
    { uint8_t p[5]; memcpy(p, q, 5); p[4] = 0; render(p, 64); CHECK(rms_db(0, N) < -90, "LEVEL 0 is silent"); }
    { unsigned s = 1; for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; in[i] = 0.0002f * ((float)(s >> 9) / 4194304.0f - 1.0f); } render(q, 64); CHECK(rms_db(0, N) < -90, "a hiss makes no sound (%.0f dB)", rms_db(0, N)); }
    memset(in, 0, sizeof in); render(q, 64); CHECK(rms_db(0, N) < -120, "silence stays silent");
    for (int k = 0; k < 5; k++) for (int x = 0; x < 3; x++) for (int v = 0; v < 5; v++) {
        uint8_t p[5]; memcpy(p, d, 5); p[0] = (uint8_t)(10 + 20 * v); if (k) p[k] = (uint8_t)(x * 50); else if (x) continue;
        for (int i = 0; i < N; i++) in[i] = (i / 5000) % 2 ? 0.0f : 0.6f * sinf(i * 0.05f + 3.0f * sinf(i * 0.0007f)) * sinf(i * 0.0011f);
        render(p, 64); float mx = 0; int nan = 0; for (int i = 0; i < N; i++) { nan += !isfinite(out[i]); if (fabsf(out[i]) > mx) mx = fabsf(out[i]); }
        CHECK(!nan && mx < 3.0f, "voice %d, control %d = %d: bounded (%.2f)", v, k, x * 50, mx);
    }
    printf(bad ? "mono_test: %d FAILED\n" : "mono_test: ok\n", bad);
    return bad != 0;
}
