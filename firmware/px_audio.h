/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket X — the REAL sound: guitar -> DSP engine (engine/px_dsp.c) -> output, set by the UI.
 *
 * Pocket X audio chain (found with test builds v10..v14, see docs/AUDIO-SDK.md):
 *   I2S ALNK0, group IIS_PORTA, JieLi master, MCLK=PA4 SCLK=PA5 LRCK=PA6, 44.1 kHz, 24-bit stereo (v26)
 *   24-bit like the official firmware (PocketX_016: "24-bit" bit of each channel in ALNK CON1): in 24-bit mode
 *   the DMA stores one sample per 32-bit word, right-aligned (bit 23 = sign); LEN counts words, so
 *   sr_points = 2 x A_FR to keep 128 stereo frames per block. In 16-bit, the input quantisation noise,
 *   multiplied by the amp gain, was heard as a constant hiss.
 *   guitar INPUT = DAT1 (PA8)    OUTPUT = DAT0 (PA7) -> DAC "344C" -> SGM8905 amp -> OUT + headphones
 *   amp ENABLE = PA9 at 3.3 V
 * I2S driver: the one from the official JieLi SDK (sdk/iis.bc, Apache-2.0), compiled from its bitcode.
 *
 * Processing runs in the I2S interrupt (block of 128 frames = 2.9 ms), in float on the hardware
 * FPU (-mcpu=r3 -mfprev1). Safeguard (v75: in stages): if the DSP takes more than 85 % of the time for 4 blocks in a
 * row, the heaviest block is switched off (px_engine_shed: a fade, the preset unchanged, up to 3 blocks, one every ~35 ms);
 * only if it is still over for 8 blocks in a row (or there is no block left to shed) we switch to BYPASS (direct guitar)
 * instead of locking up the pedal. The UI shows the load, and SHED while a block is off for it.
 */
#pragma once
#include <stdint.h>
#include <math.h>
#include "px_dsp.h"
/* WP7 (docs/research/WP7-AUDIO-SCHEDULING.md): the I/O and DSP quantum. 64 = the default since the WP8 freeze: a service every
 * 1.45 ms, the engine's own 64-frame call per service, digital latency 2 x 64 frames instead of 2 x 128. 128 = the pre-WP8 release (a service every 2.9 ms). Everything counted in blocks keeps its time (A_QX). */
#ifndef OP_IOQ
#define OP_IOQ 64
#endif
#if OP_IOQ != 128 && OP_IOQ != 64
#error "OP_IOQ must be 64 (the default) or 128 (the pre-WP8 release)"
#endif
#define A_QX (128u / OP_IOQ)                                   /* blocks per 128 frames: 1 or 2 */
#include "px_shed.h"

/* ===================== JieLi I2S driver API (SDK iis.h) ===================== */
struct iis_platform_data {
    uint8_t channel_in, channel_out, port_sel, data_width, mclk_output, slave_mode,
            update_edge, f32e, keep_alive, sel, width_16_to_24;
    uint16_t dump_points_num, sr_points;
};
int  iis_open(struct iis_platform_data *pd, uint8_t index);
int  iis_set_sample_rate(int sample_rate, uint8_t index);
void iis_channel_on(uint8_t channel, uint8_t index);
void iis_set_enc_data_handler(void *priv, void (*cb)(void *, uint8_t *, int, uint8_t), uint8_t index);
void iis_set_dec_data_handler(void *priv, void (*cb)(void *, uint8_t *, int, uint8_t), uint8_t index);
void iis_irq_handler(uint8_t index);
#define IIS_PORTA 0

/* ===================== functions provided to the driver (and the engine) ===================== */
const uint8_t log_tag_const_d_AUDIO_IIS = 0, log_tag_const_e_AUDIO_IIS = 0, log_tag_const_i_AUDIO_IIS = 0;
const uint32_t config_asser = 0;
void log_print(int lvl, const char *tag, const char *fmt, ...) { (void)lvl; (void)tag; (void)fmt; }
int  printf(const char *fmt, ...) { (void)fmt; return 0; }
void *os_current_task_rom(void) { return 0; }
void cpu_assert_debug(void) { }
void P33_SYSTEM_RESET(void) { for (;;) ; }

static uint8_t jl_heap[4096] __attribute__((aligned(8)));   /* iis_open: 2 channels x 8 x sr_points (256) */
void *malloc(unsigned n) { return (n <= sizeof jl_heap) ? jl_heap : 0; }   /* single block: iis_open */
void free(void *p) { (void)p; }
/* memset / memcpy: felucca-bsp libc.c (included by openpocket.c) */

static volatile uint32_t *jl_preg(uint32_t gpio, uint32_t off)
{
    uint32_t port = gpio >> 4;
    if (port == 3u || port > 7u) return 0;             /* no port D (flash) */
    if (port == 2u && (gpio & 15u) == 7u) return 0;    /* PC7 = display */
    return (volatile uint32_t *)(0x50000u + port * 0x40u + off);
}
static void jl_rmw(uint32_t g, uint32_t off, int on)
{
    volatile uint32_t *r = jl_preg(g, off);
    if (!r) return;
    if (on) *r |= 1u << (g & 15u); else *r &= ~(1u << (g & 15u));
}
int gpio_direction_input(uint32_t g)         { jl_rmw(g, 0x08, 1); return 0; }
int gpio_direction_output(uint32_t g, int v) { jl_rmw(g, 0x00, v); jl_rmw(g, 0x08, 0); return 0; }
int gpio_set_die(uint32_t g, int on)         { jl_rmw(g, 0x0C, on); return 0; }
int gpio_set_pull_up(uint32_t g, int on)     { jl_rmw(g, 0x10, on); return 0; }
int gpio_set_pull_down(uint32_t g, int on)   { jl_rmw(g, 0x14, on); return 0; }

/* ===================== engine + interrupt-time processing ===================== */
#define PX_U_(x) x##u
#define PX_U(x) PX_U_(x)
#define A_FR     PX_U(OP_IOQ)                          /* frames per I2S block (OP_IOQ: 64u by default, 128u before WP8; a plain constant, the preprocessor reads it too) */
#define A_BUDGET (A_FR * 1000000u / 44100u * FM1_TICKS_PER_US)   /* ticks available per block (~2.9 ms) */
#define G_AMP_EN 9u                                    /* PA9: SGM8905 amp enable */

