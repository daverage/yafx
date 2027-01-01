/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the user's presets in flash.
 *
 * 52 slots of 144 bytes (px_preset_t, 126 B, + a "saved" mark), kept in RAM (st_slot) and written as one whole copy
 * on each save, alternately to copy A [0xC0000, 0xC2000) and copy B [0xC2000, 0xC4000), each two 4 KiB sectors:
 *   sector 0: header (16 B) + slots 0..25        sector 1: slots 26..51
 * The 14-block store (AMP, CAB, DELAY, REVERB back) stands apart from the ten-block one (0xF0000, its scenes 0xE8000), which this firmware neither reads
 * nor writes: with a ten-block version installed again, its presets are as they were.
 * Format 8 stores patch volume at slot byte 102, outside the gate controls.
 * Format 9 also covers the scene extension in the CRC. Each extension has two
 * sectors and is verified before the main header is published.
 * This transition build rewrites current format-7 presets once using the same
 * atomic save protocol. Older/unknown stores are retained and made read-only.
 * The header goes last, with a sequence number and a CRC16 of every slot: at boot the valid copy with the highest
 * sequence wins, so a power cut during a save leaves the previous copy. Bytes 0xF00..0xF7F of each sector stay
 * erased: the update loader treats a valid record there as an update record (loader/ldr_core.c).
 * The update loader writes only the app area [0x4000, 0xA3000): presets survive firmware updates.
 * During a write the audio is muted (the output buffers are zeros), the audio IRQ held and the second core idle
 * (its loop runs from RAM): the flash cannot be read through XIP while it is being written.
 */
#pragma once

#define ST_A       0xC0000u
#define ST_B       0xC2000u
#define ST_NSLOT   52u
#define ST_SLOT    144u
#define ST_S0N     26u                          /* slots in sector 0: 16 + 26 * 144 = 0xEB0 < 0xF00 */
#define ST_VER     13u                       /* 14 blocks, with scenes (11: ten blocks) */
#define ST_BASE_VER 12u                      /* 14 blocks, no scenes (10: ten blocks) */
typedef char st_size_check[(sizeof(px_preset_t) < ST_SLOT && ST_NSLOT == 52u) ? 1 : -1];
#define ST_MAGIC   0x5350504Fu                  /* "OPPS" */
#define ST_MARK    0x5Au                        /* slot holds a saved preset (else: the factory one) */
#ifndef ST_IRQ_OFF
#define ST_IRQ_OFF() __asm__ volatile("cli" ::: "memory")
#endif

/* pad[0]: the MIDI settings (px_midi.h, px_midi_cfg_pack); 0 = the defaults, which is what every earlier save wrote.
 * pad[1] (v42): bit 0 = USB AUDIO on (px_midi.h, px_ua_on); bit 1 = BLUETOOTH on (OP_BLE builds, px_bt_on); the other bits 0. 0 = off, as every earlier save wrote.
 * pad[2] (v48): bit 0 = STOMP mode (firmware/ui.h); 0 = PATCH mode, as every earlier save wrote.
 * v48: each slot's last byte (ST_SLOT - 1, after the preset and its mark) holds the footswitches' assignment in
 * STOMP mode (firmware/ui.h, ui_fs): low 4 bits the left footswitch, high 4 the right; 0..9 a block (v75; 0..8 before), 12 BYPASS,
 * 13 momentary Whammy, 15 nothing. Earlier saves left it 0xFF (erased): nothing assigned. The format is unchanged.
 * v100: slot byte ST_MODE_OFF holds the footswitch mode the preset was saved in (0 PATCH, 1 STOMP, 2 SCENE); earlier
 * saves, and presets put by the editor, left it 0xFF: loading them keeps the mode the pedal is in. The format is unchanged. */
/* F1: header pad[1] bit 2 (ST_MIG) was set by 0.19 development builds that converted the store at boot; nothing converts it now (the web app does, at update time) and the bit is
 * ignored: it is never read back as a USB setting. */
#define ST_MIG 4u
typedef struct { uint32_t magic, seq; uint16_t crc; uint8_t ver, nslot, last, pad[3]; } st_hdr_t;   /* 16 B */
static uint8_t st_slot[ST_NSLOT][ST_SLOT] __attribute__((aligned(4)));
/* Three extension sectors per preset copy, after the two copies. */
#include "px_scene.h"
#define ST_SCENE_A 0xC4000u
#define ST_SCENE_B 0xC7000u
#define ST_SCENE_SECS 3u
#define ST_SCENE_PER 18u                       /* presets a sector */
typedef char st_scene_fit[(ST_SCENE_PER * sizeof(px_scene_base) <= 0xF00u && ST_SCENE_PER * ST_SCENE_SECS >= ST_NSLOT) ? 1 : -1];
static px_scene_base st_scene[ST_NSLOT];
#ifndef ST_HI
#define ST_HI
#endif
static px_scene_fourth st_scene_d[ST_NSLOT] ST_HI;     /* the fourth scenes (below) */
static void st_scene_get(uint32_t k, px_scene_record *r) { memcpy(r, &st_scene[k], sizeof st_scene[k]); r->d = st_scene_d[k]; }
static void st_scene_put(uint32_t k, const px_scene_record *r) { memcpy(&st_scene[k], r, sizeof st_scene[k]); st_scene_d[k] = r->d; }
static void st_scene_clear(uint32_t k) { memset(&st_scene[k], 0, sizeof st_scene[k]); memset(&st_scene_d[k], 0, sizeof st_scene_d[k]); }

static uint32_t st_scene_off(uint32_t base, uint32_t slot)
{
    return (base == ST_A ? ST_SCENE_A : ST_SCENE_B) +
           (slot / ST_SCENE_PER) * 0x1000u + (slot % ST_SCENE_PER) * sizeof(px_scene_base);
}

