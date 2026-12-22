/* SPDX-License-Identifier: GPL-3.0-only
 * 0.11.0: the cab IR's 128-point real FFT and inverse on the chip's FFT unit (0x1EE0400), for engine/px_pa_run.h
 * (px_hw_rfft128 / px_hw_irfft128). Measured on the BlackBox (docs/research, 2026-12-15): real-128 forward 0x30800622
 * and inverse 0x40800606 match a float DFT to -128 dB and round-trip to -125 dB (gain 1), 4 us each.
 * The job (JieLi's FFT library, libFFT_pi32v2_OnChip: hw_fft_wrap): a 4-word context {config, in, out, 0}, 32-byte
 * aligned, in internal RAM; CON = 0, CON |= 0x100, CADR = context, CON = 0x101; done = CON bit 7, cleared with bit 6.
 * The unit is fixed point: samples go in scaled by 2^19 (peaks up to +-8 reach 2^22, which the unit was measured to take;
 * 2^26 wraps), the inverse's spectra by 2^26 (the cab's spectra are 1/128 of the DFT, the IR being pre-scaled, so a bin
 * is at most the output's peak: +-8 -> 2^29). Noise floor about -114 dBFS. Never real-64: its config
 * hangs the unit after other sizes, and a hung unit only clears at a power cycle.
 * Safety: used only after hwfft_check passes (a float DFT, 8 random vectors, forward and back); every wait is bounded
 * (HWF_TMO); a timeout turns the unit off for good (the engine's C FFT runs from then on). The buffers are the unit's alone,
 * so a stuck job can only write into them. */
#pragma once
#define HWF_CON  (*(volatile uint32_t *)0x01EE0400u)
#define HWF_CADR (*(volatile uint32_t *)0x01EE0404u)
#define HWF_RF128  0x30800622u
#define HWF_RIF128 0x40800606u
#define HWF_TMO  (24u * 200u)                          /* 200 us in TIMER4 ticks: a job takes 4 */
#define HWF_SIN  524288.0f                             /* 2^19: samples (+-8 -> 2^22, the unit's measured limit) */
#define HWF_SSP  67108864.0f                           /* 2^26: the inverse's spectra (a bin is at most the output's peak) */
static int32_t hwf_a[136] __attribute__((aligned(32)));
static int32_t hwf_b[136] __attribute__((aligned(32)));
static volatile uint32_t hwf_ctx[4] __attribute__((aligned(32)));
static volatile uint8_t hwf_state;                     /* 0 not checked, 1 in use, 2 check failed, 3 timed out (off) */
static volatile uint32_t hwf_jobs, hwf_maxt;            /* jobs run, the longest (ticks) */

