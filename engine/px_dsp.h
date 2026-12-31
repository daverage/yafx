/* OpenPocket — guitar sound engine for the Donner Pocket X / M-Vave (JieLi AC791N)
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * px_dsp.h — a preset = 10 blocks; each block has a TYPE, an ON/OFF state and 5 settings 0..100.
 * The UI and the engine share exactly this structure.
 *
 *   default order: IN -> GATE -> BOOST -> DYNAMICS -> PITCH -> SYNTH -> FILTER -> DRIVE -> SPECIAL FX -> EQ -> MOD -> OUT
 *   v29: each preset carries its own block order (order[]). v70: no amp, cabinet, drive or NAM. v75: 10 blocks (BST, the pre / boost block, after the gate by default).
 *   v99: DELAY and REVERB removed; their two places are DRIVE / FUZZ and FILTER.
 *
 * Models are voiced from published circuit analyses (ElectroSmash, Electric Druid, Rob Robinette,
 * Duncan Amps, Celestion/Jensen datasheets, Boss/Roland/Ampeg manuals...) — see docs/SOUNDS-AND-CONTROLS.md.
 * Names evoke the models they are inspired by, without using any brand.
 * Single-precision float (AC791N FPU); minimal libm: sinf/cosf/expf/logf/powf/sqrtf (firmware/px_math.c).
 */
#ifndef PX_DSP_H
#define PX_DSP_H

#include <stdint.h>
#include "px_enhance.h"
#include "wp10/px_tdshift.h"                         /* WP10 DOWN TUNE (host and firmware: built only with -DPX_DROPTUNE) */
#include "px_pedals.h"                                /* the analogue pedal circuit models (RANGEMASTER, ...) */                                /* SFX ENHANCE's state (the engine holds one) */
#include "px_range_master.h"
#include "px_bmboost.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef PX_SR
#define PX_SR 44100.0f
#endif
#ifndef PX_OVERSAMPLE
#define PX_OVERSAMPLE 4
#endif
#define PX_MAX_BLOCK 64

/* --------------------------------------------------------------- blocks --- */
/* the blocks, listed by id (the preset's order[] gives the signal order). v75 appended BST; v99 gave DELAY's and REVERB's ids (7, 8) to
 * DRIVE / FUZZ and FILTER, so a preset is still 10 blocks. */
enum { PX_B_GATE, PX_B_COMP, PX_B_PITCH, PX_B_SYN, PX_B_SFX, PX_B_EQ, PX_B_MOD, PX_B_DRIVE, PX_B_FILTER,
       PX_B_BST, PX_B_AMP, PX_B_CAB, PX_B_DELAY, PX_B_REVERB, PX_NBLK };   /* v75: BST (PRE / BOOST) is appended last, so older presets keep their indices; it is processed where the preset's order puts it (by default after the gate) */
enum { PX_BST_RANGEMASTER_LEGACY, PX_BST_EPBOOST, PX_BST_MAXIMIZER, PX_BST_VOXWAH, PX_BST_ENHANCE, PX_BST_FUZZFACE,
       PX_BST_ACOUSTIC, PX_BST_SIGNATURE, PX_BST_RANGEMASTER, PX_BST_BMBOOST, PX_BST_COUNT };   /* stored BOOST / PREAMP type IDs (v99: VOXWAH and FUZZFACE reserved) */
enum { PX_DRV_FUZZFACE, PX_DRV_OCTFUZZ, PX_DRV_ACOUSTIC,
       PX_DRV_X_CONTINUUM,                              /* reserved: CONTINUUM (0.9.0 .. 0.19.15), one amp in the place of the AMP block, which is back */
       PX_DRV_X_CONTINUUM2,                             /* reserved: CONTINUUM 2 (0.12.0 .. 0.15.0; the web app's conversion made it CONTINUUM) */
       PX_DRV_TS9, PX_DRV_KLON, PX_DRV_M77, PX_DRV_HM2,   /* the original firmware's fitted drives (engine/px_rig.h) */
       PX_DRV_RODENT, PX_DRV_MUFF, PX_DRV_CRUNCH, PX_DRV_MONARCH,   /* ported from open source (engine/px_rodent.h, px_muff.h, px_crunch.h, px_monarch.h) */
       PX_DRV_COUNT };   /* v99 DRIVE / FUZZ: FUZZ FACE (was BST), POLY OCT FUZZ (was SYN), ACOUSTIC DRIVE (was SFX) */
enum { PX_FLT_VOXWAH, PX_FLT_ENVWAH, PX_FLT_AUTOWAH, PX_FLT_TALKBOX, PX_FLT_FOOTWAH, PX_FLT_COUNT };      /* v99 FILTER: FIXED WAH (was BST), ENVELOPE WAH, AUTO WAH (were SFX) */
#define PX_NPAR 5

enum { PX_GATE_NORMAL,
       PX_GATE_X_SUPPRESSOR,                            /* reserved: NOISE SUPPRESSOR with its own HUM (up to 0.15.0; the web app's conversion makes it NOISE SUPPRESSOR, HUM is global now) */
       PX_GATE_X_NR,                                    /* reserved: NOISE REDUCER (0.10.0 .. 0.12.0; the web app's conversion makes it NOISE SUPPRESSOR) */
       PX_GATE_TIGHT, PX_GATE_SUPPRESSOR, PX_GATE_COUNT };
enum { PX_CMP_SQUASH, PX_CMP_STUDIO, PX_CMP_OPTO, PX_CMP_SWELL, PX_CMP_VALVE, PX_CMP_COUNT };
enum { PX_PIT_OCTAVER, PX_PIT_WHAMMY, PX_PIT_HARMONY, PX_PIT_DETUNE, PX_PIT_POLYOCT_HQ,
       PX_PIT_LOWEST_HQ,
       PX_PIT_POLYSHIFT,                                /* retired v106: POLY SHIFTER (the web app's conversion makes it PITCH SHIFT) */
       PX_PIT_DROP,                                     /* retired Drop Tune ID, kept for saved presets */
       PX_PIT_POG_HQ,                                   /* v98: POG OCTAVE HQ, POLY OCTAVE HQ's bank with a POG-inspired CHARACTER (docs/research/POG-OCTAVE.md) */
       PX_PIT_POLY2_HQ,                                 /* v104: POLY OCTAVE: POG's +1 and -1 voicing at CHARACTER 0, with RANGE and OCT -2 (no OCT +2) */
       PX_PIT_DROPTUNE,                                 /* retired v106: WP10 DOWN TUNE (the web app's conversion makes it PITCH SHIFT) */
       PX_PIT_PROPITCH,                                 /* v106 PITCH SHIFT: the whole signal -12..+12 semitones (FINE cents) on the low-latency time-domain engine (engine/wp10/px_tdshift.h) */
       PX_PIT_BASS,                                     /* BASS SIM: a guitar as an electric bass, PITCH SHIFT's engine an octave down and a bass's response (engine/px_bsim.h) */
       PX_PIT_SMARTHARM,                                /* 0.17.1 SMART HARMONY: a harmonizer that tracks the note and keeps the interval in KEY and SCALE (engine/px_sharm.h) */
       PX_PIT_HARMONY2,                                 /* 0.17.1 HARMONIZER with 7ths (13 intervals); the 10-interval id PX_PIT_HARMONY is retired (the web app's conversion moves it here, same interval) */
       PX_PIT_COUNT };
/* Type ids are stored in presets, so they are never renumbered or reused. A RESERVED id belongs to a removed effect (v99: its code is
 * gone): its name is "" (px_type_retired), the engine bypasses it, the UI and MIDI skip it, and a saved preset keeps its stored
 * settings until the user picks a new type. New types are appended before the _COUNT. */
enum { PX_SFX_AUTOWAH, PX_SFX_LFOWAH,                /* reserved (v99: FILTER) */
       PX_SFX_RING, PX_SFX_CRUSH, PX_SFX_SLICER, PX_SFX_LOFI,
       PX_SFX_SYNTH,                                   /* reserved (v99: SYNTH SQUARE SYNTH) */
       PX_SFX_SYNTH_HQ,                                /* reserved (SQUARE SYNTH HQ) */
       PX_SFX_APPLAUSE,                                /* reserved */
       PX_SFX_ENHANCE, PX_SFX_RANGEMASTER, PX_SFX_EPBOOST, PX_SFX_MAXIMIZER,   /* reserved: v75 moved them to the BST block (the web app's conversion) */
       PX_SFX_ACOUSTIC,                                /* reserved (v99: DRIVE) */
       PX_SFX_PULSE, PX_SFX_CHIP, PX_SFX_CROSS, PX_SFX_FORMANT, PX_SFX_CROSS_SAW, PX_SFX_CROSS_TRI, PX_SFX_CROSS_OSC,   /* reserved */
       PX_SFX_ACSIM,                                   /* v101: ACOUSTIC SIM, an electric guitar as a miked steel-string acoustic (engine/px_acsim.h, docs/ACOUSTIC_SIM.md) */
       PX_SFX_FEEDBACK,                                /* 0.19.3: FEEDBACK, a real feedback loop on the played note (engine/px_feedback.h, docs/research/FEEDBACK-LOOP-PROTOTYPE.md) */
       PX_SFX_COUNT };