/* a footswitch that controls any setting (px_fsx.h): four bytes a preset (each footswitch: what it controls, the value), in the bytes each extension sector
 * keeps free after its scenes: 18 x 4, 'F' 1, the CRC16 of those 74. The header's CRC does not cover them, so an earlier version reads the store as its
 * own and sees footswitches with nothing assigned; what it saves drops them. */
#define ST_FX_OFF 0xE88u
#define ST_FX_LEN (ST_SCENE_PER * 4u + 4u)
typedef char st_fx_fit[(ST_SCENE_PER * sizeof(px_scene_base) <= ST_FX_OFF && ST_FX_OFF + ST_FX_LEN <= 0xF00u) ? 1 : -1];
static uint8_t st_fx[ST_SCENE_PER * ST_SCENE_SECS][4];   /* 0xFF 0xFF: none (whole sectors: a little past the last slot) */
static void st_fx_pack(uint32_t sec, uint8_t *r)
{
    memcpy(r, st_fx[sec * ST_SCENE_PER], ST_SCENE_PER * 4u);
    r[ST_FX_LEN - 4u] = 'F'; r[ST_FX_LEN - 3u] = 1;
    const uint32_t c = ota_crc16(r, ST_FX_LEN - 2u, 0);
    r[ST_FX_LEN - 2u] = (uint8_t)(c >> 8); r[ST_FX_LEN - 1u] = (uint8_t)c;
}
static void st_fx_read(uint32_t base)           /* the winning copy's; a sector that is not ours, or damaged: none */
{
    uint8_t r[ST_FX_LEN];
    for (uint32_t h = 0; h < ST_SCENE_SECS; h++) {
        if (ota_fread(st_scene_off(base, h * ST_SCENE_PER) + ST_FX_OFF, r, sizeof r) || r[ST_FX_LEN - 4u] != 'F' || r[ST_FX_LEN - 3u] != 1u) continue;
        if (ota_crc16(r, ST_FX_LEN - 2u, 0) == ((uint32_t)r[ST_FX_LEN - 2u] << 8 | r[ST_FX_LEN - 1u])) memcpy(st_fx[h * ST_SCENE_PER], r, ST_SCENE_PER * 4u);
    }
}
/* the fourth scenes: two sectors a copy, in 0xF8000..0xFC000 (OpenPocket's last four cabinet IRs, which YAFX does not use and the update loader leaves alone,
 * loader/ldr_core.c LDR_IR_LO). They are written, before the header, only while a patch has one. A sector: 26 x px_scene_fourth, and at ST_D_END 'D' 1, the copy's
 * sequence number (4 bytes) and the CRC16 of all that. The header's CRC does not cover them, so an earlier version reads the store as its own; what it saves has
 * another sequence number, and then there are none: such a patch goes on with three (st_d_read). */
#define ST_SCENE_D_A 0xF8000u
#define ST_SCENE_D_B 0xFA000u
#define ST_D_SECS 2u
#define ST_D_PER 26u
#define ST_D_END 0xE00u
#define ST_D_LEN 8u
typedef char st_d_fit[(ST_D_PER * sizeof(px_scene_fourth) <= ST_D_END && ST_D_PER * ST_D_SECS == ST_NSLOT) ? 1 : -1];
static uint32_t st_d_off(uint32_t base, uint32_t sec) { return (base == ST_A ? ST_SCENE_D_A : ST_SCENE_D_B) + sec * 0x1000u; }
static void st_d_trailer(uint8_t *r, uint32_t sec, uint32_t seq)
{
    r[0] = 'D'; r[1] = 1;
    for (uint32_t i = 0; i < 4u; i++) r[2u + i] = (uint8_t)(seq >> (8u * i));
    const uint32_t c = ota_crc16(r, 6, ota_crc16((const uint8_t *)&st_scene_d[sec * ST_D_PER], ST_D_PER * sizeof(px_scene_fourth), 0));
    r[6] = (uint8_t)(c >> 8); r[7] = (uint8_t)c;
}
static int st_d_check(uint32_t base, uint32_t sec, uint32_t seq)   /* the trailer there is the one of what st_scene_d holds */
{
    uint8_t want[ST_D_LEN], is[ST_D_LEN];
    st_d_trailer(want, sec, seq);
    return !ota_fread(st_d_off(base, sec) + ST_D_END, is, sizeof is) && !memcmp(is, want, sizeof is);
}
static void st_d_read(uint32_t base, uint32_t seq)
{
    for (uint32_t h = 0; h < ST_D_SECS; h++) {
        px_scene_fourth *d = &st_scene_d[h * ST_D_PER];
        if (ota_fread(st_d_off(base, h), (uint8_t *)d, ST_D_PER * sizeof *d) || !st_d_check(base, h, seq)) memset(d, 0, ST_D_PER * sizeof *d);
    }
    for (uint32_t k = 0; k < ST_NSLOT; k++) {      /* four scenes and the fourth is gone: three. (D was the default: its sound, the preset's own, is C now) */
        px_scene_base *s = &st_scene[k];
        if ((s->start & PX_SCENE_FOUR) && !px_scene_has_fourth(&st_scene_d[k])) s->start = px_scene_default(s->start) < 3u ? (uint8_t)px_scene_default(s->start) : 3u;
    }
}
static int st_d_any(void) { for (uint32_t k = 0; k < ST_NSLOT; k++) if (px_scene_has_fourth(&st_scene_d[k])) return 1; return 0; }

static int st_fx_any(uint32_t k) { return st_fx[k][0] != 0xFFu || st_fx[k][2] != 0xFFu; }

static uint32_t st_seq, st_cur;                 /* sequence of the copy in use, its base (0: none yet) */
static uint8_t st_booting;
static uint8_t st_ok;                           /* the store can be written (the flash is the expected part) */
static uint8_t st_last;                         /* the slot to start on (the last one saved) */
static uint8_t st_midi;                         /* the MIDI settings byte (header pad[0]) */
static uint8_t st_usb;                          /* the USB settings byte (header pad[1]; its bit 2 is ST_MIG, not kept here) */
static uint8_t st_ui;                           /* v48: the pedal settings byte (header pad[2]): bit 0 STOMP */

