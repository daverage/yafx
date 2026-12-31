/* SPDX-License-Identifier: GPL-3.0-only
 * The blocks of the original firmware brought back beside the octaves and synths: four drives (TS9, KLON, M77 OD, SWEDE HM-2),
 * eight fitted amps, NAM A2-Lite (engine/px_nam.c), the modelled cabinets, eight delays and eight reverbs. Their setup; the
 * processing is in px_rig_run.h. The models and their numbers are the original's (548ab03^ and 8ebcc0e^), unchanged.
 * Part of px_dsp.c (included once, by it).
 *
 * MEMORY. The reverb's ring, the delay line and the NAM network's histories share one arena (PX_ARENA_BYTES): the reverb always has its
 * 32 KB; the delay line has the rest, 2.04 s, or about 0.42 s while the AMP type is NAM, whose rings take most of it. The
 * arena is laid out in px_engine_set (rig_layout), never on the audio side: a change of type is always a full change. */
#pragma once
static inline float amp_triode(float u)                    /* grid current (u > 0) limits earlier and harder than cutoff */
{                                                      /* = u >= 0 ? 0.7 px_tanh(u / 0.7) : px_tanh(u), folded */
    float u2 = u * u;
    if (u >= 0.0f) return u > 2.1f ? 0.7f : u * (13.23f + u2) / (13.23f + 9.0f * u2);
    return u < -3.0f ? -1.0f : u * (27.0f + u2) / (27.0f + 9.0f * u2);
}
static inline float op_run(px_op *o, float x)
{
    float y = o->b0 * x + o->z;
    o->z = o->b1 * x - o->a1 * y;
    return y;
}
static void op_hp(px_op *o, float fs, float f)
{
    float K = tan_pi(fs, f), n = 1.0f / (1.0f + K);
    o->b0 = n; o->b1 = -n; o->a1 = (K - 1.0f) * n;
}
static void op_lp(px_op *o, float fs, float f)
{
    float K = tan_pi(fs, f), n = 1.0f / (1.0f + K);
    o->b0 = K * n; o->b1 = K * n; o->a1 = (K - 1.0f) * n;
}

/* ---- drives ---- */
enum { R_DRIVE, R_DIST, R_FUZZ, R_SUST, R_BOOST, R_TONE, R_TREBLE, R_LEVEL, R_BASS, R_VOICE, R_GATE, R_BIAS,
       R_LOW, R_HIGH, R_TIGHT, R_BRIGHT, R_BLEND, R_NROLE };
static const char *const ROLE_NAME[R_NROLE] = {"DRIVE", "DIST", "FUZZ", "SUSTAIN", "BOOST", "TONE", "TREBLE", "LEVEL",
                                               "BASS", "VOICE", "GATE", "BIAS", "LOW", "HIGH", "TIGHT", "BRIGHT", "BLEND"};