/* SYNTH block type ids: 0..15 and 17..33 are the reserved catalogue of the removed tracker synths (v29..v97); 16 (POLY OCT FUZZ) is reserved since v99 (DRIVE) */
enum { PX_SYN_X_ORGAN, PX_SYN_X_CHURCH, PX_SYN_X_STRINGS, PX_SYN_X_CHOIR, PX_SYN_X_MONO, PX_SYN_X_PWM,
       PX_SYN_X_12STR, PX_SYN_X_ACOUSTIC, PX_SYN_X_SITAR, PX_SYN_X_BARI, PX_SYN_X_BRASS, PX_SYN_X_STRINGS_HQ,
       PX_SYN_X_CHOIR_HQ, PX_SYN_X_ORGAN_HQ, PX_SYN_X_CHURCH_HQ, PX_SYN_X_BASS_HQ,
       PX_SYN_OCT_FUZZ,
       PX_SYN_X_TRUMPET, PX_SYN_X_CELLO, PX_SYN_X_CELLO_SECTION, PX_SYN_X_STRING_MACHINE,
       PX_SYN_X_PULSE_POLY, PX_SYN_X_SAW_POLY, PX_SYN_X_ARCADE_POLY, PX_SYN_X_FM_POLY,
       PX_SYN_X_STRING_ENS, PX_SYN_X_BRASS_ENS, PX_SYN_X_STRING_DUO,
       PX_SYN_X_ANALOG, PX_SYN_X_ARCADE, PX_SYN_X_ARCADE_SPLIT, PX_SYN_X_INSTRUMENT, PX_SYN_X_ENSEMBLE, PX_SYN_X_CHOIR2,
       PX_SYN_ORGAN,                                   /* BANK ORGAN, retired in 0.14.0: HAMMOND */
       /* waveform-following synths, nothing estimates a note (engine/px_banksyn.h) */
       PX_SYN_BS_STRINGS, PX_SYN_BS_CHOIR, PX_SYN_BS_BRASS, PX_SYN_BS_PIPE,   /* retired in 0.14.0: ENSEMBLE and CHOIR (the web app's conversion) */
       PX_SYN_X_BS_TWELVE, PX_SYN_X_BS_BELL, PX_SYN_X_BS_SAW, PX_SYN_X_BS_PULSE, PX_SYN_X_BS_SUBBASS, PX_SYN_X_BS_ANALOG,   /* reserved */
       PX_SYN_SQ_BRASS, PX_SYN_SQ_BASS, PX_SYN_SQ_FLUTE,
       PX_SYN_BS_STRINGS_OCT, PX_SYN_BS_CHOIR_OCT,     /* retired in 0.14.0: ENSEMBLE and CHOIR with their OCTAVE up */
       PX_SYN_BS_ARCADE,                               /* v98 ARCADE: a polyphonic chip voice on the bank */
       PX_SYN_HAMMOND,                                 /* the first HAMMOND, retired in 0.14.0: PX_SYN_HAMMOND2, the same knobs */
       PX_SYN_SQUARE,                                  /* v99: SQUARE SYNTH, moved from SPECIAL FX (the same sound) */
       PX_SYN_ENSEMBLE,                                /* strings, brass, pipe organ, its mixture or bagpipes on a VOICE knob (replaces STRINGS, STRINGS OCTAVE, BRASS, PIPE ORGAN) */
       PX_SYN_CHOIR,                                   /* a choir whose vowels are vowels (replaces CHOIR PAD, CHOIR OCTAVE) */
       PX_SYN_HAMMOND2,                                /* HAMMOND: a tonewheel organ on the pads' bank, 36 bands on both cores: percussion, valve drive, its own Leslie */
       PX_SYN_MONO,                                    /* MONO SYNTH: a pitch tracker and oscillators of its own (engine/px_mono.h); replaces SQ BRASS, SQ BASS, SQ FLUTE, SQUARE SYNTH */
       PX_SYN_COUNT };
/* does this SYNTH type run? (1: a live type; 0: reserved, or an id beyond the catalogue: both are bypassed) */
static inline int px_syn_runs(int t)
{
    return t == PX_SYN_BS_ARCADE || (t > PX_SYN_SQUARE && t < PX_SYN_COUNT);
}
int         px_type_retired(int blk, int type);        /* 1: a tombstone (the UI skips it, the engine bypasses it) */
int         px_nlive(int blk);                         /* the types that are not tombstones (MIDI's model slices count only these) */
int         px_live_type(int blk, int i);              /* the i-th live type's id (0..px_nlive-1) */
int         px_live_index(int blk, int type);          /* a live type's place among the live types; 0 for a tombstone */
enum { PX_EQ_5BAND, PX_EQ_GEQ, PX_EQ_PARAM, PX_EQ_COUNT };
enum { PX_MOD_CHORUS, PX_MOD_DIMENSION, PX_MOD_FLANGER, PX_MOD_PHASE90, PX_MOD_STONE, PX_MOD_UNIVIBE,
       PX_MOD_OPTOTREM, PX_MOD_BIASTREM, PX_MOD_HARMTREM, PX_MOD_ROTARY, PX_MOD_VIBRATO, PX_MOD_COUNT };

/* the original firmware's blocks (engine/px_rig.h) */
enum { PX_AMP_TWIN, PX_AMP_AC15, PX_AMP_JCM900, PX_AMP_JCM2000, PX_AMP_MARK4, PX_AMP_SHIRLEY, PX_AMP_PROMOD, PX_AMP_5150,
       PX_AMP_NFIT, PX_AMP_NAM = PX_AMP_NFIT,
       PX_AMP_FROZEN,
       PX_AMP_JCM900B, PX_AMP_COUNT };                  /* 8 fitted amps, then NAM A2-Lite: MODEL, GAIN, BASS, MID, TREBLE; then a frozen chain: GAIN, BASS, MID, TREBLE; 0.27: JCM900's lead channel, from its circuit (px_jcm900.h) */
enum { PX_CAB_112JN, PX_CAB_212BLUE, PX_CAB_412GB, PX_CAB_412T75, PX_CAB_412V30, PX_CAB_112CREAM, PX_CAB_DI,
       PX_CAB_IR,                                      /* USER IR (px_ir.h): SLOT, LOW CUT, HIGH CUT, LEVEL */
       PX_CAB_COUNT };
enum { PX_DLY_DIGITAL, PX_DLY_ANALOG, PX_DLY_MEMORY, PX_DLY_TAPE, PX_DLY_SPACE, PX_DLY_REVERSE, PX_DLY_LOFI, PX_DLY_DUAL, PX_DLY_COUNT };
enum { PX_REV_ROOM, PX_REV_HALL, PX_REV_CATHEDRAL, PX_REV_PLATE, PX_REV_SPRING, PX_REV_SHIMMER, PX_REV_GATED, PX_REV_AMBIENT, PX_REV_COUNT };
#define PX_NAM_NFACT 4
#define PX_NAM_NUSER 19                                /* the user's captures (firmware/px_models.h) */
#define PX_NAM_N (PX_NAM_NFACT + PX_NAM_NUSER)
int  px_nam_model(int v);                              /* the MODEL knob (0..100) <-> a model */
int  px_nam_knob(int model);
int  px_nam_at(int model);                             /* a model: a built-in one (0 .. PX_NAM_NFACT - 1), or -1 - slot; another number for neither */
int  px_nam_name(int model, char *buf12);
int  px_nam_user(int slot, char *name12, float *level_db, int *timing, float *w);   /* a user's capture, from the firmware: 0 = none; w: 0, or room for its weights; timing 1 = made at 48 kHz */
/* USER IR: the user's cabinet impulse responses, PX_IR_LEN taps at 44.1 kHz (11.6 ms) in the firmware's slots (firmware/px_irs.h) */
#define PX_IR_N 21
#define PX_IR_LEN 512
int  px_ir_slot(int v);                                /* the SLOT knob (0..100) -> a slot */
int  px_ir_name(int slot, char *buf12);                /* 0: the slot is empty */
int  px_ir_user(int slot, char *name12, float *h);     /* from the firmware: 0 = none; h: 0, or room for the PX_IR_LEN taps */
/* FROZEN (px_rig.h rc_frz): its fifth setting is no control, it says which numbers the patch plays: an id, or PX_FRZ_NONE. The pedal's own list and MIDI leave the
 * type out (only the web editor makes one), and nothing but a whole preset or the editor changes the id */