/* v75: the global settings (px_global_t, and the tuner's reference A): 16 bytes in sector 0's spare gap after its slots (0xEF0 .. 0xEFF, which no format
 * has used: erased, so an older store reads as "the defaults"), written with every copy, so they travel with the presets and a power cut keeps
 * the old or the new. Not in the header's CRC (which covers the slots); the block has its own check byte.
 *   [0] 'G'  [1] 1 (version)  [2] tuner A: 0 = 440, else 414 + n Hz  [3] input high-pass Hz / 5  [4..8] output EQ, half-dB steps, 24 flat  [9] limiter  [10] tails
 *   [11] v107 the leveller (px_global_t.lvl: 0 off, 1..13; was reserved, zero: off)  [12] lights (0xFF: 0)  [13] v110 reamp in, [14] reamp out (1 dB steps from -24 dB, 24 = 0 dB; 0xFF: 0 dB)  [15] check: the XOR of [0..14] and 0xA5 */
#define ST_CFG_OFF 0xEF0u
#define ST_NBTN (PX_NBLK + 1u)                  /* the blocks a face button can have: 0..9, 10 Valve, 11..14 blocks 10..13 (st_btn_act, st_btn_at) */
static unsigned st_btn_at(unsigned act) { return act <= PX_VALVE_ACTION ? act : act - PX_ACT_NEW(PX_NB0) + PX_VALVE_ACTION + 1u; }   /* an action (px_act_of, PX_VALVE_ACTION) -> its place in btn[] */
#include "px_clock.h"
typedef struct { px_global_t g; uint8_t tn, lights, ra_in, ra_out, btn[ST_NBTN]; } st_cfg_t;   /* lights: bits 0..1 the tuner's lights (0 blink, 1 needle, 2 strobe), bit 2 lights off (px_lights.h), bit 3 CLOCK SPEED 360 (px_clock.h) */
static st_cfg_t st_cfg;
typedef char st_cfg_gap_check[(16u + ST_S0N * ST_SLOT <= ST_CFG_OFF && ST_CFG_OFF + 16u <= 0xF00u) ? 1 : -1];
/* CLOCK SPEED as delivered: 396 MHz on a BlackBox, 360 on a Pocket X (396 is not tested there): openpocket.c sets this by the package's model. The stored bit
 * says "not as delivered", so a save that never had it is as delivered on both; in st_cfg and in the editor's protocol it is always 1 = 360 */
#ifndef CLK_MODEL_OFF
#define CLK_MODEL_OFF 0u
#endif
#define ST_LIGHTS_DEFAULT 1u                    /* the tuner's lights: the needle, so they move (v76) */
/* the face button of each block and of Valve: 0 FX, 1 MOD, 2 AMP, 3 CAB, 4 DLY, 5 REV (UB_FX + n), 6 none. Set in the web editor (GLOBAL).
 * 16 bytes in sector 1's gap, before the PA output's: 'B' 2, the fifteen (four bits each), 0xFF .., the XOR of [0..14] and 0x3C. An earlier version reads nothing there and
 * its next save leaves it erased: the defaults */
#define ST_BTN_OFF 0x1EE0u
#define ST_BTN_NONE 6u
typedef char st_btn_gap_check[(0x1000u + (ST_NSLOT - ST_S0N) * ST_SLOT <= ST_BTN_OFF && ST_NBTN <= 26u) ? 1 : -1];
static void st_btn_defaults(void)
{
    memset(st_cfg.btn, 0, sizeof st_cfg.btn);
    st_cfg.btn[PX_B_MOD] = 1; st_cfg.btn[PX_B_SYN] = 2; st_cfg.btn[PX_B_PITCH] = 3; st_cfg.btn[PX_B_DRIVE] = 4; st_cfg.btn[PX_B_FILTER] = 5;
    st_cfg.btn[st_btn_at(px_act_of(PX_B_AMP))] = 2; st_cfg.btn[st_btn_at(px_act_of(PX_B_CAB))] = 3; st_cfg.btn[st_btn_at(px_act_of(PX_B_DELAY))] = 4; st_cfg.btn[st_btn_at(px_act_of(PX_B_REVERB))] = 5;   /* (each under its own name, beside what was there) */
}
static unsigned st_btn_of(unsigned act) { return st_cfg.btn[st_btn_at(act)]; }
static void st_btn_pack(uint8_t *r)
{
    memset(r, 0xFF, 16);
    r[0] = 'B'; r[1] = 2;
    for (uint32_t i = 0; i < ST_NBTN; i++) r[2u + i / 2u] = (uint8_t)(i & 1u ? (r[2u + i / 2u] & 0x0Fu) | st_cfg.btn[i] << 4 : 0xF0u | st_cfg.btn[i]);
    uint8_t c = 0x3Cu; for (uint32_t i = 0; i < 15u; i++) c ^= r[i];
    r[15] = c;
}
static void st_btn_unpack(const uint8_t *r)     /* after st_cfg_unpack (which set the defaults) */
{
    uint8_t c = 0x3Cu; for (uint32_t i = 0; i < 15u; i++) c ^= r[i];
    if (r[0] != 'B' || r[1] != 2u || r[15] != c) return;
    for (uint32_t i = 0; i < ST_NBTN; i++) { const uint8_t v = r[2u + i / 2u] >> (i & 1u ? 4 : 0) & 15u; if (v <= ST_BTN_NONE) st_cfg.btn[i] = v; }
}
static void st_cfg_defaults(void) { st_btn_defaults(); px_global_default(&st_cfg.g); st_cfg.tn = 0; st_cfg.lights = (uint8_t)(ST_LIGHTS_DEFAULT | CLK_MODEL_OFF); st_cfg.ra_in = st_cfg.ra_out = PX_RA_ZERO; }   /* (the tuner's lights: the needle, so they move: v76) */
static void st_cfg_pack(uint8_t *r)
{
    memset(r, 0xFF, 16);
    r[0] = 'G'; r[1] = 1; r[2] = st_cfg.tn; r[3] = (uint8_t)(st_cfg.g.hpf / 5u);
    for (uint32_t i = 0; i < 5u; i++) r[4 + i] = st_cfg.g.eq[i];
    r[9] = st_cfg.g.lim; r[10] = 0; r[11] = st_cfg.g.lvl;   /* ([10]: TAILS until v98) */ r[12] = (uint8_t)(st_cfg.lights ^ CLK_MODEL_OFF);
    r[13] = st_cfg.ra_in; r[14] = st_cfg.ra_out;   /* v110 */
    uint8_t c = 0xA5u; for (uint32_t i = 0; i < 15u; i++) c ^= r[i];
    r[15] = c;
}
/* the global settings from their 11 values, the same rules for the store and the editor (ED_GLOBAL):
 *   v[0] tuner A  v[1] high-pass Hz / 5  v[2..6] EQ  v[7] limiter  v[8] (TAILS until v98, ignored)  v[9] leveller  v[10] lights
 * Out of range: tuner 440, EQ flat, limiter 24, leveller off, lights the default; high-pass past 140 Hz: hpf_max
 * set (the editor) keeps 140 Hz, else (the store: a byte this firmware never wrote) off. */