static px_engine g_eng __attribute__((section(".pool"), aligned(8)));   /* ~250 KB: "POOL" RAM region */
static float a_in[A_FR], a_out[A_FR];
static int32_t a_res[A_FR];                            /* output, 24-bit right-aligned */
static volatile float a_lvl[2];                        /* input L / R: mean square, in 24-bit steps */
/* input level in dB below full scale (dBFS), rounded; -199 = digital silence */
static int a_level_db(int ch)
{
    float m = a_lvl[ch & 1] * (1.0f / (8388608.0f * 8388608.0f));
    if (m < 1e-20f) return -199;
    return (int)(4.3429448f * logf(m) - 0.5f);         /* 10 log10 */
}
static volatile float a_gain = 0.64f;                  /* MASTER volume (knob), applied at the output */
static volatile uint32_t a_load, a_peak, a_blocks;     /* DSP load in % */
/* v40.4: the smoothed loads' sums (the load x 8). Smoothed in whole per cent, (load * 7 + pct) / 8 rounded down at every
 * block: a load reached from below stopped up to 7 short (79 % read 73), one reached from above read right */
static uint32_t a_lds;
/* v37: what can be heard as a crackle. a_xrun: blocks that took longer than their 2.9 ms (the output then repeats or
 * misses part of a block), a_xrun_at the block of the last one; a_clip: blocks whose output reached the soft clipper's
 * knee (0.8 of full scale; it used to be a hard clip at full scale) */
static volatile uint32_t a_xrun, a_xrun_at, a_clip, a_peak_all;
static volatile uint8_t a_bypass, a_hold;   /* a_hold: DSP held off (boot, safe mode) */
/* v75: load shedding (px_shed.h). a_shed: the blocks switched off for the load now (bit b; px_engine.shed); a_sh: the judge's state (its total: how many
 * times since boot); a_unshed: the main loop asks for them back (applied at the next block) */
static volatile uint16_t a_shed;
static px_shed_t a_sh;
/* the level the gate hears, for the web editor's bar under THRESH: the highest since the editor last asked (it reads and clears it: a block's value lost
 * between the two does not matter), and whether the gate is open (2: no gate runs) */
#include "px_gate_meter.h"
static volatile float a_gm;
static volatile uint8_t a_gmo = 2;
static volatile uint8_t a_unshed;
/* v75: the global settings (px_global_t): a copy for the audio side, applied at the start of its next block (a_commit) */
static px_global_t a_gl;
static volatile uint8_t a_gpend;
static volatile uint32_t a_gseq;                       /* 0.18.x: odd while the main loop writes a_gl: the audio side takes a whole copy or waits for the next block */
static volatile uint8_t a_upm;                      /* the paths the footswitches have muted (ui_pmute: bit 0 A, bit 1 B) */
static volatile uint8_t a_ubyp;                     /* v48: BYPASS chosen on a footswitch (ui.h): the dry guitar, DSP off */
static volatile uint8_t a_mute;                      /* output zeros (a flash write is coming) */
static volatile uint8_t a_tmute;                     /* v36: tuner open: the output fades to silence (5 ms) */
static float a_mg = 1.0f;
/* v38: changes without clicks. A change of type or order fades the output out (a_xft 0), is applied, and fades
 * it back in (~6 ms each way). Knob changes and blocks on / off are handed to the audio side (a_kp, a_kpend) and applied
 * at the start of its next block, where they glide and fade (px_engine_knobs): the interrupt is never held off for them. */
static volatile float a_xf = 1.0f;                     /* the change fade's gain now */
/* v40.3: the last full change, for PING (ticks): the last change seen (any), the full one's, the engine's set (how
 * long), the sound back (the end of the fade-in, written by the audio side) */
static volatile uint32_t a_sw0, a_swc, a_swset, a_sw1;
static volatile uint8_t a_swin;                        /* 1 from a full change until its fade-in ends */
static float a_gv = 0.64f;                             /* the volume as it glides */
static volatile uint8_t a_xft = 1;                     /* where the change fade goes: 1 sound, 0 silence */
static px_preset_t a_kp;
static volatile uint8_t a_kpend;
static uint8_t a_full;                                 /* the next apply must be a full one (a user model rewritten) */
static void a_commit(void)
{
    if (a_gpend) {                                     /* v75: the global settings (0.18.x: one whole struct, never a half-written one: a write that
                                                          * this interrupt cut into leaves the flag set and the next block takes it; no lock, no wait) */
        const uint32_t q = a_gseq;
        if (!(q & 1u)) {
            const px_global_t t = a_gl;
            __asm__ volatile("" ::: "memory");
            if (q == a_gseq) { px_engine_globals(&g_eng, &t); a_gpend = 0; }
        }
    }
    if (a_unshed) { px_engine_unshed(&g_eng); a_unshed = 0; px_shed_reset(&a_sh); }   /* v75: the blocks shed for the load come back */
    if (a_kpend) { px_engine_knobs(&g_eng, &a_kp); a_kpend = 0; }
}
/* v38: where the time goes, per block, over the last second: % of an audio block's time */
static uint16_t a_pf[PX_PF_N];                          /* (0.11.0: + the output and input stages, the I/O: PX_PF_*, in tenths of a %) */
static uint32_t a_pf_last[PX_PF_N];                    /* g_eng.pf as audio_prof last read it (0 after px_engine_init, which zeroes pf) */
static volatile uint8_t a_nan;                         /* engine output a NaN/Inf: needs a reset */
/* v42: USB audio (px_usb.h, docs/USB-AUDIO.md). While the USB AUDIO setting is on, each output block goes through
 * px_ua_block in a_send (CPU0, the I2S interrupt): the block to the computer, the computer's playback into the output.
 * a_uat: the ticks it took, part of CPU0's work in a block (0 while the setting is off: the loads are then as before) */