#define PX_FRZ_NW 36
#define PX_FRZ_NID 60
#define PX_FRZ_NONE 100
#define PX_FRZ_K 4
#define PX_FRZ_AT 256                                  /* the engine's nam_idx for them, after the networks' */
int  px_frz_user(int id, float *w);                    /* those numbers, from the firmware (firmware/px_frozen.h): PX_FRZ_NW floats; 0 = there are none */
static inline int px_type_made(int b, int t) { return b == PX_B_AMP && t == PX_AMP_FROZEN; }   /* a type the editor makes: not to be chosen */
static inline int px_par_fixed(int b, int t, int k) { return px_type_made(b, t) && k == PX_FRZ_K; }
int  px_nam_check(uint32_t (*ticks)(void));            /* start-up, before px_engine_init: the hand routines checked, the ways of running timed */
void px_nam_helper(int (*run)(void (*fn)(uint32_t), uint32_t arg), int (*wait)(void));   /* the second core, for the network's frames (before px_nam_check) */
uint32_t px_nam_tuned(int mode);                       /* that timing: ticks for 256 frames */
#define PX_DLY_N 45056                                 /* 2.04 s of delay at half rate, 16 bits */
#define PX_RV_M 16384                                  /* the reverb's ring, 16 bits */
#define PX_PS_N 2048

/* ---------------------------------------------------------------- preset --- */
typedef struct {
    char    name[14];
    uint8_t on[PX_NBLK];
    uint8_t type[PX_NBLK];
    uint8_t p[PX_NBLK][PX_NPAR];   /* 0..100 */
    uint8_t order[PX_NBLK];        /* processing (and display) order: a permutation of the block indices */
    uint8_t valve_on, valve_drive, valve_level, patch_volume;
    /* D3: parallel routing. The chain splits after order[split-1] and merges before order[merge]; between them a block
     * on branch B (bit b of rt_b0 | rt_b1 << 7) runs on its own copy of the split signal, the others on branch A (a
     * branch with no block is the dry signal). split 0 = no routing: the serial chain, exactly as before. All 7-bit. */
    uint8_t rt_split, rt_merge, rt_ga, rt_gb, rt_b0, rt_b1;
} px_preset_t;
#define PX_PRESET_BASE_SIZE (14u + (3u + PX_NPAR) * PX_NBLK)
#define PX_VALVE_DEFAULT 71u       /* about +12 dB */
#define PX_VALVE_LEVEL_UNITY 24u   /* half-dB steps, -12 to +12 dB */
#define PX_VALVE_LEVEL_MAX 48u
#define PX_VALVE_ACTION 10u        /* footswitch action, outside the reorderable blocks */
/* What a footswitch, a gesture, a face button or the editor's SET calls a block. Blocks 0..9: their id, as always. 10 .. 31 were taken by then (Valve, the
 * patch, BYPASS, the paths ...), so the blocks after them are 32 + (id - 10): no number that is stored or on the wire changes its meaning. */
#define PX_NB0 10u
#define PX_ACT_NEW(b) ((b) + 22u)
static inline unsigned px_act_of(unsigned b) { return b < PX_NB0 ? b : PX_ACT_NEW(b); }
static inline int px_act_block(unsigned a) { return a < PX_NB0 ? (int)a : a >= PX_ACT_NEW(PX_NB0) && a < PX_ACT_NEW((unsigned)PX_NBLK) ? (int)(a - 22u) : -1; }
int px_valve_drive_db(int control);
#define PX_RT_UNITY 80u            /* a branch level of 80 is 0 dB; 100 is +6 dB */
/* 1 = the routing is usable: 1 <= split < merge <= PX_NBLK, levels 0..100, and the GATE (which carries the anti-denormal
 * offset and the noise detectors) comes before the split. Inline on purpose: the firmware forbids calls between flash
 * code and the RAM-code engine. Returns 1 for split 0 too (no routing). */
static inline int px_routing_ok(const px_preset_t *p, const uint8_t *ord)
{
    if (!p->rt_split) return 1;
    if (p->rt_split >= p->rt_merge || p->rt_merge > PX_NBLK || p->rt_ga > 100 || p->rt_gb > 100) return 0;
    if (p->rt_b0 > 127 || p->rt_b1 > 127) return 0;
    for (int i = 0; i < p->rt_split; i++) if (ord[i] == PX_B_GATE) return 1;
    return 0;
}
static inline int px_rt_branch_b(const px_preset_t *p, int b) { return (((unsigned)p->rt_b0 | ((unsigned)p->rt_b1 << 7)) >> b) & 1; }
static inline float px_rt_gain(int v) { return v <= (int)PX_RT_UNITY ? (float)v / (float)PX_RT_UNITY : 1.0f + (float)(v - (int)PX_RT_UNITY) / 20.0f; }

void px_preset_base(px_preset_t *p);        /* v75: the blank sound every factory preset starts from (the gate on, the rest off, LEVEL 0 dB), for tests and tools that need a plain starting point */
void px_preset_sanitize(px_preset_t *p);   /* F1: a block with a retired or out-of-range type is switched off and given the first live type (the web app converts presets; the pedal does not) */
void px_order_default(uint8_t *order);
int  px_order_valid(const uint8_t *order);   /* 1 = a permutation of 0..PX_NBLK-1 */

/* ------------------------------------------------------------ UI catalog --- */
const char *px_block_label(int blk);
const char *px_block_name(int blk);
int         px_ntypes(int blk);
void px_type_defaults(int blk, int type, uint8_t *p);   /* v76: the settings a type starts with when it is picked: every one at 50 (a mix and a level at the middle), except the types listed in px_dsp.c; not the gate block */
const char *px_type_name(int blk, int type);
int         px_nparams(int blk, int type);
const char *px_param_name(int blk, int type, int k);
/* text for a knob value when a bare 0..100 says little ("+5TH", "440" ms...); returns 0 = show the number */
#define PX_PATCH_ACTION 11u             /* editor setting, independent of blocks; 0..100, 50 = unity */
int         px_param_text(int blk, int type, int k, int v, char *buf8);
int         px_preset_count(void);
void        px_preset_factory(px_preset_t *p, int idx);

/* ---------------------------------------------------------------- state --- */
/* (px_bq, the biquad: engine/px_pedals.h) */
/* v76: ACOUSTIC PREAMP (BST): low cut, de-quack (a static dip and shelf, and a dip that follows the pick attack), body, a feedback notch, level */
typedef struct { px_bq hp, dq1, dq2, dyn, b1, b2, nt; float ef, es, tr, kef, kes, kta, ktr, amt, lvl, lvl_t, kl; uint8_t notch; } px_ap;
#define PX_SIG_EP_N 65
typedef struct {
    px_bq low, mid, body, definition;                  /* v99: mid, FOCUS's Rangemaster-style hump */
    float color_lp[2], color_dc, color_k, dc_k, post, post_k;   /* v99: post = the EP Booster V2's 3 kHz output RC on the added harmonics */
    float ep[PX_SIG_EP_N];                             /* v99: the traced EP Booster V2's JFET stage, normalised drain AC per gate volt (-2..+2 V), solved for RICHNESS's GAIN */
    float ep_gain;                                     /* v99: 1 below RICHNESS 10, fading the core in from clean */
    int ep_q;                                          /* the RICHNESS the table was solved for (-1: none) */
    float fast, slow, fast_k, slow_k;
    float richness, punch, level, richness_target, punch_target, level_target, glide_k;
    float env, env_k;                                  /* v98: RICHNESS follows the playing level */
} px_signature;
/* v76: ACOUSTIC DRIVE (SFX): a drive shaped for a piezo (high-pass, low-pass and a dip before a soft asymmetric clipper, 2x oversampled), blended with the dry guitar */
typedef struct { px_bq hp, lp, dip, tone; float g, bias, off, blend, blend_t, blend_step, wet_n, lvl, lvl_t, kl, dc, kdc, dry[19], up[19], down[38]; } px_ad;   /* (dry, up, down: the last samples of the dry delay and of the half-band filters) */
/* BASS SIM (PITCH, engine/px_bsim.h): the bass's EQ and tone control, the pick's top, sustain */
typedef struct {
    px_bq eq[4], eq_t[4], lo, hp;                        /* the MODEL's three filters and TONE, where they glide to; the split for the top */
    float lvl, lvl_t, atk, sus;
    float ef, lt, tr, pk, su, hd;                      /* the level and its slow copy (log2), the pick, the note's peak, sustain's gain, the top's loss */
    float gl, gh, dl, dh;                              /* the lows' and the top's gain, and their steps */
    float kef, klt, ktu, ktd, ksu, ksd, khd, kl, pd;
    float eh, nf, ho, knf, kho, khc;                   /* over 2 kHz before the EQ: its level, the noise's (log2), how far the top is closed */
    float shelf_z, shelf_k, shelf_min, shelf_max;       /* one-pole shelf state and frequency range */
    float cut_max, cut, dcut;                          /* fraction of highs removed and its per-sample step */
    int cr, left, glide;
} px_bg;
/* v101: ACOUSTIC SIM (SFX, engine/px_acsim.h): pickup compensation, conditioning, four bands (attack and acoustic decay), a modal
 * body with its short wooden tail, and the radiation EQ. 18 biquads and a 4-line feedback network, about 4.8 KB. */
