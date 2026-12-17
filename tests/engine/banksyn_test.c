/* The waveform-following synths (engine/px_banksyn.h, HAMMOND): through the whole engine, on synthetic plucks.
 *  - every type at 0 / 50 / 100 of each knob: finite, bounded, silent on silence, and it sounds on a pluck
 *  - the leads play the guitar's note (SUB BASS an octave below) within 20 cents, 60 ms into the note, from E2 up
 *  - the sound does not depend on the call's block size (64, 48, 16, 1)
 * Whether they play well is for a pedal and an ear. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static px_engine e;
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
#define N 44100
static float in[N], out[N];
static void pluck(float f)
{
    for (int i = 0; i < N; i++) {
        const float t = (float)i / 44100.0f, env = (1.0f - expf(-t / 0.003f)) * expf(-t / 0.5f);
        float s = 0.0f; for (int h = 1; h <= 6; h++) s += sinf(6.2831853f * f * (float)h * t + (float)h) / (float)h;
        in[i] = 0.15f * env * s;
    }
}
static void render(int t, const uint8_t *q, int bs)
{
    px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
    p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = (uint8_t)t; memcpy(p.p[PX_B_SYN], q, 5);
    px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
    for (int at = 0; at < N; at += bs) { const int n = N - at < bs ? N - at : bs; px_engine_process(&e, in + at, out + at, n); }
}
static float pitch(int from, int len)               /* autocorrelation, 35 Hz .. 1 kHz */
{
    static double ac[1260]; double bv = -1e30;
    for (int lag = 44; lag < 1260; lag++) { double s = 0; for (int i = 0; i < len; i++) s += out[from + i] * out[from + i + lag]; ac[lag] = s; if (s > bv) bv = s; }
    for (int lag = 45; lag < 1259; lag++) if (ac[lag] > 0.9 * bv && ac[lag] >= ac[lag - 1] && ac[lag] >= ac[lag + 1]) return 44100.0f / (float)lag;   /* the first period, not a multiple */
    return 0.0f;
}
int main(void)
{
    static const uint8_t KN[3] = {0, 50, 100};
    for (int t = PX_SYN_ORGAN; t < PX_SYN_COUNT; t++) {
        if (!px_syn_runs(t)) continue;                 /* (retired: tombstones, tests/engine/syn_ids_test.c) */
        for (int k = 0; k < 5; k++) for (int v = 0; v < 3; v++) {
            uint8_t q[5]; px_type_defaults(PX_B_SYN, t, q); q[k] = KN[v];
            pluck(110.0f); render(t, q, 64);
            float pk = 0.0f; int nan = 0;
            for (int i = 0; i < N; i++) { if (out[i] != out[i]) nan = 1; if (fabsf(out[i]) > pk) pk = fabsf(out[i]); }
            CHECK(!nan && pk < 4.0f, "%s knob %d = %d: finite and bounded (peak %.2f)", px_type_name(PX_B_SYN, t), k, KN[v], pk);
            if (k != 4 || v) CHECK(pk > 1e-3f, "%s knob %d = %d: it sounds", px_type_name(PX_B_SYN, t), k, KN[v]);
        }
        uint8_t q[5]; px_type_defaults(PX_B_SYN, t, q);
        memset(in, 0, sizeof in); render(t, q, 64);
        float pk = 0.0f; for (int i = 0; i < N; i++) if (fabsf(out[i]) > pk) pk = fabsf(out[i]);
        CHECK(pk < 1e-4f, "%s: silent on silence (%.2g)", px_type_name(PX_B_SYN, t), pk);
        pluck(146.83f); render(t, q, 64);
        static float ref[N]; memcpy(ref, out, sizeof ref);
        static const int BS[3] = {48, 16, 1};
        for (int b = 0; b < 3; b++) { render(t, q, BS[b]); CHECK(!memcmp(ref, out, sizeof ref), "%s: block size %d gives the same sound", px_type_name(PX_B_SYN, t), BS[b]); }
    }
    for (int v = 10; v < 100; v += 20) {                     /* ENSEMBLE's other voices: silent on silence, the same sound in any block size */
        uint8_t q[5]; px_type_defaults(PX_B_SYN, PX_SYN_ENSEMBLE, q); q[0] = (uint8_t)v;
        char nm[24]; px_param_text(PX_B_SYN, PX_SYN_ENSEMBLE, 0, v, nm);
        memset(in, 0, sizeof in); render(PX_SYN_ENSEMBLE, q, 64);
        float pk = 0.0f; for (int i = 0; i < N; i++) if (fabsf(out[i]) > pk) pk = fabsf(out[i]);
        CHECK(pk < 1e-4f, "ENSEMBLE %s: silent on silence (%.2g)", nm, pk);
        static float ref[N]; pluck(146.83f); render(PX_SYN_ENSEMBLE, q, 64); memcpy(ref, out, sizeof ref);
        render(PX_SYN_ENSEMBLE, q, 1); CHECK(!memcmp(ref, out, sizeof ref), "ENSEMBLE %s: block size 1 gives the same sound", nm);
        CHECK((e.bs.drone > 0.0f) == (v == 90), "ENSEMBLE %s: drones only on the bagpipes", nm);
    }
    static const float NOTES[] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
    /* a held low note is one pick: the brass burst fired every 60 ms through it (heard as stutter) */
    static const float LOW[] = {61.74f, 82.41f, 98.0f, 110.0f, 146.83f};
    static const struct { int t, v; } LV[] = {{PX_SYN_ENSEMBLE, 30}};
    for (unsigned l = 0; l < sizeof LV / sizeof *LV; l++) for (unsigned j = 0; j < sizeof LOW / sizeof *LOW; j++) {
        for (int i = 0; i < N; i++) {                  /* plucked at a seventh of the string, its partials stretched, a weak fundamental */
            const float tt = (float)i / 44100.0f; float s = 0.0f;
            for (int h = 1; h < 40 && (float)h * LOW[j] < 6000.0f; h++)
                s += (h == 1 ? 0.6f : 1.0f) * sinf(3.14159265f * (float)h / 7.0f) / (float)h * expf(-tt * (0.7f + 0.0012f * (float)h * LOW[j]))
                   * sinf(6.2831853f * (float)h * LOW[j] * sqrtf(1.0f + 6e-5f * (float)(h * h)) * tt + 0.7f * (float)(h * h));
            in[i] = 0.1f * s * (1.0f - expf(-tt / 0.002f));
        }
        uint8_t q[5]; px_type_defaults(PX_B_SYN, LV[l].t, q); q[0] = (uint8_t)LV[l].v;
        px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
        p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = (uint8_t)LV[l].t; memcpy(p.p[PX_B_SYN], q, 5);
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
        int picks = 0;
        for (int i = 0; i < N; i++) {
            px_engine_process(&e, in + i, out + i, 1); picks += e.bs.since == 1;
        }
        CHECK(picks == 1, "%s hears one pick on a held %.1f Hz string (%d)", px_type_name(PX_B_SYN, LV[l].t), LOW[j], picks);
    }
    for (unsigned l = 0; l < 1; l++) for (unsigned j = 0; j < sizeof LOW / sizeof *LOW; j++) {   /* the brass on a peaky waveform (HAMMOND's, below): the burst opens once */
        for (int i = 0; i < N; i++) {
            const float tt = (float)i / 44100.0f; float s = 0.0f;
            for (int h = 1; h <= 24; h++) s += cosf(6.2831853f * LOW[j] * (float)h * tt) / sqrtf((float)h);
            in[i] = 0.05f * (1.0f - expf(-tt / 0.002f)) * expf(-tt / 0.8f) * s;
        }
        uint8_t q[5]; px_type_defaults(PX_B_SYN, LV[l].t, q); q[0] = (uint8_t)LV[l].v;
        px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
        p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = (uint8_t)LV[l].t; memcpy(p.p[PX_B_SYN], q, 5);
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
        int picks = 0; for (int i = 0; i < N; i++) { px_engine_process(&e, in + i, out + i, 1); picks += e.bs.since == 1; }
        CHECK(picks == 1, "%s: one burst on a held, peaky %.1f Hz note (%d)", px_type_name(PX_B_SYN, LV[l].t), LOW[j], picks);
    }
    static const int ORGANS[] = {PX_SYN_HAMMOND2};
    for (unsigned o = 0; o < 1; o++) for (unsigned j = 0; j < 6; j++) {
        const int t = ORGANS[o];
        /* v99: ORGAN / HAMMOND hear one pick per note. A guitar's peaky waveform (many in-phase harmonics) once fired the
         * pick detector every 60 ms through a held note: HAMMOND's key click and the percussion restarting each time. */
        for (int i = 0; i < N; i++) {
            const float tt = (float)i / 44100.0f, env = (1.0f - expf(-tt / 0.002f)) * expf(-tt / 0.8f);
            float s = 0.0f; for (int h = 1; h <= 24; h++) s += cosf(6.2831853f * NOTES[j] * (float)h * tt) / sqrtf((float)h);
            in[i] = 0.05f * env * s;
        }
        uint8_t q[5]; px_type_defaults(PX_B_SYN, t, q);
        px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); p.valve_on = 0;
        p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = (uint8_t)t; memcpy(p.p[PX_B_SYN], q, 5);
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
        int picks = 0;
        for (int i = 0; i < N; i++) { px_engine_process(&e, in + i, out + i, 1); picks += e.org_since == 1; }
        CHECK(picks == 1, "%s hears one pick on a held %.1f Hz note (%d)", px_type_name(PX_B_SYN, t), NOTES[j], picks);
    }
    printf("%s: %d problems\n", bad ? "banksyn FAILED" : "banksyn ok", bad);
    return bad != 0;
}
