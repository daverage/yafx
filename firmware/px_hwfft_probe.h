/* SPDX-License-Identifier: GPL-3.0-only
 * A diagnostic build only (OP_HWFFT_PROBE): the editor protocol's DIAG (23) drives the chip's FFT block at 0x1EE0400 from
 * the host, to learn its FFT mode (the job protocol from JieLi's SDK, Apache-2.0: cpu/br28/hw_fft.c's hw_fft_wrap; a job
 * is three words, [config, in, out], CADR points at it). Not in a release.
 *   DIAG 1 off(2) cnt(1) w0..: write cnt 32-bit words (5 x 7 bits each) at word off of the input buffer
 *   DIAG 2 off(2) cnt(1): read cnt words of the output buffer (5 x 7 bits each; cnt <= 190)
 *   DIAG 3 cfg(5) con(5) reps(1): run the job reps times (output cleared first): reply ticks (24 MHz) for all, CON after, timed out
 *   DIAG 4 off(2) cnt(1): read the input buffer (as 2)
 *   DIAG 5: reboot (a wedged FFT unit only clears on a reset)
 *   DIAG 6: CON and CADR now (reply 0, CON, CADR)
 *   DIAG 7: the boot test's results (hwf_boot: 2 stages x 3 jobs x {timed out, non-zero outputs, out[2], ticks})
 *   DIAG 3 takes an optional byte 12 of flags: 1 = interrupts off around the job (as the SDK's FFT_ENTER_CRITICAL),
 *     2 = csync before the start and after done (as px_nam.c's pxn_vdot did), 4 = leave the output buffer as it is,
 *     8 = SDK start (CON = 0; CON |= 0x100; CADR; CON = 0x101: hw_fft_wrap) instead of clear-then-start */