#define PX_AS_NB 4                                    /* bands: < 250 Hz, 250..1200, 1.2k..3.5k, > 3.5k */
#define PX_AS_NM 4                                    /* body modes */
#define PX_AS_CR 4                                    /* the bands' gains are worked out every 4 samples (11 kHz) */
#define PX_AS_TN 4                                    /* the body tail's delay lines */
#define PX_AS_TL 280                                  /* each line's room (samples; the longest, JUMBO's, is 277) */
typedef struct {
    px_bq hp, md[PX_AS_NM], rs[3];                    /* body high-pass, modes and radiation EQ */
    float tmax[PX_AS_NB], dc[PX_AS_NB], dk[PX_AS_NB], mg[PX_AS_NM];
    float tg[PX_AS_TN], tmix, pzg;
    int tlen[PX_AS_TN];
} px_as_voicing;
typedef struct {
    px_bq pu[3], lp, xo[3];                           /* pickup compensation, low-pass, band split */
    px_as_voicing voice, target;
    float ef[PX_AS_NB], lt[PX_AS_NB], tr[PX_AS_NB], dl[PX_AS_NB], dg[PX_AS_NB];
    float pk[PX_AS_NB], pd[PX_AS_NB], gb[PX_AS_NB];
    float kef, klt, ktu, ktd, kdg, pg;
    float sa[PX_AS_NB], sb[PX_AS_NB], pf[PX_AS_NB], ksa, ksb, kpk;   /* 0.27: each band's level over 0.1 and 0.3 s, the fall between them that still is a ringing string's */
    int cr;
    float body, body_t, lvl, lvl_t, kl, bl, bl_t;
    float tb[PX_AS_TN][PX_AS_TL], tlp[PX_AS_TN], tk, thp, thk;
    int ti[PX_AS_TN];
    int model, model_t, top_t, top_left;
    float model_gain, model_step;
} px_as;
typedef struct { float b0, b1, a1, z; } px_op;         /* first-order section (RC) */
#define PX_CABM 6                                      /* cabinet detail: cone breakup modes */
#define PX_CABT 8                                      /* cabinet detail: sparse taps (mic comb, back wave) */
typedef struct { float tg[PX_CABT], m[PX_CABM][3], dg; uint8_t ti[PX_CABT]; int nt; } px_cabd;
typedef struct { float x[6], y[6]; } px_hb;           /* v38: a half-band filter's all-pass sections (x2 up or down) */
typedef struct { float c[5], t[5], khi, klo, step, hi, lo, bw, op, tone; int on; } px_rodent;   /* RODENT (engine/px_rodent.h): DIST's resistor, two filters, the diodes, LEVEL: now and wanted; on 0: not set up */
typedef struct { float c[2], t[2], klp, khp, kdc, lp, hp[2], s[2], dc; px_bq tone; uint8_t m, on; } px_muff;   /* MUFF (engine/px_muff.h): SUSTAIN and LEVEL now and wanted; two stages' states; its model */
typedef struct { float c[5], t[5], osr, khp, g3, r4, gg, i1, b1, ib1, r5, gin, g6, i2, b2, ib2, r7, g1, g8, ka, kq, kh, wa, wh, k9, gt, ig, nv, inv, l, hp, q3, h4, h5, q6, h7, q8, h9; uint8_t m, on, net; } px_crunch;   /* BRIT CRUNCH (engine/px_crunch.h): the settings now and wanted; its networks' numbers; its capacitors */
typedef struct { float c[4], t[4], sr, osr, khp, xa, xb, k3, rg, kz, kw, w0, w1, mk, kb, bl, a1, a2, a3, m1, kt, th, tl, k7, kdc, kd7, ke, km, kl, ko, ol, tx, t8, t9, ow, o9, k8, k9,
                       hp, h3, h4, z, w, b, i1, i2, th1, h7, dc7, lo, g1, dc, ev, gh, ms, xl, ml, gl, le, os1, h8, h9; uint8_t m, on, net; } px_monarch;   /* MONARCH (engine/px_monarch.h): the settings now and wanted; its networks' numbers; its states */
typedef struct { float c[6], t[6], hk, l, h, z; } px_fflite;   /* FUZZ FACE (engine/px_fflite.h): gain, the two filters, the two limits, VOLUME: now and wanted; hk 0: not set up */
/* GATE TIGHT GATE (engine/px_tg.h) */
typedef struct {
    float p0, p1, p2, rec, g, thr, close, floor, krel, kfast, katt, krec;
    unsigned cnt, slot, rem, hold, late; int open, tight, off, active;
} px_tg;

typedef struct {
    px_bq hp, shelf, lp, mid, t1, t2, t3;
    float gain, level, blend, bias, off, dcs, dck, shelf_lo;
    int   clip, np, pre, dcb;
} px_drive_state;

/* v49: the HQ octave's analysis: 29 complex band-pass filters from 60 Hz to 2.05 kHz, each 37.5 Hz + 4 % of its
 * frequency from the next and 0.8 of that wide (32 Hz at the bottom, 95 Hz at the top), at a quarter of the rate
 * (11.025 kHz). Narrower than a guitar note's harmonic spacing up to where its partials matter, so a partial gets a
 * band of its own; v42 .. v48's 43 ERB-wide bands (up to 360 Hz) mixed several in one, and their doubled phases then
 * made the octave's gargle, warble and drop-outs (docs/archive/NOTE-TRACKING.md). */
#define PX_ERB_BANDS 29
#define PX_ERB_OBANDS 46                   /* v98: the octave banks' state (POLY OCTAVE HQ 26 bands, POG OCTAVE HQ 46) */
typedef struct { float r, i; } px_erb_complex;
#define BS_CHORUS_N 1024
typedef struct {                                      /* the waveform-following synths' state (engine/px_banksyn.h) */
    uint8_t family, wave, formant;
    float w[8], lvl, tone_hz, att, rel, chorus;
    float fast, slow, peak, hit, agc, env, lp, lo, bp;
    int since;
    float subff, lfo, xf;   /* (xf: ARCADE's arpeggio crossfade, 1 -> 0) */
    float pk; int arm;                                 /* the pick detector: a peak envelope, and re-armed only near its own average (as HAMMOND's) */
    float tagc;
    px_bq cf[3]; float cfg[3];                         /* CHOIR: the vowel's three formants, at the bank's rate */
    float arp, crush_hz, crush_q, hph, hold;   /* v98 ARCADE */
    float am, arp_inc, xf_inc, crush_inc, lpk, cinc[3];  /* (am: the arpeggio's place, 0 the base step .. 1 the octave; the rest: steps a sample, set with the knobs) */
    float poly[9][9], polyb[9][9]; uint8_t ktop, two;    /* the harmonics as polynomials (bs_poly), a row for each last harmonic; two: what polyb adds, am times (BS_ARP, BS_PERC) */
    float hitk, cut0, cut1, cut2, plain;                 /* ENSEMBLE's brass: how long the burst lasts, the filter at rest, with the level, with the burst; CHOIR: the unfiltered share */
    float drone, denv, datt, drel, dlp, dlpk, dph[3], dinc[3], dinv[3];   /* ENSEMBLE's BAGPIPES: the drones */
    float cbuf[BS_CHORUS_N], cph[3]; unsigned cw;
} px_bsyn;
#define PX_MO_RING 512
#ifndef PX_MO_BITS
#define PX_MO_BITS 1                                   /* the pitch tracker's lags are chosen by a one-bit correlation first, on one core (docs/research/DSP-OPTIMISATION-SPRINT.md, T1); 0: every lag, on two */
#endif
#ifndef PX_MO_PHASOR
#define PX_MO_PHASOR 1                                 /* MONO SYNTH's vibrato, drift and FLUTE scoop stepped by a rotation, exact again every 128 samples (the same document, T2); 0: a sine a sample */
#endif
typedef struct {                                      /* MONO SYNTH (engine/px_mono.h) */
    uint8_t voice, half, attack_pending, hy_pick, harm;   /* harm (0.19): the tracker met an overtone of the note after the pick: reopen on a confirmed pitch or new pick */
    float energy_hold;                                 /* decaying peak of the latest 160 filtered samples */
    float hy_T, hy_a, hy_b;                            /* candidate period and smoothed third/fourth harmonic group energies */
    float cut, sub, glk, lvl, lvl_t, krel;
    px_bq hp, dl[2];
    float fast, peak, pk, slow, hit, env, inc, inct, p1, p2, lfo, pwm; uint32_t noise;
    int since, arm, rest, ok, played, dec;
    float T, cand; int cnt, w, lag, credit, looked;    /* the tracker: the period, the next one, looks that agree; the correlation in progress */
    float ring[PX_MO_RING], s[368], e[369], nc[186];
#if PX_MO_BITS
    uint32_t mark[6], bits[13];                        /* the lags of this sweep whose correlation is computed, a bit each; the signs of s */
    float bp0, bp1; int bl;                            /* the last two scores, the next lag to score */
#endif
} px_mono;

