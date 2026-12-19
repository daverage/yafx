/* MONO SYNTH: a string touched or muted during a note must not turn into a beep at one of its overtones (RANKED-UPDATES 40).
 * A plucked A2 rings; at 0.5 s a finger touches the string over the 12th fret (the fundamental and the odd harmonics die within 15 ms, the even harmonics ring on)
 * or mutes it (every partial dies in 40 ms). The voice must not jump to the octave, and its level must follow the string down. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static px_engine e; static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define N 88200
static float in[N], out[N];
static double partial(int h, double f0, double t) { return sin(M_PI * h * 0.14) / h * pow(10, -(6 + f0 / 100 + h * 1.5) * t / 20) * sin(2 * M_PI * f0 * h * sqrt(1 + 6e-5 * h * h) * t + 0.7 * h * h); }
static void make(double f0, int mode)       /* mode 0: plain, 1: touched at the node (even partials live), 2: muted */
{
    for (int i = 0; i < N; i++) {
        const double t = i / 44100.0, u = t - 0.5;
        double s = 0;
        for (int h = 1; h <= 30 && h * f0 < 9000; h++) {
            double g = 1.0;
            if (mode && u > 0) {
                const double tau = mode == 2 ? 0.012 : 0.004;
                if (mode == 2 || (h & 1)) g = exp(-u / tau);          /* the node keeps the even partials */
            }
            s += g * partial(h, f0, t);
        }
        in[i] = (float)(0.12 * s * (1 - exp(-t / 0.0015)));
    }
}
static double rms(int a, int b) { double s = 0; for (int i = a; i < b; i++) s += out[i] * (double)out[i]; return sqrt(s / (b - a)); }
static void run(int voice, int mode, double *hz_after, double *level_ratio)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = PX_SYN_MONO; const uint8_t q[5] = {(uint8_t)voice, 50, 20, 0, 50}; memcpy(p.p[PX_B_SYN], q, 5);
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
    make(110.0, mode);
    double hz = 0;
    for (int at = 0; at < N; at += 64) { px_engine_process(&e, in + at, out + at, N - at < 64 ? N - at : 64); if (at == (int)(0.9 * 44100) / 64 * 64) hz = e.mono.inct * 44100.0; }
    *hz_after = hz; *level_ratio = rms((int)(0.8 * 44100), (int)(0.9 * 44100)) / (rms((int)(0.35 * 44100), (int)(0.45 * 44100)) + 1e-12);
}
int main(void)
{
    static const char *const V[] = {"LEAD", "SQUARE", "PULSE", "BASS", "FLUTE"};
    for (int v = 0; v < 5; v++) for (int mode = 1; mode <= 2; mode++) {
        double hz, lr; run(v * 25, mode, &hz, &lr);
        printf("%-6s %-7s tracked %7.1f Hz, level after / before %.3f\n", V[v], mode == 1 ? "touched" : "muted", hz, lr);
        CHECK(hz < 150.0, "%s %s: the voice jumped to %.1f Hz (an overtone of 110)", V[v], mode == 1 ? "touched" : "muted", hz);
        CHECK(lr < 0.25, "%s %s: the voice kept %.2f of its level after the string was %s", V[v], mode == 1 ? "touched" : "muted", lr, mode == 1 ? "touched" : "muted");
    }
    if (bad) { printf("%d problems\n", bad); return 1; }
    printf("mono mute test ok\n"); return 0;
}