static volatile uint8_t a_ua;
static volatile uint8_t ua_reamp;                      /* v102 prototype: the playback is the input (px_uaudio.h), not stored */
#include "px_knee.h"                                   /* the output's soft knee (dsp_out and USB audio) */
static uint32_t a_uat;
static void px_ua_block(int32_t *d, uint32_t n);
static void px_ua_reamp_in(float *x);
static volatile uint32_t a_nan_count;
static int a_running;

/* DSP work for one block: a_in -> a_res (gain, clipping) + load measurement. Runs on the 2nd core (CPU1)
 * when available, otherwise on CPU0 in the interrupt. */
static void dsp_out(void);
static void dsp_load(uint32_t t0, uint32_t lim);
#define A_LOAD_LIMIT 85u                               /* dsp_load's limit: shedding, then the safety bypass, over this % (the diagnostics page shows it) */
static void dsp_block(void)
{
    uint32_t t0 = fm1_ticks();
    a_commit();
    const uint32_t te0 = fm1_ticks();                  /* 0.11.0: the work around the engine, pf[PX_PF_IO] */
    g_eng.rt_mute = a_upm;
    if (!a_bypass && !a_hold && !a_ubyp) {
        for (uint32_t o = 0; o < A_FR; o += PX_MAX_BLOCK)
            px_engine_process(&g_eng, a_in + o, a_out + o, PX_MAX_BLOCK);
    } else if (a_bypass && !a_hold && !a_ubyp) px_engine_bypass(&g_eng, a_in, a_out, A_FR);   /* the safety BYPASS: at the preset's level (the player's own is the guitar as it is) */
    else {
        for (uint32_t i = 0; i < A_FR; i++) a_out[i] = a_in[i];
    }
    const uint32_t te1 = fm1_ticks();
    dsp_out();
    g_eng.pf[PX_PF_IO] += (te0 - t0) + (fm1_ticks() - te1);
    dsp_load(t0, A_LOAD_LIMIT);
}
static void dsp_out(void)                              /* a_out -> a_res: safety net, mutes, volume */
{
    /* safety net: a NaN/Inf would poison the filters forever (silence). Output silence and
     * the main loop resets the engine (audio_poll). */
    for (uint32_t i = 0; i < A_FR; i++) {
        float v = a_out[i];
        if (v != v || v > 1.0e6f || v < -1.0e6f) { a_nan = 1; break; }
    }
    /* A stable block needs no mute or fade transformation. Handle active
     * transitions before applying the volume glide and output conversion. */
    const int zero = a_nan || a_mute;
    const float mtg = a_tmute ? 0.0f : 1.0f, xtg = a_xft ? 1.0f : 0.0f;
    float mg = a_mg, xf = a_xf;
    const int mramp = mg != mtg, mzero = !mramp && mtg == 0.0f;
    const int xramp = xf != xtg, xzero = !xramp && xtg == 0.0f;
    const float st = xtg > xf ? 1.0f / 256.0f : -1.0f / 256.0f;
    const float g = a_gain;                            /* v38: the volume glides there (~3 ms), no zipper */
    float gv = a_gv;
    int clip = 0;
    if (zero || mramp || mzero || xramp || xzero) {
        for (uint32_t i = 0; i < A_FR; i++) {
            float o = zero ? 0.0f : a_out[i];
            if (mramp) { mg += (mtg - mg) * 0.005f; o *= mg; }       /* tuner mute, with a short ramp both ways (no click) */
            else if (mzero) o = 0.0f;
            if (xramp) {                                   /* v38: the change fade, linear, 256 samples (5.8 ms) each way */
                xf += st;
                if (st > 0.0f ? xf > 1.0f : xf < 0.0f) xf = xtg;
                o *= xf;
            } else if (xzero) o = 0.0f;
            a_out[i] = o;                                  /* (px_uaudio.h sends this to the computer: after the mutes and the fade, before MASTER) */
        }
    }
    for (uint32_t i = 0; i < A_FR; i++) {
        const float o = a_out[i];
        /* the output: through the soft knee (px_knee) */
        gv += (g - gv) * 0.008f;
        const float v = o * gv;
        if ((v < 0.0f ? -v : v) > 0.8f) clip = 1;
        a_res[i] = (int32_t)(px_knee(v) * 8388607.0f);
    }
    if (mramp) { if (mtg > 0.5f ? mg > 0.999f : mg < 0.0005f) mg = mtg; a_mg = mg; }
    if (xramp) {
        a_xf = xf;
        if (xf == 1.0f && a_swin) { a_sw1 = fm1_ticks(); a_swin = 0; }
    }
    a_gv = gv;
    if (clip) a_clip++;
}
#if OP_IOQ != 128
static uint32_t a_pair_dt;                             /* WP7: the first call's ticks of a 128-frame pair, until the second comes */
static uint8_t a_pair_n;
#endif
#if DSP_CPU1 && OP_WP4_ERB
static uint8_t a_lw;                                   /* NAM: CPU1's worker runs (lw_job, below) */
static uint32_t lw_pct;                                /* CPU1's work with it, in % of a block */
#else
#define a_lw 0
#define lw_pct 0u
#endif
#include "px_timing.h"                                   /* RANKED-UPDATES 26: the block time's histogram */
static void dsp_load(uint32_t t0, uint32_t lim)        /* the block's load, the safety bypass (over lim % 8 blocks running) */
{
    const uint32_t dt = fm1_ticks() - t0;
    uint32_t pct = dt * 100u / A_BUDGET;
    pt_add(pct);
    a_lds += (a_lw && lw_pct > pct ? lw_pct : pct) - a_lds / (8u * A_QX);   /* (the busier core's) */
    a_load = a_lds / (8u * A_QX);
    if (pct > a_peak) a_peak = pct;
    if (pct > a_peak_all) a_peak_all = pct;
    if (pct >= 100u && !a_hold) {
        a_xrun++; a_xrun_at = a_blocks;
        if (!a_bypass && px_shed_late(&a_sh, &g_eng, a_load) == PX_SHED_DID) a_shed = g_eng.shed;   /* 0.19.1: a late call counts at once, not only in the pair's average */
    }
    a_shed = g_eng.shed;
    {
        int open = 0;
        const float l = a_bypass || a_hold || a_ubyp ? -1.0f : px_gate_level(&g_eng, &open);
        a_gmo = l < 0.0f ? 2u : (uint8_t)(open != 0);
        if (l > a_gm) a_gm = l;
    }
    if (!a_bypass && !a_hold) {
#if OP_IOQ != 128
        /* the safeguard judges what it always judged: 128 frames' load against 128 frames' time (two calls of 64), once per pair. Its counts (4 blocks, 8 blocks, the
         * grace) and its 85 % keep their meaning, and one heavy call beside a light one is not a block over the limit by itself; a call over its own interval is
         * counted as late (a_xrun) at once, as at 128 */
        if (!a_pair_n) { a_pair_dt = dt; a_pair_n = 1; }
        else {
            a_pair_n = 0;
            pct = (a_pair_dt + dt) * 100u / (2u * A_BUDGET);
#endif
            const int r = px_shed_judge(&a_sh, &g_eng, pct, lim);
            if (r == PX_SHED_DID || r == PX_SHED_BACK) a_shed = g_eng.shed;
            else if (r == PX_SHED_BYPASS) a_bypass = 1;
#if OP_IOQ != 128
        }
#endif
    }
#if OP_IOQ != 128
    else a_pair_n = 0;
#endif
    a_blocks++;
}