typedef struct { const char *name; uint8_t role[5], np; drv_v v; } rig_drv;
#define L3(a, b, c) {a, b, c, 0, 0}, 3
#define L4(a, b, c, d) {a, b, c, d, 0}, 4
/* fitted to NAM captures of the pedals (v34); knobs at noon = the captured setting */
#define RIG_DRV_N 4
static const rig_drv RIG_DRV[RIG_DRV_N] = {
    {"TS9", L3(R_DRIVE, R_TONE, R_LEVEL), {69.84f, 100.0f, 0.0f, 0.0f, 0.0f, 7.0f, 29.46f, 49.46f, CL_SOFT, TM_LP, 2102.0f, 1.132e+04f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},  /* Tim R TS9 */
    {"KLON", L3(R_DRIVE, R_TREBLE, R_LEVEL), {11.65f, 239.6f, 0.0f, 449.9f, 2.0f, 11.21f, 18.99f, 52.99f, CL_GE, TM_LP, 842.3f, 4717.0f, 0.0f, 0.0f, 2.468f, 0.0f, 0.0f}},  /* Keith B klone_g6_t6_o5 */
    {"M77 OD", L3(R_DRIVE, R_TONE, R_LEVEL), {10.0f, 1111.0f, 0.0f, 0.0f, 0.0f, 7.0f, 39.88f, 67.88f, CL_ASYM, TM_LP, 1249.0f, 4995.0f, 0.0f, 0.0f, 0.09043f, 0.06363f, 0.0f}},  /* Tudor N MXR M77 Custom Badass Modified OD Tone@6.5_Output@10 */
    {"SWEDE HM-2", L4(R_DIST, R_LOW, R_HIGH, R_LEVEL), {49.27f, 0.0f, 0.0f, 0.0f, 0.0f, 7.0f, 36.83f, 61.83f, CL_HARD, TM_HM2, 100.1f, 1265.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},  /* Peter N HM-2_SWEDE_Std_ESR-0.0034 */
};
static const float RIG_DRV_TRIM[RIG_DRV_N] = {0.064f, 0.102f, 0.071f, 0.032f}, RIG_DRV_DB[RIG_DRV_N] = {-9.03f, -7.16f, -10.15f, -8.73f};   /* 0.26.0: KLON -1.93, M77 OD +1.74, SWEDE HM-2 +3.89: as loud as the guitar (LEVEL_FIX in docs/pxedit.js) */
static inline int rig_drive(int t) { return t >= PX_DRV_TS9 && t <= PX_DRV_HM2; }
static float role_val(const rig_drv *d, const uint8_t *q, int role, float def)
{
    for (int k = 0; k < d->np; k++) if (d->role[k] == role) return f01(q[k]);
    return def;
}
static void drive_setup(px_drive_state *state, float sr, int os, int t,
                        const rig_drv *rd, const uint8_t *q)
{
    const drv_v *const d = &rd->v;
    const float osr = sr * (float)os;
    float dr = role_val(rd, q, R_DRIVE, -1.0f);
    if (dr < 0.0f) dr = role_val(rd, q, R_DIST, -1.0f);
    if (dr < 0.0f) dr = role_val(rd, q, R_FUZZ, -1.0f);
    if (dr < 0.0f) dr = role_val(rd, q, R_SUST, -1.0f);
    if (dr < 0.0f) dr = role_val(rd, q, R_BOOST, 0.5f);
    float tone = role_val(rd, q, R_TONE, -1.0f);
    if (tone < 0.0f) tone = role_val(rd, q, R_TREBLE, 0.5f);
    float level = role_val(rd, q, R_LEVEL, 0.5f);

    state->gain = drive_gain(d, dr);

    /* pre-clip, base rate */
    float hp = (float)d->hp;
    bq_hp1(&state->hp, sr, hp);
    state->pre = 0;
    if (d->shelf) {                                    /* TS-style: lows bypass the clipping gain */
        bq_hp1(&state->shelf, sr, (float)d->shelf);
        state->shelf_lo = 1.0f / state->gain;
        state->pre |= 1;
    }
    if (d->lp) { bq_lowpass(&state->lp, sr, (float)d->lp, 0.7f); state->pre |= 2; }
    if (d->mid) {
        float f = (float)d->mid, db = (float)d->mid_db;
        bq_peak(&state->mid, sr, f, (float)d->mid_q10 * 0.1f, db);
        state->pre |= 4;
    }

    /* clipper */
    state->clip = d->clip;
    state->bias = (float)d->bias * 0.01f;
    state->off = px_tanh(state->bias);
    state->dcb = (d->clip == CL_ASYM);
    state->dck = 2.0f * PI_F * 12.0f / osr;

    /* post tone, oversampled */
    state->np = 1;
    switch (d->tm) {
    case TM_HM2:
        bq_peak(&state->t1, osr, (float)d->t0, 0.9f, role_val(rd, q, R_LOW, 0.5f) * 15.0f);
        bq_peak(&state->t2, osr, (float)d->t1, 0.7f, role_val(rd, q, R_HIGH, 0.5f) * 15.0f);
        state->np = 2;
        break;
    default:
        bq_lowpass(&state->t1, osr, (float)d->t0 * powf((float)d->t1 / (float)d->t0, tone), 0.7f);
        break;
    }
    if (d->p2) {
        if (d->p2db == 0) bq_lowpass(&state->t3, osr, (float)d->p2, 0.7f);
        else bq_peak(&state->t3, osr, (float)d->p2, 0.8f, (float)d->p2db);
        state->np |= 4;
    }

    float bl = (float)d->blend * 0.01f;
    bl *= (1.0f - 0.8f * dr);                     /* Klon: clean path fades as gain rises */
    state->blend = bl;
    state->level = RIG_DRV_TRIM[t] * 2.0f * level * powf(10.0f, RIG_DRV_DB[t] * 0.05f);   /* (v36 trim: before the amp) */
}
static int rig_drive_os(px_engine *e)                  /* the drives' oversampling (os_drv) */
{
    const int os = e->cur.on[PX_B_AMP] && e->cur.type[PX_B_AMP] == PX_AMP_NAM ? 2 : PX_OVERSAMPLE;   /* x2 before a network, which does not alias (v37) */
    if (os != e->drv_os) { memset(e->os_drv, 0, sizeof e->os_drv); e->drv_os = os; }
    return os;
}
static void rc_rig_drive(px_engine *e, int t)
{
    const int os = rig_drive_os(e);
    drive_setup(&e->drive, e->sr, os, t - PX_DRV_TS9, &RIG_DRV[t - PX_DRV_TS9], e->cur.p[PX_B_DRIVE]);
}
static void rig_drive_reset(px_engine *e) { memset(e->os_drv, 0, sizeof e->os_drv); memset(&e->drive, 0, sizeof e->drive); }

/* ---- amps ---- */
typedef struct {
    const char *name;
    uint8_t n, hard;
    float g[4], bias[4];
    float lp[4], hp[4];                                   /* inter-stage low-pass / coupling high-pass (Hz) */
    float tight, bright, bright_db;                       /* input high-pass, bright cap (fades with gain) */
    float bass, mid, midq10, treb;                        /* tone stack */
    float rb, rm, rt, scoop;                              /* knob ranges (dB), fixed mid scoop at noon */
    float pres, res, res_db;                              /* presence, resonance (power amp + speaker) */
    float vf, vdb;                                        /* fixed voice peak */
    float sag100, pw10;                                   /* power-supply sag, power-amp drive */
} amp_v;          /* (floats: tools/fit_amp.py fits them to captures; see docs/FITTED-MODELS.md) */
/* v34: each row fitted to a NAM capture of the real amp (tools/fit_amp.py, docs/FITTED-MODELS.md); knobs at noon
 * = the captured setting. Captures: the NAM community collection (GPL v3), credited in the comments. */
static const amp_v AV[PX_AMP_NFIT] = {
  {"TWIN", 1,0, {0.3f,0,0,0}, {-2.302e-07f,0,0,0}, {1.995e+04f,0,0,0}, {220.9f,0,0,0}, 29.88f,3532.0f,9.754f, 154.8f,439.0f,3.031f,1005.0f, 10.0f,8.0f,10.0f,-11.81f, 2825.0f,93.49f,1.404f, 599.8f,-7.461f, 4.05f,35.8f},  /* Tim R Fender TwinVerb Norm Bright */
  {"AC15 TB", 3,0, {9.42f,9.975f,1.816f,0}, {0.06444f,-0.4316f,3.31e-07f,0}, {2544.0f,4256.0f,5172.0f,0}, {67.75f,71.05f,114.9f,0}, 92.86f,1343.0f,19.65f, 77.92f,878.4f,7.153f,703.2f, 9.0f,8.0f,11.0f,-10.72f, 1731.0f,40.08f,0.8217f, 4552.0f,12.52f, 196.4f,6.342f},  /* Phillipe P VOXAC15-TopBoost */
  {"JCM900", 3,0, {2.21f,3.039f,2.231f,0}, {0.04791f,0.3043f,-0.1265f,0}, {2.094e+04f,2.089e+04f,2.085e+04f,0}, {145.2f,170.2f,173.3f,0}, 53.37f,4123.0f,12.42f, 50.09f,567.8f,2.264f,833.8f, 11.0f,10.0f,10.0f,-16.09f, 9891.0f,107.4f,3.579f, 2480.0f,2.732f, 16.73f,50.37f},  /* Tim R JCM90050WDualVerbCHAG6 */
  {"JCM2000", 4,0, {8.543f,6.047f,7.104f,3.937f}, {-0.0004265f,-0.04477f,0.258f,0.3669f}, {1.051e+04f,1.011e+04f,1.077e+04f,1.818e+04f}, {38.3f,48.77f,90.03f,27.44f}, 111.2f,1016.0f,12.16f, 51.54f,719.6f,8.087f,6428.0f, 12.0f,10.0f,10.0f,-2.586f, 2911.0f,105.3f,3.054f, 304.5f,0.09714f, 18.58f,6.411f},  /* Tim R JCM2000 L2 G6 */
  {"MARK IV", 4,0, {7.683f,7.948f,8.82f,6.955f}, {0.01532f,-0.01585f,0.0974f,-0.1513f}, {1.105e+04f,1.025e+04f,9167.0f,7818.0f}, {37.8f,61.58f,79.03f,53.29f}, 121.7f,1317.0f,7.075f, 410.8f,588.3f,4.153f,708.6f, 12.0f,12.0f,10.0f,-14.18f, 1864.0f,107.2f,0.7193f, 300.3f,-0.1191f, 30.97f,15.42f},  /* Roman A LT_MESA_MARKIV_1 */
  {"SHIRLEY", 3,0, {14.57f,12.87f,0.9559f,0}, {8.291e-05f,1.581e-06f,0.4817f,0}, {1.609e+04f,9064.0f,1.022e+04f,0}, {75.04f,90.07f,140.2f,0}, 104.2f,735.8f,19.94f, 212.9f,536.8f,3.517f,3829.0f, 11.0f,10.0f,10.0f,-10.71f, 2764.0f,159.2f,6.964f, 1368.0f,0.01628f, 105.2f,16.02f},  /* Sascha S DirtyShirleyMini_crunch_G6 */
  {"PRO MOD", 4,0, {6.752f,4.731f,19.9f,0.963f}, {-0.0004333f,-0.0001043f,0.5f,4.907e-08f}, {1.162e+04f,1.497e+04f,6022.0f,8590.0f}, {25.21f,34.53f,172.3f,8.071f}, 83.83f,581.3f,17.36f, 483.1f,631.1f,15.95f,1633.0f, 12.0f,10.0f,10.0f,-6.407f, 1859.0f,92.49f,12.0f, 6408.0f,5.301f, 39.48f,13.34f},  /* Tim R Splawn Pro Mod 2nd Gear - G12 */
  {"5150", 4,0, {7.122f,7.229f,11.68f,10.45f}, {0.001611f,-0.02376f,0.1732f,-0.0003214f}, {8118.0f,8207.0f,8905.0f,1.582e+04f}, {35.27f,46.39f,56.44f,38.31f}, 95.85f,1282.0f,5.8f, 494.3f,603.4f,3.356f,4957.0f, 12.0f,11.0f,11.0f,-8.117f, 7287.0f,136.9f,6.174f, 7286.0f,-1.026f, 16.01f,9.421f},  /* Helga B 5150 BlockLetter - NoBoost */
};
static const float AMP_LVL[PX_AMP_NFIT][11] = {
    {33.55f, 33.41f, 32.06f, 30.09f, 28.01f, 26.14f, 24.44f, 23.00f, 21.68f, 20.56f, 19.57f},
    {1.78f, 0.88f, -2.82f, -6.80f, -9.60f, -10.71f, -10.91f, -10.88f, -10.63f, -10.30f, -9.89f},
    {24.20f, 22.33f, 16.47f, 8.93f, 1.43f, -5.29f, -10.41f, -13.48f, -14.81f, -15.23f, -15.15f},
    {-6.20f, -8.24f, -13.86f, -17.62f, -18.85f, -18.96f, -18.66f, -18.22f, -17.67f, -16.81f, -16.12f},
    {-9.84f, -11.38f, -14.87f, -16.57f, -16.98f, -16.93f, -16.61f, -16.15f, -15.30f, -14.85f, -14.56f},
    {-0.72f, -1.56f, -5.24f, -9.43f, -12.51f, -14.47f, -15.64f, -15.83f, -15.69f, -15.54f, -15.48f},
    {-5.17f, -6.58f, -11.44f, -15.49f, -17.27f, -17.83f, -17.79f, -17.48f, -16.85f, -15.80f, -14.96f},
    {-14.15f, -15.02f, -17.14f, -18.16f, -18.29f, -18.05f, -17.61f, -17.04f, -16.19f, -15.78f, -15.44f}};

/* ---- cabinets ---- */
typedef struct {
    const char *name;
    float hp, hpq10, bump, bump_db;
    float d1, d1db, d2, d2db;
    float p1, p1db, p2, p2db, lp, lpq;                    /* lpq: the top end's resonance (0.9 = as before v34) */
} cab_v;          /* (floats: tools/fit_cab.py fits them to measured cabinets) */
static const cab_v CV[PX_CAB_COUNT] = {
    /* name hp q bump dB dip1 dB dip2 dB pres1 dB pres2 dB lp [lpq] */
    {"1x12 US OPEN", 95, 9, 105, 3,   650,-3,    0, 0,  2700, 5, 5000, 3,  6500},
    {"2x12 BLUE", 80, 8,  90, 3,  2000,-3,    0, 0,  1350, 3, 3500, 6,  6000},
    {"4x12 GREEN", 70, 7, 100, 5,  2800,-3,    0, 0,  2000, 4, 3500, 3,  4800},
    {"4x12 T75", 75, 7, 105, 5,   650,-3,    0, 0,  2500, 5, 5000, 5,  6000},
    {"4x12 V30", 165.7f, 14.37f, 101.6f, 11.95f, 1558.0f, -5.565f, 5034.0f, 1.745f, 2868.0f, 9.288f, 5017.0f, 12.0f, 7097.0f, 0.5f},  /* fitted: 8 amp / amp+cab capture pairs (Phillipe P, GPL) */
    {"1x12 CREAM", 80, 8,  90, 4,  1500,-2,    0, 0,  2500, 4, 4500, 3,  6000},
    {"DI (NO CAB)", 0, 0,   0, 0,     0, 0,    0, 0,     0, 0,    0, 0,     0},
    {"USER IR", 0, 0,   0, 0,     0, 0,    0, 0,     0, 0,    0, 0,     0},    /* an impulse response (px_ir.h) */
};


/* ---- the arena ---- */
#define RIG_RV_BYTES (PX_RV_M * 2u)
#define PX_ARENA_BYTES (RIG_RV_BYTES + ((PX_DLY_N + 3u) * 2u + 7u) / 8u * 8u)
#define RIG_R1_BYTES 16384u                            /* a piece of the network's rings outside the arena */
#define RIG_R0_BYTES ((PXN_RING_BYTES - RIG_R1_BYTES + 512u + 7u) / 8u * 8u)
static int32_t px_arena[PX_ARENA_BYTES / 4u] PX_POOL_TAIL(px_arena) __attribute__((aligned(8)));
static int32_t px_nam_r1[RIG_R1_BYTES / 4u] PX_LO(px_nam_r1) __attribute__((aligned(8)));
static int16_t px_sh_buf[PX_PS_N] PX_LO(px_sh_buf) __attribute__((aligned(8)));   /* SHIMMER's octave shifter, or USER IR's spectra (rig_layout) */
static inline int32_t *rig_r0(void) { return px_arena + RIG_RV_BYTES / 4u; }
/* after the rings: the hand-over queue of the network split by layers, and its output, two audio blocks (nam_pipe) */
#define RIG_LP_BYTES ((PXN_LP_BYTES + 7u) / 8u * 8u + 2u * PX_MAX_BLOCK * 4u)
#define RIG_NAM_BYTES (RIG_R0_BYTES + RIG_LP_BYTES)
static inline float *rig_nb(int i) { return (float *)(void *)(rig_r0() + (RIG_NAM_BYTES - 2u * PX_MAX_BLOCK * 4u) / 4u) + i * PX_MAX_BLOCK; }
static int px_may_load = 1;                            /* 0 in px_engine_knobs (the audio side): no model loaded there */

/* ---- NAM ---- */
#if defined(__pi32v2__) || defined(__PI32V2__)
#define PXN_BANK __attribute__((section(".pxbank.nam")))  /* data out of the call range (firmware/app.ld) */
#else
#define PXN_BANK
#endif
#include "px_nam_factory.h"
static pxn_model px_nam_m;
#ifndef PX_NAM_SLOTS                                    /* no user slots unless the build has them (firmware/build.sh; firmware/px_models.h) or a simulator does. */
/* Never in the firmware's build, not even weak: JieLi's compiler takes this body for the one called and keeps values in registers it does not touch,
 * which the real one does (2026-12-29: MODEL's names crashed the pedal as soon as a slot held a capture). */
__attribute__((weak)) int px_nam_user(int slot, char *name12, float *level_db, int *timing, float *w)
{
    (void)slot; (void)name12; (void)level_db; (void)timing; (void)w;
    return 0;
}
__attribute__((weak)) int px_frz_user(int id, float *w) { (void)id; (void)w; return 0; }
#endif
int px_nam_model(int v)
{
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    return v * PX_NAM_N / 101;
}
int px_nam_knob(int m)
{
    if (m < 0) m = 0;
    if (m >= PX_NAM_N) m = PX_NAM_N - 1;
    for (int v = 0; v <= 100; v++)                     /* the middle of the model's span of the knob */
        if (px_nam_model(v) == m) { int w = v; while (w < 100 && px_nam_model(w + 1) == m) w++; return (v + w) / 2; }
    return 0;
}
/* what is at each place of MODEL. Up to 0.27.0 the first twelve were built in; eight of those places hold the user's slots 11..18 now, and slots 0..10 are where
 * they were: a saved preset plays what it played, or the capture put in the dropped model's place (docs/pxnamold.js has the eight as files) */
int px_nam_at(int m)
{
    static const int8_t AT[PX_NAM_N] = {0, 1, -12, -13, 2, -14, -15, 3, -16, -17, -18, -19, -1, -2, -3, -4, -5, -6, -7, -8, -9, -10, -11};
    return m >= 0 && m < PX_NAM_N ? AT[m] : 127;
}
int px_nam_name(int m, char *buf)
{
    int i = 0;
    const int at = px_nam_at(m);
    if (at >= 0 && at < PX_NAM_NFACT) {
        const char *s = PXN_FNAME[at];
        while (s[i] && i < 11) { buf[i] = s[i]; i++; }
        buf[i] = 0;
        return 1;
    }
    float lv;
    int tm, u = at < 0 ? -1 - at : 0;
    if (at < 0 && px_nam_user(u, buf, &lv, &tm, 0)) { buf[11] = 0; return 1; }
    buf[i++] = 'U';
    if (u + 1 >= 10) buf[i++] = (char)('0' + (u + 1) / 10);
    buf[i++] = (char)('0' + (u + 1) % 10);
    const char *e = " EMPTY";
    for (int j = 0; e[j]; j++) buf[i++] = e[j];
    buf[i] = 0;
    return 0;
}
/* model m into the network: the factory weights unpacked into the ring memory, a user slot's read there (free until
 * pxn_load clears it). 0 = loaded. */
static void px_nam_lp_clear(void);
/* A frozen amp (docs/research/FREEZE-CHAIN-DESIGN.md): the numbers of one amp of the kind above,
 * fitted by the editor to a whole chain. PX_FRZ_NW floats: its stages (3 or 4); gain, bias, low-pass and high-pass of each (4 x 4); then tight, bright,
 * bright dB, bass, dB, mid, Q, dB, treble, dB, presence, dB, resonance, dB, voice, dB, sag, power amp, level dB. They stay in the network's own
 * weights memory: a network is loaded, or one of these, never both. */
static const float FRZ_LIM[23][2] = {{0.03f, 60.0f}, {-0.6f, 0.6f}, {1000.0f, 21000.0f}, {5.0f, 800.0f},
    {10.0f, 600.0f}, {400.0f, 9000.0f}, {-12.0f, 24.0f}, {50.0f, 900.0f}, {-20.0f, 20.0f}, {150.0f, 2500.0f}, {0.2f, 5.0f}, {-20.0f, 15.0f},
    {700.0f, 9000.0f}, {-18.0f, 18.0f}, {1500.0f, 12000.0f}, {-15.0f, 15.0f}, {40.0f, 300.0f}, {-20.0f, 20.0f}, {60.0f, 9000.0f}, {-18.0f, 18.0f},
    {0.0f, 200.0f}, {0.3f, 8.0f}, {-60.0f, 60.0f}};      /* (the fitter's limits: whatever the numbers are, the filters stay sound) */
static uint8_t px_frz_n;                               /* its stages; 0: none loaded */
static inline float *frz_num(void) { return (float *)(void *)px_nam_m.wa; }
static void frz_load(const float *w)
{
    float *v = frz_num();
    for (int i = 0; i < PX_FRZ_NW - 1; i++) {
        const float *l = FRZ_LIM[i < 16 ? i / 4 : i - 12], x = w[1 + i];
        v[i] = x > l[0] ? (x < l[1] ? x : l[1]) : l[0];   /* (not a number: the lower limit) */
    }
    px_frz_n = w[0] > 3.5f ? 4 : 3;
    px_nam_lp_clear();
}
static int nam_load(int m, float *level_db)
{
    const float *w = 0;
    int r48 = 0;                                       /* made at 48 kHz (pxn_load_rate) */
    *level_db = 0.0f;
    px_frz_n = 0;                                      /* (a network takes a frozen amp's memory) */
    const int at = px_nam_at(m);
    if (at >= 0 && at < PX_NAM_NFACT) {
        float *tmp = (float *)rig_r0();
        const uint8_t *b = PXN_FW3[at];
        const float k = 1.0f / (float)(1u << PXN_FQ[at]);
        for (int i = 0; i < PXN_NW; i++, b += 3) tmp[i] = (float)((int32_t)((uint32_t)b[0] << 8 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 24) >> 8) * k;
        w = tmp; *level_db = PXN_FLVL[at];
    }
    else if (at < 0) {
        char nm[12];
        float *tmp = (float *)rig_r0();
        if (px_nam_user(-1 - at, nm, level_db, &r48, tmp)) w = tmp;
    }
    if (!w) { px_nam_m.ready = 0; return -1; }
    const int r = pxn_load_rate(&px_nam_m, w, r48, rig_r0(), RIG_R0_BYTES, px_nam_r1, RIG_R1_BYTES);
    pxn_set_lp(rig_r0() + RIG_R0_BYTES / 4u, PXN_LP_BYTES);
    px_nam_lp_clear();
    return r;
}
/* start-up: the hand-written NAM routines checked (in the ring memory), then, given a clock (ticks), the ways of running
 * the network timed on the first factory model and the fastest kept (pxn_tune). The model is loaded again by the next
 * engine set. */
static uint32_t px_nam_tt[PXN_MODES];
void px_nam_helper(int (*run)(void (*fn)(uint32_t), uint32_t arg), int (*wait)(void)) { pxn_set_helper(run, wait); }
int px_nam_check(uint32_t (*ticks)(void))
{
    const int ok = pxn_selftest(rig_r0());
    px_nam_m.ready = 0;
    if (ticks) {
        float lv;
        if (!nam_load(0, &lv)) pxn_tune(&px_nam_m, ticks, px_nam_tt);
        px_nam_m.ready = 0;
    }
    return ok;
}
uint32_t px_nam_tuned(int mode) { return mode >= 0 && mode < PXN_MODES ? px_nam_tt[mode] : 0; }
/* every model is trimmed to -20 LUFS on the DI clip (its level trim); this puts NAM + the 1x12 at GAIN noon at the fitted
 * amps' -23 LUFS (mean over the factory models, measured by tools/level_presets.py's DI) */
#define PX_NAM_REF_DB (-6.0f)
/* a frozen amp's setup, as rc_amp's: at 50 its settings leave it as it was fitted. GAIN is NAM's, the level going in: as the guitar's own volume, which
 * is what the fit follows */
static void rc_frz(px_engine *e)
{
    const uint8_t *q = e->cur.p[PX_B_AMP];
    const int id = PX_FRZ_AT + q[PX_FRZ_K];
    e->amp_n = 0; e->amp_nam = 1;                      /* (GAIN glides as NAM's does) */
    if ((id != e->nam_idx || !px_frz_n) && px_may_load) {
        float num[PX_FRZ_NW];
        px_nam_m.ready = 0; px_frz_n = 0; e->nam_idx = -1;
        if (q[PX_FRZ_K] >= PX_FRZ_NID || !px_frz_user(q[PX_FRZ_K], num)) return;
        frz_load(num);
        e->nam_idx = id;
    }
    if (!px_frz_n || id != e->nam_idx) return;
    const float sr = e->sr, osr = sr * PX_OVERSAMPLE, *v = frz_num(), *w = v + 16;
    const int n = px_frz_n;
    e->amp_n = n; e->amp_hard = 0;
    for (int i = 0; i < n; i++) {
        e->amp_g[i] = v[i]; e->amp_bias[i] = v[4 + i]; e->amp_boff[i] = amp_triode(v[4 + i]);
        op_lp(&e->amp_lp[i], osr, v[8 + i] * 0.85f); op_hp(&e->amp_hp[i], osr, v[12 + i]);
    }
    e->nam_in_g = powf(10.0f, (f01(q[0]) - 0.5f) * 24.0f * 0.05f);
    bq_highpass(&e->amp_tight, sr, w[0], 0.7f);
    bq_highshelf(&e->amp_bright, sr, w[1], w[2]);
    bq_lowshelf(&e->ts_low, sr, w[3], w[4] + (f01(q[1]) - 0.5f) * 20.0f);
    bq_peak(&e->ts_mid, sr, w[5], w[6], w[7] + (f01(q[2]) - 0.5f) * 16.0f);
    bq_highshelf(&e->ts_high, sr, w[8], w[9] + (f01(q[3]) - 0.5f) * 20.0f);
    bq_highshelf(&e->amp_pres, sr, w[10], w[11]); bq_lowshelf(&e->amp_res, sr, w[12], w[13]); bq_peak(&e->amp_voice, sr, w[14], 0.8f, w[15]);
    e->amp_sagk = w[16] * 0.012f;
    e->amp_envk = 1.0f - expf(-1.0f / (0.1f * sr));
    e->amp_bk = (n >= 4 ? 0.45f : 0.35f) * e->amp_envk;
    e->amp_pw = w[17]; e->amp_pwn = 1.0f / px_tanh(w[17]);
    op_hp(&e->amp_cc, sr, 30.0f);
    e->amp_out = powf(10.0f, w[18] * 0.05f);
}
static void rc_nam(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    const uint8_t *q = p->p[PX_B_AMP];
    float sr = e->sr, lv = 0.0f;
    int m = px_nam_model(q[0]);
    e->amp_n = 0;
    e->amp_nam = 1;
    if ((m != e->nam_idx || !px_nam_m.ready) && px_may_load) {   /* (v38: never on the audio side) */
        if (nam_load(m, &lv)) { e->nam_idx = -1; return; }
        e->nam_idx = m;
        e->nam_out_g = powf(10.0f, (lv + PX_NAM_REF_DB) * 0.05f);
    }
    /* the pedal's input (hard playing ~ -17 dBFS) -> the captures' DI level (x 1 / 0.15), then GAIN +-12 dB */
    e->nam_in_g = (1.0f / 0.15f) * powf(10.0f, (f01(q[1]) - 0.5f) * 24.0f * 0.05f);
    bq_lowshelf(&e->ts_low, sr, 120.0f, (f01(q[2]) - 0.5f) * 20.0f);
    bq_peak(&e->ts_mid, sr, 800.0f, 0.7f, (f01(q[3]) - 0.5f) * 16.0f);
    bq_highshelf(&e->ts_high, sr, 2500.0f, (f01(q[4]) - 0.5f) * 20.0f);
}
/* The network split between the cores by layers. The caller of the engine sets px_nam_lp_on while the second core serves
 * pxn_lp_b (the firmware's lw_job). A block hands its network over and takes the output of the block before, one audio
 * block (64 frames) later: the second core works on the network while this one runs the rest of the chain, instead of the
 * two waiting for each other at every layer. The numbers are the one-core ones, bit for bit (tests/engine/nam_pipe_test.c). */
int px_nam_lp_on, px_nam_lp_fail;
uint32_t px_nam_lp_waited;                             /* ticks this core waited for the other one's network */
static int px_nb_i, px_nb_have;
static uint32_t px_nb_upto;
static void px_nam_lp_clear(void) { pxn_lp_reset(); px_nb_have = 0; px_nam_lp_fail = 0; }
/* the second core stopped in the middle of a block (and is held now): the network from silence */
void px_nam_lp_recover(void) { px_nam_lp_on = 0; pxn_reset(&px_nam_m); px_nam_lp_clear(); }
int px_nam_lp_serve(void) { return px_nam_m.ready ? pxn_lp_b(&px_nam_m) : 0; }   /* (not ready: its queue is the delay's memory now) */
int px_engine_lp_wants(const px_engine *e)             /* (parallel paths: px_engine_part makes the other one as late) */
{
    const px_preset_t *p = &e->run;
    return p->on[PX_B_AMP] && e->amp_nam && px_nam_m.ready && pxn_lp_ok();
}
PX_HOT static __attribute__((noinline)) void nam_pipe(float *b)
{
    float *cur = rig_nb(px_nb_i);
    const float *prev = rig_nb(px_nb_i ^ 1);
    const uint32_t upto = pxn_lp_handed();
    const int have = px_nb_have && px_nb_upto == upto;
    for (int o = 0; o < PX_MAX_BLOCK; o += PXN_N) pxn_lp_a(&px_nam_m, b + o, cur + o);
    const uint32_t t0 = px_clock ? px_clock() : 0u;
    while (!pxn_lp_gave_up() && pxn_lp_before(upto)) {
        PXN_SYNC();
        if (px_nam_lp_on == 2) pxn_lp_b(&px_nam_m);    /* (the host's tests: no second core) */
        else if (pxn_lp_late(t0)) break;
    }
    if (px_clock) px_nam_lp_waited += px_clock() - t0;
    if (pxn_lp_gave_up()) px_nam_lp_fail = 1;
    for (int k = 0; k < PX_MAX_BLOCK; k++) b[k] = have && !px_nam_lp_fail ? prev[k] : 0.0f;
    px_nb_i ^= 1; px_nb_have = 1; px_nb_upto = pxn_lp_handed();
}
/* the NAM block on n samples of e->nam_buf, in place */
PX_HOT static __attribute__((noinline)) void nam_run(px_engine *e, float *b, int n, float trim)
{
    const float gi = e->nam_in_g, go = e->nam_out_g * trim;
    for (int k = 0; k < n; k++) b[k] *= gi;
#if PX_WP4_ERB
    pxn_solo = (uint8_t)!px_wp4_on;                    /* the helper only when CPU0 runs the chain: a job on CPU1 that posted one would wait for itself */
#endif
    if (px_nam_lp_on && n == PX_MAX_BLOCK) nam_pipe(b);
    else {
        while (pxn_lp_b(&px_nam_m)) { }                /* (blocks the split left: none, usually) */
        pxn_process(&px_nam_m, b, b, n);
    }
    for (int k = 0; k < n; k++) b[k] *= go;
    bq_block2(&e->ts_low, &e->ts_mid, b, n);
    bq_block(&e->ts_high, b, n);
}

#include "px_jcm900.h"                                 /* JCM900 B, not a fitted amp */
/* a fitted amp's GAIN at 0..1: its stages' gains and the level that goes with them */
static void amp_gain(px_engine *e, int t, float gain)
{
    if (t == PX_AMP_JCM900B) { jb_gain(e, gain); return; }
    const float userg = 0.3f + gain * gain * 3.2f;
    e->amp_pos = gain;
    for (int i = 0; i < AV[t].n; i++) e->amp_g[i] = AV[t].g[i] * userg;
    /* v36: the level at each GAIN setting, measured (px_trim.h): every amp at the same loudness at noon, +-3 dB
     * over the whole knob, so a clean and a high-gain preset sit together */
    float gi = gain * 10.0f; int i0 = (int)gi; if (i0 > 9) i0 = 9;
    float db = AMP_LVL[t][i0] + (AMP_LVL[t][i0 + 1] - AMP_LVL[t][i0]) * (gi - (float)i0);
    e->amp_out = powf(10.0f, db * 0.05f);
}
static void rc_amp(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    float sr = e->sr, osr = sr * PX_OVERSAMPLE;
    int t = p->type[PX_B_AMP];
    if (t >= PX_AMP_COUNT) t = 0;
    e->amp_nam = 0; e->amp_left = 0;
    if (t == PX_AMP_NAM) { rc_nam(e); return; }
    if (t == PX_AMP_FROZEN) { rc_frz(e); return; }
    if (t == PX_AMP_JCM900B) { rc_jb(e, p->p[PX_B_AMP]); return; }
    const amp_v *v = &AV[t];
    const uint8_t *q = p->p[PX_B_AMP];
    float gain = f01(q[0]);
    e->amp_n = v->n; e->amp_hard = v->hard;
    for (int i = 0; i < v->n; i++) {
        e->amp_bias[i] = v->bias[i];
        e->amp_boff[i] = amp_triode(v->bias[i]);
        op_lp(&e->amp_lp[i], osr, (float)v->lp[i] * 0.85f);      /* tube stage: Miller-cap roll-off */
        op_hp(&e->amp_hp[i], osr, (float)v->hp[i]);      /* coupling cap */
    }
    bq_highpass(&e->amp_tight, sr, (float)v->tight, 0.7f);
    if (v->bright) bq_highshelf(&e->amp_bright, sr, (float)v->bright, (float)v->bright_db * (1.0f - gain));
    else bq_ident(&e->amp_bright);
    bq_lowshelf(&e->ts_low, sr, (float)v->bass, (f01(q[1]) - 0.5f) * 2.0f * (float)v->rb);
    bq_peak(&e->ts_mid, sr, (float)v->mid, (float)v->midq10 * 0.1f, (f01(q[2]) - 0.5f) * 2.0f * (float)v->rm + (float)v->scoop);
    bq_highshelf(&e->ts_high, sr, (float)v->treb, (f01(q[3]) - 0.5f) * 2.0f * (float)v->rt);
    bq_highshelf(&e->amp_pres, sr, (float)v->pres, f01(q[4]) * 7.0f - 1.0f);
    if (v->res_db) bq_lowshelf(&e->amp_res, sr, (float)v->res, (float)v->res_db); else bq_ident(&e->amp_res);
    if (v->vdb) bq_peak(&e->amp_voice, sr, (float)v->vf, 0.8f, (float)v->vdb); else bq_ident(&e->amp_voice);
    e->amp_sagk = (float)v->sag100 * 0.012f;
    e->amp_envk = 1.0f - expf(-1.0f / (0.1f * sr));     /* blocking: ~100 ms (coupling cap x grid leak), once per sample */
    e->amp_bk = (v->n >= 4 ? 0.45f : 0.35f) * e->amp_envk;   /* env is kept pre-scaled by the depth (0.45 / 0.35) */
    e->amp_pw = (float)v->pw10 * 0.1f;
    op_hp(&e->amp_cc, sr, 30.0f);                      /* 0.27: in front of the power amp (amp_run) */
    e->amp_pwn = 1.0f / px_tanh(e->amp_pw);
    amp_gain(e, t, gain);
}

/* cabinet fine structure, one sample: sparse taps on a 64-sample ring + breakup resonators, h[k] = A dec^k sin(kw)
 * = b z^-1 / (1 - a1 z^-1 - a2 z^-2). The state is passed in so the level normalisation can run its own copy. */
PX_INL static inline float cab_detail(const px_cabd *c, float x, float *rb, int *rw, float (*ms)[2])
{
    int w = (*rw - 1) & 63;
    float y = 0.0f, xp;
    *rw = w;
    rb[w] = x;
    for (int k = 0; k < c->nt; k++) y += c->tg[k] * rb[(w + c->ti[k]) & 63];
    xp = rb[(w + 1) & 63];                              /* x[n-1] */
    for (int m = 0; m < PX_CABM; m++) {
        float yn = c->m[m][0] * ms[m][0] + c->m[m][1] * ms[m][1] + c->m[m][2] * xp;
        ms[m][1] = ms[m][0]; ms[m][0] = yn;
        y += yn;
    }
    return y * c->dg;
}

/* a cabinet's whole set (v38: made away from the engine, so that the main loop can make it while the audio plays: its
 * normalisation runs the impulse through 4608 samples, too long for the audio interrupt) */
typedef struct { px_bq f[8]; int n; px_cabd cd; float g; } cab_set;
#include "px_ir.h"
static void cab_make(float sr, const px_preset_t *p, cab_set *o)
{
    int t = p->type[PX_B_CAB] % PX_CAB_COUNT;
    const cab_v *c = &CV[t];
    const uint8_t *q = p->p[PX_B_CAB];
    px_bq *f = o->f;
    px_cabd *cd = &o->cd;
    int n = 0;
    memset(o, 0, sizeof *o);
    if (t == PX_CAB_DI || t == PX_CAB_IR) return;
    float body = (f01(q[0]) - 0.5f) * 10.0f, bright = (f01(q[1]) - 0.5f) * 10.0f, mic = 0.65f + f01(q[2]) * 0.7f;
    bq_highpass(&f[n++], sr, (float)c->hp, (float)c->hpq10 * 0.1f);
    bq_peak(&f[n++], sr, (float)c->bump, 1.0f, (float)c->bump_db + body);
    if (c->d1) bq_peak(&f[n++], sr, (float)c->d1, 1.2f, (float)c->d1db);
    if (c->d2) bq_peak(&f[n++], sr, (float)c->d2, 1.5f, (float)c->d2db);
    if (c->p1) bq_peak(&f[n++], sr, (float)c->p1, 1.4f, (float)c->p1db + bright);
    if (c->p2) bq_peak(&f[n++], sr, (float)c->p2, 1.6f, (float)c->p2db + bright * 0.6f);
    {
        float lq = c->lpq > 0.0f ? c->lpq : 0.9f;      /* the cone's top: the knee's sharpness */
        bq_lowpass(&f[n++], sr, (float)c->lp * mic, lq);
        bq_lowpass(&f[n++], sr, (float)c->lp * mic * 1.15f, lq * (0.8f / 0.9f));
    }
    o->n = n;
    /* fine structure: what a real speaker adds to the smooth curve above. Sparse taps (direct sound, the mic's
     * off-axis comb, the back wave of open cabinets) + the cone's breakup modes as 2-pole resonators: the same
     * impulse response as v25's 128-tap FIR (A dec^k sin kw per mode), without its cost on the pedal. */
    {
        uint32_t rnd = 0x9E3779B9u * (uint32_t)(t + 1);
#define RND() (rnd = rnd * 1664525u + 1013904223u, (float)(rnd >> 8) * (1.0f / 16777216.0f))
        int nt = 0;
        float dc = 0.0f;
        /* mic: two paths across the cone (centre .. edge): an off-axis comb;
         * MIC 100 = cap centre (notch out of band), MIC 0 = cone edge (notch ~6 kHz) */
        float tau = (0.00002f + (1.0f - f01(q[2])) * 0.00006f) * sr;   /* notch from ~25 kHz (centre) to ~6 kHz (edge) */
        int ti = (int)tau; float tf = tau - (float)ti;
        cd->ti[nt] = 0; cd->tg[nt++] = 0.80f;                        /* depth: at most -4.4 dB */
        if (ti == 0) cd->tg[0] += 0.20f * (1.0f - tf); else { cd->ti[nt] = (uint8_t)ti; cd->tg[nt++] = 0.20f * (1.0f - tf); }
        cd->ti[nt] = (uint8_t)(ti + 1); cd->tg[nt++] = 0.20f * tf;
        /* open back: the rear wave comes round, inverted, ~0.8 ms later */
        if (t == PX_CAB_112JN || t == PX_CAB_212BLUE) {
            static const float BW[5] = {-0.01f, -0.025f, -0.03f, -0.025f, -0.01f};
            int d = (int)(0.0008f * sr);
            if (d > 61) d = 61;
            for (int k = 0; k < 5; k++) { cd->ti[nt] = (uint8_t)(d - 2 + k); cd->tg[nt++] = BW[k]; }
        }
        cd->nt = nt;
        for (int k = 0; k < nt; k++) dc += cd->tg[k];
        /* cone breakup: narrow resonances between 1.2 and 6 kHz, fixed per speaker (seeded by the cab): the same 10
         * draws as v25, the PX_CABM strongest kept (the weakest, < 1 dB, were not worth their cost) */
        float mf[10], mq[10], mr[10];
        for (int m = 0; m < 10; m++) {
            mf[m] = 1200.0f * powf(5.0f, RND());
            mq[m] = 5.0f + 7.0f * RND();
            mr[m] = 0.10f + 0.20f * RND();                      /* peaks of +1..+2.5 dB, a few dips */
            if (RND() < 0.25f) mr[m] = -0.6f * mr[m];
        }
        for (int m = 0; m < PX_CABM; m++) {
            int b = m;
            for (int j = m + 1; j < 10; j++) if (px_abs(mr[j]) > px_abs(mr[b])) b = j;
            float fr = mf[b], Q = mq[b], rel = mr[b];
            mf[b] = mf[m]; mq[b] = mq[m]; mr[b] = mr[m];
            float w = 2.0f * PI_F * fr / sr, dec = expf(-PI_F * fr / (Q * sr)), A = rel * 2.0f * PI_F * fr / (Q * sr);
            float a1 = 2.0f * dec * cosf(w), a2 = -dec * dec, bb = A * dec * sinf(w);   /* h[k] = A dec^k sin(kw) */
            cd->m[m][0] = a1; cd->m[m][1] = a2; cd->m[m][2] = bb;
            dc += bb / (1.0f - a1 - a2);
        }
        cd->dg = 1.0f / dc;                                     /* unity at low frequencies: the bass stays as above */
#undef RND
    }
    px_bq g[8];
    float en = 0.0f, rb[64], ms[PX_CABM][2];
    int rw = 0;
    for (int k = 0; k < n; k++) { g[k] = f[k]; bq_reset(&g[k]); }
    memset(rb, 0, sizeof rb); memset(ms, 0, sizeof ms);
    for (int i = 0; i < 4096 + 512; i++) {              /* energy normalisation (filters, then the detail): every */
        float x = (i == 0) ? 1.0f : 0.0f;               /* cab plays at the same level */
        for (int k = 0; k < n; k++) x = bq_run(&g[k], x);
        float y = cab_detail(cd, x, rb, &rw, ms);
        en += y * y;
    }
    o->g = (en > 1e-12f) ? 1.0f / sqrtf(en * 2.0f) : 1.0f;
}
/* px_engine_prepare's store: the last set made, and what it was made for */
static cab_set px_cab_st;
static struct { int ok; float sr; uint8_t type, q[3]; } px_cab_key;
static int cab_key_is(float sr, const px_preset_t *p)
{
    return px_cab_key.ok && px_cab_key.sr == sr && px_cab_key.type == p->type[PX_B_CAB] &&
           !memcmp(px_cab_key.q, p->p[PX_B_CAB], 3);
}
static void rc_cab(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    if (p->type[PX_B_CAB] == PX_CAB_IR) { rc_cab_ir(e); return; }
    static cab_set o;                                  /* (off the stack: 400 bytes) */
    const cab_set *c = &o;
    if (cab_key_is(e->sr, p)) c = &px_cab_st; else cab_make(e->sr, p, &o);
    const int n = c->n;
    e->cab_left = 0;
    if (!n) { e->cab_n = 0; e->cab_firon = 0; return; }
    if (!e->cab_firon) { memset(e->cab_rb, 0, sizeof e->cab_rb); memset(e->cab_ms, 0, sizeof e->cab_ms); e->cab_rw = 0; }
    e->cd = c->cd;
    e->cab_firon = 1;
    e->cab_g = c->g;
    for (int k = 0; k < n; k++) {                      /* new coefficients, the state kept (reset if the chain changed) */
        px_bq f = c->f[k];
        if (e->cab_n == n) { f.z1 = e->cab[k].z1; f.z2 = e->cab[k].z2; } else bq_reset(&f);
        e->cab[k] = f;
    }
    e->cab_n = n;
}

/* A setting of AMP or CAB moved while it plays: the filters glide to it (the knob's small steps never clicked, but a footswitch
 * moves a setting from end to end at once, firmware/px_fsx.h). rig_run() takes the steps. */
#define RIG_GLIDE_N 8                                  /* samples a step */
#define RIG_GLIDE 128                                  /* steps: 23 ms, as the gains */
static px_bq *rig_filter(px_engine *e, int i)
{
    switch (i) {
    case 0: return &e->amp_bright; case 1: return &e->ts_low; case 2: return &e->ts_mid; case 3: return &e->ts_high; case 4: return &e->amp_pres;
    default: return &e->cab[i - 5];
    }
}
static void rig_edit(px_engine *e, int b)
{
    const int from = b == PX_B_AMP ? 0 : 5, was_n = e->cab_n;
    px_bq was[8];
    for (int i = 0; i < 8 && from + i < 13; i++) was[i] = *rig_filter(e, from + i);
    const float pos = e->amp_pos;
    if (b == PX_B_AMP) rc_amp(e); else rc_cab(e);
    if (!e->run.on[b] || (b == PX_B_AMP ? e->amp_nam : (!was_n || e->cab_n != was_n))) return;
    const int to = b == PX_B_AMP ? 5 : 5 + e->cab_n;
    for (int i = from; i < to; i++) { px_bq *f = rig_filter(e, i); e->rig_t[i] = *f; *f = was[i - from]; }
    if (b == PX_B_AMP) { e->amp_left = RIG_GLIDE; e->amp_pos_t = e->amp_pos; amp_gain(e, e->cur.type[PX_B_AMP], pos); } else e->cab_left = RIG_GLIDE;
}

static void rig_prepare(const px_engine *e, const px_preset_t *p)      /* the cabinet's heavy part, away from the audio side */
{
    if (cab_key_is(e->sr, p)) return;
    px_cab_key.ok = 0;
    cab_make(e->sr, p, &px_cab_st);
    px_cab_key.sr = e->sr; px_cab_key.type = p->type[PX_B_CAB]; memcpy(px_cab_key.q, p->p[PX_B_CAB], 3);
    px_cab_key.ok = 1;
}

/* ---- delay and reverb ---- */
/* reverb (v35). FDN: 8 lines (prime lengths at 44.1 kHz, x the type's size), Hadamard feedback, each line with its own
 * low / high frequency decay (Jot); the first 4 lines move slowly (chorus in the tail: no metallic ringing).
 * Plate: J. Dattorro, "Effect Design Part 1" (JAES 1997), lengths at 29761 Hz. Both: Dattorro's input diffusers. */
static const int RV_FDN[8] = {1171, 1373, 1601, 1847, 2111, 2393, 2689, 3011};
static const int RV_DIF[4] = {142, 107, 379, 277};
static const float RV_DIFG[4] = {0.75f, 0.75f, 0.625f, 0.625f};
static const int PL_LEN[8] = {672, 4453, 1800, 3720, 908, 4217, 2656, 3163};
static const int PL_TAP[14] = {266, 2974, 1913, 1996, 1990, 187, 1066, 353, 3627, 1228, 2673, 2111, 335, 121};
static const uint8_t PL_TU[14] = {10, 10, 11, 12, 6, 7, 8, 6, 6, 7, 8, 10, 11, 12};
static const float ER_T[4] = {0.11f, 0.31f, 0.57f, 1.0f};
static const float ER_G[4] = {0.95f, -0.72f, 0.5f, -0.33f};
typedef struct { float size, pre_ms, er, er_ms, mod, rt0, rt1, hf0, hf1, out; } rv_def;
static const rv_def RVD[PX_REV_COUNT] = {
    /* size  pre   ER  ER ms mod (samples at 44.1 kHz)  RT min +range  HF decay ratio  output */
    {0.30f,  4, 0.70f, 25,  4, 0.3f, 0.9f,  0.15f, 0.60f, 0.502f},   /* ROOM */
    {0.85f, 18, 0.35f, 60, 20, 1.2f, 2.8f,  0.15f, 0.60f, 0.475f},   /* HALL */
    {1.35f, 35, 0.25f, 90, 24, 3.0f, 7.0f,  0.12f, 0.55f, 0.393f},   /* CATHEDRAL */
    {1.0f,   0, 0.0f,   0, 16, 0.6f, 4.4f,  0.0f,  0.0f,  1.478f},   /* PLATE (size: Dattorro's) */
    {0.40f,  0, 0.0f,   0,  2, 1.5f, 2.5f,  0.10f, 0.40f, 0.279f},   /* SPRING */
    {1.0f,  25, 0.0f,   0, 20, 2.0f, 6.0f,  0.20f, 0.60f, 0.368f},   /* SHIMMER */
    {0.55f,  3, 0.50f, 30,  8, 2.5f, 0.0f,  0.30f, 0.50f, 0.468f},   /* GATED */
    {1.35f, 30, 0.0f,   0, 28, 6.0f, 14.0f, 0.10f, 0.50f, 0.368f}};  /* AMBIENT */
static void rc_delay(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    float sr = e->sr * 0.5f;                           /* v40: the line's rate (half rate, as the stock delays): ticks */
    const float lpmax = 0.45f * sr;                    /* (the filters in the loop stay below its Nyquist) */
    const uint8_t *q = p->p[PX_B_DELAY];
    int t = p->type[PX_B_DELAY] % PX_DLY_COUNT;
    float len = dly_ms(t, q[0]) * 0.001f * sr;
    if (len > (float)(e->dly_n - 600)) len = (float)(e->dly_n - 600);
    if (e->dly_len < 1.0f || e->dly_type != t) { e->dly_len = len; e->rev_cnt = 0; e->rev_start = e->dly_w; }
    e->dly_type = t;
    e->dly_tgt = len;
    e->dly_fb = f01(q[1]) * 0.95f;
    e->dly_satn = 1.0f;
    e->dly_mix = f01(q[2]);
    e->dly_wow = 0.0f; e->dly_flut = 0.0f; e->dly_sat = 0.0f; e->dly_q = 0.0f; e->dly_mod = 0.0f;
    e->dly_inc = 0.7f / sr; e->dly_inc2 = 8.0f / sr;
    float tone = f01(q[3]), lp;
    /* (depths in ticks: half the samples they were at the full rate, the same times) */
    switch (t) {
    case PX_DLY_DIGITAL: case PX_DLY_DUAL:
        lp = 3000.0f + tone * 13000.0f;
        bq_lowpass(&e->dly_lp, sr, lp < lpmax ? lp : lpmax, 0.7f); bq_highpass(&e->dly_hp, sr, 40.0f, 0.7f); break;
    case PX_DLY_ANALOG:                                /* bucket brigade: dark repeats that saturate */
        bq_lowpass(&e->dly_lp, sr, 1500.0f + tone * 2000.0f, 0.7f); bq_highpass(&e->dly_hp, sr, 80.0f, 0.7f);
        e->dly_sat = 1.0f; e->dly_mod = 0.75f; break;
    case PX_DLY_MEMORY:                                /* analog with modulated repeats */
        bq_lowpass(&e->dly_lp, sr, 2800.0f, 0.7f); bq_highpass(&e->dly_hp, sr, 80.0f, 0.7f);
        e->dly_sat = 1.0f; e->dly_inc = (0.5f + f01(q[3]) * 4.5f) / sr; e->dly_mod = 1.0f + f01(q[4]) * 0.004f * sr; break;
    case PX_DLY_TAPE:                                  /* tape echo: wow 0.7 Hz + flutter 8 Hz */
        bq_lowpass(&e->dly_lp, sr, 4000.0f + tone * 4000.0f, 0.7f); bq_highpass(&e->dly_hp, sr, 120.0f, 0.7f);
        e->dly_sat = 2.0f; e->dly_wow = 0.5f + f01(q[4]) * (len * 0.004f + 3.0f); e->dly_flut = f01(q[4]) * 1.5f; break;
    case PX_DLY_SPACE: {                               /* 3 playback heads 1:2:3 */
        static const uint8_t HM[7] = {1, 2, 4, 3, 6, 5, 7};
        int h = HM[(int)(tone * 6.99f)], nh = (h & 1) + ((h >> 1) & 1) + ((h >> 2) & 1);
        e->dly_heads = h; e->dly_hn = 1.0f / sqrtf((float)nh); e->dly_hf = 1.0f / (float)nh;
        bq_lowpass(&e->dly_lp, sr, 4500.0f, 0.7f); bq_highpass(&e->dly_hp, sr, 150.0f, 0.7f);
        e->dly_sat = 2.0f; e->dly_wow = 0.5f + f01(q[4]) * (len * 0.003f + 2.5f); e->dly_flut = f01(q[4]) * 1.25f;
    } break;
    case PX_DLY_REVERSE:
        bq_lowpass(&e->dly_lp, sr, 9000.0f < lpmax ? 9000.0f : lpmax, 0.7f); bq_highpass(&e->dly_hp, sr, 60.0f, 0.7f);
        e->rev_xf = 1.0f / (0.01f * sr); break;
    default:                                           /* lo-fi: few bits, narrow band, wobbly */
        bq_lowpass(&e->dly_lp, sr, 4000.0f - tone * 2000.0f, 0.9f); bq_highpass(&e->dly_hp, sr, 300.0f, 0.7f);
        e->dly_q = powf(2.0f, 11.0f - tone * 6.0f); e->dly_wow = 2.0f + tone * 4.0f; e->dly_inc = 0.5f / sr; e->dly_sat = 1.5f; break;
    }
    if (e->dly_sat > 0.0f) {                           /* saturating loop: tops out at 1.08 = self-oscillation, like the real units */
        e->dly_sat = 1.0f + e->dly_sat * 0.5f;         /* drive into the loop clipper */
        e->dly_satn = 1.0f / e->dly_sat;
        float f = f01(q[1]);
        e->dly_fb = f < 0.85f ? f * 0.95f : 0.8075f + (f - 0.85f) * 1.817f;
    }
}
/* the reverb's memory, laid out for type t (only when the type changes: the lines are cleared) */
static void rv_layout(px_engine *e, int t, float srs)
{
    const rv_def *v = &RVD[t];
    int n[13];
    float f = 1.0f;
    e->rv_alg = t == PX_REV_PLATE;
    for (int pass = 0; pass < 2; pass++) {
        float k = e->rv_alg ? srs * f * (44100.0f / 29761.0f) : srs * f * v->size;
        float kd = srs * f * (44100.0f / 29761.0f) * (e->rv_alg ? 1.0f : (v->size < 1.0f ? 0.4f + 0.6f * v->size : 1.0f));
        int pre = (int)(v->pre_ms * 0.001f * 44100.0f * srs) + 1, span = (int)(v->er_ms * 0.001f * 44100.0f * srs);
        e->rv_pd = pre;
        e->rv_ner = v->er > 0.0f ? 4 : 0;
        for (int j = 0; j < 4; j++) { e->rv_ert[j] = pre + (int)(ER_T[j] * (float)span); e->rv_erg[j] = ER_G[j] * v->er; }
        n[0] = pre + span + 2;
        for (int i = 0; i < 4; i++) { n[1 + i] = (int)((float)RV_DIF[i] * kd) + 1; e->rv_dg[i] = RV_DIFG[i]; }
        e->rv_mdep = (e->rv_alg ? 16.0f * (44100.0f / 29761.0f) : v->mod) * srs;
        int ext = (int)(2.0f * e->rv_mdep) + 3;          /* room for the modulation and the interpolation */
        for (int i = 0; i < 8; i++) {
            float d = (float)(e->rv_alg ? PL_LEN[i] : RV_FDN[i]) * k;
            int mod = e->rv_alg ? (i == 0 || i == 4) : i < 4;
            e->rv_d[5 + i] = d;
            n[5 + i] = (int)d + (mod ? ext : 0);
        }
        int tot = 0;
        for (int u = 0; u < 13; u++) tot += n[u] + 1;
        if (tot <= PX_RV_M) break;
        f = (float)PX_RV_M / (float)tot * 0.98f;           /* (above 44.1 kHz only) shorter lines */
    }
    int b = 0;
    for (int u = 0; u < 13; u++) { e->rv_b[u] = b; e->rv_n[u] = n[u]; b += n[u] + 1; }   /* a unit lives n + 1 slots */
    for (int j = 0; j < 14; j++) {
        int tp = (int)((float)PL_TAP[j] * srs * (44100.0f / 29761.0f));
        e->rv_tap[j] = tp < n[PL_TU[j]] ? tp : n[PL_TU[j]] - 1;
    }
    memset(e->rv_m, 0, RIG_RV_BYTES);
    for (int i = 0; i < 8; i++) e->rv_s[i] = 0.0f;
    e->rv_fl = e->rv_fr = 0.0f;
    e->rv_inc1 = (e->rv_alg ? 1.0f : 0.53f) / (srs * 44100.0f);
    e->rv_inc2 = 0.79f / (srs * 44100.0f);
    e->rv_lay = t + 1;
}
#ifndef SHIM_K
#define SHIM_K 0.8f                                    /* shimmer: octave fed back (v35: about as much as v34) */
#endif
static void rc_reverb(px_engine *e)
{
    const px_preset_t *p = &e->cur;
    float sr = e->sr;
    const uint8_t *q = p->p[PX_B_REVERB];
    int t = p->type[PX_B_REVERB] % PX_REV_COUNT;
    const rv_def *v = &RVD[t];
    float d = f01(q[0]), tone = f01(q[1]);
    e->rv_shim = 0.0f; e->rv_gate = 0; e->sp_on = 0;
    if (t == PX_REV_SPRING) { e->sp_on = 1; e->sp_a = 0.5f + f01(q[3]) * 0.25f; }
    if (t == PX_REV_SHIMMER) e->rv_shim = f01(q[3]) * SHIM_K;
    if (t == PX_REV_GATED) { e->rv_gate = 1; e->rv_hold = (0.15f + d * 0.45f) * sr; e->rv_gate_rel = onepole_k(sr, 0.02f); }
    e->rv_sr = sr * 0.5f;                              /* the tank runs at half rate (tails need no more than 11 kHz) */
    if (e->rv_lay != t + 1) rv_layout(e, t, e->rv_sr / 44100.0f);
    float rt = v->rt0 + d * v->rt1;
    sr = e->rv_sr;
    if (e->rv_alg) {                                   /* plate: 4 decay gains per trip round the tank */
        float loop = 0.0f;
        for (int i = 0; i < 8; i++) loop += e->rv_d[5 + i];
        loop += e->rv_mdep * 2.0f;
        e->rv_dec = powf(10.0f, -3.0f * loop / (4.0f * rt * sr));
        float dd = e->rv_dec + 0.15f;
        e->rv_dd2 = dd < 0.25f ? 0.25f : (dd > 0.5f ? 0.5f : dd);
        e->rv_damp = 0.05f + (1.0f - tone) * 0.3f;
        e->rv_bw = 0.9995f;
    } else {                                           /* FDN: decay time per line at low frequencies and at 4 kHz */
        float rth = rt * (v->hf0 + v->hf1 * tone), c = cosf(2.0f * PI_F * 4000.0f / sr);
        for (int i = 0; i < 8; i++) {
            float L = e->rv_d[5 + i] + (i < 4 ? e->rv_mdep : 0.0f);
            float g = powf(10.0f, -3.0f * L / (rt * sr)), r = powf(10.0f, -3.0f * L / (rth * sr)) / g;
            /* one pole g (1 - p) / (1 - p z^-1): |H(4 kHz)| / H(0) = r  ->  (1-r^2) p^2 - 2 (1 - r^2 c) p + (1-r^2) = 0 */
            float r2 = r * r, A = 1.0f - r2, B = 1.0f - r2 * c, pl = 0.0f;
            if (A > 1e-6f) pl = (B - sqrtf(B * B - A * A)) / A;
            e->rv_p[i] = pl;
            e->rv_g[i] = g * (1.0f - pl);
        }
    }
    e->rv_in = 0.25f;
    e->rv_out = v->out;
    e->rv_mix = f01(q[2]);
    /* v40: the low cut after the tank runs at its rate (the stock reverbs' post too); TONE stays at the full rate */
    bq_highpass(&e->rv_hp, sr, t == PX_REV_SPRING ? 120.0f : 50.0f, 0.7f);
    sr = e->sr;
    if (t == PX_REV_SPRING) bq_lowpass(&e->rv_tone, sr, 2500.0f + tone * 2500.0f, 0.8f);
    else bq_lowpass(&e->rv_tone, sr, 3000.0f + tone * 9000.0f, 0.7f);
    e->sh_k = onepole_k(sr, 1.0f / (2.0f * PI_F * 5000.0f));
    e->sh_hk = onepole_k(sr, 1.0f / (2.0f * PI_F * 300.0f));
}


static void rig_dly_clear(px_engine *e)
{
    memset(e->dly_buf, 0, (unsigned)(e->dly_n + 3) * 2u);
    e->dly_w = e->rev_start = e->rev_cnt = e->dly_tick = 0;
    e->dly_xa = e->dly_y0 = e->dly_y1 = e->dly_dp = e->dly_env = e->dly_len = 0.0f;
    memset(&e->dly_hbd, 0, sizeof e->dly_hbd); memset(&e->dly_hbu, 0, sizeof e->dly_hbu);
    bq_reset(&e->dly_lp); bq_reset(&e->dly_hp);
}
static void rig_rv_clear(px_engine *e)                 /* (rc_reverb lays the ring out again, cleared) */
{
    e->rv_lay = 0; e->rv_tick = 0; e->rv_xa = e->rv_y0 = e->rv_y1 = e->rv_env = e->sh_out = e->sh_lp = e->sh_hp = 0.0f;
    memset(&e->rv_hbd, 0, sizeof e->rv_hbd); memset(&e->rv_hbu, 0, sizeof e->rv_hbu); memset(e->sp_z, 0, sizeof e->sp_z);
    if (e->ir_h != (void *)px_sh_buf) memset(px_sh_buf, 0, sizeof px_sh_buf);
    bq_reset(&e->rv_hp); bq_reset(&e->rv_tone);
}
/* The fitted amps' oversampling buffers: a piece of the network's rings, which nothing else but USER IR (behind them) uses while the AMP type is not NAM
 * (rig_layout loads the model again when it is). Not the drives' (px_os_*): with the chain's end on the second core
 * (px_tail_*) an amp there and a drive here run at the same time. */
#define AMP_OS_BYTES ((PX_OVERSAMPLE + 6) * PX_MAX_BLOCK * 4u)
#define AMP_OS_U ((float *)(void *)px_nam_r1)
#define AMP_OS_M (AMP_OS_U + PX_OVERSAMPLE * PX_MAX_BLOCK)
#define AMP_OS_D (AMP_OS_M + 2 * PX_MAX_BLOCK)
typedef char px_amp_os_room[AMP_OS_BYTES + IR_W_BYTES + IR_H_BYTES <= RIG_R1_BYTES ? 1 : -1];
typedef char px_ir_h_room[IR_H_BYTES <= sizeof px_sh_buf ? 1 : -1];
static void rig_layout(px_engine *e, const px_preset_t *p)              /* who has the arena: before px_recalc, never on the audio side */
{
    const int nam = p->type[PX_B_AMP] == PX_AMP_NAM, ir = p->type[PX_B_CAB] == PX_CAB_IR, was = e->arena;
    e->sh_buf = px_sh_buf;
    e->rv_m = (int16_t *)(void *)px_arena;
    e->arena = (uint8_t)(nam + 1);
    if (e->arena != was) {
        px_nam_m.ready = 0; px_frz_n = 0; e->nam_idx = -1;
        px_nam_lp_clear();                             /* (blocks the split left: their queue goes with the memory) */
    }
    unsigned at = RIG_RV_BYTES + (nam ? RIG_NAM_BYTES : 0u);
    void *w = 0, *h = 0;                               /* USER IR's memory (px_ir.h) */
    if (ir && !nam) { w = px_nam_r1 + AMP_OS_BYTES / 4u; h = (char *)w + IR_W_BYTES; }
    else if (ir) {
        w = (char *)px_arena + at; at += IR_W_BYTES;
        if (p->type[PX_B_REVERB] == PX_REV_SHIMMER) { h = (char *)px_arena + at; at += IR_H_BYTES; } else h = px_sh_buf;
    }
    if (h != e->ir_h && e->ir_h == (void *)px_sh_buf) memset(px_sh_buf, 0, sizeof px_sh_buf);   /* (SHIMMER's again) */
    if (w != e->ir_w || h != e->ir_h || e->arena != was) { e->ir_slot = -1; e->ir_ok = 0; }
    e->ir_w = w; e->ir_h = h;
    int16_t *const d = (int16_t *)(void *)((char *)px_arena + at);
    if (e->arena == was && e->dly_buf == d) return;
    e->dly_buf = d;
    e->dly_n = (int)((PX_ARENA_BYTES - at) / 2u) - 3;
    if (e->dly_n > PX_DLY_N) e->dly_n = PX_DLY_N;
    rig_dly_clear(e);
}