static void st_cfg_sanitize(const uint8_t *v, int hpf_max)
{
    st_cfg.tn = v[0] > 52u ? 0u : v[0];
    st_cfg.g.hpf = (uint8_t)(v[1] <= 28u ? v[1] * 5u : hpf_max ? 140u : 0u);
    for (uint32_t i = 0; i < 5u; i++) st_cfg.g.eq[i] = v[2 + i] > 48u ? 24u : v[2 + i];
    st_cfg.g.lim = v[7] > 24u ? 24u : v[7];
    st_cfg.g.lvl = v[9] > 13u ? 0u : v[9];   /* v107 */
    /* the clock's bit: the store's own; from the editor only when its byte says it carries it (an older page's does not) */
    const uint8_t clk = hpf_max && !(v[10] & ED_CLK_SENT) ? st_cfg.lights & ST_CLK_OFF : (v[10] ^ (hpf_max ? 0u : CLK_MODEL_OFF)) & ST_CLK_OFF, li = hpf_max ? v[10] & (uint8_t)~(ED_CLK_SENT | ST_CLK_OFF) : v[10];
    st_cfg.lights = !hpf_max && v[10] > 15u ? (uint8_t)(ST_LIGHTS_DEFAULT | CLK_MODEL_OFF) : (uint8_t)(clk | ((li & (uint8_t)~ST_CLK_OFF) > 7u || (li & 3u) == 3u ? ST_LIGHTS_DEFAULT : li & 7u));   /* (0xFF, erased: > 15) */
}
static void st_cfg_unpack(const uint8_t *r)     /* a block that is not ours, or damaged: the defaults */
{
    uint8_t c = 0xA5u; for (uint32_t i = 0; i < 15u; i++) c ^= r[i];
    st_cfg_defaults();
    if (r[0] != 'G' || r[1] != 1u || r[15] != c) return;
    st_cfg_sanitize(r + 2, 0);
    st_cfg.ra_in = r[13] > PX_RA_MAX ? PX_RA_ZERO : r[13]; st_cfg.ra_out = r[14] > PX_RA_MAX ? PX_RA_ZERO : r[14];   /* v110 (0xFF: 0 dB) */
}
/* the PA output's global settings (engine/px_pa.h): 16 bytes in sector 1's spare gap after its slots (0x1EF0 .. 0x1EFF; erased: off), written with
 * every copy, like the block above, with their own check byte.
 *   [0] 'P'  [1] 1 (version)  [2] IR 0/1  [3] room 0/1  [4] MIX  [5] DECAY  [6] TONE (0 .. 100)
 *   the level training (engine/px_train.h; 0xFF, as earlier saves: never trained): [7] what uses it (PX_TRN_*)  [8..10] the baseline  [11] HUM FILTER (px_global_t.hum; 0xFF, as earlier saves: off)  [12] SYNTH NOISE (px_global_t.nf; 0xFF: not learned)  [13..14] 0xFF  [15] check: the XOR of [0..14] and 0x5A */
#define ST_PA_OFF 0x1EF0u
typedef char st_pa_gap_check[(0x1000u + (ST_NSLOT - ST_S0N) * ST_SLOT <= ST_PA_OFF && ST_PA_OFF + 16u <= 0x1F00u) ? 1 : -1];
static void st_pa_pack(uint8_t *r)
{
    memset(r, 0xFF, 16);
    r[0] = 'P'; r[1] = 1; r[2] = st_cfg.g.ir; r[3] = st_cfg.g.rv; r[4] = st_cfg.g.rv_mix; r[5] = st_cfg.g.rv_dec; r[6] = st_cfg.g.rv_tone;
    r[11] = st_cfg.g.hum; r[12] = st_cfg.g.nf ? st_cfg.g.nf : 0xFFu;
    if (px_trained(&st_cfg.g)) { r[7] = st_cfg.g.trn; r[8] = st_cfg.g.nl; r[9] = st_cfg.g.np; r[10] = st_cfg.g.lp; }
    uint8_t c = 0x5Au; for (uint32_t i = 0; i < 15u; i++) c ^= r[i];
    r[15] = c;
}
static void st_pa_unpack(const uint8_t *r)      /* after st_cfg_unpack (which set the defaults); not ours or damaged: they stay */
{
    uint8_t c = 0x5Au; for (uint32_t i = 0; i < 15u; i++) c ^= r[i];
    if (r[0] != 'P' || r[1] != 1u || r[15] != c) return;
    st_cfg.g.ir = r[2] == 1u; st_cfg.g.rv = r[3] == 1u;
    if (r[4] <= 100u) st_cfg.g.rv_mix = r[4];
    if (r[5] <= 100u) st_cfg.g.rv_dec = r[5];
    if (r[6] <= 100u) st_cfg.g.rv_tone = r[6];
    st_cfg.g.hum = r[11] <= 3u ? r[11] : 0u;
    st_cfg.g.nf = r[12] <= 120u ? r[12] : 0u;
    if (r[7] <= 3u && r[8] <= 120u && r[9] <= 120u && r[10] <= 120u) {
        st_cfg.g.trn = r[7]; st_cfg.g.nl = r[8]; st_cfg.g.np = r[9]; st_cfg.g.lp = r[10];
        if (!px_trained(&st_cfg.g)) st_cfg.g.trn = st_cfg.g.nl = st_cfg.g.np = st_cfg.g.lp = 0;
    }
}
static float st_tn_hz(void) { return st_cfg.tn ? 414.0f + (float)st_cfg.tn : 440.0f; }