#pragma once
#define HWF_CON  (*(volatile uint32_t *)0x01EE0400u)
#define HWF_CADR (*(volatile uint32_t *)0x01EE0404u)
#define HWF_W 2560u
static int32_t hwf_in[HWF_W] __attribute__((aligned(16)));
static int32_t hwf_out[HWF_W] __attribute__((aligned(16)));
static volatile uint32_t hwf_job[4] __attribute__((aligned(32)));   /* {con, iadr, oadr, 0} (hwmath_diag.h hwd_ctx_t) */
/* boot test: r64 fwd, r128 fwd, r128 inverse of that, on a sine; stage 0 before pxc_init, 1 after it (before CPU1) */
static uint32_t hwf_bres[24];
static void hwf_boot(uint32_t stage)
{
    static const uint32_t cfg[3] = { 0x30400612u, 0x30800622u, 0x40800606u };
    static const uint32_t nin[3] = { 64u, 128u, 130u }, nout[3] = { 66u, 130u, 128u };
    for (uint32_t j = 0; j < 3u; j++) {
        if (j < 2u) for (uint32_t i = 0; i < 160u; i++) hwf_in[i] = i < nin[j] ? (int32_t)(100000.0f * sinf(6.2831853f * 5.0f * (float)i / (float)nin[j])) : 0;
        else for (uint32_t i = 0; i < 160u; i++) hwf_in[i] = i < nin[j] ? hwf_out[i] : 0;
        for (uint32_t i = 0; i < 160u; i++) hwf_out[i] = 0;
        hwf_job[0] = cfg[j]; hwf_job[1] = (uint32_t)(uintptr_t)hwf_in; hwf_job[2] = (uint32_t)(uintptr_t)hwf_out; hwf_job[3] = 0;
        HWF_CON = 0x40u; HWF_CON = 0;
        HWF_CADR = (uint32_t)(uintptr_t)hwf_job;
        const uint32_t t0 = fm1_ticks(); uint32_t t1, to = 0;
        HWF_CON = 0x101u;
        for (;;) { t1 = fm1_ticks(); if (HWF_CON & 0x80u) break; if (t1 - t0 > 24000u * 40u) { HWF_CON = 0x40u; HWF_CON = 0; to = 1; break; } }
        if (!to) HWF_CON |= 0x40u;
        uint32_t nz = 0; for (uint32_t i = 0; i < nout[j]; i++) nz += hwf_out[i] != 0;
        uint32_t *r = hwf_bres + 12u * stage + 4u * j; r[0] = to; r[1] = nz; r[2] = (uint32_t)hwf_out[2]; r[3] = t1 - t0;
        if (to) return;
    }
}
static uint32_t hwf_u32(const uint8_t *a) { return (uint32_t)a[0] | (uint32_t)a[1] << 7 | (uint32_t)a[2] << 14 | (uint32_t)a[3] << 21 | (uint32_t)a[4] << 28; }
static void hwf_put(uint32_t v) { ed_b(v); ed_b(v >> 7); ed_b(v >> 14); ed_b(v >> 21); ed_b(v >> 28); }
static void ed_hwfft(const uint8_t *a, uint32_t n)
{
    if (n < 1u) return;
    ed_b(a[0]);
    if ((a[0] == 1u || a[0] == 2u || a[0] == 4u) && n >= 4u) {
        const uint32_t off = (uint32_t)a[1] | (uint32_t)a[2] << 7, cnt = a[3];
        if (off + cnt > HWF_W) { ed_b(1); return; }
        ed_b(0);
        if (a[0] == 1u) { for (uint32_t i = 0; i < cnt && 4u + 5u * i + 5u <= n; i++) hwf_in[off + i] = (int32_t)hwf_u32(a + 4u + 5u * i); }
        else { const int32_t *b = a[0] == 2u ? hwf_out : hwf_in; for (uint32_t i = 0; i < cnt && i < 190u; i++) hwf_put((uint32_t)b[off + i]); }
        return;
    }
    if (a[0] == 3u && n >= 12u) {
        const uint32_t cfg = hwf_u32(a + 1), con = hwf_u32(a + 6), reps = a[11] ? a[11] : 1u, cli = n >= 13u ? a[12] : 0u;
        if (!(cli & 4u)) for (uint32_t i = 0; i < HWF_W; i++) hwf_out[i] = 0;
        hwf_job[0] = cfg; hwf_job[1] = (uint32_t)(uintptr_t)hwf_in; hwf_job[2] = (uint32_t)(uintptr_t)hwf_out; hwf_job[3] = 0;
        uint32_t to = 0, t = 0; const uint32_t con0 = HWF_CON;
        for (uint32_t r = 0; r < reps && !to; r++) {
            if (cli & 1u) fm1_irq_off();
            if (cli & 2u) __asm__ volatile("csync" ::: "memory");
            const uint32_t t0 = fm1_ticks();
            if (cli & 8u) { HWF_CON = 0; HWF_CON |= 0x100u; }
            else { HWF_CON = 0x40u; HWF_CON = 0; }     /* clear a stale done flag first (CON = 0 alone leaves it set) */
            HWF_CADR = (uint32_t)(uintptr_t)hwf_job;
            HWF_CON = con;                              /* (nb << 8) | 1 */
            uint32_t t1;
            for (;;) { t1 = fm1_ticks(); if (HWF_CON & 0x80u) break; if (t1 - t0 > 24000u * 40u) { HWF_CON = 0x40u; HWF_CON = 0; to = 1; break; } }
            t += t1 - t0;
            if (!to) HWF_CON |= 0x40u;
            if (cli & 2u) __asm__ volatile("csync" ::: "memory");
            if (cli & 1u) fm1_irq_on();
        }
        ed_b(0); hwf_put(t); hwf_put(HWF_CON); ed_b(to); hwf_put(con0);
        return;
    }
    if (a[0] == 5u) { fm1_reboot(); return; }
    if (a[0] == 7u) { ed_b(0); for (uint32_t i = 0; i < 24u; i++) hwf_put(hwf_bres[i]); return; }
    if (a[0] == 6u) { ed_b(0); hwf_put(HWF_CON); hwf_put(HWF_CADR); return; }
    ed_b(2);
}
