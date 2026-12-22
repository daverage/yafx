/* 0.19.3: SFX FEEDBACK (engine/px_feedback.h): the catalogue, bypass at LEVEL 0 (bit-identical), a held note sustains after the string has gone,
 * the sustained partial sits on the chosen harmonic, bounded and silent output, a new note re-tunes. Synthetic plucks stand in for a guitar. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define FS 44100.0f
enum { N = 44100 * 6 };
static float x[N], y[N];
static void pluck(float *s, float f, float t0, float dur, float amp)
{
    for (int i = (int)(t0 * FS); i < (int)((t0 + dur) * FS) && i < N; i++) {
        const float t = (float)i / FS - t0; float v = 0;
        for (int h = 1; h < 12; h++) v += sinf(6.2831853f * f * h * t + h) / powf((float)h, 1.3f) * expf(-t * 1.2f * (1 + 0.4f * h));
        s[i] += amp * v;
    }
}
static void setup(px_preset_t *p, int level, int bloom, int harm, int tone, int rel)
{
    px_preset_base(p); for (int k = 0; k < PX_NBLK; k++) p->on[k] = 0;
    p->on[PX_B_SFX] = 1; p->type[PX_B_SFX] = PX_SFX_FEEDBACK;
    p->p[PX_B_SFX][0] = (uint8_t)level; p->p[PX_B_SFX][1] = (uint8_t)bloom; p->p[PX_B_SFX][2] = (uint8_t)harm; p->p[PX_B_SFX][3] = (uint8_t)tone; p->p[PX_B_SFX][4] = (uint8_t)rel;
}
static void render(const px_preset_t *p, const float *in, float *out, int n)
{
    static px_engine e; px_engine_init(&e, FS); px_engine_set(&e, p);
    for (int at = 0; at + 64 <= n; at += 64) px_engine_process(&e, in + at, out + at, 64);
}
static float rms(const float *s, int a, int b) { double r = 0; for (int i = a; i < b; i++) r += (double)s[i] * s[i]; return (float)sqrt(r / (b - a)); }
/* the strongest partial in a window, by a Hann-windowed DFT scanned around the target, parabolic in cents */
static float peak_hz(const float *s, int a, int b, float lo, float hi)
{
    float best = 0, bf = 0; const int n = b - a;
    for (float f = lo; f <= hi; f += 0.1f) {
        double re = 0, im = 0; for (int i = 0; i < n; i += 2) { const double w = 6.283185307179586 * f * i / FS, h = 0.5 - 0.5 * cos(6.283185307179586 * i / n); re += s[a + i] * h * cos(w); im += s[a + i] * h * sin(w); }
        const float m = (float)(re * re + im * im); if (m > best) { best = m; bf = f; }
    }
    return bf;
}
int main(void)
{
    char buf[32]; px_preset_t p;
    CHECK(!strcmp(px_type_name(PX_B_SFX, PX_SFX_FEEDBACK), "FEEDBACK") && px_nparams(PX_B_SFX, PX_SFX_FEEDBACK) == 5 && !px_type_retired(PX_B_SFX, PX_SFX_FEEDBACK), "catalogue");
    CHECK(px_param_text(PX_B_SFX, PX_SFX_FEEDBACK, 2, 0, buf) && !strcmp(buf, "AUTO"), "HARMONIC 0 = AUTO (%s)", buf);
    CHECK(px_param_text(PX_B_SFX, PX_SFX_FEEDBACK, 2, 100, buf) && !strcmp(buf, "4TH"), "HARMONIC 100 = 4TH (%s)", buf);
    memset(x, 0, sizeof x); pluck(x, 110.0f, 0.2f, 3.0f, 0.4f); pluck(x, 164.8f, 3.3f, 2.5f, 0.4f);
    /* LEVEL 0: the guitar passes bit-identical (the stomp not held) */
    static float ref[N]; setup(&p, 70, 45, 0, 40, 40); p.on[PX_B_SFX] = 0; render(&p, x, ref, N);   /* the block off */
    setup(&p, 0, 45, 0, 40, 40); render(&p, x, y, N);
    { int same = 1; for (int i = 0; i < N - 64; i++) if (y[i] != ref[i]) { same = 0; break; } CHECK(same, "LEVEL 0 differs from the block off"); }
    /* the 2nd harmonic of a 110 Hz string held: after the string is gone (2.2..2.9 s: the pluck is -60 dB) the loop still sounds, on 220 Hz and 329.6 Hz */
    static const int H[3] = {0, 25, 50};   /* AUTO (natural: any of the 1st..4th), ROOT, 2ND */
    for (int hi = 0; hi < 3; hi++) {
        setup(&p, 70, 25, H[hi], 40, 80); render(&p, x, y, N);
        float pk = 0; for (int i = 0; i < N; i++) { const float a = fabsf(y[i]); if (a > pk) pk = a; if (!(a == a)) { pk = 99; break; } }
        CHECK(pk < 1.2f, "mode %d peak %.2f", hi, pk);
        const float dry = rms(x, (int)(2.3f * FS), (int)(2.9f * FS)), wet = rms(y, (int)(2.3f * FS), (int)(2.9f * FS));
        CHECK(wet > 0.02f && wet > 10.0f * dry, "mode %d: the loop does not sustain (dry %.4f, wet %.4f)", hi, dry, wet);
        const float f = peak_hz(y, (int)(1.9f * FS), (int)(2.9f * FS), 110.0f * 0.9f, 110.0f * 4.4f);
        int h = hi == 0 ? 0 : hi == 1 ? 1 : 2;   /* AUTO (natural) may sit on any of the first four harmonics */
        if (!h) { h = (int)(f / 110.0f + 0.5f); if (h < 1) h = 1; if (h > 4) h = 4; }
        const float cents = 1200.0f * log2f(f / (110.0f * h));
        CHECK(fabsf(cents) < 12.0f, "mode %d: sustained at %.2f Hz, %.1f cents from %d x 110 Hz", hi, f, cents, h);
        printf("mode %d: wet %.3f at %.2f Hz (%+.1f cents), peak %.2f\n", hi, wet, f, cents, pk);
    }
    /* the new note at 164.8 Hz: re-tuned (2nd harmonic = 329.6 Hz) */
    setup(&p, 70, 25, 50, 40, 80); render(&p, x, y, N);
    { const float f = peak_hz(y, (int)(4.8f * FS), (int)(5.7f * FS), 329.6f * 0.9f, 329.6f * 1.1f), cents = 1200.0f * log2f(f / 329.6f);
      CHECK(fabsf(cents) < 12.0f, "second note sustained at %.2f Hz, %.1f cents from 329.6", f, cents); printf("second note: %.2f Hz (%+.1f cents)\n", f, cents); }
    /* silence in, silence out */
    memset(x, 0, sizeof x); setup(&p, 100, 0, 0, 40, 100); render(&p, x, y, N);
    CHECK(rms(y, 0, N - 64) < 1e-6f, "silence in, %.6f out", rms(y, 0, N - 64));
    /* a noisy input at full settings stays bounded */
    srand(7); for (int i = 0; i < N; i++) x[i] = 0.5f * ((float)rand() / RAND_MAX * 2.0f - 1.0f);
    setup(&p, 100, 0, 100, 100, 100); render(&p, x, y, N);
    { float pk = 0; for (int i = 0; i < N - 64; i++) { const float a = fabsf(y[i]); if (a > pk) pk = a; if (!(a == a)) pk = 99; } CHECK(pk < 2.0f, "noise: peak %.2f", pk); }
    printf(bad ? "feedback_test: %d FAILED\n" : "feedback_test: ok\n", bad);
    return bad != 0;
}