static uint32_t st_slot_off(uint32_t base, uint32_t k)
{
    return k < ST_S0N ? base + 16u + k * ST_SLOT : base + 0x1000u + (k - ST_S0N) * ST_SLOT;
}
static uint32_t st_crc(void)
{
    uint32_t k, c = 0;
    for (k = 0; k < ST_NSLOT; k++)
        c = ota_crc16(st_slot[k], ST_SLOT, c);
    return c;
}
static uint32_t st_scene_n(uint32_t k) { return ST_NSLOT - k < ST_SCENE_PER ? ST_NSLOT - k : ST_SCENE_PER; }   /* the presets in the sector that starts with k */
/* reads copy `base` (format h->ver) into st_slot; returns its CRC as stored on flash */
static uint32_t st_read_copy(uint32_t base, const st_hdr_t *h)
{
    uint32_t k;
    memset(st_scene, 0, sizeof st_scene);
    for (k = 0; k < ST_NSLOT; k++)
        if (ota_fread(st_slot_off(base, k), st_slot[k], ST_SLOT)) return ~0u;
    uint32_t c = st_crc();
    if (h->ver == ST_VER) {
        for (k = 0; k < ST_NSLOT; k += ST_SCENE_PER)
            if (ota_fread(st_scene_off(base, k), (uint8_t *)&st_scene[k], st_scene_n(k) * sizeof st_scene[0])) return ~0u;
        c = ota_crc16((const uint8_t *)st_scene, sizeof st_scene, c);
    }
    return c;
}

/* a slot's bytes after the preset: the saved mark, the gestures (v75), the valve (on, drive, level), the patch volume (format 8),
 * the footswitch mode (v100), two of the corrections the TRAINED leveller has learned (any sound's: engine/px_train.h; 0xFF: none, also in a slot never
 * saved); the footswitches (v48) in the last byte */
enum {
    ST_MARK_OFF = PX_PRESET_BASE_SIZE, ST_GS_OFF, ST_VALVE_OFF = ST_GS_OFF + 4, ST_VDRIVE_OFF, ST_VLEVEL_OFF,
    ST_VOL_OFF, ST_MODE_OFF, ST_LEARN_OFF, ST_FS_OFF = ST_SLOT - 1u
};
typedef char st_tail_check[(ST_LEARN_OFF + 7u == ST_FS_OFF && PX_LEARN_N == 2u * ST_NSLOT) ? 1 : -1];

/* boot: the newest valid copy into st_slot (call with the flash readable; it may turn interrupts on) */
/* the CLOCK SPEED setting alone, at the very start (clk_boot): the newest copy's (its header is written last, so it is whole). No copy, or none of ours: as delivered */
static int st_clock_want(void)
{
    static const uint32_t BASE[2] = {ST_A, ST_B};
    uint32_t best = 0, seq = 0;
    st_hdr_t h;
    for (uint32_t i = 0; i < 2u; i++) {
        if (ota_fread(BASE[i], &h, sizeof h) || h.magic != ST_MAGIC || (h.ver != ST_VER && h.ver != ST_BASE_VER) || h.nslot != ST_NSLOT) continue;
        if (!best || (int32_t)(h.seq - seq) > 0) { best = BASE[i]; seq = h.seq; }
    }
    uint8_t r[16], c = 0xA5u;
    if (!best || ota_fread(best + ST_CFG_OFF, r, sizeof r)) return !CLK_MODEL_OFF;
    for (uint32_t i = 0; i < 15u; i++) c ^= r[i];
    if (r[0] != 'G' || r[1] != 1u || r[15] != c || r[12] > 15u) return !CLK_MODEL_OFF;
    return !((r[12] ^ CLK_MODEL_OFF) & ST_CLK_OFF);
}
static void st_load(void)
{
    static const uint32_t BASE[2] = {ST_A, ST_B};
    uint32_t i, best = 0, bseq = 0;
    st_hdr_t h;
    memset(st_slot, 0xFF, sizeof st_slot);
    st_hdr_t bh;
    uint32_t foreign = 0, fseq = 0;               /* a copy of another format: never overwritten */
    uint32_t bad = 0, at = 0;                     /* the copies whose second read failed (0.28.0: then the other one is taken, not an empty store) */
    memset(&bh, 0, sizeof bh);
again:
    for (i = 0; i < 2u; i++) {
        if (bad >> i & 1u) continue;
        if (ota_fread(BASE[i], &h, sizeof h) || h.magic != ST_MAGIC) continue;
        if ((h.ver != ST_VER && h.ver != ST_BASE_VER) || h.nslot != ST_NSLOT) { if (!foreign || (int32_t)(h.seq - fseq) > 0) fseq = h.seq; foreign = 1; continue; }
        if (st_read_copy(BASE[i], &h) == h.crc && (!best || (int32_t)(h.seq - bseq) > 0)) {
            best = BASE[i]; at = i;
            bseq = h.seq;
            st_last = h.last;
            st_midi = h.pad[0];
            st_usb = h.pad[1] & ~ST_MIG; st_ui = h.pad[2];
            bh = h;
        }
    }
    if (best && st_read_copy(best, &bh) != bh.crc) {   /* read the winner again (the loop left the other in st_slot); failed: never keep a mix of both copies */
        bad |= 1u << at; best = 0; bseq = 0;
        goto again;
    }
    uint8_t cfgraw[16];                           /* v75: the global settings of the winning copy */
    memset(cfgraw, 0xFF, sizeof cfgraw);
    if (best) ota_fread(best + ST_CFG_OFF, cfgraw, sizeof cfgraw);
    st_cfg_unpack(cfgraw);
    memset(cfgraw, 0xFF, sizeof cfgraw);          /* the PA output's (in the same copy) */
    if (best) ota_fread(best + ST_PA_OFF, cfgraw, sizeof cfgraw);
    st_pa_unpack(cfgraw);
    px_lvl_fix(&st_cfg.g);
    memset(cfgraw, 0xFF, sizeof cfgraw);          /* the face buttons' */
    if (best) ota_fread(best + ST_BTN_OFF, cfgraw, sizeof cfgraw);
    st_btn_unpack(cfgraw);
    memset(st_fx, 0xFF, sizeof st_fx);
    memset(st_scene_d, 0, sizeof st_scene_d);
    if (best) {
        if (bh.ver == ST_VER) { st_fx_read(best); st_d_read(best, bseq); }
        st_cur = best;
        st_seq = bseq;
    } else {
        memset(st_scene, 0, sizeof st_scene);
        memset(st_slot, 0xFF, sizeof st_slot);
        st_last = 0;
        st_midi = 0;
        st_usb = 0; st_ui = 0;
    }
    for (i = 0; i < ST_NSLOT; i++) px_learn_unpack((int)i, &st_slot[i][ST_LEARN_OFF]);   /* (an empty store: none) */
    if (st_last >= ST_NSLOT) st_last = 0;
    if (foreign && (!best || (int32_t)(fseq - bseq) > 0)) st_ok = 0;              /* preserve unknown stores, never overwrite them */
}