/* Only the synth needs these voice states. Smart Harmony just uses the tracker. */
#define PX_MO_CHORUS 640                              /* 12.8 ms at up to 48 kHz */
typedef struct {
    float z[4], contour, rise, age, slow, hiss, air, amp, timbre, dc;
    float decay, attack_k;
    int prev, active, write, valid;
#if PX_MO_PHASOR
    int turns;                                         /* samples since the three below were exact */
    float ph[3][2], rot[3][2], scoop, scoop_k;         /* the vibrato, the drift and FLUTE's fast drift (sine, cosine), one sample's turn of each; the scoop and its decay */
#endif
    float chorus[PX_MO_CHORUS];
} px_classic;
typedef struct {                                      /* PITCH SMART HARMONY (engine/px_sharm.h) */
    px_mono m;                                         /* MONO SYNTH's tracker (only its tracker and pick fields are used) */
    float sr, mix, glk, g, rt, T0;                     /* MIX, glide coefficient, the added note's gain, its ratio target, the period at the pick */
    int note, pend, wait, init;                        /* the played note (MIDI, -1 none), waiting for a new pitch after a pick */
    uint8_t key, scale; int8_t steps;
    uint8_t duck;                                      /* samples the added note still stays away: INTERVAL went through the played note */
} px_sharm;
typedef struct {                                      /* SFX FEEDBACK (engine/px_feedback.h) */
    px_mono m;                                         /* the tracker (MONO SYNTH's, as SMART HARMONY uses it) */
    float sr, level, ru, rd, rdf, rp, lref, tone, hold_s, hold;
    int mode, init, snap, ctr, dn;
    float f0s, G, T0, s;
    unsigned rng, tk;
    float fa[4], b0[4], a1[4], a2[4], z1[4], z2[4], wt[4], dr[4];   /* the four resonators (harmonics 1..4): tuned frequency, coefficients, state, coupling, its drift */
    uint8_t on[4];
} px_fbk;
typedef struct { px_vw w; float aim, step, lvl, mix; unsigned off, wait; } px_footwah;   /* FOOT WAH (engine/px_footwah.h): where the foot is on its way, its speed, LEVEL in dB, wet 0..1, AUTO OFF and the time at the heel in samples */
typedef struct {                                      /* TALK BOX (engine/px_talkbox.h) */
    uint8_t word, say, last;
    float sens, ka, kb, km, kl, kd, kp, buzz, bz, lvl, lvl_t, w;
    float env, pk, slow, pos, lp, ref, ft[3], gt[3], f[3], g[3], bp[3], lo[3];
    int cr, arm, since;
} px_tb;
typedef struct {                                      /* POLY SHIFTER (v104 virtual capo): its MIX (the rest is in px_engine: ps_* for the delay-line voice) */
    float mix;
} px_pshift;
typedef struct { float b0; px_erb_complex b1, b2, a1, a2; } px_erb_band;
typedef struct {
    px_erb_complex z1[PX_ERB_OBANDS], z2[PX_ERB_OBANDS];
    float input[32], up[32];                           /* 44.1 kHz in; 22.05 kHz out (its odd slots stay zero) */
    float in2[32], up2[32];                            /* v49: 22.05 kHz in; 11.025 kHz out (the voices, mixed) */
    uint8_t half_phase[PX_ERB_OBANDS];
    uint8_t quarter[PX_ERB_OBANDS];                     /* v64: each band's wraps modulo 4 (two octaves down) */
    float down2;                                       /* v64: the -24 voice's level (POLY OCTAVE HQ's OCT -2) */
    float low_env[PX_ERB_OBANDS];                       /* v73: each band's level, for the lowest-note selection */
    float low_sel;                                     /* v73: 0 off; > 0 the lowest-note selection's threshold */
    float pog_dsq;                                     /* v98 POG OCTAVE HQ: the -1's per-band shaping (set by erb_bank at each call) */
    float pog_o2;                                      /* v98 POG OCTAVE HQ: its OCT +2 level (set before each run: the bank stays awake for it) */
    float pog_z[5][2];                                 /* v98 POG OCTAVE HQ: its voicing filters' state, at the bank's rate ([0..2] the +1, [3..4] the -1) */
    float up_env[PX_ERB_OBANDS];                        /* v98: each band's smoothed level, for the steadied +1 (px_engine up_stab) */
    float pg1[PX_ERB_OBANDS], pg2[PX_ERB_OBANDS];       /* v98 round 3 POG: each band's +1 and +2 weight (peak rule x lift), refreshed in turn */
    uint8_t pk_i;                                      /* (the next band to refresh) */
    float up3, mid8;                                   /* ORGAN: the 2 2/3' (Re z^3/|z|^2) and the bank's own 8' (Re z) levels; 0 elsewhere */
    unsigned pos, pos2;
    unsigned idle;                                     /* v49: samples with every voice at zero (the bank rests) */
} px_erb_octave;


#define PX_GL_MAX 64                   /* v38: the most settings that glide (px_dsp.c: GL_F) */

/* v75: the global settings (outside the presets; docs/SOUNDS-AND-CONTROLS.md, "Global settings"): what the player sets once for the pedal and the room.
 *   hpf     input high-pass: 0 off, else 20 .. 140 Hz (a steady low rumble out of everything after it; 25 Hz and below for bass)
 *   eq[5]   output EQ, the gain of each band in half-dB steps from -12 to +12 dB, 24 = flat (80 Hz shelf, 250 Hz, 1 kHz, 3.5 kHz, 9 kHz shelf)
 *   lim     output limiter: 0 off, else its ceiling is -lim / 2 dB (so 1 .. 24: -0.5 .. -12 dB)
 *   lvl     v107 LEVELLER: 0 off (also without a baseline, 0.27), else the output's loudness is (lvl - 1) dB over the guitar's (1 .. 13: 0 .. +12 dB). A few seconds after a preset,
 *           a scene or a change, it measures what the chain does to the loudness and corrects it, then holds; the level controls (LEVEL, VOLUME,
 *           the boosts' GAIN, Valve Level: engine/px_level_law.h) from the last amp or drive on, and the patch volume, stay the player's own
 *   hum     HUM FILTER: 0 off, 1 50 Hz, 2 60 Hz, 3 AUTO (it listens for which): three narrow notches at the input (it was a control of the gates until 0.15.0)
 * All zero (eq 24) is the engine as it was: nothing runs. */
/* the SPECIAL FX family's state (v99: one per block that plays those sounds: SPECIAL FX, FILTER's wahs, SYNTH's SQUARE SYNTH) */
typedef struct {
    float lo, bp, env, ph, ph2, inc, ff, prev, g, a, b, c, d, mix, qd;
    int pat;
    px_bq f1, f2;
} px_fxs;
struct px_engine_s;
typedef struct {
    uint8_t hpf, eq[5], lim, lvl, ir, rv, rv_mix, rv_dec, rv_tone, hum;   /* (v99: tails, for the delay and reverb, removed) */
    uint8_t trn;                                       /* PX_TRN_*: what uses the player's baseline (engine/px_train.h); without a baseline, as if 0 */
    uint8_t nf;                                        /* 0.25.0 SYNTH NOISE: the guitar's own noise with the strings muted, as MONO SYNTH's detector reads it, half-dB steps under full scale (1 .. 120), 0 not learned */
    uint8_t nl, np, lp;                                /* the baseline: normal playing's loudness and peak, loud playing's peak, half-dB steps under full scale (1 .. 120), 0 none */
} px_global_t;
#define PX_TRN_LVL 1u                                  /* the LEVELLER uses the baseline: set whenever it is on (0.27: AUTO is gone; before, 0 was AUTO) */
#define PX_TRN_LIM 2u                                  /* the LIMITER's ceiling follows the normal level in the sound played (lim, the fixed ceiling, stays over it) */
static inline int px_trained(const px_global_t *g) { return g->nl && g->np && g->lp; }
static inline void px_lvl_fix(px_global_t *g) { if (!px_trained(g)) g->lvl = 0; else if (g->lvl) g->trn |= PX_TRN_LVL; }   /* 0.27: the leveller needs the baseline (AUTO is gone): with one it uses it, without one it is off */
/* the training (engine/px_train.h): px_train_start(1) starts it, (2) the noise's, (0) stops it, the audio side takes it at its next block; px_train_get reads where it is */
enum { PX_TRAIN_OFF, PX_TRAIN_LOUD, PX_TRAIN_NORMAL, PX_TRAIN_DONE, PX_TRAIN_ALIKE,   /* ALIKE: loud was not 3 dB over normal */
       PX_TRAIN_QUIET, PX_TRAIN_LEARNED, PX_TRAIN_NOISY };   /* 0.25.0, SYNTH NOISE: it listens to the muted strings; learned (nl: px_global_t.nf); NOISY: something sounded, or the noise is too loud */