static int32_t hwf_i(float v, float s)                 /* float to the unit's integer, clamped to +-2^30 */
{
    float t = v * s;
    if (t > 1073741824.0f) t = 1073741824.0f; else if (t < -1073741824.0f) t = -1073741824.0f;
    return (int32_t)(t + (t >= 0.0f ? 0.5f : -0.5f));   /* rounded */
}
static int hwf_wait(void);
static int hwf_jobio(uint32_t cfg, const int32_t *in, int32_t *out)
{
    hwf_ctx[0] = cfg; hwf_ctx[1] = (uint32_t)(uintptr_t)in; hwf_ctx[2] = (uint32_t)(uintptr_t)out; hwf_ctx[3] = 0;
    __asm__ volatile("csync" ::: "memory");
    HWF_CON = 0; HWF_CON |= 0x100u;
    HWF_CADR = (uint32_t)(uintptr_t)hwf_ctx;
    HWF_CON = 0x101u;
    return hwf_wait();
}
static int hwf_job(uint32_t cfg) { return hwf_jobio(cfg, hwf_a, hwf_b); }
static int hwf_wait(void)                              /* the started job's end, bounded */
{
    const uint32_t t0 = fm1_ticks();
    for (;;) {
        const uint32_t t = fm1_ticks() - t0;
        if (HWF_CON & 0x80u) { if (t > hwf_maxt) hwf_maxt = t; break; }
        if (t > HWF_TMO) {                             /* off for good: unhook first, so the engine takes the C path */
            px_hw_cab128 = 0; px_hw_rfft128 = 0; px_hw_irfft128 = 0; hwf_state = 3;
            HWF_CON = 0x40u; HWF_CON = 0;
            return 1;
        }
    }
    HWF_CON |= 0x40u;
    __asm__ volatile("csync" ::: "memory");
    hwf_jobs++;
    return 0;
}
/* X[0 .. 64] of x[0 .. 127] */
static int hwf_rfft128(const float *x, float *xr, float *xi)
{
    for (int i = 0; i < 128; i++) hwf_a[i] = hwf_i(x[i], HWF_SIN);
    if (hwf_job(HWF_RF128)) return 1;
    const float k = 1.0f / HWF_SIN;
    for (int i = 0; i <= 64; i++) { xr[i] = (float)hwf_b[2 * i] * k; xi[i] = (float)hwf_b[2 * i + 1] * k; }
    return 0;
}
/* x = 128 x the inverse DFT of X[0 .. 64] (pa_irfft's scale) */
static int hwf_irfft128(const float *xr, const float *xi, float *x)
{
    for (int i = 0; i <= 64; i++) { hwf_a[2 * i] = hwf_i(xr[i], HWF_SSP); hwf_a[2 * i + 1] = hwf_i(xi[i], HWF_SSP); }
    if (hwf_job(HWF_RIF128)) return 1;
    const float k = 128.0f / HWF_SSP;
    for (int i = 0; i < 128; i++) x[i] = (float)hwf_b[i] * k;
    return 0;
}
/* ---- the whole cab block on the unit (px_hw_cab128): integer from the FFT to the inverse FFT ----
 * The ring keeps the last HWC_K input spectra (the FFT's integer output, 2^19 x the DFT) twice over, so the newest HWC_K
 * are always contiguous from slot hwc_xk; one vector job (complex multiply-accumulate, 32-bit, the SDK's
 * vector_complex_mac32: z += y * x / 2^q, nloop = HWC_K partitions of 65 bins, x and y stepping a partition, z still) sums
 * them against the IR's spectra (2^30 x pa_ir_init's, which are 1/128 of the DFT), into the inverse's input at 2^26
 * (q = 19 + 30 - 26 = 23). Only the second half of the inverse's output is converted back (overlap-save). */
#define HWC_K 8
#define HWC_W 136                                      /* words a spectrum (130, rounded up to 32 bytes) */
#define HWC_SH 1073741824.0f                           /* 2^30: the IR's spectra */
#define HWC_Q 23u
#define HWC_NL 66u                                     /* bins a vector loop: 65, rounded up to even (an odd length leaves the
                                                         * last imaginary part unwritten, measured); bin 65 is the zero padding */
#define HWV_CMAC 0x8A82u                               /* VEC_MAC32 | z, y, x 32-bit | complex multiply */
/* 0.19.3: the vector unit's inputs (the ring of spectra and the IR's) sit in the data-cache ways used as RAM (app.ld .cram, 13 KB of 28 KB,
 * as the handbook always intended), 13 KB off the main RAM. Only valid when pxc_init succeeded: hwfft_check leaves the vector path off otherwise. */