/* --- second core: block N goes to CPU1 at the end of IRQ N; IRQ N+1 collects the result before
 * sending it out. Same latency as before (processing already had to finish before the next block), but CPU0
 * is free between IRQs: display and UI never touch the audio again. Automatic fallback to CPU0
 * if the 2nd core rejects a job or misbehaves (FM1_CPU1_FALLBACK 1, Felucca's fm1_cpu1.h). */
static volatile uint8_t a_c1;                          /* 1 = DSP runs on the 2nd core */
static uint8_t a_job;                                  /* a block is in progress on CPU1 */
/* CPU1 runs the chain; CPU0 handles the interrupt. (v99: the wet lanes went with the delay and reverb; OpenPocket Synth: the NAM amp's
 * pipelined and layer-split two-core modes are gone.) */
#if DSP_CPU1
static void a_c1_off(void) { a_c1 = 0; }               /* one core from now on */
static void dsp_job(uint32_t arg) { (void)arg; dsp_block(); }
#endif
#if DSP_CPU1 && OP_WP4_ERB
/* NAM: CPU1 runs one worker (lw_job) for as long as the network is split by layers (engine/px_rig.h nam_pipe), or the chain's
 * end is handed over (engine/px_tail.h): the network's blocks CPU0 handed over, on through the interrupts, and between two of its layers whatever the engine hands to the second
 * core (the octaves' and synths' banks: wp4_fork). It returns when asked (lw_end), so a flash write or a full change finds
 * CPU1 in its own loop as before. */
static struct { volatile uint32_t req, check, arg, stop; void (*volatile fn)(uint32_t); } lw;            /* CPU0's words */
static struct { volatile uint32_t done, busy; } lw1 __attribute__((aligned(32)));                         /* CPU1's */
static uint32_t lw_b1, lw_n, lw_s0, lw_s1;             /* the split's figures (lw_after) */
static int32_t lw_d;                                   /* the last block: CPU1's work less CPU0's, ticks */
static void lw_poll(void)
{
    const uint32_t q = lw.req;
    if (q == lw1.done) return;
    fm1_cpu1_sync();
    void (*const fn)(uint32_t) = lw.fn;
    const uint32_t arg = lw.arg;
    if (lw.check != FM1_CPU1_CHECK(fn, arg, q)) return;   /* (a misread: read again) */
    fn(arg);
    fm1_cpu1_sync();
    lw1.done = q;
    fm1_cpu1_sync();
}
static void lw_job(uint32_t a)
{
    (void)a;
    for (;;) {
        const uint32_t t0 = fm1_ticks();
        fm1_cpu1_sync();
        if (lw.req != lw1.done) lw_poll();
        else if (px_tail_serve()) { }                  /* (before the stop: the chain's end handed over is always finished) */
        else if (lw.stop) return;
        else if (!px_nam_lp_serve()) { for (int k = 0; k < 16; k++) __asm__ volatile("nop"); continue; }
        lw1.busy += fm1_ticks() - t0;
    }
}
static void lw_lost(uint32_t why)                      /* it does not answer: one core, the network from silence */
{
    if (fm1_cpu1_on) fm1_cpu1_retire(fm1_cpu1_fault.count ? FM1_CPU1_FAULT : why);
    a_lw = 0;
    a_c1_off();
    px_nam_lp_recover();
    px_tail_recover();
}
static void lw_end(void)
{
    if (!a_lw) return;
    lw.stop = 1;
    fm1_cpu1_sync();
    if (fm1_cpu1_wait() < 0) { lw_lost(FM1_CPU1_LATE); return; }
    a_lw = 0;
    px_nam_lp_on = px_tail_on = 0;
}
static void lw_begin(void)
{
    if (a_lw) return;
    lw.stop = 0; lw.req = lw1.done;
    lw_b1 = lw1.busy; lw_n = lw_s0 = lw_s1 = 0;
    pxn_lp_poll = lw_poll;
    pxn_lp_clock(fm1_ticks, FM1_CPU1_TIMEOUT_US * FM1_TICKS_PER_US);
    if (fm1_cpu1_run(lw_job, 0)) a_lw = 1;
}
/* after a block (t: CPU0's ticks for it, its wait for the network taken out): every 8 blocks the layers move towards the
 * core with less to do. One layer moved takes its cost from one core and gives it to the other */
static void lw_after(uint32_t t)
{
    const uint32_t b = lw1.busy, d = b - lw_b1;
    lw_b1 = b;
    lw_d = (int32_t)(d - t);
    lw_s0 += t; lw_s1 += d;
    if (++lw_n < 8u) return;
    const int32_t c = (int32_t)(pxn_frame_ticks() * A_FR / 25u) * 8 + 1;
    int32_t diff = (int32_t)(lw_s1 - lw_s0), st = 0;
    if (diff > c || diff < -c) { st = diff / (2 * c); if (!st) st = diff > 0 ? 1 : -1; }
    if (st && px_nam_lp_on) pxn_lp_split(pxn_lp_split_now() + (int)st);
    lw_pct = lw_s1 / 8u * 100u / A_BUDGET;
    lw_n = lw_s0 = lw_s1 = 0;
}
#else
static inline void lw_end(void) { }
#endif
static void a_collect_job(void)                        /* collects the block in progress on CPU1 */
{
#if DSP_CPU1
    if (a_job) {
        a_job = 0;
        if (fm1_cpu1_wait() < 0) a_c1_off();           /* dropped: CPU0 takes over (this block is lost) */
    }
#endif
}

