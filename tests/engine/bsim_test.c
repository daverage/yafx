/* PITCH BASS SIM (engine/px_bsim.h), through the whole engine, both pitch paths (PX_RUNS 1 and 0).
 *  - the defaults: JAZZ, TONE open, the rest at the middle
 *  - a 220 Hz sine comes out an octave down within 10 cents, at the first block after the type is picked too
 *  - the attack is not delayed (3 ms); JAZZ is brighter than VINTAGE, VINTAGE than FLATS; TONE 0 takes the top off
 *  - ATTACK moves the pick's top and leaves the held note alone; SUSTAIN lifts a note's tail, but not a hiss nor a stopped string's
 *  - LEVEL is +-12 dB; finite and bounded at every control's 0 / 50 / 100; silence stays silent; turning MODEL on a held note does not click (a jump over the whole range at once) */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static px_engine e;
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define N 132300
static float in[N], out[N];
static void set(px_preset_t *p, const uint8_t *q)
{
    px_preset_base(p); memset(p->on, 0, sizeof p->on); p->valve_on = 0;
    p->on[PX_B_PITCH] = 1; p->type[PX_B_PITCH] = PX_PIT_BASS; memcpy(p->p[PX_B_PITCH], q, 5);
}
static void render2(const uint8_t *q, const uint8_t *q2, int at2)      /* q, then q2 from at2 on */
{
    px_preset_t p; set(&p, q);
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
    for (int at = 0; at < N; at += 64) {
        if (q2 && at == at2) { set(&p, q2); CHECK(px_engine_change(&e, &p) == PX_CH_KNOBS, "a turned control, not a new sound"); px_engine_knobs(&e, &p); }
        px_engine_process(&e, in + at, out + at, N - at < 64 ? N - at : 64);
    }
}
static void render(const uint8_t *q) { render2(q, 0, 0); }
static double dft_power(const float *x, int n, double hz)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * i / n); re += w * x[i] * cos(2 * M_PI * hz * i / 44100.0); im += w * x[i] * sin(2 * M_PI * hz * i / 44100.0); }
    return re * re + im * im;
}
static double band_db(int from, int n, double f0, double hz1, double hz2)   /* the harmonics of f0 between hz1 and hz2 */
{
    double s = 1e-20; for (double f = f0; f < hz2; f += f0) if (f > hz1) s += dft_power(out + from, n, f);
    return 10 * log10(s);
}
static double rms_db(int from, int n) { double s = 1e-20; for (int i = 0; i < n; i++) s += (double)out[from + i] * out[from + i]; return 10 * log10(s / n); }
static void pluck(double f0, double dbps, int stop)                     /* a string: harmonics falling by dbps (the upper ones faster); stopped at sample stop */
{
    memset(in, 0, sizeof in);
    for (int i = 4000; i < N; i++) {
        const double t = (i - 4000) / 44100.0; double s = 0;
        for (int h = 1; h <= 60; h++) s += 0.06 / h * pow(10, -(dbps + h) * t / 20) * sin(2 * M_PI * f0 * h * t + h * h);
        if (stop && i > stop) s *= exp(-(i - stop) / 900.0);
        in[i] = (float)s;
    }
}
int main(void)
{
    uint8_t d[PX_NPAR] = {0}; px_type_defaults(PX_B_PITCH, PX_PIT_BASS, d);
    CHECK(d[0] == 0 && d[1] == 100 && d[2] == 50 && d[3] == 50 && d[4] == 50, "defaults (got %d %d %d %d %d)", d[0], d[1], d[2], d[3], d[4]);
    CHECK(!px_type_retired(PX_B_PITCH, PX_PIT_BASS), "the type is live");
    { char t[16]; static const char *const M[3] = {"JAZZ", "VINTAGE", "FLATS"};
      for (int i = 0; i < 3; i++) { px_param_text(PX_B_PITCH, PX_PIT_BASS, 0, i * 50, t); CHECK(!strcmp(t, M[i]), "MODEL %d reads %s", i * 50, t); } }
    for (int i = 0; i < N; i++) in[i] = 0.05f * sinf(6.2831853f * 220.0f * i / 44100.0f);
    render(d);
    { double best = 0, bh = 0; for (double hz = 106; hz < 114; hz += 0.05) { const double pw = dft_power(out + 66150, 16384, hz); if (pw > best) { best = pw; bh = hz; } }
      printf("sine: %+.1f cents, the old pitch %.0f dB down\n", 1200 * log2(bh / 110), 10 * log10(best / dft_power(out + 66150, 16384, 220)));
      CHECK(fabs(1200 * log2(bh / 110)) < 10, "220 Hz lands on %.2f Hz", bh); CHECK(best > 1000 * dft_power(out + 66150, 16384, 220), "the guitar's own pitch is gone"); }
    {   /* Isolate the shelf after the shifter. Same detuned fundamental, different harmonic content. */
        float pole[2];
        for (int bright = 0; bright < 2; bright++) {
            px_bg b = {0}; bg_set(&b, 44100, d);
            px_bg ref = b; ref.cut_max = 0;
            unsigned seed = 1;
            for (int i = 0; i < 44100; i++) {
                seed = seed * 1664525u + 1013904223u;
                const float phase = 6.2831853f * 34.7f * i / 44100;
                in[i] = 0.06f * sinf(phase) + (bright ? 0.022f : 0.0f) * sinf(73 * phase)
                      + 0.0005f * ((float)(seed >> 9) / 4194304.0f - 1.0f);
            }
            memcpy(out, in, 44100 * sizeof(float));
            bg_run(&b, out, 128, 1);
            CHECK(b.cut < 0.05f, "pick stays open");
            bg_run(&b, out + 128, 44100 - 128, 1);
            bg_run(&ref, in, 44100, 1);
            pole[bright] = b.shelf_k;
            if (!bright) {
                double power[2] = {0};
                for (int j = 0; j < 2; j++) {
                    px_bq hp = {0}; bq_highpass(&hp, 44100, 2500, 0.7071f);
                    for (int i = 0; i < 44100; i++) {
                        const double y = bq_run(&hp, j ? out[i] : in[i]);
                        if (i >= 22050) power[j] += y * y;
                    }
                }
                const double change = 10 * log10(power[1] / power[0]);
                printf("held note, hiss above 2.5 kHz: %+.2f dB\n", change);
                CHECK(change < -6 && b.ho < 0.1f, "shelf reduces hiss with gate open");
                CHECK(fabs(10 * log10(dft_power(out+22050, 22050, 34.7) / dft_power(in+22050, 22050, 34.7))) < 0.1, "fundamental preserved");
            }
        }
        CHECK(pole[1] > 1.6f * pole[0], "shelf follows brightness at fixed pitch");
    }
    {   /* the attack */
        pluck(110, 6, 0); render(d);
        int io = -1, oo = -1; for (int i = 3900; i < N; i++) { if (io < 0 && fabsf(in[i]) > 0.02f) io = i; if (oo < 0 && fabsf(out[i]) > 0.02f) oo = i; }
        printf("pluck: %.2f ms after the guitar\n", (oo - io) / 44.1); CHECK(io > 0 && oo - io < 133, "the attack is not delayed");
    }
    double top[3], tone0, held[2], pick[2], tail[2], lev[2];
    for (int m = 0; m < 3; m++) { uint8_t q[5]; memcpy(q, d, 5); q[0] = m * 50; render(q); top[m] = band_db(20000, 16384, 55, 2500, 6000) - band_db(20000, 16384, 55, 40, 350); }
    { uint8_t q[5]; memcpy(q, d, 5); q[1] = 0; render(q); tone0 = band_db(20000, 16384, 55, 2500, 6000) - band_db(20000, 16384, 55, 40, 350); }
    printf("top against the lows: JAZZ %.1f, VINTAGE %.1f, FLATS %.1f, JAZZ with TONE 0 %.1f dB\n", top[0], top[1], top[2], tone0);
    CHECK(top[0] > top[1] + 4 && top[1] > top[2] + 10, "JAZZ > VINTAGE > FLATS"); CHECK(tone0 < top[0] - 20, "TONE 0 takes the top off");
    for (int k = 0; k < 2; k++) { uint8_t q[5]; memcpy(q, d, 5); q[2] = k * 100; render(q); pick[k] = band_db(4000, 2048, 55, 2500, 6000); held[k] = band_db(40000, 16384, 55, 2500, 6000); }
    printf("ATTACK 0 -> 100: the pick %+.1f dB, the held note %+.1f dB\n", pick[1] - pick[0], held[1] - held[0]);
    CHECK(pick[1] > pick[0] + 6 && fabs(held[1] - held[0]) < 0.5, "ATTACK moves the pick only");
    for (int k = 0; k < 2; k++) { uint8_t q[5]; memcpy(q, d, 5); q[3] = k * 100; render(q); tail[k] = rms_db(100000, 20000); }
    printf("SUSTAIN 0 -> 100: the tail %+.1f dB\n", tail[1] - tail[0]); CHECK(tail[1] > tail[0] + 5 && tail[1] < tail[0] + 13, "SUSTAIN lifts the tail by up to 12 dB");
    pluck(110, 6, 50000);
    for (int k = 0; k < 2; k++) { uint8_t q[5]; memcpy(q, d, 5); q[3] = k * 100; render(q); tail[k] = rms_db(70000, 20000); }
    CHECK(tail[1] < tail[0] + 1 || tail[1] < -90, "a stopped string is let go (%.1f, %.1f dB)", tail[0], tail[1]);
    {   /* a note over a guitar's hiss: once its top is gone, so is the hiss, whatever SUSTAIN does */
        double hs[2], ps = 0;
        for (int k = 0; k < 2; k++) {
            pluck(110, 6, 0); unsigned s = 1; ps = 0;
            for (int i = 0; i < N; i++) { const double t = (i - 4000) / 44100.0; in[i] = i < 4000 ? 0 : 0.06f * (float)(pow(10, -0.3 * t) * sin(2 * M_PI * 110 * t)); s = s * 1664525u + 1013904223u; in[i] += 0.00003f * ((float)(s >> 9) / 4194304.0f - 1.0f); }
            uint8_t q[5]; memcpy(q, d, 5); q[3] = k * 100; render(q);
            px_bq f = {0}; bq_highpass(&f, 44100, 2500, 0.7071f); px_bq f2 = {0}; bq_highpass(&f2, 44100, 2500, 0.7071f);
            double a = 0; for (int i = 0; i < N; i++) { const float y = bq_run(&f2, bq_run(&f, out[i])); if (i > 60000) a += (double)y * y; } hs[k] = 10 * log10(a / (N - 60000)); ps = rms_db(60000, 60000);
        }
        printf("hiss under a held note: %.1f dB, %.1f with SUSTAIN 100 (the note %.1f)\n", hs[0], hs[1], ps);
        CHECK(ps - hs[1] > 60 && hs[1] < hs[0] + 6, "the hiss stays 60 dB under a held note");
    }
    { unsigned s = 1; for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; in[i] = 0.0002f * ((float)(s >> 9) / 4194304.0f - 1.0f); } }
    for (int k = 0; k < 2; k++) { uint8_t q[5]; memcpy(q, d, 5); q[3] = k * 100; render(q); tail[k] = rms_db(60000, 60000); }
    { double s = 0; for (int i = 0; i < N; i++) s += in[i] * in[i]; s = 10 * log10(s / N); printf("hiss at %.1f dB: %.1f out, %+.2f with SUSTAIN 100\n", s, tail[0], tail[1] - tail[0]); CHECK(tail[1] < tail[0] + 0.3 && tail[0] < s + 3, "SUSTAIN does not raise a hiss"); }
    pluck(110, 6, 0);
    for (int k = 0; k < 2; k++) { uint8_t q[5]; memcpy(q, d, 5); q[4] = k * 100; render(q); lev[k] = rms_db(8000, 60000); }
    CHECK(fabs(lev[1] - lev[0] - 24) < 0.5, "LEVEL spans 24 dB (%.2f)", lev[1] - lev[0]);
    for (int k = 0; k < 5; k++) for (int v = 0; v < 3; v++) {
        uint8_t q[5]; memcpy(q, d, 5); q[k] = v * 50;
        for (int i = 0; i < N; i++) in[i] = (i / 5000) % 2 ? 0.0f : 0.4f * sinf(i * 0.05f) * sinf(i * 0.0011f);
        render(q);
        float mx = 0; for (int i = 0; i < N; i++) { if (!isfinite(out[i])) { bad++; printf("FAIL non-finite at control %d = %d\n", k, v * 50); break; } if (fabsf(out[i]) > mx) mx = fabsf(out[i]); }
        CHECK(mx < 4.0f, "control %d = %d stays bounded (%.2f)", k, v * 50, mx);
    }
    memset(in, 0, sizeof in); render(d); { float mx = 0; for (int i = 0; i < N; i++) if (fabsf(out[i]) > mx) mx = fabsf(out[i]); CHECK(mx < 1e-6f, "silence stays silent (%g)", mx); }
    {   /* MODEL turned on a held low sine: no step (the top of the output's second difference against before and after) */
        for (int i = 0; i < N; i++) in[i] = 0.05f * sinf(6.2831853f * 220.0f * i / 44100.0f);
        for (int kn = 0; kn < 2; kn++) {
        uint8_t q[5]; memcpy(q, d, 5); q[kn] = kn ? 0 : 100; render2(d, q, 64 * 1000);
        float a = 0, b = 0; for (int i = 30000; i < N - 2; i++) { const float s = fabsf(out[i] - 2 * out[i + 1] + out[i + 2]); if (i > 63990 && i < 66000) { if (s > b) b = s; } else if (s > a) a = s; }
        printf("%s turned: second difference %.2g against %.2g held\n", kn ? "TONE" : "MODEL", b, a); CHECK(b < 30 * a, "no click when it is turned");
        }
    }
    printf(bad ? "bsim_test: %d FAILED\n" : "bsim_test: ok\n", bad);
    return bad != 0;
}