static int st_saved(uint32_t k) { return k < ST_NSLOT && st_slot[k][ST_MARK_OFF] == ST_MARK; }

static void st_scene_of(uint32_t k, px_scene_record *scene)
{
    memset(scene, 0, sizeof *scene);
    if (k < ST_NSLOT && px_scene_start_valid(st_scene[k].start)) {
        st_scene_get(k, scene);
    }
}

/* the preset in slot k: the saved one, else the factory one */
static void st_get(uint32_t k, px_preset_t *p)
{
    if (st_saved(k)) {
        memcpy(p, st_slot[k], PX_PRESET_BASE_SIZE);
        p->patch_volume = st_slot[k][ST_VOL_OFF] <= 100u ? st_slot[k][ST_VOL_OFF] : 50u;
        p->valve_on = st_slot[k][ST_VALVE_OFF] == 1u;
        p->valve_drive = st_slot[k][ST_VDRIVE_OFF] <= 100u ? st_slot[k][ST_VDRIVE_OFF] : PX_VALVE_DEFAULT;
        uint8_t level = st_slot[k][ST_VLEVEL_OFF];
        p->valve_level = level <= PX_VALVE_LEVEL_MAX ? level : PX_VALVE_LEVEL_UNITY;
        memset(&p->rt_split, 0, 6);                    /* D3: the routing rides in spare bits (st_pack_preset) */
        {
            unsigned bm = 0;
            for (int b = 0; b < PX_NBLK; b++) { bm |= (unsigned)((p->on[b] >> 1) & 1u) << b; p->on[b] &= 1u; }
            const unsigned sp = p->order[0] >> 4, mg = p->order[1] >> 4;
            const unsigned ga = ((unsigned)(p->order[2] >> 4) << 4) | (p->order[3] >> 4), gb = ((unsigned)(p->order[4] >> 4) << 4) | (p->order[5] >> 4);
            for (int i = 0; i < PX_NBLK; i++) p->order[i] &= 0x0Fu;
            p->rt_split = (uint8_t)sp; p->rt_merge = (uint8_t)mg; p->rt_ga = (uint8_t)ga; p->rt_gb = (uint8_t)gb;
            p->rt_b0 = (uint8_t)(bm & 127u); p->rt_b1 = (uint8_t)((bm >> 7) & 127u);
            if (!px_order_valid(p->order)) px_order_default(p->order);
            if (!sp || !px_routing_ok(p, p->order)) memset(&p->rt_split, 0, 6);
        }
    }
    else px_preset_factory(p, (int)k);
    px_preset_sanitize(p);                             /* F1: a retired type that the app never converted: the block off */
}

/* audio off the flash: muted output, IRQ held, the second core between jobs */
static void st_audio_hold(int on)
{
    if (st_booting) return;
    if (on) {
        a_mute = 1;
        for (int i = 0; i < 12; i++) { fm1_wdt_feed(); fm1_delay_ms(1); }   /* > 2 blocks: the DMA plays zeros */
        fm1_irq_mask(FM1_IRQ_ALNK0);
        a_collect();
    } else {
        fm1_irq_unmask(FM1_IRQ_ALNK0);
        a_mute = 0;
    }
}