static void a_collect(void) { a_collect_job(); lw_end(); }   /* CPU1 idle: before a full change, a flash write, an update */
/* ---- tuner: the interrupt stores the input low-passed and decimated by 4 (11025 Hz); the main loop estimates the note (px_tuner.h, v75) ---- */
#define TN_MEM
#define TN_READY 1
#include "px_tuner.h"

/* v40.2: OP_TESTSIG 1 (measurements only, never a release): a synthetic guitar replaces the input, so the effects that
 * work only while something sounds (envelopes, pitch tracking, the synth's keys, tails) run as with a player: a note and
 * its fifth, sawtooth, plucked every 0.4 s at about -12 dBFS and decaying, the notes walking two octaves up and down */
#ifndef OP_TESTSIG
#define OP_TESTSIG 0
#endif
/* OP_UADEV 1 (measurements only, never a release): USB audio's figures for the pedal's timing (px_uaudio.h): when the
 * interrupt's two callbacks run, the USB poll's gaps, the rings' fills; a counter or the computer's playback in the
 * record stream in place of the sound, so a frame lost or repeated on the way shows exactly; a steady tone as the input;
 * the output blocks sent in the order the driver asks, as before v42 */
#define A_ORDER_OLD 0u
#if OP_TESTSIG
static void a_testsig(void)
{
    static const float HZ[8] = {82.4f, 110.0f, 146.8f, 196.0f, 246.9f, 329.6f, 196.0f, 110.0f};
    static float ph[2], env;
    static uint32_t n, k;
    for (uint32_t i = 0; i < A_FR; i++, n++) {
        if (n >= 17640u) { n = 0; k = (k + 1u) & 7u; env = 0.25f; }   /* a pluck every 0.4 s */
        const float f = HZ[k] / 44100.0f;
        ph[0] += f; if (ph[0] >= 1.0f) ph[0] -= 1.0f;
        ph[1] += f * 1.4983f; if (ph[1] >= 1.0f) ph[1] -= 1.0f;
        a_in[i] = env * ((2.0f * ph[0] - 1.0f) + 0.6f * (2.0f * ph[1] - 1.0f));
        env *= 0.99995f;
    }
}
#endif
#define wp4_chk_wait() ((void)0)                       /* (a hook of the WP4 parity image; nothing to wait for in either build) */
#if OP_WP4_ERB                                         /* WP4 design B (research flag; docs/research/WP4-IMPLEMENTATION.md) */
#define PX_WP4_CHK_DISCARD_V 0xFFFFFFFFu
#if !DSP_CPU1
#error "OP_WP4_ERB needs the second core (DSP_CPU1)"
#endif
#if !PX_WP4_ERB
#error "OP_WP4_ERB needs the engine's PX_WP4_ERB"
#endif
/* the engine's two hooks: a pass of the bank's bands handed to CPU1 over the mailbox as it is (check word, polling, retirement: unchanged),
 * and the wait for it (a failure retires CPU1 as today: this call's join returns < 0 and the master finishes the helper's range itself) */
static int wp4_fork(void (*fn)(uint32_t), uint32_t arg)
{
    if (a_lw) {                                        /* the worker takes it, between two of the network's layers */
        const uint32_t q = lw.req + 1u;
        lw.fn = fn; lw.arg = arg; lw.check = FM1_CPU1_CHECK(fn, arg, q);
        fm1_cpu1_sync();
        lw.req = q;
        fm1_cpu1_sync();
        return 1;
    }
    const int r = fm1_cpu1_run(fn, arg);
    if (!r && !fm1_cpu1_on) a_c1_off();                /* retired (a fault, a misread: fm1_cpu1_run's own check): one core from now on */
    return r;
}
static int wp4_join(void)
{
    if (a_lw) {
        const uint32_t t0 = fm1_ticks();
        for (;;) {
            fm1_cpu1_sync();
            if (lw1.done == lw.req) return 0;
            if (fm1_cpu1_fault.count || fm1_ticks() - t0 >= FM1_CPU1_TIMEOUT_US * FM1_TICKS_PER_US) { lw_lost(FM1_CPU1_LATE); return -1; }
        }
    }
    const int r = fm1_cpu1_wait();
    if (r < 0) a_c1_off();
    return r;
}
/* the split's adaptation: every 16 blocks the helper's finish is compared with the master's (both passes summed, ticks from the master's post):
 * a helper later than the master by one band's cost moves a band to the master, and the other way round. Bounds 2..34: both cores always work. */
