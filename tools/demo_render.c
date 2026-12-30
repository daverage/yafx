/* SPDX-License-Identifier: GPL-3.0-only
 * One demo clip for docs/sounds.html: a bundled loop played twice through the engine, with a tail, at a set loudness (BS.1770). Used by tools/make_demos.py.
 *   demo_render LOOP.wav OUT.wav TAIL_SECONDS LUFS [preset N | BLOCK TYPE p0 p1 p2 p3 p4]...    (BLOCK: a block's label, TYPE: a type's name; the gate and everything not named is off)
 * The level never goes over -1 dBFS: a clip that would is left quieter, and says so. */
#define main level_audit_main
#include "levels/level_audit.c"
#undef main
static void put(FILE *f, unsigned v, int n) { while (n--) { fputc((int)(v & 255u), f); v >>= 8; } }
int main(int c, char **v)
{
    if (c < 6) { fprintf(stderr, "demo_render: arguments\n"); return 2; }
    int n = 0; float *x = load(v[1], &n, 0); if (!x) return 1;
    const int m = 2 * n + (int)(atof(v[3]) * SR);
    float *in = calloc((size_t)m, sizeof(float)), *out = calloc((size_t)m, sizeof(float));
    for (int i = 0; i < 2 * n; i++) in[i] = 0.15f * x[i % n];
    const int fade = (int)(0.01 * SR); for (int i = 0; i < fade; i++) in[2 * n - 1 - i] *= (float)i / (float)fade;   /* (the loop's end is a cut) */
    px_preset_t p; memset(&p, 0, sizeof p); px_order_default(p.order); p.patch_volume = 50;
    for (int a = 5; a < c;) {
        if (!strcmp(v[a], "preset")) { px_preset_factory(&p, atoi(v[a + 1]) - 1); a += 2; continue; }
        int b = 0, t = 0; if (a + 6 >= c) { fprintf(stderr, "demo_render: BLOCK TYPE and 5 settings\n"); return 2; }
        while (b < PX_NBLK && strcmp(px_block_label(b), v[a])) b++;
        if (b == PX_NBLK) { fprintf(stderr, "no block %s\n", v[a]); return 2; }
        while (t < px_ntypes(b) && (px_type_retired(b, t) || strcmp(px_type_name(b, t), v[a + 1]))) t++;
        if (t == px_ntypes(b)) { fprintf(stderr, "no type %s in %s\n", v[a + 1], v[a]); return 2; }
        p.on[b] = 1; p.type[b] = (uint8_t)t; for (int k = 0; k < PX_NPAR; k++) p.p[b][k] = (uint8_t)atoi(v[a + 2 + k]);
        a += 7;
    }
    double sec = 0, pk = 0; render(&p, in, out, m, &sec);
    double g = atof(v[4]) - lufs(out, m);
    for (int i = 0; i < m; i++) { if (!isfinite(out[i])) { fprintf(stderr, "not finite\n"); return 1; } if (fabs(out[i]) > pk) pk = fabs(out[i]); }
    if (20 * log10(pk) + g > -1.0) { g = -1.0 - 20 * log10(pk); fprintf(stderr, "%s: held at -1 dBFS\n", v[2]); }
    const double k = pow(10, g / 20); const int tail = (int)(0.3 * SR);
    FILE *f = fopen(v[2], "wb"); if (!f) return 1;
    fwrite("RIFF", 1, 4, f); put(f, 36u + 2u * (unsigned)m, 4); fwrite("WAVEfmt ", 1, 8, f); put(f, 16, 4); put(f, 1, 2); put(f, 1, 2); put(f, 44100, 4); put(f, 88200, 4); put(f, 2, 2); put(f, 16, 2);
    fwrite("data", 1, 4, f); put(f, 2u * (unsigned)m, 4);
    for (int i = 0; i < m; i++) { const double e = m - i < tail ? (double)(m - i) / tail : 1.0; put(f, (unsigned)(int)lrint(out[i] * k * e * 32767.0), 2); }
    fclose(f); printf("%s: %.1f s, gain %.1f dB, peak %.1f dBFS\n", v[2], m / SR, g, 20 * log10(pk) + g); return 0;
}