static int32_t hwc_x[2 * HWC_K][HWC_W] __attribute__((aligned(32), section(".cram.hwc_x")));
static int32_t hwc_h[HWC_K][HWC_W] __attribute__((aligned(32), section(".cram.hwc_h")));
static int32_t hwc_y[HWC_W] __attribute__((aligned(32)));
static volatile uint32_t hwv_ctx[8] __attribute__((aligned(32)));
static int hwc_xk;
static int hwv_cmac(const int32_t *x, const int32_t *y, int32_t *z, uint32_t nlen, uint32_t nloop, uint32_t xs, uint32_t ys, uint32_t zs, uint32_t q)
{
    hwv_ctx[0] = HWV_CMAC; hwv_ctx[1] = (uint32_t)(uintptr_t)x; hwv_ctx[2] = (uint32_t)(uintptr_t)y; hwv_ctx[3] = (uint32_t)(uintptr_t)z;
    hwv_ctx[4] = (q << 24) | (nloop << 12) | nlen; hwv_ctx[5] = (zs << 20) | (ys << 10) | xs; hwv_ctx[6] = 0; hwv_ctx[7] = 0;
    __asm__ volatile("csync" ::: "memory");
    HWF_CON = 0; HWF_CON |= 0x100u;
    *(volatile uint32_t *)0x01EE0408u = 0;             /* CONST */
    HWF_CADR = (uint32_t)(uintptr_t)hwv_ctx;
    HWF_CON = 0x149u;                                  /* one context, vector, start */
    return hwf_wait();
}
static int hwc_load(const float *hr, const float *hi, int k)
{
    if (k != HWC_K) return 1;
    for (int p = 0; p < HWC_K; p++) {
        for (int i = 0; i <= 64; i++) { hwc_h[p][2 * i] = hwf_i(hr[p * 65 + i], HWC_SH); hwc_h[p][2 * i + 1] = hwf_i(hi[p * 65 + i], HWC_SH); }
        for (int i = 130; i < HWC_W; i++) hwc_h[p][i] = 0;
    }
    for (int s = 0; s < 2 * HWC_K; s++) for (int i = 0; i < HWC_W; i++) hwc_x[s][i] = 0;
    hwc_xk = 0;
    return 0;
}
#ifdef HWC_PROF                                        /* 0.18.0 (RANKED-UPDATES 29): a diagnostic build times each stage of hwc_block (ticks, summed over hwc_pn blocks; the editor's PING profile) */
static uint32_t hwc_pt[6], hwc_pn, hwc_pmax, hwc_pt0;
#define HWP_START() do { hwc_pt0 = fm1_ticks(); } while (0)
#define HWP(i) do { const uint32_t t_ = fm1_ticks(); hwc_pt[i] += t_ - hwc_pt0; hwc_pt0 = t_; } while (0)
#define HWP_END(t0) do { const uint32_t d_ = fm1_ticks() - (t0); hwc_pn++; if (d_ > hwc_pmax) hwc_pmax = d_; } while (0)
static void hwc_prof_reset(void) { for (int i = 0; i < 6; i++) hwc_pt[i] = 0; hwc_pn = hwc_pmax = 0; }
#else
#define HWP_START() do { } while (0)
#define HWP(i) do { } while (0)
#define HWP_END(t0) do { } while (0)
#endif
static int hwc_block(const float *in, float *out)
{
#ifdef HWC_PROF
    const uint32_t hwp_t0 = fm1_ticks();
#endif
    HWP_START();
    hwc_xk = hwc_xk ? hwc_xk - 1 : HWC_K - 1;
    for (int i = 0; i < 128; i++) hwf_a[i] = hwf_i(in[i], HWF_SIN);
    HWP(0);                                            /* float to the unit's integers */
    int32_t *xs = hwc_x[hwc_xk];
    if (hwf_jobio(HWF_RF128, hwf_a, xs)) return 1;
    HWP(1);                                            /* the forward real FFT job, with its wait */
    int32_t *xd = hwc_x[hwc_xk + HWC_K];
    for (int i = 0; i < 130; i++) xd[i] = xs[i];
    for (int i = 0; i < 130; i++) hwc_y[i] = 0;
    HWP(2);                                            /* the ring's second copy and the accumulator's clearing */
    if (hwv_cmac(xs, &hwc_h[0][0], hwc_y, HWC_NL, HWC_K, HWC_W * 4u, HWC_W * 4u, 0u, HWC_Q)) return 1;
    HWP(3);                                            /* the vector multiply-accumulate */
    if (hwf_jobio(HWF_RIF128, hwc_y, hwf_b)) return 1;
    HWP(4);                                            /* the inverse job */
    const float k = 128.0f / HWF_SSP;
    for (int i = 0; i < 64; i++) out[i] = (float)hwf_b[64 + i] * k;
    HWP(5);                                            /* back to float */
#ifdef HWC_PROF
    HWP_END(hwp_t0);
#endif
    return 0;
}
/* the vector job's check: x[s][i] = ((s + 1) * 100 + i) << 20, y[p][i] = ((i % 5) - 2 + p) << 16 (products up to about
 * 2^48, as the cab's), 8 loops of 66 bins (HWC_NL), q = 23, against the sum and a hash of the 130 results computed exactly off the
 * pedal (BigInt: each product shifted at q, rounding down, summed, 32-bit wrap). Measured from the host (editor DIAG 1):
 * the unit is exact to products of 2^54 over 8 loops, shifts rounding down, and wraps (does not saturate) at 32 bits.
 * Not checked against 64-bit C on the pedal: that reference disagreed where the unit was exact. Returns 0 if both match,
 * 1 if not, -1 on a timeout. */
