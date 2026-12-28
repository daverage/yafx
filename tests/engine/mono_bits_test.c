/* The pitch tracker with its lags chosen by a one-bit correlation (PX_MO_BITS 1) against the full search: the pitch each reports, sample by sample.
 * Built twice, with PX_MO_BITS 0 and 1; each writes the track of one float file (mono, 44.1 kHz):  mono_bits_test in.raw out.trk
 * With two tracks it compares them:  mono_bits_test --cmp full.trk bits.trk
 * SPDX-License-Identifier: GPL-3.0-or-later */
#define MO_BIT_STAT
#include "px_dsp.c"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static float *rd(const char *p, long *n)
{
    FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(2); }
    fseek(f, 0, SEEK_END); *n = ftell(f) / 4; rewind(f);
    float *x = malloc((size_t)*n * 4 + 4); if (fread(x, 4, (size_t)*n, f) != (size_t)*n) exit(2);
    fclose(f); return x;
}
int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "--cmp")) {
        long n, k; float *a = rd(argv[2], &n), *b = rd(argv[3], &k);
        if (n != k) return 2;
        long on = 0, same = 0, close = 0, wrong = 0, lost = 0, extra = 0, run = 0, worst = 0;
        for (long i = 0; i < n; i++) {
            if (a[i] > 0 && b[i] > 0) {
                const float r = b[i] / a[i]; on++;
                if (r == 1.0f) same++; else if (r > 0.99f && r < 1.01f) close++; else wrong++;
                run = r > 0.97f && r < 1.03f ? 0 : run + 1;
            } else { if (a[i] > 0) { on++; lost++; run++; } else { if (b[i] > 0) extra++; run = 0; } }
            if (run > worst) worst = run;
        }
        printf("tracked %.2f s: same %.2f%%  within 1%% %.2f%%  other pitch %.2f%%  not tracked %.2f%%  extra %.3f s  longest difference %.0f ms\n",
               on / 44100.0, 100.0 * same / on, 100.0 * close / on, 100.0 * wrong / on, 100.0 * lost / on, extra / 44100.0, worst / 44.1);
        return 0;
    }
    if (argc != 3) return 2;
    long n; float *x = rd(argv[1], &n);
    static px_mono m; static px_classic c;
    const uint8_t q[5] = {10, 55, 20, 0, 50};
    mo_set(&m, &c, 44100.0f, q);
    FILE *o = fopen(argv[2], "wb"); if (!o) return 2;
    const clock_t t0 = clock();
    for (long i = 0; i < n; i++) { float s = x[i]; mo_run(&m, &c, 44100.0f, &s, 1, 1.0f); const float hz = m.ok && !m.harm ? m.inct * 44100.0f : 0.0f; fwrite(&hz, 4, 1, o); }
    fclose(o);
    fprintf(stderr, "%s: %.0f ns a sample", argv[1], (double)(clock() - t0) / CLOCKS_PER_SEC * 1e9 / n);
#if PX_MO_BITS
    fprintf(stderr, ", %.1f of 178 lags computed a sweep, %.2f of them to follow a peak", (double)(mo_bit_lags + mo_bit_follow) / mo_bit_sweeps, (double)mo_bit_follow / mo_bit_sweeps);
#endif
    fprintf(stderr, "\n"); return 0;
}
