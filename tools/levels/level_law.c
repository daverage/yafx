/* SPDX-License-Identifier: GPL-3.0-only
 * The leveller's table (engine/px_level_law.h): what a level control does to the loudness, for the types it has no entry for.
 *   cc -O2 -w -Iengine tools/levels/level_law.c firmware/px_math.c -lm -o build/level_law && build/level_law
 * Every live type's LEVEL or VOLUME, the type alone at its defaults, the bundled riff at the pedal's level: dB against the default at 0 25 50 75 100, floored at -24. */
#include <stdio.h>
#include <stdlib.h>
#include "px_dsp.c"
#define N (44100 * 6 / 64 * 64)
static px_engine e; static float in[N], out[N];
static double level(const px_preset_t *p)
{
    double s = 0; px_engine_init(&e, 44100.0f); px_engine_set(&e, p);
    for (int i = 0; i < N; i += 64) px_engine_process(&e, in + i, out + i, 64);
    for (int i = N / 6; i < N; i++) s += out[i] * out[i];
    return 10 * log10(s + 1e-20);
}
int main(void)
{
    FILE *f = fopen("assets/loops/riff.wav", "rb"); static int16_t w[N]; if (!f) return 1;
    fseek(f, 44, SEEK_SET); const int n = (int)fread(w, 2, N, f); fclose(f); if (n < 44100) return 1;
    for (int i = 0; i < N; i++) in[i] = 0.15f / 32768.0f * w[i % n];
    for (int b = 1; b < PX_NBLK; b++) for (int t = 0; t < px_ntypes(b); t++) {
        if (px_type_retired(b, t) || px_type_made(b, t) || !px_type_name(b, t)[0]) continue;
        for (int k = 0; k < px_nparams(b, t); k++) {
            const char *nm = px_param_name(b, t, k); int have = 0;
            if (strcmp(nm, "LEVEL") && strcmp(nm, "VOLUME")) continue;
            for (unsigned i = 0; i < sizeof PX_LEVEL_LAW / sizeof PX_LEVEL_LAW[0]; i++) have |= PX_LEVEL_LAW[i].blk == b && PX_LEVEL_LAW[i].type == t && PX_LEVEL_LAW[i].k == k;
            if (have) continue;
            px_preset_t p; memset(&p, 0, sizeof p); px_order_default(p.order); p.patch_volume = 50;
            p.on[b] = 1; p.type[b] = (uint8_t)t; px_type_defaults(b, t, p.p[b]);
            const double at = level(&p);
            printf("    {%d, %d, %d, {", b, t, k);
            for (int j = 0; j < 5; j++) { p.p[b][k] = (uint8_t)(25 * j); const double d = level(&p) - at; printf("%s%.2ff", j ? ", " : "", d < -24 ? -24 : d); }
            printf("}},   /* %s %s */\n", px_type_name(b, t), nm);
        }
    }
    return 0;
}