/* write the whole store as a new copy (the one not in use); 0 = ok */
static int st_commit(void)
{
    uint32_t base = st_cur == ST_A ? ST_B : ST_A, k, erased;
    st_hdr_t h;
    int rc = 0;
    if (!st_ok) return -1;
    memset(&h, 0, sizeof h);
    for (k = 0; k < ST_NSLOT; k++) px_learn_pack((int)k, &st_slot[k][ST_LEARN_OFF]);   /* what has been learned goes with every save */
    uint32_t version = ST_BASE_VER;
    uint32_t crc = st_crc();
    for (k = 0; k < ST_NSLOT; k++) {
        if (!st_scene[k].start && !st_fx_any(k)) continue;
        version = ST_VER;
        crc = ota_crc16((const uint8_t *)st_scene, sizeof st_scene, crc);
        break;
    }
    h.magic = ST_MAGIC; h.seq = st_seq + 1u; h.crc = (uint16_t)crc; h.ver = (uint8_t)version; h.nslot = ST_NSLOT; h.last = st_last; h.pad[0] = st_midi; h.pad[1] = st_usb; h.pad[2] = st_ui;
    st_audio_hold(1);
    if (fl_erase4k(base, &erased) || fl_erase4k(base + 0x1000u, &erased)) rc = -2;
    for (k = ST_S0N; !rc && k < ST_NSLOT; k++)
        if (fl_write(st_slot_off(base, k), st_slot[k], ST_SLOT)) rc = -3;
    if (!rc && fl_write(base + 16u, st_slot[0], ST_S0N * ST_SLOT)) rc = -3;   /* sector 0's slots: st_slot's rows are contiguous */
    uint8_t cfgraw[16];
    st_cfg_pack(cfgraw);
    if (!rc && fl_write(base + ST_CFG_OFF, cfgraw, sizeof cfgraw)) rc = -3;  /* v75: the global settings, before the header */
    uint8_t paraw[16];
    st_pa_pack(paraw);
    if (!rc && fl_write(base + ST_PA_OFF, paraw, sizeof paraw)) rc = -3;     /* the PA output's */
    uint8_t btnraw[16];
    st_btn_pack(btnraw);
    if (!rc && fl_write(base + ST_BTN_OFF, btnraw, sizeof btnraw)) rc = -3;  /* the face buttons' */
    if (version == ST_VER) {
        for (k = 0; !rc && k < ST_NSLOT; k += ST_SCENE_PER) {
            const uint32_t off = st_scene_off(base, k);
            if (fl_erase4k(off, &erased) ||
                fl_write(off, (const uint8_t *)&st_scene[k], st_scene_n(k) * sizeof st_scene[0])) rc = -3;
            uint8_t fx[ST_FX_LEN], back[ST_FX_LEN];
            st_fx_pack(k / ST_SCENE_PER, fx);
            if (!rc && fl_write(off + ST_FX_OFF, fx, sizeof fx)) rc = -3;
            if (!rc && (ota_fread(off + ST_FX_OFF, back, sizeof back) || memcmp(back, fx, sizeof fx))) rc = -5;
        }
        px_scene_base check;
        for (k = 0; !rc && k < ST_NSLOT; k++)
            if (ota_fread(st_scene_off(base, k), &check, sizeof check) ||
                memcmp(&check, &st_scene[k], sizeof check)) rc = -5;
        for (k = 0; !rc && k < ST_D_SECS && st_d_any(); k++) {
            uint8_t end[ST_D_LEN];
            px_scene_fourth back;
            const uint32_t off = st_d_off(base, k);
            st_d_trailer(end, k, h.seq);
            if (fl_erase4k(off, &erased) || fl_write(off, (const uint8_t *)&st_scene_d[k * ST_D_PER], ST_D_PER * sizeof back) || fl_write(off + ST_D_END, end, sizeof end)) rc = -3;
            for (uint32_t i = 0; !rc && i < ST_D_PER; i++)
                if (ota_fread(off + i * sizeof back, (uint8_t *)&back, sizeof back) || memcmp(&back, &st_scene_d[k * ST_D_PER + i], sizeof back)) rc = -5;
            if (!rc && !st_d_check(base, k, h.seq)) rc = -5;
        }
    }
    if (!rc && fl_write(base, (const uint8_t *)&h, sizeof h)) rc = -4;      /* header last */
    if (!rc) {                                    /* read back */
        st_hdr_t r;
        static uint8_t chk[ST_SLOT];
        if (ota_fread(base, &r, sizeof r) || memcmp(&r, &h, sizeof h)) rc = -5;
        uint8_t cr[16]; if (!rc && (ota_fread(base + ST_CFG_OFF, cr, sizeof cr) || memcmp(cr, cfgraw, sizeof cr))) rc = -5;
        if (!rc && (ota_fread(base + ST_PA_OFF, cr, sizeof cr) || memcmp(cr, paraw, sizeof cr))) rc = -5;
        if (!rc && (ota_fread(base + ST_BTN_OFF, cr, sizeof cr) || memcmp(cr, btnraw, sizeof cr))) rc = -5;
        for (k = 0; !rc && k < ST_NSLOT; k++)
            if (ota_fread(st_slot_off(base, k), chk, ST_SLOT) || memcmp(chk, st_slot[k], ST_SLOT)) rc = -5;
    }
    st_audio_hold(0);
    if (!rc) { st_cur = base; st_seq = h.seq; }
    return rc;
}

/* v48: slot k's footswitch assignment (0xFF: nothing, also for a slot never saved) */
static uint8_t st_fs_of(uint32_t k)
{
    if (!st_saved(k)) return 0xFFu;
    return st_slot[k][ST_FS_OFF];
}

/* v75: slot k's footswitch gestures: bytes 95..98 of the slot (left double tap, left hold, right double tap, right hold: an action code, 15 off, 0xFF default), in
 * the 15 bytes the slot kept free between the preset's mark and the footswitch byte */