typedef struct { uint8_t state, pct, level, nl, np, lp; } px_train_t;   /* pct: of this step; level: the guitar now, 0 .. 100 */
void px_train_start(int on);
void px_train_get(px_train_t *t);
/* the corrections the TRAINED leveller has learned: two in each of the store's slots, 7 bytes a slot */
#define PX_LEARN_N 104
void px_learn_clear(void);
void px_learn_pack(int slot, uint8_t *b);
void px_learn_unpack(int slot, const uint8_t *b);
/* the PA output (engine/px_pa.h): ir 0 off / 1 the cabinet IR; rv 0 off / 1 the room reverb; rv_mix, rv_dec, rv_tone 0 .. 100 */
#define PX_PA_MIX_DEFAULT 25u
#define PX_PA_DEC_DEFAULT 35u
#define PX_PA_TONE_DEFAULT 50u
#ifndef PX_PA
#define PX_PA 0                                        /* 1: the PA output (cabinet IR and room, 43 KB): its memory went to the delay, the reverb and NAM */
#endif
#include "px_pa.h"
void px_global_default(px_global_t *g);
void px_engine_globals(struct px_engine_s *e, const px_global_t *g);

/* 0.11.0: the profile's figures after the blocks' (px_engine.pf, PING): the output stage (leveller, PA cab and room, global
 * EQ, limiter, soft clip), the input stage (the once-a-block set-up, DC, high-pass, hum, detectors), the firmware's work around
 * the engine (dsp_block: commit, output conversion, load). PA_PROF (a diagnostic build) adds the cab's forward FFT, its
 * multiply-adds and its inverse FFT. */