static uint32_t wp4_dsum, wp4_csum, wp4_nblk;
#ifdef OPT_PROF
static uint32_t opt_ema[10];
#endif
static inline __attribute__((always_inline)) void wp4_after(void)
{
    const px_wp4_stat_t *const w = &px_wp4_stat;
    uint32_t tm = 0, th = 0;
    for (uint32_t k = 0; k < 2u; k++) {
        tm += w->a1[k] - w->a0[k];
        th += (w->b1[k] ? w->b1[k] : w->j1[k]) - w->a0[k];
    }
#ifdef OPT_PROF
    { /* OPT work diagnostics (-DOPT_PROF, not in releases; tools/opt_prof.mjs): moving averages of the master's and helper's times per pass, in ticks */
        const uint32_t v[10] = { w->a1[0] - w->a0[0], w->j1[0] - w->a1[0], w->b1[0] ? w->b1[0] - w->b0[0] : 0u, w->a1[1] - w->a0[1], w->j1[1] - w->a1[1],
                                 w->b1[1] ? w->b1[1] - w->b0[1] : 0u, w->end - w->a0[0], w->a0[1] - w->j1[0], px_wp4_m, w->ns };
        for (int i = 0; i < 10; i++) opt_ema[i] = (uint32_t)((int32_t)opt_ema[i] + ((int32_t)v[i] - (int32_t)opt_ema[i]) / (i >= 8 ? 1 : 64));
    }
#endif
    const uint32_t m = px_wp4_m;
    if (px_tail_on) {                                        /* CPU1 has the chain's end as well (px_tail.h): the bands even out the cores' whole work, not the bank's two halves */
        wp4_dsum += (uint32_t)lw_d;
        wp4_csum += 2u * (tm / m);                           /* (CPU1's own time for them may hold a wait for a block of the tail) */
    } else {
    wp4_dsum += th - tm;                                     /* (signed: a helper earlier than the master adds a negative) */
    wp4_csum += tm / m + th / (PX_WP4_BANDS - m);           /* what one band moved changes it by: both sides' cost per band */
    }
    if (++wp4_nblk >= 16u) {
        int32_t step = (int32_t)wp4_dsum / (int32_t)(wp4_csum ? wp4_csum : 1u);
        if (step > 3) step = 3; else if (step < -3) step = -3;
        int32_t nm = (int32_t)m + step;
        if (nm < 2) nm = 2; else if (nm > (int32_t)PX_WP4_BANDS - 2) nm = (int32_t)PX_WP4_BANDS - 2;
        px_wp4_m = (uint32_t)nm;
        wp4_dsum = wp4_csum = wp4_nblk = 0;
    }
}
#endif
static void a_block(const uint8_t *data, int len)      /* a guitar block: its DSP started, or run */
{
    wp4_chk_wait();                                    /* (WP4 parity image only) */
    a_collect_job();                                   /* a_in must no longer be read by CPU1 */
    const uint32_t *s = (const uint32_t *)data;
    uint32_t n = (uint32_t)len / 8u;                   /* 2 32-bit words per frame */
    if (n > A_FR) n = A_FR;
    float sl = 0.0f, sr = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        float l = (float)((int32_t)(s[2u * i] << 8) >> 8), r = (float)((int32_t)(s[2u * i + 1u] << 8) >> 8);
        sl += l * l; sr += r * r;
        a_in[i] = l * (0.5f / 8388608.0f);             /* guitar = L channel only (like the official fw); R carries
                                                          only noise (~ -77 dBFS, measured v26). x0.5: same level
                                                          as the old (L + R) / 2, settings are unchanged */
    }
    for (uint32_t i = n; i < A_FR; i++) a_in[i] = 0.0f;
    if (n) {                                           /* input levels L / R (tuner screen) */
#if OP_IOQ == 128
        a_lvl[0] += (sl / (float)n - a_lvl[0]) * 0.0625f;
        a_lvl[1] += (sr / (float)n - a_lvl[1]) * 0.0625f;
#else                                                          /* the same time constant over blocks of half the length: 1 - (1 - 0.0625)^(1/2) */
        a_lvl[0] += (sl / (float)n - a_lvl[0]) * 0.031754f;
        a_lvl[1] += (sr / (float)n - a_lvl[1]) * 0.031754f;
#endif
    }
#if OP_TESTSIG
    a_testsig();
#endif
#if OP_UAUDIO
    px_ua_reamp_in(a_in);
#endif
    tn_capture(a_in, A_FR);
#if DSP_CPU1
    if (a_c1) {                                        /* CPU1 runs the chain */
        a_commit();
#if OP_WP4_ERB
        if (!a_bypass && !a_hold && !a_ubyp && (px_engine_wp4_wants(&g_eng) || px_engine_tail_wants(&g_eng))) {   /* a bank the two cores can share: CPU0 runs the chain here, CPU1 its half of the bank's bands */
            const uint32_t lt0 = fm1_ticks(), lw0 = px_nam_lp_waited;
            const int nam = px_engine_lp_wants(&g_eng), tail = px_engine_tail_wants(&g_eng);   /* (never both) */
            if (nam || tail) lw_begin(); else lw_end();
            px_nam_lp_on = a_lw && nam;
            px_tail_on = a_lw && tail;                 /* (px_tail.h) */
            static uint8_t was;
            if (was != px_tail_on) {
                was = (uint8_t)px_tail_on;
                px_wp4_m = PX_WP4_M; wp4_dsum = wp4_csum = wp4_nblk = 0;   /* another way to share the bank: from the start */
            }
            px_wp4_on = 1;
            dsp_block();
            px_wp4_on = 0;
            if (px_nam_lp_fail || px_tail_fail) lw_lost(FM1_CPU1_LATE);
            if (a_lw) lw_after(fm1_ticks() - lt0 - (px_nam_lp_waited - lw0));
            if (px_wp4_stat.end) wp4_after();
            px_wp4_stat.end = 0;                       /* (a block the bank did not take, the engine's own idle path: no figures) */
            return;                                    /* (a_job stays 0: the output is made; a_send collects nothing) */
        }
#endif
        lw_end();
        if (a_c1 && fm1_cpu1_run(dsp_job, 0)) {
            a_job = 1;
            return;
        }
        a_c1_off();
    }
#endif
    dsp_block();
}
static void a_send(int32_t *d, uint32_t n)             /* an output block filled: the block a_block just started */
{
    a_collect_job();                                   /* the previous block must be finished */
    if (n > A_FR) n = A_FR;
    for (uint32_t i = 0; i < n; i++) d[2u * i] = d[2u * i + 1u] = a_res[i];
#if OP_UAUDIO
    if (a_ua) {                                        /* v42: USB audio */
        const uint32_t t = fm1_ticks();
        px_ua_block(d, n);
        a_uat = fm1_ticks() - t;
    }
#endif
}
#define A_ORDER_TICKS (A_BUDGET / 4u)                  /* an a_enc this soon after an a_dec is the same interrupt's (it comes within microseconds) */
#include "px_aorder.h"                                /* v42: a_enc and a_dec, in whichever order the driver calls them */
void fm1_alnk0_irq(void) { iis_irq_handler(0); }
extern void isr_alnk0(void);