static void st_gs_of(uint32_t k, uint8_t *out)
{
    for (uint32_t i = 0; i < 4u; i++)
        out[i] = st_saved(k) ? st_slot[k][ST_GS_OFF + i] : 0xFFu;
}
/* v100: slot k's saved footswitch mode (0 PATCH, 1 STOMP, 2 SCENE; 0xFF none: keep the current mode) */
static uint8_t st_mode_of(uint32_t k)
{
    uint8_t m = st_saved(k) ? st_slot[k][ST_MODE_OFF] : 0xFFu;
    return m <= 2u ? m : 0xFFu;
}
static void st_fx_of(uint32_t k, uint8_t *out)  /* slot k's footswitches that control any setting (px_fsx.h) */
{
    for (uint32_t i = 0; i < 4u; i++) out[i] = st_saved(k) ? st_fx[k][i] : 0xFFu;
}
static void st_pack_preset(uint32_t k, const px_preset_t *p)
{
    memset(st_fx[k], 0xFF, sizeof st_fx[k]);
    st_scene_clear(k);
    memset(st_slot[k], 0xFF, ST_SLOT);
    memcpy(st_slot[k], p, PX_PRESET_BASE_SIZE);
    st_slot[k][ST_MARK_OFF] = ST_MARK;
    st_slot[k][ST_VALVE_OFF] = p->valve_on;
    st_slot[k][ST_VDRIVE_OFF] = p->valve_drive;
    st_slot[k][ST_VLEVEL_OFF] = p->valve_level;
    st_slot[k][ST_VOL_OFF] = p->patch_volume;
    if (p->rt_split && px_routing_ok(p, p->order)) {   /* D3: the routing in the spare bits: on[b] bit 1 = branch B; order[0..5] high nibbles */
        const unsigned bm = (unsigned)p->rt_b0 | ((unsigned)p->rt_b1 << 7);
        for (int b = 0; b < PX_NBLK; b++) st_slot[k][offsetof(px_preset_t, on) + b] = (uint8_t)((p->on[b] & 1u) | (((bm >> b) & 1u) << 1));
        uint8_t *o = st_slot[k] + offsetof(px_preset_t, order);
        o[0] |= (uint8_t)(p->rt_split << 4); o[1] |= (uint8_t)(p->rt_merge << 4);
        o[2] |= (uint8_t)((p->rt_ga >> 4) << 4); o[3] |= (uint8_t)((p->rt_ga & 15u) << 4);
        o[4] |= (uint8_t)((p->rt_gb >> 4) << 4); o[5] |= (uint8_t)((p->rt_gb & 15u) << 4);
    }
}
/* save p, with its footswitch assignment fs and gestures gs (4 bytes, or 0: none), to slot k (becomes the start slot);
 * v100: and its footswitch mode (0 PATCH, 1 STOMP, 2 SCENE, 0xFF none); fx: the footswitches that control any setting (4 bytes, or 0: none) */
static int st_save_scene(uint32_t k, const px_preset_t *p, uint8_t fs, const uint8_t *gs,
                         const px_scene_record *scene, uint8_t mode, const uint8_t *fx)
{
    if (k >= ST_NSLOT || !st_ok) return -1;
    uint8_t old_slot[ST_SLOT], old_last = st_last, old_fx[4];
    memcpy(old_fx, st_fx[k], 4);
    px_scene_record old_scene;
    st_scene_get(k, &old_scene);
    memcpy(old_slot, st_slot[k], sizeof old_slot);
    st_pack_preset(k, p);
    if (scene) st_scene_put(k, scene);
    if (fx) memcpy(st_fx[k], fx, 4);
    if (gs) memcpy(&st_slot[k][ST_GS_OFF], gs, 4);
    st_slot[k][ST_FS_OFF] = fs;
    st_slot[k][ST_MODE_OFF] = mode <= 2u ? mode : 0xFFu;
    st_last = (uint8_t)k;
    const int rc = st_commit();
    if (rc) {
        memcpy(st_slot[k], old_slot, sizeof old_slot);
        st_scene_put(k, &old_scene);
        memcpy(st_fx[k], old_fx, 4);
        st_last = old_last;
    }
    return rc;
}
static int st_save_fs(uint32_t k, const px_preset_t *p, uint8_t fs) { return st_save_scene(k, p, fs, 0, 0, 0xFFu, 0); }
static int st_save(uint32_t k, const px_preset_t *p) { return st_save_fs(k, p, 0xFFu); }

/* slot k back to its factory preset */
static int st_reset(uint32_t k)
{
    if (k >= ST_NSLOT) return -1;
    uint8_t old_slot[ST_SLOT], old_fx[4];
    px_scene_record old_scene;
    st_scene_get(k, &old_scene);
    memcpy(old_fx, st_fx[k], 4);
    memset(st_fx[k], 0xFF, 4);
    memcpy(old_slot, st_slot[k], sizeof old_slot);
    st_scene_clear(k);
    memset(st_slot[k], 0xFF, ST_SLOT);
    const int rc = st_commit();
    if (rc) {
        memcpy(st_slot[k], old_slot, sizeof old_slot);
        st_scene_put(k, &old_scene);
        memcpy(st_fx[k], old_fx, 4);
    }
    return rc;
}

/* boot, after px_flash_boot and before px_usb_start, which presents the USB device as the settings say (interrupts off
 * until audio_start) */
static void px_store_boot(void)
{
    st_booting = 1;
    st_ok = px_flash_ok;
    if (st_ok) st_load();
#ifdef ST_BOOT_ALSO
    ST_BOOT_ALSO();                               /* (the NAM captures' names, px_models.h: before the interrupts go off again) */
#endif
    st_booting = 0;
    ST_IRQ_OFF();                                 /* (ota_fread turned them on) */
    cur_preset = st_last;
    load_preset(cur_preset);
    px_midi_cfg_unpack(&mid_cfg, st_midi);
    px_ua_on = st_usb & 1u;
#if OP_BLE
    px_bt_on = (uint8_t)((st_usb >> 1) & 1u);     /* BLUETOOTH (px_ble.h reads it at boot) */
#endif
    px_ra_in = st_cfg.ra_in; px_ra_out = st_cfg.ra_out;   /* v110: the reamp levels */
    a_gl = st_cfg.g; ui_tn_ref = st_tn_hz();        /* v75: the global settings: the engine takes them at audio_start, the tuner its A */
}
