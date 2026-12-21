/* WP D2: how late does each pitch effect answer? A plucked note (sharp onset, 0.4 s decay) goes through the block on its own; the time from the input's
 * onset to the output's (first sample over 10 % and over 50 % of the output's peak) is printed, for the wet voice and for the dry path of the same type,
 * on two notes. Not a pass/fail test: it prints the table of docs/WORK-PACKAGES.md (D2), with a few bounds so that a change shows up.
 *   cc -O2 -Iengine tests/engine/latency_probe.c firmware/px_math.c -lm -o build/latency_probe && build/latency_probe [fs] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static float FS = 44100.0f;
enum { N = 44100 * 3 };
static float x[N], y[N];
typedef struct { const char *name; int type; uint8_t p[5]; } cfg;
static const cfg C[] = {
    {"OCTAVER dry",            PX_PIT_OCTAVER,    {100, 0, 0, 0, 50}},
    {"OCTAVER -1",             PX_PIT_OCTAVER,    {0, 100, 0, 0, 50}},
    {"OCTAVER -2",             PX_PIT_OCTAVER,    {0, 0, 100, 0, 50}},
    {"OCTAVER +1",             PX_PIT_OCTAVER,    {0, 0, 0, 100, 50}},
    {"WHAMMY +12 wet",         PX_PIT_WHAMMY,     {100, 100, 0}},
    {"WHAMMY mix 0",           PX_PIT_WHAMMY,     {100, 0, 0}},
    {"DETUNE wet",             PX_PIT_DETUNE,     {100, 100}},
    {"DETUNE mix 0",           PX_PIT_DETUNE,     {100, 0}},
    {"POLY OCTAVE dry",        PX_PIT_POLY2_HQ,   {100, 0, 0, 50, 0}},
    {"POLY OCTAVE -1",         PX_PIT_POLY2_HQ,   {0, 100, 0, 50, 0}},
    {"POLY OCTAVE +1",         PX_PIT_POLY2_HQ,   {0, 0, 100, 50, 0}},
    {"POLY OCTAVE -2",         PX_PIT_POLY2_HQ,   {0, 0, 0, 50, 100}},
    {"LOWEST OCT HQ dry",      PX_PIT_LOWEST_HQ,  {100, 0, 0, 50}},
    {"LOWEST OCT HQ -1",       PX_PIT_LOWEST_HQ,  {0, 100, 0, 50}},
    {"LOWEST OCT HQ +1",       PX_PIT_LOWEST_HQ,  {0, 0, 100, 50}},
    {"POG dry",                PX_PIT_POG_HQ,     {100, 0, 0, 0, 50}},
    {"POG -1",                 PX_PIT_POG_HQ,     {0, 100, 0, 0, 50}},
    {"POG +1",                 PX_PIT_POG_HQ,     {0, 0, 100, 0, 50}},
    {"POG +2",                 PX_PIT_POG_HQ,     {0, 0, 0, 100, 50}},
    {"PITCH SHIFT +12",        PX_PIT_PROPITCH,   {100, 50, 100}},
    {"PITCH SHIFT -12",        PX_PIT_PROPITCH,   {0, 50, 100}},
    {"PITCH SHIFT mix 0",      PX_PIT_PROPITCH,   {100, 50, 0}},
    {"HARMONIZER wet",         PX_PIT_HARMONY2,   {50, 100}},
    {"HARMONIZER mix 0",       PX_PIT_HARMONY2,   {50, 0}},
    {"SMART HARMONY wet",      PX_PIT_SMARTHARM,  {0, 0, 55, 100, 0}},
    {"SMART HARMONY mix 0",    PX_PIT_SMARTHARM,  {0, 0, 55, 0, 0}},
    {"BASS SIM",               PX_PIT_BASS,       {0, 100, 50, 50, 50}},
};
static void note(float hz, int at)
{
    memset(x, 0, sizeof x);
    for (int i = 0; i < N - at; i++) {
        const float t = (float)i / FS, env = expf(-t / 0.4f);
        x[at + i] = 0.4f * env * (sinf(6.2831853f * hz * t) + 0.5f * sinf(6.2831853f * 2 * hz * t) + 0.25f * sinf(6.2831853f * 3 * hz * t)) / 1.75f * 1.0f;
    }
}
static float onset(const float *s, int from, int to, float frac, float peak)
{
    for (int i = from; i < to; i++) if (fabsf(s[i]) > frac * peak) return (float)i;
    return -1;
}
int main(int argc, char **argv)
{
    if (argc > 1) FS = (float)atof(argv[1]);
    const int AT = (int)(0.5f * FS);
    printf("| effect | note | 10 %% onset (ms) | 50 %% onset (ms) |\n|---|---|---|---|\n");
    for (unsigned c = 0; c < sizeof C / sizeof C[0]; c++) for (int n = 0; n < 2; n++) {
        const float hz = n ? 220.0f : 110.0f;
        px_preset_t p; px_preset_base(&p); for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
        p.on[PX_B_PITCH] = 1; p.type[PX_B_PITCH] = (uint8_t)C[c].type; memcpy(p.p[PX_B_PITCH], C[c].p, 5);
        note(hz, AT);
        static px_engine e; px_engine_init(&e, FS); px_engine_set(&e, &p);
        for (int at = 0; at + 64 <= N; at += 64) px_engine_process(&e, x + at, y + at, 64);
        float xin = 0, yp = 0; const int w = (int)(0.6f * FS);
        for (int i = AT; i < AT + w; i++) { if (fabsf(x[i]) > xin) xin = fabsf(x[i]); if (fabsf(y[i]) > yp) yp = fabsf(y[i]); }
        const float x10 = onset(x, AT - 100, AT + w, 0.10f, xin), y10 = onset(y, AT - 100, AT + w, 0.10f, yp);
        const float y50 = onset(y, AT - 100, AT + w, 0.50f, yp), x50 = onset(x, AT - 100, AT + w, 0.50f, xin);
        if (yp < 1e-4f) printf("| %s | %.0f Hz | silent | silent |\n", C[c].name, hz);
        else printf("| %s | %.0f Hz | %.1f | %.1f |\n", C[c].name, hz, 1000.0f * (y10 - x10) / FS, 1000.0f * (y50 - x50) / FS);
    }
    return 0;
}