#define HWC_CHK_SUM  0x9D2C0000u
#define HWC_CHK_HASH 0x9D030000u
static uint8_t hwc_trunc = 1;                          /* the unit rounds down at q (measured) */
static uint32_t hwc_sum, hwc_hash;
static int32_t hwc_check(uint32_t seed)
{
    (void)seed;
    for (int s = 0; s < HWC_K; s++) for (int i = 0; i < HWC_W; i++) hwc_x[s][i] = (int32_t)((uint32_t)((s + 1) * 100 + i) << 20);
    for (int p = 0; p < HWC_K; p++) for (int i = 0; i < HWC_W; i++) hwc_h[p][i] = (int32_t)((uint32_t)((i % 5) - 2 + p) << 16);
    for (int i = 0; i < HWC_W; i++) hwc_y[i] = 0;
    if (hwv_cmac(hwc_x[0], &hwc_h[0][0], hwc_y, HWC_NL, HWC_K, HWC_W * 4u, HWC_W * 4u, 0u, HWC_Q)) return -1;
    uint32_t sum = 0, hash = 0;
    for (int i = 0; i < 130; i++) { sum += (uint32_t)hwc_y[i]; hash = hash * 31u + (uint32_t)hwc_y[i]; }
    hwc_sum = sum; hwc_hash = hash;
    return sum == HWC_CHK_SUM && hash == HWC_CHK_HASH ? 0 : 1;
}
static int32_t hwc_diff = -2;
/* research (editor DIAG 1): one vector job with con / config0 / config1 as given, on x[s][i] = (s + 1) * 100 + i,
 * y[p][i] = (i % 5) - 2 + p, shifted left sx and sy bits; z = 0, or 1000 + i when zi. Returns the job's result (0 done). */
static uint32_t hwf_u7(const uint8_t *a) { return (uint32_t)a[0] | (uint32_t)a[1] << 7 | (uint32_t)a[2] << 14 | (uint32_t)a[3] << 21 | (uint32_t)a[4] << 28; }
static void hwf_putw(uint32_t v);
static int hwv_try(uint32_t con, uint32_t c0, uint32_t c1, uint32_t zi, uint32_t sx, uint32_t sy)
{
    if (px_hw_cab128) return 2;                        /* the cab uses the unit: not now */
    for (int s = 0; s < 2 * HWC_K; s++) for (int i = 0; i < HWC_W; i++) hwc_x[s][i] = (int32_t)((uint32_t)((s + 1) * 100 + i) << sx);
    for (int p = 0; p < HWC_K; p++) for (int i = 0; i < HWC_W; i++) hwc_h[p][i] = (int32_t)((uint32_t)((i % 5) - 2 + p) << sy);
    for (int i = 0; i < HWC_W; i++) hwc_y[i] = zi ? 1000 + i : 0;
    hwv_ctx[0] = con; hwv_ctx[1] = (uint32_t)(uintptr_t)hwc_x[0]; hwv_ctx[2] = (uint32_t)(uintptr_t)hwc_h[0]; hwv_ctx[3] = (uint32_t)(uintptr_t)hwc_y;
    hwv_ctx[4] = c0; hwv_ctx[5] = c1; hwv_ctx[6] = 0; hwv_ctx[7] = 0;
    __asm__ volatile("csync" ::: "memory");
    HWF_CON = 0; HWF_CON |= 0x100u;
    *(volatile uint32_t *)0x01EE0408u = 0;
    HWF_CADR = (uint32_t)(uintptr_t)hwv_ctx;
    HWF_CON = 0x149u;
    return hwf_wait();
}                          /* the vector check's largest difference (-1 timeout, -2 not run) */

/* the start-up check: 8 random blocks at -6 dBFS and one at -40 dBFS against a float DFT, forward then back. Turns the unit
 * on (the engine's hooks) only if every value is within 1e-4 of the largest (the quiet block: of a -6 dBFS block's). Run once, from the main loop, with the audio
 * running (the boot is too early for the unit). */
/* 0.18.0 (RANKED-UPDATES 12): the check's six float tables (2,568 bytes) share the cab's spectrum ring hwc_x (8,704 bytes), which nothing uses until the check has ended:
 * the check runs once; the cab's hooks are set after its last use of them; hwc_check, the next user of hwc_x, runs after it. They are the CPU's own arrays (the unit's
 * buffers are hwf_a and hwf_b), so a job that timed out cannot write into them. may_alias: the same memory is read as int32_t elsewhere. */
