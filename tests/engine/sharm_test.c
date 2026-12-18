/* PITCH SMART HARMONY (engine/px_sharm.h), through the whole engine, both pitch paths (PX_RUNS 1 and 0).
 *  - sh_shift: the in-key intervals of C major, A minor and a note outside the scale
 *  - a line of plucked notes in C major comes out with the diatonic 3rd (major or minor per note) and the diatonic 7th over each
 *  - the added note waits for a new pitch at a pick; finite and bounded at every control's 0 / 50 / 100; silence stays silent */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static px_engine e;
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define NOTE 26460                                     /* 0.6 s a note */
#define NN 6
#define N (4000 + NN * NOTE)
static float in[N], out[N];
static const int LINE[NN] = {60, 64, 67, 71, 69, 65};   /* C4 E4 G4 B4 A4 F4 */
static void render(const uint8_t *q)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_PITCH] = 1; p.type[PX_B_PITCH] = PX_PIT_SMARTHARM; memcpy(p.p[PX_B_PITCH], q, 5);
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
    for (int at = 0; at < N; at += 64) px_engine_process(&e, in + at, out + at, N - at < 64 ? N - at : 64);
}
static double dft_power(const float *x, int n, double hz)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n); re += w * x[i] * cos(2 * M_PI * hz * i / 44100.0); im += w * x[i] * sin(2 * M_PI * hz * i / 44100.0); }
    return re * re + im * im;
}
static double hz(int midi) { return 440.0 * pow(2.0, (midi - 69) / 12.0); }
static void line(void)
{
    memset(in, 0, sizeof in);
    for (int nn = 0; nn < NN; nn++) {
        const double f0 = hz(LINE[nn]);
        for (int i = 0; i < NOTE; i++) {
            const double t = i / 44100.0; double s = 0;
            for (int h = 1; h <= 30; h++) s += 0.08 / h * pow(10, -(3 + h) * t / 20) * sin(2 * M_PI * f0 * h * t + h * h);
            in[4000 + nn * NOTE + i] = (float)(s * (1 - exp(-t * 2000)));
        }
    }
}
static void check_line(const char *name, const int *want)    /* want: the added note's shift over each note, in semitones */
{
    for (int nn = 0; nn < NN; nn++) {
        const int from = 4000 + nn * NOTE + 6000, n = 16000;      /* (from 136 ms into the note) */
        const double ok = dft_power(out + from, n, hz(LINE[nn] + want[nn]));
        /* the wrong neighbours a semitone either side (not one that is the guitar's own octave: it is in the dry) */
        const double w1 = dft_power(out + from, n, hz(LINE[nn] + want[nn] - 1)), w2 = want[nn] + 1 == 12 ? 0 : dft_power(out + from, n, hz(LINE[nn] + want[nn] + 1));
        const double db = 10 * log10(ok / (w1 > w2 ? w1 : w2));
        printf("%s over %d: %+d st, %.1f dB over its neighbours\n", name, LINE[nn], want[nn], db);
        CHECK(db > 12, "%s over %d: the added note at %+d semitones", name, LINE[nn], want[nn]);
    }
}
int main(void)
{
    /* the intervals themselves */
    CHECK(sh_shift(60, 0, 0, 2) == 4 && sh_shift(62, 0, 0, 2) == 3 && sh_shift(71, 0, 0, 2) == 3, "C major thirds: C +4, D +3, B +3");
    CHECK(sh_shift(60, 0, 0, 6) == 11 && sh_shift(67, 0, 0, 6) == 10 && sh_shift(71, 0, 0, 6) == 10 && sh_shift(64, 0, 0, 6) == 10, "C major sevenths: C +11, G +10, B +10, E +10");
    CHECK(sh_shift(57, 9, 1, 2) == 3 && sh_shift(64, 9, 1, 2) == 3 && sh_shift(60, 9, 1, 2) == 4, "A minor thirds: A +3, E +3, C +4");
    CHECK(sh_shift(60, 0, 0, -2) == -3 && sh_shift(64, 0, 0, -2) == -4 && sh_shift(60, 0, 0, 7) == 12 && sh_shift(60, 0, 0, -7) == -12, "down a 3rd, octaves");
    CHECK(sh_shift(61, 0, 0, 2) == sh_shift(60, 0, 0, 2), "C# (outside C major) moves as C");
    uint8_t d[PX_NPAR] = {0}; px_type_defaults(PX_B_PITCH, PX_PIT_SMARTHARM, d);
    char t[16];
    CHECK(!px_type_retired(PX_B_PITCH, PX_PIT_SMARTHARM), "the type is live");
    px_param_text(PX_B_PITCH, PX_PIT_SMARTHARM, 2, d[2], t); CHECK(!strcmp(t, "+3RD"), "INTERVAL default reads +3RD (%s)", t);
    px_param_text(PX_B_PITCH, PX_PIT_SMARTHARM, 2, 100, t); CHECK(!strcmp(t, "+OCT"), "INTERVAL 100 reads +OCT");
    px_param_text(PX_B_PITCH, PX_PIT_SMARTHARM, 2, 88, t); CHECK(!strcmp(t, "+7TH"), "INTERVAL 88 reads +7TH (%s)", t);
    px_param_text(PX_B_PITCH, PX_PIT_SMARTHARM, 0, 60, t); CHECK(!strcmp(t, "G"), "KEY 60 reads G (%s)", t);
    px_param_text(PX_B_PITCH, PX_PIT_SMARTHARM, 1, 30, t); CHECK(!strcmp(t, "MINOR"), "SCALE 30 reads MINOR (%s)", t);
    /* Overlapping 392 and 490 Hz strings share a 98 Hz period. Follow the
     * stronger B4 (+3 semitones in C major), not the phantom G2 (+4). */
    for (int i = 0; i < N; i++) {
        const double phase = 2 * M_PI * 98 * i / 44100;
        in[i] = 0.06 * sin(4 * phase) + 0.10 * sin(5 * phase);
    }
    render(d);
    CHECK(e.sh.note == 71 && fabs(12 * log2(e.sh.rt) - 3) < 0.01,
          "hybrid third over B4: detected MIDI %d, ratio %.4f", e.sh.note, e.sh.rt);
    /* HARMONIZER (0.17.1): 7ths, and a saved 10-interval one keeps its interval */
    {
        static const int OLD[10] = {-12, -7, -5, -4, -3, 3, 4, 5, 7, 12};
        for (int v = 0; v <= 100; v++) {
            uint8_t ty = PX_PIT_HARMONY, q[PX_NPAR] = {(uint8_t)v, 40, 0, 0, 0};
            px_block_canonical(PX_B_PITCH, &ty, q);
            CHECK(ty == PX_PIT_HARMONY2 && HARM_ST[harm_idx(q[0])] == OLD[v * 10 / 101] && q[1] == 40, "old INTERVAL %d keeps %+d semitones", v, OLD[v * 10 / 101]);
            uint8_t ty2 = ty, q2[PX_NPAR]; memcpy(q2, q, PX_NPAR); px_block_canonical(PX_B_PITCH, &ty2, q2);
            CHECK(ty2 == ty && q2[0] == q[0], "the move is made once");
        }
        CHECK(px_type_retired(PX_B_PITCH, PX_PIT_HARMONY) && !strcmp(px_type_name(PX_B_PITCH, PX_PIT_HARMONY2), "HARMONIZER"), "HARMONIZER is the new id");
        int m7 = 0, M7 = 0, dm7 = 0;
        for (int v = 0; v <= 100; v++) { px_param_text(PX_B_PITCH, PX_PIT_HARMONY2, 0, v, t); m7 |= !strcmp(t, "+m7"); M7 |= !strcmp(t, "+M7"); dm7 |= !strcmp(t, "-m7"); }
        CHECK(m7 && M7 && dm7, "INTERVAL reaches +m7, +M7 and -m7");
    }
    /* the line in C major */
    line();
    { static const int W[NN] = {4, 3, 4, 3, 3, 4}; uint8_t q[5]; memcpy(q, d, 5); q[3] = 100; render(q); check_line("+3RD", W); }
    { static const int W[NN] = {11, 10, 10, 10, 10, 11}; uint8_t q[5]; memcpy(q, d, 5); q[2] = 88; q[3] = 100; render(q); check_line("+7TH", W); }
    { static const int W[NN] = {-3, -4, -3, -4, -4, -3}; uint8_t q[5]; memcpy(q, d, 5); q[2] = 45; q[3] = 100; render(q); check_line("-3RD", W); }
    /* bounds and silence */
    for (int a = 0; a <= 100; a += 50) {
        uint8_t q[5] = {(uint8_t)a, (uint8_t)a, (uint8_t)a, (uint8_t)a, (uint8_t)a}; render(q);
        float pk = 0; int fin = 1; for (int i = 0; i < N; i++) { if (!isfinite(out[i])) fin = 0; if (fabsf(out[i]) > pk) pk = fabsf(out[i]); }
        CHECK(fin && pk < 2.0f, "controls at %d: finite and bounded (peak %.2f)", a, pk);
    }
    memset(in, 0, sizeof in); render(d);
    { float pk = 0; for (int i = 0; i < N; i++) if (fabsf(out[i]) > pk) pk = fabsf(out[i]); CHECK(pk < 1e-4f, "silence stays silent (%g)", pk); }
    printf(bad ? "sharm_test: %d FAILED\n" : "sharm_test: ok\n", bad);
    return bad != 0;
}