#define PX_PF_OUT PX_NBLK
#define PX_PF_IN (PX_NBLK + 1)
#define PX_PF_IO (PX_NBLK + 2)
#ifdef PA_PROF
#define PX_PF_N (PX_NBLK + 6)
#else
#define PX_PF_N (PX_NBLK + 3)
#endif
typedef struct px_engine_s {
    float sr;
    px_preset_t cur;

    float dc_x1, dc_y1, odc_x1, odc_y1, dn;
    float rig_dn;                                      /* the same for the AMP, which may run on the other core (px_tail_*) */          /* dn: alternating 1e-15 anti-denormal offset */

    /* gate */
    float gate_env, gate_g, gate_thr, gate_rel, gate_close, gate_open_step;
    int gate_open; unsigned gate_hold, gate_rem;       /* NOISE GATE stays open for gate_hold samples after the level is last over gate_close */
    struct {
        float peak, mean, sustain, floor, gain, hf_split, hf_env, hf_floor, hf_gain, output_lp;
        float peak_rel, sustain_rel, learn, fall, attack, release, sensitivity, split_k, hush;
        unsigned hold, remaining;
        int open, active, disabled;
    } suppressor;
    px_bq hum[3], hum_old[3];
    float hum_fade;
    int hum_mode, hum_pending, hum_current;
    /* comp */
    float cmp_env, cmp_slow, cmp_att, cmp_rel, cmp_k, cmp_make, cmp_mix, cmp_sw, cmp_thr, cmp_rise, cmp_slowk;
    /* WP10 pitch voices and analogue octaver */
    td_t detune_down;
    float detune_down_ratio, ps_lvl[2], ps_dry, ps_r, ps_rt, ps_glide, ps_whammy_blend;
    px_erb_octave erb_pitch, erb_syn;
    struct {                                           /* v98 POG OCTAVE HQ (rc_pitch from CHARACTER; docs/research/POG-OCTAVE.md) */
        uint8_t on;                                    /* POG OCTAVE HQ or POLY OCTAVE: the 36/46-band voicing path */
        uint8_t ranged;                                /* POLY OCTAVE: RANGE gates notes by pitch (gate_hz) */
        float cut_hz;                                  /* POLY OCTAVE: the RANGE cutoff: a note whose fundamental is above it gets no octave-down */
        float h1, h3, h4;                              /* the +1's enrichment: the band itself, Re z^3 / |z|^2, Re z^4 / |z|^3, of the +1's level */
        float dsq;                                     /* the -1's per-band shaping */
        float o2;                                      /* OCT +2: Re z^4 / |z|^3 per band (the bands under 1250 Hz) */
        float eq[5][5];                                /* voicing biquads at the bank's rate: [0..2] the +1 (low cut x2, presence), [3..4] the -1 (b0 b1 b2 a1 a2) */
        float trim, dtrim;                             /* the wet voices' level match, the -1's own */
        float tr, tr_k, tr_lp, tr_fast, tr_slow, tr_g; /* the onset path: level, high-pass coefficient and state, followers, gate */
        float hx, hx_lp, hx_lp2;                       /* the top band's octave (above the bank): level, its two high-pass states */
        px_bq hx_in, hx_out;                           /* its band limits: the input under 5.5 kHz (2f under 11 kHz), the output under 12 kHz */
    } pog;
    uint8_t up_stab;                                   /* v98: POLY / LOWEST OCTAVE HQ's +1 steadied (erb_bank): 0 off, 1 its level smoothed; erb_pitch only */
    td_t dt; int dt_on;                                /* WP10 DOWN TUNE: the time-domain shifter (its own 16 KB ring) */
    int dt_type;                                       /* WP10: the type the time-domain shifter (dt) was set up for (DOWN TUNE or PITCH SHIFT) */
    px_bg bg;                                          /* PITCH BASS SIM: what follows the shifter (engine/px_bsim.h) */
    float dt_rm;                                       /* WP10 WHAMMY: the ratio its anti-alias filter was last tuned for */
    px_pshift psh;                                     /* POLY SHIFTER's MIX (and DOWN TUNE's) */                 /* (v49: the bank's coefficients are shared statics, px_dsp.c) */
    float erb_pitch_range;
    int erb_pitch_active;
    px_bq oct_lp, oct_lp2, oct_sublp, oct_sublp2, oct_bp, oct_uphp;
    px_bq lw_hp1, lw_hp2, lw_lp1, lw_lp2;                       /* 0.19.3 LOWEST OCTAVE HQ: SHAPE (a 4th-order high-pass and a low-pass) on the added octaves */
    float oct_env, oct_ff, oct_ff2, oct_prev, oct_dry, oct_s1, oct_s2, oct_up;
    /* special fx (v99: FILTER's wahs and SYNTH's SQUARE SYNTH have their own copy) */
    px_fxs sfx, flt;
    px_mono mono; px_classic classic; px_tb tb;
    px_fbk fbk;                                        /* SFX FEEDBACK */
    px_sharm sh;                                       /* PITCH SMART HARMONY */
    int   crush_n, crush_k; float crush_v, crush_q;
    uint8_t ord[PX_NBLK];
    /* SYNTH block: POLY OCT FUZZ (the only type that runs; Synth2 types are added here) */
    px_bbe bbe;                                        /* SFX MAXIMIZER: three bands, two delay lines (about 1 KB) */
    px_ep ep;                                          /* SFX EP BOOST: the JFET stage (about 100 bytes) */
    px_footwah fw;                                     /* FILTER FOOT WAH */
    px_vw vw;                                          /* BST VOX FIXED WAH: one biquad (about 70 bytes) */
    px_ap ap;                                          /* BST ACOUSTIC PREAMP (v76): seven biquads, about 250 bytes */
    px_signature signature;                            /* BST SIGNATURE: tone, JFET color and pick enhancement */
    union { px_ep ep; px_ap ap; px_signature signature; } bst_previous;
    unsigned bst_fade, bst_fade_length;
    float bst_fade_step;
    uint8_t bst_edit_pending, bst_applied[PX_NPAR];
    px_as as;                                          /* v101 SFX ACOUSTIC SIM (engine/px_acsim.h) */
    px_ad ad;                                          /* SFX ACOUSTIC DRIVE (v76): four biquads and the oversampling filter, about 450 bytes */
    px_tg tg;                                          /* GATE TIGHT GATE (engine/px_tg.h) */
    float fz_env, fz_m, fft_a, fft_k, fft_lp;           /* the guitar-volume stand-in and FUZZ FACE's TONE (0.19) */
    union { px_rodent rod; px_muff muff; px_crunch cr; px_monarch mon; } ported;   /* DRIVE RODENT, MUFF, BRIT CRUNCH, MONARCH: one at a time; their half-bands are os_drv too */
    px_fflite fl;                                      /* DRIVE FUZZ FACE: the circuit's fitted model (engine/px_fflite.h); its half-bands are os_drv */
    px_range_master range_master;
    px_bmboost bmboost;
    px_enhance enh;                                    /* SFX ENHANCE v4 (about 40 bytes); set up by pxe_init in px_engine_init and when the SFX type or on/off changes */
    struct {                                           /* v99 DRIVE POLY OCT FUZZ (was SYNTH): its own octave bank, the Fuzz Face clipper, tone and level */
        px_erb_octave erb;
        px_hb os[4];
        px_drive_state fuzz;
        float tone, lvl[2], out, lp, lpk;
        int type;                                      /* the DRIVE type last set up */
    } ofz;
    float syn_out, syn_lp, syn_lpk; int syn_type;      /* SYNTH: effect level, tone low-pass; the type last set up */
    px_bsyn bs;                                        /* the waveform-following synths (px_banksyn.h) */
    float ham_drive, ham_mk, ham_h, ham_d, ham_hs, ham_ds, ham_ht, ham_dt, ham_buf[512]; int ham_w, ham_les; px_bq ham_x;   /* v98 HAMMOND (v99: no key click) */
    float org_bar[5], org_perc_lvl, org_sus, org_fast, org_slow, org_agc, org_gate, org_swell, org_swk, org_rel, org_perc, org_pk; int org_since, org_arm;   /* ORGAN (org_pk, org_arm: v99 pick detector) */
    /* eq */
    px_bq eq[5], eq_target[5]; int eq_n, eq_left, eq_wait; int32_t eq_hold[5];   /* (px_dsp.c: eq_hold_set: a band at 0 dB is left out) */
    float hum_s1[6], hum_s2[6], hum_c[6]; int hum_n, hum_hz, hum_vote;   /* v75 HUM FILTER: the mains detector (six resonators: the 1st..3rd harmonics of 50 and of 60 Hz, half-second windows), the mains it chose, its pending vote */
    /* modulation */
    int16_t mod_buf[2048]; int mod_w;                  /* v98: 16-bit (PX_RG_Q a unit): 4 KB, was 8 */
    float mod_ph, mod_inc, mod_depth, mod_mix, mod_fb, mod_base, mod_sweep, mod_shape;
    px_bq mod_lp;
    float ph_vds[4], ph_in_k, ph_out_k, ph_in_z, ph_out_z; /* Phase 90 JFET history and coupling capacitors */
    float ph_z[4], ph_fb, ph_lo, ph_hi, uv_k[4], uv_lamp, uv_up, uv_dn, trem_g, trem_att, trem_rel;
    float rot_h, rot_d, rot_hs, rot_ds, rot_ht, rot_dt, rot_hk, rot_dk, rot_bal;
    float cmp_la[128]; int cmp_lw, cmp_closing;                     /* v36: swell look-ahead (128 samples) */
    struct {
        px_hb up, down;
        float cathode_v, output_dc, cathode_step, dc_step, drive, level, mix;
    } triode;
    float btr[PX_NBLK], patch_g; float rt_g[2]; uint8_t rt_mute;   /* the footswitch mutes a path (bit 0 A, bit 1 B): the firmware sets it, nothing saves it */  /* D3: the merge gains now (A, B); < 0 = not set */                        /* v36: per-block level trims, preset level */
    /* v38: changes without clicks. A knob's new values glide there over PX_GLIDE_TICKS blocks (gl_t: where to, gl_left:
     * blocks to go); a block switched on or off fades in or out (bf: its gain now, bfa: at the start of this block, bfd:
     * +1 / -1 while it fades). run: the preset the processing plays, cur with the blocks still fading out kept on. */
    float gl_t[PX_GL_MAX]; int gl_left;
    float bf[PX_NBLK], bfa[PX_NBLK]; int8_t bfd[PX_NBLK];
    px_preset_t run;
    uint32_t pf[PX_PF_N];                              /* v38: time spent per block (px_clock ticks); 0.11.0: then the output stage, the input stage, the firmware's I/O (PX_PF_*) */
    float pfs[PX_NBLK];                                /* v75: each block's time per call, smoothed (ticks): what px_engine_heaviest ranks */
    uint16_t shed;                                     /* v75: blocks switched off by the load safeguard (px_engine_shed): bit b = block b */
    uint16_t fresh;                                    /* 0.27: blocks just switched on, from rest: their input fades in too (px_tick) */
    /* a shed block leaves its level behind: sge: each block's energy in and out, smoothed over the playing; sgn: the gain that stands in for it (1: not shed);
     * sgl: that gain at the end of the last block (a change is ramped); sgb: the same energies for the whole chain (px_engine_bypass) */
    float sge[PX_NBLK][2], sgn[PX_NBLK], sgl[PX_NBLK], sgb[2];
    /* v75: the global settings (px_global_t) and what they run: the input high-pass, the output EQ and limiter */
    px_global_t glob;
    px_bq g_hp, g_eq[5];
    int32_t g_eq_hold[5];                              /* (px_dsp.c: eq_hold_set: a band at 0 dB is left out) */
    int g_hp_on, g_eq_n;
    float g_lim_c, g_lim_g;                            /* the ceiling (linear) and the limiter's gain now */
    /* v107: the leveller (glob.lvl): K-weighted energy in and out over the samples played since the last change, the correction it sets */
    px_bq lv_ki[2], lv_ko[2];
    float lv_ei, lv_eo, lv_g, lv_gt, lv_tg, lv_dl, lv_k;   /* energies; the gain now and its target; the target loudness and the player's own gain (linear); glide */
    uint32_t lv_n, lv_next;                            /* samples played since the change; the next update */
    uint8_t lv_on, lv_held;
    uint8_t lv_ms, lm_tr;                       /* the measurement runs (the leveller, or the trained limiter); the limiter is trained */
    uint32_t lv_key;                                   /* the sound's hash */
    float lv_meas, lv_env, lv_lo, lv_hi;               /* the correction measured (0: not yet); the guitar's level, and the range near normal it is measured in */
    float lv_crest, lv_pi, lv_po, lv_wi, lv_wo; uint32_t lv_wn;   /* how much more the sound raises the peaks than the loudness (bass does: 1 .. 2.4), its quarter-second peaks in and out */
    float lm_base, lm_post, lm_ea, lm_eb; uint32_t lm_n;   /* the trained ceiling over the guitar; what the PA output and the global EQ do to the level, its energies and samples */
#if PX_PA
    pa_ir_t pa_ir; pa_rv_t pa_rv;                      /* the PA output (engine/px_pa.h), run when glob.ir / glob.rv */
#endif
    /* the restored blocks (engine/px_rig.h) */
    uint8_t arena;                                     /* who has the arena: 0 nobody yet, 1 the delay, 2 NAM and a shorter delay */
    px_drive_state drive; int drv_os, drv_new; px_hb os_drv[4], os_amp[4], os_pa[2];
    int   amp_n, amp_hard, amp_nam, nam_idx;
    float amp_g[4], amp_bias[4], amp_boff[4], amp_env[4], amp_envk, amp_bk;
    px_bq amp_tight, amp_bright;
    px_op amp_hp[4], amp_lp[4], amp_cc;                /* amp_cc: the coupling cap in front of the power amp */
    px_bq ts_low, ts_mid, ts_high, amp_pres, amp_res, amp_voice;
    float amp_sag, amp_sagk, amp_pw, amp_pwn, amp_out, nam_in_g, nam_out_g;
    px_bq cab[8]; float cab_g; int cab_n;
    px_bq rig_t[13]; int amp_left, cab_left; float amp_pos, amp_pos_t;             /* AMP's five settable filters, then CAB's: where they are gliding to, in how many steps (px_rig.h rig_edit); AMP's GAIN and where it is going, 0..1 */
    float cab_rb[64], cab_ms[PX_CABM][2];
    px_cabd cd; int cab_rw, cab_firon;
    void *ir_w, *ir_h; int ir_slot, ir_pos; uint8_t ir_ok, ir_cut;   /* USER IR (px_ir.h): its work area and its spectra (0: not chosen), the slot loaded (-1: none); a cut is on */
    int16_t *dly_buf, *rv_m, *sh_buf; int dly_n;       /* the delay line (dly_n ticks + 3), the reverb's ring, SHIMMER's */
    int dly_w, dly_type, dly_heads, rev_start, rev_cnt, dly_tick;
    float dly_xa, dly_y0, dly_y1, dly_dp;              /* the input kept for the tick, the last two outputs, the last tap */
    px_hb dly_hbd, dly_hbu, rv_hbd, rv_hbu;            /* v98 PX_HALF_HB: the half-band filters to and from the half rate */
    float dly_len, dly_tgt, dly_fb, dly_mix, dly_ph, dly_ph2, dly_inc, dly_inc2, dly_wow, dly_flut, dly_mod;
    float dly_sat, dly_satn, dly_q, dly_hn, dly_hf, rev_xf, dly_env, dly_rq;
    px_bq dly_lp, dly_hp;
    /* reverb (v35): pre-delay + early reflections, 4 input diffusers, then either an 8-line feedback delay network
     * with modulated lines and per-line high-frequency decay, or Dattorro's plate tank (8 units, 2 modulated);
     * all lines in one 16-bit ring that turns once per sample at 22.05 kHz (+ spring dispersion, shimmer, gate) */
    int   rv_lay, rv_alg;                              /* layout in use (type + 1; 0: none), 0 FDN / 1 plate */
    int   rv_b[13], rv_n[13], rv_ptr, rv_tick;         /* units: 0 pre-delay, 1..4 diffusers, 5..12 lines / tank */
    float rv_sr, rv_xa, rv_y0, rv_y1;                  /* half rate: its rate, the input kept, the last two outputs */
    float rv_d[13], rv_dg[4];                          /* delay of each unit (samples), diffuser gains */
    int   rv_pd, rv_ner, rv_ert[4]; float rv_erg[4];   /* pre-delay, early reflections (taps, gains) */
    float rv_g[8], rv_p[8], rv_s[8];                   /* FDN: loop gain (low), damping pole, damping state */
    float rv_ph1, rv_ph2, rv_inc1, rv_inc2, rv_mdep;   /* modulation: two slow LFOs, depth (samples) */
    float rv_dec, rv_dd2, rv_damp, rv_bw, rv_fl, rv_fr; /* plate: decay, decay diffusion 2, damping, input band, feedback */
    int   rv_tap[14];                                  /* plate: output taps (samples into tank units) */
    float rv_in, rv_out, rv_mix, rv_env, rv_rq, rv_fade;
    int   rv_gate, rv_hold_n, sp_on; float rv_hold, rv_genv, rv_gg, rv_gate_rel;
    float sp_z[6], sp_a;
    int   sh_w; float sh_ph, sh_out, sh_lp, sh_k, rv_shim, sh_hp, sh_hk;
    px_bq rv_tone, rv_hp;
} px_engine;
float px_engine_leveller_db(const px_engine *e);      /* v107: the leveller's correction now, dB (0 when it is off) */