/* ===================== UI -> engine: same structure (px_preset_t), plain copy ===================== */
static int ui_whammy_unison(void);
static void ui_fx_apply(px_preset_t *p);
static uint32_t ui_fx_sig(void);
static int ui_whammy_pitch(void), ui_feedback_sfx(void);
static void ui_to_px(px_preset_t *pp)
{
    *pp = PRESET;
    if (ui_whammy_unison()) {
        if (ui_whammy_pitch()) pp->p[PX_B_PITCH][0] = 50;
        if (ui_feedback_sfx()) pp->p[PX_B_SFX][0] = 0;   /* 0.19.3: FEEDBACK is silent (and its tracker idle) until the momentary switch is held */
    }
    ui_fx_apply(pp);                                   /* a footswitch that controls any setting (px_fsx.h) */
}
static uint32_t ui_hash(void)                          /* hash of the whole preset (volume handled separately) */
{
    const uint8_t *b = (const uint8_t *)&PRESET;
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < sizeof(PRESET); i++) h = (h ^ b[i]) * 16777619u;
    return h;
}
static int a_wait(volatile uint8_t *v, uint8_t until, uint32_t ms)   /* 1 = *v reached until within ms */
{
    for (uint32_t t = 0; *v != until; t++) { if (t >= ms * 10u) return 0; fm1_delay_us(100); }
    return 1;
}
static void audio_globals(const px_global_t *g)       /* v75: new global settings (main loop): the audio side takes them at its next block */
{
    a_gseq++;
    __asm__ volatile("" ::: "memory");
    a_gl = *g;
    __asm__ volatile("" ::: "memory");
    a_gseq++;
    __asm__ volatile("" ::: "memory");
    a_gpend = 1;
}
static void audio_apply(void)                          /* the preset to the engine (main loop) */
{
    px_preset_t pp;
    ui_to_px(&pp);
    /* v38: knob changes and blocks on / off go to the audio side, which applies them at the start of a block */
    const int live = a_running && !a_mute && a_wait(&a_kpend, 0, 50u);
    if (live && !a_full) {
        const int ch = px_engine_change(&g_eng, &pp);
        if (ch == PX_CH_NONE) return;
        if (ch == PX_CH_KNOBS) {
            px_engine_prepare(&g_eng, &pp);            /* the cabinet's heavy part, here, while the audio plays */
            a_kp = pp;
            __asm__ volatile("" ::: "memory");          /* (a_kp and the cabinet store written before the flag) */
            a_kpend = 1;
            return;
        }
    }
    a_full = 0;
    a_swc = a_sw0;
    /* anything else: the output fades out, the engine is set (the interrupt held off meanwhile: a late block now only
     * repeats silence), and the output fades back in */
    if (live) { a_xft = 0; for (uint32_t t = 0; a_xf != 0.0f && t < 400u; t++) fm1_delay_us(100); }   /* (40 ms at most) */
    const uint32_t t0 = fm1_ticks();
    if (a_running) fm1_irq_mask(FM1_IRQ_ALNK0);
    wp4_chk_wait();
    a_collect();                                       /* CPU1 must not process during the recompute */
    px_engine_set(&g_eng, &pp);
    a_swset = fm1_ticks() - t0;
    a_kpend = 0;
    a_bypass = 0; px_shed_reset(&a_sh); a_peak = 0; a_unshed = 0;   /* (px_engine_set cleared the shed blocks) */
    if (a_xf != 1.0f) a_swin = 1; else a_sw1 = fm1_ticks();   /* (not faded out: the audio was not running) */
    if (a_running) fm1_irq_unmask(FM1_IRQ_ALNK0);
    a_xft = 1;
}
static void audio_reset(void)                          /* after a NaN: engine reset, preset re-applied */
{
    px_preset_t pp;
    ui_to_px(&pp);
    if (a_running) fm1_irq_mask(FM1_IRQ_ALNK0);
    wp4_chk_wait();
    a_collect();
    px_engine_init(&g_eng, 44100.0f);
    for (int i = 0; i < PX_PF_N; i++) a_pf_last[i] = 0;   /* (the init zeroed g_eng.pf) */
    px_engine_globals(&g_eng, &a_gl);                  /* v75 (the init cleared them) */
    px_engine_set(&g_eng, &pp);
    a_kpend = 0; a_xf = 0.0f; a_xft = 1;               /* (back from silence) */
    a_nan = 0; a_nan_count++;
    a_bypass = 0; px_shed_reset(&a_sh); a_peak = 0; a_unshed = 0;   /* the overload's state, as audio_apply (the user's BYPASS is a_ubyp: kept) */
    if (a_running) fm1_irq_unmask(FM1_IRQ_ALNK0);
}
static void audio_volume(uint32_t vol)                 /* 0..100 -> gain (quadratic curve, ~logarithmic) */
{
    float v = (float)vol * 0.01f;
    a_gain = v * v;
}