typedef float __attribute__((may_alias)) hwf_f;
#define HWF_SCR(off) ((hwf_f *)((char *)hwc_x + (off)))
#define hwf_tc HWF_SCR(0)                              /* 128 floats */
#define hwf_ts HWF_SCR(512)                            /* 128 */
#define hwf_x  HWF_SCR(1024)                           /* 128 */
#define hwf_xr HWF_SCR(1536)                           /* 65 (260 bytes, 272 given) */
#define hwf_xi HWF_SCR(1808)                           /* 65 */
#define hwf_y  HWF_SCR(2080)                           /* 128: ends at 2,592 of 8,704 */
_Static_assert(sizeof hwc_x >= 2592, "the FFT check's scratch does not fit in hwc_x");
static float hwf_err, hwf_err_q;                       /* the check's worst error, the loud blocks (relative to their peak) and
                                                         * the -40 dBFS block (relative to full scale: the converter's floor) */
static void hwfft_check(void)
{
    if (hwf_state) return;
    for (int i = 0; i < 128; i++) { hwf_tc[i] = cosf(6.2831853f * (float)i / 128.0f); hwf_ts[i] = sinf(6.2831853f * (float)i / 128.0f); }
    uint32_t r = 12345u;
    float worst = 0.0f, worst_q = 0.0f;
    for (int pass = 0; pass < 9; pass++) {
        const float amp = pass < 8 ? 0.5f : 0.01f;
        float pk = 0.0f;
        for (int i = 0; i < 128; i++) { r = r * 1664525u + 1013904223u; hwf_x[i] = amp * ((float)(int32_t)r * (1.0f / 2147483648.0f)); }
        if (hwf_rfft128(hwf_x, hwf_xr, hwf_xi)) { hwf_state = 3; return; }
        float e = 0.0f;
        for (int k = 0; k <= 64; k++) {
            float re = 0.0f, im = 0.0f;
            for (int j = 0; j < 128; j++) { const int t = (j * k) & 127; re += hwf_x[j] * hwf_tc[t]; im -= hwf_x[j] * hwf_ts[t]; }
            const float a = fabsf(re), b = fabsf(im);
            if (a > pk) pk = a; if (b > pk) pk = b;
            const float dr = fabsf(hwf_xr[k] - re), di = fabsf(hwf_xi[k] - im);
            if (dr > e) e = dr; if (di > e) e = di;
        }
        if (!(pk > 0.0f)) { hwf_state = 2; return; }
        const float ref = pass < 8 ? pk : 128.0f * 0.5f;   /* the quiet block: against a -6 dBFS block's bins */
        e /= ref;
        if (pass < 8) { if (e > worst) worst = e; } else if (e > worst_q) worst_q = e;
        for (int k = 0; k <= 64; k++) { hwf_xr[k] *= 1.0f / 128.0f; hwf_xi[k] *= 1.0f / 128.0f; }   /* as the cab sends it */
        if (hwf_irfft128(hwf_xr, hwf_xi, hwf_y)) { hwf_state = 3; return; }
        float e2 = 0.0f, p2 = 0.0f;
        for (int i = 0; i < 128; i++) {
            const float want = hwf_x[i], d = fabsf(hwf_y[i] - want);
            if (d > e2) e2 = d; if (fabsf(want) > p2) p2 = fabsf(want);
        }
        e2 /= pass < 8 ? p2 : 0.5f;
        if (pass < 8) { if (e2 > worst) worst = e2; } else if (e2 > worst_q) worst_q = e2;
    }
    hwf_err = worst; hwf_err_q = worst_q;
    if (!(worst < 1e-4f) || !(worst_q < 1e-4f)) { hwf_state = 2; return; }
    hwf_state = 1;
    {   /* the vector unit: exact on the known pattern, the whole block runs on the unit, else only the FFTs */
        hwc_diff = pxc_status == PXC_READY ? hwc_check(0u) : -3;   /* no cache RAM: the inputs have no memory, only the FFTs run on the unit */
        if (hwf_state != 1) return;                    /* timed out */
        if (hwc_diff == 0) { px_hw_cab_load = hwc_load; px_hw_cab128 = hwc_block; }
    }
    px_hw_irfft128 = hwf_irfft128;                     /* the inverse first: a block never runs a hardware forward with a C inverse half set */
    px_hw_rfft128 = hwf_rfft128;
}