/* v98 POG OCTAVE HQ's tuning at CHARACTER 100 (docs/research/POG-OCTAVE.md); CHARACTER scales it. A variable, so that the host
 * benches (tools/research/pog) can try each part alone; the pedal never changes it. */
typedef struct {
    float h1, h3, h4;                                  /* +1 enrichment: the 1st, 3rd and 4th multiples of the input, of the +1's level */
    float tr, tr_fc;                                   /* onset path: level (of the +1's), the high-pass (Hz) it takes from the input */
    float up_hp, up_pres_f, up_pres_db;                /* +1 voicing: low cut (Hz), presence peak (Hz, dB) */
    float dn_hp, dn_peak_f, dn_peak_db, dn_peak_q;     /* -1 voicing: low cut (Hz), low-mid peak (Hz, dB, Q) */
    float dn_sq;                                       /* -1: each band's sub shaped v (1 + a) - a v^3 (its own 3rd harmonic of f/2: a synth sub's edge) */
    float hx;                                          /* the top band's octave: the input over tr_fc full-wave rectified, high-passed again (level) */
    float trim_db;                                     /* the wet's level at CHARACTER 100, against 0 (dB) */
    float dn_trim_db;                                  /* the -1's own (its voicing adds level) */
    float boost;                                       /* CHARACTER 50 is the tuning above (the POGs as measured); 100 is this many times it */
    float o2_gain;                                     /* OCT +2 at 100, of the bank's 2' */
} px_pog_tune_t;
extern px_pog_tune_t px_pog_tune;
void px_engine_init(px_engine *e, float sr);
void px_engine_set(px_engine *e, const px_preset_t *p);
/* v38: changes without clicks.
 * px_engine_change: what going from the engine's preset to p takes: PX_CH_NONE; PX_CH_KNOBS (settings and blocks on or
 *   off only: px_engine_knobs, between two blocks, no stop); PX_CH_FULL (another type or order: px_engine_set,
 *   the caller fading the output out and back in round it).
 * px_engine_knobs: the new settings glide in over ~23 ms, blocks switched on or off fade. Light (only the blocks whose
 *   settings changed are recomputed), so the audio side can call it at the start of a block.
 * px_engine_prepare: kept for the firmware's call; nothing is made ahead any more. */
enum { PX_CH_NONE, PX_CH_KNOBS, PX_CH_FULL };
int  px_engine_change(const px_engine *e, const px_preset_t *p);
void px_engine_knobs(px_engine *e, const px_preset_t *p);
/* v75: load shedding (the firmware's safeguard, firmware/px_audio.h). px_engine_heaviest: the block that costs the most of those playing (the gate
 * excepted), or -1. px_engine_shed: switches it off with the
 * usual fade, the preset (what the screen and the editor show) unchanged. It comes back when the block is switched or its type changed (px_engine_knobs),
 * when another preset is set, or at px_engine_unshed. e->shed is the set of shed blocks. */
int  px_engine_heaviest(const px_engine *e);
void px_engine_shed(px_engine *e, int b);
void px_engine_unshed(px_engine *e);
void px_engine_bypass(const px_engine *e, const float *in, float *out, int n);   /* the safety BYPASS: the dry guitar at the level the preset had */
void px_engine_unshed1(px_engine *e, int b);          /* D4: one shed block back */
void px_engine_prepare(const px_engine *e, const px_preset_t *p);
void px_engine_process(px_engine *e, const float *in, float *out, int n);
enum { PX_PART_ALL };                  /* px_engine_part: the whole chain (the NAM stages are gone) */
void px_engine_part(px_engine *e, const float *in, float *out, int n, int part);
extern uint32_t (*px_clock)(void);      /* v38: set by the firmware: px_engine.pf counts each block's time */
/* 0.11.0: the cab IR's 128-point real FFT and its inverse on the chip's FFT unit, set by the firmware after a start-up check
 * (firmware/px_hwfft.h); unset (the host, the simulator) the engine's C FFT runs. rfft: X[0 .. 64] of x[0 .. 127] (the DFT);
 * irfft: x = 128 times the inverse DFT of X[0 .. 64] (as pa_irfft). Each returns 0 when done, else the C FFT is used. */
extern int (*px_hw_rfft128)(const float *x, float *xr, float *xi);
extern int (*px_hw_irfft128)(const float *xr, const float *xi, float *x);
/* 0.11.0: the cab's whole block on the unit: load takes the PA_K partitions' spectra (hr, hi: [k][65], as pa_ir_init makes
 * them) and clears its own input ring; block takes in[0 .. 127] and writes out[0 .. 63] (pa_ir_block's overlap-save). Both
 * return 0 when done; else the engine's own path runs. */
extern int (*px_hw_cab_load)(const float *hr, const float *hi, int k);
extern int (*px_hw_cab128)(const float *in, float *out);
#ifndef PX_WP4_ERB
#define PX_WP4_ERB 1                                  /* WP4 design B (engine/px_erb_par.h): default ON since the WP8 freeze (configuration 3); -DPX_WP4_ERB=0 builds the earlier cores (the simulator engine) */
#endif
#if PX_WP4_ERB
extern int (*px_wp4_fork)(void (*fn)(uint32_t), uint32_t arg);   /* the firmware's: hand a function to the second core (1 = taken) */
extern int (*px_wp4_join)(void);                                  /* ...and wait for it (0 done, < 0 it failed) */
#define PX_WP4_M 14u                                    /* the first band of the helper's range at the start (the firmware adapts it) */
extern uint32_t px_wp4_m;                                         /* the first band of the second core's range (of 26) */
typedef struct {                                                  /* the master's record of its last call and the counters (the firmware's E3 metrics and its split adaptation read it) */
    uint32_t a0[2], a1[2], j1[2];                                 /* per pass (0 = B1, 1 = B2): posted, the master's own range done, joined */
    uint32_t b0[2], b1[2];                                        /* the helper's start and end of the pass, as read at the join */
    uint32_t end, ns, fell, calls, posted;                        /* the end of the reduction; the call's bank steps; passes the master finished itself; calls; posts taken */
} px_wp4_stat_t;
extern px_wp4_stat_t px_wp4_stat;
#define PX_WP4_BANDS 36u                                          /* the bank's bands (px_erb.h ERB_P_BANDS; checked in px_erb_par.h) */
extern int px_wp4_on;                                             /* the engine runs as the master this block (CPU0): the bank may be shared */
int px_engine_wp4_wants(const px_engine *e);
/* the NAM network split between the cores by layers (engine/px_rig.h nam_pipe) */
extern int px_nam_lp_on, px_nam_lp_fail;                          /* on: the second core serves it (set around each block; 2: none, the host's tests); fail: it stopped answering */
extern uint32_t px_nam_lp_waited;
/* The chain's end on the second core (engine/px_tail.h): on, fail as for the network's; wants: this preset, now; serve: the second core's
 * call, 1 when there was work; recover: that core is gone (and held) */
extern int px_tail_on, px_tail_fail;
int px_engine_tail_wants(const px_engine *e), px_tail_serve(void);
void px_tail_recover(void);
extern void (*pxn_lp_poll)(void);
int px_engine_lp_wants(const px_engine *e), px_nam_lp_serve(void);
void px_nam_lp_recover(void), pxn_lp_split(int s), pxn_lp_clock(uint32_t (*ticks)(void), uint32_t limit);
int pxn_lp_split_now(void);
uint32_t pxn_frame_ticks(void);
void px_wp4_lane_b(uint32_t arg);
void px_bs_lane_b(uint32_t arg);                                  /* v107: the bank synths' second-core range (px_banksyn.h) */
extern uint32_t px_bs_m;
void px_eo_lane_b(uint32_t arg);                                  /* v107: OCT FUZZ's bank, the second core's range (px_erb_par.h) */
extern uint32_t px_eo_m;
#endif

#ifdef __cplusplus
}
#endif
#endif