/* ===================== boot benchmark screen (6 s): CPU/FPU speed and engine cost ===================== */
static void b_num(char *d, uint32_t v)
{
    char t[10]; int n = 0;
    while (*d) d++;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 9);
    while (n) *d++ = t[--n];
    *d = 0;
}
static void b_str(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static uint32_t b_engine(const px_preset_t *pp)        /* % of the real-time budget for 128 frames */
{
    px_engine_set(&g_eng, pp);
    for (uint32_t i = 0; i < A_FR; i++) a_in[i] = 0.3f * sinf((float)i * 0.0157f) + 0.05f * sinf((float)i * 0.11f);
    const uint32_t h = A_FR - 64u;                     /* the second 64-frame call: the buffer's second half at 128, the one buffer again at 64 (the same 128 frames' work) */
    for (int w = 0; w < 4; w++) { px_engine_process(&g_eng, a_in, a_out, 64); px_engine_process(&g_eng, a_in + h, a_out + h, 64); }
    fm1_wdt_feed();
    uint32_t t0 = fm1_ticks();
    for (int r = 0; r < 8; r++) { px_engine_process(&g_eng, a_in, a_out, 64); px_engine_process(&g_eng, a_in + h, a_out + h, 64); }
    uint32_t dt = (fm1_ticks() - t0) / 8u;
    fm1_wdt_feed();
    return dt * 100u / (A_BUDGET * A_QX);
}
static void b_fix2(char *d, uint32_t v100)           /* 123 -> "1.23" */
{
    b_num(d, v100 / 100u);
    b_str(d, ".");
    if (v100 % 100u < 10u) b_str(d, "0");
    b_num(d, v100 % 100u);
}
static uint32_t b_ticks(void) { return fm1_ticks(); }
static struct iis_platform_data a_pd;
/* NAM: its hand-written routines checked against the C ones and the ways of running it timed (one core, or its frames shared with CPU1 over the mailbox the
 * banks use), the fastest kept. Not after a failed start (safe mode, the DSP off): a routine that faults here then costs one start, not every one. */
static void px_rig_boot(int safe)
{
#if DSP_CPU1 && OP_WP4_ERB
    if (fm1_cpu1_on) px_nam_helper(wp4_fork, wp4_join);
#endif
    fm1_wdt_feed();
    if (!safe) px_nam_check(b_ticks);
    fm1_wdt_feed();
}
static void audio_start(void)
{
    op_stage(ST_ENG_INIT);
    px_engine_init(&g_eng, 44100.0f);
    px_engine_globals(&g_eng, &a_gl);                  /* v75: the global settings, loaded with the store before this */
    px_clock = b_ticks;                                /* v38: each block's time (the tuner page shows it) */
    tn_fir_init();                                     /* RANKED-UPDATES 10: the tuner's 24 filter taps (24 sinf, 24 cosf) before the first audio interrupt, not inside it */
#if OP_WP4_ERB
    px_wp4_fork = wp4_fork; px_wp4_join = wp4_join;    /* WP4 design B: the bank's passes over the mailbox (the engine runs as the master only in a_block's wants path) */
#endif
    op_stage(ST_ENG_SET);
#if DSP_CPU1
    a_c1 = fm1_cpu1_on;                                /* started by app_main at the very start (fm1_cpu1_start) */
#endif
    audio_volume(master_vol);
    audio_apply();
    op_stage(ST_I2S);
    a_pd.channel_in = 1u << 1;                         /* DAT1 = PA8: guitar */
    a_pd.channel_out = 1u << 0;                        /* DAT0 = PA7: output */
    a_pd.port_sel = IIS_PORTA;
    a_pd.data_width = (1u << 1) | (1u << 0);          /* 24-bit on both channels, like the official fw */
    a_pd.mclk_output = 1; a_pd.slave_mode = 0;
    a_pd.dump_points_num = 0; a_pd.sr_points = 2u * A_FR;   /* LEN in words: 2 per frame in 24-bit */
    iis_set_enc_data_handler(0, a_enc, 0);
    iis_set_dec_data_handler(0, a_dec, 0);
    iis_open(&a_pd, 0);
    iis_set_sample_rate(44100, 0);
    iis_channel_on((uint8_t)(a_pd.channel_in | a_pd.channel_out), 0);
    fm1_irq_attach(FM1_IRQ_ALNK0, isr_alnk0, 3);
    a_running = 1;
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    gpio_direction_output(G_AMP_EN, 1);                /* amp ON (after I2S: no "pop") */
}

static void audio_prof(uint32_t now)                    /* (main loop) once a second: px_engine.pf -> a_pf */
{
    static uint32_t t_last, b_last;
    if (now - t_last < 1000u) return;
    const uint32_t nb = a_blocks - b_last;
    t_last = now; b_last = a_blocks;
    for (int i = 0; i < PX_PF_N; i++) {
        const uint32_t raw = g_eng.pf[i], t = raw - a_pf_last[i];   /* (never zeroed here: CPU1's increments meanwhile stay counted; modular, so a wrap is fine) */
        a_pf_last[i] = raw;
        const uint32_t den = A_BUDGET * nb / 100u;      /* (32-bit: the pedal has no 64-bit division) */
        const uint32_t pc = !den ? 0u : i < PX_NBLK ? t / den : t / (den / 10u ? den / 10u : 1u);   /* (the figures after the blocks: tenths) */
        a_pf[i] = (uint16_t)(pc > (i < PX_NBLK ? 255u : 16383u) ? (i < PX_NBLK ? 255u : 16383u) : pc);
    }
}
/* v40.3: the status corner's LOADING (a_ld) was for NAM models; nothing loads now. PING still reports a_ldms, a_ldn. */
static uint8_t a_ld;
static uint32_t a_ldms, a_ldn;
/* The second core, once retired, stays off until the pedal is switched off and on. v107 started it again while the audio ran (2 s after the load had
 * dropped): on a BlackBox, 2026-12-29, that failed 9 times of 9, with no answer from the core or a crash in the engine, also with every interrupt off. */
/* call from the main loop, after the controls and before the screen: applies preset changes (40 ms debounce; v40.3: a
 * preset loaded, at once) */
static int audio_knobs_only(void) { px_preset_t pp; ui_to_px(&pp); return px_engine_change(&g_eng, &pp) == PX_CH_KNOBS; }
static void audio_poll(uint32_t now, int at_once)
{
    audio_prof(now);
    static uint32_t last_h, t_change, t_apply, vol_shown = 1000u;
    static int pending, last_whammy_unison;
    if (a_nan) audio_reset();
    const int whammy_unison = ui_whammy_unison();
    if (whammy_unison != last_whammy_unison) {
        last_whammy_unison = whammy_unison;
        at_once = pending = 1;
    }
    static uint32_t last_fx;
    const uint32_t fx = ui_fx_sig();                   /* a footswitch that controls a setting: at once, too */
    if (fx != last_fx) { last_fx = fx; at_once = pending = 1; }
    uint32_t h = ui_hash();
    if (h != last_h) { last_h = h; t_change = now; pending = 1; a_sw0 = fm1_ticks(); }
    /* 40 ms after the last change; v38: while a knob turns, every 40 ms too (it glides: no need to wait for the end) */
    if (pending && (at_once || now - t_change >= 40u ||
                    (now - t_apply >= 40u && !a_kpend && audio_knobs_only()))) {
        pending = 0; t_apply = now; audio_apply();
    }
    if (master_vol != vol_shown) { vol_shown = master_vol; audio_volume(master_vol); }
}
