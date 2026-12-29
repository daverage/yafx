/* SPDX-License-Identifier: GPL-3.0-only
 * A NAM capture's weights (1871 floats) through the pedal's network (engine/px_nam.c), for tests/test_nam.mjs, which runs the same in float:
 *   nam_rate_test WEIGHTS.f32 TIMING IN.f32 OUT.f32
 * Also here: the network split between the cores (pxn_lp_*) must give the one-core numbers bit for bit, and the histories must fit. */
#include <stdio.h>
#include <stdlib.h>
#include "px_nam.c"
static pxn_model m;
static int32_t r0[PXN_RING * PXN_C], lp[(PXN_LP_BYTES + 3) / 4] __attribute__((aligned(8)));
static float w[PXN_NW];
static int hrun(void (*fn)(uint32_t), uint32_t arg) { (void)fn; (void)arg; return 0; }
static int hwait(void) { return 0; }
int main(int argc, char **argv)
{
    if (argc != 5) return 64;
    FILE *f = fopen(argv[1], "rb");
    if (!f || fread(w, 4, PXN_NW, f) != PXN_NW) return 1;
    fclose(f);
    f = fopen(argv[3], "rb"); if (!f) return 1;
    fseek(f, 0, SEEK_END); const int n = (int)(ftell(f) / 4) / PXN_N * PXN_N; rewind(f);
    float *x = malloc((unsigned)n * 4u), *y = malloc((unsigned)n * 4u), *z = calloc((unsigned)n + PXN_N, 4u);
    if (fread(x, 4, (unsigned)n, f) != (unsigned)n) return 1;
    fclose(f);
    const int r48 = atoi(argv[2]);
    if (pxn_load_rate(&m, w, r48, r0, sizeof r0, 0, 0)) { printf("nam_rate_test: does not load\n"); return 1; }
    int len = 0; for (int i = 0; i < PXN_NL; i++) { len += m.L[i].len - PXN_N; for (int j = 1; j < m.L[i].k; j++) if (pxn_back(j, m.L[i].d) <= pxn_back(j - 1, m.L[i].d)) { printf("two taps in one place\n"); return 1; } }
    if (len > PXN_LOOK) { printf("the histories grew\n"); return 1; }
    for (int i = 0; i < n; i += PXN_N) pxn_process(&m, x + i, y + i, PXN_N);
    pxn_set_helper(hrun, hwait); pxn_set_lp(lp, sizeof lp);
    if (pxn_load_rate(&m, w, r48, r0, sizeof r0, 0, 0)) return 1;
    pxn_lp_reset();
    unsigned r = 1; int d = 0;
    for (int i = 0; i < n; i += PXN_N) { r = r * 1103515245u + 12345u; if (r >> 28 < 3u) pxn_lp_split((int)(r >> 8) % PXN_NL); while (pxn_lp_queued() >= 2u) pxn_lp_b(&m); pxn_lp_a(&m, x + i, z + i); if (r >> 20 & 1u) pxn_lp_b(&m); }
    while (pxn_lp_b(&m)) { }
    for (int i = 0; i < n; i++) d += y[i] != z[i];
    f = fopen(argv[4], "wb"); fwrite(y, 4, (unsigned)n, f); fclose(f);
    printf("history %d frames, split between the cores: %d of %d samples differ\n", len, d, n);
    return d != 0;
}
