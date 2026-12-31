/* SPDX-License-Identifier: GPL-3.0-only
 * Loudness of the modelled amps over their GAIN knob, for AMP_LVL (engine/px_rig.h) and AMP_DB (engine/px_trim.h).
 *   cc -O2 -w -Iengine tools/levels/amp_level.c engine/px_dsp.c firmware/px_math.c -lm -o build/amp_level && build/amp_level [AMP ...]
 * The five bundled loops at the pedal's level, tone at noon, BS.1770 (level_audit.c). For each amp, GAIN 0 to 100 by 10: the amp alone, then with
 * the 1x12 behind it, in dB against the guitar with everything off. */
#define main level_audit_main
#include "level_audit.c"
#undef main
int main(int argc, char **argv)
{
    static const char *LOOPS[5] = {"arpeggio", "chords", "chug", "lead", "riff"};
    float *in[5], *out[5]; int len[5]; double lo[5], sec = 0; px_preset_t p;
    memset(&p, 0, sizeof p); px_order_default(p.order); p.patch_volume = 50;
    for (int l = 0; l < 5; l++) {
        char path[128]; snprintf(path, sizeof path, "assets/loops/%s.wav", LOOPS[l]);
        in[l] = load(path, &len[l], 0); if (!in[l]) { fprintf(stderr, "no %s\n", path); return 1; }
        for (int i = 0; i < len[l]; i++) in[l][i] *= 0.15f;
        out[l] = malloc(sizeof(float) * (size_t)len[l]);
        render(&p, in[l], out[l], len[l], &sec); lo[l] = lufs(out[l], len[l]);
    }
    for (int t = 0; t < PX_AMP_COUNT; t++) {
        if (t == PX_AMP_NAM || t == PX_AMP_FROZEN) continue;
        int want = argc < 2; for (int a = 1; a < argc; a++) if (atoi(argv[a]) == t) want = 1;
        if (!want) continue;
        for (int cab = 0; cab < 2; cab++) {
            printf("%-8s %-5s", px_type_name(PX_B_AMP, t), cab ? "+1x12" : "alone");
            for (int g = 0; g <= 100; g += 10) {
                double m = 0;
                memset(&p, 0, sizeof p); px_order_default(p.order); p.patch_volume = 50;
                p.on[PX_B_AMP] = 1; p.type[PX_B_AMP] = (uint8_t)t; p.on[PX_B_CAB] = (uint8_t)cab;
                for (int k = 0; k < PX_NPAR; k++) p.p[PX_B_AMP][k] = p.p[PX_B_CAB][k] = 50;
                p.p[PX_B_AMP][0] = (uint8_t)g;
                for (int l = 0; l < 5; l++) { render(&p, in[l], out[l], len[l], &sec); m += (lufs(out[l], len[l]) - lo[l]) / 5; }
                printf(" %6.2f", m);
            }
            printf("\n");
        }
    }
    return 0;
}
