/* 0.27: a block switched on or off while playing (px_dsp.c blk_rest, FRESH_K, px_tick), every live type at its defaults and with every control at 100.
 *   old   played, switched off, a second of silence, switched on again: nothing of what was played before is heard
 *   step  over a steady tone: no step at switch-on or switch-off (the largest second difference against the settled sound's)
 *   sink  ACOUSTIC SIM: quiet notes after loud ones are not damped as the loud ones' tail */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
#define S 22016                                        /* half a second, whole blocks */
static px_engine e;
static float tone[4 * S], z[2 * S], o[2 * S];
static int bad;
static void run(const float *x, float *y, int n) { for (int i = 0; i + 64 <= n; i += 64) px_engine_process(&e, x + i, y + i, 64); }
static float peak(const float *x, int n) { float m = 0; for (int i = 0; i < n; i++) if (fabsf(x[i]) > m) m = fabsf(x[i]); return m; }
static float bend(const float *x, int n) { float m = 0; for (int i = 2; i < n; i++) { const float d = fabsf(x[i] - 2 * x[i - 1] + x[i - 2]); if (d > m) m = d; } return m; }
static void make(px_preset_t *p, int b, int t, int full)
{
    px_preset_base(p);
    for (int i = 0; i < PX_NBLK; i++) p->on[i] = 0;
    p->on[b] = 1; p->type[b] = (uint8_t)t; px_type_defaults(b, t, p->p[b]);
    if (full) memset(p->p[b], 100, PX_NPAR);
}
int main(void)
{
    int n = 0;
    for (int b = 0; b < PX_NBLK; b++) for (int t = 0; t < px_ntypes(b); t++) for (int full = 0; full < 2; full++) {
        if (px_type_retired(b, t) || !px_type_name(b, t)[0] || px_type_made(b, t)) continue;
        px_preset_t p, off;
        make(&p, b, t, full); off = p; off.on[b] = 0; n++;
        for (int i = 0; i < 4 * S; i++) tone[i] = 0.25f * sinf(6.2831853f * fmodf(220.0f * (float)i / 44100.0f, 1.0f));
        const int nam = b == PX_B_AMP && t == PX_AMP_NAM;   /* (its network keeps its state: only a trace) */
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &off); run(z, o, S); px_engine_knobs(&e, &p); run(z, o, S);
        const float self = peak(o, S);                 /* an amp's own start */
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &p); run(tone, o, S); px_engine_knobs(&e, &off); run(tone + S, o, 4096); run(z, o, 2 * S);
        px_engine_knobs(&e, &p); run(z, o, S);
        const float old = peak(o, S);
        if (old > 0.0005f + (nam ? 0.03f : 1.5f * self)) { bad++; printf("FAIL old audio: %s %s %s %.4f (its own %.4f)\n", px_block_label(b), px_type_name(b, t), full ? "100" : "default", old, self); }
        if (b == PX_B_SYN || nam) continue;            /* (a synth's note starts) */
        for (int i = 0; i < 4 * S; i++) tone[i] = 0.08f * sinf(6.2831853f * fmodf(196.0f * (float)i / 44100.0f, 1.0f) + 1.0f);
        px_engine_init(&e, 44100.0f); px_engine_set(&e, &off); run(tone, o, S);
        px_engine_knobs(&e, &p); run(tone + S, o, 2 * S);
        const float on = bend(o, S), calm = bend(o + S, S);
        px_engine_knobs(&e, &off); run(tone + 3 * S, o, S);
        const float gone = bend(o, S), lim = full ? 0.0065f + 5.0f * calm : 0.0015f + 3.0f * calm;
        if (on > lim || gone > lim) { bad++; printf("FAIL step: %s %s %s on %.4f, off %.4f, settled %.4f\n", px_block_label(b), px_type_name(b, t), full ? "100" : "default", on, gone, calm); }
    }
    {
        px_preset_t p; make(&p, PX_B_SFX, PX_SFX_ACSIM, 0);
        double lv[2];
        for (int v = 0; v < 2; v++) {                  /* a pick every quarter second: 6 s loud (or not), then 5 s 20 dB down */
            double s = 0; int c = 0;
            px_engine_init(&e, 44100.0f); px_engine_set(&e, &p);
            for (int at = 0; at < 22 * S; at += 64) {
                float x[64], y[64];
                for (int k = 0; k < 64; k++) {
                    const int i = at + k, j = i % (S / 2); const float tt = (float)j / 44100.0f, a = (i < 12 * S && !v ? 0.3f : 0.03f) * expf(-3.0f * tt) * (j < 88 ? (float)j / 88.0f : 1.0f);
                    float q = 0; for (int h = 1; h < 8; h++) q += sinf(6.2831853f * fmodf(165.0f * (float)h * tt, 1.0f)) / (float)h;
                    x[k] = a * q;
                }
                px_engine_process(&e, x, y, 64);
                if (at >= 16 * S) for (int k = 0; k < 64; k++) { s += y[k] * y[k]; c++; }
            }
            lv[v] = 10.0 * log10(s / c);
        }
        printf("ACOUSTIC SIM, quiet after loud against always quiet: %.1f dB\n", lv[0] - lv[1]);
        if (lv[0] - lv[1] < -1.0) { bad++; puts("FAIL ACOUSTIC SIM sinks after loud playing"); }
    }
    printf("switch_test: %s (%d runs)\n", bad ? "FAILED" : "ok", n);
    return bad != 0;
}
